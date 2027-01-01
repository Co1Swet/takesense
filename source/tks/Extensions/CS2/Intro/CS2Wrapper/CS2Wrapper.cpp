#include "CS2Wrapper.hpp"
#include <tks/Framework/Base/UI/UI.hpp>
#include <Intro/Intros.hpp>

bool CS2Wrapper::Init() {
    (*this)
        .SubscribeSync("Hook/LoadLibraryExW/client.dll", [](tks::Message& msg) {return ins->OnClientLoad(msg);})
        .SubscribeSync("Hook/LoadLibraryExW/engine2.dll", [](tks::Message& msg) {return ins->OnEngine2Load(msg);})
        .SubscribeSync("Hook/LoadLibraryExW/tier0.dll", [](tks::Message& msg) {return ins->OnTier0Load(msg);})
        .SubscribeSync("Hook/LoadLibraryExW/panorama.dll", [](tks::Message& msg) {return ins->OnPanoramaLoad(msg);})
        ;

    this->SubscribeSync("Hook/LoadLibraryExW/scenesystem.dll", [](tks::Message& msg) {
        ins->scenesystem = tks::Memory::DllModule(L"scenesystem.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/resourcesystem.dll", [](tks::Message& msg) {
        ins->resourcesystem = tks::Memory::DllModule(L"resourcesystem.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/rendersystemdx11.dll", [](tks::Message& msg) {
        ins->rendersystemdx11 = tks::Memory::DllModule(L"rendersystemdx11.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/particles.dll", [](tks::Message& msg) {
        ins->particles = tks::Memory::DllModule(L"particles.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/materialsystem2.dll", [](tks::Message& msg) {
        ins->materialsystem2 = tks::Memory::DllModule(L"materialsystem2.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/filesystem_stdio.dll", [](tks::Message& msg) {
        ins->filesystem_stdio = tks::Memory::DllModule(L"filesystem_stdio.dll");
        });
    this->SubscribeSync("Hook/LoadLibraryExW/server.dll", [](tks::Message& msg) {
        ins->server = tks::Memory::DllModule(L"server.dll");
        });

    this->SendTask("CSControl", "Update", []()->bool {
        ins->Update();
        return true;
        });

    //this->SendUIRoot("RTEST", [](auto&&...) {return ins->Window();});

    return true;
}

void CS2Wrapper::OnClientLoad(tks::Message& msg) {
    this->client = CS2::Module::Client(L"client.dll");
    this->pSource2Client002 = this->client.GetProcAddressT<void* (const char*, int*)>("CreateInterface")("Source2Client002", nullptr);
    this->hkSource2Client002_Init = tks::Hook::Create((uint8_t*)IVClass::Assume(this->pSource2Client002)->GetVFuncPtr(3),
        [](tks::Hook* hk, RegContext* ctx) {
            using Source2Client002_Init_t = uint64_t(*)(void* pThis);
            ctx->rax = hk->CallMaybeAs<Source2Client002_Init_t>((void*)ctx->rcx);
            ins->PublishSync("Hook/Source2Client002::Inited"_hash);
            ins->hkSource2Client002_Init->Detach();
            auto t = ins->client.GetTextRegion().FindRegion(CS2::Signatures::Steam::GetSteamLocalPlayerUID).Data();
            auto msg = tks::Message("CS/LocalPlayerUID"_hash);
            auto&& [uid] = msg.Access<Steam64UID>();
            reinterpret_cast<uint64_t* (*)(uint64_t*)>(t)(&uid);
            ins->localSteamUID.store(uid, std::memory_order_seq_cst);
            ins->PublishAsync(std::move(msg));
            return tks::Hook::Then::Return;
        }
    ) | value_or_throw;
    this->RegisterAttachHook(this->hkSource2Client002_Init, "Source2Client002::Init");

    this->SendTask("CSControl", "Main", []()->bool {
        try {// 获取CS2全局变量
            ins->CSGlobalVars = tks::MRead<CCSGlobalVars*>(ins->client.GetBaseAddress() + cs2_dumper::offsets::client_dll::dwGlobalVars);
        }
        catch (const tks::Exception& e) {
            ins->LogWarning(e);
        }
        return true;
        });
}
void CS2Wrapper::OnEngine2Load(tks::Message& msg) {
    this->engine2 = CS2::Module::engine2(L"engine2.dll");
    this->Source2EngineToClient001 = this->engine2.GetProcAddressT<void* (const char*, int*)>
        ("CreateInterface")("Source2EngineToClient001", nullptr);
}
void CS2Wrapper::OnTier0Load(tks::Message& msg) {
    this->tier0 = tks::Memory::DllModule(L"tier0.dll");
}
void CS2Wrapper::OnPanoramaLoad(tks::Message& msg) {
    this->panorama = tks::Memory::DllModule(L"panorama.dll");
}