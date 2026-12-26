#include "PngImage.h"

namespace flicksight {

bool PngImage::Load(const std::wstring& path) {
    std::unique_ptr<Gdiplus::Bitmap> bmp(Gdiplus::Bitmap::FromFile(path.c_str()));
    if (!bmp || bmp->GetLastStatus() != Gdiplus::Ok) return false;
    bmp_ = std::move(bmp);
    return true;
}

} // namespace flicksight
