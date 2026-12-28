#!/system/bin/sh
# tester_report.sh —— 测试者一键体检，输出一个文本文件
# EN: tester_report.sh — one-click check for testers, outputs a text file
# 用法：  su -c "sh /data/adb/modules/dolby_aidl_port/tester_report.sh"
# EN: usage:  su -c "sh /data/adb/modules/dolby_aidl_port/tester_report.sh"
# 输出：  /sdcard/DolbyTest_<时间>.txt（发给开发者即可）
# EN: output:  /sdcard/DolbyTest_<time>.txt (send it to the developer)
set -u
MODDIR=${0%/*}
[ "$MODDIR" = "$0" ] && MODDIR=/data/adb/modules/dolby_aidl_port
OUT=/sdcard/DolbyTest_$(date +%Y%m%d_%H%M%S).txt

log() { echo "$*" >> "$OUT"; }
sec() { echo "" >> "$OUT"; echo "===== $* =====" >> "$OUT"; }

: > "$OUT" 2>/dev/null

# ---------- 0. 基本信息 ----------
# EN: ---------- 0. basic info ----------
sec "0. 设备与系统"
log "时间: $(date '+%Y-%m-%d %H:%M:%S')  时区: $(getprop persist.sys.timezone)"
log "机型: $(getprop ro.product.model) / 代号: $(getprop ro.product.device)"
log "系统: $(getprop ro.build.version.release)  SDK $(getprop ro.build.version.sdk)"
log "指纹: $(getprop ro.build.fingerprint)"
log "内核: $(uname -r)"
log "页大小: $(getconf PAGESIZE 2>/dev/null || echo unknown)"

# ---------- 1. 模块状态 ----------
# EN: ---------- 1. module state ----------
sec "1. 模块状态"
if [ -f "$MODDIR/module.prop" ]; then
    log "版本: $(sed -n 's/^version=//p' "$MODDIR/module.prop")  代码: $(sed -n 's/^versionCode=//p' "$MODDIR/module.prop")"
else
    log "!! 找不到 module.prop（模块未安装？）"
fi
if [ -f "$MODDIR/SKIPPED_REASON" ]; then
    log "SKIPPED_REASON: $(cat "$MODDIR/SKIPPED_REASON")"
else
    log "SKIPPED_REASON: 无（= APPLY）"
fi
[ -f "$MODDIR/disable" ] && log "!! 模块处于 disable 状态"
log "启动计数 boot_try: $(cat /data/adb/gpro/state/boot_try 2>/dev/null)"
log "boot_ok: $(cat /data/adb/gpro/state/boot_ok 2>/dev/null || echo 未写)（存在=已通过健康检查）"

# ---------- 2. 门禁 / variant 选择 ----------
# EN: ---------- 2. gate / variant choice ----------
sec "2. 门禁与 variant"
log "--- hal_gate 输出 ---"
sh "$MODDIR/hal_gate.sh" --verbose 2>/dev/null >> "$OUT"
log "--- 实际落地的库 ---"
ls -lZ /vendor/lib64/soundfx/libdlbdap_aidl.so 2>/dev/null >> "$OUT"
log "md5: $(md5sum /vendor/lib64/soundfx/libdlbdap_aidl.so 2>/dev/null | cut -d' ' -f1)"
log "模块内 variant: $(cat /data/adb/gpro/state/variant_used.txt 2>/dev/null || echo '见 hal_gate 输出')"

# ---------- 3. HAL 与加载 ----------
# EN: ---------- 3. HAL and loading ----------
sec "3. Effect HAL"
HAL=""
for d in /proc/[0-9]*; do
    c=$( (tr '\0' ' ' < "$d/cmdline") 2>/dev/null )
    case "$c" in */bin/hw/*) ;; *) continue ;; esac
    grep -q '/vendor/lib64/soundfx/' "$d/maps" 2>/dev/null || continue
    HAL=$(basename "$d"); break
done
if [ -n "$HAL" ]; then
    log "HAL pid: $HAL  exe: $(tr '\0' ' ' < /proc/$HAL/cmdline)"
    log "位数: $(dd if=/proc/$HAL/exe bs=1 skip=4 count=1 2>/dev/null | od -An -tu1 | tr -d ' ' | sed 's/^2$/64/; s/^1$/32/')"
    log "maps 中 libdlbdap_aidl 出现次数: $(grep -c libdlbdap_aidl /proc/$HAL/maps 2>/dev/null)"
    log "maps 中 libswdap 出现次数: $(grep -c libswdap /proc/$HAL/maps 2>/dev/null)"
else
    log "!! 找不到加载 vendor soundfx 的 HAL 进程"
fi
log "60 秒 pid 稳定性（两次采样）:"
A=$(ps -A -o pid,args 2>/dev/null | awk '$2=="/vendor/bin/hw/audiohalservice.qti"||$2=="/system/bin/hw/audiohalservice.qti"{print $1; exit}'); log "  采样1: $A"
sleep 5
B=$(ps -A -o pid,args 2>/dev/null | awk '$2=="/vendor/bin/hw/audiohalservice.qti"||$2=="/system/bin/hw/audiohalservice.qti"{print $1; exit}'); log "  采样2: $B"
[ "$A" = "$B" ] && log "  → 稳定" || log "  !! 已变化（HAL 重启过）"

# ---------- 4. DAP / 指纹 ----------
# EN: ---------- 4. DAP / fingerprint ----------
sec "4. DAP 与指纹闸门"
log "audio_flinger 中 DAP(9d4921da) 个数: $(dumpsys media.audio_flinger 2>/dev/null | grep -c 9d4921da)"
dumpsys media.audio_flinger 2>/dev/null | grep -A4 "name: DAP" | head -6 >> "$OUT"
log "--- 指纹日志 ---"
logcat -b all -d 2>/dev/null | grep -E "引擎库指纹|引擎库加载成功|S177 AIDL" | tail -6 >> "$OUT"
log "--- shim（Dms constructed）---"
logcat -b all -d 2>/dev/null | grep -iE "DlbDmsShim|Dms constructed" | tail -3 >> "$OUT"

# ---------- 5. dolbyd ----------
sec "5. dolbyd"
log "dolbyd pid: $(pidof dolbyd)"
log "DolbyProvider 报错数（最近缓冲）: $(logcat -b all -d 2>/dev/null | grep -c 'dolbyd not connected')"

# ---------- 6. DSP 实际处理 ----------
# EN: ---------- 6. DSP actually processing ----------
sec "6. DSP 处理（需要此刻有声音在播）"
log "--- OUTSTAT / hb（最近 3 条）---"
logcat -b all -d 2>/dev/null | grep -E "OUTSTAT|hb id=" | tail -3 >> "$OUT"
log "（若为空：请播放音乐后再跑一次本脚本）"

# ---------- 7. 稳定性 ----------
# EN: ---------- 7. stability ----------
sec "7. 稳定性"
log "tombstone 数: $(ls /data/tombstones 2>/dev/null | wc -l)"
log "最近的 tombstone（若有新的）:"
ls -lt /data/tombstones 2>/dev/null | head -3 >> "$OUT"
log "dolby 相关 avc 拒绝数: $(logcat -b all -d 2>/dev/null | grep 'avc:' | grep -icE 'dolby|dap|dms|soundfx|dlbdap')"

# ---------- 8. 配置 ----------
# EN: ---------- 8. config ----------
sec "8. audio_effects 配置"
log "实际加载的 xml:"
for f in /vendor/etc/audio_effects.xml /system/etc/audio_effects.xml; do
    [ -f "$f" ] && log "  $f  DAP条数=$(grep -c 9d4921da "$f" 2>/dev/null)  devicePort=$(grep -c devicePort "$f" 2>/dev/null)"
done

echo "" >> "$OUT"
echo "===== 报告结束，把 $OUT 发给开发者 =====" >> "$OUT"
echo "报告已生成: $OUT"
