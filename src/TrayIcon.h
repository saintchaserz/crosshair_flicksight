#pragma once

#include <windows.h>
#include <shellapi.h> // Shell_NotifyIconW

namespace flicksight {

// Иконка в системном трее: создание, удаление, обновление подсказки (SRP).
class TrayIcon {
public:
    void SetTarget(HWND messageWindow, HICON icon);

    void Add(const wchar_t* tip);
    void Remove();
    void UpdateTip(const wchar_t* tip);

private:
    static constexpr unsigned kId = 1;

    HWND window_ = nullptr;
    HICON icon_ = nullptr;
};

} // namespace flicksight
