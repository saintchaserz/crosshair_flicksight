#pragma once

#include <functional>
#include <windows.h>
#include <commctrl.h>
#include <objidl.h>
#include <gdiplus.h>
#include "Localization.h"
#include "PngImage.h"
#include "Settings.h"
#include "UiTheme.h"

namespace flicksight {

// Только представление панели: контролы, синхронизация значений и owner-draw.
class SettingsPanelView {
public:
    SettingsPanelView(HWND owner, Settings& settings, const Localization& loc,
                      PngImage& png, const UiTheme& theme);

    void SetChangeHandler(std::function<void()> handler) { onChanged_ = std::move(handler); }
    bool BuildControls();
    void SyncControls();
    void RefreshTexts();
    void UpdatePngButton();
    void UpdateAppNameText();
    void SetEditFloat(int id, float value);
    void ParseEdit(int id);
    void OnHScroll(HWND trackbar);
    void PickColor(bool outline);
    bool HandleCustomDraw(NMHDR* header, LRESULT& result);
    BOOL OnDrawItem(DRAWITEMSTRUCT* item);

private:
    HWND Mk(const wchar_t* cls, const wchar_t* text, DWORD style,
            int x, int y, int w, int h, int id);
    void Changed();
    void FrameInk(HDC dc, const RECT& rect, bool active) const;
    void DrawPush(DRAWITEMSTRUCT* item) const;
    void DrawStatusBox(DRAWITEMSTRUCT* item) const;
    void DrawColorBtn(DRAWITEMSTRUCT* item, Gdiplus::Color color) const;
    void DrawPill(DRAWITEMSTRUCT* item, bool selected) const;
    void DrawSection(DRAWITEMSTRUCT* item) const;

    static LRESULT CALLBACK ButtonSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                           UINT_PTR, DWORD_PTR refData);
    static LRESULT CALLBACK EditSubclass(HWND h, UINT m, WPARAM w, LPARAM l,
                                         UINT_PTR, DWORD_PTR refData);

    HWND owner_;
    Settings& settings_;
    const Localization& loc_;
    PngImage& png_;
    const UiTheme& theme_;
    HWND hotButton_ = nullptr;
    bool controlsOk_ = true;
    COLORREF customColors_[16] = {
        0x00FFFFFF, 0x00000000, 0x000000FF, 0x0000FF00, 0x00FF0000, 0x0000FFFF, 0x00FF00FF, 0x00FFFF00,
        0x00808080, 0x00008000, 0x00800000, 0x00800080, 0x00008080, 0x00800080, 0x00C0C0C0, 0x00000080};
    std::function<void()> onChanged_;
};

} // namespace flicksight
