/**
 * @file llaelophone.cpp
 * @brief The Aelo Phone: lock screen, home screen and its apps, Face Call
 * among them, painted here. The pages of Moments are in llaelophonemoments.inc.
 *
 * Every number below is a phone point, 390 x 844, measured from the top left
 * of the screen, the same numbers as design/aelo-phone/preview.html. The
 * canvas turns them into window units, so the phone keeps its layout at any
 * size. The body goes over the screen last and hides the screen's corners.
 *
 * SPDX-License-Identifier: LGPL-2.1-only
 */
#include "llviewerprecompiledheaders.h"
#include "llaelophone.h"

#include "llaeloavatarlive.h"
#include "llaeloavatarportrait.h"
#include "llaelofacecam.h"
#include "llaeloicons.h"
#include "llaelolinktext.h"
#include "llaelomoments.h"
#include "llaelomotion.h"
#include "llaelophonecall.h"
#include "llagent.h"
#include "llagentui.h"
#include "llaurexaprofiledraw.h"
#include "llaurexarlv.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llavataractions.h"
#include "llavatariconctrl.h"
#include "llavatarnamecache.h"
#include "llbuycurrencyhtml.h"
#include "llcallbacklist.h"
#include "llcallingcard.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloateraelovolumemixer.h"
#include "llfloateraurexarp.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llimview.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llparcel.h"
#include "llresmgr.h"
#include "llsdserialize.h"
#include "llslurl.h"
#include "llstatusbar.h"
#include "llstring.h"
#include "lluiimage.h"
#include "lluri.h"
#include "llviewercontrol.h"
#include "llviewermedia.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llvoicechannel.h"
#include "llvoiceclient.h"
#include "llwindow.h"
#include "llworld.h"
#include "llworldmap.h"

#include <algorithm>
#include <cmath>
#include <functional>
#include <map>
#include <vector>

namespace
{
constexpr F32 BodyW = 476.f, BodyH = 940.f, ScreenX = 43.f, ScreenY = 37.f, ScreenW = 390.f, ScreenH = 844.f;
// The screen's corners as the pages paint them. The hole in the body is a
// little rounder, so the body always covers the page's edge.
constexpr F32 Corner = 44.f;
constexpr F32 Scales[] = {.60f, .72f, .84f};

enum App
{
    Contacts, Messages, Camera, Music, Photos, Maps, Wallet, Shop,
    Outfits, Inventory, Weather, Events, Search, Together, Themes, Settings, Call, Moments, AppCount
};
const char* const AppNames[AppCount] = {"Contacts", "Messages", "Camera", "Music", "Photo Studio", "Maps", "Wallet", "Shop",
    "Outfits", "Inventory", "Weather", "Events", "Search", "Together", "Themes", "Settings", "Face Call", "Moments"};
// Search keeps its pill above the dock; Face Call takes its place in the grid.
// Music has its widget at the top of the home screen; Moments has its place in the dock.
constexpr S32 Grid[] = {Photos, Maps, Wallet, Shop, Outfits, Inventory, Weather, Events, Call, Together, Themes, Settings};
constexpr S32 Dock[] = {Contacts, Messages, Camera, Moments};
enum class Page { None, Thread, Card, Pick, Request,
    Compose, Landmarks, Moment, Person, Privacy, Close };   // from Compose on, the pages of Moments
// White pieces of the atlas for Face Call, coloured as they are drawn, in the
// order design/aelo-phone/bake/atlas.html lays them out.
enum class Sprite { Accept, End, Video, Mic, MicOff, Frame, Bubble };
// The same for Moments.
enum class Sign { Heart, HeartOn, Plus, Quote, More, Up, Tick };
// How words are lettered. A quote can be in any of these; the rest of the phone is plain or bold.
enum Lettering { Plain, Bold, Serif, Light, Script };

LLColor4 rgb(U32 hex, F32 alpha = 1.f)
{
    return LLColor4(F32((hex >> 16) & 255) / 255.f, F32((hex >> 8) & 255) / 255.f, F32(hex & 255) / 255.f, alpha);
}
const LLColor4 Ink = rgb(0xffffff), Muted = rgb(0xebebf5, .6f), Faint = rgb(0xebebf5, .3f), Accent = rgb(0x8f97ff),
    Green = rgb(0x34d27b), Tile = rgb(0x1c1c21), Black = rgb(0x000000), Red = rgb(0xff453a), Line = rgb(0xffffff, .1f);

F32 blend(F32 a, F32 b, F32 t) { return a + (b - a) * t; }
// A piece of the atlas, given in atlas pixels, as texture coordinates.
LLRectf atlasPart(F32 ax, F32 ay, F32 aw, F32 ah)
{
    return LLRectf(ax / 2048.f, 1.f - ay / 2048.f, (ax + aw) / 2048.f, 1.f - (ay + ah) / 2048.f);
}
F32 unit(F32 v) { return llclamp(v, 0.f, 1.f); }
F32 ease(F32 t) { t = unit(t); return t * t * (3.f - 2.f * t); }

// The art atlas, with its smaller copies, so the body stays smooth when the
// phone is drawn small.
struct Atlas
{
    enum class State { Cold, Requested, Missing } state = State::Cold;
    LLUIImagePtr image;
    LLTexture* get()
    {
        static const std::string path = "aurexa/phone/phone.png";
        if (state == State::Missing) return nullptr;
        if (state == State::Cold)
        {
            auto* texture = LLViewerTextureManager::getFetchedTextureFromFile(path, FTT_LOCAL_FILE, MIPMAP_YES, LLGLTexture::BOOST_UI);
            if (!texture) return nullptr;
            if (texture->getUrl().empty())
            {
                state = State::Missing;
                return nullptr;
            }
            texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
            state = State::Requested;
        }
        if (image.isNull()) image = LLUI::getUIImage(path);
        if (image.isNull() || image->getImage().isNull()) return nullptr;
        const auto* gl = image->getImage()->getGLTexture();
        return gl && gl->getHasGLTexture() ? image->getImage().get() : nullptr;
    }
};

// A few raster sizes cover every text size on the phone at every phone size,
// so nothing new is rasterised while a page grows or the phone is resized.
struct Face
{
    const LLFontGL* font;
    F32 scale;
};
Face face(F32 pixels, S32 type)
{
    struct Size { const char* name; F32 pixels; };
    static constexpr Size sizes[] = {{"AeloDrift16", 16.f}, {"AeloDrift20", 20.f}, {"AeloDrift24", 24.f},
        {"AeloDrift36", 36.f}, {"AeloDrift64", 64.f}, {"AeloDrift88", 88.f}};
    const Size* size = &sizes[0];
    const F32 dpi = llmax(LLFontGL::sHorizDPI, LLFontGL::sVertDPI);
    for (const auto& candidate : sizes)
    {
        if (candidate.pixels * dpi > 256.f * 96.f) break;
        size = &candidate;
        if (size->pixels >= pixels * 1.1f) break;
    }
    static const char* const families[] = {"SansSerif", "SansSerif", "AurexaCafe", "AeloLight", "AeloInk"};
    const U8 flags = U8(LLFontGL::FILTER_GLYPHS | (type == Bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    if (const auto* font = LLFontGL::getFont(LLFontDescriptor(families[llclamp(type, 0, 4)], size->name, flags))) return {font, pixels / size->pixels};
    const auto* base = type == Bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerifMedium();
    const F32 available = llmin(size->pixels, 64.f);
    return {LLFontGL::scaledWindowFont(base, available / 13.33f), pixels / available};
}

struct Hit
{
    LLRectf box;
    std::function<void()> run;
};

struct Canvas
{
    F32 s = 1.f, left = 0.f, top = 0.f;   // window units for one phone point, and the screen's top left
    F32 tx = 0.f, ty = 0.f, k = 1.f;      // where the page being painted sits on the screen, and how large
    F32 alpha = 1.f;
    LLTexture* atlas = nullptr;
    std::vector<Hit>* hits = nullptr;
    bool live = true;                     // off while a page is moving, so nothing under it is pressed

    F32 X(F32 x) const { return left + (tx + x * k) * s; }
    F32 Y(F32 y) const { return top - (ty + y * k) * s; }
    F32 L(F32 v) const { return v * k * s; }
    LLRect rect(F32 x, F32 y, F32 w, F32 h) const
    {
        return LLRect(ll_round(X(x)), ll_round(Y(y)), ll_round(X(x + w)), ll_round(Y(y + h)));
    }
    void box(F32 x, F32 y, F32 w, F32 h, F32 r, const LLColor4& upper, const LLColor4& lower) const
    {
        if (alpha <= .004f) return;
        LLRect area = rect(x, y, w, h);
        F32 fade = alpha;
        // A hairline thinner than one unit keeps one unit and fades instead.
        if (area.getHeight() < 1) { fade *= llclamp(L(h), .3f, 1.f); area.mBottom = area.mTop - 1; }
        if (area.getWidth() < 1) { fade *= llclamp(L(w), .3f, 1.f); area.mRight = area.mLeft + 1; }
        AurexaProfileDraw::rounded(area, L(r), upper % fade, lower % fade);
    }
    void box(F32 x, F32 y, F32 w, F32 h, F32 r, const LLColor4& fill) const { box(x, y, w, h, r, fill, fill); }
    void disc(F32 cx, F32 cy, F32 r, const LLColor4& upper, const LLColor4& lower) const { box(cx - r, cy - r, r * 2.f, r * 2.f, r, upper, lower); }
    void disc(F32 cx, F32 cy, F32 r, const LLColor4& fill) const { disc(cx, cy, r, fill, fill); }
    // A piece of the atlas, given in atlas pixels.
    void art(F32 ax, F32 ay, F32 aw, F32 ah, F32 x, F32 y, F32 w, F32 h, F32 fade = 1.f, F32 r = 0.f) const
    {
        if (!atlas || alpha * fade <= .004f) return;
        const LLColor4 tint(1.f, 1.f, 1.f, alpha * fade);
        AurexaProfileDraw::rounded(rect(x, y, w, h), L(r), tint, tint, atlas, atlasPart(ax, ay, aw, ah));
    }
    // The atlas downloads the first time a phone is opened. Until it is here (or
    // if it can't be fetched) its pieces are drawn plainly, so nothing is missing.
    void plainIcon(S32 app, F32 x, F32 y, F32 size, F32 fade) const
    {
        using AeloIcons::Icon;
        struct Look { U32 upper, lower; Icon icon; };
        static constexpr Look looks[] = {{0x6fe08a, 0x1f9a48, Icon::People}, {0xa9b0ff, 0x5a63d8, Icon::Chat}, {0x5c5f69, 0x23242a, Icon::Photo},
            {0xff8fb8, 0xd2336a, Icon::Music}, {0xffb36b, 0xd9602f, Icon::Image}, {0x62d8b4, 0x1f8a78, Icon::Pin}, {0x4a4c57, 0x15161a, Icon::Document},
            {0xffc060, 0xd9802a, Icon::Shop}, {0xc49bff, 0x7a4bd0, Icon::Outfit}, {0xc9a878, 0x80603a, Icon::Package}, {0x7cc4ff, 0x2f78cf, Icon::Weather},
            {0xf6f6f8, 0xc9cad2, Icon::None}, {0x7a80f5, 0x3a3fb0, Icon::Search}, {0xff8f9e, 0xc23a68, Icon::Cinema}, {0x4a4c57, 0x15161a, Icon::Palette},
            {0x9a9da8, 0x565963, Icon::Settings}, {0x6fe0a4, 0x1f9a60, Icon::Voice}, {0xb0a2ff, 0xd8649c, Icon::Star}};
        static_assert(sizeof(looks) / sizeof(looks[0]) == AppCount);
        if (app < 0 || app >= AppCount) return;
        const Look& look = looks[app];
        box(x, y, size, size, size * .235f, rgb(look.upper, fade), rgb(look.lower, fade));
        if (look.icon != Icon::None) glyph(look.icon, x + size * .5f, y + size * .5f, size * .5f, Ink % fade);
    }
    void appIcon(S32 app, F32 x, F32 y, F32 size, F32 fade = 1.f) const
    {
        if (!atlas) { plainIcon(app, x, y, size, fade); return; }
        // Two rows of eight; Face Call and Moments came later and sit where there was room.
        const bool late = app >= 16;
        art(late ? 1900.f : 960.f + F32(app % 8) * 136.f, late ? (app == Moments ? 868.f : 284.f) : F32(app / 8) * 136.f, 136.f, 136.f, x - size / 15.f,
            y - size / 15.f, size * 136.f / 120.f, size * 136.f / 120.f, fade);
    }
    // A Face Call button's glyph, size points square, in any colour.
    void sprite(Sprite which, F32 cx, F32 cy, F32 size, const LLColor4& color) const
    {
        if (!atlas)
        {
            using AeloIcons::Icon;
            static constexpr Icon plain[] = {Icon::Voice, Icon::Close, Icon::Cinema, Icon::Voice, Icon::Muted, Icon::Profile, Icon::Chat};
            glyph(plain[S32(which)], cx, cy, size * .8f, color);
            return;
        }
        if (!atlas || color.mV[3] * alpha <= .004f) return;
        const S32 at = S32(which);
        const LLColor4 tint = color % alpha;
        AurexaProfileDraw::rounded(rect(cx - size * .5f, cy - size * .5f, size, size), 0.f, tint, tint, atlas,
            atlasPart(1748.f + F32(at % 4) * 72.f, 728.f + F32(at / 4) * 72.f, 64.f, 64.f));
    }
    void sign(Sign which, F32 cx, F32 cy, F32 size, const LLColor4& color) const
    {
        if (!atlas)
        {
            using AeloIcons::Icon;
            const F32 bar = size * .13f, reach = size * .34f;
            if (which == Sign::Plus)
            {
                box(cx - reach, cy - bar * .5f, reach * 2.f, bar, bar * .5f, color);
                box(cx - bar * .5f, cy - reach, bar, reach * 2.f, bar * .5f, color);
            }
            else if (which == Sign::More)
                for (S32 i = -1; i <= 1; ++i) disc(cx + F32(i) * size * .28f, cy, size * .09f, color);
            else if (which == Sign::Tick) disc(cx, cy, size * .24f, color);
            else glyph(which == Sign::Up ? Icon::Upload : which == Sign::Quote ? Icon::Chat : Icon::Star, cx, cy, size * .8f, color);
            return;
        }
        if (!atlas || color.mV[3] * alpha <= .004f) return;
        const S32 at = S32(which);
        const LLColor4 tint = color % alpha;
        AurexaProfileDraw::rounded(rect(cx - size * .5f, cy - size * .5f, size, size), 0.f, tint, tint, atlas,
            atlasPart(1748.f + F32(at % 4) * 72.f, 1016.f + F32(at / 4) * 72.f, 64.f, 64.f));
    }
    // A soft round light, brightest in the middle.
    void light(F32 cx, F32 cy, F32 size, const LLColor4& color) const
    {
        if (!atlas || color.mV[3] * alpha <= .004f) return;
        const LLColor4 tint = color % alpha;
        AurexaProfileDraw::rounded(rect(cx - size * .5f, cy - size * .5f, size, size), 0.f, tint, tint, atlas,
            atlasPart(1748.f, 872.f, 128.f, 128.f));
    }
    // Paints the four corners outside a rounded box, so what was drawn square
    // inside it looks rounded.
    void corners(F32 x, F32 y, F32 w, F32 h, F32 r, const LLColor4& color) const
    {
        const LLRect area = rect(x, y, w, h);
        const F32 radius = llmin(L(r), F32(llmin(area.getWidth(), area.getHeight())) * .5f);
        if (radius < .5f || color.mV[3] * alpha <= .004f) return;
        constexpr S32 Steps = 8;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4fv((color % alpha).mV);
        gGL.begin(LLRender::TRIANGLES);
        for (S32 corner = 0; corner < 4; ++corner)
        {
            const F32 px = F32((corner & 1) ? area.mRight : area.mLeft), py = F32((corner & 2) ? area.mTop : area.mBottom);
            const F32 sx = (corner & 1) ? -1.f : 1.f, sy = (corner & 2) ? -1.f : 1.f;   // toward the middle
            const F32 cx = px + sx * radius, cy = py + sy * radius;
            for (S32 i = 0; i < Steps; ++i)
            {
                const F32 from = F_PI_BY_TWO * F32(i) / F32(Steps), to = F_PI_BY_TWO * F32(i + 1) / F32(Steps);
                gGL.vertex2f(px, py);
                gGL.vertex2f(cx - sx * radius * std::cos(from), cy - sy * radius * std::sin(from));
                gGL.vertex2f(cx - sx * radius * std::cos(to), cy - sy * radius * std::sin(to));
            }
        }
        gGL.end();
    }
    void shadow(F32 x, F32 y, F32 w, F32 h, F32 fade = 1.f) const
    {
        art(1760.f, 280.f, 128.f, 128.f, x - w * .342f, y - h * .342f + 8.f, w * 1.684f, h * 1.684f, fade);
    }
    // Width in phone points at full page size.
    F32 measure(const std::string& value, F32 px, S32 type = Plain) const
    {
        const Face font = face(px * s, type);
        return font.font->getWidthF32(utf8str_to_wstring(value).c_str()) * font.scale / s;
    }
    // y is the middle of the line. align: 0 left, 1 centre, 2 right.
    void text(const std::string& value, F32 x, F32 y, F32 px, const LLColor4& color, S32 type = Plain, S32 align = 0,
        F32 most = 0.f, bool lifted = false) const
    {
        const F32 pixels = px * k * s;
        if (value.empty() || pixels < 3.f || color.mV[3] * alpha <= .01f) return;
        const Face font = face(pixels, type);
        const AurexaProfileDraw::Placed place(X(x), Y(y), 0.f, font.scale, font.scale);
        font.font->render(utf8str_to_wstring(value), 0, 0.f, 0.f, color % alpha,
            align == 1 ? LLFontGL::HCENTER : align == 2 ? LLFontGL::RIGHT : LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL,
            lifted ? LLFontGL::DROP_SHADOW_SOFT : LLFontGL::NO_SHADOW, S32_MAX,
            most > 0.f ? llceil(most * k * s / font.scale) : S32_MAX, nullptr, most > 0.f);
    }
    // Lines no wider than most, broken at spaces where there are some. starts
    // is given where in the words each line begins.
    std::vector<std::string> wrap(const std::string& words, F32 px, F32 most, S32 type = Plain, std::vector<size_t>* starts = nullptr) const
    {
        std::vector<std::string> lines;
        const Face font = face(px * s, type);
        const F32 limit = most * s / font.scale;
        const LLWString wide = utf8str_to_wstring(words);
        LLWString line;
        size_t begins = 0;
        F32 used = 0.f;
        if (starts) starts->clear();
        const auto close = [&]
        {
            lines.push_back(wstring_to_utf8str(line));
            if (starts) starts->push_back(begins);
            line.clear();
            used = 0.f;
        };
        for (size_t i = 0; i < wide.size(); ++i)
        {
            const llwchar ch = wide[i];
            if (ch == llwchar('\n')) { close(); begins = i + 1; continue; }
            if (ch == llwchar('\r')) continue;
            const F32 w = font.font->getWidthF32(&ch, 0, 1);
            if (used + w > limit && !line.empty())
            {
                const auto space = line.find_last_of(llwchar(' '));
                if (space != LLWString::npos && ch != llwchar(' '))
                {
                    const LLWString rest = line.substr(space + 1);
                    line.erase(space);
                    close();
                    line = rest;
                    begins = i - rest.size();
                    used = font.font->getWidthF32(line.c_str());
                }
                else
                {
                    close();
                    begins = i;
                    if (ch == llwchar(' ')) { begins = i + 1; continue; }
                }
            }
            line += ch;
            used += w;
            if (lines.size() >= 40) break;
        }
        if (!line.empty() || lines.empty()) close();
        return lines;
    }
    void glyph(AeloIcons::Icon icon, F32 cx, F32 cy, F32 size, const LLColor4& color) const
    {
        if (color.mV[3] * alpha <= .01f) return;
        AeloRPDraw::icon(icon, rect(cx - size * .5f, cy - size * .5f, size, size), color % alpha);
    }
    // A person's picture, or a coloured letter for a group.
    void portrait(const LLUUID& avatar, const std::string& name, F32 cx, F32 cy, F32 r, F32 fade = 1.f) const
    {
        if (avatar.notNull())
        {
            AeloAvatarPortrait::draw(avatar, name, rect(cx - r, cy - r, r * 2.f, r * 2.f), alpha * fade);
            return;
        }
        static const U32 tints[][2] = {{0x7d86ff, 0x4a3fc0}, {0xff8fc0, 0xb8407e}, {0x5fe0b4, 0x1f8a78}, {0xffb36b, 0xc9632a},
            {0xc59cff, 0x6c3fd0}, {0x6fc6ff, 0x2a68c8}};
        const auto& tint = tints[(name.empty() ? 0 : U8(name[0]) + name.size()) % 6];
        const F32 keep = alpha * fade;
        AurexaProfileDraw::rounded(rect(cx - r, cy - r, r * 2.f, r * 2.f), L(r), rgb(tint[0]) % keep, rgb(tint[1]) % keep);
        const LLWString wide = utf8str_to_wstring(name);
        text(wide.empty() ? std::string("?") : wstring_to_utf8str(LLWString(1, LLStringOps::toUpper(wide[0]))), cx, cy, r * .86f,
            Ink % fade, true, 1);
    }
    void toggle(F32 x, F32 y, bool on) const
    {
        box(x, y, 50.f, 30.f, 15.f, on ? Green : rgb(0x39393f));
        disc(x + (on ? 35.f : 15.f), y + 15.f, 13.f, Ink);
    }
    void hit(F32 x, F32 y, F32 w, F32 h, std::function<void()> run) const
    {
        if (live && hits) hits->push_back({LLRectf(X(x), Y(y), X(x + w), Y(y + h)), std::move(run)});
    }
};

struct Fade
{
    Canvas& c;
    const F32 keep;
    Fade(Canvas& canvas, F32 by) : c(canvas), keep(canvas.alpha) { c.alpha *= by; }
    ~Fade() { c.alpha = keep; }
};
struct Shift
{
    Canvas& c;
    const F32 tx, ty, k;
    Shift(Canvas& canvas, F32 x, F32 y, F32 scale = 1.f) : c(canvas), tx(canvas.tx), ty(canvas.ty), k(canvas.k)
    {
        c.tx += x * c.k;
        c.ty += y * c.k;
        c.k *= scale;
    }
    ~Shift() { c.tx = tx; c.ty = ty; c.k = k; }
};

std::string slt(const char* pattern, S32 when = 0)
{
    LLSD values;
    values["datetime"] = when ? when : S32(time_corrected());
    std::string words(pattern);
    LLStringUtil::format(words, values);
    return words;
}
bool hidesNames() { return AurexaRLV::blocked("shownames") || AurexaRLV::blocked("recvim"); }
bool hidesPlace() { return AurexaRLV::blocked("showloc"); }
bool maySend() { return !AurexaRLV::blocked("sendim") && !AurexaRLV::blocked("startim"); }
std::string displayName(const LLUUID& id, const std::string& fallback)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : fallback;
}

// Who can take a Face Call. A Face Call is a Second Life voice call between
// two Aelo viewers that have it: each tells the Aelo server so while its voice
// is on (llaurexashop.cpp), and the phone asks the server about the person
// before it places a call or lets one ring. Nobody else gets a call from the
// phone, and their calls stay in the classic call windows.
namespace FaceCallReach
{
enum class Answer { Asking, Yes, No };
struct Known
{
    bool ready = false;
    F64 answered = -1.;  // when Aelo said, or -1
    F64 good = 0.;       // what it said holds until then
    F64 after = -1.;     // only an answer from after this counts
    F64 wanted = 0.;     // when the phone last needed to know
};
std::map<LLUUID, Known> known;
std::string account;     // the Aelo sign-in the answers belong to
std::string trouble;     // why Aelo could not answer, for the call screen
LLUUID going;            // a Face Call Aelo said yes to, placed on the next idle
U32 generation = 0;
bool asking = false;
F64 askAt = 0.;

void ask(F64 now)
{
    if (asking || now < askAt) return;
    LLSD avatars = LLSD::emptyArray();
    for (auto it = known.begin(); it != known.end();)
    {
        const Known& one = it->second;
        if (now - one.wanted > 300.)
        {
            it = known.erase(it);
            continue;
        }
        if (now - one.wanted < 5. && avatars.size() < 16 && (one.answered < 0. || one.answered <= one.after || now >= one.good))
            avatars.append(it->first);
        ++it;
    }
    if (!avatars.size()) return;
    asking = true;
    const U32 sent = generation;
    AurexaShopAPI::request(AurexaShopAPI::endpoint(), "/v1/face-call/reach", AurexaShopAccount::token(), LLSD().with("avatars", avatars),
        [sent, avatars](LLSD result)
        {
            if (sent != generation) return;
            asking = false;
            const F64 time = LLFrameTimer::getElapsedSeconds();
            const LLSD& answer = result; // reading must not add a key
            const bool fine = !answer.has("error") && answer["ready"].isArray();
            trouble = fine ? std::string() : answer["http_status"].asInteger() == 401 ? std::string("Sign in to Aelo to use Face Call")
                : std::string("Can't reach Aelo right now");
            // Without an answer nobody is called, and Aelo is asked again soon.
            if (!fine) askAt = time + 10.;
            std::vector<LLUUID> ready;
            if (fine)
                for (auto one = answer["ready"].beginArray(); one != answer["ready"].endArray(); ++one) ready.push_back(one->asUUID());
            for (auto one = avatars.beginArray(); one != avatars.endArray(); ++one)
            {
                Known& entry = known[one->asUUID()];
                entry.ready = std::find(ready.begin(), ready.end(), one->asUUID()) != ready.end();
                entry.answered = time;
                entry.good = time + (fine ? 30. : 10.);
            }
        });
}

bool signedIn() { return !AurexaShopAPI::endpoint().empty() && !AurexaShopAccount::token().empty(); }

// What Aelo last said about someone, asking again once that is old. With
// `fresh`, only an answer from after then counts.
Answer of(const LLUUID& avatar, F64 fresh = -1.)
{
    const std::string base = AurexaShopAPI::endpoint(), token = AurexaShopAccount::token();
    if (base + "\n" + token != account)
    {
        account = base + "\n" + token;
        known.clear();
        ++generation;
        asking = false;
        askAt = 0.;
        trouble.clear();
    }
    if (avatar.isNull() || avatar == gAgentID || base.empty() || token.empty()) return Answer::No;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    Known& entry = known[avatar];
    entry.wanted = now;
    entry.after = llmax(entry.after, fresh);
    ask(now);
    if (entry.answered < 0. || entry.answered <= fresh) return Answer::Asking;
    return entry.ready ? Answer::Yes : Answer::No;
}
}
}

struct LLFloaterAeloPhone::Impl
{
    struct Chat
    {
        LLUUID id, other;
        std::string name, last;
        S32 unread = 0;
        bool group = false;
        F64 stamp = 0.;
    };
    struct Friend
    {
        LLUUID id;
        std::string name;
        bool online = false;
        std::string find;                // the name and the account name, in small letters, for the search
    };
    struct Bubble
    {
        bool mine = false;
        std::string from;
        std::vector<std::string> lines;
        F32 w = 0.f, h = 0.f;
        S32 ask = 0;                     // a payment request for this many L$, drawn as a card
        LLUUID asker;
    };
    struct Seen
    {
        size_t count = 0;
        F64 stamp = 0.;
    };
    struct Spot
    {
        F32 x = 165.f, y = 392.f, w = 60.f, h = 60.f;
    };

    LLFloaterAeloPhone* self = nullptr;
    LLLineEditor* say = nullptr;
    Atlas atlas;
    Canvas c;
    std::vector<Hit> hits;

    // What is showing.
    bool locked = true;
    S32 app = -1, shown = -1, pressed = -1;
    Spot from;
    Page pushed = Page::None, page = Page::None;
    AeloMotion::Spring lock{1.f}, open, push, banner, island{122.f}, hover;
    LLUUID chat, person, bannerChat;
    bool onlineOnly = true;
    F32 messagesScroll = 0.f, contactsScroll = 0.f, threadScroll = 0.f;
    F32* wheel = nullptr;
    F32 wheelSign = 1.f;
    F32* ringsWheel = nullptr;           // the row of stories, moved by the wheel while the pointer is on it
    F32 ringsTop = 0.f, ringsEnd = 0.f, feedTall = 0.f, momentTall = 0.f;
    F32 spin = 0.f;
    F64 bannerUntil = 0., toastUntil = 0., pressedUntil = 0.;
    std::string toast;

    // The one field that takes typing holds a message in a conversation, a
    // search of a list, or the words of a moment. Each keeps its own words
    // while another is on.
    enum class Field { None, Message, Search, Words };
    struct Typing
    {
        std::string* words = nullptr;    // where they are kept
        std::string label;
        F32 x = 0.f, y = 0.f, w = 0.f;   // y is the middle of the line
        S32 most = 200;
        bool card = false;               // the page shows the words itself: the field stays out of sight
        std::function<void()> enter;
    };
    Typing type, typed;                  // what this frame's page asks for, and what the field holds
    Field fieldFor = Field::None;
    std::string draft, sought, query;    // query is what the lists are searched for, in small letters
    F32 searchAt = -1.f;                 // the top of the search box painted this frame, or below zero

    // Picking a friend: for a Face Call, or to ask for L$.
    enum class Pick { Call, Request };
    Pick picking = Pick::Call;
    // A payment request being written: who is asked, for how much, and the page it was opened from.
    LLUUID askFrom;
    std::string askName;
    S32 asking = 0;
    Page returnTo = Page::None;

    // What the viewer knows, read a few times a second.
    std::vector<Chat> chats;
    std::vector<Friend> friends;
    std::map<LLUUID, Seen> seen;
    bool primed = false;
    F64 nextRefresh = 0., nextFriends = 0.;
    std::string clock, date, weekday, day, region, parcel, coords, station, me;
    S32 people = 0, balance = 0, unread = 0;
    bool playing = false, hasMusic = false;
    LLPointer<LLViewerFetchedTexture> tile;
    LLVector2 here;

    // The open conversation, laid out once for each new message.
    std::vector<Bubble> bubbles;
    LLUUID bubblesFor;
    size_t bubblesCount = 0;
    F32 bubblesScale = 0.f;
    bool bubblesGroup = false;

    // Face Call: a Second Life voice call, one to one, with faces, between two
    // Aelo viewers that have it (FaceCallReach). Each sees the other's camera:
    // their face and the world behind them (AeloFaceCam).
    enum class Stage { None, Incoming, Outgoing, Live, Ended };
    enum class Outcome { Ended, NoAnswer, Missed, Declined };
    struct FaceCall
    {
        Stage stage = Stage::None;
        LLUUID session, other;
        std::string name, outcome;
        LLHandle<LLFloater> window;          // the classic call window, out of sight while the phone answers
        LLPointer<LLViewerFetchedTexture> picture;
        F64 since = 0., live = 0., ended = 0., heard = 0., nextRing = 0., camera = 0.;
        F64 seenLive = 0.;                   // when they were first drawn live, or 0
        bool out = false, joined = false, answered = false, shown = true, swapped = false;
        bool rear = false;                   // your camera is flipped: it looks the way you do
        bool checking = false;               // Aelo is asked before the Second Life call goes out
        S32 framing = 0;                     // faces, half of each of you, all of you
        F32 them = 0.f, you = 0.f;           // how loudly each of you talks, smoothed
    };
    struct Recent
    {
        LLUUID other;
        std::string name, when;
        S32 seconds = 0, stamp = 0;
        bool out = false, missed = false, declined = false;
    };
    FaceCall call;
    std::vector<Recent> recents;
    bool recentsRead = false;
    F64 nextWhen = 0.;
    LLUUID dropped;                          // a call just ended, while its channel closes
    AeloMotion::Spring callUp, swap;
    F32 callsScroll = 0.f, pickScroll = 0.f;

    // The pointer.
    bool down = false, dragging = false, sliding = false;
    S32 downX = 0, downY = 0, lastX = 0, lastY = 0;
    LLRectf slider;

    static bool inside(S32 which)
    {
        return which == Contacts || which == Messages || which == Music || which == Maps || which == Wallet || which == Settings ||
            which == Call || which == Moments;
    }
    static Spot homeSpot(S32 which)
    {
        for (S32 i = 0; i < 4; ++i)
            if (Dock[i] == which) return {33.f + F32(i) * 88.f, 756.f, 60.f, 60.f};
        for (S32 i = 0; i < 12; ++i)
            if (Grid[i] == which) return {27.f + F32(i % 4) * 92.f, 250.f + F32(i / 4) * 98.f, 60.f, 60.f};
        return {};
    }
    void tap() const
    {
        static LLCachedControl<bool> sounds(gSavedSettings, "AeloPhoneSounds", true);
        if (sounds()) make_ui_sound("UISndClick");
    }
    void note(const std::string& words)
    {
        toast = words;
        toastUntil = LLFrameTimer::getElapsedSeconds() + 2.2;
    }

    // ------------------------------------------------------------ what the viewer knows
    void refresh(F64 now)
    {
        nextRefresh = now + .35;
        clock = slt("[hour12, datetime, slt]:[min, datetime, slt]");
        if (clock.size() > 1 && clock[0] == '0') clock.erase(0, 1);
        date = slt("[weekday, datetime, slt] [day, datetime, slt] [month, datetime, slt]");
        weekday = slt("[weekday, datetime, slt]").substr(0, 3);
        LLStringUtil::toUpper(weekday);
        day = slt("[day, datetime, slt]");
        if (day.size() > 1 && day[0] == '0') day.erase(0, 1);

        const bool privatePlace = hidesPlace();
        auto* place = gAgent.getRegion();
        region = privatePlace ? "Hidden" : place ? place->getName() : "Between places";
        const auto* land = LLViewerParcelMgr::getInstance()->getAgentParcel();
        parcel = privatePlace || !land ? std::string() : land->getName();
        const LLVector3 at = gAgent.getPositionAgent();
        coords = privatePlace ? std::string() : llformat("%d, %d, %d", ll_round(at.mV[VX]), ll_round(at.mV[VY]), ll_round(at.mV[VZ]));
        here.set(unit(at.mV[VX] / 256.f), unit(at.mV[VY] / 256.f));
        tile = nullptr;
        if (place && !privatePlace)
        {
            U32 gx = 0, gy = 0;
            from_region_handle(place->getHandle(), &gx, &gy);
            tile = LLWorldMap::getInstance()->getObjectsTile(gx / REGION_WIDTH_UNITS, gy / REGION_WIDTH_UNITS, 1);
        }
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 96.f);
        people = S32(ids.size());
        balance = gStatusBar ? gStatusBar->getBalance() : 0;
        me = displayName(gAgentID, std::string());
        if (me.empty()) LLAgentUI::buildFullname(me);

        const std::string stream = LLViewerMedia::getInstance()->getParcelAudioURL();
        hasMusic = !stream.empty();
        playing = hasMusic && LLFloaterAeloVolumeMixer::musicPlaying();
        station = LLURI(stream).hostName();
        if (station.empty()) station = hasMusic ? "Parcel radio" : "No music on this land";

        // A long friends list is read less often than the rest.
        if (now >= nextFriends)
        {
            nextFriends = now + 2.;
            friends.clear();
            LLAvatarTracker::buddy_map_t buddies;
            LLAvatarTracker::instance().copyBuddyList(buddies);
            for (const auto& [id, relationship] : buddies)
            {
                LLAvatarName known;
                const bool cached = LLAvatarNameCache::get(id, &known);
                Friend entry{id, cached ? known.getDisplayName() : std::string("Loading..."), relationship && relationship->isOnline()};
                if (cached) entry.find = entry.name + " " + known.getUserName();
                LLStringUtil::toLower(entry.find);
                friends.push_back(std::move(entry));
            }
            std::sort(friends.begin(), friends.end(), [](const Friend& a, const Friend& b)
            {
                return a.online != b.online ? a.online : LLStringUtil::compareInsensitive(a.name, b.name) < 0;
            });
        }

        chats.clear();
        unread = 0;
        static LLCachedControl<bool> banners(gSavedSettings, "AeloPhoneBanners", true);
        for (const auto& [id, session] : LLIMModel::getInstance()->mId2SessionMap)
        {
            if (!session) continue;
            Chat entry;
            entry.id = id;
            entry.group = !session->isP2PSessionType();
            entry.other = entry.group ? LLUUID::null : session->mOtherParticipantID;
            entry.name = entry.group ? session->mName : displayName(session->mOtherParticipantID, session->mName);
            entry.unread = session->mNumUnread;
            bool mine = true;
            if (!session->mMsgs.empty())
            {
                const LLSD& newest = session->mMsgs.front();
                entry.last = AeloLinkText::readable(newest["message"].asString());
                mine = newest["from_id"].asUUID() == gAgentID;
            }
            auto& known = seen[id];
            const size_t count = session->mMsgs.size();
            if (count != known.count || known.stamp == 0.)
            {
                const bool reading = shown == Messages && page == Page::Thread && chat == id;
                if (primed && count > known.count && !mine && !reading && banners() && !hidesNames())
                {
                    bannerChat = id;
                    bannerUntil = now + 4.5;
                }
                known.count = count;
                known.stamp = now;
            }
            entry.stamp = known.stamp;
            unread += entry.unread;
            chats.push_back(std::move(entry));
        }
        std::sort(chats.begin(), chats.end(), [](const Chat& a, const Chat& b)
        {
            if (a.stamp != b.stamp) return a.stamp > b.stamp;
            if (a.unread != b.unread) return a.unread > b.unread;
            return LLStringUtil::compareInsensitive(a.name, b.name) < 0;
        });
        primed = true;
        if (recentsRead && now >= nextWhen)
        {
            nextWhen = now + 60.;
            for (auto& entry : recents) entry.when = whenText(entry.stamp);
        }
        // A conversation open on the phone is read.
        if (shown == Messages && page == Page::Thread && push.value > .9f && !locked)
            if (const auto* session = LLIMModel::getInstance()->findIMSession(chat); session && session->mNumUnread > 0)
                LLIMModel::getInstance()->sendNoUnreadMessages(chat);
    }
    const Chat* findChat(const LLUUID& id) const
    {
        for (const auto& entry : chats)
            if (entry.id == id) return &entry;
        return nullptr;
    }
    const Friend* findFriend(const LLUUID& id) const
    {
        for (const auto& entry : friends)
            if (entry.id == id) return &entry;
        return nullptr;
    }

    // ------------------------------------------------------------ moving between screens
    void openApp(S32 which, const Spot* spot)
    {
        tap();
        if (!inside(which))
        {
            pressed = which;
            pressedUntil = LLFrameTimer::getElapsedSeconds() + .16;
            launch(which);
            return;
        }
        app = shown = which;
        from = spot ? *spot : Spot{};
        pushed = page = returnTo = Page::None;
        leaveMoments();
        if (which == Moments) AeloMoments::refresh();
        sought.clear();
        push.snap(0.f);
        nextRefresh = 0.;
    }
    void launch(S32 which)
    {
        static const std::map<S32, const char*> windows = {{Camera, "aelo_photo_studio"}, {Photos, "aelo_photo_studio"}, {Shop, "aurexa_shop"},
            {Outfits, "aelo_outfits"}, {Inventory, "inventory"}, {Weather, "aelo_weather"}, {Search, "aelo_search_everything"},
            {Together, "aelo_together"}, {Themes, "aurexa_theme"}};
        if (which == Events) LLFloaterReg::showInstance("search", LLSD().with("category", "events"), true);
        else if (const auto found = windows.find(which); found != windows.end()) LLFloaterReg::showInstance(found->second, LLSD(), true);
    }
    void openThread(const LLUUID& id)
    {
        locked = false;
        if (call.stage != Stage::Incoming) call.shown = false;
        if (shown != Messages) openApp(Messages, nullptr);
        chat = id;
        pushed = Page::Thread;
        threadScroll = 0.f;
        nextRefresh = 0.;
    }
    void messageTo(const LLUUID& id, const std::string& name)
    {
        if (!gIMMgr || !maySend()) { note("Messages are restricted right now"); return; }
        const LLUUID session = gIMMgr->addSession(name, IM_NOTHING_SPECIAL, id);
        if (session.isNull()) return;
        leaveMoments();
        app = shown = Messages;
        chat = session;
        pushed = page = Page::Thread;
        threadScroll = 0.f;
        nextRefresh = 0.;
    }
    void back()
    {
        tap();
        if (shown == Moments && momentsBack()) return;
        // A request goes back to the page it was opened from.
        if (pushed == Page::Request && returnTo != Page::None) pushed = returnTo;
        else if (pushed != Page::None) pushed = Page::None;
        else app = -1;
        returnTo = Page::None;
    }
    void pick(Pick what)
    {
        picking = what;
        pushed = Page::Pick;
        pickScroll = 0.f;
        sought.clear();
    }
    void send()
    {
        if (say && fieldFor == Field::Words)
        {
            const auto enter = typed.enter;
            if (typed.words) *typed.words = say->getText();
            if (enter) enter();
            return;
        }
        // Enter in the search box sends nothing.
        if (!say || fieldFor != Field::Message) return;
        std::string words = say->getText();
        LLStringUtil::trim(words);
        if (words.empty()) return;
        if (!maySend()) { note("Messages are restricted right now"); return; }
        const auto* session = LLIMModel::getInstance()->findIMSession(chat);
        if (!session || !session->mSessionInitialized) { note("This conversation is still opening"); return; }
        LLIMModel::sendMessage(utf8str_truncate(words, MAX_MSG_BUF_SIZE - 1), session->mSessionID, session->mOtherParticipantID, session->mType);
        say->clear();
        say->setFocus(true);
        threadScroll = 0.f;
        nextRefresh = 0.;
    }
    void shareSpot(const LLUUID& id, const std::string& name)
    {
        if (!gIMMgr || !maySend() || hidesPlace()) { note("Sharing is restricted right now"); return; }
        LLSLURL link;
        LLAgentUI::buildSLURL(link);
        const LLUUID session = gIMMgr->addSession(name, IM_NOTHING_SPECIAL, id);
        if (session.isNull()) return;
        LLIMModel::sendMessage(link.getSLURLString(), session, id, IM_NOTHING_SPECIAL);
        note("Sent where you are");
    }
    void toggleMusic()
    {
        if (!hasMusic) { note("No music on this land"); return; }
        if (playing) LLFloaterAeloVolumeMixer::stopMusic();
        else LLFloaterAeloVolumeMixer::playMusic();
        playing = !playing;
        nextRefresh = LLFrameTimer::getElapsedSeconds() + 1.;
    }

    // ------------------------------------------------------------ the pieces every screen shares
    void wallpaper(F32 zoom, F32 dim)
    {
        static LLCachedControl<S32> chosen(gSavedSettings, "AeloPhoneWallpaper", 0);
        const S32 which = llclamp(S32(chosen()), 0, 3);
        const F32 w = ScreenW / zoom, h = ScreenH / zoom;
        if (!c.atlas)
        {
            static constexpr U32 plain[][2] = {{0x6a5fe0, 0x25134f}, {0xf08a5c, 0x43203f}, {0x17a398, 0x10305f}, {0x5a5d68, 0x17181c}};
            c.box(0.f, 0.f, ScreenW, ScreenH, Corner, rgb(plain[which][0]), rgb(plain[which][1]));
        }
        c.art(960.f + F32(which % 2) * 390.f + (390.f - w) * .5f, 280.f + F32(which / 2) * 844.f + (844.f - h) * .5f, w, h,
            0.f, 0.f, ScreenW, ScreenH, 1.f, Corner);
        if (dim > 0.f) c.box(0.f, 0.f, ScreenW, ScreenH, Corner, Black % dim);
    }
    void statusBar(F32 timeAlpha)
    {
        if (timeAlpha > 0.f) c.text(clock, 62.f, 29.f, 16.f, Ink % timeAlpha, true, 1);
        const bool connected = gAgent.getRegion() != nullptr;
        for (S32 i = 0; i < 4; ++i)
            c.box(294.f + F32(i) * 5.2f, 35.f - (5.f + F32(i) * 2.2f), 3.2f, 5.f + F32(i) * 2.2f, 1.f, connected ? Ink : Faint);
        c.box(322.f, 23.f, 26.f, 12.5f, 4.f, Ink % .4f);
        c.box(323.2f, 24.2f, 23.6f, 10.1f, 3.f, rgb(0x0b0b0f));
        c.box(324.6f, 25.6f, 20.8f, 7.3f, 1.8f, Ink);
        c.box(349.2f, 27.f, 1.6f, 4.5f, .8f, Ink % .45f);
    }
    // The pill at the top. It widens while music plays and opens into a
    // banner when a message arrives.
    void pill(F64 now)
    {
        const F32 b = ease(banner.value);
        const Chat* news = b > .02f ? findChat(bannerChat) : nullptr;
        const F32 w = blend(island.value, 366.f, news ? b : 0.f), h = blend(35.f, 74.f, news ? b : 0.f), x = 195.f - w * .5f;
        const F32 grown = news ? b : 0.f;
        if (grown > .02f) c.shadow(x, 11.f, w, h, grown * .9f);
        c.box(x, 11.f, w, h, blend(17.5f, 28.f, grown), Black);
        if (grown < .5f)
        {
            const Fade fade(c, 1.f - grown * 2.f);
            c.disc(195.f + 61.f - 18.f, 28.5f, 5.2f, rgb(0x10121f));
            c.disc(195.f + 61.f - 19.5f, 27.f, 1.4f, rgb(0x788cff, .5f));
            if (island.value > 130.f && inPill())
            {
                // A call goes on while you do other things: tap to see it again.
                const Fade grow(c, unit((island.value - 130.f) / 40.f));
                c.disc(x + 21.f, 28.5f, 10.f, Green);
                c.sprite(Sprite::Accept, x + 21.f, 28.5f, 15.f, Ink);
                c.text(call.live > 0. ? duration(now - call.live) : std::string("Calling"), x + 38.f, 28.5f, 13.5f, Green, true);
                const F32 level = llmax(call.them, call.you);
                for (S32 i = 0; i < 4; ++i)
                {
                    const F32 tall = AeloMotion::reduced() ? 6.f
                        : 3.f + 10.f * level * std::abs(std::sin(F32(now) * (4.f + F32(i) * 1.3f) + F32(i) * 1.7f));
                    c.box(x + w - 30.f + F32(i) * 4.6f, 28.5f - tall * .5f, 2.6f, tall, 1.3f, Green);
                }
                c.hit(x, 11.f, w, 35.f, [this] { tap(); call.shown = true; });
            }
            else if (island.value > 130.f)
            {
                const Fade grow(c, unit((island.value - 130.f) / 40.f));
                c.art(1760.f, 440.f, 280.f, 280.f, x + 9.f, 18.5f, 20.f, 20.f);
                for (S32 i = 0; i < 4; ++i)
                {
                    const F32 tall = AeloMotion::reduced() ? 8.f
                        : 4.f + 9.f * std::abs(std::sin(F32(now) * (3.1f + F32(i) * .9f) + F32(i) * 1.7f));
                    c.box(x + w - 30.f + F32(i) * 4.6f, 28.5f - tall * .5f, 2.6f, tall, 1.3f, Accent);
                }
            }
        }
        if (news && grown > .5f)
        {
            const Fade fade(c, (grown - .5f) * 2.f);
            c.portrait(news->other, news->name, x + 37.f, 11.f + h * .5f, 22.f);
            c.text(news->name, x + 70.f, 11.f + h * .5f - 11.f, 15.f, Ink, true, 0, 220.f);
            c.text(news->last, x + 70.f, 11.f + h * .5f + 11.f, 14.f, Muted, false, 0, 270.f);
            c.text("now", x + w - 18.f, 11.f + h * .5f - 11.f, 13.f, Faint, false, 2);
            const LLUUID id = news->id;
            c.hit(x, 11.f, w, h, [this, id] { bannerUntil = 0.; openThread(id); });
        }
    }
    void indicator(F32 fade) { c.box(128.f, 830.f, 134.f, 5.f, 2.5f, Ink % (.85f * fade)); }

    // ------------------------------------------------------------ lock screen
    void lockScreen(F32 show, F64 now)
    {
        if (show <= .01f) return;
        const Fade fade(c, show);
        const F32 lift = -(1.f - show) * 70.f;
        c.text(date, 195.f, 106.f + lift, 20.f, Ink % .92f, true, 1, 340.f);
        c.text(clock, 195.f, 174.f + lift, 98.f, Ink, true, 1);
        c.text(region + " \xC2\xB7 SLT", 195.f, 236.f + lift, 15.f, Ink % .7f, false, 1, 330.f);
        if (!hidesNames())
        {
            std::vector<const Chat*> waiting;
            for (const auto& entry : chats)
                if (entry.unread > 0 && waiting.size() < 3) waiting.push_back(&entry);
            for (size_t i = 0; i < waiting.size(); ++i)
            {
                const Chat& entry = *waiting[i];
                const F32 y = 650.f - 74.f - F32(waiting.size() - 1 - i) * 82.f + lift * .5f;
                c.shadow(16.f, y, 358.f, 74.f, .5f);
                c.box(16.f, y, 358.f, 74.f, 24.f, rgb(0x3a3a48, .72f), rgb(0x282834, .78f));
                c.appIcon(Messages, 28.f, y + 17.f, 40.f);
                c.text(entry.name, 80.f, y + 25.f, 15.f, Ink, true, 0, 210.f);
                c.text(entry.last, 80.f, y + 49.f, 14.f, Ink % .8f, false, 0, 270.f);
                c.text(entry.unread > 1 ? llformat("%d new", entry.unread) : std::string("new"), 360.f, y + 25.f, 13.f, Ink % .5f, false, 2);
                const LLUUID id = entry.id;
                c.hit(16.f, y, 358.f, 74.f, [this, id] { tap(); openThread(id); });
            }
        }
        c.disc(50.f, 768.f, 25.f, rgb(0x2c2c3a, .72f));
        c.glyph(AeloIcons::Icon::Photo, 50.f, 768.f, 23.f, Ink);
        c.disc(340.f, 768.f, 25.f, rgb(0x2c2c3a, .72f));
        c.glyph(AeloIcons::Icon::Music, 340.f, 768.f, 23.f, Ink);
        c.hit(25.f, 743.f, 50.f, 50.f, [this] { tap(); launch(Camera); });
        c.hit(315.f, 743.f, 50.f, 50.f, [this] { locked = false; openApp(Music, nullptr); });
        const F32 breath = AeloMotion::reduced() ? .55f : .45f + .2f * std::sin(F32(now) * 2.2f);
        c.text("Click to open", 195.f, 808.f, 13.f, Ink % breath, false, 1);
    }

    // ------------------------------------------------------------ home screen
    // spread moves everything out from the middle while the phone is locked
    // and draws it in a little as an app opens.
    void homeScreen(F32 show, F32 spread, F64 now)
    {
        if (show <= .01f) return;
        const Fade fade(c, show);
        const auto px = [spread](F32 x) { return 195.f + (x - 195.f) * spread; };
        const auto py = [spread](F32 y) { return 422.f + (y - 422.f) * spread; };
        const F32 z = spread;

        // Where you are.
        c.shadow(px(16.f), py(62.f), 171.f * z, 160.f * z, .55f);
        c.box(px(16.f), py(62.f), 171.f * z, 160.f * z, 28.f * z, rgb(0x5b63f0), rgb(0xb06bd6));
        c.glyph(AeloIcons::Icon::Pin, px(38.f), py(88.f), 17.f * z, Ink);
        c.text(region, px(51.f), py(88.f), 15.f * z, Ink, true, 0, 118.f * z);
        c.text(clock, px(30.f), py(140.f), 46.f * z, Ink, true);
        c.text("SLT", px(30.f) + c.measure(clock, 46.f * z, true) + 6.f * z, py(150.f), 14.f * z, Ink % .75f, true);
        c.text(hidesPlace() ? std::string("Second Life time") : llformat("%d %s nearby", people, people == 1 ? "person" : "people"),
            px(30.f), py(196.f), 13.f * z, Ink % .85f, false, 0, 140.f * z);
        {
            const Spot spot{16.f, 62.f, 171.f, 160.f};
            c.hit(16.f, 62.f, 171.f, 160.f, [this, spot] { openApp(Maps, &spot); });
        }

        // Music.
        c.shadow(px(203.f), py(62.f), 171.f * z, 160.f * z, .55f);
        c.box(px(203.f), py(62.f), 171.f * z, 160.f * z, 28.f * z, rgb(0x26262e), rgb(0x131318));
        {
            const AurexaProfileDraw::Placed turn(c.X(px(251.f)), c.Y(py(110.f)), -spin, 1.f, 1.f, c.X(px(251.f)), c.Y(py(110.f)));
            c.art(1760.f, 440.f, 280.f, 280.f, px(219.f), py(78.f), 64.f * z, 64.f * z);
        }
        c.disc(px(346.f), py(98.f), 18.f * z, Ink % .14f);
        c.glyph(playing ? AeloIcons::Icon::Pause : AeloIcons::Icon::Play, px(346.f), py(98.f), 17.f * z, Ink);
        c.text(playing ? station : hasMusic ? std::string("Music is off") : std::string("No music here"), px(219.f), py(172.f), 14.f * z,
            Ink, true, 0, 140.f * z);
        c.text(playing ? "Playing on this land" : hasMusic ? "Press play" : "This land is quiet", px(219.f), py(194.f), 12.5f * z, Muted,
            false, 0, 140.f * z);
        {
            const Spot spot{203.f, 62.f, 171.f, 160.f};
            c.hit(203.f, 62.f, 171.f, 160.f, [this, spot] { openApp(Music, &spot); });
            c.hit(326.f, 78.f, 40.f, 40.f, [this] { tap(); toggleMusic(); });
        }

        // The apps.
        for (const S32 which : Grid)
        {
            const Spot spot = homeSpot(which);
            const F32 size = spot.w * z * (pressed == which ? .93f : 1.f);
            c.appIcon(which, px(spot.x + 30.f) - size * .5f, py(spot.y + 30.f) - size * .5f, size);
            if (which == Events)
            {
                c.text(weekday, px(spot.x + 30.f), py(spot.y + 10.5f), 9.5f * z, Ink, true, 1);
                c.text(day, px(spot.x + 30.f), py(spot.y + 38.f), 28.f * z, rgb(0x1b1b20), false, 1);
            }
            c.text(AppNames[which], px(spot.x + 30.f), py(spot.y + 73.f), 12.f * z, Ink, false, 1, 88.f * z, true);
            c.hit(spot.x - 6.f, spot.y - 6.f, 72.f, 90.f, [this, which, spot] { openApp(which, &spot); });
        }

        // Friends who are online.
        c.shadow(px(16.f), py(548.f), 358.f * z, 102.f * z, .5f);
        c.box(px(16.f), py(548.f), 358.f * z, 102.f * z, 28.f * z, rgb(0x282834, .62f), rgb(0x1c1c26, .7f));
        c.text("ONLINE NOW", px(34.f), py(568.f), 11.5f * z, Ink % .6f, true);
        S32 placed = 0;
        if (!hidesNames())
            for (const auto& entry : friends)
            {
                if (!entry.online || placed >= 5) break;
                const F32 cx = 56.f + F32(placed++) * 69.5f;
                c.portrait(entry.id, entry.name, px(cx), py(604.f), 21.f * z);
                c.disc(px(cx + 15.f), py(619.f), 6.5f * z, rgb(0x22222c));
                c.disc(px(cx + 15.f), py(619.f), 4.6f * z, Green);
                c.text(entry.name.substr(0, entry.name.find(' ')), px(cx), py(636.f), 11.f * z, Ink % .85f, false, 1, 62.f * z);
                const LLUUID id = entry.id;
                const Spot spot{cx - 21.f, 583.f, 42.f, 42.f};
                c.hit(cx - 28.f, 582.f, 56.f, 64.f, [this, id, spot]
                {
                    openApp(Contacts, &spot);
                    person = id;
                    pushed = Page::Card;
                });
            }
        if (!placed) c.text(hidesNames() ? "Hidden right now" : "No friends online right now", px(195.f), py(608.f), 14.f * z, Muted, false, 1);

        // Search, then the dock.
        c.box(px(151.f), py(696.f), 88.f * z, 30.f * z, 15.f * z, Ink % .2f);
        c.glyph(AeloIcons::Icon::Search, px(170.f), py(711.f), 15.f * z, Ink);
        c.text("Search", px(182.f), py(711.f), 13.f * z, Ink);
        c.hit(151.f, 696.f, 88.f, 30.f, [this] { tap(); launch(Search); });
        c.box(px(12.f), py(742.f), 366.f * z, 90.f * z, 36.f * z, Ink % .2f, Ink % .13f);
        for (const S32 which : Dock)
        {
            const Spot spot = homeSpot(which);
            const F32 size = spot.w * z * (pressed == which ? .93f : 1.f);
            c.appIcon(which, px(spot.x + 30.f) - size * .5f, py(spot.y + 28.f) - size * .5f, size);
            if (which == Messages && unread > 0 && !hidesNames())
            {
                c.disc(px(spot.x + 56.f), py(spot.y + 2.f), 11.f * z, Red);
                c.text(unread > 99 ? std::string("99+") : llformat("%d", unread), px(spot.x + 56.f), py(spot.y + 2.f), (unread > 99 ? 10.f : 13.f) * z,
                    Ink, true, 1);
            }
            if (which == Moments && AeloMoments::store().unread > 0 && !hidesNames())
            {
                c.disc(px(spot.x + 56.f), py(spot.y + 2.f), 11.f * z, Red);
                c.text(llformat("%d", llmin(99, AeloMoments::store().unread)), px(spot.x + 56.f), py(spot.y + 2.f), 13.f * z, Ink, true, 1);
            }
            const Spot start{spot.x, spot.y - 2.f, 60.f, 60.f};
            c.hit(spot.x - 6.f, spot.y - 8.f, 72.f, 76.f, [this, which, start] { openApp(which, &start); });
        }
    }

    // ------------------------------------------------------------ apps
    void title(const std::string& words) { c.text(words, 20.f, 104.f, 34.f, Ink, true); }
    void backBar(const std::string& label)
    {
        c.glyph(AeloIcons::Icon::Back, 24.f, 68.f, 24.f, Accent);
        c.text(label, 38.f, 68.f, 17.f, Accent);
        c.hit(6.f, 48.f, 44.f + c.measure(label, 17.f), 40.f, [this] { back(); });
    }
    // Clamps a list's scroll and returns where its first row starts.
    F32 scrolled(F32& offset, F32 top, F32 bottom, F32 content, F32 sign = 1.f)
    {
        offset = llclamp(offset, 0.f, llmax(0.f, content - (bottom - top)));
        wheel = &offset;
        wheelSign = sign;
        return top - offset;
    }
    void quiet(const std::string& words, const std::string& more)
    {
        c.text(words, 195.f, 380.f, 19.f, Ink, true, 1, 340.f);
        c.text(more, 195.f, 410.f, 15.f, Muted, false, 1, 340.f);
    }
    void messagesApp()
    {
        title("Messages");
        if (hidesNames()) { quiet("Hidden right now", "Messages are restricted for the moment."); return; }
        if (chats.empty()) { quiet("No conversations yet", "Start one from Contacts."); return; }
        const F32 first = scrolled(messagesScroll, 132.f, 824.f, F32(chats.size()) * 76.f);
        const LLLocalClipRect clip(c.rect(0.f, 132.f, ScreenW, 692.f));
        for (size_t i = 0; i < chats.size(); ++i)
        {
            const Chat& entry = chats[i];
            const F32 y = first + F32(i) * 76.f;
            if (y + 76.f < 132.f || y > 824.f) continue;
            if (entry.unread > 0) c.disc(12.f, y + 38.f, 5.f, Accent);
            c.portrait(entry.other, entry.name, 48.f, y + 38.f, 26.f);
            c.text(entry.name, 86.f, y + 27.f, 16.5f, Ink, true, 0, 230.f);
            c.glyph(AeloIcons::Icon::Forward, 366.f, y + 27.f, 14.f, Faint);
            if (entry.unread > 0) c.text(llformat("%d", entry.unread), 352.f, y + 27.f, 14.f, Accent, true, 2);
            c.text(entry.last.empty() ? std::string("No messages yet") : entry.last, 86.f, y + 51.f, 14.5f, Muted, false, 0, 280.f);
            c.box(86.f, y + 75.5f, 304.f, .7f, 0.f, Line);
            const LLUUID id = entry.id;
            const F32 rowTop = llmax(y, 132.f), rowEnd = llmin(y + 76.f, 824.f);
            c.hit(0.f, rowTop, ScreenW, rowEnd - rowTop, [this, id] { tap(); openThread(id); });
        }
    }
    void layoutBubbles(const LLIMModel::LLIMSession& session)
    {
        const size_t count = session.mMsgs.size();
        if (bubblesFor == session.mSessionID && bubblesCount == count && bubblesScale == c.s) return;
        bubblesFor = session.mSessionID;
        bubblesCount = count;
        bubblesScale = c.s;
        bubblesGroup = !session.isP2PSessionType();
        bubbles.clear();
        size_t taken = 0;
        for (const LLSD& message : session.mMsgs)   // newest first
        {
            if (++taken > 60) break;
            Bubble bubble;
            bubble.mine = message["from_id"].asUUID() == gAgentID;
            bubble.from = message["from"].asString();
            bubble.lines = c.wrap(AeloLinkText::readable(message["message"].asString()), 15.5f, 238.f);
            for (const auto& line : bubble.lines) bubble.w = llmax(bubble.w, c.measure(line, 15.5f));
            bubble.w += 26.f;
            bubble.h = F32(bubble.lines.size()) * 20.f + 16.f;
            bubble.asker = message["from_id"].asUUID();
            bubble.ask = asked(message["message"].asString(), bubble.asker);
            if (bubble.ask > 0)
            {
                bubble.lines.clear();
                bubble.w = 216.f;
                bubble.h = bubble.mine ? 76.f : 122.f;
            }
            bubbles.push_back(std::move(bubble));
        }
        std::reverse(bubbles.begin(), bubbles.end());
    }
    void threadPage()
    {
        backBar(std::string());
        if (unread > 0)
        {
            c.disc(48.f, 68.f, 11.f, Accent);
            c.text(unread > 99 ? std::string("99") : llformat("%d", unread), 48.f, 68.f, 12.5f, Ink, true, 1);
        }
        const auto* session = LLIMModel::getInstance()->findIMSession(chat);
        if (!session) { quiet("This conversation has ended", "Go back to pick another."); return; }
        const Chat* entry = findChat(chat);
        const std::string name = entry ? entry->name : session->mName;
        const LLUUID other = session->isP2PSessionType() ? session->mOtherParticipantID : LLUUID::null;
        c.portrait(other, name, 195.f, 64.f, 20.f);
        c.text(name, 195.f, 96.f, 12.f, Ink, false, 1, 220.f);
        if (other.notNull())
        {
            // Dimmed for someone who cannot take a Face Call: not on Aelo with it.
            c.sprite(Sprite::Video, 354.f, 68.f, 26.f, FaceCallReach::of(other) == FaceCallReach::Answer::No ? Muted : Accent);
            c.hit(334.f, 48.f, 40.f, 40.f, [this, other, name] { placeCall(other, name); });
        }
        c.box(0.f, 112.f, ScreenW, .7f, 0.f, Ink % .12f);

        layoutBubbles(*session);
        const auto gap = [this](size_t i)
        {
            if (!i) return 0.f;
            const bool same = bubbles[i - 1].mine == bubbles[i].mine && bubbles[i - 1].from == bubbles[i].from;
            return same ? 3.f : bubblesGroup && !bubbles[i].mine ? 26.f : 10.f;
        };
        F32 total = 16.f + (bubblesGroup && !bubbles.empty() && !bubbles[0].mine ? 16.f : 0.f);
        for (size_t i = 0; i < bubbles.size(); ++i) total += bubbles[i].h + gap(i);
        // The newest message rests at the bottom; the wheel goes back in time.
        scrolled(threadScroll, 113.f, 769.f, total, -1.f);
        F32 y = 769.f - total + threadScroll + 8.f + (bubblesGroup && !bubbles.empty() && !bubbles[0].mine ? 16.f : 0.f);
        {
            const LLLocalClipRect clip(c.rect(0.f, 113.f, ScreenW, 656.f));
            for (size_t i = 0; i < bubbles.size(); ++i)
            {
                const Bubble& bubble = bubbles[i];
                y += gap(i);
                if (y + bubble.h > 100.f && y < 780.f)
                {
                    const F32 x = bubble.mine ? 378.f - bubble.w : 12.f;
                    const bool named = bubblesGroup && !bubble.mine && (!i || bubbles[i - 1].mine || bubbles[i - 1].from != bubble.from);
                    if (named) c.text(bubble.from, 24.f, y - 9.f, 11.5f, Muted, false, 0, 250.f);
                    if (bubble.mine) c.box(x, y, bubble.w, bubble.h, 19.f, rgb(0x868dff), rgb(0x5b5fee));
                    else c.box(x, y, bubble.w, bubble.h, 19.f, rgb(0x26262b));
                    for (size_t n = 0; n < bubble.lines.size(); ++n)
                        c.text(bubble.lines[n], x + 13.f, y + 18.f + F32(n) * 20.f, 15.5f, Ink);
                    if (bubble.ask > 0) requestCard(bubble, x, y);
                }
                y += bubble.h;
            }
        }
        if (bubbles.empty()) c.text("Say hello", 195.f, 440.f, 15.f, Muted, false, 1);
        c.box(12.f, 780.f, 324.f, 38.f, 19.f, Ink % .2f);
        c.box(13.f, 781.f, 322.f, 36.f, 18.f, rgb(0x0c0c10));
        c.disc(360.f, 799.f, 17.f, rgb(0x868dff), rgb(0x5b5fee));
        c.glyph(AeloIcons::Icon::Upload, 360.f, 799.f, 19.f, Ink);
        c.hit(343.f, 782.f, 34.f, 34.f, [this] { tap(); send(); });
    }
    // Whether a friend is one the search box asks for.
    bool wanted(const Friend& entry) const { return query.empty() || entry.find.find(query) != std::string::npos; }
    // The search box over a list of friends. Its words are in the window's one
    // field, which paint() lays over it once the page has come to rest; while
    // the page moves they are painted here.
    void searchBox(F32 y)
    {
        c.box(20.f, y, 350.f, 36.f, 10.f, Tile);
        c.glyph(AeloIcons::Icon::Search, 37.f, y + 18.f, 17.f, Muted);
        if (fieldFor != Field::Search)
            c.text(sought.empty() ? std::string("Search") : sought, 54.f, y + 18.f, 15.f, sought.empty() ? Muted : Ink, false, 0, 270.f);
        if (c.live) searchAt = y;
        if (sought.empty()) return;
        c.disc(352.f, y + 18.f, 9.f, rgb(0x47474f));
        c.glyph(AeloIcons::Icon::Close, 352.f, y + 18.f, 9.f, Ink);
        c.hit(336.f, y, 34.f, 36.f, [this]
        {
            tap();
            sought.clear();
            if (say && fieldFor == Field::Search) say->clear();
        });
    }
    void contactsApp()
    {
        title("Contacts");
        if (hidesNames()) { quiet("Hidden right now", "Names are restricted for the moment."); return; }
        searchBox(126.f);
        c.box(20.f, 172.f, 350.f, 34.f, 10.f, Tile);
        c.box(onlineOnly ? 22.f : 196.f, 174.f, 172.f, 30.f, 8.f, rgb(0x47474f));
        c.text("Online", 108.f, 189.f, 14.f, Ink, onlineOnly, 1);
        c.text("Everyone", 282.f, 189.f, 14.f, Ink, !onlineOnly, 1);
        c.hit(20.f, 172.f, 175.f, 34.f, [this] { tap(); onlineOnly = true; contactsScroll = 0.f; });
        c.hit(195.f, 172.f, 175.f, 34.f, [this] { tap(); onlineOnly = false; contactsScroll = 0.f; });
        size_t count = 0;
        for (const auto& entry : friends) count += (entry.online || !onlineOnly) && wanted(entry) ? 1 : 0;
        if (!count)
        {
            if (!query.empty()) quiet("Nobody by that name", onlineOnly ? "Look under Everyone." : "Try fewer letters.");
            else quiet(onlineOnly ? "Nobody is online" : "No friends yet", onlineOnly ? "Look under Everyone." : "Friends you add show here.");
            return;
        }
        const F32 first = scrolled(contactsScroll, 218.f, 824.f, F32(count) * 62.f);
        const LLLocalClipRect clip(c.rect(0.f, 218.f, ScreenW, 606.f));
        size_t row = 0;
        for (const auto& entry : friends)
        {
            if ((!entry.online && onlineOnly) || !wanted(entry)) continue;
            const F32 y = first + F32(row++) * 62.f;
            if (y + 62.f < 218.f || y > 824.f) continue;
            c.portrait(entry.id, entry.name, 44.f, y + 31.f, 21.f, entry.online ? 1.f : .55f);
            if (entry.online)
            {
                c.disc(59.f, y + 46.f, 6.5f, Black);
                c.disc(59.f, y + 46.f, 4.6f, Green);
            }
            c.text(entry.name, 78.f, y + 22.f, 16.5f, Ink, false, 0, 260.f);
            c.text(entry.online ? "Online" : "Offline", 78.f, y + 43.f, 13.5f, Muted);
            c.glyph(AeloIcons::Icon::Forward, 366.f, y + 31.f, 14.f, Faint);
            c.box(78.f, y + 61.5f, 312.f, .7f, 0.f, Line);
            const LLUUID id = entry.id;
            const F32 rowTop = llmax(y, 218.f), rowEnd = llmin(y + 62.f, 824.f);
            c.hit(0.f, rowTop, ScreenW, rowEnd - rowTop, [this, id] { tap(); person = id; pushed = Page::Card; });
        }
    }
    void cardPage()
    {
        backBar("Contacts");
        const Friend* entry = findFriend(person);
        if (!entry) { quiet("No longer in your friends", "Go back to pick someone else."); return; }
        const LLUUID id = entry->id;
        const std::string name = entry->name;
        c.portrait(id, name, 195.f, 168.f, 52.f);
        c.text(name, 195.f, 248.f, 26.f, Ink, true, 1, 340.f);
        const std::string state = entry->online ? "Online now" : "Offline";
        if (entry->online) c.disc(195.f - c.measure(state, 14.5f) * .5f - 10.f, 276.f, 4.5f, Green);
        c.text(state, 195.f, 276.f, 14.5f, Muted, false, 1);
        // Face Call reaches only someone on Aelo with it.
        const bool reachable = FaceCallReach::of(id) != FaceCallReach::Answer::No;
        const struct { AeloIcons::Icon icon; const char* label; std::function<void()> run; } keys[] = {
            {AeloIcons::Icon::Chat, "Message", [this, id, name] { tap(); messageTo(id, name); }},
            {AeloIcons::Icon::Voice, reachable ? "Face Call" : "Unavailable", [this, id, name] { placeCall(id, name); }},
            {AeloIcons::Icon::Profile, "Profile", [this, id] { tap(); LLAvatarActions::showProfile(id); }},
            {AeloIcons::Icon::Pin, "Teleport", [this, id] { tap(); LLAvatarActions::offerTeleport(id); note("Teleport offered"); }}};
        for (S32 i = 0; i < 4; ++i)
        {
            const F32 x = 20.f + F32(i) * 90.f;
            const LLColor4& tint = i == 1 && !reachable ? Muted : Accent;
            c.box(x, 308.f, 80.f, 70.f, 16.f, Tile);
            if (i == 1) c.sprite(Sprite::Video, x + 40.f, 334.f, 28.f, tint);
            else c.glyph(keys[i].icon, x + 40.f, 334.f, 24.f, tint);
            c.text(keys[i].label, x + 40.f, 362.f, 12.f, tint, false, 1);
            c.hit(x, 308.f, 80.f, 70.f, keys[i].run);
        }
        c.box(20.f, 398.f, 350.f, 156.f, 16.f, Tile);
        c.text("Share where you are", 36.f, 424.f, 16.f, Ink);
        c.glyph(AeloIcons::Icon::Forward, 352.f, 424.f, 14.f, Faint);
        c.box(36.f, 450.f, 334.f, .7f, 0.f, Line);
        c.text("Pay L$", 36.f, 476.f, 16.f, Ink);
        c.glyph(AeloIcons::Icon::Forward, 352.f, 476.f, 14.f, Faint);
        c.hit(20.f, 398.f, 350.f, 52.f, [this, id, name] { tap(); shareSpot(id, name); });
        c.hit(20.f, 450.f, 350.f, 52.f, [this, id] { tap(); LLAvatarActions::pay(id); });
        c.box(36.f, 502.f, 334.f, .7f, 0.f, Line);
        c.text("Request L$", 36.f, 528.f, 16.f, Ink);
        c.glyph(AeloIcons::Icon::Forward, 352.f, 528.f, 14.f, Faint);
        c.hit(20.f, 502.f, 350.f, 52.f, [this, id, name] { tap(); request(id, name, Page::Card); });
    }
    void musicApp(F64 now)
    {
        c.box(0.f, 0.f, ScreenW, ScreenH, Corner, rgb(0x3b1740), rgb(0x08080b));
        c.text(playing ? "PLAYING ON THIS LAND" : "MUSIC", 195.f, 92.f, 12.f, Ink % .6f, true, 1);
        c.shadow(71.f, 136.f, 248.f, 248.f, .8f);
        {
            const AurexaProfileDraw::Placed turn(c.X(195.f), c.Y(260.f), -spin, 1.f, 1.f, c.X(195.f), c.Y(260.f));
            c.art(1760.f, 440.f, 280.f, 280.f, 71.f, 136.f, 248.f, 248.f);
        }
        c.text(playing ? station : hasMusic ? std::string("Music is off") : std::string("No music on this land"), 28.f, 444.f, 23.f, Ink, true, 0, 334.f);
        c.text(parcel.empty() ? region : parcel, 28.f, 474.f, 16.f, Muted, false, 0, 334.f);
        c.box(28.f, 500.f, 54.f, 24.f, 12.f, Accent % .24f);
        c.text("LIVE", 55.f, 512.f, 11.5f, Accent, true, 1);
        for (S32 i = 0; i < 26; ++i)
        {
            const F32 tall = playing && !AeloMotion::reduced()
                ? 5.f + 22.f * std::abs(std::sin(F32(now) * (2.3f + F32(i % 5) * .7f) + F32(i))) : playing ? 6.f + F32((i * 7) % 5) * 4.f : 4.f;
            c.box(98.f + F32(i) * 10.2f, 512.f - tall * .5f, 4.f, tall, 2.f, Ink % (playing ? .55f : .2f));
        }
        c.disc(195.f, 606.f, 38.f, Ink % (hasMusic ? 1.f : .35f));
        c.glyph(playing ? AeloIcons::Icon::Pause : AeloIcons::Icon::Play, 195.f, 606.f, 34.f, rgb(0x111111));
        c.hit(157.f, 568.f, 76.f, 76.f, [this] { tap(); toggleMusic(); });
        const F32 volume = unit(gSavedSettings.getF32("AudioLevelMusic"));
        c.glyph(AeloIcons::Icon::Speaker, 36.f, 706.f, 20.f, Muted);
        c.box(60.f, 703.5f, 290.f, 5.f, 2.5f, Ink % .22f);
        c.box(60.f, 703.5f, 290.f * volume, 5.f, 2.5f, Ink);
        c.disc(60.f + 290.f * volume, 706.f, 9.f, Ink);
        if (c.live) slider.set(c.X(60.f), c.Y(688.f), c.X(350.f), c.Y(724.f));
        c.text("Open the mixer", 195.f, 772.f, 15.f, Accent, false, 1);
        c.hit(120.f, 756.f, 150.f, 32.f, [this] { tap(); LLFloaterReg::showInstance("aelo_volume_mixer", LLSD(), true); });
    }
    void mapsApp(F64 now)
    {
        title("Maps");
        c.box(16.f, 128.f, 358.f, 358.f, 26.f, rgb(0x1d3b4a), rgb(0x12303a));
        if (tile.notNull() && tile->hasGLTexture())
        {
            const LLColor4 tint(1.f, 1.f, 1.f, c.alpha);
            AurexaProfileDraw::rounded(c.rect(16.f, 128.f, 358.f, 358.f), c.L(26.f), tint, tint, tile.get());
        }
        else c.text(hidesPlace() ? "The map is hidden right now" : "Loading the map", 195.f, 307.f, 15.f, Muted, false, 1);
        if (!hidesPlace())
        {
            const F32 x = 16.f + here.mV[VX] * 358.f, y = 128.f + (1.f - here.mV[VY]) * 358.f;
            if (!AeloMotion::reduced())
            {
                const F32 pulse = F32(std::fmod(now * .8, 1.));
                c.disc(x, y, 10.f + pulse * 22.f, Accent % (.4f * (1.f - pulse)));
            }
            c.disc(x, y, 11.f, Ink);
            c.disc(x, y, 7.5f, Accent);
        }
        c.box(16.f, 502.f, 358.f, 94.f, 22.f, Tile);
        c.text(region, 34.f, 530.f, 21.f, Ink, true, 0, 322.f);
        c.text(parcel.empty() ? coords : parcel + " \xC2\xB7 " + coords, 34.f, 556.f, 14.5f, Muted, false, 0, 322.f);
        c.text(llformat("%d %s nearby", people, people == 1 ? "person" : "people"), 34.f, 578.f, 13.5f, Muted);
        const struct { AeloIcons::Icon icon; const char* label; F32 x, y, w; S32 what; } keys[] = {
            {AeloIcons::Icon::Map, "World map", 16.f, 612.f, 173.f, 0}, {AeloIcons::Icon::Home, "Go home", 201.f, 612.f, 173.f, 1},
            {AeloIcons::Icon::Web, "Copy a link to this place", 16.f, 676.f, 358.f, 2}};
        for (const auto& key : keys)
        {
            c.box(key.x, key.y, key.w, 54.f, 16.f, Tile);
            c.glyph(key.icon, key.x + 28.f, key.y + 27.f, 21.f, Accent);
            c.text(key.label, key.x + 48.f, key.y + 27.f, 15.5f, Ink);
            const S32 what = key.what;
            c.hit(key.x, key.y, key.w, 54.f, [this, what]
            {
                tap();
                if (what == 0) LLFloaterReg::showInstance("world_map", LLSD(), true);
                else if (what == 1) gAgent.teleportHome();
                else if (hidesPlace()) note("Hidden right now");
                else
                {
                    LLSLURL link;
                    LLAgentUI::buildSLURL(link);
                    if (auto* window = self->getWindow()) window->copyTextToClipboard(utf8str_to_wstring(link.getSLURLString()));
                    note("Link copied");
                }
            });
        }
    }
    void walletApp()
    {
        title("Wallet");
        c.shadow(20.f, 132.f, 350.f, 212.f, .7f);
        c.box(20.f, 132.f, 350.f, 212.f, 26.f, rgb(0x959cff), rgb(0xf29cc4));
        c.box(20.f, 132.f, 350.f, 106.f, 26.f, Ink % .16f, Ink % 0.f);
        c.text("aelo", 40.f, 164.f, 19.f, Ink, true);
        c.text("LINDEN DOLLARS", 350.f, 164.f, 11.5f, Ink % .8f, true, 2);
        c.box(40.f, 192.f, 46.f, 34.f, 8.f, rgb(0xf6dc97), rgb(0xc9a352));
        c.box(55.f, 192.f, 1.f, 34.f, 0.f, Black % .18f);
        c.box(70.f, 192.f, 1.f, 34.f, 0.f, Black % .18f);
        c.box(40.f, 208.5f, 46.f, 1.f, 0.f, Black % .18f);
        c.text("L$ " + LLResMgr::getInstance()->getMonetaryString(balance), 40.f, 280.f, 42.f, Ink, true, 0, 310.f);
        c.text(me, 40.f, 320.f, 15.f, Ink % .9f, false, 0, 310.f);
        c.box(20.f, 364.f, 169.f, 56.f, 16.f, Tile);
        c.text("Buy L$", 104.5f, 392.f, 16.f, Accent, true, 1);
        c.hit(20.f, 364.f, 169.f, 56.f, [this] { tap(); LLBuyCurrencyHTML::openCurrencyFloater(); });
        c.box(201.f, 364.f, 169.f, 56.f, 16.f, Tile);
        c.text("Open the Shop", 285.5f, 392.f, 16.f, Accent, true, 1);
        c.hit(201.f, 364.f, 169.f, 56.f, [this] { tap(); launch(Shop); });
        const F32 askLeft = 195.f - (30.f + c.measure("Request L$", 16.f, true)) * .5f;
        c.box(20.f, 432.f, 350.f, 56.f, 16.f, Tile);
        c.glyph(AeloIcons::Icon::Download, askLeft + 10.f, 460.f, 20.f, Accent);
        c.text("Request L$", askLeft + 30.f, 460.f, 16.f, Accent, true);
        c.hit(20.f, 432.f, 350.f, 56.f, [this] { tap(); pick(Pick::Request); });
        c.text("Your balance updates here as you spend and earn.", 195.f, 516.f, 13.5f, Muted, false, 1, 350.f);
    }

    // ------------------------------------------------------------ asking for L$
    // Second Life has no payment request of its own, so one goes as a message:
    // the amount, and the link every viewer shows as "Pay" with your name. The
    // phone draws such a message as a card with a Pay key (layoutBubbles).
    static constexpr S32 MostAsked = 999999;
    // The amount a message asks for, when the pay link in it is its sender's own.
    static S32 asked(const std::string& raw, const LLUUID& sender)
    {
        static const std::string Opening = "Payment request: L$";
        const size_t mark = raw.find(Opening);
        if (sender.isNull() || mark == std::string::npos ||
            raw.find("secondlife:///app/agent/" + sender.asString() + "/pay") == std::string::npos) return 0;
        S32 amount = 0;
        for (size_t i = mark + Opening.size(); i < raw.size() && raw[i] >= '0' && raw[i] <= '9' && amount <= MostAsked; ++i)
            amount = amount * 10 + S32(raw[i] - '0');
        return amount > MostAsked ? 0 : amount;
    }
    void request(const LLUUID& id, const std::string& name, Page opener)
    {
        askFrom = id;
        askName = name;
        asking = 0;
        returnTo = opener;
        pushed = Page::Request;
    }
    // A key of the amount: a digit, or below zero to take the last one back.
    void press(S32 digit)
    {
        if (digit < 0) asking /= 10;
        else if (asking * 10 + digit <= MostAsked) asking = asking * 10 + digit;
    }
    void sendRequest()
    {
        if (asking <= 0) { note("Enter an amount first"); return; }
        if (!gIMMgr || !maySend()) { note("Messages are restricted right now"); return; }
        const LLUUID session = gIMMgr->addSession(askName, IM_NOTHING_SPECIAL, askFrom);
        if (session.isNull()) return;
        LLIMModel::sendMessage(llformat("Payment request: L$%d. Pay here: secondlife:///app/agent/%s/pay", asking,
            gAgentID.asString().c_str()), session, askFrom, IM_NOTHING_SPECIAL);
        tap();
        note("Request sent");
        // It lands in the conversation, where you can add a word about it.
        asking = 0;
        returnTo = Page::None;
        leaveMoments();
        app = shown = Messages;
        chat = session;
        pushed = page = Page::Thread;
        threadScroll = 0.f;
        nextRefresh = 0.;
    }
    void requestPage()
    {
        backBar("Back");
        c.text("Request L$", 195.f, 68.f, 17.f, Ink, true, 1);
        c.portrait(askFrom, askName, 195.f, 146.f, 34.f);
        c.text("From " + askName, 195.f, 198.f, 15.f, Muted, false, 1, 340.f);
        c.text("L$ " + LLResMgr::getInstance()->getMonetaryString(asking), 195.f, 252.f, 50.f, asking > 0 ? Ink : Faint, true, 1, 350.f);
        static constexpr S32 Quick[] = {50, 100, 250, 500, 1000};
        for (S32 i = 0; i < 5; ++i)
        {
            const F32 x = 20.f + F32(i) * 71.f;
            const S32 amount = Quick[i];
            c.box(x, 300.f, 66.f, 34.f, 17.f, asking == amount ? rgb(0x47474f) : Tile);
            c.text(LLResMgr::getInstance()->getMonetaryString(amount), x + 33.f, 317.f, 14.f, Ink, asking == amount, 1);
            c.hit(x, 300.f, 66.f, 34.f, [this, amount] { tap(); asking = amount; });
        }
        // The keys: 1 to 9, then 0 beside the one that takes a digit back.
        for (S32 i = 0; i < 12; ++i)
        {
            if (i == 9) continue;
            const F32 x = 20.f + F32(i % 3) * 120.f, y = 356.f + F32(i / 3) * 72.f;
            c.box(x, y, 110.f, 62.f, 18.f, Tile);
            if (i == 11) c.glyph(AeloIcons::Icon::Back, x + 55.f, y + 31.f, 24.f, Ink);
            else c.text(llformat("%d", i == 10 ? 0 : i + 1), x + 55.f, y + 31.f, 26.f, Ink, false, 1);
            c.hit(x, y, 110.f, 62.f, [this, i] { tap(); press(i == 11 ? -1 : i == 10 ? 0 : i + 1); });
        }
        if (asking > 0) c.box(20.f, 656.f, 350.f, 56.f, 18.f, rgb(0x868dff), rgb(0x5b5fee));
        else c.box(20.f, 656.f, 350.f, 56.f, 18.f, Tile);
        c.text("Send request", 195.f, 684.f, 17.f, asking > 0 ? Ink : Muted, true, 1);
        c.hit(20.f, 656.f, 350.f, 56.f, [this] { sendRequest(); });
        c.text("They get a message with the amount and a way to pay you.", 195.f, 740.f, 13.f, Muted, false, 1, 350.f);
    }
    // A payment request in a conversation: the amount, and for the one asked, a key that pays.
    void requestCard(const Bubble& bubble, F32 x, F32 y)
    {
        c.text(bubble.mine ? "YOU ASKED FOR" : "PAYMENT REQUEST", x + 16.f, y + 22.f, 11.f, Ink % .7f, true);
        c.text("L$ " + LLResMgr::getInstance()->getMonetaryString(bubble.ask), x + 16.f, y + 50.f, 26.f, Ink, true, 0, bubble.w - 32.f);
        if (bubble.mine) return;
        c.box(x + 12.f, y + 76.f, bubble.w - 24.f, 34.f, 17.f, rgb(0x868dff), rgb(0x5b5fee));
        c.text("Pay", x + bubble.w * .5f, y + 93.f, 15.f, Ink, true, 1);
        // Only the part of the key that is on show can be pressed.
        const F32 keyTop = llmax(y + 76.f, 113.f), keyEnd = llmin(y + 110.f, 769.f);
        const LLUUID id = bubble.asker;
        const S32 amount = bubble.ask;
        if (keyEnd > keyTop) c.hit(x + 12.f, keyTop, bubble.w - 24.f, keyEnd - keyTop, [this, id, amount]
        {
            tap();
            LLAvatarActions::pay(id);
            note("They asked for L$ " + LLResMgr::getInstance()->getMonetaryString(amount));
        });
    }
    void settingsApp()
    {
        title("Settings");
        c.text("WALLPAPER", 34.f, 142.f, 12.f, Muted, true);
        const S32 chosen = llclamp(gSavedSettings.getS32("AeloPhoneWallpaper"), 0, 3);
        for (S32 i = 0; i < 4; ++i)
        {
            const F32 x = 20.f + F32(i) * 91.3f;
            if (chosen == i) c.box(x - 3.f, 155.f, 82.f, 170.f, 19.f, Accent);
            c.art(960.f + F32(i % 2) * 390.f, 280.f + F32(i / 2) * 844.f, 390.f, 844.f, x, 158.f, 76.f, 164.f, 1.f, 16.f);
            c.hit(x, 158.f, 76.f, 164.f, [this, i] { tap(); gSavedSettings.setS32("AeloPhoneWallpaper", i); });
        }
        c.text("SIZE", 34.f, 352.f, 12.f, Muted, true);
        const S32 size = llclamp(gSavedSettings.getS32("AeloPhoneSize"), 0, 2);
        c.box(20.f, 366.f, 350.f, 36.f, 10.f, Tile);
        c.box(22.f + F32(size) * 115.5f, 368.f, 115.f, 32.f, 8.f, rgb(0x47474f));
        const char* const sizes[] = {"Small", "Medium", "Large"};
        for (S32 i = 0; i < 3; ++i)
        {
            c.text(sizes[i], 79.5f + F32(i) * 115.5f, 384.f, 14.5f, Ink, size == i, 1);
            c.hit(20.f + F32(i) * 116.7f, 366.f, 116.f, 36.f, [this, i] { tap(); gSavedSettings.setS32("AeloPhoneSize", i); });
        }
        c.box(20.f, 424.f, 350.f, 216.f, 16.f, Tile);
        const struct { const char* label; const char* setting; } rows[] = {{"Start on the lock screen", "AeloPhoneLockOnOpen"},
            {"Sounds", "AeloPhoneSounds"}, {"Banners for new messages", "AeloPhoneBanners"}, {"Calls ring on the phone", "AeloPhoneRing"}};
        for (S32 i = 0; i < 4; ++i)
        {
            const F32 y = 424.f + F32(i) * 54.f;
            const std::string setting = rows[i].setting;
            c.text(rows[i].label, 36.f, y + 27.f, 16.f, Ink);
            c.toggle(304.f, y + 12.f, gSavedSettings.getBOOL(setting));
            if (i) c.box(36.f, y, 334.f, .7f, 0.f, Line);
            c.hit(20.f, y, 350.f, 54.f, [this, setting] { tap(); gSavedSettings.setBOOL(setting, !gSavedSettings.getBOOL(setting)); });
        }
        c.text("Aelo Phone", 195.f, 670.f, 13.f, Faint, false, 1);
    }
#include "llaelophonemoments.inc"

    void paintApp(S32 which, F64 now)
    {
        switch (which)
        {
        case Messages: messagesApp(); break;
        case Contacts: contactsApp(); break;
        case Music: musicApp(now); break;
        case Maps: mapsApp(now); break;
        case Wallet: walletApp(); break;
        case Call: faceCallApp(); break;
        case Moments: momentsApp(); break;
        default: settingsApp(); break;
        }
    }

    // ------------------------------------------------------------ Face Call
    // A Second Life voice call, one to one, with faces. Each viewer films its
    // own avatar from in front, with the world behind, and the two pass those
    // pictures to each other through the Aelo service (AeloFaceCam): what you
    // see of them is what their camera sees. While none is arriving (their
    // camera is off, or their Aelo is an older one) they are drawn here when
    // they are close by, or shown as their picture, softened behind them and
    // lit while they talk. The classic call windows wait out of sight
    // while the phone answers for them. It is only ever a call between two
    // Aelo viewers with Face Call: the phone asks Aelo before it calls anyone,
    // and only those calls ring on it. Any other call stays a classic one.
    static constexpr F64 RingFor = 30.;   // as long as the classic call window waits for an answer
    static constexpr F32 Zooms[] = {2.6f, 1.6f, 1.f}; // Face, Half and Full: how close each view is

    static std::string duration(F64 seconds)
    {
        const S32 total = llmax(0, S32(seconds));
        const S32 hours = total / 3600, minutes = total / 60 % 60, rest = total % 60;
        return hours ? llformat("%d:%02d:%02d", hours, minutes, rest) : llformat("%d:%02d", minutes, rest);
    }
    static std::string detail(const Recent& entry)
    {
        if (entry.missed) return "Missed";
        if (entry.declined) return "Declined";
        if (!entry.seconds) return entry.out ? "No answer" : "Incoming";
        return std::string(entry.out ? "Outgoing \xC2\xB7 " : "Incoming \xC2\xB7 ") + duration(entry.seconds);
    }
    // When a call was: a time today, then yesterday, a weekday, a date.
    static std::string whenText(S32 stamp)
    {
        const S32 now = S32(time_corrected());
        const auto day = [](S32 at) { return slt("[year, datetime, slt][mthnum, datetime, slt][day, datetime, slt]", at); };
        const auto trimmed = [](std::string words)
        {
            if (words.size() > 1 && words[0] == '0') words.erase(0, 1);
            return words;
        };
        if (day(stamp) == day(now)) return trimmed(slt("[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt]", stamp));
        if (day(stamp) == day(now - 86400)) return "Yesterday";
        if (now - stamp < 6 * 86400) return slt("[weekday, datetime, slt]", stamp).substr(0, 3);
        return slt("[mth, datetime, slt] ", stamp) + trimmed(slt("[day, datetime, slt]", stamp));
    }
    bool calling() const { return call.stage == Stage::Outgoing || call.stage == Stage::Live; }
    bool inPill() const { return calling() && !(call.shown && callUp.value > .5f); }
    std::string who() const { return hidesNames() ? std::string("Someone") : call.name; }

    // Calls you made and got, kept for each account.
    static std::string recentsFile()
    {
        return gDirUtilp->getLindenUserDir().empty() ? std::string()
            : gDirUtilp->getExpandedFilename(LL_PATH_PER_SL_ACCOUNT, "aelo_phone_calls.xml");
    }
    void readRecents()
    {
        if (recentsRead) return;
        const std::string path = recentsFile();
        if (path.empty()) return;
        recentsRead = true;
        nextWhen = LLFrameTimer::getElapsedSeconds() + 60.;
        llifstream file(path.c_str());
        LLSD saved;
        if (!file.is_open() || LLSDSerialize::fromXMLDocument(saved, file) <= 0 || !saved.isArray()) return;
        for (LLSD::array_const_iterator item = saved.beginArray(); item != saved.endArray() && recents.size() < 40; ++item)
        {
            Recent entry;
            entry.other = (*item)["other"].asUUID();
            entry.name = (*item)["name"].asString();
            entry.seconds = (*item)["seconds"].asInteger();
            entry.stamp = (*item)["when"].asInteger();
            entry.when = whenText(entry.stamp);
            entry.out = (*item)["out"].asBoolean();
            entry.missed = (*item)["missed"].asBoolean();
            entry.declined = (*item)["declined"].asBoolean();
            if (entry.other.notNull()) recents.push_back(std::move(entry));
        }
    }
    void remember(S32 seconds, bool missed, bool declined)
    {
        readRecents();
        Recent entry;
        entry.other = call.other;
        entry.name = call.name;
        entry.seconds = seconds;
        entry.stamp = S32(time_corrected());
        entry.when = whenText(entry.stamp);
        entry.out = call.out;
        entry.missed = missed;
        entry.declined = declined;
        recents.insert(recents.begin(), std::move(entry));
        if (recents.size() > 40) recents.resize(40);
        const std::string path = recentsFile();
        if (path.empty()) return;
        LLSD saved = LLSD::emptyArray();
        for (const auto& item : recents)
            saved.append(LLSD().with("other", item.other).with("name", item.name).with("seconds", item.seconds).with("when", item.stamp)
                .with("out", item.out).with("missed", item.missed).with("declined", item.declined));
        llofstream file(path.c_str());
        if (file.is_open()) LLSDSerialize::toPrettyXML(saved, file);
    }

    void begin(Stage stage, const LLUUID& session, const LLUUID& other, const std::string& name, bool out)
    {
        call = FaceCall();
        call.stage = stage;
        call.session = session;
        call.other = other;
        call.name = displayName(other, name.empty() ? std::string("Someone") : name);
        call.out = out;
        call.since = LLFrameTimer::getElapsedSeconds();
        swap.snap(0.f);
        dropped.setNull();
    }
    void placeCall(const LLUUID& id, const std::string& name)
    {
        tap();
        if (id.isNull()) return;
        if (call.stage == Stage::Incoming || calling())
        {
            if (call.other != id) note("End this call first");
            call.shown = true;
            return;
        }
        auto* voice = LLVoiceClient::getInstance();
        if (!maySend()) { note("Calls are restricted right now"); return; }
        if (!voice->voiceEnabled()) { note("Turn on voice in Preferences to call"); return; }
        if (!voice->isVoiceWorking()) { note("Voice is still connecting"); return; }
        if (!FaceCallReach::signedIn()) { note("Sign in to Aelo to use Face Call"); return; }
        // Aelo is asked first. The Second Life call goes out only once it says
        // they can take a Face Call (track).
        begin(Stage::Outgoing, LLIMMgr::computeSessionID(IM_NOTHING_SPECIAL, id), id, name, true);
        call.checking = true;
        FaceCallReach::of(id, call.since);
    }
    // Aelo says they cannot take a Face Call, or could not be asked. No Second
    // Life call went out, so Recents keeps nothing of it.
    void unreachable(const std::string& why)
    {
        call.checking = false;
        call.outcome = why.empty() ? std::string("Face Call unavailable") : why;
        call.stage = Stage::Ended;
        call.ended = LLFrameTimer::getElapsedSeconds();
        if (why.empty()) note("Face Call works with friends on Aelo");
    }
    LLIncomingCallDialog* invite() const { return dynamic_cast<LLIncomingCallDialog*>(call.window.get()); }
    void answer()
    {
        tap();
        auto* asking = invite();
        if (!asking) return;
        locked = false;
        call.window = LLHandle<LLFloater>();
        call.stage = Stage::Live;
        call.answered = true;
        call.since = LLFrameTimer::getElapsedSeconds();   // the voice has a little while to join from here
        LLIncomingCallDialog::onAccept(asking);
    }
    void decline(bool thenWrite)
    {
        tap();
        if (auto* asking = invite())
        {
            call.window = LLHandle<LLFloater>();
            LLIncomingCallDialog::onReject(asking);
        }
        const LLUUID other = call.other;
        const std::string name = call.name;
        end(Outcome::Declined);
        if (thenWrite)
        {
            locked = false;
            messageTo(other, name);
        }
    }
    void end(Outcome how)
    {
        if (call.stage == Stage::None || call.stage == Stage::Ended) return;
        FaceCallReach::going.setNull();   // hung up before it went out
        AeloFaceCam::hangUp();
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const S32 seconds = call.live > 0. ? S32((call.heard > call.live ? call.heard : now) - call.live) : 0;
        call.outcome = how == Outcome::Missed ? "Missed call" : how == Outcome::Declined ? "Declined"
            : how == Outcome::NoAnswer ? "No answer" : call.live > 0. ? "Call ended \xC2\xB7 " + duration(seconds) : "Call ended";
        remember(seconds, how == Outcome::Missed, how == Outcome::Declined);
        // A call that never began leaves at once; one that did says how it ended first.
        if (!call.out && !call.answered) call.shown = false;
        dropped = call.session;
        call.stage = Stage::Ended;
        call.ended = now;
    }
    void hangUp()
    {
        if (call.stage == Stage::Incoming) { decline(false); return; }
        tap();
        if (gIMMgr && calling()) gIMMgr->endCall(call.session);
        end(Outcome::Ended);
    }
    // Whether the viewer's voice is on this call: its session, or a new one
    // with the same person.
    bool ours(LLVoiceChannel* channel)
    {
        if (!channel) return false;
        if (channel->getSessionID() == call.session) return true;
        if (!dynamic_cast<LLVoiceChannelP2P*>(channel)) return false;
        const auto* session = LLIMModel::getInstance()->findIMSession(channel->getSessionID());
        if (!session || session->mOtherParticipantID != call.other) return false;
        call.session = channel->getSessionID();
        return true;
    }

    // Follows the calls the viewer knows about each time the phone is drawn.
    void track(F64 now)
    {
        static LLCachedControl<bool> rings(gSavedSettings, "AeloPhoneRing", true);
        // A one-to-one call asks to be answered. A second one while you talk
        // is left to the classic window.
        for (auto* window : LLFloaterReg::getFloaterList("incoming_call"))
        {
            if (!window || window == call.window.get()) continue;
            const LLSD& asked = window->getKey();
            if (EInstantMessage(asked["type"].asInteger()) != IM_SESSION_P2P_INVITE) continue;
            // Only a Face Call rings here: one from someone Aelo says can take
            // them. While Aelo is asked, the ring waits (AeloPhoneCall::ring).
            const auto caller = FaceCallReach::of(asked["caller_id"].asUUID());
            if (caller == FaceCallReach::Answer::Asking) continue;
            if (caller == FaceCallReach::Answer::Yes && rings() && call.stage != Stage::Incoming && !calling())
            {
                begin(Stage::Incoming, asked["session_id"].asUUID(), asked["caller_id"].asUUID(), asked["caller_name"].asString(), false);
                call.window = window->getHandle();
                call.nextRing = now + 2.6;   // the classic window has rung once
            }
            else if (!window->getVisible()) window->setVisible(true);
        }

        auto* channel = LLVoiceChannel::getCurrentVoiceChannel();
        auto* p2p = dynamic_cast<LLVoiceChannelP2P*>(channel);
        if (!p2p || p2p->getSessionID() != dropped) dropped.setNull();
        if (p2p && call.stage == Stage::None && dropped.isNull() && p2p->getState() >= LLVoiceChannel::STATE_CALL_STARTED)
            if (const auto* session = LLIMModel::getInstance()->findIMSession(p2p->getSessionID());
                session && FaceCallReach::of(session->mOtherParticipantID) == FaceCallReach::Answer::Yes)
            {
                // A call made in another window waits in the pill when it is
                // with someone on Aelo with Face Call. Any other stays classic.
                const bool out = p2p->getCallDirection() == LLVoiceChannel::OUTGOING_CALL;
                begin(out ? Stage::Outgoing : Stage::Live, session->mSessionID, session->mOtherParticipantID, session->mName, out);
                call.answered = !out;
                call.shown = false;
            }

        if (call.stage == Stage::Incoming)
        {
            auto* window = call.window.get();
            if (!window)
            {
                // Answered or turned down somewhere else, or gone.
                if (ours(channel) && channel->getState() >= LLVoiceChannel::STATE_CALL_STARTED)
                {
                    call.stage = Stage::Live;
                    call.answered = true;
                    call.since = now;
                    locked = false;
                }
                else end(Outcome::Missed);
            }
            else if (!rings())
            {
                window->setVisible(true);
                call = FaceCall();
            }
            else
            {
                if (window->getVisible()) window->setVisible(false);
                if (now - call.since > RingFor)
                {
                    // As the classic window does when nobody answers.
                    if (gIMMgr)
                    {
                        gIMMgr->clearPendingAgentListUpdates(call.session);
                        gIMMgr->clearPendingInvitation(call.session);
                    }
                    call.window = LLHandle<LLFloater>();
                    if (auto* asking = dynamic_cast<LLIncomingCallDialog*>(window)) LLIncomingCallDialog::onReject(asking);
                    end(Outcome::Missed);
                }
                else if (now >= call.nextRing)
                {
                    call.nextRing = now + 2.6;
                    static LLCachedControl<bool> sounds(gSavedSettings, "AeloPhoneSounds", true);
                    static LLCachedControl<bool> voiceSound(gSavedSettings, "PlaySoundIncomingVoiceCall", true);
                    if (sounds() && voiceSound()) make_ui_sound("UISndStartIM");
                }
            }
        }

        // The call goes out once Aelo says they can take a Face Call.
        if (call.stage == Stage::Outgoing && call.checking)
        {
            const auto answer = FaceCallReach::of(call.other, call.since);
            if (answer == FaceCallReach::Answer::Yes)
            {
                call.checking = false;
                call.since = now;
                FaceCallReach::going = call.other;
                doOnIdleOneTime([other = call.other]
                {
                    if (FaceCallReach::going != other) return;   // hung up first
                    FaceCallReach::going.setNull();
                    LLAvatarActions::startCall(other);
                });
            }
            else if (answer == FaceCallReach::Answer::No) unreachable(FaceCallReach::trouble);
            else if (now - call.since > 8.) unreachable("Can't reach Aelo right now");
        }
        if (calling() && !call.checking)
        {
            if (ours(channel) && channel->getState() >= LLVoiceChannel::STATE_CALL_STARTED)
            {
                call.joined = true;
                call.heard = now;
                // A one-to-one call joins once the other person is there.
                if (call.live <= 0. && channel->getState() == LLVoiceChannel::STATE_CONNECTED)
                {
                    call.live = now;
                    call.stage = Stage::Live;
                }
            }
            else if (call.joined || now - call.since > 10.)
                end(call.live > 0. ? Outcome::Ended : call.out ? Outcome::NoAnswer : Outcome::Ended);
        }
        // Your camera: it films you from the first ring, so you see yourself,
        // and the two of you see each other once the call is on.
        if (calling() && !call.checking)
        {
            static LLCachedControl<bool> camera(gSavedSettings, "AeloFaceCallCamera", true);
            AeloFaceCam::flip(call.rear);
            AeloFaceCam::call(call.other, camera(), call.framing, call.shown && callUp.value > .5f,
                call.stage == Stage::Live && call.live > 0.);
        }
        // The classic "Calling" window waits out of sight while the phone shows the call.
        if ((calling() || call.stage == Stage::Ended) && call.shown)
            if (auto* dialog = LLFloaterReg::findInstance("outgoing_call", LLOutgoingCallDialog::OCD_KEY); dialog && dialog->getVisible())
                dialog->setVisible(false);

        if (call.stage == Stage::Live && call.live > 0.)
        {
            auto* voice = LLVoiceClient::getInstance();
            const F32 step = unit(AeloMotion::frameSeconds() * 9.f);
            call.them += (unit(voice->getCurrentPower(call.other) * 1.4f) - call.them) * step;
            call.you += ((voice->getUserPTTState() ? unit(voice->getCurrentPower(gAgentID) * 1.4f) : 0.f) - call.you) * step;
        }
        else call.them = call.you = 0.f;
    }
    // The phone is put away: a call still ringing goes back to the classic
    // window, and one going on keeps going.
    void putAway()
    {
        if (call.stage == Stage::Incoming)
        {
            if (auto* window = call.window.get()) window->setVisible(true);
            call = FaceCall();
            callUp.snap(0.f);
        }
        else if (call.checking)
        {
            // Before Aelo answered: nothing went out yet.
            call = FaceCall();
            callUp.snap(0.f);
        }
        else if (calling() && call.live <= 0.)
            if (auto* dialog = LLFloaterReg::findInstance("outgoing_call", LLOutgoingCallDialog::OCD_KEY)) dialog->setVisible(true);
    }

    LLViewerFetchedTexture* theirPicture()
    {
        if (call.picture.isNull())
            if (const LLUUID* image = LLAvatarIconIDCache::getInstance()->get(call.other); image && image->notNull())
                call.picture = LLViewerTextureManager::getFetchedTexture(*image, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
        return call.picture.get();
    }
    // Their colour as light, and their picture softened over it once it has arrived.
    void themBackdrop(F32 x, F32 y, F32 w, F32 h)
    {
        static const U32 deep[] = {0x2b2f7a, 0x6b2450, 0x145a52, 0x7a3d1c, 0x42257f, 0x1c4378},
            glow[] = {0x7d86ff, 0xff8fc0, 0x5fe0b4, 0xffb36b, 0xc59cff, 0x6fc6ff};
        const S32 tone = call.other.mData[0] % 6;
        c.box(x, y, w, h, 0.f, rgb(deep[tone]), rgb(0x050507));
        c.light(x + w * .28f, y + h * .26f, w * 1.5f, rgb(glow[tone], .5f));
        c.light(x + w * .82f, y + h * .7f, w * 1.3f, rgb(glow[(tone + 1) % 6], .34f));
        if (auto* picture = theirPicture())
            if (const F32 shown = AeloRPDraw::arrived(picture); shown > .01f && w > 1.f && h > 1.f)
            {
                // Nine looks, each a little to one side, read as one soft picture.
                constexpr F32 Spread = .035f;
                const F32 tall = 1.f - Spread * 2.f, wide = llmin(tall, tall * w / h), strength = .72f * shown;
                for (S32 i = 0; i < 9; ++i)
                {
                    const F32 u = .5f + F32(i % 3 - 1) * Spread, v = .5f + F32(i / 3 - 1) * Spread;
                    const LLColor4 tint(1.f, 1.f, 1.f, strength / (1.f + F32(i) * strength) * c.alpha);
                    AurexaProfileDraw::rounded(c.rect(x, y, w, h), 0.f, tint, tint, picture,
                        LLRectf(u - wide * .5f, v + tall * .5f, u + wide * .5f, v - tall * .5f));
                }
            }
        c.box(x, y, w, h, 0.f, Black % .2f, Black % .62f);
    }
    // A light behind them that brightens while they talk.
    void themLight(F32 x, F32 y, F32 w, F32 h, F32 talk)
    {
        c.light(x + w * .5f, y + h * .403f, 86.f * w / ScreenW * 4.6f, Accent % (.16f + .42f * talk));
    }
    // Their face in the middle, with rings while they talk.
    void themFace(F32 x, F32 y, F32 w, F32 h, F32 talk)
    {
        const F32 k = w / ScreenW, cx = x + w * .5f, cy = y + h * .403f, r = 86.f * k;
        for (S32 n = 2; n >= 0; --n)
            c.disc(cx, cy, r + (10.f + F32(n) * 15.f) * k * (.35f + talk), Ink % ((.15f - F32(n) * .045f) * talk));
        c.portrait(call.other, who(), cx, cy, r);
    }
    // Them in a view of any size: what their camera sees while its pictures
    // arrive; without those, drawn live when they are close to you in-world,
    // otherwise their face over their picture. Neither has a fade of its own,
    // so each waits until the screen has arrived, and their picture gives way
    // to it.
    void themView(F32 x, F32 y, F32 w, F32 h, F32 talk, F64 now)
    {
        themBackdrop(x, y, w, h);
        themLight(x, y, w, h, talk);
        bool drawn = false;
        if (callUp.value >= .97f && c.alpha >= .99f)
        {
            const LLRect area = c.rect(x, y, w, h);
            gGL.pushUIMatrix();
            gGL.translateUI(F32(area.mLeft), F32(area.mBottom), 0.f);
            drawn = AeloFaceCam::drawThem(area.getWidth(), area.getHeight(), c.alpha) ||
                AeloAvatarPhoto::drawLive(call.other, area.getWidth(), area.getHeight(), Zooms[llclamp(call.framing, 0, 2)]);
            gGL.popUIMatrix();
        }
        if (!drawn)
        {
            call.seenLive = 0.;
            themFace(x, y, w, h, talk);
            return;
        }
        if (call.seenLive <= 0.) call.seenLive = now;
        if (const F32 on = unit(F32(now - call.seenLive) / .35f); on < 1.f)
        {
            const Fade veil(c, 1.f - on);
            themBackdrop(x, y, w, h);
            themLight(x, y, w, h, talk);
            themFace(x, y, w, h, talk);
        }
    }
    // You: what your camera sends, as in a mirror. Before its first picture,
    // and where it cannot film (in mouselook), you as the viewer draws you
    // right now, in a studio of your own.
    void youView(F32 x, F32 y, F32 w, F32 h, F64 now)
    {
        c.box(x, y, w, h, 0.f, rgb(0x2a2f66), rgb(0x0b0c17));
        c.light(x + w * .5f, y + h * .34f, w * 1.35f, Accent % .42f);
        static LLCachedControl<bool> camera(gSavedSettings, "AeloFaceCallCamera", true);
        if (!camera())
        {
            // Your camera is off: they see your picture, and so do you.
            const F32 k = w / ScreenW;
            c.portrait(gAgentID, me, x + w * .5f, y + h * .42f, 64.f * k);
            if (w > 200.f) c.text("Your camera is off", x + w * .5f, y + h * .42f + 96.f * k, 15.f, Muted, false, 1);
            call.camera = 0.;
            return;
        }
        // The drawing of you has no fade of its own, so it waits until the screen has arrived.
        if (callUp.value < .97f || c.alpha < .99f) return;
        const LLRect area = c.rect(x, y, w, h);
        gGL.pushUIMatrix();
        gGL.translateUI(F32(area.mLeft), F32(area.mBottom), 0.f);
        const bool drawn = AeloFaceCam::drawYou(area.getWidth(), area.getHeight(), c.alpha) ||
            AeloAvatarPhoto::drawLive(area.getWidth(), area.getHeight(), Zooms[llclamp(call.framing, 0, 2)]);
        gGL.popUIMatrix();
        if (!drawn)
        {
            const F32 k = w / ScreenW;
            c.portrait(gAgentID, me, x + w * .5f, y + h * .42f, 64.f * k);
            if (w > 200.f) c.text("Getting your avatar ready", x + w * .5f, y + h * .42f + 96.f * k, 15.f, Muted, false, 1);
            return;
        }
        if (call.camera <= 0.) call.camera = now;
        if (const F32 on = unit(F32(now - call.camera) / .35f); on < 1.f)
            c.box(x, y, w, h, 0.f, rgb(0x2a2f66, 1.f - on), rgb(0x0b0c17, 1.f - on));
    }
    // A view as the small tile in the corner (t 1) or filling the screen (t 0).
    template <typename Paint> void framed(F32 t, const F32* box, F32 glow, const Paint& paint)
    {
        const F32 x = box[0], y = box[1], w = box[2], h = box[3], inset = 4.f * t;
        if (t > .01f)
        {
            c.shadow(x, y, w, h, .75f * t);
            if (glow > .01f) c.box(x - 3.f, y - 3.f, w + 6.f, h + 6.f, 25.f * t, Accent % (.85f * glow * t));
            c.box(x, y, w, h, 22.f * t, rgb(0x121218));
        }
        {
            const LLLocalClipRect clip(c.rect(x + inset, y + inset, w - inset * 2.f, h - inset * 2.f));
            paint(x + inset, y + inset, w - inset * 2.f, h - inset * 2.f);
        }
        if (t > .01f) c.corners(x + inset, y + inset, w - inset * 2.f, h - inset * 2.f, 18.f * t, rgb(0x121218));
    }
    void controls(F32 fade, bool ready)
    {
        if (fade <= .01f) return;
        const Fade keep(c, fade);
        c.box(14.f, 716.f, 362.f, 98.f, 36.f, rgb(0x32323f, .62f), rgb(0x181820, .8f));
        const bool muted = !LLVoiceClient::getInstance()->getUserPTTState();
        static LLCachedControl<bool> camera(gSavedSettings, "AeloFaceCallCamera", true);
        const bool filming = camera();
        static const char* const Framings[] = {"Face", "Half", "Full"};
        const struct { Sprite icon; AeloIcons::Icon glyph; const char* label; S32 look; std::function<void()> run; } keys[] = {
            {muted ? Sprite::MicOff : Sprite::Mic, AeloIcons::Icon::None, muted ? "Unmute" : "Mute", muted ? 1 : 0, [this]
                {
                    tap();
                    auto* voice = LLVoiceClient::getInstance();
                    voice->setUserPTTState(!voice->getUserPTTState());
                }},
            // Your camera, kept as you left it for the next call.
            {Sprite::Video, AeloIcons::Icon::None, filming ? "Camera" : "Camera off", filming ? 0 : 1, [this, filming]
                {
                    tap();
                    gSavedSettings.setBOOL("AeloFaceCallCamera", !filming);
                }},
            // Flipped, your camera looks the way you do: they see what you see. Each call starts on your face.
            {Sprite::Video, AeloIcons::Icon::SmartCamera, "Flip", call.rear ? 1 : 0, [this] { tap(); call.rear = !call.rear; }},
            {Sprite::Frame, AeloIcons::Icon::None, Framings[llclamp(call.framing, 0, 2)], 0, [this]
                {
                    tap();
                    if (call.rear) note("Flip back to frame yourself");
                    else call.framing = (call.framing + 1) % 3;
                }},
            {Sprite::Bubble, AeloIcons::Icon::None, "Message", 0, [this]
                {
                    tap();
                    call.shown = false;
                    locked = false;
                    messageTo(call.other, call.name);
                }},
            {Sprite::End, AeloIcons::Icon::None, "End", 2, [this] { hangUp(); }}};
        for (S32 i = 0; i < 6; ++i)
        {
            const F32 cx = 45.f + F32(i) * 60.f, cy = 752.f;
            const LLColor4 tint = keys[i].look == 1 ? rgb(0x141418) : Ink;
            c.disc(cx, cy, 25.f, keys[i].look == 2 ? Red : keys[i].look == 1 ? Ink : Ink % .17f);
            if (keys[i].glyph != AeloIcons::Icon::None) c.glyph(keys[i].glyph, cx, cy, 25.f, tint);
            else c.sprite(keys[i].icon, cx, cy, 28.f, tint);
            c.text(keys[i].label, cx, 796.f, 11.5f, Ink % .85f, false, 1);
            if (ready && fade > .6f) c.hit(cx - 30.f, 716.f, 60.f, 98.f, keys[i].run);
        }
    }
    void incomingScreen(F64 now, bool ready)
    {
        themBackdrop(0.f, 0.f, ScreenW, ScreenH);
        const F32 tag = c.measure("FACE CALL", 12.f, true);
        c.sprite(Sprite::Video, 195.f - tag * .5f - 4.f, 94.f, 17.f, Ink % .75f);
        c.text("FACE CALL", 205.f, 94.f, 12.f, Ink % .75f, true, 1);
        c.text(who(), 195.f, 130.f, 32.f, Ink, true, 1, 340.f);
        c.text("is calling you", 195.f, 166.f, 16.f, Ink % .72f, false, 1);
        if (!AeloMotion::reduced())
            for (S32 n = 0; n < 3; ++n)
            {
                // Rings leave the picture while it rings.
                const F32 t = std::fmod(F32(now) * .62f + F32(n) / 3.f, 1.f);
                c.disc(195.f, 380.f, 74.f + t * 74.f, Ink % (.22f * (1.f - t) * (1.f - t)));
            }
        c.light(195.f, 380.f, 340.f, Accent % .22f);
        c.portrait(call.other, who(), 195.f, 380.f, 74.f);
        c.disc(195.f, 636.f, 24.f, Ink % .18f);
        c.sprite(Sprite::Bubble, 195.f, 636.f, 24.f, Ink);
        c.text("Text instead", 195.f, 674.f, 12.5f, Ink % .85f, false, 1);
        c.disc(92.f, 746.f, 35.f, Red);
        c.sprite(Sprite::End, 92.f, 746.f, 40.f, Ink);
        c.text("Decline", 92.f, 798.f, 13.f, Ink, false, 1);
        const F32 beat = AeloMotion::reduced() ? 1.f : 1.f + .045f * std::sin(F32(now) * 5.f);
        c.disc(298.f, 746.f, 35.f * beat, Green);
        c.sprite(Sprite::Video, 298.f, 746.f, 36.f, Ink);
        c.text("Accept", 298.f, 798.f, 13.f, Ink, false, 1);
        if (!ready || call.stage != Stage::Incoming) return;
        c.hit(155.f, 606.f, 80.f, 82.f, [this] { decline(true); });
        c.hit(48.f, 702.f, 88.f, 110.f, [this] { decline(false); });
        c.hit(254.f, 702.f, 88.f, 110.f, [this] { answer(); });
    }
    void outgoingScreen(F64 now, bool ready)
    {
        youView(0.f, 0.f, ScreenW, ScreenH, now);
        c.box(0.f, 0.f, ScreenW, 250.f, 0.f, Black % .55f, Black % 0.f);
        c.text(who(), 195.f, 104.f, 30.f, Ink, true, 1, 340.f);
        const std::string state = call.stage == Stage::Ended ? call.outcome
            : now - call.since < 1.3 ? std::string("Face Call\xE2\x80\xA6") : std::string("Ringing\xE2\x80\xA6");
        c.text(state, 195.f, 140.f, 17.f, Ink % .78f, false, 1, 340.f);
        c.box(0.f, 610.f, ScreenW, 234.f, 0.f, Black % 0.f, Black % .55f);
        controls(call.stage == Stage::Ended ? 1.f - unit(F32(now - call.ended) * 3.f) : 1.f, ready);
    }
    void liveScreen(F64 now, bool ready)
    {
        // The larger view goes first; the swap carries each to the other's place.
        const F32 s = ease(unit(swap.value));
        const F32 pip[4] = {262.f, 58.f, 112.f, 164.f}, full[4] = {0.f, 0.f, ScreenW, ScreenH};
        F32 them[4], you[4];
        for (S32 i = 0; i < 4; ++i)
        {
            them[i] = blend(full[i], pip[i], s);
            you[i] = blend(pip[i], full[i], s);
        }
        const auto paintThem = [&] { framed(s, them, call.them, [&](F32 x, F32 y, F32 w, F32 h) { themView(x, y, w, h, call.them, now); }); };
        const auto paintYou = [&] { framed(1.f - s, you, call.you, [&](F32 x, F32 y, F32 w, F32 h) { youView(x, y, w, h, now); }); };
        if (s < .5f) { paintThem(); paintYou(); }
        else { paintYou(); paintThem(); }
        const F32 words = call.stage == Stage::Ended ? 1.f - unit(F32(now - call.ended) * 3.f) : 1.f;
        const std::string timer = call.live > 0. ? duration((call.stage == Stage::Ended ? call.ended : now) - call.live)
            : std::string("Connecting\xE2\x80\xA6");
        // Under their picture sits their name; once they are live it moves up
        // out of their way, as it does when you fill the screen.
        const F32 lit = call.seenLive > 0. ? unit(F32(now - call.seenLive) / .35f) : 0.f;
        const F32 middle = (1.f - s) * (1.f - lit), high = llmax(unit((s - .5f) * 2.f), (1.f - s) * lit);
        if (middle > .01f)
        {
            const Fade under(c, words * middle);
            c.text(who(), 195.f, 466.f, 28.f, Ink, true, 1, 340.f);
            c.text(timer, 195.f, 500.f, 17.f, Ink % .72f, false, 1);
            // Why their camera's picture is not on show, when that is known.
            if (call.stage == Stage::Live && call.live > 0.)
            {
                const char* why = AeloFaceCam::trouble();
                if (!*why) why = AeloFaceCam::themOff() ? "Their camera is off"
                    : AeloFaceCam::themHere() ? "Getting their video\xE2\x80\xA6"
                    : now - call.live > 4. && !AeloAvatarPhoto::nearby(call.other) ? "Live when you're close to each other" : "";
                if (*why) c.text(why, 195.f, 530.f, 13.f, Ink % .5f, false, 1, 340.f);
            }
        }
        if (high > .01f)
        {
            const Fade top(c, words * high);
            c.box(0.f, 0.f, ScreenW, 250.f, 0.f, Black % .5f, Black % 0.f);
            c.text(who(), 140.f, 92.f, 22.f, Ink, true, 1, 220.f);
            c.text(timer, 140.f, 120.f, 15.f, Ink % .75f, false, 1);
        }
        c.box(0.f, 610.f, ScreenW, 234.f, 0.f, Black % 0.f, Black % .45f);
        if (ready && call.stage == Stage::Live)
        {
            const F32* small = s < .5f ? you : them;
            c.hit(small[0], small[1], small[2], small[3], [this] { tap(); call.swapped = !call.swapped; });
        }
        controls(words, ready);
        if (call.stage == Stage::Ended)
        {
            const Fade fade(c, unit(F32(now - call.ended) * 4.f));
            const F32 w = c.measure(call.outcome, 15.f) + 40.f;
            c.box(195.f - w * .5f, 600.f, w, 44.f, 22.f, rgb(0x101016, .82f));
            c.text(call.outcome, 195.f, 622.f, 15.f, Ink, false, 1);
        }
    }
    // The call's own screen, over everything else on the phone, the lock screen too.
    void callScreen(F64 now)
    {
        const F32 up = unit(callUp.value);
        if (call.stage == Stage::None || up <= .004f) return;
        const F32 grow = .94f + .06f * ease(up);
        const Fade fade(c, unit(up * 1.6f));
        const Shift place(c, 195.f * (1.f - grow), 422.f * (1.f - grow), grow);
        const bool ready = up > .6f && call.shown;
        if (ready)
        {
            // Nothing under the call is pressed; the bottom edge puts the call aside.
            c.hit(0.f, 0.f, ScreenW, 812.f, [] {});
            if (call.stage != Stage::Incoming) c.hit(0.f, 812.f, ScreenW, 32.f, [this] { tap(); call.shown = false; });
        }
        if (call.stage == Stage::Incoming || (call.stage == Stage::Ended && !call.out && !call.answered)) incomingScreen(now, ready);
        else if (call.stage == Stage::Outgoing || (call.stage == Stage::Ended && call.out && call.live <= 0.)) outgoingScreen(now, ready);
        else liveScreen(now, ready);
    }

    void faceCallApp()
    {
        title("Face Call");
        if (hidesNames()) { quiet("Hidden right now", "Names are restricted for the moment."); return; }
        const std::string label = "New Face Call";
        const F32 left = 195.f - (30.f + c.measure(label, 16.5f, true)) * .5f;
        c.box(20.f, 132.f, 350.f, 50.f, 16.f, rgb(0x41de89), rgb(0x1fae52));
        c.sprite(Sprite::Video, left + 12.f, 157.f, 28.f, Ink);
        c.text(label, left + 30.f, 157.f, 16.5f, Ink, true);
        c.hit(20.f, 132.f, 350.f, 50.f, [this] { tap(); pick(Pick::Call); });
        c.text("ONLINE", 34.f, 212.f, 12.f, Muted, true);
        S32 placed = 0;
        for (const auto& entry : friends)
        {
            if (!entry.online || placed >= 5) break;
            const F32 cx = 50.f + F32(placed++) * 72.5f, cy = 258.f;
            c.portrait(entry.id, entry.name, cx, cy, 27.f);
            c.disc(cx + 19.f, cy + 19.f, 11.5f, Black);
            c.disc(cx + 19.f, cy + 19.f, 9.5f, Green);
            c.sprite(Sprite::Video, cx + 19.f, cy + 19.f, 12.f, Ink);
            c.text(entry.name.substr(0, entry.name.find(' ')), cx, cy + 44.f, 11.5f, Ink % .85f, false, 1, 64.f);
            const LLUUID id = entry.id;
            const std::string name = entry.name;
            c.hit(cx - 34.f, cy - 34.f, 68.f, 88.f, [this, id, name] { placeCall(id, name); });
        }
        if (!placed) c.text("Nobody is online right now", 34.f, 256.f, 15.f, Muted);
        c.text("RECENT", 34.f, 336.f, 12.f, Muted, true);
        readRecents();
        if (recents.empty())
        {
            c.text("No calls yet", 195.f, 430.f, 19.f, Ink, true, 1);
            c.text("Calls you make and get show here.", 195.f, 460.f, 15.f, Muted, false, 1);
            return;
        }
        const F32 first = scrolled(callsScroll, 350.f, 824.f, F32(recents.size()) * 64.f);
        const LLLocalClipRect clip(c.rect(0.f, 350.f, ScreenW, 474.f));
        for (size_t i = 0; i < recents.size(); ++i)
        {
            const Recent& entry = recents[i];
            const F32 y = first + F32(i) * 64.f;
            if (y + 64.f < 350.f || y > 824.f) continue;
            c.portrait(entry.other, entry.name, 44.f, y + 32.f, 21.f);
            c.text(entry.name, 78.f, y + 22.f, 16.5f, entry.missed ? Red : Ink, false, 0, 196.f);
            c.text(detail(entry), 78.f, y + 43.f, 13.5f, Muted, false, 0, 220.f);
            c.text(entry.when, 334.f, y + 22.f, 13.5f, Faint, false, 2);
            c.sprite(Sprite::Video, 362.f, y + 32.f, 22.f, Accent);
            c.box(78.f, y + 63.5f, 312.f, .7f, 0.f, Line);
            const LLUUID id = entry.other;
            const std::string name = entry.name;
            const F32 rowTop = llmax(y, 350.f), rowEnd = llmin(y + 64.f, 824.f);
            c.hit(0.f, rowTop, ScreenW, rowEnd - rowTop, [this, id, name] { placeCall(id, name); });
        }
    }
    void pickPage()
    {
        const bool asks = picking == Pick::Request;
        backBar(asks ? "Wallet" : "Face Call");
        c.text(asks ? "Request L$" : "New Face Call", 195.f, 68.f, 17.f, Ink, true, 1);
        if (hidesNames()) { quiet("Hidden right now", "Names are restricted for the moment."); return; }
        searchBox(104.f);
        // Anyone can be asked for L$; only someone online can take a call.
        size_t count = 0;
        for (const auto& entry : friends) count += (entry.online || asks) && wanted(entry) ? 1 : 0;
        if (!count)
        {
            if (!query.empty()) quiet("Nobody by that name", asks ? "Try fewer letters." : "Only friends who are online show here.");
            else if (asks) quiet("No friends yet", "Friends you add show here.");
            else quiet("Nobody is online", "Friends who are online can take a call.");
            return;
        }
        const F32 first = scrolled(pickScroll, 150.f, 824.f, F32(count) * 62.f);
        const LLLocalClipRect clip(c.rect(0.f, 150.f, ScreenW, 674.f));
        size_t row = 0;
        for (const auto& entry : friends)
        {
            if ((!entry.online && !asks) || !wanted(entry)) continue;
            const F32 y = first + F32(row++) * 62.f;
            if (y + 62.f < 150.f || y > 824.f) continue;
            c.portrait(entry.id, entry.name, 44.f, y + 31.f, 21.f, entry.online ? 1.f : .55f);
            if (entry.online)
            {
                c.disc(59.f, y + 46.f, 6.5f, Black);
                c.disc(59.f, y + 46.f, 4.6f, Green);
            }
            c.text(entry.name, 78.f, y + 22.f, 16.5f, Ink, false, 0, 240.f);
            c.text(entry.online ? "Online" : "Offline", 78.f, y + 43.f, 13.5f, Muted);
            if (asks) c.glyph(AeloIcons::Icon::Forward, 366.f, y + 31.f, 14.f, Faint);
            else c.sprite(Sprite::Video, 358.f, y + 31.f, 26.f, Green);
            c.box(78.f, y + 61.5f, 312.f, .7f, 0.f, Line);
            const LLUUID id = entry.id;
            const std::string name = entry.name;
            const F32 rowTop = llmax(y, 150.f), rowEnd = llmin(y + 62.f, 824.f);
            c.hit(0.f, rowTop, ScreenW, rowEnd - rowTop, [this, asks, id, name]
            {
                if (!asks) { placeCall(id, name); return; }
                tap();
                request(id, name, Page::Pick);
            });
        }
    }

    // ------------------------------------------------------------ one frame
    void paint()
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        static LLCachedControl<S32> sizeChoice(gSavedSettings, "AeloPhoneSize", 1);
        const F32 scale = Scales[llclamp(S32(sizeChoice()), 0, 2)];
        const S32 wide = ll_round(BodyW * scale), tall = ll_round(BodyH * scale);
        if (self->getRect().getWidth() != wide || self->getRect().getHeight() != tall)
        {
            LLRect shape = self->getRect();
            shape.setLeftTopAndSize(shape.mLeft, shape.mTop, wide, tall);
            self->setShape(shape);
            gFloaterView->adjustToFitScreen(self, false);
        }
        c = Canvas();
        c.s = F32(wide) / BodyW;
        c.left = ScreenX * c.s;
        c.top = F32(tall) - ScreenY * c.s;
        c.atlas = atlas.get();
        c.hits = &hits;
        hits.clear();
        wheel = ringsWheel = nullptr;
        // What the lists are searched for: the search box's words, kept while it is away.
        searchAt = -1.f;
        if (say && fieldFor == Field::Search) sought = say->getText();
        if (say && fieldFor == Field::Words && typed.words) *typed.words = say->getText();
        type = Typing();
        std::string seeking = sought;
        LLStringUtil::trim(seeking);
        LLStringUtil::toLower(seeking);
        if (seeking != query)
        {
            query = seeking;
            contactsScroll = pickScroll = mo.feed = mo.list = 0.f;
        }
        slider.setOriginAndSize(0.f, 0.f, 0.f, 0.f);
        if (now >= nextRefresh) refresh(now);
        AeloMoments::watch(now, shown == Moments && !locked);
        if (pressed >= 0 && now >= pressedUntil) pressed = -1;
        track(now);

        // Reduce motion snaps every one of these.
        AeloMotion::step(lock, locked ? 1.f : 0.f, AeloMotion::Feel{200.f, 28.f});
        AeloMotion::step(open, app >= 0 ? 1.f : 0.f, AeloMotion::Feel{230.f, 30.f});
        AeloMotion::step(push, pushed != Page::None ? 1.f : 0.f, AeloMotion::Feel{260.f, 32.f});
        AeloMotion::step(banner, now < bannerUntil ? 1.f : 0.f, AeloMotion::Feel{240.f, 30.f});
        AeloMotion::step(island, inPill() || (playing && !locked) ? 172.f : 122.f, AeloMotion::Feel{240.f, 30.f});
        if (call.stage == Stage::Ended && now - call.ended > 1.6) call.shown = false;
        AeloMotion::step(callUp, call.stage != Stage::None && call.shown ? 1.f : 0.f, AeloMotion::Feel{300.f, 30.f});
        AeloMotion::step(swap, call.swapped ? 1.f : 0.f, AeloMotion::Feel{260.f, 26.f});
        if (call.stage == Stage::Ended && !call.shown && callUp.value < .01f) call = FaceCall();
        S32 mx = 0, my = 0;
        LLUI::getInstance()->getMousePositionLocal(self, &mx, &my);
        AeloMotion::step(hover, self->getLocalRect().pointInRect(mx, my) || down ? 1.f : 0.f);
        if (pushed != Page::None) page = pushed;
        else if (push.value < .01f) page = Page::None;
        if (app < 0 && open.value < .01f) shown = -1;
        if (playing && !AeloMotion::reduced()) spin = std::fmod(spin + AeloMotion::frameSeconds() * 63.f, 360.f);

        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const F32 lockAt = unit(lock.value), o = ease(open.value);
        if (!c.atlas) c.box(-14.f, -14.f, ScreenW + 28.f, ScreenH + 28.f, Corner + 14.f, rgb(0x3c3e46), rgb(0x1b1c21));
        {
            const LLLocalClipRect screen(c.rect(0.f, 0.f, ScreenW, ScreenH));
            wallpaper(1.06f + .05f * lockAt + .05f * o, .1f + .12f * lockAt + .3f * o);
            c.live = !locked && shown < 0;
            homeScreen((1.f - unit(lockAt * 1.4f)) * (1.f - o * .6f), 1.f + .2f * lockAt - .06f * o, now);
            c.live = locked && lockAt > .6f;
            lockScreen(lockAt, now);
            if (shown >= 0 && open.value > .004f)
            {
                // The app grows out of its icon, keeping its own proportions.
                const F32 x = blend(from.x, 0.f, o), y = blend(from.y, 0.f, o), w = blend(from.w, ScreenW, o), h = blend(from.h, ScreenH, o);
                const F32 grown = unit(open.value * 5.f);
                {
                    const Fade fade(c, grown);
                    c.box(x, y, w, h, blend(14.f, Corner, o), Black);
                    const LLLocalClipRect window(c.rect(x, y, w, h));
                    const Shift place(c, x, y, w / ScreenW);
                    const F32 slide = ease(push.value);
                    if (slide < .995f)
                    {
                        const Fade under(c, 1.f - slide * .5f);
                        const Shift aside(c, -slide * 110.f, 0.f);
                        c.live = o > .6f && slide < .4f && !covered();
                        paintApp(shown, now);
                    }
                    if (page != Page::None && slide > .004f)
                    {
                        const LLLocalClipRect arriving(c.rect(ScreenW * (1.f - slide), 0.f, ScreenW * slide, ScreenH));
                        c.box(0.f, 0.f, ScreenW, ScreenH, Corner, Black);
                        const Shift across(c, ScreenW * (1.f - slide), 0.f);
                        c.live = o > .6f && slide >= .4f && !covered();
                        if (page == Page::Thread) threadPage();
                        else if (page == Page::Pick) pickPage();
                        else if (page == Page::Request) requestPage();
                        else if (page >= Page::Compose) momentsPage(now);
                        else cardPage();
                    }
                    if (shown == Moments) momentsOver();
                }
                if (o < .5f) c.appIcon(shown, x, y, w, grown * (1.f - unit((o - .15f) * 3.f)));
            }
            c.live = true;
            callScreen(now);
            statusBar(unit(1.f - lockAt * 2.f));
            pill(now);
            if (shown >= 0) indicator(o);
            else if (lockAt > .5f) indicator(lockAt);
            else if (callUp.value > .5f) indicator(unit(callUp.value));
            if (now < toastUntil)
            {
                const Fade fade(c, unit(F32(toastUntil - now) / .3f));
                const F32 w = c.measure(toast, 14.f) + 32.f;
                c.box(195.f - w * .5f, 724.f, w, 36.f, 18.f, rgb(0x1e1e26, .94f));
                c.text(toast, 195.f, 742.f, 14.f, Ink, false, 1);
            }
        }
        c.art(0.f, 0.f, 952.f, 1880.f, -ScreenX, -ScreenY, BodyW, BodyH);
        if (hover.value > .02f)
        {
            // Puts the phone away. It waits beside the top corner.
            const Fade fade(c, hover.value);
            c.disc(415.f, -21.f, 11.f, rgb(0x16161c, .9f));
            c.glyph(AeloIcons::Icon::Close, 415.f, -21.f, 12.f, Ink);
        }
        c.hit(404.f, -32.f, 22.f, 22.f, [this] { tap(); self->closeFloater(); });

        // The field that holds the words sits inside the painted message box,
        // inside the search box over a list, or where a page of Moments asks.
        const bool settled = open.value > .97f && !locked && callUp.value < .02f;
        const bool typing = settled && shown == Messages && page == Page::Thread && push.value > .97f
            && LLIMModel::getInstance()->findIMSession(chat) != nullptr;
        const bool finding = settled && !typing && shown >= 0 && searchAt >= 0.f
            && (pushed == Page::None ? push.value < .03f : push.value > .97f);
        const bool writing = settled && shown == Moments && type.words
            && (mo.watching ? mo.story.value > .97f : pushed == Page::None ? push.value < .03f : push.value > .97f);
        const Field want = typing ? Field::Message : writing ? Field::Words : finding ? Field::Search : Field::None;
        bool focus = false;
        if (say)
        {
            if (fieldFor != want || (writing && typed.words != type.words))
            {
                // Each use keeps its own words while another has the field.
                if (fieldFor == Field::Message) draft = say->getText();
                if (want != Field::None)
                {
                    say->setMaxTextChars(writing ? type.most : 1000);
                    say->setText(writing ? *type.words : typing ? draft : sought);
                    say->setLabel(LLStringExplicit(writing ? type.label : typing ? "Message" : "Search"));
                    say->setToolTip(LLStringExplicit(writing ? std::string() : typing ? "Type a message, then press Enter" : "Type a name"));
                    const bool unseen = writing && type.card;
                    say->setFgColor(unseen ? LLColor4::transparent : Ink);
                    say->setCursorColor(unseen ? LLColor4::transparent : Accent);
                    // A quote is typed straight away.
                    focus = unseen;
                    if (unseen) say->setCursorToEnd();
                }
                fieldFor = want;
            }
            if (writing) typed = type;
            else typed = Typing();
            const LLRect field = typing ? c.rect(28.f, 787.f, 296.f, 24.f)
                : writing ? c.rect(type.x, type.y - (type.card ? 1.f : 12.f), type.w, type.card ? 3.f : 24.f)
                : c.rect(54.f, searchAt + 6.f, 276.f, 24.f);
            const bool shows = want != Field::None;
            if (shows && say->getRect() != field) say->setShape(field);
            if (say->getVisible() != shows)
            {
                say->setVisible(shows);
                if (typing) say->setFocus(true);
            }
            if (focus) say->setFocus(true);
        }
    }

    // ------------------------------------------------------------ the pointer
    bool onPhone(S32 x, S32 y) const
    {
        const F32 px = F32(x) / c.s, py = (F32(self->getRect().getHeight()) - F32(y)) / c.s;
        return (px >= 24.f && px <= 452.f && py >= 20.f && py <= 898.f) || (px >= 444.f && py <= 30.f);
    }
    void click(S32 x, S32 y)
    {
        for (auto found = hits.rbegin(); found != hits.rend(); ++found)
            if (F32(x) >= found->box.mLeft && F32(x) <= found->box.mRight && F32(y) <= found->box.mTop && F32(y) >= found->box.mBottom)
            {
                const auto run = found->run;   // running it may rebuild the list
                run();
                return;
            }
        const F32 px = F32(x) / c.s - ScreenX, py = (F32(self->getRect().getHeight()) - F32(y)) / c.s - ScreenY;
        if (px > 396.f && py > 226.f && py < 344.f)
        {
            // The side key locks the phone. A call goes on in the pill.
            tap();
            locked = true;
            app = -1;
            pushed = Page::None;
            leaveMoments();
            if (call.stage != Stage::Incoming) call.shown = false;
            return;
        }
        if (px < 0.f || py < 0.f || px > ScreenW || py > ScreenH) return;
        if (locked) { tap(); locked = false; return; }
        if (shown >= 0 && py > 812.f) back();
    }
};

LLFloaterAeloPhone::LLFloaterAeloPhone(const LLSD& key) : LLFloater(key), mImpl(std::make_unique<Impl>())
{
    mImpl->self = this;
}

LLFloaterAeloPhone::~LLFloaterAeloPhone() = default;

bool LLFloaterAeloPhone::postBuild()
{
    mImpl->say = findChild<LLLineEditor>("aurexa_art_preview_phone_say");
    if (mImpl->say) mImpl->say->setCommitCallback([this](LLUICtrl*, const LLSD&) { mImpl->send(); });
    // Put away while a call rings, the classic call window answers it.
    setCloseCallback([this](LLUICtrl*, const LLSD&) { mImpl->putAway(); });
    return true;
}

void LLFloaterAeloPhone::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    auto& m = *mImpl;
    m.nextRefresh = m.nextFriends = 0.;
    m.primed = false;
    m.bannerUntil = 0.;
    if (gSavedSettings.getBOOL("AeloPhoneLockOnOpen"))
    {
        m.locked = true;
        m.lock.snap(1.f);
        m.app = m.shown = -1;
        m.open.snap(0.f);
        m.pushed = m.page = Page::None;
        m.push.snap(0.f);
        m.leaveMoments();
    }
}

void LLFloaterAeloPhone::draw()
{
    if (isMinimized())
    {
        LLFloater::draw();
        return;
    }
    mImpl->paint();
    LLFloater::draw();
}

bool LLFloaterAeloPhone::handleMouseDown(S32 x, S32 y, MASK mask)
{
    auto& m = *mImpl;
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (m.say && m.say->getVisible() && m.say->getRect().pointInRect(x, y)) return LLFloater::handleMouseDown(x, y, mask);
    if (!m.onPhone(x, y)) return false;
    setFrontmost(true);
    gFocusMgr.setMouseCapture(this);
    m.down = true;
    m.dragging = false;
    m.sliding = m.slider.getWidth() > 1.f && F32(x) >= m.slider.mLeft - 8.f && F32(x) <= m.slider.mRight + 8.f
        && F32(y) <= m.slider.mTop && F32(y) >= m.slider.mBottom;
    m.downX = x;
    m.downY = y;
    localPointToScreen(x, y, &m.lastX, &m.lastY);
    if (m.sliding) handleHover(x, y, mask);
    return true;
}

bool LLFloaterAeloPhone::handleHover(S32 x, S32 y, MASK mask)
{
    auto& m = *mImpl;
    if (!m.down) return m.onPhone(x, y) ? LLFloater::handleHover(x, y, mask) : false;
    if (m.sliding)
    {
        gSavedSettings.setF32("AudioLevelMusic", unit((F32(x) - m.slider.mLeft) / llmax(1.f, m.slider.getWidth())));
        return true;
    }
    // A press that travels carries the phone to a new spot.
    S32 sx = 0, sy = 0;
    localPointToScreen(x, y, &sx, &sy);
    if (!m.dragging && (std::abs(x - m.downX) > 6 || std::abs(y - m.downY) > 6)) m.dragging = true;
    if (m.dragging) translate(sx - m.lastX, sy - m.lastY);
    m.lastX = sx;
    m.lastY = sy;
    return true;
}

bool LLFloaterAeloPhone::handleMouseUp(S32 x, S32 y, MASK mask)
{
    auto& m = *mImpl;
    if (!m.down) return LLFloater::handleMouseUp(x, y, mask);
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    const bool moved = m.dragging, slid = m.sliding;
    m.down = m.dragging = m.sliding = false;
    if (moved) gFloaterView->adjustToFitScreen(this, false);
    else if (!slid) m.click(x, y);
    // A press on the page must not take the words away from the message box.
    if (m.say && m.say->getVisible() && (m.fieldFor == Impl::Field::Message || (m.fieldFor == Impl::Field::Words && m.typed.card)))
        m.say->setFocus(true);
    return true;
}

bool LLFloaterAeloPhone::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    auto& m = *mImpl;
    if (!m.onPhone(x, y)) return false;
    const F32 at = (F32(getRect().getHeight()) - F32(y)) / m.c.s - ScreenY;
    if (m.covered()) return true;
    if (m.ringsWheel && at >= m.ringsTop && at < m.ringsEnd) *m.ringsWheel += F32(clicks) * 46.f;
    else if (m.wheel) *m.wheel += m.wheelSign * F32(clicks) * 46.f;
    return true;
}

bool LLFloaterAeloPhone::handleKeyHere(KEY key, MASK mask)
{
    auto& m = *mImpl;
    if (key == KEY_ESCAPE && mask == MASK_NONE)
    {
        // Out of a call's screen, out of the page, out of the app, then away.
        if (m.call.stage != Impl::Stage::None && m.call.stage != Impl::Stage::Incoming && m.call.shown && m.callUp.value > .5f)
            m.call.shown = false;
        else if (m.shown >= 0 && m.app >= 0) m.back();
        else closeFloater();
        return true;
    }
    // The arrows turn the pages of a story, unless a reply is being written.
    if (mask == MASK_NONE && m.app == Moments && m.mo.watching && m.mo.sheet == Impl::Sheet::None && (key == KEY_LEFT || key == KEY_RIGHT)
        && !(m.say && m.say->hasFocus()))
    {
        m.turnStory(key == KEY_RIGHT);
        return true;
    }
    // The amount of a payment request can be typed as well as pressed.
    if (mask == MASK_NONE && m.app >= 0 && m.pushed == Page::Request && m.push.value > .9f)
    {
        if (key >= '0' && key <= '9') { m.press(S32(key - '0')); return true; }
        if (key == KEY_BACKSPACE) { m.press(-1); return true; }
        if (key == KEY_RETURN) { m.sendRequest(); return true; }
    }
    return LLFloater::handleKeyHere(key, mask);
}

namespace AeloPhoneCall
{
void ring(LLFloater* window, const LLSD& invite)
{
    static LLCachedControl<bool> rings(gSavedSettings, "AeloPhoneRing", true);
    if (!window || !rings() || EInstantMessage(invite["type"].asInteger()) != IM_SESSION_P2P_INVITE) return;
    // Only a Face Call rings on the phone: a call from someone Aelo says can
    // take them. The classic window waits out of sight while Aelo is asked,
    // four seconds at most, and comes back for any other call or if the phone
    // cannot open. An open phone finds the call on its next frame.
    const LLUUID caller = invite["caller_id"].asUUID();
    if (FaceCallReach::of(caller) == FaceCallReach::Answer::No) return;
    window->setVisible(false);
    const F64 until = LLFrameTimer::getElapsedSeconds() + 4.;
    doOnIdleRepeating([handle = window->getHandle(), caller, until]
    {
        auto* waiting = handle.get();
        if (!waiting) return true;   // answered, turned down or gone
        const auto answer = FaceCallReach::of(caller);
        if (answer == FaceCallReach::Answer::Asking && LLFrameTimer::getElapsedSeconds() < until) return false;
        if (answer == FaceCallReach::Answer::Yes)
        {
            if (const auto* phone = LLFloaterReg::findInstance("aelo_phone"); phone && phone->getVisible()) return true;
            if (LLFloaterReg::showInstance("aelo_phone", LLSD(), false)) return true;
        }
        waiting->setVisible(true);
        return true;
    });
}
}
