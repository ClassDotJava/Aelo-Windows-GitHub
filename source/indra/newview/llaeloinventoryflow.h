/** Inventory, Halo style: one slim flowing list. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Folders open in place, the chosen row shows its actions inside itself
 * (Wear, Add, Take off, Open, Show in classic), a small card previews the row
 * under the pointer, and the keyboard moves through it all. Only the rows on
 * screen are drawn, so very large inventories stay smooth. Tidy up opens the
 * inventory sorter. The classic inventory is one click away. */
#pragma once
#include "llaelomotionmath.h"
#include "llfloater.h"
#include "llinventorymodel.h"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

class LLLineEditor;

class LLFloaterAeloInventoryFlow final : public LLFloater
{
public:
    explicit LLFloaterAeloInventoryFlow(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;

private:
    void drawFloaterContent() override;
    enum class Filter { Everything, Received, Recent, Worn, Favorites };
    struct Row
    {
        LLUUID id, parent;
        std::string name, detail;
        S32 depth = 0;
        bool folder = false, open = false, worn = false, fresh = false;
        LLAssetType::EType type = LLAssetType::AT_NONE;
    };
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
    };

    void rebuild();
    void addFolder(const LLUUID& folder, S32 depth);
    Row rowFor(const LLInventoryObject* object, S32 depth) const;
    void toggle(const LLUUID& folder);
    void select(S32 index);
    void wear(const Row& row, bool replace);
    void open(const Row& row);
    void showClassic(const LLUUID& id);
    void drawRow(const Row& row, const LLRect& box, F32 alpha);
    void drawPreview(const Row& row);
    void chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click);
    void action(const LLRect& box, const std::string& label, bool primary, std::function<void()> click);

    Filter mFilter = Filter::Everything;
    std::vector<Row> mRows;
    std::set<LLUUID> mOpen;
    std::map<LLUUID, AeloMotion::Spring> mReveal; // folders opening: their rows slide and fade in
    std::vector<Hit> mHits;
    LLUUID mSelected, mHovered, mPressItem;
    std::string mQuery;
    LLLineEditor* mSearch = nullptr;
    AeloMotion::Spring mScroll, mSelectY;
    F32 mScrollTarget = 0.f;
    S32 mListTop = 0, mListBottom = 0, mMouseX = -1, mMouseY = -1, mPressX = 0, mPressY = 0;
    F64 mHoverSince = 0., mNextRebuild = 0.;
    bool mDirty = true;
};
