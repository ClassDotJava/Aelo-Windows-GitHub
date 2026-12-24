/** Photo mode's Sky tool, the drawing: the round map of the sky with the sun
 * and moon on it, the small pictures of whole skies, and the rings that drag
 * the sun and moon on the photo itself. LGPL-2.1-only.
 *
 * The map lies like the minimap, north at the top and east to the right.
 * Straight up is its middle, and what lies outside the ring is under the horizon. */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "rpphotosky.h"
#include "rpphotodraw.h"
#include "llaelophotostudio.h"
#include "llaurexarlv.h"
#include "llviewercamera.h"
#include "llviewerwindow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

using namespace RPPhotoDraw;
namespace Sky = RPPhotoSky;
namespace Policy = RPPhotoSkyPolicy;

namespace
{
struct Corner { F32 x, y; LLColor4 c; };
void corner(const Corner& a) { gGL.color4fv(a.c.mV); gGL.vertex2f(a.x, a.y); }
// Four corners as two triangles, inside a TRIANGLES batch.
void quad(const Corner& a, const Corner& b, const Corner& c, const Corner& d)
{
    corner(a); corner(b); corner(c);
    corner(b); corner(d); corner(c);
}
void circle(F32 cx, F32 cy, F32 r, const LLColor4& color)
{
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::LINE_STRIP);
    for (S32 i = 0; i <= 64; ++i) { const F32 a = F_TWO_PI * F32(i) / 64.f; gGL.vertex2f(cx + r * std::cos(a), cy + r * std::sin(a)); }
    gGL.end();
}
void crescent(F32 cx, F32 cy, F32 r, const LLColor4& color)
{
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i <= 20; ++i)
    {
        // The lit side, and the edge of the shadow between the same two tips.
        const F32 t = F32(i) / 20.f, lit = (60.f + 240.f * t) * DEG_TO_RAD, dark = (93.3f + 173.4f * t) * DEG_TO_RAD;
        gGL.vertex2f(cx + r * std::cos(lit), cy + r * std::sin(lit));
        gGL.vertex2f(cx + r * (.55f + .867f * std::cos(dark)), cy + r * .867f * std::sin(dark));
    }
    gGL.end();
}
const LLColor4 moonTone(.88f, .91f, 1.f, 1.f);
// The sun in the colour of its light, warmed so it is never lost.
LLColor4 sunTone(const Policy::Tone& light)
{
    const auto t = Policy::shown(light, Policy::strongest(Policy::Sunlight));
    return Draw::mix(LLColor4(t[0], t[1], t[2], 1.f), LLColor4(1.f, .92f, .70f, 1.f), .5f);
}
// up: above the horizon. Under it a light is dim and does not shine.
void drawLight(bool moon, F32 x, F32 y, F32 size, const LLColor4& sun, bool up)
{
    const F32 alpha = up ? 1.f : .5f;
    if (moon)
    {
        dot(x, y, size + 2.5f, LLColor4(.03f, .04f, .08f, .5f * alpha));
        crescent(x - size * .06f, y, size, moonTone % alpha);
        return;
    }
    if (up) glowDot(x, y, size * 2.7f, sun % .75f);
    dot(x, y, size + 1.f, LLColor4(.25f, .12f, .02f, .35f * alpha));
    dot(x, y, size, sun % alpha);
}

// A white ring with a dark edge on both sides, so it shows on a blazing sky as well as on a black one.
void handle(S32 x, S32 y, S32 reach, F32 thickness, F32 alpha)
{
    const auto round = [x, y](S32 r) { return LLRect(x - r, y + r, x + r, y - r); };
    ring(round(reach + 1), F32(reach + 1), thickness + 2.f, LLColor4(.03f, .04f, .08f, .5f * alpha));
    ring(round(reach), F32(reach), thickness, white(alpha));
}

// The map's rings, closest together at the horizon, where the colour changes most.
constexpr std::array<F32, 13> kHeights{{90.f, 75.f, 61.f, 49.f, 38.f, 29.f, 21.f, 14.f, 9.f, 5.5f, 3.f, 1.f, 0.f}};
constexpr S32 kSpokes = 48;
using Dome = std::array<LLColor4, kHeights.size() * size_t(kSpokes)>;
// Worked out again only when the sky has changed.
const Dome& dome(const Policy::Air& air)
{
    static_assert(sizeof(Policy::Air) == sizeof(float) * 26, "Air is only numbers, so two of them can be compared as they lie");
    static Dome colours;
    static Policy::Air made;
    static bool ready = false;
    if (ready && !std::memcmp(&made, &air, sizeof air)) return colours;
    made = air;
    ready = true;
    const Policy::SkyColour colour(air);
    for (size_t ring = 0; ring < kHeights.size(); ++ring)
        for (S32 k = 0; k < kSpokes; ++k)
        {
            const auto t = colour.at(Policy::toward({kHeights[ring], F32(k) * 360.f / F32(kSpokes)}));
            colours[ring * size_t(kSpokes) + size_t(k)] = LLColor4(t[0], t[1], t[2], 1.f);
        }
    return colours;
}
}

void RPPhotoStudio::Controller::drawSkyMap(const LLRect& row, S32 size, const LLRect& view, S32 mx, S32 my, bool inside)
{
    const auto air = Sky::air();
    const LLColor4 sun = sunTone(air.sunlight), ground(.045f, .05f, .07f, 1.f);
    const F32 cx = F32(row.mLeft) + F32(size) * .5f, cy = F32(row.getCenterY()), reach = F32(size) * .5f - 1.f;
    const auto at = [cx, cy, reach](F32 height, F32 compass)
    {
        const auto s = Policy::spotOf({height, compass});
        return LLVector2(cx + s.x * reach, cy + s.y * reach);
    };
    dot(cx, cy, reach, ground);
    const auto& colours = dome(air);
    untextured();
    gGL.begin(LLRender::TRIANGLES);
    for (size_t ring = 0; ring < kHeights.size(); ++ring)
        for (S32 k = 0; k < kSpokes; ++k)
        {
            const auto point = [&](size_t which, S32 spoke) -> Corner
            {
                // One more ring under the horizon, where the last of the sky's colour runs out.
                const bool under = which >= kHeights.size();
                const LLVector2 p = at(under ? -9.f : kHeights[which], F32(spoke) * 360.f / F32(kSpokes));
                return {p.mV[VX], p.mV[VY], under ? ground : colours[which * size_t(kSpokes) + size_t(spoke % kSpokes)]};
            };
            quad(point(ring, k), point(ring + 1, k), point(ring, k + 1), point(ring + 1, k + 1));
        }
    gGL.end();

    // Where the camera looks: as wide as the picture is.
    {
        auto* camera = LLViewerCamera::getInstance();
        const LLVector3 ahead = camera->getAtAxis();
        const F32 looks = Policy::placeOf({ahead.mV[VX], ahead.mV[VY], ahead.mV[VZ]}).compass;
        const F32 half = llclamp(std::atan(std::tan(camera->getView() * .5f) * camera->getAspect()) * RAD_TO_DEG, 8.f, 70.f);
        untextured();
        gGL.begin(LLRender::TRIANGLE_FAN);
        gGL.color4fv(white(.03f).mV);
        gGL.vertex2f(cx, cy);
        gGL.color4fv(white(.22f).mV);
        for (S32 i = 0; i <= 12; ++i) { const LLVector2 p = at(0.f, looks - half + half * 2.f * F32(i) / 12.f); gGL.vertex2f(p.mV[VX], p.mV[VY]); }
        gGL.end();
        gGL.begin(LLRender::LINES);
        for (const F32 side : {looks - half, looks + half})
        {
            const LLVector2 p = at(0.f, side);
            gGL.color4fv(white(.05f).mV);
            gGL.vertex2f(cx, cy);
            gGL.color4fv(white(.5f).mV);
            gGL.vertex2f(p.mV[VX], p.mV[VY]);
        }
        gGL.end();
    }
    circle(cx, cy, reach * Policy::kRing / 3.f, white(.10f));
    circle(cx, cy, reach * Policy::kRing * 2.f / 3.f, white(.10f));
    circle(cx, cy, reach * Policy::kRing, white(.38f));
    circle(cx, cy, reach, white(.16f));
    for (const auto& [name, compass] : {std::pair{"N", 0.f}, std::pair{"E", 90.f}, std::pair{"S", 180.f}, std::pair{"W", 270.f}})
    {
        const LLVector2 p = at(-Policy::kUnder * .62f, compass);
        // A letter makes way for a light that stands over it.
        F32 clear = 1.f;
        for (const bool moon : {false, true})
        {
            const auto& light = moon ? air.moon : air.sun;
            const LLVector2 q = at(light.height, light.compass);
            const F32 room = mSkyPart == (moon ? SkyMoon : SkySun) ? 19.f : 11.f;     // with its ring, or without
            clear = llmin(clear, llclamp((std::hypot(q.mV[VX] - p.mV[VX], q.mV[VY] - p.mV[VY]) - room) / 5.f, 0.f, 1.f));
        }
        if (clear > 0.f) label(fontSmall(true), name, S32(std::lround(p.mV[VX])), S32(std::lround(p.mV[VY])), soft % clear);
    }

    const bool onMap = inside && std::hypot(F32(mx) - cx, F32(my) - cy) < reach + 6.f;
    for (const bool moon : {true, false})
    {
        const auto place = Sky::stands(moon);
        const LLVector2 p = at(place.height, place.compass);
        const F32 x = p.mV[VX], y = p.mV[VY];
        drawLight(moon, x, y, 7.f, sun, place.height >= 0.f);
        const bool held = mDrag && mSkyGrab == (moon ? 1 : 0), over = onMap && std::hypot(F32(mx) - x, F32(my) - y) < 14.f;
        if (held || over || mSkyPart == (moon ? SkyMoon : SkySun))
            handle(S32(std::lround(x)), S32(std::lround(y)), 13, held ? 2.5f : 1.5f, held || over ? 1.f : .85f);
    }

    // Beside it: both lights in words. Either one opens its own sliders.
    const S32 left = row.mLeft + size + 12, tall = (size - 8) / 2;
    const bool locked = AurexaRLV::blocked("setenv");
    for (const bool moon : {false, true})
    {
        const S32 top = row.mTop - (moon ? tall + 8 : 0), part = moon ? SkyMoon : SkySun;
        const LLRect card(left, top, row.mRight, top - tall);
        const bool open = mSkyPart == part;
        fill(card, 14.f, white(inside && card.pointInRect(mx, my) ? .15f : .08f));
        if (open) ring(card, 14.f, 2.f, white(.5f));
        const auto place = Sky::stands(moon);
        const S32 cx0 = card.mLeft + 21, line = card.getCenterY();
        drawLight(moon, F32(cx0), F32(line + 10), 6.5f, sun, place.height >= 0.f);
        label(fontBody(true), moon ? "Moon" : "Sun", card.mLeft + 38, line + 10, ink, LLFontGL::LEFT, card.getWidth() - 44);
        label(fontSmall(), Policy::said(place), card.mLeft + 12, line - 11, soft, LLFontGL::LEFT, card.getWidth() - 18);
        LLRect press(card);
        press.intersectWith(view);
        if (!locked && press.getWidth() > 2 && press.getHeight() > 2) addHit(press, [this, part] { mSkyPart = part; mScroll = 0.f; });
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    if (locked) return;

    ChromeHit hit;
    hit.rect = LLRect(S32(cx - reach) - 2, S32(cy + reach) + 2, S32(cx + reach) + 2, S32(cy - reach) - 2);
    hit.rect.intersectWith(view);
    if (hit.rect.getHeight() < 6) return;
    hit.click = [this] { mSkyGrab = -1; };
    hit.drag = [this, cx, cy, reach](S32 px, S32 py)
    {
        const Policy::Spot now{(F32(px) - cx) / reach, (F32(py) - cy) / reach};
        if (mSkyGrab < 0)
        {
            // The corners round the map are not sky.
            if (std::hypot(now.x, now.y) > 1.08f) { mSkyGrab = 2; return; }
            // Pressed on the sun or moon, that one is held where it was taken. Pressed on open sky, the one being worked on comes there.
            std::array<Policy::Spot, 2> where{};
            std::array<F32, 2> away{};
            for (const S32 i : {0, 1})
            {
                where[size_t(i)] = Policy::spotOf(Sky::stands(i == 1));
                away[size_t(i)] = std::hypot(where[size_t(i)].x - now.x, where[size_t(i)].y - now.y) * reach;
            }
            const bool onOne = llmin(away[0], away[1]) < 14.f;
            mSkyGrab = onOne ? (away[1] < away[0] ? 1 : 0) : mSkyPart == SkyMoon ? 1 : 0;
            const auto& from = where[size_t(mSkyGrab)];
            mSkyOffX = onOne ? from.x - now.x : 0.f;
            mSkyOffY = onOne ? from.y - now.y : 0.f;
            if (mSkyPart == SkySun || mSkyPart == SkyMoon) mSkyPart = mSkyGrab ? SkyMoon : SkySun;
            if (onOne) return;
        }
        if (mSkyGrab > 1 || !skyAllowed()) return;
        const bool moon = mSkyGrab == 1;
        Sky::aim(moon, Policy::placeAt({now.x + mSkyOffX, now.y + mSkyOffY}, Sky::stands(moon).compass));
    };
    mChromeHits.push_back(std::move(hit));
}

// A whole sky, small: its own colours over a strip of land, looking at its sun or moon.
void RPPhotoStudio::Controller::drawSkySmall(const LLRect& b, const Policy::Picture& picture)
{
    constexpr F32 radius = 10.f, land = .2f;
    constexpr S32 round = 5, middle = 6;
    const F32 l = F32(b.mLeft), bottom = F32(b.mBottom), w = F32(b.getWidth()), h = F32(b.getHeight());
    // Upright slices, thinner where the corners are round.
    std::array<F32, size_t(round * 2 + middle + 1)> slices{};
    for (S32 i = 0; i < round; ++i)
    {
        const F32 in = radius * (1.f - std::cos(F32(i) / F32(round) * F_PI_BY_TWO));
        slices[size_t(i)] = in;
        slices[slices.size() - 1 - size_t(i)] = w - in;
    }
    for (S32 i = 0; i <= middle; ++i) slices[size_t(round + i)] = radius + (w - radius * 2.f) * F32(i) / F32(middle);
    const auto sample = [&picture](F32 across, F32 up)
    {
        const F32 x = llclamp(across, 0.f, 1.f) * F32(Policy::kAcross - 1), y = llclamp(up, 0.f, 1.f) * F32(Policy::kUp - 1);
        const S32 c = llmin(S32(x), Policy::kAcross - 2), r = llmin(S32(y), Policy::kUp - 2);
        const auto part = [&picture](S32 row, S32 column) { const auto& t = picture.at[size_t(row * Policy::kAcross + column)]; return LLColor4(t[0], t[1], t[2], 1.f); };
        return Draw::mix(Draw::mix(part(r, c), part(r, c + 1), x - F32(c)), Draw::mix(part(r + 1, c), part(r + 1, c + 1), x - F32(c)), y - F32(r));
    };
    const auto point = [&](F32 x, F32 up, bool ground) -> Corner
    {
        const F32 side = llmin(x, w - x), in = side < radius ? radius - std::sqrt(llmax(0.f, radius * radius - (radius - side) * (radius - side))) : 0.f;
        const F32 y = llclamp(up * h, in, h - in);
        LLColor4 c = sample(x / w, ground ? 0.f : (y / h - land) / (1.f - land));
        if (ground) c = LLColor4(c.mV[0] * .28f, c.mV[1] * .30f, c.mV[2] * .35f, 1.f);
        return {l + x, bottom + y, c};
    };
    untextured();
    gGL.begin(LLRender::TRIANGLES);
    for (size_t i = 0; i + 1 < slices.size(); ++i)
    {
        const auto band = [&](F32 from, F32 to, bool ground)
        { quad(point(slices[i], from, ground), point(slices[i + 1], from, ground), point(slices[i], to, ground), point(slices[i + 1], to, ground)); };
        band(0.f, land, true);
        for (S32 k = 0; k + 1 < Policy::kUp; ++k)
            band(land + (1.f - land) * F32(k) / F32(Policy::kUp - 1), land + (1.f - land) * F32(k + 1) / F32(Policy::kUp - 1), false);
    }
    if (picture.stars > .02f)
        for (const auto& [x, y] : {std::pair{.12f, .78f}, std::pair{.22f, .52f}, std::pair{.31f, .88f}, std::pair{.40f, .64f}, std::pair{.55f, .82f},
            std::pair{.63f, .55f}, std::pair{.74f, .72f}, std::pair{.84f, .90f}, std::pair{.90f, .60f}, std::pair{.48f, .44f}, std::pair{.70f, .40f}, std::pair{.16f, .36f}})
        {
            const F32 sx = l + x * w, sy = bottom + y * h, half = y > .7f ? .9f : .7f;
            const LLColor4 c = white(llmin(1.f, picture.stars * 1.4f));
            quad({sx - half, sy - half, c}, {sx + half, sy - half, c}, {sx - half, sy + half, c}, {sx + half, sy + half, c});
        }
    gGL.end();
    // The light itself, when it stands low enough to be in the picture.
    if (picture.height > 1.f && picture.height < Policy::kPictureTall - 5.f)
        drawLight(!picture.sun, l + w * .5f, bottom + h * (land + (1.f - land) * picture.height / Policy::kPictureTall), 5.f, LLColor4(1.f, .95f, .82f, 1.f), true);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// On the photo itself: a ring round the sun and one round the moon, to drag them by.
void RPPhotoStudio::Controller::drawSkyLights(const LLRect& rect)
{
    if (AurexaRLV::blocked("setenv")) return;
    auto* camera = LLViewerCamera::getInstance();
    const LLRect sheet = box(mLayout.drawer);
    for (const bool moon : {true, false})
    {
        const auto place = Sky::stands(moon);
        const auto way = Policy::toward(place);
        LLCoordGL screen;
        if (!camera->projectPosAgentToScreen(camera->getOrigin() + LLVector3(way.x, way.y, way.z) * 100.f, screen, true)) continue;
        const S32 x = screen.mX, y = screen.mY, which = moon ? 1 : 0;
        const bool held = mDrag && mSkyGrab == which;
        // Behind the open page there is nothing to take hold of.
        if (!held && sheet.pointInRect(x, y)) continue;
        const F32 clear = place.height < 0.f && !held ? .45f : 1.f;     // behind the ground
        handle(x, y, 26, held ? 3.f : 2.f, (held ? 1.f : .9f) * clear);
        const std::string name = std::string(moon ? "Moon \xC2\xB7 " : "Sun \xC2\xB7 ") + Policy::said(place);
        // Its name goes under it, clear of the tools and of the open page.
        const S32 half = fontSmall(true)->getWidth(name) / 2 + 9, under = y > 60 ? y - 31 : y + 53;
        const S32 from = (mLayout.rail ? mLayout.tools.x + mLayout.tools.w : 0) + half + 4, to = (x < sheet.mLeft ? sheet.mLeft : rect.getWidth()) - half - 4;
        if (from <= to)
        {
            const S32 middle = llclamp(x, from, to);
            const LLRect tag(middle - half, under, middle + half, under - 22);
            fill(tag, 11.f, LLColor4(0.f, 0.f, 0.f, .55f * clear));
            label(fontSmall(true), name, tag.getCenterX(), tag.getCenterY(), ink % clear);
        }
        ChromeHit hit;
        hit.rect = LLRect(x - 28, y + 28, x + 28, y - 28);
        hit.click = [this] { mSkyGrab = -1; };
        hit.drag = [this, moon, which, x, y](S32 px, S32 py)
        {
            if (mSkyGrab < 0)
            {
                mSkyGrab = which;
                mSkyOffX = F32(x - px);
                mSkyOffY = F32(y - py);
                if (mSkyPart == SkySun || mSkyPart == SkyMoon) mSkyPart = moon ? SkyMoon : SkySun;
                return;
            }
            if (!skyAllowed()) return;
            const LLVector3 to = gViewerWindow->mouseDirectionGlobal(px + S32(mSkyOffX), py + S32(mSkyOffY));
            Sky::aim(moon, Policy::placeOf({to.mV[VX], to.mV[VY], to.mV[VZ]}, Sky::stands(moon).compass));
        };
        // The wheel makes it larger or smaller.
        hit.wheel = [this, dial = int(moon ? Policy::MoonSize : Policy::SunSize)](S32 clicks) { if (skyAllowed()) Sky::set(dial, Policy::nudged(dial, Sky::now(dial), clicks < 0 ? 1 : -1)); };
        mChromeHits.push_back(std::move(hit));
    }
}
