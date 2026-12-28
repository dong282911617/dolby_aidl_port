# Porting guide (for developers who want to add V2 / V3 / V5+)

## One sentence on the architecture
The effect HAL version is decided by the system. The module picks the variant library by the HAL's effect AIDL version: `variants/effect-V<N>_types-V<M>/libdlbdap_aidl*.so`. All variant libraries are the same C++ source, built against the matching AIDL headers.

## Adding a new variant
1. Take the target Android version's AOSP **frozen** headers for `hardware/interfaces/audio/aidl` (effect-V<N>) and `android.media.audio.common.types-V<M>`, and generate NDK headers with the aidl tool (we used scripts like `gen_r1.sh`).
2. Build the same source (`dolby_aidl_v4.cpp`) against that header set (see `build_variant.sh`; record the NDK and clang versions in the variant directory's BUILD_INFO).
3. Build-level checks: the NEEDED list contains only the expected libraries (liblog/libc/libm/libdl/libbinder_ndk/libc++ …); no mixed `NSt3__1`; the symbol check script passes.
4. Put it in `variants/<name>/`; the installer selects it by the `effect-V<N>-ndk` string inside the ROM's effect library (see `iso_lib.sh: iso_mirror_variant`).
5. On-device acceptance (see TEST_REPORT_TEMPLATE.md): effect registered, DAP chain present in `dumpsys media.audio_flinger`, DAP heartbeat dsp=1 broken=0 with blk growing, UI switch works, 3 cold boots, disable/enable/uninstall restore.

## Do not commit
Dolby binaries/APKs, signing keys, any log dump.
