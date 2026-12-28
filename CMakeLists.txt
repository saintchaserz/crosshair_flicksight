cmake_minimum_required(VERSION 3.20)
project(flicksight CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Иконка exe: абсолютный путь подставляется в шаблон rc
set(FLICK_ICON "${CMAKE_CURRENT_SOURCE_DIR}/assets/flicksight.ico")
configure_file(src/app.rc.in ${CMAKE_CURRENT_BINARY_DIR}/app.rc @ONLY)

add_executable(flicksight WIN32
    src/main.cpp
    src/App.cpp
    src/BindDialog.cpp
    src/CrosshairPresetCatalog.cpp
    src/CrosshairRenderer.cpp
    src/HoldHideHook.cpp
    src/HoldKeyBindingController.cpp
    src/HotkeyCatalog.cpp
    src/HotkeyManager.cpp
    src/IniSettingsStore.cpp
    src/Localization.cpp
    src/OverlayWindow.cpp
    src/PngImage.cpp
    src/Settings.cpp
    src/SettingsPanel.cpp
    src/SettingsPanelView.cpp
    src/SettingsSaveController.cpp
    src/SingleInstance.cpp
    src/TargetProcessMonitor.cpp
    src/TrayController.cpp
    src/TrayIcon.cpp
    src/UiTheme.cpp
    src/WinStartup.cpp
    src/app.manifest
    ${CMAKE_CURRENT_BINARY_DIR}/app.rc
)

target_compile_definitions(flicksight PRIVATE
    UNICODE
    _UNICODE
    WIN32_LEAN_AND_MEAN
    NOMINMAX
    _WIN32_WINNT=0x0601
)

target_compile_options(flicksight PRIVATE /utf-8 /W3 /O2 /GL)
target_link_options(flicksight PRIVATE /LTCG)

target_link_libraries(flicksight PRIVATE
    advapi32
    gdiplus
    comctl32
    comdlg32
    shell32
)