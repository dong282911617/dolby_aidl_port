#!/system/bin/sh
# ============================================================================
# uninstall.sh —— 模块卸载时的收尾（KernelSU / Magisk 会在卸载前执行）
# EN: uninstall.sh — cleanup when the module is uninstalled (KernelSU / Magisk runs it before removing the module)
#
# 核心职责（用户明确要求）：
# EN: Core duty (explicit user requirement):
#   **卸载本模块后，原来被屏蔽的内置 Dolby 必须能恢复使用。**
# EN:   **after uninstalling this module, the previously disabled built-in Dolby must work again.**
#   本模块用 pm disable-user 屏蔽其他 Dolby，这个状态不会随模块删除自动消失，
# EN:   This module disables other Dolby with pm disable-user; that state does not go away by itself when the module is deleted,
#   所以必须在这里显式 pm enable 回来。
# EN:   so it must be explicitly re-enabled with pm enable here.
#
# 顺序很重要：
# EN: The order matters:
#   ① 先恢复被屏蔽的 Dolby 包（必须在删除记录之前）
# EN:   ① first restore the disabled Dolby packages (must be before the record is deleted)
#   ② 再清理可能干扰原厂的残留（参数库、属性、挂载点）
# EN:   ② then clean up leftovers that could disturb the stock (param DB, properties, mount points)
#   ③ 最后清理本项目自己的临时文件
# EN:   ③ finally clean up this project's own temporary files
# ============================================================================
MODDIR=${0%/*}
[ -n "$MODDIR" ] || MODDIR=/data/adb/modules/dolby_aidl_port
LOG=$MODDIR/uninstall.log
log() { echo "$(date '+%m-%d %H:%M:%S') [uninstall] $*" >> "$LOG" 2>/dev/null; }
: > "$LOG" 2>/dev/null
log "===== 开始卸载 ====="

# ---------- ⓪ 防死锁（v3.8.1）----------
# EN: ---------- ⓪ deadlock guard (v3.8.1) ----------
# KernelSU 在 post-fs-data 阶段处理"待删除模块"时会同步执行本脚本；此时 zygote/system_server
# EN: KernelSU runs this script synchronously when handling a 'module pending removal' at the post-fs-data stage; at that time zygote/system_server
# 还没启动，pm 永远不可用，而 zygote 要等 post-fs-data 结束才启动 —— 在这里等 boot_completed
# EN: has not started yet, pm is never available, and zygote waits for post-fs-data to end before starting — waiting for boot_completed here
# 就是死锁（实测：卡 hello moto 开机画面，且与模块是否 disable 无关，只要有 remove 标记）。
# EN: would be a deadlock (measured: stuck at the hello moto boot screen, regardless of whether the module is disabled, as long as there is a remove marker).
# 所以：开机未完成时本脚本绝不等待，只把收尾工作转交给一个"开机完成后才执行"的一次性后台脚本，然后立刻 exit 0。
# EN: So: while the boot is not complete this script never waits; it hands the cleanup over to a one-shot background script that runs 'after boot completes', then exits 0 at once.
if [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ -z "$DOLBY_UNINSTALL_DEFERRED" ]; then
    P=/data/adb/dolby_uninstall_pending
    SD=/data/adb/service.d
    rm -rf "$P" 2>/dev/null; mkdir -p "$P" "$SD" 2>/dev/null
    for f in "$MODDIR"/*.sh "$MODDIR"/*.txt "$MODDIR"/*.list; do
        [ -f "$f" ] && cp -f "$f" "$P/" 2>/dev/null
    done
    cat > "$SD/zz_dolby_uninstall_finish.sh" <<'EOS'
#!/system/bin/sh
P=/data/adb/dolby_uninstall_pending
S=/data/adb/service.d/zz_dolby_uninstall_finish.sh
(
  i=0
  while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 150 ]; do sleep 2; i=$((i+1)); done
  sleep 5
  if [ -f "$P/uninstall.sh" ]; then
      DOLBY_UNINSTALL_DEFERRED=1 sh "$P/uninstall.sh"
      cp -f "$P/uninstall.log" /data/local/tmp/dolby_uninstall_deferred.log 2>/dev/null
  fi
  rm -rf "$P" "$S"
) >/dev/null 2>&1 &
exit 0
EOS
    chmod 755 "$SD/zz_dolby_uninstall_finish.sh" 2>/dev/null
    log "开机未完成：已转交给开机后一次性脚本，本次立即返回（不阻塞 post-fs-data）"
    exit 0
fi

# 卸载可能在开机早期执行（pm 还不可用）：先等 pm 就绪，最多 120 秒
# EN: uninstall may run early in boot (pm not available yet): first wait for pm to be ready, at most 120 seconds
if ! pm </dev/null path android >/dev/null 2>&1; then
    log "pm 暂不可用，等待 boot_completed（最多 120 秒）"
    i=0
    while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 60 ]; do sleep 2; i=$((i+1)); done
    sleep 2
    log "等待结束（i=$i），pm path android → $(pm path android 2>&1 | head -1)"
fi

# ---------- ① 恢复被本模块屏蔽的其他 Dolby ----------
# EN: ---------- ① restore other Dolby installs disabled by this module ----------
# 优先用 dolby_takeover.sh --restore（它读 takeover_state.txt 精确恢复）
# EN: prefer dolby_takeover.sh --restore (it reads takeover_state.txt and restores precisely)
if [ -x "$MODDIR/dolby_takeover.sh" ]; then
    log "调用 dolby_takeover.sh --restore"
    MODDIR="$MODDIR" sh "$MODDIR/dolby_takeover.sh" --restore >> "$LOG" 2>&1
else
    # 兜底：脚本被删了就按记录直接恢复
    # EN:   fallback: the script was deleted -> restore directly from the record
    if [ -f "$MODDIR/takeover_state.txt" ]; then
        log "回退：直接按 takeover_state.txt 恢复"
        while IFS=' ' read -r p pp; do
            [ -n "$p" ] || continue
            pm </dev/null enable --user 0 "$p" >/dev/null 2>&1 && log "  已恢复 $p"
        done < "$MODDIR/takeover_state.txt"
    fi
fi

# ---------- ①b 隔离模式：按记录还原系统自带杜比应用的原始 enabled 状态（记录在 /data/adb/gpro，随后才会被清）----------
# EN: ---------- ①b isolation mode: per the record, restore the original enabled state of the ROM's own Dolby app (recorded in /data/adb/gpro, which is cleaned afterwards) ----------
if [ -f "$MODDIR/iso_takeover.sh" ]; then
    log "调用 iso_takeover.sh --restore"
    ISO_WAIT=15 ISO_TRIES=6 MODDIR="$MODDIR" sh "$MODDIR/iso_takeover.sh" --restore >> "$LOG" 2>&1   # 卸载当场只试约 30 秒，不拖住后面的清理；长等待交给开机重试脚本
    # EN:   at uninstall time try only about 30 seconds so the following cleanup is not held up; the long wait is left to the boot retry script
fi
# v3.9.8 加固：还原失败时记录仍在 → 保留记录，并留一个"下次开机重试"的一次性脚本（最多 5 次开机）
# EN: v3.9.8 hardening: if the restore fails the record still exists -> keep the record and leave a one-shot 'retry next boot' script (at most 5 boots)
ISO_RETRY=0
if [ -s /data/adb/gpro/iso_state.tsv ]; then
    ISO_RETRY=1
    log "!! 隔离模式还原未成功：保留 /data/adb/gpro/iso_state.tsv，安排开机后重试（日志 /data/local/tmp/dolby_iso_restore.log）"
    R=/data/adb/gpro_retry; SD=/data/adb/service.d
    mkdir -p "$R" "$SD" 2>/dev/null
    cp -f "$MODDIR/iso_takeover.sh" "$MODDIR/iso_lib.sh" "$R/" 2>/dev/null
    cat > "$SD/zz_dolby_iso_retry.sh" <<'EOR'
#!/system/bin/sh
R=/data/adb/gpro_retry
S=/data/adb/service.d/zz_dolby_iso_retry.sh
# FINAL5 护栏：本模块仍装着时绝不还原（否则会把系统杜比重新启用）
if [ -d /data/adb/modules/dolby_aidl_port ] && [ ! -f /data/adb/modules/dolby_aidl_port/remove ]; then
  rm -rf "$R" "$S"; exit 0
fi
(
  n=$(cat "$R/count" 2>/dev/null); n=${n:-0}; n=$((n+1)); echo "$n" > "$R/count"
  i=0; while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 150 ]; do sleep 2; i=$((i+1)); done
  sleep 20
  ISO_WAIT=600 ISO_TRIES=480 MODDIR="$R" sh "$R/iso_takeover.sh" --restore   # 约 40 分钟（真机 pm 开机后可能 >5 分钟不可用）
  if [ ! -s /data/adb/gpro/iso_state.tsv ]; then
      rm -rf /data/adb/gpro "$R" "$S"
  elif [ "$n" -ge 5 ]; then
      rm -f "$S"
  fi
) >/dev/null 2>&1 &
exit 0
EOR
    chmod 755 "$SD/zz_dolby_iso_retry.sh" 2>/dev/null
fi

# ---------- ② 恢复内置 Dolby 的 DMS 服务 ----------
# EN: ---------- ② restore the DMS service of the built-in Dolby ----------
# post-fs-data.sh 里 stop 过的服务，卸载后让它按 ROM 默认状态起来。
# EN: services stopped in post-fs-data.sh; after uninstall let them start in the ROM default state.
# 不硬编码具体名字（各 ROM 不同），只在服务存在且已停时尝试 start。
# EN: do not hard-code specific names (they differ per ROM); only try to start when the service exists and is stopped.
for s in dms-hal-1-0 dms-hal-2-0 dms-hal vendor.dolby.hardware.dms; do
    st=$(getprop "init.svc.$s" 2>/dev/null)
    case "$st" in
        stopped)
            start "$s" >/dev/null 2>&1 && log "  重启内置 DMS 服务: $s"
            ;;
    esac
done

# ---------- ④ 恢复被本模块 disable 的其他模块（记录制，只恢复我们自己写的）----------
# EN: ---------- ④ restore other modules disabled by this module (record-based, only restore what we wrote) ----------
# v3.9.3（the reviewer 第 2 条）：改由 module_takeover.sh --restore 处理。
# EN: v3.9.3 (the reviewer item 2): handled by module_takeover.sh --restore instead.
#   权威记录在 /data/adb/dolby_mtakeover.tsv（模块目录之外，升级不丢），
# EN:   the authoritative record is in /data/adb/dolby_mtakeover.tsv (outside the module directory, survives upgrades),
#   只删「记录里标 ours」的 disable 文件；用户自己禁用的、别的模块禁用的，
# EN:   only 'ours'-marked disable files in the record are deleted; what the user disabled or other modules disabled
#   一律不碰（旧实现会整批按旧快照恢复，既可能漏也可能误伤）。
# EN:   is never touched (the old implementation restored the whole old snapshot, which could both miss and hit the wrong ones).
if [ -f "$MODDIR/module_takeover.sh" ]; then
    log "调用 module_takeover.sh --restore"
    MODDIR="$MODDIR" sh "$MODDIR/module_takeover.sh" --restore >> "$LOG" 2>&1
else
    # 兜底：脚本被删（或从旧版本升级上来）时，按旧快照恢复
    # EN:   fallback: the script was deleted (or upgraded from an old version) -> restore from the old snapshot
    LIST="$MODDIR/disabled_modules.txt"
    [ -f "$LIST" ] || LIST="$MODDIR/disabled_modules.list"
    if [ -f "$LIST" ]; then
        log "回退：按 disabled_modules 快照恢复（旧格式）"
        while IFS="$(printf '\t')" read -r mod st; do
            [ -n "$mod" ] || continue
            case "$st" in enabled|ours) : ;; *) continue ;; esac
            [ -d "/data/adb/modules/$mod" ] || continue
            rm -f "/data/adb/modules/$mod/disable" 2>/dev/null && log "  已恢复模块: $mod"
        done < "$LIST"
        rm -f "$LIST" 2>/dev/null
    fi
fi
if [ "$ISO_RETRY" = "1" ]; then
    # 还原没成功：只清理 gpro 里的其它文件，iso_state.tsv 必须留着给重试用
    # EN:   restore did not succeed: only clean the other files in gpro; iso_state.tsv must be kept for the retry
    for f in /data/adb/gpro/* /data/adb/gpro/.[!.]*; do
        [ -e "$f" ] || continue
        case "$f" in */iso_state.tsv) : ;; *) rm -rf "$f" 2>/dev/null ;; esac
    done
    log "  还原未成功：/data/adb/gpro 仅保留 iso_state.tsv"
else
    rm -rf /data/adb/gpro 2>/dev/null
    log "  已清理 /data/adb/gpro"
fi

# ---------- ③ 清理本模块可能干扰原厂的残留 ----------
# EN: ---------- ③ clean up leftovers that could disturb the stock ----------
# 参数库：删掉我们改动过的，让原厂 DMS 下次启动重新从 dax-default.xml 生成
# EN: param DB: delete the one we modified so the stock DMS regenerates it from dax-default.xml on next start
# （原厂 uninstall.sh 也这么做：rm -f /data/vendor/dolby/dax_sqlite3.db）
# EN: (the stock uninstall.sh does the same: rm -f /data/vendor/dolby/dax_sqlite3.db)
# ★ 不再直接删除：实测删掉后原厂 DMS 不会自行重建（只会生成 0 字节库 → 参数全废、无增益）
# EN: ★ no longer deleted outright: measured that after deletion the stock DMS does not rebuild it (only creates a 0-byte DB -> all params void, no effect)
#   改为改名保留，重装时由 post-fs-data.sh 还原
# EN:   instead it is renamed and kept; post-fs-data.sh restores it on reinstall
mv -f /data/vendor/dolby/dax_sqlite3.db /data/vendor/dolby/dax_sqlite3.db.uninst 2>/dev/null && log "  参数库已改名为 .uninst 保留（重装不会自动还原，重装后设置回默认；确认不需要可手动删除）"

# 属性：恢复原厂默认（这些是我们为让 Dolby 生效而设的）
# EN: properties: restore the stock defaults (these were set by us to make Dolby work)
resetprop -p --delete ro.dolby.mod_uuid 2>/dev/null
resetprop -p --delete ro.dolby.music_stream 2>/dev/null
resetprop -p --delete ro.vendor.dolby.dax.version 2>/dev/null
resetprop -p --delete persist.vendor.audio_fx.current 2>/dev/null
resetprop -p --delete vendor.audio.dolby.ds2.enabled 2>/dev/null
resetprop -p --delete vendor.audio.dolby.ds2.hardbypass 2>/dev/null
resetprop -p --delete ro.audio.ignore_effects 2>/dev/null
resetprop -p --delete ro.product.brand 2>/dev/null
log "  已清理属性"

# ===== 恢复被本模块动过的系统包 =====
# EN: ===== restore system packages touched by this module =====
# 两类：
# EN: Two kinds:
#   ① restore_system_pkgs.txt —— service.sh 在"同名签名冲突"时 pm uninstall --user 0
# EN:   ① restore_system_pkgs.txt — system packages whose user record service.sh removed with 'pm uninstall --user 0' on a 'same name, signature conflict'.
#      掉过用户记录的系统包。这类**必须 pm install-existing 才能回来**，
# EN:      these **only come back with pm install-existing**, because the APK file is still in /system but the user record was deleted.
#      因为 APK 文件还在 /system，但用户记录被删了。
# EN:   ② packages this module installed in /data/app — just remove the user record; the system re-lists the one in /system.
#   ② 本模块装在 /data/app 的包 —— 卸载用户记录即可，系统会重新解析 /system 里那个。
RESTORE_LIST="$MODDIR/restore_system_pkgs.txt"
if [ -f "$RESTORE_LIST" ]; then
    log "恢复被移除记录的系统包（pm install-existing）"
    while IFS= read -r pkg; do
        [ -n "$pkg" ] || continue
        if pm </dev/null install-existing --user 0 "$pkg" >/dev/null 2>&1; then
            log "  已恢复系统包: $pkg"
        else
            log "  恢复失败（可能本机无此包）: $pkg"
        fi
    done < "$RESTORE_LIST"
    rm -f "$RESTORE_LIST"
fi

# 本模块自己装到 /data/app 的两个包：移除更新，让系统回到内置的那个
# EN: the two packages this module installed into /data/app: remove the update so the system falls back to the built-in one
# （注意：com.dolby.daxservice.dolbyprovider 是 provider 的 authority，不是包名，不要放进来）
# EN: (note: com.dolby.daxservice.dolbyprovider is the provider's authority, not a package name — do not put it here)
for pkg in com.motorola.dolby.dolbyui com.dolby.daxservice; do
    pp=$(pm </dev/null path "$pkg" 2>/dev/null | head -1 | sed 's/^package://')
    case "$pp" in
        /data/app/*)
            # 先用不带 --user 的卸载（12-10 演练里验证过：更新包被移除、versionCode 回到系统副本）；失败再退回 --user 0
            # EN:   first uninstall without --user (verified in the 12-10 drill: the update package is removed, versionCode falls back to the system copy); on failure fall back to --user 0
            if pm </dev/null uninstall "$pkg" >/dev/null 2>&1 || pm </dev/null uninstall --user 0 "$pkg" >/dev/null 2>&1; then
                log "  已移除本模块安装的 $pkg"
            fi
            # 若是同名覆盖，移除后把系统那个再拉起来
            # EN:   if it was a same-name override, bring the system one up again after removal
            pm </dev/null install-existing --user 0 "$pkg" >/dev/null 2>&1 && \
                log "  已尝试恢复系统自带的 $pkg"
            ;;
    esac
done

# 控制目录：**不整目录删除**（B8：rm -rf /data/vendor/dolby 会连带删掉前面保留的
# EN: control directory: **do not delete the whole directory** (B8: rm -rf /data/vendor/dolby would also delete the dax_sqlite3.db.uninst
# dax_sqlite3.db.uninst，反而让原厂 DMS 无参数可读）。只删本模块自己写的小旗标。
# EN: kept earlier — the stock DMS would then have no params to read). Only delete the small flags this module wrote itself.
for f in dap_on.txt ds_profile.txt dap_mode.txt dmhook_enable.txt; do
    rm -f "/data/vendor/dolby/$f" 2>/dev/null
done
log "  已清理本模块旗标（保留 dax_sqlite3.db.uninst 与目录本体）"

log "===== 卸载收尾完成 ====="
exit 0
