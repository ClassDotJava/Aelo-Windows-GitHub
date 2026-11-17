/** Aelo original graphics profiles. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_GRAPHICS_H
#define LL_AUREXA_GRAPHICS_H
#include <cmath>
#include <algorithm>
#include <string>
namespace AurexaGraphics
{
inline float bounded(float v, float lo, float hi, float fallback)
{ return std::isfinite(v) ? std::clamp(v, lo, hi) : fallback; }
inline float shadowMapScale(float requested, unsigned width, unsigned height, bool spot,
    unsigned maxTextureSize, unsigned vramMiB)
{
    if (requested <= 1.f || width == 0 || height == 0) return requested;
    const double mapBytes = 4.0 * (4.0 * width * height + (spot ? 2.0 * width * width : 0.0));
    const double budgetMiB = vramMiB ? std::min(512.0, 0.09 * vramMiB) : 192.0;
    const auto byMemory = static_cast<float>(std::sqrt(budgetMiB * 1048576.0 / mapBytes));
    const auto byTextureSize = float(maxTextureSize) / float(std::max(width, height));
    return std::max(1.f, std::min({requested, byMemory, byTextureSize}));
}
struct Look { float contrast, saturation, warmth, strength, exposure, toneMix; };
inline Look look(const std::string& name)
{
    if (name == "clean") return {1.02f,1.00f,0.f,.65f,1.f,.85f};
    if (name == "warm") return {1.04f,1.04f,.22f,.8f,1.04f,.90f};
    return {1.10f,.94f,-.06f,.8f,1.02f,.95f};
}
struct Quality { int shadows, probes, aa, anisotropy; float shadowScale, sharpness; bool ssr; };
inline Quality quality(const std::string& name)
{
    if (name == "photo") return {2,128,3,16,1.5f,.25f,true};
    if (name == "cinematic") return {2,128,2,16,1.15f,.22f,true};
    if (name == "high") return {2,128,2,16,1.0f,.22f,true};
    return {1,64,1,8,1.0f,.18f,false};
}
}
#endif
