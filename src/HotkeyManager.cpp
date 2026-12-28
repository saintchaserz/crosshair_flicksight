#include "HotkeyManager.h"
#include "Localization.h"

namespace flicksight {

std::wstring HotkeyToString(int mod, int vk) {
    std::wstring s;
    if (mod & MOD_CONTROL) s += L"Ctrl+";
    if (mod & MOD_ALT)     s += L"Alt+";
    if (mod & MOD_SHIFT)   s += L"Shift+";
    if (mod & MOD_WIN)     s += L"Win+";
    switch (vk) {
    case VK_LBUTTON:  return s + L"LMB";
    case VK_RBUTTON:  return s + L"RMB";
    case VK_MBUTTON:  return s + L"MMB";
    case VK_XBUTTON1: return s + L"Mouse 4";
    case VK_XBUTTON2: return s + L"Mouse 5";
    }
    wchar_t name[128] = {};
    const UINT scan = MapVirtualKeyW(static_cast<UINT>(vk), MAPVK_VK_TO_VSC) << 16;
    if (GetKeyNameTextW(scan, name, 128) && name[0]) s += name;
    else s += L"key " + std::to_wstring(vk);
    return s;
}

bool HotkeyManager::RegisterAll(HWND owner, const Settings& s, const Localization& loc,
                                std::wstring& errorMessage) const {
    std::array<bool, HotkeyActionCount> registered{};
    bool allOk = true;
    for (size_t i = 0; i < HotkeyActionCount; ++i) {
        const auto& hotkey = s.hotkeys[i];
        registered[i] = RegisterHotKey(owner, kHotkeyBaseId + static_cast<int>(i),
                                       hotkey.modifiers | MOD_NOREPEAT, hotkey.vk) != FALSE;
        allOk = allOk && registered[i];
    }
    if (allOk) return true;

    UnregisterAll(owner);
    errorMessage = loc.Text(S_ERR_HOTKEYS);
    for (size_t i = 0; i < HotkeyActionCount; ++i) {
        if (!registered[i]) {
            const auto& hotkey = s.hotkeys[i];
            errorMessage += L"\n• " + HotkeyToString(hotkey.modifiers, hotkey.vk);
        }
    }
    errorMessage += L"\n\n";
    errorMessage += loc.Text(S_ERR_HOTKEYS_HINT);
    return false;
}

void HotkeyManager::UnregisterAll(HWND owner) const {
    for (size_t i = 0; i < HotkeyActionCount; ++i)
        UnregisterHotKey(owner, kHotkeyBaseId + static_cast<int>(i));
}

} // namespace flicksight
