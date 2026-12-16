/** Aelo area search: find objects around you by name, owner or description. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraeloareasearch.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexacomponents.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcachename.h"
#include "llfloaterreg.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llselectmgr.h"
#include "lltracker.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llwindow.h"
#include "message.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_map>

namespace
{
namespace Draw = AurexaProfileDraw;

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

struct Known
{
    std::string name, description;
    LLUUID owner, group;
    bool forSale = false, received = false;
    S32 price = 0;
    F64 asked = 0.;
};
std::unordered_map<LLUUID, Known>& known()
{
    static std::unordered_map<LLUUID, Known> table;
    return table;
}

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    if (!found) found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}

void write(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::LEFT, S32 maxWidth = S32_MAX)
{
    if (value.empty() || maxWidth <= 0) return;
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

std::string ownerName(const LLUUID& owner, const LLUUID& group)
{
    if (owner.isNull()) return {};
    std::string name;
    // Group-owned objects carry the group as their owner.
    if (owner == group && gCacheName && gCacheName->getGroupName(group, name)) return name + " (group)";
    LLAvatarName avatar;
    return LLAvatarNameCache::get(owner, &avatar) ? avatar.getDisplayName() : std::string();
}

void ask(const LLUUID& object, LLViewerRegion* region)
{
    LLMessageSystem* msg = gMessageSystem;
    if (!region || !msg) return;
    msg->newMessageFast(_PREHASH_RequestObjectPropertiesFamily);
    msg->nextBlockFast(_PREHASH_AgentData);
    msg->addUUIDFast(_PREHASH_AgentID, gAgent.getID());
    msg->addUUIDFast(_PREHASH_SessionID, gAgent.getSessionID());
    msg->nextBlockFast(_PREHASH_ObjectData);
    msg->addU32Fast(_PREHASH_RequestFlags, 0x0);
    msg->addUUIDFast(_PREHASH_ObjectID, object);
    msg->sendReliable(region->getHost());
}

constexpr S32 rowHeight = 54, openRowHeight = 104;
constexpr std::array<std::pair<const char*, const char*>, 4> kinds{{{"all", "All"}, {"mine", "Mine"}, {"scripted", "Scripted"}, {"sale", "For sale"}}};
constexpr std::array<std::pair<S32, const char*>, 3> ranges{{{20, "20 m"}, {64, "64 m"}, {0, "Region"}}};
}

namespace AeloAreaSearch
{
void properties(const LLUUID& object, const std::string& name, const std::string& description,
    const LLUUID& owner, const LLUUID& group, bool forSale, S32 price)
{
    auto& table = known();
    if (table.size() > 30000) table.clear();
    auto& entry = table[object];
    entry.name = name;
    entry.description = description;
    entry.owner = owner;
    entry.group = group;
    entry.forSale = forSale;
    entry.price = price;
    entry.received = true;
}
}

bool LLFloaterAeloAreaSearch::postBuild()
{
    setBackgroundVisible(false);
    mFilter = getChild<LLLineEditor>("area_filter");
    mFilter->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        auto* self = static_cast<LLFloaterAeloAreaSearch*>(data);
        self->mScroll = 0;
        self->mNextRebuild = 0.;
    }, this);
    return true;
}

void LLFloaterAeloAreaSearch::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (key.isString() && mFilter) mFilter->setText(key.asString());
    if (mFilter) mFilter->setFocus(true);
    mNextRebuild = 0.;
}

void LLFloaterAeloAreaSearch::rebuild()
{
    mRows.clear();
    mTotal = mNamed = 0;
    auto* here = gAgent.getRegion();
    if (!here) return;
    std::string filter = mFilter ? mFilter->getText() : std::string();
    LLStringUtil::trim(filter);
    LLStringUtil::toLower(filter);
    const LLVector3d me = gAgent.getPositionGlobal();
    LLVector3 facing = gAgent.getAtAxis();
    facing.mV[VZ] = 0.f;
    facing.normVec();
    const F64 now = secondsNow();
    S32 asks = 0;
    const bool askNow = now >= mNextAsk;
    auto& table = known();
    for (S32 i = 0; i < gObjectList.getNumObjects(); ++i)
    {
        LLViewerObject* object = gObjectList.getObject(i);
        if (!object || object->isDead() || object->isAvatar() || object->isAttachment() || !object->isRoot()) continue;
        if (object->getPCode() != LL_PCODE_VOLUME) continue;
        auto* region = object->getRegion();
        if (!region) continue;
        const LLVector3d at = object->getPositionGlobal();
        const F64 distance = (at - me).magVec();
        if (mRange > 0 ? distance > mRange : region != here) continue;
        ++mTotal;
        auto& info = table[object->getID()];
        if (!info.received && askNow && asks < 24 && now - info.asked > 15.)
        {
            ask(object->getID(), region);
            info.asked = now;
            ++asks;
        }
        Row row;
        row.id = object->getID();
        row.known = info.received;
        row.name = info.received ? (info.name.empty() ? std::string("(no name)") : info.name) : std::string("Loading name\xE2\x80\xA6");
        row.owner = info.received ? ownerName(info.owner, info.group) : std::string();
        row.description = info.description;
        row.mine = object->permYouOwner();
        row.scripted = object->flagScripted();
        row.forSale = info.forSale;
        row.price = info.price;
        row.distance = distance;
        LLVector3 toward(at - me);
        toward.mV[VZ] = 0.f;
        if (toward.magVec() > .01f)
        {
            toward.normVec();
            const F32 cross = facing.mV[VX] * toward.mV[VY] - facing.mV[VY] * toward.mV[VX];
            row.bearing = std::atan2(cross, facing * toward) * RAD_TO_DEG;
        }
        if (info.received) ++mNamed;
        if (mKind == "mine" && !row.mine) continue;
        if (mKind == "scripted" && !row.scripted) continue;
        if (mKind == "sale" && !row.forSale) continue;
        if (!filter.empty())
        {
            std::string hay = row.name + "\n" + row.owner + "\n" + row.description;
            LLStringUtil::toLower(hay);
            if (hay.find(filter) == std::string::npos) continue;
        }
        mRows.push_back(row);
    }
    if (askNow) mNextAsk = now + .25;
    std::sort(mRows.begin(), mRows.end(), [](const Row& a, const Row& b) { return a.distance < b.distance; });
}

void LLFloaterAeloAreaSearch::hit(const LLRect& box, std::function<void()> click, std::function<void()> twice)
{
    mHits.push_back({box, std::move(click), std::move(twice)});
}

bool LLFloaterAeloAreaSearch::over(const LLRect& box) const
{
    return box.pointInRect(mMouseX, mMouseY);
}

void LLFloaterAeloAreaSearch::act(const std::string& action, const Row& row)
{
    LLViewerObject* object = gObjectList.findObject(row.id);
    if (!object) return;
    const LLVector3d at = object->getPositionGlobal();
    if (action == "beacon")
        LLTracker::trackLocation(at, row.name, row.owner, LLTracker::LOCATION_ITEM);
    else if (action == "look")
    {
        LLVector3d back = gAgent.getPositionGlobal() - at;
        back.mdV[VZ] = 0.;
        if (back.magVec() < .1) back = LLVector3d(1., 0., 0.);
        back.normVec();
        const F64 reach = llclamp(F64(object->getScale().magVec()) * 1.4 + 2., 3., 40.);
        gAgentCamera.setFocusOnAvatar(false, ANIMATE);
        gAgentCamera.setCameraPosAndFocusGlobal(at + back * reach + LLVector3d(0., 0., reach * .35), at, row.id);
    }
    else if (action == "teleport")
    {
        LLVector3d back = gAgent.getPositionGlobal() - at;
        back.mdV[VZ] = 0.;
        if (back.magVec() < .1) back = LLVector3d(1., 0., 0.);
        back.normVec();
        gAgent.teleportViaLocation(at + back * llclamp(F64(object->getScale().magVec()) * .6 + 1., 1.5, 12.));
    }
    else if (action == "inspect")
    {
        LLSelectMgr::getInstance()->selectObjectAndFamily(object);
        LLFloaterReg::showInstance("inspect");
    }
}

void LLFloaterAeloAreaSearch::draw()
{
    clearScrollBars();
    // Minimized, only the title bar shows; the custom painting would spill out of it.
    if (isMinimized()) { mHits.clear(); LLFloater::draw(); return; }
    mHits.clear();
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    if (secondsNow() >= mNextRebuild)
    {
        rebuild();
        mNextRebuild = secondsNow() + .5;
    }

    AeloRPDraw::card(getLocalRect(), false, 16.f);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 44, H - 10, W - 12, H - 42);
        if (close->getRect() != box) close->setShape(box);
    }
    AeloRPDraw::icon("path:c10.5,10.5,6|15,15 20,20", LLRect(20, H - 16, 40, H - 36), c.text, 2.f);
    write(font("Huge", true), "Area search", 48, H - 26, c.text);
    write(font("Medium", false), mTotal ? llformat("%d objects \xC2\xB7 %d named", mTotal, mNamed) : std::string("Looking around\xE2\x80\xA6"),
        48 + font("Huge", true)->getWidth("Area search") + 14, H - 27, c.muted, LLFontGL::LEFT, W - 260);

    // Search field
    const LLRect field(16, H - 58, W - 16, H - 96);
    if (mFilter->getRect() != field) mFilter->setShape(field);
    AeloRPDraw::icon("path:c10.5,10.5,6|15,15 20,20", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted, 1.8f);

    // What and how far
    S32 x = 16;
    const S32 chipY = H - 120;
    const auto* cf = font("Medium", true);
    const auto chip = [&](const std::string& label, bool on, std::function<void()> click)
    {
        const S32 w = cf->getWidth(label) + 24;
        const LLRect box(x, chipY + 14, x + w, chipY - 14);
        const LLColor4 face = on ? c.accent : c.text % (over(box) ? .12f : .06f);
        Draw::rounded(box, 14.f, face, face);
        write(cf, label, box.getCenterX(), chipY, on ? (c.light ? LLColor4::white : LLColor4(.06f, .07f, .12f, 1.f)) : c.text, LLFontGL::HCENTER);
        hit(box, std::move(click));
        x += w + 6;
    };
    for (const auto& [id, label] : kinds)
    {
        const std::string kind = id;
        chip(label, mKind == kind, [this, kind] { mKind = kind; mScroll = 0; mNextRebuild = 0.; });
    }
    x += 14;
    for (const auto& [metres, label] : ranges)
    {
        const S32 range = metres;
        chip(label, mRange == range, [this, range] { mRange = range; mScroll = 0; mNextRebuild = 0.; });
    }

    // Results
    const LLRect area(10, chipY - 26, W - 18, 12);
    S32 total = 0;
    for (const auto& row : mRows) total += row.id == mSelected ? openRowHeight : rowHeight;
    mMaxScroll = llmax(0, total - area.getHeight());
    mScroll = llclamp(mScroll, 0, mMaxScroll);
    scrollBar(area, area.mRight + 6, mMaxScroll, mScroll, c.text);
    {
        LLLocalClipRect clip(area);
        S32 y = area.mTop + mScroll;
        for (const auto& row : mRows)
        {
            const bool open = row.id == mSelected;
            const S32 h = open ? openRowHeight : rowHeight;
            const LLRect box(area.mLeft, y, area.mRight, y - h + 4);
            y -= h;
            if (box.mBottom > area.mTop || box.mTop < area.mBottom) continue;
            if (open) Draw::rounded(box, 12.f, c.accent % .12f, c.accent % .12f);
            else if (over(box)) Draw::rounded(box, 12.f, c.text % .06f, c.text % .06f);
            const S32 cy = box.mTop - rowHeight / 2 + 2;
            const LLRect badge(box.mLeft + 10, cy + 18, box.mLeft + 46, cy - 18);
            const LLColor4 tint = row.forSale ? c.warn : row.scripted ? c.accent : c.muted;
            Draw::rounded(badge, 10.f, tint % .18f, tint % .18f);
            AeloRPDraw::icon(row.scripted ? "path:8,7 3,12 8,17|16,7 21,12 16,17|13.5,5 10.5,19" :
                "path:12,3 20,7.5 20,16.5 12,21 4,16.5 4,7.5 12,3|4,7.5 12,12 20,7.5|12,12 12,21",
                LLRect(badge.getCenterX() - 9, cy + 9, badge.getCenterX() + 9, cy - 9), tint, 1.7f);
            const S32 tx = badge.mRight + 12, right = box.mRight - 12;
            const std::string distance = row.distance < 10. ? llformat("%.1f m", row.distance) : llformat("%.0f m", row.distance);
            const S32 dw = font("Medium", true)->getWidth(distance) + 34;
            write(font("Large", true), row.name, tx, cy + 9, row.known ? c.text : c.muted, LLFontGL::LEFT, right - tx - dw);
            std::string detail = row.owner;
            if (row.forSale) detail += std::string(detail.empty() ? "" : " \xC2\xB7 ") + (row.price > 0 ? "For sale L$" + std::to_string(row.price) : "For sale");
            if (!row.description.empty() && row.description != "(No Description)") detail += std::string(detail.empty() ? "" : " \xC2\xB7 ") + row.description;
            write(font("Medium", false), detail, tx, cy - 10, c.muted, LLFontGL::LEFT, right - tx - dw);
            // Distance with an arrow pointing the way, relative to where you face.
            write(font("Medium", true), distance, right, cy, c.text, LLFontGL::RIGHT);
            {
                const F32 a = (90.f + row.bearing) * DEG_TO_RAD;
                const S32 ax = right - dw + 14, ay = cy;
                const F32 dx = std::cos(a), dy = std::sin(a);
                gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
                gGL.color4fv(c.accent.mV);
                gGL.begin(LLRender::TRIANGLES);
                gGL.vertex2f(ax + dx * 8.f, ay + dy * 8.f);
                gGL.vertex2f(ax - dx * 5.f - dy * 5.f, ay - dy * 5.f + dx * 5.f);
                gGL.vertex2f(ax - dx * 5.f + dy * 5.f, ay - dy * 5.f - dx * 5.f);
                gGL.end();
                gGL.color4f(1.f, 1.f, 1.f, 1.f);
            }
            const LLUUID id = row.id;
            const Row copy = row;
            hit(box, [this, id] { mSelected = mSelected == id ? LLUUID::null : id; }, [this, copy] { act("look", copy); });
            if (open)
            {
                const std::array<std::pair<const char*, const char*>, 4> actions{{{"beacon", "Beacon"}, {"look", "Look at"}, {"teleport", "Teleport"}, {"inspect", "Inspect"}}};
                const S32 gap = 8, bw = (box.getWidth() - 20 - gap * 3) / 4;
                for (size_t i = 0; i < actions.size(); ++i)
                {
                    const LLRect b(box.mLeft + 10 + S32(i) * (bw + gap), box.mBottom + 44, box.mLeft + 10 + S32(i) * (bw + gap) + bw, box.mBottom + 12);
                    const bool primary = i == 0;
                    const LLColor4 face = primary ? (over(b) ? Draw::mix(c.accent, LLColor4::white, .12f) : c.accent) : c.text % (over(b) ? .14f : .07f);
                    Draw::rounded(b, 16.f, face, face);
                    write(font("Medium", true), actions[i].second, b.getCenterX(), b.getCenterY(),
                        primary ? (c.light ? LLColor4::white : LLColor4(.06f, .07f, .12f, 1.f)) : c.text, LLFontGL::HCENTER);
                    const std::string action = actions[i].first;
                    hit(b, [this, action, copy] { act(action, copy); });
                }
            }
        }
        if (mRows.empty())
            write(font("Large", false), mTotal ? "Nothing here matches that search." : "No objects around you yet.",
                area.getCenterX(), area.mTop - 50, c.muted, LLFontGL::HCENTER, area.getWidth());
    }
    LLFloater::draw();
}

bool LLFloaterAeloAreaSearch::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    // Our own buttons and sliders come first: the window drag handle lies under the
    // whole card and would otherwise take the click (and drag the window).
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        bringToFront(x, y);
        if (it->click) { const auto click = it->click; click(); }
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloAreaSearch::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        if (it->twice) { const auto twice = it->twice; twice(); }
        return true;
    }
    return LLFloater::handleDoubleClick(x, y, mask);
}

bool LLFloaterAeloAreaSearch::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    mMouseX = x;
    mMouseY = y;
    for (const auto& hit : mHits)
        if (hit.rect.pointInRect(x, y))
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloAreaSearch::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    mScroll = llclamp(mScroll + clicks * 54, 0, mMaxScroll);
    return true;
}
