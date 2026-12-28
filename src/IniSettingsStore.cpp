#include "IniSettingsStore.h"
#include "HotkeyCatalog.h"
#include <shlobj.h> // SHGetFolderPathW (CSIDL_APPDATA)
#include <stdio.h>
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <vector>

namespace flicksight {

IniSettingsStore::IniSettingsStore() : path_(BuildPath()) {}

std::wstring IniSettingsStore::BuildPath() {
    std::wstring path;
    wchar_t buf[MAX_PATH];
    // настройки держим в %APPDATA% — рядом с exe запись может не удаваться
    // (нет прав на запись в Program Files и т.п.)
    if (SUCCEEDED(SHGetFolderPathW(nullptr, CSIDL_APPDATA, nullptr, 0, buf))) {
        path = buf;
        path += L"\\flicksight";
        CreateDirectoryW(path.c_str(), nullptr);
        path += L"\\crosshair.ini";
        return path;
    }
    wchar_t modulePath[MAX_PATH] = {};
    const DWORD length = GetModuleFileNameW(nullptr, modulePath, MAX_PATH);
    if (length > 0 && length < MAX_PATH) {
        path.assign(modulePath, length);
        const auto p = path.find_last_of(L"\\/");

        if (p != std::wstring::npos) {
            path.resize(p + 1);
            path += L"crosshair.ini";
            return path;
        }
    }

    // Последний запасной вариант — явная директория, а не случайный CWD.
    // Например, временная папка пользователя.
    wchar_t tempPath[MAX_PATH] = {};
    const DWORD tempLen = GetTempPathW(MAX_PATH, tempPath);
    if (tempLen > 0 && tempLen < MAX_PATH)
        return std::wstring(tempPath) + L"crosshair.ini";

    return L"crosshair.ini"; // совсем крайний случай
}

bool IniSettingsStore::Exists() const {
    return GetFileAttributesW(path_.c_str()) != INVALID_FILE_ATTRIBUTES;
}

bool IniSettingsStore::Save(const Settings& g,
                            const Localization& loc) const {
    std::wstring text;
    text.reserve(2048);
    text += L"[crosshair]\r\n";

    // Защита структуры INI: значение не должно разрывать строку
    // и создавать новый ключ или секцию.
    auto cleanValue = [](const std::wstring& value) {
        std::wstring clean;
        clean.reserve(value.size());
        for (wchar_t ch : value) {
            if (ch != L'\r' && ch != L'\n')
                clean += ch;
        }
        return clean;
    };

    auto put = [&](const wchar_t* key, const std::wstring& value) {
        text += key;
        text += L'=';
        text += cleanValue(value);
        text += L"\r\n";
    };

    auto putInt = [&](const wchar_t* key, int value) {
        put(key, std::to_wstring(value));
    };

    auto putFloat = [&](const wchar_t* key, float value) {
        wchar_t buf[32] = {};
        swprintf_s(buf, L"%.2f", value);
        put(key, buf);
    };

    putInt(L"preset", g.preset);

    putFloat(L"size", g.size);
    putFloat(L"thickness", g.thickness);
    putFloat(L"gap", g.gap);
    putInt(L"opacity", g.opacity);
    putInt(L"outline", g.outline ? 1 : 0);

    putFloat(L"othickness", g.outlineThickness);
    putFloat(L"offx", g.offsetX);
    putFloat(L"offy", g.offsetY);

    wchar_t colorBuf[64] = {};
    swprintf_s(colorBuf, L"%d,%d,%d",
               static_cast<int>(g.color.GetR()),
               static_cast<int>(g.color.GetG()),
               static_cast<int>(g.color.GetB()));
    put(L"color", colorBuf);

    swprintf_s(colorBuf, L"%d,%d,%d",
               static_cast<int>(g.outlineColor.GetR()),
               static_cast<int>(g.outlineColor.GetG()),
               static_cast<int>(g.outlineColor.GetB()));
    put(L"ocolor", colorBuf);

    put(L"png", g.pngPath);

    putInt(L"holdhide", g.holdHide ? 1 : 0);
    putInt(L"holdkey", g.holdHideKey);
    putInt(L"holddelay", g.holdHideDelayMs);

    putInt(L"appbind", g.appBind ? 1 : 0);
    put(L"appname", g.appTarget);

    putInt(L"winstart", g.winStart ? 1 : 0);
    putInt(L"lang", loc.Language());

    const auto* hotkeyDescriptors = GetHotkeyDescriptors();
    for (size_t i = 0; i < HotkeyDescriptorCount(); ++i) {
        const auto& descriptor = hotkeyDescriptors[i];
        const auto& hotkey = g.hotkeys[descriptor.action];
        putInt(descriptor.vkKey, hotkey.vk);
        putInt(descriptor.modifiersKey, hotkey.modifiers);
    }

    // Преобразуем текст в UTF-16LE и добавляем BOM FF FE,
    // чтобы GetPrivateProfile*W правильно понимал Unicode-файл.
    std::vector<char> bytes;
    bytes.reserve(2 + text.size() * 2);

    bytes.push_back(static_cast<char>(0xFF));
    bytes.push_back(static_cast<char>(0xFE));

    for (wchar_t ch : text) {
        const auto u = static_cast<std::uint16_t>(ch);
        bytes.push_back(static_cast<char>(u & 0xFF));
        bytes.push_back(static_cast<char>((u >> 8) & 0xFF));
    }

    // Временный файл создаётся в той же директории, что и crosshair.ini.
    // CREATE_NEW не перезаписывает чужой файл/reparse point, а уникальное имя
    // исключает конфликт между экземплярами из разных пользовательских сессий.
    std::wstring tempPath;
    HANDLE file = INVALID_HANDLE_VALUE;
    const unsigned long long nonce =
        static_cast<unsigned long long>(GetTickCount64());

    for (DWORD attempt = 0; attempt < 32; ++attempt) {
        tempPath = path_ + L".tmp." +
                   std::to_wstring(GetCurrentProcessId()) + L"." +
                   std::to_wstring(nonce) + L"." +
                   std::to_wstring(attempt);

        file = CreateFileW(
            tempPath.c_str(),
            GENERIC_WRITE,
            0,                  // пока пишем — никто не открывает временный файл
            nullptr,
            CREATE_NEW,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);

        if (file != INVALID_HANDLE_VALUE)
            break;

        const DWORD error = GetLastError();
        if (error != ERROR_FILE_EXISTS && error != ERROR_ALREADY_EXISTS)
            return false;
    }

    if (file == INVALID_HANDLE_VALUE)
        return false;

    bool writeOk = false;

    if (!bytes.empty()) {
        DWORD written = 0;
        const DWORD toWrite = static_cast<DWORD>(bytes.size());

        const BOOL wrote = WriteFile(
            file, bytes.data(), toWrite, &written, nullptr);

        writeOk = wrote != FALSE && written == toWrite;
    }

    // Сбрасываем данные файла до его закрытия и до замены основного INI.
    if (writeOk)
        writeOk = FlushFileBuffers(file) != FALSE;

    CloseHandle(file);

    if (!writeOk) {
        DeleteFileW(tempPath.c_str());
        return false;
    }

    // Основной crosshair.ini не трогается до этой строки.
    // Замена выполняется внутри одного каталога/тома.
    if (!MoveFileExW(
            tempPath.c_str(),
            path_.c_str(),
            MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        DeleteFileW(tempPath.c_str());
        return false;
    }

    return true;
}

void IniSettingsStore::Load(Settings& g, Localization& loc) const {
    auto gi = [&](const wchar_t* k, int d) {
        return (int)GetPrivateProfileIntW(L"crosshair", k, d, path_.c_str());
    };
    g.preset = gi(L"preset", 0);
    auto gf = [&](const wchar_t* k, float d) {
        wchar_t s[64] = {};
        GetPrivateProfileStringW(L"crosshair", k, L"", s, 64, path_.c_str());
        if (!s[0]) return d;
        return (float)wcstod(s, nullptr);
    };
    g.size = gf(L"size", 3.0f);
    g.thickness = gf(L"thickness", 1.0f);
    g.gap = gf(L"gap", 1.0f);
    g.opacity = gi(L"opacity", 100);
    g.outline = gi(L"outline", 1) != 0;
    g.outlineThickness = gf(L"othickness", 1.2f);
    g.offsetX = gf(L"offx", 0.0f);
    g.offsetY = gf(L"offy", 0.0f);
    g.holdHide = gi(L"holdhide", 0) != 0;
    g.holdHideKey = gi(L"holdkey", VK_RBUTTON);
    g.holdHideDelayMs = gi(L"holddelay", 150); // старые ini без ключа — 150
    g.appBind = gi(L"appbind", 0) != 0;        // старые ini без ключа — привязка выкл
    wchar_t appName[1024] = {};
    GetPrivateProfileStringW(L"crosshair", L"appname", L"", appName, 1024, path_.c_str());
    g.appTarget = appName;
    g.winStart = gi(L"winstart", 0) != 0;
    const auto* hotkeyDescriptors = GetHotkeyDescriptors();
    const Settings defaults;
    for (size_t i = 0; i < HotkeyDescriptorCount(); ++i) {
        const auto& descriptor = hotkeyDescriptors[i];
        auto& hotkey = g.hotkeys[descriptor.action];
        hotkey.vk = gi(descriptor.vkKey, defaults.hotkeys[descriptor.action].vk);
        hotkey.modifiers = gi(descriptor.modifiersKey, defaults.hotkeys[descriptor.action].modifiers);
    }
    g.ClampAll();
    auto gc = [&](const wchar_t* k, Gdiplus::Color def) {
        wchar_t s[64] = {};
        GetPrivateProfileStringW(L"crosshair", k, L"", s, 64, path_.c_str());
        if (!s[0]) return def;
        int r = 0, gg = 0, b = 0;
        swscanf_s(s, L"%d,%d,%d", &r, &gg, &b);
        return Gdiplus::Color(255, (BYTE)std::clamp(r, 0, 255), (BYTE)std::clamp(gg, 0, 255),
                              (BYTE)std::clamp(b, 0, 255));
    };
    g.color = gc(L"color", Gdiplus::Color(0, 255, 255, 255));
    g.outlineColor = gc(L"ocolor", Gdiplus::Color(255, 0, 0, 0));
    wchar_t ps[MAX_PATH] = {};
    GetPrivateProfileStringW(L"crosshair", L"png", L"", ps, MAX_PATH, path_.c_str());
    g.pngPath = ps;
    // язык по умолчанию — язык системы; выбор пользователя хранится в ini
    loc.SetLanguage(gi(L"lang", Localization::DefaultLanguage()));
}

} // namespace flicksight
