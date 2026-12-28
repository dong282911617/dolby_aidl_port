#!/system/bin/sh
# hal_gate.sh v3.0 —— 决定是否应用 HAL 覆盖（vendor 库 + audio_effects 合并）
# EN: hal_gate.sh v3.0 — decide whether to apply the HAL override (vendor libs + audio_effects merge)
#
# 用法：
# EN: Usage:
#   sh hal_gate.sh            输出 GATE=APPLY|SKIP + VARIANT + 一行原因
# EN:   sh hal_gate.sh            outputs GATE=APPLY|SKIP + VARIANT + one-line reason
#   sh hal_gate.sh --verbose  额外打印检测值
# EN:   sh hal_gate.sh --verbose  also print the detected values
#
# 原则：刷入永远成功；这里只决定要不要落地覆盖。任何判据不过 → SKIP，不报错。
# EN: Principle: flashing always succeeds; this only decides whether to land the override. Any rule failing -> SKIP, no error.
#
# 判据（v3.0，按 the reviewer E1/E4 修正）：
# EN: Rules (v3.0, corrected per the reviewer E1/E4):
#   1) effect HAL 必须是 AIDL（service list 有 android.hardware.audio.effect.IFactory）
# EN: 1) effect HAL must be AIDL (service list has android.hardware.audio.effect.IFactory)
#   2) 能找到「服务 effect 的 HAL 进程」：cmdline 在 */bin/hw/ 且 maps 含 /vendor/lib64/soundfx/
# EN: 2) find 'the HAL process serving the effect': cmdline under */bin/hw/ and maps contains /vendor/lib64/soundfx/
#      （不能按进程名找：audioserver 是客户端、qtiaudiohalvendorextn 是 vendor 扩展）
# EN:    (do not find by process name: audioserver is a client, qtiaudiohalvendorextn is a vendor extension)
#   3) HAL 是 64 位
# EN: 3) HAL is 64-bit
#   4) 有匹配 variant：以 **/vendor** 的 effect-V<N> 为准（HAL 在这边），没有再看 /system
# EN: 4) a matching variant exists: use **/vendor**'s effect-V<N> as the truth (the HAL lives there); if none, look at /system
#   5) 引擎库依赖齐全（DAP 链）
# EN: 5) engine library dependencies are complete (DAP chain)
#   6) /vendor 能被模块覆盖
# EN: 6) /vendor can be overridden by the module
#
# 测试用覆盖（干跑）：
# EN: Test overrides (dry run):
#   GATE_FORCE_REASON=<原因>   强制 SKIP，用于验证每种原因都有对应处理
# EN:   GATE_FORCE_REASON=<reason>   force SKIP, to verify each reason has a matching handling
#   GATE_FORCE_VARIANT=<N>     强制选中某个 variant
# EN:   GATE_FORCE_VARIANT=<N>     force picking a variant
set -u
TAG="[dolby-gate]"
# v3.9.5：安装根目录。MODPATH 未导出时（卸载后重装、全新安装）回落到脚本自身所在目录，
# EN: v3.9.5: install root. When MODPATH is not exported (reinstall after uninstall, fresh install) fall back to the script's own directory,
# 不再硬编码 /data/adb/modules/dolby_aidl_port（那个目录在全新安装时并不存在）。
# EN: no longer hard-coding /data/adb/modules/dolby_aidl_port (that directory does not exist on a fresh install).
_SELF_DIR=$(cd "$(dirname "$0")" 2>/dev/null && pwd)
_GBASE="${MODPATH:-${_SELF_DIR:-/data/adb/modules/dolby_aidl_port}}"
VERBOSE=0
[ "${1:-}" = "--verbose" ] && VERBOSE=1
say() { [ "$VERBOSE" = 1 ] && echo "$TAG $*"; }
skip() { echo "GATE=SKIP"; echo "REASON=$1"; [ -n "${2:-}" ] && echo "SKIP_DETAIL=$2"; exit 0; }

# ---------- 判据 1：effect HAL 是 AIDL ----------
# EN: ---------- rule 1: effect HAL is AIDL ----------
say "== 1) effect HAL 类型"
if ! service list 2>/dev/null | grep -q 'android\.hardware\.audio\.effect\.IFactory'; then
    skip hidl_effect_hal "service list 里没有 audio.effect.IFactory（可能是 HIDL 或非 AIDL 架构）"
fi
say "   IFactory 存在"

# ---------- 判据 2：找服务 effect 的 HAL 进程 ----------
# EN: ---------- rule 2: find the HAL process serving the effect ----------
say "== 2) 定位 effect HAL 进程"
HAL_PID=""; HAL_BITS=""; HAL_EXE=""
for d in /proc/[0-9]*; do
    cmd=$( (tr '\0' ' ' < "$d/cmdline") 2>/dev/null )
    [ -z "$cmd" ] && continue
    exe=${cmd%% *}
    case "$exe" in
        */bin/hw/*) ;;
        *) continue ;;
    esac
    grep -q '/vendor/lib64/soundfx/' "$d/maps" 2>/dev/null || continue
    HAL_PID=$(basename "$d")
    HAL_EXE=$exe
    cls=$(dd if="$d/exe" bs=1 skip=4 count=1 2>/dev/null | od -An -tu1 2>/dev/null | tr -d ' ')
    [ "$cls" = "2" ] && HAL_BITS=64 || HAL_BITS=32
    break
done
if [ -z "$HAL_PID" ]; then
    skip no_effect_hal_proc "找不到加载 /vendor/lib64/soundfx 的 */bin/hw 进程"
fi
say "   pid=$HAL_PID bits=$HAL_BITS exe=$HAL_EXE"

# ---------- 判据 3：64 位 ----------
# EN: ---------- rule 3: 64-bit ----------
say "== 3) HAL 位数"
if [ "$HAL_BITS" != "64" ]; then
    skip arm32_no_hidl "effect HAL 是 ${HAL_BITS} 位（暂不支持 32 位 HAL；惰性安装，不改系统）"
fi

# ---------- 判据 4：variant 选择（以 vendor 为准）----------
# EN: ---------- rule 4: variant selection (vendor is the truth) ----------
say "== 4) variant 选择"
maxver() {   # $1=目录  → 输出最高 N
# EN: maxver() {   # $1=directory  -> print the highest N
    _m=-1
    for _f in "$1"/android.hardware.audio.effect-V*-ndk.so; do
        [ -e "$_f" ] || continue
        _n=$(basename "$_f" | sed -e 's/^android\.hardware\.audio\.effect-V//' -e 's/-ndk\.so$//')
        case "$_n" in ''|*[!0-9]*) continue ;; esac
        [ "$_n" -gt "$_m" ] && _m=$_n
    done
    echo "$_m"
}
VEN_V=$(maxver /vendor/lib64)
SYS_V=$(maxver /system/lib64)
# 干跑覆盖（验证「vendor 老、system 新」的场景，例如 uwuAOSP A17：vendor=V2 system=V4）
# EN: dry-run override (verify the 'old vendor, new system' case, e.g. uwuAOSP A17: vendor=V2 system=V4)
[ -n "${GATE_FORCE_VENDOR_V:-}" ] && VEN_V=$GATE_FORCE_VENDOR_V
[ -n "${GATE_FORCE_SYSTEM_V:-}" ] && SYS_V=$GATE_FORCE_SYSTEM_V
TARGET_V=$VEN_V
[ "$TARGET_V" -lt 0 ] && TARGET_V=$SYS_V
say "   vendor=V$VEN_V system=V$SYS_V → 目标=V$TARGET_V"
# ---- v3.8.1：已实测组合表（优先于"以 vendor 为准"的通用规则）----
# EN: ---- v3.8.1: measured-combination table (takes precedence over the generic 'vendor is the truth' rule) ----
# 背景：通用规则取 vendor 的 effect 版本为上限。但 vendor 旧（HAL 加载 effect-V2）而 framework 新
# EN: Background: the generic rule caps at the vendor effect version. But on ROMs where vendor is old (HAL loads effect-V2) while framework is new
# （system 有 effect-V4）的 ROM 上，实测稳定的是 effect-V3_types-V4 变体；V2 变体在这类机器上从未验证。
# EN: (system has effect-V4), what measured stable is the effect-V3_types-V4 variant; the V2 variant was never verified on such machines.
# 格式 "vendor:system:variant"；只在 vendor/system 与表项完全一致、且包内确有该 variant 时才改写目标。
# EN: Format "vendor:system:variant"; only rewrites the target when vendor/system match a table row exactly and the package really has that variant.
#   2:4:3  moto g100 portov / uwuAOSP A17（vendor=V2 system=V4）：V3_types-V4，2026-12-07~12-11 多轮实测稳定
# EN:   2:4:3  moto g100 portov / uwuAOSP A17 (vendor=V2 system=V4): V3_types-V4, measured stable over multiple rounds 2026-12-07~12-11
# v3.9.1：格式 "vendor:system:N:M" = effect-V<N>_types-V<M> 的精确目录名（types 无法在运行期探测，所以写进表里）。
# EN: v3.9.1: format "vendor:system:N:M" = the exact directory name effect-V<N>_types-V<M> (types cannot be probed at runtime, so it is written in the table).
#   2:4:3:4  moto g100 portov / uwuAOSP A17（vendor=V2 system=V4）：effect-V3_types-V4，2026-12-07~12-12 多轮实测稳定
# EN:   2:4:3:4  moto g100 portov / uwuAOSP A17 (vendor=V2 system=V4): effect-V3_types-V4, measured stable over multiple rounds 2026-12-07~12-12
# 新机型验证稳定后在这里加一行；没有命中的环境默认 SKIP（惰性安装：刷入成功但不改任何系统文件、不会引起启动问题）。
# EN: Add a line here once a new model is verified stable; an environment with no hit defaults to SKIP (lazy install: flash succeeds without changing any system file, no boot problems).
# 测试者可创建 /data/adb/dolby_allow_unverified 后重新刷入，放行未验证环境（走通用选择规则，风险自负）。
# EN: A tester can create /data/adb/dolby_allow_unverified and re-flash to let an unverified environment through (generic selection rule applies, at own risk).
VERIFIED_MAP="2:4:3:4"
EXACT_D=""
for _e in $VERIFIED_MAP; do
    _vv=${_e%%:*}; _r=${_e#*:}; _sv=${_r%%:*}; _r=${_r#*:}; _bv=${_r%%:*}; _tv=${_r#*:}
    if [ "$VEN_V" = "$_vv" ] && [ "$SYS_V" = "$_sv" ]; then
        _d="$_GBASE/variants/effect-V${_bv}_types-V${_tv}"
        if [ -d "$_d" ]; then
            say "   命中已实测组合 vendor=V$_vv system=V$_sv → effect-V${_bv}_types-V${_tv}"
            TARGET_V=$_bv; EXACT_D=$_d; EXACT_N=$_bv
            break
        fi
    fi
done
# ---- v3.9.8：隔离模式（ROM 自带原生杜比栈）：没有「已实测」组合，必须放行文件；变体镜像系统杜比库的 AIDL 链接版本 ----
# EN: ---- v3.9.8: isolation mode (ROM ships its own Dolby stack): no 'measured' combination, so a file must let it through; the variant mirrors the AIDL link version of the system Dolby library ----
ISO_D=""
if [ -f "$_GBASE/iso_lib.sh" ]; then
    . "$_GBASE/iso_lib.sh"
    if iso_wanted; then
        EXACT_D=""
        _m=""
        # CAND7：默认走通用规则（vendor 最高 effect 版本）。镜像 ROM 杜比库版本（CAND6 做法）只在 /data/adb/gpro/iso_mirror 存在时启用
        # EN:         # CAND7: default to the generic rule (vendor highest effect version). Mirroring the ROM Dolby library version (CAND6) is enabled only when /data/adb/gpro/iso_mirror exists
        [ -f /data/adb/gpro/iso_mirror ] && _m=$(iso_mirror_variant)
        if [ -n "$_m" ] && [ -d "$_GBASE/variants/$_m" ] && [ -d "$_GBASE/iso/variants/$_m" ]; then
            ISO_D=$_m
            say "   隔离模式：镜像系统杜比库的 AIDL 版本 → $ISO_D"
        else
            say "   隔离模式：走通用规则（以 vendor 最高 effect 版本为上限）"
        fi
    fi
fi
if [ -z "$EXACT_D" ]; then
    if [ -f /data/adb/dolby_allow_unverified ] || [ "${GATE_ALLOW_UNVERIFIED:-}" = "1" ]; then
        say "   未命中已实测组合，但已放行（allow_unverified）→ 通用规则"
    else
        skip unverified_env "vendor effect=V$VEN_V system effect=V$SYS_V 不在已实测表中；惰性安装（不改系统）。要试请 touch /data/adb/dolby_allow_unverified 后重刷，并把结果反馈以便入表"
    fi
fi
if [ "$TARGET_V" -lt 0 ]; then
    skip no_aidl_variant "vendor/system 都没有 android.hardware.audio.effect-V*-ndk.so"
fi

# 可用 variant：模块目录下 variants/effect-V<N>_types-V<M>
# EN: available variants: variants/effect-V<N>_types-V<M> under the module directory
AVAIL=""
for d in "$_GBASE"/variants/effect-V*_types-V*; do
    [ -d "$d" ] || continue
    n=$(basename "$d" | sed -e 's/^effect-V//' -e 's/_types-V[0-9]*$//')
    case "$n" in ''|*[!0-9]*) continue ;; esac
    [ "$n" -le "$TARGET_V" ] && AVAIL="$AVAIL $n:$d"
done
# 取 ≤ 目标 的最高
# EN: pick the highest <= target
BEST_N=-1; BEST_D=""
for pair in $AVAIL; do
    n=${pair%%:*}; d=${pair#*:}
    [ "$n" -gt "$BEST_N" ] && BEST_N=$n && BEST_D=$d
done
[ -n "$EXACT_D" ] && { BEST_N=$EXACT_N; BEST_D=$EXACT_D; }
if [ -n "$ISO_D" ]; then
    BEST_D="$_GBASE/variants/$ISO_D"
    BEST_N=${ISO_D#effect-V}; BEST_N=${BEST_N%%_*}
fi
if [ -n "${GATE_FORCE_VARIANT:-}" ]; then
    BEST_N=$GATE_FORCE_VARIANT
    BEST_D=""
    for d in "$_GBASE"/variants/effect-V${BEST_N}_types-V*; do
        [ -d "$d" ] && BEST_D=$d && break
    done
    say "   强制 variant=V$BEST_N"
fi
if [ "$BEST_N" -lt 0 ] || [ -z "$BEST_D" ]; then
    skip no_aidl_variant "没有 ≤ V$TARGET_V 的 variant（可用：$AVAIL）"
fi
VARIANT_NAME=$(basename "$BEST_D")
say "   选中 $VARIANT_NAME"

# ---------- 判据 5：引擎库依赖（DAP 链）----------
# EN: ---------- rule 5: engine library dependencies (DAP chain) ----------
say "== 5) 引擎库依赖"
VBASE="$_GBASE/system/vendor/lib64"
[ -d "$VBASE" ] || VBASE=/vendor/lib64
MISSING=""
for lib in libswdap.so libdlbdsservice.so libdmsiface.so impl_p.so libhidlbdlb.so; do
    [ -f "$VBASE/$lib" ] || MISSING="$MISSING $lib"
done
if [ -n "$MISSING" ]; then
    skip "missing_dep:$MISSING" "DAP 链库缺失"
fi
say "   DAP 链库齐全"

# ---------- 判据 6：/vendor 可覆盖 ----------
# EN: ---------- rule 6: /vendor can be overridden ----------
say "== 6) overlay 能力"
if [ ! -d /data/adb/modules ]; then
    skip vendor_not_overlayable "没有模块系统（/data/adb/modules 不存在）"
fi
if [ -L /vendor/lib64 ]; then
    say "   /vendor/lib64 是符号链接 → $(readlink -f /vendor/lib64)"
fi

# ---------- 判据 7：audio_effects.xml 占用检查 ----------
# EN: ---------- rule 7: audio_effects.xml occupancy check ----------
say "== 7) audio_effects.xml 占用"
OWNER=""
for f in /data/adb/modules/*/system/*/etc/audio_effects*.xml; do
    [ -f "$f" ] || continue
    case "$f" in
        *dolby_aidl_port*) continue ;;
        *dolby_dax312_aidl*|*dolby_aidl_new*|*dolby_dms_sepolicy*) continue ;;
    esac
    OWNER="$OWNER $f"
done
if [ -n "$OWNER" ]; then
    skip "xml_owned_by:$OWNER" "audio_effects.xml 被其它模块占用（不抢）"
fi
say "   未被占用"

# ---------- 强制 SKIP（测试用）----------
# EN: ---------- forced SKIP (test use) ----------
[ -n "${GATE_FORCE_REASON:-}" ] && skip "$GATE_FORCE_REASON" "GATE_FORCE_REASON 强制"

echo "GATE=APPLY"
echo "VARIANT=$VARIANT_NAME"
echo "HAL_PID=$HAL_PID"
echo "REASON=effect HAL 为 AIDL、${HAL_BITS} 位，vendor effect=V$VEN_V，选用 $VARIANT_NAME"
exit 0
