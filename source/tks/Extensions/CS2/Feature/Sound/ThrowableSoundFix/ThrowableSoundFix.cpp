#include "ThrowableSoundFix.hpp"
#include <CS2Math/MurmurHash.hpp>

constexpr auto kLong = CS2::WrapHash("control.deafenLong");
constexpr auto kMedium = CS2::WrapHash("control.deafenMedium");
constexpr auto kShort = CS2::WrapHash("control.deafenShort");
constexpr auto kHE = CS2::WrapHash("control.deafenHE");
static_assert(kLong == 0xf339fbbbu);

bool ThrowableSoundFix::Init() {
    this->pCS2Sound = this->FindModule<CS2Sound>();

    this->SubscribeSync("Hook/FireEventClientSide/flashbang_detonate/Post", [](tks::Message& msg) {
        auto&& [pEvent] = msg.Access<CS2::CGameEvent*>();
        ins->On_flashbang_detonate(pEvent);
        });

    return true;
}

void ThrowableSoundFix::On_flashbang_detonate(CS2::CGameEvent* pEvent) {

    auto x = pEvent->GetFloat(CS2::GameEventKey::x);
    auto y = pEvent->GetFloat(CS2::GameEventKey::y);
    auto z = pEvent->GetFloat(CS2::GameEventKey::z);

    auto pF = (void*)IVClass::Assume(pEvent)->GetVFuncPtr(9);

    this->pCS2Sound->StartSoundEventByName("Flashbang.Ring.Long");
    this->pCS2Sound->GetSoundSystem()->ApplyAudioParameterByHash(kLong);
}