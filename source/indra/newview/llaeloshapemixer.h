/** Aelo Shape Mixer. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Combine chosen parts of two shapes while keeping the rest of your look.
 * Your base is the shape you wear; pick another shape to borrow from, choose
 * Head only, Body only or Custom parts on a figure, set how much of each part
 * to blend, and the mix shows on your avatar as you go. Save it as a new
 * shape: both original shapes stay as they are. Only shapes you may copy and
 * change can be mixed. Layout: design/shape-mixer-2026/mockup.html. */
#pragma once
#include "llfloater.h"
#include "lluuid.h"
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

class LLViewerWearable;

class LLFloaterAeloShapeMixer final : public LLFloater
{
public:
    explicit LLFloaterAeloShapeMixer(const LLSD& key) : LLFloater(key) {}
    // Opens the window ready to borrow from this shape (inventory right-click).
    static void borrowFrom(const LLUUID& item);

    // The parts of a shape, each a set of shape sliders.
    enum class Part { Eyes, Nose, Mouth, Jaw, Ears, Head, Torso, Shoulders, Chest, Waist, Hips, Arms, Hands, Legs, Feet,
                      Height, Neck, Build, Count, None = Count };
    static constexpr S32 partCount = S32(Part::Count);
    // Which part a shape slider belongs to (None: always kept from your base).
    static Part partOf(S32 param, const std::string& editGroup);
    static const char* partName(Part part);

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    enum class Mode { Head, Body, Custom };
    struct Shape
    {
        LLUUID item;
        std::string name;
        bool allowed = false; // you may copy and change it
        bool gives = false;   // you may give it away
    };
    struct Choice
    {
        Mode mode = Mode::Custom;
        std::array<bool, partCount> on{};
        std::array<F32, partCount> blend{};
    };
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
    };

    void findShapes();
    void captureBase();
    void loadDonor(const LLUUID& item);
    void donorArrived(LLViewerWearable* wearable, const LLUUID& item);
    void choose(const Shape& shape);
    void setMode(Mode mode);
    void toggle(Part part);
    void remember();
    void undo();
    void apply();
    void putBack(bool show = true);
    void save();
    void status(const std::string& text);
    F32 mixed(S32 param, bool after) const;
    bool ready() const;
    bool usable(const Shape& shape) const;

    void drawSteps(const LLRect& area);
    void drawFigure(const LLRect& area);
    void drawBlends(const LLRect& area);
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled = true,
        bool on = false);
    void chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click);

    LLViewerWearable* mWearable = nullptr; // your base: the shape you wear
    LLUUID mBaseItem, mDonorItem, mPending, mAccount;
    std::string mBaseName, mDonorName;
    std::map<S32, F32> mBase, mDonor; // shape slider weights
    std::map<S32, Part> mParts;
    std::vector<Shape> mShapes;
    Choice mChoice;
    std::vector<Choice> mHistory;
    bool mBaseGives = false; // your base may be given away, and so may the mix
    F64 mSavingAt = 0.;
    bool mBaseAllowed = false, mBefore = false, mPickBase = false, mSaving = false, mChanged = false;
    U32 mGeneration = 0;
    F64 mShapesAt = -100.;
    S32 mListScroll = 0, mBlendScroll = 0, mDragging = -1, mListLeft = 0, mBlendLeft = 0;
    std::vector<std::pair<LLRect, S32>> mTracks; // slider track, part
    std::vector<Hit> mHits;
    S32 mMouseX = -1, mMouseY = -1;
    std::string mStatus;
    F64 mStatusAt = 0.;
};
