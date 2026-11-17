/** Deep Current and Velvet Hour native chrome. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloappearance.h"
#include "llimagegl.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "lluiimage.h"

namespace AeloPremiumScenes
{
enum class Style { None, DeepCurrent, VelvetHour };

inline Style style(std::string_view key)
{
    if (key == "deep_current") return Style::DeepCurrent;
    if (key == "velvet_hour") return Style::VelvetHour;
    return Style::None;
}

struct Materials
{
    LLColor4 surface, raised, metal, rim, ink, muted, accent;
};

inline Materials materials(Style theme)
{
    using AeloAppearance::rgb;
    if (theme == Style::DeepCurrent)
        return {rgb(0x0A142C), rgb(0x1B2B50), rgb(0xCED3ED), rgb(0x465477),
            rgb(0xEFF1FF), rgb(0xBBC6E4), rgb(0xB9AAFF)};
    return {rgb(0x210D16), rgb(0x4C1828), rgb(0xEAC88B), rgb(0x785032),
        rgb(0xFFF1DC), rgb(0xD7BDB5), rgb(0xF1CA88)};
}

inline F32 motionTime()
{
    static LLUICachedControl<bool> motion("AurexaPremiumMotion", true);
    static LLUICachedControl<bool> reduced("AurexaReducedMotion", false);
    if (!motion || reduced || AeloAppearance::tokens.reduceMotion || !gFocusMgr.getAppHasFocus()) return 0.f;
    return F32(LLFrameTimer::getElapsedSeconds());
}

inline F32 cycle(F32 value) { return value - std::floor(value); }

struct MaterialArt
{
    LLPointer<LLTexture> texture;
    LLRectf uv{0.f, 1.f, 1.f, 0.f};
};

inline MaterialArt materialArt(Style theme, F32 time)
{
    const bool deep = theme == Style::DeepCurrent;
    const auto image = LLUI::getUIImage(deep ? "AurexaDeepCurrent_Water" : "AurexaVelvetHour_Velvet");
    if (!image) return {};
    const auto texture = image->getImage();
    const auto* gl = texture ? texture->getGLTexture() : nullptr;
    if (!gl || !gl->getTexName()) return {};
    LLRectf uv = image->getClipRegion();
    if (deep && time > 0.f)
    {
        const F32 dx = uv.getWidth() * .037f, dy = uv.getHeight() * .026f;
        uv.mLeft += dx;
        uv.mRight -= dx;
        uv.mBottom += dy;
        uv.mTop -= dy;
        uv.translate(dx * std::sin(time * .8f), dy * std::cos(time * 1.1f));
    }
    return {texture, uv};
}

inline void materialFace(const LLRect& box, Style theme, F32 radius, AeloAppearance::Shape shape,
    F32 alpha, F32 light, F32 time)
{
    const auto art = materialArt(theme, time);
    if (art.texture)
    {
        const F32 strength = .88f + .12f * light;
        const LLColor4 highlight(strength, strength, strength, alpha);
        AeloAppearance::shape(box, radius, highlight,
            LLColor4(.94f, .94f, .98f, alpha), art.texture.get(), art.uv, 0, shape);
    }
    else
    {
        const auto m = materials(theme);
        AeloAppearance::plate(box, radius, m.raised % alpha, m.surface % alpha, shape);
    }
}

inline void dot(S32 x, S32 y, S32 radius, const LLColor4& color)
{
    AurexaProfileDraw::ellipse(LLRect(x-radius, y+radius, x+radius, y-radius), color);
}

inline void sprite(const char* name, S32 x, S32 y, S32 width, S32 height, F32 alpha)
{
    if (auto image = LLUI::getUIImage(name))
        image->draw(LLRect(x-width/2, y+height/2, x+(width+1)/2, y-(height+1)/2), LLColor4::white % alpha);
}

inline void arc(F32 x, F32 y, F32 rx, F32 ry, F32 start, F32 end, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::LINE_STRIP);
    gGL.color4fv(color.mV);
    constexpr S32 segments = 18;
    for (S32 i = 0; i <= segments; ++i)
    {
        const F32 angle = start + (end - start) * (F32(i) / segments);
        gGL.vertex2f(x + rx * std::cos(angle), y + ry * std::sin(angle));
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

inline void marquee(const LLRect& box, const Materials& m, F32 alpha)
{
    using AurexaProfileDraw::Shape;
    LLRect inner(box);
    inner.stretch(-3);
    AurexaProfileDraw::silhouette(box, Shape::Ticket, m.metal % alpha, m.rim % alpha, 14.f);
    AurexaProfileDraw::silhouette(inner, Shape::Ticket, m.raised % alpha, m.surface % alpha, 11.f);
}

inline void pane(const LLRect& box, Style theme, F32 alpha)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 8 || box.getHeight() < 8) return;
    const bool deep = theme == Style::DeepCurrent;
    const auto m = materials(theme);
    const auto shape = deep ? Shape::Squircle : Shape::Bevel;
    const F32 radius = deep ? 15.f : 9.f;
    LLRect inner(box);
    inner.stretch(-2);
    plate(box, radius, m.metal % alpha, m.rim % alpha, shape);
    plate(inner, radius-2.f, m.raised % alpha, m.surface % alpha, shape);
    if (box.getWidth() < 76 || box.getHeight() < 40) return;
    const S32 inset = deep ? 16 : 11;
    const S32 y = box.mBottom + 6;
    gl_line_2d(box.mLeft+inset, y, box.mRight-inset, y, m.rim % (.78f*alpha));
    for (S32 x : {box.mLeft+inset, box.mRight-inset})
        dot(x, y, deep ? 2 : 3, m.metal % (.78f*alpha));
    const F32 t = motionTime();
    if (t > 0.f && box.getWidth() > 125)
    {
        const F32 phase = cycle(t * (deep ? .21f : .16f));
        const S32 x = box.mLeft + 21 + ll_round((box.getWidth()-42) * phase);
        gl_line_2d(x-12, y, x+12, y, m.accent % (alpha * .85f * std::sin(phase * 3.14159265f)));
    }
}

inline void button(const LLRect& box, Style theme, F32 alpha, bool active, bool pressed, F32 hover, bool compact,
    bool allowMotion = true)
{
    using namespace AeloAppearance;
    const S32 size = llmin(box.getWidth(), box.getHeight());
    if (size < 8) return;
    const bool deep = theme == Style::DeepCurrent;
    const auto m = materials(theme);
    const F32 emphasis = active || pressed ? 1.f : llclamp(hover, 0.f, 1.f);
    const F32 t = allowMotion ? motionTime() : 0.f;
    const auto rim = AurexaProfileDraw::mix(m.rim, m.metal, .72f + .28f * emphasis);
    const auto profile = tokens.shape == Shape::Theme ?
        (deep ? Shape::Capsule : Shape::Bevel) : tokens.shape;
    const F32 radius = tokens.shape == Shape::Theme ? size * (deep ? .49f : .25f) : controlRadius(box);
    const S32 inset = size >= 28 ? 4 : 2;
    LLRect seam(box);
    seam.stretch(-1);
    LLRect inner(box);
    inner.stretch(-inset);
    plate(box, radius, rim % alpha, m.rim % alpha, profile);
    plate(seam, llmax(0.f, radius-1.f), m.surface % alpha, rim % alpha, profile);
    materialFace(inner, theme, llmax(0.f, radius-inset), profile, alpha, emphasis, t);
    if (size < 21) return;
    const S32 x = box.getCenterX();
    const S32 y = box.getCenterY();
    if (deep)
    {
        const auto aqua = rgb(0x83E7FF);
        const F32 r = size * .38f;
        if (compact)
        {
            arc(F32(x), F32(y), r, r, 3.67f, 5.76f, aqua % (alpha * (.59f + .40f * emphasis)));
            arc(F32(x), F32(y), r + 1.6f, r + 1.6f, .42f, 2.31f, m.ink % (alpha * .69f));
        }
        for (const S32 side : {-1, 1})
        {
            const S32 boltX = side < 0 ? box.mLeft + size / 6 : box.mRight - size / 6;
            const S32 boltY = y + side * size / 4;
            dot(boltX, boltY, 2, m.surface % alpha);
            dot(boltX, boltY+1, 1, m.metal % alpha);
            const F32 u = t > 0.f ? cycle(t*.46f + .48f*side + 1.f) : (side < 0 ? .31f : .64f);
            const S32 bubbleY = box.mBottom + ll_round(size * (.26f + .47f*u));
            dot(boltX + side*2, bubbleY, 2, aqua % (alpha * .62f * std::sin(u*3.14159265f)));
        }
    }
    else
    {
        const S32 ledY = box.mTop - 4;
        for (const S32 side : {-1, 1})
        {
            const S32 ledX = side < 0 ? box.mLeft + size/4 + 2 : box.mRight - size/4 - 2;
            const F32 wave = t > 0.f ? .5f + .5f * std::sin(t*3.f + 1.4f*side) : .45f;
            const F32 intensity = .55f + .16f * wave + .28f * emphasis;
            dot(ledX, ledY, 3, m.accent % (alpha * .43f * intensity));
            dot(ledX, ledY, 1, m.ink % (alpha * intensity));
            gl_line_2d(ledX - 2, box.mBottom + 5, ledX, box.mBottom + 3, m.metal % (alpha*.84f));
        }
        if (compact)
            arc(F32(x), F32(box.mBottom + 9), size*.24f, 3.f, 3.43f, 6.00f, m.metal % (alpha*.86f));
    }
}

inline void dock(const LLRect& controls, const LLRect& clip, Style theme, F32 alpha, bool horizontal,
    S32 inward, const LLCoordGL* pointer, bool allowMotion)
{
    const bool deep = theme == Style::DeepCurrent;
    const auto m = materials(theme);
    const F32 t = allowMotion ? motionTime() : 0.f;
    LLRect box(controls);
    box.stretch(deep ? 6 : 8);
    if (horizontal) box.mTop += deep ? 13 : 11;
    else if (inward > 0) box.mRight += 5;
    else box.mLeft -= 5;
    box.intersectWith(clip);
    if (box.getWidth() < 12 || box.getHeight() < 12) return;
    const LLLocalClipRect clipped(clip);
    // Use a squircle for the long pane so the curved glass still cradles the end buttons.
    if (deep && horizontal)
    {
        LLRect inner(box);
        inner.stretch(-3);
        AeloAppearance::plate(box, 23.f, m.metal % alpha, m.rim % alpha, AeloAppearance::Shape::Squircle);
        materialFace(inner, theme, 20.f, AeloAppearance::Shape::Squircle, alpha, .3f, t);
    }
    else if (deep)
    {
        LLRect spine(box);
        spine.mLeft = box.getCenterX()-4;
        spine.mRight = box.getCenterX()+4;
        AeloAppearance::plate(spine, 4.f, m.rim % alpha, m.surface % alpha, AeloAppearance::Shape::Rounded);
    }
    else
    {
        marquee(box, m, alpha);
        LLRect stitching(box);
        stitching.stretch(-6);
        if (stitching.getWidth() >= 8 && stitching.getHeight() >= 8)
            materialFace(stitching, theme, 7.f, AeloAppearance::Shape::Bevel, alpha, .35f, t);
    }
    const S32 length = horizontal ? box.getWidth() : box.getHeight();
    const S32 start = horizontal ? box.mLeft : box.mBottom;
    const S32 cursor = pointer ? (horizontal ? pointer->mX : pointer->mY) : start;
    const F32 chase = t > 0.f ? 4.f * std::sin(t * 7.f) : 0.f;
    for (S32 i = 12; i < length-10; i += deep ? 16 : 9)
    {
        const S32 x = horizontal ? start+i : (inward > 0 ? box.mRight-5 : box.mLeft+5);
        const S32 y = horizontal ? box.mTop-7 : start+i;
        const F32 hot = pointer ? llclamp(1.f-std::abs(F32(start+i-cursor)+chase)/48.f, 0.f, 1.f) : 0.f;
        const F32 shine = !deep && t > 0.f ? .20f * llmax(0.f, 1.f-std::abs(cycle(t*.13f)-F32(i)/length)*8.f) : 0.f;
        if (!deep && (hot > .12f || shine > .12f))
            dot(x, y, 4, m.accent % (alpha * (.23f * hot + shine)));
        dot(x, y, deep ? 2 : 3, m.metal % (alpha * (.43f + .48f*hot + shine*.4f)));
        if (!deep) dot(x, y+1, 1, m.ink % (alpha * (.47f + .5f*hot)));
        if (!deep && !horizontal)
        {
            const S32 seam = inward > 0 ? box.mLeft+4 : box.mRight-4;
            gl_line_2d(seam, y-2, seam+inward, y+2, m.metal % (alpha*.55f));
        }
    }
    if (!horizontal || length < 126) return;
    if (deep)
    {
        const F32 u = t > 0.f ? cycle(t * .12f) : .13f;
        const S32 x = box.mLeft+21+ll_round((length-42)*u);
        const S32 y = box.mTop+9+ll_round(4.f*std::sin(t * 1.9f));
        const F32 fade = t > 0.f ? .79f*std::sin(u*3.14159265f) : .72f;
        sprite("AurexaDeepCurrent_Jelly", x, y, 32, 42, alpha*fade);
        for (S32 i = 0; i < 3; ++i)
            dot(x+12+i*5, y+8+ll_round(7.f*std::sin(t*1.3f+i)), 2, m.accent % (alpha*fade*.55f));
    }
    else
    {
        sprite("AurexaVelvetHour_Rose", box.mLeft+6, box.mTop-4, 30, 36, alpha);
        sprite("AurexaVelvetHour_Mask", box.mRight-7, box.mTop-2, 39, 30, alpha);
    }
}

inline void chatBubble(const LLRect& box, const LLRect& frameBox, Style theme, F32 age,
                       bool own, bool motion, F32 intensity, F32 alpha)
{
    using namespace AeloAppearance;
    if (box.getWidth() < 14 || box.getHeight() < 12) return;
    const bool deep = theme == Style::DeepCurrent;
    const auto m = materials(theme);
    const auto shape = deep ? Shape::Rounded : Shape::Bevel;
    const F32 radius = deep ? 13.f : 9.f;
    const bool moving = motion && !tokens.reduceMotion && gFocusMgr.getAppHasFocus();
    const F32 t = moving && age > 0.f && age < 4.f ? age : 0.f;
    const F32 arrival = t > 0.f ? (1.f-t/4.f)*llclamp(intensity,0.f,1.f) : 0.f;
    const auto rim = AurexaProfileDraw::mix(m.rim, m.metal, own ? .85f : .61f);
    LLRect face(frameBox);
    face.stretch(-2);
    plate(frameBox, radius, rim % alpha, m.rim % alpha, shape);
    materialFace(face, theme, radius-2.f, shape, alpha, own ? .86f : .51f, t);
    // Keep both the chat header and the message over a low-contrast reading area.
    LLRect center(face);
    center.mLeft += 4;
    center.mRight -= 4;
    center.mBottom += 4;
    center.mTop -= 3;
    plate(center, radius-4.f, m.surface % (.93f*alpha),
        AurexaProfileDraw::mix(m.surface,m.raised,own ? .33f : .20f) % (.97f*alpha), shape);
    if (box.getWidth() < 70) return;
    const S32 length = box.getWidth();
    if (deep)
    {
        const auto light = rgb(0x84E7FF);
        const S32 y = box.mBottom+3;
        arc(F32(box.getCenterX()), F32(y+3), (length-23)*.5f, 2.f, 3.38f, 5.98f,
            light % (alpha*(.32f+.35f*arrival)));
        for (S32 side : {-1, 1})
        {
            const S32 x = side < 0 ? box.mLeft+5 : box.mRight-5;
            const F32 phase = t > 0.f ? cycle(t*.48f+side*.20f+1.f) : .45f;
            const S32 bubbleY = y + ll_round((box.getHeight()-10) * (.26f + .55f*phase));
            dot(x, bubbleY, 2, light % (alpha*(.45f+.39f*arrival)));
            dot(x, y+2, 1, m.ink % (.63f*alpha));
        }
    }
    else
    {
        const S32 count = llclamp(length/28, 4, 13);
        for (S32 i = 0; i < count; ++i)
        {
            const S32 x = box.mLeft+13+(length-26)*i/(count-1);
            const S32 y = box.mBottom+4;
            const F32 glow = .45f + arrival*.55f*(.5f+.5f*std::sin(t*4.2f-i*.72f));
            dot(x, y, 2, m.accent % (alpha*glow));
            dot(x, y, 1, m.ink % (alpha*(.33f+.67f*glow)));
        }
    }
}

inline void sonar(S32 x, S32 y, F32 r, F32 time, F32 alpha)
{
    using AeloAppearance::rgb;
    const auto cyan = rgb(0x8AF0FF);
    const S32 diameter = ll_round(r);
    dot(x, y, diameter, rgb(0x101B2F) % alpha);
    arc(F32(x), F32(y), r, r, 0.f, 6.2831853f, rgb(0xC0CEE9) % (.86f*alpha));
    arc(F32(x), F32(y), r*.66f, r*.66f, 0.f, 6.2831853f, cyan % (.48f*alpha));
    arc(F32(x), F32(y), r*.35f, r*.35f, 0.f, 6.2831853f, cyan % (.31f*alpha));
    const F32 bearing = time > 0.f ? time*.96f : .86f;
    const auto sweepX = [&](F32 angle) { return x + ll_round((r-2.f) * std::cos(angle)); };
    const auto sweepY = [&](F32 angle) { return y + ll_round((r-2.f) * std::sin(angle)); };
    for (S32 i = 0; i < 4; ++i)
    {
        const F32 trail = bearing - .22f*i;
        gl_triangle_2d(x, y, sweepX(trail), sweepY(trail), sweepX(trail-.22f), sweepY(trail-.22f),
            cyan % (alpha * (.27f-.055f*i)), true);
    }
    gl_line_2d(x, y, sweepX(bearing), sweepY(bearing), cyan % (.90f*alpha));
    dot(x-ll_round(r*.43f), y-ll_round(r*.25f), 1, cyan % alpha);
    dot(x+ll_round(r*.30f), y+ll_round(r*.43f), 1, cyan % (alpha*(.77f + .23f*std::sin(bearing))));
}

inline void compass(const LLRect& box, Style theme, F32 scale, bool compact, F32 heading, F32 time)
{
    using namespace AeloAppearance;
    const bool deep = theme == Style::DeepCurrent;
    const auto m = materials(theme);
    const S32 x = box.getCenterX(), width = box.getWidth();
    const auto px = [&](S32 n) { return llmax(1, ll_round(n * scale)); };
    if (width < 65) return;
    if (compact)
    {
        const S32 y = box.getCenterY();
        if (deep)
            sonar(x, y, F32(llmin(px(12), box.getHeight()/2-1)), time, 1.f);
        else
        {
            sprite("AurexaVelvetHour_Mask", x, y, px(34), px(24), 1.f);
            for (S32 side : {-1, 1})
                dot(x+side*px(23), y, px(2), m.accent);
        }
        return;
    }
    if (width < 130 || box.getHeight() < px(75)) return;
    const S32 trimY = box.mTop - px(55);
    const S32 span = width * 34 / 100;
    const LLRect plaque(x-span, box.mTop-px(37), x+span, box.mTop-px(74));
    const auto shape = deep ? Shape::Capsule : Shape::Bevel;
    LLRect inner(plaque);
    inner.stretch(-1);
    plate(plaque, F32(px(deep ? 11 : 6)), m.metal % .67f, m.rim % .90f, shape);
    plate(inner, F32(px(deep ? 10 : 5)), m.surface, rgb(deep ? 0x0B162D : 0x240810), shape);
    if (deep)
    {
        const F32 radius = F32(llmin(px(17), width*7/100));
        sonar(x-width*38/100, trimY, radius, time, 1.f);
        const F32 drift = time > 0.f ? std::sin(time * 1.35f) : 0.f;
        const S32 ornamentX = x+width*38/100;
        sprite("AurexaDeepCurrent_Jelly", ornamentX, trimY+ll_round(drift*px(3)),
            llmin(px(26),width*13/100), px(32), .98f);
        dot(ornamentX+px(9), trimY+px(10), px(1), rgb(0x8AE6FF) % (.72f+.22f*drift));
        return;
    }

    const F32 follow = std::sin(heading * .0174532925f);
    for (S32 i = -4; i <= 4; ++i)
    {
        if (i == 0) continue;
        const S32 ledX = x + i * width / 11;
        const S32 ledY = box.mTop - px(7+std::abs(i)*3);
        const F32 gleam = time > 0.f ? .5f + .5f*std::sin(time*2.2f-i*.81f) : .45f;
        const F32 glow = .43f + .21f*gleam + .31f*llmax(0.f, 1.f-std::abs(i/4.f-follow));
        dot(ledX, ledY, px(4), m.accent % (.44f*glow));
        dot(ledX, ledY, px(2), m.ink % glow);
    }
    const S32 size = llmin(px(30),width*13/100);
    sprite("AurexaVelvetHour_Rose", x-width*38/100, trimY, size*3/4, size, 1.f);
    sprite("AurexaVelvetHour_Mask", x+width*38/100, trimY, size, size*3/4, 1.f);
}

inline void home(const LLRect& box, Style theme, F32 alpha, F32 t)
{
    if (box.getWidth() < 180 || box.getHeight() < 140) return;
    if (theme == Style::DeepCurrent)
    {
        for (S32 i = 0; i < 3; ++i)
        {
            const F32 u = cycle(t * .065f + i*.29f + .21f);
            const S32 x = box.mLeft + ll_round(box.getWidth() * (i == 1 ? .83f : .10f + .075f*i));
            const S32 y = box.mBottom + ll_round(box.getHeight() * (.12f+.65f*u));
            const S32 h = 42 + i*13;
            sprite("AurexaDeepCurrent_Jelly", x+ll_round(10.f*std::sin(t+i)), y, h*3/4, h,
                alpha*.86f*std::sin(u*3.14159265f));
        }
    }
    else
    {
        const auto m = materials(theme);
        for (S32 i = 0; i < 13; ++i)
        {
            const S32 x = box.mLeft + box.getWidth()*(i+2)/16;
            const S32 y = box.mTop - 9 - (6-std::abs(i-6))*2;
            const F32 glow = .55f + .3f*std::sin(t*1.15f-i*.65f);
            dot(x, y, 5, m.accent % (alpha*.28f*glow));
            dot(x, y, 2, m.ink % (alpha*glow));
        }
        sprite("AurexaVelvetHour_Rose", box.mRight-27, box.mBottom+31, 42, 52, alpha*.94f);
    }
}

inline void curtains(const LLRect& box, F32 remaining, F32 windowAlpha)
{
    if (motionTime() <= 0.f || box.getWidth() < 115 || box.getHeight() < 74) return;
    const S32 width = ll_round(box.getWidth()*.50f*remaining*remaining);
    if (width < 2) return;
    const auto m = materials(Style::VelvetHour);
    const F32 alpha = windowAlpha * llmin(1.f, remaining*2.5f);
    for (S32 side : {-1, 1})
    {
        const S32 l = side < 0 ? box.mLeft : box.mRight-width;
        const S32 r = l+width;
        gl_rect_2d(l, box.mTop-3, r, box.mBottom+3, m.surface % alpha);
        for (S32 x = l+2; x < r-2; x += 7)
            gl_rect_2d(x, box.mTop-3, llmin(x+3, r), box.mBottom+3, m.raised % (alpha*.68f));
        const S32 hem = side < 0 ? r-1 : l;
        gl_line_2d(hem, box.mTop-3, hem, box.mBottom+3, m.metal % (alpha*.84f));
    }
}
}
