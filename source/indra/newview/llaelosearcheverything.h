/** Halo: Search everything. SPDX-License-Identifier: LGPL-2.1-only
 *
 * One box for going somewhere and for finding anything. Paste a map link, a
 * web address or "Region/128/128/25" and Enter goes there. Type words and it
 * looks through your landmarks, friends, groups, inventory, tools and settings
 * at once, then asks Second Life for places, groups and people. Chips narrow it
 * to one kind ("Friends" lists only your friends); the arrow keys move, Enter
 * acts, Ctrl+Enter does the second thing a row offers, Esc closes. */
#pragma once
#include "llaeloitemicons.h"
#include "llaelomotionmath.h"
#include "llaeloscrollfloater.h"
#include <array>
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;
class LLMessageSystem;

class LLFloaterAeloSearchEverything final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloSearchEverything(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    // Opens it (Ctrl+Shift+K and the search button of every layout).
    static void show();
    // Answers from Second Life. Those to somebody else's search go on to them.
    static void placesReply(LLMessageSystem* msg, void** data);
    static void groupsReply(LLMessageSystem* msg, void** data);

private:
    enum class Show { All, Friends, Places, Groups, People, Inventory, Tools, Settings, Count };
    // In the order they are listed. What Second Life answers comes last, so
    // nothing moves under your hand while the answers arrive.
    enum class Kind { Direct, Place, Person, Group, Inventory, Tool, Setting, AllPlaces, AllGroups, AllPeople, Count };
    struct Result
    {
        Kind kind = Kind::Direct;
        std::string title, detail, verb;
        std::function<void()> act;
        AeloItemIcons::Picture picture = AeloItemIcons::Picture::Object;
        LLUUID id;                  // whose or what it is
        std::string also;           // a second thing to do with it
        std::function<void()> alsoAct;
        Show more = Show::Count;    // set when this row only narrows the list
    };
    struct Hit { LLRect box; std::function<void()> click; };

    void search();
    void direct(const std::string& text);
    void ask(const std::string& text);
    void askPeople(const std::string& text);
    void regions();
    void build();
    void run(size_t index, bool also = false);
    void move(S32 by);
    void choose(Show what);
    bool wants(Show what) const { return mShow == Show::All || mShow == what; }
    static Show chipOf(Kind kind);

    std::vector<Result> mLocal, mAnswers; // yours, and Second Life's
    std::vector<Result> mResults;         // the two as listed
    std::vector<Hit> mHits;
    std::array<S32, size_t(Show::Count)> mCounts{};
    LLLineEditor* mQuery = nullptr;
    std::string mLastQuery = "\x01", mRegionWanted;
    Show mShow = Show::All;
    LLUUID mPlacesQuery, mGroupsQuery;
    U64 mPeopleToken = 0;
    S32 mWaiting = 0;                     // answers still to come
    F64 mAskAt = 0., mGiveUpAt = 0., mNextRegions = 0., mNextFriends = 0.;
    size_t mRegionCount = 0;
    S32 mSelected = 0, mMouseX = -1, mMouseY = -1;
    F32 mScrollTo = 0.f;
    bool mFollow = false, mLink = false;
    AeloMotion::Presence mOpen;
    AeloMotion::Spring mSelectY, mScroll;
};
