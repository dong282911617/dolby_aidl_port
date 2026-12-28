# V336/B line termination note (2026-12-24)

**Status: terminated, will not be pursued. v4final is the final release.**

Reason this file is kept: to avoid re-doing the research later. If you see this line, read this file first before deciding to restart it.

---

## 1. What this line was originally meant to do

Rewrite all HIDL code inside the stock Dolby 1.0.5 (symbols, ABI, vtables, slot tables, virtual functions) in AIDL terms, with the goal "zero HIDL at runtime, zero hidl wording in the symbol table".

## 2. Why it stopped

### 2.1 Benefit and cost out of proportion

**Only benefit**: no more hidl-like symbol names in `nm -D libswdap.so`.

**Cost**:
- about 18 machine-code call sites in the stock `libswdap.so` would have to be changed
- each one verified byte by byte
- the failure mode on a real device is subtle (the reviewer's words: "one wrong byte and it only crashes on some SET_PARAM path")
- effort estimated at 1.5–2× v4final (optimistic 1–2 weeks, pessimistic 3–4 weeks, no guarantee)

**Zero functional benefit**: sound, gain, stability and cross-device compatibility are all unchanged.

### 2.2 Key correction: cross-device compatibility is unrelated to HIDL

**Earlier misjudgement**: "if everything is AIDL and there is no HIDL, cross-device compatibility is guaranteed".

**Actual conclusion (confirmed by the reviewer)**:

> Cross-device compatibility is **the same**. The coverage is decided by the **effect AIDL version + bionic/linker rules**,
> **not by the HIDL bridging method**.

Three factors that decide cross-device compatibility:

| Factor | v4final status |
|---|---|
| the effect HAL's AIDL version (V2/V3/V4…) | handled by the three V2/V3/V4 variants |
| linker namespace rules (may change with each major version) | unrelated to the HIDL rewrite, unavoidable for any approach |
| whether `libbinder_ndk` / AIDL types are still available | unrelated to the HIDL rewrite |

**The 120 HIDL symbols in v4final are empty implementations** — no hwbinder thread, no connection, no added latency at runtime. Deleting them does not widen the compatible device range by one bit.

---

## 3. Technical facts confirmed during the research (valuable, kept for the record)

### 3.1 The HIDL surface of libswdap (measured)

```
21 HIDL imported symbols:
  1  IDms::tryGetService  → .rela.plt (the only one resolved by name)
  20 IDmsCallbacks/IBase  → R_AARCH64_ABS64 data relocations, fill DlbEffCallbacks vtable default implementations
                               nobody calls them in-process (BIND_NOW, only requires the symbol to exist)
```

### 3.2 IDms method slot table (measured, from 0x68)

```
0x68 registerClient          0xb0 getProfileNameLen
0x70 unregisterClient        0xb8 getProfileName
0x78 hasDecCP (to re-check)  0xc0 getAvailableTuningDevicesLen
0x80 isMonoInternalSpeaker   0xc8 getAvailableTuningDevices
0x88 getDapEnabled           0xd0 getSelectedTuningDevice
0x90 isSharedParam           0xd8 setSelectedTuningDevice
0x98 getStoredParams         0xe0 setActiveDevice
0xa0 setDapParam             0xe8 getActiveDevice
0xa8 getDapParam             0xf0 setChannelCount
                             0xf8 getChannelCount
```

**Note**: an earlier misjudgement had it starting at 0x80 (three RELATIVE slots counted extra), corrected.

### 3.3 Versions of libswdap

Three copies circulate, **the code section is identical (0 differing lines)**, only the dependency table and symbol names differ:

| md5 | source |
|---|---|
| `bc32b213…` | stock 1.0.5 package `system/vendor/lib64/soundfx/` |
| `a65865b0…` | the module's current copy (`libgpro_*` renamed version) |
| `43a99c6d…` | `Y_baseline/`, `re_1.0.5/src/` historical version |

**This proves "pin a single md5" is not workable** — if plan B were ever done, the guard would have to be structural verification, not md5.

### 3.4 Other measured findings

- `tryGetService("default", false)` — the service name and bool argument (confirmed from the literals)
- `onDapParamUpdate` @ `0xabbc4`, GLOBAL exported, can be dlsym'ed
- before `registerClient` there is `ldur x8, [x8, #-0x18]` (virtual base offset), showing virtual inheritance is used
- `EffectContext->[0]` has another separate vtable object (slots 0x08–0x60), not IDms, probably a Dolby-internal interface
- the `process()` hot path has 3 IDms blr calls, all inside conditional branches, none unconditional

### 3.5 Disassembly assets (keep, do not delete)

`/sdcard/dolby-port/re_1.0.5/` (729.9 MB) contains the complete 1.0.5 disassembly:

```
asm/24_...soundfx_libswdap.so.asm   6.0 MB / 175,503 lines (with PLT annotations)
asm/14_...libdlbdsservice.so.asm    2.9 MB / 61,502 lines
asm/16_...libdmsiface.so.asm        1.0 MB / 19,738 lines
asm/17_...libhidlbdlb.so.asm        4.2 MB / 89,257 lines
+ callgraph/*.csv (caller/callee addresses and call types)
+ src/ (original .so files)
```

**These assets are the starting point for any future re-research; do not disassemble again.**

---

## 4. If it is ever restarted, where to start

1. Read this file first and confirm the motive is still "clean symbol table" (if so, better not do it)
2. If the motive becomes "actual functional benefit", re-evaluate
3. Technical starting points:
   - disassembly assets in `re_1.0.5/`, no need to redo
   - slot table in section 3.2 of this file
   - phase 1 evidence in `v336/phase1/` and `v336/phase1b/`
   - the reviewer's plan in `v338/V338_REPLY.md`, `v339/V339_REPLY.md`
4. **The guard must be structural verification + signature bytes, not md5**

---

## 5. Current main line

**v4final (v3.9.8-v4final / 30822) is the final release.**

- module: `/data/adb/modules/dolby_aidl_port`
- final package: `dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip`
- md5: `313e9a513b3b1db1a1bf640c8bd01525`
- status: accepted on the G100, DSP normal (`dsp=1 broken=0`), UI DB 10 rows no duplicates

**No new module package will be released**, unless the A/B recording or the final snapshot finds a problem.

---

## 6. Preservation list (the user asked to keep everything)

```
/sdcard/dolby-port/v336/     plan document and phase 1 receipt
/sdcard/dolby-port/v337/     the reviewer's review
/sdcard/dolby-port/v338/     plan B design
/sdcard/dolby-port/v339/     slot corrections
/sdcard/dolby-port/re_1.0.5/ full 1.0.5 disassembly (729.9 MB)
```

**The user explicitly asked: keep everything, in case it is needed later.**
