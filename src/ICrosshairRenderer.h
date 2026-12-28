#pragma once

#include <windows.h>

namespace flicksight {

class ICrosshairRenderer {
public:
    virtual ~ICrosshairRenderer() = default;
    virtual void Render(HWND overlay, bool visible, HMONITOR monitor = nullptr) const = 0;
};

} // namespace flicksight
