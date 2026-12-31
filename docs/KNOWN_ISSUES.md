# Known issues (KNOWN_ISSUES)

Version: v3.9.8-v4final (30822)
Verification environment: moto g100 (portov) / LineageOS 23 / Android 17 (SDK 37)

---

## 1. UI sometimes creates duplicate device rows on first DB build → switches / EQ not saved

**Symptom**: after the first install of the module, the UI database `device_settings` / `device_profile_settings`
shows **duplicate device rows**, so profile switches or EQ changes snap back after leaving and re-entering.

**Measured**:

| Version | UI DB rows | Duplicate |
|---|---|---|
| cand2 | 15 rows | **yes** |
| v4final | 10 rows | no |

**Hypothesis**: when the UI builds its DB the first time it inserts by device identifier, and the same device is judged twice. [Inference, see `V323_ISSUE_LUNARIS_NOT_ISOLATED.md`]

**Workaround**: clear the Dolby UI data once (Settings → Apps → Dolby → Storage → Clear data).

**Status**: not fixed at the root; on v4final EQ saving measured normal (see `TEST_REPORT.md` section 3, test 4).

Evidence: `v324/PRE_DOCS/SNAP.txt`, `v324/FINAL_20261224/UIB/`, `V323_ISSUE_LUNARIS_NOT_ISOLATED.md`

---

## 2. V2 / V3 variants are build-verified only

V2 (effect-V2_types-V3) and V3 (effect-V3_types-V4) only got build-level checks:

```
NEEDED = 6 OK
no NSt3__1 OK
exported symbols identical before and after strip OK
debug sections 0 after strip OK
```

**Never measured on a device with the matching HAL version** [unverified]. On a non-G100 device the
installer may pick V2/V3; there is no on-device verification behind that.

Evidence: `v327/C327_GEN.txt`, `v327/C328_GATE.txt`, `v324/C330_PACK.txt`

---

## 3. Verified only on the G100

Everything other than moto g100 (portov) / LineageOS 23 / Android 17 is [unverified].
Other devices with the same SoC are equally [unverified].

---

## 4. daxservice crash count in the cold-boot background limit

**Measured (2026-12-24 final state snapshot)**:

```
-- daxservice crash count (crash buffer)
count=0
```

The daxservice-related crash count in the crash buffer is **0**.

**Not tested**: crash behaviour during the cold-boot window (first 60 seconds after boot) was not counted separately.

---

## 5. The daily 00:04–00:43 CheckinSchedulerService crashes are unrelated to this module

A daily check crash of a ROM-built-in component at a fixed time early in the morning; unrelated to this module.

Evidence: crash buffer records in the historical snapshot (`v324/PRE_DOCS/SNAP.txt`)

---

## 6. ROM Dolby library md5 changes after Lunaris is re-enabled

**Symptom**: after uninstall, Lunaris is re-enabled and the ROM-side Dolby library md5 differs from before installation.

**Explanation**: this is normal after Lunaris is enabled (it writes/replaces files itself), not a change by this module.
**Whether it changes while the module is running** [unverified] (no periodic md5 comparison was done while the module ran).

Evidence: `C84_iso_restore.log`, `V322_UNINSTALL_2ND.md`

---

## 7. The reference device (stock) has no level logs; gain numbers are not comparable

The original Dolby 1.0.5 does not output any quantifiable gain data by design:

| Probe method | Result |
|---|---|
| logcat level fields | zero hits |
| audio_flinger parameter snapshot | chain status only, no levels |
| libdlbvol volume reading | always `1.000000`, **not the DAP gain** |
| ALSA mixer registers | no tinymix/amixer, no DAP node under `/proc/asound` |
| sysfs/proc parameter nodes | do not exist |
| DAP endpoint parameter cache log | count logs only, no parameter values |

**Conclusion**: numbers like the G100's internal 27.8× **cannot be compared across devices**. Only external recordings can compare the "on−off" difference.

Evidence: `G75_GAIN_FEASIBILITY.md`, `G75_GAIN_PROBE.sh`

---

## 8. Missing listener libraries: shown as registered ≠ instantiated

The reference device (stock 1.0.5) reports 5 listener libraries not found in `EffectsConfig`,
written by the vendor as `library="removed"`:

```
dlb_music_listener / dlb_ring_listener / dlb_alarm_listener
dlb_system_listener / dlb_notification_listener
```

**G100 side measured (2026-12-24, `v332_listener_check.sh`)**:

```
config: /vendor/etc/audio/sku_parrot/audio_effects_config.xml
  <library name="dvl" path="libdlbvolaidl.so"/>
  dlb_music_listener / dlb_ring_listener / dlb_alarm_listener
  / dlb_notification_listener  → library="dvl"

library file: ROM-bundled /vendor/lib64/soundfx/libdlbvolaidl.so (410,720 B) exists OK
this device's EffectsConfig listener error count = 0
```

**G100 differs from the reference device**: the G100's 4 listeners point to the ROM-bundled `libdlbvolaidl.so`;
the file exists and loads without errors. On the reference device they are written `removed` and the libs are missing.

**"Shown as registered ≠ instantiated"** is a reference-device phenomenon: the XML declares the effect name but the library is missing, so no instance is really created. Not applicable to the G100.

**Impact**: only the "per stream type (music/ring/alarm/notification/system) tuning" layer; **does not affect the DAP main chain**.
On the G100, profiles, the surround virtualizer and the volume leveler all measured working.

**Fixed?**: no. The reference device is missing a listener implementation the vendor did not ship; the G100 side is fine as it is.

Evidence: `G75_GAIN_FEASIBILITY.md`, `v324/V332_listener.txt`, `v332_listener_check.sh` output

---

## 9. A/B recording comparison not done yet

**Status: pending.**

The on/off recording comparison between the reference device and the G100 has not been run; **no equivalence conclusion is drawn**.
The test tone `ab_pink_30s.wav` has been generated; procedure in `AB_TOMORROW_CHECKLIST.md`.
If the reference device is not a G75, note the model in the result; do not apply the G75 conclusion.

---

## Other notes

- After boot you must open the Dolby UI once, otherwise daxservice does not start and there is no effect.
- Do not enable several Dolby modules at once; the installer detects conflicts and SKIPs.
- Uninstall needs two reboots as described; it takes effect after the wrap-up finishes, see `INSTALL_UNINSTALL.md`.
- The G100's CSD (sound level dose) has `mEnableCsd=false`, no reading; does not affect module function.

---

# 2026-12-25 addendum (measured updates; the lines above are kept unchanged)

## 10. Dolby UI occasionally "loading" and cannot switch profiles (occasional, cold reboot recovers, root cause not fully located)

**Symptom**: the Dolby UI shows the profile list (default "Smart Audio"), but tapping to switch a profile or the switch shows
"loading" and gets stuck — cannot switch. The DSP itself is fine (`DolbyDapAidl: hb ... dsp=1 broken=0`).
In the log, daxservice's `DolbyAudioEffectHelper` waits about 1 second and reports
`setDolbyProfile() Dolby is not under control`; `DolbyProvider: update(), unable to update speaker_surround_virtualizer` is the same cause.

**Measured evidence (three V352 snapshots, 2026-12-25)**:

| Snapshot | DAP effect clients (audio_flinger) | UI |
|---|---|---|
| A fault state (before reboot, 17:49) | **only 1: pid 4112, uid 1000, Priority 100, Ctrl yes**; daxservice has no handle | ❌ "loading" |
| B after cold boot, UI not opened (17:57) | daxservice pid 4139: `Priority 0 Ctrl yes` + `Priority -1 Ctrl no` | — |
| C after opening the UI and switching (17:59) | same as B | ✅ profile switch / surround / volume leveler all work |

- That pid 4112 is confirmed via `/proc/4112/cmdline` to be **`org.lunaris.dolby`**
  (`/proc/4112/status`: Name `g.lunaris.dolby`, Uid 1000).
  The package has `sharedUser=android.uid.system`, `pkgFlags=[SYSTEM HAS_CODE PERSISTENT ...]`,
  `codePath=/system_ext/priv-app/LunarisDolby`, normally `enabled=3`.
- **Ruled out**: mount namespace / the "uninstall module" switch (both UI and daxservice turned off, no effect),
  USB routing (output was speaker at the time), clearing UI data (no effect), the replenish module (only does resetprop).
- **Inference [speculation]**: Lunaris is a system persistent process and may have been started by the system before `pm disable-user`
  and grabbed the DAP effect handle (uid 1000, Priority 100 first), so that the later daxservice can only get a read-only handle;
  after a reboot Lunaris no longer holds it and daxservice gets control.
  **This causality is not finally proven** (the scene was not captured at reproduction time; `v353_ctrl_diag.sh` is ready, run it next time it reproduces).

**Temporary workaround**: when it happens **cold-reboot the phone** (B/C prove it works). **Do not** clear the UI data again
(clearing data this time actually led to the cannot-switch state). **Do not** kill processes.

**Not fixed until reproduced**: recorded honestly as "occasional, cold reboot recovers, cause not located".

---

## 11. Engine output ceiling 32764 (not 32767)

In the stress tests (C1–C6 etc.) with high-level input, `pkOut` was **exactly 32764 in 104 of 110 heartbeats**,
32767 never appeared. So the engine has an internal output ceiling (limiting or saturation — the number alone cannot tell),
it is not "no clipping". The −20 dBFS pink noise used for A/B does not hit the ceiling (pkOut about 13,234).
The final wording follows the T2 level sweep (see TEST_REPORT).

---

## 12. The device row is normal, not a bug (addendum to 1)

The Dolby UI database `device_settings` once showed a 3rd row:

```
uid | deviceId      | deviceType | currentProfile
3   | 13211_14855   | 67108864   | 2
```

- `67108864 = 0x4000000 = AUDIO_DEVICE_OUT_USB_HEADSET`
- `13211_14855 = 0x339B_0x3A07` = the USB audio device's VID/PID
- i.e. a device row the UI created for a **USB headset** (a USB headset was plugged in after the A/B work), **normal**.
- After three cold boots it stays at 3 rows, no longer growing.

---

## 13. Disabling the module ≠ restoring Lunaris

- In the KSU manager **tapping only "disable" does not restore Lunaris** (`org.lunaris.dolby` stays `enabled=3`).
- Only **tapping the module's "action" button** or **uninstalling** restores it (measured: tap "action" → `enabled=1`).
- While disabled two Dolby icons appear on the home screen: Lunaris (system) and Moto Dolby UI
  (`/data/app/~~…/com.motorola.dolby.dolbyui…/base.apk`, a user app; disabling the module does not remove it),
  the latter is inactive then. Only uninstall cleans it up.
- Correct order: tap "action" (restore) in the manager → disable (or uninstall) → reboot.

---

## 14. Not measurable / unverified by this method (addendum to 3 and 7)

- **≤100 Hz**: a phone microphone + 30 cm recording barely captures it (OFF absolute level −42~−57 dB relative to 1 kHz),
  the low-frequency body comparison is **not measurable with this method**; subjective note: the G75 bass is fuller.
- **USB-C headphones / Bluetooth**: both **not tested** (the USB headphone path to be tested after the UI issue is fixed).
- **V2/V3 variants**: build-verified only, not run on a device with the matching HAL version.
- **Other devices / platforms**: all [unverified]; only AIDL effect HAL (Android 15+), only arm64-v8a.

---

## 15. Games (Honor of Kings)

See the correction under section 16 (2026-12-25 dumpsys measurement).

---

## 10-addendum (2026-12-25 evening, the tester adds; awaiting the reviewer's ruling)

**The timeline of the trigger is clearer (does not overturn 10, only adds)**:

| Time | Event |
|---|---|
| ~16:33 | disable module → reboot (DISABLED 16:35) → module does not run, Lunaris stays enabled=1 → at boot the system starts Lunaris and it gets DAP |
| ~16:40 | enable module → reboot (REENABLE 16:48) → at boot `iso_takeover --apply` at 16:41:04 records original=1 and does `pm disable-user` → enabled=3 |
| ~16:41 | **but `iso_takeover.sh --apply` only does `pm disable-user`, it does not kill the already-running Lunaris process** → the Lunaris started earlier (pid 4112, uid 1000) keeps holding the DAP control |
| 16:55–17:49 | daxservice gets nothing → `Dolby is not under control` → UI "loading" |
| 17:53 | reboot (Lunaris is enabled=3 now, cannot start at boot) → DAP goes to daxservice → normal |

**Evidence unrelated to zygisk enforce-denylist**: enforce was 1 from 16:17 to 20:02,
yet after the 17:53 reboot DAP/UI was normal; enforce affects LSPosed injection (dt2s, the gesture bar),
and has no overlap with the AudioEffect/DAP channel.

**Fix direction (not done, awaiting the reviewer)**: **cannot be solved by adding a kill / force-stop** (that masks the symptom,
not the cause; and the module itself has "never force-stop" as a principle, see the header comment of iso_takeover.sh).
The real root cause is not found yet — why an `enabled=3` PERSISTENT app is started by the system early in boot
and can get the DAP effect handle (uid 1000, priority 100); this needs `v353_ctrl_diag.sh` at the next reproduction
to capture the scene (`5_am_procs.txt`, `7_events_proc.txt` — the am_proc_start line) to answer.
**Temporary avoidance**: after a drill/restore do one more reboot (on the second boot Lunaris is enabled=3 and cannot start).

**All of the above is the tester's inference, no module change, no verified fix; wait for the reviewer's ruling.**

### 10-second addendum (the reviewer's ruling, 2026-12-25)

The failing session booted at 16:41 with Lunaris already enabled=3; DAP Client-4 (pid 4112 = org.lunaris.dolby, uid 1000,
Priority 100, Ctrl yes) appeared at 17:38:39, i.e. about 1 hour after boot. So it is **not a boot race**; it is suspected to relate to
clearing UI data / changing the KSU uninstall switch at the time [speculation, unproven].

(The "system starts Lunaris at boot" / "started early in boot" claims in the 10-addendum above are overturned by this new evidence;
the original text is kept, this paragraph prevails. The tester's events log was empty, so who started Lunaris was not captured.)

**Status: not fixed.** When it happens again: do not reboot, first run `v353_ctrl_diag.sh F1` to capture the state, then the user cold-reboots.

---

## 16. Dolby UI crashes / no gain for a short time after boot (normal timing, not a fault)

**Symptom (measured 2026-12-26)**: right after boot opening the Dolby UI crashes; Douyin etc. have no gain then.

**Measured**:

| Time | State |
|---|---|
| ~1 minute after boot (uptime about 60s) | tapping UI crashes; playback has no gain |
| **uptime about 4 minutes (258s)** | normal: HAL 13485, daxservice 15974, dolbyui 14968 |
| | DAP 2 Clients = 15974 (daxservice, Ctrl yes + Ctrl no) ✅ |
| | heartbeat `dsp=1 broken=0`, blk growing ✅ |

**Cause**: daxservice and the DSP engine are not up yet (boot timing); the UI and the effect chain are both unusable then.
**What to do**: **wait 2–4 minutes before opening the Dolby UI**; or play a song after boot and wait for it to initialise.
**Not** a fault, and no need to clear data or reboot.

---

## ⑱ Audio HAL dies alone → Dolby UI crashes / "loading" (auto-recovery by `dolby_guard.sh`)

**Symptom (seen once, 2026-12-31)**: the Dolby UI crashed on open; the provider threw `DolbyAudioEffect: set/get parameter error: -7` (`ERROR_DEAD_OBJECT`).
**Cause**: `audiohalservice.qti` died and was relaunched while AudioFlinger survived. The DAP effect was not recreated, so `daxservice` kept a dead handle. The stock app only watches AudioFlinger's death (`AudioServerWatchDog` → broadcast `audio_server_restarted`), not the HAL alone. The HAL crash itself: four tombstones on one device over 7 days (2026-12-25 to 12-31) show the same instruction, a null-vtable read in `AIBinder_getUserData` (`libbinder_ndk`) on an already freed/zeroed AIBinder object, reached from the system `audio.core` stubs (3 times: `IStreamOut_onTransact`, `onDump`×2) and once from `audio.effect` (`IEffect_onTransact`). No frame of our libraries is on any crashing stack and the library build-ids match the device, so it is not an ABI mismatch; but who frees the object is **not found**, and we have not shown that it happens without this module. The 2026-12-31 20:40 case was an `audioserver` → HAL `dump` call (`dump_from_audioserver`) about 60 s after boot.
**Root cause of "the stock recovery never ran" (found 2026-12-31, controlled experiment)**: killing the audio HAL on this ROM does restart `audioserver`, and the stock `AudioServerWatchDog` does send `audio_server_restarted` — but it sends it with the receiver permission `com.dolby.permission.DAXSERVICE`, which **nobody declares on the device** (daxservice declares and holds `dolby.permission.DAXSERVICE`, without the `com.` prefix). The system silently drops such a broadcast (no "Permission Denial" log), so the stock rebuild of the DAP effect never ran. Controlled test in a healthy state: no permission → delivered, rebuild OK; `--receiver-permission com.dolby.permission.DAXSERVICE` → **not delivered**; `--receiver-permission dolby.permission.DAXSERVICE` → delivered, rebuild OK. The stock system presumably declares that permission elsewhere, which our package does not carry over.
**Fix (v3.9.9, `patch/apply_patch.sh` step 2b)**: the watchdog's permission string is changed to `dolby.permission.DAXSERVICE`, which daxservice itself declares and holds; the patched daxService versionCode becomes 50107. `dolby_guard.sh` stays as a last-resort safety net.
**Verified on device (G100, 2026-12-31)**: with the patched daxService (50107) and the guard paused, `kill -9` on the audio HAL → `audioserver` and the HAL restart → the DAP effect was back (Effect count 2, `dolby_profile=2`, `eq_gain` normal) at the first 8-second sample and stayed so for 90 s, with no manual broadcast and no guard action. With the stock-patched 50106 the same test stayed broken for 3 minutes. A second, natural sample: an audio-HAL crash about 60 s after a boot (`AIBinder_getUserData` null in `audio.core` `onDump`, i.e. while the HAL was being dumped; not in our libraries) was also recovered by the stock rebuild. Not directly observed: the `DaxService` receiver's own log lines were absent in the 50107 capture (reason unknown), so the delivery is inferred from the A/B result, not seen in the log.
**What the module does now**: `dolby_guard.sh` (rev2) polls the provider (`/3/status`, `/3/profile/eq_gain/2`); after 3 consecutive bad polls (and uptime ≥ 3 min) it first sends the stock broadcast `audio_server_restarted`, and only if that does not help within 20 s it kills `daxservice` (it is restarted by the module). Rolling limit 6 actions/hour, 5-minute cool-down after a failed recovery, it never exits for good, and it logs every start/exit reason to `guard.log`.
**Verified on device (G100, 2026-12-31)**: `kill -9` on the audio HAL → provider bad → 3 polls → broadcast → recovered in 2 s (about 54 s after the kill); DAP effects back, `dolby_profile=2`, `eq_gain` normal, output gain ≈16–20x, `dsp=1 broken=0`. The `kill daxservice` second step was not reached in a healthy system (an earlier attempt hit it while the system was broken by an unrelated fault, so it is not a valid test of that step).
**If you see it**: wait about a minute; if it does not come back, `am broadcast --user 0 -a audio_server_restarted` does the same thing by hand.

---

## ⑰ The tuning DB (`dax_sqlite3.db`) is not shipped in this repository — what happens without it, and what we do now

**No tuning database is shipped here.** `dax_sqlite3.db` (61440 B) is Dolby/Motorola proprietary
tuning data (seven tables: `tunings`, `geq_presets`, `ieq_presets`, `device_tunings`, `profiles`,
`profile_endpoints`, `configuration`). Like `dax-default.xml` it is vendor asset and is not
redistributed. The repository carries only a **self-written empty-table schema**,
`dbfiles/dax_schema.sql` (seven `CREATE TABLE` statements, zero values).

### Question: with no such file in the package, does the stock DMS create it itself?

**Answer: no — and it never creates the tables either.** The stock lib only calls
`sqlite3_open_v2(…, 0x10006, 0)`, i.e. it creates a **0-byte file** when the DB is absent.
The lib does contain the table-creation code and exports `Provider::initDatabase()`, but
**nothing inside the lib calls it**. So "it will rebuild itself on install" is false.

### What we do now (verified on device)

The module ships `dbseed.sh` + `dbfiles/dax_schema.sql` + `dbset` (official SQLite 3.46.0 CLI).
When the DB is missing or 0 bytes, it creates the **empty tables on the device**; then the stock
`libdlbdsservice` fills all seven tables at start from **the device's own** `dax-default.xml`.

- Call sites: `module/post-fs-data.sh` (isolation mode, for `$GD/dax_sqlite3.db`) and
  `module/service.sh` (self-heal, for `$D/dax_sqlite3.db`).
- Order: `.uninst` → `.bak*` → (none) → `dbseed.sh`. The module **never overwrites** an
  existing non-empty DB.
- The script fixes ownership itself: `media:audio`, `664`, `u:object_r:vendor_audio_data_file:s0`.

**Measured** (moto g100 / LineageOS 23 / Android 17, 2026-12-27): replacing the live DB with the
empty tables and restarting the audio HAL — the stock lib **refilled all seven tables by itself**,
and the per-table row counts equal the live DB (configuration 10 / device_tunings 10 / geq 10 /
ieq 3 / profile_endpoints 30 / profiles 10 / tunings 4). Content: `tunings`, `geq_presets`,
`ieq_presets`, `profiles`, `device_tunings` and `configuration` have identical content (`tunings`
differing only in `_id` order); `profile_endpoints` has the same keys but **4 values differ**
(Music/speaker `virtualizer_enable` 1→0, Custom/speaker `virtualizer_enable` 1→0,
Game/headphone `virtualizer_enable` 0→1, Movie/speaker `peak_value` 224→256) — the live DB held
values changed at runtime, the refilled DB holds the XML defaults. `connectDolbyService … failed`
= 0, `no such table` = 0; heartbeat `dsp=1 broken=0` with gain (pkIn 52 → pkOut 1933); the user
confirmed gain on all four profiles.

> **Caveat on the 4 values**: this is an observation that the two DBs differ, not a proven
> mechanism. The logs available do not identify which component wrote those columns; no causal
> claim is made here.

### If you end up with a 0-byte DB on your device

1. A reboot should repair it (`post-fs-data.sh` / `service.sh` will call `dbseed.sh`).
   The empty-table refill is verified by manual replacement + audio-HAL restart (2026-12-27,
   Moto G100). The boot-time creation path (`dbseed.sh`) was then verified with a full install of
   a `pack.py`-built zip (2026-12-28, Moto G100): with the DB deleted and the phone rebooted, the
   module created the empty tables at boot and the stock lib refilled all seven tables.
2. Or manually: `sh /data/adb/modules/dolby_aidl_port/dbseed.sh /data/vendor/dolby/dax_sqlite3.db`
   (in isolation mode the path is `/data/vendor/gprod/dax_sqlite3.db`), then restart the audio HAL.
3. Either way the empty tables carry no values — the tuning numbers always come from the stock
   lib reading your device's own xml.

### Evidence (disassembly + measurements)

- `libdlbdsservice.so` `DatabaseHelper` ctor @0x395f8: `sqlite3_open_v2(path, &db, 0x10006, 0)`
  (`0x10006` = READWRITE|CREATE|FULLMUTEX) → empty file when absent.
- The dynamic symbol list has **no `sqlite3_exec`**; `populateDatabase` only INSERTs into tables
  that must already exist.
- Table-creation code exists — `DatabaseHelper::createTable(TableType)` @0x43304,
  `DatabaseHelper::init()` @0x4329c, exported `Provider::initDatabase()` @0x464e8 — but
  **nothing calls it** (`DsContextManager::init()` @0x37cf0 only calls `Provider::init` @0x44fdc
  and `populateDatabase`).
- Measured earlier on the same device: when a reinstall was done after the DB had been deleted,
  the database came out **0 bytes** → `configuration` table missing → `dolby_status=0`, passthrough
  only (heartbeat pkIn = pkOut = 111), and the log was spammed with
  `connectDolbyService … failed` (4652 lines). After adding the seed/self-heal step:
  `dolby_status=1 profile=1`, heartbeat pkIn 892 → pkOut 26290 (≈29x).

### For release packages (deploy / upgrade)

- The package no longer needs the 61440 B `dbfiles/dax_sqlite3.db`; it ships `dbfiles/dax_schema.sql`
  + `dbseed.sh` + `dbset`.
- Upgrades over an existing install (`.uninst` / `.bak*` / non-empty DB) are unaffected: the
  script restores the existing DB first. A clean install (no backup at all) uses the empty-table
  route.
- There is no longer any need to pass your own device's DB via `--src`.

---

**Empty-table refill verified by manual replacement + audio HAL restart** (2026-12-27, Moto G100):
with the DB replaced by empty tables and the audio HAL restarted, the stock lib refilled all seven
tables — row counts equal to the original DB (`connectDolbyService failed` = 0, `no such table` = 0,
`dsp=1 broken=0` with gain).

**Boot-time creation verified with a full install** (2026-12-28, Moto G100): a zip built by
`pack.py` from this repository (109 files, no tuning DB) was installed over the module, the DB was
deleted and the phone rebooted. The log shows `dbseed: created empty-table DB`; the stock lib then
filled all seven tables (10/10/10/3/30/10/4), `connectDolbyService failed` = 0, `no such table` = 0,
the DAP effect is on the chain with two daxservice clients (one with control), and the heartbeat
shows `dsp=1 broken=0` with gain; all four profiles sounded normal.

### Limitations

- Replacing the DB on a **running** system and restarting only the audio HAL can leave daxservice
  holding a stale effect handle: the DAP effect then does not take part in the effect chain and
  there is no gain; a reboot is needed.
- Verified on a Moto G100 only.
