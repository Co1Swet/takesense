#pragma once
#include <Intro/CSModuleBase.hpp>

class UserCmdHeldProvider final : public CSModule<UserCmdHeldProvider> {
    static constexpr int kMaxSlots = 64;
    static constexpr int kStaleTicks = 64;
    static constexpr std::uint64_t kKnownButtonMask = (1ULL << 40) - 1;

    // usercmd cache 布局（每个 player slot 一份）：
    // 150 个 CUserCmd，每个 0x98 字节，从 cache+0 开始；
    // cache+0x5910 为最近一次解码的 command number。
    static constexpr std::uint32_t kCacheCommandCount = 150;
    static constexpr std::uintptr_t kCacheCommandSequence = 0x5910;
    static constexpr std::uintptr_t kUserCmdSize = 0x98;
    static constexpr std::uintptr_t kUserCmdCommandNumber = 0x08;
    static constexpr std::uintptr_t kUserCmdButtons = 0x60;
    static constexpr std::uintptr_t kUserCmdServerTick = 0x88;

    uintptr_t cacheArrayGlobal{};

    bool Init() override;
    void OnClient();
    std::optional<std::uint64_t> ReadHeld(int slot, int tick);
public:
    std::optional<std::uint64_t> GetHeld(int slot, int tick) noexcept;
};