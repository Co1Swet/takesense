#pragma once
#include <tks/Extensions/MediaSystem/AVCodecManager/AVCodecManager.hpp>
#include <tks/Utils/StringCombo.hpp>

class H264Nvenc final : public MediaModule<H264Nvenc>, public VEncoderMixin<H264Nvenc> {
    StringCombo rcCombo{ { "cbr", "vbr", "constqp" } };
    TKSReflStr(rc, "constqp");
    TKSReflInt(preset, 3);
    TKSReflInt(qp, 20);
    TKSReflInt(qmax, 25);
    TKSReflInt(lookahead, 0);
    TKSReflInt(surfaces, 4);
    av::Codec codec{};
    std::atomic<bool> ok = false;

    bool IsAvailable() const override;
    void SettingsMenu() override;
    bool Init() override;
    av::Codec* GetAVCodec() override;
    av::PixelFormat GetPreferredPixelFormat()const override;
    av::Dictionary PrepareOpen(av::VideoEncoderContext* vEncoderContext) const override;
};