#include "UiTheme.h"

#include "UiIds.h"

namespace flicksight {

bool UiTheme::Create(HINSTANCE inst) {
    // шрифты дизайна: Segoe UI для текста, Consolas для техно-лейблов
    fontUI = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                         OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                         DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    fontMono = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
    fontHead = CreateFontW(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                           OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                           DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
    bgBrush = CreateSolidBrush(kBg);
    iconApp = LoadIconW(inst, MAKEINTRESOURCEW(IDI_FLICK));
    iconTray = (HICON)LoadImageW(inst, MAKEINTRESOURCEW(IDI_FLICK), IMAGE_ICON,
                                 GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                 LR_DEFAULTCOLOR);

    return fontUI && fontMono && fontHead && bgBrush && iconApp && iconTray;
}

void UiTheme::Destroy() {
    DeleteObject(fontUI);
    DeleteObject(fontMono);
    DeleteObject(fontHead);
    DeleteObject(bgBrush);
    // iconApp — разделяемая иконка из LoadIconW: НЕ уничтожаем,
    // она освобождается вместе с выгрузкой модуля.
    DestroyIcon(iconTray); // LoadImageW без LR_SHARED — наша копия, освобождаем сами
}

} // namespace flicksight
