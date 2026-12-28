#include "UserCmdHeldProvider.hpp"
#include <stdexcept>

bool UserCmdHeldProvider::Init() {
    this->SubscribeSync("Hook/LoadLibraryExW/client.dll", [](tks::Message&) {
        try {
            ins->OnClient();
        }
        catch (const std::exception& e) {
            ins->LogError(std::format("解析 usercmd cache 失败：{}", e.what()));
        }
        });

    return true;
}

void UserCmdHeldProvider::OnClient() {
    const auto target = ins->CS2->client.GetTextRegion()
        .FindRegion(CS2::Signatures::Keyboard::Pos_UserCmdCacheArray)
        .TryGetMovRipTarget();
    if (!target) {
        throw std::runtime_error("无法解析 usercmd cache 全局指针地址");
    }

    this->cacheArrayGlobal = reinterpret_cast<std::uintptr_t>(target);
}

std::optional<std::uint64_t> UserCmdHeldProvider::GetHeld(int slot, int tick) noexcept {
    try {
        return this->ReadHeld(slot, tick);
    }
    catch (...) {
        return std::nullopt;
    }
}

std::optional<std::uint64_t> UserCmdHeldProvider::ReadHeld(int slot, int tick) {
    if (slot < 0 || slot >= kMaxSlots || tick < 0) return std::nullopt;

    const auto& global = this->cacheArrayGlobal;
    
    const auto cacheArray = tks::MRead<std::uintptr_t>(global);
    if (cacheArray == 0)return std::nullopt;
    
    const auto cache = tks::MRead<std::uintptr_t>(
        cacheArray + static_cast<std::uintptr_t>(slot) * sizeof(std::uintptr_t));
    if (cache == 0) return std::nullopt;
    
    // cache+0x5910 在 handler 完成解码、写入 CUserCmd 后才会更新。
    // 用它作为“已完整写入”的门槛，再回扫最近的 150 条 command。
    const auto lastCommand = tks::MRead<std::uint32_t>(cache + kCacheCommandSequence);
    if (lastCommand == 0) return std::nullopt;
    
    bool alignedFound = false;
    std::int32_t bestTick = -1;
    std::uint64_t bestHeld = 0;
    bool latestFound = false;
    std::uint64_t latestHeld = 0;
    bool maxCommandFound = false;
    std::uint32_t maxCommand = 0;
    std::uint64_t maxCommandHeld = 0;
    std::uint32_t matched = 0;
    std::uint32_t positiveTicks = 0;
    std::uint32_t alignedTicks = 0;
    std::int32_t minTick = 0;
    std::int32_t maxTick = 0;
    for (std::uint32_t index = 0; index < kCacheCommandCount; ++index) {
        const auto userCmd = cache + static_cast<std::uintptr_t>(index) * kUserCmdSize;

        const auto commandBefore = tks::MRead<std::uint32_t>(userCmd + kUserCmdCommandNumber);
        if (commandBefore == 0) {
            continue;
        }
        // 只接受 cache 当前 sequence 往前 150 条以内的 command，过滤掉
        // 同 slot 上一场 Demo / 上一个玩家遗留下来的旧条目。
        if (commandBefore > lastCommand ||
            lastCommand - commandBefore >= kCacheCommandCount) {
            continue;
        }

        const auto sampleTick = tks::MRead<std::int32_t>(userCmd + kUserCmdServerTick);
        const auto held = tks::MRead<std::uint64_t>(userCmd + kUserCmdButtons);
        if ((held & ~kKnownButtonMask) != 0) {
            continue;
        }

        // 极短的重叠窗口内可能正好被同一 slot 的后续 command 覆盖；
        // 再读一次 command number，不一致就丢弃这一条。
        const auto commandAfter = tks::MRead<std::uint32_t>(userCmd + kUserCmdCommandNumber);
        if (commandAfter != commandBefore) {
            continue;
        }

        ++matched;
        if (commandBefore == lastCommand) {
            latestFound = true;
            latestHeld = held;
        }
        if (!maxCommandFound || commandBefore > maxCommand) {
            maxCommandFound = true;
            maxCommand = commandBefore;
            maxCommandHeld = held;
        }

        if (sampleTick > 0) {
            ++positiveTicks;
            if (minTick == 0 || sampleTick < minTick) {
                minTick = sampleTick;
            }
            if (sampleTick > maxTick) {
                maxTick = sampleTick;
            }
            if (sampleTick <= tick) {
                ++alignedTicks;
                if (!alignedFound || sampleTick > bestTick) {
                    bestTick = sampleTick;
                    bestHeld = held;
                    alignedFound = true;
                }
            }
        }
    }

    if (!alignedFound) {
        // 缓存里没有与当前 Demo tick 单调对齐的样本时，退回最新一条
        // 已解码的 command。这里仍保留 tick 对齐优先，只是为了尽量降低显示延迟。
        if (latestFound) {
            return latestHeld;
        }
        if (maxCommandFound) {
            return maxCommandHeld;
        }
        return std::nullopt;
    }
    if (tick - bestTick > kStaleTicks) {
        return std::uint64_t{ 0 };
    }
    return bestHeld;
}