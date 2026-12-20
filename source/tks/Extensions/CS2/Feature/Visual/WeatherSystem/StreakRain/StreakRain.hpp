#pragma once
#include <Feature/Visual/WeatherSystem/WeatherSystem.hpp>

class StreakRain final :public WeatherModule<StreakRain> {

    void Menu();
    bool Init()override;
    void UpdateParticle();
};