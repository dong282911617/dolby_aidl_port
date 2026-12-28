#!/system/bin/sh
# dolby_install.sh —— 更新包幂等安装（the reviewer V113 §2 规格）
# EN: dolby_install.sh — idempotent install of update packages (the reviewer V113 section 2 spec)
# 由 service.sh 在后台调用；等 boot_completed 后执行一次。
# EN: called by service.sh in background; runs once after boot_completed.
MODDIR=${0%/*}
LOG=$MODDIR/install.log
TMP=/data/local/tmp/dolby_inst
log() { echo "$(date '+%m-%d %H:%M:%S') [inst] $*" >> "$LOG" 2>/dev/null; }

i=0
while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 150 ]; do sleep 2; i=$((i+1)); done
sleep 5
mkdir -p "$TMP"

read_versions() {
    [ -f "$MODDIR/apk/VERSIONS" ] || return 1
    VC_DAX=$(grep -E '^com\.dolby\.daxservice=' "$MODDIR/apk/VERSIONS" | head -1 | cut -d= -f2)
    VC_UI=$(grep -E '^com\.motorola\.dolby\.dolbyui=' "$MODDIR/apk/VERSIONS" | head -1 | cut -d= -f2)
    [ -n "$VC_DAX" ] && [ -n "$VC_UI" ] || return 1
}

ensure_pkg() {
    PKG=$1; UPD=$2; WANT=$3
    if [ -z "$WANT" ] || [ ! -f "$UPD" ]; then log "$PKG: 缺更新包或版本号，跳过"; return; fi
    cur_vc=$(dumpsys package "$PKG" 2>/dev/null | grep -m1 'versionCode=' | sed 's/.*versionCode=\([0-9]*\).*/\1/')
    cur_path=$(dumpsys package "$PKG" 2>/dev/null | grep -m1 'codePath=' | sed 's/.*codePath=//')
    if [ -z "$cur_vc" ]; then log "$PKG: 系统副本未被扫描（需重启一次）"; return; fi
    if [ "$cur_vc" = "$WANT" ] && [ "${cur_path#/data/app}" != "$cur_path" ]; then
        log "$PKG: 已是目标版本 $WANT，跳过"; return
    fi
    if [ "$cur_vc" -gt "$WANT" ] 2>/dev/null; then
        log "$PKG: 已装版本 $cur_vc 高于目标 $WANT（系统副本被改？）→ 不动作"; return
    fi
    cp -f "$UPD" "$TMP/$PKG.apk" && chmod 644 "$TMP/$PKG.apk" || { log "$PKG: 复制更新包失败"; return; }
    case "$cur_path" in
        /data/app*)
            log "$PKG: 存在旧更新包，先 pm uninstall"
            out=$(pm </dev/null uninstall "$PKG" 2>&1)
            case "$out" in
                *Success*) log "$PKG: uninstall OK" ;;
                *) log "$PKG: uninstall 失败（不 disable，继续覆盖安装）: $out" ;;
            esac ;;
    esac
    out=$(pm </dev/null install -r -d "$TMP/$PKG.apk" 2>&1)
    case "$out" in
        *Success*)
            log "$PKG: install OK -> $WANT"
            pm </dev/null enable --user 0 "$PKG" >/dev/null 2>&1
            rm -f "$TMP/$PKG.apk"
            sleep 10
            if [ -z "$(pidof "$PKG" 2>/dev/null)" ]; then log "$PKG: 装后 10s 进程未起（需再重启一次）"; fi ;;
        *)
            log "$PKG: install 失败（不 disable）: $out"
            rm -f "$TMP/$PKG.apk" ;;
    esac
}

log "=== ensure start ==="
if read_versions; then
    ensure_pkg com.dolby.daxservice "$MODDIR/apk/daxService_update.apk" "$VC_DAX"
    ensure_pkg com.motorola.dolby.dolbyui "$MODDIR/apk/dolbyui_update.apk" "$VC_UI"
else
    log "缺 apk/VERSIONS，跳过"
fi
log "=== ensure done ==="

# ---- 自愈：这两个包若出现在"已禁用包"列表里就启用（不碰其他 Dolby 包）----
# EN: ---- self-heal: if these two packages appear in the "disabled packages" list, enable them (touch no other Dolby package) ----
# 判据用 pm list packages -d（包级禁用），不用 dumpsys 里的 enabled= 字段（那里有多处值）
# EN: judge from pm list packages -d (package-level disabled), not the enabled= field in dumpsys (it has several values)
heal_disabled() {
    _dl=$(pm </dev/null list packages -d --user 0 2>/dev/null)
    for _p in com.dolby.daxservice com.motorola.dolby.dolbyui; do
        if echo "$_dl" | grep -qx "package:$_p"; then
            pm </dev/null enable --user 0 "$_p" >/dev/null 2>&1 && log "$_p: 自愈 从禁用列表启用 -> pm enable"
        fi
    done
}
heal_disabled

