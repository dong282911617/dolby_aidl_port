#!/system/bin/sh
# v364_preflight.sh —— 只读。别人刷 v4final 之前跑，判断"能不能刷"。不改任何东西。
# EN: v364_preflight.sh — read-only. Others run it before flashing v4final, to decide "can this be flashed". Changes nothing.
# 用法: su -c 'sh v364_preflight.sh'
# EN: Usage: su -c 'sh v364_preflight.sh'
ok=1; w(){ echo "$*"; }
SDK=$(getprop ro.build.version.sdk); ABI=$(getprop ro.product.cpu.abilist)
w "Android SDK=$SDK  ABI=$ABI  SoC=$(getprop ro.soc.manufacturer)/$(getprop ro.soc.model)  platform=$(getprop ro.board.platform)"
w "SKU(ro.boot.product.vendor.sku)=[$(getprop ro.boot.product.vendor.sku)]"
[ "${SDK:-0}" -ge 35 ] 2>/dev/null && w "[OK] SDK>=35" || { w "[不支持] 需要 Android 15+ (SDK 35+)"; ok=0; }
case "$ABI" in *arm64*) w "[OK] arm64";; *) w "[不支持] 需要 arm64"; ok=0;; esac
case "$ABI" in *armeabi*|*x86*) w "[注意] 设备含 32 位 ABI；本模块只处理 64 位";; esac
# AIDL effect HAL
if ls /vendor/etc/init/ 2>/dev/null | grep -q -i effect; then :; fi
H=$(ps -A -o PID,ARGS 2>/dev/null | grep -E 'audio.*(hal|service)' | grep -v grep)
w "音频 HAL 进程:"; w "$H"
AIDL=$(grep -l -r -E 'android.hardware.audio.effect' /vendor/etc/vintf /vendor/etc/init 2>/dev/null | head -3)
w "effect AIDL 声明(vintf/init):"; w "${AIDL:-（未找到）}"
EF=$(ls /vendor/lib64/soundfx 2>/dev/null | head -50)
w "soundfx 库: "; w "$EF"
ls /vendor/lib64/ 2>/dev/null | grep -E 'android.hardware.audio.effect.*ndk' | sed 's/^/effect-ndk: /'
[ -n "$(ls /vendor/lib64/ 2>/dev/null | grep 'android.hardware.audio.effect.*ndk')" ] && w "[OK] 有 effect AIDL ndk 库" || { w "[不支持?] 未见 effect AIDL ndk 库(可能仍是 HIDL effect)"; ok=0; }
w "audio_effects 配置文件:"; ls /vendor/etc/audio_effects* /vendor/etc/audio/*/audio_effects* /vendor/etc/audio/audio_effects* 2>/dev/null
w "已有杜比包:"; pm list packages 2>/dev/null | grep -i -E 'dolby|dax'
w "SELinux: $(getenforce)"
# libhidlbase.so（平台库）：Android 15+ 的 /system/lib64 里应自带；不存在就判"不要刷"，原因写清楚
if [ -e /system/lib64/libhidlbase.so ] || [ -e /vendor/lib64/libhidlbase.so ]; then
  w "[OK] libhidlbase.so 存在（$(ls /system/lib64/libhidlbase.so /vendor/lib64/libhidlbase.so 2>/dev/null | tr '\n' ' ')）"
else
  w "[不支持] 找不到 libhidlbase.so（/system/lib64 与 /vendor/lib64 都没有）。本模块不含该库，缺它不要刷。"; ok=0
fi
[ $ok = 1 ] && w "== 结论: 满足基本条件（仍属【未验证机型】，刷前请备份、保留救砖手段）==" || w "== 结论: 不满足基本条件，请不要刷 =="
