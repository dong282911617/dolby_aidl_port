#!/system/bin/sh
# ============================================================================
# lib_provision.sh —— 依赖库按需补齐（H3「自带库」方案）
# EN: lib_provision.sh — provision missing dependency libraries on demand (H3 'shipped libraries' scheme)
#
# 逻辑 100% 照抄原厂模块 customize.sh 的 check_function / find_file：
# EN: Logic copied 100% from the stock module's customize.sh check_function / find_file:
#   · 先看系统里有没有这个库
# EN:   - first check whether the system has the library
#   · 有 → 再验它是否含有我们需要的符号；符号齐全就【什么都不做】
# EN:   - present -> check it has the symbols we need; all symbols present -> do NOTHING
#   · 缺库或符号不全 → 把模块自带的那份补进去
# EN:   - library missing or symbols incomplete -> copy in the module's own copy
#   · 绝不覆盖符号齐全的系统库（避免破坏其它 vendor HAL）
# EN:   - never overwrite a system library with all symbols present (avoids breaking other vendor HALs)
#
# 原厂依据（/data/local/tmp/dolbyx/customize.sh 370~420 行）：
# EN: Stock basis (/data/local/tmp/dolbyx/customize.sh lines 370~420):
#   NAME=<需要的符号>  DES=<提供者>  LIB=<待补库>  LISTS=strings $DES | grep ^lib
# EN:   NAME=<needed symbol>  DES=<provider>  LIB=<library to provision>  LISTS=strings $DES | grep ^lib
#   check_function: if ! grep -q $NAME $FILE; then 补库; fi
# EN:   check_function: if ! grep -q $NAME $FILE; then provision the library; fi
#   find_file    : 先找 /system+/system_ext，没有就装 /system；再找 /vendor+/odm，没有就在 /vendor 也放一份
# EN:   find_file    : look in /system+/system_ext first; if absent install to /system; then /vendor+/odm, if absent also put one in /vendor
#
# 用法： sh lib_provision.sh [--apply]
# EN: Usage: sh lib_provision.sh [--apply]
#        不带 --apply 只打印计划（dry-run）
# EN:        without --apply only print the plan (dry-run)
# ============================================================================
set -u
APPLY=0
[ "${1:-}" = "--apply" ] && APPLY=1

MODDIR=${MODDIR:-/data/adb/modules/dolby_aidl_port}
SUP=$MODDIR/system_support      # 模块自带的库（原厂同款目录名）
# EN: libraries shipped in the module (same directory name as the stock)
TAG="[libprov]"

say() { echo "$TAG $*"; }

# ---- 升级判定：用自己 module.prop 里的 id 找到「已装在设备上的旧版本」----
# EN: ---- upgrade detection: use our own id from module.prop to find 'the previous version installed on the device' ----
# 升级/重装时 /vendor 视图里那份库可能就是我们自己旧 overlay，不能当作「系统本来就有」的证据，
# EN: On upgrade/reinstall, the library in the /vendor view may be our own old overlay — it must not be taken as evidence that
# 否则新模块会省掉这份库；重启后旧 overlay 消失，库就没了。
# EN: the system originally had it, otherwise the new module would skip provisioning it; after reboot the old overlay vanishes and the library is gone.
MID=$(sed -n 's/^id=//p' "$MODDIR/module.prop" 2>/dev/null | head -1)
OLD=""
[ -n "$MID" ] && [ -d "/data/adb/modules/$MID" ] && OLD="/data/adb/modules/$MID"
is_ours() { [ -n "$OLD" ] && [ -f "$OLD/system$1" ]; }

# ---- 判断某 .so 是否导出指定符号；符号传空表示"只验存在性"（原厂 find_file 语义）----
# EN: ---- check whether a .so exports a given symbol; empty symbol = 'existence check only' (stock find_file semantics) ----
has_sym() {  # has_sym <file> <symbol>
    [ -f "$1" ] || return 1
    [ -z "${2:-}" ] && return 0            # 只验存在性
    # EN: existence check only
    strings "$1" 2>/dev/null | grep -q -- "$2"
}

# ---- 处理一个库 --------------------------------------------------------------
# EN: ---- handle one library --------------------------------------------------------------
# provision <libname> <symbol> <dir>     dir 例：/lib64
# EN: provision <libname> <symbol> <dir>     dir e.g. /lib64
provision() {
    LIB=$1; SYM=$2; DIR=$3
    # ★ S266：HIDL 在 Android 17 已移除（/system/lib64 没有这两个库）。
    # EN: ★ S266: HIDL was removed in Android 17 (/system/lib64 has neither of these libraries).
    #   而模块 system_support 里自带的是 **空壳**（10408 B，符号表只有 __cxa_finalize）。
    # EN:    And what the module's system_support ships is an **empty shell** (10408 B, symbol table only has __cxa_finalize).
    #   一旦走 MISS 分支就会把空壳补进 /system/lib64，任何 dlopen 都会命中它并缺符号。
    # EN:    Once the MISS branch runs, the empty shell is copied into /system/lib64, any dlopen would hit it and miss symbols.
    #   直接禁止补入，改用系统 /vendor 侧的真实实现。
    # EN:    Provisioning is forbidden outright; use the real implementation on the system /vendor side instead.
    case "$LIB" in
        libhidltransport.so|libhwbinder.so)
            say "SKIP $LIB$DIR：HIDL 已废弃，禁止补入空壳（S266）"
            return ;;
    esac
    SRC=$SUP$DIR/$LIB
    [ -f "$SRC" ] || { say "skip $LIB$DIR（模块未自带）"; return; }

    # 1) /system、/system_ext 侧
    # EN: 1) /system, /system_ext side
    SYS=$(for d in /system$DIR /system_ext$DIR; do [ -f "$d/$LIB" ] && echo "$d/$LIB" && break; done)
    if is_ours "$DIR/$LIB"; then
        say "UPG  $LIB$DIR：系统视图里这份是我们旧版 overlay → 视为缺，保留模块自带版"
        [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/system$DIR"; cat "$SRC" > "$MODDIR/system/system$DIR/$LIB"; }
    elif [ -n "${SYS:-}" ]; then
        if has_sym "$SYS" "$SYM"; then
            say "OK   $LIB$DIR：系统已有且符号齐全（$SYS），不动"
        else
            say "FIX  $LIB$DIR：系统库缺符号 $SYM → 用模块自带版替换到 /system$DIR"
            [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/system$DIR"; cat "$SRC" > "$MODDIR/system/system$DIR/$LIB"; }
        fi
    else
        say "MISS $LIB$DIR：系统没有 → 装模块自带版到 /system$DIR"
        [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/system$DIR"; cat "$SRC" > "$MODDIR/system/system$DIR/$LIB"; }
    fi

    # 2) /vendor、/odm 侧（libswdap 实际从这里解析，实测 /vendor/lib64/libhidlbase.so）
    # EN: 2) /vendor, /odm side (libswdap actually resolves from here; measured /vendor/lib64/libhidlbase.so)
    VEN=$(for d in /vendor$DIR /odm$DIR; do [ -f "$d/$LIB" ] && echo "$d/$LIB" && break; done)
    if is_ours "/vendor$DIR/$LIB"; then
        say "UPG  $LIB$DIR：vendor 侧这份是我们旧版 overlay → 视为缺，保留模块自带版"
        [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/vendor$DIR"; cat "$SRC" > "$MODDIR/system/vendor$DIR/$LIB"; }
    elif [ -n "${VEN:-}" ]; then
        if has_sym "$VEN" "$SYM"; then
            say "OK   $LIB$DIR：vendor 侧已有且符号齐全（$VEN），不动"
        else
            say "FIX  $LIB$DIR：vendor 侧缺符号 → 补到 /vendor$DIR"
            [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/vendor$DIR"; cat "$SRC" > "$MODDIR/system/vendor$DIR/$LIB"; }
        fi
    else
        say "MISS $LIB$DIR：vendor 侧没有 → 补到 /vendor$DIR"
        [ $APPLY = 1 ] && { mkdir -p "$MODDIR/system/vendor$DIR"; cat "$SRC" > "$MODDIR/system/vendor$DIR/$LIB"; }
    fi
}

echo "===== 依赖库按需补齐（$( [ $APPLY = 1 ] && echo 执行 || echo dry-run )）====="
echo "模块目录: $MODDIR"

# ---- ABI 判定（照原厂 customize.sh：ro.product.cpu.abilist / abilist32）----
# EN: ---- ABI detection (as in stock customize.sh: ro.product.cpu.abilist / abilist32) ----
ABILIST=$(getprop ro.product.cpu.abilist 2>/dev/null)
[ -z "$ABILIST" ] && ABILIST=$(getprop ro.system.product.cpu.abilist 2>/dev/null)
ABILIST32=$(getprop ro.product.cpu.abilist32 2>/dev/null)
[ -z "$ABILIST32" ] && ABILIST32=$(getprop ro.system.product.cpu.abilist32 2>/dev/null)
IS64BIT=false
case "$ABILIST" in *arm64-v8a*|*x86_64*) IS64BIT=true;; esac
echo "abilist=$ABILIST  abilist32=${ABILIST32:-<none>}  IS64BIT=$IS64BIT"
echo

# ---- 需要的库 + 符号（严格照原厂 customize.sh 的语义）----
# EN: ---- libraries + symbols needed (strictly following the stock customize.sh semantics) ----
# 原厂分两种检查：
# EN: The stock has two kinds of checks:
#   ① check_function：验符号（libhidlbase → getOrCreateCachedBinder；libutils → String16::operator=）
# EN: ① check_function: verify a symbol (libhidlbase → getOrCreateCachedBinder; libutils → String16::operator=)
#   ② find_file     ：只验存在性（原厂对 LIBS="libhidltransport.so libhwbinder.so" 就是这种）
# EN: ② find_file     : existence only (the stock does this for LIBS="libhidltransport.so libhwbinder.so")
provision libhidlbase.so "_ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE" /lib64
provision libutils.so    "_ZN7android8String16aSEOS0_"                                    /lib64
# 这两个原厂只查存在性（符号参数传空 → has_sym 只要文件存在就通过）
# EN: These two are only checked for existence by the stock (empty symbol argument → has_sym passes if the file exists)
provision libhidltransport.so "" /lib64
provision libhwbinder.so      "" /lib64

if [ -n "${ABILIST32:-}" ]; then
    echo
    provision libhidlbase.so "_ZN7android8hardware23getOrCreateCachedBinderEPNS_4hidl4base4V1_05IBaseE" /lib
    provision libutils.so    "_ZN7android8String16aSEOS0_"                                    /lib
fi

echo
echo "===== 完成 ====="
