#pragma once

#include <windows.h>

namespace flicksight {

// Шрифты, кисти, иконки и палитра дизайна панели (SRP: только ресурсы оформления).
struct UiTheme {
    // палитра
    static constexpr COLORREF kBg = RGB(0xF7, 0xF7, 0xF8);
    static constexpr COLORREF kFill = RGB(0xC3, 0xC3, 0xC3); // подложка hover/выбранного
    static constexpr COLORREF kInk = RGB(0x32, 0x32, 0x32);
    static constexpr COLORREF kMute = RGB(0x18, 0x18, 0x1B);
    static constexpr COLORREF kLine = RGB(0xC3, 0xC3, 0xC3);
    static constexpr int kRadius = 0;

    void Create(HINSTANCE inst); // шрифты Segoe UI / Consolas, кисть фона, иконки
    void Destroy();

    HFONT fontUI = nullptr;   // Segoe UI — текст
    HFONT fontMono = nullptr; // Consolas — техно-лейблы
    HFONT fontHead = nullptr; // Consolas bold — заголовки секций
    HBRUSH bgBrush = nullptr;
    HICON iconApp = nullptr, iconTray = nullptr;
};

} // namespace flicksight
