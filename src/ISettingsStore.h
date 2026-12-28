#pragma once

#include "Localization.h"
#include "Settings.h"

namespace flicksight {

class ISettingsStore {
public:
    virtual ~ISettingsStore() = default;

    virtual const std::wstring& Path() const = 0;
    virtual bool Exists() const = 0;
    virtual void Load(Settings& settings, Localization& loc) const = 0;
    virtual bool Save(const Settings& settings, const Localization& loc) const = 0;
};

} // namespace flicksight
