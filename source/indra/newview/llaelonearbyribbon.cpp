/** Halo: nearby chat on screen. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelonearbyribbon.h"
#include "llaelochatheadspolicy.h" // previewLine
#include "llaelolinktext.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h" // chat packs
#include "llchat.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterimnearbychat.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llui.h"
#include <deque>

namespace AeloNearbyRibbon
{
namespace
{
constexpr size_t shownLines = 3;
constexpr F64 linger = 14.;  // seconds a line stays bright, then it rests softly
struct Line
{
    std::string name, text;
    bool self = false, object = false;
    F64 arrived = 0.;
    AeloMotion::Presence presence;
    std::shared_ptr<Notice> notice;
};
std::deque<Line> lines;
AeloMotion::Presence box;
LLRect sayBox;
bool calm = false;
bool seeded = false, inputShown = false;
U32 lastDrawFrame = 0;

bool enabled()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AeloHaloNearbyRibbon", true);
    static LLCachedControl<std::string> layout(gSavedSettings, "AeloHudLayout", "Halo");
    static LLCachedControl<bool> orbit(gSavedSettings, "RPTopBarEnabled", false);
    return setting() && orbit() && layout() == "Halo" && !calm && !gAgentCamera.cameraMouselook();
}
}

Notice::Notice(std::string stockSound) : mStockSound(std::move(stockSound)) {}

void Notice::finish(bool presented)
{
    if (mFinished) return;
    mFinished = true;
    if (gAgent.isDoNotDisturb()) return;
    // Nearby lines chime only when the nearby chat sound is switched on.
    if (presented && !mStockSound.empty() && mStockSound != "UISndChatMention" && AurexaShop::notifyChat()) return;
    if (!mStockSound.empty()) make_ui_sound(mStockSound.c_str());
}

bool showing()
{
    return enabled() && !sayBox.isEmpty() && LLFrameTimer::getFrameCount() - lastDrawFrame <= 1;
}

void receive(const LLChat& chat, const std::shared_ptr<Notice>& notice)
{
    if (chat.mText.empty() || chat.mSourceType == CHAT_SOURCE_SYSTEM) return;
    Line line;
    line.name = chat.mFromName;
    line.text = AeloChatHeads::previewLine(AeloLinkText::readable(chat.mText), 140);
    line.self = chat.mFromID == gAgentID;
    line.object = chat.mSourceType == CHAT_SOURCE_OBJECT;
    line.arrived = LLFrameTimer::getElapsedSeconds();
    line.presence.show(true);
    if (notice && showing()) line.notice = notice;
    lines.push_back(std::move(line));
    while (lines.size() > shownLines + 2) lines.pop_front();
}

void setCalm(bool on) { calm = on; }
void setInputShown(bool on) { inputShown = on; }

void draw(S32 left, S32 bottom, S32 maxWidth)
{
    sayBox = LLRect();
    if (!enabled() || maxWidth < 160) return;
    const U32 frame = LLFrameTimer::getFrameCount();
    // Reopening the HUD should never announce messages from a hidden ribbon.
    if (frame - lastDrawFrame > 1)
        for (auto& line : lines) line.notice.reset();
    lastDrawFrame = frame;
    if (!seeded)
    {
        // The last few lines from before the HUD first drew (login, teleports).
        seeded = true;
        if (lines.empty())
        {
            if (const auto* nearby = LLFloaterReg::findTypedInstance<LLFloaterIMNearbyChat>("nearby_chat"))
            {
                const auto& archive = nearby->getMessageArchive();
                for (size_t i = archive.size() > shownLines ? archive.size() - shownLines : 0; i < archive.size(); ++i) receive(archive[i]);
            }
        }
    }
    const auto c = AeloRPDraw::colors();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const S32 width = llmin(380, maxWidth);
    // The say box shows while anything was said recently, or the pointer is near.
    bool recent = false;
    for (auto& line : lines)
    {
        line.presence.show(true);
        AeloMotion::step(line.presence, AeloMotion::gentle);
        recent |= now - line.arrived < linger;
    }
    box.show(true);
    AeloMotion::step(box);
    S32 y = bottom;
    {
        const F32 a = box.alpha();
        sayBox = LLRect(left, y + 40, left + width, y);
        // The HUD's text box is the say box itself; only draw a pill when it isn't there.
        if (!inputShown) AurexaProfileDraw::rounded(sayBox, 20.f, c.surface % (.82f * a), c.surface % (.82f * a));
        y += 48;
    }
    // Newest at the bottom, rising as more arrive.
    size_t drawn = 0;
    for (auto it = lines.rbegin(); it != lines.rend() && drawn < shownLines; ++it, ++drawn)
    {
        auto& line = *it;
        // New lines are bright; older ones rest softly until newer ones push them out.
        const F32 a = line.presence.alpha() * (now - line.arrived < linger ? 1.f : recent ? .7f : .55f);
        if (a <= .01f) continue;
        const std::string name = line.self ? std::string("You") : line.name;
        const S32 nameWidth = AeloRPDraw::textWidth(name, true) + 8;
        const S32 lift = ll_round(line.presence.lift(10.f));
        const LLRect bubble(left, y + 34 - lift, left + width, y - lift);
        // An equipped chat pack draws its own bubbles here too, like in the chat window.
        const bool pack = AurexaShop::chatStyled();
        if (pack) AurexaShop::drawChatBubble(bubble, F32(now - line.arrived), line.self, a);
        else AurexaProfileDraw::rounded(bubble, 12.f, c.surface % (.62f * a), c.surface % (.62f * a));
        const LLColor4 bodyInk = pack ? AurexaShop::chatInk() : c.text;
        const LLColor4 nameInk = line.self ? (pack ? bodyInk : c.accent) : line.object ? AurexaProfileDraw::mix(bodyInk, c.muted, .5f) :
            AurexaProfileDraw::mix(bodyInk, c.accent, pack ? .3f : .45f);
        // Chat pack artwork has a rim, so the words start inside it.
        const S32 inset = pack ? 20 : 12;
        AeloRPDraw::text(name, bubble.mLeft + inset, bubble.getCenterY(), nameInk % a, true, llmin(140, nameWidth));
        AeloRPDraw::text(line.text, bubble.mLeft + inset + llmin(140, nameWidth) + 4, bubble.getCenterY(), bodyInk % a, false,
            width - 2 * inset - 4 - llmin(140, nameWidth));
        if (line.notice)
        {
            line.notice->finish(true);
            line.notice.reset();
        }
        y += 40;
    }
}

bool handleMouseDown(S32 x, S32 y)
{
    (void)x; (void)y;
    return false; // the say box is a real text box now; the lines stay click-through
}

LLRect sayRect() { return sayBox; }
}
