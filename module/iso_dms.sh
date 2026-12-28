#!/system/bin/sh
# iso_dms.sh --stop —— 隔离模式下让位：停止 ROM 自带的 DMS init 服务（只 stop，不改 rc、不删文件）
# EN: iso_dms.sh --stop — yield in isolation mode: stop the ROM's built-in DMS init service (stop only, no rc change, no file deleted)
# 原因：我们覆盖了 /vendor/etc/dolby/dax-default.xml（DS1 格式），ROM 的 DMS 读它会解析失败。
# EN: Reason: we override /vendor/etc/dolby/dax-default.xml (DS1 format), the ROM's DMS fails to parse it.
# 卸载并重启后，DMS 按 ROM 默认自然回来（uninstall.sh 也会尝试 start）。
# EN: After uninstall and reboot, DMS comes back naturally per ROM defaults (uninstall.sh also tries to start it).
MODDIR=${MODDIR:-${0%/*}}
. "$MODDIR/iso_lib.sh"
LOG=$MODDIR/iso.log
log() { echo "$(date '+%m-%d %H:%M:%S') [iso-dms] $*" >> "$LOG" 2>/dev/null; }
case "${1:-}" in
    --stop)
        n=$(iso_detect_dms)
        [ -n "$n" ] || { log "未发现内置 DMS 服务，无需处理"; exit 0; }
        st=$(getprop "init.svc.$n" 2>/dev/null)
        case "$st" in
            stopped) log "DMS 服务 $n 已是 stopped" ;;
            *) stop "$n" >/dev/null 2>&1 || setprop ctl.stop "$n" 2>/dev/null
               log "已 stop $n（原状态=${st:-未起}）" ;;
        esac ;;
    *) echo "用法: sh iso_dms.sh --stop" >&2; exit 2 ;;
esac
exit 0
