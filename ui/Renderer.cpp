#include "Renderer.h"

#if defined(AIMHUB_WINDOWS)

#include <windows.h>
#include <d2d1.h>
#include <dwrite.h>
#include <wrl/client.h>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <string>
#include <vector>

// Windows implementation struct (Pimpl)
struct Renderer::Impl {
    HWND hwnd = nullptr;
    int width = 0;
    int height = 0;

    ID2D1Factory* factory = nullptr;
    ID2D1HwndRenderTarget* window_ = nullptr;
    ID2D1RenderTarget* rt_ = nullptr;
    ID2D1BitmapRenderTarget* cache_ = nullptr;
    ID2D1SolidColorBrush* solid_ = nullptr;
    ID2D1Bitmap* logo_ = nullptr;
    std::map<std::uint64_t, ID2D1RadialGradientBrush*> radials_;
    std::map<std::uint64_t, ID2D1LinearGradientBrush*> linears_;
    int cacheKey_ = -1;
    bool capturing_ = false;

    IDWriteFactory* dwrite = nullptr;
    IDWriteFontCollection* fontCollection = nullptr;
    IDWriteFontFileLoader* fileLoader = nullptr;
    IDWriteFontCollectionLoader* collectionLoader = nullptr;
    std::map<std::tuple<int, bool, bool, bool, bool, bool>, IDWriteTextFormat*> formats_;

    ~Impl() {
        for (auto& e : radials_) { if (e.second) e.second->Release(); }
        for (auto& e : linears_) { if (e.second) e.second->Release(); }
        if (logo_) logo_->Release();
        if (solid_) solid_->Release();
        if (cache_) cache_->Release();
        if (window_) window_->Release();
        if (dwrite) {
            if (collectionLoader_) { dwrite->UnregisterFontCollectionLoader(collectionLoader_); }
            if (fileLoader_) { dwrite->UnregisterFontFileLoader(fileLoader_); }
        }
        if (collectionLoader_) collectionLoader_->Release();
        if (fileLoader_) fileLoader_->Release();
        if (dwrite) dwrite->Release();
        if (factory) factory->Release();
    }
};

namespace {

template <class T>
void release(T*& p) {
    if (p) {
        p->Release();
        p = nullptr;
    }
}

D2D1_COLOR_F cf(const Color& c, float alpha = 1.f) {
    return D2D1::ColorF(c.r, c.g, c.b, std::clamp(alpha, 0.f, 1.f));
}

std::uint64_t rgb(const Color& c) {
    const auto to255 = [](float v) {
        return static_cast<unsigned char>(std::clamp(v * 255.f, 0.f, 255.f));
    };
    return (std::uint64_t(to255(c.r)) << 16) | (std::uint64_t(to255(c.g)) << 8) | to255(c.b);
}

std::wstring utf8ToWide(const std::string& value) {
    const int needed = MultiByteToWideChar(CP_UTF8, 0, value.c_str(),
                                           static_cast<int>(value.size()), nullptr, 0);
    std::wstring wide(static_cast<size_t>(std::max(0, needed)), L'\0');
    if (needed > 0) {
        MultiByteToWideChar(CP_UTF8, 0, value.c_str(),
                            static_cast<int>(value.size()), &wide[0], needed);
    }
    return wide;
}

// Embedded font resource loaders
template <class I>
class ComBase : public I {
public:
    virtual ~ComBase() = default;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID iid, void** out) override {
        if (iid == __uuidof(IUnknown) || iid == __uuidof(I)) {
            *out = static_cast<I*>(this);
            AddRef();
            return S_OK;
        }
        *out = nullptr;
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return InterlockedIncrement(&refs_); }
    ULONG STDMETHODCALLTYPE Release() override {
        const ULONG left = InterlockedDecrement(&refs_);
        if (left == 0) delete this;
        return left;
    }
private:
    LONG refs_ = 1;
};

class ResourceStream : public ComBase<IDWriteFontFileStream> {
public:
    ResourceStream(const BYTE* data, UINT64 size) : data_(data), size_(size) {}
    HRESULT STDMETHODCALLTYPE ReadFileFragment(const void** start, UINT64 offset,
                                                UINT64 length, void** context) override {
        *context = nullptr;
        if (offset > size_ || length > size_ - offset) { *start = nullptr; return E_FAIL; }
        *start = data_ + offset;
        return S_OK;
    }
    void STDMETHODCALLTYPE ReleaseFileFragment(void*) override {}
    HRESULT STDMETHODCALLTYPE GetFileSize(UINT64* size) override { *size = size_; return S_OK; }
    HRESULT STDMETHODCALLTYPE GetLastWriteTime(UINT64* time) override { *time = 0; return S_OK; }
private:
    const BYTE* data_;
    UINT64 size_;
};

class ResourceLoader : public ComBase<IDWriteFontFileLoader> {
public:
    HRESULT STDMETHODCALLTYPE CreateStreamFromKey(const void* key, UINT32 keySize,
                                                  IDWriteFontFileStream** out) override {
        *out = nullptr;
        if (keySize != sizeof(UINT32)) return E_INVALIDARG;
        const UINT32 id = *static_cast<const UINT32*>(key);
        HRSRC res = FindResource(nullptr, MAKEINTRESOURCE(id), RT_RCDATA);
        HGLOBAL mem = res ? LoadResource(nullptr, res) : nullptr;
        const void* data = mem ? LockResource(mem) : nullptr;
        if (!data) return E_FAIL;
        *out = new ResourceStream(static_cast<const BYTE*>(data), SizeofResource(nullptr, res));
        return S_OK;
    }
};

class FontEnumerator : public ComBase<IDWriteFontFileEnumerator> {
public:
    FontEnumerator(IDWriteFactory* factory, IDWriteFontFileLoader* loader)
        : factory_(factory), loader_(loader) {}
    ~FontEnumerator() override { release(file_); }
    HRESULT STDMETHODCALLTYPE MoveNext(BOOL* has) override {
        release(file_);
        *has = FALSE;
        if (next_ > 103) return S_OK;
        const UINT32 id = next_++;
        const HRESULT hr = factory_->CreateCustomFontFileReference(
            &id, sizeof(id), loader_, &file_);
        *has = SUCCEEDED(hr) ? TRUE : FALSE;
        return hr;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile** out) override {
        *out = file_;
        if (!file_) return E_FAIL;
        file_->AddRef();
        return S_OK;
    }
private:
    IDWriteFactory* factory_;
    IDWriteFontFileLoader* loader_;
    IDWriteFontFile* file_ = nullptr;
    UINT32 next_ = 101;
};

class CollectionLoader : public ComBase<IDWriteFontCollectionLoader> {
public:
    explicit CollectionLoader(IDWriteFontFileLoader* files) : files_(files) {}
    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(
        IDWriteFactory* factory, const void*, UINT32,
        IDWriteFontFileEnumerator** out) override {
        *out = new FontEnumerator(factory, files_);
        return S_OK;
    }
private:
    IDWriteFontFileLoader* files_;
};

}  // namespace

// --- Color helpers ---
Color Renderer::shade(const Color& color, float factor) {
    const auto ch = [factor](float v) { return std::clamp(v * factor, 0.f, 1.f); };
    return Color{ch(color.r), ch(color.g), ch(color.b), color.a};
}

Color Renderer::mix(const Color& a, const Color& b, float t) {
    const auto blend = [t](float x, float y) {
        return std::clamp(x * (1.f - t) + y * t, 0.f, 1.f);
    };
    return Color{blend(a.r, b.r), blend(a.g, b.g), blend(a.b, b.b), blend(a.a, b.a)};
}

// --- Construction / destruction ---
Renderer::Renderer(const PlatformWindow& window, int width, int height)
    : pImpl(std::make_unique<Impl>()) {
    pImpl->hwnd = window.hwnd;
    pImpl->width = std::max(1, width);
    pImpl->height = std::max(1, height);

    D2D1CreateFactory(D2D1_FACTORY_TYPE_SINGLE_THREADED, &pImpl->factory);
    // Load fonts
    DWriteCreateFactory(DWRITE_FACTORY_TYPE_SHARED, __uuidof(IDWriteFactory),
                        reinterpret_cast<IUnknown**>(&pImpl->dwrite));
    if (pImpl->dwrite) {
        pImpl->fileLoader = new ResourceLoader();
        pImpl->collectionLoader = new CollectionLoader(pImpl->fileLoader);
        pImpl->dwrite->RegisterFontFileLoader(pImpl->fileLoader);
        pImpl->dwrite->RegisterFontCollectionLoader(pImpl->collectionLoader);
        const UINT32 key = 1;
        pImpl->dwrite->CreateCustomFontCollection(pImpl->collectionLoader, &key, sizeof(key),
                                                  &pImpl->fontCollection);
    }
    // Create target
    if (pImpl->factory) {
        const auto props = D2D1::RenderTargetProperties(
            D2D1_RENDER_TARGET_TYPE_DEFAULT,
            D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_UNKNOWN), 96.f, 96.f);
        const auto hwndProps = D2D1::HwndRenderTargetProperties(
            pImpl->hwnd, D2D1::SizeU(pImpl->width, pImpl->height),
            D2D1_PRESENT_OPTIONS_IMMEDIATELY);
        if (SUCCEEDED(pImpl->factory->CreateHwndRenderTarget(props, hwndProps, &pImpl->window_))) {
            pImpl->rt_ = pImpl->window_;
            pImpl->rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
            pImpl->rt_->CreateSolidColorBrush(D2D1::ColorF(0.f, 0.f, 0.f), &pImpl->solid_);
        }
    }
}

Renderer::~Renderer() = default;

// --- Resize / frame ---
void Renderer::resize(int width, int height) {
    width = std::max(1, width);
    height = std::max(1, height);
    if (width == pImpl->width && height == pImpl->height) return;
    pImpl->width = width;
    pImpl->height = height;
    release(pImpl->cache_);
    pImpl->cacheKey_ = -1;
    if (pImpl->window_) {
        pImpl->window_->Resize(D2D1::SizeU(pImpl->width, pImpl->height));
    }
}

void Renderer::begin() {
    if (!pImpl->window_) {
        // Recreate target if lost
        if (pImpl->factory) {
            const auto props = D2D1::RenderTargetProperties(
                D2D1_RENDER_TARGET_TYPE_DEFAULT,
                D2D1::PixelFormat(DXGI_FORMAT_UNKNOWN, D2D1_ALPHA_MODE_UNKNOWN), 96.f, 96.f);
            const auto hwndProps = D2D1::HwndRenderTargetProperties(
                pImpl->hwnd, D2D1::SizeU(pImpl->width, pImpl->height),
                D2D1_PRESENT_OPTIONS_IMMEDIATELY);
            if (SUCCEEDED(pImpl->factory->CreateHwndRenderTarget(props, hwndProps, &pImpl->window_))) {
                pImpl->rt_ = pImpl->window_;
                pImpl->rt_->SetTextAntialiasMode(D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE);
                pImpl->rt_->CreateSolidColorBrush(D2D1::ColorF(0.f, 0.f, 0.f), &pImpl->solid_);
            }
        }
    }
    if (pImpl->window_) {
        if (pImpl->radials_.size() > 512) {
            for (auto& e : pImpl->radials_) release(e.second);
            pImpl->radials_.clear();
        }
        if (pImpl->linears_.size() > 512) {
            for (auto& e : pImpl->linears_) release(e.second);
            pImpl->linears_.clear();
        }
        pImpl->rt_ = pImpl->window_;
        pImpl->window_->BeginDraw();
    }
}

void Renderer::end() {
    if (pImpl->window_ && pImpl->window_->EndDraw() == D2DERR_RECREATE_TARGET) {
        // Driver reset: release and recreate next frame
        for (auto& e : pImpl->radials_) release(e.second);
        for (auto& e : pImpl->linears_) release(e.second);
        pImpl->radials_.clear();
        pImpl->linears_.clear();
        release(pImpl->logo_);
        release(pImpl->solid_);
        release(pImpl->cache_);
        release(pImpl->window_);
        pImpl->rt_ = nullptr;
        pImpl->cacheKey_ = -1;
        pImpl->capturing_ = false;
    }
}

// --- Drawing primitives ---
void Renderer::clear(const Color& color) {
    if (pImpl->rt_) {
        pImpl->rt_->Clear(cf(color));
    }
}

void Renderer::fillRect(const Rect& rect, const Color& color) {
    fillRectA(rect.left, rect.top, rect.right - rect.left, rect.bottom - rect.top, color, 1.f);
}

void Renderer::drawRect(const Rect& rect, const Color& color, float thickness) {
    const int t = static_cast<int>(std::max(1.f, thickness));
    fillRectA(rect.left, rect.top, rect.right - rect.left, t, color, 1.f);
    fillRectA(rect.left, rect.bottom - t, rect.right - rect.left, t, color, 1.f);
    fillRectA(rect.left, rect.top, t, rect.bottom - rect.top, color, 1.f);
    fillRectA(rect.right - t, rect.top, t, rect.bottom - rect.top, color, 1.f);
}

void Renderer::drawLine(float x1, float y1, float x2, float y2, const Color& color, float thickness) {
    lineA(x1, y1, x2, y2, color, 1.f, thickness);
}

void Renderer::drawCircle(float cx, float cy, float radius, const Color& color,
                          float thickness, bool filled) {
    if (radius <= 0.f) return;
    if (filled) circleA(cx, cy, radius, color, 1.f);
    if (thickness > 0.f) ringA(cx, cy, radius, color, 1.f, thickness);
}

void Renderer::lineA(float x1, float y1, float x2, float y2, const Color& color,
                     float alpha, float width) {
    if (!pImpl->rt_) return;
    pImpl->rt_->DrawLine(D2D1::Point2F(x1, y1), D2D1::Point2F(x2, y2),
                         pImpl->solid_, width);
    pImpl->solid_->SetColor(cf(color, alpha));
    if (width >= 2.f) {
        circleA(x1, y1, width * 0.5f, color, alpha);
        circleA(x2, y2, width * 0.5f, color, alpha);
    }
}

void Renderer::polygon(const Point2F* points, int count, const Color& color) {
    if (!pImpl->rt_ || count < 3 || !pImpl->factory) return;
    ID2D1PathGeometry* path = nullptr;
    if (FAILED(pImpl->factory->CreatePathGeometry(&path))) return;
    ID2D1GeometrySink* sink = nullptr;
    std::vector<D2D1_POINT_2F> d2dPoints(count);
    for (int i = 0; i < count; ++i) {
        d2dPoints[i] = D2D1::Point2F(points[i].x, points[i].y);
    }
    pImpl->solid_->SetColor(cf(color));
    if (SUCCEEDED(path->Open(&sink))) {
        sink->BeginFigure(d2dPoints[0], D2D1_FIGURE_BEGIN_FILLED);
        sink->AddLines(d2dPoints.data() + 1, static_cast<UINT32>(count - 1));
        sink->EndFigure(D2D1_FIGURE_END_CLOSED);
        sink->Close();
        sink->Release();
        pImpl->rt_->FillGeometry(path, pImpl->solid_);
    }
    path->Release();
}

void Renderer::circleA(float cx, float cy, float r, const Color& color, float alpha) {
    if (!pImpl->rt_ || r <= 0.f) return;
    pImpl->solid_->SetColor(cf(color, alpha));
    pImpl->rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), pImpl->solid_);
}

void Renderer::ringA(float cx, float cy, float r, const Color& color, float alpha,
                     float width) {
    if (!pImpl->rt_ || r <= 0.f) return;
    pImpl->solid_->SetColor(cf(color, alpha));
    pImpl->rt_->DrawEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r),
                            pImpl->solid_, width);
}

void Renderer::glow(float cx, float cy, float r, const Color& color, float alpha) {
    if (!pImpl->rt_ || r < 2.f || alpha <= 0.f) return;
    const int step = static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 100.f + 0.5f);
    const float a = step / 100.f;
    const D2D1_GRADIENT_STOP stops[4] = {
        {0.f, cf(color, a)},
        {0.25f, cf(color, a * 0.55f)},
        {0.55f, cf(color, a * 0.22f)},
        {1.f, cf(color, 0.f)}
    };
    const std::uint64_t key = (2ull << 60) | (rgb(color) << 8) | step;
    auto it = pImpl->radials_.find(key);
    if (it == pImpl->radials_.end()) {
        ID2D1GradientStopCollection* collection = nullptr;
        ID2D1RadialGradientBrush* brush = nullptr;
        if (SUCCEEDED(pImpl->window_->CreateGradientStopCollection(stops, 4, &collection))) {
            pImpl->window_->CreateRadialGradientBrush(
                D2D1::RadialGradientBrushProperties(D2D1::Point2F(), D2D1::Point2F(), 1.f, 1.f),
                collection, &brush);
            collection->Release();
        }
        it = pImpl->radials_.emplace(key, brush).first;
    }
    if (it->second) {
        it->second->SetCenter(D2D1::Point2F(cx, cy));
        it->second->SetGradientOriginOffset(D2D1::Point2F(0.f, 0.f));
        it->second->SetRadiusX(r);
        it->second->SetRadiusY(r);
        pImpl->rt_->FillEllipse(D2D1::Ellipse(D2D1::Point2F(cx, cy), r, r), it->second);
    }
}

void Renderer::roundRectA(int x, int y, int w, int h, int radius, const Color& color,
                          float alpha) {
    if (!pImpl->rt_ || w <= 0 || h <= 0) return;
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    pImpl->solid_->SetColor(cf(color, alpha));
    const auto area = D2D1::RectF(float(x), float(y), float(x + w), float(y + h));
    if (r < 0.5f) {
        pImpl->rt_->FillRectangle(area, pImpl->solid_);
    } else {
        pImpl->rt_->FillRoundedRectangle(D2D1::RoundedRect(area, r, r), pImpl->solid_);
    }
}

void Renderer::roundRectGrad(int x, int y, int w, int h, int radius, const Color& a,
                             const Color& b, bool horizontal, float alpha) {
    if (!pImpl->rt_ || w <= 0 || h <= 0 || alpha <= 0.f) return;
    const int step = static_cast<int>(std::clamp(alpha, 0.f, 1.f) * 100.f + 0.5f);
    const std::uint64_t key = (rgb(a) << 32) | (rgb(b) << 8) | step;
    auto it = pImpl->linears_.find(key);
    if (it == pImpl->linears_.end()) {
        const D2D1_GRADIENT_STOP stops[2] = {
            {0.f, cf(a, step / 100.f)},
            {1.f, cf(b, step / 100.f)}
        };
        ID2D1GradientStopCollection* collection = nullptr;
        ID2D1LinearGradientBrush* brush = nullptr;
        if (SUCCEEDED(pImpl->window_->CreateGradientStopCollection(stops, 2, &collection))) {
            pImpl->window_->CreateLinearGradientBrush(
                D2D1::LinearGradientBrushProperties(D2D1::Point2F(), D2D1::Point2F()),
                collection, &brush);
            collection->Release();
        }
        it = pImpl->linears_.emplace(key, brush).first;
    }
    if (!it->second) return;
    it->second->SetStartPoint(D2D1::Point2F(float(x), float(y)));
    it->second->SetEndPoint(D2D1::Point2F(float(horizontal ? x + w : x),
                                           float(horizontal ? y : y + h)));
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    const auto area = D2D1::RectF(float(x), float(y), float(x + w), float(y + h));
    if (r < 0.5f) {
        pImpl->rt_->FillRectangle(area, it->second);
    } else {
        pImpl->rt_->FillRoundedRectangle(D2D1::RoundedRect(area, r, r), it->second);
    }
}

void Renderer::roundRectBorder(int x, int y, int w, int h, int radius, const Color& color,
                               float alpha, float thickness) {
    if (!pImpl->rt_ || w <= 1 || h <= 1) return;
    const float r = std::max(0.f, std::min(float(radius), std::min(w, h) * 0.5f));
    pImpl->solid_->SetColor(cf(color, alpha));
    pImpl->rt_->DrawRoundedRectangle(
        D2D1::RoundedRect(D2D1::RectF(x + 0.5f, y + 0.5f, x + w - 0.5f, y + h - 0.5f), r, r),
        pImpl->solid_, thickness);
}

void Renderer::glass(int x, int y, int w, int h, int radius, const Color& tint,
                     float fillAlpha, float borderAlpha, bool shadow) {
    if (w <= 0 || h <= 0) return;
    if (shadow) {
        for (int i = 8; i >= 1; --i) {
            roundRectA(x - i + 2, y + 4 + i, w + (i - 2) * 2, h + 2,
                       radius + i, Color{0, 0, 0}, 0.04f);
        }
    }
    roundRectGrad(x, y, w, h, radius, mix(tint, Color{1.f, 1.f, 1.f}, 0.10f),
                  tint, false, fillAlpha);
    roundRectBorder(x, y, w, h, radius, Color{1.f, 1.f, 1.f}, borderAlpha, 1.f);
}

// --- Text ---
void Renderer::drawText(const char* text, float x, float y, const Color& color,
                       const char* fontFamily, float fontSize, bool bold, bool italic,
                       TextAlign align) {
    if (!pImpl->rt_ || !text || *text == '\0') return;
    const bool mono = fontFamily && std::strcmp(fontFamily, "mono") == 0;
    const bool display = fontFamily && std::strcmp(fontFamily, "display") == 0;
    const bool center = (align == TextAlign::Center);

    const auto key = std::make_tuple(static_cast<int>(fontSize), bold, mono, display, italic, center);
    auto it = pImpl->formats_.find(key);
    if (it == pImpl->formats_.end()) {
        const wchar_t* face = display ? L"Oxanium" : (mono ? L"JetBrains Mono" : L"Rajdhani");
        IDWriteTextFormat* format = nullptr;
        if (pImpl->dwrite) {
            pImpl->dwrite->CreateTextFormat(
                face, pImpl->fontCollection,
                bold ? DWRITE_FONT_WEIGHT_BOLD : DWRITE_FONT_WEIGHT_NORMAL,
                italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL,
                DWRITE_FONT_STRETCH_NORMAL,
                static_cast<float>(std::max(1, static_cast<int>(fontSize))), L"tr-TR", &format);
        }
        if (format) {
            format->SetWordWrapping(DWRITE_WORD_WRAPPING_NO_WRAP);
            format->SetTextAlignment(center ? DWRITE_TEXT_ALIGNMENT_CENTER
                                            : DWRITE_TEXT_ALIGNMENT_LEADING);
        }
        it = pImpl->formats_.emplace(key, format).first;
    }
    IDWriteTextFormat* format = it->second;
    if (!format) return;

    const std::wstring wide = utf8ToWide(text);
    const float left = center ? x - 2000.f : x;
    pImpl->solid_->SetColor(cf(color));
    pImpl->rt_->DrawText(wide.c_str(), static_cast<UINT32>(wide.size()), format,
                         D2D1::RectF(left, y, left + 4000.f, y + fontSize * 3.f),
                         pImpl->solid_);
}

void Renderer::measureText(const char* text, const char* fontFamily, float fontSize,
                           bool bold, bool italic, float* outWidth, float* outHeight) {
    if (!text) {
        if (outWidth) *outWidth = 0.f;
        if (outHeight) *outHeight = 0.f;
        return;
    }
    // Approximate measurement using D2D font format
    const bool mono = fontFamily && std::strcmp(fontFamily, "mono") == 0;
    const bool display = fontFamily && std::strcmp(fontFamily, "display") == 0;
    const auto key = std::make_tuple(static_cast<int>(fontSize), bold, mono, display, italic, false);
    auto it = pImpl->formats_.find(key);
    IDWriteTextFormat* format = it != pImpl->formats_.end() ? it->second : nullptr;
    if (!format) {
        // Fallback estimates
        const char* face = display ? "Oxanium" : (mono ? "JetBrains Mono" : "Rajdhani");
        const float charWidth = (mono ? fontSize * 0.6f : fontSize * 0.5f);
        if (outWidth) *outWidth = std::strlen(text) * charWidth;
        if (outHeight) *outHeight = fontSize * 1.2f;
        return;
    }
    const std::wstring wide = utf8ToWide(text);
    std::uint32_t len = static_cast<std::uint32_t>(wide.size());
    RECT rect{};
    format->GetMeasuredWidth(wide.c_str(), len, &rect);
    if (outWidth) *outWidth = static_cast<float>(rect.right - rect.left);
    if (outHeight) *outHeight = fontSize * 1.2f;
}

// --- Images ---
void Renderer::drawImage(float x, float y, float w, float h, const void* pixels,
                         int stride, int srcW, int srcH) {
    if (!pImpl->rt_ || !pixels) return;
    ID2D1Bitmap* bitmap = nullptr;
    pImpl->window_->CreateBitmap(
        D2D1::SizeU(srcW, srcH), pixels, stride,
        D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                  D2D1_ALPHA_MODE_PREMULTIPLIED)),
        &bitmap);
    if (bitmap) {
        pImpl->rt_->DrawBitmap(bitmap, D2D1::RectF(x, y, x + w, y + h));
        bitmap->Release();
    }
}

void Renderer::drawLogo(float x, float y, float size) {
    if (!pImpl->rt_) return;
    if (!pImpl->logo_) {
        HRSRC resource = FindResource(nullptr, MAKEINTRESOURCE(104), RT_RCDATA);
        HGLOBAL memory = resource ? LoadResource(nullptr, resource) : nullptr;
        const void* data = memory ? LockResource(memory) : nullptr;
        if (!data || SizeofResource(nullptr, resource) < 128u * 128u * 4u) return;
        pImpl->window_->CreateBitmap(
            D2D1::SizeU(128, 128), data, 128 * 4,
            D2D1::BitmapProperties(D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM,
                                                      D2D1_ALPHA_MODE_PREMULTIPLIED)),
            &pImpl->logo_);
    }
    if (pImpl->logo_) {
        pImpl->rt_->DrawBitmap(pImpl->logo_, D2D1::RectF(x, y, x + size, y + size));
    }
}

// --- Clip / Transform ---
void Renderer::pushClip(const Rect& rect) {
    if (pImpl->rt_) {
        D2D1_RECT_F clipRect;
        clipRect.left = rect.left;
        clipRect.top = rect.top;
        clipRect.right = rect.right;
        clipRect.bottom = rect.bottom;
        pImpl->rt_->PushAxisAlignedClip(clipRect);
    }
}

void Renderer::popClip() {
    if (pImpl->rt_) {
        pImpl->rt_->PopAxisAlignedClip();
    }
}

void Renderer::save() {}
void Renderer::restore() {}
void Renderer::translate(float dx, float dy) {}
void Renderer::scale(float sx, float sy) {}
void Renderer::rotate(float angle) {}

int Renderer::width() const { return pImpl->width; }
int Renderer::height() const { return pImpl->height; }
float Renderer::dpiScale() const { return 1.0f; }

// --- Backdrop cache ---
bool Renderer::beginBackdrop(int key) {
    if (!pImpl->window_ || pImpl->capturing_) return false;
    if (pImpl->cache_ && pImpl->cacheKey_ == key) {
        ID2D1Bitmap* bitmap = nullptr;
        if (SUCCEEDED(pImpl->cache_->GetBitmap(&bitmap))) {
            pImpl->rt_->DrawBitmap(bitmap);
            bitmap->Release();
        }
        return true;
    }
    release(pImpl->cache_);
    if (FAILED(pImpl->window_->CreateCompatibleRenderTarget(&pImpl->cache_))) {
        return false;
    }
    pImpl->cacheKey_ = key;
    pImpl->cache_->BeginDraw();
    pImpl->rt_ = pImpl->cache_;
    pImpl->capturing_ = true;
    return false;
}

void Renderer::endBackdrop() {
    if (!pImpl->capturing_) return;
    pImpl->cache_->EndDraw();
    pImpl->rt_ = pImpl->window_;
    pImpl->capturing_ = false;
    ID2D1Bitmap* bitmap = nullptr;
    if (SUCCEEDED(pImpl->cache_->GetBitmap(&bitmap))) {
        pImpl->rt_->DrawBitmap(bitmap);
        bitmap->Release();
    }
}

void Renderer::fillRect(int x, int y, int w, int h, const Color& color) {
    fillRectA(x, y, w, h, color, 1.f);
}

void Renderer::fillRectA(int x, int y, int w, int h, const Color& color, float alpha) {
    if (!pImpl->rt_ || w <= 0 || h <= 0) return;
    pImpl->solid_->SetColor(cf(color, alpha));
    pImpl->rt_->FillRectangle(D2D1::RectF((float)x, (float)y, (float)(x + w), (float)(y + h)), pImpl->solid_);
}

void Renderer::rect(int x, int y, int w, int h, const Color& color, int thickness) {
    const int t = std::max(1, thickness);
    fillRect(x, y, w, t, color);
    fillRect(x, y + h - t, w, t, color);
    fillRect(x, y, t, h, color);
    fillRect(x + w - t, y, t, h, color);
}

void Renderer::line(float x1, float y1, float x2, float y2, const Color& color, float thickness) {
    lineA(x1, y1, x2, y2, color, 1.f, thickness);
}

void Renderer::circle(float cx, float cy, float r, const Color& fill, const Color& outline, int outlineWidth) {
    if (r <= 0.f) return;
    circleA(cx, cy, r, fill, 1.f);
    if (outlineWidth > 0) ringA(cx, cy, r, outline, 1.f, (float)outlineWidth);
}

void Renderer::ring(float cx, float cy, float r, const Color& color, int width) {
    ringA(cx, cy, r, color, 1.f, (float)width);
}

void Renderer::crosshair(float x, float y, const Color& color, int gap, int len, int thickness) {
    const float px = std::round(x);
    const float py = std::round(y);
    const float t = (float)std::max(1, thickness);
    lineA(px - gap - len, py, px - gap, py, color, 1.f, t);
    lineA(px + gap, py, px + gap + len, py, color, 1.f, t);
    lineA(px, py - gap - len, px, py - gap, color, 1.f, t);
    lineA(px, py + gap, px, py + gap + len, color, 1.f, t);
    circleA(px, py, 1.5f, color, 1.f);
}

void Renderer::text(int x, int y, const std::string& value, const Color& color, int size, bool bold, bool center, bool display, bool italic) {
    const char* family = display ? "display" : nullptr;
    TextAlign align = center ? TextAlign::Center : TextAlign::Left;
    drawText(value.c_str(), (float)x, (float)y, color, family, (float)size, bold, italic, align);
}

void Renderer::textMono(int x, int y, const std::string& value, const Color& color, int size, bool bold, bool center) {
    TextAlign align = center ? TextAlign::Center : TextAlign::Left;
    drawText(value.c_str(), (float)x, (float)y, color, "mono", (float)size, bold, false, align);
}

void Renderer::logo(int x, int y, int size) {
    drawLogo((float)x, (float)y, (float)size);
}

void Renderer::sphere(float cx, float cy, float r, const Color& color, bool highlighted) {
    if (r < 1.f) return;
    glow(cx, cy, r * 2.1f, color, highlighted ? 0.55f : 0.38f);
    const Color lit = mix(color, Color{1.f,1.f,1.f}, highlighted ? 0.55f : 0.35f);
    circleA(cx, cy, r, lit, 1.f);
    ringA(cx, cy, r, mix(color, Color{1.f,1.f,1.f}, 0.45f), 0.9f, 1.5f);
    circleA(cx - r * 0.32f, cy - r * 0.36f, std::max(1.5f, r * 0.14f), Color{1.f,1.f,1.f}, 0.75f);
}

void Renderer::target(float cx, float cy, float r, const Color& color, bool highlighted) {
    glow(cx, cy, r * 2.2f, color, 0.35f);
    circle(cx, cy, r, highlighted ? mix(color, Color{1.f,1.f,1.f}, 0.6f) : color, Color{0.96f,0.96f,0.96f}, 2);
    circle(cx, cy, r * 0.55f, shade(color, 0.65f), shade(color, 0.4f), 1);
    circleA(cx, cy, r * 0.16f, Color{1.f,1.f,1.f}, 1.f);
}

void Renderer::panel(int x, int y, int w, int h, const Color& fill, const Color& border) {
    fillRect(x, y, w, h, fill);
    rect(x, y, w, h, border, 1);
}

void Renderer::card(int x, int y, int w, int h, int radius, const Color& fill, const Color& border, bool shadow) {
    if (w <= 0 || h <= 0) return;
    if (shadow) {
        for (int i = 6; i >= 1; --i) {
            roundRectA(x - i + 1, y + 3 + i, w + (i - 1) * 2, h + 2, radius + i, Color{0,0,0}, 0.045f);
        }
    }
    roundRectGrad(x, y, w, h, radius, shade(fill, 1.22f), fill, false, 0.90f);
    roundRectBorder(x, y, w, h, radius, border, 0.95f, 1.f);
    if (w > radius * 2 + 6) {
        lineA((float)(x + radius), y + 0.5f, (float)(x + w - radius), y + 0.5f, Color{1.f,1.f,1.f}, 0.07f, 1.f);
    }
}

void Renderer::accentLine(int x, int y, int w, const Color& color, int thickness) {
    fillRect(x, y, w, thickness, color);
}

void Renderer::chip(int x, int y, int w, int h, const std::string& label, const Color& labelColor, const Color& fill, const Color& border) {
    roundRectA(x, y, w, h, h / 2, fill, 1.f);
    roundRectBorder(x, y, w, h, h / 2, border, 1.f, 1.f);
    text(x + w / 2, y + (h > 30 ? 9 : 6), label, labelColor, h > 30 ? 13 : 12, true, true, true);
}

void Renderer::bar(int x, int y, int w, int h, float fraction, const Color& color) {
    const int r = h / 2;
    roundRectA(x, y, w, h, r, Color{1.f,1.f,1.f}, 0.08f);
    const int filled = static_cast<int>(std::clamp(fraction, 0.f, 1.f) * w);
    if (filled > 1) {
        roundRectGrad(x, y, std::max(filled, h), h, r, shade(color, 0.75f), mix(color, Color{1.f,1.f,1.f}, 0.25f), true, 1.f);
    }
}

#endif  // AIMHUB_WINDOWS
