#include "ThrowableSoundFix.hpp"
#include <CS2Math/MurmurHash.hpp>
#include <Support/SpatialProbeService/SpatialProbeService.hpp>

constexpr auto kLong = CS2::WrapHash("control.deafenLong");
constexpr auto kMedium = CS2::WrapHash("control.deafenMedium");
constexpr auto kShort = CS2::WrapHash("control.deafenShort");
constexpr auto kHE = CS2::WrapHash("control.deafenHE");
static_assert(kLong == 0xf339fbbbu);

void ThrowableSoundFix::Menu() {
    tks::UI::Checkbox("闪光致聋", this->enable);
}

bool ThrowableSoundFix::Init() {
    this->pCS2Sound = this->FindModule<CS2Sound>();
    this->FindModule<SpatialProbeService>();

    this->SubscribeSync("Hook/FireEventClientSide/flashbang_detonate/Post", [](tks::Message& msg) {
        try {
            auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
            ins->On_flashbang_detonate(pEvent);
        }
        catch (const tks::Exception& e) {
            ins->LogError(e);
        }
        });
    this->UIRegisterCallback("UI.Sound", [](auto&&...) {
        ins->Menu();
        });

    return true;
}

void ThrowableSoundFix::On_flashbang_detonate(CS2::CGameEvent* pEvent) {
    auto pPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pPawn)return;

    auto x = pEvent->GetFloat(CS2::GameEventKey::x);
    auto y = pEvent->GetFloat(CS2::GameEventKey::y);
    auto z = pEvent->GetFloat(CS2::GameEventKey::z);

    auto node = tks::MRead(pPawn->pGameSceneNode());
    if (!node)return;
    auto pos = pPawn->GetEyePos();

    using namespace DirectX;

    XMFLOAT3 blast{ x, y, z + 1.0f };
    auto dis = Distance(pos, blast);
    if (dis >= 1000.0f) return;

    auto way = SpatialProbeService::GetInstance().GetPathfindNodePositions(pos, blast);

    if (way.size() != 2) {
        XMVECTOR fwd = XMVector3Normalize(XMVectorSet(
            pos.x - blast.x, pos.y - blast.y, pos.z - blast.z, 0));
        XMVECTOR wUp = XMVectorSet(0, 0, 1, 0);
        XMVECTOR right = XMVector3Normalize(XMVector3Cross(fwd, wUp));
        XMVECTOR up2 = XMVector3Cross(right, fwd);
        XMFLOAT3 vr, vu;
        XMStoreFloat3(&vr, right);
        XMStoreFloat3(&vu, up2);

        auto sample = [&](float a, float b) -> XMFLOAT3 {
            return { blast.x + vr.x * a + vu.x * b,
                     blast.y + vr.y * a + vu.y * b,
                     blast.z + vr.z * a + vu.z * b };
            };
        const XMFLOAT3 probes[3] = {
            sample(0.0f, 50.0f),
            sample(-75.0f, 10.0f),
            sample(75.0f, 10.0f)
        };

        int visible = 0;
        for (const auto& p : probes)
            if (SpatialProbeService::GetInstance().GetPathfindNodePositions(pos, p).size() == 2)
                ++visible;

        if (visible == 0) return;
    }

    if (dis >= 500.0f) {
        this->pCS2Sound->StartSoundEventByName("Flashbang.Ring.Short");
        this->pCS2Sound->GetSoundSystem()->ApplyAudioParameterByHash(kShort);
        return;
    }
    if (dis >= 100) {
        this->pCS2Sound->StartSoundEventByName("Flashbang.Ring.Medium");
        this->pCS2Sound->GetSoundSystem()->ApplyAudioParameterByHash(kMedium);
        return;
    }
    this->pCS2Sound->StartSoundEventByName("Flashbang.Ring.Long");
    this->pCS2Sound->GetSoundSystem()->ApplyAudioParameterByHash(kLong);
}