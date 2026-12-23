#pragma once
#include <Intro/CSModuleBase.hpp>
#include <Intro/HookGameEvents/HookGameEvents.hpp>

namespace CS2::Msg {
    struct ParamRep {
        uint64_t   header{};     // P+0，handler 不读
        CS2::CUtlString* items[5]{};   // P+8 起
    };
    static_assert(offsetof(ParamRep, items) == 8, "items @ P+8");

    struct ParamContainer {
        uint64_t  unk0{};    // +0x00 不读
        uint64_t  count{};   // +0x08
        ParamRep* rep{};     // +0x10
    };
    static_assert(sizeof(ParamContainer) == 24, "container must be 24B");
    static_assert(offsetof(ParamContainer, count) == 8, "count @ +8");
    static_assert(offsetof(ParamContainer, rep) == 0x10, "rep @ +0x10");

    struct TextMsgArgs {
        uint8_t        pad[0x48]{};
        ParamContainer params{};      // +0x48
        int32_t        dest = 3;        // +0x60
        uint8_t        tail[0x20]{};  // 保险区，防相邻越界
    };
    static_assert(offsetof(TextMsgArgs, params) == 0x48, "params @ a2+0x48");
    static_assert(offsetof(TextMsgArgs, dest) == 0x60, "dest   @ a2+0x60");

    struct ChatMsg {
        TextMsgArgs a{};
        ParamRep rep{};
        CS2::CUtlString elems[5]{};
        char* owned[5]{};

        ChatMsg(const char* token) {
            this->SetParam(0, token);
            for (int i = 0; i < 5; ++i) {
                this->rep.items[i] = &this->elems[i];
            }
            this->a.params.rep = &this->rep;
        }
        ChatMsg(const ChatMsg&) = delete;
        ChatMsg& operator=(const ChatMsg&) = delete;

        inline void SetParam(int i, const char* text) {
            auto sv = std::string_view(text);
            if (this->elems[i].Empty())++this->a.params.count;
            this->elems[i].Assign(sv.data(), sv.length());
        }
    };
}
namespace CS2 {
    enum class RoundEndReason : int32_t {
        RoundEnd_TargetBombed = 1,   // C4 爆炸
        RoundEnd_BombDefused = 7,   // 拆弹
        RoundEnd_CTWin = 8,   // T 全灭，CT 胜 (t_killed)
        RoundEnd_TerroristWin = 9,   // CT 全灭，T 胜 (ct_killed)
        RoundEnd_TargetSaved = 12,  // 时间到未下包
    };
}

class RewardFix final :public CSModule<RewardFix> {
    using Func_EmitChatMsgParams_t = void(*)(void* pHudChatDelegate, CS2::Msg::ChatMsg* a2);
    Func_EmitChatMsgParams_t pFunc_EmitChatMsgParams = nullptr;

    TKSReflBool(enable, true);

    void Menu();
    bool Init()override;
    void OnPlayerDeath(CS2::CGameEvent* pEvent);
    void OnRoundEnd(CS2::CGameEvent* pEvent);

    void Emit(const char* key, int cash);
    std::optional<int> GetLoseCash(CS2::ui8TeamNum team);
    void CT(CS2::RoundEndReason reason);
    void T(CS2::RoundEndReason reason, bool alive);

    void OnRoundStart(CS2::CGameEvent* pEvent);
};