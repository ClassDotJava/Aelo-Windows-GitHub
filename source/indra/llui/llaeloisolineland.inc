// SPDX-License-Identifier: LGPL-2.1-only
// Included in AeloNativePremium after llaeloisoline.inc. The landscape of the
// ISOLINE HUD, sized for windows: a title bar is a small horizon whose hill
// carries the window's buttons, a question stands on the ground its buttons
// stand on, and a pop-up is a piece of land with a ridge for its top edge.
// Text, fields and hit areas never move. Everything is at rest within about a
// second, and is simply there with Reduce motion on.
namespace Isoline
{
using AeloFluid::Part;
using Spot = std::array<F32, 2>;

inline LLColor4 signal()
{
    if (customFinish(artwork.id)) return SignatureFinish::accent(SignatureFinish::paper(artwork.id));
    if (isTrace(artwork.id)) return TraceStyle::accent();
    if (isSidekick(artwork.id)) return Sidekick::cobalt();
    return isMeridian(artwork.id) ? Meridian::palette().accent : LLColor4(.98f,.28f,.12f,1.f);
}
inline Paper paper(std::string_view id)
{
    if (customFinish(id)) return SignatureFinish::paper(id);
    if (isTrace(id)) return TraceStyle::paper();
    if (isSidekick(id)) return Sidekick::paper();
    Paper page(id == "isoline_dark");
    if (isMeridian(id))
    {
        const auto& p = Meridian::palette();
        page.meridian = true;
        page.face = p.face;
        page.raised = p.raised;
        page.ink = p.ink;
        page.muted = p.muted;
        page.rule = p.rule;
    }
    return page;
}
inline bool lively()
{
    return artwork.motion && AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
        gFocusMgr.getAppHasFocus();
}
inline F32 glide(const void* who, Part part, F32 target, AeloFluid::Feel feel = AeloFluid::smooth)
{
    if (artwork.id == "seam" && (!SignatureFinish::worldMotion || !lively())) return target;
    return who && !AeloAppearance::tokens.reduceMotion && (!(isMeridian(artwork.id) || isSidekick(artwork.id)) || lively()) ? AeloFluid::follow(who, part, target, feel) : target;
}
inline F32 unit(F32 v) { return llclamp(v, 0.f, 1.f); }
inline F32 ease(F32 v) { v = 1.f - unit(v); return 1.f - v * v * v; }
inline F32 bend(F32 v) { v = unit(v); return v * v * (3.f - 2.f * v); }
// Arrives a little past its place and settles.
inline F32 settle(F32 v) { v = unit(v) - 1.f; return 1.f + 2.3f * v * v * v + 1.3f * v * v; }
inline F32 bell(F32 v) { return std::exp(-v * v); }
// Each window has ground of its own, and keeps it.
inline F32 seed(const void* who)
{
    return F32((reinterpret_cast<std::uintptr_t>(who) >> 4) * 2654435761u % 628u) * .01f;
}

// Seconds since a surface appeared, and since it last came to the front.
struct Moment { F32 open, rouse; };
inline Moment moment(const void* who, bool front)
{
    constexpr F32 rest = 60.f;
    struct Scene { const void* who = nullptr; F64 opened = 0., roused = 0., seen = 0.; bool front = false; };
    static std::array<Scene, 48> scenes;
    if (!who) return {rest, rest};
    const F64 now = LLFrameTimer::getElapsedSeconds();
    Scene *found = nullptr, *spare = &scenes[0];
    for (auto& each : scenes)
    {
        if (each.who == who) { found = &each; break; }
        if (each.seen < spare->seen) spare = &each;
    }
    if (!found)
    {
        // With every place in use the newcomer just appears.
        if (spare->who && now - spare->seen < .5) return {rest, rest};
        found = spare;
        found->who = nullptr;
    }
    if (!found->who || now - found->seen > .5) *found = {who, now, now, now, front};
    if (front && !found->front) found->roused = now;
    found->front = front;
    found->seen = now;
    if (!lively()) return {rest, rest};
    const Moment m{F32(now - found->opened), F32(now - found->roused)};
    if (m.open < 1.4f || m.rouse < 1.1f) AeloAppearance::premiumArtPainted = true;
    return m;
}

inline void put(F32 x, F32 y, const LLColor4& c, F32 alpha = 1.f)
{
    gGL.color4f(c.mV[0], c.mV[1], c.mV[2], c.mV[3] * alpha);
    gGL.vertex2f(x, y);
}
inline void plain() { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); }

// A soft-edged line. point(i) is a place, tone(i) its colour and opacity.
template<class Point, class Tone>
inline void trace(S32 count, const Point& point, const Tone& tone, F32 half)
{
    if (count < 2) return;
    count = llmin(count, 900);
    const F32 edge = half + .75f;
    for (const F32 way : {-1.f, 1.f})
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i < count; ++i)
        {
            const Spot here = point(i), a = point(llmax(0, i - 1)), b = point(llmin(count - 1, i + 1));
            F32 nx = a[1] - b[1], ny = b[0] - a[0];
            const F32 length = llmax(.01f, std::sqrt(nx * nx + ny * ny));
            nx /= length; ny /= length;
            const LLColor4 color = tone(i);
            put(here[0], here[1], color);
            put(here[0] + nx * way * edge, here[1] + ny * way * edge, color, half > .8f ? .16f : 0.f);
        }
        gGL.end();
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Fills between two heights of x.
template<class Low, class High>
inline void between(S32 count, F32 left, F32 step, F32 right, const Low& low, const High& high, const LLColor4& color)
{
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i < count; ++i)
    {
        const F32 x = llmin(right, left + step * i), bottom = low(x);
        put(x, llmax(bottom, high(x)), color);
        put(x, bottom, color);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// How far a rounded corner has come in at x.
inline F32 corner(F32 x, F32 left, F32 right, F32 radius)
{
    const F32 d = radius - llmin(x - left, right - x);
    return d <= 0.f ? 0.f : d >= radius ? radius : radius - std::sqrt(radius * radius - d * d);
}

// Where the line glows: its tip as it is drawn, and a pulse when a window comes forward.
struct Glow
{
    F32 left, width, open, rouse;
    F32 drawn() const { return ease(open / .70f); }
    F32 at(F32 x) const
    {
        F32 heat = 0.f;
        if (open < 1.2f)
            heat = llmax(1.f - open / 1.2f, bell((x - left - width * drawn()) / 34.f) * unit((1.f - open) * 3.f));
        if (rouse < 1.f && open > 1.f)
            heat = llmax(heat, bell((x - left - (width + 80.f) * bend(rouse / .85f) + 40.f) / 30.f) * unit((1.f - rouse) * 3.f));
        return heat;
    }
};

// The title bar. The sky holds the title; the ridge climbs after it to the top
// edge of the window, and the buttons stand on that hill.
// Words: where the title starts and ends. Keys: the left edge of the buttons.
inline void horizon(const void* who, const LLRect& box, S32 header, F32 wordsFrom, F32 wordsTo, F32 keys, bool front,
    const Paper& p, F32 alpha, F32 radius = 10.f)
{
    const F32 left = F32(box.mLeft) + 1.f, right = F32(box.mRight) - 1.f, top = F32(box.mTop) - 1.f;
    const F32 wide = right - left, ground = F32(box.mTop - header) + 2.5f, rise = top - ground;
    if (wide < 40.f || rise < 8.f || alpha <= 0.f) return;
    if (p.signatureFinish())
    {
        const Moment now = moment(who, front);
        return SignatureFinish::title(p,box,header,wordsTo,keys,front,alpha,now.open,now.rouse,unit(glide(who, Part::Focus, front ? 1.f : 0.f)));
    }
    if (p.trace || p.sidekick)
    {
        const Moment now = moment(who, front);
        const F32 shown = unit(glide(who, Part::Focus, front ? 1.f : 0.f));
        if (p.trace)
        {
            TraceStyle::title(box,header,wordsTo,keys,front,alpha);
            return SignatureFinish::source(box,header,wordsTo,keys,alpha,now.open,now.rouse,shown);
        }
        Sidekick::title(box, header, front, alpha);
        return SignatureFinish::companion(box,header,wordsTo,keys,alpha,now.open,now.rouse,shown);
    }
    if (p.meridian)
    {
        const Moment now = moment(who, front);
        const F32 shown = unit(glide(who, Part::Focus, front ? 1.f : 0.f));
        return Meridian::horizon(box, header, wordsTo, keys, shown, now.open, Meridian::seconds(front), alpha);
    }
    const Moment now = moment(who, front);
    const Glow glow{left, wide, now.open, now.rouse};
    const F32 to = llclamp(keys - 3.f, left + 24.f, right - radius);
    const F32 run = llclamp(to - wordsTo - 10.f, 6.f, 34.f + rise * 1.7f), from = to - run;
    const F32 own = seed(who), up = settle((now.open - .08f) / .62f), t = front ? phase(true) : 0.f;
    const F32 shown = glide(who, Part::Focus, front ? 1.f : 0.f);
    const auto ridge = [&](F32 x)
    {
        const F32 climb = bend((x - from) / run);
        return ground + (1.f - climb) * (1.1f * std::sin(x * .023f + own) + .8f * std::sin(x * .051f + 2.3f * own)) + rise * climb * up;
    };
    const auto roof = [&](F32 x) { return top - corner(x, left, right, radius - 1.f); };
    const auto line = [&](F32 x) { return llmin(ridge(x), roof(x) + .5f); };
    const S32 count = llclamp(S32(wide / 4.f), 12, 420) + 1;
    const F32 step = wide / F32(count - 1);
    const auto x = [&](S32 i) { return llmin(right, left + step * i); };
    // Words stay on clear sky.
    const auto clear = [&](F32 at) { return unit(llmax(wordsFrom - 10.f - at, at - wordsTo - 6.f) / 16.f); };
    plain();
    between(count, left, step, right, line, roof, p.raised % alpha);

    // The hill's own contours, gathered on its slope.
    for (S32 k = 1; k <= 3; ++k)
        trace(count, [&](S32 i) { return Spot{x(i), llmin(ridge(x(i) - k * 5.5f) - k * 2.2f, roof(x(i)) - 2.f * k)}; }, [&](S32 i)
        {
            const F32 at = x(i), y = ridge(at - k * 5.5f) - k * 2.2f;
            return p.ink % (alpha * (.30f - .06f * k) * (.5f + .5f * shown) * unit((at - from) / 18.f) * unit((keys + 20.f - at) / 30.f) *
                unit((y - ground + 1.5f) * .4f));
        }, .3f);
    // Its echoes in the sky, nested along the same slope.
    for (S32 k = 1; k <= 3; ++k)
    {
        const auto echo = [&](F32 at) { return ridge(at + k * 6.5f) + k * 2.7f + .9f * shown * std::sin(at * .031f + t + k * 1.1f); };
        trace(count, [&](S32 i) { return Spot{x(i), llmin(echo(x(i)), top)}; }, [&](S32 i)
        {
            const F32 at = x(i);
            return AurexaProfileDraw::mix(p.ink, signal(), glow.at(at)) % (alpha * (.36f - .085f * k) * (.55f + .45f * shown) * clear(at) *
                unit((at - left) / 14.f) * unit((roof(at) - 1.f - echo(at)) * .6f));
        }, .35f);
    }
    // The ridge, drawing itself in from the title's side.
    const S32 drawn = llclamp(S32(F32(count) * glow.drawn()), 2, count);
    const LLColor4 tone = AurexaProfileDraw::mix(AurexaProfileDraw::mix(p.rule, p.ink, .34f), p.ink, shown);
    trace(drawn, [&](S32 i) { return Spot{x(i), line(x(i))}; }, [&](S32 i)
    {
        return AurexaProfileDraw::mix(tone, signal(), glow.at(x(i))) % (alpha * unit((x(i) - left) / 6.f) * unit((right - x(i)) / (radius + 14.f)));
    }, .85f);
    // The survey marker from the overview walks the ridge of the window in front.
    if (t == 0.f || shown < .5f || now.open < .8f) return;
    const F32 at = left + 16.f + (to - left - 26.f) * (.5f - .5f * std::cos(t * .5f)), foot_ = line(at), seen = alpha * clear(at) * unit((roof(at) - foot_ - 5.f) * .5f);
    if (seen < .02f) return;
    const F32 beat = .5f + .5f * std::sin(t * 2.f);
    gl_rect_2d(ll_round(at), ll_round(foot_ + 5.f), ll_round(at) + 1, ll_round(foot_), signal() % seen);
    dot(at + .5f, foot_ + 6.f, 7, signal() % (seen * .30f * beat));
    dot(at + .5f, foot_ + 6.f, 3, signal() % seen);
}

// Two low hills in the window's foot, clear of its content.
inline void foot(const LLRect& box, const LLColor4& ink, F32 t)
{
    const F32 wide = llmin(220.f, F32(box.getWidth()) * .5f), left = F32(box.getCenterX()) - wide * .5f, low = F32(box.mBottom) + 1.5f;
    plain();
    for (S32 k = 0; k < 3; ++k)
        trace(41, [&](S32 i)
        {
            const F32 u = F32(i) / 40.f;
            return Spot{left + wide * u, low + (2.1f + 1.f * k) * (bell((u - .38f - .012f * std::sin(t + k)) / .13f) + .62f * bell((u - .66f) / .10f)) + .9f * k};
        }, [&](S32 i) { const F32 u = F32(i) / 40.f; return ink % ((.34f - .09f * k) * 4.f * u * (1.f - u)); }, .3f);
}

// A pop-up: a card whose top edge is a ridge, with echoes over the world
// behind it. The hill is decoration above the card; the card itself is unchanged.
inline void crest(const void* who, const LLRect& box, F32 radius, F32 rise, const Paper& p, F32 alpha, F32 heat = 0.f)
{
    // Menus and tips need their full width for labels and shortcut keys.
    if (SignatureFinish::nightEdition(p)) return SignatureFinish::nightCard(p, box, alpha, heat);
    if (p.signatureFinish()) return SignatureFinish::window(p,box,alpha);
    if (p.trace) return TraceStyle::window(box,alpha);
    if (box.isEmpty() || alpha <= 0.f) return;
    if (p.sidekick)
    {
        Sidekick::shell(box, llmax(10.f, radius), alpha);
        if (box.getWidth() > 68 && box.getHeight() > 15)
            Sidekick::strip(box.getCenterX() - 20, box.getCenterX() + 20, box.mTop - 2, phase(true), alpha);
        return;
    }
    if (p.meridian)
    {
        // A little sun comes up behind the card, then the card is drawn over it.
        const F32 up = Meridian::land(moment(who, false).open / .6f), size = llmin(8.f, rise * .85f);
        if (rise >= 6.f && box.getWidth() > 64)
            Meridian::luminary(F32(box.getCenterX()), F32(box.mTop) - size + size * 1.15f * up, size, alpha * up, .7f, 1.f, Meridian::seconds() * .10f);
        Meridian::plate(box, radius, alpha);
        Meridian::gleam(F32(box.mLeft) + radius, F32(box.mRight) - radius, F32(box.mTop) - .5f, Meridian::seconds(), alpha);
        return;
    }
    plate(box, radius, p.rule % alpha, p.face % alpha);
    const F32 left = F32(box.mLeft) + radius * .7f, right = F32(box.mRight) - radius * .7f, wide = right - left, top = F32(box.mTop) - .5f;
    if (wide < 40.f || rise < 2.f) return;
    const Moment now = moment(who, false);
    const Glow glow{left, wide, now.open, 60.f};
    const F32 own = seed(who), up = settle(now.open / .5f);
    const F32 middle = left + wide * (.26f + .48f * (.5f + .5f * std::sin(own * 5.f)));
    const F32 spread = llclamp(wide * .12f, 15.f, 58.f), beside = middle + (middle < (left + right) * .5f ? 1.9f : -1.9f) * spread;
    const auto hill = [&](F32 x)
    {
        const F32 ends = bend(llmin(x - left, right - x) / 18.f);
        return rise * up * ends * llmin(1.f, bell((x - middle) / spread) + .46f * bell((x - beside) / (spread * .7f)));
    };
    const S32 count = llclamp(S32(wide / 4.f), 12, 420) + 1;
    const F32 step = wide / F32(count - 1);
    const auto x = [&](S32 i) { return llmin(right, left + step * i); };
    plain();
    between(count, left, step, right, [&](F32) { return top - .5f; }, [&](F32 at) { return top + hill(at); }, p.face % alpha);
    // Over the world the echoes are always the light tone.
    const LLColor4& pale = p.ink.mV[0] > p.face.mV[0] ? p.ink : p.face;
    for (S32 k = 1; k <= 3; ++k)
        trace(count, [&](S32 i) { const F32 at = x(i); return Spot{at, top + hill(at) * (1.f + .10f * k) + k * rise * .26f}; }, [&](S32 i)
        {
            const F32 at = x(i);
            return AurexaProfileDraw::mix(pale, signal(), glow.at(at)) % (alpha * (.58f - .15f * k) * unit(hill(at) / (rise * .45f) - .25f));
        }, .35f);
    for (S32 k = 1; k <= 2; ++k)
        trace(count, [&](S32 i) { const F32 at = x(i); return Spot{at, top + hill(at) * (1.f - .13f * k) - k * 2.1f}; }, [&](S32 i)
        { return p.ink % (alpha * (.26f - .08f * k) * unit(hill(x(i)) / (rise * .5f) - .3f)); }, .3f);
    // It draws itself from the hill outwards.
    const F32 reach = wide * glow.drawn();
    trace(count, [&](S32 i) { return Spot{x(i), top + hill(x(i))}; }, [&](S32 i)
    {
        const F32 at = x(i), far_ = std::abs(at - middle);
        const F32 warm = llmax(heat, now.open < 1.1f ? llmax(1.f - now.open / 1.1f, bell((far_ - reach) / 30.f) * unit(1.1f - now.open)) : 0.f);
        return AurexaProfileDraw::mix(p.ink, signal(), warm) % (alpha * unit((reach - far_) / 12.f) * unit(llmin(at - left, right - at) / 16.f));
    }, .85f);
}

// The line where a question's ground begins. room is the free height round it.
struct Ground
{
    F32 left, right, level, high, own, up;
    Ground(const void* who, const LLRect& box, F32 level_, F32 room, F32 open):
        left(F32(box.mLeft) + 1.f), right(F32(box.mRight) - 1.f), level(level_), high(llclamp(room * .42f, .6f, 5.f)), own(seed(who)),
        up(settle(open / .6f)) {}
    F32 at(F32 x) const
    {
        const F32 wide = right - left, u = (x - left) / wide;
        return level + high * up * (.95f * bell((u - .80f) / .13f) - .30f + .55f * bell((u - .30f - .05f * std::sin(own)) / .15f)
            + .16f * std::sin(x * .045f + own));
    }
};
inline void ground(const void* who, const LLRect& box, F32 level, F32 room, const Paper& p, F32 alpha, bool fill, F32 heat = 0.f, F32 radius = 10.f)
{
    if (p.signatureFinish())
    {
        if (fill) SignatureFinish::window(p,box,alpha);
        return;
    }
    if (p.trace)
    {
        if (fill) TraceStyle::window(box,alpha);
        return;
    }
    if (p.sidekick)
    {
        if (fill) Sidekick::shell(box, radius, alpha);
        if (room > 3.f) Sidekick::strip(box.mLeft + 12, box.mRight - 12, ll_round(level), phase(true), alpha);
        return;
    }
    if (p.meridian)
    {
        // The line is a shore: the sun rests on it, and the buttons stand at the water.
        const auto& sky = Meridian::palette();
        const auto& air = Meridian::air();
        const Moment now = moment(who, true);
        const F32 from = F32(box.mLeft) + 1.f, to = F32(box.mRight) - 1.f, wide = to - from;
        if (fill) Meridian::plate(box, radius, alpha);
        if (wide < 60.f || alpha <= 0.f) return;
        const F32 up = Meridian::land((now.open - .05f) / .8f), sunX = from + wide * (fill ? .82f : .5f), size = llmin(9.f, room * .48f);
        if (fill && size > 3.f)
        {
            Meridian::luminary(sunX, level - size + size * 1.35f * up, size, alpha * up, .8f, 1.f, Meridian::seconds() * .10f);
            const S32 count = llclamp(S32(wide / 6.f), 12, 420) + 1;
            const F32 step = wide / F32(count - 1), low = F32(box.mBottom) + 1.f;
            plain();
            between(count, from, step, to, [&](F32 at) { return low + corner(at, from, to, radius - 1.f); }, [&](F32) { return level; },
                AurexaProfileDraw::mix(sky.face, sky.shade, .6f) % alpha);
        }
        const auto warm = AurexaProfileDraw::mix(AurexaProfileDraw::mix(sky.rule, sky.accent, .25f), LLColor4(.88f, .40f, .28f, 1.f), heat);
        const F32 reach = wide * ease(now.open / .7f);
        Meridian::ribbon(61, [&](S32 i) { return Spot{from + wide * F32(i) / 60.f, level}; }, [&](S32 i)
        {
            const F32 at = from + wide * F32(i) / 60.f, light = bell((at - sunX) / llmin(90.f, wide * .28f));
            return AurexaProfileDraw::mix(warm, sky.light ? sky.rim : air.glow, light * .8f) %
                (alpha * unit((reach - std::abs(at - sunX)) / 20.f + .02f) * unit(llmin(at - from, to - at) / (fill ? 3.f : 26.f)));
        }, .42f);
        return;
    }
    const Moment now = moment(who, true);
    const Ground land(who, box, level, room, now.open);
    const F32 wide = land.right - land.left;
    if (wide < 60.f || alpha <= 0.f) return;
    const Glow glow{land.left, wide, now.open, now.rouse};
    const S32 count = llclamp(S32(wide / 4.f), 12, 420) + 1;
    const F32 step = wide / F32(count - 1);
    const auto x = [&](S32 i) { return llmin(land.right, land.left + step * i); };
    if (fill)
    {
        plate(box, radius, p.rule % alpha, p.raised % alpha);
        plain();
        const F32 low = F32(box.mBottom) + 1.f;
        between(count, land.left, step, land.right, [&](F32 at) { return low + corner(at, land.left, land.right, radius - 1.f); },
            [&](F32 at) { return land.at(at); }, p.face % alpha);
    }
    plain();
    const F32 t = phase(true);
    // Contours under the line fill the slopes; echoes above it keep clear of the words.
    for (S32 k = 1; k <= 2; ++k)
    {
        if (room >= 9.f)
            trace(count, [&](S32 i) { const F32 at = x(i); return Spot{at, land.at(at) + k * llmin(2.3f, room * .13f) + .4f * std::sin(at * .03f + t + k)}; },
                [&](S32 i) { const F32 at = x(i), u = (at - land.left) / wide;
                    return AurexaProfileDraw::mix(p.ink, signal(), llmax(heat * .7f, glow.at(at))) % (alpha * (.30f - .10f * k) * 4.f * u * (1.f - u)); }, .3f);
        trace(count, [&](S32 i) { const F32 at = x(i); return Spot{at, land.at(at) - k * 2.6f}; }, [&](S32 i)
        { const F32 u = (x(i) - land.left) / wide; return p.ink % (alpha * (.22f - .07f * k) * (bell((u - .80f) / .15f) + bell((u - .30f) / .16f))); }, .3f);
    }
    const S32 drawn = llclamp(S32(F32(count) * glow.drawn()), 2, count);
    trace(drawn, [&](S32 i) { return Spot{x(i), land.at(x(i))}; }, [&](S32 i)
    {
        const F32 at = x(i);
        return AurexaProfileDraw::mix(p.ink, signal(), llmax(heat, glow.at(at))) % (alpha * unit(llmin(at - land.left, land.right - at) / (fill ? 3.f : 22.f)));
    }, .85f);
}

// A button. The wash opens from the middle, the plate gives as it is pressed,
// and a chosen or main one is solid ink.
inline void button(const void* who, const LLRect& box, F32 radius, const Paper& p, bool solid, bool pressed, bool focus, F32 hover, F32 alpha,
    bool rim = true)
{
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const F32 down = unit(glide(who, Part::Press, pressed ? 1.f : 0.f, AeloFluid::quick));
    const F32 on = glide(who, Part::On, solid ? 1.f : 0.f, AeloFluid::springy);
    hover = unit(hover);
    LLRect key(box);
    key.stretch(-ll_round(1.4f * down));
    radius = llmin(radius, F32(key.getHeight()) * .5f);
    if (p.signatureFinish()) return SignatureFinish::button(p,key,solid,focus,down,hover,alpha,rim);
    if (p.trace) return TraceStyle::button(key, solid, focus, down, hover, alpha, rim);
    if (p.sidekick) return Sidekick::button(key, solid, focus, down, hover, alpha, rim);
    if (p.meridian)
    {
        // Enamel set in gold. Pointed at, light gathers at its foot, a gleam
        // crosses it and a star runs round the setting. Let go, it rings.
        const auto& sky = Meridian::palette();
        const auto& air = Meridian::air();
        const auto blend = [](const LLColor4& a, const LLColor4& b, F32 t) { return AurexaProfileDraw::mix(a, b, t); };
        const auto beat = Meridian::beat(who, hover > .5f, false, solid);
        const F32 lit = unit(on), show = rim || focus ? 1.f : lit;
        const auto white = LLColor4(1.f, .99f, .95f, 1.f);
        const bool roomy = key.getWidth() > 30 && key.getHeight() > 15;
        radius = llmin(11.f, key.getHeight() * .42f);
        if (beat.struck < .5f && roomy)
        {
            const F32 q = beat.struck / .5f;
            LLRect ring(key); ring.stretch(ll_round(8.f * Meridian::land(q)));
            Meridian::ribbon(65, [&](S32 i) { return Meridian::around(ring, radius + 8.f * Meridian::land(q), F32(i) / 64.f); },
                [&](S32) { return blend(sky.gold, white, .5f) % (alpha * (1.f - q) * (1.f - q)); }, .4f + 1.4f * (1.f - q));
        }
        const auto crown = blend(blend(p.raised, sky.shade, .55f * down), sky.accent, lit);
        const auto foot_ = blend(blend(p.raised, sky.light ? sky.gold : air.haze, .42f * hover + .10f * down), blend(sky.accent, air.haze, .20f * hover + .10f * down), lit);
        if (show > .01f)
        {
            const auto upper = focus ? sky.accent : blend(Meridian::metal(sky.light ? .18f : .42f), Meridian::metal(1.f), .65f * hover);
            const auto lower = focus ? sky.accent : blend(sky.rim, sky.gold, .40f * hover);
            AurexaProfileDraw::rounded(key, radius, upper % (alpha * show), lower % (alpha * show));
            LLRect well(key); well.stretch(focus ? -2 : -1);
            if (!well.isEmpty()) AurexaProfileDraw::rounded(well, llmax(0.f, radius - 1.f), crown % (alpha * show), foot_ % (alpha * show));
            if (roomy && key.getHeight() > 19)
            {
                // One bright line where the enamel turns over at the top.
                const F32 y = F32(key.mTop) - 2.1f + 1.f * down, half = key.getWidth() * .5f - radius, x = F32(key.getCenterX());
                const Meridian::Pen pen;
                for (const F32 side : {-1.f, 1.f}) pen.line(x, y, x + side * half, y, white % (alpha * show * (sky.light ? .75f : .28f) * (1.f - .8f * down)), white % 0.f, .3f);
            }
        }
        else if (hover > .01f || down > .01f)
            AurexaProfileDraw::rounded(key, radius, sky.accent % (.05f * llmax(hover, down) * alpha), sky.accent % (.19f * llmax(hover, down) * alpha));
        if (roomy && beat.entered < .55f)
        {
            const F32 q = Meridian::soft(beat.entered / .55f), low = F32(key.mBottom) + 1.5f, high = F32(key.mTop) - 1.5f, lean = (high - low) * .45f;
            const F32 from = F32(key.mLeft) + 3.f, to = F32(key.mRight) - 3.f, at = from - 16.f + (to - from + 32.f) * q;
            const Meridian::Pen pen;
            for (S32 i = -6; i <= 6; ++i)
            {
                const F32 x = at + i * 2.1f;
                if (x - lean * .5f < from || x + lean * .5f > to) continue;
                pen.line(x - lean * .5f, low, x + lean * .5f, high, white % (alpha * (sky.light ? .55f : .26f) * (1.f - std::abs(i) / 7.f)), .9f);
            }
        }
        if (hover > .02f && roomy)
        {
            const F32 half = (key.getWidth() * .5f - radius) * hover, x = F32(key.getCenterX()), y = F32(key.mBottom) + .6f;
            const auto tone = blend(sky.accent, air.glow, sky.light ? .25f : .55f);
            Meridian::ribbon(17, [&](S32 i) { return Spot{x + half * (F32(i) / 8.f - 1.f), y}; },
                [&](S32 i) { const F32 u = F32(i) / 8.f - 1.f; return tone % (alpha * hover * (1.f - u * u)); }, .5f);
            if (const F32 t = Meridian::seconds(); t > 0.f)
            {
                // It keeps the same pace on a short key and a long one.
                const F32 length = 2.f * (key.getWidth() + key.getHeight()), head = t * 92.f / length;
                Meridian::ribbon(21, [&](S32 i) { return Meridian::around(key, radius, head - 34.f / length * (1.f - F32(i) / 20.f)); },
                    [&](S32 i) { const F32 u = F32(i) / 20.f; return blend(sky.gold, white, u) % (alpha * hover * u); }, .75f);
                const auto star = Meridian::around(key, radius, head);
                const Meridian::Pen pen;
                pen.halo(star[0], star[1], 7.f, air.glow % (.8f * alpha * hover));
                pen.stone(star[0], star[1], 3.8f * hover, white % (alpha * hover), sky.gold % (alpha * hover), sky.rim % (.6f * alpha * hover));
            }
        }
        if (beat.struck < .68f && roomy)
        {
            const F32 x = box.mLeft + box.getWidth() * beat.x, y = box.mBottom + box.getHeight() * beat.y;
            Meridian::sparks(x, y, 5.f, 30.f, beat.struck, .9f * alpha, 12);
        }
        if (lit > .5f && focus && key.getHeight() > 8 && key.getWidth() > 8)
        {
            LLRect inside(key); inside.stretch(-2);
            plate(inside, radius - 2.f, p.face % alpha, crown % alpha);
        }
        return;
    }
    const auto opened = [&](F32 size, const LLColor4& color)
    {
        LLRect part(key);
        part.stretch(rim ? -1 : 0);
        const S32 x = ll_round(F32(part.getWidth()) * .5f * (1.f - size)), y = ll_round(F32(part.getHeight()) * .5f * (1.f - size));
        part = LLRect(part.mLeft + x, part.mTop - y, part.mRight - x, part.mBottom + y);
        if (part.getWidth() > 2 && part.getHeight() > 2) AurexaProfileDraw::rounded(part, llmax(0.f, radius - 1.f), color, color);
    };
    if (rim)
    {
        const auto edge = focus ? p.ink : AurexaProfileDraw::mix(p.rule, p.ink, .30f * hover);
        plate(key, radius, edge % alpha, p.face % alpha);
    }
    else if (focus) plate(key, radius, p.ink % alpha, p.face % alpha);
    if (const F32 wash = llmax(hover, down); wash > .01f) opened(.62f + .38f * wash, p.ink % (alpha * (.085f * hover + .08f * down)));
    if (on > .01f)
    {
        opened(.56f + .44f * llmin(1.f, on), AurexaProfileDraw::mix(p.ink, p.face, .12f * hover + .10f * down) % (alpha * unit(on * 1.7f)));
        if (focus) // an inner ring, since the plate is already ink
        {
            LLRect ring(key);
            ring.stretch(-2);
            plate(ring, radius - 2.f, p.face % (alpha * unit(on)), p.ink % (alpha * unit(on)));
        }
    }
}

// The row being pointed at or chosen in a menu, a list or a folder.
inline void row(const LLRect& box, const Paper& p, F32 hover, F32 chosen, F32 alpha)
{
    if (SignatureFinish::nightEdition(p)) return SignatureFinish::Night::row(p, box, unit(hover), unit(chosen), alpha);
    if (p.signatureFinish())
    {
        const F32 lit=unit(hover+chosen);
        if(lit>0.f) SignatureFinish::plate(p,box,p.rule,AurexaProfileDraw::mix(p.face,SignatureFinish::accent(p),.13f),alpha*lit);
        if(lit>0.f && p.world==Paper::World::Chroma)
            SignatureFinish::Liquid::tide(box,7.f,SignatureFinish::Liquid::stock(),
                (.11f*unit(hover)+.15f*unit(chosen))*box.getHeight(),phase(SignatureFinish::worldMotion),alpha);
        return;
    }
    if (p.trace)
    {
        const F32 level=unit(hover+chosen);
        if (level>0.f) TraceStyle::button(box,false,chosen>.01f,0.f,level,alpha,false);
        return;
    }
    if (box.getWidth() < 8 || box.getHeight() < 6) return;
    if (p.sidekick)
    {
        const auto accent = Sidekick::cobalt();
        const F32 amount = (.09f * unit(hover) + .13f * unit(chosen)) * alpha;
        AurexaProfileDraw::rounded(box, 8.f, accent % (.6f * amount), accent % amount);
        if (chosen > .01f) dot(F32(box.mLeft + 4), F32(box.getCenterY()), 5, accent % (unit(chosen) * alpha));
        return;
    }
    if (p.meridian)
    {
        const auto tint = Meridian::palette().accent;
        const F32 over = unit(hover), on = unit(chosen), round = llmin(7.f, F32(box.getHeight()) * .4f);
        if (over + on > .01f)
            AurexaProfileDraw::rounded(box, round, tint % ((.045f * over + .09f * on) * alpha), tint % ((.10f * over + .16f * on) * alpha));
        if (on > .01f)
        {
            const Meridian::Pen pen;
            pen.halo(F32(box.mLeft) + 4.5f, F32(box.getCenterY()), 9.f * on, tint % (.35f * on * alpha));
            pen.stone(F32(box.mLeft) + 5.f, F32(box.getCenterY()), 4.8f * llmin(1.2f, chosen), tint % (on * alpha), Meridian::palette().rim % (on * alpha), Meridian::palette().gold % (.7f * on * alpha));
        }
        return;
    }
    const F32 amount = .065f * unit(hover) + .10f * unit(chosen);
    const F32 radius = llmin(6.f, F32(box.getHeight()) * .4f);
    if (amount > .002f) AurexaProfileDraw::rounded(box, radius, p.ink % (amount * alpha), p.ink % (amount * alpha));
    const S32 reach = ll_round(F32(box.getHeight()) * .29f * llmin(1.1f, chosen));
    if (reach > 0)
    {
        const LLRect mark(box.mLeft + 2, box.getCenterY() + reach, box.mLeft + 5, box.getCenterY() - reach);
        AurexaProfileDraw::rounded(mark, 1.5f, p.ink % alpha, p.ink % alpha);
    }
}

// A field: still and opaque. Focus draws a low ridge along its foot.
inline void field(const LLRect& box, F32 focus, const Paper& p, F32 alpha)
{
    const F32 radius = llmin(10.f, box.getHeight() * .34f);
    focus = unit(focus);
    if (SignatureFinish::nightEdition(p)) return SignatureFinish::Night::field(p,box,focus,alpha);
    if (p.world == Paper::World::Chroma) return SignatureFinish::Liquid::field(p,box,focus,alpha);
    if (p.world == Paper::World::Drift || p.world == Paper::World::Mono)
        return SignatureFinish::plate(p,box,AurexaProfileDraw::mix(p.rule,SignatureFinish::accent(p),focus),p.raised,alpha,llmin(16.f,.5f*box.getHeight()));
    if (p.signatureFinish()) return SignatureFinish::plate(p,box,AurexaProfileDraw::mix(p.rule,SignatureFinish::accent(p),focus),p.face,alpha);
    if (p.trace) return TraceStyle::plate(box,AurexaProfileDraw::mix(p.rule,TraceStyle::accent(),focus),p.face,alpha);
    if (p.sidekick) return Sidekick::field(box, focus, alpha);
    if (p.meridian)
    {
        const auto& sky = Meridian::palette();
        const auto& air = Meridian::air();
        const auto setting = AurexaProfileDraw::mix(Meridian::metal(sky.light ? .12f : .30f), sky.accent, .8f * focus);
        plate(box, radius, setting % alpha, sky.shade % alpha);
        if (focus > .02f && box.getWidth() > 30)
        {
            const F32 x = F32(box.getCenterX()), reach = (box.getWidth() * .5f - radius) * focus, y = F32(box.mBottom) + 1.f;
            const auto tone = AurexaProfileDraw::mix(sky.accent, air.glow, sky.light ? .2f : .5f);
            Meridian::ribbon(25, [&](S32 i) { return Spot{x + reach * (F32(i) / 12.f - 1.f), y}; },
                [&](S32 i) { const F32 u = F32(i) / 12.f - 1.f; return tone % (alpha * focus * (1.f - u * u)); }, .7f);
        }
        return;
    }
    plate(box, radius, AurexaProfileDraw::mix(p.rule, p.ink, .62f * focus) % alpha, p.raised % alpha);
    const F32 wide = F32(box.getWidth()) - 2.f * radius;
    if (focus < .02f || wide < 16.f) return;
    const F32 middle = F32(box.getCenterX()), reach = wide * .5f * focus, low = F32(box.mBottom) + .8f, high = llmin(2.6f, box.getHeight() * .09f);
    plain();
    trace(33, [&](S32 i) { const F32 u = F32(i) / 16.f - 1.f; return Spot{middle + reach * u, low + high * focus * bell(u / .30f)}; },
        [&](S32 i) { const F32 u = std::abs(F32(i) / 16.f - 1.f); return AurexaProfileDraw::mix(signal(), p.ink, unit(u * 1.5f + focus * .35f)) % (alpha * unit((1.f - u) * 4.f)); }, .8f);
}

// The land rises under the chosen tab. low and high are where it stands now;
// way is -1 when the tabs hang below their page.
inline void shelf(F32 left, F32 right, F32 base, F32 low, F32 high, F32 tall, F32 way, const Paper& p, F32 alpha)
{
    const F32 wide = right - left;
    if (wide < 20.f || high <= low) return;
    if (p.trace || p.signatureFinish())
    {
        const S32 y=ll_round(base+way);
        gl_rect_2d(ll_round(left),y+1,ll_round(right),y,p.rule%alpha);
        if(p.world==Paper::World::Chroma)
        {
            // One long drop runs along the line to the tab you chose.
            SignatureFinish::Liquid::Body drop;
            drop.y=base+way*.5f;drop.time=phase(SignatureFinish::worldMotion);drop.ripple=drop.time!=0.f?.10f:0.f;
            drop.add(.5f*(low+high),3.4f,llmax(0.f,.5f*(high-low)-3.4f),1.f);
            const auto wet=AurexaProfileDraw::mix(SignatureFinish::Liquid::stock(),p.ink,.18f);
            SignatureFinish::Liquid::vessel(drop,wet,wet,wet,alpha,.6f);
            return;
        }
        gl_rect_2d(ll_round(low),y+2,ll_round(high),y-1,(p.trace?TraceStyle::accent():SignatureFinish::accent(p))%alpha);
        return;
    }
    if (p.sidekick)
    {
        const S32 y = ll_round(base + way);
        gl_rect_2d(ll_round(left), y + 1, ll_round(right), y, p.rule % alpha);
        const S32 start = ll_round(llmax(low, left)), end = ll_round(llmin(high, right));
        if (end > start)
            AurexaProfileDraw::rounded(LLRect(start, y + 2, end, y - 1), 1.5f, Sidekick::cobalt() % alpha, Sidekick::cobalt() % alpha);
        return;
    }
    if (p.meridian)
    {
        // The sun stands on the horizon under the chosen tab, and travels with it.
        const auto& sky = Meridian::palette();
        const auto& air = Meridian::air();
        const F32 middle = (low + high) * .5f, half = (high - low) * .5f;
        const auto glow = AurexaProfileDraw::mix(sky.accent, air.glow, sky.light ? .30f : .45f);
        plain();
        for (S32 side = 0; side < 2; ++side)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for (S32 i = 0; i <= 12; ++i)
            {
                const F32 u = F32(i) / 6.f - 1.f, light = 1.f - u * u * u * u;
                put(middle + half * u, base + way * tall * .5f * F32(side), glow % (alpha * light * (side ? .07f : .24f)));
                put(middle + half * u, base + way * tall * .5f * F32(side + 1), glow % (alpha * light * (side ? 0.f : .07f)));
            }
            gGL.end();
        }
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        const S32 count = llclamp(S32(wide / 5.f), 12, 800) + 1;
        Meridian::ribbon(count, [&](S32 i) { return Spot{left + wide * F32(i) / F32(count - 1), base}; }, [&](S32 i)
        {
            const F32 at = left + wide * F32(i) / F32(count - 1), here = unit(1.f - std::abs(at - middle) / (half + 16.f));
            return AurexaProfileDraw::mix(p.rule, sky.accent, bend(here * 1.6f)) % (alpha * unit(llmin(at - left, right - at) / 10.f + .1f));
        }, .5f);
        const Meridian::Pen pen;
        pen.halo(middle, base, 11.f, glow % (.55f * alpha));
        for (const F32 side : {-1.f, 1.f})
            pen.line(middle + side * 5.f, base + 2.2f * way, middle + side * llmin(half, 34.f), base + .6f * way, Meridian::metal(.5f) % alpha, sky.rim % 0.f, .35f);
        pen.stone(middle, base, 5.6f, sky.accent % alpha, sky.rim % alpha, sky.gold % alpha);
        return;
    }
    const S32 count = llclamp(S32(wide / 2.f), 12, 800) + 1;
    const F32 step = wide / F32(count - 1), slope = 9.f;
    const auto x = [&](S32 i) { return llmin(right, left + step * i); };
    const auto y = [&](F32 at) { return base + way * tall * bend((at - low + 4.f) / slope) * bend((high + 4.f - at) / slope); };
    plain();
    if (way > 0.f) between(count, left, step, right, [&](F32) { return base; }, y, p.ink % (.055f * alpha));
    else between(count, left, step, right, y, [&](F32) { return base; }, p.ink % (.055f * alpha));
    trace(count, [&](S32 i) { return Spot{x(i), y(x(i))}; }, [&](S32 i)
    {
        const F32 at = x(i), lifted = unit(std::abs(y(at) - base) / llmax(1.f, tall * .5f));
        return AurexaProfileDraw::mix(AurexaProfileDraw::mix(p.rule, p.ink, .18f), p.ink, lifted) % (alpha * unit(llmin(at - left, right - at) / 10.f));
    }, .8f);
}

// A slider's track is a line of ground that lifts under its knob.
inline void track(const LLRect& box, bool across, F32 place, bool held, F32 lift, const Paper& p, F32 alpha)
{
    const F32 knob = llclamp(F32(across ? box.getHeight() : box.getWidth()) * .5f - 1.f, 4.f, 6.f);
    const F32 from = F32(across ? box.mLeft : box.mBottom) + knob, to = F32(across ? box.mRight : box.mTop) - knob;
    const F32 middle = F32(across ? box.getCenterY() : box.getCenterX()) + .5f;
    if (to - from < 8.f) return;
    place = llclamp(place, from, to);
    if (p.signatureFinish())
    {
        if(SignatureFinish::nightEdition(p))
            return SignatureFinish::Night::slider(p,box,across,from,to,place,knob,held?1.f:unit(lift),alpha);
        if(p.world==Paper::World::Chroma)
            return SignatureFinish::Liquid::slider(p,box,across,from,to,place,knob,held?1.f:unit(lift),alpha);
        const S32 mid=ll_round(middle);
        const auto line=[&](S32 a,S32 b,const LLColor4& col) {
            if(b>a)gl_rect_2d(across?LLRect(a,mid+1,b,mid-1):LLRect(mid-1,b,mid+1,a),col%alpha);
        };
        line(ll_round(from),ll_round(to),p.rule);
        if(p.world==Paper::World::Mono)
        {
            const F32 hot=held?1.f:unit(lift);
            const F32 x=across?place:middle,y=across?middle:place;
            const auto active=AurexaProfileDraw::mix(p.ink,SignatureFinish::accent(p),hot);
            line(ll_round(from),ll_round(place),active);
            const S32 diameter=ll_round(2.f*knob);
            dot(x,y,diameter+2,p.face%alpha);
            dot(x,y,diameter-2+ll_round(2.f*hot),active%alpha);
            return;
        }
        if(p.world==Paper::World::Drift)
        {
            const auto color=AurexaProfileDraw::mix(p.ink,SignatureFinish::accent(p),held?1.f:unit(lift));
            const F32 x=across?place:middle,y=across?middle:place;
            const S32 diameter=ll_round(2.f*knob);
            line(ll_round(from),ll_round(place),color);
            dot(x,y,diameter,color%alpha);
            dot(x,y,diameter-4,p.raised%alpha);
            return;
        }
        line(ll_round(from),ll_round(place),SignatureFinish::accent(p));
        SignatureFinish::diamond(across?ll_round(place):mid,across?mid:ll_round(place),ll_round(knob),SignatureFinish::accent(p)%alpha);
        return;
    }
    if (p.sidekick)
    {
        const auto bar = [&](S32 a, S32 b, LLColor4 tone)
        {
            const S32 mid = ll_round(middle);
            if (b > a) gl_rect_2d(across ? LLRect(a, mid + 1, b, mid - 2) : LLRect(mid - 1, b, mid + 2, a), tone % alpha);
        };
        bar(ll_round(from), ll_round(place), Sidekick::cobalt());
        bar(ll_round(place), ll_round(to), p.rule);
        const F32 x = across ? place : middle, y = across ? middle : place;
        const S32 diameter = ll_round(2.f * knob);
        dot(x, y, diameter, Sidekick::cobalt() % alpha);
        dot(x, y, diameter - 4, (held ? Sidekick::amber() : AurexaProfileDraw::mix(p.raised, Sidekick::emitter(), unit(lift))) % alpha);
        return;
    }
    if (p.meridian)
    {
        // The sun on its path. It shows its rays while it is held.
        const auto& sky = Meridian::palette();
        const auto& air = Meridian::air();
        const F32 x = across ? place : middle, y = across ? middle : place;
        const Meridian::Pen pen;
        const auto line = [&](F32 a, F32 b, const LLColor4& ca, const LLColor4& cb, F32 half)
        { if (across) pen.line(a, middle, b, middle, ca, cb, half); else pen.line(middle, a, middle, b, ca, cb, half); };
        line(place, to, sky.rule % alpha, sky.rule % alpha, .55f);
        line(from, place, AurexaProfileDraw::mix(sky.rule, sky.accent, .55f) % alpha, sky.accent % alpha, 1.f);
        const F32 heat = held ? 1.f : unit(lift);
        pen.halo(x, y, knob * (2.f + 1.1f * heat), AurexaProfileDraw::mix(sky.accent, air.glow, .55f) % (alpha * (.22f + .38f * heat)));
        if (heat > .02f)
            for (S32 i = 0; i < 8; ++i)
            {
                const F32 turn = F_TWO_PI * F32(i) / 8.f + place * .02f, dx = std::cos(turn), dy = std::sin(turn);
                pen.line(x + dx * (knob + 1.6f), y + dy * (knob + 1.6f), x + dx * (knob + 1.6f + 2.4f * heat), y + dy * (knob + 1.6f + 2.4f * heat), sky.accent % (alpha * heat), .45f);
            }
        pen.disc(x, y, knob + 1.f, Meridian::metal(.75f) % alpha, sky.rim % alpha);
        pen.disc(x, y, knob, sky.accent % alpha);
        pen.disc(x, y, knob - 1.7f, AurexaProfileDraw::mix(air.ivory, air.glow, .25f + .5f * heat) % alpha, air.glow % alpha);
        return;
    }
    const F32 high = llmin(3.4f, F32(across ? box.getHeight() : box.getWidth()) * .18f) * (.75f + .25f * lift);
    const S32 count = llclamp(S32((to - from) / 2.f), 8, 400) + 1;
    const auto at = [&](S32 i) { return from + (to - from) * F32(i) / F32(count - 1); };
    const auto off = [&](F32 a) { return middle - 1.6f + high * bell((a - place) / 13.f); };
    const auto spot = [&](F32 a, F32 b) { return across ? Spot{a, b} : Spot{b, a}; };
    plain();
    for (S32 k = 1; k <= 2; ++k)
        trace(count, [&](S32 i) { return spot(at(i), off(at(i)) + k * 2.f); }, [&](S32 i)
        { return p.ink % (alpha * lift * (.30f - .09f * k) * bell((at(i) - place) / 22.f)); }, .3f);
    trace(count, [&](S32 i) { return spot(at(i), off(at(i))); }, [&](S32 i)
    { return (at(i) <= place ? p.ink : AurexaProfileDraw::mix(p.rule, p.ink, .16f)) % alpha; }, 1.05f);
    const S32 size = ll_round(knob * (1.72f + .28f * lift)), cx = ll_round(across ? place : middle), cy = ll_round(across ? middle : place);
    LLRect disc(cx - size / 2, cy - size / 2 + size, cx - size / 2 + size, cy - size / 2);
    AurexaProfileDraw::ellipse(disc, (held ? signal() : p.ink) % alpha);
    disc.stretch(-2);
    if (disc.getWidth() > 2) AurexaProfileDraw::ellipse(disc, p.face % alpha);
}
}
