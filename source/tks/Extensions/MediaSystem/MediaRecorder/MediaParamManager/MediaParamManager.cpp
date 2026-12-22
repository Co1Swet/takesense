#include "MediaParamManager.hpp"
#include <tks/Framework/Base/UI/UI.hpp>
#include <tks/Framework/Systems/GlobalVars/GlobalVars.hpp>
#include <cmath>
#include <limits>

void MediaParamManager::Menu() {
    if (ImGui::CollapsingHeader("全局参数")) {
        tks::UI::SliderInt("宽度(0=原生)", this->width, 0, 20000);
        tks::UI::SliderInt("高度(0=原生)", this->height, 0, 10000);
        tks::UI::SliderInt("捕获帧率", this->targetFPS, 0, 10000);
        tks::UI::SliderFloat("码率密度 (bppf)", this->bppf, 0.001f, 30.0f, "%.4g",
            ImGuiSliderFlags_Logarithmic | ImGuiSliderFlags_NoRoundToFormat);

        ImGui::TextUnformatted("bppf = bits/pixel/frame；1080p60 时 0.161 ≈ 20 Mbps");
        ImGui::TextUnformatted("帧率不限时，码率估算按 60 fps");
        ImGui::TextUnformatted("CQP 模式不使用目标码率");
        if (const auto bitrate = this->CalculateVideoBitrate()) {
            ImGui::Text("预估目标码率：%.2f Mbps", static_cast<double>(*bitrate) / 1'000'000.0);
        }
        else {
            ImGui::TextDisabled("无法估算码率：请检查分辨率和 bppf");
        }
        tks::UI::SliderInt("关键帧间隔", this->gopSize, 0, 120);
        if (this->gopSize < 0) this->gopSize = 0;
        tks::UI::SliderInt("B 帧数", this->maxBFrames, 0, 10);
        if (this->maxBFrames < 0) this->maxBFrames = 0;
    }
}

bool MediaParamManager::Init() {
    this->UIRegisterCallback("UI.MediaSys", [](auto&&...) {ins->Menu();});

    return true;
}

std::optional<int64_t> MediaParamManager::CalculateVideoBitrate() const {
    if (!this->pGlobalVars) {
        return std::nullopt;
    }

    const int configuredWidth = this->width.load(std::memory_order_acquire);
    const int configuredHeight = this->height.load(std::memory_order_acquire);
    const int width = configuredWidth > 0 ? configuredWidth :
        this->pGlobalVars->renderX.load(std::memory_order_acquire);
    const int height = configuredHeight > 0 ? configuredHeight :
        this->pGlobalVars->renderY.load(std::memory_order_acquire);
    if (width <= 0 || height <= 0) {
        return std::nullopt;
    }

    const float bppf = this->bppf.load(std::memory_order_acquire);
    if (!std::isfinite(bppf) || bppf <= 0.0f) {
        return std::nullopt;
    }

    const int fps = this->targetFPS.load(std::memory_order_acquire);
    const int effectiveFps = fps > 0 ? fps : 60;
    const long double bitrate = static_cast<long double>(width) * height * effectiveFps * bppf;
    const long double roundedBitrate = std::round(bitrate);
    if (!std::isfinite(roundedBitrate) || roundedBitrate < 1.0L ||
        roundedBitrate >= static_cast<long double>(std::numeric_limits<int64_t>::max())) {
        return std::nullopt;
    }

    return static_cast<int64_t>(roundedBitrate);
}
