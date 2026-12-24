#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <algorithm>
#include <memory>
#include <string>
#include <shlobj.h> // SHGetFolderPathW (CSIDL_APPDATA)

using Gdiplus::Bitmap;
using Gdiplus::Color;
using Gdiplus::ColorMatrix;
using Gdiplus::Graphics;
using Gdiplus::ImageAttributes;
using Gdiplus::Pen;
using Gdiplus::Rect;
using Gdiplus::SolidBrush;

// допустимые диапазоны в пикселях (шаг 0.1)
static constexpr float MIN_SIZE = 0.5f, MAX_SIZE = 200.0f;
static constexpr float MIN_TH = 0.1f, MAX_TH = 20.0f;
static constexpr float MIN_GAP = 0.0f, MAX_GAP = 100.0f;
static constexpr float MIN_OT = 0.1f, MAX_OT = 20.0f;
static constexpr float MIN_OFF = -2000.0f, MAX_OFF = 2000.0f;

struct Settings {
    int preset = 0; // 0 точка, 1 крест, 2 точка+крест, 3 шеврон вверх, 4 раздвоенный шеврон
    Color color{0, 255, 255, 255};
    float size = 3.0f;      // px
    float thickness = 1.0f; // px
    float gap = 1.0f;       // px
    int opacity = 100;
    bool outline = true;
    float othickness = 1.2f; // px
    Color ocolor{0, 0, 0, 0};
    float offX = 0.0f, offY = 0.0f; // px
    std::wstring pngPath;
};

static Settings g;
static HINSTANCE gInst;
static HWND gOv = nullptr, gPanel = nullptr;
static bool gVisible = true;
static std::unique_ptr<Bitmap> gPng;
static ULONG_PTR gGdiToken = 0;
static std::wstring gIniPath;
static const COLORREF FS_BG = RGB(0xF7, 0xF7, 0xF8);
static const COLORREF FS_FILL = RGB(0xC3, 0xC3, 0xC3); // подложка hover/выбранного
static const COLORREF FS_INK = RGB(0x32, 0x32, 0x32);
static const COLORREF FS_MUTE = RGB(0x18, 0x18, 0x1B);
static const COLORREF FS_LINE = RGB(0xC3, 0xC3, 0xC3);
static constexpr int FS_RAD = 0;
static HFONT gFontUI = nullptr, gFontMono = nullptr, gFontHead = nullptr, gFontBig = nullptr;
static HBRUSH gBgBrush = nullptr;
static HWND gHotBtn = nullptr;   // кнопка под курсором (hover-инверсия)
static HICON gIconApp = nullptr, gIconTray = nullptr;
static COLORREF gCust[16] = {
    0x00FFFFFF, 0x00000000, 0x000000FF, 0x0000FF00, 0x00FF0000, 0x0000FFFF, 0x00FF00FF, 0x00FFFF00,
    0x00808080, 0x00008000, 0x00800000, 0x00808000, 0x00008080, 0x00800080, 0x00C0C0C0, 0x00000080};

enum {
    ID_PRESET0 = 100, ID_PRESET5 = 105,
    ID_COLOR = 110,
    ID_TB_SIZE = 130, ID_ED_SIZE = 131, ID_TB_TH = 132, ID_ED_TH = 133,
    ID_TB_GAP = 134, ID_ED_GAP = 135, ID_TB_OP = 136, ID_ED_OP = 137,
    ID_CHK_OUT = 140, ID_TB_OT = 141, ID_OC_OUT = 142, ID_ED_OT = 143,
    ID_ED_X = 150, ID_XM = 151, ID_XP = 152, ID_ED_Y = 153, ID_YM = 154, ID_YP = 155,
    ID_PNG = 160, ID_RESET = 161, ID_LANG = 163,
    ID_ST_SIZE = 171, ID_ST_TH = 172, ID_ST_GAP = 173,
    ID_ST_OP = 174, ID_ST_OFFX = 175, ID_ST_OFFY = 176,
    ID_SEC1 = 181, ID_SEC2 = 182, ID_SEC3 = 183, ID_SEC4 = 184, ID_SEC5 = 185,
    IDI_FLICK = 1, // id иконки в ресурсах exe
    IDT_SAVE = 1,
    WM_TRAY = WM_APP + 1
};
enum { HK_CROSS = 1, HK_PANEL, HK_CENTER };

// ---------- локализация ----------
// кнопки — lowercase, техно-лейблы — UPPERCASE
enum Str {
    S_SIZE, S_THICK, S_GAP, S_OPACITY,
    S_OUTLINE_CHK, S_OFFX, S_OFFY,
    S_PNG_REMOVE, S_RESET,
    S_NAME0, S_NAME1, S_NAME2, S_NAME3, S_NAME4, S_COLOR_BTN, S_PNG_ADD,
    S_SEC1, S_SEC2, S_SEC3, S_SEC4, S_SEC5,
    S_TRAY_TIP, S_TRAY_TOGGLE, S_TRAY_PANEL, S_TRAY_EXIT,
    S_PANEL_TITLE, S_APP_TITLE,
    S_PNG_FILTER, S_PNG_DLG_TITLE, S_ERR_PNG, S_ERR_WINDOWS,
    S_ASK_REPLACE_PNG, S_ERR_HOTKEYS, S_ERR_HOTKEYS_HINT,
    S_COUNT
};
static const wchar_t* const RU[S_COUNT] = {
    L"размер, px", L"толщина, px",
    L"зазор, px", L"непрозрачность, %",
    L"вкл / выкл", L"X", L"Y",
    L"убрать png", L"сбросить",
    L"точка", L"крест с зазором", L"точка + крест",
    L"шеврон вверх", L"двойной шеврон", L"цвет…", L"добавить свой прицел (png) …",
    L"01 / прицел", L"02 / геометрия", L"03 / обводка", L"04 / смещение", L"05 / действия",
    L"flicksight", L"Показать / Скрыть прицел", L"Панель настроек", L"Выход",
    L"flicksight", L"flicksight",
    L"PNG-изображения (*.png)\0*.png\0", L"Выбор изображения прицела",
    L"Не удалось загрузить выбранный PNG-файл.", L"Не удалось создать окна приложения.",
    L"Заменить PNG-прицел на выбранную фигуру?",
    L"Не удалось зарегистрировать горячие клавиши:", L"возможно, они заняты другой программой."
};
static const wchar_t* const EN[S_COUNT] = {
    L"size, px", L"thickness, px",
    L"gap, px", L"opacity, %",
    L"on / off", L"X", L"Y",
    L"remove png", L"reset",
    L"dot", L"cross with gap", L"dot + crosshair",
    L"up chevron", L"split chevron", L"color…", L"add your own sight (png) …",
    L"01 / crosshair", L"02 / geometry", L"03 / outline", L"04 / offset", L"05 / actions",
    L"flicksight", L"Show / Hide crosshair", L"Settings panel", L"Exit",
    L"flicksight", L"flicksight",
    L"PNG images (*.png)\0*.png\0", L"Choose crosshair image",
    L"Failed to load the selected PNG file.", L"Failed to create application windows.",
    L"Replace the PNG crosshair with the selected shape?",
    L"Failed to register hotkeys:", L"they may be in use by another application."
};
static int gLang = 0; // 0 = RU, 1 = EN
static const wchar_t* T(int s) { return (gLang ? EN : RU)[s]; }

// слайдеры хранят десятые доли пикселя (int), поля ввода показывают px
static int PxToTb(float px) { return (int)(px * 10.0f + 0.5f); }
static void ParseEdit(int id); // определена ниже
static void SetEditFloat(int id, float v) {
    wchar_t s[32];
    swprintf_s(s, L"%.1f", v);
    SetDlgItemTextW(gPanel, id, s);
}

// ---------- INI ----------
static void BuildIniPath() {
    wchar_t buf[MAX_PATH];
    // настройки держим в %APPDATA% — рядом с exe запись может не удаваться
    // (нет прав на запись в Program Files и т.п.)
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf))) {
        gIniPath = buf;
        gIniPath += L"\\flicksight";
        CreateDirectoryW(gIniPath.c_str(), nullptr);
        gIniPath += L"\\crosshair.ini";
        return;
    }
    // фолбэк, если APPDATA недоступен: рядом с exe
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    gIniPath = buf;
    auto p = gIniPath.find_last_of(L"\\/");
    gIniPath.resize(p + 1);
    gIniPath += L"crosshair.ini";
}

static void SaveSettingsNow() {
    auto w = [&](const wchar_t* k, const std::wstring& v) {
        WritePrivateProfileStringW(L"crosshair", k, v.c_str(), gIniPath.c_str());
    };
    auto wi = [&](const wchar_t* k, int v) { w(k, std::to_wstring(v)); };
    wchar_t s[64];
    auto wf = [&](const wchar_t* k, float v) { swprintf_s(s, L"%.2f", v); w(k, s); };
    wi(L"preset", g.preset);
    wf(L"size", g.size); wf(L"thickness", g.thickness);
    wf(L"gap", g.gap); wi(L"opacity", g.opacity); wi(L"outline", g.outline ? 1 : 0);
    wf(L"othickness", g.othickness); wf(L"offx", g.offX); wf(L"offy", g.offY);
    swprintf_s(s, L"%d,%d,%d", (int)g.color.GetR(), (int)g.color.GetG(), (int)g.color.GetB());
    w(L"color", s);
    swprintf_s(s, L"%d,%d,%d", (int)g.ocolor.GetR(), (int)g.ocolor.GetG(), (int)g.ocolor.GetB());
    w(L"ocolor", s);
    w(L"png", g.pngPath);
    wi(L"lang", gLang);
}

static void LoadSettings() {
    auto gi = [&](const wchar_t* k, int d) {
        return (int)GetPrivateProfileIntW(L"crosshair", k, d, gIniPath.c_str());
    };
    g.preset = std::clamp(gi(L"preset", 0), 0, 5);
    auto gf = [&](const wchar_t* k, float d) {
        wchar_t s[64] = {};
        GetPrivateProfileStringW(L"crosshair", k, L"", s, 64, gIniPath.c_str());
        if (!s[0]) return d;
        return (float)wcstod(s, nullptr);
    };
    g.size = std::clamp(gf(L"size", 3.0f), MIN_SIZE, MAX_SIZE);
    g.thickness = std::clamp(gf(L"thickness", 1.0f), MIN_TH, MAX_TH);
    g.gap = std::clamp(gf(L"gap", 1.0f), MIN_GAP, MAX_GAP);
    g.opacity = std::clamp(gi(L"opacity", 100), 0, 100);
    g.outline = gi(L"outline", 1) != 0;
    g.othickness = std::clamp(gf(L"othickness", 1.2f), MIN_OT, MAX_OT);
    g.offX = std::clamp(gf(L"offx", 0.0f), MIN_OFF, MAX_OFF);
    g.offY = std::clamp(gf(L"offy", 0.0f), MIN_OFF, MAX_OFF);
    auto gc = [&](const wchar_t* k, Color def) {
        wchar_t s[64] = {};
        GetPrivateProfileStringW(L"crosshair", k, L"", s, 64, gIniPath.c_str());
        if (!s[0]) return def;
        int r = 0, gg = 0, b = 0;
        swscanf_s(s, L"%d,%d,%d", &r, &gg, &b);
        return Color(255, (BYTE)std::clamp(r, 0, 255), (BYTE)std::clamp(gg, 0, 255),
                     (BYTE)std::clamp(b, 0, 255));
    };
    g.color = gc(L"color", Color(0, 255, 255, 255));
    g.ocolor = gc(L"ocolor", Color(255, 0, 0, 0));
    wchar_t ps[MAX_PATH] = {};
    GetPrivateProfileStringW(L"crosshair", L"png", L"", ps, MAX_PATH, gIniPath.c_str());
    g.pngPath = ps;
    // язык по умолчанию — язык системы; выбор пользователя хранится в ini
    int defLang = PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ENGLISH ? 1 : 0;
    gLang = gi(L"lang", defLang) != 0;
}

static bool LoadPng(const std::wstring& path) {
    std::unique_ptr<Bitmap> b(Bitmap::FromFile(path.c_str()));
    if (!b || b->GetLastStatus() != Gdiplus::Ok) return false;
    gPng = std::move(b);
    return true;
}

// ---------- отрисовка crosshair ----------
// все координаты — float, шаг 0.1 px; рисуем со сглаживанием в пространстве SSx
static void DrawShape(Graphics& gr, Color c, float penW, float cx, float cy) {
    Pen p(c, penW);
    float gap = g.gap, size = g.size;
    auto line = [&](float x1, float y1, float x2, float y2) {
        gr.DrawLine(&p, cx + x1, cy + y1, cx + x2, cy + y2);
    };
    auto dot = [&]() {
        float d = std::max(penW, 2.0f);
        gr.DrawEllipse(&p, cx - d / 2, cy - d / 2, d, d);
    };
    switch (g.preset) {
    case 0: {
        float d = std::max(g.size + penW - g.thickness, 2.0f);
        SolidBrush br(c);
        gr.FillEllipse(&br, cx - d / 2, cy - d / 2, d, d);
        break;
    }
    case 1:
        line(0, -gap, 0, -gap - size); line(0, gap, 0, gap + size);
        line(-gap, 0, -gap - size, 0); line(gap, 0, gap + size, 0);
        break;
    case 2:
        dot();
        line(0, -gap, 0, -gap - size / 2); line(0, gap, 0, gap + size / 2);
        line(-gap, 0, -gap - size / 2, 0); line(gap, 0, gap + size / 2, 0);
        break;
    case 3: { // шеврон вверх (∧)
        float hw = size * 0.5f, hh = size * 0.35f;
        line(-hw, hh, 0, -hh); line(0, -hh, hw, hh);
        break;
    }
    case 4:  // раздвоенный шеврон (><): зазор — между вершинами
        float hw = size * 0.5f, hh = size * 0.35f, a = std::max(gap, 0.0f) / 2;
        line(-a - hw, -hh, -a, 0); line(-a - hw, hh, -a, 0);
        line(a + hw, -hh, a, 0); line(a + hw, hh, a, 0);
        break;
    }
}

// итоговый размер PNG в px (вписываем в квадрат g.size)
static void PngTargetSize(float& dw, float& dh) {
    int pw = gPng->GetWidth(), ph = gPng->GetHeight();
    float sc = std::min(g.size / pw, g.size / ph);
    dw = pw * sc;
    dh = ph * sc;
}

// центр монитора, на котором сейчас находится оверлей (не всегда главного!)
static void ScreenCenter(int& cx, int& cy) {
    HMONITOR mon = MonitorFromWindow(gOv, MONITOR_DEFAULTTOPRIMARY);
    MONITORINFO mi{ sizeof(mi) };
    if (GetMonitorInfoW(mon, &mi)) {
        cx = (mi.rcMonitor.left + mi.rcMonitor.right) / 2;
        cy = (mi.rcMonitor.top + mi.rcMonitor.bottom) / 2;
    } else {
        cx = GetSystemMetrics(SM_CXSCREEN) / 2;
        cy = GetSystemMetrics(SM_CYSCREEN) / 2;
    }
}

static void ComputeExtent(int& w, int& h) {
    if (gPng) {
        float dw, dh;
        PngTargetSize(dw, dh);
        w = (int)ceilf(dw) + 4;
        h = (int)ceilf(dh) + 4;
        return;
    }
    float radius = 4.0f;
    switch (g.preset) {
    case 0: radius = std::max(g.size / 2, 0.5f); break;
    case 1: case 5: radius = g.gap + g.size; break;
    case 2: radius = g.gap + g.size / 2; break;
    case 3: radius = g.size * 0.5f; break;
    case 4: radius = g.gap / 2 + g.size * 0.5f; break;
    }
    radius += g.outline ? 2 * g.othickness : 0;
    w = h = (int)ceilf(2 * radius) + 4;
}

static void RenderOverlay() {
    if (!gOv || !gVisible) return;
    int w, h;
    ComputeExtent(w, h);
    // суперсэмплинг: рисуем в SSx разрешении и ужимаем bicubic — дробные
    // (0.1 px) размеры/смещения выглядят плавно, без "ступенек" и мерцания
    constexpr int SS = 4;
    Bitmap ss(w * SS, h * SS, PixelFormat32bppPARGB);
    Graphics gr(&ss);
    gr.SetSmoothingMode(Gdiplus::SmoothingModeAntiAlias);
    gr.ScaleTransform((Gdiplus::REAL)SS, (Gdiplus::REAL)SS);
    int a = g.opacity * 255 / 100;
    // дробная часть смещения "запекается" внутрь bitmap — окно
    // позиционируется только по целым пикселям
    int ix = (int)floorf(g.offX), iy = (int)floorf(g.offY);
    float fx = g.offX - ix, fy = g.offY - iy;
    float cx = w / 2.0f + fx, cy = h / 2.0f + fy;
    if (gPng) {
        int pw = gPng->GetWidth(), ph = gPng->GetHeight();
        float dw, dh;
        PngTargetSize(dw, dh);
        ColorMatrix cm{};
        cm.m[3][3] = (Gdiplus::REAL)a / 255.0f;
        ImageAttributes ia;
        ia.SetColorMatrix(&cm);
        gr.DrawImage(gPng.get(), Gdiplus::RectF(cx - dw / 2, cy - dh / 2, dw, dh),
                     0, 0, (Gdiplus::REAL)pw, (Gdiplus::REAL)ph,
                     Gdiplus::UnitPixel, &ia);
    } else {
        Color c((BYTE)a, g.color.GetR(), g.color.GetG(), g.color.GetB());
        if (g.outline) {
            Color oc((BYTE)a, g.ocolor.GetR(), g.ocolor.GetG(), g.ocolor.GetB());
            DrawShape(gr, oc, g.thickness + 2 * g.othickness, cx, cy);
        }
        DrawShape(gr, c, g.thickness, cx, cy);
    }
    gr.Flush();
    Bitmap bmp(w, h, PixelFormat32bppPARGB);
    Graphics gf(&bmp);
    gf.SetInterpolationMode(Gdiplus::InterpolationModeHighQualityBicubic);
    gf.DrawImage(&ss, Rect(0, 0, w, h), 0, 0, w * SS, h * SS, Gdiplus::UnitPixel);
    gf.Flush();
    HBITMAP hb = nullptr;
    bmp.GetHBITMAP(Color(0, 0, 0, 0), &hb);
    HDC sdc = GetDC(nullptr);
    HDC mdc = CreateCompatibleDC(sdc);
    HBITMAP old = (HBITMAP)SelectObject(mdc, hb);
    int scx, scy;
    ScreenCenter(scx, scy);
    POINT pt{ scx + ix - w / 2, scy + iy - h / 2 };
    SIZE sz{ w, h };
    POINT src{ 0, 0 };
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(gOv, sdc, &pt, &sz, mdc, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    ReleaseDC(nullptr, sdc);
    DeleteObject(hb);
}

// рендерим сразу, а вот INI пишем с дебаунсом: во время драга слайдера
// Changed() вызывается до ~100 раз/сек и писать файл на каждый тик незачем
// (лишний I/O во время игры). Все "важные" пути — выход, выключение ПК —
// сохраняют немедленно, см. WM_QUERYENDSESSION/WM_DESTROY
static void Changed() {
    RenderOverlay();
    SetTimer(gPanel, IDT_SAVE, 400, nullptr);
}

static void ToggleCrosshair() {
    gVisible = !gVisible;
    ShowWindow(gOv, gVisible ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (gVisible) RenderOverlay();
}

static void TogglePanel() {
    if (IsWindowVisible(gPanel)) {
        ShowWindow(gPanel, SW_HIDE);
    } else {
        ShowWindow(gPanel, SW_SHOW);
        SetForegroundWindow(gPanel);
    }
}

static void ResetSettings() {
    g.preset = 0;
    g.color = Color(0, 255, 255, 255);
    g.size = 3.0f; g.thickness = 1.0f; g.gap = 1.0f; g.opacity = 100;
    g.outline = true; g.othickness = 1.2f; g.ocolor = Color(0, 0, 0, 0);
    g.offX = 0; g.offY = 0; g.pngPath.clear();
    gPng.reset();
}

// ---------- панель настроек ----------
static LRESULT CALLBACK BtnProc(HWND, UINT, WPARAM, LPARAM, UINT_PTR, DWORD_PTR);

static HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
               int id) {
    HWND c = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE, x, y, w, h, gPanel,
                             (HMENU)(INT_PTR)id, gInst, nullptr);
    if (wcscmp(cls, L"BUTTON") == 0)
        SetWindowSubclass(c, BtnProc, 0, 0); // hover-подсветка
    SendMessageW(c, WM_SETFONT, (WPARAM)gFontUI, TRUE);
    return c;
}

// hover-эффект у owner-draw кнопок: система сама их не подсвечивает,
// поэтому следим за курсором сами
static LRESULT CALLBACK BtnProc(HWND h, UINT m, WPARAM w, LPARAM l, UINT_PTR, DWORD_PTR) {
    if (m == WM_MOUSEMOVE) {
        if (gHotBtn != h) {
            HWND old = gHotBtn;
            gHotBtn = h;
            if (old) InvalidateRect(old, nullptr, TRUE);
            InvalidateRect(h, nullptr, TRUE);
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
        }
    } else if (m == WM_MOUSELEAVE && gHotBtn == h) {
        gHotBtn = nullptr;
        InvalidateRect(h, nullptr, TRUE);
    }
    return DefSubclassProc(h, m, w, l);
}

// рамка + подложка скруглённой кнопки; active — серая подложка вместо фона
static void FrameInk(HDC dc, const RECT& r, bool active) {
    HBRUSH bg = CreateSolidBrush(active ? FS_FILL : FS_BG);
    FillRect(dc, &r, bg);
    DeleteObject(bg);

    HBRUSH ink = CreateSolidBrush(FS_INK);
    FrameRect(dc, &r, ink); // внешний контур 1 px по всем 4 сторонам
    if (active) {
        RECT inner = r;
        InflateRect(&inner, -1, -1);
        FrameRect(dc, &inner, ink); // второй внутренний контур 1 px — итого ровные 2 px везде
    }
    DeleteObject(ink);
}

// кнопка: единый радиус 6px; hover/выбранная — серая подложка + чёткая рамка
static void DrawPush(DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    // фон контрола стирается системной серой кистью — перекрываем фоном сами,
    // иначе остаются «серые углы» и призраки старого текста после смены языка
    FillRect(dc, &r, gBgBrush);
    bool active = (d->itemState & ODS_SELECTED) || gHotBtn == d->hwndItem;
    FrameInk(dc, r, active);
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, FS_INK);
    HGDIOBJ oldF = SelectObject(dc, gFontUI);
    DrawTextW(dc, buf, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldF);
    // if (d->itemState & ODS_FOCUS) DrawFocusRect(dc, &r);
}

// второстепенное текстовое действие: без рамки, серый текст, hover — графит
static void DrawGhost(DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, gBgBrush);
    bool hot = gHotBtn == d->hwndItem;
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, hot ? FS_INK : FS_MUTE);
    HGDIOBJ oldF = SelectObject(dc, gFontUI);
    DrawTextW(dc, buf, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldF);
    // if (d->itemState & ODS_FOCUS) DrawFocusRect(dc, &r);
}

// кнопка-индикатор цвета: текст слева, цветной квадрат 12px с рамкой справа
static void DrawColorBtn(DRAWITEMSTRUCT* d, Color c) {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, gBgBrush);
    FrameInk(dc, r, gHotBtn == d->hwndItem);
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, FS_INK);
    HGDIOBJ oldF = SelectObject(dc, gFontUI);
    RECT tr = r;
    tr.left += 12;
    tr.right -= 24;
    DrawTextW(dc, buf, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT ir{ r.right - 22, (r.top + r.bottom) / 2 - 6, r.right - 10, (r.top + r.bottom) / 2 + 6 };
    HBRUSH cb = CreateSolidBrush(RGB(c.GetR(), c.GetG(), c.GetB()));
    FillRect(dc, &ir, cb);
    DeleteObject(cb);
    HBRUSH ink = CreateSolidBrush(FS_INK);
    FrameRect(dc, &ir, ink);
    DeleteObject(ink);
    SelectObject(dc, oldF);
    // if (d->itemState & ODS_FOCUS) DrawFocusRect(dc, &r);
}

// выбранная пилюля: та же инверсия, состояние приходит из данных (не из системы)
static void DrawPill(DRAWITEMSTRUCT* d, bool selected) {
    d->itemState = (d->itemState & ~ODS_SELECTED) | (selected ? ODS_SELECTED : 0);
    DrawPush(d);
}

// секционный заголовок: uppercase-моно + тонкая линия до правого края
static void DrawSection(DRAWITEMSTRUCT* d) {
    HDC dc = d->hDC;
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    RECT r = d->rcItem;
    FillRect(dc, &r, gBgBrush);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, FS_MUTE);
    HGDIOBJ oldF = SelectObject(dc, gFontHead);
    DrawTextW(dc, buf, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SIZE ts;
    GetTextExtentPointW(dc, buf, lstrlenW(buf), &ts);
    HPEN pen = CreatePen(PS_SOLID, 1, FS_LINE);
    HPEN oldP = (HPEN)SelectObject(dc, pen);
    int cy = (r.top + r.bottom) / 2 + 1;
    MoveToEx(dc, r.left + ts.cx + 8, cy, nullptr);
    LineTo(dc, r.right, cy);
    SelectObject(dc, oldP);
    DeleteObject(pen);
    SelectObject(dc, oldF);
}


// поля ввода: Enter применяет значение сразу; рамка со скруглением 6px
// рисуется вместо стандартного WS_BORDER
static LRESULT CALLBACK EditSubclassProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                         UINT_PTR, DWORD_PTR dwRefData) {
    if (m == WM_GETDLGCODE) {
        // Разрешаем полю ввода самому получать нажатие Enter (VK_RETURN),
        // чтобы IsDialogMessageW не перехватывал его в wWinMain
        return DefSubclassProc(h, m, w, l) | DLGC_WANTALLKEYS;
    }
    if (m == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        int dir = (delta > 0) ? 1 : -1;
        int id = GetDlgCtrlID(h);

        // Если у поля есть парный ползунок (в вашем enum его ID всегда на 1 меньше: 130 и 131, 132 и 133 и т.д.)
        int tbId = 0;
            switch (id) {
            case ID_ED_SIZE: tbId = ID_TB_SIZE; break;
            case ID_ED_TH:   tbId = ID_TB_TH;   break;
            case ID_ED_GAP:  tbId = ID_TB_GAP;  break;
            case ID_ED_OP:   tbId = ID_TB_OP;   break;
            case ID_ED_OT:   tbId = ID_TB_OT;   break;
        }

        if (tbId) {
            HWND tb = GetDlgItem(GetParent(h), tbId);
            int pos = (int)SendMessageW(tb, TBM_GETPOS, 0, 0) + dir;
            int mn = (int)SendMessageW(tb, TBM_GETRANGEMIN, 0, 0);
            int mx = (int)SendMessageW(tb, TBM_GETRANGEMAX, 0, 0);
            pos = std::clamp(pos, mn, mx);
            SendMessageW(tb, TBM_SETPOS, TRUE, pos);
            SendMessageW(GetParent(h), WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, pos), (LPARAM)tb);
        } else if (id == ID_ED_X || id == ID_ED_Y) {
            // Для X и Y ползунков нет — меняем значение напрямую на 0.1 px
            float& val = (id == ID_ED_X) ? g.offX : g.offY;
            val = std::clamp(roundf((val + dir * 0.1f) * 10.0f) / 10.0f, MIN_OFF, MAX_OFF);
            SetEditFloat(id, val);
            Changed();
        }
        return 0;
    }
    if (m == WM_NCCALCSIZE && w) {
        RECT& rc = ((NCCALCSIZE_PARAMS*)l)->rgrc[0];
        rc.left += 2;
        rc.right -= 2;
        rc.top += (int)dwRefData; // индивидуальный отступ сверху для каждого поля
        rc.bottom -= 2;
        return 0;
    }
    if (m == WM_NCPAINT) {
        RECT wr;
        GetWindowRect(h, &wr);
        OffsetRect(&wr, -wr.left, -wr.top);
        HDC dc = GetWindowDC(h);
        FillRect(dc, &wr, gBgBrush);
        HPEN pen = CreatePen(PS_SOLID, 1, FS_INK);
        HGDIOBJ op = SelectObject(dc, pen);
        HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, 0, 0, wr.right - 1, wr.bottom - 1, FS_RAD * 2, FS_RAD * 2);
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(pen);
        ReleaseDC(h, dc);
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        ParseEdit(GetDlgCtrlID(h));
        // ParseEdit переписывает текст (SetDlgItemTextW сбрасывает каретку
        // в начало) — возвращаем каретку в конец, к месту редактирования
        int len = GetWindowTextLengthW(h);
        SendMessageW(h, EM_SETSEL, len, len);
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

static LRESULT CALLBACK TbWheelProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                    UINT_PTR, DWORD_PTR) {
    if (m == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        int step = (delta > 0) ? 1 : -1; // вверх = +0.1 px (или +1%), вниз = -0.1 px
        int pos = (int)SendMessageW(h, TBM_GETPOS, 0, 0) + step;
        int mn = (int)SendMessageW(h, TBM_GETRANGEMIN, 0, 0);
        int mx = (int)SendMessageW(h, TBM_GETRANGEMAX, 0, 0);
        pos = std::clamp(pos, mn, mx);
        SendMessageW(h, TBM_SETPOS, TRUE, pos);
        // уведомляем панель, чтобы обновились число в поле ввода и сам прицел
        SendMessageW(GetParent(h), WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, pos), (LPARAM)h);
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}


static void BuildPanel() {
    Mk(L"STATIC", T(S_SEC1), SS_OWNERDRAW, 9, 5, 338, 16, ID_SEC1);
    // пресеты — сетка 3 колонки × 2 ряда; выбранная подсвечивается серой подложкой
    for (int i = 0; i < 5; i++)
        Mk(L"BUTTON", T(S_NAME0 + i), BS_OWNERDRAW | WS_TABSTOP,
           9 + (i % 3) * 114, 27 + (i / 3) * 32, 110, 28, ID_PRESET0 + i);
    Mk(L"BUTTON", T(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 237, 59, 110, 28, ID_COLOR);
    Mk(L"BUTTON", T(S_PNG_ADD), BS_OWNERDRAW | WS_TABSTOP, 9, 91, 338, 28, ID_PNG);

    // слайдеры работают в десятых долях пикселя; диапазоны — из констант
    struct Row { const wchar_t* label; int idTb, idEd, mn, mx; };
    Row rows[4] = {{T(S_SIZE), ID_TB_SIZE, ID_ED_SIZE, (int)(MIN_SIZE * 10), (int)(MAX_SIZE * 10)},
                   {T(S_THICK), ID_TB_TH, ID_ED_TH, (int)(MIN_TH * 10), (int)(MAX_TH * 10)},
                   {T(S_GAP), ID_TB_GAP, ID_ED_GAP, (int)(MIN_GAP * 10), (int)(MAX_GAP * 10)},
                   {T(S_OPACITY), ID_TB_OP, ID_ED_OP, 0, 100}};
    const int stIds[4] = {ID_ST_SIZE, ID_ST_TH, ID_ST_GAP, ID_ST_OP};


    Mk(L"STATIC", T(S_SEC2), SS_OWNERDRAW, 9, 125, 338, 16, ID_SEC2);
    for (int i = 0; i < 4; i++) {
        int y = 144 + i * 44;
        HWND st = Mk(L"STATIC", rows[i].label, 0, 16, y, 250, 14, stIds[i]);
        SendMessageW(st, WM_SETFONT, (WPARAM)gFontMono, TRUE);
        HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 11, y + 16, 258, 20, rows[i].idTb);
        SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG(rows[i].mn, rows[i].mx));
        SendMessageW(tb, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
        SetWindowSubclass(tb, TbWheelProc, 0, 0);
        // ES_NUMBER убран: он запрещает ввод '.' — дробные значения не набрать
        HWND ed = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 273, y + 14, 76, 22,
                     rows[i].idEd);
        SendMessageW(ed, WM_SETFONT, (WPARAM)gFontMono, TRUE);
        SetWindowSubclass(ed, EditSubclassProc, 0, 3);
        SetWindowPos(ed, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    int y = 135 + 4 * 44;
    Mk(L"STATIC", T(S_SEC3), SS_OWNERDRAW, 9, y + 6, 338, 16, ID_SEC3);
    y += 29; // 418 — один ряд: чекбокс | цвет… | слайдер | инпут
    Mk(L"BUTTON", T(S_OUTLINE_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, y, 82, 28, ID_CHK_OUT);
    Mk(L"BUTTON", T(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 95, y, 82, 28, ID_OC_OUT);
    HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 182, y + 6, 87, 20, ID_TB_OT);
    SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG((int)(MIN_OT * 10), (int)(MAX_OT * 10)));
    SendMessageW(tb, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    SetWindowSubclass(tb, TbWheelProc, 0, 0);
    HWND ed = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 273, y + 4, 76, 22, ID_ED_OT);
    SendMessageW(ed, WM_SETFONT, (WPARAM)gFontMono, TRUE);
    SetWindowSubclass(ed, EditSubclassProc, 0, 3);
    SetWindowPos(ed, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);


    Mk(L"STATIC", T(S_SEC4), SS_OWNERDRAW, 9, y + 33, 338, 16, ID_SEC4);
    int yo = y + 58; // 484

    Mk(L"STATIC", T(S_OFFX), 0, 13, yo + 4, 13, 16, ID_ST_OFFX);
    HWND ex = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 28, yo, 70, 25, ID_ED_X);
    SendMessageW(ex, WM_SETFONT, (WPARAM)gFontMono, TRUE);
    SetWindowSubclass(ex, EditSubclassProc, 0, 5);
    SetWindowPos(ex, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 103, yo - 0, 26, 24, ID_XM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 133, yo - 0, 26, 24, ID_XP);

    Mk(L"STATIC", T(S_OFFY), 0, 170, yo + 4, 16, 16, ID_ST_OFFY);
    HWND ey = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 186, yo, 70, 25, ID_ED_Y);
    SendMessageW(ey, WM_SETFONT, (WPARAM)gFontMono, TRUE);
    SetWindowSubclass(ey, EditSubclassProc, 0, 5);
    SetWindowPos(ey, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 261, yo - 0, 26, 24, ID_YM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 291, yo - 0, 26, 24, ID_YP);

    Mk(L"STATIC", T(S_SEC5), SS_OWNERDRAW, 9, yo + 32, 338, 16, ID_SEC5);
    int yb = yo + 58; // 544 — выход из окна: системный крестик или трей
    Mk(L"BUTTON", L"ru | en", BS_OWNERDRAW | WS_TABSTOP, 9, yb, 76, 28, ID_LANG);
    Mk(L"BUTTON", T(S_RESET), BS_OWNERDRAW | WS_TABSTOP, 90, yb, 76, 28, ID_RESET);
}

static void SyncControls() {
    if (!gPanel) return;
    // пресеты и чекбокс — owner-draw: состояние в данных, перерисовка вручную
    for (int i = 0; i < 6; i++)
        InvalidateRect(GetDlgItem(gPanel, ID_PRESET0 + i), nullptr, TRUE);
    InvalidateRect(GetDlgItem(gPanel, ID_CHK_OUT), nullptr, TRUE);
    SendDlgItemMessageW(gPanel, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(g.size));
    SendDlgItemMessageW(gPanel, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(g.thickness));
    SendDlgItemMessageW(gPanel, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(g.gap));
    SendDlgItemMessageW(gPanel, ID_TB_OP, TBM_SETPOS, TRUE, g.opacity);
    SendDlgItemMessageW(gPanel, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(g.othickness));
    SetEditFloat(ID_ED_OT, g.othickness);
    SetEditFloat(ID_ED_SIZE, g.size);
    SetEditFloat(ID_ED_TH, g.thickness);
    SetEditFloat(ID_ED_GAP, g.gap);
    SetDlgItemInt(gPanel, ID_ED_OP, g.opacity, TRUE);
    SetEditFloat(ID_ED_X, g.offX);
    SetEditFloat(ID_ED_Y, g.offY);
    // цветные индикаторы показывают актуальные цвета
    InvalidateRect(GetDlgItem(gPanel, ID_COLOR), nullptr, TRUE);
    InvalidateRect(GetDlgItem(gPanel, ID_OC_OUT), nullptr, TRUE);
}

static void PickColor(bool outline) {
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = gPanel;
    cc.lpCustColors = gCust;
    Color c = outline ? g.ocolor : g.color;
    cc.rgbResult = RGB(c.GetR(), c.GetG(), c.GetB());
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        Color nc(255, GetRValue(cc.rgbResult), GetGValue(cc.rgbResult), GetBValue(cc.rgbResult));
        if (outline) g.ocolor = nc; else g.color = nc;
        Changed();
        // обновить индикатор цвета на кнопке
        InvalidateRect(GetDlgItem(gPanel, outline ? ID_OC_OUT : ID_COLOR), nullptr, TRUE);
    }
}

static void ParseEdit(int id) {
    wchar_t buf[32];
    if (!GetDlgItemTextW(gPanel, id, buf, 32)) return;

    // Заменяем любую запятую на точку перед разбором числа
    for (wchar_t* p = buf; *p; ++p) {
        if (*p == L',') *p = L'.';
    }

    wchar_t* end = nullptr;
    float v = (float)wcstod(buf, &end);
    // Теперь ввод вида "1,5" или "0,2" считается валидным
    bool valid = end != buf && (end == nullptr || *end == L'\0');
    if (valid) {
        switch (id) {
        case ID_ED_SIZE:
            g.size = std::clamp(v, MIN_SIZE, MAX_SIZE);
            SendDlgItemMessageW(gPanel, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(g.size));
            break;
        case ID_ED_TH:
            g.thickness = std::clamp(v, MIN_TH, MAX_TH);
            SendDlgItemMessageW(gPanel, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(g.thickness));
            break;
        case ID_ED_GAP:
            g.gap = std::clamp(v, MIN_GAP, MAX_GAP);
            SendDlgItemMessageW(gPanel, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(g.gap));
            break;
        case ID_ED_OP:
            g.opacity = std::clamp((int)v, 0, 100);
            SendDlgItemMessageW(gPanel, ID_TB_OP, TBM_SETPOS, TRUE, g.opacity);
            break;
        case ID_ED_OT:
            g.othickness = std::clamp(v, MIN_OT, MAX_OT);
            SendDlgItemMessageW(gPanel, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(g.othickness));
            break;
        case ID_ED_X: g.offX = std::clamp(v, MIN_OFF, MAX_OFF); break;
        case ID_ED_Y: g.offY = std::clamp(v, MIN_OFF, MAX_OFF); break;
        default: return;
        }
    }
    switch (id) {
    case ID_ED_SIZE: SetEditFloat(id, g.size); break;
    case ID_ED_TH: SetEditFloat(id, g.thickness); break;
    case ID_ED_GAP: SetEditFloat(id, g.gap); break;
    case ID_ED_OP: SetDlgItemInt(gPanel, id, g.opacity, TRUE); break;
    case ID_ED_OT: SetEditFloat(id, g.othickness); break;
    case ID_ED_X: SetEditFloat(id, g.offX); break;
    case ID_ED_Y: SetEditFloat(id, g.offY); break;
    default: return;
    }
    if (valid) Changed();
}

static bool AddPng() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = gPanel;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = T(S_PNG_FILTER);
    ofn.nFilterIndex = 1;
    ofn.lpstrTitle = T(S_PNG_DLG_TITLE);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return false;
    if (!LoadPng(path)) {
        MessageBoxW(gPanel, T(S_ERR_PNG), T(S_APP_TITLE), MB_ICONERROR | MB_OK);
        return false;
    }
    g.pngPath = path;
    Changed();
    return true;
}

// подпись кнопки PNG зависит от того, загружена ли картинка
static void UpdatePngButton() {
    SetDlgItemTextW(gPanel, ID_PNG, T(gPng ? S_PNG_REMOVE : S_PNG_ADD));
}

// при смене языка обновляем все подписи (BuildPanel вызывается один раз)
static void RefreshTexts() {
    if (!gPanel) return;
    SetWindowTextW(gPanel, T(S_PANEL_TITLE));
    SetDlgItemTextW(gPanel, ID_ST_SIZE, T(S_SIZE));
    SetDlgItemTextW(gPanel, ID_ST_TH, T(S_THICK));
    SetDlgItemTextW(gPanel, ID_ST_GAP, T(S_GAP));
    SetDlgItemTextW(gPanel, ID_ST_OP, T(S_OPACITY));
    SetDlgItemTextW(gPanel, ID_ST_OFFX, T(S_OFFX));
    SetDlgItemTextW(gPanel, ID_ST_OFFY, T(S_OFFY));
    for (int i = 0; i < 5; i++) {
        SetDlgItemTextW(gPanel, ID_SEC1 + i, T(S_SEC1 + i));
        InvalidateRect(GetDlgItem(gPanel, ID_SEC1 + i), nullptr, TRUE);
    }
    for (int i = 0; i < 5; i++) {
        SetDlgItemTextW(gPanel, ID_PRESET0 + i, T(S_NAME0 + i));
        InvalidateRect(GetDlgItem(gPanel, ID_PRESET0 + i), nullptr, TRUE);
    }
    SetDlgItemTextW(gPanel, ID_COLOR, T(S_COLOR_BTN));
    SetDlgItemTextW(gPanel, ID_OC_OUT, T(S_COLOR_BTN));
    SetDlgItemTextW(gPanel, ID_CHK_OUT, T(S_OUTLINE_CHK));
    InvalidateRect(GetDlgItem(gPanel, ID_CHK_OUT), nullptr, TRUE);
    SetDlgItemTextW(gPanel, ID_RESET, T(S_RESET));
    UpdatePngButton();
    // owner-draw контролы при смене текста сами не перерисовываются
    const int btns[] = {ID_LANG, ID_COLOR, ID_OC_OUT, ID_PNG, ID_RESET,
                        ID_XM, ID_XP, ID_YM, ID_YP};
    for (int id : btns)
        InvalidateRect(GetDlgItem(gPanel, id), nullptr, TRUE);
}

// ---------- процедуры окон ----------
static LRESULT CALLBACK OvProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_WINDOWPOSCHANGING: {
        // не даём другим topmost-окнам (играм) перекрыть прицел
        auto wp = (WINDOWPOS*)l;
        if (!(wp->flags & SWP_NOZORDER) && wp->hwndInsertAfter != HWND_TOPMOST)
            wp->hwndInsertAfter = HWND_TOPMOST;
        break;
    }
    case WM_DPICHANGED:    // смена масштаба монитора — пересчитываем позицию
    case WM_DISPLAYCHANGE: // смена разрешения/набора мониторов — то же
        RenderOverlay();
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

static void TrayRemove() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = gPanel;
    n.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &n);
}

static void TrayInit() {
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = gPanel;
    n.uID = 1;
    n.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    n.uCallbackMessage = WM_TRAY;
    n.hIcon = gIconTray;
    wcscpy_s(n.szTip, T(S_TRAY_TIP));
    Shell_NotifyIconW(NIM_ADD, &n);
}

static void TrayUpdateTip() { // подсказку трея тоже переводим
    NOTIFYICONDATAW n{};
    n.cbSize = sizeof(n);
    n.hWnd = gPanel;
    n.uID = 1;
    n.uFlags = NIF_TIP;
    wcscpy_s(n.szTip, T(S_TRAY_TIP));
    Shell_NotifyIconW(NIM_MODIFY, &n);
}

static LRESULT CALLBACK PanelProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        gPanel = h;
        BuildPanel();
        return 0;
    case WM_CLOSE:
        ShowWindow(h, SW_HIDE);
        return 0;
    case WM_HOTKEY:
        if (w == HK_CROSS) ToggleCrosshair();
        else if (w == HK_PANEL) TogglePanel();
        else if (w == HK_CENTER) {
            g.offX = g.offY = 0;
            SyncControls();
            RenderOverlay();
            SaveSettingsNow();
        }
        return 0;
    case WM_QUERYENDSESSION: // выключение/перезагрузка — сохраняемся сразу
        SaveSettingsNow();
        return TRUE;
    case WM_TRAY:
        if (l == WM_LBUTTONUP) { // левый клик — открыть окно настроек
            ShowWindow(h, SW_SHOW);
            SetForegroundWindow(h);
        } else if (l == WM_RBUTTONUP) {
            POINT p;
            GetCursorPos(&p);
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 1000, T(S_TRAY_TOGGLE));
            AppendMenuW(menu, MF_STRING, 1001, T(S_TRAY_PANEL));
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, 1002, T(S_TRAY_EXIT));
            SetForegroundWindow(h);
            TrackPopupMenu(menu, TPM_RIGHTBUTTON, p.x, p.y, 0, h, nullptr);
            DestroyMenu(menu);
            PostMessageW(h, WM_NULL, 0, 0);
        }
        return 0;
    case WM_TIMER:
        if (w == IDT_SAVE) {
            KillTimer(h, IDT_SAVE);
            SaveSettingsNow();
        }
        return 0;
    case WM_HSCROLL: {
        HWND tb = (HWND)l;
        int v = (int)SendMessageW(tb, TBM_GETPOS, 0, 0);
        switch (GetDlgCtrlID(tb)) {
        case ID_TB_SIZE: g.size = v / 10.0f; SetEditFloat(ID_ED_SIZE, g.size); break;
        case ID_TB_TH: g.thickness = v / 10.0f; SetEditFloat(ID_ED_TH, g.thickness); break;
        case ID_TB_GAP: g.gap = v / 10.0f; SetEditFloat(ID_ED_GAP, g.gap); break;
        case ID_TB_OP: g.opacity = v; SetDlgItemInt(h, ID_ED_OP, v, TRUE); break;
        case ID_TB_OT: g.othickness = v / 10.0f; SetEditFloat(ID_ED_OT, g.othickness); break;
        default: return 0;
        }
        if (GetFocus() == tb) SetFocus(h); // убираем пунктирную рамку фокуса вокруг ползунка
        InvalidateRect(tb, nullptr, FALSE); // перерисовываем весь ползунок целиком без шлейфа
        Changed();
        return 0;
    }

    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)l;
        int id = d->CtlID;
        if (id >= ID_SEC1 && id <= ID_SEC5) { DrawSection(d); return TRUE; }
        if (id >= ID_PRESET0 && id <= ID_PRESET5) { DrawPill(d, g.preset == id - ID_PRESET0); return TRUE; }
        if (id == ID_CHK_OUT) { DrawPill(d, g.outline); return TRUE; }
        if (id == ID_COLOR) { DrawColorBtn(d, g.color); return TRUE; }
        if (id == ID_OC_OUT) { DrawColorBtn(d, g.ocolor); return TRUE; }
        // if (id == ID_RESET) { DrawGhost(d); return TRUE; }
        DrawPush(d);
        return TRUE;
    }
       case WM_NOTIFY: {
        NMHDR* nm = (NMHDR*)l;
        if (nm->code == NM_CUSTOMDRAW) {
            NMCUSTOMDRAW* cd = (NMCUSTOMDRAW*)l;
            if (cd->dwDrawStage == CDDS_PREPAINT)
                return CDRF_NOTIFYITEMDRAW;
            if (cd->dwDrawStage == CDDS_ITEMPREPAINT) {
                HDC dc = cd->hdc;
                if (cd->dwItemSpec == TBCD_CHANNEL) {
                    // самоочистка: заливаем фоном весь канал — при перетаскивании
                    // бегунка стёртая область не оставляет следов
                    FillRect(dc, &cd->rc, gBgBrush);
                    // линия — строго через центр бегунка
                    RECT tr;
                    SendMessageW(nm->hwndFrom, TBM_GETTHUMBRECT, 0, (LPARAM)&tr);
                    int cy = (tr.top + tr.bottom) / 2;
                    HPEN pen = CreatePen(PS_SOLID, 1, FS_INK);
                    HPEN oldP = (HPEN)SelectObject(dc, pen);
                    MoveToEx(dc, cd->rc.left, cy, nullptr);
                    LineTo(dc, cd->rc.right, cy);
                    SelectObject(dc, oldP);
                    DeleteObject(pen);
                    return CDRF_SKIPDEFAULT;
                }
                    if (cd->dwItemSpec == TBCD_THUMB) {
                    RECT r = cd->rc;
                    // Сжимаем по вертикали на 2 px сверху и снизу — бегунок остаётся строго внутри
                    // области очистки Windows (шлейфов не будет), но становится аккуратнее по высоте
                    InflateRect(&r, 0, 0);
                    FillRect(dc, &cd->rc, gBgBrush); // самоочистка — без шлейфов при драге
                    HBRUSH br = CreateSolidBrush(FS_INK);
                    HGDIOBJ op = SelectObject(dc, GetStockObject(NULL_PEN));
                    HGDIOBJ ob = SelectObject(dc, br);
                    Rectangle(dc, r.left, r.top, r.right, r.bottom);
                    SelectObject(dc, op);
                    SelectObject(dc, ob);
                    DeleteObject(br);
                    return CDRF_SKIPDEFAULT;
                }


                if (cd->dwItemSpec == TBCD_TICS)
                    return CDRF_SKIPDEFAULT;
            }
        }
        break;
    }

    case WM_CTLCOLORSTATIC: // статики и каналы слайдеров — на белом
    case WM_CTLCOLOREDIT: {
        HDC dc = (HDC)w;
        SetTextColor(dc, FS_INK);
        SetBkColor(dc, FS_BG);
        return (LRESULT)gBgBrush;
    }
    case WM_COMMAND: {
        int id = LOWORD(w);
        int code = HIWORD(w);
        if (code == EN_KILLFOCUS && l) { ParseEdit(id); return 0; }
        if (id >= ID_PRESET0 && id <= ID_PRESET5) {
            // выбор фигуры больше не молча затирает загруженный PNG
            if (gPng && MessageBoxW(h, T(S_ASK_REPLACE_PNG),
                                    T(S_APP_TITLE), MB_YESNO | MB_ICONQUESTION) != IDYES)
                return 0;
            g.preset = id - ID_PRESET0;
            gPng.reset();
            g.pngPath.clear();
            UpdatePngButton();
            for (int i = 0; i < 6; i++)
                InvalidateRect(GetDlgItem(h, ID_PRESET0 + i), nullptr, TRUE);
            Changed();
        } else if (id == ID_COLOR) {
            PickColor(false);
        } else if (id == ID_OC_OUT) {
            PickColor(true);
        } else if (id == ID_CHK_OUT) { // owner-draw: переключаем сами
            g.outline = !g.outline;
            InvalidateRect(GetDlgItem(h, ID_CHK_OUT), nullptr, TRUE);
            Changed();
        } else if (id == ID_XM) { g.offX = std::max(g.offX - 0.1f, MIN_OFF); SetEditFloat(ID_ED_X, g.offX); Changed(); }
        else if (id == ID_XP) { g.offX = std::min(g.offX + 0.1f, MAX_OFF); SetEditFloat(ID_ED_X, g.offX); Changed(); }
        else if (id == ID_YM) { g.offY = std::max(g.offY - 0.1f, MIN_OFF); SetEditFloat(ID_ED_Y, g.offY); Changed(); }
        else if (id == ID_YP) { g.offY = std::min(g.offY + 0.1f, MAX_OFF); SetEditFloat(ID_ED_Y, g.offY); Changed(); }
        else if (id == ID_PNG) {
            if (gPng) {
                gPng.reset();
                g.pngPath.clear();
                UpdatePngButton();
                Changed();
            } else if (AddPng()) {
                UpdatePngButton();
            }
        } else if (id == ID_RESET) {
            ResetSettings();
            SyncControls();
            UpdatePngButton();
            Changed();
        } else if (id == ID_LANG) {
            gLang = !gLang;
            RefreshTexts();
            TrayUpdateTip();
            SaveSettingsNow();
        } else if (id == 1002) { // выход — из меню трея (в окне его нет)
            DestroyWindow(h);
        } else if (id == 1000) {
            ToggleCrosshair();
        } else if (id == 1001) {
            TogglePanel();
        }
        return 0;
    }
    case WM_DESTROY:
        KillTimer(h, IDT_SAVE);
        SaveSettingsNow();
        TrayRemove();
        UnregisterHotKey(h, HK_CROSS);
        UnregisterHotKey(h, HK_PANEL);
        UnregisterHotKey(h, HK_CENTER);
        gPng.reset();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------- точка входа ----------
int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    gInst = hInst;
    // один экземпляр: повторный запуск лишь показывает панель существующего
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\FlickSightSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(L"FlickPanel", nullptr);
        if (existing) {
            ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        }
        return 0;
    }
    Gdiplus::GdiplusStartupInput si;
    if (Gdiplus::GdiplusStartup(&gGdiToken, &si, nullptr) != Gdiplus::Ok) return 1;
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_BAR_CLASSES };
    InitCommonControlsEx(&ic);
    // шрифты и кисти дизайна: Segoe UI для текста, Consolas для техно-лейблов
    gFontUI = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                          OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                          DEFAULT_PITCH | FF_DONTCARE, L"Segoe UI");
    gFontMono = CreateFontW(-12, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
    gFontHead = CreateFontW(-14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                            OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                            DEFAULT_PITCH | FF_DONTCARE, L"Consolas");
    gBgBrush = CreateSolidBrush(FS_BG);
    gIconApp = LoadIconW(hInst, MAKEINTRESOURCEW(IDI_FLICK));
    gIconTray = (HICON)LoadImageW(hInst, MAKEINTRESOURCEW(IDI_FLICK), IMAGE_ICON,
                                  GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON),
                                  LR_DEFAULTCOLOR);
    BuildIniPath();
    // первый запуск (ini ещё нет) — показываем панель, дальше стартуем в трей
    bool firstRun = GetFileAttributesW(gIniPath.c_str()) == INVALID_FILE_ATTRIBUTES;
    LoadSettings();

    WNDCLASSW wc{};
    wc.lpfnWndProc = OvProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"FlickOv";
    RegisterClassW(&wc);
    gOv = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                          L"FlickOv", L"", WS_POPUP | WS_VISIBLE, 0, 0, 0, 0, nullptr, nullptr,
                          hInst, nullptr);

    WNDCLASSW pc{};
    pc.lpfnWndProc = PanelProc;
    pc.hInstance = hInst;
    pc.lpszClassName = L"FlickPanel";
    pc.hIcon = gIconApp;
    pc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pc.hbrBackground = gBgBrush;
    RegisterClassW(&pc);
    gPanel = CreateWindowW(L"FlickPanel", T(S_PANEL_TITLE),
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
                           380, 536, nullptr, nullptr, hInst, nullptr);
    if (gPanel) { // маленький значок для заголовка и Alt-Tab
        SendMessageW(gPanel, WM_SETICON, ICON_SMALL, (LPARAM)gIconTray);
        SendMessageW(gPanel, WM_SETICON, ICON_BIG, (LPARAM)gIconApp);
    }
    if (!gOv || !gPanel) {
        MessageBoxW(nullptr, T(S_ERR_WINDOWS), T(S_APP_TITLE), MB_ICONERROR | MB_OK);
        return 1;
    }
    ShowWindow(gPanel, firstRun ? SW_SHOW : SW_HIDE);
    UpdateWindow(gPanel);

    bool ok1 = RegisterHotKey(gPanel, HK_CROSS, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'G') != FALSE;
    bool ok2 = RegisterHotKey(gPanel, HK_PANEL, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'H') != FALSE;
    bool ok3 = RegisterHotKey(gPanel, HK_CENTER, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'C') != FALSE;
    if (!ok1 || !ok2 || !ok3) {
        std::wstring msg = T(S_ERR_HOTKEYS);
        if (!ok1) msg += L"\n• Ctrl+Alt+G";
        if (!ok2) msg += L"\n• Ctrl+Alt+H";
        if (!ok3) msg += L"\n• Ctrl+Alt+C";
        msg += L"\n\n";
        msg += T(S_ERR_HOTKEYS_HINT);
        MessageBoxW(gPanel, msg.c_str(), T(S_APP_TITLE), MB_ICONWARNING | MB_OK);
    }

    if (!g.pngPath.empty() && !LoadPng(g.pngPath)) g.pngPath.clear();
    SyncControls();
    UpdatePngButton();
    RenderOverlay();
    SetWindowPos(gOv, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    TrayInit();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // Tab-навигация по панели; Enter в полях по-прежнему ловит подкласс EDIT
        if (!IsDialogMessageW(gPanel, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    DeleteObject(gFontUI);
    DeleteObject(gFontMono);
    DeleteObject(gFontHead);
    DeleteObject(gBgBrush);
    DestroyIcon(gIconApp);
    DestroyIcon(gIconTray);
    Gdiplus::GdiplusShutdown(gGdiToken);
    return 0;
}




