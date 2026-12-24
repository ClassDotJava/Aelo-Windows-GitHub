/** Creator Mode's product pictures: frames each colour, takes it, and puts all of them in one. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorphotos.h"
#include "llrpcreatorborrow.h"
#include "llrpcreatorcamera.h"
#include "llrpcreatormode.h"
#include "llrpcreatorrack.h"
#include "llrpcreatorupload.h"
#include "lldir.h"
#include "llimage.h"
#include "llselectmgr.h"
#include "lltimer.h"
#include "llviewercamera.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewertexture.h"
#include "workqueue.h"
#include <algorithm>
#include <cmath>

using namespace RPCreator;
namespace Camera = RPCreatorCamera;
namespace Policy = RPCreatorPhotoPolicy;
using Rack = LLRPCreatorRack;

namespace
{
constexpr F64 kPatience = 12.;  // for one mesh and its textures; after that it is taken as it is
constexpr S32 kTrial = 256;     // a quick small one shows where the clothes are in the frame
constexpr S32 kMostWaiting = 3; // pictures being written at once, each of them is large
constexpr S32 kFace = 256;

struct Made { bool saved = false; LLPointer<LLImageRaw> face; };

LLPointer<LLImageRaw> faceOf(const Policy::Image& image)
{
    const auto little = Policy::thumb(image, kFace);
    LLPointer<LLImageRaw> raw = new LLImageRaw(U16(little.wide), U16(little.high), S8(4));
    if (raw->getData()) std::copy(little.rgba.begin(), little.rgba.end(), raw->getData());
    return raw;
}
}

LLRPCreatorPhotos& LLRPCreatorPhotos::instance()
{
    static LLRPCreatorPhotos one;
    return one;
}

S32 LLRPCreatorPhotos::count() const
{
    const auto& rack = Rack::instance();
    const S32 colours = S32(rack.models(false).size());
    return colours * (rack.backs ? 2 : 1) + (colours > 1 ? 1 : 0);
}

const std::vector<LLRPCreatorPhotos::Picture>& LLRPCreatorPhotos::pictures() const
{
    static const std::vector<Picture> none;
    const auto& rack = Rack::instance();
    return rack.any() && rack.now().id == mOutfit ? mPictures : none;
}

S32 LLRPCreatorPhotos::ready() const
{
    const auto& list = pictures();
    return S32(std::count_if(list.begin(), list.end(), [](const Picture& picture) { return picture.saved; }));
}

std::string LLRPCreatorPhotos::progress() const
{
    if (!mOn) return mSaving ? "Saving your pictures\xE2\x80\xA6" : std::string();
    if (!mSent) return "Setting up the light\xE2\x80\xA6";
    return "Taking " + std::to_string(llmin(mSent + 1, mPictures.size())) + " of " + std::to_string(mPictures.size());
}

F32 LLRPCreatorPhotos::share() const { return mPictures.empty() ? 0.f : F32(mSent) / F32(mPictures.size()); }

void LLRPCreatorPhotos::start()
{
    auto& rack = Rack::instance();
    if (mOn || !rack.any() || !rack.now().built) return;
    if (rack.busy() || mSaving) { RPCreatorMode::notify("Still working. Try again in a moment."); return; }
    if (const std::string why = Camera::trouble(); !why.empty()) { RPCreatorMode::notify(why); return; }
    rack.unpeek(); // only what it really wears
    const auto models = rack.models();
    if (models.empty()) { RPCreatorMode::notify("There is nothing to take a picture of. Every colour is missing or left out."); return; }

    clear();
    mOutfit = rack.now().id;
    mTitle = rack.now().name;
    mFolder = Camera::folder(mTitle);
    mBackdrop = Policy::Backdrop(llclamp(rack.backdrop, 0, Policy::kBackdrops - 1));
    mFronts = S32(models.size());
    const auto add = [this](const std::string& title)
    {
        // Your disk can't tell names apart by their capitals alone.
        const std::string base = Policy::fileName(title);
        std::string name = base;
        const auto taken = [&](const Picture& other) { return LLStringUtil::compareInsensitive(other.name, name) == 0; };
        for (S32 n = 2; std::any_of(mPictures.begin(), mPictures.end(), taken); ++n) name = base + " (" + std::to_string(n) + ")";
        mPictures.emplace_back();
        mPictures.back().name = name;
        return mPictures.size() - 1;
    };
    for (const auto& model : models) mShots.push_back({model.root, model.rig, model.colour, false, add(model.name)});
    if (mFronts > 1) add(rack.titled(Rack::Fatpack));
    if (rack.backs) for (const auto& model : models) mShots.push_back({model.root, model.rig, model.colour, true, add(model.name + " Back")});
    // Pictures you already have stay as they are: all the new ones get the next number.
    std::string number;
    const auto path = [&](const Picture& picture) { return gDirUtilp->add(mFolder, picture.name + number + ".png"); };
    for (S32 n = 2; n < 1000 && std::any_of(mPictures.begin(), mPictures.end(), [&](const Picture& one) { return Camera::there(path(one)); }); ++n)
        number = " " + std::to_string(n);
    for (auto& picture : mPictures) { picture.path = path(picture); picture.name += number; }

    // Straight on, from the side of the rack you stand on.
    const LLVector3 away = LLVector3::z_axis % rack.across();
    LLVector3 middle, half, at, centre;
    S32 seen = 0;
    for (const auto& model : models)
    {
        rack.standing(model.rig, model.colour, middle, half);
        if (rack.seenAt(middle, at)) { centre += at; ++seen; }
    }
    if (seen) centre *= 1.f / F32(seen);
    mTowards = (LLViewerCamera::getInstance()->getOrigin() - centre) * away > 0.f ? away : -away;

    // What is picked glows and would be shown as well. It is picked again afterwards, like the box you sell in.
    auto& select = LLSelectMgr::instance();
    auto selection = select.getSelection();
    for (auto it = selection->root_begin(); it != selection->root_end(); ++it) if (auto* object = (*it)->getObject()) mPicked.push_back(object->getID());
    if (!mPicked.empty()) select.deselectAll();

    std::vector<LLUUID> roots;
    for (const auto& shot : mShots) roots.push_back(shot.root);
    mOn = rack.posing = true;
    mEdge = Camera::edge();
    mSince = mLast = LLTimer::getElapsedSeconds();
    Camera::open(roots);
    Camera::light(mTowards);
}

void LLRPCreatorPhotos::refresh()
{
    if (!mOn) return;
    auto& rack = Rack::instance();
    if (!rack.any() || rack.now().id != mOutfit) { stop(); return; }
    if (!Camera::isOpen()) { stop("The pictures stopped, because everything is showing again."); return; }
    const F64 now = LLTimer::getElapsedSeconds();
    // Nothing is drawn while the window is away, so it waits for you. Your disk gets its time as well.
    const bool waits = !Camera::awake() || mSaving >= kMostWaiting;
    if (waits) mSince += now - mLast;
    mLast = now;
    if (waits) return;

    const Shot shot = mShots[mAt];
    auto* root = rack.mesh(shot.rig, shot.colour);
    LLVector3 middle, half, at;
    if (root) rack.standing(shot.rig, shot.colour, middle, half);
    if (!root || root->getID() != shot.root || !rack.seenAt(middle, at)) { lose(); return; }
    const bool late = now - mSince > kPatience;
    if (!Camera::ready(now - mSince) && !late) return;

    const LLVector3 towards = shot.back ? -mTowards : mTowards;
    const F32 deep = std::abs(towards * half);
    // One rig has the same shape in every colour, so it is framed once.
    const std::pair<S32, bool> side(shot.rig, shot.back);
    const auto known = mAims.find(side);
    if (known == mAims.end())
    {
        if (!mAimed) { mAim = Policy::aim(std::abs(rack.across() * half), half.mV[VZ]); mAimed = true; }
        const auto trial = Camera::take(at, deep, towards, mAim, kTrial);
        if (trial.empty()) { stop("This computer can't take pictures right now. Close other programs and try again."); return; }
        const auto seen = Policy::inked(trial);
        if (seen.empty()) { if (late) lose(); return; } // not drawn yet, or nothing to see
        if (++mTries < 6 && Policy::better(mAim, seen, kTrial)) return; // another look, closer and in the middle
        mAims[side] = mAim;
        return;
    }
    auto image = std::make_shared<Image>(Camera::take(at, deep, towards, known->second, mEdge));
    if (image->empty())
    {
        if (mEdge <= 1024) { stop("This computer can't take pictures right now. Close other programs and try again."); return; }
        // Rather a smaller one than none. Those that were taken already have to match it.
        mEdge = 1024;
        for (auto& cut : mCuts) cut = std::make_shared<Image>(Policy::half(cut->rgba.data(), cut->wide, cut->high));
        return;
    }
    const auto seen = Policy::inked(*image);
    if (seen.empty()) { if (late) lose(); return; }
    if (!shot.back && mFronts > 1)
    {
        // With many colours each is small in the picture of all of them, so half of it is plenty.
        if (mCuts.empty()) mHalved = Policy::grid(mFronts, seen.wide(), seen.high(), mEdge).scale <= .52f;
        mCuts.push_back(mHalved ? std::make_shared<Image>(Policy::half(image->rgba.data(), image->wide, image->high)) : image);
    }
    send(shot.picture, [image, backdrop = mBackdrop]() { return Policy::laid(*image, backdrop); });
    next();
}

void LLRPCreatorPhotos::lose()
{
    mPictures[mShots[mAt].picture].lost = true;
    ++mSent;
    next();
}

void LLRPCreatorPhotos::next()
{
    const bool back = mShots[mAt].back, last = ++mAt >= mShots.size();
    if (!back && mFronts > 1 && (last || mShots[mAt].back)) together();
    if (last) { over(); if (!mSaving) finish(); return; }
    mTries = 0;
    mAimed = false;
    mSince = LLTimer::getElapsedSeconds();
    if (mShots[mAt].back != back) Camera::light(-mTowards);
    Camera::show(mAt);
}

void LLRPCreatorPhotos::together()
{
    const size_t own = size_t(mFronts);
    if (mCuts.size() < 2) { mPictures[own].lost = true; ++mSent; mCuts.clear(); return; }
    send(own, [cuts = std::move(mCuts), edge = mEdge, backdrop = mBackdrop]()
    {
        std::vector<const Image*> list;
        for (const auto& cut : cuts) list.push_back(cut.get());
        return Policy::laid(Policy::together(list, edge), backdrop);
    });
    mCuts.clear();
}

void LLRPCreatorPhotos::send(size_t picture, std::function<Image()> make)
{
    ++mSent;
    ++mSaving;
    ++mTaken;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    const bool asked = main && worker && main->postTo(worker, [make = std::move(make), path = mPictures[picture].path]()
    {
        Made out;
        try
        {
            const Image image = make();
            out.saved = Camera::save(image, path);
            out.face = faceOf(image);
        }
        catch (const std::exception&) { out.saved = false; } // out of memory
        return out;
    }, [run = mRun, picture](const Made& made) { LLRPCreatorPhotos::instance().arrived(run, picture, made.saved, made.face); });
    if (asked) return;
    --mSaving;
    mPictures[picture].lost = true;
}

void LLRPCreatorPhotos::arrived(U32 run, size_t picture, bool saved, const LLPointer<LLImageRaw>& face)
{
    if (run != mRun || picture >= mPictures.size()) return;
    if (mSaving) --mSaving;
    auto& own = mPictures[picture];
    own.saved = saved;
    own.lost = !saved;
    if (saved && face.notNull()) own.face = LLViewerTextureManager::getLocalTexture(face.get(), false);
    if (!mSaving && !mOn) finish();
}

// Everything is the way it was before.
void LLRPCreatorPhotos::over()
{
    mOn = Rack::instance().posing = false;
    Camera::close();
    mShots.clear();
    mCuts.clear();
    mAims.clear();
    auto& select = LLSelectMgr::instance();
    if (select.getSelection()->isEmpty())
        for (const auto& id : mPicked) if (auto* object = gObjectList.findObject(id); object && !object->isDead()) select.selectObjectAndFamily(object, true);
    mPicked.clear();
}

void LLRPCreatorPhotos::stop(const std::string& why)
{
    if (!mOn) return;
    over();
    mStopped = true;
    mPictures.resize(llmin(mSent, mPictures.size())); // they are taken in this order
    if (!why.empty()) RPCreatorMode::notify(why);
    else if (!mSaving) finish();
}

void LLRPCreatorPhotos::finish()
{
    auto& rack = Rack::instance();
    const S32 good = S32(std::count_if(mPictures.begin(), mPictures.end(), [](const Picture& one) { return one.saved; })), lost = S32(mPictures.size()) - good;
    const std::string all = RPCreator::count(good, "picture", "pictures");
    if (!good)
    {
        if (!mStopped) RPCreatorMode::notify(mTaken ? "The pictures couldn't be saved. Is there room on your disk?" : "The meshes went out of sight, so there are no pictures.");
    }
    else if (mStopped) RPCreatorMode::notify("Stopped. " + all + (good == 1 ? " is" : " are") + " saved.");
    else
    {
        rack.finished(mOutfit, Rack::kAdStep);
        RPCreatorMode::notify(all + " of " + mTitle + (good == 1 ? " is" : " are") + " ready." + (lost ? " " + std::to_string(lost) + " didn't work out." : ""));
    }
    mPictures.erase(std::remove_if(mPictures.begin(), mPictures.end(), [](const Picture& one) { return one.lost; }), mPictures.end());
}

void LLRPCreatorPhotos::clear()
{
    if (mOn) over();
    ++mRun; // what is still being written finishes on its own
    mPictures.clear();
    mOutfit.clear();
    mAt = mSent = 0;
    mTries = mSaving = mFronts = mTaken = 0;
    mStopped = mAimed = mHalved = false;
}

void LLRPCreatorPhotos::reveal() const { if (!mFolder.empty()) Camera::reveal(mFolder); }

void LLRPCreatorPhotos::upload() const
{
    std::vector<std::string> paths;
    for (const auto& picture : pictures()) if (picture.saved) paths.push_back(picture.path);
    LLRPCreatorUpload::instance().add(paths, true);
}
