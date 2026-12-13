/** Photos that look like the screen at any size. SPDX-License-Identifier: LGPL-2.1-only
 *
 * A photo larger than the window is drawn again at its own size. Effects that
 * are measured in pixels (background blur, soft shadow edges, contact shading,
 * clarity, sparkles, grain) would then cover a smaller share of the picture,
 * so they fade as the photo grows. While a photo is drawn, rawSnapshot sets
 * how much larger it is than the screen, and those effects grow with it.
 * No viewer dependencies, so the sums can be tested on their own. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloPhotoMatch
{
struct State
{
    float scale = 1.f;        // photo pixels per screen pixel, 1 on screen
    float viewHeight = 0.f;   // height of the on-screen picture, 0 on screen
    // Sun and projector shadow maps keep their on-screen size: their soft
    // edge is measured in shadow-map pixels, and photo-sized maps may not fit.
    unsigned shadowWidth = 0, shadowHeight = 0;
};
inline State state;

inline float bounded(float scale) { return std::isfinite(scale) ? std::clamp(scale, 1.f, 16.f) : 1.f; }

// Background blur. The blur buffer stays as large as on screen while its
// radius grows, so a photo costs no more per pixel than the screen does.
struct Blur
{
    float pixelAngle;     // pixels per radian of the picture being drawn
    float radius;         // widest blur, in pixels of that picture
    float bufferScale;    // blur buffer size, as a share of the picture
    float combineRadius;  // the combine pass multiplies this by bufferScale twice
};
inline Blur blur(float pixelAngle, float radius, float bufferScale, float scale)
{
    scale = bounded(scale);
    return {pixelAngle * scale, radius * scale, bufferScale / scale, radius * scale * scale};
}
}
