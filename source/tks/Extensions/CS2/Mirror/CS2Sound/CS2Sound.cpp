#include "CS2Sound.hpp"

bool CS2Sound::Init() {

    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](auto&&...) {
        ins->OnClient();
        });

    return true;
}

void CS2Sound::OnClient() {
    this->ppSoundSystem001 = (CS2::SoundSystem001**)this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::Pos_MovSoundSystem001).TryGetMovRipTarget();
    this->ppSoundOpSystem001 = (CS2::SoundOpSystem001**)this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::Pos_MovSoundOpSystem001).TryGetMovRipTarget();
    this->ppSoundOpGameSystem = (CS2::SoundOpGameSystem**)this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::Pos_MovSoundOpGameSystem).TryGetMovRipTarget();

    this->pPlayEntitySound = (PlayEntitySound_t)this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::PlayEntitySound).Data();
    this->pStartSoundEventByName = (StartSoundEventByName_t)this->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Sound::StartSoundEventByName).Data();
}

CS2::SosHandle* CS2Sound::StartSoundEventByName(const char* pszSoundEventName, CS2::SosHandle* pOutHandle,
    CS2::CRecipientFilter* pRecipientFilter, unsigned int index, int16_t nPitch, double unk) {

    if (pOutHandle)return this->pStartSoundEventByName(*this->ppSoundOpGameSystem, pOutHandle,
        pRecipientFilter, pszSoundEventName, index, nPitch, unk);
    else {
        CS2::SosHandle handle{};
        return this->pStartSoundEventByName(*this->ppSoundOpGameSystem, &handle,
            pRecipientFilter, pszSoundEventName, index, nPitch, unk);
    }
}