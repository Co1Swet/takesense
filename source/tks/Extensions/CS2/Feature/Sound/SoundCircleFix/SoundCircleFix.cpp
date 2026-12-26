#include "SoundCircleFix.hpp"

bool SoundCircleFix::Init() {
    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](tks::Message& msg) {
        ins->OnClient();
        });
    this->SubscribeSync("Hook/MainLoop/TickSkipped", [](auto&&...) {
        ins->needClear = true;
        });
    this->SubscribeSync("Hook/ClearForSee", [](auto&&...) {
        ins->needClear = true;
        });

    return true;
}
void SoundCircleFix::OnClient() {
    this->hkPos_GetPawnUpdateCirclePos = tks::Hook::Create(this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnUpdateCirclePos).Data(), [](tks::Hook* hk, RegContext* ctx) {
            if (!ins->enable.load())return tks::Hook::Then::Continue;
            auto pOBing = ins->CS2Entitys->TryGetObservingPawn();
            if (pOBing)ctx->rax = (uint64_t)pOBing;
            return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnUpdateCirclePos, "Pos_GetPawnUpdateCirclePos");

    auto t = this->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnForStep).Data();
    this->hkPos_GetPawnForStep = tks::Hook::Create(t, [](tks::Hook* hk, RegContext* ctx) {
        if (!ins->enable.load())return tks::Hook::Then::Continue;
        auto pOBing = ins->CS2Entitys->TryGetObservingPawn();
        if (pOBing)ctx->rax = (uint64_t)pOBing;
        return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnForStep, "Pos_GetPawnForStep");

    auto t2 = this->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnForEvent).Data();
    this->hkPos_GetPawnForEvent = tks::Hook::Create(t2, [](tks::Hook* hk, RegContext* ctx) {
        if (!ins->enable.load())return tks::Hook::Then::Continue;
        try {
            auto pOBing = ins->CS2Entitys->TryGetObservingPawn();
            if (!pOBing)return tks::Hook::Then::Continue;
            ctx->rax = std::bit_cast<uint64_t>(pOBing);
        }
        catch (std::exception& e) {
            ins->LogError(e.what());
        }
        return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnForEvent, "Pos_GetPawnForEvent");

    auto t3 = this->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::Circle::Pos_GetIndex).Data();
    this->hkPos_GetIndex = tks::Hook::Create(t3, [](tks::Hook* hk, RegContext* ctx) {
        if (ins->needClear) {
            ins->needClear = false;
            int* pIndex = (int*)ctx->rdx;
            *pIndex = -2;
            return tks::Hook::Then::SkipAllAndContinue;
        }
        return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetIndex, "Pos_GetIndex");
}