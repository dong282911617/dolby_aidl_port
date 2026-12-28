# 移植指南（给想做 V2/V3/V5+ 的开发者）
## 架构一句话
Effect HAL 版本由系统决定。模块按 HAL 的 effect AIDL 版本挑变体库：`variants/effect-V<N>_types-V<M>/libdlbdap_aidl*.so`。变体库是同一份 C++ 源码、用对应版本的 AIDL 头编出来的。
## 加一个新变体
1. 取目标 Android 版本的 AOSP `hardware/interfaces/audio/aidl`（effect-V<N>）与 `android.media.audio.common.types-V<M>` 的 **冻结（frozen）版本** 头，用 aidl 工具生成 NDK 头（我们用 `gen_r1.sh` 一类脚本）。
2. 用同一份源码（`dolby_aidl_v4.cpp`）和该头集构建（参考 `build_variant.sh`；NDK 版本和 clang 版本写进变体目录的 BUILD_INFO）。
3. 构建级检查：NEEDED 列表只含 liblog/libc/libm/libdl/libbinder_ndk/libc++ 等预期库；无 `NSt3__1` 混用；符号检查脚本通过。
4. 放入 `variants/<名字>/`，安装器按 ROM 效果库里的 `effect-V<N>-ndk` 字符串选择（见 `iso_lib.sh: iso_mirror_variant`）。
5. 实机验收（见 TEST_REPORT_TEMPLATE.md）：效果注册、`dumpsys media.audio_flinger` 里 DAP 链存在、DAP 心跳 dsp=1 broken=0 blk 增长、UI 开关生效、冷启动 3 次、禁用/启用/卸载还原。
## 不要提交
Dolby 二进制/APK、签名密钥、任何日志转储。
