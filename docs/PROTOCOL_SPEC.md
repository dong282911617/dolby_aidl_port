# PROTOCOL_SPEC — protocol and behaviour spec of DolbyAudioEffect / DsParams (no implementation code)

This file only states **facts and formats**, it contains no vendor code, disassembly or smali snippets.
Purpose: let anyone write an implementation that behaves like the current provider **without seeing the vendor implementation**.

> Source: comments and measured behaviour of the current provider's `DolbyAudioEffect.java`/`DsParams.java`,
> facts in `audit/s190/DolbyAudioEffect.dis.txt` / `DsParams.dis.txt` (addresses are in the private backup outside the repo).
> Places that could not be pinned down are marked [unverified].

---

## 0. Basic types and byte order

- All ints are **little-endian int32** (`value & 0xff`, `>>>8`, `>>>16`, `>>>24` written in order).
- `AudioEffect.setParameter(int key, byte[] buf)` / `getParameter(int key, byte[] buf)`: return value int (see section 2 error codes).
- The command word (key) is an **int**; some methods are 4CC style "low 16 bits = command", some are "high byte = command group" (see the tables).
- All `setDapParameter`/`getDapParameter` and `getProfile`/`setProfile` etc. are **synchronized** (instance lock).
- `profile` legal range `[0, mNumOfProfiles)`, `mNumOfProfiles` initially 2 (set in the constructor); out of range throws `IllegalArgumentException` (no message).

---

## 1. Constructor and static

| Item | Value |
|---|---|
| class | `public class DolbyAudioEffect extends android.media.audiofx.AudioEffect` |
| constructor | `public DolbyAudioEffect(int priority, int audioSession)` → `super(EFFECT_TYPE_DOLBY_AUDIO_PROCESSING, EFFECT_TYPE_NULL, priority, audioSession)` (`mSessionId = audioSession`, `mNumOfProfiles = 2`) |
| `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING` | `9d4921da-8225-4f29-aefa-5f7279756b69` (when `SystemProperties.get("ro.dolby.mod_uuid","false")` == `"true"`)<br>`9d4921da-8225-4f29-aefa-39537a04bcaa` (otherwise, the default) |
| reading properties | `android.os.SystemProperties.get(key, default)` (hidden API, reflection or framework stub) |

---

## 2. Return value check `checkReturnValue(int rc)`

| rc | behaviour |
|---|---|
| `>= 0` | OK (return) |
| `-5` | throw `UnsupportedOperationException("DolbyAudioEffect: invalid parameter operation")` |
| `-4` | throw `IllegalArgumentException("DolbyAudioEffect: bad parameter value")` |
| any other `< 0` | throw `RuntimeException("DolbyAudioEffect: set/get parameter error: " + rc)` |

(`setRotationParam` does not call `checkReturnValue`, it always returns 0.)

---

## 3. Generic parameter read/write (12-byte protocol, command word `5` = SET)

### `setIntParam(int param, int value)` / `setBoolParam(int param, boolean value)` (protected)

`buf[12]`, little-endian:
```
[0..3]  = param
[4..7]  = 1
[8..11] = value (bool: 1/0)
```
→ `setParameter(5, buf)` → `checkReturnValue(rc)` → return 0.

### `getIntParam(int param)` / `getBoolParam(int param)` (protected)

`buf[12]`:
```
[0..3] = param
```
→ `getParameter(param + 5, buf)` → `checkReturnValue(rc)` → return `buf[0..3]` (int, little-endian);
`getBoolParam` returns `int > 0`.

---

## 4. DsParams channel (`setDapParameter` / `getDapParameter`)

### 4.1 `setDapParameter(int profile, int param, int[] values)` — `setParameter(5, buf)`

```
buf length = (values.length + 4) * 4
[0..3]   = 0x01000000
[4..7]   = values.length + 1
[8..11]  = profile
[12..15] = param
[16..]   = values[0..] (each int32 little-endian)
```
Bounds:
- `profile < 0 || profile >= mNumOfProfiles` → log + `throw new IllegalArgumentException()` (no message).
- `isMonoSpeaker() && param == 102` (DolbyVirtualSpeakerVirtualizerControl) → `throw new UnsupportedOperationException()` (no message).

### 4.2 `setDapParameter(int param, int[] values)` — uses `getProfile()` as the profile (same as above)

### 4.3 `getDapParameter(int profile, int param)` — `getParameter(cmd, buf)`

```
len = kParamToLen[param] (not found → NullPointerException → len = 1)
buf length = (len + 2) * 4
cmd = (param << 16) + 0x01000005 + (profile << 8)
getParameter(cmd, buf) → checkReturnValue → return the first len int32 read from buf (little-endian)
```
Bounds: `profile` illegal → `IllegalArgumentException`.

### 4.4 `getDapParameter(int param)` — uses `getProfile()`

### 4.5 `kParamToLen` (complete content, one entry only)

```
{ 110 → 20 }        // the 20 bands of GraphicEqualizerBandGains
```
Any other param is not found → `len = 1`.

---

## 5. `DsParams` enum (constant table)

| ordinal | name | paramId | DAP2 name (for toString) |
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

- `DAP2_PARAM_NAMES` = `{"null","vdhe","vspe","dvle","ieid","deon","geon","iea","dea","ded","gebg","beon"}`, index = id-100 ([0]="null" placeholder).
- `toInt()` returns the paramId; `toString()` returns the DAP2 name.
- `kParamToLen` (public static final Map) see section 4.5.
- Constructor: standard Java enum `private DsParams(int id)`; **do not hand-write a 3-arg constructor** (javac adds name/ordinal).
- `params` (private static final array) and `$VALUES` are in the same order and content; there is no read site in the class, it may be omitted (keep it if you want an exact match).

---

## 6. Each public method (protocol mapping)

> The "command word" column is the `setParameter`/`getParameter` key; "buf" is the little-endian int32 layout.

| Method | overload / command word | buf layout | return / bounds |
|---|---|---|---|
| `setDsOn(boolean)` | `setBoolParam(0, on)` → setParameter(5,[0,1,on]); and `setEnabled(on)` (**only when** `ro.dolby.music_stream != "true"`) | 12 bytes | — |
| `getDsOn()` | `getBoolParam(0)` → getParameter(5, [0]) | 12 | `>0` |
| `getProfile()` | `getIntParam(0x0a000000)` → **`getParameter(0x0a000000+5, buf[12])`, read back buf[0..3]** (same as section 3 `getIntParam`) | 12 | int |
| `setProfile(int p)` | first check `0<=p<mNumOfProfiles` → `setIntParam(0x0a000000, p)` | 12 | out of range IAE |
| `getNumOfProfiles()` | `getIntParam(0x03000000)` | 12 | int |
| `isMonoSpeaker()` | `getBoolParam(0x0d000000)` | 12 | bool |
| `getProfileName(int p)` | first `getProfileNameLength`: `getParameter((p<<16)+7, buf[4])` read len; then `getParameter((p<<16)+6, buf[((len+4)>>2)*4])`; `new String(buf,"UTF-8").split("\\s+")[0]` | see left | out of range IAE; `UnsupportedEncodingException` declared and rethrown |
| `setIeqPreset(int p, int preset)` | preset range `0..3` (out of range IAE); `setDapParameter(104, [preset])` (**the profile argument is NOT read!** the (I[I) overload → getProfile()) | section 4.1 | out of range IAE |
| `getIeqPreset()` / `(int p)` | `getDapParameter(p, 104)[0]` | section 4.3 | int |
| `setDialogEnhancerEnabled(p,bool)` | `setDapParameter(p, 105, [v?1:0])` | section 4.1 | — |
| `setDialogEnhancerAmount(p,int a)` | range `0..16` (out of range IAE); `setDapParameter(p, 108, [a])` | section 4.1 | out of range IAE |
| `getDialogEnhancerEnabled()` / `(p)` | `getDapParameter(p,105)[0]!=0` | section 4.3 | bool |
| `getDialogEnhancerAmount(p)` | `getDapParameter(p,108)[0]` | section 4.3 | int |
| `setHeadphoneVirtualizerEnabled(p,bool)` | `setDapParameter(p,101,[v?1:0])` | section 4.1 | — |
| `getHeadphoneVirtualizerEnabled()` / `(p)` | `getDapParameter(p,101)[0]!=0` | section 4.3 | bool |
| `setSpeakerVirtualizerEnabled(p,bool)` | if `isMonoSpeaker()` → `UnsupportedOperationException`; else `setDapParameter(p,102,[v?1:0])` | section 4.1 | mono throws |
| `getSpeakerVirtualizerEnabled()` / `(p)` | `getDapParameter(p,102)[0]!=0` | section 4.3 | bool |
| `setVolumeLevelerEnabled(p,bool)` | `setDapParameter(p,103,[v?1:0])` | section 4.1 | — |
| `getVolumeLevelerEnabled(p)` | `getDapParameter(p,103)[0]!=0` | section 4.3 | bool |
| `getGeqBandGains(p)` | `getDapParameter(p,110)` → len=20 (kParamToLen) | section 4.3 | 20 ints |
| `setGeqBandGains(p,int[] gains)` | `gains==null || gains.length!=20` → `IllegalArgumentException("setGeqBandGains, invalid number of elements for Equalizer Baind gains")` (the typo "Baind" is in the original) | section 4.1 | out of range IAE |
| `resetProfileSpecificSettings(p)` | check p → `setIntParam(0x0c000000, p)` (synchronized) | 12 | out of range IAE |
| `isProfileSpecificSettingsModified(p)` | check p → `getParameter((p<<16)+0x0b000005, buf[12])` → `int>0` | 12 | out of range IAE |
| `setRotationParam(int param, int value)` | `setParameter(5, [param,1,value])`, **no check**, always returns 0 | section 3 | — |
| `hasControl()` | `try { checkState("hasControl()"); return super.hasControl(); } catch (IllegalStateException) { Log.w(...); return false; }` | — | — |
| `isInitialized()` | `try { checkState("hasControl()"); return true; } catch (IllegalStateException) { Log.w(...); return false; }` | — | **note it passes "hasControl()"** |

### 6.1 About `checkState(String)`

- It is a hidden API of `AudioEffect`; when `checkState` throws `IllegalStateException`, `hasControl()/isInitialized()` return false.
- `hasControl` calls `super.hasControl()`; `isInitialized` just `return true` (no super call).

### 6.2 Thread safety

- `setDapParameter` (both overloads) and `resetProfileSpecificSettings` are `synchronized` (instance lock);
  `getDapParameter` is not (per the stock); `setIntParam/setBoolParam/getIntParam/getBoolParam` are not either.
- Just call serially on the **same instance**; no extra class lock needed.

### 6.3 `getProfileName` encoding and bounds

- First query `(p<<16)+7` for the length `len`; then query `(p<<16)+6` for a buffer `buf` of `((len+4)>>2)*4` bytes.
- Then **convert the whole `buf` to a string**: `new String(buf, "UTF-8")` (no offset, no truncation),
  then `split("\\s+")[0]` takes the part before the first whitespace. It is **not** "take the first len bytes, cut at NUL".
  (Disassembly proof: `02429a new-instance String` / `0242a2 String.<init>([B,String)` use the whole v0 array;
  `0242ac split` / `0242b6 aget-object [0]`.)
- The buffer may contain `\0` padding: `new String(buf)` turns it into `\u0000` characters; `split("\\s+")[0]` keeps what is before the whitespace/end,
  so if there is a trailing `\u0000` the returned string may carry it. **To match the stock, use the whole buf + split**;
  using "first len bytes + cut at NUL" usually gives the same result on this device (`len` comes from getProfileNameLength),
  but strictly it is not the stock behaviour ([unverified] whether it matches on other ROMs).
- Out of range p → `IllegalArgumentException`; `UnsupportedEncodingException` is declared and rethrown as is (not swallowed).

---

## 7. Constants / strings summary (for the implementer to check)

- `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING`: the two UUIDs in section 1.
- `ro.dolby.mod_uuid` (default `"false"`), `ro.dolby.music_stream` (default `"false"`).
- Command words: `5` = SET/GET common (`setIntParam`/`getIntParam` also use 5; `getIntParam`'s key = param+5);
  `0x01000000` = DAP SET header; `0x01000005 + (profile<<8) + (param<<16)` = DAP GET combined command word;
  `(p<<16)+6` = name, `(p<<16)+7` = name length; `0x0a000000` = profile, `0x03000000` = numProfiles,
  `0x0d000000` = mono, `0x0c000000` = resetProfile, `(p<<16)+0x0b000005` = isProfileSpecificSettingsModified.
- Log tag: `"DolbyAudioEffect"`; `Log.w` text `"no access to DolbyAudioEffects"`.

---

## 8. [Unverified] and uncertain items

- "`kParamToLen` has only the 110→20 entry" comes from the measurement of `DsParams$1` (`put(110,20)`); the rest fall through the NPE path with `len=1`.
- Whether each element of the `int[]` returned by `getDapParameter` is "read back as is" (no bit conversion) — read back as little-endian by `byteArrayToInt32Array`, **not verified on other ROMs**.
- `setDsOn`'s `super.setEnabled(on)` is only called when `ro.dolby.music_stream != "true"` (logic per disassembly); the property's default may differ on other ROMs → behaviour may differ [unverified].
- The full text and argument formatting of the `Log.e` calls inside the methods are not in this table (they do not affect the protocol).

---

## 9. Acceptance (check against this after writing; see PROVIDER_INTERFACE.md section 7)

1. After cold boot both DAP clients are daxservice, one of them Ctrl yes.
2. After switching, `getDolbyStatus` returns the new profile.
3. Log `hb … dsp=1 broken=0 blk=increasing` (there is gain).
4. `v353_ctrl_diag.sh F1` / `dolby_selfcheck.sh` pass.
