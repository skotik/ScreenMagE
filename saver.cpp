#include "saver.h"
#include <cstdlib>
#include <ctime>
#include <cmath>

ScreenSaver::ScreenSaver()
    : m_hInstance(nullptr), m_hWnd(nullptr), m_hMagWindow(nullptr),
      m_hParent(nullptr), m_previewParent(nullptr), m_currentStep(0),
      m_isPanning(false), m_isPreview(false), m_cursorWasHidden(false),
      m_hRawInputWnd(nullptr) {
    m_lastMousePos = {0, 0};
    m_vsX = m_vsY = m_vsW = m_vsH = 0;
    m_magW = m_magH = 0;
    m_currentSrcRect = {0, 0, 0, 0};
}

ScreenSaver::~ScreenSaver() {
    if (m_hRawInputWnd) {
        RAWINPUTDEVICE rid[2] = {};
        rid[0].usUsagePage = 0x01;
        rid[0].usUsage     = 0x02;
        rid[0].dwFlags     = RIDEV_REMOVE;
        rid[0].hwndTarget  = nullptr;
        rid[1].usUsagePage = 0x01;
        rid[1].usUsage     = 0x06;
        rid[1].dwFlags     = RIDEV_REMOVE;
        rid[1].hwndTarget  = nullptr;
        RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
        DestroyWindow(m_hRawInputWnd);
    }
    if (m_hMagWindow) {
        DestroyWindow(m_hMagWindow);
    }
    if (m_hParent) {
        DestroyWindow(m_hParent);
    }
    if (m_hWnd) {
        DestroyWindow(m_hWnd);
    }

    if (!m_isPanning && !m_isPreview) {
        if (m_mag.SetFullscreenTransform) {
            m_mag.SetFullscreenTransform(1.0f, 0, 0);
        }
    }

    if (m_cursorWasHidden) {
        ShowCursor(TRUE);
    }

    if (m_mag.Uninitialize) {  // <-- ДОБАВИТЬ
        m_mag.Uninitialize();
    }

    m_mag.Free();

}

bool ScreenSaver::Initialize(HINSTANCE hInstance, HWND previewParent) {
    m_hInstance = hInstance;
    m_previewParent = previewParent;
    m_settings.Load();

    if (!m_mag.Load()) return false;
    if (!m_mag.Initialize()) return false;  // <-- ДОБАВИТЬ

    // На Windows 7 HasFullscreenApi() вернёт false — уходим в оконный режим
    m_isPanning = (m_settings.zoomLevel == 1.0f) || !m_mag.HasFullscreenApi();
    m_isPreview = (previewParent != nullptr);

    m_vsX = GetSystemMetrics(SM_XVIRTUALSCREEN);
    m_vsY = GetSystemMetrics(SM_YVIRTUALSCREEN);
    m_vsW = GetSystemMetrics(SM_CXVIRTUALSCREEN);
    m_vsH = GetSystemMetrics(SM_CYVIRTUALSCREEN);

    WNDCLASSEXW wc = {sizeof(WNDCLASSEXW)};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.lpszClassName = L"ScreenMagSaver";
    RegisterClassExW(&wc);

    m_hWnd = CreateWindowExW(0, L"ScreenMagSaver", L"", WS_POPUP,
        0, 0, 0, 0, nullptr, nullptr, hInstance, nullptr);
    if (!m_hWnd) return false;
    SetWindowLongPtrW(m_hWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));

    if (m_isPreview) {
        RECT rc;
        GetClientRect(previewParent, &rc);
        m_magW = rc.right - rc.left;
        m_magH = rc.bottom - rc.top;

        m_hMagWindow = CreateWindowW(WC_MAGNIFIER, L"", WS_CHILD | WS_VISIBLE,
            0, 0, m_magW, m_magH, previewParent, nullptr, hInstance, nullptr);

        ApplyNextPosition();

        SetTimer(m_hWnd, 1, 50, nullptr);
        SetTimer(m_hWnd, 2, 2000, nullptr);
        SetTimer(m_hWnd, 4, m_settings.refreshIntervalMs, nullptr);

    } else if (m_isPanning) {
        m_magW = m_vsW;
        m_magH = m_vsH;

        m_hParent = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_LAYERED,
            L"ScreenMagSaver", L"", WS_POPUP | WS_VISIBLE,
            m_vsX, m_vsY, m_vsW, m_vsH, nullptr, nullptr, hInstance, nullptr);
        
        SetLayeredWindowAttributes(m_hParent, 0, 255, LWA_ALPHA);

        m_hMagWindow = CreateWindowW(WC_MAGNIFIER, L"", WS_CHILD | WS_VISIBLE,
            0, 0, m_vsW, m_vsH, m_hParent, nullptr, hInstance, nullptr);

        HWND filterList[] = { m_hParent , m_hMagWindow};
        m_mag.SetWindowFilterList(m_hMagWindow, MW_FILTERMODE_EXCLUDE, 2, filterList);

        // В оконном режиме матрица поддерживает и зум, и сдвиг
        MAGTRANSFORM transform;
        ZeroMemory(&transform, sizeof(transform));
        transform.v[0][0] = m_settings.zoomLevel;
        transform.v[1][1] = m_settings.zoomLevel;
        transform.v[2][2] = 1.0f;
        m_mag.SetWindowTransform(m_hMagWindow, &transform);

        m_cursorWasHidden = true;
        ShowCursor(FALSE);

        ApplyNextPosition();

//        SetTimer(m_hWnd, 1, 100, nullptr);
        SetTimer(m_hWnd, 2, m_settings.intervalMinutes * 60 * 1000, nullptr);
        SetTimer(m_hWnd, 4, m_settings.refreshIntervalMs, nullptr);

    } else {
        ApplyNextPosition();
//        SetTimer(m_hWnd, 1, 100, nullptr);
        SetTimer(m_hWnd, 2, m_settings.intervalMinutes * 60 * 1000, nullptr);
    }

    if (!m_isPreview) {
        m_hRawInputWnd = CreateWindowExW(0, L"ScreenMagSaver", L"", 0,
            0, 0, 0, 0, HWND_MESSAGE, nullptr, hInstance, nullptr);
        if (m_hRawInputWnd) {
            SetWindowLongPtrW(m_hRawInputWnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(this));
            
            RAWINPUTDEVICE rid[2] = {};
            rid[0].usUsagePage = 0x01;
            rid[0].usUsage     = 0x02; // Мышь
            rid[0].dwFlags     = RIDEV_INPUTSINK;
            rid[0].hwndTarget  = m_hRawInputWnd;
            rid[1].usUsagePage = 0x01;
            rid[1].usUsage     = 0x06; // Клавиатура
            rid[1].dwFlags     = RIDEV_INPUTSINK;
            rid[1].hwndTarget  = m_hRawInputWnd;
            RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
        }
    }

    return true;
}

void ScreenSaver::Run() {
    MSG msg;
    BOOL bRet;
    while ((bRet = GetMessageW(&msg, nullptr, 0, 0)) != 0) {
        if (bRet == -1) {
            break;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}

bool ScreenSaver::IsKeyPressed(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

void ScreenSaver::RefreshMagnifier() {
    if (m_hMagWindow && (m_isPanning || m_isPreview)) {
        m_mag.SetWindowSource(m_hMagWindow, m_currentSrcRect);
    }
}

void ScreenSaver::ApplyNextPosition() {
    int x = 0, y = 0;

    switch (m_currentStep) {
        case 0: x =  m_settings.offsetX; y =  m_settings.offsetY; break;
        case 1: x =  0;                  y =  m_settings.offsetY; break;
        case 2: x = -m_settings.offsetX; y =  m_settings.offsetY; break;
        case 3: x = -m_settings.offsetX; y =  0;                  break;
        case 4: x = -m_settings.offsetX; y = -m_settings.offsetY; break;
        case 5: x =  0;                  y = -m_settings.offsetY; break;
        case 6: x =  m_settings.offsetX; y = -m_settings.offsetY; break;
        case 7: x =  m_settings.offsetX; y =  0;                  break;
        case 8: x =  0;                  y =  0;                  break;
    }

    if (m_isPanning || m_isPreview) {
        // Универсальный расчёт: учитываем масштаб, чтобы не было чёрных полей
        int srcW = static_cast<int>(m_magW / m_settings.zoomLevel);
        int srcH = static_cast<int>(m_magH / m_settings.zoomLevel);

        int cx = m_vsX + m_vsW / 2;
        int cy = m_vsY + m_vsH / 2;

        m_currentSrcRect.left   = cx + x - srcW / 2;
        m_currentSrcRect.top    = cy + y - srcH / 2;
        m_currentSrcRect.right  = m_currentSrcRect.left + srcW;
        m_currentSrcRect.bottom = m_currentSrcRect.top + srcH;

        if (m_isPreview) {
            MAGTRANSFORM previewTransform;
            ZeroMemory(&previewTransform, sizeof(previewTransform));
            previewTransform.v[0][0] = (float)m_magW / (float)m_vsW;
            previewTransform.v[1][1] = (float)m_magH / (float)m_vsH;
            previewTransform.v[2][2] = 1.0f;
            m_mag.SetWindowTransform(m_hMagWindow, &previewTransform);
        }

        m_mag.SetWindowSource(m_hMagWindow, m_currentSrcRect);
    } else {
        if (m_mag.SetFullscreenTransform) {
            m_mag.SetFullscreenTransform(m_settings.zoomLevel, x, y);
        }
    }

    m_currentStep = (m_currentStep + 1) % 9;
}

LRESULT CALLBACK ScreenSaver::WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    ScreenSaver* saver = reinterpret_cast<ScreenSaver*>(GetWindowLongPtrW(hwnd, GWLP_USERDATA));

    switch (msg) {
        case WM_SETCURSOR:
            if (saver && !saver->m_isPreview) {
                SetCursor(nullptr);
                return TRUE;
            }
            break;
        case WM_TIMER:
            if (wParam == 1) {
                // Только для preview: проверяем жизнь окна
                if (saver && saver->m_isPreview) {
                    if (!IsWindow(saver->m_previewParent) || !IsWindowVisible(saver->m_previewParent)) {
                        PostQuitMessage(0);
                        return 0;
                    }
                }
                return 0;
            } else if (wParam == 2) {
                if (saver) {
                    saver->ApplyNextPosition();
                }
            } else if (wParam == 4) {
                if (saver) {
                    saver->RefreshMagnifier();
                }
            }
            return 0;
        case WM_INPUT:
            // Любое действие мыши/клавиатуры — закрываем скринсейвер
            if (saver && !saver->m_isPreview) {
                // Отписываемся, чтобы не получать больше событий
                RAWINPUTDEVICE rid[2] = {};
                rid[0].usUsagePage = 0x01;
                rid[0].usUsage     = 0x02;
                rid[0].dwFlags     = RIDEV_REMOVE;
                rid[0].hwndTarget  = nullptr;
                rid[1].usUsagePage = 0x01;
                rid[1].usUsage     = 0x06;
                rid[1].dwFlags     = RIDEV_REMOVE;
                rid[1].hwndTarget  = nullptr;
                RegisterRawInputDevices(rid, 2, sizeof(RAWINPUTDEVICE));
                
                PostQuitMessage(0);
            }
            return 0;
        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hwnd, msg, wParam, lParam);
}