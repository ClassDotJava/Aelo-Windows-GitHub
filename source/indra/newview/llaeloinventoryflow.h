/** The inventory: one slim list that stays quick with any number of things.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Folders open in place. Pointing at a row shows Add, Wear and More on it, the
 * tick boxes and Ctrl or Shift choose several, and the bar at the bottom acts on
 * them and can undo. A wide window lists the folders on the left and shows the
 * one you are in beside them, with its folders as cards. Resting on a folder
 * while dragging slides out panels with what is inside (llaeloinventoryfan.inc).
 * Only the rows on screen are drawn. Every way to open an
 * inventory leads here; the older window is only built hidden, because its
 * rules for moving, dropping and pasting are used from here. Any folder can
 * also be shown in a window of its own, as many at once as you like. */
#pragma once
#include "llaeloinventoryfanmath.h"
#include "llaeloinventorylist.h"
#include "llaelomotionmath.h"
#include "llaeloscrollfloater.h"
#include "llinventorymodel.h"
#include "llinventoryobserver.h"
#include <array>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

class LLFolderBridge;
class LLInvFVBridge;
class LLInventoryPanel;
class LLLineEditor;
class LLPanel;
class LLView;
namespace AeloNativePremium::Isoline { struct Paper; }
namespace AeloInventoryFan { struct Look; }
namespace AeloItemDraw { struct FolderPaint; }

class LLFloaterAeloInventoryFlow final : public LLAeloScrollFloater
{
public:
    // A counter lets Home respond to navigation without sharing folder IDs.
    inline static U32 folderOpenSerial = 0;
    explicit LLFloaterAeloInventoryFlow(const LLSD& key);
    ~LLFloaterAeloInventoryFlow() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleUnicodeCharHere(llwchar letter) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data,
        EAcceptance* accept, std::string& tooltip_msg) override;
    void onMouseCaptureLost() override;

    // Shows one thing in the folder it lives in. Without `open`, only when the
    // window is already on screen.
    static void reveal(const LLUUID& id, bool open = true);
    // Another window: this folder alone, or the whole inventory when null.
    static void openWindow(const LLUUID& folder, const LLFloater* beside = nullptr);
    // Opens it to choose something for this person.
    static void giveTo(const LLUUID& person, const std::string& name);
    static bool onScreen();
    // What is chosen, for tools that work on a selection (packer, creator, uploads).
    static uuid_vec_t chosen();
    // The hidden classic list, whose permission and drop rules are used here.
    static LLInventoryPanel* rules();

private:
    enum class View { All, New, Wearing, Favorites, Photos };
    enum class Ask { None, Move, Give, Rename, NewFolder };
    struct Row
    {
        LLUUID id, parent;
        S32 depth = 0;
        bool folder = false, open = false;
    };
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
        std::string tip;
    };
    struct Choice
    {
        std::string label;
        std::function<void()> go;
        bool line = false; // a line above it
    };
    struct Place
    {
        std::string name, under;
        std::function<void()> go;
    };
    // Everything you own, flattened for searching. Built a little each frame.
    struct Index
    {
        std::vector<AeloInventoryList::Entry> entries;
        std::vector<LLUUID> ids;
        std::vector<int> sizes, fresh, favorites;
        std::unordered_map<LLUUID, int> at;
        std::vector<std::pair<LLUUID, int>> waiting; // folders still to read
    };
    // One list of everything for all inventory windows.
    struct Shared
    {
        Index index, next;
        bool reading = false, stale = true, ready = false;
        F64 nextRead = 0.;
        U32 frame = 0, serial = 1, arrivals = 0;
    };
    static Shared& shared();
    struct Watch final : public LLInventoryObserver
    {
        explicit Watch(LLFloaterAeloInventoryFlow* owner) : owner(owner) {}
        void changed(U32 mask) override;
        LLFloaterAeloInventoryFlow* owner;
    };

    void drawFloaterContent() override;
    static void revealInMain(const LLUUID& id, bool open);
    LLUUID home() const; // the folder this window starts at
    void nameWindow();
    void readMore(F64 now);
    static void readAll(F64 now);
    bool inHome(int index) const;
    uuid_vec_t matches() const;
    void rebuild(F64 now);
    void addChildren(const LLUUID& folder, S32 depth);
    // One list without folders: favourites and search results.
    // New and Wearing list their things inside the folders they live in.
    bool grouped() const { return mView == View::New || mView == View::Wearing; }
    bool flat() const { return !grouped() && (mView != View::All || !mWords.empty()); }
    std::set<LLUUID>& shut() { return mShut[mView == View::New ? 1 : 0]; }
    void addGrouped();
    S32 find(const LLUUID& id) const;
    void show(const LLUUID& id);
    void setQuery(const std::string& text);
    void setView(View view);

    void toggle(const LLUUID& folder);
    // Wide windows: the folder you are in, beside the list of all folders.
    bool browsing() const { return mWide && mView == View::All && mWords.empty(); }
    LLUUID here() const { return mPlace.notNull() ? mPlace : home(); }
    void enter(const LLUUID& folder, bool following = false);
    void addTree(const LLUUID& folder, S32 depth);
    void arrange();
    LLRect boxOf(S32 index) const; // where a row or card is right now
    LLUUID treeAt(S32 x, S32 y) const;
    void switchCards();
    void closeFolders();
    class Fan; // panels and the carried card, above every window
    AeloInventoryFan::Look look() const;
    bool offer(const LLUUID& folder, MASK mask, bool drop, EDragAndDropType type, void* cargo, EAcceptance* accept, std::string& tip);
    void moved(const LLUUID& id, const LLUUID& from, const LLUUID& folder);
    void step(S32 by);
    void mark(const LLUUID& id);
    void press(const LLUUID& id, MASK mask);
    LLUUID rowAt(S32 x, S32 y) const; // the row under the pointer right now
    uuid_vec_t acting(const LLUUID& id) const;
    std::string naming(const uuid_vec_t& ids) const;
    void said(const std::string& text, std::function<void()> undo = {});

    std::string verb(const LLUUID& id) const;
    void act(const LLUUID& id);
    void activate(const LLUUID& id, MASK mask);
    void wear(const uuid_vec_t& ids, bool replace);
    void takeOff(const uuid_vec_t& ids);
    void bin(const uuid_vec_t& ids);
    void binWorn(const uuid_vec_t& ids);
    void move(const uuid_vec_t& ids, const LLUUID& folder);
    void give(const uuid_vec_t& ids, const LLUUID& person, const std::string& name);
    void rename(const LLUUID& id, const std::string& name);
    void copy(const uuid_vec_t& ids, bool cut);
    static LLFolderBridge* bridge(const LLUUID& folder);
    static LLInvFVBridge* rulesFor(const LLUUID& id);
    void askMarket(const uuid_vec_t& ids, bool removes, std::function<void(LLFloaterAeloInventoryFlow&)> go);
    void choose(const uuid_vec_t& ids, const LLUUID& id, const std::string& what);
    void create(const LLUUID& folder, const std::string& type);
    void talk(const uuid_vec_t& ids);
    std::function<void()> wornNow() const;

    void ask(Ask what, const uuid_vec_t& ids);
    void answer();
    void findPlaces();
    void openMenu(std::vector<Choice> choices, S32 x, S32 y);
    void openItemMenu(const LLUUID& id, S32 x, S32 y);
    void openNewMenu(const LLUUID& folder, S32 x, S32 y);
    void sortNewestFirst(bool newest);
    void openWindowMenu(S32 x, S32 y);

    void drawRow(const Row& row, const LLRect& box, S32 rowIndex, F32 alpha);
    void drawTree(const LLRect& area);
    void drawCard(const Row& row, const LLRect& box, F32 alpha);
    void drawListViews(const LLRect& area, S32 wearing, S32 tidy);
    void drawIsolineViews(const LLRect& area, bool sidebar, S32 wearing, S32 tidy);
    LLRect drawStudioHeader(LLRect& body, S32 wearing, S32 tidy);
    LLRect drawHeader(LLRect& body, S32 wearing, S32 tidy);
    void drawBar(const LLRect& bar);
    void drawMenu();
    void drawPicture();
    void button(const LLRect& box, const std::string& label, S32 look, std::function<void()> click, const std::string& tip = {}, F32 alpha = 1.f);
    void glyph(const LLRect& box, const std::string& icon, std::function<void()> click, const std::string& tip, F32 alpha = 1.f, bool quiet = false);

    Watch mWatch;
    View mView = View::All;
    View mBeforePhotos = View::All;
    LLPanel* mPhotos = nullptr; // Local files, never inventory rows or drag payloads.
    std::vector<Row> mRows;
    std::set<LLUUID> mOpen, mChosen;
    std::array<std::set<LLUUID>, 2> mShut; // folders closed in Wearing and in New
    S32 mGroupedShown = 0;
    std::map<LLUUID, S32> mGroupedIn; // listed things inside each folder
    std::map<LLUUID, AeloMotion::Spring> mReveal; // folders just opened: their rows slide in
    std::vector<Hit> mHits;
    std::vector<std::pair<LLRect, LLUUID>> mCrumbs; // things can be dropped on these too

    bool mWide = false, mStudio = false;
    LLUUID mPlace; // the folder shown while browsing, null for the first
    AeloInventoryFan::Layout mLayout;
    std::vector<Row> mTree;
    LLRect mTreeBox;
    AeloMotion::Spring mTreeScroll, mFade;
    F32 mTreeTarget = 0.f;
    bool mTreeShow = false, mFromTree = false;
    struct Card
    {
        AeloMotion::Spring lift, open;
        uuid_vec_t peeks; // two things to show, those with a picture first
        bool read = false;
    };
    std::map<LLUUID, Card> mCards;
    std::vector<std::pair<LLUUID, LLUUID>> mMoved; // what the last drop moved, and from where
    LLUUID mMovedTo;
    F64 mMovedAt = 0.;
    std::vector<std::string> mWords;
    std::string mQuery;
    LLUUID mHome; // null for the whole inventory
    std::string mNamed;
    int mHomeAt = -1; // where that folder is in the shared list
    U32 mSeen = 0;
    uuid_vec_t mFresh, mFavorites; // of this window
    bool mDirty = true;
    F64 mNextRows = 0.;

    LLUUID mCurrent, mAnchor, mHovered, mDrop, mPending;
    F64 mHoverSince = 0., mDropSince = 0.;
    AeloMotion::Spring mScroll, mBarHeight, mHoverFade, mMenuFade;
    F32 mScrollTarget = 0.f;
    LLRect mList;
    const AeloNativePremium::Isoline::Paper* mIsoline = nullptr;
    const AeloItemDraw::FolderPaint* mFolderPaint = nullptr;
    S32 mMouseX = -1, mMouseY = -1;
    LLUUID mPressed;
    S32 mPressX = 0, mPressY = 0;

    std::vector<Choice> mMenu;
    LLRect mMenuBox;
    LLHandle<LLView> mFull; // the right-click menu, which may reach past the window

    Ask mAsk = Ask::None;
    uuid_vec_t mAskIds;
    std::string mAskText;
    std::vector<Place> mPlaces;
    std::vector<LLUUID> mRecent; // folders things were moved to lately
    LLUUID mGiveTo;
    std::string mGiveName;
    std::string mSaid;
    std::function<void()> mUndo;
    F64 mSaidUntil = 0.;

    LLLineEditor* mSearch = nullptr;
    LLLineEditor* mAnswer = nullptr;
};
