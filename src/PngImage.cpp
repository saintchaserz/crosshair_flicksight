#include "PngImage.h"

#include <cstdint>
#include <cstring>

namespace flicksight {


bool PngImage::Load(const std::wstring& path) {
    constexpr std::uint64_t kMaxPixels = 16ULL * 1024ULL * 1024ULL;
    constexpr long long kMaxFileBytes = 64LL * 1024LL * 1024LL; // 64 МБ — потолок файла

    // 1. Дешёвая проверка размера файла и что это вообще файл, а не папка.
    WIN32_FILE_ATTRIBUTE_DATA attr{};
    if (!GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &attr))
        return false;
    if (attr.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        return false;
    const long long fileSize =
        (static_cast<long long>(attr.nFileSizeHigh) << 32) | attr.nFileSizeLow;
    if (fileSize < 24 || fileSize > kMaxFileBytes)
        return false;

    // 2. Читаем только заголовок PNG (24 байта) и достаём IHDR-размеры до GDI+.
    UINT hdrW = 0, hdrH = 0;
    {
        HANDLE f = CreateFileW(path.c_str(), GENERIC_READ, FILE_SHARE_READ,
                               nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (f == INVALID_HANDLE_VALUE)
            return false;

        unsigned char hdr[24]{};
        DWORD readBytes = 0;
        const BOOL ok = ReadFile(f, hdr, sizeof(hdr), &readBytes, nullptr);
        CloseHandle(f);

        // Сигнатура PNG: 89 50 4E 47 0D 0A 1A 0A, тип первого чанка по смещению 12 — "IHDR".
        static constexpr unsigned char kSig[8] =
            {0x89, 'P', 'N', 'G', 0x0D, 0x0A, 0x1A, 0x0A};
        if (!ok || readBytes != sizeof(hdr) ||
            std::memcmp(hdr, kSig, 8) != 0 ||
            std::memcmp(hdr + 12, "IHDR", 4) != 0)
            return false;

        auto be32 = [](const unsigned char* p) -> UINT {
            return (static_cast<UINT>(p[0]) << 24) |
                   (static_cast<UINT>(p[1]) << 16) |
                   (static_cast<UINT>(p[2]) << 8)  |
                    static_cast<UINT>(p[3]);
        };
        hdrW = be32(hdr + 16);
        hdrH = be32(hdr + 20);
    }

    constexpr UINT kMaxSide = 4096;

    if (hdrW == 0 || hdrH == 0 || hdrW > kMaxSide || hdrH > kMaxSide ||
        static_cast<std::uint64_t>(hdrW) * hdrH > kMaxPixels)
        return false;

    // 3. Только теперь отдаём файл декодеру GDI+.
    std::unique_ptr<Gdiplus::Bitmap> src(
        Gdiplus::Bitmap::FromFile(path.c_str()));

    if (!src || src->GetLastStatus() != Gdiplus::Ok)
        return false;

    const UINT w = src->GetWidth();
    const UINT h = src->GetHeight();
    // Повторная проверка фактических размеров декодированного изображения:
    // защищает на случай, если декодер вернул данные, отличные от заголовка.
    if (w == 0 || h == 0 || w > kMaxSide || h > kMaxSide ||
        static_cast<std::uint64_t>(w) * static_cast<std::uint64_t>(h) > kMaxPixels)
        return false;

    auto copy = std::make_unique<Gdiplus::Bitmap>(
        static_cast<INT>(w), static_cast<INT>(h),
        PixelFormat32bppPARGB);

    if (!copy || copy->GetLastStatus() != Gdiplus::Ok)
        return false;

    {
        Gdiplus::Graphics graphics(copy.get());
        graphics.SetInterpolationMode(
            Gdiplus::InterpolationModeHighQualityBicubic);

        graphics.DrawImage(
            src.get(), 0, 0,
            static_cast<INT>(w), static_cast<INT>(h));

        if (graphics.GetLastStatus() != Gdiplus::Ok)
            return false;
    }

    // src здесь разрушается, и исходный PNG-файл больше не удерживается.
    bmp_ = std::move(copy);
    return true;
}

} // namespace flicksight
