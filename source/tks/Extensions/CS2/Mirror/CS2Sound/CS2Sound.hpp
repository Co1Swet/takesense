#pragma once
#include <Intro/CSModuleBase.hpp>

namespace CS2 {
    class ISoundOpSystem {
        virtual void unk0() = 0;
    };
    class ISoundEventManager {
    public:
        virtual uint32_t ParseSoundEventHashFromName(const char* name, bool) = 0;
        virtual bool IsSoundEventHashValid(uint32_t hash) = 0;
        virtual const char* ParseSoundEventNameFromHash(uint32_t hash) = 0;
        virtual void unk003() = 0;
        virtual void unk004() = 0;
        virtual void unk005() = 0;
        virtual void unk006() = 0;
        virtual void unk007() = 0;
        virtual void unk008() = 0;
        virtual void unk009() = 0;
        virtual void unk010() = 0;
        virtual void unk011() = 0;
        virtual void unk012() = 0;
        virtual void unk013() = 0;
        virtual void unk014() = 0;
        virtual void unk015() = 0;
        virtual void unk016() = 0;
        virtual void unk017() = 0;
        virtual void unk018() = 0;
        virtual void unk019() = 0;
        virtual void unk020() = 0;
        virtual void unk021() = 0;
        virtual void unk022() = 0;
        virtual void unk023() = 0;
        virtual void unk024() = 0;
        virtual void unk025() = 0;
        virtual void unk026() = 0;
        virtual void unk027() = 0;
        virtual void unk028() = 0;
        virtual void unk029() = 0;
        virtual void unk030() = 0;
        virtual void unk031() = 0;
        virtual void unk032() = 0;
        virtual void unk033() = 0;
        virtual void unk034() = 0;
        virtual void unk035() = 0;
        virtual void unk036() = 0;
        virtual void unk037() = 0;
        virtual void unk038() = 0;
        virtual void unk039() = 0;
        virtual void unk040() = 0;
        virtual void unk041() = 0;
        virtual void unk042() = 0;
        virtual void unk043() = 0;
        virtual void unk044() = 0;
        virtual void unk045() = 0;
        virtual void unk046() = 0;
        virtual void unk047() = 0;
        virtual int GetSoundEventFieldElementCount(uint32_t hash, uint32_t fieldToken, bool* pbIsArray, bool) = 0;
        virtual void unk049() = 0;
        virtual void unk050() = 0;
        virtual void unk051() = 0;
        virtual bool GetSoundEventFieldElement(uint32_t hash, uint32_t fieldToken, const void** ppValue, int nIndex, bool) = 0;
    };

    class SoundOpSystem001 : public ISoundOpSystem, public ISoundEventManager {
    public:

    };

    class SoundOpGameSystem;

    class SoundSystem001 {
    public:
        virtual ~SoundSystem001() = delete;
        virtual void unk001() = 0;
        virtual void unk002() = 0;
        virtual void unk003() = 0;
        virtual void unk004() = 0;
        virtual void unk005() = 0;
        virtual void unk006() = 0;
        virtual void unk007() = 0;
        virtual void unk008() = 0;
        virtual void unk009() = 0;
        virtual void unk010() = 0;
        virtual void unk011() = 0;
        virtual void unk012() = 0;
        virtual void unk013() = 0;
        virtual void unk014() = 0;
        virtual void unk015() = 0;
        virtual void unk016() = 0;
        virtual void unk017() = 0;
        virtual void unk018() = 0;
        virtual void unk019() = 0;
        virtual void unk020() = 0;
        virtual void unk021() = 0;
        virtual void unk022() = 0;
        virtual void unk023() = 0;
        virtual void unk024() = 0;
        virtual void unk025() = 0;
        virtual void unk026() = 0;
        virtual void unk027() = 0;
        virtual void unk028() = 0;
        virtual void unk029() = 0;
        virtual void unk030() = 0;
        virtual void unk031() = 0;
        virtual void unk032() = 0;
        virtual void unk033() = 0;
        virtual void unk034() = 0;
        virtual void unk035() = 0;
        virtual void unk036() = 0;
        virtual void unk037() = 0;
        virtual void unk038() = 0;
        virtual void unk039() = 0;
        virtual void unk040() = 0;
        virtual void unk041() = 0;
        virtual void unk042() = 0;
        virtual void unk043() = 0;
        virtual void unk044() = 0;
        virtual void unk045() = 0;
        virtual void unk046() = 0;
        virtual void unk047() = 0;
        virtual void unk048() = 0;
        virtual void unk049() = 0;
        virtual void unk050() = 0;
        virtual void unk051() = 0;
        virtual void unk052() = 0;
        virtual void unk053() = 0;
        virtual void unk054() = 0;
        virtual uint64_t ApplyAudioParameterByHash(uint32_t nameHash) = 0;  // +0x1B8 (440)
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

#pragma pack(push, 4)
    struct SosHandle {
        std::uint32_t soundEventGuid;
        std::uint32_t seed;
        std::uint32_t recipientFilterType;
        std::uint64_t recipientFilterData; // 未按 8 对齐
    };
#pragma pack(pop)
    class CRecipientFilter;
}

class CS2Sound final :public CSModule<CS2Sound> {
    CS2::SoundSystem001** ppSoundSystem001 = nullptr;
    CS2::SoundOpSystem001** ppSoundOpSystem001 = nullptr;
    CS2::SoundOpGameSystem** ppSoundOpGameSystem = nullptr;

    using PlayEntitySound_t = void(*)(CS2::C_CSPlayerPawn* pSourcePawn, CS2::C_CSPlayerPawn* pListenerPawn, const char* soundName);
    PlayEntitySound_t pPlayEntitySound = nullptr;

    using StartSoundEventByName_t = CS2::SosHandle* (*) (CS2::SoundOpGameSystem*, CS2::SosHandle*,
        CS2::CRecipientFilter*, const char*, unsigned int, int16_t, double);
    StartSoundEventByName_t pStartSoundEventByName = nullptr;

    bool Init()override;
    void OnClient();
public:
    inline CS2::SoundSystem001* GetSoundSystem() { return *this->ppSoundSystem001; }
    inline CS2::SoundOpSystem001* GetSoundOpSystem() { return *this->ppSoundOpSystem001; }
    inline void PlayEntitySound(CS2::C_CSPlayerPawn* pSourcePawn, CS2::C_CSPlayerPawn* pListenerPawn, const char* soundName) {
        return this->pPlayEntitySound(pSourcePawn, pListenerPawn, soundName);
    }

    CS2::SosHandle* StartSoundEventByName(const char* pszSoundEventName, CS2::SosHandle* pOutHandle = nullptr,
        CS2::CRecipientFilter* pRecipientFilter = nullptr, unsigned int index = 0x7FFE,
        int16_t nPitch = -1, double unk = 0.0);
};