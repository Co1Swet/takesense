#pragma once
#include "AudioStreamConverter.hpp"
#include <chrono>
#include <cstdint>
#include <deque>
#include <optional>

namespace tks {
    struct AudioSyncPolicy {
        // 小于该偏差时视为时间抖动，不裁剪也不补静音
        std::chrono::milliseconds joinTolerance{ 2 };
        // 无新数据超过该时长后，主动生成静音，给迟到数据留出保持窗口
        std::chrono::milliseconds silenceHoldback{ 200 };
        // 漂移估计/补偿周期
        std::chrono::milliseconds driftCorrectionPeriod{ 1000 };
        // 软补偿允许的最大速率修正（相对值，0.001 即 1000ppm）
        double maxDriftCompensationRatio = 0.001;
        // 对残差的修正增益，避免对单次时间戳抖动过反应
        double driftCompensationGain = 0.5;
        bool compensateDrift = true;
    };

    struct AudioTimelineStats {
        uint64_t inputChunks = 0;
        int64_t inputSamples = 0;
        int64_t outputSamples = 0;
        int64_t silenceSamples = 0;
        int64_t trimmedSamples = 0;
        uint64_t gaps = 0;
        uint64_t overlaps = 0;
        uint64_t converterResets = 0;
        uint64_t driftCompensations = 0;
        int64_t lastDriftSamples = 0;
        int64_t maxAbsDriftSamples = 0;
        int64_t untrimmedTailSamples = 0;
    };

    // 以录制起点为 0 的音频时间线。
    // 输出的 AudioSamples 已统一为目标格式，PTS/timebase 分别为录制相对采样数与 1/targetRate。
    class AudioTimeline {
    public:
        AudioTimeline() = default;
        ~AudioTimeline() = default;
        AudioTimeline(const AudioTimeline&) = delete;
        AudioTimeline& operator=(const AudioTimeline&) = delete;
        AudioTimeline(AudioTimeline&&) noexcept = default;
        AudioTimeline& operator=(AudioTimeline&&) noexcept = default;

        void begin(const av::Timestamp& startQpc, const AudioFormat& targetFormat, const AudioSyncPolicy& policy);
        void pushChunk(TimedAudioChunk&& chunk);
        void markStop(const av::Timestamp& stopQpc);
        void pump(const av::Timestamp& nowQpc);
        void finish();

        [[nodiscard]] std::optional<av::AudioSamples> popOutput();
        [[nodiscard]] bool isActive() const noexcept { return this->active_; }
        [[nodiscard]] bool isFinished() const noexcept { return this->finished_; }
        [[nodiscard]] const AudioTimelineStats& stats() const noexcept { return this->stats_; }

        void reset() noexcept;

    private:
        [[nodiscard]] av::AudioSamples SliceInput(const av::AudioSamples& source, int offset, int count) const;
        [[nodiscard]] int64_t EffectiveEndSamples() const noexcept;
        [[nodiscard]] int64_t TargetSamplesForTicks(int64_t ticks) const noexcept;
        [[nodiscard]] int64_t SourceSamplesForTicks(int64_t ticks, int sourceRate) const noexcept;
        [[nodiscard]] int64_t TicksForSourceSamples(int samples, int sourceRate) const noexcept;
        [[nodiscard]] int64_t TicksFromDuration(std::chrono::nanoseconds duration) const noexcept;

        void AppendConverted(std::deque<av::AudioSamples>& converted);
        void EmitSilence(int64_t samples);
        void FlushConverter();
        void ResetDriftController() noexcept;
        void UpdateDriftController(int64_t sourceEndTicks);
        void TrimOutputTail(int64_t samples);

        bool active_ = false;
        bool stopKnown_ = false;
        bool finished_ = false;
        av::Timestamp startQpc_{};
        av::Timestamp stopQpc_{};
        int64_t startTicks_ = 0;
        int64_t stopTicks_ = 0;
        AudioFormat targetFormat_{};
        AudioSyncPolicy policy_{};
        AudioStreamConverter converter_;
        std::deque<av::AudioSamples> output_{};
        int64_t cursorSamples_ = 0;
        int64_t lastSourceEndTicks_ = 0;
        bool hasSource_ = false;
        int64_t driftCheckCursorSamples_ = 0;
        AudioTimelineStats stats_{};
    };
}
