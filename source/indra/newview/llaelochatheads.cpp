/** Chat bubbles. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelochatheads.h"
#include "llaelovesper.h"
#include "llaelochatheadspolicy.h"
#include "llaelolinktext.h"

#include "llaeloavatarportrait.h"
#include "llaelophotostudio.h"
#include "rpcreatormode/llrpcreatormode.h"
#include "llagent.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterimcontainer.h"
#include "llfloaterimsessiontab.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llimview.h"
#include "llmenugl.h"
#include "llpanel.h"
#include "llprogressview.h"
#include "llrootview.h"
#include "llrender2dutils.h"
#include "llstartup.h"
#include "lltooltip.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include "rpsocial.h"
#include <functional>
#include <map>

namespace AeloChatHeads
{
namespace
{
using Entry = Head<LLUUID>;
std::vector<Entry> sHeads;
bool sConnected = false;
LLHandle<LLView> sLayer;

F64 now() { return LLFrameTimer::getElapsedSeconds(); }

bool enabled()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloChatHeads", true);
    return on();
}

// Building in Creator Mode, or on Do Not Disturb: nothing floats in from the
// side. Conversations keep their unread counts, so the bubbles are there
// again afterwards. AeloChatHeadsQuietWhenBusy; the bubble menu changes it.
bool busy()
{
    static LLCachedControl<bool> quiet(gSavedSettings, "AeloChatHeadsQuietWhenBusy", true);
    return quiet() && (gAgent.isDoNotDisturb() || RPCreatorMode::active());
}

void onMessage(const LLSD& message)
{
    if (!enabled() || message["is_region_msg"].asBoolean() || AeloVesper::hold(message)) return;
    const LLUUID session = message["session_id"].asUUID(), from = message["from_id"].asUUID();
    if (session.isNull() || from.isNull() || from == gAgentID || conversationReadable(session)) return;
    const auto* im = LLIMModel::getInstance()->findIMSession(session);
    if (!im) return;
    Entry head;
    head.session = session;
    head.group = !im->isP2PSessionType();
    head.avatar = head.group || im->mOtherParticipantID.isNull() ? from : im->mOtherParticipantID;
    head.name = im->mName.empty() ? message["from"].asString() : im->mName;
    std::string text = message["message"].asString();
    if (text.rfind("/me ", 0) == 0 || text.rfind("/me'", 0) == 0) text = message["from"].asString() + text.substr(3);
    else if (head.group) text = message["from"].asString() + ": " + text;
    head.preview = previewLine(AeloLinkText::readable(text));
    head.unread = message["num_unread"].asInteger();
    head.arrived = now();
    arrive(sHeads, head);
}

bool showsMessages() { return enabled() && !AeloPhoto::cameraMode(); }

void onRead(const LLSD& message) { remove(sHeads, message["session_id"].asUUID()); }

void open(const LLUUID& session)
{
    remove(sHeads, session);
    if (auto* container = LLFloaterIMContainer::getInstance()) container->showConversation(session);
}

LLColor4 white(F32 alpha) { return LLColor4(1.f, 1.f, 1.f, alpha); }

class Layer final : public LLPanel
{
public:
    Layer() : LLPanel(LLPanel::Params()) { setMouseOpaque(false); }

    void draw() override;

    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        const Hit* hit = at(x, y);
        if (!hit) return false;
        mPressed = *hit;
        mPressX = x;
        mPressY = y;
        mGrabOffset = mTop - y; // the stack keeps its place under the pointer
        mDragging = false;
        mHeld = hit->kind == Hit::Bubble ? hit->session : LLUUID::null;
        gFocusMgr.setMouseCapture(this);
        return true;
    }

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        mMouseX = x;
        mMouseY = y;
        if (hasMouseCapture())
        {
            if (!mDragging && (std::abs(x - mPressX) > 6 || std::abs(y - mPressY) > 6) && mPressed.kind != Hit::Close)
                mDragging = true;
            if (mDragging)
            {
                const S32 H = getRect().getHeight();
                gSavedSettings.setF32("AeloChatHeadsY", llclamp(F32(y + mGrabOffset) / F32(llmax(1, H)), .12f, .92f));
                mDragX = x;
            }
            getWindow()->setCursor(mDragging ? UI_CURSOR_ARROW : UI_CURSOR_HAND);
            return true;
        }
        if (at(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
        return false;
    }

    bool handleMouseUp(S32 x, S32 y, MASK) override
    {
        if (!hasMouseCapture()) return false;
        gFocusMgr.setMouseCapture(nullptr);
        mHeld.setNull();
        if (mDragging)
        {
            // Drop on either side of the screen.
            gSavedSettings.setS32("AeloChatHeadsSide", x < getRect().getWidth() / 2 ? 1 : 0);
            mDragging = false;
            return true;
        }
        if (const Hit* hit = at(x, y); hit && hit->kind == mPressed.kind && hit->session == mPressed.session)
        {
            if (auto found = mAnims.find(hit->session); found != mAnims.end())
                found->second.scale.velocity += hit->kind == Hit::Close ? 2.f : 7.f; // a happy pop on the way out
            if (hit->kind == Hit::Close) remove(sHeads, hit->session);
            else if (hit->kind == Hit::More) LLFloaterReg::showInstance("im_container");
            else open(hit->session);
        }
        return true;
    }

    bool handleRightMouseDown(S32 x, S32 y, MASK) override
    {
        const Hit* hit = at(x, y);
        if (!hit || !LLMenuGL::sMenuContainer) return hit != nullptr;
        auto* menu = mMenu.get();
        if (!menu)
        {
            LLContextMenu::Params params;
            params.name("aelo_chat_heads_menu");
            menu = LLUICtrlFactory::create<LLContextMenu>(params);
            LLMenuGL::sMenuContainer->addChild(menu);
            mMenu = menu->getHandle();
        }
        menu->deleteAllChildren();
        const auto item = [menu](const std::string& label, std::function<void()> fn)
        {
            LLMenuItemCallGL::Params params;
            params.name(label);
            params.label(label);
            auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
            entry->setClickCallback([fn](LLUICtrl*, const LLSD&) { fn(); });
            menu->addChild(entry);
        };
        const LLUUID session = hit->session;
        if (hit->kind != Hit::More)
        {
            item("Open conversation", [session] { open(session); });
            item("Dismiss", [session] { remove(sHeads, session); });
        }
        item("Dismiss all", [] { sHeads.clear(); });
        menu->addSeparator();
        {
            const bool hide = gSavedSettings.getBOOL("AeloChatHeadsHideToasts");
            item(hide ? "Also show pop-ups at the top" : "Hide pop-ups at the top (bubbles are enough)",
                [hide] { gSavedSettings.setBOOL("AeloChatHeadsHideToasts", !hide); });
        }
        {
            const bool quiet = gSavedSettings.getBOOL("AeloChatHeadsQuietWhenBusy");
            item(quiet ? "Show them in Creator Mode and Do Not Disturb too" : "Hide them in Creator Mode and Do Not Disturb",
                [quiet] { gSavedSettings.setBOOL("AeloChatHeadsQuietWhenBusy", !quiet); });
        }
        item("Turn off chat bubbles", [] { gSavedSettings.setBOOL("AeloChatHeads", false); sHeads.clear(); });
        // A context menu only becomes visible through its own show(); showPopup then puts it in place.
        menu->show(x, y, this);
        LLMenuGL::showPopup(this, menu, x, y);
        return true;
    }

    bool handleToolTip(S32 x, S32 y, MASK) override
    {
        const Hit* hit = at(x, y);
        if (!hit) return false;
        std::string tip = hit->kind == Hit::More ? std::string("Open all conversations") :
                          hit->kind == Hit::Close ? std::string("Dismiss") : "Open your conversation with " + hit->name +
                          " \xC2\xB7 drag to move, right-click for more";
        LLToolTipMgr::instance().show(tip);
        return true;
    }

    bool handleDoubleClick(S32 x, S32 y, MASK) override { return at(x, y) != nullptr; }
    bool handleScrollWheel(S32 x, S32 y, S32) override { return at(x, y) != nullptr; }

private:
    struct Hit
    {
        enum Kind { Bubble, Preview, Close, More } kind = Bubble;
        LLRect box;
        LLUUID session;
        std::string name;
    };
    const Hit* at(S32 x, S32 y) const
    {
        for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
            if (it->box.pointInRect(x, y)) return &*it;
        return nullptr;
    }

    // Each bubble's motion: where it is, how big, its preview and badge, all on
    // springs; bubbles that left keep drawing until they have shrunk away.
    struct Anim
    {
        Entry entry;
        Spring x, y, scale, preview, badge;
        int unread = 0;
        bool leaving = false;
    };
    void drawHead(Anim& anim, S32 cx, S32 cy, bool left, bool over, F64 t, const AeloRPDraw::Colors& c, bool interactive);

    std::map<LLUUID, Anim> mAnims;
    Spring mMoreY, mMoreScale;
    LLUUID mHeld;
    F64 mLast = 0.;
    std::vector<Hit> mHits;
    Hit mPressed;
    S32 mPressX = 0, mPressY = 0, mMouseX = -1, mMouseY = -1, mDragX = 0, mGrabOffset = 0, mTop = 0;
    bool mDragging = false;
    LLHandle<LLContextMenu> mMenu;
};

void Layer::drawHead(Anim& anim, S32 cx, S32 cy, bool left, bool over, F64 t, const AeloRPDraw::Colors& c, bool interactive)
{
    constexpr S32 radius = 25;
    (void)t;
    const Entry& head = anim.entry;
    const F32 scale = llmax(0.f, anim.scale.value);
    const F32 alpha = llclamp(scale * 1.6f, 0.f, 1.f);
    if (alpha <= .01f) return;
    const S32 r = llmax(1, S32(F32(radius) * scale + .5f));
    const LLRect circle(cx - r, cy + r, cx + r, cy - r);

    // A soft shadow that spreads a little as the bubble lifts.
    for (S32 i = 3; i >= 1; --i)
    {
        LLRect shadow = circle;
        shadow.translate(0, -2 - i);
        shadow.stretch(i * 2);
        AurexaProfileDraw::ellipse(shadow, LLColor4(0.f, 0.f, 0.f, .10f * alpha), LLColor4(0.f, 0.f, 0.f, 0.f));
    }
    LLRect rim = circle;
    rim.stretch(2);
    AurexaProfileDraw::ellipse(rim, (over ? c.accent : c.surface) % alpha);
    AeloAvatarPortrait::draw(head.avatar, head.name, circle, alpha);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    // A gentle light across the top, like a glass marble.
    {
        LLRect gloss(circle.mLeft + r / 3, circle.mTop - 3, circle.mRight - r / 3, circle.getCenterY() + r / 3);
        AurexaProfileDraw::ellipse(gloss, LLColor4(1.f, 1.f, 1.f, .16f * alpha), LLColor4(1.f, 1.f, 1.f, 0.f));
    }

    // Unread count; it pops when the count goes up.
    {
        const F32 b = llmax(0.f, anim.badge.value) * scale;
        const std::string count = head.unread > 99 ? std::string("99+") : std::to_string(llmax(1, head.unread));
        const S32 w = S32(F32(llmax(20, AeloRPDraw::textWidth(count, true) + 12)) * b), h = S32(20.f * b);
        if (w > 4 && h > 4)
        {
            const S32 bx = circle.mRight - S32(10.f * scale), by = circle.mTop - S32(6.f * scale);
            const LLRect badge(bx - w / 2, by + h / 2, bx + w - w / 2, by - h / 2);
            AurexaProfileDraw::rounded(badge, F32(h) * .5f, c.surface % alpha, c.surface % alpha);
            LLRect inner = badge;
            inner.stretch(-2);
            AurexaProfileDraw::rounded(inner, F32(h) * .5f - 2.f, c.bad % alpha, c.bad % alpha);
            if (b > .6f) AeloRPDraw::text(count, inner.getCenterX(), inner.getCenterY(), white(alpha), true, w, 1);
        }
    }
    // Group conversations wear a small people mark.
    if (head.group && scale > .5f)
    {
        const LLRect mark(circle.mRight - 16, circle.mBottom + 16, circle.mRight + 2, circle.mBottom - 2);
        AurexaProfileDraw::ellipse(mark, c.surface % alpha);
        AeloRPDraw::icon("path:9,10 9,9|6,20 6,17 12,15 18,17 18,20|15,10 15,9", LLRect(mark.mLeft + 2, mark.mTop - 2, mark.mRight - 2, mark.mBottom + 2), c.text % alpha, 1.5f);
    }
    if (interactive) mHits.push_back({Hit::Bubble, circle, head.session, head.name});

    // The message: grows out of the bubble from the tail side.
    const F32 p = anim.preview.value;
    if (p > .02f && !anim.leaving)
    {
        const S32 badges = RPSocial::nameBadges(head.avatar, RPSocial::BadgePlacement::Friends).space();
        const S32 w = llclamp(llmax(AeloRPDraw::textWidth(head.name, true) + badges, AeloRPDraw::textWidth(head.preview, false)) + 30, 140, 300);
        const F32 grow = llclamp(p, 0.f, 1.15f);
        const S32 bw = llmax(20, S32(F32(w) * grow)), bh = llmax(10, S32(52.f * llclamp(.6f + .4f * grow, 0.f, 1.1f)));
        const S32 anchor = left ? cx + radius + 12 : cx - radius - 12;
        const LLRect bubble(left ? anchor : anchor - bw, cy + bh / 2, left ? anchor + bw : anchor, cy - bh / 2);
        const F32 fade = llclamp(p * 1.4f, 0.f, 1.f) * alpha;
        AeloRPDraw::card(bubble, over, 16.f, fade);
        const S32 tip = left ? bubble.mLeft - 7 : bubble.mRight + 7, base = left ? bubble.mLeft + 1 : bubble.mRight - 1;
        gl_triangle_2d(tip, cy, base, cy + 7, base, cy - 7, c.surface % fade, true);
        if (p > .75f)
        {
            const F32 ink = llclamp((p - .75f) / .25f, 0.f, 1.f) * fade;
            AeloAvatarPortrait::name(head.avatar, head.name, bubble.mLeft + 14, cy + 9, bw - 28, c.text, ink);
            AeloRPDraw::text(head.preview, bubble.mLeft + 14, cy - 10, c.muted % ink, false, bw - 28);
        }
        if (interactive) mHits.push_back({Hit::Preview, bubble, head.session, head.name});
    }
    // Dismiss, while you point at the bubble.
    if (interactive && over && scale > .8f)
    {
        const LLRect close(circle.mLeft - 4, circle.mTop + 4, circle.mLeft + 14, circle.mTop - 14);
        AurexaProfileDraw::ellipse(close, c.surface);
        AeloRPDraw::icon("close", LLRect(close.mLeft + 4, close.mTop - 4, close.mRight - 4, close.mBottom + 4), c.text, 1.75f);
        mHits.push_back({Hit::Close, close, head.session, head.name});
    }
}

void Layer::draw()
{
    mHits.clear();
    const F64 t = now();
    const F32 dt = mLast > 0. ? F32(llclamp(t - mLast, 0., .05)) : 0.f;
    mLast = t;
    if (!enabled() || busy() || AeloPhoto::cameraMode() || LLStartUp::getStartupState() != STATE_STARTED) { mAnims.clear(); return; }
    if (auto* progress = gViewerWindow->getProgressView(); progress && progress->getVisible()) return;
    if (sHeads.empty() && mAnims.empty()) return;
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    if (W < 300 || H < 300) return;

    const auto c = AeloRPDraw::colors();
    const bool reduce = gSavedSettings.getBOOL("AurexaReducedMotion");
    const bool left = mDragging ? mDragX < W / 2 : gSavedSettings.getS32("AeloChatHeadsSide") == 1;
    constexpr S32 radius = 25, step = 62, edge = 20;
    const S32 cx = mDragging ? llclamp(mDragX, edge + radius, W - edge - radius) : left ? edge + radius : W - edge - radius;
    const S32 top = llclamp(S32(gSavedSettings.getF32("AeloChatHeadsY") * F32(H)), step, H - 70);
    mTop = top;
    const size_t shown = shownCount(sHeads.size()), hidden = hiddenCount(sHeads.size());
    const F32 offscreen = left ? -F32(radius * 3) : F32(W + radius * 3);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);

    // Who is on screen now, and where each wants to be.
    for (auto& [id, anim] : mAnims) anim.leaving = true;
    for (size_t i = 0; i < shown; ++i)
    {
        const Entry& head = sHeads[i];
        const F32 wantY = F32(top - radius - S32(i) * step);
        auto [it, added] = mAnims.try_emplace(head.session);
        Anim& anim = it->second;
        if (added)
        {
            // In from the edge, small, then a springy settle.
            anim.x.snap(offscreen);
            anim.y.snap(wantY);
            anim.scale.snap(.35f);
            anim.badge.snap(0.f);
            anim.preview.snap(0.f);
        }
        if (!added && head.unread > anim.unread)
        {
            anim.scale.velocity += 4.f;  // a new message nudges the bubble
            anim.badge.velocity += 14.f; // and pops the count
        }
        anim.unread = head.unread;
        anim.entry = head;
        anim.leaving = false;
        const bool over = !mDragging && std::hypot(F32(mMouseX) - anim.x.value, F32(mMouseY) - anim.y.value) <= F32(radius + 2);
        const bool held = mHeld == head.session && hasMouseCapture() && !mDragging;
        const F32 wantScale = held ? .84f : over ? 1.08f : 1.f;
        const bool fresh = t - head.arrived < previewSeconds;
        const F32 wantPreview = (fresh || over) && !mDragging ? 1.f : 0.f;
        if (reduce)
        {
            anim.x.snap(F32(cx)); anim.y.snap(wantY); anim.scale.snap(wantScale); anim.badge.snap(1.f); anim.preview.snap(wantPreview);
        }
        else
        {
            anim.x.step(F32(cx), dt, 220.f, 20.f);
            anim.y.step(wantY, dt, 260.f, 22.f);
            anim.scale.step(wantScale, dt, 420.f, 15.f);  // bouncy
            anim.badge.step(1.f, dt, 500.f, 16.f);
            anim.preview.step(wantPreview, dt, 300.f, 21.f);
        }
    }

    // Draw: leaving bubbles first (underneath), then the stack from the bottom up.
    for (auto it = mAnims.begin(); it != mAnims.end();)
    {
        Anim& anim = it->second;
        if (!anim.leaving) { ++it; continue; }
        if (reduce) { it = mAnims.erase(it); continue; }
        anim.scale.step(0.f, dt, 380.f, 18.f);
        anim.preview.step(0.f, dt, 400.f, 24.f);
        anim.y.step(anim.y.value + 6.f, dt, 200.f, 20.f); // drifts up a touch as it goes
        if (anim.scale.value <= .02f && anim.scale.velocity <= 0.f) { it = mAnims.erase(it); continue; }
        drawHead(anim, S32(anim.x.value), S32(anim.y.value), left, false, t, c, false);
        ++it;
    }
    for (size_t i = shown; i-- > 0;)
    {
        auto it = mAnims.find(sHeads[i].session);
        if (it == mAnims.end()) continue;
        Anim& anim = it->second;
        const bool over = !mDragging && std::hypot(F32(mMouseX) - anim.x.value, F32(mMouseY) - anim.y.value) <= F32(radius + 2);
        drawHead(anim, S32(anim.x.value + .5f), S32(anim.y.value + .5f), left, over, t, c, true);
    }

    // "+N": springs into place under the stack.
    if (hidden)
    {
        const F32 wantY = F32(top - radius - S32(shown) * step);
        if (mMoreScale.value <= .01f && mMoreScale.velocity == 0.f) mMoreY.snap(wantY);
        if (reduce) { mMoreY.snap(wantY); mMoreScale.snap(1.f); }
        else { mMoreY.step(wantY, dt, 260.f, 22.f); mMoreScale.step(1.f, dt, 420.f, 15.f); }
        const S32 cy = S32(mMoreY.value + .5f), r = S32(F32(radius - 4) * llmax(0.f, mMoreScale.value));
        if (r > 2)
        {
            const LLRect circle(cx - r, cy + r, cx + r, cy - r);
            AurexaProfileDraw::ellipse(circle, c.surface % .96f);
            if (mMoreScale.value > .6f) AeloRPDraw::text("+" + std::to_string(hidden), cx, cy, c.text, true, 2 * radius, 1, false);
            mHits.push_back({Hit::More, circle, LLUUID::null, ""});
        }
    }
    else mMoreScale.snap(0.f);
}
}

bool conversationReadable(const LLUUID& session)
{
    auto* tab = LLFloaterIMSessionTab::findConversation(session);
    if (!gFocusMgr.getAppHasFocus() || !tab || !tab->isShown() || !tab->isMessagePaneExpanded())
        return false;
    if (!tab->isTornOff())
    {
        auto* container = LLFloaterIMContainer::findInstance();
        if (!container || !container->isShown() || container->getSelectedSession() != session)
            return false;
    }
    LLView* history = tab->getChatHistory();
    if (!history || !history->isInVisibleChain() || !gFloaterView)
        return false;
    const LLRect transcript = history->calcScreenRect();
    for (LLView* view : *gFloaterView->getChildList())
    {
        if (view->isInVisibleChain() && view->calcScreenRect().overlaps(transcript))
            return history->hasAncestor(view);
    }
    return false;
}

int width(bool left)
{
    const bool there = !sHeads.empty() && enabled() && !busy() && (gSavedSettings.getS32("AeloChatHeadsSide") == 1) == left;
    return there ? 66 : 0;
}

bool replacesToasts()
{
    // While you build nothing pops up at all; the unread count waits on the conversation.
    if (enabled() && busy() && RPCreatorMode::active()) return true;
    // On Do Not Disturb the viewer holds its own pop-ups back.
    return showsMessages() && !busy() && gSavedSettings.getBOOL("AeloChatHeadsHideToasts");
}

void update()
{
    if (LLStartUp::getStartupState() != STATE_STARTED || !gViewerWindow) return;
    if (!sConnected && LLIMModel::instanceExists())
    {
        LLIMModel::getInstance()->addNewMsgCallback(&onMessage);
        LLIMModel::getInstance()->addNoUnreadMsgsCallback(&onRead);
        sConnected = true;
    }
    // Forget conversations that closed, and ones you opened another way.
    for (auto it = sHeads.begin(); it != sHeads.end();)
    {
        if (!LLIMModel::getInstance()->findIMSession(it->session) || conversationReadable(it->session) ||
            AeloVesper::holding(it->session)) it = sHeads.erase(it);
        else ++it;
    }
    auto* root = gViewerWindow->getRootView();
    if (!root) return;
    auto* layer = sLayer.get();
    if (!layer)
    {
        layer = new Layer;
        layer->setRect(root->getLocalRect());
        layer->setFollowsAll();
        root->addChild(layer);
        sLayer = layer->getHandle();
    }
    else if (layer->getRect() != root->getLocalRect())
        layer->setShape(root->getLocalRect());
}
}
