#include "HSI.hpp"
#include <Intro/HookGameEvents/HookGameEvents.hpp>
#include <Mirror/CS2Hash/CS2Hash.hpp>
#include <nlohmann/json.hpp>

bool HSI::Init() {
    this->SubscribeSync("Hook/FireEventClientSide/player_death/Pre", [](tks::Message& msg) {
        auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
        ins->OnDeathEvent(pEvent);
        });

    this->SendTask("CSControl", "Main", []() {
        ins->Main();
        return true;
        });

    return true;
}

void HSI::OnDeathEvent(CS2::CGameEvent* event) {
    KillEvent kEvent;
    kEvent.assistedflash = event->GetInt(CS2::GameEventKey::assistedflash);
    kEvent.headshot = event->GetInt(CS2::GameEventKey::headshot);
    kEvent.penetrated = event->GetInt(CS2::GameEventKey::penetrated);
    kEvent.noscope = event->GetInt(CS2::GameEventKey::noscope);
    kEvent.thrusmoke = event->GetInt(CS2::GameEventKey::thrusmoke);
    kEvent.attackerblind = event->GetInt(CS2::GameEventKey::attackerblind);
    kEvent.attackerinair = event->GetInt(CS2::GameEventKey::attackerinair);
    const char* weaponStr = event->GetString(CS2::GameEventKey::weapon);
    kEvent.weapon = weaponStr ? weaponStr : "";

    try {
        auto pAttacker = event->GetPlayerController(CS2::GameEventKey::attacker);
        auto pVictim = event->GetPlayerController(CS2::GameEventKey::userid);
        auto pAssister = event->GetPlayerController(CS2::GameEventKey::assister);

        if (pAttacker) {
            kEvent.attacker = tks::MRead(pAttacker->m_steamID());
        }
        if (pVictim) {
            kEvent.victim = tks::MRead(pVictim->m_steamID());
        }
        if (pAssister)kEvent.assister = tks::MRead(pAssister->m_steamID());
        else kEvent.assister = 0;
    }
    catch (tks::Exception& e) {
        this->LogError(e);
        this->LogError("丢失了一个击杀事件");
        return;
    }

    this->buffer.enqueue(std::move(kEvent));
}

void HSI::Main() {
    KillEvent kEvent;
    if (!this->buffer.try_dequeue(kEvent))return;

    nlohmann::json j;
    j["assistedflash"] = kEvent.assistedflash;
    j["weapon"] = kEvent.weapon;
    j["headshot"] = kEvent.headshot;
    j["penetrated"] = kEvent.penetrated;
    j["noscope"] = kEvent.noscope;
    j["thrusmoke"] = kEvent.thrusmoke;
    j["attackerblind"] = kEvent.attackerblind;
    j["attackerinair"] = kEvent.attackerinair;

    // SteamID 转为字符串，与原始 JSON 格式一致
    j["attackerSteamId"] = std::to_string(kEvent.attacker);
    j["victimSteamId"] = std::to_string(kEvent.victim);
    j["assistSteamId"] = std::to_string(kEvent.assister);

    this->WebPost(j.dump());
}