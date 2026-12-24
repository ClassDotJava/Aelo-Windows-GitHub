/** Photo Studio capture planning, file naming and preview fitting.
 * No SDK or renderer dependency, so it can be tested in isolation.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <string>

namespace RPPhotoCapturePolicy
{
constexpr int kMinEdge = 64;
constexpr int kMaxRender = 7680;      // LLViewerWindow::MAX_SNAPSHOT_IMAGE_SIZE
constexpr int kMaxTransparent = 4096; // float matte buffers are bounded
constexpr int kMaxJobs = 3;           // photos being scaled/encoded at once

enum class Quality { Screen, HD, QHD, UHD, UHD8K, Custom };

inline Quality quality(const std::string& name)
{
    if (name == "hd") return Quality::HD;
    if (name == "2k") return Quality::QHD;
    if (name == "4k") return Quality::UHD;
    if (name == "8k") return Quality::UHD8K;
    if (name == "custom") return Quality::Custom;
    return Quality::Screen;
}

inline int longEdge(Quality q)
{
    switch (q)
    {
    case Quality::HD: return 1920;
    case Quality::QHD: return 2560;
    case Quality::UHD: return 3840;
    case Quality::UHD8K: return 7680;
    default: return 0;
    }
}

inline double ratio(const std::string& aspect, double screen)
{
    if (aspect == "square") return 1.;
    if (aspect == "portrait") return .8;
    if (aspect == "tall") return .75;
    if (aspect == "story") return 9. / 16.;
    if (aspect == "classic") return 4. / 3.;
    if (aspect == "landscape") return 1.5;
    if (aspect == "wide") return 16. / 9.;
    return std::isfinite(screen) && screen > 0. ? screen : 16. / 9.;
}

struct Box { int x = 0, y = 0, w = 0, h = 0; };

// Largest centered region with this aspect inside a pixel viewport. This is the
// same composition the on-screen guides show, so the photo matches the frame.
inline Box crop(int x, int y, int w, int h, double aspect)
{
    if (w < 1 || h < 1) return {};
    if (!std::isfinite(aspect) || aspect <= 0.) aspect = double(w) / double(h);
    int cw = w, ch = h;
    if (double(w) / double(h) > aspect) cw = static_cast<int>(std::lround(double(h) * aspect));
    else ch = static_cast<int>(std::lround(double(w) / aspect));
    cw = std::clamp(cw, 1, w);
    ch = std::clamp(ch, 1, h);
    return {x + (w - cw) / 2, y + (h - ch) / 2, cw, ch};
}

struct Size { int width = 0, height = 0; };

inline Size sized(double aspect, int edge)
{
    if (!std::isfinite(aspect) || aspect <= 0. || edge < 1) return {};
    if (aspect >= 1.) return {edge, std::max(1, static_cast<int>(std::lround(double(edge) / aspect)))};
    return {std::max(1, static_cast<int>(std::lround(double(edge) * aspect))), edge};
}

struct Plan
{
    bool instant = false; // read back the finished frame instead of re-rendering
    int width = 0, height = 0;
    bool valid() const { return width > 0 && height > 0; }
};

// Screen quality and any size that fits inside the on-screen frame use the
// finished frame (downscaled on a worker when smaller). Larger sizes and
// transparent photos need the renderer's dedicated snapshot passes.
inline Plan plan(Quality q, double aspect, int viewWidth, int viewHeight, int customWidth, int customHeight, bool transparent)
{
    Plan p;
    if (viewWidth < 1 || viewHeight < 1) return p;
    if (!std::isfinite(aspect) || aspect <= 0.) aspect = double(viewWidth) / double(viewHeight);
    const Box view = crop(0, 0, viewWidth, viewHeight, aspect);
    Size want;
    if (q == Quality::Screen) want = {view.w, view.h};
    else if (q == Quality::Custom) want = {customWidth, customHeight};
    else want = sized(aspect, longEdge(q));
    if (want.width < 1 || want.height < 1) return p;
    const int cap = transparent ? kMaxTransparent : kMaxRender;
    const int edge = std::max(want.width, want.height);
    if (edge > cap)
    {
        const double scale = double(cap) / double(edge);
        want = {std::max(1, static_cast<int>(double(want.width) * scale)), std::max(1, static_cast<int>(double(want.height) * scale))};
    }
    const bool fits = want.width <= view.w && want.height <= view.h;
    p.instant = !transparent && fits;
    if (p.instant)
    {
        p.width = want.width;
        p.height = want.height;
        return p;
    }
    // The snapshot renderer works in multiples of four and needs a usable size.
    const int shortEdge = std::min(want.width, want.height);
    if (shortEdge < kMinEdge)
    {
        const double grow = double(kMinEdge) / double(shortEdge);
        want = {static_cast<int>(std::ceil(double(want.width) * grow)), static_cast<int>(std::ceil(double(want.height) * grow))};
    }
    p.width = std::clamp(want.width / 4 * 4, kMinEdge, cap);
    p.height = std::clamp(want.height / 4 * 4, kMinEdge, cap);
    return p;
}

// One large image at a time, a few screen-size photos may queue.
inline int jobLimit(int width, int height)
{
    return static_cast<long long>(width) * height > 3840LL * 2160LL ? 1 : kMaxJobs;
}

inline std::string extension(const std::string& format, bool alpha)
{
    return !alpha && (format == "jpg" || format == "jpeg") ? "jpg" : "png";
}

inline std::string fileName(int year, int month, int day, int hour, int minute, int second, int sequence, const std::string& ext)
{
    char stamp[64];
    std::snprintf(stamp, sizeof(stamp), "Aelo_%04d-%02d-%02d_%02d-%02d-%02d", year, month, day, hour, minute, second);
    std::string name = stamp;
    if (sequence > 1) name += "_" + std::to_string(sequence);
    return name + "." + ext;
}

// A bounded power-of-two texture canvas for previews and thumbnails. The
// photo is scaled into the lower-left corner; uv selects only that region.
struct Fit
{
    int width = 0, height = 0, texture_width = 0, texture_height = 0;
    double aspect = 1.;
    bool valid() const { return width > 0 && height > 0; }
};

inline Fit fit(int width, int height, int maxEdge)
{
    Fit r;
    if (width < 1 || height < 1 || width > 16384 || height > 16384 || maxEdge < 1 || maxEdge > 4096) return r;
    r.aspect = double(width) / double(height);
    const double scale = std::min(1., double(maxEdge) / double(std::max(width, height)));
    r.width = std::clamp(static_cast<int>(std::lround(double(width) * scale)), 1, maxEdge);
    r.height = std::clamp(static_cast<int>(std::lround(double(height) * scale)), 1, maxEdge);
    r.texture_width = r.texture_height = 1;
    while (r.texture_width < r.width) r.texture_width *= 2;
    while (r.texture_height < r.height) r.texture_height *= 2;
    return r;
}

// Texture coordinates for the used part of a fitted canvas: left, top, right, bottom.
struct UV { float left = 0.f, top = 1.f, right = 1.f, bottom = 0.f; };

inline UV used(const Fit& f)
{
    if (!f.valid()) return {};
    return {0.f, float(f.height) / float(f.texture_height), float(f.width) / float(f.texture_width), 0.f};
}

// Center-crop a photo's used region so it fills a cell of another aspect.
inline UV cover(UV uv, double aspect, double target)
{
    if (!std::isfinite(aspect) || aspect <= 0. || !std::isfinite(target) || target <= 0.) return uv;
    if (aspect > target)
    {
        const float keep = float(target / aspect), w = uv.right - uv.left, trim = w * (1.f - keep) * .5f;
        uv.left += trim;
        uv.right -= trim;
    }
    else if (aspect < target)
    {
        const float keep = float(aspect / target), h = uv.top - uv.bottom, trim = h * (1.f - keep) * .5f;
        uv.bottom += trim;
        uv.top -= trim;
    }
    return uv;
}

// Human-readable save location, shortened from the left for narrow labels.
inline std::string shortPath(const std::string& path, std::size_t limit)
{
    if (limit < 8 || path.size() <= limit) return path;
    std::size_t start = path.size() - (limit - 1);
    // Keep whole UTF-8 sequences; continuation bytes are 10xxxxxx.
    while (start < path.size() && (static_cast<unsigned char>(path[start]) & 0xC0) == 0x80) ++start;
    return "\xE2\x80\xA6" + path.substr(start);
}
}
