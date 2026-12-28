#pragma once

#include <functional>
#include <memory>
#include <windows.h>
#include "BindDialog.h"
#include "ISettingsStore.h"
#include "IStartupManager.h"
#include "Localization.h"
#include "PngImage.h"
#include "Settings.h"
#include "TrayIcon.h"
#include "UiTheme.h"

namespace flicksight {

class SettingsPanelView;
class SettingsSaveController;
class HoldKeyBindingController;
class TrayController;

// Оконный контроллер: маршрутизация сообщений и координация отдельных компонентов.
class SettingsPanel {
public:
    using VoidHandler = std::function<void()>;
    static constexpr wchar_t kClassName[] = L"FlickPanel";

    SettingsPanel(Settings& settings, Localization& loc, ISettingsStore& store,
                  IStartupManager& startup, PngImage& png, const UiTheme& theme, TrayIcon* tray);
    ~SettingsPanel();

    bool Create(HINSTANCE inst);
    HWND Handle() const { return hwnd_; }

    void SetRenderCrosshairHandler(VoidHandler handler) { onRenderCrosshair_ = std::move(handler); }
    void SetToggleCrosshairHandler(VoidHandler handler) { onToggleCrosshair_ = std::move(handler); }
    void SetHoldHideToggledHandler(VoidHandler handler) { onHoldHideToggled_ = std::move(handler); }
    void SetHoldStateFromHookHandler(std::function<void(bool)> handler) { onHoldStateFromHook_ = std::move(handler); }
    void SetHoldHideResyncHandler(VoidHandler handler) { onHoldHideResync_ = std::move(handler); }
    void SetHoldDelayElapsedHandler(VoidHandler handler) { onHoldDelayElapsed_ = std::move(handler); }
    void SetAppBindingChangedHandler(VoidHandler handler) { onAppBindingChanged_ = std::move(handler); }
    void SetCrosshairResetHandler(VoidHandler handler) { onCrosshairReset_ = std::move(handler); }
    void SetAppMonitorTickHandler(VoidHandler handler) { onAppMonitorTick_ = std::move(handler); }
    void SetMonitorPosTickHandler(VoidHandler handler) { onMonitorPosTick_ = std::move(handler); }
    void SetBindModalHandler(std::function<void(bool)> handler) { onBindModal_ = std::move(handler); }
    void SetHotkeysChangedHandler(VoidHandler handler) { onHotkeysChanged_ = std::move(handler); }

    void ShowAndFocus();
    void ToggleVisibility();
    void SyncControls();
    void UpdatePngButton();
    bool HandleDialogMessage(MSG& msg);
    bool SaveSettings(bool notifyOnError);

private:
    static LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l);
    LRESULT HandleMessage(UINT msg, WPARAM w, LPARAM l);
    bool BuildControls();
    void InitializeComponents();
    void OnHotkey(int id);
    void OnCommand(int id, int code, LPARAM l);
    void Changed();
    bool AddPng();
    bool ChooseAppTarget();

    Settings& settings_;
    Localization& loc_;
    ISettingsStore& store_;
    IStartupManager& startup_;
    PngImage& png_;
    const UiTheme& theme_;
    TrayIcon* tray_;

    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    UINT taskbarCreatedMessage_ = 0;
    std::unique_ptr<SettingsPanelView> view_;
    std::unique_ptr<SettingsSaveController> save_;
    std::unique_ptr<HoldKeyBindingController> holdBinding_;
    std::unique_ptr<TrayController> trayController_;
    std::unique_ptr<BindDialog> bindDialog_;

    VoidHandler onToggleCrosshair_, onHoldHideToggled_, onHoldHideResync_;
    std::function<void(bool)> onHoldStateFromHook_;
    VoidHandler onHoldDelayElapsed_, onAppBindingChanged_, onCrosshairReset_;
    VoidHandler onAppMonitorTick_, onMonitorPosTick_, onRenderCrosshair_, onHotkeysChanged_;
    std::function<void(bool)> onBindModal_;
};

} // namespace flicksight
