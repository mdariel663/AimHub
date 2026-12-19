#include "Renderer.h"
#include "Platform.h"

#include <cairo/cairo.h>
#include <cairo/cairo-xlib.h>
#include <cairo/cairo-ft.h>
#include <fontconfig/fontconfig.h>

#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/Xresource.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <unordered_map>
#include <vector>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace {

const char* findAsset(const char* filename);

std::once_flag g_fc_init_flag;
void initFontconfig() {
    FcInit();
    const char* fonts[] = { "Oxanium.ttf", "Rajdhani-Bold.ttf", "JetBrainsMono.ttf", nullptr };
    for (const char** f = fonts; *f; ++f) {
        const char* path = findAsset(*f);
        if (path) FcConfigAppFontAddFile(FcConfigGetCurrent(), reinterpret_cast<const FcChar8*>(path));
    }
}

struct FontFaceEntry {
    cairo_font_face_t* face = nullptr;
};

std::unordered_map<std::string, FontFaceEntry> g_font_faces;
std::mutex g_font_mutex;

const char* findAsset(const char* filename) {
    static char buf[512];
    const char* bases[] = { "assets/", "../assets/", "../../assets/",
        "/usr/share/aimhub/assets/", "/usr/local/share/aimhub/assets/", nullptr };
    for (const char** b = bases; *b; ++b) {
        snprintf(buf, sizeof(buf), "%s%s", *b, filename);
        FILE* f = fopen(buf, "rb");
        if (f) { fclose(f); return buf; }
    }
    return nullptr;
}

cairo_font_face_t* getFontFace(const char* family, int weight, bool italic) {
    std::call_once(g_fc_init_flag, initFontconfig);
    char key[256];
    snprintf(key, sizeof(key), "%s:%d:%d", family, weight, italic ? 1 : 0);
    std::lock_guard<std::mutex> lock(g_font_mutex);
    auto it = g_font_faces.find(key);
    if (it != g_font_faces.end() && it->second.face) return it->second.face;

    cairo_font_face_t* face = nullptr;
    // Try fontconfig match
    FcPattern* pattern = FcPatternCreate();
    FcPatternAddString(pattern, FC_FAMILY, reinterpret_cast<const FcChar8*>(family));
    FcPatternAddInteger(pattern, FC_WEIGHT, weight >= 600 ? FC_WEIGHT_BOLD : FC_WEIGHT_REGULAR);
    FcPatternAddInteger(pattern, FC_SLANT, italic ? FC_SLANT_ITALIC : FC_SLANT_ROMAN);
    FcConfigSubstitute(nullptr, pattern, FcMatchPattern);
    FcDefaultSubstitute(pattern);
    FcResult result;
    FcPattern* match = FcFontMatch(nullptr, pattern, &result);
    FcPatternDestroy(pattern);

    if (match) {
        face = cairo_ft_font_face_create_for_pattern(match);
        if (face && cairo_font_face_status(face) != CAIRO_STATUS_SUCCESS) {
            cairo_font_face_destroy(face);
            face = nullptr;
        }
        FcPatternDestroy(match);
    }

    if (!face) {
        cairo_font_slant_t slant = italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL;
        cairo_font_weight_t w = weight >= 600 ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL;
        const char* fallbacks[] = { family, "DejaVu Sans", "Noto Sans", "Liberation Sans", "sans-serif", nullptr };
        for (const char** ff = fallbacks; *ff && !face; ++ff) {
            face = cairo_toy_font_face_create(*ff, slant, w);
            if (cairo_font_face_status(face) != CAIRO_STATUS_SUCCESS) {
                cairo_font_face_destroy(face);
                face = nullptr;
            }
        }
    }

    FontFaceEntry entry; entry.face = face;
    g_font_faces[key] = entry;
    return face;
}

inline void setSourceColor(cairo_t* cr, const Color& c) {
    cairo_set_source_rgba(cr, c.r, c.g, c.b, c.a);
}

} // namespace

struct Renderer::Impl {
    Display* display = nullptr;
    Window window = 0;
    cairo_surface_t* surface = nullptr;   // Xlib surface
    cairo_t* xlib_cr = nullptr;
    cairo_surface_t* back_surface = nullptr;
    cairo_t* cr = nullptr;
    int width = 0;
    int height = 0;
    int dpi = 96;
    float scale = 1.0f;

    cairo_font_face_t* font_body = nullptr;
    cairo_font_face_t* font_display = nullptr;
    cairo_font_face_t* font_mono = nullptr;
    cairo_surface_t* logo_surface = nullptr;

    ~Impl() {
        if (cr) cairo_destroy(cr);
        if (back_surface) cairo_surface_destroy(back_surface);
        if (xlib_cr) cairo_destroy(xlib_cr);
        if (surface) cairo_surface_destroy(surface);
        if (logo_surface) cairo_surface_destroy(logo_surface);
        if (font_body) cairo_font_face_destroy(font_body);
        if (font_display) cairo_font_face_destroy(font_display);
        if (font_mono) cairo_font_face_destroy(font_mono);
    }
};

Renderer::Renderer(const PlatformWindow& window, int width, int height)
    : pImpl(std::make_unique<Impl>()) {
    pImpl->display = static_cast<Display*>(window.display);
    pImpl->window = window.window;
    pImpl->width = std::max(1, width);
    pImpl->height = std::max(1, height);

    char* xrm = XResourceManagerString(pImpl->display);
    if (xrm) {
        XrmDatabase db = XrmGetStringDatabase(xrm);
        if (db) {
            XrmValue value; char* type;
            if (XrmGetResource(db, "Xft.dpi", "Xft.Dpi", &type, &value) && type && strcmp(type, "String") == 0) {
                pImpl->dpi = atoi(value.addr);
            }
            XrmDestroyDatabase(db);
        }
    }
    pImpl->scale = pImpl->dpi / 96.0f;
    if (pImpl->scale < 0.5f) pImpl->scale = 1.0f;

    Visual* visual = DefaultVisual(pImpl->display, DefaultScreen(pImpl->display));
    pImpl->surface = cairo_xlib_surface_create(pImpl->display, pImpl->window, visual, pImpl->width, pImpl->height);
    cairo_xlib_surface_set_size(pImpl->surface, pImpl->width, pImpl->height);

    pImpl->xlib_cr = cairo_create(pImpl->surface);
    cairo_set_antialias(pImpl->xlib_cr, CAIRO_ANTIALIAS_BEST);

    pImpl->back_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, pImpl->width, pImpl->height);
    pImpl->cr = cairo_create(pImpl->back_surface);
    cairo_set_antialias(pImpl->cr, CAIRO_ANTIALIAS_BEST);

    pImpl->font_body = getFontFace("Rajdhani", 700, false);
    pImpl->font_display = getFontFace("Oxanium", 600, false);
    pImpl->font_mono = getFontFace("JetBrains Mono", 400, false);
    if (!pImpl->font_body) pImpl->font_body = getFontFace("sans-serif", 400, false);
    if (!pImpl->font_display) pImpl->font_display = pImpl->font_body;
    if (!pImpl->font_mono) pImpl->font_mono = pImpl->font_body;

    const char* logoPath = findAsset("aimhub_mark.raw");
    if (logoPath) {
        FILE* f = fopen(logoPath, "rb");
        if (f) {
            fseek(f, 0, SEEK_END);
            long size = ftell(f);
            fseek(f, 0, SEEK_SET);
            if (size == 128 * 128 * 4) {
                std::vector<unsigned char> data(size);
                fread(data.data(), 1, size, f);
                cairo_surface_t* tmp = cairo_image_surface_create_for_data(data.data(), CAIRO_FORMAT_ARGB32, 128, 128, 128 * 4);
                cairo_surface_t* managed = cairo_surface_create_similar(tmp, CAIRO_CONTENT_COLOR_ALPHA, 128, 128);
                cairo_t* crc = cairo_create(managed);
                cairo_set_source_surface(crc, tmp, 0, 0);
                cairo_paint(crc);
                cairo_destroy(crc);
                cairo_surface_destroy(tmp);
                pImpl->logo_surface = managed;
            }
            fclose(f);
        }
    }
}

Renderer::~Renderer() = default;

void Renderer::resize(int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    if (width == pImpl->width && height == pImpl->height) return;
    pImpl->width = width;
    pImpl->height = height;
    cairo_xlib_surface_set_size(pImpl->surface, width, height);
    if (pImpl->cr) { cairo_destroy(pImpl->cr); pImpl->cr = nullptr; }
    if (pImpl->back_surface) { cairo_surface_destroy(pImpl->back_surface); pImpl->back_surface = nullptr; }
    pImpl->back_surface = cairo_image_surface_create(CAIRO_FORMAT_ARGB32, width, height);
    pImpl->cr = cairo_create(pImpl->back_surface);
    cairo_set_antialias(pImpl->cr, CAIRO_ANTIALIAS_BEST);
}

void Renderer::begin() {
    cairo_save(pImpl->cr);
}

void Renderer::end() {
    cairo_restore(pImpl->cr);
    cairo_set_source_surface(pImpl->xlib_cr, pImpl->back_surface, 0, 0);
    cairo_paint(pImpl->xlib_cr);
    cairo_surface_flush(pImpl->surface);
}

void Renderer::clear(const Color& color) {
    setSourceColor(pImpl->cr, color);
    cairo_set_operator(pImpl->cr, CAIRO_OPERATOR_SOURCE);
    cairo_paint(pImpl->cr);
    cairo_set_operator(pImpl->cr, CAIRO_OPERATOR_OVER);
}

void Renderer::fillRect(int x, int y, int w, int h, const Color& color) {
    if (w <= 0 || h <= 0) return;
    setSourceColor(pImpl->cr, color);
    cairo_rectangle(pImpl->cr, x * pImpl->scale, y * pImpl->scale, w * pImpl->scale, h * pImpl->scale);
    cairo_fill(pImpl->cr);
}

void Renderer::fillRect(const Rect& rect, const Color& color) {
    fillRect(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, color);
}

void Renderer::drawRect(const Rect& rect, const Color& color, float thickness) {
    setSourceColor(pImpl->cr, color);
    cairo_set_line_width(pImpl->cr, thickness * pImpl->scale);
    cairo_rectangle(pImpl->cr, rect.left * pImpl->scale, rect.top * pImpl->scale,
                    (rect.right - rect.left) * pImpl->scale, (rect.bottom - rect.top) * pImpl->scale);
    cairo_stroke(pImpl->cr);
}

void Renderer::rect(int x, int y, int w, int h, const Color& color, int thickness) {
    const int t = std::max(1, thickness);
    fillRect(x, y, w, t, color);
    fillRect(x, y + h - t, w, t, color);
    fillRect(x, y, t, h, color);
    fillRect(x + w - t, y, t, h, color);
}

void Renderer::drawLine(float x1, float y1, float x2, float y2, const Color& color, float thickness) {
    line(x1, y1, x2, y2, color, thickness);
}

void Renderer::line(float x1, float y1, float x2, float y2, const Color& color, float thickness) {
    setSourceColor(pImpl->cr, color);
    cairo_set_line_width(pImpl->cr, thickness * pImpl->scale);
    cairo_set_line_cap(pImpl->cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(pImpl->cr, x1 * pImpl->scale, y1 * pImpl->scale);
    cairo_line_to(pImpl->cr, x2 * pImpl->scale, y2 * pImpl->scale);
    cairo_stroke(pImpl->cr);
}

void Renderer::drawCircle(float cx, float cy, float radius, const Color& color, float thickness, bool filled) {
    if (radius <= 0.f) return;
    if (filled) circleA(cx, cy, radius, color, 1.f);
    if (thickness > 0.f) ringA(cx, cy, radius, color, 1.f, thickness);
}

void Renderer::circle(float cx, float cy, float r, const Color& fill, const Color& outline, int outlineWidth) {
    if (r <= 0.f) return;
    circleA(cx, cy, r, fill, 1.f);
    if (outlineWidth > 0) ringA(cx, cy, r, outline, 1.f, float(outlineWidth));
}

void Renderer::polygon(const Point2F* points, int count, const Color& color) {
    if (count < 3) return;
    setSourceColor(pImpl->cr, color);
    cairo_move_to(pImpl->cr, points[0].x * pImpl->scale, points[0].y * pImpl->scale);
    for (int i = 1; i < count; ++i) {
        cairo_line_to(pImpl->cr, points[i].x * pImpl->scale, points[i].y * pImpl->scale);
    }
    cairo_close_path(pImpl->cr);
    cairo_fill(pImpl->cr);
}

void Renderer::fillRectA(int x, int y, int w, int h, const Color& color, float alpha) {
    if (w <= 0 || h <= 0) return;
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    cairo_rectangle(pImpl->cr, x * pImpl->scale, y * pImpl->scale, w * pImpl->scale, h * pImpl->scale);
    cairo_fill(pImpl->cr);
}

void Renderer::roundRectA(int x, int y, int w, int h, int radius, const Color& color, float alpha) {
    if (w <= 0 || h <= 0) return;
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    // rounded rect path
    const double xc = x * pImpl->scale, yc = y * pImpl->scale;
    const double wd = w * pImpl->scale, hd = h * pImpl->scale;
    const double rd = r * pImpl->scale;
    cairo_new_path(pImpl->cr);
    cairo_arc(pImpl->cr, xc + rd, yc + rd, rd, M_PI, 1.5 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + rd, rd, 1.5 * M_PI, 2 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + hd - rd, rd, 0, 0.5 * M_PI);
    cairo_arc(pImpl->cr, xc + rd, yc + hd - rd, rd, 0.5 * M_PI, M_PI);
    cairo_close_path(pImpl->cr);
    cairo_fill(pImpl->cr);
}

void Renderer::roundRectGrad(int x, int y, int w, int h, int radius, const Color& a, const Color& b, bool horizontal, float alpha) {
    if (w <= 0 || h <= 0 || alpha <= 0.f) return;
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    cairo_pattern_t* pat = horizontal
        ? cairo_pattern_create_linear(x * pImpl->scale, y * pImpl->scale, (x + w) * pImpl->scale, y * pImpl->scale)
        : cairo_pattern_create_linear(x * pImpl->scale, y * pImpl->scale, x * pImpl->scale, (y + h) * pImpl->scale);
    cairo_pattern_add_color_stop_rgba(pat, 0.0, a.r, a.g, a.b, a.a * alpha);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, b.r, b.g, b.b, b.a * alpha);
    cairo_set_source(pImpl->cr, pat);

    const double xc = x * pImpl->scale, yc = y * pImpl->scale;
    const double wd = w * pImpl->scale, hd = h * pImpl->scale;
    const double rd = r * pImpl->scale;
    cairo_new_path(pImpl->cr);
    cairo_arc(pImpl->cr, xc + rd, yc + rd, rd, M_PI, 1.5 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + rd, rd, 1.5 * M_PI, 2 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + hd - rd, rd, 0, 0.5 * M_PI);
    cairo_arc(pImpl->cr, xc + rd, yc + hd - rd, rd, 0.5 * M_PI, M_PI);
    cairo_close_path(pImpl->cr);
    cairo_fill(pImpl->cr);
    cairo_pattern_destroy(pat);
}

void Renderer::roundRectBorder(int x, int y, int w, int h, int radius, const Color& color, float alpha, float thickness) {
    if (w <= 1 || h <= 1) return;
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    cairo_set_line_width(pImpl->cr, thickness * pImpl->scale);
    const double xc = (x + 0.5f) * pImpl->scale, yc = (y + 0.5f) * pImpl->scale;
    const double wd = (w - 1) * pImpl->scale, hd = (h - 1) * pImpl->scale;
    const double rd = r * pImpl->scale;
    cairo_new_path(pImpl->cr);
    cairo_arc(pImpl->cr, xc + rd, yc + rd, rd, M_PI, 1.5 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + rd, rd, 1.5 * M_PI, 2 * M_PI);
    cairo_arc(pImpl->cr, xc + wd - rd, yc + hd - rd, rd, 0, 0.5 * M_PI);
    cairo_arc(pImpl->cr, xc + rd, yc + hd - rd, rd, 0.5 * M_PI, M_PI);
    cairo_close_path(pImpl->cr);
    cairo_stroke(pImpl->cr);
}

void Renderer::glow(float cx, float cy, float r, const Color& color, float alpha) {
    if (r < 2.f || alpha <= 0.f) return;
    const int step = static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 100.f + 0.5f);
    const float a = step / 100.f;
    cairo_pattern_t* pat = cairo_pattern_create_radial(cx * pImpl->scale, cy * pImpl->scale, 0,
        cx * pImpl->scale, cy * pImpl->scale, r * pImpl->scale);
    cairo_pattern_add_color_stop_rgba(pat, 0.0, color.r, color.g, color.b, color.a * a);
    cairo_pattern_add_color_stop_rgba(pat, 0.25, color.r, color.g, color.b, color.a * a * 0.55f);
    cairo_pattern_add_color_stop_rgba(pat, 0.55, color.r, color.g, color.b, color.a * a * 0.22f);
    cairo_pattern_add_color_stop_rgba(pat, 1.0, color.r, color.g, color.b, 0.0);
    cairo_set_source(pImpl->cr, pat);
    cairo_arc(pImpl->cr, cx * pImpl->scale, cy * pImpl->scale, r * pImpl->scale, 0, 2 * M_PI);
    cairo_fill(pImpl->cr);
    cairo_pattern_destroy(pat);
}

void Renderer::circleA(float cx, float cy, float r, const Color& color, float alpha) {
    if (r <= 0.f) return;
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    cairo_arc(pImpl->cr, cx * pImpl->scale, cy * pImpl->scale, r * pImpl->scale, 0, 2 * M_PI);
    cairo_fill(pImpl->cr);
}

void Renderer::ringA(float cx, float cy, float r, const Color& color, float alpha, float width) {
    if (r <= 0.f) return;
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    cairo_set_line_width(pImpl->cr, width * pImpl->scale);
    cairo_arc(pImpl->cr, cx * pImpl->scale, cy * pImpl->scale, r * pImpl->scale, 0, 2 * M_PI);
    cairo_stroke(pImpl->cr);
}

void Renderer::lineA(float x1, float y1, float x2, float y2, const Color& color, float alpha, float width) {
    cairo_set_source_rgba(pImpl->cr, color.r, color.g, color.b, color.a * alpha);
    cairo_set_line_width(pImpl->cr, width * pImpl->scale);
    cairo_set_line_cap(pImpl->cr, CAIRO_LINE_CAP_ROUND);
    cairo_move_to(pImpl->cr, x1 * pImpl->scale, y1 * pImpl->scale);
    cairo_line_to(pImpl->cr, x2 * pImpl->scale, y2 * pImpl->scale);
    cairo_stroke(pImpl->cr);
    if (width >= 2.f) {
        circleA(x1, y1, width * 0.5f, color, alpha);
        circleA(x2, y2, width * 0.5f, color, alpha);
    }
}

void Renderer::panel(int x, int y, int w, int h, const Color& fill, const Color& border) {
    fillRect(x, y, w, h, fill);
    rect(x, y, w, h, border, 1);
}

void Renderer::card(int x, int y, int w, int h, int radius, const Color& fill, const Color& border, bool shadow) {
    if (w <= 0 || h <= 0) return;
    if (shadow) {
        for (int i = 6; i >= 1; --i) {
            roundRectA(x - i + 1, y + 3 + i, w + (i - 1) * 2, h + 2, radius + i, Color{0, 0, 0}, 0.045f);
        }
    }
    roundRectGrad(x, y, w, h, radius, shade(fill, 1.22f), fill, false, 0.90f);
    roundRectBorder(x, y, w, h, radius, border, 0.95f, 1.f);
    if (w > radius * 2 + 6) {
        lineA(float(x + radius), float(y) + 0.5f, float(x + w - radius), float(y) + 0.5f, Color{1.f,1.f,1.f}, 0.07f, 1.f);
    }
}

void Renderer::accentLine(int x, int y, int w, const Color& color, int thickness) {
    fillRect(x, y, w, thickness, color);
}

void Renderer::chip(int x, int y, int w, int h, const std::string& label, const Color& labelColor, const Color& fill, const Color& border) {
    roundRectA(x, y, w, h, h / 2, fill, 1.f);
    roundRectBorder(x, y, w, h, h / 2, border, 1.f, 1.f);
    text(x + w / 2, y + (h > 30 ? 9 : 6), label, labelColor, h > 30 ? 13 : 12, true, true, false, false);
}

void Renderer::bar(int x, int y, int w, int h, float fraction, const Color& color) {
    const int r = h / 2;
    roundRectA(x, y, w, h, r, Color{1.f,1.f,1.f}, 0.08f);
    const int filled = static_cast<int>(std::clamp(fraction, 0.f, 1.f) * w);
    if (filled > 1) {
        roundRectGrad(x, y, std::max(filled, h), h, r, shade(color, 0.75f), mix(color, Color{1.f,1.f,1.f}, 0.25f), true, 1.f);
    }
}

void Renderer::sphere(float cx, float cy, float r, const Color& color, bool highlighted) {
    if (r < 1.f) return;
    glow(cx, cy, r * 2.1f, color, highlighted ? 0.55f : 0.38f);
    const Color lit = mix(color, Color{1.f,1.f,1.f}, highlighted ? 0.55f : 0.35f);
    // approximate radial gradient with concentric circles
    for (int i = (int)r; i >= 1; --i) {
        float t = 1.f - (float)i / r;
        Color c = mix(shade(color, 0.55f), lit, t);
        circleA(cx, cy, (float)i, c, 1.f);
    }
    ringA(cx, cy, r, mix(color, Color{1.f,1.f,1.f}, 0.45f), 0.9f, 1.5f);
    circleA(cx - r * 0.32f, cy - r * 0.36f, std::max(1.5f, r * 0.14f), Color{1.f,1.f,1.f}, 0.75f);
}

void Renderer::target(float cx, float cy, float r, const Color& color, bool highlighted) {
    glow(cx, cy, r * 2.2f, color, 0.35f);
    circle(cx, cy, r, highlighted ? mix(color, Color{1.f,1.f,1.f}, 0.6f) : color, Color{0.96f,0.96f,0.96f}, 2);
    circle(cx, cy, r * 0.55f, shade(color, 0.65f), shade(color, 0.4f), 1);
    circleA(cx, cy, r * 0.16f, Color{1.f,1.f,1.f}, 1.f);
}

void Renderer::glass(int x, int y, int w, int h, int radius, const Color& tint, float fillAlpha, float borderAlpha, bool shadow) {
    if (w <= 0 || h <= 0) return;
    if (shadow) {
        for (int i = 8; i >= 1; --i) {
            roundRectA(x - i + 2, y + 4 + i, w + (i - 2) * 2, h + 2, radius + i, Color{0,0,0}, 0.04f);
        }
    }
    roundRectGrad(x, y, w, h, radius, mix(tint, Color{1.f,1.f,1.f}, 0.10f), tint, false, fillAlpha);
    roundRectBorder(x, y, w, h, radius, Color{1.f,1.f,1.f}, borderAlpha, 1.f);
}

bool Renderer::beginBackdrop(int key) {
    (void)key;
    return false;
}

void Renderer::endBackdrop() {}

void Renderer::drawText(int x, int y, const std::string& value, const Color& color, int size, bool bold, bool center, bool mono, bool display, bool italic) {
    if (value.empty()) return;
    cairo_font_face_t* face = mono ? pImpl->font_mono : (display ? pImpl->font_display : pImpl->font_body);
    cairo_set_font_face(pImpl->cr, face);
    cairo_set_font_size(pImpl->cr, size * pImpl->scale);
    // toy fallback weight/slant
    if (cairo_font_face_get_type(face) == CAIRO_FONT_TYPE_TOY) {
        cairo_font_slant_t slant = italic ? CAIRO_FONT_SLANT_ITALIC : CAIRO_FONT_SLANT_NORMAL;
        cairo_font_weight_t wt = bold ? CAIRO_FONT_WEIGHT_BOLD : CAIRO_FONT_WEIGHT_NORMAL;
        const char* fam = cairo_toy_font_face_get_family(face);
        if (fam) cairo_select_font_face(pImpl->cr, fam, slant, wt);
    }
    setSourceColor(pImpl->cr, color);
    cairo_text_extents_t ext;
    cairo_text_extents(pImpl->cr, value.c_str(), &ext);
    double tx = x * pImpl->scale;
    double ty = y * pImpl->scale;
    if (center) tx -= ext.width / 2 + ext.x_bearing;
    ty -= ext.y_bearing;
    cairo_move_to(pImpl->cr, tx, ty);
    cairo_show_text(pImpl->cr, value.c_str());
}

void Renderer::text(int x, int y, const std::string& value, const Color& color, int size, bool bold, bool center, bool display, bool italic) {
    drawText(x, y, value, color, size, bold, center, false, display, italic);
}

void Renderer::textMono(int x, int y, const std::string& value, const Color& color, int size, bool bold, bool center) {
    drawText(x, y, value, color, size, bold, center, true, false, false);
}

void Renderer::measureText(const char* text, const char* fontFamily, float fontSize, bool bold, bool italic, float* outWidth, float* outHeight) {
    (void)bold; (void)italic;
    cairo_font_face_t* face = pImpl->font_body;
    if (fontFamily && strcmp(fontFamily, "mono") == 0) face = pImpl->font_mono;
    else if (fontFamily && strcmp(fontFamily, "display") == 0) face = pImpl->font_display;
    cairo_set_font_face(pImpl->cr, face);
    cairo_set_font_size(pImpl->cr, fontSize * pImpl->scale);
    cairo_text_extents_t ext;
    cairo_text_extents(pImpl->cr, text ? text : "", &ext);
    if (outWidth) *outWidth = ext.width / pImpl->scale;
    if (outHeight) *outHeight = ext.height / pImpl->scale;
}

void Renderer::crosshair(float x, float y, const Color& color, int gap, int len, int thickness) {
    const float px = std::round(x);
    const float py = std::round(y);
    const float t = static_cast<float>(std::max(1, thickness));
    lineA(px - gap - len, py, px - gap, py, color, 1.f, t);
    lineA(px + gap, py, px + gap + len, py, color, 1.f, t);
    lineA(px, py - gap - len, px, py - gap, color, 1.f, t);
    lineA(px, py + gap, px, py + gap + len, color, 1.f, t);
    circleA(px, py, 1.5f, color, 1.f);
}

void Renderer::drawImage(float x, float y, float w, float h, const void* pixels, int stride, int srcW, int srcH) {
    if (!pixels) return;
    cairo_surface_t* img = cairo_image_surface_create_for_data(
        const_cast<unsigned char*>(static_cast<const unsigned char*>(pixels)),
        CAIRO_FORMAT_ARGB32, srcW, srcH, stride);
    cairo_set_source_surface(pImpl->cr, img, x * pImpl->scale, y * pImpl->scale);
    cairo_pattern_set_filter(cairo_get_source(pImpl->cr), CAIRO_FILTER_BILINEAR);
    cairo_rectangle(pImpl->cr, x * pImpl->scale, y * pImpl->scale, w * pImpl->scale, h * pImpl->scale);
    cairo_fill(pImpl->cr);
    cairo_surface_destroy(img);
}

void Renderer::drawLogo(float x, float y, float size) {
    logo((int)x, (int)y, (int)size);
}

void Renderer::logo(int x, int y, int size) {
    if (!pImpl->logo_surface) return;
    cairo_save(pImpl->cr);
    cairo_translate(pImpl->cr, x * pImpl->scale, y * pImpl->scale);
    cairo_scale(pImpl->cr, size * pImpl->scale / 128.0, size * pImpl->scale / 128.0);
    cairo_set_source_surface(pImpl->cr, pImpl->logo_surface, 0, 0);
    cairo_pattern_set_filter(cairo_get_source(pImpl->cr), CAIRO_FILTER_BILINEAR);
    cairo_rectangle(pImpl->cr, 0, 0, 128, 128);
    cairo_fill(pImpl->cr);
    cairo_restore(pImpl->cr);
}

void Renderer::pushClip(const Rect& rect) {
    cairo_rectangle(pImpl->cr, rect.left * pImpl->scale, rect.top * pImpl->scale,
                    (rect.right - rect.left) * pImpl->scale, (rect.bottom - rect.top) * pImpl->scale);
    cairo_clip(pImpl->cr);
}

void Renderer::popClip() {
    cairo_reset_clip(pImpl->cr);
}

void Renderer::save() { cairo_save(pImpl->cr); }
void Renderer::restore() { cairo_restore(pImpl->cr); }
void Renderer::translate(float dx, float dy) { cairo_translate(pImpl->cr, dx * pImpl->scale, dy * pImpl->scale); }
void Renderer::scale(float sx, float sy) { cairo_scale(pImpl->cr, sx, sy); }
void Renderer::rotate(float angle) { cairo_rotate(pImpl->cr, angle); }

int Renderer::width() const { return pImpl->width; }
int Renderer::height() const { return pImpl->height; }
float Renderer::dpiScale() const { return pImpl->scale; }

Color Renderer::shade(const Color& color, float factor) {
    return Color{std::clamp(color.r * factor, 0.f, 1.f),
                 std::clamp(color.g * factor, 0.f, 1.f),
                 std::clamp(color.b * factor, 0.f, 1.f), color.a};
}

Color Renderer::mix(const Color& a, const Color& b, float t) {
    return Color{std::clamp(a.r * (1.f - t) + b.r * t, 0.f, 1.f),
                 std::clamp(a.g * (1.f - t) + b.g * t, 0.f, 1.f),
                 std::clamp(a.b * (1.f - t) + b.b * t, 0.f, 1.f),
                 std::clamp(a.a * (1.f - t) + b.a * t, 0.f, 1.f)};
}

void Renderer::ring(float cx, float cy, float r, const Color& color, int width) {
    ringA(cx, cy, r, color, 1.f, float(width));
}