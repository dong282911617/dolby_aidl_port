#!/system/bin/sh
# ============================================================================
# module_takeover.sh v1.1 —— 其他 Dolby「模块」级接管（记录制）
# EN: module_takeover.sh v1.1 — module-level takeover of other Dolby 'modules' (record-based)
#
# v1.1 相对 v1.0 的改动（the reviewer V187 审查意见，四点）：
# EN: Changes in v1.1 vs v1.0 (four points from the reviewer V187 review):
#   ① 名字匹配去掉 dax，只留 dolby / swdap
# EN: ① name matching drops dax, keeps only dolby / swdap
#   ② 整条删除「带 vendor 音效配置就算候选」判据（会误伤 ViPER / JamesDSP 等）
# EN: ② the whole 'has vendor audio config = candidate' rule is removed (it would wrongly hit ViPER / JamesDSP etc.)
#   ③ 补全 32 位与 system 库目录下的引擎文件路径
# EN: ③ completed the engine file paths in the 32-bit and system library directories
#   ④ restore 时恢复失败的行写回记录，不无条件清空（否则下次无从恢复）
# EN: ④ on restore, a line that failed to restore is written back to the record, not emptied unconditionally (otherwise it cannot be restored next time)
#
# 设计要点（v1.0 起）：
# EN: Design points (since v1.0):
#   · 只在门禁 APPLY 时接管；只写 disable 文件，绝不删除任何模块/文件内容
# EN: · takeover only when the gate says APPLY; only write the disable file, never delete any module/file content
#   · 我们写过的每一个 disable 都记在【模块目录之外】的清单里
# EN: · every disable we write is recorded in a list OUTSIDE the module directory
#   · 卸载时只删清单里标 ours 的那几个
# EN: · on uninstall only the entries marked ours in the list are deleted
#   · 别人的 disable（用户手动禁用、与其他模块冲突）一律不碰、不记录
# EN: · other people's disables (user manual disable, conflicts with other modules) are never touched or recorded
#
# 记录格式（TSV）：<模块名>\t<ours>\t<unix时间>\t<来源 apply|prev>
# EN: Record format (TSV): <module name>\t<ours>\t<unix time>\t<source apply|prev>
# 权威记录：/data/adb/dolby_mtakeover.tsv（模块目录之外，升级/卸载都不丢）
# EN: Authoritative record: /data/adb/dolby_mtakeover.tsv (outside the module directory; survives upgrade/uninstall)
#
# 用法：
# EN: Usage:
#   MODDIR=<模块目录> SELF_ID=<本模块 id> sh module_takeover.sh --apply
# EN:   MODDIR=<module dir> SELF_ID=<this module id> sh module_takeover.sh --apply
#   MODDIR=<模块目录> sh module_takeover.sh --restore
# EN:   MODDIR=<module dir> sh module_takeover.sh --restore
#   sh module_takeover.sh --check
# EN:   sh module_takeover.sh --check
# ============================================================================
set -u
SELF_ID=${SELF_ID:-dolby_aidl_port}
MODDIR=${MODDIR:-/data/adb/modules/dolby_aidl_port}
MODROOT=${MODROOT:-/data/adb/modules}
MTSV=${MTSV:-/data/adb/dolby_mtakeover.tsv}
SNAP=$MODDIR/disabled_modules.txt
LOG=$MODDIR/module_takeover.log
TAB=$(printf '\t')

log() { echo "$(date '+%m-%d %H:%M:%S') [mtakeover] $*" >> "$LOG" 2>/dev/null; }

# ---------- 判据：这是不是一个「会和我们抢 Dolby 的模块」 ----------
# EN: ---------- rule: is this a 'module that would compete with us for Dolby' ----------
# 只认两件事，任一命中即算（全部排除本模块自己）：
# EN: Only two things count; either match qualifies (all of them exclude this module itself):
#   ① 模块名含 dolby / swdap（不区分大小写）
# EN: ① the module name contains dolby / swdap (case-insensitive)
#   ② 模块里带 Dolby 自己的引擎/插件库（32 位、64 位、system 三处都查）
# EN: ② the module carries Dolby's own engine/plugin libraries (checked in all three: 32-bit, 64-bit, system)
# ★ 刻意不认：
# EN: ★ Deliberately not accepted:
#   · 名字含 dax（有大量与 Dolby 无关的模块用这个词）
# EN: · a name containing dax (many modules unrelated to Dolby use that word)
#   · 带 vendor audio_effects 配置（ViPER / JamesDSP 等也会带，会误伤）
# EN: · carrying a vendor audio_effects config (ViPER / JamesDSP etc. also carry one; would be a false hit)
is_candidate() {
    _d=$1
    _n=$(basename "$_d")
    [ "$_n" = "$SELF_ID" ] && return 1
    [ -f "$_d/module.prop" ] || return 1
    _lc=$(echo "$_n" | tr 'A-Z' 'a-z')
    case "$_lc" in
        *dolby*|*swdap*) return 0 ;;
    esac
    for _p in \
        "$_d"/system/vendor/lib64/soundfx/libdlbdap* \
        "$_d"/system/vendor/lib64/soundfx/libswdap* \
        "$_d"/system/vendor/lib64/soundfx/libdlbvol* \
        "$_d"/system/vendor/lib/soundfx/libdlbdap* \
        "$_d"/system/vendor/lib/soundfx/libswdap* \
        "$_d"/system/vendor/lib/soundfx/libdlbvol* \
        "$_d"/system/lib64/soundfx/libdlbdap* \
        "$_d"/system/lib64/soundfx/libswdap* \
        "$_d"/system/lib/soundfx/libdlbdap* \
        "$_d"/system/lib/soundfx/libswdap* ; do
        [ -e "$_p" ] && return 0
    done
    return 1
}

MODE=${1:---check}

case "$MODE" in
--check)
    echo "== 记录 =="
    if [ -f "$MTSV" ]; then sed 's/^/  /' "$MTSV"; else echo "  （无）"; fi
    echo "== 候选模块 =="
    for d in "$MODROOT"/*; do
        [ -d "$d" ] || continue
        is_candidate "$d" || continue
        n=$(basename "$d")
        if [ -f "$d/disable" ]; then
            _o=$(awk -F'\t' -v m="$n" '$1==m && $2=="ours"{print "ours"; exit}' "$MTSV" 2>/dev/null)
            [ "$_o" = "ours" ] && echo "  $n  disable（本模块写）" || echo "  $n  disable（非本模块写）"
        else
            echo "  $n  未禁用"
        fi
    done
    exit 0
    ;;
--restore)
    log "===== restore ====="
    if [ -f "$MTSV" ]; then
        KEEP=$MODDIR/.mtsv.keep
        : > "$KEEP" 2>/dev/null
        while IFS="$TAB" read -r _n _ours _ts _src; do
            [ -n "${_n:-}" ] || continue
            [ "$_ours" = "ours" ] || continue
            _d="$MODROOT/$_n"
            # 模块已不存在 / disable 已不在 → 视为已完成，不必保留
            # EN: module no longer exists / disable file gone -> treat as done, no need to keep
            if [ ! -d "$_d" ] || [ ! -f "$_d/disable" ]; then
                log "  跳过（已不存在或已无 disable）: $_n"
                continue
            fi
            if rm -f "$_d/disable" 2>/dev/null; then
                log "  已恢复模块: $_n"
            else
                log "  !! 恢复失败，保留记录: $_n"
                printf '%s\t%s\t%s\t%s\n' "$_n" "$_ours" "$_ts" "$_src" >> "$KEEP"
            fi
        done < "$MTSV"
        if [ -s "$KEEP" ]; then
            mv -f "$KEEP" "$MTSV" 2>/dev/null
            log "  有失败项，记录保留 $(wc -l < "$MTSV" 2>/dev/null | tr -d ' ') 条"
        else
            rm -f "$KEEP" "$MTSV" 2>/dev/null
            log "  全部成功，记录已清除"
        fi
    else
        log "  无记录，无需恢复"
    fi
    exit 0
    ;;
--apply) : ;;
*) echo "usage: sh module_takeover.sh [--apply|--restore|--check]" >&2; exit 2 ;;
esac

# ---------- apply ----------
log "===== apply ====="
TMP=$MODDIR/.mtsv.tmp
: > "$TMP" 2>/dev/null
: > "$SNAP" 2>/dev/null

if [ -f "$MTSV" ]; then
    cat "$MTSV" >> "$TMP" 2>/dev/null
    log "  继承旧记录 $(wc -l < "$MTSV" 2>/dev/null | tr -d ' ') 条"
fi

for d in "$MODROOT"/*; do
    [ -d "$d" ] || continue
    is_candidate "$d" || continue
    n=$(basename "$d")
    prev=$(awk -F'\t' -v m="$n" '$1==m && $2=="ours"{print "ours"; exit}' "$TMP" 2>/dev/null)

    if [ -f "$d/disable" ]; then
        if [ "$prev" = "ours" ]; then
            log "  保留（此前由本模块禁用）: $n"
            printf '%s\tours\n' "$n" >> "$SNAP"
        else
            log "  跳过（disable 不是本模块写的，不碰）: $n"
        fi
        continue
    fi

    if : > "$d/disable" 2>/dev/null; then
        printf '%s\tours\t%s\tapply\n' "$n" "$(date +%s)" >> "$TMP"
        printf '%s\tours\n' "$n" >> "$SNAP"
        log "  已禁用: $n"
    else
        log "  !! 写 disable 失败: $n"
    fi
done

awk -F'\t' '!seen[$1]++' "$TMP" > "$TMP.u" 2>/dev/null && mv -f "$TMP.u" "$TMP" 2>/dev/null
if [ -s "$TMP" ]; then
    cat "$TMP" > "$MTSV" 2>/dev/null
    log "  记录写入 $MTSV（$(wc -l < "$MTSV" 2>/dev/null | tr -d ' ') 条）"
else
    rm -f "$MTSV" 2>/dev/null
    log "  无需禁用的模块"
fi
rm -f "$TMP" "$TMP.u" 2>/dev/null
exit 0
