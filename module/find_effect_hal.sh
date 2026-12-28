#!/system/bin/sh
# find_effect_hal.sh —— 找出「服务 effect AIDL」的 HAL 进程
# EN: find_effect_hal.sh — find the HAL process serving "effect AIDL"
#
# 判据（the reviewer E4 收紧后）：
# EN: Criterion (after the reviewer E4 tightened it):
#   1) /proc/<pid>/cmdline 的可执行路径在 */bin/hw/ 下（排除 audioserver 客户端、vendor extn）
# EN:   1) the executable path in /proc/<pid>/cmdline is under */bin/hw/ (excludes audioserver clients, vendor extn)
#   2) /proc/<pid>/maps 含 /vendor/lib64/soundfx/（真的加载了 vendor effect 库）
# EN:   2) /proc/<pid>/maps contains /vendor/lib64/soundfx/ (really loaded the vendor effect lib)
# 输出：每行 "<pid> <64|32> <exe 路径>"
# EN: output: one line per match "<pid> <64|32> <exe path>"
#
# 实测（A16）：唯一命中 6471 /vendor/bin/hw/audiohalservice.qti
# EN: measured (A16): the only hit 6471 /vendor/bin/hw/audiohalservice.qti
#   2092 /system_ext/bin/qtiaudiohalvendorextn  → 被 1) 排除
# EN:   2092 /system_ext/bin/qtiaudiohalvendorextn  -> excluded by 1)
#   6468 /system/bin/audioserver                → 被 1) 排除
# EN:   6468 /system/bin/audioserver                -> excluded by 1)

for d in /proc/[0-9]*; do
    pid=${d#/proc/}
    cmd=$(tr '\0' ' ' < "$d/cmdline" 2>/dev/null)
    [ -z "$cmd" ] && continue
    exe=${cmd%% *}
    case "$exe" in
        */bin/hw/*) ;;
        *) continue ;;
    esac
    grep -q '/vendor/lib64/soundfx/' "$d/maps" 2>/dev/null || continue
    # ELF class：e_ident[4]，1=32 位，2=64 位
    # EN: ELF class: e_ident[4], 1=32-bit, 2=64-bit
    cls=$(dd if="$d/exe" bs=1 skip=4 count=1 2>/dev/null | od -An -tu1 2>/dev/null | tr -d ' ')
    if [ "$cls" = "2" ]; then bits=64; else bits=32; fi
    echo "$pid $bits $exe"
done
