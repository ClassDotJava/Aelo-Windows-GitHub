/** Aelo area search: find objects around you by name, owner or description. LGPL-2.1-only. */
#pragma once

#include "llaeloscrollfloater.h"
#include "llrect.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;

namespace AeloAreaSearch
{
// Every object-properties reply passes through here (from LLSelectMgr), so
// names asked for by the search, and any seen while hovering, are kept.
void properties(const LLUUID& object, const std::string& name, const std::string& description,
    const LLUUID& owner, const LLUUID& group, bool forSale, S32 price);
}

// Objects in the region or within a chosen range, nearest first, with their
// names and owners. Choose one to put a beacon on it, look at it, teleport
// next to it or inspect it.
class LLFloaterAeloAreaSearch final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloAreaSearch(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

private:
    struct Row
    {
        LLUUID id;
        std::string name, owner, description;
        F64 distance = 0.;
        F32 bearing = 0.f; // degrees, relative to where you face
        bool known = false, mine = false, scripted = false, forSale = false;
        S32 price = 0;
    };
    struct Hit
    {
        LLRect rect;
        std::function<void()> click, twice;
    };
    void rebuild();
    void hit(const LLRect& box, std::function<void()> click, std::function<void()> twice = {});
    bool over(const LLRect& box) const;
    void act(const std::string& action, const Row& row);

    LLLineEditor* mFilter = nullptr;
    std::vector<Row> mRows;
    std::vector<Hit> mHits;
    LLUUID mSelected;
    std::string mKind = "all";
    S32 mRange = 0; // metres; 0 is the whole region
    S32 mScroll = 0, mMaxScroll = 0, mMouseX = -1, mMouseY = -1;
    S32 mTotal = 0, mNamed = 0;
    F64 mNextRebuild = 0., mNextAsk = 0.;
};
