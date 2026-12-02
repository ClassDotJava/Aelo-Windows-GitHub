/** Aelo appearance tokens and native-resolution UI drawing. LGPL-2.1-only. */
#pragma once

#include "llaurexacomponents.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include <array>
#include <cmath>
#include <string_view>

namespace AeloAppearance
{
enum class Material { Window, Sidebar, Popover, HUD, Toast, Sheet, Dock };
enum class Finish { Theme, Glass, Satin, Solid };
enum class Shape { Theme, Rounded, Capsule, Compact, Bevel, Squircle };
enum class Role { Auto, Native, Secondary, Primary, Tertiary, Destructive, Icon, Toolbar, HitOnly, Compass };
enum class Motif { Ice, Orbit, Graphite, Horizon, Sprout, Paper, Ribbon, Nightshade, Sterling,
    Matte, Fold, Modern, Prism, Y2K, Life, Desktop, Cafe, Mica, Paw, Keepsake,
    Jewel, Gothic, Vinyl, Sakura, Velvet, Signal, Tide, Circuit, Breeze, Dreem, Moon, Film };
enum class Glyph { None, Close, Minimize, Restore, Dock, Undock, Help, Chat, People, Inventory,
    Snapshot, Search, Map, Settings, Voice, Location, Camera, Move, Shop, World, More, Home, Back, Forward };

struct Theme
{
    std::string_view id, name;
    U32 light, lightInk, lightAccent, dark, darkInk, darkAccent;
    F32 radius;
    Finish finish;
    Shape shape;
    Motif motif;
    std::string_view compass;
};

inline constexpr std::array themes{
    Theme{"frost", "Frost", 0xF2F7FC, 0x142436, 0x1E5FAF, 0x132131, 0xEDF5FD, 0x8BC1FF, 18.f, Finish::Glass, Shape::Squircle, Motif::Ice, "frost"},
    Theme{"midnight", "Midnight", 0xE8EFFC, 0x172540, 0x414C9F, 0x10182C, 0xEBF0FF, 0xA5ADFF, 24.f, Finish::Glass, Shape::Capsule, Motif::Orbit, "midnight"},
    Theme{"graphite", "Graphite", 0xF2F3F4, 0x202429, 0x535A65, 0x23262B, 0xF2F3F5, 0xB9C2D0, 9.f, Finish::Satin, Shape::Bevel, Motif::Graphite, "graphite"},
    Theme{"sunset", "Sunset", 0xFFF1E8, 0x38261E, 0xA33929, 0x291E21, 0xFFF0EA, 0xFFAE91, 18.f, Finish::Glass, Shape::Rounded, Motif::Horizon, "sunset"},
    Theme{"mint", "Mint", 0xEAF7EF, 0x153128, 0x19694E, 0x142824, 0xEAF9F1, 0x8CE0BA, 14.f, Finish::Satin, Shape::Rounded, Motif::Sprout, "mint"},
    Theme{"paper", "Paper", 0xFAF8F2, 0x1C1B17, 0x494945, 0x242321, 0xFBF8ED, 0xE1DFD3, 7.f, Finish::Solid, Shape::Compact, Motif::Paper, "paper"},
    Theme{"ribbon", "Ribbon", 0xFFF0F6, 0x381C30, 0x922E66, 0x301D2C, 0xFFF0F9, 0xF6A8D6, 20.f, Finish::Satin, Shape::Capsule, Motif::Ribbon, "ribbon"},
    Theme{"nightshade", "Nightshade", 0xF0E9FA, 0x271D3C, 0x684295, 0x21182D, 0xF8EEFF, 0xC8ABFF, 18.f, Finish::Glass, Shape::Bevel, Motif::Nightshade, "nightshade"},
    Theme{"sterling", "Sterling", 0xEEF1F3, 0x252930, 0x46586B, 0x1C222A, 0xF2F5F7, 0xB6CADA, 12.f, Finish::Satin, Shape::Bevel, Motif::Sterling, "sterling"},
};

inline constexpr std::array originalThemes{
    // The redesign mockup as free themes: midnight glass and its white version.
    Theme{"aelo_midnight", "Aelo Midnight", 0xF6F7F9, 0x1F2430, 0x2F6BC4, 0x10141C, 0xE9EEF5, 0x4C8DFF, 14.f, Finish::Satin, Shape::Squircle, Motif::Modern, "dashboard"},
    Theme{"aelo_daylight", "Aelo Daylight", 0xF6F7F9, 0x1F2430, 0x2F6BC4, 0x10141C, 0xE9EEF5, 0x4C8DFF, 14.f, Finish::Satin, Shape::Squircle, Motif::Modern, "white_matte"},
    Theme{"night_drive", "Night Drive", 0xEEE6DB, 0x25202C, 0x85481D, 0x191A20, 0xF5EADB, 0xECAE63, 9.f, Finish::Satin, Shape::Bevel, Motif::Signal, "night_drive"},
    Theme{"porcelain", "Porcelain", 0xF4EEE3, 0x1D3254, 0x2457A7, 0x202F4B, 0xF9F0DA, 0xABC6FC, 14.f, Finish::Solid, Shape::Rounded, Motif::Prism, "porcelain"},
    Theme{"dashboard", "Dark Matte", 0xDCE0E5, 0x16191E, 0x414A57, 0x17191C, 0xF3F5F6, 0xC6CDD5, 7.f, Finish::Solid, Shape::Compact, Motif::Matte, "dashboard"},
    Theme{"white_matte", "White Matte", 0xFCFBF8, 0x242322, 0x55504B, 0x222325, 0xF8F7F4, 0xD8D3C9, 10.f, Finish::Solid, Shape::Bevel, Motif::Fold, "white_matte"},
    Theme{"modern", "Modern", 0xEBF2F9, 0x192A3F, 0x325B82, 0x1B2B3C, 0xEFF7FF, 0x90BCE8, 13.f, Finish::Satin, Shape::Squircle, Motif::Modern, "modern"},
    Theme{"glass", "Glass", 0xEFF9FC, 0x142C3C, 0x176581, 0x132635, 0xE9F8FD, 0x8ADAF1, 24.f, Finish::Glass, Shape::Capsule, Motif::Prism, "glass"},
    Theme{"y2k", "Y2K", 0xEFEDFE, 0x261C40, 0x623DA2, 0x20192F, 0xFAEFFF, 0xDAAEFF, 19.f, Finish::Glass, Shape::Capsule, Motif::Y2K, "y2k"},
    Theme{"sims", "Life", 0xEDF7E5, 0x1F3523, 0x306A35, 0x192B20, 0xF2FBEA, 0xACDF88, 16.f, Finish::Satin, Shape::Rounded, Motif::Life, "sims"},
    Theme{"macos", "Desktop", 0xF1F4FA, 0x1E2939, 0x40639C, 0x242C3C, 0xF0F4FD, 0xACCAFF, 22.f, Finish::Glass, Shape::Squircle, Motif::Desktop, "macos"},
    Theme{"lofi", "Lo-fi Cafe", 0xFFF1D9, 0x402B1C, 0x87512B, 0x32231D, 0xFFF0D9, 0xE8BC86, 10.f, Finish::Satin, Shape::Rounded, Motif::Cafe, "lofi"},
    Theme{"windows11", "Windows 11 inspired", 0xEFF4FF, 0x182941, 0x275AA5, 0x1B2941, 0xF0F5FF, 0xA7C6FF, 12.f, Finish::Satin, Shape::Squircle, Motif::Mica, "windows11"},
    Theme{"pupcore", "Pink Pupcore", 0xFDE7EE, 0x442637, 0x934967, 0x38232E, 0xFFEFF5, 0xF5ABC7, 22.f, Finish::Satin, Shape::Capsule, Motif::Paw, "pupcore"},
    Theme{"cutecore", "Cutecore", 0xF5EAFB, 0x382342, 0x724C9A, 0x31243D, 0xFAEEFF, 0xDCB9F8, 16.f, Finish::Satin, Shape::Squircle, Motif::Keepsake, "cutecore"},
};

inline constexpr std::array collectionThemes{
    Theme{"deep_current", "Deep Current", 0xEBEDFF, 0x142549, 0x4947A3, 0x0A142C, 0xEFF1FF, 0xB9AAFF, 16.f, Finish::Satin, Shape::Capsule, Motif::Tide, "deep_current"},
    Theme{"velvet_hour", "Velvet Hour", 0xFBEDDC, 0x351722, 0x7D3F46, 0x210D16, 0xFFF1DC, 0xF1CA88, 9.f, Finish::Satin, Shape::Bevel, Motif::Velvet, "velvet_hour"},
    Theme{"glasshouse", "Glasshouse", 0xF5F1DF, 0x153529, 0x3A6753, 0x102720, 0xFAF0D7, 0xD5AC63, 18.f, Finish::Satin, Shape::Rounded, Motif::Sprout, "glasshouse"},
    Theme{"crimson_court", "Crimson Court", 0xFFEDE8, 0x472228, 0x982A40, 0x321922, 0xFFEDE4, 0xFFB6A2, 14.f, Finish::Satin, Shape::Bevel, Motif::Jewel, "crimson_court"},
    Theme{"gothic_eclipse", "Gothic Eclipse", 0xEFE8F0, 0x2D1F32, 0x704369, 0x211925, 0xFAEEFA, 0xDCA7CB, 19.f, Finish::Satin, Shape::Bevel, Motif::Gothic, "gothic_eclipse"},
    Theme{"lofi_afterhours", "Lo-fi Afterhours", 0xF7E7D7, 0x332634, 0x78513A, 0x2D2030, 0xFFEFDA, 0xE9B68E, 13.f, Finish::Satin, Shape::Rounded, Motif::Vinyl, "lofi_afterhours"},
    Theme{"sakura_daydream", "Sakura Daydream", 0xFFF0EE, 0x452936, 0x934466, 0x392630, 0xFFF0F3, 0xFFB6CA, 23.f, Finish::Satin, Shape::Capsule, Motif::Sakura, "sakura_daydream"},
    Theme{"velvet_senpai", "Velvet Senpai", 0xFCE9EE, 0x3B1D33, 0x95365E, 0x301926, 0xFFEAF2, 0xEFAAC8, 17.f, Finish::Satin, Shape::Squircle, Motif::Velvet, "velvet_senpai"},
    Theme{"static_hearts", "Static Hearts", 0xF4EAFD, 0x321B41, 0x91338D, 0x221830, 0xF8EFFF, 0xFBAFFF, 9.f, Finish::Solid, Shape::Bevel, Motif::Signal, "static_hearts"},
    Theme{"seaside_reverie", "Seaside Reverie", 0xE8F8F5, 0x18353D, 0x246971, 0x17313A, 0xE9FCF8, 0x98E3DB, 25.f, Finish::Glass, Shape::Capsule, Motif::Tide, "seaside_reverie"},
    Theme{"mecha_pulse", "Mecha Pulse", 0xE8EEF0, 0x1D2C33, 0x1A627A, 0x17262F, 0xEDFBFD, 0x78E4F5, 9.f, Finish::Solid, Shape::Bevel, Motif::Circuit, "mecha_pulse"},
    Theme{"cozy_breeze", "Cozy Breeze", 0xF4F0DF, 0x303C31, 0x4A6947, 0x27372F, 0xFAF4E3, 0xC5DF9D, 20.f, Finish::Satin, Shape::Rounded, Motif::Breeze, "cozy_breeze"},
    Theme{"dreem", "Dreem", 0xEFEAFE, 0x2C2246, 0x68499C, 0x252039, 0xF7F2FF, 0xD8BFFF, 23.f, Finish::Glass, Shape::Squircle, Motif::Dreem, "dreem"},
    Theme{"moonveil", "Moonveil", 0xEAEAE9, 0x252628, 0x505258, 0x191A1D, 0xF5F4F1, 0xD8D9DC, 18.f, Finish::Satin, Shape::Bevel, Motif::Moon, "moonveil"},
    Theme{"contact_sheet", "Contact Sheet", 0xF4E9D8, 0x342B25, 0x83503A, 0x26211D, 0xFAEFE1, 0xE6AD89, 8.f, Finish::Solid, Shape::Compact, Motif::Film, "contact_sheet"},
    Theme{"arcade_cabinet", "Arcade Cabinet", 0xEDEAFF, 0x241639, 0x783DB8, 0x100E20, 0xF5EEFF, 0x66E5F1, 8.f, Finish::Satin, Shape::Bevel, Motif::Circuit, "arcade_cabinet"},
    Theme{"paper_district", "Paper District", 0xF9F1DD, 0x222D50, 0xA83632, 0x14224C, 0xFFF2D5, 0xF4B67A, 3.f, Finish::Solid, Shape::Compact, Motif::Paper, "paper_district"},
    Theme{"sample_room", "Sample Room", 0xF3E9D5, 0x302822, 0x845A37, 0x242120, 0xFAEDDB, 0xDBAF7C, 3.f, Finish::Solid, Shape::Compact, Motif::Film, "sample_room"},
    Theme{"night_service", "Night Service", 0xE9EEF0, 0x23323C, 0x926021, 0x151D25, 0xF5F0E4, 0xF0B956, 5.f, Finish::Satin, Shape::Bevel, Motif::Signal, "night_service"},
    Theme{"kitty_hotline", "Kitty Hotline", 0xFFF1F3, 0x663449, 0xAA3F67, 0x3B1D2C, 0xFFF1F3, 0xF3A6BF, 19.f, Finish::Satin, Shape::Squircle, Motif::Paw, "kitty_hotline"},
    Theme{"chromaforge", "Chromaforge", 0xF0F1FD, 0x27283D, 0x6657A8, 0x191C2B, 0xF4F1FF, 0xB8A7FF, 8.f, Finish::Glass, Shape::Bevel, Motif::Prism, "chromaforge"},
    Theme{"lumen_grove", "Lumen Grove", 0xEDF9E9, 0x223F33, 0x306F56, 0x11281F, 0xEFFFE5, 0xABED8D, 17.f, Finish::Satin, Shape::Rounded, Motif::Sprout, "lumen_grove"},
    Theme{"sunstone_relay", "Sunstone Relay", 0xFFF0DA, 0x45301C, 0xA55320, 0x30251F, 0xFFF4DE, 0xF4BC76, 7.f, Finish::Satin, Shape::Bevel, Motif::Horizon, "sunstone_relay"},
};

template <size_t N>
inline const Theme* findTheme(const std::array<Theme, N>& entries, std::string_view id)
{
    for (const auto& theme : entries)
        if (theme.id == id) return &theme;
    return nullptr;
}

inline const Theme& standardTheme(std::string_view id)
{
    if (const auto* original = findTheme(originalThemes, id)) return *original;
    if (const auto* preset = findTheme(themes, id)) return *preset;
    return themes.front();
}

inline constexpr std::array<U32, 8> swatches{
    0x377BD0, 0x7454BE, 0xA53B73, 0xBF4F40, 0xAD661A, 0x1E8661, 0x267E9A, 0x777F89};

struct Sound { const char* setting; const char* id; const char* file; };
inline constexpr std::array sounds{
    Sound{"AeloAppearancePress", "c4589bf2-3d26-4c87-b4d3-03870667a9c1", "aelo_press.wav"},
    Sound{"AeloAppearanceToggle", "c4589bf2-3d26-4c87-b4d3-03870667a9c2", "aelo_toggle.wav"},
    Sound{"AeloAppearanceToast", "c4589bf2-3d26-4c87-b4d3-03870667a9c3", "aelo_toast.wav"},
    Sound{"AeloAppearanceError", "c4589bf2-3d26-4c87-b4d3-03870667a9c4", "aelo_error.wav"},
};

struct Recipe
{
    F32 blur, saturation, tint, opacity, grain, border, highlight;
};

inline constexpr std::array recipes{
    Recipe{12.f, 1.05f, .02f, .94f, .005f, .18f, .05f},
    Recipe{20.f, 1.20f, .06f, .88f, .007f, .16f, .07f},
    Recipe{28.f, 1.20f, .04f, .85f, .005f, .23f, .07f},
    Recipe{16.f, 1.10f, .05f, .79f, 0.f, .20f, .06f},
    Recipe{20.f, 1.08f, .03f, .93f, .004f, .20f, .06f},
    Recipe{24.f, 1.06f, .03f, .95f, .004f, .22f, .07f},
    Recipe{18.f, 1.10f, .08f, .97f, .004f, .50f, .11f},
};

struct Tokens
{
    bool glassBackdrop = false, dark = true, reduceMotion = false, reduceTransparency = false;
    bool increaseContrast = false, adaptive = true, controlsLeft = false, centeredTitle = false;
    bool premium = false, premiumMotion = true;
    Finish finish = Finish::Glass;
    Shape shape = Shape::Rounded;
    Shape themeShape = Shape::Squircle;
    Motif motif = Motif::Ice;
    F32 radius = 20.f, spring = 320.f, damping = 30.f;
    LLColor4 surface, ink, muted, accent, onAccent, edge, danger, success, warning, info;
};

inline Tokens tokens;
inline constexpr bool enabled() { return false; }

// Floating windows transform pixels, local clipping and sampled glass together.
struct WindowTransform
{
    F32 scale = 1.f, offsetX = 0.f, offsetY = 0.f;
    F32 verticalScale = 0.f;
    F32 yScale() const { return verticalScale > 0.f ? verticalScale : scale; }
    F32 x(F32 value) const { return scale * value + offsetX; }
    F32 y(F32 value) const { return yScale() * value + offsetY; }
};
inline WindowTransform windowTransform;
inline S32 captureOffsetX = 0, captureOffsetY = 0;
inline bool skipMotionBlur = false;
inline LLRect windowOrigin;
inline constexpr F32 popoverOpenSeconds = .24f;
inline constexpr F32 popoverCloseSeconds = .15f;
inline constexpr F32 popoverReducedSeconds = .08f;

inline F32 popoverEase(F32 phase)
{
    const F32 t = llclamp(phase, 0.f, 1.f);
    constexpr F32 damping = 7.f;
    const F32 rest = (1.f + damping * t) * std::exp(-damping * t);
    const F32 finalRest = (1.f + damping) * std::exp(-damping);
    return (1.f - rest) / (1.f - finalRest);
}

struct PopoverMotion
{
    F64 started = 0.;
    F32 from = 0.f;
    F32 to = 0.f;
    F32 duration = 0.f;

    F32 sample(F64 now) const
    {
        if (duration <= 0.f) return to;
        return from + (to - from) * popoverEase(F32((now - started) / duration));
    }

    void retarget(F64 now, F32 next, F32 seconds)
    {
        from = sample(now);
        to = next;
        started = now;
        duration = seconds;
    }
};

class ScopedWindowOrigin
{
public:
    explicit ScopedWindowOrigin(const LLRect& bounds) : mPrevious(windowOrigin) { windowOrigin = bounds; }
    ~ScopedWindowOrigin() { windowOrigin = mPrevious; }
private:
    const LLRect mPrevious;
};

inline LLColor4 rgb(U32 hex)
{
    return LLColor4(F32((hex >> 16) & 255) / 255.f, F32((hex >> 8) & 255) / 255.f,
        F32(hex & 255) / 255.f, 1.f);
}

inline F32 luminance(const LLColor4& color)
{
    const auto linear = [](F32 x) { return x <= .04045f ? x / 12.92f : std::pow((x + .055f) / 1.055f, 2.4f); };
    return .2126f * linear(color.mV[0]) + .7152f * linear(color.mV[1]) + .0722f * linear(color.mV[2]);
}

inline F32 contrast(const LLColor4& a, const LLColor4& b)
{
    const F32 x = luminance(a), y = luminance(b);
    return (llmax(x, y) + .05f) / (llmin(x, y) + .05f);
}

inline LLColor4 readable(LLColor4 color, const LLColor4& background, F32 minimum)
{
    const auto& extreme = contrast(LLColor4::white, background) > contrast(LLColor4::black, background)
        ? LLColor4::white : LLColor4::black;
    const auto alpha = color.mV[3];
    for (S32 step = 0; step < 14 && contrast(color, background) < minimum; ++step)
        color = AurexaProfileDraw::mix(color, extreme, .18f);
    color.mV[3] = alpha;
    return color;
}

inline bool scheduledDark(S32 hour, S32 day, S32 night)
{
    day = llclamp(day, 0, 23);
    night = llclamp(night, 0, 23);
    if (day == night) return false;
    return day < night ? hour < day || hour >= night : hour >= night && hour < day;
}

inline F32 controlRadius(const LLRect& bounds)
{
    switch (tokens.shape)
    {
        case Shape::Capsule: return bounds.getHeight() * .5f;
        case Shape::Compact: return 6.f;
        case Shape::Bevel: return llclamp(tokens.radius * .70f, 5.f, 13.f);
        default: return llclamp(tokens.radius * .62f, 5.f, 16.f);
    }
}

inline F32 materialRadius(Material kind)
{
    switch (kind)
    {
        case Material::HUD: return tokens.radius + 8.f;
        case Material::Dock: return tokens.radius + 3.f;
        case Material::Popover:
        case Material::Toast: return llclamp(tokens.radius - 4.f, 10.f, 20.f);
        default: return tokens.radius;
    }
}

inline bool contains(const LLRect& box, S32 x, S32 y, F32 radius, Shape style = Shape::Squircle)
{
    if (x < box.mLeft || x >= box.mRight || y < box.mBottom || y >= box.mTop) return false;
    radius = llmin(radius, llmin(box.getWidth(), box.getHeight()) * .5f);
    if (radius <= 0.f) return true;
    const F32 u = llmax(0.f, llmax(box.mLeft + radius - x, x - box.mRight + radius)) / radius;
    const F32 v = llmax(0.f, llmax(box.mBottom + radius - y, y - box.mTop + radius)) / radius;
    if (style == Shape::Bevel) return u + v <= 1.f;
    if (style != Shape::Squircle) return u*u + v*v <= 1.f;
    return u*u*u*u + v*v*v*v <= 1.f;
}

using CompassHit = bool (*)(const LLRect&, S32, S32);
inline CompassHit compassHit = nullptr;

inline void shape(const LLRect& bounds, F32 radius, const LLColor4& top, const LLColor4& bottom,
    LLTexture* texture = nullptr, const LLRectf& uv = LLRectf(0.f, 1.f, 1.f, 0.f), U32 textureName = 0,
    Shape style = Shape::Squircle)
{
    if (bounds.isEmpty()) return;
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 l = std::round(bounds.mLeft * sx) / sx, r = std::round(bounds.mRight * sx) / sx;
    const F32 b = std::round(bounds.mBottom * sy) / sy, t = std::round(bounds.mTop * sy) / sy;
    radius = llclamp(radius, 0.f, llmax(0.f, llmin(r-l, t-b) * .5f));
    constexpr S32 quarter = AurexaProfileDraw::circleSegments / 4;
    constexpr S32 step = 6, points = quarter / step + 1;
    struct Corner { F32 x, y, nx, ny; };
    const auto makeContour = [](Shape profile)
    {
        std::array<Corner, points * 4> out{};
        const auto& circle = AurexaProfileDraw::unitCircle();
        for (S32 i = 0; i < S32(out.size()); ++i)
        {
            const S32 corner = i / points;
            const auto& v = circle[corner * quarter + (i % points) * step];
            const F32 u = v.mV[VX], w = v.mV[VY];
            if (profile == Shape::Bevel)
            {
                const F32 length = std::abs(u) + std::abs(w);
                out[i] = {u / length, w / length, corner == 0 || corner == 3 ? 1.f : -1.f,
                    corner < 2 ? 1.f : -1.f};
            }
            else if (profile == Shape::Squircle)
            {
                const F32 x = std::copysign(std::sqrt(std::abs(u)), u);
                const F32 y = std::copysign(std::sqrt(std::abs(w)), w);
                out[i] = {x, y, x*x*x, y*y*y};
            }
            else out[i] = {u, w, u, w};
        }
        return out;
    };
    static const auto soft = makeContour(Shape::Rounded);
    static const auto smooth = makeContour(Shape::Squircle);
    static const auto bevel = makeContour(Shape::Bevel);
    const auto& contour = style == Shape::Bevel ? bevel : style == Shape::Squircle ? smooth : soft;
    AurexaProfileDraw::fillContour(bounds, top, bottom, S32(contour.size()), [&](S32 i)
    {
        const S32 corner = i / points;
        const auto& p = contour[i];
        const F32 nx = p.nx / sx, ny = p.ny / sy;
        const F32 length = std::sqrt(nx*nx + ny*ny);
        const F32 x = corner == 0 || corner == 3 ? r - radius : l + radius;
        const F32 y = corner < 2 ? t - radius : b + radius;
        return AurexaProfileDraw::EdgePoint{x + p.x * radius, y + p.y * radius, nx / length, ny / length};
    }, texture, uv, textureName);
}

inline void shape(const LLRect& bounds, F32 radius, const LLColor4& color)
{
    shape(bounds, radius, color, color);
}

inline void plate(const LLRect& bounds, F32 radius, const LLColor4& top, const LLColor4& bottom, Shape style)
{
    shape(bounds, radius, top, bottom, nullptr, LLRectf(0.f, 1.f, 1.f, 0.f), 0, style);
}

inline void stroke(const LLRect& box, std::initializer_list<std::array<F32, 2>> points)
{
    gGL.begin(LLRender::LINE_STRIP);
    for (const auto& p : points)
        gGL.vertex2f(box.mLeft + p[0] * box.getWidth(), box.mBottom + p[1] * box.getHeight());
    gGL.end();
}

// Original artwork in logical UI coordinates, shared by the window and HUD renderers.
inline void emblem(const LLRect& box, Motif motif, const LLColor4& color)
{
    if (box.isEmpty()) return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLUI::setLineWidth(1.35f);
    gGL.color4fv(color.mV);
    const auto line = [&](std::initializer_list<std::array<F32, 2>> path) { stroke(box, path); };
    switch (motif)
    {
        case Motif::Ice:
            line({{.5f,.04f},{.85f,.5f},{.5f,.96f},{.15f,.5f},{.5f,.04f},{.5f,.96f}});
            line({{.15f,.5f},{.85f,.5f}}); break;
        case Motif::Orbit:
            line({{.05f,.33f},{.19f,.64f},{.55f,.84f},{.83f,.81f},{.96f,.68f},{.8f,.38f},{.43f,.17f},{.14f,.2f},{.05f,.33f}});
            line({{.38f,.49f},{.53f,.64f},{.68f,.49f},{.53f,.34f},{.38f,.49f}}); break;
        case Motif::Graphite:
            line({{.12f,.25f},{.61f,.25f},{.9f,.53f}}); line({{.12f,.47f},{.61f,.47f},{.9f,.75f}}); break;
        case Motif::Horizon:
            line({{.05f,.33f},{.95f,.33f}}); line({{.23f,.42f},{.3f,.64f},{.5f,.76f},{.7f,.64f},{.77f,.42f}});
            line({{.25f,.16f},{.75f,.16f}}); break;
        case Motif::Sprout:
            line({{.48f,.12f},{.48f,.49f},{.7f,.82f},{.93f,.85f},{.81f,.58f},{.48f,.49f},{.21f,.56f},{.08f,.78f},{.32f,.74f},{.48f,.49f}}); break;
        case Motif::Paper:
            line({{.22f,.09f},{.22f,.9f},{.61f,.9f},{.81f,.7f},{.81f,.09f},{.22f,.09f}});
            line({{.61f,.9f},{.61f,.7f},{.81f,.7f}}); line({{.35f,.42f},{.68f,.42f}}); break;
        case Motif::Ribbon:
            line({{.5f,.53f},{.12f,.79f},{.12f,.34f},{.5f,.53f},{.88f,.79f},{.88f,.34f},{.5f,.53f},{.29f,.13f}});
            line({{.5f,.53f},{.72f,.13f}}); break;
        case Motif::Nightshade:
            line({{.1f,.28f},{.26f,.72f},{.43f,.6f},{.5f,.89f},{.59f,.59f},{.75f,.72f},{.9f,.28f},{.5f,.12f},{.1f,.28f}}); break;
        case Motif::Sterling:
            line({{.07f,.49f},{.5f,.91f},{.93f,.49f},{.5f,.07f},{.07f,.49f}});
            line({{.28f,.49f},{.5f,.7f},{.72f,.49f},{.5f,.28f},{.28f,.49f}}); break;
        case Motif::Matte:
            line({{.25f,.2f},{.25f,.75f},{.75f,.75f},{.75f,.2f},{.25f,.2f}}); break;
        case Motif::Fold:
            line({{.12f,.16f},{.12f,.81f},{.87f,.81f},{.87f,.48f},{.53f,.16f},{.12f,.16f}});
            line({{.53f,.16f},{.53f,.48f},{.87f,.48f}}); break;
        case Motif::Modern:
            line({{.1f,.19f},{.48f,.81f},{.9f,.81f}}); line({{.43f,.19f},{.73f,.64f},{.9f,.64f}}); break;
        case Motif::Prism:
            line({{.15f,.27f},{.51f,.87f},{.88f,.27f},{.15f,.27f},{.51f,.52f},{.51f,.87f}});
            line({{.51f,.52f},{.88f,.27f}}); break;
        case Motif::Y2K:
            line({{.08f,.43f},{.24f,.67f},{.65f,.82f},{.89f,.66f},{.9f,.42f},{.63f,.23f},{.22f,.24f},{.08f,.43f}});
            line({{.48f,.17f},{.62f,.88f}}); line({{.18f,.5f},{.86f,.55f}}); break;
        case Motif::Life:
            line({{.5f,.95f},{.78f,.56f},{.5f,.07f},{.22f,.56f},{.5f,.95f},{.5f,.07f}});
            line({{.22f,.56f},{.78f,.56f}}); break;
        case Motif::Desktop:
            line({{.08f,.2f},{.3f,.38f},{.6f,.42f},{.91f,.7f}});
            line({{.08f,.41f},{.32f,.59f},{.58f,.63f},{.91f,.89f}}); break;
        case Motif::Cafe:
            line({{.16f,.56f},{.67f,.56f},{.64f,.29f},{.54f,.17f},{.28f,.17f},{.19f,.28f},{.16f,.56f}});
            line({{.68f,.52f},{.89f,.5f},{.88f,.37f},{.66f,.34f}});
            line({{.37f,.65f},{.46f,.77f},{.4f,.9f}}); break;
        case Motif::Mica:
            line({{.08f,.19f},{.08f,.64f},{.66f,.92f},{.94f,.7f},{.94f,.29f},{.34f,.07f},{.08f,.19f}});
            line({{.08f,.64f},{.34f,.48f},{.94f,.7f}}); line({{.34f,.48f},{.34f,.07f}}); break;
        case Motif::Paw:
            line({{.19f,.26f},{.23f,.39f},{.43f,.57f},{.6f,.57f},{.78f,.39f},{.82f,.26f},{.7f,.14f},{.49f,.2f},{.31f,.14f},{.19f,.26f}});
            line({{.14f,.52f},{.08f,.66f},{.17f,.73f},{.24f,.6f},{.14f,.52f}});
            line({{.34f,.67f},{.3f,.84f},{.43f,.88f},{.45f,.71f},{.34f,.67f}});
            line({{.57f,.71f},{.6f,.88f},{.73f,.84f},{.68f,.67f},{.57f,.71f}});
            line({{.79f,.59f},{.88f,.73f},{.96f,.66f},{.9f,.52f},{.79f,.59f}}); break;
        case Motif::Keepsake:
            line({{.5f,.5f},{.2f,.75f},{.1f,.67f},{.1f,.34f},{.2f,.27f},{.5f,.5f},{.8f,.75f},{.9f,.67f},{.9f,.34f},{.8f,.27f},{.5f,.5f}});
            line({{.4f,.4f},{.5f,.31f},{.6f,.4f},{.5f,.58f},{.4f,.4f}}); break;
        case Motif::Jewel:
            line({{.06f,.62f},{.27f,.84f},{.74f,.84f},{.94f,.62f},{.5f,.11f},{.06f,.62f},{.94f,.62f}});
            line({{.27f,.84f},{.38f,.62f},{.5f,.11f},{.62f,.62f},{.74f,.84f}}); break;
        case Motif::Gothic:
            line({{.12f,.14f},{.12f,.47f},{.27f,.7f},{.5f,.93f},{.73f,.7f},{.88f,.47f},{.88f,.14f}});
            line({{.29f,.14f},{.29f,.44f},{.5f,.71f},{.71f,.44f},{.71f,.14f}});
            line({{.5f,.72f},{.5f,.14f}}); break;
        case Motif::Vinyl:
            line({{.1f,.5f},{.22f,.76f},{.5f,.88f},{.76f,.76f},{.9f,.5f},{.76f,.24f},{.5f,.12f},{.22f,.24f},{.1f,.5f}});
            line({{.25f,.5f},{.34f,.67f},{.52f,.74f}}); line({{.5f,.36f},{.63f,.5f},{.5f,.64f},{.37f,.5f},{.5f,.36f}}); break;
        case Motif::Sakura:
            line({{.5f,.52f},{.31f,.72f},{.39f,.92f},{.5f,.84f},{.61f,.92f},{.69f,.72f},{.5f,.52f},{.85f,.63f},{.94f,.48f},{.74f,.39f},{.5f,.52f},{.61f,.22f},{.5f,.11f},{.39f,.22f},{.5f,.52f},{.26f,.39f},{.06f,.48f},{.15f,.63f},{.5f,.52f}}); break;
        case Motif::Velvet:
            line({{.08f,.61f},{.25f,.79f},{.49f,.65f},{.74f,.79f},{.91f,.61f},{.8f,.44f},{.49f,.18f},{.19f,.44f},{.08f,.61f}});
            line({{.19f,.44f},{.49f,.54f},{.8f,.44f}}); break;
        case Motif::Signal:
            line({{.04f,.38f},{.28f,.38f},{.38f,.75f},{.49f,.2f},{.61f,.63f},{.69f,.38f},{.96f,.38f}});
            line({{.17f,.75f},{.28f,.75f}}); line({{.75f,.19f},{.87f,.19f}}); break;
        case Motif::Tide:
            line({{.04f,.37f},{.18f,.35f},{.37f,.56f},{.57f,.72f},{.79f,.68f},{.92f,.52f},{.73f,.58f},{.53f,.4f},{.5f,.26f},{.64f,.2f},{.95f,.24f}}); break;
        case Motif::Circuit:
            line({{.08f,.24f},{.37f,.24f},{.57f,.46f},{.78f,.46f},{.78f,.74f},{.57f,.74f},{.57f,.46f}});
            line({{.08f,.45f},{.29f,.45f},{.43f,.64f},{.43f,.85f},{.69f,.85f}}); break;
        case Motif::Breeze:
            line({{.08f,.39f},{.7f,.39f},{.86f,.53f},{.84f,.69f},{.7f,.76f},{.56f,.69f}});
            line({{.21f,.23f},{.6f,.23f},{.75f,.13f}}); line({{.19f,.55f},{.44f,.55f}}); break;
        case Motif::Dreem:
            line({{.47f,.15f},{.55f,.43f},{.8f,.53f},{.55f,.63f},{.47f,.89f},{.37f,.63f},{.11f,.53f},{.37f,.43f},{.47f,.15f}});
            line({{.82f,.22f},{.82f,.38f}}); line({{.74f,.3f},{.9f,.3f}}); break;
        case Motif::Moon:
            line({{.67f,.85f},{.43f,.79f},{.28f,.57f},{.29f,.36f},{.44f,.2f},{.71f,.17f},{.54f,.1f},{.28f,.13f},{.09f,.32f},{.07f,.56f},{.24f,.8f},{.48f,.9f},{.67f,.85f}});
            line({{.62f,.56f},{.7f,.61f},{.78f,.54f},{.86f,.61f},{.94f,.56f}}); break;
        case Motif::Film:
            line({{.09f,.25f},{.09f,.75f},{.91f,.75f},{.91f,.25f},{.09f,.25f}});
            line({{.33f,.25f},{.33f,.75f}}); line({{.67f,.25f},{.67f,.75f}}); break;
    }
    LLUI::setLineWidth(1.f);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

inline F32 artworkPulse()
{
    if (!tokens.premium || !tokens.premiumMotion || tokens.reduceMotion || !gFocusMgr.getAppHasFocus()) return 0.f;
    return .5f + .5f * std::sin(F32(LLFrameTimer::getElapsedSeconds()) * 1.35f);
}

inline LLColor4 materialTint(Material kind)
{
    return AurexaProfileDraw::mix(tokens.surface, tokens.accent, recipes[static_cast<size_t>(kind)].tint);
}

// The viewer supplies the scene sampler only during the native 2D UI pass.
using SceneSampler = bool (*)(const LLRect&, F32, F32, F32, F32, F32);
inline SceneSampler sampleScene = nullptr;

inline void surface(const LLRect& bounds, Material kind, F32 alpha, bool focused = false, F32 radius = -1.f)
{
    if (bounds.getWidth() < 3 || bounds.getHeight() < 3) return;
    const auto& recipe = recipes[static_cast<size_t>(kind)];
    const F32 curve = radius < 0.f ? materialRadius(kind) : radius;
    LLColor4 tint = materialTint(kind);
    if (kind == Material::HUD && tokens.premium && tokens.premiumMotion && !tokens.reduceMotion && gFocusMgr.getAppHasFocus())
    {
        const F32 shimmer = .018f + .012f * std::sin(F32(LLFrameTimer::getElapsedSeconds()) * .8f);
        tint = AurexaProfileDraw::mix(tint, tokens.accent, shimmer);
    }
    LLRect inner(bounds);
    inner.stretch(-1);
    if (inner.isEmpty()) return;
    if (kind != Material::HUD && kind != Material::Sidebar)
    {
        LLRect shadow(bounds);
        shadow.translate(0, -3);
        shadow.stretch(2);
        shape(shadow, curve + 2.f, LLColor4::black % (.09f * alpha));
        shadow.stretch(2);
        shape(shadow, curve + 4.f, LLColor4::black % (.05f * alpha));
    }
    const Shape profile = kind == Material::Dock ? tokens.themeShape : Shape::Squircle;
    const bool glass = !skipMotionBlur && !tokens.reduceTransparency && tokens.finish != Finish::Solid && sampleScene &&
        profile == Shape::Squircle;
    const LLColor4 line = AurexaProfileDraw::mix(tint, focused ? tokens.accent : tokens.edge,
        focused ? .55f : recipe.border);
    plate(bounds, curve, line % alpha, line % alpha, profile);
    F32 coverage = 1.f;
    if (glass)
    {
        coverage = llmax(tokens.increaseContrast ? .97f : .89f, recipe.opacity);
        if (tokens.finish == Finish::Satin) coverage = llmax(.96f, coverage);
        if (!sampleScene(inner, llmax(0.f, curve - 1.f), recipe.blur, recipe.saturation, recipe.grain, alpha))
            coverage = 1.f;
    }
    const F32 relief = kind == Material::Dock ? .10f : .04f;
    const auto top = AurexaProfileDraw::mix(tint, tokens.dark ? tokens.accent : LLColor4::white,
        recipe.highlight + relief);
    const auto bottom = AurexaProfileDraw::mix(tint, tokens.dark ? LLColor4::black : tokens.accent, relief);
    plate(inner, llmax(0.f, curve - 1.f), top % (alpha * coverage), bottom % (alpha * coverage), profile);
    if ((kind == Material::Window || kind == Material::Sheet) && bounds.getWidth() > 260 && bounds.getHeight() > 130)
    {
        const S32 y = bounds.mBottom + 5;
        const auto art = tokens.accent % (alpha * (.41f + .18f * artworkPulse()));
        emblem(LLRect(bounds.mLeft + 13, y + 15, bounds.mLeft + 34, y), tokens.motif, art);
        emblem(LLRect(bounds.mRight - 34, y + 15, bounds.mRight - 13, y), tokens.motif, art);
    }
}

inline void dock(const LLRect& controls, const LLRect& clip, F32 alpha, bool horizontal, bool artwork = true)
{
    if (controls.isEmpty() || alpha <= 0.f) return;
    LLRect bounds(controls);
    bounds.stretch(5);
    const S32 cap = 19;
    if (artwork)
    {
        if (horizontal) { bounds.mLeft -= cap; bounds.mRight += cap; }
        else { bounds.mTop += cap; bounds.mBottom -= cap; }
    }
    bounds.intersectWith(clip);
    if (bounds.getWidth() < 3 || bounds.getHeight() < 3) return;
    surface(bounds, Material::Dock, alpha);
    if (!artwork) return;

    const F32 pulse = artworkPulse();
    const auto art = tokens.accent % (alpha * (.72f + .22f * pulse));
    const auto capMark = [&](S32 x, S32 y)
    {
        const LLRect mark(x - 8, y + 8, x + 8, y - 8);
        if (bounds.pointInRect(mark.mLeft + 2, mark.mBottom + 2) &&
            bounds.pointInRect(mark.mRight - 2, mark.mTop - 2))
            emblem(mark, tokens.motif, art);
    };
    if (horizontal)
    {
        if (controls.mLeft - bounds.mLeft >= cap) capMark(controls.mLeft - 11, controls.getCenterY());
        if (bounds.mRight - controls.mRight >= cap) capMark(controls.mRight + 11, controls.getCenterY());
    }
    else
    {
        if (bounds.mTop - controls.mTop >= cap) capMark(controls.getCenterX(), controls.mTop + 11);
        if (controls.mBottom - bounds.mBottom >= cap) capMark(controls.getCenterX(), controls.mBottom - 11);
    }
    if (tokens.motif == Motif::Film)
    {
        const S32 length = horizontal ? controls.getWidth() : controls.getHeight();
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4fv(art.mV);
        gGL.begin(LLRender::TRIANGLES);
        const auto hole = [](S32 left, S32 bottom, S32 width, S32 height)
        {
            gGL.vertex2i(left, bottom);
            gGL.vertex2i(left + width, bottom);
            gGL.vertex2i(left + width, bottom + height);
            gGL.vertex2i(left, bottom);
            gGL.vertex2i(left + width, bottom + height);
            gGL.vertex2i(left, bottom + height);
        };
        for (S32 offset = 6; offset < length - 4; offset += 11)
        {
            if (horizontal)
            {
                const S32 x = controls.mLeft + offset;
                if (bounds.mTop > controls.mTop + 2) hole(x, bounds.mTop - 3, 4, 2);
                if (bounds.mBottom < controls.mBottom - 2) hole(x, bounds.mBottom + 1, 4, 2);
            }
            else
            {
                const S32 y = controls.mBottom + offset;
                if (y < bounds.mBottom + 5 || y + 4 > bounds.mTop - 5) continue;
                if (bounds.mLeft < controls.mLeft - 2) hole(bounds.mLeft + 1, y, 2, 4);
                if (bounds.mRight > controls.mRight + 2) hole(bounds.mRight - 3, y, 2, 4);
            }
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    }
}

inline Role role(std::string_view name)
{
    if (name.empty() || name == "auto") return Role::Auto;
    if (name == "native") return Role::Native;
    if (name == "primary") return Role::Primary;
    if (name == "tertiary") return Role::Tertiary;
    if (name == "destructive") return Role::Destructive;
    if (name == "icon") return Role::Icon;
    if (name == "toolbar") return Role::Toolbar;
    if (name == "hit") return Role::HitOnly;
    if (name == "compass") return Role::Compass;
    return Role::Secondary;
}

inline LLColor4 buttonInk(Role role, bool selected, bool enabled)
{
    if (!enabled) return tokens.muted;
    if (role == Role::Destructive) return readable(tokens.danger, tokens.surface, 4.5f);
    if (selected || role == Role::Primary) return tokens.onAccent;
    return tokens.ink;
}

inline void button(const LLRect& bounds, Role role, F32 alpha, bool selected, bool pressed,
    bool focused, F32 hover, bool active = true)
{
    if (bounds.isEmpty()) return;
    hover = active ? llclamp(hover, 0.f, 1.f) : 0.f;
    const F32 radius = controlRadius(bounds);
    const bool emphasized = active && (selected || role == Role::Primary);
    const bool quiet = role == Role::Tertiary || role == Role::Icon;
    const bool toolbar = role == Role::Toolbar;
    LLRect inner(bounds);
    if (pressed && !tokens.reduceMotion && bounds.getHeight() > 30) inner.stretch(-1);
    if (!quiet || emphasized || hover > .01f || pressed || focused)
    {
        const LLColor4 accent = role == Role::Destructive ? tokens.danger : tokens.accent;
        const F32 resting = tokens.motif == Motif::Matte ? .025f : toolbar ? .12f : .08f;
        const LLColor4 fill = emphasized ? tokens.accent : AurexaProfileDraw::mix(tokens.surface,
            active ? accent : tokens.muted, active ? resting + hover * .12f + (pressed ? .09f : 0.f) : .045f);
        const LLColor4 top = AurexaProfileDraw::mix(fill, tokens.ink,
            emphasized ? 0.f : (toolbar ? .055f : .025f) + hover * .035f);
        const LLColor4 border = focused ? (emphasized ? tokens.onAccent : tokens.accent) : AurexaProfileDraw::mix(fill, tokens.edge,
            tokens.increaseContrast ? .65f : toolbar ? .49f : .30f);
        plate(inner, radius, border % alpha, border % alpha, tokens.shape);
        inner.stretch(focused ? -2 : -1);
        plate(inner, llmax(0.f, radius - (focused ? 2.f : 1.f)), top % alpha, fill % alpha, tokens.shape);
    }
}

inline void glyph(Glyph mark, const LLRect& bounds, const LLColor4& color)
{
    const S32 size = llmin(bounds.getWidth(), bounds.getHeight(), 22);
    if (size < 4 || mark == Glyph::None) return;
    const S32 x = bounds.getCenterX(), y = bounds.getCenterY();
    const LLRect box(x - size / 2, y + (size + 1) / 2, x + (size + 1) / 2, y - size / 2);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLUI::setLineWidth(tokens.increaseContrast ? 2.f : 1.55f);
    gGL.color4fv(color.mV);
    const auto line = [&](std::initializer_list<std::array<F32, 2>> p) { stroke(box, p); };
    switch (mark)
    {
        case Glyph::Close: line({{.23f,.23f},{.77f,.77f}}); line({{.77f,.23f},{.23f,.77f}}); break;
        case Glyph::Minimize: line({{.20f,.50f},{.80f,.50f}}); break;
        case Glyph::Restore: line({{.20f,.57f},{.20f,.82f},{.44f,.82f}}); line({{.80f,.43f},{.80f,.18f},{.56f,.18f}}); break;
        case Glyph::Dock: line({{.14f,.20f},{.86f,.20f}}); line({{.50f,.82f},{.50f,.38f},{.26f,.59f}}); line({{.50f,.38f},{.74f,.59f}}); break;
        case Glyph::Undock: line({{.14f,.20f},{.86f,.20f}}); line({{.50f,.38f},{.50f,.82f},{.26f,.61f}}); line({{.50f,.82f},{.74f,.61f}}); break;
        case Glyph::Help: line({{.25f,.67f},{.33f,.82f},{.60f,.82f},{.74f,.67f},{.72f,.56f},{.52f,.43f},{.52f,.33f}}); line({{.52f,.17f},{.53f,.17f}}); break;
        case Glyph::Chat: line({{.15f,.25f},{.15f,.78f},{.85f,.78f},{.85f,.32f},{.44f,.32f},{.15f,.17f},{.15f,.25f}}); line({{.31f,.57f},{.68f,.57f}}); break;
        case Glyph::People: line({{.11f,.18f},{.11f,.35f},{.25f,.49f},{.53f,.49f},{.67f,.35f},{.67f,.18f}}); line({{.25f,.61f},{.24f,.75f},{.37f,.86f},{.51f,.75f},{.51f,.61f},{.37f,.56f},{.25f,.61f}}); line({{.64f,.76f},{.75f,.81f},{.86f,.69f},{.81f,.58f}}); line({{.73f,.49f},{.89f,.35f},{.89f,.19f}}); break;
        case Glyph::Inventory: line({{.12f,.24f},{.12f,.75f},{.37f,.75f},{.47f,.65f},{.88f,.65f},{.88f,.24f},{.12f,.24f}}); break;
        case Glyph::Snapshot:
        case Glyph::Camera: line({{.11f,.23f},{.11f,.70f},{.33f,.70f},{.39f,.81f},{.61f,.81f},{.67f,.70f},{.89f,.70f},{.89f,.23f},{.11f,.23f}}); line({{.37f,.43f},{.41f,.57f},{.56f,.60f},{.64f,.49f},{.59f,.37f},{.44f,.36f},{.37f,.43f}}); break;
        case Glyph::Search: line({{.23f,.49f},{.16f,.60f},{.20f,.75f},{.34f,.84f},{.50f,.82f},{.61f,.70f},{.61f,.55f},{.49f,.43f},{.35f,.42f},{.23f,.49f}}); line({{.54f,.47f},{.83f,.18f}}); break;
        case Glyph::Map: line({{.11f,.21f},{.11f,.72f},{.36f,.81f},{.61f,.71f},{.88f,.80f},{.88f,.29f},{.61f,.20f},{.36f,.30f},{.11f,.21f}}); line({{.36f,.30f},{.36f,.81f}}); line({{.61f,.20f},{.61f,.71f}}); break;
        case Glyph::Settings: line({{.25f,.17f},{.25f,.84f}}); line({{.50f,.17f},{.50f,.84f}}); line({{.75f,.17f},{.75f,.84f}}); line({{.14f,.62f},{.36f,.62f}}); line({{.39f,.38f},{.61f,.38f}}); line({{.64f,.57f},{.86f,.57f}}); break;
        case Glyph::Voice: line({{.37f,.72f},{.37f,.47f},{.43f,.38f},{.57f,.38f},{.63f,.47f},{.63f,.72f},{.58f,.81f},{.42f,.81f},{.37f,.72f}}); line({{.23f,.48f},{.27f,.35f},{.40f,.25f},{.60f,.25f},{.73f,.35f},{.77f,.48f}}); line({{.50f,.25f},{.50f,.11f}}); break;
        case Glyph::Location: line({{.50f,.13f},{.21f,.53f},{.21f,.68f},{.34f,.81f},{.66f,.81f},{.79f,.68f},{.79f,.53f},{.50f,.13f}}); line({{.42f,.60f},{.58f,.60f}}); break;
        case Glyph::Move: line({{.16f,.50f},{.84f,.50f}}); line({{.50f,.16f},{.50f,.84f}}); line({{.34f,.68f},{.50f,.84f},{.66f,.68f}}); line({{.34f,.32f},{.50f,.16f},{.66f,.32f}}); break;
        case Glyph::Shop: line({{.16f,.20f},{.24f,.68f},{.76f,.68f},{.84f,.20f},{.16f,.20f}}); line({{.36f,.61f},{.36f,.78f},{.43f,.86f},{.57f,.86f},{.64f,.78f},{.64f,.61f}}); break;
        case Glyph::World: line({{.18f,.50f},{.25f,.73f},{.50f,.84f},{.75f,.73f},{.82f,.50f},{.75f,.27f},{.50f,.16f},{.25f,.27f},{.18f,.50f},{.82f,.50f}}); line({{.50f,.16f},{.38f,.50f},{.50f,.84f},{.62f,.50f},{.50f,.16f}}); break;
        case Glyph::Home: line({{.12f,.52f},{.50f,.84f},{.88f,.52f}}); line({{.23f,.56f},{.23f,.21f},{.77f,.21f},{.77f,.56f}}); break;
        case Glyph::Back: line({{.78f,.50f},{.22f,.50f},{.46f,.74f}}); line({{.22f,.50f},{.46f,.26f}}); break;
        case Glyph::Forward: line({{.22f,.50f},{.78f,.50f},{.54f,.74f}}); line({{.78f,.50f},{.54f,.26f}}); break;
        case Glyph::More: line({{.23f,.50f},{.29f,.50f}}); line({{.47f,.50f},{.53f,.50f}}); line({{.71f,.50f},{.77f,.50f}}); break;
        default: break;
    }
    LLUI::setLineWidth(1.f);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}
