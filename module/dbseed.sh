#!/system/bin/sh
# dbseed.sh —— 参数库不存在或为 0 字节时，用本模块自带的空表结构建库
# EN: dbseed.sh — when the parameter DB is missing or 0 bytes, create it from the module's own empty-table schema
# 用法: sh dbseed.sh <库路径>
# EN: usage: sh dbseed.sh <db path>
# 只建表，不含任何调音数值；调音数据由原厂 libdlbdsservice 启动时按本机 dax-default.xml 自行灌入（V389 真机验证）。
# EN: Creates tables only, no tuning values; the stock libdlbdsservice fills the data from this device's dax-default.xml at start (verified on device, V389).
DB="$1"
MODDIR=${MODDIR:-$(dirname "$(readlink -f "$0")")}
B="$MODDIR/dbset"
S="$MODDIR/dbfiles/dax_schema.sql"
[ -n "$DB" ] || { echo "usage: dbseed.sh <db>"; exit 2; }
[ -s "$DB" ] && exit 0
[ -s "$S" ] || { echo "dbseed: no schema $S"; exit 1; }
chmod 755 "$B" 2>/dev/null
[ -x "$B" ] || { echo "dbseed: dbset not executable"; exit 1; }
mkdir -p "$(dirname "$DB")" 2>/dev/null
rm -f "$DB" "$DB"-journal "$DB"-wal "$DB"-shm
if "$B" "$DB" < "$S"; then
  chown media:audio "$DB" 2>/dev/null
  chmod 664 "$DB" 2>/dev/null
  chcon u:object_r:vendor_audio_data_file:s0 "$DB" 2>/dev/null
  echo "dbseed: created empty-table DB $DB"
else
  rm -f "$DB"; echo "dbseed: create failed"; exit 1
fi
