#pragma once

#include "ISettingsStore.h"
#include <string>

namespace flicksight {

class IniSettingsStore final : public ISettingsStore {
public:
    IniSettingsStore();

    const std::wstring& Path() const override { return path_; }
    bool Exists() const override;
    void Load(Settings& settings, Localization& loc) const override;
    bool Save(const Settings& settings, const Localization& loc) const override;

private:
    static std::wstring BuildPath();
    std::wstring path_;
};

} // namespace flicksight
