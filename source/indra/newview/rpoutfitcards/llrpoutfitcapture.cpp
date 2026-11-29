// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llrpoutfitcapture.h"
#include "llaurexarlv.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "rprigpreview/llrprigavatarsnapshot.h"
#include "rprigpreview/llrprigbodycomposition.h"
#include "llagent.h"
#include "llappearancemgr.h"
#include "llbase64.h"
#include "llbutton.h"
#include "llfocusmgr.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"
#include "llviewerjointattachment.h"
#include "llinventorymodel.h"
#include "llviewerinventory.h"
#include "llwindow.h"
#include "workqueue.h"
#include "glm/gtc/matrix_transform.hpp"
#include <array>

using namespace RPRigPreview;
namespace RPOutfitCards
{
namespace
{
class Stage final : public LLPanel
{
public:
    Stage(const Params& p, Renderer& renderer, Rig& rig, Capture& owner) : LLPanel(p), mRenderer(renderer), mRig(rig), mOwner(owner) {}
    void draw() override { if (mOwner.canPreview()) mRenderer.draw(getRect().getWidth(), getRect().getHeight(), mRig, mOwner.motion(), Hand::Both, mOwner.phase()); LLPanel::draw(); }
    bool handleMouseDown(S32 x, S32 y, MASK) override { mX=x; mY=y; gFocusMgr.setMouseCapture(this); return true; }
    bool handleMouseUp(S32, S32, MASK) override { if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr); return true; }
    bool handleHover(S32 x, S32 y, MASK) override
    {
        if (hasMouseCapture()) { mOwner.orbit(x-mX,y-mY); mX=x; mY=y; }
        if (mOwner.canPreview()) getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    bool handleScrollWheel(S32, S32, S32 clicks) override { mOwner.zoom(clicks); return true; }
private:
    Renderer& mRenderer; Rig& mRig; Capture& mOwner; S32 mX=0,mY=0;
};
std::string encode(const LLPointer<LLImageRaw>& raw, bool transparent)
{
    if (raw.isNull()) return {};
    LLPointer<LLImageFormatted> image;
    if (transparent) image = new LLImagePNG;
    else
    {
        LLPointer<LLImageJPEG> jpeg = new LLImageJPEG; jpeg->setEncodeQuality(84); image = jpeg;
    }
    LLPointer<LLImageRaw> pixels = raw;
    if (!transparent) { pixels = new LLImageRaw(raw->getWidth(),raw->getHeight(),3); pixels->copy(raw.get()); }
    if (!image->encode(pixels, 0.f) || image->getDataSize() > 130000) return {};
    return LLBase64::encode(image->getData(), image->getDataSize());
}
// Chip rows: label and the renderer value each chip sets.
struct Chip { const char* label; int value; };
const std::array<Chip, 4> backgrounds{{{"Studio", 2}, {"Solid", 1}, {"Clear", 3}, {"Grid", 0}}};
const std::array<Chip, 4> lights{{{"Soft", 0}, {"Daylight", 1}, {"Flat", 2}, {"Contrast", 3}}};
const std::array<Chip, 6> poses{{{"Standing", 0}, {"Wave", 8}, {"Walking", 9}, {"T pose", 4}, {"A pose", 5}, {"My pose", 6}}};
// The moment of a moving pose that reads best in a still: the hand up for the
// wave, mid-stride for the walk.
F32 poseMoment(int value) { return value == 8 ? .5f : value == 9 ? .3f : 0.f; }
const std::array<Chip, 3> qualities{{{"Draft", 256}, {"Balanced", 384}, {"High", 768}}};
// Errors that mean "not finished loading yet" rather than "cannot be read".
bool stillLoading(const std::string& error)
{
    return error.find("loading") != std::string::npos || error.find("still drawing") != std::string::npos ||
        error.find("weights yet") != std::string::npos;
}
}
void openCapture(const LLUUID& outfit, Captured done)
{
    if (!gSavedSettings.getBOOL("AeloOutfitSpinCards")) return;
    auto* floater = LLFloaterReg::getTypedInstance<Capture>("aelo_outfit_capture");
    if (!floater) return;
    floater->still(false);
    floater->callback(std::move(done)); floater->openFloater(LLSD(outfit));
}
void openStill(const LLUUID& outfit, Captured done)
{
    auto* floater = LLFloaterReg::getTypedInstance<Capture>("aelo_outfit_capture");
    if (!floater) return;
    floater->still(true);
    floater->callback(std::move(done)); floater->openFloater(LLSD(outfit));
}
bool Capture::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
    EAcceptance* accept, std::string& tooltip)
{
    if (type != DAD_ANIMATION || !cargo || !isAgentAvatarValid())
        return LLFloater::handleDragAndDrop(x, y, mask, drop, type, cargo, accept, tooltip);
    const auto* item = static_cast<const LLInventoryItem*>(cargo);
    *accept = ACCEPT_YES_SINGLE;
    tooltip = "Drop to use this pose for the picture";
    if (!drop) return true;
    cancel();
    stopDropped();
    mDroppedAnimation = item->getAssetUUID();
    mDroppedName = item->getName();
    mDroppedAt = LLFrameTimer::getElapsedSeconds();
    mDroppedActiveAt = 0.;
    // Played only on your own avatar here; nobody else sees it.
    gAgentAvatarp->startMotion(mDroppedAnimation);
    status("Loading " + utf8str_truncate(mDroppedName, 48) + "\xE2\x80\xA6 Your picture takes its pose in a moment.");
    return true;
}
void Capture::stopDropped()
{
    if (mDroppedAnimation.notNull() && isAgentAvatarValid()) gAgentAvatarp->stopMotion(mDroppedAnimation, true);
    mDroppedAnimation.setNull();
    mDroppedAt = mDroppedActiveAt = 0.;
}
bool Capture::postBuild()
{
    auto* holder = getChild<LLPanel>("stage_holder");
    LLPanel::Params p; p.name = "live_avatar"; p.rect = holder->getLocalRect(); p.follows.flags = FOLLOWS_ALL;
    holder->addChild(new Stage(p, mRenderer, mRig, *this));
    const auto bind = [this](const std::string& name, auto callback)
    { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); }); };
    bind("seg_you", [this] { mRetries = 0; prepare(false); });
    bind("seg_mannequin", [this] { mRetries = 0; prepare(true); });
    bind("refresh", [this] { mRetries = 0; prepare(mMannequin); });
    bind("capture", [this] { start(); });
    bind("cancel", [this] { cancel(); status("Recording stopped. Nothing was saved."); });
    bind("photo_studio", [this]
    {
        cancel(); LLFloaterReg::showInstance("aelo_photo_studio");
        status("Take a still picture in Photo Studio, then choose Use a photo in Share your look.");
    });
    bind("likeness", [this] { mLikeness = !mLikeness; });
    bind("use", [this]
    {
        if(!mDone) { closeFloater(); return; }
        if (mAngle != 24 || mCapturing || mPoster.isNull()) return;
        const auto callback = mDone; callback(mSpin, mPoster); closeFloater();
    });
    for (std::size_t i = 0; i < backgrounds.size(); ++i)
        bind(std::string("bg_") + std::to_string(i), [this, i] { cancel(); mBackground = backgrounds[i].value; studio(); });
    for (std::size_t i = 0; i < lights.size(); ++i)
        bind(std::string("light_") + std::to_string(i), [this, i] { cancel(); mLighting = lights[i].value; studio(); });
    for (std::size_t i = 0; i < poses.size(); ++i)
        bind(std::string("pose_") + std::to_string(i), [this, i]
        {
            cancel();
            if (poses[i].value == static_cast<int>(Motion::MyPose))
            {
                // Takes the pose you're in right now; choose it again after changing pose.
                if (!mRig.captureLivePose()) { status("Your avatar isn't ready yet. Try My pose again in a moment."); return; }
                status("Your current pose is in. Strike a new pose in-world, then choose My pose again to update it.");
            }
            mPose = poses[i].value; mMotion = static_cast<Motion>(mPose); mPhase = poseMoment(mPose); mRenderer.invalidate();
        });
    for (std::size_t i = 0; i < qualities.size(); ++i)
        bind(std::string("quality_") + std::to_string(i), [this, i] { if (!mCapturing) mQuality = qualities[i].value; });
    return true;
}
void Capture::studio()
{
    mRenderer.background = static_cast<Background>(mBackground);
    mRenderer.lighting = static_cast<Lighting>(mLighting);
    mRenderer.invalidate();
}
void Capture::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key); mSession = gAgent.getSessionID(); mFolder = key.asUUID();
    mLikeness = false; mRetries = 0;
    prepare(false);
}
void Capture::status(const std::string& text) { mStatus = text; getChild<LLTextBox>("status")->setText(text); }
void Capture::cancel()
{
    ++mTicket; mCapturing = mEncoding = mWaitingTextures = false; mSpin = LLSD(); mPoster = nullptr; mAngle = 0;
    // Release readback resources with the viewer's GL context current.
    mRenderer.cancelPixels();
}
void Capture::onClose(bool quitting) { cancel(); stopDropped(); mRenderer.release(); mScene = {}; mReady = false; mDone = {}; mRetryAt = 0.; LLFloater::onClose(quitting); }

void Capture::prepare(bool mannequin)
{
    cancel(); mRenderer.release(); mReady = false; mMannequin = mannequin; mRetryAt = 0.; mPreparing = true;
    mLeftOut.clear();
    // Your look may still be arriving: try again by itself for about half a minute.
    const auto retry = [this](const std::string& why)
    {
        if (++mRetries > 15) { mPreparing = false; status(why + " Choose Reload my look to try again."); return; }
        mRetryAt = LLFrameTimer::getElapsedSeconds() + 2.;
        status(why + " Trying again in a moment\xE2\x80\xA6");
    };
    if(mStandard.joints().empty())
    {
        const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
        if(!main||!worker) { mPreparing = false; status("The 3D preview is unavailable right now. Try again later."); return; }
        const auto handle=getHandle();const auto ticket=mTicket;const auto session=mSession;
        status("Getting the 3D preview ready\xE2\x80\xA6");
        main->postTo(worker,[] { Rig rig;rig.loadStandard();return rig; },[handle,ticket,session,mannequin](Rig rig)
        {
            auto* self=dynamic_cast<Capture*>(handle.get());
            if(!self||ticket!=self->mTicket||session!=gAgent.getSessionID()||!self->isInVisibleChain())return;
            if(rig.joints().empty()) { self->mPreparing = false; self->status("The 3D preview couldn't start. Use a photo in Share your look instead.");return; }
            self->mStandard=std::move(rig);self->prepare(mannequin);
        });
        return;
    }
    mRig = mStandard;
    if (!mannequin && (!isAgentAvatarValid() || !gAgentAvatarp->isFullyLoaded() || !mRig.captureSelf(mStandard,true)))
    { retry("Your avatar is still loading."); return; }
    // Reloading rebuilds the rig: take your pose again if it's in use.
    if (mMotion == Motion::MyPose && !mRig.captureLivePose()) { mMotion = Motion::Stand; mPose = 0; }
    const auto current = LLAppearanceMgr::instance().getBaseOutfitUUID();
    if (!mannequin && mFolder.notNull() && current != mFolder)
    { mPreparing = false; status("Wear this saved outfit first, then choose Reload my look. The recorder shows what you're wearing now."); return; }
    if (!mannequin)
    {
        // Everything you wear has to be attached before it can be read.
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t links;
        gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
        U32 worn = 0;
        for (const auto& link : links) if (link && link->getType() == LLAssetType::AT_OBJECT) ++worn;
        U32 attached = 0; // HUDs included: the outfit's links include them too
        for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
            if (attachment) attached += U32(attachment->mAttachedObjects.size());
        if (attached < worn && mRetries < 12)
        { retry(llformat("%u of your worn items are still attaching.", worn - attached)); return; }
    }
    mScene = standardBody(mStandard,!mannequin);
    if(mScene.surfaces.empty()) { retry("Your body is still loading."); return; }
    SnapshotPolicy::Counts used;
    for (const auto& surface : mScene.surfaces)
        if (!SnapshotPolicy::reserve(used, SnapshotPolicy::perOutfit, {surface.vertices.size(), surface.indices.size(), 1}))
        { mPreparing = false; status("Your body is too detailed for the 3D preview. Use Photo Studio for a still picture."); mScene = {}; return; }
    ImportedModel worn, declared;
    // The system body's shape, to recognise a mesh body or head nobody marked.
    const auto reference = coverage(mScene, mStandard);
    const auto choices = gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[current.asString()];
    const auto isBody = [&choices](const LLUUID& item)
    {
        for (const auto* field : {"part_head", "part_body", "part_hands", "part_feet"})
            if (choices[field].asUUID() == item) return true;
        return false;
    };
    if (!mannequin)
    {
        for (const auto& item : listSelfMeshes())
        {
            auto model = captureSelfMesh(mRig, item.item, true, SnapshotPolicy::remaining(SnapshotPolicy::perOutfit, used));
            if (!model.error.empty())
            {
                // Still arriving: wait for it. Unreadable: leave it out and keep going.
                if (stillLoading(model.error) && mRetries < 8) { retry(utf8str_truncate(item.name, 48) + " is still loading."); mScene = {}; return; }
                mLeftOut.push_back(item.name);
                continue;
            }
            auto trial = used;
            bool fits = true;
            for (const auto& surface : model.surfaces)
                if (!SnapshotPolicy::reserve(trial, SnapshotPolicy::perOutfit, {surface.vertices.size(), surface.indices.size(), 1})) { fits = false; break; }
            if (!fits) { mLeftOut.push_back(item.name); continue; }
            used = trial;
            auto& destination = isBody(item.item) || bodyPartKind(reference, coverage(model, mRig)) >= 0 ? declared : worn;
            destination.surfaces.insert(destination.surfaces.end(),std::make_move_iterator(model.surfaces.begin()),std::make_move_iterator(model.surfaces.end()));
            destination.hidden.insert(destination.hidden.end(),std::make_move_iterator(model.hidden.begin()),std::make_move_iterator(model.hidden.end()));
        }
    }
    const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
    if (!main || !worker) { mPreparing = false; status("The 3D preview is unavailable right now. Try again later."); return; }
    const auto handle=getHandle(); const auto ticket=mTicket; const auto session=mSession;
    status("Building your look in 3D\xE2\x80\xA6");
    main->postTo(worker,[system=std::move(mScene), declared=std::move(declared), worn=std::move(worn), rig=mRig, baseline=mStandard, choices]() mutable
    {
        BodyPolicy::Mask standard{};
        constexpr std::array<const char*,6> fields{"standard_head","standard_torso","standard_left_hand","standard_right_hand","standard_left_foot","standard_right_foot"};
        for (std::size_t i=0;i<fields.size();++i) standard[i]=choices[fields[i]].asBoolean();
        if (choices["standard_feet"].asBoolean()) standard[4]=standard[5]=true;
        if (choices["standard_extremities"].asBoolean()) standard[2]=standard[3]=standard[4]=standard[5]=true;
        const auto mask=BodyPolicy::declaredReplacements(coverage(system,baseline),coverage(declared,rig),standard);
        for (std::size_t i=0;i<system.surfaces.size();++i) filterParts(system.surfaces[i],baseline,i==0?0:1,mask);
        std::erase_if(system.surfaces,[](const auto& surface) { return surface.indices.empty(); });
        system.surfaces.insert(system.surfaces.end(),std::make_move_iterator(declared.surfaces.begin()),std::make_move_iterator(declared.surfaces.end()));
        // The camera frames the body; a far-off attachment must not push it away.
        const std::size_t framed=system.surfaces.size();
        system.surfaces.insert(system.surfaces.end(),std::make_move_iterator(worn.surfaces.begin()),std::make_move_iterator(worn.surfaces.end()));
        std::vector<JointPose> pose;
        rig.sample(Motion::Stand,Hand::Both,0.f,pose);
        system.boundsMin=glm::vec3(std::numeric_limits<float>::max());
        system.boundsMax=glm::vec3(std::numeric_limits<float>::lowest());
        const std::size_t frameCount=framed>0?framed:system.surfaces.size();
        for(std::size_t s=0;s<frameCount;++s)for(const auto& vertex:system.surfaces[s].vertices)
        {
            const auto& surface=system.surfaces[s];
            glm::vec3 point(0.f); float sum=0.f;
            for(const auto packed:vertex.weights)
            {
                const auto index=static_cast<std::size_t>(packed);const float weight=packed-std::floor(packed);
                if(weight<=0.f||index>=surface.skin.size())continue;
                const auto& bone=surface.skin[index];
                const auto matrix=bone.joint<0?bone.inverseBind:pose[bone.joint].matrix*bone.inverseBind;
                point+=glm::vec3(matrix*glm::vec4(vertex.position,1.f))*weight;sum+=weight;
            }
            point=sum>0.f?point/sum:vertex.position;
            system.boundsMin=glm::min(system.boundsMin,point);system.boundsMax=glm::max(system.boundsMax,point);
        }
        return system;
    },[handle,ticket,session,mannequin](ImportedModel scene)
    {
        auto* self=dynamic_cast<Capture*>(handle.get());
        if (!self || self->mTicket!=ticket || session!=gAgent.getSessionID() || !self->isInVisibleChain()) return;
        self->mPreparing = false; self->mRetries = 0;
        self->mRenderer.useBakedSkin=!mannequin;
        self->mRenderer.skeleton=false; self->mRenderer.showBody=false; self->mRenderer.showModel=true;
        self->studio();
        self->mRenderer.overlayWorn=true;
        self->mReady=self->mRenderer.setModel(scene);
        self->mRenderer.fitModel();
        if (!self->mReady) { self->status("Your look couldn't be shown in 3D. Choose Reload my look, or use Photo Studio."); return; }
        self->mRenderer.texturesPending(); // start fetching everything now
        std::string text = mannequin ? "Mannequin \xC2\xB7 shows the shape only, not your worn mesh." : "Your look, live \xC2\xB7 drag to turn, scroll to zoom.";
        if (!self->mLeftOut.empty())
        {
            text += " Left out because they couldn't be read: ";
            for (std::size_t i = 0; i < self->mLeftOut.size() && i < 4; ++i) text += (i ? ", " : "") + utf8str_truncate(self->mLeftOut[i], 40);
            if (self->mLeftOut.size() > 4) text += llformat(" and %d more", S32(self->mLeftOut.size() - 4));
            text += ".";
        }
        self->status(text);
    });
}
void Capture::start(bool waited)
{
    if (!mReady || mCapturing) return;
    if (!waited)
    {
        if (const int pending = mRenderer.texturesPending(); pending > 0)
        {
            mWaitingTextures = true;
            mWaitUntil = LLFrameTimer::getElapsedSeconds() + 25.;
            status(llformat("Waiting for %d texture%s to finish loading, then recording\xE2\x80\xA6", pending, pending == 1 ? "" : "s"));
            return;
        }
    }
    mWaitingTextures = false;
    if(AurexaRLV::active()) { status("Recording is unavailable while RLV restrictions are active.");return; }
    if (!mStill && !mMannequin && !mLikeness)
    { status("Switch on Include my avatar's likeness to record yourself, or choose Mannequin."); return; }
    cancel();
    mSpin["version"] = 1; mSpin["likeness_consent"] = !mMannequin; mSpin["frames"] = LLSD::emptyArray();
    mSpin["subject"] = mMannequin ? "mannequin" : "self";
    mWidth = mQuality;
    if(mWidth!=256&&mWidth!=384&&mWidth!=768)mWidth=384;
    mHeight=mWidth*4/3;
    mRenderer.turn(0.f);
    mCapturing = true; mDeadline = LLFrameTimer::getElapsedSeconds()+60.; mNext = 0.;
    status("Recording your 360\xC2\xB0 turn\xE2\x80\xA6 Nothing is uploaded from here.");
}
void Capture::orbit(S32 dx,S32 dy) { if (!mCapturing) mRenderer.orbit(static_cast<float>(dx),static_cast<float>(dy)); }
void Capture::zoom(S32 clicks) { if (!mCapturing) mRenderer.zoom(clicks); }
void Capture::tick()
{
    if (!mCapturing || mEncoding) return;
    if(AurexaRLV::active()) { cancel();status("Recording stopped because RLV restrictions changed.");return; }
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (now > mDeadline) { cancel(); status("Recording took too long. Try Draft quality, or record in a quieter place."); return; }
    if (mRenderer.pixelsPending())
    {
        bool failed = false; auto raw = mRenderer.collectPixels(failed);
        if (failed) { cancel(); status("The picture couldn't be read from the graphics card. Try again, or use Photo Studio."); return; }
        if (raw.isNull()) return;
        if (mStill)
        {
            // One picture is all an outfit needs.
            mCapturing = false;
            mPoster = raw;
            const auto callback = mDone;
            LLSD info;
            info["pose"] = mPose;
            info["background"] = mBackground;
            info["light"] = mLighting;
            if (callback) callback(info, raw);
            closeFloater();
            return;
        }
        const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
        if (!main || !worker) { cancel(); status("Recording is unavailable right now. Try again later."); return; }
        const auto ticket=mTicket; const auto handle=getHandle();
        const bool transparent=mRenderer.background==Background::Transparent;
        mEncoding = main->postTo(worker,[raw,transparent] { return encode(raw,transparent); },[handle,ticket,raw](const std::string& pixels)
        {
            auto* self=dynamic_cast<Capture*>(handle.get());
            if (!self || !self->mCapturing || self->mTicket!=ticket || self->mSession!=gAgent.getSessionID()) return;
            self->mEncoding=false;
            if (pixels.empty()) { self->cancel(); self->status("A frame came out too large. Choose Studio or Solid background, or Draft quality, and record again."); return; }
            self->mSpin["frames"].append(pixels);
            if (!self->mAngle) self->mPoster=raw;
            ++self->mAngle;
            if (self->mAngle==24)
            {
                self->mCapturing=false; self->mRenderer.turn(0.f);
                self->status(self->mDone ? "Your 360\xC2\xB0 turn is recorded. Choose Use this turn to add it to your look." :
                    "Your 360\xC2\xB0 turn is recorded.");
            }
        });
        return;
    }
    if (now < mNext || LLFrameTimer::getFrameDeltaTimeF32() > .080f) return;
    mNext = now + .12;
    mRenderer.turn(static_cast<float>(mAngle)/24.f);
    if (!mRenderer.draw(mWidth,mHeight,mRig,mMotion,Hand::Both,mPhase,false,true) || !mRenderer.queuePixels())
    { cancel(); status("Your graphics card couldn't record this look. Use Photo Studio for a still picture."); }
}

// ---- Layout and drawing --------------------------------------------------------
void Capture::place()
{
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const auto put = [this](const std::string& name, const LLRect& box)
    {
        auto* view = getChildView(name);
        if (view->getRect() != box) view->setShape(box);
    };
    if (auto* close = findChild<LLButton>("llfloater_close_btn")) { const LLRect box(W - 40, H - 12, W - 12, H - 40); if (close->getRect() != box) close->setShape(box); }
    put("stage_holder", LLRect(16, H - 68, W - 316, 112));
    const S32 x0 = W - 300, x1 = W - 16;
    const auto row = [&](const std::string& prefix, std::size_t count, S32 top)
    {
        const S32 gap = 6, w = (x1 - x0 - gap * S32(count - 1)) / S32(count);
        for (std::size_t i = 0; i < count; ++i)
            put(prefix + std::to_string(i), LLRect(x0 + S32(i) * (w + gap), top, x0 + S32(i) * (w + gap) + w, top - 32));
    };
    const S32 half = (x1 - x0 - 6) / 2;
    put("seg_you", LLRect(x0, H - 92, x0 + half, H - 128));
    put("seg_mannequin", LLRect(x1 - half, H - 92, x1, H - 128));
    put("refresh", LLRect(x0, H - 134, x0 + 150, H - 156));
    row("bg_", backgrounds.size(), H - 194);
    row("light_", lights.size(), H - 258);
    {
        const S32 gap = 6, w = (x1 - x0 - gap * 2) / 3;
        for (std::size_t i = 0; i < poses.size(); ++i)
        {
            const S32 col = S32(i % 3), top = H - 322 - S32(i / 3) * 38;
            put("pose_" + std::to_string(i), LLRect(x0 + col * (w + gap), top, x0 + col * (w + gap) + w, top - 32));
        }
    }
    row("quality_", qualities.size(), H - 424);
    put("likeness", LLRect(x0, H - 458, x1, H - 494));
    getChildView("likeness")->setVisible(!mStill);
    // Bottom bar
    const S32 captureW = AeloRPDraw::textWidth("Record 360\xC2\xB0 turn", true) + 32;
    put("capture", LLRect(16, 96, 16 + captureW, 60));
    put("cancel", LLRect(16 + captureW + 8, 96, 16 + captureW + 8 + 90, 60));
    put("photo_studio", LLRect(16 + captureW + 106, 96, 16 + captureW + 106 + AeloRPDraw::textWidth("Photo Studio", false) + 28, 60));
    const S32 useW = AeloRPDraw::textWidth(mDone ? "Use this turn" : "Done", true) + 32;
    put("use", LLRect(W - 16 - useW, 96, W - 16, 60));
    put("status", LLRect(16, 52, W - 16, 10));
    getChildView("cancel")->setVisible(mCapturing);
    getChild<LLButton>("capture")->setEnabled(mReady && !mCapturing);
    getChild<LLButton>("use")->setEnabled(!mDone || (mAngle == 24 && !mCapturing && mPoster.notNull()));
}
void Capture::drawChrome()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLColor4 face = c.surface, rim = c.rim;
    face.mV[VALPHA] = .98f; rim.mV[VALPHA] = 1.f;
    AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
    LLRect inner = getLocalRect();
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, 13.f, face, face);
    gl_rect_2d(1, H - 52, W - 1, H - 53, c.text % .08f);
    // The stage: a soft studio glow behind your look.
    const auto stage = getChild<LLView>("stage_holder")->getRect();
    AurexaProfileDraw::rounded(stage, 12.f, c.text % .07f, c.text % .02f);
    AurexaProfileDraw::ellipse(LLRect(stage.getCenterX() - stage.getWidth() / 3, stage.mTop - 30, stage.getCenterX() + stage.getWidth() / 3, stage.mBottom + 20),
        c.accent % .14f, c.accent % .02f);
}
void Capture::drawLabels()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const LLColor4 glass(0.f, 0.f, 0.f, .45f);
    // Header
    AeloRPDraw::icon("path:3,8 3,19 21,19 21,8 16.5,8 15,5 9,5 7.5,8 3,8|c12,13,3.5", LLRect(16, H - 16, 36, H - 36), c.text);
    AeloRPDraw::text("Record your look", 44, H - 26, c.text, true, 260, 0, false);
    AeloRPDraw::text("You, live in 3D \xC2\xB7 nothing uploads from here", 44 + AeloRPDraw::textWidth("Record your look", true, false) + 14, H - 26, c.muted, false, W - 400);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
    // Stage overlays
    const auto stage = getChild<LLView>("stage_holder")->getRect();
    if (!mReady)
    {
        const bool waiting = mPreparing || mRetryAt > 0.;
        AeloRPDraw::text(waiting ? "Getting your look ready\xE2\x80\xA6" : "Your look isn't showing yet", stage.getCenterX(), stage.getCenterY() + 12, c.text, true, stage.getWidth() - 40, 1, false);
        AeloRPDraw::text(waiting ? "This takes a moment while your outfit loads." : "Choose Reload my look, or try Mannequin.", stage.getCenterX(), stage.getCenterY() - 12, c.muted, false, stage.getWidth() - 40, 1);
    }
    {
        const std::string chip = mCapturing ? llformat("Recording %d of 24", mAngle) : mAngle == 24 ? std::string("360\xC2\xB0 turn recorded") :
            mReady ? (mMannequin ? std::string("Mannequin") : std::string("Live 3D \xC2\xB7 you, as you look now")) : std::string("Loading");
        const S32 w = AeloRPDraw::textWidth(chip, true) + 34;
        const LLRect pill(stage.mLeft + 12, stage.mTop - 12, stage.mLeft + 12 + w, stage.mTop - 38);
        const bool live = mReady || mCapturing;
        const LLColor4 red(1.f, .23f, .19f, .2f);
        AurexaProfileDraw::rounded(pill, 13.f, live ? red : glass, live ? red : glass);
        AurexaProfileDraw::ellipse(LLRect(pill.mLeft + 10, pill.getCenterY() + 4, pill.mLeft + 18, pill.getCenterY() - 4), live ? LLColor4(1.f, .42f, .38f, 1.f) : c.muted);
        AeloRPDraw::text(chip, pill.mLeft + 24, pill.getCenterY(), live ? LLColor4(1.f, .62f, .6f, 1.f) : LLColor4::white, true, w - 28);
    }
    if (mCapturing)
    {
        const LLRect bar(stage.mLeft + 40, stage.mBottom + 22, stage.mRight - 40, stage.mBottom + 16);
        AurexaProfileDraw::rounded(bar, 3.f, c.text % .15f, c.text % .15f);
        LLRect done(bar);
        done.mRight = bar.mLeft + bar.getWidth() * mAngle / 24;
        if (done.getWidth() > 4) AurexaProfileDraw::rounded(done, 3.f, c.accent, c.accent);
    }
    else if (mReady) AeloRPDraw::text("Drag to turn \xC2\xB7 scroll to zoom", stage.getCenterX(), stage.mBottom + 18, c.muted, false, 300, 1);
    // Right column
    const S32 x0 = W - 300;
    const auto heading = [&](const char* text, S32 y) { AeloRPDraw::text(text, x0, y, c.muted, true, 280); };
    const auto chips = [&](const std::string& prefix, const auto& list, int value)
    {
        for (std::size_t i = 0; i < list.size(); ++i)
        {
            auto* chip = getChild<LLButton>(prefix + std::to_string(i));
            const auto& b = chip->getRect();
            const bool on = list[i].value == value;
            if (on) AurexaProfileDraw::rounded(b, 16.f, c.text, c.text);
            else
            {
                const LLColor4 line = c.text % (AeloRPDraw::hovered(this, chip) ? .3f : .16f);
                AurexaProfileDraw::rounded(b, 16.f, line, line);
                LLRect hole(b); hole.stretch(-1);
                AurexaProfileDraw::rounded(hole, 15.f, c.surface, c.surface);
            }
            AeloRPDraw::text(list[i].label, b.getCenterX(), b.getCenterY(), on ? c.surface : c.muted, on, b.getWidth() - 6, 1);
        }
    };
    heading("SUBJECT", H - 76);
    AeloRPDraw::wash(this, getChild<LLButton>("seg_you"), !mMannequin, 10.f);
    AeloRPDraw::wash(this, getChild<LLButton>("seg_mannequin"), mMannequin, 10.f);
    for (const auto& [name, label, on] : std::array<std::tuple<const char*, const char*, bool>, 2>{{
             {"seg_you", "You", !mMannequin}, {"seg_mannequin", "Mannequin", mMannequin}}})
    {
        const auto& b = getChild<LLButton>(name)->getRect();
        AeloRPDraw::text(label, b.getCenterX(), b.getCenterY(), on ? c.text : c.muted, on, b.getWidth(), 1);
    }
    {
        auto* refresh = getChild<LLButton>("refresh");
        const auto& b = refresh->getRect();
        AeloRPDraw::text("Reload my look", b.mLeft, b.getCenterY(), AeloRPDraw::hovered(this, refresh) ? c.text : c.accent, false, b.getWidth());
    }
    heading("BACKGROUND", H - 178); chips("bg_", backgrounds, mBackground);
    heading("LIGHT", H - 242); chips("light_", lights, mLighting);
    heading("POSE", H - 306); chips("pose_", poses, mPose);
    heading("QUALITY", H - 408); chips("quality_", qualities, mQuality);
    if (!mStill)
    {
        auto* likeness = getChild<LLButton>("likeness");
        const auto& b = likeness->getRect();
        const LLRect sw(b.mLeft, b.getCenterY() + 11, b.mLeft + 40, b.getCenterY() - 11);
        const LLColor4 track = mLikeness ? c.accent : c.track;
        AurexaProfileDraw::rounded(sw, 11.f, track, track);
        const S32 knob = mLikeness ? sw.mRight - 11 : sw.mLeft + 11;
        AurexaProfileDraw::ellipse(LLRect(knob - 8, sw.getCenterY() + 8, knob + 8, sw.getCenterY() - 8), LLColor4::white);
        AeloRPDraw::text("Include my avatar's likeness", sw.mRight + 10, b.getCenterY(), c.text, false, b.getWidth() - 50);
    }
    if (mStill)
    {
        AeloRPDraw::text("Drag a pose or animation from your", x0, H - 470, c.muted, false, 284);
        AeloRPDraw::text("inventory onto the picture to use it.", x0, H - 488, c.muted, false, 284);
        AeloRPDraw::text("The picture stays on this computer.", x0, H - 512, c.muted, false, 284);
    }
    else
    {
        AeloRPDraw::text("The camera centres in front and records", x0, H - 518, c.muted, false, 284);
        AeloRPDraw::text("24 angles by itself. You can stop any time.", x0, H - 536, c.muted, false, 284);
    }
    // Bottom bar
    AeloRPDraw::primary(this, getChild<LLButton>("capture"), mStill ? "Take picture" : mAngle == 24 ? "Record again" : "Record 360\xC2\xB0 turn");
    if (getChildView("cancel")->getVisible()) AeloRPDraw::outlined(this, getChild<LLButton>("cancel"), "Stop");
    AeloRPDraw::outlined(this, getChild<LLButton>("photo_studio"), "Photo Studio");
    auto* use = getChild<LLButton>("use");
    if (use->getEnabled() && mDone) AeloRPDraw::primary(this, use, "Use this turn");
    else AeloRPDraw::outlined(this, use, mDone ? "Use this turn" : "Done");
}
void Capture::draw()
{
    if (mSession != gAgent.getSessionID()) { closeFloater(); return; }
    if(isMinimized()) { LLFloater::draw(); return; }
    const auto now = LLFrameTimer::getElapsedSeconds();
    if (mRetryAt > 0. && now >= mRetryAt && !mCapturing) { mRetryAt = 0.; prepare(mMannequin); }
    if (mWaitingTextures && mReady && !mCapturing)
    {
        const int pending = mRenderer.texturesPending();
        if (pending == 0 || now >= mWaitUntil) start(true);
        else status(llformat("Waiting for %d texture%s to finish loading, then recording\xE2\x80\xA6", pending, pending == 1 ? "" : "s"));
    }
    if (mDroppedAnimation.notNull() && isAgentAvatarValid())
    {
        if (mDroppedActiveAt <= 0. && gAgentAvatarp->isMotionActive(mDroppedAnimation)) mDroppedActiveAt = now;
        if (mDroppedActiveAt > 0. && now - mDroppedActiveAt > .8)
        {
            const bool posed = mRig.captureLivePose();
            const auto name = mDroppedName;
            stopDropped();
            if (posed)
            {
                mPose = static_cast<int>(Motion::MyPose); mMotion = Motion::MyPose; mPhase = 0.f; mRenderer.invalidate();
                status(utf8str_truncate(name, 48) + " is in. Take the picture, or drop another pose.");
            }
            else status("Your avatar isn't ready yet. Drop the pose again in a moment.");
        }
        else if (now - mDroppedAt > 12.)
        {
            stopDropped();
            status("That animation didn't load. Try another one, or wear a pose and choose My pose.");
        }
    }
    tick();
    place();
    drawChrome();
    LLFloater::draw();
    drawLabels();
}
}
