#include "Localization.h"
#include <windows.h>
#include <array>

namespace flicksight {
namespace {

const wchar_t* const kRussianStrings[S_COUNT] = {
    L"размер, px", L"толщина, px", L"зазор, px", L"непрозрачность, %",
    L"вкл / выкл", L"X", L"Y", L"убрать png", L"сброс настроек",
    L"точка", L"крест с зазором", L"точка + крест", L"шеврон вверх",
    L"двойной шеврон", L"цвет…", L"добавить свой прицел (png) …",
    L"01 / прицел", L"02 / геометрия", L"03 / обводка", L"04 / смещение",
    L"05 / скрытие прицела", L"06 / привязка к приложению", L"07 / параметры оверлея",
    L"flicksight", L"Показать / Скрыть прицел", L"Панель настроек", L"Закрыть приложение",
    L"flicksight", L"flicksight",
    L"PNG-изображения (*.png)\0*.png\0", L"Выбор изображения прицела",
    L"Не удалось загрузить выбранный PNG-файл.", L"Не удалось создать окна приложения.",
    L"Заменить PNG-прицел на выбранную фигуру?",
    L"Не удалось зарегистрировать горячие клавиши:", L"возможно, они заняты другой программой.",
    L"вкл / выкл", L"задержка, ms", L"вкл / выкл", L"приложение не выбрано",
    L"выбрать", L"очистить", L"запускать с Windows",
    L"Исполняемые файлы (*.exe)\0*.exe\0",
    L"Не удалось изменить автозапуск в реестре Windows.", L"закрыть приложение",
    L"показать / скрыть прицел", L"показать / скрыть панель", L"центрировать прицел",
    L"сохранить / закрыть", L"привязка клавиш…", L"выбранное приложение: ", L"привязано: "
};

const wchar_t* const kEnglishStrings[S_COUNT] = {
    L"size, px", L"thickness, px", L"gap, px", L"opacity, %",
    L"on / off", L"X", L"Y", L"remove png", L"reset settings",
    L"dot", L"cross with gap", L"dot + crosshair", L"up chevron",
    L"split chevron", L"color…", L"add your own sight (png) …",
    L"01 / crosshair", L"02 / geometry", L"03 / outline", L"04 / offset",
    L"05 / hiding crosshair", L"06 / application binding", L"07 / application parameters",
    L"flicksight", L"Show / Hide crosshair", L"Settings panel", L"Close application",
    L"flicksight", L"flicksight",
    L"PNG images (*.png)\0*.png\0", L"Choose crosshair image",
    L"Failed to load the selected PNG file.", L"Failed to create application windows.",
    L"Replace the PNG crosshair with the selected shape?",
    L"Failed to register hotkeys:", L"they may be in use by another application.",
    L"on / off", L"delay, ms", L"on / off", L"no application selected",
    L"choose", L"clear", L"start with Windows", L"Executable (*.exe)\0*.exe\0",
    L"Failed to update the Windows startup registry value.", L"close application",
    L"show / hide crosshair", L"show / hide panel", L"center crosshair",
    L"save / close", L"bind keys…", L"selected application: ", L"bind: "
};

struct Language {
    int id;
    LANGID windowsLanguage;
    const wchar_t* code;
    const wchar_t* const* strings;
};

constexpr std::array<Language, 2> kLanguages{{
    {Localization::kRussian, LANG_RUSSIAN, L"ru", kRussianStrings},
    {Localization::kEnglish, LANG_ENGLISH, L"en", kEnglishStrings}
}};

size_t LanguageIndex(int id) {
    for (size_t i = 0; i < kLanguages.size(); ++i)
        if (kLanguages[i].id == id) return i;
    return 0;
}

} // namespace

int Localization::DefaultLanguage() {
    const LANGID primary = PRIMARYLANGID(GetUserDefaultUILanguage());
    for (const auto& language : kLanguages)
        if (language.windowsLanguage == primary) return language.id;
    return kLanguages.front().id;
}

void Localization::SetLanguage(int lang) {
    lang_ = kLanguages[LanguageIndex(lang)].id;
}

void Localization::Toggle() {
    const size_t next = (LanguageIndex(lang_) + 1) % kLanguages.size();
    lang_ = kLanguages[next].id;
}

const wchar_t* Localization::Text(int s) const {
    if (s < 0 || s >= S_COUNT) return L"";
    return kLanguages[LanguageIndex(lang_)].strings[s];
}

std::wstring Localization::LanguageSwitchLabel() const {
    std::wstring label;
    for (const auto& language : kLanguages) {
        if (!label.empty()) label += L" | ";
        label += language.code;
    }
    return label;
}

} // namespace flicksight
