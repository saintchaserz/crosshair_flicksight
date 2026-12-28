#pragma once

#include <windows.h>
#include <objidl.h>
#include <gdiplus.h>

namespace flicksight {

class GdiplusRuntime {
public:
    GdiplusRuntime() {
        Gdiplus::GdiplusStartupInput input;
        ok_ = Gdiplus::GdiplusStartup(&token_, &input, nullptr) == Gdiplus::Ok;
    }
    ~GdiplusRuntime() { if (ok_) Gdiplus::GdiplusShutdown(token_); }
    GdiplusRuntime(const GdiplusRuntime&) = delete;
    GdiplusRuntime& operator=(const GdiplusRuntime&) = delete;
    bool Ok() const { return ok_; }

private:
    ULONG_PTR token_ = 0;
    bool ok_ = false;
};

} // namespace flicksight
