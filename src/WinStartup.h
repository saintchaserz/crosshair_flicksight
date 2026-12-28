#pragma once

#include "IStartupManager.h"

namespace flicksight {

// Реализация автозапуска Windows; высокоуровневые классы зависят от IStartupManager.
class WindowsStartupManager final : public IStartupManager {
public:
    bool IsEnabled() const override;
    bool SetEnabled(bool enabled) override;
};

} // namespace flicksight
