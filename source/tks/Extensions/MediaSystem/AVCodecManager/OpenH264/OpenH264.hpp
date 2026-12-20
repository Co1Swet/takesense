#pragma once
#include <tks/Extensions/MediaSystem/AVCodecManager/AVCodecManager.hpp>
#include <tks/Utils/StringCombo.hpp>

class OpenH264Encoder final : public tks::Module<OpenH264Encoder>, public VEncoderMixin<OpenH264Encoder> {
    // 基础编码特性
    TKSReflStr(profile, "");
    StringCombo profileCombo{ { "constrained_baseline", "main", "high" } };
    TKSReflStr(coder, "");
    StringCombo coderCombo{ { "cavlc", "cabac" } };
    TKSReflStr(loopfilter, "");
    StringCombo loopfilterCombo{ { "0", "1" } };

    // 码率控制
    TKSReflStr(rc_mode, "");
    StringCombo rc_modeCombo{ { "off", "quality", "bitrate", "buffer", "timestamp" } };
    TKSReflStr(allow_skip_frames, "");
    StringCombo allow_skip_framesCombo{ { "0", "1" } };

    // 切片 / 打包
    TKSReflInt(max_nal_size, 0);

    av::Codec codec{};

    bool IsAvailable()const override;
    void SettingsMenu()override;
    bool Init()override;
    av::Codec* GetAVCodec()override;
    av::PixelFormat GetPreferredPixelFormat()const override;
    av::Dictionary PrepareOpen(av::VideoEncoderContext* vEncoderContext)const override;
};