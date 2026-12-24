/** Halo: nearby chat on screen. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelonearbyribbon.h"
#include "llaelochatheadspolicy.h" // previewLine
#include "llaelohudpack.h"
#include "llaelolinktext.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexaglass.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashop.h" // chat packs
#include "llchat.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterimnearbychat.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llui.h"
#include "llviewercontrol.h"
#include <deque>
#include <utility>

namespace AeloNearbyRibbon
{
namespace
{
namespace Isoline = AeloNativePremium::Isoline;
namespace Meridian = AeloNativePremium::Meridian;
namespace Sidekick = AeloNativePremium::Sidekick;
constexpr S32 inputLead = 40;
constexpr S32 inputTail = 12;
constexpr S32 hintWidth = 46;
constexpr S32 hintGap = 8;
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
AeloMotion::Spring high; // how many rows the list stands open
AeloMotion::Spring roll; // rows still to climb after a new line, below zero
LLRect sayBox;
bool calm = false;
bool seeded = false, inputShown = false, drawn = false;
bool typing = false; // the say box had the caret when the HUD last fitted it

// Seconds a line floats before it leaves. Zero keeps the last few on screen.
F64 staySeconds()
{
    static LLCachedControl<S32> seconds(gSavedSettings, "AeloNearbyRibbonStay", 20);
    return F64(llclamp(S32(seconds()), 0, 600));
}
U32 lastDrawFrame = 0;

bool enabled()
{
    static LLCachedControl<bool> setting(gSavedSettings, "AeloHaloNearbyRibbon", true);
    static LLCachedControl<std::string> layout(gSavedSettings, "AeloHudLayout", "Halo");
    static LLCachedControl<bool> orbit(gSavedSettings, "RPTopBarEnabled", false);
    if (!setting() || !orbit() || calm || gAgentCamera.cameraMouselook()) return false;
    return layout() == "Halo" || (!AeloHudPack::active() && AeloNativePremium::isSidekick(AurexaGlass::premiumStyle()));
}

// Keep the same type hierarchy as the Overview's message list. Aging a
// message changes its ink, never the opacity of the paper over the world.
void drawIsoline(S32 left, S32 bottom, S32 width, F64 now, const Isoline::Paper& p)
{
    constexpr S32 row = 36;
    const S32 tall = ll_round(F32(row) * high.value + 6.f * AeloMotion::clamp01(high.value));
    if (tall < 10) return;
    const LLRect list(left, bottom + tall, left + width, bottom);
    if (p.meridian) Meridian::plate(list,15.f);
    else if (p.sidekick) Sidekick::shell(list, 14.f, 1.f);
    else Isoline::plate(list, 10.f, p.rule, p.face);
    const bool badges = width >= 232;
    const S32 start = left + (badges ? inputLead : 12);
    const S32 available = list.mRight - 12 - start;
    // A new line pushes the others up from below, inside the list.
    const LLRect paper(list.mLeft, list.mTop - 2, list.mRight, list.mBottom + 2);
    const LLLocalClipRect inside(paper);
    const S32 climb = ll_round(F32(row) * roll.value);
    for (S32 i = 0; i < S32(lines.size()); ++i)
    {
        auto& line = lines[lines.size() - 1 - i];
        const bool fresh = now - line.arrived < linger;
        const S32 y = bottom + 3 + i * row + climb;
        const S32 mid = y + row / 2;
        if (mid - 12 > paper.mTop || mid + 12 < paper.mBottom) continue;
        if (i) gl_rect_2d(start, y, list.mRight - 12, y - 1, p.rule);
        if (badges)
        {
            const LLRect badge(left + 8, mid + 12, left + 32, mid - 12);
            if (p.meridian)
            {
                // A line of illuminated stations links the last few messages.
                const F32 x=F32(badge.getCenterX()), level=F32(mid);
                if (i) Meridian::stroke(x,level-24.f,x,level-12.f,p.rule);
                Meridian::orb(x,level,12.f,p.rule,Meridian::palette().rim);
                Meridian::orb(x,level,11.f,p.raised,p.face);
            }
            else if (p.sidekick) Isoline::plate(badge, 12.f, p.rule, p.raised);
            else AurexaProfileDraw::rounded(badge, 6.f, p.raised, p.raised);
            LLRect glyph(badge);
            glyph.stretch(-4);
            AeloRPDraw::icon(line.object ? AeloIcons::Icon::Package : AeloIcons::Icon::Profile,
                             glyph, line.self ? p.ink : p.muted, 1.7f);
            if (!i && fresh && !line.self && p.meridian)
                Meridian::star(badge.mRight-1.f,badge.mTop-1.f,4.f+.9f*std::sin(2.2f*Meridian::seconds()),
                               Meridian::palette().accent % line.presence.alpha());
            else if (!i && fresh && !line.self)
                Isoline::dot(F32(badge.mRight - 1), F32(badge.mTop - 1), 5,
                             (p.sidekick ? Sidekick::amber() : AeloAppearance::rgb(0xed4d26u)) % line.presence.alpha());
        }
        const std::string name = line.self ? "You" : line.name;
        const S32 sender = llmin(AeloRPDraw::textWidth(name, true), available * 2 / 5);
        const S32 indent = sender ? sender + 8 : 0;
        AeloRPDraw::text(name, start, mid, p.meridian ? Meridian::palette().accent : p.sidekick ? Sidekick::cobalt() : p.ink, true, sender);
        AeloRPDraw::text(line.text, start + indent, mid, fresh ? p.ink : p.muted, false, available - indent);
        if (line.notice)
        {
            line.notice->finish(true);
            line.notice.reset();
        }
    }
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
    return enabled() && drawn && LLFrameTimer::getFrameCount() - lastDrawFrame <= 1;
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
    if (showing() && high.value > .5f) roll.value = llmax(roll.value - 1.f, -2.f);
    lines.push_back(std::move(line));
    while (lines.size() > shownLines + 2) lines.pop_front();
}

void say(const std::string& text)
{
    auto* chat = gAgent.getRegion() ? LLFloaterReg::getTypedInstance<LLFloaterIMNearbyChat>("nearby_chat") : nullptr;
    if (chat) chat->sendChatText(utf8str_to_wstring(text), CHAT_TYPE_NORMAL);
}

void setCalm(bool on) { calm = on; }
void setInputShown(bool on) { inputShown = on; }

void fitInput(LLLineEditor& input, bool isoline)
{
    typing = input.hasFocus();
    S32 left, right;
    input.getTextPadding(&left, &right);
    if (!isoline && left != inputLead) return;
    const S32 width = input.getRect().getWidth();
    const char* label = "Say something nearby";
    const S32 lead = isoline ? inputLead : 8;
    S32 tail = isoline ? inputTail : 0;
    if (isoline)
    {
        const S32 room = width - lead - tail - input.getFont()->getWidth(label);
        if (room < 4) label = "Nearby chat";
        else if (room >= hintWidth + hintGap + 12) tail += hintWidth + hintGap;
    }
    if (input.getLabel() != label) input.setLabel(LLStringExplicit(label));
    if (left != lead || right != tail)
    {
        input.setTextPadding(lead, tail);
        if (input.hasFocus()) input.setCursor(input.getCursor());
    }
}

void drawInputDetails(LLLineEditor& input)
{
    const auto p = Isoline::paper(AurexaGlass::premiumStyle());
    const auto& field = input.getRect();
    const S32 mid = field.getCenterY();
    S32 left, right;
    input.getTextPadding(&left, &right);
    const S32 x = field.mLeft + left / 2;
    AeloRPDraw::icon(AeloIcons::Icon::Chat, LLRect(x - 9, mid + 9, x + 9, mid - 9),
                     input.hasFocus() ? p.ink : p.muted, 1.7f);
    if (right > inputTail)
    {
        const S32 edge = field.mRight - inputTail;
        const LLRect key(edge - hintWidth, mid + 11, edge, mid - 11);
        Isoline::plate(key, 5.f, input.hasFocus() ? p.muted : p.rule, p.face);
        AeloRPDraw::text("Enter", key.getCenterX(), mid, p.muted, false, hintWidth - 6, 1);
    }
    if (input.hasFocus() && !p.sidekick)
        gl_rect_2d(field.mLeft + 10, field.mBottom + 2, field.mRight - 10, field.mBottom, p.ink);
}

namespace
{
// alone: the HUD has tucked itself away.
void paint(S32 left, S32 bottom, S32 maxWidth, bool alone)
{
    sayBox = LLRect();
    drawn = false;
    if (!enabled() || maxWidth < 160) return;
    drawn = true;
    const U32 frame = LLFrameTimer::getFrameCount();
    // Reopening the HUD should never announce messages from a hidden ribbon.
    if (frame - lastDrawFrame > 1)
    {
        for (auto& line : lines) line.notice.reset();
        high.snap(0.f);
        roll.snap(0.f);
    }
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
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const S32 width = llmin(380, maxWidth);
    bool recent = false;
    size_t news = 0;
    // Lines leave after a while and the list closes behind them. While you type
    // a reply the last few come back, so you can see what you are answering.
    const F64 stay = staySeconds();
    const bool leaving = alone || (stay > 0. && !std::exchange(typing, false));
    const F64 life = alone ? (stay > 0. ? llmin(stay, linger) : linger) : stay;
    for (auto& line : lines)
    {
        const bool fresh = now - line.arrived < linger;
        const bool kept = life <= 0. || now - line.arrived < life;
        line.presence.show(kept || !leaving);
        AeloMotion::step(line.presence, AeloMotion::gentle);
        recent |= fresh;
        news += kept;
    }
    AeloMotion::step(high, F32(llmin(leaving ? news : lines.size(), shownLines)), AeloMotion::gentle);
    AeloMotion::step(roll, 0.f, AeloMotion::gentle);
    box.show(!alone);
    AeloMotion::step(box);
    if (!alone) sayBox = LLRect(left, bottom + 40, left + width, bottom);
    S32 y = bottom + 48;
    const auto style = AurexaGlass::premiumStyle();
    const bool isoline = !AurexaGlass::drawPackSurface && AeloNativePremium::isSignature(style);
    const bool pack = AurexaShop::chatStyled();
    if (isoline && !pack)
    {
        const auto p = Isoline::paper(style);
        if (!inputShown && !alone) Isoline::plate(sayBox, 8.f, p.rule, p.raised);
        drawIsoline(left, y, width, now, p);
        return;
    }
    const auto c = AeloRPDraw::colors();
    // The HUD's text box is the say box itself; only draw a pill when it isn't there.
    if (!inputShown && !alone) AurexaProfileDraw::rounded(sayBox, 20.f, c.surface % (.82f * box.alpha()), c.surface % (.82f * box.alpha()));
    // Newest at the bottom, rising as more arrive.
    const S32 climb = ll_round(40.f * roll.value);
    size_t shown = 0;
    for (auto it = lines.rbegin(); it != lines.rend() && shown <= shownLines; ++it, ++shown)
    {
        auto& line = *it;
        // New lines are bright; older ones rest softly until newer ones push them out.
        const F32 a = line.presence.alpha() * (isoline || now - line.arrived < linger ? 1.f : recent ? .7f : .55f) *
            (shown < shownLines ? 1.f : AeloMotion::clamp01(-roll.value)); // the oldest fades on its way out
        if (a <= .01f) continue;
        const std::string name = line.self ? std::string("You") : line.name;
        const S32 nameWidth = AeloRPDraw::textWidth(name, true) + 8;
        // The others make room while the new line comes up.
        const S32 lift = ll_round(line.presence.lift(10.f)) - (shown ? climb : 0);
        const LLRect bubble(left, y + 34 - lift, left + width, y - lift);
        // An equipped chat pack draws its own bubbles here too, like in the chat window.
        if (pack) AurexaShop::drawChatBubble(bubble, F32(now - line.arrived), line.self, a);
        else AurexaProfileDraw::rounded(bubble, 12.f, c.surface % (.62f * a), c.surface % (.62f * a));
        const LLColor4 bodyInk = pack ? AurexaShop::chatInk() : c.text;
        const LLColor4 nameInk = line.self ? (pack ? bodyInk : c.accent) : line.object ? AurexaProfileDraw::mix(bodyInk, c.muted, .5f) :
            AurexaProfileDraw::mix(bodyInk, c.accent, pack ? .3f : .45f);
        // Chat pack artwork has a rim, so the words start inside it.
        const S32 inset = pack ? 20 : 12;
        const S32 sender = llmin(isoline ? (width - 2 * inset) * 2 / 5 : llmin(140, width / 2 - inset), nameWidth);
        AeloRPDraw::text(name, bubble.mLeft + inset, bubble.getCenterY(), (isoline ? bodyInk : nameInk) % a, true, sender);
        AeloRPDraw::text(line.text, bubble.mLeft + inset + sender + 4, bubble.getCenterY(), bodyInk % a, false,
            width - 2 * inset - 4 - sender);
        if (line.notice)
        {
            line.notice->finish(true);
            line.notice.reset();
        }
        y += 40;
    }
}
}

void draw(S32 left, S32 bottom, S32 maxWidth) { paint(left, bottom, maxWidth, false); }
void drawNew(S32 left, S32 bottom, S32 maxWidth) { paint(left, bottom, maxWidth, true); }

bool handleMouseDown(S32 x, S32 y)
{
    (void)x; (void)y;
    return false; // the say box is a real text box now; the lines stay click-through
}

LLRect sayRect() { return sayBox; }
}
