#include "RewardFix.hpp"
#include <Game/tree/Econ.hpp>
#include <Mirror/CS2Hash/CS2Hash.hpp>

void RewardFix::Menu() {
    tks::UI::Checkbox("启用击杀奖励提示", this->enable);
}

bool RewardFix::Init() {
    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](auto&&...) {
        CS2::C_EconItemView::pGetFromItemID = (CS2::C_EconItemView::GetFromItemID_t)ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Econ::CEconItemView::GetEconItemViewFromItemID).Data();
        CS2::C_EconItemView::pGetVData = (CS2::C_EconItemView::GetVData_t)ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Econ::CEconItemView::GetVData).Data();
        ins->pFunc_EmitChatMsgParams = (Func_EmitChatMsgParams_t)ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Hud::Chat::Func_EmitChatMsgParams).Data();
        });

    this->SubscribeSync("Hook/FireEventClientSide/player_death/Pre", [](tks::Message& msg) {
        try {
            if (!ins->enable.load(std::memory_order_acquire))return;
            auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
            return ins->OnPlayerDeath(pEvent);
        }
        catch (const tks::Exception& e) {
            ins->LogError(e);
        }
        });
    this->SubscribeSync("Hook/FireEventClientSide/round_end/Pre", [](tks::Message& msg) {
        try {
            if (!ins->enable.load(std::memory_order_acquire))return;
            auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
            return ins->OnRoundEnd(pEvent);
        }
        catch (const tks::Exception& e) {
            ins->LogError(e);
        }
        });
    this->SubscribeSync("Hook/FireEventClientSide/round_start/Pre", [](tks::Message& msg) {
        try {
            if (!ins->enable.load(std::memory_order_acquire))return;
            auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
            return ins->OnRoundStart(pEvent);
        }
        catch (const tks::Exception& e) {
            ins->LogError(e);
        }
        });

    this->UIRegisterCallback("UI.HUD.Down", [](auto&&...) {
        ins->Menu();
        });

    return true;
}

void RewardFix::OnPlayerDeath(CS2::CGameEvent* pEvent) {
    static CS2::CKV3MemberName attacker{ this->CS2Hashs->attacker, -1, nullptr };
    static CS2::CKV3MemberName kItemId{ this->CS2Hashs->weapon_itemid,     -1, nullptr };
    static CS2::CKV3MemberName kFaux{ this->CS2Hashs->weapon_fauxitemid, -1, nullptr };

    auto pOBing = this->CS2Entitys->TryGetObservingPawn();
    if (!pOBing)return;
    auto pAttacker = pEvent->GetPlayerPawn(attacker);
    if (pAttacker != pOBing)return;

    auto fallback = [&]()->void {
        CS2::Msg::ChatMsg chat{ "#Player_Cash_Award_Killed_Enemy_Generic" };
        chat.SetParam(1, "300");
        return this->pFunc_EmitChatMsgParams(nullptr, &chat);
        };

    const char* s = pEvent->GetString(kItemId);
    uint64_t id = s ? strtoull(s, nullptr, 10) : 0;
    if (!id) {
        const char* f = pEvent->GetString(kFaux);
        id = f ? strtoull(f, nullptr, 10) : 0;
    }
    if (!id)return fallback();

    auto view = CS2::C_EconItemView::pGetFromItemID(id);
    if (!view || !tks::MRead(view->m_bInitialized()))return fallback();
    auto vdata = CS2::C_EconItemView::pGetVData(view);
    if (!vdata)return fallback();
    auto award = tks::MRead(vdata->m_nKillAward());
    if (award == 300)return fallback();

    auto def = view->GetEconItemDefinition();
    if (!def)return fallback();
    auto name = def->GetUIToken();
    if (!name)return fallback();

    CS2::Msg::ChatMsg chat{ "#Player_Cash_Award_Killed_Enemy" };
    chat.SetParam(1, std::format("{}", award).c_str());
    chat.SetParam(2, name);
    this->pFunc_EmitChatMsgParams(nullptr, &chat);
}

std::optional<int> RewardFix::GetLoseCash(CS2::ui8TeamNum team) {
    auto pGameRules = this->CS2->client.dwGameRules();
    if (!pGameRules)return std::nullopt;
    int cur = (team == CS2::ui8TeamNum::CT)
        ? tks::MRead(&pGameRules->m_iNumConsecutiveCTLoses)
        : tks::MRead(&pGameRules->m_iNumConsecutiveTerroristLoses);
    int step = std::clamp(cur - 1, 0, 4);   // 输方已 ++，回退一格
    return 1400 + step * 500;
}

void RewardFix::OnRoundEnd(CS2::CGameEvent* pEvent) {
    try {
        auto pPawn = this->CS2Entitys->TryGetObservingPawn();
        if (!pPawn)return;
        auto team = tks::MRead(pPawn->m_iTeamNum());
        static CS2::CKV3MemberName kReason{ this->CS2Hashs->reason, -1, nullptr };
        auto reason = static_cast<CS2::RoundEndReason>(pEvent->GetInt(kReason));
        if (team == CS2::ui8TeamNum::CT) {
            this->CT(reason);
        }
        else if (team == CS2::ui8TeamNum::T) {
            auto hp = tks::MRead(pPawn->m_iHealth());
            this->T(reason, hp > 0);
        }
    }
    catch (const tks::Exception& e) {
        this->LogError(e);
    }
}
void RewardFix::Emit(const char* key, int cash) {
    auto msg = CS2::Msg::ChatMsg(key);
    msg.SetParam(1, std::to_string(cash).c_str());
    this->pFunc_EmitChatMsgParams(nullptr, &msg);
}
void RewardFix::CT(CS2::RoundEndReason reason) {

    auto OnLose = [&]() {
        auto l = this->GetLoseCash(CS2::ui8TeamNum::CT);
        if (!l)return;
        this->Emit("#Team_Cash_Award_Loser_Bonus", *l);
        };

    switch (reason) {
    case CS2::RoundEndReason::RoundEnd_TargetBombed: 
        return OnLose();
    case CS2::RoundEndReason::RoundEnd_BombDefused: 
        return this->Emit("#Team_Cash_Award_Win_Defuse_Bomb", 3500);
    case CS2::RoundEndReason::RoundEnd_CTWin: 
        return this->Emit("#Team_Cash_Award_Elim_Bomb", 3250);
    case CS2::RoundEndReason::RoundEnd_TerroristWin:
        return OnLose();
    case CS2::RoundEndReason::RoundEnd_TargetSaved:
        return this->Emit("#Team_Cash_Award_Win_Time", 3250);
    }
}
void RewardFix::T(CS2::RoundEndReason reason, bool alive) {
    auto OnLose = [&]() {
        if (alive) return this->Emit("#Team_Cash_Award_No_Income", 0);
        auto l = this->GetLoseCash(CS2::ui8TeamNum::T);
        if (!l)return;
        this->Emit("#Team_Cash_Award_Loser_Bonus", *l);
        };

    switch (reason) {
    case CS2::RoundEndReason::RoundEnd_TargetBombed:
        return this->Emit("#Team_Cash_Award_T_Win_Bomb", 3500);
    case CS2::RoundEndReason::RoundEnd_BombDefused:
        this->Emit("#Team_Cash_Award_Planted_Bomb_But_Defused", 600);
        return OnLose();
    case CS2::RoundEndReason::RoundEnd_CTWin:
        return OnLose();
    case CS2::RoundEndReason::RoundEnd_TerroristWin:
        return this->Emit("#Team_Cash_Award_Elim_Bomb", 3250);
    case CS2::RoundEndReason::RoundEnd_TargetSaved:
        return OnLose();
    }
}

void RewardFix::OnRoundStart(CS2::CGameEvent* pEvent) {
    try {
        auto pPawn = this->CS2Entitys->TryGetObservingPawn();
        if (!pPawn)return;
        auto team = tks::MRead(pPawn->m_iTeamNum());
        auto pGameRule = this->CS2->client.dwGameRules();
        if (!pGameRule)return;

        auto s = pGameRule->m_iRoundStartRoundNumber;
        auto alive = pGameRule->m_iMatchStats_PlayersAlive_CT[s];
        int x = 10;
        ++x;

    }
    catch (const tks::Exception& e) {
        this->LogError(e);
    }
}