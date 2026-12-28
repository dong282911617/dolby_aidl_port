# Dolby DAP AIDL (GPro) A15–A18 通刷版 v2.6

## 这是什么

把 Moto G Pro 的 Dolby（DS1 引擎）搬到本机运行，不走 HIDL 跨进程通信：
dolbyd 在音频 HAL 进程内构造原厂 `Dms` 对象（dmhook 按符号名打 PLT 槽，
配方按 v1.62 原厂库 `bec4099e` 逆向），参数仍由原厂 `libdlbdsservice` 管理。

```
Moto DolbyUI(priv-app) → stub provider(用户应用) → socket @dolbyd
   → dolbyd(app_process) → AIDL audio effect(session 0) → audiohalservice
```

## 刷入

1. 刷本 zip，重启。
2. 安装期会依次做：门禁 → 补库 → 合并 audio_effects.xml（现场生成）→ 装 provider。
3. 门禁判 SKIP 的条件：SDK ≥ 38、`/dev/hwbinder` 不存在、HAL 不是 64 位、找不到 HAL。
   SKIP 时零改动（不落地文件、不装 APK、不启 dolbyd），只写 `SKIPPED_REASON`。

## 常用命令（root 下）

```sh
M=/data/adb/modules/dolby_aidl_port

sh $M/dap                  # 看五档当前参数
sh $M/vmb.sh 88 2          # 音乐档响度改 88（96 原厂，越小越安静）
sh $M/peak.sh 224          # 削波阈值（256 原厂）
sh $M/srb.sh 48 2          # 环绕增强（原厂 p0=96 p1=96 p2=0 p3=48 p4=96）
sh $M/vlout.sh -352 2      # 响度目标（-320 原厂，越负越安静）
killall audiohalservice.qti   # 改完必须执行，等 10 秒
```

**重要**：系统媒体音量不要低于 40%。太低时 DVLE 会把弱信号硬推到满量程，
听感变成"大声但发闷/沙沙"——那不是故障，是响度补偿的正常行为。

## 自检

```sh
sh $M/content_selftest.sh        # 只读：provider 能否应答
sh $M/content_selftest.sh --rw   # 读写：写 0/1 再读回（会短暂断音）
sh $M/dolby-selftest.sh          # 17 项完整自检
```

## 排障

| 现象 | 先查 |
|---|---|
| 没增益 | `pidof dolbyd`、`content query …/3/status`、`/data/vendor/dolby/events.log` |
| UI 细项消失 | `sh $M/fix_uid.sh`（修 uid + 建数据目录），看 `/data/local/tmp/dolby_fixuid.log` |
| 声音发闷/沙沙 | 系统媒体音量是否 < 40%；`dap` 看 vlout/peak 是否被改小 |
| CPU 占用高 | `ps -A -o pid,args \| grep -c ' tr '`（应为 0；旧版脚本会产生野 tr） |
| 反复重建 | `tail -20 /data/vendor/dolby/events.log`，看是 MQ 还是 AS/HAL 变更 |

## 关键文件

```
dolbyd.sh          看护（单实例 mkdir 锁 + starttime 比较 + MQ 只记日志）
eqkeep.sh          EQ 持久化看护（把 GEQ 曲线存盘，effect 重建后写回）
dolbyd.dex         dolbyd 本体（含 DolbyState 状态持久化）
dbset              静态 sqlite3 CLI（用于改参数库）
hal_gate.sh        安装期门禁（三态 GATE=APPLY/SKIP）
customize.sh       安装期：门禁 → 补库 → 合并 xml → 装 APK
aef_merge.sh       audio_effects.xml 标记式幂等合并
aef_pristine/      原厂 audio_effects 快照（合并源；避免读到模块自身 overlay）
fix_uid.sh         开机修 App 数据目录属主（uid 会变）
make_zip.sh        出包校验（含「不许带 audio_effects 配置」的反向检查）
backup/            原厂库备份（bec4099e）与补丁库备份（ba0a73）
```

## EQ 为什么不保存（v2.7 已定位）

实测链路：UI 拖动 → provider → dolbyd → `AudioEffect SET_PARAM(0x6e)` → 原厂 DAP。
SET 成功（HAL `status=0`），也读得回来（`getGeqBandGains` 返回刚设的值），
但 `dax_sqlite3.db` 的 `geq_presets.geq_gain` 恒为全 0（SET 前后 DB mtime 不变）。

真正让曲线"跳回去"的是 UI 自己：**DolbyUI 每次冷启动会把它记住的预设曲线推给 effect**
（实测：杀掉 UI 再启动，effect 从 `160,176,192,…` 变成出厂预设 0 的 `160,192,192,…`），
而用户拖出来的手动曲线在 UI 的 Room 库里从没被标记为已选
（`/data/data/com.motorola.dolby.dolbyui/databases/dolby.db` 的 `geq_presets.selected`
对 music 全为 0、presetId=4 的 gains 全 0），于是下次启动又被预设覆盖。

注意：这个目录要用 `/proc/1/root/data/data/...` 看，root 直接 `ls /data/data` 看到的是
一层 tmpfs 空壳（Android 的应用数据隔离），不要据此判断"数据被删了"。

`eqkeep.sh` 的兜底：把 UI pid 也算进"重建"判据，UI/引擎重启后等 12 秒再把存档曲线写回。
实测有效（重启后 +20s，effect 回到用户曲线）。根治要改 UI 的保存/选中逻辑（需改 APK smali）。

```sh
sh $M/eqkeep.sh --dump      # 看存档
sh $M/eqkeep.sh --forget    # 清存档（清掉后再也不会回填）
tail -20 /data/vendor/dolby/eqkeep.log
```

注意：全 0 的曲线不会被存盘，所以「用户手动把 EQ 拉平」不会覆盖存档，重建后会回到旧曲线；
若确认要拉平，先 `--forget`。

## 安装期 audio_effects 源（v2.7 修正）

旧逻辑直接读 `/vendor/etc/audio_effects.xml`，但升级安装时 `/vendor` 已被 KSU tmpfs
覆盖成「上一版模块自己写的文件」→ 等于自我合并，`aef_src.*.sha` 的基准被污染
（原厂 `91d0382c…` 被记成 `c3c9a3ce…`）。

现改为优先用包内 `aef_pristine/vendor/etc/...` 原厂快照作源，并保留 `AEF_ROOT` 测试开关。
自测：APPLY 路径合并 2 个文件、base 哈希 == 原厂哈希；空源 → merged=0 → SKIP（矩阵 6）。

## 已知问题

- **SYMBOLIC 补丁效果未证实**：A/B 里原版库（c04b8e93）根本建不出 effect，
  对照不成立；只能靠长期观察 tombstone 是否新增。
- **UI 数据目录会被反复删除**：`fix_uid.sh` 每次开机补，但根因未定
  （怀疑 priv-app 与 /data/app 双份导致 PMS 清理）。
- **HAL 偶发崩溃**：`IEffect_onTransact` 里 `AIBinder_getUserData` 读到失效 token
  （fault addr 0x18），三次记录（05:47 / 09:03 / 13:35），根因未定。

## 回滚

```sh
# 恢复原厂库
cp -f $M/backup/libdlbdap_aidl.so.orig_bec $M/system/vendor/lib64/soundfx/libdlbdap_aidl.so
# 彻底卸载
ksud module uninstall dolby_aidl_port
```

## 版本

```
v2.7  2026-12-03  eqkeep.sh（EQ 持久化看护）、aef 合并源改用 aef_pristine 原厂快照
                  （修自我合并 / aef_src 基准污染）、矩阵 6 复测通过
v2.6  2026-12-03  安装期现场生成 audio_effects（zip 不再带 xml）、MQ 降级为只记日志、
                  fix_uid 覆盖 user_de、dolbyd.sh 去掉全部 tr（野 tr 占 CPU 根治）、
                  AEF_ROOT 测试开关、post-fs-data 二次保险
v2.5  安装期门禁三态 + provider sha256 对比
v1.62 原厂基线（repack 参考）
```

## 2026-12-10 收尾补充（the reviewer V144）

### 必须遵守
1. **不得同时启用多个 Dolby 模块**。多个 `dolby_*` 模块同时启用会互相覆盖
   `audio_effects.xml` / `audio_effects_config.xml`；若其中某个模块的文件 SELinux 标签是
   `adb_data_file`（实测 `dolby_aidl_new` 就是），audiohalservice 读不到配置会**崩溃循环**，
   系统卡在开机第二屏、`boot_completed` 不置位。只允许启用 `dolby_aidl_port` 一个。
2. **退出 KSU 安全模式时不要批量删 `disable`**。安全模式会给所有模块写 `disable`，
   批量删除会让多个 Dolby 模块同时启用（见上一条）。应按模块**逐级恢复**并每次观察开机：
   先 `hybrid_mount` 与日常模块 → 观察；再 Zygisk 系 → 观察；最后才 `dolby_aidl_port`。

### uninstall.sh（v3.8.1 修复）
- 原缺陷：KSU 在 **post-fs-data 阶段**处理“待删除”模块时会同步执行 `uninstall.sh`；
  旧脚本在 `pm` 不可用时循环等 `sys.boot_completed=1` 最多 120 秒，而 zygote 要等
  post-fs-data 结束才启动 → **两边互相等待 → 卡 hello moto**。
- 修复：开机未完成时**绝不等待**，把收尾工作拷到 `/data/adb/dolby_uninstall_pending/`
  并写一次性 `/data/adb/service.d/zz_dolby_uninstall_finish.sh`（开机完成后后台执行、自删），
  本脚本立刻 `exit 0`。运行时卸载流程不变。
- 已知副作用：`uninstall.sh` 会 `resetprop -p --delete` 删除 7 个属性，其中包括
  `persist.vendor.audio_fx.current`、`ro.dolby.mod_uuid`（重装后由 post-fs-data/system.prop 重新设置）。

### A18 待测
`libhidlbdlb.so` 需要 `libbase / libvndksupport / libutils / libcutils / liblog / libc++`；
A15–A17 可见，**A18 实机未验证**。

### 补丁记录（2026-12-10，重新补写：模块曾从 16:14 备份恢复，此前追加内容丢失）

- 线上 `libdlbdap_aidl.so` 的**源码因 2026-12-07 刷机丢失**；此后按“补丁 so + md5 闸门”维护，不再用源码树重编。
- 补丁位置：`file offset 0x13b550`（vaddr `0x13f550`）
  ```
  原： cmp  x4, x7            ; csel x8, x4, x7, lo    ← need = min(avail, mInputSamples)
  新： mov  x8, x4            ; nop                     ← need = avail（按 AF 实际写入量）
  ```
  原因：`mInputSamples` 是 open() 时按 960 帧定型；policy 迁移到 1920 帧线程后 AF 每周期写 3840
  样本，旧代码只读 1920 → 回执不一致 → AF 判链失败 → “开机无增益 / 必须 kill 才有 / 总开关变灰”。
- 两份 so（均在 `/sdcard/Documents/`）：
  | 版本 | 文件 | md5 | 大小 |
  |---|---|---|---|
  | 线上原版 | `libdlbdap_aidl.online_5d00984d.so` | `5d00984d7983458109f20ae950dbfc29` | 3 259 456 |
  | 补丁版（主线） | `libdlbdap_aidl.commonfix_a76b0695.so` | `a76b0695d8013aedb612b32091be2a48` | 3 259 456 |
- 可刷包：`dolby_aidl_port_v3.8.1_commonfix_20261210.zip`（主线，含补丁 so + v381 uninstall.sh）；
  `dolby_aidl_port_v3.8.0_A17_asis_20261210.zip`（对照/回滚，含线上 so）。
- 规则：改 so 前先 `md5sum` 确认基线、改完 `cmp -l` 核对字节数与位置、`readelf -d` 的 NEEDED 与
  `nm -D` 入口符号必须与线上一致；存 `/sdcard` 一律 `cp` 后 `md5sum` 对比（FUSE 不支持 setfilecon，
  `mv` 会把目标截成 0 字节）；部署后立刻抓日志。

## v3.9.8（2026-12-21）：隔离模式 + 空闲实例卡死根治

**适用**：Android 15–17 的 AIDL 音效 HAL、**仅 64 位**；实机验证只有 Moto G100（PixelOS 17.2 / Lunaris Dolby）。其它机型/ROM 只保证"装得上、不满足条件就惰性不动"，**增益效果未验证**。

### 隔离模式（ROM 自带杜比，例如 Lunaris）
- 触发：检测到 ROM 自带杜比文件（`/vendor/bin/hw/vendor.dolby.dms.service`、`libdmshal.so` 等）。强制开：`touch /data/adb/gpro/force_iso`；强制关：`force_classic`。
- 行为：库同长度改名（libgpro_*）、数据目录改用 `/data/vendor/gprod`、ROM 的杜比 `dap` 效果与未引用库从 audio_effects 中移除、DMS 服务停止、ROM 自带杜比应用 `pm disable-user`（原状态记录在 `/data/adb/gpro/iso_state.tsv`）。**不写 /vendor，不动 ROM 杜比应用的数据。**
- 卸载：`uninstall.sh` 按记录把 ROM 自带杜比应用恢复到原状态。**【卸载还原：设计如此，仍需实机复核，见下"未测"】**
- 效果库变体：按 vendor 实际 effect-V 版本选 `effect-V4_types-V4` 等变体（通用规则）。错配变体会让 HAL 在 EQ 页面 SIGSEGV（已复现并修复）。

### 空闲实例卡死（根因，S301）
- 现象：开机后第一次播放没有增益，要等看门狗重建约 15 秒才有。
- 根因：效果实例在空闲时按 960 帧创建（`mInputSamples=1920`），播放时 AF 把效果链迁到 1920 帧线程，每周期写 3840 样本；垫片 `doProcess` 按 `min(avail, mInputSamples)` 只读 1920，回执与写入量不符，AF 判链失败不再取输出，输出队列被写满后永远静默返回。
- 修复：`doProcess` 里 `cmp x4,x7 / csel x8,x4,x7,lo` 改为 `mov x8,x4 / nop`（need = avail）。V4 变体文件偏移 `0x142f4c`，V2 变体 `0x1239e4`，V3 变体早已如此（commonfix）。库源码已于 2026-12-07 丢失，只能二进制补丁维护。
- 实测（Moto G100，CAND9）：开机空闲后首次播放 0.2 秒内出增益；`DAP not able to write` 0 次；看门狗未触发；暂停/继续、切场景、GPro 切 EQ 标签均正常，HAL 与 daxservice 进程无重启。
- 兜底：`iso_wedge.sh`（仅隔离模式）监控 `EffectHalAidl` 的 "DAP not able to write" 风暴，≥40 次/3 秒时杀 daxservice 让系统重建；60 秒限流，每次开机最多 5 次。`ensure_dax` 在开机后确认 daxservice 在运行。

### 已知问题 / 限制
- ROM 自带杜比应用（Lunaris）自己的总开关在播放中切换会丢效果，是它自身的 bug，与本模块无关；暂停再播放即可。
- 不要同时启用多个 Dolby 模块。
- 已验证以外的场景（耳机/蓝牙热插拔、44.1kHz、多应用并发、长待机后首次播放）**未测**。
- 非 portov 机型、非 Lunaris ROM 的隔离/接管逻辑只做过伪造 ROM 的负向测试。

### 卸载与还原（隔离模式）
- **推荐做法（立刻还原）**：卸载前，在 KSU 管理器的模块列表里点本模块的**"操作"按钮**（action），它会当场把被屏蔽的系统自带杜比应用（如 Lunaris）还原；看到"已还原"后再卸载并重启。手机正常运行时 pm 可用，几秒钟完成。
- 直接卸载也可以：KSU 管理器里"卸载"后，下次开机由 `uninstall.sh` 收尾，按 `/data/adb/gpro/iso_state.tsv` 记录的原始 enabled 值 `pm enable`（原值 0 则 `pm default-state`）。**但这台机器（PixelOS 17.2）开机后的一段时间里 `pm`/`am` 从脚本调用会持续报 `Failed transaction (2147483646)`，短则数分钟、长则 10 分钟以上，根因未查清**，所以自动还原要等到系统服务可用才成功：卸载当场只试约 30 秒，随后由开机重试脚本最多等约 40 分钟（每次开机，最多 5 次开机）。每次尝试和诊断（uptime、系统服务状态、binder 失败日志）写入 `/data/local/tmp/dolby_iso_restore.log`。
- 还原失败**不会删除记录**；Lunaris 也可在 系统设置→应用 里手动启用。
- 卸载后核对：`dumpsys package <包名> | grep enabled=` 应回到原值；DMS 服务按 ROM 默认回来；`/data/vendor/gprod` 里只留改名的参数库。ROM 自带杜比的数据库 `/data/vendor/dolby/dax_sqlite3.db` 本模块从不写入（Lunaris 被重新启用后会自行升级它，这是正常的）。
- 模块存在期间 Lunaris 被屏蔽、桌面没有它的图标是**设计如此**（隔离模式）；GPro 的界面是 DolbyUI。

### 首次安装后的第一次开机
- 本模块把 daxService / DolbyUI 的更新包设为常驻应用（persistent；原版 1.0.5 重打包不是），所以**之后每次开机 daxservice 由系统自起，不开 UI 就有增益**。
- **全新安装（含卸载后重装）后的第一次开机**：这两个包是开机后才装上的，错过了系统自起的时机，需要你**打开一次 GPro 界面**（或再重启一次），之后恢复自动。实测：开机后从脚本里 `am start-service` 拉起 daxservice 不可靠，不能依赖。
- **不要在系统设置里"清除 DolbyUI 数据"**：Dolby 的 Room 数据库首次重建会闪退一次（GeqPresetDao），再打开一次即可。
- 首次打开 GPro 界面点"允许运行"后，档位会被 Dolby 自己设成 Dynamic（环绕声关，声音偏小）；切到"音乐/电影"并打开环绕声、音量调节器即可明显变响。


### v4 候选（2026-12-22）
仅 V4_types-V4 变体换成 v4 垫片（AELI 标准接口，无 EffectContext/偏移硬编码，静态 libc++，依赖同现役 6 库）；V2/V3 变体仍为旧版。候选包，未发布。


### v4cand2 变更（相对 v4cand1，仅脚本，APK/引擎/变体库一字节未改）
1. 所有 pm/am/cmd 调用加 </dev/null：循环里 `while read … done < /data/adb/…` 时 pm 的 stdin 是 adb_data_file，
   system_server 读取被 SELinux 拒绝 → Failed transaction(2147483646)，这是"卸载后 Lunaris 自动还原从未成功"的根因（V319 实测+avc 证据）。
2. 安装/拉起 DolbyUI 前加"provider 就绪门"（最多等 90 秒）：避免 UI 首次建库时 provider 未就绪导致库半残（开关显示关/无法保存）。

v4final：仅替换 V2/V3 变体为 v4 源码重编版(静态 __ndk1、6 个 NEEDED)；V4 变体与安装脚本和 cand2 字节相同。V2/V3 变体仅构建级验证，未在对应 HAL 版本的机器上实测。
