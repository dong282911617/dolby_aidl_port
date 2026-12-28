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
#include <android/binder_interface_utils.h>
#include <android/binder_parcelable_utils.h>
#include <android/binder_to_string.h>
#include <aidl/android/media/audio/common/AudioHalVolumeCurve.h>
#ifdef BINDER_STABILITY_SUPPORT
#include <android/binder_stability.h>
#endif  // BINDER_STABILITY_SUPPORT

namespace aidl {
namespace android {
namespace media {
namespace audio {
namespace common {
class AudioHalVolumeCurve {
public:
  typedef std::false_type fixed_size;
  static const char* descriptor;

  enum class DeviceCategory : int8_t {
    HEADSET = 0,
    SPEAKER = 1,
    EARPIECE = 2,
    EXT_MEDIA = 3,
    HEARING_AID = 4,
  };

  class CurvePoint {
  public:
    typedef std::false_type fixed_size;
    static const char* descriptor;

    int8_t index = 0;
    int32_t attenuationMb = 0;

    binder_status_t readFromParcel(const AParcel* parcel);
    binder_status_t writeToParcel(AParcel* parcel) const;

    inline bool operator==(const CurvePoint& _rhs) const {
      return std::tie(index, attenuationMb) == std::tie(_rhs.index, _rhs.attenuationMb);
    }
    inline bool operator<(const CurvePoint& _rhs) const {
      return std::tie(index, attenuationMb) < std::tie(_rhs.index, _rhs.attenuationMb);
    }
    inline bool operator!=(const CurvePoint& _rhs) const {
      return !(*this == _rhs);
    }
    inline bool operator>(const CurvePoint& _rhs) const {
      return _rhs < *this;
    }
    inline bool operator>=(const CurvePoint& _rhs) const {
      return !(*this < _rhs);
    }
    inline bool operator<=(const CurvePoint& _rhs) const {
      return !(_rhs < *this);
    }

    static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
    enum : int8_t { MIN_INDEX = 0 };
    enum : int8_t { MAX_INDEX = 100 };
    inline std::string toString() const {
      std::ostringstream _aidl_os;
      _aidl_os << "CurvePoint{";
      _aidl_os << "index: " << ::android::internal::ToString(index);
      _aidl_os << ", attenuationMb: " << ::android::internal::ToString(attenuationMb);
      _aidl_os << "}";
      return _aidl_os.str();
    }
  };
  ::aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory deviceCategory = ::aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::SPEAKER;
  std::vector<::aidl::android::media::audio::common::AudioHalVolumeCurve::CurvePoint> curvePoints;

  binder_status_t readFromParcel(const AParcel* parcel);
  binder_status_t writeToParcel(AParcel* parcel) const;

  inline bool operator==(const AudioHalVolumeCurve& _rhs) const {
    return std::tie(deviceCategory, curvePoints) == std::tie(_rhs.deviceCategory, _rhs.curvePoints);
  }
  inline bool operator<(const AudioHalVolumeCurve& _rhs) const {
    return std::tie(deviceCategory, curvePoints) < std::tie(_rhs.deviceCategory, _rhs.curvePoints);
  }
  inline bool operator!=(const AudioHalVolumeCurve& _rhs) const {
    return !(*this == _rhs);
  }
  inline bool operator>(const AudioHalVolumeCurve& _rhs) const {
    return _rhs < *this;
  }
  inline bool operator>=(const AudioHalVolumeCurve& _rhs) const {
    return !(*this < _rhs);
  }
  inline bool operator<=(const AudioHalVolumeCurve& _rhs) const {
    return !(_rhs < *this);
  }

  static const ::ndk::parcelable_stability_t _aidl_stability = ::ndk::STABILITY_VINTF;
  inline std::string toString() const {
    std::ostringstream _aidl_os;
    _aidl_os << "AudioHalVolumeCurve{";
    _aidl_os << "deviceCategory: " << ::android::internal::ToString(deviceCategory);
    _aidl_os << ", curvePoints: " << ::android::internal::ToString(curvePoints);
    _aidl_os << "}";
    return _aidl_os.str();
  }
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
[[nodiscard]] static inline std::string toString(AudioHalVolumeCurve::DeviceCategory val) {
  switch(val) {
  case AudioHalVolumeCurve::DeviceCategory::HEADSET:
    return "HEADSET";
  case AudioHalVolumeCurve::DeviceCategory::SPEAKER:
    return "SPEAKER";
  case AudioHalVolumeCurve::DeviceCategory::EARPIECE:
    return "EARPIECE";
  case AudioHalVolumeCurve::DeviceCategory::EXT_MEDIA:
    return "EXT_MEDIA";
  case AudioHalVolumeCurve::DeviceCategory::HEARING_AID:
    return "HEARING_AID";
  default:
    return std::to_string(static_cast<int8_t>(val));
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
constexpr inline std::array<aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory, 5> enum_values<aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory> = {
  aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::HEADSET,
  aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::SPEAKER,
  aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::EARPIECE,
  aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::EXT_MEDIA,
  aidl::android::media::audio::common::AudioHalVolumeCurve::DeviceCategory::HEARING_AID,
};
#pragma clang diagnostic pop
}  // namespace internal
}  // namespace ndk
