#include "TrayController.h"
#include "UiIds.h"

namespace flicksight {
namespace {
enum { kTrayToggleCrosshair = 1000, kTrayOpenPanel = 1001, kTrayExit = 1002 };
}

TrayController::TrayController(HWND owner, TrayIcon& tray, const Localization& loc)
    : owner_(owner), tray_(tray), loc_(loc) {}

void TrayController::HandleEvent(LPARAM event) {
    if (event == WM_LBUTTONUP) {
        if (onOpen_) onOpen_();
    } else if (event == WM_RBUTTONUP) {
        POINT point{};
        GetCursorPos(&point);
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, kTrayToggleCrosshair, loc_.Text(S_TRAY_TOGGLE));
        AppendMenuW(menu, MF_STRING, kTrayOpenPanel, loc_.Text(S_TRAY_PANEL));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kTrayExit, loc_.Text(S_TRAY_EXIT));
        SetForegroundWindow(owner_);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON, point.x, point.y, 0, owner_, nullptr);
        DestroyMenu(menu);
        PostMessageW(owner_, WM_NULL, 0, 0);
    }
}

bool TrayController::HandleCommand(int id) {
    switch (id) {
    case kTrayToggleCrosshair: if (onToggle_) onToggle_(); return true;
    case kTrayOpenPanel: if (onOpen_) onOpen_(); return true;
    case kTrayExit: if (onExit_) onExit_(); return true;
    default: return false;
    }
}

void TrayController::RecreateIcon() {
    if (!tray_.Add(loc_.Text(S_TRAY_TIP))) ShowWindow(owner_, SW_SHOW);
}

void TrayController::UpdateTip() {
    tray_.UpdateTip(loc_.Text(S_TRAY_TIP));
}

} // namespace flicksight
