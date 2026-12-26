#pragma once

#include <functional>
#include <windows.h>

namespace flicksight {

// Прозрачное layered-окно прицела поверх всех приложений
// (WS_EX_TOPMOST | WS_EX_TRANSPARENT). Содержит только логику самого окна,
// рендеринг делегируется через DisplayChanged-колбэк (SRP).
class OverlayWindow {
public:
    static constexpr wchar_t kClassName[] = L"FlickOv";

    using DisplayChangedHandler = std::function<void()>;

    bool Create(HINSTANCE inst);
    HWND Handle() const { return hwnd_; }

    void PinTopmost() const; // остаться поверх других topmost-окон
    void SetDisplayChangedHandler(DisplayChangedHandler handler) {
        onDisplayChanged_ = std::move(handler);
    }

private:
    static LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l);
    LRESULT HandleMessage(UINT msg, WPARAM w, LPARAM l);

    HWND hwnd_ = nullptr;
    DisplayChangedHandler onDisplayChanged_;
};

} // namespace flicksight
