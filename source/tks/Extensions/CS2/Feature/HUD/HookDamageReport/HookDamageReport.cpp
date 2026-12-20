#include "HookDamageReport.hpp"
#include "CFakeDamageRecordPool.hpp"

void HookDamageReport::Menu() {
    tks::UI::Checkbox("启用伤害报告增强", this->enable);
}

bool HookDamageReport::Init() {
    this->pClientPanorama = this->FindModule<ClientPanorama>();
    this->pDamageRecorder = this->FindModule<DamageRecorder>();

    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](auto&&...) {
        // 数据注入
        auto tPos_GettedController = ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Hud::DamageReport::Pos_GettedController).Data();
        ins->hkPos_GettedController = tks::Hook::Create(tPos_GettedController, [](tks::Hook* hk, RegContext* ctx) {
            return ins->OnPos_GettedController(hk, ctx);
            }, true) | value_or_throw;
        ins->RegisterAttachHook(ins->hkPos_GettedController, "Pos_GettedController");
        // 更新拦截
        auto tFunc_UpdateDamageReport = ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Hud::DamageReport::Func_UpdateDamageReport).Data();
        ins->pFunc_UpdateDamageReport = (UpdateDamageReport_t)tFunc_UpdateDamageReport;
        ins->hkFunc_UpdateDamageReport = tks::Hook::Create(tFunc_UpdateDamageReport, [](tks::Hook* hk, RegContext* ctx) {
            return ins->OnUpdateDamageReport(hk, ctx);
            }) | value_or_throw;
        ins->RegisterAttachHook(ins->hkFunc_UpdateDamageReport, "Func_UpdateDamageReport");
        // 清除拦截
        auto t = (DispatchClearAllPostRoundDamageReportPanels_t)ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Hud::DamageReport::Pos_Call_DispatchClearAllPostRoundDamageReportPanels)
            .TryGetCallTarget();
        ins->hkFunc_DispatchClearAllPostRoundDamageReportPanels = tks::Hook::Create((uint8_t*)t, [](tks::Hook* hk, RegContext* ctx) {
            return tks::Hook::Then::Return;
            }) | value_or_throw;
        ins->RegisterAttachHook(ins->hkFunc_DispatchClearAllPostRoundDamageReportPanels,
            "hkFunc_DispatchClearAllPostRoundDamageReportPanels");
        ins->pRawDispatchClearAllPostRoundDamageReportPanels = (DispatchClearAllPostRoundDamageReportPanels_t)
            ins->hkFunc_DispatchClearAllPostRoundDamageReportPanels->pMaybeRawFunc;
        });
    // 循环驱动
    this->SubscribeSync("Hook/CSMainLoop", [](auto&&...) {
        ins->OnMainLoop();
        });
    // 游戏事件
    this->SubscribeSync("Hook/FireEventClientSide/round_freeze_end/Post", [](auto&&...) {
        ins->needUpdate = true;
        });
    this->SubscribeSync("Hook/FireEventClientSide/round_end/Post", [](auto&&...) {
        ins->needUpdate = true;
        });
    // 我的事件
    this->SubscribeSync("Hook/MainLoop/TickSkipped", [](auto&&...) {
        ins->needUpdate = true;
        });
    this->SubscribeSync("Hook/ClearForSee", [](auto&&...) {
        ins->needUpdate = true;
        });
    // UI注册
    this->UIRegisterCallback("UI.HUDTeamCounter", [](auto&&...) {
        ins->Menu();
        });

    return true;
}
void HookDamageReport::OnMainLoop() {
    if (ins->needUpdate == false)return;
    ins->needUpdate = false;
    try {
        auto pGameRules = this->CS2->client.dwGameRules();
        if (!pGameRules)return this->ClearDamageReport();
        if (pGameRules->IsGameActive())return this->ClearDamageReport();
        return ins->UpdateDamageReport();
    }
    catch (const tks::Exception& e) {
        this->LogError(e);
    }
}
tks::Hook::Then HookDamageReport::OnPos_GettedController(tks::Hook* hk, RegContext* ctx) {
    CS2::C_CSPlayerPawn* pObservingPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pObservingPawn)
        return tks::Hook::Then::Continue;

    auto* pObservingController = this->CS2Entitys
        ->GetBaseEntityFromHandle(tks::MRead(pObservingPawn->m_hController()))
        ->As<CS2::CCSPlayerController>();

    if (pObservingController) {
        ctx->rax = reinterpret_cast<uint64_t>(pObservingController);
    }
    return tks::Hook::Then::Continue;
}
tks::Hook::Then HookDamageReport::OnUpdateDamageReport(tks::Hook* hk, RegContext* ctx) {
    auto* pObservingPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pObservingPawn)return tks::Hook::Then::Continue;

    auto* pObservedController = this->CS2Entitys
        ->GetBaseEntityFromHandle(tks::MRead(pObservingPawn->m_hController()))
        ->As<CS2::CCSPlayerController>();
    if (!pObservedController)return tks::Hook::Then::Continue;

    auto* pDamageServices = tks::MRead(pObservedController->m_pDamageServices());
    if (!pDamageServices)return tks::Hook::Then::Continue;

    auto hObserved = this->CS2Entitys->TryGetControllerHandle(pObservedController).value_or(CS2::CBaseHandle());
    if (!hObserved.Valid())return tks::Hook::Then::Continue;
    // 替换
    auto origSize = pDamageServices->m_DamageList.m_nSize;
    auto origData = pDamageServices->m_DamageList.m_pData;
    this->RefreshPool(pObservedController, hObserved);
    auto& pool = CFakeDamageRecordPool::Get();
    pDamageServices->m_DamageList.m_nSize = pool.Count();
    pDamageServices->m_DamageList.m_pData = pool.Data();

    auto r = hk->CallMaybeAs<UpdateDamageReport_t>(ctx->rcx);
    ctx->rax = r;
    // 恢复
    pDamageServices->m_DamageList.m_nSize = origSize;
    pDamageServices->m_DamageList.m_pData = origData;
    return tks::Hook::Then::Return;
}

void HookDamageReport::UpdateDamageReport() {
    try {
        auto pCCSGO_HudTeamCounter = this->pClientPanorama->FindHudElement("CCSGO_HudTeamCounter");
        if (!pCCSGO_HudTeamCounter)return;
        auto rule = this->CS2->client.dwGameRules();
        if (rule->IsGameActive())return;
        this->pFunc_UpdateDamageReport(pCCSGO_HudTeamCounter - 32);
    }
    catch (const tks::Exception& e) {
        this->LogError(e);
        return;
    }
}
void HookDamageReport::ClearDamageReport() {
    try {
        auto pCCSGO_HudTeamCounter = this->pClientPanorama->FindHudElement("CCSGO_HudTeamCounter");
        if (!pCCSGO_HudTeamCounter)return;
        this->pRawDispatchClearAllPostRoundDamageReportPanels(pCCSGO_HudTeamCounter - 32);
    }
    catch (const tks::Exception& e) {
        this->LogError(e);
        return;
    }
}

void HookDamageReport::RefreshPool(CS2::CCSPlayerController* pObservedController, CS2::CBaseHandle hObserved) {
    auto& pool = CFakeDamageRecordPool::Get();
    pool.Clear();

    auto observedTeam = tks::MRead(pObservedController->m_iTeamNum());
    auto observedSteamId = tks::MRead(pObservedController->m_steamID());
    auto round = this->CS2->client.dwGameRules()->m_nRoundStartCount;

    auto gaveHits = this->pDamageRecorder->GetPlayerGiveDamageInfo(round, observedSteamId);
    auto tookHits = this->pDamageRecorder->GetPlayerTakeDamageInfo(round, observedSteamId);

    struct EnemyAgg {
        float damage = 0.0f;
        int   hits = 0;
        CS2::EKillTypes_t killType = CS2::EKillTypes_t::KILL_NONE;
    };

    std::map<Steam64UID, EnemyAgg> gaveAgg;
    for (const auto& h : gaveHits) {
        auto& agg = gaveAgg[h.victim];
        agg.damage += static_cast<float>(h.damage);
        agg.hits += 1;
        if (h.isKill) {
            agg.killType = CS2::TranslateKillType(h.damageType);
        }
    }

    std::map<Steam64UID, EnemyAgg> tookAgg;
    for (const auto& h : tookHits) {
        auto& agg = tookAgg[h.attacker];
        agg.damage += static_cast<float>(h.damage);
        agg.hits += 1;
        if (h.isKill) {
            agg.killType = CS2::TranslateKillType(h.damageType);
        }
    }

    for (const auto& [enemyId, agg] : gaveAgg) {
        auto* pEnemy = this->CS2Entitys->FindControllerBySteam64UID(enemyId);
        if (!pEnemy) continue;
        if (tks::MRead(pEnemy->m_iTeamNum()) == observedTeam) continue;
        auto hEnemy = this->CS2Entitys->TryGetControllerHandle(pEnemy).value_or({});
        if (!hEnemy.Valid()) continue;

        pool.Add(hObserved, hEnemy, agg.damage, agg.hits, agg.killType);
    }

    for (const auto& [enemyId, agg] : tookAgg) {
        auto* pEnemy = this->CS2Entitys->FindControllerBySteam64UID(enemyId);
        if (!pEnemy) continue;
        if (tks::MRead(pEnemy->m_iTeamNum()) == observedTeam) continue;
        auto hEnemy = this->CS2Entitys->TryGetControllerHandle(pEnemy).value_or({});
        if (!hEnemy.Valid()) continue;

        pool.Add(hEnemy, hObserved, agg.damage, agg.hits, agg.killType);
    }
}