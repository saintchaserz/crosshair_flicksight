#include "CrosshairPresetCatalog.h"
#include "Settings.h"
#include "Localization.h"
#include <algorithm>

namespace flicksight {
namespace {
using Gdiplus::Color;
using Gdiplus::Graphics;
using Gdiplus::Pen;
using Gdiplus::PointF;
using Gdiplus::SolidBrush;

void Line(Graphics& gr, Pen& pen, float cx, float cy,
          float x1, float y1, float x2, float y2) {
    gr.DrawLine(&pen, cx + x1, cy + y1, cx + x2, cy + y2);
}

void DrawDot(Graphics& gr, const Settings& s, Color c, float penW, float cx, float cy) {
    const float d = std::max(s.size + penW - s.thickness, 2.0f);
    SolidBrush brush(c);
    gr.FillEllipse(&brush, cx - d / 2, cy - d / 2, d, d);
}

void DrawCross(Graphics& gr, const Settings& s, Color c, float penW, float cx, float cy) {
    Pen pen(c, penW);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    Line(gr, pen, cx, cy, 0, -s.gap, 0, -s.gap - s.size);
    Line(gr, pen, cx, cy, 0, s.gap, 0, s.gap + s.size);
    Line(gr, pen, cx, cy, -s.gap, 0, -s.gap - s.size, 0);
    Line(gr, pen, cx, cy, s.gap, 0, s.gap + s.size, 0);
}

void DrawDotCross(Graphics& gr, const Settings& s, Color c, float penW, float cx, float cy) {
    Pen pen(c, penW);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    const float d = std::max(penW, 2.0f);
    gr.DrawEllipse(&pen, cx - d / 2, cy - d / 2, d, d);
    const float half = s.size / 2;
    Line(gr, pen, cx, cy, 0, -s.gap, 0, -s.gap - half);
    Line(gr, pen, cx, cy, 0, s.gap, 0, s.gap + half);
    Line(gr, pen, cx, cy, -s.gap, 0, -s.gap - half, 0);
    Line(gr, pen, cx, cy, s.gap, 0, s.gap + half, 0);
}

void DrawUpChevron(Graphics& gr, const Settings& s, Color c, float penW, float cx, float cy) {
    Pen pen(c, penW);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    const float hw = s.size * 0.5f, hh = s.size * 0.35f;
    PointF points[3] = {{cx - hw, cy + hh}, {cx, cy - hh}, {cx + hw, cy + hh}};
    gr.DrawLines(&pen, points, 3);
}

void DrawSplitChevron(Graphics& gr, const Settings& s, Color c, float penW, float cx, float cy) {
    Pen pen(c, penW);
    pen.SetLineJoin(Gdiplus::LineJoinRound);
    const float hw = s.size * 0.5f, hh = s.size * 0.35f;
    const float a = std::max(s.gap, 0.0f) / 2;
    PointF left[3] = {{cx - a - hw, cy - hh}, {cx - a, cy}, {cx - a - hw, cy + hh}};
    PointF right[3] = {{cx + a + hw, cy - hh}, {cx + a + hw, cy}, {cx + a + hw, cy + hh}};
    gr.DrawLines(&pen, left, 3);
    gr.DrawLines(&pen, right, 3);
}

float DotExtent(const Settings& s, float) {
    return std::max(s.size + (s.outline ? 2.0f * s.outlineThickness : 0.0f), 2.0f) * 0.5f;
}
float CrossExtent(const Settings& s, float outerPen) {
    return std::max(s.gap + s.size, outerPen * 0.5f) + outerPen * 0.5f;
}
float DotCrossExtent(const Settings& s, float outerPen) {
    const float dotRadius = std::max(outerPen, 2.0f) * 0.5f;
    return std::max(s.gap + s.size * 0.5f, dotRadius) + outerPen * 0.5f;
}
float UpChevronExtent(const Settings& s, float outerPen) {
    return s.size * 0.5f + outerPen * 0.5f;
}
float SplitChevronExtent(const Settings& s, float outerPen) {
    return std::max(std::max(s.gap, 0.0f) * 0.5f + s.size * 0.5f,
                    s.size * 0.35f) + outerPen * 0.5f;
}

const CrosshairPreset kPresets[] = {
    {0, S_NAME0, DrawDot, DotExtent},
    {1, S_NAME1, DrawCross, CrossExtent},
    {2, S_NAME2, DrawDotCross, DotCrossExtent},
    {3, S_NAME3, DrawUpChevron, UpChevronExtent},
    {4, S_NAME4, DrawSplitChevron, SplitChevronExtent}
};
}

const CrosshairPreset* GetCrosshairPresets() { return kPresets; }
size_t CrosshairPresetCount() { return sizeof(kPresets) / sizeof(kPresets[0]); }

const CrosshairPreset* FindCrosshairPreset(int id) {
    for (size_t i = 0; i < CrosshairPresetCount(); ++i)
        if (kPresets[i].id == id) return &kPresets[i];
    return nullptr;
}

} // namespace flicksight
