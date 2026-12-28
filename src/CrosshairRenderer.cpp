#include "CrosshairRenderer.h"
#include "CrosshairPresetCatalog.h"
#include <algorithm>
#include <cmath>

using Gdiplus::Bitmap;
using Gdiplus::Color;
using Gdiplus::ColorMatrix;
using Gdiplus::Graphics;
using Gdiplus::ImageAttributes;
using Gdiplus::Rect;

namespace flicksight {

CrosshairRenderer::CrosshairRenderer(const Settings& settings, const PngImage& png)
    : settings_(settings), png_(png) {}

void CrosshairRenderer::PngTargetSize(float& dw, float& dh) const {
    const int pw = png_.Get()->GetWidth(), ph = png_.Get()->GetHeight();
    const float scale = std::min(settings_.size / pw, settings_.size / ph);
    dw = pw * scale;
    dh = ph * scale;
}

void CrosshairRenderer::ScreenCenter(HWND overlay, HMONITOR monitor, int& cx, int& cy) {
    if (!monitor) monitor = MonitorFromWindow(overlay, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{sizeof(mi)};
    if (monitor && GetMonitorInfoW(monitor, &mi)) {
        cx = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
        cy = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;
    } else {
        RECT primaryProbe{0, 0, 1, 1};
        HMONITOR primary = MonitorFromRect(&primaryProbe, MONITOR_DEFAULTTOPRIMARY);
        if (primary && GetMonitorInfoW(primary, &mi)) {
            cx = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
            cy = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;
        } else {
            cx = GetSystemMetrics(SM_CXSCREEN) / 2;
            cy = GetSystemMetrics(SM_CYSCREEN) / 2;
        }
    }
}

void CrosshairRenderer::ComputeExtent(int& w, int& h) const {
    if (png_.Loaded()) {
        float dw, dh;
        PngTargetSize(dw, dh);
        w = static_cast<int>(ceilf(dw)) + 4;
        h = static_cast<int>(ceilf(dh)) + 4;
        return;
    }

    const CrosshairPreset* preset = FindCrosshairPreset(settings_.preset);
    if (!preset) preset = FindCrosshairPreset(0);
    const float outerPen = settings_.thickness +
        (settings_.outline ? 2.0f * settings_.outlineThickness : 0.0f);
    const float radius = preset ? preset->extent(settings_, outerPen) : 4.0f;
    w = h = static_cast<int>(ceilf(2 * radius)) + 4;
}

void CrosshairRenderer::Render(HWND overlay, bool visible, HMONITOR monitor) const {
    const Settings& g = settings_;
    if (!overlay || !visible) return;
    int w, h;
    ComputeExtent(w, h);
    constexpr int SS = 4;
    Bitmap ss(w * SS, h * SS, PixelFormat32bppPARGB);
    if (ss.GetLastStatus() != Gdiplus::Ok) return;
    Graphics gr(&ss);
    if (gr.GetLastStatus() != Gdiplus::Ok) return;
    gr.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    gr.ScaleTransform(static_cast<Gdiplus::REAL>(SS), static_cast<Gdiplus::REAL>(SS));
    const int alpha = g.opacity * 255 / 100;
    const int ix = static_cast<int>(floorf(g.offsetX));
    const int iy = static_cast<int>(floorf(g.offsetY));
    const float fx = g.offsetX - ix, fy = g.offsetY - iy;
    const float cx = w / 2.0f + fx, cy = h / 2.0f + fy;

    if (png_.Loaded()) {
        const int pw = png_.Get()->GetWidth(), ph = png_.Get()->GetHeight();
        float dw, dh;
        PngTargetSize(dw, dh);
        ColorMatrix cm{};
        for (int i = 0; i < 5; ++i) cm.m[i][i] = 1.0f;
        cm.m[3][3] = static_cast<Gdiplus::REAL>(alpha) / 255.0f;
        ImageAttributes attributes;
        attributes.SetColorMatrix(&cm);
        gr.DrawImage(png_.Get(), Gdiplus::RectF(cx - dw / 2, cy - dh / 2, dw, dh),
                     0, 0, static_cast<Gdiplus::REAL>(pw), static_cast<Gdiplus::REAL>(ph),
                     Gdiplus::UnitPixel, &attributes);
    } else if (const CrosshairPreset* preset = FindCrosshairPreset(g.preset)) {
        const Color color(static_cast<BYTE>(alpha), g.color.GetR(), g.color.GetG(), g.color.GetB());
        if (g.outline) {
            const Color outline(static_cast<BYTE>(alpha), g.outlineColor.GetR(),
                                g.outlineColor.GetG(), g.outlineColor.GetB());
            preset->draw(gr, g, outline, g.thickness + 2 * g.outlineThickness, cx, cy);
        }
        preset->draw(gr, g, color, g.thickness, cx, cy);
    }
    gr.Flush();
    if (gr.GetLastStatus() != Gdiplus::Ok) return;

    Bitmap bmp(w, h, PixelFormat32bppPARGB);
    if (bmp.GetLastStatus() != Gdiplus::Ok) return;
    Graphics target(&bmp);
    if (target.GetLastStatus() != Gdiplus::Ok) return;
    target.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    target.DrawImage(&ss, Rect(0, 0, w, h), 0, 0, w * SS, h * SS, Gdiplus::UnitPixel);
    target.Flush();
    if (target.GetLastStatus() != Gdiplus::Ok) return;

    HBITMAP bitmap = nullptr;
    if (bmp.GetHBITMAP(Color(0, 0, 0, 0), &bitmap) != Gdiplus::Ok || !bitmap) return;
    HDC screen = GetDC(nullptr);
    if (!screen) { DeleteObject(bitmap); return; }
    HDC memory = CreateCompatibleDC(screen);
    if (!memory) { ReleaseDC(nullptr, screen); DeleteObject(bitmap); return; }
    HBITMAP old = static_cast<HBITMAP>(SelectObject(memory, bitmap));
    if (!old || old == static_cast<HBITMAP>(HGDI_ERROR)) {
        DeleteDC(memory); ReleaseDC(nullptr, screen); DeleteObject(bitmap); return;
    }

    int scx, scy;
    ScreenCenter(overlay, monitor, scx, scy);
    POINT position{scx + ix - w / 2, scy + iy - h / 2};
    SIZE size{w, h};
    POINT source{0, 0};
    BLENDFUNCTION blend{AC_SRC_OVER, 0, 255, AC_SRC_ALPHA};
    if (!UpdateLayeredWindow(overlay, screen, &position, &size, memory, &source, 0, &blend, ULW_ALPHA))
        OutputDebugStringW(L"FlickSight: UpdateLayeredWindow failed.\n");
    SelectObject(memory, old);
    DeleteDC(memory);
    ReleaseDC(nullptr, screen);
    DeleteObject(bitmap);
}

} // namespace flicksight
