#include "HoldHideHook.h"

namespace flicksight {

namespace {

// хук-колбэки обязаны быть статическими, а SetWindowsHookExW не принимает
// контекст — маршрутизируем через единственный активный экземпляр
// (приложение создаёт ровно один HoldHideHook)
HoldHideHook* gActive = nullptr;

} // namespace

int NormalizeVk(int vk) {
    switch (vk) {
    case VK_LSHIFT:
    case VK_RSHIFT:
        return VK_SHIFT;

    case VK_LCONTROL:
    case VK_RCONTROL:
        return VK_CONTROL;

    case VK_LMENU:
    case VK_RMENU:
        return VK_MENU;

    default:
        return vk;
    }
}

bool HoldHideHook::IsMouseKey(int vk) {
    return vk == VK_LBUTTON || vk == VK_RBUTTON ||
       vk == VK_MBUTTON || vk == VK_XBUTTON1 ||
       vk == VK_XBUTTON2;
}

bool HoldHideHook::SetKey(int vk) {
    if (vk < 1 || vk > 254)
        return false;

    // Конкретные VK_L*/VK_R* сохраняем: пользователь может назначить
    // только левую или только правую сторону модификатора.
    if (vk_ == vk)
        return true;
    // дальше ваш код без изменений

    // Если старая кнопка была зажата, сначала снимаем состояние.
    if (held_)
        SetHeld(false);

    vk_ = vk;

    if (enabled_)
        Reinstall(); // если выключено, старый хук и так должен отсутствовать

    return true;
}

bool HoldHideHook::SetEnabled(bool enabled) {
    const bool alreadyCorrect =
        (enabled_ == enabled) &&
        (enabled ? Installed() : !Installed());

    if (alreadyCorrect)
        return true;

    if (held_)
        SetHeld(false);

    enabled_ = enabled;
    Reinstall();

    // Для выключения успех — это отсутствие установленных хуков.
    // Для включения — реально созданный хук.
    return enabled ? Installed() : !Installed();
}

void HoldHideHook::Reinstall() {
    Uninstall();
    for (bool& state : rawKeyDown_)
    state = false;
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
        const auto* ms = reinterpret_cast<const MSLLHOOKSTRUCT*>(l);
        const UINT msg = static_cast<UINT>(w);
        int vk = 0;

        switch (msg) {
        case WM_LBUTTONDOWN: case WM_LBUTTONUP: vk = VK_LBUTTON; break;
        case WM_RBUTTONDOWN: case WM_RBUTTONUP: vk = VK_RBUTTON; break;
        case WM_MBUTTONDOWN: case WM_MBUTTONUP: vk = VK_MBUTTON; break;
        case WM_XBUTTONDOWN:
        case WM_XBUTTONUP:
            if (ms)
                vk = HIWORD(ms->mouseData) == XBUTTON1
                    ? VK_XBUTTON1 : VK_XBUTTON2;
            break;
        }

        if (ms && vk != 0 && vk == vk_) {
            const bool down =
                msg == WM_LBUTTONDOWN || msg == WM_RBUTTONDOWN ||
                msg == WM_MBUTTONDOWN || msg == WM_XBUTTONDOWN;
            SetHeld(down);
        }
    }
    return CallNextHookEx(nullptr, code, w, l);
}

LRESULT HoldHideHook::HandleKeyboard(int code, WPARAM w, LPARAM l) {
    if (code >= 0) {
        const auto* kb = reinterpret_cast<const KBDLLHOOKSTRUCT*>(l);

        if (kb != nullptr) {
            const int rawVk = static_cast<int>(kb->vkCode);
            const UINT msg = static_cast<UINT>(w);

            const bool downEvent =
                (msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN);
            const bool upEvent =
                (msg == WM_KEYUP || msg == WM_SYSKEYUP);

            if (rawVk >= 0 && rawVk < 256) {
                if (downEvent)
                    rawKeyDown_[rawVk] = true;
                else if (upEvent)
                    rawKeyDown_[rawVk] = false;
            }

            const int logicalVk = NormalizeVk(rawVk);
            // Конкретная сторона совпадает только по rawVk; общий VK_SHIFT/
            // VK_CONTROL/VK_MENU по-прежнему принимает обе стороны.
            if ((rawVk == vk_ || logicalVk == vk_) && (downEvent || upEvent)) {
                bool heldNow = downEvent;

                // Если назначен общий модификатор, отпускание одной
                // стороны не отпускает клавишу, пока зажата вторая.
                if (vk_ == VK_SHIFT) {
                    heldNow = rawKeyDown_[VK_LSHIFT] ||
                              rawKeyDown_[VK_RSHIFT];
                } else if (vk_ == VK_CONTROL) {
                    heldNow = rawKeyDown_[VK_LCONTROL] ||
                              rawKeyDown_[VK_RCONTROL];
                } else if (vk_ == VK_MENU) {
                    heldNow = rawKeyDown_[VK_LMENU] ||
                              rawKeyDown_[VK_RMENU];
                }

                SetHeld(heldNow);
            }
        }
    }

    return CallNextHookEx(nullptr, code, w, l);
}

} // namespace flicksight
