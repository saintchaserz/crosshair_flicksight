#pragma once

#include <windows.h>
#include <objidl.h> // IStream для gdiplus.h (WIN32_LEAN_AND_MEAN исключает COM-заголовки)
#include <gdiplus.h>

#include "PngImage.h"
#include "Settings.h"

namespace flicksight {

// Отрисовка прицела: геометрия пресетов, суперсэмплинг, вывод в layered-окно.
// Ничего не знает про окна настроек и хранение конфигурации (SRP).
class CrosshairRenderer {
public:
    CrosshairRenderer(const Settings& settings, const PngImage& png);

    void Render(HWND overlay, bool visible) const;

private:
    // все координаты — float, шаг 0.1 px; рисуем со сглаживанием
    void DrawShape(Gdiplus::Graphics& gr, Gdiplus::Color c, float penW,
                   float cx, float cy) const;
    void ComputeExtent(int& w, int& h) const;
    void PngTargetSize(float& dw, float& dh) const;

    // центр монитора, на котором сейчас находится оверлей (не всегда главного!)
    static void ScreenCenter(HWND overlay, int& cx, int& cy);

    const Settings& settings_;
    const PngImage& png_;
};

} // namespace flicksight
