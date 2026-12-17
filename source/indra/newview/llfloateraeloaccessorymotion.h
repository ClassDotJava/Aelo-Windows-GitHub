// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llaeloaccessorymotion.h"
#include "llagentcamera.h"
#include "llaeloscrollfloater.h"

#include <array>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class LLPanelAeloChainPreview;

// Motion: jewelry, hair, clothes and the wind on them. The stage is an opening onto
// the world with the camera on you, so you try settings on what you really
// wear. While the camera is taken, a practice necklace stands in.
class LLFloaterAeloAccessoryMotion final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloAccessoryMotion(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    void onMouseCaptureLost() override;

private:
    // The first three in the order of AeloAccessoryMotion::Type.
    enum Tab { Jewelry, Hair, Clothes, Wind };
    static AeloAccessoryMotion::Type typeOf(Tab tab) { return AeloAccessoryMotion::Type(tab); }
    struct Hit
    {
        LLRect rect;
        std::function<void()> click;
        std::function<void(S32, S32)> drag;
    };

    // The list
    void refreshItems(bool opening);
    void suggest(Tab tab);
    void add(const LLUUID& id, AeloAccessoryMotion::Type type);
    void remove(const LLUUID& id);
    void touched(const LLUUID& id); // a setting of this one was changed
    void save();
    void reset();
    const AeloAccessoryMotion::Item* item(const LLUUID& id) const;
    std::vector<const AeloAccessoryMotion::Item*> listed(AeloAccessoryMotion::Type type) const;

    // The stage
    bool cameraFree() const;
    void frame(bool glide);
    void giveBack();
    void advance();
    void ray(S32 x, S32 y, LLVector3& from, LLVector3& way) const;
    void drawFrame();
    void drawStage();
    void drawLines(const std::vector<std::vector<LLVector3>>& lines, F32 half, const LLColor4& color);
    bool nearLine(S32 x, S32 y) const; // where the movement of your clothes starts
    void moveLine(S32 x, S32 y);
    bool paint(S32 x, S32 y, bool first); // false where there is no cloth under the mouse
    void drawFeel(); // what is loose and what is held, while you paint

    // Painting, top to bottom. Each returns where the next thing goes.
    S32 drawList(S32 y);
    S32 drawJewelry(S32 y);
    S32 drawHair(S32 y);
    S32 drawClothes(S32 y);
    S32 drawWind(S32 y);
    S32 drawShared(S32 y);
    void drawTabs();
    void drawFoot();
    void hit(LLRect box, std::function<void()> click);
    void drag(LLRect box, std::function<void(S32, S32)> move);
    bool over(const LLRect& box) const;
    S32 slider(S32 y, const std::string& label, const std::string& value, F32 at, std::function<void(F32)> put, bool usable = true);
    S32 toggle(S32 y, const std::string& label, bool on, std::function<void()> flip);
    void knob(const LLRect& track, const std::string& key, bool on);
    F32 glide(const std::string& key, F32 to); // a value that follows, for small movements
    bool chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click);

    LLPanelAeloChainPreview* mPreview = nullptr;
    std::vector<AeloAccessoryMotion::Item> mItems;
    std::map<LLUUID, AeloAccessoryMotion::Profile> mDrafts;
    std::set<LLUUID> mChanged;
    std::array<LLUUID, 3> mPicked;
    std::array<bool, 3> mSuggested{};
    Tab mTab = Jewelry;
    bool mAdding = false, mStrands = false, mNet = false;
    enum Brush { NoBrush, Loosen, Hold, Erase } mBrush = NoBrush;
    F32 mBrushSize = .09f; // metres
    std::string mSaid;
    F64 mRefreshAt = 0.;

    std::vector<Hit> mHits;
    std::function<void(S32, S32)> mDrag;
    LLRect mStage, mBody, mClip;
    bool mClipping = false;
    std::array<S32, 4> mScroll{};
    S32 mMaxScroll = 0, mMouseX = -1, mMouseY = -1;

    bool mLive = false, mTaken = false, mOrbiting = false, mPulling = false, mLining = false, mPainting = false;
    LLAgentCamera::PhotoView mBefore;
    LLVector3d mStood;
    LLRect mFramed, mSeen; // the stage in the window, and on the screen
    F32 mYaw = .25f, mPitch = .04f, mZoom = 1.f;
    S32 mFromX = 0, mFromY = 0;

    std::string mMode = "stop";
    AeloAccessoryMotion::Play mMoves;
    F64 mLast = 0.;
    F32 mTime = 0.f, mStep = 0.f;
    std::map<std::string, F32> mGlides;
    std::array<F32, 120> mPast{};
    F32 mPastOwed = 0.f;
};
