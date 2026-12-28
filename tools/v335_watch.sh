#!/system/bin/sh
# v335_watch：G100 压力测试期间的只读监视（root shell）。不改设置、不 kill、不重启。
# EN: v335_watch: read-only monitoring during the G100 stress test (root shell). Changes no setting, does not kill or restart.
# 用法: sh v335_watch.sh <标签> <秒数>       例: sh v335_watch.sh C2 40
# EN: Usage: sh v335_watch.sh <label> <seconds>       e.g. sh v335_watch.sh C2 40
# 流程：先运行本脚本 → 用户在 MX 里按表操作 → 脚本到时自动收尾。输出先写 /data/local/tmp，最后 cp 到 /sdcard/Download。
# EN: Flow: run this script first -> the user follows the table in MX -> the script finishes by itself on timeout. Output first to /data/local/tmp, then copied to /sdcard/Download.
TAG="${1:-T}"; SEC="${2:-40}"; T=/data/local/tmp/v335_$TAG; rm -rf $T; mkdir -p $T
START=$(date '+%m-%d %H:%M:%S.000')
H0=$(pidof audiohalservice.qti 2>/dev/null | head -1); D0=$(pidof com.dolby.daxservice 2>/dev/null | head -1)
TS0=$(ls /data/tombstones 2>/dev/null | grep -vc '\.pb$')
C0=$(logcat -b crash -d 2>/dev/null | grep -c daxservice)
echo "tag=$TAG start=$START sec=$SEC hal_pid=$H0 dax_pid=$D0 tombstones=$TS0 daxcrash=$C0" > $T/meta.txt
i=0; while [ $i -lt $SEC ]; do
  echo "$(date '+%H:%M:%S') hal=$(pidof audiohalservice.qti 2>/dev/null | head -1) dax=$(pidof com.dolby.daxservice 2>/dev/null | head -1)" >> $T/pids.txt
  i=$((i+2)); sleep 2
done
echo "end: hal_pid=$(pidof audiohalservice.qti 2>/dev/null | head -1) dax_pid=$(pidof com.dolby.daxservice 2>/dev/null | head -1) tombstones=$(ls /data/tombstones 2>/dev/null | grep -vc '\.pb$') daxcrash=$(logcat -b crash -d 2>/dev/null | grep -c daxservice)" >> $T/meta.txt
logcat -d -v time -T "$START" 2>/dev/null | grep -E 'DolbyDapAidl|AndroidRuntime|FATAL EXCEPTION|DEBUG: |libc  *: Fatal|audioserver.*(died|crash)|AudioFlinger.*underrun|AudioTrack.*(underrun|dead)' > $T/log.txt
dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -cE 'Library (dap_mod|dvl)' >> $T/meta.txt
D=/sdcard/Download; mkdir -p $D/v335; cp -r $T $D/v335/ && echo "已拷到 $D/v335/v335_$TAG"; cat $T/meta.txt; wc -l $T/log.txt
