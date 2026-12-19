#include "Platform.h"

#if !defined(_WIN32)
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/extensions/Xrandr.h>
#include <X11/extensions/Xfixes.h>

#include <cstdio>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <cstring>

namespace {
struct SavedGeom { int x, y, w, h; bool valid = false; };
SavedGeom g_saved{};
bool g_fullscreen_state = false;
}

static Display* disp(const PlatformWindow& w) { return static_cast<Display*>(w.display); }
static Window win(const PlatformWindow& w) { return static_cast<Window>(w.window); }

void platformSetCursorVisible(const PlatformWindow& window, bool visible) {
    Display* d = disp(window);
    if (!d) return;
    if (visible) XFixesShowCursor(d, win(window));
    else XFixesHideCursor(d, win(window));
    XFlush(d);
}

void platformReleaseCursorClip(const PlatformWindow& window) {
    Display* d = disp(window);
    if (!d) return;
    XUngrabPointer(d, CurrentTime);
    XFlush(d);
}

bool platformWindowHasFocus(const PlatformWindow& window) {
    Display* d = disp(window);
    if (!d) return false;
    Window focused = None;
    int revert = 0;
    XGetInputFocus(d, &focused, &revert);
    return focused == win(window);
}

bool platformKeyHeld(const PlatformWindow& window, int virtualKey) {
    Display* d = disp(window);
    if (!d) return false;
    char keys[32];
    XQueryKeymap(d, keys);
    KeySym sym = NoSymbol;
    if (virtualKey >= 'A' && virtualKey <= 'Z') sym = virtualKey + (XK_a - 'A');
    else if (virtualKey >= 'a' && virtualKey <= 'z') sym = virtualKey;
    else if (virtualKey >= '0' && virtualKey <= '9') sym = virtualKey;
    else {
        switch (virtualKey) {
            case VK_SPACE: sym = XK_space; break;
            case VK_SHIFT: sym = XK_Shift_L; break;
            case VK_CONTROL: sym = XK_Control_L; break;
            case VK_MENU: sym = XK_Alt_L; break;
            default: break;
        }
    }
    bool held = false;
    if (sym != NoSymbol) {
        KeyCode kc = XKeysymToKeycode(d, sym);
        if (kc) held = (keys[kc / 8] & (1 << (kc % 8))) != 0;
    }
    if (!held && virtualKey >= 'A' && virtualKey <= 'Z') {
        KeyCode kc = XKeysymToKeycode(d, virtualKey);
        if (kc) held = (keys[kc / 8] & (1 << (kc % 8))) != 0;
    }
    return held;
}

void platformBeep(int freq, int durationMs) {
    if (freq <= 0 || durationMs <= 0) return;
    // Try to play a real tone at the requested frequency using aplay.
    FILE* p = popen("aplay -q -f S16_LE -r 44100 -c 1 2>/dev/null", "w");
    if (p) {
        const int sampleRate = 44100;
        const int numSamples = sampleRate * durationMs / 1000;
        std::vector<short> buf(numSamples);
        for (int i = 0; i < numSamples; ++i) {
            double t = static_cast<double>(i) / sampleRate;
            // Simple sine with a short fade-out to avoid clicks.
            double fade = 1.0 - static_cast<double>(i) / numSamples;
            buf[i] = static_cast<short>(32767.0 * 0.3 * fade *
                                        std::sin(2.0 * 3.141592653589793 * freq * t));
        }
        fwrite(buf.data(), sizeof(short), numSamples, p);
        if (pclose(p) == 0) return;
    }
    // Fallback: X bell (ignores frequency).
    Display* d = XOpenDisplay(nullptr);
    if (d) {
        XBell(d, 50);
        XFlush(d);
        XCloseDisplay(d);
    }
}

void platformSetFullscreen(const PlatformWindow& window, bool toFullscreen) {
    Display* d = disp(window);
    if (!d) return;
    if (toFullscreen == g_fullscreen_state) return;

    Atom net_wm_state = XInternAtom(d, "_NET_WM_STATE", False);
    Atom net_fullscreen = XInternAtom(d, "_NET_WM_STATE_FULLSCREEN", False);

    if (toFullscreen) {
        XWindowAttributes attrs{};
        XGetWindowAttributes(d, win(window), &attrs);
        g_saved.x = attrs.x; g_saved.y = attrs.y;
        g_saved.w = attrs.width; g_saved.h = attrs.height;
        g_saved.valid = true;

        XEvent xev{};
        xev.type = ClientMessage;
        xev.xclient.window = win(window);
        xev.xclient.message_type = net_wm_state;
        xev.xclient.format = 32;
        xev.xclient.data.l[0] = 1;
        xev.xclient.data.l[1] = net_fullscreen;
        xev.xclient.data.l[2] = 0;
        XSendEvent(d, DefaultRootWindow(d), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &xev);
    } else {
        XEvent xev{};
        xev.type = ClientMessage;
        xev.xclient.window = win(window);
        xev.xclient.message_type = net_wm_state;
        xev.xclient.format = 32;
        xev.xclient.data.l[0] = 0;
        xev.xclient.data.l[1] = net_fullscreen;
        xev.xclient.data.l[2] = 0;
        XSendEvent(d, DefaultRootWindow(d), False,
                   SubstructureRedirectMask | SubstructureNotifyMask, &xev);
        if (g_saved.valid) {
            XMoveResizeWindow(d, win(window), g_saved.x, g_saved.y, g_saved.w, g_saved.h);
        }
    }
    XFlush(d);
    g_fullscreen_state = toFullscreen;
}

#endif