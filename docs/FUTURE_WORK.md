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

## 5. "X shim" (remove libdmsiface and impl_p as well): not pursued

Idea: besides the self-written `libhidlbdlb.so` (the "Y shim", in use), also drop the stock
`libdmsiface.so` and `impl_p.so` and write one library that exports only the symbols still needed.

Read-only measurements on the G100 (2026-12-29):

- `libdmsiface.so` exports 214 symbols (the `IDms` / `IDmsCallbacks` interfaces, `BnHwDms` / `BpHwDms`,
  HIDL helpers, vtables and typeinfo); `impl_p.so` exports 43 (`implementation::Dms`, `DmsCallbacks`).
- `impl_p.so` imports 22 `dms@1.0` symbols, of which 20 are virtual functions of `IDms` /
  `IDmsCallbacks`. A replacement must reproduce vtable slot order and typeinfo exactly, and without
  source this can only be inferred from disassembly.
- `impl_p.so` also calls 17 `DolbyManagerService::*` methods exported by `libgpro_ds_serv.so`. These stay
  in the stock library and would be called by the replacement, not replaced.
- The module's own libraries already do not reach `libhidlbase`, `libhwbinder` or `libhidltransport`
  (see `docs/TECHNICAL.md` §6), so X would only remove two stock files.

Decision: not pursued. The gain is two fewer files; the risk is a wrong vtable layout, which shows up as
crashes, an idle DMS or no gain. The Y shim keeps the stock layouts untouched. If someone tries it anyway:
start with the vtable and typeinfo question, keep v4final untouched, and test with a full A/B comparison.
