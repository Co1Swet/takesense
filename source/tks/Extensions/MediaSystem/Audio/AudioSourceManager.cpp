#include "AudioSourceManager.hpp"
#include <algorithm>
#include <memory>
#include <mutex>

namespace {
    bool HasSameId(const tks::IAudioSource* source, std::string_view id) {
        return source && source->GetSourceId() == id;
    }
}

bool AudioSourceManager::Init() {
    return true;
}

void AudioSourceManager::AddSource(tks::IAudioSource& source) {
    std::unique_lock lock(this->smutex);
    const auto sourceId = source.GetSourceId();
    if (sourceId.empty()) {
        this->LogError("忽略未提供标识的音频源");
        return;
    }
    if (std::ranges::any_of(this->sources, [&](const tks::IAudioSource* item) {
        return HasSameId(item, sourceId);
        })) {
        this->LogError(std::format("重复注册音频源标识：{}", sourceId));
        return;
    }
    this->sources.push_back(std::addressof(source));
    this->LogInfo(std::format("已注册音频源：{}", sourceId));
}

tks::IAudioSource* AudioSourceManager::FindSource(std::string_view sourceId) const {
    std::shared_lock lock(this->smutex);
    for (auto* source : this->sources) {
        if (HasSameId(source, sourceId)) {
            return source;
        }
    }
    return nullptr;
}

tks::IAudioSource* AudioSourceManager::SelectAvailableSource(std::string_view preferredId) const {
    std::shared_lock lock(this->smutex);
    tks::IAudioSource* fallback = nullptr;
    for (auto* source : this->sources) {
        if (!source) {
            continue;
        }
        if (HasSameId(source, preferredId) && source->IsAvailable()) {
            return source;
        }
        if (!fallback && source->IsAvailable()) {
            fallback = source;
        }
    }
    return fallback;
}

tks::IAudioSource* AudioSourceManager::GetCurrentSource() {
    auto configuredIdValue = this->currentSourceId.load(std::memory_order_acquire);
    const std::string_view configuredId = configuredIdValue ? std::string_view(*configuredIdValue) : std::string_view{};
    auto* source = this->SelectAvailableSource(configuredId);
    if (!source) {
        this->LogError(std::format("没有可用的音频源，当前配置：{}", configuredId.empty() ? "<未配置>" : configuredId));
        return nullptr;
    }
    if (source->GetSourceId() != configuredId) {
        this->LogWarning(std::format("配置的音频源 {} 不可用，已回退到 {}", 
            configuredId.empty() ? "<未配置>" : configuredId, source->GetSourceId()));
    }
    return source;
}
