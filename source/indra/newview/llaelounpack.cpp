/** Unpacked: one window for everything objects hand you. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelounpack.h"
#include "llaeloinventoryframe.h"
#include "llaelomotion.h"
#include "llaurexaprofiledraw.h"
#include "llavatarnamecache.h"
#include "llfloateraurexarp.h" // AeloRPDraw: theme colours and drawing
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllocalcliprect.h"
#include "llnotifications.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llrptopbar.h"
#include "llscriptfloater.h"
#include "llstring.h"
#include "llui.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include <algorithm>
#include <cmath>

using namespace AeloUnpack;

namespace
{
// A parcel that has just landed cannot be answered by the click that was
// already on its way to whatever was underneath.
constexpr F64 settleSeconds = .45, flipSeconds = .34;

LLColor4 rgb(unsigned value, F32 alpha = 1.f)
{
    return LLColor4(F32(value >> 16 & 255u) / 255.f, F32(value >> 8 & 255u) / 255.f, F32(value & 255u) / 255.f, alpha);
}

const LLFontGL* face(const char* size)
{
    const auto* font = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::BOLD));
    return font ? font : LLFontGL::getFontSansSerifHuge();
}

void write(const LLFontGL* font, const std::string& text, F32 x, F32 y, const LLColor4& color, S32 width,
    LLFontGL::HAlign align = LLFontGL::LEFT)
{
    if (text.empty() || width <= 0 || color.mV[VALPHA] <= .004f) return;
    font->renderUTF8(text, 0, x, y, color, align, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW,
        S32_MAX, width, nullptr, true);
}

// Moves, turns and scales everything drawn while it exists, about one point.
// Widgets are in interface units and the matrix in pixels, so the point is
// converted first and this works at any interface scale.
class Turned
{
public:
    Turned(F32 pivotX, F32 pivotY, const Place& place)
    {
        const auto origin = gGL.getUITranslation();
        const auto scale = gGL.getUIScale();
        const F32 x = (origin.mV[VX] + pivotX) * scale.mV[VX], y = (origin.mV[VY] + pivotY) * scale.mV[VY];
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.translatef(x + place.x * scale.mV[VX], y + place.y * scale.mV[VY], 0.f);
        if (place.degrees != 0.f) gGL.rotatef(place.degrees, 0.f, 0.f, 1.f);
        gGL.scalef(place.scaleX, place.scaleY, 1.f);
        gGL.translatef(-x, -y, 0.f);
    }
    ~Turned()
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
    }
    Turned(const Turned&) = delete;
    Turned& operator=(const Turned&) = delete;
};

// A thin line with soft edges.
void hairline(const Line& line, F32 left, F32 bottom, const LLColor4& color)
{
    const S32 count = S32(line.size());
    if (count < 2) return;
    const auto clear = color % 0.f;
    for (const F32 side : {-.85f, .85f})
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i < count; ++i)
        {
            const auto& a = line[size_t(llmax(0, i - 1))];
            const auto& b = line[size_t(llmin(count - 1, i + 1))];
            const F32 dx = b.x - a.x, dy = b.y - a.y;
            const F32 length = llmax(.001f, std::sqrt(dx * dx + dy * dy));
            const F32 x = left + line[size_t(i)].x, y = bottom + line[size_t(i)].y;
            gGL.color4fv(color.mV);
            gGL.vertex2f(x, y);
            gGL.color4fv(clear.mV);
            gGL.vertex2f(x - dy * side / length, y + dx * side / length);
        }
        gGL.end();
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// What lies on the table throws a soft shadow.
void shadow(const LLRect& box, F32 radius, F32 alpha, S32 spread = 9, S32 fall = 6)
{
    if (alpha <= .01f) return;
    const LLColor4 dark(0.f, 0.f, 0.f, .08f * alpha);
    for (S32 i = 1; i <= 3; ++i)
    {
        LLRect shade(box);
        shade.stretch(i * spread / 3);
        shade.translate(0, -fall);
        AeloRPDraw::rounded(shade, radius + F32(i * spread) / 3.f, dark, dark);
    }
}

LLRect square(S32 centerX, S32 centerY, S32 size)
{
    return LLRect(centerX - size / 2, centerY + size / 2, centerX + size - size / 2, centerY + size / 2 - size);
}

std::string initialOf(const std::string& name)
{
    const LLWString letters = utf8str_to_wstring(name);
    for (const llwchar letter : letters)
    {
        if (letter == ' ' || letter == '\'' || letter == '"') continue;
        std::string initial = wstring_to_utf8str(LLWString(1, letter));
        LLStringUtil::toUpper(initial);
        return initial;
    }
    return "?";
}

constexpr const char* chevrons = "path:6,6 12,12 6,18|13,6 19,12 13,18";
constexpr const char* bagGlyph = "path:5,8 19,8 18,20 6,20 5,8|9,8 9,6.2 10,4.6 12,4 14,4.6 15,6.2 15,8";
constexpr const char* tick = "path:5,12.5 9.5,17 19,7.5";
constexpr const char* cross = "path:6,6 18,18|18,6 6,18";
}

LLFloaterAeloUnpack::LLFloaterAeloUnpack(const LLSD& key) : LLAeloScrollFloater(key)
{
}

bool LLFloaterAeloUnpack::postBuild()
{
    // Things arrive while you are typing or walking: the window never takes the keyboard.
    setAutoFocus(false);
    return true;
}

// static
bool LLFloaterAeloUnpack::toggle(const LLUUID& notice)
{
    auto* window = LLFloaterReg::getTypedInstance<LLFloaterAeloUnpack>("aelo_unpack");
    if (!window) return false;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (const Thing* known = window->find(notice))
    {
        if (known->fate != Fate::Waiting) return true;
        // Asked for again from its chiclet: show its parcel, or put the window away.
        if (window->isShown() && known->parcel == window->mParcel)
        {
            window->setVisible(false);
            return true;
        }
        if (window->mAct == Act::None)
        {
            const std::string parcel = known->parcel;
            window->stage(parcel, now);
        }
    }
    else if (!window->add(notice)) return false;
    if (!window->isShown()) window->openFloater(LLSD());
    else if (gFloaterView) gFloaterView->bringToFront(window, false);
    return true;
}

bool LLFloaterAeloUnpack::add(const LLUUID& id)
{
    const auto notice = LLNotificationsUtil::find(id);
    if (!notice || !notice->isActive()) return false;
    const std::string kind = notice->getName();
    if (kind != "ObjectGiveItem" && kind != "OwnObjectGiveItem") return false;
    const LLSD& words = notice->getSubstitutions();
    Thing thing;
    thing.notice = id;
    thing.owner = notice->getPayload()["from_id"].asUUID();
    thing.own = kind == "OwnObjectGiveItem";
    thing.from = tidy(words["OBJECTFROMNAME"].asString());
    thing.sender = tidy(words["NAME"].asString());
    thing.name = tidy(words["ITEM_SLURL"].asString());
    if (thing.name.empty()) thing.name = tidy(words["OBJECTNAME"].asString());
    thing.kind = capital(tidy(words["OBJECTTYPE"].asString()));
    if (const auto responder = notice->getResponderPtr())
    {
        const LLSD offer = responder->asLLSD();
        thing.type = offer["type"].asString();
        thing.group = offer["from_group"].asBoolean();
    }
    if (thing.type == "category") thing.kind = "Folder";
    if (thing.from.empty()) thing.from = "An object";
    if (thing.name.empty()) thing.name = thing.kind.empty() ? std::string("Something") : thing.kind;
    LLAvatarName resident;
    if (!thing.group && !thing.own && LLAvatarNameCache::get(thing.owner, &resident) && !resident.getDisplayName().empty())
        thing.sender = resident.getDisplayName();
    // One parcel for each object of each owner.
    thing.parcel = thing.owner.asString() + "\n" + thing.from;
    const std::string parcel = thing.parcel;
    mThings.push_back(std::move(thing));
    if (mParcel.empty()) stage(parcel, LLFrameTimer::getElapsedSeconds());
    return true;
}

LLFloaterAeloUnpack::Thing* LLFloaterAeloUnpack::find(const LLUUID& notice)
{
    for (auto& thing : mThings)
        if (thing.notice == notice) return &thing;
    return nullptr;
}

S32 LLFloaterAeloUnpack::waiting(const std::string& parcel) const
{
    return S32(std::count_if(mThings.begin(), mThings.end(), [&](const Thing& thing)
    {
        return thing.fate == Fate::Waiting && thing.parcel == parcel;
    }));
}

// How many parcels still wait, counting the one on show.
S32 LLFloaterAeloUnpack::parcels() const
{
    std::vector<const std::string*> seen;
    for (const auto& thing : mThings)
    {
        if (thing.fate != Fate::Waiting) continue;
        if (std::none_of(seen.begin(), seen.end(), [&](const std::string* parcel) { return *parcel == thing.parcel; }))
            seen.push_back(&thing.parcel);
    }
    return S32(seen.size());
}

// Rows in the list: what waits in the parcel on show and what is still leaving it.
S32 LLFloaterAeloUnpack::rows() const
{
    if (mParcel.empty()) return 0;
    return S32(std::count_if(mThings.begin(), mThings.end(), [&](const Thing& thing) { return thing.parcel == mParcel; }));
}

// Puts a parcel on show: it is set down, closed, in its sender's colours.
void LLFloaterAeloUnpack::stage(const std::string& parcel, F64 now)
{
    mParcel = parcel;
    mAct = Act::None;
    mBack = false;
    mHeld = false;
    mListScroll = 0;
    mPull.snap(0.f);
    mLean.snap(0.f);
    mArrive.snap(AeloMotion::reduced() ? 1.f : 0.f);
    mQuietUntil = now + settleSeconds;
    ++mServed;
    for (const auto& thing : mThings)
    {
        if (thing.parcel != parcel) continue;
        // The same seed as the pay note, so a sender keeps one colour everywhere.
        const int seed = AeloPayNote::seedFrom(thing.owner.mData, UUID_BYTES);
        mWrap = wrapFor(seed);
        mPostmark = postmark(seed, 25.f);
        break;
    }
}

// Offers answered or dismissed somewhere else simply go.
void LLFloaterAeloUnpack::prune()
{
    mThings.erase(std::remove_if(mThings.begin(), mThings.end(), [](const Thing& thing)
    {
        if (thing.fate != Fate::Waiting) return false;
        const auto notice = LLNotificationsUtil::find(thing.notice);
        return !notice || !notice->isActive();
    }), mThings.end());
}

// An answer is sent once: the thing is marked before Second Life hears of it,
// so nothing that happens while the answer is handled can send it again.
void LLFloaterAeloUnpack::answer(const LLUUID& id, const char* button, F64 leaves)
{
    Thing* thing = find(id);
    if (!thing || thing->fate != Fate::Waiting) return;
    thing->fate = std::string(button) == "Keep" ? Fate::Kept : Fate::Declined;
    thing->left = leaves;
    const auto notice = LLNotificationsUtil::find(id);
    if (!notice || !notice->isActive()) return;
    LLSD response = notice->getResponseTemplate();
    response[button] = true;
    notice->respond(response);
}

void LLFloaterAeloUnpack::keepAll()
{
    if (mAct != Act::None || mBack || mParcel.empty()) return;
    std::vector<LLUUID> mine;
    for (const auto& thing : mThings)
        if (thing.fate == Fate::Waiting && thing.parcel == mParcel) mine.push_back(thing.notice);
    if (mine.empty()) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool calm = AeloMotion::reduced();
    const S32 count = S32(mine.size());
    mAct = Act::Open;
    mActAt = now;
    mActEnds = calm ? now : now + openSpan(count);
    mHeld = false;
    const F32 apart = stagger(count);
    for (S32 i = 0; i < count; ++i) answer(mine[size_t(i)], "Keep", calm ? now : now + .14 + apart * F32(i));
}

void LLFloaterAeloUnpack::declineAll()
{
    if (mAct != Act::None || mBack || mParcel.empty()) return;
    std::vector<LLUUID> mine;
    for (const auto& thing : mThings)
        if (thing.fate == Fate::Waiting && thing.parcel == mParcel) mine.push_back(thing.notice);
    if (mine.empty()) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mAct = Act::Toss;
    mActAt = now;
    mActEnds = AeloMotion::reduced() ? now : now + tossSeconds;
    for (const auto& id : mine) answer(id, "Discard", now);
}

// Blocking is the offer's own "Block owner" answer, given to everything this
// owner has waiting here. Second Life adds them to the block list once.
void LLFloaterAeloUnpack::blockOwner()
{
    if (mAct != Act::None || !mBack || mParcel.empty()) return;
    LLUUID owner;
    for (const auto& thing : mThings)
        if (thing.parcel == mParcel && !thing.own) { owner = thing.owner; break; }
    if (owner.isNull()) return;
    std::vector<LLUUID> theirs;
    for (const auto& thing : mThings)
        if (thing.fate == Fate::Waiting && !thing.own && thing.owner == owner) theirs.push_back(thing.notice);
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mAct = Act::Toss;
    mActAt = now;
    mActEnds = AeloMotion::reduced() ? now : now + tossSeconds;
    for (const auto& id : theirs) answer(id, "Mute", now);
}

void LLFloaterAeloUnpack::turn(bool back)
{
    if (mAct != Act::None || mParcel.empty() || mBack == back) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mTurnTo = back;
    if (AeloMotion::reduced())
    {
        mBack = back;
        return;
    }
    mAct = Act::Flip;
    mActAt = now;
    mActEnds = now + flipSeconds;
}

void LLFloaterAeloUnpack::showInventory()
{
    LLFloaterReg::showInstance("aelo_inventory_flow", LLSD().with("view", "new"), true);
}

void LLFloaterAeloUnpack::advance(F32 seconds, F64 now, bool pointerInside)
{
    const bool calm = AeloMotion::reduced();
    if (mAct == Act::Flip && (calm || now - mActAt >= flipSeconds * .5)) mBack = mTurnTo;
    bool emptied = false; // the parcel on show has just been opened or sent away
    if (mAct != Act::None && (calm || now >= mActEnds))
    {
        emptied = mAct != Act::Flip;
        mAct = Act::None;
        if (emptied) mBack = false;
    }

    // Answered things go once their goodbye has played. While a parcel is
    // opening or sliding away it keeps them, so it still knows what it held.
    const auto gone = [&](const Thing& thing)
    {
        if (thing.fate == Fate::Waiting) return false;
        if (mAct != Act::None && thing.parcel == mParcel) return false;
        return calm || now >= thing.left + rowSeconds;
    };
    for (const auto& thing : mThings)
    {
        if (!gone(thing)) continue;
        if (thing.fate == Fate::Kept)
        {
            ++mKept;
            mBumpAt = now; // the count on the Inventory button swells as each one lands
        }
        else ++mDeclined;
    }
    mThings.erase(std::remove_if(mThings.begin(), mThings.end(), gone), mThings.end());

    if (mAct == Act::None)
    {
        // Something else arrived for this parcel while it was opening: it is set down again.
        if (emptied && waiting(mParcel) > 0) stage(std::string(mParcel), now);
        if (!mParcel.empty() && rows() == 0) mParcel.clear();
        if (mParcel.empty())
        {
            for (const auto& thing : mThings)
            {
                if (thing.fate != Fate::Waiting) continue;
                stage(std::string(thing.parcel), now);
                break;
            }
        }
    }

    if (mParcel.empty())
    {
        // Nothing was answered here: there is nothing to say, so the window just goes.
        if (mKept + mDeclined == 0) mClosing = true;
        else if (mLeaveAt <= 0. || pointerInside) mLeaveAt = now + 2.5;
        else if (now > mLeaveAt) mClosing = true;
    }
    else mLeaveAt = 0.;

    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    const bool idle = mAct == Act::None && !mHeld && !mBack && !mParcel.empty();
    const F32 lean = idle && mStageBox.pointInRect(x, y) && mStageBox.getWidth() > 0
        ? llclamp((F32(x - mStageBox.mLeft) / F32(mStageBox.getWidth()) - .5f) * 2.f, -1.f, 1.f) : 0.f;
    const F32 form = mBack || mAct == Act::Flip || mAct == Act::Toss ? .25f : 1.f;
    const F32 pull = mAct == Act::Open ? 1.f : 0.f;
    if (calm)
    {
        mArrive.snap(1.f);
        mLean.snap(0.f);
        mForm.snap(form);
        mDone.snap(mParcel.empty() ? 1.f : 0.f);
        if (!mHeld) mPull.snap(pull);
    }
    else
    {
        // Set down with a little weight: it dips past its place and settles.
        mArrive.step(1.f, seconds, 300.f, 24.f);
        AeloMotion::step(mLean, lean, AeloMotion::gentle);
        AeloMotion::step(mForm, form, AeloMotion::snappy);
        AeloMotion::step(mDone, mParcel.empty() ? 1.f : 0.f, AeloMotion::gentle);
        // Let go too early and the tab springs back.
        if (!mHeld) mPull.step(pull, seconds, 420.f, 30.f);
    }

    // Rows close up as the ones above them leave.
    S32 place = 0;
    for (auto& thing : mThings)
    {
        if (thing.parcel != mParcel) continue;
        const bool leaving = thing.fate != Fate::Waiting && now >= thing.left;
        if (!thing.placed || calm)
        {
            if (!leaving || !thing.placed) thing.slot.snap(F32(place));
            thing.placed = true;
        }
        else if (!leaving) AeloMotion::step(thing.slot, F32(place), AeloMotion::gentle);
        if (!leaving) ++place;
    }
}

// The window is as tall as what it holds, and its title bar stays where it is.
void LLFloaterAeloUnpack::fit()
{
    const S32 want = bodyHeight(mParcel.empty() ? 1 : rows());
    if (mTallShown < 0 || AeloMotion::reduced() || std::abs(mTall.value - F32(want)) < .6f) mTall.snap(F32(want));
    else AeloMotion::step(mTall, F32(want), AeloMotion::gentle);
    const S32 tall = ll_round(mTall.value);
    if (tall == mTallShown) return;
    mTallShown = tall;
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const LLRect was = getRect();
    const S32 around = was.getHeight() - body.getHeight();
    reshape(was.getWidth(), around + tall);
    translate(0, was.mTop - getRect().mTop);
    setResizeLimits(getMinWidth(), around + tall - artworkHeaderExtra());
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    // Remember it at this size, so it comes back with its title bar in the same place.
    if (tall == want) storeRectControl();
}

void LLFloaterAeloUnpack::onOpen(const LLSD& key)
{
    LLAeloScrollFloater::onOpen(key);
    mLeaveAt = 0.;
    mClosing = false;
    // Opening puts a window back at its remembered size: fit it to what it holds now.
    mTallShown = -1;
    // Until it has a place of its own, it waits at the side and leaves the middle of the view clear.
    if (!mRectControl.empty() && getControlGroup() && getControlGroup()->getRect(mRectControl).notEmpty()) return;
    if (const LLView* screen = getParent())
    {
        // Notification cards own the right edge and the dock owns the bottom, as for every object dialog.
        const LLRect room = screen->getLocalRect();
        const S32 wide = getRect().getWidth(), tall = getRect().getHeight(), cards = RPTopBar::noticeColumn();
        const S32 right = room.mRight - 12 - (room.getWidth() - 24 - cards >= wide + 48 ? cards : 0);
        const S32 bottom = room.mBottom + llmax(12, RPTopBar::actionHeight() + 8), top = room.mTop - 16;
        setOrigin(llmax(room.mLeft + 12, right - wide - 16), llclamp((top + bottom - tall) / 2 + 40, bottom, llmax(bottom, top - tall)));
        if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    }
}

void LLFloaterAeloUnpack::onClose(bool quitting)
{
    mHeld = false;
    LLAeloScrollFloater::onClose(quitting);
    // Quitting never waits for anything here.
    if (quitting) return;
    // Closing answers nothing. What still waits stays where Second Life already
    // put it, exactly as closing the old pop-up did.
    std::vector<LLUUID> left;
    for (const auto& thing : mThings)
        if (thing.fate == Fate::Waiting) left.push_back(thing.notice);
    mThings.clear();
    mParcel.clear();
    mAct = Act::None;
    mBack = mClosing = false;
    mKept = mDeclined = 0;
    mLeaveAt = mQuietUntil = 0.;
    mPull.snap(0.f);
    mDone.snap(0.f);
    for (const auto& id : left) LLScriptFloaterManager::instance().removeNotification(id);
}

void LLFloaterAeloUnpack::draw()
{
    mNow = LLFrameTimer::getElapsedSeconds();
    if (!isMinimized())
    {
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        prune();
        advance(AeloMotion::frameSeconds(), mNow, getLocalRect().pointInRect(x, y));
        if (mClosing)
        {
            mClosing = false;
            closeFloater();
            return;
        }
        fit();
    }
    LLAeloScrollFloater::draw();
}

void LLFloaterAeloUnpack::button(const LLRect& box, const std::string& label, Look look, bool enabled, F32 alpha,
    std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    const bool over = enabled && !mHeld && !isScrolling() && box.pointInRect(x, y);
    const bool picture = label.rfind("path:", 0) == 0;
    LLRect shape(box);
    if (over && gViewerWindow && gViewerWindow->getLeftMouseDown()) shape.stretch(-1);
    LLColor4 fill, ink;
    switch (look)
    {
    case Look::Accent:
        fill = over ? AurexaProfileDraw::mix(c.accent, LLColor4::white, .12f) : c.accent;
        ink = c.on;
        break;
    case Look::Quiet:
        fill = over ? c.hover : c.raised;
        ink = c.text;
        break;
    case Look::Ink:
        fill = rgb(mWrap.ink, over ? .88f : 1.f);
        ink = rgb(mWrap.paper);
        break;
    case Look::InkQuiet:
        fill = rgb(mWrap.ink, over ? .2f : .1f);
        ink = rgb(mWrap.ink);
        break;
    case Look::Word:
        fill = c.text % (over ? .12f : 0.f);
        ink = picture ? c.muted : c.accent;
        break;
    }
    const F32 fade = alpha * (enabled ? 1.f : .5f);
    if (fill.mV[VALPHA] * fade > .004f) AeloRPDraw::rounded(shape, look == Look::Word ? 8.f : 10.f, fill % fade, fill % fade);
    if (picture) AeloRPDraw::icon(label, square(shape.getCenterX(), shape.getCenterY(), 14), ink % fade, 2.f);
    else AeloRPDraw::text(label, shape.getCenterX(), shape.getCenterY(), ink % fade, look != Look::Quiet, shape.getWidth() - 12, 1, false);
    if (enabled && click) mHits.push_back({box, std::move(click)});
}

// The Inventory button the kept things fly to. It counts them as they land.
void LLFloaterAeloUnpack::drawBag(const LLRect& row, F64 now)
{
    const auto c = AeloRPDraw::colors();
    const std::string count = mKept > 0 ? "+" + AeloPayNote::grouped(mKept) : std::string();
    const S32 words = AeloRPDraw::textWidth("Inventory", true);
    const S32 badge = count.empty() ? 0 : llmax(18, AeloRPDraw::textWidth(count, true) + 10);
    const S32 width = 10 + 15 + 6 + words + (badge ? 6 + badge : 0) + 12;
    const LLRect pill(row.mRight - width, row.mTop, row.mRight, row.mBottom);
    mBag = pill;
    S32 x = 0, y = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
    const bool over = !mHeld && pill.pointInRect(x, y);
    Place swell;
    swell.scaleX = swell.scaleY = AeloMotion::reduced() ? 1.f : bump(F32(now - mBumpAt));
    Turned turned(F32(pill.getCenterX()), F32(pill.getCenterY()), swell);
    const LLColor4 fill = over ? c.hover : c.raised;
    AeloRPDraw::rounded(pill, F32(pill.getHeight()) * .5f, fill, fill);
    const S32 middle = pill.getCenterY();
    AeloRPDraw::icon(bagGlyph, square(pill.mLeft + 10 + 7, middle, 15), c.text, 1.8f);
    AeloRPDraw::text("Inventory", pill.mLeft + 31, middle, c.text, true, words + 4);
    if (badge)
    {
        const LLRect mark(pill.mRight - 12 - badge, middle + 9, pill.mRight - 12, middle - 9);
        AeloRPDraw::rounded(mark, 9.f, c.accent, c.accent);
        AeloRPDraw::text(count, mark.getCenterX(), middle, c.on, true, badge, 1);
    }
    mHits.push_back({pill, [this] { showInventory(); }});
}

void LLFloaterAeloUnpack::drawFloaterContent()
{
    clearScrollBars();
    mHits.clear();
    mTab = mListBox = mStageBox = LLRect();
    const auto c = AeloRPDraw::colors();
    const F64 now = mNow;
    const LLRect body = AeloInventoryFrame::content(getLocalRect(), getHeaderHeight());
    const S32 left = body.getCenterX() - column / 2, right = left + column;
    S32 y = body.mTop - padTop;
    const LLRect top(left, y, right, y - captionHeight);
    drawBag(top, now);
    AeloRPDraw::text(caption(parcels(), !mParcel.empty()), left, top.getCenterY(), c.muted, false, mBag.mLeft - left - 8);
    y = top.mBottom - stageGap;
    const S32 buttons = body.mBottom + padBottom + buttonHeight; // the top edge of the buttons

    if (mParcel.empty())
    {
        const F32 shown = AeloMotion::clamp01(mDone.value);
        drawDone(LLRect(left, y, right, y - doneHeight), shown);
        const LLRect bar(left, buttons, right, buttons - buttonHeight);
        if (mKept > 0)
        {
            const S32 wide = ll_round(F32(column - 8) * .6f);
            button(LLRect(bar.mLeft, bar.mTop, bar.mLeft + wide, bar.mBottom), "Show in inventory", Look::Accent, true, shown, [this]
            {
                showInventory();
                closeFloater();
            });
            button(LLRect(bar.mLeft + wide + 8, bar.mTop, bar.mRight, bar.mBottom), "Done", Look::Quiet, true, shown, [this] { closeFloater(); });
        }
        else button(bar, "Done", Look::Quiet, true, shown, [this] { closeFloater(); });
        return;
    }

    const LLRect stage(left, y, right, y - stageHeight);
    mStageBox = stage;
    const S32 mine = waiting(mParcel);
    const F32 form = llclamp(mForm.value, 0.f, 1.f);
    drawParcel(stage, now);
    y = stage.mBottom - hintGap;
    AeloRPDraw::text(mBack ? std::string("Blocking also declines everything in this parcel") : hint(mine, parcels()),
        body.getCenterX(), y - hintHeight / 2, c.muted, false, column, 1);
    y -= hintHeight;
    if (rows() >= 2 && y - listGap > buttons + listGap) drawList(LLRect(left, y - listGap, right, buttons + listGap), now, form);

    bool own = false;
    for (const auto& thing : mThings)
        if (thing.parcel == mParcel) { own = thing.own; break; }
    const bool ready = mAct == Act::None && !mBack && mine > 0;
    // The first clicks after a parcel lands are not for it.
    const auto settled = [this] { return LLFrameTimer::getElapsedSeconds() >= mQuietUntil; };
    const LLRect bar(left, buttons, right, buttons - buttonHeight);
    const S32 parts = own ? 2 : 3;
    const F32 unit = F32(column - 8 * (parts - 1)) / (own ? 2.5f : 3.5f);
    const S32 first = ll_round(unit * 1.5f), next = ll_round(unit);
    button(LLRect(bar.mLeft, bar.mTop, bar.mLeft + first, bar.mBottom), keepLabel(mine), Look::Accent, ready, form, [this, settled]
    {
        if (settled()) keepAll();
    });
    const S32 second = bar.mLeft + first + 8;
    button(LLRect(second, bar.mTop, own ? bar.mRight : second + next, bar.mBottom), declineLabel(mine), Look::Quiet, ready, form, [this, settled]
    {
        if (settled()) declineAll();
    });
    if (!own) button(LLRect(second + next + 8, bar.mTop, bar.mRight, bar.mBottom), "Block owner", Look::Quiet, ready, form, [this, settled]
    {
        if (settled()) turn(true);
    });
}

void LLFloaterAeloUnpack::drawParcel(const LLRect& stage, F64 now)
{
    const F32 cx = F32(stage.getCenterX()), cy = F32(stage.getCenterY());
    // The parcels still to come wait behind, each in its sender's colours.
    std::vector<const Thing*> behind;
    for (const auto& thing : mThings)
    {
        if (thing.fate != Fate::Waiting || thing.parcel == mParcel) continue;
        if (std::none_of(behind.begin(), behind.end(), [&](const Thing* other) { return other->parcel == thing.parcel; }))
            behind.push_back(&thing);
        if (behind.size() == 2) break;
    }
    for (S32 i = S32(behind.size()) - 1; i >= 0; --i)
    {
        const S32 inset = 11 * (i + 1), rise = 7 * (i + 1);
        const LLColor4 tint = rgb(wrapFor(AeloPayNote::seedFrom(behind[size_t(i)]->owner.mData, UUID_BYTES)).tint, i ? .55f : .8f);
        AeloRPDraw::rounded(LLRect(stage.mLeft + inset, stage.mTop + rise, stage.mRight - inset, stage.mTop + rise - 60), 12.f, tint, tint);
    }

    const F32 act = F32(now - mActAt);
    const Place place = mAct == Act::Toss ? toss(act, F32(stage.getWidth())) : drop(mArrive.value, mServed % 2 == 0);
    Turned whole(cx, cy, place);
    Place turn;
    if (mAct == Act::Flip) turn.scaleY = AeloPayNote::flipHeight(act / F32(flipSeconds));
    Turned flipped(cx, cy, turn);
    // It leans a little towards the pointer, like something picked up.
    Place lean;
    lean.x = mLean.value * 5.f;
    lean.degrees = -mLean.value * 1.4f;
    Turned leaned(cx, cy, lean);
    if (mBack) drawBack(stage, place.alpha);
    else drawFront(stage, now, place.alpha);
}

void LLFloaterAeloUnpack::drawFront(const LLRect& stage, F64 now, F32 alpha)
{
    const auto c = AeloRPDraw::colors();
    const bool opening = mAct == Act::Open;
    const LLRect card(stage.mLeft + 40, stage.mTop - 42, stage.mRight - 40, stage.mTop - 126);
    Opened parts;
    if (opening) parts = AeloUnpack::opening(F32(now - mActAt), F32(mBag.getCenterX() - card.getCenterX()), F32(mBag.getCenterY() - card.getCenterY()));

    const Thing* lead = nullptr;
    for (const auto& thing : mThings)
    {
        if (thing.parcel != mParcel) continue;
        if (!lead) lead = &thing;
        if (thing.fate == Fate::Waiting) { lead = &thing; break; }
    }
    if (!lead) return;
    const S32 count = opening ? rows() : llmax(1, waiting(mParcel));
    const LLColor4 ink = rgb(mWrap.ink), paper = rgb(mWrap.paper);

    // What was inside rises out of the box and flies to the inventory.
    if (opening && parts.card.alpha > .01f)
    {
        Turned move(F32(card.getCenterX()), F32(card.getCenterY()), parts.card);
        const F32 a = alpha * parts.card.alpha;
        shadow(card, 12.f, a);
        LLRect rim(card);
        rim.stretch(1);
        AeloRPDraw::rounded(rim, 13.f, c.rim % a, c.rim % a);
        AeloRPDraw::rounded(card, 12.f, c.raised % a, c.raised % a);
        const LLRect chip = square(card.mLeft + 16 + 22, card.getCenterY(), 44);
        AeloRPDraw::rounded(chip, 10.f, c.accent % a, c.accent % a);
        AeloRPDraw::icon(glyph(lead->type), square(chip.getCenterX(), chip.getCenterY(), 24), c.on % a, 1.7f);
        const S32 x = chip.mRight + 12, room = card.mRight - 16 - x;
        write(face("Large"), lead->name, F32(x), F32(card.getCenterY() + 9), c.text % a, room);
        AeloRPDraw::text(count > 1 ? "and " + std::to_string(count - 1) + " more" : lead->kind, x, card.getCenterY() - 11, c.muted % a, false, room);
    }

    // The box.
    {
        const LLRect base(stage.mLeft + baseInset, stage.mTop - lidHeight, stage.mRight - baseInset, stage.mBottom);
        Turned move(F32(base.getCenterX()), F32(base.getCenterY()), parts.base);
        const F32 a = alpha * parts.base.alpha;
        shadow(base, 12.f, a);
        const LLColor4 tint = rgb(mWrap.tint, a);
        AeloRPDraw::rounded(base, 12.f, tint, tint);
        gl_rect_2d(base.mLeft, base.mTop, base.mRight, base.mTop - 14, tint); // square where the lid sits on it
        const S32 middle = base.mBottom + 42;
        const LLRect chip = square(base.mLeft + 14 + 21, middle, 42);
        AeloRPDraw::rounded(chip, 10.f, paper % a, paper % a);
        AeloRPDraw::icon(count > 1 ? std::string(giftGlyph) : std::string(glyph(lead->type)), square(chip.getCenterX(), chip.getCenterY(), 24), ink % a, 1.7f);
        const S32 x = chip.mRight + 12, room = base.mRight - 14 - x;
        write(face("Large"), count > 1 ? insideLabel(count) : lead->name, F32(x), F32(middle + 9), ink % a, room);
        AeloRPDraw::text(count > 1 ? std::string("Listed below") : lead->kind, x, middle - 11, ink % (.82f * a), false, room);
    }

    // The lid, with who it is from and their postmark.
    {
        const LLRect lid(stage.mLeft, stage.mTop, stage.mRight, stage.mTop - lidHeight);
        Turned move(F32(lid.getCenterX()), F32(lid.getCenterY()), parts.lid);
        const F32 a = alpha * parts.lid.alpha;
        shadow(lid, 12.f, a);
        const LLColor4 fill = rgb(mWrap.lid, a);
        AeloRPDraw::rounded(lid, 12.f, fill, fill);
        gl_rect_2d(lid.mLeft + 6, lid.mBottom + 3, lid.mRight - 6, lid.mBottom, LLColor4(0.f, 0.f, 0.f, .08f * a));
        const LLRect label(lid.mLeft + 14, lid.mTop - 10, lid.mRight - 14 - 60, lid.mTop - 54);
        AeloRPDraw::rounded(label, 8.f, paper % a, paper % a);
        const LLRect face30 = square(label.mLeft + 7 + 15, label.getCenterY(), 30);
        const LLColor4 tint = rgb(mWrap.tint, a);
        // A circle for a person, a block for a group.
        if (lead->group) AeloRPDraw::rounded(face30, 8.f, tint, tint);
        else AurexaProfileDraw::ellipse(face30, tint);
        const std::string who = lead->own ? std::string("You") : lead->sender;
        AeloRPDraw::text(initialOf(who.empty() ? lead->from : who), face30.getCenterX(), face30.getCenterY(), ink % a, true, 28, 1, false);
        const S32 x = face30.mRight + 9, room = label.mRight - 10 - x;
        AeloRPDraw::text(lead->from, x, label.getCenterY() + 9, ink % a, true, room, 0, false);
        AeloRPDraw::text(lead->own ? std::string("Your own object") : who.empty() ? std::string("from its owner") : "from " + who,
            x, label.getCenterY() - 9, ink % (.82f * a), false, room);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const F32 markX = F32(lid.mRight - 14 - 25), markY = F32(lid.mTop - 10 - 22);
        for (const auto& line : mPostmark) hairline(line, markX, markY, ink % (.5f * a));
    }

    // The band that holds it shut, and the tab that tears it open.
    {
        const LLRect band(stage.mLeft, stage.mTop - bandTop, stage.mRight, stage.mTop - bandTop - bandHeight);
        Turned move(F32(band.getCenterX()), F32(band.getCenterY()), parts.band);
        const F32 a = alpha * parts.band.alpha;
        if (a <= .01f) return;
        gl_rect_2d(band.mLeft, band.mTop, band.mRight, band.mBottom, rgb(mWrap.band, a));
        gl_rect_2d(band.mLeft, band.mTop, band.mRight, band.mTop - 1, LLColor4(1.f, 1.f, 1.f, .28f * a));
        gl_rect_2d(band.mLeft, band.mBottom + 1, band.mRight, band.mBottom, LLColor4(0.f, 0.f, 0.f, .2f * a));
        const bool still = mAct == Act::None && !mHeld && mPull.value < .01f && !AeloMotion::reduced() && now >= mQuietUntil;
        const S32 tabLeft = band.mLeft + tabInset + ll_round(llclamp(mPull.value, 0.f, 1.05f) * tabTravel + (still ? nudge(F32(now - mQuietUntil)) : 0.f));
        // Behind the tab the band is already torn.
        if (tabLeft > band.mLeft + tabInset)
        {
            gl_rect_2d(band.mLeft, band.mTop, tabLeft, band.mBottom, rgb(mWrap.tint, .5f * a));
            for (S32 x = band.mLeft; x + 3 <= tabLeft; x += 8) gl_rect_2d(x, band.mTop, x + 3, band.mBottom, rgb(mWrap.ink, .5f * a));
        }
        const LLRect tab(tabLeft, band.mTop + 7, tabLeft + tabWidth, band.mTop + 7 - tabHeight);
        shadow(tab, 9.f, a, 6, 3);
        AeloRPDraw::rounded(tab, 9.f, paper % a, paper % a);
        const S32 words = AeloRPDraw::textWidth("Pull", true, false), start = tab.getCenterX() - (words + 3 + 15) / 2;
        AeloRPDraw::text("Pull", start, tab.getCenterY(), ink % a, true, words + 4, 0, false);
        AeloRPDraw::icon(chevrons, square(start + words + 3 + 7, tab.getCenterY(), 15), ink % a, 2.6f);
        if (mAct == Act::None) mTab = tab;
    }
}

// The other side of the parcel asks before blocking anyone.
void LLFloaterAeloUnpack::drawBack(const LLRect& stage, F32 alpha)
{
    const LLColor4 paper = rgb(mWrap.paper, alpha), ink = rgb(mWrap.ink, alpha), print = rgb(mWrap.print, alpha);
    shadow(stage, 12.f, alpha);
    AeloRPDraw::rounded(stage, 12.f, paper, paper);
    LLRect line(stage);
    line.stretch(-6);
    AeloRPDraw::rounded(line, 7.f, print, print);
    line.stretch(-1);
    AeloRPDraw::rounded(line, 6.f, paper, paper);
    std::string who;
    for (const auto& thing : mThings)
        if (thing.parcel == mParcel) { who = thing.sender; break; }
    const S32 x = stage.mLeft + 22, room = stage.getWidth() - 44;
    write(face("Huge"), who.empty() ? std::string("Block this owner?") : "Block " + who + "?", F32(x), F32(stage.mTop - 34), ink, room);
    AeloRPDraw::text("Nothing they own can send you things again.", x, stage.mTop - 60, ink, false, room, 0, false);
    const bool ready = mAct == Act::None;
    const S32 half = (room - 10) / 2, bottom = stage.mBottom + 20;
    button(LLRect(x, bottom + 44, x + half, bottom), "Yes, block", Look::Ink, ready, alpha, [this] { blockOwner(); });
    button(LLRect(x + half + 10, bottom + 44, x + room, bottom), "Go back", Look::InkQuiet, ready, alpha, [this] { turn(false); });
}

void LLFloaterAeloUnpack::drawRow(const Thing& thing, const LLRect& row, F32 alpha, bool live)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::rounded(row, 10.f, c.raised % alpha, c.raised % alpha);
    const S32 middle = row.getCenterY();
    AeloRPDraw::icon(glyph(thing.type), square(row.mLeft + 12 + 9, middle, 18), c.muted % alpha, 1.7f);
    const LLRect no(row.mRight - 4 - 36, middle + 18, row.mRight - 4, middle - 18);
    const S32 wide = AeloRPDraw::textWidth("Keep", true, false) + 20;
    const LLRect yes(no.mLeft - wide, middle + 18, no.mLeft, middle - 18);
    const LLUUID id = thing.notice;
    const auto settled = [this] { return mAct == Act::None && LLFrameTimer::getElapsedSeconds() >= mQuietUntil; };
    button(yes, "Keep", Look::Word, live, alpha, [this, id, settled]
    {
        if (settled()) answer(id, "Keep", LLFrameTimer::getElapsedSeconds());
    });
    button(no, cross, Look::Word, live, alpha, [this, id, settled]
    {
        if (settled()) answer(id, "Discard", LLFrameTimer::getElapsedSeconds());
    });
    const S32 kind = thing.kind.empty() ? 0 : llmin(96, AeloRPDraw::textWidth(thing.kind, false));
    if (kind) AeloRPDraw::text(thing.kind, yes.mLeft - 8, middle, c.muted % alpha, false, kind + 4, 2);
    const S32 x = row.mLeft + 12 + 18 + 10;
    AeloRPDraw::text(thing.name, x, middle, c.text % alpha, false, yes.mLeft - 8 - kind - 10 - x, 0, false);
}

void LLFloaterAeloUnpack::drawList(const LLRect& area, F64 now, F32 alpha)
{
    const auto c = AeloRPDraw::colors();
    mListBox = area;
    S32 staying = 0;
    for (const auto& thing : mThings)
        if (thing.parcel == mParcel && !(thing.fate != Fate::Waiting && now >= thing.left)) ++staying;
    const S32 step = rowHeight + rowGap, all = llmax(0, staying * step - rowGap);
    const S32 reach = llmax(0, all - area.getHeight());
    mListScroll = llclamp(mListScroll, 0, reach);
    const S32 gutter = reach > 0 ? 10 : 0;
    const bool live = mAct == Act::None && !mBack;
    const auto boxOf = [&](const Thing& thing)
    {
        const S32 top = area.mTop + mListScroll - ll_round(thing.slot.value * F32(step));
        return LLRect(area.mLeft, top, area.mRight - gutter, top - rowHeight);
    };
    {
        LLLocalClipRect clip(area);
        for (const auto& thing : mThings)
        {
            if (thing.parcel != mParcel || (thing.fate != Fate::Waiting && now >= thing.left)) continue;
            const LLRect row = boxOf(thing);
            if (row.mTop < area.mBottom || row.mBottom > area.mTop) continue;
            drawRow(thing, row, alpha, live && thing.fate == Fate::Waiting);
        }
    }
    // Rows on their way out are free of the list: kept ones fly to the inventory.
    for (const auto& thing : mThings)
    {
        if (thing.parcel != mParcel || thing.fate == Fate::Waiting || now < thing.left) continue;
        const LLRect row = boxOf(thing);
        if (row.mTop < area.mBottom || row.mBottom > area.mTop) continue;
        const Place away = rowLeaves(thing.fate == Fate::Kept, F32(now - thing.left),
            F32(mBag.getCenterX() - row.getCenterX()), F32(mBag.getCenterY() - row.getCenterY()));
        if (away.alpha <= .01f) continue;
        Turned move(F32(row.getCenterX()), F32(row.getCenterY()), away);
        drawRow(thing, row, alpha * away.alpha, false);
    }
    if (reach > 0 && alpha > .01f) scrollBar(area, area.mRight - 3, reach, mListScroll, c.text % alpha);
}

void LLFloaterAeloUnpack::drawDone(const LLRect& area, F32 alpha)
{
    if (alpha <= .01f) return;
    const auto c = AeloRPDraw::colors();
    const S32 cx = area.getCenterX();
    // It rises into place as it appears.
    const S32 top = area.getCenterY() + 56 - ll_round((1.f - alpha) * 8.f);
    AurexaProfileDraw::ellipse(LLRect(cx - 26, top, cx + 26, top - 52), c.accent % alpha);
    AeloRPDraw::icon(mKept > 0 ? tick : cross, square(cx, top - 26, 26), c.on % alpha, 2.6f);
    write(face("Huge"), keptLabel(mKept), F32(cx), F32(top - 52 - 10 - 14), c.text % alpha, area.getWidth(), LLFontGL::HCENTER);
    AeloRPDraw::text(doneLine(mKept, mDeclined), cx, top - 52 - 10 - 28 - 10, c.muted % alpha, false, area.getWidth(), 1, false);
}

bool LLFloaterAeloUnpack::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    // Pulling the tab is always meant, so it does not wait for the parcel to settle.
    if (mTab.pointInRect(x, y) && mAct == Act::None && !mBack && !mParcel.empty())
    {
        bringToFront(x, y);
        setFocus(true);
        mHeld = true;
        mGrabX = x - ll_round(AeloMotion::clamp01(mPull.value) * tabTravel);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->box.pointInRect(x, y)) continue;
        const auto click = it->click;
        bringToFront(x, y);
        setFocus(true);
        click();
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloUnpack::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    return handleMouseDown(x, y, mask);
}

bool LLFloaterAeloUnpack::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    if (mHeld && hasMouseCapture())
    {
        mPull.snap(pulled(F32(x - mGrabX)));
        getWindow()->setCursor(UI_CURSOR_TOOLGRAB);
        return true;
    }
    if (mTab.pointInRect(x, y) && mAct == Act::None && !mBack)
    {
        getWindow()->setCursor(UI_CURSOR_TOOLGRAB);
        return true;
    }
    for (const auto& hit : mHits)
    {
        if (!hit.box.pointInRect(x, y)) continue;
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloUnpack::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mHeld)
    {
        // Far enough and the parcel opens. Short of that the tab springs back.
        const bool open = mPull.value >= pullOpens;
        mHeld = false;
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        if (open) keepAll();
        return true;
    }
    return LLAeloScrollFloater::handleMouseUp(x, y, mask);
}

void LLFloaterAeloUnpack::onMouseCaptureLost()
{
    mHeld = false;
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloUnpack::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    if (mListBox.pointInRect(x, y))
    {
        mListScroll += clicks * 30;
        return true;
    }
    return LLFloater::handleScrollWheel(x, y, clicks);
}

bool LLFloaterAeloUnpack::handleKeyHere(KEY key, MASK mask)
{
    if (mask == MASK_NONE && key == KEY_RETURN && !mParcel.empty() && !mBack)
    {
        if (!busy(LLFrameTimer::getElapsedSeconds())) keepAll();
        return true;
    }
    if (mask == MASK_NONE && key == KEY_ESCAPE && mBack)
    {
        turn(false);
        return true;
    }
    return LLAeloScrollFloater::handleKeyHere(key, mask);
}
