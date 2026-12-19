#include "Platform.h"

#if defined(_WIN32)
#include <windows.h>
#include <mmsystem.h>

void platformSetCursorVisible(const PlatformWindow& window, bool visible) {
    (void)window;
    ShowCursor(visible ? TRUE : FALSE);
}

void platformReleaseCursorClip(const PlatformWindow& window) {
    (void)window;
    ClipCursor(nullptr);
}

bool platformWindowHasFocus(const PlatformWindow& window) {
    return GetForegroundWindow() == window.hwnd;
}

bool platformKeyHeld(const PlatformWindow& window, int virtualKey) {
    (void)window;
    return (GetAsyncKeyState(virtualKey) & 0x8000) != 0;
}

void platformBeep(int freq, int durationMs) {
    Beep(static_cast<DWORD>(freq), static_cast<DWORD>(durationMs));
}

void platformSetFullscreen(const PlatformWindow& window, bool toFullscreen) {
    if (toFullscreen) {
        RECT saved{};
        GetWindowRect(window.hwnd, &saved);
        (void)saved;
        MONITORINFO monitorInfo{};
        monitorInfo.cbSize = sizeof(monitorInfo);
        GetMonitorInfo(MonitorFromWindow(window.hwnd, MONITOR_DEFAULTTONEAREST),
                       &monitorInfo);
        SetWindowLongPtr(window.hwnd, GWL_STYLE, WS_POPUP | WS_VISIBLE);
        SetWindowPos(window.hwnd, HWND_TOP, monitorInfo.rcMonitor.left,
                     monitorInfo.rcMonitor.top,
                     monitorInfo.rcMonitor.right - monitorInfo.rcMonitor.left,
                     monitorInfo.rcMonitor.bottom - monitorInfo.rcMonitor.top,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    } else {
        SetWindowLongPtr(window.hwnd, GWL_STYLE, WS_OVERLAPPEDWINDOW | WS_VISIBLE);
        SetWindowPos(window.hwnd, HWND_TOP, 100, 100, 1280, 720,
                     SWP_FRAMECHANGED | SWP_SHOWWINDOW);
    }
}

#endif