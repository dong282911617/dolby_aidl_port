#!/system/bin/sh
# rev2 dolby_guard.sh —— 杜比效果失效（DAP 句柄死亡）的自动恢复
# EN: rev2 dolby_guard.sh — auto-recovery when the Dolby effect is lost (dead DAP handle)
# 机制（V230、V401 真机坐实）：音频 HAL 单独崩溃重拉（AudioFlinger 没死）→ 新 HAL 里没有 DAP →
# EN: Mechanism (confirmed on device in V230 and V401): the audio HAL crashes and is relaunched alone (AudioFlinger survives) -> the new HAL has no DAP ->
#   daxservice 握着旧句柄，所有参数读写返回 -7（ERROR_DEAD_OBJECT）→ 没有杜比音、界面进入即闪退。
# EN:   daxservice keeps the old handle, every parameter read/write returns -7 (ERROR_DEAD_OBJECT) -> no Dolby sound, the UI crashes on opening.
#   原厂只在 AudioFlinger 死亡时才发 audio_server_restarted 广播让 DaxService 重建 effect，HAL 单独死亡没人发。
# EN:   The stock app sends the audio_server_restarted broadcast (DaxService then rebuilds the effect) only when AudioFlinger dies; nobody sends it when the HAL dies alone.
# 判据：用户可见的症状本身 —— provider 的 /3/status 返回 dolby_profile=-1，或 eq_gain 查询抛异常。
# EN: Criterion: the user-visible symptom itself — provider /3/status returns dolby_profile=-1, or the eq_gain query throws.
#   连续 3 次轮询都异常且开机已满 3 分钟才动手（避开开机早期的正常空窗）。
# EN:   Act only after 3 consecutive bad polls and at least 3 minutes of uptime (avoids the normal early-boot gap).
# 动作：第一步发原厂同一条广播（audio_server_restarted）；20 秒内仍异常，第二步 kill -9 daxservice（系统自动拉起）。
# EN: Action: step 1 sends the same stock broadcast (audio_server_restarted); if still bad after 20 seconds, step 2 kill -9 daxservice (the system relaunches it).
#   限频：滚动 1 小时最多 6 次；失败后冷却 5 分钟再试；不会永久退出。
# EN:   Rate limit: at most 6 actions per rolling hour; after a failure cool down 5 minutes and retry; never exits permanently.
# 不碰：HAL / audioserver / 界面 / KernelSU 任何设置 / 手机重启。
# EN: Untouched: HAL / audioserver / UI / any KernelSU setting / phone reboot.
MODDIR=${MODDIR:-${0%/*}}
LOG=${GUARD_LOG:-$MODDIR/guard.log}
RUN=${GUARD_RUN:-$MODDIR/run}
PROCROOT=${PROCROOT:-/proc}         # 仅供离线测试替换
# EN: for offline test replacement only
POLL=${GUARD_POLL:-15}              # 仅供离线测试替换
# EN: for offline test replacement only
MINUP=${GUARD_MINUP:-180}           # 开机多少秒之后才判断；仅供离线测试替换
# EN: seconds of uptime before judging; for offline test replacement only
DAX=com.dolby.daxservice
U=content://com.dolby.daxservice.dolbyprovider/3
BADN=3; MAXH=6; COOLFAIL=300
log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null; }
[ -f "$MODDIR/SKIPPED_REASON" ] && { log "存在 SKIPPED_REASON，守护不启动"; exit 0; }
# EN: SKIPPED_REASON exists, guard not started
[ -f "$MODDIR/disable" ] && { log "模块已禁用，守护不启动"; exit 0; }
# EN: module disabled, guard not started
mkdir -p "$RUN" 2>/dev/null
# 单实例：旧 pid 必须真的是本脚本（pid 会在重启后被别的进程/线程复用，只看 /proc/pid 存在会误判而静默退出）
# EN: single instance: the old pid must really be this script (pids are reused after a reboot by other processes/threads; checking only that /proc/pid exists misfires and exits silently)
is_guard() { [ -n "$1" ] && [ "$1" != "$$" ] && tr '\0' ' ' < "$PROCROOT/$1/cmdline" 2>/dev/null | grep -q 'dolby_guard'; }
if [ -f "$RUN/guard.pid" ]; then
  op=$(tr -dc '0-9' < "$RUN/guard.pid" 2>/dev/null)
  if is_guard "$op"; then log "已有守护实例 pid=$op，本实例退出"; exit 0; fi
fi
echo $$ > "$RUN/guard.pid"
# 日志只保留最近 200 行
# EN: log keeps only the last 200 lines
[ -f "$LOG" ] && tail -n 200 "$LOG" > "$LOG.t" 2>/dev/null && cat "$LOG.t" > "$LOG" 2>/dev/null; rm -f "$LOG.t"
log "=== dolby_guard rev2 start pid=$$ ==="

# 只在状态变化时写日志，避免刷屏
# EN: log only when the state changes, to avoid flooding
LASTNOTE=""
note() { [ "$1" = "$LASTNOTE" ] || { log "$1"; LASTNOTE="$1"; }; }
uptime_s() { cut -d. -f1 /proc/uptime 2>/dev/null; }
flinger_effects() { dumpsys media.audio_flinger 2>/dev/null | grep -ac 'Effect ID'; }
# 症状探测：返回 0 = 异常（DAP 失效），1 = 正常
# EN: symptom probe: returns 0 = bad (DAP lost), 1 = fine
prov_bad() {
  s=$(content query --user 0 --uri "$U/status" 2>&1)
  case "$s" in *dolby_profile=-1*|*Exception*|*"Unexpected error"*|*"Error"*|"") return 0;; esac
  e=$(content query --user 0 --uri "$U/profile/eq_gain/2" 2>&1)
  case "$e" in *Exception*|*"Unexpected error"*|*"Error"*) return 0;; esac
  return 1
}
dax_pid() { pidof $DAX 2>/dev/null | cut -d' ' -f1; }
hal_pid() { pidof audiohalservice.qti 2>/dev/null | cut -d' ' -f1; }

i=0
if [ -z "${GUARD_NOBOOT:-}" ]; then
  while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 120 ]; do sleep 2; i=$((i+1)); done
fi
bad=0; hist=""; cool_until=0; okhal=""
while :; do
  sleep "$POLL"
  { [ -f "$MODDIR/disable" ] || [ ! -f "$MODDIR/module.prop" ]; } && { log "模块被禁用或已卸载，退出"; exit 0; }
  up=$(uptime_s); [ -n "$up" ] || up=0
  [ "$up" -ge "$MINUP" ] || { note "等待开机满 ${MINUP}s（uptime=$up）"; continue; }
  dp=$(dax_pid); [ -n "$dp" ] || { bad=0; note "daxservice 未运行"; continue; }
  hp=$(hal_pid); [ -n "$hp" ] || { bad=0; note "HAL 未运行（重拉中）"; continue; }
  # 便宜的快路径：HAL 没换过、flinger 里有 effect → 视为正常，不去 content query
  # EN: cheap fast path: the HAL has not changed and the flinger has an effect -> treat as fine, skip the content query
  if [ "$hp" = "$okhal" ] && [ "$(flinger_effects)" -ge 1 ] 2>/dev/null; then bad=0; note "正常（HAL pid=$hp）"; continue; fi
  if prov_bad; then
    bad=$((bad+1)); note "provider 异常（连续 $bad 次，HAL pid=$hp，daxservice pid=$dp）"
  else
    bad=0; okhal=$hp; note "正常（provider 可用，HAL pid=$hp）"; continue
  fi
  [ "$bad" -ge "$BADN" ] || continue
  [ "$up" -ge "$cool_until" ] || { note "冷却中（到 uptime=$cool_until）"; continue; }
  # 滚动 1 小时限频
  # EN: rolling 1-hour rate limit
  cnt=0; keep=""; for t in $hist; do [ $((up - t)) -lt 3600 ] && { cnt=$((cnt+1)); keep="$keep $t"; }; done; hist=$keep
  [ "$cnt" -lt "$MAXH" ] || { note "近 1 小时已动作 $cnt 次，达上限，暂不再动作"; continue; }
  hist="$hist $up"
  log "!! DAP 失效（HAL pid=$hp，daxservice pid=$dp）→ 第一步：发送 audio_server_restarted 广播"
  am broadcast --user 0 -a audio_server_restarted >/dev/null 2>&1
  w=0; ok=0; while [ $w -lt 20 ]; do sleep 2; w=$((w+2)); prov_bad || { ok=1; break; }; done
  if [ $ok = 1 ]; then log "恢复成功（广播，${w}s）"; bad=0; okhal=$hp; continue; fi
  log "广播后 20s 仍异常 → 第二步：kill -9 daxservice pid=$dp"
  kill -9 "$dp" 2>/dev/null
  w=0; np=""
  while [ $w -lt 30 ]; do sleep 1; w=$((w+1)); np=$(dax_pid); [ -n "$np" ] && [ "$np" != "$dp" ] && break; done
  sleep 15
  if prov_bad; then
    log "恢复失败（新 daxservice pid=${np:-?}）→ 冷却 ${COOLFAIL}s 后重试"; cool_until=$((up + COOLFAIL))
  else
    log "恢复成功（kill daxservice，新 pid=${np:-?}）"; okhal=$(hal_pid)
  fi
  bad=0
done
