#pragma once
#include <Intro/Intros.hpp>

class HookTeamCounter final :public CSModule<HookTeamCounter> {
    std::unique_ptr<tks::Hook> hkTeamCounterFillPlayerSlotCache = nullptr;
    std::unique_ptr<tks::Hook> hkPos_UpdatePanoramaFullInfoVisible = nullptr;
    std::unique_ptr<tks::Hook> hkPos_UpdatePanoramaNameVisible = nullptr;
    std::unique_ptr<tks::Hook> hkPos_UpdatePanoramaNameVisible2 = nullptr;
    std::unique_ptr<tks::Hook> hkPos_UpdatePanoramaSpecTargetVisible = nullptr;

    TKSReflBool(hideEnemyHP, true);
    TKSReflBool(hideEnemyDefuseOrKit, true);
    TKSReflBool(showEquipmentInfo, true);
    TKSReflBool(hideEnemyEquipmentInfo, true);
    TKSReflBool(hideEquipmentInfoWhenActive, true);
    TKSReflBool(showName, true);
    TKSReflBool(hideNameWhenActive, true);

    void Menu();
    bool Init()override;
    void OnClient();
    void HandleTeamCounterFillPlayerSlotCacheHook(tks::Hook* hk, RegContext* ctx);
};