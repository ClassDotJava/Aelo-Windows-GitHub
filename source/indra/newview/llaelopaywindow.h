/** The pay note window, shared by Pay and Buy. SPDX-License-Identifier: LGPL-2.1-only
 *
 * You write the amount on a note made for whoever you pay, then press the
 * button or slide the note up to them. Amounts over L$200 turn the note over
 * and ask first. Pay (people, groups, objects) and both Buy windows fill in
 * who, how much and what happens on send(); this class does everything you see. */
#pragma once
#include "llaelomotionmath.h"
#include "llaelopaymath.h"
#include "llaelowindowmotion.h"
#include "llaeloscrollfloater.h"
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;

class LLFloaterAeloPayBase : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloPayBase(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override { return handleMouseDown(x, y, mask); }
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    void onMouseCaptureLost() override;

protected:
    enum class Kind { Person, Group, Thing };
    struct Who
    {
        Kind kind = Kind::Person;
        LLUUID id;            // whose picture; also chooses the note's pattern
        std::string name;     // Ava Thorne, Pier Bench
        std::string under;    // below the name
        std::string payee;    // who gets it: "slide the note up to Ava"
    };
    struct Thing { std::string icon, name, rights; };

    // Starts a fresh note. The windows call this each time they open.
    void begin(const Who& who);
    // Puts a name on the note now, or as soon as it arrives. `owner` is who gets
    // the money for the object shown; otherwise it is the person or group itself.
    void nameFor(const LLUUID& id, bool group, bool owner);
    // Does the paying. Called at most once for each note; false if it could not be sent.
    virtual bool send(S32 amount) = 0;
    void setAmount(S32 amount, bool writeField = true);
    std::string message() const; // what was written on the note
    void drawFloaterContent() override;

    Who mWho;
    std::string mVerb = "Pay";              // Pay or Buy
    std::vector<S32> mQuick;                // amounts offered as buttons
    bool mFree = true;                      // any amount may be typed
    bool mMemo = true;                      // a message goes with it
    bool mReady = true;                     // the price is known
    std::string mWaiting;                   // said on the button until then
    bool mListed = false;                   // Buy shows what is inside
    std::vector<Thing> mThings;
    std::string mListEmpty;
    std::string mTick;                      // an option under the list, empty for none
    bool mTicked = false;
    bool mEnterPays = true;                 // Buy needs a click, so Enter never buys by accident
    S32 mAmount = 0;

private:
    struct Hit { LLRect box; std::function<void()> click; };
    enum class Look { Quiet, Accent, Ink, InkQuiet };
    void go();                              // the main button, Enter, or sliding the note up
    void pay();
    void turnBack();
    void layout();
    void advance(F32 seconds, F64 now, bool pointerInside);
    void drawWho(const LLRect& body);
    void drawNote(const LLRect& note);
    void drawFront(const LLRect& note);
    void drawBack(const LLRect& note, bool live);
    void drawForm(const LLRect& body, const LLRect& note, bool settled);
    void drawReceipt(const LLRect& body, const LLRect& note);
    void drawPicture(const LLRect& box, F32 alpha);
    void drawList(const LLRect& area, F32 alpha);
    void button(const LLRect& box, const std::string& label, Look look, bool enabled, F32 alpha, std::function<void()> click);
    const std::string& payee() const { return mWho.payee.empty() ? mWho.name : mWho.payee; }

    void named(const LLUUID& id, const std::string& name, const std::string& account, bool owner);

    LLUUID mNaming;
    LLLineEditor* mAmountField = nullptr;
    LLLineEditor* mMemoField = nullptr;
    AeloPayNote::Stage mStage = AeloPayNote::Stage::Write;
    std::vector<AeloPayNote::Line> mPattern;
    S32 mInk = 0;
    AeloPayNote::Roll mRoll;
    AeloWindowMotion::Drive mArrive, mFlip, mReceipt, mForm;
    AeloMotion::Spring mDragX, mDragY, mRing, mAmountRight, mHave;
    F32 mFly = 0.f, mBurst = 1.f;
    AeloPayNote::Place mFrom;
    bool mHeld = false, mPlaced = false;
    S32 mGrabX = 0, mGrabY = 0, mListScroll = 0;
    S32 mPaidAmount = 0, mBalanceBefore = 0;
    F64 mOpened = 0., mSentAt = 0., mConfirmedAt = 0., mLeaveAt = 0.;
    std::vector<Hit> mHits;
    LLRect mNoteBox, mListBox;
};
