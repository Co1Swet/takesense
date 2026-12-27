#pragma once
#include <chrono>
#include <optional>
#include <string>
#include <functional>

namespace tks {
    class Task {
    public:
        Task() = default;
        Task(std::string&& name, std::string&& targetWorker, std::function<bool()>&& Do,
            std::optional<std::chrono::nanoseconds> sleepThreshold = std::nullopt) :
            targetWorker(std::move(targetWorker)), name(std::move(name)), Do(std::move(Do)),
            sleepThreshold(std::move(sleepThreshold)) {};

        std::string targetWorker;
        std::string name;
        std::function<bool()>Do;
        // 目标 worker 每轮至少持续到该时长，提前完成则补睡剩余时间；为空表示不修改现有配置
        std::optional<std::chrono::nanoseconds> sleepThreshold{};
    };
}
