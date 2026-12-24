/** Creator Mode's outfit rack: rigs in rows, colours in columns, edited together. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorborrow.h"
#include "llrpcreatorlibrary.h"
#include "llrpcreatormode.h"
#include "llrpcreatorphotos.h"
#include "llrpcreatorrackpolicy.h"
#include "llaelorez.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llbbox.h"
#include "llinventorymodel.h"
#include "llmanip.h"
#include "llmaterialmgr.h"
#include "llparcel.h"
#include "llsdutil_math.h"
#include "lltextureentry.h"
#include "lltooldraganddrop.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerparcelmgr.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llworld.h"
#include "llvolume.h"
#include <algorithm>
#include <cctype>
#include <cmath>

using namespace RPCreator;
namespace Policy = RPCreatorRackPolicy;

namespace
{
constexpr size_t kMostParts = 24, kMostColours = 12, kMostOutfits = 40, kMostUndo = 40, kMostOwn = 2000;
constexpr F64 kPatience = 25.;

LLSD stored() { return gSavedPerAccountSettings.getLLSD("AeloCreatorModeData"); }
void store(const LLSD& value) { gSavedPerAccountSettings.setLLSD("AeloCreatorModeData", value); }
std::string slug(const std::string& name) { return Policy::join(Policy::split(name), " "); }

// Two with the same name could never be told apart in your files. Writing its own name differently is fine.
const std::string* alreadyCalled(const std::vector<std::string>& names, S32 own, const std::string& name)
{
    const std::string wanted = slug(Policy::fit(name, 24));
    for (S32 i = 0; i < S32(names.size()); ++i) if (i != own && slug(names[i]) == wanted) return &names[i];
    return nullptr;
}

// Your meshes keep the colour they wear, so that one is the first column. The others go by name.
std::vector<std::string> inOrder(std::vector<std::string> colours, const std::string& worn, size_t most)
{
    std::stable_partition(colours.begin(), colours.end(), [&](const std::string& colour) { return colour == worn; });
    if (colours.size() > most) colours.resize(most); // the newest ones
    if (!colours.empty()) std::sort(colours.begin() + (colours.front() == worn ? 1 : 0), colours.end());
    return colours;
}
bool blank(const LLUUID& asset) { return asset.isNull() || asset == IMG_WHITE || asset == IMG_DEFAULT || asset == DEFAULT_OBJECT_TEXTURE; }

// The way you look, in quarter turns, so rows run away from you.
S32 quarter()
{
    const LLVector3 look = LLViewerCamera::getInstance()->getAtAxis();
    return (ll_round(std::atan2(look.mV[VY], look.mV[VX]) / F_PI_BY_TWO) + 3) & 3;
}
LLVector3 rightOf(S32 facing)
{
    static const LLVector3 list[] = {LLVector3(1.f, 0.f, 0.f), LLVector3(0.f, 1.f, 0.f), LLVector3(-1.f, 0.f, 0.f), LLVector3(0.f, -1.f, 0.f)};
    return list[facing & 3];
}
LLVector3 awayOf(S32 facing) { return rightOf(facing + 1); }

// The middle and half size of a whole object, along the region's own axes.
bool bounds(LLViewerObject* root, LLVector3& middle, LLVector3& half)
{
    if (!usable(root) || !root->getRegion()) return false;
    LLBBox box = root->getBoundingBoxAgent();
    for (const auto& child : root->getChildren())
        if (child.notNull() && usable(child.get())) box.addBBoxAgent(child->getBoundingBoxAgent());
    const LLVector3 low = box.getMinLocal(), high = box.getMaxLocal();
    LLVector3 least(1e6f, 1e6f, 1e6f), most(-1e6f, -1e6f, -1e6f);
    for (S32 i = 0; i < 8; ++i)
    {
        const LLVector3 at = box.localToAgent(LLVector3((i & 1 ? high : low).mV[VX], (i & 2 ? high : low).mV[VY], (i & 4 ? high : low).mV[VZ]));
        for (S32 axis = 0; axis < 3; ++axis)
        {
            least.mV[axis] = llmin(least.mV[axis], at.mV[axis]);
            most.mV[axis] = llmax(most.mV[axis], at.mV[axis]);
        }
    }
    middle = root->getRegion()->getPosRegionFromAgent((least + most) * .5f);
    half = (most - least) * .5f;
    return true;
}

// Copies of one rig share its mesh, whatever they are called.
std::string shapeOf(const std::vector<LLViewerObject*>& parts)
{
    std::string out;
    for (auto* part : parts)
    {
        const LLUUID mesh = part->getVolume() ? part->getVolume()->getParams().getSculptID() : LLUUID::null;
        if (mesh.isNull()) return parts.front()->getID().asString();
        out += mesh.asString();
    }
    return out;
}

std::string keyOf(S32 rig, const std::string& part, const std::string& colour) { return std::to_string(rig) + "|" + part + "|" + colour; }
std::string spoken(const std::string& words) { return Policy::titles(Policy::split(words)); }

// Which outfit a file is called after. A whole name says more than one word of it, and a word like "dress" says nothing.
struct Callers
{
    struct One { std::string key; Policy::Words title; };
    std::vector<One> list;
    void add(const LLRPCreatorRack::Outfit& outfit) { list.push_back({outfit.key, Policy::split(outfit.name)}); }
    static S32 says(const One& one, const Policy::Words& words)
    {
        if (one.title.size() > 1 && std::search(words.begin(), words.end(), one.title.begin(), one.title.end()) != words.end()) return 1 + S32(one.title.size());
        const auto has = [&](const std::string& word) { return Policy::proper(word) && std::find(words.begin(), words.end(), word) != words.end(); };
        return has(one.key) || (one.title.size() == 1 && has(one.title.front())) ? 1 : 0;
    }
    bool after(size_t own, const std::string& name, const std::string& lower) const
    {
        const auto& me = list[own];
        if ((me.key.empty() || lower.find(me.key) == std::string::npos) && (me.title.empty() || lower.find(me.title.front()) == std::string::npos)) return false;
        const auto words = Policy::split(name);
        const S32 mine = says(me, words);
        return mine && std::none_of(list.begin(), list.end(), [&](const One& other) { return &other != &me && says(other, words) > mine; });
    }
};
}

LLRPCreatorRack& LLRPCreatorRack::instance()
{
    static LLRPCreatorRack rack;
    return rack;
}

LLRPCreatorRack::~LLRPCreatorRack() = default;

bool LLRPCreatorRack::allowed(bool tell)
{
    const bool posing = instance().posing;
    if (!posing && !AurexaRLV::blocked("edit")) return true;
    if (tell) RPCreatorMode::notify(posing ? "It is taking its pictures. Esc stops that." : "Editing is restricted by RLV.");
    return false;
}

// ---------------------------------------------------------------- keeping it

void LLRPCreatorRack::open()
{
    if (mOpen) return;
    mOpen = true;
    load();
    LLRPCreatorLibrary::instance().open();
    LLRPCreatorLibrary::instance().onArrival = [this](LLViewerInventoryItem* item) { arrived(item); };
}

void LLRPCreatorRack::close()
{
    if (!mOpen) return;
    LLRPCreatorPhotos::instance().clear(); // everything is showing again before anything else changes
    unpeek();
    if (mDirty) save();
    mOpen = false;
    mJobs.clear();
    mTasks.clear();
    mPacks.clear();
    mExpect.clear();
    mStage = Stage::Idle;
    mBorrow.reset();
    for (auto& sheet : mSheets) sheet = Sheet();
    mSamples.clear();
    if (mLateGuests)
    {
        // What was not put down yet is still in your inventory, ready for the next time.
        std::vector<LLUUID> waiting;
        for (const auto& one : mComing) if (!one.asked) waiting.push_back(one.guest.item);
        if (!waiting.empty()) mLateGuests(waiting);
    }
    mComing.clear();
    mLateGuests = nullptr;
    mStarted = false;
    mSeated = 0.;
    ++mChanges;
    mFoundFor = 0;
    mIndex = Index();
    mTitles.clear();
    mGuestPictures.clear();
    mBuilding = false;
    mUndo.clear();
    mKnown.clear();
    mMoving.clear();
    mSliding.clear();
    mFound.clear();
    mOutfits.clear();
    mGroups.clear();
    mExtras.clear();
    mAds.clear();
    mCurrent = -1;
    LLRPCreatorLibrary::instance().close();
}

void LLRPCreatorRack::load()
{
    const LLSD data = stored();
    mOutfits.clear();
    const auto strings = [](const LLSD& list)
    {
        std::vector<std::string> out;
        for (const auto& entry : llsd::inArray(list)) out.push_back(entry.asString());
        return out;
    };
    for (const auto& saved : llsd::inArray(data["racks"]))
    {
        if (mOutfits.size() >= kMostOutfits) break;
        Outfit outfit;
        outfit.id = saved["id"].asString();
        outfit.name = saved["name"].asString();
        outfit.key = saved["key"].asString();
        outfit.parts = strings(saved["parts"]);
        outfit.rigs = strings(saved["rigs"]);
        outfit.colours = strings(saved["colours"]);
        for (const auto& entry : llsd::inArray(saved["named"])) outfit.named.push_back(entry.asBoolean());
        outfit.named.resize(outfit.parts.size(), false);
        if (outfit.parts.empty() || outfit.rigs.empty() || outfit.colours.empty() || outfit.parts.size() > kMostParts
            || S32(outfit.rigs.size()) > kMostRigs || outfit.colours.size() > kMostColours) continue;
        outfit.mesh.assign(outfit.rigs.size(), std::vector<LLUUID>(outfit.colours.size()));
        outfit.called.assign(outfit.rigs.size(), std::vector<std::string>(outfit.colours.size()));
        for (size_t i = 0; i < outfit.rigs.size(); ++i)
            for (size_t j = 0; j < outfit.colours.size(); ++j)
            {
                outfit.mesh[i][j] = saved["mesh"][i][j].asUUID();
                outfit.called[i][j] = saved["called"][i][j].asString();
            }
        outfit.built = saved["built"].asBoolean();
        outfit.air = saved["air"].asBoolean();
        outfit.clean = saved["clean"].asBoolean();
        outfit.gapX = llclamp(F32(saved["gapx"].asReal()), .02f, 2.f);
        outfit.gapY = llclamp(F32(saved["gapy"].asReal()), .02f, 2.f);
        outfit.facing = saved["facing"].asInteger() & 3;
        outfit.origin = ll_vector3_from_sd(saved["origin"]);
        outfit.region = saved["region"].asUUID();
        outfit.budget = llclamp(saved["budget"].asInteger(), 1, 30000);
        for (const auto& entry : llsd::inArray(saved["steps"])) outfit.steps.emplace_back(entry["name"].asString(), entry["on"].asBoolean());
        for (const auto& entry : llsd::inArray(saved["typed"])) if (outfit.typed.size() < 300) outfit.typed[entry["key"].asString()] = entry["name"].asString();
        for (const auto& entry : llsd::inArray(saved["own"])) if (outfit.own.size() < kMostOwn) outfit.own.insert(entry.asUUID());
        for (const auto& entry : llsd::inArray(saved["gone"])) if (outfit.gone.size() < kMostOwn) outfit.gone.insert(entry.asUUID());
        outfit.adopted = saved["adopted"].asBoolean();
        for (const auto& entry : llsd::inArray(saved["out"]))
            if (const Cell cell(entry[0].asInteger(), entry[1].asInteger()); cell.first >= 0 && cell.second >= 0
                && cell.first < S32(outfit.rigs.size()) && cell.second < S32(outfit.colours.size())) outfit.out.insert(cell);
        mOutfits.push_back(std::move(outfit));
    }
    mCurrent = llclamp(data["rack"].asInteger(), -1, S32(mOutfits.size()) - 1);
    if (mCurrent < 0 && !mOutfits.empty()) mCurrent = 0;
    mGroups.clear();
    for (const auto& saved : llsd::inArray(data["groups"]))
    {
        Group group;
        group.name = saved["name"].asString();
        for (const auto& id : llsd::inArray(saved["ids"])) group.ids.push_back(id.asUUID());
        if (!group.name.empty() && !group.ids.empty()) mGroups.push_back(std::move(group));
    }
    mNaming = Naming();
    const LLSD names = data["naming"];
    mNaming.shop = names["shop"].asString();
    if (names.has("between")) mNaming.between = names["between"].asString();
    if (names["use"].size()) mNaming.use = strings(names["use"]);
    const LLSD packed = data["packing"];
    mExtras.clear();
    for (const auto& entry : llsd::inArray(packed["extras"]))
        if (mExtras.size() < 10) mExtras.push_back({entry["item"].asUUID(), entry["name"].asString()});
    for (S32 i = 0; i < 3; ++i) can[i] = packed.has("can") ? packed["can"][i].asBoolean() : i < 2;
    if (!can[0] && !can[2]) can[2] = true;
    if (packed.has("want")) for (S32 i = 0; i < kBoxes; ++i) want[i] = packed["want"][i].asBoolean();
    else
    {
        // It used to be one of them: by colour, by rig, one box, or folders.
        const S32 per = llclamp(packed["per"].asInteger(), 0, 3);
        want[Singles] = per == 0;
        want[Fatpack] = per == 0 || per == 2;
        want[ByRig] = per == 1;
        want[Folders] = per == 3;
    }
    backdrop = llclamp(packed["behind"].asInteger(), 0, 3);
    backs = packed["backs"].asBoolean();
    mAds.clear();
    for (const auto& entry : llsd::inArray(packed["ads"])) if (mAds.size() < kMostOwn) mAds.insert(entry.asUUID());
    if (want[Folders]) want[Singles] = want[Fatpack] = want[ByRig] = false;
    else if (!want[Singles] && !want[Fatpack] && !want[ByRig]) want[Singles] = want[Fatpack] = true;
    ++mChanges;
    ++mOwned;
    mDirty = false;
}

void LLRPCreatorRack::save()
{
    mDirty = false;
    auto data = stored();
    const auto strings = [](const std::vector<std::string>& list)
    {
        LLSD out = LLSD::emptyArray();
        for (const auto& entry : list) out.append(entry);
        return out;
    };
    LLSD racks = LLSD::emptyArray();
    for (const auto& outfit : mOutfits)
    {
        LLSD saved;
        saved["id"] = outfit.id;
        saved["name"] = outfit.name;
        saved["key"] = outfit.key;
        saved["parts"] = strings(outfit.parts);
        saved["rigs"] = strings(outfit.rigs);
        saved["colours"] = strings(outfit.colours);
        saved["named"] = LLSD::emptyArray();
        for (const bool named : outfit.named) saved["named"].append(named);
        saved["mesh"] = LLSD::emptyArray();
        saved["called"] = LLSD::emptyArray();
        for (size_t i = 0; i < outfit.rigs.size(); ++i)
        {
            LLSD row = LLSD::emptyArray();
            for (const auto& id : outfit.mesh[i]) row.append(id);
            saved["mesh"].append(row);
            saved["called"].append(strings(outfit.called[i]));
        }
        saved["built"] = outfit.built;
        saved["air"] = outfit.air;
        saved["clean"] = outfit.clean;
        saved["gapx"] = outfit.gapX;
        saved["gapy"] = outfit.gapY;
        saved["facing"] = outfit.facing;
        saved["origin"] = ll_sd_from_vector3(outfit.origin);
        saved["region"] = outfit.region;
        saved["budget"] = outfit.budget;
        saved["steps"] = LLSD::emptyArray();
        for (const auto& [name, on] : outfit.steps) saved["steps"].append(LLSD().with("name", name).with("on", on));
        saved["typed"] = LLSD::emptyArray();
        for (const auto& [key, name] : outfit.typed) saved["typed"].append(LLSD().with("key", key).with("name", name));
        saved["own"] = LLSD::emptyArray();
        for (const auto& item : outfit.own) saved["own"].append(item);
        saved["gone"] = LLSD::emptyArray();
        for (const auto& item : outfit.gone) saved["gone"].append(item);
        saved["adopted"] = outfit.adopted;
        saved["out"] = LLSD::emptyArray();
        for (const auto& [rig, colour] : outfit.out)
        {
            LLSD cell = LLSD::emptyArray();
            cell.append(rig);
            cell.append(colour);
            saved["out"].append(cell);
        }
        racks.append(saved);
    }
    data["racks"] = racks;
    data["rack"] = mCurrent;
    LLSD groups = LLSD::emptyArray();
    for (const auto& group : mGroups)
    {
        LLSD ids = LLSD::emptyArray();
        for (const auto& id : group.ids) ids.append(id);
        groups.append(LLSD().with("name", group.name).with("ids", ids));
    }
    data["groups"] = groups;
    data["naming"] = LLSD().with("shop", mNaming.shop).with("between", mNaming.between).with("use", strings(mNaming.use));
    LLSD extras = LLSD::emptyArray();
    for (const auto& extra : mExtras) extras.append(LLSD().with("item", extra.item).with("name", extra.name));
    LLSD rights = LLSD::emptyArray();
    for (const bool right : can) rights.append(right);
    LLSD wanted = LLSD::emptyArray();
    for (const bool box : want) wanted.append(box);
    LLSD ads = LLSD::emptyArray();
    for (const auto& item : mAds) ads.append(item);
    data["packing"] = LLSD().with("extras", extras).with("can", rights).with("want", wanted).with("behind", backdrop).with("backs", backs).with("ads", ads);
    store(data);
}

void LLRPCreatorRack::remember(const std::string& what, std::function<void()> back)
{
    if (mUndo.size() >= kMostUndo) mUndo.erase(mUndo.begin());
    mUndo.emplace_back(what, std::move(back));
}

void LLRPCreatorRack::undo()
{
    if (mUndo.empty()) return;
    if (busy()) { RPCreatorMode::notify("Still working. Undo is ready in a moment."); return; }
    if (!allowed()) return;
    unpeek();
    const auto last = std::move(mUndo.back());
    mUndo.pop_back();
    last.second();
    touch();
    stale();
    RPCreatorMode::notify("Undid " + last.first + ".");
}

void LLRPCreatorRack::refresh()
{
    if (!mOpen) return;
    const F64 now = LLTimer::getElapsedSeconds();
    LLRPCreatorLibrary::instance().refresh();
    if (any())
    {
        bool seen = false;
        const auto& outfit = this->now();
        for (S32 i = 0; i < S32(outfit.rigs.size()) && !seen; ++i)
            for (S32 j = 0; j < S32(outfit.colours.size()) && !seen; ++j) seen = mesh(i, j) != nullptr;
        if (!seen) mSeen = 0.;
        else if (mSeen == 0.) mSeen = now;
        // One you made before outfits had their own pictures starts with what it wears.
        if (!outfit.adopted && mSeen > 0. && now - mSeen > 8. && LLRPCreatorLibrary::instance().edition()) adopt();
        if (!this->now().built) findColours();
    }
    if (!mTasks.empty() && now >= mNextTask)
    {
        const auto work = std::move(mTasks.front());
        mTasks.pop_front();
        work();
        mNextTask = now + .06;
    }
    guests();
    jobs();
    packing();
    if (mDirty && now >= mNextSave) { save(); mNextSave = now + 1.5; }
}

// ---------------------------------------------------------------- outfits

void LLRPCreatorRack::use(S32 index)
{
    if (index < 0 || index >= S32(mOutfits.size()) || index == mCurrent) return;
    if (busy()) { RPCreatorMode::notify("Still working on this one. Switch when it is done."); return; }
    unpeek();
    stale();
    mCurrent = index;
    mSeen = 0.;
    mUndo.clear();
    mFound.clear();
    mNaming.typed.clear();
    touch();
}

void LLRPCreatorRack::forget(S32 index)
{
    if (index < 0 || index >= S32(mOutfits.size())) return;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    unpeek();
    stale();
    const std::string name = mOutfits[index].name;
    mOutfits.erase(mOutfits.begin() + index);
    if (mCurrent > index || mCurrent >= S32(mOutfits.size())) --mCurrent;
    mUndo.clear();
    mFound.clear();
    touch();
    RPCreatorMode::notify("Took " + inQuotes(name) + " off the list. The meshes stay where they are.");
}

std::vector<LLViewerObject*> LLRPCreatorRack::pickedRoots()
{
    std::vector<LLViewerObject*> list;
    auto selection = LLSelectMgr::instance().getSelection();
    for (auto it = selection->root_begin(); it != selection->root_end(); ++it)
        if (auto* object = (*it)->getObject(); usable(object) && !object->isAttachment()) list.push_back(object);
    return list;
}

S32 LLRPCreatorRack::selected() { return S32(pickedRoots().size()); }

void LLRPCreatorRack::selectMine()
{
    if (!allowed()) return;
    const LLVector3 me = gAgent.getPositionAgent();
    auto& select = LLSelectMgr::instance();
    std::vector<LLViewerObject*> list;
    for (S32 i = 0; i < gObjectList.getNumObjects() && list.size() < 200; ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!usable(object) || object->getRootEdit() != object || object->isAttachment() || !object->permYouOwner() || !object->permModify()) continue;
        if (!object->isMesh() || (object->getPositionAgent() - me).length() > 12.f) continue;
        list.push_back(object);
    }
    if (list.empty()) { RPCreatorMode::notify("No meshes of yours within 12 metres. Rez one of each rig first."); return; }
    select.deselectAll();
    for (auto* object : list) select.selectObjectAndFamily(object, true);
    RPCreatorMode::notify("Selected " + count(S32(list.size()), "mesh", "meshes") + " close by.");
}

// ---------------------------------------------------------------- its own pictures

Policy::Known LLRPCreatorRack::knowing(const Outfit& outfit) const
{
    Policy::Known out;
    out.key = outfit.key;
    out.phrases = {Policy::split(outfit.name), Policy::split(mNaming.shop)};
    for (const auto& phrase : out.phrases)
        for (const auto& word : phrase) if (word != outfit.key && !Policy::shadeWord(word) && !Policy::partWord(word)) out.noise.push_back(word);
    for (const auto& colour : outfit.colours) out.colour(colour);
    for (size_t p = 0; p < outfit.parts.size(); ++p) if (p < outfit.named.size() && outfit.named[p]) out.part(outfit.parts[p]);
    for (const auto& rig : outfit.rigs) out.rig(rig);
    return out;
}

const Policy::Known& LLRPCreatorRack::known() const
{
    if (mKnowsFor == mChanges) return mKnows;
    mKnowsFor = mChanges;
    mKnows = any() ? knowing(now()) : Policy::Known();
    if (any() && !now().built) for (const auto& found : mFound) if (found.on) mKnows.colour(found.name);
    // Most changes don't touch any name, and then nothing has to be read again.
    U64 what = 14695981039346656037ull;
    const auto add = [&what](const std::string& text) { for (const char letter : text + "/") what = (what ^ U64(U8(letter))) * 1099511628211ull; };
    for (const auto& outfit : mOutfits) { add(outfit.id); add(outfit.key); add(outfit.name); }
    if (any()) add(now().id);
    add(mNaming.shop);
    for (const auto& colour : mKnows.colours) add(colour);
    for (const auto& part : mKnows.parts) add(part);
    for (const auto& rig : mKnows.rigs) { for (const auto& word : rig) add(word); add(""); }
    mKnowsWhat = what;
    return mKnows;
}

const LLRPCreatorRack::Index& LLRPCreatorRack::index() const
{
    const auto& library = LLRPCreatorLibrary::instance();
    const auto& knows = known();
    U64 stamp = mKnowsWhat;
    for (const U64 part : {U64(library.edition()), U64(mOwned)}) stamp = (stamp ^ part) * 1099511628211ull;
    stamp |= 1;
    if (stamp == mIndex.stamp) return mIndex;
    mIndex = Index();
    mIndex.stamp = stamp;
    if (!any()) return mIndex;
    const auto& outfit = now();
    Callers callers;
    for (const auto& each : mOutfits) callers.add(each);
    const auto elsewhere = [&](const LLUUID& item)
    {
        return std::any_of(mOutfits.begin(), mOutfits.end(), [&](const Outfit& other) { return &other != &outfit && other.own.count(item) > 0; });
    };
    const auto& list = library.pictures();
    std::vector<Policy::File> files;
    for (size_t i = 0; i < list.size(); ++i)
    {
        const auto& picture = list[i];
        if (!outfit.own.count(picture.item)
            && (mAds.count(picture.item) || outfit.gone.count(picture.item) || !callers.after(size_t(mCurrent), picture.name, picture.lower) || elsewhere(picture.item))) continue;
        mIndex.files.push_back({i, Policy::read(picture.name, knows, true)});
        files.push_back(mIndex.files.back().file);
    }
    mIndex.parted = Policy::parted(files);
    for (size_t k = 0; k < mIndex.files.size(); ++k)
    {
        auto& file = mIndex.files[k].file;
        const auto& picture = list[mIndex.files[k].index];
        Policy::settle(file, mIndex.parted);
        mIndex.at.emplace(picture.item, k);
        if (!picture.copy || file.role == Policy::Role::Other || !file.body.empty()) continue;
        auto& where = file.role == Policy::Role::Bumps ? mIndex.bumps : file.role == Policy::Role::Shine ? mIndex.shine : mIndex.colour;
        where.emplace(keyOf(file.rig, file.part, file.colour), picture.item); // newest first, so the newest file wins
    }
    return mIndex;
}

bool LLRPCreatorRack::owns(const LLUUID& item) const { return index().at.count(item) > 0; }

bool LLRPCreatorRack::belongs(const LLUUID& item) const
{
    const auto* picture = LLRPCreatorLibrary::instance().byItem(item);
    const auto words = picture ? Policy::split(picture->name) : Policy::Words();
    return std::any_of(mOutfits.begin(), mOutfits.end(), [&](const Outfit& outfit)
        { return outfit.own.count(item) || (!mAds.count(item) && !outfit.gone.count(item) && Callers::says({outfit.key, Policy::split(outfit.name)}, words)); });
}

std::string LLRPCreatorRack::home(const LLUUID& item, const std::string& open) const
{
    if (mAds.count(item)) return {};
    const auto* picture = LLRPCreatorLibrary::instance().byItem(item);
    const auto words = picture ? Policy::split(picture->name) : Policy::Words();
    std::string best;
    S32 most = 0;
    for (const auto& outfit : mOutfits)
    {
        const bool own = outfit.id == open;
        const S32 says = Callers::says({outfit.key, Policy::split(outfit.name)}, words);
        if (own && best.empty()) best = outfit.id;
        if (says && says * 2 + own > most) { most = says * 2 + own; best = outfit.id; }
    }
    return best;
}

bool LLRPCreatorRack::keep(const std::vector<LLUUID>& items, const std::string& outfit)
{
    const auto at = std::find_if(mOutfits.begin(), mOutfits.end(), [&](const Outfit& one) { return one.id == outfit; });
    if (at == mOutfits.end()) return false;
    for (const auto& item : items) if (item.notNull()) { at->own.insert(item); at->gone.erase(item); }
    ++mOwned;
    touch();
    return true;
}

std::vector<LLRPCreatorRack::Kept> LLRPCreatorRack::kept(const std::vector<LLUUID>& items) const
{
    std::vector<Kept> out;
    for (const auto& item : items) out.push_back({item, now().own.count(item) > 0, now().gone.count(item) > 0});
    return out;
}

void LLRPCreatorRack::keepAgain(const std::vector<Kept>& list)
{
    for (const auto& was : list)
    {
        if (was.own) mine().own.insert(was.item); else mine().own.erase(was.item);
        if (was.gone) mine().gone.insert(was.item); else mine().gone.erase(was.item);
    }
    ++mOwned;
}

void LLRPCreatorRack::drop(const LLUUID& item)
{
    if (!any()) return;
    const auto* picture = LLRPCreatorLibrary::instance().byItem(item);
    const std::string name = inQuotes(picture ? picture->name : "It");
    remember("taking out " + name, [this, was = kept({item}), id = now().id]() { if (any() && now().id == id) keepAgain(was); });
    mine().own.erase(item);
    mine().gone.insert(item);
    ++mOwned;
    touch();
    RPCreatorMode::notify(name + " is out of " + now().name + ". It stays in your inventory.");
}

void LLRPCreatorRack::adopt()
{
    if (!any()) return;
    const auto& library = LLRPCreatorLibrary::instance();
    auto& outfit = mine();
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
        for (S32 j = 0; j < S32(outfit.colours.size()); ++j)
            for (auto* piece : parts(mesh(i, j)))
                for (S32 face = 0; face < piece->getNumTEs(); ++face)
                {
                    bool material = false;
                    const LLUUID asset = worn(piece, face, material);
                    if (const auto* picture = blank(asset) ? nullptr : library.byAsset(asset); picture && !outfit.gone.count(picture->item)) outfit.own.insert(picture->item);
                }
    outfit.adopted = true;
    ++mOwned;
    touch();
}

// What a picture's name says, read the way the rest of this outfit's are.
Policy::File LLRPCreatorRack::reading(const LLUUID& item) const
{
    const auto& list = index();
    if (const auto at = list.at.find(item); at != list.at.end()) return list.files[at->second].file;
    const auto* picture = LLRPCreatorLibrary::instance().byItem(item);
    if (!picture) return {};
    auto file = Policy::read(picture->name, known(), true);
    Policy::settle(file, list.parted);
    return file;
}

S32 LLRPCreatorRack::meantFor(const LLUUID& item) const { return any() ? S32(reading(item).rig) : -1; }

LLRPCreatorRack::Rigs LLRPCreatorRack::meant(const LLUUID& item, const Rigs& rigs) const
{
    if (!rigs.empty() || now().rigs.size() < 2) return rigs;
    const S32 rig = meantFor(item);
    return rig < 0 ? rigs : Rigs{rig};
}

LLUUID LLRPCreatorRack::version(S32 rig, const LLUUID& item) const
{
    const auto& list = index();
    const auto at = list.at.find(item);
    if (at == list.at.end()) return item;
    const auto& file = list.files[at->second].file;
    if (file.rig >= 0 || !file.body.empty() || file.role != Policy::Role::Colour) return item;
    const auto own = list.colour.find(keyOf(rig, file.part, file.colour));
    return own == list.colour.end() ? item : own->second;
}

std::string LLRPCreatorRack::titleOf(const LLUUID& asset) const
{
    const auto& list = index();
    if (mTitlesFor != list.stamp) { mTitles.clear(); mTitlesFor = list.stamp; }
    if (const auto at = mTitles.find(asset); at != mTitles.end()) return at->second;
    std::string title;
    if (const auto* picture = blank(asset) ? nullptr : LLRPCreatorLibrary::instance().byAsset(asset))
    {
        const auto file = reading(picture->item);
        title = file.doubt > 1 ? Policy::ownName(picture->name, known()) : spoken(file.colour);
    }
    return mTitles[asset] = title;
}

std::string LLRPCreatorRack::voted(S32 rig, S32 colour, bool half) const
{
    std::map<std::string, S32> votes;
    S32 total = 0;
    for (S32 i = 0; any() && i < S32(now().rigs.size()); ++i)
        if (rig < 0 || rig == i)
            for (auto* piece : parts(mesh(i, colour)))
                for (S32 face = 0; face < piece->getNumTEs(); ++face)
                {
                    bool material = false;
                    ++total;
                    if (const auto title = titleOf(worn(piece, face, material)); !title.empty()) ++votes[title];
                }
    const auto best = std::max_element(votes.begin(), votes.end(), [](const auto& a, const auto& b) { return a.second < b.second; });
    return best == votes.end() || (half && best->second * 2 < total) ? std::string() : best->first;
}

std::string LLRPCreatorRack::shade(S32 colour) const
{
    const std::string& name = now().colours[colour];
    const std::string title = Policy::unnamed(name, "Colour") ? voted(-1, colour, true) : std::string();
    return title.empty() ? name : title;
}

// "Colour 3" takes its name from what most of it wears.
std::string LLRPCreatorRack::nameColumn(S32 colour)
{
    const std::string was = now().colours[colour];
    const std::string name = Policy::fit(shade(colour), 24);
    if (name == was || name.empty() || alreadyCalled(now().colours, colour, name)) return {};
    mine().colours[colour] = name;
    mine().clean = false;
    touch();
    return was;
}

bool LLRPCreatorRack::start(const std::vector<LLUUID>& pictures) { return begin({}, {}, pictures); }

// `names` are what the meshes are called, for when the region has not told us yet.
bool LLRPCreatorRack::begin(std::map<LLUUID, std::string> names, const std::vector<LLUUID>& order, const std::vector<LLUUID>& pictures)
{
    if (!allowed()) return false;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return false; }
    if (mOutfits.size() >= kMostOutfits) { RPCreatorMode::notify("The list holds 40 outfits. Remove one you have finished first."); return false; }
    struct Seed { LLViewerObject* root; std::string name, shape; Policy::Words words; LLVector3 at; };
    std::vector<Seed> seeds;
    auto selection = LLSelectMgr::instance().getSelection();
    S32 locked = 0;
    for (auto it = selection->begin(); it != selection->end(); ++it)
        if (auto* object = (*it)->getObject(); object && (*it)->mValid) names[object->getID()] = (*it)->mName;
    for (auto* root : pickedRoots())
    {
        if (!root->permModify() || root->isPermanentEnforced() || !root->getVolume()) { ++locked; continue; }
        Seed seed;
        seed.root = root;
        seed.name = names[root->getID()];
        seed.words = Policy::split(seed.name);
        seed.shape = shapeOf(parts(root));
        seed.at = root->getPositionAgent();
        seeds.push_back(std::move(seed));
    }
    if (seeds.empty())
    {
        RPCreatorMode::notify(locked ? "You can't change those, so they can't go on the rack." : "Select the meshes in the world first.");
        return false;
    }
    if (std::any_of(seeds.begin(), seeds.end(), [](const Seed& seed) { return seed.name.empty(); }))
    { RPCreatorMode::notify("Their names are still arriving. Try again in a moment."); return false; }

    Outfit outfit;
    outfit.id = LLUUID::generateNewID().asString();
    outfit.region = seeds.front().root->getRegion() ? seeds.front().root->getRegion()->getRegionID() : LLUUID::null;
    // What the names share is the outfit. With one mesh, everything but its rig.
    std::vector<Policy::Words> words;
    for (const auto& seed : seeds) words.push_back(seed.words);
    Policy::Words shared = Policy::common(words);
    if (seeds.size() == 1 && shared.size() > 2) shared.resize(2);
    const auto& library = LLRPCreatorLibrary::instance();
    const auto wearing = [&](LLViewerObject* root)
    {
        std::vector<std::string> list;
        for (auto* part : parts(root))
            for (S32 face = 0; face < part->getNumTEs(); ++face)
            {
                const LLUUID material = part->getRenderMaterialID(U8(face));
                const auto* entry = part->getTE(U8(face));
                const auto* picture = library.byAsset(material.notNull() ? material : entry ? entry->getID() : LLUUID::null);
                if (picture) list.push_back(picture->name);
            }
        return list;
    };
    if (shared.empty())
    {
        // Meshes called "Object" still wear textures with real names.
        std::vector<Policy::Words> files;
        for (const auto& seed : seeds) for (const auto& name : wearing(seed.root)) files.push_back(Policy::split(name));
        if (files.empty())
        {
            // Nothing on them yet, so the pictures that came with them say it.
            for (const auto& id : pictures) if (const auto* item = gInventory.getItem(id)) files.push_back(Policy::split(item->getName()));
            shared = Policy::common(files);
            if (std::none_of(shared.begin(), shared.end(), [](const std::string& word) { return Policy::proper(word); })) shared.clear();
        }
        else shared = Policy::common(files);
    }
    const auto uses = [&](const std::string& word)
    {
        S32 total = 0;
        for (const auto& picture : library.pictures())
            if (picture.lower.find(word) != std::string::npos && !mAds.count(picture.item))
            {
                const auto own = Policy::split(picture.name);
                if (std::find(own.begin(), own.end(), word) != own.end() && ++total >= 400) break;
            }
        return total;
    };
    // Its key is the shared word your texture files use. "Dress" is only taken when nothing says more.
    S32 best = -1;
    for (const auto& word : shared)
        if (const S32 total = uses(word) + (Policy::proper(word) ? 1000 : 0); total > best) { best = total; outfit.key = word; }
    outfit.name = shared.empty() ? "My outfit" : Policy::titles(shared);
    outfit.own.insert(pictures.begin(), pictures.end());

    // Copies of the same mesh are one rig in several colours.
    struct Kin { std::string shape; std::vector<const Seed*> copies, seats; };
    std::vector<Kin> rigs;
    for (const auto& seed : seeds)
    {
        auto at = std::find_if(rigs.begin(), rigs.end(), [&](const Kin& rig) { return rig.shape == seed.shape; });
        if (at == rigs.end()) { if (S32(rigs.size()) >= kMostRigs) continue; rigs.push_back({seed.shape, {}, {}}); at = std::prev(rigs.end()); }
        if (at->copies.size() < kMostColours) at->copies.push_back(&seed);
    }
    // The copies show which way a rack runs, wherever you stand yourself.
    S32 facing = quarter();
    LLVector3 reach;
    for (const auto& rig : rigs)
        for (const auto* seed : rig.copies)
            for (S32 axis = 0; axis < 2; ++axis) reach.mV[axis] = llmax(reach.mV[axis], std::abs(seed->at.mV[axis] - rig.copies.front()->at.mV[axis]));
    if (const S32 along = facing & 1; reach.mV[1 - along] > reach.mV[along] + .05f)
    {
        const LLVector3 look = LLViewerCamera::getInstance()->getAtAxis();
        facing = (facing + (awayOf(facing + 1) * look > awayOf(facing + 3) * look ? 1 : 3)) & 3;
    }
    outfit.facing = facing;
    const LLVector3 right = rightOf(facing);
    const auto* fullest = &rigs.front();
    for (auto& rig : rigs)
    {
        std::stable_sort(rig.copies.begin(), rig.copies.end(), [&](const Seed* a, const Seed* b) { return a->at * right < b->at * right; });
        if (rig.copies.size() > fullest->copies.size()) fullest = &rig;
    }
    // The fullest row shows where the columns are, so a gap in another row stays where it is.
    std::vector<F32> columns;
    for (const auto* seed : fullest->copies) columns.push_back(seed->at * right);
    const size_t across = columns.size();
    for (auto& rig : rigs)
    {
        std::vector<F32> at;
        for (const auto* seed : rig.copies) at.push_back(seed->at * right);
        const auto where = Policy::seats(at, columns);
        rig.seats.assign(across, nullptr);
        for (size_t k = 0; k < where.size(); ++k) rig.seats[where[k]] = rig.copies[k];
    }
    // Rigs go in the order they stand: left to right, from the back row to the front one, or from the top down.
    // Meshes you just uploaded keep the order of your list.
    const auto middleOf = [](const Kin& rig, const LLVector3& way)
    {
        F32 sum = 0.f;
        for (const auto* seed : rig.copies) sum += seed->at * way;
        return sum / F32(rig.copies.size());
    };
    const std::array<LLVector3, 3> ways{right, awayOf(facing) * -1.f, LLVector3(0.f, 0.f, -1.f)};
    size_t way = 0;
    F32 longest = 0.f;
    for (size_t k = 0; k < ways.size(); ++k)
    {
        F32 low = 1e6f, high = -1e6f;
        for (const auto& rig : rigs) { const F32 at = middleOf(rig, ways[k]); low = llmin(low, at); high = llmax(high, at); }
        if (high - low > longest + .05f) { longest = high - low; way = k; }
    }
    const auto listed = [&](const Kin& rig) { return std::find(order.begin(), order.end(), rig.copies.front()->root->getID()) - order.begin(); };
    std::stable_sort(rigs.begin(), rigs.end(), [&](const Kin& a, const Kin& b)
        { return order.empty() ? middleOf(a, ways[way]) < middleOf(b, ways[way]) : listed(a) < listed(b); });
    outfit.built = across > 1;
    outfit.air = outfit.built && way == 2;
    // Its files: what you uploaded for it, and what is called after it.
    auto knows = knowing(outfit);
    const auto rigOf = [&](const Seed& first)
    {
        const std::string name = Policy::knownRig(first.words);
        if (!name.empty()) return name;
        Policy::Words rest = Policy::without(first.words, shared);
        rest.erase(std::remove_if(rest.begin(), rest.end(), [&](const std::string& word) { return knows.shades.count(word) || Policy::shadeWord(word); }), rest.end());
        return Policy::titles(rest);
    };
    for (const auto& rig : rigs) knows.rig(rigOf(*rig.copies.front()));
    Callers callers;
    for (const auto& each : mOutfits) callers.add(each);
    callers.add(outfit);
    std::vector<Policy::File> files;
    for (const auto& picture : library.pictures())
        if (picture.copy && (outfit.own.count(picture.item) || (!mAds.count(picture.item) && callers.after(callers.list.size() - 1, picture.name, picture.lower))))
            files.push_back(Policy::read(picture.name, knows, true));
    const bool parted = Policy::parted(files);
    for (auto& file : files) Policy::settle(file, parted);
    const auto inFiles = Policy::colours(files);
    for (const auto& colour : inFiles) knows.colour(colour);
    for (size_t j = 0; j < across; ++j)
    {
        // A column is called after the colour most of it wears.
        std::map<std::string, S32> votes;
        for (const auto& rig : rigs)
            if (rig.seats[j]) for (const auto& name : wearing(rig.seats[j]->root))
            {
                auto file = Policy::read(name, knows, true);
                Policy::settle(file, parted);
                if (!file.colour.empty()) ++votes[file.colour];
            }
        std::string name;
        S32 most = 0;
        for (const auto& [colour, total] : votes) if (total > most) { most = total; name = Policy::fit(spoken(colour), 24); }
        if (name.empty() || std::find(outfit.colours.begin(), outfit.colours.end(), name) != outfit.colours.end())
            name = "Colour " + std::to_string(j + 1);
        outfit.colours.push_back(name);
    }
    for (const auto& rig : rigs)
    {
        std::string name = rigOf(*rig.copies.front());
        if (name.empty() || name.size() > 24) name = "Rig " + std::to_string(outfit.rigs.size() + 1);
        const std::string base = name;
        for (S32 n = 2; std::find(outfit.rigs.begin(), outfit.rigs.end(), name) != outfit.rigs.end(); ++n) name = base + " " + std::to_string(n);
        outfit.rigs.push_back(name);
        std::vector<LLUUID> row(across);
        std::vector<std::string> called(across);
        for (size_t j = 0; j < across; ++j) if (const auto* seed = rig.seats[j]) { row[j] = seed->root->getID(); called[j] = seed->name; }
        outfit.mesh.push_back(std::move(row));
        outfit.called.push_back(std::move(called));
    }
    S32 number = 0;
    for (auto* part : parts(rigs.front().copies.front()->root))
        for (S32 face = 0; face < part->getNumTEs() && outfit.parts.size() < kMostParts; ++face)
            outfit.parts.push_back("Part " + std::to_string(++number));
    if (outfit.parts.empty()) { RPCreatorMode::notify("That mesh has nothing to texture."); return false; }
    outfit.named.assign(outfit.parts.size(), false);
    outfit.steps = {{"Landmark and care note are in", false}, {kAdStep, false}};
    // They came for this one, not for the outfit you had open before.
    if (any())
        for (const auto& id : pictures)
            if (const auto* picture = library.byItem(id); picture && mine().own.count(id) && !wears(picture->asset)) mine().own.erase(id);
    mOutfits.push_back(std::move(outfit));
    mCurrent = S32(mOutfits.size()) - 1;
    stale();
    mSeen = 0.;
    mUndo.clear();
    mNaming.typed.clear();
    mFound.clear();
    for (const auto& colour : inOrder(inFiles, slug(now().colours.front()), kMostColours)) mFound.push_back({spoken(colour), true});
    mFoundFor = 0;
    touch();
    if (library.edition()) adopt();
    nameParts(mine(), names);
    measure();
    touch();
    RPCreatorMode::notify(locked ? count(locked, "mesh was", "meshes were") + " left out because you can't change " + (locked == 1 ? "it." : "them.")
        : "Started " + inQuotes(now().name) + " with " + count(S32(now().rigs.size()), "rig.", "rigs."));
    return true;
}

// It keeps the spacing you gave it, so whatever is added stands in line with what is there.
void LLRPCreatorRack::measure()
{
    auto& outfit = mine();
    const S32 rigs = S32(outfit.rigs.size()), colours = S32(outfit.colours.size());
    const auto all = sizes();
    const LLVector3 right = rightOf(outfit.facing), back = outfit.air ? LLVector3(0.f, 0.f, 1.f) : awayOf(outfit.facing);
    std::vector<LLVector3> at(size_t(rigs) * size_t(colours));
    std::vector<bool> here(at.size(), false);
    LLVector3 half;
    for (S32 i = 0; i < rigs; ++i)
        for (S32 j = 0; j < colours; ++j) here[size_t(i) * colours + j] = bounds(mesh(i, j), at[size_t(i) * colours + j], half);
    F32 across = 0.f, behind = 0.f;
    S32 columns = 0, rows = 0;
    for (S32 i = 0; i < rigs; ++i)
        for (S32 j = 0; j < colours; ++j)
        {
            const size_t own = size_t(i) * colours + j, next = own + 1, front = own + colours;
            if (!here[own]) continue;
            if (j + 1 < colours && here[next]) { across += (at[next] - at[own]) * right; ++columns; }
            if (i + 1 < rigs && here[front]) { behind += (at[own] - at[front]) * back; ++rows; }
        }
    // Only what stands like a rack has a spacing of its own.
    if (outfit.built && columns && across / F32(columns) > all.wide * .5f) outfit.gapX = llclamp(across / F32(columns) - all.wide, .02f, 2.f);
    const F32 thick = outfit.air ? all.tall : all.deep;
    if (outfit.built && rows && behind / F32(rows) > thick * .5f) outfit.gapY = llclamp(behind / F32(rows) - thick, .02f, 2.f);
    // Missing copies need to know where the rack stands.
    outfit.origin = LLVector3::zero;
    LLVector3 sum;
    S32 total = 0;
    for (S32 i = 0; i < rigs; ++i)
        for (S32 j = 0; j < colours; ++j)
            if (here[size_t(i) * colours + j]) { sum += at[size_t(i) * colours + j] - place(i, j, all); ++total; }
    if (total) outfit.origin = sum * (1.f / F32(total));
}

// A part takes its name from the file it already wears, or from its own linked piece.
void LLRPCreatorRack::nameParts(Outfit& outfit, const std::map<LLUUID, std::string>& names)
{
    const auto list = matched(0, 0);
    const auto taken = [&](const std::string& name) { return std::find(outfit.parts.begin(), outfit.parts.end(), name) != outfit.parts.end(); };
    size_t index = 0;
    for (auto* part : list)
        for (S32 face = 0; face < part->getNumTEs() && index < outfit.parts.size(); ++face, ++index)
        {
            bool material = false;
            const auto* picture = LLRPCreatorLibrary::instance().byAsset(worn(part, face, material));
            std::string name;
            if (picture) if (const auto file = reading(picture->item); file.doubt < 2) name = spoken(file.part);
            if (name.empty() && list.size() > 1 && part->getNumTEs() == 1)
                if (const auto own = names.find(part->getID()); own != names.end() && own->second != "Object" && own->second != "Primitive")
                {
                    Policy::File made;
                    const auto words = Policy::ownWords(own->second, known(), true, made);
                    if (made.rig < 0 && made.body.empty()) name = Policy::titles(words);
                }
            if (name.empty() || name.size() > 24 || taken(name)) continue;
            outfit.parts[index] = name;
            outfit.named[index] = true;
        }
    touch();
}

// New files show up as colours while you are still getting ready.
void LLRPCreatorRack::findColours()
{
    const auto& list = index();
    if (mFoundFor == list.stamp) return;
    mFoundFor = list.stamp;
    std::vector<Policy::File> files;
    for (const auto& one : list.files) if (LLRPCreatorLibrary::instance().pictures()[one.index].copy) files.push_back(one.file);
    for (const auto& colour : inOrder(Policy::colours(files), slug(now().colours.front()), kMostColours))
        if (mFound.size() < kMostColours && std::none_of(mFound.begin(), mFound.end(), [&](const Found& found) { return slug(found.name) == colour; }))
        {
            mFound.push_back({spoken(colour), true});
            ++mChanges;
        }
}

void LLRPCreatorRack::addFound(const std::string& name)
{
    if (name.empty()) return;
    const std::string own = Policy::fit(name, 24);
    // One that is already in the list is turned on instead of standing there twice.
    for (auto& found : mFound) if (slug(found.name) == slug(own)) { found.on = true; return; }
    if (mFound.size() >= kMostColours) { RPCreatorMode::notify("A rack holds 12 colours."); return; }
    mFound.push_back({own, true});
    touch();
}

void LLRPCreatorRack::learn(S32 part, const LLUUID& item)
{
    auto& outfit = mine();
    if (outfit.named[part]) return;
    const auto file = reading(item);
    const std::string name = spoken(file.part);
    if (file.doubt > 1 || name.empty() || name.size() > 24 || std::find(outfit.parts.begin(), outfit.parts.end(), name) != outfit.parts.end()) return;
    outfit.parts[part] = name;
    outfit.named[part] = true;
    touch();
}

void LLRPCreatorRack::renameOutfit(const std::string& name)
{
    if (!any() || name.empty()) return;
    mine().name = Policy::fit(name, 40);
    mine().clean = false;
    touch();
}

void LLRPCreatorRack::renameRig(S32 rig, const std::string& name)
{
    if (!any() || rig < 0 || rig >= S32(now().rigs.size()) || name.empty()) return;
    if (const auto* other = alreadyCalled(now().rigs, rig, name)) { RPCreatorMode::notify(inQuotes(*other) + " is already on the rack."); return; }
    mine().rigs[rig] = Policy::fit(name, 24);
    mine().clean = false;
    touch();
}

void LLRPCreatorRack::renameColour(S32 colour, const std::string& name)
{
    if (!any() || colour < 0 || colour >= S32(now().colours.size()) || name.empty()) return;
    if (const auto* other = alreadyCalled(now().colours, colour, name)) { RPCreatorMode::notify(inQuotes(*other) + " is already on the rack."); return; }
    mine().colours[colour] = Policy::fit(name, 24);
    mine().clean = false;
    touch();
}

void LLRPCreatorRack::renamePart(S32 part, const std::string& name)
{
    if (!any() || part < 0 || part >= S32(now().parts.size()) || name.empty()) return;
    if (const auto* other = alreadyCalled(now().parts, part, name)) { RPCreatorMode::notify("Another part is already called " + inQuotes(*other) + "."); return; }
    mine().parts[part] = Policy::fit(name, 24);
    mine().named[part] = true;
    touch();
}

void LLRPCreatorRack::setBudget(S32 budget)
{
    if (!any()) return;
    mine().budget = llclamp(budget, 1, 30000);
    touch();
}

// ---------------------------------------------------------------- meshes

LLViewerObject* LLRPCreatorRack::mesh(S32 rig, S32 colour) const
{
    if (!any() || rig < 0 || rig >= S32(now().mesh.size()) || colour < 0 || colour >= S32(now().mesh[rig].size())) return nullptr;
    const auto& id = now().mesh[rig][colour];
    auto* object = id.isNull() ? nullptr : gObjectList.findObject(id);
    return usable(object) ? object : nullptr;
}

bool LLRPCreatorRack::missing(S32 rig, S32 colour) const
{
    if (!any() || !now().built || mesh(rig, colour)) return false;
    // While you are still arriving nothing counts as gone.
    return now().mesh[rig][colour].isNull() || (mSeen > 0. && LLTimer::getElapsedSeconds() - mSeen > 8.);
}

std::vector<LLRPCreatorRack::Cell> LLRPCreatorRack::missing() const
{
    std::vector<Cell> out;
    if (any() && mSeen > 0.)
        for (S32 i = 0; i < S32(now().rigs.size()); ++i)
            for (S32 j = 0; j < S32(now().colours.size()); ++j) if (missing(i, j) && !left(i, j)) out.emplace_back(i, j);
    return out;
}

void LLRPCreatorRack::leave(const std::vector<Cell>& list, bool out)
{
    if (!any() || busy()) return;
    for (const auto& cell : list)
        if (cell.first >= 0 && cell.second >= 0 && cell.first < S32(now().rigs.size()) && cell.second < S32(now().colours.size()))
        {
            if (out) mine().out.insert(cell); else mine().out.erase(cell);
        }
    stale();
    touch();
}

std::vector<LLViewerObject*> LLRPCreatorRack::parts(LLViewerObject* root)
{
    std::vector<LLViewerObject*> list;
    if (!usable(root)) return list;
    list.push_back(root);
    for (const auto& child : root->getChildren())
        if (child.notNull() && usable(child.get()) && child->getVolume()) list.push_back(child.get());
    // Pieces reach the viewer in any order; their numbers follow the linking order.
    std::sort(list.begin() + 1, list.end(), [](LLViewerObject* a, LLViewerObject* b) { return a->getLocalID() < b->getLocalID(); });
    return list;
}

void LLRPCreatorRack::standing(S32 rig, S32 colour, LLVector3& middle, LLVector3& half) const
{
    if (bounds(mesh(rig, colour), middle, half)) return;
    middle = place(rig, colour);
    half = size(rig) * .5f;
}

LLVector3 LLRPCreatorRack::across() const { return any() ? rightOf(now().facing) : LLVector3::x_axis; }

S32 LLRPCreatorRack::outside() const
{
    S32 total = 0, a, b, c;
    for (auto* object : pickedRoots()) if (!locate(object, 0, a, b, c)) ++total;
    return total;
}

bool LLRPCreatorRack::seenAt(const LLVector3& place, LLVector3& agent) const
{
    auto* region = any() ? LLWorld::getInstance()->getRegionFromID(now().region) : nullptr;
    if (!region) return false;
    agent = region->getPosAgentFromRegion(place);
    return true;
}

// The pieces of a copy, in the same order as the mesh its row started from.
std::vector<LLViewerObject*> LLRPCreatorRack::matched(S32 rig, S32 colour) const
{
    auto* root = mesh(rig, colour);
    auto own = parts(root);
    if (own.size() < 3) return own;
    LLViewerObject* first = nullptr;
    for (S32 j = 0; j < S32(now().colours.size()) && !first; ++j) first = mesh(rig, j);
    if (first == root) return own;
    const auto model = parts(first);
    if (model.size() != own.size()) return own;
    std::vector<LLViewerObject*> out{root}, rest(own.begin() + 1, own.end());
    for (size_t k = 1; k < model.size(); ++k)
    {
        const auto shape = model[k]->getVolume()->getParams().getSculptID();
        auto best = rest.begin();
        F32 least = 1e9f;
        for (auto it = rest.begin(); it != rest.end(); ++it)
        {
            const F32 off = ((*it)->getPosition() - model[k]->getPosition()).length() + ((*it)->getScale() - model[k]->getScale()).length()
                + ((*it)->getVolume()->getParams().getSculptID() == shape ? 0.f : 1000.f);
            if (off < least) { least = off; best = it; }
        }
        out.push_back(*best);
        rest.erase(best);
    }
    return out;
}

LLRPCreatorRack::Face LLRPCreatorRack::faceOf(S32 rig, S32 part, S32 colour) const
{
    for (auto* piece : matched(rig, colour))
    {
        const S32 faces = piece->getNumTEs();
        if (part < faces) return {piece, part, rig};
        part -= faces;
    }
    return {};
}

std::vector<LLRPCreatorRack::Face> LLRPCreatorRack::faces(const Cells& cells, const Rigs& rigs) const
{
    std::vector<Face> list;
    if (!any()) return list;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        if (rigs.empty() || rigs.count(i))
            for (const auto& [part, colour] : cells)
                if (auto face = faceOf(i, part, colour); face.part.notNull() && face.part->permModify()) list.push_back(std::move(face));
    return list;
}

bool LLRPCreatorRack::locate(LLViewerObject* object, S32 face, S32& rig, S32& colour, S32& part) const
{
    if (!any() || !usable(object)) return false;
    const auto* root = object->getRootEdit();
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        for (S32 j = 0; j < S32(now().colours.size()); ++j)
        {
            if (now().mesh[i][j] != root->getID()) continue;
            rig = i;
            colour = j;
            part = 0;
            for (auto* piece : matched(i, j))
            {
                if (piece == object) { part += llmax(0, face); break; }
                part += piece->getNumTEs();
            }
            part = llclamp(part, 0, S32(now().parts.size()) - 1);
            return true;
        }
    return false;
}

LLVector3 LLRPCreatorRack::size(S32 rig) const
{
    LLVector3 middle, half;
    if (any())
        for (S32 j = 0; j < S32(now().colours.size()); ++j)
            if (bounds(mesh(rig, j), middle, half)) return half * 2.f;
    return LLVector3(.5f, .5f, 1.f);
}

LLRPCreatorRack::Sizes LLRPCreatorRack::sizes() const
{
    Sizes out;
    if (!any()) return out;
    const bool turned = now().facing & 1;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
    {
        const LLVector3 own = size(i);
        out.wide = llmax(out.wide, own.mV[turned ? VY : VX]);
        out.deep = llmax(out.deep, own.mV[turned ? VX : VY]);
        out.tall = llmax(out.tall, own.mV[VZ]);
        out.high.push_back(own.mV[VZ]);
    }
    return out;
}

LLVector3 LLRPCreatorRack::place(S32 rig, S32 colour, const Sizes& all) const
{
    if (!any() || rig < 0 || rig >= S32(all.high.size())) return LLVector3::zero;
    const auto& outfit = now();
    const auto spot = Policy::spot(rig, colour, S32(outfit.rigs.size()), all.wide, all.deep, all.tall, outfit.gapX, outfit.gapY, outfit.air, all.high[rig]);
    LLVector3 at = outfit.origin + rightOf(outfit.facing) * spot.across + awayOf(outfit.facing) * spot.back;
    at.mV[VZ] += spot.up;
    return at;
}

bool LLRPCreatorRack::roomFor(S32 prims) const
{
    auto* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel();
    if (!parcel || parcel->getSimWideMaxPrimCapacity() <= 0) return true;
    const S32 left = parcel->getSimWideMaxPrimCapacity() - parcel->getSimWidePrimCount();
    if (prims <= left) return true;
    RPCreatorMode::notify("This land has room for " + std::to_string(llmax(0, left)) + " more, and that needs about " + std::to_string(prims) + ".");
    return false;
}

void LLRPCreatorRack::build()
{
    if (!any() || now().built || busy() || !allowed()) return;
    auto& outfit = mine();
    std::vector<std::string> colours;
    for (const auto& found : mFound) if (found.on && colours.size() < kMostColours) colours.push_back(found.name);
    if (colours.empty()) colours = outfit.colours;
    const S32 rigs = S32(outfit.rigs.size()), across = S32(colours.size());
    F32 land = 0.f;
    LLVector3 middle;
    F32 floor = 1e6f;
    for (S32 i = 0; i < rigs; ++i)
    {
        auto* base = mesh(i, 0);
        LLVector3 at, half;
        if (!base || !bounds(base, at, half)) { RPCreatorMode::notify(outfit.rigs[i] + " isn't here any more. Rez it again, then start over."); return; }
        if (across > 1 && !base->permCopy()) { RPCreatorMode::notify("You can't copy " + outfit.rigs[i] + ", so the rack can't be built from it."); return; }
        land += base->getLinksetCost() * F32(across - 1);
        middle += at;
        floor = llmin(floor, at.mV[VZ] - half.mV[VZ]);
    }
    if (!roomFor(llceil(land))) return;
    middle *= 1.f / F32(rigs);
    outfit.facing = quarter();
    const auto all = sizes();
    const F32 span = F32(across - 1) * (all.wide + outfit.gapX), depth = outfit.air ? 0.f : F32(rigs - 1) * (all.deep + outfit.gapY);
    LLVector3 origin = middle - rightOf(outfit.facing) * (span * .5f) - awayOf(outfit.facing) * (depth * .5f);
    origin.mV[VZ] = floor;
    // Keep the whole rack inside the region.
    auto* region = mesh(0, 0)->getRegion();
    const LLVector3 end = origin + rightOf(outfit.facing) * span + awayOf(outfit.facing) * depth;
    for (S32 axis = 0; axis < 2; ++axis)
    {
        const F32 low = llmin(origin.mV[axis], end.mV[axis]), high = llmax(origin.mV[axis], end.mV[axis]), edge = region->getWidth() - 1.f;
        if (low < 1.f) origin.mV[axis] += 1.f - low;
        else if (high > edge) origin.mV[axis] -= high - edge;
    }
    outfit.origin = origin;
    outfit.region = region->getRegionID();

    std::vector<LLViewerObject*> bases;
    for (S32 i = 0; i < rigs; ++i) bases.push_back(mesh(i, 0));
    const auto was = stands(bases);
    const auto before = outfit.colours;
    std::vector<Before> looks;
    for (S32 i = 0; i < rigs; ++i)
        for (S32 p = 0; p < S32(outfit.parts.size()); ++p) if (const auto face = faceOf(i, p, 0); face.part.notNull()) looks.push_back(read(face));
    remember("building the rack", [this, id = outfit.id, was, before, looks]()
    {
        // Copies go to your trash through the viewer's own delete, so nothing is lost.
        if (!any() || now().id != id) return;
        auto& rack = mine();
        std::vector<LLViewerObject*> copies;
        for (S32 i = 0; i < S32(rack.rigs.size()); ++i)
        {
            for (S32 j = 1; j < S32(rack.colours.size()); ++j) if (auto* object = mesh(i, j)) copies.push_back(object);
            rack.mesh[i].resize(before.size());
            rack.called[i].resize(before.size());
        }
        for (const auto& colour : rack.colours)
            if (std::none_of(mFound.begin(), mFound.end(), [&](const Found& found) { return found.name == colour; })) mFound.push_back({colour, true});
        rack.colours = before;
        rack.built = false;
        rack.typed.clear();
        putBack(was);
        for (const auto& look : looks) restore(look);
        if (!copies.empty())
        {
            Borrow borrow(copies);
            LLSelectMgr::instance().selectDelete();
        }
    });
    outfit.colours = colours;
    outfit.built = true;
    std::vector<Cell> list;
    for (S32 i = 0; i < rigs; ++i)
    {
        outfit.mesh[i].resize(across);
        outfit.called[i].resize(across);
        for (S32 j = 1; j < across; ++j) list.emplace_back(i, j);
    }
    touch();
    copy(list, true);
    if (list.empty()) settle();
    else RPCreatorMode::notify("Making " + count(S32(list.size()), "copy", "copies") + "\xE2\x80\xA6");
}

void LLRPCreatorRack::remind()
{
    mKnown.clear();
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
        if (auto* object = gObjectList.getObject(i); object && object->permYouOwner()) mKnown.insert(object->getID());
}

// There can be tens of thousands of things around you, so the cheapest questions come first.
std::vector<LLViewerObject*> LLRPCreatorRack::strangers() const
{
    std::vector<LLViewerObject*> out;
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        auto* object = gObjectList.getObject(i);
        if (!object || !object->permYouOwner() || object->getParent() || object->isDead() || !object->getVolume()) continue;
        if (!mKnown.count(object->getID()) && usable(object) && !object->isAttachment()) out.push_back(object);
    }
    return out;
}

void LLRPCreatorRack::copy(const std::vector<Cell>& list, bool building)
{
    remind();
    mBuilding = building;
    mAsked = S32(list.size());
    mLate = 0;
    const auto all = sizes();
    for (const auto& [rig, colour] : list)
    {
        LLViewerObject* source = nullptr;
        for (S32 j = 0; j < S32(now().colours.size()) && !source; ++j) source = mesh(rig, j);
        LLVector3 middle, half;
        if (!source || !bounds(source, middle, half)) { ++mLate; continue; }
        Job job;
        job.source = source->getID();
        job.target = place(rig, colour, all) - (middle - source->getPositionEdit());
        job.done = [this, id = now().id, rig = rig, colour = colour](LLViewerObject* made)
        {
            if (!any() || now().id != id || rig >= S32(now().mesh.size()) || colour >= S32(now().mesh[rig].size())) return;
            mine().mesh[rig][colour] = made->getID();
            mine().called[rig][colour].clear();
            dress(rig, colour);
            touch();
        };
        mJobs.push_back(std::move(job));
    }
}

void LLRPCreatorRack::jobs()
{
    if (mJobs.empty()) return;
    const F64 now = LLTimer::getElapsedSeconds();
    if (now < mNextScan) return;
    mNextScan = now + .22;
    // Recognise the copies that arrived: yours, new, and standing where one was asked for.
    const auto fresh = strangers();
    for (auto it = mJobs.begin(); it != mJobs.end();)
    {
        if (!it->asked) { ++it; continue; }
        LLViewerObject* made = nullptr;
        F32 least = .12f;
        for (auto* object : fresh)
            if (const F32 off = (object->getPositionEdit() - it->target).length(); off < least && !mKnown.count(object->getID())) { least = off; made = object; }
        auto* source = gObjectList.findObject(it->source);
        // A linked copy is ready once all its pieces are here.
        if (made && usable(source) && parts(made).size() < parts(source).size() && now < it->until) made = nullptr;
        if (made)
        {
            mKnown.insert(made->getID());
            const auto done = std::move(it->done);
            it = mJobs.erase(it);
            if (done) done(made);
            continue;
        }
        if (now > it->until) { ++mLate; it = mJobs.erase(it); continue; }
        ++it;
    }
    S32 asked = 0;
    for (auto& job : mJobs)
    {
        if (job.asked) continue;
        auto* source = gObjectList.findObject(job.source);
        job.asked = true;
        job.until = now + (usable(source) ? kPatience : 0.);
        if (!usable(source)) continue;
        Borrow borrow({source});
        LLSelectMgr::instance().selectDuplicate(job.target - source->getPositionEdit(), false);
        if (++asked >= 2) break;
    }
    if (mJobs.empty() && mStage == Stage::Idle) settle();
}

// Everything is here: straighten the originals into the first column, texture and name.
void LLRPCreatorRack::settle()
{
    if (!any()) return;
    const bool building = mBuilding;
    const S32 made = mAsked - mLate, late = mLate;
    mBuilding = false;
    if (building || mAsked == 0)
    {
        for (S32 i = 0; i < S32(now().rigs.size()); ++i) dress(i, 0);
        arrange(true);
    }
    callMeshes(!building);
    mAsked = mLate = 0;
    touch();
    // It says what it really did: without names on your parts and files nothing can be textured yet.
    const S32 bare = S32(empty().size()), all = S32(now().parts.size() * now().colours.size());
    const std::string trouble = late ? count(late, "copy", "copies") + " did not arrive. You can make " + (late == 1 ? "it" : "them") + " again." : "";
    std::string text;
    if (building && made)
        text = "Made " + count(made, "copy", "copies") + (!bare ? ", textured and named." : bare < all ? " and textured what has a file." : ". Now put a texture on each part.");
    else if (made) text = "Made " + std::to_string(made) + ".";
    else if (!late) text = "Ready. Pick a square, then a texture.";
    RPCreatorMode::notify(text + (text.empty() || trouble.empty() ? "" : " ") + trouble);
}

void LLRPCreatorRack::make(std::vector<Cell> list)
{
    if (!any()) return;
    list.erase(std::remove_if(list.begin(), list.end(), [&](const Cell& cell)
        { return cell.first < 0 || cell.second < 0 || cell.first >= S32(now().rigs.size()) || cell.second >= S32(now().colours.size()); }), list.end());
    if (list.empty() || !allowed()) return;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    F32 land = 0.f;
    for (const auto& [rig, colour] : list)
    {
        LLViewerObject* source = nullptr;
        for (S32 j = 0; j < S32(now().colours.size()) && !source; ++j) source = mesh(rig, j);
        if (!source) { RPCreatorMode::notify("There is no " + now().rigs[rig] + " here to copy. Rez one and use + Rig."); return; }
        if (!source->permCopy()) { RPCreatorMode::notify("You can't copy " + now().rigs[rig] + "."); return; }
        land += source->getLinksetCost();
    }
    if (!roomFor(llceil(land))) return;
    for (const auto& cell : list) { mine().mesh[cell.first][cell.second].setNull(); mine().out.erase(cell); }
    copy(list, false);
}

void LLRPCreatorRack::addColour(const std::string& typed)
{
    if (!any() || !now().built || !allowed()) return;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    if (now().colours.size() >= kMostColours) { RPCreatorMode::notify("A rack holds 12 colours."); return; }
    std::string name(typed);
    const auto used = [this](const std::string& colour)
    {
        return std::any_of(now().colours.begin(), now().colours.end(), [&](const std::string& other) { return slug(other) == slug(colour); });
    };
    if (name.empty())
    {
        std::vector<Policy::File> files;
        for (const auto& one : index().files) if (LLRPCreatorLibrary::instance().pictures()[one.index].copy) files.push_back(one.file);
        for (const auto& colour : Policy::colours(files)) if (!used(colour)) { name = spoken(colour); break; }
        // Nothing new among its pictures: an empty column, which takes its name from what you put on it.
        for (size_t n = now().colours.size() + 1; name.empty(); ++n) if (const std::string next = "Colour " + std::to_string(n); !used(next)) name = next;
    }
    if (used(name)) { RPCreatorMode::notify(inQuotes(name) + " is already on the rack."); return; }
    arrange(true); // so the new column has its own place, however the others were put down
    mine().colours.push_back(Policy::fit(name, 24));
    std::vector<Cell> list;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
    {
        mine().mesh[i].emplace_back();
        mine().called[i].emplace_back();
        list.emplace_back(i, S32(now().colours.size()) - 1);
    }
    touch();
    // Undo takes the column away again, with its copies in your trash.
    remember("adding " + now().colours.back(), [this, id = now().id, colour = now().colours.back()]()
    {
        if (!any() || now().id != id) return;
        auto& rack = mine();
        const S32 last = S32(rack.colours.size()) - 1;
        if (last < 1 || rack.colours[last] != colour) return;
        std::vector<LLViewerObject*> copies;
        for (S32 i = 0; i < S32(rack.rigs.size()); ++i)
        {
            if (auto* object = mesh(i, last)) copies.push_back(object);
            rack.mesh[i].resize(last);
            rack.called[i].resize(last);
            rack.out.erase({i, last});
            rack.typed.erase("m" + std::to_string(i) + "," + std::to_string(last));
        }
        rack.colours.pop_back();
        if (copies.empty()) return;
        Borrow borrow(copies);
        LLSelectMgr::instance().selectDelete();
    });
    make(list);
}

bool LLRPCreatorRack::addRig()
{
    if (!any() || !allowed()) return false;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return false; }
    auto list = pickedRoots();
    list.erase(std::remove_if(list.begin(), list.end(), [this](LLViewerObject* object)
        { S32 a, b, c; return locate(object, 0, a, b, c) || !object->permModify(); }), list.end());
    if (!room()) { RPCreatorMode::notify("This rack is full. It holds 20 rigs."); return false; }
    if (list.size() != 1) { RPCreatorMode::notify("Rez the new rig, click it in the world, then press + Rig."); return false; }
    auto* root = list.front();
    auto* node = LLSelectMgr::instance().getSelection()->findNode(root);
    const S32 rig = S32(now().rigs.size());
    const std::string name = row(root, node && node->mValid ? node->mName : std::string());
    finishRows(rig);
    if (now().built) RPCreatorMode::notify("Added " + name + ". It takes every texture from the rack.");
    return true;
}

// A new row that starts with this mesh.
std::string LLRPCreatorRack::row(LLViewerObject* root, const std::string& called)
{
    auto& outfit = mine();
    std::string name = Policy::knownRig(Policy::split(called));
    if (name.empty())
    {
        Policy::File made;
        auto rest = Policy::ownWords(called, known(), true, made);
        rest.erase(std::remove_if(rest.begin(), rest.end(), [&](const std::string& word) { return known().shades.count(word) > 0; }), rest.end());
        name = Policy::titles(rest);
    }
    if (name.empty() || name.size() > 24) name = "Rig " + std::to_string(outfit.rigs.size() + 1);
    const std::string base = name;
    for (S32 n = 2; std::find(outfit.rigs.begin(), outfit.rigs.end(), name) != outfit.rigs.end(); ++n) name = base + " " + std::to_string(n);
    // The rack grows towards you, so nothing that stands has to move.
    if (!outfit.air) outfit.origin -= awayOf(outfit.facing) * (sizes().deep + outfit.gapY);
    outfit.rigs.push_back(name);
    std::vector<LLUUID> row(outfit.colours.size());
    row[0] = root->getID();
    outfit.mesh.push_back(std::move(row));
    std::vector<std::string> names(outfit.colours.size());
    names[0] = called;
    outfit.called.push_back(std::move(names));
    outfit.clean = false;
    touch();
    stale();
    return name;
}

// New rows stand in line, wear what their column wears, and get their copies.
void LLRPCreatorRack::finishRows(S32 from)
{
    if (!now().built) return;
    arrange(true);
    std::vector<Cell> rest;
    for (S32 i = from; i < S32(now().rigs.size()); ++i)
    {
        dress(i, 0);
        for (S32 j = 1; j < S32(now().colours.size()); ++j) rest.emplace_back(i, j);
    }
    if (rest.empty()) callMeshes(false);
    else make(rest);
}

// ---------------------------------------------------------------- straight from your uploads

bool LLRPCreatorRack::bring(const std::vector<Guest>& list, bool join, const std::vector<LLUUID>& pictures, std::function<void(const std::vector<LLUUID>&)> late)
{
    if (list.empty() || !allowed()) return false;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return false; }
    if (const std::string why = AeloRez::refusal(); !why.empty()) { RPCreatorMode::notify(why); return false; }
    join = join && any();
    if (S32(list.size()) > (join ? room() : kMostRigs)) { RPCreatorMode::notify("A rack holds 20 rigs. Take a few at a time."); return false; }
    if (!join && mOutfits.size() >= kMostOutfits) { RPCreatorMode::notify("The list holds 40 outfits. Remove one you have finished first."); return false; }
    if (!roomFor(S32(list.size()))) return false;
    auto* region = gAgent.getRegion();
    const S32 facing = quarter();
    const LLVector3 right = rightOf(facing), away = awayOf(facing), me = region->getPosRegionFromAgent(gAgent.getPositionAgent());
    const auto wide = [&](const Guest& guest) { return llclamp(guest.size.mV[facing & 1 ? VY : VX], .3f, 12.f); };
    const auto deep = [&](const Guest& guest) { return llclamp(guest.size.mV[facing & 1 ? VX : VY], .3f, 12.f); };
    // Side by side where you can see them all. A long line goes on behind itself.
    constexpr F32 gap = .35f, most = 6.f;
    std::vector<Coming> coming;
    LLVector3 low(1e6f, 1e6f, 0.f), high(-1e6f, -1e6f, 0.f);
    F32 back = 2.4f;
    for (size_t from = 0; from < list.size();)
    {
        size_t to = from;
        F32 span = -gap, thick = 0.f;
        while (to < list.size() && (to == from || span + gap + wide(list[to]) <= most)) { span += gap + wide(list[to]); thick = llmax(thick, deep(list[to])); ++to; }
        F32 side = span * -.5f;
        for (; from < to; ++from)
        {
            Coming one;
            one.guest = list[from];
            one.spot = me + right * (side + wide(list[from]) * .5f) + away * (back + thick * .5f);
            side += wide(list[from]) + gap;
            for (S32 axis = 0; axis < 2; ++axis)
            {
                low.mV[axis] = llmin(low.mV[axis], one.spot.mV[axis]);
                high.mV[axis] = llmax(high.mV[axis], one.spot.mV[axis]);
            }
            coming.push_back(std::move(one));
        }
        back += thick + gap;
    }
    // Keep all of them inside the region.
    LLVector3 by;
    const F32 edge = region->getWidth() - 1.5f;
    for (S32 axis = 0; axis < 2; ++axis)
        if (low.mV[axis] < 1.5f) by.mV[axis] = 1.5f - low.mV[axis]; else if (high.mV[axis] > edge) by.mV[axis] = edge - high.mV[axis];
    for (auto& one : coming)
    {
        one.spot += by;
        one.spot.mV[VZ] = AeloRez::floorUnder(one.spot);
    }
    remind();
    mComing = std::move(coming);
    mComingTo = region->getRegionID();
    mLateGuests = std::move(late);
    mGuestPictures = pictures;
    mJoin = join;
    mSeated = 0.;
    mNextScan = 0.;
    RPCreatorMode::notify("Putting down " + count(S32(list.size()), "mesh", "meshes") + "\xE2\x80\xA6");
    return true;
}

void LLRPCreatorRack::guests()
{
    if (mComing.empty()) return;
    const F64 now = LLTimer::getElapsedSeconds();
    if (now < mNextScan) return;
    mNextScan = now + .22;
    const bool moved = !gAgent.getRegion() || gAgent.getRegion()->getRegionID() != mComingTo;
    if (mSeated > 0.) { seat(now); return; }
    // Each new mesh of yours belongs to the spot it landed nearest to.
    for (auto* object : strangers())
    {
        if (!object->isMesh()) continue;
        Coming* best = nullptr;
        F32 least = 2.5f;
        for (auto& one : mComing)
        {
            if (!one.asked || one.id.notNull()) continue;
            const LLVector3 off = object->getPositionRegion() - one.spot;
            if (const F32 flat = std::hypot(off.mV[VX], off.mV[VY]); flat < least && std::abs(off.mV[VZ]) < 15.f) { least = flat; best = &one; }
        }
        if (!best) continue;
        best->id = object->getID();
        best->here = now;
        mKnown.insert(object->getID());
    }
    bool waiting = false;
    for (const auto& one : mComing)
    {
        if (one.id.isNull()) { waiting |= !moved && (!one.asked || now < one.until); continue; }
        auto* root = gObjectList.findObject(one.id);
        // Its linked pieces follow a moment later.
        if (usable(root)) waiting |= now - one.here < .4 || (S32(parts(root).size()) < one.guest.pieces && now - one.here < 5.);
    }
    if (!waiting) { seat(now); return; }
    S32 asked = 0;
    for (auto& one : mComing)
    {
        if (one.asked) continue;
        const auto* item = gInventory.getItem(one.guest.item);
        if (!item || !item->isFinished())
        {
            // It was paid for a moment ago and may still be on its way to your inventory.
            if (one.until == 0.) one.until = now + 10.;
            if (now < one.until) continue;
        }
        one.asked = true;
        one.until = item && AeloRez::rez(*item, one.spot) ? now + kPatience : now;
        if (++asked >= 2) break;
    }
}

// They are here. First each one stands straight on the floor and is picked, so the region
// tells us about it. Then they become an outfit.
void LLRPCreatorRack::seat(F64 time)
{
    std::vector<LLViewerObject*> list, moved;
    std::map<LLUUID, std::string> names;
    std::vector<LLUUID> late;
    for (const auto& one : mComing)
    {
        auto* root = gObjectList.findObject(one.id);
        if (!usable(root)) { late.push_back(one.guest.item); continue; }
        list.push_back(root);
        names[root->getID()] = one.guest.name;
        LLVector3 middle, half, spot(one.spot);
        if (mSeated > 0. || !root->permMove() || !bounds(root, middle, half)) continue;
        spot.mV[VZ] += half.mV[VZ] + .005f;
        if ((spot - middle).length() < .02f) continue;
        root->setPositionEdit(root->getPositionEdit() + spot - middle);
        LLManip::rebuild(root);
        moved.push_back(root);
    }
    auto& select = LLSelectMgr::instance();
    if (!list.empty() && mSeated == 0.)
    {
        sendPlaces(moved, false);
        select.deselectAll();
        for (auto* root : list) select.selectObjectAndFamily(root, true);
        mSeated = time;
        return;
    }
    auto selection = select.getSelection();
    const bool known = std::all_of(list.begin(), list.end(), [&](LLViewerObject* root)
    {
        const auto* node = selection->findNode(root);
        return !node || node->mValid; // you picked something else meanwhile; its name is known anyway
    });
    if (!known && time - mSeated < 6.) return;
    const S32 asked = S32(mComing.size());
    const auto tell = std::move(mLateGuests);
    mComing.clear();
    mLateGuests = nullptr;
    mSeated = 0.;
    if (tell) tell(late);
    if (!list.empty())
    {
        Borrow borrow(list);
        if (!mJoin)
        {
            std::vector<LLUUID> order;
            for (auto* root : list) order.push_back(root->getID());
            mStarted = begin(names, order, mGuestPictures);
        }
        else if (any())
        {
            const S32 from = S32(this->now().rigs.size());
            std::string added;
            keep(mGuestPictures, this->now().id);
            for (auto* root : list) added = row(root, names[root->getID()]);
            RPCreatorMode::notify("Added " + (list.size() == 1 ? added : count(S32(list.size()), "rig", "rigs")) + (this->now().built ? ". They take every texture from the rack." : "."));
            finishRows(from);
            mStarted = true;
        }
    }
    if (!late.empty())
        RPCreatorMode::notify(S32(late.size()) == asked ? "They didn't arrive. They are in your inventory, so you can try again."
            : std::to_string(late.size()) + " of " + std::to_string(asked) + " didn't arrive. They are in your inventory.");
}

std::string LLRPCreatorRack::progress() const
{
    if (posing) return LLRPCreatorPhotos::instance().progress();
    if (!mComing.empty())
        return "Putting your meshes down, " + std::to_string(std::count_if(mComing.begin(), mComing.end(), [](const Coming& one) { return one.id.notNull(); }))
            + " of " + std::to_string(mComing.size());
    if (!mJobs.empty() && mStage == Stage::Idle)
        return "Making copies, " + std::to_string(llmax(0, mAsked - S32(mJobs.size()))) + " of " + std::to_string(mAsked);
    switch (mStage)
    {
    case Stage::Folders: return "Making folders\xE2\x80\xA6";
    case Stage::Taking: return "Taking copies\xE2\x80\xA6";
    case Stage::Boxes: return "Setting out the boxes\xE2\x80\xA6";
    case Stage::Filling: return "Filling the boxes\xE2\x80\xA6";
    default: return mTasks.empty() ? std::string() : "Renaming, " + std::to_string(mTasks.size()) + " left";
    }
}

S32 LLRPCreatorRack::land() const
{
    F32 total = 0.f;
    if (any())
        for (S32 i = 0; i < S32(now().rigs.size()); ++i)
            for (S32 j = 0; j < S32(now().colours.size()); ++j) if (auto* object = mesh(i, j)) total += object->getLinksetCost();
    return llceil(total);
}

// ---------------------------------------------------------------- textures

LLUUID LLRPCreatorRack::worn(LLViewerObject* piece, S32 face, bool& material) const
{
    const LLUUID made = piece->getRenderMaterialID(U8(face));
    material = made.notNull();
    for (const auto& [id, was] : mPeek) if (was.first == face && id == piece->getID()) return was.second;
    const auto* entry = piece->getTE(U8(face));
    return material ? made : entry ? entry->getID() : LLUUID::null;
}

void LLRPCreatorRack::see(Look& out, const LLColor4& tint, const LLUUID& asset, bool material, bool counts)
{
    const bool nothing = !material && blank(asset) && tint == LLColor4::white;
    out.bare |= nothing && counts;
    if (!out.there || (out.empty && !nothing))
    {
        // One with nothing on says nothing about what this square looks like on the rest.
        out.mixed = out.there;
        out.there = true;
        out.asset = asset;
        out.material = material;
        out.tint = tint;
        out.empty = nothing;
        return;
    }
    if (asset == out.asset || (blank(asset) && blank(out.asset))) return;
    out.mixed = true;
    if (nothing || out.other.notNull()) return;
    out.other = asset;
    out.otherMaterial = material;
}

LLRPCreatorRack::Look LLRPCreatorRack::look(S32 rig, S32 part, S32 colour) const
{
    Look out;
    if (!any()) return out;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
    {
        if (rig >= 0 && rig != i) continue;
        const auto face = faceOf(i, part, colour);
        const auto* entry = face.part.isNull() ? nullptr : face.part->getTE(U8(face.face));
        if (!entry) continue;
        bool material = false;
        const LLUUID asset = worn(face.part.get(), face.face, material);
        see(out, entry->getColor(), asset, material);
    }
    return out;
}

const std::vector<LLRPCreatorRack::Look>& LLRPCreatorRack::sheet(const Rigs& rigs) const
{
    const F64 time = LLTimer::getElapsedSeconds();
    const size_t across = any() ? now().colours.size() : 0, down = any() ? now().parts.size() : 0;
    auto& own = mSheets[rigs.empty() ? 0 : 1];
    if (own.at > 0. && own.rigs == rigs && own.looks.size() == across * down && time - own.at < .3) return own.looks;
    own.rigs = rigs;
    own.at = time;
    own.looks.assign(across * down, Look());
    own.bare.clear();
    for (S32 i = 0; any() && i < S32(now().rigs.size()); ++i)
    {
        if (!rigs.empty() && !rigs.count(i)) continue;
        for (size_t j = 0; j < across; ++j)
        {
            const bool counts = !left(i, S32(j));
            size_t p = 0;
            for (auto* piece : matched(i, S32(j)))
                for (S32 face = 0; face < piece->getNumTEs() && p < down; ++face, ++p)
                {
                    const auto* entry = piece->getTE(U8(face));
                    if (!entry) continue;
                    bool material = false;
                    const LLUUID asset = worn(piece, face, material);
                    see(own.looks[p * across + j], entry->getColor(), asset, material, counts);
                    if (counts && !material && blank(asset) && entry->getColor() == LLColor4::white) own.bare.emplace(i, S32(j));
                }
        }
    }
    return own.looks;
}

const std::set<LLRPCreatorRack::Cell>& LLRPCreatorRack::bare() const
{
    sheet({});
    return mSheets[0].bare;
}

std::string LLRPCreatorRack::who(const Rigs& rigs) const
{
    const auto& names = now().rigs;
    if (rigs.empty() || rigs.size() >= names.size())
        return names.size() == 1 ? names.front() : names.size() == 2 ? std::string("both rigs") : "all " + std::to_string(names.size()) + " rigs";
    if (rigs.size() > 2) return std::to_string(rigs.size()) + " rigs";
    std::string out;
    for (const S32 rig : rigs) if (rig >= 0 && rig < S32(names.size())) out += (out.empty() ? "" : " and ") + names[rig];
    return out;
}

LLUUID LLRPCreatorRack::sample(const std::string& colour) const
{
    if (!any()) return LLUUID::null;
    const auto& list = index();
    if (mSampled != list.stamp) { mSamples.clear(); mSampled = list.stamp; }
    if (const auto found = mSamples.find(colour); found != mSamples.end()) return found->second;
    auto& out = mSamples[colour];
    const std::string end = "|" + slug(colour);
    for (const auto& [key, item] : list.colour)
        if (key.size() >= end.size() && key.compare(key.size() - end.size(), end.size(), end) == 0)
            if (const auto* picture = LLRPCreatorLibrary::instance().byItem(item); picture && !picture->material) { out = picture->asset; break; }
    return out;
}

LLUUID LLRPCreatorRack::swatch(S32 colour) const
{
    if (!any() || colour < 0 || colour >= S32(now().colours.size())) return LLUUID::null;
    if (now().built)
    {
        const auto& list = sheet({});
        for (size_t at = size_t(colour); at < list.size(); at += now().colours.size())
            if (const auto& look = list[at]; look.there && !look.empty && !look.material) return look.asset;
    }
    return sample(now().colours[colour]);
}

// Every face on this rack that wears a picture.
std::vector<LLRPCreatorRack::Face> LLRPCreatorRack::wearers(const LLUUID& asset, bool one) const
{
    std::vector<Face> out;
    if (!any() || asset.isNull()) return out;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        for (S32 j = 0; j < S32(now().colours.size()); ++j)
            for (auto* piece : parts(mesh(i, j)))
                for (S32 face = 0; face < piece->getNumTEs(); ++face)
                {
                    const auto* entry = piece->getTE(U8(face));
                    if (!entry || entry->getID() != asset || piece->getRenderMaterialID(U8(face)).notNull()) continue;
                    out.push_back({piece, face, i});
                    if (one) return out;
                }
    return out;
}

bool LLRPCreatorRack::wears(const LLUUID& asset) const { return !wearers(asset, true).empty(); }

S32 LLRPCreatorRack::swap(const LLUUID& asset, const LLUUID& item)
{
    if (!any() || busy() || !allowed(false) || !gInventory.getItem(item)) return 0;
    unpeek();
    auto list = wearers(asset, false);
    list.erase(std::remove_if(list.begin(), list.end(), [](const Face& face) { return !face.part->permModify(); }), list.end());
    // The new one takes the old one's place in the outfit too.
    std::vector<LLUUID> places{item};
    for (const auto& one : index().files)
        if (const auto& old = LLRPCreatorLibrary::instance().pictures()[one.index]; old.asset == asset && old.item != item) places.push_back(old.item);
    const auto replace = [this, &places]()
    {
        for (size_t k = 1; k < places.size(); ++k) { mine().own.erase(places[k]); mine().gone.insert(places[k]); }
        keep({places.front()}, now().id);
    };
    if (list.empty()) { if (places.size() > 1) replace(); return 0; }
    std::vector<Before> before;
    for (const auto& face : list) before.push_back(read(face));
    remember("swapping the picture", [this, before, was = kept(places), id = now().id]()
    {
        for (const auto& look : before) restore(look);
        if (any() && now().id == id) keepAgain(was);
    });
    for (const auto& face : list) apply(face, item);
    if (byTexture()) mine().clean = false;
    replace();
    return S32(list.size());
}

LLRPCreatorRack::Cells LLRPCreatorRack::empty() const
{
    Cells out;
    if (!any() || !now().built) return out;
    const S32 across = S32(now().colours.size());
    const auto& list = sheet({});
    for (S32 k = 0; k < S32(list.size()); ++k) if (list[k].there && list[k].bare) out.emplace(k / across, k % across);
    return out;
}

LLRPCreatorRack::Before LLRPCreatorRack::read(const Face& face)
{
    Before out;
    out.part = face.part->getID();
    out.face = face.face;
    out.material = face.part->getRenderMaterialID(U8(face.face));
    if (const auto* entry = face.part->getTE(U8(face.face)))
    {
        out.texture = entry->getID();
        out.tint = entry->getColor();
        entry->getScale(&out.s, &out.t);
        out.shiny = entry->getShiny();
        if (const LLMaterialPtr params = entry->getMaterialParams(); params.notNull()) out.params = params->asLLSD();
    }
    return out;
}

void LLRPCreatorRack::restore(const Before& before)
{
    auto* part = gObjectList.findObject(before.part);
    if (!usable(part) || before.face >= part->getNumTEs() || !part->permModify()) return;
    const U8 face = U8(before.face);
    if (part->getRenderMaterialID(face) != before.material) part->setRenderMaterialID(before.face, before.material);
    part->setTEImage(face, LLViewerTextureManager::getFetchedTexture(before.texture));
    part->setTEColor(face, before.tint);
    part->setTEScale(face, before.s, before.t);
    part->setTEShiny(face, before.shiny);
    const auto* entry = part->getTE(face);
    const bool has = entry && entry->getMaterialParams().notNull();
    if (before.params.isDefined())
    {
        LLMaterialPtr made = new LLMaterial(before.params);
        part->setTEMaterialParams(face, made);
        part->setTENormalMap(face, made->getNormalID());
        part->setTESpecularMap(face, made->getSpecularID());
        LLMaterialMgr::getInstance()->put(part->getID(), face, *made);
    }
    else if (has)
    {
        part->setTEMaterialParams(face, nullptr);
        LLMaterialMgr::getInstance()->remove(part->getID(), face);
    }
    part->sendTEUpdate();
}

void LLRPCreatorRack::rememberFaces(const std::string& what, const std::vector<Face>& list)
{
    std::vector<Before> before;
    for (const auto& face : list) before.push_back(read(face));
    remember(what, [before]() { for (const auto& look : before) restore(look); });
}

void LLRPCreatorRack::apply(const Face& face, const LLUUID& id)
{
    auto* item = gInventory.getItem(id);
    if (!item || face.part.isNull()) return;
    stale();
    auto* part = face.part.get();
    if (const auto role = any() ? reading(id).role : Policy::Role::Colour; role == Policy::Role::Bumps || role == Policy::Role::Shine)
    {
        coat(face, role == Policy::Role::Bumps ? id : LLUUID::null, role == Policy::Role::Shine ? id : LLUUID::null);
        return;
    }
    if (item->getType() == LLAssetType::AT_MATERIAL)
        LLToolDragAndDrop::dropMaterialOneFace(part, face.face, item, LLToolDragAndDrop::SOURCE_AGENT, LLUUID::null);
    else
        LLToolDragAndDrop::dropTextureOneFace(part, face.face, item, LLToolDragAndDrop::SOURCE_AGENT, LLUUID::null,
            part->getRenderMaterialID(U8(face.face)).notNull(), 0);
    companions(face, id);
}

// nova_top_black brings nova_top_black_normal and nova_top_black_spec along. This rig's own go before the ones
// for every rig, and a nova_top_normal without a colour fits them all.
void LLRPCreatorRack::companions(const Face& face, const LLUUID& id)
{
    const auto* picture = LLRPCreatorLibrary::instance().byItem(id);
    if (!picture || picture->material || !any()) return;
    const auto file = reading(id);
    if (!file.mine || file.role != Policy::Role::Colour) return;
    const auto& list = index();
    const auto find = [&](const std::map<std::string, LLUUID>& maps)
    {
        for (const S32 rig : {S32(file.rig), face.rig, -1})
            for (const auto& colour : {file.colour, std::string()})
                if (const auto at = maps.find(keyOf(rig, file.part, colour)); at != maps.end()) return at->second;
        return LLUUID::null;
    };
    coat(face, find(list.bumps), find(list.shine));
}

void LLRPCreatorRack::coat(const Face& face, const LLUUID& bumps, const LLUUID& shine)
{
    if (bumps.isNull() && shine.isNull()) return;
    auto* part = face.part.get();
    const U8 number = U8(face.face);
    const auto* entry = part->getTE(number);
    const LLMaterialPtr old = entry ? entry->getMaterialParams() : LLMaterialPtr();
    LLMaterialPtr made;
    if (old.notNull()) made = new LLMaterial(old->asLLSD());
    else
    {
        made = new LLMaterial();
        auto* image = part->getTEImage(number);
        made->setDiffuseAlphaMode(image && image->getComponents() == 4 ? LLMaterial::DIFFUSE_ALPHA_MODE_BLEND : LLMaterial::DIFFUSE_ALPHA_MODE_NONE);
    }
    const auto add = [&](const LLUUID& found, bool normal)
    {
        auto* item = found.isNull() ? nullptr : gInventory.getItem(found);
        if (!item || !LLToolDragAndDrop::handleDropMaterialProtections(part, item, LLToolDragAndDrop::SOURCE_AGENT, LLUUID::null)) return;
        if (normal) made->setNormalID(item->getAssetUUID()); else made->setSpecularID(item->getAssetUUID());
    };
    add(bumps, true);
    add(shine, false);
    part->setTEMaterialParams(number, made);
    part->setTENormalMap(number, made->getNormalID());
    part->setTESpecularMap(number, made->getSpecularID());
    LLMaterialMgr::getInstance()->put(part->getID(), number, *made);
    part->sendTEUpdate();
}

// The file for a square: this rig's own first, then the one for every rig.
LLUUID LLRPCreatorRack::match(S32 rig, S32 part, S32 colour, bool plain, bool only) const
{
    if (!any()) return LLUUID::null;
    const auto& list = index().colour;
    const std::string shade = slug(now().colours[colour]);
    for (const auto& piece : {slug(now().parts[part]), std::string()})
    {
        if (piece.empty() && !plain) continue;
        if (const auto own = list.find(keyOf(rig, piece, shade)); own != list.end()) return own->second;
        if (const auto all = only ? list.end() : list.find(keyOf(-1, piece, shade)); all != list.end()) return all->second;
    }
    return LLUUID::null;
}

// Some files only say a colour: "nova_black". They go on parts that wear one like that already, or anywhere
// as long as nothing here says which part is which.
std::vector<bool> LLRPCreatorRack::plainParts() const
{
    const size_t across = now().colours.size(), down = now().parts.size();
    std::vector<bool> out(down, false);
    const auto& files = index();
    const bool open = !files.parted && std::none_of(now().named.begin(), now().named.end(), [](bool named) { return named; });
    const auto& list = sheet({});
    for (size_t p = 0; p < down && list.size() == across * down; ++p)
    {
        bool bare = true;
        for (size_t j = 0; j < across && !out[p]; ++j)
        {
            const auto& look = list[p * across + j];
            if (!look.there || look.empty) continue;
            bare = false;
            const auto* picture = LLRPCreatorLibrary::instance().byAsset(look.asset);
            const auto at = picture ? files.at.find(picture->item) : files.at.end();
            if (at == files.at.end()) continue;
            const auto& file = files.files[at->second].file;
            out[p] = file.part.empty() && !file.colour.empty();
        }
        if (bare && open) out[p] = true;
    }
    return out;
}

// A new copy takes its colour's files. A part that wore another colour and has
// no file here goes blank, so you can see it still needs you.
void LLRPCreatorRack::dress(S32 rig, S32 colour)
{
    const auto plain = plainParts();
    const auto& library = LLRPCreatorLibrary::instance();
    for (S32 p = 0; p < S32(now().parts.size()); ++p)
    {
        const auto face = faceOf(rig, p, colour);
        if (face.part.isNull() || !face.part->permModify()) continue;
        LLUUID item = match(rig, p, colour, plain[p]);
        // The rest of the column already knows what this part wears. What was made for another rig stays there.
        if (item.isNull() && !mBuilding)
            for (S32 i = 0; i < S32(now().rigs.size()) && item.isNull(); ++i)
            {
                if (i == rig) continue;
                const auto seen = look(i, p, colour);
                if (!seen.there || seen.empty) continue;
                if (const auto* picture = library.byAsset(seen.asset); picture && picture->copy)
                    if (const S32 own = meantFor(picture->item); own < 0 || own == rig) item = picture->item;
            }
        if (item.notNull()) { apply(face, item); continue; }
        const auto seen = look(rig, p, colour);
        const auto* picture = seen.empty ? nullptr : library.byAsset(seen.asset);
        if (!picture) continue;
        const auto file = reading(picture->item);
        if (file.colour.empty() || !known().colours.count(file.colour) || file.colour == slug(now().colours[colour])) continue;
        auto* part = face.part.get();
        if (seen.material) part->setRenderMaterialID(face.face, LLUUID::null);
        part->setTEImage(U8(face.face), LLViewerTextureManager::getFetchedTexture(IMG_WHITE));
        part->sendTEUpdate();
        stale();
    }
}

void LLRPCreatorRack::put(const LLUUID& id, const Cells& cells, const Rigs& wanted)
{
    unpeek();
    if (!any() || !allowed()) return;
    if (cells.empty()) { RPCreatorMode::notify("Pick a square first."); return; }
    const auto* picture = LLRPCreatorLibrary::instance().byItem(id);
    if (!picture) return;
    const std::string name = inQuotes(picture->name);
    const Rigs rigs = meant(id, wanted);
    const auto list = faces(cells, rigs);
    if (list.empty()) { RPCreatorMode::notify("Those meshes aren't here, or you can't change them."); return; }
    // A rig that has its own version of it gets that one, unless you picked the rigs yourself.
    std::vector<LLUUID> items;
    Rigs special;
    for (const auto& face : list)
    {
        items.push_back(wanted.empty() ? version(face.rig, id) : id);
        if (items.back() != id) special.insert(face.rig);
    }
    if (std::count(items.begin(), items.end(), id) > 1 && !picture->copy)
    { RPCreatorMode::notify("That one can't be copied, so it fits one mesh. Hold Shift and drop it on the mesh you want."); return; }
    std::vector<Before> before;
    for (const auto& face : list) before.push_back(read(face));
    const auto was = kept({id});
    for (size_t k = 0; k < list.size(); ++k) apply(list[k], items[k]);
    if (!owns(id)) keep({id}, now().id);
    if (std::all_of(cells.begin(), cells.end(), [&](const Cell& cell) { return cell.first == cells.begin()->first; })) learn(cells.begin()->first, id);
    // Columns without a name of their own get one from their texture.
    std::map<S32, std::pair<std::string, std::string>> called;
    for (const auto& cell : cells)
        if (const std::string old = nameColumn(cell.second); !old.empty()) called[cell.second] = {old, now().colours[cell.second]};
    if (byTexture()) mine().clean = false;
    remember("putting on " + name, [this, before, was, called, outfit = now().id]()
    {
        for (const auto& look : before) restore(look);
        if (!any() || now().id != outfit) return;
        keepAgain(was);
        for (const auto& [colour, names] : called)
            if (colour < S32(now().colours.size()) && now().colours[colour] == names.second) mine().colours[colour] = names.first;
    });
    touch();
    std::string text = name + " is on";
    if (now().rigs.size() < 2) text += ".";
    else if (rigs.size() == 1) text += " " + who(rigs) + (wanted.empty() ? ", the rig it is made for." : " only.");
    else text += " " + who(rigs) + ".";
    if (!special.empty()) text += " " + who(special) + (special.size() == 1 ? " wears its own version." : " wear their own versions.");
    RPCreatorMode::notify(text);
}

void LLRPCreatorRack::peek(const LLUUID& id, const Cells& cells, const Rigs& wanted)
{
    if (mPeekItem == id && mPeekCells == cells && mPeekRigs == wanted) return;
    unpeek();
    const auto& library = LLRPCreatorLibrary::instance();
    const auto* picture = library.byItem(id);
    if (!any() || !picture || picture->material || cells.empty() || !allowed(false)) return;
    if (const auto role = reading(id).role; role == Policy::Role::Bumps || role == Policy::Role::Shine) return;
    mPeekItem = id;
    mPeekCells = cells;
    mPeekRigs = wanted;
    // Only your own screen changes; nothing is sent until you click.
    for (const auto& face : faces(cells, meant(id, wanted)))
    {
        const auto* entry = face.part->getTE(U8(face.face));
        if (!entry || face.part->getRenderMaterialID(U8(face.face)).notNull()) continue;
        const auto* own = wanted.empty() ? library.byItem(version(face.rig, id)) : picture;
        mPeek.push_back({face.part->getID(), {face.face, entry->getID()}});
        LLPointer<LLViewerObject> part = face.part;
        part->setTETexture(U8(face.face), (own && !own->material ? own : picture)->asset);
    }
}

void LLRPCreatorRack::unpeek()
{
    mPeekItem.setNull();
    mPeekCells.clear();
    for (const auto& [id, was] : mPeek)
        if (auto* part = gObjectList.findObject(id); usable(part) && was.first < part->getNumTEs()) part->setTETexture(U8(was.first), was.second);
    mPeek.clear();
}

std::vector<LLRPCreatorRack::Fit> LLRPCreatorRack::fits(Cells* without) const
{
    std::vector<Fit> out;
    if (!any() || !now().built) return out;
    const auto plain = plainParts();
    const auto& files = index();
    const auto& library = LLRPCreatorLibrary::instance();
    const auto fileOf = [&](const LLUUID& item) { const auto at = files.at.find(item); return at == files.at.end() ? nullptr : &files.files[at->second].file; };
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        for (S32 j = 0; j < S32(now().colours.size()); ++j)
        {
            if (left(i, j)) continue;
            S32 p = 0;
            for (auto* piece : matched(i, j))
                for (S32 face = 0; face < piece->getNumTEs() && p < S32(now().parts.size()); ++face, ++p)
                {
                    const auto* entry = piece->getTE(U8(face));
                    if (!entry || !piece->permModify()) continue;
                    bool material = false;
                    const LLUUID asset = worn(piece, face, material);
                    if (!material && blank(asset) && entry->getColor() == LLColor4::white)
                    {
                        if (const LLUUID item = match(i, p, j, plain[p]); item.notNull()) out.push_back({i, p, j, item, false});
                        else if (without) without->emplace(p, j);
                        continue;
                    }
                    // It wears the one for every rig, while there is one made for this rig.
                    const LLUUID own = match(i, p, j, plain[p], true);
                    const auto* picture = own.isNull() ? nullptr : library.byAsset(asset);
                    const auto* common = picture && picture->item != own ? fileOf(picture->item) : nullptr;
                    const auto* made = common ? fileOf(own) : nullptr;
                    if (made && common->rig < 0 && common->body.empty() && common->part == made->part && common->colour == made->colour) out.push_back({i, p, j, own, true});
                }
        }
    return out;
}

S32 LLRPCreatorRack::fillable() const
{
    const F64 time = LLTimer::getElapsedSeconds();
    if (time - mFillableAt < .5 && mFillableFor == index().stamp) return mFillable;
    mFillableAt = time;
    mFillableFor = index().stamp;
    mBetter.clear();
    Cells cells;
    for (const auto& fit : fits(nullptr)) if (fit.better) mBetter.insert(fit.rig); else cells.emplace(fit.part, fit.colour);
    mFillable = S32(cells.size());
    return mFillable;
}

const LLRPCreatorRack::Rigs& LLRPCreatorRack::better() const
{
    fillable();
    return mBetter;
}

void LLRPCreatorRack::fill()
{
    if (!any() || !allowed()) return;
    unpeek();
    Cells without, filled;
    Rigs better;
    std::vector<Face> all;
    std::vector<LLUUID> items;
    for (const auto& fit : fits(&without))
        if (auto face = faceOf(fit.rig, fit.part, fit.colour); face.part.notNull())
        {
            all.push_back(std::move(face));
            items.push_back(fit.item);
            if (fit.better) better.insert(fit.rig); else filled.emplace(fit.part, fit.colour);
        }
    if (!all.empty()) rememberFaces("filling the squares", all);
    for (size_t k = 0; k < all.size(); ++k) apply(all[k], items[k]);
    if (byTexture()) mine().clean = false;
    mFillableAt = 0.;
    std::string names;
    S32 lacking = 0;
    for (const auto& [part, colour] : without) if (++lacking <= 2) names += (names.empty() ? "" : ", ") + now().parts[part] + " in " + now().colours[colour];
    if (lacking > 2) names += " and " + std::to_string(lacking - 2) + " more";
    const bool unnamed = std::any_of(now().named.begin(), now().named.end(), [](bool named) { return !named; });
    std::string text;
    if (!better.empty()) text = who(better) + (better.size() == 1 ? " wears its own textures now." : " wear their own textures now.");
    if (better.empty() || !filled.empty() || lacking)
    {
        if (!text.empty()) text += " ";
        text += "Filled " + std::to_string(filled.size()) + ".";
        if (lacking) text += filled.empty() && unnamed ? " Put one texture on each part first, so its files can be found." : " No file for " + names + ".";
    }
    text.front() = char(std::toupper(static_cast<unsigned char>(text.front())));
    touch();
    RPCreatorMode::notify(text);
}

LLColor4 LLRPCreatorRack::tint(const Cells& cells, const Rigs& rigs) const
{
    const auto list = faces(cells, rigs);
    const auto* entry = list.empty() ? nullptr : list.front().part->getTE(U8(list.front().face));
    return entry ? entry->getColor() : LLColor4::white;
}

void LLRPCreatorRack::setTint(const Cells& cells, const Rigs& rigs, const LLColor4& tint)
{
    if (!any() || !allowed()) return;
    const auto list = faces(cells, rigs);
    if (list.empty()) return;
    rememberFaces("the tint", list);
    S32 changed = 0;
    for (const auto& face : list)
    {
        auto* part = face.part.get();
        if (part->getRenderMaterialID(U8(face.face)).notNull()) continue;
        LLColor4 shade(tint);
        shade.mV[VALPHA] = part->getTE(U8(face.face))->getColor().mV[VALPHA];
        part->setTEColor(U8(face.face), shade);
        part->sendTEUpdate();
        ++changed;
    }
    if (!changed) RPCreatorMode::notify("These use materials, which carry their own colour. Open Materials in All tools.");
}

F32 LLRPCreatorRack::scale(const Cells& cells, const Rigs& rigs) const
{
    const auto list = faces(cells, rigs);
    const auto* entry = list.empty() ? nullptr : list.front().part->getTE(U8(list.front().face));
    if (!entry) return .5f;
    F32 s = 1.f, t = 1.f;
    entry->getScale(&s, &t);
    return llclamp((4.f - std::log2(llclamp(std::abs(s), .01f, 100.f))) / 8.f, 0.f, 1.f);
}

void LLRPCreatorRack::setScale(const Cells& cells, const Rigs& rigs, F32 value, bool first, bool done)
{
    if (!any() || !allowed(first)) return;
    const auto list = faces(cells, rigs);
    if (list.empty()) return;
    if (first || mRepeats.size() != list.size())
    {
        rememberFaces("the size", list);
        mRepeats.clear();
        for (const auto& face : list)
        {
            F32 s = 1.f, t = 1.f;
            face.part->getTE(U8(face.face))->getScale(&s, &t);
            mRepeats.emplace_back(s, t);
        }
    }
    const F32 start = llclamp((4.f - std::log2(llclamp(std::abs(mRepeats.front().mV[VX]), .01f, 100.f))) / 8.f, 0.f, 1.f);
    const F32 factor = std::exp2(-8.f * (value - start));
    for (size_t i = 0; i < list.size(); ++i)
    {
        auto* part = list[i].part.get();
        part->setTEScale(U8(list[i].face), llclamp(mRepeats[i].mV[VX] * factor, -100.f, 100.f), llclamp(mRepeats[i].mV[VY] * factor, -100.f, 100.f));
        if (done) part->sendTEUpdate();
    }
    if (done) mRepeats.clear();
}

F32 LLRPCreatorRack::gloss(const Cells& cells, const Rigs& rigs) const
{
    const auto list = faces(cells, rigs);
    const auto* entry = list.empty() ? nullptr : list.front().part->getTE(U8(list.front().face));
    if (!entry) return 0.f;
    const LLMaterialPtr params = entry->getMaterialParams();
    if (params.notNull() && params->getSpecularID().notNull()) return F32(params->getSpecularLightExponent()) / 255.f;
    return F32(entry->getShiny()) / 3.f;
}

void LLRPCreatorRack::setGloss(const Cells& cells, const Rigs& rigs, F32 value, bool first, bool done)
{
    if (!any() || !allowed(first)) return;
    const auto list = faces(cells, rigs);
    if (list.empty()) return;
    if (first) rememberFaces("the gloss", list);
    for (const auto& face : list)
    {
        auto* part = face.part.get();
        const U8 number = U8(face.face);
        const LLMaterialPtr params = part->getTE(number)->getMaterialParams();
        if (params.notNull() && params->getSpecularID().notNull())
        {
            LLMaterialPtr made = new LLMaterial(params->asLLSD());
            made->setSpecularLightExponent(U8(ll_round(value * 255.f)));
            part->setTEMaterialParams(number, made);
            if (done) LLMaterialMgr::getInstance()->put(part->getID(), number, *made);
        }
        // Without a shine map the viewer has four steps: none, low, medium and high.
        else part->setTEShiny(number, U8(ll_round(value * 3.f)));
        if (done) part->sendTEUpdate();
    }
}

// ---------------------------------------------------------------- names

std::vector<std::string> LLRPCreatorRack::words(What what)
{
    if (what == What::Textures) return {"Shop", "Outfit", "Rig", "Part", "Colour"};
    if (what == What::Folders) return {"Shop", "Outfit", "Colour"};
    return {"Shop", "Outfit", "Rig", "Colour", "Texture"};
}

bool LLRPCreatorRack::byTexture() const { return std::find(mNaming.use.begin(), mNaming.use.end(), "Texture") != mNaming.use.end(); }

std::vector<LLRPCreatorRack::Row> LLRPCreatorRack::rows(What what) const
{
    std::vector<Row> out;
    if (!any()) return out;
    const auto& outfit = now();
    const auto able = words(what);
    const auto& own = what == What::Meshes ? outfit.typed : mNaming.typed;
    const auto add = [&](const std::string& key, const std::string& was, const std::string& rig, const std::string& part,
                         const std::string& colour, const std::string& ending)
    {
        Row row;
        row.key = key;
        row.was = was;
        if (const auto typed = own.find(key); typed != own.end())
        {
            row.now = Policy::gridName(typed->second);
            LLInventoryObject::correctInventoryName(row.now);
            row.typed = true;
        }
        else
        {
            Policy::Words list;
            bool said = rig.empty();
            for (const auto& word : mNaming.use)
            {
                // Only for meshes is "the texture it wears" something else than "the column it stands in".
                if (std::find(able.begin(), able.end(), word == "Texture" ? std::string("Colour") : word) == able.end()) continue;
                said = said || word == "Rig";
                list.push_back(word == "Shop" ? mNaming.shop : word == "Outfit" ? outfit.name : word == "Rig" ? rig : word == "Part" ? part : colour);
            }
            // A texture made for one rig keeps saying so, or it would go on every rig the next time.
            if (what == What::Textures && !said) list.push_back(rig);
            list.push_back(ending);
            // What you read here is what it will be called: the grid keeps plain letters, and 63 of them.
            row.now = Policy::gridName(Policy::replaceAll(Policy::join(list, mNaming.between), mNaming.from, mNaming.to));
            LLInventoryObject::correctInventoryName(row.now);
            if (row.now.empty()) row.now = was;
        }
        out.push_back(std::move(row));
    };
    if (what == What::Meshes)
    {
        const bool wearing = byTexture();
        for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
            for (S32 j = 0; j < S32(outfit.colours.size()); ++j)
                if (mesh(i, j))
                {
                    std::string colour = wearing ? voted(i, j, false) : std::string();
                    if (colour.empty() && outfit.built) colour = wearing ? shade(j) : outfit.colours[j];
                    add("m" + std::to_string(i) + "," + std::to_string(j), outfit.called[i][j], outfit.rigs[i], "", colour, "");
                }
    }
    else if (what == What::Textures)
    {
        for (const auto& one : index().files)
        {
            const auto& picture = LLRPCreatorLibrary::instance().pictures()[one.index];
            const auto& file = one.file;
            if (!picture.change || out.size() >= 400) continue;
            // One whose name says neither keeps the words it has.
            const bool unsaid = file.doubt > 1 || (file.part.empty() && file.colour.empty());
            add(picture.item.asString(), picture.name, file.rig >= 0 ? outfit.rigs[file.rig] : file.body, file.doubt > 1 ? std::string() : spoken(file.part),
                unsaid ? Policy::ownName(picture.name, known()) : spoken(file.colour),
                file.role == Policy::Role::Bumps ? "Normal" : file.role == Policy::Role::Shine ? "Specular" : "");
        }
    }
    else
    {
        // Searching every folder each frame would be slow, so this is read when the inventory changes.
        static std::vector<LLRPCreatorLibrary::Folder> folders;
        static std::string stamp;
        const auto& library = LLRPCreatorLibrary::instance();
        if (const std::string key = std::to_string(library.edition()) + outfit.key; key != stamp) { stamp = key; folders = library.folders(outfit.key); }
        for (const auto& folder : folders)
        {
            const auto parts = Policy::split(folder.name);
            std::string colour;
            for (const auto& name : outfit.colours)
                if (const auto told = Policy::split(name); !told.empty() && told.size() > Policy::split(colour).size()
                    && std::search(parts.begin(), parts.end(), told.begin(), told.end()) != parts.end()) colour = name;
            add(folder.id.asString(), folder.name, "", "", colour, "");
        }
    }
    std::vector<std::string> names;
    std::vector<bool> typed;
    for (const auto& row : out) { names.push_back(row.now); typed.push_back(row.typed); }
    Policy::number(names, typed);
    for (size_t i = 0; i < out.size(); ++i) out[i].now = names[i];
    return out;
}

void LLRPCreatorRack::call(LLViewerObject* object, const std::string& name)
{
    if (!usable(object) || name.empty() || !object->permModify()) return;
    Borrow borrow({object});
    LLSelectMgr::instance().selectionSetObjectName(name);
}

void LLRPCreatorRack::typeName(const std::string& key, const std::string& name)
{
    if (!any() || key.empty()) return;
    auto& list = key.front() == 'm' ? mine().typed : mNaming.typed;
    if (name.empty()) list.erase(key); else list[key] = name;
    if (key.front() == 'm') mine().clean = false;
    touch();
}

void LLRPCreatorRack::callLater(S32 rig, S32 colour, const LLUUID& id, const std::string& name)
{
    task([this, outfit = now().id, rig, colour, id, name]()
    {
        auto* object = gObjectList.findObject(id);
        if (!usable(object)) return;
        call(object, name);
        // Only from here on is this what the region calls it.
        if (!any() || now().id != outfit || rig >= S32(now().called.size()) || colour >= S32(now().called[rig].size()) || now().mesh[rig][colour] != id) return;
        mine().called[rig][colour] = name;
        touch();
    });
}

void LLRPCreatorRack::callMeshes(bool onlyNew)
{
    if (!any()) return;
    auto& outfit = mine();
    const auto list = rows(What::Meshes);
    size_t index = 0;
    for (S32 i = 0; i < S32(outfit.rigs.size()); ++i)
        for (S32 j = 0; j < S32(outfit.colours.size()); ++j)
        {
            auto* object = mesh(i, j);
            if (!object || index >= list.size()) continue;
            const auto& row = list[index++];
            if (row.now == outfit.called[i][j] || (onlyNew && !outfit.called[i][j].empty())) continue;
            callLater(i, j, object->getID(), row.now);
        }
    outfit.clean = true;
    touch();
}

void LLRPCreatorRack::rename(What what)
{
    if (!any()) return;
    if (busy()) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    const auto list = rows(what);
    std::vector<std::pair<LLUUID, std::string>> back;
    S32 changed = 0;
    if (what == What::Meshes)
    {
        if (!allowed()) return;
        struct Was { S32 rig, colour; LLUUID id; std::string name; };
        std::vector<Was> before;
        size_t index = 0;
        for (S32 i = 0; i < S32(now().rigs.size()); ++i)
            for (S32 j = 0; j < S32(now().colours.size()); ++j)
                if (auto* object = mesh(i, j); object && index < list.size())
                    if (const auto& row = list[index++]; row.was != row.now) before.push_back({i, j, object->getID(), row.was});
        changed = S32(before.size());
        callMeshes(false);
        remember("renaming", [this, before, id = now().id]()
        {
            for (const auto& was : before) if (!was.name.empty()) callLater(was.rig, was.colour, was.id, was.name);
            if (any() && now().id == id) mine().clean = false;
        });
    }
    else
    {
        const bool folder = what == What::Folders;
        const auto change = [folder](const LLUUID& id, const std::string& name)
        {
            auto& library = LLRPCreatorLibrary::instance();
            if (folder) library.renameFolder(id, name); else library.rename(id, name);
        };
        for (const auto& row : list)
        {
            if (row.was == row.now) continue;
            const LLUUID id(row.key);
            back.emplace_back(id, row.was);
            if (!folder) { mine().own.insert(id); ++mOwned; }
            task([change, id, name = row.now]() { change(id, name); });
            ++changed;
        }
        remember("renaming", [this, back, change]()
        {
            for (const auto& [id, name] : back) task([change, id = id, name = name]() { change(id, name); });
        });
    }
    RPCreatorMode::notify("Renamed " + std::to_string(changed) + ". Undo puts the old names back.");
}

void LLRPCreatorRack::saveNaming()
{
    if (any()) mine().clean = false;
    touch();
}

// ---------------------------------------------------------------- the rack's own spacing

std::vector<LLRPCreatorRack::Stand> LLRPCreatorRack::stands(const std::vector<LLViewerObject*>& list)
{
    std::vector<Stand> out;
    for (auto* object : list) if (usable(object)) out.push_back({object->getID(), object->getPositionEdit(), object->getRotationEdit()});
    return out;
}

void LLRPCreatorRack::sendPlaces(const std::vector<LLViewerObject*>& list, bool turned)
{
    if (list.empty()) return;
    Borrow borrow(list);
    LLSelectMgr::instance().sendMultipleUpdate(UPD_POSITION | (turned ? UPD_ROTATION : 0));
}

void LLRPCreatorRack::putBack(const std::vector<Stand>& list)
{
    std::vector<LLViewerObject*> moved;
    for (const auto& stand : list)
        if (auto* object = gObjectList.findObject(stand.id); usable(object) && object->permMove())
        {
            object->setRotation(stand.turn);
            object->setPositionEdit(stand.at);
            LLManip::rebuild(object);
            moved.push_back(object);
        }
    sendPlaces(moved, true);
}

void LLRPCreatorRack::arrange(bool done)
{
    if (!any()) return;
    std::vector<LLViewerObject*> moved;
    const auto all = sizes();
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        for (S32 j = 0; j < S32(now().colours.size()); ++j)
        {
            auto* object = mesh(i, j);
            LLVector3 middle, half;
            if (!object || !object->permMove() || !bounds(object, middle, half)) continue;
            object->setPositionEdit(place(i, j, all) - (middle - object->getPositionEdit()));
            LLManip::rebuild(object);
            moved.push_back(object);
        }
    if (done) sendPlaces(moved, false);
}

void LLRPCreatorRack::setAir(bool air)
{
    if (!any() || now().air == air || busy() || !allowed()) return;
    std::vector<LLViewerObject*> all;
    for (S32 i = 0; i < S32(now().rigs.size()); ++i)
        for (S32 j = 0; j < S32(now().colours.size()); ++j) if (auto* object = mesh(i, j)) all.push_back(object);
    remember("the move", [this, was = stands(all), before = now().air, id = now().id]()
    {
        putBack(was);
        if (any() && now().id == id) mine().air = before;
    });
    mine().air = air;
    touch();
    if (now().built) arrange(true);
}

void LLRPCreatorRack::setGap(bool rigs, F32 metres, bool done)
{
    if (!any() || busy() || !allowed(done))
    {
        // Stopped halfway through a drag: they go back to where everyone else sees them.
        if (done && !mMoving.empty()) { putBack(mMoving); mMoving.clear(); }
        return;
    }
    auto& gap = rigs ? mine().gapY : mine().gapX;
    if (mMoving.empty())
    {
        std::vector<LLViewerObject*> all;
        for (S32 i = 0; i < S32(now().rigs.size()); ++i)
            for (S32 j = 0; j < S32(now().colours.size()); ++j) if (auto* object = mesh(i, j)) all.push_back(object);
        mMoving = stands(all);
        remember("the spacing", [this, was = mMoving, rigs, before = gap, id = now().id]()
        {
            putBack(was);
            if (any() && now().id == id) (rigs ? mine().gapY : mine().gapX) = before;
        });
    }
    gap = llclamp(metres, .02f, 2.f);
    if (now().built) arrange(done);
    if (done) mMoving.clear();
    touch();
}
