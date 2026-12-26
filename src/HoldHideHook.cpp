#include "HoldHideHook.h"

namespace flicksight {

namespace {

// хук-колбэки обязаны быть статическими, а SetWindowsHookExW не принимает
// контекст — маршрутизируем через единственный активный экземпляр
// (приложение создаёт ровно один HoldHideHook)
HoldHideHook* gActive = nullptr;

// сообщение мыши + его wParam -> vk-код кнопки (0, если это не кнопка)
int ButtonToVk(UINT msg, WPARAM w) {
    switch (msg) {
    case WM_LBUTTONDOWN:
    case WM_LBUTTONUP: return VK_LBUTTON;
    case WM_RBUTTONDOWN:
    case WM_RBUTTONUP: return VK_RBUTTON;
    case WM_MBUTTONDOWN:
    case WM_MBUTTONUP: return VK_MBUTTON;
    case WM_XBUTTONDOWN:
    case WM_XBUTTONUP:
        return HIWORD(w) == XBUTTON1 ? VK_XBUTTON1 : VK_XBUTTON2;
    }
    return 0;
}

} // namespace

bool HoldHideHook::IsMouseKey(int vk) {
    return vk >= VK_LBUTTON && vk <= VK_XBUTTON2;
}

bool HoldHideHook::SetKey(int vk) {
    if (vk < 1 || vk > 254) return false; // вне диапазона vk-кодов
    if (vk_ == vk) return true;
    vk_ = vk;
    SetHeld(false); // старая кнопка могла быть зажата
    Reinstall();
    return true;
}

bool HoldHideHook::SetEnabled(bool enabled) {
    if (held_ && !enabled) SetHeld(false); // восстановить прицел при выключении
    enabled_ = enabled;
    Reinstall(); // идемпотентно: снимает и ставит заново
    return Installed();
}

void HoldHideHook::Reinstall() {
    Uninstall();
    if (!enabled_) return;
    HMODULE mod = GetModuleHandleW(nullptr);
    if (IsMouseKey(vk_))
        mouseHook_ = SetWindowsHookExW(WH_MOUSE_LL, &HoldHideHook::MouseProc, mod, 0);
    else
        keyboardHook_ = SetWindowsHookExW(WH_KEYBOARD_LL, &HoldHideHook::KeyboardProc, mod, 0);
    if (Installed()) gActive = this;
}

void HoldHideHook::Uninstall() {
    if (mouseHook_) {
        UnhookWindowsHookEx(mouseHook_);
        mouseHook_ = nullptr;
    }
    if (keyboardHook_) {
        UnhookWindowsHookEx(keyboardHook_);
        keyboardHook_ = nullptr;
    }
    if (gActive == this) gActive = nullptr;
}

void HoldHideHook::SetHeld(bool held) {
    if (held_ == held) return;
    held_ = held;
    if (onHeldChanged_) onHeldChanged_(held);
}

LRESULT CALLBACK HoldHideHook::MouseProc(int code, WPARAM w, LPARAM l) {
    if (gActive) return gActive->HandleMouse(code, w, l);
    return CallNextHookEx(nullptr, code, w, l);
}

LRESULT CALLBACK HoldHideHook::KeyboardProc(int code, WPARAM w, LPARAM l) {
    if (gActive) return gActive->HandleKeyboard(code, w, l);
    return CallNextHookEx(nullptr, code, w, l);
}

LRESULT HoldHideHook::HandleMouse(int code, WPARAM w, LPARAM l) {
    if (code >= 0) {
        int vk = ButtonToVk((UINT)w, w);
        if (vk != 0 && vk == vk_) {
            bool down = (UINT)w == WM_LBUTTONDOWN || (UINT)w == WM_RBUTTONDOWN ||
                        (UINT)w == WM_MBUTTONDOWN || (UINT)w == WM_XBUTTONDOWN;
            SetHeld(down);
        }
    }
    return CallNextHookEx(mouseHook_, code, w, l);
}

LRESULT HoldHideHook::HandleKeyboard(int code, WPARAM w, LPARAM l) {
    if (code >= 0 && (int)w == vk_) {
        // автоповторы зажатой клавиши SetHeld игнорирует (held_ уже true)
        if ((UINT)w == WM_KEYDOWN || (UINT)w == WM_SYSKEYDOWN)
            SetHeld(true);
        else if ((UINT)w == WM_KEYUP || (UINT)w == WM_SYSKEYUP)
            SetHeld(false);
    }
    return CallNextHookEx(keyboardHook_, code, w, l);
}

} // namespace flicksight
