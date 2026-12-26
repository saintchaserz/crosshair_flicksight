#pragma once

#include <string>
#include <windows.h>

#include "Localization.h"

namespace flicksight {

enum HotkeyId {
    kHotkeyCrosshair = 1, // Ctrl+Alt+G — показать/скрыть прицел
    kHotkeyPanel,         // Ctrl+Alt+H — панель настроек
    kHotkeyCenter         // Ctrl+Alt+C — сброс смещения в центр
};

// Регистрация системных горячих клавиш (SRP).
class HotkeyManager {
public:
    // Регистрирует все горячие клавиши. При частичной неудаче возвращает false
    // и формирует текст сообщения со списком незарегистрированных клавиш.
    bool RegisterAll(HWND owner, const Localization& loc, std::wstring& errorMessage) const;
    void UnregisterAll(HWND owner) const;
};

} // namespace flicksight
