# B_RECIPES — exact recipes for the 9 "b" class files (used when packing)

The "b" class of v4final = 9 files derived from **original 1.0.5** libraries. Recipe for each below (`verify_b.py` can recompute them, 8/8 PASS).

## 1) 8 iso equal-length renamed libraries: 4 **equal-length whole-string replacements**

| No. | Old string | New string | Length |
|---|---|---|---|
| R1 | `libdapparamstorage.so` | `libgpro_paramstore.so` | 20→20 |
| R2 | `libdlbdsservice.so` | `libgpro_ds_serv.so` | 18→18 |
| R3 | `libdlbpreg.so` | `libgpro_pg.so` | 13→13 |
| R4 | `/data/vendor/dolby/` | `/data/vendor/gprod/` | 18→18 |

How: **byte-string replace** on the original 1.0.5 file (`bytes.replace(old,new)`, replace all occurrences); the length is unchanged, no ELF structure change needed.

| v4final path | base file (original 1.0.5, `re_1.0.5/src/`) | base md5 | rules | byte delta |
|---|---|---|---|---|
| `iso/system/vendor/lib64/impl_p.so` | `12_vendor_lib64_impl_p.so` | `70a5dce233bd47a7ef28f672b4e7cba3` | R1,R2 | 25 |
| `iso/system/vendor/lib64/libgpro_ds_serv.so` | `14_vendor_lib64_libdlbdsservice.so` | `25563c9e2bc7c85d691411b859cd3adc` | R1,R2,R4 | 30 |
| `iso/system/vendor/lib64/libgpro_paramstore.so` | `13_vendor_lib64_libdapparamstorage.so` | `42a91db5a1db6f7b42bc3e7f04583cf1` | R1 | 13 |
| `iso/system/vendor/lib64/libgpro_pg.so` | `15_vendor_lib64_libdlbpreg.so` | `d1cdb1aeade70989683aa92d377ab037` | R1,R3 | 19 |
| `iso/system/vendor/lib64/libswdap.so` | `20_vendor_lib64_libswdap.so` | `43a99c6dbfc030e16fc31498d0e73b68` | R1,R3 | 19 |
| `iso/system/vendor/lib64/soundfx/libdlbvol.so` | `23_vendor_lib64_soundfx_libdlbvol.so` | `495fd4e6a5ccea9d18688838c8cf31ef` | R1,R3 | 19 |
| `iso/system/vendor/lib64/soundfx/libswdap.so` | `20_vendor_lib64_libswdap.so` | `43a99c6dbfc030e16fc31498d0e73b68` | R1,R3 | 19 |
| `iso/system/vendor/lib64/vendor.dolby.hardware.dms@1.0-impl.so` | `25_vendor_lib64_vendor.dolby.hardware.dms@1.0-impl.so` | `e4a1ce368fe2690b2fe81fe3af43efee` | R1,R2 | 25 |

(Those byte deltas live in the dependency-name string table: `DT_NEEDED` names + dlopen strings inside the library are changed together,
because the library references itself, so equal-length renaming is needed to keep string offsets unchanged. See TECHNICAL.md "Why equal-length renaming".)

## 2) The 9th "b" file: `system_support/lib64/libhidlbase.so` — it is not derived

- It is the **device's own real `libhidlbase.so`** (695,472 B, md5 `0d81a0e5…`);
  the original 1.0.6 package's copy is `314da625…` (different).
- Used in `lib_provision.sh`: `provision libhidlbase.so "<getOrCreateCachedBinder symbol>" /lib64`
  — checks `/system/lib64`, `/system_ext/lib64`, `/vendor/lib64`, `/odm/lib64` in order:
  **present and all symbols present → do nothing; library or symbol missing → fill in from the module's `system_support/lib64/libhidlbase.so`**.
  `post-fs-data.sh:49` calls `lib_provision.sh --apply`.
- **Recommendation**: do not distribute it in the repository; let pack.sh make the user copy it **from their own device's** `/system/lib64/libhidlbase.so`
  (or `/vendor/lib64`) as the `system_support/lib64/` spare source.

## 3) "a" class 31 files vs 1.0.5 / 1.0.6 (the reviewer V369 question 4)

| Result | Count | Files |
|---|---|---|
| **Present in both, md5 equal** | 8 | `vendor.dolby.hardware.dms@1.0-service`, `dax-default.xml`×2, `media_codecs_dolby_audio.xml`, `libdapparamstorage.so`, `libdlbpreg.so`, `libstagefrightdolby.so`, `libdlbvol.so` |
| **Only in 1.0.5 (same md5)** | 14 | `apk/dolbyui.apk`, `libdmsiface.so`×2, `libdlbdap.so`×2, `libswdap.so`×2, `impl_p.so`, `libstagefright_soft_ddpdec.so`, `vendor.dolby.hardware.dms@1.0.so`, `…@1.0-impl.so`, `libdlbdsservice.so`, `audio_effects.xml` |
| **Only in 1.0.6 (same md5)** | 9 | 6 permission/sysconfig xmls + the `system_support` `libhidltransport.so`/`libhwbinder.so`/`libutils.so` |

Same name but different md5 (1.0.5 vs 1.0.6): `libswdap.so` (`43a99c6d` vs `bc32b213`),
`libdlbdsservice.so` (`25563c9e` vs `ac4fa1a9`), `vendor.dolby.hardware.dms@1.0.so` (`6b9195f4` vs `caf79b28`),
`vendor.dolby.hardware.dms@1.0-impl.so` (`e4a1ce36` vs `a807b880`), `libstagefright_soft_ddpdec.so` etc.
→ **most of the "a" class in v4final comes from 1.0.5** (full table in `docs/V370/a_cmp.md`).
