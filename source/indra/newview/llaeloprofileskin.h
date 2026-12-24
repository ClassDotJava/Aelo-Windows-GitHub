/** A profile wears the colours of its own background, whatever the viewer's
 * theme is: words, cards, buttons and boxes all come from the picture.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaeloprofilecolors.h"
#include "llaurexaglass.h"
#include "llaurexaoverhead.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h"
#include "llaurexathemepalette.h"
#include "llaeloappearance.h"
#include "llaelocraftedlayout.h"
#include "llaeloeditoriallayout.h"
#include "llaelopixelblushart.h"
#include "llaelopremiumatelier.h"
#include "llaelopremiumreference.h"
#include "llaeloreferenceheader.h"
#include "llaelostandardtheme.h"
#include "llimage.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "lluicolortable.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <map>
#include <string>
#include <vector>

namespace AeloProfileSkin
{
// The painting behind a whole profile (llaelodecorationart.cpp). It comes
// online the first time somebody wears it, so it can be missing for a moment.
struct Painting
{
    LLPointer<LLViewerTexture> texture;
    F32 u = 1.f, v = 1.f;
    S32 width = 0, height = 0;
};
Painting painting(const char* file);
// The small things that drift through that set's own scene.
void specks(std::string_view card, const LLRect& area, F32 alpha);
// The card as one flat picture: a small poster of a painted set, or what
// somebody uploaded. And a few dots of that, to take its colours from. Both
// are empty until it has arrived (llaurexashop.cpp).
LLUIImagePtr picture(const std::string& card, F32 pixels);
LLPointer<LLImageRaw> uploaded(const std::string& card);
// The equipped name tag, flat on a profile (llaurexashop.cpp).
bool nameTag(const LLUUID& avatar, const LLRect& rect, F32 alpha);

struct Skin
{
    bool on = false;
    std::string card;
    const char* file = nullptr; // the painting, for the sets that have one
    AeloStandard::Look look;
};

inline Skin make(const std::string& card, const char* file, const LLColor4& paper, const LLColor4& text, const LLColor4& accent)
{
    using namespace AeloStandard;
    static constexpr Craft dusk{"profile_dusk", "", 0x15161C, 0, 0, Trim::Line, Tools::Line, AeloAppearance::Shape::Rounded};
    static constexpr Craft dawn{"profile_dawn", "", 0xF6F4F6, 0, 0, Trim::Line, Tools::Line, AeloAppearance::Shape::Rounded};
    Skin skin;
    skin.on = true;
    skin.card = card;
    skin.file = file;
    skin.look = derive(paper, text, accent, 14.f, AeloAppearance::luminance(paper) > .5f ? dawn : dusk);
    skin.look.head = skin.look.surface;
    skin.look.trim = skin.look.accent;
    return skin;
}

// The same steps as design/decoration-painted-2026/sets/backdrop.py: a pale
// picture gets pale paper and dark words, a dark one dark paper.
inline Skin read(const std::string& card, const LLImageRaw& raw)
{
    const S32 parts = raw.getComponents(), count = S32(raw.getWidth()) * raw.getHeight();
    const U8* data = raw.getData();
    struct Dot { F32 r, g, b, light, life; };
    std::vector<Dot> dots;
    if (data && parts >= 3)
        for (S32 i = 0, step = llmax(1, count / 4096); i < count; i += step)
        {
            const U8* p = data + size_t(i) * parts;
            if (parts == 4 && p[3] < 128) continue;
            const F32 r = p[0] / 255.f, g = p[1] / 255.f, b = p[2] / 255.f;
            dots.push_back({r, g, b, .299f * r + .587f * g + .114f * b, llmax(r, g, b) - llmin(r, g, b)});
        }
    if (dots.size() < 16)
        return make(card, nullptr, LLColor4(.10f, .10f, .13f, 1.f), LLColor4(.96f, .96f, .98f, 1.f), LLColor4(.76f, .78f, .92f, 1.f));
    const auto average = [](std::vector<Dot>& from, size_t first)
    {
        std::sort(from.begin(), from.end(), [](const Dot& a, const Dot& b) { return a.life < b.life; });
        LLColor4 sum(0.f, 0.f, 0.f, 0.f);
        for (size_t i = first; i < from.size(); ++i) sum += LLColor4(from[i].r, from[i].g, from[i].b, 1.f);
        const F32 n = llmax(1.f, sum.mV[3]);
        return LLColor4(sum.mV[0] / n, sum.mV[1] / n, sum.mV[2] / n, 1.f);
    };
    std::sort(dots.begin(), dots.end(), [](const Dot& a, const Dot& b) { return a.light < b.light; });
    const bool pale = dots[dots.size() / 2].light > .60f;
    const size_t cut = dots.size() * 45 / 100;
    std::vector<Dot> part(pale ? dots.end() - cut : dots.begin(), pale ? dots.end() : dots.begin() + cut);
    F32 hue = 0.f, strength = 0.f, light = 0.f;
    average(part, part.size() / 2).calcHSL(&hue, &strength, &light);
    LLColor4 paper(0.f, 0.f, 0.f, 1.f), text(paper), accent(paper);
    F32 lively = 0.f, unused = 0.f;
    average(dots, dots.size() * 85 / 100).calcHSL(&lively, &unused, &light);
    if (pale)
    {
        // Orange turns brown when it is dark enough for words: rose instead.
        if (lively < 48.f / 360.f || lively > 350.f / 360.f) lively = 346.f / 360.f;
        paper.setHSL(hue, llclamp(strength, .25f, .72f), .935f);
        text.setHSL(hue, llclamp(strength, .20f, .45f), .15f);
        accent.setHSL(lively, .62f, .44f);
    }
    else
    {
        paper.setHSL(hue, llclamp(strength, .14f, .52f), .135f);
        text.setHSL(hue, .5f, .97f);
        accent.setHSL(lively, .80f, .72f);
    }
    return make(card, nullptr, paper, text, accent);
}

// What this person's profile wears now, or nothing without a background.
inline const Skin& of(const LLUUID& avatar)
{
    static const Skin none;
    static std::map<std::string, Skin> known;
    if (avatar.isNull() || !gSavedSettings.getBOOL("AurexaProfileDecorations")) return none;
    const std::string card = AurexaShop::equipped(avatar)["card"].asString();
    if (card.empty()) return none;
    if (const auto found = known.find(card); found != known.end()) return found->second;
    if (known.size() > 256) known.clear();
    constexpr std::string_view suffix("_card");
    if (card.size() > suffix.size() && std::string_view(card).ends_with(suffix))
    {
        const std::string_view set(card.data(), card.size() - suffix.size());
        const auto row = std::lower_bound(AeloProfileColors::rows.begin(), AeloProfileColors::rows.end(), set,
            [](const AeloProfileColors::Row& a, std::string_view b) { return a.id < b; });
        if (row != AeloProfileColors::rows.end() && row->id == set)
            return known[card] = make(card, row->file, AeloAppearance::rgb(row->paper), AeloAppearance::rgb(row->text),
                AeloAppearance::rgb(row->accent));
    }
    const auto dots = uploaded(card);
    if (dots.isNull()) return none;
    return known[card] = read(card, *dots);
}

// The skin things are being drawn in now, if any.
inline const Skin* wearing = nullptr;

// While this lives, everything is drawn as a plain Aelo theme made from the
// skin. It only spans one draw, and puts the viewer's own theme back.
class Wear
{
public:
    explicit Wear(const Skin& skin) : mOn(skin.on)
    {
        if (!mOn) return;
        const auto& look = skin.look;
        mBefore = wearing;
        wearing = &skin;
        std::swap(mTheme, AurexaGlass::previewTheme);
        AurexaGlass::previewTheme = look.dark ? "aelo_midnight" : "aelo_daylight";
        std::swap(mPack, AurexaGlass::drawPackSurface);
        std::swap(mKey, AurexaGlass::drawPackDockKey);
        std::swap(mAtelier, AeloAtelier::active);
        std::swap(mReference, AeloReference::active);
        std::swap(mHeader, AeloReferenceHeader::active);
        std::swap(mCrafted, AeloCrafted::active);
        std::swap(mPixels, AeloPixelBlush::active);
        std::swap(mEditorial, AeloEditorial::active);
        mLook = AeloStandard::look;
        AeloStandard::look = look;
        mTokens = AeloAppearance::tokens;
        auto& tokens = AeloAppearance::tokens;
        tokens.glassBackdrop = tokens.premium = false;
        tokens.dark = look.dark;
        tokens.radius = look.radius;
        tokens.themeShape = look.control;
        tokens.surface = look.surface;
        tokens.ink = look.ink;
        tokens.muted = look.muted;
        tokens.accent = look.accent;
        tokens.onAccent = look.onAccent;
        tokens.edge = look.rim;
        auto& page = palette();
        mPage = {page.surface, page.frame, page.text, page.muted, page.accent};
        page.surface = look.surface;
        page.frame = AurexaProfileDraw::mix(look.line, look.rim, .5f);
        page.text = look.ink;
        page.muted = look.muted;
        page.accent = look.accent;
        const std::array<LLColor4, names.size()> next{look.surface, look.ink, look.muted, look.accent, look.onAccent, look.accent,
            look.surface, page.frame, look.ink, look.accent};
        auto& table = LLUIColorTable::instance();
        for (size_t i = 0; i < names.size(); ++i)
        {
            mColors[i] = table.getColor(names[i]).get();
            table.setColor(names[i], next[i]);
        }
    }
    ~Wear()
    {
        if (!mOn) return;
        auto& table = LLUIColorTable::instance();
        for (size_t i = 0; i < names.size(); ++i) table.setColor(names[i], mColors[i]);
        auto& page = palette();
        page.surface = mPage[0];
        page.frame = mPage[1];
        page.text = mPage[2];
        page.muted = mPage[3];
        page.accent = mPage[4];
        AeloAppearance::tokens = mTokens;
        AeloStandard::look = mLook;
        std::swap(mEditorial, AeloEditorial::active);
        std::swap(mPixels, AeloPixelBlush::active);
        std::swap(mCrafted, AeloCrafted::active);
        std::swap(mHeader, AeloReferenceHeader::active);
        std::swap(mReference, AeloReference::active);
        std::swap(mAtelier, AeloAtelier::active);
        std::swap(mKey, AurexaGlass::drawPackDockKey);
        std::swap(mPack, AurexaGlass::drawPackSurface);
        std::swap(mTheme, AurexaGlass::previewTheme);
        wearing = mBefore;
    }
    Wear(const Wear&) = delete;
    Wear& operator=(const Wear&) = delete;

private:
    // The words and boxes on the older pages read these by name.
    static constexpr std::array<const char*, 10> names{"AurexaControl", "AurexaText", "AurexaMuted", "AurexaSelected", "AurexaSelectedInk",
        "AurexaFocus", "AurexaOrbitSurface", "AurexaOrbitFrame", "AurexaOrbitText", "AurexaOrbitAccent"};
    static AurexaThemePalette::Palette& palette() { return const_cast<AurexaThemePalette::Palette&>(AurexaThemePalette::current()); }

    bool mOn = false;
    const Skin* mBefore = nullptr;
    std::string mTheme;
    decltype(AurexaGlass::drawPackSurface) mPack = nullptr;
    decltype(AurexaGlass::drawPackDockKey) mKey = nullptr;
    decltype(AeloAtelier::active) mAtelier = nullptr;
    decltype(AeloReference::active) mReference = nullptr;
    decltype(AeloReferenceHeader::active) mHeader = nullptr;
    AeloCrafted::Theme mCrafted = AeloCrafted::Theme::None;
    bool mPixels = false, mEditorial = false;
    AeloStandard::Look mLook;
    AeloAppearance::Tokens mTokens;
    std::array<LLColor4, 5> mPage;
    std::array<LLColor4, names.size()> mColors;
};

// A colour laid over part of a rounded sheet. It may change on the way down,
// as long as that part stays clear of the sheet's own corners.
inline void shade(const LLRect& sheet, F32 radius, S32 top, S32 bottom, const LLColor4& upper, const LLColor4& lower)
{
    LLRect band(sheet.mLeft, llmin(top, sheet.mTop), sheet.mRight, llmax(bottom, sheet.mBottom));
    if (band.getHeight() <= 0 || band.getWidth() <= 0) return;
    const LLLocalClipRect clip(band);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const S32 reach = llceil(radius);
    const bool corners = band.mTop > sheet.mTop - reach || band.mBottom < sheet.mBottom + reach;
    // Only the sheet's corners are round: the clip cuts the others off.
    if (corners && band.mTop < sheet.mTop) band.mTop += reach;
    if (corners && band.mBottom > sheet.mBottom) band.mBottom -= reach;
    AurexaProfileDraw::rounded(band, corners ? radius : 0.f, upper, lower);
}

// The whole sheet: paper, then the painting, dot for dot as it was painted.
// Under a banner it starts at the banner's lower edge, so none of it is
// hidden and none of it has to be blown up.
inline void backdrop(const Skin& skin, const LLRect& sheet, F32 radius, S32 from, F32 strength)
{
    if (sheet.getWidth() < 8 || sheet.getHeight() < 8) return;
    const auto& paper = skin.look.surface;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AurexaProfileDraw::rounded(sheet, radius, paper, paper);
    LLRect area(sheet);
    area.mTop = llclamp(from, sheet.mBottom + 8, sheet.mTop);
    const auto lay = [&](LLTexture* texture, const LLRectf& whole, S32 width, S32 height, F32 alpha)
    {
        auto part = AurexaProfileDraw::clippedCover(whole, width, height, area.getWidth(), area.getHeight());
        LLRect shape(area);
        if (area.mTop < sheet.mTop)
        {
            // Square under the banner: the round corners are cut off there.
            const S32 reach = llceil(radius);
            part.mTop += (part.mTop - part.mBottom) * F32(reach) / F32(area.getHeight());
            shape.mTop += reach;
        }
        const LLLocalClipRect clip(area);
        const auto light = LLColor4::white % alpha;
        AurexaProfileDraw::rounded(shape, radius, light, light, texture, part);
    };
    const auto art = skin.file ? painting(skin.file) : Painting();
    const F32 shown = skin.file ? llclamp(AeloStandard::glide(skin.file, AeloFluid::Part::Show, art.texture.notNull() ? 1.f : 0.f), 0.f, 1.f) : 0.f;
    // The small poster stands in until the painting has arrived.
    if (shown < 1.f)
        if (const auto poster = picture(skin.card, F32(area.getWidth()) * area.getHeight()))
            lay(poster->getImage(), poster->getClipRegion(), poster->getWidth(), poster->getHeight(), strength);
    if (shown > 0.f && art.texture.notNull())
        lay(art.texture.get(), LLRectf(0.f, art.v, art.u, 0.f), art.width, art.height, shown * strength);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    specks(skin.card, area, strength);
}

// Where a name stands on its equipped name tag, and in what ink.
struct Plate
{
    LLRect box;
    S32 text = 0, middle = 0, room = 0;
    bool light = false;
    LLColor4 ink;
};
constexpr S32 plateHeight = 48;
inline bool plate(const LLUUID& avatar, S32 left, S32 middle, S32 words, S32 most, Plate& to)
{
    // It gets a little smaller where there is less room, down to a point.
    const S32 high = llmin(plateHeight, most / 4);
    if (high < 36 || !AurexaShop::nameTagEquipped(avatar)) return false;
    // The same proportions as over somebody's head.
    const auto pad = AurexaShop::nameTagInsets(avatar);
    const F32 k = F32(high) / F32(AurexaChat::namePlateHeight);
    const S32 before = ll_round(F32(pad[0]) * k), after = ll_round(F32(pad[2]) * k);
    const S32 width = llclamp(words + before + after + 2, 4 * high, most);
    // The name keeps its place, and the artwork is laid around it.
    const S32 top = middle + ll_round(.5f * (F32(high) + F32(pad[1] - pad[3]) * k));
    to.box = LLRect(left, top, left + width, top - high);
    to.middle = middle;
    to.room = width - before - after;
    to.text = left + before + llmax(0, (to.room - words) / 2);
    to.light = AurexaShop::nameTagLightSurface(avatar);
    to.ink = to.light ? LLColor4(.09f, .10f, .12f, 1.f) : LLColor4(1.f, .97f, 1.f, 1.f);
    return true;
}

// The colour of somebody's role on their name tag, readable on this paper.
inline LLColor4 roleInk(const LLUUID& avatar, const LLColor4& fallback, const LLColor4& paper)
{
    const auto hex = AurexaShop::roleStyle(avatar)["color"].asString();
    if (hex.size() != 7 || hex[0] != '#' || hex.find_first_not_of("0123456789abcdefABCDEF", 1) != std::string::npos) return fallback;
    return AeloAppearance::readable(AeloAppearance::rgb(U32(std::strtoul(hex.c_str() + 1, nullptr, 16))), paper, 4.5f);
}
}
