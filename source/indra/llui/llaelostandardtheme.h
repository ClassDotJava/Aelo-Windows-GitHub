/** The free themes: each one's colours, corners, artwork and material, and the
 * few surfaces windows, fields, buttons and docks are drawn from.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <optional>
#include "llaeloappearance.h"
#include "llaelofluid.h"
#include "llaelotileicons.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"

namespace AeloStandard
{
enum class Corners { Theme, Square, Round };

// How a title strip is signed: a hairline, road markings, the double rim of a
// plate, two colours side by side, or stitching.
enum class Trim { Line, Road, Rim, Duo, Stitch };
// Tools sit on tiles in many colours, on tiles in the theme's own, or on nothing.
enum class Tools { Colours, Tiles, Bare };

struct Craft
{
    std::string_view id;
    const char* mark;               // the theme's own sign: one fine line on a 24 unit grid
    U32 head;                       // the title strip; the window's own colour makes it one piece
    U32 tone;                       // buttons and cards; 0 is a step towards the ink
    U32 trim;                       // the second colour: icons and signs, never text
    Trim line;
    Tools tools;
    AeloAppearance::Shape control;
    bool glass = false;             // a little of the world shows through
};

inline constexpr std::array crafts{
    Craft{"aelo_midnight", "M20 14.5Q18.3 15.3 16.5 15.3Q8.7 15.3 8.7 7.5Q8.7 5.6 9.5 4Q4 6 4 12Q4 20 12 20Q18 20 20 14.5Z",
        0x101727, 0, 0x88B6FF, Trim::Line, Tools::Colours, AeloAppearance::Shape::Rounded},
    Craft{"aelo_daylight", "M16 12C16 14.2 14.2 16 12 16S8 14.2 8 12S9.8 8 12 8S16 9.8 16 12ZM12 2.5V5M12 19V21.5M2.5 12H5M19 12H21.5M5.3 5.3L7 7M17 17L18.7 18.7M5.3 18.7L7 17M17 7L18.7 5.3",
        0xF0F6FF, 0, 0x22519A, Trim::Line, Tools::Colours, AeloAppearance::Shape::Rounded},
    Craft{"night_drive", "M4.5 17Q3.5 15 3.5 13Q3.5 4.5 12 4.5Q20.5 4.5 20.5 13Q20.5 15 19.5 17M11.5 14.5L16 9",
        0x17161A, 0, 0xFFB066, Trim::Road, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"porcelain", "M12 10Q8.5 8.5 8.5 6Q8.5 3.5 12 3.5Q15.5 3.5 15.5 6Q15.5 8.5 12 10ZM14 12Q15.5 8.5 18 8.5Q20.5 8.5 20.5 12Q20.5 15.5 18 15.5Q15.5 15.5 14 12ZM12 14Q15.5 15.5 15.5 18Q15.5 20.5 12 20.5Q8.5 20.5 8.5 18Q8.5 15.5 12 14ZM10 12Q8.5 15.5 6 15.5Q3.5 15.5 3.5 12Q3.5 8.5 6 8.5Q8.5 8.5 10 12Z",
        0xFCFBF8, 0xEBF0F8, 0x8DAEE3, Trim::Rim, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"dashboard", "M20.5 12C20.5 16.7 16.7 20.5 12 20.5S3.5 16.7 3.5 12S7.3 3.5 12 3.5S20.5 7.3 20.5 12ZM12 3.5V20.5M12 8H19.4M12 12H20.5M12 16H19.4",
        0x1B1D20, 0, 0x8B95A1, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"white_matte", "M12 4L21 8.7L12 13.4L3 8.7L12 4ZM3 12.9L12 17.6L21 12.9M3 17L12 21.7L21 17",
        0xFAF9F6, 0, 0xA9A598, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"modern", "M3.5 18.5Q3.5 8.5 12 8.5Q20.5 8.5 20.5 18.5M8 18.5Q8 13.2 12 13.2Q16 13.2 16 18.5M12 2.8V5M4.8 5.6L6.2 7.2M19.2 5.6L17.8 7.2",
        0x0E2024, 0, 0x5DE0C7, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"glass", "M4.5 14.5L14.5 4.5M9.5 19.5L19.5 9.5",
        0x10222E, 0x1E3644, 0x8FDDF7, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Capsule, true},
    Craft{"y2k", "M12 3Q12.8 11.2 21 12Q12.8 12.8 12 21Q11.2 12.8 3 12Q11.2 11.2 12 3Z",
        0x17132B, 0x282145, 0xFF8FD8, Trim::Duo, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"sims", "M12 2.5L18 11L12 21.5L6 11L12 2.5ZM6 11L12 13.5L18 11M12 13.5V21.5",
        0xE4F2DA, 0xE9F4E1, 0x7CC58B, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Capsule},
    Craft{"macos", "M3 11Q7.5 5 12 9Q16.5 13 21 7M3 17Q7.5 11 12 15Q16.5 19 21 13",
        0xECEEF2, 0xE9ECF1, 0x5F98EA, Trim::Line, Tools::Colours, AeloAppearance::Shape::Rounded, true},
    Craft{"lofi", "M5 10H16V14.5Q16 19 11.5 19H9.5Q5 19 5 14.5V10ZM16 11.5H17.5Q20 11.5 20 13.5Q20 15.5 17.5 15.5H16M10.5 7Q9.2 5.7 10.5 4.3",
        0xFAF4EA, 0xF1E6D6, 0xD39A6A, Trim::Stitch, Tools::Tiles, AeloAppearance::Shape::Rounded},
    Craft{"windows11", "M4 10Q4 8 6 8H13Q15 8 15 10V17Q15 19 13 19H6Q4 19 4 17V10ZM9 4.5H17Q19.5 4.5 19.5 7V14.5",
        0xECF1FA, 0xE6ECF7, 0x79A9F2, Trim::Line, Tools::Bare, AeloAppearance::Shape::Rounded},
    Craft{"pupcore", "M12 12Q15 12 17 15.5Q18.5 19.5 15 19.5Q13.5 19.5 12 19Q10.5 19.5 9 19.5Q5.5 19.5 7 15.5Q9 12 12 12ZM4.8 10.6L5.3 11.8M9 5.8L9.2 7.5M15 5.8L14.8 7.5M19.2 10.6L18.7 11.8",
        0xFDE6EC, 0xFCE9EE, 0xF094B2, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Capsule},
    Craft{"cutecore", "M10.5 10.5L5 7.2Q3.5 6.6 3.5 8.5V15.5Q3.5 17.4 5 16.8L10.5 13.5M13.5 10.5L19 7.2Q20.5 6.6 20.5 8.5V15.5Q20.5 17.4 19 16.8L13.5 13.5M10.5 10H13.5V14H10.5V10Z",
        0xEEE4FC, 0xF1E9FC, 0xBD97EC, Trim::Line, Tools::Tiles, AeloAppearance::Shape::Rounded},
};

// How a theme moves: its speed, how far it overshoots, what a press sets off,
// and how much an icon grows under the pointer and leans when it is pushed.
enum class Press { Ripple, Sweep, Rings, Paws, Hearts };
struct Motion
{
    std::string_view id;
    F32 pace, bounce;
    Press press;
    F32 swell, lean;
};
inline constexpr Motion plainMotion{"", 1.f, 0.f, Press::Ripple, .07f, 7.f};
inline constexpr std::array motions{
    Motion{"night_drive", 1.35f, 0.f, Press::Sweep, .06f, 5.f},   // quick; headlights pass over
    Motion{"porcelain", .80f, 0.f, Press::Rings, .06f, 3.f},      // calm; rings in still water
    Motion{"glass", .88f, 0.f, Press::Sweep, .08f, 3.f},          // light slides across the pane
    Motion{"y2k", 1.15f, .12f, Press::Sweep, .10f, 6.f},          // quick, with a little spring
    Motion{"sims", 1.05f, .10f, Press::Rings, .09f, 4.f},         // fresh; rings on a pond
    Motion{"macos", .95f, .06f, Press::Ripple, .18f, 0.f},        // the dock's icons rise under the pointer
    Motion{"lofi", .72f, 0.f, Press::Rings, .07f, 4.f},           // unhurried; a drop in warm coffee
    Motion{"windows11", 1.20f, 0.f, Press::Ripple, .05f, 0.f},    // brisk and exact
    Motion{"pupcore", 1.f, .16f, Press::Paws, .10f, 7.f},         // playful; a paw print or two
    Motion{"cutecore", .95f, .14f, Press::Hearts, .09f, 6.f},     // soft; small hearts
};
inline const Motion& motionFor(std::string_view id)
{
    for (const auto& motion : motions)
        if (motion.id == id) return motion;
    return plainMotion;
}

inline const Craft& craftFor(std::string_view id)
{
    for (const auto& craft : crafts)
        if (craft.id == id) return craft;
    return crafts.front();
}

struct Look
{
    LLColor4 surface, side, raised, hover, line, ink, muted, accent, onAccent, soft;
    F32 radius = 12.f;
    bool dark = true;
    bool glass = false; // a little of the world shows through
    LLColor4 head, rim, trim;
    AeloAppearance::Shape control = AeloAppearance::Shape::Rounded;
    const Craft* craft = &crafts.front();
    const Motion* motion = &plainMotion;
};

inline bool light(std::string_view id)
{
    for (const std::string_view name : {"aelo_daylight", "white_matte", "sims", "macos", "windows11", "lofi",
            "pupcore", "cutecore", "porcelain"})
        if (id == name) return true;
    return false;
}

// Every free theme is flat: plain colours without shading or shine, where a
// step of tone tells the pieces apart. Words and the accent are checked on all of them.
inline Look derive(const LLColor4& surface, const LLColor4& ink, const LLColor4& accent, F32 radius, const Craft& craft)
{
    using AurexaProfileDraw::mix;
    using AeloAppearance::contrast;
    Look look;
    look.craft = &craft;
    look.surface = surface;
    look.ink = ink;
    look.radius = radius;
    look.dark = AeloAppearance::luminance(surface) < .2f;
    look.raised = craft.tone ? AeloAppearance::rgb(craft.tone) : mix(surface, ink, look.dark ? .095f : .065f);
    look.side = look.dark ? mix(surface, LLColor4::black, .24f) : craft.tone ? mix(surface, look.raised, .62f) : mix(surface, ink, .045f);
    look.hover = mix(look.raised, ink, look.dark ? .06f : .05f);
    look.line = mix(surface, ink, .17f);
    look.rim = mix(surface, ink, look.dark ? .16f : .13f);
    look.head = AeloAppearance::rgb(craft.head);
    const auto lowest = [&look](const LLColor4& color)
    {
        F32 least = 21.f;
        for (const auto& tone : {look.surface, look.side, look.raised, look.hover, look.soft, look.head})
            least = llmin(least, contrast(color, tone));
        return least;
    };
    look.accent = accent;
    look.soft = mix(surface, accent, look.dark ? .20f : .13f);
    // A colour someone picked may be too close to the theme: move it towards the ink.
    for (S32 step = 0; step < 16 && lowest(look.accent) < 4.5f; ++step)
    {
        look.accent = mix(look.accent, ink, .12f);
        look.soft = mix(surface, look.accent, look.dark ? .20f : .13f);
    }
    look.muted = mix(surface, ink, look.dark ? .70f : .75f);
    for (S32 step = 0; step < 16 && lowest(look.muted) < 4.6f; ++step) look.muted = mix(look.muted, ink, .1f);
    const LLColor4 deep = look.dark ? mix(LLColor4::black, surface, .5f) : LLColor4(.067f, .067f, .067f, 1.f);
    look.onAccent = contrast(LLColor4::white, look.accent) >= contrast(deep, look.accent) ? LLColor4::white : deep;
    look.trim = AeloAppearance::rgb(craft.trim);
    return look;
}

inline LLColor4 themeAccent(std::string_view id)
{
    const auto& theme = AeloAppearance::standardTheme(id);
    return AeloAppearance::rgb(light(id) ? theme.lightAccent : theme.darkAccent);
}

inline Look forTheme(std::string_view id, const LLColor4& accent, Corners corners = Corners::Theme)
{
    const auto& theme = AeloAppearance::standardTheme(id);
    const bool bright = light(id);
    const F32 radius = corners == Corners::Square ? 2.f : corners == Corners::Round ? 18.f : theme.radius;
    const auto& craft = craftFor(id);
    auto look = derive(AeloAppearance::rgb(bright ? theme.light : theme.dark),
        AeloAppearance::rgb(bright ? theme.lightInk : theme.darkInk), accent, radius, craft);
    look.glass = craft.glass;
    look.motion = &motionFor(id);
    look.control = craft.control;
    // A colour someone picked reaches the second colour too, not only the buttons.
    const auto own = themeAccent(id);
    if (std::abs(own.mV[0] - accent.mV[0]) + std::abs(own.mV[1] - accent.mV[1]) + std::abs(own.mV[2] - accent.mV[2]) > .02f)
        look.trim = AurexaProfileDraw::mix(look.accent, look.surface, .30f);
    return look;
}

inline Look look = forTheme("aelo_midnight", themeAccent("aelo_midnight"));

using AeloFluid::Part;

// The theme's own speed and bounce. Colours and presses never overshoot.
inline AeloFluid::Feel feeling(AeloFluid::Feel feel, const Look& t = look)
{
    const F32 pace = t.motion->pace, soft = feel.stiffness < 800.f ? 1.f - t.motion->bounce : 1.f;
    return {feel.stiffness * pace * pace, feel.damping * pace * soft};
}

// A value that follows its target, for a widget that says who it is. Without
// one and with Reduce motion on, it is simply there.
inline F32 glide(const void* who, Part part, F32 target, AeloFluid::Feel feel = AeloFluid::smooth, const Look& t = look)
{
    return who && !AeloAppearance::tokens.reduceMotion ? AeloFluid::follow(who, part, target, feeling(feel, t)) : target;
}

inline F32 innerRadius(const Look& t = look) { return llclamp(t.radius * .62f, 2.f, 12.f); }

inline F32 buttonRadius(const LLRect& box, const Look& t = look)
{
    const F32 most = F32(llmin(box.getWidth(), box.getHeight())) * .5f;
    switch (AeloAppearance::tokens.shape)
    {
        case AeloAppearance::Shape::Capsule: return most;
        case AeloAppearance::Shape::Compact: return llmin(4.f, most);
        case AeloAppearance::Shape::Rounded: return llmin(9.f, most);
        case AeloAppearance::Shape::Theme:
        default:
            if (t.control == AeloAppearance::Shape::Capsule && box.getWidth() > box.getHeight()) return most;
            return llmin(innerRadius(t), most);
    }
}

inline void strip(S32 left, S32 top, S32 right, S32 bottom, const LLColor4& color)
{
    if (right > left && top > bottom) gl_rect_2d(left, top, right, bottom, color);
}

inline void dashes(S32 left, S32 right, S32 y, S32 length, S32 gap, const LLColor4& color, S32 height = 1)
{
    for (S32 x = left; x + length <= right; x += length + gap) strip(x, y, x + length, y - height, color);
}

inline void dot(S32 x, S32 y, S32 radius, const LLColor4& color)
{
    AurexaProfileDraw::ellipse(LLRect(x - radius, y + radius, x + radius, y - radius), color);
}

// One plain colour.
inline void even(const LLRect& box, F32 radius, const LLColor4& color)
{
    if (box.getWidth() < 1 || box.getHeight() < 1) return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AurexaProfileDraw::rounded(box, llmin(radius, F32(llmin(box.getWidth(), box.getHeight())) * .5f), color, color);
}

// One small shape of a burst: a paw print or a heart.
inline void charm(Press kind, F32 x, F32 y, F32 size, F32 turn, const LLColor4& color)
{
    const F32 c = std::cos(turn), s = std::sin(turn);
    const auto point = [&](F32 px, F32 py) { gGL.vertex2f(x + (px * c - py * s) * size, y + (px * s + py * c) * size); };
    const auto round = [&](F32 cx, F32 cy, F32 rx, F32 ry)
    {
        constexpr S32 parts = 10;
        for (S32 i = 0; i < parts; ++i)
        {
            const F32 from = F_TWO_PI * F32(i) / parts, to = F_TWO_PI * F32(i + 1) / parts;
            point(cx, cy);
            point(cx + rx * std::cos(from), cy + ry * std::sin(from));
            point(cx + rx * std::cos(to), cy + ry * std::sin(to));
        }
    };
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    switch (kind)
    {
        case Press::Paws:
            round(0.f, -.30f, .56f, .44f);
            round(-.62f, .22f, .20f, .26f);
            round(0.f, .52f, .21f, .28f);
            round(.62f, .22f, .20f, .26f);
            break;
        default: // Hearts
            round(-.40f, .28f, .46f, .44f);
            round(.40f, .28f, .46f, .44f);
            point(-.80f, .06f); point(.80f, .06f); point(0.f, -.92f);
            point(-.80f, .06f); point(0.f, .40f); point(.80f, .06f);
            break;
    }
    gGL.end();
}

// What a press sets off, from the spot that was pressed and always inside the
// button: a soft disc, or the theme's own light, rings or little burst.
inline void ripple(const void* who, const LLRect& box, F32 radius, const LLColor4& color, const Look& t = look)
{
    if (!who || AeloAppearance::tokens.reduceMotion || box.getWidth() < 6 || box.getHeight() < 6) return;
    const auto* touch = AeloFluid::ripple(who);
    if (!touch) return;
    const F32 w = F32(box.getWidth()), h = F32(box.getHeight());
    const F32 left = F32(box.mLeft), bottom = F32(box.mBottom), fade = AeloFluid::rippleStrength(touch->age);
    radius = llmin(radius, llmin(w, h) * .5f);
    const F32 x = llclamp(touch->x * w, 2.f, w - 2.f), y = llclamp(touch->y * h, 2.f, h - 2.f);
    const F32 furthest = std::hypot(llmax(x, w - x), llmax(y, h - y));
    if (color.mV[VALPHA] * fade < .004f) return;
    const auto inside = [&](F32 px, F32 py)
    {
        const F32 dx = std::abs(px - w * .5f) - (w * .5f - radius), dy = std::abs(py - h * .5f) - (h * .5f - radius);
        if (dx <= 0.f || dy <= 0.f) return dx <= radius && dy <= radius;
        return dx * dx + dy * dy <= radius * radius;
    };
    constexpr S32 rays = 72;
    using Rim = std::array<LLVector2, rays + 1>;
    const auto around = [&](F32 reach)
    {
        Rim rim;
        for (S32 i = 0; i <= rays; ++i)
        {
            // Spaced for the button's shape, so a wide one keeps a smooth front.
            const F32 turn = F32(i % rays) * (F_TWO_PI / rays), ax = std::cos(turn) * w, ay = std::sin(turn) * h;
            const F32 length = std::hypot(ax, ay), cx = ax / length, cy = ay / length;
            F32 low = 0.f, high = reach;
            if (inside(x + cx * high, y + cy * high)) low = high;
            else for (S32 step = 0; step < 9; ++step)
            {
                const F32 middle = (low + high) * .5f;
                (inside(x + cx * middle, y + cy * middle) ? low : high) = middle;
            }
            rim[i].set(left + x + cx * low, bottom + y + cy * low);
        }
        return rim;
    };
    const auto disc = [&](F32 strength)
    {
        const auto rim = around(furthest * (.12f + .88f * AeloFluid::rippleReach(touch->age)));
        gGL.begin(LLRender::TRIANGLE_FAN);
        gGL.color4fv((color % (strength * fade)).mV);
        gGL.vertex2f(left + x, bottom + y);
        for (const auto& point : rim) gGL.vertex2f(point.mV[VX], point.mV[VY]);
        gGL.end();
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const Press press = t.motion->press;
    // Light stays light, also on a bright button with dark words.
    const auto glow = AeloAppearance::luminance(color) < .2f ? LLColor4::white % llmin(1.f, color.mV[VALPHA] * 1.6f) : color;
    if (press == Press::Ripple) disc(1.f);
    else if (press == Press::Rings)
    {
        // Two rings, one after the other, over a faint disc.
        disc(.45f);
        for (S32 i = 0; i < 2; ++i)
        {
            const F32 age = touch->age - .11f * F32(i);
            if (age <= 0.f) continue;
            const F32 reach = furthest * AeloFluid::rippleReach(age * .8f);
            const auto outer = around(reach), inner = around(llmax(0.f, reach - 2.5f));
            gGL.begin(LLRender::TRIANGLES);
            gGL.color4fv((color % (fade * (i ? 1.f : 1.5f))).mV);
            for (S32 ray = 0; ray < rays; ++ray)
                for (const auto* point : {&outer[ray], &inner[ray], &outer[ray + 1], &outer[ray + 1], &inner[ray], &inner[ray + 1]})
                    gGL.vertex2f(point->mV[VX], point->mV[VY]);
            gGL.end();
        }
    }
    else if (press == Press::Sweep)
    {
        // A slanted band of light that runs the whole way across once.
        disc(.35f);
        const F32 band = llclamp(w * .34f, 14.f, 60.f), lean = h * .5f;
        const F32 at = -band - lean + (w + 2.f * band + 2.f * lean) * AeloFluid::rippleReach(touch->age * .72f);
        const auto beam = glow % (1.7f * fade);
        gGL.begin(LLRender::TRIANGLES);
        for (F32 low = 0.f; low < h; low += 2.f)
        {
            const F32 high = llmin(h, low + 2.f), mid = (low + high) * .5f;
            const F32 up = llmax(0.f, std::abs(mid - h * .5f) - (h * .5f - radius));
            const F32 inset = up <= 0.f ? 0.f : radius - std::sqrt(llmax(0.f, radius * radius - up * up));
            const F32 centre = at + lean * (mid / h - .5f) * 2.f;
            const auto light = [&](F32 px) { return llmax(0.f, 1.f - std::abs(px - centre) / band); };
            const auto piece = [&](F32 from, F32 to)
            {
                from = llmax(from, inset);
                to = llmin(to, w - inset);
                if (to <= from) return;
                const auto one = beam % light(from), two = beam % light(to);
                const auto corner = [&](F32 px, F32 py, const LLColor4& tone) { gGL.color4fv(tone.mV); gGL.vertex2f(left + px, bottom + py); };
                corner(from, low, one); corner(to, low, two); corner(to, high, two);
                corner(from, low, one); corner(to, high, two); corner(from, high, one);
            };
            piece(centre - band, centre);
            piece(centre, centre + band);
        }
        gGL.end();
    }
    else
    {
        // A handful of small shapes hop out sideways, where a button has room.
        disc(.55f);
        const F32 out = AeloFluid::rippleReach(touch->age * .8f);
        const F32 size = llclamp(h * .15f, 2.6f, 5.5f), grown = size * llmin(1.f, .35f + touch->age * 5.f);
        const auto tone = color % (llmin(1.f / llmax(color.mV[VALPHA], .01f), 2.2f) * fade);
        constexpr S32 count = 4;
        for (S32 i = 0; i < count; ++i)
        {
            const F32 turn = F_TWO_PI * (F32(i) + .35f) / count, far_x = llmin(w * .42f, 34.f) * (i % 2 ? .72f : 1.f);
            const F32 px = x + std::cos(turn) * far_x * out, py = y + std::sin(turn) * h * .36f * out;
            if (px < size || px > w - size || py < size || py > h - size || !inside(px, py)) continue;
            const F32 own = .35f * std::sin(F32(i) * 2.1f);
            charm(press, left + px, bottom + py, grown * (i % 2 ? .78f : 1.f), own, tone);
        }
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// An icon grows a little under the pointer and springs back from a press.
// sway is set to that movement: draw the icon in it, then let it go.
inline void stir(std::optional<AurexaProfileDraw::Placed>* sway, const void* who, F32 x, F32 y, bool pressed, F32 hover, const Look& t = look)
{
    if (!sway || !who) return;
    const F32 scale = glide(who, Part::Scale, pressed ? .90f : 1.f + t.motion->swell * hover, AeloFluid::springy, t);
    const F32 tilt = glide(who, Part::Tilt, pressed ? -t.motion->lean : 0.f, {420.f, 15.f}, t);
    if (std::abs(scale - 1.f) > .001f || std::abs(tilt) > .05f) sway->emplace(x, y, tilt, scale, scale, x, y);
}

// The theme's sign, in the same fine line as the toolbar icons.
inline void sign(const Craft& craft, const LLRect& box, const LLColor4& color, F32 weight = 1.f)
{
    const F32 size = F32(llmin(box.getWidth(), box.getHeight()));
    if (!craft.mark || size < 8.f || color.mV[3] <= 0.f) return;
    struct Mesh { F32 size = 0.f, weight = 0.f; std::vector<AeloIconGeometry::Vertex> points; };
    struct Slots { std::array<Mesh, 3> kept; size_t next = 0; };
    static thread_local std::array<Slots, crafts.size()> cache;
    auto& slots = cache[size_t(&craft - crafts.data()) % cache.size()];
    Mesh* mesh = nullptr;
    for (auto& one : slots.kept) if (one.size == size && one.weight == weight) mesh = &one;
    if (!mesh)
    {
        mesh = &slots.kept[slots.next++ % slots.kept.size()];
        mesh->size = size;
        mesh->weight = weight;
        mesh->points.clear();
        AeloIconGeometry::fittedMesh(AeloIconGeometry::parse(craft.mark), size, llmax(1.05f, size / 16.5f) * weight, .6f,
            [mesh](auto a, auto b, auto c) { for (const auto& point : {a, b, c}) mesh->points.push_back(point); });
    }
    const F32 left = F32(box.getCenterX()) - size * .5f, top = F32(box.getCenterY()) + size * .5f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (const auto& point : mesh->points)
    {
        gGL.color4f(color.mV[0], color.mV[1], color.mV[2], color.mV[3] * point.alpha);
        gGL.vertex2f(left + point.point.x, top - point.point.y);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// It sits at the end of a title strip, quieter than the window's own buttons.
inline void titleMark(const LLRect& area, const Look& t, F32 alpha, bool focused, F32 arrived = 1.f)
{
    if (area.getHeight() < 14 || AeloAppearance::tokens.increaseContrast) return;
    const S32 half = llmin(8, (area.getHeight() - 4) / 2), x = area.mRight - half - 6, y = area.getCenterY();
    std::optional<AurexaProfileDraw::Placed> turn;
    // One unhurried turn as the window comes to the front.
    if (focused && arrived < .999f) turn.emplace(F32(x), F32(y), -180.f * (1.f - arrived), .7f + .3f * arrived, .7f + .3f * arrived, F32(x), F32(y));
    sign(*t.craft, LLRect(x - half, y + half, x + half, y - half), t.trim % ((focused ? .78f : .48f) * alpha));
}

// A soft shadow as round as the piece that casts it.
inline void shadow(const LLRect& box, F32 radius, F32 alpha, const Look& t = look, S32 reach = 15)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto tone = LLColor4::black % ((t.dark ? .062f : .042f) * .62f * alpha * alpha);
    for (S32 grow = reach; grow > 0; grow -= 3)
    {
        LLRect cast(box);
        cast.stretch(grow);
        cast.translate(0, -reach / 4);
        AurexaProfileDraw::rounded(cast, radius + grow, tone, tone);
    }
}

// What runs along the foot of a title strip. front is how far this window has
// come to the front: the line of colour under its title grows with it.
inline void signature(const LLRect& box, S32 y, const Look& t, F32 alpha, F32 front)
{
    const S32 left = box.mLeft + 1, right = box.mRight - 1, from = left + llmax(12, llceil(t.radius * .75f));
    const S32 run = ll_round(F32(llmin(56, box.getWidth() / 3)) * llmax(0.f, front));
    const auto bar = [&](S32 start, S32 end, const LLColor4& color) { if (end - start > 3) even(LLRect(start, y + 2, end, y), 1.f, color % alpha); };
    // A strip of its own colour needs no line under it.
    if (t.head == t.surface && t.craft->line != Trim::Stitch) strip(left, y + 1, right, y, t.rim % (.62f * alpha));
    switch (t.craft->line)
    {
        case Trim::Road: // the middle of a road
            dashes(from, from + run * 3 / 2, y + 2, 14, 8, t.accent % alpha, 2);
            break;
        case Trim::Rim: // the two lines round a plate
            strip(left, y + 1, right, y, t.trim % (.75f * alpha));
            strip(left, y + 4, right, y + 3, t.trim % (.35f * alpha));
            bar(from, from + run, t.accent);
            break;
        case Trim::Duo:
            bar(from, from + run, t.accent);
            bar(from + run + 4, from + run + 4 + run / 3, t.trim);
            break;
        case Trim::Stitch:
            dashes(from, right - 12, y + 1, 6, 5, t.trim % (.75f * alpha));
            bar(from, from + run, t.accent);
            break;
        default:
            bar(from, from + run, t.accent);
            break;
    }
}

// A window, menu or any other piece that floats over the world: one surface and
// one fine edge. With a header, its title sits on the theme's own strip; charm is
// where the theme's sign may end, just before the window's buttons.
inline void window(const LLRect& box, F32 alpha, F32 radius, bool focused = false, S32 header = 0, S32 charm = 0,
    const Look& t = look, const void* who = nullptr)
{
    using AurexaProfileDraw::mix;
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    LLRect inner(box);
    inner.stretch(-1);
    const F32 curve = llmin(radius, F32(llmin(box.getWidth(), box.getHeight())) * .5f), within = llmax(0.f, curve - 1.f);
    const F32 front = llclamp(glide(who, Part::Focus, focused ? 1.f : 0.f, AeloFluid::smooth, t), 0.f, 1.f);
    const bool titled = header > 8 && inner.getHeight() > header + 8 && box.getWidth() >= 40;
    const auto edge = mix(t.rim, t.accent, .34f * front);
    F32 opacity = 1.f;
    if (t.glass)
    {
        static LLUICachedControl<F32> setting("AurexaGlassOpacity", .86f);
        const bool blurred = !AeloAppearance::tokens.reduceTransparency && AeloAppearance::sampleScene &&
            AeloAppearance::sampleScene(inner, within, 28.f, 1.15f, 0.f, alpha);
        // Without the blur behind it, text needs a solid window.
        opacity = blurred ? llclamp(F32(setting), .70f, .96f) : 1.f;
    }
    const S32 under = titled ? box.mTop - header : box.mTop;
    // The two parts never overlap, so a see-through window stays even.
    const auto part = [&](S32 top, S32 bottom, const LLColor4& color)
    {
        if (top <= bottom) return;
        const LLLocalClipRect clip(LLRect(box.mLeft, top, box.mRight, bottom));
        if (opacity < 1.f) AeloAppearance::shape(inner, within, color % (alpha * opacity), color % (alpha * opacity));
        else even(inner, within, color % alpha);
    };
    if (opacity < 1.f) AeloAppearance::shape(box, curve, edge % (.40f * alpha), edge % (.40f * alpha));
    else even(box, curve, edge % alpha);
    if (titled) part(box.mTop, under, t.head);
    part(under, box.mBottom, t.surface);
    if (!titled) return;
    signature(box, under, t, alpha, front);
    if (charm > box.mLeft + 40) titleMark(LLRect(charm - 36, box.mTop - 1, charm, under + 1), t, alpha, focused, front);
}

// Somewhere to type, or a list to read.
inline void field(const LLRect& box, F32 alpha, const Look& t = look, F32 focus = 0.f)
{
    using AurexaProfileDraw::mix;
    const F32 radius = llmin(innerRadius(t), 9.f);
    // A quiet step of tone with a line to write on; in use, the line fills from its middle.
    even(box, radius, t.side % alpha);
    const S32 bend = llceil(radius * .7f), middle = box.getCenterX(), half = box.getWidth() / 2 - bend;
    if (box.getHeight() < 12 || half < 4) return;
    if (box.getHeight() <= 48) strip(middle - half, box.mBottom + 1, middle + half, box.mBottom, mix(t.surface, t.ink, .46f) % alpha);
    const S32 lit = ll_round(F32(half) * llclamp(focus, 0.f, 1.f));
    if (lit > 1) strip(middle - lit, box.mBottom + 2, middle + lit, box.mBottom, t.accent % alpha);
}

// A quiet group inside a window.
inline void card(const LLRect& box, F32 alpha, F32 radius = -1.f, const Look& t = look)
{
    using AurexaProfileDraw::mix;
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const auto face = mix(t.surface, t.raised, .72f);
    even(box, radius < 0.f ? innerRadius(t) : radius, face % alpha);
}

// A chat message; yours carry a little of the accent.
inline void bubble(const LLRect& box, bool mine, F32 alpha, const Look& t = look)
{
    using AurexaProfileDraw::mix;
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const auto face = mine ? t.soft : t.raised;
    even(box, llclamp(t.radius, 6.f, 14.f), face % alpha);
}

// The box or circle of a check box, filled when on.
// Gives back how far the mark inside it has been drawn.
inline F32 check(const LLRect& box, F32 radius, F32 alpha, bool on, bool lit, const Look& t = look, const void* who = nullptr)
{
    using AurexaProfileDraw::mix;
    const F32 full = glide(who, Part::On, on ? 1.f : 0.f, on ? AeloFluid::springy : AeloFluid::quick, t);
    LLRect inner(box);
    inner.stretch(-2);
    even(box, radius, (lit ? t.accent : mix(t.surface, t.ink, .52f)) % alpha);
    even(inner, llmax(0.f, radius - 2.f), t.surface % alpha);
    if (full > .02f)
    {
        // The colour grows out from the middle, a hair past the edge, and settles.
        const F32 x = F32(box.mLeft + box.mRight) * .5f, y = F32(box.mBottom + box.mTop) * .5f;
        const AurexaProfileDraw::Placed grown(x, y, 0.f, full, full, x, y);
        even(box, radius, t.accent % alpha);
    }
    return on ? llclamp((full - .35f) / .65f, 0.f, 1.f) : 1.f;
}

inline LLColor4 buttonInk(bool primary) { return primary ? look.onAccent : look.ink; }

inline void button(const LLRect& box, F32 alpha, bool selected, bool pressed, bool focused, F32 hover, bool primary = false,
    const Look& t = look, const void* who = nullptr, bool marked = true)
{
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    using AurexaProfileDraw::mix;
    const F32 radius = buttonRadius(box, t);
    const F32 down = glide(who, Part::Press, pressed ? 1.f : 0.f, AeloFluid::quick, t);
    const F32 on = glide(who, Part::On, selected ? 1.f : 0.f, AeloFluid::smooth, t);
    // Every change moves away from the label's own colour, so it stays readable.
    const auto away = AeloAppearance::luminance(t.onAccent) > .5f ? LLColor4::black : LLColor4::white;
    const auto face = primary ? mix(t.accent, away, .12f * hover + .10f * down) :
        mix(mix(t.raised, t.hover, llmax(hover, down)), t.soft, on);
    LLRect inner(box);
    if (focused || (AeloAppearance::tokens.increaseContrast && !primary))
    {
        even(box, radius, (focused ? primary ? t.ink : t.accent : mix(t.surface, t.ink, .60f)) % alpha);
        inner.stretch(focused ? -2 : -1);
    }
    even(inner, llmax(0.f, radius - F32(box.mTop - inner.mTop)), face % alpha);
    ripple(who, inner, radius, (primary ? t.onAccent : t.accent) % (.24f * alpha), t);
    // The chosen one carries a short bar of colour that grows as it is chosen.
    if (primary || !marked || on < .05f || box.getHeight() < 16) return;
    if (box.getWidth() > box.getHeight() * 3)
    {
        const S32 reach = ll_round(F32(box.getHeight()) * .25f * on), y = box.getCenterY();
        if (reach > 0) even(LLRect(box.mLeft + 3, y + reach, box.mLeft + 6, y - reach), 1.5f, t.accent % (on * alpha));
    }
    else
    {
        const S32 reach = ll_round(F32(llmin(9, box.getWidth() / 4)) * on), x = box.getCenterX();
        if (reach > 0) even(LLRect(x - reach, box.mBottom + 4, x + reach, box.mBottom + 2), 1.f, t.accent % (on * alpha));
    }
}

// A panel of the heads-up display.
inline void panel(const LLRect& box, F32 alpha, F32 radius, bool selected, F32 hover, const Look& t = look)
{
    using AurexaProfileDraw::mix;
    const auto face = selected ? t.soft : mix(t.surface, t.hover, llclamp(hover, 0.f, 1.f));
    const F32 curve = llmin(radius, llmax(t.radius, 4.f));
    LLRect inner(box);
    inner.stretch(-1);
    even(box, curve, (selected ? mix(t.soft, t.accent, .5f) : t.rim) % alpha);
    even(inner, llmax(0.f, curve - 1.f), face % alpha);
}

// A toolbar key: a soft wash under the pointer, and a small mark on the one in use.
inline void key(const LLRect& box, F32 alpha, bool active, F32 hover, const Look& t = look, const void* who = nullptr)
{
    using AurexaProfileDraw::mix;
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const F32 on = glide(who, Part::On, active ? 1.f : 0.f, AeloFluid::smooth, t);
    LLRect plain(box);
    if (box.getWidth() > 20 && box.getHeight() > 20) plain.stretch(-1);
    const F32 curve = llmin(llmax(innerRadius(t), 6.f), plain.getHeight() * .5f);
    if (hover > .02f) even(plain, curve, t.ink % (.09f * hover * alpha));
    if (on > .02f) even(plain, curve, t.soft % (llmin(on, 1.f) * alpha));
    ripple(who, plain, curve, t.accent % (.26f * alpha), t);
    const S32 reach = ll_round(6.f * on);
    if (plain.getWidth() > plain.getHeight() * 3)
    {
        // Beside the words of a wide one, never under them.
        if (reach > 0) even(LLRect(plain.mLeft + 2, plain.getCenterY() + reach, plain.mLeft + 5, plain.getCenterY() - reach), 1.5f, t.accent % alpha);
    }
    else if (reach > 0 && plain.getHeight() >= 18)
        even(LLRect(plain.getCenterX() - reach, plain.mBottom + 4, plain.getCenterX() + reach, plain.mBottom + 2), 1.f, t.accent % alpha);
}

// ---- tool icons ---------------------------------------------------------------
// A solid two-tone picture for every tool. Three themes put each on a tile of its
// own colour, where tools of a kind share one; the others stay with their own colours.
inline constexpr U32 badgeHue(AeloIcons::Icon icon)
{
    using Icon = AeloIcons::Icon;
    switch (icon)
    {
        case Icon::Chat: case Icon::Nearby: case Icon::Web: case Icon::Home: case Icon::Spaces: case Icon::SwitchAccount:
            return 0x2F66E8; // blue: talking and home
        case Icon::Map: case Icon::Minimap: case Icon::Pin: case Icon::Discover: case Icon::Search:
            return 0x4A56D8; // indigo: finding the way
        case Icon::People: case Icon::Groups: case Icon::Profile: case Icon::Activity: case Icon::Land: case Icon::Performance:
            return 0x14804F; // green: people and places
        case Icon::Folder: case Icon::FolderOpen: case Icon::Package: case Icon::Sort: case Icon::Roleplay:
        case Icon::Document: case Icon::Calendar: case Icon::Shoe:
            return 0xBF5413; // orange: your things
        case Icon::Outfit: case Icon::Shape: case Icon::Lookbook: case Icon::Gesture: case Icon::Pose:
        case Icon::Skeleton: case Icon::BodyMotion: case Icon::Necklace: case Icon::Animation: case Icon::Play:
            return 0xC83A6C; // rose: your avatar
        case Icon::Palette: case Icon::ColorLab: case Icon::Sparkles: case Icon::Stickers: case Icon::Labels:
        case Icon::Creator: case Icon::LivePreview: case Icon::Material: case Icon::Shield:
            return 0x7A4BD2; // violet: making it yours
        case Icon::Sky: case Icon::Weather: case Icon::Moon: case Icon::Clock: case Icon::Bell: case Icon::Star:
        case Icon::Background: case Icon::Shop: case Icon::Store:
            return 0xFFB84D; // amber
        case Icon::Photo: case Icon::Panorama: case Icon::PhotoSession: case Icon::Image: case Icon::Cinema:
            return 0x63D2F8; // sky: pictures
        case Icon::Flycam: case Icon::View: case Icon::CameraMotion: case Icon::SmartCamera: case Icon::Move: case Icon::Placement:
            return 0x0E7C8B; // teal: moving about
        case Icon::Voice: case Icon::Speaker: case Icon::Muted: case Icon::Music: case Icon::Pause: case Icon::Report:
            return 0xD13C40; // red: sound
        default:
            return 0x566580; // slate: settings and the rest
    }
}

struct Badge
{
    LLColor4 face, over, ink, soft; // the tile at rest and under the pointer, the picture and its second tone
    bool bare = false;              // no tile until the pointer comes
    bool ring = false;              // in use, a ring says so; otherwise the tile itself does
};
inline Badge badgeFor(AeloIcons::Icon icon, bool active, const Look& t = look)
{
    using AurexaProfileDraw::mix;
    using AeloAppearance::contrast;
    Badge result;
    if (t.craft->tools == Tools::Colours)
    {
        LLColor4 hue = AeloAppearance::rgb(badgeHue(icon));
        const LLColor4 deep(.055f, .07f, .09f, 1.f);
        const bool pale = contrast(LLColor4::white, hue) < contrast(deep, hue);
        result.ink = pale ? deep : LLColor4::white;
        const auto away = pale ? LLColor4::white : LLColor4::black;
        for (S32 step = 0; step < 10 && contrast(result.ink, hue) < 4.5f; ++step) hue = mix(hue, away, .06f);
        result.face = hue;
        result.over = mix(hue, away, .12f);
        result.soft = mix(hue, result.ink, .52f);
        result.ring = true;
        return result;
    }
    if (active)
    {
        // In use: the theme's colour takes the whole tile.
        const bool white = AeloAppearance::luminance(t.onAccent) > .5f;
        result.face = t.accent;
        result.over = mix(t.accent, white ? LLColor4::black : LLColor4::white, .12f);
        result.ink = t.onAccent;
        result.soft = mix(t.accent, t.onAccent, .52f);
        return result;
    }
    result.bare = t.craft->tools == Tools::Bare;
    result.face = result.bare ? t.surface : t.raised;
    result.over = t.hover;
    // Dark themes keep light pictures with a touch of colour; light ones are drawn in their colour.
    result.ink = t.dark ? t.ink : t.accent;
    result.soft = t.trim;
    return result;
}

inline LLColor4 badgeShade(const Badge& face, bool pressed, F32 hover)
{
    return AurexaProfileDraw::mix(face.face, face.over, pressed ? 1.f : llclamp(hover, 0.f, 1.f));
}

// A tile's icon: a bold shape with a softer second tone, its details cut back to the tile.
inline void badgeIcon(AeloIcons::Icon icon, const LLRect& box, const Badge& face, F32 alpha, bool pressed, F32 hover)
{
    const F32 size = F32(llmin(box.getWidth(), box.getHeight()));
    if (size < 6.f || alpha <= 0.f) return;
    const F32 left = F32(box.mLeft + box.mRight) * .5f - size * .5f, top = F32(box.mBottom + box.mTop) * .5f + size * .5f;
    const auto scale = LLUI::getScaleFactor();
    const F32 feather = .75f / llmax(.5f, llmin(scale.mV[VX], scale.mV[VY]));
    const auto tile = badgeShade(face, pressed, hover);
    const std::array<LLColor4, 3> tones{face.ink % alpha, face.soft % alpha, tile % alpha};
    const auto point = [&](const AeloIconGeometry::Point& at, F32 cover, const LLColor4& tone)
    {
        gGL.color4f(tone.mV[0], tone.mV[1], tone.mV[2], tone.mV[3] * cover);
        gGL.vertex2f(left + at.x, top - at.y);
    };
    const auto& picture = AeloTileIcons::picture(icon, size, feather);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (const auto& corner : picture) point(corner.point, corner.alpha, tones[size_t(corner.tone)]);
    // The few symbols without a picture of their own keep their fine line.
    if (picture.empty())
        for (const auto& corner : AeloIconGeometry::paintMesh(icon, size, AeloIcons::stroke(size) * 1.15f, feather))
            point(corner.point, corner.alpha, tones[0]);
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Draws the tile in the middle of a button and gives back where its icon goes.
// The tile swells a little under the pointer and springs back from a press;
// sway is set to that movement, for the icon to be drawn in before it is let go.
inline LLRect badge(const LLRect& box, const Badge& face, F32 alpha, bool active, bool pressed, F32 hover, const void* who = nullptr,
    std::optional<AurexaProfileDraw::Placed>* sway = nullptr, const Look& t = look)
{
    const S32 room = llmin(box.getWidth(), box.getHeight());
    const S32 size = llclamp(room - llmax(4, room / 6), 8, 60), half = size / 2;
    const S32 left = box.getCenterX() - half, top = box.getCenterY() + size - half;
    const LLRect tile(left, top, left + size, top - size);
    const F32 radius = AeloAppearance::tokens.shape == AeloAppearance::Shape::Theme ? F32(size) * .27f : llmin(innerRadius(t), F32(size) * .4f);
    const F32 x = F32(left) + F32(size) * .5f, y = F32(top) - F32(size) * .5f;
    stir(sway, who, x, y, pressed, hover, t);
    const F32 on = glide(who, Part::On, active ? 1.f : 0.f, AeloFluid::springy, t);
    if (face.ring && on > .02f && size >= 14)
    {
        // Open or chosen: a ring grows around it, so colour alone never has to say so.
        const F32 grown = .80f + .20f * on;
        const AurexaProfileDraw::Placed around(x, y, 0.f, grown, grown, x, y);
        LLRect ring(tile), gap(tile);
        ring.stretch(3);
        gap.stretch(1);
        even(ring, radius + 3.f, t.accent % (llmin(on, 1.f) * alpha));
        even(gap, radius + 1.f, t.surface % alpha);
    }
    even(tile, radius, badgeShade(face, pressed, hover) % (face.bare ? alpha * (pressed ? 1.f : llclamp(hover, 0.f, 1.f)) : alpha));
    ripple(who, tile, radius, face.ink % (.30f * alpha), t);
    const S32 icon = llmax(6, ll_round(F32(size) * .70f)), at = tile.mLeft + (size - icon) / 2, high = tile.mTop - (size - icon) / 2;
    return LLRect(at, high, at + icon, high - icon);
}

// The tray under dock buttons, and the bar along the top of the screen.
inline void dock(const LLRect& box, F32 alpha, const Look& t = look, bool cast = true)
{
    using AurexaProfileDraw::mix;
    const S32 breadth = llmin(box.getWidth(), box.getHeight());
    if (breadth < 8) return;
    const F32 curve = llmin(llclamp(t.radius + 4.f, 6.f, 22.f), F32(breadth) * .5f);
    if (cast && !t.glass) shadow(box, curve, alpha, t, 9);
    LLRect inner(box);
    inner.stretch(-1);
    even(box, curve, t.rim % alpha);
    even(inner, llmax(0.f, curve - 1.f), t.surface % alpha);
}

// A theme card: the theme's own window, list, dock and picture, drawn small.
inline void miniature(const LLRect& box, const Look& theme)
{
    if (box.getWidth() < 60 || box.getHeight() < 44) return;
    using AurexaProfileDraw::mix;
    const LLLocalClipRect clip(box);
    const F32 unit = llmin(box.getWidth() / 120.f, box.getHeight() / 84.f);
    const auto px = [unit](F32 value) { return ll_round(value * unit); };
    even(box, 6.f, mix(theme.surface, theme.accent, theme.dark ? .22f : .20f));
    Look small = theme;
    small.glass = false; // there is nothing behind a card to blur
    small.radius = llclamp(theme.radius * .55f, 2.f, 10.f);
    const S32 width = llmin(box.getWidth() - px(18.f), px(150.f));
    const S32 left = box.getCenterX() - width / 2, right = left + width;
    const LLRect frame(left, box.mTop - px(7.f), right, box.mBottom + px(19.f));
    const S32 header = llmax(11, px(13.f));
    shadow(frame, small.radius, 1.f, small, 6);
    window(frame, 1.f, small.radius, false, header, right - px(5.f), small);
    const S32 x = frame.mLeft + px(7.f), end = frame.mRight - px(7.f);
    const F32 bar = llmax(1.f, 1.5f * unit);
    even(LLRect(x, frame.mTop - header / 2 + px(2.f), x + (end - x) / 3, frame.mTop - header / 2 - px(2.f)), bar, theme.ink);
    S32 y = frame.mTop - header - px(4.f);
    for (S32 row = 0; row < 3; ++row, y -= px(11.f))
    {
        const LLRect line(x, y, end, y - px(9.f));
        if (line.mBottom < frame.mBottom + px(3.f)) break;
        if (row == 0) button(line, 1.f, true, false, false, 0.f, false, small);
        const auto mark = row == 0 ? theme.accent : theme.muted;
        even(LLRect(x + px(3.f), y - px(2.5f), x + px(7.f), y - px(6.5f)), bar, mark);
        const auto words = row == 0 ? theme.ink : theme.muted;
        even(LLRect(x + px(11.f), y - px(3.5f), x + px(11.f) + (end - x) / (row == 1 ? 2 : 3), y - px(5.5f)), bar, words);
    }
    // The picture has the corner to itself.
    const S32 middle = box.getCenterX() - (theme.craft->mark ? px(13.f) : 0);
    const LLRect tray(middle - px(34.f), box.mBottom + px(16.f), middle + px(34.f), box.mBottom + px(3.f));
    dock(tray, 1.f, small, false);
    for (S32 i = 0; i < 5; ++i)
    {
        const S32 at = tray.mLeft + (2 * i + 1) * tray.getWidth() / 10;
        constexpr AeloIcons::Icon tools[] = {AeloIcons::Icon::Chat, AeloIcons::Icon::People, AeloIcons::Icon::Folder,
            AeloIcons::Icon::Photo, AeloIcons::Icon::Palette};
        const auto face = badgeFor(tools[i], i == 1, theme);
        const S32 half = px(4.f);
        even(LLRect(at - half, tray.getCenterY() + half, at + half, tray.getCenterY() - half), 2.4f * unit, face.bare ? face.ink : face.face);
    }
    if (!theme.craft->mark) return;
    const S32 size = px(26.f);
    const LLRect tile(box.mRight - size - px(6.f), box.mBottom + size + px(5.f), box.mRight - px(6.f), box.mBottom + px(5.f));
    even(tile, size * .28f, theme.accent);
    LLRect inner(tile);
    inner.stretch(-llmax(3, size / 5));
    sign(*theme.craft, inner, theme.onAccent);
}

// Text keeps its meaning and stays readable on the theme's own surface.
inline LLColor4 ink(LLColor4 color)
{
    const F32 high = llmax(color.mV[0], llmax(color.mV[1], color.mV[2]));
    const F32 low = llmin(color.mV[0], llmin(color.mV[1], color.mV[2]));
    const F32 alpha = color.mV[3];
    if (high - low < .16f)
    {
        // Plain black or white becomes the theme's ink; a readable grey stays a grey.
        if (high > .88f || high < .16f || AeloAppearance::contrast(color, look.surface) < 4.5f) color = look.ink;
    }
    else if (AeloAppearance::contrast(color, look.surface) < 4.5f)
        for (S32 step = 0; step < 16 && AeloAppearance::contrast(color, look.surface) < 4.5f; ++step)
            color = AurexaProfileDraw::mix(color, look.ink, .12f);
    color.mV[3] = alpha;
    return color;
}
}
