#include <windows.h>
#include <stdio.h>
#include <wchar.h>
#include <stdlib.h>
#include <vector>
#include "saver.h"
#include "settings.h"

#define IDC_ZOOM        1001
#define IDC_OFFSETX     1002
#define IDC_OFFSETY     1003
#define IDC_INTERVAL    1004
#define IDC_REFRESH     1005
#define IDC_TEST        1006
#define IDC_MONITOR     1007

struct DialogBuilder {
    alignas(4) BYTE buf[2048]; // 4 КБ хватит на ~50-80 элементов управления
    size_t size = 0;
    int itemCount = 0;

    void Write(const void* data, size_t len) {
        if (size + len <= sizeof(buf)) {
            memcpy(buf + size, data, len);
            size += len;
        }
    }

    void Align4() {
        while (size % 4 != 0 && size < sizeof(buf)) {
            buf[size++] = 0;
        }
    }

    void AddItem(DWORD style, short x, short y, short cx, short cy,
                 WORD id, WORD classAtom, const wchar_t* title) {
        Align4();
        DLGITEMTEMPLATE it = {};
        it.style = style;
        it.x = x; it.y = y; it.cx = cx; it.cy = cy; it.id = id;
        Write(&it, sizeof(it));

        WORD marker = 0xFFFF;
        Write(&marker, sizeof(marker));
        Write(&classAtom, sizeof(classAtom));

        size_t tlen = (wcslen(title) + 1) * sizeof(wchar_t);
        Write(title, tlen);

        WORD zero = 0;
        Write(&zero, sizeof(zero));
        itemCount++;
    }

    DLGTEMPLATE* Build(DWORD style, short x, short y, short cx, short cy,
                       const wchar_t* title) {
        size = 0;
        itemCount = 0;

        DLGTEMPLATE dlg = {};
        dlg.style = style;
        dlg.x = x; dlg.y = y; dlg.cx = cx; dlg.cy = cy;
        Write(&dlg, sizeof(dlg));

        WORD zero = 0;
        Write(&zero, sizeof(zero)); // меню
        Write(&zero, sizeof(zero)); // класс окна

        size_t tlen = (wcslen(title) + 1) * sizeof(wchar_t);
        Write(title, tlen);

        return (DLGTEMPLATE*)buf;
    }

    void Finalize() {
        ((DLGTEMPLATE*)buf)->cdit = (WORD)itemCount;
    }
};


#define ST_STATIC   (WS_CHILD | WS_VISIBLE | SS_LEFT)
#define ST_EDIT     (WS_CHILD | WS_VISIBLE | WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL)
#define ST_EDIT_NUM (ST_EDIT | ES_NUMBER)
#define ST_BUTTON   (WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON)

// Запуск самого себя с указанным аргументом (без STL)
static void LaunchSelf(const wchar_t* arg) {
    wchar_t exePath[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return;

    // Собираем командную строку: "C:\path\to\exe" /arg
    wchar_t cmdLine[MAX_PATH * 2] = {0};
    wcscpy_s(cmdLine, L"\"");
    wcscat_s(cmdLine, exePath);
    wcscat_s(cmdLine, L"\" ");
    wcscat_s(cmdLine, arg);

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};

    CreateProcessW(
        nullptr,
        cmdLine,
        nullptr,
        nullptr,
        FALSE,
        0,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (pi.hProcess) {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}

// Чтение настроек из диалога в структуру (выносится в отдельную функцию, чтобы не дублировать)
static void ReadDialogFields(HWND hwnd, ScreenSaverSettings* s) {
    wchar_t tmp[32];

    GetDlgItemText(hwnd, IDC_ZOOM, tmp, 32);
    for (wchar_t* p = tmp; *p; ++p) {
        if (*p == L',') *p = L'.';
    }
    float z = wcstof(tmp, nullptr);
    if (z > 0.0f) {
        if (z < 1.015f) z = 1.0f;
        s->zoomLevel = z;
    }

    GetDlgItemText(hwnd, IDC_OFFSETX, tmp, 32);
    s->offsetX = _wtoi(tmp);

    GetDlgItemText(hwnd, IDC_OFFSETY, tmp, 32);
    s->offsetY = _wtoi(tmp);

    GetDlgItemText(hwnd, IDC_INTERVAL, tmp, 32);
    int m = _wtoi(tmp);
    s->intervalMinutes = (m >= 1) ? m : 1;

    GetDlgItemText(hwnd, IDC_REFRESH, tmp, 32);
    int r = _wtoi(tmp);
    s->refreshIntervalMs = (r >= 50) ? r : 100;
}


INT_PTR CALLBACK SettingsDlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ScreenSaverSettings* s = (ScreenSaverSettings*)GetWindowLongPtr(hwnd, GWLP_USERDATA);

    switch (msg) {
        case WM_INITDIALOG: {
            s = (ScreenSaverSettings*)lParam;
            SetWindowLongPtr(hwnd, GWLP_USERDATA, (LONG_PTR)s);

            wchar_t tmp[32];
            swprintf_s(tmp, L"%.6f", s->zoomLevel);
            SetDlgItemText(hwnd, IDC_ZOOM, tmp);

            swprintf_s(tmp, L"%d", s->offsetX);
            SetDlgItemText(hwnd, IDC_OFFSETX, tmp);

            swprintf_s(tmp, L"%d", s->offsetY);
            SetDlgItemText(hwnd, IDC_OFFSETY, tmp);

            swprintf_s(tmp, L"%d", s->intervalMinutes);
            SetDlgItemText(hwnd, IDC_INTERVAL, tmp);

            swprintf_s(tmp, L"%d", s->refreshIntervalMs);
            SetDlgItemText(hwnd, IDC_REFRESH, tmp);
            return TRUE;
        }
        case WM_COMMAND:
            if (LOWORD(wParam) == IDC_TEST) {
                // Сохраняем настройки и запускаем скринсейвер
                ReadDialogFields(hwnd, s);
                s->Save();
                LaunchSelf(L"/s");
                EndDialog(hwnd, IDOK);
                return TRUE;
            }
            if (LOWORD(wParam) == IDC_MONITOR) {
                // Запускаем монитор простоя
                LaunchSelf(L"/m");
                EndDialog(hwnd, IDOK);
                return TRUE;
            }
            if (LOWORD(wParam) == IDOK) {
                ReadDialogFields(hwnd, s);
                s->Save();
                EndDialog(hwnd, IDOK);
                return TRUE;
            }
            if (LOWORD(wParam) == IDCANCEL) {
                EndDialog(hwnd, IDCANCEL);
                return TRUE;
            }
            return TRUE;
        case WM_CLOSE:
            EndDialog(hwnd, IDCANCEL);
            return TRUE;
    }
    return FALSE;
}

INT_PTR ShowSettingsDialog(_In_ HINSTANCE hInstance) {
    ScreenSaverSettings settings;
    settings.Load();

    // Увеличиваем ширину до 260 и высоту до 155 для двух рядов кнопок
    DialogBuilder b;
    b.Build(WS_CAPTION | WS_POPUP | WS_SYSMENU | DS_MODALFRAME | DS_CENTER,
            0, 0, 260, 155, L"Screen Magnifier Settings");

    // Zoom — увеличиваем ширину статика до 80, сдвигаем edit на x=95
    b.AddItem(ST_STATIC, 10, 10, 80, 8,  (WORD)0xFFFF, (WORD)0x0082, L"Zoom 1.0 or >1.015:");
    b.AddItem(ST_EDIT, 95, 8, 70, 12, (WORD)IDC_ZOOM, (WORD)0x0081, L"");

    b.AddItem(ST_STATIC, 10, 25, 50, 8,  (WORD)0xFFFF, (WORD)0x0082, L"Offset X:");
    b.AddItem(ST_EDIT_NUM, 95, 23, 70, 12, (WORD)IDC_OFFSETX, (WORD)0x0081, L"");

    b.AddItem(ST_STATIC, 10, 40, 50, 8,  (WORD)0xFFFF, (WORD)0x0082, L"Offset Y:");
    b.AddItem(ST_EDIT_NUM, 95, 38, 70, 12, (WORD)IDC_OFFSETY, (WORD)0x0081, L"");

    b.AddItem(ST_STATIC, 10, 55, 50, 8,  (WORD)0xFFFF, (WORD)0x0082, L"Interval (min):");
    b.AddItem(ST_EDIT_NUM, 95, 53, 70, 12, (WORD)IDC_INTERVAL, (WORD)0x0081, L"");

    b.AddItem(ST_STATIC, 10, 70, 50, 8,  (WORD)0xFFFF, (WORD)0x0082, L"Refresh (ms):");
    b.AddItem(ST_EDIT_NUM, 95, 68, 70, 12, (WORD)IDC_REFRESH, (WORD)0x0081, L"");

    // Первый ряд кнопок: Test и Monitor (слева)
    b.AddItem(ST_BUTTON, 10, 95, 60, 14, (WORD)IDC_TEST,    (WORD)0x0080, L"Test");
    b.AddItem(ST_BUTTON, 75, 95, 60, 14, (WORD)IDC_MONITOR, (WORD)0x0080, L"Monitor");

    // Второй ряд кнопок: OK и Cancel (справа)
    b.AddItem(ST_BUTTON | BS_DEFPUSHBUTTON, 140, 95, 50, 14, (WORD)IDOK,     (WORD)0x0080, L"OK");
    b.AddItem(ST_BUTTON,                    195, 95, 50, 14, (WORD)IDCANCEL, (WORD)0x0080, L"Cancel");

    b.Finalize();

    return DialogBoxIndirectParamW(hInstance, (DLGTEMPLATE*)b.buf,
                                   nullptr, SettingsDlgProc, (LPARAM)&settings);
}

bool IsDwmCompositionEnabled() {
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (!hDwm) return false;

    typedef HRESULT(WINAPI* PFN_DwmIsCompositionEnabled)(BOOL*);
    auto pDwmIsCompositionEnabled = reinterpret_cast<PFN_DwmIsCompositionEnabled>(
        GetProcAddress(hDwm, "DwmIsCompositionEnabled"));

    BOOL enabled = FALSE;
    if (pDwmIsCompositionEnabled) {
        if (FAILED(pDwmIsCompositionEnabled(&enabled))) {
            enabled = FALSE;
        }
    }

    FreeLibrary(hDwm);
    return enabled != FALSE;
}


int WINAPI SaverWinMain(
    _In_ HINSTANCE hInstance,
    _In_opt_ HINSTANCE /* hPrevInstance */,
    _In_ LPSTR /* lpCmdLine */,
    _In_ int /* nCmdShow */)
{
    LPWSTR cmdLine = GetCommandLineW();
    int argc;
    LPWSTR* argv = CommandLineToArgvW(cmdLine, &argc);

    bool runSaver = false;
    bool showConfig = false;
    bool runPreview = false;
    HWND previewHwnd = nullptr;

    for (int i = 1; i < argc; i++) {
        if (argv[i][0] == L'/' || argv[i][0] == L'-') {
            wchar_t arg = towlower(argv[i][1]);
            if (arg == L's') runSaver = true;
            else if (arg == L'c') showConfig = true;
            else if (arg == L'p' && i + 1 < argc) {
                runPreview = true;
                previewHwnd = reinterpret_cast<HWND>(_wtoi64(argv[i+1]));
                i++;
            }
        }
    }

    LocalFree(argv);

    if (showConfig) {
        ShowSettingsDialog(hInstance);
        if ( ! IsDwmCompositionEnabled() ) {
            MessageBoxW(nullptr,
                L"ScreenMag requires Desktop Composition (Aero) to be enabled on Windows 7.\n\n"
                L"Please enable Aero theme:\n"
                L"  Right-click desktop -> Personalize -> Select an Aero theme\n\n"
                L"The screensaver cannot run without it.",
                L"ScreenMag - Aero Required",
                MB_OK | MB_ICONWARNING);
            return false;
        }
        return 0;
    }

    if (runPreview) {
        ScreenSaver saver;
        if (saver.Initialize(hInstance, previewHwnd)) {
            saver.Run();
        }
        return 0;
    }

    if (runSaver) {
        HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\IdleTaskSaver_SingleInstance_Mutex");
        if (hMutex == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
            if (hMutex) CloseHandle(hMutex);
            return 0;
        }

        ScreenSaver saver;
        if (saver.Initialize(hInstance)) {
            saver.Run();
        }
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    ShowSettingsDialog(hInstance);
    return 0;
}