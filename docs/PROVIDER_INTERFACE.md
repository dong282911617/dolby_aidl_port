# PROVIDER_INTERFACE — interface and behaviour of the provider / daemon

This file **contains no implementation code**; it only describes the interface (class names, method signatures, constant values, behaviour boundaries). Its purpose is to let other developers know what the provider/daemon depends on, what is missing when something fails, and why a few classes are not published as source.

Audience: implementers of `src/provider/` (`DolbyProvider.java`, `DolbyEffectProxy.java`, `v5|v6/GeqPresetDefinition.java`),
`src/daemon/` (`DolbyDaemon.java`), `src/dms/` (`dolbydmsd.cpp` etc.).

---

## 0. First, one thing: four classes are not in the repository

| Class (one copy in provider, one in daemon) | Lines | Status |
|---|---|---|
| `com.dolby.daxservice.DolbyAudioEffect` | 642 / 649 | **not published** (a function-by-function port of the stock daxService.apk) |
| `com.dolby.daxservice.DsParams` | 176 / 176 | **not published** (a function-by-function port of the stock daxService.apk) |

- These two classes are **rewritten function by function 1:1** from the disassembly (`dexdump -d`) of the stock `daxService.apk`:
  methods, fields, constants and protocols are all from the stock lib. **Legally it is a derivative of the vendor's closed-source code** — so it is not in the repo.
- Published: `DolbyProvider.java`, `DolbyEffectProxy.java`, `DolbyDaemon.java`,
  `v5/v6/GeqPresetDefinition.java`, `src/dms/*.cpp` (all written by us).
- **Impact on developers**: from this repo alone you **cannot build** the provider APK / the complete daemon jar.
  - Full functionality → implement `DolbyAudioEffect` yourself following this document (protocol in sections 2/3), or
  - take the existing `dolbyprovider.apk` from a released v4final module (no recompile needed).
- **It does not affect: install success, whether there is gain, whether the UI shows "loading"**. Those three are about deployment/timing, see section 5.

---

## 1. Class relations (who calls whom)

```
provider process (com.dolby.daxservice.dolbyprovider)
  DolbyProvider (ContentProvider)            ← public (src/provider/DolbyProvider.java)
    └─ DolbyEffectProxy                       ← public (self-written; local socket proxy to the root daemon)
         └─ (socket) ─→ daemon process (com.dolby.daxservice.DolbyDaemon, public)
                            └─ DolbyAudioEffect (in daemon)   ← not published (stock port)
                            └─ DsParams                       ← not published (enum table)
  Old path (before v4final): provider newed com.dolby.daxservice.DolbyAudioEffect(0,0) directly,
  now changed to the same-package DolbyEffectProxy (DolbyProvider.java:16 comment).
```

- In `DolbyProvider.java`, `import com.dolby.daxservice.DolbyAudioEffect` is **commented out** (since S191, `DolbyEffectProxy` is used).
- `DolbyDaemon` creates the `AudioEffect` instance inside the root daemon process (the framework hidden API is only usable in a root process).

---

## 2. `DolbyAudioEffect` interface (the part you must implement yourself)

`public class DolbyAudioEffect extends android.media.audiofx.AudioEffect`

### 2.1 Static

| Item | Value |
|---|---|
| `EFFECT_TYPE_DOLBY_AUDIO_PROCESSING` | `9d4921da-8225-4f29-aefa-5f7279756b69` (when `SystemProperties.get("ro.dolby.mod_uuid","false")` is `"true"`)<br>`9d4921da-8225-4f29-aefa-39537a04bcaa` (otherwise) |
| constructor | `DolbyAudioEffect(int priority, int audioSession)` |

(`EFFECT_TYPE_NULL` and the `AudioEffect` constructor are provided by the framework; `checkState(String)` is a hidden API and needs the target ROM's framework stub.)

### 2.2 Methods (public)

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

(`DolbyAudioEffect.java` has 46 methods in total: 8 direct + 38 virtual; the public list above is the interface surface.)

### 2.3 Behaviour boundaries (stock evidence, nothing invented)

- Interaction with the framework uses only the two overloads **`AudioEffect.setParameter:(I[B)I` / `getParameter:(I[B)I`**
  (int + byte[], not the byte[]-only version), 4 sets and 6 gets in total. The buffer is "4-byte command word + a few int32 arguments";
  the command word length is always 5.
- No native methods, no file writes, no `Runtime.exec`.
- Parameter dispatch: the `DsParams` paramId is converted to the corresponding 4CC command (e.g. `dplp`, `dvla`, `ieql`) and written into the buffer.

---

## 3. `DsParams` enum (constant table)

`public enum com.dolby.daxservice.DsParams` (11 constants, `toInt()` is the paramId):

| ordinal | constant name | paramId |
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

`DAP2_PARAM_NAMES` (for toString, index = id-100):
`null, vdhe, vspe, dvle, ieid, deon, geon, iea, dea, ded, gebg, beon`.

`kParamToLen`: Map<paramId(int), parameter length(int)>.

> Implementation hint: the stock `DsParams` constructor is the standard enum `private DsParams(int id)`, in dex it is
> `(Ljava/lang/String;II)V` (javac adds name/ordinal automatically). **Do not hand-write a 3-arg constructor**, the constant argument count would not match.

---

## 4. Other public classes (source already in the repo)

| Class | Purpose |
|---|---|
| `DolbyProvider` | ContentProvider; `query()`/`call()` handles `dolby_*` URIs (status/profile/eq etc.); holds a `DolbyEffectProxy` |
| `DolbyEffectProxy` | synchronous local-socket (`LocalServerSocket`) proxy to `dolbyd` (`com.dolby.daxservice.DolbyDaemon`) |
| `DolbyDaemon` | root daemon, creates the `DolbyAudioEffect` instance, serves socket requests |
| `v5/v6 GeqPresetDefinition` | for the original DolbyUI's ObjectInputStream deserialization (same package name / same serialVersionUID) |
| `dms/*.cpp` | `dolbydmsd.cpp` (AIDL DMS B-layer service), `dms_poc.cpp`, `dmscli_test.cpp`, `vtable_probe.cpp` |

---

## 5. "DMS idle / UI loading forever / no gain" is unrelated to these 4 classes

Historical root causes (see `docs/KNOWN_ISSUES.md`, `docs/INSTALL_UNINSTALL.md`):

| Symptom | Real cause | What to do |
|---|---|---|
| **UI occasionally "loading", cannot switch profiles** | **the ROM's own `org.lunaris.dolby` (uid 1000, PERSISTENT) gets started again and takes the DAP effect control** (`Dolby is not under control`), unrelated to the source | cold reboot; **do not clear UI data**; when it recurs first run `scripts/v353_ctrl_diag.sh F1` to capture the state |
| **no gain / UI crash within ~4 minutes after boot** | HAL/engine init timing (normal, not a fault) | wait 2–4 minutes; or play a song first to let it initialise |
| **same-name package cannot install (INSTALL_FAILED_UPDATE_INCOMPATIBLE)** | same name, different signature (vendor signature vs your key) | `pm uninstall --user 0 <package>` then install |
| **APK cannot install (permission/SELinux denied)** | manual `pm install` without `chcon apk_data_file` | use the module scripts (they chcon automatically), do not install by hand |
| **DMS idle** | the chain between `libdlbdsservice.so` (stock) and `dolbyprovider`/Y shim is not connected (deployment/SELinux/signature) | follow the README must-read items, run `scripts/v364_preflight.sh` first |

→ Removing the 4 java files **does not** increase the probability of these failures; they are governed by **deployment**, solved by the README must-read items + patch/.

---

## 6. Keep or publish: a decision record for the project maintainer

| Option | Consequence |
|---|---|
| **not published** (current) | the repo contains no vendor logic → no DMCA takedown; developers implement `DolbyAudioEffect`/`DsParams` themselves per sections 2/3, or use the existing provider APK. **Does not affect install/gain/UI** |
| **published** | developers can build the complete provider APK without rewriting; but these two classes are a function-by-function copy of vendor code, **with takedown risk (DMCA)**; litigation probability low but non-zero. This is what very few companies would do, but the risk is borne by the repo owner |

**Recommendation**: keep them unpublished; `docs/` provides the interface (this file) + `patch/` provides patches for the stock APKs + `patch_ui_version.py` +
the b-class recipes in `docs/B_RECIPES.md` + the sha256 ledger in `docs/FILE_ORIGINS.md` + `scripts/v364_preflight.sh`.
That way others "do not fail" without vendor code in the repo.

**Status (2026-12-27)**: done as recommended — the 4 classes have been moved out of the repo (backed up outside the repo in
`/sdcard/dolby-port/PRIVATE_NOT_FOR_GITHUB/platform/{provider,daemon}/`); only this interface description remains in the repo.

---

## 7. Acceptance checklist (after implementing `DolbyAudioEffect` yourself, check item by item)

After writing it, check the table below; all 4 must pass for equivalence. Commands run on the device (root / KernelSU).

| # | Check | Command (read only) | Pass criterion |
|---|---|---|---|
| 1 | after cold boot the DAP effect has 2 clients, both daxservice, one of them Ctrl yes | `dumpsys media.audio_flinger \| grep -A3 -i 'DolbyDapAidl\|DAP'` or `sh /data/adb/modules/dolby_aidl_port/health_check.sh` | `Clients: 2`; both uids are `com.dolby.daxservice`; one `Ctrl yes`, the other `Ctrl no` (`Priority 0 Ctrl yes` + `Priority -1 Ctrl no`) |
| 2 | after switching profile `getDolbyStatus` returns the new profile | tap the UI to switch (or `sh /data/adb/modules/dolby_aidl_port/setmode.sh <0..4>`) then `dumpsys package com.dolby.daxservice.dolbyprovider \| grep -i status` or `content query --uri content://com.dolby.daxservice.dolbyprovider/3/dolby_status` | returned profile number = the profile just switched to; not stuck at the old value |
| 3 | engine log has gain data, `dsp=1` | `logcat -d -s DolbyDapAidl` (or the heartbeat log under `/data/local/tmp/`) | `hb ... dsp=1 broken=0 blk=<increasing>`; while playing audio `blk` grows |
| 4 | overall verdict | `sh /data/adb/modules/dolby_aidl_port/scripts/v353_ctrl_diag.sh F1` (or `sh /data/adb/modules/dolby_aidl_port/dolby_selfcheck.sh`) | runs without error, `Dolby` is "controllable" (Ctrl yes belongs to daxservice); if `Dolby is not under control` appears, another process (commonly `org.lunaris.dolby`) took it, **cold reboot** and check again |

**Notes**:
- In check 1, "2 clients, one of them Ctrl yes" is the normal state of v4final measured on the G100 (snapshots B/C of `KNOWN_ISSUES.md` item 10).
- In check 3, `dsp=1` is the effect master-switch flag, **not** a hardware DSP — this module runs CPU software processing (see `TECHNICAL.md`).
- Before acceptance run `scripts/v364_preflight.sh`, and test 2–4 minutes after boot (the HAL is not ready early in boot; no gain then is normal timing).
- If check 1 shows fewer than 2 clients, or check 3 shows `broken!=0` or `blk` not growing: check `KNOWN_ISSUES.md` and `INSTALL_UNINSTALL.md` first, do not change code.
