#pragma once

#include <string>

#include "Localization.h"
#include "Settings.h"

namespace flicksight {

// Сохранение/загрузка конфигурации в crosshair.ini (SRP: только INI I/O;
// замена формата хранения не затронет остальной код — DIP).
class IniSettingsStore {
public:
    IniSettingsStore(); // строит путь к ini

    const std::wstring& Path() const { return path_; }
    bool Exists() const;

    void Load(Settings& settings, Localization& loc) const;
    void Save(const Settings& settings, const Localization& loc) const;

private:
    static std::wstring BuildPath();

    std::wstring path_;
};

} // namespace flicksight
