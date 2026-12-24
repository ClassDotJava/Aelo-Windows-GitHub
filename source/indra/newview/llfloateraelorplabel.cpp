/** Life-sim Roleplay: label mode, the home list and shared drawing. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexarp.h"
#include "llaelorplabels.h"
#include "llaeloicondraw.h"
#include "llaelologindraw.h"
#include "llaeloappearance.h"
#include "llaurexarp.h"
#include "llaurexaglass.h"
#include "llaurexarpobjects.h"
#include "llaurexarpobjectpicker.h"
#include "llaurexathemepalette.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llfloaterreg.h"
#include "llfontgl.h"
#include "lllineeditor.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llsdutil.h"
#include "llstring.h"
#include "lltextbox.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewertexture.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <set>

// ---------------------------------------------------------------- drawing
namespace AeloRPDraw
{
namespace
{
F32 luminance(const LLColor4& c) { return .2126f * c.mV[VRED] + .7152f * c.mV[VGREEN] + .0722f * c.mV[VBLUE]; }

const LLFontGL* font(bool bold, bool small)
{
    const LLFontGL* chosen = small ? (bold ? LLFontGL::getFontSansSerifSmallBold() : LLFontGL::getFontSansSerifSmall())
                                   : (bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerif());
    return chosen ? chosen : LLFontGL::getFontSansSerifSmall();
}

void segment(F32 x1, F32 y1, F32 x2, F32 y2, F32 width, const LLColor4& color)
{
    const F32 dx = x2 - x1, dy = y2 - y1, length = std::sqrt(dx * dx + dy * dy);
    if (length < .01f) return;
    const F32 half = width * .5f;
    const F32 nx = -dy / length * half, ny = dx / length * half;
    // Extend each end by half the stroke so corners meet.
    const F32 ex = dx / length * half, ey = dy / length * half;
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(color.mV);
    gGL.vertex2f(x1 - ex + nx, y1 - ey + ny);
    gGL.vertex2f(x1 - ex - nx, y1 - ey - ny);
    gGL.vertex2f(x2 + ex + nx, y2 + ey + ny);
    gGL.vertex2f(x2 + ex - nx, y2 + ey - ny);
    gGL.end();
}

// Line icons on a 24-unit board, y down: points "x,y" joined into a line,
// "|" starts a new line, "c x,y,r" is a circle. Drawn to match the mockup's
// 1.75 stroke icons.
const char* path(const std::string& key)
{
    if (key == "bed") return "3,18 3,11 21,11 21,18|3,14 21,14|5,11 5,7 11,7 11,11|3,18 3,20|21,18 21,20";
    if (key == "sofa") return "5,11 5,8 7,6 17,6 19,8 19,11|3,12 21,12 21,17 3,17 3,12|5,17 5,19|19,17 19,19";
    if (key == "fridge") return "6,3 18,3 18,21 6,21 6,3|6,10 18,10|9,6 9,8|9,13 9,16";
    if (key == "stove") return "4,4 20,4 20,20 4,20 4,4|8,15 16,15|c9,9,1.5|c15,9,1.5";
    if (key == "shower") return "6,21 6,8 7.5,4.6 11,3 14.5,4.6 16,8|13,8 19,8|14,12 14,13|16,15 16,16|18,12 18,13";
    if (key == "bath") return "3,12 21,12 21,15 19,18 17,19 7,19 5,18 3,15 3,12|6,12 6,6 7,4.4 8,4 9,4.4 10,6";
    if (key == "sink") return "4,4 20,4 20,10 18,14.5 12,17.5 6,14.5 4,10 4,4|12,18 12,21|8,21 16,21";
    if (key == "wardrobe") return "5,3 19,3 19,21 5,21 5,3|12,3 12,21|10,12 10,12.6|14,12 14,12.6";
    if (key == "tv") return "3,5 21,5 21,17 3,17 3,5|8,21 16,21|12,17 12,21";
    if (key == "table") return "4,10 20,10|6,10 6,19|18,10 18,19|8,10 8,6 16,6 16,10";
    if (key == "bookshelf") return "5,4 19,4 19,20 5,20 5,4|5,9 19,9|5,14 19,14|9,4 9,9|14,9 14,14|10,14 10,20";
    if (key == "settings") return "4,7 14,7|18,7 20,7|4,17 8,17|12,17 20,17|c16,7,2|c10,17,2";
    if (key == "close") return "7,7 17,17|17,7 7,17";
    if (key.rfind("path:", 0) == 0) return key.c_str() + 5;
    if (key == "search") return "c11,11,6.5|20,20 15.8,15.8";
    if (key == "today") return "c12,12,4|12,2.5 12,5|12,19 12,21.5|2.5,12 5,12|19,12 21.5,12|5.3,5.3 7,7|17,17 18.7,18.7|5.3,18.7 7,17|17,7 18.7,5.3";
    if (key == "food") return "7,3 7,21|5,3 5,8 9,8 9,3|16,21 16,3 19,6 19,12 16,12";
    if (key == "home") return "4,11 12,4 20,11 20,20 15,20 15,14 9,14 9,20 4,20 4,11";
    return "12,5 12,19|5,12 19,12"; // something else
}

// The Signature theme that windows are drawn from now, or nothing.
std::string signature()
{
    const auto style = AurexaGlass::premiumStyle();
    return !AurexaGlass::drawPackSurface && AeloNativePremium::isSignature(style) ? std::string(style) : std::string();
}

// A sheet in that theme's own shape: bevelled, square, cut or softly round.
void sheet(const std::string& style, const LLRect& box, F32 radius, const LLColor4& line, const LLColor4& fill, F32 alpha)
{
    namespace P = AeloNativePremium;
    radius = llmin(radius, 10.f);
    if (P::customFinish(style)) P::SignatureFinish::plate(P::SignatureFinish::paper(style), box, line, fill, alpha, radius);
    else if (P::isTrace(style)) P::TraceStyle::plate(box, line, fill, alpha);
    else P::Isoline::plate(box, radius, line % alpha, fill % alpha);
}

// How the theme in use rounds the keys, rows and fields of its windows.
struct Edges
{
    F32 most = 999.f, share = 1.f; // the roundest a corner gets, also as a part of the height
    F32 cut = 0.f;                 // two corners are cut off instead
    bool pill = false;             // keys are round at both ends
};

const Edges& edges()
{
    static U32 frame = 0;
    static bool pack = false;
    static std::string preview("?");
    static Edges held;
    const U32 now = LLFrameTimer::getFrameCount();
    const bool packed = !!AurexaGlass::drawPackSurface;
    if (frame == now && pack == packed && preview == AurexaGlass::previewTheme) return held;
    frame = now;
    pack = packed;
    preview = AurexaGlass::previewTheme;
    held = Edges();
    namespace P = AeloNativePremium;
    using World = P::Isoline::Paper::World;
    const auto style = signature();
    if (P::isTrace(style)) { held.most = 7.f; held.share = .22f; }
    if (!P::customFinish(style)) return held;
    const auto paper = P::SignatureFinish::paper(style);
    switch (paper.world)
    {
        case World::Typeset: held.most = 0.f; break;
        case World::Papercraft: held.cut = 3.f; break;
        case World::Graffiti: held.cut = 5.f; break;
        case World::Switchboard: held.most = 5.f; break;
        case World::Ghostlight: held.most = 10.f; break;
        case World::Murmur: held.most = 3.f; break;
        case World::Thorn: held.cut = 5.f; break;
        case World::Vesper: held.most = 4.f; break;
        case World::Seam: held.most = 5.f; break;
        case World::Void: held.cut = 4.f; break;
        case World::Paradox: held.most = 9.f; break;
        case World::Frequency: held.most = 11.f; held.share = .34f; break;
        case World::Mono: case World::Drift: case World::Chroma: held.pill = true; break;
        default: if (paper.rift) held.cut = 6.f; else held.most = 8.f;
    }
    return held;
}
}

Colors colors()
{
    const auto& theme = AurexaThemePalette::current();
    Colors c;
    c.surface = theme.surface;
    c.text = theme.text;
    c.muted = theme.muted;
    c.accent = theme.accent;
    c.light = luminance(theme.surface) > .5f;
    const bool meridian = !AurexaGlass::drawPackSurface && AeloNativePremium::isMeridian(AurexaGlass::premiumStyle());
    if (meridian) c.light = AeloNativePremium::Meridian::palette().light;
    c.rim = theme.text % .14f;
    c.good = c.light ? LLColor4(.06f, .44f, .24f, 1.f) : LLColor4(.56f, .88f, .69f, 1.f);
    c.warn = c.light ? LLColor4(.60f, .32f, .02f, 1.f) : LLColor4(1.f, .79f, .54f, 1.f);
    c.warnFill = LLColor4(1.f, .70f, .34f, 1.f);
    // Small red words have to read on every paper. That only changes with the
    // theme, so it is worked out once.
    static LLColor4 paper, red, readable;
    if (paper != c.surface || red != theme.fills[0])
    {
        paper = c.surface;
        red = theme.fills[0];
        readable = AeloAppearance::readable(red, paper, 4.6f);
    }
    c.bad = readable;
    c.bar = c.light ? LLColor4(.20f, .66f, .42f, 1.f) : LLColor4(.435f, .812f, .592f, 1.f);
    c.track = theme.text % .14f;
    using AurexaProfileDraw::mix;
    c.side = c.light ? mix(c.surface, c.text, .045f) : mix(c.surface, LLColor4::black, .22f);
    c.raised = c.light ? mix(c.surface, LLColor4::white, .75f) : mix(c.surface, c.text, .085f);
    c.hover = mix(c.surface, c.text, c.light ? .085f : .13f);
    c.soft = mix(c.surface, c.accent, c.light ? .11f : .16f); // light enough for a muted second line
    const LLColor4 ink = c.light ? LLColor4(.067f, .067f, .067f, 1.f) : mix(LLColor4::black, c.surface, .5f);
    c.on = AeloAppearance::contrast(LLColor4::white, c.accent) >= AeloAppearance::contrast(ink, c.accent) ? LLColor4::white : ink;
    if (AurexaGlass::standard() && (AeloStandard::studio() || AeloStandard::desktop()))
    {
        const auto& look = AeloStandard::look;
        c.rim = AeloStandard::clearGlass(look) ? look.ink % .16f : look.line;
        c.side = look.side;
        c.raised = look.raised;
        c.on = look.onAccent;
        c.hover = look.hover;
        c.soft = look.soft;
    }
    else if (meridian)
    {
        const auto& p = AeloNativePremium::Meridian::palette();
        c.rim = p.rule;
        c.side = p.shade;
        c.raised = p.raised;
        c.on = p.face;
        c.hover = mix(p.face,p.accent,.085f);
        c.soft = mix(p.face,p.accent,.125f);
    }
    return c;
}

void card(const LLRect& box, bool highlight, F32 radius, F32 alpha)
{
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const auto c = colors();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (!AurexaGlass::drawPackSurface && AeloNativePremium::isMeridian(AurexaGlass::premiumStyle()))
    {
        namespace M = AeloNativePremium::Meridian;
        if (!highlight && radius>=14.f && box.getHeight()>210 && box.getWidth()>320)
            M::casework(box,M::seconds(),alpha);
        else if (highlight) AeloNativePremium::Isoline::plate(box,radius,c.accent%alpha,c.raised%alpha);
        else M::plate(box,radius,alpha);
        return;
    }
    if (const auto style = signature(); !style.empty())
        return sheet(style, box, radius, highlight ? c.accent : AurexaThemePalette::current().frame, c.surface, alpha);
    const LLColor4 rim = (highlight ? c.accent : c.rim) % alpha;
    AurexaProfileDraw::rounded(box, radius, rim, rim);
    LLRect face(box);
    face.stretch(-1);
    const LLColor4 fill = c.surface % (.94f * alpha);
    AurexaProfileDraw::rounded(face, radius - 1.f, fill, fill);
}

F32 corners(const LLRect& box, F32 radius)
{
    const auto style = signature();
    if (style.empty()) return radius;
    namespace P = AeloNativePremium;
    if (P::isMeridian(style)) return 15.f;
    if (P::isTrace(style)) return 7.f;
    if (P::isSidekick(style)) return 12.f;
    if (!P::customFinish(style)) return 10.f;
    using World = P::Isoline::Paper::World;
    const auto paper = P::SignatureFinish::paper(style);
    switch (paper.world)
    {
        case World::Mono: return llclamp(.06f * llmin(box.getWidth(), box.getHeight()), 9.f, 22.f);
        case World::Murmur: return 3.f;
        case World::Thorn: return 9.f; // keep rounded child fills inside the 5 px bevel
        case World::Vesper: return 4.f;
        case World::Seam: return 5.f;
        case World::Void: return 4.f;
        case World::Paradox: return 10.f;
        case World::Frequency: return 14.f;
        case World::Chroma: return 18.f;
        case World::Drift: return 16.f;
        case World::Switchboard: return 5.f;
        case World::Papercraft: return 2.f;
        case World::Typeset: return 0.f;
        case World::Graffiti: return 17.f; // rounds just inside the cut corners
        default: return paper.rift ? 20.5f : 10.f;
    }
}

bool window(LLFloater* view, F32 radius, const Header& header, F32 alpha)
{
    const LLRect box = view->getLocalRect();
    if (box.getWidth() < 4 || box.getHeight() < 4 || alpha <= 0.f) return false;
    const auto c = colors();
    const auto style = signature();
    const bool front = view->isFrontmost() || view->hasFocus();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (!style.empty() || AurexaGlass::standard())
        AeloStandard::shadow(box, corners(box, radius), alpha * (front ? 1.f : .75f));
    if (style.empty())
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = rim.mV[VALPHA] = 1.f;
        rim = AurexaProfileDraw::mix(face, rim, c.rim.mV[VALPHA]);
        AurexaProfileDraw::rounded(box, radius, rim % alpha, rim % alpha);
        LLRect inner(box);
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, radius - 1.f, face % alpha, face % alpha);
        return false;
    }
    namespace P = AeloNativePremium;
    P::draw(style, P::Surface::Window, box, alpha, c.surface, c.accent, 0.f, style != "seam" || front);
    const S32 buttons = header.buttons ? header.buttons : box.mRight - 44;
    if (header.height <= 0) return false;
    P::Isoline::horizon(view, box, header.height, 14.f, F32(llmin(header.words, buttons - 8)), F32(buttons), front,
        P::Isoline::paper(style), alpha);
    return true;
}

void card(LLFloater* owner, bool highlight, F32 radius)
{
    if (!AurexaGlass::drawPackSurface && AurexaGlass::premiumStyle() == "seam")
        window(owner, radius);
    else
        card(owner->getLocalRect(), highlight, radius);
}

void rounded(const LLRect& box, F32 radius, const LLColor4& top, const LLColor4& bottom, LLTexture* picture, const LLRectf& part)
{
    const auto& own = edges();
    const F32 high = F32(box.getHeight()), wide = F32(box.getWidth());
    // Dots, faces, counts and switches.
    const bool round = radius * 2.f >= llmin(high, wide) - 2.f && (std::abs(wide - high) < 3.f || (wide <= 48.f && high <= 28.f));
    if (!round && own.cut > 0.f && radius > 2.f)
    {
        const F32 l = F32(box.mLeft), t = F32(box.mTop), r = F32(box.mRight), b = F32(box.mBottom);
        const F32 cut = llmin(own.cut, radius, .35f * llmin(wide, high));
        const AurexaProfileDraw::EdgePoint corners[] = {
            {l, b, -.71f, -.71f}, {r - cut, b, .38f, -.92f}, {r, b + cut, .92f, -.38f},
            {r, t, .71f, .71f}, {l + cut, t, -.38f, .92f}, {l, t - cut, -.92f, .38f}};
        return AurexaProfileDraw::fillContour(box, top, bottom, 6, [&](S32 i) { return corners[i]; }, picture, part);
    }
    // What is left of the straight side says whether it is a key. That does not
    // change for the face inside a rim, so both get the same shape.
    if (!round && own.pill && !picture && radius >= 5.f && wide > 1.6f * high && high - 2.f * radius <= 14.f) radius = high * .5f;
    else if (!round) radius = llmin(radius, own.most, own.share * high);
    AurexaProfileDraw::rounded(box, radius, top, bottom, picture, part);
}

void toggle(const void* who, const LLRect& track, bool on, F32 alpha)
{
    constexpr auto Switched = AeloFluid::Part(8); // a button keeps the parts before it for itself
    toggle(track, AeloStandard::glide(who, Switched, on ? 1.f : 0.f), alpha);
}

void toggle(const LLRect& track, F32 at, F32 alpha)
{
    using AurexaProfileDraw::mix;
    const auto c = colors();
    at = llclamp(at, 0.f, 1.f);
    const S32 size = track.getHeight() - 6, left = track.mLeft + 3 + ll_round(at * F32(track.getWidth() - 6 - size));
    const LLColor4 face = mix(mix(c.surface, c.text, .2f), c.accent, at);
    // A light knob over a dark track often ends as a dark one over a light
    // track. Blending the two would hide it half way, so it takes whichever
    // ink reads on the track as it is now.
    const LLColor4 knob = AeloAppearance::contrast(c.text, face) >= AeloAppearance::contrast(c.on, face) ? c.text : c.on;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AurexaProfileDraw::rounded(track, F32(track.getHeight()) * .5f, face % alpha, face % alpha);
    AurexaProfileDraw::ellipse(LLRect(left, track.mTop - 3, left + size, track.mBottom + 3), knob % alpha);
}

void ground(const LLView* view, const LLRect& box, const LLColor4& fill)
{
    const LLView* window = view;
    while (window && !dynamic_cast<const LLFloater*>(window)) window = window->getParent();
    const F32 radius = AurexaGlass::standard() ? AeloStandard::look.radius - 1.f :
        llmax(0.f, corners((window ? window : view)->getLocalRect(), 10.f) - 1.f);
    LLRect placed(box), shape(box);
    if (window && window != view) view->localRectToOtherView(box, &placed, window);
    const S32 reach = llceil(radius);
    const bool low = window && placed.mBottom <= 2;
    shape.mTop += reach;
    if (!low) shape.mBottom -= reach;
    if (!low || placed.mLeft > 2) shape.mLeft -= reach;
    if (!low || placed.mRight < window->getRect().getWidth() - 2) shape.mRight += reach;
    const LLLocalClipRect clip(box);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AurexaProfileDraw::rounded(shape, radius, fill, fill);
}

void cover(const LLView* view, const LLRect& box, const LLColor4& left, const LLColor4& right)
{
    const LLRect window = view->getLocalRect();
    // Away from the edges, inside a frame, it is a plain band.
    const bool edge = box.mTop >= window.mTop - 1 && box.mLeft <= window.mLeft + 1 && box.mRight >= window.mRight - 1;
    const F32 radius = edge ? llmax(0.f, corners(window, 14.f) - 1.f) : 0.f;
    LLRect band(box);
    if (edge) band.set(window.mLeft + 1, window.mTop - 1, window.mRight - 1, box.mBottom);
    const S32 reach = llmin(llceil(radius), band.getWidth() / 2);
    if (band.getWidth() < 2 || band.getHeight() < 1) return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (reach > 0)
    {
        LLRect shape(band);
        shape.mBottom -= reach;
        for (const bool end : {false, true})
        {
            const LLLocalClipRect clip(end ? LLRect(band.mRight - reach, band.mTop, band.mRight, band.mBottom) :
                LLRect(band.mLeft, band.mTop, band.mLeft + reach, band.mBottom));
            AurexaProfileDraw::rounded(shape, radius, end ? right : left, end ? right : left);
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(left.mV);
    gGL.vertex2i(band.mLeft + reach, band.mBottom);
    gGL.vertex2i(band.mLeft + reach, band.mTop);
    gGL.color4fv(right.mV);
    gGL.vertex2i(band.mRight - reach, band.mBottom);
    gGL.vertex2i(band.mRight - reach, band.mTop);
    gGL.end();
}

void icon(AeloIcons::Icon key, const LLRect& box, const LLColor4& color, F32)
{
    AeloIconDraw::draw(key, box, color, AeloAppearance::tokens.increaseContrast);
}

void icon(const std::string& key, const LLRect& box, const LLColor4& color, F32 stroke)
{
    const F32 unit = F32(llmin(box.getWidth(), box.getHeight())) / 24.f;
    if (unit <= 0.f) return;
    const F32 left = F32(box.getCenterX()) - 12.f * unit, top = F32(box.getCenterY()) + 12.f * unit;
    const F32 width = llmax(1.f, stroke * unit);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const std::string all = path(key);
    size_t start = 0;
    while (start <= all.size())
    {
        const size_t end = std::min(all.find('|', start), all.size());
        const std::string part = all.substr(start, end - start);
        start = end + 1;
        if (part.empty()) continue;
        if (part[0] == 'c')
        {
            char* next = nullptr;
            const F32 cx = std::strtof(part.c_str() + 1, &next);
            const F32 cy = std::strtof(next + 1, &next);
            const F32 r = std::strtof(next + 1, &next);
            constexpr int steps = 16;
            for (int i = 0; i < steps; ++i)
            {
                const F32 a = F_TWO_PI * F32(i) / steps, b = F_TWO_PI * F32(i + 1) / steps;
                segment(left + (cx + r * std::cos(a)) * unit, top - (cy + r * std::sin(a)) * unit,
                    left + (cx + r * std::cos(b)) * unit, top - (cy + r * std::sin(b)) * unit, width, color);
            }
            continue;
        }
        const char* cursor = part.c_str();
        bool first = true;
        F32 px = 0.f, py = 0.f;
        while (*cursor)
        {
            char* next = nullptr;
            const F32 x = std::strtof(cursor, &next);
            if (next == cursor || *next != ',') break;
            const F32 y = std::strtof(next + 1, &next);
            if (!first) segment(left + px * unit, top - py * unit, left + x * unit, top - y * unit, width, color);
            first = false;
            px = x;
            py = y;
            cursor = next;
            while (*cursor == ' ') ++cursor;
        }
    }
}

S32 textWidth(const std::string& value, bool bold, bool small)
{
    return font(bold, small)->getWidth(value);
}

void text(const std::string& value, S32 x, S32 y, const LLColor4& color, bool bold, S32 maxWidth, S32 align, bool small)
{
    if (value.empty() || maxWidth <= 0) return;
    const auto horizontal = align == 1 ? LLFontGL::HCENTER : align == 2 ? LLFontGL::RIGHT : LLFontGL::LEFT;
    font(bold, small)->renderUTF8(value, 0, F32(x), F32(y), color, horizontal, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

bool hovered(const LLView* root, const LLView* child)
{
    if (!root || !child || !child->getVisible()) return false;
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(root, &x, &y);
    return child->getRect().pointInRect(x, y);
}

// How far a button has answered the pointer and a press. Both glide, from
// wherever they are. A button keeps the parts before these for itself.
struct Touched { F32 over, down; };
static Touched touched(const LLView* root, const LLButton* button)
{
    constexpr auto Over = AeloFluid::Part(9), Down = AeloFluid::Part(10);
    const bool usable = button->getEnabled(), pressed = usable && gFocusMgr.getMouseCapture() == button;
    const bool hover = usable && (hovered(root, button) || button->hasFocus());
    return {llclamp(AeloStandard::glide(button, Over, hover ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f),
        llclamp(AeloStandard::glide(button, Down, pressed ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f)};
}

F32 over(const LLView* root, const LLButton* button) { return button ? touched(root, button).over : 0.f; }

F32 arrived(LLViewerFetchedTexture* picture)
{
    return picture ? llclamp(AeloStandard::glide(picture, AeloFluid::Part::Show, picture->getDiscardLevel() >= 0 ? 1.f : 0.f), 0.f, 1.f) : 0.f;
}

void wash(const LLView* root, const LLButton* button, bool selected, F32 radius)
{
    if (!button || !button->getVisible()) return;
    constexpr auto Chosen = AeloFluid::Part(11);
    const auto c = colors();
    const auto [over, down] = touched(root, button);
    const F32 on = llclamp(AeloStandard::glide(button, Chosen, selected ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f);
    using Surface=AeloNativePremium::Surface;
    if(AurexaGlass::nativeSurface(selected?Surface::UtilitySelected:over>.5f?Surface::UtilityHover:Surface::Utility,
        button->getRect(),button->getEnabled()?1.f:.5f,over))return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const LLColor4 fill = AurexaProfileDraw::mix(c.text % (.06f + .06f * over + .05f * down), c.accent % (.26f + .08f * over + .06f * down), on);
    AurexaProfileDraw::rounded(button->getRect(), radius, fill, fill);
    AeloStandard::ripple(button, button->getRect(), radius, c.accent % .16f);
    if (on > .01f) AeloLoginDraw::ring(button->getRect(), radius, 1.f, c.accent % on);
}

// The ISOLINE version of a labelled button; false under every other theme.
static bool isolineButton(const LLButton* button, const std::string& label, bool main, bool hover)
{
    const auto page = AurexaGlass::isoline(button);
    if (!page) return false;
    namespace Isoline = AeloNativePremium::Isoline;
    const auto& box = button->getRect();
    const bool usable = button->getEnabled();
    const F32 radius = main ? 18.f : 8.f, alpha = usable ? 1.f : .5f;
    Isoline::button(button, box, radius, *page, main, gFocusMgr.getMouseCapture() == button, button->hasFocus(),
        Isoline::glide(button, AeloFluid::Part::Show, hover && usable ? 1.f : 0.f, AeloFluid::quick), alpha);
    AeloStandard::ripple(button, box, radius, Isoline::signal() % .30f);
    text(label, box.getCenterX(), box.getCenterY(), main ? page->face : usable ? page->ink : page->muted, main, box.getWidth() - 16, 1);
    return true;
}

void outlined(const LLView* root, const LLButton* button, const std::string& label)
{
    if (!button || !button->getVisible()) return;
    const auto c = colors();
    if(isolineButton(button,label,false,hovered(root,button)||button->hasFocus()))return;
    const auto [over, down] = touched(root, button);
    using Surface=AeloNativePremium::Surface;
    if(AurexaGlass::nativeSurface(gFocusMgr.getMouseCapture()==button?Surface::UtilityPressed:over>.5f?Surface::UtilityHover:Surface::Utility,
        button->getRect(),button->getEnabled()?1.f:.5f,over))
    {
        const auto& box=button->getRect();
        text(label,box.getCenterX(),box.getCenterY(),button->getEnabled()?c.text:c.muted,false,box.getWidth()-16,1);
        return;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto& box = button->getRect();
    const LLColor4 rim = c.text % .22f;
    AurexaProfileDraw::rounded(box, 8.f, rim, rim);
    LLRect face(box);
    face.stretch(-1);
    const LLColor4 fill = AurexaProfileDraw::mix(c.surface, c.text, .02f + .08f * over + .05f * down);
    AurexaProfileDraw::rounded(face, 7.f, fill, fill);
    AeloStandard::ripple(button, face, 7.f, c.accent % .20f);
    const LLColor4 ink = button->getEnabled() ? c.text : c.muted;
    text(label, box.getCenterX(), box.getCenterY(), ink, false, box.getWidth() - 8, 1);
}

void primary(const LLView* root, const LLButton* button, const std::string& label)
{
    if (!button || !button->getVisible()) return;
    const auto c = colors();
    if(isolineButton(button,label,true,hovered(root,button)||button->hasFocus()))return;
    const auto [over, down] = touched(root, button);
    using Surface=AeloNativePremium::Surface;
    if(AurexaGlass::nativeSurface(gFocusMgr.getMouseCapture()==button?Surface::Pressed:Surface::Selected,
        button->getRect(),button->getEnabled()?1.f:.5f,over))
    {
        const auto& box=button->getRect();
        text(label,box.getCenterX(),box.getCenterY(),button->getEnabled()?c.text:c.muted,true,box.getWidth()-16,1);
        return;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto& box = button->getRect();
    // Every change moves away from the colour of the words, so they stay readable.
    const auto away = AeloAppearance::luminance(c.on) > .5f ? LLColor4::black : LLColor4::white;
    LLColor4 fill = AurexaProfileDraw::mix(c.accent, away, .12f * over + .10f * down);
    if (!button->getEnabled()) fill = fill % .45f;
    AurexaProfileDraw::rounded(box, 9.f, fill, fill);
    AeloStandard::ripple(button, box, 9.f, c.on % .22f);
    text(label, box.getCenterX(), box.getCenterY(), c.on, true, box.getWidth() - 8, 1);
}

void tabs(const LLView* root, const std::vector<Tab>& row, const LLButton* chosen, S32 inset)
{
    std::vector<Tab> shown;
    size_t current = 0;
    for (const auto& tab : row)
    {
        if (!tab.button || !tab.button->getVisible()) continue;
        if (tab.button == chosen) current = shown.size();
        shown.push_back(tab);
    }
    if (shown.empty()) return;
    const auto c = colors();
    // The line's place is counted in tabs, so it stays under them while the
    // window is resized.
    constexpr auto Line = AeloFluid::Part(12);
    const F32 at = llclamp(AeloStandard::glide(root, Line, F32(current)), 0.f, F32(shown.size() - 1));
    for (size_t i = 0; i < shown.size(); ++i)
    {
        const auto& box = shown[i].button->getRect();
        const bool on = shown[i].button == chosen;
        const F32 over = touched(root, shown[i].button).over, under = llclamp(1.f - std::abs(at - F32(i)), 0.f, 1.f);
        text(shown[i].title, box.getCenterX(), box.getCenterY(), AurexaProfileDraw::mix(c.muted, c.text, llmax(over, under)), on,
            box.getWidth(), 1, false);
        if (!on && over > .01f) gl_rect_2d(box.mLeft + inset, box.mBottom + 1, box.mRight - inset, box.mBottom, c.text % (.25f * over));
    }
    const size_t before = size_t(llfloor(at)), after = llmin(before + 1, shown.size() - 1);
    const auto& a = shown[before].button->getRect();
    const auto& b = shown[after].button->getRect();
    const F32 part = at - F32(before);
    const S32 left = ll_round(F32(a.mLeft) + F32(b.mLeft - a.mLeft) * part), right = ll_round(F32(a.mRight) + F32(b.mRight - a.mRight) * part);
    gl_rect_2d(left + inset, a.mBottom + 2, right - inset, a.mBottom, c.accent);
}
}

// ---------------------------------------------------------------- label mode
namespace
{
bool labelMode = false;
bool suggesting = false;
int pickToken = 0;
std::set<LLUUID> skipped;

LLFloaterAeloRPLabel* labelWindow()
{
    return dynamic_cast<LLFloaterAeloRPLabel*>(LLFloaterReg::showInstance("aelo_rp_label"));
}

LLSD nextSuggestion()
{
    for (const auto& row : llsd::inArray(AurexaRPObjects::suggestions()))
        if (!skipped.count(row["id"].asUUID())) return row;
    return LLSD();
}

void stopPicking()
{
    ++pickToken; // the cancelled pick's callback sees a stale token and does nothing
    AurexaRPObjectPicker::cancel();
}

void pickNext()
{
    if (!labelMode) return;
    if (suggesting)
    {
        const auto next = nextSuggestion();
        if (next.isMap())
        {
            if (auto* window = labelWindow()) window->showFor(next["id"].asUUID());
            return;
        }
        suggesting = false;
        AurexaRP::notice("Everything Aelo could suggest here is labelled.");
    }
    const int token = ++pickToken;
    AurexaRPObjectPicker::Options options;
    options.prompt = "Label mode";
    options.allowChild = false;
    options.quiet = true;
    AurexaRPObjectPicker::begin(options, [token](const AurexaRPObjectPicker::Hit* hit)
    {
        if (token != pickToken) return;
        // Esc or right-click leaves label mode, like the banner's Done.
        if (!hit)
        {
            LLFloaterAeloRPLabel::endLabelMode();
            return;
        }
        if (auto* window = labelWindow()) window->showFor(hit->object);
    });
}

constexpr S32 tileCount = S32(AeloRPLabels::kinds.size());
}

void LLFloaterAeloRPLabel::beginLabelMode()
{
    if (!AurexaRP::active())
    {
        AurexaRP::notice("Turn on Roleplay mode to label objects.");
        return;
    }
    const bool already = labelMode;
    labelMode = true;
    if (!already)
    {
        suggesting = false;
        skipped.clear();
    }
    AurexaRPObjects::setLabelMode(true);
    LLFloaterReg::showInstance("aelo_rp_label_banner");
    LLFloaterReg::showInstance("aelo_rp_label_home");
    auto* window = LLFloaterReg::findInstance("aelo_rp_label");
    if (!window || !window->getVisible()) pickNext();
}

void LLFloaterAeloRPLabel::endLabelMode()
{
    const bool was = labelMode;
    labelMode = false;
    suggesting = false;
    stopPicking();
    AurexaRPObjects::setLabelMode(false);
    for (const auto* name : {"aelo_rp_label", "aelo_rp_label_banner", "aelo_rp_label_home"})
        if (auto* floater = LLFloaterReg::findInstance(name)) floater->closeFloater();
    if (was) AurexaRP::notice("Labels saved for this home.");
}

bool LLFloaterAeloRPLabel::labelModeOn() { return labelMode; }

void LLFloaterAeloRPLabel::suggestAll()
{
    if (!labelMode) beginLabelMode();
    skipped.clear();
    if (!nextSuggestion().isMap())
    {
        AurexaRP::notice("Nothing nearby looks like something Aelo knows yet. Click an object to label it.");
        return;
    }
    suggesting = true;
    stopPicking();
    pickNext();
}

LLUUID LLFloaterAeloRPLabel::labelling()
{
    auto* window = dynamic_cast<LLFloaterAeloRPLabel*>(LLFloaterReg::findInstance("aelo_rp_label"));
    return window && window->getVisible() ? window->mObject : LLUUID::null;
}

bool LLFloaterAeloRPLabel::postBuild()
{
    setBackgroundVisible(false);
    for (S32 i = 0; i < tileCount; ++i)
    {
        auto* tile = getChild<LLButton>("type_" + std::to_string(i));
        tile->setLabel(LLStringUtil::null);
        tile->setToolTip(std::string(AeloRPLabels::kinds[size_t(i)].title));
        tile->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { choose(i, true); });
    }
    getChild<LLLineEditor>("label_name")->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        static_cast<LLFloaterAeloRPLabel*>(data)->mNamed = true;
    }, this);
    getChild<LLButton>("label_save")->setClickedCallback([this](LLUICtrl*, const LLSD&) { save(); });
    getChild<LLButton>("label_skip")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mObject.notNull()) skipped.insert(mObject);
        advance();
    });
    for (const auto* name : {"label_save", "label_skip"}) getChild<LLButton>(name)->setLabel(LLStringUtil::null);
    getChild<LLTextBox>("label_unlocks")->setColor(AeloRPDraw::colors().good);
    return true;
}

void LLFloaterAeloRPLabel::advance()
{
    if (labelMode && suggesting)
    {
        const auto next = nextSuggestion();
        if (next.isMap())
        {
            showFor(next["id"].asUUID());
            return;
        }
        suggesting = false;
    }
    closeFloater();
    pickNext();
}

void LLFloaterAeloRPLabel::save()
{
    auto* object = gObjectList.findObject(mObject);
    std::string name = getChild<LLLineEditor>("label_name")->getText();
    LLStringUtil::trim(name);
    const auto& kind = AeloRPLabels::kinds[size_t(llclamp(mKind, 0, tileCount - 1))];
    bool saved = false;
    if (!mEditing.empty()) saved = AurexaRPObjects::relabel(mEditing, kind.key, name);
    else if (object)
        saved = AurexaRPObjects::assign(object, kind.role, name.empty() ? std::string(kind.title) : name, LLSD(),
            gSavedSettings.getBOOL("AeloRoleplayHomeTool"), kind.key);
    if (!saved)
    {
        const auto reason = AurexaRP::status();
        getChild<LLTextBox>("label_unlocks")->setText(reason.empty() ?
            std::string("That object is no longer there. Pick another one.") : reason);
        return;
    }
    advance();
}

void LLFloaterAeloRPLabel::showFor(const LLUUID& object)
{
    mObject = object;
    mEditing.clear();
    mChosen = mNamed = false;
    mKind = -1;
    // Something already labelled opens with its label, ready to change.
    for (const auto& entry : llsd::inArray(AurexaRP::savedData()["objects"]))
        if (entry["object"].asUUID() == object)
        {
            mEditing = entry["id"].asString();
            const auto& kind = AeloRPLabels::kindOf(entry["kind"].asString(), entry["type"].asString());
            choose(S32(AeloRPLabels::indexOf(kind)), false);
            getChild<LLLineEditor>("label_name")->setText(entry["name"].asString());
            mChosen = mNamed = true;
            break;
        }
    if (mEditing.empty()) choose(tileCount - 1, false);
    getChild<LLButton>("label_skip")->setToolTip(std::string(labelMode ? "Leave this one and pick another" : "Close"));
    AurexaRPObjects::focus(object);
    if (gFloaterView)
    {
        // Left of centre, clear of the home list on the right.
        const auto view = gFloaterView->getLocalRect();
        const S32 w = getRect().getWidth(), h = getRect().getHeight();
        setOrigin(llclamp(view.getWidth() / 3 - w / 2, 12, llmax(12, view.getWidth() - w - 344)),
            llclamp(view.getHeight() - h - 150, 12, llmax(12, view.getHeight() - h - 12)));
    }
    setFocus(true);
}

void LLFloaterAeloRPLabel::choose(S32 index, bool byHand)
{
    index = llclamp(index, 0, tileCount - 1);
    if (byHand) mChosen = true;
    if (index == mKind && !byHand) return;
    mKind = index;
    const auto& kind = AeloRPLabels::kinds[size_t(index)];
    for (S32 i = 0; i < tileCount; ++i) getChild<LLButton>("type_" + std::to_string(i))->setToggleState(i == index);
    getChild<LLTextBox>("label_unlocks")->setText(std::string(kind.unlocks));
    if (!mNamed) getChild<LLLineEditor>("label_name")->setText(std::string(kind.title));
}

void LLFloaterAeloRPLabel::draw()
{
    // An object's name arrives a moment after the click; keep the guess live
    // until the resident chooses for themselves.
    auto* object = gObjectList.findObject(mObject);
    const auto name = AurexaRPObjects::name(object);
    const auto& guessed = AeloRPLabels::guess(name);
    if (!mChosen && !name.empty()) choose(S32(AeloRPLabels::indexOf(guessed)), false);
    std::string line;
    if (!mEditing.empty()) line = name.empty() ? std::string("Change what this is or what its tag says.")
                                               : "\"" + name + "\" is labelled. Change it below.";
    else if (name.empty()) line = "Reading this object's name\xE2\x80\xA6";
    else line = "Aelo's guess from its name \"" + name + "\": " + guessed.title;
    getChild<LLTextBox>("label_guess")->setText(line);
    getChild<LLButton>("label_save")->setEnabled((object != nullptr || !mEditing.empty()) && AurexaRP::active());

    AeloRPDraw::card(this, false, 14.f);
    const auto c = AeloRPDraw::colors();
    for (S32 i = 0; i < tileCount; ++i)
    {
        auto* tile = getChild<LLButton>("type_" + std::to_string(i));
        const bool on = i == mKind;
        AeloRPDraw::wash(this, tile, on, 10.f);
    }
    LLFloater::draw();
    for (S32 i = 0; i < tileCount; ++i)
    {
        auto* tile = getChild<LLButton>("type_" + std::to_string(i));
        const auto& kind = AeloRPLabels::kinds[size_t(i)];
        const auto& box = tile->getRect();
        const bool on = i == mKind;
        AeloRPDraw::icon(kind.key, LLRect(box.getCenterX() - 12, box.mTop - 10, box.getCenterX() + 12, box.mTop - 34), c.text);
        AeloRPDraw::text(kind.title, box.getCenterX(), box.mBottom + 13, c.text, on, box.getWidth() - 6, 1);
    }
    AeloRPDraw::outlined(this, getChild<LLButton>("label_skip"), labelMode ? "Skip" : "Close");
    AeloRPDraw::primary(this, getChild<LLButton>("label_save"), "Save label");
}

// ---------------------------------------------------------------- banner
bool LLFloaterAeloRPLabelBanner::postBuild()
{
    setBackgroundVisible(false);
    auto* done = getChild<LLButton>("banner_done");
    done->setLabel(LLStringUtil::null);
    done->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterAeloRPLabel::endLabelMode(); });
    return true;
}

void LLFloaterAeloRPLabelBanner::draw()
{
    if (!LLFloaterAeloRPLabel::labelModeOn()) return;
    if (!AurexaRP::active())
    {
        // Roleplay turned off while labelling: leave label mode after this frame.
        doOnIdleOneTime([] { LLFloaterAeloRPLabel::endLabelMode(); });
        return;
    }
    if (gFloaterView)
    {
        // Across the top, where the top bar sits while labelling.
        const auto view = gFloaterView->getLocalRect();
        const S32 w = llmax(480, view.getWidth() - 24), h = getRect().getHeight();
        if (getRect().getWidth() != w) reshape(w, h);
        const S32 top = view.getHeight() - 12;
        if (getRect().mLeft != 12 || getRect().mTop != top) setOrigin(12, top - h);
    }
    S32 labelled = 0;
    for (const auto& row : llsd::inArray(AurexaRPObjects::home()))
        if (row["distance"].asReal() <= 16.) ++labelled;
    const S32 toGo = S32(AurexaRPObjects::suggestions().size());
    std::string count = std::to_string(labelled) + " labelled";
    count += toGo ? " \xC2\xB7 " + std::to_string(toGo) + " to go in this room" : std::string(" in this room");
    getChild<LLTextBox>("banner_count")->setText(count);
    AeloRPDraw::card(this, true, 14.f);
    LLFloater::draw();
    AeloRPDraw::primary(this, getChild<LLButton>("banner_done"), "Done");
}

// ---------------------------------------------------------------- home list
namespace
{
constexpr S32 homeRows = 6;
}

bool LLFloaterAeloRPLabelHome::postBuild()
{
    setBackgroundVisible(false);
    for (S32 i = 0; i < homeRows; ++i)
    {
        auto* button = getChild<LLButton>("row_edit_" + std::to_string(i));
        button->setLabel(LLStringUtil::null);
        button->setClickedCallback([this, i](LLUICtrl*, const LLSD&)
        {
            if (i >= mRows.size()) return;
            const auto row = mRows[i];
            stopPicking();
            if (auto* window = labelWindow()) window->showFor(row["object"].asUUID());
        });
    }
    auto* suggest = getChild<LLButton>("home_suggest");
    suggest->setLabel(LLStringUtil::null);
    suggest->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterAeloRPLabel::suggestAll(); });
    auto* share = getChild<LLButton>("home_share");
    share->setLabel(LLStringUtil::null);
    share->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRPObjects::setSharingHome(!AurexaRPObjects::sharingHome()); });
    return true;
}

bool LLFloaterAeloRPLabelHome::handleMouseDown(S32 x, S32 y, MASK mask)
{
    // Click a row to find that object: its tag and outline glow for a moment.
    for (size_t i = 0; i < mRowRects.size() && S32(i) < mRows.size(); ++i)
    {
        if (!mRowRects[i].pointInRect(x, y)) continue;
        const auto* edit = getChild<LLButton>("row_edit_" + std::to_string(i));
        if (edit->getVisible() && edit->getRect().pointInRect(x, y)) break; // the row's button handles it
        AurexaRPObjects::focus(mRows[S32(i)]["object"].asUUID());
        return true;
    }
    return LLFloater::handleMouseDown(x, y, mask);
}

void LLFloaterAeloRPLabelHome::draw()
{
    if (!LLFloaterAeloRPLabel::labelModeOn()) return;
    if (gFloaterView)
    {
        const auto view = gFloaterView->getLocalRect();
        const S32 w = getRect().getWidth(), h = getRect().getHeight();
        const S32 left = view.getWidth() - 12 - w, top = view.getHeight() - 84;
        if (getRect().mLeft != left || getRect().mTop != top) setOrigin(left, top - h);
    }
    const auto c = AeloRPDraw::colors();
    const auto now = LLFloaterAeloRPLabel::labelling();
    mRows = LLSD::emptyArray();
    std::vector<std::string> kinds;
    for (const auto& row : llsd::inArray(AurexaRPObjects::home()))
    {
        kinds.push_back(row["kind"].asString());
        if (mRows.size() < homeRows) mRows.append(row);
    }
    for (const auto& row : llsd::inArray(AurexaRPObjects::suggestions()))
    {
        if (mRows.size() >= homeRows) break;
        LLSD out;
        out["object"] = row["id"];
        out["name"] = "Unlabelled object";
        out["detail"] = std::string("Looks like a ") + row["title"].asString();
        out["unlabelled"] = true;
        mRows.append(out);
    }
    getChild<LLTextBox>("home_missing")->setText(AeloRPLabels::missing(kinds));

    AeloRPDraw::card(this, false, 14.f);
    LLFloater::draw();
    mRowRects.clear();
    const S32 width = getRect().getWidth();
    for (S32 i = 0; i < homeRows; ++i)
    {
        auto* edit = getChild<LLButton>("row_edit_" + std::to_string(i));
        const S32 top = edit->getRect().mTop + 7, bottom = top - 44;
        if (i >= mRows.size())
        {
            edit->setVisible(false);
            continue;
        }
        const auto& row = mRows[i];
        const bool unlabelled = row["unlabelled"].asBoolean();
        const bool current = now.notNull() && row["object"].asUUID() == now;
        mRowRects.emplace_back(16, top, width - 16, bottom);
        gl_rect_2d(16, top, width - 16, top - 1, c.text % .08f);
        const LLRect dot(16, top - 18, 24, top - 26);
        if (unlabelled) gl_rect_2d(dot, c.muted, false);
        else
        {
            const LLColor4 mark = current ? c.accent : c.bar;
            AurexaProfileDraw::rounded(dot, 4.f, mark, mark);
        }
        const S32 textRight = current ? width - 16 : edit->getRect().mLeft - 8;
        AeloRPDraw::text(row["name"].asString(), 34, top - 15, c.text, true, textRight - 34);
        AeloRPDraw::text(current ? row["detail"].asString() + " \xC2\xB7 labelling now" : row["detail"].asString(),
            34, top - 31, c.muted, false, textRight - 34);
        edit->setVisible(!current);
        edit->setToolTip(std::string(unlabelled ? "Say what this is" : "Change its label or name"));
        AeloRPDraw::outlined(this, edit, unlabelled ? "Label" : "Edit");
    }
    gl_rect_2d(16, getChild<LLTextBox>("home_missing")->getRect().mTop + 7, width - 16,
        getChild<LLTextBox>("home_missing")->getRect().mTop + 6, c.text % .08f);
    AeloRPDraw::outlined(this, getChild<LLButton>("home_suggest"), "Suggest labels for the whole room");
    // Share my home: a switch beside the heading.
    {
        const bool on = AurexaRPObjects::sharingHome();
        const auto& b = getChild<LLButton>("home_share")->getRect();
        const LLRect track(b.mRight - 40, b.getCenterY() + 11, b.mRight, b.getCenterY() - 11);
        AeloRPDraw::toggle(getChild<LLButton>("home_share"), track, on);
        AeloRPDraw::text("Share my home", track.mLeft - 8, b.getCenterY(), on ? c.text : c.muted, on, b.getWidth() - 50, 2);
        getChild<LLTextBox>("home_sub")->setText(on ? std::string("Shared: guests using Aelo can use your labelled things.")
                                                    : std::string("Click a row to find it. Labels are saved per home."));
    }
}
