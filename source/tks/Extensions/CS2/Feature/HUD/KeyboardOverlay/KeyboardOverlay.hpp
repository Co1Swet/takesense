#pragma once
#include <Intro/Intros.hpp>

class UserCmdHeldProvider;

class KeyboardOverlay final : public CSModule<KeyboardOverlay> {
    UserCmdHeldProvider* pHeldProvider = nullptr;

    TKSReflBool(enabled, false);
    TKSReflBool(showMouse, true);
    TKSReflFloat(scale, 1.0f);
    TKSReflFloat(mouseScale, 1.0f);
    TKSReflFloat(positionX, 50.0f);
    TKSReflFloat(positionY, 95.0f);
    TKSReflInt(mousePositionMode, 0);
    TKSReflFloat(mousePositionX, 75.0f);
    TKSReflFloat(mousePositionY, 50.0f);
    TKSReflFloat(opacity, 0.95f);
    TKSReflFloat(mouseOpacity, 0.95f);

    bool Init() override;
    void Menu();
    void Draw();
};