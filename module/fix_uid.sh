#!/system/bin/sh
# fix_uid.sh —— 修正 App 数据目录属主（uid 随重装变化，不能写死）
# EN: fix_uid.sh — fix the owner of the app data dir (uid changes on reinstall, cannot be hard-coded)
#   用在 service.sh 开机阶段（boot_completed 之后），防止「UI 细项消失」复现
# EN:   used in service.sh at boot (after boot_completed), to prevent "UI detail items disappear" from coming back
#   同时覆盖 /data/user/0 与 /data/user_de/0
# EN:   covers both /data/user/0 and /data/user_de/0
#   用法: sh fix_uid.sh [包名...]
# EN:   usage: sh fix_uid.sh [package names...]
set -u
# pm 在开机早期不可用：先等 boot_completed（最多 120 秒）
# EN: pm is unavailable early in boot: wait for boot_completed first (max 120 seconds)
i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 60 ]; do sleep 2; i=$((i+1)); done
def="com.motorola.dolby.dolbyui com.dolby.daxservice.dolbyprovider"
pkgs=${*:-$def}
log(){ echo "$(date '+%m-%d %H:%M:%S') [fixuid] $*" >> /data/local/tmp/dolby_fixuid.log 2>/dev/null; }

for p in $pkgs; do
    uid=$(pm </dev/null list packages -U 2>/dev/null | sed -n "s/^package:$p uid:\([0-9]*\)$/\1/p" | head -1)
    [ -n "$uid" ] || { log "$p 未安装，跳过"; continue; }

    for base in /data/user/0 /data/user_de/0; do
        d=$base/$p
        # user/0 缺目录要建（UI 重装/被清后不会自建，会导致细项消失）；user_de 不建
        # EN: if the user/0 dir is missing, create it (after UI reinstall/wiped it is not recreated, causing detail items to disappear); user_de not created
        if [ ! -d "$d" ]; then
            if [ "$base" = "/data/user/0" ]; then
                mkdir -p "$d/shared_prefs" 2>/dev/null
                log "$d 不存在 → 已创建"
            else
                continue
            fi
        fi
        cur=$(stat -c %u "$d" 2>/dev/null)
        if [ "$cur" = "$uid" ]; then
            continue
        fi
        chown -R "$uid:$uid" "$d" 2>/dev/null
        chmod 771 "$d" 2>/dev/null
        [ -d "$d/shared_prefs" ] && chmod 771 "$d/shared_prefs" 2>/dev/null
        find "$d/shared_prefs" -name "*.xml" -exec chmod 660 {} \; 2>/dev/null
        restorecon -R "$d" 2>/dev/null
        log "$p $base uid $cur -> $uid 已修正"
    done
done
