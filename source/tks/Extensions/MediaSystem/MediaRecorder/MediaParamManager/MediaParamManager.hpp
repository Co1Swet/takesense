#pragma once
#include <tks/Extensions/MediaSystem/MediaModuleBase.hpp>

class MediaParamManager :public MediaModule<MediaParamManager> {
    void Menu();
    bool Init()override;
public:
    TKSReflInt(bitrate, 80'000'000);  // bps, CBR/VBR 时有效
    TKSReflInt(maxBFrames, 0);           // 0=无 B 帧
    TKSReflInt(gopSize, 0);           // 0=自动 = fps×2
    TKSReflInt(width, 0);           // 0=原生
    TKSReflInt(height, 0);           // 0=原生
    TKSReflInt(targetFPS, 30);          // 0=不限制
};