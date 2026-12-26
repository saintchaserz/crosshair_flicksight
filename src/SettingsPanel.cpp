#include "SettingsPanel.h"

#include <algorithm>
#include <commctrl.h>
#include <commdlg.h>
#include <math.h>
#include <stdio.h>
#include <windowsx.h>

#include "HotkeyManager.h"
#include "UiIds.h"
#include "WinStartup.h"

namespace flicksight {

// определён в конце файла
static LRESULT CALLBACK TbWheelProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                    UINT_PTR subclassId, DWORD_PTR refData);

// команды контекстного меню трея
enum { kTrayToggleCrosshair = 1000, kTrayOpenPanel = 1001, kTrayExit = 1002 };

SettingsPanel::SettingsPanel(Settings& settings, Localization& loc, IniSettingsStore& store,
                             PngImage& png, CrosshairRenderer& renderer, const UiTheme& theme,
                             TrayIcon* tray)
    : settings_(settings), loc_(loc), store_(store), png_(png), renderer_(renderer),
      theme_(theme), tray_(tray) {}

bool SettingsPanel::Create(HINSTANCE inst) {
    inst_ = inst;
    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = inst_;
    wc.lpszClassName = kClassName;
    wc.hIcon = theme_.iconApp;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hbrBackground = theme_.bgBrush;
    RegisterClassW(&wc);
    hwnd_ = CreateWindowW(kClassName, loc_.Text(S_PANEL_TITLE),
                          WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU, CW_USEDEFAULT, CW_USEDEFAULT,
                          380, 686, nullptr, nullptr, inst_, this);
    if (!hwnd_) return false;
    // маленький значок для заголовка и Alt-Tab
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)theme_.iconTray);
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)theme_.iconApp);
    return true;
}

void SettingsPanel::ShowAndFocus() {
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
}

void SettingsPanel::ToggleVisibility() {
    if (IsWindowVisible(hwnd_)) {
        ShowWindow(hwnd_, SW_HIDE);
    } else {
        ShowWindow(hwnd_, SW_SHOW);
        SetForegroundWindow(hwnd_);
    }
}

LRESULT CALLBACK SettingsPanel::WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    SettingsPanel* self = (SettingsPanel*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_CREATE) {
        self = (SettingsPanel*)((CREATESTRUCT*)l)->lpCreateParams;
        self->hwnd_ = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
    }
    return self ? self->HandleMessage(m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT SettingsPanel::HandleMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_CREATE:
        BuildControls();
        return 0;
    case WM_CLOSE:
        ShowWindow(hwnd_, SW_HIDE);
        return 0;
    case WM_HOTKEY:
        OnHotkey((int)w);
        return 0;
    case WM_QUERYENDSESSION: // выключение/перезагрузка — сохраняемся сразу
        store_.Save(settings_, loc_);
        return TRUE;
    case WM_TRAY:
        OnTrayEvent((LPARAM)l);
        return 0;
    case WM_TIMER:
        if (w == IDT_SAVE) {
            KillTimer(hwnd_, IDT_SAVE);
            store_.Save(settings_, loc_);
        } else if (w == IDT_HOLD_DELAY) {
            KillTimer(hwnd_, IDT_HOLD_DELAY); // однократный: сразу гасим
            if (onHoldDelayElapsed_) onHoldDelayElapsed_();
        } else if (w == IDT_APP_MONITOR) {
            // периодический наблюдатель: сам себя не перезапускает, только tick в App
            if (onAppMonitorTick_) onAppMonitorTick_();
        }
        return 0;
    case WM_HSCROLL:
        OnHScroll((HWND)l);
        return 0;
    case WM_DRAWITEM:
        return OnDrawItem((DRAWITEMSTRUCT*)l);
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
                    FillRect(dc, &cd->rc, theme_.bgBrush);
                    // линия — строго через центр бегунка
                    RECT tr;
                    SendMessageW(nm->hwndFrom, TBM_GETTHUMBRECT, 0, (LPARAM)&tr);
                    int cy = (tr.top + tr.bottom) / 2;
                    HPEN pen = CreatePen(PS_SOLID, 1, UiTheme::kInk);
                    HPEN oldP = (HPEN)SelectObject(dc, pen);
                    MoveToEx(dc, cd->rc.left, cy, nullptr);
                    LineTo(dc, cd->rc.right, cy);
                    SelectObject(dc, oldP);
                    DeleteObject(pen);
                    return CDRF_SKIPDEFAULT;
                }
                if (cd->dwItemSpec == TBCD_THUMB) {
                    RECT r = cd->rc;
                    // бегунок строго внутри области очистки Windows (шлейфов не будет)
                    InflateRect(&r, 0, 0);
                    FillRect(dc, &cd->rc, theme_.bgBrush); // самоочистка без шлейфов при драге
                    HBRUSH br = CreateSolidBrush(UiTheme::kInk);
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
        SetTextColor(dc, UiTheme::kInk);
        SetBkColor(dc, UiTheme::kBg);
        return (LRESULT)theme_.bgBrush;
    }
    case WM_COMMAND:
        OnCommand(LOWORD(w), HIWORD(w), l);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd_, IDT_SAVE);
        KillTimer(hwnd_, IDT_HOLD_DELAY); // не оставляем таймер задержки висеть
        KillTimer(hwnd_, IDT_APP_MONITOR);
        store_.Save(settings_, loc_);
        if (tray_) tray_->Remove();
        HotkeyManager().UnregisterAll(hwnd_);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

void SettingsPanel::OnHotkey(int id) {
    if (id == kHotkeyCrosshair) {
        if (onToggleCrosshair_) onToggleCrosshair_();
    } else if (id == kHotkeyPanel) {
        ToggleVisibility();
    } else if (id == kHotkeyCenter) {
        settings_.offsetX = settings_.offsetY = 0;
        SyncControls();
        renderer_.Render(overlay_, crosshairVisible_);
        store_.Save(settings_, loc_);
    }
}

void SettingsPanel::OnTrayEvent(LPARAM event) {
    if (event == WM_LBUTTONUP) { // левый клик — открыть окно настроек
        ShowAndFocus();
    } else if (event == WM_RBUTTONUP) {
        POINT p;
        GetCursorPos(&p);
        HMENU menu = CreatePopupMenu();
        AppendMenuW(menu, MF_STRING, kTrayToggleCrosshair, loc_.Text(S_TRAY_TOGGLE));
        AppendMenuW(menu, MF_STRING, kTrayOpenPanel, loc_.Text(S_TRAY_PANEL));
        AppendMenuW(menu, MF_SEPARATOR, 0, nullptr);
        AppendMenuW(menu, MF_STRING, kTrayExit, loc_.Text(S_TRAY_EXIT));
        SetForegroundWindow(hwnd_);
        TrackPopupMenu(menu, TPM_RIGHTBUTTON, p.x, p.y, 0, hwnd_, nullptr);
        DestroyMenu(menu);
        PostMessageW(hwnd_, WM_NULL, 0, 0);
    }
}

void SettingsPanel::OnCommand(int id, int code, LPARAM l) {
    if (code == EN_KILLFOCUS && l) { ParseEdit(id); return; }
    if (id >= ID_PRESET0 && id <= ID_PRESET5) {
        // выбор фигуры больше не молча затирает загруженный PNG
        if (png_.Loaded() && MessageBoxW(hwnd_, loc_.Text(S_ASK_REPLACE_PNG),
                                         loc_.Text(S_APP_TITLE),
                                         MB_YESNO | MB_ICONQUESTION) != IDYES)
            return;
        settings_.preset = id - ID_PRESET0;
        png_.Reset();
        settings_.pngPath.clear();
        UpdatePngButton();
        for (int i = 0; i < 6; i++)
            InvalidateRect(GetDlgItem(hwnd_, ID_PRESET0 + i), nullptr, TRUE);
        Changed();
    } else if (id == ID_COLOR) {
        PickColor(false);
    } else if (id == ID_OC_OUT) {
        PickColor(true);
    } else if (id == ID_CHK_OUT) { // owner-draw: переключаем сами
        settings_.outline = !settings_.outline;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_OUT), nullptr, TRUE);
        Changed();
    } else if (id == ID_CHK_HOLD) { // owner-draw: переключаем сами
        settings_.holdHide = !settings_.holdHide;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_HOLD), nullptr, TRUE);
        if (onHoldHideToggled_) onHoldHideToggled_(); // вкл/выкл хука в App
        Changed();
    } else if (id == ID_CHK_APPBIND) { // owner-draw: переключаем сами
        settings_.appBind = !settings_.appBind;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
        if (onAppBindingChanged_) onAppBindingChanged_(); // таймер/видимость — в App
        Changed();
    } else if (id == ID_BTN_CHOOSE) {
        ChooseAppTarget();
    } else if (id == ID_BTN_CLEAR) {
        settings_.appTarget.clear();
        settings_.appBind = false;
        UpdateAppNameText();
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
        if (onAppBindingChanged_) onAppBindingChanged_();
        Changed();
    } else if (id == ID_CHK_WINSTART) { // owner-draw: переключаем сами
        bool want = !settings_.winStart;
        if (SetWindowsStartup(want)) {
            settings_.winStart = want; // только при успехе записи в реестр
            Changed();
        } else {
            settings_.winStart = false; // пилюля не остаётся «включённой» при неудаче
            MessageBoxW(hwnd_, loc_.Text(S_REG_ERR), loc_.Text(S_APP_TITLE),
                        MB_ICONWARNING | MB_OK);
        }
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_WINSTART), nullptr, TRUE);
    } else if (id == ID_XM) {
        settings_.offsetX = std::max(settings_.offsetX - 0.1f, kMinOffset);
        SetEditFloat(ID_ED_X, settings_.offsetX);
        Changed();
    } else if (id == ID_XP) {
        settings_.offsetX = std::min(settings_.offsetX + 0.1f, kMaxOffset);
        SetEditFloat(ID_ED_X, settings_.offsetX);
        Changed();
    } else if (id == ID_YM) {
        settings_.offsetY = std::max(settings_.offsetY - 0.1f, kMinOffset);
        SetEditFloat(ID_ED_Y, settings_.offsetY);
        Changed();
    } else if (id == ID_YP) {
        settings_.offsetY = std::min(settings_.offsetY + 0.1f, kMaxOffset);
        SetEditFloat(ID_ED_Y, settings_.offsetY);
        Changed();
    } else if (id == ID_PNG) {
        if (png_.Loaded()) {
            png_.Reset();
            settings_.pngPath.clear();
            UpdatePngButton();
            Changed();
        } else if (AddPng()) {
            UpdatePngButton();
        }
    } else if (id == ID_RESET) {
        settings_.Reset();
        png_.Reset();
        SyncControls();
        UpdatePngButton();
        // Reset сам не трогает hook/таймер: отменяем ожидание и автоскрытие,
        // возвращаем hook к дефолтным holdHide/holdHideKey, пересчитываем видимость
        if (onHoldHideResync_) onHoldHideResync_();
        // Reset отключает привязку и автозапуск: гасим таймер наблюдателя и
        // пересчитываем видимость; ключ автозапуска в реестре удаляем,
        // ошибку показываем только при реальной проблеме
        if (onAppBindingChanged_) onAppBindingChanged_();
        if (!SetWindowsStartup(false))
            MessageBoxW(hwnd_, loc_.Text(S_REG_ERR), loc_.Text(S_APP_TITLE),
                        MB_ICONWARNING | MB_OK);
        Changed();
    } else if (id == ID_LANG) {
        loc_.Toggle();
        RefreshTexts();
        if (tray_) tray_->UpdateTip(loc_.Text(S_TRAY_TIP));
        store_.Save(settings_, loc_);
    } else if (id == kTrayExit) { // выход — из меню трея (в окне его нет)
        DestroyWindow(hwnd_);
    } else if (id == kTrayToggleCrosshair) {
        if (onToggleCrosshair_) onToggleCrosshair_();
    } else if (id == kTrayOpenPanel) {
        ToggleVisibility();
    }
}

void SettingsPanel::OnHScroll(HWND tb) {
    int v = (int)SendMessageW(tb, TBM_GETPOS, 0, 0);
    switch (GetDlgCtrlID(tb)) {
    case ID_TB_SIZE:
        settings_.size = v / 10.0f;
        SetEditFloat(ID_ED_SIZE, settings_.size);
        break;
    case ID_TB_TH:
        settings_.thickness = v / 10.0f;
        SetEditFloat(ID_ED_TH, settings_.thickness);
        break;
    case ID_TB_GAP:
        settings_.gap = v / 10.0f;
        SetEditFloat(ID_ED_GAP, settings_.gap);
        break;
    case ID_TB_OP:
        settings_.opacity = v;
        SetDlgItemInt(hwnd_, ID_ED_OP, v, TRUE);
        break;
    case ID_TB_OT:
        settings_.outlineThickness = v / 10.0f;
        SetEditFloat(ID_ED_OT, settings_.outlineThickness);
        break;
    case ID_TB_HD: // миллисекунды напрямую, без /10
        settings_.holdHideDelayMs = v;
        SetDlgItemInt(hwnd_, ID_ED_HD, v, TRUE);
        break;
    default:
        return;
    }
    if (GetFocus() == tb) SetFocus(hwnd_); // убираем пунктирную рамку фокуса вокруг ползунка
    InvalidateRect(tb, nullptr, FALSE); // перерисовываем весь ползунок целиком без шлейфа
    Changed();
}

BOOL SettingsPanel::OnDrawItem(DRAWITEMSTRUCT* d) {
    int id = d->CtlID;
    if (id >= ID_SEC1 && id <= ID_SEC5) { DrawSection(d); return TRUE; }
    if (id >= ID_PRESET0 && id <= ID_PRESET5) {
        DrawPill(d, settings_.preset == id - ID_PRESET0);
        return TRUE;
    }
    if (id == ID_CHK_OUT) { DrawPill(d, settings_.outline); return TRUE; }
    if (id == ID_CHK_HOLD) { DrawPill(d, settings_.holdHide); return TRUE; }
    if (id == ID_CHK_APPBIND) { DrawPill(d, settings_.appBind); return TRUE; }
    if (id == ID_CHK_WINSTART) { DrawPill(d, settings_.winStart); return TRUE; }
    if (id == ID_COLOR) { DrawColorBtn(d, settings_.color); return TRUE; }
    if (id == ID_OC_OUT) { DrawColorBtn(d, settings_.outlineColor); return TRUE; }
    DrawPush(d);
    return TRUE;
}

HWND SettingsPanel::Mk(const wchar_t* cls, const wchar_t* text, DWORD style,
                       int x, int y, int w, int h, int id) {
    HWND c = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE, x, y, w, h,
                             hwnd_, (HMENU)(INT_PTR)id, inst_, nullptr);
    if (wcscmp(cls, L"BUTTON") == 0)
        SetWindowSubclass(c, ButtonSubclass, 0, (DWORD_PTR)this); // hover-подсветка
    SendMessageW(c, WM_SETFONT, (WPARAM)theme_.fontUI, TRUE);
    return c;
}

void SettingsPanel::BuildControls() {
    Mk(L"STATIC", loc_.Text(S_SEC1), SS_OWNERDRAW, 9, 5, 338, 16, ID_SEC1);
    // пресеты — сетка 3 колонки × 2 ряда; выбранная подсвечивается серой подложкой
    for (int i = 0; i < 5; i++)
        Mk(L"BUTTON", loc_.Text(S_NAME0 + i), BS_OWNERDRAW | WS_TABSTOP,
           9 + (i % 3) * 114, 27 + (i / 3) * 32, 110, 28, ID_PRESET0 + i);
    Mk(L"BUTTON", loc_.Text(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 237, 59, 110, 28, ID_COLOR);
    Mk(L"BUTTON", loc_.Text(S_PNG_ADD), BS_OWNERDRAW | WS_TABSTOP, 9, 91, 338, 28, ID_PNG);

    // слайдеры работают в десятых долях пикселя; диапазоны — из констант
    struct Row { const wchar_t* label; int idTb, idEd, mn, mx; };
    Row rows[4] = {{loc_.Text(S_SIZE), ID_TB_SIZE, ID_ED_SIZE, (int)(kMinSize * 10), (int)(kMaxSize * 10)},
                   {loc_.Text(S_THICK), ID_TB_TH, ID_ED_TH, (int)(kMinThickness * 10), (int)(kMaxThickness * 10)},
                   {loc_.Text(S_GAP), ID_TB_GAP, ID_ED_GAP, (int)(kMinGap * 10), (int)(kMaxGap * 10)},
                   {loc_.Text(S_OPACITY), ID_TB_OP, ID_ED_OP, 0, 100}};
    const int stIds[4] = {ID_ST_SIZE, ID_ST_TH, ID_ST_GAP, ID_ST_OP};

    Mk(L"STATIC", loc_.Text(S_SEC2), SS_OWNERDRAW, 9, 125, 338, 16, ID_SEC2);
    for (int i = 0; i < 4; i++) {
        int y = 144 + i * 44;
        HWND st = Mk(L"STATIC", rows[i].label, 0, 16, y, 250, 14, stIds[i]);
        SendMessageW(st, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
        HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 11, y + 16, 258, 20, rows[i].idTb);
        SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG(rows[i].mn, rows[i].mx));
        SendMessageW(tb, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
        SetWindowSubclass(tb, TbWheelProc, 0, 0);
        // ES_NUMBER убран: он запрещает ввод '.' — дробные значения не набрать
        HWND ed = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 273, y + 14, 76, 22,
                     rows[i].idEd);
        SendMessageW(ed, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
        SetWindowSubclass(ed, EditSubclass, 0, (DWORD_PTR)this);
        SetWindowPos(ed, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    }
    int y = 135 + 4 * 44;
    Mk(L"STATIC", loc_.Text(S_SEC3), SS_OWNERDRAW, 9, y + 6, 338, 16, ID_SEC3);
    y += 29; // один ряд: чекбокс | цвет… | слайдер | инпут
    Mk(L"BUTTON", loc_.Text(S_OUTLINE_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, y, 82, 28, ID_CHK_OUT);
    Mk(L"BUTTON", loc_.Text(S_COLOR_BTN), BS_OWNERDRAW | WS_TABSTOP, 95, y, 82, 28, ID_OC_OUT);
    HWND tb = Mk(TRACKBAR_CLASSW, L"", 0, 182, y + 6, 87, 20, ID_TB_OT);
    SendMessageW(tb, TBM_SETRANGE, TRUE, MAKELONG((int)(kMinOutlineThickness * 10),
                                                  (int)(kMaxOutlineThickness * 10)));
    SendMessageW(tb, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    SetWindowSubclass(tb, TbWheelProc, 0, 0);
    HWND ed = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 273, y + 4, 76, 22, ID_ED_OT);
    SendMessageW(ed, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    SetWindowSubclass(ed, EditSubclass, 0, (DWORD_PTR)this);
    SetWindowPos(ed, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    Mk(L"STATIC", loc_.Text(S_SEC4), SS_OWNERDRAW, 9, y + 33, 338, 16, ID_SEC4);
    int yo = y + 58;

    Mk(L"STATIC", loc_.Text(S_OFFX), 0, 13, yo + 4, 13, 16, ID_ST_OFFX);
    HWND ex = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 28, yo, 70, 25, ID_ED_X);
    SendMessageW(ex, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    SetWindowSubclass(ex, EditSubclass, 0, (DWORD_PTR)this);
    SetWindowPos(ex, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 103, yo, 26, 24, ID_XM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 133, yo, 26, 24, ID_XP);

    Mk(L"STATIC", loc_.Text(S_OFFY), 0, 170, yo + 4, 16, 16, ID_ST_OFFY);
    HWND ey = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 186, yo, 70, 25, ID_ED_Y);
    SendMessageW(ey, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    SetWindowSubclass(ey, EditSubclass, 0, (DWORD_PTR)this);
    SetWindowPos(ey, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
    Mk(L"BUTTON", L"−", BS_OWNERDRAW, 261, yo, 26, 24, ID_YM);
    Mk(L"BUTTON", L"+", BS_OWNERDRAW, 291, yo, 26, 24, ID_YP);

    Mk(L"STATIC", loc_.Text(S_SEC5), SS_OWNERDRAW, 9, yo + 32, 338, 16, ID_SEC5);
    // ряд задержки скрытия по зажатию: label | trackbar | edit (мс, шаг 50)
    int yd = yo + 58;
    HWND stHd = Mk(L"STATIC", loc_.Text(S_HOLD_DELAY), 0, 13, yd + 4, 250, 14, ID_ST_HD);
    SendMessageW(stHd, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    HWND tbHd = Mk(TRACKBAR_CLASSW, L"", 0, 11, yd + 22, 258, 20, ID_TB_HD);
    SendMessageW(tbHd, TBM_SETRANGE, TRUE, MAKELONG(0, 2000));
    SendMessageW(tbHd, TBM_SETLINESIZE, 0, 10); // шаг стрелками и колесом — 10 мс
    SendMessageW(tbHd, TBM_SETPAGESIZE, 0, 10);
    SendMessageW(tbHd, WM_UPDATEUISTATE, MAKEWPARAM(UIS_SET, UISF_HIDEFOCUS), 0);
    SetWindowSubclass(tbHd, TbWheelProc, 0, 0);
    HWND edHd = Mk(L"EDIT", L"", ES_AUTOHSCROLL | ES_CENTER, 273, yd + 20, 76, 22, ID_ED_HD);
    SendMessageW(edHd, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    SetWindowSubclass(edHd, EditSubclass, 0, (DWORD_PTR)this);
    SetWindowPos(edHd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);

    int yb = yd + 52;
    // привязка к приложению: пилюля | выбрать | очистить; ниже — имя цели
    Mk(L"BUTTON", loc_.Text(S_APPBIND_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, yb, 176, 28,
       ID_CHK_APPBIND);
    Mk(L"BUTTON", loc_.Text(S_CHOOSE), BS_OWNERDRAW | WS_TABSTOP, 190, yb, 76, 28,
       ID_BTN_CHOOSE);
    Mk(L"BUTTON", loc_.Text(S_CLEAR), BS_OWNERDRAW | WS_TABSTOP, 271, yb, 76, 28,
       ID_BTN_CLEAR);
    HWND stApp = Mk(L"STATIC", L"", 0, 13, yb + 36, 340, 14, ID_ST_APP);
    SendMessageW(stApp, WM_SETFONT, (WPARAM)theme_.fontMono, TRUE);
    Mk(L"BUTTON", loc_.Text(S_WINSTART_CHK), BS_OWNERDRAW | WS_TABSTOP, 9, yb + 58, 176, 28,
       ID_CHK_WINSTART);
    UpdateAppNameText();

    yb += 96; // кнопки ниже блока привязки: выход — крестик или трей
    Mk(L"BUTTON", L"ru | en", BS_OWNERDRAW | WS_TABSTOP, 9, yb, 76, 28, ID_LANG);
    Mk(L"BUTTON", loc_.Text(S_RESET), BS_OWNERDRAW | WS_TABSTOP, 90, yb, 76, 28, ID_RESET);
    Mk(L"BUTTON", loc_.Text(S_HOLD_CHK), BS_OWNERDRAW | WS_TABSTOP, 171, yb, 176, 28,
       ID_CHK_HOLD);
}

void SettingsPanel::SyncControls() {
    if (!hwnd_) return;
    // пресеты и чекбокс — owner-draw: состояние в данных, перерисовка вручную
    for (int i = 0; i < 6; i++)
        InvalidateRect(GetDlgItem(hwnd_, ID_PRESET0 + i), nullptr, TRUE);
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_OUT), nullptr, TRUE);
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_HOLD), nullptr, TRUE);
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_WINSTART), nullptr, TRUE);
    UpdateAppNameText();
    SendDlgItemMessageW(hwnd_, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(settings_.size));
    SendDlgItemMessageW(hwnd_, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(settings_.thickness));
    SendDlgItemMessageW(hwnd_, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(settings_.gap));
    SendDlgItemMessageW(hwnd_, ID_TB_OP, TBM_SETPOS, TRUE, settings_.opacity);
    SendDlgItemMessageW(hwnd_, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(settings_.outlineThickness));
    SetEditFloat(ID_ED_OT, settings_.outlineThickness);
    SetEditFloat(ID_ED_SIZE, settings_.size);
    SetEditFloat(ID_ED_TH, settings_.thickness);
    SetEditFloat(ID_ED_GAP, settings_.gap);
    SetDlgItemInt(hwnd_, ID_ED_OP, settings_.opacity, TRUE);
    SetEditFloat(ID_ED_X, settings_.offsetX);
    SetEditFloat(ID_ED_Y, settings_.offsetY);
    SendDlgItemMessageW(hwnd_, ID_TB_HD, TBM_SETPOS, TRUE, settings_.holdHideDelayMs);
    SetDlgItemInt(hwnd_, ID_ED_HD, settings_.holdHideDelayMs, TRUE);
    // цветные индикаторы показывают актуальные цвета
    InvalidateRect(GetDlgItem(hwnd_, ID_COLOR), nullptr, TRUE);
    InvalidateRect(GetDlgItem(hwnd_, ID_OC_OUT), nullptr, TRUE);
}

void SettingsPanel::PickColor(bool outline) {
    CHOOSECOLORW cc{};
    cc.lStructSize = sizeof(cc);
    cc.hwndOwner = hwnd_;
    cc.lpCustColors = customColors_;
    Gdiplus::Color c = outline ? settings_.outlineColor : settings_.color;
    cc.rgbResult = RGB(c.GetR(), c.GetG(), c.GetB());
    cc.Flags = CC_FULLOPEN | CC_RGBINIT;
    if (ChooseColorW(&cc)) {
        Gdiplus::Color newColor(255, GetRValue(cc.rgbResult), GetGValue(cc.rgbResult),
                                GetBValue(cc.rgbResult));
        if (outline) settings_.outlineColor = newColor;
        else settings_.color = newColor;
        Changed();
        // обновить индикатор цвета на кнопке
        InvalidateRect(GetDlgItem(hwnd_, outline ? ID_OC_OUT : ID_COLOR), nullptr, TRUE);
    }
}

void SettingsPanel::SetEditFloat(int id, float v) {
    wchar_t s[32];
    swprintf_s(s, L"%.1f", v);
    SetDlgItemTextW(hwnd_, id, s);
}

void SettingsPanel::ParseEdit(int id) {
    wchar_t buf[32];
    if (!GetDlgItemTextW(hwnd_, id, buf, 32)) return;

    // заменяем любую запятую на точку перед разбором числа
    for (wchar_t* p = buf; *p; ++p) {
        if (*p == L',') *p = L'.';
    }

    wchar_t* end = nullptr;
    float v = (float)wcstod(buf, &end);
    // теперь ввод вида "1,5" или "0,2" считается валидным
    bool valid = end != buf && (end == nullptr || *end == L'\0');
    if (valid) {
        switch (id) {
        case ID_ED_SIZE:
            settings_.size = std::clamp(v, kMinSize, kMaxSize);
            SendDlgItemMessageW(hwnd_, ID_TB_SIZE, TBM_SETPOS, TRUE, PxToTb(settings_.size));
            break;
        case ID_ED_TH:
            settings_.thickness = std::clamp(v, kMinThickness, kMaxThickness);
            SendDlgItemMessageW(hwnd_, ID_TB_TH, TBM_SETPOS, TRUE, PxToTb(settings_.thickness));
            break;
        case ID_ED_GAP:
            settings_.gap = std::clamp(v, kMinGap, kMaxGap);
            SendDlgItemMessageW(hwnd_, ID_TB_GAP, TBM_SETPOS, TRUE, PxToTb(settings_.gap));
            break;
        case ID_ED_OP:
            settings_.opacity = std::clamp((int)v, 0, 100);
            SendDlgItemMessageW(hwnd_, ID_TB_OP, TBM_SETPOS, TRUE, settings_.opacity);
            break;
        case ID_ED_OT:
            settings_.outlineThickness = std::clamp(v, kMinOutlineThickness, kMaxOutlineThickness);
            SendDlgItemMessageW(hwnd_, ID_TB_OT, TBM_SETPOS, TRUE, PxToTb(settings_.outlineThickness));
            break;
        case ID_ED_HD: // целое число миллисекунд 0..2000
            settings_.holdHideDelayMs = std::clamp((int)v, 0, 2000);
            SendDlgItemMessageW(hwnd_, ID_TB_HD, TBM_SETPOS, TRUE, settings_.holdHideDelayMs);
            break;
        case ID_ED_X: settings_.offsetX = std::clamp(v, kMinOffset, kMaxOffset); break;
        case ID_ED_Y: settings_.offsetY = std::clamp(v, kMinOffset, kMaxOffset); break;
        default: return;
        }
    }
    switch (id) {
    case ID_ED_SIZE: SetEditFloat(id, settings_.size); break;
    case ID_ED_TH: SetEditFloat(id, settings_.thickness); break;
    case ID_ED_GAP: SetEditFloat(id, settings_.gap); break;
    case ID_ED_OP: SetDlgItemInt(hwnd_, id, settings_.opacity, TRUE); break;
    case ID_ED_OT: SetEditFloat(id, settings_.outlineThickness); break;
    case ID_ED_HD: SetDlgItemInt(hwnd_, id, settings_.holdHideDelayMs, TRUE); break;
    case ID_ED_X: SetEditFloat(id, settings_.offsetX); break;
    case ID_ED_Y: SetEditFloat(id, settings_.offsetY); break;
    default: return;
    }
    if (valid) Changed();
}

bool SettingsPanel::AddPng() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = loc_.Text(S_PNG_FILTER);
    ofn.nFilterIndex = 1;
    ofn.lpstrTitle = loc_.Text(S_PNG_DLG_TITLE);
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return false;
    if (!png_.Load(path)) {
        MessageBoxW(hwnd_, loc_.Text(S_ERR_PNG), loc_.Text(S_APP_TITLE), MB_ICONERROR | MB_OK);
        return false;
    }
    settings_.pngPath = path;
    Changed();
    return true;
}

// подпись кнопки PNG зависит от того, загружена ли картинка
void SettingsPanel::UpdatePngButton() {
    SetDlgItemTextW(hwnd_, ID_PNG, loc_.Text(png_.Loaded() ? S_PNG_REMOVE : S_PNG_ADD));
}

// выбор целевого приложения: только exe, сохраняем базовое имя файла
bool SettingsPanel::ChooseAppTarget() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW ofn{};
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hwnd_;
    ofn.lpstrFile = path;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrFilter = loc_.Text(S_EXE_FILTER);
    ofn.nFilterIndex = 1;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&ofn)) return false; // отмена диалога — настройки не трогаем
    // храним только базовое имя файла: процессы сравниваются по szExeFile
    const wchar_t* name = path;
    if (const wchar_t* sep = wcsrchr(path, L'\\')) name = sep + 1;
    else if (const wchar_t* sep = wcsrchr(path, L'/')) name = sep + 1;
    settings_.appTarget = name;
    settings_.appBind = true; // выбрали exe — привязка включается сразу
    UpdateAppNameText();
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
    if (onAppBindingChanged_) onAppBindingChanged_();
    Changed();
    return true;
}

void SettingsPanel::UpdateAppNameText() {
    SetDlgItemTextW(hwnd_, ID_ST_APP, settings_.appTarget.empty() ? loc_.Text(S_NOT_SELECTED)
                                                                 : settings_.appTarget.c_str());
}

// при смене языка обновляем все подписи (BuildControls вызывается один раз)
void SettingsPanel::RefreshTexts() {
    if (!hwnd_) return;
    SetWindowTextW(hwnd_, loc_.Text(S_PANEL_TITLE));
    SetDlgItemTextW(hwnd_, ID_ST_SIZE, loc_.Text(S_SIZE));
    SetDlgItemTextW(hwnd_, ID_ST_TH, loc_.Text(S_THICK));
    SetDlgItemTextW(hwnd_, ID_ST_GAP, loc_.Text(S_GAP));
    SetDlgItemTextW(hwnd_, ID_ST_OP, loc_.Text(S_OPACITY));
    SetDlgItemTextW(hwnd_, ID_ST_OFFX, loc_.Text(S_OFFX));
    SetDlgItemTextW(hwnd_, ID_ST_HD, loc_.Text(S_HOLD_DELAY));
    SetDlgItemTextW(hwnd_, ID_ST_OFFY, loc_.Text(S_OFFY));
    for (int i = 0; i < 5; i++) {
        SetDlgItemTextW(hwnd_, ID_SEC1 + i, loc_.Text(S_SEC1 + i));
        InvalidateRect(GetDlgItem(hwnd_, ID_SEC1 + i), nullptr, TRUE);
    }
    for (int i = 0; i < 5; i++) {
        SetDlgItemTextW(hwnd_, ID_PRESET0 + i, loc_.Text(S_NAME0 + i));
        InvalidateRect(GetDlgItem(hwnd_, ID_PRESET0 + i), nullptr, TRUE);
    }
    SetDlgItemTextW(hwnd_, ID_COLOR, loc_.Text(S_COLOR_BTN));
    SetDlgItemTextW(hwnd_, ID_OC_OUT, loc_.Text(S_COLOR_BTN));
    SetDlgItemTextW(hwnd_, ID_CHK_OUT, loc_.Text(S_OUTLINE_CHK));
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_OUT), nullptr, TRUE);
    SetDlgItemTextW(hwnd_, ID_CHK_HOLD, loc_.Text(S_HOLD_CHK));
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_HOLD), nullptr, TRUE);
    SetDlgItemTextW(hwnd_, ID_CHK_APPBIND, loc_.Text(S_APPBIND_CHK));
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
    SetDlgItemTextW(hwnd_, ID_BTN_CHOOSE, loc_.Text(S_CHOOSE));
    SetDlgItemTextW(hwnd_, ID_BTN_CLEAR, loc_.Text(S_CLEAR));
    SetDlgItemTextW(hwnd_, ID_CHK_WINSTART, loc_.Text(S_WINSTART_CHK));
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_WINSTART), nullptr, TRUE);
    UpdateAppNameText(); // «не выбрано» зависит от языка, appTarget — нет
    SetDlgItemTextW(hwnd_, ID_RESET, loc_.Text(S_RESET));
    UpdatePngButton();
    // owner-draw контролы при смене текста сами не перерисовываются
    const int btns[] = {ID_LANG, ID_COLOR, ID_OC_OUT, ID_PNG, ID_RESET,
                        ID_XM, ID_XP, ID_YM, ID_YP, ID_BTN_CHOOSE, ID_BTN_CLEAR};
    for (int id : btns)
        InvalidateRect(GetDlgItem(hwnd_, id), nullptr, TRUE);
}

void SettingsPanel::Changed() {
    renderer_.Render(overlay_, crosshairVisible_);
    SetTimer(hwnd_, IDT_SAVE, 400, nullptr);
}

// рамка + подложка скруглённой кнопки; active — серая подложка вместо фона
void SettingsPanel::FrameInk(HDC dc, const RECT& r, bool active) const {
    HBRUSH bg = CreateSolidBrush(active ? UiTheme::kFill : UiTheme::kBg);
    FillRect(dc, &r, bg);
    DeleteObject(bg);

    HBRUSH ink = CreateSolidBrush(UiTheme::kInk);
    FrameRect(dc, &r, ink); // внешний контур 1 px по всем 4 сторонам
    if (active) {
        RECT inner = r;
        InflateRect(&inner, -1, -1);
        FrameRect(dc, &inner, ink); // второй внутренний контур 1 px — итого ровные 2 px везде
    }
    DeleteObject(ink);
}

// кнопка: hover/выбранная — серая подложка + чёткая рамка
void SettingsPanel::DrawPush(DRAWITEMSTRUCT* d) const {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    // фон контрола стирается системной серой кистью — перекрываем фоном сами,
    // иначе остаются «серые углы» и призраки старого текста после смены языка
    FillRect(dc, &r, theme_.bgBrush);
    bool active = (d->itemState & ODS_SELECTED) || hotButton_ == d->hwndItem;
    FrameInk(dc, r, active);
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, UiTheme::kInk);
    HGDIOBJ oldF = SelectObject(dc, theme_.fontUI);
    DrawTextW(dc, buf, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldF);
}

// второстепенное текстовое действие: без рамки, серый текст, hover — графит
void SettingsPanel::DrawGhost(DRAWITEMSTRUCT* d) const {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, theme_.bgBrush);
    bool hot = hotButton_ == d->hwndItem;
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, hot ? UiTheme::kInk : UiTheme::kMute);
    HGDIOBJ oldF = SelectObject(dc, theme_.fontUI);
    DrawTextW(dc, buf, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(dc, oldF);
}

// кнопка-индикатор цвета: текст слева, цветной квадрат 12px с рамкой справа
void SettingsPanel::DrawColorBtn(DRAWITEMSTRUCT* d, Gdiplus::Color c) const {
    HDC dc = d->hDC;
    RECT r = d->rcItem;
    FillRect(dc, &r, theme_.bgBrush);
    FrameInk(dc, r, hotButton_ == d->hwndItem);
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, UiTheme::kInk);
    HGDIOBJ oldF = SelectObject(dc, theme_.fontUI);
    RECT tr = r;
    tr.left += 12;
    tr.right -= 24;
    DrawTextW(dc, buf, -1, &tr, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    RECT ir{ r.right - 22, (r.top + r.bottom) / 2 - 6, r.right - 10, (r.top + r.bottom) / 2 + 6 };
    HBRUSH cb = CreateSolidBrush(RGB(c.GetR(), c.GetG(), c.GetB()));
    FillRect(dc, &ir, cb);
    DeleteObject(cb);
    HBRUSH ink = CreateSolidBrush(UiTheme::kInk);
    FrameRect(dc, &ir, ink);
    DeleteObject(ink);
    SelectObject(dc, oldF);
}

// выбранная пилюля: та же инверсия, состояние приходит из данных (не из системы)
void SettingsPanel::DrawPill(DRAWITEMSTRUCT* d, bool selected) const {
    d->itemState = (d->itemState & ~ODS_SELECTED) | (selected ? ODS_SELECTED : 0);
    DrawPush(d);
}

// секционный заголовок: uppercase-моно + тонкая линия до правого края
void SettingsPanel::DrawSection(DRAWITEMSTRUCT* d) const {
    HDC dc = d->hDC;
    wchar_t buf[96];
    GetWindowTextW(d->hwndItem, buf, 96);
    RECT r = d->rcItem;
    FillRect(dc, &r, theme_.bgBrush);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, UiTheme::kMute);
    HGDIOBJ oldF = SelectObject(dc, theme_.fontHead);
    DrawTextW(dc, buf, -1, &r, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    SIZE ts;
    GetTextExtentPointW(dc, buf, lstrlenW(buf), &ts);
    HPEN pen = CreatePen(PS_SOLID, 1, UiTheme::kLine);
    HPEN oldP = (HPEN)SelectObject(dc, pen);
    int cy = (r.top + r.bottom) / 2 + 1;
    MoveToEx(dc, r.left + ts.cx + 8, cy, nullptr);
    LineTo(dc, r.right, cy);
    SelectObject(dc, oldP);
    DeleteObject(pen);
    SelectObject(dc, oldF);
}

// подкласс трекбара: прокрутка колесиком над слайдером (dwRefData не используется)
static LRESULT CALLBACK TbWheelProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                    UINT_PTR, DWORD_PTR) {
    if (m == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        // шаг — line size трекбара: у пиксельных слайдеров 1 (0.1 px / 1%),
        // у задержки скрытия 10 мс; не вычисляем шаг сами
        int step = (int)SendMessageW(h, TBM_GETLINESIZE, 0, 0);
        if (step <= 0) step = 1;
        if (delta < 0) step = -step;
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

// hover-эффект у owner-draw кнопок: система сама их не подсвечивает,
// поэтому следим за курсором сами
LRESULT CALLBACK SettingsPanel::ButtonSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                               UINT_PTR, DWORD_PTR refData) {
    auto* self = (SettingsPanel*)refData;
    if (m == WM_MOUSEMOVE) {
        if (self->hotButton_ != h) {
            HWND old = self->hotButton_;
            self->hotButton_ = h;
            if (old) InvalidateRect(old, nullptr, TRUE);
            InvalidateRect(h, nullptr, TRUE);
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
        }
    } else if (m == WM_MOUSELEAVE && self->hotButton_ == h) {
        self->hotButton_ = nullptr;
        InvalidateRect(h, nullptr, TRUE);
    }
    return DefSubclassProc(h, m, w, l);
}

// поля ввода: Enter применяет значение сразу; рамка со скруглением рисуется
// вместо стандартного WS_BORDER
LRESULT CALLBACK SettingsPanel::EditSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                             UINT_PTR, DWORD_PTR refData) {
    auto* self = (SettingsPanel*)refData;
    if (m == WM_GETDLGCODE) {
        // разрешаем полю ввода самому получать Enter (VK_RETURN), чтобы
        // IsDialogMessageW не перехватывал его в цикле сообщений
        return DefSubclassProc(h, m, w, l) | DLGC_WANTALLKEYS;
    }
    if (m == WM_MOUSEWHEEL) {
        int delta = GET_WHEEL_DELTA_WPARAM(w);
        int dir = (delta > 0) ? 1 : -1;
        int id = GetDlgCtrlID(h);

        // у поля есть парный ползунок (ID ползунка всегда на 1 меньше)
        int tbId = 0;
        switch (id) {
        case ID_ED_SIZE: tbId = ID_TB_SIZE; break;
        case ID_ED_TH:   tbId = ID_TB_TH;   break;
        case ID_ED_GAP:  tbId = ID_TB_GAP;  break;
        case ID_ED_OP:   tbId = ID_TB_OP;   break;
        case ID_ED_OT:   tbId = ID_TB_OT;   break;
        case ID_ED_HD:   tbId = ID_TB_HD;   break;
        }

        if (tbId) {
            HWND tb = GetDlgItem(GetParent(h), tbId);
            // шаг — line size трекбара: 1 (0.1 px) у пиксельных, 10 мс у задержки
            int step = (int)SendMessageW(tb, TBM_GETLINESIZE, 0, 0);
            if (step <= 0) step = 1;
            int pos = (int)SendMessageW(tb, TBM_GETPOS, 0, 0) + dir * step;
            int mn = (int)SendMessageW(tb, TBM_GETRANGEMIN, 0, 0);
            int mx = (int)SendMessageW(tb, TBM_GETRANGEMAX, 0, 0);
            pos = std::clamp(pos, mn, mx);
            SendMessageW(tb, TBM_SETPOS, TRUE, pos);
            SendMessageW(GetParent(h), WM_HSCROLL, MAKEWPARAM(TB_THUMBPOSITION, pos), (LPARAM)tb);
        } else if (id == ID_ED_X || id == ID_ED_Y) {
            // для X и Y ползунков нет — меняем значение напрямую на 0.1 px
            float& val = (id == ID_ED_X) ? self->settings_.offsetX : self->settings_.offsetY;
            val = std::clamp(roundf((val + dir * 0.1f) * 10.0f) / 10.0f, kMinOffset, kMaxOffset);
            self->SetEditFloat(id, val);
            self->Changed();
        }
        return 0;
    }
    if (m == WM_NCCALCSIZE && w) {
        RECT& rc = ((NCCALCSIZE_PARAMS*)l)->rgrc[0];
        rc.left += 2;
        rc.right -= 2;
        rc.top += (GetDlgCtrlID(h) == ID_ED_X || GetDlgCtrlID(h) == ID_ED_Y) ? 5 : 3;
        rc.bottom -= 2;
        return 0;
    }
    if (m == WM_NCPAINT) {
        RECT wr;
        GetWindowRect(h, &wr);
        OffsetRect(&wr, -wr.left, -wr.top);
        HDC dc = GetWindowDC(h);
        FillRect(dc, &wr, self->theme_.bgBrush);
        HPEN pen = CreatePen(PS_SOLID, 1, UiTheme::kInk);
        HGDIOBJ op = SelectObject(dc, pen);
        HGDIOBJ ob = SelectObject(dc, GetStockObject(NULL_BRUSH));
        RoundRect(dc, 0, 0, wr.right - 1, wr.bottom - 1, UiTheme::kRadius * 2, UiTheme::kRadius * 2);
        SelectObject(dc, op);
        SelectObject(dc, ob);
        DeleteObject(pen);
        ReleaseDC(h, dc);
        return 0;
    }
    if (m == WM_KEYDOWN && w == VK_RETURN) {
        self->ParseEdit(GetDlgCtrlID(h));
        // ParseEdit переписывает текст (SetDlgItemTextW сбрасывает каретку
        // в начало) — возвращаем каретку в конец, к месту редактирования
        int len = GetWindowTextLengthW(h);
        SendMessageW(h, EM_SETSEL, len, len);
        return 0;
    }
    return DefSubclassProc(h, m, w, l);
}

} // namespace flicksight
