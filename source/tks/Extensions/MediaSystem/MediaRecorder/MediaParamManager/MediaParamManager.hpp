#pragma once
#include <tks/Extensions/MediaSystem/MediaModuleBase.hpp>
#include <cstdint>
#include <optional>

class MediaParamManager :public MediaModule<MediaParamManager> {
    void Menu();
    bool Init()override;
public:
    TKSReflFloat(bppf, 0.16075f);      // bits per pixel per frame
    TKSReflInt(maxBFrames, 0);           // 0=无 B 帧
    TKSReflInt(gopSize, 0);           // 0=自动 = fps×2
    TKSReflInt(width, 0);           // 0=原生
    TKSReflInt(height, 0);           // 0=原生
    TKSReflInt(targetFPS, 30);          // 0=不限制

    std::optional<int64_t> CalculateVideoBitrate() const;
};
