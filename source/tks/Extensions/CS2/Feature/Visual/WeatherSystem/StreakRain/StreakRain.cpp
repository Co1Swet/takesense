#include "StreakRain.hpp"
#include <Intro/HookView/HookView.hpp>

constexpr auto path = "particles/general/streak_rain.vpcf";

void StreakRain::Menu() {
    auto node = tks::UI::RAIITreeNodeEx("粗粒度雨");
    if (!node)return;

    tks::UI::Checkbox("启用", this->enable);

    this->BaseMenu();
    // ImGui::SeparatorText("特殊参数");
    // ImGui::Text("测试");
}

bool StreakRain::Init() {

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

void StreakRain::UpdateParticle() {
    if (!this->hParticle.Valid())return;

    auto pos = this->CS2View->GetView().position;
    DirectX::XMFLOAT3& cp0 = pos;
    this->hParticle.Update(0, &cp0, 0);

    this->BaseUpdate();
}