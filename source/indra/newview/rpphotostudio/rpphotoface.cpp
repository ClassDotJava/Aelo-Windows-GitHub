/** Photo mode's face tool: the drawn face whose dots you drag.
 *
 * The drawing is the control. It shows the face as it is right now (brows,
 * lids, eyes, cheeks, mouth and jaw all move with the avatar's own), and every
 * dot on it is a part of the face you can pull. Where the dots rest, how far
 * they go and what they do to the head are in llaelofacepolicy.h.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "rpphotodraw.h"
#include "llaeloface.h"
#include "llframetimer.h"
#include "v2math.h"
#include <array>
#include <cmath>
#include <vector>

using namespace RPPhotoDraw;

namespace
{
namespace Policy = AeloFacePolicy;
using Policy::Point;
using Values = std::array<Point, Policy::kControls>;

// The drawing's place on screen: face units to interface points and back.
struct Board
{
    F32 cx = 0.f, cy = 0.f, unit = 1.f;
    LLVector2 at(F32 x, F32 y) const { return LLVector2(cx + x * unit, cy + y * unit); }
    LLVector2 at(Point p) const { return at(p.x, p.y); }
    Point back(F32 px, F32 py) const { return {(px - cx) / unit, (py - cy) / unit}; }
};
Board boardIn(const LLRect& area)
{
    Board board;
    board.unit = llmax(1.f, llmin(F32(area.getWidth()) / 2.1f, F32(area.getHeight()) / 2.52f));
    board.cx = F32(area.getCenterX());
    board.cy = F32(area.getCenterY()) + .03f * board.unit;
    return board;
}
using Line = std::vector<LLVector2>;

// A curve from a to b that passes through m.
Line through(const LLVector2& a, const LLVector2& m, const LLVector2& b, S32 steps = 18)
{
    const LLVector2 pull = m * 2.f - (a + b) * .5f;
    Line out;
    out.reserve(size_t(steps) + 1);
    for (S32 i = 0; i <= steps; ++i)
    {
        const F32 t = F32(i) / F32(steps), u = 1.f - t;
        out.push_back(a * (u * u) + pull * (2.f * u * t) + b * (t * t));
    }
    return out;
}
// How high that same curve is at a place across it (m sits midway across).
F32 heightAt(const LLVector2& a, const LLVector2& m, const LLVector2& b, F32 x)
{
    const F32 t = llclamp((x - a.mV[VX]) / llmax(1e-3f, b.mV[VX] - a.mV[VX]), 0.f, 1.f), u = 1.f - t;
    const F32 pull = m.mV[VY] * 2.f - (a.mV[VY] + b.mV[VY]) * .5f;
    return a.mV[VY] * u * u + pull * 2.f * u * t + b.mV[VY] * t * t;
}
// A line of any width with round ends.
void ribbon(const Line& p, F32 width, const LLColor4& color)
{
    if (p.size() < 2) return;
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (size_t i = 0; i < p.size(); ++i)
    {
        LLVector2 along = p[llmin(i + 1, p.size() - 1)] - p[i ? i - 1 : 0];
        if (along.normalize() < 1e-4f) along.set(1.f, 0.f);
        const F32 nx = -along.mV[VY] * width * .5f, ny = along.mV[VX] * width * .5f;
        gGL.vertex2f(p[i].mV[VX] + nx, p[i].mV[VY] + ny);
        gGL.vertex2f(p[i].mV[VX] - nx, p[i].mV[VY] - ny);
    }
    gGL.end();
    if (color.mV[VALPHA] > .98f && width > 2.5f)
    {
        dot(p.front().mV[VX], p.front().mV[VY], width * .5f, color);
        dot(p.back().mV[VX], p.back().mV[VY], width * .5f, color);
    }
}
// The area between two lines drawn with the same number of points.
void between(const Line& upper, const Line& lower, const LLColor4& color)
{
    const size_t n = llmin(upper.size(), lower.size());
    if (n < 2) return;
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (size_t i = 0; i < n; ++i)
    {
        gGL.vertex2f(upper[i].mV[VX], upper[i].mV[VY]);
        gGL.vertex2f(lower[i].mV[VX], lower[i].mV[VY]);
    }
    gGL.end();
}
// A disc, shown only between an upper and a lower edge: an eye's colour between its lids.
template<class Upper, class Lower>
void discBetween(F32 cx, F32 cy, F32 r, const LLColor4& color, const Upper& upper, const Lower& lower)
{
    constexpr S32 steps = 24;
    untextured();
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i <= steps; ++i)
    {
        const F32 x = cx - r + 2.f * r * F32(i) / F32(steps), dx = x - cx, half = std::sqrt(llmax(0.f, r * r - dx * dx));
        const F32 high = llmin(cy + half, upper(x)), low = llmax(cy - half, lower(x)), mid = (high + low) * .5f;
        gGL.vertex2f(x, high > low ? high : mid);
        gGL.vertex2f(x, high > low ? low : mid);
    }
    gGL.end();
}

// The face itself, for the values given. fine: the full drawing; otherwise a small picture of it.
void paint(const Board& board, const Values& value, bool eyesFree, bool fine, const LLColor4& accent)
{
    Values place{};
    for (int c = 0; c < Policy::kControls; ++c) place[size_t(c)] = Policy::spot(c, value[size_t(c)]);
    const F32 u = board.unit, thin = fine ? 1.f : .55f;
    const LLColor4 line(.96f, .97f, 1.f, 1.f), faint = white(fine ? .4f : .5f), skin(.82f, .85f, .96f, fine ? .12f : .16f);
    const F32 open = llmax(0.f, -value[Policy::Jaw].y), sway = value[Policy::Jaw].x * .05f;

    // The head. Below the cheeks the jaw carries the outline with it.
    {
        Line rim;
        rim.reserve(58);
        for (S32 i = 0; i <= 56; ++i)
        {
            const F32 a = F_TWO_PI * F32(i) / 56.f, s = std::sin(a), c = std::cos(a), low = llclamp(-s, 0.f, 1.f);
            rim.push_back(board.at(c * (.80f - .30f * low * low) + sway * low * low, .04f + s * (s >= 0.f ? 1.04f : 1.02f + open * .15f)));
        }
        untextured();
        gGL.color4fv(skin.mV);
        gGL.begin(LLRender::TRIANGLE_FAN);
        gGL.vertex2f(board.cx, board.cy);
        for (const auto& p : rim) gGL.vertex2f(p.mV[VX], p.mV[VY]);
        gGL.end();
        ribbon(rim, llmax(1.5f * thin, u * .012f), faint);
        if (fine)
            for (const F32 side : {-1.f, 1.f})
                ribbon(through(board.at(side * .795f, .30f), board.at(side * .90f, .12f), board.at(side * .775f, -.08f), 10), llmax(1.5f, u * .012f), faint);
    }

    // Cheeks: a blush that rises and warms as they lift.
    for (const int c : {int(Policy::CheekL), int(Policy::CheekR)})
    {
        const LLVector2 p = board.at(place[size_t(c)]);
        const F32 lift = llmax(0.f, value[size_t(c)].y);
        glowDot(p.mV[VX], p.mV[VY], u * (.17f + .04f * lift), LLColor4(1.f, .55f, .68f, .20f + .14f * lift));
    }

    // Brows: one stroke through their three dots.
    for (const int side : {0, 1})
    {
        const size_t inner = size_t(side ? Policy::BrowInnerR : Policy::BrowInnerL), mid = size_t(side ? Policy::BrowMidR : Policy::BrowMidL),
            outer = size_t(side ? Policy::BrowOuterR : Policy::BrowOuterL);
        ribbon(through(board.at(place[inner]), board.at(place[mid]), board.at(place[outer]), fine ? 18 : 8), llmax(3.f * thin, u * .05f), line);
    }

    // Eyes. Free eyes look around by themselves, so the drawing keeps them in the middle.
    const Point gaze = eyesFree ? Point() : value[Policy::Gaze];
    const Policy::Spec& eye = Policy::specs[Policy::Gaze];
    for (const int side : {0, 1})
    {
        const F32 ex = side ? -eye.restX : eye.restX, ey = eye.restY, half = .19f;
        const F32 top = place[size_t(side ? Policy::LidUpperR : Policy::LidUpperL)].y, bottom = place[size_t(side ? Policy::LidLowerR : Policy::LidLowerL)].y;
        const LLVector2 a = board.at(ex - half, ey - .012f), b = board.at(ex + half, ey - .012f);
        if (top - bottom < .03f)
        {
            // Shut: one line, the way a closed lid lies.
            ribbon(through(a, board.at(ex, (top + bottom) * .5f - .012f), b, fine ? 18 : 8), llmax(2.2f * thin, u * .028f), line);
            continue;
        }
        const LLVector2 high = board.at(ex, top), low = board.at(ex, bottom);
        const Line upper = through(a, high, b, fine ? 18 : 8), lower = through(a, low, b, fine ? 18 : 8);
        between(upper, lower, LLColor4(.97f, .97f, 1.f, .96f));
        // The coloured part and the pupil show only between the lids.
        const auto above = [&](F32 x) { return heightAt(a, high, b, x); };
        const auto below = [&](F32 x) { return heightAt(a, low, b, x); };
        const LLVector2 iris = board.at(ex + gaze.x * eye.reachX, ey + gaze.y * eye.reachUp);
        discBetween(iris.mV[VX], iris.mV[VY], u * .088f, LLColor4(accent.mV[0], accent.mV[1], accent.mV[2], 1.f), above, below);
        discBetween(iris.mV[VX], iris.mV[VY], u * .042f, LLColor4(.04f, .04f, .07f, 1.f), above, below);
        if (fine) discBetween(iris.mV[VX] + u * .03f, iris.mV[VY] + u * .03f, u * .016f, white(.92f), above, below);
        ribbon(upper, llmax(2.2f * thin, u * .028f), line);
        if (fine) ribbon(lower, llmax(1.4f, u * .014f), faint);
    }

    // Nose: its underside, and a hint of the bridge.
    {
        const Point n = place[Policy::Nose];
        ribbon(through(board.at(n.x - .075f, n.y - .03f), board.at(n.x, n.y - .075f), board.at(n.x + .075f, n.y - .03f), 10), llmax(1.8f * thin, u * .02f), fine ? line : faint);
        if (fine) ribbon(through(board.at(.055f, .13f), board.at(.03f + n.x * .5f, 0.f), board.at(n.x + .04f, n.y), 8), llmax(1.2f, u * .012f), faint);
    }

    // Mouth: the lips follow their corners a little, and the jaw opens them.
    {
        const Point right = place[Policy::MouthR], left = place[Policy::MouthL];
        Point up = place[Policy::LipUpper], down = place[Policy::LipLower];
        const F32 carry = ((right.y + left.y) * .5f - Policy::specs[Policy::MouthL].restY) * .3f;
        up.y += carry;
        down.y += carry - open * .16f;
        down.x += sway;
        const LLVector2 a = board.at(right), b = board.at(left);
        F32 topEdge = up.y - .042f, lowEdge = down.y + .05f;
        const bool parted = topEdge - lowEdge > .012f;
        if (!parted) topEdge = lowEdge = (topEdge + lowEdge) * .5f;
        const S32 steps = fine ? 18 : 8;
        const Line outerTop = through(a, board.at(up), b, steps), innerTop = through(a, board.at(up.x, topEdge), b, steps),
            innerLow = through(a, board.at(down.x, lowEdge), b, steps), outerLow = through(a, board.at(down), b, steps);
        if (parted)
        {
            between(innerTop, innerLow, LLColor4(.07f, .03f, .06f, .94f));
            // A glimpse of teeth under the top lip.
            const F32 gap = topEdge - lowEdge;
            if (gap > .04f) between(innerTop, through(a, board.at(up.x, topEdge - llmin(.035f, gap * .4f)), b, steps), white(.9f));
        }
        between(outerTop, innerTop, LLColor4(.93f, .46f, .58f, .95f));
        between(innerLow, outerLow, LLColor4(.97f, .55f, .66f, .95f));
        if (!parted) ribbon(innerTop, llmax(1.4f * thin, u * .014f), LLColor4(.26f, .1f, .17f, .85f));
    }

    // Chin.
    if (fine)
    {
        const F32 chin = place[Policy::Jaw].y;
        ribbon(through(board.at(sway - .12f, chin + .115f), board.at(sway, chin + .085f), board.at(sway + .12f, chin + .115f), 8), llmax(1.2f, u * .012f), faint);
    }
    untextured();
}

// A dot on the drawing. The eyes' dot is drawn on both pupils; shift says how far across the second one sits.
struct Dot { int control = 0; F32 shift = 0.f; LLVector2 at; };
// How close the pointer must be to take a dot.
constexpr F32 kReach = 15.f;
int closest(const std::vector<Dot>& dots, F32 x, F32 y)
{
    int best = -1;
    F32 least = kReach * kReach;
    for (size_t i = 0; i < dots.size(); ++i)
    {
        const F32 dx = dots[i].at.mV[VX] - x, dy = dots[i].at.mV[VY] - y, d = dx * dx + dy * dy;
        if (d < least) { least = d; best = int(i); }
    }
    return best;
}
// The last dot pressed, so a second press soon after can put it back.
struct Press { int control = -1; F64 at = 0.; };
Press& lastPress() { static Press p; return p; }
}

void RPPhotoStudio::Controller::drawFace(const LLRect& area, const LLRect& view, S32 mx, S32 my, bool inside)
{
    const Board board = boardIn(area);
    Values value{};
    for (int c = 0; c < Policy::kControls; ++c) value[size_t(c)] = AeloFace::shown(c);
    const LLColor4 accent = accentColor();
    fill(area, 18.f, white(.045f));
    paint(board, value, AeloFace::eyes() == Policy::EyesFree, true, accent);

    // The dots. Each is a part of the face; the closest one to the pointer is the one you take.
    std::vector<Dot> dots;
    dots.reserve(size_t(Policy::kControls) + 1);
    for (int c = 0; c < Policy::kControls; ++c)
    {
        const Point p = Policy::spot(c, value[size_t(c)]);
        dots.push_back({c, 0.f, board.at(p)});
        if (c == Policy::Gaze)
        {
            const F32 across = -2.f * Policy::specs[size_t(c)].restX;
            dots.push_back({c, across, board.at(p.x + across, p.y)});
        }
    }
    const bool dragging = bool(mDrag);
    const int pointed = inside && !dragging && area.pointInRect(mx, my) ? closest(dots, F32(mx), F32(my)) : -1;
    for (size_t i = 0; i < dots.size(); ++i)
    {
        const Dot& d = dots[i];
        const bool over = pointed >= 0 && dots[size_t(pointed)].control == d.control;
        const bool changed = std::fabs(value[size_t(d.control)].x) > .02f || std::fabs(value[size_t(d.control)].y) > .02f;
        dot(d.at.mV[VX], d.at.mV[VY], over ? 7.5f : 6.f, LLColor4(.03f, .04f, .07f, .86f));
        dot(d.at.mV[VX], d.at.mV[VY], over ? 5.5f : 4.f, changed ? LLColor4(accent.mV[0], accent.mV[1], accent.mV[2], 1.f) : paper);
    }
    LLRect grab(area);
    grab.intersectWith(view);
    if (grab.getWidth() > 8 && grab.getHeight() > 8)
    {
        ChromeHit hit;
        hit.rect = grab;
        // The first call is the press itself: it finds the dot and notes where on it you took hold.
        hit.drag = [board, dots, pressed = false, taken = -1, offX = 0.f, offY = 0.f](S32 x, S32 y) mutable
        {
            if (!pressed)
            {
                pressed = true;
                taken = closest(dots, F32(x), F32(y));
                if (taken < 0) return;
                const Dot& d = dots[size_t(taken)];
                const F64 now = LLFrameTimer::getElapsedSeconds();
                auto& last = lastPress();
                // Twice on the same dot puts it back.
                if (last.control == d.control && now - last.at < .4)
                {
                    AeloFace::rest(d.control);
                    last.control = -1;
                    taken = -1;
                    return;
                }
                last.control = d.control;
                last.at = now;
                offX = d.at.mV[VX] - F32(x);
                offY = d.at.mV[VY] - F32(y);
                return;
            }
            if (taken < 0) return;
            const Dot& d = dots[size_t(taken)];
            Point where = board.back(F32(x) + offX, F32(y) + offY);
            where.x -= d.shift;
            AeloFace::set(d.control, Policy::valueAt(d.control, where));
        };
        mChromeHits.push_back(std::move(hit));
    }
    if (pointed >= 0)
    {
        const Dot& d = dots[size_t(pointed)];
        const std::string name = Policy::specs[size_t(d.control)].name;
        const S32 px = S32(std::lround(d.at.mV[VX])), py = S32(std::lround(d.at.mV[VY])), wide = fontSmall()->getWidth(name) + 16;
        const S32 left = llclamp(px - wide / 2, area.mLeft + 2, llmax(area.mLeft + 2, area.mRight - 2 - wide));
        const LLRect tip(left, py + 36, left + wide, py + 15);
        fill(tip, 10.f, darkSheet);
        label(fontSmall(), name, tip.getCenterX(), tip.getCenterY(), ink);
    }
    untextured();
}

// A small picture of a ready-made expression, for its tile.
void RPPhotoStudio::Controller::drawFaceSmall(const LLRect& b, S32 preset)
{
    fill(b, 10.f, LLColor4(.15f, .165f, .23f, 1.f));
    LLRect room(b);
    room.stretch(-3);
    paint(boardIn(room), Policy::preset(preset), true, false, accentColor());
}
