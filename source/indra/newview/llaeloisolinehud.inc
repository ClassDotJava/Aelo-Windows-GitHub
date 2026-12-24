// ISOLINE's HUD inside Orbit: where the real buttons stand on the ridge, and
// what the ridge shows. SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp. All shapes and motion live in llaeloisolineridge.h.

namespace
{
AeloIsolineRidge::Palette ridgePalette(const std::string& style)
{
    const AeloNativePremium::Isoline::Paper paper(style == "isoline_dark");
    return {paper.face, paper.ink, paper.rule, paper.raised, paper.muted};
}
const LLFontGL* ridgeFont(bool bold)
{
    const auto* face = bold ? LLFontGL::getFont(LLFontDescriptor("SansSerif", "Small", LLFontGL::BOLD)) : nullptr;
    return face ? face : LLFontGL::getFontSansSerifSmall();
}
}

void Orbit::planRidge()
{
    static LLCachedControl<bool> rail(gSavedSettings, "RPOrbitShowRail", true);
    static LLCachedControl<bool> map(gSavedSettings, "AeloHaloMinimap", true);
    AeloIsolineRidge::Request ask;
    ask.width = getRect().getWidth();
    ask.height = getRect().getHeight();
    ask.side = F32(mIllustratedHeader.scalePercent) / 100.f;
    ask.nav = llclamp(F32(mLeftRailScalePercent) / 100.f * F32(mDockSizes[0]) / F32(defaultDockSizes[0]), .65f, 1.4f);
    ask.dock = F32(mActionScalePercent) / 100.f;
    ask.tools = llmin(S32(mDockNames[2].size()), TOOL_SLOTS);
    for (S32 i = 0; i < ask.tools; ++i)
        ask.sizes[size_t(i)] = savedButtonSize(mIndividualSizes, mDockNames[2][size_t(i)], mDockSizes[2]);
    ask.overflow = savedButtonSize(mIndividualSizes, "all_tools", mDockSizes[2]);
    ask.captions = mDockLabelsSeen;
    ask.fit = mDockAutoFitSeen;
    ask.rail = rail();
    ask.map = map();
    ask.roleplay = mRoleplaySeen;
    mRidgePlan = AeloIsolineRidge::plan(ask);
    mRidgeLife.width = F32(llmax(1, ask.width));
    mRidgeLife.side = mRidgePlan.side;
    mRidgeLife.mapX = mRidgePlan.mapX;
    mRidgeLife.domeR = mRidgePlan.domeR;
    mRidgeLife.pulseX = F32(mRidgePlan.keys[AeloIsolineRidge::Bell].getCenterX());
}

void Orbit::layoutRidge()
{
    namespace Ridge = AeloIsolineRidge;
    static_assert(Ridge::toolCount == TOOL_SLOTS);
    planRidge();
    const auto& p = mRidgePlan;
    const S32 width = p.width, height = p.height;
    const auto stand = [&](LLButton* button, Ridge::Key key) { place(button, p.keys[key], !p.keys[key].isEmpty()); };
    const bool rail = !p.keys[Ridge::Inventory].isEmpty();
    for (auto* button : mRail) place(button, LLRect(), false);
    if (rail)
        for (const auto& [index, key] : {std::pair{5, Ridge::Inventory}, {4, Ridge::People}, {3, Ridge::Search}, {6, Ridge::World}})
        {
            mRailFaces[size_t(index)] = p.keys[key];
            stand(mRail[size_t(index)], key);
        }
    place(mMiniRail, LLRect(), false);
    place(mBarSearch, rail ? LLRect() : p.keys[Ridge::Search], !rail);
    stand(mIsolineHome, Ridge::Overview);
    stand(mIsolineFinish, Ridge::Finish);
    stand(mPlaceBack, Ridge::Back);
    stand(mPlaceForward, Ridge::Forward);
    stand(mPortrait, Ridge::Portrait);
    stand(mDome, Ridge::Place);
    stand(mFavoriteHere, Ridge::Star);
    stand(mGauges[0], Ridge::Balance);
    stand(mGauges[1], Ridge::Time);
    stand(mGauges[2], Ridge::Speed);
    stand(mGauges[3], Ridge::Bell);
    stand(mGauges[4], Ridge::Summary);
    stand(mVoiceKey, Ridge::Voice);
    stand(mAudioMute, Ridge::Sound);
    stand(mAudioMixer, Ridge::Mixer);
    stand(mSettingsKey, Ridge::Settings);
    place(mPlaceSearch, LLRect(), false);
    place(mRPLabel, p.label, !p.label.isEmpty());
    place(mRPPause, p.pause, !p.pause.isEmpty());
    sRoleplayInBar = !p.label.isEmpty();
    for (auto* pin : mPinButtons) place(pin, LLRect(), false);

    // The tools stay put while a menu is open; they are part of the land.
    mDockVisible[2] = p.visible;
    for (S32 i = 0; i < TOOL_SLOTS; ++i)
        place(mDockButtons[2][size_t(i)], i < p.visible ? p.tools[size_t(i)] : LLRect(), i < p.visible);
    place(mOverflow, p.all, true);

    mCompass = p.keys[Ridge::Place];
    mBarRect = mKeyStrip = mPremiumActionTray = mHaloRail = LLRect();
    mHaloYou = mHaloWhere = p.hill;
    mHaloAlerts = p.summit;
    mHaloMap = p.map ? Ridge::square(p.mapX, p.mapY, 2 * ll_round(p.mapR)) : LLRect();
    mCaptionBand = 0;
    mActionSplit = 0;

    // What else lives in this corner of the screen stands on the ridge too,
    // clear of the hills behind it and of the people standing there.
    static LLCachedControl<bool> people(gSavedSettings, "AeloIsolinePeople", true);
    const S32 rise = ll_round(Ridge::Skyline::reach * p.side);
    const S32 above = p.hill.mTop + rise + (people() ? 26 : 12);
    mRidgeShelf = above;
    const bool sale = mParcelSalePrice >= 0;
    place(mParcelSale, LLRect(16, above + 24, 140, above), sale);
    place(mRlvRelease, LLRect(sale ? 148 : 16, above + 24, sale ? 296 : 164, above), mRlvActive);
    if (sale || mRlvActive) mRidgeShelf += 34;
    const S32 slopeTop = llmax(p.slope.mTop, p.plateau.mTop);
    const S32 chicletTop = (p.label.isEmpty() ? slopeTop + 24 : p.label.mTop + 10) + 30;
    const S32 plateauTop = p.plateau.mTop;
    mManaged.actions = {p.plateau.mLeft, 0, p.plateau.mRight, plateauTop};
    mManaged.actionSize = llmax(24, p.all.getHeight());
    mManaged.actionGap = 2;
    mManaged.walk = {llmax(8, p.plateau.mLeft), plateauTop + 34, llmax(8, p.plateau.mLeft) + 133, plateauTop + 150};
    mManaged.chiclets = {p.slope.mRight - 168, chicletTop - 30, p.slope.mRight, chicletTop};
    mManaged.tooltip = {16, above, llmin(width - 8, 336), above + 28};
    mManaged.chat = {16, mRidgeShelf, llmax(16, llmin(width - 400, 900)), llmax(mRidgeShelf, height - 24)};
    const S32 right = width - 12, roof = height - 12;
    mNoticeZone = {llmax(8, right - 364), llmin(roof, llmax(p.summit.mTop + 12, height - 424)), right, roof};
    mManaged.toasts = mNoticeZone;
}

// Menus rise out of the land above whatever opened them.
void Orbit::placeRidgeDrawer(S32 contentHeight, S32 contentWidth, bool pop)
{
    namespace Ridge = AeloIsolineRidge;
    const auto& p = mRidgePlan;
    const S32 width = p.width, height = p.height;
    S32 w = pop ? 280 : contentWidth, h = contentHeight + 8;
    LLRect from;
    switch (mPage)
    {
    case Page::Travel: case Page::Confirm: case Page::EditSlot: case Page::Favorites: return;
    case Page::Location: case Page::Places: from = p.hill; break;
    case Page::Rail: if (mRailPage >= 0 && mRailPage < S32(mRail.size())) from = mRail[size_t(mRailPage)]->getRect(); break;
    case Page::Search: from = p.keys[Ridge::Search]; break;
    case Page::Wallet: case Page::Time: case Page::Performance: case Page::Gauges: from = p.slope; break;
    case Page::Notifications: case Page::NoticeOptions: case Page::NoticeGroup:
        from = p.summit;
        w = llmin(380, llmax(contentWidth, width / 3));
        break;
    case Page::Tools: from = p.all; break;
    default: from = p.hill; break;
    }
    if (from.isEmpty()) from = p.hill;
    const S32 left = llclamp(from.getCenterX() - w / 2, 12, llmax(12, width - w - 12));
    F32 land = 0.f;
    for (S32 x = left; x <= left + w; x += 8) land = llmax(land, p.at(F32(x)));
    const S32 base = ll_round(land) + 20 + ll_round(Ridge::Skyline::reach * p.side);
    if (mPage == Page::Notifications) h = llmax(h, llmin(height - base - 16, 560));
    h = llmin(h, height - base - 8);
    mDrawer = LLRect(left, base + h, left + w, base);
}

// The tool whose window is in front, so its button can show as open.
const LLView* Orbit::currentIsolineTool() const
{
    if (!gFloaterView || mPage != Page::None) return nullptr;
    auto* front = gFloaterView->getFrontmost();
    if (!front || front->isMinimized()) return nullptr;
    const auto& name = front->getInstanceName();
    if (name == "aelo_inventory_flow" && haloLayout() && mBar) return mRail[5];
    if (name == "aelo_search_everything" && haloLayout() && mBar) return mRail[3];
    return name.empty() ? nullptr : AeloOriginMotion::launcher(name).view.get();
}

// The ground within 32 m of you, traced again each time you have moved on.
void Orbit::surveyRidge(F64 now)
{
    using Land = AeloIsolineRidge::Terrain;
    constexpr F32 range = 32.f;
    auto* region = gAgent.getRegion();
    if (!region || !mRidgePlan.map) return;
    const LLVector3d here = gAgent.getPositionGlobal();
    const LLVector3d walked = here - mRidgeSpot;
    const F32 east = F32(walked.mdV[VX]), north = F32(walked.mdV[VY]);
    const bool moved = region->getRegionID() != mRidgeRegion || std::hypot(east, north) > 2.5f;
    mRidgeLand.slideX = -east / range;
    mRidgeLand.slideY = -north / range;
    if (now < mRidgeLandAt || !(moved || now > mRidgeLandStale)) return;
    mRidgeLandAt = now + .15;
    mRidgeLandStale = now + 4.; // land that is still arriving, or being edited
    const auto& land = region->getLand();
    const LLVector3 centre = region->getPosRegionFromGlobal(here);
    const F32 edge = region->getWidth() - .01f;
    mRidgeRegion = region->getRegionID();
    mRidgeSpot = here;
    mRidgeLand.slideX = mRidgeLand.slideY = 0.f;
    if (edge <= 1.f || !land.hasZData()) { mRidgeLand.lines.clear(); return; }
    Land::Heights heights;
    for (S32 y = 0; y <= Land::cells; ++y)
        for (S32 x = 0; x <= Land::cells; ++x)
        {
            const F32 u = (2.f * x / Land::cells - 1.f) * Land::spare * range;
            const F32 v = (2.f * y / Land::cells - 1.f) * Land::spare * range;
            heights[size_t(y * (Land::cells + 1) + x)] = land.resolveHeightRegion(
                llclamp(centre.mV[VX] + u, 0.f, edge), llclamp(centre.mV[VY] + v, 0.f, edge));
        }
    mRidgeLand.trace(heights, region->getWaterHeight());
}

// The shape of the real ground in every direction, read a little each frame.
void Orbit::surveyHorizon(F64 now, F32 dt, bool still)
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloIsolineLand", true);
    auto& land = mRidgeLife.land;
    auto* region = gAgent.getRegion();
    const LLVector3d here = gAgent.getPositionGlobal();
    if (!on()) { land.flatten(); mHorizonAt = 0.; }
    else if (region && region->getLand().hasZData() && !land.looking())
    {
        const LLVector3d walked = here - mHorizonSpot;
        const bool moved = region->getRegionID() != mHorizonRegion || std::hypot(F32(walked.mdV[VX]), F32(walked.mdV[VY])) > 3.f;
        // Standing still, look again now and then: land next door may still be arriving.
        if (now > mHorizonAt + (moved ? .25 : 10.))
        {
            mHorizonAt = now;
            mHorizonSpot = here;
            mHorizonRegion = region->getRegionID();
            land.look();
        }
    }
    if (land.looking() && region)
    {
        auto& world = *LLWorld::getInstance();
        const F32 sea = region->getWaterHeight();
        land.scan([&](F32 east, F32 north)
        {
            const LLVector3d spot = mHorizonSpot + LLVector3d(east, north, 0.);
            auto* there = world.getRegionFromPosGlobal(spot);
            return there && there->getLand().hasZData() ? llmax(there->getLand().resolveHeightGlobal(spot), there->getWaterHeight()) : sea;
        }, 8);
    }
    if (land.step(dt, still)) dirtyRect();
}

// Who is around: dots for the map, and markers standing on the ridge.
void Orbit::surveyPeople(F64 now)
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloIsolinePeople", true);
    if (now < mRidgePeopleAt) return;
    mRidgePeopleAt = now + .1;
    namespace Ridge = AeloIsolineRidge;
    constexpr F32 mapRange = 32.f, chatty = 96.f;
    auto& dots = mRidgeContent.people;
    dots.clear();
    for (auto& person : mRidgePeople) person.stand.here = false;
    uuid_vec_t ids;
    std::vector<LLVector3d> positions;
    const LLVector3d here = gAgent.getPositionGlobal();
    LLWorld::getInstance()->getAvatars(&ids, &positions, here, on() ? 512.f : mapRange);
    struct Seen { size_t i; F32 metres; bool friendly; };
    std::vector<Seen> seen;
    auto& friends = LLAvatarTracker::instance();
    for (size_t i = 0; i < ids.size() && i < positions.size(); ++i)
    {
        if (ids[i] == gAgentID) continue;
        const LLVector3d offset = positions[i] - here;
        const F32 metres = F32(offset.length());
        const auto* buddy = friends.getBuddyInfo(ids[i]);
        const F32 x = F32(offset.mdV[VX]) / mapRange, y = F32(offset.mdV[VY]) / mapRange;
        if (metres <= mapRange && x * x + y * y < .9f && dots.size() < 60) dots.push_back({x, y, buddy != nullptr});
        if (!on() || !std::isfinite(metres) || LLMuteList::getInstance()->isMuted(ids[i])) continue;
        // Further off than the people list reaches, only friends who share
        // their place on the map with you.
        if (metres > chatty && !(buddy && buddy->isRightGrantedFrom(LLRelationship::GRANT_MAP_LOCATION))) continue;
        seen.push_back({i, metres, buddy != nullptr});
    }
    // The nearest few of each, so a busy club stays readable. Someone already
    // standing there keeps their place over someone a step closer.
    const auto find = [&](const LLUUID& id) { return std::find_if(mRidgePeople.begin(), mRidgePeople.end(), [&](const RidgePerson& p) { return p.id == id; }); };
    for (auto& s : seen) if (find(ids[s.i]) == mRidgePeople.end()) s.metres += 3.f;
    std::sort(seen.begin(), seen.end(), [](const Seen& a, const Seen& b) { return a.metres < b.metres; });
    S32 buddies = 0, others = 0;
    const S32 most = llclamp(getRect().getWidth() / 190, 5, 12);
    for (const auto& s : seen)
    {
        if ((s.friendly ? buddies : others)++ >= most) continue;
        const LLUUID& id = ids[s.i];
        auto person = find(id);
        if (person == mRidgePeople.end()) person = mRidgePeople.insert(person, RidgePerson{id});
        const LLVector3d offset = positions[s.i] - here;
        auto& stand = person->stand;
        stand.here = true;
        stand.friendly = s.friendly;
        stand.metres = F32(offset.length());
        if (std::hypot(F32(offset.mdV[VX]), F32(offset.mdV[VY])) > .4f) // right above you there is no direction
            person->heading = std::atan2(F32(offset.mdV[VY]), F32(offset.mdV[VX]));
        LLAvatarName name;
        const std::string called = LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string();
        const S32 metres = ll_round(stand.metres);
        if (called != person->name || metres != person->metres)
        {
            person->name = called;
            person->metres = metres;
            stand.name = utf8str_to_wstring((called.empty() ? std::string("Someone") : called) + "  \xC2\xB7  " + std::to_string(metres) + " m");
        }
    }
}

// Move everyone with the way you look, and find who you point at.
void Orbit::moveRidgePeople(F32 dt, bool still, bool calm)
{
    namespace Ridge = AeloIsolineRidge;
    auto& c = mRidgeContent;
    const bool known = mRidgeLife.since(mRidgeLife.introAt) > .2f;
    c.crowd.clear();
    c.pointed = nullptr;
    mRidgePeople.remove_if([](const RidgePerson& p) { return !p.stand.here && p.stand.up.value < .03f; });
    for (auto& person : mRidgePeople)
    {
        auto& s = person.stand;
        // People walk smoothly although their place is only read now and then.
        s.angle = still || !s.met ? person.heading : Ridge::wrap(s.angle + Ridge::wrap(person.heading - s.angle) * (1.f - std::exp(-9.f * dt)));
        c.crowd.push_back(&s);
    }
    Ridge::arrange(c.crowd, mRidgeLife.facing, mRidgeLife.width, mRidgePlan.side, dt, still);
    const auto* hit = calm || !known || mPointerCovered || mPage != Page::None || gFocusMgr.getMouseCapture() ? nullptr : ridgePersonAt(mMouse.mX, mMouse.mY);
    for (auto& person : mRidgePeople)
    {
        auto& s = person.stand;
        const F32 goal = &person == hit ? 1.f : 0.f;
        if (still) s.hover.snap(goal); else s.hover.step(goal, dt, 420.f, 34.f);
        if (s.hover.value > (c.pointed ? c.pointed->hover.value : .02f)) c.pointed = &s;
        if (std::abs(s.x.velocity) > 1.f || std::abs(s.up.velocity) > .02f || std::abs(s.hover.velocity) > .02f) dirtyRect();
    }
}

const Orbit::RidgePerson* Orbit::ridgePersonAt(S32 x, S32 y) const
{
    if (!mRidge || (mHaloCalm && !mHaloPeek)) return nullptr;
    for (const auto* button : {mRPLabel, mRPPause}) if (button && button->getVisible() && button->getRect().pointInRect(x, y)) return nullptr;
    const RidgePerson* best = nullptr;
    F32 closest = 99.f;
    for (const auto& person : mRidgePeople)
    {
        const auto& s = person.stand;
        if (!s.here || s.up.value < .5f) continue;
        const F32 gap = std::hypot(F32(x) - s.x.value, F32(y) - AeloIsolineRidge::markerY(s, mRidgePlan, mRidgeLife));
        if (gap > llmax(12.f, s.size(mRidgePlan.side) * .5f + 3.f) || gap >= closest) continue;
        closest = gap;
        best = &person;
    }
    return best;
}
// A click on someone opens what you can do with them: message, profile, teleport.
bool Orbit::openRidgePerson(S32 x, S32 y)
{
    if (mPage != Page::None || mEditingTools) return false;
    const auto* person = ridgePersonAt(x, y);
    if (!person) return false;
    LLPanelPeopleMenus::gNearbyPeopleContextMenu.show(this, uuid_vec_t{person->id}, x, y + 18);
    return true;
}
// The paper itself, hills and all.
bool Orbit::overRidge(S32 x, S32 y) const
{
    return mRidge && !mHaloCalm && x >= 0 && x < mRidgePlan.width &&
        F32(y) < mRidgePlan.at(F32(x)) + mRidgeLife.lift(F32(x));
}

// The region's own sun and moon light the line.
void Orbit::lightRidge(F64 now, F32 dt, bool still)
{
    static LLCachedControl<bool> light(gSavedSettings, "AeloIsolineSkyLight", true);
    static LLCachedControl<bool> follow(gSavedSettings, "AeloIsolineDayNight", false);
    if (now >= mRidgeSkyAt)
    {
        mRidgeSkyAt = now + .5;
        const LLVector3 sun = LLEnvironment::instance().getSunDirection(), moon = LLEnvironment::instance().getMoonDirection();
        mRidgeSun = {sun.mV[VX], sun.mV[VY], sun.mV[VZ]};
        mRidgeMoon = {moon.mV[VX], moon.mV[VY], moon.mV[VZ]};
    }
    auto& sky = mRidgeLife.sky;
    const F32 gold = sky.gold, blue = sky.blue, body = sky.body;
    sky.step(mRidgeSun, mRidgeMoon, light(), dt, still);
    if (std::abs(sky.gold - gold) + std::abs(sky.blue - blue) + std::abs(sky.body - body) > .0005f) dirtyRect();

    // White by day and Dark by night, if you asked for it. Only a sunrise or a
    // sunset switches, so choosing the other finish by hand is respected.
    if (!follow()) { mRidgeDay = 0; return; }
    const S32 day = mRidgeSun[2] > .05f ? 1 : mRidgeSun[2] < -.05f ? -1 : 0;
    if (!day || day == mRidgeDay || now < mRidgeDayAt) return;
    mRidgeDay = day;
    mRidgeDayAt = now + 60.;
    const std::string want = day > 0 ? "isoline" : "isoline_dark";
    if (want != AurexaGlass::premiumStyle() && AurexaShop::ownsTheme(want))
        doOnIdleOneTime([want]
        {
            if (AeloNativePremium::isIsoline(AurexaGlass::premiumStyle())) AurexaShop::applyTheme(want);
        });
}

void Orbit::drawRidge()
{
    namespace Ridge = AeloIsolineRidge;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const auto& style = AurexaGlass::premiumStyle();
    const auto& theme = AurexaThemePalette::current();
    const bool calm = mHaloCalm && !mHaloPeek;
    const bool still = AeloHudPack::reduceDockMotion() || AeloAppearance::tokens.reduceMotion || !AeloAppearance::tokens.premiumMotion;
    auto& life = mRidgeLife;
    auto& c = mRidgeContent;
    if (!still) AeloAppearance::premiumArtPainted = true;

    // Things that happen to the land.
    life.now = now;
    const F64 away = now - mRidgeSeenAt;
    mRidgeSeenAt = now;
    if (away > 20. || mRidgeStyle.empty()) life.begin(now);      // arriving: the whole line is drawn
    else if (away > .5) life.begin(now - .38);                   // back from mouselook: it only rises
    if (mRidgeStyle != style)
    {
        if (!mRidgeStyle.empty()) { mRidgeBefore = ridgePalette(mRidgeStyle); life.sweepAt = now; AurexaAudio::playSignature("sweep"); }
        mRidgeStyle = style;
        mRidgePaper = ridgePalette(style);
    }
    if (mNoticeSince != mRidgeNotice)
    {
        if (mNoticeSince > mRidgeNotice && !gAgent.isDoNotDisturb()) life.pulseAt = now;
        mRidgeNotice = mNoticeSince;
    }
    if (mRidgeParcel != mParcelID || mRidgePlace != mRegionID)
    {
        if (mRidgePlace.notNull() && life.since(life.arriveAt) > 1.3f) life.arriveAt = now;
        mRidgeParcel = mParcelID;
        mRidgePlace = mRegionID;
    }
    surveyRidge(now);
    // The place you have just come to stands up from the land, and the wave
    // that tells you so runs along under its name.
    const auto& place = mLiving.place;
    const bool sign = place.standing() && mPage == Page::None;
    if (sign && place.age == 0.f && life.since(life.arriveAt) > 1.3f) life.arriveAt = now;

    // The state of every real button.
    const auto* capture = gFocusMgr.getMouseCapture();
    const auto* current = currentIsolineTool();
    bool over = false;
    F32 overX = 0.f;
    const auto look = [&](const LLButton* button, const LLRect& spot, bool on = false, bool lifts = true)
    {
        Ridge::Face f;
        f.shown = calm ? !spot.isEmpty() : button->getVisible();
        f.enabled = button->getEnabled();
        if (calm || !f.shown) return f;
        f.pressed = capture == button;
        f.focus = button->hasFocus();
        f.on = on || button == current || button->getToggleState();
        f.minimized = AeloOriginMotion::hasMinimizedWindow(button);
        const bool hit = !mPointerCovered && (!capture || capture == button) && f.enabled &&
            button->getRect().pointInRect(mMouse.mX, mMouse.mY);
        f.hover = hit ? 1.f : 0.f;
        if (hit && lifts) { over = true; overX = F32(button->getRect().getCenterX()); }
        return f;
    };
    const auto key = [&](const LLButton* button, Ridge::Key id, bool on = false, bool lifts = true)
    { c.keys[id] = look(button, mRidgePlan.keys[id], on, lifts); };
    const auto railOpen = [&](S32 i) { return mPage == Page::Rail && mRailPage == i; };
    const bool rail = !mRidgePlan.keys[Ridge::Inventory].isEmpty();
    key(mIsolineHome, Ridge::Overview);
    key(mRail[5], Ridge::Inventory, railOpen(5));
    key(mRail[4], Ridge::People, railOpen(4));
    key(rail ? mRail[3] : mBarSearch, Ridge::Search, railOpen(3) || mPage == Page::Search, rail);
    key(mRail[6], Ridge::World, railOpen(6));
    key(mPlaceBack, Ridge::Back);
    key(mPlaceForward, Ridge::Forward);
    key(mPortrait, Ridge::Portrait);
    key(mDome, Ridge::Place);
    key(mGauges[1], Ridge::Time);
    key(mGauges[0], Ridge::Balance);
    key(mGauges[2], Ridge::Speed);
    key(mGauges[4], Ridge::Summary, mPage == Page::Gauges);
    key(mGauges[3], Ridge::Bell, mPage == Page::Notifications, false);
    key(mVoiceKey, Ridge::Voice, false, false);
    key(mAudioMute, Ridge::Sound, false, false);
    key(mAudioMixer, Ridge::Mixer, false, false);
    key(mSettingsKey, Ridge::Settings, false, false);
    key(mIsolineFinish, Ridge::Finish, false, false);
    c.label = look(mRPLabel, mRidgePlan.label, false, false);
    c.pause = look(mRPPause, mRidgePlan.pause, false, false);
    c.mapHot = !calm && !mPointerCovered && !mHaloMap.isEmpty() && mHaloMap.pointInRect(mMouse.mX, mMouse.mY);

    const auto chats = [](const std::string& name) { return name == "chat" || name == "aurexa_nearby" || name == "nearby_chat"; };
    for (S32 i = 0; i < TOOL_SLOTS; ++i)
    {
        auto& tool = c.tools[size_t(i)];
        tool.face = {};
        tool.face.shown = false;
        if (i >= mRidgePlan.visible || i >= S32(mDockNames[2].size())) continue;
        const auto& name = mDockNames[2][size_t(i)];
        tool.face = look(mDockButtons[2][size_t(i)], mRidgePlan.tools[size_t(i)]);
        mActionCaptions[size_t(i)].set(mRidgePlan.captions ? dockCaption(name) : toolTitle(name));
        tool.name = &mActionCaptions[size_t(i)].wide;
        tool.icon = AeloHaloIcons::forTool(name);
        tool.chat = chats(name);
        tool.art = nullptr;
        const auto& picture = mToolGlyphs[2][size_t(i)];
        if (AeloIcons::forTool(name) == AeloIcons::Icon::None && picture && picture->getName() != "AurexaTransparent")
            tool.art = [picture](const LLRect& box, const LLColor4& tone)
            {
                const F32 s = llmin(F32(box.getWidth()) / llmax(1, picture->getWidth()), F32(box.getHeight()) / llmax(1, picture->getHeight()));
                picture->draw(centered(box.getCenterX(), box.getCenterY(), llmax(1, ll_round(s * picture->getWidth())),
                    llmax(1, ll_round(s * picture->getHeight()))), tone);
            };
    }
    c.all.face = look(mOverflow, mRidgePlan.all, mPage == Page::Tools);
    mOverflowCaption.set(mRidgePlan.captions ? dockCaption("all_tools") : toolTitle("all_tools"));
    c.all.name = &mOverflowCaption.wide;
    c.all.icon = AeloIcons::Icon::Apps;

    // Words and readings.
    const bool story = !mRidgePlan.label.isEmpty();
    const bool hide = gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
    mBarBalance.set(hide ? std::string("L$ \xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2\xE2\x80\xA2") : AeloWallet::shown(mBalanceLabel));
    mRidgeSpeed.set(mFPS > 0 ? mPerfLabel + " \xC2\xB7 " + std::to_string(mFPS) : mPerfLabel);
    c.place = story ? &mRPPlace.wide : &mRegionCaption.wide;
    c.detail = story ? &mRPRoom.wide : &mHaloParcelCaption.wide;
    c.time = story ? &mRPClock.wide : &mClockCaption.wide;
    c.balance = &mBarBalance.wide;
    c.speed = &mRidgeSpeed.wide;
    c.balanceGlow = AeloWallet::change() != 0;
    if (c.balanceGlow)
        c.balanceColor = AeloWallet::tone(AeloWallet::change(), mRidgePaper.muted);
    c.speedColor = AeloAppearance::rgb(mPerfLabel == "Poor" ? 0xED4D26 : mPerfLabel == "Busy" ? 0xD49325 : mPerfLabel == "Stable" ? 0x2DA67D : 0x8D919A);
    c.statusColor = gAgent.isDoNotDisturb() ? theme.fills[0] : gAgent.getAFK() ? theme.fills[1] : mCreating ? theme.fills[3] : theme.fills[2];
    c.quiet = gAgent.isDoNotDisturb();
    c.unreadNews = !mNoticeBadge.empty();
    c.muted = gSavedSettings.getBOOL("MuteAudio");
    c.talking = voiceOn();
    c.voiceOff = !LLVoiceClient::getInstance()->voiceEnabled();
    c.dark = style == "isoline_dark";
    c.heading = (90.f - mHeading) * DEG_TO_RAD;
    const S32 unread = gIMMgr ? gIMMgr->getNumberOfUnreadIM() : 0;
    const bool typing = mMessageNotices[0].typingUntil > now;
    if (unread > 0) mRidgeUnread.set(unread > 99 ? std::string("99+") : std::to_string(unread));
    else if (typing) mRidgeUnread.set("\xE2\x80\xA6");
    c.unreadText = &mRidgeUnread.wide;
    static const std::array<LLWString, 5> names{utf8str_to_wstring("Overview"), utf8str_to_wstring("Inventory"),
        utf8str_to_wstring("People"), utf8str_to_wstring("Search"), utf8str_to_wstring("Map")};
    static const LLWString north = utf8str_to_wstring("N"), labelText = utf8str_to_wstring("Label objects"),
        pauseText = utf8str_to_wstring("Pause needs"), resumeText = utf8str_to_wstring("Resume needs");
    for (size_t i = 0; i < names.size(); ++i) c.navNames[i] = &names[i];
    c.north = &north;
    c.labelText = &labelText;
    c.pauseText = story && AurexaRP::savedData()["options"]["paused"].asBoolean() ? &resumeText : &pauseText;
    // Move, then draw. A click sends a ripple out from the button it was on.
    const F32 dt = AeloMotion::frameSeconds();
    life.facing = c.heading;
    surveyHorizon(now, dt, still);
    surveyPeople(now);
    lightRidge(now, dt, still);
    moveRidgePeople(dt, still, calm);
    life.step(now, dt, still, mLightEffects || !gFocusMgr.getAppHasFocus(), over, overX, calm, unread > 0 || typing);
    std::array<F64, Ridge::MotionCount> tapped;
    for (size_t i = 0; i < tapped.size(); ++i) tapped[i] = life.buttons[i].tapped;
    life.press(c, dt);
    for (size_t i = 0; i < tapped.size(); ++i)
    {
        if (life.buttons[i].tapped == tapped[i]) continue;
        const LLRect box = i < size_t(Ridge::KeyCount) ? mRidgePlan.keys[i] :
            i < size_t(Ridge::AllTools) ? mRidgePlan.tools[i - size_t(Ridge::KeyCount)] :
            i == size_t(Ridge::AllTools) ? mRidgePlan.all : LLRect();
        if (!box.isEmpty()) life.ripple(F32(box.getCenterX()));
    }
    Ridge::Pen pen;
    pen.icon = [](AeloIcons::Icon icon, const LLRect& box, const LLColor4& tone, F32 stroke) { AeloRPDraw::icon(icon, box, tone, stroke); };
    pen.text = [](const LLWString& text, S32 x, S32 y, const LLColor4& tone, S32 room, F32 scale, S32 align, Ridge::Pen::Weight weight)
    {
        if (room > 0)
            print(text, x, y, tone, room, scale, align == 0 ? LLFontGL::LEFT : align == 1 ? LLFontGL::HCENTER : LLFontGL::RIGHT,
                ridgeFont(weight == Ridge::Pen::Bold));
    };
    pen.measure = [](const LLWString& text, F32 scale, Ridge::Pen::Weight weight)
    { return llceil(LLFontGL::scaledWindowFont(ridgeFont(weight == Ridge::Pen::Bold), scale)->getWidthF32(text.c_str())); };
    pen.portrait = [this](const LLRect& box, const LLColor4& ink, F32 alpha)
    {
        if (mImage && mImage->hasGLTexture())
            AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, LLColor4::white % alpha, LLColor4::white % alpha, mImage.get(),
                AurexaProfileDraw::cover(mImage->getWidth(), mImage->getHeight(), box.getWidth(), box.getHeight()));
        else
        {
            const S32 size = box.getHeight() * 3 / 5;
            AurexaProfileDraw::ellipse(box, mRidgePaper.raised % alpha);
            AeloRPDraw::icon(AeloIcons::Icon::Profile, centered(box.getCenterX(), box.getCenterY(), size, size), ink % alpha);
        }
    };
    pen.person = [this](const Ridge::Stander& who, const LLRect& box, F32 alpha)
    {
        for (const auto& person : mRidgePeople)
            if (&person.stand == &who) { AeloAvatarPortrait::draw(person.id, person.name, box, alpha); break; }
    };
    // Letters that are turned need a font whose glyphs are filtered.
    const auto* carved = LLFontGL::getFont(LLFontDescriptor("SansSerif", "AeloDrift24", U8(LLFontGL::FILTER_GLYPHS | LLFontGL::BOLD)));
    pen.carve = [carved](const LLWString& one, F32 x, F32 y, F32 turn, F32 size, const LLColor4& tone)
    {
        const AurexaProfileDraw::Placed placed(x, y, turn, size, size, carved->getWidthF32(one.c_str()) * .5f);
        carved->render(one, 0, 0.f, 0.f, tone, LLFontGL::LEFT, LLFontGL::VCENTER);
    };
    pen.spread = [carved](const LLWString& text) { return carved->getWidthF32(text.c_str()); };
    c.parcel = nullptr;
    if (place.standing())
    {
        mRidgeSign.set(place.name);
        mRidgeSignDetail.set(place.detail);
        if (!mRidgeSignDetail.wide.empty()) c.parcel = &mRidgeSignDetail.wide;
        Ridge::seat(life.knoll, mRidgePlan, mRidgeSign.wide, c.parcel != nullptr, pen);
    }
    life.knoll.age = place.age;
    life.knoll.step(sign && place.age < place.stay - .5f && (still || place.age > .34f), dt, still);
    Ridge::Painter(mRidgePlan, life, c, mRidgeLand, mRidgePaper, mRidgeBefore, pen).draw();
    if (life.busy()) dirtyRect();
}
