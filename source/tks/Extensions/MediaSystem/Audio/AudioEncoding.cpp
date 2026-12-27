#include "AudioEncoding.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>

namespace {
    void CopySamples(av::AudioSamples& destination, int destinationOffset,
        const av::AudioSamples& source, int sourceOffset, int sampleCount) {
        const int bytesPerSample = static_cast<int>(source.sampleFormat().bytesPerSample());
        const int channels = source.channelsCount();
        if (source.isPlanar()) {
            for (int channel = 0; channel < channels; ++channel) {
                std::memcpy(
                    destination.data(channel) + static_cast<size_t>(destinationOffset) * bytesPerSample,
                    source.data(channel) + static_cast<size_t>(sourceOffset) * bytesPerSample,
                    static_cast<size_t>(sampleCount) * bytesPerSample);
            }
        }
        else {
            std::memcpy(
                destination.data(0) + static_cast<size_t>(destinationOffset) * channels * bytesPerSample,
                source.data(0) + static_cast<size_t>(sourceOffset) * channels * bytesPerSample,
                static_cast<size_t>(sampleCount) * channels * bytesPerSample);
        }
    }

    av::AudioSamples SliceRemainder(const av::AudioSamples& source, int offset, int count) {
        av::AudioSamples remainder;
        if (remainder.init(source.sampleFormat(), count, source.channelsLayout(), source.sampleRate()) < 0) {
            throw std::runtime_error("分配音频帧余量失败");
        }
        CopySamples(remainder, 0, source, offset, count);
        remainder.setTimeBase(source.timeBase());
        if (source.pts().isValid()) {
            remainder.setPts(source.pts() + av::Timestamp(offset, av::Rational(1, source.sampleRate())));
        }
        return remainder;
    }

    int64_t PtsSamples(const av::AudioSamples& samples, int sampleRate) {
        if (!samples.pts().isValid()) {
            throw std::invalid_argument("音频样本缺少 PTS");
        }
        return samples.pts().timestamp(av::Rational(1, sampleRate));
    }
}

void tks::Mp3AudioEncoder::open(const AudioEncodingSettings& settings) {
    this->close();
    if (settings.sampleRate <= 0 || settings.channels <= 0 || settings.bitRate <= 0) {
        throw std::invalid_argument("音频编码参数无效");
    }
    if (settings.channels != 1 && settings.channels != 2) {
        throw std::invalid_argument("MP3 仅支持单声道或双声道");
    }

    auto codec = av::findEncodingCodec(AV_CODEC_ID_MP3);
    if (codec.isNull() || !codec.canEncode()) {
        throw std::runtime_error("MP3 编码器不可用");
    }

    int targetRate = settings.sampleRate;
    const auto supportedRates = codec.supportedSamplerates();
    if (!supportedRates.empty() &&
        std::find(supportedRates.begin(), supportedRates.end(), targetRate) == supportedRates.end()) {
        targetRate = *std::min_element(supportedRates.begin(), supportedRates.end(),
            [requested = settings.sampleRate](int left, int right) {
                return std::abs(left - requested) < std::abs(right - requested);
            });
    }

    const uint64_t targetLayout = settings.channels == 1 ? AV_CH_LAYOUT_MONO : AV_CH_LAYOUT_STEREO;
    const auto supportedLayouts = codec.supportedChannelLayouts();
    if (!supportedLayouts.empty() &&
        std::find(supportedLayouts.begin(), supportedLayouts.end(), targetLayout) == supportedLayouts.end()) {
        throw std::runtime_error("MP3 编码器不支持目标声道布局");
    }

    const auto supportedFormats = codec.supportedSampleFormats();
    if (supportedFormats.empty()) {
        throw std::runtime_error("MP3 编码器未报告支持的样本格式");
    }
    const av::SampleFormat preferredFormat(AV_SAMPLE_FMT_S16P);
    const auto formatIt = std::find(supportedFormats.begin(), supportedFormats.end(), preferredFormat);
    const av::SampleFormat targetFormat = formatIt != supportedFormats.end() ? *formatIt : supportedFormats.front();

    this->targetFormat_ = {
        targetRate,
        settings.channels,
        targetLayout,
        targetFormat
    };
    this->encoder_ = av::AudioEncoderContext(codec);
    this->encoder_.setSampleRate(targetRate);
    this->encoder_.setChannels(settings.channels);
    this->encoder_.setSampleFormat(targetFormat);
    this->encoder_.setChannelLayout(targetLayout);
    this->encoder_.setTimeBase({ 1, targetRate });
    this->encoder_.setBitRate(settings.bitRate);
    this->encoder_.open();

    this->frameSize_ = this->encoder_.frameSize();
    if (this->frameSize_ <= 0) {
        this->encoder_ = {};
        throw std::runtime_error("MP3 编码器帧长无效");
    }
    this->opened_ = true;
}

void tks::Mp3AudioEncoder::attach(av::FormatContext& outputContext) {
    if (!this->opened_) {
        throw std::logic_error("先打开音频编码器再挂接输出流");
    }
    if (this->attached_) {
        throw std::logic_error("音频流已经挂接");
    }
    this->stream_ = outputContext.addStream(this->encoder_);
    this->stream_.setTimeBase({ 1, this->targetFormat_.sampleRate });
    av::CodecParameters codecParameters;
    codecParameters.copyFrom(this->encoder_);
    this->stream_.setCodecParameters(codecParameters);
    this->attached_ = true;
}

av::AudioSamples tks::Mp3AudioEncoder::CreateFrame(int sampleCount) const {
    av::AudioSamples frame;
    if (frame.init(
        this->targetFormat_.sampleFormat, sampleCount,
        this->targetFormat_.channelLayout, this->targetFormat_.sampleRate) < 0) {
        throw std::runtime_error("分配 MP3 输入帧失败");
    }
    frame.setComplete(true);
    return frame;
}

void tks::Mp3AudioEncoder::SubmitFrame(av::AudioSamples&& frame, int64_t ptsSamples,
    std::deque<av::Packet>& packets) {
    frame.setTimeBase({ 1, this->targetFormat_.sampleRate });
    frame.setPts(av::Timestamp(ptsSamples, frame.timeBase()));
    av::Packet packet = this->encoder_.encode(frame);
    if (packet && !packet.isNull() && packet.size() > 0) {
        this->TagPacket(packet, packets);
    }
}

void tks::Mp3AudioEncoder::TagPacket(av::Packet& packet, std::deque<av::Packet>& packets) {
    const av::Rational sampleTimeBase(1, this->targetFormat_.sampleRate);
    AVPacket* raw = packet.raw();
    // FFmpeg 输出 packet 的 PTS/DTS/时长按编码器 time_base（1/sampleRate）计。
    // 必须保留 libmp3lame 的编码延迟时移和 SKIP_SAMPLES side data，
    // 否则 MP4 的首尾裁剪会失效，音频整体延迟约 1105 个样本。
    const int64_t rawPts = raw->pts != AV_NOPTS_VALUE ? raw->pts : this->fallbackNextPts_;
    const int64_t rawDts = raw->dts != AV_NOPTS_VALUE ? raw->dts : rawPts;
    const int rawDuration = raw->duration > 0 ? raw->duration : this->frameSize_;

    // avcpp 生成的空 Packet 没有 time_base；先赋予正确语义，再把以编码器 time_base
    // 计的原生时间戳写回，避免 setTimeBase 的自动重缩放改变数值。
    packet.setTimeBase(sampleTimeBase);
    raw->pts = rawPts;
    raw->dts = rawDts;
    raw->duration = rawDuration;
    raw->stream_index = this->stream_.index();
    this->fallbackNextPts_ = rawPts + rawDuration;
    packets.push_back(std::move(packet));
}

void tks::Mp3AudioEncoder::pushSamples(av::AudioSamples&& samples, std::deque<av::Packet>& packets) {
    if (!this->opened_ || !this->attached_ || this->finished_) {
        throw std::logic_error("音频编码器尚未就绪或已结束");
    }
    if (samples.samplesCount() <= 0) {
        return;
    }
    if (samples.sampleRate() != this->targetFormat_.sampleRate ||
        samples.channelsCount() != this->targetFormat_.channels ||
        samples.channelsLayout() != this->targetFormat_.channelLayout ||
        samples.sampleFormat() != this->targetFormat_.sampleFormat) {
        throw std::invalid_argument("喂入音频帧格式与 MP3 目标格式不一致");
    }
    if (!samples.pts().isValid()) {
        throw std::invalid_argument("喂入音频帧缺少 PTS");
    }

    this->bufferedSamples_ += samples.samplesCount();
    this->inputFifo_.push_back(std::move(samples));

    while (this->bufferedSamples_ >= this->frameSize_) {
        av::AudioSamples frame = this->CreateFrame(this->frameSize_);
        const int64_t framePts = PtsSamples(this->inputFifo_.front(), this->targetFormat_.sampleRate);
        int copied = 0;
        while (copied < this->frameSize_) {
            auto& front = this->inputFifo_.front();
            const int available = front.samplesCount();
            const int take = std::min(this->frameSize_ - copied, available);
            CopySamples(frame, copied, front, 0, take);
            copied += take;
            if (take == available) {
                this->inputFifo_.pop_front();
            }
            else {
                av::AudioSamples remainder = SliceRemainder(front, take, available - take);
                this->inputFifo_.front() = std::move(remainder);
            }
        }
        this->bufferedSamples_ -= this->frameSize_;
        this->SubmitFrame(std::move(frame), framePts, packets);
    }
}

void tks::Mp3AudioEncoder::DrainBufferedPackets(std::deque<av::Packet>& packets) {
    while (true) {
        av::Packet packet = this->encoder_.encode();
        if (!packet || packet.isNull() || packet.size() <= 0) {
            break;
        }
        this->TagPacket(packet, packets);
    }
}

void tks::Mp3AudioEncoder::finish(std::deque<av::Packet>& packets) {
    if (!this->opened_ || this->finished_) {
        return;
    }
    if (!this->attached_) {
        throw std::logic_error("音频流尚未挂接");
    }

    if (this->bufferedSamples_ > 0) {
        // libmp3lame 支持小尾帧（AV_CODEC_CAP_SMALL_LAST_FRAME）。把实际有效样本数交给
        // ff_af_queue，而不是补零凑整帧，编码器才能在 packet 上给出正确的 discard_padding。
        av::AudioSamples frame = this->CreateFrame(static_cast<int>(this->bufferedSamples_));
        const int64_t framePts = PtsSamples(this->inputFifo_.front(), this->targetFormat_.sampleRate);
        int copied = 0;
        while (copied < this->bufferedSamples_ && !this->inputFifo_.empty()) {
            auto& front = this->inputFifo_.front();
            const int take = std::min(static_cast<int>(this->bufferedSamples_) - copied, front.samplesCount());
            CopySamples(frame, copied, front, 0, take);
            copied += take;
            if (take == front.samplesCount()) {
                this->inputFifo_.pop_front();
            }
            else {
                break;
            }
        }
        this->inputFifo_.clear();
        this->bufferedSamples_ = 0;
        this->SubmitFrame(std::move(frame), framePts, packets);
    }

    this->DrainBufferedPackets(packets);
    this->finished_ = true;
    this->encoder_ = {};
    this->opened_ = false;
}

void tks::Mp3AudioEncoder::close() noexcept {
    this->inputFifo_.clear();
    this->bufferedSamples_ = 0;
    this->frameSize_ = 0;
    this->fallbackNextPts_ = 0;
    this->opened_ = false;
    this->attached_ = false;
    this->finished_ = false;
    this->encoder_ = {};
    this->stream_ = av::Stream();
    this->targetFormat_ = {};
}
