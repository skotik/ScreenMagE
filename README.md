# ScreenMagE - Screen Magnifier Screensaver

🔍 A Windows screensaver and idle monitor that gently pans and zooms your screen to prevent OLED burn-in and LCD image retention.


![Version](https://img.shields.io/badge/version-1.0-blue)
![Platform](https://img.shields.io/badge/platform-Windows%207%2F10%2F11-lightgrey)
![License](https://img.shields.io/badge/license-MIT-green)

---

## 🌟 Features

- **Dual-mode screensaver**: Fullscreen magnification (Win8+) and window-based panning (Win7+)
- **Built-in Idle Monitor**: Tray icon with color-coded status (green/orange/blue), launches screensaver after configurable idle time
- **Raw Input detection**: Instant wake-up on any mouse/keyboard event (no polling delay, no gamepad false positives)
- **Smart blocking**: Automatically skips launch during full-screen apps, games, or when display sleep is suppressed
- **9-point movement pattern**: Smoothly cycles through corners, edges, and center
- **Configurable via GUI**: No need to edit the registry manually
- **Universal binary**: Single `.exe` file works on Windows 7, 10, and 11
- **OLED/LCD protection**: Prevents permanent image retention on modern displays

---

## 📦 Installation

Copy to any folder 

### Running the Idle Monitor

The idle monitor is the same executable, launched with the `/m` switch (or by holding **Shift** while starting):

    ScreenMagE.exe /m                  # Start monitor with default settings (10 min idle)
    ScreenMagE.exe /m 5                # Start monitor, trigger after 5 minutes of idle
    ScreenMagE.exe /m 5 1 5            # 5 min idle, check display sleep (1), check QUNS state 5

The monitor places a small colored icon in the system tray:

- 🟢 **Green** — monitoring active, system is idle-allowed
- 🟠 **Orange** — launch blocked (full-screen app, presentation mode, or display sleep suppressed)
- 🔵 **Blue** — screensaver has been launched for this idle session

Right-click the icon -> **Exit** to stop the monitor.

> **Tip**: To auto-start the monitor on login, create a shortcut to `ScreenMagE.exe /m` in `shell:startup` or any over method of autostart.

---

## 🎛️ Settings

All settings are stored in the Windows Registry at:
`HKEY_CURRENT_USER\Software\ScreenMagE`

You can configure them via the built-in GUI (recommended) or manually edit the registry

### Zoom Level (`ZoomLevel` - REG_SZ)

**Controls the magnification factor of the screen**

| Value | Behavior | Mode |
|-------|----------|------|
| `1.0` | No zoom, pure panning | Window mode |
| `1.001 - 1.014` | Automatically converted to `1.0` | Window mode |
| `>= 1.015` | Actual zoom applied | Fullscreen mode (Win8+) |

**Why 1.015 minimum?**
Values below 1.015 (0-1.5% zoom) are visually imperceptible but would prevent the panning mode from activating. The threshold ensures clean mode switching

### Offset X / Offset Y (`OffsetX`, `OffsetY` - REG_DWORD)

**Horizontal and vertical movement amplitude in pixels**

Defines how far the screen shifts from the center position. Higher values = more dramatic movement

- **Recommended**: `5 - 20` pixels
- **Default**: `5`

### Interval (`IntervalMinutes` - REG_DWORD)

**Time between position changes in minutes**

How long the screensaver stays at each of the 9 positions before moving to the next

- **Minimum**: `1` minute (enforced)
- **Recommended**: `1 - 5` minutes
- **Default**: `1`

### Refresh Rate (`RefreshIntervalMs` - REG_DWORD)

**Screen update frequency in milliseconds (Window mode only)**

Controls how often the magnifier window re-captures the screen to show live updates (video playback, animations, etc.)

- **Minimum**: `50` ms (20 FPS, enforced)
- **Recommended**: `100 - 200` ms (5-10 FPS)
- **Default**: `100` ms (10 FPS)

---

## 🧠 Idle Monitor

The built-in idle monitor watches for user inactivity and launches the screensaver automatically. It is designed to be lightweight and non-intrusive.

### How It Detects Idle Time

- **Raw Input only** (`WM_INPUT` with `RIDEV_INPUTSINK`): listens exclusively to real mouse and keyboard events.
- **Gamepads are ignored**: unlike `GetLastInputInfo()`, which counts any HID activity, Raw Input filters out game controllers and other non-keyboard/mouse devices.
- **64-bit tick counter** (`GetTickCount64`): no overflow issues, even on long-running systems.

### Smart Launch Conditions

Before launching the screensaver, the monitor checks:

1. **`SHQueryUserNotificationState`** — is the user in full-screen mode, presentation mode, or quiet time? If yes, the launch is deferred.
2. **`CallNtPowerInformation(SystemExecutionState)`** — is some app holding `ES_DISPLAY_REQUIRED` (e.g., a video player)? If yes, the launch is deferred.

This prevents the screensaver from interrupting movies, games, or presentations.

### Tray Icon

The monitor runs silently in the system tray with a 16x16 pixel icon:

| Color | Meaning |
|-------|---------|
| 🟢 Green | Monitoring active, system is ready |
| 🟠 Orange | Launch blocked (full-screen app / sleep suppressed) |
| 🔵 Blue | Screensaver was launched for this idle session |

Right-click the icon to exit the monitor.

### Command Line Parameters for Monitor

    ScreenMagE.exe /m [minutes] [checkSleep] [qunsState]

| Parameter | Default | Description |
|-----------|---------|-------------|
| `minutes` | `10` | Idle time in minutes before launching the screensaver |
| `checkSleep` | `1` | `1` = check if display sleep is allowed, `0` = skip check |
| `qunsState` | `5` | `0` = skip QUNS check, `5` = require `QUNS_ACCEPTS_NOTIFICATIONS` |

**Examples:**

    ScreenMagE.exe /m              # 10 minutes, all checks enabled
    ScreenMagE.exe /m 3            # 3 minutes, all checks enabled
    ScreenMagE.exe /m 3 0 0        # 3 minutes, no checks at all (always launch)

### QUNS (Query User Notification State) Reference

The /m monitor parameter qunsState allows you to fine-tune when the screensaver is allowed to launch based on the current system state.

| Value | Constant | Description |
|-------|----------|-------------|
| 0 | (Skip Check) | Do not check QUNS. The screensaver will launch unconditionally after the idle timeout. |
| 1 | QUNS_BUSY | The user is busy (e.g., a full-screen application is running). |
| 2 | QUNS_RUNNING_D3D_FULL_SCREEN | A DirectX application is running in full-screen mode (typical for games). |
| 3 | QUNS_PRESENTATION_MODE | Windows Presentation Mode is active (suppresses notifications and screen savers). |
| 4 | QUNS_ACCEPTS_NOTIFICATIONS | Normal state. The user is active and accepting notifications. |
| 5 | QUNS_QUIET_TIME | "Quiet Hours" (Focus Assist) is active. Notifications are suppressed. |
| 6 | QUNS_APP | A modern UWP/Win32 app has explicitly requested to suppress notifications (Windows 10+). |

Recommendation: Use 5 (default) to prevent the screensaver from interrupting presentations, movies, or games. Use 0 if you want the screensaver to run unconditionally regardless of what is currently on the screen.

---

## ⚙️ How It Works & API Trade-offs

ScreenMagE utilizes the Windows Magnification API but splits its logic into two distinct modes depending on the zoom level and OS version

### Mode 1: Fullscreen Magnification (Windows 8/10/11)

**API**: `MagSetFullscreenTransform(zoom, offsetX, offsetY)`

- **Activation**: `zoomLevel >= 1.015`
- **FPS**: Standard (60+ FPS, handled natively by Windows DWM)
- **Performance**: Excellent, hardware-accelerated
- **Limitation**: You **cannot** set a zoom level between `1.0` and `1.014`. If you want true 1:1 panning without any zoom, this mode will not work

This mode uses Windows' built-in fullscreen magnification API. The entire screen is zoomed and shifted atomically. No additional windows are created, and performance is optimal.

### Mode 2: Window-Based Panning (Windows 7/10/11)

**API**: `MagSetWindowTransform()` + `MagSetWindowSource()`

- **Activation**: `zoomLevel = 1.0` (or any zoom on Windows 7)
- **FPS**: Limited by the `RefreshIntervalMs` setting
- **Performance**: Good, but requires periodic screen re-capture via a timer
- **Advantage**: Allows **true 1:1 panning** (`zoom = 1.0`) without any visual distortion, which is ideal for subtle OLED protection. It also provides backward compatibility for Windows 7

This mode creates a fullscreen transparent window with a magnifier control. The magnifier captures a region of the screen and displays it with transformation applied. Because the capture is not automatic, a timer periodically calls `MagSetWindowSource()` to refresh the image.

**Why two modes?**
Windows 7 lacks `MagSetFullscreenTransform`, so window mode provides backward compatibility. Additionally, window mode allows true 1:1 panning without any zoom, which is ideal for subtle OLED protection.

### Instant Wake-Up via Raw Input

The screensaver does **not** poll for input with a timer. Instead, it registers for Raw Input (`RIDEV_INPUTSINK`) on a hidden message-only window. The very first mouse movement or key press delivers a `WM_INPUT` message, and the screensaver exits within milliseconds — no 100 ms polling delay, no missed events.

After the first event, the subscription is removed (`RIDEV_REMOVE`) to avoid flooding the message loop while the user is active.

---
## ⚠️ System Screensaver Limitation (Session Isolation) ⚠️

ScreenMag cannot be used as a traditional system screensaver (via desk.cpl -> Screen Saver Settings), even if you copy ScreenMagE.exe to C:\Windows\System32\.

### Why It Doesn't Work

When Windows launches a screensaver through the system settings panel, it runs the .scr executable in an **isolated session** (often Session 0 or a Secure Desktop context). This isolation is a security feature designed to prevent screensavers from interfering with the user's desktop or accessing sensitive data.

In this isolated environment:

- **No user windows are available**: The screensaver process cannot see or interact with the user's open applications, desktop, or taskbar.
- **Magnification API fails**: The MagSetWindowSource() and MagSetFullscreenTransform() functions require access to the active desktop's DWM (Desktop Window Manager) composition. In an isolated session, DWM is either unavailable or running in a different context, causing the magnifier to show a black screen or fail silently.
- **Raw Input is blocked**: The RegisterRawInputDevices() call with RIDEV_INPUTSINK may not receive events from the user's actual mouse/keyboard, as the isolated session has its own input stack.

### The Correct Usage

ScreenMag is designed to be launched **directly by the user** or via the built-in **Idle Monitor** (/m switch):

1. **Manual launch**: Run ScreenMagE.exe /s from a command prompt or shortcut. This starts the screensaver in the **current user session**, where it has full access to the desktop, DWM, and input devices.
2. **Idle Monitor**: Use ScreenMagE.exe /e to run the background monitor, which watches for user inactivity and launches the screensaver automatically when the idle threshold is reached. The monitor runs in the user session, so the screensaver it spawns also runs in the correct context.
3. **Auto-start on login**: Place a shortcut to ScreenMagE.exe /m in the shell:startup folder to ensure the monitor starts automatically when you log in.

### Summary

| Launch Method | Works? | Reason |
|---------------|--------|--------|
| ScreenMagE.exe /s (manual) | ✅ Yes | Runs in user session with full desktop access |
| ScreenMagE.exe /m (monitor) | ✅ Yes | Monitor runs in user session, spawns screensaver correctly |
| desk.cpl -> Screen Saver Settings | ❌ No | Windows launches in isolated session, no DWM/input access |
| Winlogon / Lock Screen | ❌ No | Secure Desktop isolation, same as above |

**Recommendation**: Use the Idle Monitor (/m) as your primary method. It provides the same "automatic after inactivity" behavior as a system screensaver, but without the session isolation limitations.

---
## 🪟 Windows 7 Limitations

ScreenMagE works on Windows 7, but with important caveats

### ✅ Supported

- Window-based panning mode (zoom = 1.0 or zoom > 1.0)
- All settings and GUI features
- Preview in the screensaver settings panel

### ⚠️ Requirements

- **Aero Theme must be enabled**: The magnifier control requires Desktop Window Manager (DWM) composition. If you use Windows 7 Basic or Classic theme, the magnifier will show a black screen
  - *Enable*: Right-click desktop -> Personalize -> Select any Aero theme

### ❌ Not Available

- Fullscreen magnification mode (`MagSetFullscreenTransform` doesn't exist in Win7)
- Hardware-accelerated fullscreen zoom

---

## 🔋 OLED & LCD Protection

### Why Use This Screensaver?

**OLED Displays:**

- Organic LEDs degrade unevenly when displaying static content
- Permanent "burn-in" occurs when the same pixels are lit for extended periods
- Even subtle static elements (taskbar, window borders, logos) cause visible ghosting over time

**LCD Displays:**

- Liquid crystals can develop "image retention" or "persistence"
- While usually temporary, prolonged static images can cause permanent damage, especially on IPS panels
- Especially problematic for IPS panels used in professional monitors

### How ScreenMag Helps

1. **Continuous Movement**: The 9-point pattern ensures no single area of the screen remains static for more than `IntervalMinutes`
2. **Subtle Zoom**: Even 1-2% zoom shifts pixel mapping, distributing wear across adjacent pixels
3. **Pure Panning Mode**: At `zoom = 1.0`, the screen shifts without distortion, ideal for users who don't want visual changes

### Best Practices
- Set interval to 1-2 minutes for maximum protection
- Use offset values of 50-100 pixels for noticeable but subtle movement
- Enable screensaver after 5-10 minutes of inactivity
- Combine with pixel-refresh features if your monitor supports them
---

## 🛠️ Building from Source 
### Requirements 
- **Compiler**: Microsoft Visual C++ (MSVC) 14.38.33130 or later 
-  **Windows SDK**: 10.0.22621.0 or later 
-  **Platform Toolset**: v143 (or v141_xp for Windows XP/7 compatibility) ### Build Command

### Build Command

    cl /utf-8 /W4 /analyze /DUNICODE /D_UNICODE /DNOMINMAX /D_WIN32_WINNT=0x0601 /EHsc /MT /Fe:ScreenMagE.exe main_all.cpp main_monitor.cpp main.cpp settings.cpp saver.cpp user32.lib gdi32.lib shell32.lib advapi32.lib /link  /SUBSYSTEM:WINDOWS,6.01 /manifest:embed /manifestinput:app.manifest

### Build Flags Explained

| Flag | Purpose |
|------|---------|
|`/W4`|Enable high warning level|
|`/analyze`|Enable Code Analysis (static analysis)|
|`/DUNICODE /D_UNICODE /utf-8`|Enable Unicode support|
|`/DNOMINMAX`|Prevent `windows.h` from defining `min`/`max` macros|
|`/D_WIN32_WINNT=0x0601`|Target Windows 7 (0x0601) for backward compatibility|
|`/EHsc`|Enable C++ exceptions|
|`/MT`|Statically link C runtime (no DLL dependencies)|
|`/SUBSYSTEM:WINDOWS,6.01`|Set PE subsystem to Windows GUI, version 6.01 (Win7)|

### Project Structure
| Файл | Описание | 
| :--- | :--- | 
| [`main_all.cpp`](main_all.cpp) | Unified entry point — routes to screensaver or monitor |
| [`main.cpp`](main.cpp) | Screensave entry point, argument parsing, settings dialog |
| [`main_monitor.cpp`](main_monitor.cpp) | Idle monitor: tray icon, Raw Input, smart launch conditions |
| [`saver.h`](saver.h) | ScreenSaver class declaration |
| [`saver.cpp`](saver.cpp) | Screensaver logic, timer handling, input detection | 
| [`settings.h`](settings.h) | Settings structure | 
| [`settings.cpp`](settings.cpp) | Registry read/write | 
| [`MagLoader.h`](MagLoader.h) | Dynamic Magnification API loader (Win7 compatibility) | 
| [`README.md`](README.md) | This file |

### No External Dependencies
The project uses only Windows system libraries:
- user32.lib - Window management
- gdi32.lib - Graphics device interface
- shell32.lib - Command line parsing
- advapi32.lib - Registry access
- PowrProf.lib — Power state queries (monitor only)
- magnification.dll - Loaded dynamically at runtime (not linked)
---

## 🖥️ Command Line Arguments

ScreenMagE supports standard Windows screensaver arguments:

| Argument | Description |
|----------|-------------|
| `/s` | Run screensaver in fullscreen mode |
| `/c` | Open settings dialog |
| `/p <HWND>` | Run preview in the specified window (used by Windows settings panel) |
| `/m [min] [sleepCheck] [quns]` | Run idle monitor (optional parameters: minutes, check display sleep, QUNS state) |
| *(none)* | Open settings dialog (default behavior) |

---

## 📝 License

This project is provided as-is for educational and personal use. Feel free to modify and distribute.

---

**Made with ❤️ for display longevity. Built with Qwen and Google**
