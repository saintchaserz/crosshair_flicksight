#pragma once

#include <windows.h>

#include "CrosshairRenderer.h"
#include "HoldHideHook.h"
#include "IniSettingsStore.h"
#include "Localization.h"
#include "OverlayWindow.h"
#include "PngImage.h"
#include "Settings.h"
#include "SettingsPanel.h"
#include "TrayIcon.h"
#include "UiTheme.h"

namespace flicksight {

// Корневая композиция приложения (composition root): владеет всеми сервисами,
// собирает их в конструкторе и запускает цикл сообщений (DIP: зависимости
// создаются здесь и передаются классам снаружи).
class App {
public:
    explicit App(HINSTANCE inst);

    int Run();

private:
    void ToggleCrosshair();
    // итоговая видимость = crosshairVisible_ && !holdHideActive_
    //                        && (!settings_.appBind || appTargetRunning_)
    bool IsCrosshairEffectivelyVisible() const;
    void ApplyCrosshairVisibility();
    void OnHoldHideChanged(bool held);
    void OnHoldDelayElapsed();   // сработал таймер задержки (из панели)
    void CancelHoldDelay();      // KillTimer задержки, идемпотентно
    void ResyncHoldHide();       // toggle чекбокса / Reset: снять автоскрытие и ожидание
    bool IsAppTargetRunning();   // toolhelp-обход процессов, без вмешательства
    void SyncAppBinding();       // изменение appBind/appTarget: kill+arm таймера, Apply
    void AppMonitorTick();       // tick IDT_APP_MONITOR: проверить процесс, обновить видимость

    HINSTANCE inst_;
    Settings settings_;
    Localization loc_;
    IniSettingsStore store_;
    PngImage png_;
    CrosshairRenderer renderer_;
    UiTheme theme_;
    OverlayWindow overlay_;
    TrayIcon tray_;
    SettingsPanel panel_;
    HoldHideHook holdHide_;
    bool crosshairVisible_ = true;
    bool holdActive_ = false;     // кнопка скрытия сейчас физически зажата
    bool holdHideActive_ = false; // автоматическое скрытие по зажатию действует
    bool appTargetRunning_ = false; // результат последней проверки целевого процесса
};

} // namespace flicksight
