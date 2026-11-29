/** Look at: your privacy, who is looking at you, and clear markers. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelolookat.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaeloavatarportrait.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llframetimer.h"
#include "llhudeffectlookat.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llrender2dutils.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"
#include <algorithm>
#include <array>
#include <functional>
#include <map>

namespace AeloLookAt
{
namespace
{
struct Gaze
{
    LLVector3 head, spot;
    LLUUID target;
    S32 type = 0;
    F64 seen = 0.;          // last update
    F64 onMeSince = 0.;     // when they started looking at you, 0 when not
};
std::map<LLUUID, Gaze> gazes;
std::map<LLUUID, F64> lastNotice;

F64 now() { return LLFrameTimer::getElapsedSeconds(); }

// Looks that mean someone is paying attention to you: their camera is on
// you, they clicked you, or their cursor rests on you. Idle glances and
// automatic "someone spoke" turns don't count.
bool attentive(S32 type)
{
    return type == LOOKAT_TARGET_FOCUS || type == LOOKAT_TARGET_SELECT || type == LOOKAT_TARGET_HOVER ||
        type == LOOKAT_TARGET_FREELOOK || type == LOOKAT_TARGET_CONVERSATION || type == LOOKAT_TARGET_RESPOND;
}

std::string displayName(const LLUUID& id)
{
    LLAvatarName name;
    return LLAvatarNameCache::get(id, &name) ? name.getDisplayName() : std::string("Someone");
}

// One colour per person, so several markers are easy to tell apart.
LLColor4 tint(const LLUUID& id)
{
    static const std::array<LLColor4, 6> colours{{
        {.49f, .62f, 1.f, 1.f}, {.96f, .55f, .74f, 1.f}, {.45f, .84f, .66f, 1.f},
        {1.f, .74f, .38f, 1.f}, {.72f, .58f, 1.f, 1.f}, {.36f, .82f, .92f, 1.f}}};
    return colours[std::hash<std::string>{}(id.asString()) % colours.size()];
}

bool fresh(const Gaze& gaze) { return now() - gaze.seen < 1.5; }
}

void observe(const LLUUID& source, const LLUUID& target, S32 type, const LLVector3& head, const LLVector3& spot)
{
    if (source.isNull() || source == gAgent.getID()) return;
    if (gazes.size() > 256 && !gazes.count(source)) return;
    auto& gaze = gazes[source];
    const F64 time = now();
    gaze.head = head; gaze.spot = spot; gaze.target = target; gaze.type = type; gaze.seen = time;
    const bool onMe = isAgentAvatarValid() && target == gAgent.getID() && attentive(type);
    if (!onMe) { gaze.onMeSince = 0.; return; }
    if (gaze.onMeSince == 0.) gaze.onMeSince = time;
    // Tell you once they've kept looking a moment (a passing cursor doesn't count),
    // and at most once every two minutes per person.
    static LLCachedControl<bool> notify(gSavedSettings, "AeloLookAtNotify", true);
    const F64 held = time - gaze.onMeSince;
    if (notify && held >= (type == LOOKAT_TARGET_HOVER ? 3. : 1.) && !LLMuteList::getInstance()->isMuted(source))
    {
        auto& last = lastNotice[source];
        if (time - last > 120.)
        {
            last = time;
            LLSD args;
            args["NAME"] = displayName(source);
            LLNotificationsUtil::add("AeloLookingAtYou", args);
        }
    }
}

LLSD lookers()
{
    std::vector<std::pair<F64, LLUUID>> found;
    for (const auto& [id, gaze] : gazes)
        if (fresh(gaze) && gaze.onMeSince > 0. && gaze.target == gAgent.getID() && attentive(gaze.type)) found.emplace_back(gaze.onMeSince, id);
    std::sort(found.begin(), found.end());
    LLSD out = LLSD::emptyArray();
    for (const auto& [since, id] : found)
    {
        LLSD row;
        row["id"] = id;
        row["name"] = displayName(id);
        row["since"] = now() - since;
        out.append(row);
    }
    return out;
}

void draw(S32 width, S32 height)
{
    // Tidy people who left or stopped sending.
    for (auto it = gazes.begin(); it != gazes.end();)
        if (now() - it->second.seen > 30.) it = gazes.erase(it); else ++it;
    static LLCachedControl<bool> markers(gSavedSettings, "AeloLookAtMarkers", false);
    if (!markers || gAgentCamera.cameraMouselook() || !isAgentAvatarValid()) return;
    const auto c = AeloRPDraw::colors();
    int drawn = 0;
    for (const auto& [id, gaze] : gazes)
    {
        if (!fresh(gaze) || gaze.type == LOOKAT_TARGET_NONE || gaze.type == LOOKAT_TARGET_IDLE || gaze.type == LOOKAT_TARGET_CLEAR) continue;
        if ((gaze.head - gAgent.getPositionAgent()).lengthSquared() > 64.f * 64.f) continue;
        LLCoordGL spot, head;
        if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(gaze.spot, spot, false)) continue;
        if (spot.mX < 8 || spot.mX > width - 8 || spot.mY < 8 || spot.mY > height - 8) continue;
        const bool atMe = gaze.target == gAgent.getID() && attentive(gaze.type);
        const LLColor4 colour = atMe ? c.accent : tint(id);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        // A fine line from their head to the spot, fading towards them.
        if (LLViewerCamera::getInstance()->projectPosAgentToScreen(gaze.head, head, false))
        {
            gGL.begin(LLRender::LINES);
            gGL.color4fv((colour % .0f).mV); gGL.vertex2i(head.mX, head.mY);
            gGL.color4fv((colour % .55f).mV); gGL.vertex2i(spot.mX, spot.mY);
            gGL.end();
        }
        // A soft ring with a bright centre where they're looking.
        const S32 r = atMe ? 11 : 8;
        AurexaProfileDraw::ellipse(LLRect(spot.mX - r - 4, spot.mY + r + 4, spot.mX + r + 4, spot.mY - r - 4), colour % .16f);
        AurexaProfileDraw::ellipse(LLRect(spot.mX - r, spot.mY + r, spot.mX + r, spot.mY - r), colour % .9f);
        AurexaProfileDraw::ellipse(LLRect(spot.mX - r + 2, spot.mY + r - 2, spot.mX + r - 2, spot.mY - r + 2), LLColor4(0.f, 0.f, 0.f, .35f));
        AurexaProfileDraw::ellipse(LLRect(spot.mX - 3, spot.mY + 3, spot.mX + 3, spot.mY - 3), LLColor4::white);
        // Their name in a pill beside it.
        const std::string label = displayName(id) + (atMe ? " \xE2\x86\x92 you" : "");
        const S32 w = AeloRPDraw::textWidth(label, atMe) + 18;
        const LLRect pill(spot.mX + r + 6, spot.mY + 10, spot.mX + r + 6 + w, spot.mY - 10);
        const LLColor4 glass(0.f, 0.f, 0.f, .58f);
        AurexaProfileDraw::rounded(pill, 10.f, glass, glass);
        AurexaProfileDraw::ellipse(LLRect(pill.mLeft + 7, pill.getCenterY() + 3, pill.mLeft + 13, pill.getCenterY() - 3), colour);
        AeloRPDraw::text(label, pill.mLeft + 17, pill.getCenterY(), LLColor4::white, atMe, w - 20);
        if (++drawn >= 24) break;
    }
}

// ---- The window --------------------------------------------------------------
namespace
{
struct Switch { const char* button; const char* label; const char* hint; };
const std::array<Switch, 5> switches{{
    {"t_share", "Share where I look", "Off: others see you looking ahead"},
    {"t_close", "Keep it close to me", "Only nearby spots, never far-off targets"},
    {"t_head", "Head follows my cursor", "Your head turns toward what you point at"},
    {"t_markers", "Show where people look", "Rings and names where each person looks"},
    {"t_notify", "Tell me when someone looks at me", "A small notice, at most every two minutes"}}};
bool value(const char* button)
{
    const std::string name(button);
    if (name == "t_share") return gSavedSettings.getBOOL("EnableLookAtTarget");
    if (name == "t_close") return gSavedSettings.getBOOL("LimitLookAtTarget");
    if (name == "t_head") return !gSavedSettings.getBOOL("DisableLookAtAnimation");
    if (name == "t_markers") return gSavedSettings.getBOOL("AeloLookAtMarkers");
    return gSavedSettings.getBOOL("AeloLookAtNotify");
}
void flip(const char* button)
{
    const std::string name(button);
    if (name == "t_share") gSavedSettings.setBOOL("EnableLookAtTarget", !gSavedSettings.getBOOL("EnableLookAtTarget"));
    else if (name == "t_close") gSavedSettings.setBOOL("LimitLookAtTarget", !gSavedSettings.getBOOL("LimitLookAtTarget"));
    else if (name == "t_head") gSavedSettings.setBOOL("DisableLookAtAnimation", !gSavedSettings.getBOOL("DisableLookAtAnimation"));
    else if (name == "t_markers") gSavedSettings.setBOOL("AeloLookAtMarkers", !gSavedSettings.getBOOL("AeloLookAtMarkers"));
    else gSavedSettings.setBOOL("AeloLookAtNotify", !gSavedSettings.getBOOL("AeloLookAtNotify"));
}
}

bool Floater::postBuild()
{
    setBackgroundVisible(false);
    for (const auto& item : switches)
        getChild<LLButton>(item.button)->setClickedCallback([button = item.button](LLUICtrl*, const LLSD&) { flip(button); });
    return true;
}

void Floater::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    getChild<LLButton>("t_close")->setEnabled(value("t_share"));
    if (auto* close = findChild<LLButton>("llfloater_close_btn")) { const LLRect box(W - 40, H - 12, W - 12, H - 40); if (close->getRect() != box) close->setShape(box); }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    {
        LLColor4 face = c.surface, rim = c.rim; face.mV[VALPHA] = .98f; rim.mV[VALPHA] = 1.f;
        AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
        LLRect inner = getLocalRect(); inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 13.f, face, face);
    }
    gl_rect_2d(1, H - 52, W - 1, H - 53, c.text % .08f);
    LLFloater::draw();

    AeloRPDraw::icon("path:2,12 5,8 8.5,5.6 12,5 15.5,5.6 19,8 22,12 19,16 15.5,18.4 12,19 8.5,18.4 5,16 2,12|c12,12,3", LLRect(16, H - 16, 36, H - 36), c.text);
    AeloRPDraw::text("Look at", 44, H - 26, c.text, true, 200, 0, false);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
    const auto heading = [&](const char* text, const char* first) { AeloRPDraw::text(text, 16, getChild<LLButton>(first)->getRect().mTop + 14, c.muted, true, W - 32); };
    heading("WHAT OTHERS SEE", "t_share");
    heading("WHAT YOU SEE", "t_markers");
    for (const auto& item : switches)
    {
        auto* button = getChild<LLButton>(item.button);
        const auto& b = button->getRect();
        const bool enabled = button->getEnabled(), on = value(item.button);
        if (AeloRPDraw::hovered(this, button) && enabled) AurexaProfileDraw::rounded(b, 9.f, c.text % .05f, c.text % .05f);
        AeloRPDraw::text(item.label, b.mLeft + 8, b.getCenterY() + 8, enabled ? c.text : c.muted, false, b.getWidth() - 70);
        AeloRPDraw::text(item.hint, b.mLeft + 8, b.getCenterY() - 9, c.muted, false, b.getWidth() - 70);
        const LLRect sw(b.mRight - 48, b.getCenterY() + 11, b.mRight - 8, b.getCenterY() - 11);
        const LLColor4 track = (on ? c.accent : c.track) % (enabled ? 1.f : .45f);
        AurexaProfileDraw::rounded(sw, 11.f, track, track);
        const S32 knob = on ? sw.mRight - 11 : sw.mLeft + 11;
        AurexaProfileDraw::ellipse(LLRect(knob - 8, sw.getCenterY() + 8, knob + 8, sw.getCenterY() - 8), LLColor4::white % (enabled ? 1.f : .6f));
    }
    // Looking at you now
    const S32 listTop = getChild<LLButton>("t_notify")->getRect().mBottom - 22;
    AeloRPDraw::text("LOOKING AT YOU NOW", 16, listTop, c.muted, true, W - 32);
    const auto people = lookers();
    S32 y = listTop - 16;
    if (people.size() == 0)
        AeloRPDraw::text("Nobody right now.", 16, y - 10, c.muted, false, W - 32);
    for (S32 i = 0; i < people.size() && i < 5; ++i)
    {
        const auto& row = people[i];
        const LLRect face(16, y, 44, y - 28);
        AeloAvatarPortrait::draw(row["id"].asUUID(), row["name"].asString(), face);
        AeloRPDraw::text(row["name"].asString(), 54, face.getCenterY(), c.text, false, W - 150);
        const S32 seconds = S32(row["since"].asReal());
        const std::string since = seconds < 60 ? llformat("%ds", seconds) : llformat("%dm", seconds / 60);
        AeloRPDraw::text(since, W - 16, face.getCenterY(), c.muted, false, 60, 2);
        y -= 34;
    }
    if (!value("t_share"))
        AeloRPDraw::text("You're private: people see you looking ahead.", 16, 18, c.accent, false, W - 32);
}
}
