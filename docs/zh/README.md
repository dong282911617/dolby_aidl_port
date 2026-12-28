# GPro Dolby — AIDL 效果移植模块

**版本**：v3.9.8-v4final（versionCode 30822）
**平台**：Android 15–20，仅 64 位（arm64-v8a）
**验证环境**：moto g100（`portov`）/ LineageOS 23 / Android 17（SDK 37）

> **验证范围**：**只在 G100（portov）/ Android 17 上完成真机验证**。
> 其他机型、其他 ROM 全部【未验证】，仅完成构建级检查与静态分析。

---

## 限制（务必先读）

- **只验证过 moto G100（portov），系统 Android 17（LineageOS 23）**。其他机型、其他 ROM 全部【未验证】。
- **V2 / V3 变体仅构建级验证**（NEEDED=6、无 NSt3__1、导出符号 strip 前后一致），
  **未在对应 HAL 版本的设备上实机验证**。
- **仅支持 AIDL 效果 HAL（Android 15 及以上）**，仅 arm64-v8a；HIDL 效果 HAL 的机型（Android 14 及更老一类）不适用。
- **蓝牙耳机未适配、未测；USB 耳机路径未测**。
- 实现形态：自带 Dolby 引擎（原厂 `libswdap.so` 等）外包装一层自研 AIDL 垫片（`libdlbdap_aidl.so`）；
  **不做「去 HIDL 重写」**（原厂二进制仍带 HIDL 符号，但运行期零 HIDL 调用）。该方向列为社区可选方向。

---

## 这是什么

基于 **Moto Dolby 1.0.5（DS1 引擎）** 的 AIDL 效果 HAL 移植：

| 部件 | 来源 |
|---|---|
| DSP 引擎 | 原厂 `libswdap.so`（约 1.4 MB，**二进制未改动**） |
| DMS 业务层 | 原厂 `libdlbdsservice.so` 逻辑（隔离模式改名为 `libgpro_ds_serv.so`） |
| 效果 HAL 接口 | 自研 AIDL 垫片 `libdlbdap_aidl.so`，走 AELI + 标准 `process`/`command` |
| HIDL | 模块侧零 HIDL 传输依赖（审计见 `TECHNICAL.md`） |

`libdlbvolaidl.so` 是 G100 的 **ROM 自带**文件，不是本模块提供、也未被修改。

**关键架构**：DMS 与 DSP 引擎都跑在 audio HAL 进程内，同进程直接调用。
证据：`v333_G100_TEST2.txt`、`v324/FINAL_20261224/UIB/SNAP.txt`

---

## 适用范围

| 项目 | 支持 |
|---|---|
| Android 版本 | 15 – 20 |
| 架构 | 仅 arm64-v8a |
| Effect HAL 类型 | 仅 AIDL |
| 已验证机型 | moto g100（portov）单台 |
| 未验证 | 所有其他机型，含同芯片其他机型【未验证】 |

**变体选择**：安装时按设备 effect HAL 的 AIDL 版本自动选 `effect-V*_types-V*`，规则见 `TECHNICAL.md`。

---

## 构建工具链

| 变体 | NDK | clang |
|---|---|---|
| V4（effect-V4_types-V4） | r27c | 19.1.7 |
| V2 / V3 | r31-beta1 | 23.0.1 |

V2/V3 必须用 r31-beta1：当时宿主换成 aarch64，r27c 在该宿主上跑不起来。
**V2/V3 仅完成构建级验证**（NEEDED=6、无 `NSt3__1`、导出符号 strip 前后一致），
**未在对应 HAL 版本的机器上实测**【未验证】。

证据：`v324/C330_PACK.txt`、`v327/C327_GEN.txt`

---

## 安装

```
KernelSU / Magisk → 模块 → 从本地安装 → 选 dolby_aidl_port_v3.9.8_V4FINAL_*.zip
→ 重启（必需）
→ 开机后打开一次 Dolby UI
```

**开机后必须打开一次 Dolby UI**：不打开，`daxservice` 不启动、DSP 引擎不初始化，无效果。
详见 `INSTALL_UNINSTALL.md`。

---

## 会发生什么

**隔离模式**（当 ROM 自带原生 Dolby 栈时触发，G100 上即如此）：

```
✓ 模块改用私有库名 libgpro_* 与私有目录 /data/vendor/gprod
✓ 不覆盖 ROM 的任何 Dolby 文件
✓ 自动禁用 ROM 自带的 Dolby 应用（org.lunaris.dolby → enabled=3）
✓ 卸载后开机收尾时还原
```

证据：`v324/FINAL_20261224/UIB/SNAP.txt`（`org.lunaris.dolby enabled=3`）

**与其他模块共存**：安装时检测到其他 Dolby 模块会 SKIP。**不要同时启用多个 Dolby 模块。**

---

## 卸载

```
1. KernelSU 中卸载模块
2. 重启
3. 开机后自动收尾（还原 ROM Dolby）
```

**卸载后需重启两次**（第一次卸载，第二次使还原生效），原因见 `INSTALL_UNINSTALL.md`。
已两次验收：见 `TEST_REPORT.md` §4。

---

## 文档索引

| 文件 | 内容 |
|---|---|
| `INSTALL_UNINSTALL.md` | 刷入前提、重启要求、卸载流程、还原失败的人工办法 |
| `TECHNICAL.md` | 隔离模式、改名清单、垫片接口、变体规则、构建配方、HIDL 审计 |
| `TEST_REPORT.md` | 已验证项与证据、V306 更正、A/B 待补 |
| `KNOWN_ISSUES.md` | 已知问题（含未验证项） |

---

## 版本历史

| 版本 | 要点 |
|---|---|
| **v3.9.8-v4final** | V2/V3 变体改为 strip 版（1.54/1.62 MB）；V4 不变；终版 |
| v3.9.8-v4cand2 | 修正 `pm` 的 stdin 问题；加 provider 就绪门 |
| v3.9.8-v4cand1 | v4 垫片（AELI 标准接口，无硬编码偏移） |
| v3.9.7 及更早 | HIDL 时代 / 过渡期版本 |

终版包：`dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip`
md5 `313e9a513b3b1db1a1bf640c8bd01525`，自检 `No errors detected`。
证据：`v324/C330_PACK.txt`、`v324/V330_RESULT.md`

---

## 2026-12-25 补充

- A/B 对照（G75 原厂 1.0.5 vs G100 v4final）已完成：**整体增益与频谱形状未发现可测差异**；详见 `TEST_REPORT.md`。
- 压力测试（削波/采样率/并发）、长稳 1 h、冷启动 ×3、禁用/启用演练均通过。
- 已知：杜比 UI 偶发「正在加载」、切不了档位 → **冷重启恢复**，原因未完全定位（`KNOWN_ISSUES.md` ⑩）。
- 禁用模块 ≠ 还原 Lunaris：先点「操作」再禁用/卸载（`INSTALL_UNINSTALL.md` 补充 A）。
- 引擎输出有内部上限 32764（不是 32767），详见 `KNOWN_ISSUES.md` ⑪。
- 测试条件均为 音乐档 + 图形均衡器「语音增强」预设（非平直）。
