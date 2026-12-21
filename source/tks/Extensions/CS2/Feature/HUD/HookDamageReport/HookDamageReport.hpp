#pragma once
#include <Intro/Intros.hpp>
#include <Game/StaticWeapons/StaticWeaponBase.hpp>
#include <Support/DamageRecorder/DamageRecorder.hpp>
#include <Support/ClientPanorama/ClientPanorama.hpp>

namespace CS2 {
    class CDamageRecord {
    public:
        uint8_t pad[cs2_dumper::schemas::client_dll::CDamageRecord::m_PlayerDamager];
        CS2::CHandle<CS2::C_CSPlayerPawn> m_PlayerDamager{}; // CHandle<C_CSPlayerPawn>
        CS2::CHandle<CS2::C_CSPlayerPawn> m_PlayerRecipient{}; // CHandle<C_CSPlayerPawn>
        CS2::CHandle<CS2::CCSPlayerController> m_hPlayerControllerDamager{}; // CHandle<CCSPlayerController>
        CS2::CHandle<CS2::CCSPlayerController> m_hPlayerControllerRecipient{}; // CHandle<CCSPlayerController>
        void* m_szPlayerDamagerName{}; // CUtlString
        void* m_szPlayerRecipientName{}; // CUtlString
        uint64_t m_DamagerXuid{}; // uint64
        uint64_t m_RecipientXuid{}; // uint64
        float m_flBulletsDamage{}; // float32
        float m_flDamage{}; // float32
        float m_flActualHealthRemoved{}; // float32
        int32_t m_iNumHits{}; // int32
        int32_t m_iLastBulletUpdate{}; // int32
        bool m_bIsOtherEnemy{}; // bool
        EKillTypes_t m_killType = EKillTypes_t::KILL_NONE; // EKillTypes_t
    };

    class CCSPlayerController_DamageServices {
        CCSPlayerController_DamageServices() = delete;
    public:
        uint8_t pad[cs2_dumper::schemas::client_dll::CCSPlayerController_DamageServices::m_nSendUpdate];
        int32_t m_nSendUpdate;
        uint8_t pad1[0x48 - 0x40 - sizeof(int32_t)];
        CS2::C_UtlVectorEmbeddedNetworkVar<CDamageRecord> m_DamageList;
    };

    class CCSGO_HudTeamCounter :public CPanel2D, public CCSGOHudElement {
    public:
        static const char* GetGameName() { return "CCSGO_HudTeamCounter"; }
    };
}

class HookDamageReport final :public CSModule<HookDamageReport> {
    ClientPanorama* pClientPanorama = nullptr;
    DamageRecorder* pDamageRecorder = nullptr;

    bool needUpdate = false;

    using UpdateDamageReport_t = uint64_t(*)(CS2::CCSGO_HudTeamCounter*);
    UpdateDamageReport_t pFunc_UpdateDamageReport = nullptr;
    std::unique_ptr<tks::Hook> hkPos_GettedController = nullptr;
    tks::Hook::Then OnPos_GettedController(tks::Hook* hk, RegContext* ctx);
    std::unique_ptr<tks::Hook> hkFunc_UpdateDamageReport = nullptr;
    tks::Hook::Then OnUpdateDamageReport(tks::Hook* hk, RegContext* ctx);

    using DispatchClearAllPostRoundDamageReportPanels_t = void(*)(CS2::CCSGO_HudTeamCounter*);
    DispatchClearAllPostRoundDamageReportPanels_t pRawDispatchClearAllPostRoundDamageReportPanels = nullptr;
    std::unique_ptr<tks::Hook> hkFunc_DispatchClearAllPostRoundDamageReportPanels = nullptr;

    TKSReflBool(enable, true);

    void Menu();
    bool Init()override;
    void OnMainLoop();
    void RefreshPool(CS2::CCSPlayerController* pObservedController, CS2::CBaseHandle hObserved);
    void UpdateDamageReport();
    void ClearDamageReport();
};