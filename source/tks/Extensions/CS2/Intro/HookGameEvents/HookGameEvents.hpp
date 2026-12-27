#pragma once
#include <Intro/CSModuleBase.hpp>
#include <CS2Math/MurmurHash.hpp>

namespace CS2 {
    struct CKV3MemberName {
        uint32_t hash = 0;
        int index = -1;
        const char* str = nullptr;

        CKV3MemberName() = default;
        consteval CKV3MemberName(const char* key) {
            this->hash = CS2::WrapHash(std::string_view(key));
            this->index = -1;
            this->str = nullptr;
        }
    };

    class CGameEvent {
        CGameEvent() = delete;
        virtual ~CGameEvent() = 0;
    public:
        virtual const char* GetEventName() = 0;
        virtual int GetID() = 0;
        virtual void unk003() = 0;
        virtual void unk004() = 0;
        virtual void unk005() = 0;
        virtual bool GetBool(const CKV3MemberName&) = 0;
        virtual int GetInt(const CKV3MemberName&) = 0;
        virtual uint64_t GetUint64(const CKV3MemberName&) = 0;
        virtual float GetFloat(const CKV3MemberName&) = 0;
        virtual const char* GetString(const CKV3MemberName&) = 0;
        virtual void unk011() = 0;
        virtual void unk012() = 0;
        virtual void unk013() = 0;
        virtual void unk014() = 0;
        virtual void unk015() = 0;

        virtual CS2::CCSPlayerController* GetPlayerController(const CKV3MemberName& key) = 0;
        virtual CS2::C_CSPlayerPawn* GetPlayerPawn(const CKV3MemberName& key) = 0;
    };

    namespace GameEventKey {
        inline constexpr std::string_view kKeyNames[] = {
            "attacker",
            "userid",
            "assister",
            "assistedflash",
            "weapon",
            "headshot",
            "penetrated",
            "noscope",
            "thrusmoke",
            "attackerblind",
            "attackerinair",
            "weapon_itemid",
            "weapon_fauxitemid",
            "reason",
            "hitgroup",
            "health",
            "dmg_health",
            "x",
            "y",
            "z"
        };

        alignas(64) inline constexpr auto kKeys =
            []<std::size_t... Indices>(std::index_sequence<Indices...>) {
                return std::array<CS2::CKV3MemberName, sizeof...(Indices)>{
                    CS2::CKV3MemberName(kKeyNames[Indices].data())...
                };
            }(std::make_index_sequence<sizeof(kKeyNames) / sizeof(kKeyNames[0])>{});

        inline constexpr const CS2::CKV3MemberName& attacker = kKeys[0];
        inline constexpr const CS2::CKV3MemberName& userid = kKeys[1];
        inline constexpr const CS2::CKV3MemberName& assister = kKeys[2];
        inline constexpr const CS2::CKV3MemberName& assistedflash = kKeys[3];
        inline constexpr const CS2::CKV3MemberName& weapon = kKeys[4];
        inline constexpr const CS2::CKV3MemberName& headshot = kKeys[5];
        inline constexpr const CS2::CKV3MemberName& penetrated = kKeys[6];
        inline constexpr const CS2::CKV3MemberName& noscope = kKeys[7];
        inline constexpr const CS2::CKV3MemberName& thrusmoke = kKeys[8];
        inline constexpr const CS2::CKV3MemberName& attackerblind = kKeys[9];
        inline constexpr const CS2::CKV3MemberName& attackerinair = kKeys[10];
        inline constexpr const CS2::CKV3MemberName& weapon_itemid = kKeys[11];
        inline constexpr const CS2::CKV3MemberName& weapon_fauxitemid = kKeys[12];
        inline constexpr const CS2::CKV3MemberName& reason = kKeys[13];
        inline constexpr const CS2::CKV3MemberName& hitgroup = kKeys[14];
        inline constexpr const CS2::CKV3MemberName& health = kKeys[15];
        inline constexpr const CS2::CKV3MemberName& dmg_health = kKeys[16];
        inline constexpr const CS2::CKV3MemberName& x = kKeys[17];
        inline constexpr const CS2::CKV3MemberName& y = kKeys[18];
        inline constexpr const CS2::CKV3MemberName& z = kKeys[19];
    }
}

class HookGameEvents final :public CSModule<HookGameEvents> {
    std::unique_ptr<tks::Hook> hkPos_FireEventsClientSide_AcquiredLock = nullptr;
    std::unique_ptr<tks::Hook> hkPos_FireEventsClientSide_BeforeNormalRelease = nullptr;
    
    bool Init()override;

    tks::Hook::Then OnPre(CS2::CGameEvent* event);
    tks::Hook::Then OnPost(CS2::CGameEvent* event);
};