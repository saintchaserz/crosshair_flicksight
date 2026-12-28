#pragma once

#include <functional>
#include <windows.h>

namespace flicksight {

// «Удерживай, чтобы скрыть»: пока зажата назначенная кнопка мыши (по умолчанию
// ПКМ) или клавиша, прицел скрыт; отпускание возвращает его немедленно.
// Реализовано на низкоуровневых хуках WH_MOUSE_LL / WH_KEYBOARD_LL: события
// приходят почти мгновенно и видны, даже когда фокус в другом приложении
// (GetAsyncKeyState-поллинг заметно медленнее и жрёт CPU впустую).
// SRP: класс только следит за состоянием «зажато/отпущено»; решение о
// видимости прицела принимает владелец через колбэк. Ввод чужим приложениям
// не перехватывается — CallNextHookEx вызывается всегда.
class HoldHideHook {
public:
    using HeldChangedHandler = std::function<void(bool held)>;
    void SyncPhysicalState() {
        if (!enabled_ || vk_ == 0)
            return;

        // Сверяем конкретные стороны модификаторов с физическим состоянием.
        // Метод вызывается из таймера, а не изнутри LL-hook callback.
        rawKeyDown_[VK_LSHIFT] =
            (GetAsyncKeyState(VK_LSHIFT) & 0x8000) != 0;
        rawKeyDown_[VK_RSHIFT] =
            (GetAsyncKeyState(VK_RSHIFT) & 0x8000) != 0;

        rawKeyDown_[VK_LCONTROL] =
            (GetAsyncKeyState(VK_LCONTROL) & 0x8000) != 0;
        rawKeyDown_[VK_RCONTROL] =
            (GetAsyncKeyState(VK_RCONTROL) & 0x8000) != 0;

        rawKeyDown_[VK_LMENU] =
            (GetAsyncKeyState(VK_LMENU) & 0x8000) != 0;
        rawKeyDown_[VK_RMENU] =
            (GetAsyncKeyState(VK_RMENU) & 0x8000) != 0;

        SetHeld((GetAsyncKeyState(vk_) & 0x8000) != 0);
    }
    HoldHideHook() = default;
    ~HoldHideHook() { Uninstall(); }
    HoldHideHook(const HoldHideHook&) = delete;
    HoldHideHook& operator=(const HoldHideHook&) = delete;

    // Назначить кнопку: VK_LBUTTON..VK_XBUTTON2 для мыши, остальные коды —
    // клавиши клавиатуры. Недействительный код отклоняется (false).
    bool SetKey(int vk);
    int Key() const { return vk_; }

    // Включить/выключить слежение (переустанавливает хук; при выключении
    // «отжимает» кнопку, чтобы владелец восстановил видимость).
    bool SetEnabled(bool enabled);
    bool Enabled() const { return enabled_; }
    bool Installed() const { return mouseHook_ != nullptr || keyboardHook_ != nullptr; }

    void SetHeldChangedHandler(HeldChangedHandler handler) {
        onHeldChanged_ = std::move(handler);
    }

private:
    static bool IsMouseKey(int vk);
    static LRESULT CALLBACK MouseProc(int code, WPARAM w, LPARAM l);
    static LRESULT CALLBACK KeyboardProc(int code, WPARAM w, LPARAM l);
    LRESULT HandleMouse(int code, WPARAM w, LPARAM l);
    LRESULT HandleKeyboard(int code, WPARAM w, LPARAM l);
    void Reinstall();
    void Uninstall();
    void SetHeld(bool held);

    int vk_ = VK_RBUTTON;
    // Состояние конкретных виртуальных кодов из KBDLLHOOKSTRUCT::vkCode,
    // без сведения левых/правых модификаторов в один общий код.
    bool rawKeyDown_[256] = {};
    bool enabled_ = false;
    bool held_ = false;
    HHOOK mouseHook_ = nullptr;
    HHOOK keyboardHook_ = nullptr;
    HeldChangedHandler onHeldChanged_;
};

} // namespace flicksight
