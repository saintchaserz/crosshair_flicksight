#pragma once

namespace flicksight {

class IStartupManager {
public:
    virtual ~IStartupManager() = default;
    virtual bool IsEnabled() const = 0;
    virtual bool SetEnabled(bool enabled) = 0;
};

} // namespace flicksight
