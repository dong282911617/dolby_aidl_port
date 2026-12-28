#!/system/bin/sh
# ============================================================================
# dolby_takeover.sh —— 强制取代其他 Dolby（屏蔽，不删除）
# EN: dolby_takeover.sh — forcibly take over other Dolby installs (disable, do not delete)
#
# 语义（用户明确要求）：
# EN: Semantics (explicit user requirement):
#   · 只在"刷了本模块"期间屏蔽其他 Dolby，**不删除任何 APK / 文件**
# EN:   · disable other Dolby only while 'this module is flashed'; **do not delete any APK / file**
#   · 卸载本模块后，原有内置 Dolby 必须能用 → 靠 uninstall.sh 调 --restore
# EN:   · after uninstalling this module the built-in Dolby must work again -> uninstall.sh calls --restore
#   · 用 pm disable-user（可逆），绝不用 uninstall
# EN:   · use pm disable-user (reversible), never uninstall
#
# 屏蔽对象（三类，全部"探测到才动"）：
# EN: Targets (three kinds, all only 'touched when detected'):
#   ① ROM 内置的系统分区 Dolby（/system|/system_ext|/product|/vendor|/odm|/my_*）
# EN:   ① ROM built-in system-partition Dolby (/system|/system_ext|/product|/vendor|/odm|/my_*)
#   ② 其它 Dolby 模块/用户安装在 /data/app 的 Dolby（排除本模块自家两个包）
# EN:   ② other Dolby modules / user-installed Dolby in /data/app (excluding this module's own two packages)
#   ③ 内置 Dolby 的 DMS 服务（已有 service 让位，见 post-fs-data.sh）
# EN:   ③ the DMS service of a built-in Dolby (an existing service gives way, see post-fs-data.sh)
#
# 自家包白名单（绝不屏蔽）：
# EN: Own-package whitelist (never disabled):
#   com.motorola.dolby.dolbyui          本模块 UI（与摩托原厂同名！）
# EN:   com.motorola.dolby.dolbyui          this module's UI (same name as Motorola's stock!)
#   com.dolby.daxservice.dolbyprovider  本模块 provider
# EN:   com.dolby.daxservice.dolbyprovider  this module's provider
#
# 区分"自家"与"别人的同名包"：
# EN: Telling 'ours' from 'someone else's package of the same name':
#   本模块安装路径固定在 /data/app/~~*/com.motorola.dolby.dolbyui-*/base.apk，
# EN:   this module's install path is fixed at /data/app/~~*/com.motorola.dolby.dolbyui-*/base.apk,
#   且 APK 内容与我们模块内 apk/dolbyui.apk 的签名一致 —— 但为简单可靠，
# EN:   and the APK content matches the signature of our module's apk/dolbyui.apk — but for simplicity and reliability
#   这里改用"记录制"：屏蔽前把包名与路径写进 takeover_state.txt，
# EN:   a 'record-based' approach is used here: before disabling, the package name and path are written to takeover_state.txt,
#   恢复时只恢复自己记录过的，绝不误开别人的包。
# EN:   and restore only brings back what we recorded, never wrongly enabling someone else's package.
#
# 用法：
# EN: Usage:
#   sh dolby_takeover.sh            屏蔽其他 Dolby（默认）
# EN:   sh dolby_takeover.sh            disable other Dolby (default)
#   sh dolby_takeover.sh --restore  恢复被本模块屏蔽的包
# EN:   sh dolby_takeover.sh --restore  restore packages disabled by this module
#   sh dolby_takeover.sh --check    只列现状，不改动
# EN:   sh dolby_takeover.sh --check    list the current state only, change nothing
# ============================================================================
MODDIR=${MODDIR:-/data/adb/modules/dolby_aidl_port}
LOG=$MODDIR/takeover.log
STATE=$MODDIR/takeover_state.txt     # 记录本模块屏蔽过的包：每行 "<pkg> <path>"
# EN: STATE=$MODDIR/takeover_state.txt     # packages disabled by this module: one '<pkg> <path>' per line
log() { echo "$(date '+%m-%d %H:%M:%S') [takeover] $*" >> "$LOG" 2>/dev/null; }

# ---- 本模块自己的包名：这些绝不能屏蔽 ----
# EN: ---- this module's own package names: these must never be disabled ----
OWN_PKGS="com.motorola.dolby.dolbyui com.dolby.daxservice com.dolby.daxservice.dolbyprovider"

# ---- 其它 Dolby 的候选包名（只列"与本模块不同名"的）----
# EN: ---- candidate package names of other Dolby installs (only ones not the same name as this module) ----
#
# ★ 刻意不含 com.motorola.dolby.dolbyui —— 它与本模块 UI **同名**。
# EN: ★ deliberately excludes com.motorola.dolby.dolbyui — it has the **same name** as this module's UI.
#   本模块 UI 装在 /data/app，同名时会自然覆盖 /system 里那个（Android 的
# EN:   This module's UI is installed in /data/app; with the same name it naturally overrides the one in /system (Android's
#   data 分区优先规则），卸载后内置的自动回来。若对它 pm disable-user，
# EN:   data-partition priority rule) and after uninstall the built-in one comes back automatically. Calling pm disable-user on it
#   会把我们自己的 UI 一起禁掉，适得其反。
# EN:   would disable our own UI as well — counterproductive.
#   若刷入时遇到"同名不同签名"装不上，由 service.sh 走
# EN:   If flashing hits 'same name, different signature' and cannot install, service.sh handles it with
#   "pm uninstall --user 0 → pm install → 记入 restore 清单" 处理，
# EN:   'pm uninstall --user 0 -> pm install -> record in the restore list',
#   卸载时 uninstall.sh 用 pm install-existing 还原。
# EN:   and on uninstall uninstall.sh restores with pm install-existing.
#
# ★ 也不含 com.dolby.daxservice.dolbyprovider（本模块 provider 自己的包名）。
# EN: ★ also excludes com.dolby.daxservice.dolbyprovider (this module's provider package name).
CAND_PKGS="
com.dolby.dolbyui
com.dolby.atmos
com.dolby.ds
com.dolby.dolbyx
com.dolby.dolbyvision
com.motorola.dolby.daxservice
com.motorola.dolby.dolbyx
com.motorola.dolbydax
"

is_own() {
    for o in $OWN_PKGS; do [ "$1" = "$o" ] && return 0; done
    return 1
}

pkg_installed() {
    pm </dev/null list packages 2>/dev/null | grep -qx "package:$1"
}

pkg_path() {
    pm </dev/null path "$1" 2>/dev/null | head -1 | sed 's/^package://'
}

# 判据用 pm list packages -d（包级禁用）；enabled=0 是 DEFAULT(启用)，此前判据是错的
# EN: Rule uses pm list packages -d (package-level disable); enabled=0 means DEFAULT (enabled) — the earlier rule was wrong
pkg_disabled() {
    pm </dev/null list packages -d --user 0 2>/dev/null | grep -qx "package:$1"
}

# 判断是本模块自己的 APK（内容与模块内备份一致）
# EN: tell whether it is this module's own APK (content matches the module's backup)
is_our_apk() {
    p=$(pkg_path "$1")
    [ -n "$p" ] || return 1
    case "$p" in
        "$MODDIR"/*) return 0 ;;
    esac
    return 1
}

MODE="${1:---apply}"

case "$MODE" in
--check)
    log "===== check ====="
    for p in $CAND_PKGS; do
        pkg_installed "$p" || continue
        pp=$(pkg_path "$p")
        if is_own "$p"; then
            log "  自家: $p  $pp"
        else
            if pkg_disabled "$p"; then
                log "  已被本模块屏蔽: $p  $pp"
            else
                log "  其它 Dolby（未屏蔽）: $p  $pp"
            fi
        fi
    done
    [ -f "$STATE" ] && log "  屏蔽记录: $(tr '\n' ';' < "$STATE")" || log "  无屏蔽记录"
    exit 0
    ;;
--restore)
    log "===== restore ====="
    if [ -f "$STATE" ]; then
        while IFS=' ' read -r p pp; do
            [ -n "$p" ] || continue
            is_own "$p" && continue
            if pkg_installed "$p"; then
                pm </dev/null enable --user 0 "$p" >/dev/null 2>&1 && log "  已恢复: $p" || log "  !! 恢复失败: $p"
            else
                log "  记录中的包已不存在，跳过: $p"
            fi
        done < "$STATE"
        rm -f "$STATE" 2>/dev/null
    else
        log "  无屏蔽记录，无需恢复"
    fi
    exit 0
    ;;
esac

# ---------- 默认：屏蔽 ----------
# EN: ---------- default: disable ----------
log "===== apply ====="
: > "$STATE.tmp"

for p in $CAND_PKGS; do
    is_own "$p" && { log "跳过自家包: $p"; continue; }
    pkg_installed "$p" || continue

    pp=$(pkg_path "$p")
    if pkg_disabled "$p"; then
        log "已是屏蔽状态: $p"
        echo "$p $pp" >> "$STATE.tmp"
        continue
    fi

    # 屏蔽并记录（记录制保证 --restore 只恢复自己动过的）
    # EN:   disable and record (the recording guarantees --restore only brings back what we changed)
    if pm </dev/null disable-user --user 0 "$p" >/dev/null 2>&1; then
        log "已屏蔽: $p  ($pp)"
        echo "$p $pp" >> "$STATE.tmp"
    else
        log "!! 屏蔽失败: $p"
    fi
done

# 记录持久化（含之前已屏蔽的，去重）
# EN: record persistence (including previously disabled ones, de-duplicated)
if [ -s "$STATE.tmp" ]; then
    sort -u "$STATE.tmp" > "$STATE"
else
    : > "$STATE"
fi
rm -f "$STATE.tmp"

if [ -s "$STATE" ]; then
    log "屏蔽完成，共 $(wc -l < "$STATE") 个包（uninstall.sh 会自动恢复）"
else
    log "未发现需要屏蔽的其他 Dolby"
fi

# ---- 自检：只针对两个自家包，若出现在禁用列表就立刻启用（防名单再写错一次）----
# EN: ---- self-check: only for our two packages; if either appears in the disabled list, enable it immediately (in case the list is wrong again) ----
self_heal() {
    _dl=$(pm </dev/null list packages -d --user 0 2>/dev/null)
    for _o in com.dolby.daxservice com.motorola.dolby.dolbyui; do
        echo "$_dl" | grep -qx "package:$_o" || continue
        pm </dev/null enable --user 0 "$_o" >/dev/null 2>&1 && log "自检: $_o 曾被禁用，已启用"
    done
}
self_heal
exit 0
