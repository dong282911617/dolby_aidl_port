#!/system/bin/sh
# vlout.sh —— 修改 响度目标（越负越安静）（列 volume_leveler_out_target）
# EN: vlout.sh — change loudness target (more negative = quieter) (column volume_leveler_out_target)
# 用法:
# EN: usage:
#   sh /data/adb/modules/dolby_aidl_port/vlout.sh               查看当前值
# EN:   sh /data/adb/modules/dolby_aidl_port/vlout.sh               show the current value
#   sh /data/adb/modules/dolby_aidl_port/vlout.sh <值>          改全部档位
# EN:   sh /data/adb/modules/dolby_aidl_port/vlout.sh <value>       change all profiles
#   sh /data/adb/modules/dolby_aidl_port/vlout.sh <值> <档位>   只改一档（智能/电影/音乐/自定义/游戏）
# EN:   sh /data/adb/modules/dolby_aidl_port/vlout.sh <value> <profile>  change one profile only (smart/movie/music/custom/game)
#   sh /data/adb/modules/dolby_aidl_port/vlout.sh restore       回出厂
# EN:   sh /data/adb/modules/dolby_aidl_port/vlout.sh restore       back to factory
# 可选值: -320 默认 / -352 / -384 / -416 / -448
# EN: allowed values: -320 default / -352 / -384 / -416 / -448
set -u
D=$(dirname "$(readlink -f "$0")"); DB=/data/vendor/dolby/dax_sqlite3.db; B=$D/dbset
q(){ "$B" "$DB" "$1"; }
idof(){ case "$1" in [0-4]) echo "$1";; 智能|智能音效) echo 0;; 电影) echo 1;; 音乐) echo 2;; 自定义) echo 3;; 游戏) echo 4;; *) echo "";; esac; }
show(){ q "select '  '||profile_id||'  volume_leveler_out_target='||volume_leveler_out_target from profile_endpoints where custom_name='custom' and endpoint='speaker' order by profile_id"; }
V=${1:-}
[ -z "$V" ] && { echo "当前值（0智能 1电影 2音乐 3自定义 4游戏）："; show; echo; echo "可选: -320 默认 / -352 / -384 / -416 / -448"; exit 0; }
P=${2:-}
if [ -n "$P" ]; then ID=$(idof "$P"); [ -n "$ID" ] || { echo "档位要写 智能/电影/音乐/自定义/游戏"; exit 2; }
  W="custom_name='custom' AND endpoint='speaker' AND profile_id='$ID'"; else W="custom_name='custom' AND endpoint='speaker'"; fi
if [ "$V" = restore ]; then
  q "UPDATE profile_endpoints SET volume_leveler_out_target=(SELECT d.volume_leveler_out_target FROM profile_endpoints d WHERE d.custom_name='default' AND d.endpoint='speaker' AND d.profile_id=profile_endpoints.profile_id) WHERE $W"
else
  q "UPDATE profile_endpoints SET volume_leveler_out_target='$V' WHERE $W"
fi
echo "已写入 $V → 执行 killall audiohalservice.qti 生效"; show
