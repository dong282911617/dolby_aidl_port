#!/system/bin/sh
# ============================================================================
# conflict_precheck.sh —— 刷入时逐文件冲突预检 + 裁剪（S187）
# EN: conflict_precheck.sh — per-file conflict precheck + trimming at flash time (S187)
#
# 设计动机（用户提出、工程上正确的做法）：
# EN: Design motivation (user-proposed, and the engineering-correct approach):
#   KernelSU / Magisk 的 magic mount **只挂载模块目录里真实存在的文件**。
# EN:   KernelSU / Magisk magic mount **only mounts files that really exist in the module directory**.
#   所以「ROM 已有同名文件 → 不覆盖」最可靠、最干净的实现时机是【刷入时】
# EN:   So the most reliable and cleanest timing for 'ROM already has a file of the same name -> do not override' is at [flash time]:
#   就把该文件从模块目录里删掉，而不是开机后抢在 HAL 加载前 umount。
# EN:   delete that file from the module directory, instead of trying to umount after boot before the HAL loads.
#   后者根本抢不过——KSU 的挂载在 post-fs-data 之后才建立。
# EN:   The latter cannot win anyway — KSU's mounts are only established after post-fs-data.
#
# 策略（按文件分级，不是一刀切）：
# EN: Strategy (graded per file, not one-size-fits-all):
#   replace   引擎库：只认指纹。ROM 没有 → 安装；ROM 有且 md5 完全一致 → 跳过（本来一样）；
# EN:   replace   engine library: trust the fingerprint only. ROM lacks it -> install; ROM has it and md5 identical -> skip (already the same);
#             ROM 有但 md5 不同 → 跳过（绝不覆盖，改用 ROM 的；我们的硬编码偏移会失效，
# EN:             ROM has it but md5 differs -> skip (never override, use the ROM's; our hard-coded offsets become invalid,
#                                  运行时 engineLibTrusted 会自动降级为透传，不会崩）
# EN:                                     at runtime engineLibTrusted automatically degrades to passthrough, no crash)
#   keep      插件库（libdlbdap_aidl.so / libdlbvol.so）：文件名本模块独有，ROM 不可能有；
# EN:   keep      plugin library (libdlbdap_aidl.so / libdlbvol.so): the file name is unique to this module, a ROM cannot have it;
#             即便真有也说明是别的杜比实现，仍然不覆盖，且引擎整层放弃
# EN:             even if it does, that means another Dolby implementation; still do not override, and drop the whole engine layer
#   fill      补位库（libdapparamstorage / libdlbpreg / dms@1.0 等）：
# EN:   fill      filler library (libdapparamstorage / libdlbpreg / dms@1.0 etc.):
#             ROM 没有 → 补（不加引擎就缺依赖）；ROM 有 → 跳过，用 ROM 的
# EN:             ROM lacks it -> add (the engine would otherwise miss a dependency); ROM has it -> skip, use the ROM's
#   inject    配置文件（audio_effects*.xml）：归 audio_effects_provision.sh 管，
# EN:   inject    config file (audio_effects*.xml): handled by audio_effects_provision.sh,
#             它本来就是「采集 ROM 的再最小注入」，这里不重复处理
# EN:             which is by design 'collect the ROM's then inject the minimum'; not handled again here
#
# 用法：
# EN: Usage:
#   sh conflict_precheck.sh [--apply] [--rom DIR] [--moddir DIR]
#     不带 --apply = 只报告（dry-run），不删任何文件
# EN:     without --apply = report only (dry-run), delete no file
#     --rom DIR   指向已只读挂载的 ROM（/vendor 或 /system 的 erofs 镜像挂载点）
# EN:     --rom DIR   point at a read-only mounted ROM (/vendor or /system erofs image mount point)
#                 缺省时自己现场探测：/vendor，再退到 dm-4 只读挂载
# EN:                 when omitted it probes on the spot: /vendor, then falls back to the dm-4 read-only mount
# ============================================================================
set -u
APPLY=0
ROM=""
MODDIR=${MODDIR:-/data/adb/modules/dolby_aidl_port}
while [ $# -gt 0 ]; do
    case "$1" in
        --apply) APPLY=1 ;;
        --rom)   shift; ROM="${1:-}" ;;
        --moddir) shift; MODDIR="${1:-/data/adb/modules/dolby_aidl_port}" ;;
        *) echo "unknown arg: $1" >&2; exit 2 ;;
    esac
    shift
done

TAG="[precheck]"
say() { echo "$TAG $*"; }
hdr() { echo; echo "----- $* -----"; }

SYS=$MODDIR/system

# ---------------------------------------------------------------------------
# 定位「ROM 真实内容」的根
# EN: Locate the root of the 'real ROM content'
#   只读挂载 erofs 镜像是最可靠的（KSU 已把模块层叠在 /vendor 之上，
# EN:   a read-only mount of the erofs image is the most reliable (KSU has already stacked the module layer over /vendor,
#   直接看 /vendor 会看到我们自己的文件，等于自证）。
# EN:   looking at /vendor directly shows our own files — proving ourselves)
# ---------------------------------------------------------------------------
PEEK=""
CLEANUP=0
rom_root() {
    [ -n "$ROM" ] && [ -d "$ROM" ] && { echo "$ROM"; return 0; }
    # 现场探测：找 /vendor 的块设备，只读挂一份干净的
    # EN:   on-the-spot probe: find the /vendor block device and read-only mount a clean one
    _vdev=$(awk '$2=="/vendor"{print $1; exit}' /proc/mounts 2>/dev/null)
    if [ -n "$_vdev" ]; then
        _p=/data/local/tmp/.precheck_rom_$$
        mkdir -p "$_p" 2>/dev/null
        if mount -t erofs -o ro "$_vdev" "$_p" 2>/dev/null; then
            PEEK=$_p; CLEANUP=1
            echo "$_p"
            return 0
        fi
        rmdir "$_p" 2>/dev/null
    fi
    # 退路：/vendor 本身（可能混着模块层，但至少能判断「有没有」）
    # EN:   fallback: /vendor itself (may be mixed with the module layer, but at least tells 'present or not')
    [ -d /vendor ] && { echo "/vendor"; return 0; }
    return 1
}

RROOT=$(rom_root) || { say "FATAL 无法获取 ROM 只读视图，放弃（不改动任何文件）"; exit 3; }
cleanup() { [ "$CLEANUP" = 1 ] && umount "$RROOT" 2>/dev/null; PEEK=""; }
trap 'cleanup' EXIT INT TERM

say "模块目录 : $MODDIR"
say "ROM 视图 : $RROOT$([ "$CLEANUP" = 1 ] && echo '（临时只读挂载）')"
[ $APPLY = 1 ] && say "模式     : --apply（会真删冲突文件）" || say "模式     : dry-run（只报告）"

# ROM 视图有效性自证：必须能看到若干系统库，否则判定窥视失败
# EN: ROM view validity self-proof: must see a number of system libraries, otherwise the peek is judged failed
if [ ! -e "$RROOT/lib64/libutils.so" ] && [ ! -e "$RROOT/system/lib64/libutils.so" ]; then
    say "WARN ROM 视图里读不到 libutils.so，窥视可能无效 → 保守起见不改动任何文件"
    exit 3
fi

# 引擎库指纹（必须与 libdlbdap_aidl.so 里的 kEngineLibSize / kEngineLibFnv 对应）
# EN: engine library fingerprint (must match kEngineLibSize / kEngineLibFnv inside libdlbdap_aidl.so)
ENGINE_SIZE=1405056
ENGINE_MD5=bc32b213f4b1a80d4b99acd74a3fb39c

# ---------------------------------------------------------------------------
# 分级表： "<相对 /system/vendor 的路径>|<等级>"
# EN: grade table: "<path relative to /system/vendor>|<grade>"
# ---------------------------------------------------------------------------
TARGETS="
lib64/libswdap.so|replace
lib64/soundfx/libswdap.so|replace
lib64/soundfx/libdlbdap_aidl.so|keep
lib64/soundfx/libdlbvol.so|keep
lib64/soundfx/libdlbdap.so|fill
lib64/libdlbdsservice.so|fill
lib64/libdapparamstorage.so|fill
lib64/libdlbpreg.so|fill
lib64/libstagefrightdolby.so|fill
lib64/libstagefright_soft_ddpdec.so|fill
lib64/vendor.dolby.hardware.dms@1.0.so|fill
lib64/vendor.dolby.hardware.dms@1.0-impl.so|fill
bin/hw/vendor.dolby.hardware.dms@1.0-service|fill
"

# 结果累积
# EN: result accumulation
N_INSTALL=0; N_SKIP=0; N_MISSING=0
DROP_LIST=""
SKIPPED_ENGINE=0
CONFLICT_ENGINE=0

hdr "逐文件冲突判定"
for row in $TARGETS; do
    rel=${row%|*}
    kind=${row##*|}
    src=$SYS/vendor/$rel
    [ -e "$src" ] || { N_MISSING=$((N_MISSING+1)); continue; }
    romf=$RROOT/$rel
    # 兼容 --rom 指向带 system/ 前缀的树
    # EN:   compatible with --rom pointing at a tree with a system/ prefix
    [ -e "$romf" ] || romf=$RROOT/system/vendor/$rel

    if [ ! -e "$romf" ]; then
        say "  INSTALL  $rel  (ROM 无此文件 → 安装模块版)"
        N_INSTALL=$((N_INSTALL+1))
        continue
    fi

    # ROM 已有同名文件
    # EN:   ROM already has a file of the same name
    rs=$(stat -c %s "$romf" 2>/dev/null)
    rm5=$(md5sum "$romf" 2>/dev/null | cut -d' ' -f1)
    ms=$(stat -c %s "$src" 2>/dev/null)
    mm5=$(md5sum "$src" 2>/dev/null | cut -d' ' -f1)

    if [ "$rm5" = "$mm5" ]; then
        say "  SKIP     $rel  (ROM 已有且内容完全一致 → 没必要覆盖)"
        N_SKIP=$((N_SKIP+1))
        DROP_LIST="$DROP_LIST $rel"
        continue
    fi

    case "$kind" in
        replace)
            if [ "$rs" = "$ENGINE_SIZE" ] && [ "$rm5" = "$ENGINE_MD5" ]; then
                say "  SKIP     $rel  (ROM 版就是本模块同一份 → 跳过)"
                N_SKIP=$((N_SKIP+1))
                DROP_LIST="$DROP_LIST $rel"
            else
                say "  SKIP !!  $rel  (ROM 有自己的引擎库 size=$rs md5=${rm5%??????}… → 不覆盖)"
                say "           运行时指纹闸会判定不匹配并降级为透传（声音正常，无 Dolby 效果）"
                N_SKIP=$((N_SKIP+1))
                SKIPPED_ENGINE=1
                CONFLICT_ENGINE=1
                DROP_LIST="$DROP_LIST $rel"
            fi ;;
        keep)
            say "  SKIP !!  $rel  (本模块独有名却已存在 → ROM 已有别的杜比实现，不覆盖)"
            N_SKIP=$((N_SKIP+1))
            CONFLICT_ENGINE=1
            DROP_LIST="$DROP_LIST $rel" ;;
        *)
            say "  SKIP     $rel  (ROM 已有 → 用 ROM 的，模块版不装)"
            N_SKIP=$((N_SKIP+1))
            DROP_LIST="$DROP_LIST $rel" ;;
    esac
done

# ---------------------------------------------------------------------------
# 配置文件：只报告，交给 audio_effects_provision.sh 采集式改写
# EN: config file: report only, handed to audio_effects_provision.sh for collect-style rewrite
# ---------------------------------------------------------------------------
hdr "配置文件（由 audio_effects_provision.sh 采集式处理，此处仅报告）"
for rel in etc/audio_effects.xml etc/audio_effects_config.xml \
           etc/audio/sku_*/audio_effects_config.xml; do
    for f in $SYS/vendor/$rel; do
        [ -e "$f" ] || continue
        r=$f; r=${r#$SYS/vendor/}
        if [ -e "$RROOT/$r" ] || [ -e "$RROOT/system/vendor/$r" ]; then
            say "  ROM 已有 /vendor/$r → 以 ROM 的为底本做最小注入"
        else
            say "  ROM 无  /vendor/$r → 用模块自带的"
        fi
    done
done

# ---------------------------------------------------------------------------
# 执行裁剪
# EN: perform the trimming
# ---------------------------------------------------------------------------
hdr "汇总"
say "将安装 $N_INSTALL 项，跳过 $N_SKIP 项，模块内不存在 $N_MISSING 项"
[ -n "$DROP_LIST" ] && say "待移除清单:$DROP_LIST"

if [ "$CONFLICT_ENGINE" = 1 ]; then
    cat <<'EOM'

  ⚠ 本 ROM 自带 Dolby 组件，与本模块的引擎库不同源。
    按「不覆盖」原则，模块的引擎库不会被安装；libdlbdap_aidl.so 会因为
    拿不到可信的 libswdap.so 而自动降级为透传（音频正常，只是没有 Dolby 效果）。
    这是刻意的安全选择：硬编码偏移对别的 libswdap 版本无意义，强行使用会 SIGSEGV。

    若你确认想强行实验：开机后
      touch /data/vendor/dolby/engine_allow_mismatch
    再重启（风险自负，可能崩 audio HAL）。
EOM
fi

if [ $APPLY = 0 ]; then
    say "dry-run 结束，未改动任何文件。加 --apply 执行。"
    exit 0
fi

# ★ 无论有没有要移除的文件，都必须落盘结论：
# EN: ★ whether or not there are files to remove, the conclusion must be written to disk:
#   post-fs-data 的 S186 段与 check.sh 第 7 组都读这个文件。
# EN:   the S186 section of post-fs-data and group 7 of check.sh both read this file.
#   （S187 首版把它写在「有 DROP_LIST」的分支里，本机零冲突时永远不会生成 → bug）
# EN:   (the S187 first version wrote it inside the 'has DROP_LIST' branch, so with zero conflicts on this device it was never generated -> bug)
if [ "$CONFLICT_ENGINE" = 1 ]; then
    echo "conflict" > "$MODDIR/engine_state.txt" 2>/dev/null
    say "已写 engine_state.txt = conflict"
else
    echo "ok" > "$MODDIR/engine_state.txt" 2>/dev/null
    say "已写 engine_state.txt = ok"
fi

if [ -z "$DROP_LIST" ]; then
    say "无需移除任何文件。"
    cleanup
    trap - EXIT INT TERM
    exit 0
fi

n=0
for rel in $DROP_LIST; do
    src=$SYS/vendor/$rel
    [ -e "$src" ] || continue
    # 必须真正移出 system/ 树：KSU/Magisk 挂的是整个文件树，
    # EN:   must really move it out of the system/ tree: KSU/Magisk mounts the whole file tree,
    # 在 system/ 内改名同样会被挂上去，等于没处理。
    # EN:   renaming inside system/ would still be mounted — same as not handling it.
    mkdir -p "$MODDIR/.conflict_backup/$(dirname "$rel")" 2>/dev/null
    if mv -f "$src" "$MODDIR/.conflict_backup/$rel" 2>/dev/null; then
        n=$((n+1))
        say "  已移出 system 树: $rel → .conflict_backup/$rel"
    else
        say "  !! 移出失败: $rel"
    fi
done
say "共移出 $n 个文件（原件保存在 $MODDIR/.conflict_backup/，不会被挂载）"

cleanup
trap - EXIT INT TERM
exit 0
