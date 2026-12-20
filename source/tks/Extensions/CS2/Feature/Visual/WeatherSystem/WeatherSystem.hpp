#pragma once
#include <Intro/CSModuleBase.hpp>
#include <Mirror/ParticleManager/ParticleManager.hpp>
#include <Mirror/ResourceSystem/ResourceSystem.hpp>

class WeatherSystem final :public CSModule<WeatherSystem> {
    
    TKSRelfBool(enable, false);

    TKSRelfFloat(positionX, 0.0f);
    TKSRelfFloat(positionY, 0.0f);
    TKSRelfFloat(positionZ, 0.0f);

    TKSRelfFloat(boundsMinX, -2500.0f);
    TKSRelfFloat(boundsMinY, -2500.0f);
    TKSRelfFloat(boundsMinZ, 1000.0f);
    TKSRelfFloat(boundsMaxX, 2500.0f);
    TKSRelfFloat(boundsMaxY, 2500.0f);
    TKSRelfFloat(boundsMaxZ, 1500.0f);

    TKSRelfFloat(curlStrength, 0.0f);
    TKSRelfFloat(colorR, 1.0f);
    TKSRelfFloat(colorG, 1.0f);
    TKSRelfFloat(colorB, 1.0f);
    TKSRelfFloat(size, 0.1f);
    TKSRelfFloat(opacity, 0.2f);
    TKSRelfFloat(glowIntensity, 0.15f);
    TKSRelfFloat(glowOpacity, 0.1f);
    TKSRelfFloat(gravityZ, -1000.0f);
    TKSRelfFloat(cullSpeed, 12.0f);
    TKSRelfFloat(cullTime, 3.0f);
    TKSRelfFloat(visibilityGate, 1.0f);

    bool Init()override;
    void ProcessMsg(tks::Message& msg)override;
    void OnStage();
    void Menu(tks::UICoordinator* uico);
};

template<typename T>
class WeatherModule :public CSModule<T> {
protected:
    ParticleManager::HandleParticle hParticle{};

    // CP10 球型半径 [u]
    TKSRelfFloat(radius, 300.0f);
    // CP11 发射率 [个/s]
    TKSRelfFloat(emitRate, 5000.0f);
    // CP12 尺寸倍率 [×]
    TKSRelfFloat(radiusScale, 1.0f);

    // CP13 外观三元组 [×]，Vec3 拆三 float：X / Y / Z
    TKSRelfFloat(alphaScale, 1.0f);
    TKSRelfFloat(selfIllumIntensity, 1.0f);
    TKSRelfFloat(glowAlphaScale, 1.0f);

    // CP14 颜色基色 [0..1]，Vec3 拆三 float：R / G / B
    TKSRelfFloat(colorR, 1.0f);
    TKSRelfFloat(colorG, 1.0f);
    TKSRelfFloat(colorB, 1.0f);

    bool Deinit()override {
        this->hParticle = {};
        return true;
    }

    void BaseMenu() {
        tks::UI::SliderFloat("球型半径", this->radius, 0.0f, 1024.0f);
        tks::UI::SliderFloat("发射率", this->emitRate, 0.0f, 1000000.0f);
        tks::UI::SliderFloat("尺寸倍率", this->radiusScale, 0.0f, 4.0f);

        tks::UI::SliderFloat("透明度倍率", this->alphaScale, 0.0f, 2.0f);
        tks::UI::SliderFloat("发光强度", this->selfIllumIntensity, 0.0f, 4.0f);
        tks::UI::SliderFloat("发光透明度", this->glowAlphaScale, 0.0f, 2.0f);

        tks::UI::SliderFloat("颜色 R", this->colorR, 0.0f, 1.0f);
        tks::UI::SliderFloat("颜色 G", this->colorG, 0.0f, 1.0f);
        tks::UI::SliderFloat("颜色 B", this->colorB, 0.0f, 1.0f);
    }

    void BaseUpdate() {
        DirectX::XMFLOAT3 cp10{ this->radius, 0.0f, 0.0f };
        DirectX::XMFLOAT3 cp11{ this->emitRate, 0.0f, 0.0f };
        DirectX::XMFLOAT3 cp12{ this->radiusScale, 0.0f, 0.0f };
        DirectX::XMFLOAT3 cp13{ this->alphaScale, this->selfIllumIntensity, this->glowAlphaScale };
        DirectX::XMFLOAT3 cp14{ this->colorR, this->colorG, this->colorB };

        this->hParticle.Update(10, &cp10, 0);
        this->hParticle.Update(11, &cp11, 0);
        this->hParticle.Update(12, &cp12, 0);
        this->hParticle.Update(13, &cp13, 0);
        this->hParticle.Update(14, &cp14, 0);
    }
};