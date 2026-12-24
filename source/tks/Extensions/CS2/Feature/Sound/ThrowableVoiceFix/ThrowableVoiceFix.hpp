#pragma once
#include <Intro/CSModuleBase.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Mirror/CSInventoryManager/CSInventoryManager.hpp>
#include <Mirror/ResponseSystemMgr/ResponseSystemMgr.hpp>
#include <Mirror/CS2Sound/CS2Sound.hpp>

class ThrowableVoiceFix final :public CSModule<ThrowableVoiceFix> {
    CSInventoryManager* pCSInventoryManager = nullptr;
    ResponseSystemMgr* pResponseSystemMgr = nullptr;
    CS2Sound* pCS2Sound = nullptr;

    std::unique_ptr<tks::Hook> hkPos_OnCMsgSosStartSoundEvent_AcquiredLock = nullptr;

    TKSReflBool(enable, true);
    TKSReflBool(hideRaw, true);

    void Menu();
    bool Init()override;
    void OnWeaponFire(CS2::CGameEvent* pEvent);
    tks::Hook::Then OnMsg(RegContext* ctx);
};