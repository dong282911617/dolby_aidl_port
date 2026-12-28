#!/system/bin/sh
# v353_ctrl_diag.sh <TAG> —— 只读。杜比 UI 再次"正在加载"时，【重启之前】运行。
# EN: v353_ctrl_diag.sh <TAG> — read-only. Run when the Dolby UI is "loading" again, [before rebooting].
# 不杀进程、不 setprop、不改包状态、不清数据、不删文件。
# EN: Kills no process, no setprop, no package state change, no data clear, deletes no file.
TAG="${1:-X}"
OUT="/sdcard/dolby-port/v353/$TAG"
mkdir -p "$OUT" 2>/dev/null
{ date; uptime; echo "boot_completed=$(getprop sys.boot_completed)"; echo "boot_time_ms=$(getprop ro.runtime.firstboot)"; } > "$OUT/0_time.txt" 2>&1
dumpsys media.audio_flinger > "$OUT/1_af_full.txt" 2>&1
# 所有出现在 AF dump 里的 pid -> 进程名/uid/启动时间
# EN: all pids appearing in the AF dump -> process name/uid/start time
grep -o -E 'pid[ :=]+[0-9]+' "$OUT/1_af_full.txt" | grep -o -E '[0-9]+$' | sort -un > "$OUT/2_pids.txt"
: > "$OUT/2_pid_info.txt"
for p in $(cat "$OUT/2_pids.txt"); do
  [ -d /proc/$p ] || { echo "pid=$p (已不存在)" >> "$OUT/2_pid_info.txt"; continue; }
  nm=$(tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null)
  st=$(grep -E '^(Name|Uid|PPid):' /proc/$p/status 2>/dev/null | tr '\n' ' ')
  stt=$(cut -d' ' -f22 /proc/$p/stat 2>/dev/null)
  echo "pid=$p cmdline=[$nm] $st starttime_ticks=$stt" >> "$OUT/2_pid_info.txt"
done
ps -A -o PID,PPID,UID,USER,ARGS > "$OUT/3_ps.txt" 2>&1
[ -s "$OUT/3_ps.txt" ] || ps -A > "$OUT/3_ps.txt" 2>&1
grep -i -E 'dolby|dax|lunaris|audiohal|audioserver' "$OUT/3_ps.txt" > "$OUT/3_ps_filtered.txt" 2>&1
{ echo "== pm list -d =="; pm list packages -d 2>&1 | grep -i -E 'dolby|lunaris|dax';
  echo "== pm list all dolby =="; pm list packages -U 2>&1 | grep -i -E 'dolby|lunaris|dax';
  echo "== dumpsys package org.lunaris.dolby (enabled/flags/sharedUser) =="; dumpsys package org.lunaris.dolby 2>&1 | grep -E 'userId|sharedUser|enabled=|pkgFlags|codePath|installed=' ; } > "$OUT/4_pkg.txt" 2>&1
dumpsys activity processes 2>&1 | grep -i -E 'dolby|lunaris|dax|ProcessRecord' | grep -i -E 'dolby|lunaris|dax' > "$OUT/5_am_procs.txt" 2>&1
{ echo "== iso_state.tsv =="; cat /data/adb/gpro/iso_state.tsv 2>&1; echo "== iso logs =="; ls -la /data/adb/gpro/ 2>&1; } > "$OUT/6_iso.txt" 2>&1
for f in /data/adb/gpro/*.log /data/adb/modules/dolby_aidl_port/*.log; do [ -f "$f" ] && { echo "=== $f"; tail -n 120 "$f"; }; done > "$OUT/6_module_logs.txt" 2>&1
logcat -d -b all 2>/dev/null | grep -i -E 'dolby|lunaris|DAX|waitForDolbyControl|not under control|iso_takeover|gpro' | tail -n 600 > "$OUT/7_logcat_dolby.txt" 2>&1
logcat -d -b all 2>/dev/null | grep -E 'AudioEffect|EffectHandle|EffectModule|control' | tail -n 300 > "$OUT/7_logcat_effect.txt" 2>&1
logcat -d -b events 2>/dev/null | grep -i -E 'am_proc_start|am_kill|am_proc_died' | grep -i -E 'dolby|lunaris|dax' | tail -n 100 > "$OUT/7_events_proc.txt" 2>&1
echo done > "$OUT/DONE"
echo "完成: $OUT"
