#!/system/bin/sh
# v352_ctrl_diag.sh —— 只读：谁握着 DAP 效果的"控制权"。不改任何设置、不杀进程、不重启服务。
# EN: v352_ctrl_diag.sh — read-only: who holds the "control" of the DAP effect. Changes no setting, kills no process, restarts no service.
# 用法: sh v352_ctrl_diag.sh <TAG>      （TAG 例：A_before_reboot / B_after_boot / C_after_ui_try）
# EN: Usage: sh v352_ctrl_diag.sh <TAG>      (TAG e.g. A_before_reboot / B_after_boot / C_after_ui_try)
TAG=${1:-ctrl}
D=/data/local/tmp/v352_$TAG; mkdir -p "$D"
date '+%F %T' > "$D/0_time.txt"
dumpsys media.audio_flinger </dev/null > "$D/af_full.txt" 2>&1
# 1) DAP 效果（UUID 9d4921da）的客户端表：Pid Priority Ctrl Locked …
# EN: 1) the client table of the DAP effect (UUID 9d4921da): Pid Priority Ctrl Locked ...
awk '/UUID: 9d4921da/{f=1} f&&/Clients:/{p=1} p{print} p&&/Status Engine/{exit}' "$D/af_full.txt" > "$D/1_dap_clients.txt"
echo "-- 所有效果的 Clients 段（便于对照）--" >> "$D/1_dap_clients.txt"
grep -n -A4 'Clients:' "$D/af_full.txt" | head -80 >> "$D/1_dap_clients.txt"
# 2) pid -> 名称
# EN: 2) pid -> name
ps -A -o PID,UID,NAME </dev/null 2>/dev/null | grep -i -E 'dolby|dax|lunaris|audiohal|audioserver|motorola' > "$D/2_ps.txt"
# 3) 用户列表、相关包状态（只读；pm 加 </dev/null）
# EN: 3) user list, related package state (read only; pm with >/dev/null)
pm list users </dev/null > "$D/3_users.txt" 2>&1
for p in com.dolby.daxservice com.motorola.dolby.dolbyui org.lunaris.dolby; do
  echo "== $p ==" >> "$D/3_pkg.txt"
  pm path $p </dev/null >> "$D/3_pkg.txt" 2>&1
  dumpsys package $p </dev/null 2>/dev/null | grep -E 'userId=|versionName|firstInstallTime|lastUpdateTime|enabled=|installerPackageName|codePath|flags=' | head -12 >> "$D/3_pkg.txt"
done
# 4) 日志：DAX 帮助类与 AudioEffect/AudioFlinger 效果相关（取缓冲里最早的 150 行 + 最近 80 行）
# EN: 4) log: DAX helper class and AudioEffect/AudioFlinger effect related (first 150 lines from the buffer + the last 80 lines)
logcat -d -v time </dev/null 2>/dev/null | grep -E 'DolbyAudioEffectHelper|AudioEffect|EffectHandle|AudioFlinger.*[Ee]ffect|DolbyProvider.*(unable|update)' > "$D/_l.txt"
head -150 "$D/_l.txt" > "$D/4_log_head.txt"; tail -80 "$D/_l.txt" > "$D/4_log_tail.txt"; rm -f "$D/_l.txt"
# 5) 引擎状态
# EN: 5) engine state
logcat -d -v time </dev/null 2>/dev/null | grep 'DolbyDapAidl: hb ' | tail -2 > "$D/5_hb.txt"
mkdir -p /sdcard/dolby-port/v352
cp -r "$D" /sdcard/dolby-port/v352/ 2>/dev/null && echo "已复制到 /sdcard/dolby-port/v352/v352_$TAG" || echo "复制失败: $D"
