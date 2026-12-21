#pragma once
#include <Intro/Intros.hpp>

namespace CS2 {
    class IUIPanelClient {
    public:
        IUIPanelClient() = delete;
        virtual ~IUIPanelClient() = default;
    };
    class CPanel2D : public IUIPanelClient {
        uint8_t m_unknown[0x18];         // 补齐到 sizeof == 0x20
    };

    class IGameEventListener2 {
    public:
        IGameEventListener2() = delete;
        virtual ~IGameEventListener2() = default;
    };
    class CGameEventListener : public IGameEventListener2 {};
    class CCSGOHudElement : public CGameEventListener {};
}

class ClientPanorama final :public CSModule<ClientPanorama> {
    using FindHudElement_t = CS2::CCSGOHudElement*(*)(const char* name);
    FindHudElement_t pFindHudElement = nullptr;
    bool Init()override;
public:
    template<typename T>
    T* FindHudElement() {
        auto p = this->pFindHudElement(T::GetGameName());
        if (!p)return nullptr;
        return static_cast<T*>(p);
    }
};