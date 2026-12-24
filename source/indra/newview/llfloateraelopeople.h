/** People and chats in one window: the list on its left and the card on its right. LGPL-2.1-only. */
#pragma once
#include "llaelomotionmath.h"
#include "llavatarpropertiesprocessor.h"
#include "llpanel.h"
#include "llaeloscrollfloater.h"
#include "llrect.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <utility>
#include <vector>

class LLTextEditor;

// Everyone and every chat in one list: people asking to be friends, the chat
// around you, your chats, then friends and groups. One search looks through all
// of it, and through everyone in Second Life when nobody you know matches.
class LLPanelAeloPeople final : public LLAeloScrollPanel
{
public:
    LLPanelAeloPeople() : LLAeloScrollPanel(LLPanel::Params()) {}
    static LLPanelAeloPeople* create();
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    // all, friends, groups, nearby or blocked.
    void showTab(const std::string& tab);
    // Pinned chats stay at the top (AeloPinnedChats, per account).
    static bool pinned(const LLUUID& session);
    static void setPinned(const LLUUID& session, bool on);

private:
    enum class Kind { Nearby, Chat, Person, Group, Blocked, Everyone };
    enum class BlockFilter { All, People, Objects, Groups };
    struct Row
    {
        Kind kind = Kind::Person;
        LLUUID id, avatar; // id: the chat, the person or the group
        std::string section, name, detail, when;
        S32 unread = 0;
        bool online = false, group = false;
        std::string muteName;
        S32 muteType = 0;
    };
    struct Request { LLUUID notice, person; std::string name; };
    struct Hit { LLRect box; std::function<void()> click; std::string tip; };

    void rebuild();
    void open(const Row& row);
    void unblock(const Row& row);
    void answer(const LLUUID& notice, const char* button);
    void searchEveryone(const std::string& text);
    void newMenu(S32 x, S32 y);
    void rowMenu(const Row& row, S32 x, S32 y);
    void popup(const std::vector<std::pair<std::string, std::function<void()>>>& items, S32 x, S32 y);
    void drawRow(const Row& row, const LLRect& box, bool chosen, bool over);
    std::string typed() const;

    std::string mTab = "all", mQuery;
    std::string mBeforeBlocks = "all", mBlockStatus;
    BlockFilter mBlockFilter = BlockFilter::All;
    F64 mBlockStatusUntil = 0.;
    std::vector<Row> mRows, mFound;
    std::vector<Request> mRequests;
    std::vector<Hit> mHits;
    std::string mFoundFor, mFoundStatus;
    U64 mSearchToken = 0;
    bool mSearching = false;
    F64 mNextRebuild = 0.;
    S32 mCursor = -1, mHovered = -1;
    AeloMotion::Spring mScroll, mSelectTop, mRequestFade, mOnlyFriends;
    F32 mScrollTarget = 0.f;
    bool mSelectPlaced = false;
    LLRect mList;
    LLHandle<LLView> mMenu;
};

// About whoever you are talking to: their picture, what you can do together,
// what they may see and do, their voice, and your private note.
class LLPanelAeloAbout final : public LLAeloScrollPanel, public LLAvatarPropertiesObserver
{
public:
    LLPanelAeloAbout() : LLAeloScrollPanel(LLPanel::Params()) {}
    ~LLPanelAeloAbout() override;
    static LLPanelAeloAbout* create();
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    void onMouseCaptureLost() override;
    void processProperties(void* data, EAvatarProcessorType type) override;
    // The chat shown beside it. Someone picked from its list shows until the chat changes.
    void setSession(const LLUUID& session);

private:
    struct Hit { LLRect box; std::function<void()> click; };
    void setPerson(const LLUUID& person);
    void showNote();
    void saveNote();
    F32 over(size_t hit, bool lit); // how far the pointer lights the next place to click
    void drawPerson(S32 left, S32 right, S32& y);
    void drawGroup(S32 left, S32 right, S32& y);
    void drawPeople(S32 left, S32 right, S32& y, const std::string& title, const std::vector<std::pair<LLUUID, std::string>>& people);
    void button(const LLRect& box, const std::string& label, S32 look, std::function<void()> click);
    void toggle(const LLRect& box, const std::string& label, S32 slot, bool on, std::function<void()> click);

    LLUUID mSession, mPerson, mWatched;
    bool mSet = false, mPicked = false, mNoteLoaded = false, mDragging = false;
    std::string mNote, mNoteAnswer, mBorn;
    F64 mNoteAt = 0., mNextAsk = 0.; // when the grid told it; asks again until it does
    unsigned mHeard = 0;
    std::vector<Hit> mHits;
    char mLit[64]{};                // an address for each of them
    LLRect mVolume;
    AeloMotion::Spring mSwitch[8];
    S32 mScroll = 0, mTall = 0, mMouseX = -1, mMouseY = -1;
    AeloMotion::Spring mScrollAt;
    LLTextEditor* mNoteBox = nullptr;
};
