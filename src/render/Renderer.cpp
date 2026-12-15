#include "render/Renderer.h"

#include <gdiplus.h>
#include <shlwapi.h>

#include <cstring>
#include <memory>
#include <utility>

using namespace Gdiplus;

namespace {

struct ScreenDc
{
    HDC handle = GetDC(nullptr);

    ScreenDc() = default;
    ScreenDc(const ScreenDc&) = delete;
    ScreenDc& operator=(const ScreenDc&) = delete;
    ~ScreenDc()
    {
        if (handle != nullptr)
            ReleaseDC(nullptr, handle);
    }
};

void SwapSurface(Renderer::Surface& left, Renderer::Surface& right) noexcept
{
    std::swap(left.memory, right.memory);
    std::swap(left.bitmap, right.bitmap);
    std::swap(left.previous, right.previous);
    std::swap(left.bits, right.bits);
    std::swap(left.width, right.width);
    std::swap(left.height, right.height);
}

// Copies premultiplied 32-bpp pixels out of a GDI+ bitmap.
bool CopyBitmapPixels(_In_ Bitmap& bitmap, _In_ int width, _In_ int height,
                      _Out_ Renderer::FramePixels& out)
{
    const Rect area(0, 0, width, height);
    BitmapData data{};
    if (bitmap.LockBits(&area, ImageLockModeRead, PixelFormat32bppPARGB, &data) != Ok)
        return false;

    const size_t stride = static_cast<size_t>(width) * 4;
    out.pixels.resize(stride * static_cast<size_t>(height));
    const auto* sourceRow = static_cast<const unsigned char*>(data.Scan0);
    for (int y = 0; y < height; ++y)
    {
        std::memcpy(out.pixels.data() + stride * static_cast<size_t>(y),
                    sourceRow + static_cast<ptrdiff_t>(y) * data.Stride,
                    stride);
    }

    if (bitmap.UnlockBits(&data) != Ok)
    {
        out = Renderer::FramePixels{};
        return false;
    }

    out.width = width;
    out.height = height;
    return true;
}

struct SleepGlyph
{
    float left;
    float top;
    float right;
    float bottom;
    float outlineWidth;
    float innerWidth;
};

// Three ascending 'Z' glyphs rising diagonally above the cat's head/forehead
// (in 96-DPI coordinates for the 160x100 frame), leaving the closed eyes clear.
constexpr SleepGlyph kSleepGlyphs[Renderer::kSleepFrameCount] = {
    {  92.0f, 29.0f, 100.0f, 37.0f, 3.2f, 1.4f },
    { 106.0f, 16.0f, 117.0f, 27.0f, 3.8f, 1.7f },
    { 123.0f,  4.0f, 137.0f, 18.0f, 4.4f, 2.0f },
};

// Draws one outlined 'Z' vector stroke so it stays crisp at every DPI and
// legible on both light and dark wallpapers without relying on system fonts.
bool DrawSleepGlyph(_Inout_ Bitmap& target, _In_ int width, _In_ int height,
                    _In_ const SleepGlyph& glyph)
{
    const float scaleX = static_cast<float>(width) / 160.0f;
    const float scaleY = static_cast<float>(height) / 100.0f;
    const float strokeScale = scaleX < scaleY ? scaleX : scaleY;

    const PointF points[4] = {
        { glyph.left * scaleX, glyph.top * scaleY },
        { glyph.right * scaleX, glyph.top * scaleY },
        { glyph.left * scaleX, glyph.bottom * scaleY },
        { glyph.right * scaleX, glyph.bottom * scaleY },
    };

    GraphicsPath path;
    if (path.AddLines(points, 4) != Ok)
        return false;

    Graphics graphics(&target);
    if (graphics.GetLastStatus() != Ok)
        return false;

    graphics.SetCompositingMode(CompositingModeSourceOver);
    graphics.SetSmoothingMode(SmoothingModeHighQuality);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);

    // White outer outline keeps the black 'Z' readable on dark wallpapers and skins.
    Pen outline(Color(255, 255, 255, 255), glyph.outlineWidth * strokeScale);
    outline.SetStartCap(LineCapRound);
    outline.SetEndCap(LineCapRound);
    outline.SetLineJoin(LineJoinRound);
    if (graphics.DrawPath(&outline, &path) != Ok)
        return false;

    Pen inner(Color(255, 0, 0, 0), glyph.innerWidth * strokeScale);
    inner.SetStartCap(LineCapRound);
    inner.SetEndCap(LineCapRound);
    inner.SetLineJoin(LineJoinRound);
    return graphics.DrawPath(&inner, &path) == Ok;
}

struct PetHeart
{
    float centerX;
    float centerY;
    float radius;
    float outlineWidth;
    BYTE alpha;
};

// One vector heart rising above the cat's head/forehead across three phases
// (in 96-DPI coordinates for the 160x100 frame), leaving the closed eyes clear.
constexpr PetHeart kPetHearts[Renderer::kPetFrameCount] = {
    { 104.0f, 28.0f, 6.0f, 2.2f, 255 },
    { 110.0f, 19.0f, 7.5f, 2.4f, 255 },
    { 115.0f, 11.0f, 7.0f, 2.2f, 160 },
};

// Draws one outlined vector heart so it stays crisp at every DPI and legible
// on both light and dark wallpapers and skins without relying on system fonts.
bool DrawPetHeart(_Inout_ Bitmap& target, _In_ int width, _In_ int height,
                  _In_ const PetHeart& heart)
{
    const float scaleX = static_cast<float>(width) / 160.0f;
    const float scaleY = static_cast<float>(height) / 100.0f;
    const float strokeScale = scaleX < scaleY ? scaleX : scaleY;

    const float cx = heart.centerX * scaleX;
    const float cy = heart.centerY * scaleY;
    const float rx = heart.radius * scaleX;
    const float ry = heart.radius * scaleY;

    GraphicsPath path;
    if (path.AddBezier(cx, cy - 0.35f * ry,
                       cx - 0.55f * rx, cy - 1.05f * ry,
                       cx - 1.25f * rx, cy - 0.15f * ry,
                       cx, cy + 0.90f * ry) != Ok)
    {
        return false;
    }
    if (path.AddBezier(cx, cy + 0.90f * ry,
                       cx + 1.25f * rx, cy - 0.15f * ry,
                       cx + 0.55f * rx, cy - 1.05f * ry,
                       cx, cy - 0.35f * ry) != Ok)
    {
        return false;
    }
    if (path.CloseFigure() != Ok)
        return false;

    Graphics graphics(&target);
    if (graphics.GetLastStatus() != Ok)
        return false;

    graphics.SetCompositingMode(CompositingModeSourceOver);
    graphics.SetSmoothingMode(SmoothingModeHighQuality);
    graphics.SetPixelOffsetMode(PixelOffsetModeHalf);

    Pen outline(Color(heart.alpha, 255, 255, 255), heart.outlineWidth * strokeScale);
    outline.SetLineJoin(LineJoinRound);
    if (graphics.DrawPath(&outline, &path) != Ok)
        return false;

    SolidBrush fill(Color(heart.alpha, 236, 72, 106));
    return graphics.FillPath(&fill, &path) == Ok;
}

// Scales a decoded PNG into premultiplied 32-bpp pixels and copies it out.
// When `petOut` / `sleepOut` are provided, also builds the pet and progressive
// sleep overlay frames directly from the scaled Blink bitmap.
bool ScaleFrame(_In_ Bitmap& source, _In_ int width, _In_ int height,
                _Out_ Renderer::FramePixels& out,
                _Out_writes_opt_(Renderer::kSleepFrameCount) Renderer::FramePixels* sleepOut,
                _Out_writes_opt_(Renderer::kPetFrameCount) Renderer::FramePixels* petOut)
{
    Bitmap scaled(width, height, PixelFormat32bppPARGB);
    if (scaled.GetLastStatus() != Ok)
        return false;

    {
        Graphics graphics(&scaled);
        if (graphics.GetLastStatus() != Ok)
            return false;

        graphics.SetCompositingMode(CompositingModeSourceCopy);
        graphics.SetInterpolationMode(InterpolationModeHighQualityBicubic);
        graphics.SetPixelOffsetMode(PixelOffsetModeHalf);
        graphics.SetSmoothingMode(SmoothingModeHighQuality);
        if (graphics.Clear(Color(0, 0, 0, 0)) != Ok)
            return false;
        if (graphics.DrawImage(&source, 0, 0, width, height) != Ok)
            return false;
    }

    if (!CopyBitmapPixels(scaled, width, height, out))
        return false;

    // Build pet frames from independent copies before sleep glyphs mutate `scaled`.
    if (petOut != nullptr)
    {
        for (int phase = 0; phase < Renderer::kPetFrameCount; ++phase)
        {
            const std::unique_ptr<Bitmap> copy(
                scaled.Clone(0, 0, width, height, PixelFormat32bppPARGB));
            if (copy == nullptr || copy->GetLastStatus() != Ok
                || !DrawPetHeart(*copy, width, height, kPetHearts[phase])
                || !CopyBitmapPixels(*copy, width, height, petOut[phase]))
            {
                return false;
            }
        }
    }

    if (sleepOut != nullptr)
    {
        for (int phase = 0; phase < Renderer::kSleepFrameCount; ++phase)
        {
            if (!DrawSleepGlyph(scaled, width, height, kSleepGlyphs[phase])
                || !CopyBitmapPixels(scaled, width, height, sleepOut[phase]))
            {
                return false;
            }
        }
    }

    return true;
}

bool DecodeFrame(_In_ int resourceId, _In_ int width, _In_ int height,
                 _Out_ Renderer::FramePixels& out,
                 _Out_writes_opt_(Renderer::kSleepFrameCount) Renderer::FramePixels* sleepOut = nullptr,
                 _Out_writes_opt_(Renderer::kPetFrameCount) Renderer::FramePixels* petOut = nullptr)
{
    const HINSTANCE instance = GetModuleHandleW(nullptr);
    const HRSRC resource = FindResourceW(instance, MAKEINTRESOURCEW(resourceId), RT_RCDATA);
    if (resource == nullptr)
        return false;

    const HGLOBAL loaded = LoadResource(instance, resource);
    if (loaded == nullptr)
        return false;

    const void* data = LockResource(loaded);
    const DWORD size = SizeofResource(instance, resource);
    if (data == nullptr || size == 0)
        return false;

    IStream* stream = SHCreateMemStream(static_cast<const BYTE*>(data), size);
    if (stream == nullptr)
        return false;

    bool decoded = false;
    {
        // The stream must outlive the bitmap.
        Bitmap source(stream, FALSE);
        if (source.GetLastStatus() == Ok)
            decoded = ScaleFrame(source, width, height, out, sleepOut, petOut);
    }
    stream->Release();
    return decoded;
}

} // namespace

Renderer::Surface::~Surface()
{
    Reset();
}

Renderer::Surface::Surface(Surface&& other) noexcept
{
    SwapSurface(*this, other);
}

Renderer::Surface& Renderer::Surface::operator=(Surface&& other) noexcept
{
    if (this != &other)
    {
        Reset();
        SwapSurface(*this, other);
    }
    return *this;
}

void Renderer::Surface::Reset() noexcept
{
    if (memory != nullptr)
    {
        if (previous != nullptr)
            SelectObject(memory, previous);
        DeleteDC(memory);
    }
    if (bitmap != nullptr)
        DeleteObject(bitmap);

    memory = nullptr;
    bitmap = nullptr;
    previous = nullptr;
    bits = nullptr;
    width = 0;
    height = 0;
}

bool Renderer::Surface::Ensure(int targetWidth, int targetHeight) noexcept
{
    if (memory != nullptr && bitmap != nullptr && bits != nullptr
        && targetWidth == width && targetHeight == height)
    {
        return true;
    }

    // Build a complete surface first and commit it only on success, so a failed
    // rebuild never leaves half-selected GDI objects behind. The screen DC is
    // held only for DIB and compatible-DC creation, not across message loops.
    ScreenDc screen;
    if (screen.handle == nullptr)
        return false;

    Surface fresh;

    BITMAPINFO info{};
    info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    info.bmiHeader.biWidth = targetWidth;
    info.bmiHeader.biHeight = -targetHeight; // top-down, matching FramePixels
    info.bmiHeader.biPlanes = 1;
    info.bmiHeader.biBitCount = 32;
    info.bmiHeader.biCompression = BI_RGB;

    fresh.bitmap = CreateDIBSection(screen.handle, &info, DIB_RGB_COLORS, &fresh.bits, nullptr, 0);
    if (fresh.bitmap == nullptr || fresh.bits == nullptr)
        return false;

    fresh.memory = CreateCompatibleDC(screen.handle);
    if (fresh.memory == nullptr)
        return false;

    const HGDIOBJ selected = SelectObject(fresh.memory, fresh.bitmap);
    if (selected == nullptr || selected == HGDI_ERROR)
        return false;
    fresh.previous = selected;

    fresh.width = targetWidth;
    fresh.height = targetHeight;
    *this = std::move(fresh);
    return true;
}

bool Renderer::Ensure(_Inout_ FrameSet& set, int skin, int dpi, int width, int height)
{
    if (skin < 0 || skin >= kSkinCount || dpi <= 0 || width <= 0 || height <= 0)
        return false;
    if (set.skin == skin && set.dpi == dpi && set.width == width && set.height == height)
        return true;

    // Decode into a temporary set so a failure keeps the previous frames.
    FrameSet fresh;
    for (int frame = 0; frame < kFrameCount; ++frame)
    {
        const bool isBlink = frame == static_cast<int>(Frame::Blink);
        FramePixels* sleepOut = isBlink ? fresh.sleepFrames : nullptr;
        FramePixels* petOut = isBlink ? fresh.petFrames : nullptr;
        if (!DecodeFrame(FrameResourceId(skin, frame), width, height, fresh.frames[frame], sleepOut, petOut))
            return false;
    }

    fresh.skin = skin;
    fresh.dpi = dpi;
    fresh.width = width;
    fresh.height = height;
    set = std::move(fresh);
    return true;
}

void Renderer::Release(_Inout_ FrameSet& set) noexcept
{
    set = FrameSet{};
}

bool Renderer::Present(_In_ HWND hwnd, _In_ POINT pos, _In_ const FramePixels& frame,
                       _Inout_ Surface& surface) noexcept
{
    if (hwnd == nullptr || frame.width <= 0 || frame.height <= 0)
        return false;

    const size_t stride = static_cast<size_t>(frame.width) * 4;
    if (frame.pixels.size() != stride * static_cast<size_t>(frame.height))
        return false;

    if (!surface.Ensure(frame.width, frame.height))
        return false;

    std::memcpy(surface.bits, frame.pixels.data(), stride * static_cast<size_t>(frame.height));

    BLENDFUNCTION blend{};
    blend.BlendOp = AC_SRC_OVER;
    blend.SourceConstantAlpha = 255;
    blend.AlphaFormat = AC_SRC_ALPHA;

    SIZE size{};
    size.cx = frame.width;
    size.cy = frame.height;
    POINT source{};

    // The size passed here is the frame size, so the window always matches the
    // frames produced by the single DPI formula. Passing nullptr for hdcDst
    // lets Windows use the current screen DC without keeping one open.
    return UpdateLayeredWindow(hwnd, nullptr, &pos, &size, surface.memory,
                               &source, 0, &blend, ULW_ALPHA) != FALSE;
}
