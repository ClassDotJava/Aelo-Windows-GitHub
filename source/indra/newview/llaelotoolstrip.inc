// SPDX-License-Identifier: LGPL-2.1-only
// Tools by drag and drop on every HUD. The round layouts and the premium
// themes have docks. A Signature HUD is one painting, so a tool dropped on it
// becomes one more thing of that painting. The HUD says where its artwork has
// room and paints each tool there itself (llaelotoolseats.inc); this file
// keeps the list, follows the pointer and times what a landing throws. The
// rules are in llaelotoolstrippolicy.h.
namespace AeloStripDraw
{
struct Skin { U32 plate, edge, ink, warm; F32 round, solid; };

// Each Signature HUD's own colours, taken from its artwork. edge 0 means the
// theme that is on.
inline Skin skin(std::string_view theme)
{
    struct Row { std::string_view id; Skin skin; };
    static constexpr Row rows[] = {
        {"graffiti",    {0x14121a, 0xffe11a, 0xfffaf2, 0xff3d9a, .28f, .94f}},
        {"switchboard", {0x17130f, 0xb98a4e, 0xfff0d6, 0xffb048, 1.f, .95f}},
        {"papercraft",  {0xfff1d5, 0x172744, 0x172744, 0xa13324, .22f, .97f}},
        {"ghostlight",  {0x040f19, 0x97f5e9, 0xf2fffa, 0xebca87, 1.f, .80f}},
        {"typeset",     {0xf3ead7, 0x16130f, 0x16130f, 0xc7372f, .06f, .98f}},
        {"drift",       {0xf7f7fa, 0xd8dae1, 0x202e58, 0x4a63c8, .5f, .92f}},
        {"chroma",      {0xfffcfa, 0xdcdbe3, 0x19181e, 0xff4d6d, 1.f, .95f}},
        {"frequency",   {0x0c1017, 0x61e6ff, 0xf4f8ff, 0xffb666, .3f, .94f}},
        {"murmur", {0x111112, 0x57534F, 0xF2EEE5, 0xE85A40, 0.10f, .96f}},
        {"thorn", {0x0B0A0B, 0x5A5049, 0xF1E9DC, 0xEC4A4D, 0.17f, .96f}},
        {"vesper", {0x0C0B0F, 0x55505D, 0xEFECF1, 0xBDAFD8, 0.43f, .96f}},
        {"seam", {0x0D0C0D, 0x5B5450, 0xF0ECE4, 0xDE6060, 0.14f, .96f}},
        {"void", {0x07040F, 0x574C78, 0xF4F0FC, 0xB49AFF, 0.30f, .96f}},
        {"paradox", {0xFBF9FF, 0xB7A8EC, 0x1F1747, 0x6A4FD0, 0.60f, .96f}},
        {"mono",        {0x0a0a0c, 0xb8b9be, 0xf9f9fa, 0xf9f9fa, .18f, .96f}},
        {"rift",        {0x120e2b, 0xaa8dff, 0xf7f5ff, 0x94e9ff, 1.f, .92f}},
        {"wildcard",    {0x10142c, 0xe0b45a, 0xfff2cf, 0xf4d28f, .2f, .95f}},
        {"trace",       {0x020a07, 0x23493a, 0xeafff5, 0xc5a4ff, .08f, .95f}},
    };
    for (const auto& row : rows)
        if (row.id == theme) return row.skin;
    return {0, 0, 0, 0, .3f, .94f};
}

inline void quad(F32 cx, F32 cy, F32 halfW, F32 halfH, F32 angle, const LLColor4& color)
{
    const F32 c = std::cos(angle), s = std::sin(angle);
    const auto corner = [&](F32 u, F32 v) { gGL.vertex2f(cx + c * u * halfW - s * v * halfH, cy + s * u * halfW + c * v * halfH); };
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    corner(-1.f, -1.f); corner(1.f, -1.f); corner(1.f, 1.f);
    corner(-1.f, -1.f); corner(1.f, 1.f); corner(-1.f, 1.f);
    gGL.end();
}

inline void disc(F32 cx, F32 cy, F32 r, const LLColor4& color)
{
    constexpr S32 sides = 14;
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    for (S32 i = 0; i < sides; ++i)
    {
        const F32 a = F_TWO_PI * F32(i) / sides, b = F_TWO_PI * F32(i + 1) / sides;
        gGL.vertex2f(cx, cy);
        gGL.vertex2f(cx + std::cos(a) * r, cy + std::sin(a) * r);
        gGL.vertex2f(cx + std::cos(b) * r, cy + std::sin(b) * r);
    }
    gGL.end();
}

// An outline two points thick: a ring with many sides, a frame with four.
inline void loop(F32 cx, F32 cy, F32 r, S32 sides, F32 turn, const LLColor4& color)
{
    const F32 inner = llmax(0.f, r - 1.f), outer = r + 1.f;
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    for (S32 i = 0; i < sides; ++i)
    {
        const F32 a = turn + F_TWO_PI * F32(i) / sides, b = turn + F_TWO_PI * F32(i + 1) / sides;
        const F32 ax = std::cos(a), ay = std::sin(a), bx = std::cos(b), by = std::sin(b);
        gGL.vertex2f(cx + ax * inner, cy + ay * inner); gGL.vertex2f(cx + ax * outer, cy + ay * outer); gGL.vertex2f(cx + bx * outer, cy + by * outer);
        gGL.vertex2f(cx + ax * inner, cy + ay * inner); gGL.vertex2f(cx + bx * outer, cy + by * outer); gGL.vertex2f(cx + bx * inner, cy + by * inner);
    }
    gGL.end();
}

inline void star(F32 cx, F32 cy, F32 r, F32 angle, const LLColor4& color)
{
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    for (S32 i = 0; i < 8; ++i)
    {
        const F32 a = angle + F_TWO_PI * F32(i) / 8.f, b = angle + F_TWO_PI * F32(i + 1) / 8.f;
        const F32 ra = i % 2 ? r * .34f : r, rb = i % 2 ? r : r * .34f;
        gGL.vertex2f(cx, cy);
        gGL.vertex2f(cx + std::cos(a) * ra, cy + std::sin(a) * ra);
        gGL.vertex2f(cx + std::cos(b) * rb, cy + std::sin(b) * rb);
    }
    gGL.end();
}

// An almond with a point at each end, lying along its angle.
inline void leaf(F32 cx, F32 cy, F32 size, F32 angle, const LLColor4& color)
{
    constexpr S32 sides = 12;
    const F32 c = std::cos(angle), s = std::sin(angle), longWay = size * .95f, wide = size * .42f;
    const auto rim = [&](S32 i) {
        const F32 a = F_TWO_PI * F32(i) / sides, u = std::cos(a) * longWay, v = std::sin(a) * std::abs(std::sin(a)) * wide;
        gGL.vertex2f(cx + c * u - s * v, cy + s * u + c * v);
    };
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv(color.mV);
    for (S32 i = 0; i < sides; ++i)
    {
        gGL.vertex2f(cx, cy);
        rim(i);
        rim(i + 1);
    }
    gGL.end();
}

inline void piece(AeloDropFx::Shape shape, F32 x, F32 y, F32 size, F32 angle, const LLColor4& color)
{
    using Shape = AeloDropFx::Shape;
    switch (shape)
    {
    case Shape::Dot: disc(x, y, size, color); break;
    case Shape::Square: quad(x, y, size * .5f, size * .5f, angle, color); break;
    case Shape::Streak: quad(x, y, size * .5f, 1.f, angle, color); break;
    case Shape::Ring: loop(x, y, size, 40, 0.f, color); break;
    case Shape::Star: star(x, y, size, angle, color); break;
    case Shape::Card: quad(x, y, size * .5f, size * .7f, angle, color); break;
    case Shape::Bar: quad(x, y, 1.5f, size * .5f, angle, color); break;
    case Shape::Frame: loop(x, y, size * 1.4142f, 4, F_PI * .25f, color); break;
    case Shape::Heart: // two lobes over a point; it stays upright
        disc(x - size * .45f, y + size * .25f, size * .5f, color);
        disc(x + size * .45f, y + size * .25f, size * .5f, color);
        quad(x, y - size * .12f, size * .64f, size * .64f, F_PI * .25f, color);
        break;
    case Shape::Leaf: leaf(x, y, size, angle, color); break;
    }
}
}

std::string Orbit::stripTheme() const
{
    return mTraceActive ? "trace" : mRiftActive ? "rift" : mWildCardActive ? "wildcard" : mWorld ? mWorldId : std::string();
}

void Orbit::loadStrip()
{
    mStripTools.clear();
    mSeatLanded.clear();
    const LLSD all = gSavedPerAccountSettings.getLLSD("AeloToolStrips");
    const LLSD saved = all.has(mStripTheme) ? all[mStripTheme] : LLSD();
    const LLSD list = saved["tools"];
    for (auto it = list.beginArray(); it != list.endArray() && S32(mStripTools.size()) < AeloToolStrip::kMost; ++it)
    {
        const auto name = it->asString();
        if (toolAvailable(name) && std::find(mStripTools.begin(), mStripTools.end(), name) == mStripTools.end())
            mStripTools.push_back(name);
    }
    ++mStripRevision;
}

void Orbit::saveStrip()
{
    if (mStripTheme.empty()) return;
    LLSD all = gSavedPerAccountSettings.getLLSD("AeloToolStrips");
    if (!all.isMap()) all = LLSD::emptyMap();
    LLSD one = LLSD::emptyMap();
    one["tools"] = LLSD::emptyArray();
    for (const auto& name : mStripTools) one["tools"].append(name);
    all[mStripTheme] = one;
    gSavedPerAccountSettings.setLLSD("AeloToolStrips", all);
    ++mStripRevision;
}

// The HUD that is up says where its artwork has room for this many tools.
void Orbit::hudSeats(S32 places, std::vector<LLRect>& seats) const
{
    if (mTraceActive) mTrace->toolSeats(places, seats);
    else if (mRiftActive) mRift->toolSeats(places, seats);
    else if (mWildCardActive) mWildCard->toolSeats(places, seats);
    else if (mWorld && !mWorld->overlayOpen()) mWorld->toolSeats(places, seats);
}

// And paints one of them: a tool, the empty seat, or the tool in the hand.
void Orbit::hudSeat(const LLRect& seat, const std::string& name, const AeloToolSeat::Face& face)
{
    auto glyph = name.empty() ? AeloIcons::Icon::None : AeloHaloIcons::forTool(name);
    if (!name.empty() && glyph == AeloIcons::Icon::None) glyph = AeloIcons::Icon::Apps;
    const std::string title = name.empty() ? std::string() : toolTitle(name);
    if (mTraceActive) mTrace->drawToolSeat(seat, title, glyph, face);
    else if (mRiftActive) mRift->drawToolSeat(seat, title, glyph, face);
    else if (mWildCardActive) mWildCard->drawToolSeat(seat, title, glyph, face);
    else if (mWorld) mWorld->drawToolSeat(seat, title, glyph, face);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Some HUDs write the name on the seat itself.
bool Orbit::seatsNamed() const
{
    return mWorld && mWorld->toolSeatsNamed();
}

// The theme whose own show a landing on a dock gets. Free themes have none.
std::string Orbit::dropTheme() const
{
    const std::string id(AeloHudPack::active() ? AeloHudPack::activeId() : AurexaGlass::premiumStyle());
    return AeloNativePremium::find(id) ? id : std::string();
}

AeloToolStrip::Plan Orbit::stripPlan() const
{
    if (mStripTheme.empty() || mPage == Page::Tools) return {};
    const S32 places = AeloToolStrip::places(S32(mStripTools.size()), mEditingTools);
    if (!places) return {};
    std::vector<LLRect> seats;
    hudSeats(places, seats);
    std::vector<AeloToolStrip::Box> boxes;
    for (const auto& seat : seats) boxes.push_back({seat.mLeft, seat.mBottom, seat.mRight, seat.mTop});
    return AeloToolStrip::seated(S32(mStripTools.size()), mEditingTools, boxes);
}

// Once a frame while a Signature HUD is up.
void Orbit::syncStrip()
{
    const auto theme = stripTheme();
    if (theme != mStripTheme || mStripAgent != gAgentID)
    {
        endStripDrag(true);
        mStripTheme = theme;
        mStripAgent = gAgentID;
        loadStrip();
    }
    const auto* editor = LLFloaterReg::findInstance("aurexa_toolbar_tools");
    mEditingTools = editor && editor->isInVisibleChain();
    if (mWorld) mWorld->mArranging = mEditingTools || mStripDragging;
    if (!mEditingTools && !mStripDragging) mStripTarget = false;
    mStripPlan = stripPlan();
    mStripHot = mStripPress >= 0 ? mStripPress : pointerCoveredAt(mMouse.mX, mMouse.mY) ? -1 :
        AeloToolStrip::keyAt(mStripPlan, mMouse.mX, mMouse.mY);
    // Each seat warms as the pointer comes over it and cools as it leaves.
    const F32 step = AeloAppearance::tokens.reduceMotion ? 1.f : llmin(1.f, LLFrameTimer::getFrameDeltaTimeF32() * 11.f);
    for (S32 i = 0; i <= AeloToolStrip::kMost; ++i)
    {
        const F32 want = (i == mStripHot && !mStripDragging) || (mStripTarget && i == mStripRank) ? 1.f : 0.f;
        mSeatHeat[size_t(i)] += (want - mSeatHeat[size_t(i)]) * step;
    }
}

// The other layouts have their docks: nothing of this is left on them.
void Orbit::restStrip()
{
    if (mStripTheme.empty()) return;
    endStripDrag(true);
    mStripTheme.clear();
    mStripTools.clear();
    mSeatLanded.clear();
    mStripPlan = {};
    mStripHot = -1;
    ++mStripRevision;
}

void Orbit::endStripDrag(bool release)
{
    mStripPress = mStripRank = -1;
    mStripDragging = mStripTarget = false;
    if (release && gFocusMgr.getMouseCapture() == this) gFocusMgr.setMouseCapture(nullptr);
}

// A tool is over the HUD: is it near a seat, and which one would it take?
bool Orbit::previewStripDrop(S32 x, S32 y)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mCarryAt = LLCoordGL(x, y);
    mCarrySeen = now;
    const bool known = std::find(mStripTools.begin(), mStripTools.end(), mCarried) != mStripTools.end();
    mStripTarget = (mEditingTools || mStripDragging) && isInVisibleChain() && AeloToolStrip::reaches(mStripPlan, x, y) &&
        (known || S32(mStripTools.size()) < AeloToolStrip::kMost);
    // One that is here already can only change seats with another.
    mStripRank = mStripTarget ? llmin(AeloToolStrip::rankAt(mStripPlan, x, y), S32(mStripTools.size()) - (known ? 1 : 0)) : -1;
    // It leaves a little of its theme behind on the way.
    if (mStripTarget && !AeloAppearance::tokens.reduceMotion && now - mTrailAt > .05)
    {
        mTrailAt = now;
        Landing crumb;
        crumb.burst.bits.push_back(AeloDropFx::trailFor(mStripTheme, ++mDropSeed));
        crumb.burst.life = crumb.burst.bits.front().life;
        crumb.x = x;
        crumb.y = y;
        crumb.at = now;
        crumb.leaving = true;
        if (mCrumbs.size() >= 14) mCrumbs.erase(mCrumbs.begin());
        mCrumbs.push_back(std::move(crumb));
    }
    return mStripTarget;
}

bool Orbit::stripPut(const std::string& name, int rank)
{
    if (mStripTheme.empty() || !toolAvailable(name) || !AeloToolStrip::put(mStripTools, name, rank)) return false;
    saveStrip();
    mStripPlan = stripPlan();
    mSeatLanded[name] = LLFrameTimer::getElapsedSeconds();
    const auto at = std::find(mStripTools.begin(), mStripTools.end(), name) - mStripTools.begin();
    if (size_t(at) < mStripPlan.keys.size())
        land(mStripPlan.keys[size_t(at)].cx(), mStripPlan.keys[size_t(at)].cy(), false, name);
    return true;
}

bool Orbit::stripTake(const std::string& name)
{
    const auto at = std::find(mStripTools.begin(), mStripTools.end(), name) - mStripTools.begin();
    if (size_t(at) < mStripPlan.keys.size() && size_t(at) < mStripTools.size())
        land(mStripPlan.keys[size_t(at)].cx(), mStripPlan.keys[size_t(at)].cy(), true, name);
    if (!AeloToolStrip::take(mStripTools, name)) return false;
    mSeatLanded.erase(name);
    saveStrip();
    mStripPlan = stripPlan();
    return true;
}

// A tool has landed here, or has just been taken away. Signature HUDs and
// premium themes get their own show; plain themes a quiet one in their accent.
void Orbit::land(S32 x, S32 y, bool leaving, const std::string& tool)
{
    const std::string theme = signatureHUD() ? stripTheme() : dropTheme();
    Landing one;
    one.burst = AeloDropFx::landing(theme, ++mDropSeed, leaving || theme.empty(), AeloAppearance::tokens.reduceMotion);
    one.x = x;
    one.y = y;
    one.at = LLFrameTimer::getElapsedSeconds();
    one.leaving = leaving;
    one.tool = tool;
    if (mLandings.size() >= 6) mLandings.erase(mLandings.begin());
    mLandings.push_back(std::move(one));
}

// Every tool on its seat, painted by the HUD it sits on.
void Orbit::drawStrip()
{
    const auto& p = mStripPlan;
    if (p.keys.empty()) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const auto boxOf = [](const AeloToolStrip::Box& b) { return LLRect(b.l, b.t, b.r, b.b); };
    const S32 count = S32(mStripTools.size());
    for (S32 i = 0; i < S32(p.keys.size()); ++i)
    {
        AeloToolSeat::Face face;
        face.rank = i;
        face.count = p.tools;
        face.still = AeloAppearance::tokens.reduceMotion;
        face.heat = mSeatHeat[size_t(i)];
        face.target = mStripTarget && mStripRank == i;
        face.open = i >= p.tools || i >= count;
        std::string name;
        if (!face.open)
        {
            name = mStripTools[size_t(i)];
            face.held = mStripDragging && i == mStripPress;
            face.down = !mStripDragging && i == mStripPress;
            const auto landed = mSeatLanded.find(name);
            if (landed != mSeatLanded.end())
            {
                if (now - landed->second < 4.) face.age = F32(now - landed->second);
                else mSeatLanded.erase(landed);
            }
        }
        hudSeat(boxOf(p.keys[size_t(i)]), name, face);
    }
    if (mStripDragging || seatsNamed()) return;
    // What it is called, in the HUD's own colours, clear of the seat.
    const bool naming = mStripHot >= 0 && mStripHot < p.tools && mStripHot < count;
    if (!naming && !(mEditingTools && !p.tools && !mStripTarget)) return;
    using AeloAppearance::rgb;
    const auto skin = AeloStripDraw::skin(mStripTheme);
    const auto& palette = AurexaThemePalette::current();
    const bool own = skin.edge != 0;
    const LLColor4 plate = (own ? rgb(skin.plate) : palette.surface) % skin.solid;
    const LLColor4 edge = own ? rgb(skin.edge) : palette.frame, ink = own ? rgb(skin.ink) : palette.text;
    const auto& key = p.keys[size_t(naming ? mStripHot : 0)];
    const std::string words = naming ? toolTitle(mStripTools[size_t(mStripHot)]) : std::string("Drop a tool here");
    const S32 wide = AeloRPDraw::textWidth(words, true) + 18, most = getRect().getWidth() - 6 - wide;
    const S32 left = llclamp(key.cx() - wide / 2, 6, llmax(6, most));
    const S32 bottom = key.t + 34 > getRect().getHeight() - 4 ? key.b - 32 : key.t + 8;
    const LLRect tag(left, bottom + 24, left + wide, bottom);
    AurexaProfileDraw::rounded(tag, 7.f, edge, edge);
    LLRect inner = tag;
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 6.f, plate, plate);
    AeloRPDraw::text(words, tag.getCenterX(), tag.getCenterY(), ink, true, wide - 8, 1);
}

// What a landing throws, the crumbs a carried tool leaves, and the tool in the hand.
void Orbit::drawLandings()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const auto gone = [now](const Landing& one) { return now - one.at > one.burst.life + .05; };
    mLandings.erase(std::remove_if(mLandings.begin(), mLandings.end(), gone), mLandings.end());
    mCrumbs.erase(std::remove_if(mCrumbs.begin(), mCrumbs.end(), gone), mCrumbs.end());
    const bool carrying = !mCarried.empty() && now - mCarrySeen < .2;
    if (mLandings.empty() && mCrumbs.empty() && !carrying) return;
    using AeloAppearance::rgb;
    const auto& palette = AurexaThemePalette::current();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (const auto* all : {&mCrumbs, &mLandings})
        for (const auto& one : *all)
            for (const auto& bit : one.burst.bits)
            {
                AeloDropFx::Seen seen;
                if (!AeloDropFx::at(bit, F32(now - one.at), seen)) continue;
                AeloStripDraw::piece(bit.shape, F32(one.x) + seen.x, F32(one.y) + seen.y, seen.size, seen.angle,
                    (bit.tint ? rgb(bit.tint) : palette.accent) % llmin(1.f, seen.alpha));
            }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    if (!carrying) return;
    if (signatureHUD() && !mStripPlan.keys.empty())
    {
        // The tool in the hand is already the thing it will be on this HUD. It is
        // held beside the pointer so it never hides where it will go.
        const auto& like = mStripPlan.keys.front();
        const S32 w = like.r - like.l, h = like.t - like.b;
        AeloToolSeat::Face face;
        face.carried = true;
        face.target = mStripTarget;
        face.heat = mStripTarget ? 1.f : 0.f;
        face.still = AeloAppearance::tokens.reduceMotion;
        face.count = mStripPlan.tools;
        hudSeat(centered(mCarryAt.mX + w / 2 + 6, mCarryAt.mY - h / 2 - 6, w, h), mCarried, face);
        return;
    }
    const auto skin = AeloStripDraw::skin(signatureHUD() ? mStripTheme : std::string());
    const bool own = skin.edge != 0;
    const bool taken = signatureHUD() ? mStripTarget : mDropDock >= 0;
    const LLColor4 plate = (own ? rgb(skin.plate) : palette.surface) % .92f, ink = own ? rgb(skin.ink) : palette.text;
    const LLColor4 rim = taken ? (own ? rgb(skin.warm) : palette.accent) : (own ? rgb(skin.edge) : palette.frame);
    const LLRect chip = centered(mCarryAt.mX + 22, mCarryAt.mY - 22, 36, 36);
    const F32 radius = llmax(2.f, skin.round * 18.f);
    AurexaProfileDraw::rounded(chip, radius, rim, rim);
    LLRect face = chip;
    face.stretch(-2);
    AurexaProfileDraw::rounded(face, llmax(1.f, radius - 2.f), plate, plate);
    auto glyph = AeloHaloIcons::forTool(mCarried);
    if (glyph == AeloIcons::Icon::None) glyph = AeloIcons::Icon::Apps;
    AeloRPDraw::icon(glyph, centered(chip.getCenterX(), chip.getCenterY(), 18, 18), ink);
}

bool Orbit::stripMouseDown(S32 x, S32 y)
{
    const auto& p = mStripPlan;
    const S32 key = AeloToolStrip::keyAt(p, x, y);
    // The empty seat keeps the click off the world.
    if (key < 0) return mEditingTools && S32(p.keys.size()) > p.tools && p.keys.back().has(x, y);
    mStripPress = key;
    mStripDown = LLCoordGL(x, y);
    mStripDragging = false;
    gFocusMgr.setMouseCapture(this);
    return true;
}

bool Orbit::stripHover(S32 x, S32 y)
{
    if (mStripPress >= 0)
    {
        if (mStripPress < S32(mStripTools.size()) && mEditingTools &&
            (mStripDragging || llmax(std::abs(x - mStripDown.mX), std::abs(y - mStripDown.mY)) >= 5))
        {
            // Carried to another seat it moves there; carried off the artwork, it is taken away.
            mStripDragging = true;
            mCarried = mStripTools[size_t(mStripPress)];
            getWindow()->setCursor(previewStripDrop(x, y) ? UI_CURSOR_ARROW : UI_CURSOR_NO);
        }
        return true;
    }
    if (AeloToolStrip::keyAt(mStripPlan, x, y) < 0) return false;
    getWindow()->setCursor(UI_CURSOR_HAND);
    return true;
}

bool Orbit::stripMouseUp(S32 x, S32 y)
{
    if (mStripPress < 0) return false;
    const S32 key = mStripPress;
    const std::string name = key < S32(mStripTools.size()) ? mStripTools[size_t(key)] : std::string();
    const bool dragged = mStripDragging && !name.empty();
    const bool on = dragged && previewStripDrop(x, y);
    const S32 rank = mStripRank;
    endStripDrag(true);
    mCarried.clear();
    mCarrySeen = 0.;
    if (name.empty()) return true;
    if (dragged)
    {
        if (on) stripPut(name, rank);
        else stripTake(name);
    }
    else if (AeloToolStrip::keyAt(mStripPlan, x, y) == key) runSignatureCommand(name, false);
    return true;
}
