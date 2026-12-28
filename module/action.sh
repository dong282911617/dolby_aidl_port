#!/system/bin/sh
# action.sh —— KSU 管理器里本模块的"操作"按钮：卸载前先点一下，把被屏蔽的系统自带杜比（如 Lunaris）当场还原。
# EN: action.sh — the "action" button of this module in the KSU manager: tap before uninstalling to restore the blocked built-in Dolby (e.g. Lunaris) on the spot.
# 为什么需要：卸载要等下次开机才收尾，而开机后一段时间里 pm 不可用，自动还原可能要等很久；
# EN: Why needed: uninstall only finishes at next boot, and pm is unavailable for a while after boot, so auto-restore may take a long time;
# 手机正常运行时 pm 是通的，所以先点这个按钮，再卸载并重启，重启后不用再等。
# EN: pm works while the phone is running normally, so tap this button first, then uninstall and reboot, no more waiting after the reboot.
# 点完不卸载也没事：下次开机模块会重新屏蔽它（记录会重新生成）。
# EN: Tapping it without uninstalling is fine: the module blocks it again at next boot (the record is regenerated).
MODDIR=${0%/*}
REC=/data/adb/gpro/iso_state.tsv
echo "GPro：还原系统自带杜比应用（Lunaris 等）"
if [ ! -s "$REC" ]; then
    echo "没有屏蔽记录，无需还原。"
    exit 0
fi
echo "记录："; cat "$REC"
ISO_WAIT=30 ISO_TRIES=12 MODDIR="$MODDIR" sh "$MODDIR/iso_takeover.sh" --restore
if [ -s "$REC" ]; then
    echo "!! 还原未成功（系统服务暂不可用）。请稍后（手机用一会儿）再点一次；日志：/data/local/tmp/dolby_iso_restore.log"
    exit 1
fi
echo "已还原。现在可以在 KSU 管理器卸载本模块并重启。"
echo "（若不卸载：下次开机本模块会重新屏蔽系统自带杜比。）"
echo "日志：/data/local/tmp/dolby_iso_restore.log"
exit 0
