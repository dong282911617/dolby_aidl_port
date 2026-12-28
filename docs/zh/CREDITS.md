# 来源与致谢

## 原始模块

本项目是 **reiryuki** 的 **Dolby Audio Moto G Pro** Magisk 模块（`DolbyAudio-v1.0.5`、`DolbyAudio-v1.0.6`）的移植。
原包**不在**本仓库里，请从它自己的发布渠道获取。

- 取自原包的东西（由你自己提供，本仓库不分发）：原厂 Dolby 库和配置文件，如 `libswdap`、`libdlbdsservice`、
  `dax-default.xml`，以及在本地打补丁的原厂 APK。
- 另有 14 个文件只存在于自带 Dolby 1.0.5 的 Motorola 原厂 ROM 里，在 `docs/FILE_ORIGINS.md` 里按 SHA-256 标识，
  用 `--src` 自己提供。
- 本仓库新增的部分：AIDL effect-HAL 垫片（`src/`）、隔离模式脚本、独立实现的 provider/daemon 类、Y 垫片源码、
  diff 补丁、`pack.py`、构建配方和文档。

## 本仓库不包含

- 不含 Dolby Laboratories、Motorola/Lenovo、reiryuki、LunarisDolby 作者的二进制或调音数据，也不含它们的反汇编清单。
- 不含调音数据库：`dbseed.sh` 在你的设备上建空表，由原厂引擎按你自己的 `dax-default.xml` 灌入。
- 不含签名密钥。

## 第三方

- `aidl-headers/`、`generated/`、`external/` 下的 AOSP 头文件与生成的 AIDL 代码：Apache-2.0（见 `NOTICE`）。
- SQLite 3.46.0 amalgamation（公有领域），用于构建 `dbset`。

## 许可

自写代码为 Apache-2.0（`LICENSE`）。其余内容归各自权利人所有。本项目与 Dolby Laboratories、Motorola/Lenovo、
reiryuki、LunarisDolby 作者无任何关联。
