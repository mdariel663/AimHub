#pragma once

// Platform abstraction layer for cross-platform window/renderer handle passing.
// Windows: HWND is passed as void* (cast from HWND)
// Linux:   Display* and Window (XID) are passed via PlatformWindow struct.

#include <cstddef>

#if defined(_WIN32)
#include <windows.h>
using NativeWindowHandle = HWND;
#else
using NativeWindowHandle = void*;
#endif

// Opaque window handle passed to Renderer constructor.
// On Windows: hwnd (cast to void*)
// On Linux:  pointer to PlatformWindow struct (owned by caller, must outlive Renderer)
struct PlatformWindow {
#if defined(_WIN32)
    HWND hwnd = nullptr;
#else
    void* display = nullptr;  // Display*
    unsigned long window = 0; // Window (XID)
#endif
};

// Platform-neutral point type (replaces D2D1_POINT_2F in public API)
struct Point2F {
    float x = 0.f;
    float y = 0.f;
};

// Platform-neutral rect type (replaces RECT in public API)
struct Rect {
    int left = 0;
    int top = 0;
    int right = 0;
    int bottom = 0;
};

inline Rect makeRect(int x, int y, int w, int h) {
    return Rect{x, y, x + w, y + h};
}

inline bool rectContains(const Rect& r, float x, float y) {
    return x >= r.left && x <= r.right && y >= r.top && y <= r.bottom;
}

// Virtual key constants (Win32 values). On Windows, windows.h already defines these.
#if !defined(_WIN32)
#define VK_ESCAPE 27
#define VK_RETURN 13
#define VK_SPACE 32
#define VK_SHIFT 16
#define VK_CONTROL 17
#define VK_MENU 18
#define VK_UP 38
#define VK_DOWN 40
#define VK_LEFT 37
#define VK_RIGHT 39
#define VK_PRIOR 33
#define VK_NEXT 34
#define VK_BACK 8
#define VK_F11 122
#define VK_OEM_PLUS 187
#define VK_ADD 107
#define VK_OEM_MINUS 189
#define VK_TAB 9
#endif

// Platform functions (implemented in PlatformWin.cpp / PlatformLinux.cpp)
void platformSetCursorVisible(const PlatformWindow& window, bool visible);
void platformReleaseCursorClip(const PlatformWindow& window);
bool platformWindowHasFocus(const PlatformWindow& window);
bool platformKeyHeld(const PlatformWindow& window, int virtualKey);
void platformBeep(int freq, int durationMs);
void platformSetFullscreen(const PlatformWindow& window, bool fullscreen);

