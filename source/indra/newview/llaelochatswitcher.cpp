/** Jump to a chat (Ctrl+J). SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelochatswitcher.h"
#include "llaelolinktext.h"

#include "llaeloavatarportrait.h"
#include "llagent.h"
#include "llaurexaprofiledraw.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcallingcard.h"
#include "llconversationmodel.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterimcontainer.h"
#include "llframetimer.h"
#include "llgroupactions.h"
#include "llimview.h"
#include "llkeyboard.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "llstring.h"
#include "llworld.h"
#include <algorithm>
#include <set>

namespace
{
constexpr S32 rowHeight = 52;

std::string lowered(std::string text)
{
    LLStringUtil::toLower(text);
    return text;
}

bool matches(const std::string& name, const std::string& query)
{
    return query.empty() || lowered(name).find(query) != std::string::npos;
}

std::string avatarName(const LLUUID& id)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string();
}
}

bool LLFloaterAeloChatSwitcher::postBuild()
{
    auto* field = getChild<LLLineEditor>("jump_query");
    field->setKeystrokeCallback([](LLLineEditor*, void* data)
    {
        auto* self = static_cast<LLFloaterAeloChatSwitcher*>(data);
        self->mSelected = 0;
        self->mScroll = 0;
        self->mNextRebuild = 0.;
    }, this);
    field->setCommitCallback([this](LLUICtrl*, const LLSD&) { choose(mSelected); });
    return true;
}

void LLFloaterAeloChatSwitcher::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    auto* field = getChild<LLLineEditor>("jump_query");
    field->setText(LLStringUtil::null);
    mQuery = "\x01";
    mSelected = 0;
    mScroll = 0;
    mNextRebuild = 0.;
    center();
    field->setFocus(true);
}

void LLFloaterAeloChatSwitcher::onFocusLost()
{
    LLFloater::onFocusLost();
    // A quick switcher: it goes away when you click elsewhere.
    if (getVisible()) closeFloater();
}

void LLFloaterAeloChatSwitcher::rebuild()
{
    std::string query = getChild<LLLineEditor>("jump_query")->getText();
    LLStringUtil::trim(query);
    query = lowered(query);
    mQuery = query;
    mNextRebuild = LLFrameTimer::getElapsedSeconds() + 1.;
    mResults.clear();
    std::set<LLUUID> seen; // a person shows once, as their chat when they have one

    // Open conversations first, unread before the rest.
    if (auto* container = LLFloaterIMContainer::findInstance())
        for (const auto& [id, item] : container->aeloConversations())
        {
            if (!item) continue;
            Result result;
            result.kind = Result::Chat;
            result.id = id;
            const bool nearby = item->getType() == LLConversationItem::CONV_SESSION_NEARBY;
            result.name = nearby ? std::string("Nearby chat") : item->getDisplayName();
            if (!matches(result.name, query)) continue;
            if (!nearby && LLIMModel::instanceExists())
            {
                result.unread = LLIMModel::getInstance()->getNumUnread(id);
                result.avatar = item->getType() == LLConversationItem::CONV_SESSION_1_ON_1 ? LLIMModel::getInstance()->getOtherParticipantID(id) : LLUUID::null;
                if (const auto* session = LLIMModel::getInstance()->findIMSession(id); session && !session->mMsgs.empty())
                    result.detail = AeloLinkText::readable(session->mMsgs.front()["message"].asString());
            }
            if (nearby) result.detail = "People around you";
            if (result.unread > 0) result.detail = std::to_string(result.unread) + " new \xC2\xB7 " + result.detail;
            if (result.avatar.notNull()) seen.insert(result.avatar);
            seen.insert(id);
            mResults.push_back(result);
        }
    std::stable_sort(mResults.begin(), mResults.end(), [](const Result& a, const Result& b) { return (a.unread > 0) > (b.unread > 0); });

    // Friends, online first.
    {
        LLAvatarTracker::buddy_map_t buddies;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        std::vector<Result> friends;
        for (const auto& [id, relationship] : buddies)
        {
            if (seen.count(id)) continue;
            const std::string name = avatarName(id);
            if (name.empty() || !matches(name, query)) continue;
            Result result;
            result.kind = Result::Friend;
            result.id = result.avatar = id;
            result.name = name;
            const bool online = relationship && relationship->isOnline();
            result.detail = online ? "Friend \xC2\xB7 online" : "Friend";
            result.unread = online ? 1 : 0; // only for sorting
            friends.push_back(result);
            seen.insert(id);
        }
        std::stable_sort(friends.begin(), friends.end(), [](const Result& a, const Result& b) { return a.unread > b.unread; });
        for (auto& f : friends) { f.unread = 0; mResults.push_back(f); }
    }

    // People nearby.
    if (LLWorld::instanceExists())
    {
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        LLWorld::getInstance()->getAvatars(&ids, &positions, gAgent.getPositionGlobal(), 96.f);
        for (size_t i = 0; i < ids.size(); ++i)
        {
            const LLUUID& id = ids[i];
            if (id == gAgentID || seen.count(id)) continue;
            const std::string name = avatarName(id);
            if (name.empty() || !matches(name, query)) continue;
            Result result;
            result.kind = Result::Nearby;
            result.id = result.avatar = id;
            result.name = name;
            const F64 metres = i < positions.size() ? (positions[i] - gAgent.getPositionGlobal()).magVec() : 0.;
            result.detail = "Nearby now \xC2\xB7 " + std::to_string(S32(metres + .5)) + " m away";
            mResults.push_back(result);
            seen.insert(id);
        }
    }

    // Your groups.
    for (const auto& group : gAgent.mGroups)
    {
        if (seen.count(group.mID) || !matches(group.mName, query)) continue;
        Result result;
        result.kind = Result::Group;
        result.id = group.mID;
        result.name = group.mName;
        result.detail = "Group";
        mResults.push_back(result);
    }

    // Without a search, keep it short: chats, then online friends.
    if (query.empty() && mResults.size() > 40) mResults.resize(40);
    if (mSelected >= mResults.size()) mSelected = mResults.empty() ? 0 : mResults.size() - 1;
}

void LLFloaterAeloChatSwitcher::choose(size_t index)
{
    if (index >= mResults.size()) return;
    const Result result = mResults[index];
    closeFloater();
    switch (result.kind)
    {
    case Result::Chat:
        if (auto* container = LLFloaterIMContainer::getInstance()) container->showConversation(result.id);
        break;
    case Result::Friend:
    case Result::Nearby:
        LLAvatarActions::startIM(result.id);
        break;
    case Result::Group:
        LLGroupActions::startIM(result.id);
        break;
    }
}

bool LLFloaterAeloChatSwitcher::handleKeyHere(KEY key, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleKeyHere(key, mask);
    if (key == KEY_ESCAPE) { closeFloater(); return true; }
    if ((key == KEY_DOWN || key == KEY_UP) && !mResults.empty())
    {
        if (key == KEY_DOWN) mSelected = std::min(mSelected + 1, mResults.size() - 1);
        else if (mSelected) --mSelected;
        mRevealSelection = true;
        return true;
    }
    if (key == KEY_RETURN) { choose(mSelected); return true; }
    return LLFloater::handleKeyHere(key, mask);
}

bool LLFloaterAeloChatSwitcher::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    for (const auto& [box, index] : mHits)
        if (box.pointInRect(x, y)) { choose(index); return true; }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloChatSwitcher::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    mScroll = std::max(0, mScroll + clicks * rowHeight);
    return true;
}

void LLFloaterAeloChatSwitcher::draw()
{
    clearScrollBars();
    if (isMinimized()) { LLFloater::draw(); return; }
    auto* field = getChild<LLLineEditor>("jump_query");
    {
        std::string query = field->getText();
        LLStringUtil::trim(query);
        if (lowered(query) != mQuery || LLFrameTimer::getElapsedSeconds() >= mNextRebuild) rebuild();
    }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    AeloRPDraw::card(getLocalRect(), false, 18.f);
    const LLRect box(46, H - 12, W - 70, H - 48);
    if (field->getRect() != box) field->setShape(box);
    gl_rect_2d(1, H - 58, W - 1, H - 59, c.text % .08f);
    gl_rect_2d(1, 44, W - 1, 43, c.text % .08f);
    LLFloater::draw();

    AeloRPDraw::icon("search", LLRect(18, H - 22, 36, H - 40), c.muted);
    if (field->getText().empty() && !field->hasFocus())
        AeloRPDraw::text("Jump to a chat or person", box.mLeft + 4, box.getCenterY(), c.muted, false, box.getWidth(), 0, false);
    {
        const LLRect esc(W - 56, H - 20, W - 18, H - 40);
        AurexaProfileDraw::rounded(esc, 6.f, c.text % .08f, c.text % .08f);
        AeloRPDraw::text("Esc", esc.getCenterX(), esc.getCenterY(), c.muted, true, 36, 1);
    }

    mHits.clear();
    S32 mx = 0, my = 0;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    const LLRect area(8, H - 64, W - 14, 50);
    const S32 content = S32(mResults.size()) * rowHeight;
    // Keep the chosen row in view as Up and Down move it.
    if (mRevealSelection)
    {
        const S32 selTop = S32(mSelected) * rowHeight;
        if (selTop < mScroll) mScroll = selTop;
        if (selTop + rowHeight > mScroll + area.getHeight()) mScroll = selTop + rowHeight - area.getHeight();
        mRevealSelection = false;
    }
    mScroll = llclamp(mScroll, 0, std::max(0, content - area.getHeight()));
    scrollBar(area, area.mRight + 6, content - area.getHeight(), mScroll, c.text);
    {
        LLLocalClipRect clip(area);
        S32 y = area.mTop + mScroll;
        for (size_t i = 0; i < mResults.size(); ++i, y -= rowHeight)
        {
            const LLRect row(area.mLeft, y, area.mRight, y - rowHeight);
            if (row.mBottom > area.mTop) continue;
            if (row.mTop < area.mBottom) break;
            const Result& r = mResults[i];
            LLRect visible = row;
            visible.intersectWith(area);
            if (!isScrolling() && visible.pointInRect(mx, my) && (mx != mLastMouseX || my != mLastMouseY)) mSelected = i;
            if (i == mSelected) AurexaProfileDraw::rounded(row, 12.f, c.accent % .18f, c.accent % .18f);
            mHits.emplace_back(visible, i);
            const S32 cy = row.getCenterY();
            const LLRect circle(row.mLeft + 12, cy + 18, row.mLeft + 48, cy - 18);
            if (r.avatar.notNull()) AeloAvatarPortrait::draw(r.avatar, r.name, circle);
            else
            {
                AurexaProfileDraw::rounded(circle, 10.f, c.accent % .3f, c.accent % .3f);
                AeloRPDraw::text(r.name.empty() ? std::string("?") : r.name.substr(0, 1), circle.getCenterX(), cy, c.text, true, 30, 1, false);
            }
            constexpr const char* kinds[]{"Chat", "Friend", "Nearby", "Group"};
            const std::string kind = kinds[r.kind];
            const S32 kw = AeloRPDraw::textWidth(kind, false);
            AeloRPDraw::text(kind, row.mRight - 14, cy, c.muted, false, kw + 4, 2);
            const S32 textRight = row.mRight - 24 - kw;
            if (r.avatar.notNull()) AeloAvatarPortrait::name(r.avatar, r.name, row.mLeft + 60, cy + 9, textRight - row.mLeft - 60, c.text);
            else AeloRPDraw::text(r.name, row.mLeft + 60, cy + 9, c.text, true, textRight - row.mLeft - 60);
            AeloRPDraw::text(r.detail, row.mLeft + 60, cy - 10, r.unread > 0 ? c.text : c.muted, false, textRight - row.mLeft - 60);
        }
    }
    mLastMouseX = mx;
    mLastMouseY = my;
    if (mResults.empty())
        AeloRPDraw::text(mQuery.empty() ? "No chats yet." : "Nobody by that name in your chats, friends, nearby or groups.",
            W / 2, area.getCenterY(), c.muted, false, W - 60, 1, false);
    AeloRPDraw::text("Enter opens it \xC2\xB7 Up and Down choose \xC2\xB7 Esc closes", 18, 22, c.muted, false, W - 36);
}
