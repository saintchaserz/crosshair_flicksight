#include <windows.h>

#include "App.h"

// точка входа: только создаёт приложение и запускает его
int APIENTRY wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int) {
    flicksight::App app(hInst);
    return app.Run();
}
