#include "HitSoundFix.hpp"
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Intro/HookView/HookView.hpp>
#include <Mirror/CS2Hash/CS2Hash.hpp>

bool HitSoundFix::Init() {
    this->pCS2Sound = this->FindModule<CS2Sound>();

    this->SubscribeSync("Hook/FireEventClientSide/player_hurt/Pre", [](tks::Message& msg) {
        auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
        try {
            ins->HandleOnPlayerHurt(pEvent);
        }
        catch (tks::Exception& e) {
            ins->LogError(e);
        }
        });

    this->SubscribeSync("Hook/FireEventClientSide/player_death/Pre", [](tks::Message& msg) {
        auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
        try {
            ins->HandleOnPlayerDeath(pEvent);
        }
        catch (tks::Exception& e) {
            ins->LogError(e);
        }
        });

    return true;
}

void HitSoundFix::HandleOnPlayerHurt(CS2::CGameEvent* event) {
    if (this->CS2View->GetCameraLeavePlayerState())return;
    static CS2::CKV3MemberName attacker{ this->CS2Hashs->attacker, -1, nullptr };
    static CS2::CKV3MemberName userid{ this->CS2Hashs->userid, -1, nullptr };
    static CS2::CKV3MemberName hitgroup{ this->CS2Hashs->hitgroup, -1, nullptr };
    static CS2::CKV3MemberName health{ this->CS2Hashs->health, -1, nullptr };

    auto pOBingPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pOBingPawn)return;

    auto pAttackerPawn = event->GetPlayerPawn(attacker);
    if (pOBingPawn != pAttackerPawn)return;

    auto pVictimPawn = event->GetPlayerPawn(userid);
    auto pCCSPlayer_ItemServices = static_cast<CS2::CCSPlayer_ItemServices*>(tks::MRead(pVictimPawn->m_pItemServices()));

    auto hitgroupValue = event->GetInt(hitgroup);
    bool hasHelmet = tks::MRead(pVictimPawn->m_bPrevHelmet());
    auto armorValue = tks::MRead(pVictimPawn->m_ArmorValue());

    if (event->GetInt(health) == 0)return;
    
    auto PraseSoundName = [&]()->const char* {
        if (hitgroupValue == 0)return nullptr;
        if (hitgroupValue == 1) {  // 头部
            if (hasHelmet) {
                return "Player.DamageHeadShotArmor.AttackerFeedback";
            }
            else {
                return "Player.DamageHeadShot.AttackerFeedback";
            }
        }
        if (armorValue > 0) {
            return "Player.DamageBodyArmor.AttackerFeedback";
        }
        else {
            return "Player.DamageBody.AttackerFeedback";
        }
        };

    auto soundName = PraseSoundName();

    if (soundName) {
        this->pCS2Sound->PlayEntitySound(pVictimPawn, nullptr, soundName);
    }

    return;
}

void HitSoundFix::HandleOnPlayerDeath(CS2::CGameEvent* event) {
    if (this->CS2View->GetCameraLeavePlayerState())return;
    static CS2::CKV3MemberName attacker{ this->CS2Hashs->attacker, -1, nullptr };
    static CS2::CKV3MemberName userid{ this->CS2Hashs->userid, -1, nullptr };
    static CS2::CKV3MemberName hitgroup{ this->CS2Hashs->hitgroup, -1, nullptr };

    auto pOBingPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pOBingPawn)return;

    auto pAttackerPawn = event->GetPlayerPawn(attacker);
    if (pOBingPawn != pAttackerPawn)return;

    auto pVictimPawn = event->GetPlayerPawn(userid);
    auto pCCSPlayer_ItemServices = static_cast<CS2::CCSPlayer_ItemServices*>(tks::MRead(pVictimPawn->m_pItemServices()));

    auto hitgroupValue = event->GetInt(hitgroup);
    bool hasHelmet = tks::MRead(pVictimPawn->m_bPrevHelmet());
    auto armorValue = tks::MRead(pVictimPawn->m_ArmorValue());

    auto PraseSoundName = [&]()->const char* {
        if (hitgroupValue == 0)return nullptr;
        if (hitgroupValue == 1) {  // 头部
            if (hasHelmet) {
                return "Player.DeathHeadShotArmor.AttackerFeedback";
            }
            else {
                return "Player.DeathHeadShot.AttackerFeedback";
            }
        }
        if (armorValue > 0) {
            return "Player.DeathBodyArmor.AttackerFeedback";
        }
        else {
            return "Player.DeathBody.AttackerFeedback";
        }
        };

    auto soundName = PraseSoundName();

    if (soundName) {
        this->pCS2Sound->PlayEntitySound(pVictimPawn, nullptr, soundName);
    }
    this->pCS2Sound->PlayEntitySound(pVictimPawn, nullptr, "UI.KillCard.1");
}