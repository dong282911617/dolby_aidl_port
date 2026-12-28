#!/system/bin/sh
# v349_soak.sh —— 只读长时监控（不放音频、不改属性、不重启服务）。用法: sh v349_soak.sh <TAG> <总秒数> [间隔秒=60]
# EN: v349_soak.sh — read-only soak monitor (plays no audio, changes no property, restarts no service). Usage: sh v349_soak.sh <TAG> <total seconds> [interval seconds=60]
# 每个间隔记录: HAL/daxservice 的 pid、VmRSS/VmHWM(kB)、线程数、tombstone 数、daxservice 崩溃数、最近一条 DAP 心跳。写 /data/local/tmp，结束后 cp 到 /sdcard/dolby-port/v349/
# EN: Each interval records: HAL/daxservice pid, VmRSS/VmHWM(kB), thread count, tombstone count, daxservice crash count, the latest DAP heartbeat. Written to /data/local/tmp, copied to /sdcard/dolby-port/v349/ at the end.
TAG=${1:-soak}; TOT=${2:-3600}; INT=${3:-60}
O=/data/local/tmp/v349_$TAG.tsv
echo "time	hal_pid	hal_rss	hal_hwm	hal_thr	dax_pid	dax_rss	tomb	daxcrash	last_hb" > "$O"
halpid() { for d in /proc/[0-9]*; do c=$(tr '\0' ' ' < $d/cmdline 2>/dev/null); case "$c" in */bin/hw/*audio*) grep -q '/soundfx/' $d/maps 2>/dev/null && { echo ${d#/proc/}; return; } ;; esac; done; }
t=0
while [ $t -lt $TOT ]; do
  hp=$(halpid); dp=$(pidof com.dolby.daxservice 2>/dev/null | cut -d' ' -f1)
  hr=; hh=; ht=; dr=
  [ -n "$hp" ] && { hr=$(grep VmRSS /proc/$hp/status | tr -s ' ' | cut -d' ' -f2); hh=$(grep VmHWM /proc/$hp/status | tr -s ' ' | cut -d' ' -f2); ht=$(grep Threads /proc/$hp/status | tr -s ' ' | cut -d' ' -f2); }
  [ -n "$dp" ] && dr=$(grep VmRSS /proc/$dp/status | tr -s ' ' | cut -d' ' -f2)
  tb=$(ls /data/tombstones 2>/dev/null </dev/null | grep -c '^tombstone_[0-9]*$')
  dc=$(logcat -d -b crash 2>/dev/null </dev/null | grep -c 'com.dolby.daxservice')
  hb=$(logcat -d -v time 2>/dev/null </dev/null | grep 'DolbyDapAidl: hb ' | tail -1 | sed -E 's/.*(blk=[0-9]+ dsp=[0-9] broken=[0-9]).*(rmsIn=[0-9]+ rmsOut=[0-9]+).*/\1 \2/')
  echo "$(date +%H:%M:%S)	$hp	$hr	$hh	$ht	$dp	$dr	$tb	$dc	$hb" >> "$O"
  sleep $INT; t=$((t+INT))
done
mkdir -p /sdcard/dolby-port/v349; cp "$O" /sdcard/dolby-port/v349/ && echo "已写入 /sdcard/dolby-port/v349/$(basename $O)"
