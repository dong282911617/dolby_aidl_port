# dolby_aidl_port

A KernelSU / Magisk module that brings the original **Moto Dolby Audio 1.0.5 / 1.0.6** (DS1 engine, as packaged by reiryuki) to modern Android devices whose audio **effect HAL is AIDL** (Android 15+), while keeping the original UI, DMS and configuration (DAX service, `dax-default.xml`, …).

The engine itself is untouched. A small, self-written **AIDL shim** (`libdlbdap_aidl.so`) lets the AIDL effect HAL load it, and the module takes care of coexisting with the ROM's own Dolby components.

> **Status: experimental. Verified on exactly one device.** Please read the next section before flashing anything.

## 1. Verification status

| Target | Status |
|---|---|
| Moto G100 ("nio"/portov), PixelOS, Android 17, kernel 6.6, KernelSU 3.3.2 | **Verified** (see `docs/TEST_REPORT.md`) |
| Devices with effect HAL **V4** (V4 variant) | Same variant as the verified device |
| Devices with effect HAL **V2 / V3** (V2/V3 variants) | **Build-verified only.** Never run on a matching device |
| Android 14 and below, 32-bit-only devices, HIDL effect HAL | **Not supported** |
| Other SoCs (e.g. MediaTek) and other ROMs | **Unverified.** Run `scripts/v364_preflight.sh` first |
| Bluetooth headsets, USB headsets | **Untested** |

What was tested (all on the G100): external-recording A/B against an original 1.0.5 install on another phone (no difference found within measurement repeatability; below ~100 Hz is not measurable with a phone microphone), stress and soak runs (1 h+, no crashes), three cold boots, disable/enable drill, level sweep. Details in `docs/`.

## 2. How it works (short)

- The DS1 engine (`libswdap`) is the original one and runs as **CPU software inside the audio HAL process**. It is not hardware DSP; `dsp=1` in the logs is only the effect master-switch flag.
- The shim is built from `src/dolby_aidl_v4.cpp`. One variant per effect-HAL version (V2/V3/V4); the installer picks the right one.
- The module ships its own DMS implementation and does not depend on a ROM Dolby service.
- **Isolation mode**: original libraries are renamed with equal-length names (`libgpro_*`), data lives in `/data/vendor/gprod`, and the ROM's own Dolby app (e.g. `org.lunaris.dolby`) is disabled with `pm disable-user` to avoid conflicts.

## 3. What is in this repository — and what is not

Included: `src/` (shim, Y shim, provider/daemon/DMS sources), `module/` (install and runtime scripts), `build/` and `tools/` (build scripts), `patch/` (small patches and scripts for the APKs), `pack.py`, `docs/`, `scripts/`, and AOSP headers / generated code (`aidl-headers/`, `generated/`, `external/`, Apache-2.0).

**Not included, and must never be added:** any Dolby, Motorola or LunarisDolby binary or APK, reiryuki's module packages, signing keys. See `NOTICE`. You supply the original files yourself.

Every original file the module uses is listed in `docs/FILE_ORIGINS.md` with its SHA-256. `pack.py` finds your copies by hash, so a wrong or modified original is reported before anything is built.

## 4. What you need

1. The original Dolby Audio Moto G Pro module **1.0.5 and 1.0.6** (reiryuki's repository).
2. **14 files are not in reiryuki's packages.** They come from a Moto stock ROM that ships Dolby 1.0.5 (`vendor` partition: `libdmsiface.so`, `impl_p.so`, `libdlbdap.so`, `libswdap.so`, …). They are identified purely by SHA-256 in `docs/FILE_ORIGINS.md`; pass the extracted directory with `--src`.
3. **No tuning database is needed.** The module creates empty tables on the device (`dbfiles/dax_schema.sql` + `dbseed.sh`) and the stock engine fills them from the device's own `dax-default.xml` (verified on a Moto G100). See "Parameter DB" in `docs/KNOWN_ISSUES.md` (⑰).
4. Android NDK (r27c for V4, r31-beta1 was used for V2/V3), `baksmali`/`smali` **2.5.2**, python3, GNU `patch`, an APK signer, and **your own keystore**.
5. A rooted device on Android 15+, arm64, AIDL effect HAL.

## 5. Build

1. Build the shim variants with the scripts in `build/` (`libdlbdap_aidl_v2.so`, `_v3.so`, `_v4.so`).
2. Build the Y shim: `src/hidlbdlb/build.sh`. Build `dbset`: `tools/build_dbset.sh` (official SQLite 3.46.0 amalgamation, public domain).
3. `patch/apply_patch.sh <original daxService.apk> <out.apk>` removes the HIDL references from daxService. It verifies the SHA-256 of the patched class and stops on mismatch.
4. `patch/patch_ui_version.py <in.apk> <out.apk> --version <n> --persistent 1` edits the UI manifest only.
5. Build the provider APK from `src/provider/` and sign all three APKs with your key.
6. Assemble the module:
   ```
   python3 pack.py --orig105 DolbyAudio-v1.0.5.zip --orig106 DolbyAudio-v1.0.6-repo.zip \
       --src <dir with the 14 stock-ROM files> --built <dir with step 1-5 outputs> \
       --repo . --out dolby_aidl_port.zip        # add --check to verify inputs only
   ```
   Files you build yourself will not have the same SHA-256 as the reference release (different toolchain and signature). That is expected and printed as INFO.

## 5a. Diagnostic scripts and fixed paths

Diagnostic scripts write to `/sdcard/dolby-port/` and read from `/sdcard/Download/`; edit the variables at the top if your layout differs. These are just output locations (`tools/`, `build/`, `scripts/`, and a few `module/` helpers); the installed module itself does not depend on them.

## 6. Install, uninstall, known issues (please read)

**Flash in 4 steps** (after you have built the module zip with `pack.py`, section 5):

1. Root the device (KernelSU or Magisk). Android 15+, arm64, AIDL effect HAL only.
2. Install the zip from the module manager (Modules → Install from storage). Do not install the APKs by hand.
3. Reboot. The module only takes effect after a reboot.
4. After boot, open the Dolby UI once. Without this `daxservice` does not start and there is no effect.

**Read before flashing**

- Verified only on a Moto G100 (portov), Android 17 (LineageOS 23). Everything else is unverified. The V2/V3 variants are build-verified only. Bluetooth and USB headsets are untested. Android 14 and older, 32-bit and the HIDL effect HAL are not supported.
- Do not enable another Dolby module at the same time: the installer detects the conflict and skips.
- Back up first and keep a recovery path (custom recovery, or access to fastboot).

1. Run `scripts/v364_preflight.sh` first. If it says the device does not qualify, do not flash.
   The preflight also checks `/system/lib64/libhidlbase.so` (a platform library that Android 15+
   ships); if it is missing, the device is reported as not qualified — do not flash.
2. Install through the module installer. Do not `pm install` by hand; if you must, `chcon u:object_r:apk_data_file:s0` the APK.
3. If an app with the same package name but a different signature is already installed, `pm uninstall --user 0 <package>` first, otherwise you get `INSTALL_FAILED_UPDATE_INCOMPATIBLE`.
4. **Wait about 4 minutes after boot before opening the Dolby UI.** Earlier, it may crash or show no effect. This is initialisation timing, not a fault.
5. **Disabling the module does not restore the ROM's Dolby app.** Press the module's *Action* button, or uninstall, to restore it. While disabled you may see two Dolby icons.
6. Occasionally the UI stays on "loading" and cannot switch profiles. Confirmed cause: the ROM's persistent Dolby process (uid 1000) is started again and takes control of the DAP effect, so the UI's writes are rejected. A cold reboot recovers; the root cause is not fixed. If it happens, do **not** reboot first: run `scripts/v353_ctrl_diag.sh F1` to capture the state, then reboot.
7. The engine has an internal output ceiling (sample peak stays at 32764); it is reached with loud material at maximum volume.
8. After uninstalling you may delete `/data/vendor/gprod` by hand (it also holds the `.uninst` backup of the parameter DB); see `docs/INSTALL_UNINSTALL.md`.
9. Self-built APKs differ byte-wise from the reference release. If something misbehaves, check items 1–8 before filing an issue.

## 7. About the provider / daemon classes

`DolbyAudioEffect` and `DsParams` in `src/provider/` and `src/daemon/` are **independent implementations** written from `docs/PROTOCOL_SPEC.md` (data formats and behaviour only). They compile and match the specification, but **have not yet been validated on a device**. If your build shows "no effect" or the UI cannot switch profiles, compare against `docs/PROTOCOL_SPEC.md` first and use the acceptance checks in `docs/PROVIDER_INTERFACE.md`.

## 8. Contributing

- Run `scripts/v364_preflight.sh` on your device and post the output in an issue.
- Test the V2/V3 variants and report with `docs/TEST_REPORT_TEMPLATE.md`.
- Android 18 and non-Qualcomm platforms are open.

Closed directions (documented in `docs/V362/`): replacing the engine with the DAX3 engine from another ROM (parameter ids do not map: `arra`, `vcbf`); removing HIDL symbols from `libswdap` by byte patching (cosmetic, no functional gain).

## 9. License and disclaimer

Original code: Apache-2.0 (`LICENSE`); third-party material: see `NOTICE`; provenance and credits (including reiryuki's original module): `CREDITS.md`. Not affiliated with Dolby Laboratories, Motorola/Lenovo, reiryuki or the LunarisDolby authors. You flash at your own risk — back up first and keep a recovery path.
