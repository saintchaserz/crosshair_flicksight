#pragma once

#include <functional>
#include <array>
#include <windows.h>

#include "Localization.h"
#include "Settings.h"
#include "UiTheme.h"

namespace flicksight {

// Окно привязок клавиш. Модальность — через блокировку владельца:
// пока окно открыто, EnableWindow(owner, FALSE), главный цикл сообщений
// продолжает работать (таймеры/оверлей живут), но панель недоступна.
class BindDialog {
public:
    using VoidHandler = std::function<void()>;

    BindDialog(Settings& s, const Localization& loc, const UiTheme& theme);

    void Show(HWND owner);   // повторный вызов — просто фокус на уже открытое окно
    void Close();
    bool IsOpen() const { return hwnd_ != nullptr; }
    HWND Handle() const { return hwnd_; }

    VoidHandler onOpened;     // снять глобальные хоткеи (чтобы не мешали назначению)
    VoidHandler onClosed;     // перерегистрировать хоткеи + сохранить настройки
    VoidHandler onChanged;    // сохранить INI после успешного перебинда

private:
    // owner-draw в стиле основной панели
    void FrameInk(HDC dc, const RECT& r, bool active) const;
    void DrawName(DRAWITEMSTRUCT* d) const; // подпись действия в пунктирной рамке
    void DrawButton(DRAWITEMSTRUCT* d) const;
    void DrawValue(DRAWITEMSTRUCT* d) const;
    static LRESULT CALLBACK BtnSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                        UINT_PTR, DWORD_PTR refData);
    HWND hotButton_ = nullptr; // кнопка под курсором (hover-инверсия)
    static LRESULT CALLBACK WindowProc(HWND h, UINT m, WPARAM w, LPARAM l);
    LRESULT HandleMessage(UINT m, WPARAM w, LPARAM l);

    bool BuildControls();
    void UpdateRowText(int row);
    void BeginCapture(int row);
    void CancelCapture();
    void PollCapture();
    void SetStatus(const std::wstring& text);

    Settings& settings_;
    const Localization& loc_;
    const UiTheme& theme_;

    HWND hwnd_ = nullptr;
    HWND owner_ = nullptr;
    bool modalActive_ = false;
    bool controlsOk_ = true;
    bool ru_ = true;

    // Строки создаются из коллекции горячих клавиш.
    struct Row {
        HotkeyBinding* binding = nullptr;
        int displayName = 0;
        bool isGlobal = true;
        HWND name = nullptr, value = nullptr;
    };
    std::array<Row, HotkeyActionCount> rows_{};

    int captureRow_ = -1;
    bool wasDown_[256] = {};
};

} // namespace flicksight