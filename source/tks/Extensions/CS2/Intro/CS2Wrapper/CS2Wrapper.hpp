#pragma once
#include <tks/Framework/Framework.hpp>
#include <tks/Utils/WinExt/WinExt.hpp>
#include <Intro/Signatures.hpp>
#include <Game/Games.hpp>
#include <tks/Utils/WinExt/HookMixin.hpp>

class CS2Wrapper final :public tks::Module<CS2Wrapper>, public HookMixin<CS2Wrapper> {
    std::unique_ptr<tks::Hook> hkSource2Client002_Init = nullptr;

    void OnClientLoad(tks::Message& msg);
    void OnEngine2Load(tks::Message& msg);
    void OnTier0Load(tks::Message& msg);
    void OnPanoramaLoad(tks::Message& msg);

    bool Init()override;
public:
    CS2::Module::Client client{};
    CS2::Module::engine2 engine2{};
    tks::Memory::DllModule server{};

    tks::Memory::DllModule tier0{};
    tks::Memory::DllModule panorama{};
    tks::Memory::DllModule scenesystem{};
    tks::Memory::DllModule resourcesystem{};
    tks::Memory::DllModule rendersystemdx11{};
    tks::Memory::DllModule particles{};
    tks::Memory::DllModule materialsystem2{};
    tks::Memory::DllModule filesystem_stdio{};

    void* pSource2Client002 = nullptr;
    void* Source2EngineToClient001 = nullptr;
    
    // CS2全局变量
    CCSGlobalVars* CSGlobalVars{};
    std::atomic<Steam64UID> localSteamUID{};
};