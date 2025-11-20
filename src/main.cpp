#include <locale>
#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#endif
#include "TimeSheetApp.h"

int main() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif
    std::setlocale(LC_ALL, ".UTF-8");
    TimeSheetApp app;
    app.mainMenu();
    return 0;
}
