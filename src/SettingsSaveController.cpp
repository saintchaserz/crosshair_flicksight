#include "SettingsSaveController.h"
#include "UiIds.h"

namespace flicksight {

SettingsSaveController::SettingsSaveController(HWND owner, Settings& settings,
    Localization& loc, ISettingsStore& store)
    : owner_(owner), settings_(settings), loc_(loc), store_(store) {}

void SettingsSaveController::Changed() {
    if (onChange_) onChange_();
    if (!SetTimer(owner_, IDT_SAVE, 400, nullptr)) Save(true);
}

bool SettingsSaveController::Save(bool notifyOnError) {
    if (store_.Save(settings_, loc_)) {
        saveErrorNotified_ = false;
        return true;
    }
    const bool retryArmed = SetTimer(owner_, IDT_SAVE, 2000, nullptr) != 0;
    if (notifyOnError && !saveErrorNotified_) {
        saveErrorNotified_ = true;
        const bool russian = loc_.Language() == Localization::kRussian;
        std::wstring text = russian ? L"Не удалось сохранить настройки в файл:\n"
                                    : L"Failed to save settings to:\n";
        text += store_.Path();
        text += russian
            ? L"\n\nТекущие изменения пока действуют в программе, но могут не восстановиться после её перезапуска. Предыдущая версия crosshair.ini не повреждена.\n\nПроверьте, существует ли папка и разрешена ли запись в неё."
            : L"\n\nCurrent changes still apply while the app is running, but may be lost after restart. The previous crosshair.ini was left unchanged.\n\nCheck that the folder exists and is writable.";
        text += retryArmed
            ? (russian ? L" Программа будет повторять попытку каждые 2 секунды."
                       : L" The app will retry every 2 seconds.")
            : (russian ? L" Не удалось запустить таймер повторной попытки."
                       : L" The retry timer could not be started.");
        MessageBoxW(owner_, text.c_str(), loc_.Text(S_APP_TITLE), MB_ICONWARNING | MB_OK);
    }
    return false;
}

void SettingsSaveController::Flush() {
    KillTimer(owner_, IDT_SAVE);
    store_.Save(settings_, loc_);
}

void SettingsSaveController::OnTimer() {
    KillTimer(owner_, IDT_SAVE);
    Save(true);
}

} // namespace flicksight
