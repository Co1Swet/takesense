#include "FineParticleRain.hpp"
#include <Intro/HookView/HookView.hpp>

constexpr auto path = "particles/general/fine_particle_rain.vpcf";

void FineParticleRain::Menu() {
    auto node = tks::UI::RAIITreeNodeEx("细粒度雨");
    if (!node)return;

    tks::UI::Checkbox("启用", this->enable);

    this->BaseMenu();
    // ImGui::SeparatorText("特殊参数");
    // ImGui::Text("测试");
}

bool FineParticleRain::Init() {

    this->SubscribeSync("Particle/Clear", [](auto&&...) {
        ins->hParticle = {};
        });
    this->SubscribeSync("Particle/Build", [](auto&&...) {
        if (ins->enable == false)return;
        if (!ResourceSystem::GetInstance().IsResourceReachable(path)) {
            ins->FindModule<ResourceSystem>()->PreCache(path);
        }
        ins->hParticle = ParticleManager::GetInstance().CreateParticleHandle(path, 2, 0ll, 0ll, 0ll, 0);
        });
    this->SubscribeSync("Particle/Update", [](auto&&...) {
        if (ins->enable == false)return;
        ins->UpdateParticle();
        });

    this->UIRegisterCallback("UI.Weather", [](auto&&...) {
        ins->Menu();
        });

    return true;
}

void FineParticleRain::UpdateParticle() {
    if (!this->hParticle.Valid())return;

    auto pos = this->CS2View->GetView().position;
    DirectX::XMFLOAT3& cp0 = pos;
    this->hParticle.Update(0, &cp0, 0);

    DirectX::XMFLOAT3 vMin{ -50.0f, 50.0f, -120.0f };
    DirectX::XMFLOAT3 vMax{ 50.0f, 50.0f, -80.0f };
    
    this->hParticle.Update(2, &vMin, 0);
    this->hParticle.Update(3, &vMax, 0);
    
    // 折射量倍率：1.0 → 0.02 / 0.01
    DirectX::XMFLOAT3 cp4{ 1.0f, 0.0f, 0.0f };
    this->hParticle.Update(4, &cp4, 0);

    this->BaseUpdate();
}