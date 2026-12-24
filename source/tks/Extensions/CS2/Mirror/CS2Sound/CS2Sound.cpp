#include "CS2Sound.hpp"

bool CS2Sound::Init() {

    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](auto&&...) {
        ins->ppSoundOpSystem001 = (CS2::SoundOpSystem001**)ins->CS2->client.GetTextRegion()
            .FindRegion(CS2::Signatures::Sound::Pos_MovSoundOpSystem001).TryGetMovRipTarget();
        auto pFunc = ins->CS2->client.GetTextRegion().FindRegion(CS2::Signatures::Sound::PlayEntitySound);
        ins->pPlayEntitySound = std::bit_cast<PlayEntitySound_t>(pFunc.Data());
        });

    return true;
}