#include "TrayIcon.h"

#include "UiIds.h"

namespace flicksight {

void TrayIcon::SetTarget(HWND messageWindow, HICON icon) {
    window_ = messageWindow;
    icon_ = icon;
}

void TrayIcon::Add(const wchar_t* tip) {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = WM_TRAY;
    n.hIcon = icon_;
    wcscpy_s(n.szTip, tip);
    Shell_NotifyIconW(NIM_ADD, &n);
}

void TrayIcon::Remove() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    Shell_NotifyIconW(NIM_DELETE, &n);
}

void TrayIcon::UpdateTip(const wchar_t* tip) { // подсказку трея тоже переводим
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = window_;
    n.uID = kId;
    n.uFlags = NIF_TIP;
    wcscpy_s(n.szTip, tip);
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

} // namespace flicksight
