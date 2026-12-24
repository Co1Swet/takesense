#pragma once
#include <Intro/Intros.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Mirror/CS2Sound/CS2Sound.hpp>

class HitSoundFix final :public CSModule<HitSoundFix> {
    CS2Sound* pCS2Sound = nullptr;

    void HandleOnPlayerHurt(CS2::CGameEvent* event);
    void HandleOnPlayerDeath(CS2::CGameEvent* event);
    bool Init()override;
};