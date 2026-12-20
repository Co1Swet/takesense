#pragma once
#include <Mirror/SceneSystem/SceneSystem.hpp>

class CloudController final :public CSModule<CloudController> {
    TKSReflBool(hideCloud, false);
    TKSReflBool(hideSun, false);

    void Menu();
    bool Init()override;
public:
    bool NeedHide(const char* matName);
};