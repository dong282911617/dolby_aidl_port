# V336/B 线终止说明（2026-12-24）

**状态：已终止，不再推进。v4final 为终版。**

本文留存原因：避免将来重复研究。看到这条线时先读本文，再决定是否需要重启。

---

## 1. 这条线原本要做什么

把原厂 Dolby 1.0.5 里所有 HIDL 代码（含符号、ABI、虚表、槽位表、虚函数）
全部用 AIDL 规范重写，目标是"运行时零 HIDL、符号表零 hidl 字样"。

## 2. 为什么停

### 2.1 收益与代价不成比例

**唯一收益**：`nm -D libswdap.so` 里不再出现 hidl 字样的符号名。

**代价**：
- 需改原厂 `libswdap.so` 的约 18 处机器码调用点
- 每处都要逐字节验证
- 真机失败模式隐蔽（the reviewer 原话：「一个字节错，就在某个 SET_PARAM 路径才崩」）
- 工期估计为 v4final 的 1.5–2 倍（乐观 1–2 周，悲观 3–4 周，无保证）

**功能上零收益**：声音、增益、稳定性、通刷性均不变。

### 2.2 关键认知纠正：通刷性与 HIDL 无关

**曾有的误判**：「全部换成 AIDL、没有 HIDL，就能保证通刷性」。

**实际结论（the reviewer 评审确认）**：

> 通刷性**一样**。覆盖面由 **effect AIDL 版本 + bionic/linker 规则**决定，
> **与 HIDL 桥接方式无关**。

决定通刷性的三个因素：

| 因素 | v4final 现状 |
|---|---|
| effect HAL 的 AIDL 版本（V2/V3/V4…） | 靠 V2/V3/V4 三个变体适配 |
| linker 命名空间规则（每次大版本可能变） | 与 HIDL 改造无关，任何方案都躲不过 |
| `libbinder_ndk` / AIDL 类型是否仍可用 | 与 HIDL 改造无关 |

**v4final 里那 120 个 HIDL 符号是空实现**，运行时不建 hwbinder 线程、不建连接、
不增加延迟。删掉它们不会让通刷范围变宽一个字。

---

## 3. 研究过程中确认的技术事实（有价值，留档）

### 3.1 libswdap 的 HIDL 面（实测）

```
21 个 HIDL 导入符号：
  1 个  IDms::tryGetService  → .rela.plt（唯一按名字解析的）
  20 个 IDmsCallbacks/IBase  → R_AARCH64_ABS64 数据重定位，填 DlbEffCallbacks 虚表默认实现
                                进程内无人调用（BIND_NOW，只要求符号存在）
```

### 3.2 IDms 方法槽位表（已实测确认，从 0x68 起）

```
0x68 registerClient          0xb0 getProfileNameLen
0x70 unregisterClient        0xb8 getProfileName
0x78 hasDecCP（待复核）      0xc0 getAvailableTuningDevicesLen
0x80 isMonoInternalSpeaker   0xc8 getAvailableTuningDevices
0x88 getDapEnabled           0xd0 getSelectedTuningDevice
0x90 isSharedParam           0xd8 setSelectedTuningDevice
0x98 getStoredParams         0xe0 setActiveDevice
0xa0 setDapParam             0xe8 getActiveDevice
0xa8 getDapParam             0xf0 setChannelCount
                             0xf8 getChannelCount
```

**注意**：早期误判为从 0x80 起（多算了 3 个 RELATIVE 槽），已更正。

### 3.3 libswdap 的版本情况

三份在流通，**代码段完全一致（0 行差异）**，只有依赖表和符号名不同：

| md5 | 来源 |
|---|---|
| `bc32b213…` | 原厂 1.0.5 包 `system/vendor/lib64/soundfx/` |
| `a65865b0…` | 模块现役（`libgpro_*` 改名版） |
| `43a99c6d…` | `Y_baseline/`、`re_1.0.5/src/` 历史版本 |

**这证明「绑死单个 md5」不可行**——若真要做 B 方案，守卫必须用结构验证而非 md5。

### 3.4 其他实测结论

- `tryGetService("default", false)` —— 服务名与 bool 参数（从字面量反推确认）
- `onDapParamUpdate` @ `0xabbc4`，GLOBAL 导出，可 dlsym
- `registerClient` 调用前有 `ldur x8, [x8, #-0x18]`（虚基类偏移），说明用了虚继承
- `EffectContext->[0]` 还有一个独立虚表对象（槽 0x08–0x60），非 IDms，疑似纯 Dolby 内部接口
- `process()` 热路径有 3 个 IDms blr，都在条件分支内，非无条件调用

### 3.5 反汇编资产（保留，勿删）

`/sdcard/dolby-port/re_1.0.5/`（729.9 MB）含 1.0.5 全套反汇编：

```
asm/24_...soundfx_libswdap.so.asm   6.0 MB / 175,503 行（带 PLT 标注）
asm/14_...libdlbdsservice.so.asm    2.9 MB / 61,502 行
asm/16_...libdmsiface.so.asm        1.0 MB / 19,738 行
asm/17_...libhidlbdlb.so.asm        4.2 MB / 89,257 行
+ callgraph/*.csv（caller/callee 地址与调用类型）
+ src/（原始 so 文件）
```

**这份资产是未来任何重研究的起点，不要重新反汇编。**

---

## 4. 如果将来要重启，从哪开始

1. 先读本文件，确认动机是否仍是"符号表干净"（若是，建议不要做）
2. 如果动机变成"有实际功能收益"，重新评估
3. 技术起点：
   - 反汇编资产在 `re_1.0.5/`，不用重做
   - 槽位表见本文 §3.2
   - 阶段 1 取证结果见 `v336/phase1/` 与 `v336/phase1b/`
   - the reviewer 的方案见 `v338/V338_REPLY.md`、`v339/V339_REPLY.md`
4. **守卫方式必须是结构验证 + 特征码，不能用 md5**

---

## 5. 当前主线

**v4final（v3.9.8-v4final / 30822）为终版。**

- 模块：`/data/adb/modules/dolby_aidl_port`
- 终版包：`dolby_aidl_port_v3.9.8_V4FINAL_20261224.zip`
- md5：`313e9a513b3b1db1a1bf640c8bd01525`
- 状态：G100 已验收，DSP 正常（`dsp=1 broken=0`），UI 库 10 行无重复

**不再出新模块包**，除非 A/B 录音或终态快照发现问题。

---

## 6. 保留清单（用户要求全部保留）

```
/sdcard/dolby-port/v336/     方案文档与阶段 1 回执
/sdcard/dolby-port/v337/     the reviewer 评审
/sdcard/dolby-port/v338/     B 方案设计
/sdcard/dolby-port/v339/     槽位修正
/sdcard/dolby-port/re_1.0.5/ 1.0.5 全套反汇编（729.9 MB）
```

**用户明确要求：全部保留，怕以后要用。**
