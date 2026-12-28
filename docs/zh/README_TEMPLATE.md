# GPro Dolby AIDL Port (KernelSU module) —— <名称待定>

> **状态：实验性。仅在 moto G100（portov，Android 17）实机验证。V2/V3 变体仅构建级验证，其他机型/平台全部未验证。**

## 这是什么
把 Dolby DS1 音效以 AIDL effect HAL 方式接入的 KernelSU 模块（Android 15+，64 位，仅 AIDL effect HAL）。本仓库只含我们自己写的代码和脚本，**不含任何 Dolby/Motorola/Lunaris 的二进制或 APK**。

## 如何得到可刷入的模块
1. 自备合法获得的原厂 `DolbyAudio-v1.0.5.zip`。
2. 运行 `tools/pack.sh <原厂zip> <输出>`（做同长度符号改名并装配）。
3. 用 KernelSU 管理器刷入，重启。

## 重要说明
- 刷入后系统自带 Dolby（如 Lunaris）会被屏蔽（不改其配置）。**禁用本模块前先点"操作"按钮还原**；卸载也会还原。
- 已知限制：见 KNOWN_ISSUES.md（≤100 Hz 本方法不可测；高电平输入时输出贴引擎上限；UI 首次启动可能出现重复设备行；…）。
- 出问题：KernelSU 安全模式 / 在管理器禁用；不要批量删除 disable 文件。
- 风险自负。不提供 Dolby 文件；使用者自行承担合规责任。

## 想帮忙移植 V2/V3/V5+？
看 PORTING_GUIDE.md；测试后用 TEST_REPORT_TEMPLATE.md 回报（先抹掉序列号/账号等个人信息）。
