# 技术细节

版本：v3.9.8-v4final（30822）
验证环境：moto g100（portov）/ LineageOS 23 / Android 17（SDK 37）

---

## 一、架构总览

```
┌─────────────────────────────────────────────┐
│ Dolby UI (com.motorola.dolby.dolbyui)       │
│ com.dolby.daxservice                        │
└───────────────┬─────────────────────────────┘
                │ ContentProvider / daxservice
┌───────────────▼─────────────────────────────┐
│ audio HAL 进程（audiohalservice.qti, pid 1954）│
│                                             │
│  libswdap.so（原厂 DSP 引擎，未改动）        │
│  libgpro_ds_serv.so（原厂 DMS 业务层改名）   │
│  libdlbdap_aidl.so（自研 AIDL 垫片）         │
└───────────────┬─────────────────────────────┘
                │ AIDL Effect HAL
┌───────────────▼─────────────────────────────┐
│ audioflinger / audioserver                  │
└─────────────────────────────────────────────┘
```

**DMS 与 DSP 引擎同进程**，直接调用，链路内无 hwbinder。
证据：`v324/FINAL_20261224/UIB/SNAP.txt`（HAL pid 1954、加载 16 个 dolby/gpro 库）

---

## 二、隔离模式

G100 的 ROM 自带 Lunaris Dolby 栈，模块启用**隔离模式**：

| 项目 | 值 |
|---|---|
| 私有库名前缀 | `libgpro_*`（如 `libgpro_ds_serv.so`） |
| 私有数据目录 | `/data/vendor/gprod` |
| ROM 文件 | **不覆盖、不修改** |
| ROM 自带应用 | `org.lunaris.dolby` → `enabled=3`（disable-user） |
| 卸载 | 开机收尾时还原 |

**同长度改名的原因**：DMS 库内部有对自身库名/路径的字符串引用，改名必须保持字节长度一致，
否则内部字符串偏移错位；改名后同步修正引用。

证据：`v324/FINAL_20261224/UIB/SNAP.txt`（`org.lunaris.dolby enabled=3`）

---

## 三、v4 垫片

**只经 AELI + 标准 `process` / `command` 与引擎交互**，不含硬编码结构体偏移。

| 项目 | 值 |
|---|---|
| 名称 | `libdlbdap_aidl.so` |
| 大小 | 2,903,792 B（V4 变体未 strip） |
| 接口 | AIDL `IEffect`，AELI 工具链生成 |
| 描述符 flags | `00040210`（insert / insert pref: last / volume: none / **device indication: requires updates**） |
| 客户端 | 2 个，均为 `com.dolby.daxservice`（pid 4052） |
| 引擎数据 | float / 48000 / 3 ch |

`device indication: requires updates` 说明设备跟踪走框架指示位，不是轮询。
证据：`v333_G100_TEST2.txt`（`flags: 00040210`）、`v324/C330_PACK.txt`

---

## 四、变体选择规则

安装器读取设备 effect HAL 的 AIDL 接口版本（effect 主版本 + types 主版本），匹配 `variants/` 下的：

```
effect-V<N>_types-<M>
```

| 变体 | 大小（strip 后） | 工具链 | 验证程度 |
|---|---|---|---|
| effect-V2_types-V3 | 1,537,968 B | NDK r31-beta1 / clang 23.0.1 | 仅构建级【未实测】 |
| effect-V3_types-V4 | 1,622,480 B | NDK r31-beta1 / clang 23.0.1 | 仅构建级【未实测】 |
| effect-V4_types-V4 | 2,903,792 B | NDK r27c / clang 19.1.7 | **G100 真机实测** |

证据：`v324/C330_PACK.txt`、`v324/V331_SUMMARY.md`

---

## 五、构建配方

| 项目 | 值 |
|---|---|
| 构建脚本 | `v293` / `v295` / `v324`（历史沿革）、`gen_r1.sh`（AIDL 头生成） |
| STL | **静态 `__ndk1`** |
| NEEDED | 6 个：`libbinder_ndk.so libcutils.so liblog.so libc.so libdl.so libm.so` |
| 导出符号 | strip 前后一致 |
| 调试节 | strip 后 0 |

**V2/V3 的 AIDL 头**来自 AOSP **冻结接口 r1**（fmq 用 1）。与现役 V4 头有 9 处差异，
均为**末尾追加**，现役侧被删/改行数在头文件层面为 0（`Range.h`/`Flags.h` 的差异可见
`C328_GATE.txt` 里的 diff 清单）。
证据：`v327/C327_GEN.txt`、`v327/C328_GATE.txt`、`v324/C330_PACK.txt`

---

## 六、HIDL 审计结论

- 现役链路（HAL ↔ audioflinger ↔ 垫片 ↔ 引擎）**已无 hwbinder 传输**。
- 历史保留的 HIDL 符号垫片仅作符号提供者（`libhidlbdlb.so`），不做实际 HIDL 调用。
- G100 实测（2026-12-28）：`libswdap`、`libgpro_ds_serv`、`libdlbdap_aidl`、`vendor.dolby.hardware.dms@1.0`（及 `-impl`）、
  `libdmsiface`、`libgpro_paramstore`、`libgpro_pg`、`libhidlbdlb` 的传递依赖闭包里都没有 `libhidlbase`、`libhwbinder`、
  `libhidltransport`；音频 HAL 进程映射它们只是因为 HAL 自己的 HIDL 部分。`lib_provision.sh` 里还留着对它们的历史条目
  （平台缺库时才补）；源码构建不带这些库，所以那些条目在那里什么也不做。`libutils` 仍然需要。
- 未测试：平台已移除这些库或 HIDL 音频 HAL 的设备（例如未来的 Android 版本）。链路不使用 hwbinder，所以不依赖 hwbinder 设备节点。
- **不做 HIDL → AIDL 二进制改写**：原厂 DSP/DMS 库以机器码形式存在，改写需完整重写业务层，
  风险与收益不成比例；当前垫片方案已在 G100 上跑通并验收。

证据：`v324/V331_SUMMARY.md`、`v333_G100_TEST2.txt`

---

## 七、效果链验证事实

```
audio_flinger:
  name=DAP, implementor=Dolby Laboratories
  flags 00040210
  Clients: 2 × pid 4052 (com.dolby.daxservice)
  Engine data: float, 48000 Hz, 3 ch
```

**DSP 真在算的证据**：`logcat` 心跳 `hb ... dsp=1 broken=0 blk=<增长中>`，
且 PCMSTAT `diffSamples` 非零（历史上曾测得 99.47% 样本被 DSP 改写）。
证据：`v324/FINAL_20261224/UIB/SNAP.txt`（`blk=1027717 dsp=1 broken=0`）

---

## 2026-12-25 补充：DAP 效果的控制权

- `audio_flinger` 里 DAP 效果（UUID 9d4921da-…）的客户端表 `Pid Priority Ctrl Locked`：
  - **健康**：daxservice 两个句柄 —— `Priority 0 Ctrl yes` + `Priority -1 Ctrl no`（实测 pid 4139）。
  - **故障态**：只有 `pid 4112 uid 1000 Priority 100 Ctrl yes`（经 /proc 确认是 `org.lunaris.dolby`，
    system persistent、sharedUser android.uid.system、`enabled=3`），daxservice 无句柄 →
    UI 写参数被拒（`Dolby is not under control`）。
- 引擎心跳字段：`pkOut` 之上限为 32764（引擎内部上限，限幅或饱和）。
