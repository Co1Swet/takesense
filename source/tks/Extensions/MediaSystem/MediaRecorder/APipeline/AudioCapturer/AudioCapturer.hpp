#pragma once
#include <tks/Extensions/MediaSystem/MediaModuleBase.hpp>
#include <tks/Extensions/MediaSystem/Audio/IAudioSource.hpp>
#include <audioclient.h>
#include <mmdeviceapi.h>
#include <atomic>
#include <chrono>
#include <shared_mutex>
#include <string>
#include <wrl/client.h>

// 默认系统声音回环源。模块身份保留，采集能力以 IAudioSource 暴露给
// AudioSourceManager / AEncodeHelper，不再直接感知编码器和录制状态。
class AudioCapturer final : public MediaModule<AudioCapturer>, public tks::IAudioSource {
    Microsoft::WRL::ComPtr<IMMDeviceEnumerator> enumerator_;
    Microsoft::WRL::ComPtr<IAudioClient> audioClient_;
    Microsoft::WRL::ComPtr<IAudioCaptureClient> captureClient_;
    WAVEFORMATEX* mixFormat_ = nullptr;
    HANDLE captureEvent_ = nullptr;
    std::wstring deviceId_{};
    tks::AudioFormat captureFormat_{};

    std::shared_mutex sinkMutex_;
    tks::IAudioSourceSink* sink_ = nullptr;

    std::atomic<bool> exitRequested_{ false };
    std::atomic<bool> workerFinished_{ false };
    std::atomic<bool> deviceReady_{ false };
    std::atomic<bool> available_{ false };
    std::atomic<const char*> unavailableReason_{ "尚未初始化" };

    // 以下状态只在 AudioCapturer worker 线程访问。
    bool comInitialized_ = false;
    bool comAlreadyInitialized_ = false;
    std::chrono::steady_clock::time_point nextRetryTime_{};
    std::chrono::steady_clock::time_point nextDeviceCheckTime_{};

    bool Init() override;
    bool Deinit() override;

    bool WorkerInit();
    bool CaptureCycle();
    bool EnsureComOnWorker();
    bool TryInitDeviceOnWorker();
    void ReleaseDeviceOnWorker(bool markUnavailable) noexcept;
    void CleanupOnWorker() noexcept;
    void HandleDeviceErrorOnWorker(HRESULT hr, const char* action) noexcept;
    bool CheckDefaultDeviceChangedOnWorker();
    bool DrainPacketsOnWorker();

public:
    std::string_view GetSourceId() const noexcept override;
    bool IsAvailable() const noexcept override;
    std::string_view GetNotAvailableReason() const noexcept override;
    bool Start(tks::IAudioSourceSink& sink) override;
    void Stop() noexcept override;
};
