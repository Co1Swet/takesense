#pragma once
#include "AudioTypes.hpp"
#include <string_view>

namespace tks {
    class IAudioSourceSink {
    public:
        // 在数据源的采集线程上调用。实现必须线程安全、快速返回，且不得抛出异常。
        virtual void OnAudioChunk(TimedAudioChunk&& chunk) noexcept = 0;
    protected:
        // 接口只借用模块对象，不能通过接口指针析构模块，因此不提供虚析构函数。
        ~IAudioSourceSink() = default;
    };

    class IAudioSource {
    public:
        // 稳定标识，用于配置选择；实现者可返回与模块名一致的标识。
        virtual std::string_view GetSourceId() const noexcept = 0;
        virtual bool IsAvailable() const noexcept = 0;
        // 可用时返回空字符串；不可用时返回稳定的错误描述。
        virtual std::string_view GetNotAvailableReason() const noexcept = 0;

        // 开始向 sink 投递数据。失败时不得保留该 sink 引用。
        virtual bool Start(IAudioSourceSink& sink) = 0;
        // 同步停止；返回后不得再调用 OnAudioChunk，可重复调用。
        virtual void Stop() noexcept = 0;
    protected:
        // 非虚析构：IAudioSource 只用于借用和选择，模块生命周期仍由 ModuleManager 持有。
        ~IAudioSource() = default;
    };
}
