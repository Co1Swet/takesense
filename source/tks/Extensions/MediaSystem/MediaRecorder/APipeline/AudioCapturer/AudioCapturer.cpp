#include "AudioCapturer.hpp"
#include <tks/Extensions/MediaSystem/Audio/AudioClock.hpp>
#include <tks/Extensions/MediaSystem/Audio/AudioSourceManager.hpp>
#include <libavutil/channel_layout.h>
#include <libavutil/mathematics.h>
#include <objbase.h>
#include <algorithm>
#include <cstring>
#include <format>
#include <optional>
#include <thread>

namespace {
    // 音频采集 worker 需要远低于默认 20ms 的周期阈值，否则事件后处理会被统一节流。
    constexpr auto kAudioCapturerSleepThreshold = std::chrono::milliseconds(1);
    // WASAPI 端点缓冲容量，不是事件周期。
    constexpr REFERENCE_TIME kCaptureBufferDuration = 5'000'000; // 500ms
    constexpr auto kDeviceRetryInterval = std::chrono::seconds(1);
    constexpr auto kDeviceRetrySleep = std::chrono::milliseconds(200);
    constexpr auto kDeviceCheckInterval = std::chrono::seconds(1);
    constexpr int64_t kQpcTicksPerSecond = 10'000'000;

    constexpr GUID kSubtypePcm{
        0x00000001, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 }
    };
    constexpr GUID kSubtypeIeeeFloat{
        0x00000003, 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 }
    };

    bool IsGuidEqual(const GUID& left, const GUID& right) noexcept {
        return std::memcmp(&left, &right, sizeof(GUID)) == 0;
    }

    uint64_t ResolveChannelLayout(const WAVEFORMATEX* format) {
        AVChannelLayout layout{};
        if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
            format->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
            const auto* extensible = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format);
            if (extensible->dwChannelMask != 0) {
                AVChannelLayout masked{};
                if (av_channel_layout_from_mask(&masked, extensible->dwChannelMask) >= 0) {
                    if (masked.order == AV_CHANNEL_ORDER_NATIVE &&
                        masked.nb_channels == format->nChannels) {
                        const uint64_t mask = masked.u.mask;
                        av_channel_layout_uninit(&masked);
                        return mask;
                    }
                }
                av_channel_layout_uninit(&masked);
            }
        }

        av_channel_layout_default(&layout, format->nChannels);
        const uint64_t mask = layout.order == AV_CHANNEL_ORDER_NATIVE ? layout.u.mask : 0;
        av_channel_layout_uninit(&layout);
        return mask;
    }

    std::optional<tks::AudioFormat> ParseMixFormat(const WAVEFORMATEX* format) {
        if (!format || format->nSamplesPerSec == 0 || format->nChannels == 0 || format->wBitsPerSample == 0) {
            return std::nullopt;
        }
        const WORD bits = format->wBitsPerSample;
        if (format->nBlockAlign != 0 &&
            format->nBlockAlign != format->nChannels * (bits / 8)) {
            return std::nullopt;
        }

        bool isFloat = false;
        bool isPcm = false;
        if (format->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
            isFloat = true;
        }
        else if (format->wFormatTag == WAVE_FORMAT_PCM) {
            isPcm = true;
        }
        else if (format->wFormatTag == WAVE_FORMAT_EXTENSIBLE &&
            format->cbSize >= sizeof(WAVEFORMATEXTENSIBLE) - sizeof(WAVEFORMATEX)) {
            const auto* extensible = reinterpret_cast<const WAVEFORMATEXTENSIBLE*>(format);
            if (extensible->Samples.wValidBitsPerSample != 0 &&
                extensible->Samples.wValidBitsPerSample != bits) {
                // 例如 32-bit 容器里只有 24-bit 有效位，当前源接口不隐式做位深转换。
                return std::nullopt;
            }
            if (IsGuidEqual(extensible->SubFormat, kSubtypeIeeeFloat)) {
                isFloat = true;
            }
            else if (IsGuidEqual(extensible->SubFormat, kSubtypePcm)) {
                isPcm = true;
            }
            else {
                return std::nullopt;
            }
        }
        else {
            return std::nullopt;
        }

        AVSampleFormat sampleFormat = AV_SAMPLE_FMT_NONE;
        if (isFloat) {
            if (bits == 32) {
                sampleFormat = AV_SAMPLE_FMT_FLT;
            }
            else if (bits == 64) {
                sampleFormat = AV_SAMPLE_FMT_DBL;
            }
        }
        else if (isPcm) {
            if (bits == 8) {
                sampleFormat = AV_SAMPLE_FMT_U8;
            }
            else if (bits == 16) {
                sampleFormat = AV_SAMPLE_FMT_S16;
            }
            else if (bits == 32) {
                sampleFormat = AV_SAMPLE_FMT_S32;
            }
        }
        if (sampleFormat == AV_SAMPLE_FMT_NONE) {
            return std::nullopt;
        }

        const uint64_t layout = ResolveChannelLayout(format);
        if (layout == 0) {
            return std::nullopt;
        }
        return tks::AudioFormat{
            static_cast<int>(format->nSamplesPerSec),
            static_cast<int>(format->nChannels),
            layout,
            av::SampleFormat(sampleFormat)
        };
    }

    bool FillAudioSamples(av::AudioSamples& samples, const BYTE* data, bool silent, int frames) {
        const int planes = samples.isPlanar() ? samples.channelsCount() : 1;
        const bool unsigned8 = samples.sampleFormat() == AV_SAMPLE_FMT_U8 ||
            samples.sampleFormat() == AV_SAMPLE_FMT_U8P;
        if (silent) {
            for (int plane = 0; plane < planes; ++plane) {
                std::memset(samples.data(plane), unsigned8 ? 0x80 : 0x00, samples.size(plane));
            }
            return true;
        }
        if (!data) {
            return false;
        }
        const size_t bytesPerSample = samples.sampleFormat().bytesPerSample();
        const size_t validBytes = static_cast<size_t>(frames) * samples.channelsCount() * bytesPerSample;
        std::memcpy(samples.data(0), data, std::min(samples.size(0), validBytes));
        return true;
    }
}

std::string_view AudioCapturer::GetSourceId() const noexcept {
    return GetLeafName();
}

bool AudioCapturer::IsAvailable() const noexcept {
    return this->available_.load(std::memory_order_acquire);
}

std::string_view AudioCapturer::GetNotAvailableReason() const noexcept {
    const char* reason = this->unavailableReason_.load(std::memory_order_acquire);
    return reason ? std::string_view(reason) : std::string_view{};
}

bool AudioCapturer::Start(tks::IAudioSourceSink& sink) {
    std::unique_lock lock(this->sinkMutex_);
    if (this->sink_) {
        this->LogWarning("音频源已有活动 sink，拒绝重复 Start");
        return false;
    }
    if (!this->IsAvailable()) {
        this->LogWarning(std::format("音频源当前不可用：{}", this->GetNotAvailableReason()));
        return false;
    }
    this->sink_ = &sink;
    return true;
}

void AudioCapturer::Stop() noexcept {
    std::unique_lock lock(this->sinkMutex_);
    this->sink_ = nullptr;
}

bool AudioCapturer::Init() {
    if (auto* manager = this->FindModule<AudioSourceManager>()) {
        manager->AddSource(*this);
    }
    else {
        this->LogError("未找到 AudioSourceManager，音频源不会出现在源列表中");
    }

    // 线程在启动时就指定低休眠阈值；首次启动任务由 TaskSystem 立即排队。
    this->SendTask("AudioCapturer", "Init", []() {
        return ins->WorkerInit();
        }, kAudioCapturerSleepThreshold);
    return true;
}

bool AudioCapturer::Deinit() {
    this->exitRequested_.store(true, std::memory_order_release);
    this->Stop();

    for (int i = 0; i < 300 && !this->workerFinished_.load(std::memory_order_acquire); ++i) {
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    if (!this->workerFinished_.load(std::memory_order_acquire)) {
        this->LogWarning("音频采集线程停止超时");
    }
    return true;
}

bool AudioCapturer::EnsureComOnWorker() {
    if (this->comInitialized_ || this->comAlreadyInitialized_) {
        return true;
    }
    const HRESULT hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    if (SUCCEEDED(hr)) {
        this->comInitialized_ = true;
        return true;
    }
    if (hr == RPC_E_CHANGED_MODE) {
        // 线程已被其它代码初始化过 COM，可继续使用，但不由本模块反初始化。
        this->comAlreadyInitialized_ = true;
        return true;
    }
    this->unavailableReason_.store("COM 初始化失败", std::memory_order_release);
    this->LogError(std::format("音频采集线程 CoInitializeEx 失败: 0x{:08X}", static_cast<unsigned>(hr)));
    return false;
}

bool AudioCapturer::WorkerInit() {
    if (this->exitRequested_.load(std::memory_order_acquire)) {
        this->workerFinished_.store(true, std::memory_order_release);
        return false;
    }
    this->EnsureComOnWorker();
    this->TryInitDeviceOnWorker();

    // 之后每轮只负责读事件/读空 WASAPI packet；阈值保持低值。
    this->SendTask("AudioCapturer", "CaptureLoop", []() {
        return ins->CaptureCycle();
        }, kAudioCapturerSleepThreshold);
    return false;
}

bool AudioCapturer::TryInitDeviceOnWorker() {
    if (this->deviceReady_.load(std::memory_order_acquire)) {
        return true;
    }
    this->ReleaseDeviceOnWorker(false);

    if (!this->EnsureComOnWorker()) {
        return false;
    }
    try {
        if (!this->enumerator_) {
            const HRESULT initHr = CoCreateInstance(
                __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL, IID_PPV_ARGS(&this->enumerator_));
            if (FAILED(initHr)) {
                this->unavailableReason_.store("音频设备枚举器创建失败", std::memory_order_release);
                this->LogError(std::format("音频设备枚举器创建失败: 0x{:08X}", static_cast<unsigned>(initHr)));
                return false;
            }
        }

        Microsoft::WRL::ComPtr<IMMDevice> device;
        HRESULT hr = this->enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, &device);
        if (FAILED(hr)) {
            this->unavailableReason_.store("默认播放设备不可用", std::memory_order_release);
            this->LogWarning(std::format("获取默认播放设备失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        std::wstring nextDeviceId;
        if (LPWSTR rawId = nullptr; SUCCEEDED(device->GetId(&rawId)) && rawId) {
            nextDeviceId = rawId;
            CoTaskMemFree(rawId);
        }

        Microsoft::WRL::ComPtr<IAudioClient> client;
        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr,
            reinterpret_cast<void**>(client.GetAddressOf()));
        if (FAILED(hr)) {
            this->unavailableReason_.store("音频客户端激活失败", std::memory_order_release);
            this->LogWarning(std::format("激活 IAudioClient 失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        WAVEFORMATEX* rawFormat = nullptr;
        hr = client->GetMixFormat(&rawFormat);
        if (FAILED(hr) || !rawFormat) {
            this->unavailableReason_.store("获取混音格式失败", std::memory_order_release);
            this->LogWarning(std::format("获取混音格式失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        const auto parsedFormat = ParseMixFormat(rawFormat);
        if (!parsedFormat) {
            CoTaskMemFree(rawFormat);
            this->unavailableReason_.store("不支持的混音格式", std::memory_order_release);
            this->LogError("当前播放设备的混音格式不是受支持的 PCM/float 格式");
            return false;
        }

        const HANDLE newEvent = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!newEvent) {
            CoTaskMemFree(rawFormat);
            this->unavailableReason_.store("采集事件创建失败", std::memory_order_release);
            this->LogError("创建音频采集事件失败");
            return false;
        }

        hr = client->Initialize(
            AUDCLNT_SHAREMODE_SHARED,
            AUDCLNT_STREAMFLAGS_LOOPBACK | AUDCLNT_STREAMFLAGS_EVENTCALLBACK,
            kCaptureBufferDuration, 0, rawFormat, nullptr);
        if (FAILED(hr)) {
            CoTaskMemFree(rawFormat);
            CloseHandle(newEvent);
            this->unavailableReason_.store("音频回环初始化失败", std::memory_order_release);
            this->LogWarning(std::format("初始化音频回环失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        Microsoft::WRL::ComPtr<IAudioCaptureClient> capture;
        hr = client->GetService(IID_PPV_ARGS(&capture));
        if (FAILED(hr)) {
            CoTaskMemFree(rawFormat);
            CloseHandle(newEvent);
            this->unavailableReason_.store("音频采集服务获取失败", std::memory_order_release);
            this->LogWarning(std::format("获取 IAudioCaptureClient 失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        hr = client->SetEventHandle(newEvent);
        if (FAILED(hr)) {
            CoTaskMemFree(rawFormat);
            CloseHandle(newEvent);
            this->unavailableReason_.store("采集事件句柄设置失败", std::memory_order_release);
            this->LogWarning(std::format("设置音频采集事件失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        hr = client->Start();
        if (FAILED(hr)) {
            CoTaskMemFree(rawFormat);
            CloseHandle(newEvent);
            this->unavailableReason_.store("音频回环启动失败", std::memory_order_release);
            this->LogWarning(std::format("启动音频回环失败: 0x{:08X}", static_cast<unsigned>(hr)));
            return false;
        }

        this->audioClient_ = std::move(client);
        this->captureClient_ = std::move(capture);
        this->mixFormat_ = rawFormat;
        this->captureEvent_ = newEvent;
        this->deviceId_ = std::move(nextDeviceId);
        this->captureFormat_ = *parsedFormat;
        this->deviceReady_.store(true, std::memory_order_release);
        this->available_.store(true, std::memory_order_release);
        this->unavailableReason_.store("", std::memory_order_release);
        this->nextDeviceCheckTime_ = std::chrono::steady_clock::now() + kDeviceCheckInterval;

        this->LogInfo(std::format("音频捕获已启动，采样率={}，通道数={}，位深={}，格式={}",
            this->captureFormat_.sampleRate, this->captureFormat_.channels,
            rawFormat->wBitsPerSample, this->captureFormat_.sampleFormat.name()));
        return true;
    }
    catch (const std::exception& e) {
        this->ReleaseDeviceOnWorker(true);
        this->unavailableReason_.store("音频设备初始化异常", std::memory_order_release);
        this->LogError(std::format("音频设备初始化异常: {}", e.what()));
        return false;
    }
}

void AudioCapturer::ReleaseDeviceOnWorker(bool markUnavailable) noexcept {
    if (this->captureClient_) {
        this->captureClient_.Reset();
    }
    if (this->audioClient_) {
        this->audioClient_->Stop();
        this->audioClient_.Reset();
    }
    if (this->mixFormat_) {
        CoTaskMemFree(this->mixFormat_);
        this->mixFormat_ = nullptr;
    }
    if (this->captureEvent_) {
        CloseHandle(this->captureEvent_);
        this->captureEvent_ = nullptr;
    }
    this->deviceId_.clear();
    this->captureFormat_ = {};
    this->deviceReady_.store(false, std::memory_order_release);
    if (markUnavailable) {
        this->available_.store(false, std::memory_order_release);
    }
}

void AudioCapturer::CleanupOnWorker() noexcept {
    this->ReleaseDeviceOnWorker(true);
    this->Stop();
    if (this->enumerator_) {
        this->enumerator_.Reset();
    }
    if (this->comInitialized_) {
        CoUninitialize();
        this->comInitialized_ = false;
    }
    this->comAlreadyInitialized_ = false;
    this->workerFinished_.store(true, std::memory_order_release);
}

void AudioCapturer::HandleDeviceErrorOnWorker(HRESULT hr, const char* action) noexcept {
    this->LogWarning(std::format("{}失败: 0x{:08X}，音频设备将重建", action, static_cast<unsigned>(hr)));
    this->ReleaseDeviceOnWorker(true);
    this->unavailableReason_.store("音频设备异常，正在重试", std::memory_order_release);
    this->nextRetryTime_ = std::chrono::steady_clock::now();
}

bool AudioCapturer::CheckDefaultDeviceChangedOnWorker() {
    if (!this->deviceReady_.load(std::memory_order_acquire) || !this->enumerator_) {
        return false;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now < this->nextDeviceCheckTime_) {
        return false;
    }
    this->nextDeviceCheckTime_ = now + kDeviceCheckInterval;

    Microsoft::WRL::ComPtr<IMMDevice> currentDevice;
    const HRESULT hr = this->enumerator_->GetDefaultAudioEndpoint(eRender, eConsole, &currentDevice);
    if (FAILED(hr) || !currentDevice) {
        return false;
    }
    std::wstring currentId;
    if (LPWSTR rawId = nullptr; SUCCEEDED(currentDevice->GetId(&rawId)) && rawId) {
        currentId = rawId;
        CoTaskMemFree(rawId);
    }
    if (currentId.empty() || this->deviceId_.empty() || currentId == this->deviceId_) {
        return false;
    }

    this->LogInfo("默认播放设备已变化，重建音频回环");
    this->ReleaseDeviceOnWorker(true);
    this->unavailableReason_.store("默认播放设备已变化，正在切换", std::memory_order_release);
    this->nextRetryTime_ = std::chrono::steady_clock::now();
    return true;
}

bool AudioCapturer::DrainPacketsOnWorker() {
    for (;;) {
        UINT32 nextPacketSize = 0;
        HRESULT hr = this->captureClient_->GetNextPacketSize(&nextPacketSize);
        if (FAILED(hr)) {
            this->HandleDeviceErrorOnWorker(hr, "GetNextPacketSize");
            return false;
        }
        if (nextPacketSize == 0) {
            return true;
        }

        BYTE* data = nullptr;
        UINT32 frames = 0;
        DWORD flags = 0;
        UINT64 devicePosition = 0;
        UINT64 qpcPosition = 0;
        hr = this->captureClient_->GetBuffer(&data, &frames, &flags, &devicePosition, &qpcPosition);
        if (FAILED(hr)) {
            this->HandleDeviceErrorOnWorker(hr, "GetBuffer");
            return false;
        }
        if (frames == 0) {
            this->captureClient_->ReleaseBuffer(0);
            continue;
        }

        std::shared_lock sinkLock(this->sinkMutex_);
        if (this->sink_) {
            const int framesInt = static_cast<int>(frames);
            const bool timestampError = (flags & AUDCLNT_BUFFERFLAGS_TIMESTAMP_ERROR) != 0;
            const bool silent = (flags & AUDCLNT_BUFFERFLAGS_SILENT) != 0;
            const int64_t fallbackTicks = tks::NowQpc().timestamp(tks::QpcTimeBase) -
                av_rescale_rnd(framesInt, kQpcTicksPerSecond, this->captureFormat_.sampleRate, AV_ROUND_NEAR_INF);
            const int64_t timestampTicks = timestampError
                ? fallbackTicks
                : static_cast<int64_t>(qpcPosition);

            av::AudioSamples samples;
            if (samples.init(
                this->captureFormat_.sampleFormat, framesInt,
                this->captureFormat_.channelLayout, this->captureFormat_.sampleRate) >= 0 &&
                FillAudioSamples(samples, data, silent, framesInt)) {
                samples.setComplete(true);
                samples.setTimeBase(tks::QpcTimeBase);
                samples.setPts(av::Timestamp(timestampTicks, tks::QpcTimeBase));

                tks::TimedAudioChunk chunk;
                chunk.samples = std::move(samples);
                chunk.flags.silent = silent;
                chunk.flags.dataDiscontinuity = (flags & AUDCLNT_BUFFERFLAGS_DATA_DISCONTINUITY) != 0;
                chunk.flags.timestampError = timestampError;

                const HRESULT releaseHr = this->captureClient_->ReleaseBuffer(frames);
                if (FAILED(releaseHr)) {
                    this->HandleDeviceErrorOnWorker(releaseHr, "ReleaseBuffer");
                    return false;
                }
                this->sink_->OnAudioChunk(std::move(chunk));
                continue;
            }
        }

        const HRESULT releaseHr = this->captureClient_->ReleaseBuffer(frames);
        if (FAILED(releaseHr)) {
            this->HandleDeviceErrorOnWorker(releaseHr, "ReleaseBuffer");
            return false;
        }
    }
}

bool AudioCapturer::CaptureCycle() {
    if (this->exitRequested_.load(std::memory_order_acquire)) {
        this->CleanupOnWorker();
        return false;
    }

    if (!this->deviceReady_.load(std::memory_order_acquire)) {
        const auto now = std::chrono::steady_clock::now();
        if (now >= this->nextRetryTime_) {
            if (this->EnsureComOnWorker() && this->TryInitDeviceOnWorker()) {
                // 设备恢复，本轮直接进入事件等待。
            }
            else {
                this->nextRetryTime_ = std::chrono::steady_clock::now() + kDeviceRetryInterval;
            }
        }
        if (!this->deviceReady_.load(std::memory_order_acquire)) {
            std::this_thread::sleep_for(kDeviceRetrySleep);
            if (this->exitRequested_.load(std::memory_order_acquire)) {
                this->CleanupOnWorker();
                return false;
            }
            return true;
        }
    }

    if (this->CheckDefaultDeviceChangedOnWorker()) {
        return true;
    }

    const DWORD wait = WaitForSingleObject(this->captureEvent_, 1000);
    if (this->exitRequested_.load(std::memory_order_acquire)) {
        this->CleanupOnWorker();
        return false;
    }
    if (wait == WAIT_TIMEOUT) {
        return true;
    }
    if (wait != WAIT_OBJECT_0) {
        this->HandleDeviceErrorOnWorker(HRESULT_FROM_WIN32(GetLastError()), "WaitForSingleObject");
        return true;
    }
    this->DrainPacketsOnWorker();
    return true;
}
