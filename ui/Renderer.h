#pragma once

#include "Platform.h"

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

struct Color {
    float r = 1.0f;
    float g = 1.0f;
    float b = 1.0f;
    float a = 1.0f;

    Color() = default;
    Color(float r_, float g_, float b_, float a_ = 1.0f) : r(r_), g(g_), b(b_), a(a_) {}
    Color(unsigned char r_, unsigned char g_, unsigned char b_, unsigned char a_ = 255)
        : r(r_ / 255.0f), g(g_ / 255.0f), b(b_ / 255.0f), a(a_ / 255.0f) {}
    Color(int r_, int g_, int b_, int a_ = 255)
        : r(r_ / 255.0f), g(g_ / 255.0f), b(b_ / 255.0f), a(a_ / 255.0f) {}
};

enum class TextAlign { Left, Center, Right };

// Cross-platform rendering layer (Direct2D on Windows, Cairo on Linux).
class Renderer {
public:
    Renderer(const PlatformWindow& window, int width, int height);
    ~Renderer();

    Renderer(const Renderer&) = delete;
    Renderer& operator=(const Renderer&) = delete;

    void resize(int width, int height);
    void begin();
    void end();

    void clear(const Color& color);
    void fillRect(int x, int y, int w, int h, const Color& color);
    void fillRect(const Rect& rect, const Color& color);
    void drawRect(const Rect& rect, const Color& color, float thickness = 1.0f);
    void rect(int x, int y, int w, int h, const Color& color, int thickness = 1);
    void drawLine(float x1, float y1, float x2, float y2, const Color& color, float thickness = 1.0f);
    void line(float x1, float y1, float x2, float y2, const Color& color, float thickness = 1.0f);
    void drawCircle(float cx, float cy, float radius, const Color& color, float thickness = 1.0f, bool filled = false);
    void circle(float cx, float cy, float r, const Color& fill, const Color& outline, int outlineWidth = 0);

    // Modern layer: rounded rects, gradients, glow, alpha
    void polygon(const Point2F* points, int count, const Color& color);
    void fillRectA(int x, int y, int w, int h, const Color& color, float alpha);
    void roundRectA(int x, int y, int w, int h, int radius, const Color& color, float alpha);
    void roundRectGrad(int x, int y, int w, int h, int radius, const Color& a, const Color& b, bool horizontal, float alpha = 1.0f);
    void roundRectBorder(int x, int y, int w, int h, int radius, const Color& color, float alpha, float thickness = 1.0f);
    void glow(float cx, float cy, float r, const Color& color, float alpha);
    void circleA(float cx, float cy, float r, const Color& color, float alpha);
    void ringA(float cx, float cy, float r, const Color& color, float alpha, float width = 1.0f);
    void lineA(float x1, float y1, float x2, float y2, const Color& color, float alpha, float width = 1.0f);

    // Additional API matching original D2D renderer
    void panel(int x, int y, int w, int h, const Color& fill, const Color& border);
    void card(int x, int y, int w, int h, int radius, const Color& fill, const Color& border, bool shadow);
    void accentLine(int x, int y, int w, const Color& color, int thickness);
    void chip(int x, int y, int w, int h, const std::string& label,
              const Color& labelColor, const Color& fill, const Color& border);
    void bar(int x, int y, int w, int h, float fraction, const Color& color);
    void sphere(float cx, float cy, float r, const Color& color, bool highlighted = false);
    void target(float cx, float cy, float r, const Color& color, bool highlighted);
    void glass(int x, int y, int w, int h, int radius, const Color& tint,
               float fillAlpha, float borderAlpha, bool shadow);

    // Backdrop cache
    bool beginBackdrop(int key);
    void endBackdrop();

    // Text rendering
    void drawText(int x, int y, const std::string& value, const Color& color,
                  int size, bool bold, bool center, bool mono,
                  bool display, bool italic);
    void text(int x, int y, const std::string& value, const Color& color,
              int size, bool bold, bool center = false, bool display = false, bool italic = false);
    void textMono(int x, int y, const std::string& value, const Color& color,
                  int size, bool bold, bool center);
    void measureText(const char* text, const char* fontFamily, float fontSize,
                     bool bold, bool italic, float* outWidth, float* outHeight);

    // Crosshair
    void crosshair(float x, float y, const Color& color, int gap, int len, int thickness);

    // Images
    void drawImage(float x, float y, float w, float h, const void* pixels, int stride, int srcW, int srcH);
    void drawLogo(float x, float y, float size);
    void logo(int x, int y, int size);

    // Clipping & transform stack
    void pushClip(const Rect& rect);
    void popClip();
    void save();
    void restore();
    void translate(float dx, float dy);
    void scale(float sx, float sy);
    void rotate(float angle);

    int width() const;
    int height() const;
    float dpiScale() const;

    // Color helpers
    static Color shade(const Color& color, float factor);
    static Color mix(const Color& a, const Color& b, float t);

    // ring (int width)
    void ring(float cx, float cy, float r, const Color& color, int width = 1);

private:
    class Impl;
    std::unique_ptr<Impl> pImpl;
};