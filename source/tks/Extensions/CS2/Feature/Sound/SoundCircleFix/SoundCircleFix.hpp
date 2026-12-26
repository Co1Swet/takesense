#pragma once
#include <Intro/Intros.hpp>

class SoundCircleFix final :public CSModule<SoundCircleFix> {
    TKSReflBool(enable, true);
    std::atomic<bool> needClear = false;

    std::unique_ptr<tks::Hook> hkPos_GetPawnUpdateCirclePos{};
    std::unique_ptr<tks::Hook> hkPos_GetPawnForStep{};
    std::unique_ptr<tks::Hook> hkPos_GetPawnForEvent{};
    std::unique_ptr<tks::Hook> hkPos_GetIndex{};
    
    bool Init()override;
    void OnClient();
};