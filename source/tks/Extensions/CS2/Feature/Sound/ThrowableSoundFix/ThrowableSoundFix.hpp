#pragma once
#include <Intro/CSModuleBase.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Mirror/CS2Sound/CS2Sound.hpp>

class ThrowableSoundFix final :public CSModule<ThrowableSoundFix> {
    TKSReflBool(enable, true);

    CS2Sound* pCS2Sound = nullptr;

    void Menu();
    bool Init()override;

    void On_flashbang_detonate(CS2::CGameEvent* pEvent);
};