#include "HoldKeyBindingController.h"
#include "HotkeyManager.h"
#include "UiIds.h"

namespace flicksight {

HoldKeyBindingController::HoldKeyBindingController(HWND owner, Settings& settings,
    const Localization& loc) : owner_(owner), settings_(settings), loc_(loc) {}

void HoldKeyBindingController::AttachButton() {
    HWND button = GetDlgItem(owner_, ID_BTN_HOLD_KEY);
    if (button) SetWindowSubclass(button, ButtonProc, 0, reinterpret_cast<DWORD_PTR>(this));
    UpdateButton();
}

void HoldKeyBindingController::UpdateButton() {
    HWND button = GetDlgItem(owner_, ID_BTN_HOLD_KEY);
    if (!button) return;
    std::wstring text;
    if (binding_) {
        text = loc_.Language() == Localization::kRussian ? L"выберите кнопку…" : L"select the button…";
    } else {
        text = loc_.Text(S_BIND_HOLD) + HotkeyToString(0, settings_.holdHideKey);
    }
    SetWindowTextW(button, text.c_str());
    InvalidateRect(button, nullptr, TRUE);
}

void HoldKeyBindingController::Begin() {
    if (binding_) Cancel();
    binding_ = true;
    UpdateButton();
    HWND button = GetDlgItem(owner_, ID_BTN_HOLD_KEY);
    if (button) { SetFocus(button); SetCapture(button); }
    for (int vk = 0; vk < 256; ++vk)
        wasDown_[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
    if (!SetTimer(owner_, IDT_BIND_POLL, 15, nullptr)) Cancel();
}

void HoldKeyBindingController::Cancel() {
    binding_ = false;
    KillTimer(owner_, IDT_BIND_POLL);
    ReleaseCapture();
    UpdateButton();
}

void HoldKeyBindingController::Poll() {
    if (!binding_) { KillTimer(owner_, IDT_BIND_POLL); return; }
    int chosen = 0;
    bool cancel = false;
    for (int vk = 1; vk <= 254; ++vk) {
        const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        const bool wasDown = wasDown_[vk];
        wasDown_[vk] = down;
        if (!down || wasDown) continue;
        if (vk == VK_ESCAPE) { cancel = true; break; }
        if (vk == VK_LBUTTON) {
            HWND button = GetDlgItem(owner_, ID_BTN_HOLD_KEY);
            RECT rect{};
            POINT point{};
            GetCursorPos(&point);
            if (button && GetWindowRect(button, &rect) && !PtInRect(&rect, point)) {
                cancel = true;
                break;
            }
        }
        if (chosen == 0) chosen = vk;
    }
    if (cancel) { Cancel(); return; }
    if (chosen == 0) return;
    binding_ = false;
    KillTimer(owner_, IDT_BIND_POLL);
    ReleaseCapture();
    settings_.holdHideKey = chosen;
    UpdateButton();
    if (onResync_) onResync_();
    if (onChanged_) onChanged_();
}

LRESULT CALLBACK HoldKeyBindingController::ButtonProc(HWND h, UINT m, WPARAM w, LPARAM l,
    UINT_PTR, DWORD_PTR refData) {
    auto* self = reinterpret_cast<HoldKeyBindingController*>(refData);
    if (self && self->binding_) {
        if (m == WM_KEYDOWN && w == VK_ESCAPE) { self->Cancel(); return 0; }
        if (m == WM_KILLFOCUS || m == WM_CANCELMODE) { self->Cancel(); return 0; }
        switch (m) {
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: case WM_RBUTTONDOWN: case WM_RBUTTONUP:
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: case WM_XBUTTONDOWN: case WM_XBUTTONUP:
        case WM_KEYDOWN: case WM_KEYUP: case WM_SYSKEYDOWN: case WM_SYSKEYUP:
            return 0;
        default: break;
        }
    }
    return DefSubclassProc(h, m, w, l);
}

} // namespace flicksight
