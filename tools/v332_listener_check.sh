#!/system/bin/sh
# v332_listener_check：只读（G100，root shell）。输出写 /data/local/tmp 后 cp 到 /storage。
# EN: v332_listener_check: read-only (G100, root shell). Output written to /data/local/tmp then copied to /storage.
T=/data/local/tmp/v332_listener.txt
{
echo "== $(date '+%F %T')"
echo "-- soundfx 里的 dlbvol 相关库"; ls -l /vendor/lib64/soundfx/ 2>/dev/null | grep -iE 'dlbvol|dlbdap|swdap'
echo "-- 各 audio_effects*.xml 中 listener/dvl 相关行"
for f in /vendor/etc/audio_effects*.xml /vendor/etc/audio/audio_effects*.xml /vendor/etc/audio_effects*.conf /system/etc/audio_effects*.xml; do [ -f $f ] && { echo "## $f"; grep -nE 'listener|dvl|dlbvol' $f | head -20; }; done
echo "-- 本机日志里 EffectsConfig 对 listener 的报错条数"; logcat -d 2>/dev/null | grep -E 'EffectsConfig' | grep -ciE 'listener|dlbvol|dvl'
logcat -d 2>/dev/null | grep -E 'EffectsConfig' | grep -iE 'listener|dlbvol|dvl' | head -8
} > $T 2>&1
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port; cp $T $D/v324/V332_listener.txt; cat $T
