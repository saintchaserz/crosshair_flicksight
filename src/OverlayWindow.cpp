#include "OverlayWindow.h"

namespace flicksight {

bool OverlayWindow::Create(HINSTANCE inst) {
    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = inst;
    wc.lpszClassName = kClassName;
    RegisterClassW(&wc);
    hwnd_ = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                            kClassName, L"", WS_POPUP | WS_VISIBLE, 0, 0, 0, 0,
                            nullptr, nullptr, inst, this);
    return hwnd_ != nullptr;
}

void OverlayWindow::PinTopmost() const {
    SetWindowPos(hwnd_, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
}

LRESULT CALLBACK OverlayWindow::WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    OverlayWindow* self = (OverlayWindow*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_CREATE) {
        self = (OverlayWindow*)((CREATESTRUCT*)l)->lpCreateParams;
        self->hwnd_ = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
    }
    return self ? self->HandleMessage(m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT OverlayWindow::HandleMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_WINDOWPOSCHANGING: {
        // не даём другим topmost-окнам (играм) перекрыть прицел
        auto wp = (WINDOWPOS*)l;
        if (!(wp->flags & SWP_NOZORDER) && wp->hwndInsertAfter != HWND_TOPMOST)
            wp->hwndInsertAfter = HWND_TOPMOST;
        break;
    }
    case WM_DPICHANGED:    // смена масштаба монитора — пересчитываем позицию
    case WM_DISPLAYCHANGE: // смена разрешения/набора мониторов — то же
        if (onDisplayChanged_) onDisplayChanged_();
        return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

} // namespace flicksight
