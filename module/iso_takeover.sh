#!/system/bin/sh
# iso_takeover.sh —— 隔离模式下屏蔽系统自带杜比「应用」，并可精确还原（v3.9.8）
# EN: iso_takeover.sh — block the system's own Dolby "apps" in isolation mode, with exact restore (v3.9.8)
#   --apply    对每个系统杜比包：记录原始 enabled 值（0/1）→ pm disable-user；已记录的不重复记录
# EN:   --apply    for each system Dolby package: record the original enabled value (0/1) -> pm disable-user; already recorded ones are not re-recorded
#   --restore  按记录还原：原值 0 → pm default-state；1 → pm enable；只在当前仍是 3（我们禁的）时才动
# EN:   --restore  restore per record: original 0 -> pm default-state; 1 -> pm enable; only act when the current value is still 3 (what we disabled)
#   --status   只列出记录与现状
# EN:   --status   list records and current state only
# 记录文件在模块目录之外（/data/adb/gpro/iso_state.tsv），升级/卸载流程都能读到。
# EN: The record file lives outside the module dir (/data/adb/gpro/iso_state.tsv), readable by both upgrade and uninstall flows.
# 绝不删除任何文件，绝不 force-stop，绝不动 DMS（DMS 由 iso_dms.sh 管）。
# EN: Never deletes any file, never force-stop, never touches DMS (DMS is handled by iso_dms.sh).
MODDIR=${MODDIR:-${0%/*}}
. "$MODDIR/iso_lib.sh"
LOG=$MODDIR/iso.log
log() { echo "$(date '+%m-%d %H:%M:%S') [iso-takeover] $*" >> "$LOG" 2>/dev/null; }
TAB=$(printf '\t')

wait_pm() {
    i=0
    while ! iso_pm_ready; do
        i=$((i+1)); [ $i -gt ${ISO_WAIT:-300} ] && return 1; sleep 2
    done
    return 0
}
rec_has() { [ -f "$ISO_REC" ] && grep -q "^$1$TAB" "$ISO_REC"; }
rec_get() { sed -n "s/^$1$TAB\([0-9]*\)$TAB.*/\1/p" "$ISO_REC" 2>/dev/null | head -1; }
rec_del() { [ -f "$ISO_REC" ] || return 0; grep -v "^$1$TAB" "$ISO_REC" > "$ISO_REC.tmp" 2>/dev/null; cat "$ISO_REC.tmp" > "$ISO_REC"; rm -f "$ISO_REC.tmp"; }

do_apply() {
    mkdir -p "$GPRO_STATE" 2>/dev/null
    wait_pm || { log "pm 不可用（等待超时），本次不动；service.sh 下次开机会重试"; return 0; }
    n=0
    for p in $(iso_list_pkgs); do
        st=$(iso_pkg_enabled "$p")
        if rec_has "$p"; then
            # 升级/重复执行：不覆盖原始记录；若被别人重新启用则再禁一次
            # EN: upgrade / repeated run: do not overwrite the original record; if someone re-enabled it, disable it again
            case "$st" in 0|1) pm </dev/null disable-user --user 0 "$p" >/dev/null 2>&1; log "已记录包 $p 当前 enabled=$st → 再次 disable-user" ;; *) log "已记录包 $p 当前 enabled=$st，保持" ;; esac
            continue
        fi
        case "$st" in
            0|1)
                printf '%s\t%s\t%s\n' "$p" "$st" "$(date '+%m-%d %H:%M:%S')" >> "$ISO_REC"
                if pm </dev/null disable-user --user 0 "$p" >/dev/null 2>&1; then
                    log "已屏蔽 $p（原 enabled=$st，已记录）→ 现 enabled=$(iso_pkg_enabled "$p")"
                    n=$((n+1))
                else
                    log "!! pm disable-user $p 失败，撤销记录"; rec_del "$p"
                fi ;;
            *) log "跳过 $p：当前 enabled=${st:-取不到}（不是 0/1，不是我们该动的）" ;;
        esac
    done
    log "apply 完成，本次屏蔽 $n 个"
}

do_restore() {
    # 恢复日志同时写到模块目录之外（卸载后模块目录会被删，/data/local/tmp 里的副本才能事后查）
    # EN: the restore log is also written outside the module dir (the module dir is deleted after uninstall, only the copy in /data/local/tmp can be checked later)
    RLOG=/data/local/tmp/dolby_iso_restore.log
    rlog() { log "$*"; echo "$(date '+%m-%d %H:%M:%S') [iso-restore] $*" >> "$RLOG" 2>/dev/null; }
    [ -f "$ISO_REC" ] || { rlog "无记录，无需还原"; return 0; }
    wait_pm || { rlog "!! pm 不可用，无法还原；记录保留在 $ISO_REC"; return 1; }
    cp -f "$ISO_REC" "$ISO_REC.snap" 2>/dev/null
    while IFS="$TAB" read -r p orig _t; do
        [ -n "$p" ] || continue
        cur=$(iso_pkg_enabled "$p")
        if [ -z "$cur" ]; then
            # 取不到状态：可能是包真不存在，也可能是服务暂时失败；不丢记录，保留给下次
            # EN: state unavailable: the package may really not exist, or the service failed temporarily; do not drop the record, keep it for next time
            rlog "!! 取不到 $p 的 enabled（包不存在或服务暂不可用），记录保留，本次不动"; continue
        fi
        if [ "$cur" != "3" ]; then
            rlog "包 $p 当前 enabled=${cur:-?}（不是我们禁的 3），不动，丢弃记录"; rec_del "$p"; continue
        fi
        case "$orig" in 0|1) : ;; *) rlog "!! 记录值异常($orig)，不动 $p"; continue ;; esac
        # 重试（真机 pm/binder 偶发失败；开机早期 package 服务也可能还没稳）：最多 8 次，每次间隔 4 秒，每次都把 pm 的输出记下来
        # EN: retry (pm/binder fails occasionally on real devices; early in boot the package service may not be stable yet): at most 8 times, 4 seconds apart, record pm's output each time
        try=0; now=$cur
        while [ $try -lt ${ISO_TRIES:-60} ]; do
            try=$((try+1))
            case "$orig" in
                0) out=$(pm </dev/null default-state --user 0 "$p" 2>&1) ;;
                1) out=$(pm </dev/null enable --user 0 "$p" 2>&1) ;;
            esac
            now=$(iso_pkg_enabled "$p")
            if [ "$now" = "$orig" ] || [ $try -le 6 ] || [ $((try % 12)) -eq 0 ]; then
                rlog "第 $try 次：pm 输出=[$(echo "$out" | head -2 | tr '\n' ' ')] → enabled=${now:-取不到}"
            fi
            if [ "$now" != "$orig" ] && { [ $try -eq 1 ] || [ $((try % 24)) -eq 0 ]; }; then
                rlog "诊断：uptime=$(cut -d' ' -f1 /proc/uptime) boot=$(getprop sys.boot_completed) ce0=$(getprop sys.user.0.ce_available) system_server=$(pidof system_server) pkgsvc=[$(service check package 2>&1 | head -1)] amsvc=[$(service check activity 2>&1 | head -1)]"
                for f in /dev/binderfs/binder_logs/failed_transaction_log /sys/kernel/debug/binder/failed_transaction_log; do
                    [ -r "$f" ] && rlog "诊断：$f 末 3 行：$(tail -n 3 "$f" 2>&1 | tr '\n' '|')"
                done
            fi
            [ "$now" = "$orig" ] && break
            sleep 5
        done
        if [ "$now" = "$orig" ]; then
            rlog "已还原 $p：enabled $cur → $now（与原始值一致）"; rec_del "$p"
        else
            rlog "!! 还原 $p 失败：enabled=$now，原始=$orig；记录保留（不会被清理），将在后续开机重试"
        fi
    done < "$ISO_REC.snap"
    rm -f "$ISO_REC.snap"
    [ -s "$ISO_REC" ] || rm -f "$ISO_REC"
    [ -f "$ISO_REC" ] && return 1
    return 0
}

do_status() {
    echo "== 记录 ($ISO_REC)"; cat "$ISO_REC" 2>/dev/null
    echo "== 现状"; for p in $(iso_list_pkgs); do echo "$p enabled=$(iso_pkg_enabled "$p")"; done
}

case "${1:-}" in
    --apply)   do_apply ;;
    --restore) do_restore ;;
    --status)  do_status ;;
    *) echo "用法: sh iso_takeover.sh --apply|--restore|--status" >&2; exit 2 ;;
esac
exit 0
