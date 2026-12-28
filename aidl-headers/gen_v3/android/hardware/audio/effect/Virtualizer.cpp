/*
 * This file is auto-generated.  DO NOT MODIFY.
 * Using: /tmp/bt35/android-15/aidl --lang=ndk -o /tmp/genr1_v3 -h /tmp/genr1_v3/include --structured --stability=vintf --min_sdk_version=31 -I /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3 -I /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4 -I /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2 -I /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1 -I /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4 -I /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2 /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AcousticEchoCanceler.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AutomaticGainControlV1.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/AutomaticGainControlV2.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/BassBoost.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Capability.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/CommandId.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/DefaultExtension.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Descriptor.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Downmix.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/DynamicsProcessing.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/EnvironmentalReverb.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Equalizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Eraser.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Flags.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/HapticGenerator.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/IEffect.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/IFactory.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/LoudnessEnhancer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/NoiseSuppression.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Parameter.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/PresetReverb.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Processing.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Range.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Spatializer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/State.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/VendorExtension.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Virtualizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Visualizer.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.effect/3/android/hardware/audio/effect/Volume.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/AudioOffloadMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/PlaybackTrackMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/RecordTrackMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/SinkMetadata.aidl /tmp/hi17r1/audio/aidl/aidl_api/android.hardware.audio.common/4/android/hardware/audio/common/SourceMetadata.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/Ashmem.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/MappableFile.aidl /tmp/hi17r1/common/aidl/aidl_api/android.hardware.common/2/android/hardware/common/NativeHandle.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/GrantorDescriptor.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/MQDescriptor.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/SynchronizedReadWrite.aidl /tmp/hi17r1/common/fmq/aidl/aidl_api/android.hardware.common.fmq/1/android/hardware/common/fmq/UnsynchronizedWrite.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioAttributes.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioChannelLayout.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioConfigBase.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioContentType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDevice.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceAddress.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceDescription.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDeviceType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioDualMonoMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationMetadataType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioEncapsulationType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFlag.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFormatDescription.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioFormatType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGain.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGainConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioGainMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalAttributesGroup.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapConfiguration.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterion.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterionType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapCriterionV2.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapDomain.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapParameter.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalCapRule.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalEngineConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalProductStrategy.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalVolumeCurve.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioHalVolumeGroup.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioInputFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioIoFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioLatencyMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicy.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicyInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMMapPolicyType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioMode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioOffloadInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioOutputFlags.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPlaybackRate.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPolicyForceUse.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPort.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortDeviceExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortMixExt.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioPortMixExtUseCase.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioProductStrategyType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioProfile.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioSource.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioStandard.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioStreamType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioUsage.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioUuid.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/AudioVolumeGroupChangeEvent.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Boolean.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Byte.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Double.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/ExtraAudioDescriptor.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Float.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/HeadTracking.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Int.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Long.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/MicrophoneDynamicInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/MicrophoneInfo.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/PcmType.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Spatialization.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.common.types/4/android/media/audio/common/Void.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Capability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Classification.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationConfig.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationMetadata.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassificationMetadataList.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/ClassifierCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Configuration.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/IEraserCallback.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/Mode.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/RemixerCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/SeparatorCapability.aidl /tmp/sh17r1/media/aidl_api/android.media.audio.eraser.types/2/android/media/audio/eraser/SoundClassification.aidl
 */
#include "aidl/android/hardware/audio/effect/Virtualizer.h"

#include <android/binder_parcel_utils.h>

namespace aidl {
namespace android {
namespace hardware {
namespace audio {
namespace effect {
const char* Virtualizer::descriptor = "android.hardware.audio.effect.Virtualizer";

binder_status_t Virtualizer::readFromParcel(const AParcel* _parcel) {
  binder_status_t _aidl_ret_status;
  int32_t _aidl_tag;
  if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_tag)) != STATUS_OK) return _aidl_ret_status;
  switch (static_cast<Tag>(_aidl_tag)) {
  case vendor: {
    ::aidl::android::hardware::audio::effect::VendorExtension _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::hardware::audio::effect::VendorExtension>) {
      set<vendor>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<vendor>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case strengthPm: {
    int32_t _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<int32_t>) {
      set<strengthPm>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<strengthPm>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case speakerAngles: {
    std::vector<::aidl::android::hardware::audio::effect::Virtualizer::ChannelAngle> _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<std::vector<::aidl::android::hardware::audio::effect::Virtualizer::ChannelAngle>>) {
      set<speakerAngles>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<speakerAngles>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case device: {
    ::aidl::android::media::audio::common::AudioDeviceDescription _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::media::audio::common::AudioDeviceDescription>) {
      set<device>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<device>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  }
  return STATUS_BAD_VALUE;
}
binder_status_t Virtualizer::writeToParcel(AParcel* _parcel) const {
  binder_status_t _aidl_ret_status = ::ndk::AParcel_writeData(_parcel, static_cast<int32_t>(getTag()));
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;
  switch (getTag()) {
  case vendor: return ::ndk::AParcel_writeData(_parcel, get<vendor>());
  case strengthPm: return ::ndk::AParcel_writeData(_parcel, get<strengthPm>());
  case speakerAngles: return ::ndk::AParcel_writeData(_parcel, get<speakerAngles>());
  case device: return ::ndk::AParcel_writeData(_parcel, get<device>());
  }
  __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "can't reach here");
}

}  // namespace effect
}  // namespace audio
}  // namespace hardware
}  // namespace android
}  // namespace aidl
namespace aidl {
namespace android {
namespace hardware {
namespace audio {
namespace effect {
const char* Virtualizer::Id::descriptor = "android.hardware.audio.effect.Virtualizer.Id";

binder_status_t Virtualizer::Id::readFromParcel(const AParcel* _parcel) {
  binder_status_t _aidl_ret_status;
  int32_t _aidl_tag;
  if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_tag)) != STATUS_OK) return _aidl_ret_status;
  switch (static_cast<Tag>(_aidl_tag)) {
  case vendorExtensionTag: {
    ::aidl::android::hardware::audio::effect::VendorExtension _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::hardware::audio::effect::VendorExtension>) {
      set<vendorExtensionTag>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<vendorExtensionTag>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case commonTag: {
    ::aidl::android::hardware::audio::effect::Virtualizer::Tag _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::hardware::audio::effect::Virtualizer::Tag>) {
      set<commonTag>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<commonTag>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  case speakerAnglesPayload: {
    ::aidl::android::hardware::audio::effect::Virtualizer::SpeakerAnglesPayload _aidl_value;
    if ((_aidl_ret_status = ::ndk::AParcel_readData(_parcel, &_aidl_value)) != STATUS_OK) return _aidl_ret_status;
    if constexpr (std::is_trivially_copyable_v<::aidl::android::hardware::audio::effect::Virtualizer::SpeakerAnglesPayload>) {
      set<speakerAnglesPayload>(_aidl_value);
    } else {
      // NOLINTNEXTLINE(performance-move-const-arg)
      set<speakerAnglesPayload>(std::move(_aidl_value));
    }
    return STATUS_OK; }
  }
  return STATUS_BAD_VALUE;
}
binder_status_t Virtualizer::Id::writeToParcel(AParcel* _parcel) const {
  binder_status_t _aidl_ret_status = ::ndk::AParcel_writeData(_parcel, static_cast<int32_t>(getTag()));
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;
  switch (getTag()) {
  case vendorExtensionTag: return ::ndk::AParcel_writeData(_parcel, get<vendorExtensionTag>());
  case commonTag: return ::ndk::AParcel_writeData(_parcel, get<commonTag>());
  case speakerAnglesPayload: return ::ndk::AParcel_writeData(_parcel, get<speakerAnglesPayload>());
  }
  __assert2(__FILE__, __LINE__, __PRETTY_FUNCTION__, "can't reach here");
}

}  // namespace effect
}  // namespace audio
}  // namespace hardware
}  // namespace android
}  // namespace aidl
namespace aidl {
namespace android {
namespace hardware {
namespace audio {
namespace effect {
const char* Virtualizer::SpeakerAnglesPayload::descriptor = "android.hardware.audio.effect.Virtualizer.SpeakerAnglesPayload";

binder_status_t Virtualizer::SpeakerAnglesPayload::readFromParcel(const AParcel* _aidl_parcel) {
  binder_status_t _aidl_ret_status = STATUS_OK;
  int32_t _aidl_start_pos = AParcel_getDataPosition(_aidl_parcel);
  int32_t _aidl_parcelable_size = 0;
  _aidl_ret_status = AParcel_readInt32(_aidl_parcel, &_aidl_parcelable_size);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  if (_aidl_parcelable_size < 4) return STATUS_BAD_VALUE;
  if (_aidl_start_pos > INT32_MAX - _aidl_parcelable_size) return STATUS_BAD_VALUE;
  if (AParcel_getDataPosition(_aidl_parcel) - _aidl_start_pos >= _aidl_parcelable_size) {
    AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
    return _aidl_ret_status;
  }
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_parcel, &layout);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  if (AParcel_getDataPosition(_aidl_parcel) - _aidl_start_pos >= _aidl_parcelable_size) {
    AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
    return _aidl_ret_status;
  }
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_parcel, &device);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
  return _aidl_ret_status;
}
binder_status_t Virtualizer::SpeakerAnglesPayload::writeToParcel(AParcel* _aidl_parcel) const {
  binder_status_t _aidl_ret_status;
  size_t _aidl_start_pos = AParcel_getDataPosition(_aidl_parcel);
  _aidl_ret_status = AParcel_writeInt32(_aidl_parcel, 0);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_parcel, layout);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_parcel, device);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  size_t _aidl_end_pos = AParcel_getDataPosition(_aidl_parcel);
  AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos);
  AParcel_writeInt32(_aidl_parcel, _aidl_end_pos - _aidl_start_pos);
  AParcel_setDataPosition(_aidl_parcel, _aidl_end_pos);
  return _aidl_ret_status;
}

}  // namespace effect
}  // namespace audio
}  // namespace hardware
}  // namespace android
}  // namespace aidl
namespace aidl {
namespace android {
namespace hardware {
namespace audio {
namespace effect {
const char* Virtualizer::ChannelAngle::descriptor = "android.hardware.audio.effect.Virtualizer.ChannelAngle";

binder_status_t Virtualizer::ChannelAngle::readFromParcel(const AParcel* _aidl_parcel) {
  binder_status_t _aidl_ret_status = STATUS_OK;
  int32_t _aidl_start_pos = AParcel_getDataPosition(_aidl_parcel);
  int32_t _aidl_parcelable_size = 0;
  _aidl_ret_status = AParcel_readInt32(_aidl_parcel, &_aidl_parcelable_size);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  if (_aidl_parcelable_size < 4) return STATUS_BAD_VALUE;
  if (_aidl_start_pos > INT32_MAX - _aidl_parcelable_size) return STATUS_BAD_VALUE;
  if (AParcel_getDataPosition(_aidl_parcel) - _aidl_start_pos >= _aidl_parcelable_size) {
    AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
    return _aidl_ret_status;
  }
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_parcel, &channel);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  if (AParcel_getDataPosition(_aidl_parcel) - _aidl_start_pos >= _aidl_parcelable_size) {
    AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
    return _aidl_ret_status;
  }
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_parcel, &azimuthDegree);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  if (AParcel_getDataPosition(_aidl_parcel) - _aidl_start_pos >= _aidl_parcelable_size) {
    AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
    return _aidl_ret_status;
  }
  _aidl_ret_status = ::ndk::AParcel_readData(_aidl_parcel, &elevationDegree);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos + _aidl_parcelable_size);
  return _aidl_ret_status;
}
binder_status_t Virtualizer::ChannelAngle::writeToParcel(AParcel* _aidl_parcel) const {
  binder_status_t _aidl_ret_status;
  size_t _aidl_start_pos = AParcel_getDataPosition(_aidl_parcel);
  _aidl_ret_status = AParcel_writeInt32(_aidl_parcel, 0);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_parcel, channel);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_parcel, azimuthDegree);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  _aidl_ret_status = ::ndk::AParcel_writeData(_aidl_parcel, elevationDegree);
  if (_aidl_ret_status != STATUS_OK) return _aidl_ret_status;

  size_t _aidl_end_pos = AParcel_getDataPosition(_aidl_parcel);
  AParcel_setDataPosition(_aidl_parcel, _aidl_start_pos);
  AParcel_writeInt32(_aidl_parcel, _aidl_end_pos - _aidl_start_pos);
  AParcel_setDataPosition(_aidl_parcel, _aidl_end_pos);
  return _aidl_ret_status;
}

}  // namespace effect
}  // namespace audio
}  // namespace hardware
}  // namespace android
}  // namespace aidl
