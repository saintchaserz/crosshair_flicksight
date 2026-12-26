#pragma once

// кнопки — lowercase, техно-лейблы — UPPERCASE
enum Str {
    S_SIZE, S_THICK, S_GAP, S_OPACITY,
    S_OUTLINE_CHK, S_OFFX, S_OFFY,
    S_PNG_REMOVE, S_RESET,
    S_NAME0, S_NAME1, S_NAME2, S_NAME3, S_NAME4, S_COLOR_BTN, S_PNG_ADD,
    S_SEC1, S_SEC2, S_SEC3, S_SEC4, S_SEC5,
    S_TRAY_TIP, S_TRAY_TOGGLE, S_TRAY_PANEL, S_TRAY_EXIT,
    S_PANEL_TITLE, S_APP_TITLE,
    S_PNG_FILTER, S_PNG_DLG_TITLE, S_ERR_PNG, S_ERR_WINDOWS,
    S_ASK_REPLACE_PNG, S_ERR_HOTKEYS, S_ERR_HOTKEYS_HINT,
    S_HOLD_CHK, // «скрывать по зажатой ПКМ»
    S_HOLD_DELAY, // «задержка скрытия, мс»
    S_APPBIND_CHK, // «привязка к приложению»
    S_NOT_SELECTED, // «не выбрано»
    S_CHOOSE, S_CLEAR,
    S_WINSTART_CHK, // «запускать с Windows»
    S_EXE_FILTER, // фильтр диалога выбора exe
    S_REG_ERR, // ошибка записи автозапуска в реестр
    S_COUNT
};

namespace flicksight {

// Локализация интерфейса (OCP: новый язык — это просто ещё одна таблица строк).
class Localization {
public:
    // язык по умолчанию — язык системы
    static int DefaultLanguage();
    static constexpr int kRussian = 0;
    static constexpr int kEnglish = 1;

    int Language() const { return lang_; }
    void SetLanguage(int lang) { lang_ = lang != 0; }
    void Toggle() { lang_ = !lang_; }

    const wchar_t* Text(int s) const;

private:
    int lang_ = 0; // 0 = RU, 1 = EN
};

} // namespace flicksight
