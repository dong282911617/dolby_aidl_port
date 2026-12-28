# 安装与卸载

版本：v3.9.8-v4final（30822）
验证环境：moto g100（portov）/ Android 17 / AIDL effect HAL

---

## 一、刷入前提

| 条件 | 说明 |
|---|---|
| Root | KernelSU 或 Magisk |
| 架构 | arm64-v8a（64 位） |
| Effect HAL | **AIDL**（HIDL 老架构不适用） |
| Android | 15 及以上 |
| 存储 | ≥ 100 MB |
| 授权 | 安装器需要 KernelSU 授权，否则无法写 `/vendor` |

**G100 之外全部【未验证】**。

---

## 二、刷入

```
KernelSU / Magisk 管理器 → 模块 → 从本地安装
→ 选 dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip
```

安装过程中会看到：

```
- 检测 effect HAL 类型与 AIDL 版本
- 选择 variant（effect-V*_types-V*）
- 检测 ROM 自带 Dolby（决定是否启用隔离模式）
- 备份原配置
- 检测其他 Dolby 模块（冲突则 SKIP）
```

**冲突处理**：若已启用其他 Dolby 模块，本模块会 SKIP。请先停用/卸载对方再装。

证据：`v324/C330_PACK.txt`（打包清单与变体大小）

---

## 三、重启（必需）

模块在**开机时**挂载生效，不重启无效。

**开机后必须打开一次 Dolby UI（`com.motorola.dolby.dolbyui`）**：

```
不打开 UI → daxservice 不启动 → DSP 引擎不初始化 → 无任何效果
```

这一步不能省。
证据：`v324/FINAL_20261224/UIB/SNAP.txt`（daxservice 进程 4052 与 DSP 心跳）

---

## 四、卸载

### 4.1 正确顺序

```
1. KernelSU 中卸载模块
2. 重启
3. 开机后自动完成收尾（还原 ROM Dolby）
4. 再重启一次，使还原结果生效
```

### 4.2 为什么需要重启两次

模块的还原动作在**开机脚本收尾阶段**执行（`uninstall.sh` / `service.sh` 路径），
第一次重启时模块文件仍在、收尾才开始跑；还原结果要在下一次开机才真正生效。

已两次验收：见 `TEST_REPORT.md` §4、证据 `V321_UNINSTALL_SUCCESS.md`、`V322_UNINSTALL_2ND.md`。

### 4.3 还原失败时的人工办法

**仅只读排查，不要执行任何修改 allowlist / umount / mount 覆盖的命令。**

```
1. 确认 org.lunaris.dolby 的启用状态
     dumpsys package org.lunaris.dolby </dev/null | grep -m1 enabled=
   期望：enabled=0 或 1（不再被 disable-user 挂住）
   若仍是 enabled=3，用系统 App 信息页手动「启用」——走 UI，不要用 pm

2. 确认 ROM 的 Dolby 库仍在原位
     ls -l /vendor/lib64/soundfx/ | grep -iE 'dolb|dlb|dap'
   模块不改 ROM 库；若文件缺失，说明是 ROM 侧问题，与本模块无关

3. 确认 ROM 库 md5 是否回落
     md5sum /vendor/lib64/libdlb*.so /vendor/lib64/soundfx/*.so
   注意：Lunaris 重新启用后 md5 会变，这是启用后的正常现象

4. 收尾日志
     /sdcard/dolby-port/ 下的 *_iso_restore*.log、*_uninstall_deferred.log
   若收尾没跑，重启一次再看
```

**不要做**：`ksud feature` / `module umount` / `allowlist` 相关操作，不要删除任何诊断目录。

证据：`C83_iso_restore_full.log`、`C84_iso_restore.log`、`C83_uninstall_deferred.log`、
`v324/FINAL_20261224/UIB/SNAP.txt`

---

## 五、已知注意事项

- 首次装后若出现开关/EQ 不保存，清除一次 Dolby UI 数据（见 `KNOWN_ISSUES.md` ①）。
- 不要同时启用多个 Dolby 模块。
- 卸载流程未走完（只删模块不重启）会留下 `enabled=3` 的残留状态。

---

# 2026-12-25 补充：禁用 / 还原 / 排障（实测）

## A. 禁用模块 ≠ 还原 Lunaris

- 在 KSU 管理器里**只点「禁用」不会还原 Lunaris**（`org.lunaris.dolby` 仍是 `enabled=3`）。
- **只有「操作」按钮或卸载才会还原**：点「操作」后提示「已还原」（Lunaris → `enabled=1`）。
- 正确顺序（实测通过）：**点「操作」（还原）→ 禁用或卸载 → 重启**。
- 禁用期间桌面会出现**两个杜比图标**：Lunaris（系统）与 Moto Dolby UI
  （`/data/app/…/base.apk`，用户应用；禁用不删它，此时无效）。卸载才清理。

## B. 启用回来

- 管理器里「启用」→ 重启 → v4final 恢复、Lunaris 再次被屏蔽（`enabled=3`）、放歌后 `dsp=1 broken=0`。

## C. Dolby UI 偶发「正在加载」、切不了档位怎么办

- **冷重启手机一次**（实测有效）。
- **不要**清 UI 数据（本次清后反而进入切不了档的状态），**不要**杀进程、**不要**改「卸载模块/内核卸载」开关（实测无效）。
- 若再次出现：不要重启，先跑 `v353_ctrl_diag.sh <TAG>`（只读）抓现场，再冷重启。

## D. 出问题怎么办（速查）

1. 先看心跳：`logcat -d | grep 'DolbyDapAidl: hb ' | tail -1` → 有 `dsp=1 broken=0` 且 blk 在涨 = 引擎在算。
2. 看模块日志：`/data/adb/modules/dolby_aidl_port/service.log`、`/data/adb/gpro/iso_state.tsv`。
3. 看 `reasons.txt` 里是否有 `[SKIP]`。
4. 停用：管理器禁用模块（要还原 Lunaris 先点「操作」）→ 重启。
5. 安全模式 / 禁用模块后重启即可回退；**不要批量删 disable 文件**。

## E. 首次设置提醒

- 若首次启动后档位/EQ 保存异常，优先**重启一次**；不要再默认推荐清 UI 数据。
- 插过 USB 耳机后 UI 数据库会多一条 USB 设备行（正常）。
