#pragma once

#include <string>

enum Str {
    S_SIZE, S_THICK, S_GAP, S_OPACITY,
    S_OUTLINE_CHK, S_OFFX, S_OFFY,
    S_PNG_REMOVE, S_RESET,
    S_NAME0, S_NAME1, S_NAME2, S_NAME3, S_NAME4, S_COLOR_BTN, S_PNG_ADD,
    S_SEC1, S_SEC2, S_SEC3, S_SEC4, S_SEC5, S_SEC6, S_SEC7,
    S_TRAY_TIP, S_TRAY_TOGGLE, S_TRAY_PANEL, S_TRAY_EXIT,
    S_PANEL_TITLE, S_APP_TITLE,
    S_PNG_FILTER, S_PNG_DLG_TITLE, S_ERR_PNG, S_ERR_WINDOWS,
    S_ASK_REPLACE_PNG, S_ERR_HOTKEYS, S_ERR_HOTKEYS_HINT,
    S_HOLD_CHK, S_HOLD_DELAY, S_APPBIND_CHK, S_NOT_SELECTED,
    S_CHOOSE, S_CLEAR, S_WINSTART_CHK, S_EXE_FILTER, S_REG_ERR, S_APP_EXIT,
    S_BIND_TOGGLE, S_BIND_PANEL, S_BIND_CENTER, S_BIND_SAVE_CLOSE,
    S_BIND_KEYS, S_SELECTED_APP, S_BIND_HOLD,
    S_COUNT
};

namespace flicksight {

class Localization {
public:
    static int DefaultLanguage();
    static constexpr int kRussian = 0;
    static constexpr int kEnglish = 1;

    int Language() const { return lang_; }
    void SetLanguage(int lang);
    void Toggle();
    const wchar_t* Text(int s) const;
    std::wstring LanguageSwitchLabel() const;

private:
    int lang_ = kRussian;
};

} // namespace flicksight
