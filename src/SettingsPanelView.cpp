#include "SettingsPanelView.h"
#include "CrosshairPresetCatalog.h"
#include "UiIds.h"
#include <commdlg.h>
#include <windowsx.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace flicksight {
namespace {
LRESULT CALLBACK TrackbarWheelProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                   UINT_PTR, DWORD_PTR) {
    if (m == WM_MOUSEWHEEL) {
        int step = static_cast<int>(SendMessageW(h, TBM_GETLINESIZE, 0, 0));
        if (step <= 0) step = 1;
        if (GET_WHEEL_DELTA_WPARAM(w) < 0) step = -step;
        int position = static_cast<int>(SendMessageW(h, TBM_GETPOS, 0, 0)) + step;
        const int minimum = static_cast<int>(SendMessageW(h, TBM_GETRANGEMIN, 0, 0));
        const int maximum = static_cast<int>(SendMessageW(h, TBM_GETRANGEMAX, 0, 0));
        position = std::clamp(position, minimum, maximum);
        SendMessageW(h, TBM_SETPOS, TRUE, position);
        SendMessageW(GetParent(h), WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, position),
                     reinterpret_cast<LPARAM>(h));
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}
}

SettingsPanelView::SettingsPanelView(HWND owner, Settings& settings, const Localization& loc,
    PngImage& png, const UiTheme& theme)
    : owner_(owner), settings_(settings), loc_(loc), png_(png), theme_(theme) {}

void SettingsPanelView::Changed() { if (onChanged_) onChanged_(); }

HWND SettingsPanelView::Mk(const wchar_t* cls, const wchar_t* text, DWORD style,
    int x, int y, int w, int h, int id) {
    HINSTANCE instance = reinterpret_cast<HINSTANCE>(GetWindowLongPtrW(owner_, GWLP_HINSTANCE));
    HWND control = nullptr;
    if (wcscmp(cls, L"EDIT") == 0) {
        CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE | WS_BORDER,
                        x, y, w, h, owner_, nullptr, instance, nullptr);
        constexpr int editHeight = 15;
        control = CreateWindowExW(0, cls, text, (style & ~WS_BORDER) | WS_CHILD | WS_VISIBLE,
            x + 2, y + (h - editHeight) / 2, w - 4, editHeight, owner_,
            reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    } else {
        control = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE,
            x, y, w, h, owner_, reinterpret_cast<HMENU>(static_cast<INT_PTR>(id)), instance, nullptr);
    }
    if (!control) { controlsOk_ = false; return nullptr; }
    if (wcscmp(cls, L"BUTTON") == 0)
        SetWindowSubclass(control, ButtonSubclass, 0, reinterpret_cast<DWORD_PTR>(this));
    SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontUI), TRUE);
    return control;
}

bool SettingsPanelView::BuildControls() {
    Mk(L"STATIC", loc_.Text(S_SEC1), SS_OWNERDRAW, 9, 5, 338, 16, ID_SEC1);
    const auto* presets = GetCrosshairPresets();
    const size_t presetCount = CrosshairPresetCount();
    const size_t presetRows = (presetCount + 2) / 3;
    for (size_t i = 0; i < presetCount; ++i) {
        Mk(L"BUTTON", loc_.Text(presets[i].displayName), BS_OWNERDRAW | WS_TABSTOP,
           9 + static_cast<int>(i % 3) * 114, 27 + static_cast<int>(i / 3) * 32,
           110, 28, ID_PRESET0 + presets[i].id);
    }
    const int colorY = 27 + static_cast<int>(presetRows - 1) * 32;
    const int pngY = 27 + static_cast<int>(presetRows) * 32;
    Mk(L"BUTTON", loc_.Text(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 237, colorY, 110, 28, ID_COLOR);
    Mk(L"BUTTON", loc_.Text(S_PNG_ADD), BS_OWNERDRAW | WS_TABSTOP, 9, pngY, 338, 28, ID_PNG);

    struct Row { const wchar_t* label; int idTb, idEd, minimum, maximum; };
    Row rows[4] = {
        {loc_.Text(S_SIZE), ID_TB_SIZE, ID_ED_SIZE, static_cast<int>(kMinSize * 10), static_cast<int>(kMaxSize * 10)},
        {loc_.Text(S_THICK), ID_TB_TH, ID_ED_TH, static_cast<int>(kMinThickness * 10), static_cast<int>(kMaxThickness * 10)},
        {loc_.Text(S_GAP), ID_TB_GAP, ID_ED_GAP, static_cast<int>(kMinGap * 10), static_cast<int>(kMaxGap * 10)},
        {loc_.Text(S_OPACITY), ID_TB_OP, ID_ED_OP, 0, 100}
    };
    const int staticIds[4] = {ID_ST_SIZE, ID_ST_TH, ID_ST_GAP, ID_ST_OP};
    const int geometryY = pngY + 34;
    Mk(L"STATIC", loc_.Text(S_SEC2), SS_OWNERDRAW, 9, geometryY, 338, 16, ID_SEC2);
    for (int i = 0; i < 4; ++i) {
        const int y = geometryY + 19 + i * 44;
        HWND label = Mk(L"STATIC", rows[i].label, 0, 16, y, 250, 14, staticIds[i]);
        SendMessageW(label, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
        HWND trackbar = Mk(TRACKBAR_CLASSW, L"", 0, 11, y + 16, 258, 20, rows[i].idTb);
        SendMessageW(trackbar, TBM_SETRANGE, TRUE, MAKELONG(rows[i].minimum, rows[i].maximum));
        SendMessageW(trackbar, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
        SetWindowSubclass(trackbar, TrackbarWheelProc, 0, 0);
        HWND edit = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER | WS_BORDER,
                       273, y + 14, 76, 22, rows[i].idEd);
        SendMessageW(edit, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
        SetWindowSubclass(edit, EditSubclass, 0, reinterpret_cast<DWORD_PTR>(this));
        SetWindowPos(edit, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }

    int y = geometryY + 10 + 4 * 44;
    Mk(L"STATIC", loc_.Text(S_SEC3), SS_OWNERDRAW, 9, y + 6, 338, 16, ID_SEC3);
    y += 29;
    Mk(L"BUTTON", loc_.Text(S_OUTLINE_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, y, 82, 28, ID_CHK_OUT);
    Mk(L"BUTTON", loc_.Text(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 95, y, 82, 28, ID_OC_OUT);
    HWND outlineTrackbar = Mk(TRACKBAR_CLASSW, L"", 0, 182, y + 6, 87, 20, ID_TB_OT);
    SendMessageW(outlineTrackbar, TBM_SETRANGE, TRUE,
                 MAKELONG(static_cast<int>(kMinOutlineThickness * 10), static_cast<int>(kMaxOutlineThickness * 10)));
    SendMessageW(outlineTrackbar, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    SetWindowSubclass(outlineTrackbar, TrackbarWheelProc, 0, 0);
    HWND outlineEdit = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER | WS_BORDER,
                          273, y + 4, 76, 22, ID_ED_OT);
    SendMessageW(outlineEdit, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
    SetWindowSubclass(outlineEdit, EditSubclass, 0, reinterpret_cast<DWORD_PTR>(this));
    SetWindowPos(outlineEdit, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    Mk(L"STATIC", loc_.Text(S_SEC4), SS_OWNERDRAW, 9, y + 33, 338, 16, ID_SEC4);
    const int offsetY = y + 58;
    Mk(L"STATIC", loc_.Text(S_OFFX), 0, 13, offsetY + 4, 13, 16, ID_ST_OFFX);
    HWND editX = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER | WS_BORDER, 28, offsetY, 70, 25, ID_ED_X);
    SendMessageW(editX, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
    SetWindowSubclass(editX, EditSubclass, 0, reinterpret_cast<DWORD_PTR>(this));
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 103, offsetY, 26, 24, ID_XM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 133, offsetY, 26, 24, ID_XP);
    Mk(L"STATIC", loc_.Text(S_OFFY), 0, 170, offsetY + 4, 16, 16, ID_ST_OFFY);
    HWND editY = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER | WS_BORDER, 186, offsetY, 70, 25, ID_ED_Y);
    SendMessageW(editY, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
    SetWindowSubclass(editY, EditSubclass, 0, reinterpret_cast<DWORD_PTR>(this));
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 261, offsetY, 26, 24, ID_YM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 291, offsetY, 26, 24, ID_YP);

    Mk(L"STATIC", loc_.Text(S_SEC5), SS_OWNERDRAW, 9, offsetY + 32, 338, 16, ID_SEC5);
    const int delayY = offsetY + 58;
    Mk(L"BUTTON", loc_.Text(S_HOLD_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, delayY - 3, 167, 28, ID_CHK_HOLD);
    Mk(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP, 181, delayY - 3, 167, 28, ID_BTN_HOLD_KEY);
    HWND delayLabel = Mk(L"STATIC", loc_.Text(S_HOLD_DELAY), 0, 16, delayY + 29, 85, 14, ID_ST_HD);
    SendMessageW(delayLabel, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
    HWND delayTrackbar = Mk(TRACKBAR_CLASSW, L"", 0, 11, delayY + 44, 258, 20, ID_TB_HD);
    SendMessageW(delayTrackbar, TBM_SETRANGE, TRUE, MAKELONG(0, 2000));
    SendMessageW(delayTrackbar, TBM_SETLINESIZE, 0, 10);
    SendMessageW(delayTrackbar, TBM_SETPAGESIZE, 0, 10);
    SendMessageW(delayTrackbar, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    SetWindowSubclass(delayTrackbar, TrackbarWheelProc, 0, 0);
    HWND delayEdit = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER | WS_BORDER,
                        273, delayY + 42, 76, 22, ID_ED_HD);
    SendMessageW(delayEdit, WM_SETFONT, reinterpret_cast<WPARAM>(theme_.fontMono), TRUE);
    SetWindowSubclass(delayEdit, EditSubclass, 0, reinterpret_cast<DWORD_PTR>(this));

    Mk(L"STATIC", loc_.Text(S_SEC6), SS_OWNERDRAW, 9, delayY + 68, 338, 16, ID_SEC6);
    const int bindingY = delayY + 52;
    Mk(L"BUTTON", loc_.Text(S_APPBIND_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, bindingY + 40, 167, 28, ID_CHK_APPBIND);
    Mk(L"BUTTON", loc_.Text(S_CHOOSE), BS_OWNERDRAW | WS_TABSTOP, 181, bindingY + 40, 81, 28, ID_BTN_CHOOSE);
    Mk(L"BUTTON", loc_.Text(S_CLEAR), BS_OWNERDRAW | WS_TABSTOP, 267, bindingY + 40, 81, 28, ID_BTN_CLEAR);
    Mk(L"STATIC", L"", SS_OWNERDRAW, 9, bindingY + 74, 339, 28, ID_ST_APP);
    Mk(L"STATIC", loc_.Text(S_SEC7), SS_OWNERDRAW, 9, delayY + 160, 338, 16, ID_SEC7);
    Mk(L"BUTTON", loc_.Text(S_WINSTART_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, bindingY + 130, 167, 28, ID_CHK_WINSTART);
    Mk(L"BUTTON", loc_.Text(S_BIND_KEYS), BS_OWNERDRAW | WS_TABSTOP, 181, bindingY + 130, 167, 28, ID_BTN_BINDS);
    Mk(L"BUTTON", loc_.LanguageSwitchLabel().c_str(), BS_OWNERDRAW | WS_TABSTOP, 9, bindingY + 162, 167, 28, ID_LANG);
    Mk(L"BUTTON", loc_.Text(S_RESET), BS_OWNERDRAW | WS_TABSTOP, 181, bindingY + 162, 167, 28, ID_RESET);
    Mk(L"BUTTON", loc_.Text(S_APP_EXIT), BS_OWNERDRAW | WS_TABSTOP, 9, bindingY + 194, 339, 28, ID_EXIT_APP);
    UpdateAppNameText();
    return controlsOk_;
}

void SettingsPanelView::SyncControls() {
    const auto* presets = GetCrosshairPresets();
    for (size_t i = 0; i < CrosshairPresetCount(); ++i)
        InvalidateRect(GetDlgItem(owner_, ID_PRESET0 + presets[i].id), nullptr, TRUE);
    for (int id : {ID_CHK_OUT, ID_CHK_HOLD, ID_CHK_APPBIND, ID_CHK_WINSTART, ID_COLOR, ID_OC_OUT})
        InvalidateRect(GetDlgItem(owner_, id), nullptr, TRUE);
    UpdateAppNameText();
    SendDlgItemMessageW(owner_, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(settings_.size));
    SendDlgItemMessageW(owner_, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(settings_.thickness));
    SendDlgItemMessageW(owner_, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(settings_.gap));
    SendDlgItemMessageW(owner_, ID_TB_OP, TBM_SETPOS, TRUE, settings_.opacity);
    SendDlgItemMessageW(owner_, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(settings_.outlineThickness));
    SendDlgItemMessageW(owner_, ID_TB_HD, TBM_SETPOS, TRUE, settings_.holdHideDelayMs);
    SetEditFloat(ID_ED_SIZE, settings_.size);
    SetEditFloat(ID_ED_TH, settings_.thickness);
    SetEditFloat(ID_ED_GAP, settings_.gap);
    SetEditFloat(ID_ED_OT, settings_.outlineThickness);
    SetEditFloat(ID_ED_X, settings_.offsetX);
    SetEditFloat(ID_ED_Y, settings_.offsetY);
    SetDlgItemInt(owner_, ID_ED_OP, settings_.opacity, TRUE);
    SetDlgItemInt(owner_, ID_ED_HD, settings_.holdHideDelayMs, TRUE);
}

void SettingsPanelView::RefreshTexts() {
    SetWindowTextW(owner_, loc_.Text(S_PANEL_TITLE));
    const std::pair<int, int> labels[] = {
        {ID_ST_SIZE, S_SIZE}, {ID_ST_TH, S_THICK}, {ID_ST_GAP, S_GAP},
        {ID_ST_OP, S_OPACITY}, {ID_ST_OFFX, S_OFFX}, {ID_ST_OFFY, S_OFFY}, {ID_ST_HD, S_HOLD_DELAY}
    };
    for (const auto& label : labels) SetDlgItemTextW(owner_, label.first, loc_.Text(label.second));
    for (int i = 0; i < 7; ++i) {
        SetDlgItemTextW(owner_, ID_SEC1 + i, loc_.Text(S_SEC1 + i));
        InvalidateRect(GetDlgItem(owner_, ID_SEC1 + i), nullptr, TRUE);
    }
    const auto* presets = GetCrosshairPresets();
    for (size_t i = 0; i < CrosshairPresetCount(); ++i) {
        SetDlgItemTextW(owner_, ID_PRESET0 + presets[i].id, loc_.Text(presets[i].displayName));
        InvalidateRect(GetDlgItem(owner_, ID_PRESET0 + presets[i].id), nullptr, TRUE);
    }
    const std::pair<int, int> buttons[] = {
        {ID_COLOR, S_COLOR_BTN}, {ID_OC_OUT, S_COLOR_BTN}, {ID_CHK_OUT, S_OUTLINE_CHK},
        {ID_CHK_HOLD, S_HOLD_CHK}, {ID_CHK_APPBIND, S_APPBIND_CHK}, {ID_BTN_CHOOSE, S_CHOOSE},
        {ID_BTN_CLEAR, S_CLEAR}, {ID_CHK_WINSTART, S_WINSTART_CHK}, {ID_RESET, S_RESET},
        {ID_EXIT_APP, S_APP_EXIT}, {ID_BTN_BINDS, S_BIND_KEYS}
    };
    for (const auto& button : buttons) {
        SetDlgItemTextW(owner_, button.first, loc_.Text(button.second));
        InvalidateRect(GetDlgItem(owner_, button.first), nullptr, TRUE);
    }
    SetDlgItemTextW(owner_, ID_LANG, loc_.LanguageSwitchLabel().c_str());
    UpdateAppNameText();
    UpdatePngButton();
    for (int id : {ID_LANG, ID_PNG, ID_XM, ID_XP, ID_YM, ID_YP})
        InvalidateRect(GetDlgItem(owner_, id), nullptr, TRUE);
}

void SettingsPanelView::UpdatePngButton() {
    SetDlgItemTextW(owner_, ID_PNG, loc_.Text(png_.Loaded() ? S_PNG_REMOVE : S_PNG_ADD));
}

void SettingsPanelView::UpdateAppNameText() {
    std::wstring text;
    if (settings_.appTarget.empty()) {
        text = loc_.Text(S_NOT_SELECTED);
    } else {
        text = loc_.Text(S_SELECTED_APP);
        std::wstring shown = settings_.appTarget;
        if (const size_t position = shown.find_last_of(L"\\/"); position != std::wstring::npos)
            shown = shown.substr(position + 1);
        text += shown;
    }
    SetDlgItemTextW(owner_, ID_ST_APP, text.c_str());
    InvalidateRect(GetDlgItem(owner_, ID_ST_APP), nullptr, TRUE);
}

void SettingsPanelView::SetEditFloat(int id, float value) {
    wchar_t text[32];
    swprintf_s(text, L"%.1f", value);
    SetDlgItemTextW(owner_, id, text);
}

void SettingsPanelView::OnHScroll(HWND trackbar) {
    const int value = static_cast<int>(SendMessageW(trackbar, TBM_GETPOS, 0, 0));
    switch (GetDlgCtrlID(trackbar)) {
    case ID_TB_SIZE: settings_.size = value / 10.0f; SetEditFloat(ID_ED_SIZE, settings_.size); break;
    case ID_TB_TH: settings_.thickness = value / 10.0f; SetEditFloat(ID_ED_TH, settings_.thickness); break;
    case ID_TB_GAP: settings_.gap = value / 10.0f; SetEditFloat(ID_ED_GAP, settings_.gap); break;
    case ID_TB_OP: settings_.opacity = value; SetDlgItemInt(owner_, ID_ED_OP, value, TRUE); break;
    case ID_TB_OT: settings_.outlineThickness = value / 10.0f; SetEditFloat(ID_ED_OT, settings_.outlineThickness); break;
    case ID_TB_HD: settings_.holdHideDelayMs = value; SetDlgItemInt(owner_, ID_ED_HD, value, TRUE); break;
    default: return;
    }
    if (GetFocus() == trackbar) SetFocus(owner_);
    InvalidateRect(trackbar, nullptr, FALSE);
    Changed();
}

void SettingsPanelView::ParseEdit(int id) {
    wchar_t buffer[32];
    if (!GetDlgItemTextW(owner_, id, buffer, 32)) return;
    for (wchar_t* p = buffer; *p; ++p) if (*p == L',') *p = L'.';
    wchar_t* end = nullptr;
    const double parsed = wcstod(buffer, &end);
    const bool valid = end != buffer && end && *end == L'\0' && std::isfinite(parsed) &&
                       parsed >= -1000000000.0 && parsed <= 1000000000.0;
    const float value = static_cast<float>(parsed);
    if (valid) {
        switch (id) {
        case ID_ED_SIZE: settings_.size = std::clamp(value, kMinSize, kMaxSize); break;
        case ID_ED_TH: settings_.thickness = std::clamp(value, kMinThickness, kMaxThickness); break;
        case ID_ED_GAP: settings_.gap = std::clamp(value, kMinGap, kMaxGap); break;
        case ID_ED_OP: settings_.opacity = std::clamp(static_cast<int>(value), 0, 100); break;
        case ID_ED_OT: settings_.outlineThickness = std::clamp(value, kMinOutlineThickness, kMaxOutlineThickness); break;
        case ID_ED_HD: settings_.holdHideDelayMs = std::clamp(static_cast<int>(value), 0, 2000); break;
        case ID_ED_X: settings_.offsetX = std::clamp(value, kMinOffset, kMaxOffset); break;
        case ID_ED_Y: settings_.offsetY = std::clamp(value, kMinOffset, kMaxOffset); break;
        default: return;
        }
    }
    switch (id) {
    case ID_ED_SIZE: case ID_ED_TH: case ID_ED_GAP: case ID_ED_OT: case ID_ED_X: case ID_ED_Y:
        break;
    case ID_ED_OP: SetDlgItemInt(owner_, id, settings_.opacity, TRUE); break;
    case ID_ED_HD: SetDlgItemInt(owner_, id, settings_.holdHideDelayMs, TRUE); break;
    default: return;
    }
    if (id == ID_ED_SIZE) SetEditFloat(id, settings_.size);
    else if (id == ID_ED_TH) SetEditFloat(id, settings_.thickness);
    else if (id == ID_ED_GAP) SetEditFloat(id, settings_.gap);
    else if (id == ID_ED_OT) SetEditFloat(id, settings_.outlineThickness);
    else if (id == ID_ED_X) SetEditFloat(id, settings_.offsetX);
    else if (id == ID_ED_Y) SetEditFloat(id, settings_.offsetY);
    SendDlgItemMessageW(owner_, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(settings_.size));
    SendDlgItemMessageW(owner_, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(settings_.thickness));
    SendDlgItemMessageW(owner_, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(settings_.gap));
    SendDlgItemMessageW(owner_, ID_TB_OP, TBM_SETPOS, TRUE, settings_.opacity);
    SendDlgItemMessageW(owner_, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(settings_.outlineThickness));
    SendDlgItemMessageW(owner_, ID_TB_HD, TBM_SETPOS, TRUE, settings_.holdHideDelayMs);
    if (valid) Changed();
}

void SettingsPanelView::PickColor(bool outline) {
    CHOOSECOLORW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = owner_;
    dialog.lpCustColors = customColors_;
    const Gdiplus::Color color = outline ? settings_.outlineColor : settings_.color;
    dialog.rgbResult = RGB(color.GetR(), color.GetG(), color.GetB());
    dialog.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (!ChooseColorW(&dialog)) return;
    const Gdiplus::Color selected(255, GetRValue(dialog.rgbResult),
                                  GetGValue(dialog.rgbResult), GetBValue(dialog.rgbResult));
    if (outline) settings_.outlineColor = selected; else settings_.color = selected;
    InvalidateRect(GetDlgItem(owner_, outline ? ID_OC_OUT : ID_COLOR), nullptr, TRUE);
    Changed();
}

bool SettingsPanelView::HandleCustomDraw(NMHDR* header, LRESULT& result) {
    if (!header || header->code != NM_CUSTOMDRAW) return false;
    auto* draw = reinterpret_cast<NMCUSTOMDRAW*>(header);
    if (draw->dwDrawStage == CDDS_PREPAINT) { result = CDRF_NOTIFYITEMDRAW; return true; }
    if (draw->dwDrawStage != CDDS_ITEMPREPAINT) return false;
    HDC dc = draw->hdc;
    if (draw->dwItemSpec == TBCD_CHANNEL) {
        FillRect(dc, &draw->rc, theme_.bgBrush);
        RECT thumb{};
        SendMessageW(header->hwndFrom, TBM_GETTHUMBRECT, 0, reinterpret_cast<LPARAM>(&thumb));
        const int y = (thumb.top + thumb.bottom) / 2;
        HPEN pen = CreatePen(PS_SOLID, 1, UiTheme::kInk);
        HPEN oldPen = static_cast<HPEN>(SelectObject(dc, pen));
        MoveToEx(dc, draw->rc.left, y, nullptr);
        LineTo(dc, draw->rc.right, y);
        SelectObject(dc, oldPen);
        DeleteObject(pen);
        result = CDRF_SKIPDEFAULT;
        return true;
    }
    if (draw->dwItemSpec == TBCD_THUMB) {
        FillRect(dc, &draw->rc, theme_.bgBrush);
        HBRUSH brush = CreateSolidBrush(UiTheme::kInk);
        HGDIOBJ oldPen = SelectObject(dc, GetStockObject(NULL_PEN));
        HGDIOBJ oldBrush = SelectObject(dc, brush);
        Rectangle(dc, draw->rc.left, draw->rc.top, draw->rc.right, draw->rc.bottom);
        SelectObject(dc, oldPen);
        SelectObject(dc, oldBrush);
        DeleteObject(brush);
        result = CDRF_SKIPDEFAULT;
        return true;
    }
    if (draw->dwItemSpec == TBCD_TICS) { result = CDRF_SKIPDEFAULT; return true; }
    return false;
}

BOOL SettingsPanelView::OnDrawItem(DRAWITEMSTRUCT* item) {
    const int id = item->CtlID;
    if (id == ID_ST_APP) { DrawStatusBox(item); return TRUE; }
    if (id >= ID_SEC1 && id <= ID_SEC7) { DrawSection(item); return TRUE; }
    if (const auto* preset = FindCrosshairPreset(id - ID_PRESET0)) {
        DrawPill(item, settings_.preset == preset->id);
        return TRUE;
    }
    if (id == ID_CHK_OUT) { DrawPill(item, settings_.outline); return TRUE; }
    if (id == ID_CHK_HOLD) { DrawPill(item, settings_.holdHide); return TRUE; }
    if (id == ID_CHK_APPBIND) { DrawPill(item, settings_.appBind); return TRUE; }
    if (id == ID_CHK_WINSTART) { DrawPill(item, settings_.winStart); return TRUE; }
    if (id == ID_COLOR) { DrawColorBtn(item, settings_.color); return TRUE; }
    if (id == ID_OC_OUT) { DrawColorBtn(item, settings_.outlineColor); return TRUE; }
    DrawPush(item);
    return TRUE;
}

void SettingsPanelView::FrameInk(HDC dc, const RECT& rect, bool active) const {
    HBRUSH background = CreateSolidBrush(active ? UiTheme::kFill : UiTheme::kBg);
    FillRect(dc, &rect, background);
    DeleteObject(background);
    HBRUSH ink = CreateSolidBrush(UiTheme::kInk);
    FrameRect(dc, &rect, ink);
    if (active) {
        RECT inner = rect;
        InflateRect(&inner, -1, -1);
        FrameRect(dc, &inner, ink);
    }
    DeleteObject(ink);
}

void SettingsPanelView::DrawPush(DRAWITEMSTRUCT* item) const {
    FillRect(item->hDC, &item->rcItem, theme_.bgBrush);
    const bool active = (item->itemState & ODS_SELECTED) || hotButton_ == item->hwndItem;
    FrameInk(item->hDC, item->rcItem, active);
    wchar_t text[96];
    GetWindowTextW(item->hwndItem, text, 96);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, UiTheme::kInk);
    HGDIOBJ oldFont = SelectObject(item->hDC, theme_.fontUI);
    DrawTextW(item->hDC, text, -1, &item->rcItem, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(item->hDC, oldFont);
}

void SettingsPanelView::DrawStatusBox(DRAWITEMSTRUCT* item) const {
    if (!settings_.appTarget.empty()) { DrawPush(item); return; }
    HBRUSH background = CreateSolidBrush(RGB(246, 246, 246));
    FillRect(item->hDC, &item->rcItem, background);
    DeleteObject(background);
    HPEN pen = CreatePen(PS_DASH, 1, RGB(155, 155, 155));
    HGDIOBJ oldPen = SelectObject(item->hDC, pen);
    HGDIOBJ oldBrush = SelectObject(item->hDC, GetStockObject(NULL_BRUSH));
    Rectangle(item->hDC, item->rcItem.left, item->rcItem.top, item->rcItem.right, item->rcItem.bottom);
    SelectObject(item->hDC, oldBrush);
    SelectObject(item->hDC, oldPen);
    DeleteObject(pen);
    wchar_t text[256];
    GetWindowTextW(item->hwndItem, text, 256);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, UiTheme::kMute);
    HGDIOBJ oldFont = SelectObject(item->hDC, theme_.fontUI);
    DrawTextW(item->hDC, text, -1, &item->rcItem,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(item->hDC, oldFont);
}

void SettingsPanelView::DrawColorBtn(DRAWITEMSTRUCT* item, Gdiplus::Color color) const {
    FillRect(item->hDC, &item->rcItem, theme_.bgBrush);
    FrameInk(item->hDC, item->rcItem, hotButton_ == item->hwndItem);
    wchar_t text[96];
    GetWindowTextW(item->hwndItem, text, 96);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, UiTheme::kInk);
    HGDIOBJ oldFont = SelectObject(item->hDC, theme_.fontUI);
    RECT textRect = item->rcItem;
    textRect.left += 12;
    textRect.right -= 24;
    DrawTextW(item->hDC, text, -1, &textRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT indicator{item->rcItem.right - 22, (item->rcItem.top + item->rcItem.bottom) / 2 - 6,
                   item->rcItem.right - 10, (item->rcItem.top + item->rcItem.bottom) / 2 + 6};
    HBRUSH brush = CreateSolidBrush(RGB(color.GetR(), color.GetG(), color.GetB()));
    FillRect(item->hDC, &indicator, brush);
    DeleteObject(brush);
    HBRUSH ink = CreateSolidBrush(UiTheme::kInk);
    FrameRect(item->hDC, &indicator, ink);
    DeleteObject(ink);
    SelectObject(item->hDC, oldFont);
}

void SettingsPanelView::DrawPill(DRAWITEMSTRUCT* item, bool selected) const {
    item->itemState = (item->itemState & ~ODS_SELECTED) | (selected ? ODS_SELECTED : 0);
    DrawPush(item);
}

void SettingsPanelView::DrawSection(DRAWITEMSTRUCT* item) const {
    wchar_t text[96];
    GetWindowTextW(item->hwndItem, text, 96);
    FillRect(item->hDC, &item->rcItem, theme_.bgBrush);
    SetBkMode(item->hDC, TRANSPARENT);
    SetTextColor(item->hDC, UiTheme::kMute);
    HGDIOBJ oldFont = SelectObject(item->hDC, theme_.fontHead);
    DrawTextW(item->hDC, text, -1, &item->rcItem, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SIZE size{};
    GetTextExtentPointW(item->hDC, text, lstrlenW(text), &size);
    HPEN pen = CreatePen(PS_SOLID, 1, UiTheme::kLine);
    HPEN oldPen = static_cast<HPEN>(SelectObject(item->hDC, pen));
    const int y = (item->rcItem.top + item->rcItem.bottom) / 2 + 1;
    MoveToEx(item->hDC, item->rcItem.left + size.cx + 8, y, nullptr);
    LineTo(item->hDC, item->rcItem.right, y);
    SelectObject(item->hDC, oldPen);
    DeleteObject(pen);
    SelectObject(item->hDC, oldFont);
}

LRESULT CALLBACK SettingsPanelView::ButtonSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
    UINT_PTR, DWORD_PTR refData) {
    auto* self = reinterpret_cast<SettingsPanelView*>(refData);
    if (m == WM_MOUSEMOVE) {
        if (self->hotButton_ != h) {
            HWND old = self->hotButton_;
            self->hotButton_ = h;
            if (old) InvalidateRect(old, nullptr, TRUE);
            InvalidateRect(h, nullptr, TRUE);
            TRACKMOUSEEVENT event{sizeof(event), TME_LEAVE, h, 0};
            TrackMouseEvent(&event);
        }
    } else if (m == WM_MOUSELEAVE && self->hotButton_ == h) {
        self->hotButton_ = nullptr;
        InvalidateRect(h, nullptr, TRUE);
    }
    return DefSubclassProc(h, m, w, l);
}

LRESULT CALLBACK SettingsPanelView::EditSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
    UINT_PTR, DWORD_PTR refData) {
    auto* self = reinterpret_cast<SettingsPanelView*>(refData);
    if (m == WM_GETDLGCODE) return DefSubclassProc(h, m, w, l) | DLGC_WANTALLKEYS;
    if (m == WM_MOUSEWHEEL) {
        const int direction = GET_WHEEL_DELTA_WPARAM(w) > 0 ? 1 : -1;
        const int id = GetDlgCtrlID(h);
        int trackbarId = 0;
        switch (id) {
        case ID_ED_SIZE: trackbarId = ID_TB_SIZE; break;
        case ID_ED_TH: trackbarId = ID_TB_TH; break;
        case ID_ED_GAP: trackbarId = ID_TB_GAP; break;
        case ID_ED_OP: trackbarId = ID_TB_OP; break;
        case ID_ED_OT: trackbarId = ID_TB_OT; break;
        case ID_ED_HD: trackbarId = ID_TB_HD; break;
        }
        if (trackbarId) {
            HWND trackbar = GetDlgItem(GetParent(h), trackbarId);
            int step = static_cast<int>(SendMessageW(trackbar, TBM_GETLINESIZE, 0, 0));
            if (step <= 0) step = 1;
            int position = static_cast<int>(SendMessageW(trackbar, TBM_GETPOS, 0, 0)) + direction * step;
            const int minimum = static_cast<int>(SendMessageW(trackbar, TBM_GETRANGEMIN, 0, 0));
            const int maximum = static_cast<int>(SendMessageW(trackbar, TBM_GETRANGEMAX, 0, 0));
            position = std::clamp(position, minimum, maximum);
            SendMessageW(trackbar, TBM_SETPOS, TRUE, position);
            SendMessageW(GetParent(h), WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, position),
                         reinterpret_cast<LPARAM>(trackbar));
        } else if (id == ID_ED_X || id == ID_ED_Y) {
            float& value = id == ID_ED_X ? self->settings_.offsetX : self->settings_.offsetY;
            value = std::clamp(roundf((value + direction * 0.1f) * 10.0f) / 10.0f,
                               kMinOffset, kMaxOffset);
            self->SetEditFloat(id, value);
            self->Changed();
        }
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        self->ParseEdit(GetDlgCtrlID(h));
        const int length = GetWindowTextLengthW(h);
        SendMessageW(h, EM_SETSEL, length, length);
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

} // namespace flicksight
