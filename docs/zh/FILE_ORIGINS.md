# FILE_ORIGINS — v4final 模块 zip 每个文件的来源

适用 zip：`final/module/dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip`（md5 `313e9a513b3b1db1a1bf640c8bd01525`，112 文件）

类别：**a** 原厂 1.0.5/1.0.6 原件原样（用户自备，不在仓库）；**b** 从原厂 1.0.5 改出（同长度整串替换，配方见 docs/B_RECIPES.md）；**c** 由 `src/` 编译；**d** 自写脚本/配置/文本；**e** 补丁后 APK。

Repository sources were tidied (tool names removed; English comments added next to the Chinese ones). Code and runtime behaviour are identical to the v4final release; the reference release zip is unchanged.

本表只列路径、sha256、类别与来源说明，不含任何二进制内容。

| # | v4final 路径 | 类别 | 字节 | sha256 | 来源 / 源码位置 |
|---|---|---|---|---|---|
| 1 | `apk/dolbyui.apk` | a | 6844044 | `a249f5316794a16184cdfbfdc0281f390843108a41ed02bb4db30cf75f9aa882` | 原厂原件：1.0.5:93_dolbyui.apk；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 2 | `iso/system/vendor/lib64/libdmsiface.so` | a | 167408 | `be5210ab700ad77a76ceaf39ac7c79bd9466315873e21f7bf6373d1712b39944` | 原厂原件：1.0.5:16_vendor_lib64_libdmsiface.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 3 | `iso/system/vendor/lib64/soundfx/libdlbdap.so` | a | 10272 | `027b8c54cd5950b1929ddd32837a94674a99e94006cd82db6963476b516ccd4e` | 原厂原件：1.0.5:21_vendor_lib64_soundfx_libdlbdap.so；module/dap（自写 shell） |
| 4 | `iso/system/vendor/lib64/vendor.dolby.hardware.dms@1.0.so` | a | 6304 | `d7e1a91fd88fda0849a356f83678c98b3f958b28c31838f9710e2b6a2b5cb81d` | 原厂原件：1.0.5:26_vendor_lib64_vendor.dolby.hardware.dms@1.0.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 5 | `system/etc/audio_effects.xml` | a | 7848 | `05b1dad7e642e555b042866cfe5f4f2f8c8e90dd3d621b04fd9d0b5650132586` | 原厂原件：1.0.5:90_audio_effects.xml；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 6 | `system/etc/default-permissions/default-com.dolby.daxservice.xml` | a | 397 | `48478caa6d3d60006d37c0842dc6ec7d57b18c531d2bb0e2f8056fc137cdfc0b` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/default-permissions/default-com；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 7 | `system/etc/default-permissions/default-com.motorola.dolby.dolbyui.xml` | a | 315 | `185d92d73049159b343d32dbb4ce5bf5f035601de9e53125824fa255800c9af1` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/default-permissions/default-com；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 8 | `system/etc/permissions/com.motorola.software.dolbyui.xml` | a | 120 | `d07b69823c9397d338c8fdd7528cc1986ab860c19654b4d4efcfa4185dc012c9` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/permissions/com.motorola.softwa；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 9 | `system/etc/permissions/privapp-com.motorola.dolby.dolbyui.xml` | a | 444 | `6e4b9d67515ab9491d8ed7fd9cb3764429c17b4a3c7ffdc35324bf8009e5c65b` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/permissions/privapp-com.motorol；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 10 | `system/etc/sysconfig/config-com.dolby.daxservice.xml` | a | 127 | `98df901ef2ed871d6967ae2d128b1501ff3dc01521a76467d10a67894d5cc90d` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/sysconfig/config-com.dolby.daxs；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 11 | `system/etc/sysconfig/config-com.motorola.dolby.dolbyui.xml` | a | 133 | `0f89899d15ed701823d3a56a483fcc5688bc651fea96a738e795847e6f5ee986` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/etc/sysconfig/config-com.motorola.d；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 12 | `system/vendor/bin/hw/vendor.dolby.hardware.dms@1.0-service` | a | 11752 | `6c64b37fdfe1355ceefb406a147807453999f4ca81831368a6d8d772132c0a44` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/bin/hw/vendor.dolby.hardware；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 13 | `system/vendor/etc/dolby/dax-default.xml` | a | 65538 | `60a65341af2fe14e940b9e71767fdd9157fec2a9ce43a1c96d58675b8216f0c8` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/etc/dolby/dax-default.xml;1.；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 14 | `system/vendor/etc/dolby_fallback/dax-default.xml` | a | 65538 | `60a65341af2fe14e940b9e71767fdd9157fec2a9ce43a1c96d58675b8216f0c8` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/etc/dolby/dax-default.xml;1.；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 15 | `system/vendor/etc/media_codecs_dolby_audio.xml` | a | 2495 | `a9f06021f402c68080e5b83e9af30ee38629f776d59f4d6ba417e28b75f71a65` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/etc/media_codecs_dolby_audio；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 16 | `system/vendor/lib64/impl_p.so` | a | 38984 | `bd6e5a0ea598b2ea51bd712f201d5dd76b4e2ffd3aafb951f91842fe69260205` | 原厂原件：1.0.5:12_vendor_lib64_impl_p.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 17 | `system/vendor/lib64/libdapparamstorage.so` | a | 24488 | `62c74c86cd055cf08ad9c48cf2026691967eb1b63233b46ddf6f3900fa79cbfc` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/lib64/libdapparamstorage.so;；module/dap（自写 shell） |
| 18 | `system/vendor/lib64/libdlbdsservice.so` | a | 389680 | `6278b239915b48d7176ce1d5bdb7f0b353b00d0c7f7d7f4c201924388a2af911` | 原厂原件：1.0.5:14_vendor_lib64_libdlbdsservice.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 19 | `system/vendor/lib64/libdlbpreg.so` | a | 24736 | `0b503ef6ce3746e11ea886aa7c6bdaa727410389340bd29312ba45c842369e0b` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/lib64/libdlbpreg.so;1.0.5:15；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 20 | `system/vendor/lib64/libdmsiface.so` | a | 167408 | `be5210ab700ad77a76ceaf39ac7c79bd9466315873e21f7bf6373d1712b39944` | 原厂原件：1.0.5:16_vendor_lib64_libdmsiface.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 21 | `system/vendor/lib64/libstagefright_soft_ddpdec.so` | a | 1997544 | `72cb560cce3c007f6809fdc3b641eace3ff61b68ecaae8616232ba923d971c16` | 原厂原件：1.0.5:18_vendor_lib64_libstagefright_soft_ddpdec.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 22 | `system/vendor/lib64/libstagefrightdolby.so` | a | 15728 | `098be480e28e46f37e85f530d1d86f8fd371496d1236a3063aebab04fe03ecef` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/lib64/libstagefrightdolby.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 23 | `system/vendor/lib64/libswdap.so` | a | 1405056 | `8a432d69c560a861a5e41fa98f9d3d68cb0bdec46bccf09176f241399e0c3e15` | 原厂原件：1.0.5:20_vendor_lib64_libswdap.so;1.0.5:24_vendor_lib64_soundfx_libswdap.so；module/dap（自写 shell） |
| 24 | `system/vendor/lib64/soundfx/libdlbdap.so` | a | 10272 | `027b8c54cd5950b1929ddd32837a94674a99e94006cd82db6963476b516ccd4e` | 原厂原件：1.0.5:21_vendor_lib64_soundfx_libdlbdap.so；module/dap（自写 shell） |
| 25 | `system/vendor/lib64/soundfx/libdlbvol.so` | a | 15744 | `1acc012762fbba8561817fe0ce6178ed595a71f6e12468f33fbf8ee47589a847` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system/vendor/lib64/soundfx/libdlbvol.so;1；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 26 | `system/vendor/lib64/soundfx/libswdap.so` | a | 1405056 | `8a432d69c560a861a5e41fa98f9d3d68cb0bdec46bccf09176f241399e0c3e15` | 原厂原件：1.0.5:20_vendor_lib64_libswdap.so;1.0.5:24_vendor_lib64_soundfx_libswdap.so；module/dap（自写 shell） |
| 27 | `system/vendor/lib64/vendor.dolby.hardware.dms@1.0-impl.so` | a | 38984 | `91875e114067074e658d38f7eea2ee072a40173456d6999e32c6c762142c198b` | 原厂原件：1.0.5:25_vendor_lib64_vendor.dolby.hardware.dms@1.0-impl.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 28 | `system/vendor/lib64/vendor.dolby.hardware.dms@1.0.so` | a | 6304 | `d7e1a91fd88fda0849a356f83678c98b3f958b28c31838f9710e2b6a2b5cb81d` | 原厂原件：1.0.5:26_vendor_lib64_vendor.dolby.hardware.dms@1.0.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 29 | `system_support/lib64/libhidltransport.so` | a | 10408 | `6a074398910157924dbb3fb421aacd2c59d4195f17a2de00b7dde5911c57b7c5` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system_support/lib64/libhidltransport.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 30 | `system_support/lib64/libhwbinder.so` | a | 10408 | `b8d161e1008f7e9c7840d8c6be1b6581f38064f9de1c0f047d1c605a0104bc4d` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system_support/lib64/libhwbinder.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 31 | `system_support/lib64/libutils.so` | a | 135560 | `bab9dc55580a3b68657c13bbc2766627167ae95128f28870c14b7cd69611b4f6` | 原厂原件：1.0.6:Dolby-Audio-Moto-G-Pro-Magisk-Module-main/system_support/lib64/libutils.so；原厂 1.0.5/1.0.6 包内同名文件（用户自备；不进仓库） |
| 32 | `iso/system/vendor/lib64/impl_p.so` | b | 38984 | `fefec8010311619a001c506af88159ef4f7a20d30b6a09bc5132e43b9f00bbea` | impl_p.so 同长度改名（25 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 33 | `iso/system/vendor/lib64/libgpro_ds_serv.so` | b | 389680 | `785029d010376d012d6dbf6cd9c45146a1132e58656ab059223c9e05ba38ae52` | libdlbdsservice.so 同长度改名（改 libgpro_* 与 /data/vendor/gprod 引用，+30 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 34 | `iso/system/vendor/lib64/libgpro_paramstore.so` | b | 24488 | `1d7b08081161f3724fe20a306792b7c2ac425fc29014aaaf56f3ea5c2e6987f3` | libdapparamstorage.so 同长度改名（13 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 35 | `iso/system/vendor/lib64/libgpro_pg.so` | b | 24736 | `cc393929e8a31b17c0887c6192041758308d4c3a3b78dc9c90def94242d10ceb` | libdlbpreg.so 同长度改名（19 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 36 | `iso/system/vendor/lib64/libswdap.so` | b | 1405056 | `87ab7bfe68b96ceb3ae0b2ebd7a2a8134cbeff12cabdc7b97f3cf662dc5c2e1f` | libswdap.so 同长度改名（19 字节差异）；module/dap（自写 shell） |
| 37 | `iso/system/vendor/lib64/soundfx/libdlbvol.so` | b | 15744 | `4ef234750fe838e7338a9178f394a54e99959ee19e5b31671cc8d5df76968ec5` | libdlbvol.so 同长度改名（19 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 38 | `iso/system/vendor/lib64/soundfx/libswdap.so` | b | 1405056 | `87ab7bfe68b96ceb3ae0b2ebd7a2a8134cbeff12cabdc7b97f3cf662dc5c2e1f` | libswdap.so 同长度改名（19 字节差异）；module/dap（自写 shell） |
| 39 | `iso/system/vendor/lib64/vendor.dolby.hardware.dms@1.0-impl.so` | b | 38984 | `ab46120c4f8bc55cd6baac78bb085f901836f982864448d9337ccb055f748529` | vendor.dolby.hardware.dms@1.0-impl.so 同长度改名（25 字节差异）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 40 | `system_support/lib64/libhidlbase.so` | b | 695472 | `ca0da26d8822202f5be6f26ecc85f58e2a5b955c196aa1a4733d7dd2e0547006` | 系统自带的真 libhidlbase.so（695,472 B，md5 与装置系统一致；原厂 1.0.6 包那份是 314da625）；原厂 1.0.5 同名库 + tools or docs 的替换配方（见 docs/B_RECIPES.md） |
| 41 | `iso/variants/effect-V2_types-V3/libdlbdap_aidl_v2.so` | c | 1537968 | `06a8b1246288f18883a05780f37a7e02be7f79f0a74599d7d31bc7e86b72a566` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 42 | `iso/variants/effect-V3_types-V4/libdlbdap_aidl_v3.so` | c | 1622480 | `c8f643e2c461c08a59884f03736995b4bf35a879be11d14c7e7956511e05c8bc` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 43 | `iso/variants/effect-V4_types-V4/libdlbdap_aidl_v4.so` | c | 2903792 | `0271b79db6c55c7fbc74b4949fad74478b106f57db4c381cc8b42f973f6e11b4` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 44 | `system/vendor/lib64/soundfx/libdlbdap_aidl.so` | c | 3259456 | `8d088c3ff4544482a1bd5069d953952145a721c1ebfbeb776a64ba3e19052bcf` | 由 src/dolby_aidl_v4.cpp 编译（默认库，安装时被 variant 覆盖）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 45 | `variants/effect-V2_types-V3/libdlbdap_aidl_v2.so` | c | 1537968 | `694cde705428f3d44466f5decaa8dce5b631bb726881182fefc19ff4fbb695d1` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 46 | `variants/effect-V3_types-V4/libdlbdap_aidl_v3.so` | c | 1622480 | `ebeada228557ac96c9daaf9bc192be13508b5919723e17c1d4dfabc4faefdcb6` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 47 | `variants/effect-V4_types-V4/libdlbdap_aidl_v4.so` | c | 2903792 | `a7a676b5c08060d303a4e0ea23bd9080264b8c5cb528b1d51f036a2fb079e60e` | 由 src/dolby_aidl_v4.cpp 编译（V4/V3/V2 变体；iso 版为同长度替换 /data/vendor/dolby→/data/vendor/gprod）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 48 | `apk/daxService_update.apk` | e | 203145 | `82bc9dbdec416bb00726f990a86404076345d781e44f74b57dc1619b4eb16308` | 补丁后 APK：原厂 1.0.6 daxService 经 apply_patch.sh（删 8 smali + DaxService.smali diff + manifest 5 字节），签名 CN=<your-name>；patch/daxservice.diff + patch/smali_del.txt（原厂 1.0.6 daxService.apk 打补丁） |
| 49 | `apk/daxService_v108_signed.apk` | e | 203145 | `1b7e06365e0fb021c30e4437e26f02a675f0b43f9a7c2d6fcc3a9d6f96cd5141` | 补丁后 APK（与 daxService_update.apk 同源同内容，双名）；patch/（补丁后） |
| 50 | `apk/dolbyprovider.apk` | e | 53641 | `9bd5dd8040bc4e84d9c725ca698c799bd1c7199201d108857bb46b81e6d26274` | 自写 provider APK（由 build/apk/src 的 DolbyProvider.java 等编译，CN=<your-name>）；src/provider/DolbyProvider.java、DolbyEffectProxy.java |
| 51 | `apk/dolbyui_update.apk` | e | 14039322 | `9a869dc8e658679db18f4c492bb7ec034dd28cb8d4dcf807320f272739a6c7b2` | 补丁后 APK：原厂 1.0.6 MotoDolbyV3 + manifest versionCode 5011149→5011152 / persistent→1，重签 CN=<your-name>；patch/patch_ui_version.py（原厂 1.0.6 MotoDolbyV3.apk 改 manifest） |
| 52 | `system/priv-app/MotoDolbyV3/MotoDolbyV3.apk` | e | 14039320 | `a3bec78b3c6acfb00a5cf9124eabf60f5f2e579463fd47a7ae7e56b5ea4666de` | 补丁后 APK（= apk/dolbyui_update.apk 的旧版）；patch/（补丁后） |
| 53 | `system/priv-app/daxService/daxService.apk` | e | 203144 | `0012104880456d9504dd864bdf9f9cc3ee3be33c330083dfef9a6f2b53b08804` | 补丁后 APK（= apk/daxService_update.apk，安装期副本）；patch/（补丁后） |
| 54 | `.aef_orig/etc_audio_effects.xml` | d | 7544 | `26b54895f82ece727f871568e6099a6e890e63125e3549b1eb61e91e6f4c2c9b` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 55 | `.aef_orig/system_etc_audio_effects.xml` | d | 7544 | `26b54895f82ece727f871568e6099a6e890e63125e3549b1eb61e91e6f4c2c9b` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 56 | `COMMANDS.txt` | d | 3468 | `8a4e87007c8b775874f8db78f086de05101ade942fda8f11123e81e9d0555ebc` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 57 | `README.txt` | d | 16467 | `63e2cd5cd30cc73f53310e981e89153d6c6d0967a39fd4b4f119daa34aab08d3` | 自写 README（随版本改写）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 58 | `action.sh` | d | 1796 | `8886cf0ad2ec4c7c70fb6f1e8fffbbe42acb35f81be9f4c6e96eb9785b9ab3be` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 59 | `aef_merge.sh` | d | 12239 | `7d470eff36c3dc7ddb9dd8ca09c4a629ab8650c7bc69235478dc92faa8be88b2` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 60 | `aef_src.vendor_etc_audio_sku_parrot_audio_effects_config.xml.sha` | d | 65 | `2f4a7a44449f59cb4f3a2003a2439d1d9d634824411c501db945eb23396c287f` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 61 | `apk/VERSIONS` | d | 62 | `fd68f53ca3416e771ce6d223b9140a5de0f7eae6149981b65388506753f9f442` | 自写文本（apk/VERSIONS 版本表）；module/ 或 docs/（自写，仓库内） |
| 62 | `apk/daxService.apk.bak_v107` | d | 207336 | `87b62f8a9ed8412bdbc7f501ed89734140dabd828757adb1a83abf6777a6f1a3` | 历史备份 APK（v107 候选，非现役）；（历史 v107，非现役；不可重建） |
| 63 | `apply_v162.sh` | d | 1103 | `c587bfa00a82a063093d7d186f091fab4d329fdf4e010df23bf3b4979f45dbfe` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 64 | `audio_effects_provision.sh` | d | 12385 | `46fc13b52ec29b82bb18dcf9340f584a62a44928079968200b3cee84828d05b1` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 65 | `backup/libdlbdap_aidl.so.ba0a73` | d | 1815056 | `ba0a73a8140626cb3633b38b25b9b035f4ea263045cdd705168d63afd6267552` | 历史备份（非现役；libdlbdap_aidl.so 的旧编译）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 66 | `backup/libdlbdap_aidl.so.orig_bec` | d | 1815056 | `c04b8e931e3c3d65a2a751042d9e8b17ed79cac41edb8749b6e1d858bf0febf9` | 历史备份（非现役；libdlbdap_aidl.so 的旧编译）；src/dolby_aidl_v4.cpp (+ build/v293_build_static.sh / v329_build.sh) |
| 67 | `conflict_precheck.sh` | d | 13827 | `bc6563a6f12d1bb75e9d2e3113edf3c719ffb89bb2649b383461b4caa8894bf4` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 68 | `customize.sh` | d | 21537 | `8486960b16112a471b23e15b08d316c083cbd305b6119d0f5f276142220d4032` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 69 | `dap` | d | 3413 | `8e19a5bda4b95ec1e684b48e6673f1131da75aad734994226f5a57bf987ac649` | 自写脚本/配置/模板（文本）；module/dap（自写 shell） |
| 70 | `dbfiles/dax_schema.sql` | d | 4383 | `7985e82be08c82ebc9c2dd79f6f0b1814f40995ec2825ba1f47444c40b39806a` | 自写的空表结构（只有 CREATE TABLE 语句，无任何调音数值）；由 dbseed.sh 在设备上建空表，调音数据由原厂库启动时按本机 dax-default.xml 自行灌入 |
| 70a | `dbseed.sh` | d | 1301 | `ee737752a85c4eb20649dbc5ed453200c590d5a59d2972512926fa5258104c58` | 自写辅助脚本：库缺失或 0 字节时，用 dbset 按 dbfiles/dax_schema.sql 建空表 |
| 71 | `dbset` | d | 1443392 | `860d49d199346b06069a39be158ebc0c2b445548161bee9626f92a7455e25016` | 自写脚本/配置/模板（文本）；（SQLite 3.46.0 官方 CLI；tools/build_dbset.sh 从 sqlite.org 重建） |
| 72 | `disabled_modules.txt` | d | 0 | `e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855` | 空文件（运行时占位；md5 与 .gitkeep 相同，故被原厂匹配命中）；module/ 或 docs/（自写，仓库内） |
| 73 | `dolby_guard.sh` | d | 5276 | `c5bf970860a8257f75aa58a7f8c74b9ec949c4a4415d04d164374e12fcbd57ce` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 74 | `dolby_install.sh` | d | 3833 | `adab41e7ab3e9e6ecd4b4e16e0e67f1bbe1a864122e077cb6e3f31323b932c43` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 75 | `dolby_selfcheck.sh` | d | 3926 | `ca0b14bd3c631e8e00ec56d555d92faecdab45fa1e3086b54d0ca8131d767886` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 76 | `dolby_snap.sh` | d | 1671 | `19c29b7190cc8319a0204587e87588173d7fb3378a4adf8c4a1f594c7030b0e3` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 77 | `dolby_takeover.sh` | d | 9642 | `11d57470407806f0b0bd51f275c7a452d425705613b5e113d9e5582f6a567a6b` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 78 | `engine_fnv.txt` | d | 27 | `2444bfe63c3b993bd288a4b47969c7439220206954079effb2e2ceeb3dafcadf` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 79 | `find_effect_hal.sh` | d | 1784 | `f063013a3720851d905a5050b9f178d368efbcb4f16ed0ce2d83df2a3dee2553` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 80 | `fix_uid.sh` | d | 2315 | `1d41e0dd4ec2ba2b59b2ecccecb5df1efb697e13134a0672ddca82bdc892b1c8` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 81 | `hal_gate.sh` | d | 13685 | `028993b3f9eecc4a84615c2e640ca4138e7237fd046f066825c7359529a5277f` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 82 | `health_check.sh` | d | 3994 | `9e46b69297c481fe78e47144cc691cd489333909e3b99f570bf63d96f77a8d93` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 83 | `iso/system/vendor/lib64/libhidlbdlb.so` | d | 48408 | `8f0ead78afd469c301ce6f57888aefdcfbc8d26626733e0c8a481e26f52138d3` | 自写 Y 垫片 libhidlbdlb.so（md5 fd7c4001 = Y_baseline/libhidlbdlb.y.VERIFIED.so；非原厂）；src/hidlbdlb/shim.c（+ build.sh） |
| 84 | `iso_dms.sh` | d | 1362 | `4b3f74c216be45fbb7ba55cedabc58ebe68301a3001dd7033c2739e77d584318` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 85 | `iso_lib.sh` | d | 5344 | `090c46204d17ca4bb1f229002a7b9942edc0ac9ffba4f459f4e2a093f20b32ef` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 86 | `iso_prepare.sh` | d | 2392 | `b688980726eb94626029a8acf69069cba715bb455b40ea414a44b485215e5797` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 87 | `iso_takeover.sh` | d | 7277 | `4365e1deabbd7a86095975a88e9de3e03c0e7fd6509035684ef054f8174ebfca` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 88 | `iso_wedge.sh` | d | 3290 | `ecda3762004fa60998c9f2f9c55f05b5515e8cc1a6263d1f87836a4496d67a9e` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 89 | `lib_provision.sh` | d | 9670 | `c9934094f354cec052c01f4cccc7f1f7c1a8dda2eb7ce6133d3c3616ff0e2e36` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 90 | `make_zip.sh` | d | 5289 | `24e8efaf83bc9a8ca111843e9c5df4d7af07ac8c9333f13d8acfbf283432b264` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 91 | `make_zip_v3.sh` | d | 9181 | `90efcc46addf3d1dc3276f129c6ef11b77de07891709f257c17fe3386815b8aa` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 92 | `module.prop` | d | 229 | `77723e8525371d7efcbe178707d44ea4067df554b9985ece7e1c6abda38c94df` | 自写脚本/配置/模板（文本）；**v4final 源码第 1 次整理：仅作者名改动（author=the tester→Android）** |
| 93 | `module_takeover.sh` | d | 8505 | `60ac06b5495bd48bc72a81888d3961440f05c11723feb4db9539d6861b24eb59` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 94 | `post-fs-data.sh` | d | 36866 | `fad2f90c54dd5a6bcb360be4a3349b93767be3de676b52eb9abac909d836d24d` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 95 | `reasons.txt` | d | 1203 | `7f8c484287b5811e4b84d82b320ddf563dc2846352f48427459c3675e3a83f23` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 96 | `sepolicy.rule` | d | 3387 | `c023612b15212f29da6764ab6b2ebb04cfddfc40cfc191c6850705c8a9538b68` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 97 | `service.sh` | d | 41202 | `9fdaa93352235e69295472f9fb530aaf171a9cebdd2847cdbdd556acf7702490` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 98 | `srb.sh` | d | 2358 | `cd495e1428fba57fa29e103ca097d6588885c5c77cdb58ddb433ce5e1677361f` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 99 | `system.prop` | d | 11820 | `2741f81dbb075fe96fbac7f21333c91ede301c5fcef5b78eb266137fa8ea0506` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 100 | `system/etc/default-permissions/default-com.dolby.daxservice.dolbyprovider.xml` | d | 488 | `8214d0bcbe7f6650122d40253a70e3b2b89c37c3a6478825cc249940cfa27590` | 自写脚本/配置/模板（文本）；src/provider/DolbyProvider.java、DolbyEffectProxy.java |
| 101 | `system/etc/permissions/privapp-com.dolby.daxservice.xml` | d | 584 | `f0685815dbb9c3c914d490fcf77a397a43cefc3ea8d9ce8fb0728f2dafb28921` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 102 | `system/etc/sysconfig/config-com.dolby.daxservice.dolbyprovider.xml` | d | 231 | `a98d1f39f4f9aac4750aa557f51064eb2fd7a71de701712eb4502af763078fc1` | 自写脚本/配置/模板（文本）；src/provider/DolbyProvider.java、DolbyEffectProxy.java |
| 103 | `system/vendor/etc/audio/sku_parrot/audio_effects_config.xml` | d | 10925 | `24c57944296997459edc1b29b7350a26a18ee585e396b7b5349f3b23f780f129` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 104 | `system/vendor/lib64/libhidlbdlb.so` | d | 48408 | `8f0ead78afd469c301ce6f57888aefdcfbc8d26626733e0c8a481e26f52138d3` | 自写 Y 垫片 libhidlbdlb.so（md5 fd7c4001 = Y_baseline/libhidlbdlb.y.VERIFIED.so；非原厂）；src/hidlbdlb/shim.c（+ build.sh） |
| 105 | `tester_report.sh` | d | 5722 | `b6099064c97a4ff577a1e2ab68d2ef39d15ebdb4519b531759eed40016395f85` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 106 | `umount_check.sh` | d | 8012 | `992a9644836b96d360630110b4b6f13bffaf53a7dfa76f27734f1da44d09d9ba` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 107 | `uninstall.sh` | d | 16891 | `779d1902a4579f430ca9b4d388d93d51cddfceb6a2f4d3b751f6e0212e911846` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） | ；v4final 源码第 1 次整理：仅注释改动（去掉工具名），运行逻辑与终版相同
| 108 | `variants/effect-V2_types-V3/needs.txt` | d | 65 | `063e3a642cadc8aff29cd3dc9f58eeb3d16a936b7d0016b63dfd583a7ddd14fd` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 109 | `variants/effect-V3_types-V4/needs.txt` | d | 65 | `063e3a642cadc8aff29cd3dc9f58eeb3d16a936b7d0016b63dfd583a7ddd14fd` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 110 | `variants/effect-V4_types-V4/needs.txt` | d | 65 | `063e3a642cadc8aff29cd3dc9f58eeb3d16a936b7d0016b63dfd583a7ddd14fd` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 111 | `vlout.sh` | d | 2424 | `b02981f76d452ee1e082dbd4ae04b9ba86fc1190b9341e141fdcf61c62954bf7` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |
| 112 | `vmb.sh` | d | 2347 | `b08441e59bd6ff74983ea7c220dfff22aee1e4c56da860e57c068eb07ac7bd5e` | 自写脚本/配置/模板（文本）；module/ 或 docs/（自写，仓库内） |

## 说明
- a 类 31 个：原厂 1.0.5 或 1.0.6 包内 md5 完全一致的文件，使用需自备原厂包（见 NOTICE）。
- b 类 9 个：8 个 iso 同长度改名库（4 条替换规则，见 docs/B_RECIPES.md）+ system_support/lib64/libhidlbase.so（设备系统自带真库，695,472 B）。
- c 类 7 个：libdlbdap_aidl（3 个 variants + 3 个 iso variants + 默认库），由 src/dolby_aidl_v4.cpp 编译。
- e 类 6 个：补丁后 APK（daxService / dolbyui / dolbyprovider / 系统 priv-app 副本）。
- d 类 59 个：脚本、配置、文本、备份（含自写 Y 垫片 libhidlbdlb.so：src/hidlbdlb/shim.c；dbset：SQLite 3.46.0 官方 CLI，tools/build_dbset.sh）。
- **dbfiles/dax_sqlite3.db（#70）不在仓库**：它是 Dolby/Motorola 调音数据，与 dax-default.xml 同类专有内容，不再随包发布。现改为随包 `dbfiles/dax_schema.sql`（空表结构，无数值）+ `dbseed.sh` + `dbset`：库缺失或 0 字节时在设备上就地建空表，调音数值由原厂库启动时按本机 dax-default.xml 自己灌入（已在真机上验证，见 docs/KNOWN_ISSUES.md ⑰）。不再需要用 `--src` 传入数据库。
