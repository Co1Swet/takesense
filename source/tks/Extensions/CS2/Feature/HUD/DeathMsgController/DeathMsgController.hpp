#pragma once
#include <Intro/CSModuleBase.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <unordered_set>

class DeathMsgController final :public CSModule<DeathMsgController> {
    using HudDeathNotice_HandlePlayerDeath_t = char*(*)(uintptr_t hudThis, uintptr_t event);
    std::unique_ptr<tks::Hook> hkHudDeathNotice_HandlePlayerDeath = nullptr;
    HudDeathNotice_HandlePlayerDeath_t pRawHudDeathNotice_HandlePlayerDeath = nullptr;

    TKSReflFloat(fLifeTimeOverride, -1.0f);
    TKSReflBool(bOverrideLifeTime, false);
    TKSReflFloat(fLifeTimeModOverride, -1.0f);
    TKSReflBool(bOverrideLifeTimeMod, false);

    // ---------- 击杀信息过滤（白名单） ----------
    TKSReflBool(bFilterEnabled, false);
    TKSReflBool(bMatchAttacker, true);
    TKSReflBool(bMatchVictim, false);
    TKSReflBool(bMatchAssister, false);
    std::unordered_set<Steam64UID> whitelist;
    
    void Menu();
    void HubPlayer(tks::Message* umsg);
    bool Init();
    void ProcessMsg(tks::Message& msg)override;
    bool ShouldShow(CS2::CGameEvent* pEvent);
    tks::Hook::Then OnPlayerDeath(RegContext* ctx);
};
