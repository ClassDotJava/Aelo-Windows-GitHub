/** Aelo Profile window from the redesign. LGPL-2.1-only. */
#pragma once

#include "llaeloprofilesave.h"
#include "llaeloscrollfloater.h"
#include "llfloaterprofile.h"
#include "llhandle.h"
#include "llpointer.h"
#include "llrect.h"
#include "lluuid.h"
#include "rpsocial.h"
#include <functional>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

class LLPanelProfileClassifieds;
class LLPanelProfileFirstLife;
class LLPanelProfilePicks;
class LLTextEditor;
class LLViewerFetchedTexture;

// The one profile window: cover and identity, the main actions, then About,
// Real life, Picks, Groups, Classifieds and Notes as tabs. Everything less
// common (pay, block, share, permissions, your own settings) is in the menu.
class LLFloaterAeloProfile final : public LLAeloScrollView<LLFloaterProfile>, public LLAvatarPropertiesObserver
{
public:
    explicit LLFloaterAeloProfile(const LLSD& key);
    ~LLFloaterAeloProfile() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void onClickCloseBtn(bool app_quitting = false) override;
    // One window per person, whichever tab it was asked to open on.
    bool matchesKey(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
        EAcceptance* accept, std::string& tooltip) override;
    void processProperties(void* data, EAvatarProcessorType type) override;

    // LLFloaterProfile: landmarks, search and links ask for these.
    void createPick(const LLPickData& data) override;
    void showPick(const LLUUID& pick_id = LLUUID::null) override;
    bool isPickTabSelected() override { return mTab == "picks"; }
    void refreshName() override {} // names are read again on every draw
    void showClassified(const LLUUID& classified_id = LLUUID::null, bool edit = false) override;
    void createClassified() override;

    // Your own profile as the grid last told an open window, if there is one.
    static bool answered(LLSD& answer, F64& when);
    // Asks for a fresh copy of it a moment from now, for every window that shows
    // it, unless a page holds work that an answer would replace.
    static void refreshOwn(F32 seconds = 2.f);

private:
    using Window = LLAeloScrollView<LLFloaterProfile>;
    void watch(const LLUUID& avatar);
    void show();   // what the grid answered, with your own changes on top
    void hear();   // how your changes are getting on
    void showTab(const std::string& tab);
    void layout();
    void makeRoom(); // for an equipped frame
    LLRect aboutCard() const;
    void drawContent(); // the cards, under the text and boxes that sit on them
    // Your own avatar ID, names, links and location, each with one-click copy.
    struct Detail { std::string label, value; };
    std::vector<Detail> details() const;
    void copyDetail(const std::string& what, const std::string& value);
    void drawDetails(const LLRect& area);
    void drawGroups(const LLRect& area);
    void openMenu();
    void openPermissions();
    void showPicture();
    void saveField(const std::string& field, const LLSD& value);
    void saveNotes();
    F32 over(const void* who, const LLRect& box); // how far the pointer lights it, gliding
    void tell(const std::string& note, F64 seconds = 4.);
    bool unsaved() const;
    S32 appearance() const;     // 0 full decorations, 1 calm, 2 plain (AeloProfileAppearance)
    bool stickersShown() const;

    struct Group { LLUUID id, picture; std::string name; LLPointer<LLViewerFetchedTexture> texture; };
    struct Pick { LLUUID id; std::string name; LLPointer<LLViewerFetchedTexture> texture; };

    LLUUID mAvatar;
    std::string mTab = "about";
    LLTextEditor* mAboutBox = nullptr;
    LLTextEditor* mNotesBox = nullptr;
    LLPanelProfileFirstLife* mRealLife = nullptr;
    LLPanelProfilePicks* mPickPanel = nullptr;
    LLPanelProfileClassifieds* mClassifiedPanel = nullptr;
    bool mLoaded = false, mRealEmpty = false;
    F64 mAskedAt = 0., mNextAsk = 0.; // asks again until the profile answers
    LLSD mAnswer;               // the grid's copy of what you can change
    F64 mAnsweredAt = 0.;
    unsigned mHeard = 0;
    std::map<std::string, AeloProfileSave::State> mSaves;
    std::set<std::string> mStarted; // what this window saves, so it says how that went
    LLUUID mPartner, mImage;
    LLDate mBorn;
    bool mHideAge = false, mInSearch = false;
    std::string mAccount, mPayment, mAbout, mNotes;
    LLPointer<LLViewerFetchedTexture> mTexture;
    std::vector<Group> mGroups;
    std::vector<Pick> mPicks;
    S32 mGroupTo = 0;           // how far the list is scrolled, and where it is now
    AeloMotion::Spring mGroupAt;
    std::string mNotesSeen;     // what the box held last frame, to notice typing
    F64 mNotesChanged = 0.;
    std::vector<std::pair<LLRect, std::function<void()>>> mHits;
    std::vector<std::pair<LLRect, std::string>> mBadgeTips; // what each badge beside the name is for
    std::string mCopied;        // which detail was just copied
    F64 mCopiedUntil = 0.;
    S32 mAppearanceOverride = -1; // Readable / Show art for this window only
    // The equipped frame's inner edge: everything sits inside it.
    S32 mInL = 0, mInT = 0, mInR = 0, mInB = 0;
    bool mFrameAside = false;   // the window is too narrow for the frame
    bool mGrown = false;        // it made room for one, once for each person shown
    bool mSecond = true, mRoomy = true; // which of the buttons fit beside the name
    S32 mNameRight = 0;         // where the name ends
    S32 mCover = 150;           // how tall the cover is now, on its way to what fits
    AeloMotion::Spring mCoverAt;
    bool mCards = true;         // Details and Picks have cards of their own
    S32 mActivityRoom = 0;      // what the activity card takes, whole or on one line
    bool mActivityChip = false; // no room for that card: it stands beside "Online" instead
    bool mHasActivity = false, mFresh = true;
    RPSocial::ActivityCard mActivity; // the last one, so it can slide away
    AeloMotion::Presence mRoom; // the room made for it above About
    AeloMotion::Spring mPage{1.f}; // a page fades in when it is turned to
    std::vector<LLRect> mFaces; // its cards
    char mRows[16]{};           // an address for each row of your details
    std::string mSaveNote;      // "Saved", "Could not save" at the bottom
    F64 mSaveNoteUntil = 0.;
    AeloMotion::Presence mSaveNoteShown;
    LLHandle<LLView> mMenu;
    LLHandle<LLFloater> mPermissions, mPicture;
};
