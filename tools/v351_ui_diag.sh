#!/system/bin/sh
# v351_ui_diag.sh —— 只读诊断：Dolby UI "正在加载/切不了档位"。不改任何文件、不改 KSU 配置、不重启任何东西。
# EN: v351_ui_diag.sh — read-only diagnosis: Dolby UI "loading / cannot switch profile". Changes no file, no KSU config, restarts nothing.
# 用法: sh v351_ui_diag.sh <TAG> <秒数，默认 30>
# EN: Usage: sh v351_ui_diag.sh <TAG> <seconds, default 30>
# 流程: ① 抓当前音频路由(是否有 USB 设备) ② 抓 dolbyui 与 daxservice 的挂载命名空间对比 ③ 只读 hexdump allowlist 里 dolbyui 条目
# EN: Flow: a) capture the current audio routing (any USB device) b) compare the mount namespace of dolbyui vs daxservice c) read-only hexdump of the dolbyui entry in the allowlist
#       ④ 开始计时后，请用户在手机上点一次"切换档位"，脚本结束时取这段时间的相关日志。
# EN:        d) after the timer starts, ask the user to tap "switch profile" on the phone, and at the end fetch the relevant logs of that period.
TAG=${1:-ui}; SEC=${2:-30}
D=/data/local/tmp/v351_$TAG; mkdir -p "$D"
P_UI=com.motorola.dolby.dolbyui
echo "== 1 音频路由/USB ==" > "$D/1_route.txt"
dumpsys audio </dev/null 2>&1 | grep -i -E 'usb|connected|Devices|Active|device_type|STREAM_MUSIC' | head -60 >> "$D/1_route.txt"
dumpsys media.audio_policy </dev/null 2>&1 | grep -i -E 'usb|Selected|Available (output|input) devices|Devices:' | head -40 >> "$D/1_route.txt"
echo "== 2 命名空间 ==" > "$D/2_ns.txt"
pu=$(pidof $P_UI | cut -d' ' -f1); pd=$(pidof com.dolby.daxservice | cut -d' ' -f1)
echo "dolbyui pid=$pu  dax pid=$pd" >> "$D/2_ns.txt"
for p in $pu $pd 1; do echo "pid $p ns: $(readlink /proc/$p/ns/mnt)" >> "$D/2_ns.txt"; cp /proc/$p/mountinfo "$D/mountinfo_$p.txt" 2>/dev/null; done
[ -n "$pu" ] && [ -n "$pd" ] && {
  sort "$D/mountinfo_$pd.txt" | cut -d' ' -f5- > "$D/_a"; sort "$D/mountinfo_$pu.txt" | cut -d' ' -f5- > "$D/_b"
  echo "-- 只在 daxservice 里有、dolbyui 里没有的挂载（去掉挂载ID列）--" >> "$D/2_ns.txt"; grep -v -x -F -f "$D/_b" "$D/_a" >> "$D/2_ns.txt"
  echo "-- 只在 dolbyui 里有的挂载 --" >> "$D/2_ns.txt"; grep -v -x -F -f "$D/_a" "$D/_b" >> "$D/2_ns.txt"
}
echo "== 3 allowlist（只读）==" > "$D/3_allowlist.txt"
AL=/data/adb/ksu/.allowlist
grep -a -o -E 'com\.[A-Za-z0-9_.]+' $AL 2>/dev/null | sort -u >> "$D/3_allowlist.txt"
OFF=$(grep -a -b -o "$P_UI" $AL 2>/dev/null | head -1 | cut -d: -f1)
echo "dolbyui 条目偏移=$OFF（hexdump 自偏移-4 起 420 字节）" >> "$D/3_allowlist.txt"
[ -n "$OFF" ] && dd if=$AL bs=1 skip=$((OFF-4)) count=420 2>/dev/null | od -An -tx1 -v >> "$D/3_allowlist.txt"
echo "-- 文件总大小 $(wc -c < $AL)" >> "$D/3_allowlist.txt"
echo "== 4 ksud 只读信息（命令不存在就原样记录报错，不要猜）==" > "$D/4_ksud.txt"
ksud --version </dev/null >> "$D/4_ksud.txt" 2>&1
ksud feature list </dev/null >> "$D/4_ksud.txt" 2>&1
ksud kernel umount list </dev/null >> "$D/4_ksud.txt" 2>&1
START=$(date '+%m-%d %H:%M:%S.000')
echo ">>> 现在开始计时 $SEC 秒：请在手机上打开 Dolby，点一次切换档位（出现\"正在加载\"后等待），不要做别的。"
sleep $SEC
logcat -d -v time -T "$START" </dev/null 2>/dev/null | grep -i -E 'dolby|dax|DeviceChanged|AndroidRuntime|FATAL|ANR|DolbyDapAidl: (S[0-9]+ )?(SET|GET)_PARAM|DolbyDapAidl: hb' | head -500 > "$D/5_log.txt"
echo "ui 日志行数: $(wc -l < $D/5_log.txt)" >> "$D/5_log.txt"
rm -f "$D/_a" "$D/_b" 2>/dev/null
mkdir -p /sdcard/dolby-port/v351
cp -r "$D" /sdcard/dolby-port/v351/ 2>/dev/null && echo "已复制到 /sdcard/dolby-port/v351/v351_$TAG" || echo "复制失败，文件在 $D"
