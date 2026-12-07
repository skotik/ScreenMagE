#pragma warning(disable: 6553)

#include "settings.h"
#include <stdio.h>
#include <wchar.h>

const wchar_t* REG_KEY = L"Software\\ScreenMagE";

void ScreenSaverSettings::Load() {
    HKEY hKey;
    LONG result = RegOpenKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, KEY_READ, &hKey);

    if (result != ERROR_SUCCESS) {
        Save();
        return;
    }

    wchar_t buffer[64] = {0};
    DWORD size = sizeof(buffer);
    DWORD type = 0;

    if (RegQueryValueExW(hKey, L"ZoomLevel", nullptr, &type, (LPBYTE)buffer, &size) == ERROR_SUCCESS) {
        if (type == REG_SZ && buffer[0] != L'\0') {
            // Заменяем запятую на точку для корректного парсинга в любой локали
            for (wchar_t* p = buffer; *p; ++p) {
                if (*p == L',') *p = L'.';
            }
            float parsed = wcstof(buffer, nullptr);
            if (parsed > 0.0f) {
                // Значения между 0 и 1.015 визуально не дают зума — переводим в панорамирование
                if (parsed < 1.015f) {
                    parsed = 1.0f;
                }
                zoomLevel = parsed;
            }
        }
    }

    DWORD dwordValue = 0;
    DWORD dwordSize = sizeof(DWORD);

    if (RegQueryValueExW(hKey, L"OffsetX", nullptr, nullptr, (LPBYTE)&dwordValue, &dwordSize) == ERROR_SUCCESS) {
        offsetX = static_cast<int>(dwordValue);
    }

    dwordSize = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"OffsetY", nullptr, nullptr, (LPBYTE)&dwordValue, &dwordSize) == ERROR_SUCCESS) {
        offsetY = static_cast<int>(dwordValue);
    }

    dwordSize = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"IntervalMinutes", nullptr, nullptr, (LPBYTE)&dwordValue, &dwordSize) == ERROR_SUCCESS) {
        int val = static_cast<int>(dwordValue);
        intervalMinutes = (val >= 1) ? val : 1;
    }

    dwordSize = sizeof(DWORD);
    if (RegQueryValueExW(hKey, L"RefreshIntervalMs", nullptr, nullptr, (LPBYTE)&dwordValue, &dwordSize) == ERROR_SUCCESS) {
        int val = static_cast<int>(dwordValue);
        refreshIntervalMs = (val >= 50) ? val : 100;
    }

    RegCloseKey(hKey);
}

void ScreenSaverSettings::Save() {
    HKEY hKey;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, REG_KEY, 0, nullptr,
                        REG_OPTION_NON_VOLATILE, KEY_WRITE, nullptr, &hKey, nullptr) == ERROR_SUCCESS) {
        wchar_t buffer[64];
        swprintf_s(buffer, L"%.6f", zoomLevel);
        RegSetValueExW(hKey, L"ZoomLevel", 0, REG_SZ, (const BYTE*)buffer,
                       (DWORD)((wcslen(buffer) + 1) * sizeof(wchar_t)));

        DWORD value;

        value = static_cast<DWORD>(offsetX);
        RegSetValueExW(hKey, L"OffsetX", 0, REG_DWORD, (const BYTE*)&value, sizeof(DWORD));

        value = static_cast<DWORD>(offsetY);
        RegSetValueExW(hKey, L"OffsetY", 0, REG_DWORD, (const BYTE*)&value, sizeof(DWORD));

        value = static_cast<DWORD>(intervalMinutes);
        RegSetValueExW(hKey, L"IntervalMinutes", 0, REG_DWORD, (const BYTE*)&value, sizeof(DWORD));

        value = static_cast<DWORD>(refreshIntervalMs);
        RegSetValueExW(hKey, L"RefreshIntervalMs", 0, REG_DWORD, (const BYTE*)&value, sizeof(DWORD));

        RegCloseKey(hKey);
    }
}