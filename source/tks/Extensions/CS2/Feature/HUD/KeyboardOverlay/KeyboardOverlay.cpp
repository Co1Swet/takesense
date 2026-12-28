#include "KeyboardOverlay.hpp"
#include <Support/UserCmdHeldProvider/UserCmdHeldProvider.hpp>
#include <Support/TimeController/TimeController.hpp>

namespace {
    constexpr std::uint64_t ButtonBit(int bit) {
        return 1ULL << bit;
    }

    constexpr std::uint64_t kInAttack = ButtonBit(0);
    constexpr std::uint64_t kInJump = ButtonBit(1);
    constexpr std::uint64_t kInDuck = ButtonBit(2);
    constexpr std::uint64_t kInForward = ButtonBit(3);
    constexpr std::uint64_t kInBack = ButtonBit(4);
    constexpr std::uint64_t kInUse = ButtonBit(5);
    constexpr std::uint64_t kInMoveLeft = ButtonBit(9);
    constexpr std::uint64_t kInMoveRight = ButtonBit(10);
    constexpr std::uint64_t kInAttack2 = ButtonBit(11);
    constexpr std::uint64_t kInReload = ButtonBit(13);
    constexpr std::uint64_t kInWalk = ButtonBit(16);
    constexpr std::uint64_t kInScore = ButtonBit(33);
    constexpr std::uint64_t kInInspect = ButtonBit(35);

    struct KeyDef {
        const char* label;
        float x;
        float y;
        float width;
        std::uint64_t bit;
    };

    // 按标准 QWERTY 键盘错位排列；未显示的普通键位保留为空隙。
    constexpr KeyDef kKeys[] = {
        { "TAB",   0.0f, 0.0f, 0.7f, kInScore },
        { "W",     1.5f, 0.0f, 1.0f, kInForward },
        { "E",     2.5f, 0.0f, 1.0f, kInUse },
        { "R",     3.5f, 0.0f, 1.0f, kInReload },

        { "A",     0.25f, 1.0f, 1.0f, kInMoveLeft },
        { "S",     1.25f, 1.0f, 1.0f, kInBack },
        { "D",     2.25f, 1.0f, 1.0f, kInMoveRight },
        { "F",     3.25f, 1.0f, 1.0f, kInInspect },

        { "SHIFT", 0.0f, 2.0f, 2.25f, kInWalk },

        { "CTRL",  0.0f, 3.0f, 1.5f, kInDuck },
        { "SPACE", 2.5f, 3.0f, 3.5f, kInJump },
    };

}

bool KeyboardOverlay::Init() {
    this->pHeldProvider = this->FindModule<UserCmdHeldProvider>();

    this->UIRegisterBackground(this->GetName(), [](auto&&...) {
        try {
            ins->Draw();
        }
        catch (const std::exception& e) {
            ins->LogWarning(std::format("绘制时捕获异常：{}", e.what()));
        }
        catch (...) {
            ins->LogWarning("绘制时捕获未知异常");
        }
        });

    this->UIRegisterCallback("UI.Vision", [](auto&&...) {
        ins->Menu();
        });

    return true;
}
void KeyboardOverlay::Menu() {
    if (!ImGui::CollapsingHeader("键盘/鼠标按键可视化"))return;
    
    tks::UI::Checkbox("启用", this->enabled);
    ImGui::SameLine();
    if (ImGui::Button("恢复默认外观")) {
        this->showMouse.store(true, std::memory_order_release);
        this->showKeyboardBackground.store(true, std::memory_order_release);
        this->scale.store(1.0f, std::memory_order_release);
        this->mouseScale.store(1.0f, std::memory_order_release);
        this->positionX.store(50.0f, std::memory_order_release);
        this->positionY.store(95.0f, std::memory_order_release);
        this->mousePositionMode.store(0, std::memory_order_release);
        this->mousePositionX.store(75.0f, std::memory_order_release);
        this->mousePositionY.store(50.0f, std::memory_order_release);
        this->opacity.store(0.95f, std::memory_order_release);
        this->mouseOpacity.store(0.95f, std::memory_order_release);
    }

    ImGui::SeparatorText("键盘");
    tks::UI::Checkbox("显示键盘底板", this->showKeyboardBackground);
    ImGui::TextUnformatted("位置比例（视口左上角为原点）");
    tks::UI::SliderFloat("水平位置", this->positionX, 0.0f, 100.0f, "%.0f%%");
    tks::UI::SliderFloat("垂直位置", this->positionY, 0.0f, 100.0f, "%.0f%%");
    tks::UI::SliderFloat("键盘缩放", this->scale, 0.1f, 2.5f);
    tks::UI::SliderFloat("键盘透明度", this->opacity, 0.1f, 1.0f);

    ImGui::SeparatorText("鼠标");

    tks::UI::Checkbox("显示鼠标按键", this->showMouse);
    int mousePositionMode = this->mousePositionMode.load(std::memory_order_acquire);
    static constexpr const char* kMousePositionModes[] = { "附着在键盘右侧", "独立位置" };
    if (ImGui::Combo("鼠标位置模式", &mousePositionMode,
        kMousePositionModes, IM_ARRAYSIZE(kMousePositionModes))) {
        this->mousePositionMode.store(mousePositionMode, std::memory_order_release);
    }
    tks::UI::SliderFloat("鼠标水平位置", this->mousePositionX, 0.0f, 100.0f, "%.0f%%");
    tks::UI::SliderFloat("鼠标垂直位置", this->mousePositionY, 0.0f, 100.0f, "%.0f%%");
    tks::UI::SliderFloat("鼠标缩放", this->mouseScale, 0.1f, 2.5f, "%.2fx");
    tks::UI::SliderFloat("鼠标透明度", this->mouseOpacity, 0.1f, 1.0f);
}

void KeyboardOverlay::Draw() {
    if (!this->enabled.load(std::memory_order_acquire))return;
    auto* pPawn = this->CS2Entitys->TryGetObservingPawn();
    if (!pPawn)return;
    
    auto uid = this->CS2Entitys->TryGetObservingSteam64UID();
    if (!uid)return;
    
    int controllerIndex = -1;
    if (!this->CS2Entitys->FindControllerBySteam64UID(*uid, &controllerIndex))return;
    const int slot = controllerIndex - 1;
    if (slot < 0) return;
    
    const int tick = this->CS2Time->GetDemoTick();
    const std::uint64_t held = this->pHeldProvider->GetHeld(slot, tick).value_or(0);

    const float s = std::clamp(this->scale.load(std::memory_order_acquire), 0.25f, 4.0f);
    const float mouseScale = std::clamp(
        this->mouseScale.load(std::memory_order_acquire), 0.25f, 4.0f);
    const float keyboardOpacity = std::clamp(
        this->opacity.load(std::memory_order_acquire), 0.05f, 1.0f);
    const float mouseOpacity = std::clamp(
        this->mouseOpacity.load(std::memory_order_acquire), 0.05f, 1.0f);
    const bool showMouse = this->showMouse.load(std::memory_order_acquire);
    const bool showKeyboardBackground =
        this->showKeyboardBackground.load(std::memory_order_acquire);

    const float keyUnit = 50.0f * s;
    const float keyHeight = 46.0f * s;
    const float gap = 6.0f * s;
    const float pitch = keyUnit + gap;
    const float padding = 10.0f * s;
    const float totalColumns = 6.0f;
    const float keysWidth = totalColumns * pitch - gap;
    const float keysHeight = 4.0f * pitch - gap;
    const float width = keysWidth + padding * 2.0f;
    const float height = keysHeight + padding * 2.0f;
    const float rounding = 6.0f * s;
    const float mouseRenderScale = 3.0f * mouseScale;
    const float mouseWidth = 48.0f * mouseRenderScale;
    const float mouseHeight = 84.0f * mouseRenderScale;
    const float mouseGap = 12.0f * s;
    const bool mouseAttached = this->mousePositionMode.load(std::memory_order_acquire) == 0;
    const bool attachedMouse = showMouse && mouseAttached;
    const float groupWidth = width + (attachedMouse ? mouseGap + mouseWidth : 0.0f);
    const float groupHeight = attachedMouse ? std::max(height, mouseHeight) : height;

    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const float positionX = std::clamp(
        this->positionX.load(std::memory_order_acquire), 0.0f, 100.0f) / 100.0f;
    const float positionY = std::clamp(
        this->positionY.load(std::memory_order_acquire), 0.0f, 100.0f) / 100.0f;
    const float availableX = std::max(viewport->Size.x - groupWidth, 0.0f);
    const float availableY = std::max(viewport->Size.y - groupHeight, 0.0f);
    const float groupX = viewport->Pos.x + availableX * positionX;
    const float groupY = viewport->Pos.y + availableY * positionY;
    const float x = groupX;
    const float y = groupY + (attachedMouse ? (groupHeight - height) * 0.5f : 0.0f);
    const float mousePositionX = std::clamp(
        this->mousePositionX.load(std::memory_order_acquire), 0.0f, 100.0f) / 100.0f;
    const float mousePositionY = std::clamp(
        this->mousePositionY.load(std::memory_order_acquire), 0.0f, 100.0f) / 100.0f;
    const float mouseX = attachedMouse
        ? x + width + mouseGap
        : viewport->Pos.x + std::max(viewport->Size.x - mouseWidth, 0.0f) * mousePositionX;
    const float mouseY = attachedMouse
        ? groupY + (groupHeight - mouseHeight) * 0.5f
        : viewport->Pos.y + std::max(viewport->Size.y - mouseHeight, 0.0f) * mousePositionY;

    const auto makeColor = [](float opacity, int r, int g, int b, float alpha) -> ImU32 {
        return IM_COL32(r, g, b, static_cast<int>(std::lround(
            std::clamp(alpha * opacity, 0.0f, 1.0f) * 255.0f)));
    };
    const auto keyColor = [&makeColor, keyboardOpacity](int r, int g, int b, float alpha) {
        return makeColor(keyboardOpacity, r, g, b, alpha);
    };
    const auto mouseColor = [&makeColor, mouseOpacity](int r, int g, int b, float alpha) {
        return makeColor(mouseOpacity, r, g, b, alpha);
    };

    ImDrawList* drawList = ImGui::GetBackgroundDrawList();
    if (showKeyboardBackground) {
        drawList->AddRectFilled(ImVec2(x, y), ImVec2(x + width, y + height),
            keyColor(12, 15, 22, 0.72f), rounding);
        drawList->AddRect(ImVec2(x, y), ImVec2(x + width, y + height),
            keyColor(120, 135, 155, 0.28f), rounding, 1.0f * s, 0);
    }

    ImFont* font = ImGui::GetFont();
    const ImU32 idleFill = keyColor(30, 35, 45, 0.90f);
    const ImU32 idleBorder = keyColor(95, 108, 125, 0.65f);
    const ImU32 downFill = keyColor(72, 161, 255, 0.98f);
    const ImU32 downBorder = keyColor(196, 226, 255, 0.92f);
    const ImU32 idleText = keyColor(210, 218, 230, 0.95f);
    const ImU32 downText = keyColor(8, 20, 38, 1.0f);

    for (const auto& key : kKeys) {
        const float keyX = x + padding + key.x * pitch;
        const float keyY = y + padding + key.y * pitch;
        const float keyWidth = key.width * pitch - gap;
        const ImVec2 p0(keyX, keyY);
        const ImVec2 p1(keyX + keyWidth, keyY + keyHeight);
        const bool down = (held & key.bit) != 0;

        drawList->AddRectFilled(p0, p1, down ? downFill : idleFill, rounding);
        drawList->AddRect(p0, p1, down ? downBorder : idleBorder, rounding, 1.25f * s, 0);

        float fontSize = 16.0f * s;
        ImVec2 textSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, key.label);
        const float maxTextWidth = std::max(keyWidth - 6.0f * s, 1.0f);
        if (textSize.x > maxTextWidth && textSize.x > 0.0f) {
            fontSize *= maxTextWidth / textSize.x;
            textSize = font->CalcTextSizeA(fontSize, FLT_MAX, 0.0f, key.label);
        }
        const ImVec2 textPos(keyX + (keyWidth - textSize.x) * 0.5f,
            keyY + (keyHeight - textSize.y) * 0.5f);
        drawList->AddText(font, fontSize, textPos, down ? downText : idleText, key.label);
    }

    if (showMouse) {
        const ImVec2 mouseMin(mouseX, mouseY);
        const ImVec2 mouseMax(mouseX + mouseWidth, mouseY + mouseHeight);
        const float mouseRounding = mouseWidth * 0.5f;
        const float buttonBottom = mouseY + mouseHeight * 0.52f;
        const float centerX = mouseX + mouseWidth * 0.5f;
        const bool leftDown = (held & kInAttack) != 0;
        const bool rightDown = (held & kInAttack2) != 0;

        drawList->AddRectFilled(mouseMin, mouseMax,
            mouseColor(12, 15, 22, 0.72f), mouseRounding);
        const auto drawButtonSurface = [&](bool left, bool down) {
            constexpr float kHalfPi = 1.57079632679f;
            drawList->PathClear();
            drawList->PathLineTo(ImVec2(centerX, mouseY));
            for (int i = 1; i <= 12; ++i) {
                const float t = static_cast<float>(i) / 12.0f;
                const float angle = left
                    ? -kHalfPi - t * kHalfPi
                    : -kHalfPi + t * kHalfPi;
                drawList->PathLineTo(ImVec2(
                    centerX + std::cos(angle) * mouseRounding,
                    mouseY + mouseRounding + std::sin(angle) * mouseRounding));
            }
            drawList->PathLineTo(ImVec2(left ? mouseX : mouseX + mouseWidth, buttonBottom));
            drawList->PathLineTo(ImVec2(centerX, buttonBottom));
            drawList->PathFillConvex(down
                ? mouseColor(72, 161, 255, 0.98f)
                : mouseColor(12, 15, 22, 0.72f));
        };
        drawButtonSurface(true, leftDown);
        drawButtonSurface(false, rightDown);
        drawList->AddLine(ImVec2(centerX, mouseY),
            ImVec2(centerX, buttonBottom),
            mouseColor(95, 108, 125, 0.65f), 1.0f * mouseRenderScale);
        drawList->AddLine(ImVec2(mouseX, buttonBottom),
            ImVec2(mouseX + mouseWidth, buttonBottom),
            mouseColor(95, 108, 125, 0.65f), 1.0f * mouseRenderScale);

        const float wheelWidth = 4.0f * mouseRenderScale;
        const float wheelHeight = 10.0f * mouseRenderScale;
        const ImVec2 wheelMin(centerX - wheelWidth * 0.5f, mouseY + mouseHeight * 0.25f);
        const ImVec2 wheelMax(wheelMin.x + wheelWidth, wheelMin.y + wheelHeight);
        drawList->AddRectFilled(wheelMin, wheelMax,
            mouseColor(210, 218, 230, 0.95f), wheelWidth * 0.5f);
        drawList->AddRect(mouseMin, mouseMax,
            mouseColor(95, 108, 125, 0.65f), mouseRounding, 1.25f * mouseRenderScale);
    }
}