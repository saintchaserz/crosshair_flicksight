#include "Localization.h"

#include <windows.h>

namespace flicksight {

static const wchar_t* const kRussianStrings[S_COUNT] = {
    L"размер, px", L"толщина, px",
    L"зазор, px", L"непрозрачность, %",
    L"вкл / выкл", L"X", L"Y",
    L"убрать png", L"сбросить",
    L"точка", L"крест с зазором", L"точка + крест",
    L"шеврон вверх", L"двойной шеврон", L"цвет…", L"добавить свой прицел (png) …",
    L"01 / прицел", L"02 / геометрия", L"03 / обводка", L"04 / смещение", L"05 / действия",
    L"flicksight", L"Показать / Скрыть прицел", L"Панель настроек", L"Выход",
    L"flicksight", L"flicksight",
    L"PNG-изображения (*.png)\0*.png\0", L"Выбор изображения прицела",
    L"Не удалось загрузить выбранный PNG-файл.", L"Не удалось создать окна приложения.",
    L"Заменить PNG-прицел на выбранную фигуру?",
    L"Не удалось зарегистрировать горячие клавиши:", L"возможно, они заняты другой программой.",
    L"скрывать по ПКМ",
    L"задержка скрытия, мс",
    L"привязка к приложению",
    L"не выбрано",
    L"выбрать", L"очистить",
    L"запускать с Windows",
    L"Исполняемые файлы (*.exe)\0*.exe\0",
    L"Не удалось изменить автозапуск в реестре Windows."
};

static const wchar_t* const kEnglishStrings[S_COUNT] = {
    L"size, px", L"thickness, px",
    L"gap, px", L"opacity, %",
    L"on / off", L"X", L"Y",
    L"remove png", L"reset",
    L"dot", L"cross with gap", L"dot + crosshair",
    L"up chevron", L"split chevron", L"color…", L"add your own sight (png) …",
    L"01 / crosshair", L"02 / geometry", L"03 / outline", L"04 / offset", L"05 / actions",
    L"flicksight", L"Show / Hide crosshair", L"Settings panel", L"Exit",
    L"flicksight", L"flicksight",
    L"PNG images (*.png)\0*.png\0", L"Choose crosshair image",
    L"Failed to load the selected PNG file.", L"Failed to create application windows.",
    L"Replace the PNG crosshair with the selected shape?",
    L"Failed to register hotkeys:", L"they may be in use by another application.",
    L"hide while RMB held",
    L"hide delay, ms",
    L"application binding",
    L"not selected",
    L"choose", L"clear",
    L"start with Windows",
    L"Executable (*.exe)\0*.exe\0",
    L"Failed to update the Windows startup registry value."
};

int Localization::DefaultLanguage() {
    return PRIMARYLANGID(GetUserDefaultUILanguage()) == LANG_ENGLISH ? kEnglish : kRussian;
}

const wchar_t* Localization::Text(int s) const {
    return (lang_ ? kEnglishStrings : kRussianStrings)[s];
}

} // namespace flicksight
