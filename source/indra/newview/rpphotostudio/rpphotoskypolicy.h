/** Photo mode's Sky tool, the arithmetic: where the sun and moon stand, the
 * round map of the sky, what each slider means, and the colour of the air.
 * No viewer types here, so tests can run it by itself.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdio>
#include <string>

namespace RPPhotoSkyPolicy
{
constexpr float kDegree = 3.14159265f / 180.f;
inline float bounded(float v, float low, float high) { return std::isfinite(v) ? std::clamp(v, low, high) : low; }
// Any angle as one turn of the compass, 0 up to 360.
inline float around(float degrees)
{
    if (!std::isfinite(degrees)) return 0.f;
    degrees = std::fmod(degrees, 360.f);
    if (degrees < 0.f) degrees += 360.f;
    return degrees < 360.f ? degrees : 0.f;
}

// ---- Where a light stands ----

// Degrees above the horizon, and round the compass with north at 0 and east at 90.
struct Place { float height = 0.f, compass = 0.f; };
// The same as a direction: east, north and up.
struct Way { float x = 0.f, y = 0.f, z = 0.f; };
inline Way toward(const Place& p)
{
    const float h = p.height * kDegree, c = p.compass * kDegree;
    return {std::cos(h) * std::sin(c), std::cos(h) * std::cos(c), std::sin(h)};
}
// Straight up has no compass direction of its own, so it keeps the one it had.
inline Place placeOf(const Way& w, float kept = 0.f)
{
    const float flat = std::hypot(w.x, w.y);
    if (!std::isfinite(flat + w.z) || flat + std::fabs(w.z) < 1e-6f) return {90.f, around(kept)};
    return {std::atan2(w.z, flat) / kDegree, flat < 1e-3f * std::fabs(w.z) ? around(kept) : around(std::atan2(w.x, w.y) / kDegree)};
}

// ---- The round map ----

// The middle is straight up, the ring is the horizon, and outside the ring is below it. North is at the top.
constexpr float kRing = .76f;     // how far out the horizon stands
constexpr float kUnder = 30.f;    // how many degrees below the horizon the very edge is
struct Spot { float x = 0.f, y = 0.f; };   // right and up, the edge at 1
inline Spot spotOf(const Place& p)
{
    const float h = bounded(p.height, -90.f, 90.f), c = p.compass * kDegree;
    const float out = h >= 0.f ? kRing * (1.f - h / 90.f) : kRing + (1.f - kRing) * std::min(-h / kUnder, 1.f);
    return {out * std::sin(c), out * std::cos(c)};
}
inline Place placeAt(const Spot& s, float kept)
{
    const float out = bounded(std::hypot(s.x, s.y), 0.f, 1.f);
    return {out <= kRing ? 90.f * (1.f - out / kRing) : -kUnder * (out - kRing) / (1.f - kRing),
        out < .01f ? around(kept) : around(std::atan2(s.x, s.y) / kDegree)};
}

// ---- Numbers in words ----

inline const char* compassName(float degrees)
{
    static constexpr std::array<const char*, 8> names{"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return names[std::size_t(around(degrees + 22.5f) / 45.f) % names.size()];
}
// "34", "3.5": the half degrees only where there are any.
inline std::string tenths(float v)
{
    const float whole = std::round(v), tenth = std::round(v * 10.f) / 10.f;
    char text[24];
    if (std::fabs(tenth - whole) < .05f) std::snprintf(text, sizeof text, "%d", int(whole)); else std::snprintf(text, sizeof text, "%.1f", double(tenth));
    return text;
}
inline std::string said(const Place& p)
{
    const std::string where = compassName(p.compass);
    if (std::fabs(p.height) < .25f) return "Horizon, " + where;
    if (p.height > 89.f) return "Straight up";
    return tenths(std::fabs(p.height)) + "\xC2\xB0 " + (p.height > 0.f ? "up, " : "below, ") + where;
}

// ---- The sliders ----

enum Dial
{
    SunHeight, SunCompass, SunSize, Glow, GlowFocus,
    MoonHeight, MoonCompass, MoonSize, MoonLight, Stars,
    Brightness, SkyLight,
    Haze, HazeHorizon, Fade, Thickness, Depth, Rainbow, RainbowWidth, Halo,
    CloudCover, CloudSize, CloudBody, CloudDetail, CloudRuffle, CloudEast, CloudNorth, DriftSpeed, DriftCompass,
    kDials
};
// How a slider spreads its numbers. Most settings matter most at their low
// end, so that is where the slider is finest; a height is finest at the horizon.
enum class Spread { Even, Down, Middle, Square, Cube, Times, TimesDown };
enum class Unit { Degrees, Compass, Percent, Size, Plain, Thousandths, Metres };
// step: one press of the small keys, in the setting's own numbers or in percent of the slider.
struct Spec { const char* name; float low, high; Spread spread; float step; Unit unit; };
inline const Spec& spec(int dial)
{
    static constexpr std::array<Spec, kDials> all{{
        {"Height", -90.f, 90.f, Spread::Middle, .5f, Unit::Degrees},
        {"Direction", 0.f, 360.f, Spread::Even, 1.f, Unit::Compass},
        {"Size", .25f, 20.f, Spread::Times, .05f, Unit::Size},
        {"Glow", .2f, 40.f, Spread::TimesDown, 1.f, Unit::Percent},
        {"Glow focus", 0.f, 10.f, Spread::Square, 1.f, Unit::Percent},
        {"Height", -90.f, 90.f, Spread::Middle, .5f, Unit::Degrees},
        {"Direction", 0.f, 360.f, Spread::Even, 1.f, Unit::Compass},
        {"Size", .25f, 20.f, Spread::Times, .05f, Unit::Size},
        {"Moonlight", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"How bright", 0.f, 500.f, Spread::Even, 1.f, Unit::Percent},
        {"Brightness", 0.f, 20.f, Spread::Cube, .05f, Unit::Plain},
        {"Light from the sky", 0.f, 10.f, Spread::Cube, .05f, Unit::Plain},
        {"Haze", 0.f, 5.f, Spread::Square, .02f, Unit::Plain},
        {"Haze at the horizon", 0.f, 5.f, Spread::Square, .01f, Unit::Plain},
        {"Fade with distance", .0001f, 100.f, Spread::Cube, .1f, Unit::Plain},
        {"Thickness of the air", .0001f, .002f, Spread::Times, .00001f, Unit::Thousandths},
        {"Depth of the sky", 100.f, 10000.f, Spread::Times, 10.f, Unit::Metres},
        {"Rainbow", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Rainbow width", 5.f, 1000.f, Spread::Even, 1.f, Unit::Percent},
        {"Halo round the sun", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Cover", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Size", .01f, 3.f, Spread::Square, .01f, Unit::Plain},
        {"Thickness", 0.f, 3.f, Spread::Even, .05f, Unit::Plain},
        {"Detail", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Raggedness", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Move them west or east", 0.f, 1.f, Spread::Down, 1.f, Unit::Percent},
        {"Move them south or north", 0.f, 1.f, Spread::Even, 1.f, Unit::Percent},
        {"Drift speed", .01f, 50.f, Spread::Cube, .05f, Unit::Plain},
        {"Drift toward", 0.f, 360.f, Spread::Even, 5.f, Unit::Compass},
    }};
    return all[std::size_t(std::clamp(dial, 0, int(kDials) - 1))];
}
constexpr float kMiddle = 1.5f;
// Where on its slider a number stands, 0 to 1.
inline float slide(int dial, float value)
{
    const Spec& s = spec(dial);
    const float v = bounded(value, s.low, s.high), even = (v - s.low) / (s.high - s.low);
    switch (s.spread)
    {
    case Spread::Down: return 1.f - even;
    case Spread::Middle: return .5f + std::copysign(.5f * std::pow(std::fabs(v / s.high), 1.f / kMiddle), v);
    case Spread::Square: return std::sqrt(even);
    case Spread::Cube: return std::cbrt(even);
    case Spread::Times: return std::log(v / s.low) / std::log(s.high / s.low);
    case Spread::TimesDown: return 1.f - std::log(v / s.low) / std::log(s.high / s.low);
    default: return even;
    }
}
// And the number at a place on it.
inline float value(int dial, float at)
{
    const Spec& s = spec(dial);
    at = bounded(at, 0.f, 1.f);
    const float wide = s.high - s.low;
    switch (s.spread)
    {
    case Spread::Down: return s.low + wide * (1.f - at);
    case Spread::Middle: return std::copysign(s.high * std::pow(std::fabs(at * 2.f - 1.f), kMiddle), at * 2.f - 1.f);
    case Spread::Square: return s.low + wide * at * at;
    case Spread::Cube: return s.low + wide * at * at * at;
    case Spread::Times: return s.low * std::pow(s.high / s.low, at);
    case Spread::TimesDown: return s.low * std::pow(s.high / s.low, 1.f - at);
    default: return s.low + wide * at;
    }
}
// How far along its slider a number stands, as it is written beside it.
inline float percent(int dial, float number) { return std::round(slide(dial, number) * 100.f); }
// One press of a small key: onto the next even number that way, always far enough for the words to change.
inline float nudged(int dial, float number, int by)
{
    const Spec& s = spec(dial);
    if (s.unit == Unit::Compass) return around((std::round(around(number) / s.step) + float(by)) * s.step);
    if (s.unit == Unit::Percent) return value(dial, (percent(dial, number) + float(by) * s.step) / 100.f);
    const float now = bounded(number, s.low, s.high);
    // From ten on a number is shown with fewer decimals, and takes larger steps.
    const float step = now >= 10.f && (s.unit == Unit::Plain || s.unit == Unit::Size) ? s.step * 10.f : s.step;
    return bounded((std::round(now / step) + float(by)) * step, s.low, s.high);
}
inline std::string said(int dial, float value)
{
    const Spec& s = spec(dial);
    char text[32];
    switch (s.unit)
    {
    case Unit::Degrees: return tenths(value) + "\xC2\xB0";
    case Unit::Compass: return tenths(std::round(around(value))) + "\xC2\xB0 " + compassName(value);
    case Unit::Percent: std::snprintf(text, sizeof text, "%d%%", int(percent(dial, value))); return text;
    case Unit::Size: std::snprintf(text, sizeof text, value < 10.f ? "%.2f\xC3\x97" : "%.1f\xC3\x97", double(value)); return text;
    case Unit::Thousandths: std::snprintf(text, sizeof text, "%.2f", double(value * 1000.f)); return text;
    case Unit::Metres: std::snprintf(text, sizeof text, "%d m", int(std::lround(value))); return text;
    default: std::snprintf(text, sizeof text, value < 10.f ? "%.2f" : "%.1f", double(value)); return text;
    }
}

// ---- Colours ----

using Tone = std::array<float, 3>;
enum Colour { Sunlight, Shade, SkyTint, HorizonTint, CloudTint, kColours };
// How strong each may be. Light can be far brighter than a screen shows.
inline float strongest(int colour) { return colour == CloudTint ? 1.f : colour == Sunlight || colour == Shade ? 3.f : 2.f; }
// On a colour wheel a light shows its hue as it is, and its strength with most room at the low end.
inline Tone shown(const Tone& raw, float most)
{
    const float top = std::max(raw[0], std::max(raw[1], raw[2]));
    if (!(top > 0.f) || !std::isfinite(top)) return {};
    const float lit = std::sqrt(std::min(top / most, 1.f)) / top;
    return {std::max(raw[0], 0.f) * lit, std::max(raw[1], 0.f) * lit, std::max(raw[2], 0.f) * lit};
}
inline Tone raw(const Tone& shown, float most)
{
    const float lit = bounded(std::max(shown[0], std::max(shown[1], shown[2])), 0.f, 1.f) * most;
    return {bounded(shown[0], 0.f, 1.f) * lit, bounded(shown[1], 0.f, 1.f) * lit, bounded(shown[2], 0.f, 1.f) * lit};
}
inline bool same(const Tone& a, const Tone& b) { return std::fabs(a[0] - b[0]) + std::fabs(a[1] - b[1]) + std::fabs(a[2] - b[2]) < .004f; }

// ---- The colour of the air ----

// What the sky is made of, as the sky shader reads it.
struct Air
{
    Tone sunlight{}, ambient{}, horizon{}, density{};
    float hazeHorizon = 0.f, haze = 0.f, thickness = 0.f, depth = 0.f, cover = 0.f, glow = 5.f, focus = -.48f, brightness = 1.f, stars = 0.f, moonLight = .5f;
    Place sun, moon;
    bool sunUp() const { return sun.height >= 0.f; }
    bool moonUp() const { return moon.height >= 0.f; }
};
// The sky's own colour in one direction, the way skyF.glsl works it out, for
// the round map and the small pictures. Clouds, sun and moon are drawn on top.
class SkyColour
{
public:
    explicit SkyColour(const Air& a) : air(a), light(a.sunUp() ? toward(a.sun) : a.moonUp() ? toward(a.moon) : Way{0.f, 0.f, -1.f})
    {
        light.z = std::max(light.z, -.1f);
        shine = a.sunUp() ? 1.f : 0.f;     // the moon's glow is left out of the air
        for (std::size_t i = 0; i < 3; ++i)
        {
            sun[i] = a.sunlight[i] * (a.sunUp() ? 1.f : .7f);
            thin[i] = (a.density[i] + a.haze * .25f) * a.thickness * a.depth;
            both[i] = std::max(std::fabs(a.density[i]) + std::fabs(a.haze), 1e-6f);
        }
    }
    Tone at(const Way& look) const
    {
        const float up = std::max(look.z, .0034f), reach = air.depth / up * air.thickness;
        const float lit = 1.f / std::max(1e-6f, std::max(look.z, 0.f) + light.z);
        float glow = 0.f;
        if (shine > 0.f)
        {
            const float off = std::max(1.f - (look.x * light.x + look.y * light.y + look.z * light.z), .001f);
            glow = std::pow(off * air.glow, air.focus) + .25f;
        }
        Tone out{};
        for (std::size_t i = 0; i < 3; ++i)
        {
            const float blue = air.density[i] / both[i], grey = air.haze / both[i], beam = sun[i] * std::exp(-thin[i] * lit);
            const auto colour = [&](float direct, float ambient)
            { return air.horizon[i] * blue * (direct + ambient) + air.hazeHorizon * grey * (direct * glow + ambient); };
            float clear = std::exp(-both[i] * reach), c = colour(beam, air.ambient[i]) * (1.f - clear);
            clear = std::sqrt(clear);
            const float under = colour(beam * std::max(0.f, 1.f - air.cover), air.ambient[i] + std::max(0.f, 1.f - air.ambient[i]) * air.cover * .5f);
            c += (under - c) * (1.f - std::sqrt(clear));
            c = bounded(c * 2.f, 0.f, 1.f);
            // Brightness bends the picture's tones; 1 leaves them as they are.
            out[i] = 1.f - std::pow(1.f - c, bounded(air.brightness, .05f, 20.f));
        }
        return out;
    }
private:
    Air air;
    Way light;
    float shine = 0.f;
    Tone sun{}, thin{}, both{};
};

// A small picture of a sky, facing its sun or moon: rows from the horizon up.
constexpr int kAcross = 7, kUp = 6;
constexpr float kPictureWide = 45.f, kPictureTall = 55.f;    // degrees to either side, and up
struct Picture
{
    std::array<Tone, std::size_t(kAcross * kUp)> at{};
    float height = -90.f, stars = 0.f;    // of the light it faces
    bool sun = true;
};
inline Picture picture(const Air& a)
{
    Picture out;
    out.sun = a.sunUp();
    const Place& light = a.sunUp() || !a.moonUp() ? a.sun : a.moon;
    out.height = light.height;
    out.stars = bounded(a.stars / 500.f, 0.f, 1.f);
    const SkyColour colour(a);
    for (int row = 0; row < kUp; ++row)
        for (int k = 0; k < kAcross; ++k)
            out.at[std::size_t(row * kAcross + k)] = colour.at(toward({kPictureTall * float(row) / float(kUp - 1), light.compass + kPictureWide * (float(k) / float(kAcross - 1) * 2.f - 1.f)}));
    return out;
}

// The ready-made skies, for their small pictures. The skies themselves come from the grid's library.
enum Ready { Sunrise, Midday, Sunset, Midnight, kReady };
struct ReadySky { const char* id; const char* name; Air air; };
inline const ReadySky& ready(int which)
{
    static const std::array<ReadySky, kReady> all{{
        {"sunrise", "Sunrise", {{2.37f, 2.37f, 2.37f}, {.81f, .463f, .63f}, {.207f, .41f, .48f}, {.158f, .435f, .87f}, .16f, .54f, .00062f, 563.f, .27f, 5.f, -.48f, 1.f, 0.f, .5f, {5.4f, 90.f}, {-5.4f, 270.f}}},
        {"midday", "Midday", {{.734f, .782f, .9f}, {1.05f, 1.05f, 1.05f}, {.495f, .495f, .64f}, {.245f, .449f, .76f}, .19f, .7f, .00018f, 1605.f, .27f, 5.f, -.48f, 1.f, 0.f, .5f, {90.f, 180.f}, {-90.f, 0.f}}},
        {"sunset", "Sunset", {{2.839f, 2.839f, 2.839f}, {1.02f, .81f, .81f}, {.108f, .213f, .25f}, {.145f, .4f, .8f}, .16f, .7f, .00046f, 562.5f, .27f, 5.f, -.48f, 1.f, 0.f, .5f, {4.3f, 270.f}, {-4.3f, 90.f}}},
        {"midnight", "Midnight", {{.349f, .356f, .66f}, {.204f, .242f, .33f}, {.24f, .24f, .24f}, {.45f, .45f, .45f}, 0.f, 4.f, .0003f, 906.f, .27f, 5.f, -.48f, 1.f, 500.f, .5f, {-90.f, 0.f}, {90.f, 180.f}}},
    }};
    return all[std::size_t(std::clamp(which, 0, int(kReady) - 1))];
}
}
