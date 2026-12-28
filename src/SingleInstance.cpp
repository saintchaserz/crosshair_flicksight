#include "SingleInstance.h"
#include "SettingsPanel.h"
#include <algorithm>
#include <string>
#include <vector>

namespace flicksight {
namespace {
std::wstring NormalizePath(std::wstring path) {
    std::replace(path.begin(), path.end(), L'/', L'\\');
    const DWORD required = GetLongPathNameW(path.c_str(), nullptr, 0);
    if (required > 1) {
        std::vector<wchar_t> buffer(required);
        const DWORD written = GetLongPathNameW(path.c_str(), buffer.data(), required);
        if (written > 0 && written < required) path.assign(buffer.data(), written);
    }
    return path;
}

std::wstring ProcessPath(DWORD pid) {
    HANDLE process = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!process) return L"";
    std::vector<wchar_t> path(1024);
    DWORD size = 0;
    bool ok = false;
    for (;;) {
        size = static_cast<DWORD>(path.size());
        if (QueryFullProcessImageNameW(process, 0, path.data(), &size)) { ok = true; break; }
        if (GetLastError() != ERROR_INSUFFICIENT_BUFFER || path.size() >= 32768) break;
        path.resize(std::min<size_t>(path.size() * 2, 32768));
    }
    CloseHandle(process);
    return ok ? NormalizePath(std::wstring(path.data(), size)) : L"";
}

bool IsOwnWindow(HWND window) {
    if (!window || !IsWindow(window)) return false;
    DWORD pid = 0;
    GetWindowThreadProcessId(window, &pid);
    if (!pid) return false;
    const std::wstring other = ProcessPath(pid);
    if (other.empty()) return false;
    wchar_t ownPath[MAX_PATH * 4] = {};
    const DWORD length = GetModuleFileNameW(nullptr, ownPath, _countof(ownPath));
    if (length == 0 || length >= _countof(ownPath)) return false;
    return _wcsicmp(other.c_str(), NormalizePath(std::wstring(ownPath, length)).c_str()) == 0;
}
}

SingleInstanceGuard::SingleInstanceGuard() {
    handle_ = CreateMutexW(nullptr, TRUE, L"Local\\FlickSightSingleInstance");
    const DWORD error = GetLastError();
    alreadyExists_ = error == ERROR_ALREADY_EXISTS;
}

SingleInstanceGuard::~SingleInstanceGuard() {
    if (handle_) CloseHandle(handle_);
}

bool ActivateExistingInstance() {
    HWND existing = FindWindowW(SettingsPanel::kClassName, nullptr);
    if (!existing || !IsOwnWindow(existing)) return false;
    ShowWindow(existing, IsIconic(existing) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(existing);
    return true;
}

} // namespace flicksight
