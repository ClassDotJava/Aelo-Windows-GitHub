// SPDX-License-Identifier: LGPL-2.1-only
// SIDEKICK window hardware. All rectangles are local to the original control.
namespace Sidekick
{
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using AurexaProfileDraw::rounded;
using Isoline::dot;
using Isoline::plate;
inline LLColor4 cobalt() { return rgb(0x174EA9); }
inline LLColor4 emitter() { return rgb(0x57F5FF); }
inline LLColor4 amber() { return rgb(0xFF8029); }
inline Isoline::Paper paper()
{
    Isoline::Paper p(false);
    p.sidekick = true;
    p.face = rgb(0xF5F8FC);
    p.raised = rgb(0xFFFFFF);
    p.ink = rgb(0x14263E);
    p.rule = rgb(0xB1C4DA);
    p.muted = rgb(0x465F78);
    return p;
}

// Recessed light strip. Only the signal travels, never the label or hit target.
inline void strip(S32 left, S32 right, S32 y, F32 t, F32 alpha)
{
    if (right - left < 20) return;
    const LLRect rail(left, y + 1, right, y - 1);
    rounded(rail, 1.f, rgb(0x9AB6D7) % alpha, rgb(0xDAE7F5) % alpha);
    const S32 w = llmin(29, (right - left) / 3);
    const S32 x = left + ll_round((right - left - w) * (.5f - .5f * std::cos(t)));
    rounded(LLRect(x, y + 1, x + w, y - 1), 1.f, cobalt() % alpha, rgb(0x219FD3) % alpha);
    dot(F32(x + w / 2), F32(y), 2, emitter() % alpha);
}

inline void title(const LLRect& box, S32 header, F32 wordsTo, F32 keys, bool front, F32 alpha)
{
    const S32 left = box.mLeft + 12, right = box.mRight - 12;
    const S32 bottom = box.mTop - header + 2;
    const S32 end = llmin(right, ll_round(keys) - 8);
    const S32 start = llmax(left, ll_round(wordsTo) + 12);
    const F32 t = Isoline::phase(front);
    strip(left, right, bottom, t, alpha * (front ? .9f : .50f));
    // Fit a tiny visor in unoccupied title space, including left-handed layouts.
    if (end - start < 42 || header < 20) return;
    const S32 x = end - 18, y = box.mTop - header / 2;
    const LLRect visor(x - 14, y + 7, x + 14, y - 7);
    plate(visor, 7.f, rgb(0x94B2D4) % alpha, rgb(0x0B2039) % alpha);
    const S32 look = ll_round(1.8f * std::sin(t));
    const S32 half = 3 - ll_round(2.f * std::pow(llmax(0.f, std::sin(t)), 90.f));
    const auto glow = (front ? emitter() : rgb(0xB2CADF)) % alpha;
    for (S32 offset : {-5, 5})
    {
        const S32 eye = x + look + offset;
        rounded(LLRect(eye - 2, y + half, eye + 2, y - half), 1.5f, glow, glow);
    }
    dot(F32(x - 19), F32(y), 4, (front ? amber() : rgb(0x94B2D4)) % alpha);
}

inline void shell(const LLRect& box, F32 radius, F32 alpha)
{
    const auto p = paper();
    plate(box, radius, p.rule % alpha, p.raised % alpha);
    LLRect inner(box);
    inner.stretch(-2);
    if (!inner.isEmpty())
        rounded(inner, llmax(0.f, radius - 2.f), p.face % alpha, rgb(0xECF2FA) % alpha);
}

inline void button(const LLRect& box, bool solid, bool focus, F32 down, F32 hover, F32 alpha, bool rim)
{
    if (box.isEmpty()) return;
    const F32 heat = llclamp(hover + .65f * down, 0.f, 1.f);
    if (!solid && !focus && !rim && heat < .01f) return;
    const F32 radius = llmin(14.f, .5f * llmin(box.getHeight(), box.getWidth()));
    const auto p = paper();
    const auto edge = solid ? rgb(0x103B81) : mix(p.rule, cobalt(), focus ? 1.f : heat);
    const auto top = solid ? mix(rgb(0x205FC3), cobalt(), down) : mix(p.raised, rgb(0xE6F7FF), heat);
    const auto base = solid ? mix(rgb(0x103F93), rgb(0x1258AE), heat) : mix(rgb(0xE7EFFB), rgb(0xB9DAFF), heat);
    rounded(box, radius, edge % alpha, mix(edge, p.ink, .16f) % alpha);
    LLRect face(box);
    face.stretch(-1);
    if (face.isEmpty()) return;
    rounded(face, llmax(0.f, radius - 1.f), top % alpha, base % alpha);
    if (focus && face.getHeight() >= 10 && face.getWidth() >= 10)
    {
        face.stretch(-1);
        plate(face, llmax(1.f, radius - 2.f), (solid ? emitter() : cobalt()) % alpha, top % alpha);
    }
}

inline void field(const LLRect& box, F32 focus, F32 alpha)
{
    const auto p = paper();
    plate(box, llmin(12.f, .43f * box.getHeight()), mix(p.rule, cobalt(), focus) % alpha, p.raised % alpha);
    if (focus > .01f && box.getWidth() > 38 && box.getHeight() > 9)
        strip(box.mLeft + 10, box.mRight - 10, box.mBottom + 2, Isoline::phase(true), focus * alpha);
}

// Follow the login poster's centered cover crop. The sun's reflection and
// the sailboat's wake shimmer independently of the land and the login form.
inline void sunlight(const LLRect& box, F32 time, F32 alpha)
{
    if (!artwork.motion || !gFocusMgr.getAppHasFocus() || !AeloAppearance::tokens.premiumMotion ||
        AeloAppearance::tokens.reduceMotion || alpha <= 0.f) return;
    const F32 scale = llmax(box.getWidth() / 1672.f, box.getHeight() / 941.f);
    const F32 cx = F32(box.getCenterX()), cy = F32(box.getCenterY());
    LLLocalClipRect clip(box);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < 74; ++i)
    {
        const bool wake = i < 12;
        const F32 t = time * F_TWO_PI * (12 + i % 13) / 60.f + 5.71f * i;
        const F32 gleam = llmax(0.f, std::sin(t));
        if (gleam <= .01f) continue;
        const F32 s = wake ? F32(i) / 12.f : F32((i * 37) % 97) / 97.f;
        const F32 u = wake ? 1286.f + s * 55.f : 1605.f + (56.f + 74.f * s) * std::sin(7.31f * i);
        const F32 v = wake ? 333.f + 5.f * std::sin(i * .24f) : 294.f + 294.f * s;
        const F32 x = cx + scale * (u - 836.f + 4.f * std::cos(t));
        const F32 y = cy + scale * (470.5f - v + 1.8f * gleam);
        const F32 w = scale * (2.f + 8.f * gleam), h = scale * (wake ? .7f : 1.1f);
        gGL.color4f(1.f, .95f, wake ? .96f : .74f, .85f * alpha * gleam * gleam);
        gGL.vertex2f(x-w, y); gGL.vertex2f(x, y-h); gGL.vertex2f(x+w, y);
        gGL.vertex2f(x-w, y); gGL.vertex2f(x+w, y); gGL.vertex2f(x, y+h);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline void draw(Surface role, const LLRect& box, F32 alpha, F32 hover, bool animate)
{
    const S32 h = box.getHeight(), w = box.getWidth();
    switch (role)
    {
    case Surface::Window:
        shell(box, 12.f, alpha);
        if (h > 36 && w > 100)
            strip(box.getCenterX() - 27, box.getCenterX() + 27, box.mBottom + 2, Isoline::phase(animate), alpha);
        return;
    case Surface::Dock:
    case Surface::VerticalDock:
    case Surface::TopBar:
    case Surface::Compass:
        return shell(box, llmin(23.f, .5f * llmin(w, h)), alpha);
    case Surface::Chat:
    case Surface::Panel:
        return shell(box, role == Surface::Chat ? 14.f : 9.f, alpha);
    case Surface::Field:
    case Surface::FieldFocused:
        return field(box, role == Surface::FieldFocused ? 1.f : 0.f, alpha);
    default: break;
    }
    // The legacy utility path paints dark labels even on a selected key.
    const bool pressed = role == Surface::Pressed || role == Surface::UtilityPressed;
    const bool selected = role == Surface::Selected || role == Surface::UtilitySelected;
    const bool utility = role == Surface::Utility || role == Surface::UtilityHover ||
                         role == Surface::UtilityPressed || role == Surface::UtilitySelected;
    button(box, false, selected, pressed ? 1.f : 0.f, hover, alpha, utility);
}
}
