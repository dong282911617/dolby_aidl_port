# Install and uninstall

Version: v3.9.8-v4final (30822)
Verification environment: moto g100 (portov) / Android 17 / AIDL effect HAL

---

## 1. Prerequisites

| Condition | Notes |
|---|---|
| Root | KernelSU or Magisk |
| Architecture | arm64-v8a (64-bit) |
| Effect HAL | **AIDL** (old HIDL architecture not supported) |
| Android | 15 and above |
| Storage | ≥ 100 MB |
| Permission | The installer needs KernelSU authorisation, otherwise it cannot write `/vendor` |

**Everything other than the G100 is [unverified].**

---

## 2. Flashing

```
KernelSU / Magisk manager → Modules → Install from storage
→ select dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip
```

During installation you will see:

```
- detecting effect HAL type and AIDL version
- selecting the variant (effect-V*_types-V*)
- detecting the ROM's own Dolby (decides whether isolation mode is enabled)
- backing up the original configuration
- detecting other Dolby modules (SKIP if conflict)
```

**Conflict handling**: if another Dolby module is already enabled, this module goes SKIP. Disable/uninstall the other one first.

Evidence: `v324/C330_PACK.txt` (packing list and variant sizes)

---

## 3. Reboot (required)

The module mounts **at boot**, it has no effect before a reboot.

**After boot you must open the Dolby UI (`com.motorola.dolby.dolbyui`) once**:

```
Dolby UI not opened → daxservice does not start → DSP engine not initialised → no effect at all
```

This step cannot be skipped.
Evidence: `v324/FINAL_20261224/UIB/SNAP.txt` (daxservice process 4052 and the DSP heartbeat)

---

## 4. Uninstall

### 4.1 Correct order

```
1. Uninstall the module in KernelSU
2. Reboot
3. After boot the wrap-up runs automatically (restores the ROM Dolby)
4. Reboot once more so the restore takes effect
```

### 4.2 Why two reboots are needed

The module's restore action runs in the **boot script wrap-up phase** (`uninstall.sh` / `service.sh` path);
on the first reboot the module files are still present and the wrap-up just starts to run; the restored state only
really takes effect on the next boot.

Accepted twice: see `TEST_REPORT.md` section 4, evidence `V321_UNINSTALL_SUCCESS.md`, `V322_UNINSTALL_2ND.md`.

### 4.3 Manual steps when the restore fails

**Read-only diagnosis only; do not run any command that modifies the allowlist / umount / mount overrides.**

```
1. Confirm the enabled state of org.lunaris.dolby
     dumpsys package org.lunaris.dolby </dev/null | grep -m1 enabled=
   Expected: enabled=0 or 1 (no longer held at disable-user)
   If it is still enabled=3, enable it by hand in the system App info page — through the UI, not pm

2. Confirm the ROM's Dolby libraries are still in place
     ls -l /vendor/lib64/soundfx/ | grep -iE 'dolb|dlb|dap'
   The module does not change ROM libraries; missing files are a ROM-side issue, unrelated to this module

3. Check whether the ROM library md5 fell back
     md5sum /vendor/lib64/libdlb*.so /vendor/lib64/soundfx/*.so
   Note: after Lunaris is re-enabled the md5 changes; that is normal after enabling

4. Wrap-up logs
     *_iso_restore*.log, *_uninstall_deferred.log under /sdcard/dolby-port/
   If the wrap-up did not run, reboot once and look again
```

**Do not**: `ksud feature` / `module umount` / `allowlist` operations; do not delete any diagnostic directory.

Evidence: `C83_iso_restore_full.log`, `C84_iso_restore.log`, `C83_uninstall_deferred.log`,
`v324/FINAL_20261224/UIB/SNAP.txt`

---

## 5. Known notes

- If switches / EQ do not persist after the first install, clear the Dolby UI data once (see `KNOWN_ISSUES.md` item 1).
- Do not enable several Dolby modules at the same time.
- An incomplete uninstall (module deleted, no reboot) leaves an `enabled=3` residual state.

---

# 2026-12-25 addendum: disable / restore / troubleshooting (measured)

## A. Disabling the module ≠ restoring Lunaris

- In the KSU manager **tapping only "disable" does not restore Lunaris** (`org.lunaris.dolby` stays `enabled=3`).
- **Only the "action" button or uninstalling restores it**: after tapping "action" it reports "restored" (Lunaris → `enabled=1`).
- Correct order (measured, passes): **tap "action" (restore) → disable or uninstall → reboot**.
- While disabled there are **two Dolby icons** on the home screen: Lunaris (system) and Moto Dolby UI
  (`/data/app/…/base.apk`, a user app; disabling does not delete it, it is just inactive). Only uninstall cleans it up.

## B. Enabling it again

- "Enable" in the manager → reboot → v4final is back, Lunaris is blocked again (`enabled=3`), and after playing music `dsp=1 broken=0`.

## C. The Dolby UI occasionally stays on "loading" and cannot switch profiles

- **Cold-reboot the phone once** (measured to work).
- **Do not** clear the UI data (clearing it this time actually led to the cannot-switch state), **do not** kill processes, **do not** touch the "uninstall module / kernel uninstall" switch (measured ineffective).
- If it happens again: do not reboot; first run `v353_ctrl_diag.sh <TAG>` (read-only) to capture the state, then cold-reboot.

## D. What to do when something goes wrong (quick reference)

1. Check the heartbeat first: `logcat -d | grep 'DolbyDapAidl: hb ' | tail -1` → `dsp=1 broken=0` with blk growing = the engine is computing.
2. Check the module logs: `/data/adb/modules/dolby_aidl_port/service.log`, `/data/adb/gpro/iso_state.tsv`.
3. Check `reasons.txt` for `[SKIP]`.
4. To stop: disable the module in the manager (to restore Lunaris tap "action" first) → reboot.
5. Safe mode / disabling the module and rebooting is enough to roll back; **do not delete disable files in bulk**.

## E. First-setup reminder

- If profiles/EQ fail to save after the first start, **reboot once** first; do not default to recommending clearing UI data.
- After a USB headphone has been plugged in, the UI database gains one USB device row (normal).
