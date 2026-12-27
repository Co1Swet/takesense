#pragma once
#include "AudioTypes.hpp"
#include <avcpp/codec.h>
#include <avcpp/codeccontext.h>
#include <avcpp/formatcontext.h>
#include <avcpp/packet.h>
#include <deque>

namespace tks {
    struct AudioEncodingSettings {
        int sampleRate = 48'000;
        int channels = 2;
        int bitRate = 320'000;
    };

    // MP3 编码轨道。负责编码器参数解析、音频流挂接、固定帧组装与 packet PTS 分配。
    // 输入必须是 targetFormat() 对应的连续音频；时间基准为 1/targetRate，PTS 表示相对采样数。
    class Mp3AudioEncoder {
    public:
        Mp3AudioEncoder() = default;
        ~Mp3AudioEncoder() = default;
        Mp3AudioEncoder(const Mp3AudioEncoder&) = delete;
        Mp3AudioEncoder& operator=(const Mp3AudioEncoder&) = delete;
        Mp3AudioEncoder(Mp3AudioEncoder&&) noexcept = default;
        Mp3AudioEncoder& operator=(Mp3AudioEncoder&&) noexcept = default;

        void open(const AudioEncodingSettings& settings);
        void attach(av::FormatContext& outputContext);
        void pushSamples(av::AudioSamples&& samples, std::deque<av::Packet>& packets);
        void finish(std::deque<av::Packet>& packets);
        void close() noexcept;

        [[nodiscard]] bool isOpen() const noexcept { return this->opened_; }
        [[nodiscard]] bool isAttached() const noexcept { return this->attached_; }
        [[nodiscard]] const AudioFormat& targetFormat() const noexcept { return this->targetFormat_; }
        [[nodiscard]] int frameSize() const noexcept { return this->frameSize_; }

    private:
        av::AudioSamples CreateFrame(int sampleCount) const;
        void SubmitFrame(av::AudioSamples&& frame, int64_t ptsSamples, std::deque<av::Packet>& packets);
        void TagPacket(av::Packet& packet, std::deque<av::Packet>& packets);
        void DrainBufferedPackets(std::deque<av::Packet>& packets);

        av::AudioEncoderContext encoder_{};
        av::Stream stream_{};
        AudioFormat targetFormat_{};
        int frameSize_ = 0;
        bool opened_ = false;
        bool attached_ = false;
        bool finished_ = false;
        std::deque<av::AudioSamples> inputFifo_{};
        int64_t bufferedSamples_ = 0;
        int64_t fallbackNextPts_ = 0;
    };
}
