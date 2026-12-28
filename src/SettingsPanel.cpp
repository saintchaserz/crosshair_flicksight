#include "SettingsPanel.h"
#include "CrosshairPresetCatalog.h"
#include "HoldKeyBindingController.h"
#include "HotkeyManager.h"
#include "SettingsPanelView.h"
#include "SettingsSaveController.h"
#include "TrayController.h"
#include "UiIds.h"
#include <commctrl.h>
#include <commdlg.h>
#include <algorithm>

namespace flicksight {

SettingsPanel::SettingsPanel(Settings& settings, Localization& loc, ISettingsStore& store,
    IStartupManager& startup, PngImage& png, const UiTheme& theme, TrayIcon* tray)
    : settings_(settings), loc_(loc), store_(store), startup_(startup),
      png_(png), theme_(theme), tray_(tray) {}

SettingsPanel::~SettingsPanel() = default;

bool SettingsPanel::Create(HINSTANCE inst) {
    inst_ = inst;
    taskbarCreatedMessage_ = RegisterWindowMessageW(L"TaskbarCreated");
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
        373, 778, nullptr, nullptr, inst_, this);
    if (!hwnd_) return false;
    SendMessageW(hwnd_, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(theme_.iconTray));
    SendMessageW(hwnd_, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(theme_.iconApp));
    InitializeComponents();
    return true;
}

bool SettingsPanel::BuildControls() {
    view_ = std::make_unique<SettingsPanelView>(hwnd_, settings_, loc_, png_, theme_);
    view_->SetChangeHandler([this] { Changed(); });
    return view_->BuildControls();
}

void SettingsPanel::InitializeComponents() {
    save_ = std::make_unique<SettingsSaveController>(hwnd_, settings_, loc_, store_);
    save_->SetChangeHandler([this] { if (onRenderCrosshair_) onRenderCrosshair_(); });

    holdBinding_ = std::make_unique<HoldKeyBindingController>(hwnd_, settings_, loc_);
    holdBinding_->SetChangeHandler([this] { Changed(); });
    holdBinding_->SetResyncHandler([this] { if (onHoldHideResync_) onHoldHideResync_(); });
    holdBinding_->AttachButton();

    if (tray_) {
        trayController_ = std::make_unique<TrayController>(hwnd_, *tray_, loc_);
        trayController_->SetToggleHandler([this] { if (onToggleCrosshair_) onToggleCrosshair_(); });
        trayController_->SetOpenHandler([this] { ShowAndFocus(); });
        trayController_->SetExitHandler([this] { DestroyWindow(hwnd_); });
    }
}

void SettingsPanel::ShowAndFocus() {
    if (bindDialog_ && bindDialog_->IsOpen()) {
        SetForegroundWindow(bindDialog_->Handle());
        return;
    }
    ShowWindow(hwnd_, SW_SHOW);
    SetForegroundWindow(hwnd_);
}

void SettingsPanel::ToggleVisibility() {
    if (IsWindowVisible(hwnd_)) ShowWindow(hwnd_, SW_HIDE);
    else { ShowWindow(hwnd_, SW_SHOW); SetForegroundWindow(hwnd_); }
}

bool SettingsPanel::HandleDialogMessage(MSG& msg) {
    if (bindDialog_ && bindDialog_->IsOpen())
        return IsDialogMessageW(bindDialog_->Handle(), &msg) != FALSE;
    return IsDialogMessageW(hwnd_, &msg) != FALSE;
}

bool SettingsPanel::SaveSettings(bool notifyOnError) {
    return save_ && save_->Save(notifyOnError);
}

void SettingsPanel::SyncControls() {
    if (view_) view_->SyncControls();
    if (holdBinding_) holdBinding_->UpdateButton();
}

void SettingsPanel::UpdatePngButton() {
    if (view_) view_->UpdatePngButton();
}

void SettingsPanel::Changed() {
    if (save_) save_->Changed();
}

LRESULT CALLBACK SettingsPanel::WindowProc(HWND h, UINT m, WPARAM w, LPARAM l) {
    SettingsPanel* self = reinterpret_cast<SettingsPanel*>(GetWindowLongPtrW(h, GWLP_USERDATA));
    if (m == WM_CREATE) {
        self = static_cast<SettingsPanel*>(reinterpret_cast<CREATESTRUCT*>(l)->lpCreateParams);
        self->hwnd_ = h;
        SetWindowLongPtrW(h, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(self));
    }
    return self ? self->HandleMessage(m, w, l) : DefWindowProcW(h, m, w, l);
}

LRESULT SettingsPanel::HandleMessage(UINT m, WPARAM w, LPARAM l) {
    if (taskbarCreatedMessage_ != 0 && m == taskbarCreatedMessage_) {
        if (trayController_) trayController_->RecreateIcon();
        return 0;
    }
    switch (m) {
    case WM_CREATE:
        return BuildControls() ? 0 : -1;
    case WM_CLOSE:
        ShowWindow(hwnd_, SW_HIDE);
        return 0;
    case WM_HOLD_STATE_CHANGED:
        if (onHoldStateFromHook_) onHoldStateFromHook_(w != 0);
        return 0;
    case WM_HOTKEY:
        OnHotkey(static_cast<int>(w));
        return 0;
    case WM_QUERYENDSESSION:
        if (save_) save_->Flush(); else store_.Save(settings_, loc_);
        return TRUE;
    case WM_TRAY:
        if (trayController_) trayController_->HandleEvent(static_cast<LPARAM>(l));
        return 0;
    case WM_TIMER:
        if (w == IDT_SAVE) { if (save_) save_->OnTimer(); }
        else if (w == IDT_HOLD_DELAY) {
            KillTimer(hwnd_, IDT_BIND_POLL);
        KillTimer(hwnd_, IDT_HOLD_DELAY);
            if (onHoldDelayElapsed_) onHoldDelayElapsed_();
        } else if (w == IDT_APP_MONITOR) { if (onAppMonitorTick_) onAppMonitorTick_(); }
        else if (w == IDT_MONITOR_POS) { if (onMonitorPosTick_) onMonitorPosTick_(); }
        else if (w == IDT_BIND_POLL) { if (holdBinding_) holdBinding_->Poll(); }
        return 0;
    case WM_HSCROLL:
        if (view_) view_->OnHScroll(reinterpret_cast<HWND>(l));
        return 0;
    case WM_NOTIFY: {
        LRESULT result = 0;
        if (view_ && view_->HandleCustomDraw(reinterpret_cast<NMHDR*>(l), result)) return result;
        break;
    }
    case WM_DRAWITEM:
        return view_ ? view_->OnDrawItem(reinterpret_cast<DRAWITEMSTRUCT*>(l)) : FALSE;
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC dc = reinterpret_cast<HDC>(w);
        SetTextColor(dc, UiTheme::kInk);
        SetBkColor(dc, UiTheme::kBg);
        return reinterpret_cast<LRESULT>(theme_.bgBrush);
    }
    case WM_COMMAND:
        OnCommand(LOWORD(w), HIWORD(w), l);
        return 0;
    case WM_DESTROY:
        if (bindDialog_) {
            bindDialog_->onOpened = nullptr;
            bindDialog_->onClosed = nullptr;
            bindDialog_->onChanged = nullptr;
            bindDialog_->Close();
        }
        KillTimer(hwnd_, IDT_BIND_POLL);
        KillTimer(hwnd_, IDT_HOLD_DELAY);
        KillTimer(hwnd_, IDT_APP_MONITOR);
        KillTimer(hwnd_, IDT_MONITOR_POS);
        if (save_) save_->Flush(); else store_.Save(settings_, loc_);
        if (tray_) tray_->Remove();
        HotkeyManager().UnregisterAll(hwnd_);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd_, m, w, l);
}

void SettingsPanel::OnHotkey(int id) {
    const int action = id - kHotkeyBaseId;
    if (action < 0 || action >= static_cast<int>(HotkeyActionCount)) return;
    switch (static_cast<HotkeyAction>(action)) {
    case HotkeyToggleCrosshair:
        if (onToggleCrosshair_) onToggleCrosshair_();
        break;
    case HotkeyTogglePanel:
        ToggleVisibility();
        break;
    case HotkeyCenterCrosshair:
        settings_.offsetX = settings_.offsetY = 0;
        SyncControls();
        if (onRenderCrosshair_) onRenderCrosshair_();
        SaveSettings(true);
        break;
    default:
        break;
    }
}

void SettingsPanel::OnCommand(int id, int code, LPARAM l) {
    if (code == EN_KILLFOCUS && l) { if (view_) view_->ParseEdit(id); return; }
    if (trayController_ && trayController_->HandleCommand(id)) return;

    if (const auto* preset = FindCrosshairPreset(id - ID_PRESET0)) {
        if (png_.Loaded() && MessageBoxW(hwnd_, loc_.Text(S_ASK_REPLACE_PNG),
            loc_.Text(S_APP_TITLE), MB_YESNO | MB_ICONQUESTION) != IDYES) return;
        settings_.preset = preset->id;
        png_.Reset();
        settings_.pngPath.clear();
        view_->UpdatePngButton();
        SyncControls();
        Changed();
    } else if (id == ID_COLOR) {
        view_->PickColor(false);
    } else if (id == ID_OC_OUT) {
        view_->PickColor(true);
    } else if (id == ID_CHK_OUT) {
        settings_.outline = !settings_.outline;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_OUT), nullptr, TRUE);
        Changed();
    } else if (id == ID_CHK_HOLD) {
        settings_.holdHide = !settings_.holdHide;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_HOLD), nullptr, TRUE);
        if (onHoldHideToggled_) onHoldHideToggled_();
        Changed();
    } else if (id == ID_BTN_HOLD_KEY) {
        holdBinding_->Begin();
    } else if (id == ID_BTN_BINDS) {
        if (!bindDialog_) {
            bindDialog_ = std::make_unique<BindDialog>(settings_, loc_, theme_);
            bindDialog_->onOpened = [this] { if (onBindModal_) onBindModal_(true); };
            bindDialog_->onClosed = [this] {
                holdBinding_->UpdateButton();
                if (onBindModal_) onBindModal_(false);
                Changed();
            };
            bindDialog_->onChanged = [this] { Changed(); };
        }
        bindDialog_->Show(hwnd_);
    } else if (id == ID_CHK_APPBIND) {
        if (settings_.appTarget.empty()) return;
        settings_.appBind = !settings_.appBind;
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
        if (onAppBindingChanged_) onAppBindingChanged_();
        Changed();
    } else if (id == ID_BTN_CHOOSE) {
        ChooseAppTarget();
    } else if (id == ID_BTN_CLEAR) {
        settings_.appTarget.clear();
        settings_.appBind = false;
        view_->UpdateAppNameText();
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
        if (onAppBindingChanged_) onAppBindingChanged_();
        Changed();
    } else if (id == ID_CHK_WINSTART) {
        const bool wanted = !settings_.winStart;
        if (startup_.SetEnabled(wanted)) {
            settings_.winStart = wanted;
            Changed();
        } else {
            MessageBoxW(hwnd_, loc_.Text(S_REG_ERR), loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
        }
        InvalidateRect(GetDlgItem(hwnd_, ID_CHK_WINSTART), nullptr, TRUE);
    } else if (id == ID_XM || id == ID_XP || id == ID_YM || id == ID_YP) {
        float& value = (id == ID_XM || id == ID_XP) ? settings_.offsetX : settings_.offsetY;
        const float delta = (id == ID_XM || id == ID_YM) ? -0.1f : 0.1f;
        value = std::clamp(value + delta, kMinOffset, kMaxOffset);
        view_->SetEditFloat((id == ID_XM || id == ID_XP) ? ID_ED_X : ID_ED_Y, value);
        Changed();
    } else if (id == ID_PNG) {
        if (png_.Loaded()) {
            png_.Reset();
            settings_.pngPath.clear();
            view_->UpdatePngButton();
            Changed();
        } else if (AddPng()) {
            view_->UpdatePngButton();
        }
    } else if (id == ID_RESET) {
        const bool startupBeforeReset = settings_.winStart;
        settings_.Reset();
        png_.Reset();
        SyncControls();
        view_->UpdatePngButton();
        if (onHoldHideResync_) onHoldHideResync_();
        if (onCrosshairReset_) onCrosshairReset_();
        if (onAppBindingChanged_) onAppBindingChanged_();
        if (!startup_.SetEnabled(false)) {
            settings_.winStart = startupBeforeReset;
            MessageBoxW(hwnd_, loc_.Text(S_REG_ERR), loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
        }
        SyncControls();
        if (onHotkeysChanged_) onHotkeysChanged_();
        Changed();
    } else if (id == ID_LANG) {
        loc_.Toggle();
        if (holdBinding_->IsBinding()) holdBinding_->Cancel();
        view_->RefreshTexts();
        holdBinding_->UpdateButton();
        if (trayController_) trayController_->UpdateTip();
        SaveSettings(true);
    } else if (id == ID_EXIT_APP) {
        DestroyWindow(hwnd_);
    }
}

bool SettingsPanel::AddPng() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = hwnd_;
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = loc_.Text(S_PNG_FILTER);
    dialog.nFilterIndex = 1;
    dialog.lpstrTitle = loc_.Text(S_PNG_DLG_TITLE);
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&dialog)) return false;
    if (!png_.Load(path)) {
        MessageBoxW(hwnd_, loc_.Text(S_ERR_PNG), loc_.Text(S_APP_TITLE), MB_ICONERROR | MB_OK);
        return false;
    }
    settings_.pngPath = path;
    if (settings_.size < 4.0f) settings_.size = 24.0f;
    SyncControls();
    Changed();
    return true;
}

bool SettingsPanel::ChooseAppTarget() {
    wchar_t path[MAX_PATH] = {};
    OPENFILENAMEW dialog{};
    dialog.lStructSize = sizeof(dialog);
    dialog.hwndOwner = hwnd_;
    dialog.lpstrFile = path;
    dialog.nMaxFile = MAX_PATH;
    dialog.lpstrFilter = loc_.Text(S_EXE_FILTER);
    dialog.nFilterIndex = 1;
    dialog.Flags = OFN_FILEMUSTEXIST | OFN_HIDEREADONLY;
    if (!GetOpenFileNameW(&dialog)) return false;
    settings_.appTarget = path;
    settings_.appBind = true;
    view_->UpdateAppNameText();
    InvalidateRect(GetDlgItem(hwnd_, ID_CHK_APPBIND), nullptr, TRUE);
    if (onAppBindingChanged_) onAppBindingChanged_();
    Changed();
    return true;
}

} // namespace flicksight
