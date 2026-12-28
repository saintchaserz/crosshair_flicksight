#include "TrayIcon.h"

#include "UiIds.h"

namespace flicksight {

void TrayIcon::SetTarget(HWND messageWindow, HICON icon) {
    window_ = messageWindow;
    icon_ = icon;
}

bool TrayIcon::Add(const wchar_t* tip) {
    if (!window_ || !icon_ || !tip)
        return false;

    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = WM_TRAY;
    n.hIcon = icon_;
    if (wcscpy_s(n.szTip, tip) != 0)
        return false;
    return Shell_NotifyIconW(NIM_ADD, &n) != FALSE;
}

void TrayIcon::Remove() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    Shell_NotifyIconW(NIM_DELETE, &n);
}

bool TrayIcon::UpdateTip(const wchar_t* tip) { // подсказку трея тоже переводим
    if (!window_ || !tip)
        return false;

    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    n.uFlags = NIF_TIP;
    if (wcscpy_s(n.szTip, tip) != 0)
        return false;
    return Shell_NotifyIconW(NIM_MODIFY, &n) != FALSE;
}

} // namespace flicksight
