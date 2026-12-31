#include "WeatherSystem.hpp"

void WeatherSystem::Menu(tks::UICoordinator* uico) {
    if (!ImGui::CollapsingHeader("天气"))return;
    if (ImGui::Button("刷新天气粒子")) {
        this->PublishAsync("Weather/Refresh"_hash);
    }

    uico->CallbackCall("UI.Weather"_hash, nullptr);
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
void WeatherSystem::ProcessMsg(tks::Message* msg) {
    switch (msg->type) {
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