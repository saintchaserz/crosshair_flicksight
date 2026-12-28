#pragma once

#include <windows.h>
#include <string>

#include "Settings.h"

namespace flicksight {

inline constexpr int kHotkeyBaseId = 1;
inline constexpr int kHotkeyCrosshair = kHotkeyBaseId + HotkeyToggleCrosshair;
inline constexpr int kHotkeyPanel = kHotkeyBaseId + HotkeyTogglePanel;
inline constexpr int kHotkeyCenter = kHotkeyBaseId + HotkeyCenterCrosshair;

class Localization;

class HotkeyManager {
public:
    bool RegisterAll(HWND owner, const Settings& s, const Localization& loc,
                     std::wstring& errorMessage) const;
    void UnregisterAll(HWND owner) const;
};

std::wstring HotkeyToString(int mod, int vk);

} // namespace flicksight
