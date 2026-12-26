#include "CrosshairRenderer.h"

#include <algorithm>
#include <math.h>

using Gdiplus::Bitmap;
using Gdiplus::Color;
using Gdiplus::ColorMatrix;
using Gdiplus::Graphics;
using Gdiplus::ImageAttributes;
using Gdiplus::Pen;
using Gdiplus::Rect;
using Gdiplus::SolidBrush;

namespace flicksight {

CrosshairRenderer::CrosshairRenderer(const Settings& settings, const PngImage& png)
    : settings_(settings), png_(png) {}

void CrosshairRenderer::DrawShape(Graphics& gr, Color c, float penW, float cx, float cy) const {
    const Settings& g = settings_;
    Pen p(c, penW);
    float gap = g.gap, size = g.size;
    auto line = [&](float x1, float y1, float x2, float y2) {
        gr.DrawLine(&p, cx + x1, cy + y1, cx + x2, cy + y2);
    };
    auto dot = [&]() {
        float d = std::max(penW, 2.0f);
        gr.DrawEllipse(&p, cx - d / 2, cy - d / 2, d, d);
    };
    switch (g.preset) {
    case 0: {
        float d = std::max(g.size + penW - g.thickness, 2.0f);
        SolidBrush br(c);
        gr.FillEllipse(&br, cx - d / 2, cy - d / 2, d, d);
        break;
    }
    case 1:
        line(0, -gap, 0, -gap - size); line(0, gap, 0, gap + size);
        line(-gap, 0, -gap - size, 0); line(gap, 0, gap + size, 0);
        break;
    case 2:
        dot();
        line(0, -gap, 0, -gap - size / 2); line(0, gap, 0, gap + size / 2);
        line(-gap, 0, -gap - size / 2, 0); line(gap, 0, gap + size / 2, 0);
        break;
    case 3: { // шеврон вверх (∧)
        float hw = size * 0.5f, hh = size * 0.35f;
        line(-hw, hh, 0, -hh); line(0, -hh, hw, hh);
        break;
    }
    case 4: // раздвоенный шеврон (><): зазор — между вершинами
        float hw = size * 0.5f, hh = size * 0.35f, a = std::max(gap, 0.0f) / 2;
        line(-a - hw, -hh, -a, 0); line(-a - hw, hh, -a, 0);
        line(a + hw, -hh, a, 0); line(a + hw, hh, a, 0);
        break;
    }
}

// итоговый размер PNG в px (вписываем в квадрат g.size)
void CrosshairRenderer::PngTargetSize(float& dw, float& dh) const {
    int pw = png_.Get()->GetWidth(), ph = png_.Get()->GetHeight();
    float sc = std::min(settings_.size / pw, settings_.size / ph);
    dw = pw * sc;
    dh = ph * sc;
}

void CrosshairRenderer::ScreenCenter(HWND overlay, int& cx, int& cy) {
    HMONITOR mon = MonitorFromWindow(overlay, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{ sizeof(mi) };
    if (GetMonitorInfoW(mon, &mi)) {
        cx = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
        cy = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;
    } else {
        cx = GetSystemMetrics(SM_CXSCREEN) / 2;
        cy = GetSystemMetrics(SM_CYSCREEN) / 2;
    }
}

void CrosshairRenderer::ComputeExtent(int& w, int& h) const {
    const Settings& g = settings_;
    if (png_.Loaded()) {
        float dw, dh;
        PngTargetSize(dw, dh);
        w = (int)ceilf(dw) + 4;
        h = (int)ceilf(dh) + 4;
        return;
    }
    float radius = 4.0f;
    switch (g.preset) {
    case 0: radius = std::max(g.size / 2, 0.5f); break;
    case 1: case 5: radius = g.gap + g.size; break;
    case 2: radius = g.gap + g.size / 2; break;
    case 3: radius = g.size * 0.5f; break;
    case 4: radius = g.gap / 2 + g.size * 0.5f; break;
    }
    radius += g.outline ? 2 * g.outlineThickness : 0;
    w = h = (int)ceilf(2 * radius) + 4;
}

void CrosshairRenderer::Render(HWND overlay, bool visible) const {
    const Settings& g = settings_;
    if (!overlay || !visible) return;
    int w, h;
    ComputeExtent(w, h);
    // суперсэмплинг: рисуем в SSx разрешении и ужимаем bicubic — дробные
    // (0.1 px) размеры/смещения выглядят плавно, без "ступенек" и мерцания
    constexpr int SS = 4;
    Bitmap ss(w * SS, h * SS, PixelFormat32bppPARGB);
    Graphics gr(&ss);
    gr.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    gr.ScaleTransform((Gdiplus::REAL)SS, (Gdiplus::REAL)SS);
    int a = g.opacity * 255 / 100;
    // дробная часть смещения "запекается" внутрь bitmap — окно
    // позиционируется только по целым пикселям
    int ix = (int)floorf(g.offsetX), iy = (int)floorf(g.offsetY);
    float fx = g.offsetX - ix, fy = g.offsetY - iy;
    float cx = w / 2.0f + fx, cy = h / 2.0f + fy;
    if (png_.Loaded()) {
        int pw = png_.Get()->GetWidth(), ph = png_.Get()->GetHeight();
        float dw, dh;
        PngTargetSize(dw, dh);
        ColorMatrix cm{};
        cm.m[3][3] = (Gdiplus::REAL)a / 255.0f;
        ImageAttributes ia;
        ia.SetColorMatrix(&cm);
        gr.DrawImage(png_.Get(), Gdiplus::RectF(cx - dw / 2, cy - dh / 2, dw, dh),
                     0, 0, (Gdiplus::REAL)pw, (Gdiplus::REAL)ph,
                     Gdiplus::UnitPixel, &ia);
    } else {
        Color c((BYTE)a, g.color.GetR(), g.color.GetG(), g.color.GetB());
        if (g.outline) {
            Color oc((BYTE)a, g.outlineColor.GetR(), g.outlineColor.GetG(), g.outlineColor.GetB());
            DrawShape(gr, oc, g.thickness + 2 * g.outlineThickness, cx, cy);
        }
        DrawShape(gr, c, g.thickness, cx, cy);
    }
    gr.Flush();
    Bitmap bmp(w, h, PixelFormat32bppPARGB);
    Graphics gf(&bmp);
    gf.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    gf.DrawImage(&ss, Rect(0, 0, w, h), 0, 0, w * SS, h * SS, Gdiplus::UnitPixel);
    gf.Flush();
    HBITMAP hb = nullptr;
    bmp.GetHBITMAP(Color(0, 0, 0, 0), &hb);
    HDC sdc = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP old = (HBITMAP)SelectObject(mdc, hb);
    int scx, scy;
    ScreenCenter(overlay, scx, scy);
    POINT pt{ scx + ix - w / 2, scy + iy - h / 2 };
    SIZE sz{ w, h };
    POINT src{ 0, 0 };
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(overlay, sdc, &pt, &sz, mdc, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    ReleaseDC(nullptr, sdc);
    DeleteObject(hb);
}

} // namespace flicksight
