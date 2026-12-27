#pragma once
#include <avcpp/frame.h>
#include <avcpp/rational.h>
#include <avcpp/sampleformat.h>
#include <avcpp/timestamp.h>

namespace tks {
    // WASAPI GetBuffer 的 pu64QPCPosition 以 100ns 为单位。
    // 源时间戳统一使用该时间基，数值是设备绝对时间，不是录制相对时间。
    inline const av::Rational QpcTimeBase{ 1, 10'000'000 };

    struct AudioChunkFlags {
        bool silent = false;             // 源数据为静音（对应 AUDCLNT_BUFFERFLAGS_SILENT）
        bool dataDiscontinuity = false;  // 数据流发生 discontinuity
        bool timestampError = false;     // 设备时间戳不可信，已使用回退时间
    };

    struct AudioFormat {
        int sampleRate = 0;
        int channels = 0;
        uint64_t channelLayout = 0;
        av::SampleFormat sampleFormat;

        bool isValid() const noexcept {
            return this->sampleRate > 0 && this->channels > 0 &&
                this->channelLayout != 0 && this->sampleFormat != AV_SAMPLE_FMT_NONE;
        }

        bool operator==(const AudioFormat&) const = default;

        static AudioFormat FromSamples(const av::AudioSamples& samples) {
            return {
                samples.sampleRate(),
                samples.channelsCount(),
                samples.channelsLayout(),
                samples.sampleFormat()
            };
        }
    };

    struct TimedAudioChunk {
        // 保持源的原生格式和采样率；samples.pts() 的时间基必须是 QpcTimeBase，
        // 其值表示本段第一个样本的绝对 QPC 时间。格式转换与录制时间线由下游负责。
        av::AudioSamples samples;
        AudioChunkFlags flags{};
    };
}
