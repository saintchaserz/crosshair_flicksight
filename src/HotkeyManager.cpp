#include "HotkeyManager.h"

namespace flicksight {

bool HotkeyManager::RegisterAll(HWND owner, const Localization& loc,
                                std::wstring& errorMessage) const {
    bool okCross = RegisterHotKey(owner, kHotkeyCrosshair,
                                  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'G') != FALSE;
    bool okPanel = RegisterHotKey(owner, kHotkeyPanel,
                                  MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'H') != FALSE;
    bool okCenter = RegisterHotKey(owner, kHotkeyCenter,
                                   MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'C') != FALSE;
    if (okCross && okPanel && okCenter) return true;
    errorMessage = loc.Text(S_ERR_HOTKEYS);
    if (!okCross) errorMessage += L"\n• Ctrl+Alt+G";
    if (!okPanel) errorMessage += L"\n• Ctrl+Alt+H";
    if (!okCenter) errorMessage += L"\n• Ctrl+Alt+C";
    errorMessage += L"\n\n";
    errorMessage += loc.Text(S_ERR_HOTKEYS_HINT);
    return false;
}

void HotkeyManager::UnregisterAll(HWND owner) const {
    UnregisterHotKey(owner, kHotkeyCrosshair);
    UnregisterHotKey(owner, kHotkeyPanel);
    UnregisterHotKey(owner, kHotkeyCenter);
}

} // namespace flicksight
