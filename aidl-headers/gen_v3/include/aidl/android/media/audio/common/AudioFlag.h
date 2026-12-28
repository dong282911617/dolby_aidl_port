/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: /tmp/bt35/android-15/aidl --lang=ndk -o /tmp/genr1_v3 -h /tmp/genr1_v3/include --structured --stability=vintf --min_sdk_version=31 -I /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3 -I /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4 -I /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2 -I /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1 -I /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4 -I /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2 /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AcousticEchoCanceler.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AutomaticGainControlV1.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AutomaticGainControlV2.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/BassBoost.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Capability.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/CommandId.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/DefaultExtension.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Descriptor.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Downmix.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/DynamicsProcessing.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/EnvironmentalReverb.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Equalizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Eraser.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Flags.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/HapticGenerator.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/IEffect.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/IFactory.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/LoudnessEnhancer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/NoiseSuppression.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Parameter.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/PresetReverb.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Processing.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Range.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Spatializer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/State.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/VendorExtension.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Virtualizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Visualizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Volume.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/AudioOffloadMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/PlaybackTrackMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/RecordTrackMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/SinkMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/SourceMetadata.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/Ashmem.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/MappableFile.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/NativeHandle.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/GrantorDescriptor.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/MQDescriptor.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/SynchronizedReadWrite.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/UnsynchronizedWrite.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioAttributes.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioChannelLayout.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioConfigBase.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioContentType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDevice.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceAddress.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceDescription.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDualMonoMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationMetadataType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFlag.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFormatDescription.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFormatType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGain.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGainConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGainMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalAttributesGroup.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapConfiguration.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterion.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterionType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterionV2.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapDomain.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapParameter.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapRule.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalEngineConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalProductStrategy.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalVolumeCurve.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalVolumeGroup.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioInputFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioIoFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioLatencyMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicy.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicyInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicyType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioOffloadInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioOutputFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPlaybackRate.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPolicyForceUse.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPort.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortDeviceExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortMixExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortMixExtUseCase.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioProductStrategyType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioProfile.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioSource.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioStandard.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioStreamType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioUsage.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioUuid.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioVolumeGroupChangeEvent.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Boolean.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Byte.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Double.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/ExtraAudioDescriptor.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Float.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/HeadTracking.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Int.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Long.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/MicrophoneDynamicInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/MicrophoneInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/PcmType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Spatialization.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Void.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Capability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Classification.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationMetadata.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationMetadataList.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassifierCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Configuration.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/IEraserCallback.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Mode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/RemixerCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/SeparatorCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/SoundClassification.aidl
 */
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include <android/binder_enums.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace media {
namespace audio {
namespace common {
enum class AudioFlag : int32_t {
  NONE = 0,
  AUDIBILITY_ENFORCED = 1,
  SCO = 4,
  BEACON = 8,
  HW_AV_SYNC = 16,
  HW_HOTWORD = 32,
  BYPASS_INTERRUPTION_POLICY = 64,
  BYPASS_MUTE = 128,
  LOW_LATENCY = 256,
  DEEP_BUFFER = 512,
  NO_MEDIA_PROJECTION = 1024,
  MUTE_HAPTIC = 2048,
  NO_SYSTEM_CAPTURE = 4096,
  CAPTURE_PRIVATE = 8192,
  CONTENT_SPATIALIZED = 16384,
  NEVER_SPATIALIZE = 32768,
  CALL_REDIRECTION = 65536,
};

}  // namespace common
}  // namespace audio
}  // namespace media
}  // namespace android
}  // namespace aidl
namespace aidl {
namespace android {
namespace media {
namespace audio {
namespace common {
[[nodiscard]] static inline std::string toString(AudioFlag val) {
  switch(val) {
  case AudioFlag::NONE:
    return "NONE";
  case AudioFlag::AUDIBILITY_ENFORCED:
    return "AUDIBILITY_ENFORCED";
  case AudioFlag::SCO:
    return "SCO";
  case AudioFlag::BEACON:
    return "BEACON";
  case AudioFlag::HW_AV_SYNC:
    return "HW_AV_SYNC";
  case AudioFlag::HW_HOTWORD:
    return "HW_HOTWORD";
  case AudioFlag::BYPASS_INTERRUPTION_POLICY:
    return "BYPASS_INTERRUPTION_POLICY";
  case AudioFlag::BYPASS_MUTE:
    return "BYPASS_MUTE";
  case AudioFlag::LOW_LATENCY:
    return "LOW_LATENCY";
  case AudioFlag::DEEP_BUFFER:
    return "DEEP_BUFFER";
  case AudioFlag::NO_MEDIA_PROJECTION:
    return "NO_MEDIA_PROJECTION";
  case AudioFlag::MUTE_HAPTIC:
    return "MUTE_HAPTIC";
  case AudioFlag::NO_SYSTEM_CAPTURE:
    return "NO_SYSTEM_CAPTURE";
  case AudioFlag::CAPTURE_PRIVATE:
    return "CAPTURE_PRIVATE";
  case AudioFlag::CONTENT_SPATIALIZED:
    return "CONTENT_SPATIALIZED";
  case AudioFlag::NEVER_SPATIALIZE:
    return "NEVER_SPATIALIZE";
  case AudioFlag::CALL_REDIRECTION:
    return "CALL_REDIRECTION";
  default:
    return std::to_string(static_cast<int32_t>(val));
  }
}
}  // namespace common
}  // namespace audio
}  // namespace media
}  // namespace android
}  // namespace aidl
namespace ndk {
namespace internal {
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wc++17-extensions"
template <>
constexpr inline std::array<aidl::android::media::audio::common::AudioFlag, 17> enum_values<aidl::android::media::audio::common::AudioFlag> = {
  aidl::android::media::audio::common::AudioFlag::NONE,
  aidl::android::media::audio::common::AudioFlag::AUDIBILITY_ENFORCED,
  aidl::android::media::audio::common::AudioFlag::SCO,
  aidl::android::media::audio::common::AudioFlag::BEACON,
  aidl::android::media::audio::common::AudioFlag::HW_AV_SYNC,
  aidl::android::media::audio::common::AudioFlag::HW_HOTWORD,
  aidl::android::media::audio::common::AudioFlag::BYPASS_INTERRUPTION_POLICY,
  aidl::android::media::audio::common::AudioFlag::BYPASS_MUTE,
  aidl::android::media::audio::common::AudioFlag::LOW_LATENCY,
  aidl::android::media::audio::common::AudioFlag::DEEP_BUFFER,
  aidl::android::media::audio::common::AudioFlag::NO_MEDIA_PROJECTION,
  aidl::android::media::audio::common::AudioFlag::MUTE_HAPTIC,
  aidl::android::media::audio::common::AudioFlag::NO_SYSTEM_CAPTURE,
  aidl::android::media::audio::common::AudioFlag::CAPTURE_PRIVATE,
  aidl::android::media::audio::common::AudioFlag::CONTENT_SPATIALIZED,
  aidl::android::media::audio::common::AudioFlag::NEVER_SPATIALIZE,
  aidl::android::media::audio::common::AudioFlag::CALL_REDIRECTION,
};
#pragma clang diagnostic pop
}  // namespace internal
}  // namespace ndk
