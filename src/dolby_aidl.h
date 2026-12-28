#pragma once

#include <atomic>
#include <memory>
#include <mutex>
#include <optional>
#include <thread>
#include <vector>

#include <aidl/android/hardware/audio/effect/BnEffect.h>
#include <aidl/android/hardware/audio/effect/IEffect.h>
#include <aidl/android/hardware/audio/effect/State.h>
#include <fmq/AidlMessageQueue.h>

#include "aidl/EffectTypes.h"

using aidl::android::hardware::audio::effect::BnEffect;
using aidl::android::hardware::audio::effect::CommandId;
using aidl::android::hardware::audio::effect::Descriptor;
using aidl::android::hardware::audio::effect::IEffect;
using aidl::android::hardware::audio::effect::Parameter;
using aidl::android::hardware::audio::effect::State;
using aidl::android::hardware::common::fmq::SynchronizedReadWrite;

class DolbyDapAidl : public BnEffect {
  public:
    ndk::ScopedAStatus open(const Parameter::Common& common,
                            const std::optional<Parameter::Specific>& specific,
                            IEffect::OpenEffectReturn* ret) override;
    ndk::ScopedAStatus close() override;
    ndk::ScopedAStatus getDescriptor(Descriptor* d) override;
    ndk::ScopedAStatus command(CommandId id) override;
    ndk::ScopedAStatus getState(State* s) override;
    ndk::ScopedAStatus setParameter(const Parameter& p) override;
    ndk::ScopedAStatus getParameter(const Parameter::Id& id, Parameter* out) override;
    ndk::ScopedAStatus reopen(IEffect::OpenEffectReturn* r) override;

  private:
    typedef android::AidlMessageQueue<IEffect::Status, SynchronizedReadWrite> StatusMQ;
    typedef android::AidlMessageQueue<float, SynchronizedReadWrite> DataMQ;

    void threadLoop();
    void checkModeChange();
    void checkParamsFile();
    void checkDsParamFile();   // P3: DsParams 通道（0x65..0x6f，SV=0x66）
    // EN: P3: DsParams channel (0x65..0x6f, SV=0x66)
    void checkDsTuningFile();   // P3: 选 tuning device（setParam id=4）
    // EN: P3: select tuning device (setParam id=4)
    void checkDsDbFile();        // P3: 写库→reload→重连（数据驱动）
    // EN: P3: write DB -> reload -> reconnect (data driven)
    void dmsEnsureTranslators();  // 建立 DapController 的 translator 集合
    // EN: build the DapController translator set
    void checkEnableFlag();
    void checkRotationFile();
    void checkRestartFile();   // S112: /6/restart_dolby → EffectContext::connectDolbyService()
    void applyFwParams();      // P1-b: 把框架下发的设备/音频模式落到引擎
    // EN: P1-b: land the device/audio mode sent by the framework onto the engine
    void doProcess();
    void teardownLocked();
    ndk::ScopedAStatus armLocked(IEffect::OpenEffectReturn* ret);

    std::mutex mImplMutex;
    State mState = State::INIT;

    std::shared_ptr<StatusMQ> mStatusMQ;
    std::shared_ptr<DataMQ> mInputMQ;
    std::shared_ptr<DataMQ> mOutputMQ;

    std::thread mThread;
    std::atomic<bool> mRunning{false};
    // S247：close() 之后到达的调用（setParameter/getParameter/reopen …）一律快速返回，
    // EN: S247: any call arriving after close() (setParameter/getParameter/reopen ...) fast-returns,
    // 绝不碰引擎/队列。崩溃形态是"对象已销毁仍在被派发"，我们无法阻止框架销毁对象，
    // EN: never touches the engine/queue. The crash shape is "object already destroyed, still being dispatched", we cannot stop the framework destroying the object,
    // 但可以把"对象活着但内部半拆"的状态窗口与二次伤害都消掉，并缩短 close 耗时。
    // EN: but we can remove the "object alive but half torn down" window and the second-hit damage, and shorten close().
    std::atomic<bool> mClosed{true};
    // S249：非常规流（采样率≠48k / 声道≠2 / 帧数<256）**纯透传**，不进 DAP。
    // EN: S249: non-standard streams (sample rate != 48k / channels != 2 / frames < 256) **pure passthrough**, not into DAP.
    // 背景：2026-11-22 用户听 MX 播通话录音（44.1k 流）**完全没声音**，
    // EN: Background: 2026-11-22 the user played an MX call recording (44.1k stream) with **no sound at all**,
    //       而摘掉 dap 后立刻有声 → 该配置下我们的 DSP 路径把音频吃掉了。
    // EN: and removing dap made sound come back at once -> our DSP path ate the audio under that config.
    //       DAP 引擎按 48k/256 帧设计，非 48k 直接进它属于超范围使用。
    // EN: The DAP engine is designed for 48k/256 frames, feeding it non-48k is out-of-range usage.
    bool mBypass = true;

    size_t mInputSamples = 0;
    size_t mOutputSamples = 0;
    int mSampleRate = 48000;
    int mChannels = 2;
    int mFrameCount = 1920;

    void* mDolbyEffect = nullptr;
    void* mStatusEf = nullptr;  // status FMQ 的 EventFlag 句柄
    // EN: status FMQ's EventFlag handle

    std::vector<float> mWorkF;
    std::vector<int16_t> mWorkS;
    std::vector<int16_t> mWorkOutS;
    int mAppliedMode = -1;   // 当前生效的模式（热切换用）
    // EN: currently active mode (for hot switching)
};
