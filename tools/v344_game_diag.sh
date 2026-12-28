#!/system/bin/sh
# v344_game_diag.sh —— 只读抓取：游戏音频走哪个输出线程、DAP 效果链挂在哪个线程
# EN: v344_game_diag.sh — read-only capture: which output thread game audio uses, which thread the DAP effect chain hangs on
# 用法: sh v344_game_diag.sh <TAG>      （先让用户在手机上开着王者荣耀并且有声音，再运行；脚本本身不放音频、不改属性、不重启任何东西）
# EN: Usage: sh v344_game_diag.sh <TAG>      (first let the user have Honor of Kings open on the phone with sound, then run; the script plays no audio, changes no property, restarts nothing)
# 每 5 秒抓一次，共 3 次；写 /data/local/tmp（ext4），最后 cp 到 /sdcard/dolby-port/v344/
# EN: Capture every 5 seconds, 3 times in total; written to /data/local/tmp (ext4), then copied to /sdcard/dolby-port/v344/
TAG=${1:-game}
D=/data/local/tmp/v344_$TAG
mkdir -p "$D"
{
 echo "ro.audio.max_fast_tracks=$(getprop ro.audio.max_fast_tracks)"
 echo "af.fast_track_multiplier=$(getprop af.fast_track_multiplier)"
 echo "ro.build.fingerprint=$(getprop ro.build.fingerprint)"
 echo "audio.sys props:"; getprop | grep -E '^\[(ro|persist|vendor)\.audio\.' 
} > "$D/props.txt" 2>&1
dumpsys media.audio_policy </dev/null > "$D/policy.txt" 2>&1
dumpsys audio </dev/null > "$D/audio_service.txt" 2>&1
i=1
while [ $i -le 3 ]; do
  dumpsys media.audio_flinger </dev/null > "$D/af_$i.txt" 2>&1
  logcat -d -v time 2>/dev/null </dev/null | grep -E 'DolbyDapAidl: hb ' | tail -5 > "$D/hb_$i.txt"
  i=$((i+1)); [ $i -le 3 ] && sleep 5
done
# 前台应用（只读）
# EN: foreground app (read only)
dumpsys activity activities </dev/null 2>/dev/null | grep -E 'topResumedActivity|mResumedActivity' | head -3 > "$D/fg.txt"
mkdir -p /sdcard/dolby-port/v344
cp -r "$D" /sdcard/dolby-port/v344/ 2>/dev/null && echo "已复制到 /sdcard/dolby-port/v344/v344_$TAG" || echo "复制失败: $D"
