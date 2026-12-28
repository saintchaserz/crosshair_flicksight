#pragma once

#include <functional>
#include <windows.h>
#include "Localization.h"
#include "TrayIcon.h"

namespace flicksight {

class TrayController {
public:
    TrayController(HWND owner, TrayIcon& tray, const Localization& loc);

    void SetToggleHandler(std::function<void()> handler) { onToggle_ = std::move(handler); }
    void SetOpenHandler(std::function<void()> handler) { onOpen_ = std::move(handler); }
    void SetExitHandler(std::function<void()> handler) { onExit_ = std::move(handler); }

    void HandleEvent(LPARAM event);
    bool HandleCommand(int id);
    void RecreateIcon();
    void UpdateTip();

private:
    HWND owner_;
    TrayIcon& tray_;
    const Localization& loc_;
    std::function<void()> onToggle_, onOpen_, onExit_;
};

} // namespace flicksight
