# PROVIDER_INTERFACE — provider / daemon 的接口与行为说明

本文件**不含代码实现**，只写接口（类名、方法签名、常量值、行为边界）。目的是让其他开发者知道
provider/daemon 依赖什么、缺什么会失败、为什么某几个类不公开源码。

适用对象：`src/provider/`（`DolbyProvider.java`、`DolbyEffectProxy.java`、`v5|v6/GeqPresetDefinition.java`）、
`src/daemon/`（`DolbyDaemon.java`）、`src/dms/`（`dolbydmsd.cpp` 等）的实现者。

---

## 0. 先说一件事：四个类不随仓库公开

| 类（provider 与 daemon 各一份） | 行数 | 状态 |
|---|---|---|
| `com.dolby.daxservice.DolbyAudioEffect` | 642 / 649 | **不公开**（原厂 daxService.apk 逐函数移植） |
| `com.dolby.daxservice.DsParams` | 176 / 176 | **不公开**（原厂 daxService.apk 逐函数移植） |

- 这两个类是照着原厂 `daxService.apk` 的反汇编（`dexdump -d`）**逐函数 1:1 重写**的：
  方法、字段、常量、协议都是原厂的。**从版权角度它是原厂闭源代码的衍生**——所以仓库不放。
- 公开的是：`DolbyProvider.java`、`DolbyEffectProxy.java`、`DolbyDaemon.java`、
  `v5/v6/GeqPresetDefinition.java`、`src/dms/*.cpp`（这些是我们自己写的）。
- **对开发者的影响**：只拿本仓库，**编不出** provider APK / daemon 的完整 jar。
  - 要完整功能 → 用 `DolbyAudioEffect` 的接口照本文自己实现一份（协议见 §2/§3），或
  - 从已发布的 v4final 模块里取现有 `dolbyprovider.apk`（不需要重新编译）。
- **不影响：安装成功、有没有增益、UI 会不会「正在加载」**。这三件事的原因是部署/时序，见 §5。

---

## 1. 类关系（谁调用谁）

```
provider 进程 (com.dolby.daxservice.dolbyprovider)
  DolbyProvider (ContentProvider)            ← 公开（src/provider/DolbyProvider.java）
    └─ DolbyEffectProxy                       ← 公开（自写；对 root 守护进程的本地 socket 代理）
         └─ (socket) ─→ daemon 进程 (com.dolby.daxservice.DolbyDaemon，公开)
                            └─ DolbyAudioEffect (in daemon)   ← 不公开（原厂移植）
                            └─ DsParams                       ← 不公开（枚举表）
  老路径（v4final 之前）：provider 直接 new com.dolby.daxservice.DolbyAudioEffect(0,0)，
  现已改为同包 DolbyEffectProxy（DolbyProvider.java:16 注释）。
```

- `DolbyProvider.java` 里 `import com.dolby.daxservice.DolbyAudioEffect` 是**注释掉**的（S191 起改用 `DolbyEffectProxy`）。
- `DolbyDaemon` 在 root 守护进程里起 `AudioEffect` 实例（framework hidden API 只在 root 进程可用）。

---

## 2. `DolbyAudioEffect` 接口（必须自己实现的）

`public class DolbyAudioEffect extends android.media.audiofx.AudioEffect`

### 2.1 静态

| 项 | 值 |
|---|---|
| `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING` | `9d4921da-8225-4f29-aefa-5f7279756b69`（当 `SystemProperties.get("ro.dolby.mod_uuid","false")` 为 `"true"`）<br>`9d4921da-8225-4f29-aefa-39537a04bcaa`（否则） |
| 构造 | `DolbyAudioEffect(int priority, int audioSession)` |

（`EFFECT_TYPE_NULL` 与 `AudioEffect` 构造由 framework 提供；`checkState(String)` 是 hidden API，
需要目标 ROM 的 framework stub。）

### 2.2 方法（public）

```
void    setDapParameter(int profile, int param, int[] values)
void    setDapParameter(int param, int[] values)
int[]   getDapParameter(int profile, int param)
int[]   getDapParameter(int param)
void    setDsOn(boolean on)
boolean getDsOn()
int     getProfile()
void    setProfile(int profile)
int     getNumOfProfiles()
boolean isMonoSpeaker()
String  getProfileName(int profile) throws UnsupportedEncodingException
void    setIeqPreset(int profile, int preset)
int     getIeqPreset()
int     getIeqPreset(int profile)
void    setDialogEnhancerEnabled(int profile, boolean value)
void    setDialogEnhancerAmount(int profile, int amount)
boolean getDialogEnhancerEnabled()
boolean getDialogEnhancerEnabled(int profile)
int     getDialogEnhancerAmount(int profile)
void    setHeadphoneVirtualizerEnabled(int profile, boolean value)
boolean getHeadphoneVirtualizerEnabled()
boolean getHeadphoneVirtualizerEnabled(int profile)
void    setSpeakerVirtualizerEnabled(int profile, boolean value)
boolean getSpeakerVirtualizerEnabled()
boolean getSpeakerVirtualizerEnabled(int profile)
void    setVolumeLevelerEnabled(int profile, boolean value)
boolean getVolumeLevelerEnabled(int profile)
int[]   getGeqBandGains(int profile)
void    setGeqBandGains(int profile, int[] gains)
void    resetProfileSpecificSettings(int profile)          // synchronized
boolean isProfileSpecificSettingsModified(int profile)
int     setRotationParam(int param, int value)
boolean hasControl()
boolean isInitialized()
```

（`DolbyAudioEffect.java` 共 46 个方法：8 个 direct + 38 个 virtual；上面的 public 列表是接口面。）

### 2.3 行为边界（原厂证据，未臆造）

- 与 framework 交互只用 **`AudioEffect.setParameter:(I[B)I` / `getParameter:(I[B)I`** 两个重载
  （int + byte[]，非 byte[] 版），共 4 次 set、6 次 get。缓冲区为「4 字节命令字 + 若干 int32 参数」，
  命令字长度恒 5。
- 无 native 方法、无写文件、无 `Runtime.exec`。
- 参数下发：把 `DsParams` 的 paramId 转成对应的 4CC 命令（如 `dplp`、`dvla`、`ieql`）写进缓冲区。

---

## 3. `DsParams` 枚举（常量表）

`public enum com.dolby.daxservice.DsParams`（11 个常量，`toInt()` 即 paramId）：

| ordinal | 常量名 | paramId |
|---|---|---|
| 0 | DolbyHeadphoneVirtualizerControl | 101 |
| 1 | DolbyVirtualSpeakerVirtualizerControl | 102 |
| 2 | DolbyVolumeLevelerEnable | 103 |
| 3 | IntelligentEqualizerPreset | 104 |
| 4 | DialogEnhancementEnable | 105 |
| 5 | GraphicEqualizerEnable | 106 |
| 6 | IntelligentEqualizerAmount | 107 |
| 7 | DialogEnhancementAmount | 108 |
| 8 | DialogEnhancementDucking | 109 |
| 9 | GraphicEqualizerBandGains | 110 |
| 10 | BassEnable | 111 |

`DAP2_PARAM_NAMES`（toString 用，索引 = id-100）：
`null, vdhe, vspe, dvle, ieid, deon, geon, iea, dea, ded, gebg, beon`。

`kParamToLen`：Map<paramId(int), 参数长度(int)>。

> 实现提示：原厂 `DsParams` 的构造器是枚举标准 `private DsParams(int id)`，dex 里是
> `(Ljava/lang/String;II)V`（javac 自动加 name/ordinal）。**别手写 3 参构造**，否则常量实参个数对不上。

---

## 4. 其它公开类（仓库已有源码）

| 类 | 作用 |
|---|---|
| `DolbyProvider` | ContentProvider；`query()`/`call()` 处理 `dolby_*` URI（status/profile/eq 等）；持有 `DolbyEffectProxy` |
| `DolbyEffectProxy` | 对 `dolbyd`（`com.dolby.daxservice.DolbyDaemon`）的本地 socket（`LocalServerSocket`）同步代理 |
| `DolbyDaemon` | root 守护进程，起 `DolbyAudioEffect` 实例，接受 socket 请求 |
| `v5/v6 GeqPresetDefinition` | 给原版 DolbyUI 的 ObjectInputStream 反序列化用（同包名/同 serialVersionUID） |
| `dms/*.cpp` | `dolbydmsd.cpp`（AIDL DMS B 层服务）、`dms_poc.cpp`、`dmscli_test.cpp`、`vtable_probe.cpp` |

---

## 5. 「DMS 空转 / UI 一直加载 / 没增益」与这 4 个类无关

历史根因（见 `docs/KNOWN_ISSUES.md`、`docs/INSTALL_UNINSTALL.md`）：

| 症状 | 真实原因 | 处理 |
|---|---|---|
| **UI 偶发「正在加载」、切不了档** | **ROM 自带 `org.lunaris.dolby`（uid 1000, PERSISTENT）重新被拉起，抢走 DAP 效果控制权**（`Dolby is not under control`），与源码无关 | 冷重启；**别清 UI 数据**；复现时先跑 `scripts/v353_ctrl_diag.sh F1` 抓现场 |
| **开机后 ~4 分钟内无增益 / UI 闪退** | HAL/engine 初始化时序（正常，不是故障） | 等 2–4 分钟；或先播首歌等它初始化 |
| **同名包装不上（INSTALL_FAILED_UPDATE_INCOMPATIBLE）** | 同名不同签名（原厂签名 vs 你的 key） | `pm uninstall --user 0 <包名>` 再装 |
| **APK 装不上（权限/SELinux 拒绝）** | 手工 `pm install` 没 `chcon apk_data_file` | 用模块脚本（会自动 chcon），别手工装 |
| **DMS 空转** | `libdlbdsservice.so`（原厂）与 `dolbyprovider`/`Y 垫片` 的链路没接上（部署/SELinux/签名） | 按 `README` 必读项走、先跑 `scripts/v364_preflight.sh` |

→ 撤出 4 个 java 文件**不会**增加这些故障的概率；它们由**部署**决定，由 README 必读项 + patch/ 解决。

---

## 6. 撤或留的取舍（给项目维护者的决策记录）

| 选项 | 后果 |
|---|---|
| **不公开**（当前） | 仓库不含原厂逻辑 → 不会被 DMCA 下架；开发者要自己按 §2/§3 实现 `DolbyAudioEffect`/`DsParams`，或直接用现有 provider APK。**不影响安装/增益/UI** |
| **公开** | 开发者无需重写即可编出完整 provider APK；但这两个类是原厂代码的逐函数复刻，**有下架风险（DMCA）**；诉讼概率低但非零。这是极少数公司会做的事，但风险由仓库所有者承担 |

**建议**：保持不公开；`docs/` 提供接口（本文）+ `patch/` 提供原厂 APK 的补丁 + `patch_ui_version.py` +
`docs/B_RECIPES.md` 的 b 类配方 + `docs/FILE_ORIGINS.md` 的 sha256 对账 + `scripts/v364_preflight.sh`。
这样别人「不会失败」，也不需要把原厂代码放进仓库。

**状态（2026-12-27）**：已按上述建议执行——4 个类已移出仓库（备份在仓库外
`/sdcard/dolby-port/PRIVATE_NOT_FOR_GITHUB/platform/{provider,daemon}/`），仓库内只留本接口说明。

---

## 7. 验收清单（自己实现 `DolbyAudioEffect` 后，逐项核对）

写完后按下表检查；4 项全过才算等价。命令都在设备上跑（root / KernelSU）。

| # | 检查 | 命令（只看不改） | 通过判据 |
|---|---|---|---|
| 1 | 冷启动后 DAP 效果有 2 个 client，都在 daxservice，其中 1 个 Ctrl yes | `dumpsys media.audio_flinger \| grep -A3 -i 'DolbyDapAidl\|DAP'` 或 `sh /data/adb/modules/dolby_aidl_port/health_check.sh` | `Clients: 2`；两条 uid 都是 `com.dolby.daxservice`；其中一条 `Ctrl yes`、另一条 `Ctrl no`（`Priority 0 Ctrl yes` + `Priority -1 Ctrl no`） |
| 2 | 切换档位后 `getDolbyStatus` 返回新档位 | 点 UI 切档（或 `sh /data/adb/modules/dolby_aidl_port/setmode.sh <0..4>`）后 `dumpsys package com.dolby.daxservice.dolbyprovider \| grep -i status` 或 `content query --uri content://com.dolby.daxservice.dolbyprovider/3/dolby_status` | 返回的 profile 编号 = 刚切的档；不卡在旧值 |
| 3 | 引擎日志有增益数据、`dsp=1` | `logcat -d -s DolbyDapAidl`（或看 `/data/local/tmp/` 下的心跳日志） | 有 `hb ... dsp=1 broken=0 blk=<递增>`；播放音频时 `blk` 在涨 |
| 4 | 整体判定 | `sh /data/adb/modules/dolby_aidl_port/scripts/v353_ctrl_diag.sh F1`（或 `sh /data/adb/modules/dolby_aidl_port/dolby_selfcheck.sh`） | 跑完不报错、`Dolby` 处于「可控」状态（Ctrl yes 归 daxservice）；若出现 `Dolby is not under control` 说明被别的进程（常见 `org.lunaris.dolby`）抢走，**冷重启**再验 |

**说明**：
- 第 1 条里「2 个 client、其中一个 Ctrl yes」是 v4final 在 G100 实测的正常态（`KNOWN_ISSUES.md` ⑩ 的 B/C 快照）。
- 第 3 条里 `dsp=1` 是效果总开关标志，**不是**硬件 DSP —— 本模块走 CPU 软件处理（见 `TECHNICAL.md`）。
- 验收前先跑 `scripts/v364_preflight.sh`，并在开机 2–4 分钟后测（开机早期 HAL 未就绪，无增益属正常时序）。
- 若第 1 条数不到 2 个 client，或第 3 条 `broken!=0`、`blk` 不涨：先查 `KNOWN_ISSUES.md` 与 `INSTALL_UNINSTALL.md`，别先改代码。
