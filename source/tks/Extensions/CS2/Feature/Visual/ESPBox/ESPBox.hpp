#pragma once
#include <Intro/Intros.hpp>

class ESPBox final :public CSModule<ESPBox> {
    TKSReflBool(enable, false);
    void Draw();
    bool Init()override;
};