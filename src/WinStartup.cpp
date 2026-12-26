#include "WinStartup.h"

#include <string>
#include <windows.h>

namespace flicksight {

namespace {

constexpr wchar_t kRunKeyPath[] = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
constexpr wchar_t kValueName[] = L"FlickSight";
constexpr DWORD kPathBuf = MAX_PATH * 4; // запас, чтобы путь не обрезался

HKEY OpenRunKey() {
    HKEY key = nullptr;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunKeyPath, 0, KEY_SET_VALUE | KEY_QUERY_VALUE,
                      &key) != ERROR_SUCCESS)
        return nullptr;
    return key;
}

} // namespace

bool SetWindowsStartup(bool enabled) {
    HKEY key = OpenRunKey();
    if (!key) return false;
    bool ok = false;
    if (enabled) {
        wchar_t path[kPathBuf] = {};
        DWORD n = GetModuleFileNameW(nullptr, path, kPathBuf);
        if (n > 0 && n < kPathBuf) {
            // путь в кавычках: пробелы в нём не ломают команду автозапуска
            std::wstring quoted = L"\"" + std::wstring(path) + L"\"";
            ok = RegSetValueExW(key, kValueName, 0, REG_SZ, (const BYTE*)quoted.c_str(),
                                (DWORD)((quoted.size() + 1) * sizeof(wchar_t))) == ERROR_SUCCESS;
        }
    } else {
        LSTATUS st = RegDeleteValueW(key, kValueName);
        ok = (st == ERROR_SUCCESS || st == ERROR_FILE_NOT_FOUND); // значения нет — ок
    }
    RegCloseKey(key);
    return ok;
}

} // namespace flicksight
