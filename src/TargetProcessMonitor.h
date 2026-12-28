#pragma once

#include <string>

namespace flicksight {

class TargetProcessMonitor {
public:
    // previous возвращается при временном сбое snapshot, чтобы оверлей не мигал.
    bool IsRunning(const std::wstring& target, bool previous) const;
};

} // namespace flicksight
