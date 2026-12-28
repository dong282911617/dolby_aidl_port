# V361 路线 1 只读可行性检查：DS1 参数 ID 与 DAX3 引擎对照

日期：2026-12-26
性质：只读静态分析；未改模块、未改源码、未刷机、未启动任何实验
结论：**36 个 DS1 参数 ID 里 34 个 DAX3 认（同名 setter），2 个不认；其中 1 个是 GPro 配置实际在用的参数。按判据 → 停在这一步。**

---

## 1. 比的两个库

| 引擎 | 文件 | md5 | 大小 |
|---|---|---|---|
| DS1（GPro 原厂 / 现役） | 模块 `system/vendor/lib64/libswdap.so`（= 1.0.6 包内 lib64/soundfx 那个） | `bc32b213f4b1a80d4b99acd74a3fb39c` | 1,405,056 |
| DAX3（Lunaris / ROM 自带） | `/vendor/lib64/soundfx/libswdapaidl.so` | `9a0fde9869c0e97a13d1400aa991f139` | 2,722,456 |

比的对象是两边同名的参数入口：

- DS1：`dolby::Dap2Process::setParam(DapParameterId, int const*, int)`（0xb010c）
- DAX3：`dolby::Dap2Process::setParam(int, int const*, int)`（0x27db88）

两边都按 4 字节 4CC（如 `dplp`、`dvla`、`beon`）做比较树分派，命中就 `bl` 到对应的 `dap_cpdp_*_set`。

## 2. 方法

1. 用 llvm-objdump 反汇编两个 `setParam`。
2. 自写一个只读的 AArch64 分派模拟器（sim.py，只跑比较树/分支/查表/跳转，不执行副作用）：
   命中后 `bl` 到具体 `dap_cpdp_*_set` 记为「接受」，走到 `w23=-2` 返回记为「拒绝」。
3. 从两个函数里提取全部 ASCII 4CC 常量（DS1 60 个、DAX3 99 个，并集 113 个）逐个对照。
   另用 `llvm-nm` 对比了两库导出的 `dap_cpdp_*_set` 符号集。

注：DAX3 的 `setParam` 有若干 `ldrb w8,[x19,#0xfa]` 之类的运行时门控字节，模拟取 0；
下面 34 个共同项不经过这些门控，结论与运行时状态无关。

## 3. 结果

**DS1 的 `setParam` 直接接受 36 个 4CC**；其中 **34 个 DAX3 也接受，且落到同名 setter**（同名同参数）：

```
dplp dvla dvle dvli dvlo dvme dvmc preg pstg
beon becf bexe bexf geon ieon ceon aoon deon
aron arod arde artp ngon poon dfsa dhsa dhfm
vbsg vbog mave miee mdee mdle msce
```

**DS1 认、DAX3 不认的 2 个**：

| 4CC | DS1 落点 | 说明 |
|---|---|---|
| `arra` | `dap_cpdp_regulator_relaxation_amount_set` | **GPro 的 `dax-default.xml` 里有 `<regulator-relaxation-amount>`（4 处）**；DAX3 导出的 setter 里没有 `relaxation_amount` |
| `vcbf` | `android::VectorImpl::clear` + `appendArray` | 不是 cpdp setter，是把一个数组存入 `this+0xa0`（complex equalizer 系数缓存）；DAX3 不接受这个 ID |

**反向：DAX3 多出 22 个 DS1 没有的 setter**（DAX3 新功能，不影响「是否认 DS1 的 ID」，
但说明两代参数集不是超集关系）：hearing protection 5 个、virtual bass rolloff/harmgains/blend/compressor、
bass mbdrc、regulator distortion slope / sibilance、advanced virtualizer、rs、ltrt3d 等。

## 4. 判定（按你给的规则）

> 参数 ID 对不上 → 停在这一步，不进入实现；对得上 → 另开独立分支。

- 36 个里 **34 个对得上**（同名 setter），**2 个对不上**；
- 其中 `arra`（regulator-relaxation-amount）是 GPro 的 `dax-default.xml` 实际在用的配置项，
  不是冷门边角；
- 按规则属于「对不上」→ **停止，不进入实验版实现**，v4final 保持原样。

## 5. 若想继续，需先决定的两件事（都还没做）

1. `arra`：DAX3 没有同名 setter；是移除还是改名（例如带高位字符的 4CC 表里）需要再一轮对照。
2. `vcbf`：DS1 把 complex equalizer 系数数组存到 `this+0xa0`；DAX3 走哪条路需要确认。

## 6. 复核材料

- 随本目录发布的工具：`sim.py`、`scan.py`。
- **输入文件不随仓库提供**：`ds1_setparam.txt`、`dax3_setparam.txt`、`ds1_full.txt`、`dax3_full.txt`
  是专有库的机器码反汇编，不能再分发。请用 `objdump` 从你自己设备上的库（或你自己的 dump）自行生成。
- 未改动：模块目录、v4final 源码与垫片、`final/`、`github/`、`v359/`。
