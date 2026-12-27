#pragma once
#include "AudioTypes.hpp"
#include <avcpp/audioresampler.h>
#include <deque>

// 流式包装 SwrContext。
// av::AudioResampler 的 push/pop 会自行维护并从 0 开始的 PTS，且 pop 会走 flush 路径，
// 不适合作为按块连续转换、由上层掌控 PTS 的组件；这里保留它负责格式校验和生命周期，
// 只通过 raw() 调用流式转换、delay 和补偿接口。
class AudioStreamConverter {
public:
    AudioStreamConverter() = default;
    ~AudioStreamConverter() = default;
    AudioStreamConverter(const AudioStreamConverter&) = delete;
    AudioStreamConverter& operator=(const AudioStreamConverter&) = delete;
    AudioStreamConverter(AudioStreamConverter&&) noexcept = default;
    AudioStreamConverter& operator=(AudioStreamConverter&&) noexcept = default;

    void configure(const tks::AudioFormat& input, const tks::AudioFormat& output);
    void reset() noexcept;
    [[nodiscard]] bool isConfigured() const noexcept { return this->configured_; }
    [[nodiscard]] const tks::AudioFormat& inputFormat() const noexcept { return this->input_; }
    [[nodiscard]] const tks::AudioFormat& outputFormat() const noexcept { return this->output_; }

    void convert(const av::AudioSamples& input, std::deque<av::AudioSamples>& output);
    void flush(std::deque<av::AudioSamples>& output);
    [[nodiscard]] int64_t delayOutputSamples() const noexcept;
    void setCompensation(int sampleDelta, int compensationDistance);

private:
    av::AudioResampler resampler_;
    tks::AudioFormat input_{};
    tks::AudioFormat output_{};
    bool configured_ = false;
};
