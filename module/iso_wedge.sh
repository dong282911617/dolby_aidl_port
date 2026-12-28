#!/system/bin/sh
# iso_wedge.sh —— v3.9.8 CAND8：DAP 输入队列卡死自愈（仅隔离模式）
# EN: iso_wedge.sh — v3.9.8 CAND8: self-heal for a DAP input queue wedge (isolation mode only)
#
# 现象（真机 C10/C11 实测）：DAP 实例在开机空闲时创建后，AudioFlinger 报
# EN: Symptom (real device C10/C11 measured): after the DAP instance is created while idle at boot, AudioFlinger reports
#   E EffectHalAidl: DAP not able to write, samplesInBuffer 3840, fmqSpaceSamples 0
# 每 ~40ms 一条，垫片不再读输入队列，引擎 process() 永远是 0（没有增益）。
# EN: one line every ~40ms, the shim stops reading the input queue, engine process() is always 0 (no gain).
# 对照实验（C11）：杀 daxservice 让 DAP 在播放中重建后，process() 持续增长，错误停止。
# EN: Control experiment (C11): killing daxservice so DAP is rebuilt during playback, process() keeps growing and the error stops.
#
# 做法：只监听 audioserver 的这条 E 级日志；3 秒窗口内出现 ≥40 次（≈1.6 秒持续失败）才动作：
# EN: Approach: watch only this E-level log of audioserver; act only when >=40 lines appear in a 3 second window (about 1.6 seconds of continuous failure):
#   杀 daxservice → 等系统重建（8 秒内没起来就 am start-service 一次）。
# EN:   kill daxservice -> wait for the system to rebuild (if not up in 8 seconds, am start-service once).
#   限流：两次动作至少间隔 60 秒，每次开机最多 5 次。全程写 $MODDIR/wedge.log。
# EN:   Rate limit: at least 60 seconds between actions, at most 5 times per boot. Everything written to $MODDIR/wedge.log.
# 不改任何系统文件，不 setprop，不动 HAL，不动 Lunaris。
# EN: Changes no system file, no setprop, does not touch the HAL, does not touch Lunaris.
MODDIR=${MODDIR:-${0%/*}}
L="$MODDIR/wedge.log"
log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$L" 2>/dev/null; }

[ -f "$MODDIR/iso_mode" ] || exit 0

n=0
while [ "$(getprop sys.boot_completed)" != "1" ] && [ $n -lt 150 ]; do sleep 2; n=$((n+1)); done
log "iso_wedge 启动 pid=$$"

cnt=0; wstart=0; last_fix=0; fixes=0
logcat -b main -T 1 EffectHalAidl:E '*:S' 2>/dev/null | while IFS= read -r line; do
  case "$line" in *"DAP not able to write"*) ;; *) continue ;; esac
  [ -f "$MODDIR/iso_mode" ] || { log "模块已卸载或停用，退出"; exit 0; }
  now=$(date +%s)
  if [ $((now - wstart)) -gt 3 ]; then wstart=$now; cnt=0; fi
  cnt=$((cnt + 1))
  [ $cnt -ge 40 ] || continue
  cnt=0
  [ $((now - last_fix)) -ge 60 ] || continue
  if [ $fixes -ge 5 ]; then
    [ $fixes -eq 5 ] && { log "已达本次开机动作上限(5)，不再自动处理"; fixes=6; }
    continue
  fi
  fixes=$((fixes + 1)); last_fix=$now
  pid=$(pidof com.dolby.daxservice 2>/dev/null)
  log "检测到 DAP 写入失败风暴 → 重建 DAP（第 $fixes 次）旧 daxservice pid=${pid:-无}"
  [ -n "$pid" ] && kill $pid 2>/dev/null
  sleep 8
  pid2=$(pidof com.dolby.daxservice 2>/dev/null)
  if [ -z "$pid2" ]; then
    am </dev/null start-service -n com.dolby.daxservice/com.dolby.daxservice.DaxService >> "$L" 2>&1
    sleep 6
    pid2=$(pidof com.dolby.daxservice 2>/dev/null)
  fi
  log "重建后 daxservice pid=${pid2:-仍未运行}"
done
log "iso_wedge 结束"
