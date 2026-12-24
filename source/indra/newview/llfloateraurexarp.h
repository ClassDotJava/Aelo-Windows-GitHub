#pragma once
#include <functional>
#include <vector>
#include "llfloater.h"
#include "llrect.h"
#include "llaeloscrollfloater.h"
#include "llaeloicons.h"
#include "lluuid.h"
#include "llaurexarpstats.h"
#include "v4color.h"
#include <string>
#include <vector>
class LLFloaterAurexaRP final:public LLFloater {
public:explicit LLFloaterAurexaRP(const LLSD& key):LLFloater(key){}bool postBuild() override;void onOpen(const LLSD&) override;void draw() override;
bool handleMouseDown(S32 x,S32 y,MASK mask) override;
bool handleMouseUp(S32 x,S32 y,MASK mask) override;
bool handleHover(S32 x,S32 y,MASK mask) override;
void onMouseCaptureLost() override;
bool handleDragAndDrop(S32 x,S32 y,MASK mask,bool drop,EDragAndDropType type,
                       void* cargo,EAcceptance* accept,std::string& tooltip) override;
void openFoodLabeler();
void beginFoodPick(bool batch = false, bool same = false);
void inspectWorldFood(const LLSD& recipe);
private:
void bindFoodLabeler();
void resetFoodLabelAccount();
void showFoodAdvanced(bool advanced);
void refreshQuickChoices(bool suggest);
void selectQuickFood(const LLUUID& item);
void renderQuickFood();
void setQuickInventory(bool visible);
void saveQuickFood(bool eat);
bool applyFoodLabel(LLSD recipe,bool save,bool eat);
bool queueFoodLabel(const LLUUID& item);
bool queueWorldFood(LLSD recipe);
void refreshFoodHistory();
void beginServingPick(const std::string& recipe);
void showFoodLabel();
void previewFoodLabel();
void commitFoodLabel(bool save,bool eat,bool share=false);
void bindHomeTool();
void homePage(const char* page);
void refreshHomeGuide();
void homeNearby(bool suggestions);
void pickHomeObject(bool guide);
void useHomeObject(const LLUUID& object, bool guide);
void showHomeFood();
void fillHomeFood(bool changed);
void saveHomeFood(bool eat, bool advanced);
LLUUID mHomeObject;
LLSD mHomeSuggestions;
int mHomeStep=0, mHomeRoom=0;
bool mHomeSimpleFood=false, mHomeFoodAdjusted=false;
std::vector<LLSD> mFoodLabels;
LLSD mDeletedFood,mLastWorldFood,mFoodHistory;
bool mBatchWorldFood=false;
LLSD mQuickFood,mQuickChoices;
LLUUID mFoodLabelAccount;
F64 mFoodDropHighlight=0.,mFoodUndoUntil=0.;
private:void refreshZones();void selectZone();void bindZones();void refreshObjects();void bindFood();void renderFoodCards();void refreshFood();void selectObject();void selectFood();F64 mNext=0.,mFoodSearchAt=0.;bool mOptionsLoaded=false;LLSD mZoneSnapshot,mTemplates;std::vector<int> mFoodResults;int mFoodPage=0,mFoodSelection=-1;bool mFoodGrid=true;int mDraggedRecipe=-1;LLUUID mDragAvatar;bool mOverServing=false;
};
class LLButton;
class LLTexture;
class LLViewerFetchedTexture;

// Shared drawing for the life-sim Roleplay windows: theme-coloured glass cards,
// line icons and flat buttons that match the Aelo redesign.
namespace AeloRPDraw
{
struct Colors
{
    LLColor4 surface, text, muted, accent, rim, good, warn, warnFill, bad, bar, track;
    // One step down (lists beside a page), one and two steps up (fields and
    // their hover), the chosen row, and ink that reads on the accent.
    LLColor4 side, raised, hover, soft, on;
    bool light = false;
};
Colors colors();
void card(const LLRect& box, bool highlight, F32 radius = 14.f, F32 alpha = 1.f);
// A freestanding sheet can wear the outer seam. Internal cards stay flat.
void card(LLFloater* owner, bool highlight, F32 radius);
// The body of a window that paints itself. A Signature theme lends it its own
// window, with the moving scene of its title bars between the title and the
// first button. Says whether the line under the header is drawn as well.
struct Header
{
    S32 height = 0, words = 0, buttons = 0; // where the title ends and the buttons begin
};
bool window(LLFloater* view, F32 radius, const Header& header = {}, F32 alpha = 1.f);
// The rounding of that body, for colours that reach its corners.
F32 corners(const LLRect& box, F32 radius);
// Rows, keys, fields and pictures inside a window. A Signature theme gives
// them the corners of its own controls; dots, faces and switches stay round.
void rounded(const LLRect& box, F32 radius, const LLColor4& top, const LLColor4& bottom,
    LLTexture* picture = nullptr, const LLRectf& part = LLRectf(0.f, 1.f, 1.f, 0.f));
// A switch. It glides, and its knob reads on any accent. who is an address
// that belongs to this switch alone, so it knows where it was a moment ago.
void toggle(const void* who, const LLRect& track, bool on, F32 alpha = 1.f);
// The same one for a window that moves it itself: at goes from 0, off, to 1.
void toggle(const LLRect& track, F32 at, F32 alpha = 1.f);
// A flat area inside a window that follows the window's own rounded corners.
void ground(const LLView* view, const LLRect& box, const LLColor4& fill);
// The band across the top of a window, from one colour to another. It follows
// the window's own corners and leaves its rim showing.
void cover(const LLView* view, const LLRect& box, const LLColor4& left, const LLColor4& right);
void icon(const std::string& key, const LLRect& box, const LLColor4& color, F32 stroke = 1.75f);
void icon(AeloIcons::Icon key, const LLRect& box, const LLColor4& color, F32 stroke = 1.75f);
void text(const std::string& value, S32 x, S32 y, const LLColor4& color, bool bold, S32 maxWidth,
    S32 align = 0, bool small = true); // align: 0 left, 1 centre, 2 right; y is the vertical centre
S32 textWidth(const std::string& value, bool bold, bool small = true);
bool hovered(const LLView* root, const LLView* child);
// A flat row or key: soft wash on hover, accent wash when selected.
void wash(const LLView* root, const LLButton* button, bool selected, F32 radius = 10.f);
// Outlined and accent-filled buttons with their label.
void outlined(const LLView* root, const LLButton* button, const std::string& label);
void primary(const LLView* root, const LLButton* button, const std::string& label);
// How far the pointer lights a button, gliding, for tiles that draw themselves.
F32 over(const LLView* root, const LLButton* button);
// A picture that has arrived fades in over what stood there for it: 0 until it
// is loaded, then 1.
F32 arrived(LLViewerFetchedTexture* picture);
// The tabs of a page. The line under the chosen one slides along the row, and a
// tab under the pointer shows a faint line of its own.
struct Tab { const LLButton* button; const char* title; };
void tabs(const LLView* root, const std::vector<Tab>& row, const LLButton* chosen, S32 inset = 12);
}

class LLFloaterAurexaRPHUD final:public LLFloater {
public:explicit LLFloaterAurexaRPHUD(const LLSD& key):LLFloater(key){}bool postBuild() override;void onOpen(const LLSD&) override;void draw() override;
private:AurexaRPStats::Values mShown=AurexaRPStats::fullNeeds,mLast=AurexaRPStats::fullNeeds,mFlash{};F64 mAt=0,mSaved=0,mOpened=0;bool mPlace=true;
// "+N" beside a need while it rises, and when it last rose.
AurexaRPStats::Values mGain{},mGainAt{};
};

// Label mode: a banner, the "In this home" list and this picker for the
// clicked object. Labelled things get a name tag and their actions.
class LLFloaterAeloRPLabel final : public LLFloater
{
public:
    explicit LLFloaterAeloRPLabel(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void showFor(const LLUUID& object);
    static void beginLabelMode();
    static void endLabelMode();
    static bool labelModeOn();
    static void suggestAll();
    static LLUUID labelling(); // the object the picker is open for, if any
private:
    void choose(S32 index, bool byHand);
    void save();
    void advance();
    LLUUID mObject;
    std::string mEditing; // assignment id when relabelling
    S32 mKind = -1;
    bool mChosen = false, mNamed = false;
};

class LLFloaterAeloRPLabelBanner final : public LLFloater
{
public:
    explicit LLFloaterAeloRPLabelBanner(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
};

class LLFloaterAeloRPLabelHome final : public LLFloater
{
public:
    explicit LLFloaterAeloRPLabelHome(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
private:
    LLSD mRows = LLSD::emptyArray();
    std::vector<LLRect> mRowRects;
};

// The Roleplay dashboard: Today, Home, Food and Settings in one simple window.
class LLFloaterAeloRPDashboard final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloRPDashboard(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
        EAcceptance* accept, std::string& tooltip) override;
    // today, home, zones, food, needs, speeds, hud, backup, debug
    void showPage(const std::string& page);
    void labelFood(const LLUUID& item); // null opens the food labeller empty
private:
    void showControls();
    void chooseFoodItem(const LLUUID& item);
    void saveFood(bool eat);
    void eatFood(S32 index);
    S32 zoneIndex() const;
    void loadZone();
    void editZone(const std::function<void(LLSD&)>& change);
    std::string mPage = "today";
    LLSD mHelpers = LLSD::emptyArray(), mHome = LLSD::emptyArray(), mWorn = LLSD::emptyArray();
    LLUUID mFoodItem;
    S32 mFoodKind = 0, mFoodPage = 0, mScroll = 0, mFoodServings = 1;
    bool mFoodNamed = false, mFoodKindChosen = false, mStarterPreview = false;
    LLRect mDropRect;
    F64 mDropGlow = 0.;
    std::string mZone;
    std::vector<std::pair<LLRect, std::string>> mRowHits;
};

// Click a labelled object: what can I do here, and which need it helps.
class LLFloaterAeloHomeActions final : public LLFloater
{
public:
    explicit LLFloaterAeloHomeActions(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void draw() override;
    void showFor(const LLSD& assignment, S32 x, S32 y);
private:
    void run(S32 index);
    LLUUID mAssignment, mAccount, mObject;
    std::string mKind;
    F64 mOpened = 0.;
};
