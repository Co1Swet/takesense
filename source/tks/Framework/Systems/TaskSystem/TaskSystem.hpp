#pragma once
#include <atomic>
#include <chrono>
#include <tks/Framework/Core/Module/Module.hpp>
#include <tks/Framework/Common/Task.hpp>
#include <tks/ThirdParty/queue/concurrentqueue.h>

namespace tks {
    inline constexpr auto kDefaultWorkerSleepThreshold = std::chrono::milliseconds(20);

    class TaskSystem final :public Module<TaskSystem> {
    public:
        class Worker {
            std::vector<Task> tasks{};
            // 用于可中断等待的对象
            std::mutex dummyMutex{};
            std::condition_variable_any cv{};
        public:
            std::jthread t{};
            moodycamel::ConcurrentQueue<Task>queue{};
            std::string name{};
            // 每轮处理完任务后，至少补足到该时长再开始下一轮；零值表示不休眠
            std::atomic<std::chrono::nanoseconds> sleepThreshold{ kDefaultWorkerSleepThreshold };
        private:
            void OnLoop(std::stop_token stoken);
        public:
            void Start();
        };
    private:
        MessageManager* pMessageManager = nullptr;
        std::unordered_map<std::string, std::unique_ptr<Worker>>workers{};
        bool Init()override;
        bool Deinit()override;
        void ProcessMsg(tks::Message& msg)override;
    public:
        void HandleAddTask(tks::Task&& msg);
    };
}
