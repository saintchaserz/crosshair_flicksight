#pragma once

#include <windows.h> // должен идти раньше gdiplus.h
#include <objidl.h>  // IStream для gdiplus.h (WIN32_LEAN_AND_MEAN исключает COM-заголовки)
#include <gdiplus.h>
#include <memory>
#include <string>

namespace flicksight {

// Владение пользовательским PNG-прицелом (SRP: только загрузка/хранение bitmap).
class PngImage {
public:
    bool Load(const std::wstring& path);
    void Reset() { bmp_.reset(); }
    bool Loaded() const { return bmp_ != nullptr; }

    Gdiplus::Bitmap* Get() const { return bmp_.get(); }

private:
    std::unique_ptr<Gdiplus::Bitmap> bmp_;
};

} // namespace flicksight
