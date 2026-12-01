/** Aelo People from the redesign: its own window, and inside nearby chat. LGPL-2.1-only. */
#pragma once
#include "llaelomotionmath.h"

#include "llfloater.h"
#include "llpanel.h"
#include "llrect.h"
#include "llsd.h"
#include "lluuid.h"
#include <string>
#include <vector>

// Everyone you know: a segmented control (Nearby, Friends, Groups, Recent,
// Blocked), a filter, and a list with sections, avatar circles and the
// actions for the chosen row. The same panel fills the People window and
// opens inside nearby chat from "6 people nearby".
class LLPanelAeloPeople final : public LLPanel
{
public:
    explicit LLPanelAeloPeople(bool embedded) : LLPanel(LLPanel::Params()), mEmbedded(embedded) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    void showTab(const std::string& tab);
    static LLPanelAeloPeople* create(bool embedded);

private:
    struct Row
    {
        LLUUID id;
        std::string name, detail, section;
        S32 kind = 0; // 0 person, 1 group, 2 blocked entry, 3 "search everyone" action
        S32 status = 0; // 0 none, 1 online, 2 away
        std::string muteName;
        S32 muteType = 0;
    };
    void rebuild();
    void act(bool first);
    LLRect listArea() const;
    // The chosen person's card under the list: profile, teleport and, for
    // friends, what they may see and do.
    bool personCard() const;
    // Search all residents by name or username (the region's people search).
    void searchEveryone(const std::string& text);
    static LLUUID searchRowId();
    std::vector<Row> mSearchRows;
    std::string mSearchQuery, mSearchStatus;
    U64 mSearchToken = 0;
    bool mSearching = false;
    static constexpr S32 cardHeight = 176;
    S32 head() const { return mEmbedded ? 0 : 52; } // the window's title row
    bool mEmbedded = false;
    std::string mTab = "nearby";
    std::vector<Row> mRows;
    std::vector<std::pair<LLRect, S32>> mHits; // row rectangles from the last draw
    LLUUID mSelected;
    S32 mScroll = 0;
    F64 mNextRebuild = 0.;
    S32 mCounts[3] = {0, 0, 0};
};

class LLFloaterAeloPeople final : public LLFloater
{
public:
    explicit LLFloaterAeloPeople(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    void showTab(const std::string& tab) { if (mPanel) mPanel->showTab(tab); }
private:
    LLPanelAeloPeople* mPanel = nullptr;
};

// Your conversations as one list, in the same style. As the chat window's
// left rail (rail = true) it is always there: Pinned and Recent sections,
// All / People / Groups, a filter, unread counts, right-click to pin. Without
// the rail it opens over the messages from the Conversations button.
class LLPanelAeloConversations final : public LLPanel
{
public:
    explicit LLPanelAeloConversations(bool rail = false) : LLPanel(LLPanel::Params()), mRail(rail) {}
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    static LLPanelAeloConversations* create(bool rail = false);
    // Pinned chats stay at the top of the list (AeloPinnedChats, per account).
    static bool pinned(const LLUUID& session);
    static void setPinned(const LLUUID& session, bool on);
private:
    struct Hit { LLRect box; LLUUID id; std::string action; };
    // A line in the list: an open chat, or (in People and Groups) someone or a
    // group you can start a chat with.
    struct Entry
    {
        std::string section, action; // action: row (open chat), person, group, people (all friends)
        LLUUID id, avatar;
        std::string name, detail, when;
        S32 unread = 0;
        bool nearby = false, group = false, online = false;
    };
    std::vector<Entry> people(const std::string& query);
    std::vector<Entry> mExtra;
    std::string mExtraKey;
    F64 mExtraAt = 0.;
    const Hit* at(S32 x, S32 y) const;
    void open(const LLUUID& session);
    std::vector<Hit> mHits;
    S32 mScroll = 0;
    // Halo: the chosen chat's highlight slides to it.
    AeloMotion::Spring mSelectTop;
    bool mSelectPlaced = false;
    bool mRail = false;
    std::string mTab = "all";
    LLHandle<LLView> mMenu;
};
