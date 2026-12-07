#include <windows.h>
#include <shellapi.h>
#include <powerbase.h>
#include <string>
#include <cwctype>
#include <cerrno>
//debug
//#include <cstdio>

#pragma comment(lib, "PowrProf.lib")
#pragma comment(lib, "Shell32.lib")
#pragma comment(lib, "Gdi32.lib")
#pragma comment(lib, "User32.lib")

// Встроенный манифест совместимости (Windows 7, 8, 8.1, 10, 11) + Common Controls v6 для красивых меню
//#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
//#pragma comment(linker, "/manifest:embed")
//#pragma comment(linker, "/manifestinput:<?xml version='1.0' encoding='UTF-8' standalone='yes'?><assembly xmlns='urn:schemas-microsoft-com:asm.v1' manifestVersion='1.0'><compatibility xmlns='urn:schemas-microsoft-com:compatibility.v1'><application><supportedOS Id='{e2011457-1546-43c5-a5fe-008deee3d3f0}'/><supportedOS Id='{35138b9a-5d96-4fbd-8e2d-a2440225f93a}'/><supportedOS Id='{4a2f28e3-53b9-4441-ba9c-d69d4a4a6e38}'/><supportedOS Id='{1f676c76-80e1-4239-95bb-83d0f6d0da78}'/><supportedOS Id='{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}'/></application></compatibility></assembly>")
#pragma comment(linker, "\"/manifestdependency:type='win32' name='Microsoft.Windows.Common-Controls' version='6.0.0.0' processorArchitecture='*' publicKeyToken='6595b64144ccf1df' language='*'\"")
//#pragma comment(linker, "/manifest:embed")
//#pragma comment(linker, "/manifestinput:app.manifest")

namespace Monitor {

constexpr UINT_PTR IDT_CHECK_TIMER = 1;
constexpr UINT WM_TRAYICON = WM_USER + 1;
constexpr UINT ID_TRAY_EXIT = 1001;
constexpr COLORREF COLOR_ACTIVE    = RGB(40, 180, 99);  // Зеленый: мониторинг активен, все чисто
constexpr COLORREF COLOR_BLOCKED   = RGB(230, 140, 30); // Оранжевый: запуск заблокирован (полный экран / фильм / игра)
constexpr COLORREF COLOR_TRIGGERED = RGB(50, 130, 240); // Синий: скринсейвер уже запущен в этом простое

static bool g_IsRussian = false;

struct MonitorConfig {
    ULONGLONG idleThresholdMs = 600ULL * 1000ULL;    // 64-битный порог простоя (10 мин по умолчанию)
    int targetQunsState = QUNS_ACCEPTS_NOTIFICATIONS; // 5 (при 0 — не проверять)
    bool checkDisplaySleep = true;                    // 1 по умолчанию
    bool triggeredThisIdle = false;                   // Флаг однократного запуска за простой

    // 64-битный учет реального ввода (мышь/клавиатура через Raw Input), не переполняется никогда
    ULONGLONG lastRealInputTick64 = 0;

    // --- СТАРЫЙ КОД (поля для GetLastInputInfo) ---
    // DWORD lastInputTick = 0;
    // DWORD lastCheckTick = 0;
    // ULONGLONG accumulatedIdleMs = 0;

    bool initialized = false;
    COLORREF currentIconColor = CLR_INVALID;
};

MonitorConfig g_Config;
NOTIFYICONDATAW g_Nid = {};
UINT WM_TASKBARCREATED = 0; // Сообщение для восстановления иконки при перезапуске Explorer

// 1. Получение времени простоя в мс (только мышь и клавиатура, игнорируя геймпады)
ULONGLONG UpdateAndGetIdleTimeMs() {
    ULONGLONG now64 = GetTickCount64();

    // Первый запуск или выход из спящего режима: начинаем отсчет простоя с 0
    if (!g_Config.initialized) {
        g_Config.lastRealInputTick64 = now64;
        g_Config.initialized = true;
        return 0;
    }

    return (now64 >= g_Config.lastRealInputTick64) ? (now64 - g_Config.lastRealInputTick64) : 0;

    /* --- СТАРЫЙ КОД (реагировал на геймпады и любые HID-устройства) ---
    DWORD now = GetTickCount();
    LASTINPUTINFO lii = { sizeof(LASTINPUTINFO) };

    if (!GetLastInputInfo(&lii)) {
        return 0;
    }

    if (!g_Config.initialized) {
        g_Config.lastInputTick = lii.dwTime;
        g_Config.lastCheckTick = now;
        g_Config.accumulatedIdleMs = 0;
        g_Config.initialized = true;
        return 0;
    }

    if (lii.dwTime != g_Config.lastInputTick) {
        g_Config.lastInputTick = lii.dwTime;
        g_Config.accumulatedIdleMs = static_cast<DWORD>(now - lii.dwTime);
    } else {
        DWORD delta = static_cast<DWORD>(now - g_Config.lastCheckTick);
        g_Config.accumulatedIdleMs += delta;
    }

    g_Config.lastCheckTick = now;
    return g_Config.accumulatedIdleMs;
    */
}


// 2. Проверка состояния уведомлений пользователя
bool CheckUserNotificationState(int targetState) {
    if (targetState == 0) return true;

    QUERY_USER_NOTIFICATION_STATE currentState;
    if (SUCCEEDED(SHQueryUserNotificationState(&currentState))) {
        return static_cast<int>(currentState) == targetState;
    }
    return false;
}

// 3. Проверка удержания экрана от сна
bool IsDisplaySleepAllowed(bool enabled) {
    if (!enabled) return true;

    EXECUTION_STATE state = 0;
    NTSTATUS status = CallNtPowerInformation(
        SystemExecutionState,
        nullptr, 0,
        &state, sizeof(state)
    );

    if (status == 0) {
        return (state & ES_DISPLAY_REQUIRED) == 0;
    }
    return true;
}

// Запуск самой себя  (основная полезная нагрузка)
void LaunchMainTask() {
    wchar_t exePath[MAX_PATH];
    DWORD len = GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    if (len == 0 || len >= MAX_PATH) return;

    wchar_t dirPath[MAX_PATH] = {0};
    wcsncpy_s(dirPath, MAX_PATH, exePath, _TRUNCATE);

    wchar_t* lastBackslash = wcsrchr(dirPath, L'\\');
    wchar_t* lastSlash = wcsrchr(dirPath, L'/');
    wchar_t* lastSep = (lastBackslash > lastSlash) ? lastBackslash : lastSlash;

    if (lastSep != nullptr) {
        *(lastSep + 1) = L'\0';
    } else {
        dirPath[0] = L'\0';
    }

    // Увеличиваем буфер с запасом
    wchar_t cmdLine[MAX_PATH * 2] = {0};

    // Безопасная сборка строки без проблем с сигнатурами swprintf:
    wcscpy_s(cmdLine, L"\"");
    
    // --- ВАРИАНТ 1: Запуск самой себя ---
    wcscat_s(cmdLine, exePath);
    wcscat_s(cmdLine, L"\" /s");

    // --- ВАРИАНТ 2: Запуск screenmag.exe ---
    //wcscat_s(cmdLine, dirPath);
    //wcscat_s(cmdLine, L"screenmag.exe\" /s");

    STARTUPINFOW si = { sizeof(si) };
    PROCESS_INFORMATION pi = {};

    if (CreateProcessW(
            nullptr,
            cmdLine,
            nullptr,
            nullptr,
            FALSE,
            0,
            nullptr,
            (dirPath[0] == L'\0') ? nullptr : dirPath,
            &si,
            &pi))
    {
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
    }
}


HICON CreateMonitorIcon(COLORREF screenColor) {
    const int size = 16;

    BITMAPINFO bmi = {};
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = size;
    bmi.bmiHeader.biHeight = -size; // Отрицательная высота = координаты сверху вниз (0,0 в левом верхнем углу)
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;

    void* pBits = nullptr;
    HDC hdcScreen = GetDC(nullptr);
    HBITMAP hbmColor = CreateDIBSection(hdcScreen, &bmi, DIB_RGB_COLORS, &pBits, nullptr, 0);
    ReleaseDC(nullptr, hdcScreen);

    if (!hbmColor || !pBits) {
        if (hbmColor) DeleteObject(hbmColor);
        return nullptr;
    }

    // Массив пикселей в формате BGRA (0xAARRGGBB)
    DWORD* pixels = static_cast<DWORD*>(pBits);

    // Цвета элементов (Alpha = 0xFF для непрозрачных, 0x00000000 для прозрачного фона)
    const DWORD cTrans  = 0x00000000; // Прозрачный фон
    const DWORD cFrame  = 0xFFDCDCDC; // Светло-серый корпус/рамка (хорошо видна и на темной, и на светлой теме)
    const DWORD cBorder = 0xFF2B2B2B; // Темная окантовка для контраста
    const DWORD cScreen = 0xFF000000 |
                          (static_cast<DWORD>(GetRValue(screenColor)) << 16) |
                          (static_cast<DWORD>(GetGValue(screenColor)) << 8)  |
                          static_cast<DWORD>(GetBValue(screenColor));

    // Схема монитора 16x16:
    // '.' - прозрачно, '#' - окантовка, 'F' - корпус, 'S' - цветной экран
    const char* sprite[16] = {
        "................",
        ".##############.",
        ".#FFFFFFFFFFFF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FSSSSSSSSSSF#.",
        ".#FFFFFFFFFFFF#.",
        ".##############.",
        ".....#FFFF#.....",
        ".....#FFFF#.....",
        "...###FFFF###...",
        "...##########...",
        "................"
    };

    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            char ch = sprite[y][x];
            DWORD color = cTrans;
            if (ch == '#') color = cBorder;
            else if (ch == 'F') color = cFrame;
            else if (ch == 'S') color = cScreen;
            pixels[y * size + x] = color;
        }
    }

    // Пустая маска (прозрачность берется из альфа-канала hbmColor)
    HBITMAP hbmMask = CreateBitmap(size, size, 1, 1, nullptr);

    ICONINFO ii = {};
    ii.fIcon = TRUE;
    ii.hbmMask = hbmMask;
    ii.hbmColor = hbmColor;

    // CreateIconIndirect создает независимую копию данных иконки
    HICON hIcon = CreateIconIndirect(&ii);

    // Строго удаляем оба временных битмапа — утечек GDI-дескрипторов нет
    DeleteObject(hbmColor);
    DeleteObject(hbmMask);

    return hIcon;
}

void UpdateTrayStatus(COLORREF newColor, const wchar_t* tooltipText) {
    if (g_Config.currentIconColor == newColor) {
        return; // Состояние не менялось — ничего не перерисовываем
    }

    HICON hNewIcon = CreateMonitorIcon(newColor);
    if (!hNewIcon) return;

    HICON hOldIcon = g_Nid.hIcon;
    g_Nid.hIcon = hNewIcon;
    g_Nid.uFlags = NIF_ICON | NIF_TIP;
    wcscpy_s(g_Nid.szTip, tooltipText);

    Shell_NotifyIconW(NIM_MODIFY, &g_Nid);

    if (hOldIcon) {
        DestroyIcon(hOldIcon);
    }

    g_Config.currentIconColor = newColor;
}

// Шаг проверки по таймеру
void OnTimerCheck() {
    ULONGLONG idleMs = UpdateAndGetIdleTimeMs();
//debug
//printf("\rIdle: %llu / %llu ms | triggered: %d   ",
//       idleMs, g_Config.idleThresholdMs, g_Config.triggeredThisIdle);
//fflush(stdout);

    // 1. Пользователь недавно проявлял активность (порог простоя еще не достигнут)
    if (idleMs < g_Config.idleThresholdMs) {
        g_Config.triggeredThisIdle = false;

        // Проверяем, не блокирует ли что-то систему прямо сейчас (полезно видеть заранее)
        bool canRun = CheckUserNotificationState(g_Config.targetQunsState) &&
                      IsDisplaySleepAllowed(g_Config.checkDisplaySleep);

        if (canRun) {
            UpdateTrayStatus(COLOR_ACTIVE, g_IsRussian ? L"Монитор простоя: активен" : L"Idle Monitor: active");
        } else {
            UpdateTrayStatus(COLOR_BLOCKED, g_IsRussian ? L"Монитор простоя: отложен (полный экран / запрет сна)" : L"Idle Monitor: deferred (full-screen / sleep blocked)");
        }
        return;
    }

    // 2. Порог простоя достигнут, но скринсейвер еще не запускался
    if (!g_Config.triggeredThisIdle) {
        bool canRun = CheckUserNotificationState(g_Config.targetQunsState) &&
                      IsDisplaySleepAllowed(g_Config.checkDisplaySleep);

        if (canRun) {
            g_Config.triggeredThisIdle = true;
            UpdateTrayStatus(COLOR_TRIGGERED, g_IsRussian ? L"Монитор простоя: скринсейвер запущен" : L"Idle Monitor: screensaver launched");
            LaunchMainTask();
        } else {
            // Простой уже прошел, но фильм/игра все еще не дают запустить скринсейвер
            UpdateTrayStatus(COLOR_BLOCKED, g_IsRussian ? L"Монитор простоя: ожидание завершения полноэкранного режима" : L"Idle Monitor: waiting for full-screen to end");
        }
    }
}

// Обработчик сообщений окна и трея
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (WM_TASKBARCREATED != 0 && msg == WM_TASKBARCREATED) {
        g_Nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
        Shell_NotifyIconW(NIM_ADD, &g_Nid);
        return 0;
    }
    switch (msg) {
        case WM_INPUT:
            // Фиксируем реальный ввод с мыши или клавиатуры (геймпады сюда не попадают)
            g_Config.lastRealInputTick64 = GetTickCount64();
            g_Config.initialized = true;
            return 0; // Обязательно возвращаем 0 для очистки буфера Raw Input
        case WM_TIMER:
            if (wParam == IDT_CHECK_TIMER) {
                OnTimerCheck();
            }
            return 0;
        case WM_POWERBROADCAST:
            if (wParam == PBT_APMSUSPEND ||
                wParam == PBT_APMRESUMEAUTOMATIC ||
                wParam == PBT_APMRESUMESUSPEND) {
                g_Config.initialized = false;
                // g_Config.accumulatedIdleMs = 0; // --- СТАРЫЙ КОД ---
                g_Config.triggeredThisIdle = false;
            }
            return TRUE;
        case WM_TRAYICON:
            if (lParam == WM_RBUTTONUP) {
                POINT pt;
                GetCursorPos(&pt);
                HMENU hMenu = CreatePopupMenu();
                AppendMenuW(hMenu, MF_STRING, ID_TRAY_EXIT, L"Exit");

                SetForegroundWindow(hwnd);
                TrackPopupMenu(hMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, pt.x, pt.y, 0, hwnd, nullptr);
                DestroyMenu(hMenu);
            }
            return 0;

        case WM_COMMAND:
            if (LOWORD(wParam) == ID_TRAY_EXIT) {
                DestroyWindow(hwnd);
            }
            return 0;

        // Сигнал о скором завершении сеанса / перезагрузке Windows
        case WM_QUERYENDSESSION:
            return TRUE; // Разрешаем системе завершить работу без задержек

        // Непосредственное закрытие сеанса
        case WM_ENDSESSION:
            if (wParam == TRUE) {
                DestroyWindow(hwnd);
            }
            return 0;

        case WM_DESTROY:
            KillTimer(hwnd, IDT_CHECK_TIMER);
            Shell_NotifyIconW(NIM_DELETE, &g_Nid);
            if (g_Nid.hIcon) DestroyIcon(g_Nid.hIcon);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int ParseIntArg(LPWSTR arg, int defaultVal) {
    if (!arg || !*arg) return defaultVal;

    wchar_t* end = nullptr;
    errno = 0;
    long val = wcstol(arg, &end, 10);

    // Проверка: ничего не распарсилось, переполнение long или выход за пределы int
    if (end == arg || errno == ERANGE || val < INT_MIN || val > INT_MAX) {
        return defaultVal;
    }

    return static_cast<int>(val);
}

// Регистронезависимая проверка ключа /m или /M
bool IsMonitorSwitch(LPWSTR arg) {
    if (!arg) return false;
    return (arg[0] == L'/' && (arg[1] == L'm' || arg[1] == L'M') && arg[2] == L'\0');
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int) {
//debug
//if (AttachConsole(ATTACH_PARENT_PROCESS)) {
//    FILE* fDummy;
//    freopen_s(&fDummy, "CONOUT$", "w", stdout);
//}

    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);

    bool isMonitorMode = (argc > 1 && IsMonitorSwitch(argv[1]));
    isMonitorMode = isMonitorMode || ( (GetAsyncKeyState(VK_SHIFT) & 0x8000) != 0 );

    if (!isMonitorMode) {
        LocalFree(argv);
        // --- ВАША ОСНОВНАЯ ЛОГИКА (ЗАПУСК БЕЗ КЛЮЧА /m) ЗДЕСЬ ---
        return 0;
    }

    // Парсинг необязательных параметров после /m (индексы сдвинулись на +1)
    // argv[1] -> /m
    // argv[2] -> минуты простоя
    // argv[3] -> проверка Video (0 или 1)
    // argv[4] -> режим QUNS (0,,QUNS_BUSY,QUNS_RUNNING_D3D_FULL_SCREEN,QUNS_PRESENTATION_MODE,5,QUNS_QUIET_TIME)

    if (argc > 2) {
        int minutes = ParseIntArg(argv[2], 20);
        if (minutes >= 1) g_Config.idleThresholdMs = static_cast<ULONGLONG>(minutes) * 1000ULL * 60ULL;
    }

    if (argc > 3) {
        g_Config.checkDisplaySleep = (ParseIntArg(argv[3], 1) != 0);
    }

    if (argc > 4) {
        g_Config.targetQunsState = ParseIntArg(argv[4], QUNS_ACCEPTS_NOTIFICATIONS);
    }

    LocalFree(argv);

    WORD langId = GetUserDefaultUILanguage();
    g_IsRussian = (PRIMARYLANGID(langId) == LANG_RUSSIAN);

//debug
//printf("\n[START] Threshold: %llu ms, SleepCheck: %d, QUNS: %d\n",
//       g_Config.idleThresholdMs, g_Config.checkDisplaySleep, g_Config.targetQunsState);


    // 1. Защита от повторного запуска монитора
    HANDLE hMutex = CreateMutexW(nullptr, TRUE, L"Local\\IdleTaskMonitor_SingleInstance_Mutex");
    if (hMutex == nullptr || GetLastError() == ERROR_ALREADY_EXISTS) {
        if (hMutex) CloseHandle(hMutex);
        return 0;
    }

    // 2. Регистрация невидимого окна
    WNDCLASSW wc = {};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"IdleMonitorHiddenWndClass";
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(
        0, wc.lpszClassName, L"IdleMonitor",
        0, 0, 0, 0, 0,
        nullptr, nullptr, hInstance, nullptr
    );

    // Регистрация Raw Input (только мышь и клавиатура в фоне, без геймпадов)
    RAWINPUTDEVICE rid[2] = {};
    rid[0].usUsagePage = 0x01; // Generic Desktop Controls
    rid[0].usUsage     = 0x02; // Mouse
    rid[0].dwFlags     = RIDEV_INPUTSINK;
    rid[0].hwndTarget  = hwnd;

    rid[1].usUsagePage = 0x01; // Generic Desktop Controls
    rid[1].usUsage     = 0x06; // Keyboard
    rid[1].dwFlags     = RIDEV_INPUTSINK;
    rid[1].hwndTarget  = hwnd;

    RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));


    // 3. Добавление стандартной иконки IDI_APPLICATION в трей
    g_Nid.cbSize = sizeof(NOTIFYICONDATAW);
    g_Nid.hWnd = hwnd;
    g_Nid.uID = 1;
    g_Nid.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_Nid.uCallbackMessage = WM_TRAYICON;
//    g_Nid.hIcon = LoadIconW(nullptr, IDI_APPLICATION);
    g_Config.currentIconColor = COLOR_ACTIVE;
    g_Nid.hIcon = CreateMonitorIcon(COLOR_ACTIVE);
    wcscpy_s(g_Nid.szTip, L"Idle Monitor active");

    WM_TASKBARCREATED = RegisterWindowMessageW(L"TaskbarCreated");
    Shell_NotifyIconW(NIM_ADD, &g_Nid);

    // 4. Запуск таймера проверки (раз в секунду)
    SetTimer(hwnd, IDT_CHECK_TIMER, 1000, nullptr);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    CloseHandle(hMutex);
    return 0;
}


}
