/** Unpacked: one window for everything objects hand you. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Each sender's things arrive as one parcel in that sender's colours. Pull its
 * tab to keep them all, or answer them one at a time. However many offers an
 * unpacker raises, they share this window instead of each opening its own. */
#pragma once
#include "llaelomotionmath.h"
#include "llaeloscrollfloater.h"
#include "llaelounpackmath.h"
#include <functional>
#include <string>
#include <vector>

class LLFloaterAeloUnpack final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloUnpack(const LLSD& key);

    // An object's offer arrived, or was asked for again from its chiclet.
    // False when it is not an offer this window shows.
    static bool toggle(const LLUUID& notice);

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool quitting) override;
    void draw() override;
    void drawFloaterContent() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    void onMouseCaptureLost() override;

private:
    enum class Fate { Waiting, Kept, Declined };
    enum class Act { None, Open, Toss, Flip };
    enum class Look { Accent, Quiet, Ink, InkQuiet, Word };
    struct Thing
    {
        LLUUID notice, owner;
        std::string parcel, from, sender, name, kind, type;
        bool group = false, own = false;
        Fate fate = Fate::Waiting;
        F64 left = 0.;              // when it starts to leave, once answered
        AeloMotion::Spring slot;    // its place in the list, so rows close up smoothly
        bool placed = false;
    };
    struct Hit { LLRect box; std::function<void()> click; };

    bool add(const LLUUID& notice);
    Thing* find(const LLUUID& notice);
    void prune();
    void fit();
    void advance(F32 seconds, F64 now, bool pointerInside);
    void stage(const std::string& parcel, F64 now);
    S32 waiting(const std::string& parcel) const;
    S32 parcels() const;
    S32 rows() const;
    bool busy(F64 now) const { return mAct != Act::None || now < mQuietUntil; }

    void answer(const LLUUID& notice, const char* button, F64 leaves);
    void keepAll();
    void declineAll();
    void blockOwner();
    void turn(bool back);
    void showInventory();

    void drawParcel(const LLRect& stage, F64 now);
    void drawFront(const LLRect& stage, F64 now, F32 alpha);
    void drawBack(const LLRect& stage, F32 alpha);
    void drawList(const LLRect& area, F64 now, F32 alpha);
    void drawRow(const Thing& thing, const LLRect& row, F32 alpha, bool live);
    void drawDone(const LLRect& area, F32 alpha);
    void drawBag(const LLRect& row, F64 now);
    void button(const LLRect& box, const std::string& label, Look look, bool enabled, F32 alpha, std::function<void()> click);

    std::vector<Thing> mThings; // in the order they arrived
    std::vector<Hit> mHits;
    std::vector<AeloUnpack::Line> mPostmark;
    std::string mParcel;        // the parcel on show: its owner and the object that sent it
    AeloUnpack::Wrap mWrap{};
    Act mAct = Act::None;
    F64 mActAt = 0., mActEnds = 0., mQuietUntil = 0., mLeaveAt = 0., mBumpAt = -10., mNow = 0.;
    AeloMotion::Spring mPull, mLean, mArrive, mForm, mTall, mDone;
    LLRect mTab, mListBox, mBag, mStageBox;
    S32 mGrabX = 0, mListScroll = 0, mTallShown = -1, mKept = 0, mDeclined = 0, mServed = 0;
    bool mBack = false, mTurnTo = false, mHeld = false, mClosing = false;
};
