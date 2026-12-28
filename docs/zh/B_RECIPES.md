# B_RECIPES — b 类 9 个文件的精确改法（打包时用）

v4final 的 b 类 = 从**原厂 1.0.5** 库改出的 9 个文件。逐个配方如下（`verify_b.py` 可复算，8/8 PASS）。

## 1) 8 个 iso 同长度改名库：4 条**等长整串替换**

| 编号 | 旧串 | 新串 | 长度 |
|---|---|---|---|
| R1 | `libdapparamstorage.so` | `libgpro_paramstore.so` | 20→20 |
| R2 | `libdlbdsservice.so` | `libgpro_ds_serv.so` | 18→18 |
| R3 | `libdlbpreg.so` | `libgpro_pg.so` | 13→13 |
| R4 | `/data/vendor/dolby/` | `/data/vendor/gprod/` | 18→18 |

做法：对原厂 1.0.5 文件做**字节串 replace**（`bytes.replace(old,new)`，全部命中替换），长度不变、无需改 ELF 结构。

| v4final 路径 | 基础文件（原厂 1.0.5，`re_1.0.5/src/`） | 基础 md5 | 用规则 | 字节差 |
|---|---|---|---|---|
| `iso/system/vendor/lib64/impl_p.so` | `12_vendor_lib64_impl_p.so` | `70a5dce233bd47a7ef28f672b4e7cba3` | R1,R2 | 25 |
| `iso/system/vendor/lib64/libgpro_ds_serv.so` | `14_vendor_lib64_libdlbdsservice.so` | `25563c9e2bc7c85d691411b859cd3adc` | R1,R2,R4 | 30 |
| `iso/system/vendor/lib64/libgpro_paramstore.so` | `13_vendor_lib64_libdapparamstorage.so` | `42a91db5a1db6f7b42bc3e7f04583cf1` | R1 | 13 |
| `iso/system/vendor/lib64/libgpro_pg.so` | `15_vendor_lib64_libdlbpreg.so` | `d1cdb1aeade70989683aa92d377ab037` | R1,R3 | 19 |
| `iso/system/vendor/lib64/libswdap.so` | `20_vendor_lib64_libswdap.so` | `43a99c6dbfc030e16fc31498d0e73b68` | R1,R3 | 19 |
| `iso/system/vendor/lib64/soundfx/libdlbvol.so` | `23_vendor_lib64_soundfx_libdlbvol.so` | `495fd4e6a5ccea9d18688838c8cf31ef` | R1,R3 | 19 |
| `iso/system/vendor/lib64/soundfx/libswdap.so` | `20_vendor_lib64_libswdap.so` | `43a99c6dbfc030e16fc31498d0e73b68` | R1,R3 | 19 |
| `iso/system/vendor/lib64/vendor.dolby.hardware.dms@1.0-impl.so` | `25_vendor_lib64_vendor.dolby.hardware.dms@1.0-impl.so` | `e4a1ce368fe2690b2fe81fe3af43efee` | R1,R2 | 25 |

（这些字节差在依赖名字符串表里：`DT_NEEDED` 名 + 库内部 dlopen 字符串一并改，因为库内有自引用、
必须等长改名才能保持字符串偏移不变。见 TECHNICAL.md「同长度改名的原因」。）

## 2) 第 9 个 b 类：`system_support/lib64/libhidlbase.so` —— 不是改出来的

- 它是**设备系统自带的真 `libhidlbase.so`**（695,472 B，md5 `0d81a0e5…`）；
  原厂 1.0.6 包那份是 `314da625…`（不同）。
- 用途在 `lib_provision.sh`：`provision libhidlbase.so "<getOrCreateCachedBinder 符号>" /lib64`
  —— 依次查 `/system/lib64` `/system_ext/lib64` `/vendor/lib64` `/odm/lib64`：
  **有且符号齐 → 不动；缺库或缺符号 → 用模块自带 `system_support/lib64/libhidlbase.so` 补**。
  `post-fs-data.sh:49` 调 `lib_provision.sh --apply`。
- **建议**：仓库不要分发它；pack.sh 让使用者**从自己设备**的 `/system/lib64/libhidlbase.so`
  （或 `/vendor/lib64`）拷一份作为 `system_support/lib64/` 备用源即可。

## 3) a 类 31 个 vs 1.0.5 / 1.0.6（the reviewer V369 第 4 问）

| 结果 | 数量 | 文件 |
|---|---|---|
| **两者都有且 md5 一致** | 8 | `vendor.dolby.hardware.dms@1.0-service`、`dax-default.xml`×2、`media_codecs_dolby_audio.xml`、`libdapparamstorage.so`、`libdlbpreg.so`、`libstagefrightdolby.so`、`libdlbvol.so` |
| **仅 1.0.5 有（同 md5）** | 14 | `apk/dolbyui.apk`、`libdmsiface.so`×2、`libdlbdap.so`×2、`libswdap.so`×2、`impl_p.so`、`libstagefright_soft_ddpdec.so`、`vendor.dolby.hardware.dms@1.0.so`、`…@1.0-impl.so`、`libdlbdsservice.so`、`audio_effects.xml` |
| **仅 1.0.6 有（同 md5）** | 9 | 6 个权限/sysconfig xml + `system_support` 的 `libhidltransport.so`/`libhwbinder.so`/`libutils.so` |

同名但 md5 不同的（1.0.5 vs 1.0.6）：`libswdap.so`（`43a99c6d` vs `bc32b213`）、
`libdlbdsservice.so`（`25563c9e` vs `ac4fa1a9`）、`vendor.dolby.hardware.dms@1.0.so`（`6b9195f4` vs `caf79b28`）、
`vendor.dolby.hardware.dms@1.0-impl.so`（`e4a1ce36` vs `a807b880`）、`libstagefright_soft_ddpdec.so` 等
→ **v4final 的 a 类多数取自 1.0.5**（完整表见 `docs/V370/a_cmp.md`）。
