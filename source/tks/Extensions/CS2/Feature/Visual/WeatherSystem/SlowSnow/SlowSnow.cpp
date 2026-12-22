#include "SlowSnow.hpp"
#include <Intro/HookView/HookView.hpp>

constexpr auto path = "particles/general/slow_snow.vpcf";

void SlowSnow::Menu() {
    auto node = tks::UI::RAIITreeNodeEx("慢速雪");
    if (!node)return;

    tks::UI::Checkbox("启用", this->enable);

    this->BaseMenu();
    ImGui::SeparatorText("特殊参数");
    tks::UI::SliderFloat("重力 X", this->gravityX, -100.0f, 100.0f);
    tks::UI::SliderFloat("重力 Y", this->gravityY, -100.0f, 100.0f);
    tks::UI::SliderFloat("重力 Z", this->gravityZ, -100.0f, 100.0f);
    tks::UI::SliderFloat("风场强度", this->windStrength, 0.0f, 10.0f);
}

bool SlowSnow::Init() {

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

void SlowSnow::UpdateParticle() {
    if (!this->hParticle.Valid())return;

    auto pos = this->CS2View->GetView().position;
    DirectX::XMFLOAT3& cp0 = pos;
    this->hParticle.Update(0, &cp0, 0);

    DirectX::XMFLOAT3 cp3{ this->radius, 0.0f, 0.0f };
    this->hParticle.Update(3, &cp3, 0);

    DirectX::XMFLOAT3 cp4{ this->gravityX, this->gravityY, this->gravityZ };
    DirectX::XMFLOAT3 cp5{ this->windStrength, 0.0f, 0.0f };
    this->hParticle.Update(4, &cp4, 0);
    this->hParticle.Update(5, &cp5, 0);

    this->BaseUpdate();
}