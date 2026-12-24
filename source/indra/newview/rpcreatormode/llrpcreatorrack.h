/** Creator Mode's outfit rack: rigs in rows, colours in columns, edited together. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorrackpolicy.h"
#include "llpointer.h"
#include "llquaternion.h"
#include "llsd.h"
#include "lluuid.h"
#include "v3math.h"
#include "v4color.h"
#include <deque>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace RPCreator { class Borrow; }
class LLViewerObject;
class LLViewerInventoryItem;

// What is worn in the world is always read from the world, so the sheet can
// never disagree with the meshes. Every change goes through the viewer's own
// selection and drop tools, which check permissions again.
class LLRPCreatorRack
{
public:
    using Cell = std::pair<S32, S32>; // part, colour
    using Cells = std::set<Cell>;
    using Rigs = std::set<S32>;                 // none of them means all of them
    enum class What { Meshes, Textures, Folders };
    enum class Line { Left, Centre, Right, Tops, Middles, Bottoms };
    enum class From { Itself, Wall, Floor };

    struct Outfit
    {
        std::string id, name, key; // key is the word its files share, "nova"
        std::vector<std::string> parts, rigs, colours;
        std::vector<bool> named;   // parts you or a file name have named
        std::vector<std::vector<LLUUID>> mesh;        // [rig][colour]
        std::vector<std::vector<std::string>> called; // the name each mesh has now
        bool built = false, air = false, clean = false;
        F32 gapX = .22f, gapY = .14f;
        S32 facing = 0;            // quarter turns, so rows follow the way you looked
        LLVector3 origin;          // front row, first colour, on the floor
        LLUUID region;
        S32 budget = 80;
        std::vector<std::pair<std::string, bool>> steps;
        std::map<std::string, std::string> typed; // names you gave single meshes yourself
        std::set<LLUUID> own, gone; // pictures that belong to it, and ones you took out again
        bool adopted = false;       // what its meshes wear is among them
        std::set<Cell> out;         // rig, colour: stays out of the boxes
    };
    struct Look
    {
        LLUUID asset, other;        // what the first rig wears, and the first one that differs from it
        bool material = false, otherMaterial = false;
        bool empty = true, bare = false; // nothing on any of them, nothing on at least one
        bool mixed = false, there = false;
        LLColor4 tint;
    };
    // A picture that belongs to this outfit, and what its name says about it. `index` is its place in the library.
    struct Mine { size_t index = 0; RPCreatorRackPolicy::File file; };
    struct Row { std::string key, was, now; bool typed = false; };
    struct Found { std::string name; bool on = true; };
    struct Group { std::string name; std::vector<LLUUID> ids; };
    struct Extra { LLUUID item; std::string name; };
    struct Naming
    {
        What what = What::Meshes;
        std::vector<std::string> use{"Shop", "Outfit", "Rig", "Part", "Colour"};
        std::string shop, between = " ", from, to;
        std::map<std::string, std::string> typed; // textures and folders, by their id
    };
    // How large everything is, so a whole rack is measured once.
    struct Sizes { F32 wide = .1f, deep = .1f, tall = .1f; std::vector<F32> high; };

    static LLRPCreatorRack& instance();
    ~LLRPCreatorRack();
    void open();
    void close();
    void refresh(); // every frame, shown or not, so copying and packing always finish

    // ---- outfits
    bool any() const { return mCurrent >= 0 && mCurrent < S32(mOutfits.size()); }
    const Outfit& now() const { return mOutfits[mCurrent]; }
    const std::vector<Outfit>& outfits() const { return mOutfits; }
    S32 current() const { return mCurrent; }
    void use(S32 index);
    void forget(S32 index);
    bool start(const std::vector<LLUUID>& pictures = {}); // a new outfit from what you selected, with these pictures
    static S32 selected();         // objects selected in the world
    void selectMine();             // every mesh of yours close by
    std::vector<Found>& found() { return mFound; } // colours in your files, before the rack is built
    void addFound(const std::string& name); // one you type yourself
    void renameOutfit(const std::string& name);
    void renameRig(S32 rig, const std::string& name);
    void renameColour(S32 colour, const std::string& name);
    void renamePart(S32 part, const std::string& name);

    // ---- straight from your uploads
    static constexpr S32 kMostRigs = 20;
    S32 room() const { return any() ? llmax(0, kMostRigs - S32(now().rigs.size())) : 0; } // rigs that still fit here
    struct Guest { LLUUID item; std::string name; LLVector3 size; S32 pieces = 1; };
    // Stands them side by side in front of you. Then they are a new outfit that gets these pictures, or new rigs
    // on this one. `late` hears which never arrived; those are still in your inventory.
    bool bring(const std::vector<Guest>& list, bool join, const std::vector<LLUUID>& pictures, std::function<void(const std::vector<LLUUID>&)> late);
    bool takeStarted() { const bool was = mStarted; mStarted = false; return was; } // they just became an outfit
    bool wears(const LLUUID& asset) const;
    // Whatever wears the old picture wears the new one, on every rig. Says how many faces.
    S32 swap(const LLUUID& asset, const LLUUID& item);

    // ---- meshes
    LLViewerObject* mesh(S32 rig, S32 colour) const;
    bool missing(S32 rig, S32 colour) const;
    std::vector<Cell> missing() const;
    bool left(S32 rig, S32 colour) const { return any() && now().out.count({rig, colour}) > 0; } // out of the boxes
    void leave(const std::vector<Cell>& list, bool out);
    bool locate(LLViewerObject* object, S32 face, S32& rig, S32& colour, S32& part) const;
    LLVector3 place(S32 rig, S32 colour) const { return place(rig, colour, sizes()); } // its middle, region coordinates
    LLVector3 place(S32 rig, S32 colour, const Sizes& all) const;
    Sizes sizes() const;
    LLVector3 size(S32 rig) const;
    // Where a mesh really is, or where a missing one goes. Region coordinates, half its size.
    void standing(S32 rig, S32 colour, LLVector3& middle, LLVector3& half) const;
    LLVector3 across() const; // along a row
    S32 outside() const;      // picked things that are not on this rack
    bool seenAt(const LLVector3& place, LLVector3& agent) const; // false while its region is out of sight
    void build();
    void addColour(const std::string& name);     // empty takes the next one in your files
    bool addRig();                               // from what you selected
    void make(std::vector<Cell> list);    // rig, colour
    bool busy() const { return posing || !mJobs.empty() || !mTasks.empty() || !mComing.empty() || mStage != Stage::Idle; }
    std::string progress() const;
    S32 land() const;
    void setBudget(S32 budget);

    // ---- its own pictures: uploaded for it, put on it, or called after it
    const std::vector<Mine>& pictures() const { return index().files; } // newest first
    U64 pictureStamp() const { return index().stamp; } // changes with that list
    bool owns(const LLUUID& item) const;
    bool belongs(const LLUUID& item) const;    // to any outfit
    // Where a new picture goes: the outfit its name says, or else the open one. Nothing when neither is there.
    std::string home(const LLUUID& item, const std::string& open) const;
    bool keep(const std::vector<LLUUID>& items, const std::string& outfit); // false without that outfit
    void drop(const LLUUID& item);             // out of this outfit; it stays in your inventory
    S32 meantFor(const LLUUID& item) const;    // the rig in its name, or -1
    RPCreatorRackPolicy::File reading(const LLUUID& item) const;

    // ---- textures
    Look look(S32 rig, S32 part, S32 colour) const;
    // The whole sheet at once, part by part, read from the world a few times a second.
    const std::vector<Look>& sheet(const Rigs& rigs) const;
    LLUUID sample(const std::string& colour) const; // a picture that shows this colour
    LLUUID swatch(S32 colour) const;                // the same, or else what the column wears
    Cells empty() const;                            // squares with nothing on at least one rig
    const std::set<Cell>& bare() const;             // rig, colour: meshes with nothing on some part
    std::string who(const Rigs& rigs) const;        // "Legacy and Reborn", "all 5 rigs"
    void put(const LLUUID& item, const Cells& cells, const Rigs& rigs);
    void peek(const LLUUID& item, const Cells& cells, const Rigs& rigs);
    void unpeek();
    void fill();
    S32 fillable() const;     // empty squares that have a file with the right name
    const Rigs& better() const; // rigs with a version of their own that they don't wear yet
    LLColor4 tint(const Cells& cells, const Rigs& rigs) const;
    void setTint(const Cells& cells, const Rigs& rigs, const LLColor4& tint);
    F32 scale(const Cells& cells, const Rigs& rigs) const;
    void setScale(const Cells& cells, const Rigs& rigs, F32 value, bool first, bool done);
    F32 gloss(const Cells& cells, const Rigs& rigs) const;
    void setGloss(const Cells& cells, const Rigs& rigs, F32 value, bool first, bool done);

    // ---- names
    Naming& naming() { return mNaming; }
    static std::vector<std::string> words(What what);
    std::vector<Row> rows(What what) const;
    bool byTexture() const; // meshes are called after what they wear
    void rename(What what);
    void typeName(const std::string& key, const std::string& name); // one name of your own, empty takes it back
    void saveNaming();

    // ---- arranging
    void setAir(bool air);
    void setGap(bool rigs, F32 metres, bool done);
    S32 picked() const;
    void pickMore();     // everything like what is picked, close by
    void straighten();
    void lineUp(Line line);
    void spaceOut(F32 gap, bool first, bool done);
    void againstWall();
    void move(From from, const LLVector3& by);   // across, up, out
    const std::vector<Group>& groups() const { return mGroups; }
    void keepGroup(const std::string& name);
    void useGroup(S32 index);
    void dropGroup(S32 index);

    // ---- packing
    enum Box { Singles, Fatpack, ByRig, Folders, kBoxes }; // a box for each colour, one with everything, one for each rig, no box at all
    bool want[kBoxes] = {true, true, false, false};
    void wants(S32 index);             // turns one on or off; folders go alone
    bool can[3] = {true, true, false}; // copy, change, give
    std::vector<Extra>& extras() { return mExtras; }
    bool addExtra(const LLUUID& item);
    void dropExtra(S32 index);
    void step(S32 index);
    void addStep(const std::string& name);
    void dropStep(S32 index);
    S32 boxes() const;
    void pack();
    std::string buyers(S32 index); // turns one on or off, and says so when it can't
    std::string titled(Box kind, S32 rig = -1, S32 colour = -1) const; // what a box like this is called

    // ---- its product pictures, which LLRPCreatorPhotos takes
    struct Model { S32 rig, colour; LLUUID root; std::string name; };
    std::vector<Model> models(bool names = true) const; // one mesh for each colour, called like its box
    S32 backdrop = 0;    // what is behind them
    bool backs = false;  // one from behind as well
    bool posing = false; // they are being taken now, and everything else waits
    static constexpr const char* kAdStep = "Ad picture is ready";
    void finished(const std::string& outfit, const std::string& step); // ticks it off
    void advertise(const LLUUID& item); // an uploaded one goes in your ad, so it is never taken for a texture of the clothes

    bool canUndo() const { return !mUndo.empty(); }
    void undo();
    void touch() { mDirty = true; ++mChanges; }
    U32 changes() const { return mChanges; } // goes up whenever something here is different

private:
    enum class Stage { Idle, Folders, Taking, Boxes, Filling };
    struct Face { LLPointer<LLViewerObject> part; S32 face = 0, rig = -1; };
    struct Before
    {
        LLUUID part, texture, material;
        S32 face = 0;
        LLColor4 tint;
        F32 s = 1.f, t = 1.f;
        U8 shiny = 0;
        LLSD params;
    };
    struct Stand { LLUUID id; LLVector3 at; LLQuaternion turn; };
    struct Kept { LLUUID item; bool own, gone; }; // whether a picture belonged here, so undo can put that back
    // One copy on its way: asked for, then recognised by where it lands.
    struct Job
    {
        LLUUID source;
        LLVector3 target;
        std::function<void(LLViewerObject*)> done;
        bool asked = false;
        F64 until = 0.;
    };
    // An uploaded mesh on its way from your inventory to its spot on the floor.
    struct Coming
    {
        Guest guest;
        LLUUID id;
        LLVector3 spot;
        bool asked = false;
        F64 until = 0., here = 0.;
    };
    struct Sheet { Rigs rigs; F64 at = 0.; std::vector<Look> looks; std::set<Cell> bare; };
    struct Pack
    {
        std::string name;
        std::vector<Cell> meshes; // rig, colour
        LLUUID folder, box;
        std::vector<LLUUID> items;
        bool home = true;         // its copies lie in a folder of its own; the fatpack borrows them from the singles
        bool folderReady = false;
    };
    struct Index
    {
        U64 stamp = 0;
        std::vector<Mine> files;
        bool parted = false;                                // their names say which part they are for
        std::map<LLUUID, size_t> at;                        // in files, by item
        std::map<std::string, LLUUID> colour, bumps, shine; // "rig|part|colour", with -1 for every rig
    };
    // What goes where when the squares are filled. `better` is a rig's own version of what it wears already.
    struct Fit { S32 rig, part, colour; LLUUID item; bool better; };
    struct Board { LLPointer<LLViewerObject> object; F32 low[3], high[3]; }; // across, up, out
    struct Wall { LLVector3 across, up, out; };

    Outfit& mine() { return mOutfits[mCurrent]; }
    void load();
    void save();
    void remember(const std::string& what, std::function<void()> back);
    static bool allowed(bool tell = true);
    static std::vector<LLViewerObject*> parts(LLViewerObject* root);
    std::vector<LLViewerObject*> matched(S32 rig, S32 colour) const;
    Face faceOf(S32 rig, S32 part, S32 colour) const;
    std::vector<Face> faces(const Cells& cells, const Rigs& rigs) const;
    static Before read(const Face& face);
    static void restore(const Before& before);
    void rememberFaces(const std::string& what, const std::vector<Face>& list);
    void apply(const Face& face, const LLUUID& item);
    void companions(const Face& face, const LLUUID& item);
    void coat(const Face& face, const LLUUID& bumps, const LLUUID& shine);
    void nameParts(Outfit& outfit, const std::map<LLUUID, std::string>& names);
    void learn(S32 part, const LLUUID& item);
    std::vector<Face> wearers(const LLUUID& asset, bool one) const;
    void findColours();
    LLUUID match(S32 rig, S32 part, S32 colour, bool plain, bool only = false) const; // only: made for this rig
    LLUUID version(S32 rig, const LLUUID& item) const;       // this rig's own version of a picture, or the picture
    std::vector<bool> plainParts() const;                    // parts whose files name only the colour
    std::vector<Fit> fits(Cells* left) const;
    void dress(S32 rig, S32 colour);
    RPCreatorRackPolicy::Known knowing(const Outfit& outfit) const;
    const RPCreatorRackPolicy::Known& known() const;         // what this outfit's file names are read with
    const Index& index() const;
    Rigs meant(const LLUUID& item, const Rigs& rigs) const;  // a texture made for one rig goes on that one
    void adopt();                                            // what its meshes wear is its own
    std::vector<Kept> kept(const std::vector<LLUUID>& items) const;
    void keepAgain(const std::vector<Kept>& list);
    std::string nameColumn(S32 colour);                      // gives the name it had, or nothing when it stays
    LLUUID worn(LLViewerObject* piece, S32 face, bool& material) const; // while you try something on, what it wore before
    static void see(Look& out, const LLColor4& tint, const LLUUID& asset, bool material, bool counts = true);
    std::string titleOf(const LLUUID& asset) const;          // what a texture is called by itself
    std::string voted(S32 rig, S32 colour, bool half) const; // the title most of it wears, -1 for the whole column
    std::string shade(S32 colour) const;                     // a column's name, from its texture while it has none
    std::vector<Pack> plan(bool names) const;

    void arrange(bool done);
    void settle(); // after the copies arrived
    void copy(const std::vector<Cell>& list, bool building);
    void remind(); // what already stands here
    std::vector<LLViewerObject*> strangers() const; // yours, and not here before
    void guests();
    void seat(F64 now);
    bool begin(std::map<LLUUID, std::string> names, const std::vector<LLUUID>& order, const std::vector<LLUUID>& pictures);
    void measure(); // the spacing you gave your meshes by hand
    std::string row(LLViewerObject* root, const std::string& called);
    void finishRows(S32 from);
    void stale() const { for (auto& sheet : mSheets) sheet.at = 0.; }
    bool roomFor(S32 prims) const;
    void jobs();
    void task(std::function<void()> work) { mTasks.push_back(std::move(work)); }
    static std::vector<Stand> stands(const std::vector<LLViewerObject*>& list);
    static void sendPlaces(const std::vector<LLViewerObject*>& list, bool turned);
    static void putBack(const std::vector<Stand>& list);
    void call(LLViewerObject* object, const std::string& name);
    void callLater(S32 rig, S32 colour, const LLUUID& id, const std::string& name);
    void callMeshes(bool onlyNew);

    static std::vector<LLViewerObject*> pickedRoots();
    bool wall(Wall& out) const;
    static std::vector<Board> boards(const Wall& wall);
    static F32 behind(const std::vector<Board>& list, const Wall& wall, LLVector3* middle);
    void shift(const std::vector<Board>& list, const Wall& wall, const std::vector<LLVector3>& moves, bool turned);

    void arrived(LLViewerInventoryItem* item);
    void packing();
    std::vector<LLViewerObject*> packed() const;
    void stopPacking(const std::string& why);

    std::vector<Outfit> mOutfits;
    std::vector<Found> mFound;
    U64 mFoundFor = 0;
    mutable Sheet mSheets[2]; // all rigs, and the ones you picked
    mutable std::map<std::string, LLUUID> mSamples;
    mutable U64 mSampled = 0;
    mutable S32 mFillable = 0;
    mutable Rigs mBetter;
    mutable F64 mFillableAt = 0.;
    mutable U64 mFillableFor = 0;
    mutable RPCreatorRackPolicy::Known mKnows;
    mutable U32 mKnowsFor = 0;
    mutable U64 mKnowsWhat = 0;
    mutable Index mIndex;
    mutable std::map<LLUUID, std::string> mTitles;
    mutable U64 mTitlesFor = 0;
    U32 mOwned = 1; // goes up whenever a picture joins or leaves an outfit
    U32 mChanges = 1;
    std::vector<Coming> mComing;
    std::vector<LLUUID> mGuestPictures;
    std::function<void(const std::vector<LLUUID>&)> mLateGuests;
    LLUUID mComingTo;
    bool mJoin = false, mStarted = false;
    F64 mSeated = 0.;
    std::vector<Group> mGroups;
    std::vector<Extra> mExtras;
    std::set<LLUUID> mAds; // product pictures you uploaded
    Naming mNaming;
    S32 mCurrent = -1;
    bool mOpen = false, mDirty = false, mBuilding = false;
    F64 mNextSave = 0., mNextScan = 0., mNextTask = 0., mSeen = 0.;
    std::deque<Job> mJobs;
    std::deque<std::function<void()>> mTasks;
    std::set<LLUUID> mKnown; // what already stood here before copying
    S32 mAsked = 0, mLate = 0;
    std::vector<std::pair<LLUUID, std::pair<S32, LLUUID>>> mPeek;
    LLUUID mPeekItem;
    Cells mPeekCells;
    Rigs mPeekRigs;
    std::vector<std::pair<std::string, std::function<void()>>> mUndo;
    std::vector<Before> mSliding;
    std::vector<LLVector2> mRepeats;
    std::vector<Stand> mMoving;

    Stage mStage = Stage::Idle;
    std::vector<Pack> mPacks;
    std::map<std::string, std::pair<std::vector<S32>, S32>> mExpect; // mesh name to its packs and how many
    LLUUID mBox;
    F64 mDeadline = 0.;
    bool mTaken = false, mNamed = false;
    std::unique_ptr<RPCreator::Borrow> mBorrow; // held until the region has confirmed the selection
};
