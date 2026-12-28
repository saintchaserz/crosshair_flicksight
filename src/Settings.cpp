#include "Settings.h"
#include "CrosshairPresetCatalog.h"
#include "HotkeyCatalog.h"
#include <algorithm>
#include <cmath>

namespace flicksight {

Settings::Settings() {
    const auto* descriptors = GetHotkeyDescriptors();
    for (size_t i = 0; i < HotkeyDescriptorCount(); ++i) {
        const auto& descriptor = descriptors[i];
        hotkeys[descriptor.action] = {descriptor.defaultVk, descriptor.defaultModifiers};
    }
}

void Settings::Reset() {
    const Settings defaults;
    *this = defaults;
}

void Settings::ClampAll() {
    const auto finiteOr = [](float value, float fallback) {
        return std::isfinite(value) ? value : fallback;
    };
    if (!FindCrosshairPreset(preset)) preset = 0;
    size = std::clamp(finiteOr(size, 3.0f), kMinSize, kMaxSize);
    thickness = std::clamp(finiteOr(thickness, 1.0f), kMinThickness, kMaxThickness);
    gap = std::clamp(finiteOr(gap, 1.0f), kMinGap, kMaxGap);
    outlineThickness = std::clamp(finiteOr(outlineThickness, 1.2f), kMinOutlineThickness, kMaxOutlineThickness);
    offsetX = std::clamp(finiteOr(offsetX, 0.0f), kMinOffset, kMaxOffset);
    offsetY = std::clamp(finiteOr(offsetY, 0.0f), kMinOffset, kMaxOffset);
    opacity = std::clamp(opacity, 0, 100);
    if (holdHideKey < 1 || holdHideKey > 254) holdHideKey = VK_RBUTTON;
    holdHideDelayMs = std::clamp(holdHideDelayMs, 0, 2000);

    const Settings defaults;
    for (size_t i = 0; i < HotkeyActionCount; ++i) {
        auto& hotkey = hotkeys[i];
        if (hotkey.vk < 1 || hotkey.vk > 254) hotkey.vk = defaults.hotkeys[i].vk;
        hotkey.modifiers &= MOD_ALT | MOD_CONTROL | MOD_SHIFT | MOD_WIN;
        if (hotkey.modifiers == 0) hotkey.modifiers = defaults.hotkeys[i].modifiers;
    }
    bool duplicates = false;
    for (size_t i = 0; i < HotkeyActionCount && !duplicates; ++i) {
        for (size_t j = i + 1; j < HotkeyActionCount; ++j) {
            if (hotkeys[i].vk == hotkeys[j].vk && hotkeys[i].modifiers == hotkeys[j].modifiers) {
                duplicates = true;
                break;
            }
        }
    }
    if (duplicates) hotkeys = defaults.hotkeys;
}

} // namespace flicksight
