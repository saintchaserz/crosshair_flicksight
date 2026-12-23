#include <windows.h>
#include <windowsx.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include <commdlg.h>
#include <shellapi.h>
#include <stdio.h>
#include <algorithm>
#include <string>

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
    int preset = 0; // 0 точка, 1 крест, 2 точка+перекрестие, 3 круг, 4 круг+точка, 5 Т
    Color color{255, 0, 255, 0};
    float size = 1.0f;      // px
    float thickness = 1.0f; // px
    float gap = 1.0f;       // px
    int opacity = 100;
    bool outline = true;
    float othickness = 1.0f; // px
    Color ocolor{255, 0, 0, 0};
    float offX = 0.0f, offY = 0.0f; // px
    std::wstring pngPath;
};

static Settings g;
static HINSTANCE gInst;
static HWND gOv = nullptr, gPanel = nullptr;
static bool gVisible = true;
static Bitmap* gPng = nullptr;
static ULONG_PTR gGdiToken = 0;
static std::wstring gIniPath;
static HFONT gFont = nullptr;
static COLORREF gCust[16] = {
    0x00FFFFFF, 0x00000000, 0x000000FF, 0x0000FF00, 0x00FF0000, 0x0000FFFF, 0x00FF00FF, 0x00FFFF00,
    0x00808080, 0x00008000, 0x00800000, 0x00808000, 0x00008080, 0x00800080, 0x00C0C0C0, 0x00000080};
static const COLORREF gQuick[8] = {
    0x00FFFFFF, 0x00000000, 0x000000FF, 0x0000FF00, 0x00FFFF00, 0x00FFFF, 0x00FF00FF, 0x0000A5FF};

enum {
    ID_PRESET0 = 100, ID_PRESET5 = 105,
    ID_COLOR = 110, ID_QC0 = 120, ID_QC7 = 127,
    ID_TB_SIZE = 130, ID_ED_SIZE = 131, ID_TB_TH = 132, ID_ED_TH = 133,
    ID_TB_GAP = 134, ID_ED_GAP = 135, ID_TB_OP = 136, ID_ED_OP = 137,
    ID_CHK_OUT = 140, ID_TB_OT = 141, ID_OC_OUT = 142, ID_ED_OT = 143,
    ID_ED_X = 150, ID_XM = 151, ID_XP = 152, ID_ED_Y = 153, ID_YM = 154, ID_YP = 155,
    ID_PNG = 160, ID_RESET = 161, ID_EXIT = 162,
    IDT_SAVE = 1, IDT_TOPMOST = 2,
    WM_TRAY = WM_APP + 1
};
enum { HK_CROSS = 1, HK_PANEL, HK_CENTER };

// слайдеры хранят десятые доли пикселя (int), поля ввода показывают px
static int PxToTb(float px) { return (int)(px * 10.0f + 0.5f); }
static void SetEditFloat(int id, float v) {
    wchar_t s[32];
    swprintf_s(s, L"%.1f", v);
    SetDlgItemTextW(gPanel, id, s);
}

// ---------- INI ----------
static void BuildIniPath() {
    wchar_t buf[MAX_PATH];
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
    g.size = std::clamp(gf(L"size", 1.0f), MIN_SIZE, MAX_SIZE);
    g.thickness = std::clamp(gf(L"thickness", 1.0f), MIN_TH, MAX_TH);
    g.gap = std::clamp(gf(L"gap", 1.0f), MIN_GAP, MAX_GAP);
    g.opacity = std::clamp(gi(L"opacity", 100), 0, 100);
    g.outline = gi(L"outline", 1) != 0;
    g.othickness = std::clamp(gf(L"othickness", 1.0f), MIN_OT, MAX_OT);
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
    g.color = gc(L"color", Color(255, 0, 255, 0));
    g.ocolor = gc(L"ocolor", Color(255, 0, 0, 0));
    wchar_t ps[MAX_PATH] = {};
    GetPrivateProfileStringW(L"crosshair", L"png", L"", ps, MAX_PATH, gIniPath.c_str());
    g.pngPath = ps;
}

static bool LoadPng(const std::wstring& path) {
    Bitmap* b = Bitmap::FromFile(path.c_str());
    if (!b || b->GetLastStatus() != Gdiplus::Ok) {
        delete b;
        return false;
    }
    delete gPng;
    gPng = b;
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
    case 3: {
        float r = std::max(size / 2, 0.5f);
        gr.DrawEllipse(&p, cx - r, cy - r, 2 * r, 2 * r);
        break;
    }
    case 4: {
        float r = std::max(size / 2, 0.5f);
        gr.DrawEllipse(&p, cx - r, cy - r, 2 * r, 2 * r);
        dot();
        break;
    }
    case 5:
        line(0, -gap, 0, -gap - size);
        line(-gap, 0, -gap - size, 0); line(gap, 0, gap + size, 0);
        break;
    }
}

static void ComputeExtent(int& w, int& h) {
    if (gPng) {
        int pw = gPng->GetWidth(), ph = gPng->GetHeight();
        if (pw < 1 || ph < 1) { w = h = (int)ceilf(g.size) + 4; return; }
        float sc = std::min(g.size / pw, g.size / ph);
        w = (int)ceilf(pw * sc) + 4;
        h = (int)ceilf(ph * sc) + 4;
        return;
    }
    float radius = 4.0f;
    switch (g.preset) {
    case 0: radius = std::max(g.size / 2, 0.5f); break;
    case 1: case 5: radius = g.gap + g.size; break;
    case 2: radius = g.gap + g.size / 2; break;
    case 3: case 4: radius = std::max(g.size / 2, 0.5f); break;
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
        float sc = std::min(g.size / pw, g.size / ph);
        float dw = pw * sc, dh = ph * sc;
        ColorMatrix cm{};
        cm.m[3][3] = (Gdiplus::REAL)a / 255.0f;
        ImageAttributes ia;
        ia.SetColorMatrix(&cm);
        gr.DrawImage(gPng, Gdiplus::RectF(cx - dw / 2, cy - dh / 2, dw, dh),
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
    int screenW = GetSystemMetrics(SM_CXSCREEN);
    int screenH = GetSystemMetrics(SM_CYSCREEN);
    POINT pt{ screenW / 2 + ix - w / 2, screenH / 2 + iy - h / 2 };
    SIZE sz{ w, h };
    POINT src{ 0, 0 };
    BLENDFUNCTION bf{ AC_SRC_OVER, 0, 255, AC_SRC_ALPHA };
    UpdateLayeredWindow(gOv, sdc, &pt, &sz, mdc, &src, 0, &bf, ULW_ALPHA);
    SelectObject(mdc, old);
    DeleteDC(mdc);
    ReleaseDC(nullptr, sdc);
    DeleteObject(hb);
}

static void DebounceSave() {
    if (gPanel) SetTimer(gPanel, IDT_SAVE, 500, nullptr);
}
static void Changed() { RenderOverlay(); DebounceSave(); }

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
    g.color = Color(255, 0, 255, 0);
    g.size = 1.0f; g.thickness = 1.0f; g.gap = 1.0f; g.opacity = 100;
    g.outline = true; g.othickness = 1.0f; g.ocolor = Color(255, 0, 0, 0);
    g.offX = 0; g.offY = 0; g.pngPath.clear();
    delete gPng; gPng = nullptr;
}

// ---------- панель настроек ----------
static HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style, int x, int y, int w, int h,
               int id) {
    HWND c = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE, x, y, w, h, gPanel,
                             (HMENU)(INT_PTR)id, gInst, nullptr);
    SendMessageW(c, WM_SETFONT, (WPARAM)gFont, TRUE);
    return c;
}

static void BuildPanel() {
    static const wchar_t* names[6] = {L"Точка", L"Крест с зазором", L"Точка + перекрестие",
                                      L"Круг", L"Круг с точкой", L"Т-образный"};
    Mk(L"STATIC", L"Пресет:", 0, 15, 10, 200, 16, 0);
    for (int i = 0; i < 6; i++) {
        DWORD st = BS_AUTORADIOBUTTON | (i == 0 ? WS_GROUP | WS_TABSTOP : 0);
        Mk(L"BUTTON", names[i], st, 15 + (i / 3) * 155, 28 + (i % 3) * 22, 150, 20, ID_PRESET0 + i);
    }
    Mk(L"BUTTON", L"Цвет…", 0, 15, 100, 90, 24, ID_COLOR);
    for (int i = 0; i < 8; i++)
        Mk(L"BUTTON", L"", BS_OWNERDRAW, 112 + i * 25, 101, 22, 22, ID_QC0 + i);

    // слайдеры работают в десятых долях пикселя: 5..2000 = 0.5..200.0 px
    struct Row { const wchar_t* label; int idTb, idEd, mn, mx; };
    Row rows[4] = {{L"Размер (px, шаг 0.1):", ID_TB_SIZE, ID_ED_SIZE, 5, 2000},
                   {L"Толщина линий (px, шаг 0.1):", ID_TB_TH, ID_ED_TH, 1, 200},
                   {L"Зазор креста (px, шаг 0.1):", ID_TB_GAP, ID_ED_GAP, 0, 1000},
                   {L"Непрозрачность (%):", ID_TB_OP, ID_ED_OP, 0, 100}};
    for (int i = 0; i < 4; i++) {
        int y = 134 + i * 46;
        Mk(L"STATIC", rows[i].label, 0, 15, y, 220, 16, 0);
        HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 10, y + 16, 210, 24, rows[i].idTb);
        SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG(rows[i].mn, rows[i].mx));
        // ES_NUMBER убран: он запрещает ввод '.' — дробные значения не набрать
        Mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 230, y + 18, 70, 20, rows[i].idEd);
    }
    int y = 134 + 4 * 46; // 318
    Mk(L"BUTTON", L"Включить обводку", BS_AUTOCHECKBOX | WS_TABSTOP, 15, y, 130, 20, ID_CHK_OUT);
    HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 150, y - 2, 76, 24, ID_TB_OT);
    SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG(1, 200));
    Mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 230, y, 56, 20, ID_ED_OT);
    Mk(L"BUTTON", L"Цвет…", 0, 292, y - 2, 48, 24, ID_OC_OUT);

    int y2 = y + 34; // 352
    Mk(L"STATIC", L"Смещение X:", 0, 15, y2 + 2, 90, 16, 0);
    Mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 110, y2, 60, 20, ID_ED_X);
    Mk(L"BUTTON", L"−", 0, 180, y2, 26, 20, ID_XM);
    Mk(L"BUTTON", L"+", 0, 210, y2, 26, 20, ID_XP);
    Mk(L"STATIC", L"Смещение Y:", 0, 15, y2 + 28, 90, 16, 0);
    Mk(L"EDIT", L"", WS_BORDER | ES_AUTOHSCROLL, 110, y2 + 26, 60, 20, ID_ED_Y);
    Mk(L"BUTTON", L"−", 0, 180, y2 + 26, 26, 20, ID_YM);
    Mk(L"BUTTON", L"+", 0, 210, y2 + 26, 26, 20, ID_YP);

    int y3 = y2 + 60; // 412
    Mk(L"BUTTON", L"Добавить PNG…", 0, 15, y3, 160, 26, ID_PNG);
    Mk(L"BUTTON", L"Сбросить настройки", 0, 15, y3 + 34, 160, 26, ID_RESET);
    Mk(L"BUTTON", L"Выход", 0, 185, y3 + 34, 110, 26, ID_EXIT);
}

static void SyncControls() {
    if (!gPanel) return;
    CheckRadioButton(gPanel, ID_PRESET0, ID_PRESET5, ID_PRESET0 + g.preset);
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
    Button_SetCheck(GetDlgItem(gPanel, ID_CHK_OUT), g.outline ? BST_CHECKED : BST_UNCHECKED);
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
    }
}

static void ParseEdit(int id) {
    wchar_t buf[32];
    if (!GetDlgItemTextW(gPanel, id, buf, 32)) return;
    wchar_t* end = nullptr;
    float v = (float)wcstod(buf, &end);
    // мусор в поле (в т.ч. запятая вместо точки) — не применяем, просто возвращаем текущее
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

static void AddPng() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = gPanel;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = L"PNG-изображения (*.png)\0*.png\0";
    ofn.nFilterIndex = 1;
    ofn.lpstrTitle = L"Выбор изображения прицела";
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return;
    if (!LoadPng(path)) {
        MessageBoxW(gPanel, L"Не удалось загрузить выбранный PNG-файл.", L"Ошибка",
                    MB_ICONERROR | MB_OK);
        return;
    }
    g.pngPath = path;
    Changed();
}

// ---------- процедуры окон ----------
static LRESULT CALLBACK OvProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    if (m == WM_TIMER && w == IDT_TOPMOST)
        SetWindowPos(h, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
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
    n.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    wcscpy_s(n.szTip, L"Оверлей-прицел");
    Shell_NotifyIconW(NIM_ADD, &n);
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
            DebounceSave();
        }
        return 0;
    case WM_TRAY:
        if (l == WM_RBUTTONUP || l == WM_LBUTTONUP) {
            POINT p;
            GetCursorPos(&p);
            HMENU menu = CreatePopupMenu();
            AppendMenuW(menu, MF_STRING, 1000, L"Показать/скрыть прицел");
            AppendMenuW(menu, MF_STRING, 1001, L"Панель настроек");
            AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
            AppendMenuW(menu, MF_STRING, 1002, L"Выход");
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
        Changed();
        return 0;
    }
    case WM_DRAWITEM: {
        DRAWITEMSTRUCT* d = (DRAWITEMSTRUCT*)l;
        if (d->CtlID >= ID_QC0 && d->CtlID <= ID_QC7) {
            HBRUSH br = CreateSolidBrush(gQuick[d->CtlID - ID_QC0]);
            FillRect(d->hDC, &d->rcItem, br);
            DeleteObject(br);
            DrawEdge(d->hDC, &d->rcItem,
                     (d->itemState & ODS_SELECTED) ? BDR_SUNKENINNER : BDR_RAISEDINNER, BF_RECT);
            return TRUE;
        }
        break;
    }
    case WM_COMMAND: {
        int id = LOWORD(w);
        int code = HIWORD(w);
        if (code == EN_KILLFOCUS && l) { ParseEdit(id); return 0; }
        if (id >= ID_PRESET0 && id <= ID_PRESET5) {
            g.preset = id - ID_PRESET0;
            if (gPng) { delete gPng; gPng = nullptr; g.pngPath.clear(); }
            Changed();
        } else if (id == ID_COLOR) {
            PickColor(false);
        } else if (id == ID_OC_OUT) {
            PickColor(true);
        } else if (id >= ID_QC0 && id <= ID_QC7) {
            COLORREF q = gQuick[id - ID_QC0];
            g.color = Color(255, GetRValue(q), GetGValue(q), GetBValue(q));
            Changed();
        } else if (id == ID_CHK_OUT) {
            g.outline = Button_GetCheck(GetDlgItem(h, ID_CHK_OUT)) == BST_CHECKED;
            Changed();
        } else if (id == ID_XM) { g.offX = std::max(g.offX - 0.1f, MIN_OFF); SetEditFloat(ID_ED_X, g.offX); Changed(); }
        else if (id == ID_XP) { g.offX = std::min(g.offX + 0.1f, MAX_OFF); SetEditFloat(ID_ED_X, g.offX); Changed(); }
        else if (id == ID_YM) { g.offY = std::max(g.offY - 0.1f, MIN_OFF); SetEditFloat(ID_ED_Y, g.offY); Changed(); }
        else if (id == ID_YP) { g.offY = std::min(g.offY + 0.1f, MAX_OFF); SetEditFloat(ID_ED_Y, g.offY); Changed(); }
        else if (id == ID_PNG) {
            AddPng();
        } else if (id == ID_RESET) {
            ResetSettings();
            SyncControls();
            Changed();
        } else if (id == ID_EXIT || id == 1002) {
            DestroyWindow(h);
        } else if (id == 1000) {
            ToggleCrosshair();
        } else if (id == 1001) {
            TogglePanel();
        }
        return 0;
    }
    case WM_DESTROY:
        SaveSettingsNow();
        KillTimer(h, IDT_SAVE);
        TrayRemove();
        UnregisterHotKey(h, HK_CROSS);
        UnregisterHotKey(h, HK_PANEL);
        UnregisterHotKey(h, HK_CENTER);
        delete gPng;
        gPng = nullptr;
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, w, l);
}

// ---------- точка входа ----------
int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    gInst = hInst;
    Gdiplus::GdiplusStartupInput si;
    Gdiplus::GdiplusStartup(&gGdiToken, &si, nullptr);
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_BAR_CLASSES };
    InitCommonControlsEx(&ic);
    BuildIniPath();
    LoadSettings();

    WNDCLASSW wc{};
    wc.lpfnWndProc = OvProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"CrossOv";
    RegisterClassW(&wc);
    gOv = CreateWindowExW(WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW,
                          L"CrossOv", L"", WS_POPUP | WS_VISIBLE, 0, 0, 0, 0, nullptr, nullptr,
                          hInst, nullptr);
    SetTimer(gOv, IDT_TOPMOST, 1000, nullptr);

    WNDCLASSW pc{};
    pc.lpfnWndProc = PanelProc;
    pc.hInstance = hInst;
    pc.lpszClassName = L"CrossPanel";
    pc.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    pc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    pc.hbrBackground = (HBRUSH)(COLOR_BTNFACE + 1);
    RegisterClassW(&pc);
    gFont = (HFONT)GetStockObject(DEFAULT_GUI_FONT);
    gPanel = CreateWindowW(L"CrossPanel", L"Настройки прицела",
                           WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
                           356, 505, nullptr, nullptr, hInst, nullptr);
    ShowWindow(gPanel, SW_SHOW);
    UpdateWindow(gPanel);

    bool ok1 = RegisterHotKey(gPanel, HK_CROSS, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'G') != FALSE;
    bool ok2 = RegisterHotKey(gPanel, HK_PANEL, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'H') != FALSE;
    bool ok3 = RegisterHotKey(gPanel, HK_CENTER, MOD_CONTROL | MOD_ALT | MOD_NOREPEAT, 'C') != FALSE;
    if (!ok1 || !ok2 || !ok3) {
        std::wstring msg = L"Не удалось зарегистрировать горячие клавиши:";
        if (!ok1) msg += L"\n• Ctrl+Alt+G";
        if (!ok2) msg += L"\n• Ctrl+Alt+H";
        if (!ok3) msg += L"\n• Ctrl+Alt+C";
        msg += L"\n\nВозможно, они заняты другой программой.";
        MessageBoxW(gPanel, msg.c_str(), L"Оверлей-прицел", MB_ICONWARNING | MB_OK);
    }

    if (!g.pngPath.empty() && !LoadPng(g.pngPath)) g.pngPath.clear();
    SyncControls();
    RenderOverlay();
    SetWindowPos(gOv, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE);
    TrayInit();

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    Gdiplus::GdiplusShutdown(gGdiToken);
    return 0;
}




