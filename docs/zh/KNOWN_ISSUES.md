# 已知问题（KNOWN_ISSUES）

版本：v3.9.8-v4final（30822）
验证环境：moto g100（portov）/ LineageOS 23 / Android 17（SDK 37）

---

## ① UI 首次建库偶发重复设备行 → 开关 / EQ 不保存

**现象**：首次装模块后，UI 数据库 `device_settings` / `device_profile_settings`
里出现**重复设备行**，导致档位切换或 EQ 改动退出重进回弹。

**实测**：

| 版本 | UI 库行数 | 是否重复 |
|---|---|---|
| cand2 | 15 行 | **有重复** |
| v4final | 10 行 | 无重复 |

**原因假设**：UI 首次建库时按设备标识插入，同一设备被判定两次。【推断，见 `V323_ISSUE_LUNARIS_NOT_ISOLATED.md`】

**办法**：清除一次「杜比」UI 数据（系统设置 → 应用 → Dolby → 存储 → 清除数据）。

**状态**：未根治；v4final 上 EQ 保存实测正常（见 `TEST_REPORT.md` §3 测试 4）。

证据：`v324/PRE_DOCS/SNAP.txt`、`v324/FINAL_20261224/UIB/`、`V323_ISSUE_LUNARIS_NOT_ISOLATED.md`

---

## ② V2 / V3 变体仅构建级验证

V2（effect-V2_types-V3）、V3（effect-V3_types-V4）只完成构建级检查：

```
NEEDED = 6 ✅
无 NSt3__1 ✅
导出符号 strip 前后一致 ✅
调试节 strip 后 0 ✅
```

**未在对应 HAL 版本的机器上实测**【未验证】。若在非 G100 机型上安装，
安装器可能选到 V2/V3，此时无真机验证背书。

证据：`v327/C327_GEN.txt`、`v327/C328_GATE.txt`、`v324/C330_PACK.txt`

---

## ③ 仅在 G100 验证

除 moto g100（portov）/ LineageOS 23 / Android 17 之外，所有机型【未验证】。
同芯片其他机型同样【未验证】。

---

## ④ daxservice 冷启动后台限制崩溃计数

**实测（2026-12-24 终态快照）**：

```
-- daxservice 崩溃次数(crash buffer)
count=0
```

crash buffer 中 daxservice 相关崩溃计数为 **0**。

**未测**：冷启动窗口（开机后 60 秒内）的崩溃行为未单独计数。

---

## ⑤ 每天 00:04–00:43 的 CheckinSchedulerService 崩溃与本模块无关

ROM 自带组件的每日检查崩溃，出现时间固定在凌晨，与本模块无关。

证据：历史快照中的 crash buffer 记录（`v324/PRE_DOCS/SNAP.txt`）

---

## ⑥ ROM 杜比库 md5 在 Lunaris 重新启用后会变

**现象**：卸载后 Lunaris 被重新启用，ROM 侧 Dolby 库 md5 与安装前不同。

**说明**：这是 Lunaris 启用后的正常现象（其自身会写/替换文件），不是本模块改动。
**模块运行期间是否变**【未验证】（模块运行期间未做过 md5 定时对比）。

证据：`C84_iso_restore.log`、`V322_UNINSTALL_2ND.md`

---

## ⑦ 参照机（原版）无电平日志，增益数值不可比

原版 Dolby 1.0.5 在设计上不输出任何可量化增益数据：

| 探测手段 | 结果 |
|---|---|
| logcat 电平字段 | 零命中 |
| audio_flinger 参数快照 | 仅链路状态，无电平 |
| libdlbvol 音量读数 | 恒 `1.000000`，**非 DAP 增益** |
| ALSA mixer 寄存器 | 无 tinymix/amixer，`/proc/asound` 无 DAP 节点 |
| sysfs/proc 参数节点 | 不存在 |
| DAP endpoint 参数缓存日志 | 仅计数日志，无参数值 |

**结论**：G100 内部 27.8× 之类的数字**不可跨机比较**。只能靠外部录音比较「开−关」差值。

证据：`G75_GAIN_FEASIBILITY.md`、`G75_GAIN_PROBE.sh`

---

## ⑧ listener 库缺失：显示注册 ≠ 实例化

参照机（原版 1.0.5）的 `EffectsConfig` 报 5 个 listener 库找不到，
配置里被厂商写成 `library="removed"`：

```
dlb_music_listener / dlb_ring_listener / dlb_alarm_listener
dlb_system_listener / dlb_notification_listener
```

**G100 侧实测（2026-12-24，`v332_listener_check.sh`）**：

```
配置：/vendor/etc/audio/sku_parrot/audio_effects_config.xml
  <library name="dvl" path="libdlbvolaidl.so"/>
  dlb_music_listener / dlb_ring_listener / dlb_alarm_listener
  / dlb_notification_listener  → library="dvl"

库文件：ROM 自带 /vendor/lib64/soundfx/libdlbvolaidl.so（410,720 B）✅ 存在
本机 EffectsConfig 对 listener 的报错条数 = 0
```

**G100 与参照机不同**：G100 的 4 个 listener 指向 ROM 自带的 `libdlbvolaidl.so`，
库文件存在、加载无报错；参照机上它们被写成 `removed`、库缺失。

**"显示注册 ≠ 实例化"** 是参照机侧的现象：XML 声明了 effect 名字，但对应库不存在，
没有实例被真正创建。G100 侧不适用此现象。

**影响**：只影响「按流类型（音乐/铃声/闹钟/通知/系统）细分的调音」这一层，
**不影响 DAP 主链路**。G100 上档位、环绕声虚拟器、音量调节器实测均有效。

**是否修复**：否。参照机缺的是厂商未提供的 listener 实现；G100 侧本就正常。

证据：`G75_GAIN_FEASIBILITY.md`、`v324/V332_listener.txt`、`v332_listener_check.sh` 输出

---

## ⑨ A/B 录音对比尚未完成

**状态：待补。**

参照机与 G100 的开/关录音对比尚未执行，**不下任何等效结论**。
测试音 `ab_pink_30s.wav` 已生成，流程见 `AB_TOMORROW_CHECKLIST.md`。
若参照机不是 G75，需在结果里注明机型，不套用 G75 的结论。

---

## 其他注意事项

- 必须开机后打开一次 Dolby UI，否则 daxservice 不启动、无效果。
- 不要同时启用多个 Dolby 模块，安装时会检测冲突并 SKIP。
- 卸载需按要求重启两次，收尾完成后生效，见 `INSTALL_UNINSTALL.md`。
- G100 的 CSD（声级剂量）`mEnableCsd=false`，无读数，不影响模块功能。

---

# 2026-12-25 补充（实测更新；上文原行保留不改）

## ⑩ 杜比 UI 偶发「正在加载」、切不了档位（偶发，冷启动恢复，原因未完全定位）

**现象**：打开 Dolby UI 能看到档位列表（默认「智能音效」），但点切换档位/开关时提示
「正在加载」，卡住，切不了。DSP 本身正常（`DolbyDapAidl: hb ... dsp=1 broken=0`）。
日志里 daxservice 的 `DolbyAudioEffectHelper` 连续等约 1 秒后报
`setDolbyProfile() Dolby is not under control`；`DolbyProvider: update(), unable to update
speaker_surround_virtualizer` 是同一原因。

**实测证据（V352 三份快照，2026-12-25）**：

| 快照 | DAP 效果客户端（audio_flinger） | UI |
|---|---|---|
| A 故障态（重启前，17:49） | **只有 1 个：pid 4112，uid 1000，Priority 100，Ctrl yes**；daxservice 无句柄 | ❌「正在加载」 |
| B 冷启动后未开 UI（17:57） | daxservice pid 4139：`Priority 0 Ctrl yes` + `Priority -1 Ctrl no` | — |
| C 开 UI 并切档后（17:59） | 同 B | ✅ 切档/环绕/音量调节器均生效 |

- 该 pid 4112 经 `/proc/4112/cmdline` 确认为 **`org.lunaris.dolby`**
  （`/proc/4112/status`：Name `g.lunaris.dolby`，Uid 1000）。
  该包 `sharedUser=android.uid.system`、`pkgFlags=[SYSTEM HAS_CODE PERSISTENT ...]`、
  `codePath=/system_ext/priv-app/LunarisDolby`，平时 `enabled=3`。
- **排除**：mount namespace / 「卸载模块」开关（UI 与 daxservice 都关过，无效）、
  USB 路由（当时输出是 speaker）、清 UI 数据（无效）、replenish 模块（只做 resetprop）。
- **推断【推测】**：Lunaris 是 system persistent 进程，可能在被 `pm disable-user` 之前
  已被系统拉起并占住了 DAP 效果句柄（uid 1000、Priority 100 抢先），
  使后起的 daxservice 只能拿到只读句柄；重启后 Lunaris 不再占，daxservice 拿到控制权。
  **该因果未最终证实**（复现时未抓到现场；`v353_ctrl_diag.sh` 已备好，等复现时跑）。

**临时办法**：出现时**冷重启手机**（B/C 证明有效）。**不要**再清 UI 数据
（本次清数据后反而进入切不了档的状态）。**不要**杀进程。

**未复现就不算修好**：如实记为「偶发，冷启动恢复，原因未定位」。

---

## ⑪ 引擎输出上限 32764（不是 32767）

压力测试（C1–C6 等）高电平输入时 `pkOut` 在 110 条心跳里 **104 条恰好是 32764**，
从没出现 32767。说明引擎内部有一个输出上限（限幅或饱和，从这个数字分不出），
不是「没削波」。A/B 用的 −20 dBFS 粉红噪声不触顶（pkOut 约 13,234）。
最终表述以 T2 电平扫描为准（见 TEST_REPORT）。

---

## ⑫ 设备行属正常，不是 bug（补充 ①）

Dolby UI 数据库 `device_settings` 里出现过第 3 行：

```
uid | deviceId      | deviceType | currentProfile
3   | 13211_14855   | 67108864   | 2
```

- `67108864 = 0x4000000 = AUDIO_DEVICE_OUT_USB_HEADSET`
- `13211_14855 = 0x339B_0x3A07` = 该 USB 音频设备的 VID/PID
- 即 UI 给一个 **USB 耳机** 建的设备行（A/B 之后用户插过 USB 耳机），**正常**。
- 三次冷启动后稳定 3 行，不再增长。

---

## ⑬ 禁用模块 ≠ 还原 Lunaris

- 在 KSU 管理器里**只点「禁用」不会还原 Lunaris**（`org.lunaris.dolby` 仍是 `enabled=3`）。
- 只有**点模块的「操作」按钮**或**卸载**才会还原（实测：点「操作」→ `enabled=1`）。
- 禁用状态下桌面会看到**两个杜比图标**：Lunaris（系统）与 Moto Dolby UI
  （`/data/app/~~…/com.motorola.dolby.dolbyui…/base.apk`，用户应用，禁用模块不会移除它），
  后者此时无效。卸载才会清理。
- 正确顺序：管理器点「操作」（还原）→ 禁用（或卸载）→ 重启。

---

## ⑭ 本方法不可测 / 未验证项目（补充 ③⑦）

- **≤100 Hz**：手机麦克风 + 30 cm 录音基本录不到（OFF 绝对电平 −42~−57 dB 相对 1 kHz），
  低频厚度对比**本方法不可测**；主观听感记录：G75 低音更厚。
- **USB-C 耳机 / 蓝牙**：均 **未测**（USB 耳机路径待 UI 修好后测）。
- **V2/V3 变体**：仅构建级验证，未在对应 HAL 版本设备上实测。
- **其他机型 / 平台**：全部【未验证】；仅支持 AIDL effect HAL（Android 15+）、仅 arm64-v8a。

---

## ⑮ 游戏（王者荣耀）

见 §⑯ 更正段（2026-12-25 dumpsys 实测）。

---

## ⑩-补（2026-12-25 晚，the tester 补充，待 the reviewer 定夺）

**触发点的时间线更清楚了（不推翻 ⑩，只补充）**：

| 时间 | 事件 |
|---|---|
| ~16:33 | 禁用模块 → 重启（DISABLED 16:35）→ 模块不跑，Lunaris 保持 enabled=1 → 开机时系统拉起 Lunaris 并拿到 DAP |
| ~16:40 | 启用模块 → 重启（REENABLE 16:48）→ 开机时 `iso_takeover --apply` 于 16:41:04 记录原始=1 并 `pm disable-user` → enabled=3 |
| ~16:41 | **但 `iso_takeover.sh --apply` 只做 `pm disable-user`，不 kill 已运行的 Lunaris 进程** → 之前已起来的 Lunaris（pid 4112，uid 1000）继续占着 DAP 控制权 |
| 16:55–17:49 | daxservice 拿不到 → `Dolby is not under control` → UI「正在加载」 |
| 17:53 | 重启（此时 Lunaris enabled=3，开机起不来）→ DAP 归 daxservice → 正常 |

**与 zygisk enforce-denylist 无关的佐证**：enforce 从 16:17 到 20:02 一直是 1，
但 17:53 重启后 DAP/UI 就正常了；enforce 影响的是 LSPosed 注入（dt2s、小白条），
和 AudioEffect/DAP 通道无交集。

**修复方向（未做，待 the reviewer 拍板）**：**不能靠补 kill / force-stop 了事**（那是掩盖症状，
不是根因；而且模块本来就把「绝不 force-stop」写成原则，见 iso_takeover.sh 头注释）。
真正的根因还没找到——为什么一个 `enabled=3` 的 PERSISTENT 应用会在开机早期被系统拉起
并且能拿到 DAP 效果句柄（uid 1000、priority 100）；这要在下次复现时用 `v353_ctrl_diag.sh`
抓到现场（`5_am_procs.txt`、`7_events_proc.txt` 里的 am_proc_start）才能回答。
**临时规避**：演练/还原后再多做一次重启（第二次开机 Lunaris 已 enabled=3 起不来）。

**以上为 the tester 的推断，未改模块、未验证修复，等 the reviewer 定夺后才动。**

### ⑩-再补（the reviewer 判定，2026-12-25）

失败会话 16:41 开机，Lunaris 已 enabled=3；DAP Client-4（pid 4112=org.lunaris.dolby，uid 1000，
Priority 100，Ctrl yes）出现在 17:38:39，即开机约 1 小时后。故**不是开机竞争**，疑与当时
清 UI 数据 / 改 KSU 卸载开关等操作有关【推测，未证实】。

（上文 ⑩-补 里「开机时系统拉起 Lunaris」「开机早期被系统拉起」的说法被此新证据推翻；
原文保留不改，以本段为准。the tester 的 events 日志是空的，没抓到是谁拉起的 Lunaris。）

**状态：未修复。** 再次出现时：不要重启，先跑 `v353_ctrl_diag.sh F1` 抓现场，再由用户冷重启。

---

## ⑯ 开机后短时间内 Dolby UI 闪退 / 播放无增益（正常时序，不是故障）

**现象（2026-12-26 实测）**：开机后马上打开 Dolby UI 会闪退；此时抖音等播放无增益。

**实测**：

| 时刻 | 状态 |
|---|---|
| 开机后 ~1 分钟（uptime 约 60s） | 点 UI 闪退；播放无增益 |
| **uptime 约 4 分钟（258s）** | 正常：HAL 13485、daxservice 15974、dolbyui 14968 |
| | DAP 2 Clients = 15974（daxservice，Ctrl yes + Ctrl no）✅ |
| | 心跳 `dsp=1 broken=0`，blk 在涨 ✅ |

**原因**：daxservice 与 DSP 引擎还没起来（开机时序），此时 UI 与效果链均不可用。
**处理**：**等 2–4 分钟再打开 Dolby UI**；或开机后先放首歌等它初始化。
**不是**故障，也不需要清数据/重启。

---

## ⑱ 音频 HAL 单独死亡 → 杜比 UI 闪退/一直"加载"（`dolby_guard.sh` 自动恢复）

**现象（2026-12-31 出现过一次）**：打开杜比 UI 闪退；provider 报 `DolbyAudioEffect: set/get parameter error: -7`（`ERROR_DEAD_OBJECT`）。
**原因**：`audiohalservice.qti` 死掉重启，AudioFlinger 没死；DAP 效果没有重建，`daxservice` 手里是死句柄。原厂只监听 AudioFlinger 的死亡（`AudioServerWatchDog` → 广播 `audio_server_restarted`），不监听 HAL 单独死亡。HAL 崩溃本身：同一台机器 7 天内（2026-12-25 至 12-31）4 份 tombstone 是同一条指令——`libbinder_ndk` 的 `AIBinder_getUserData` 读到已被释放/清零的 AIBinder 对象（虚表指针为 0）；上游是系统 `audio.core` 桩 3 次（`IStreamOut_onTransact`、`onDump`×2）和 `audio.effect` 1 次（`IEffect_onTransact`）。四次崩溃栈上都没有我们库的帧，库的 BuildId 与设备一致，所以不是 ABI 不匹配；但**没有找到是谁释放了这个对象**，也没有证明不装本模块就不会发生。12-31 20:40 那次是开机约 60 秒时 `audioserver` 对 HAL 的 `dump` 调用（`dump_from_audioserver`）。
**"原厂恢复流程一直没跑"的根因（2026-12-31 对照实验查明）**：在这台 ROM 上杀音频 HAL，`audioserver` 确实会重启，原厂 `AudioServerWatchDog` 也确实发了 `audio_server_restarted`——但它带着接收方权限 `com.dolby.permission.DAXSERVICE`，而这条权限**全机无人声明**（daxservice 声明并持有的是少了 `com.` 前缀的 `dolby.permission.DAXSERVICE`）。系统会把这种广播静默丢弃（日志里没有 "Permission Denial"），所以原厂"重建 DAP 效果"的代码从未执行。健康态对照：不带权限 → 送达、重建成功；`--receiver-permission com.dolby.permission.DAXSERVICE` → **未送达**；`--receiver-permission dolby.permission.DAXSERVICE` → 送达、重建成功。原厂系统里大概率由别处声明了这条权限，我们的包没有带过来。
**修复（v3.9.9，`patch/apply_patch.sh` 第 2b 步）**：把看门狗的权限串改成 daxservice 自己声明并持有的 `dolby.permission.DAXSERVICE`；打补丁后的 daxService versionCode 变为 50107。`dolby_guard.sh` 保留，作为最后一道保险。
**真机验证（G100，2026-12-31）**：换上打过补丁的 daxService（50107）、暂停守护后，`kill -9` 音频 HAL → `audioserver` 和 HAL 重启 → 第一个 8 秒采样时 DAP 效果就已回来（Effect 数 2、`dolby_profile=2`、`eq_gain` 正常），并在 90 秒内一直保持，没有手动广播，也没有守护出手。同样的测试在未修权限串的 50106 上 3 分钟都没恢复。另有一个自然样本：开机约 60 秒时音频 HAL 崩溃一次（`audio.core` 的 `onDump` 里 `AIBinder_getUserData` 空指针，即 HAL 被 dump 时；不在我们的库里），也被原厂的重建流程恢复。未直接观察到的一点：50107 这次抓取里 `DaxService` 接收器自己的日志行是空的（原因未知），所以"广播送达"是由 A/B 对比推断的，不是在日志里看到的。
**模块现在的做法**：`dolby_guard.sh`（rev2）轮询 provider（`/3/status`、`/3/profile/eq_gain/2`）；连续 3 次异常（且开机满 3 分钟）后，先发原厂广播 `audio_server_restarted`；20 秒内无效才 kill `daxservice`（由模块重新拉起）。滚动 1 小时最多 6 次，恢复失败冷却 5 分钟，不会永久退出，每次启动/退出原因都写 `guard.log`。
**真机验证（G100，2026-12-31）**：`kill -9` 音频 HAL → provider 异常 → 3 次 → 广播 → 2 秒恢复（kill 后约 54 秒）；DAP 效果回来，`dolby_profile=2`，`eq_gain` 正常，输出增益约 16–20 倍，`dsp=1 broken=0`。第二步"kill daxservice"在健康系统上没有走到（更早一次尝试走到了，但当时系统被另一个无关故障弄坏，不能当作该步骤的有效测试）。
**遇到时**：等约 1 分钟；仍不恢复可手动 `am broadcast --user 0 -a audio_server_restarted`，效果相同。

---

## ⑰ 参数库（`dax_sqlite3.db`）不随仓库发布——没有它会怎样、现在怎么办

仓库里**不**放任何调音数据库：`dax_sqlite3.db`（61440 B）是 Dolby/Motorola 的专有调音数据
（七张表：`tunings` `geq_presets` `ieq_presets` `device_tunings` `profiles` `profile_endpoints` `configuration`），和
`dax-default.xml` 一样属于厂商资产，不能再分发。仓库只带一份**自写的空表结构** `dbfiles/dax_schema.sql`（只有
`CREATE TABLE`，零数值）。

### 问题：包里没有这个文件时，原厂库会不会自己把表建起来？

**真相（已定论）**：原厂库只会 `sqlite3_open_v2(…, 0x10006, 0)` ——文件不在它就建一个 **0 字节空文件**；
仓库里虽然有 `Provider::initDatabase()` 这个导出符号，但库内**没有任何地方调它**。所以「装上就会自己重建」是假的。

### 现在的做法（真机验证通过）

模块自带 `dbseed.sh` + `dbfiles/dax_schema.sql` + `dbset`（官方 SQLite 3.46.0 CLI），在库不存在或 0 字节时
在**本机就地建出空表**；然后原厂 `libdlbdsservice` 启动时按**本机的** `dax-default.xml` 自己把七张表灌满。

- 调用点：`module/post-fs-data.sh`（隔离模式，对 `$GD/dax_sqlite3.db`）与 `module/service.sh`（自愈，对 `$D/dax_sqlite3.db`）。
- 先后顺序：`.uninst` → `.bak*` →（都没有）→ `dbseed.sh` 建空表。模块**永不覆盖**已有的非空库。
- 权限由脚本自己修：`media:audio` `664` `u:object_r:vendor_audio_data_file:s0`。

**真机实测**（moto g100 / LineageOS 23 / Android 17，2026-12-27）：把现役库换成空表后重启音频 HAL ——
七张表**全部被原厂库自己灌满**，行数逐表与现役库一致
（configuration 10 / device_tunings 10 / geq 10 / ieq 3 / profile_endpoints 30 / profiles 10 / tunings 4）。
内容：`tunings`、`geq_presets`、`ieq_presets`、`profiles`、`device_tunings`、`configuration` 六张表内容相同
（`tunings` 只是 `_id` 编号顺序不同）；`profile_endpoints` 键相同，但**有 4 处取值不同**
（Music/speaker `virtualizer_enable` 1→0、Custom/speaker `virtualizer_enable` 1→0、
Game/headphone `virtualizer_enable` 0→1、Movie/speaker `peak_value` 224→256）——
现役库里那几处是运行中被改过的值，空表灌出来的是 `dax-default.xml` 的默认值。
`connectDolbyService … failed` 0 次、`no such table` 0 次；心跳 `dsp=1 broken=0` 且有增益
（pkIn 52 → pkOut 1933）；用户实测四个档位都有增益。

> **这 4 处差异只是观察**：两个库确实不同，但日志没证明是哪个组件写的那几列，本节不对成因下结论。

### 在设备上出现 0 字节库怎么办

1. 重启一次应当能自愈（`post-fs-data.sh` / `service.sh` 会调 `dbseed.sh` 补上空表）。空表回填已由「手动替换 + 重启音频 HAL」验证（2026-12-27，Moto G100）；开机自动建表（`dbseed.sh`）已用整包安装验证（2026-12-28，Moto G100）：删库重启后模块开机自建空表，7 张表被原厂库灌满。
2. 或手动：`sh /data/adb/modules/dolby_aidl_port/dbseed.sh /data/vendor/dolby/dax_sqlite3.db`（隔离模式把路径换成
   `/data/vendor/gprod/dax_sqlite3.db`），然后重启音频 HAL。
3. 不管怎么来的，**空表库本身不值钱**：调音数值都是原厂库按本机 xml 现填的。

### 证据（反汇编 + 实测）

- `libdlbdsservice.so` `DatabaseHelper` 构造函数 @0x395f8：`sqlite3_open_v2(path, &db, 0x10006, 0)`（
  `0x10006` = READWRITE|CREATE|FULLMUTEX）→ 文件不在就建空文件。
- 动态符号里**没有 `sqlite3_exec`**；`populateDatabase` 只向已存在的表 INSERT。
- 库内确有建表代码：`DatabaseHelper::createTable(TableType)` @0x43304、`DatabaseHelper::init()` @0x4329c、
  导出的 `Provider::initDatabase()` @0x464e8 —— 但**无人调用**（`DsContextManager::init()` @0x37cf0 只调
  `Provider::init` @0x44fdc + `populateDatabase`）。
- 早期在同一台设备上实测：`uninstall.sh` 删库后重装得到 **0 字节库** → `configuration` 表不存在 →
  `dolby_status=0`、只直通无增益（心跳 pkIn = pkOut = 111）、日志刷 `connectDolbyService … failed`
  4652 行。加上建库/自愈这一步之后：`dolby_status=1 profile=1`，心跳 pkIn 892 → pkOut 26290（≈29 倍）。

### 从发布包来说（部署 / 升级）

- 发布包无需再携带 61440 B 的 `dbfiles/dax_sqlite3.db` —— 只带 `dbfiles/dax_schema.sql` + `dbseed.sh` + `dbset`。
- 已安装的旧版（有 `.uninst` / `.bak*` / 非空库）升级不受影响，脚本优先还原现有库；
  全新安装（无任何备份）走空表初始化。
- 不再需要“把自己机器的 db 用 `--src` 传进去”。

---

**空表回填已由「手动替换 + 重启音频 HAL」验证**（2026-12-27，Moto G100）：把库换成空表并重启
音频 HAL 后，原厂库把 7 张表灌满，行数与原库一致（`connectDolbyService failed` 0、`no such table` 0、
`dsp=1 broken=0` 且有增益）。

**开机自动建表已用整包安装验证**（2026-12-28，Moto G100）：用本仓库 `pack.py` 打出的包（109 个文件，不含调音库）覆盖安装，
删库后重启。日志出现 `dbseed: created empty-table DB`；原厂库随后把 7 张表灌满（10/10/10/3/30/10/4），
`connectDolbyService failed` 0、`no such table` 0，DAP 在 effect 链上（2 个 daxservice client，其中一个有控制权），
心跳 `dsp=1 broken=0` 且有增益，四个档位听感正常。

### 限制

- 在**已经运行着的系统**上换掉库、只重启音频 HAL 时，daxservice 可能仍持有旧的 effect 句柄：
  DAP 不在 effect 链上、没有增益，需要重启手机。
- 只在 Moto G100 上验证过。
