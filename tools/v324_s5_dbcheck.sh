#!/bin/bash
# v324_s5_dbcheck：linux 环境运行。用法：bash v324_s5_dbcheck.sh <标签>   读取 dolby-port/v324/<标签>/uidb/dolby.db*
# EN: v324_s5_dbcheck: runs on Linux. Usage: bash v324_s5_dbcheck.sh <label>   reads dolby-port/v324/<label>/uidb/dolby.db*
D=/storage/emulated/0/dolby-port; [ -d $D ] || D=/sdcard/dolby-port
S=$D/v324/$1/uidb; [ -f $S/dolby.db ] || { echo "没有 $S/dolby.db（该时点 UI 库还不存在 = 说明 UI 还没跑过）"; exit 0; }
W=/tmp/v324db_$1; rm -rf $W; mkdir -p $W; cp $S/dolby.db* $W/
sqlite3 $W/dolby.db <<'SQL'
.headers on
select 'device_settings' t, count(*) n from device_settings;
select uid,deviceId,deviceType,currentProfile from device_settings;
select 'device_profile_settings' t, count(*) n from device_profile_settings;
select 'geq_presets' t, count(*) n from geq_presets;
select deviceId,profile,count(*) c from geq_presets group by deviceId,profile having c>5;
SQL
