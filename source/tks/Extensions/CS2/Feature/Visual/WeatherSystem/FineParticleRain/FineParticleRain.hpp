#pragma once
#include <Feature/Visual/WeatherSystem/WeatherSystem.hpp>

class FineParticleRain final :public WeatherModule<FineParticleRain> {

    void Menu();
    bool Init()override;
    void UpdateParticle();
};