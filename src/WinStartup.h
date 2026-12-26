#pragma once

namespace flicksight {

// Автозапуск текущего exe в HKCU\Software\Microsoft\Windows\CurrentVersion\Run.
// Возвращает false только при реальной ошибке (не открылся ключ, не записалось
// или не удалилось значение); отсутствие значения при выключении — не ошибка.
bool SetWindowsStartup(bool enabled);

} // namespace flicksight
