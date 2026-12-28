#pragma once

#include <functional>
#include <windows.h>
#include <commctrl.h>
#include "Localization.h"
#include "Settings.h"

namespace flicksight {

class HoldKeyBindingController {
public:
    HoldKeyBindingController(HWND owner, Settings& settings, const Localization& loc);

    void SetChangeHandler(std::function<void()> handler) { onChanged_ = std::move(handler); }
    void SetResyncHandler(std::function<void()> handler) { onResync_ = std::move(handler); }

    void AttachButton();
    void UpdateButton();
    void Begin();
    void Cancel();
    void Poll();
    bool IsBinding() const { return binding_; }

private:
    static LRESULT CALLBACK ButtonProc(HWND h, UINT m, WPARAM w, LPARAM l,
                                       UINT_PTR subclassId, DWORD_PTR refData);

    HWND owner_;
    Settings& settings_;
    const Localization& loc_;
    bool binding_ = false;
    bool wasDown_[256] = {};
    std::function<void()> onChanged_, onResync_;
};

} // namespace flicksight
