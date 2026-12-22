#pragma once
#include <Feature/Visual/WeatherSystem/WeatherSystem.hpp>

class SlowSnow final :public WeatherModule<SlowSnow> {
    TKSReflFloat(windStrength, 0.1f);
    TKSReflFloat(gravityX, 5.0f);
    TKSReflFloat(gravityY, 9.0f);
    TKSReflFloat(gravityZ, -38.0f);
    
    void Menu();
    bool Init()override;
    void UpdateParticle();
};