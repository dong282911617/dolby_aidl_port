# GPro Dolby — AIDL effect port module

**Version**: v3.9.8-v4final (versionCode 30822)
**Platform**: Android 15–20, 64-bit only (arm64-v8a)
**Verification environment**: moto g100 (`portov`) / LineageOS 23 / Android 17 (SDK 37)

> **Verification scope**: **verified on a device only on the G100 (portov) / Android 17**.
> Every other device and ROM is [unverified]; only build-level checks and static analysis were done.

---

## Limitations (read first)

- **Only verified on moto G100 (portov), Android 17 (LineageOS 23)**. Every other device and ROM is [unverified].
- **V2 / V3 variants are build-verified only** (NEEDED=6, no NSt3__1, exported symbols identical before and after strip),
  **never run on a device with the matching HAL version**.
- **Only AIDL effect HAL (Android 15 and above)**, arm64-v8a only; devices with HIDL effect HAL (Android 14 and older) are not supported.
- **Bluetooth headsets not adapted, not tested; USB headset path not tested.**
- Implementation shape: the original Dolby engine (`libswdap.so` etc.) wrapped in a self-written AIDL shim (`libdlbdap_aidl.so`);
  **no "de-HIDL rewrite"** (the original binaries still carry HIDL symbols, but there are zero HIDL calls at runtime). That direction is listed as an optional community direction.

---

## What this is

An AIDL effect HAL port based on **Moto Dolby 1.0.5 (DS1 engine)**:

| Component | Source |
|---|---|
| DSP engine | original `libswdap.so` (~1.4 MB, **binary unmodified**) |
| DMS business layer | original `libdlbdsservice.so` logic (renamed to `libgpro_ds_serv.so` in isolation mode) |
| effect HAL interface | self-written AIDL shim `libdlbdap_aidl.so`, via AELI + standard `process`/`command` |
| HIDL | zero HIDL transport dependency on the module side (audit in `TECHNICAL.md`) |

`libdlbvolaidl.so` comes **with the G100's ROM**; this module neither provides nor modifies it.

**Key architecture**: DMS and the DSP engine both run inside the audio HAL process and call each other directly.
Evidence: `v333_G100_TEST2.txt`, `v324/FINAL_20261224/UIB/SNAP.txt`

---

## Supported range

| Item | Support |
|---|---|
| Android version | 15 – 20 |
| Architecture | arm64-v8a only |
| Effect HAL type | AIDL only |
| Verified device | moto g100 (portov), one device |
| Unverified | all other devices, including other devices with the same SoC [unverified] |

**Variant selection**: at install time the module picks `effect-V*_types-V*` from the device's effect HAL AIDL version automatically; rules in `TECHNICAL.md`.

---

## Build toolchain

| Variant | NDK | clang |
|---|---|---|
| V4 (effect-V4_types-V4) | r27c | 19.1.7 |
| V2 / V3 | r31-beta1 | 23.0.1 |

V2/V3 need r31-beta1: the host had been switched to aarch64 and r27c does not run on that host.
**V2/V3 are build-verified only** (NEEDED=6, no `NSt3__1`, exported symbols identical before and after strip),
**never tested on a device with the matching HAL version** [unverified].

Evidence: `v324/C330_PACK.txt`, `v327/C327_GEN.txt`

---

## Install

```
KernelSU / Magisk → Modules → Install from storage → select dolby_aidl_port_v3.9.8_V4FINAL_*.zip
→ reboot (required)
→ after boot, open the Dolby UI once
```

**After boot you must open the Dolby UI once**: if not, `daxservice` does not start, the DSP engine is not initialised, no effect.
See `INSTALL_UNINSTALL.md`.

---

## What will happen

**Isolation mode** (triggered when the ROM ships its own native Dolby stack — the case on the G100):

```
✓ the module uses private library names libgpro_* and a private directory /data/vendor/gprod
✓ does not overwrite any of the ROM's Dolby files
✓ automatically disables the ROM's own Dolby app (org.lunaris.dolby → enabled=3)
✓ restored during the boot-time wrap-up after uninstall
```

Evidence: `v324/FINAL_20261224/UIB/SNAP.txt` (`org.lunaris.dolby enabled=3`)

**Coexisting with other modules**: if another Dolby module is detected at install time the installer SKIPs. **Do not enable several Dolby modules at once.**

---

## Uninstall

```
1. Uninstall the module in KernelSU
2. Reboot
3. After boot the wrap-up runs automatically (restores the ROM Dolby)
```

**Two reboots are needed after uninstall** (first uninstall, second makes the restore take effect); reasons in `INSTALL_UNINSTALL.md`.
Accepted twice: see `TEST_REPORT.md` section 4.

---

## Document index

| File | Content |
|---|---|
| `INSTALL_UNINSTALL.md` | flash prerequisites, reboot requirement, uninstall flow, manual steps when restore fails |
| `TECHNICAL.md` | isolation mode, rename list, shim interface, variant rules, build recipe, HIDL audit |
| `TEST_REPORT.md` | verified items and evidence, V306 correction, A/B pending |
| `KNOWN_ISSUES.md` | known issues (including unverified items) |
| `PROVIDER_INTERFACE.md` | provider/daemon interface and acceptance checklist |
| `PROTOCOL_SPEC.md` | DolbyAudioEffect / DsParams protocol spec |
| `B_RECIPES.md` | exact recipes for the 9 derived ("b") files |
| `FILE_ORIGINS.md` | origin + SHA-256 of every file in the module zip |
| `FUTURE_WORK.md` | optional community direction (engine swap) — not implemented |
| `zh/` | original Chinese text of every document (`zh/社区后续方向参考.md` = FUTURE_WORK.md) |

---

## Version history

| Version | Highlights |
|---|---|
| **v3.9.8-v4final** | V2/V3 variants switched to stripped builds (1.54/1.62 MB); V4 unchanged; final release |
| v3.9.8-v4cand2 | fixed the `pm` stdin issue; added the provider readiness gate |
| v3.9.8-v4cand1 | v4 shim (AELI standard interface, no hard-coded offsets) |
| v3.9.7 and earlier | HIDL era / transition versions |

Final package: `dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip`
md5 `313e9a513b3b1db1a1bf640c8bd01525`, self-check `No errors detected`.
Evidence: `v324/C330_PACK.txt`, `v324/V330_RESULT.md`

---

## 2026-12-25 addendum

- A/B comparison (G75 stock 1.0.5 vs G100 v4final) done: **no measurable difference found in overall gain and spectral shape**; see `TEST_REPORT.md`.
- Stress tests (clipping/sample rate/concurrency), 1 h soak, 3 cold boots, disable/enable drill all passed.
- Known: the Dolby UI occasionally stays on "loading" and cannot switch profiles → **cold reboot recovers**, root cause not fully located (`KNOWN_ISSUES.md` item 10).
- Disabling the module ≠ restoring Lunaris: tap "action" first, then disable/uninstall (`INSTALL_UNINSTALL.md` addendum A).
- The engine output has an internal ceiling of 32764 (not 32767), see `KNOWN_ISSUES.md` item 11.
- All tests were in the Music profile + graphic equalizer "voice enhancement" preset (not flat).
