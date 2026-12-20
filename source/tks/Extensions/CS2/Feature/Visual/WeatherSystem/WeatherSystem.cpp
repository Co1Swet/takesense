#include "WeatherSystem.hpp"

void WeatherSystem::Menu(tks::UICoordinator* uico) {
    if (!ImGui::CollapsingHeader("天气"))return;

    uico->CallbackCall("UI.Weather"_hash, nullptr);

    tks::UI::Checkbox("雨", this->enable);

    if (ImGui::Button("刷新天气粒子")) {
        this->PublishAsync("Weather/Refresh"_hash);
    }

    ImGui::SeparatorText("粒子位置");
    tks::UI::SliderFloat("位置 X", this->positionX, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("位置 Y", this->positionY, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("位置 Z", this->positionZ, -5000.0f, 5000.0f);

    ImGui::SeparatorText("发射范围");
    tks::UI::SliderFloat("最小 X", this->boundsMinX, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("最小 Y", this->boundsMinY, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("最小 Z", this->boundsMinZ, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("最大 X", this->boundsMaxX, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("最大 Y", this->boundsMaxY, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("最大 Z", this->boundsMaxZ, -5000.0f, 5000.0f);

    ImGui::SeparatorText("粒子外观与物理");
    //tks::UI::SliderFloat("发射速率", this->emitRate, 0.0f, 10000.0f);
    tks::UI::SliderFloat("卷曲强度", this->curlStrength, -1000.0f, 1000.0f);
    
    tks::UI::SliderFloat("粒子尺寸", this->size, 0.0f, 10.0f);
    tks::UI::SliderFloat("不透明度", this->opacity, 0.0f, 1.0f);
    tks::UI::SliderFloat("发光强度", this->glowIntensity, 0.0f, 10.0f);
    tks::UI::SliderFloat("发光不透明度", this->glowOpacity, 0.0f, 1.0f);
    tks::UI::SliderFloat("重力 Z", this->gravityZ, -5000.0f, 5000.0f);
    tks::UI::SliderFloat("静止判定速度", this->cullSpeed, 0.0f, 100.0f);
    tks::UI::SliderFloat("静止后存活时间", this->cullTime, 0.0f, 60.0f);
}

bool WeatherSystem::Init() {
    (*this)
        .SubscribeAsync("Game/NewRound")
        .SubscribeAsync("Demo/GotoTick/Complete")
        .SubscribeAsync("Weather/Refresh")
        ;

    this->SubscribeSync("Hook/FrameStage/NetworkAnimationUpdate/Post", [](auto&&...) {
        try {
            ins->Update();
            ins->OnStage();
        }
        catch (const tks::Exception& e) {
            ins->LogError(e);
        }
        });

    this->UIRegisterCallback("UI.Vision", [](auto uico, auto&&...) {
        ins->Menu(uico);
        });

    return true;
}
static bool needBuild = false;
void WeatherSystem::ProcessMsg(tks::Message& msg) {
    switch (msg.type) {
    case "Game/NewRound"_hash:
    case "Demo/GotoTick/Complete"_hash:
    case "Weather/Refresh"_hash: {
        this->PublishSync("Particle/Clear"_hash);
        needBuild = true;
        break;
    }
    }
}

void WeatherSystem::OnStage() {
    this->PublishSync("Particle/Update"_hash);
    if (!needBuild)return;
    auto pawn = this->CS2Entitys->GetLocalPlayerPawnEx();
    if (!pawn)return;
    auto CS2Global = this->CS2->CSGlobalVars;
    if (!CS2Global)return;
    auto name = tks::Memory::ReadString(CS2Global->map_name_short);
    if (!name)return;
    if (name.value().contains("<empty>"))return;
    if (tks::MRead(&CS2Global->curtime) < 5.0f)return;

    this->PublishSync("Particle/Build"_hash);
    needBuild = false;
}