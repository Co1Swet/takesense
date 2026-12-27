#include "AudioTimeline.hpp"
#include <libavutil/mathematics.h>
#include <algorithm>
#include <cmath>
#include <cstring>
#include <format>
#include <limits>
#include <stdexcept>

namespace {
    constexpr int64_t kQpcTicksPerSecond = 10'000'000;
    constexpr int64_t kMaxSilenceBlock = 48'000 * 2;

    int64_t DurationToTicks(std::chrono::nanoseconds duration) {
        return duration.count() / 100;
    }

    bool IsUnsigned8BitFormat(av::SampleFormat format) {
        const auto raw = static_cast<AVSampleFormat>(format);
        return raw == AV_SAMPLE_FMT_U8 || raw == AV_SAMPLE_FMT_U8P;
    }
}

void tks::AudioTimeline::begin(const av::Timestamp& startQpc, const AudioFormat& targetFormat,
    const AudioSyncPolicy& policy) {
    if (!startQpc.isValid()) {
        throw std::invalid_argument("录制起点 QPC 时间无效");
    }
    if (!targetFormat.isValid()) {
        throw std::invalid_argument("音频时间线目标格式无效");
    }
    this->reset();
    this->startQpc_ = startQpc;
    this->startTicks_ = startQpc.timestamp(QpcTimeBase);
    this->targetFormat_ = targetFormat;
    this->policy_ = policy;
    this->active_ = true;
}

int64_t tks::AudioTimeline::TicksFromDuration(std::chrono::nanoseconds duration) const noexcept {
    return DurationToTicks(duration);
}

int64_t tks::AudioTimeline::TargetSamplesForTicks(int64_t ticks) const noexcept {
    return av_rescale_rnd(ticks, this->targetFormat_.sampleRate, kQpcTicksPerSecond, AV_ROUND_NEAR_INF);
}

int64_t tks::AudioTimeline::SourceSamplesForTicks(int64_t ticks, int sourceRate) const noexcept {
    return av_rescale_rnd(ticks, sourceRate, kQpcTicksPerSecond, AV_ROUND_NEAR_INF);
}

int64_t tks::AudioTimeline::TicksForSourceSamples(int samples, int sourceRate) const noexcept {
    return av_rescale_rnd(samples, kQpcTicksPerSecond, sourceRate, AV_ROUND_NEAR_INF);
}

av::AudioSamples tks::AudioTimeline::SliceInput(const av::AudioSamples& source, int offset, int count) const {
    if (offset < 0 || count <= 0 || offset + count > source.samplesCount()) {
        throw std::out_of_range("音频样本切片范围越界");
    }
    av::AudioSamples result;
    if (result.init(source.sampleFormat(), count, source.channelsLayout(), source.sampleRate()) < 0) {
        throw std::runtime_error("分配音频切片失败");
    }
    result.setComplete(true);
    const int bytesPerSample = static_cast<int>(source.sampleFormat().bytesPerSample());
    const int channels = source.channelsCount();
    if (source.isPlanar()) {
        for (int channel = 0; channel < channels; ++channel) {
            std::memcpy(
                result.data(channel),
                source.data(channel) + static_cast<size_t>(offset) * bytesPerSample,
                static_cast<size_t>(count) * bytesPerSample);
        }
    }
    else {
        std::memcpy(
            result.data(0),
            source.data(0) + static_cast<size_t>(offset) * channels * bytesPerSample,
            static_cast<size_t>(count) * channels * bytesPerSample);
    }
    return result;
}

int64_t tks::AudioTimeline::EffectiveEndSamples() const noexcept {
    return this->cursorSamples_ + this->converter_.delayOutputSamples();
}

void tks::AudioTimeline::AppendConverted(std::deque<av::AudioSamples>& converted) {
    const auto targetTimeBase = av::Rational(1, this->targetFormat_.sampleRate);
    for (auto& block : converted) {
        const int count = block.samplesCount();
        if (count <= 0) {
            continue;
        }
        block.setTimeBase(targetTimeBase);
        block.setPts(av::Timestamp(this->cursorSamples_, targetTimeBase));
        this->cursorSamples_ += count;
        this->stats_.outputSamples += count;
        this->output_.push_back(std::move(block));
    }
    converted.clear();
}

void tks::AudioTimeline::EmitSilence(int64_t samples) {
    const auto targetTimeBase = av::Rational(1, this->targetFormat_.sampleRate);
    while (samples > 0) {
        const int count = static_cast<int>(std::min<int64_t>(samples, kMaxSilenceBlock));
        av::AudioSamples silence(
            this->targetFormat_.sampleFormat, count,
            this->targetFormat_.channelLayout, this->targetFormat_.sampleRate);
        if (!silence.isValid()) {
            throw std::runtime_error("分配静音样本失败");
        }
        silence.setComplete(true);
        const int planes = silence.isPlanar() ? silence.channelsCount() : 1;
        const uint8_t fill = IsUnsigned8BitFormat(silence.sampleFormat()) ? 0x80 : 0x00;
        for (int plane = 0; plane < planes; ++plane) {
            std::memset(silence.data(plane), fill, silence.size(plane));
        }
        silence.setTimeBase(targetTimeBase);
        silence.setPts(av::Timestamp(this->cursorSamples_, targetTimeBase));
        this->cursorSamples_ += count;
        this->stats_.silenceSamples += count;
        this->stats_.outputSamples += count;
        this->output_.push_back(std::move(silence));
        samples -= count;
    }
}

void tks::AudioTimeline::FlushConverter() {
    if (!this->converter_.isConfigured()) {
        return;
    }
    std::deque<av::AudioSamples> tail;
    this->converter_.flush(tail);
    this->AppendConverted(tail);
    this->converter_.reset();
}

void tks::AudioTimeline::ResetDriftController() noexcept {
    this->driftCheckCursorSamples_ = this->cursorSamples_;
}

void tks::AudioTimeline::UpdateDriftController(int64_t sourceEndTicks) {
    if (!this->policy_.compensateDrift || !this->converter_.isConfigured()) {
        return;
    }
    const int64_t periodSamples = this->TargetSamplesForTicks(
        this->TicksFromDuration(this->policy_.driftCorrectionPeriod));
    if (periodSamples <= 0) {
        return;
    }

    const int64_t desired = this->TargetSamplesForTicks(sourceEndTicks - this->startTicks_);
    const int64_t effective = this->EffectiveEndSamples();
    const int64_t residual = desired - effective;
    this->stats_.lastDriftSamples = residual;
    this->stats_.maxAbsDriftSamples = std::max(this->stats_.maxAbsDriftSamples, std::llabs(residual));

    if (this->cursorSamples_ - this->driftCheckCursorSamples_ < periodSamples) {
        return;
    }
    const int64_t maxDelta = static_cast<int64_t>(
        std::floor(static_cast<double>(periodSamples) * this->policy_.maxDriftCompensationRatio));
    int64_t delta = std::llround(static_cast<double>(residual) * this->policy_.driftCompensationGain);
    delta = std::clamp(delta, -maxDelta, maxDelta);
    if (delta != 0) {
        this->converter_.setCompensation(static_cast<int>(delta), static_cast<int>(periodSamples));
        ++this->stats_.driftCompensations;
    }
    this->driftCheckCursorSamples_ = this->cursorSamples_;
}

void tks::AudioTimeline::pushChunk(TimedAudioChunk&& chunk) {
    if (!this->active_ || this->finished_ || !chunk.samples.isValid() || chunk.samples.samplesCount() <= 0) {
        return;
    }
    auto& input = chunk.samples;
    const int sourceRate = input.sampleRate();
    const uint64_t sourceLayout = input.channelsLayout();
    if (sourceRate <= 0 || input.channelsCount() <= 0 || sourceLayout == 0 || !input.pts().isValid()) {
        throw std::invalid_argument("音频源 chunk 的格式或时间戳无效");
    }

    const int sourceSamples = input.samplesCount();
    const int64_t chunkStartTicks = input.pts().timestamp(QpcTimeBase);
    const int64_t chunkEndTicks = chunkStartTicks + this->TicksForSourceSamples(sourceSamples, sourceRate);
    if (chunkEndTicks <= this->startTicks_ || (this->stopKnown_ && chunkStartTicks >= this->stopTicks_)) {
        return;
    }

    const int64_t keepStartRaw = std::clamp<int64_t>(
        this->SourceSamplesForTicks(this->startTicks_ - chunkStartTicks, sourceRate),
        0, sourceSamples);
    int64_t keepEndRaw = sourceSamples;
    if (this->stopKnown_) {
        keepEndRaw = std::clamp<int64_t>(
            this->SourceSamplesForTicks(this->stopTicks_ - chunkStartTicks, sourceRate),
            keepStartRaw, sourceSamples);
    }
    int keepStart = static_cast<int>(keepStartRaw);
    int keepEnd = static_cast<int>(keepEndRaw);
    if (keepEnd <= keepStart) {
        return;
    }

    const AudioFormat sourceFormat = AudioFormat::FromSamples(input);
    if (this->converter_.isConfigured() && this->converter_.inputFormat() != sourceFormat) {
        this->FlushConverter();
        this->ResetDriftController();
    }

    av::AudioSamples trimmed;
    if (keepStart > 0 || keepEnd < sourceSamples) {
        trimmed = this->SliceInput(input, keepStart, keepEnd - keepStart);
    }
    av::AudioSamples* samples = trimmed ? &trimmed : &input;
    int64_t keptStartTicks = chunkStartTicks + this->TicksForSourceSamples(keepStart, sourceRate);
    int keepCount = samples->samplesCount();

    const int64_t desiredStart = this->TargetSamplesForTicks(keptStartTicks - this->startTicks_);
    const int64_t tolerance = this->TargetSamplesForTicks(
        DurationToTicks(std::chrono::duration_cast<std::chrono::nanoseconds>(this->policy_.joinTolerance)));
    int64_t gap = desiredStart - this->EffectiveEndSamples();
    if (gap > tolerance) {
        this->FlushConverter();
        this->ResetDriftController();
        gap = desiredStart - this->EffectiveEndSamples();
        if (gap > 0) {
            this->EmitSilence(gap);
            ++this->stats_.gaps;
        }
    }
    else if (gap < -tolerance) {
        const int trim = static_cast<int>(std::clamp<int64_t>(
            this->SourceSamplesForTicks(-gap, sourceRate), 0, keepCount));
        if (trim > 0) {
            ++this->stats_.overlaps;
            this->stats_.trimmedSamples += trim;
            if (trim >= keepCount) {
                return;
            }
            av::AudioSamples overlapTrimmed;
            overlapTrimmed = this->SliceInput(*samples, trim, keepCount - trim);
            trimmed = std::move(overlapTrimmed);
            samples = &trimmed;
            keptStartTicks += this->TicksForSourceSamples(trim, sourceRate);
            keepCount -= trim;
            this->ResetDriftController();
        }
    }

    if (!this->converter_.isConfigured() || this->converter_.inputFormat() != sourceFormat) {
        this->converter_.configure(sourceFormat, this->targetFormat_);
        ++this->stats_.converterResets;
        this->ResetDriftController();
    }

    std::deque<av::AudioSamples> converted;
    this->converter_.convert(*samples, converted);
    this->AppendConverted(converted);

    ++this->stats_.inputChunks;
    this->stats_.inputSamples += keepCount;
    this->lastSourceEndTicks_ = keptStartTicks + this->TicksForSourceSamples(keepCount, sourceRate);
    this->hasSource_ = true;
    this->UpdateDriftController(this->lastSourceEndTicks_);
}

void tks::AudioTimeline::markStop(const av::Timestamp& stopQpc) {
    if (!this->active_ || this->finished_ || !stopQpc.isValid()) {
        return;
    }
    if (!this->stopKnown_) {
        this->stopKnown_ = true;
        this->stopQpc_ = stopQpc;
        this->stopTicks_ = stopQpc.timestamp(QpcTimeBase);
    }
}

void tks::AudioTimeline::pump(const av::Timestamp& nowQpc) {
    if (!this->active_ || this->finished_ || !nowQpc.isValid()) {
        return;
    }
    const int64_t nowTicks = nowQpc.timestamp(QpcTimeBase);
    const int64_t holdbackTicks = this->TicksFromDuration(
        std::chrono::duration_cast<std::chrono::nanoseconds>(this->policy_.silenceHoldback));
    const int64_t idleReferenceTicks = this->hasSource_ ? this->lastSourceEndTicks_ : this->startTicks_;
    if (nowTicks - idleReferenceTicks <= holdbackTicks) {
        return;
    }

    if (this->converter_.isConfigured()) {
        this->FlushConverter();
        this->ResetDriftController();
    }
    int64_t limitTicks = nowTicks - holdbackTicks;
    if (this->stopKnown_) {
        limitTicks = std::min(limitTicks, this->stopTicks_);
    }
    if (limitTicks <= this->startTicks_) {
        return;
    }
    const int64_t desired = this->TargetSamplesForTicks(limitTicks - this->startTicks_);
    if (desired > this->cursorSamples_) {
        this->EmitSilence(desired - this->cursorSamples_);
    }
}

void tks::AudioTimeline::TrimOutputTail(int64_t samples) {
    int64_t remaining = samples;
    while (remaining > 0 && !this->output_.empty()) {
        auto& back = this->output_.back();
        const int count = back.samplesCount();
        if (count <= remaining) {
            this->cursorSamples_ -= count;
            this->stats_.outputSamples -= count;
            remaining -= count;
            this->output_.pop_back();
        }
        else {
            const int keep = count - static_cast<int>(remaining);
            av::AudioSamples prefix = this->SliceInput(back, 0, keep);
            prefix.setTimeBase(back.timeBase());
            prefix.setPts(back.pts());
            this->cursorSamples_ -= remaining;
            this->stats_.outputSamples -= remaining;
            remaining = 0;
            back = std::move(prefix);
        }
    }
    this->stats_.untrimmedTailSamples = remaining;
}

void tks::AudioTimeline::finish() {
    if (!this->active_ || this->finished_) {
        return;
    }
    if (!this->stopKnown_) {
        throw std::logic_error("停止时间未设置，无法完成音频时间线");
    }
    this->FlushConverter();
    this->ResetDriftController();
    const int64_t desired = this->TargetSamplesForTicks(this->stopTicks_ - this->startTicks_);
    if (desired > this->cursorSamples_) {
        this->EmitSilence(desired - this->cursorSamples_);
    }
    else if (desired < this->cursorSamples_) {
        this->TrimOutputTail(this->cursorSamples_ - desired);
    }
    this->finished_ = true;
}

std::optional<av::AudioSamples> tks::AudioTimeline::popOutput() {
    if (this->output_.empty()) {
        return std::nullopt;
    }
    av::AudioSamples result = std::move(this->output_.front());
    this->output_.pop_front();
    return result;
}

void tks::AudioTimeline::reset() noexcept {
    this->active_ = false;
    this->stopKnown_ = false;
    this->finished_ = false;
    this->startQpc_ = {};
    this->stopQpc_ = {};
    this->startTicks_ = 0;
    this->stopTicks_ = 0;
    this->targetFormat_ = {};
    this->policy_ = {};
    this->converter_.reset();
    this->output_.clear();
    this->cursorSamples_ = 0;
    this->lastSourceEndTicks_ = 0;
    this->hasSource_ = false;
    this->driftCheckCursorSamples_ = 0;
    this->stats_ = {};
}
