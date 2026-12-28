#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <array>
#include <string>

namespace flicksight {

inline constexpr float kMinSize = 0.5f, kMaxSize = 200.0f;
inline constexpr float kMinThickness = 0.1f, kMaxThickness = 20.0f;
inline constexpr float kMinGap = 0.0f, kMaxGap = 100.0f;
inline constexpr float kMinOutlineThickness = 0.1f, kMaxOutlineThickness = 20.0f;
inline constexpr float kMinOffset = -2000.0f, kMaxOffset = 2000.0f;

inline int PxToTb(float px) { return static_cast<int>(px * 10.0f + 0.5f); }

enum HotkeyAction : size_t {
    HotkeyToggleCrosshair = 0,
    HotkeyTogglePanel,
    HotkeyCenterCrosshair,
    HotkeyActionCount
};

struct HotkeyBinding {
    int vk = 0;
    int modifiers = 0;
};

struct Settings {
    int preset = 0;
    Gdiplus::Color color{0, 255, 255, 255};
    float size = 3.0f;
    float thickness = 1.0f;
    float gap = 1.0f;
    int opacity = 100;
    bool outline = true;
    float outlineThickness = 1.2f;
    Gdiplus::Color outlineColor{255, 0, 0, 0};
    float offsetX = 0.0f, offsetY = 0.0f;
    std::wstring pngPath;
    bool holdHide = false;
    int holdHideKey = VK_RBUTTON;
    int holdHideDelayMs = 150;
    bool appBind = false;
    std::wstring appTarget;
    bool winStart = false;
    std::array<HotkeyBinding, HotkeyActionCount> hotkeys{};

    Settings();

    void Reset();
    void ClampAll();
};

} // namespace flicksight
