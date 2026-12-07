#pragma once
#include "settings.h"
#include "MagLoader.h"

class ScreenSaver {
public:
    ScreenSaver();
    ~ScreenSaver();

    bool Initialize(HINSTANCE hInstance, HWND previewParent = nullptr);
    void Run();

private:
    static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

    void ApplyNextPosition();
    bool IsKeyPressed(int vk);
    void RefreshMagnifier();

    HINSTANCE m_hInstance;
    HWND m_hWnd;
    HWND m_hRawInputWnd;  // Message-only window для Raw Input
    HWND m_hMagWindow;
    HWND m_hParent;
    HWND m_previewParent;
    ScreenSaverSettings m_settings;
    MagApi m_mag;
    int m_currentStep;
    POINT m_lastMousePos;

    bool m_isPanning;
    bool m_isPreview;
    bool m_cursorWasHidden;

    RECT m_currentSrcRect;

    int m_vsX, m_vsY, m_vsW, m_vsH;
    int m_magW, m_magH;
};