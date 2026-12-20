#pragma once
#include <tks/Framework/Base/UI/UI.hpp>

template<typename T>
class CSConMixin {
    T* This() { return static_cast<T*>(this); }
    const T* This() const { return static_cast<const T*>(this); }
protected:
    template<tks::FixedString name>
    auto ConvarSliderInt(const std::string& UIName, const int& min, const int& max) {
        static const auto* pVar = This()->CS2Con->GetCVarByName(name)->template GetPtr<int>();
        auto value = *pVar;
        auto change = ImGui::SliderInt(UIName.c_str(), &value, min, max);
        if (change) This()->AsyncCommandNoReport(std::format("{} {}", name.view(), value));
        return change;
    }
    template<tks::FixedString name>
    auto ConvarSliderFloat(const std::string& UIName, const float& min, const float& max) {
        static const auto* pVar = This()->CS2Con->GetCVarByName(name)->template GetPtr<float>();
        auto value = *pVar;
        auto change = ImGui::SliderFloat(UIName.c_str(), &value, min, max);
        if (change) This()->AsyncCommandNoReport(std::format("{} {}", name.view(), value));
        return change;
    }
    template<tks::FixedString name>
    auto ConvarCheckbox(const std::string& UIName) {
        static const auto* pVar = This()->CS2Con->GetCVarByName(name)->template GetPtr<bool>();
        auto value = *pVar;
        auto change = ImGui::Checkbox(UIName.c_str(), &value);
        if (change) This()->AsyncCommandNoReport(std::format("{} {:d}", name.view(), value));
        return change;
    }

    void AsyncCommand(std::string&& cmd)const {
        This()->LogInfo(std::format("推入TKS缓冲队列：{}", cmd));
        This()->CS2Con->bufferGameCmds.enqueue(std::move(cmd));
    }
    void AsyncCommandNoReport(std::string&& cmd)const {
        This()->CS2Con->bufferGameCmds.enqueue(std::move(cmd));
    }
};