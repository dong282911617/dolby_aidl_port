#!/system/bin/sh
# Dolby DAP (Moto G Pro) AIDL 移植 —— 开机挂载与自愈
# EN: Dolby DAP (Moto G Pro) AIDL port — mount and self-healing at boot
# 1) 挂两个配置（要在 ViPER 之后挂，带重试确认）
# EN: 1) mount the two configs (must be after ViPER, with retry confirmation)
# 2) 重启音频 HAL + audioserver 让配置生效
# EN: 2) restart the audio HAL + audioserver so the config takes effect
# 3) 自愈：若效果数变成 0（配置解析失败），自动卸载我们的挂载并再重启一次
# EN: 3) self-heal: if the effect count becomes 0 (config parse failure), unmount our mounts automatically and restart once more

# ============================================================================
# ★ S265（Android 17 卡 Moto logo 的架构修复）
# EN: * S265 (A17 stuck-on-Moto-logo architecture fix)
#
#   KSU 的 service.sh 是**同步**执行的：init 会等这个脚本跑完才继续 boot。
# EN:   KSU's service.sh runs **synchronously**: init waits for this script to finish before continuing boot.
#   本脚本里有多个等待循环（等 audioserver、等 IFactory、等 dolbyd、等 HAL 重启），
# EN:   This script has several wait loops (audioserver, IFactory, dolbyd, HAL restart),
#   合计可达 2~4 分钟。只要其中一个条件在新 ROM 上不成立，boot 就会被拖住，
# EN:   together up to 2~4 minutes. If any one condition does not hold on a new ROM, boot is held up,
#   用户看到的就是「卡 Moto logo 好几分钟」→ 强制重启。
# EN:   the user sees "stuck on Moto logo for minutes" -> forced reboot.
#
#   而本脚本的工作（挂配置、重启 HAL、拉起 dolbyd）本来就不需要在 boot 期间完成。
# EN:   But this script's work (mount configs, restart HAL, start dolbyd) does not need to finish during boot at all.
#   所以：先 setsid 到独立会话后台重跑自己，立刻返回，让 boot 不受影响。
# EN:   So: first setsid into an independent session to re-run itself in background, return at once, leaving boot unaffected.
#   （与 dolbyd.sh 用 setsid 保住看护是同一手法。）
# EN:   (Same technique as dolbyd.sh using setsid to keep the watchdog alive.)
# ============================================================================
if [ -z "${DOLBY_SVC_BG:-}" ]; then
    export DOLBY_SVC_BG=1
    setsid sh "$0" "$@" >/dev/null 2>&1 < /dev/null &
    exit 0
fi

MODDIR=${0%/*}
LOG=$MODDIR/service.log
SKU=$(getprop ro.boot.product.vendor.sku 2>/dev/null); [ -n "$SKU" ] || SKU=parrot
SDL=/vendor/etc/audio/sku_${SKU}/audio_effects_config.xml
AEX=/vendor/etc/audio_effects.xml
MSDL=$MODDIR/system/vendor/etc/audio/sku_${SKU}/audio_effects_config.xml
MAEX=$MODDIR/system/vendor/etc/audio_effects.xml

log() { echo "$(date '+%m-%d %H:%M:%S') $*" >> "$LOG" 2>/dev/null; }

# ★ SKIP 态守卫：SKIPPED_REASON 存在时不重启 HAL、不补挂载、不起看护
# EN: * SKIP-state guard: when SKIPPED_REASON exists, do not restart HAL, do not re-mount, do not start the watchdog
[ -f "$MODDIR/SKIPPED_REASON" ] && { log "  [SKIP] 存在 SKIPPED_REASON → 本次不生效，直接退出"; exit 0; }

# ============================================================================
# S190：开机重申模块内脚本与工具的可执行位
# EN: S190: re-assert the executable bits of in-module scripts and tools at boot
#
# 背景：KernelSU/Magisk 的 zip 安装器会把模块文件权限统一降成 644，
# EN: Background: the KernelSU/Magisk zip installer lowers module file permissions to 644 uniformly,
#   实测 post-fs-data.sh、service.sh、dappeak、peak.sh 每次都掉。
# EN:   measured post-fs-data.sh, service.sh, dappeak, peak.sh lose it every time.
#   掉了之后的后果是静默的：
# EN:   Consequence of losing it is silent:
#     · 用户跑 sh peak.sh → peak.sh 里调 ./dappeak → Permission denied
# EN:     - user runs sh peak.sh -> peak.sh calls ./dappeak -> Permission denied
#     · 任何 [ -x ] 判断都会失败
# EN:     - any [ -x ] test fails
#   所以每次 service.sh 启动都重申一遍。
# EN:   So every time service.sh starts it re-asserts them.
# ============================================================================
_runtime_chmod() {
  _n=0
  for f in "$MODDIR"/*.sh "$MODDIR/dappeak"; do
    [ -f "$f" ] || continue
    [ -x "$f" ] && continue
    chmod 755 "$f" 2>/dev/null && _n=$((_n+1))
  done
  [ "$_n" -gt 0 ] && log "  [S190] 已修复 $_n 个文件的可执行位（安装器会降成 644）"
}
_runtime_chmod
: > "$LOG"
log "=== dolby_aidl_port service start ==="

# --- 修 db 权限/SELinux（DMS 必须能读 /data/vendor/dolby/dax_sqlite3.db，否则模式全废）---
# EN: --- fix db permissions/SELinux (DMS must be able to read /data/vendor/dolby/dax_sqlite3.db, otherwise all modes are dead) ---
D=/data/vendor/dolby
# ★ 参数库自愈：库里 0 字节（旧版 uninstall 删过、或 DMS 建了空库）时，
# EN: * parameter-db self-heal: when the db is 0 bytes (deleted by an old uninstall, or DMS created an empty db),
#   从 .uninst 改名残留或 .bak* 备份还原 —— 空库会让所有参数失效（无增益）
# EN:   restore from the renamed .uninst leftover or the .bak* backup — an empty db makes every parameter void (no gain)
if [ ! -s "$D/dax_sqlite3.db" ]; then
  for src in "$D/dax_sqlite3.db.uninst" "$D"/dax_sqlite3.db.bak*; do
    [ -s "$src" ] && { cp -f "$src" "$D/dax_sqlite3.db" && log "  参数库自愈：从 $src 还原"; break; }
  done
fi
# 没有任何备份可还原时：用 dbseed.sh 建空表；调音数据由原厂库启动时按本机 dax-default.xml 自行灌入
# EN: when there is no backup to restore: dbseed.sh creates empty tables; the stock lib fills them from this device's dax-default.xml at start
[ -s "$D/dax_sqlite3.db" ] || MODDIR="$MODDIR" sh "$MODDIR/dbseed.sh" "$D/dax_sqlite3.db" 2>&1 | while read -r _l; do log "  $_l"; done
if [ -d "$D" ]; then
  chown -R media:audio "$D" 2>/dev/null
  chmod 775 "$D" 2>/dev/null
  for f in "$D"/*; do chmod 664 "$f" 2>/dev/null; done
  chcon -R u:object_r:vendor_audio_data_file:s0 "$D" 2>/dev/null
  # ★ provider 从自己的外部目录读 supported_profiles.txt 决定"有哪些挡位"；
  # EN: * the provider reads supported_profiles.txt from its own external dir to decide "which levels exist";
  #   文件丢了 → sDeviceSupportedProfiles=null → UI 只剩大开关（实测 16:54）
  # EN:   if the file is lost -> sDeviceSupportedProfiles=null -> the UI only has the big switch left (measured 16:54)
  SF=/storage/emulated/0/Android/data/com.dolby.daxservice.dolbyprovider/files/supported_profiles.txt
  SDIR=${SF%/*}
  if [ ! -s "$SF" ] && [ -d "$SDIR" ]; then
    printf 'Dynamic Movie Music Custom Game\n' > "$SF" 2>/dev/null
    _o=$(stat -c %u "$SDIR" 2>/dev/null); _g=$(stat -c %g "$SDIR" 2>/dev/null)
    [ -n "$_o" ] && chown "$_o:$_g" "$SF" 2>/dev/null
    chmod 660 "$SF" 2>/dev/null
    log "  supported_profiles.txt 已补齐（挡位列表 $SF）"
  fi
  log "  db 权限已修复: $(ls -ldZ "$D" 2>/dev/null | cut -d' ' -f1-4)"
else
  log "  !! /data/vendor/dolby 不存在"
fi

# v3.5：不等 boot_completed，改为等「音频服务就绪」
# EN: v3.5: no longer wait for boot_completed, wait for "audio service ready" instead
# 依据：dolbyd 只需要 audioserver + effect IFactory，不需要整个系统启动完成。
# EN: Basis: dolbyd only needs audioserver + effect IFactory, not complete system boot.
# 原来等 boot_completed 在 A16 上约 52 秒，是「开机后一分多钟才有增益」的主要来源。
# EN: The old boot_completed wait took about 52 seconds on A16 and was the main cause of "gain only a minute+ after boot".
#
# ★ S265（A17 卡 Moto logo）：KSU 的 service.sh 是**同步**执行的，boot 会等它跑完。
# EN: * S265 (A17 stuck on Moto logo): KSU's service.sh runs **synchronously**, boot waits for it.
#   原来这里是 240 轮 × (sleep 1 + service list ~0.15s) ≈ 4.6 分钟；
# EN:   Previously 240 rounds x (sleep 1 + service list ~0.15s) = about 4.6 minutes here;
#   一旦条件永远不满足（例如 A17 上 effect IFactory 注册时机变了），
# EN:   once the condition is never met (e.g. the effect IFactory registration timing changed on A17),
#   表现就是「卡 Moto logo 好几分钟」然后被用户强制重启。
# EN:   the result is "stuck on Moto logo for minutes" and then the user force-reboots.
#   现在：上限降到 60 秒，并且每 10 秒把实际状态写进日志，便于下次定位。
# EN:   Now: the cap is lowered to 60 seconds, and the real state is logged every 10 seconds for easier diagnosis next time.
i=0
while [ $i -lt 60 ]; do
    _as=$(pidof -s audioserver 2>/dev/null)
    _fx=$(service list 2>/dev/null | grep -c 'android.hardware.audio.effect.IFactory')
    if [ -n "$_as" ] && [ "$_fx" -gt 0 ]; then
        log "  音频服务就绪（等待 $i 秒）as=$_as IFactory=$_fx"
        break
    fi
    if [ $((i % 10)) -eq 0 ]; then
        log "  [S265] 等待音频服务 i=${i}s as=${_as:-无} IFactory=${_fx}"
    fi
    sleep 1; i=$((i+1))
done
[ $i -ge 60 ] && log "  [S265] !! 60 秒仍未就绪，跳过等待继续（as=${_as:-无} IFactory=${_fx}）"
sleep 2

mount_cfg() {  # $1=源 $2=目标 $3=校验关键字
# EN: $1=source $2=target $3=verification keyword
  src=$1; dst=$2; key=$3
  [ -s "$src" ] || { log "  源文件为空，跳过 $src"; return 1; }
  chcon u:object_r:vendor_configs_file:s0 "$src" 2>/dev/null
  k=0
  while [ $k -lt 15 ]; do
    nsenter -t 1 -m -- mount -o bind "$src" "$dst" 2>/dev/null || mount -o bind "$src" "$dst" 2>/dev/null
    if grep -q "$key" "$dst" 2>/dev/null; then log "  挂载成功 $dst"; return 0; fi
    sleep 1; k=$((k+1))
  done
  log "  !! 挂载失败 $dst"
  return 1
}

ok=0
# ★ v2.8（the reviewer A2）：模块是靠 system/vendor/etc overlay 生效的，HAL 起来之前就已经挂好，
# EN: * v2.8 (the reviewer A2): the module takes effect via the system/vendor/etc overlay, already mounted before the HAL starts,
#   运行期再 bind + 重启 HAL/audioserver 纯属多余风险（多一次崩溃机会、还让 dolbyd 的
# EN:   so bind-mounting again at runtime + restarting HAL/audioserver is pure extra risk (one more crash chance, and makes dolbyd's
#   wait_stable 白等，这也是"开机后一阵子才有增益"的一部分）。
# EN:   wait_stable wait in vain — part of "gain only some time after boot").
#   默认跳过；确实需要旧行为时 touch /data/local/tmp/dolby_force_remount
# EN:   Skipped by default; to get the old behaviour touch /data/local/tmp/dolby_force_remount
if [ -f /data/local/tmp/dolby_force_remount ]; then
  mount_cfg "$MSDL" "$SDL" 'name="dlbdap"' && ok=1
  mount_cfg "$MAEX" "$AEX" 'name="dlbdap"' || true
  # V97 项目4：删除 HAL / audioserver 重启。
  # EN: V97 item 4: removed the HAL / audioserver restart.
  # 原厂从不重启 HAL（daxService 只重建自己的 AudioEffect 客户端），
  # EN: Stock never restarts the HAL (daxService only rebuilds its own AudioEffect client),
  # AF 在启动时读 audio_effects.xml，overlay 在 HAL 起来前就已挂好，无需热重启。
  # EN: AF reads audio_effects.xml at startup, the overlay is already mounted before the HAL comes up, no hot restart needed.
  log "  [V97] 跳过 HAL/audioserver 重启（原厂无此行为）"
else
  log "  跳过运行期 bind 挂载与 HAL/audioserver 重启（v2.8 默认；要旧行为就 touch /data/local/tmp/dolby_force_remount）"
fi

# 自愈检查：确认我们的 dap 音效被 HAL 接受
# EN: Self-heal check: confirm our dap effect is accepted by the HAL
# 历史坑：早期只靠 logcat 里 "with N nonProxyEffects" 这行来判断，但实测本 ROM 某次开机
# EN: Historical trap: early on it judged only from the logcat line "with N nonProxyEffects", but measured on this ROM at some boot
# 该行根本不存在（0 条）→ 永远打印"未知"，自愈逻辑也永远不会触发。
# EN: the line does not exist at all (0 lines) -> it always printed "unknown" and the self-heal logic never fired.
# 现在改成分级判据：
# EN: Now a graded criterion:
#   ① 拿到数字且 = 0   → 我们的配置把 HAL 解析搞坏了 → 卸载回滚
# EN:   a) a number is obtained and = 0 -> our config broke the HAL parse -> unmount and roll back
#   ② 拿到数字且 > 0   → 正常
# EN:   b) a number is obtained and > 0 -> normal
#   ③ 拿不到数字       → 看 HAL(audiohalservice) 有没有把 libdlbdap_aidl 映射进来
# EN:   c) no number -> check whether the HAL (audiohalservice) has libdlbdap_aidl mapped in
#                        有 = 正常（配置被解析、库已加载）；没有 = 异常 → 回滚
# EN:                        yes = normal (config parsed, lib loaded); no = abnormal -> roll back
effect_count() {
  logcat -d -b all -t 3000 2>/dev/null | grep -a 'nonProxyEffects' | tail -1 \
    | sed -n 's/.*with \([0-9]*\) nonProxy.*/\1/p'
}
# v3.8.2：通用 HAL 进程定位（不再写死 audiohalservice.qti）。
# EN: v3.8.2: generic HAL process lookup (no longer hard-coded to audiohalservice.qti).
#   先找 /bin/hw/ 下带 audio 的进程且 maps 里有 /soundfx/；找不到再回退到原来的 qti 名字。
# EN:   First find processes under /bin/hw/ containing audio whose maps has /soundfx/; if none, fall back to the old qti name.
find_hal_pid() {
  for _fp in $(ps -A -o pid,args 2>/dev/null | awk '$2 ~ /\/bin\/hw\/.*audio/ && $2 !~ /logcat/ {print $1}'); do
    if grep -q "/soundfx/" "/proc/$_fp/maps" 2>/dev/null; then echo "$_fp"; return 0; fi
  done
  _fp=$(pidof audiohalservice.qti 2>/dev/null | cut -d' ' -f1)
  [ -n "$_fp" ] && { echo "$_fp"; return 0; }
  return 1
}
hal_has_dap() {
  # ★ the reviewer v92：按 args 第一段精确匹配。原写法 `grep audiohalservice` 会匹配整行命令行，
  # EN: * the reviewer v92: match exactly on the first args field. The old `grep audiohalservice` matched the whole command line,
  #   把看护起的 logcat（参数里有 audiohalservice.qti:D）也算进去，取样可能取错 pid。
  # EN:   counting the logcat started by the watchdog too (its args contain audiohalservice.qti:D), so sampling could pick the wrong pid.
  hp=$(find_hal_pid)
  [ -n "${hp:-}" ] || return 1
  c=$(grep -c libdlbdap_aidl "/proc/$hp/maps" 2>/dev/null || echo 0)
  [ "${c:-0}" -gt 0 ]
}

cnt=""
i=0
while [ $i -lt 20 ]; do
  cnt=$(effect_count)
  [ -n "$cnt" ] && break
  # 日志里没这行时，只要库已被 HAL 加载就不用再干等
  # EN: When the log has no such line, no need to keep waiting as long as the lib is already loaded by the HAL
  if [ $i -ge 4 ] && hal_has_dap; then break; fi
  sleep 1; i=$((i+1))
done

abnormal=0
if [ -n "$cnt" ]; then
  log "  当前效果数: $cnt（预期 13 = 12 + 我们的 dap）"
  [ "$cnt" = "0" ] && abnormal=1
elif hal_has_dap; then
  log "  当前效果数: 日志未提供（本 ROM 不打印 nonProxyEffects 行）；HAL 已加载 libdlbdap_aidl → 判定正常"
else
  log "  !! 当前效果数: 取不到，且 HAL 未加载 libdlbdap_aidl → 判定异常"
  abnormal=1
fi

if [ "$abnormal" = "1" ]; then
  log "!! 判定异常：认为我们的配置让 HAL 解析失败，卸载挂载并回滚"
  # ★ v2.8：不再对 overlay 路径做 umount（我们默认也不做运行期 bind 了）
  # EN: * v2.8: no longer umount the overlay path (we no longer bind at runtime by default either)
  log "  （v2.8 跳过 umount 回滚，overlay 由 KSU 自己管）"
  # v3.8.2：restart_audio 从未定义（调用会报 not found）；按 V97 策略不自动重启 HAL，只记录。
  # EN: v3.8.2: restart_audio was never defined (calling it gives not found); per V97 policy no automatic HAL restart, only log it.
  log "  （跳过 restart_audio：不自动重启 HAL，需人工处理）"
  cnt2=$(effect_count)
  if hal_has_dap; then
    log "  回滚后: HAL 已加载 libdlbdap_aidl（正常）${cnt2:+，效果数 $cnt2}"
  else
    log "  回滚后: 仍未见 libdlbdap_aidl${cnt2:+，效果数 $cnt2} —— 请跑 dolby-selftest.sh 人工确认"
  fi
fi

log "=== done (mounted=$ok) ==="

# --- 启动队列落地器 + 看护（原版 DolbyUI 的开关/滑块 → 引擎）---
# EN: --- boot-queue applier + watchdog (stock DolbyUI switches/sliders -> engine) ---
# poller 是常驻脚本，单靠开机拉起一次不够：被杀/OOM/异常退出后 UI 就静默失效。
# EN: poller is a resident script; starting it once at boot is not enough: after being killed/OOM/abnormal exit the UI silently stops working.
# 因此由 watchdog 托管：它体检 poller，不在就拉起，并自截断日志。
# EN: So it is hosted by watchdog: it checks poller, starts it when absent, and truncates its own log.
# 精确停旧实例：pidfile + 先 TERM 后 KILL -9，并**确认真退出了**再用新实例
# EN: Stop the old instance precisely: pidfile + TERM first then KILL -9, and **confirm it really exited** before using a new instance
# 教训：只发 kill 不等待是不够的 —— watchdog 是 `while true; do check; sleep 20; done`，
# EN: Lesson: sending kill without waiting is not enough — watchdog is `while true; do check; sleep 20; done`,
#       shell 要等当前 sleep 结束才处理 TERM，最多拖延 20 秒；而原来只 sleep 1 就起新的
# EN:       the shell waits for the current sleep to end before handling TERM, up to 20 seconds delay; and the old code slept only 1 before starting a new one
#       → 实测出现 2 个 watchdog + 2 个 poller 并存。
# EN:       -> measured 2 watchdogs + 2 pollers coexisting.
for pf in "$MODDIR/run/watchdog.pid" "$MODDIR/run/poller.pid"; do
  [ -f "$pf" ] || continue
  pp=$(cat "$pf" 2>/dev/null | tr -dc '0-9')
  [ -n "$pp" ] || continue
  if [ -d "/proc/$pp" ]; then
    kill "$pp" 2>/dev/null
    i=0
    while [ -d "/proc/$pp" ] && [ $i -lt 5 ]; do sleep 1; i=$((i+1)); done
    if [ -d "/proc/$pp" ]; then
      kill -9 "$pp" 2>/dev/null
      sleep 1
    fi
    if [ -d "/proc/$pp" ]; then
      log "  !! 旧实例 pid=$pp 仍无法退出"
    else
      log "  已停止旧实例 pid=$pp ($(basename "$pf"))"
    fi
  fi
done
rm -rf "$MODDIR/run/poller.lock.d" "$MODDIR/run/watchdog.lock.d" \
       "$MODDIR/run/poller.pid" "$MODDIR/run/watchdog.pid" 2>/dev/null
sleep 1
if [ -f "$MODDIR/poller-watchdog.sh" ]; then
  chmod 755 "$MODDIR/poller-watchdog.sh" "$MODDIR/dolby-poller.sh" 2>/dev/null
  setsid sh "$MODDIR/poller-watchdog.sh" >/dev/null 2>&1 &
  log "  watchdog 已启动 (pid=$!)，由它托管 poller"
else
  # 退路：没有 watchdog 时按老办法直接拉起 poller
  # EN: fallback: without a watchdog start poller the old way directly
  if [ -f "$MODDIR/dolby-poller.sh" ]; then
    chmod 755 "$MODDIR/dolby-poller.sh"
    setsid sh "$MODDIR/dolby-poller.sh" >/dev/null 2>&1 &
    log "  poller 已启动 (pid=$!)（无 watchdog）"
  fi
fi

# --- DolbyUI 安装（普通应用，开机自愈）---
# EN: --- DolbyUI install (normal app, self-heal at boot) ---
# 为什么不内置成 system/app（S91 实测结论）：
# EN: Why not bundled as system/app (S91 measured conclusion):
#   本机 Hybrid Mount 用 overlay 模式，模块的 /system/app/<新目录> 只挂在 init 的 mount namespace，
# EN:   Hybrid Mount on this device uses overlay mode, the module's /system/app/<new dir> is only mounted in init's mount namespace,
#   zygote 子进程（应用进程）看不到该目录 → ziparchive: Unable to open ... → ApkAssets 加载失败
# EN:   zygote child processes (app processes) cannot see that dir -> ziparchive: Unable to open ... -> ApkAssets load fails
#   → handleBindApplication 里 Resources 为 null → 启动即 NPE（崩溃循环）。
# EN:   -> Resources is null in handleBindApplication -> NPE at start (crash loop).
#   同一现象在 HideNavBar 模块的 system/app 应用上也存在（HTK 等），属于本机环境限制，不是模块 bug。
# EN:   The same phenomenon exists for system/app apps of the HideNavBar module (HTK etc.), it is a limit of this device's environment, not a module bug.
# 因此 DolbyUI 改为：装在 /data/app（普通应用），开机若缺失/失效就自愈重装。
# EN: Therefore DolbyUI is: installed in /data/app (normal app), self-healed/reinstalled at boot if missing/invalid.
# --- v4cand2：provider 就绪门 ---------------------------------------------------
# EN: --- v4cand2: provider readiness gate ---------------------------------------------------
# 实测根因（V313）：UI 首次建库(prePopulate)时 dax provider 还不能回答 supported_profiles，
# EN: Measured root cause (V313): when the UI first builds its db (prePopulate) the dax provider cannot yet answer supported_profiles,
# UI 抛未捕获异常崩溃，库被写成半残（只有 voice 一行）且"已初始化"标记已落盘，之后不再重建。
# EN: the UI throws an uncaught exception and crashes, the db is left half-broken (only the voice row) and the "initialized" flag is already on disk so it never rebuilds.
# 所以：安装/拉起 UI 之前，先等 provider 能回答（>=1 档）。最多等 90 秒；超时仍继续（行为同旧版，只记日志）。
# EN: So: before installing/starting the UI, first wait until the provider can answer (>=1 level). Wait at most 90 seconds; on timeout still continue (same as the old version, log only).
ui_wait_provider() {
  _pi=0
  while [ $_pi -lt 45 ]; do
    _pn=$(content query --uri content://com.dolby.daxservice.dolbyprovider/3/supported_profiles </dev/null 2>/dev/null | grep -c 'dolby_profile=')
    if [ "${_pn:-0}" -ge 1 ] 2>/dev/null; then
      log "  provider 就绪：supported_profiles=${_pn} 行（等待 $((_pi*2)) 秒）"; return 0
    fi
    sleep 2; _pi=$((_pi+1))
  done
  log "  !! provider 90 秒内未就绪，仍继续安装 UI（首次建库可能不完整，可用设置→清除 UI 数据重建）"
  return 1
}

sleep 3
UI_PKG=com.motorola.dolby.dolbyui
UIA=$MODDIR/apk/dolbyui.apk
ui_path=$(pm </dev/null path $UI_PKG 2>/dev/null | head -1 | sed 's/^package://')
if [ -n "$ui_path" ] && [ ! -f "$ui_path" ]; then
  # 记录在案但文件已不存在（例如旧版内置到 /system/app 后该目录失效）→ 先摘掉坏记录
  # EN: recorded but the file no longer exists (e.g. the old system/app dir became invalid) -> remove the bad record first
  log "  DolbyUI 记录指向不存在的 $ui_path，先卸载用户记录"
  pm </dev/null uninstall --user 0 $UI_PKG >/dev/null 2>&1
  sleep 1
  ui_path=""
fi
if [ -z "$ui_path" ]; then
  log "  DolbyUI 未安装，自愈安装（$UIA）"
  if [ -f "$UIA" ]; then
    ui_wait_provider
    cp -f "$UIA" /data/local/tmp/.dolbyui.apk 2>/dev/null
    chmod 644 /data/local/tmp/.dolbyui.apk 2>/dev/null
    # ★ S268：/data/adb/modules 下的 APK 是 adb_data_file，system_server 读不了，
    # EN: * S268: an APK under /data/adb/modules is adb_data_file, system_server cannot read it,
    #   pm install 会报 "System server has no access to read file context"。
    # EN:   pm install reports "System server has no access to read file context".
    #   复制到 /data/local/tmp 后仍要打 apk_data_file 标签才能真正装进去（实测必需）。
    # EN:   Even copied to /data/local/tmp it still needs the apk_data_file label to really install (measured, required).
    chcon u:object_r:apk_data_file:s0 /data/local/tmp/.dolbyui.apk 2>/dev/null
    out=$(pm </dev/null install -r /data/local/tmp/.dolbyui.apk 2>&1 | tail -1)
    log "    pm install → $out"
    rm -f /data/local/tmp/.dolbyui.apk
    log "    安装后路径: $(pm path $UI_PKG 2>/dev/null | head -1)"
  else
    log "    !! 找不到 $UIA"
  fi
else
  log "  DolbyUI 已安装: $ui_path"
fi

# ============================================================================
# S163 兜底：/vendor/etc/dolby 必须是 0755（HAL 以 media:audio 运行）
# EN: S163 fallback: /vendor/etc/dolby must be 0755 (the HAL runs as media:audio)
# post-fs-data 阶段 /vendor 可能还没挂好，那里 bind 会 ENOENT；这里 /vendor 一定在。
# EN: In the post-fs-data stage /vendor may not be mounted yet, bind there gives ENOENT; here /vendor is definitely present.
# 目录若仍是 0770，就从 init 的 mount namespace 把模块那份 bind 上去。
# EN: If the dir is still 0770, bind the module's copy on top from init's mount namespace.
# ============================================================================
dolby_etc_perm_init() { nsenter -t 1 -m -- stat -c %a /vendor/etc/dolby 2>/dev/null; }
ensure_vendor_dolby_late() {
  SRC=$MODDIR/system/vendor/etc/dolby
  DST=/vendor/etc/dolby
  # ★ S189：SRC 不存在就直接 return 会被误认为“已就绪”。这里必须区分两种情况：
  # EN: * S189: returning directly when SRC does not exist would be mistaken for "already ready". Two cases must be distinguished here:
  #   a) /vendor/etc/dolby 已经由 KSU 挂载好（模块里放了该目录）→ 什么都不用做
  # EN:   a) /vendor/etc/dolby is already mounted by KSU (the module ships that dir) -> nothing to do
  #   b) 两边都没有 → DsContextManager::init 的 stat 必然失败 → profiles=0 → 声音很小
  # EN:   b) neither side exists -> DsContextManager::init's stat necessarily fails -> profiles=0 -> sound is very quiet
  if [ ! -d "$SRC" ]; then
    if [ -f "$DST/dax-default.xml" ]; then
      log "  vendor/etc/dolby 已由模块挂载（dax-default.xml $(stat -c %s "$DST/dax-default.xml" 2>/dev/null) 字节）"
    else
      log "  !! 模块内缺 system/vendor/etc/dolby/ 且 /vendor 也没有 →"
      log "  !!   DsContextManager::init 的 stat 会失败（profiles=0，参数吃默认值）"
    fi
    return 0
  fi
  chmod 755 "$SRC" 2>/dev/null
  chmod 644 "$SRC"/* 2>/dev/null
  cur=$(dolby_etc_perm_init)
  case "$cur" in
    755|750) log "  vendor/etc/dolby 权限=$cur（HAL 可读 dax-default.xml）"; return 0 ;;
  esac
  mount --bind "$SRC" "$DST" 2>/dev/null
  cur=$(dolby_etc_perm_init)
  case "$cur" in
    755|750) ;;
    *) nsenter -t 1 -m -- mount --bind "$SRC" "$DST" 2>/dev/null; cur=$(dolby_etc_perm_init) ;;
  esac
  case "$cur" in
    755|750) log "  已 bind $SRC -> $DST（init ns 权限 $cur）" ;;
    *)       log "  !! bind $DST 失败（权限=$cur）→ DsContext 建不起来，声音会偏小" ;;
  esac
}
ensure_vendor_dolby_late

# ============================================================================
# S176：重建 provider 的 supported_profiles.txt（UI 功能依赖它）
# EN: S176: rebuild the provider's supported_profiles.txt (UI features depend on it)
# 现象：DolbyUI 只剩「开启 + 扬声器」两行，没有模式/EQ 等
# EN: Symptom: DolbyUI only has the "on + speaker" two rows left, no modes/EQ etc.
# 原因：provider 查询失败并打印
# EN: Cause: the provider query fails and prints
#   "unable to get profiles supported at audio tuning file
#    (missing .../com.dolby.daxservice.dolbyprovider/files/supported_profiles.txt)"
# 该文件是 provider 的缓存，重装 APK 后会被清空。
# EN: This file is the provider's cache, cleared after reinstalling the APK.
# 这里从 /vendor/etc/dolby/dax-default.xml 的 <profile id=".." name=".."> 重建，
# EN: Here it is rebuilt from <profile id=".." name=".."> in /vendor/etc/dolby/dax-default.xml,
# 格式为逗号分隔的 profile 名字。
# EN: format is comma separated profile names.
# ============================================================================
ensure_supported_profiles() {
  _D=/storage/emulated/0/Android/data/com.dolby.daxservice.dolbyprovider/files
  _F=$_D/supported_profiles.txt
  [ -d "$_D" ] || return 0
  [ -s "$_F" ] && return 0
  _names=$(grep -oE '<profile id="[0-9]+" name="[^"]*"' /vendor/etc/dolby/dax-default.xml 2>/dev/null \
           | sed 's/.*name="//; s/"$//' | paste -sd' ' - 2>/dev/null)
  [ -n "$_names" ] || _names="Dynamic Music Movie Custom Game"
  printf '%s' "$_names" > "$_F" 2>/dev/null || return 0
  _owner=$(stat -c %u:%g "$_D" 2>/dev/null)
  [ -n "$_owner" ] && chown "$_owner" "$_F" 2>/dev/null
  chmod 660 "$_F" 2>/dev/null
  log "  supported_profiles.txt 已重建: $_names"
}
ensure_supported_profiles

# ============================================================================
# S188：引擎库运行时核对（挪到 service.sh 的原因见 post-fs-data.sh 的 S186 注释）
# EN: S188: runtime check of the engine lib (why moved to service.sh: see the S186 comment in post-fs-data.sh)
#
# post-fs-data 阶段 KernelSU 还没建立模块挂载，那时看 /vendor/lib64/libswdap.so
# EN: At the post-fs-data stage KernelSU has not set up module mounts yet, looking at /vendor/lib64/libswdap.so then
# 必然「不存在」，于是日志会写「引擎不可用（透传）」——实测是误报，
# EN: necessarily says "absent", so the log writes "engine unavailable (passthrough)" — measured, a false alarm,
# 真实情况是 HAL 里三个库全在、dsp=1。这里在挂载完成、HAL 重启之后才核对。
# EN: in reality all three libs are in the HAL and dsp=1. Here it is checked after mounts are done and the HAL has restarted.
#
# 判据与 libdlbdap_aidl.so 里的 engineLibTrusted 一致：
# EN: Criterion matches engineLibTrusted in libdlbdap_aidl.so:
#   size = 1405056，FNV-1a64 = 0x2FFA21427946C8B7
# EN:   size = 1405056, FNV-1a64 = 0x2FFA21427946C8B7
# 只在 size 上做快速核对（FNV 在 C++ 侧已经算过一遍），避免 shell 里慢速逐字节哈希。
# EN: Only a quick size check here (FNV has already been computed once on the C++ side), avoiding slow byte-by-byte hashing in shell.
# ============================================================================
check_engine_runtime() {
  _SW=/vendor/lib64/libswdap.so
  if [ ! -e "$_SW" ]; then
    log "  [S188] !! /vendor/lib64/libswdap.so 仍然不存在 → 引擎不可用（透传）"
    return 1
  fi
  _sz=$(stat -c %s "$_SW" 2>/dev/null)
  if [ "$_sz" = "1405056" ]; then
    log "  [S188] 引擎库就位 size=$_sz → 硬编码偏移有效，Dolby 效果可用"
  else
    log "  [S188] !! /vendor/lib64/libswdap.so size=$_sz ≠ 1405056"
    log "  [S188] !! → 指纹闸会拒绝，降级透传（声音正常、无 Dolby 效果，不崩）"
  fi
  # 顺便确认 HAL 真的把它加载了。
  # EN: Also confirm the HAL really loaded it.
  # ★ 实测更正（v3.8.2 起的多次验证）：开机后 HAL 就已映射 libswdap.so /
  # EN: * measured correction (verified many times since v3.8.2): right after boot the HAL already maps libswdap.so /
  #   libdlbdsservice.so / libdlbdap_aidl.so 三个库，所以这里 3/3 是正常值。
  # EN:   libdlbdsservice.so / libdlbdap_aidl.so all three libs, so 3/3 here is the normal value.
  #   旧说法"播放时才由 dlopen 加载"不成立。库文件在不在（上面 stat 已确认）仍是
  # EN:   The old claim "loaded by dlopen only at playback" is false. Whether the lib files exist (confirmed by stat above) is still
  #   主要判据，maps 只当"当前是否已加载"的参考；少于 3 个先用 dolby_selfcheck.sh 查看。
  # EN:   the main criterion; maps is only a reference for "is it loaded right now"; if fewer than 3 first run dolby_selfcheck.sh.
  _pid=$(find_hal_pid)
  if [ -n "$_pid" ]; then
    _n=0
    for _l in libswdap.so libdlbdsservice.so libdlbdap_aidl.so; do
      grep -q "$_l" /proc/$_pid/maps 2>/dev/null && _n=$((_n+1))
    done
    if [ "$_n" = 3 ]; then
      log "  [S188] HAL(pid=$_pid) 已加载 Dolby 库 3/3（swdap / dssv / dlbdap_aidl）"
    else
      log "  [S188] HAL(pid=$_pid) 当前映射 $_n/3 个 Dolby 库（实测正常应为 3/3，"
      log "  [S188]        少于 3 个请运行 dolby_selfcheck.sh 查看；库文件已就位时先不判失败）"
    fi
  else
    log "  [S188] !! 音频 HAL 进程未找到/未运行"
  fi
  return 0
}
check_engine_runtime


# [stage3] S-EQK start_eqkeep 已移除
# EN: [stage3] S-EQK start_eqkeep has been removed


# [stage3] S207 dolby_warmup 已移除
# EN: [stage3] S207 dolby_warmup has been removed


# ---- pending_apk：安装期 pm 不可用（recovery/早期刷入）时，开机后补装 ----
# EN: ---- pending_apk: when pm is unavailable at install time (recovery/early flash), install after boot ----
if [ -f "$MODDIR/pending_apk" ]; then
  (
    i=0
    while [ "$(getprop sys.boot_completed 2>/dev/null)" != "1" ] && [ $i -lt 150 ]; do sleep 2; i=$((i+1)); done
    sleep 5
    L=/data/local/tmp/dolby_pending_apk.log
    # ★ S268：同样需要复制到 /data/local/tmp + apk_data_file 标签，否则 SELinux 拒绝
    # EN: * S268: also needs copying to /data/local/tmp + the apk_data_file label, otherwise SELinux denies it
    if [ -f "$MODDIR/apk/dolbyprovider.apk" ]; then
        cp -f "$MODDIR/apk/dolbyprovider.apk" /data/local/tmp/.dp.apk 2>/dev/null
        chmod 644 /data/local/tmp/.dp.apk 2>/dev/null
        chcon u:object_r:apk_data_file:s0 /data/local/tmp/.dp.apk 2>/dev/null
        pm </dev/null install -r /data/local/tmp/.dp.apk >> "$L" 2>&1
        rm -f /data/local/tmp/.dp.apk
    fi
    if [ -f "$MODDIR/apk/dolbyui.apk" ]; then
        ui_wait_provider
        cp -f "$MODDIR/apk/dolbyui.apk" /data/local/tmp/.du.apk 2>/dev/null
        chmod 644 /data/local/tmp/.du.apk 2>/dev/null
        chcon u:object_r:apk_data_file:s0 /data/local/tmp/.du.apk 2>/dev/null
        pm </dev/null install -r /data/local/tmp/.du.apk >> "$L" 2>&1
        rm -f /data/local/tmp/.du.apk
    fi
    rm -f "$MODDIR/pending_apk"
  ) &
fi

# ---- uid 变化修正（UI 重装后 uid 会变，属主不对会导致「细项消失」）----
# EN: ---- uid change fix (uid changes after UI reinstall, wrong owner makes "detail items disappear") ----
[ -f "$MODDIR/fix_uid.sh" ] && sh "$MODDIR/fix_uid.sh" >/dev/null 2>&1

# ===== 开机不再无条件重启 HAL =====
# EN: ===== no longer unconditionally restarting the HAL at boot =====
# v3.7.1 时期这里固定重启一次 HAL，用来绕开「audio_effects.xml 没被挂载 → effect 不挂到 output」。
# EN: Around v3.7.1 it restarted the HAL once at a fixed point here, to work around "audio_effects.xml not mounted -> effect not attached to output".
# 该根因已由 S271 修好（regen_aef 传参导致 system/system/etc 错位），
# EN: That root cause is fixed by S271 (regen_aef argument caused the system/system/etc mismatch),
# 且 S267/S270/S272（HAL 重启后重建 dolbyd）是在解决它自己制造的问题：
# EN: and S267/S270/S272 (rebuilding dolbyd after a HAL restart) were solving problems it created itself:
# HAL 重启会让 dolbyd 的 effect 句柄失效，于是又要重启 dolbyd，而重启时机又难把握。
# EN: a HAL restart invalidates dolbyd's effect handle, so dolbyd has to be restarted too, and the restart timing is hard to get right.
# the reviewer v91 建议整串删除，已删。现在让 dolbyd 由看护脚本按需重试。
# EN: the reviewer v91 suggested deleting the whole chain, done. Now dolbyd is retried on demand by the watchdog script.

# ★★★ S269（Android 17 关键）：运行期强制 bind mount audio_effects.xml ★★★
# EN: *** S269 (Android 17 critical): force bind mount audio_effects.xml at runtime ***
#   原因：hybrid_mount 的 overlay 是按目录抢占的。Harmony_Samsung 的
# EN:   Reason: hybrid_mount's overlay grabs by directory. Harmony_Samsung's
#     system/etc  →  /etc (→ /system/etc)
#   已经把整个 /system/etc 占成了 overlay 层，Dolby 模块里
# EN:   has already taken the whole /system/etc as an overlay layer, the Dolby module's
#     system/system/etc/audio_effects.xml
#   根本挂不上去（实测系统里一直是原版 7544B，dlbdap=0）。
# EN:   cannot be mounted at all (measured: the system keeps the stock 7544B, dlbdap=0).
#   后果：AudioFlinger 不知道有 DAP，dolbyd 建的 effect 不会挂到任何 output
# EN:   Consequence: AudioFlinger does not know DAP, the effect created by dolbyd is attached to no output
#     （dumpsys 里可见 9d4921da 存在，但不在 Output thread 的 Effect Chains 里），
# EN:     (dumpsys shows 9d4921da exists, but not in the Output thread's Effect Chains),
#     表现为 state=2 / cyc=0 / blk=0 / 0 条 hb。
# EN:     showing state=2 / cyc=0 / blk=0 / 0 hb lines.
#   解决：运行期直接 bind mount 覆盖（现在只在路径又出问题时才触发，正常是跳过）。
# EN:   Fix: bind mount directly at runtime (now triggered only when the path goes wrong again, normally skipped).
_AEF_SRC=$MODDIR/system/etc/audio_effects.xml
_AEF_DST=/system/etc/audio_effects.xml
if [ -s "$_AEF_SRC" ]; then
    if grep -q 'dlbdap' "$_AEF_DST" 2>/dev/null; then
        log "  [S269] audio_effects.xml 已含 dlbdap，无需 bind mount"
    else
        chcon u:object_r:system_file:s0 "$_AEF_SRC" 2>/dev/null
        _k=0
        while [ $_k -lt 5 ]; do
            nsenter -t 1 -m -- mount -o bind "$_AEF_SRC" "$_AEF_DST" 2>/dev/null \
                || mount -o bind "$_AEF_SRC" "$_AEF_DST" 2>/dev/null
            grep -q 'dlbdap' "$_AEF_DST" 2>/dev/null && break
            sleep 1; _k=$((_k+1))
        done
        if grep -q 'dlbdap' "$_AEF_DST" 2>/dev/null; then
            log "  [S269] ✔ bind mount audio_effects.xml 成功（$(stat -c %s "$_AEF_DST" 2>/dev/null) B）"
        else
            log "  [S269] !! bind mount 失败，DAP 不会挂到 output"
        fi
    fi
fi

# ---- 启动健康检查（the reviewer F：60 秒后判定，健康才写 boot_ok）----
# EN: ---- boot health check (the reviewer F: decide after 60 seconds, write boot_ok only when healthy) ----
[ -f "$MODDIR/health_check.sh" ] && setsid sh "$MODDIR/health_check.sh" >/dev/null 2>&1 &

# ---- 阶段 B：更新包幂等安装（the reviewer V113 §2）----
# EN: ---- phase B: idempotent install of update packages (the reviewer V113 section 2) ----
[ -f "$MODDIR/dolby_install.sh" ] && setsid sh "$MODDIR/dolby_install.sh" >/dev/null 2>&1 &

# ---- v3.9.6：检测「杜比应用看不到模块文件」(KernelSU 卸载模块) 与 UI mono 竞态；只检测/提示，不改任何 KSU 设置 ----
# EN: ---- v3.9.6: detect "Dolby app cannot see module files" (KernelSU uninstalled the module) and UI mono race; detect/notify only, change no KSU setting ----
[ -f "$MODDIR/umount_check.sh" ] && setsid sh "$MODDIR/umount_check.sh" >/dev/null 2>&1 &

# ---- v3.9.9：杜比效果失效守护（先发 audio_server_restarted 广播，无效再重启 daxservice；有冷却与次数上限）----
# EN: ---- v3.9.9: guard for a lost Dolby effect (first send the audio_server_restarted broadcast, then restart daxservice if that fails; with cooldown and count cap) ----
# 旧 pid 文件可能跨开机残留（pid 被别的进程复用）；新守护自己会校验 cmdline，这里再清一次作双保险
# EN: a stale pid file can survive a reboot (pid reused by another process); the new guard verifies cmdline itself, this extra rm is belt-and-braces
rm -f "$MODDIR/run/guard.pid" 2>/dev/null
[ -f "$MODDIR/dolby_guard.sh" ] && setsid sh "$MODDIR/dolby_guard.sh" >/dev/null 2>&1 &

# ---- v3.9.8 隔离模式：让位 ROM 的 DMS 服务；屏蔽系统自带杜比应用（开机后 pm 可用时重试，幂等）----
# EN: ---- v3.9.8 isolation mode: yield to the ROM's DMS service; block the built-in Dolby app (retry after boot when pm is available, idempotent) ----
if [ -f "$MODDIR/iso_mode" ]; then
  MODDIR="$MODDIR" sh "$MODDIR/iso_dms.sh" --stop >/dev/null 2>&1
  ( MODDIR="$MODDIR" sh "$MODDIR/iso_takeover.sh" --apply ) >/dev/null 2>&1 &
fi

# ---- v3.9.8 CAND7：开机后保证 daxservice 在运行（真机：persistent 开机拉起未发生；手动 am start-service 实测可用）----
# EN: ---- v3.9.8 CAND7: ensure daxservice is running after boot (real device: persistent start at boot did not happen; manual am start-service measured to work) ----
if [ -f "$MODDIR/iso_mode" ]; then
  (
    _L="$MODDIR/ensure_dax.log"
    _dax_up() { pidof com.dolby.daxservice >/dev/null 2>&1 || ps -A 2>/dev/null | grep -q 'com.dolby.daxservice$'; }
    _n=0
    while [ "$(getprop sys.boot_completed)" != "1" ] && [ $_n -lt 150 ]; do sleep 2; _n=$((_n+1)); done
    sleep 20
    _t=0
    while [ $_t -lt 60 ]; do   # v3.9.8 FINAL3：真机开机后约 90 秒内 am/pm 报 Failed transaction，窗口放宽到约 10 分钟
    # EN: v3.9.8 FINAL3: about 90 seconds after boot am/pm report Failed transaction, window widened to about 10 minutes
      if _dax_up; then
        echo "$(date '+%m-%d %H:%M:%S') daxservice 已在运行（第 $_t 次检查）" >> "$_L"
        break
      fi
      echo "$(date '+%m-%d %H:%M:%S') daxservice 未运行 → am start-service（第 $_t 次）uptime=$(cut -d' ' -f1 /proc/uptime) ce0=$(getprop sys.user.0.ce_available) boot=$(getprop sys.boot_completed) actsvc=[$(service check activity 2>&1 | head -1)]" >> "$_L"
      am </dev/null start-service -n com.dolby.daxservice/com.dolby.daxservice.DaxService >> "$_L" 2>&1
      _dax_up || am </dev/null start-service -a com.dolby.daxuser.DaxService -n com.dolby.daxservice/.DaxService >> "$_L" 2>&1
      sleep 10
      _t=$((_t+1))
    done
    if _dax_up; then echo "$(date '+%m-%d %H:%M:%S') 结束：daxservice 在运行" >> "$_L"; else echo "$(date '+%m-%d %H:%M:%S') 结束：daxservice 仍未运行" >> "$_L"; fi
  ) >/dev/null 2>&1 &
fi

# ---- v3.9.8 CAND8：DAP 输入队列卡死自愈看门狗（C10/C11 实测：杀 daxservice 让 DAP 在播放中重建可解除）----
# EN: ---- v3.9.8 CAND8: DAP input queue stuck self-heal watchdog (C10/C11 measured: killing daxservice lets DAP rebuild during playback to clear it) ----
if [ -f "$MODDIR/iso_mode" ] && [ -f "$MODDIR/iso_wedge.sh" ]; then
  ( MODDIR="$MODDIR" setsid sh "$MODDIR/iso_wedge.sh" >/dev/null 2>&1 & )
fi
