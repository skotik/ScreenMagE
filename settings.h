#pragma once
#include <windows.h>

struct ScreenSaverSettings {
    float zoomLevel = 1.015f;         // 1.0 = панорамирование, >= 1.015 = зум
    int offsetX = 5;
    int offsetY = 5;
    int intervalMinutes = 1;
    int refreshIntervalMs = 100;

    void Load();
    void Save();
};