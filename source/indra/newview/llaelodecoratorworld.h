/** Decorator Mode's hands in the world: it puts furniture out, knows what stands where, and moves it. LGPL-2.1-only. */
#pragma once
#include "llaelodecoratorstore.h"
#include "llpointer.h"
#include "llquaternion.h"
#include "llselectmgr.h"
#include "lluuid.h"
#include "v3dmath.h"
#include "v3math.h"
#include <map>
#include <set>
#include <string>
#include <vector>

class LLViewerObject;
class LLViewerTexture;

class LLAeloDecoratorWorld
{
public:
    static LLAeloDecoratorWorld& instance();
    void tick();  // every frame while the panel is open
    void close(); // the panel went away
    void flush() { if (mDirty) save(); } // nothing but the list, at once

    AeloDecoratorStore::Book& book() { return mBook; }
    AeloDecoratorStore::Project* now() { return AeloDecoratorStore::current(mBook); }
    void touch() { mDirty = true; }
    // Something to tell you, once.
    std::string takeSay() { std::string out; out.swap(mSay); return out; }

    // ---- furniture from your inventory
    bool add(const LLUUID& item, S32 category);
    S32 addFolder(const LLUUID& folder, S32 category); // how many were new
    bool inInventory(const AeloDecoratorStore::Piece& piece) const;
    void carried(const LLUUID& item);                   // it is being dragged out: watch where it lands
    void place(const LLUUID& item);                     // stand one in front of you
    void forget() { mWatch = Watch(); }                 // it was not put out after all

    // ---- what stands
    std::vector<LLViewerObject*> standing(const AeloDecoratorStore::Piece& piece) const;
    std::vector<LLViewerObject*> chosen() const;        // what you have selected and may move
    const AeloDecoratorStore::Piece* pieceOf(const LLViewerObject* object);
    void show(const AeloDecoratorStore::Piece& piece);  // look at it and select it
    // The hand you move things with: nothing, "move" or "turn".
    void setHand(const std::string& hand);
    std::string hand() const;

    // ---- on what you have selected
    void turn(F32 degrees);
    void duplicate();
    bool locked() const;
    void lock(bool on);
    void pickUp();
    void toFloor();
    void lineUp(S32 axis, S32 where); // axis 0 east-west, 1 north-south; where -1, 0 or 1
    void spread();                    // the same gap between each
    void centre();                    // the middle of the grid
    bool hasGrid() const;

    // ---- the whole project
    S32 pickUpAll();

    // ---- a saved layout, shown see-through in the room before anything moves
    void preview(S32 index);          // -1 puts it away
    S32 previewing() const { return mPreview; }
    void previewHere(bool here);      // around you, or back where it was saved
    bool previewIsHere() const { return mHere; }
    // What placing it would do: pieces that stay, move over, come out of your inventory, can't be found, or can't be reached.
    struct Plan { S32 stay = 0, move = 0, bring = 0, lost = 0, away = 0, land = 0; };
    const Plan& plan() const { return mPlan; }
    void placeAll();                  // one key: every piece goes to its place
    bool placing() const { return !mComing.empty(); }
    S32 placed() const;
    S32 toPlace() const { return S32(mComing.size()); }
    void stopPlacing() { if (placing()) finishPlacing(true); }
    void drawPreview();               // with the world, every frame
    struct Checks { S32 boxed = 0, astray = 0, used = 0, most = 0; };
    Checks checks();

    // A clay picture of a piece that stands somewhere, or nothing yet.
    LLViewerTexture* clay(const AeloDecoratorStore::Piece& piece, S32 size, F32 turned);

private:
    void load();
    void save();
    void follow();
    void rebind();
    std::vector<AeloDecoratorStore::Stand> targets(const AeloDecoratorStore::Layout& layout) const;
    void ghosts();
    void arrivals();
    void finishPlacing(bool stopped);
    void move(const std::vector<LLViewerObject*>& list, const std::vector<LLVector3>& by);
    std::string file() const;

    AeloDecoratorStore::Book mBook;
    LLUUID mAccount, mRegion;
    bool mDirty = false;
    F64 mSaveAt = 0., mFollowAt = 0., mRegionSince = 0., mRebindAt = 0.;
    std::string mSay;
    std::map<LLUUID, F64> mMissing;
    // The piece that was just put out, and what was already standing then.
    struct Watch { LLUUID item; S32 project = -1; F64 until = 0.; std::set<LLUUID> known; } mWatch;
    struct Clay { LLPointer<LLViewerTexture> picture; S32 size = 0; F32 turned = 0.f; LLUUID from; F64 at = 0.; };
    std::map<std::string, Clay> mClay;
    U32 mClayFrame = 0;
    LLObjectSelectionHandle mHold; // keeps what you picked while no tool window is open
    bool mHandSet = false;

    // The layout being shown, and where: as saved, or shifted to stand around you.
    S32 mPreview = -1, mPreviewProject = -1;
    bool mHere = false;
    LLVector3d mShift;
    Plan mPlan;
    // kind 0 comes out of your inventory, 1 moves over from where it stands, 2 can't be placed
    struct Ghost { LLVector3d at; LLQuaternion turned; LLVector3 middle, half; S32 kind = 0; LLUUID from; };
    std::vector<Ghost> mGhosts;
    F64 mGhostsAt = 0.;
    // A piece on its way out of your inventory to its place.
    struct Coming { S32 spot = -1; LLUUID item, id; AeloDecoratorStore::Stand to; LLVector3 at; bool asked = false, done = false; F64 until = 0., here = 0.; };
    std::vector<Coming> mComing;
    std::set<LLUUID> mComingKnown;
    LLUUID mComingTo;
    S32 mComingProject = -1, mComingLayout = -1, mComingMoved = 0, mComingLeft = 0;
    F64 mComingScan = 0.;
};
