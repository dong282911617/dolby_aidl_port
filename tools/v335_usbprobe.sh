#!\/system\/bin\/sh
# v335_usbprobe：USB-C 有线耳机输出路径的只读探针（root shell）。
# EN: v335_usbprobe: read-only probe of the USB-C wired headphone output path (root shell).
# 用途：确认插入 USB 耳机后，DAP 是否仍工作、设备分支是否切换、引擎实例是否被重建。
# EN: Purpose: confirm whether after plugging in USB headphones DAP still works, the device branch switches, the engine instance is rebuilt.
# 只读：不改设置、不 kill、不重启、不 setprop。输出先写 /data/local/tmp，最后 cp 到 /sdcard/Download/v335。
# EN: Read-only: changes no setting, does not kill or restart or setprop. Output first to /data/local/tmp, then copied to /sdcard/Download/v335.
# 用法: sh v335_usbprobe.sh <标签>      例: sh v335_usbprobe.sh USB_ON / USB_OFF
# EN: Usage: sh v335_usbprobe.sh <label>      e.g. sh v335_usbprobe.sh USB_ON / USB_OFF
TAG="${1:-USB}"; T=/data/local/tmp/v335_$TAG; rm -rf $T; mkdir -p $T
S=$(date '+%F %T')
{
echo "== $TAG start=$S hal_pid=$(pidof audiohalservice.qti 2>/dev/null | head -1) dax_pid=$(pidof com.dolby.daxservice 2>/dev/null | head -1)"
echo "-- 当前输出设备（USB 插入后应出现 usb_headset / OUT_DEVICE）"
dumpsys audio </dev/null 2>/dev/null | grep -E 'Devices:|STREAM_MUSIC|usb' | head -8
echo "-- audio_flinger 输出线程与设备"
dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -iE 'Output thread|usb|OUT_DEVICE|Devices' | head -12
echo "-- DAP 客户端与描述符 flags"
dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -A3 -E 'name: DAP' | head -12
dumpsys media.audio_flinger </dev/null 2>/dev/null | grep -E 'flags: 0004' | head -4
echo "-- 引擎心跳（连续 3 条，看 dsp/blk/电平）"
logcat -d -s DolbyDapAidl 2>/dev/null | grep 'hb ' | tail -3
echo "-- 设备跟踪相关日志（tuning 来源 / device 下发）"
logcat -d -v time -T "$S" 2>/dev/null | grep -iE 'DolbyDapAidl|DolbyDap|device|port=|tuning' | tail -12
} > $T/probe.txt 2>&1
D=/sdcard/Download/v335; mkdir -p $D; cp -r $T $D/ 2>/dev/null
echo "已写 $D/v335_$TAG"
cat $T/probe.txt
