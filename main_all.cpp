#include <windows.h>
#include <shellapi.h>

namespace Monitor {
    int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);
}

int WINAPI SaverWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow);

bool IsMonitorSwitch(LPWSTR arg) {
    if (!arg) return false;
    return (arg[0] == L'/' && (arg[1] == L'm' || arg[1] == L'M') && arg[2] == L'\0');
}


int WINAPI WinMain(_In_ HINSTANCE hInstance,_In_opt_ HINSTANCE hPrevInstance,_In_ LPSTR lpCmdLine,_In_ int nCmdShow) {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    bool isMonitorMode = (argc > 1 && IsMonitorSwitch(argv[1]));
    bool shiftPressed = (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0;
//    bool ctrlPressed  = (GetAsyncKeyState(VK_CONTROL) & 0x8000) != 0;
    LocalFree(argv);
    
    if (isMonitorMode || shiftPressed) {
        return Monitor::WinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow);
    }  else {
        return SaverWinMain(hInstance, hPrevInstance, lpCmdLine, nCmdShow);
        //return 0;
    }
}