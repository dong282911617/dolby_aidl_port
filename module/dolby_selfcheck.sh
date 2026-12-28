#!/system/bin/sh
# dolby_selfcheck.sh —— 只读自检（不改任何文件、不重启任何服务、不 chcon、不 pm 写操作）
# EN: dolby_selfcheck.sh — read-only self check (changes no file, restarts no service, no chcon, no pm write)
# 用法: sh dolby_selfcheck.sh > /data/local/tmp/selfcheck.txt 2>&1
# EN: usage: sh dolby_selfcheck.sh > /data/local/tmp/selfcheck.txt 2>&1
# 输出里不含用户数据；含设备指纹/版本，分享前自行判断。
# EN: output contains no user data; contains device fingerprint/version, judge before sharing.
echo "== 基本"
echo "sdk=$(getprop ro.build.version.sdk) rel=$(getprop ro.build.version.release) abi=$(getprop ro.product.cpu.abilist)"
echo "vendor_sdk=$(getprop ro.vendor.build.version.sdk) fp=$(getprop ro.vendor.build.fingerprint)"
echo "== AIDL effect HAL 版本（vendor / system）"
for d in /vendor/lib64 /system/lib64; do
  ls $d 2>/dev/null | grep -E '^android\.hardware\.audio\.effect-V[0-9]+-ndk\.so$' | sed "s|^|$d: |"
done
echo "== 音频 HAL 进程"
HP=""
for p in $(ps -A -o pid,args 2>/dev/null | awk '$2 ~ /\/bin\/hw\/.*audio/ {print $1}'); do
  if grep -q "/soundfx/" /proc/$p/maps 2>/dev/null; then HP=$p; echo "hal_pid=$p $(tr '\0' ' ' < /proc/$p/cmdline)"; fi
done
[ -z "$HP" ] && echo "未找到加载 soundfx 的音频 HAL 进程"
echo "== HAL 内已映射的 Dolby/引擎库"
[ -n "$HP" ] && grep -oE '/[^ ]*(libdlbdap_aidl|libswdap|libdlbdsservice|libdmsiface|libhidlbdlb|libdlbpreg|libdapparamstorage)[^ ]*' /proc/$HP/maps | sort -u
echo "== HAL 是否持有 hwbinder fd"
[ -n "$HP" ] && { ls -l /proc/$HP/fd 2>/dev/null | grep -c hwbinder; }
echo "== 引擎链依赖库是否存在（存在位置仅供参考，linker namespace 以 HAL maps 为准）"
for l in libutils libcutils libaudioutils libstagefright_foundation libxml2 libsqlite libcrypto libbase libvndksupport libbinder_ndk libc++ libdl liblog; do
  r=""; for d in /vendor/lib64 /system/lib64 /apex/com.android.vndk.current/lib64; do [ -e $d/$l.so ] && r="$r $d"; done
  m=""; [ -n "$HP" ] && grep -q "/$l.so" /proc/$HP/maps 2>/dev/null && m=" [HAL已映射]"
  echo "$l:${r:- 缺失}$m"
done
echo "== 引擎文件指纹（我们自带的 libswdap 应为 1405056）"
for f in /vendor/lib64/libswdap.so /vendor/lib64/soundfx/libdlbdap_aidl.so; do
  # stat -c %C 在部分系统（toybox）上只回字面 C，改用 ls -Zd 取 SELinux 上下文
  # EN: stat -c %C returns only the literal C on some systems (toybox), use ls -Zd to get the SELinux context
  [ -e $f ] && echo "$f size=$(stat -c %s $f) label=$(ls -Zd "$f" 2>/dev/null | awk '{print $1}')"
done
echo "== 引擎补丁字节检查（只检查，不修改；仅对已验证的 V3 变体 size=3259456 有意义）"
V=/vendor/lib64/soundfx/libdlbdap_aidl.so
if [ -e $V ] && [ "$(stat -c %s $V)" = 3259456 ]; then
  b=$(od -An -tx1 -j $((0x13b550)) -N 8 $V 2>/dev/null | tr -d ' \n')
  [ "$b" = "e80304aa1f2003d5" ] && echo "补丁字节 OK（mov x8,x4; nop）" || echo "!! 补丁字节不符: $b"
else
  echo "跳过：该文件不是已验证的 V3 变体（size 不是 3259456）"
fi
echo "== DlbHidlMin 垫片 stub 触发计数（0 为正常；非 0 说明某个 HIDL stub 被调用过，请连同日志反馈）"
logcat -d -s DlbHidlMin 2>/dev/null | grep -vE '^-+ beginning' | grep -c .
echo "== 模块状态"
M=/data/adb/modules/dolby_aidl_port
grep -E '^(version|versionCode)=' $M/module.prop 2>/dev/null
ls $M 2>/dev/null | grep -E '^(disable|remove|skip_mount|update|SKIPPED_REASON)$' || echo "无禁用/跳过标记"
echo "== 近期 dlopen/符号错误（只统计与 Dolby 相关的行，最多 20 行）"
logcat -d 2>/dev/null | grep -iE 'dlopen failed|cannot locate symbol|library ".*" not found' | grep -iE 'dlb|swdap|dms|hidlbdlb|dolby' | tail -20
echo "== avc 拒绝计数（audio_effects / dolby）"
logcat -d 2>/dev/null | grep -c 'avc: denied.*\(audio_effects\|dolby\|dlb\)'
echo "== 结束"
