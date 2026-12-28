# Future work for the community: the "swap the engine" route (route 1)

Date: 2026-12-26
Source: a private analysis note (not included in this repository) — section 0 items 1, 2 and section 3.1
Status: **route 1 is not implemented for now; v4final (v3.9.8-v4final, versionCode 30822) stays the final release.**
This file only archives the measured data from a read-only review, as a reference for future community work. It does not mean the current module uses or includes this route.

---

## 1. Stock 1.0.6 comparison (V359 section 0, items 1 and 2)

1. **reiryuki's 1.0.6 release** (commit of 11-27): downloaded and compared file by file against 1.0.5 →
   **all 50 `.so` files are identical** (`libswdap.so` is still `bc32b213…`); only 7 scripts changed:
   `customize.sh` adds `dolby.bass_freq`; `sepolicy.rule` adds `priv_app_36` to 15 allow rules.
2. **PixelOS's built-in Lunaris `libswdapaidl.so`** (`9a0fde98…`, 2,722,456 B)
   compared with the copy in the GitHub G57 repo (`66e6729e…`, 2,851,337 B):
   same origin — of 1749 functions **1718 are instruction-identical (98.2%)**; the AIDL interface is also effect-V2 / types-V3.

---

## 2. Swapping the engine ≠ zero HIDL (V359 section 3.1, measured dependency chain)

```
libswdapaidl.so (Lunaris)
  NEEDED: android.hardware.audio.effect-V2-ndk.so, android.media.audio.common.types-V3-ndk.so,
          libdapparamstorage.so, libdlbpreg.so, libdmshal.so, libfmq.so, ...
libdmshal.so
  NEEDED: vendor.dolby.dms-V1-ndk.so (AIDL)   ← AIDL path
          vendor.dolby.hardware.dms@2.0.so     ← ★ still NEEDED (HIDL)
          libhidlbase.so                        ← ★ still NEEDED (HIDL)
  imports: vendor::dolby::hardware::dms::V2_0::IDms::tryGetService
           IDmsCallbacks::* (V2_0, 10 of them)
           android::hidl::base::V1_0::* (hidl_string etc.)
  exports: DmsHalAidl::* (AIDL implementation) + DmsHalHidl::* (HIDL implementation) ← both coexist
```

→ Even swapping the engine for Lunaris's `libswdapaidl.so`, as long as `libdmshal.so` is present the
HIDL dependency (`libhidlbase.so` + `vendor.dolby.hardware.dms@2.0.so` + `V2_0::IDms`) remains.
Truly "zero HIDL" would require changing `libdmshal.so` or replacing it with an own AIDL DMS layer.

---

## 3. Source and licensing reminder

- Lunaris origin: its APK dex names `github.com/Pong-Development/hardware_dolby` (now 404);
  the fork root is `Ghosuto/hardware_dolby` (HIDL stack).
- The repository Lunaris's engine came from is 404 and the licence is unclear.
  **Do not put this `libswdapaidl.so` into the GitHub repository.**

---

## 4. Related notes (other conclusions of the same review)

- Version mismatch: the current GPro module is effect AIDL **V4 / types V4**, DAX **DS1**;
  Lunaris (portov ROM) is **V2 / types V3**, DAX **DAX3** → the user has said it can be fixed; recorded only, not a blocker.
- Isolation mode conflict: in isolation mode the current module sets the ROM's `org.lunaris.dolby` to `enabled=3`;
  route 1 needs the Lunaris engine while keeping the GPro UI, so the isolation logic would have to be redone.
- If the community ever picks this up: start with a read-only feasibility check (whether the DAX3 engine accepts the DS1
  parameter IDs); stop if they do not match. If they match, open a separate branch and leave v4final alone; acceptance
  uses the same A/B method against a stock G75, wording "no difference found"; rollback is simply going back to v4final.
