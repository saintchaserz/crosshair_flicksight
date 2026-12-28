#include "TargetProcessMonitor.h"
#include <windows.h>
#include <tlhelp32.h>
#include <algorithm>
#include <vector>

namespace flicksight {
namespace {
std::wstring NormalizePath(std::wstring path) {
    std::replace(path.begin(), path.end(), L'/', L'\\');
    if (path.empty()) return path;
    const DWORD required = GetLongPathNameW(path.c_str(), nullptr, 0);
    if (required > 1) {
        std::vector<wchar_t> buffer(required);
        const DWORD written = GetLongPathNameW(path.c_str(), buffer.data(), required);
        if (written > 0 && written < required) path.assign(buffer.data(), written);
    }
    return path;
}

std::wstring ProcessImagePath(DWORD pid) {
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
}

bool TargetProcessMonitor::IsRunning(const std::wstring& target, bool previous) const {
    if (target.empty()) return false;
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return previous;

    DWORD mySession = 0;
    const bool hasMySession = ProcessIdToSessionId(GetCurrentProcessId(), &mySession) != FALSE;
    const bool fullPathMode = target.find_first_of(L"\\/") != std::wstring::npos;
    const std::wstring targetPath = NormalizePath(target);
    std::wstring targetName = targetPath;
    if (const size_t slash = targetName.find_last_of(L"\\/"); slash != std::wstring::npos)
        targetName = targetName.substr(slash + 1);

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);
    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == 0) continue;
            DWORD session = 0;
            if (!ProcessIdToSessionId(entry.th32ProcessID, &session)) continue;
            if (hasMySession && session != mySession) continue;
            if (_wcsicmp(entry.szExeFile, targetName.c_str()) != 0) continue;
            if (!fullPathMode) { found = true; break; }
            const std::wstring path = ProcessImagePath(entry.th32ProcessID);
            if (!path.empty() && _wcsicmp(path.c_str(), targetPath.c_str()) == 0) {
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }
    CloseHandle(snapshot);
    return found;
}

} // namespace flicksight
