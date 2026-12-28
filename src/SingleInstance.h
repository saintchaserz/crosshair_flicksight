#pragma once

#include <windows.h>

namespace flicksight {

class SingleInstanceGuard {
public:
    SingleInstanceGuard();
    ~SingleInstanceGuard();
    SingleInstanceGuard(const SingleInstanceGuard&) = delete;
    SingleInstanceGuard& operator=(const SingleInstanceGuard&) = delete;

    bool Valid() const { return handle_ != nullptr; }
    bool AlreadyExists() const { return alreadyExists_; }

private:
    HANDLE handle_ = nullptr;
    bool alreadyExists_ = false;
};

// Активирует панель только другого экземпляра этого же FlickSight.exe.
bool ActivateExistingInstance();

} // namespace flicksight
