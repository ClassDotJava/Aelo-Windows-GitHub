/** Aelo Try On (the Try-On Queue). SPDX-License-Identifier: LGPL-2.1-only
 *
 * Drag clothing folders onto the window (or right-click them in your
 * inventory and choose Try on queue). Aelo remembers how you look now, then
 * dresses you in each one in turn: every look starts from your own outfit, so
 * nothing piles up from the last one. Each look gets a picture from the same
 * camera and light (the Outfits window's "You, now" picture), shown as a card.
 * Love or Pass each look, see it side by side with the one before, then wear
 * it, save it as an outfit, or go back to how you looked. */
#pragma once
#include "llaeloscrollfloater.h"
#include "llaeloavatarphoto.h"
#include "llaelomotionmath.h"
#include "llviewertexture.h"
#include <functional>
#include <memory>
#include <string>
#include <vector>

class LLFloaterAeloTryOn final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloTryOn(const LLSD& key) : LLAeloScrollFloater(key) {}
    // Adds a clothing folder and opens the window. Several selected folders
    // arrive one call each; the first look goes on once they are all in.
    static void add(const LLUUID& folder);

    bool postBuild() override;
    void draw() override;
    void onClose(bool app_quitting) override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data,
        EAcceptance* accept, std::string& tooltip_msg) override;

private:
    enum class Mark { None, Love, Pass };
    struct Picture
    {
        LLPointer<LLViewerTexture> texture;
        S32 width = 0, height = 0;
        std::size_t key = 0; // the outfit it shows (AeloAvatarPhoto::outfitKey)
        F64 at = 0.;         // when it arrived, for its fade in
    };
    struct Look
    {
        LLUUID folder;       // null for how you looked before you started
        std::string name;
        S32 items = 0;
        Mark mark = Mark::None;
        Picture picture;
    };
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
    };

    void append(const LLUUID& folder);
    void begin();
    void firstLook();
    void go(S32 index);
    void restore();
    void saveAsOutfit();
    void setMark(Mark mark);
    void picture();
    void status(const std::string& text);
    bool busy() const;
    bool dressing() const;

    void drawHeader(S32 W, S32 H);
    void drawEmpty(const LLRect& area);
    void drawStage(const LLRect& area);
    void drawShot(const LLRect& box, S32 index, const std::string& tag, bool arrows);
    void drawLooks(const LLRect& area);
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click,
        bool enabled = true, bool on = false, const std::string& icon = std::string());

    std::vector<Look> mLooks;
    uuid_vec_t mStart;      // what you wore before the first look
    S32 mIndex = 0;         // the look you have on
    S32 mPrevious = -1;     // the look before it, for side by side
    bool mSideBySide = false;
    bool mStarted = false, mBeginQueued = false, mAutoNext = false;
    // Pictures wait for the outfit to arrive and load, like You, now.
    std::unique_ptr<AeloAvatarPhoto::Preload> mLoading;
    bool mPictureQueued = false;
    F64 mLoadingSince = 0., mChangedAt = 0., mWearingSince = 0.;
    S32 mCofSeen = -1;
    std::vector<Hit> mHits;
    S32 mMouseX = -1, mMouseY = -1, mScroll = 0, mSideLeft = 0;
    bool mDropHover = false;
    F64 mDropAt = 0.;
    std::string mStatus;
    F64 mStatusAt = 0.;
};
