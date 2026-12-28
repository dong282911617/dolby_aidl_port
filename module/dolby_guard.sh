#!/system/bin/sh
# v3.9.7 dolby_guard.sh —— HAL 被重拉后杜比效果丢失的自动恢复（只重启 daxservice）
# EN: v3.9.7 dolby_guard.sh — auto-recover the lost Dolby effect after the HAL is relaunched (restarts daxservice only)
# 机制（V230 真机坐实）：音频 HAL 崩溃重拉 → 新 HAL 里没有 Dolby 效果 → daxservice 握旧句柄，
# EN: Mechanism (V230 confirmed on device): the audio HAL crashes and relaunches -> the new HAL has no Dolby effect -> daxservice holds the old handle,
#   所有参数读写 -7 → 没有杜比音、界面点 EQ 闪退。重启 daxservice 即可重建。
# EN:    all parameter reads/writes give -7 -> no Dolby sound, UI crashes when tapping EQ. Restarting daxservice rebuilds it.
# 判据（须同时成立，且连续 2 次轮询）：
# EN: Criterion (all must hold, and on 2 consecutive polls):
#   1) HAL 进程的启动时刻 晚于 daxservice 进程（daxservice 是在旧 HAL 时代起的）
# EN:    1) the HAL process start time is later than the daxservice process (daxservice started in the old HAL's era)
#   2) audio_policy 里没有 DAP/Dolby 效果
# EN:    2) audio_policy has no DAP/Dolby effect
#   3) HAL 已稳定运行 ≥ 30 秒（给 daxservice 自行重建的机会）
# EN:    3) the HAL has been running stably >= 30 seconds (give daxservice a chance to rebuild by itself)
# 动作：kill -9 daxservice 一次（系统 1 秒内自动拉起）。冷却 120 秒，每次开机最多 6 次。
# EN: Action: kill -9 daxservice once (the system restarts it within 1 second). Cooldown 120 seconds, at most 6 times per boot.
# 不碰：HAL / audioserver / 界面 / KernelSU 任何设置 / 手机重启。
# EN: Untouched: HAL / audioserver / UI / any KernelSU setting / phone reboot.
MODDIR=${0%/*}
LOG=$MODDIR/guard.log
RUN=$MODDIR/run
PROCROOT=${PROCROOT:-/proc}         # 仅供离线测试替换
# EN: for offline test replacement only
POLL=${GUARD_POLL:-10}              # 仅供离线测试替换
# EN: for offline test replacement only
MAXN=6; COOL=120; STABLE=30
DAX=com.dolby.daxservice
log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null; }
[ -f "$MODDIR/SKIPPED_REASON" ] && exit 0
[ -f "$MODDIR/disable" ] && exit 0
mkdir -p "$RUN" 2>/dev/null
# 单实例
# EN: single instance
if [ -f "$RUN/guard.pid" ]; then
  op=$(cat "$RUN/guard.pid" 2>/dev/null | tr -dc '0-9')
  [ -n "$op" ] && [ "$op" != "$$" ] && [ -d "$PROCROOT/$op" ] && kill -0 "$op" 2>/dev/null && exit 0
fi
echo $$ > "$RUN/guard.pid"
# 日志只保留最近 200 行
# EN: log keeps only the last 200 lines
[ -f "$LOG" ] && tail -n 200 "$LOG" > "$LOG.t" 2>/dev/null && cat "$LOG.t" > "$LOG" 2>/dev/null; rm -f "$LOG.t"
log "=== dolby_guard start pid=$$ ==="

starttime() {   # $1=pid → 启动时刻(节拍)；失败输出空
# EN: $1=pid -> start time (ticks); empty on failure
  sed 's/.*) //' "$PROCROOT/$1/stat" 2>/dev/null | cut -d' ' -f20
}
find_hal_pid() {
  for _fp in $(ps -A -o pid,args 2>/dev/null | awk '$2 ~ /\/bin\/hw\/.*audio/ && $2 !~ /logcat/ {print $1}'); do
    grep -q "/soundfx/" "$PROCROOT/$_fp/maps" 2>/dev/null && { echo "$_fp"; return 0; }
  done
  _fp=$(pidof audiohalservice.qti 2>/dev/null | cut -d' ' -f1)
  [ -n "$_fp" ] && { echo "$_fp"; return 0; }
  return 1
}
dap_present() { dumpsys media.audio_policy 2>/dev/null | grep -a 'Effect ID' | grep -aqiE 'DAP|Dolby'; }

i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 120 ]; do sleep 2; i=$((i+1)); done
sleep 30
n=0; hits=0; last=-$COOL
while :; do
  sleep "$POLL"
  { [ -f "$MODDIR/disable" ] || [ ! -f "$MODDIR/module.prop" ]; } && { log "模块被禁用或已卸载，退出"; exit 0; }
  [ "$n" -ge "$MAXN" ] && { log "本次开机已恢复 $n 次，达上限，守护退出"; exit 0; }
  dp=$(pidof $DAX 2>/dev/null | cut -d' ' -f1); [ -n "$dp" ] || { hits=0; continue; }
  hp=$(find_hal_pid) || { hits=0; continue; }
  ds=$(starttime "$dp"); hs=$(starttime "$hp")
  [ -n "$ds" ] && [ -n "$hs" ] || { hits=0; continue; }
  [ "$hs" -gt "$ds" ] || { hits=0; continue; }            # HAL 不比 daxservice 新 → 正常
# EN: HAL is not newer than daxservice -> normal
  up=$(cut -d. -f1 /proc/uptime 2>/dev/null); [ -n "$up" ] || up=0
  [ $((up - hs / 100)) -ge "$STABLE" ] || continue        # HAL 还没稳定 30 秒
# EN: the HAL is not yet stable for 30 seconds
  dap_present && { hits=0; continue; }                    # 效果在 → 正常
# EN: the effect is present -> normal
  hits=$((hits+1))
  [ "$hits" -ge 2 ] || continue                           # 连续 2 次
# EN: 2 consecutive times
  now=$up
  [ $((now - last)) -ge "$COOL" ] || continue
  log "!! 检测到 HAL(pid=$hp,start=$hs) 比 daxservice(pid=$dp,start=$ds) 新，且 audio_policy 无 DAP → 重启 daxservice"
  kill -9 "$dp" 2>/dev/null
  n=$((n+1)); last=$now; hits=0
  w=0; np=""
  while [ $w -lt 30 ]; do
    sleep 1; w=$((w+1)); np=$(pidof $DAX 2>/dev/null | cut -d' ' -f1)
    [ -n "$np" ] && [ "$np" != "$dp" ] && break
  done
  sleep 15
  if dap_present; then log "恢复成功：daxservice 新 pid=${np:-?}，audio_policy 已见 DAP（第 $n 次）"
  else log "恢复后仍未见 DAP（新 pid=${np:-?}，第 $n 次）→ 本次不再继续判断 30 分钟以免循环"; sleep 1800; fi
done
