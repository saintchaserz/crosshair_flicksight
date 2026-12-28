#include "BindDialog.h"
#include "HotkeyManager.h"
#include "HotkeyCatalog.h"
#include "UiIds.h"
#include <commctrl.h>

namespace flicksight {

namespace {
constexpr wchar_t kClassName[] = L"FlickBindDialog";
constexpr UINT_PTR kTimerPoll = 1;
constexpr int kIdValue0 = 200; // кликабельные поля комбинаций: 200..202
constexpr int kIdName0  = 300; // подписи действий с пунктирной рамкой: 300..302
constexpr int kIdClose  = 110;

// Подгоняет размер окна ровно под раскладку контролов:
// содержимое занимает x=10..354, y=8..136 плюс симметричные отступы.
void FitDialogToContent(HWND hwnd) {
    constexpr DWORD kStyle = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_POPUP;
    constexpr DWORD kExStyle = WS_EX_DLGMODALFRAME | WS_EX_TOPMOST;
    const int contentHeight = 42 + static_cast<int>(HotkeyActionCount) * 34;
    RECT wr{0, 0, 364, contentHeight};
    AdjustWindowRectEx(&wr, kStyle, FALSE, kExStyle);
    SetWindowPos(hwnd, nullptr, 0, 0, wr.right - wr.left, wr.bottom - wr.top,
                 SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
}
}

BindDialog::BindDialog(Settings& s, const Localization& loc, const UiTheme& theme)
    : settings_(s), loc_(loc), theme_(theme) {
    const auto* descriptors = GetHotkeyDescriptors();
    for (size_t i = 0; i < HotkeyDescriptorCount(); ++i) {
        const auto& descriptor = descriptors[i];
        rows_[i] = {&s.hotkeys[descriptor.action], descriptor.displayName, true};
    }
}

void BindDialog::DrawName(DRAWITEMSTRUCT* d) const {
    HBRUSH bg = CreateSolidBrush(UiTheme::kBg);
    FillRect(d->hDC, &d->rcItem, bg);
    DeleteObject(bg);

    wchar_t text[128]{};
    GetWindowTextW(d->hwndItem, text, 128);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, UiTheme::kInk);
    HGDIOBJ oldFont = SelectObject(d->hDC, theme_.fontUI);

    RECT rc = d->rcItem;
    InflateRect(&rc, -4, -2); // небольшой внутренний отступ от пунктира
    DrawTextW(d->hDC, text, -1, &rc,
              DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(d->hDC, oldFont);
}

void BindDialog::Show(HWND owner) {
    if (hwnd_) { SetForegroundWindow(hwnd_); return; }
    owner_ = owner;
    ru_ = loc_.Language() == Localization::kRussian;

    HINSTANCE inst = (HINSTANCE)GetWindowLongPtrW(owner, GWLP_HINSTANCE);
    WNDCLASSW wc{};
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = inst;
    wc.lpszClassName = kClassName;
    wc.hbrBackground = theme_.bgBrush;
    wc.hIcon = theme_.iconApp;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

        // Центрируем диалог над кнопкой «bind keys…» на панели.
    // Если кнопку не нашли — запасной вариант: центр окна панели.
    RECT rcAnchor{};
    HWND bindBtn = GetDlgItem(owner, ID_BTN_BINDS);
    if (bindBtn)
        GetWindowRect(bindBtn, &rcAnchor);
    else
        GetWindowRect(owner, &rcAnchor);

    constexpr int kDlgW = 380, kDlgH = 200;
    int x = (rcAnchor.left + rcAnchor.right) / 2 - kDlgW / 2;
    int y = (rcAnchor.top + rcAnchor.bottom) / 2 - kDlgH / 2;

    // Не даём окну вылезти за пределы рабочей области монитора,
    // на котором находится кнопка (учитывается и панель задач).
    HMONITOR mon = MonitorFromRect(&rcAnchor, MONITOR_DEFAULTTONEAREST);
    MONITORINFO mi{ sizeof(mi) };
    if (mon && GetMonitorInfoW(mon, &mi)) {
        if (x < mi.rcWork.left) x = mi.rcWork.left;
        if (y < mi.rcWork.top) y = mi.rcWork.top;
        if (x + kDlgW > mi.rcWork.right) x = mi.rcWork.right - kDlgW;
        if (y + kDlgH > mi.rcWork.bottom) y = mi.rcWork.bottom - kDlgH;
    }

    controlsOk_ = true;
    hwnd_ = CreateWindowExW(WS_EX_DLGMODALFRAME | WS_EX_TOPMOST, kClassName,
                            ru_ ? L"flicksight" : L"flicksight",
                            WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_POPUP,
                            x, y, kDlgW, kDlgH,
                            owner, nullptr, inst, this);
    if (!hwnd_) {
        MessageBoxW(owner,
                    ru_ ? L"Не удалось создать окно привязки клавиш."
                        : L"Failed to create the key binding window.",
                    L"flicksight", MB_ICONERROR | MB_OK);
        return;
    }

    // Иконка приложения в заголовке и системном меню.
    // iconApp — разделяемая (LoadIconW), iconTray — наша копия из UiTheme,
    // обе живут дольше диалога, уничтожать их здесь не нужно.
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, (LPARAM)theme_.iconApp);
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, (LPARAM)theme_.iconTray);

    // Блокируем панель, пока открыто окно привязок.
    EnableWindow(owner_, FALSE);
    modalActive_ = true;
    if (onOpened) onOpened();

    ShowWindow(hwnd_, SW_SHOW);
    UpdateWindow(hwnd_);
}

void BindDialog::Close() {
    if (hwnd_) DestroyWindow(hwnd_);
}

LRESULT CALLBACK BindDialog::WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    auto* self = (BindDialog*)GetWindowLongPtrW(h, GWLP_USERDATA);
    if (m == WM_CREATE) {
        self = (BindDialog*)((CREATESTRUCT*)l)->lpCreateParams;
        self->hwnd_ = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, (LONG_PTR)self);
    }
    return self ? self->HandleMessage(m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT BindDialog::HandleMessage(UINT m, WPARAM w, LPARAM l) {
    switch (m) {
    case WM_DRAWITEM: {
        auto* d = (DRAWITEMSTRUCT*)l;
        if (d->CtlType == ODT_BUTTON) {
            const int id = GetDlgCtrlID(d->hwndItem);
            if (id >= kIdValue0 && id < kIdValue0 + static_cast<int>(HotkeyActionCount))
                DrawValue(d);   // поле комбинации: моноширинный шрифт
            else
                DrawButton(d);  // «Закрыть»
        } else if (d->CtlType == ODT_STATIC) {
            DrawName(d);        // подписи действий с пунктирной рамкой
        }
        return TRUE;
    }

    case WM_CTLCOLORSTATIC: {
        // Обычные статики (имена действий, подсказка) — в цветах панели.
        HDC dc = (HDC)w;
        SetTextColor(dc, UiTheme::kInk);
        SetBkColor(dc, UiTheme::kBg);
        return (LRESULT)theme_.bgBrush;
    }
    case WM_CREATE:
        if (!BuildControls())
            return -1;
        FitDialogToContent(hwnd_); // убрать пустые места по краям окна
        return 0;

    case WM_COMMAND: {
        const int id = LOWORD(w);
        if (id >= kIdValue0 && id < kIdValue0 + static_cast<int>(HotkeyActionCount)) {
            BeginCapture(id - kIdValue0);   // клик по самой комбинации
        } else if (id == kIdClose) {
            DestroyWindow(hwnd_);
        }
        return 0;
    }

    case WM_ACTIVATE:
        // Не назначаем клавиши, нажатые в другом приложении после Alt+Tab.
        if (LOWORD(w) == WA_INACTIVE && captureRow_ >= 0)
            CancelCapture();
        break;

    case WM_TIMER:
        if (w == kTimerPoll) PollCapture();
        return 0;

    case WM_CLOSE:
        DestroyWindow(hwnd_);
        return 0;

    case WM_DESTROY: {
        KillTimer(hwnd_, kTimerPoll);
        captureRow_ = -1;
        hwnd_ = nullptr;
        const bool wasModal = modalActive_;
        modalActive_ = false;
        // Разблокируем владельца только если диалог действительно был открыт.
        // При ошибке WM_CREATE панель не блокировалась и onClosed не нужен.
        if (wasModal && owner_ && IsWindow(owner_)) {
            EnableWindow(owner_, TRUE);
            SetForegroundWindow(owner_);
        }
        if (wasModal && onClosed) onClosed();
        return 0;
    }
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

bool BindDialog::BuildControls() {
    auto mk = [&](const wchar_t* cls, const wchar_t* text, DWORD style,
                  int x, int y, int w, int h, int id) {
        HWND c = CreateWindowExW(0, cls, text, style | WS_CHILD | WS_VISIBLE,
                                 x, y, w, h, hwnd_, (HMENU)(INT_PTR)id,
                                 (HINSTANCE)GetWindowLongPtrW(hwnd_, GWLP_HINSTANCE), nullptr);
        if (!c) {
            controlsOk_ = false;
            return static_cast<HWND>(nullptr);
        }
        SendMessageW(c, WM_SETFONT, (WPARAM)theme_.fontUI, TRUE);
        if (wcscmp(cls, L"BUTTON") == 0)
            SetWindowSubclass(c, BtnSubclass, 0, (DWORD_PTR)this); // hover-подсветка
        return c;
    };

    for (size_t i = 0; i < HotkeyActionCount; ++i) {
        const int row = static_cast<int>(i);
        const int y = 8 + row * 34;
        // Подпись действия — owner-draw статик с пунктирной рамкой.
        rows_[i].name  = mk(L"STATIC", loc_.Text(rows_[i].displayName),
                              SS_OWNERDRAW, 10, y, 167, 26, kIdName0 + row);
        // Поле комбинации — это и есть кнопка назначения: клик → BeginCapture.
        // Заодно расширилось на место удалённой кнопки «change».
        rows_[i].value = mk(L"BUTTON", L"", BS_OWNERDRAW | WS_TABSTOP,
                              187, y, 167, 26, kIdValue0 + row);
        UpdateRowText(row);
    }
    mk(L"BUTTON", loc_.Text(S_BIND_SAVE_CLOSE), BS_OWNERDRAW | WS_TABSTOP,
       10, 8 + static_cast<int>(HotkeyActionCount) * 34, 344, 26, kIdClose);
    return controlsOk_;
}

void BindDialog::UpdateRowText(int row) {
    Row& r = rows_[row];
    SetWindowTextW(r.value, HotkeyToString(r.binding->modifiers, r.binding->vk).c_str());
    InvalidateRect(r.value, nullptr, TRUE); // owner-draw: перерисовать вручную
}

void BindDialog::SetStatus(const std::wstring& text) {
    // Отдельной статусной строки нет: сообщения показываем в заголовке,
    // чтобы под кнопкой «save / close» не оставалось пустой полосы.
    std::wstring title = L"flicksight";
    if (!text.empty()) {
        title += L" — ";
        title += text;
    }
    SetWindowTextW(hwnd_, title.c_str());
}

void BindDialog::BeginCapture(int row) {
    if (captureRow_ >= 0) CancelCapture();
    captureRow_ = row;
    for (int vk = 0; vk < 256; ++vk)
        wasDown_[vk] = (GetAsyncKeyState(vk) & 0x8000) != 0;
    SetWindowTextW(rows_[row].value, ru_ ? L"..." : L"...");
    InvalidateRect(rows_[row].value, nullptr, TRUE);
    if (!SetTimer(hwnd_, kTimerPoll, 15, nullptr)) {
        KillTimer(hwnd_, kTimerPoll);
        UpdateRowText(row);
        captureRow_ = -1;
        SetStatus(ru_ ? L"Не удалось запустить опрос клавиш."
                      : L"Failed to start key polling.");
    }
}

void BindDialog::CancelCapture() {
    if (captureRow_ < 0) return;
    KillTimer(hwnd_, kTimerPoll);
    UpdateRowText(captureRow_);
    captureRow_ = -1;
    SetStatus(L"");
}

void BindDialog::PollCapture() {
    if (captureRow_ < 0) { KillTimer(hwnd_, kTimerPoll); return; }
    if (GetForegroundWindow() != hwnd_) {
        CancelCapture();
        return;
    }
    Row& r = rows_[captureRow_];

    int mods = 0;
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) mods |= MOD_CONTROL;
    if (GetAsyncKeyState(VK_MENU)    & 0x8000) mods |= MOD_ALT;
    if (GetAsyncKeyState(VK_SHIFT)   & 0x8000) mods |= MOD_SHIFT;
    if (GetAsyncKeyState(VK_LWIN)    & 0x8000) mods |= MOD_WIN;
    if (GetAsyncKeyState(VK_RWIN)    & 0x8000) mods |= MOD_WIN;

    auto isModifier = [](int vk) {
        return vk == VK_CONTROL || vk == VK_LCONTROL || vk == VK_RCONTROL ||
               vk == VK_MENU || vk == VK_LMENU || vk == VK_RMENU ||
               vk == VK_SHIFT || vk == VK_LSHIFT || vk == VK_RSHIFT ||
               vk == VK_LWIN || vk == VK_RWIN;
    };
    auto isMouse = [](int vk) {
        return vk == VK_LBUTTON || vk == VK_RBUTTON || vk == VK_MBUTTON ||
               vk == VK_XBUTTON1 || vk == VK_XBUTTON2;
    };

    for (int vk = 1; vk <= 254; ++vk) {
        const bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        const bool was = wasDown_[vk];
        wasDown_[vk] = down;
        if (!down || was) continue; // только переход «не зажата → зажата»

        if (vk == VK_ESCAPE) { CancelCapture(); return; }
        if (isModifier(vk)) continue;
        if (r.isGlobal && (isMouse(vk) || mods == 0)) {
            SetStatus(ru_ ? L"Нужны Ctrl/Alt/Shift/Win + клавиша."
                          : L"Need Ctrl/Alt/Shift/Win + key.");
            continue;
        }

        // Дубликаты среди трёх глобальных комбинаций запрещены.
        if (r.isGlobal) {
            bool dup = false;
            for (size_t i = 0; i < HotkeyActionCount; ++i) {
                if (i == captureRow_) continue;
                if (rows_[i].binding->vk == vk && rows_[i].binding->modifiers == mods) dup = true;
            }
            if (dup) { SetStatus(ru_ ? L"Комбинация уже занята другим действием."
                                     : L"Combo already used by another action."); continue; }

            // Проверка доступности: комбинация может быть занята другой программой.
            if (!RegisterHotKey(hwnd_, 999, mods | MOD_NOREPEAT, vk)) {
                SetStatus(ru_ ? L"Комбинация занята другой программой."
                              : L"This combo is taken by another program.");
                continue;
            }
            UnregisterHotKey(hwnd_, 999);
        }

        // Успех: записываем в настройки.
        r.binding->vk = vk;
        r.binding->modifiers = mods;
        KillTimer(hwnd_, kTimerPoll);
        const int finished = captureRow_;
        captureRow_ = -1;
        UpdateRowText(finished);
        SetStatus(ru_ ? L"Назначено." : L"Assigned.");

        if (onChanged) onChanged();
        return;
    }
}

// рамка + подложка: 1 px обычно, 2 px и серая заливка при hover/нажатии —
// точно как SettingsPanel::FrameInk
void BindDialog::FrameInk(HDC dc, const RECT& r, bool active) const {
    HBRUSH bg = CreateSolidBrush(active ? UiTheme::kFill : UiTheme::kBg);
    FillRect(dc, &r, bg);
    DeleteObject(bg);

    HBRUSH ink = CreateSolidBrush(UiTheme::kInk);
    FrameRect(dc, &r, ink);
    if (active) {
        RECT inner = r;
        InflateRect(&inner, -1, -1);
        FrameRect(dc, &inner, ink);
    }
    DeleteObject(ink);
}

void BindDialog::DrawButton(DRAWITEMSTRUCT* d) const {
    const bool hot = (hotButton_ == d->hwndItem);
    const bool pressed = (d->itemState & ODS_SELECTED) != 0;
    FrameInk(d->hDC, d->rcItem, hot || pressed);

    wchar_t text[128]{};
    GetWindowTextW(d->hwndItem, text, 128);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, UiTheme::kInk);
    HGDIOBJ oldFont = SelectObject(d->hDC, theme_.fontUI);

    RECT rc = d->rcItem;
    if (pressed) OffsetRect(&rc, 1, 1); // лёгкое «вдавливание» при нажатии
    DrawTextW(d->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, oldFont);
}

void BindDialog::DrawValue(DRAWITEMSTRUCT* d) const {
    const int id = GetDlgCtrlID(d->hwndItem);
    // Подсвечиваем рамку, если именно это поле сейчас ждёт клавишу,
    // либо на него наведён курсор.
    const bool active = (captureRow_ >= 0 && id == kIdValue0 + captureRow_) ||
                        (hotButton_ == d->hwndItem) ||
                        (d->itemState & ODS_SELECTED);
    // Сплошная кнопочная рамка: при наведении/назначении — заливка kFill
    // и двойной контур, как у остальных кнопок FlickSight.
    FrameInk(d->hDC, d->rcItem, active);

    wchar_t text[128]{};
    GetWindowTextW(d->hwndItem, text, 128);
    SetBkMode(d->hDC, TRANSPARENT);
    SetTextColor(d->hDC, UiTheme::kInk);
    HGDIOBJ oldFont = SelectObject(d->hDC, theme_.fontMono);

    RECT rc = d->rcItem;
    InflateRect(&rc, -2, -2);
    if (d->itemState & ODS_SELECTED)
        OffsetRect(&rc, 1, 1); // вдавливание при нажатии — видно, что это кнопка
    DrawTextW(d->hDC, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(d->hDC, oldFont);
}

LRESULT CALLBACK BindDialog::BtnSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                         UINT_PTR, DWORD_PTR refData) {
    auto* self = (BindDialog*)refData;
    if (!self) // страховка: без контекста просто передаём сообщение дальше
        return DefSubclassProc(h, m, w, l);

    switch (m) {
    case WM_SETCURSOR: {
        // Над полями комбинаций — курсор «рука»: понятно, что они кликабельны.
        const int id = GetDlgCtrlID(h);
        if (id >= kIdValue0 && id < kIdValue0 + static_cast<int>(HotkeyActionCount)) {
            SetCursor(LoadCursorW(nullptr, IDC_HAND));
            return TRUE;
        }
        break;
    }
    case WM_MOUSEMOVE:
        if (self->hotButton_ != h) {
            self->hotButton_ = h;
            InvalidateRect(h, nullptr, TRUE);
            TRACKMOUSEEVENT tme{ sizeof(tme), TME_LEAVE, h, 0 };
            TrackMouseEvent(&tme);
        }
        break;

    case WM_MOUSELEAVE:
        // Гасим hover только своей кнопки: поздний WM_MOUSELEAVE от соседней
        // не должен сбрасывать подсветку текущей.
        if (self->hotButton_ == h)
            self->hotButton_ = nullptr;
        InvalidateRect(h, nullptr, TRUE);
        break;

    case WM_NCDESTROY:
        // Не оставляем висячий HWND: дескрипторы переиспользуются Windows.
        if (self->hotButton_ == h)
            self->hotButton_ = nullptr;
        RemoveWindowSubclass(h, BtnSubclass, 0);
        break;
    }
    // Все необработанные сообщения — через DefSubclassProc.
    return DefSubclassProc(h, m, w, l);
}

} // namespace flicksight