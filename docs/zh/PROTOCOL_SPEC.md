# PROTOCOL_SPEC — DolbyAudioEffect / DsParams 的协议与行为规格（无实现代码）

本文件只写**事实和格式**，不含原厂代码、反汇编或 smali 片段。
目的：让任何人都能在**不看原厂实现**的情况下写出与现役 provider 行为一致的实现。

> 来源：现役 provider 的 `DolbyAudioEffect.java`/`DsParams.java` 的注释与实测行为、
> `audit/s190/DolbyAudioEffect.dis.txt` / `DsParams.dis.txt` 的事实（地址在仓库私有备份里）。
> 写不准的地方会标【未验证】。

---

## 0. 基础类型与字节序

- 全部 int 为 **小端 int32**（`value & 0xff`, `>>>8`, `>>>16`, `>>>24` 依次写入）。
- `AudioEffect.setParameter(int key, byte[] buf)` / `getParameter(int key, byte[] buf)`：返回值 int（见 §2 错误码）。
- 命令字（key）为 **int**；有些方法是 4CC 风格「低 16 位 = 命令」，有些是「高字节 = 命令组」（见各表）。
- 所有 `setDapParameter`/`getDapParameter` 与 `getProfile`/`setProfile` 等一律 **synchronized**（实例锁）。
- `profile` 合法区间 `[0, mNumOfProfiles)`，`mNumOfProfiles` 初始 2（构造时设），越界抛 `IllegalArgumentException`（无 message）。

---

## 1. 构造器与静态

| 项 | 值 |
|---|---|
| 类 | `public class DolbyAudioEffect extends android.media.audiofx.AudioEffect` |
| 构造 | `public DolbyAudioEffect(int priority, int audioSession)` → `super(EFFECT_TYPE_DOLBY_AUDIO_PROCESSING, EFFECT_TYPE_NULL, priority, audioSession)`（`mSessionId = audioSession`, `mNumOfProfiles = 2`）|
| `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING` | `9d4921da-8225-4f29-aefa-5f7279756b69`（`SystemProperties.get("ro.dolby.mod_uuid","false")` == `"true"` 时）<br>`9d4921da-8225-4f29-aefa-39537a04bcaa`（否则，默认） |
| 读取属性 | 用 `android.os.SystemProperties.get(key, default)`（hidden API，反射或 framework stub）|

---

## 2. 返回值判定 `checkReturnValue(int rc)`

| rc | 行为 |
|---|---|
| `>= 0` | OK（return） |
| `-5` | throw `UnsupportedOperationException("DolbyAudioEffect: invalid parameter operation")` |
| `-4` | throw `IllegalArgumentException("DolbyAudioEffect: bad parameter value")` |
| 其它 `< 0` | throw `RuntimeException("DolbyAudioEffect: set/get parameter error: " + rc)` |

（`setRotationParam` 不调用 `checkReturnValue`，恒返回 0。）

---

## 3. 通用参数读写（12 字节协议，命令字 `5` = SET）

### `setIntParam(int param, int value)` / `setBoolParam(int param, boolean value)`（protected）

`buf[12]`，小端：
```
[0..3]  = param
[4..7]  = 1
[8..11] = value（bool: 1/0）
```
→ `setParameter(5, buf)` → `checkReturnValue(rc)` → 返回 0。

### `getIntParam(int param)` / `getBoolParam(int param)`（protected）

`buf[12]`：
```
[0..3] = param
```
→ `getParameter(param + 5, buf)` → `checkReturnValue(rc)` → 返回 `buf[0..3]`（int，小端）；
`getBoolParam` 返回 `int > 0`。

---

## 4. DsParams 通道（`setDapParameter` / `getDapParameter`）

### 4.1 `setDapParameter(int profile, int param, int[] values)` — `setParameter(5, buf)`

```
buf 长度 = (values.length + 4) * 4
[0..3]   = 0x01000000
[4..7]   = values.length + 1
[8..11]  = profile
[12..15] = param
[16..]   = values[0..]（逐 int32 小端）
```
边界：
- `profile < 0 || profile >= mNumOfProfiles` → 记日志 + `throw new IllegalArgumentException()`（无 message）。
- `isMonoSpeaker() && param == 102`（DolbyVirtualSpeakerVirtualizerControl）→ `throw new UnsupportedOperationException()`（无 message）。

### 4.2 `setDapParameter(int param, int[] values)` — 用 `getProfile()` 当 profile（上面那个）

### 4.3 `getDapParameter(int profile, int param)` — `getParameter(cmd, buf)`

```
len = kParamToLen[param]（找不到 → NullPointerException → len = 1）
buf 长度 = (len + 2) * 4
cmd = (param << 16) + 0x01000005 + (profile << 8)
getParameter(cmd, buf) → checkReturnValue → return 读 buf[0 .. len-1] 个 int32（小端）
```
边界：`profile` 非法 → `IllegalArgumentException`。

### 4.4 `getDapParameter(int param)` — 用 `getProfile()`

### 4.5 `kParamToLen`（完整内容，只有一项）

```
{ 110 → 20 }        // GraphicEqualizerBandGains 的 20 段
```
其余 param 查不到 → `len = 1`。

---

## 5. `DsParams` 枚举（常量表）

| ordinal | 名称 | paramId | DAP2 名（toString 用） |
|---|---|---|---|
| 0 | DolbyHeadphoneVirtualizerControl | 101 | `vdhe` |
| 1 | DolbyVirtualSpeakerVirtualizerControl | 102 | `vspe` |
| 2 | DolbyVolumeLevelerEnable | 103 | `dvle` |
| 3 | IntelligentEqualizerPreset | 104 | `ieid` |
| 4 | DialogEnhancementEnable | 105 | `deon` |
| 5 | GraphicEqualizerEnable | 106 | `geon` |
| 6 | IntelligentEqualizerAmount | 107 | `iea` |
| 7 | DialogEnhancementAmount | 108 | `dea` |
| 8 | DialogEnhancementDucking | 109 | `ded` |
| 9 | GraphicEqualizerBandGains | 110 | `gebg` |
| 10 | BassEnable | 111 | `beon` |

- `DAP2_PARAM_NAMES` = `{"null","vdhe","vspe","dvle","ieid","deon","geon","iea","dea","ded","gebg","beon"}`，索引 = id-100（[0]="null" 占位）。
- `toInt()` 返回 paramId；`toString()` 返回 DAP2 名。
- `kParamToLen`（public static final Map）见 §4.5。
- 构造：标准 Java 枚举 `private DsParams(int id)`；**不要手写 3 参构造**（javac 自动加 name/ordinal）。
- `params`（私有 static final 数组）与 `$VALUES` 同序同内容，类内无读取点，可省略（若求一致可保留）。

---

## 6. 各 public 方法（协议对照）

> 「命令字」列写 `setParameter/getParameter` 的 key；「buf」写小端 int32 布局。

| 方法 | 重载/命令字 | buf 布局 | 返回/边界 |
|---|---|---|---|
| `setDsOn(boolean)` | `setBoolParam(0, on)` → setParameter(5,[0,1,on])；并 `setEnabled(on)`（**仅当** `ro.dolby.music_stream != "true"`）| 12 字节 | — |
| `getDsOn()` | `getBoolParam(0)` → getParameter(5, [0]) | 12 | `>0` |
| `getProfile()` | `getIntParam(0x0a000000)` → **`getParameter(0x0a000000+5, buf[12])`，回读 buf[0..3]**（与 §3 `getIntParam` 同）| 12 | int |
| `setProfile(int p)` | 先查 `0<=p<mNumOfProfiles` → `setIntParam(0x0a000000, p)` | 12 | 越界 IAE |
| `getNumOfProfiles()` | `getIntParam(0x03000000)` | 12 | int |
| `isMonoSpeaker()` | `getBoolParam(0x0d000000)` | 12 | bool |
| `getProfileName(int p)` | 先 `getProfileNameLength`：`getParameter((p<<16)+7, buf[4])` 读 len；再 `getParameter((p<<16)+6, buf[((len+4)>>2)*4])`；`new String(buf,"UTF-8").split("\\s+")[0]` | 见左 | 越界 IAE；`UnsupportedEncodingException` 声明并重抛 |
| `setIeqPreset(int p, int preset)` | preset 界 `0..3`（越界 IAE）；`setDapParameter(104, [preset])`（**profile 参数未被读！** 用 (I[I) 重载 → getProfile()）| §4.1 | 越界 IAE |
| `getIeqPreset()` / `(int p)` | `getDapParameter(p, 104)[0]` | §4.3 | int |
| `setDialogEnhancerEnabled(p,bool)` | `setDapParameter(p, 105, [v?1:0])` | §4.1 | — |
| `setDialogEnhancerAmount(p,int a)` | 界 `0..16`（越界 IAE）；`setDapParameter(p, 108, [a])` | §4.1 | 越界 IAE |
| `getDialogEnhancerEnabled()` / `(p)` | `getDapParameter(p,105)[0]!=0` | §4.3 | bool |
| `getDialogEnhancerAmount(p)` | `getDapParameter(p,108)[0]` | §4.3 | int |
| `setHeadphoneVirtualizerEnabled(p,bool)` | `setDapParameter(p,101,[v?1:0])` | §4.1 | — |
| `getHeadphoneVirtualizerEnabled()` / `(p)` | `getDapParameter(p,101)[0]!=0` | §4.3 | bool |
| `setSpeakerVirtualizerEnabled(p,bool)` | 若 `isMonoSpeaker()` → `UnsupportedOperationException`；否则 `setDapParameter(p,102,[v?1:0])` | §4.1 | Mono 抛异常 |
| `getSpeakerVirtualizerEnabled()` / `(p)` | `getDapParameter(p,102)[0]!=0` | §4.3 | bool |
| `setVolumeLevelerEnabled(p,bool)` | `setDapParameter(p,103,[v?1:0])` | §4.1 | — |
| `getVolumeLevelerEnabled(p)` | `getDapParameter(p,103)[0]!=0` | §4.3 | bool |
| `getGeqBandGains(p)` | `getDapParameter(p,110)` → len=20（kParamToLen） | §4.3 | 20 ints |
| `setGeqBandGains(p,int[] gains)` | `gains==null || gains.length!=20` → `IllegalArgumentException("setGeqBandGains, invalid number of elements for Equalizer Baind gains")`（原文拼写 Baind）| §4.1 | 越界 IAE |
| `resetProfileSpecificSettings(p)` | 查 p → `setIntParam(0x0c000000, p)`（synchronized）| 12 | 越界 IAE |
| `isProfileSpecificSettingsModified(p)` | 查 p → `getParameter((p<<16)+0x0b000005, buf[12])` → `int>0` | 12 | 越界 IAE |
| `setRotationParam(int param, int value)` | `setParameter(5, [param,1,value])`，**不 check**，恒 return 0 | §3 | — |
| `hasControl()` | `try { checkState("hasControl()"); return super.hasControl(); } catch (IllegalStateException) { Log.w(...); return false; }` | — | — |
| `isInitialized()` | `try { checkState("hasControl()"); return true; } catch (IllegalStateException) { Log.w(...); return false; }` | — | **注意传的是 "hasControl()"** |

### 6.1 关于 `checkState(String)`

- 是 `AudioEffect` 的 hidden API；`checkState` 抛 `IllegalStateException` 时 `hasControl()/isInitialized()` 返回 false。
- `hasControl` 里 `super.hasControl()`；`isInitialized` 里直接 `return true`（不调 super）。

### 6.2 线程安全

- `setDapParameter`（两个重载）、`resetProfileSpecificSettings` 标 `synchronized`（实例锁）；
  `getDapParameter` 不标 synchronized（按原厂）；`setIntParam/setBoolParam/getIntParam/getBoolParam` 不标。
- 一律对**同一实例**串行调用即可；不需要额外类锁。

### 6.3 `getProfileName` 编码与边界

- 先查 `(p<<16)+7` 得到长度 `len`；再查 `(p<<16)+6` 读 `((len+4)>>2)*4` 字节的缓冲 `buf`。
- 然后 **把整个 `buf` 转字符串**：`new String(buf, "UTF-8")`（不加偏移、不截断），
  再 `split("\\s+")[0]` 取第一个空白前的那段。**不是**「只取前 len 字节，遇 NUL 截断」。
  （反汇编实证：`02429a new-instance String` / `0242a2 String.<init>([B,String)` 用的是整个 v0 数组；
  `0242ac split` / `0242b6 aget-object [0]`。）
- 缓冲里可能有 `\0` 填充：`new String(buf)` 会把它变成 `\u0000` 字符；`split("\\s+")[0]` 会保留到空白/结尾前的内容，
  所以若末尾有 `\u0000`，返回串里可能带着它。**实现要与原厂一致就用整个 buf + split**；
  若用「前 len 字节 + NUL 截断」在这台机器上结果通常相同（`len` 来自 getProfileNameLength），
  但严格说不是原厂行为（【未验证】在其它 ROM 是否一致）。
- 越界 p → `IllegalArgumentException`；`UnsupportedEncodingException` 声明且原样重抛（不吞）。

---

## 7. 常量/字符串汇总（给实现者核对）

- `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING`：§1 两个 UUID。
- `ro.dolby.mod_uuid`（默认 `"false"`）、`ro.dolby.music_stream`（默认 `"false"`）。
- 命令字：`5`=SET/GET 通用（`setIntParam`/`getIntParam` 也用 5；`getIntParam` 的 key=param+5）；
  `0x01000000`=DAP SET 头；`0x01000005 + (profile<<8) + (param<<16)`=DAP GET 组合命令字；
  `(p<<16)+6`=名字、`(p<<16)+7`=名字长度；`0x0a000000`=profile、`0x03000000`=numProfiles、
  `0x0d000000`=mono、`0x0c000000`=resetProfile、`(p<<16)+0x0b000005`=isProfileSpecificSettingsModified。
- 日志 tag：`"DolbyAudioEffect"`；`Log.w` 文本 `"no access to DolbyAudioEffects"`。

---

## 8. 【未验证】与不确定项

- 「`kParamToLen` 只有 110→20 一项」来自 `DsParams$1` 的实测（`put(110,20)`）；其余走 NPE 兜底 `len=1`。
- `getDapParameter` 返回的 `int[]` 逐元素是否为「原样回读」（不做位转换）——按 `byteArrayToInt32Array` 原样小端读回，**未在其它 ROM 上验证**。
- `setDsOn` 的 `super.setEnabled(on)` 只在 `ro.dolby.music_stream != "true"` 时调用（逻辑照反汇编）；属性在不同 ROM 的默认值可能不同 → 行为可能不同【未验证】。
- 各方法内 `Log.e` 的完整文案与参数拼接格式不在此表（不影响协议）。

---

## 9. 验收（写完对照，见 PROVIDER_INTERFACE.md §7）

1. 冷启动后 DAP 2 client 都在 daxservice，其中一个 Ctrl yes。
2. 切档后 `getDolbyStatus` 返回新档。
3. 日志 `hb … dsp=1 broken=0 blk=递增`（有增益）。
4. `v353_ctrl_diag.sh F1` / `dolby_selfcheck.sh` 通过。
