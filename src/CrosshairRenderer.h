#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

#include "ICrosshairRenderer.h"
#include "PngImage.h"
#include "Settings.h"

namespace flicksight {

class CrosshairRenderer final : public ICrosshairRenderer {
public:
    CrosshairRenderer(const Settings& settings, const PngImage& png);
    void Render(HWND overlay, bool visible, HMONITOR monitor = nullptr) const override;

private:
    void ComputeExtent(int& w, int& h) const;
    void PngTargetSize(float& dw, float& dh) const;
    static void ScreenCenter(HWND overlay, HMONITOR monitor, int& cx, int& cy);

    const Settings& settings_;
    const PngImage& png_;
};

} // namespace flicksight
