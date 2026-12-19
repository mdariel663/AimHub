#include "App.h"
#include "Config.h"
#include "Platform.h"

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xatom.h>
#include <X11/keysym.h>
#include <X11/XKBlib.h>
#include <X11/extensions/XInput2.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <thread>
#include <vector>

namespace {

App* g_app = nullptr;
Display* g_display = nullptr;
Window g_window = 0;
int g_last_mouse_x = 0, g_last_mouse_y = 0;
bool g_has_last_mouse = false;
bool g_raw_input_available = false;
int g_xi2_opcode = -1;
int g_screen = 0;
Atom g_wm_delete_window = 0;
Atom g_wm_protocols = 0;

constexpr int kFpsLimitDefault = 240;

void handleXIMouseEvent(XIRawEvent* ev) {
    if (!ev || !g_app) return;
    double dx = 0, dy = 0;
    double* values = ev->raw_values;
    if (!values || !ev->valuators.mask) return;
    for (int i = 0; i < ev->valuators.mask_len * 8; ++i) {
        if (XIMaskIsSet(ev->valuators.mask, i)) {
            double val = *values++;
            if (i == 0) dx = val;      // Rel X
            else if (i == 1) dy = val; // Rel Y
        }
    }
    if (dx != 0 || dy != 0) {
        g_app->onMouseDelta(static_cast<int>(dx), static_cast<int>(dy));
    }
}

void handleXIEvent(XGenericEventCookie* cookie) {
    if (cookie->type != GenericEvent || cookie->extension != g_xi2_opcode) return;

    XIRawEvent* ev = reinterpret_cast<XIRawEvent*>(cookie->data);
    switch (cookie->evtype) {
        case XI_RawMotion: {
            handleXIMouseEvent(ev);
            break;
        }
        default:
            break;
    }
}

static int g_xi_error = 0;
static int xiErrorHandler(Display*, XErrorEvent*) { g_xi_error = 1; return 0; }

bool enableRawInput(Display* dpy, Window win) {
    XErrorHandler oldHandler = XSetErrorHandler(xiErrorHandler);
    g_xi_error = 0;
    int xi2_major = 2, xi2_minor = 1;
    if (XIQueryVersion(dpy, &xi2_major, &xi2_minor) == BadRequest) {
        XSetErrorHandler(oldHandler);
        return false;
    }

    int event, error;
    if (!XQueryExtension(dpy, "XInputExtension", &g_xi2_opcode, &event, &error)) {
        XSetErrorHandler(oldHandler);
        return false;
    }

    int ndev = 0;
    XIDeviceInfo* devs = XIQueryDevice(dpy, XIAllDevices, &ndev);

    int chosen = -1;
    if (devs) {
        for (int i = 0; i < ndev; ++i) {
            const char* nm = devs[i].name ? devs[i].name : "";
            bool isPointer = (devs[i].use == 1 || devs[i].use == 3) ||
                             strstr(nm, "Mouse") || strstr(nm, "Touchpad") || strstr(nm, "pointer");
            if (!isPointer) continue;
            g_xi_error = 0;
            XIEventMask mask;
            mask.deviceid = devs[i].deviceid;
            mask.mask_len = XIMaskLen(XI_LASTEVENT);
            mask.mask = static_cast<unsigned char*>(calloc(mask.mask_len, 1));
            if (!mask.mask) continue;
            XISetMask(mask.mask, XI_RawMotion);
            int status = XISelectEvents(dpy, DefaultRootWindow(dpy), &mask, 1);
            XSync(dpy, False);
            free(mask.mask);
            if (!g_xi_error && status == Success) { if (chosen < 0) chosen = devs[i].deviceid; }
        }
        XIFreeDeviceInfo(devs);
    }

    if (chosen < 0) {
        g_xi_error = 0;
        XIEventMask mask;
        mask.deviceid = XIAllDevices;
        mask.mask_len = XIMaskLen(XI_LASTEVENT);
        mask.mask = static_cast<unsigned char*>(calloc(mask.mask_len, 1));
        if (mask.mask) {
            XISetMask(mask.mask, XI_RawMotion);
            int status = XISelectEvents(dpy, DefaultRootWindow(dpy), &mask, 1);
            XSync(dpy, False);
            free(mask.mask);
            if (!g_xi_error && status == Success) chosen = XIAllDevices;
        }
    }

    XSetErrorHandler(oldHandler);
    if (g_xi_error) return false;
    return chosen >= 0;
}

void grabPointer(Display* dpy, Window win) {
    XGrabPointer(dpy, win, True,
                 ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                 GrabModeAsync, GrabModeAsync, None, None, CurrentTime);
}

void ungrabPointer(Display* dpy) {
    XUngrabPointer(dpy, CurrentTime);
}
KeySym xKeyToSym(KeyCode keycode) {
    return XkbKeycodeToKeysym(g_display, keycode, 0, 0);
}

bool isModifierPressed(unsigned int state, unsigned int mask) {
    return (state & mask) != 0;
}

void handleKeyPress(XKeyEvent* ev, bool down) {
    if (!g_app) return;

    KeySym sym = xKeyToSym(ev->keycode);
    bool ctrl = isModifierPressed(ev->state, ControlMask);
    bool alt = isModifierPressed(ev->state, Mod1Mask);
    bool shift = isModifierPressed(ev->state, ShiftMask);

    int vk = 0;
    switch (sym) {
        case XK_Escape: vk = 27; break; // VK_ESCAPE
        case XK_Return: vk = 13; break; // VK_RETURN
        case XK_space: vk = 32; break;  // VK_SPACE
        case XK_Shift_L: case XK_Shift_R: vk = 16; break; // VK_SHIFT
        case XK_Control_L: case XK_Control_R: vk = 17; break; // VK_CONTROL
        case XK_Alt_L: case XK_Alt_R: vk = 18; break; // VK_MENU
        case XK_Up: vk = 38; break; // VK_UP
        case XK_Down: vk = 40; break; // VK_DOWN
        case XK_Left: vk = 37; break; // VK_LEFT
        case XK_Right: vk = 39; break; // VK_RIGHT
        case XK_Page_Up: vk = 33; break; // VK_PRIOR
        case XK_Page_Down: vk = 34; break; // VK_NEXT
        case XK_BackSpace: vk = 8; break; // VK_BACK
        case XK_F11: vk = 122; break; // VK_F11
        case XK_plus: case XK_equal: vk = 187; break; // VK_OEM_PLUS
        case XK_minus: vk = 189; break; // VK_OEM_MINUS
        case XK_KP_Add: vk = 107; break; // VK_ADD
        case XK_KP_Subtract: vk = 109; break; // Not directly mapped
        default:
            if (sym >= XK_a && sym <= XK_z) vk = sym - XK_a + 'A';
            else if (sym >= XK_A && sym <= XK_Z) vk = sym;
            else if (sym >= XK_0 && sym <= XK_9) vk = sym;
            else if (sym >= XK_KP_0 && sym <= XK_KP_9) vk = sym - XK_KP_0 + '0';
            else return;
    }

    if (down) {
        g_app->onKeyDown(vk, ctrl, alt, shift);
    }
}

void handleFocusChange(XFocusChangeEvent* ev) {
    if (!g_app) return;
    if (ev->type == FocusOut) {
        g_app->onFocusLost();
    }
}

void handleConfigureNotify(XConfigureEvent* ev) {
    if (!g_app) return;
    if (ev->width > 0 && ev->height > 0) {
        g_app->resize(ev->width, ev->height);
    }
}

void handleClientMessage(XClientMessageEvent* ev) {
    if (ev->message_type == g_wm_protocols &&
        ev->data.l[0] == static_cast<long>(g_wm_delete_window)) {
        XDestroyWindow(g_display, g_window);
    }
}

} // namespace

int main(int argc, char** argv) {
    (void)argc; (void)argv;

    Config config;
    config.load("aimhub.ini");

    const bool fullscreen = config.getBool("fullscreen", false);
    int width = config.getInt("window_width", 1280);
    int height = config.getInt("window_height", 720);

    g_display = XOpenDisplay(nullptr);
    if (!g_display) {
        fprintf(stderr, "Cannot open X display\n");
        return 1;
    }

    g_screen = DefaultScreen(g_display);
    Window root = RootWindow(g_display, g_screen);

    // Window attributes
    XSetWindowAttributes attrs{};
    attrs.background_pixel = BlackPixel(g_display, g_screen);
    attrs.event_mask = ExposureMask | KeyPressMask | KeyReleaseMask |
                       ButtonPressMask | ButtonReleaseMask | PointerMotionMask |
                       StructureNotifyMask | FocusChangeMask | PropertyChangeMask;

    unsigned long valuemask = CWBackPixel | CWEventMask;

    g_window = XCreateWindow(g_display, root, 0, 0, width, height, 0,
                             CopyFromParent, InputOutput, CopyFromParent,
                             valuemask, &attrs);

    if (!g_window) {
        fprintf(stderr, "Cannot create window\n");
        XCloseDisplay(g_display);
        return 1;
    }

    // WM protocols
    g_wm_protocols = XInternAtom(g_display, "WM_PROTOCOLS", False);
    g_wm_delete_window = XInternAtom(g_display, "WM_DELETE_WINDOW", False);
    XSetWMProtocols(g_display, g_window, &g_wm_delete_window, 1);

    // Window title
    XStoreName(g_display, g_window, "aimhub - 3D Aim Warmup");

    // Class hint
    XClassHint classHint{};
    classHint.res_name = const_cast<char*>("aimhub");
    classHint.res_class = const_cast<char*>("AimHub");
    XSetClassHint(g_display, g_window, &classHint);

    // Try to set window icon from aimhub.ico (would need conversion, skip for now)

    // Enable raw input (XInput2)
    g_raw_input_available = enableRawInput(g_display, g_window);
    if (!g_raw_input_available) {
        fprintf(stderr, "Warning: XInput2 raw motion not available, falling back to relative motion\n");
    }

    // Map window
    XMapWindow(g_display, g_window);
    XFlush(g_display);

    // Wait for MapNotify
    XEvent event;
    do {
        XNextEvent(g_display, &event);
    } while (event.type != MapNotify);

    if (fullscreen) {
        PlatformWindow pwinFs{};
        pwinFs.display = g_display;
        pwinFs.window = g_window;
        platformSetFullscreen(pwinFs, true);
    } else {
        // Center window
        int screenW = DisplayWidth(g_display, g_screen);
        int screenH = DisplayHeight(g_display, g_screen);
        XMoveWindow(g_display, g_window, (screenW - width) / 2, (screenH - height) / 2);
    }

    // Grab pointer for relative motion when focused
    grabPointer(g_display, g_window);

    // Create App with platform window handle
    PlatformWindow pwin{};
    pwin.display = g_display;
    pwin.window = g_window;

    App app(pwin, width, height);
    g_app = &app;

    // Main loop
    using Clock = std::chrono::steady_clock;
    auto last = Clock::now();
    const int fpsLimit = config.getInt("fps_limit", kFpsLimitDefault);
    bool running = true;

    while (running) {
        // Process X events
        while (XPending(g_display)) {
            XNextEvent(g_display, &event);

            if (event.type == GenericEvent && event.xcookie.extension == g_xi2_opcode) {
                if (XGetEventData(g_display, &event.xcookie)) {
                    handleXIEvent(&event.xcookie);
                    XFreeEventData(g_display, &event.xcookie);
                }
                continue;
            }

            switch (event.type) {
                case KeyPress:
                    handleKeyPress(&event.xkey, true);
                    break;
                case KeyRelease:
                    handleKeyPress(&event.xkey, false);
                    break;
                case ButtonPress:
                    if (event.xbutton.button == Button1 && g_app) {
                        g_app->onLeftDown(event.xbutton.x, event.xbutton.y);
                    }
                    break;
                case ButtonRelease:
                    if (event.xbutton.button == Button1 && g_app) {
                        g_app->onLeftUp();
                    }
                    break;
                case MotionNotify: {
                    int x = event.xmotion.x;
                    int y = event.xmotion.y;
                    if (!g_raw_input_available && g_has_last_mouse && g_app) {
                        int dx = x - g_last_mouse_x;
                        int dy = y - g_last_mouse_y;
                        if (dx || dy) g_app->onMouseDelta(dx, dy);
                    }
                    g_last_mouse_x = x;
                    g_last_mouse_y = y;
                    g_has_last_mouse = true;
                    if (g_app) g_app->onMouseMove(x, y);
                    break;
                }
                case FocusOut:
                    handleFocusChange(&event.xfocus);
                    break;
                case ConfigureNotify:
                    handleConfigureNotify(&event.xconfigure);
                    break;
                case ClientMessage:
                    handleClientMessage(&event.xclient);
                    break;
                case DestroyNotify:
                    running = false;
                    break;
                default:
                    break;
            }
        }

        if (!running) break;

        // Skip expensive per-frame attribute queries; minimize check removed for performance.

        auto now = Clock::now();
        if (fpsLimit > 0) {
            auto frameDuration = std::chrono::microseconds(1'000'000 / fpsLimit);
            while (now - last < frameDuration) {
                auto left = frameDuration - (now - last);
                if (left >= std::chrono::milliseconds(2)) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                now = Clock::now();
            }
        }

        float dt = std::chrono::duration<float>(now - last).count();
        last = now;
        dt = std::min(dt, 0.05f);

        app.update(dt);
        app.draw();

        if (app.wantsExit()) {
            running = false;
        }
    }

    ungrabPointer(g_display);
    XDestroyWindow(g_display, g_window);
    XCloseDisplay(g_display);
    g_display = nullptr;
    g_app = nullptr;

    app.save();
    return 0;
}