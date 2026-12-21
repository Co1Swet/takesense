#pragma once
#include <Intro/Intros.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Support/ClientPanorama/ClientPanorama.hpp>

namespace CS2 {
    class CCSGO_HudDeathPanel :public CPanel2D, public CCSGOHudElement {
    public:
        static const char* GetGameName() { return "CCSGO_HudDeathPanel"; }
    };
}

class DeathFix final :public CSModule<DeathFix> {
    TKSReflBool(showDeathPanel, true);

    std::optional<int> needShowAndTick = std::nullopt;
    bool gameWantHideDeathPanel = false;
    ClientPanorama* pClientPanorama = nullptr;
    std::unique_ptr<tks::Hook> hkPos_DeathPostProcess_GetPlayerPawn = nullptr;
    std::unique_ptr<tks::Hook> hkPos_FillInfo_GetPlayerPawn = nullptr;
    std::unique_ptr<tks::Hook> hkPos_SetShow_GetPlayerPawn = nullptr;
    std::unique_ptr<tks::Hook> hkPos_OnThink_GetPlayerPawn = nullptr;

    using DeathPanel_Show_t = void(*)(CS2::CCSGO_HudDeathPanel*);
    DeathPanel_Show_t pDeathPanel_Show = nullptr;
    using DeathPanel_Hide_t = void(*)(CS2::CCSGO_HudDeathPanel*);
    std::unique_ptr<tks::Hook> hkDeathPanel_Hide_t = nullptr;

    bool Init()override;
    void Menu();

    tks::Hook::Then OnPos_DeathPostProcess_GetPlayerPawn(RegContext* ctx);
    tks::Hook::Then OnPos_FillInfo_GetPlayerPawn(RegContext* ctx);
    tks::Hook::Then OnPos_SetShow_GetPlayerPawn(RegContext* ctx);
    tks::Hook::Then OnPos_OnThink_GetPlayerPawn(RegContext* ctx);
    void OnPlayerDeath(CS2::CGameEvent* pEvent);
    void OnMainLoop();
};