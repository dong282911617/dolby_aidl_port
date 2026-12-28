#include <sys/stat.h>
// Dolby DAP (Moto G Pro) —— AIDL 音效实现 M2b
// EN: Dolby DAP (Moto G Pro) — AIDL audio effect implementation M2b
// 自管轮询线程（不用 libfmq 的 EventFlag / shim hack，避免跳转到数据段崩溃）
// EN: own polling thread (no libfmq EventFlag / shim hack, avoiding a jump into the data segment and a crash)

#include <dirent.h>
#include <sys/system_properties.h>
#include "dolby_aidl.h"

#include <dlfcn.h>
#include <fcntl.h>
#include <pthread.h>
#include <sys/syscall.h>
#include <unistd.h>
#include <android/dlext.h>
#include <cstring>
#include <chrono>
#include <condition_variable>
#include <map>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <cmath>
#include <fmq/EventFlag.h>

#include <aidl/android/hardware/audio/effect/Flags.h>
// S192: GET path builds VendorExtension{DefaultExtension{effect_param_t passthrough bytes}}
#include <aidl/android/hardware/audio/effect/DefaultExtension.h>
#include <aidl/android/media/audio/common/AudioUuid.h>
#include <aidl/android/media/audio/common/AudioDeviceDescription.h>
#include <aidl/android/media/audio/common/AudioMode.h>
#include <log/log.h>
#include <link.h>
#include <sys/mman.h>
#include <errno.h>

using aidl::android::hardware::audio::effect::Flags;
using aidl::android::media::audio::common::AudioUuid;

namespace {

constexpr char kTag[] = "DolbyDapAidl";

// ===== S173 clean mode =====
// 只走 DMS：所有参数来自 /vendor/etc/dolby/dax-default.xml + /data/vendor/dolby/dax_sqlite3.db，
// EN: DMS only: all parameters come from /vendor/etc/dolby/dax-default.xml + /data/vendor/dolby/dax_sqlite3.db,
// 由原厂 libdlbdsservice 自己解析与计算。本库不再读写任何 .txt，也不再写 DB，
// EN: parsed and computed by the stock libdlbdsservice itself. This library no longer reads or writes any .txt, nor writes the DB,
// 以免与 daxService.apk / DolbyUI 争用同一份数据。
// EN: so as not to contend with daxService.apk / DolbyUI for the same data.
static constexpr bool kCleanMode = true;
// S180：例外 —— /data/vendor/dolby/dap_on.txt（总开关）**不受** kCleanMode 影响。
// EN: S180: exception — /data/vendor/dolby/dap_on.txt (master switch) is **not** affected by kCleanMode.
// 原因：UI 的开关经 provider → poller → dap_on.txt 才能到达 HAL，
// EN: Reason: the UI switch reaches the HAL only via provider -> poller -> dap_on.txt,
//       若禁读则该开关完全失效（实测复现）。其余 .txt 仍全部禁用。
// EN:        if reading is banned that switch stops working entirely (reproduced on device). All other .txt stay banned.

// ============================================================================
// S240：配置通道统一为**系统属性**，彻底不再用 /data/vendor/dolby/*.txt
// EN: S240: the config channel is unified on **system properties**, no more /data/vendor/dolby/*.txt at all
//
// 为什么改（开发者要求 + 三条真实教训）：
// EN: Why changed (developer request + three real lessons):
//   1) txt 需要 chown/chmod/chcon；跨 FUSE(/sdcard) 搬迁时 setfilecon 必失败，
// EN:    1) txt needs chown/chmod/chcon; setfilecon always fails when moving across FUSE (/sdcard),
//      曾把 /dev/null 做成普通文件 → 全机 App 白屏（audit/INCIDENT_DEV_NULL.md）
// EN:       once made /dev/null a regular file -> every app on the phone went white (audit/INCIDENT_DEV_NULL.md)
//   2) HAL 每秒 stat/open 这些文件本身是后台唤醒源（S165 已因此干掉 content query）
// EN:    2) the HAL stat/open of these files every second is itself a background wake source (S165 already killed content query for this)
//   3) 文件没有原子性：读到半行 = 半个参数；属性写入是原子的
// EN:    3) files are not atomic: reading half a line = half a parameter; property writes are atomic
//
// 命名：开关 vendor.audio.dolby.sw.<原名>   值 1/0
// EN: Naming: switches vendor.audio.dolby.sw.<original name>   value 1/0
//       数值 vendor.audio.dolby.cfg.<键>    十进制或 0x
// EN:        numeric vendor.audio.dolby.cfg.<key>    decimal or 0x
// 为什么用 vendor.audio.dolby.*：SELinux 里 `vendor.audio.` 前缀 = vendor_audio_prop，
// EN: Why vendor.audio.dolby.*: under SELinux the `vendor.audio.` prefix = vendor_audio_prop,
//   HAL(hal_audio_default) 对它可读可写，root shell 也能 setprop，无需改任何策略
// EN:    the HAL (hal_audio_default) can read and write it, root shell can setprop too, no policy change needed
//   （已实测 setprop/getprop 无 avc denial）。
// EN:    (measured: setprop/getprop gives no avc denial).
// ============================================================================
static inline bool cfgOn(const char* prop) {
    char v[PROP_VALUE_MAX];
    v[0] = 0;
    if (__system_property_get(prop, v) <= 0) return false;
    return !(v[0] == '0' || v[0] == 'n' || v[0] == 'N' || v[0] == 'f' || v[0] == 'F');
}
static inline int cfgInt(const char* prop, int def) {
    char v[PROP_VALUE_MAX];
    v[0] = 0;
    if (__system_property_get(prop, v) <= 0 || !v[0]) return def;
    char* e = nullptr;
    long r = strtol(v, &e, 0);
    if (e == v) return def;
    return (int)r;
}
// 取属性文本（值型配置：DMS 参数帧 / DB 命令 / tuning 名 …）。返回长度，0 = 未设置
// EN: Read a property as text (value-type config: DMS param frame / DB command / tuning name ...). Returns length, 0 = not set
static inline int cfgText(const char* prop, char* out, int cap) {
    if (!out || cap <= 0) return 0;
    out[0] = 0;
    int n = __system_property_get(prop, out);
    if (n < 0) n = 0;
    if (n >= cap) { out[cap - 1] = 0; n = cap - 1; }
    return n;
}
// 老"文件存在=开关"的路径 → 属性名：/data/vendor/dolby/xxx.txt → vendor.audio.dolby.sw.xxx
// EN: Old "file exists = switch" path -> property name: /data/vendor/dolby/xxx.txt -> vendor.audio.dolby.sw.xxx
// S252：solo 全量重放的一次性标志（每次 open() 复位）
// EN: S252: one-shot flag for a solo full replay (reset every open())
static std::atomic<bool> gSoloReplayDone{false};

// PROP_NAME_MAX = 32: property names longer than 32 chars are silently dropped
// (measured: the generated name for dmhook_enable was 34 chars -> unreadable).
// So map known legacy flag names to short property names instead of concatenating.
struct CfgMap { const char* file; const char* prop; };
static const CfgMap kCfgMap[] = {
    { "dms_slot20",            "vendor.audio.dolby.sw.slot20"    },
    { "dms_solo",              "vendor.audio.dolby.sw.solo"      },
    { "dms_noaidl",            "vendor.audio.dolby.sw.noaidl"    },
    { "dms_dryrun",            "vendor.audio.dolby.sw.dryrun"    },
    { "dms_shadow",            "vendor.audio.dolby.sw.shadow"    },
    { "dmhook_enable",         "vendor.audio.dolby.sw.dmhook"    },
    { "prefer_h1",             "vendor.audio.dolby.sw.preferh1"  },
    { "looper_probe_on",       "vendor.audio.dolby.sw.lp_on"     },
    { "looper_probe_off",      "vendor.audio.dolby.sw.lp_off"    },
    { "looper_pin_on",         "vendor.audio.dolby.sw.lp_pin"    },
    { "legacy_overlay_on",     "vendor.audio.dolby.sw.legacy"    },
    { "s166_notify_off",       "vendor.audio.dolby.sw.s166off"   },
    { "engine_allow_mismatch", "vendor.audio.dolby.sw.engok"     },
    { "engine_force_mismatch", "vendor.audio.dolby.sw.engbad"    },
    { "aidl_selftest",         "vendor.audio.dolby.sw.selftest"  },
    { "aidl_selftest_geq",     "vendor.audio.dolby.sw.selfgeq"   },
    { "ds_full",               "vendor.audio.dolby.sw.dsfull"    },
    { "dms_probe_store",       "vendor.audio.dolby.sw.pstore"    },
    { "dms_probe_b2",          "vendor.audio.dolby.sw.pb2"       },
};
// legacy flag path -> property name. Unknown names are treated as OFF (warn once).
static inline bool cfgFileOn(const char* path) {
    if (!path) return false;
    const char* base = strrchr(path, '/');
    base = base ? base + 1 : path;
    char name[96];
    size_t n = strlen(base);
    if (n >= sizeof(name)) n = sizeof(name) - 1;
    memcpy(name, base, n);
    name[n] = 0;
    size_t l = strlen(name);
    if (l > 4 && strcmp(name + l - 4, ".txt") == 0) name[l - 4] = 0;
    for (size_t i = 0; i < sizeof(kCfgMap) / sizeof(kCfgMap[0]); i++) {
        if (strcmp(kCfgMap[i].file, name) == 0) return cfgOn(kCfgMap[i].prop);
    }
    static bool warned = false;
    if (!warned) { warned = true; ALOGW("%s: unmapped switch name '%s' (S240: properties only)", kTag, name); }
    return false;
}


AudioUuid stringToUuid(const char* s) {
    AudioUuid u{};
    uint32_t t[10];
    if (!s || sscanf(s, "%08x-%04x-%04x-%04x-%02x%02x%02x%02x%02x%02x", t, t + 1, t + 2, t + 3,
                     t + 4, t + 5, t + 6, t + 7, t + 8, t + 9) < 10)
        return u;
    u.timeLow = t[0]; u.timeMid = t[1]; u.timeHiAndVersion = t[2]; u.clockSeq = t[3];
    u.node.insert(u.node.end(), {(uint8_t)t[4], (uint8_t)t[5], (uint8_t)t[6], (uint8_t)t[7],
                                 (uint8_t)t[8], (uint8_t)t[9]});
    return u;
}

const AudioUuid kDapType = stringToUuid("46d279d9-9be7-453d-9d7c-ef937f675587");
const AudioUuid kDapUuid = stringToUuid("9d4921da-8225-4f29-aefa-39537a04bcaa");

// ===== （1）描述符必须声明 deviceIndication / audioModeIndication =====
// EN: ===== (1) the descriptor must declare deviceIndication / audioModeIndication =====
// 机器级证据链：
// EN: Machine-level evidence chain:
//   ① 原厂 libswdap 的 effect_descriptor_t：+0x20 apiVersion=0x00020000、+0x24 flags=0x00040288
// EN:    a) stock libswdap's effect_descriptor_t: +0x20 apiVersion=0x00020000, +0x24 flags=0x00040288
//      （用 system_media audio_effect-base.h 常量解码：0x0008 INSERT_FIRST | 0x0080 VOLUME_IND |
// EN:       (decoded with system_media audio_effect-base.h constants: 0x0008 INSERT_FIRST | 0x0080 VOLUME_IND |
//        0x0200 DEVICE_IND | 0x040000 AUDIO_MODE_IND；原厂 name="DAP"）
// EN:         0x0200 DEVICE_IND | 0x040000 AUDIO_MODE_IND; stock name="DAP")
//   ② AOSP Effects.cpp:1459 sendSetAudioDevicesCommand 只在
// EN:    b) AOSP Effects.cpp:1459 sendSetAudioDevicesCommand only calls setDevices when
//        (mDescriptor.flags & EFFECT_FLAG_DEVICE_MASK) == EFFECT_FLAG_DEVICE_IND 时才调 setDevices；
// EN:         (mDescriptor.flags & EFFECT_FLAG_DEVICE_MASK) == EFFECT_FLAG_DEVICE_IND;
//      Effects.cpp:1494 EffectModule::setMode 同理只在 EFFECT_FLAG_AUDIO_MODE_IND 时才发 mode。
// EN:       Effects.cpp:1494 EffectModule::setMode likewise only sends mode on EFFECT_FLAG_AUDIO_MODE_IND.
//      HAL 侧 EffectConversionHelperAidl 也各自先查 flags.deviceIndication / .audioModeIndication，
// EN:       The HAL side EffectConversionHelperAidl also checks flags.deviceIndication / .audioModeIndication first,
//      没有就直接 return OK（等于静默丢弃）。
// EN:       without it returns OK directly (i.e. silently drops).
//   ③ 实测反证：旧描述符只有 INSERT_LAST → dumpsys 显示 "flags: 00000010 ... device indication: 不 set"，
// EN:    c) measured counter-proof: the old descriptor had only INSERT_LAST -> dumpsys shows "flags: 00000010 ... device indication: not set",
//      于是 S109(P1-b) 写的 setParameter(deviceDescription/mode) 接收侧一次都没被调用
// EN:       so the receiver of setParameter(deviceDescription/mode) written in S109(P1-b) was never called once
//      （logcat 里相关关键字命中数 = 0）。
// EN:       (logcat keyword hits = 0).
// 结论：不是"接得不对"，是"框架压根没通知我们"。补上标志，设备真值才有来源。
// EN: Conclusion: not "wired wrongly", but "the framework never notified us at all". Add the flags, then the real device value has a source.
// 刻意不改的两项：
// EN: Two items deliberately left alone:
//   volume 保持 NONE —— 原厂虽带 VOLUME_IND，但 EffectContext::setVolume(0xab680) 是空实现，
// EN:    volume stays NONE — stock carries VOLUME_IND, but EffectContext::setVolume(0xab680) is an empty implementation,
//     开了只会每次音量变化多一轮 binder + 一条 getParameter 失败告警，无收益；
// EN:      enabling it only adds one more binder round + one getParameter failure warning per volume change, no benefit;
//   insert 保持 LAST —— 改 INSERT_FIRST 会动效果链次序，属另一件事，不在本次范围。
// EN:    insert stays LAST — switching to INSERT_FIRST would change effect chain order, a separate matter, out of scope.
const Descriptor kDescriptor = {
        .common = {
                .id = {.type = kDapType, .uuid = kDapUuid, .proxy = std::nullopt},
                .flags = {.type = Flags::Type::INSERT, .insert = Flags::Insert::LAST,
                          .volume = Flags::Volume::NONE,
                          .deviceIndication = true,      // -> EFFECT_FLAG_DEVICE_IND (0x000200)
                          .audioModeIndication = true},  // -> EFFECT_FLAG_AUDIO_MODE_IND (0x040000)
                .name = "DAP",
                .implementor = "Dolby Laboratories",
        },
};

// ======== 与原厂 DlbEffect / EffectContext 对接的真实约定（全部由反汇编得出）========
// EN: ======== the real contract with stock DlbEffect / EffectContext (all from disassembly) ========
//
// buffer_config_s（单侧）56 字节：
// EN: buffer_config_s (one side) 56 bytes:
//   +0x00 u32 frameCount  +0x10 u32 sampleRate  +0x14 u32 channelMask
//   +0x30 u8 format       +0x32 u16 changedMask
// effect_config_s = in(56) + out(56) = 112 字节。
// EN: effect_config_s = in(56) + out(56) = 112 bytes.
// 【坑1】isConfigured() 只看 in/out 的 changedMask 是否非 0；mask=0 时 setConfig 会跳过
// EN: Pitfall 1: isConfigured() only checks whether in/out changedMask != 0; when the mask is 0 setConfig skips
//        真正的 configure（只 memcpy 配置），于是 process() 永远返回 -38(ENOSYS)。
// EN:         the real configure (only memcpy the config), so process() always returns -38(ENOSYS).
//
// audio_buffer_s：
// EN: audio_buffer_s:
//   【坑2】+0x00 是 8 字节 frameCount(size_t)，+0x08 data，+0x10 size。
// EN:    Pitfall 2: +0x00 is an 8-byte frameCount(size_t), +0x08 data, +0x10 size.
//         按 u32 布局写会让 process() 算出天文数字的 memcpy 长度 → 直接崩。
// EN:          writing a u32 layout makes process() compute an astronomical memcpy length -> instant crash.
struct rawcfg { unsigned char b[0x38]; };
struct rawcfg2 { rawcfg in, out; };

constexpr int kDapBlock = 256;  // Dolby DAP 要求帧数是 256 的整数倍
// EN: Dolby DAP requires the frame count to be a multiple of 256

// ============================================================================
// S341：effect_config_s 真实布局（反汇编 EffectContext::setConfig@0xa998c 逐条得出）
// EN: S341: real effect_config_s layout (from disassembly of EffectContext::setConfig@0xa998c, line by line)
//   缓冲 A（偏移 0 起，setConfig 的 x1，拷贝到 ctx+16 起 48 字节）：
// EN:    Buffer A (from offset 0, setConfig's x1, copied to ctx+16, 48 bytes):
//     +0    uint64 frames      （a9a00 ldr x9,[x19]        vs ctx+16）
// EN:      +0    uint64 frames      (a9a00 ldr x9,[x19]        vs ctx+16)
//     +16   uint32 sampleRate  （a99c8 ldr w10,[x19,#16]   vs ctx+32）
// EN:      +16   uint32 sampleRate  (a99c8 ldr w10,[x19,#16]   vs ctx+32)
//     +20   uint32 chanMask    （a99dc ldr w10,[x19,#20]   vs ctx+36）
// EN:      +20   uint32 chanMask    (a99dc ldr w10,[x19,#20]   vs ctx+36)
//     +48   uint8  format      （a99f0 ldrb w9,[x19,#48]   vs ctx+64）
// EN:      +48   uint8  format      (a99f0 ldrb w9,[x19,#48]   vs ctx+64)
//     +50   uint16 changedMask （a99bc ldrh w8,[x1,#50]）★ 变更位图在这里
// EN:      +50   uint16 changedMask (a99bc ldrh w8,[x1,#50]) * the change bitmap lives here
//   缓冲 B（偏移 0x38 起，setConfig 的 x2，拷贝到 ctx+72 起）：
// EN:    Buffer B (from offset 0x38, setConfig's x2, copied to ctx+72):
//     +56   uint64 frames      （a9a50 ldr x9,[x19,#56]    vs ctx+72）
// EN:      +56   uint64 frames      (a9a50 ldr x9,[x19,#56]    vs ctx+72)
//     +72   uint32 sampleRate  （a9a18 ldr w10,[x19,#72]   vs ctx+88）
// EN:      +72   uint32 sampleRate  (a9a18 ldr w10,[x19,#72]   vs ctx+88)
//     +76   uint32 chanMask    （a9a2c ldr w10,[x19,#76]   vs ctx+92）
// EN:      +76   uint32 chanMask    (a9a2c ldr w10,[x19,#76]   vs ctx+92)
//     +104  uint8  format      （a9a40 ldrb w9,[x19,#104]  vs ctx+120）
// EN:      +104  uint8  format      (a9a40 ldrb w9,[x19,#104]  vs ctx+120)
//     +106  uint16 changedMask （a9a0c ldrh w8,[x19,#106]）★
// EN:      +106  uint16 changedMask (a9a0c ldrh w8,[x19,#106]) *
//   变更位图 bits：bit0=sampleRate, bit1=chanMask, bit2=format
// EN:    change bitmap bits: bit0=sampleRate, bit1=chanMask, bit2=format
//   （a99c0 tbz w8,#1 → sr；a99d4 tbz w8,#2 → chan；a99e8 tbz w8,#3 → fmt）
// EN:    (a99c0 tbz w8,#1 -> sr; a99d4 tbz w8,#2 -> chan; a99e8 tbz w8,#3 -> fmt)
//   ⇒ 必须给 0x7（三位全置），否则对应字段不参与比较/拷贝。
// EN:    => must give 0x7 (all three bits set), otherwise the field takes no part in compare/copy.
//   ★ 之前错把位图写在 +0x32，导致 setConfig 认为"全无变化"，
// EN:    * previously the bitmap was wrongly written at +0x32, so setConfig thought "nothing changed",
//     ctx+66 / ctx+122（帧数/声道）恒为 0 → process() 每周期直接跳过 DAP 处理
// EN:      ctx+66 / ctx+122 (frames/channels) stayed 0 -> process() skipped DAP every cycle
//     → 输出==输入（这就是"在算但没增益"的最终机制）。
// EN:      -> output==input (this is the final mechanism of "computing but no gain").
// ============================================================================
// S343：rawcfg2 = { rawcfg in; rawcfg out; } —— 正好对应 effect_config_s 的 A/B 两个缓冲。
// EN: S343: rawcfg2 = { rawcfg in; rawcfg out; } — exactly matches the A/B buffers of effect_config_s.
//   每个 rawcfg（128B）内部布局（反汇编 EffectContext::setConfig@0xa998c 逐条确认）：
// EN:    Each rawcfg (128B) internal layout (EffectContext::setConfig@0xa998c, confirmed line by line):
//     +0    uint64 frames
//     +16   uint32 sampleRate
//     +20   uint32 channelMask
//     +48   uint8  format
//     +50   uint16 changedMask   ★ 变更位图（bit0=sr bit1=chan bit2=fmt）
// EN:      +50   uint16 changedMask   * change bitmap (bit0=sr bit1=chan bit2=fmt)
//   setConfig 把 A 的 [0,+48) 拷到 ctx+16 起，把 B 的 [0,+48) 拷到 ctx+72 起；
// EN:    setConfig copies A's [0,+48) to ctx+16 and B's [0,+48) to ctx+72;
//   process() 先看 ctx+66(帧数低16位) 与 ctx+122(帧数低16位) 是否为 0，为 0 就整段跳过。
// EN:    process() first checks whether ctx+66 (frames low 16) and ctx+122 (frames low 16) are 0; if 0 it skips the whole block.
void cfgSet(rawcfg& c, uint32_t frames, uint32_t sr, uint32_t chanMask, uint8_t fmt) {
    memset(&c, 0, sizeof(c));
    uint64_t f64 = frames;
    memcpy(c.b + 0x00, &f64, 8);          // frames（64 位）
    // EN: frames (64-bit)
    memcpy(c.b + 0x10, &sr, 4);           // sampleRate
    memcpy(c.b + 0x14, &chanMask, 4);     // channelMask
    c.b[0x30] = fmt;                      // format（+48）
    // EN: format (+48)
    uint16_t chg = 0x7;                   // ★ +50（0x32）变更位图
    // EN: at +50 (0x32) the change bitmap
    memcpy(c.b + 0x32, &chg, 2);
}

struct audiobuf { uint64_t frameCount; void* data; uint64_t size; };

// Dolby 自己的一套命令号（effectCommand 的 1 字节跳转表：target = 0xa80e8 + 表[cmdCode]*4）
// EN: Dolby's own command numbers (the 1-byte jump table of effectCommand: target = 0xa80e8 + table[cmdCode]*4)
enum : uint32_t {
    kCmdInit = 0, kCmdSetConfig = 1, kCmdReset = 2, kCmdEnable = 3, kCmdDisable = 4,
    kCmdSetParam = 5, kCmdGetParam = 8, kCmdSetDevice = 9, kCmdSetVolume = 10,
    kCmdSetAudioMode = 11, kCmdGetConfig = 14, kCmdOffload = 20,
};

using ProcFn   = int  (*)(void*, audiobuf*, audiobuf*);
using SetCfgFn = int  (*)(void*, const rawcfg2*);
using SetDevFn = void (*)(void*, unsigned);
using EnFn     = int  (*)(void*);

ProcFn   gProc   = nullptr;   // EffectContext::process
SetCfgFn gSetCfg = nullptr;   // EffectContext::setConfig
SetDevFn gSetDev = nullptr;   // EffectContext::setDevice

// S288: 每次设置设备时同步告知 dmsd，让它的 getActiveDevice 缓存是真实值
// EN: S288: every time the device is set, tell dmsd too, so its getActiveDevice cache is the real value
//   （原厂 DolbyManagerService::getActiveDevice 读的是自身 +0x94 的原子成员；
// EN:    (stock DolbyManagerService::getActiveDevice reads its own +0x94 atomic member;
//     替身把这个读转发给 dmsd，所以 dmsd 那份必须由这里喂真值）
// EN:      the stand-in forwards that read to dmsd, so dmsd's copy must be fed the true value from here)
typedef int (*EffectCmdFn)(void* self, uint32_t cmd, uint32_t cmdSize, void* pCmdData,
                           uint32_t* pReplySize, void* pReplyData);
EffectCmdFn gEffectCommand = nullptr;
EnFn     gEnable = nullptr;   // EffectContext::enable
EnFn     gDisable = nullptr;  // EffectContext::disable (S162: 配合 enable 解除 +0x08 幂等短路)
// EN: EffectContext::disable (S162: together with enable to clear the +0x08 idempotent short-circuit)
// P1-b：EffectContext::setAudioMode(audio_mode_t) @0xab684（转 vtable+0x38 -> EffectDap::setAudioMode）
// EN: P1-b: EffectContext::setAudioMode(audio_mode_t) @0xab684 (goes vtable+0x38 -> EffectDap::setAudioMode)
typedef int (*SetAudioModeFn)(void*, int);
static SetAudioModeFn gSetAudioMode = nullptr;

// ===== P1-b：框架下发的设备真相（deviceDescription）=====
// EN: ===== P1-b: the device truth sent by the framework (deviceDescription) =====
// 依据（audit/sw.dis 反汇编）：
// EN: Basis (audit/sw.dis disassembly):
//   EffectContext::setDevice(unsigned)  @0xab4fc
//     入参就是 AUDIO_DEVICE_OUT_* 位掩码；库内用 6 组 tst 映射成 Dolby 内部枚举
// EN:      the argument is the AUDIO_DEVICE_OUT_* bitmask; inside the lib 6 groups of tst map it to Dolby internal enums
//     （0x400|0x1bf0000 -> 0x400 HDMI，0x8000|0x2000000 -> 0x8000 REMOTE_SUBMIX，
// EN:      (0x400|0x1bf0000 -> 0x400 HDMI, 0x8000|0x2000000 -> 0x8000 REMOTE_SUBMIX,
//       0x3f0 -> 0x80 BT，0x6000|0x4000000 -> 0x4000 USB，0x180c|0x18000000 -> 0x8 耳机，
// EN:       0x3f0 -> 0x80 BT, 0x6000|0x4000000 -> 0x4000 USB, 0x180c|0x18000000 -> 0x8 headphone,
//       其它 -> 0x2/0x8）后再转给 EffectDap::setDevice 与 IDms::setActiveDevice。
// EN:       others -> 0x2/0x8) then forwarded to EffectDap::setDevice and IDms::setActiveDevice.
//     => 我们只负责把真机掩码原样传进去，映射交给原厂，不要自己拍。
// EN:      => we only pass the real device mask through as is, the mapping is the stock lib's job, do not invent it.
//   EffectContext::setVolume(int,const unsigned*) @0xab680 —— 整个函数只有 ret
// EN:    EffectContext::setVolume(int,const unsigned*) @0xab680 — the whole function is only ret
//     => 原厂就是空实现，volumeStereo 只记录不下发（不是我们偷懒）。
// EN:      => stock is an empty implementation, volumeStereo is recorded only and not sent (not our laziness).
//   EffectContext::setAudioMode(audio_mode_t) @0xab684 —— 转 vtable+0x38 -> EffectDap::setAudioMode
// EN:    EffectContext::setAudioMode(audio_mode_t) @0xab684 — goes vtable+0x38 -> EffectDap::setAudioMode
//     => 这条是真通道，要接。
// EN:      => this is a real channel, must be wired.
static std::atomic<unsigned> gFwDevMask{0};   // 0 = 框架还没告诉我们
// EN: 0 = the framework has not told us yet
static std::atomic<int>      gFwAudioMode{-1};
static float gFwVolL = 0.0f, gFwVolR = 0.0f;  // 只在本函数内读写（原厂 setVolume 是空实现）
// EN: read/written only inside this function (the stock setVolume is an empty implementation)
static std::atomic<unsigned> gPendDevMask{0};
static std::atomic<bool> gS209FadePending{false};   // S209b: close() 请求一次输出淡出 // 待下发（binder 线程 -> threadLoop）
// EN: S209b: close() requests one output fade-out / pending send (binder thread -> threadLoop)
static std::atomic<unsigned> gCurDevMask{0};  // S162: last applied setDevice mask (replayed on each new effect instance)
static std::atomic<int>      gPendAudioMode{-1};


// ===== （2）设备掩码还原：必须读 AIDL 的 (type, connection) 二元组 =====
// EN: ===== (2) device mask restoration: must read the AIDL (type, connection) pair =====
// 依据 ①AOSP media/audioaidlconversion/AidlConversionCppNdk.cpp getAudioDevicePairs()
// EN: Basis a. AOSP media/audioaidlconversion/AidlConversionCppNdk.cpp getAudioDevicePairs()
//      （legacy audio_devices_t ↔ AudioDeviceDescription 的唯一转换表）
// EN:       (the only conversion table legacy audio_devices_t <-> AudioDeviceDescription)
//      ②system_media audio/include/system/audio-hal-enums.h 的 AUDIO_DEVICE_LIST_UNIQUE_DEF 位值
// EN:       b. system_media audio/include/system/audio-hal-enums.h AUDIO_DEVICE_LIST_UNIQUE_DEF bit values
// 关键：**同一个 type 会对应多个 legacy 位**，只看 type 一定判错。
// EN: Key: **one type maps to several legacy bits**, looking at type alone is always wrong.
//   例：OUT_HEADPHONE + "bt-a2dp" = OUT_BLUETOOTH_A2DP_HEADPHONES(0x100)，
// EN:    Example: OUT_HEADPHONE + "bt-a2dp" = OUT_BLUETOOTH_A2DP_HEADPHONES(0x100),
//       OUT_HEADPHONE + "analog"   = OUT_WIRED_HEADPHONE(0x8)；
// EN:        OUT_HEADPHONE + "analog"   = OUT_WIRED_HEADPHONE(0x8);
//       OUT_DEVICE + "usb"/"hdmi"/"bt-a2dp"/"spdif"/"analog" 各不相同的位。
// EN:        OUT_DEVICE + "usb"/"hdmi"/"bt-a2dp"/"spdif"/"analog" each a different bit.
//   旧实现（S109 P1-b）只按 type 映射，于是蓝牙耳机被当成有线耳机 → port=3 → 选错 tuning。
// EN:    Old implementation (S109 P1-b) mapped by type only, so a bluetooth headset was taken for a wired one -> port=3 -> wrong tuning.
// 位值全部直接抄 audio-hal-enums.h，不凭记忆。
// EN: All bit values copied straight from audio-hal-enums.h, never from memory.
static unsigned devOutBit(int type, const std::string& conn) {
    using D = aidl::android::media::audio::common::AudioDeviceDescription;
    const bool btA2dp = (conn == D::CONNECTION_BT_A2DP);
    const bool btSco  = (conn == D::CONNECTION_BT_SCO);
    const bool btLe   = (conn == D::CONNECTION_BT_LE);
    const bool usb    = (conn == D::CONNECTION_USB);
    const bool hdmi   = (conn == D::CONNECTION_HDMI) || (conn == D::CONNECTION_HDMI_ARC)
                     || (conn == D::CONNECTION_HDMI_EARC);
    switch (type) {
        // ---- 会被 connection 拆开的几类，先判 ----
        // EN: ---- the kinds that get split by connection, checked first ----
        case 136:  // OUT_HEADPHONE
            if (btA2dp) return 0x100u;   // OUT_BLUETOOTH_A2DP_HEADPHONES
            if (btLe)   return 0x20000000u;  // OUT_BLE_HEADSET
            return 0x8u;                 // OUT_WIRED_HEADPHONE
        case 140:  // OUT_SPEAKER
            if (btA2dp) return 0x200u;   // OUT_BLUETOOTH_A2DP_SPEAKER
            if (btLe)   return 0x20000001u;  // OUT_BLE_SPEAKER
            return 0x2u;                 // OUT_SPEAKER
        case 137:  // OUT_HEADSET
            if (btSco)  return 0x20u;    // OUT_BLUETOOTH_SCO_HEADSET
            if (btLe)   return 0x20000000u;  // OUT_BLE_HEADSET
            if (usb)    return 0x4000000u;   // OUT_USB_HEADSET
            return 0x4u;                 // OUT_WIRED_HEADSET
        case 132:  // OUT_CARKIT
            return 0x40u;                // OUT_BLUETOOTH_SCO_CARKIT
        case 138:  // OUT_HEARING_AID
            return 0x8000000u;
        // ---- 通用 OUT_DEVICE / OUT_BUS：完全靠 connection ----
        // EN: ---- generic OUT_DEVICE / OUT_BUS: relies entirely on connection ----
        case 133:
            if (btA2dp) return 0x80u;    // OUT_BLUETOOTH_A2DP
            if (btSco)  return 0x10u;    // OUT_BLUETOOTH_SCO
            if (usb)    return 0x4000u;  // OUT_USB_DEVICE
            if (hdmi)   return 0x400u;   // OUT_HDMI
            if (conn == D::CONNECTION_SPDIF)  return 0x80000u;
            if (conn == D::CONNECTION_ANALOG) return 0x20000u;   // OUT_LINE
            return 0x1000000u;           // OUT_BUS
        // ---- 其余 type 单值即可 ----
        // EN: ---- the remaining types: single value is enough ----
        case 129: return 0x2u;           // OUT_DEFAULT（policy 侧会带 BIT_DEFAULT，宏值取 OUT_SPEAKER）
        // EN: OUT_DEFAULT (the policy side carries BIT_DEFAULT, the macro value takes OUT_SPEAKER)
        case 130: return 0x2000u;        // OUT_ACCESSORY -> OUT_USB_ACCESSORY
        case 131: return 0x8000u;        // OUT_AFE_PROXY -> OUT_REMOTE_SUBMIX
        case 134: return 0x10000000u;    // OUT_ECHO_CANCELLER
        case 135: return 0x100000u;      // OUT_FM
        case 139: return 0x20000u;       // OUT_LINE_AUX -> OUT_LINE
        case 141: return 0x1u;           // OUT_SPEAKER_EARPIECE
        case 142: return 0x400000u;      // OUT_SPEAKER_SAFE
        case 143: return 0x8000u;        // OUT_SUBMIX -> OUT_REMOTE_SUBMIX
        case 144: return 0x10000u;       // OUT_TELEPHONY_TX
        case 145: return usb ? 0x1000u : 0x800u;   // OUT_DOCK：DGTL(0x1000) / ANLG(0x800)
        // EN: OUT_DOCK: DGTL(0x1000) / ANLG(0x800)
        case 146: return 0x1000000u;     // OUT_BROADCAST -> OUT_BUS
        case 147: return 0x800001u;      // OUT_MULTICHANNEL_GROUP
        default:  return 0;              // IN_* / NONE
    }
}
// 原厂 EffectContext::connectDolbyService()：重新 registerClient，DMS 会把当前 profile
// EN: Stock EffectContext::connectDolbyService(): re-registers the client, DMS immediately pushes the current profile's
// 的整套参数立刻推给本实例（S63 实证 14ms 级）。切模式后用它强制 DMS 重推。
// EN: whole parameter set to this instance (S63 measured, 14ms level). Use it after a mode switch to force a DMS re-push.

void* gJobEff = nullptr;      // 当前交给 dspWorkerLoop 处理的引擎对象（effect handle）
// EN: the engine object (effect handle) currently handed to dspWorkerLoop for processing

// ===== 进程内 Dolby 管理服务：原厂 implementation::Dms，不注册任何 HIDL 服务 =====
// EN: ===== in-process Dolby management service: stock implementation::Dms, registers no HIDL service =====
// 原厂 DlbEffect 只做两件事：把 参数/设备/开关 转给 DMS，再驱动 DAP 引擎。
// EN: Stock DlbEffect only does two things: forward params/device/switch to DMS, then drive the DAP engine.
// 我们把这个 DMS 直接在本进程里构造出来（逻辑 100% 原版，跑 libdlbdsservice），
// EN: We construct this DMS right inside this process (logic 100% stock, running libdlbdsservice),
// 于是彻底摆脱 HIDL / hwservicemanager / VINTF / binder —— 任何只支持 AIDL 的
// EN: so we are free of HIDL / hwservicemanager / VINTF / binder — any Android version that only
// Android 版本（16/17/18 …）都能直接刷。
// EN: supports AIDL (16/17/18 ...) can flash it directly.
// 经典 effect 接口（libswdap 导出的 DlbEffect 用的就是它）
// EN: The classic effect interface (libswdap's exported DlbEffect uses exactly this)
struct effect_interface_s {
    int32_t (*process)(void* self, audiobuf* in, audiobuf* out);
    int32_t (*command)(void* self, uint32_t cmdCode, uint32_t cmdSize, void* pCmdData,
                       uint32_t* replySize, void* pReplyData);
};

// 通过原厂 SET_PARAM 通道下发一个 4CC 参数（等价于 AudioEffect.setParameter）
// EN: Send one 4CC parameter through the stock SET_PARAM channel (equivalent to AudioEffect.setParameter)
// effect_param_t: {u32 size; u32 psize=4; u32 vsize; char id[4]; int32 values[]}
static const char* gEngineLibPath = nullptr;
static void* gEngineLibHandle = nullptr;

static void* openEngineLib() {
    if (gEngineLibHandle) return gEngineLibHandle;
#if defined(__aarch64__)
    static const char* kPaths[] = {
        "/vendor/lib64/libswdap.so",
        "/vendor/lib64/soundfx/libswdap.so",
        "/vendor/lib/libswdap.so",
    };
#else
    static const char* kPaths[] = {
        "/vendor/lib/soundfx/libswdap.so",
        "/vendor/lib/libswdap.so",
    };
#endif
    for (size_t i = 0; i < sizeof(kPaths) / sizeof(kPaths[0]); i++) {
        void* h = dlopen(kPaths[i], RTLD_NOW | RTLD_GLOBAL);
        if (!h) { ALOGE("%s: dlopen(%s) 失败: %s", kTag, kPaths[i], dlerror()); continue; }
        gEngineLibHandle = h;
        gEngineLibPath = kPaths[i];
        ALOGI("%s: S248 引擎库加载成功 -> %s", kTag, kPaths[i]);
        return h;
    }
    ALOGE("%s: S248 引擎库全部路径加载失败（Dolby 生效功能不可用，将全程透传）", kTag);
    return nullptr;
}

// ---- 模式参数表直发（绕开 DMS 的“只推一次”限制）----
// EN: ---- direct mode parameter table send (bypassing DMS's "push only once" limit) ----
// 文件每行: "<4CC> <count> <v1> <v2> ..."
// EN: Each file line: "<4CC> <count> <v1> <v2> ..."
// 底层：EffectDap::setParam(dev,4CC,vals,n) + commitChangedParams(dev)
// EN: Underneath: EffectDap::setParam(dev,4CC,vals,n) + commitChangedParams(dev)
// （2026-11-15 实测 rc=0，且 beon 从 0→1 时 rms +8%，确认真的下发到引擎）
// EN: (2026-11-15 measured rc=0, and when beon went 0->1 rms +8%, confirming it really reaches the engine)
// 通用：把参数表文件整份下发到引擎并 commit
// EN: Generic: send a whole parameter table file to the engine and commit
// 文件每行: "<4CC> <count> <v1> <v2> ..."
// EN: Each file line: "<4CC> <count> <v1> <v2> ..."
static int scanAidlEffectVersionMax() {
    static const char* dirs[] = {"/vendor/lib64", "/system/lib64", "/vendor/lib", "/system/lib", nullptr};
    int maxv = -1;
    for (int d = 0; dirs[d]; d++) {
        DIR* dp = opendir(dirs[d]);
        if (!dp) continue;
        struct dirent* de;
        while ((de = readdir(dp)) != nullptr) {
            const char* n = de->d_name;
            if (strncmp(n, "android.hardware.audio.effect-V", 31) != 0) continue;
            const char* p = n + 31;
            int v = 0;
            if (*p < '0' || *p > '9') continue;
            while (*p >= '0' && *p <= '9') { v = v * 10 + (*p - '0'); p++; }
            if (v > maxv) maxv = v;
        }
        closedir(dp);
    }
    return maxv;
}

static void logInterfaceCompat() {
    static bool done = false;
    if (done) return;
    done = true;
    int sysv = scanAidlEffectVersionMax();
    char sdk[PROP_VALUE_MAX] = {0};
    __system_property_get("ro.build.version.sdk", sdk);
    int sdkv = atoi(sdk);
    constexpr int kTastedEffectVersion = 3;   // 本外壳编译/验证所依据的 IEffect 版本
    // EN: the IEffect version this shell was compiled/verified against
    constexpr int kTastedSdk = 36;            // 本外壳验证过的最高 SDK（Android 16）
    // EN: the highest SDK this shell has been verified on (Android 16)
    ALOGI("%s: S177 AIDL 接口探测：系统 effect 接口 V%d，SDK %d；本外壳按 V%d / SDK<=%d 适配",
          kTag, sysv, sdkv, kTastedEffectVersion, kTastedSdk);
    if (sysv > kTastedEffectVersion) {
        ALOGW("%s: S177 !! 系统 AIDL effect 接口 V%d 高于已验证的 V%d —— 可能新增方法，",
              kTag, sysv, kTastedEffectVersion);
        ALOGW("%s: S177 !! 若出现加载失败/无声，请改用对应版本适配（本机已保持安全降级：不加参数扩展）", kTag);
    } else if (sysv < 0) {
        ALOGW("%s: S177 !! 未发现 android.hardware.audio.effect-V*-ndk.so —— 该 ROM 可能不是 AIDL effect 架构", kTag);
    }
    if (sdkv > kTastedSdk) {
        ALOGW("%s: S177 !! SDK %d 高于已验证的 %d（Android %d+ 未验证）", kTag, sdkv, kTastedSdk, 17);
    }
}

static constexpr size_t   kEngineLibSize = 1405056;
static constexpr uint64_t kEngineLibFnv  = 0xB259707B837B3268ULL;

static bool fileExists(const char* p) {
    // S240：/data/vendor/dolby/* 的老旗标一律走属性；其它路径（/vendor/etc/…）仍看文件
    // EN: S240: old flags under /data/vendor/dolby/* all go via properties; other paths (/vendor/etc/...) still read files
    if (p && strncmp(p, "/data/vendor/dolby/", 19) == 0) return cfgFileOn(p);
    struct stat st{};
    return ::stat(p, &st) == 0;
}

static bool fingerprintFile(const char* path, size_t* sizeOut, uint64_t* hashOut) {
    int fd = ::open(path, O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    struct stat st{};
    if (::fstat(fd, &st) != 0 || st.st_size <= 0) { ::close(fd); return false; }
    uint64_t h = 0xcbf29ce484222325ULL;               // FNV-1a 64 偏移基准
    // EN: FNV-1a 64 offset basis
    std::vector<unsigned char> buf(1u << 20);
    size_t total = 0;
    for (;;) {
        ssize_t r = ::read(fd, buf.data(), buf.size());
        if (r < 0) { ::close(fd); return false; }
        if (r == 0) break;
        total += (size_t)r;
        const unsigned char* q = buf.data();
        for (ssize_t i = 0; i < r; i++) { h ^= (uint64_t)q[i]; h *= 0x100000001b3ULL; }
    }
    ::close(fd);
    *sizeOut = total;
    *hashOut = h;
    return true;
}

// true = 允许使用那些硬编码偏移
// EN: true = allow using those hard-coded offsets
// 打印"实际加载的那份库"的真实路径：用来区分 ①我们的库没挂上（用到了对方原厂库）
// EN: Print the real path of "the lib actually loaded": used to tell apart a. our lib is not mounted (the other side's stock lib is used)
// ②模块文件损坏/没拷全  ③库里根本没有该符号
// EN: b. the module file is corrupted / incomplete  c. the symbol is simply not in the lib
static void logLoadedLibPath(void* handle, const char* label) {
    void* sym = handle ? ::dlsym(handle, "_ZN5dolby13EffectContext4initEv") : nullptr;
    Dl_info info{};
    if (sym && ::dladdr(sym, &info) && info.dli_fname) {
        ALOGE("%s: %s 实际加载自 %s", kTag, label, info.dli_fname);
    } else {
        ALOGE("%s: %s 取不到加载路径（句柄=%p 符号=%p）", kTag, label, handle, sym);
    }
}

static bool engineLibTrusted(const char* path, void* handle) {
    if (fileExists("/data/vendor/dolby/engine_allow_mismatch")) {
        ALOGW("%s: 检测到 engine_allow_mismatch，跳过引擎库指纹校验（调试用）", kTag);
        return true;
    }
    const bool forceBad = fileExists("/data/vendor/dolby/engine_force_mismatch");
    size_t sz = 0;
    uint64_t h = 0;
    if (!fingerprintFile(path, &sz, &h)) {
        ALOGE("%s: !! 读不到引擎库 %s → 判定不可信，降级透传", kTag, path);
        logLoadedLibPath(handle, "引擎库");
        return false;
    }
    if (sz == kEngineLibSize && h == kEngineLibFnv && !forceBad) {
        ALOGI("%s: 引擎库指纹校验通过 size=%zu fnv=0x%016llX", kTag, sz, (unsigned long long)h);
        return true;
    }
    logLoadedLibPath(handle, "引擎库");
    ALOGE("%s: !! 引擎库指纹不匹配%s（实测 size=%zu fnv=0x%016llX / 期望 size=%zu fnv=0x%016llX）",
          kTag, forceBad ? " [engine_force_mismatch 强制测试]" : "",
          sz, (unsigned long long)h, kEngineLibSize, (unsigned long long)kEngineLibFnv);
    ALOGE("%s: !! 硬编码偏移只对本模块自带的那份库有效，继续使用会 SIGSEGV → 现降级为透传"
          "（声音正常，Dolby 效果不启用）。如需在换库环境试验，放 engine_allow_mismatch", kTag);
    return false;
}

void* createDolbyEngine() {
    void* h = openEngineLib();
    if (!h) { ALOGE("%s: dlopen libswdap failed: %s", kTag, dlerror()); return nullptr; }
    // 指纹闸：必须在任何 dlsym 出来的函数按硬编码偏移使用之前判定
    // EN: Fingerprint gate: must be decided before any dlsym'ed function is used with hard-coded offsets
    if (!engineLibTrusted(gEngineLibPath ? gEngineLibPath : "/vendor/lib64/libswdap.so", h)) return nullptr;
    gProc   = (ProcFn)dlsym(h, "_ZN5dolby13EffectContext7processEP14audio_buffer_sS2_");
    gSetCfg = (SetCfgFn)dlsym(h, "_ZN5dolby13EffectContext9setConfigEPK15effect_config_s");
    gSetDev = (SetDevFn)dlsym(h, "_ZN5dolby13EffectContext9setDeviceEj");
    gEffectCommand = (EffectCmdFn)dlsym(h, "_ZN5dolby9DlbEffect13effectCommandEPP18effect_interface_sjjPvPjS4_");
    gSetAudioMode = (SetAudioModeFn)dlsym(h, "_ZN5dolby13EffectContext12setAudioModeE12audio_mode_t");
    if (!gSetAudioMode) ALOGW("%s: setAudioMode 符号缺失，框架音频模式（通话/铃声）进不了引擎", kTag);
    gEnable = (EnFn)dlsym(h, "_ZN5dolby13EffectContext6enableEv");
    gDisable = (EnFn)dlsym(h, "_ZN5dolby13EffectContext7disableEv");
    if (!gDisable) ALOGW("%s: EffectContext::disable 符号缺失，引擎启用可能被幂等短路跳过", kTag);
    auto initFn = (EnFn)dlsym(h, "_ZN5dolby13EffectContext4initEv");
    auto create = (int (*)(const void*, int, int, void***))dlsym(h,
            "_ZN5dolby9DlbEffect6createEPK12audio_uuid_siiPPP18effect_interface_s");
    if (!create || !gProc || !gSetCfg || !gSetDev || !gEnable || !initFn) {
        ALOGE("%s: libswdap syms missing proc=%p cfg=%p dev=%p en=%p init=%p create=%p", kTag,
              (void*)gProc, (void*)gSetCfg, (void*)gSetDev, (void*)gEnable, (void*)initFn, (void*)create);
        return nullptr;
    }
    // === S3 模式: 先预热 DMS(建一次不 enable 的实例)让它进入可切换状态,
    // EN: === S3 mode: first warm up DMS (create an instance without enable) so it enters the switchable state,
    //     再选模式, 最后才建正式实例 —— 顺序错会崩(DsContext 未建立)或参数不生效(没选模式)。
    // EN:      then select the mode, and only last create the real instance — wrong order crashes (DsContext not built) or params do not take effect (no mode selected).
    // 原厂不做「预热实例 + 手动 setSelectedProfile」：profile 由 DMS 侧数据库当前值决定，
    // EN: Stock does not do "warm-up instance + manual setSelectedProfile": profile is decided by the DMS-side DB current value,
    // 参数在 effect 首次 process() 自行 connect 后由 DMS 推送。此处保持与原厂一致，不做额外动作。
    // EN: params are pushed by DMS after the effect's first process() connects itself. Keep it the same as stock here, no extra action.
    // DAP uuid 9d4921da-8225-4f29-aefa-39537a04bcaa —— 必须按 audio_uuid_s 结构填，
    // EN: DAP uuid 9d4921da-8225-4f29-aefa-39537a04bcaa — must be filled per the audio_uuid_s struct,
    // 手写字节数组极易把 clockSeq 的字节序弄反（create 直接返回非 0）。
    // EN: hand-written byte arrays easily reverse clockSeq endianness (create returns 0 directly on failure).
    struct audio_uuid_s {
        uint32_t timeLow;
        uint16_t timeMid;
        uint16_t timeHiAndVersion;
        uint16_t clockSeq;
        uint8_t node[6];
    } u{0x9d4921da, 0x8225, 0x4f29, 0xaefa, {0x39, 0x53, 0x7a, 0x04, 0xbc, 0xaa}};
    void** handle = nullptr;
    int rc = create(&u, 0, 0, &handle);
    if (rc != 0 || !handle) { ALOGE("%s: DlbEffect::create rc=%d handle=%p", kTag, rc, (void*)handle); return nullptr; }
    void* ctx = (char*)handle + 8;   // effect_handle_t 之后 8 字节才是 EffectContext
    // EN: after effect_handle_t, 8 more bytes are the EffectContext
    initFn(ctx);


    ALOGI("%s: engine handle=%p ctx=%p", kTag, (void*)handle, ctx);
    return handle;
}

// （自研音量平衡/AGC 已删除：Dolby 的 Dolby Volume / 智能音效由原厂 DMS 参数通道驱动）
// EN: (self-made volume balance / AGC removed: Dolby's Dolby Volume / smart audio is driven by the stock DMS parameter channel)
bool gDspOn = false;

// libfmq 用第 0 位做“队列有变化”的 futex 唤醒位；框架的 readBlocking 就是等它。
// EN: libfmq uses bit 0 as the "queue changed" futex wake bit; the framework's readBlocking waits exactly on it.
constexpr uint32_t kFutexSignalBit = 0x02;  // libfmq 的 FMQ_NOT_EMPTY：框架 readBlocking 等的是这一位
// EN: libfmq's FMQ_NOT_EMPTY: what the framework's readBlocking waits for
// 注意：EventFlag 句柄不能做成全局共享！队列一旦重建/销毁，旧句柄指向已 unmap 的内存，
// EN: Note: the EventFlag handle must not be shared globally! Once the queue is rebuilt/destroyed, the old handle points at unmapped memory,
// 再 wake() 就是 SIGSEGV（曾经让整个 audio HAL 崩掉）。改成每个实例自己的 mStatusEf。
// EN: one more wake() is SIGSEGV (it once crashed the whole audio HAL). Switched to a per-instance mStatusEf.

// ---------- Dolby 调用隔离层 ----------
// EN: ---------- Dolby call isolation layer ----------
// 万一 libswdap 的 process() 卡死，不能让它把 AudioFlinger 的混音线程（也就是我们的
// EN: If libswdap's process() hangs, it must not drag down AudioFlinger's mixer thread (which is our processing thread)
// 处理线程）一起带死 —— 之前就出现过整条 music 链路静音、AF 卡 3 秒的情况。
// EN: — before this whole music chain went silent and AF hung for 3 seconds.
// 因此真正的 Dolby 调用放到独立线程里做，主处理线程最多等 150ms，
// EN: So the real Dolby call is done in a separate thread, the main processing thread waits at most 150ms,
// 超时就把 DSP 永久降级为透传（卡住的线程就让它挂着，不再使用）。
// EN: on timeout the DSP is permanently downgraded to passthrough (the stuck thread is just left hanging, never used again).
std::mutex gJobMtx;
std::condition_variable gJobCv;
std::mutex gDoneMtx;
std::condition_variable gDoneCv;
int16_t* gJobIn = nullptr;
int16_t* gJobOut = nullptr;
size_t gJobBlk = 0;
bool gJobPending = false;
bool gJobFinished = false;
int gJobRc = -1;
long gJobUsec = 0;
bool gDspBroken = false;
bool gDspThreadStarted = false;
std::thread gDspThread;

void dspWorkerLoop() {
    for (;;) {
        int16_t* in = nullptr;
        int16_t* out = nullptr;
        size_t blk = 0;
        {
            std::unique_lock<std::mutex> lk(gJobMtx);
            gJobCv.wait(lk, [] { return gJobPending; });
            in = gJobIn; out = gJobOut; blk = gJobBlk;
            gJobPending = false;
        }
        audiobuf inb{}, outb{};
        inb.frameCount = (uint64_t)(blk / 2);
        inb.size = (uint64_t)(blk * sizeof(int16_t));
        inb.data = in;
        outb.frameCount = inb.frameCount;
        outb.size = inb.size;
        outb.data = out;
        struct timespec t0, t1;
        clock_gettime(CLOCK_MONOTONIC, &t0);
        int rc = gProc ? gProc((char*)gJobEff + 8, &inb, &outb) : -1;
        clock_gettime(CLOCK_MONOTONIC, &t1);
        long usec = (long)(t1.tv_sec - t0.tv_sec) * 1000000L + (t1.tv_nsec - t0.tv_nsec) / 1000;
        {
            std::lock_guard<std::mutex> lk(gDoneMtx);
            gJobRc = rc;
            gJobUsec = usec;
            gJobFinished = true;
        }
        gDoneCv.notify_one();
    }
}

bool runDolbyBlock(void* eff, const int16_t* in, int16_t* out, size_t blk, int* rcOut, long* usecOut) {
    // 可能同时存在多个效果实例（不同 mixer 线程各一条链），Dolby 的调用必须串行，
    // EN: Multiple effect instances may exist at once (one chain per mixer thread), Dolby calls must be serialized,
    // 否则任务交接会被互相覆盖，导致有的块没人处理 → 输出被补零 → 静音。
    // EN: otherwise the task handover overwrites each other, some blocks are processed by nobody -> output zero-filled -> silence.
    static std::mutex gCallMtx;
    std::lock_guard<std::mutex> callLock(gCallMtx);
    if (gDspBroken || !gProc || !eff) return false;
    if (!gDspThreadStarted) {
        gDspThreadStarted = true;
        std::thread t(dspWorkerLoop);
        t.detach();  // 常驻线程，随进程结束；不要在静态析构时 join
        // EN: resident thread, lives until the process ends; do not join in static destruction
    }
    {
        std::lock_guard<std::mutex> lk(gJobMtx);
        gJobEff = eff;
        gJobIn = const_cast<int16_t*>(in);
        gJobOut = out;
        gJobBlk = blk;
        gJobFinished = false;
        gJobPending = true;
    }
    gJobCv.notify_one();
    std::unique_lock<std::mutex> lk(gDoneMtx);
    if (!gDoneCv.wait_for(lk, std::chrono::milliseconds(150), [] { return gJobFinished; })) {
        gDspBroken = true;  // 卡住了：永久降级为透传，绝不再阻塞音频线程
        // EN: stuck: permanently downgrade to passthrough, never block the audio thread again
        return false;
    }
    *rcOut = gJobRc;
    if (usecOut) *usecOut = gJobUsec;
    return true;
}

long long gCycles = 0, gBlocks = 0, gDspFallback = 0;
long long gLastDataMs = 0;

}  // namespace

// S193：自检开关（定义在文件后部 getParameter 之后）。只有 /data/vendor/dolby/aidl_selftest.txt
// EN: S193: self-test switch (defined later in the file after getParameter). Only when /data/vendor/dolby/aidl_selftest.txt
// 存在时才真正执行，否则 open() 里这一次调用只是进函数判一个 stat 就返回。
// EN: exists does it really run, otherwise the call in open() just enters the function, does one stat and returns.
static void s193SelfTest(DolbyDapAidl* self);
static void s194GeqProbe(DolbyDapAidl* self);


// ===== S205：活实例表 + dapOn fan-out =====
// EN: ===== S205: live instance table + dapOn fan-out =====
// 参考事实（K30S 同版本模块，flinger 实测）：它的 dap 只有 session 00000 一个实例且 Enabled=y，
// EN: Reference fact (K30S same-version module, flinger measured): its dap has only one instance session 00000 and Enabled=y,
// 会话级实例是别的 effect —— 所以 provider 一关就真的关。
// EN: the session-level instance is for another effect — so when the provider switches it off it really goes off.
// 本机 ROM 不支持设备级全局 effect（audioserver 里无 deviceEffects；audio_policy 无 speaker devicePort），
// EN: This ROM does not support device-level global effect (no deviceEffects in audioserver; audio_policy has no speaker devicePort),
// dap 只能挂在 <postprocess><stream type="music"> 上 → 框架按会话建实例，provider 只能控到自己那个。
// EN: dap can only hang under <postprocess><stream type="music"> -> the framework creates instances per session, the provider can only control its own one.
// 因此维护"活实例表"：收到原厂 dsOn 命令（DolbyAudioEffect.setBoolParam(0,on) → v=[0,1,on]）时，
// EN: So keep a "live instance table": on receiving the stock dsOn command (DolbyAudioEffect.setBoolParam(0,on) -> v=[0,1,on]),
// 对每个活实例调用原厂 EffectContext::enable()/disable()（= 框架 AudioEffect.setEnabled 的同一路径，
// EN: call the stock EffectContext::enable()/disable() on every live instance (= the same path as framework AudioEffect.setEnabled,
// @0xa9b8c / @0xa9ba0，vtable+0x30(1/0)）。
// EN: @0xa9b8c / @0xa9ba0, vtable+0x30(1/0)).
// 注：enable/disable 是原厂函数；"对哪些实例施加"是原厂没有的编排 —— 文档标记 equivalent。
// EN: Note: enable/disable are stock functions; "which instances to apply to" is orchestration stock does not have — marked equivalent in the docs.
static constexpr int kS205MaxInst = 8;
static std::mutex gS205Mu;
static void* gS205Ctx[kS205MaxInst] = {nullptr};
static std::atomic<bool> gS205DapOn{true};

static void s205Register(void* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lg(gS205Mu);
    for (int i = 0; i < kS205MaxInst; i++) {
        if (gS205Ctx[i] == ctx) return;
        if (gS205Ctx[i] == nullptr) {
            gS205Ctx[i] = ctx;
            ALOGI("%s: S205 register ctx=%p slot=%d (dapOn=%d)", kTag, ctx, i, (int)gS205DapOn.load());
            return;
        }
    }
    ALOGW("%s: S205 register 表满，忽略 ctx=%p", kTag, ctx);
}

static void s205Unregister(void* ctx) {
    if (!ctx) return;
    std::lock_guard<std::mutex> lg(gS205Mu);
    for (int i = 0; i < kS205MaxInst; i++) {
        if (gS205Ctx[i] == ctx) {
            gS205Ctx[i] = nullptr;
            ALOGI("%s: S205 unregister ctx=%p slot=%d", kTag, ctx, i);
            return;
        }
    }
}

static void s205Fanout(bool on) {
    gS205DapOn.store(on);
    std::lock_guard<std::mutex> lg(gS205Mu);
    int n = 0;
    for (int i = 0; i < kS205MaxInst; i++) {
        void* ctx = gS205Ctx[i];
        if (!ctx) continue;
        if (on) { if (gEnable) { gEnable(ctx); n++; } }
        else    { if (gDisable) { gDisable(ctx); n++; } }
    }
    ALOGI("%s: S205 fanout dapOn=%d -> %d instance(s)", kTag, (int)on, n);
}

ndk::ScopedAStatus DolbyDapAidl::open(const Parameter::Common& common,
                                      const std::optional<Parameter::Specific>& specific,
                                      IEffect::OpenEffectReturn* ret) {
    ALOGI("%s: open()", kTag);
    // S209c：looperprobe::install() 已停用（曾导致 IFactory::create 期间 SIGSEGV）
    // EN: S209c: looperprobe::install() has been disabled (once caused SIGSEGV during IFactory::create)
    std::lock_guard lg(mImplMutex);
    mClosed.store(false);   // S247：新实例可服务
    // EN: S247: new instance is serviceable
    gSoloReplayDone.store(false);   // S252：新实例需要重放一次全量
    // EN: S252: new instance needs one full replay
    // 注意：不能“已打开就直接返回 ok” —— 那样 ret 里的 MQ 描述符是空的，
    // EN: Note: cannot "just return ok because it is already open" — then the MQ descriptor in ret is empty,
    // AudioFlinger 会写进一个没人读的队列，永远等不到 Status，整条链路就卡死（之前静音就是这么来的）。
    // EN: AudioFlinger writes into a queue nobody reads, never gets a Status, the whole chain hangs (this is how the earlier silence happened).
    teardownLocked();

    mSampleRate = (int)common.input.base.sampleRate;
    mFrameCount = (int)common.input.frameCount;
    mChannels = 2;
    mInputSamples = (size_t)common.input.frameCount * mChannels;
    mOutputSamples = (size_t)common.output.frameCount * mChannels;
    // S249：判定是否走 DSP（DAP 只按 48k/双声道/≥256 帧设计，其它一律透传）
    // EN: S249: decide whether to go through DSP (DAP is designed only for 48k/dual-channel/>=256 frames, everything else passthrough)
    // S298: DAP-eligible sample rates = what libswdap actually accepts (measured, test_dap_sr):
    //   48000/44100/32000 -> setConfig=0 & process=0
    //   24000/22050/16000/8000 -> setConfig=-22 (engine rejects)
    //   88200/96000 -> setConfig=0 but process=-38
    // The old S249 rule (sr!=48000 -> bypass) was our own invention and blocked 44.1k (douyin).
    const bool srOk = (mSampleRate == 48000 || mSampleRate == 44100 || mSampleRate == 32000);
    mBypass = (!srOk) || (mChannels != 2) || (mFrameCount < 256);
    ALOGI("%s: cfg sr=%d frames=%d samples=%zu → %s", kTag, mSampleRate, mFrameCount,
          mInputSamples, mBypass ? "★透传（非常规流，不进 DAP）" : "走 DAP");

    // 处理缓冲：按 frameCount 预先分配，避免在实时线程里扩容
    // EN: Processing buffers: pre-allocated by frameCount, to avoid growing in the real-time thread
    mWorkF.assign(mInputSamples, 0.0f);
    mWorkS.assign(mInputSamples, 0);
    mWorkOutS.assign(mInputSamples, 0);

    // 开关：默认开启 Dolby；放 /vendor/etc/dolby/dsp_off 可强制透传。
    // EN: Switch: Dolby on by default; put /vendor/etc/dolby/dsp_off to force passthrough.
    // 注意 HAL 进程读不到 /data/adb/modules，所以关掉用的旗标必须放在 vendor/etc 下。
    // EN: Note the HAL process cannot read /data/adb/modules, so the off flag must live under vendor/etc.
    gDspOn = (access("/vendor/etc/dolby/dsp_off", F_OK) != 0);
    // 总开关状态（App 的"关闭"）也在这里生效：开机/重建实例时读一次
    // EN: The master switch state (App's "off") takes effect here too: read once at boot / instance rebuild
    {
        // S240：dap_on.txt -> vendor.audio.dolby.cfg.dapon（总开关，clean mode 也读）
        // EN: S240: dap_on.txt -> vendor.audio.dolby.cfg.dapon (master switch, clean mode reads it too)
        int on = cfgInt("vendor.audio.dolby.cfg.dapon", -1);
        if (on == 0) gDspOn = false;
        else if (on == 1) gDspOn = true;
    }
    ALOGI("%s: dsp_on=%d", kTag, (int)gDspOn);

    if (!mDolbyEffect) mDolbyEffect = createDolbyEngine();
    mAppliedMode = -1;   // 原厂不手动选 profile：首次 process() connect 后由 DMS 推送
    // EN: stock does not manually select a profile: after the first process() connect DMS pushes it
    ALOGI("%s: engine=%p dsp_on=%d proc=%p", kTag, mDolbyEffect, (int)gDspOn, (void*)gProc);
    if (!mDolbyEffect) ALOGE("%s: !! createDolbyEngine 失败，将全程透传", kTag);
    if (mDolbyEffect) {
        void* ctx = (char*)mDolbyEffect + 8;
        s205Register(ctx);
        uint32_t mask = (mChannels == 1) ? 0x1u : 0x3u;
        rawcfg2 cfg{};
        cfgSet(cfg.in, (uint32_t)kDapBlock, (uint32_t)mSampleRate, mask, 1 /*PCM16*/);
        cfgSet(cfg.out, (uint32_t)kDapBlock, (uint32_t)mSampleRate, mask, 1 /*PCM16*/);
        int r4 = gSetCfg ? gSetCfg(ctx, &cfg) : -1;
        // setDevice 是触发 DMS 下达参数的关键：不调用的话 DAP 近似透传
        // EN: setDevice is the key that makes DMS deliver parameters: without calling it DAP is roughly passthrough
        /* the reviewer 第4项：打印 ctx+0x80（DlbEffCallbacks）与 ctx+0x88（mDms）的首次值 */
        /* EN: the reviewer item 4: print the first values of ctx+0x80 (DlbEffCallbacks) and ctx+0x88 (mDms) */
        ALOGI("%s: DIAG before setDevice: ctx=%p ctx+0x80(cb)=%p ctx+0x88(mDms)=%p",
              kTag, ctx, *(void**)((char*)ctx + 0x80), *(void**)((char*)ctx + 0x88));
        if (gSetDev) gSetDev(ctx, 0x2u /* 初始 SPEAKER */);   /* the reviewer P0：恢复，参数通道入口 */
        /* EN: initial SPEAKER; the reviewer P0: restored, the parameter channel entry point */
        gCurDevMask.store(0x2u);
        int r5 = gEnable ? gEnable(ctx) : -1;
        if (!gS205DapOn.load() && gDisable) { gDisable(ctx);
            ALOGI("%s: S205 new instance disabled (dapOn=0)", kTag); }
        ALOGI("%s: setConfig=%d setDevice=ok enable=%d block=%d mask=0x%x",
              kTag, r4, r5, kDapBlock, mask);
    }

    ndk::ScopedAStatus st = armLocked(ret);
    if (st.isOk()) s193SelfTest(this);  // S193：默认零行为（见 s193SelfTest 内的文件开关）
    // EN: S193: zero behaviour by default (see the file switch inside s193SelfTest)
    if (st.isOk()) s194GeqProbe(this);  // S194：GEQ(20 段) 探针，flag=/data/vendor/dolby/aidl_selftest_geq.txt 存在才跑（默认零行为）
    // EN: S194: GEQ (20 bands) probe, runs only when flag=/data/vendor/dolby/aidl_selftest_geq.txt exists (zero behaviour by default)
    return st;
}

// 重新创建 MQ 并起线程；必须每次都把描述符回给框架
// EN: Re-create the MQ and start the thread; the descriptor must be handed back to the framework every time
ndk::ScopedAStatus DolbyDapAidl::armLocked(IEffect::OpenEffectReturn* ret) {
    if (!ret) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    mStatusMQ = std::make_shared<StatusMQ>(1, true);  // 必须带 eventflag word，框架靠它做同步
    // EN: must carry an eventflag word, the framework relies on it for synchronisation
    // 自己再拿一份 EventFlag 句柄：libfmq 的 write() 不一定替我们唤醒框架的阻塞读，
    // EN: Take another EventFlag handle ourselves: libfmq's write() does not necessarily wake the framework's blocking read,
    // 之前 HAL 里“只跑了 1 个周期就静音”就是这个原因。
    // EN: the earlier "ran only 1 cycle then silence" in the HAL was exactly this.
    if (auto* efWord = mStatusMQ->getEventFlagWord()) {
        mStatusEf = nullptr;
        android::hardware::EventFlag* ef = nullptr;
        int es = (int)android::hardware::EventFlag::createEventFlag(efWord, &ef);
        if (es == 0 && ef) mStatusEf = ef;
        ALOGI("%s: status efWord=%p createEventFlag=%d ef=%p", kTag, (void*)efWord, es, (void*)ef);
    }
    // S301：队列容量不再只取 open 时的帧数×2，至少留 16384 样本（≥4096 帧×2ch×2 周期），
    // EN: S301: queue capacity no longer just open's frameCount x2, keep at least 16384 samples (>=4096 frames x2ch x2 cycles),
    // 这样效果链迁到更大 buffer 的线程后框架一次写入也放得下。
    // EN: so when the effect chain migrates to a thread with a larger buffer the framework's single write still fits.
    {
        size_t inCap = mInputSamples * 2;
        size_t outCap = mOutputSamples * 2;
        if (inCap < 16384) inCap = 16384;
        if (outCap < 16384) outCap = 16384;
        mInputMQ  = std::make_shared<DataMQ>(inCap);
        mOutputMQ = std::make_shared<DataMQ>(outCap);
    }
    if (!mStatusMQ->isValid() || !mInputMQ->isValid() || !mOutputMQ->isValid()) {
        ALOGE("%s: MQ invalid", kTag);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }
    // open 后立即起线程并进入 PROCESSING：AF 插入效果后立刻就会写帧，
    // EN: Start the thread and enter PROCESSING right after open: AF writes frames at once once the effect is inserted,
    // 若等 START 命令才启动线程，会因回执超时被判定无效 → 静音
    // EN: if the thread only starts on the START command, the reply times out and it is judged invalid -> silence
    mState = State::PROCESSING;
    if (!mRunning) {
        mRunning = true;
        mThread = std::thread(&DolbyDapAidl::threadLoop, this);
    }
    ret->statusMQ = mStatusMQ->dupeDesc();
    ret->inputDataMQ = mInputMQ->dupeDesc();
    ret->outputDataMQ = mOutputMQ->dupeDesc();
    ALOGI("%s: armed inSamples=%zu outSamples=%zu dolby=%p", kTag, mInputSamples, mOutputSamples,
          mDolbyEffect);
    return ndk::ScopedAStatus::ok();
}

void DolbyDapAidl::teardownLocked() {
    mRunning = false;
    if (mThread.joinable()) mThread.join();
    mInputMQ.reset();
    mOutputMQ.reset();
    mStatusMQ.reset();
    mStatusEf = nullptr;  // 队列已销毁，EventFlag 句柄立刻作废，避免 wake 悬垂内存
    // EN: queue destroyed, the EventFlag handle is invalid at once, avoids wake on dangling memory
    mState = State::INIT;
}

ndk::ScopedAStatus DolbyDapAidl::close() {
    ALOGI("%s: close()", kTag);
    // S247：**第一件事**就置 closed —— 之后任何到达的 setParameter/getParameter/reopen
    // EN: S247: **first thing** set closed — any later arriving setParameter/getParameter/reopen
    // 都走"快速返回"分支，不碰引擎/队列。同时把淡出等待从 15ms 缩到 5ms，
    // EN: takes the "fast return" branch and does not touch the engine/queue. Also shorten the fade wait from 15ms to 5ms,
    // 缩短"框架已决定销毁对象、但仍有调用在路上"的窗口。
    // EN: narrowing the window of "framework already decided to destroy the object but calls are still in flight".
    mClosed.store(true);
    if (mDolbyEffect) s205Unregister((char*)mDolbyEffect + 8);
    // S209b：请 worker 把最后 ≤5ms 输出做一次淡出再停，避免"硬切"的轻微滋声。
    // EN: S209b: ask the worker to fade out the last <=5ms of output before stopping, to avoid the slight crack of a "hard cut".
    gS209FadePending.store(true);
    usleep(5 * 1000);
    std::lock_guard lg(mImplMutex);
    mRunning = false;
    if (mThread.joinable()) mThread.join();
    mInputMQ.reset(); mOutputMQ.reset(); mStatusMQ.reset();
    mStatusEf = nullptr;
    mState = State::INIT;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus DolbyDapAidl::getDescriptor(Descriptor* d) {
    if (!d) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *d = kDescriptor;
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus DolbyDapAidl::command(CommandId id) {
    ALOGI("%s: command(%d)", kTag, (int)id);
    if (id == CommandId::START) {
        if (!mRunning) {
            mRunning = true;
            mThread = std::thread(&DolbyDapAidl::threadLoop, this);
            ALOGI("%s: thread started", kTag);
        }
        mState = State::PROCESSING;
        // S162: 框架启用 effect 时会发 START，这是唯一的实时启用点。
        // EN: S162: the framework sends START when enabling the effect, this is the only real-time enable point.
        // 原厂 EffectContext::enable() 在 +0x08 已为 true 时会幂等短路，
        // EN: Stock EffectContext::enable() short-circuits idempotently when +0x08 is already true,
        // 不把 +0x0A(mProcessEnabled) 置 1 → process() 透传。
        // EN: without setting +0x0A(mProcessEnabled) to 1 -> process() is passthrough.
        // S162: 改走原厂 effectCommand(cmd=3/4)，即 DlbEffect::effectCommand 的 ENABLE/DISABLE 分支（反汇编确认）。
        // EN: S162: switched to the stock effectCommand(cmd=3/4), i.e. the ENABLE/DISABLE branch of DlbEffect::effectCommand (confirmed by disassembly).
        if (mDolbyEffect && gEffectCommand) {
            uint32_t rsz = 4, rdata = 0;
            int rc = gEffectCommand(mDolbyEffect, 3, 0, nullptr, &rsz, &rdata);
            ALOGI("%s: START -> effectCommand(ENABLE) rc=%d ret=%d", kTag, rc, (int)rdata);
            // S162: new effect instance has no params; setDevice is the original trigger for DMS to push them.
            if (gSetDev) {
                unsigned dm2 = gCurDevMask.load();
                if (dm2 == 0) dm2 = 0x2u;
                gSetDev((char*)mDolbyEffect + 8, dm2);
                ALOGI("%s: START -> replay setDevice(0x%x) to trigger DMS param push", kTag, dm2);
            }
        }
    } else if (id == CommandId::RESET) {
        // S166：原厂 effectCommand 跳表 cmd=2 -> EffectContext::reset()（0xa81d8 bl 5resetEv）
        // EN: S166: stock effectCommand jump table cmd=2 -> EffectContext::reset() (0xa81d8 bl 5resetEv)
    } else if (id == CommandId::STOP) {
        mRunning = false;
        if (mThread.joinable()) mThread.join();
        mState = State::IDLE;
        // S162: 框架停用 effect 时发 STOP，同步真正停掉引擎
        // EN: S162: the framework sends STOP when disabling the effect, really stop the engine synchronously
        if (mDolbyEffect && gEffectCommand) {
            uint32_t rsz = 4, rdata = 0;
            int rc = gEffectCommand(mDolbyEffect, 4, 0, nullptr, &rsz, &rdata);
            ALOGI("%s: STOP -> effectCommand(DISABLE) rc=%d ret=%d", kTag, rc, (int)rdata);
        }
    }
    return ndk::ScopedAStatus::ok();
}

ndk::ScopedAStatus DolbyDapAidl::getState(State* s) {
    if (!s) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    *s = mState;
    return ndk::ScopedAStatus::ok();
}

// ===== P1-b（S109）：setParameter 不再空桩 =====
// EN: ===== P1-b (S109): setParameter is no longer an empty stub =====
// 依据 audit/AUDIT_S105 / S106 P-C C2：Parameter::Common 只含 session/ioHandle/input/output，
// EN: Basis audit/AUDIT_S105 / S106 P-C C2: Parameter::Common only has session/ioHandle/input/output,
// **不含设备与音量**；设备在 deviceDescription(1)、音量在 volumeStereo(5)、音频模式在 mode(2)。
// EN: **no device and no volume**; device is deviceDescription(1), volume is volumeStereo(5), audio mode is mode(2).
// 原实现把整个 Parameter 丢掉 → 设备真相永远进不来，只能靠 ds_tuning 文件模拟（会滞后/错配）。
// EN: The old implementation threw away the whole Parameter -> the device truth never arrived, only simulated via the ds_tuning file (lagging / mismatched).
// 逐项取值全部有反汇编依据：
// EN: Every per-item value has disassembly basis:
//   tag=1 deviceDescription: vector<AudioDeviceDescription>（AIDL）→ legacy 掩码 → EffectContext::setDevice
// EN:    tag=1 deviceDescription: vector<AudioDeviceDescription> (AIDL) -> legacy mask -> EffectContext::setDevice
//        （0xab4fc：入参即 AUDIO_DEVICE_OUT_* 位掩码，库内自己映射成 Dolby 枚举）
// EN:         (0xab4fc: the argument is the AUDIO_DEVICE_OUT_* bitmask, the lib maps it to Dolby enums itself)
//   tag=2 mode: AudioMode → EffectContext::setAudioMode（0xab684：转 vtable+0x38 -> EffectDap::setAudioMode）
// EN:    tag=2 mode: AudioMode -> EffectContext::setAudioMode (0xab684: goes vtable+0x38 -> EffectDap::setAudioMode)
//   tag=5 volumeStereo: VolumeStereo{left,right} → 原厂 EffectContext::setVolume(0xab680)**只有 ret**，
// EN:    tag=5 volumeStereo: VolumeStereo{left,right} -> stock EffectContext::setVolume(0xab680) **only ret**,
//        即原厂就是空实现；这里只记账，不下发、不影响链路。
// EN:         i.e. stock is an empty implementation; only record here, do not send, does not affect the chain.
// 其余 tag（common/source/offload/specific/sink/sourceMetadata）照旧无条件接受 —— 框架在插入效果前必发
// EN: The other tags (common/source/offload/specific/sink/sourceMetadata) are accepted unconditionally as before — the framework always sends
// Common，拒绝会把效果剔出链（S1 踩过）。
// EN: Common before inserting the effect, rejecting it removes the effect from the chain (hit in S1).
// ===== S192/S193 共用：legacy effect_param_t 透传小工具 =====
// EN: ===== shared by S192/S193: legacy effect_param_t passthrough helpers =====
// 布局（AOSP EffectParamUtils 与 原厂 DlbEffect 一致，见 audit/s190/S192_GETPARAM.md §1）：
// EN: Layout (AOSP EffectParamUtils matches stock DlbEffect, see audit/s190/S192_GETPARAM.md section 1):
//   +0 status(4)  +4 psize(4)  +8 vsize(4)  +12 p(psize，4 字节对齐)  v(vsize)
// EN:    +0 status(4)  +4 psize(4)  +8 vsize(4)  +12 p(psize, 4-byte aligned)  v(vsize)
//   总长 = 12 + roundup4(psize) + vsize
// EN:    total = 12 + roundup4(psize) + vsize
static inline uint32_t s192Align4(uint32_t v) { return v ? ((v - 1u) & ~3u) + 4u : 0u; }

// 把原厂 rc 翻回 AIDL 异常码。映射由 libaudiohal@aidl.so statusTFromBinderStatus @0xbf2b0
// EN: Translate the stock rc back to AIDL exception code. Mapping from libaudiohal@aidl.so statusTFromBinderStatus @0xbf2b0
// 反汇编确认：
// EN: confirmed by disassembly:
//   EX_ILLEGAL_ARGUMENT / EX_ILLEGAL_STATE / EX_NULL_POINTER -> BAD_VALUE(-22)
//   EX_SERVICE_SPECIFIC -> 把正数原样当 status_t 返回（Java 侧 rc>=0 会被当成功，禁用）
// EN:    EX_SERVICE_SPECIFIC -> return the positive number as status_t as is (Java side treats rc>=0 as success, disabled)
//   EX_UNSUPPORTED_OPERATION -> INT32_MIN(UNKNOWN_ERROR)
// SET/GET 共用：失败统一走 EX_ILLEGAL_ARGUMENT/EX_ILLEGAL_STATE，rc 与 status 只进日志。
// EN: Shared by SET/GET: failures uniformly go EX_ILLEGAL_ARGUMENT/EX_ILLEGAL_STATE, rc and status only go to the log.
static ndk::ScopedAStatus s192StatusFromRc(int rc) {
    if (rc == 0) return ndk::ScopedAStatus::ok();
    if (rc == -ENOSYS) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
}

// ===== S194：GEQ 探针观测槽 =====
// EN: ===== S194: GEQ probe observation slots =====
// 纯观测：只由下面 S192 GET / S193 SET 的透传路径写入、由 S194 探针读取，
// EN: Pure observation: written only by the S192 GET / S193 SET passthrough path below, read by the S194 probe,
// 不参与任何分支判断，也不改变传给原厂的一个字节（S192/S193 透传语义保持原样）。
// EN: takes part in no branch decision and changes not one byte sent to the stock lib (S192/S193 passthrough semantics stay as they were).
struct S194Obs {
    std::atomic<uint32_t> getReplySent{0};  // GET：调 effectCommand **之前** 传入的 replySize
    // EN: GET: the replySize passed in **before** calling effectCommand
    std::atomic<uint32_t> getVsizeReq{0};   // GET：请求里的 vsizeReq
    // EN: GET: vsizeReq from the request
    std::atomic<uint32_t> getVcap{0};       // GET：16+min(vsizeReq,N) 里的 min 结果（rep 可用 v 空间）
    // EN: GET: the min result in 16+min(vsizeReq,N) (v space available in rep)
    std::atomic<uint32_t> getRvsize{0};     // GET：原厂回填 rvsize（截断调整**前**的原值）
    // EN: GET: rvsize written back by the stock lib (**before** truncation adjustment)
    std::atomic<uint32_t> getRpsize{0};     // GET：原厂回填 psize
    // EN: GET: psize written back by the stock lib
    std::atomic<int>      getStatus{-1};    // GET：原厂 reply.status
    // EN: GET: the stock reply.status
    std::atomic<int>      getRc{-1};        // GET：effectCommand 返回
    // EN: GET: effectCommand return
    std::atomic<uint32_t> setVsize{0};      // SET：请求 vsize
    // EN: SET: request vsize
    std::atomic<uint32_t> setRsz{0};        // SET：原厂回填 rsz
    // EN: SET: rsz written back by the stock lib
    std::atomic<int>      setStatus{-1};    // SET：原厂 reply.status
    // EN: SET: the stock reply.status
    std::atomic<int>      setRc{-1};        // SET：effectCommand 返回
    // EN: SET: effectCommand return
};
static S194Obs gS194;

// S193：effect_param_t 头字段读写（GET 里已有自己的 lambda，保持原样不动）
// EN: S193: effect_param_t header field read/write (GET already has its own lambda, left untouched)
static inline uint32_t ep32(const uint8_t* b, size_t off) {
    uint32_t v = 0;
    memcpy(&v, b + off, sizeof(v));
    return v;
}
static inline void ep32set(uint8_t* b, size_t off, uint32_t v) { memcpy(b + off, &v, sizeof(v)); }

// S193：校验请求包并取出 psize / vsize / v 偏移。
// EN: S193: validate the request packet and extract psize / vsize / v offset.
//   psize 必须是 4：原厂 SET（0xa8ccc）与 GET（0xa8d80）都硬检查 psize==4。
// EN:    psize must be 4: both stock SET (0xa8ccc) and GET (0xa8d80) hard-check psize==4.
//   needValue=true 时要求整块 v 都在包里（SET 原厂会 skip(vsize+4)）。
// EN:    needValue=true requires the whole v inside the packet (stock SET does skip(vsize+4)).
static bool epParse(const std::vector<uint8_t>& in, uint32_t* psize, uint32_t* vsize,
                    uint32_t* vOff, bool needValue) {
    if (in.size() < 16) return false;  // 12 字节头 + 4 字节 p
    // EN: 12-byte header + 4-byte p
    const uint32_t ps = ep32(in.data(), 4);
    const uint32_t vs = ep32(in.data(), 8);
    const uint32_t off = 12 + s192Align4(ps);
    if (ps != 4 || in.size() < off) return false;
    if (needValue && in.size() < off + vs) return false;
    if (psize) *psize = ps;
    if (vsize) *vsize = vs;
    if (vOff) *vOff = off;
    return true;
}

// S193：把 effect_param_t 字节块封进 VendorExtension（与框架 AidlConversionVendorExtension 同一信封）
// EN: S193: wrap the effect_param_t byte block into VendorExtension (same envelope as the framework's AidlConversionVendorExtension)
static bool s193MakeExtension(const uint8_t* buf, size_t n,
                              aidl::android::hardware::audio::effect::VendorExtension* ext) {
    using aidl::android::hardware::audio::effect::DefaultExtension;
    DefaultExtension de;
    de.bytes.assign(buf, buf + n);
    return ext->extension.setParcelable(de) == STATUS_OK;
}

// S193：从 Parameter{specific{vendorEffect(VendorExtension)}} 里取回 effect_param_t 字节块（SET 用）
// EN: S193: get the effect_param_t byte block back from Parameter{specific{vendorEffect(VendorExtension)}} (used by SET)
static bool s193BytesFromParam(const Parameter& p, std::vector<uint8_t>* out) {
    using aidl::android::hardware::audio::effect::DefaultExtension;
    if (p.getTag() != Parameter::Tag::specific) return false;
    const auto& spec = p.get<Parameter::Tag::specific>();
    if (spec.getTag() != Parameter::Specific::Tag::vendorEffect) return false;
    const auto& ve = spec.get<Parameter::Specific::Tag::vendorEffect>();
    std::optional<DefaultExtension> de;
    if (ve.extension.getParcelable(&de) != STATUS_OK || !de) return false;
    *out = de->bytes;
    return true;
}

ndk::ScopedAStatus DolbyDapAidl::setParameter(const Parameter& p) {
    if (mClosed.load()) {   // S247：已 close → 静默丢弃（AF 在此后仍可能补发设备/参数）
    // EN: S247: already closed -> silently drop (AF may still send device/params after this)
        return ndk::ScopedAStatus::ok();
    }
    const auto tag = p.getTag();
    switch (tag) {
        case Parameter::Tag::deviceDescription: {
            const auto& devs = p.get<Parameter::Tag::deviceDescription>();
            unsigned mask = 0;
            for (const auto& d : devs) {
                unsigned bit = devOutBit((int)d.type, d.connection);
                if (bit != 0) {
                    mask |= bit;
                } else {
                    ALOGD("%s: deviceDescription 项忽略 type=%d conn=%s（输入设备或未知）",
                          kTag, (int)d.type, d.connection.c_str());
                }
            }
            if (mask == 0) {
                ALOGW("%s: setParameter(deviceDescription) 空/仅输入设备，忽略 (n=%zu)", kTag, devs.size());
                break;
            }
            if (gFwDevMask.exchange(mask) != mask) {
                gPendDevMask.store(mask);            // 交给 threadLoop 下发（不在 binder 线程碰引擎）
                // EN: hand to threadLoop to send (do not touch the engine on the binder thread)
                ALOGI("%s: 框架设备 0x%x（待下发 setDevice）", kTag, mask);
            }
            break;
        }
        case Parameter::Tag::mode: {
            const int m = (int)p.get<Parameter::Tag::mode>();
            if (gFwAudioMode.exchange(m) != m) {
                gPendAudioMode.store(m);
                ALOGI("%s: 框架 audio_mode=%d（待下发 setAudioMode）", kTag, m);
            }
            break;
        }
        case Parameter::Tag::volumeStereo: {
            const auto& v = p.get<Parameter::Tag::volumeStereo>();
            gFwVolL = v.left;
            gFwVolR = v.right;
            ALOGI("%s: 框架音量 L=%.3f R=%.3f（原厂 setVolume 是空实现，仅记录）", kTag, v.left, v.right);
            break;
        }
        case Parameter::Tag::specific: {
            // 原有日志行保留（tag=6 是 AIDL Parameter::Tag::specific，**不是** effect cmd 号；
            // EN: The existing log line is kept (tag=6 is AIDL Parameter::Tag::specific, **not** an effect cmd number;
            // effect cmd 的 SET_PARAM 是 5 —— 见下面 0xa8c54 与跳表反汇编）
            // EN: the effect cmd SET_PARAM is 5 — see 0xa8c54 and the jump table disassembly below)
            ALOGI("%s: setParameter tag=%d 接受", kTag, (int)tag);
            // ===== S193：框架 SET 也走 vendor 透传，与原厂 effect_param_t 一一对应 =====
            // EN: ===== S193: framework SET also goes through vendor passthrough, the same as the stock effect_param_t =====
            // 框架侧：AidlConversionVendorExtension::setParameter(EffectParamReader&) →
            // EN: Framework side: AidlConversionVendorExtension::setParameter(EffectParamReader&) ->
            //   legacy2aidl_EffectParameterReader_Parameter @0x19554（内部先走
            // EN:    legacy2aidl_EffectParameterReader_Parameter @0x19554 (internally first goes
            //   legacy2aidl_EffectParameterReader_VendorExtension @0x18e34）→
            // EN:    legacy2aidl_EffectParameterReader_VendorExtension @0x18e34) ->
            //   Parameter{specific(=Tag 6){vendorEffect(=Specific::Tag 0)(VendorExtension)}}，
            // EN:    Parameter{specific(=Tag 6){vendorEffect(=Specific::Tag 0)(VendorExtension)}},
            //   bytes = 整块 legacy effect_param_t（与 GET 同一 layout，见 S192 文档 §1.2）。
            // EN:    bytes = the whole legacy effect_param_t (same layout as GET, see S192 doc section 1.2).
            // 原厂侧：DlbEffect::handle_EFFECT_CMD_SET_PARAM @0xa8c54
            // EN: Stock side: DlbEffect::handle_EFFECT_CMD_SET_PARAM @0xa8c54
            //   skip(12) → 读 psize，要求 ==4（0xa8ccc cmp/b.ne）→ skip(vsize+4)（0xa8cd8）
            // EN:    skip(12) -> read psize, requires ==4 (0xa8ccc cmp/b.ne) -> skip(vsize+4) (0xa8cd8)
            //   → EffectContext::setParam(p, vsize, v@header+0x10)（0xa8cf4）
            // EN:    -> EffectContext::setParam(p, vsize, v@header+0x10) (0xa8cf4)
            //   → reply.status = 该返回值，函数自身恒返回 0。
            // EN:    -> reply.status = that return value, the function itself always returns 0.
            //   ★ 因为原厂要 skip(12)+skip(vsize+4)，cmd 缓冲必须给到 12+4+vsize（和 GET 只要 16 不同）。
            // EN:    * because stock does skip(12)+skip(vsize+4), the cmd buffer must be 12+4+vsize (unlike GET which only needs 16).
            // 跳表核对（DlbEffect::effectCommand @0xa805c，表 .rodata 0x26460，base 0xa80e8）：
            // EN: Jump table check (DlbEffect::effectCommand @0xa805c, table .rodata 0x26460, base 0xa80e8):
            //   table[5]=0x3e → 0xa80e8+0xf8 = 0xa81e0 = SET_PARAM 分支  ⇒ SET_PARAM = 5（不是 6）
            // EN:    table[5]=0x3e -> 0xa80e8+0xf8 = 0xa81e0 = SET_PARAM branch  => SET_PARAM = 5 (not 6)
            //   table[6]=0xcc → 0xa8418 = 兜底/未知命令
            // EN:    table[6]=0xcc -> 0xa8418 = fallback / unknown command
            std::vector<uint8_t> in;
            if (!s193BytesFromParam(p, &in)) {
                ALOGW("%s: S193 SET_PARAM specific 子 tag 非 vendorEffect 或信封解析失败，忽略", kTag);
                break;
            }
            uint32_t psize = 0, vsize = 0, vOff = 0;
            if (!epParse(in, &psize, &vsize, &vOff, true)) {
                ALOGE("%s: S193 SET_PARAM 包非法 len=%zu（要求 psize==4 且带满 v）", kTag, in.size());
                return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
            }
            const uint32_t paramKey = ep32(in.data(), 12);  // p：原厂 Java setParameter(5,buf) 给的是 5
            // EN: p: what the stock Java setParameter(5,buf) passes is 5
            if (!mDolbyEffect || !gEffectCommand) {
                ALOGE("%s: S193 SET_PARAM 引擎未就绪 dolby=%p cmdFn=%p",
                      kTag, mDolbyEffect, (void*)gEffectCommand);
                return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
            }
            uint8_t cmdbuf[512] = {0};
            uint8_t rep[16] = {0};
            const uint32_t cmdSize = vOff + vsize;  // 原厂会 skip(vsize+4)，必须整块给齐
            // EN: the stock lib does skip(vsize+4), must give the whole block
            if (cmdSize > sizeof(cmdbuf)) {
                ALOGE("%s: S193 SET_PARAM 包过大 cmdSize=%u（上限 %zu）", kTag, cmdSize,
                      sizeof(cmdbuf));
                return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
            }
            memcpy(cmdbuf, in.data(), cmdSize);  // 整块原样透传：p 与 v 都不改
            // EN: pass the whole block through untouched: neither p nor v changes
            uint32_t rsz = sizeof(rep);
            int rc = gEffectCommand(mDolbyEffect, kCmdSetParam, cmdSize, cmdbuf, &rsz, rep);
            const uint32_t rstatus = ep32(rep, 0);
            // S194 观测：登记本次 SET 的 vsize/rsz/status/rc（不改动 cmdbuf 与返回值）
            // EN: S194 observation: record this SET's vsize/rsz/status/rc (does not alter cmdbuf or the return value)
            gS194.setVsize.store(vsize);
            gS194.setRsz.store(rsz);
            gS194.setRc.store(rc);
            gS194.setStatus.store((int)rstatus);
            ALOGI("%s: S193 SET_PARAM p=0x%08x psize=%u vsize=%u cmdSize=%u | rc=%d rsz=%u status=%d",
                  kTag, paramKey, psize, vsize, cmdSize, rc, rsz, (int)rstatus);
            if (rc != 0) {
                ALOGE("%s: S193 SET_PARAM effectCommand 失败 rc=%d（原厂 status=%d p=0x%08x）",
                      kTag, rc, (int)rstatus, paramKey);
                return s192StatusFromRc(rc);
            }
            if (rstatus != 0) {
                // 原厂 effectCommand 恒返回 0，真正的结果在 reply.status（= EffectContext::setParam 的
                // EN: Stock effectCommand always returns 0, the real result is in reply.status (= EffectContext::setParam's
                // 返回值：-2 未知 paramId / -19 DMS 连不上 / -22 包非法）。与 GET 同构：只告警。
                // EN: return value: -2 unknown paramId / -19 DMS not connected / -22 illegal packet). Same shape as GET: warn only.
                ALOGW("%s: S193 SET_PARAM 原厂 status=%d（p=0x%08x）", kTag, (int)rstatus, paramKey);
            }
            // ===== S208 solo：把 reply.status 强制置 0 =====
            // EN: ===== S208 solo: force reply.status to 0 =====
            // 依据（实测）：solo 下槽 20 的 trampoline 不调原厂，于是 EffectContext::setParam
            // EN: Basis (measured): under solo the slot 20 trampoline does not call the stock lib, so EffectContext::setParam
            // 拿不到原厂写回的效果码，reply.status 保持未定义值 →
            // EN: cannot get the effect code written back, reply.status keeps an undefined value ->
            // 框架侧 checkReturnValue 抛 "set/get parameter error: -7"，
            // EN: the framework side checkReturnValue throws "set/get parameter error: -7",
            // 表现为 provider 的 setProfile / setIeqPreset 全部失败（UI 一直"正在加载"）。
            // EN: showing as the provider's setProfile / setIeqPreset all failing (UI stuck on "loading").
            // dmsd 写入已经成功（MIRROR rc=0）、引擎由回调驱动，所以这里置 0 是正确语义。
            // EN: the dmsd write already succeeded (MIRROR rc=0), the engine is driven by callbacks, so writing 0 here is the correct semantics.
            // ===== S205：原厂 dsOn 命令 v=[0,1,on]（DolbyAudioEffect.setBoolParam(0,on)）=====
            // EN: ===== S205: stock dsOn command v=[0,1,on] (DolbyAudioEffect.setBoolParam(0,on)) =====
            if (vsize >= 12 && ep32(in.data(), vOff) == 0) {
                s205Fanout(ep32(in.data(), vOff + 8) != 0);
            }
            break;
        }
        default:
            // common / source / offload / sinkMetadata / sourceMetadata：接受即可
            // EN: common / source / offload / sinkMetadata / sourceMetadata: just accept
            ALOGI("%s: setParameter tag=%d 接受", kTag, (int)tag);
            if (tag == Parameter::Tag::common) {
                // S301 诊断：记录框架后来下发的 Common（效果链迁线程时 frameCount 会变）
                // EN: S301 diagnostics: record the Common the framework sends later (frameCount changes when the effect chain migrates threads)
                const auto& cm = p.get<Parameter::Tag::common>();
                ALOGI("%s: S301 setParameter(common) frameCount in=%ld out=%ld（open 配置 %zu 样本）",
                      kTag, (long)cm.input.frameCount, (long)cm.output.frameCount, mInputSamples);
            }
            break;
    }
    return ndk::ScopedAStatus::ok();
}

// ===== S192：GET 链路（AOSP 框架 <-> 原厂 DlbEffect 之间的 effect_param_t 透传）=====
// EN: ===== S192: GET path (effect_param_t passthrough between AOSP framework <-> stock DlbEffect) =====
// 框架侧真相（/system/lib64/libaudiohal@aidl.so，非 AOSP 类型的效果一律落到
// EN: Framework side truth (/system/lib64/libaudiohal@aidl.so, any non-AOSP type effect falls to
// AidlConversionVendorExtension，源码 impl/effectsAidlConversion/AidlConversionVendorExtension.cpp）：
// EN: AidlConversionVendorExtension, source impl/effectsAidlConversion/AidlConversionVendorExtension.cpp):
//   AidlConversionVendorExtension::getParameter(EffectParamWriter&) @0x109774
//     extId = aidl::legacy2aidl_EffectParameterReader_VendorExtension(writer)   // 请求包
// EN:      extId = aidl::legacy2aidl_EffectParameterReader_VendorExtension(writer)   // request packet
//     id    = Parameter::Id{vendorEffectTag}(VendorExtension{ DefaultExtension{bytes} })
//     mEffect->getParameter(id, &aidlParam)                                    // 就是本函数
// EN:      mEffect->getParameter(id, &aidlParam)                                    // this very function
//     aidl2legacy_Parameter_EffectParameterWriter(aidlParam, writer)           // 应答包
// EN:      aidl2legacy_Parameter_EffectParameterWriter(aidlParam, writer)           // reply packet
//   应答必须是 Parameter{specific{vendorEffect(=Specific::Tag 0)}(VendorExtension{...})}
// EN:    the reply must be Parameter{specific{vendorEffect(=Specific::Tag 0)}(VendorExtension{...})}
//   （getParameterSpecific<Parameter, VendorExtension, 0> @0x191c0）。
// EN:    (getParameterSpecific<Parameter, VendorExtension, 0> @0x191c0).
// 载荷 bytes = 完整的 legacy effect_param_t 缓冲（aidlconversion 0x18e34 / 0x188f4 / 0x18cb0）：
// EN: Payload bytes = the full legacy effect_param_t buffer (aidlconversion 0x18e34 / 0x188f4 / 0x18cb0):
//   +0 status(4)  +4 psize(4)  +8 vsize(4)  +12 p(psize，4 字节对齐)  v(vsize)
// EN:    +0 status(4)  +4 psize(4)  +8 vsize(4)  +12 p(psize, 4-byte aligned)  v(vsize)
//   总长 = 12 + roundup4(psize) + vsize；请求侧 psize 恒 4（4CC），vsize = 客户端请求的 v 长度。
// EN:    total = 12 + roundup4(psize) + vsize; request side psize is always 4 (4CC), vsize = the v length the client asks for.
// 原厂侧真相（libswdap.so handle_EFFECT_CMD_GET_PARAM @0xa8d40）：
// EN: Stock side truth (libswdap.so handle_EFFECT_CMD_GET_PARAM @0xa8d40):
//   要求 psize == 4（否则 "Invalid command data" -> -22）；把 p(4CC) 抄进 reply+0xc；
// EN:    requires psize == 4 (else "Invalid command data" -> -22); copies p(4CC) into reply+0xc;
//   以 reply 缓冲剩余空间（replySize-16）为 v 容量调 EffectContext::getParam(4CC,&vsize,v@reply+0x10)；
// EN:    with the remaining reply buffer (replySize-16) as v capacity calls EffectContext::getParam(4CC,&vsize,v@reply+0x10);
//   把 getParam 的返回值写进 reply.status，自身返回 0。
// EN:    writes getParam's return value into reply.status, returns 0 itself.
// => cmd 包只需 header+p（16 字节），reply 包必须是 16+vsize 的完整缓冲。
// EN: => the cmd packet only needs header+p (16 bytes), the reply packet must be a full 16+vsize buffer.

// （S192 的 s192Align4 / s192StatusFromRc 已上移到 setParameter 之前，SET 复用）
// EN: (S192's s192Align4 / s192StatusFromRc have moved above setParameter and are reused by SET)

ndk::ScopedAStatus DolbyDapAidl::getParameter(const Parameter::Id& id, Parameter* out) {
    if (mClosed.load()) {   // S247：已 close → 返回零值，不碰引擎
    // EN: S247: already closed -> return zeros, do not touch the engine
        if (out) *out = Parameter{};
        return ndk::ScopedAStatus::ok();
    }
    using aidl::android::hardware::audio::effect::DefaultExtension;
    using aidl::android::hardware::audio::effect::VendorExtension;

    if (out == nullptr) return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);

    // S168：原厂 GET_PARAM 分发器 = DlbEffect::effectCommand(cmd=8) -> handle_EFFECT_CMD_GET_PARAM
    // EN: S168: stock GET_PARAM dispatcher = DlbEffect::effectCommand(cmd=8) -> handle_EFFECT_CMD_GET_PARAM
    // 证据：libswdap.so 跳表 cmd=8 -> 0xa8308 -> bl handle_EFFECT_CMD_GET_PARAM（0xa8314）
    // EN: Evidence: libswdap.so jump table cmd=8 -> 0xa8308 -> bl handle_EFFECT_CMD_GET_PARAM (0xa8314)

    // ---- 1) 取回框架透传的 effect_param_t 请求包 ----
    // EN: ---- 1) get back the effect_param_t request packet passed through by the framework ----
    if (id.getTag() != Parameter::Id::Tag::vendorEffectTag) {
        ALOGW("%s: S192 GET_PARAM 非 vendorEffectTag（tag=%d），本 shim 只实现 4CC 透传",
              kTag, (int)id.getTag());
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    const VendorExtension& extIn = id.get<Parameter::Id::Tag::vendorEffectTag>();
    std::optional<DefaultExtension> reqExt;
    binder_status_t bst = extIn.extension.getParcelable(&reqExt);
    if (bst != STATUS_OK || !reqExt) {
        ALOGE("%s: S192 GET_PARAM VendorExtension 解析失败 bst=%d", kTag, (int)bst);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    const std::vector<uint8_t>& in = reqExt->bytes;
    auto rd32 = [](const uint8_t* p) { uint32_t v = 0; memcpy(&v, p, sizeof(v)); return v; };
    if (in.size() < 16) {  // 12 字节头 + 至少一个 4 字节 p
    // EN: 12-byte header + at least one 4-byte p
        ALOGE("%s: S192 GET_PARAM 请求包过短 len=%zu", kTag, in.size());
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    const uint32_t psize = rd32(in.data() + 4);
    const uint32_t vsizeReq = rd32(in.data() + 8);
    const uint32_t vOff = 12 + s192Align4(psize);
    if (psize != 4 || in.size() < vOff) {  // 原厂只认 psize==4（4CC）
    // EN: the stock lib only accepts psize==4 (4CC)
        ALOGE("%s: S192 GET_PARAM 包非法 psize=%u len=%zu（原厂要求 psize==4）",
              kTag, psize, in.size());
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    const uint32_t paramId = rd32(in.data() + 12);  // 4CC，如 0x03000005 = getNumOfProfiles
    // EN: 4CC, e.g. 0x03000005 = getNumOfProfiles

    if (!mDolbyEffect || !gEffectCommand) {
        ALOGE("%s: S192 GET_PARAM 引擎未就绪 dolby=%p cmdFn=%p",
              kTag, mDolbyEffect, (void*)gEffectCommand);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    // ---- 2) 组 effect_param_t 命令包，交给原厂 effectCommand(cmd=8) ----
    // EN: ---- 2) build the effect_param_t command packet and hand it to the stock effectCommand(cmd=8) ----
    // 两个缓冲同尺寸（各 512B）。不取 mImplMutex：SET 路径同样不取（只写原子量），
    // EN: Both buffers same size (512B each). Do not take mImplMutex: the SET path does not take it either (only writes atomics),
    // 且 teardownLocked()/close() 持锁 join 工作线程，binder 线程在此抢锁会死锁。
    // EN: and teardownLocked()/close() hold the lock while joining the worker thread, a binder thread grabbing the lock here would deadlock.
    uint8_t cmdbuf[512] = {0};
    uint8_t rep[512] = {0};
    if (vOff > sizeof(cmdbuf)) {  // 实际不会发生（psize==4 -> vOff==16）
    // EN: cannot actually happen (psize==4 -> vOff==16)
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_ARGUMENT);
    }
    memcpy(cmdbuf, in.data(), vOff);  // status/psize/vsize/p 原样透传，绝不改 4CC
    // EN: status/psize/vsize/p passed through as is, never change the 4CC
    const uint32_t cmdSize = vOff;    // 原厂只读 header+p（handle 内部自己收尾）
    // EN: the stock lib only reads header+p (the handle finishes up itself inside)
    uint32_t vcap = vsizeReq;         // 客户端请求的 v 长度 = 原厂可写上限
    // EN: v length requested by the client = the stock lib's write cap
    if (vcap > sizeof(rep) - vOff) vcap = sizeof(rep) - vOff;
    uint32_t rsz = vOff + vcap;       // 原厂把"reply 缓冲剩余空间"当 v 容量
    // EN: the stock lib treats the remaining reply buffer as v capacity

    // S194 观测：进原厂**之前**的真实 replySize（= vOff + min(vsizeReq, sizeof(rep)-vOff)）
    // EN: S194 observation: the real replySize **before** entering the stock lib (= vOff + min(vsizeReq, sizeof(rep)-vOff))
    gS194.getVsizeReq.store(vsizeReq);
    gS194.getVcap.store(vcap);
    gS194.getReplySent.store(rsz);
    int rc = gEffectCommand(mDolbyEffect, kCmdGetParam, cmdSize, cmdbuf, &rsz, rep);
    // ↓ 原有 S168 行原样保留（便于回查）
    // EN: v the original S168 line is kept as is (for traceability)
    ALOGI("%s: S168 GET_PARAM -> effectCommand(8) rc=%d replySize=%u", kTag, rc, rsz);

    const uint32_t rstatus = rd32(rep + 0);
    const uint32_t rpsize = rd32(rep + 4);
    uint32_t rvsize = rd32(rep + 8);
    // S194 观测：原厂回填值原样登记（rvsize 在下面截断判断**之前**取，保持原值）
    // EN: S194 observation: record the values written back by the stock lib as is (rvsize taken **before** the truncation check below, keeps the original)
    gS194.getRc.store(rc);
    gS194.getStatus.store((int)rstatus);
    gS194.getRpsize.store(rpsize);
    gS194.getRvsize.store(rvsize);
    ALOGI("%s: S192 GET_PARAM id=0x%08x psize=%u vsizeReq=%u | rc=%d rsz=%u status=%d rpsize=%u rvsize=%u",
          kTag, paramId, psize, vsizeReq, rc, rsz, (int)rstatus, rpsize, rvsize);

    if (rc != 0) {
        ALOGE("%s: S192 GET_PARAM effectCommand 失败 rc=%d（原厂 status=%d id=0x%08x）",
              kTag, rc, (int)rstatus, paramId);
        return s192StatusFromRc(rc);
    }
    if (rstatus != 0) {
        // 原厂 effectCommand 恒返回 0，真正的错误在 reply.status（= EffectContext::getParam 的 rc）。
        // EN: Stock effectCommand always returns 0, the real error is in reply.status (= EffectContext::getParam's rc).
        // 与 AOSP HAL 行为一致：不当成 AIDL 失败（框架本就会丢弃该字段），只告警，v 区按 0 返回。
        // EN: Same as AOSP HAL behaviour: not treated as an AIDL failure (the framework drops that field anyway), only warn, v area returned as 0.
        ALOGW("%s: S192 GET_PARAM 原厂 status=%d（id=0x%08x），v 区按 0 返回",
              kTag, (int)rstatus, paramId);
    }
    if (rpsize != psize) {
        ALOGW("%s: S192 GET_PARAM reply psize=%u 与请求 %u 不一致，按请求为准", kTag, rpsize, psize);
    }
    if (rvsize > vsizeReq) {  // 框架 EffectParamWriter::overwrite 会校验，超了会被拒
    // EN: the framework EffectParamWriter::overwrite validates it, overflow is rejected
        ALOGW("%s: S192 GET_PARAM reply vsize=%u > 请求 %u，截断", kTag, rvsize, vsizeReq);
        rvsize = vsizeReq;
    }
    if (vOff + rvsize > sizeof(rep)) {
        ALOGE("%s: S192 GET_PARAM reply 越界 vOff=%u vsize=%u", kTag, vOff, rvsize);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }

    // ---- 3) 按协议把整块 effect_param_t（header + p + v）回给框架 ----
    // EN: ---- 3) hand the whole effect_param_t (header + p + v) back to the framework per protocol ----
    std::vector<uint8_t> outBytes(vOff + rvsize);
    memcpy(outBytes.data(), rep, vOff + rvsize);
    memcpy(outBytes.data(), &rc, sizeof(rc));  // status 位 = rc（框架回写时会覆盖）
    // EN: status field = rc (the framework overwrites it on write-back)
    {
        const uint32_t v = rvsize;
        memcpy(outBytes.data() + 8, &v, sizeof(v));  // vsize 位 = 实际长度
        // EN: vsize field = actual length
    }

    VendorExtension extOut;
    DefaultExtension deOut;
    deOut.bytes = std::move(outBytes);
    bst = extOut.extension.setParcelable(deOut);
    if (bst != STATUS_OK) {
        ALOGE("%s: S192 GET_PARAM 组装 VendorExtension 失败 bst=%d", kTag, (int)bst);
        return ndk::ScopedAStatus::fromExceptionCode(EX_ILLEGAL_STATE);
    }
    out->set<Parameter::Tag::specific>(
            Parameter::Specific::make<Parameter::Specific::Tag::vendorEffect>(std::move(extOut)));
    ALOGI("%s: S192 GET_PARAM 应答 id=0x%08x v=%u 总长=%u", kTag, paramId, rvsize, vOff + rvsize);
    return ndk::ScopedAStatus::ok();
}
// ===== S193：自检开关（/data/vendor/dolby/aidl_selftest.txt 存在才跑，不存在则零行为）=====
// EN: ===== S193: self-test switch (only runs when /data/vendor/dolby/aidl_selftest.txt exists, zero behaviour otherwise) =====
// 目的：不接 UI 也能验证 SET/GET 双向通。命令字与字节布局**照原厂 1:1 移植**的
// EN: Goal: verify SET/GET both ways without the UI. Command words and byte layout **ported 1:1 from the stock lib**
//   build/daemon/src/com/dolby/daxservice/DolbyAudioEffect.java：
// EN:    build/daemon/src/com/dolby/daxservice/DolbyAudioEffect.java:
//   SET（setDapParameter @0x024590，invoke AudioEffect.setParameter:(I[B)I）
// EN:    SET (setDapParameter @0x024590, invokes AudioEffect.setParameter:(I[B)I)
//        effect cmd=5，p(psize=4)=5，
// EN:         effect cmd=5, p(psize=4)=5,
//        v = [0x01000000][len+1][profile][paramId][values...]，共 (len+4)*4 字节
// EN:         v = [0x01000000][len+1][profile][paramId][values...], total (len+4)*4 bytes
//   GET（getDapParameter @0x023f9c）
// EN:    GET (getDapParameter @0x023f9c)
//        effect cmd=8，p(psize=4)=0x01000005+(profile<<8)+(param<<16)，
// EN:         effect cmd=8, p(psize=4)=0x01000005+(profile<<8)+(param<<16),
//        v 缓冲 = (len+2)*4 字节，回读前 len 个 int32
// EN:         v buffer = (len+2)*4 bytes, read back the first len int32
// 4CC 用 ieid：DsParams.IntelligentEqualizerPreset，DAP2 名表按 id_-100 取名 → "ieid" = 104(0x68)。
// EN: 4CC is ieid: DsParams.IntelligentEqualizerPreset, the DAP2 name table names by id_-100 -> "ieid" = 104(0x68).
//   ⚠ 0x69(105) 实际是 DialogEnhancementEnable（名 "deon"），不是 ieid，见 S193 文档 §2。
// EN:    (!) 0x69(105) is actually DialogEnhancementEnable (name "deon"), not ieid, see S193 doc section 2.
// 流程：GET profile → GET ieid(原值) → SET ieid=1 → GET ieid 校验 → 恢复原值。
// EN: Flow: GET profile -> GET ieid(original) -> SET ieid=1 -> GET ieid verify -> restore the original.
static constexpr char kS193FlagPath[] = "/data/vendor/dolby/aidl_selftest.txt";
static constexpr uint32_t kS193ParamIeqPreset = 104;  // ieid

// 走本 shim 的 AIDL 入口（Parameter::Id → vendorEffect 信封 → effectCommand(8)）
// EN: Goes through this shim's AIDL entry (Parameter::Id -> vendorEffect envelope -> effectCommand(8))
static bool s193IssueGet(DolbyDapAidl* self, uint32_t cmd, uint32_t vsize,
                         std::vector<uint8_t>* vOut) {
    using aidl::android::hardware::audio::effect::VendorExtension;
    const uint32_t vOff = 16;  // psize=4 -> 12 + roundup4(4)
    std::vector<uint8_t> req(vOff + vsize, 0);
    ep32set(req.data(), 4, 4);
    ep32set(req.data(), 8, vsize);
    ep32set(req.data(), 12, cmd);
    VendorExtension ext;
    if (!s193MakeExtension(req.data(), req.size(), &ext)) return false;
    Parameter::Id id;
    id.set<Parameter::Id::Tag::vendorEffectTag>(std::move(ext));
    Parameter out;
    ndk::ScopedAStatus st = self->getParameter(id, &out);
    if (!st.isOk()) {
        ALOGW("%s: S193 SELFTEST GET cmd=0x%08x AIDL 失败 exceptionCode=%d",
              kTag, cmd, (int)st.getExceptionCode());
        return false;
    }
    std::vector<uint8_t> bytes;
    if (!s193BytesFromParam(out, &bytes) || bytes.size() < vOff) {
        ALOGW("%s: S193 SELFTEST GET cmd=0x%08x 回包不是 vendorEffect 信封", kTag, cmd);
        return false;
    }
    vOut->assign(bytes.begin() + vOff, bytes.end());
    return true;
}

// 走本 shim 的 AIDL 入口（Parameter{specific{vendorEffect}} → effectCommand(5)）
// EN: Goes through this shim's AIDL entry (Parameter{specific{vendorEffect}} -> effectCommand(5))
static bool s193IssueSet(DolbyDapAidl* self, uint32_t profile, uint32_t param,
                         const uint32_t* vals, int n) {
    using aidl::android::hardware::audio::effect::VendorExtension;
    const uint32_t vsize = (uint32_t)(n + 4) * 4;  // [tag][len+1][profile][param] + values
    std::vector<uint8_t> req(16 + vsize, 0);
    ep32set(req.data(), 4, 4);      // psize
    ep32set(req.data(), 8, vsize);  // vsize
    ep32set(req.data(), 12, 5);     // p：原厂 setParameter(5, buf) 的 int 参数
    // EN: p: the int argument of the stock setParameter(5, buf)
    uint8_t* v = req.data() + 16;
    ep32set(v, 0, 0x01000000u);     // DAP 标签（原厂 buf[0..3]）
    // EN: DAP tag (stock buf[0..3])
    ep32set(v, 4, (uint32_t)n + 1); // 原厂是 values.length + 1
    // EN: the stock lib uses values.length + 1
    ep32set(v, 8, profile);
    ep32set(v, 12, param);
    for (int i = 0; i < n; i++) ep32set(v, 16 + 4 * i, vals[i]);
    VendorExtension ext;
    if (!s193MakeExtension(req.data(), req.size(), &ext)) return false;
    Parameter p;
    p.set<Parameter::Tag::specific>(
            Parameter::Specific::make<Parameter::Specific::Tag::vendorEffect>(std::move(ext)));
    ndk::ScopedAStatus st = self->setParameter(p);
    if (!st.isOk()) {
        ALOGW("%s: S193 SELFTEST SET(param=%u) AIDL 失败 exceptionCode=%d",
              kTag, param, (int)st.getExceptionCode());
        return false;
    }
    return true;
}

static void s193SelfTest(DolbyDapAidl* self) {
    if (!self || !fileExists(kS193FlagPath)) return;  // ← 开关：文件不存在直接返回
    // EN: switch: return directly when the file does not exist
    ALOGI("%s: S193 SELFTEST begin flag=%s", kTag, kS193FlagPath);

    // 1) 当前 profile：原厂 getProfile() = getIntParam(0x0A000000) → cmd=0x0A000005，buf 12 字节
    // EN: 1) current profile: stock getProfile() = getIntParam(0x0A000000) -> cmd=0x0A000005, buf 12 bytes
    uint32_t profile = 0;
    bool haveProfile = false;
    {
        std::vector<uint8_t> v;
        if (s193IssueGet(self, 0x0A000005u, 12, &v) && v.size() >= 4) {
            profile = ep32(v.data(), 0);
            haveProfile = true;
        }
    }
    ALOGI("%s: S193 SELFTEST profile=%u (%s)", kTag, profile,
          haveProfile ? "GET ok" : "GET 失败→按 0 继续");

    // 2) 读 ieid 原值（ieid 不在 kParamToLen → len=1 → vsize=(1+2)*4=12）
    // EN: 2) read the original ieid value (ieid is not in kParamToLen -> len=1 -> vsize=(1+2)*4=12)
    const uint32_t getCmd = (kS193ParamIeqPreset << 16) + 0x01000005u + (profile << 8);
    uint32_t before = 0;
    bool haveBefore = false;
    {
        std::vector<uint8_t> v;
        if (s193IssueGet(self, getCmd, 12, &v) && v.size() >= 4) {
            before = ep32(v.data(), 0);
            haveBefore = true;
        }
    }
    ALOGI("%s: S193 SELFTEST ieid before: cmd=0x%08x %s value=%u", kTag, getCmd,
          haveBefore ? "ok" : "失败", before);

    // 3) 写 ieid = 1
    // EN: 3) write ieid = 1
    const uint32_t one = 1;
    const bool setOk = s193IssueSet(self, profile, kS193ParamIeqPreset, &one, 1);
    ALOGI("%s: S193 SELFTEST set ieid=1 (profile=%u) %s", kTag, profile, setOk ? "ok" : "失败");

    // 4) 读回
    // EN: 4) read back
    uint32_t after = 0;
    bool haveAfter = false;
    {
        std::vector<uint8_t> v;
        if (s193IssueGet(self, getCmd, 12, &v) && v.size() >= 4) {
            after = ep32(v.data(), 0);
            haveAfter = true;
        }
    }

    // 5) 恢复原值（只有读到过原值且不是 1 才写回）
    // EN: 5) restore the original value (write back only if the original was read and is not 1)
    bool restored = false;
    if (haveBefore && before != 1) {
        restored = s193IssueSet(self, profile, kS193ParamIeqPreset, &before, 1);
    }

    const bool pass = setOk && haveAfter && after == 1;
    ALOGI("%s: S193 SELFTEST RESULT %s set=%d read=%d value=%u restore=%s", kTag,
          pass ? "PASS" : "FAIL", (int)setOk, (int)haveAfter, after,
          restored ? "ok" : ((haveBefore && before == 1) ? "skip(原值就是1)" : "skip"));
    ALOGI("%s: S193 SELFTEST done", kTag);
}

// ===== S194：GEQ（20 段）探针 =====
// EN: ===== S194: GEQ (20 bands) probe =====
// 目的：定位「SET gebg 之后 GET 读回全 0」到底是【回包截断】还是【引擎未生效】。
// EN: Goal: find out whether "GET reads all 0 after SET gebg" is [reply truncation] or [engine not taking effect].
// framing 1:1 照原厂 build/daemon/src/com/dolby/daxservice/DolbyAudioEffect.java：
// EN: framing 1:1 from stock build/daemon/src/com/dolby/daxservice/DolbyAudioEffect.java:
//   SET setDapParameter(profile,param,values) -> buf=[0x01000000][values.length+1][profile][param][values...]
//       -> setParameter(5, buf)  ⇒ 本 shim 侧 vsize=(n+4)*4=96(n=20)、p=5
// EN:        -> setParameter(5, buf)  => this shim side vsize=(n+4)*4=96(n=20), p=5
//   GET getDapParameter(profile,param) -> cmd=(param<<16)+0x01000005+(profile<<8)
//       ⇒ param=110(gebg) + profile=0 → 0x016E0005；buf 长度=(len+2)*4=88（len=kParamToLen[110]=20）
// EN:        => param=110(gebg) + profile=0 -> 0x016E0005; buf length=(len+2)*4=88 (len=kParamToLen[110]=20)
// 开关：/data/vendor/dolby/aidl_selftest_geq.txt 存在才跑（默认零行为），只在 open() 成功后跑一次。
// EN: Switch: only runs when /data/vendor/dolby/aidl_selftest_geq.txt exists (zero behaviour by default), runs once after open() succeeds.
// 全部走本 shim 的 AIDL 入口（getParameter/setParameter），与框架真实调用同一条路径。
// EN: Everything goes through this shim's AIDL entry (getParameter/setParameter), the same path as real framework calls.
static constexpr char kS194GeqFlagPath[] = "/data/vendor/dolby/aidl_selftest_geq.txt";
static constexpr uint32_t kS194ParamGeqBandGains = 110;   // DsParams.GraphicEqualizerBandGains（DAP2 名表 "gebg"）
// EN: DsParams.GraphicEqualizerBandGains (DAP2 name table "gebg")
static constexpr uint32_t kS194GeqBands = 20;             // DsParams.kParamToLen[110] = 20
static constexpr uint32_t kS194GeqGetVsize = (kS194GeqBands + 2) * 4;  // 88
static constexpr uint32_t kS194GeqSetVsize = (kS194GeqBands + 4) * 4;  // 96
static constexpr uint32_t kS194GetReplySent = 16 + kS194GeqGetVsize;   // 104 = 16 + min(88, 496)

// 把 20 个 int32 摊成 "[v0 v1 ... v19]"；回包里没有的位置打 -1（便于一眼看出回包实际多长）
// EN: Flatten 20 int32 into "[v0 v1 ... v19]"; positions absent in the reply are printed as -1 (to see at a glance how long the reply really is)
static void s194GeqValues(char* dst, size_t cap, const std::vector<uint8_t>& v) {
    size_t n = 0;
    if (cap == 0) return;
    dst[0] = '\0';
    for (uint32_t i = 0; i < kS194GeqBands; i++) {
        long val = -1;
        const size_t off = (size_t)i * 4;
        if (v.size() >= off + 4) val = (long)(int)ep32(v.data(), off);
        const int w = snprintf(dst + n, cap - n, "%s%ld", (i == 0 ? "" : " "), val);
        if (w <= 0) break;
        n += (size_t)w;
        if (n >= cap) break;
    }
}

static void s194GeqProbe(DolbyDapAidl* self) {
    if (!self || !fileExists(kS194GeqFlagPath)) return;  // ← 开关：文件不存在直接返回
    // EN: switch: return directly when the file does not exist
    ALOGI("%s: S194 GEQ begin flag=%s param=%u(%s) bands=%u getVsize=%u setVsize=%u expectReplySize=%u",
          kTag, kS194GeqFlagPath, kS194ParamGeqBandGains, "gebg", kS194GeqBands,
          kS194GeqGetVsize, kS194GeqSetVsize, kS194GetReplySent);

    const uint32_t profile = 0;  // 题面指定 profile 0
    // EN: the task specifies profile 0
    const uint32_t getCmd = (kS194ParamGeqBandGains << 16) + 0x01000005u + (profile << 8);

    // ---- a) GET 原值（同时拿到 CAP 判据：本 shim 传下去的 replySize 与原厂回填的 rvsize）----
    // EN: ---- a) GET the original (also the CAP evidence: the replySize this shim passes down and the rvsize the stock lib writes back) ----
    std::vector<uint8_t> v1;
    const bool get1Ok = s193IssueGet(self, getCmd, kS194GeqGetVsize, &v1);
    const int get1Rc = gS194.getRc.load();
    const uint32_t get1Rsz = gS194.getReplySent.load();
    const int get1Status = gS194.getStatus.load();
    const uint32_t get1Rpsize = gS194.getRpsize.load();
    const uint32_t get1Rvsize = gS194.getRvsize.load();
    {
        char vb[256];
        s194GeqValues(vb, sizeof(vb), v1);
        ALOGI("%s: S194 GEQ GET1 rc=%d rsz=%u status=%d rpsize=%u rvsize=%u v=[%s]",
              kTag, get1Rc, get1Rsz, get1Status, get1Rpsize, get1Rvsize, vb);
    }
    // CAP：截断判据的关键一行。replySizeSent = 16 + min(reqVsize, N)，N = rep 缓冲可用 v 空间。
    // EN: CAP: the key line of the truncation criterion. replySizeSent = 16 + min(reqVsize, N), N = v space available in rep.
    ALOGI("%s: S194 GEQ CAP replySizeSent=%u (=16+min(reqVsize=%u,N=%u) -> vcap=%u) rvsizeGot=%u rpsize=%u status=%d rc=%d",
          kTag, get1Rsz, kS194GeqGetVsize, (unsigned)(512 - 16), gS194.getVcap.load(),
          get1Rvsize, get1Rpsize, get1Status, get1Rc);

    if (!get1Ok) {
        ALOGI("%s: S194 GEQ RESULT FAIL setApplied=0 vsizeSent=0 rvsizeGot=%u"
              " (GET1 失败：读不到原值就不写，避免覆盖用户 EQ)", kTag, get1Rvsize);
        return;
    }

    // 原值留底（RESTORE 用；缺失项按 0）
    // EN: Keep the original values (for RESTORE; missing items as 0)
    uint32_t orig[kS194GeqBands];
    for (uint32_t i = 0; i < kS194GeqBands; i++) {
        const size_t off = (size_t)i * 4;
        orig[i] = (v1.size() >= off + 4) ? ep32(v1.data(), off) : 0u;
    }

    // ---- b) SET gebg = 1..20 ----
    uint32_t want[kS194GeqBands];
    for (uint32_t i = 0; i < kS194GeqBands; i++) want[i] = i + 1;
    const bool setOk = s193IssueSet(self, profile, kS194ParamGeqBandGains, want, (int)kS194GeqBands);
    ALOGI("%s: S194 GEQ SET rc=%d rsz=%u status=%d vsize=%u",
          kTag, gS194.setRc.load(), gS194.setRsz.load(), gS194.setStatus.load(),
          gS194.setVsize.load());

    // ---- c) 再 GET（回读）----
    // EN: ---- c) GET again (read back) ----
    std::vector<uint8_t> v2;
    const bool get2Ok = s193IssueGet(self, getCmd, kS194GeqGetVsize, &v2);
    const uint32_t get2Rvsize = gS194.getRvsize.load();
    {
        char vb[256];
        s194GeqValues(vb, sizeof(vb), v2);
        ALOGI("%s: S194 GEQ GET2 rc=%d rvsize=%u v=[%s]", kTag, gS194.getRc.load(), get2Rvsize, vb);
    }

    // ---- d) 用 a) 读到的原值回写 ----
    // EN: ---- d) write back the original read in a) ----
    const bool restoreOk = s193IssueSet(self, profile, kS194ParamGeqBandGains, orig, (int)kS194GeqBands);
    ALOGI("%s: S194 GEQ RESTORE rc=%d status=%d",
          kTag, gS194.setRc.load(), gS194.setStatus.load());

    // ---- e) 判读 ----
    // EN: ---- e) interpretation ----
    //   rvsizeGot < 80  → 回包被【截断】（原厂没回满 20 个 int32）
    // EN:    rvsizeGot < 80  -> reply was [truncated] (the stock lib did not return all 20 int32)
    //   rvsizeGot >= 80 且 20 个值全 0 → 没截断，是【引擎未生效/写入被丢】
    // EN:    rvsizeGot >= 80 and all 20 values are 0 -> not truncated, it is [engine not taking effect / write dropped]
    //   值非 0 但和写入值不等 → SET 生效但索引/通道错位
    // EN:    value non-zero (not 0) but not equal to what was written -> SET worked but index/channel mismatch
    uint32_t nonzero = 0, match = 0;
    for (uint32_t i = 0; i < kS194GeqBands; i++) {
        const size_t off = (size_t)i * 4;
        if (!get2Ok || v2.size() < off + 4) continue;
        const uint32_t got = ep32(v2.data(), off);
        if (got != 0) nonzero++;
        if (got == want[i]) match++;
    }
    const uint32_t needVsize = kS194GeqBands * 4;  // 80
    const bool truncated = (get2Rvsize < needVsize);
    const bool setApplied = (nonzero > 0);
    const bool pass = setOk && setApplied && (match == kS194GeqBands);
    ALOGI("%s: S194 GEQ DIAG truncated=%d engineUnapplied=%d match=%u/%u nonzero=%u replyCap=%u need=%u restore=%s",
          kTag, (int)truncated, (int)(!truncated && !setApplied), match, kS194GeqBands, nonzero,
          (unsigned)(gS194.getReplySent.load() - 16), needVsize, restoreOk ? "ok" : "失败");
    ALOGI("%s: S194 GEQ RESULT %s setApplied=%d vsizeSent=%u rvsizeGot=%u",
          kTag, pass ? "PASS" : "FAIL", (int)setApplied, kS194GeqSetVsize, get2Rvsize);
    ALOGI("%s: S194 GEQ done", kTag);
}

ndk::ScopedAStatus DolbyDapAidl::reopen(IEffect::OpenEffectReturn* r) {
    if (mClosed.load()) {   // S247：已 close 后不再重臂（框架若仍调用，直接回 ok）
    // EN: S247: no re-arm after close (if the framework still calls, just return ok)
        ALOGW("%s: reopen() 在 closed 状态下被调用，忽略", kTag);
        return ndk::ScopedAStatus::ok();
    }
    // 框架在设备/音量变化后会调 reopen，期待拿回一套新的 MQ 描述符。
    // EN: The framework calls reopen after device/volume changes, expecting a new set of MQ descriptors.
    // 之前这里直接 return ok，等于把框架挂在一个死队列上 → 静音且 AF 卡住。
    // EN: Previously this just returned ok, which hung the framework on a dead queue -> silence and AF stuck.
    ALOGI("%s: reopen()", kTag);
    std::lock_guard lg(mImplMutex);
    teardownLocked();
    return armLocked(r);
}

// 模式热切换：处理线程里定期检查 dap_mode.txt，变了就重建引擎（参数由原厂 DMS 按新 profile 重算）。
// EN: Mode hot switch: the processing thread periodically checks dap_mode.txt, rebuilds the engine when it changed (params recomputed by the stock DMS for the new profile).
// 注意：绝不在这里拿 mImplMutex —— teardownLocked()/close() 会持锁 join 本线程，拿锁必死锁。
// EN: Note: never take mImplMutex here — teardownLocked()/close() hold the lock while joining this thread, taking the lock here deadlocks.
// 与 open/close 的竞争由 mRunning 保护：那边先把 mRunning 置 false 再 join，join 返回后才碰 mDolbyEffect。
// EN: The race with open/close is guarded by mRunning: that side sets mRunning false first then joins, and only touches mDolbyEffect after join returns.
// S194：已移除自建通道 checkParamsFile()（原第 1997-2021 行，共 25 行）。
// EN: S194: removed the self-made channel checkParamsFile() (originally lines 1997-2021, 25 lines).
//   原逻辑：轮询 /data/vendor/dolby/params.txt（「单参数实时控制（UI 用）」）算指纹后整份重放。
// EN:    Original logic: poll /data/vendor/dolby/params.txt ("single parameter real-time control (for UI)") hash it and replay the whole set.
//   移除原因：provider 已改走原厂 API，这条旁路不再需要，且会与 S192/S193 透传互相干扰。
// EN:    Why removed: the provider now goes through the stock API, this bypass is no longer needed and would interfere with S192/S193 passthrough.
//   随之删除：gForceParams 原子量（原第 178 行声明、第 1496 行 START 置位、threadLoop 提速判据）、
// EN:    Removed with it: the gForceParams atomic (declared originally at line 178, set at line 1496 on START, threadLoop speed-up criterion),
//   threadLoop 里的调用点、checkModeChange() 里“模式切换后叠加 params-after-mode”的调用点。
// EN:    its call site in threadLoop, and the "params-after-mode overlay after mode switch" call in checkModeChange().
// 总开关：/data/vendor/dolby/dap_on.txt（内容 "1"=开、"0"=关→纯透传）
// EN: Master switch: /data/vendor/dolby/dap_on.txt (content "1"=on, "0"=off -> pure passthrough)
// 由 root poller 根据 App 的 update /3/active/{0|1} 写入；HAL 每秒轮询一次。
// EN: Written by the root poller per the App's update /3/active/{0|1}; the HAL polls it once per second.
void DolbyDapAidl::checkEnableFlag() {
    static int lastVal = -1;
    int v = lastVal;
    // S240：dap_on.txt -> vendor.audio.dolby.cfg.dapon
    // EN: S240: dap_on.txt -> vendor.audio.dolby.cfg.dapon
    int on = cfgInt("vendor.audio.dolby.cfg.dapon", -1);
    if (on == 0 || on == 1) v = on;
    if (v == lastVal) return;
    lastVal = v;
    if (v < 0) return;
    gDspOn = (v != 0);
    ALOGI("%s: 总开关 -> %s (gDspOn=%d)", kTag, gDspOn ? "开" : "关(透传)", (int)gDspOn);
}

// ============================================================================
// S241：mode 命令复活（原来是死路：readDapMode() 在 clean mode 下恒 -1）
// EN: S241: the mode command revived (it used to be a dead end: readDapMode() always -1 in clean mode)
//
// 语义修正：mode 不再是"状态文件"，而是**一次性命令**。
// EN: Semantics fixed: mode is no longer a "state file" but a **one-shot command**.
//   · 值格式：`<seq> <mode>`（poller 写 `"$(date +%s) $rest"`）或裸 `<mode>`
// EN:    value format: `<seq> <mode>` (poller writes `"$(date +%s) $rest"`) or a bare `<mode>`
//   · 去重按**整串**：同一条命令只执行一次；要重复生效就换个 seq
// EN:    dedup on the **whole string**: the same command runs only once; to apply again change the seq
//   · 为什么这样：mode 和 App 自己切的 profile 是两个入口，若按"状态"去比对，
// EN:    Why: mode and the App's own profile switch are two entries; if compared as "state",
//     用户在 UI 里切了别的模式后我们会把他切回去。按命令去重就没这个问题。
// EN:      after the user switches to another mode in the UI we would switch it back. Command dedup has no such problem.
// 执行：走原厂 profile 帧 [0x0A000000][1][profile]（App UI 切模式走的就是这条），
// EN: Execution: use the stock profile frame [0x0A000000][1][profile] (what the App UI uses to switch mode),
//   然后 connectDolbyService() 让 DMS 立刻把整套参数重推给引擎。
// EN:    then connectDolbyService() makes DMS push the whole parameter set to the engine at once.
// ============================================================================
static bool s241ReadModeCmd(int* modeOut, char* tokOut, size_t cap) {
    char v[64];
    if (cfgText("vendor.audio.dolby.cfg.mode", v, (int)sizeof(v)) <= 0) return false;
    const char* last = v;
    for (const char* p = v; *p; p++) if (*p == ' ') last = p + 1;
    int m = (int)strtol(last, nullptr, 0);
    if (m < 0 || m > 7) { ALOGW("%s: cfg.mode='%s' 非法（要 <seq> <0..7>）", kTag, v); return false; }
    if (modeOut) *modeOut = m;
    if (tokOut && cap) snprintf(tokOut, cap, "%s", v);
    return true;
}


// ===== P3：DMS 专有参数通道（DsParams 0x65..0x6f）=====
// EN: ===== P3: DMS proprietary parameter channel (DsParams 0x65..0x6f) =====
// 文件：/data/vendor/dolby/ds_param.txt，内容 "<DsParamId> <v1> <v2> ..."（十进制/0x 均可）
// EN: File: /data/vendor/dolby/ds_param.txt, content "<DsParamId> <v1> <v2> ..." (decimal or 0x both ok)
//   例  "102 1"  → 0x66 环绕声虚拟器 开
// EN:    Example "102 1"  -> 0x66 surround virtualizer on
//        "102 0"  → 关
// EN:        "102 0"  -> off
// 实现：走原厂 EffectContext::setParam(paramId=4, count=字节数, values)：
// EN: Implementation: via stock EffectContext::setParam(paramId=4, count=byte count, values):
//   values[0] 当 DsParamId，其余字节塞进 hidl_vec 交给**进程内 IDms::setParam**，
// EN:    values[0] as DsParamId, the rest of the bytes packed into a hidl_vec handed to the **in-process IDms::setParam**,
//   由原厂 DMS 算出整套虚拟器参数再回推引擎 —— 这条通道 4CC 命名空间里根本没有
// EN:    the stock DMS computes the whole virtualizer parameter set and pushes it back to the engine — this channel simply does not exist in the 4CC namespace
//   （S54 结论：SV 只能经 DMS，不能经 4CC）。
// EN:    (S54 conclusion: SV can only go through DMS, not 4CC).
// 换实例时也要重放一次：DMS 是进程级，状态一般还在，但重放无害且能纠正偏差。
// EN: Replay it once when the instance changes: DMS is process-level, the state is usually still there, but replaying is harmless and corrects drift.
// S107（P1-a）：tuning 必须先被原厂异步消费，才允许写 DsParam（CALLGRAPH §9.10 / §9.6 闸门③）
// EN: S107 (P1-a): tuning must first be consumed asynchronously by the stock lib before writing DsParam (CALLGRAPH section 9.10 / 9.6 gate c)
static bool gTuningApplied = false;
static long long gTuningAtMs = 0;
static long long nowMs() {
    struct timespec ts; clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}


// ===== P3 前置：选 tuning device（原厂唯一正路，见 CALLGRAPH.md §9.14）=====
// EN: ===== P3 prerequisite: select the tuning device (the only stock-approved way, see CALLGRAPH.md section 9.14) =====
// 文件：/data/vendor/dolby/ds_tuning.txt，内容一行 "<port> <name>"
// EN: File: /data/vendor/dolby/ds_tuning.txt, one line "<port> <name>"
//   port: 0=internal_speaker(扬声器) 1=hdmi 2=miracast 3=headphone_port(耳机) 4=bluetooth 5=usb 6=other
// EN:    port: 0=internal_speaker 1=hdmi 2=miracast 3=headphone_port 4=bluetooth 5=usb 6=other
//   name: Speaker_portrait / Speaker_landscape / Headphone（来自 dax-default.xml，≤23 字节）
// EN:    name: Speaker_portrait / Speaker_landscape / Headphone (from dax-default.xml, <=23 bytes)
// 走原厂 EffectContext::setParam(paramId=4, count, buf)：buf[0]=port，其后是 name 字节；
// EN: Via stock EffectContext::setParam(paramId=4, count, buf): buf[0]=port, followed by the name bytes;
//   → IDms::setSelectedTuningDevice(port, hidl_vec{name}) → EventHandler 异步消费（cmd=0x65737474）
// EN:    -> IDms::setSelectedTuningDevice(port, hidl_vec{name}) -> EventHandler consumes asynchronously (cmd=0x65737474)
// 注意：这是**异步**的，写完要等它被处理（本日志出现后 ~1s），之后才能写 DsParam。
// EN: Note: this is **asynchronous**, after writing you must wait for it to be processed (~1s after this log line), only then write DsParam.
// S104：Port → AUDIO_DEVICE_OUT_* 位掩码
// EN: S104: Port -> AUDIO_DEVICE_OUT_* bitmask
// 依据（EffectContext::setDevice @0xab4fc 反汇编）：入参是 AUDIO_DEVICE_OUT_* 位掩码，
// EN: Basis (EffectContext::setDevice @0xab4fc disassembly): the argument is the AUDIO_DEVICE_OUT_* bitmask,
// 库内部用 6 组 tst 映射成 Dolby 内部枚举（0x2/0x8/0x80/0x400/0x4000/0x8000）后再转给
// EN: the lib uses 6 groups of tst to map it to Dolby internal enums (0x2/0x8/0x80/0x400/0x4000/0x8000) then forwards to
// EffectDap::setDevice 与 IDms::setActiveDevice。所以我们只需传**真实设备掩码**，映射交给原厂。
// EN: EffectDap::setDevice and IDms::setActiveDevice. So we only pass the **real device mask**, the mapping is the stock lib's job.
static unsigned portToDeviceMask(int port) {
    switch (port) {
        case 0:  return 0x2u;      // AUDIO_DEVICE_OUT_SPEAKER
        case 1:  return 0x400u;    // AUDIO_DEVICE_OUT_HDMI
        case 2:  return 0x8000u;   // AUDIO_DEVICE_OUT_REMOTE_SUBMIX（miracast 归此类数字输出）
        // EN: AUDIO_DEVICE_OUT_REMOTE_SUBMIX (miracast falls into this digital output class)
        case 3:  return 0x8u;      // AUDIO_DEVICE_OUT_WIRED_HEADPHONE
        case 4:  return 0x80u;     // AUDIO_DEVICE_OUT_BLUETOOTH_A2DP
        case 5:  return 0x4000u;   // AUDIO_DEVICE_OUT_USB_DEVICE
        default: return 0x2u;
    }
}

// ===== P2（S110）：rotation 的真实作用是「横屏 270° 时交换左右声道」=====
// EN: ===== P2 (S110): the real effect of rotation is "swap L/R at landscape 270 degrees" =====
// 证据链（全部机器级，见 docs/KNOWN_ISSUES.md 与 docs/TECHNICAL.md）：
// EN: Evidence chain (all machine-level, see docs/KNOWN_ISSUES.md and docs/TECHNICAL.md):
//   ① 原厂 DolbyUI 的 RotationHelper.publishRotation 先把 Surface 枚举换算成**角度**
// EN:    a) the stock DolbyUI RotationHelper.publishRotation first converts the Surface enum to an **angle**
//      0/90/180/270 再回调；DolbyProvider.update(/6/rotation/N) 里调
// EN:       0/90/180/270 then calls back; DolbyProvider.update(/6/rotation/N) calls
//        mDolbyAudio.setRotationParam(0x0E000000, N)
//   ② DolbyAudioEffect.setRotationParam：12 字节 buf = [paramId, 1, N]，
// EN:    b) DolbyAudioEffect.setRotationParam: 12-byte buf = [paramId, 1, N],
//      走 AudioEffect.setParameter(5=SET_PARAM, buf)
// EN:       goes AudioEffect.setParameter(5=SET_PARAM, buf)
//   ③ libswdap 的 EffectContext::checkRotation(buf)：
// EN:    c) libswdap's EffectContext::checkRotation(buf):
//        if (buf[0] == 0x0E000000) { vptr[0x80]->setRotation(buf[8]); return 1; }
//   ④ EffectDap::setRotation(int a) 整个函数只有一条 `str w1,[x0,#0xE4]` —— 只存角度
// EN:    d) EffectDap::setRotation(int a) is a single `str w1,[x0,#0xE4]` — it only stores the angle
//   ⑤ EffectDap::swaplr(buf,len)：若 ([x0+0xE4]==0x10E(270°) && 双声道) 则交换 L/R
// EN:    e) EffectDap::swaplr(buf,len): if ([x0+0xE4]==0x10E(270 degrees) && stereo) swap L/R
// 结论：我们一直没下发 rotation → +0xE4 恒为 0 → **横屏（270°）视频左右声道是反的**。
// EN: Conclusion: we never sent rotation -> +0xE4 always 0 -> **landscape (270 degrees) video L/R channels were swapped**.
// 这与「选 tuning 名」无关；此前把 /6/rotation 当成 tuning 来源是误解，已纠正。
// EN: This is unrelated to "choosing a tuning name"; treating /6/rotation as the tuning source earlier was a misunderstanding, corrected.
// 下发方式：直接用导出的 EffectDap::setRotation(int)，与 checkRotation 内部 vtable+0x80
// EN: How to send: call the exported EffectDap::setRotation(int) directly, same implementation as the vtable+0x80 inside checkRotation
// 是同一实现，不必伪造 [paramId,1,N] 12 字节 buf 去打 ParserBuffer（少一层 ABI 风险）。
// EN: so no need to fake the [paramId,1,N] 12-byte buf to hit ParserBuffer (one less ABI risk layer).
typedef void (*SetRotationFn)(void*, int);
static SetRotationFn gSetRotation = nullptr;

// handle: ArmLocked 返回的 effect_interface 句柄；(char*)handle+8 处是 EffectContext，
// EN: handle: the effect_interface handle returned by ArmLocked; at (char*)handle+8 is EffectContext,
//         *(void**)(handle+8) 才是 EffectDap*。angle 为角度 0/90/180/270（不是 Surface 枚举）。
// EN:         *(void**)(handle+8) is the EffectDap*. angle is the angle 0/90/180/270 (not the Surface enum).
static void applyRotationTo(void* handle, int angle) {
    if (!handle) return;
    void* effectDap = *(void**)((char*)handle + 8);
    if (!effectDap) return;
    if (!gSetRotation) {
        void* h = openEngineLib();
        if (h) gSetRotation = (SetRotationFn)dlsym(h, "_ZN5dolby9EffectDap11setRotationEi");
        if (!gSetRotation) { ALOGW("%s: setRotation 符号缺失", kTag); return; }
    }
    gSetRotation(effectDap, angle);
    ALOGI("%s: rotation=%d° 已下发（270° 时引擎交换 L/R）", kTag, angle);
}
// 读 /data/vendor/dolby/ds_rotation.txt（内容 0/90/180/270，由 root poller 从框架方向写）
// EN: Read /data/vendor/dolby/ds_rotation.txt (content 0/90/180/270, written by the root poller from the framework orientation)
// 文件不存在时不动作（引擎 +0xE4 保持 0，即不交换 L/R）。
// EN: When the file does not exist do nothing (engine +0xE4 stays 0, i.e. no L/R swap).
void DolbyDapAidl::checkRotationFile() {
    static int lastAngle = -1;
    // S240：ds_rotation.txt -> vendor.audio.dolby.cfg.rotation
    // EN: S240: ds_rotation.txt -> vendor.audio.dolby.cfg.rotation
    char line[16] = {0};
    if (cfgText("vendor.audio.dolby.cfg.rotation", line, (int)sizeof(line)) <= 0) return;
    int a = (int)strtol(line, nullptr, 10);
    // 只接受角度；若误写成 1/2/3（Surface 枚举）要拒绝，否则语义全错
    // EN: Accept angles only; if mistakenly written as 1/2/3 (Surface enum) reject it, otherwise the semantics are all wrong
    if (a != 0 && a != 90 && a != 180 && a != 270) {
        static bool warned = false;
        if (!warned) {
            ALOGW("%s: ds_rotation.txt 值 %d 非法（要求角度 0/90/180/270，不是 0/1/2/3）", kTag, a);
            warned = true;
        }
        return;
    }
    if (a == lastAngle) return;
    if (!mDolbyEffect) return;      // 实例未就绪不记账（同 S103 修正原则）
    // EN: instance not ready, do not record (same correction principle as S103)
    applyRotationTo(mDolbyEffect, a);
    lastAngle = a;
}


// ===== P3 落地：数据驱动（写 profile_endpoints → 原厂 reload → 重连推送）=====
// EN: ===== P3 landed: data driven (write profile_endpoints -> stock reload -> reconnect push) =====
// 文件：/data/vendor/dolby/ds_db.txt，一行 "<profile_id> <列名> <值> [endpoint]"
// EN: File: /data/vendor/dolby/ds_db.txt, one line "<profile_id> <column> <value> [endpoint]"
//   "2 virtualizer_enable 1"                 → 扬声器（默认 internal_speaker）
// EN:    "2 virtualizer_enable 1"                 -> speaker (default internal_speaker)
//   "2 virtualizer_enable 1 headphone_port"  → 耳机
// EN:    "2 virtualizer_enable 1 headphone_port"  -> headphone
//   "2 dialog_enhancer_enable 1"             → 对白增强
// EN:    "2 dialog_enhancer_enable 1"             -> dialog enhancer
// 依据（audit/CALLGRAPH.md §11）：profile_endpoints 表有 virtualizer_enable/dialog_enhancer_enable/
// EN: Basis (audit/CALLGRAPH.md section 11): profile_endpoints has virtualizer_enable/dialog_enhancer_enable/
//   volume_leveler_enable/surround_boost … 全部 TEXT 列；endpoint 取值 internal_speaker|headphone_port|…
// EN:    volume_leveler_enable/surround_boost ... all TEXT columns; endpoint values internal_speaker|headphone_port|...
// 执行：模块自带 libsqlite.so 写库（DMS 已加载）→ DsContext::reloadAllProfile() → connectDolbyService()
// EN: Execution: the module's bundled libsqlite.so writes the DB (DMS already loaded) -> DsContext::reloadAllProfile() -> connectDolbyService()
typedef int (*SqlOpenFn)(const char*, void**);
typedef int (*SqlExecFn)(void*, const char*, void*, void*, char**);
typedef int (*SqlCloseFn)(void*);
static SqlOpenFn  gSqlOpen = nullptr;
static SqlExecFn  gSqlExec = nullptr;
static SqlCloseFn gSqlClose = nullptr;
static void (*gReloadAll)(void*) = nullptr;

// 诊断：dump ParameterValues(std::map<Parameter, vector<int>>) 的 key 数量与是否含 39/40/62
// EN: Diagnostics: dump ParameterValues(std::map<Parameter, vector<int>>) key count and whether 39/40/62 are present
// 节点布局（实测）：left@+0, right@+8, parent@+0x10, key@+0x20
// EN: Node layout (measured): left@+0, right@+8, parent@+0x10, key@+0x20
static void dumpPvKeys(void* pv, const char* tag, int* outHas62) {
    if (outHas62) *outHas62 = 0;
    if (!pv) { ALOGW("%s: PV=null", tag); return; }
    void* root = *(void**)((char*)pv + 0x20);
    if (!root) { ALOGI("%s: PV 空表", tag); return; }
    void* stack[64];
    int sp = 0, n = 0, has62 = 0, has39 = 0, has40 = 0;
    void* cur = root;
    while ((cur || sp > 0) && n < 64) {
        while (cur && sp < 64) { stack[sp++] = cur; cur = *(void**)((char*)cur + 0x0); }
        if (sp <= 0) break;
        cur = stack[--sp];
        int key = *(int*)((char*)cur + 0x20);
        if (key == 62) has62 = 1;
        if (key == 39) has39 = 1;
        if (key == 40) has40 = 1;
        n++;
        cur = *(void**)((char*)cur + 0x8);
    }
    if (outHas62) *outHas62 = has62;
    ALOGI("%s: PV keys n=%d has39=%d has40=%d has62=%d", tag, n, has39, has40, has62);
}

// 对 DapController 的 translator map 里每个 ParameterTranslator 调 setSource(ep, endpoint, false)
// EN: For every ParameterTranslator in DapController's translator map call setSource(ep, endpoint, false)
// map 的 value 就是 ParameterTranslator*（sendParameters 实证：ldr x21,[node,#0x28]; mov x0,x21; bl translatePending）
// EN: The map value is the ParameterTranslator* (sendParameters proof: ldr x21,[node,#0x28]; mov x0,x21; bl translatePending)


// ===== 关键修复：建立 DapController 的 translator 集合 =====
// EN: ===== key fix: build DapController's translator set =====
// 实测：DapController+0x10（map<AndroidDevice, ParameterTranslator*>）是空的，
// EN: Measured: DapController+0x10 (map<AndroidDevice, ParameterTranslator*>) is empty,
// 而 sendParameters → translatePending 是遍历这个 map 的 → 空表就一条参数都产不出来。
// EN: and sendParameters -> translatePending iterates this map -> an empty map produces not one parameter.
// 唯一入口：DapController::setDapEffect(DapEffect&, DsContext&)（内部调 translateAll 建立 translator）。
// EN: The only entry: DapController::setDapEffect(DapEffect&, DsContext&) (internally calls translateAll to build the translators).
// 我们的 in-process DMS 从未调用过它 —— 这就是 DE/VL/SV 全部"rc=0 但 0 条"的根因。
// EN: Our in-process DMS never called it — this is the root cause of DE/VL/SV all showing "rc=0 but 0 entries".
// 指针：DsManager+0x08=DapController, +0x10=DsContext, +0x18=ParameterAdapter, +0x20=DapEffect
// EN: Pointers: DsManager+0x08=DapController, +0x10=DsContext, +0x18=ParameterAdapter, +0x20=DapEffect

// ===== P1-b：把框架下发的设备/音频模式落到引擎（必须在 threadLoop，不在 binder 线程）=====
// EN: ===== P1-b: land the framework-sent device/audio mode onto the engine (must be in threadLoop, not the binder thread) =====
// 为什么要挪线程：EffectContext::setDevice @0xab4fc 里会调 connectDolbyService → 走 HIDL/binder
// EN: Why move threads: EffectContext::setDevice @0xab4fc calls connectDolbyService -> goes HIDL/binder
// 与 DMS 交互并可能阻塞；在 binder 线程里做会拖住 AudioFlinger 的 setParameter 调用。
// EN: interacts with DMS and may block; doing it in the binder thread would hold up AudioFlinger's setParameter call.
// 顺序依据 CALLGRAPH §9.10：设备真相到位后由 checkDsTuningFile 走原厂选 tuning，
// EN: Order per CALLGRAPH section 9.10: once the device truth arrives, checkDsTuningFile picks the tuning via the stock path,
// 因此这里只下发 setDevice/setAudioMode，不自己碰 tuning / 参数。
// EN: so here only send setDevice/setAudioMode, do not touch tuning / parameters ourselves.
// ===== S112（P2-2）：/6/restart_dolby —— 原厂 restartDolbyInstance() 的等价实现 =====
// EN: ===== S112 (P2-2): /6/restart_dolby — equivalent implementation of stock restartDolbyInstance() =====
// 原厂依据（daxService.apk 反汇编，见 audit/P2_ENDPOINTS_ORIGINAL.md §3.1）：
// EN: Stock basis (daxService.apk disassembly, see audit/P2_ENDPOINTS_ORIGINAL.md section 3.1):
//   DolbyProvider.update() 分支 code=10004 @0x03c
// EN:    DolbyProvider.update() branch code=10004 @0x03c
//     → Log.d "update() restart Dolby's instance"
//     → restartDolbyInstance()@0x027308（PRIVATE DECLARED_SYNCHRONIZED）
// EN:      -> restartDolbyInstance()@0x027308 (PRIVATE DECLARED_SYNCHRONIZED)
//         monitor-enter
//         mDolbyAudio.release()                      ; 丢弃旧实例
// EN:          mDolbyAudio.release()                      ; drop the old instance
//         new DolbyAudioEffect(0, 0)                 ; 0x027360 invoke-direct <init>(v1=0, v1=0)
//         iput-object mDolbyAudio
//         monitor-exit
// 也就是说原厂做的是「丢弃 Java 侧 effect 实例 + 用 (0,0) 重建」——纯粹的对象重建，
// EN: In other words stock does "drop the Java-side effect instance + rebuild with (0,0)" — pure object rebuild,
// 不写库、不改 profile、不发 notifyChange。
// EN: does not write the DB, does not change profile, sends no notifyChange.
//
// 我们这边的等价物：
// EN: Our equivalent here:
//   我们没有 Java 侧 DolbyAudioEffect，引擎实例的宿主是 EffectContext 本身。
// EN:    we have no Java-side DolbyAudioEffect, the engine instance's host is EffectContext itself.
//   引擎侧对应「重新取 IDms 服务并重建回调」的唯一原厂入口就是
// EN:    The only stock entry on the engine side for "get the IDms service again and rebuild the callbacks" is
//   EffectContext::connectDolbyService()@0xa9600（libswdap.so），其实现为：
// EN:    EffectContext::connectDolbyService()@0xa9600 (libswdap.so), implemented as:
//     a962c: ldr x8,[x20,#136]!   ; this+0x88 已连接？
// EN:      a962c: ldr x8,[x20,#136]!   ; this+0x88 already connected?
//     a9668: bl IDms::tryGetService("default", false)   ; 串 "default"（0x0e+"defa"+"ult"）
// EN:      a9668: bl IDms::tryGetService("default", false)   ; string "default" (0x0e+"defa"+"ult")
//     a96a0~: 给 this+0x00 赋新 sp<IDms>，重建 EffectDapCallbacks
// EN:      a96a0~: assign a new sp<IDms> to this+0x00, rebuild EffectDapCallbacks
//   即「重新拿服务 + 重建回调」= 原厂实例重建在本层的投影。
// EN:    i.e. "get the service again + rebuild callbacks" = the projection of stock instance rebuild at this layer.
//   该符号在 S62/S63 已实证可用（切模式后 DMS 会整套重推参数）。
// EN:    This symbol is proven usable in S62/S63 (after a mode switch DMS re-pushes the whole parameter set).
//
// 触发方式与其它通道一致：poller 写 /data/vendor/dolby/ds_restart.txt，本函数按内容哈希去重。
// EN: Triggered like the other channels: the poller writes /data/vendor/dolby/ds_restart.txt, this function dedups by content hash.
void DolbyDapAidl::checkRestartFile() {
    // 原厂在 effect 首次 process() 里自行 connectDolbyService()，
    // EN: The stock lib calls connectDolbyService() itself in the effect's first process(),
    // 旧的「手动重连 DMS」通道已随 dmhook 一起移除，这里保留空实现。
    // EN: the old "manually reconnect DMS" channel was removed together with dmhook, an empty implementation is kept here.
}



// S208 P1-step4b：把 dmsd 回调登记的"脏参数"落到引擎。
// EN: S208 P1-step4b: land the "dirty parameters" registered by the dmsd callback onto the engine.
// 设计要点（血的教训）：
// EN: Design points (lessons written in blood):
//   * 回调线程（binder）只登记，绝不碰引擎 —— 避免 binder 线程被音频侧锁住
// EN:    * the callback thread (binder) only registers, never touches the engine — avoids the binder thread being blocked by the audio-side lock
//   * 落地放在 threadLoop（音频线程）里做，每周期最多处理一小批
// EN:    * landing is done in threadLoop (audio thread), a small batch per cycle at most
//   * 值从 dmsd 回读（getDapParam）后再写引擎，保证"单一真相源"= dmsd
// EN:    * the value is read back from dmsd (getDapParam) before writing the engine, ensuring the "single source of truth" = dmsd
//   * 双写阶段：原厂调用仍在 trampoline 里执行，这里只做比对/落地，不改变结果
// EN:    * dual-write phase: the stock call still runs in the trampoline, here only compare/land, does not change the result

void DolbyDapAidl::applyFwParams() {
    if (!mDolbyEffect) return;
    void* ctx = (char*)mDolbyEffect + 8;
    // ===== S231 探针：dump 进程内 DapParamStore（只读，确认 B2 可行性）=====
    // EN: ===== S231 probe: dump the in-process DapParamStore (read only, to confirm B2 feasibility) =====
    unsigned dm = gPendDevMask.exchange(0);
    if (dm != 0) {
        if (gSetDev) {   /* the reviewer P0：恢复 */
        /* EN: the reviewer P0: restored */
            gSetDev(ctx, dm);
            gCurDevMask.store(dm);
            ALOGI("%s: ★ 框架设备已下发 setDevice(0x%x)", kTag, dm);
        }
    }
    int am = gPendAudioMode.exchange(-1);
    if (am != -1 && gSetAudioMode) {
        int rc = gSetAudioMode(ctx, am);
        ALOGI("%s: 框架 audio_mode=%d 已下发 rc=%d", kTag, am, rc);
    }
}

void DolbyDapAidl::threadLoop() {
    static int dbg = 0;
    int tick = 0;
    while (mRunning) {
        applyFwParams();
        doProcess();
        if (dbg < 2) { ALOGI("%s: threadLoop tick", kTag); dbg++; }
        // 每 ~1 秒检查一次模式文件（usleep 2ms × 500）
        // EN: Check the mode file about 1 second (usleep 2ms x 500)
        if (++tick >= 500) { // S107（P1-a）：顺序必须是 tuning 先于 DsParam —— 依据 CALLGRAPH §9.10：
        // EN: S107 (P1-a): tuning must come before DsParam — per CALLGRAPH section 9.10:
            // 1) setSelectedTuningDevice → 2) 等 EventHandler 异步消费 → 3) 才能写 DsParam，
            // EN: 1) setSelectedTuningDevice -> 2) wait for EventHandler async consume -> 3) only then write DsParam,
            //    否则 Tuning::getEndpoint() 闸门不成立、notify 不触发（§9.6 闸门③）。
            // EN:     otherwise the Tuning::getEndpoint() gate does not hold and notify does not fire (section 9.6 gate item).
            // 原来 checkDsParamFile 排在 checkDsTuningFile 前面，与证据顺序相反。
            // EN: Previously checkDsParamFile came before checkDsTuningFile, the reverse of the evidence order.
            // 只保留与引擎本身相关的三件事；DMS 的 tuning/DB/params 轮询全部移除
            // EN: Only three things related to the engine itself are kept; DMS tuning/DB/params polling all removed
            checkEnableFlag(); checkRotationFile(); checkRestartFile(); }
        usleep(2000);
    }
    ALOGI("%s: threadLoop end", kTag);
}

// ============================================================================
// S214：DAP 每实例处理状态（从 doProcess 的函数内 static 提出来）
// EN: S214: DAP per-instance processing state (moved out of doProcess's function-local static)
//
// 为什么必须提出来（真机 tombstone_26 / pid 6000 tid 6006 取证）：
// EN: Why it had to be moved out (real device tombstone_26 / pid 6000 tid 6006 evidence):
//   函数内 `static std::map<const void*, FState> sStates;` 需要线程安全初始化，
// EN:    the function-local `static std::map<const void*, FState> sStates;` needs thread-safe init,
//   编译器生成 __cxa_guard_acquire / __cxa_guard_release 调用（都走 PLT）。
// EN:    the compiler generates __cxa_guard_acquire / __cxa_guard_release calls (both via PLT).
//   真机现场：pc == lr == 0x108ee0（= 本 .so 的 .plt 起始，**没有加 load bias**），
// EN:    On the device: pc == lr == 0x108ee0 (= the .plt start of this .so, **no load bias added**),
//   x17 == 0x108ee0，esr=0x82000005「Instruction Abort / execute non-executable memory」。
// EN:    x17 == 0x108ee0, esr=0x82000005 "Instruction Abort / execute non-executable memory".
//   → br x17 跳到了未重定位的链接期地址，HAL 进程当场 SIGSEGV。
// EN:    -> br x17 jumped to an unrelocated link-time address, the HAL process died with SIGSEGV on the spot.
//   改为文件作用域对象后，初始化发生在 .init_array（加载期一次），
// EN:    After moving to a file-scope object, initialisation happens in .init_array (once at load),
//   音频热路径上再也没有 __cxa_guard_* 调用，也就不存在未解析 PLT 槽的问题。
// EN:    the audio hot path has no __cxa_guard_* call any more, so there is no unresolved PLT slot either.
// ============================================================================
struct DapFState {
    std::vector<int16_t> in, out, bin, bout;
    int rcLast = 99, dbg = 0, under = 0;
    long long cyc = 0, blocks = 0;
    // S164：峰值表（int16 满量程 32767）。用户用 6000~7000 这档判断"够不够响"
    // EN: S164: peak table (int16 full scale 32767). The user uses the 6000~7000 range to judge "loud enough"
    int pkIn = 0, pkOut = 0;
    // S298b: RMS (loudness proxy) — logging only, no DSP behaviour change
    double sqIn = 0.0, sqOut = 0.0;
    long long nIn = 0, nOut = 0;
};
static std::mutex gDapStateMtx;
static std::map<const void*, DapFState> gDapStates;

void DolbyDapAidl::doProcess() {
    if (!mInputMQ || !mOutputMQ) return;
    // 防丢唤醒：如果上一条 Status 还没被框架取走，就持续补唤醒一次。
    // EN: Lost-wakeup prevention: if the previous Status has not been taken by the framework yet, keep waking once more.
    // （我们的处理和框架的等待是竞态的：Status 可能在框架进入 futex 等待之前就写好，
    // EN: (Our processing and the framework's waiting race: the Status may be written before the framework enters the futex wait,
    //  那一次 wake 就丢了，框架会一直等下去 → 整条链静音。）
    // EN:  that one wake is lost, the framework waits forever -> the whole chain goes silent.)
    if (mStatusEf && mStatusMQ && mStatusMQ->availableToWrite() == 0) {
        ((android::hardware::EventFlag*)mStatusEf)->wake(kFutexSignalBit);
    }
    size_t avail = mInputMQ->availableToRead();
    if (avail == 0) {
        // 排障用：如果 1 秒以上拿不到数据，说明 AudioFlinger 那边没在写（协议/回执问题），
        // EN: Diagnostics: if no data for 1 second or more, AudioFlinger is not writing (protocol/reply problem),
        // 而不是我们卡住了。每 5 秒最多打一条。
        // EN: not that we are stuck. At most one line every 5 seconds.
        static long long lastLog = 0;
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        long long nowMs = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
        if (gLastDataMs == 0) gLastDataMs = nowMs;
        if (nowMs - gLastDataMs > 1000 && nowMs - lastLog > 5000) {
            ALOGW("%s: 1 秒以上没有输入数据 state=%d cyc=%lld blk=%lld broken=%d",
                  kTag, (int)mState, (long long)gCycles, (long long)gBlocks, (int)gDspBroken);
            lastLog = nowMs;
        }
        return;
    }

    // 关键：每次只处理“一个 AudioFlinger 周期”的样本数，并且回执必须和框架写进来的数量
    // EN: Key: process only "one AudioFlinger cycle" of samples each time, and the reply must exactly equal what the framework wrote
    // 完全一致（EffectHalAidl 会校验 fmqConsumed == 写入样本数，不一致就判整条链失败）。
    // EN: (EffectHalAidl checks fmqConsumed == written sample count, mismatch fails the whole chain).
    // 所以不能按声道取整、也不能一次多读几个周期。
    // EN: So no rounding by channel, and no reading several cycles at once.
    // ★ S250（关键修复）：读多少必须能写多少。
    // EN: * S250 (key fix): you must be able to write as much as you read.
    //   旧代码只按输入侧 avail 取数，输出 MQ 满时 write() 会失败 →
    // EN:    old code read by input avail only, write() fails when the output MQ is full ->
    //   框架校验 fmqConsumed != 写入样本数 → 判定整条效果链失败 → **整路静音**。
    // EN:    framework check fmqConsumed != written samples -> whole effect chain failed -> **whole path silent**.
    //   这正是 2026-11-22 "MX 播录音完全没声" 的嫌疑根因。
    // EN:    This is exactly the suspected root cause of 2026-11-22 "MX plays recordings with no sound at all".
    size_t canWrite = mOutputMQ->availableToWrite();
    {
        // S301（根因修复，C13 取证）：输出侧满了。正常情况下框架会很快取走；
        // EN: S301 (root cause fix, C13 evidence): the output side is full. Normally the framework takes it quickly;
        // 若持续 >500ms 没人取，说明框架已判本链失败、不会再读（残留输出），
        // EN: if nobody takes it for >500ms, the framework has already failed this chain and will not read (leftover output),
        // 继续静默 return 会永远卡死 → 丢弃残留输出让链路恢复，并打一条 WARN。
        // EN: silently returning forever hangs -> drop the leftover output to let the chain recover, and log one WARN.
        static long long fullSinceMs = 0;
        static long long lastDrainLog = 0;
        if (canWrite == 0) {
            struct timespec ts2;
            clock_gettime(CLOCK_MONOTONIC, &ts2);
            long long nowMs2 = (long long)ts2.tv_sec * 1000 + ts2.tv_nsec / 1000000;
            if (fullSinceMs == 0) fullSinceMs = nowMs2;
            if (nowMs2 - fullSinceMs > 500) {
                size_t d = mOutputMQ->availableToRead();
                if (d > 0) {
                    std::vector<float> drop(d);
                    mOutputMQ->read(drop.data(), d);
                }
                if (nowMs2 - lastDrainLog > 2000) {
                    ALOGW("%s: S301 输出队列 >500ms 无人取走，丢弃残留 %zu 样本自愈 (inAvail=%zu inCfg=%zu)",
                          kTag, d, avail, mInputSamples);
                    lastDrainLog = nowMs2;
                }
                fullSinceMs = 0;
            }
            return;                                 // 输出侧满了：本周期不读，等框架取走
            // EN: output side full: do not read this cycle, wait for the framework to take it
        }
        fullSinceMs = 0;
    }
    size_t need = avail;
    // S301（根因修复）：不再按 open() 时的 frameCount 截断。
    // EN: S301 (root cause fix): no longer truncate by the frameCount at open().
    // 空闲时创建的实例按当时线程的 960 帧(1920 样本)开，播放时效果链迁到 1920 帧(3840 样本)的
    // EN: An instance created while idle opens with the then thread's 960 frames (1920 samples); at playback the effect chain migrates to a 1920 frames (3840 samples)
    // 线程，框架一次写 3840 样本；旧代码只读 1920 并回 fmqConsumed=1920 ≠ 3840 →
    // EN: thread, the framework writes 3840 samples at once; old code read only 1920 and replied fmqConsumed=1920 != 3840 ->
    // 框架判整链失败不再取输出 → 输出队列被塞满 → 永久卡死（需要 wedge 看门狗重建）。
    // EN: framework fails the whole chain and stops taking output -> output queue fills up -> permanently stuck (needs the wedge watchdog to rebuild).
    // 一个周期读多少 = 框架这一周期写了多少（avail）。回执必须与之相等。
    // EN: How much to read in one cycle = how much the framework wrote in this cycle (avail). The reply must equal it.
    if (avail != mInputSamples) {
        static int sizeLog = 0;
        if (sizeLog < 8) {
            ALOGI("%s: S301 框架周期 %zu 样本 ≠ open 配置 %zu，按框架实际周期处理", kTag, avail, mInputSamples);
            sizeLog++;
        }
    }
    if (need > canWrite) need = canWrite;
    if (need == 0) return;
    {
        static int dbgW = 0;
        if (dbgW < 5 || (gCycles % 500) == 0) {
            ALOGI("%s: S250 水位 avail=%zu canWrite=%zu need=%zu n_max=%zu", kTag, avail, canWrite, need, mInputSamples);
            dbgW++;
        }
    }
    if (need > mWorkF.size()) {
        mWorkF.resize(need); mWorkS.resize(need); mWorkOutS.resize(need);
    }
    size_t n = need;
    if (!mInputMQ->read(mWorkF.data(), n) || n == 0) return;
    {
        struct timespec ts;
        clock_gettime(CLOCK_MONOTONIC, &ts);
        gLastDataMs = (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
    }

    static int dbg = 0;
    if (dbg < 2) { ALOGI("%s: read %zu samples (need=%zu) dsp=%d", kTag, n, need, (int)gDspOn); dbg++; }

    if (!mBypass && gDspOn && mDolbyEffect && gProc && !gDspBroken) {
        // Dolby DAP 只接受 256 帧整块，AF 每周期给 960/1920 帧 → 两级 FIFO。
        // EN: Dolby DAP only accepts whole 256-frame blocks, AF gives 960/1920 frames per cycle -> two-level FIFO.
        // 关键：每条混音链都是独立的效果实例，FIFO 必须按实例隔离
        // EN: Key: each mixer chain is an independent effect instance, the FIFO must be isolated per instance
        //（以前用 static，两个实例互相踩，输出就变成一堆补零）。
        // EN: (it used to be static, two instances stepped on each other and the output became a pile of zero padding).
        const size_t blk = (size_t)kDapBlock * (size_t)mChannels;
        // ★ S214：FState/sMapMtx/sStates 已提到文件作用域（见下方 dapFState / gDapStateMtx / gDapStates）。
        // EN: * S214: FState/sMapMtx/sStates moved to file scope (see dapFState / gDapStateMtx / gDapStates below).
        //   原因（真机 tombstone_26 取证）：函数内 static std::map 的线程安全初始化会调用
        // EN:    Reason (real device tombstone_26 evidence): thread-safe init of a function-local static std::map calls
        //   __cxa_guard_acquire/__cxa_guard_release（经 PLT）。该 PLT 槽在加载后未正确解析，
        // EN:    __cxa_guard_acquire/__cxa_guard_release (via PLT). That PLT slot was not resolved correctly after load,
        //   br x17 跳到**未加 load bias 的链接期地址**（0x108ee0 = 本 .so 的 .plt 起点），
        // EN:    br x17 jumped to a **link-time address without load bias** (0x108ee0 = the .plt start of this .so),
        //   触发 "Instruction Abort / trying to execute non-executable memory"，HAL 直接死。
        // EN:    triggering "Instruction Abort / trying to execute non-executable memory", the HAL died outright.
        //   改用文件作用域对象：初始化在 .init_array 阶段完成，热路径上完全没有 guard 调用。
        // EN:    Switched to a file-scope object: initialisation completes in .init_array, the hot path has no guard call at all.
        DapFState* sp = nullptr;
        {
            std::lock_guard<std::mutex> lk(gDapStateMtx);
            sp = &gDapStates[this];
        }
        DapFState& S = *sp;
        if (S.bin.size() != blk) { S.bin.assign(blk, 0); S.bout.assign(blk, 0); }

        for (size_t i = 0; i < n; i++) {
            float f = mWorkF[i];
            if (f > 1.0f) f = 1.0f; else if (f < -1.0f) f = -1.0f;
            mWorkS[i] = (int16_t)(f * 32767.0f);
            int a = mWorkS[i] < 0 ? -(int)mWorkS[i] : (int)mWorkS[i];
            if (a > S.pkIn) S.pkIn = a;
            S.sqIn += (double)mWorkS[i] * (double)mWorkS[i]; S.nIn++;
        }
        S.in.insert(S.in.end(), mWorkS.begin(), mWorkS.begin() + n);

        while (!gDspBroken && S.in.size() >= blk) {
            memcpy(S.bin.data(), S.in.data(), blk * sizeof(int16_t));
            int rc = -1;
            long usec = 0;
            bool done = runDolbyBlock(mDolbyEffect, S.bin.data(), S.bout.data(), blk, &rc, &usec);
            S.in.erase(S.in.begin(), S.in.begin() + blk);
            if (!done) {
                gDspFallback++;
                ALOGE("%s: !! Dolby 处理 150ms 未返回，永久降级为透传", kTag);
                S.out.insert(S.out.end(), S.bin.begin(), S.bin.end());
                break;
            }
            S.blocks++;
            if (rc != S.rcLast || S.dbg < 3 || usec > 50000) {
                ALOGI("%s: dolby proc rc=%d frames=%d usec=%ld", kTag, rc, kDapBlock, usec);
                S.rcLast = rc; S.dbg++;
            }
            if (rc == 0) S.out.insert(S.out.end(), S.bout.begin(), S.bout.end());
            else S.out.insert(S.out.end(), S.bin.begin(), S.bin.end());
        }

        size_t take = S.out.size() < n ? S.out.size() : n;
        for (size_t i = 0; i < take; i++) {
            mWorkF[i] = (float)S.out[i] / 32768.0f;
            int a = S.out[i] < 0 ? -(int)S.out[i] : (int)S.out[i];
            if (a > S.pkOut) S.pkOut = a;
            S.sqOut += (double)S.out[i] * (double)S.out[i]; S.nOut++;
        }
        // S163：首周期 DAP 还差一个 256 帧块，S.out 必然不足 n。
        // EN: S163: in the first cycle DAP is still one 256-frame block short, S.out necessarily has fewer than n.
        // 以前补 0 → 每段音频开头有 256 样本(≈2.7ms)的静音/断点，用户听感是"卡一下"。
        // EN: Previously padded with 0 -> 256 samples (about 2.7ms) of silence/stutter at the start of each audio segment, heard as a "hiccup".
        // 现在用本周期输入样本直通补上（同一时刻的同一声源，听不出接缝）。
        // EN: Now filled with the input samples of this cycle directly (same source at the same instant, no audible seam).
        // S209: 首块改为输出静音，不做"输入直通补齐"。
        // EN: S209: changed the first block to output silence, no more "input passthrough fill".
        // 实测：抖音切换视频会 close()+open()；旧做法把未经 DSP 的直通块
        // EN: Measured: Douyin video switching does close()+open(); the old way put the un-DSP'd passthrough block
        // 直接接到 DSP 处理块前面，两段波形不连续（DSP 有增益/滤波/延迟），
        // EN: right in front of the DSP-processed block, the two waveforms are discontinuous (DSP has gain/filter/delay),
        // 接缝处即用户听到的"不到 1 秒电流声"。静音补无跳变，代价仅 ~5.3ms 静音。
        // EN: at the seam the user hears the "under 1 second of electrical noise". Silence padding has no jump, cost only ~5.3ms silence.
        for (size_t i = take; i < n; i++) mWorkF[i] = 0.0f;
        if (take) S.out.erase(S.out.begin(), S.out.begin() + take);
        if (take < n && S.under < 3) {
            ALOGI("%s: fifo 首块预热 take=%zu need=%zu（S209 静音补齐，避免接缝爆音）", kTag, take, n);
            S.under++;
        }

        S.cyc++; gCycles++;
        // S159: 探针惰性重试（dssv 懒加载，open() 时可能还没就位）
        // EN: S159: probe lazy retry (dssv lazy-loads, may not be ready at open())
        // S209c：废止 looperprobe（S162 已修好 ALooper 忙等，探针不再需要；
        // EN: S209c: looperprobe deprecated (S162 fixed the ALooper busy wait, the probe is no longer needed;
        // 而它会在 IFactory::create 期间扫堆 → 实测 tombstone_24 SIGSEGV @ scanEventHandler）。
        // EN: and it scans the heap during IFactory::create -> measured tombstone_24 SIGSEGV @ scanEventHandler).
        // 保留文件但不再调用，避免扫堆风险。
        // EN: Keep the file but stop calling it, avoiding the heap scan risk.
        // S159: EventHandler 在 onFirstRef 里创建，install() 时还没有。
        // EN: S159: EventHandler is created in onFirstRef, not yet there at install().
        // 在心跳里补扫，找到就自锁。
        // EN: Scan again in the heartbeat, self-lock once found.
        // S209c: 同上，scanEventHandler 已停用（曾导致 SIGSEGV）
        // EN: S209c: same as above, scanEventHandler disabled (once caused SIGSEGV)
        // S284: 逐块采集（客观判据：同段输入逐块对齐）
        // EN: S284: per-block capture (objective criterion: block-aligned against the same input segment)
        if (cfgOn("vendor.audio.dolby.sw.dumpblk") && S.pkIn > 0) {
            static FILE* gBlkF = nullptr;
            static int gBlkFlush = 0;
            if (!gBlkF) gBlkF = fopen("/data/vendor/dolby/blk.csv", "a");
            if (gBlkF) {
                fprintf(gBlkF, "%lld,%d,%d\n", S.cyc, S.pkIn, S.pkOut);
                if (++gBlkFlush >= 20) { fflush(gBlkF); gBlkFlush = 0; }
            }
        }
        if (!cfgOn("vendor.audio.dolby.sw.nohb") && (S.cyc <= 8 || (S.cyc % 100) == 0 || gDspBroken)) {
            int rmsIn = S.nIn ? (int)__builtin_sqrt(S.sqIn / (double)S.nIn) : 0;
            int rmsOut = S.nOut ? (int)__builtin_sqrt(S.sqOut / (double)S.nOut) : 0;
            ALOGI("%s: hb id=%p cyc=%lld blk=%lld dsp=%d broken=%d fifoIn=%zu fifoOut=%zu n=%zu pkIn=%d pkOut=%d rmsIn=%d rmsOut=%d",
                  kTag, this, S.cyc, S.blocks, (int)gDspOn, (int)gDspBroken,
                  S.in.size(), S.out.size(), n, S.pkIn, S.pkOut, rmsIn, rmsOut);
            S.pkIn = 0; S.pkOut = 0;
            S.sqIn = 0.0; S.sqOut = 0.0; S.nIn = 0; S.nOut = 0;
        }
    }

    size_t w = need;
    // S107（P0-c）：write() 有返回值，失败时不能仍报 produced=need（否则框架认为已消费/已产出）
    // EN: S107 (P0-c): write() has a return value, on failure must not still report produced=need (otherwise the framework thinks consumed/produced)
    // S209b: close() 前把最后 ≤5ms 输出做线性淡出，消除硬切造成的轻微"滋"声。
    // EN: S209b: before close() linearly fade out the last <=5ms of output, removing the slight "sizzle" of a hard cut.
    // close() 置 gS209FadePending；worker 在这里检测并应用一次斜坡（不阻塞音频线程）。
    // EN: close() sets gS209FadePending; the worker detects it here and applies one ramp (does not block the audio thread).
    if (gS209FadePending.exchange(false)) {
        size_t fadeN = mSampleRate > 0 ? (size_t)(mSampleRate * 5 / 1000) : 240;
        if (fadeN > w) fadeN = w;
        for (size_t i = 0; i < fadeN; i++) {
            mWorkF[i] *= 1.0f - (float)i / (float)fadeN;
        }
        ALOGI("%s: S209b close 淡出 %zu 样本(≈5ms)", kTag, fadeN);
    }
    /* the reviewer 基线：输出侧统计（透传 vs DSP 都能量） */
    /* EN: the reviewer baseline: output-side statistics (passthrough vs DSP are both measurable) */
    {
        static long long oc=0, oPk=0, oSq=0, oN=0, iPk=0, iSq=0;
        for (size_t i2 = 0; i2 < w; i2++) {
            float f = mWorkF[i2];
            int a = (int)(f < 0 ? -f*32768.0f : f*32768.0f);
            if (a > (int)oPk) oPk = a;
            oSq += (long long)a*(long long)a; oN++;
            int sv = (int)mWorkS[i2];
            int b = sv < 0 ? -sv : sv;
            if (b > (int)iPk) iPk = b;
            iSq += (long long)sv*(long long)sv;
        }
        if (++oc >= 100) {
            int ro = oN?(int)__builtin_sqrt((double)oSq/(double)oN):0;
            int ri = oN?(int)__builtin_sqrt((double)iSq/(double)oN):0;
            ALOGI("%s: OUTSTAT dsp=%d n=%zu pkIn=%lld pkOut=%lld rmsIn=%d rmsOut=%d",
                  kTag, (int)gDspOn, w, iPk, oPk, ri, ro);
            oc=0; oPk=0; oSq=0; oN=0; iPk=0; iSq=0;
        }
    }
    bool wok = mOutputMQ->write(mWorkF.data(), w);
    if (!wok) {
        // S250：写失败 = 框架会判定链路失败 → 静音。必须显式报错并计数。
        // EN: S250: write failure = the framework will fail the chain -> silence. Must explicitly error and count.
        static long long wfail = 0;
        if (++wfail <= 5 || (wfail % 200) == 0) {
            ALOGE("%s: ★ outputMQ write 失败 w=%zu（累计 %lld 次）→ 框架可能判整链失败",
                  kTag, w, wfail);
        }
    }

    // AIDL 协议要求：每周期往 statusMQ 回一个 Status，告诉框架消费/生产了多少
    // EN: AIDL protocol requires: post one Status to statusMQ per cycle, telling the framework how much was consumed/produced
    // 注意：fmqConsumed 必须严格等于框架这一周期写进来的样本数，否则 EffectHalAidl 判定失败
    // EN: Note: fmqConsumed must strictly equal the sample count written by the framework this cycle, otherwise EffectHalAidl fails
    int replied = 0;
    if (mStatusMQ) {
        if (mStatusMQ->availableToWrite() > 0) {
            IEffect::Status st{};
            st.status = 0;
            st.fmqConsumed = (int32_t)need;
            st.fmqProduced = (int32_t)need;
            replied = mStatusMQ->write(&st, 1) ? 1 : 0;
            // 关键：必须显式唤醒状态队列的 EventFlag（kFutexSignal 位），
            // EN: Key: must explicitly wake the status queue's EventFlag (kFutexSignal bit),
            // 否则框架那边的 readBlocking() 永远等不到，整条链卡死（=用户听到静音）。
            // EN: otherwise the framework's readBlocking() never returns, the whole chain hangs (= the user hears silence).
            if (replied && mStatusEf) ((android::hardware::EventFlag*)mStatusEf)->wake(kFutexSignalBit);
        }
    }
    { static long long stDbg = 0;
      if (stDbg < 3) {
          ALOGI("%s: st cyc=%lld n=%zu consumed=%zu produced=%zu replied=%d", kTag,
                (long long)gCycles, n, need, need, replied);
          stDbg++;
      } }
    { static int d2 = 0; if (d2 < 3) { ALOGI("%s: cycle need=%zu written=%zu", kTag, need, w); d2++; } }
}

// ===== S396：xmlEffectFactory 调用契约核对 =====
// EN: ===== S396: xmlEffectFactory call contract check =====
// 反汇编依据（libaudioeffecthal.qti.so）：
// EN: Disassembly basis (libaudioeffecthal.qti.so):
//   Factory::loadEffectLibs -> createIdentityWithConfig -> openEffectLibrary
//     -> dlopen(<soundfx>/<library path>) -> getDlSyms_l 取 createEffect / destroyEffect / queryEffect
// EN:      -> dlopen(<soundfx>/<library path>) -> getDlSyms_l gets createEffect / destroyEffect / queryEffect
//   然后 createIdentityWithConfig 调用 queryEffectFunc(&uuid,&desc) 决定该 effect 是否进表。
// EN:    then createIdentityWithConfig calls queryEffectFunc(&uuid,&desc) to decide whether the effect goes into the table.
// 关键歧义：AOSP 的 xmlEffectFactory 允许 uuid==NULL 表示"本库全部 effect"（枚举语义）。
// EN: Key ambiguity: AOSP's xmlEffectFactory allows uuid==NULL meaning "all effects of this lib" (enumeration semantics).
// 旧实现把 uuid==NULL 直接判 EX_ILLEGAL_ARGUMENT(=-3) 拒绝 → 若 HAL 走枚举语义，
// EN: The old implementation rejected uuid==NULL directly with EX_ILLEGAL_ARGUMENT(=-3) -> if the HAL uses enumeration semantics,
// 则每次合法查询都返回 -3，effect 永远进不了 Factory 表，框架侧表现为
// EN: every legal query returns -3, the effect never enters the Factory table, on the framework side this shows as
//   EffectsFactoryHalAidl: UUID not found in HAL and proxy list
//   AudioFlinger: createEffect() error -2 from getEffectDescriptor
// 故：接受 uuid==NULL（枚举/建表阶段），同时把每次调用的实参打成日志留证。
// EN: So: accept uuid==NULL (enumeration/table-build phase), and log the arguments of every call as evidence.
// 注意：不改变"非空且不匹配"的拒绝语义，避免误认其它 effect。
// EN: Note: does not change the "non-empty and mismatched" reject semantics, to avoid mis-identifying other effects.
static void logUuidCall(const char* fn, const void* uuid) {
    if (!uuid) {
        ALOGI("%s: %s uuid=NULL（枚举/建表模式）-> 接受", kTag, fn);
        return;
    }
    const uint32_t* w = (const uint32_t*)uuid;
    ALOGI("%s: %s uuid=%08x-%04x-%04x-%04x", kTag, fn, w[0], w[1] & 0xffff,
          w[2] & 0xffff, w[3] & 0xffff);
}

extern "C" binder_exception_t createEffect(const AudioUuid* uuid, std::shared_ptr<IEffect>* inst) {
    if (!inst) return EX_ILLEGAL_ARGUMENT;
    logUuidCall("createEffect", uuid);
    if (uuid && *uuid != kDapUuid) return EX_ILLEGAL_ARGUMENT;
    ALOGI("%s: createEffect", kTag);
    *inst = ndk::SharedRefBase::make<DolbyDapAidl>();
    return EX_NONE;
}
extern "C" binder_exception_t destroyEffect(const std::shared_ptr<IEffect>& i) {
    (void)i; return EX_NONE;
}
extern "C" binder_exception_t queryEffect(const AudioUuid* uuid, Descriptor* d) {
    if (!d) return EX_ILLEGAL_ARGUMENT;
    logUuidCall("queryEffect", uuid);
    if (uuid && *uuid != kDapUuid) return EX_ILLEGAL_ARGUMENT;
    *d = kDescriptor;
    return EX_NONE;
}

// ---- 自实现 libutils 依赖，避免依赖 HAL 命名空间里的 libutils.so ----
// EN: ---- self-implemented libutils dependency, avoiding the HAL namespace's libutils.so ----
#include <time.h>
#include <cstdint>
namespace android {
int64_t elapsedRealtimeNano() {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (int64_t)ts.tv_sec * 1000000000LL + (int64_t)ts.tv_nsec;
}
int64_t elapsedRealtime() {
    return elapsedRealtimeNano() / 1000000LL;
}
}  // namespace android
