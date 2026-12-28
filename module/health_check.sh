#!/system/bin/sh
# health_check.sh —— 阶段 2 版（dolbyd 退役后）
# EN: health_check.sh — stage 2 version (after dolbyd was retired)
#
# 三项判据（the reviewer V110 批准）：
# EN: three criteria (approved by the reviewer V110):
#   1) daxservice 进程存在
# EN:   1) daxservice process exists
#   2) media.audio_flinger 中 DAP effect 条目 == 1
# EN:   2) media.audio_flinger DAP effect entry == 1
#   3) 该 DAP effect 的 Enabled 列为 y
# EN:   3) that DAP effect Enabled column is y
# 失败只写日志，不重启任何东西。
# EN: on failure only write the log, restart nothing.

MODDIR=${0%/*}
GPRO=/data/adb/gpro/state
LOG=$MODDIR/health.log
log() { echo "$(date '+%m-%d %H:%M:%S') [health] $*" >> "$LOG" 2>/dev/null; }
mkdir -p "$GPRO" 2>/dev/null
: >> "$LOG" 2>/dev/null

[ -f "$MODDIR/SKIPPED_REASON" ] && exit 0

i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 60 ]; do
    sleep 2; i=$((i+1))
done

echo 0 > "$GPRO/boot_try" 2>/dev/null
echo "booting" > "$GPRO/status" 2>/dev/null
log "已到 boot_completed → boot_try 清零"

sleep 45

OK=1; WHY=""

# 1) 进程
# EN: 1) process
PID=$(pidof com.dolby.daxservice 2>/dev/null)
if [ -z "$PID" ]; then
    OK=0; WHY="daxservice_pid=none"
fi

FL=$(dumpsys media.audio_flinger 2>/dev/null)

# 2) DAP 条目数
# EN: 2) DAP entries
DAP=$(echo "$FL" | grep -c '9d4921da')
if [ "$DAP" != "1" ]; then
    OK=0; WHY="$WHY dap_count=$DAP"
fi

# 3) Enabled 列（Session State Registered Internal Enabled Suspended）
# EN: 3) Enabled column (Session State Registered Internal Enabled Suspended)
EN=$(echo "$FL" | grep -A4 'Session State Registered Internal Enabled' | grep -m1 -E '^[[:space:]]*[0-9]+[[:space:]]' | awk '{print $5}')
if [ "$EN" != "y" ]; then
    OK=0; WHY="$WHY dap_enabled=${EN:-?}"
fi

# ===== 0 级 hwbinder 回归检查（the reviewer V135 批准，4 条，PASS/FAIL 写日志）=====
# EN: ===== level 0 hwbinder regression check (the reviewer V135 approved, 4 items, PASS/FAIL written to log) =====
HB=0
AH=$(pidof -s audiohalservice.qti 2>/dev/null)
# ① audio HAL fd 不含 hwbinder
# EN: audio HAL fd no hwbinder
if [ -n "$AH" ]; then
    if ls -l /proc/$AH/fd 2>/dev/null | grep -q hwbinder; then
        HB=1; WHY="$WHY hal_fd_hwbinder"
        log "FAIL: hal($AH) fd 出现 hwbinder"
    else
        log "PASS: hal($AH) fd 无 hwbinder"
    fi
fi
# ② daxService fd/maps 不含 hwbinder
# EN: daxService fd/maps no hwbinder
if [ -n "$PID" ]; then
    if ls -l /proc/$PID/fd 2>/dev/null | grep -q hwbinder || grep -q hwbinder /proc/$PID/maps 2>/dev/null; then
        HB=1; WHY="$WHY dax_hwbinder"
        log "FAIL: dax($PID) fd/maps 出现 hwbinder"
    else
        log "PASS: dax($PID) fd/maps 无 hwbinder"
    fi
fi
# ③ 已知：加载但不使用
# EN: known: loaded but unused
if [ -n "$AH" ] && grep -qE "libhidlbdlb|libdmsiface" /proc/$AH/maps 2>/dev/null; then
    log "INFO: hal 已加载 libhidlbdlb/libdmsiface，但 fd 无 hwbinder（已知：加载但不使用）"
fi
# ④ 日志出现打开 hwbinder 失败 → 说明某条路径开始碰它
# EN: log shows hwbinder open failed -> some path started touching it
if logcat -d -b all 2>/dev/null | grep -qF "Opening '/dev/hwbinder' failed"; then
    HB=1; WHY="$WHY hwbinder_open_failed"
    log "FAIL: 日志出现 Opening '/dev/hwbinder' failed"
fi
[ "$HB" = "1" ] && OK=0

HAL=$(pidof -s audiohalservice.qti 2>/dev/null)
log "INFO pid=${PID:-none} HAL=${HAL:-none} dap=$DAP enabled=${EN:-?}"

REC=$(logcat -d -s DaxAfDog 2>/dev/null | tail -2 | tr '\n' ' ')
[ -n "$REC" ] && log "INFO AfDog: $REC"

if [ "$OK" = "1" ]; then
    date '+%Y-%m-%d %H:%M:%S' > "$GPRO/boot_ok" 2>/dev/null
    echo "active" > "$GPRO/status" 2>/dev/null
    echo 0 > "$GPRO/boot_try" 2>/dev/null
    log "健康检查通过（pid=$PID dap=1 enabled=y HAL=${HAL:-?}）"
else
    echo "degraded" > "$GPRO/status" 2>/dev/null
    log "健康检查未通过:${WHY}（仅记录，不重启）"
fi
exit 0
