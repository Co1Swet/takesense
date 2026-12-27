#include "AEncodeHelper.hpp"
#include <tks/Extensions/MediaSystem/Audio/AudioClock.hpp>
#include <tks/Extensions/MediaSystem/Audio/AudioSourceManager.hpp>
#include <format>

bool AEncodeHelper::Init() {
    this->SubscribeSync("MediaSync/SetOn", [](tks::Message& msg) {
        auto&& [info] = msg.Access<tks::AVStartInfo>();
        ins->SetOn(info);
        });
    this->SubscribeSync("MediaSync/SetOff", [](auto&&...) {
        ins->SetOff();
        });
    this->SubscribeSync("MediaSync/StateReport", [](auto&&...) {
        std::lock_guard lock(ins->stateMutex_);
        ins->LogInfo(std::format("音频链路状态：{}", ins->audioActive_ ? "运行中" : "空闲"));
        ins->LogInfo(std::format("音频编码器状态：{}", (ins->encoder_ && ins->encoder_->isOpen()) ? "已打开" : "未打开"));
        if (ins->timeline_) {
            const auto& stats = ins->timeline_->stats();
            ins->LogInfo(std::format(
                "音频时间线：输入段={} 输入采样={} 输出采样={} 补静音={} 裁剪={} 缺口={} 重叠={} 漂移修正={}",
                stats.inputChunks, stats.inputSamples, stats.outputSamples, stats.silenceSamples,
                stats.trimmedSamples, stats.gaps, stats.overlaps, stats.driftCompensations));
            ins->LogInfo(std::format("音频漂移残差：最近={} 最大绝对值={}",
                stats.lastDriftSamples, stats.maxAbsDriftSamples));
        }
        ins->LogInfo(std::format("音频队列丢弃段数：{}", ins->droppedChunks_.load(std::memory_order_relaxed)));
        });
    return true;
}

bool AEncodeHelper::Deinit() {
    std::lock_guard lock(this->stateMutex_);
    this->ResetSessionLocked();
    return true;
}

void AEncodeHelper::OnAudioChunk(tks::TimedAudioChunk&& chunk) noexcept {
    try {
        if (!this->incomingChunks_.enqueue(std::move(chunk))) {
            this->droppedChunks_.fetch_add(1, std::memory_order_relaxed);
        }
    }
    catch (...) {
        this->droppedChunks_.fetch_add(1, std::memory_order_relaxed);
    }
}

void AEncodeHelper::ResetSessionLocked() noexcept {
    if (this->activeSource_) {
        this->activeSource_->Stop();
        this->activeSource_ = nullptr;
    }
    this->encoder_.reset();
    this->timeline_.reset();
    this->readyPackets_.clear();
    tks::TimedAudioChunk stale;
    while (this->incomingChunks_.try_dequeue(stale)) {}
    this->audioActive_ = false;
    this->stopRequested_ = false;
    this->encoderFinished_ = false;
}

void AEncodeHelper::SetOn(const tks::AVStartInfo& info) {
    std::lock_guard lock(this->stateMutex_);
    this->ResetSessionLocked();

    if (info.startAsAdvancedMode) {
        this->LogInfo("高级录制模式，不打开音频捕获");
        return;
    }
    if (!info.pOutCtx) {
        this->LogError("音频输出上下文为空，本次仅录制视频");
        return;
    }
    if (!info.startQpc.isValid()) {
        this->LogError("音频录制起点 QPC 无效，本次仅录制视频");
        return;
    }

    auto* sourceManager = this->FindModule<AudioSourceManager>();
    auto* source = sourceManager ? sourceManager->GetCurrentSource() : nullptr;
    if (!source) {
        this->LogError("未找到可用的音频源，本次仅录制视频");
        return;
    }

    tks::AudioEncodingSettings settings{};
    settings.sampleRate = this->audioSampleRate.load(std::memory_order_acquire);
    settings.channels = this->audioChannels.load(std::memory_order_acquire);
    settings.bitRate = this->bitRate.load(std::memory_order_acquire);

    tks::Mp3AudioEncoder encoder;
    tks::AudioTimeline timeline;
    bool sourceStarted = false;
    try {
        encoder.open(settings);
        const auto targetFormat = encoder.targetFormat();
        timeline.begin(info.startQpc, targetFormat, this->syncPolicy_);

        tks::TimedAudioChunk stale;
        while (this->incomingChunks_.try_dequeue(stale)) {}

        if (!source->Start(*this)) {
            this->LogError(std::format("音频源 {} 启动失败，本次仅录制视频", source->GetSourceId()));
            encoder.close();
            return;
        }
        sourceStarted = true;
        this->activeSource_ = source;

        this->encoder_.emplace(std::move(encoder));
        this->timeline_.emplace(std::move(timeline));
        this->encoder_->attach(*info.pOutCtx);
        this->audioActive_ = true;
        this->stopRequested_ = false;
        this->encoderFinished_ = false;
        this->droppedChunks_.store(0, std::memory_order_relaxed);

        this->LogSucc(std::format("音频源 {} 已启动：{}Hz {}声道 {} {}bps",
            source->GetSourceId(), targetFormat.sampleRate, targetFormat.channels,
            targetFormat.sampleFormat.name(), settings.bitRate));
    }
    catch (const std::exception& e) {
        if (sourceStarted) {
            source->Stop();
        }
        this->activeSource_ = nullptr;
        this->ResetSessionLocked();
        this->LogError(std::format("启动音频链路失败，本次仅录制视频：{}", e.what()));
    }
}

void AEncodeHelper::SetOff() {
    std::lock_guard lock(this->stateMutex_);
    if (!this->audioActive_) {
        return;
    }
    if (this->activeSource_) {
        this->activeSource_->Stop();
        this->activeSource_ = nullptr;
    }
    if (this->timeline_ && !this->timeline_->isFinished()) {
        this->timeline_->markStop(tks::NowQpc());
    }
    this->stopRequested_ = true;
}

void AEncodeHelper::DrainIncomingLocked() {
    tks::TimedAudioChunk chunk;
    while (this->incomingChunks_.try_dequeue(chunk)) {
        if (this->timeline_) {
            this->timeline_->pushChunk(std::move(chunk));
        }
    }
}

void AEncodeHelper::DrainTimelineLocked() {
    if (!this->timeline_ || !this->encoder_) {
        return;
    }
    while (auto output = this->timeline_->popOutput()) {
        this->encoder_->pushSamples(std::move(*output), this->readyPackets_);
    }
}

std::optional<av::Packet> AEncodeHelper::TakeReadyPacketLocked() {
    if (this->readyPackets_.empty()) {
        return std::nullopt;
    }
    av::Packet packet = std::move(this->readyPackets_.front());
    this->readyPackets_.pop_front();
    return packet;
}

void AEncodeHelper::FailSessionLocked(const std::string& error) {
    this->LogError(std::string(error));
    this->ResetSessionLocked();
}

std::optional<av::Packet> AEncodeHelper::Encode() {
    std::lock_guard lock(this->stateMutex_);
    if (!this->audioActive_) {
        return std::nullopt;
    }
    try {
        const auto dropped = this->droppedChunks_.exchange(0, std::memory_order_relaxed);
        if (dropped > 0) {
            this->LogWarning(std::format("音频输入端丢弃了 {} 段数据", dropped));
        }
        this->DrainIncomingLocked();
        if (this->timeline_ && !this->timeline_->isFinished()) {
            this->timeline_->pump(tks::NowQpc());
            this->DrainTimelineLocked();
        }
        return this->TakeReadyPacketLocked();
    }
    catch (const std::exception& e) {
        this->FailSessionLocked(std::format("编码音频时发生异常：{}", e.what()));
        return std::nullopt;
    }
}

std::optional<av::Packet> AEncodeHelper::TrySetOff() {
    std::lock_guard lock(this->stateMutex_);
    if (!this->audioActive_) {
        return std::nullopt;
    }
    try {
        if (this->activeSource_) {
            this->activeSource_->Stop();
            this->activeSource_ = nullptr;
        }
        if (this->timeline_ && !this->timeline_->isFinished()) {
            if (!this->stopRequested_) {
                this->timeline_->markStop(tks::NowQpc());
                this->stopRequested_ = true;
            }
            this->DrainIncomingLocked();
            this->timeline_->finish();
            this->DrainTimelineLocked();
        }
        if (this->encoder_ && !this->encoderFinished_) {
            this->encoder_->finish(this->readyPackets_);
            this->encoderFinished_ = true;
        }
        if (auto packet = this->TakeReadyPacketLocked()) {
            return packet;
        }
        this->ResetSessionLocked();
        return std::nullopt;
    }
    catch (const std::exception& e) {
        this->FailSessionLocked(std::format("收尾音频时发生异常：{}", e.what()));
        return std::nullopt;
    }
}
