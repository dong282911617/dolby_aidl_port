#!/system/bin/sh
# customize.sh —— KSU/Magisk 刷入时执行（甲-1：安装期裁剪）
# EN: customize.sh — run by KSU/Magisk at flash time (A-1: install-time trimming)
#
# 规则：
# EN: Rules:
#   1) hal_gate.sh 判 SKIP → rm -rf $MODPATH/system，不 disable 其他模块、不装 APK、不启 dolbyd，
# EN:   1) hal_gate.sh says SKIP -> rm -rf $MODPATH/system, do not disable other modules, do not install APKs, do not start dolbyd,
#      只写 SKIPPED_REASON + ui_print；如果是升级（旧版本已落过地）先做等价还原。
# EN:      only write SKIPPED_REASON + ui_print; on upgrade (an old version was already landed) do an equivalent restore first.
#   2) 判 APPLY → disable 其他 Dolby 模块 → 包级 takeover → 按需补库 → 合并 audio_effects.xml
# EN:   2) says APPLY -> disable other Dolby modules -> package-level takeover -> provision libraries as needed -> merge audio_effects.xml
#      → 装 provider / DolbyUI（pm 不可用时写 pending_apk 交给 service.sh）
# EN:      -> install provider / DolbyUI (when pm is unavailable write pending_apk and hand over to service.sh)
#   3) 绝不出现 install.sh / metainstall.sh（hybrid_mount 会当成自己的钩子提前调起）
# EN:   3) never ship install.sh / metainstall.sh (hybrid_mount would treat them as its own hook and run them early)
#
# 环境：MODPATH 由管理器提供（/data/adb/modules_update/<id>）；
# EN: Environment: MODPATH is provided by the manager (/data/adb/modules_update/<id>);
#       CUSTOMIZE_DRY=1 只打印不落地；GATE_SDK_OVERRIDE=38 可强制走 SKIP（测试矩阵第 3 项）
# EN:       CUSTOMIZE_DRY=1 prints only, does not land; GATE_SDK_OVERRIDE=38 forces SKIP (test matrix item 3)
set -u
TAG="[customize]"
ui_print() { echo "$TAG $*"; }
DRY=${CUSTOMIZE_DRY:-0}
[ -n "${MODPATH:-}" ] || { echo "$TAG MODPATH 未设置，退出"; exit 1; }
MODDIR="$MODPATH"
export MODPATH   # v3.9.5：子脚本（hal_gate 等）靠它定位 variants；卸载后重装/全新安装时默认目录不存在
# EN: export MODPATH   # v3.9.5: sub-scripts (hal_gate etc.) use it to locate variants; the default directory does not exist on fresh install
SELF_ID=$(sed -n 's/^id=//p' "$MODPATH/module.prop" 2>/dev/null | head -1)
[ -n "$SELF_ID" ] || SELF_ID=dolby_aidl_port
OLD=/data/adb/modules/$SELF_ID

# ---------- 0) 预检：关键件是否齐 ----------
# EN: ---------- 0) precheck: are key pieces present ----------
miss=0
for f in system/vendor/lib64/soundfx/libdlbdap_aidl.so \
         system/vendor/lib64/soundfx/libswdap.so \
         hal_gate.sh aef_merge.sh; do
    [ -f "$MODPATH/$f" ] || { ui_print "缺少关键件: $f"; miss=$((miss+1)); }
done
[ $miss -gt 0 ] && { ui_print "预检失败（$miss 项），中止"; exit 1; }

# ---------- 1) 门禁 ----------
# EN: ---------- 1) gate ----------
# 门禁三态：GATE=APPLY / GATE=SKIP / 无输出=UNKNOWN（脚本没跑起来）
# EN: gate has three states: GATE=APPLY / GATE=SKIP / no output = UNKNOWN (script did not run)
GATE_OUT=$(MODPATH="$MODPATH" sh "$MODPATH/hal_gate.sh" 2>/dev/null); GATE_RC=$?
DEC=$(echo "$GATE_OUT" | sed -n 's/^GATE=//p' | head -1)
REASON=$(echo "$GATE_OUT" | sed -n '2p')
case "${DEC:-}" in
    APPLY|SKIP) : ;;
    *)
        # UNKNOWN：脚本没跑起来。绝不执行破坏性动作。
        # EN:          # UNKNOWN: the script did not run. Never perform destructive actions.
        if [ -f "$OLD/takeover_state.txt" ] || [ -d "$OLD/system" ]; then
            ui_print "!! 门禁无结论（rc=$GATE_RC）：升级场景 → 保持旧状态，按 APPLY 继续"
            DEC=APPLY; REASON="gate-unknown(升级，保持旧状态)"
        else
            ui_print "!! 门禁无结论（rc=$GATE_RC）：首次安装 → 零改动"
            [ "$DRY" = "0" ] && rm -rf "$MODPATH/system"
            echo "gate-unknown" > "$MODPATH/SKIPPED_REASON" 2>/dev/null
            : > "$MODPATH/disable" 2>/dev/null
            exit 0
        fi
        ;;
esac
ui_print "hal_gate → $DEC ($REASON)"

[ "$DEC" = "APPLY" ] && [ "$DRY" = "0" ] && rm -f "$MODPATH/disable" 2>/dev/null

# ---------- 1b) 应用 variant（hal_gate 按 /vendor 的 effect 版本选出）----------
# EN: ---------- 1b) apply the variant (hal_gate picked it from the /vendor effect version) ----------
VARIANT=$(echo "$GATE_OUT" | sed -n 's/^VARIANT=//p' | head -1)
if [ -n "${VARIANT:-}" ]; then
    VSRC=$(ls "$MODPATH/variants/$VARIANT"/libdlbdap_aidl*.so 2>/dev/null | head -1)
    VDST="$MODPATH/system/vendor/lib64/soundfx/libdlbdap_aidl.so"
    if [ -f "$VSRC" ]; then
        if [ "$DRY" = "0" ]; then
            mkdir -p "$(dirname "$VDST")"
            cp -f "$VSRC" "$VDST"
            chmod 0644 "$VDST"
        fi
        ui_print "已应用 variant: $VARIANT"
    else
        ui_print "!! variant 缺失: $VARIANT → 按 SKIP 处理"
        [ "$DRY" = "0" ] && rm -rf "$MODPATH/system"
        echo "no_aidl_variant" > "$MODPATH/SKIPPED_REASON" 2>/dev/null
        [ "$DRY" = "0" ] && : > "$MODPATH/disable"
        exit 0
    fi
else
    ui_print "!! hal_gate 未给出 VARIANT → 沿用包内默认库"
fi
# ★ v2.9（the reviewer A15-A18 第1条）：包里不能带会覆盖系统真库的 hidl stub。
# EN: ★ v2.9 (the reviewer A15-A18 item 1): the package must not ship a hidl stub that would override the system's real library.
#   先删，让 lib_provision 只在判定 MISS/FIX 时再从 system_support/ 拷回。
# EN:    Delete it first, so lib_provision copies it back from system_support/ only when it decides MISS/FIX.
[ "$DRY" = "0" ] && rm -f "$MODPATH/system/lib64/libhwbinder.so" "$MODPATH/system/lib64/libhidltransport.so" 2>/dev/null

if [ "$DEC" != "APPLY" ]; then
    # 升级场景：旧版本已经落过地，SKIP 时必须做等价还原
    # EN:    upgrade case: an old version was already landed; on SKIP an equivalent restore is required
    if [ -f "$OLD/takeover_state.txt" ] || [ -d "$OLD/system" ]; then
        ui_print "检测到旧版本已落地 → 执行等价还原"
        if [ "$DRY" = "0" ] && [ -f "$OLD/dolby_takeover.sh" ]; then
            MODDIR="$OLD" sh "$OLD/dolby_takeover.sh" --restore >/dev/null 2>&1
        fi
        if [ "$DRY" = "0" ]; then
            pm </dev/null uninstall com.dolby.daxservice.dolbyprovider >/dev/null 2>&1
        fi
        ui_print "还原完成（重启后生效）"
    fi
    [ "$DRY" = "0" ] && rm -rf "$MODPATH/system"
    echo "$REASON" > "$MODPATH/SKIPPED_REASON" 2>/dev/null
    : > "$MODPATH/disable" 2>/dev/null
    # --- B6 不变量自检（SKIP 路径）---
    # EN:    --- B6 invariant self-check (SKIP path) ---
    if [ -d "$MODPATH/system" ] && [ -n "$(ls -A "$MODPATH/system" 2>/dev/null)" ]; then
        ui_print "!! B6: SKIP 路径残留 system/（应已删除）"
    fi
    if [ "$DRY" = "0" ]; then
        : > "$MODPATH/skip_mount" 2>/dev/null   # 明确告诉管理器不要挂载
        # EN: tell the manager explicitly not to mount
    fi
    ui_print "已跳过：不改动系统、不安装 APK、不启用 dolbyd"
    exit 0
fi

# ---------- 1c) 隔离模式（v3.9.8）----------
# EN: ---------- 1c) isolation mode (v3.9.8) ----------
# ROM 自带原生杜比栈（如 PixelOS+Lunaris）时：库改私有名字、数据目录改 /data/vendor/gprod，
# EN: When the ROM ships its own native Dolby stack (e.g. PixelOS+Lunaris): libraries get private names, data lives in /data/vendor/gprod,
# 不覆盖 ROM 杜比的任何文件。判据只看「本模块从不安装」的文件名（见 iso_lib.sh）。
# EN: no file of the ROM Dolby is overridden. The rule only looks at file names 'this module never installs' (see iso_lib.sh).
ISO=0
if [ -f "$MODPATH/iso_lib.sh" ]; then
    . "$MODPATH/iso_lib.sh"
    if iso_wanted; then
        ISO=1
        ui_print "检测到 ROM 自带原生杜比栈 → 隔离模式（不覆盖 ROM 杜比文件；数据目录 /data/vendor/gprod）"
        if [ "$DRY" = "0" ]; then
            _r=$(sh "$MODPATH/iso_prepare.sh" "$MODPATH" "${VARIANT:-}" 2>&1 | tail -1)
            case "$_r" in
                ISO_OK*) ui_print "隔离载荷就绪：$_r" ;;
                *) ui_print "!! 隔离载荷失败（$_r）→ 按 SKIP 处理（零改动）"
                   rm -rf "${MODPATH:?}/system"
                   echo "iso_prepare_failed" > "$MODPATH/SKIPPED_REASON" 2>/dev/null
                   : > "$MODPATH/disable" 2>/dev/null
                   : > "$MODPATH/skip_mount" 2>/dev/null
                   exit 0 ;;
            esac
        else
            ui_print "[dry] 会执行 iso_prepare.sh"
        fi
    fi
fi

# ---------- 2) 其他 Dolby 模块：模块级接管（记录制，见 module_takeover.sh）----------
# EN: ---------- 2) other Dolby modules: module-level takeover (record-based, see module_takeover.sh) ----------
# v3.9.3（the reviewer 第 2 条）：不再在安装脚本里内联写 disable。
# EN: v3.9.3 (the reviewer item 2): no longer writing disable inline in the install script.
#   理由：记录原先落在 $MODPATH/disabled_modules.txt（模块目录内），升级时
# EN:   reason: the record used to live in $MODPATH/disabled_modules.txt (inside the module directory); on upgrade
#   $MODPATH 是全新目录、旧记录带不过来，而「已有 disable 就跳过」的写法
# EN:   $MODPATH is a brand-new directory, the old record does not come along, and 'skip if already disabled' never
#   又不会重写记录 → 上一版禁用的模块卸载后永久回不来（真 bug）。
# EN:   rewrites the record -> a module disabled by the previous version never comes back after uninstall (a real bug).
#   现在交给 module_takeover.sh：权威记录在 /data/adb/dolby_mtakeover.tsv（模块外），
# EN:   Now handed to module_takeover.sh: the authoritative record is in /data/adb/dolby_mtakeover.tsv (outside the module),
#   逐条区分 ours / 非 ours，卸载只删我们自己写的那些。
# EN:   each entry is ours / not ours, and uninstall only deletes the ones we wrote ourselves.
if [ -f "$MODPATH/module_takeover.sh" ]; then
    if [ "$DRY" = "0" ]; then
        MODDIR="$MODPATH" SELF_ID="$SELF_ID" sh "$MODPATH/module_takeover.sh" --apply
        ui_print "模块级接管 rc=$?（记录：/data/adb/dolby_mtakeover.tsv）"
    else
        ui_print "[dry] 会执行 module_takeover.sh --apply"
    fi
else
    ui_print "!! 缺 module_takeover.sh → 跳过模块级接管（不写任何 disable）"
fi

# ---------- 3) 包级 takeover（沿用现有脚本）----------
# EN: ---------- 3) package-level takeover (reuses the existing script) ----------
if [ -f "$MODPATH/dolby_takeover.sh" ]; then
    if [ "$DRY" = "0" ]; then
        MODDIR="$MODPATH" sh "$MODPATH/dolby_takeover.sh" --apply >/dev/null 2>&1
        ui_print "包级 takeover rc=$?"
    else
        ui_print "[dry] 会执行 dolby_takeover.sh --apply"
    fi
fi

# ---------- 3a) v3.9.8 FINAL5：清掉上次卸载遗留的"开机重试还原"脚本（否则它会在本模块装着时把系统杜比重新启用）----------
# EN: ---------- 3a) v3.9.8 FINAL5: delete a 'retry restore at boot' script left over from the last uninstall (otherwise it would re-enable the system Dolby while this module is installed) ----------
if [ "$DRY" = "0" ]; then
    rm -f /data/adb/service.d/zz_dolby_iso_retry.sh 2>/dev/null
    rm -rf /data/adb/gpro_retry 2>/dev/null
fi
# ---------- 3b) 隔离模式：屏蔽系统自带杜比应用（记录原始 enabled 值，卸载时精确还原）----------
# EN: ---------- 3b) isolation mode: disable the ROM's own Dolby app (record the original enabled value, restore precisely at uninstall) ----------
if [ "$ISO" = "1" ] && [ -f "$MODPATH/iso_takeover.sh" ]; then
    if [ "$DRY" = "0" ]; then
        MODDIR="$MODPATH" sh "$MODPATH/iso_takeover.sh" --apply
        ui_print "系统杜比应用屏蔽 rc=$?（记录：/data/adb/gpro/iso_state.tsv）"
    else
        ui_print "[dry] 会执行 iso_takeover.sh --apply"
    fi
fi

# ---------- 4) 按需补库 ----------
# EN: ---------- 4) provision libraries as needed ----------
if [ -f "$MODPATH/lib_provision.sh" ]; then
    if [ "$DRY" = "0" ]; then
        MODDIR="$MODPATH" sh "$MODPATH/lib_provision.sh" --apply >/dev/null 2>&1
        ui_print "lib_provision rc=$?"
    else
        ui_print "[dry] 会执行 lib_provision.sh --apply"
    fi
fi

# ---------- 5) audio_effects.xml 合并（输出到 MODPATH，不动原厂文件）----------
# EN: ---------- 5) audio_effects.xml merge (output to MODPATH, the stock file untouched) ----------
merge_one() {
    src="$1"; rel="$2"      # rel 例：vendor/etc/audio_effects.xml
    # EN: rel example: vendor/etc/audio_effects.xml
    dst="$MODPATH/system/$rel"
    tmp="$MODPATH/.aef.tmp"
    mkdir -p "$(dirname "$dst")"
    cat "$src" > "$tmp" 2>/dev/null || return 1
    # 记录「剥离我们标记块之后」的源哈希（升级后比对用）
    # EN:     # record the source hash 'after stripping our marker block' (used for comparison after upgrade)
    awk -v b='<!-- eta-dolby-begin -->' -v e='<!-- eta-dolby-end -->' '
        index($0,b){skip=1} !skip{print} index($0,e){skip=0}' "$tmp" > "$tmp.base" 2>/dev/null
    h=$(echo "$rel" | tr '/' '_')
    sha256sum "$tmp.base" 2>/dev/null | awk '{print $1}' > "$MODPATH/aef_src.$h.sha"
    # v3.9.8：合并输出写进模块目录日志（以前丢给 /dev/null，隔离模式的诊断行在真机上永远看不到）；隔离模式显式传 AEF_ISO，不只靠 ${0%/*}/iso_mode 推断
    # EN:     # v3.9.8: merge output is written to the module directory log (previously discarded to /dev/null, so isolation-mode diag lines were never visible on device); isolation mode passes AEF_ISO explicitly instead of relying only on ${0%/*}/iso_mode
    if [ "${ISO:-0}" = "1" ]; then AEF_ISO=1; else AEF_ISO=; fi; export AEF_ISO
    sh "$MODPATH/aef_merge.sh" --apply "$tmp" >> "$MODPATH/aef_merge.log" 2>&1 || { rm -f "$tmp" "$tmp.base"; return 1; }
    cat "$tmp" > "$dst"
    rm -f "$tmp" "$tmp.base"
    ui_print "已合并 $rel"
    return 0
}
merged=0
# AEF_ROOT：仅用于测试（矩阵 6）——指向一个不含 audio_effects 的假根，验证 merged=0 会走 SKIP
# EN: # AEF_ROOT: test only (matrix 6) — points at a fake root without audio_effects, to verify merged=0 leads to SKIP
AEF_ROOT=${AEF_ROOT:-}
# ★ 源修正：升级安装时 /vendor 已被 KSU tmpfs 覆盖成「上一版我们自己写的文件」，
# EN: ★ source fix: on an upgrade install /vendor is already overlaid by KSU tmpfs with 'the files we wrote last version',
#   直接以 /vendor 为源等于自我合并 —— aef_src.*.sha 的基准会被污染（实测原厂
# EN:   so using /vendor as the source is merging with ourselves — the aef_src.*.sha baseline gets polluted (measured: stock
#   audio_effects.xml = 91d0382c…，污染后记成 c3c9a3ce…）。优先用包内原厂快照。
# EN:   audio_effects.xml = 91d0382c..., after pollution recorded as c3c9a3ce...). Prefer the in-package stock snapshot.
# ★ v2.8（the reviewer A1）：不再用包里 Moto 机型的快照当合并源（会把别的机型覆盖成 Moto 配置）。
# EN: ★ v2.8 (the reviewer A1): no longer use the in-package Moto model snapshot as the merge source (it would overwrite other models with Moto config).
#   合并源永远是"本机自己的文件"：先 --strip 把历史上我们自己写进去的条目剥掉，
# EN:   The merge source is always 'this device's own file': first --strip the entries we wrote in history,
#   得到还原后的原厂内容；按 ro.build.fingerprint 缓存到模块目录，指纹不一致就重建。
# EN:   giving back the restored stock content; cached in the module directory by ro.build.fingerprint, rebuilt when the fingerprint differs.
if [ -z "$AEF_ROOT" ]; then
    _fp=$(getprop ro.build.fingerprint 2>/dev/null)
        # ★ v2.9（the reviewer 第2条）：清掉随包带来的本机配置快照，合并完全从目标机现场生成
        # EN:         # ★ v2.9 (the reviewer item 2): drop the in-package snapshot of this device's config; the merge is generated entirely from the target device on the spot
        rm -rf "$MODPATH/aef_pristine" "$MODPATH"/aef_src.*.sha 2>/dev/null
        rm -f "$MODPATH/system/vendor/etc/audio_effects.xml" 2>/dev/null
        rm -rf "$MODPATH"/system/vendor/etc/audio/sku_* 2>/dev/null
    _P="$MODPATH/aef_pristine"
    if [ -f "$_P/fingerprint" ] && [ "$(cat "$_P/fingerprint" 2>/dev/null)" = "$_fp" ] \
       && [ -f "$_P/vendor/etc/audio_effects.xml" ]; then
        AEF_ROOT="$_P"
        ui_print "aef 源 = 本机缓存快照（指纹一致：$_fp）"
    else
        rm -rf "$_P"
        _n=0
        for _rel in vendor/etc/audio_effects.xml vendor/etc/audio/audio_effects.xml; do
            [ -f "/$_rel" ] || continue
            mkdir -p "$_P/$(dirname "$_rel")"
            cp -f "/$_rel" "$_P/$_rel" 2>/dev/null || continue
            sh "$MODPATH/aef_merge.sh" --strip "$_P/$_rel" >/dev/null 2>&1
            _n=$((_n+1))
        done
        for _d in /vendor/etc/audio/sku_*; do
            [ -d "$_d" ] || continue
            _f="$_d/audio_effects_config.xml"; [ -f "$_f" ] || _f="$_d/audio_effects.xml"
            [ -f "$_f" ] || continue
            _rel="${_f#/}"
            mkdir -p "$_P/$(dirname "$_rel")"
            cp -f "$_f" "$_P/$_rel" 2>/dev/null || continue
            sh "$MODPATH/aef_merge.sh" --strip "$_P/$_rel" >/dev/null 2>&1
            _n=$((_n+1))
        done
        echo "$_fp" > "$_P/fingerprint" 2>/dev/null
        if [ "$_n" -gt 0 ]; then
            AEF_ROOT="$_P"
            ui_print "aef 源 = 本机文件（已 strip 还原，$_n 个；指纹 $_fp）"
        else
            AEF_ROOT=""
            ui_print "!! 本机没有可用的 audio_effects 源，合并将按 SKIP 处理"
        fi
    fi
fi
for rel in vendor/etc/audio_effects.xml vendor/etc/audio/audio_effects.xml; do
    [ -f "$AEF_ROOT/$rel" ] && { [ "$DRY" = "0" ] && merge_one "$AEF_ROOT/$rel" "$rel" && merged=$((merged+1)); }
done
for d in $AEF_ROOT/vendor/etc/audio/sku_*; do
    [ -d "$d" ] || continue
    [ -f "$d/audio_effects_config.xml" ] || [ -f "$d/audio_effects.xml" ] || continue
    f="$d/audio_effects_config.xml"; [ -f "$f" ] || f="$d/audio_effects.xml"
    rel="${f#$AEF_ROOT/}"
    [ "$DRY" = "0" ] && { mkdir -p "$MODPATH/system/$(dirname "$rel")"; cp -f "$f" "$MODPATH/system/$rel"; merge_one "$MODPATH/system/$rel" "$rel" && merged=$((merged+1)); }
done
ui_print "audio_effects 合并完成：$merged 个文件"

# 一个都没合并成功 → 等于 effect 没注册，装库、启 dolbyd 都没有意义
# EN: nothing merged successfully -> the effect is not registered, installing libs and starting dolbyd would be pointless
# 按 SKIP 处理（零改动），符合「宽进」原则
# EN: treat as SKIP (zero changes), in line with the 'lenient entry' principle
if [ "$DRY" = "0" ] && [ "$merged" = "0" ]; then
    ui_print "!! 没有任何 audio_effects 合并成功 → 按 SKIP 处理（不注册 effect 就没有意义）"
    rm -rf "$MODPATH/system"
    echo "aef-merge-failed" > "$MODPATH/SKIPPED_REASON" 2>/dev/null
    : > "$MODPATH/disable" 2>/dev/null
    exit 0
fi

# ---------- 6) APK 安装 ----------
# EN: ---------- 6) APK install ----------
# v3.8.1：APK（stub 系统副本 + 更新包）一律由开机后的 dolby_install.sh 幂等安装
# EN: v3.8.1: APKs (stub system copies + update packages) are always installed idempotently after boot by dolby_install.sh
#（版本比对 / SELinux 标签 / 不 disable）。安装期不再 pm install，避免重复安装、权限被拒、重启持久进程。
# EN: (version compare / SELinux label / no disable). No pm install at install time, avoiding double installs, permission denials, restarted persistent processes.
ui_print "APK：开机后由 dolby_install.sh 安装/校验（安装期不动）"

# ★ v2.9（the reviewer#4）：KSU 安装器会把文件权限统一降成 644，导致 dbset/dappeak/*.sh 掉可执行位
# EN: ★ v2.9 (the reviewer #4): the KSU installer sets all file permissions to 644, so dbset/dappeak/*.sh lose the executable bit
#   （实测 vmb.sh 报 "dbset: Permission denied"）。安装期就统一设置，不依赖开机重申。
# EN:    (measured: vmb.sh reports "dbset: Permission denied"). Set uniformly at install time, not relying on re-assertion at boot.
if [ "$DRY" = "0" ]; then
    find "$MODPATH" -type d -exec chmod 0755 {} + 2>/dev/null
    find "$MODPATH" -type f \( -name "*.sh" -o -name "dbset" -o -name "dappeak" \) -exec chmod 0755 {} + 2>/dev/null
    find "$MODPATH" -type f ! -name "*.sh" ! -name "dbset" ! -name "dappeak" -exec chmod 0644 {} + 2>/dev/null
    ui_print "权限已统一：目录 755 / 脚本与二进制 755 / 其它 644"
fi

# --- B6 不变量自检（APPLY 路径）---
# EN: --- B6 invariant self-check (APPLY path) ---
if [ "$DRY" = "0" ]; then
    B6BAD=0
    [ -f "$MODPATH/system/vendor/lib64/soundfx/libdlbdap_aidl.so" ] || { ui_print "!! B6: 缺 libdlbdap_aidl.so"; B6BAD=1; }
    [ -f "$MODPATH/SKIPPED_REASON" ] && { ui_print "!! B6: APPLY 残留 SKIPPED_REASON"; B6BAD=1; }
    [ -f "$MODPATH/disable" ] && { ui_print "!! B6: APPLY 残留 disable"; B6BAD=1; }
    [ -f "$MODPATH/skip_mount" ] && { rm -f "$MODPATH/skip_mount"; }
    [ "$B6BAD" = "0" ] && ui_print "B6 自检通过" || ui_print "!! B6 自检未通过（见上）"
fi

ui_print "完成：APPLY 路径走完"
exit 0
