// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloaccessorymotion.h"

#include "llaeloappearance.h"
#include "llaelochainpreview.h"
#include "llaeloflycam.h"
#include "llaeloinventoryframe.h"
#include "llaeloweather.h"
#include "llagent.h"
#include "llaurexacomponents.h"
#include "llaurexaglass.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llaelomotionshare.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewerjoystick.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llwindow.h"

#include <algorithm>
#include <cmath>
#include <tuple>

namespace
{
namespace Motion = AeloAccessoryMotion;
namespace Draw = AurexaProfileDraw;

constexpr S32 panelWidth = 356, edge = 16, footHeight = 92, tabHeight = 34;
constexpr const char* gemNames[] = {"Emerald", "Ruby", "Sapphire"};
const char* kindIcons[AeloHair::kinds] = {
    "path:5,3 4.5,8 5.5,14 5,21|10,3 10.6,9 9.6,15 10,21|15,3 14.5,9 15.5,15 15,21|20,3 20.6,8 19.6,14 20,19",
    "path:5,3 5.6,8 8,13 8,21|9,3 9.6,8 13,13 13,21|13,3 13.6,8 18,13 18,20",
    "path:c12,12,9|8,9 10,7.8 12,9 14,10.2 16,9|6.5,13 8.5,11.8 10.5,13 12.5,14.2 14.5,13 17,13|9,17 10.5,15.8 12,17 13.5,18 15,17",
    "path:7,3 10,4.5 9.5,7.5 5.5,9 4.8,12 8,13.5 10,15.5 8.5,18 6,19.5 7,21|16,3 19,4.5 18.5,7.5 14.5,9 13.8,12 17,13.5 19,15.5 17.5,18 15,19.5 16,21",
    "path:7.5,3 5.5,6.5 9.5,12 5.5,17 8,21|7.5,3 9.5,6.5 5.5,12 9.5,17 7,21|16.5,3 14.5,6.5 18.5,12 14.5,17 17,21|16.5,3 18.5,6.5 14.5,12 18.5,17 16,21"
};

const char* fabricIcons[AeloCloth::fabrics] = {
    "path:4,7 7,5 10,7 13,9 16,7 20,5|4,12.5 7,10.5 10,12.5 13,14.5 16,12.5 20,10.5|4,18 7,16 10,18 13,20 16,18 20,16",
    "path:8,4 5,20|12,4 12,20|16,4 19,20|8,4 16,4|5,20 8.5,21 12,20 15.5,21 19,20",
    "path:5,5 19,5 19,19 5,19 5,5|5,10 10,5|5,15 15,5|5,19 19,5|10,19 19,10|15,19 19,15",
    "path:7,4 9,6.5 15,6.5 17,4 20,8 18,12 20,18 15,20 12,18.5 9,20 4,18 6,12 4,8 7,4",
    "path:5,4 8.5,8 12,4 15.5,8 19,4|5,10 8.5,14 12,10 15.5,14 19,10|5,16 8.5,20 12,16 15.5,20 19,16"
};

const LLFontGL* font(const char* size, bool bold = false)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}
void write(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color,
           LLFontGL::HAlign align = LLFontGL::LEFT, S32 room = S32_MAX)
{
    if (value.empty() || room <= 0) return;
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW,
        S32_MAX, room, nullptr, true);
}
// Up to two lines, broken between words.
void write2(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color, S32 room)
{
    if (f->getWidth(value) <= room) { write(f, value, x, y, color, LLFontGL::LEFT, room); return; }
    std::size_t cut = 0;
    for (std::size_t at = value.find(' '); at != std::string::npos; at = value.find(' ', at + 1))
    {
        if (f->getWidth(value.substr(0, at)) > room) break;
        cut = at;
    }
    if (!cut) { write(f, value, x, y, color, LLFontGL::LEFT, room); return; }
    write(f, value.substr(0, cut), x, y + 8, color, LLFontGL::LEFT, room);
    write(f, value.substr(cut + 1), x, y - 7, color, LLFontGL::LEFT, room);
}
std::string percent(F32 value) { return llformat("%d%%", S32(std::lround(value))); }
// A line of any thickness through points i = 0 to count - 1.
template<class At> void line(S32 count, const At& at, F32 half, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i + 1 < count; ++i)
    {
        const LLVector2 a = at(i), b = at(i + 1);
        LLVector2 way = b - a;
        const F32 size = way.length();
        if (size < .01f) continue;
        way *= half / size;
        const LLVector2 side(-way.mV[1], way.mV[0]);
        const LLVector2 p = a + side, q = a - side, r = b + side, s = b - side;
        gGL.vertex2f(p.mV[0], p.mV[1]); gGL.vertex2f(q.mV[0], q.mV[1]); gGL.vertex2f(r.mV[0], r.mV[1]);
        gGL.vertex2f(r.mV[0], r.mV[1]); gGL.vertex2f(q.mV[0], q.mV[1]); gGL.vertex2f(s.mV[0], s.mV[1]);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
void outline(const LLRect& box, const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gl_rect_2d(box.mLeft, box.mTop, box.mRight, box.mTop - 1, color);
    gl_rect_2d(box.mLeft, box.mBottom + 1, box.mRight, box.mBottom, color);
    gl_rect_2d(box.mLeft, box.mTop, box.mLeft + 1, box.mBottom, color);
    gl_rect_2d(box.mRight - 1, box.mTop, box.mRight, box.mBottom, color);
}
const char* compass(F32 degrees)
{
    static const char* names[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
    return names[S32(std::fmod(degrees + 22.5f + 360.f, 360.f) / 45.f) % 8];
}
bool isJewelry(std::string name)
{
    LLStringUtil::toLower(name);
    for (const char* term : {"necklace", "pendant", "chain", "choker", "collar", "cuban", "tennis", "pearls", "earring", "rosary"})
        if (name.find(term) != std::string::npos) return true;
    return false;
}
bool calm() { return AeloAppearance::tokens.reduceMotion; }
F32 eased(F32 low, F32 high, F32 v) { return AeloHair::smooth(low, high, v); }
}

bool LLFloaterAeloAccessoryMotion::postBuild()
{
    auto* stage = getChild<LLPanel>("stage");
    mPreview = LLPanelAeloChainPreview::create(stage->getLocalRect());
    if (!mPreview) return false;
    stage->addChild(mPreview);
    mPreview->setLive(false);
    return true;
}

void LLFloaterAeloAccessoryMotion::onOpen(const LLSD& key)
{
    const bool again = !mDrafts.empty();
    if (!again)
    {
        mChanged.clear();
        mSuggested = {};
        mSaid.clear();
        mMode = "stop";
        mLast = 0.;
        mYaw = .25f;
        mPitch = .04f;
        mZoom = 1.f;
    }
    refreshItems(true);
    if (key.isString())
    {
        const std::string tab = key.asString();
        if (tab == "hair") mTab = Hair;
        else if (tab == "clothes") mTab = Clothes;
        else if (tab == "wind") mTab = Wind;
        else if (tab == "jewelry") mTab = Jewelry;
    }
    if (key.isUUID() && key.asUUID().notNull())
        if (const auto* one = item(key.asUUID()))
        {
            if (!one->problem(one->type()) && !mDrafts.count(one->id)) add(one->id, one->type());
            mTab = Tab(mDrafts.count(one->id) ? mDrafts[one->id].type() : one->type());
            mPicked[mTab] = one->id;
        }
    if (mTab != Wind) suggest(mTab);
    mFramed = {};
}

void LLFloaterAeloAccessoryMotion::onClose(bool app_quitting)
{
    Motion::endPreview();
    mDrafts.clear();
    mChanged.clear();
    mGlides.clear();
    mItems.clear();
    mHits.clear();
    mDrag = {};
    mAdding = mOrbiting = mPulling = mLining = mPainting = false;
    if (!app_quitting)
    {
        giveBack();
        if (mPreview) mPreview->restart();
    }
    LLAeloScrollFloater::onClose(app_quitting);
}

// ---- The list --------------------------------------------------------------

const Motion::Item* LLFloaterAeloAccessoryMotion::item(const LLUUID& id) const
{
    for (const auto& one : mItems) if (one.id == id) return &one;
    return nullptr;
}

std::vector<const Motion::Item*> LLFloaterAeloAccessoryMotion::listed(Motion::Type type) const
{
    std::vector<const Motion::Item*> result;
    for (const auto& one : mItems)
    {
        const auto draft = mDrafts.find(one.id);
        if (draft != mDrafts.end() && draft->second.type() == type) result.push_back(&one);
    }
    return result;
}

void LLFloaterAeloAccessoryMotion::refreshItems(bool)
{
    mRefreshAt = LLFrameTimer::getTotalSeconds() + 1.5;
    mItems = Motion::worn();
    // Whatever you saved before is on the list as soon as you wear it.
    for (const auto& one : mItems)
    {
        if (!mDrafts.count(one.id) && Motion::hasProfile(one.id)) mDrafts[one.id] = Motion::load(one.id);
        const auto draft = mDrafts.find(one.id);
        if (draft == mDrafts.end()) continue;
        // Hair starts as the kind Aelo found.
        auto& hair = draft->second.strands;
        if (draft->second.hair && hair.kind < 0)
        {
            const auto found = Motion::hair(one.id);
            if (found.ready) hair = AeloHair::nature(found.kind).usual;
        }
        auto& sheet = draft->second.sheet;
        if (draft->second.cloth && sheet.fabric < 0)
        {
            const auto found = Motion::cloth(one.id);
            if (found.ready) sheet = AeloCloth::nature(found.fabric).usual;
        }
        Motion::preview(one.id, draft->second);
    }
    for (S32 tab = 0; tab < Wind; ++tab)
    {
        const auto list = listed(typeOf(Tab(tab)));
        const bool known = std::any_of(list.begin(), list.end(), [&](const auto* one) { return one->id == mPicked[tab]; });
        if (!known) mPicked[tab] = list.empty() ? LLUUID::null : list.front()->id;
    }
}

// The first time a page opens with nothing on it, start with what is clearly
// jewelry, hair or a skirt, so there is something to see.
void LLFloaterAeloAccessoryMotion::suggest(Tab tab)
{
    if (tab == Wind || mSuggested[tab]) return;
    mSuggested[tab] = true;
    const auto type = typeOf(tab);
    if (!listed(type).empty()) return;
    S32 count = 0;
    for (const auto& one : mItems)
    {
        if (count >= 4 || one.problem(type) || Motion::isSample(one.id) || mDrafts.count(one.id)) continue;
        if (one.type() != type || (tab == Jewelry && !isJewelry(one.name))) continue;
        add(one.id, type);
        ++count;
    }
    const auto list = listed(type);
    if (!list.empty()) mPicked[tab] = list.front()->id;
}

void LLFloaterAeloAccessoryMotion::add(const LLUUID& id, Motion::Type type)
{
    auto& draft = mDrafts[id];
    draft = Motion::load(id);
    draft.hair = type == Motion::Type::Hair;
    draft.cloth = type == Motion::Type::Clothes;
    draft.settings.enabled = true;
    mPicked[S32(type)] = id;
    touched(id);
}

void LLFloaterAeloAccessoryMotion::remove(const LLUUID& id)
{
    Motion::forget(id);
    mDrafts.erase(id);
    mChanged.erase(id);
    mSaid = "Taken off the list. It stays as fitted.";
    refreshItems(false);
}

void LLFloaterAeloAccessoryMotion::touched(const LLUUID& id)
{
    mChanged.insert(id);
    mSaid.clear();
    Motion::preview(id, mDrafts[id]);
}

void LLFloaterAeloAccessoryMotion::save()
{
    if (mTab == Wind) return;
    bool every = true, any = false;
    for (const auto* one : listed(typeOf(mTab)))
    {
        if (mTab != Jewelry && one->id != mPicked[mTab]) continue;
        any = true;
        if (Motion::save(one->id, mDrafts[one->id])) mChanged.erase(one->id);
        else every = false;
    }
    if (!any) return;
    mSaid = !every ? "Could not save. Check that you are still wearing it, then try again."
        : mTab == Clothes ? std::string("Saved for this. Only you see clothes move for now.")
        : (mTab == Hair ? "Saved for this hair. " : "Saved for everything on your list. ") + AeloMotionShare::status();
}

void LLFloaterAeloAccessoryMotion::reset()
{
    mSaid.clear();
    if (mTab == Wind)
    {
        for (const char* key : {"AeloMotionWindFollow", "AeloMotionWind", "AeloMotionWindStrength", "AeloMotionWindGusts",
                                "AeloMotionWindHair", "AeloMotionWindJewelry", "AeloMotionWindClothes", "AeloMotionRainHeavy"})
            if (auto control = gSavedSettings.getControl(key)) control->resetToDefault(true);
        return;
    }
    const auto draft = mDrafts.find(mPicked[mTab]);
    if (mTab == Jewelry)
        for (const char* key : {"AeloMotionLayers", "AeloMotionLayerGap"})
            if (auto control = gSavedSettings.getControl(key)) control->resetToDefault(true);
    if (draft == mDrafts.end()) return;
    Motion::Profile fresh;
    fresh.hair = draft->second.hair;
    fresh.cloth = draft->second.cloth;
    fresh.gem = draft->second.gem;
    if (fresh.cloth)
    {
        const auto found = Motion::cloth(draft->first);
        if (found.ready) fresh.sheet = AeloCloth::nature(found.fabric).usual;
    }
    if (fresh.hair)
    {
        const auto found = Motion::hair(draft->first);
        if (found.ready) fresh.strands = AeloHair::nature(found.kind).usual;
    }
    draft->second = fresh;
    touched(draft->first);
}

// ---- The stage -------------------------------------------------------------

bool LLFloaterAeloAccessoryMotion::cameraFree() const
{
    return gViewerWindow && gAgent.getRegion() && isAgentAvatarValid() && gAgentAvatarp->isBuilt()
        && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE && !AeloFlycam::active()
        && !gAgentCamera.cameraCustomizeAvatar() && !LLViewerJoystick::instance().getOverrideCamera();
}

// Puts the camera where what you are working on fills the stage.
void LLFloaterAeloAccessoryMotion::frame(bool glide)
{
    LLVector3 centre;
    F32 height = .6f;
    if (!cameraFree() || mStage.getWidth() < 40 || mStage.getHeight() < 40 || !Motion::subject(mTab == Wind ? Motion::Type::Hair : typeOf(mTab), centre, height)) return;
    if (!mTaken)
    {
        mBefore = gAgentCamera.capturePhotoView();
        mStood = gAgent.getPositionGlobal();
        mTaken = true;
        if (gAgentCamera.getCameraMode() != CAMERA_MODE_THIRD_PERSON) gAgentCamera.changeCameraToThirdPerson(false, false);
    }
    LLRect seen;
    localRectToScreen(mStage, &seen);
    mFramed = mStage;
    mSeen = seen;
    const LLRect view = gViewerWindow->getWorldViewRectScaled();
    const F32 wide = F32(llmax(1, view.getWidth())), tall = F32(llmax(1, view.getHeight()));
    const F32 half = std::tan(llclamp(LLViewerCamera::getInstance()->getView(), .1f, 2.6f) * .5f);
    const F32 room = llmax(height / (F32(seen.getHeight()) / tall), .64f / (F32(seen.getWidth()) / wide) * (tall / wide));
    const F32 distance = llclamp(room / (2.f * half) * mZoom, .35f, 8.f);

    LLVector3 facing = gAgent.getFrameAgent().getAtAxis();
    facing.mV[VZ] = 0.f;
    if (facing.normalize() < .01f) facing = LLVector3::x_axis;
    // From the camera to you.
    const LLVector3 out = (facing * std::cos(mPitch) + LLVector3::z_axis * std::sin(mPitch)) * LLQuaternion(mYaw, LLVector3::z_axis);
    const LLVector3 look = -out;
    LLVector3 left = LLVector3::z_axis % look;
    left.normalize();
    const LLVector3 up = look % left;
    const F32 aside = F32(seen.getCenterX() - view.getCenterX()) / (tall * .5f) * half * distance;
    const F32 above = F32(seen.getCenterY() - view.getCenterY()) / (tall * .5f) * half * distance;
    const LLVector3 focus = centre + left * aside - up * above;
    gAgentCamera.setFocusOnAvatar(false, false);
    gAgentCamera.setCameraPosAndFocusGlobal(gAgent.getPosGlobalFromAgent(focus + out * distance),
        gAgent.getPosGlobalFromAgent(focus), gAgent.getID());
    if (!glide) gAgentCamera.stopCameraAnimation();
}

void LLFloaterAeloAccessoryMotion::giveBack()
{
    if (!mTaken) return;
    mTaken = false;
    if (!cameraFree()) return;
    // Where you looked from no longer fits once you have walked away.
    const bool stayed = (gAgent.getPositionGlobal() - mStood).length() < 1.;
    if (!stayed || !gAgentCamera.restorePhotoView(mBefore)) gAgentCamera.setFocusOnAvatar(true, true, false);
}

void LLFloaterAeloAccessoryMotion::ray(S32 x, S32 y, LLVector3& from, LLVector3& way) const
{
    S32 sx = 0, sy = 0;
    localPointToScreen(x, y, &sx, &sy);
    from = LLViewerCamera::getInstance()->getOrigin();
    way = gViewerWindow->mouseDirectionGlobal(sx, sy);
}

// What the buttons under the stage do to you, without moving you.
void LLFloaterAeloAccessoryMotion::advance()
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    const F32 seconds = mLast > 0. ? F32(llclamp(now - mLast, 0., .1)) : 0.f;
    mLast = now;
    mTime += seconds;
    mStep = seconds;
    Motion::Play to;
    if (calm()) mMode = "stop";
    if (mMode == "walk")
    {
        const F32 p = mTime * 5.6f;
        to.up = .016f * std::sin(p * 2.f) - .004f;
        to.side = .018f * std::sin(p);
        to.turn = .10f * std::sin(p);
        to.lean = .022f * std::sin(p);
    }
    else if (mMode == "turn")
    {
        const F32 p = std::fmod(mTime, 4.2f);
        to.turn = 1.35f * (eased(.2f, .75f, p) - 2.f * eased(1.5f, 2.3f, p) + eased(3.1f, 3.7f, p));
    }
    else if (mMode == "dance")
    {
        const F32 p = mTime * 4.1f;
        to.side = .04f * std::sin(p);
        to.up = .022f * std::abs(std::sin(p)) - .01f;
        to.turn = .42f * std::sin(p * .5f) + .12f * std::sin(p);
        to.lean = .11f * std::sin(p + .5f);
    }
    const F32 follow = 1.f - std::exp(-seconds * 13.f);
    mMoves.side += (to.side - mMoves.side) * follow;
    mMoves.up += (to.up - mMoves.up) * follow;
    mMoves.lean += (to.lean - mMoves.lean) * follow;
    mMoves.turn += (to.turn - mMoves.turn) * follow;
    Motion::play(mMoves);

    if (calm()) mPast.fill(AeloWeather::air().strength);
    mPastOwed += calm() ? 0.f : seconds;
    while (mPastOwed > .06f)
    {
        mPastOwed -= .06f;
        std::rotate(mPast.begin(), mPast.begin() + 1, mPast.end());
        mPast.back() = AeloWeather::air().strength;
    }
}

// ---- Painting --------------------------------------------------------------

void LLFloaterAeloAccessoryMotion::hit(LLRect box, std::function<void()> click)
{
    if (mClipping) box.intersectWith(mClip);
    if (box.isValid() && box.getHeight() > 4) mHits.push_back({box, std::move(click), {}});
}
void LLFloaterAeloAccessoryMotion::drag(LLRect box, std::function<void(S32, S32)> move)
{
    if (mClipping) box.intersectWith(mClip);
    if (box.isValid() && box.getHeight() > 4) mHits.push_back({box, {}, std::move(move)});
}
bool LLFloaterAeloAccessoryMotion::over(const LLRect& box) const
{
    return !mDrag && box.pointInRect(mMouseX, mMouseY) && (!mClipping || mClip.pointInRect(mMouseX, mMouseY));
}

S32 LLFloaterAeloAccessoryMotion::slider(S32 y, const std::string& label, const std::string& value, F32 at,
                                         std::function<void(F32)> put, bool usable)
{
    const auto c = AeloRPDraw::colors();
    const F32 alpha = usable ? 1.f : .42f;
    const S32 left = mBody.mLeft + 132, right = mBody.mRight - 54, middle = y - 17;
    at = llclamp(at, 0.f, 1.f);
    write(font("Medium"), label, mBody.mLeft, middle, c.text % alpha, LLFontGL::LEFT, left - mBody.mLeft - 8);
    write(font("Medium"), value, mBody.mRight, middle, c.muted % alpha, LLFontGL::RIGHT, 52);
    const LLRect track(left, middle + 10, right, middle - 10);
    const bool held = mDrag && mFromY <= middle + 14 && mFromY >= middle - 14 && mFromX >= left - 8 && mFromX <= right + 8;
    const F32 x = F32(left) + 6.f + at * F32(right - left - 12);
    if (const auto paper = AurexaGlass::isoline(this))
        AeloNativePremium::Isoline::track(track, true, x, held, held || over(track) ? 1.f : 0.f, *paper, alpha);
    else
    {
        const LLRect rail(left, middle + 2, right, middle - 2);
        AeloRPDraw::rounded(rail, 2.f, c.track % alpha, c.track % alpha);
        AeloRPDraw::rounded(LLRect(left, middle + 2, S32(x), middle - 2), 2.f, c.accent % alpha, c.accent % alpha);
        const S32 size = held ? 8 : 7;
        Draw::ellipse(LLRect(S32(x) - size - 1, middle + size + 1, S32(x) + size + 1, middle - size - 1), c.text % (.2f * alpha));
        Draw::ellipse(LLRect(S32(x) - size, middle + size, S32(x) + size, middle - size), usable ? LLColor4::white : Draw::mix(c.surface, LLColor4::white, .4f));
    }
    if (usable)
        drag(LLRect(left - 6, middle + 14, right + 6, middle - 14), [left, right, put](S32 mx, S32)
        {
            put(llclamp(F32(mx - left - 6) / F32(llmax(1, right - left - 12)), 0.f, 1.f));
        });
    return y - 34;
}

F32 LLFloaterAeloAccessoryMotion::glide(const std::string& key, F32 to)
{
    const auto [it, fresh] = mGlides.try_emplace(key, to);
    if (calm()) it->second = to;
    else if (!fresh) it->second += (to - it->second) * (1.f - std::exp(-mStep * 16.f));
    return it->second;
}

void LLFloaterAeloAccessoryMotion::knob(const LLRect& track, const std::string& key, bool on)
{
    AeloRPDraw::toggle(track, glide(key, on ? 1.f : 0.f));
}

S32 LLFloaterAeloAccessoryMotion::toggle(S32 y, const std::string& label, bool on, std::function<void()> flip)
{
    const auto c = AeloRPDraw::colors();
    const LLRect row(mBody.mLeft - 8, y, mBody.mRight + 8, y - 36);
    if (over(row)) AeloRPDraw::rounded(row, 8.f, c.text % .05f, c.text % .05f);
    write(font("Medium", true), label, mBody.mLeft, row.getCenterY(), c.text, LLFontGL::LEFT, mBody.getWidth() - 56);
    knob(LLRect(mBody.mRight - 40, row.getCenterY() + 11, mBody.mRight, row.getCenterY() - 11), label, on);
    hit(row, std::move(flip));
    return y - 38;
}

bool LLFloaterAeloAccessoryMotion::chip(const LLRect& box, const std::string& label, bool on, std::function<void()> click)
{
    // These stand on the world, so they carry their own ground.
    const auto c = AeloRPDraw::colors();
    const bool hot = over(box);
    const F32 lit = glide("chip " + label, on ? 1.f : 0.f), warm = glide("over " + label, hot ? 1.f : 0.f);
    const LLColor4 face = Draw::mix(Draw::mix(c.surface, c.hover, warm) % .92f, c.accent, lit);
    AeloRPDraw::rounded(box, 8.f, face, face);
    write(font("Medium", on), label, box.getCenterX(), box.getCenterY(), on ? c.on : c.text, LLFontGL::HCENTER, box.getWidth() - 8);
    hit(box, std::move(click));
    return hot;
}

// The window around the opening. Its own frame, in whatever theme, is drawn
// as four strips so that the world shows through the stage.
void LLFloaterAeloAccessoryMotion::drawFrame()
{
    if (!mLive) { LLFloater::draw(); return; }
    LLRect outer = getLocalRect();
    outer.stretch(80);
    const LLRect strips[] = {
        {outer.mLeft, outer.mTop, outer.mRight, mStage.mTop},
        {outer.mLeft, mStage.mBottom, outer.mRight, outer.mBottom},
        {outer.mLeft, mStage.mTop, mStage.mLeft, mStage.mBottom},
        {mStage.mRight, mStage.mTop, outer.mRight, mStage.mBottom}
    };
    for (const auto& strip : strips)
    {
        LLLocalClipRect clip(strip);
        LLFloater::draw();
    }
}

// Lines in world, as they lie on the stage.
void LLFloaterAeloAccessoryMotion::drawLines(const std::vector<std::vector<LLVector3>>& lines, F32 half, const LLColor4& color)
{
    const auto* camera = LLViewerCamera::getInstance();
    LLRect screen;
    localRectToScreen(getLocalRect(), &screen);
    for (const auto& one : lines)
    {
        std::vector<LLVector2> points;
        for (const auto& at : one)
        {
            LLCoordGL on;
            if (!camera->projectPosAgentToScreen(at, on, false)) break;
            points.emplace_back(F32(on.mX - screen.mLeft), F32(on.mY - screen.mBottom));
        }
        line(S32(points.size()), [&](S32 i) { return points[i]; }, half, color);
    }
}

bool LLFloaterAeloAccessoryMotion::nearLine(S32 x, S32 y) const
{
    if (!mLive || mTab != Clothes || mPicked[Clothes].isNull() || !mStage.pointInRect(x, y)) return false;
    const auto draft = mDrafts.find(mPicked[Clothes]);
    if (draft == mDrafts.end() || !draft->second.settings.enabled || draft->second.sheet.fabric < 0) return false;
    const auto* camera = LLViewerCamera::getInstance();
    LLRect screen;
    localRectToScreen(getLocalRect(), &screen);
    const LLVector2 mouse{F32(x), F32(y)};
    for (const auto& one : Motion::startLine(mPicked[Clothes]))
    {
        LLCoordGL a, b;
        if (!camera->projectPosAgentToScreen(one.front(), a, false) || !camera->projectPosAgentToScreen(one.back(), b, false)) continue;
        const LLVector2 from(F32(a.mX - screen.mLeft), F32(a.mY - screen.mBottom)), to(F32(b.mX - screen.mLeft), F32(b.mY - screen.mBottom));
        const LLVector2 step = to - from, off = mouse - from;
        const F32 size = step * step, along = size > .01f ? llclamp((off * step) / size, 0.f, 1.f) : 0.f;
        if ((off - step * along).length() < 7.f) return true;
    }
    return false;
}

void LLFloaterAeloAccessoryMotion::moveLine(S32 x, S32 y)
{
    LLVector3 from, way;
    ray(x, y, from, way);
    F32 to = 0.f;
    const LLUUID id = mPicked[Clothes];
    if (!mDrafts.count(id) || !Motion::heightAt(id, from, way, to)) return;
    mDrafts[id].sheet.line = std::round(llclamp(to, 0.f, 80.f));
    touched(id);
}

bool LLFloaterAeloAccessoryMotion::paint(S32 x, S32 y, bool first)
{
    const LLUUID id = mPicked[Clothes];
    const auto draft = mDrafts.find(id);
    if (draft == mDrafts.end() || !draft->second.cloth || mBrush == NoBrush) return false;
    LLVector3 from, way;
    ray(x, y, from, way);
    AeloCloth::Spot spot;
    if (!Motion::surfaceAt(id, from, way, spot.at)) return false;
    spot.size = mBrushSize;
    spot.much = mBrush == Loosen ? 1.f : mBrush == Hold ? -1.f : 0.f;
    auto& all = draft->second.sheet.paint;
    if (!first && !all.empty() && AeloHair::length(all.back().at - spot.at) < spot.size * .3f) return true;
    if (all.empty() && mBrush == Erase) return true;
    // What lies wholly under the new dab no longer counts.
    all.erase(std::remove_if(all.begin(), all.end(), [&spot](const AeloCloth::Spot& old)
    {
        return AeloHair::length(old.at - spot.at) + old.size < spot.size * .67f;
    }), all.end());
    if (all.size() >= AeloCloth::mostSpots) all.erase(all.begin());
    all.push_back(spot);
    touched(id);
    return true;
}

void LLFloaterAeloAccessoryMotion::drawFeel()
{
    const auto c = AeloRPDraw::colors();
    const auto* camera = LLViewerCamera::getInstance();
    LLRect screen;
    localRectToScreen(getLocalRect(), &screen);
    const auto spots = [&](const std::vector<Motion::Feel>& all, F32 half, bool under)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        for (const auto& one : all)
        {
            LLCoordGL on;
            if (!camera->projectPosAgentToScreen(one.at, on, false)) continue;
            const F32 x = F32(on.mX - screen.mLeft), y = F32(on.mY - screen.mBottom), r = half * (.75f + .5f * one.free);
            gGL.color4fv((under ? c.surface % .8f : Draw::mix(c.text, c.accent, one.free) % (.45f + .55f * one.free)).mV);
            for (S32 k = 0; k < 8; ++k)
            {
                const F32 a = F32(k) * F_PI_BY_TWO * .5f, b = a + F_PI_BY_TWO * .5f;
                gGL.vertex2f(x, y);
                gGL.vertex2f(x + std::cos(a) * r, y + std::sin(a) * r);
                gGL.vertex2f(x + std::cos(b) * r, y + std::sin(b) * r);
            }
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    };
    const auto all = Motion::feel(mPicked[Clothes], camera->getOrigin());
    spots(all, 4.4f, true);
    spots(all, 3.f, false);
    if (!mStage.pointInRect(mMouseX, mMouseY) || !isAgentAvatarValid()) return;
    // The brush, as large as it paints at the wearer.
    const F32 away = llmax(.1f, dist_vec(camera->getOrigin(), gAgentAvatarp->getPositionAgent()));
    const F32 r = llclamp(mBrushSize / (away * std::tan(camera->getView() * .5f)) * F32(gViewerWindow->getWorldViewHeightScaled()) * .5f, 5.f, 300.f);
    const auto ring = [&](S32 i) { const F32 a = F32(i) * F_TWO_PI / 48.f; return LLVector2(F32(mMouseX) + std::cos(a) * r, F32(mMouseY) + std::sin(a) * r); };
    line(49, ring, 1.8f, c.surface % .7f);
    line(49, ring, .9f, mBrush == Loosen ? c.accent : c.text);
}

void LLFloaterAeloAccessoryMotion::drawStage()
{
    const auto c = AeloRPDraw::colors();
    outline(mStage, c.text % .22f);
    LLLocalClipRect clip(mStage);
    if (mLive && mTab == Clothes && mPicked[Clothes].notNull())
    {
        if (mNet) drawLines(Motion::net(mPicked[Clothes]), .6f, c.accent % .55f);
        if (mBrush != NoBrush) drawFeel();
        // Below this line it moves. Drag it.
        const bool near0 = mLining || (!hasMouseCapture() && nearLine(mMouseX, mMouseY));
        const auto start = Motion::startLine(mPicked[Clothes]);
        if (mBrush == NoBrush)
        {
            drawLines(start, near0 ? 3.2f : 2.4f, c.surface % .75f);
            drawLines(start, near0 ? 2.f : 1.2f, c.accent);
        }
    }
    if (mLive && mStrands && mTab == Hair)
    {
        const auto* camera = LLViewerCamera::getInstance();
        LLRect screen;
        localRectToScreen(getLocalRect(), &screen);
        for (const auto& strand : Motion::strands())
        {
            std::vector<LLVector2> points;
            for (const auto& at : strand)
            {
                LLCoordGL on;
                if (!camera->projectPosAgentToScreen(at, on, false)) break;
                points.emplace_back(F32(on.mX - screen.mLeft), F32(on.mY - screen.mBottom));
            }
            line(S32(points.size()), [&](S32 i) { return points[i]; }, .8f, c.accent % .9f);
        }
    }

    std::string found;
    if (mTab == Hair)
    {
        if (mPicked[Hair].notNull() && mDrafts.count(mPicked[Hair]) && mDrafts[mPicked[Hair]].settings.enabled)
        {
            const auto hair = Motion::hair(mPicked[Hair]);
            const auto& nature = AeloHair::nature(hair.kind);
            if (!hair.problem.empty()) found = hair.problem;
            else if (!hair.ready) found = "Finding the strands...";
            else if (hair.solid || !hair.pieces) found = "One solid piece, moving in sections";
            else found = llformat("%d %s found", hair.pieces, hair.pieces == 1 ? nature.one : nature.many);
        }
    }
    else if (mTab == Clothes)
    {
        if (mPicked[Clothes].notNull() && mDrafts.count(mPicked[Clothes]) && mDrafts[mPicked[Clothes]].settings.enabled)
        {
            const auto cloth = Motion::cloth(mPicked[Clothes]);
            if (!cloth.problem.empty()) found = cloth.problem;
            else if (!cloth.ready) found = "Finding what hangs loose...";
            else
            {
                static const char* names[AeloCloth::areas] = {"tails", "body", "sleeves", "hood", "strings", "pant legs"};
                if (cloth.cape) found = "A cape, from the shoulders down";
                else for (S32 i = 0; i < AeloCloth::areas; ++i) if (cloth.has[i]) found += (found.empty() ? "Moves: " : ", ") + std::string(names[i]);
            }
        }
    }
    else if (mTab == Jewelry)
    {
        S32 count = 0;
        for (const auto* one : listed(Motion::Type::Jewelry)) if (mDrafts[one->id].settings.enabled) ++count;
        if (count) found = llformat("%d moving", count);
    }
    if (!mLive) found = isAgentAvatarValid() ? "Practice necklace: the camera is busy" : "Practice necklace";
    const S32 top = mStage.mTop - 12;
    if (!found.empty())
    {
        const S32 taken = !mLive ? 0 : mTab == Hair ? 210 : mTab == Clothes ? 180 : 90; // the buttons beside it
        const S32 width = llmin(font("Medium")->getWidth(found) + 24, mStage.getWidth() - 24 - taken);
        const LLRect tag(mStage.mLeft + 12, top, mStage.mLeft + 12 + width, top - 28);
        AeloRPDraw::rounded(tag, 8.f, c.surface % .92f, c.surface % .92f);
        write(font("Medium"), found, tag.mLeft + 11, tag.getCenterY(), c.text, LLFontGL::LEFT, width - 20);
    }
    // Everything you can do to it sits along the bottom.
    struct Act { const char* mode; const char* label; };
    S32 x = mStage.mLeft + 12;
    const S32 low = mStage.mBottom + 44;
    for (const Act& act : {Act{"walk", "Walk"}, Act{"turn", "Turn"}, Act{"dance", "Dance"}, Act{"stop", "Stop"}})
    {
        const std::string mode = act.mode;
        chip(LLRect(x, low, x + 62, low - 32), act.label, mMode == mode, [this, mode]
        {
            mMode = mode;
            mTime = 0.f;
            if (mPreview) mPreview->play(mode);
        });
        x += 68;
    }
    chip(LLRect(x, low, x + 66, low - 32), "Nudge", false, [this]
    {
        Motion::nudge();
        if (mPreview) mPreview->nudge();
    });
    if (mLive)
    {
        S32 right = mStage.mRight - 12;
        chip(LLRect(right - 82, top, right, top - 28), "Frame me", false, [this]
        {
            mYaw = .25f;
            mPitch = .04f;
            mZoom = 1.f;
            frame(true);
        });
        right -= 90;
        if (mTab == Hair) chip(LLRect(right - 112, top, right, top - 28), "Show strands", mStrands, [this] { mStrands = !mStrands; });
        if (mTab == Clothes) chip(LLRect(right - 82, top, right, top - 28), "Show net", mNet, [this] { mNet = !mNet; });
    }
}

void LLFloaterAeloAccessoryMotion::drawTabs()
{
    const auto c = AeloRPDraw::colors();
    static const char* names[] = {"Jewelry", "Hair", "Clothes", "Wind"};
    const S32 left = mBody.mLeft, top = mStage.mTop, width = mBody.getWidth() / 4, base = top - tabHeight;
    const auto paper = AurexaGlass::isoline(this);
    const F32 from = F32(left) + F32(width) * glide("tab", F32(mTab));
    if (paper)
        AeloNativePremium::Isoline::shelf(F32(left), F32(mBody.mRight), F32(base) + 1.f, from + 6.f,
            from + F32(width) - 6.f, F32(tabHeight) - 3.f, 1.f, *paper, 1.f);
    else
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl_rect_2d(left, base + 1, mBody.mRight, base, c.rim);
        AeloRPDraw::rounded(LLRect(ll_round(from) + 14, base + 3, ll_round(from) + width - 14, base), 1.5f, c.accent, c.accent);
    }
    for (S32 i = 0; i < 4; ++i)
    {
        const LLRect box(left + width * i, top, left + width * (i + 1), base + 1);
        const bool on = mTab == i;
        if (!on && over(box)) AeloRPDraw::rounded(LLRect(box.mLeft + 8, box.mTop - 3, box.mRight - 8, box.mBottom + 4), 8.f, c.text % .06f, c.text % .06f);
        write(font("Medium", on), names[i], box.getCenterX(), box.getCenterY(), on || over(box) ? c.text : c.muted, LLFontGL::HCENTER);
        hit(box, [this, i]
        {
            if (mTab == i) return;
            const auto views = [](S32 tab) { return tab == Wind ? S32(Hair) : tab; };
            const bool same = views(mTab) == views(i);
            mTab = Tab(i);
            mAdding = false;
            mSaid.clear();
            suggest(mTab);
            if (mLive && !same) frame(true);
        });
    }
}

// What is on the list, each with its own switch, and what else you wear.
S32 LLFloaterAeloAccessoryMotion::drawList(S32 y)
{
    const auto c = AeloRPDraw::colors();
    const auto type = typeOf(mTab);
    const auto paper = AurexaGlass::isoline(this);
    const auto list = listed(type);
    for (const auto* one : list)
    {
        const LLUUID id = one->id;
        const bool picked = id == mPicked[mTab], on = mDrafts[id].settings.enabled;
        const LLRect row(mBody.mLeft - 8, y, mBody.mRight + 8, y - 36);
        if (paper) AeloNativePremium::Isoline::row(row, *paper, over(row) ? 1.f : 0.f, picked ? 1.f : 0.f, 1.f);
        else if (picked || over(row)) AeloRPDraw::rounded(row, 8.f, picked ? c.soft : c.text % .05f, picked ? c.soft : c.text % .05f);
        write(font("Medium", picked), one->name, mBody.mLeft + 4, row.getCenterY(), on ? c.text : c.muted, LLFontGL::LEFT, mBody.getWidth() - 88);
        hit(LLRect(row.mLeft, row.mTop, mBody.mRight - 76, row.mBottom), [this, id] { mPicked[mTab] = id; });
        const LLRect off(mBody.mRight - 74, row.getCenterY() + 12, mBody.mRight - 50, row.getCenterY() - 12);
        if (over(off)) Draw::ellipse(off, c.text % .12f);
        AeloRPDraw::icon("path:8,8 16,16|16,8 8,16", off, over(off) ? c.text : c.muted, 1.8f);
        hit(off, [this, id] { remove(id); });
        const LLRect track(mBody.mRight - 40, row.getCenterY() + 11, mBody.mRight, row.getCenterY() - 11);
        knob(track, id.asString(), on);
        hit(LLRect(track.mLeft - 4, row.mTop, row.mRight, row.mBottom), [this, id]
        {
            mPicked[mTab] = id;
            auto& draft = mDrafts[id];
            draft.settings.enabled = !draft.settings.enabled;
            touched(id);
        });
        y -= 38;
    }
    if (list.empty())
    {
        write(font("Medium"), mTab == Hair ? "No hair added yet." : mTab == Clothes ? "Add a coat, a dress, a hoodie, a skirt or pants." : "Nothing added yet.", mBody.mLeft, y - 16, c.muted);
        y -= 34;
    }
    const LLRect more(mBody.mLeft, y - 4, mBody.mRight, y - 38);
    const LLColor4 face = c.text % (mAdding || over(more) ? .11f : .06f);
    AeloRPDraw::rounded(more, 8.f, face, face);
    write(font("Medium", true), mAdding ? "Close" : "+ Add what you're wearing", more.getCenterX(), more.getCenterY(), c.text, LLFontGL::HCENTER);
    hit(more, [this] { mAdding = !mAdding; });
    y -= 46;
    if (!mAdding) return y;

    std::vector<const Motion::Item*> rest;
    for (const auto& one : mItems) if (!mDrafts.count(one.id) && !(mTab != Jewelry && Motion::isSample(one.id))) rest.push_back(&one);
    // What fits this page comes first, what cannot move comes last.
    std::stable_sort(rest.begin(), rest.end(), [type](const auto* a, const auto* b)
    {
        const auto order = [type](const auto* one) { return one->problem(type) ? 2 : one->type() == type ? 0 : 1; };
        return order(a) < order(b);
    });
    if (rest.empty())
    {
        write(font("Medium"), "Everything you wear is on a list already.", mBody.mLeft, y - 14, c.muted, LLFontGL::LEFT, mBody.getWidth());
        return y - 32;
    }
    for (const auto* one : rest)
    {
        const auto* problem = one->problem(type);
        const S32 tall = problem ? 42 : 32;
        const LLRect row(mBody.mLeft - 8, y, mBody.mRight + 8, y - tall);
        if (!problem)
        {
            if (over(row)) AeloRPDraw::rounded(row, 8.f, c.text % .07f, c.text % .07f);
            write(font("Medium"), one->name, mBody.mLeft + 4, row.getCenterY(), c.text, LLFontGL::LEFT, mBody.getWidth() - 36);
            write(font("Medium", true), "+", mBody.mRight - 8, row.getCenterY(), c.accent, LLFontGL::RIGHT);
            const LLUUID id = one->id;
            hit(row, [this, id, type]
            {
                add(id, type);
                mAdding = false;
                refreshItems(false);
            });
        }
        else
        {
            write(font("Medium"), one->name, mBody.mLeft + 4, y - 13, c.muted, LLFontGL::LEFT, mBody.getWidth() - 8);
            write(font("Small"), problem, mBody.mLeft + 4, y - 29, c.muted, LLFontGL::LEFT, mBody.getWidth() - 8);
        }
        y -= tall + 2;
    }
    return y - 6;
}

S32 LLFloaterAeloAccessoryMotion::drawJewelry(S32 y)
{
    const auto c = AeloRPDraw::colors();
    y = drawList(y) - 4;
    const bool apart = gSavedSettings.getBOOL("AeloMotionLayers");
    y = toggle(y, "Keep layers apart", apart, [apart] { gSavedSettings.setBOOL("AeloMotionLayers", !apart); });
    const F32 gap = llclamp(gSavedSettings.getF32("AeloMotionLayerGap"), 0.f, 6.f);
    y = slider(y, "Layer gap", llformat("%.1f mm", gap), gap / 6.f,
        [](F32 at) { gSavedSettings.setF32("AeloMotionLayerGap", std::round(at * 12.f) * .5f); }, apart) - 10;

    const LLUUID id = mPicked[Jewelry];
    const auto* one = item(id);
    const auto found = mDrafts.find(id);
    if (!one || found == mDrafts.end() || found->second.type() != Motion::Type::Jewelry) return y;
    const auto p = found->second;
    const bool on = p.settings.enabled, sample = Motion::isSample(id);
    write(font("Medium", true), one->name, mBody.mLeft, y - 12, c.text, LLFontGL::LEFT, mBody.getWidth());
    y -= 26;
    const auto set = [this, id](auto change)
    {
        return [this, id, change](F32 at) { change(mDrafts[id], at); touched(id); };
    };
    if (!sample)
        y = slider(y, "Held at the neck", percent(p.hold), p.hold / 70.f, set([](auto& d, F32 at) { d.hold = std::round(at * 70.f); }), on);
    y = slider(y, "Weight", llformat("%.0f g", p.settings.grams), (p.settings.grams - 5.f) / 75.f,
        set([](auto& d, F32 at) { d.settings.grams = std::round(5.f + at * 75.f); }), on);
    y = slider(y, "Flexibility", percent(p.settings.flexibility), p.settings.flexibility * .01f,
        set([](auto& d, F32 at) { d.settings.flexibility = std::round(at * 100.f); }), on);
    y = slider(y, "Settles", percent(p.settings.damping), p.settings.damping * .01f,
        set([](auto& d, F32 at) { d.settings.damping = std::round(at * 100.f); }), on);
    y = slider(y, "Speed", percent(p.speed), (p.speed - 50.f) / 150.f,
        set([](auto& d, F32 at) { d.speed = std::round(50.f + at * 150.f); }), on);
    y = slider(y, "Off the body", llformat("%.1f cm", p.clearance), (p.clearance + 6.f) / 18.f,
        set([](auto& d, F32 at) { d.clearance = std::round((at * 18.f - 6.f) * 2.f) * .5f; }), on);
    if (sample)
    {
        static const LLColor4 stones[] = {LLColor4(.03f, .66f, .46f, 1.f), LLColor4(.91f, .16f, .32f, 1.f), LLColor4(.29f, .44f, .96f, 1.f)};
        write(font("Medium"), "Stone", mBody.mLeft, y - 18, c.text);
        write(font("Medium"), gemNames[std::clamp(p.gem, 0, 2)], mBody.mRight, y - 18, c.muted, LLFontGL::RIGHT);
        for (S32 i = 0; i < 3; ++i)
        {
            LLRect gem(mBody.mLeft + 132 + i * 38, y - 2, mBody.mLeft + 164 + i * 38, y - 34);
            if (i == p.gem || over(gem)) Draw::ellipse(gem, c.text % (i == p.gem ? 1.f : .4f));
            hit(gem, [this, id, i] { mDrafts[id].gem = i; touched(id); });
            gem.stretch(-3);
            Draw::ellipse(gem, c.surface);
            gem.stretch(-2);
            Draw::ellipse(gem, Draw::mix(stones[i], LLColor4::black, .4f), stones[i]);
        }
        y -= 42;
    }
    return y;
}

S32 LLFloaterAeloAccessoryMotion::drawHair(S32 y)
{
    const auto c = AeloRPDraw::colors();
    y = drawList(y) - 2;
    const LLUUID id = mPicked[Hair];
    const auto found = mDrafts.find(id);
    if (!item(id) || found == mDrafts.end() || !found->second.hair) return y;
    const auto p = found->second;
    const bool on = p.settings.enabled, known = p.strands.kind >= 0;
    const auto paper = AurexaGlass::isoline(this);
    for (S32 i = 0; i < AeloHair::kinds; ++i)
    {
        const auto& nature = AeloHair::nature(AeloHair::Kind(i));
        const bool picked = p.strands.kind == i;
        const LLRect row(mBody.mLeft - 8, y, mBody.mRight + 8, y - 54);
        if (paper) AeloNativePremium::Isoline::row(row, *paper, over(row) ? 1.f : 0.f, picked ? 1.f : 0.f, 1.f);
        else if (picked || over(row)) AeloRPDraw::rounded(row, 10.f, picked ? c.soft : c.text % .05f, picked ? c.soft : c.text % .05f);
        AeloRPDraw::icon(kindIcons[i], LLRect(row.mLeft + 14, y - 14, row.mLeft + 40, y - 40), picked ? c.text : c.muted, i == 0 ? 2.8f : 1.6f);
        write(font("Medium", true), nature.name, row.mLeft + 54, y - 13, c.text);
        write2(font("Small"), nature.says, row.mLeft + 54, y - 35, c.muted, row.getWidth() - 64);
        hit(row, [this, id, i]
        {
            mDrafts[id].strands = AeloHair::nature(AeloHair::Kind(i)).usual;
            mDrafts[id].settings.enabled = true;
            touched(id);
        });
        y -= 56;
    }
    y -= 6;
    const auto put = [this, id](F32 AeloHair::Settings::* which)
    {
        return [this, id, which](F32 at) { mDrafts[id].strands.*which = std::round(at * 100.f); touched(id); };
    };
    const bool live = on && known;
    const auto& s = p.strands;
    y = slider(y, "Speed", percent(p.speed), (p.speed - 50.f) / 150.f,
        [this, id](F32 at) { mDrafts[id].speed = std::round(50.f + at * 150.f); touched(id); }, on);
    y = slider(y, "Held at the roots", percent(s.hold), s.hold * .01f, put(&AeloHair::Settings::hold), live);
    y = slider(y, "Weight", percent(s.weight), s.weight * .01f, put(&AeloHair::Settings::weight), live);
    y = slider(y, "Flexibility", percent(s.flex), s.flex * .01f, put(&AeloHair::Settings::flex), live);
    y = slider(y, "Settles", percent(s.settle), s.settle * .01f, put(&AeloHair::Settings::settle), live);
    y = slider(y, "Catches wind", percent(s.wind), s.wind * .01f, put(&AeloHair::Settings::wind), live);
    return y;
}

S32 LLFloaterAeloAccessoryMotion::drawClothes(S32 y)
{
    const auto c = AeloRPDraw::colors();
    y = drawList(y) - 2;
    const LLUUID id = mPicked[Clothes];
    const auto found = mDrafts.find(id);
    if (!item(id) || found == mDrafts.end() || !found->second.cloth) return y;
    const auto p = found->second;
    const bool on = p.settings.enabled, known = p.sheet.fabric >= 0;
    const auto paper = AurexaGlass::isoline(this);
    for (S32 i = 0; i < AeloCloth::fabrics; ++i)
    {
        const auto& nature = AeloCloth::nature(AeloCloth::Fabric(i));
        const bool picked = p.sheet.fabric == i;
        const LLRect row(mBody.mLeft - 8, y, mBody.mRight + 8, y - 54);
        if (paper) AeloNativePremium::Isoline::row(row, *paper, over(row) ? 1.f : 0.f, picked ? 1.f : 0.f, 1.f);
        else if (picked || over(row)) AeloRPDraw::rounded(row, 10.f, picked ? c.soft : c.text % .05f, picked ? c.soft : c.text % .05f);
        AeloRPDraw::icon(fabricIcons[i], LLRect(row.mLeft + 14, y - 14, row.mLeft + 40, y - 40), picked ? c.text : c.muted, 1.6f);
        write(font("Medium", true), nature.name, row.mLeft + 54, y - 13, c.text);
        write2(font("Small"), nature.says, row.mLeft + 54, y - 35, c.muted, row.getWidth() - 64);
        hit(row, [this, id, i]
        {
            // Where it starts and how far off the body is about the cut.
            auto& sheet = mDrafts[id].sheet;
            const auto before = sheet;
            sheet = AeloCloth::nature(AeloCloth::Fabric(i)).usual;
            sheet.line = before.line;
            sheet.off = before.off;
            sheet.areas = before.areas;
            sheet.paint = before.paint;
            sheet.flow = before.flow;
            sheet.from = before.from;
            mDrafts[id].settings.enabled = true;
            touched(id);
        });
        y -= 56;
    }
    y -= 6;
    const auto put = [this, id](F32 AeloCloth::Settings::* which)
    {
        return [this, id, which](F32 at) { mDrafts[id].sheet.*which = std::round(at * 100.f); touched(id); };
    };
    const bool live = on && known;
    const auto& s = p.sheet;
    const auto title = [&](const char* name, const std::string& says)
    {
        y -= 4;
        write(font("Medium", true), name, mBody.mLeft, y - 12, c.text);
        write(font("Small"), says, mBody.mRight, y - 12, c.muted, LLFontGL::RIGHT, mBody.getWidth() - 110);
        y -= 28;
    };
    const auto row = [&](std::initializer_list<std::tuple<const char*, bool, std::function<void()>>> all)
    {
        const S32 count = S32(all.size()), gap = 6, wide = (mBody.getWidth() - gap * (count - 1)) / count;
        S32 x = mBody.mLeft;
        for (const auto& [label, picked, click] : all)
        {
            chip(LLRect(x, y, x + wide, y - 30), label, picked, click);
            x += wide + gap;
        }
        y -= 40;
    };
    // Which parts of it move, and how freely.
    const auto cloth = Motion::cloth(id);
    if (live && cloth.ready)
    {
        title("What moves", "50% is how it was made");
        // What it is made for, by itself: a skirt's tails or the legs of pants.
        const S32 part = cloth.has[AeloCloth::Tails] ? AeloCloth::Tails : AeloCloth::Legs;
        const auto all = [this, id, part](F32 alone, F32 rest)
        {
            return [this, id, part, alone, rest]
            {
                auto& areas = mDrafts[id].sheet.areas;
                areas.fill(rest);
                areas[part] = alone;
                touched(id);
            };
        };
        const auto is = [&](F32 alone, F32 rest)
        {
            for (S32 i = 0; i < AeloCloth::areas; ++i) if (s.areas[i] != (i == part ? alone : rest)) return false;
            return true;
        };
        if (cloth.has[part])
            row({{part == AeloCloth::Tails ? "Tails only" : "Legs only", is(50.f, 0.f), all(50.f, 0.f)}, {"Loose parts", is(50.f, 50.f), all(50.f, 50.f)}, {"All of it", is(80.f, 80.f), all(80.f, 80.f)}});
        else row({{"Loose parts", is(50.f, 50.f), all(50.f, 50.f)}, {"All of it", is(80.f, 80.f), all(80.f, 80.f)}});
        const bool pants = cloth.has[AeloCloth::Legs] && !cloth.has[AeloCloth::Tails] && !cloth.has[AeloCloth::Sleeves] && !cloth.has[AeloCloth::Hood];
        const char* const names[AeloCloth::areas] = {cloth.cape ? "Cape" : "Skirt and tails", pants ? "Seat and waist" : "Front and back", "Sleeves", "Hood and collar", "Strings", "Pant legs"};
        for (S32 i = 0; i < AeloCloth::areas; ++i)
        {
            if (!cloth.has[i]) continue;
            y = slider(y, names[i], s.areas[i] < .5f ? "Still" : percent(s.areas[i]), s.areas[i] * .01f, [this, id, i](F32 at)
            {
                F32 to = std::round(at * 100.f);
                if (std::abs(to - AeloCloth::usualArea) < 3.f) to = AeloCloth::usualArea;
                mDrafts[id].sheet.areas[i] = to;
                touched(id);
            });
        }
        title("Paint on it", s.paint.empty() ? "Nothing painted" : llformat("%d of %d dabs", S32(s.paint.size()), S32(AeloCloth::mostSpots)));
        const auto brush = [this](Brush which) { return [this, which] { mBrush = mBrush == which ? NoBrush : which; }; };
        row({{"Loosen", mBrush == Loosen, brush(Loosen)}, {"Hold still", mBrush == Hold, brush(Hold)}, {"Erase", mBrush == Erase, brush(Erase)},
            {"Clear", false, [this, id] { mDrafts[id].sheet.paint.clear(); touched(id); }}});
        if (mBrush != NoBrush)
            y = slider(y, "Brush size", llformat("%.0f cm", mBrushSize * 100.f), (mBrushSize - .03f) / .22f,
                [this](F32 at) { mBrushSize = .03f + std::round(at * 22.f) * .01f; });
        title("How it moves", AeloCloth::nature(AeloCloth::Fabric(s.fabric)).name);
    }
    // What the wind does with a skirt or a cape.
    if (live && cloth.ready && cloth.has[AeloCloth::Tails])
    {
        const F32 flow = s.flow < 0.f ? AeloCloth::flowOf(s, AeloCloth::nature(AeloCloth::Fabric(s.fabric)), [&] { AeloCloth::Net net; net.flow = cloth.cape ? cloth.flow * .01f : 0.f; return net; }()) * 100.f : s.flow;
        y = slider(y, "Flows in the wind", flow < .5f ? "Stays down" : percent(flow), flow * .01f, put(&AeloCloth::Settings::flow), live);
    }
    // Where it starts. Pants start at the waist.
    if (live && cloth.ready && (cloth.has[AeloCloth::Tails] || !cloth.has[AeloCloth::Legs]))
    {
        const auto from = [this, id](S32 which) { return [this, id, which] { mDrafts[id].sheet.from = which; touched(id); }; };
        title("Hangs from", s.from ? "Chosen by you" : cloth.cape ? "Found: the shoulders, like a cape" : "Found: the waist");
        row({{"Automatic", s.from == 0, from(0)}, {"Waist", s.from == 1, from(1)}, {"Shoulders", s.from == 2, from(2)}});
    }
    y = slider(y, "How far it swings", percent(s.amount), s.amount * .01f, put(&AeloCloth::Settings::amount), live);
    if (!cloth.ready || cloth.has[AeloCloth::Tails])
        y = slider(y, "Tails start at", s.line < .5f ? "Waist" : percent(s.line), s.line / 80.f,
            [this, id](F32 at) { mDrafts[id].sheet.line = std::round(at * 80.f); touched(id); }, live);
    y = slider(y, "Weight", percent(s.weight), s.weight * .01f, put(&AeloCloth::Settings::weight), live);
    y = slider(y, "Stiffness", percent(s.stiff), s.stiff * .01f, put(&AeloCloth::Settings::stiff), live);
    y = slider(y, "Settles", percent(s.settle), s.settle * .01f, put(&AeloCloth::Settings::settle), live);
    y = slider(y, "Catches wind", percent(s.wind), s.wind * .01f, put(&AeloCloth::Settings::wind), live);
    y = slider(y, "Off the body", llformat("%.1f cm", s.off), (s.off + 2.f) / 8.f,
        [this, id](F32 at) { mDrafts[id].sheet.off = std::round((at * 8.f - 2.f) * 4.f) * .25f; touched(id); }, live);
    y = slider(y, "Speed", percent(p.speed), (p.speed - 50.f) / 150.f,
        [this, id](F32 at) { mDrafts[id].speed = std::round(50.f + at * 150.f); touched(id); }, on);
    return y;
}

S32 LLFloaterAeloAccessoryMotion::drawWind(S32 y)
{
    const auto c = AeloRPDraw::colors();
    const bool follow = gSavedSettings.getBOOL("AeloMotionWindFollow");
    y = toggle(y, "Follow Aelo Weather", follow, [follow] { gSavedSettings.setBOOL("AeloMotionWindFollow", !follow); }) - 4;
    const std::string chosen = follow ? AeloWeather::chosen() : std::string();
    {
        const S32 gap = 8, wide = (mBody.getWidth() - gap * 2) / 3, tall = 58;
        S32 i = 0;
        for (const auto& look : AeloWeather::looks())
        {
            const S32 column = i % 3, row = i / 3;
            const LLRect box(mBody.mLeft + column * (wide + gap), y - row * (tall + gap), mBody.mLeft + column * (wide + gap) + wide, y - row * (tall + gap) - tall);
            const bool on = chosen == look.id;
            const F32 alpha = follow ? 1.f : .4f;
            const LLColor4 face = on ? c.soft : c.text % ((follow && over(box) ? .10f : .05f) * alpha);
            AeloRPDraw::rounded(box, 10.f, face, face);
            const LLColor4 ink = (on ? c.accent : c.text) % alpha;
            AeloRPDraw::icon(look.icon, LLRect(box.getCenterX() - 11, box.mTop - 8, box.getCenterX() + 11, box.mTop - 30), ink, 1.6f);
            write(font("Medium", on), look.name, box.getCenterX(), box.mBottom + 13, ink, LLFontGL::HCENTER, wide - 8);
            const std::string id = look.id;
            if (follow) hit(box, [id] { AeloWeather::choose(id); });
            ++i;
        }
        y -= (i + 2) / 3 * (tall + gap) + 4;
    }

    // The wind as a ridge, newest on the right.
    const auto& air = AeloWeather::air();
    {
        const LLRect box(mBody.mLeft, y, mBody.mRight, y - 66);
        AeloRPDraw::rounded(box, 8.f, c.text % .05f, c.text % .05f);
        write(font("Medium"), air.sheltered ? "Wind now, under a roof" : "Wind now", box.mLeft + 12, box.mTop - 15, c.muted);
        write(font("Medium", true), llformat("%.0f mph", air.wind.length() * 2.237f), box.mRight - 12, box.mTop - 15, c.text, LLFontGL::RIGHT);
        const S32 count = S32(mPast.size());
        for (S32 k = 3; k >= 0; --k)
            line(count, [&](S32 i)
            {
                const F32 v = llmin(1.25f, mPast[llmax(0, i - k * 2)]) * (1.f - F32(k) * .14f);
                return LLVector2(F32(box.mLeft + 8) + F32(i) / F32(count - 1) * F32(box.getWidth() - 16), F32(box.mBottom + 7) + v * 34.f);
            }, k ? .6f : 1.2f, c.text % (k ? .30f - F32(k) * .06f : 1.f));
        y -= 80;
    }

    // Where it comes from, how hard and how gusty. While it follows the
    // weather these are the weather's own.
    const std::string heading = follow ? "AeloWeatherWind" : "AeloMotionWind";
    const std::string strength = follow ? "AeloWeatherWindStrength" : "AeloMotionWindStrength";
    const std::string gusts = follow ? "AeloWeatherGusts" : "AeloMotionWindGusts";
    const auto wake = [follow] { if (follow) gSavedSettings.setBOOL("AeloWeatherEnabled", true); };
    {
        const F32 from = llclamp(gSavedSettings.getF32(heading), 0.f, 360.f);
        const S32 r = 40, cx = mBody.mLeft + r, cy = y - r;
        const LLRect dial(cx - r, cy + r, cx + r, cy - r);
        Draw::ellipse(dial, c.text % .07f);
        for (S32 i = 0; i < 4; ++i)
        {
            const F32 a = F32(i) * F_PI_BY_TWO;
            static const char* marks[] = {"N", "E", "S", "W"};
            write(font("Small", true), marks[i], cx + S32(std::sin(a) * (r - 10)), cy + S32(std::cos(a) * (r - 10)), c.muted, LLFontGL::HCENTER);
        }
        const F32 a = from * DEG_TO_RAD;
        const LLVector2 way(std::sin(a), std::cos(a)), side(way.mV[1], -way.mV[0]), at{F32(cx), F32(cy)};
        const LLVector2 tip = at + way * 17.f, tail = at - way * 17.f;
        const LLVector2 shaft[] = {tail, tip}, head[] = {tip - way * 7.f + side * 6.f, tip, tip - way * 7.f - side * 6.f};
        line(2, [&](S32 i) { return shaft[i]; }, 1.3f, c.accent);
        line(3, [&](S32 i) { return head[i]; }, 1.3f, c.accent);
        drag(dial, [cx, cy, heading, wake](S32 mx, S32 my)
        {
            F32 degrees = std::atan2(F32(mx - cx), F32(my - cy)) * RAD_TO_DEG;
            if (degrees < 0.f) degrees += 360.f;
            gSavedSettings.setF32(heading, std::round(degrees));
            wake();
        });
        write(font("Medium", true), "Direction", dial.mRight + 20, cy + 10, c.text);
        write(font("Medium"), llformat("From the %s, %d\xC2\xB0", compass(from), S32(from)), dial.mRight + 20, cy - 10, c.muted);
        y -= 2 * r + 12;
    }
    const auto put = [wake](const std::string& key) { return [wake, key](F32 at) { gSavedSettings.setF32(key, std::round(at * 100.f) * .01f); wake(); }; };
    const F32 hard = llclamp(gSavedSettings.getF32(strength), 0.f, 1.f), gusty = llclamp(gSavedSettings.getF32(gusts), 0.f, 1.f);
    y = slider(y, "Strength", percent(hard * 100.f), hard, put(strength));
    y = slider(y, "Gusts", percent(gusty * 100.f), gusty, put(gusts)) - 4;
    for (const auto& [label, key] : {std::pair<const char*, const char*>{"Moves hair", "AeloMotionWindHair"},
            {"Moves jewelry", "AeloMotionWindJewelry"}, {"Moves clothes", "AeloMotionWindClothes"}, {"Rain makes hair and clothes heavy", "AeloMotionRainHeavy"}})
    {
        const bool on = gSavedSettings.getBOOL(key);
        const std::string name = key;
        y = toggle(y, label, on, [name, on] { gSavedSettings.setBOOL(name, !on); });
    }
    return y;
}

// The end of every page: who else sees this.
S32 LLFloaterAeloAccessoryMotion::drawShared(S32 y)
{
    const auto c = AeloRPDraw::colors();
    y -= 14;
    gl_rect_2d(mBody.mLeft, y, mBody.mRight, y - 1, c.text % .10f);
    y -= 10;
    const bool mine = AeloMotionShare::sharing(), theirs = AeloMotionShare::showing();
    y = toggle(y, "Let others see my motion", mine, [mine] { gSavedSettings.setBOOL("AeloMotionShare", !mine); });
    write2(font("Small"), mTab == Clothes ? std::string("Hair and jewelry. Only you see clothes move for now.") : AeloMotionShare::status(), mBody.mLeft, y - 10, c.muted, mBody.getWidth());
    y -= 36;
    y = toggle(y, "Show other people's motion", theirs, [theirs] { gSavedSettings.setBOOL("AeloMotionOthers", !theirs); });
    const S32 most = llclamp(gSavedSettings.getS32("AeloMotionOthersMost"), 1, 16);
    y = slider(y, "People at once", llformat("%d", most), F32(most - 1) / 15.f,
        [](F32 at) { gSavedSettings.setS32("AeloMotionOthersMost", 1 + ll_round(at * 15.f)); }, theirs);
    write2(font("Small"), "Right-click somebody to turn off only their motion.", mBody.mLeft, y - 10, c.muted, mBody.getWidth());
    return y - 34;
}

void LLFloaterAeloAccessoryMotion::drawFoot()
{
    const auto c = AeloRPDraw::colors();
    const S32 bottom = mStage.mBottom, top = bottom + 36;
    std::string help = mSaid;
    if (help.empty())
    {
        if (calm()) help = "Reduce interface motion is on, so everything stays as fitted.";
        else if (mTab == Wind) help = gSavedSettings.getBOOL("AeloMotionWindFollow") ? "Uses the weather you set in Aelo Weather." : "Your own wind. Aelo Weather stays as it is.";
        else if (mTab == Hair) help = "Aelo picks the type for you. Drag your hair to pull it.";
        else if (mTab == Clothes && mBrush != NoBrush) help = mBrush == Loosen ? "Paint on your clothes where they should move more." : mBrush == Hold ? "Paint on your clothes where they should hold still." : "Paint over it to take earlier paint off.";
        else if (mTab == Clothes) help = "Drag the line on your clothes to choose where the movement starts, or pull the fabric.";
        else help = "Each one swings by itself and rests on the ones under it.";
    }
    write2(font("Small"), help, mBody.mLeft, top + 24, c.muted, mBody.getWidth());
    const bool wind = mTab == Wind;
    const LLRect again(mBody.mLeft, top, wind ? mBody.mRight : mBody.mLeft + 96, bottom);
    const LLColor4 face = c.text % (over(again) ? .12f : .07f);
    AeloRPDraw::rounded(again, 8.f, face, face);
    write(font("Medium", true), wind ? "Reset wind" : "Reset", again.getCenterX(), again.getCenterY(), c.text, LLFontGL::HCENTER);
    hit(again, [this] { reset(); });
    if (wind) return; // Wind is kept as you set it.
    const auto list = listed(typeOf(mTab));
    const bool waiting = std::any_of(list.begin(), list.end(), [this](const auto* one)
    {
        return mChanged.count(one->id) && (mTab == Jewelry || one->id == mPicked[mTab]);
    });
    const LLRect keep(again.mRight + 10, top, mBody.mRight, bottom);
    const LLColor4 fill = waiting ? (over(keep) ? Draw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.text % .07f;
    AeloRPDraw::rounded(keep, 8.f, fill, fill);
    write(font("Medium", true), list.empty() ? "Nothing to save" : !waiting ? "Saved" : mTab == Hair ? "Save for this hair" : mTab == Clothes ? "Save for this" : "Save all jewelry",
        keep.getCenterX(), keep.getCenterY(), waiting ? c.on : c.muted, LLFontGL::HCENTER);
    if (waiting) hit(keep, [this] { save(); });
}

void LLFloaterAeloAccessoryMotion::draw()
{
    clearScrollBars();
    mHits.clear();
    mClipping = false;
    if (isMinimized())
    {
        Motion::play({});
        if (mTaken) giveBack();
        mFramed = {};
        LLFloater::draw();
        return;
    }
    const F64 now = LLFrameTimer::getTotalSeconds();
    // The kind of a new hair is known within moments: do not make it wait.
    const auto waits = [this](Tab tab)
    {
        const auto picked = mDrafts.find(mPicked[tab]);
        return picked != mDrafts.end() && (tab == Hair ? picked->second.strands.kind : picked->second.sheet.fabric) < 0;
    };
    const bool finding = waits(Hair) || waits(Clothes);
    if (now >= mRefreshAt || (finding && now >= mRefreshAt - 1.3)) refreshItems(false);
    advance();
    if (!hasMouseCapture())
    {
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        if (!getLocalRect().pointInRect(x, y)) mMouseX = mMouseY = -1;
    }

    const LLRect room = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight()); // inside a theme's frame
    const S32 top = room.mTop - 10, low = room.mBottom + (AeloInventoryFrame::active() ? 4 : 16);
    mStage.set(room.mLeft + (AeloInventoryFrame::active() ? 4 : edge), top, room.mRight - panelWidth - edge, low);
    mBody.set(room.mRight - panelWidth + 12, top - tabHeight - 10, room.mRight - edge - 8, low + footHeight);
    auto* bust = getChild<LLPanel>("stage");
    if (bust->getRect() != mStage) bust->setShape(mStage);
    mLive = cameraFree();
    bust->setVisible(!mLive);
    if (mPreview && !mLive)
    {
        const auto one = mDrafts.find(mPicked[Jewelry]);
        mPreview->setMotionSettings(one == mDrafts.end() ? AeloChain::Settings() : one->second.settings);
        mPreview->setGem(one == mDrafts.end() ? 0 : one->second.gem);
    }
    // Frame again when the opening has moved, once you let go of it.
    if (mLive && !gFocusMgr.getMouseCapture())
    {
        LLRect seen;
        localRectToScreen(mStage, &seen);
        if (!mTaken || mFramed != mStage || mSeen != seen) frame(!mTaken || mFramed.isEmpty());
    }

    drawFrame();
    drawStage();
    drawTabs();
    {
        mClip.set(mBody.mLeft - 10, mBody.mTop + 4, mBody.mRight + 10, mBody.mBottom);
        LLLocalClipRect clip(mClip);
        mClipping = true;
        const S32 start = mBody.mTop + mScroll[mTab];
        const S32 end = drawShared(mTab == Jewelry ? drawJewelry(start) : mTab == Hair ? drawHair(start)
            : mTab == Clothes ? drawClothes(start) : drawWind(start));
        mMaxScroll = llmax(0, start - end + 8 - mBody.getHeight());
        mScroll[mTab] = llclamp(mScroll[mTab], 0, mMaxScroll);
        mClipping = false;
        scrollBar(mBody, mBody.mRight + 7, mMaxScroll, mScroll[mTab], AeloRPDraw::colors().text);
    }
    drawFoot();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// ---- Mouse -----------------------------------------------------------------

bool LLFloaterAeloAccessoryMotion::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    mMouseX = mFromX = x;
    mMouseY = mFromY = y;
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        bringToFront(x, y);
        if (it->drag)
        {
            mDrag = it->drag;
            gFocusMgr.setMouseCapture(this);
            mDrag(x, y);
        }
        else
        {
            const auto click = it->click; // It may rebuild the list it came from.
            click();
        }
        return true;
    }
    if (mLive && mStage.pointInRect(x, y))
    {
        bringToFront(x, y);
        LLVector3 from, way;
        ray(x, y, from, way);
        mPainting = mTab == Clothes && mBrush != NoBrush && paint(x, y, true);
        mLining = !mPainting && mBrush == NoBrush && nearLine(x, y);
        mPulling = !mPainting && (mTab != Clothes || mBrush == NoBrush) && !mLining && !calm() && Motion::grab(from, way, mTab == Hair || mTab == Wind, mTab == Clothes || mTab == Wind);
        mOrbiting = !mPulling && !mLining && !mPainting;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloAccessoryMotion::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    const S32 dx = x - mMouseX, dy = y - mMouseY;
    mMouseX = x;
    mMouseY = y;
    if (hasMouseCapture())
    {
        if (mDrag) mDrag(x, y);
        else if (mPainting) paint(x, y, false);
        else if (mLining) moveLine(x, y);
        else if (mPulling)
        {
            LLVector3 from, way;
            ray(x, y, from, way);
            Motion::pull(from, way);
        }
        else if (mOrbiting && (dx || dy))
        {
            mYaw = std::fmod(mYaw - F32(dx) * .008f, F_TWO_PI);
            mPitch = llclamp(mPitch - F32(dy) * .005f, -.6f, 1.1f);
            frame(false);
        }
        getWindow()->setCursor(mLining ? UI_CURSOR_SIZENS : mPainting ? UI_CURSOR_CROSS : mDrag ? UI_CURSOR_HAND : UI_CURSOR_TOOLGRAB);
        return true;
    }
    for (const auto& one : mHits)
        if (one.rect.pointInRect(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    if (mLive && mStage.pointInRect(x, y)) { getWindow()->setCursor(mTab == Clothes && mBrush != NoBrush ? UI_CURSOR_CROSS : nearLine(x, y) ? UI_CURSOR_SIZENS : UI_CURSOR_TOOLGRAB); return true; }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloAccessoryMotion::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleMouseUp(x, y, mask);
    if (hasMouseCapture())
    {
        gFocusMgr.setMouseCapture(nullptr); // onMouseCaptureLost lets go
        return true;
    }
    return LLAeloScrollFloater::handleMouseUp(x, y, mask);
}

void LLFloaterAeloAccessoryMotion::onMouseCaptureLost()
{
    mDrag = {};
    mOrbiting = mPulling = mLining = mPainting = false;
    Motion::release();
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloAccessoryMotion::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (isMinimized()) return LLFloater::handleScrollWheel(x, y, clicks);
    if (mLive && mStage.pointInRect(x, y))
    {
        mZoom = llclamp(mZoom * std::pow(1.12f, F32(clicks)), .35f, 3.f);
        frame(false);
    }
    else mScroll[mTab] = llclamp(mScroll[mTab] + clicks * 40, 0, mMaxScroll);
    return true;
}
