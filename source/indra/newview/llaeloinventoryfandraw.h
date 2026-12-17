/** How the inventory's folder cards, side tree, fan-out panels and carried
 * card look, in every theme's own colours. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloitemdraw.h"
#include "llaelonativepremium.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llrender.h"
#include <array>
#include <string>

namespace AeloInventoryFan
{
namespace Isoline = AeloNativePremium::Isoline;
using Picture = AeloItemIcons::Picture;

// The theme, resolved once by the window.
struct Look
{
    const Isoline::Paper* paper = nullptr; // null for the standard themes
    AeloRPDraw::Colors c;
    const AeloItemDraw::FolderPaint* folders = nullptr;
    bool chroma() const { return paper && paper->world == Isoline::Paper::World::Chroma; }
    bool light() const { return c.text.mV[0] + c.text.mV[1] + c.text.mV[2] < 1.5f; }
    LLColor4 mix(F32 ink) const { return AurexaProfileDraw::mix(c.surface, c.text, ink); }
    LLColor4 page() const { return paper ? paper->face : mix(light() ? 0.f : .05f); }
};

// Turns and scales everything drawn while it exists, about one point. The
// point is in interface units and the matrix in pixels, so it is converted.
class Turned
{
public:
    Turned(F32 pivotX, F32 pivotY, F32 degrees, F32 scaleX = 1.f, F32 scaleY = 1.f, F32 moveX = 0.f, F32 moveY = 0.f)
    {
        const auto origin = gGL.getUITranslation();
        const auto scale = gGL.getUIScale();
        const F32 x = (origin.mV[VX] + pivotX) * scale.mV[VX], y = (origin.mV[VY] + pivotY) * scale.mV[VY];
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.translatef(x + moveX * scale.mV[VX], y + moveY * scale.mV[VY], 0.f);
        if (degrees != 0.f) gGL.rotatef(degrees, 0.f, 0.f, 1.f);
        gGL.scalef(scaleX, scaleY, 1.f);
        gGL.translatef(-x, -y, 0.f);
    }
    ~Turned()
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
    }
    Turned(const Turned&) = delete;
    Turned& operator=(const Turned&) = delete;
};

inline LLRect inset(LLRect box, S32 by) { box.stretch(-by); return box; }

// A soft shadow. Pale themes need much less of it.
inline void shade(const Look& look, const LLRect& box, F32 radius, F32 alpha, S32 depth = 5)
{
    for (S32 i = depth; i > 0; --i)
    {
        LLRect dark(box);
        dark.stretch(i * 3 - 2);
        dark.translate(0, -2 - depth / 2);
        const LLColor4 ink(0.f, 0.f, 0.f, (look.light() ? .022f : .055f) * alpha);
        AurexaProfileDraw::rounded(dark, radius + F32(i * 3), ink, ink);
    }
}

// A raised sheet with the theme's own corners and edge.
inline void sheet(const Look& look, const LLRect& box, F32 radius, const LLColor4& edge, const LLColor4& fill, F32 alpha)
{
    if (look.paper && look.paper->signatureFinish())
        AeloNativePremium::SignatureFinish::plate(*look.paper, box, edge, fill, alpha, radius);
    else if (look.paper && look.paper->trace) AeloNativePremium::TraceStyle::plate(box, edge, fill, alpha);
    else Isoline::plate(box, radius, edge % alpha, fill % alpha);
}

inline void highlight(const Look& look, const LLRect& box, F32 hover, F32 chosen, F32 alpha)
{
    if (look.paper) { Isoline::row(box, *look.paper, hover, chosen, alpha); return; }
    const F32 amount = llclamp(.08f * hover + .20f * chosen, 0.f, .3f) * alpha;
    const auto& ink = chosen > .01f ? look.c.accent : look.c.text;
    if (amount > .002f) AurexaProfileDraw::rounded(box, 7.f, ink % amount, ink % amount);
}

// Short dashes around a box: things can be let go here.
inline void dashes(const LLRect& box, const LLColor4& color)
{
    constexpr S32 on = 7, off = 5;
    for (S32 x = box.mLeft + 6; x < box.mRight - 6; x += on + off)
    {
        const S32 end = llmin(x + on, box.mRight - 6);
        gl_rect_2d(x, box.mTop, end, box.mTop - 2, color);
        gl_rect_2d(x, box.mBottom + 2, end, box.mBottom, color);
    }
    for (S32 y = box.mBottom + 5; y < box.mTop - 5; y += on + off)
    {
        const S32 end = llmin(y + on, box.mTop - 5);
        gl_rect_2d(box.mLeft, end, box.mLeft + 2, y, color);
        gl_rect_2d(box.mRight - 2, end, box.mRight, y, color);
    }
}

// What shows of a thing inside a folder: its picture, or the icon of its kind.
struct Peek
{
    Picture kind = Picture::Object;
    LLTexture* picture = nullptr;
};

// One folder: things peek out from behind a frosted front. `lift` raises them
// (pointed at), `open` tips the front forward (something is held over it).
inline void folderCard(const Look& look, const LLRect& box, const std::string& name, const std::string& note,
    const std::array<Peek, 2>& peeks, S32 shown, F32 lift, F32 open, bool chosen, F32 alpha, F32 time)
{
    const auto& c = look.c;
    const F32 lit = llclamp(llmax(lift, open), 0.f, 1.f);
    const auto edge = AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.surface, c.text, .13f), open > .3f || chosen ? c.accent : c.muted,
        chosen ? 1.f : llmax(open, .55f * lit));
    const auto paper = AurexaProfileDraw::mix(look.page(), look.mix(.06f), .45f + .55f * lit);
    const bool finder = look.folders && !look.paper && AeloStandard::mac();
    if (finder && AeloStandard::macGlass())
    {
        // The back of a folder stays clear, even while it is opening.
        const bool active = chosen || open > .3f;
        const auto wash = active ? AeloStandard::look.soft : paper;
        sheet(look, box, 12.f, edge % (active ? .24f : .06f), wash % (active ? .55f : .06f + .30f * lit), alpha);
    }
    else sheet(look, box, 15.f, edge, paper, alpha);

    // Keep a folder's proportions as the grid expands between column counts.
    const S32 insetX = finder ? llmax(14, (box.getWidth() - 112) / 2) : 14;
    const LLRect art(box.mLeft + insetX, box.mTop - 14, box.mRight - insetX, box.mTop - 100);
    const S32 wide = art.getWidth();
    const auto back = (look.folders ? look.folders->back : look.mix(look.light() ? .16f : .20f)) % alpha;
    AurexaProfileDraw::rounded(LLRect(art.mLeft + 4, art.mTop, art.mLeft + 4 + llmin(72, wide / 2), art.mTop - 30), 8.f, back, back);
    AurexaProfileDraw::rounded(LLRect(art.mLeft + 4, art.mTop - 10, art.mRight - 4, art.mBottom + 4), 8.f, back, back);

    const LLColor4 leaf = look.light() ? AurexaProfileDraw::mix(look.page(), LLColor4::white, .7f) : look.mix(.34f);
    for (S32 i = 0; i < shown; ++i)
    {
        const auto& peek = peeks[size_t(i)];
        const S32 x = art.mLeft + ll_round(F32(wide) * (i ? .31f : .10f)), y = art.mTop - (i ? 13 : 16);
        const LLRect tile(x, y, x + ll_round(F32(wide) * .58f), y - (finder ? 60 : 70));
        const F32 way = i ? 1.f : -1.f, up = llmax(lift, open);
        const Turned turned(F32(tile.getCenterX()), F32(tile.getCenterY()), -way * (4.5f + 4.f * up), 1.f, 1.f, way * 5.f * up, 10.f * up);
        LLRect under(tile);
        under.stretch(1);
        under.translate(0, -2);
        AurexaProfileDraw::rounded(under, 8.f, LLColor4(0.f, 0.f, 0.f, .22f * alpha), LLColor4(0.f, 0.f, 0.f, .22f * alpha));
        if (peek.picture)
            AurexaProfileDraw::rounded(tile, 7.f, LLColor4::white % alpha, LLColor4::white % alpha, peek.picture,
                AurexaProfileDraw::cover(1, 1, tile.getWidth(), tile.getHeight()));
        else
        {
            AurexaProfileDraw::rounded(tile, 7.f, leaf % alpha, leaf % alpha);
            AeloItemDraw::draw(peek.kind, LLRect(tile.mLeft + 8, tile.mTop - 7, tile.mLeft + 32, tile.mTop - 31), leaf, alpha);
        }
    }
    {
        const LLRect front(art.mLeft, art.mTop - (finder ? 37 : 44), art.mRight, art.mBottom);
        const Turned tipped(F32(front.getCenterX()), F32(front.mBottom), 0.f, 1.f + .035f * open, 1.f - .24f * open);
        if (look.folders)
        {
            const auto& paint = *look.folders;
            const auto lip = AurexaProfileDraw::mix(paint.front, LLColor4::white, .6f);
            if (finder)
            {
                const LLRect paperEdge(front.mLeft + 5, front.mTop + 3, front.mRight - 5, front.mTop - 6);
                AurexaProfileDraw::rounded(paperEdge, 3.f, LLColor4::white % alpha, lip % alpha);
            }
            AurexaProfileDraw::rounded(front, 7.f, lip % alpha, paint.back % alpha);
            AurexaProfileDraw::rounded(inset(front, 1), 6.f,
                AurexaProfileDraw::mix(paint.front, lip, .42f) % alpha, paint.front % alpha);
        }
        else
        {
            const auto glass = AurexaProfileDraw::mix(look.page(), c.text, look.light() ? .05f : .17f);
            AurexaProfileDraw::rounded(front, 10.f, AurexaProfileDraw::mix(glass, c.text, .20f) % (.9f * alpha), glass % (.6f * alpha));
            AurexaProfileDraw::rounded(inset(front, 1), 9.f, glass % (.78f * alpha), AurexaProfileDraw::mix(glass, look.page(), .5f) % (.97f * alpha));
        }
        if (look.chroma())
            AeloNativePremium::SignatureFinish::Liquid::tide(front, 10.f, AeloNativePremium::SignatureFinish::Liquid::stock(),
                10.f + 11.f * lift + 14.f * open, time, alpha);
        else if (open > .02f) AurexaProfileDraw::rounded(inset(front, 1), 9.f, c.accent % (.10f * open * alpha), c.accent % (.28f * open * alpha));
    }
    AeloRPDraw::text(name, box.getCenterX(), box.mBottom + 30, c.text % alpha, !finder || chosen, box.getWidth() - 16, 1);
    AeloRPDraw::text(note, box.getCenterX(), box.mBottom + 13, c.muted % alpha, false, box.getWidth() - 16, 1);
}

// A line in a panel: an icon, a name and a quiet note at the end.
inline void leaf(const Look& look, const LLRect& box, Picture kind, const std::string& name, const std::string& note,
    F32 hover, bool fresh, F32 alpha)
{
    highlight(look, box, hover, fresh ? 1.f : 0.f, alpha);
    const S32 y = box.getCenterY();
    AeloItemDraw::draw(kind, LLRect(box.mLeft + 8, y + 10, box.mLeft + 28, y - 10), look.c.surface, alpha, look.folders);
    const S32 room = note.empty() ? 0 : llmin(90, AeloRPDraw::textWidth(note, fresh) + 4);
    AeloRPDraw::text(name, box.mLeft + 37, y, look.c.text % alpha, fresh, box.getWidth() - 47 - room);
    if (room) AeloRPDraw::text(note, box.mRight - 9, y, (fresh ? look.c.accent : look.c.muted) % alpha, fresh, room, 2);
}

// A panel: its name, then one place to let go that never moves, then what is
// inside. The caller draws the lines under it.
constexpr S32 panelWide = 240, panelHead = 35, panelSlot = 38, panelFoot = 8, leafTall = 34, panelMost = 262;
inline S32 panelTall(S32 leaves) { return panelHead + panelSlot + llmin(panelMost, leaves * leafTall) + panelFoot; }
inline void panel(const Look& look, const LLRect& box, const std::string& name, const std::string& note, F32 over, F32 alpha, F32 time)
{
    shade(look, box, 13.f, alpha, 7);
    if (look.chroma())
    {
        sheet(look, box, 13.f, look.c.rim, look.page(), alpha);
        AeloNativePremium::SignatureFinish::Liquid::tide(box, 13.f, AeloNativePremium::SignatureFinish::Liquid::stock(), 7.f, time, .8f * alpha);
    }
    else sheet(look, box, 13.f, AurexaProfileDraw::mix(look.c.surface, look.c.text, .24f), look.page(), alpha);
    const S32 y = box.mTop - 19;
    const S32 room = AeloRPDraw::textWidth(note, false) + 4;
    AeloRPDraw::text(name, box.mLeft + 16, y, look.c.text % alpha, true, box.getWidth() - 40 - room);
    AeloRPDraw::text(note, box.mRight - 15, y, look.c.muted % alpha, false, room, 2);
    const LLRect slot(box.mLeft + 8, box.mTop - panelHead, box.mRight - 8, box.mTop - panelHead - panelSlot + 5);
    if (over > .01f) AurexaProfileDraw::rounded(slot, 8.f, look.c.accent % (.18f * over * alpha), look.c.accent % (.18f * over * alpha));
    dashes(slot, AurexaProfileDraw::mix(look.c.muted % .55f, look.c.accent, over) % alpha);
    AeloRPDraw::text("Drop in " + name, slot.getCenterX(), slot.getCenterY(),
        AurexaProfileDraw::mix(look.c.muted, look.c.text, over) % alpha, over > .5f, slot.getWidth() - 20, 1);
}

constexpr S32 carriedTall = 42;
inline S32 carriedWide(const std::string& name) { return llclamp(AeloRPDraw::textWidth(name, true) + 64, 120, 250); }

// The card you carry. Several things make a small stack.
inline void carriedCard(const Look& look, F32 x, F32 y, F32 lean, Picture kind, LLTexture* picture, const std::string& name,
    bool several, F32 size, F32 alpha)
{
    const S32 left = ll_round(x), top = ll_round(y);
    const LLRect box(left, top, left + carriedWide(name), top - carriedTall);
    const auto edge = AurexaProfileDraw::mix(look.c.surface, look.c.text, .32f);
    const Turned turned(F32(box.mLeft + 20), F32(box.getCenterY()), lean, size, size, x - F32(left), y - F32(top));
    if (several)
        for (S32 i = 2; i > 0; --i)
        {
            const Turned under(F32(box.mLeft + 20), F32(box.getCenterY()), F32(i) * -3.2f, 1.f, 1.f, F32(i) * 3.f, F32(i) * -3.f);
            shade(look, box, 12.f, .5f * alpha, 2);
            sheet(look, box, 12.f, edge, look.mix(.12f), alpha);
        }
    shade(look, box, 12.f, alpha, 6);
    sheet(look, box, 12.f, edge, look.page(), alpha);
    const S32 mid = box.getCenterY();
    const LLRect tile(box.mLeft + 8, mid + 14, box.mLeft + 36, mid - 14);
    if (picture) AurexaProfileDraw::rounded(tile, 7.f, LLColor4::white % alpha, LLColor4::white % alpha, picture);
    else AeloItemDraw::draw(kind, tile, look.c.surface, alpha, look.folders);
    AeloRPDraw::text(name, box.mLeft + 46, mid, look.c.text % alpha, true, box.getWidth() - 56);
}
}
