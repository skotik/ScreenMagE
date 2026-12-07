#pragma once
#include <windows.h>
#include <magnification.h>

class MagApi {
public:
    using PFN_MagInitialize             = BOOL (WINAPI*)(void);
    using PFN_MagUninitialize           = BOOL (WINAPI*)(void);
    using PFN_MagSetWindowSource        = BOOL (WINAPI*)(HWND, RECT);
    using PFN_MagSetWindowTransform     = BOOL (WINAPI*)(HWND, PMAGTRANSFORM);
    using PFN_MagSetWindowFilterList    = BOOL (WINAPI*)(HWND, DWORD, int, HWND*);
    using PFN_MagSetFullscreenTransform = BOOL (WINAPI*)(float, int, int);

    HMODULE hDll = nullptr;
    PFN_MagInitialize             Initialize             = nullptr;
    PFN_MagUninitialize           Uninitialize           = nullptr;
    PFN_MagSetWindowSource        SetWindowSource        = nullptr;
    PFN_MagSetWindowTransform     SetWindowTransform     = nullptr;
    PFN_MagSetWindowFilterList    SetWindowFilterList    = nullptr;
    PFN_MagSetFullscreenTransform SetFullscreenTransform = nullptr;

    bool Load() {
        if (hDll) return true;
        hDll = LoadLibraryW(L"Magnification.dll");
        if (!hDll) return false;

        Initialize             = reinterpret_cast<PFN_MagInitialize>(GetProcAddress(hDll, "MagInitialize"));
        Uninitialize           = reinterpret_cast<PFN_MagUninitialize>(GetProcAddress(hDll, "MagUninitialize"));
        SetWindowSource        = reinterpret_cast<PFN_MagSetWindowSource>(GetProcAddress(hDll, "MagSetWindowSource"));
        SetWindowTransform     = reinterpret_cast<PFN_MagSetWindowTransform>(GetProcAddress(hDll, "MagSetWindowTransform"));
        SetWindowFilterList    = reinterpret_cast<PFN_MagSetWindowFilterList>(GetProcAddress(hDll, "MagSetWindowFilterList"));
        SetFullscreenTransform = reinterpret_cast<PFN_MagSetFullscreenTransform>(GetProcAddress(hDll, "MagSetFullscreenTransform"));

        if (!Initialize || !Uninitialize || !SetWindowSource || !SetWindowTransform || !SetWindowFilterList) {
            Free();
            return false;
        }
        return true;
    }

    bool HasFullscreenApi() const {
        return SetFullscreenTransform != nullptr;
    }

    void Free() {
        if (hDll) {
            FreeLibrary(hDll);
            hDll = nullptr;
        }
        Initialize = nullptr;
        Uninitialize = nullptr;
        SetWindowSource = nullptr;
        SetWindowTransform = nullptr;
        SetWindowFilterList = nullptr;
        SetFullscreenTransform = nullptr;
    }

    ~MagApi() {
        Free();
    }
};