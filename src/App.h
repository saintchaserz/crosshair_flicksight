#pragma once

#include <windows.h>
#include "CrosshairRenderer.h"
#include "HoldHideHook.h"
#include "ICrosshairRenderer.h"
#include "ISettingsStore.h"
#include "IStartupManager.h"
#include "IniSettingsStore.h"
#include "Localization.h"
#include "OverlayWindow.h"
#include "PngImage.h"
#include "Settings.h"
#include "SettingsPanel.h"
#include "TargetProcessMonitor.h"
#include "TrayIcon.h"
#include "UiTheme.h"
#include "WinStartup.h"

namespace flicksight {

// Composition root: владеет конкретными реализациями и связывает их через абстракции.
class App {
public:
    explicit App(HINSTANCE inst);
    int Run();

private:
    void ToggleCrosshair();
    bool IsCrosshairEffectivelyVisible() const;
    void ApplyCrosshairVisibility();
    void OnHoldHideChanged(bool held);
    void OnHoldDelayElapsed();
    void CancelHoldDelay();
    void ResyncHoldHide();
    bool SyncHoldHideHook(bool notifyUser, bool applyVisibility = true);
    bool UpdateTargetMonitor();
    void SyncAppBinding();
    void AppMonitorTick();

    HINSTANCE inst_;
    Settings settings_;
    Localization loc_;
    IniSettingsStore storeService_;
    ISettingsStore& store_;
    WindowsStartupManager startupService_;
    IStartupManager& startup_;
    PngImage png_;
    CrosshairRenderer rendererService_;
    ICrosshairRenderer& renderer_;
    TargetProcessMonitor processMonitor_;
    UiTheme theme_;
    OverlayWindow overlay_;
    TrayIcon tray_;
    SettingsPanel panel_;
    HoldHideHook holdHide_;
    HMONITOR targetMonitor_ = nullptr;
    RECT targetMonitorRect_{};
    bool crosshairVisible_ = true;
    bool holdActive_ = false;
    bool holdHideActive_ = false;
    bool appTargetRunning_ = false;
    bool timersWarningShown_ = false;
};

} // namespace flicksight
