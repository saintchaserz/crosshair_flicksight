#pragma once

#include <windows.h> // должен идти раньше gdiplus.h
#include <objidl.h>  // IStream для gdiplus.h (WIN32_LEAN_AND_MEAN исключает COM-заголовки)
#include <gdiplus.h>
#include <string>

namespace flicksight {

// допустимые диапазоны значений (шаг 0.1 px)
inline constexpr float kMinSize = 0.5f, kMaxSize = 200.0f;
inline constexpr float kMinThickness = 0.1f, kMaxThickness = 20.0f;
inline constexpr float kMinGap = 0.0f, kMaxGap = 100.0f;
inline constexpr float kMinOutlineThickness = 0.1f, kMaxOutlineThickness = 20.0f;
inline constexpr float kMinOffset = -2000.0f, kMaxOffset = 2000.0f;

// слайдеры хранят десятые доли пикселя (int), поля ввода показывают px
inline int PxToTb(float px) { return (int)(px * 10.0f + 0.5f); }

// Данные конфигурации прицела (SRP: только состояние и его валидация).
struct Settings {
    int preset = 0; // 0 точка, 1 крест, 2 точка+крест, 3 шеврон вверх, 4 раздвоенный шеврон
    Gdiplus::Color color{0, 255, 255, 255};
    float size = 3.0f;             // px
    float thickness = 1.0f;        // px
    float gap = 1.0f;              // px
    int opacity = 100;             // %
    bool outline = true;
    float outlineThickness = 1.2f; // px
    Gdiplus::Color outlineColor{0, 0, 0, 0};
    float offsetX = 0.0f, offsetY = 0.0f; // px
    std::wstring pngPath;
    bool holdHide = true;         // скрывать прицел, пока зажата кнопка holdHideKey
    int holdHideKey = VK_RBUTTON; // vk-код: VK_LBUTTON..VK_XBUTTON2 или клавиша
    int holdHideDelayMs = 150;    // задержка перед скрытием, 0..2000 мс (0 — мгновенно)
    bool appBind = false;   // показывать прицел только пока запущено целевое приложение
    std::wstring appTarget; // базовое имя файла, например game.exe (пусто — не выбрано)
    bool winStart = false;  // автозапуск с Windows (HKCU Run)

    void Reset();    // значения по умолчанию
    void ClampAll(); // приведение (например, загруженных) значений к допустимым диапазонам
};

} // namespace flicksight
