#!/system/bin/sh
# v3.9.6 umount_check.sh —— 只检测、只提示，绝不改 KernelSU 的任何设置/授权/清单。
# EN: v3.9.6 umount_check.sh — detect and notify only; never change any KernelSU setting/authorization/list.
# A) 杜比应用(daxservice / dolbyui)的挂载视图里看不到模块提供的 dax-default.xml
# EN: A) the Dolby app (daxservice / dolbyui) mount view cannot see the module's dax-default.xml
#    （KernelSU「卸载模块」把 /vendor/etc 的模块挂载整体卸掉了）→ 滑动 EQ 范围退化为 [-96,0]，滑块无效。
# EN:    (KernelSU "uninstall module" unmounted the whole /vendor/etc module mount) -> slider EQ range degrades to [-96,0], slider ineffective.
#    处理：写 UMOUNT_WARN、把 module.prop 的 description 改成警告、发一条通知。恢复后自动还原。
# EN:    Handling: write UMOUNT_WARN, change module.prop description to a warning, send a notification. Restored automatically when recovered.
# B) UI 比 provider 早起 1 秒，把 sIsDeviceMonoSpeaker 误缓存为 true（滑块被"单扬声器"闸拦住）。
# EN: B) the UI starts 1 second earlier than the provider, caches sIsDeviceMonoSpeaker wrongly as true (slider blocked by the "single speaker" gate).
#    处理：仅当日志明确写 true 时，杀一次 UI（它是 persistent，会被系统自动拉起），重读结果；
# EN:    Handling: only when the log clearly says true, kill the UI once (it is persistent and auto-restarted), re-read the result;
#    杀后仍为 true 则记 .mono_true_confirmed，以后不再杀（真·单扬声器设备）。
# EN:    still true after the kill -> write .mono_true_confirmed, never kill again (a real single-speaker device).
MODDIR=${0%/*}
LOG=$MODDIR/umount_check.log
PROCROOT=${PROCROOT:-/proc}      # 仅供离线测试替换
# EN: for offline test replacement only
log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null; }
[ -f "$MODDIR/SKIPPED_REASON" ] && exit 0
[ -f "$MODDIR/disable" ] && exit 0
: > "$LOG"
DAX=com.dolby.daxservice
UI=com.motorola.dolby.dolbyui
REL=vendor/etc/dolby/dax-default.xml
PROP=$MODDIR/module.prop
WARN=$MODDIR/UMOUNT_WARN
ORIG=$MODDIR/.desc_orig
log "=== umount_check start ==="

i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 120 ]; do sleep 2; i=$((i+1)); done
i=0; P=""
while [ $i -lt 90 ]; do
  P=$(pidof $DAX 2>/dev/null | cut -d' ' -f1)
  [ -n "$P" ] && break
  sleep 2; i=$((i+1))
done
[ -n "$P" ] || { log "daxservice 未运行，退出"; exit 0; }
sleep 5

pid_of() { pidof "$1" 2>/dev/null | cut -d' ' -f1; }
sees() {   # $1=包名；该进程的挂载视图里是否看得到 dax-default.xml
# EN: $1=package name; whether this process's mount view can see dax-default.xml
  _p=$(pid_of "$1"); [ -n "$_p" ] || return 2
  [ -s "$PROCROOT/$_p/root/$REL" ] && return 0
  return 1
}
set_desc() {  # $1=新 description；原样保留其余行
# EN: $1=new description; keep the other lines as they are
  [ -f "$PROP" ] || return 1
  _t="$PROP.tmp.$$"
  grep -v '^description=' "$PROP" > "$_t" 2>/dev/null
  grep -q '^id=' "$_t" || { rm -f "$_t"; return 1; }
  echo "description=$1" >> "$_t"
  cat "$_t" > "$PROP" 2>/dev/null; rm -f "$_t"
}

# ---------- A：可见性 ----------
# EN: ---------- A: visibility ----------
if [ ! -s "$PROCROOT/1/root/$REL" ]; then
  log "A: init 视图里就没有 /$REL（模块没提供/未挂载），不做可见性判断"
else
  bad=""
  n=0
  while [ $n -lt 3 ]; do               # 连测 3 次（间隔 5s），避免进程刚重启时的瞬态
# EN: test 3 times (5s apart), to avoid the transient right after a process restart
    bad=""
    sees $DAX; [ $? -eq 1 ] && bad="$bad $DAX"
    sees $UI;  [ $? -eq 1 ] && bad="$bad $UI"
    [ -z "$bad" ] && break
    n=$((n+1)); sleep 5
  done
  if [ -n "$bad" ]; then
    log "A: !! 看不到 /$REL 的进程:$bad → 判定被 KernelSU「卸载模块」隐藏"
    MSG="⚠ 杜比应用看不到模块文件(EQ 滑块会无效)：请在 KernelSU 管理器里对 $DAX 和 $UI 关闭「卸载模块」，然后重启手机"
    if [ ! -f "$ORIG" ]; then
      _d=$(grep '^description=' "$PROP" 2>/dev/null | head -1)
      case "$_d" in *⚠*|"") ;; *) echo "$_d" > "$ORIG" ;; esac
    fi
    echo "$MSG" > "$WARN"
    set_desc "$MSG" && log "A: module.prop description 已改为警告"
    cmd </dev/null notification post -t "杜比模块需要一步设置" dolby_aidl_port_umount "$MSG" >/dev/null 2>&1 \
      && log "A: 已发通知" || log "A: 通知发送失败（cmd notification 不可用？）"
  else
    log "A: 正常，两个杜比应用都能看到 /$REL"
    if [ -f "$WARN" ]; then
      rm -f "$WARN"
      if [ -s "$ORIG" ]; then
        _d=$(sed 's/^description=//' "$ORIG"); set_desc "$_d" && log "A: description 已还原"
      fi
    fi
    rm -f "$ORIG" 2>/dev/null
  fi
fi

# ---------- B：mono 竞态（v3.9.7：不再依赖开机时读得到 logcat）----------
# EN: ---------- B: mono race (v3.9.7: no longer depends on logcat being readable at boot) ----------
# 判据：provider 能答 is_mono_speaker 的时刻，UI 进程"早于该时刻"就已经起来 → UI 在 provider 之前初始化，
# EN: Criterion: the moment the provider can answer is_mono_speaker, the UI process "started earlier than that moment" -> the UI initialised before the provider,
#   可能把 sIsDeviceMonoSpeaker 误缓存为 true。此时若日志没有明确写 false，就重启 UI 一次（persistent，自动拉起）。
# EN:   may cache sIsDeviceMonoSpeaker wrongly as true. Then if the log does not clearly say false, restart the UI once (persistent, auto-restarted).
#   重启后日志是新的，再读 sIsDeviceMonoSpeaker；仍为 true → 记 .mono_true_confirmed（真·单扬声器），以后不再处理。
# EN:   After the restart the log is new, read sIsDeviceMonoSpeaker again; still true -> write .mono_true_confirmed (real single speaker), no more handling.
mono_state() {
  logcat -d -b main -v brief 'DolbyDaxUI:V' '*:S' 2>/dev/null | grep -a 'initializeDolbyMonoSpeaker' | tail -1 \
    | sed -n 's/.*sIsDeviceMonoSpeaker=\([a-z]*\).*/\1/p'
}
starttime() { sed 's/.*) //' "$PROCROOT/$1/stat" 2>/dev/null | cut -d' ' -f20; }
if [ -f "$MODDIR/.mono_true_confirmed" ]; then
  log "B: 已确认本机是真·单扬声器（.mono_true_confirmed），跳过"
else
  k=0; r=0
  while [ $k -lt 30 ]; do   # provider 能答 is_mono_speaker 才算就绪
# EN: the provider must answer is_mono_speaker to count as ready
    r=$(content query --uri content://com.dolby.daxservice.dolbyprovider/3/is_mono_speaker 2>/dev/null | grep -c '^Row')
    [ "${r:-0}" -gt 0 ] && break
    sleep 2; k=$((k+1))
  done
  if [ "${r:-0}" -le 0 ]; then
    log "B: provider 60 秒内未就绪，不处理"
  else
    rd=$(cut -d. -f1 /proc/uptime 2>/dev/null); [ -n "$rd" ] || rd=0
    up=$(pid_of $UI)
    ust=""; [ -n "$up" ] && ust=$(starttime "$up")
    s=$(mono_state)
    log "B: provider 就绪于 uptime=${rd}s；UI pid=${up:-无} 启动于 ${ust:+$((ust/100))}s；日志 sIsDeviceMonoSpeaker=${s:-（无）}"
    if [ -z "$up" ] || [ -z "$ust" ]; then
      log "B: 取不到 UI 进程信息，不处理"
    elif [ $((ust/100)) -ge "$rd" ]; then
      log "B: UI 晚于 provider 就绪才启动，无竞态，不处理"
    elif [ "$s" = "false" ]; then
      log "B: 日志明确 mono=false，不处理"
    else
      log "B: UI 早于 provider 就绪且未确认 mono=false → 重启 UI 一次（pid=$up）"
      kill -9 "$up" 2>/dev/null
      w=0; np=""
      while [ $w -lt 20 ]; do
        sleep 1; w=$((w+1)); np=$(pid_of $UI)
        [ -n "$np" ] && [ "$np" != "$up" ] && break
      done
      sleep 5
      s2=$(mono_state)
      log "B: UI 新 pid=${np:-（无）}；重读 sIsDeviceMonoSpeaker=${s2:-（无）}"
      [ "$s2" = "true" ] && { touch "$MODDIR/.mono_true_confirmed"; log "B: 重启后仍为 true，记为真·单扬声器，以后不再处理"; }
    fi
  fi
fi
log "=== umount_check done ==="
