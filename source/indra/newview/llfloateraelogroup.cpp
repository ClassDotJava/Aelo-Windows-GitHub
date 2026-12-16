/** Aelo group window from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelogroup.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexacomponents.h"
#include "llagent.h"
#include "llavataractions.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llclipboard.h"
#include "llfloatergroupinvite.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llgroupactions.h"
#include "llgroupmgr.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llwindow.h"
#include <algorithm>
#include <array>
#include <tuple>

// The stock group window, kept in llgroupactions.cpp.
void aeloShowClassicGroup(const LLUUID& group_id, bool expand_notices_tab);

namespace
{
namespace Draw = AurexaProfileDraw;

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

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

// Word wrap for the charter; keeps the author's own line breaks.
std::vector<std::string> wrap(const LLFontGL* f, const std::string& text, S32 width)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size())
    {
        const size_t end = std::min(text.find('\n', start), text.size());
        std::string paragraph = text.substr(start, end - start);
        LLStringUtil::trim(paragraph);
        start = end + 1;
        if (paragraph.empty()) { lines.emplace_back(); continue; }
        std::string line;
        size_t at = 0;
        while (at < paragraph.size())
        {
            size_t next = paragraph.find(' ', at);
            if (next == std::string::npos) next = paragraph.size();
            const std::string word = paragraph.substr(at, next - at);
            const std::string trial = line.empty() ? word : line + " " + word;
            if (!line.empty() && f->getWidth(trial) > width) { lines.push_back(line); line = word; }
            else line = trial;
            at = next + 1;
        }
        if (!line.empty()) lines.push_back(line);
    }
    while (!lines.empty() && lines.back().empty()) lines.pop_back();
    return lines;
}

void ring(const LLRect& box, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(box.mLeft), r = F32(box.mRight), b = F32(box.mBottom), t = F32(box.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - b) * .5f));
    constexpr S32 steps = 12;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 corner = 0; corner <= 4; ++corner)
        for (S32 i = 0; i <= (corner == 4 ? 0 : steps); ++i)
        {
            const S32 c = corner % 4;
            const F32 angle = (F32(c) * 90.f + F32(i) * 90.f / F32(steps)) * DEG_TO_RAD;
            const F32 nx = std::cos(angle), ny = std::sin(angle);
            const F32 cx = c == 0 || c == 3 ? r - radius : l + radius;
            const F32 cy = c < 2 ? t - radius : b + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

std::string personName(const LLUUID& id)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string("Loading\xE2\x80\xA6");
}

std::string initial(const std::string& name)
{
    if (name.empty()) return "?";
    size_t length = 1;
    if ((unsigned char)name[0] >= 0x80)
        while (length < name.size() && ((unsigned char)name[length] & 0xC0) == 0x80) ++length;
    auto out = name.substr(0, length);
    LLStringUtil::toUpper(out);
    return out;
}

LLColor4 avatarColor(const LLUUID& id)
{
    static const LLColor4 palette[] = {
        LLColor4(.478f, .612f, .776f, 1.f), LLColor4(.788f, .561f, .420f, 1.f), LLColor4(.561f, .702f, .541f, 1.f),
        LLColor4(.612f, .478f, .776f, 1.f), LLColor4(.776f, .627f, .478f, 1.f), LLColor4(.435f, .659f, .659f, 1.f)};
    return palette[id.mData[0] % 6];
}

std::string thousands(S32 value)
{
    std::string digits = std::to_string(llmax(0, value)), out;
    for (size_t i = 0; i < digits.size(); ++i)
    {
        if (i && (digits.size() - i) % 3 == 0) out += ',';
        out += digits[i];
    }
    return out;
}

const LLGroupData* membership(const LLUUID& group)
{
    for (const auto& data : gAgent.mGroups)
        if (data.mID == group) return &data;
    return nullptr;
}

constexpr S32 memberRow = 52;
}

void LLFloaterAeloGroup::showClassic(const LLUUID& group, bool notices)
{
    aeloShowClassicGroup(group, notices);
}

bool LLFloaterAeloGroup::postBuild()
{
    setBackgroundVisible(false);
    mFilter = getChild<LLLineEditor>("member_filter");
    mFilter->setKeystrokeCallback([](LLLineEditor*, void* data) { static_cast<LLFloaterAeloGroup*>(data)->mScroll = 0; }, this);
    return true;
}

void LLFloaterAeloGroup::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    const LLUUID group = key.asUUID();
    if (group.notNull() && group != mGroup)
    {
        mGroup = group;
        mTab = "about";
        mScroll = 0;
        mMembersAsked = mTitlesOpen = mConfirmLeave = false;
        if (mFilter) mFilter->clear();
    }
    request(false);
}

void LLFloaterAeloGroup::request(bool members)
{
    if (mGroup.isNull()) return;
    auto& manager = LLGroupMgr::instance();
    manager.sendGroupPropertiesRequest(mGroup);
    if (gAgent.isInGroup(mGroup)) manager.sendGroupTitlesRequest(mGroup);
    if (members && !mMembersAsked)
    {
        mMembersAsked = true;
        auto* data = manager.getGroupData(mGroup);
        if (!data || (!data->isMemberDataComplete() && !data->isMemberDataPending())) manager.sendCapGroupMembersRequest(mGroup);
    }
    mNextRequest = secondsNow() + 30.;
}

void LLFloaterAeloGroup::hit(const LLRect& box, std::function<void()> click, std::function<void()> twice)
{
    mHits.push_back({box, std::move(click), std::move(twice)});
}

bool LLFloaterAeloGroup::over(const LLRect& box) const
{
    return box.pointInRect(mMouseX, mMouseY);
}

void LLFloaterAeloGroup::pill(const std::string& label, const std::string& icon, const LLRect& box, bool primary, std::function<void()> click)
{
    const auto c = AeloRPDraw::colors();
    const bool hover = over(box);
    if (primary)
    {
        const LLColor4 face = hover ? Draw::mix(c.accent, LLColor4::white, .12f) : c.accent;
        Draw::rounded(box, box.getHeight() * .5f, face, face);
    }
    else
    {
        const LLColor4 face = c.text % (hover ? .12f : .06f);
        Draw::rounded(box, box.getHeight() * .5f, face, face);
        ring(box, box.getHeight() * .5f, 1.f, c.text % .14f);
    }
    const LLColor4 ink = primary ? (c.light ? LLColor4::white : LLColor4(.06f, .07f, .12f, 1.f)) : c.text;
    const auto* f = font("Medium", true);
    S32 x = box.getCenterX() - (f->getWidth(label) + (icon.empty() ? 0 : 22)) / 2;
    if (!icon.empty())
    {
        AeloRPDraw::icon(icon, LLRect(x, box.getCenterY() + 8, x + 16, box.getCenterY() - 8), ink, 1.8f);
        x += 22;
    }
    write(f, label, x, box.getCenterY(), ink);
    if (click) hit(box, std::move(click));
}

void LLFloaterAeloGroup::drawAbout(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    auto* data = LLGroupMgr::instance().getGroupData(mGroup);
    const auto* body = font("Large", false);
    const S32 lineH = body->getLineHeight() + 5;
    const auto* mine = membership(mGroup);
    const bool member = mine != nullptr;

    LLLocalClipRect clip(area);
    S32 y = area.mTop + mScroll - 14;
    write(font("Medium", true), "ABOUT", area.mLeft, y, c.muted);
    y -= 26;
    const std::string charter = data && !data->mCharter.empty() ? data->mCharter :
        data && data->isGroupPropertiesDataComplete() ? "This group hasn't written a description yet." : "Loading\xE2\x80\xA6";
    for (const auto& line : wrap(body, charter, area.getWidth() - 8))
    {
        write(body, line, area.mLeft, y, c.text, LLFontGL::LEFT, area.getWidth());
        y -= lineH;
    }
    y -= 18;

    if (member)
    {
        write(font("Medium", true), "YOUR MEMBERSHIP", area.mLeft, y, c.muted);
        y -= 30;
        const auto toggle = [&](const std::string& label, const std::string& detail, bool on, std::function<void()> change)
        {
            const LLRect row(area.mLeft, y + 22, area.mRight, y - 22);
            if (over(row)) Draw::rounded(row, 12.f, c.text % .05f, c.text % .05f);
            write(font("Large", true), label, row.mLeft + 10, y + 8, c.text, LLFontGL::LEFT, row.getWidth() - 80);
            write(font("Medium", false), detail, row.mLeft + 10, y - 10, c.muted, LLFontGL::LEFT, row.getWidth() - 80);
            const LLRect track(row.mRight - 52, y + 12, row.mRight - 10, y - 12);
            const LLColor4 face = on ? c.accent : c.text % .2f;
            Draw::rounded(track, 12.f, face, face);
            const S32 knob = on ? track.mRight - 21 : track.mLeft + 3;
            Draw::ellipse(LLRect(knob, track.mTop - 3, knob + 18, track.mBottom + 3), LLColor4::white);
            hit(row, std::move(change));
            y -= 52;
        };
        const LLUUID group = mGroup;
        const bool notices = mine->mAcceptNotices, profile = mine->mListInProfile;
        toggle("Show the group tag", "Your title appears over your name", gAgent.getGroupID() == mGroup,
            [group] { LLGroupActions::activate(gAgent.getGroupID() == group ? LLUUID::null : group); });
        toggle("Receive notices", "Announcements from the group arrive as notices", notices,
            [group, notices, profile] { gAgent.setUserGroupFlags(group, !notices, profile); });
        toggle("Show in my profile", "Lists this group on your profile", profile,
            [group, notices, profile] { gAgent.setUserGroupFlags(group, notices, !profile); });
        y -= 6;
    }

    // Quiet links at the bottom of the page.
    const auto* link = font("Medium", true);
    S32 x = area.mLeft;
    const auto addLink = [&](const std::string& label, const LLColor4& color, std::function<void()> click)
    {
        const S32 w = link->getWidth(label);
        const LLRect box(x - 6, y + 14, x + w + 6, y - 14);
        if (over(box)) Draw::rounded(box, 8.f, c.text % .07f, c.text % .07f);
        write(link, label, x, y, color);
        hit(box, std::move(click));
        x += w + 26;
    };
    const LLUUID group = mGroup;
    addLink("All settings", c.accent, [group] { LLFloaterAeloGroup::showClassic(group, false); });
    addLink("Copy link", c.accent, [this, group]
    {
        const auto url = utf8str_to_wstring("secondlife:///app/group/" + group.asString() + "/about");
        LLClipboard::instance().copyToClipboard(url, 0, S32(url.size()));
        mToast = "Group link copied";
        mToastUntil = secondsNow() + 2.5;
    });
    if (member)
    {
        const bool asking = mConfirmLeave && secondsNow() < mLeaveUntil;
        addLink(asking ? "Click again to leave" : "Leave group", c.bad, [this, group, asking]
        {
            if (!asking) { mConfirmLeave = true; mLeaveUntil = secondsNow() + 4.; return; }
            mConfirmLeave = false;
            LLGroupActions::leave(group);
        });
    }
    y -= 30;
    mMaxScroll = llmax(0, (area.mTop + mScroll) - y - area.getHeight());
}

void LLFloaterAeloGroup::drawMembers(const LLRect& listArea)
{
    const auto c = AeloRPDraw::colors();
    auto* data = LLGroupMgr::instance().getGroupData(mGroup);
    const LLRect field(listArea.mLeft, listArea.mTop, listArea.mRight, listArea.mTop - 36);
    if (mFilter->getRect() != field) mFilter->setShape(field);
    AeloRPDraw::icon("path:c10.5,10.5,6|15,15 20,20", LLRect(field.mLeft + 10, field.getCenterY() + 8, field.mLeft + 26, field.getCenterY() - 8), c.muted, 1.8f);
    const LLRect area(listArea.mLeft, field.mBottom - 10, listArea.mRight, listArea.mBottom);
    if (!data || !data->isMemberDataComplete())
    {
        write(font("Large", false), gAgent.isInGroup(mGroup) || (data && data->mMemberCount) ? "Loading members\xE2\x80\xA6" : "Members are visible to people in the group.",
            area.getCenterX(), area.mTop - 40, c.muted, LLFontGL::HCENTER, area.getWidth());
        return;
    }
    struct Member { LLUUID id; std::string name, title, status; bool online, owner; };
    std::vector<Member> members;
    std::string filter = mFilter->getText();
    LLStringUtil::toLower(filter);
    for (const auto& [id, member] : data->mMembers)
    {
        if (!member) continue;
        Member row{id, personName(id), member->getTitle(), member->getOnlineStatus(), false, member->isOwner()};
        row.online = row.status == "Online" || row.status == "online";
        if (!filter.empty())
        {
            auto hay = row.name + " " + row.title;
            LLStringUtil::toLower(hay);
            if (hay.find(filter) == std::string::npos) continue;
        }
        members.push_back(row);
    }
    std::sort(members.begin(), members.end(), [](const Member& a, const Member& b)
    {
        if (a.online != b.online) return a.online;
        if (a.owner != b.owner) return a.owner;
        return LLStringUtil::compareDict(a.name, b.name) < 0;
    });
    mMaxScroll = llmax(0, S32(members.size()) * memberRow - area.getHeight());
    mScroll = llclamp(mScroll, 0, mMaxScroll);
    LLLocalClipRect clip(area);
    S32 y = area.mTop + mScroll;
    for (const auto& member : members)
    {
        const LLRect row(area.mLeft, y, area.mRight, y - memberRow + 4);
        y -= memberRow;
        if (row.mBottom > area.mTop || row.mTop < area.mBottom) continue;
        if (over(row)) Draw::rounded(row, 12.f, c.text % .06f, c.text % .06f);
        const S32 cy = row.getCenterY();
        const LLRect face(row.mLeft + 8, cy + 18, row.mLeft + 44, cy - 18);
        Draw::ellipse(face, avatarColor(member.id));
        write(font("Large", true), initial(member.name), face.getCenterX(), cy, LLColor4::white, LLFontGL::HCENTER);
        if (member.online)
        {
            const LLRect dot(face.mRight - 11, face.mBottom + 11, face.mRight + 1, face.mBottom - 1);
            Draw::ellipse(dot, c.surface);
            LLRect inner = dot; inner.stretch(-2);
            Draw::ellipse(inner, c.good);
        }
        const S32 tx = face.mRight + 12, right = row.mRight - 12;
        std::string status = member.online ? "Online" : member.status;
        const S32 statusW = font("Medium", false)->getWidth(status) + 10;
        write(font("Large", true), member.name, tx, cy + 9, c.text, LLFontGL::LEFT, right - tx - statusW - 70);
        if (member.owner)
        {
            const S32 nameW = llmin(font("Large", true)->getWidth(member.name), right - tx - statusW - 70);
            const LLRect badge(tx + nameW + 8, cy + 18, tx + nameW + 58, cy);
            Draw::rounded(badge, 8.f, c.accent % .22f, c.accent % .22f);
            write(font("Small", true), "Owner", badge.getCenterX(), badge.getCenterY(), c.accent, LLFontGL::HCENTER);
        }
        write(font("Medium", false), member.title.empty() ? "Member" : member.title, tx, cy - 10, c.muted, LLFontGL::LEFT, right - tx - statusW);
        write(font("Medium", false), status, right, cy, member.online ? c.good : c.muted, LLFontGL::RIGHT);
        const LLUUID id = member.id;
        hit(row, [id] { LLAvatarActions::showProfile(id); }, [id] { LLAvatarActions::startIM(id); });
    }
    if (members.empty())
        write(font("Large", false), "No one matches that search.", area.getCenterX(), area.mTop - 40, c.muted, LLFontGL::HCENTER);
}

void LLFloaterAeloGroup::draw()
{
    clearScrollBars();
    // Minimized, only the title bar shows; the custom painting would spill out of it.
    if (isMinimized()) { mHits.clear(); LLFloater::draw(); return; }
    mHits.clear();
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    if (secondsNow() >= mNextRequest) request(mTab == "members");
    auto* data = LLGroupMgr::instance().getGroupData(mGroup);
    const bool member = gAgent.isInGroup(mGroup);

    AeloRPDraw::card(getLocalRect(), false, 16.f);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 44, H - 10, W - 12, H - 42);
        if (close->getRect() != box) close->setShape(box);
    }

    // Banner: the group's colour wash behind the insignia.
    const LLRect banner(1, H - 1, W - 1, H - 118);
    Draw::rounded(banner, 15.f, c.accent % .34f, c.accent % .03f);
    const LLRect insignia(24, H - 52, 112, H - 140);
    Draw::rounded(LLRect(insignia.mLeft - 4, insignia.mTop + 4, insignia.mRight + 4, insignia.mBottom - 4), 24.f, c.surface, c.surface);
    LLPointer<LLViewerFetchedTexture> picture;
    if (data && data->mInsigniaID.notNull())
        picture = LLViewerTextureManager::getFetchedTexture(data->mInsigniaID, FTT_DEFAULT, true, LLGLTexture::BOOST_UI);
    if (picture.notNull() && picture->hasGLTexture())
        Draw::rounded(insignia, 20.f, LLColor4::white, LLColor4::white, picture.get());
    else
    {
        const std::string name = data ? data->mName : std::string();
        Draw::rounded(insignia, 20.f, Draw::mix(c.accent, LLColor4::white, .15f), Draw::mix(c.accent, LLColor4::black, .25f));
        write(font("AeloLoginDisplay", true), initial(name), insignia.getCenterX(), insignia.getCenterY(), LLColor4::white, LLFontGL::HCENTER);
    }

    // Name, founder and the facts that matter before joining.
    const S32 tx = insignia.mRight + 18;
    const std::string name = data && !data->mName.empty() ? data->mName : "Loading\xE2\x80\xA6";
    write(font("Huge", true), name, tx, H - 88, c.text, LLFontGL::LEFT, W - tx - 24);
    if (data && data->mFounderID.notNull())
    {
        const std::string founder = "Founded by " + personName(data->mFounderID);
        write(font("Medium", false), founder, tx, H - 112, c.muted, LLFontGL::LEFT, W - tx - 24);
        const S32 fw = llmin(font("Medium", false)->getWidth(founder), W - tx - 24);
        const LLUUID founderId = data->mFounderID;
        hit(LLRect(tx, H - 102, tx + fw, H - 122), [founderId] { LLAvatarActions::showProfile(founderId); });
    }
    S32 x = 24;
    const S32 chipY = H - 166;
    const auto chip = [&](const std::string& label, const LLColor4& tint)
    {
        const auto* f = font("Medium", true);
        const S32 w = f->getWidth(label) + 22;
        const LLRect box(x, chipY + 13, x + w, chipY - 13);
        Draw::rounded(box, 13.f, tint % .16f, tint % .16f);
        write(f, label, box.getCenterX(), chipY, tint, LLFontGL::HCENTER);
        x += w + 8;
    };
    if (data)
    {
        chip(data->mMemberCount == 1 ? "1 member" : thousands(data->mMemberCount) + " members", c.text);
        chip(data->mOpenEnrollment ? "Open to join" : "Invite only", data->mOpenEnrollment ? c.good : c.muted);
        if (data->mMembershipFee > 0) chip("L$" + thousands(data->mMembershipFee) + " to join", c.warn);
        if (data->mMaturePublish) chip("Moderate", c.warn);
        if (member) chip(gAgent.getGroupID() == mGroup ? "Wearing tag" : "Member", c.accent);
    }

    // Actions
    S32 y = H - 212;
    {
        std::vector<std::tuple<std::string, std::string, bool, std::function<void()>>> actions;
        const LLUUID group = mGroup;
        if (member)
        {
            actions.emplace_back("Chat", "path:4,5 20,5 20,16 10,16 6,20 6,16 4,16 4,5", true, [group] { LLGroupActions::startIM(group); });
            actions.emplace_back("Call", "path:6,3 9,3 11,8 8.5,10 14,15.5 16,13 21,15 21,18 18,21 3,6 6,3", false, [group] { LLGroupActions::startCall(group); });
            actions.emplace_back("Notices", "path:4,9 4,15 8,15 16,20 16,4 8,9 4,9|19,9 19,15", false, [group] { LLFloaterAeloGroup::showClassic(group, true); });
            actions.emplace_back("Invite", "path:c9,8,4|2,20 3,16 6,14 12,14 15,16 16,20|19,8 19,14|16,11 22,11", false, [group] { LLFloaterGroupInvite::showForGroup(group); });
        }
        else if (data && data->mOpenEnrollment)
        {
            const std::string join = data->mMembershipFee > 0 ? "Join \xC2\xB7 L$" + thousands(data->mMembershipFee) : "Join group";
            actions.emplace_back(join, "path:12,5 12,19|5,12 19,12", true, [group] { LLGroupActions::join(group); });
        }
        if (!member)
            actions.emplace_back("All details", "", false, [group] { LLFloaterAeloGroup::showClassic(group, false); });
        const S32 gap = 8, n = S32(actions.size());
        const S32 w = n ? (W - 48 - gap * (n - 1)) / n : 0;
        for (S32 i = 0; i < n; ++i)
        {
            auto& [label, icon, primary, click] = actions[size_t(i)];
            pill(label, icon, LLRect(24 + i * (w + gap), y + 19, 24 + i * (w + gap) + w, y - 19), primary, click);
        }
    }

    // Your title: pick from the titles your roles give you.
    y -= 50;
    if (member && data && !data->mTitles.empty())
    {
        std::string current = "Member";
        for (const auto& title : data->mTitles) if (title.mSelected) current = title.mTitle.empty() ? "No title" : title.mTitle;
        write(font("Medium", false), "Your title", 24, y, c.muted);
        const auto* f = font("Medium", true);
        const S32 w = llmin(W - 140, f->getWidth(current) + 44);
        const LLRect box(110, y + 15, 110 + w, y - 15);
        Draw::rounded(box, 15.f, c.text % (over(box) || mTitlesOpen ? .12f : .06f), c.text % (over(box) || mTitlesOpen ? .12f : .06f));
        write(f, current, box.mLeft + 14, y, c.text, LLFontGL::LEFT, w - 36);
        AeloRPDraw::icon(mTitlesOpen ? "path:7,14 12,9 17,14" : "path:7,10 12,15 17,10", LLRect(box.mRight - 24, y + 8, box.mRight - 8, y - 8), c.muted, 1.8f);
        hit(box, [this] { mTitlesOpen = !mTitlesOpen; });
        y -= 42;
    }

    // About / Members
    {
        const std::array<std::pair<std::string, std::string>, 2> tabs{{{"about", "About"},
            {"members", data && data->mMemberCount ? "Members \xC2\xB7 " + thousands(data->mMemberCount) : std::string("Members")}}};
        S32 tx2 = 24;
        const auto* f = font("Large", true);
        for (const auto& [id, label] : tabs)
        {
            const S32 w = f->getWidth(label);
            const bool on = mTab == id;
            write(f, label, tx2, y, on || over(LLRect(tx2 - 6, y + 16, tx2 + w + 6, y - 16)) ? c.text : c.muted);
            if (on) Draw::rounded(LLRect(tx2, y - 13, tx2 + w, y - 16), 1.5f, c.accent, c.accent);
            const std::string tab = id;
            hit(LLRect(tx2 - 6, y + 16, tx2 + w + 6, y - 16), [this, tab]
            {
                if (mTab == tab) return;
                mTab = tab;
                mScroll = 0;
                if (tab == "members") request(true);
            });
            tx2 += w + 28;
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl_rect_2d(24, y - 22, W - 24, y - 23, c.text % .1f);
    }
    const LLRect content(24, y - 36, W - 24, 16);
    mMaxScroll = 0;
    mFilter->setVisible(mTab == "members");
    if (mTab == "members") drawMembers(content);
    else drawAbout(content);
    mScroll = llclamp(mScroll, 0, mMaxScroll);
    LLRect track = content;
    if (mTab == "members") track.mTop = mFilter->getRect().mBottom - 10;
    scrollBar(track, content.mRight + 8, mMaxScroll, mScroll, c.text);

    // The title list floats over the page.
    if (mTitlesOpen && data && member)
    {
        const S32 rowsH = S32(data->mTitles.size()) * 34 + 12;
        const S32 top = H - 212 - 50 - 18;
        const LLRect menu(110, top, llmin(W - 24, 110 + 300), llmax(16, top - rowsH));
        Draw::rounded(LLRect(menu.mLeft + 2, menu.mTop - 4, menu.mRight + 2, menu.mBottom - 6), 14.f, LLColor4(0.f, 0.f, 0.f, 0.f), LLColor4(0.f, 0.f, 0.f, .3f));
        Draw::rounded(menu, 14.f, c.surface, c.surface);
        ring(menu, 14.f, 1.f, c.text % .14f);
        S32 ry = menu.mTop - 6 - 17;
        for (const auto& title : data->mTitles)
        {
            const LLRect row(menu.mLeft + 6, ry + 16, menu.mRight - 6, ry - 16);
            if (over(row)) Draw::rounded(row, 10.f, c.text % .08f, c.text % .08f);
            write(font("Medium", title.mSelected), title.mTitle.empty() ? "No title" : title.mTitle, row.mLeft + 12, ry,
                title.mSelected ? c.accent : c.text, LLFontGL::LEFT, row.getWidth() - 24);
            const LLUUID role = title.mRoleID, group = mGroup;
            hit(row, [this, role, group]
            {
                LLGroupMgr::instance().sendGroupTitleUpdate(group, role);
                if (auto* d = LLGroupMgr::instance().getGroupData(group))
                    for (auto& t : d->mTitles) t.mSelected = t.mRoleID == role;
                mTitlesOpen = false;
            });
            ry -= 34;
        }
        // Clicking anywhere else closes it: an earlier catch-all under the rows.
        mHits.insert(mHits.begin(), Hit{getLocalRect(), [this] { mTitlesOpen = false; }, {}});
    }

    if (!mToast.empty() && secondsNow() < mToastUntil)
    {
        const auto* f = font("Medium", true);
        const S32 w = f->getWidth(mToast) + 32;
        const LLRect toast(W / 2 - w / 2, 54, W / 2 + w / 2, 24);
        Draw::rounded(toast, 15.f, c.text % .92f, c.text % .92f);
        write(f, mToast, toast.getCenterX(), toast.getCenterY(), c.surface, LLFontGL::HCENTER);
    }
    LLFloater::draw();
}

bool LLFloaterAeloGroup::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    // Our own buttons and sliders come first: the window drag handle lies under the
    // whole card and would otherwise take the click (and drag the window).
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        // The title list's catch-all must not swallow the close button.
        if (it->rect == getLocalRect() && childrenHandleMouseDown(x, y, mask)) return true;
        bringToFront(x, y);
        if (it->click) { const auto click = it->click; click(); }
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloGroup::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        if (it->twice) { const auto twice = it->twice; twice(); }
        return true;
    }
    return LLFloater::handleDoubleClick(x, y, mask);
}

bool LLFloaterAeloGroup::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    mMouseX = x;
    mMouseY = y;
    for (const auto& hit : mHits)
        if (hit.rect.pointInRect(x, y) && hit.rect != getLocalRect())
        {
            getWindow()->setCursor(UI_CURSOR_HAND);
            return true;
        }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloGroup::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    mScroll = llclamp(mScroll + clicks * 48, 0, mMaxScroll);
    return true;
}
