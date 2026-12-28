#!/system/bin/sh
# dolby_snap.sh <标签> —— 只读快照：不改任何系统状态、不重启服务、不播放。
# EN: dolby_snap.sh <label> — read-only snapshot: changes no system state, restarts no service, plays nothing.
# 把音频框架/策略的完整 dump 存到 /data/local/tmp/dolby_snap/，并打印摘要。含包名等信息，分享后须删除。
# EN: dumps the full audio framework/policy dump to /data/local/tmp/dolby_snap/ and prints a summary. Contains package names etc., delete after sharing.
TAG=${1:-x}; T=/data/local/tmp/dolby_snap; mkdir -p $T
dumpsys media.audio_flinger > $T/af_$TAG.txt 2>&1
dumpsys media.audio_policy  > $T/ap_$TAG.txt 2>&1
logcat -d 2>/dev/null | grep -E 'moveEffectChain|AHAL_EffectFactoryQti|openOutput|closeOutput|createEffect|destroyEffect|DolbyAudioEffect|DolbyDapAidl: hb|DlbHidlMin|AudioFlinger: .*(Thread|output)|ioConfigChanged' > $T/log_$TAG.txt
HP=$(pidof audiohalservice.qti | cut -d' ' -f1)
echo "tag=$TAG time=$(date +%T) hal_pid=$HP"
grep -E '^VmRSS' /proc/$HP/status
echo "tombstones=$(ls /data/tombstones | wc -l)"
echo "hb总行数=$(grep -c 'DolbyDapAidl: hb' $T/log_$TAG.txt)  最后一条:"; grep 'DolbyDapAidl: hb' $T/log_$TAG.txt | tail -1
echo "DlbHidlMin行数=$(grep -c DlbHidlMin $T/log_$TAG.txt)"
echo "--- moveEffectChain 最近 10 条"; grep 'moveEffectChain' $T/log_$TAG.txt | tail -10
echo "--- 输出线程 / 效果链 / 活动 track 摘要（前 90 行）"
grep -n -E 'Output thread|Standby: |I/O handle|HAL frame count|Effect Chains|Effect ID|name: |Session State|Active tracks|Tracks of thread' $T/af_$TAG.txt | head -90
echo "SNAP_DONE $T/af_$TAG.txt ap_$TAG.txt log_$TAG.txt"
