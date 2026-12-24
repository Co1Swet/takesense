#pragma once
#include <Intro/CSModuleBase.hpp>

namespace CS2 {
    class ISoundOpSystem {
        virtual void unk0() = 0;
    };
    class ISoundEventManager {
    public:
        virtual void unk0() = 0;
        virtual void unk1() = 0;
        virtual const char* ParseSoundEventNameFromHash(uint32_t hash) = 0;
    };

    class SoundOpSystem001 : public ISoundOpSystem, public ISoundEventManager {
    public:

    };

    struct SosStartSoundEventMessage {
        uint8_t   opaque[0x40];
        uint32_t  hasBits;
        uint32_t  pad44;
        CS2::CUtlStringRef taggedSoundString;
        uint32_t  seed;
        uint32_t  soundeventHash;
        int16_t   pitch;
        int16_t   pad5A;
        float     startTimeOrVolume;
        int32_t   sourceEntityIndex;
        uint8_t   tail[0x04];
    };
    static_assert(sizeof(SosStartSoundEventMessage) == 0x68);
    static_assert(offsetof(SosStartSoundEventMessage, soundeventHash) == 0x54);
    static_assert(offsetof(SosStartSoundEventMessage, sourceEntityIndex) == 0x60);
}

class CS2Sound final :public CSModule<CS2Sound> {
    CS2::SoundOpSystem001** ppSoundOpSystem001 = nullptr;

    using PlayEntitySound_t = void(*)(CS2::C_CSPlayerPawn* pSourcePawn, CS2::C_CSPlayerPawn* pListenerPawn, const char* soundName);
    PlayEntitySound_t pPlayEntitySound = nullptr;

    bool Init()override;
public:
    inline CS2::SoundOpSystem001* GetSoundOpSystem() { return *this->ppSoundOpSystem001; }
    inline void PlayEntitySound(CS2::C_CSPlayerPawn* pSourcePawn, CS2::C_CSPlayerPawn* pListenerPawn, const char* soundName) {
        return this->pPlayEntitySound(pSourcePawn, pListenerPawn, soundName);
    }
};