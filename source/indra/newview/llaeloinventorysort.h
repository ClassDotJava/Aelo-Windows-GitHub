// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaeloinventorysortpolicy.h"
#include "llaeloscrollfloater.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

// Inventory sorter. Loose things at the top of your inventory and in Received
// Items are filed into a "Sorted" folder with plain category folders (Avatar,
// Clothing, Shoes, Hair, Animations & poses, Boxes to unpack, Demos, ...).
// Your own rules come first: "names with doux or [AV] go to Hair" sends a match
// to your folder called Hair wherever it is (or a new Sorted > Hair). Store
// folders move whole; your own system folders and anything inside your folders
// are never touched. Things it is not sure about are left unticked and are never
// filed automatically. Review first, then apply; Undo puts the last sort back.
namespace AeloInventorySort
{
struct Proposal
{
    LLUUID id, from;
    bool folder = false;
    std::string name, fromName;
    Bucket bucket = Bucket::Other;
    std::string destination;  // the folder it goes into
    LLUUID target;            // your existing folder (rules), else null: Sorted > destination
    bool rule = false, sure = true;
    std::string why;          // "your rule doux", "its name", "the items inside", ...
};
// Where a proposal goes, for showing: "Sorted > Hair" or "Hair".
std::string where(const Proposal& proposal);
// What would move now. `loading` counts folders still downloading (they are
// asked for and show up on a later scan).
std::vector<Proposal> scan(size_t& loading);
// Moves the chosen proposals; `done(moved, skipped)` runs when finished.
void apply(const std::vector<Proposal>& chosen, std::function<void(int, int)> done);
bool canUndo();
int undo();
// Your rules, saved for this account (AeloInventorySortRules).
std::vector<Rule> rules();
void setRules(const std::vector<Rule>& rules);
// Every frame after login: files new deliveries when AeloInventoryAutoFile is on.
void update();
}

class LLFloaterAeloInventorySort final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloInventorySort(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

private:
    void rescan();
    void status(const std::string& text);
    void addRule();
    void layout();
    std::vector<size_t> shown() const; // proposals passing the chip filter
    std::vector<AeloInventorySort::Proposal> mProposals;
    std::vector<bool> mTicked;
    std::vector<AeloInventorySort::Rule> mRules;
    std::string mFilter;  // "" all, "?" not sure, else a destination
    std::string mStatus;
    F64 mStatusAt = 0.;
    size_t mLoading = 0;
    S32 mScroll = 0, mRuleScroll = 0;
    LLRect mList, mRulesCard;
    struct Hit { LLRect box; std::function<void()> fn; };
    std::vector<Hit> mHits;
    bool mBusy = false;
};
