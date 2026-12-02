// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llrpoutfitcapture.h"
#include "llaurexarlv.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llagent.h"
#include "llanimationstates.h"
#include "llappearancemgr.h"
#include "llbase64.h"
#include "llbutton.h"
#include "llcallbacklist.h"
#include "llfocusmgr.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llvoavatarself.h"
#include "llviewerjointattachment.h"
#include "llinventorymodel.h"
#include "llviewerinventory.h"
#include "llwindow.h"
#include "workqueue.h"
#include <array>

namespace RPOutfitCards
{
namespace
{
class Stage final : public LLPanel
{
public:
    Stage(const Params& p, Capture& owner) : LLPanel(p), mOwner(owner) {}
    void draw() override
    {
        // The latest picture of you, fitted 3:4 into the stage.
        if (auto* picture = mOwner.preview(); picture && mOwner.canPreview())
        {
            const S32 W = getRect().getWidth(), H = getRect().getHeight();
            S32 h = H - 8, w = h * 3 / 4;
            if (w > W - 8) { w = W - 8; h = w * 4 / 3; }
            const F32 blend = mOwner.previewBlend();
            if (auto* before = mOwner.previewBefore(); before && blend < 1.f)
                gl_draw_scaled_image((W - w) / 2, (H - h) / 2, w, h, before);
            gl_draw_scaled_image((W - w) / 2, (H - h) / 2, w, h, picture, LLColor4::white % blend);
        }
        LLPanel::draw();
    }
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
    Capture& mOwner; S32 mX=0,mY=0;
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
// Chip rows: label and the value each chip sets.
struct Chip { const char* label; int value; };
const std::array<Chip, 4> backgrounds{{{"Studio", 2}, {"Solid", 1}, {"Clear", 3}, {"Grid", 0}}};
// Which way the camera looks at you, in degrees around you (the "light_" row).
const std::array<Chip, 4> facings{{{"Front", 0}, {"Turned", 35}, {"Side", 90}, {"Back", 180}}};
// Built-in Second Life animations, played only on your own screen.
const std::array<Chip, 6> poses{{{"Standing", 0}, {"Wave", 8}, {"Walking", 9}, {"Peace", 4}, {"Blow kiss", 5}, {"My pose", 6}}};
LLUUID poseAnimation(int value)
{
    switch (value)
    {
    case 8: return ANIM_AGENT_HELLO;
    case 9: return ANIM_AGENT_WALK;
    case 4: return ANIM_AGENT_PEACE;
    case 5: return ANIM_AGENT_BLOW_KISS;
    default: return LLUUID::null;
    }
}
// The moment of a moving pose that reads best in a still: the hand up for the
// wave, mid-stride for the walk. Seconds after the pose starts.
F32 poseMoment(int value) { return value == 8 ? .9f : value == 9 ? .45f : value == 4 ? 1.f : value == 5 ? .8f : 0.f; }
const std::array<Chip, 3> qualities{{{"Draft", 256}, {"Balanced", 384}, {"High", 768}}};
AeloAvatarPhoto::Backdrop backdropFor(int value)
{
    using AeloAvatarPhoto::Backdrop;
    return value == 3 ? Backdrop::Clear : value == 1 ? Backdrop::Solid : value == 0 ? Backdrop::Grid : Backdrop::Studio;
}
// While a picture is taken every animation on you holds still.
LLAnimPauseRequest& freeze()
{
    static LLAnimPauseRequest value;
    return value;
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
Capture::~Capture() { freeze() = nullptr; }
LLViewerTexture* Capture::preview() const { return mPreview.get(); }
F32 Capture::previewBlend() const
{
    if (mPreviewBefore.isNull()) return 1.f;
    const F32 t = llclamp(F32((LLFrameTimer::getElapsedSeconds() - mPreviewAt) / llmax(.05, mPreviewFade)), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}
bool Capture::moving() const
{
    // The stage inside this window holds the mouse while you drag to turn.
    const auto* capture = dynamic_cast<LLView*>(gFocusMgr.getMouseCapture());
    const bool dragging = capture && (capture == this || capture->hasAncestor(this));
    return dragging || mPlaying.notNull() || mDroppedActiveAt > 0.;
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
    stopPose();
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
void Capture::playPose()
{
    stopPose();
    mPoseAt = LLFrameTimer::getElapsedSeconds();
    mPlaying = poseAnimation(mPose);
    if (mPlaying.notNull() && isAgentAvatarValid()) gAgentAvatarp->startMotion(mPlaying);
    mPreviewDirty = true;
}
void Capture::stopPose()
{
    if (mPlaying.notNull() && isAgentAvatarValid()) gAgentAvatarp->stopMotion(mPlaying, true);
    mPlaying.setNull();
}
bool Capture::postBuild()
{
    auto* holder = getChild<LLPanel>("stage_holder");
    LLPanel::Params p; p.name = "live_avatar"; p.rect = holder->getLocalRect(); p.follows.flags = FOLLOWS_ALL;
    holder->addChild(new Stage(p, *this));
    const auto bind = [this](const std::string& name, auto callback)
    { getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); }); };
    bind("seg_you", [this] { prepare(); });
    // Only your real avatar can be drawn exactly as Second Life draws it.
    getChildView("seg_mannequin")->setVisible(false);
    bind("refresh", [this] { prepare(); });
    bind("capture", [this] { start(); });
    bind("cancel", [this] { cancel(); status("Recording stopped. Nothing was saved."); });
    bind("photo_studio", [this]
    {
        closeFloater(); LLFloaterReg::showInstance("aelo_photo_studio");
    });
    bind("likeness", [this] { mLikeness = !mLikeness; });
    bind("use", [this]
    {
        if(!mDone) { closeFloater(); return; }
        if (mAngle != 24 || mCapturing || mPoster.isNull()) return;
        const auto callback = mDone; callback(mSpin, mPoster); closeFloater();
    });
    for (std::size_t i = 0; i < backgrounds.size(); ++i)
        bind(std::string("bg_") + std::to_string(i), [this, i] { cancel(); mBackground = backgrounds[i].value; mPreviewDirty = true; });
    for (std::size_t i = 0; i < facings.size(); ++i)
        bind(std::string("light_") + std::to_string(i), [this, i] { cancel(); mFacing = facings[i].value; mYaw = F32(mFacing); mPreviewDirty = true; });
    for (std::size_t i = 0; i < poses.size(); ++i)
        bind(std::string("pose_") + std::to_string(i), [this, i]
        {
            cancel();
            stopDropped();
            mPose = poses[i].value;
            playPose();
            if (mPose == 6) status("Your current pose in-world is used. Strike a pose, or drop one from your inventory.");
        });
    for (std::size_t i = 0; i < qualities.size(); ++i)
        bind(std::string("quality_") + std::to_string(i), [this, i] { if (!mCapturing) mQuality = qualities[i].value; });
    return true;
}
void Capture::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key); mSession = gAgent.getSessionID(); mFolder = key.asUUID();
    mLikeness = false; mYaw = F32(mFacing); mPitch = 4.f; mZoom = 1.f;
    prepare();
}
void Capture::status(const std::string& text) { mStatus = text; getChild<LLTextBox>("status")->setText(text); }
void Capture::cancel()
{
    ++mTicket; mCapturing = mEncoding = mShooting = false; mSpin = LLSD(); mPoster = nullptr; mAngle = 0;
    freeze() = nullptr;
}
void Capture::onClose(bool quitting)
{
    cancel(); stopPose(); stopDropped();
    mStudio.reset(); mPreview = nullptr; mPreviewBefore = nullptr; mReady = false; mDone = {};
    LLFloater::onClose(quitting);
}

void Capture::prepare()
{
    cancel(); mReady = false; mPreviewDirty = true;
    std::string why;
    if (!AeloAvatarPhoto::available(&why)) { status(why + " Choose Reload my look to try again."); return; }
    const auto current = LLAppearanceMgr::instance().getBaseOutfitUUID();
    if (mFolder.notNull() && current != mFolder)
    { status("Wear this saved outfit first, then choose Reload my look. The recorder shows what you're wearing now."); return; }
    // Everything you wear has to be attached before it shows.
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t links;
    gInventory.collectDescendents(LLAppearanceMgr::instance().getCOF(), folders, links, LLInventoryModel::EXCLUDE_TRASH);
    U32 worn = 0, attached = 0;
    for (const auto& link : links) if (link && link->getType() == LLAssetType::AT_OBJECT) ++worn;
    for (const auto& [point, attachment] : gAgentAvatarp->mAttachmentPoints)
        if (attachment) attached += U32(attachment->mAttachedObjects.size());
    if (attached < worn) status(llformat("%u of your worn items are still attaching; they appear as they arrive.", worn - attached));
    if (!mStudio) mStudio = std::make_unique<AeloAvatarPhoto::Studio>();
    else mStudio->reframe();
    mReady = mStudio->open();
    if (!mReady) { mStudio.reset(); status("Your look can't be pictured right now. Choose Reload my look to try again."); return; }
    playPose();
    if (attached >= worn)
        status("Your look \xC2\xB7 drag to turn, scroll to zoom.");
}
AeloAvatarPhoto::View Capture::view(S32 width, S32 height, int angle) const
{
    AeloAvatarPhoto::View v;
    v.yaw = mYaw + angle * 15.f; v.pitch = mPitch; v.zoom = mZoom; v.width = width; v.height = height;
    return v;
}
LLPointer<LLImageRaw> Capture::finish(const LLPointer<LLImageRaw>& clear) const
{
    const auto c = AeloRPDraw::colors();
    const LLColor4 tone = mBackground == 1 ? c.surface : mBackground == 0 ? LLColor4(.13f, .14f, .17f, 1.f) : LLColor4(.30f, .31f, .36f, 1.f);
    return AeloAvatarPhoto::onBackdrop(clear, backdropFor(mBackground), tone);
}
void Capture::refreshPreview()
{
    if (!canPreview() || !mStudio || mShooting) return;
    // While you drag or a pose plays, smaller pictures come often so the motion
    // flows; the full-size one follows as soon as everything is still.
    const bool dragging = moving();
    auto raw = dragging ? AeloAvatarPhoto::shoot(view(240, 320)) : AeloAvatarPhoto::shoot(view(300, 400));
    if (raw.isNull()) return;
    raw = finish(raw);
    // Local textures need a power-of-two size; the stage draws it back at 3:4.
    LLPointer<LLImageRaw> square = new LLImageRaw(raw->getData(), static_cast<U16>(raw->getWidth()), static_cast<U16>(raw->getHeight()), raw->getComponents());
    if (!square->scale(512, 512) || square->isBufferInvalid()) return;
    // The old picture stays underneath while the new one dissolves in, over
    // most of the time until the next one, so moving poses never jump.
    const F64 clock = LLFrameTimer::getElapsedSeconds();
    mPreviewFade = llclamp(clock - mPreviewAt, .03, .35);
    mPreviewBefore = mPreview;
    mPreviewAt = clock;
    mPreview = LLViewerTextureManager::getLocalTexture(square.get(), false);
    mPreviewDirty = dragging;
}
void Capture::start()
{
    if (!mReady || mCapturing || !mStudio) return;
    if(AurexaRLV::active()) { status("Recording is unavailable while RLV restrictions are active.");return; }
    if (!mStill && !mLikeness)
    { status("Switch on Include my avatar's likeness to record yourself."); return; }
    cancel();
    mSpin["version"] = 1; mSpin["likeness_consent"] = true; mSpin["frames"] = LLSD::emptyArray();
    mSpin["subject"] = "self";
    mWidth = mQuality;
    if(mWidth!=256&&mWidth!=384&&mWidth!=768)mWidth=384;
    mHeight=mWidth*4/3;
    // A moving pose starts over, so the picture is taken at its best moment.
    if (mPlaying.notNull()) playPose();
    mCapturing = true;
    mReadySince = LLFrameTimer::getElapsedSeconds();
    status(mStill ? "Taking your picture\xE2\x80\xA6" : "Recording your 360\xC2\xB0 turn\xE2\x80\xA6 Nothing is uploaded from here.");
}
void Capture::orbit(S32 dx,S32 dy)
{
    if (mCapturing) return;
    mYaw -= dx * .6f; mPitch = llclamp(mPitch + dy * .3f, -30.f, 60.f); mPreviewDirty = true;
}
void Capture::zoom(S32 clicks)
{
    if (mCapturing) return;
    mZoom = llclamp(mZoom * (clicks < 0 ? 1.15f : 1.f / 1.15f), .8f, 3.f); mPreviewDirty = true;
}
void Capture::shootNext()
{
    mShooting = false;
    if (!mCapturing || mEncoding || !mStudio) return;
    if(AurexaRLV::active()) { cancel();status("Recording stopped because RLV restrictions changed.");return; }
    // Wait until your attachments have fully loaded: no broken textures or missing pieces.
    if (!AeloAvatarPhoto::texturesReady(mReadySince)) { status("Loading your attachmentsâ¦"); return; }
    if (freeze().isNull() && isAgentAvatarValid()) freeze() = gAgentAvatarp->requestPause();
    auto clear = AeloAvatarPhoto::shoot(view(mWidth, mHeight, mStill ? 0 : mAngle));
    if (clear.isNull()) { cancel(); status("The picture couldn't be taken. Try again, or use Photo Studio."); return; }
    auto raw = finish(clear);
    if (mStill)
    {
        // One picture is all an outfit needs.
        mCapturing = false; freeze() = nullptr;
        mPoster = raw;
        const auto callback = mDone;
        LLSD info;
        info["pose"] = mPose;
        info["background"] = mBackground;
        info["facing"] = mFacing;
        if (callback) callback(info, raw);
        closeFloater();
        return;
    }
    const auto main=LL::WorkQueue::getInstance("mainloop"), worker=LL::WorkQueue::getInstance("General");
    if (!main || !worker) { cancel(); status("Recording is unavailable right now. Try again later."); return; }
    const auto ticket=mTicket; const auto handle=getHandle();
    const bool transparent=backdropFor(mBackground)==AeloAvatarPhoto::Backdrop::Clear;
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
            self->mCapturing=false; freeze() = nullptr;
            self->status(self->mDone ? "Your 360\xC2\xB0 turn is recorded. Choose Use this turn to add it to your look." :
                "Your 360\xC2\xB0 turn is recorded.");
        }
    });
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
    put("seg_you", LLRect(x0, H - 92, x1, H - 128));
    put("refresh", LLRect(x0, H - 134, x0 + 150, H - 156));
    row("bg_", backgrounds.size(), H - 194);
    row("light_", facings.size(), H - 258);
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
    getChildView("cancel")->setVisible(mCapturing && !mStill);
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
    const auto stage = getChild<LLView>("stage_holder")->getRect();
    AurexaProfileDraw::rounded(stage, 12.f, c.text % .07f, c.text % .02f);
}
void Capture::drawLabels()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const LLColor4 glass(0.f, 0.f, 0.f, .45f);
    // Header
    AeloRPDraw::icon("path:3,8 3,19 21,19 21,8 16.5,8 15,5 9,5 7.5,8 3,8|c12,13,3.5", LLRect(16, H - 16, 36, H - 36), c.text);
    AeloRPDraw::text("Record your look", 44, H - 26, c.text, true, 260, 0, false);
    AeloRPDraw::text("Exactly as Second Life draws you \xC2\xB7 nothing uploads from here", 44 + AeloRPDraw::textWidth("Record your look", true, false) + 14, H - 26, c.muted, false, W - 400);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
    // Stage overlays
    const auto stage = getChild<LLView>("stage_holder")->getRect();
    if (!mReady || mPreview.isNull())
    {
        AeloRPDraw::text(mReady ? "Getting your look ready\xE2\x80\xA6" : "Your look isn't showing yet", stage.getCenterX(), stage.getCenterY() + 12, c.text, true, stage.getWidth() - 40, 1, false);
        AeloRPDraw::text(mReady ? "This takes a moment." : "Choose Reload my look to try again.", stage.getCenterX(), stage.getCenterY() - 12, c.muted, false, stage.getWidth() - 40, 1);
    }
    {
        const std::string chip = mCapturing ? (mStill ? std::string("Taking picture") : llformat("Recording %d of 24", mAngle)) : mAngle == 24 ? std::string("360\xC2\xB0 turn recorded") :
            mReady ? std::string("Live \xC2\xB7 you, as you look now") : std::string("Loading");
        const S32 w = AeloRPDraw::textWidth(chip, true) + 34;
        const LLRect pill(stage.mLeft + 12, stage.mTop - 12, stage.mLeft + 12 + w, stage.mTop - 38);
        const bool live = mReady || mCapturing;
        const LLColor4 red(1.f, .23f, .19f, .2f);
        AurexaProfileDraw::rounded(pill, 13.f, live ? red : glass, live ? red : glass);
        AurexaProfileDraw::ellipse(LLRect(pill.mLeft + 10, pill.getCenterY() + 4, pill.mLeft + 18, pill.getCenterY() - 4), live ? LLColor4(1.f, .42f, .38f, 1.f) : c.muted);
        AeloRPDraw::text(chip, pill.mLeft + 24, pill.getCenterY(), live ? LLColor4(1.f, .62f, .6f, 1.f) : LLColor4::white, true, w - 28);
    }
    if (mCapturing && !mStill)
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
    AeloRPDraw::wash(this, getChild<LLButton>("seg_you"), true, 10.f);
    {
        const auto& b = getChild<LLButton>("seg_you")->getRect();
        AeloRPDraw::text("You, as you look now", b.getCenterX(), b.getCenterY(), c.text, true, b.getWidth(), 1);
    }
    {
        auto* refresh = getChild<LLButton>("refresh");
        const auto& b = refresh->getRect();
        AeloRPDraw::text("Reload my look", b.mLeft, b.getCenterY(), AeloRPDraw::hovered(this, refresh) ? c.text : c.accent, false, b.getWidth());
    }
    heading("BACKGROUND", H - 178); chips("bg_", backgrounds, mBackground);
    heading("ANGLE", H - 242); chips("light_", facings, mFacing);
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
        AeloRPDraw::text("The camera circles you and records", x0, H - 518, c.muted, false, 284);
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
    if (mDroppedAnimation.notNull() && isAgentAvatarValid())
    {
        if (mDroppedActiveAt <= 0. && gAgentAvatarp->isMotionActive(mDroppedAnimation))
        {
            mDroppedActiveAt = now;
            mPose = 6; mPreviewDirty = true;
            status(utf8str_truncate(mDroppedName, 48) + " is in. Take the picture, or drop another pose.");
        }
        else if (mDroppedActiveAt <= 0. && now - mDroppedAt > 12.)
        {
            stopDropped();
            status("That animation didn't load. Try another one, or strike a pose and choose My pose.");
        }
    }
    // A moving pose that has finished starts again, so it keeps showing.
    if (mPlaying.notNull() && !mCapturing && isAgentAvatarValid() && now - mPoseAt > .5 && !gAgentAvatarp->isMotionActive(mPlaying)) playPose();
    // Pictures are taken from idle, never inside drawing.
    const auto handle = getHandle();
    const auto ticket = mTicket;
    if (mCapturing && !mShooting && !mEncoding && (mAngle > 0 || now - mPoseAt >= poseMoment(mPose)))
    {
        mShooting = true;
        doOnIdleOneTime([handle, ticket]
        {
            if (auto* self = dynamic_cast<Capture*>(handle.get()); self && self->mTicket == ticket) self->shootNext();
        });
    }
    else if (canPreview() && !mShooting && now >= mNextPreview)
    {
        // Moving poses refresh a few times a second; a still one only when something changes.
        const bool motion = moving();
        if (mPreviewDirty || motion || now - mNextPreview > 1.5)
        {
            // Six small pictures a second while things move, crossfaded.
            mNextPreview = now + (motion ? .05 : .5); // cheap to draw now: about 20 a second while moving
            mShooting = true;
            doOnIdleOneTime([handle]
            {
                if (auto* self = dynamic_cast<Capture*>(handle.get())) { self->mShooting = false; self->refreshPreview(); }
            });
        }
    }
    place();
    drawChrome();
    LLFloater::draw();
    drawLabels();
}
}
