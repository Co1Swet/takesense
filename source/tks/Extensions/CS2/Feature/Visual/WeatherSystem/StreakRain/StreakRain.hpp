#pragma once
#include <Feature/Visual/WeatherSystem/WeatherSystem.hpp>

class StreakRain final :public WeatherModule<StreakRain> {

    bool Init()override;
    void UpdateParticle();
};