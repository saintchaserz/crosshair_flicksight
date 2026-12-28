#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>
#include <cstddef>

namespace flicksight {

struct Settings;

struct CrosshairPreset {
    int id;
    int displayName;
    void (*draw)(Gdiplus::Graphics&, const Settings&, Gdiplus::Color,
                 float penWidth, float cx, float cy);
    float (*extent)(const Settings&, float outerPenWidth);
};

const CrosshairPreset* GetCrosshairPresets();
size_t CrosshairPresetCount();
const CrosshairPreset* FindCrosshairPreset(int id);

} // namespace flicksight
