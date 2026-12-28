#pragma once

#include <functional>
#include <windows.h>
#include "ISettingsStore.h"

namespace flicksight {

class SettingsSaveController {
public:
    SettingsSaveController(HWND owner, Settings& settings, Localization& loc, ISettingsStore& store);

    void SetChangeHandler(std::function<void()> handler) { onChange_ = std::move(handler); }
    void Changed();
    bool Save(bool notifyOnError);
    void Flush();
    void OnTimer();

private:
    HWND owner_;
    Settings& settings_;
    Localization& loc_;
    ISettingsStore& store_;
    bool saveErrorNotified_ = false;
    std::function<void()> onChange_;
};

} // namespace flicksight
