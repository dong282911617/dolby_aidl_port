# GPro Dolby AIDL Port (KernelSU module) — <name TBD>

> **Status: experimental. Verified on a real device only on moto G100 (portov, Android 17). The V2/V3 variants are build-verified only; every other device/platform is unverified.**

## What this is
A KernelSU module that brings Dolby DS1 audio to an AIDL effect HAL (Android 15+, 64-bit, AIDL effect HAL only). This repository contains only our own code and scripts — **no Dolby/Motorola/Lunaris binaries or APKs**.

## How to get a flashable module
1. Obtain a legally acquired original `DolbyAudio-v1.0.5.zip`.
2. Run `tools/pack.sh <original zip> <output>` (does the equal-length symbol rename and assembles).
3. Flash with the KernelSU manager and reboot.

## Important notes
- After flashing, the system's own Dolby (e.g. Lunaris) is blocked (its configuration is not changed). **Tap the "action" button before disabling this module** to restore it; uninstalling also restores it.
- Known limitations: see KNOWN_ISSUES.md (≤100 Hz not measurable with this method; output hits the engine ceiling on loud input; UI may show duplicate device rows on first start; …).
- If something goes wrong: KernelSU safe mode / disable in the manager; do not delete disable files in bulk.
- Use at your own risk. We do not provide Dolby files; compliance is the user's responsibility.

## Want to help port V2 / V3 / V5+?
See PORTING_GUIDE.md; after testing, report back with TEST_REPORT_TEMPLATE.md (strip serial numbers/accounts and other personal data first).
