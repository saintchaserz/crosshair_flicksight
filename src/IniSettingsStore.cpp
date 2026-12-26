#include "IniSettingsStore.h"

#include <shlobj.h> // SHGetFolderPathW (CSIDL_APPDATA)
#include <stdio.h>
#include <windows.h>

#include <algorithm>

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
    // фолбэк, если APPDATA недоступен: рядом с exe
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    path = buf;
    auto p = path.find_last_of(L"\\/");
    path.resize(p + 1);
    path += L"crosshair.ini";
    return path;
}

bool IniSettingsStore::Exists() const {
    return GetFileAttributesW(path_.c_str()) != INVALID_FILE_ATTRIBUTES;
}

void IniSettingsStore::Save(const Settings& g, const Localization& loc) const {
    auto w = [&](const wchar_t* k, const std::wstring& v) {
        WritePrivateProfileStringW(L"crosshair", k, v.c_str(), path_.c_str());
    };
    auto wi = [&](const wchar_t* k, int v) { w(k, std::to_wstring(v)); };
    wchar_t s[64];
    auto wf = [&](const wchar_t* k, float v) { swprintf_s(s, L"%.2f", v); w(k, s); };
    wi(L"preset", g.preset);
    wf(L"size", g.size); wf(L"thickness", g.thickness);
    wf(L"gap", g.gap); wi(L"opacity", g.opacity); wi(L"outline", g.outline ? 1 : 0);
    wf(L"othickness", g.outlineThickness); wf(L"offx", g.offsetX); wf(L"offy", g.offsetY);
    swprintf_s(s, L"%d,%d,%d", (int)g.color.GetR(), (int)g.color.GetG(), (int)g.color.GetB());
    w(L"color", s);
    swprintf_s(s, L"%d,%d,%d", (int)g.outlineColor.GetR(), (int)g.outlineColor.GetG(),
               (int)g.outlineColor.GetB());
    w(L"ocolor", s);
    w(L"png", g.pngPath);
    wi(L"holdhide", g.holdHide ? 1 : 0);
    wi(L"holdkey", g.holdHideKey);
    wi(L"holddelay", g.holdHideDelayMs);
    wi(L"appbind", g.appBind ? 1 : 0);
    w(L"appname", g.appTarget);
    wi(L"winstart", g.winStart ? 1 : 0);
    wi(L"lang", loc.Language());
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
    g.holdHide = gi(L"holdhide", 1) != 0;
    g.holdHideKey = gi(L"holdkey", VK_RBUTTON);
    g.holdHideDelayMs = gi(L"holddelay", 150); // старые ini без ключа — 150
    g.appBind = gi(L"appbind", 0) != 0;        // старые ini без ключа — привязка выкл
    wchar_t appName[MAX_PATH] = {};
    GetPrivateProfileStringW(L"crosshair", L"appname", L"", appName, MAX_PATH, path_.c_str());
    g.appTarget = appName;
    g.winStart = gi(L"winstart", 0) != 0;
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
