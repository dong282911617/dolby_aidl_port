#!/system/bin/sh
# v333_snap：只读快照，G75 与 G100 通用（root shell）。不改设置、不重启、不 kill。输出先写 /data/local/tmp，再 cp 到 /sdcard/Download。
# EN: v333_snap: read-only snapshot, works on both G75 and G100 (root shell). Does not change settings, restart, or kill. Output first to /data/local/tmp, then copied to /sdcard/Download.
# 用法: sh v333_snap.sh <标签>      例: sh v333_snap.sh G75_ON    标签仅字母数字下划线
# EN: Usage: sh v333_snap.sh <label>      e.g. sh v333_snap.sh G75_ON    label may only be alphanumerics and underscore
TAG="${1:-SNAP}"; T=/data/local/tmp/v333_$TAG.txt
{
echo "== $TAG $(date '+%F %T') $(getprop ro.product.device) sdk=$(getprop ro.build.version.sdk)"
echo "-- 当前输出设备/音量(只读)"; dumpsys audio </dev/null 2>/dev/null | grep -iE 'STREAM_MUSIC|Current: |Devices: ' | head -8
echo "-- CSD/声级(Android14+ 才有；耳机连接时才有读数)"; dumpsys audio </dev/null 2>/dev/null | grep -iE 'csd|sound dose|momentary|mel ' | head -15
echo "-- audio_flinger: 最近的 AT 增益行(G db=AudioTrack 增益，不是 DAP 增益)"; dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -E 'AT::add|AT::remove|AT::' | tail -6
echo "-- audio_flinger: DAP 库与客户端"; dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -B1 -A8 -E 'Library (dap_mod|dvl)' | head -40
echo "-- 效果链(哪些 effect 挂在哪个线程/会话)"; dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -iE 'Effect chain|session|dap|dolby' | head -30
} > $T 2>&1
cp $T /sdcard/Download/v333_$TAG.txt 2>/dev/null; echo "已写 $T 与 /sdcard/Download/v333_$TAG.txt"; head -40 $T
