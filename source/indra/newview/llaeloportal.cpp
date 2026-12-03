/** Aelo Portals: cinematic teleports. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloportal.h"

#include "llaelomotion.h"
#include "llagent.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h" // AeloRPDraw::colors
#include "llfontgl.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llrender.h"
#include "llstartup.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewershadermgr.h"
#include "llviewerwindow.h"
#include <cmath>

namespace AeloPortal
{
namespace
{
enum class Phase { Idle, Closing, Travel, Opening };
enum class Kind { Ring, Water, Tear, Heart, Shutters };

struct Look
{
    Kind kind = Kind::Ring;
    LLColor4 glow, backdrop;
};

struct State
{
    Phase phase = Phase::Idle;
    F64 since = 0.;
    Look look;
    LLVector3d from;
    std::string fromRegion, fromParcel;
    bool hop = false; // a short teleport inside the same region
    bool arrived = false;
};

State& state()
{
    static State s;
    return s;
}

bool enabled()
{
    static LLCachedControl<bool> portals(gSavedSettings, "AeloPortals", true);
    return portals() && LLStartUp::getStartupState() >= STATE_STARTED;
}

bool quick()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AeloPortalQuick", false);
    return setting();
}

// How long each part takes. Leaving speeds up, arriving slows down; Reduce
// motion makes both a short fade.
F32 closeTime() { return AeloMotion::reduced() ? .2f : quick() ? .3f : .7f; }
F32 openTime() { return AeloMotion::reduced() ? .3f : quick() ? .35f : .9f; }
F32 titleTime() { return quick() ? 1.2f : 2.2f; }

F32 easeIn(F32 t) { t = AeloMotion::clamp01(t); return t * t * t; }

Look lookFor(const std::string& theme)
{
    Look look;
    if (theme == "deep_current") { look.kind = Kind::Water; look.glow = LLColor4(.45f, .92f, 1.f, 1.f); look.backdrop = LLColor4(.02f, .05f, .12f, 1.f); }
    else if (theme == "gothic_eclipse") { look.kind = Kind::Tear; look.glow = LLColor4(.92f, .84f, 1.f, 1.f); look.backdrop = LLColor4(.06f, .03f, .08f, 1.f); }
    else if (theme == "kitty_hotline") { look.kind = Kind::Heart; look.glow = LLColor4(1.f, .56f, .76f, 1.f); look.backdrop = LLColor4(.16f, .04f, .1f, 1.f); }
    else if (theme == "mecha_pulse") { look.kind = Kind::Shutters; look.glow = LLColor4(.47f, .89f, .96f, 1.f); look.backdrop = LLColor4(.03f, .07f, .09f, 1.f); }
    else
    {
        // Every other theme: a ring in its accent on a deep backdrop, light themes included.
        look.glow = AeloRPDraw::colors().accent;
        look.glow.mV[VALPHA] = 1.f;
        look.backdrop = AurexaProfileDraw::mix(LLColor4(.025f, .03f, .05f, 1.f), look.glow, .06f);
        look.backdrop.mV[VALPHA] = 1.f;
    }
    return look;
}

F32 clock() { return AeloMotion::reduced() ? 0.f : F32(std::fmod(LLFrameTimer::getElapsedSeconds(), 3600.)); }

// A point on the portal's outline, about one unit from its centre. `twist`
// turns Mecha Pulse's shutters as they open and close.
LLVector2 outline(Kind kind, F32 a, F32 twist = 0.f)
{
    const F32 c = std::cos(a), s = std::sin(a);
    switch (kind)
    {
    case Kind::Water:
    {
        // Water's edge: slow ripples running round the ring.
        const F32 t = clock();
        const F32 r = 1.f + .035f * std::sin(7.f * a + 2.2f * t) + .02f * std::sin(3.f * a - 1.3f * t);
        return LLVector2(c * r, s * r);
    }
    case Kind::Tear:
    {
        // A tall tear, narrowing to points at the top and bottom.
        const F32 pinch = 1.f - .35f * s * s * s * s;
        return LLVector2(.6f * c * pinch, 1.12f * s);
    }
    case Kind::Heart:
    {
        // The classic heart curve, from its top dip round to its bottom point.
        const F32 t = a - F_PI_BY_TWO; // starts at the top, like the other shapes
        const F32 st = std::sin(t);
        const F32 x = 16.f * st * st * st;
        const F32 y = 13.f * std::cos(t) - 5.f * std::cos(2.f * t) - 2.f * std::cos(3.f * t) - std::cos(4.f * t);
        return LLVector2(x / 15.f, y / 15.f + .2f);
    }
    case Kind::Shutters:
    {
        // A six-sided iris.
        const F32 sector = F_PI / 3.f;
        F32 local = std::fmod(a + twist, sector);
        if (local < 0.f) local += sector;
        const F32 r = std::cos(sector / 2.f) / std::cos(local - sector / 2.f);
        return LLVector2(c * r, s * r);
    }
    default: return LLVector2(c, s);
    }
}

// The smallest distance from the centre to the outline, so an opening portal
// is known to cover the whole screen.
F32 reach(Kind kind)
{
    switch (kind)
    {
    case Kind::Water: return .94f;
    case Kind::Tear: return .39f;
    case Kind::Heart: return .4f;
    case Kind::Shutters: return .86f;
    default: return 1.f;
    }
}

constexpr S32 steps = 120;

void vertex(const LLVector2& p, const LLColor4& color)
{
    gGL.color4fv(color.mV);
    gGL.vertex2f(p.mV[VX], p.mV[VY]);
}

// Fills everything outside the portal: the world beyond it is hidden.
void outside(const LLVector2& centre, F32 radius, Kind kind, F32 twist, F32 distant, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < steps; ++i)
    {
        const F32 a = F_TWO_PI * F32(i) / steps, b = F_TWO_PI * F32(i + 1) / steps;
        const LLVector2 ua = outline(kind, a, twist), ub = outline(kind, b, twist);
        const LLVector2 ia = centre + ua * radius, ib = centre + ub * radius;
        const F32 aa = std::atan2(ua.mV[VY], ua.mV[VX]), ab = std::atan2(ub.mV[VY], ub.mV[VX]);
        const LLVector2 oa = centre + LLVector2(std::cos(aa), std::sin(aa)) * distant, ob = centre + LLVector2(std::cos(ab), std::sin(ab)) * distant;
        vertex(ia, color); vertex(oa, color); vertex(ob, color);
        vertex(ia, color); vertex(ob, color); vertex(ib, color);
    }
    gGL.end();
}

// A soft band along the outline, from `from` to `to` units of radius out.
void band(const LLVector2& centre, F32 radius, Kind kind, F32 twist, F32 from, F32 to, const LLColor4& inner, const LLColor4& outer)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < steps; ++i)
    {
        const F32 a = F_TWO_PI * F32(i) / steps, b = F_TWO_PI * F32(i + 1) / steps;
        const LLVector2 ua = outline(kind, a, twist), ub = outline(kind, b, twist);
        const LLVector2 ia = centre + ua * (radius + from), ib = centre + ub * (radius + from);
        const LLVector2 oa = centre + ua * (radius + to), ob = centre + ub * (radius + to);
        vertex(ia, inner); vertex(oa, outer); vertex(ob, outer);
        vertex(ia, inner); vertex(ob, outer); vertex(ib, inner);
    }
    gGL.end();
}

// The inside of the portal, brighter at its heart.
void inside(const LLVector2& centre, F32 radius, Kind kind, F32 twist, const LLColor4& middle, const LLColor4& edge)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < steps; ++i)
    {
        const F32 a = F_TWO_PI * F32(i) / steps, b = F_TWO_PI * F32(i + 1) / steps;
        vertex(centre, middle);
        vertex(centre + outline(kind, a, twist) * radius, edge);
        vertex(centre + outline(kind, b, twist) * radius, edge);
    }
    gGL.end();
}

// The glowing rim: a bright edge with light falling off both ways.
void rim(const LLVector2& centre, F32 radius, Kind kind, F32 twist, const LLColor4& glow, F32 alpha)
{
    if (alpha <= .004f) return;
    const LLColor4 clear = glow % 0.f;
    band(centre, radius, kind, twist, 2.f, 34.f, glow % (.45f * alpha), clear);
    band(centre, radius, kind, twist, -18.f, -1.f, clear, glow % (.35f * alpha));
    band(centre, radius, kind, twist, -2.f, 3.f, LLColor4(1.f, 1.f, 1.f, .9f * alpha), glow % (.95f * alpha));
}

void quad(const LLVector2& a, const LLVector2& b, const LLVector2& c, const LLVector2& d, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    vertex(a, color); vertex(b, color); vertex(c, color);
    vertex(a, color); vertex(c, color); vertex(d, color);
    gGL.end();
}

// A four-pointed twinkle.
void sparkle(const LLVector2& p, F32 size, const LLColor4& color)
{
    const F32 thin = size * .22f;
    quad(p + LLVector2(0.f, size), p + LLVector2(thin, 0.f), p + LLVector2(0.f, -size), p + LLVector2(-thin, 0.f), color);
    quad(p + LLVector2(size, 0.f), p + LLVector2(0.f, -thin), p + LLVector2(-size, 0.f), p + LLVector2(0.f, thin), color);
}

void ellipse(const LLVector2& p, F32 rx, F32 ry, const LLColor4& middle, const LLColor4& edge)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    constexpr S32 n = 32;
    for (S32 i = 0; i < n; ++i)
    {
        const F32 a = F_TWO_PI * F32(i) / n, b = F_TWO_PI * F32(i + 1) / n;
        vertex(p, middle);
        vertex(p + LLVector2(std::cos(a) * rx, std::sin(a) * ry), edge);
        vertex(p + LLVector2(std::cos(b) * rx, std::sin(b) * ry), edge);
    }
    gGL.end();
}

// What each theme adds around its portal: water light, mist and moon,
// sparkles, shutters and a scanning beam. `alpha` fades it all.
void dress(const Look& look, const LLVector2& centre, F32 radius, F32 twist, F32 alpha)
{
    if (alpha <= .004f) return;
    const F32 t = clock();
    const LLColor4 glow = look.glow;
    switch (look.kind)
    {
    case Kind::Water:
        // Refracted light: soft caustic flecks drifting round the ring.
        for (S32 i = 0; i < 26; ++i)
        {
            const F32 a = F32(i) * .9f + t * (.12f + .02f * F32(i % 3));
            const F32 d = radius * (1.12f + .1f * F32(i % 4)) + 6.f * std::sin(t * 1.3f + F32(i));
            const F32 shimmer = .35f + .3f * std::sin(t * 2.1f + F32(i) * 1.7f);
            ellipse(centre + LLVector2(std::cos(a), std::sin(a)) * d, 7.f, 2.6f, LLColor4(.8f, .98f, 1.f, shimmer * alpha), glow % 0.f);
        }
        band(centre, radius * 1.08f, Kind::Water, 0.f, -3.f, 3.f, glow % (.3f * alpha), glow % (.1f * alpha));
        break;
    case Kind::Tear:
    {
        // Moonlight above, mist drifting low across the tear.
        const LLVector2 moon = centre + LLVector2(radius * .95f, radius * .95f);
        ellipse(moon, 46.f, 46.f, LLColor4(.95f, .9f, 1.f, .25f * alpha), LLColor4(.95f, .9f, 1.f, 0.f));
        ellipse(moon, 20.f, 20.f, LLColor4(.97f, .95f, 1.f, alpha), LLColor4(.97f, .95f, 1.f, alpha));
        ellipse(moon + LLVector2(8.f, 5.f), 18.f, 18.f, look.backdrop % alpha, look.backdrop % alpha);
        for (S32 i = 0; i < 12; ++i)
        {
            const F32 drift = std::fmod(t * (14.f + 3.f * F32(i % 4)) + F32(i) * 97.f, 900.f) - 450.f;
            const LLVector2 p = centre + LLVector2(drift, -radius * (.95f + .12f * F32(i % 3)));
            ellipse(p, 110.f, 18.f, LLColor4(.86f, .8f, .92f, .09f * alpha), LLColor4(.86f, .8f, .92f, 0.f));
        }
        break;
    }
    case Kind::Heart:
        // Sparkles twinkling around the heart.
        for (S32 i = 0; i < 22; ++i)
        {
            const F32 a = F32(i) * 1.7f + t * .15f;
            const F32 d = radius * (1.2f + .18f * F32(i % 4));
            const F32 twinkle = .5f + .5f * std::sin(t * 3.f + F32(i) * 2.3f);
            sparkle(centre + LLVector2(std::cos(a) * d * 1.15f, std::sin(a) * d * .9f), 5.f + 3.f * F32(i % 3) * twinkle,
                LLColor4(1.f, 1.f, 1.f, (.35f + .65f * twinkle) * alpha));
        }
        break;
    case Kind::Shutters:
        // Six shutter blades round the iris, outlined in light.
        for (S32 i = 0; i < 6; ++i)
        {
            const F32 a = F32(i) * F_PI / 3.f + F_PI / 6.f - twist, b = a + F_PI / 3.f;
            const LLVector2 da(std::cos(a), std::sin(a)), db(std::cos(b), std::sin(b));
            const LLColor4 plate = (i % 2 ? LLColor4(.11f, .18f, .22f, 1.f) : LLColor4(.13f, .22f, .29f, 1.f)) % alpha;
            quad(centre + da * radius, centre + da * (radius + 56.f), centre + db * (radius + 56.f), centre + db * radius, plate);
            quad(centre + da * (radius + 54.f), centre + da * (radius + 57.f), centre + db * (radius + 57.f), centre + db * (radius + 54.f), glow % (.7f * alpha));
        }
        break;
    default: break;
    }
}

// The scanning beam crossing Mecha Pulse's iris, kept inside its six sides.
void scan(const Look& look, const LLVector2& centre, F32 radius, F32 alpha)
{
    if (look.kind != Kind::Shutters || alpha <= .004f) return;
    const F32 y = radius * .9f * std::sin(clock() * 1.4f);
    const F32 ay = std::abs(y);
    const F32 half = ay <= radius * .5f ? radius * .866f : (radius - ay) * 1.732f;
    const LLVector2 l = centre + LLVector2(-half, y), r = centre + LLVector2(half, y);
    quad(l, r, r + LLVector2(0.f, 26.f), l + LLVector2(0.f, 26.f), look.glow % (.18f * alpha));
    quad(l, r, r + LLVector2(0.f, 2.f), l + LLVector2(0.f, 2.f), LLColor4(.8f, .98f, 1.f, .9f * alpha));
}

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}

void text(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color, S32 maxWidth)
{
    if (value.empty()) return;
    f->renderUTF8(value, 0, F32(x), F32(y), color, LLFontGL::HCENTER, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

F32 portalRadius(const LLRect& r) { return F32(llmin(r.getWidth(), r.getHeight())) * .2f; }
LLVector2 portalCentre(const LLRect& r) { return LLVector2(F32(r.getCenterX()), F32(r.mBottom) + F32(r.getHeight()) * .56f); }
F32 farAway(const LLRect& r) { return F32(r.getWidth() + r.getHeight()) * 1.5f; }

// How big the portal must grow to clear the whole screen from its centre,
// whichever corner is furthest away.
F32 coverSize(const LLRect& r, Kind kind)
{
    const LLVector2 c = portalCentre(r);
    const F32 dx = llmax(c.mV[VX] - F32(r.mLeft), F32(r.mRight) - c.mV[VX]);
    const F32 dy = llmax(c.mV[VY] - F32(r.mBottom), F32(r.mTop) - c.mV[VY]);
    // The rim's glow reaches 34 px past the edge; keep that off screen too.
    return (std::sqrt(dx * dx + dy * dy) + 40.f) / reach(kind);
}

// Draws over the whole window after the interface, in interface units: the
// window may be scaled (display scaling or UI size), so apply the same scale
// the interface uses, or the portal covers only part of the screen.
template <typename Paint> void drawOver(Paint paint)
{
    if (!gUIProgram.isComplete()) return;
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    gUIProgram.bind();
    gGL.pushUIMatrix();
    gGL.loadUIIdentity();
    const LLVector2 scale = LLUI::getScaleFactor();
    gGL.scaleUI(scale.mV[VX], scale.mV[VY], 1.f);
    paint(LLRect(0, gViewerWindow->getWindowHeightScaled(), gViewerWindow->getWindowWidthScaled(), 0));
    gGL.flush();
    gGL.popUIMatrix();
    if (previous) previous->bind();
    else gUIProgram.unbind();
}

void start(bool hop)
{
    State& s = state();
    s.phase = Phase::Closing;
    s.since = LLFrameTimer::getElapsedSeconds();
    s.look = lookFor(AurexaGlass::premiumStyle());
    s.from = gAgent.getPositionGlobal();
    s.fromRegion = gAgent.getRegion() ? gAgent.getRegion()->getName() : std::string();
    s.fromParcel = LLViewerParcelMgr::getInstance()->getAgentParcelName();
    s.hop = hop;
    s.arrived = false;
}

// A hop inside the same region is quick: it never shows the teleport screen.
F32 closing() { return state().hop ? closeTime() * .6f : closeTime(); }

// The world closing into the portal, then the portal itself while you travel.
// `words` adds the destination and progress (the teleport screen); a hop has none.
void paint(const LLRect& r, F32 alpha, F32 percent, const std::string& message, bool words)
{
    State& s = state();
    const F32 elapsed = F32(LLFrameTimer::getElapsedSeconds() - s.since);
    if (s.phase == Phase::Closing && elapsed >= closing()) s.phase = Phase::Travel;
    const Look& look = s.look;
    const LLVector2 centre = portalCentre(r);
    const F32 radius = portalRadius(r), distant = farAway(r);

    if (s.phase == Phase::Closing)
    {
        // The world draws into the portal: everything outside it closes in.
        const F32 t = elapsed / closing();
        if (AeloMotion::reduced())
        {
            gl_rect_2d(r, look.backdrop % (AeloMotion::clamp01(t) * alpha), true);
            return;
        }
        const F32 k = easeIn(t);
        const F32 cover = coverSize(r, look.kind);
        const F32 size = cover + (radius - cover) * k;
        const F32 twist = (1.f - k) * F_PI / 6.f;
        outside(centre, size, look.kind, twist, llmax(distant, size * 3.f), look.backdrop % (llmin(1.f, t * 3.f) * alpha));
        rim(centre, size, look.kind, twist, look.glow, llmin(1.f, t * 2.f) * alpha);
        return;
    }

    // Travelling: the portal glows and turns, with where you are going beneath it.
    gl_rect_2d(r, look.backdrop % alpha, true);
    const F32 t = clock();
    // Light streaming past, out from the portal.
    for (S32 i = 0; i < 90; ++i)
    {
        const F32 a = F32(i) * 2.399f;
        const F32 run = std::fmod(F32(i * 37 % 100) / 100.f + t * (.08f + .002f * F32(i % 7)), 1.f);
        const F32 d = radius * (1.25f + 2.6f * run);
        const LLVector2 dir(std::cos(a), std::sin(a)), side(-dir.mV[VY] * .8f, dir.mV[VX] * .8f);
        const LLColor4 streak = look.glow % ((1.f - run) * .28f * alpha);
        quad(centre + dir * d + side, centre + dir * (d + 16.f) + side, centre + dir * (d + 16.f) - side, centre + dir * d - side, streak);
    }
    inside(centre, radius, look.kind, 0.f, AurexaProfileDraw::mix(look.backdrop, look.glow, .5f) % alpha,
        AurexaProfileDraw::mix(look.backdrop, look.glow, .12f) % alpha);
    // A slow swirl inside.
    for (S32 i = 0; i < 3; ++i)
    {
        const F32 a = t * (.5f + .15f * F32(i)) + F32(i) * 2.1f;
        const LLVector2 p = centre + LLVector2(std::cos(a), std::sin(a)) * radius * (.25f + .12f * F32(i));
        ellipse(p, radius * .5f, radius * .5f, look.glow % (.16f * alpha), look.glow % 0.f);
    }
    scan(look, centre, radius, alpha);
    dress(look, centre, radius, 0.f, alpha);
    rim(centre, radius, look.kind, 0.f, look.glow, alpha);
    if (!words) return;

    const S32 cx = r.getCenterX(), w = r.getWidth();
    const S32 top = S32(centre.mV[VY] - radius * 1.25f) - 40;
    const LLColor4 ink(.96f, .97f, 1.f, alpha), soft(.78f, .8f, .9f, .9f * alpha);
    text(font("Medium", true), "TRAVELLING", cx, top, soft, w - 80);
    text(font("Huge", true), message.empty() ? std::string("Teleporting") : message, cx, top - 36, ink, w - 80);
    const S32 lw = llmin(320, w - 80), y = top - 74;
    const LLRect track(cx - lw / 2, y + 2, cx + lw / 2, y - 1);
    AurexaProfileDraw::rounded(track, 1.5f, LLColor4(1.f, 1.f, 1.f, .12f * alpha), LLColor4(1.f, 1.f, 1.f, .12f * alpha));
    const S32 filled = S32(F32(lw) * llclamp(percent / 100.f, .03f, 1.f));
    AurexaProfileDraw::rounded(LLRect(track.mLeft, track.mTop, track.mLeft + filled, track.mBottom), 1.5f, look.glow % alpha, look.glow % alpha);
}
}

bool active()
{
    return state().phase != Phase::Idle;
}

bool drawTravel(const LLRect& r, F32 alpha, F32 percent, const std::string& message)
{
    State& s = state();
    const bool teleporting = gAgent.getTeleportState() != LLAgent::TELEPORT_NONE &&
        gAgent.getTeleportState() != LLAgent::TELEPORT_LOCAL;
    if (!enabled())
    {
        s.phase = Phase::Idle;
        return false;
    }
    if (teleporting && (s.phase == Phase::Idle || s.phase == Phase::Opening || s.hop)) start(false);
    if (s.phase == Phase::Idle || s.hop) return false;
    // Arriving: the progress view fades; the portal opening is drawn over everything.
    if (s.phase == Phase::Opening) return true;
    paint(r, alpha, percent, message, true);
    return true;
}

void drawArrival()
{
    State& s = state();
    const auto teleport = gAgent.getTeleportState();
    if (!enabled()) { s.phase = Phase::Idle; return; }
    // A hop within the region: no teleport screen, so the portal draws it here.
    // It starts once, when the hop begins (the state stays local for a moment after).
    static LLAgent::ETeleportState seen = LLAgent::TELEPORT_NONE;
    const bool hopStarts = teleport == LLAgent::TELEPORT_LOCAL && seen != LLAgent::TELEPORT_LOCAL;
    seen = teleport;
    if (hopStarts && (s.phase == Phase::Idle || s.phase == Phase::Opening)) start(true);
    if (s.phase == Phase::Idle) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (s.phase != Phase::Opening)
    {
        // A hop moves you at once: open as soon as the portal has closed.
        const bool hopDone = s.hop && s.phase == Phase::Travel &&
            (teleport == LLAgent::TELEPORT_NONE || (gAgent.getPositionGlobal() - s.from).magVec() > .5);
        if (teleport != LLAgent::TELEPORT_NONE && !hopDone)
        {
            if (s.hop) drawOver([](const LLRect& r) { paint(r, 1.f, 0.f, std::string(), false); });
            return;
        }
        if (s.hop && s.phase == Phase::Closing)
        {
            drawOver([](const LLRect& r) { paint(r, 1.f, 0.f, std::string(), false); });
            return;
        }
        // Here: open onto the new place. A failed teleport opens without a welcome.
        s.phase = Phase::Opening;
        s.since = now;
        const std::string region = gAgent.getRegion() ? gAgent.getRegion()->getName() : std::string();
        s.arrived = s.hop ? LLViewerParcelMgr::getInstance()->getAgentParcelName() != s.fromParcel
                          : region != s.fromRegion || (gAgent.getPositionGlobal() - s.from).magVec() > 16.;
        static LLCachedControl<bool> sound(gSavedSettings, "AeloPortalSound", true);
        if (s.arrived && !s.hop && sound()) make_ui_sound("UISndAeloPortalArrive");
    }
    const F32 elapsed = F32(now - s.since);
    const F32 opening = s.hop ? openTime() * .7f : openTime();
    const F32 total = opening + (s.arrived ? titleTime() : 0.f);
    if (elapsed >= total + .4f)
    {
        s.phase = Phase::Idle;
        return;
    }
    drawOver([elapsed, opening, total](const LLRect& r)
    {
        const State& s = state();
        const Look& look = s.look;
        const LLVector2 centre = portalCentre(r);
        const F32 radius = portalRadius(r);
        const F32 t = elapsed / opening;
        if (t < 1.f)
        {
            if (AeloMotion::reduced()) gl_rect_2d(r, look.backdrop % (1.f - t), true);
            else
            {
                // The portal opens outward onto where you arrived.
                const F32 k = AeloMotion::easeOut(t);
                const F32 size = radius + (coverSize(r, look.kind) - radius) * k;
                const F32 twist = k * F_PI / 6.f;
                outside(centre, size, look.kind, twist, llmax(farAway(r), size * 3.f), look.backdrop);
                dress(look, centre, size, twist, 1.f - k);
                rim(centre, size, look.kind, twist, look.glow, 1.f - k * k);
            }
        }
        if (!s.arrived) return;
        // The place's name rises in, rests, then fades.
        const F32 shown = elapsed - opening * .4f;
        const F32 in = AeloMotion::reduced() ? AeloMotion::clamp01(shown / .2f) : AeloMotion::easeOut(shown / .45f);
        const F32 out = AeloMotion::clamp01((total + .4f - elapsed) / .5f);
        const F32 a = in * out;
        if (a <= .004f) return;
        const S32 cx = r.getCenterX(), w = r.getWidth();
        const S32 lift = AeloMotion::reduced() ? 0 : S32((1.f - in) * 10.f);
        // A soft shade from the bottom of the screen up, so the words read over any scene.
        const S32 base = llmax(40, S32(F32(r.getHeight()) * .14f));
        AurexaProfileDraw::rounded(LLRect(r.mLeft, base + 190, r.mRight, r.mBottom), 0.f, LLColor4(0.f, 0.f, 0.f, 0.f),
            LLColor4(0.f, 0.f, 0.f, .6f * a));
        std::string place = LLViewerParcelMgr::getInstance()->getAgentParcelName();
        const std::string region = gAgent.getRegion() ? gAgent.getRegion()->getName() : std::string();
        std::string line = region;
        if (place.empty()) place = region;
        else if (gAgent.getRegion()) line += " \xC2\xB7 " + gAgent.getRegion()->getSimAccessString();
        if (place == line) line.clear();
        text(font("Medium", true), s.hop ? "NOW AT" : "ARRIVING AT", cx, base + 84 + lift, LLColor4(.85f, .87f, .95f, .9f * a), w - 80);
        text(font("Huge", true), place, cx, base + 50 + lift, LLColor4(1.f, 1.f, 1.f, a), w - 80);
        text(font("Large", false), line, cx, base + 16 + lift, LLColor4(.85f, .87f, .95f, .9f * a), w - 80);
    });
}
}
