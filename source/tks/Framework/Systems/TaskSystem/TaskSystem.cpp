#include "TaskSystem.hpp"
#include <tks/Framework/Base/CharUtility/CharUtility.hpp>
#include <tks/Framework/Core/Core.hpp>
#include <tks/Framework/Core/ModuleManager/ModuleManager.hpp>
#include <tks/Framework/Systems/Systems.hpp>
#include <Windows.h>

namespace {
    std::string FormatSleepThreshold(std::chrono::nanoseconds threshold) {
        return std::format("{:.3f} ms", std::chrono::duration<double, std::milli>(threshold).count());
    }
}

void tks::TaskSystem::Worker::Start() {
    this->t = std::jthread([this](std::stop_token stoken) {
        if (this->name.empty())ErrorTerminate("不能创建空名称工作者");
        auto fullName = "TKS_" + this->name;
        const auto threadName = tks::CharUtility::U8ToW(fullName);
        if (threadName.empty()) {
            ins->LogError("名称向UTF-16转换失败！");
        }
        else if (FAILED(SetThreadDescription(GetCurrentThread(), threadName.c_str()))) {
            ins->LogError("SetThreadDescription失败！");
        }
        else {
            ins->LogSucc(std::format("{}已经启动", fullName));
        }

        auto cycle = [&]() {
            while (!stoken.stop_requested()) {
                this->OnLoop(stoken);
            }};
#ifndef _DEBUG
        try {
            cycle();
        }
        catch (const std::exception& e) {
            tks::ErrorTerminate(std::format("线程 {} 抛出了未经捕获的异常：{}",
                this->name, e.what()));
        }
#else
        cycle();
#endif
        });
}

void tks::TaskSystem::Worker::OnLoop(std::stop_token stoken) {
    auto cycleStart = std::chrono::steady_clock::now();
    // 尽量清空并发队列，收集任务
    tks::Task task;
    while (queue.try_dequeue(task)) {
        this->tasks.push_back(std::move(task));
    }
    for (auto it = this->tasks.begin();it != this->tasks.end();) {
        auto keep = it->Do();
        if (keep)++it;
        else it = this->tasks.erase(it);
    }
    // 限速：若本轮耗时不足工作者的休眠阈值，则休眠剩余时间
    const auto sleepThreshold = this->sleepThreshold.load(std::memory_order_relaxed);
    auto elapsed = std::chrono::steady_clock::now() - cycleStart;
    if (elapsed < sleepThreshold) {
        auto remaining = sleepThreshold - elapsed;
        std::unique_lock lock(this->dummyMutex);
        // 等待剩余时间，但能被 stop_token 提前唤醒
        this->cv.wait_for(lock, stoken, remaining, [] { return false; });
    }
    // 如果 stop_token 被触发，wait_for 会提前返回，外层 while 检查后退出
}

bool tks::TaskSystem::Init() {
    (*this)
        .SubscribeAsync("Task/Create");

    this->pMessageManager = this->FindModule<MessageManager>();

    this->ImCreateTask("TKSMain", "Update", []() {
        ins->Update();
        return true;
        });

    this->ImCreateTask("Messaging", "CreateFor->MessageManager::HandleDispatch", []() {
        ins->pMessageManager->dispatchEnable.store(true, std::memory_order_release);
        if (ins->pMessageManager->HandleDispatch())return true;
        ins->pMessageManager->LogWarning("消息派发终止！");
        return false;
        });

    return true;
}

void tks::TaskSystem::ProcessMsg(tks::Message* msg) {
    switch (msg->type) {
    case "Task/Create"_hash: {
        auto task = std::move(*msg->asp.get<tks::Task>());
        this->HandleAddTask(std::move(task));
        break;
    }
    default: {
        break;
    }
    }
}

void tks::TaskSystem::HandleAddTask(tks::Task&& task) {
    std::optional<std::chrono::nanoseconds> requestedThreshold;
    if (task.sleepThreshold) {
        if (*task.sleepThreshold < std::chrono::nanoseconds::zero()) {
            this->LogWarning(std::format("工作者 {} 的休眠阈值不能为负，已忽略：{}",
                task.targetWorker, FormatSleepThreshold(*task.sleepThreshold)));
        }
        else {
            requestedThreshold = task.sleepThreshold;
        }
    }

    auto it = this->workers.find(task.targetWorker);
    if (it == this->workers.end()) {
        this->workers[task.targetWorker] = std::make_unique<tks::TaskSystem::Worker>();
        this->workers[task.targetWorker]->name = task.targetWorker;
        if (requestedThreshold) {
            this->workers[task.targetWorker]->sleepThreshold.store(
                *requestedThreshold, std::memory_order_relaxed);
        }
        this->workers[task.targetWorker]->Start();
        this->LogSucc(std::format("成功创建工作者：{}，休眠阈值：{}",
            task.targetWorker,
            FormatSleepThreshold(this->workers[task.targetWorker]->sleepThreshold.load(std::memory_order_relaxed))));
    }
    else if (requestedThreshold) {
        const auto oldThreshold = it->second->sleepThreshold.exchange(
            *requestedThreshold, std::memory_order_relaxed);
        if (oldThreshold != *requestedThreshold) {
            this->LogInfo(std::format("工作者 {} 的休眠阈值已调整：{} -> {}",
                task.targetWorker, FormatSleepThreshold(oldThreshold), FormatSleepThreshold(*requestedThreshold)));
        }
    }
    this->LogSucc(std::format("成功将任务：{} 添加进入工作者：{}", task.name, task.targetWorker));
    this->workers[task.targetWorker]->queue.enqueue(std::move(task));
}

bool tks::TaskSystem::Deinit() {
    for (auto& [name, worker] : this->workers) {
        if (name == "Messaging")continue;
        worker->t.request_stop();
    }
    for (auto& [name, worker] : this->workers) {
        if (name == "Messaging")continue;
        worker->t.join();
        worker.reset();
    }
    auto worker = std::move(this->workers["Messaging"]);
    this->pMessageManager->dispatchEnable.store(false, std::memory_order_release);
    worker->t.request_stop();
    worker->t.join();
    return true;
}
