#include "App.h"

#include <commctrl.h>
#include <gdiplus.h>
#include <string>
#include <tlhelp32.h> // CreateToolhelp32Snapshot: наблюдение за целевым процессом

#include "HotkeyManager.h"
#include "UiIds.h"

namespace flicksight {

namespace {

// RAII-обёртка инициализации/выключения GDI+
class GdiplusGuard {
public:
    GdiplusGuard() {
        Gdiplus::GdiplusStartupInput input;
        ok_ = Gdiplus::GdiplusStartup(&token_, &input, nullptr) == Gdiplus::Ok;
    }
    ~GdiplusGuard() {
        if (ok_) Gdiplus::GdiplusShutdown(token_);
    }
    bool Ok() const { return ok_; }

private:
    ULONG_PTR token_ = 0;
    bool ok_ = false;
};

} // namespace

App::App(HINSTANCE inst)
    : inst_(inst), renderer_(settings_, png_),
      panel_(settings_, loc_, store_, png_, renderer_, theme_, &tray_) {}

int App::Run() {
    // один экземпляр: повторный запуск лишь показывает панель существующего
    HANDLE single = CreateMutexW(nullptr, TRUE, L"Local\\FlickSightSingleInstance");
    if (GetLastError() == ERROR_ALREADY_EXISTS) {
        HWND existing = FindWindowW(SettingsPanel::kClassName, nullptr);
        if (existing) {
            ShowWindow(existing, SW_SHOW);
            SetForegroundWindow(existing);
        }
        return 0;
    }

    GdiplusGuard gdi;
    if (!gdi.Ok()) return 1;
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_BAR_CLASSES };
    InitCommonControlsEx(&ic);

    theme_.Create(inst_);
    // первый запуск (ini ещё нет) — показываем панель, дальше стартуем в трей
    const bool firstRun = !store_.Exists();
    store_.Load(settings_, loc_);

    if (!overlay_.Create(inst_) || !panel_.Create(inst_)) {
        MessageBoxW(nullptr, loc_.Text(S_ERR_WINDOWS), loc_.Text(S_APP_TITLE),
                    MB_ICONERROR | MB_OK);
        return 1;
    }
    // оверлей создаётся видимым: гасим до инициализации, чтобы прицел не мигал,
    // если сохранённая привязка ждёт процесс, который ещё не запущен
    ShowWindow(overlay_.Handle(), SW_HIDE);
    panel_.SetOverlay(overlay_.Handle());
    panel_.SetToggleCrosshairHandler([this] { ToggleCrosshair(); });
    panel_.SetHoldHideToggledHandler([this] {
        ResyncHoldHide();
        holdHide_.SetEnabled(settings_.holdHide); // может синхронно дернуть OnHoldHideChanged(false)
        ApplyCrosshairVisibility();
    });
    panel_.SetHoldHideResyncHandler([this] { // путь ID_RESET
        holdHide_.SetKey(settings_.holdHideKey);   // Reset мог вернуть дефолтный ключ
        holdHide_.SetEnabled(settings_.holdHide);
        ResyncHoldHide();
    });
    panel_.SetHoldDelayElapsedHandler([this] { OnHoldDelayElapsed(); });
    panel_.SetAppBindingChangedHandler([this] { SyncAppBinding(); });
    panel_.SetAppMonitorTickHandler([this] { AppMonitorTick(); });
    holdHide_.SetKey(settings_.holdHideKey);
    holdHide_.SetHeldChangedHandler([this](bool held) { OnHoldHideChanged(held); });
    holdHide_.SetEnabled(settings_.holdHide); // неуспех хука некритичен
    overlay_.SetDisplayChangedHandler([this] {
        // в период ожидания кнопка уже зажата, но прицел ещё виден —
        // ориентируемся на итоговую видимость, а не на holdActive_
        bool visible = IsCrosshairEffectivelyVisible();
        if (!visible) {
            ShowWindow(overlay_.Handle(), SW_HIDE);
            return;
        }
        renderer_.Render(overlay_.Handle(), true);
    });

    ShowWindow(panel_.Handle(), firstRun ? SW_SHOW : SW_HIDE);
    UpdateWindow(panel_.Handle());

    std::wstring hotkeyError;
    if (!HotkeyManager().RegisterAll(panel_.Handle(), loc_, hotkeyError))
        MessageBoxW(panel_.Handle(), hotkeyError.c_str(), loc_.Text(S_APP_TITLE),
                    MB_ICONWARNING | MB_OK);

    if (!settings_.pngPath.empty() && !png_.Load(settings_.pngPath))
        settings_.pngPath.clear();
    panel_.SyncControls();
    panel_.UpdatePngButton();
    // первая проверка цели ДО первого показа + старт таймера наблюдателя;
    // конечное состояние решает ApplyCrosshairVisibility() внутри
    SyncAppBinding();
    overlay_.PinTopmost();

    tray_.SetTarget(panel_.Handle(), theme_.iconTray);
    tray_.Add(loc_.Text(S_TRAY_TIP));

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        // Tab-навигация по панели; Enter в полях по-прежнему ловит подкласс EDIT
        if (!IsDialogMessageW(panel_.Handle(), &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }

    // bitmap GDI+ освобождаем до GdiplusShutdown
    png_.Reset();
    theme_.Destroy();
    return 0;
}

void App::ToggleCrosshair() {
    crosshairVisible_ = !crosshairVisible_; // только ручное намерение; итог решает Apply
    ApplyCrosshairVisibility();
}

bool App::IsCrosshairEffectivelyVisible() const {
    return crosshairVisible_ && !holdHideActive_ && (!settings_.appBind || appTargetRunning_);
}

void App::ApplyCrosshairVisibility() {
    bool visible = IsCrosshairEffectivelyVisible();
    ShowWindow(overlay_.Handle(), visible ? SW_SHOWNOACTIVATE : SW_HIDE);
    if (visible) renderer_.Render(overlay_.Handle(), true);
    // пилюля панели следует итоговой видимости, а не ручному флагу:
    // при выключенной цели Ctrl+Alt+G меняет намерение, но не показывает прицел
    panel_.SetCrosshairVisible(visible);
}

void App::CancelHoldDelay() {
    KillTimer(panel_.Handle(), IDT_HOLD_DELAY); // идемпотентно
}

void App::ResyncHoldHide() {
    CancelHoldDelay();
    holdHideActive_ = false;
    ApplyCrosshairVisibility();
}

void App::OnHoldDelayElapsed() {
    // панель уже сделала KillTimer; защита от устаревшего WM_TIMER в очереди
    if (holdActive_ && settings_.holdHide) {
        holdHideActive_ = true;
        ApplyCrosshairVisibility();
    }
}

bool App::IsAppTargetRunning() {
    if (settings_.appTarget.empty()) return false;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    // временная ошибка snapshot — НЕ закрытие цели: держим прошлое состояние,
    // чтобы прицел не мигал
    if (snap == INVALID_HANDLE_VALUE) return appTargetRunning_;
    PROCESSENTRY32W pe{};
    pe.dwSize = sizeof(pe);
    bool found = false;
    if (Process32FirstW(snap, &pe)) {
        do {
            if (_wcsicmp(pe.szExeFile, settings_.appTarget.c_str()) == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return found;
}

void App::SyncAppBinding() {
    KillTimer(panel_.Handle(), IDT_APP_MONITOR); // повторная активация — без дублей
    if (!settings_.appBind || settings_.appTarget.empty()) {
        appTargetRunning_ = false; // формула через settings_.appBind: прицел как раньше
    } else {
        appTargetRunning_ = IsAppTargetRunning(); // немедленная проверка
        SetTimer(panel_.Handle(), IDT_APP_MONITOR, 1000, nullptr);
    }
    ApplyCrosshairVisibility();
}

void App::AppMonitorTick() {
    if (!settings_.appBind || settings_.appTarget.empty()) return;
    bool running = IsAppTargetRunning();
    if (running == appTargetRunning_) {
        // состояние не изменилось: подтянуть окно к итоговому состоянию без Render
        ShowWindow(overlay_.Handle(), IsCrosshairEffectivelyVisible() ? SW_SHOWNOACTIVATE
                                                                      : SW_HIDE);
        return;
    }
    appTargetRunning_ = running;
    // цель закрылась: панель не должна висеть поверх чужих окон
    // (сама не уничтожается — только SW_HIDE)
    if (!running) ShowWindow(panel_.Handle(), SW_HIDE);
    ApplyCrosshairVisibility();
}

void App::OnHoldHideChanged(bool held) {
    if (holdActive_ == held) return; // перехода состояния нет — ничего не делаем
    holdActive_ = held;
    if (!held) {
        CancelHoldDelay();
        holdHideActive_ = false;
        ApplyCrosshairVisibility(); // отпускание всегда мгновенное
        return;
    }
    // нажатие: начинаем из чистого состояния
    holdHideActive_ = false;
    CancelHoldDelay();
    if (settings_.holdHide) {
        if (settings_.holdHideDelayMs == 0) {
            holdHideActive_ = true;
        } else if (SetTimer(panel_.Handle(), IDT_HOLD_DELAY,
                            (UINT)settings_.holdHideDelayMs, nullptr) == 0) {
            holdHideActive_ = true; // fallback: таймер не создан — скрыть сразу
        }
    }
    ApplyCrosshairVisibility();
}

} // namespace flicksight
