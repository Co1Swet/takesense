#pragma once
#include <tks/Framework/Core/Module/Module.hpp>
#include <tks/ThirdParty/queue/concurrentqueue.h>

namespace tks {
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