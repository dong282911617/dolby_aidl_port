#!/system/bin/sh
# v324_s3_snapshot：只读快照（root shell）。不 kill、不重启、不写模块/系统；输出先写 /data/local/tmp（ext4），最后 cp 到 /storage。
# EN: v324_s3_snapshot: read-only snapshot (root shell). Does not kill, restart, or write the module/system; output first goes to /data/local/tmp (ext4), then copied to /storage.
# 用法：sh v324_s3_snapshot.sh <标签>      例：sh v324_s3_snapshot.sh PRE_UIOPEN   （标签只能是字母数字下划线）
# EN: Usage: sh v324_s3_snapshot.sh <label>      e.g. sh v324_s3_snapshot.sh PRE_UIOPEN   (label may only be alphanumerics and underscore)
TAG="${1:-SNAP}"; T=/data/local/tmp/v324_$TAG; rm -rf $T; mkdir -p $T
O=$T/SNAP.txt
{
echo "== $TAG $(date '+%F %T') uptime=$(cut -d' ' -f1 /proc/uptime)"
echo "-- 模块"; grep -E '^(version|versionCode)=' /data/adb/modules/dolby_aidl_port/module.prop 2>/dev/null
echo "-- 包状态(enabled: 1=启用 3=disable-user)"
for p in org.lunaris.dolby com.dolby.daxservice com.motorola.dolby.dolbyui; do
  echo "$p: $(dumpsys package $p </dev/null 2>/dev/null | grep -m1 -E 'enabled=')  installed=$(pm list packages $p </dev/null 2>/dev/null | grep -c "package:$p\$")"; done
echo "-- UI 进程是否存在(快照时)"; ps -A 2>/dev/null | grep -E 'dolbyui|daxservice' | head
echo "-- daxservice 崩溃次数(crash buffer)"; echo "count=$(logcat -b crash -d 2>/dev/null | grep -c 'daxservice')"
echo "-- 模块侧 provider 闸日志（含 ui_wait_provider 字样）"
find -L /data/adb/gpro /data/local/tmp /data/adb/modules/dolby_aidl_port -maxdepth 2 \( -name '*.log' -o -name '*.txt' \) 2>/dev/null | head -40 | xargs grep -hE 'provider|ui_wait' 2>/dev/null | tail -15
echo "-- ROM Dolby DB(只读 md5/大小/mtime，绝不改)"; ls -l /data/vendor/dolby/dax_sqlite3.db 2>/dev/null; md5sum /data/vendor/dolby/dax_sqlite3.db 2>/dev/null
echo "-- UI DB 文件"; nsenter -t 1 -m -- ls -l /data/data/com.motorola.dolby.dolbyui/databases/ 2>/dev/null
echo "-- DSP/HAL"; logcat -d 2>/dev/null | grep -E 'dsp=[0-9]+ broken=' | tail -2
} > $O 2>&1
# UI DB 拷贝（供 linux 环境用 sqlite3 分析 device_settings/device_profile_settings/geq_presets）
# EN: UI DB copy (for sqlite3 analysis on Linux of device_settings/device_profile_settings/geq_presets)
mkdir -p $T/uidb
for f in dolby.db dolby.db-wal dolby.db-shm; do nsenter -t 1 -m -- cat /data/data/com.motorola.dolby.dolbyui/databases/$f > $T/uidb/$f 2>/dev/null; done
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
mkdir -p $D/v324/$TAG && cp -r $T/* $D/v324/$TAG/ && echo "已拷到 $D/v324/$TAG" 
cat $O | head -60
