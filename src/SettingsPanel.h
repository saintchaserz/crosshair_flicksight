#pragma once

#include <functional>
#include <windows.h>
#include <objidl.h> // IStream для gdiplus.h (WIN32_LEAN_AND_MEAN исключает COM-заголовки)
#include <gdiplus.h>

#include "CrosshairRenderer.h"
#include "IniSettingsStore.h"
#include "Localization.h"
#include "PngImage.h"
#include "Settings.h"
#include "TrayIcon.h"
#include "UiTheme.h"

namespace flicksight {

// Окно панели настроек: постройка контролов, owner-draw оформление, ввод
// значений, диалог выбора PNG, меню трея, обработка горячих клавиш.
// Зависит от сервисов только через конструктор (DIP); рендеринг прицела
// и переключение его видимости делегирует наружу (SRP: только UI панели).
class SettingsPanel {
public:
    static constexpr wchar_t kClassName[] = L"FlickPanel";

    using VoidHandler = std::function<void()>;

    SettingsPanel(Settings& settings, Localization& loc, IniSettingsStore& store,
                  PngImage& png, CrosshairRenderer& renderer, const UiTheme& theme,
                  TrayIcon* tray);

    bool Create(HINSTANCE inst);
    HWND Handle() const { return hwnd_; }

    void SetOverlay(HWND overlay) { overlay_ = overlay; }
    void SetToggleCrosshairHandler(VoidHandler handler) { onToggleCrosshair_ = std::move(handler); }
    // дергается при переключении чекбокса «скрывать по зажатой кнопке»
    void SetHoldHideToggledHandler(VoidHandler handler) { onHoldHideToggled_ = std::move(handler); }
    // дергается после settings_.Reset() (кнопка Reset) — пересинхронизировать hook
    void SetHoldHideResyncHandler(VoidHandler handler) { onHoldHideResync_ = std::move(handler); }
    // сработал таймер задержки скрытия (IDT_HOLD_DELAY)
    void SetHoldDelayElapsedHandler(VoidHandler handler) { onHoldDelayElapsed_ = std::move(handler); }
    // дергается после любого изменения appBind/appTarget (чекбокс, выбор, очистка, Reset)
    void SetAppBindingChangedHandler(VoidHandler handler) { onAppBindingChanged_ = std::move(handler); }
    // периодический tick наблюдателя за целевым процессом (IDT_APP_MONITOR)
    void SetAppMonitorTickHandler(VoidHandler handler) { onAppMonitorTick_ = std::move(handler); }
    void SetCrosshairVisible(bool visible) { crosshairVisible_ = visible; }

    void ShowAndFocus();
    void ToggleVisibility();
    void SyncControls();
    void RefreshTexts();
    void UpdatePngButton();

private:
    static LRESULT CALLBACK WindowProc(HWND h, UINT msg, WPARAM w, LPARAM l);
    LRESULT HandleMessage(UINT msg, WPARAM w, LPARAM l);

    // обработчики сообщений
    void OnHotkey(int id);
    void OnTrayEvent(LPARAM event);
    void OnCommand(int id, int code, LPARAM l);
    void OnHScroll(HWND trackbar);
    BOOL OnDrawItem(DRAWITEMSTRUCT* d);

    // постройка и синхронизация UI
    HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style,
            int x, int y, int w, int h, int id);
    void BuildControls();
    void PickColor(bool outline);
    void ParseEdit(int id);
    void SetEditFloat(int id, float v);
    bool AddPng();
    bool ChooseAppTarget();  // диалог выбора exe → базовое имя в settings_.appTarget
    void UpdateAppNameText(); // имя цели или «не выбрано» в ID_ST_APP
    // рендерим сразу, а вот INI пишем с дебаунсом: во время драга слайдера
    // Changed() вызывается до ~100 раз/сек и писать файл на каждый тик незачем
    // (лишний I/O во время игры). Все "важные" пути — выход, выключение ПК —
    // сохраняют немедленно, см. WM_QUERYENDSESSION/WM_DESTROY
    void Changed();

    // owner-draw элементы
    void FrameInk(HDC dc, const RECT& r, bool active) const;
    void DrawPush(DRAWITEMSTRUCT* d) const;
    void DrawGhost(DRAWITEMSTRUCT* d) const;
    void DrawColorBtn(DRAWITEMSTRUCT* d, Gdiplus::Color c) const;
    void DrawPill(DRAWITEMSTRUCT* d, bool selected) const;
    void DrawSection(DRAWITEMSTRUCT* d) const;

    // подклассы контролов (dwRefData = this)
    static LRESULT CALLBACK ButtonSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                           UINT_PTR, DWORD_PTR refData);
    static LRESULT CALLBACK EditSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                         UINT_PTR, DWORD_PTR refData);

    Settings& settings_;
    Localization& loc_;
    IniSettingsStore& store_;
    PngImage& png_;
    CrosshairRenderer& renderer_;
    const UiTheme& theme_;
    TrayIcon* tray_;

    HINSTANCE inst_ = nullptr;
    HWND hwnd_ = nullptr;
    HWND overlay_ = nullptr;
    HWND hotButton_ = nullptr; // кнопка под курсором (hover-инверсия)
    bool crosshairVisible_ = true;
    COLORREF customColors_[16] = {
        0x00FFFFFF, 0x00000000, 0x000000FF, 0x0000FF00, 0x00FF0000, 0x0000FFFF, 0x00FF00FF, 0x00FFFF00,
        0x00808080, 0x00008000, 0x00800000, 0x00808000, 0x00008080, 0x00800080, 0x00C0C0C0, 0x00000080};
    VoidHandler onToggleCrosshair_;
    VoidHandler onHoldHideToggled_;
    VoidHandler onHoldHideResync_;
    VoidHandler onHoldDelayElapsed_;
    VoidHandler onAppBindingChanged_;
    VoidHandler onAppMonitorTick_;
};

} // namespace flicksight
