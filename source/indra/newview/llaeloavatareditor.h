/** Avatar editor: your shape and your skin in one window. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llaelobodyart.h"
#include "llaelomotionmath.h"
#include "llaeloscrollfloater.h"
#include "llaeloavatareditormath.h"
#include "llwearabletype.h"
#include <array>
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;
class LLViewerWearable;

class LLFloaterAeloAvatarEditor final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloAvatarEditor(const LLSD& key);

    // Opens on the shape or skin you are wearing. False when this is not the
    // window for it, and the classic editor should open instead.
    static bool open(LLWearableType::EType type);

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

protected:
    void onClickCloseBtn(bool app_quitting = false) override;

private:
    enum class Tab { Shape, Skin };
    enum class Look { Accent, Quiet, Chosen, Plain };
    enum class Drag { None, Rail, Figure, Before };
    enum class Send { None, Sending, Landing };

    struct Slider
    {
        S32 id = 0, group = -1; // group -1 is the hidden switch between female and male
        std::string name, low, high, words;
        F32 lowWeight = 0.f, highWeight = 1.f, saved = 0.f, mine = 0.f, order = 0.f;
        U32 sex = 0;
        AeloMotion::Spring knob;
        bool placed = false;
    };
    struct Step { S32 id = 0; F32 from = 0.f; };
    // One wearable being edited: the shape, or the skin.
    struct Kit
    {
        LLWearableType::EType type = LLWearableType::WT_SHAPE;
        LLViewerWearable* wearable = nullptr;
        LLUUID item;
        std::string name;
        bool modify = false, copy = false;
        std::vector<Slider> sliders;
        std::vector<Step> history;
        S32 group = 0, scroll = 0;
        bool onlyChanged = false;
    };
    // One of the skin's three pictures: what the saved skin has, what is on you
    // now, the last one everyone can see, my preview of a file, and an upload
    // that has arrived.
    struct Plate
    {
        LLUUID saved, shown, under, unit, asset;
        std::string file, note;
        F64 noteUntil = 0.;
        Send send = Send::None;
        F64 sentAt = 0.;
        bool preview = false;
    };
    struct Hit { LLRect box; std::function<void()> click; };
    struct Rail { LLRect box; S32 id = 0; };

    Kit& kit() { return mKits[mTab == Tab::Skin ? 1 : 0]; }
    S32 indexOf(const Kit& which) const { return &which == &mKits[1] ? 1 : 0; }

    void begin();
    void finish();
    void capture(Kit& which);
    void swapped(Kit& which);
    void upkeep();
    void readPlates();
    void land();
    void reapply(Kit& which);
    void dropUnits();
    void forget(const LLUUID& unit);

    void aim();
    void look();
    void turn(S32 direction);
    void clickFigure(S32 y);

    Slider* find(Kit& which, S32 id);
    bool fits(const Slider& slider) const;
    S32 changes(const Kit& which, S32 group) const;
    bool unsaved(const Kit& which) const;
    bool blocked(const Kit& which) const;
    bool savable(const Kit& which) const;
    std::vector<Slider*> rows();
    void apply(Kit& which, Slider& slider, F32 weight);
    void put(Kit& which, Slider& slider, S32 value, bool note);
    void slide(S32 x);
    void reset(S32 id);
    void undo();
    void revert();
    void save();
    void saveCopy();
    void finishCopy(LLWearableType::EType type, const LLUUID& item, std::string name);
    void seeBefore(bool on);
    void setMale(bool male);
    void pick(Tab tab);
    void choose(S32 group);
    void editValue(S32 id);
    void commitValue();
    void cancelValue();

    S32 previews() const;
    S32 sending() const;
    S32 uploadedCount() const;
    S32 uploadCost() const;
    void choosePlate(S32 plate);
    void tryFiles(S32 plate);
    void gotFiles(const std::vector<std::string>& files, S32 plate, const LLUUID& item);
    void fromInventory(S32 plate);
    void picked(S32 plate, const LLUUID& item, const LLUUID& asset);
    void dropPreview(S32 plate);
    void upload();
    void uploaded(S32 plate, const LLUUID& unit, const LLUUID& item, bool arrived, bool unsure, const LLUUID& asset,
                  const std::string& why);
    void say(const std::string& words);

    void button(const LLRect& box, const std::string& label, Look look, bool enabled, std::function<void()> click,
        const char* glyph = nullptr, bool small = true);
    void chip(const LLRect& box, const std::string& name, bool on, S32 count, std::function<void()> click);
    void drawTabs(const LLRect& row);
    void drawFigure(const LLRect& card);
    void drawHeight(const LLRect& card);
    LLRect drawShape(const LLRect& area);
    LLRect drawSkin(const LLRect& area);
    void drawPlate(S32 index, const LLRect& box, bool can);
    void drawList(const LLRect& area);
    bool drawRow(Slider& slider, const LLRect& row, const LLRect& area, bool can);
    void drawFoot(const LLRect& row);
    void drawButtons(const LLRect& row);

    std::array<Kit, 2> mKits;
    std::array<Plate, AeloAvatarEdit::plates> mPlates;
    std::vector<LLUUID> mUnits; // the previews this window made
    std::vector<Hit> mHits, mDoubles;
    std::vector<Rail> mRails;
    AeloBody::Figure mFigure;
    std::array<AeloMotion::Spring, 11> mGlow;
    AeloMotion::Spring mPill, mTurn;
    LLHandle<LLFloater> mPicker;
    LLLineEditor* mSearchField = nullptr;
    LLLineEditor* mValueField = nullptr;
    LLRect mFigureBox, mBodyBox, mListBox, mBeforeBox, mClip;
    std::string mQuery, mSaid;
    Tab mTab = Tab::Shape;
    Drag mDrag = Drag::None;
    F64 mNow = 0., mSaidAt = -100., mCopyAt = 0.;
    F32 mAngle = 0.f, mGrabAngle = 0.f, mLooked = 0.f;
    S32 mPlate = 0, mOver = -1, mHeldRail = -1, mEditing = -1, mGrabX = 0, mView = 0, mCopying = -1;
    bool mLive = false, mBefore = false, mTurning = false, mTurned = false, mMovedCamera = false, mAimNow = false;
    bool mAskClose = false, mNoted = false, mClipped = false;
};
