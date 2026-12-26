#include "Settings.h"

#include <algorithm>

namespace flicksight {

void Settings::Reset() {
    preset = 0;
    color = Gdiplus::Color(0, 255, 255, 255);
    size = 3.0f;
    thickness = 1.0f;
    gap = 1.0f;
    opacity = 100;
    outline = true;
    outlineThickness = 1.2f;
    outlineColor = Gdiplus::Color(0, 0, 0, 0);
    offsetX = 0.0f;
    offsetY = 0.0f;
    pngPath.clear();
    holdHide = true;
    holdHideKey = VK_RBUTTON;
    holdHideDelayMs = 150;
    appBind = false;
    appTarget.clear();
    winStart = false;
}

void Settings::ClampAll() {
    preset = std::clamp(preset, 0, 5);
    size = std::clamp(size, kMinSize, kMaxSize);
    thickness = std::clamp(thickness, kMinThickness, kMaxThickness);
    gap = std::clamp(gap, kMinGap, kMaxGap);
    opacity = std::clamp(opacity, 0, 100);
    outlineThickness = std::clamp(outlineThickness, kMinOutlineThickness, kMaxOutlineThickness);
    offsetX = std::clamp(offsetX, kMinOffset, kMaxOffset);
    offsetY = std::clamp(offsetY, kMinOffset, kMaxOffset);
    if (holdHideKey < 1 || holdHideKey > 254) holdHideKey = VK_RBUTTON;
    holdHideDelayMs = std::clamp(holdHideDelayMs, 0, 2000);
    // храним только базовое имя: отрезаем всё до последнего '\' или '/'
    if (const auto p = appTarget.find_last_of(L"\\/"); p != std::wstring::npos)
        appTarget = appTarget.substr(p + 1);
}

} // namespace flicksight
