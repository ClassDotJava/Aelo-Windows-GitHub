// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp. ISOLINE and MERIDIAN are drawn on Orbit's own
// buttons, so what the other Signature HUDs do in panels of their own happens
// here for both: a soft sound for what you do, the sign of a place you have
// just come to, and stepping back while nobody uses them.

// Whether the pointer is where the HUD stands.
bool Orbit::nearHud(S32 x, S32 y) const
{
    if (mRidge) return y <= mRidgePlan.tallest + 40;
    return y <= 140 || y >= getRect().getHeight() - 120 || (mSidekick && mBotBounds.pointInRect(x, y)) ||
        (mWings && (mPremiumActionTray.pointInRect(x, y) || mHaloMap.pointInRect(x, y) ||
            (mFirmament && (mHaloYou.pointInRect(x, y) || mHaloAlerts.pointInRect(x, y) || mHaloWhere.pointInRect(x, y)))));
}

void Orbit::liveSignature(F64 now, F32 dt)
{
    auto& live = mLiving;
    const bool still = AeloHudPack::reduceDockMotion() || AeloAppearance::tokens.reduceMotion || !AeloAppearance::tokens.premiumMotion;
    const bool fresh = now - live.seen > 20. || live.ridge != mRidge;
    live.seen = now;
    live.ridge = mRidge;
    const auto* capture = gFocusMgr.getMouseCapture();
    // What you point at. Rows that open under a resting pointer stay silent.
    const LLView* over = nullptr;
    if (!mPointerCovered && !capture && !mEditingTools)
        for (const auto* child : *getChildList())
            if (child->getRect().pointInRect(mMouse.mX, mMouse.mY) && child->getVisible() && child->getEnabled() &&
                dynamic_cast<const LLButton*>(child)) { over = child; break; }
    if (fresh)
    {
        live.place.reset();
        live.page = mPage;
        live.notice = mNoticeSince;
        live.unread = mUnreadIMs;
        live.until = now + 6.;
    }
    if (mPage != live.page)
    {
        if (live.page == Page::None) AurexaAudio::playSignature("open");
        else if (mPage == Page::None) AurexaAudio::playSignature("close");
        live.page = mPage;
        live.hush = now + .3;
    }
    if (over != live.over && over && !fresh && now > live.hush) AurexaAudio::playSignature("focus");
    live.over = over;
    // One tooth of the watch's rim at a time.
    if (mDialHeld)
    {
        const S32 tooth = llfloor(AeloNativePremium::Meridian::palette().hour * 2.f);
        if (tooth != live.tooth && live.tooth >= 0) AurexaAudio::playSignature("turn");
        live.tooth = tooth;
    }
    else live.tooth = -1;

    // The sign waits until the HUD itself has been drawn.
    static LLCachedControl<bool> signs(gSavedSettings, "RPOrbitArrival", true);
    const F64 opened = mRidge ? mRidgeLife.introAt + .9 : mSkyOpenedAt + 1.3;
    if (!signs()) live.place.reset();
    else if ((mRidge || mFirmament) && (still || now > opened) && live.place.step(now, dt) && mPage == Page::None)
        AurexaAudio::playSignature("arrive");

    // Stepping back is for whoever asked for it. News, a menu, the keyboard
    // and your pointer all bring the HUD out again. A pointer that has not
    // moved for a while may have left the window, and no longer counts.
    const bool news = mNoticeSince != live.notice || mUnreadIMs > live.unread;
    live.notice = mNoticeSince;
    live.unread = mUnreadIMs;
    const bool away = mHaloCalm && !mHaloPeek;
    const bool here = !mPointerCovered && gFocusMgr.getAppHasFocus() && now - mLastInput < 30. && (live.tucked && away ?
        mMouse.mY <= 24 || (!mRidge && mMouse.mY >= getRect().getHeight() - 44) : nearHud(mMouse.mX, mMouse.mY));
    const bool wanted = here || news || mPage != Page::None || mEditingTools || mDialHeld || mVoiceHeld || mHaloToast.visible() ||
        gFocusMgr.childHasMouseCapture(this) || gFocusMgr.childHasKeyboardFocus(this);
    if (live.calm && !away) live.until = now + 6.; // called back by its shortcut
    if (wanted) live.until = llmax(live.until, now + (news ? 8. : 3.));
    const bool tuck = SignatureRest::allowed() && (mRidge || mWings) && now > live.until;
    if (!mHaloCalm) live.tucked = false;
    if (tuck && !mHaloCalm)
    {
        live.tucked = mHaloCalm = mLayoutDirty = true;
        mHaloPeek = false;
    }
    else if (live.tucked && !tuck)
    {
        live.tucked = mHaloCalm = mHaloPeek = false;
        mLayoutDirty = true;
    }
    const bool calm = mHaloCalm && !mHaloPeek;
    if (live.calm && !calm && !fresh) AurexaAudio::playSignature("wake");
    live.calm = calm;
}

// Halo: the last nearby lines float in the free corner left of the dock. They
// stay where they are while the HUD is tucked away, but then only new ones show.
void Orbit::nearbyLines(bool alone)
{
    if (mPage != Page::None) return;
    const auto lines = alone ? AeloNearbyRibbon::drawNew : AeloNearbyRibbon::draw;
    const S32 wide = getRect().getWidth(), most = llmin(340, wide / 3);
    if (mSidekick) lines(mBotRadiusX < 0.f ? wide - 16 - most : 16, 62, most);
    else if (mRidge) lines(16, mRidgeShelf, most);
    else if (mBar)
    {
        const auto style = AurexaGlass::premiumStyle();
        const bool signature = !AeloHudPack::active() && AeloNativePremium::find(style) && AeloNativePremium::isSignature(style);
        const bool tray = signature && !mPremiumActionTray.isEmpty();
        const S32 room = (tray ? mPremiumActionTray.mLeft : mManaged.actions.left) - 48;
        if (tray && room < 220)
        {
            // At high scale preserve the text field and avoid the rail, including
            // on short screens where the last message reaches the navigation keys.
            const S32 bottom = mPremiumActionTray.mTop + 12;
            lines(!mHaloRail.isEmpty() && mHaloRail.mBottom < bottom + 172 ? mHaloRail.mRight + 12 : 16, bottom, most);
        }
        else lines(16, 20, llmax(0, room));
    }
}
