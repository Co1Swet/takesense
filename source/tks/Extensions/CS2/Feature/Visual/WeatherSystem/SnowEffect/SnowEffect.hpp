#pragma once
#include <Feature/Visual/WeatherSystem/WeatherSystem.hpp>

class SnowEffect final :public WeatherModule<SnowEffect> {

    void Menu();
    bool Init()override;
    void UpdateParticle();
};