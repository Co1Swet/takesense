#include "ThrowableSoundFix.hpp"
#include <CS2Math/MurmurHash.hpp>

constexpr auto kLong = CS2::HashControlName("control.deafenLong");
constexpr auto kMedium = CS2::HashControlName("control.deafenMedium");
constexpr auto kShort = CS2::HashControlName("control.deafenShort");
constexpr auto kHE = CS2::HashControlName("control.deafenHE");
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

    CS2::CKV3MemberName kX{ CS2::WrapHash("x"),-1,nullptr };
    CS2::CKV3MemberName kY{ CS2::WrapHash("y"),-1,nullptr };
    CS2::CKV3MemberName kZ{ CS2::WrapHash("z"),-1,nullptr };
    auto x = pEvent->GetFloat(kX);
    auto y = pEvent->GetFloat(kY);
    auto z = pEvent->GetFloat(kZ);

    this->pCS2Sound->StartSoundEventByName("Flashbang.Ring.Long");
    this->pCS2Sound->GetSoundSystem()->ApplyAudioParameterByHash(kLong);
}