#include "Clipboard.h"

#include <X11/Xlib.h>
#include <X11/Xatom.h>

#include <algorithm>
#include <cstring>
#include <mutex>
#include <thread>
#include <chrono>

namespace {

// Global display connection for clipboard (opened on first use, closed at exit).
Display* g_display = nullptr;
Window g_window = 0;
std::mutex g_mutex;
bool g_initialized = false;

// Minimal hidden window to receive SelectionNotify events.
void ensureInit() {
    std::lock_guard<std::mutex> lock(g_mutex);
    if (g_initialized) return;

    g_display = XOpenDisplay(nullptr);
    if (!g_display) return;

    int screen = DefaultScreen(g_display);
    g_window = XCreateSimpleWindow(g_display, RootWindow(g_display, screen),
                                    0, 0, 1, 1, 0, 0, 0);
    XSelectInput(g_display, g_window, PropertyChangeMask);
    g_initialized = true;
}

// Wait for SelectionNotify or timeout (ms).
bool waitForEvent(Atom target, int timeoutMs = 2000) {
    if (!g_display) return false;
    XEvent event;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(timeoutMs);
    while (std::chrono::steady_clock::now() < deadline) {
        if (XPending(g_display)) {
            XNextEvent(g_display, &event);
            if (event.type == SelectionNotify &&
                event.xselection.selection == XA_PRIMARY &&
                event.xselection.target == target) {
                return true;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }
    return false;
}

} // namespace

bool copyToClipboard(const std::string& text) {
    ensureInit();
    if (!g_display) return false;

    std::lock_guard<std::mutex> lock(g_mutex);

    // Set both CLIPBOARD (Ctrl+V) and PRIMARY (middle-click) selections.
    Atom clipboard = XInternAtom(g_display, "CLIPBOARD", False);
    Atom utf8 = XInternAtom(g_display, "UTF8_STRING", False);
    Atom targets = XInternAtom(g_display, "TARGETS", False);
    Atom timestamp = XInternAtom(g_display, "TIMESTAMP", False);

    // Create a timestamp from current time.
    Time time = CurrentTime;

    // Claim ownership of both selections.
    XSetSelectionOwner(g_display, XA_PRIMARY, g_window, time);
    XSetSelectionOwner(g_display, clipboard, g_window, time);

    if (XGetSelectionOwner(g_display, XA_PRIMARY) != g_window &&
        XGetSelectionOwner(g_display, clipboard) != g_window) {
        return false;
    }

    // Store the text in a property on our window for retrieval.
    XChangeProperty(g_display, g_window, XA_PRIMARY, utf8, 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(text.c_str()), text.size());
    XChangeProperty(g_display, g_window, clipboard, utf8, 8, PropModeReplace,
                    reinterpret_cast<const unsigned char*>(text.c_str()), text.size());

    // Process events to handle SelectionRequest from other clients.
    XEvent event;
    auto deadline = std::chrono::steady_clock::now() + std::chrono::milliseconds(500);
    while (std::chrono::steady_clock::now() < deadline) {
        if (XPending(g_display)) {
            XNextEvent(g_display, &event);
            if (event.type == SelectionRequest) {
                XSelectionRequestEvent* req = &event.xselectionrequest;
                XSelectionEvent notify{};
                notify.type = SelectionNotify;
                notify.display = req->display;
                notify.requestor = req->requestor;
                notify.selection = req->selection;
                notify.target = req->target;
                notify.property = None;
                notify.time = req->time;

                if (req->target == targets) {
                    Atom supported[] = {utf8, XA_STRING, targets, timestamp};
                    XChangeProperty(g_display, req->requestor, req->property, XA_ATOM, 32,
                                    PropModeReplace, reinterpret_cast<unsigned char*>(supported), 4);
                    notify.property = req->property;
                } else if (req->target == utf8 || req->target == XA_STRING) {
                    XChangeProperty(g_display, req->requestor, req->property, req->target, 8,
                                    PropModeReplace, reinterpret_cast<const unsigned char*>(text.c_str()), text.size());
                    notify.property = req->property;
                } else if (req->target == timestamp) {
                    Time ts = time;
                    XChangeProperty(g_display, req->requestor, req->property, XA_INTEGER, 32,
                                    PropModeReplace, reinterpret_cast<unsigned char*>(&ts), 1);
                    notify.property = req->property;
                }

                XSendEvent(g_display, req->requestor, False, 0, reinterpret_cast<XEvent*>(&notify));
            }
        } else {
            std::this_thread::sleep_for(std::chrono::milliseconds(5));
        }
    }

    XFlush(g_display);
    return true;
}

std::string pasteFromClipboard() {
    ensureInit();
    if (!g_display) return "";

    std::lock_guard<std::mutex> lock(g_mutex);

    Atom clipboard = XInternAtom(g_display, "CLIPBOARD", False);
    Atom utf8 = XInternAtom(g_display, "UTF8_STRING", False);

    // Try CLIPBOARD first, then PRIMARY.
    Atom selections[2] = {clipboard, XA_PRIMARY};

    for (Atom sel : selections) {
        Window owner = XGetSelectionOwner(g_display, sel);
        if (owner == None) continue;

        XConvertSelection(g_display, sel, utf8, XA_PRIMARY, g_window, CurrentTime);

        if (!waitForEvent(utf8)) continue;

        Atom actualType;
        int actualFormat;
        unsigned long nItems, bytesAfter;
        unsigned char* data = nullptr;

        if (XGetWindowProperty(g_display, g_window, XA_PRIMARY, 0, (~0L), False,
                               AnyPropertyType, &actualType, &actualFormat, &nItems, &bytesAfter, &data) == Success) {
            if (data && nItems > 0) {
                std::string result(reinterpret_cast<char*>(data), nItems);
                XFree(data);
                return result;
            }
            if (data) XFree(data);
        }
    }
    return "";
}