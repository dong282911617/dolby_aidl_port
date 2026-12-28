#!/system/bin/sh
# Dolby DAP —— 早期修复数据库权限/SELinux 上下文
# EN: Dolby DAP — early fix for database permissions / SELinux context
# 必须做：DMS 要读 /data/vendor/dolby/dax_sqlite3.db，而 audio HAL(uid=audio) 默认读不到
# EN: Must do: DMS needs to read /data/vendor/dolby/dax_sqlite3.db, but the audio HAL (uid=audio) cannot read it by default
#  - 目录属主是 media:media 770
# EN:   - directory owner is media:media 770
#  - SELinux 类型是 vendor_data_file，audio 域只能访问 vendor_audio_data_file
# EN:   - SELinux type is vendor_data_file, the audio domain may only access vendor_audio_data_file
# 不修 → DMS init 失败 → DsContext 建不起来 → 模式参数全废（曾导致整机静音）
# EN: If not fixed -> DMS init fails -> DsContext cannot be created -> all mode parameters are dead (once caused total silence on the device)
MODDIR=${0%/*}
LOG=$MODDIR/post-fs-data.log
log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null; }
: > "$LOG"

# ★ SKIP 态守卫：门禁判 SKIP（或本机不适用）时模块目录仍在，但绝不能再补库/重建配置/起服务
# EN: * SKIP-state guard: when the gate says SKIP (or this device is not applicable) the module directory still exists, but libraries must never be re-provisioned / config rebuilt / services started
[ -f "$MODDIR/SKIPPED_REASON" ] && { log "  [SKIP] 存在 SKIPPED_REASON → 本次不生效，直接退出"; exit 0; }

# ===== 启动保护（the reviewer F）：连续两次启动没写 boot_ok → 自动 disable =====
# EN: ===== Boot protection (the reviewer F): two consecutive boots without writing boot_ok -> auto disable =====
GPRO=/data/adb/gpro/state
mkdir -p "$GPRO" 2>/dev/null
BT=$(cat "$GPRO/boot_try" 2>/dev/null); case "$BT" in ''|*[!0-9]*) BT=0 ;; esac
if [ "$BT" -ge 3 ] && [ ! -f "$GPRO/boot_ok" ]; then
    log "  !! 连续 $BT 次启动未写 boot_ok → touch disable，本次不挂载"
    : > "$MODDIR/disable" 2>/dev/null
    echo "runtime_unhealthy" > "$MODDIR/SKIPPED_REASON" 2>/dev/null
    echo 0 > "$GPRO/boot_try" 2>/dev/null
    exit 0
fi
echo $((BT+1)) > "$GPRO/boot_try" 2>/dev/null
log "  启动计数 boot_try=$((BT+1))（boot_ok 存在=$( [ -f "$GPRO/boot_ok" ] && echo 是 || echo 否)）"

# ===== v3.9.8 隔离模式：数据目录与 ROM 杜比服务让位 =====
# EN: ===== v3.9.8 isolation mode: data directory and ROM Dolby service stand aside =====
if [ -f "$MODDIR/iso_mode" ]; then
  GD=/data/vendor/gprod
  mkdir -p "$GD" 2>/dev/null
  # 库不存在时用 dbseed.sh 建空表；调音数据由原厂库启动时按本机 dax-default.xml 自行灌入
  # EN: when the DB is absent, dbseed.sh creates the empty tables; the stock lib fills them from this device's dax-default.xml at start
  [ -s "$GD/dax_sqlite3.db" ] || MODDIR="$MODDIR" sh "$MODDIR/dbseed.sh" "$GD/dax_sqlite3.db" >> "$LOG" 2>&1
  chown -R media:audio "$GD" 2>/dev/null
  chmod 775 "$GD" 2>/dev/null
  chmod 664 "$GD"/* 2>/dev/null
  chcon -R u:object_r:vendor_audio_data_file:s0 "$GD" 2>/dev/null
  log "  [iso] 隔离模式：$GD 就绪（不碰 ROM 的 /data/vendor/dolby）: $(ls -ldZ "$GD" 2>/dev/null)"
  [ -f "$MODDIR/iso_dms.sh" ] && MODDIR="$MODDIR" sh "$MODDIR/iso_dms.sh" --stop >> "$LOG" 2>&1
fi

# ===== 依赖库按需补齐（H3「自带库」方案）=====
# EN: ===== On-demand library provisioning (H3 "bundled libs" scheme) =====
# 逻辑照原厂 customize.sh 的 check_function / find_file：
# EN: Logic follows the stock customize.sh check_function / find_file:
#   系统有且符号齐全 → 完全不动；缺库或缺符号 → 用模块自带版补进去。
# EN:   system has it and all symbols are present -> touch nothing; library or symbol missing -> fill in the module's own copy.
# 说明：历史遗留逻辑。本模块自己的库不依赖 libhidlbase / libhwbinder / libhidltransport（见 docs/TECHNICAL.md §6），libutils 那条仍然需要。
# EN: Note: legacy logic. The module's own libraries do not depend on libhidlbase / libhwbinder / libhidltransport (see docs/TECHNICAL.md §6); the libutils entry is still needed.
if [ -f "$MODDIR/lib_provision.sh" ]; then
  sh "$MODDIR/lib_provision.sh" --apply >> "$LOG" 2>&1
  log "lib_provision 完成（详见上段）"
else
  log "!! lib_provision.sh 缺失，跳过补库"
fi

# ===== E5：audio_effects 合并结果启动期重建（快照 → 合并，避免安装期被污染）=====
# EN: ===== E5: rebuild the audio_effects merge result at boot (snapshot -> merge, to avoid install-time pollution) =====
AEF_SNAP_DIR="$MODDIR/.aef_orig"
mkdir -p "$AEF_SNAP_DIR" 2>/dev/null
regen_aef() {
    rel="$1"
    snap="$AEF_SNAP_DIR/$(echo "$rel" | tr '/' '_')"
    dst="$MODDIR/system/$rel"
    if [ ! -f "$snap" ]; then
        [ -f "/$rel" ] || return 0
        tmp="/data/local/tmp/.aef_snap.$$"
        cp -f "/$rel" "$tmp" 2>/dev/null || return 0
        sh "$MODDIR/aef_merge.sh" --strip "$tmp" >/dev/null 2>&1
        mv -f "$tmp" "$snap" 2>/dev/null
        log "  建立原厂快照: $rel"
    fi
    [ -f "$snap" ] || return 0
    mkdir -p "$(dirname "$dst")" 2>/dev/null
    cp -f "$snap" "$dst" 2>/dev/null || return 0
    sh "$MODDIR/aef_merge.sh" --apply "$dst" >/dev/null 2>&1
    # ★ S268（Android 17 关键）：aef_merge 用临时文件重写，产物是 root:root 666。
    # EN: * S268 (Android 17 critical): aef_merge rewrites via a temp file, the product is root:root 666.
    #   hybrid_mount 的 overlayfs 会跳过权限过宽的文件 → /system/etc/audio_effects.xml
    # EN:   hybrid_mount's overlayfs skips files with overly wide permissions -> /system/etc/audio_effects.xml
    #   根本没被挂载，系统里仍是原版 7544B（无 dlbdap），AudioFlinger 因此不知道有 DAP。
    # EN:   is not mounted at all, the system still has the original 7544B (without dlbdap), so AudioFlinger does not know DAP exists.
    #   实测：手工 chmod 644 + bind mount 后，queryEffect 立刻出现、DAP effect 建成。
    # EN:   Measured: after manual chmod 644 + bind mount, queryEffect appears at once and the DAP effect is created.
    chmod 644 "$dst" 2>/dev/null
    chcon u:object_r:system_file:s0 "$dst" 2>/dev/null
    log "  重建 $rel ($(stat -c %s "$dst" 2>/dev/null) B, $(stat -c %a "$dst" 2>/dev/null))"
}
regen_aef vendor/etc/audio_effects.xml
# ★ S271（A17 关键）：这里必须传 "etc/..."，不能传 "system/etc/..."。
# EN: * S271 (A17 critical): here you must pass "etc/...", not "system/etc/...".
#   regen_aef 内部是 dst="$MODDIR/system/$rel"，
# EN:   inside regen_aef dst="$MODDIR/system/$rel",
#   传 "system/etc/x" 会拼成 $MODDIR/system/system/etc/x，
# EN:   passing "system/etc/x" would build $MODDIR/system/system/etc/x,
#   而 hybrid_mount 把它映射到设备上不存在的 /system/system/etc，
# EN:   and hybrid_mount maps it to the non-existent /system/system/etc on the device,
#   结果 /system/etc/audio_effects.xml 一直是系统原版（无 dlbdap）。
# EN:   so /system/etc/audio_effects.xml stays the stock system one (no dlbdap).
#   实测：/system/system/etc/audio_effects.xml 确实存在且含 dlbdap（错位证据）。
# EN:   Measured: /system/system/etc/audio_effects.xml really exists and contains dlbdap (mismatch evidence).
#   传 "etc/x" → $MODDIR/system/etc/x → /etc(→/system/etc)/x ✔
# EN:   Passing "etc/x" -> $MODDIR/system/etc/x -> /etc(->/system/etc)/x OK
regen_aef etc/audio_effects.xml

D=/data/vendor/dolby
for i in 1 2 3 4 5 6 7 8 9 10; do
  [ -d "$D" ] && break
  sleep 1
done
if [ -d "$D" ]; then
  chown -R media:audio "$D" 2>/dev/null
  chmod 775 "$D" 2>/dev/null
  for f in "$D"/*; do chmod 664 "$f" 2>/dev/null; done
  chcon -R u:object_r:vendor_audio_data_file:s0 "$D" 2>/dev/null
  log "db 权限已修复: $(ls -ldZ "$D" 2>/dev/null)"
else
  log "!! $D 不存在"
fi

# 模式表同步到 HAL 可读可写的位置（/vendor 只读且 magic mount 会缓存负结果）
# EN: Sync the mode table to a place the HAL can read and write (/vendor is read-only and magic mount caches negative results)
D=/data/vendor/dolby
for f in "$MODDIR"/system/vendor/etc/dolby/mode_*.txt; do
  [ -f "$f" ] && cp -f "$f" "$D/" 2>/dev/null
done
# 只在不存在时给默认模式（默认 2=电影），不覆盖用户选择
# EN: Provide the default mode only when absent (default 2=movie), do not overwrite the user's choice
chown media:audio "$D"/* 2>/dev/null
chmod 664 "$D"/* 2>/dev/null
chcon u:object_r:vendor_audio_data_file:s0 "$D" 2>/dev/null
chcon u:object_r:vendor_audio_data_file:s0 "$D"/* 2>/dev/null
log "模式表已同步: $(ls "$D" | tr '\n' ' ')"

# --- 内置系统应用方案已废弃（S91）---
# EN: --- built-in system app scheme abandoned (S91) ---
# 本机 Hybrid Mount overlay 模式下，模块 /system/app/<新目录> 对应用进程不可见，
# EN: In this device's Hybrid Mount overlay mode, module /system/app/<new dir> is invisible to app processes,
# 内置的 APK 会被 ApkAssets 判为"文件不存在"→ 启动即崩。DolbyUI 改为开机自动 pm install。
# EN: the bundled APK is judged "file not found" by ApkAssets -> crashes at start. DolbyUI switched to auto pm install at boot.

# --- DolbyUI 内置 system/app 的 VFS 引导（S92）---
# EN: --- VFS bootstrap for the bundled DolbyUI system/app (S92) ---
# 本机 Hybrid Mount 用 magic mount：模块的 /system/app/<新目录> 只挂在 init 命名空间，
# EN: This device's Hybrid Mount uses magic mount: module /system/app/<new dir> is only mounted in the init namespace,
# system_server（zygote 子进程）和自己的命名空间一样看不到 → PMS 扫不到这个系统应用。
# EN: system_server (a zygote child) with its own namespace cannot see it either -> PMS does not scan this system app.
# Hybrid Mount 的 VFS 后端是"按路径查找重定向"，跨命名空间有效；但必须显式 vfs load
# EN: Hybrid Mount's VFS backend is "path lookup redirection", which works across namespaces; but you must explicitly vfs load
# 才会有查找钩子生效（只写规则无效，实测）。post-fs-data 在 PMS 扫描之前，正好可以引导。
# EN: for the lookup hook to take effect (rules alone do nothing, measured). post-fs-data runs before the PMS scan, so it can bootstrap.
HMB=/data/adb/modules/hybrid_mount/hybrid-mount
UISRC=$MODDIR/system/app/MotoDolbyV3
if [ -d "$UISRC" ] && [ -x "$HMB" ]; then
  if "$HMB" vfs load >/dev/null 2>&1; then
    "$HMB" vfs rule add /system/app/MotoDolbyV3 "$UISRC" >/dev/null 2>&1 \
      && log "VFS 已接管 /system/app/MotoDolbyV3（DolbyUI 内置可用）" \
      || log "!! VFS 规则写入失败（DolbyUI 内置可能不可见）"
  else
    log "!! VFS 后端不可用，DolbyUI 内置可能不可见（service.sh 会兜底装普通版）"
  fi
fi

# ============================================================================
# S175：按目标分区的 SELinux 规则给模块文件打标签（血泪教训）
# EN: S175: tag module files according to the SELinux rules of the target partition (hard-earned lesson)
# 曾因批量 chcon 用错标签（一律 system_file / vendor_file）导致厂商 HAL 加载失败、
# EN: Once a batch chcon used the wrong labels (always system_file / vendor_file), which made the vendor HAL fail to load
# 手机卡 Moto logo 两次。正确标签（本机 Android 16 实测）：
# EN: and the phone stuck on the Moto logo twice. Correct labels (measured on this device, Android 16):
#   /system/lib64/*.so        → system_lib_file
#   /vendor/lib64/*.so        → same_process_hal_file
#   /vendor/lib64/soundfx/*   → vendor_file
#   （32 位 /vendor/lib 条目已随 v3.9.3 移除）
# EN:   (32-bit /vendor/lib entries were removed with v3.9.3)
#   /vendor/bin/hw/*          → vendor_file
#   /vendor/etc/*             → vendor_configs_file
#   /system/etc/*、/system/priv-app/* → system_file
# ============================================================================
_MOD=$MODDIR/system
if [ -d "$_MOD" ]; then
  chcon -R u:object_r:system_lib_file:s0        "$_MOD/lib64"                2>/dev/null
  chcon -R u:object_r:same_process_hal_file:s0  "$_MOD/vendor/lib64"         2>/dev/null
  chcon -R u:object_r:vendor_file:s0            "$_MOD/vendor/lib64/soundfx" 2>/dev/null
  : # v3.9.3：32 位目录已移除（原此处为 chcon -R .../vendor/lib）
# EN: v3.9.3: 32-bit directory removed (originally chcon -R .../vendor/lib here)
  chcon -R u:object_r:vendor_file:s0            "$_MOD/vendor/bin"           2>/dev/null
  chcon -R u:object_r:vendor_configs_file:s0    "$_MOD/vendor/etc"           2>/dev/null
  chcon -R u:object_r:system_file:s0            "$_MOD/etc"                  2>/dev/null
  chcon -R u:object_r:system_file:s0            "$_MOD/priv-app"             2>/dev/null
  # ★ S264（A17 卡 Moto logo 根因）：$_MOD/system/etc 是「挂到 /system/etc」的那一层，
  # EN: * S264 (A17 stuck-on-Moto-logo root cause): $_MOD/system/etc is the layer mounted onto /system/etc,
  #   上面那条 "$_MOD/etc" 只覆盖了挂到 /etc 的（本机不存在），把这一层漏了。
  # EN:   the line above "$_MOD/etc" only covered the one mounted onto /etc (absent on this device), this layer was missed.
  #   漏掉的后果：regen_aef 用 root 生成的 system/etc/audio_effects.xml 继承
  # EN:   Consequence of the miss: system/etc/audio_effects.xml generated by regen_aef as root inherits
  #   /data/adb 的默认标签 u:object_r:adb_data_file:s0，挂到 /system/etc 后
  # EN:   /data/adb's default label u:object_r:adb_data_file:s0; after being mounted onto /system/etc
  #   audioserver 读它被 SELinux 拒绝 → 音频服务起不来 → 卡 Moto logo。
  # EN:   audioserver is denied by SELinux when reading it -> audio service cannot start -> stuck on Moto logo.
  #   与 S175 记录的历史教训同源。
  # EN:   Same origin as the historical lesson recorded in S175.
  chcon -R u:object_r:system_file:s0            "$_MOD/system"               2>/dev/null
  log "SELinux 标签已按分区规则校正（S175）"
fi

# ============================================================================
# S182 / S189：dax-default.xml 必须存在，否则整个 DsContext 建不起来
# EN: S182 / S189: dax-default.xml must exist, otherwise the whole DsContext cannot be created
#
# ★ S189 反汇编铁证（libdlbdsservice.so 的 DsContextManager::init @0x37cf0）：
# EN: * S189 disassembly proof (libdlbdsservice.so DsContextManager::init @0x37cf0):
#     37d78: bl  stat@plt              ← x0 = adrp 0x18000 + 0x33b
#     37d7c: cbz w0, 37da4             ← stat 返回 0 才继续
# EN:     37d7c: cbz w0, 37da4             <- continue only when stat returns 0
#     37d80..37d94: __android_log_print(6, "DsContextManager",
#                                       "XML Tuning file doesn't exist!!")
#     37da0: b 37e4c                   ← 直接跳走，跳过整段初始化
# EN:     37da0: b 37e4c                   <- jump away directly, skipping the whole init
#   被跳过的是：new Provider / Provider::Provider / loadXmlIfChanged /
# EN:   What is skipped: new Provider / Provider::Provider / loadXmlIfChanged /
#               populateDatabase / Provider::init
#   于是 [mgr+0x10]（DsContext）永远是 0 → DsManager::init 恒返回 -19
# EN:   So [mgr+0x10] (DsContext) is always 0 -> DsManager::init always returns -19
#   → profiles=-1 → 模式与参数全部失效。
# EN:   -> profiles=-1 -> all modes and parameters are dead.
#
#   而 0x1833b 处读出来的字符串正是 "/vendor/etc/dolby/dax-default.xml"。
# EN:   And the string read at 0x1833b is exactly "/vendor/etc/dolby/dax-default.xml".
#
# 原来的实现只做 cp，从不 mkdir：本机 /vendor/etc/dolby 目录本来就不存在，
# EN: The old implementation only did cp, never mkdir: this device has no /vendor/etc/dolby directory to begin with,
# cp 必然失败（日志里那句「补 dax-default.xml 失败（/vendor 只读且未挂载？）」
# EN: so cp always failed (the log line "failed to provide dax-default.xml (/vendor read-only and not mounted?)"
# 就是这个原因），而且失败后没人处理。
# EN: is exactly this reason), and nobody handled the failure.
# S182 曾经把这份 xml 挪到 dolby_fallback/ 并在 service.sh 里 bind，
# EN: S182 once moved this xml to dolby_fallback/ and bound it in service.sh,
# 但 service.sh 的 SRC 指向 system/vendor/etc/dolby（此时为空）→ 直接 return 0。
# EN: but service.sh's SRC pointed to system/vendor/etc/dolby (empty at that time) -> returned 0 immediately.
# 现在改回：模块自己提供 system/vendor/etc/dolby/dax-default.xml，
# EN: Now reverted: the module itself provides system/vendor/etc/dolby/dax-default.xml,
# 由 KSU 直接挂载，无需 bind、无需 cp。
# EN: mounted directly by KSU, no bind and no cp needed.
# ============================================================================
ensure_dax_default() {
  DST=/vendor/etc/dolby/dax-default.xml
  if [ -f "$DST" ]; then
    log "  dax-default.xml 已存在（$(stat -c %s "$DST" 2>/dev/null) 字节），不覆盖"
    return 0
  fi
  SRC=""
  for c in "$MODDIR/system/vendor/etc/dolby/dax-default.xml" \
           "$MODDIR/system/vendor/etc/dolby_fallback/dax-default.xml"; do
    [ -f "$c" ] && SRC="$c" && break
  done
  if [ -z "$SRC" ]; then
    log "  !! ROM 无 dax-default.xml 且模块也没带，Dolby 将无法初始化"
    return 1
  fi
  # 先尝试直接 cp（目录已由 KSU 挂载时可行）
  # EN: first try direct cp (works when KSU has already mounted the directory)
  if [ -d /vendor/etc/dolby ] || mkdir -p /vendor/etc/dolby 2>/dev/null; then
    cp -f "$SRC" "$DST" 2>/dev/null && { log "  已补齐 dax-default.xml（ROM 原本缺失）"; return 0; }
  fi
  # /vendor 是 erofs 只读：退到 bind mount
  # EN: /vendor is erofs read-only: fall back to bind mount
  if [ -d /vendor/etc/dolby ] && mount -o bind "$SRC" "$DST" 2>/dev/null; then
    log "  已 bind $SRC -> $DST（/vendor 只读，用 bind 补）"
    return 0
  fi
  if nsenter -t 1 -m -- mount -o bind "$SRC" "$DST" 2>/dev/null; then
    log "  已 bind（init ns）$SRC -> $DST"
    return 0
  fi
  log "  !! 补 dax-default.xml 失败（cp 与 bind 均不可行）→ DsContext 建不起来"
  return 1
}
ensure_dax_default

# ============================================================================
# S183：动态四模式 + 自动冲突检测
# EN: S183: dynamic four modes + automatic conflict detection
#
# 模式由 /data/adb/modules/dolby_aidl_port/mode.txt 决定（缺省 = full）：
# EN: Mode is decided by /data/adb/modules/dolby_aidl_port/mode.txt (default = full):
#   full  ① 默认。dssv 打 15 处补丁（修 CPU 100%），所有 .so 全带
# EN:   full  first: default. dssv patched in 15 places (fixes CPU 100%), all .so shipped
#   safe  ② 安全。逐个检查 ROM 是否已有同名库，有则 umount 我们的、用 ROM 的；
# EN:   safe  second: safety. check per library whether the ROM already has the same name; if so umount ours and use the ROM's;
#            dax-default.xml 只在 ROM 缺失时才补 → 最大限度避免卡开机
# EN:            dax-default.xml only filled when the ROM lacks it -> least chance of boot failure
#   orig  ③ 参考。dssv 用原厂未打补丁版 → CPU 会 100%，但功能一定在
# EN:   orig  third: reference. dssv uses the stock unpatched build -> CPU goes 100%, but function is guaranteed
#            （前两个都失败时才用它排查）
# EN:            (use it only to debug when the other two both failed)
#   ui    ④ 内置 UI。在 full 基础之上让 PMS 把 DolbyUI 认成 priv-app
# EN:   ui    fourth: built-in UI. On top of full, let PMS treat DolbyUI as a priv-app
#            （另见 S184/S185；五项预检不过会自动退回 full）
# EN:            (see also S184/S185; if the five pre-checks fail it falls back to full automatically)
#
# ⚠ S187 修复：这里原先的白名单漏了 ui，导致 mode.txt=ui 被静默改写成 full，
# EN: (!) S187 fix: the whitelist here previously missed ui, so mode.txt=ui was silently rewritten to full,
#   下面整段 ui 逻辑与 S186 冲突检测全部变成死代码（实测日志只有
# EN:   the whole ui logic below and the S186 conflict detection became dead code (measured log only had
#   "S183 变体模式 = full"，一条 [ui]/[S186] 记录都没有）。
# EN:   "S183 variant mode = full", not a single [ui]/[S186] record).
# ============================================================================
DOLBY_MODE=$(cat "$MODDIR/mode.txt" 2>/dev/null | tr -d ' \r\n')
case "$DOLBY_MODE" in
  full|safe|orig|ui) ;;
  *) DOLBY_MODE=full ;;
esac
log "S183 变体模式 = $DOLBY_MODE"

# ---- 找到 /vendor 的块设备（用于只读窥视 ROM 真实内容）----
# EN: ---- find the /vendor block device (to peek read-only at the real ROM content) ----
VDEV=$(awk '$2=="/vendor"{print $1; exit}' /proc/mounts 2>/dev/null)
ROMPEEK=/data/local/tmp/_romvendor
rom_peek_mount() {
  [ -n "$VDEV" ] || return 1
  mkdir -p "$ROMPEEK" 2>/dev/null
  mount -t erofs -o ro "$VDEV" "$ROMPEEK" 2>/dev/null || return 1
  return 0
}
rom_peek_umount() { umount "$ROMPEEK" 2>/dev/null; }

# ---- ③ orig 模式：把未打补丁的 dssv 顶上去 ----
# EN: ---- orig mode (third): put the unpatched dssv on top ----
if [ "$DOLBY_MODE" = "orig" ]; then
  ORIG=$MODDIR/libs/libdlbdsservice_orig.so
  TGT=/vendor/lib64/libdlbdsservice.so
  if [ -f "$ORIG" ]; then
    chcon u:object_r:same_process_hal_file:s0 "$ORIG" 2>/dev/null
    if mount --bind "$ORIG" "$TGT" 2>/dev/null || nsenter -t 1 -m -- mount --bind "$ORIG" "$TGT" 2>/dev/null; then
      log "  [orig] 已用原厂 dssv 覆盖（CPU 会 100%，仅用于排查）"
    else
      log "  [orig] !! 覆盖失败，仍用补丁版"
    fi
  else
    log "  [orig] !! 缺 $ORIG"
  fi
fi

# ---- ② safe 模式：移除与 ROM 重复的库 + dax-default 按需补 ----
# EN: ---- safe mode (second): remove libs duplicated with the ROM + fill dax-default on demand ----
if [ "$DOLBY_MODE" = "safe" ]; then
  if rom_peek_mount; then
    _skipped=0
    for rel in vendor/lib64 vendor/lib vendor/lib64/soundfx vendor/lib/soundfx \
               vendor/bin/hw vendor/etc; do
      for f in "$MODDIR/system/$rel"/*; do
        [ -e "$f" ] || continue
        b=$(basename "$f")
        if [ -e "$ROMPEEK/${rel}/$b" ]; then
          if nsenter -t 1 -m -- umount "/$rel/$b" 2>/dev/null; then
            _skipped=$((_skipped+1))
            log "  [safe] ROM 已有 /$rel/$b → 卸载模块版，改用 ROM 版"
          else
            log "  [safe] ROM 已有 /$rel/$b（卸载失败，保留模块版）"
          fi
        fi
      done
    done
    log "  [safe] 共跳过 $_skipped 个与 ROM 重复的文件"
    rom_peek_umount

    # dax-default.xml：ROM 有就不动
    # EN: dax-default.xml: if the ROM has it, leave it alone
    if [ -f /vendor/etc/dolby/dax-default.xml ]; then
      log "  [safe] ROM 已有 dax-default.xml，不覆盖"
    else
      FB=$MODDIR/system/vendor/etc/dolby_fallback/dax-default.xml
      [ -f "$FB" ] && cp -f "$FB" /vendor/etc/dolby/dax-default.xml 2>/dev/null \
        && log "  [safe] ROM 缺 dax-default.xml，已补" \
        || log "  [safe] !! 补 dax-default.xml 失败"
    fi
  else
    log "  [safe] !! 无法只读挂载 /vendor（$VDEV），退化为原逻辑（不跳过任何文件）"
  fi
fi

# ============================================================================
# S184：DolbyUI 内置为 priv-app（卸载按钮变灰），由 mode 控制
# EN: S184: DolbyUI bundled as priv-app (uninstall button greyed out), controlled by mode
#
# 只有 mode.txt = ui 时才让 PMS 看到 /system/priv-app/MotoDolbyV3。
# EN: Only when mode.txt = ui does PMS see /system/priv-app/MotoDolbyV3.
# 其它模式下一律 umount 掉，避免 PMS 扫到 priv-app 却缺白名单 → enforce → 卡开机。
# EN: In all other modes it is always umounted, so PMS does not see a priv-app without a whitelist -> enforce -> boot stuck.
#
# 必读：priv-app APK 与 privapp-<pkg>.xml 必须同时存在。
# EN: Must read: the priv-app APK and privapp-<pkg>.xml must exist together.
#       本 ROM ro.control_privapp_permissions=enforce，缺 XML 必卡开机（已实测）。
# EN:        This ROM has ro.control_privapp_permissions=enforce, missing XML means guaranteed boot stuck (measured).
# ============================================================================
# ============================================================================
# S185：ui 模式的五项预检（任何一项不过就 umount priv-app，绝不卡开机）
# EN: S185: five pre-checks for ui mode (any one fails -> umount priv-app, never boot stuck)
#   ① ROM 的 ro.control_privapp_permissions 是否为 enforce（enforce 才有风险）
# EN:   a) whether the ROM's ro.control_privapp_permissions is enforce (only enforce carries risk)
#   ② priv-app APK 与 privapp-<pkg>.xml 必须同时存在
# EN:   b) priv-app APK and privapp-<pkg>.xml must exist together
#   ③ privapp XML 必须是良构的 privapp-permissions 块
# EN:   c) the privapp XML must be a well-formed privapp-permissions block
#   ④ XML 里声明的每条权限，在当前系统里必须真实存在：
# EN:   d) every permission declared in the XML must really exist in the current system:
#        android.permission.*     → 在 /system/framework/framework-res.apk 里能搜到
# EN:        android.permission.*     -> findable inside /system/framework/framework-res.apk
#        其它（厂商/vendor 权限） → 在 */etc/permissions/*.xml 里能搜到
# EN:        others (vendor/vendor permissions) -> findable in */etc/permissions/*.xml
#      任何一条缺失 = enforce 模式下必违规 = 必卡开机 → 拒绝加载
# EN:      any missing one = guaranteed violation under enforce = guaranteed boot stuck -> refuse to load
#   ⑤ APK 基本完整性（能被 unzip 打开，且含 AndroidManifest.xml）
# EN:   e) basic APK integrity (openable by unzip and contains AndroidManifest.xml)
# 说明：targetSdkVersion 无法在开机前离线解析（二进制 manifest），因此不检，
# EN: Note: targetSdkVersion cannot be parsed offline before boot (binary manifest), so it is not checked,
#       改用①~④这四项"会导致 PMS 硬失败"的条件。
# EN:       instead the four conditions a~d "that cause a hard PMS failure" are used.
# ============================================================================
UI_VIRT=/system/priv-app/MotoDolbyV3
UI_SRC=$MODDIR/system/priv-app/MotoDolbyV3
UI_APK=$UI_SRC/MotoDolbyV3.apk
UI_XML=$MODDIR/system/etc/permissions/privapp-com.motorola.dolby.dolbyui.xml
UI_PKG=com.motorola.dolby.dolbyui

ui_hide() {
  nsenter -t 1 -m -- umount "$UI_VIRT" 2>/dev/null \
    || nsenter -t 1 -m -- umount "$UI_VIRT/MotoDolbyV3.apk" 2>/dev/null
  log "  [ui] 已隐藏 /system/priv-app/MotoDolbyV3（PMS 看不到，安全）"
}

# 权限是否在当前系统中真实存在（排除模块自己的 privapp XML，避免自证）
# EN: Whether the permission really exists in the current system (excluding the module's own privapp XML, to avoid self-proof)
#   返回 0 = 存在（或属于"允许自建"的厂商私有权限）
# EN:   returns 0 = exists (or belongs to a vendor-private permission "allowed to be created")
#   返回 1 = android.permission.* 但 ROM 里没有 → enforce 模式必违规
# EN:   returns 1 = android.permission.* but the ROM does not have it -> guaranteed violation under enforce
MODXML=$MODDIR/system/etc/permissions/privapp-com.motorola.dolby.dolbyui.xml
perm_exists() {
  _p=$1
  case "$_p" in
    android.permission.*)
      # 1) 框架资源里找
      # EN: 1) look in the framework resources
      strings /system/framework/framework-res.apk 2>/dev/null | grep -qxF "$_p" && return 0
      # 2) 平台权限声明文件里找（排除模块自己那份）
      # EN: 2) look in the platform permission declaration files (excluding the module's own one)
      for _f in /system/etc/permissions/*.xml /system_ext/etc/permissions/*.xml \
                /vendor/etc/permissions/*.xml /product/etc/permissions/*.xml; do
        [ -f "$_f" ] || continue
        [ "$_f" = "$MODXML" ] && continue
        grep -qsF "name=\"$_p\"" "$_f" && return 0
      done
      return 1 ;;
    *)
      # 厂商私有权限：XML 里声明即由 PMS 创建占位，属合法用法 → 视为可用
      # EN: Vendor-private permission: declared in XML means PMS creates a placeholder, a legal usage -> treat as available
      return 0 ;;
  esac
}

if [ "$DOLBY_MODE" = "ui" ]; then
  _fail=""

  # ① enforce 检查
  # EN: (a) enforce check
  _enforce=$(getprop ro.control_privapp_permissions)
  case "$_enforce" in
    enforce) log "  [ui] ① privapp 校验=enforce（缺白名单会卡开机，需严格预检）" ;;
    "")      log "  [ui] ① privapp 校验属性为空（按 enforce 处理）" ;;
    *)       log "  [ui] ① privapp 校验=$_enforce（非 enforce，风险较低）" ;;
  esac

  # ② 两个文件都在
  # EN: (b) both files exist
  [ -f "$UI_APK" ] || _fail="$_fail APK缺失;"
  [ -f "$UI_XML" ] || _fail="$_fail privappXML缺失;"
  if [ -z "$_fail" ]; then
    log "  [ui] ② APK $(stat -c %s "$UI_APK" 2>/dev/null) 字节 + privapp XML 同时存在"
  fi

  # ③ XML 良构
  # EN: (c) XML well-formed
  if [ -f "$UI_XML" ]; then
    grep -qs "<privapp-permissions package=\"$UI_PKG\">" "$UI_XML" \
      || _fail="$_fail XML缺privapp-permissions块;"
    grep -qs "</permissions>" "$UI_XML" || _fail="$_fail XML未闭合;"
    if [ -z "$_fail" ]; then
      _pn=$(sed -n 's/.*<permission name="\([^"]*\)".*/\1/p' "$UI_XML" 2>/dev/null | wc -l | tr -d ' ')
      log "  [ui] ③ XML 良构（privapp-permissions 块 + 闭合标签齐全，声明 $_pn 条权限）"
    fi
  fi

  # ④ 逐条权限存在性
  # EN: (d) per-permission existence
  if [ -f "$UI_XML" ] && [ -z "$_fail" ]; then
    _perms=$(sed -n 's/.*<permission name="\([^"]*\)".*/\1/p' "$UI_XML" 2>/dev/null)
    _miss=""
    for _p in $_perms; do
      if perm_exists "$_p"; then
        log "  [ui] ④ 权限存在: $_p"
      else
        _miss="$_miss $_p"
        case "$_p" in
          android.permission.*)
            log "  [ui] ④ !! 平台权限在本 ROM 不存在: $_p（enforce 下会卡开机）" ;;
          *)
            log "  [ui] ④ !! 厂商私有权限不在 ROM（通常由本 XML 自建，需确认）: $_p" ;;
        esac
      fi
    done
    [ -n "$_miss" ] && _fail="$_fail 权限缺失:$_miss;"
  fi

  # ⑤ APK 完整性
  # EN: (e) APK integrity
  if [ -f "$UI_APK" ]; then
    if unzip -l "$UI_APK" 2>/dev/null | grep -q "AndroidManifest.xml"; then
      log "  [ui] ⑤ APK 结构完整"
    else
      _fail="$_fail APK不完整;"
    fi
  fi

  # 决策
  # EN: decision
  if [ -n "$_fail" ]; then
    log "  [ui] 预检未通过:$_fail"
    log "  [ui] → 拒绝加载 priv-app（避免 enforce 卡开机），UI 走普通应用模式"
    ui_hide
    echo "full" > "$MODDIR/mode.txt" 2>/dev/null
    log "  [ui] 已自动把 mode.txt 改回 full，下次开机会用普通 UI 模式"
  else
    log "  [ui] 五项预检全部通过 → 启用 priv-app 内置 UI"
    chcon -R u:object_r:system_file:s0 "$UI_SRC" 2>/dev/null
    chcon u:object_r:system_file:s0 "$UI_XML" 2>/dev/null
  fi
else
  if [ -d "$UI_VIRT" ]; then
    ui_hide
  fi
fi

# ============================================================================
# S186：冲突的「二次确认」（S187 起降级为辅助，不再是主防线）
# EN: S186: the "second confirmation" of conflicts (downgraded to auxiliary since S187, no longer the main defence)
#
# 背景：本模块是按 Moto G Pro 的 libswdap.so 具体布局编译的（固定偏移）。
# EN: Background: this module is compiled for the exact layout of Moto G Pro's libswdap.so (fixed offsets).
# 如果目标 ROM 自带杜比（HyperOS/MIUI/其他 Moto 机型等），同名库按路径
# EN: If the target ROM ships Dolby itself (HyperOS/MIUI/other Moto models etc.), same-named libs overwrite
# 把 ROM 的盖掉 → HAL 加载到不匹配的二进制 → 可能 bootloop。
# EN: the ROM's by path -> HAL loads a mismatching binary -> possible bootloop.
#
# ★ S187 架构修正（用户提出的正确做法）：
# EN: * S187 architecture fix (the correct approach proposed by the user):
#   主防线已经移到【刷入时】conflict_precheck.sh —— 它在 customize.sh 里
# EN:   the main defence has moved to [flash time] conflict_precheck.sh -- inside customize.sh it
#   把冲突文件直接从模块 system/ 树移出，KSU 只挂真实存在的文件，
# EN:   moves conflicting files straight out of the module system/ tree, KSU only mounts files that really exist,
#   于是「不覆盖」在挂载前就成立，开机必然干净。
# EN:   so "no overwrite" holds before mount, and boot is guaranteed clean.
#
#   原来这里的做法（开机后 nsenter umount）在 KSU 上根本救不了：
# EN:   The old approach here (nsenter umount after boot) cannot save anything on KSU:
#   post-fs-data 早于 KSU 建立模块挂载，umount 时挂载还没出现；
# EN:   post-fs-data runs before KSU sets up the module mounts, so at umount time the mount does not exist yet;
#   等它出现时我们已经跑完了。所以本段改为【只读核对 + 记录】：
# EN:   by the time it appears we are already done. So this section is now [read-only verify + record]:
#     · 读安装期留下的 engine_state.txt
# EN:     - read the install-time engine_state.txt
#     · 复核 /vendor 里实际生效的 libswdap.so 是否本模块那一份
# EN:     - re-check whether the libswdap.so actually in effect in /vendor is this module's copy
#     · 不一致就记录明确原因（便于 check.sh / 用户排查），不做危险动作
# EN:     - if not, record an explicit reason (for check.sh / user diagnosis), take no risky action
# ============================================================================
if [ "$DOLBY_MODE" != "force" ]; then
  _est=""
  [ -f "$MODDIR/engine_state.txt" ] && _est=$(cat "$MODDIR/engine_state.txt" 2>/dev/null | tr -d ' \r\n')
  case "$_est" in
    conflict)
      log "  [S186] 安装期判定：本 ROM 自带杜比组件 → 模块引擎库未安装（不覆盖）"
      log "  [S186] libdlbdap_aidl 将自动降级为透传：音频正常，无 Dolby 效果"
      log "  [S186] 强行实验：touch /data/vendor/dolby/engine_allow_mismatch 后重启（有风险）"
      DOLBY_DISABLED=1 ;;
    ok)
      log "  [S186] 安装期判定：无冲突，模块引擎库已装载" ;;
    *)
      log "  [S186] 无 engine_state.txt（老版本安装或直接拷贝）→ 由 service.sh 做运行时复核" ;;
  esac

  # ★ S188：这里不再核对 /vendor 里的 libswdap.so。
  # EN: * S188: no longer re-check libswdap.so in /vendor here.
  #   原因：post-fs-data 阶段 KernelSU 还没建立模块挂载，/vendor 里根本
  # EN:   Reason: in the post-fs-data stage KernelSU has not set up module mounts yet, our libs are simply
  #   看不到我们的库 —— 实测日志会写「不存在 → 引擎不可用（透传）」，
  # EN:   invisible in /vendor -- measured log writes "absent -> engine unavailable (passthrough)",
  #   而真实情况是引擎好好的（HAL 里三个库全在）。纯属时序误报。
  # EN:   while in reality the engine is fine (all three libs are in the HAL). A pure timing false alarm.
  #   真正的运行时核对已挪到 service.sh 的 check_engine_runtime()，
  # EN:   The real runtime check has moved to service.sh's check_engine_runtime(),
  #   那时挂载已完成、HAL 也已重启。
  # EN:   when mounts are done and the HAL has restarted.
  log "  [S186] /vendor 实际内容留到 service.sh 阶段核对（此时 KSU 尚未挂载，看不到）"
fi


# ---- 二次保险：模块里的 audio_effects.xml 缺失时，现场从系统配置生成 ----
# EN: ---- backup safety net: when the module's audio_effects.xml is missing, generate it on the spot from the system config ----
# 只在「模块里根本没有这份 xml」时动作，不会覆盖安装期已经生成好的那份。
# EN: Acts only when "the module has no such xml at all", never overwrites the one already generated at install time.
AEF="$MODDIR/system/vendor/etc/audio_effects.xml"
if [ ! -f "$AEF" ] && [ -f "$MODDIR/aef_merge.sh" ] && [ -f /vendor/etc/audio_effects.xml ]; then
    mkdir -p "${AEF%/*}" 2>/dev/null
    cp -f /vendor/etc/audio_effects.xml "$AEF.tmp0" 2>/dev/null
    if [ -s "$AEF.tmp0" ] && sh "$MODDIR/aef_merge.sh" --apply "$AEF.tmp0" >/dev/null 2>&1; then
        mv -f "$AEF.tmp0" "$AEF" 2>/dev/null
        log "  [aef] 二次保险：已从 /vendor/etc/audio_effects.xml 重新生成"
    else
        rm -f "$AEF.tmp0" 2>/dev/null
        log "  [aef] !! 二次保险失败（合并未通过），保持现状"
    fi
fi
