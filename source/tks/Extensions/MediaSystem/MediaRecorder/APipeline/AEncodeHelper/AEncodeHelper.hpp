#pragma once
#include <tks/Extensions/MediaSystem/MediaModuleBase.hpp>
#include <tks/Extensions/MediaSystem/Audio/AudioEncoding.hpp>
#include <tks/Extensions/MediaSystem/Audio/AudioTimeline.hpp>
#include <tks/Extensions/MediaSystem/Audio/IAudioSource.hpp>
#include <atomic>
#include <deque>
#include <mutex>
#include <optional>

class AEncodeHelper final : public MediaModule<AEncodeHelper>, public tks::IAudioSourceSink {
    TKSReflInt(bitRate, 320000);
    TKSReflInt(audioSampleRate, 48000);
    TKSReflInt(audioChannels, 2);

    std::mutex stateMutex_;
    moodycamel::ConcurrentQueue<tks::TimedAudioChunk> incomingChunks_;
    std::deque<av::Packet> readyPackets_;
    std::optional<tks::AudioTimeline> timeline_;
    std::optional<tks::Mp3AudioEncoder> encoder_;
    tks::IAudioSource* activeSource_ = nullptr;
    tks::AudioSyncPolicy syncPolicy_{};
    std::atomic<uint64_t> droppedChunks_{ 0 };

    bool audioActive_ = false;
    bool stopRequested_ = false;
    bool encoderFinished_ = false;

    bool Init() override;
    bool Deinit() override;
    void SetOn(const tks::AVStartInfo& info);
    void SetOff();
    void ResetSessionLocked() noexcept;
    void DrainIncomingLocked();
    void DrainTimelineLocked();
    void FailSessionLocked(const std::string& error);
    std::optional<av::Packet> TakeReadyPacketLocked();

public:
    void OnAudioChunk(tks::TimedAudioChunk&& chunk) noexcept override;
    std::optional<av::Packet> Encode();
    std::optional<av::Packet> TrySetOff();
};
