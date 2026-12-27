#pragma once
#include <tks/Extensions/MediaSystem/MediaModuleBase.hpp>
#include <tks/Extensions/MediaSystem/Audio/IAudioSource.hpp>
#include <string_view>
#include <vector>

class AudioSourceManager final : public MediaModule<AudioSourceManager> {
    std::vector<tks::IAudioSource*> sources{};
    TKSReflStr(currentSourceId, "AudioCapturer");

    tks::IAudioSource* SelectAvailableSource(std::string_view preferredId) const;
    bool Init() override;

public:
    // 源模块在 Init 中注册自身；管理器不接管其生命周期。
    void AddSource(tks::IAudioSource& source);
    tks::IAudioSource* FindSource(std::string_view sourceId) const;
    // 按 currentSourceId 选择可用源；不可用时回退到第一个可用源，均不可用则返回 nullptr。
    tks::IAudioSource* GetCurrentSource();
};
