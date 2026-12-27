#pragma once
#include <Intro/Intros.hpp>
#include <Mirror/CS2Sound/CS2Sound.hpp>

class SoundCircleFix final :public CSModule<SoundCircleFix> {
    TKSReflBool(enable, true);
    std::atomic<bool> needClear = false;

    std::unique_ptr<tks::Hook> hkPos_GetPawnUpdateCirclePos{};
    std::unique_ptr<tks::Hook> hkPos_GetPawnForStep{};
    std::unique_ptr<tks::Hook> hkPos_GetPawnForEvent{};
    std::unique_ptr<tks::Hook> hkPos_GetIndex{};

    using Emit_t = void(*)(CS2::C_CSPlayerPawn* source, int radius, float time, bool isStep);
    Emit_t pEmit = nullptr;

    struct Des {
        bool isStep = false;
        bool use = false;
        int radius = 0;
    };
    tks::umap<uint32_t, Des> dess{};

    bool Init()override;
    void OnClient();
    const Des* GetDes(const uint32_t hash);
public:
    void OnMsg(CS2::SosStartSoundEventMessage* msg);
};