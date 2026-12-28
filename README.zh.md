# dolby_aidl_port

给音频**效果 HAL 是 AIDL** 的新 Android（15 及以上）做的 KernelSU / Magisk 模块：把原厂 **Moto Dolby Audio 1.0.5 / 1.0.6**（reiryuki 打包的版本，DS1 引擎）接上去，同时保留原厂的 UI、DMS 和配置（DAX service、`dax-default.xml` 等）。

英文版见 [`README.md`](README.md)。

引擎本身不动。一层自写的 **AIDL 垫片**（`libdlbdap_aidl.so`）让 AIDL effect HAL 能加载它，模块负责和 ROM 自带的 Dolby 组件共存。

> **状态：实验性。只在一台设备上验证过。** 刷之前请先读下一节。

## 1. 验证状态

| 目标 | 状态 |
|---|---|
| Moto G100（"nio"/portov）、PixelOS、Android 17、内核 6.6、KernelSU 3.3.2 | **已验证**（见 `docs/TEST_REPORT.md`） |
| effect HAL 为 **V4** 的设备（V4 变体） | 与已验证设备同一变体 |
| effect HAL 为 **V2 / V3** 的设备（V2/V3 变体） | **只验证了能构建。没在对应设备上跑过** |
| Android 14 及以下、32 位、HIDL effect HAL | **不支持** |
| 其他 SoC（如联发科）、其他 ROM | **未验证**，先跑 `scripts/v364_preflight.sh` |
| 蓝牙耳机、USB 耳机 | **未测试** |

已做的测试（均在 G100 上）：与另一台手机上的原厂 1.0.5 安装做外录 A/B（在测量重复性范围内**未发现差异**；约 100 Hz 以下手机麦克风测不了）、压力与长时间运行（1 小时以上，无崩溃）、冷启动 3 次、禁用/启用演练、电平扫描。详情见 `docs/`。

## 2. 它是怎么工作的（简述）

- DS1 引擎（`libswdap`）是原厂的，在音频 HAL 进程里**用 CPU 软件处理**。它不是硬件 DSP；日志里的 `dsp=1` 只是效果总开关标志。
- 垫片由 `src/dolby_aidl_v4.cpp` 编译。每个 effect-HAL 版本一个变体（V2/V3/V4），安装器自动选。
- 模块自带自己的 DMS 实现，不依赖 ROM 的 Dolby 服务。
- **隔离模式**：原厂库按同长度改名（`libgpro_*`）、数据目录用 `/data/vendor/gprod`，并把 ROM 自带的 Dolby 应用（如 `org.lunaris.dolby`）用 `pm disable-user` 禁用掉，避免冲突。

## 3. 本仓库里有什么 —— 没有什么

**有**：`src/`（垫片、Y 垫片、provider/daemon/DMS 源码）、`module/`（安装与运行脚本）、`build/` 与 `tools/`（构建脚本）、`patch/`（APK 的小补丁和脚本）、`pack.py`、`docs/`、`scripts/`，以及 AOSP 头文件/生成代码（`aidl-headers/`、`generated/`、`external/`，Apache-2.0）。

**没有，也永远不要加**：任何 Dolby、Motorola 或 LunarisDolby 的二进制或 APK、reiryuki 的模块包、签名密钥。见 `NOTICE`。原厂文件由你自己准备。

模块用到的每个原厂文件及其 SHA-256 都列在 `docs/FILE_ORIGINS.md`。`pack.py` 按哈希找你的副本，原件不对或改过会在开始前报出来。

## 4. 你需要准备什么

1. 原厂 Dolby Audio Moto G Pro 模块 **1.0.5 和 1.0.6**（reiryuki 的仓库）。
2. **有 14 个文件不在 reiryuki 的包里**。它们来自一个带 Dolby 1.0.5 的 Moto 原厂 ROM（`vendor` 分区：`libdmsiface.so`、`impl_p.so`、`libdlbdap.so`、`libswdap.so` ……）。只按 `docs/FILE_ORIGINS.md` 里的 SHA-256 识别，解出来的目录用 `--src` 传进去。
3. **不需要调音数据库。** 模块在设备上建空表（`dbfiles/dax_schema.sql` + `dbseed.sh`），原厂引擎按设备自己的 `dax-default.xml` 把数值灌进去（已在 Moto G100 上验证）。详见 `docs/KNOWN_ISSUES.md` 的「Parameter DB」（⑰）。
4. Android NDK（V4 用 r27c，V2/V3 曾用 r31-beta1）、`baksmali`/`smali` **2.5.2**、python3、GNU `patch`、APK 签名器，以及**你自己的 keystore**。
5. 一台 Android 15+、arm64、AIDL effect HAL 的已 root 设备。

## 5. 构建

1. 用 `build/` 里的脚本编垫片变体（`libdlbdap_aidl_v2.so`、`_v3.so`、`_v4.so`）。
2. 编 Y 垫片：`src/hidlbdlb/build.sh`。编 `dbset`：`tools/build_dbset.sh`（官方 SQLite 3.46.0 amalgamation，公共领域）。
3. `patch/apply_patch.sh <原厂 daxService.apk> <输出.apk>` 去掉 daxService 里的 HIDL 引用。会校验补丁后 class 的 SHA-256，不符就停。
4. `patch/patch_ui_version.py <in.apk> <out.apk> --version <n> --persistent 1` 只改 UI 的 manifest。
5. 从 `src/provider/` 编 provider APK，三个 APK 都用你的密钥签名。
6. 装配模块：
   ```
   python3 pack.py --orig105 DolbyAudio-v1.0.5.zip --orig106 DolbyAudio-v1.0.6-repo.zip \
       --src <dir with the 14 stock-ROM files> --built <dir with step 1-5 outputs> \
       --repo . --out dolby_aidl_port.zip        # 加 --check 只校验输入，不写文件
   ```
   你自己编的文件不会有和参考发布版相同的 SHA-256（工具链和签名不同）。这是预期的，会以 INFO 打印出来。

## 5a. 诊断脚本与固定路径

诊断脚本写到 `/sdcard/dolby-port/`，从 `/sdcard/Download/` 读；目录不一样就改脚本顶部的变量。这些只是输出位置（`tools/`、`build/`、`scripts/`，以及 `module/` 里少数辅助脚本）；装好的模块本身不依赖它们。

## 6. 安装、卸载与已知问题（必读）

**刷入 4 步**（先按第 5 节用 `pack.py` 打出模块 zip）：

1. 设备已 root（KernelSU 或 Magisk）。Android 15+、arm64、仅 AIDL effect HAL。
2. 在模块管理器里从存储安装这个 zip（模块 → 从本地安装）。不要手动装 APK。
3. 重启。模块只有重启后才生效。
4. 开机后打开一次 Dolby 界面。不打开的话 `daxservice` 不会启动，完全没有效果。

**刷前必读**

- 只在 Moto G100（portov）、Android 17（LineageOS 23）上验证过，其余全部未验证。V2/V3 变体只通过构建，蓝牙/USB 耳机未测试，不支持 Android 14 及以下、32 位和 HIDL effect HAL。
- 不要同时启用其它杜比模块：安装器发现冲突会跳过安装。
- 先备份，留好救援路径（第三方 recovery 或能进 fastboot）。

1. 先跑 `scripts/v364_preflight.sh`。设备不合格就别刷。
   预检还会查 `/system/lib64/libhidlbase.so`（Android 15+ 自带的平台库）；没有就判不合格——不要刷。
2. 走模块安装器。不要手工 `pm install`；非要做的话，得 `chcon u:object_r:apk_data_file:s0` 那个 APK。
3. 如果已经装了**同名但签名不同**的包，先 `pm uninstall --user 0 <包名>`，否则 `INSTALL_FAILED_UPDATE_INCOMPATIBLE`。
4. **开机后等约 4 分钟再打开 Dolby UI。** 更早可能闪退或没有效果。这是初始化时序，不是故障。
5. **禁用模块不会还原 ROM 的 Dolby 应用。** 要点模块的「操作」按钮，或者卸载，才会恢复。禁用期间可能看到两个 Dolby 图标。
6. UI 偶尔一直「正在加载」、切不了档。已确认的原因：ROM 的常驻 Dolby 进程（uid 1000）又被启动并拿到了 DAP effect 的控制权，UI 的写入被拒。冷重启可恢复；根因没修。发生时**不要先重启**：跑 `scripts/v353_ctrl_diag.sh F1` 抓现场，再重启。
7. 引擎有内部输出上限（采样峰值停在 32764）；最大音量 + 高电平音源会碰到。
8. 卸载后可手动删除 `/data/vendor/gprod`（里面也有参数库的 `.uninst` 备份）；见 `docs/zh/INSTALL_UNINSTALL.md`。
9. 自己编的 APK 与参考发布版字节不同。行为异常先对照 1–8，再提 issue。

## 7. 关于 provider / daemon 类

`src/provider/` 和 `src/daemon/` 里的 `DolbyAudioEffect` 和 `DsParams` 是按 `docs/PROTOCOL_SPEC.md`（只照数据格式与行为）写的**独立实现**。能编译、符合规范，但**还没在真机上验证过**。如果你编出来的版本「没效果」或 UI 切不了档，先对照 `docs/PROTOCOL_SPEC.md`，并用 `docs/PROVIDER_INTERFACE.md` 里的验收检查。

## 8. 怎么参与

- 在你的设备上跑 `scripts/v364_preflight.sh`，把输出贴到 issue 里。
- 验证 V2/V3 变体，按 `docs/TEST_REPORT_TEMPLATE.md` 写报告。
- Android 18 和非高通平台是开放方向。

**已关闭的方向**（见 `docs/V362/`）：把引擎换成别的 ROM 的 DAX3 引擎（参数 ID 对不上：`arra`、`vcbf`）；对 `libswdap` 做去 HIDL 的字节补丁（只改符号表，没有功能收益）。

## 9. 许可与免责

自写代码：Apache-2.0（`LICENSE`）；第三方内容：见 `NOTICE`；来源与致谢（含 reiryuki 的原始模块）：`docs/zh/CREDITS.md`。与 Dolby Laboratories、Motorola/Lenovo、reiryuki 或 LunarisDolby 的作者没有关联。刷机有风险 —— 先备份，留好救援路径，风险自负。
