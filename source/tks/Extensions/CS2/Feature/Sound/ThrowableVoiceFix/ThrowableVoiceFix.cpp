#include "ThrowableVoiceFix.hpp"
#include <Game/tree/Econ.hpp>
#include <Game/StaticWeapons/StaticWeapons.hpp>
#include <Feature/Sound/SoundCircleFix/SoundCircleFix.hpp>

static std::unordered_map<uint32_t, bool> info{};

void ThrowableVoiceFix::Menu() {
    tks::UI::Checkbox("投掷物语音提示修复", this->enable);
    tks::UI::Checkbox("隐藏投掷物旧提示声音（推荐开）", this->hideRaw);
}

bool ThrowableVoiceFix::Init() {
    this->pCSInventoryManager = this->FindModule<CSInventoryManager>();
    this->pResponseSystemMgr = this->FindModule<ResponseSystemMgr>();
    this->pCS2Sound = this->FindModule<CS2Sound>();
    this->FindModule<SoundCircleFix>();

    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](auto&&...) {
        auto in = ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Sound::Pos_OnCMsgSosStartSoundEvent_AcquiredLock).Data();
        auto out = ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Sound::Pos_OnCMsgSosStartSoundEvent_Clean).Data();

        ins->hkPos_OnCMsgSosStartSoundEvent_AcquiredLock = tks::Hook::Create(in,
            [](tks::Hook* hk, RegContext* ctx) {
                return ins->OnMsg(ctx);
            }, true, { .userJmpTarget = (uintptr_t)out + 5,.useXmm = false }) | value_or_throw;
        ins->RegisterAttachHook(ins->hkPos_OnCMsgSosStartSoundEvent_AcquiredLock,
            "hkPos_OnCMsgSosStartSoundEvent_AcquiredLock");
        });

    this->SubscribeSync("Hook/FireEventClientSide/weapon_fire/Pre", [](tks::Message& msg) {
        auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
        return ins->OnWeaponFire(pEvent);
        });

    this->UIRegisterCallback("UI.Sound", [](auto&&...) {
        return ins->Menu();
        });

    return true;
}
tks::Hook::Then ThrowableVoiceFix::OnMsg(RegContext* ctx) {
    auto* pMsg = (CS2::SosStartSoundEventMessage*)ctx->rdi;
    SoundCircleFix::GetInstance().OnMsg(pMsg);
    if (this->hideRaw.load(std::memory_order_acquire) == false)return tks::Hook::Then::Continue;
    auto* pSoundOpSystem = this->pCS2Sound->GetSoundOpSystem();
    

    const auto& hash = pMsg->soundeventHash;
    auto it = info.find(hash);
    if (it != info.end()) {
        if (it->second)return tks::Hook::Then::JmpUserSettedTarget;
        else return tks::Hook::Then::Continue;
    }

    auto pName = pSoundOpSystem->ParseSoundEventNameFromHash(hash);
    if (!pName)return tks::Hook::Then::Continue;
    std::string_view name = pName;
    if (name.find("molotov") != std::string_view::npos ||
        name.find("incendiary") != std::string_view::npos ||
        name.find("smoke") != std::string_view::npos ||
        name.find("flashbang") != std::string_view::npos ||
        name.find("decoy") != std::string_view::npos ||
        name.find("grenade") != std::string_view::npos) {

        info[hash] = true;
        return tks::Hook::Then::JmpUserSettedTarget;
    }
    info[hash] = false;
    return tks::Hook::Then::Continue;
}
void ThrowableVoiceFix::OnWeaponFire(CS2::CGameEvent* pEvent) {
    if (this->enable.load() == false)return;

    auto pWeaponName = pEvent->GetString(CS2::GameEventKey::weapon);
    if (!pWeaponName || pWeaponName[0] == '\0') {
        this->LogWarning("无武器的weapon_fire事件，已丢弃");
        return;
    }
    auto pThrower = pEvent->GetPlayerController(CS2::GameEventKey::userid);
    if (!pThrower)return;
    auto pOBing = this->CS2Entitys->TryGetObservingPawn();
    if (pOBing && tks::MRead(pOBing->m_iTeamNum()) != tks::MRead(pThrower->m_iTeamNum()))return;
    auto pThrowerPawn = pEvent->GetPlayerPawn(CS2::GameEventKey::userid);
    if (!pThrowerPawn)return;

    auto* pStaticWeapon = CS2::FindWeapon(pWeaponName);
    if (!pStaticWeapon)return;
    if (pStaticWeapon->grenade == CS2::GrenadeKind::None)return;

    const char* queryConcept = nullptr;
    switch (pStaticWeapon->grenade) {
    case CS2::GrenadeKind::Molotov:queryConcept = "Radio.Molotov";break;
    case CS2::GrenadeKind::Incendiary:queryConcept = "Radio.Incendiary";break;
    case CS2::GrenadeKind::Smoke:queryConcept = "Radio.Smoke";break;
    case CS2::GrenadeKind::Flash:queryConcept = "Radio.Flashbang";break;
    case CS2::GrenadeKind::Decoy:queryConcept = "Radio.Decoy";break;
    case CS2::GrenadeKind::HE:queryConcept = "Radio.FireInTheHole";break;
    }
    if (!queryConcept)return;

    const uint16_t defIdx = tks::MRead(pThrower->m_nPawnCharacterDefIndex());
    if (!defIdx)return;

    auto view = this->pCSInventoryManager->FindEconItemViewByDefinitionIndex(defIdx);
    if (tks::MRead(view->m_iItemDefinitionIndex()) != defIdx)return;
    auto pKV = view->GetEconItemDefinition()->GetKV();

    std::string model;
    auto res = pKV->FindKey("vo_prefix");
    if (res) {
        model = res->Internal_GetString();
    }
    if (model.empty()) {
        res = pKV->FindKey("model_player");
        if (!res)return;
        model = res->Internal_GetString();

        auto normalizeModel = [](std::string s) -> std::string {
            const size_t slash = s.find_last_of("/\\");
            if (slash != std::string::npos) s = s.substr(slash + 1);
            const size_t dot = s.find_last_of('.');
            if (dot != std::string::npos) s = s.substr(0, dot);
            for (size_t i = 0; i + 4 <= s.size(); ++i) {
                const char b = s[i + 1], c = s[i + 2], d = s[i + 3];
                if (s[i] == '_' && (b == 'v' || b == 'V') && (c == 'a' || c == 'A') && (d == 'r' || d == 'R')) {
                    s = s.substr(0, i); break;
                }
            }
            return s;
            };
        model = normalizeModel(model);
    }
    if (model.empty())return this->LogError("无法补充语音信息");

    CS2::CResponseCriteriaSet set{};
    set.SetStr("concept", queryConcept, 5.0f, 0);
    set.SetStr("model", model.c_str(), 1.0f, 0);

    auto pResponseSystem = this->pResponseSystemMgr->GetResponseSystem();
    CS2::CResponseQueryResult queryResult{};
    const bool ok = pResponseSystem->Query(&set, &queryResult);

    if (!ok)return;
    this->pCS2Sound->PlayEntitySound(pThrowerPawn, nullptr, queryResult.str1);
}