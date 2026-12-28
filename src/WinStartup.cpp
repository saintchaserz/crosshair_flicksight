#include "WinStartup.h"
#include <windows.h>
#include <winreg.h>
#include <string>

namespace flicksight {
namespace {
constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kValueName[] = L"FlickSight";
constexpr DWORD kPathBuf = MAX_PATH * 4;

HKEY OpenRunKey() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0,
                      KEY_SET_VALUE | KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return nullptr;
    return key;
}
}

bool WindowsStartupManager::SetEnabled(bool enabled) {
    HKEY key = OpenRunKey();
    if (!key) return false;
    bool ok = false;
    if (enabled) {
        wchar_t path[kPathBuf] = {};
        const DWORD n = GetModuleFileNameW(nullptr, path, kPathBuf);
        if (n > 0 && n < kPathBuf) {
            const std::wstring quoted = L"\"" + std::wstring(path, n) + L"\"";
            ok = RegSetValueExW(key, kValueName, 0, REG_SZ,
                                reinterpret_cast<const BYTE*>(quoted.c_str()),
                                static_cast<DWORD>((quoted.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
        }
    } else {
        const LSTATUS status = RegDeleteValueW(key, kValueName);
        ok = status == ERROR_SUCCESS || status == ERROR_FILE_NOT_FOUND;
    }
    RegCloseKey(key);
    return ok;
}

bool WindowsStartupManager::IsEnabled() const {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0,
                      KEY_QUERY_VALUE, &key) != ERROR_SUCCESS)
        return false;

    wchar_t value[kPathBuf] = {};
    DWORD size = sizeof(value);
    DWORD type = 0;
    const LSTATUS status = RegQueryValueExW(key, kValueName, nullptr, &type,
        reinterpret_cast<BYTE*>(value), &size);
    RegCloseKey(key);
    if (status != ERROR_SUCCESS || type != REG_SZ || size < sizeof(wchar_t) ||
        size > sizeof(value) || size % sizeof(wchar_t) != 0)
        return false;
    value[size / sizeof(wchar_t) - 1] = L'\0';

    wchar_t exe[kPathBuf] = {};
    const DWORD n = GetModuleFileNameW(nullptr, exe, kPathBuf);
    if (n == 0 || n >= kPathBuf) return false;
    const std::wstring expected = L"\"" + std::wstring(exe, n) + L"\"";
    return _wcsicmp(value, expected.c_str()) == 0;
}

} // namespace flicksight
