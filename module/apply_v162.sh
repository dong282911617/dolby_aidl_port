#!/system/bin/sh
# 用 v1.62 原包的 golden.db 覆盖当前库的 custom 套（只覆盖 custom，default 不动）
# EN: overwrite the current db's custom set with the v1.62 original package's golden.db (custom only, default untouched)
M=/data/adb/modules/dolby_aidl_port
DB=/data/vendor/dolby/dax_sqlite3.db
SRC=/data/local/tmp/eta/dax_sqlite3.golden.db
[ -f "$SRC" ] || { echo "缺 $SRC"; exit 1; }
SQL="ATTACH '$SRC' AS src;"
for t in profile_endpoints geq_presets ieq_presets profiles tunings device_tunings; do
  cols=$("$M/dbset" "$DB" "PRAGMA table_info($t)" 2>/dev/null | awk -F'|' '{print $2}' | grep -vE '^(_id|custom_name)$' | tr '\n' ',' | sed 's/,$//')
  [ -z "$cols" ] && { echo "skip $t"; continue; }
  SQL="$SQL DELETE FROM $t WHERE custom_name='custom';
INSERT INTO $t (custom_name,$cols) SELECT 'custom',$cols FROM src.$t WHERE custom_name='custom';"
done
SQL="$SQL DETACH src;"
"$M/dbset" "$DB" "$SQL" 2>&1
echo "rc=$?"
for t in profile_endpoints geq_presets profiles; do
  echo "$t custom=$("$M/dbset" "$DB" "select count(*) from $t where custom_name='custom'" 2>/dev/null)"
done
