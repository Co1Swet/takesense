#include "SoundCircleFix.hpp"
#include <Intro/HookGameEvents/HookGameEvents.hpp>

bool SoundCircleFix::Init() {
    this->FindModule<CS2Sound>();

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
    // 身份绑定钩子
    this->hkPos_GetPawnUpdateCirclePos = tks::Hook::Create(this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnUpdateCirclePos).Data(), [](tks::Hook* hk, RegContext* ctx) {
            if (!ins->enable.load())return tks::Hook::Then::Continue;
            auto pOBing = ins->CS2Entitys->TryGetObservingPawn();
            if (pOBing)ctx->rax = (uint64_t)pOBing;
            return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnUpdateCirclePos, "Pos_GetPawnUpdateCirclePos");
    // 其它异步入队钩子
    auto t = this->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnForStep).Data();
    this->pEmit = (Emit_t)(t - 42);
    this->hkPos_GetPawnForStep = tks::Hook::Create(t, [](tks::Hook* hk, RegContext* ctx) {
        if (!ins->enable.load())return tks::Hook::Then::Continue;
        auto pOBing = ins->CS2Entitys->TryGetObservingPawn();
        if (pOBing)ctx->rax = (uint64_t)pOBing;
        return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnForStep, "Pos_GetPawnForStep");
    // 事件异步入队钩子
    auto t2 = this->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::Circle::Pos_GetPawnForEvent).Data();
    this->hkPos_GetPawnForEvent = tks::Hook::Create(t2, [](tks::Hook* hk, RegContext* ctx) {
        ctx->rax = -1; // 抑制
        return tks::Hook::Then::Continue;
        }, true) | value_or_throw;
    this->RegisterAttachHook(this->hkPos_GetPawnForEvent, "Pos_GetPawnForEvent");
    // 只是清理用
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
// 在目前的CS2，其它异步入队钩子理论上是应当本身就是看的pawn，但是为了稳妥，我们补上一个替换
// player_sound实际上很多demo没有，我们这里抑制掉
// 然后从ISoundEventManager里面找信息去缓存数据
// 注意一个复杂的关系，游戏本身所调用的pawn的get用以判定是否enqueue，而这个判定在很多client里的模拟是跑的，提供了一部分圈
// 通过hook然后看来自hltv的信息几乎完全的demo可以把表dump出来，再交叉对比，可以得到下面的find的内容
// 还要依赖Sos侧hook的线程安全前提等（umap）
const SoundCircleFix::Des* SoundCircleFix::GetDes(const uint32_t hash) {
    auto it = this->dess.find(hash);
    if (it != this->dess.end())return &it->second;

    auto opSystem = CS2Sound::GetInstance().GetSoundOpSystem();
    const char* name = opSystem->ParseSoundEventNameFromHash(hash);
    if (!name)return nullptr;

    [&]() {
        std::string_view view(name);
        if (view.find("Step") == std::string_view::npos &&
            view.find("Land") == std::string_view::npos &&
            view.find("Fall") == std::string_view::npos &&
            view.find("Zoom") == std::string_view::npos &&
            view.find("Jump") == std::string_view::npos) {
            this->dess[hash] = { .use = false };
            return;
        }

        constexpr uint32_t kThreshold = 0x00442583;  // <=0.5 判定 0
        constexpr uint32_t kRadius = 0x7d58c040;
        constexpr uint32_t kDistanceCurve = 0xd7da5bc8;  // public.distance_volume_mapping_curve 的 finalize hash

        const void* pValue = nullptr;
        if (opSystem->GetSoundEventFieldElement(hash, kThreshold, &pValue, 0, false) &&
            pValue && *(const float*)pValue <= 0.5f) {
            
            this->dess[hash] = { .use = false };
            return;
        }

        float radius = 0.0f;
        pValue = nullptr;
        if (opSystem->GetSoundEventFieldElement(hash, kRadius, &pValue, 0, false) && pValue)
            radius = *(const float*)pValue;

        if (radius <= 0.0f) {
            bool isArray = false;
            const int count = opSystem->GetSoundEventFieldElementCount(hash, kDistanceCurve, &isArray, false);
            if (isArray && count > 1) {
                pValue = nullptr;
                if (opSystem->GetSoundEventFieldElement(hash, kDistanceCurve, &pValue, count - 1, false) && pValue)
                    radius = *(const float*)pValue;    // 距离-音量曲线最后一个点
            }
        }
        if (radius < 1.0f) {
            this->dess[hash] = { .use = false };
            return;
        }
        bool isStep = view.find("Step") != std::string_view::npos;
        this->dess[hash] = { .isStep = isStep,.use = true,.radius = static_cast<int>(radius) };
        }();
    it = this->dess.find(hash);
    return &it->second;
}
void SoundCircleFix::OnMsg(CS2::SosStartSoundEventMessage* msg) {
    if (!this->enable.load())return;
    auto pOBingPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pOBingPawn) return;
    
    auto entity = this->CS2Entitys->GetBaseEntity(msg->sourceEntityIndex);

    bool same = false;
    for (int depth = 0;entity != nullptr && depth < 3;++depth,
        entity = this->CS2Entitys->GetBaseEntityFromHandle(tks::MRead(entity->m_hOwnerEntity()))) {

        if (entity == pOBingPawn) {
            same = true;
            break;
        }
    }
    if (!same)return;

    const uint32_t hash = msg->soundeventHash;
    auto p = this->GetDes(hash);
    if (!p || !p->use)return;
    this->pEmit(pOBingPawn, p->radius, p->isStep ? 0.5f : 0.1f, p->isStep);
}