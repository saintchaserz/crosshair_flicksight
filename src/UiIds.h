#pragma once

#include <windows.h>

namespace flicksight {

// идентификаторы контролов панели настроек
enum {
    ID_PRESET0 = 100, ID_PRESET5 = 105,
    ID_COLOR = 110,
    ID_TB_SIZE = 130, ID_ED_SIZE = 131, ID_TB_TH = 132, ID_ED_TH = 133,
    ID_TB_GAP = 134, ID_ED_GAP = 135, ID_TB_OP = 136, ID_ED_OP = 137,
    ID_CHK_OUT = 140, ID_TB_OT = 141, ID_OC_OUT = 142, ID_ED_OT = 143,
    ID_ED_X = 150, ID_XM = 151, ID_XP = 152, ID_ED_Y = 153, ID_YM = 154, ID_YP = 155,
    ID_PNG = 160, ID_RESET = 161, ID_LANG = 163,
    ID_CHK_HOLD = 164, // «скрывать по зажатой кнопке»
    ID_ST_HD = 165, ID_TB_HD = 166, ID_ED_HD = 167, // ряд задержки скрытия, мс
    ID_CHK_APPBIND = 168, ID_BTN_CHOOSE = 169, ID_BTN_CLEAR = 170, // привязка к приложению
    ID_ST_APP = 177, // отображаемое имя целевого процесса
    ID_CHK_WINSTART = 178, // автозапуск с Windows
    ID_ST_SIZE = 171, ID_ST_TH = 172, ID_ST_GAP = 173,
    ID_ST_OP = 174, ID_ST_OFFX = 175, ID_ST_OFFY = 176,
    ID_SEC1 = 181, ID_SEC2 = 182, ID_SEC3 = 183, ID_SEC4 = 184, ID_SEC5 = 185,
    IDI_FLICK = 1, // id иконки в ресурсах exe
    IDT_SAVE = 1,  // таймер дебаунса автосохранения ini
    IDT_HOLD_DELAY = 2, // однократный таймер задержки скрытия по зажатию
    IDT_APP_MONITOR = 3 // периодический наблюдатель за целевым процессом (1 c)
};

// сообщение от иконки системного трея
inline constexpr UINT WM_TRAY = WM_APP + 1;

} // namespace flicksight
