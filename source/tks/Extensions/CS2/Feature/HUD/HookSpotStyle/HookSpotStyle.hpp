#pragma once
#include <Intro/Intros.hpp>

class HookSpotStyle final :public CSModule<HookSpotStyle> {
    std::unique_ptr<tks::Hook> hkPos_Spot_WriteMaybeEnumToChangeRadarPlayerDraw = nullptr;
    std::unique_ptr<tks::Hook> hkFunc_FinallyUpdatePlayerState = nullptr;

    TKSReflBool(hideNumLabel, true);
    TKSReflBool(transSpecLabel, true);
    TKSReflBool(repairEnenyStyle, true);

    void Menu();
    bool Init()override;
};