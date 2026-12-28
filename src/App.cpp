#include "App.h"
#include "WinStartup.h"
#include "GdiplusRuntime.h"
#include "SingleInstance.h"

#include <algorithm>
#include <commctrl.h>
#include <gdiplus.h>
#include <string>
#include <vector>
#include <tlhelp32.h> // CreateToolhelp32Snapshot: наблюдение за целевым процессом

#include "HotkeyManager.h"
#include "UiIds.h"

namespace flicksight {



App::App(HINSTANCE inst)
    : inst_(inst), store_(storeService_), startup_(startupService_),
      rendererService_(settings_, png_), renderer_(rendererService_),
      panel_(settings_, loc_, store_, startup_, png_, theme_, &tray_) {}

int App::Run() {
    SingleInstanceGuard single;
    if (!single.Valid()) {
        MessageBoxW(nullptr, L"Не удалось создать mutex запуска.",
                    L"flicksight", MB_ICONERROR | MB_OK);
        return 1;
    }
    if (single.AlreadyExists()) {
        if (!ActivateExistingInstance()) {
            MessageBoxW(nullptr,
                L"FlickSight, возможно, уже запускается.\n"
                L"Если панель не появилась, проверьте значок в трее "
                L"или завершите зависший FlickSight.exe в диспетчере задач.",
                L"flicksight", MB_ICONINFORMATION | MB_OK);
        }
        return 0;
    }

    GdiplusRuntime gdi;
    if (!gdi.Ok()) return 1;
    INITCOMMONCONTROLSEX ic{ sizeof(ic), ICC_BAR_CLASSES };
    InitCommonControlsEx(&ic);

    // первый запуск (ini ещё нет) — показываем панель, дальше стартуем в трей
    const bool firstRun = !store_.Exists();
    store_.Load(settings_, loc_);
    settings_.winStart = startup_.IsEnabled();

    if (!theme_.Create(inst_)) {
        theme_.Destroy(); // освобождаем частично созданные ресурсы
        MessageBoxW(nullptr, loc_.Text(S_ERR_WINDOWS), loc_.Text(S_APP_TITLE),
                    MB_ICONERROR | MB_OK);
        return 1;
    }

        // Оверлей создаём в текущем контексте процесса (PerMonitorV2 — чёткие пиксели прицела).
        const bool overlayOk = overlay_.Create(inst_);

        // Панель создаём с DPI_AWARENESS_CONTEXT_UNAWARE: Windows сама масштабирует
        // окно и дочерние контролы целиком, поэтому жёсткая вёрстка в пикселях не ломается.
        // Требуется Windows 10 1607+ (функция доступна динамически для надёжности).
        bool panelOk = false;
        HMODULE user32 = GetModuleHandleW(L"user32.dll");
        using SetThreadDpiCtxFn = DPI_AWARENESS_CONTEXT(WINAPI*)(DPI_AWARENESS_CONTEXT);
        if (user32) {
            auto setCtx = reinterpret_cast<SetThreadDpiCtxFn>(
                GetProcAddress(user32, "SetThreadDpiAwarenessContext"));
            if (setCtx) {
                DPI_AWARENESS_CONTEXT oldCtx =
                    setCtx(DPI_AWARENESS_CONTEXT_UNAWARE);
                panelOk = panel_.Create(inst_);
                setCtx(oldCtx); // обязательно возвращаем прежний контекст потока
            } else {
                panelOk = panel_.Create(inst_);
            }
        } else {
            panelOk = panel_.Create(inst_);
        }

        if (!overlayOk || !panelOk) {
        MessageBoxW(nullptr, loc_.Text(S_ERR_WINDOWS), loc_.Text(S_APP_TITLE),
                    MB_ICONERROR | MB_OK);
        return 1;
    }
    // оверлей создаётся видимым: гасим до инициализации, чтобы прицел не мигал,
    // если сохранённая привязка ждёт процесс, который ещё не запущен
    ShowWindow(overlay_.Handle(), SW_HIDE);
    panel_.SetToggleCrosshairHandler([this] { ToggleCrosshair(); });
    // Пользователь переключил чекбокс holdHide.
    panel_.SetHoldHideToggledHandler([this] {
        SyncHoldHideHook(true);
    });

    // Вызывается и после Reset, и после нового назначения клавиши в PollHoldKeyBinding.
    panel_.SetHoldHideResyncHandler([this] {
        SyncHoldHideHook(true);
    });
    panel_.SetHoldDelayElapsedHandler([this] { OnHoldDelayElapsed(); });
    panel_.SetAppBindingChangedHandler([this] { SyncAppBinding(); });
    panel_.SetCrosshairResetHandler([this] {
        crosshairVisible_ = true; // восстанавливаем ручное намерение
        ApplyCrosshairVisibility();
    });
        // Панель просит перерисовку прицела — рисуем строго на targetMonitor_
    // и только если прицел сейчас должен быть виден.
    panel_.SetRenderCrosshairHandler([this] {
        if (IsCrosshairEffectivelyVisible())
            renderer_.Render(overlay_.Handle(), true, targetMonitor_);
    });
    panel_.SetAppMonitorTickHandler([this] { AppMonitorTick(); });
    panel_.SetMonitorPosTickHandler([this] {
        if (UpdateTargetMonitor())
            ApplyCrosshairVisibility();
    });
    
    // Сообщение от hook приходит через обычную очередь HWND панели.
    panel_.SetHoldStateFromHookHandler([this](bool held) {
        OnHoldHideChanged(held);
    });

    auto registerHotkeys = [this] {
        std::wstring err;
        if (!HotkeyManager().RegisterAll(panel_.Handle(), settings_, loc_, err))
            MessageBoxW(panel_.Handle(), err.c_str(), loc_.Text(S_APP_TITLE),
                        MB_ICONWARNING | MB_OK);
    };

    // Пока открыто окно привязок, глобальные хоткеи сняты — иначе они
    // срабатывали бы прямо во время назначения. После закрытия — перерегистрация.
    panel_.SetBindModalHandler([this, registerHotkeys](bool open) {
        if (open)
            HotkeyManager().UnregisterAll(panel_.Handle());
        else
            registerHotkeys();
    });
    // Reset меняет сочетания в settings_: сначала снимаем старые регистрации.
    panel_.SetHotkeysChangedHandler([this, registerHotkeys] {
        HotkeyManager().UnregisterAll(panel_.Handle());
        registerHotkeys();
    });

    holdHide_.SetHeldChangedHandler([this](bool held) {
        const HWND target = panel_.Handle();
        if (target) {
            // Не вызываем OnHoldHideChanged прямо здесь: это callback хука.
            // Сообщение адресовано конкретному окну и не теряется
            // во вложенных циклах MessageBox / OpenFileDialog.
            PostMessageW(target, WM_HOLD_STATE_CHANGED,
                        static_cast<WPARAM>(held), 0);
        }
    });

    // На старте проверяем реальный успех установки, но видимость оверлея
    // впервые окончательно выставит SyncAppBinding() ниже — без мигания.
    SyncHoldHideHook(true, false);

    overlay_.SetDisplayChangedHandler([this] {
        // в период ожидания кнопка уже зажата, но прицел ещё виден —
        // ориентируемся на итоговую видимость, а не на holdActive_
        bool visible = IsCrosshairEffectivelyVisible();
        if (!visible) {
            ShowWindow(overlay_.Handle(), SW_HIDE);
            return;
        }
        renderer_.Render(overlay_.Handle(), true, targetMonitor_);
    });

    ShowWindow(panel_.Handle(), firstRun ? SW_SHOW : SW_HIDE);
    UpdateWindow(panel_.Handle());

    registerHotkeys();

    if (!settings_.pngPath.empty() && !png_.Load(settings_.pngPath)) {
        settings_.pngPath.clear();
        MessageBoxW(panel_.Handle(), loc_.Text(S_ERR_PNG),
                    loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
    }
    panel_.SyncControls();
    panel_.UpdatePngButton();
    // первая проверка цели ДО первого показа + старт таймера наблюдателя;
    // конечное состояние решает ApplyCrosshairVisibility() внутри
    SyncAppBinding();
    overlay_.PinTopmost();

    tray_.SetTarget(panel_.Handle(), theme_.iconTray);
    if (!tray_.Add(loc_.Text(S_TRAY_TIP))) {
        // Не оставляем пользователя без видимого способа открыть настройки.
        ShowWindow(panel_.Handle(), SW_SHOW);
        const bool russian = loc_.Language() == Localization::kRussian;
        MessageBoxW(panel_.Handle(),
                    russian ? L"Не удалось добавить значок в системный трей. Панель оставлена открытой."
                            : L"Failed to add the system tray icon. The settings panel will remain visible.",
                    loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
    }

    MSG msg{};
    int exitCode = 0;
    for (;;) {
        const int messageResult = GetMessageW(&msg, nullptr, 0, 0);
        if (messageResult > 0) {
            if (!panel_.HandleDialogMessage(msg)) {
                TranslateMessage(&msg);
                DispatchMessageW(&msg);
            }
            continue;
        }
        if (messageResult == 0)
            break;

        exitCode = 1;
        const bool russian = loc_.Language() == Localization::kRussian;
        MessageBoxW(nullptr,
                    russian ? L"Ошибка цикла сообщений Windows. Приложение будет закрыто."
                            : L"Windows message loop error. The application will now close.",
                    loc_.Text(S_APP_TITLE), MB_ICONERROR | MB_OK);
        break;
    }

    // bitmap GDI+ освобождаем до GdiplusShutdown
    png_.Reset();
    theme_.Destroy();
    return exitCode;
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
        if (visible) renderer_.Render(overlay_.Handle(), true, targetMonitor_);
    // пилюля панели следует итоговой видимости, а не ручному флагу:
    // при выключенной цели Ctrl+Alt+G меняет намерение, но не показывает прицел
}

void App::CancelHoldDelay() {
    KillTimer(panel_.Handle(), IDT_HOLD_DELAY); // идемпотентно
}

void App::ResyncHoldHide() {
    CancelHoldDelay();
    holdHideActive_ = false;
    ApplyCrosshairVisibility();
}

bool App::SyncHoldHideHook(bool notifyUser, bool applyVisibility) {
    bool ok = true;

    if (settings_.holdHide) {
        // SetKey сам может переустановить hook, если прежнее состояние enabled_
        // было true. Поэтому после него всё равно вызываем SetEnabled(true),
        // который проверит, реально ли hook установлен.
        const bool keyOk = holdHide_.SetKey(settings_.holdHideKey);
        const bool enableOk = holdHide_.SetEnabled(true);

        ok = keyOk && enableOk &&
             holdHide_.Enabled() && holdHide_.Installed();

        if (!ok) {
            // Откатываем настройку и снимаем любые частично установленные hook.
            settings_.holdHide = false;
            holdHide_.SetEnabled(false);
        }
    } else {
        // Функция выключена — hook должен быть снят.
        ok = holdHide_.SetEnabled(false);
    }

    // Во всех случаях приводим внутреннюю логику ожидания/скрытия
    // в чистое состояние, чтобы не остался запущенный старый таймер.
    CancelHoldDelay();
    holdActive_ = false;
    holdHideActive_ = false;

    if (!ok) {
        // Страховка на случай ошибки снятия/частичной установки.
        settings_.holdHide = false;
        holdHide_.SetEnabled(false);

        // SyncControls обновляет отрисовку ID_CHK_HOLD (пилюля состояния),
        // подпись кнопки и остальные контролы по фактическим settings_.
        panel_.SyncControls();

        // Сохраняем исправленное holdhide=0, чтобы не перезаписать его обратно
        // старым INI при следующем незапланированном завершении.
        panel_.SaveSettings(true);

        if (notifyUser) {
            const bool russian =
                loc_.Language() == Localization::kRussian;

            const wchar_t* text = russian
                ? L"Не удалось установить глобальный hook для скрытия прицела.\n\n"
                  L"Скрытие по зажатию отключено. Проверьте, что функция действительно "
                  L"нужна, и попробуйте включить её ещё раз."
                : L"Failed to install the global hook for crosshair hiding.\n\n"
                  L"Hide-on-hold has been turned off. You can try enabling it again.";

            MessageBoxW(panel_.Handle(), text, loc_.Text(S_APP_TITLE),
                        MB_ICONWARNING | MB_OK);
        }
    }

    // Удаляем ещё не обработанные состояния, относящиеся к прежней клавише/режиму hook.
    MSG stale{};
    while (PeekMessageW(&stale, panel_.Handle(),
                        WM_HOLD_STATE_CHANGED, WM_HOLD_STATE_CHANGED,
                        PM_REMOVE)) {
    }

    if (applyVisibility)
        ApplyCrosshairVisibility();

    return ok;
}

void App::OnHoldDelayElapsed() {
    // панель уже сделала KillTimer; защита от устаревшего WM_TIMER в очереди
    if (holdActive_ && settings_.holdHide) {
        holdHideActive_ = true;
        ApplyCrosshairVisibility();
    }
}

bool App::UpdateTargetMonitor() {
    // У свёрнутого окна экранные координаты фиктивные (около -32000):
    // MonitorFromWindow вернул бы основной монитор и перенёс прицел на него.
    // Пока панель свёрнута — сохраняем последний выбранный монитор.
    if (IsIconic(panel_.Handle()))
        return false;

    // Определяем монитор по окну панели настроек FlickSight
    HMONITOR desired = MonitorFromWindow(panel_.Handle(), MONITOR_DEFAULTTOPRIMARY);

    RECT desiredRect{};
    MONITORINFO mi{ sizeof(mi) };
    if (desired && GetMonitorInfoW(desired, &mi))
        desiredRect = mi.rcMonitor;

    const bool changed =
        desired != targetMonitor_ ||
        !EqualRect(&desiredRect, &targetMonitorRect_);

    targetMonitor_ = desired;
    targetMonitorRect_ = desiredRect;
    return changed;
}

void App::SyncAppBinding() {
    KillTimer(panel_.Handle(), IDT_APP_MONITOR);
    KillTimer(panel_.Handle(), IDT_MONITOR_POS);

    if (!settings_.appBind || settings_.appTarget.empty()) {
        appTargetRunning_ = false;
    } else {
        appTargetRunning_ = processMonitor_.IsRunning(settings_.appTarget, appTargetRunning_);
    }

    // Проверка процесса — по-прежнему раз в секунду.
    const bool appTimerOk =
        SetTimer(panel_.Handle(), IDT_APP_MONITOR, 1000, nullptr) != 0;

    // Проверка монитора панели — независимо от appBind, каждые 100 мс.
    const bool monitorTimerOk =
        SetTimer(panel_.Handle(), IDT_MONITOR_POS, 100, nullptr) != 0;

    if ((!appTimerOk || !monitorTimerOk) && !timersWarningShown_) {
        timersWarningShown_ = true;
        const bool russian = loc_.Language() == Localization::kRussian;
        MessageBoxW(panel_.Handle(),
                    russian ? L"Не удалось создать таймер наблюдения Windows. Изменения процесса или монитора могут не отслеживаться автоматически."
                            : L"Failed to create a Windows monitoring timer. Process or monitor changes may not be tracked automatically.",
                    loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
    }

    UpdateTargetMonitor();
    ApplyCrosshairVisibility();
}

void App::AppMonitorTick() {
    // Защита от пропущенного события button-up / key-up
    // раз в секунду сверяет состояние с физической кнопкой.
    holdHide_.SyncPhysicalState();

    const bool monitorApp =
        settings_.appBind && !settings_.appTarget.empty();

    const bool running = monitorApp ? processMonitor_.IsRunning(settings_.appTarget, appTargetRunning_) : false;

    if (running == appTargetRunning_) {
        ShowWindow(overlay_.Handle(),
                   IsCrosshairEffectivelyVisible()
                       ? SW_SHOWNOACTIVATE : SW_HIDE);
        return;
    }

    appTargetRunning_ = running;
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
