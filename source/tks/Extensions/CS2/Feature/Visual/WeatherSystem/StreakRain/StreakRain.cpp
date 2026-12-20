#include "StreakRain.hpp"

static auto path = "particles/general/rain_around_final.vpcf";

bool StreakRain::Init() {

    this->SubscribeSync("Particle/Clear", [](auto&&...) {
        ins->hParticle = {};
        });

    this->SubscribeSync("Particle/Build", [](auto&&...) {
        if (!ResourceSystem::GetInstance().IsResourceReachable(path)) {
            ins->FindModule<ResourceSystem>()->PreCache(path);
        }
        ins->hParticle = ParticleManager::GetInstance().CreateParticleHandle(path, 2, 0ll, 0ll, 0ll, 0);
        });

    this->SubscribeSync("Particle/Update", [](auto&&...) {
        ins->UpdateParticle();
        });

    return true;
}

void StreakRain::UpdateParticle() {
    if (!this->hParticle.Valid())return;

    DirectX::XMFLOAT3 cp2 = { 512.0f, 500.0f, 1000.0f };
    this->hParticle.Update(2, &cp2, 0);

    // DirectX::XMFLOAT3 positios{
    //     this->positionX.load(std::memory_order_acquire),
    //     this->positionY.load(std::memory_order_acquire),
    //     this->positionZ.load(std::memory_order_acquire)
    // };
    // this->hParticle.Update(0, &positios, 0);

    // DirectX::XMFLOAT3 bmin{
    //     this->boundsMinX.load(std::memory_order_acquire),
    //     this->boundsMinY.load(std::memory_order_acquire),
    //     this->boundsMinZ.load(std::memory_order_acquire)
    // };
    // DirectX::XMFLOAT3 bmax{
    //     this->boundsMaxX.load(std::memory_order_acquire),
    //     this->boundsMaxY.load(std::memory_order_acquire),
    //     this->boundsMaxZ.load(std::memory_order_acquire)
    // };
    // this->hParticle.Update(1, &bmin, 0);
    // this->hParticle.Update(2, &bmax, 0);

    // DirectX::XMFLOAT3 emitRate = { this->emitRate.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(3, &emitRate, 0);

    // DirectX::XMFLOAT3 curlStrength = { this->curlStrength.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(4, &curlStrength, 0);

    // DirectX::XMFLOAT3 color{
    //     this->colorR.load(std::memory_order_acquire),
    //     this->colorG.load(std::memory_order_acquire),
    //     this->colorB.load(std::memory_order_acquire)
    // };
    // this->hParticle.Update(5, &color, 0);


    // DirectX::XMFLOAT3 size = { this->size.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(6, &size, 0);
    // DirectX::XMFLOAT3 opacity = { this->opacity.load(std::memory_order_acquire), 0.0f, 0.0f };
    // this->hParticle.Update(7, &opacity, 0);


    // DirectX::XMFLOAT3 glowIntensity = { this->glowIntensity.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(8, &glowIntensity, 0);
    // DirectX::XMFLOAT3 glowOpacity = { this->glowOpacity.load(std::memory_order_acquire), 0.0f, 0.0f };
    // this->hParticle.Update(9, &glowOpacity, 0);

    // DirectX::XMFLOAT3 gravity = { 0, 0, this->gravityZ.load(std::memory_order_acquire) };
    // this->hParticle.Update(10, &gravity, 0);

    // // 11 LazyCull 的速度阈值（X 有效），落地停住才进入计时
    // DirectX::XMFLOAT3 cullSpeed = { this->cullSpeed.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(11, &cullSpeed, 0);
    // // 12 慢下来之后存活的秒数
    // DirectX::XMFLOAT3 cullTime = { this->cullTime.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(12, &cullTime, 0);
    // // 13 VISIBILITY_GATE：预留性填充
    // DirectX::XMFLOAT3 visibilityGate = { this->visibilityGate.load(std::memory_order_acquire), 0, 0 };
    // this->hParticle.Update(13, &visibilityGate, 0);

    // // 14/15 预留槽，一律写零
    // DirectX::XMFLOAT3 reservedForce = { 0, 0, 0 };
    // DirectX::XMFLOAT3 reservedDiag = { 0, 0, 0 };
    // this->hParticle.Update(14, &reservedForce, 0);
    // this->hParticle.Update(15, &reservedDiag, 0);
}