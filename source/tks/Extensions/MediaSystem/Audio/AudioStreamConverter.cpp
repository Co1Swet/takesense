#include "AudioStreamConverter.hpp"
#include <libswresample/swresample.h>
#include <algorithm>
#include <format>
#include <stdexcept>

void AudioStreamConverter::configure(const tks::AudioFormat& input, const tks::AudioFormat& output) {
    if (!input.isValid() || !output.isValid()) {
        throw std::runtime_error("音频转换器输入/输出格式无效");
    }
    this->reset();

    std::error_code ec;
    const bool ok = this->resampler_.init(
        output.channelLayout, output.sampleRate, output.sampleFormat,
        input.channelLayout, input.sampleRate, input.sampleFormat, ec);
    if (!ok) {
        throw std::runtime_error(std::format("初始化 SwrContext 失败: {}",
            ec ? ec.message() : "unknown"));
    }
    this->input_ = input;
    this->output_ = output;
    this->configured_ = true;
}

void AudioStreamConverter::reset() noexcept {
    this->resampler_ = av::AudioResampler();
    this->configured_ = false;
    this->input_ = {};
    this->output_ = {};
}

void AudioStreamConverter::convert(const av::AudioSamples& input, std::deque<av::AudioSamples>& output) {
    if (!this->configured_ || !this->resampler_.raw()) {
        throw std::runtime_error("音频转换器尚未初始化");
    }
    if (input.samplesCount() <= 0) {
        return;
    }

    SwrContext* raw = this->resampler_.raw();
    int capacity = swr_get_out_samples(raw, input.samplesCount());
    if (capacity < 0) {
        throw std::runtime_error(std::format("计算音频转换输出容量失败: {}", capacity));
    }
    // swr_get_out_samples 是按当前 delay 给出的上界，再留少量余量避免边界情况下消费不完整。
    capacity += 32;

    av::AudioSamples converted(
        this->output_.sampleFormat, capacity, this->output_.channelLayout, this->output_.sampleRate);
    if (!converted.isValid()) {
        throw std::runtime_error("分配音频转换输出失败");
    }
    converted.setComplete(true);

    const int convertedCount = swr_convert(
        raw,
        converted.raw()->extended_data, capacity,
        const_cast<const uint8_t**>(input.raw()->extended_data), input.samplesCount());
    if (convertedCount < 0) {
        throw std::runtime_error(std::format("swr_convert 失败: {}", convertedCount));
    }
    if (convertedCount > 0) {
        converted.raw()->nb_samples = convertedCount;
        output.push_back(std::move(converted));
    }
}

void AudioStreamConverter::flush(std::deque<av::AudioSamples>& output) {
    if (!this->configured_ || !this->resampler_.raw()) {
        return;
    }
    SwrContext* raw = this->resampler_.raw();
    while (true) {
        constexpr int kFlushChunk = 4096;
        const int64_t delay = swr_get_delay(raw, this->output_.sampleRate);
        const int capacity = static_cast<int>(std::clamp<int64_t>(
            delay + kFlushChunk / 2, kFlushChunk, 16384));
        av::AudioSamples converted(
            this->output_.sampleFormat, capacity, this->output_.channelLayout, this->output_.sampleRate);
        if (!converted.isValid()) {
            throw std::runtime_error("分配音频冲刷输出失败");
        }
        converted.setComplete(true);
        const int convertedCount = swr_convert(
            raw, converted.raw()->extended_data, capacity, nullptr, 0);
        if (convertedCount < 0) {
            throw std::runtime_error(std::format("swr_convert 冲刷失败: {}", convertedCount));
        }
        if (convertedCount == 0) {
            break;
        }
        converted.raw()->nb_samples = convertedCount;
        output.push_back(std::move(converted));
    }
}

int64_t AudioStreamConverter::delayOutputSamples() const noexcept {
    if (!this->configured_ || !this->resampler_.raw()) {
        return 0;
    }
    const int64_t delay = swr_get_delay(
        const_cast<SwrContext*>(this->resampler_.raw()), this->output_.sampleRate);
    return std::max<int64_t>(delay, 0);
}

void AudioStreamConverter::setCompensation(int sampleDelta, int compensationDistance) {
    if (!this->configured_ || !this->resampler_.raw()) {
        throw std::runtime_error("音频转换器尚未初始化");
    }
    const int ret = swr_set_compensation(this->resampler_.raw(), sampleDelta, compensationDistance);
    if (ret < 0) {
        throw std::runtime_error(std::format("设置音频漂移补偿失败: {}", ret));
    }
}
