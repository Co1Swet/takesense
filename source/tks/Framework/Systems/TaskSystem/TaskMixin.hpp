#pragma once
#include <chrono>
#include <optional>
#include <tks/Framework/Core/Module/IModule.hpp>
#include <tks/Framework/Common/Task.hpp>

namespace tks {
    class TaskSystem;

    template<typename T>
    class TaskMixin {
    private:
        TaskSystem* pTaskSys = nullptr;
        T* This() { return static_cast<T*>(this); }
    public:
        TaskMixin() {
            This()->preInits.push_back([this]() {
                this->pTaskSys = This()->FindModule<TaskSystem>();
                return true;
                });
        }

        // sleepThreshold 可选：指定或更新目标 worker 的休眠阈值，缺省时保持原有配置
        void SendTask(std::string&& targetWorker, std::string&& name, std::function<bool()>&& Do,
            std::optional<std::chrono::nanoseconds> sleepThreshold = std::nullopt) {
            auto fullName = std::format("{}::{}", This()->GetName(), std::move(name));
            This()->LogInfo(std::format("向 {} 发送任务 {}", targetWorker, fullName));
            auto [msg, rp] = tks::Message::Create<tks::Task>("Task/Create"_hash,
                std::move(fullName), std::move(targetWorker), std::move(Do), std::move(sleepThreshold));
            This()->PublishAsync(std::move(msg));
        }
        void ImCreateTask(std::string&& targetWorker, std::string&& name, std::function<bool()>&& Do,
            std::optional<std::chrono::nanoseconds> sleepThreshold = std::nullopt) {
            auto fullName = std::format("{}::{}", This()->GetName(), std::move(name));
            tks::Task task(std::move(fullName), std::move(targetWorker), std::move(Do), std::move(sleepThreshold));
            this->pTaskSys->HandleAddTask(std::move(task));
        }
    };
}
