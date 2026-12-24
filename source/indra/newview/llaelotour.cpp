// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelotour.h"
#include "llaelotourscript.h"

#include "llaeloappearance.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h"
#include "llrptopbar.h"
#include "llagent.h"
#include "llcallbacklist.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llmodaldialog.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llprogressview.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llrootview.h"
#include "llstartup.h"
#include "llui.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include <algorithm>
#include <cmath>
#include <map>
#include <memory>
#include <functional>
#include <vector>

namespace AeloTour
{
namespace
{
using namespace AeloTourScript;
namespace Draw = AurexaProfileDraw;

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }
F32 ease(F32 t) { t = llclamp(t, 0.f, 1.f); return t * t * (3.f - 2.f * t); }
LLRect mixRect(const LLRect& a, const LLRect& b, F32 t)
{
    const auto m = [t](S32 x, S32 y) { return S32(std::lround(F32(x) + (F32(y) - F32(x)) * t)); };
    return LLRect(m(a.mLeft, b.mLeft), m(a.mTop, b.mTop), m(a.mRight, b.mRight), m(a.mBottom, b.mBottom));
}

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}

void write(const LLFontGL* f, const std::string& text, S32 x, S32 y, const LLColor4& color, LLFontGL::HAlign align = LLFontGL::LEFT)
{
    f->renderUTF8(text, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, S32_MAX, nullptr, true);
}

// Word-wrapped lines; a blank line between paragraphs.
std::vector<std::string> wrap(const LLFontGL* f, const std::string& text, S32 width)
{
    std::vector<std::string> lines;
    size_t start = 0;
    while (start <= text.size())
    {
        const size_t end = std::min(text.find('\n', start), text.size());
        LLWString paragraph = utf8str_to_wstring(text.substr(start, end - start));
        if (paragraph.empty()) lines.emplace_back();
        while (!paragraph.empty())
        {
            S32 n = f->maxDrawableChars(paragraph.c_str(), F32(width), S32(paragraph.size()), LLFontGL::WORD_BOUNDARY_IF_POSSIBLE);
            n = llmax(1, n);
            std::string line = wstring_to_utf8str(paragraph.substr(0, size_t(n)));
            LLStringUtil::trimTail(line);
            lines.push_back(line);
            paragraph.erase(0, size_t(n));
            while (!paragraph.empty() && paragraph[0] == ' ') paragraph.erase(0, 1);
        }
        start = end + 1;
    }
    return lines;
}

// An outline just inside a rounded rectangle.
void ring(const LLRect& b, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(b.mLeft), r = F32(b.mRight), bo = F32(b.mBottom), t = F32(b.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - bo) * .5f));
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
            const F32 cy = c < 2 ? t - radius : bo + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
}

// The control a lesson talks about, if it is on screen now.
LLView* anchorView(const std::string& id)
{
    if (id.empty()) return nullptr;
    if (id.rfind("floater:", 0) == 0)
    {
        std::string rest = id.substr(8), child;
        if (const size_t slash = rest.find('/'); slash != std::string::npos) { child = rest.substr(slash + 1); rest.resize(slash); }
        if (rest == "inventory") rest = RPTopBar::inventoryFloater();
        if (rest == "appearance") rest = "aelo_outfits";
        auto* floater = LLFloaterReg::findInstance(rest);
        if (!floater || !floater->isInVisibleChain() || floater->isMinimized()) return nullptr;
        if (!child.empty())
            if (auto* part = floater->findChild<LLView>(child); part && part->isInVisibleChain()) return part;
        return floater;
    }
    // Only a control with a real place on screen counts; otherwise look it up by name.
    if (auto* view = RPTopBar::anchor(id); view && view->calcScreenRect().getWidth() > 4 && view->calcScreenRect().getHeight() > 4) return view;
    // The Orbit controls are named buttons: find the shown one by name.
    static const std::map<std::string, std::string> names{
        {"rail:back", "Back"}, {"rail:forward", "Forward"}, {"rail:home", "Home"}, {"rail:search", "Search"},
        {"rail:people", "People"}, {"rail:inventory", "Inventory"}, {"rail:map", "Map"}, {"rail:menu", "Orbit menu"},
        {"bar:profile", "Profile and availability"}, {"bar:compass", "Compass and location"},
        {"bar:favorite", "Favorite this place (right-click to copy its link)"}, {"bar:search", "Search"},
        {"bar:tools", "All tools"}, {"bar:notifications", "Open Notification Center"}};
    const auto found = names.find(id);
    if (found == names.end() || !gViewerWindow) return nullptr;
    // The search walks the whole interface: keep its answer, and look again twice a second.
    static std::string cachedId;
    static LLHandle<LLView> cached;
    static F64 nextSearch = 0.;
    const F64 now = secondsNow();
    if (cachedId == id && now < nextSearch)
    {
        auto* view = cached.get();
        return view && view->isInVisibleChain() ? view : nullptr;
    }
    cachedId = id;
    nextSearch = now + .5;
    LLView* best = nullptr;
    std::function<void(LLView*)> visit = [&](LLView* view)
    {
        for (auto* child : *view->getChildList())
        {
            if (!child->getVisible()) continue;
            if (child->getName() == found->second && child->getRect().getWidth() > 4 && child->getRect().getHeight() > 4)
            {
                // Rail controls sit at the left; of two matches keep the leftmost (rail) or topmost (bar).
                LLRect r;
                child->localRectToOtherView(child->getLocalRect(), &r, gViewerWindow->getRootView());
                LLRect b;
                if (best) best->localRectToOtherView(best->getLocalRect(), &b, gViewerWindow->getRootView());
                const bool rail = id.rfind("rail:", 0) == 0;
                if (!best || (rail ? r.mLeft < b.mLeft : r.mTop > b.mTop)) best = child;
            }
            visit(child);
        }
    };
    visit(gViewerWindow->getRootView());
    cached = best ? best->getHandle() : LLHandle<LLView>();
    static std::string missing;
    if (!best && missing != id) { missing = id; LL_INFOS("AeloTour") << "No spotlight target on screen for " << id << LL_ENDL; }
    return best;
}

void openWindow(const std::string& name)
{
    if (name.empty() || LLStartUp::getStartupState() != STATE_STARTED) return;
    LLFloaterReg::showInstance(name == "inventory" ? std::string(RPTopBar::inventoryFloater()) : name);
}

void remember(int step, bool seen)
{
    if (gAgentID.isNull()) return;
    LLSD value = gSavedPerAccountSettings.getLLSD("AeloTourProgress");
    if (!value.isMap()) value = LLSD::emptyMap();
    value["step"] = clampStep(step);
    if (seen) value["seen"] = true;
    gSavedPerAccountSettings.setLLSD("AeloTourProgress", value);
}

class Overlay final : public LLPanel
{
public:
    Overlay() : LLPanel(LLPanel::Params()) { setMouseOpaque(false); }
    int step = 0;
    bool mRefitQueued = false;

    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK) override { return press(x, y); }
    bool handleMouseUp(S32 x, S32 y, MASK) override { return inBubble(x, y); }
    bool handleRightMouseDown(S32 x, S32 y, MASK) override { return inBubble(x, y); }
    bool handleRightMouseUp(S32 x, S32 y, MASK) override { return inBubble(x, y); }
    bool handleDoubleClick(S32 x, S32 y, MASK) override { return inBubble(x, y); }
    bool handleScrollWheel(S32 x, S32 y, S32) override { return inBubble(x, y); }
    bool handleToolTip(S32 x, S32 y, MASK) override { return inBubble(x, y); }
    bool handleHover(S32 x, S32 y, MASK) override
    {
        for (const auto& hit : mHits)
            if (hit.rect.pointInRect(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
        if (inBubble(x, y)) { getWindow()->setCursor(UI_CURSOR_ARROW); return true; }
        return false;
    }

private:
    struct Hit { LLRect rect; std::function<void()> click; };
    bool inBubble(S32 x, S32 y) const { return mShown && (mBubble.pointInRect(x, y) || mMascot.pointInRect(x, y)); }
    // Outside the bubble every click reaches the viewer: the spotlight only
    // shows where to look, it never locks the rest of the screen.
    bool press(S32 x, S32 y)
    {
        for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
            if (it->rect.pointInRect(x, y)) { const auto click = it->click; click(); return true; }
        if (mShown && mMascot.pointInRect(x, y)) { mHopFrom = mFeet; mHopAt = secondsNow(); return true; } // a happy hop
        return inBubble(x, y);
    }
    void enter();
    void placeMascot(const LLVector2& feet, F64 now);

    std::vector<Hit> mHits;
    int mEntered = -1;
    bool mShown = false, mHasHole = false;
    LLRect mHole, mHoleFrom, mHoleTarget, mBubble, mBubbleFrom, mBubbleTarget, mMascot;
    F64 mMoveAt = 0., mBubbleAt = 0., mHopAt = -10., mBlinkAt = 0., mNextBlink = 3.;
    F32 mDim = 0.f;
    LLVector2 mFeet, mHopFrom, mHopTo;
};

LLHandle<LLView> overlay;

void Overlay::enter()
{
    mEntered = step;
    remember(step, false);
    openWindow(lessons[step].open);
    mMoveAt = secondsNow();
    mHoleFrom = mHole;
    mBubbleFrom = mBubble;
}

void Overlay::placeMascot(const LLVector2& feet, F64 now)
{
    if ((feet - mHopTo).length() > 2.f)
    {
        mHopFrom = mHopAt > 0. && now - mHopAt < .6 ? mFeet : (mHopTo.lengthSquared() == 0.f ? feet : mHopTo);
        mHopTo = feet;
        mHopAt = now;
    }
}

void Overlay::draw()
{
    mHits.clear();
    mShown = false;
    if (LLStartUp::getStartupState() != STATE_STARTED || !gViewerWindow) return;
    // Keep the layer on the whole window and above everything else. The child
    // list is being drawn right now, so moving it waits for the next idle.
    if (auto* root = gViewerWindow->getRootView();
        root && (getParent() != root || getRect() != root->getLocalRect() || root->getChildList()->front() != this) && !mRefitQueued)
    {
        mRefitQueued = true;
        doOnIdleOneTime([handle = getHandle()]
        {
            auto* self = dynamic_cast<Overlay*>(handle.get());
            auto* root = gViewerWindow ? gViewerWindow->getRootView() : nullptr;
            if (!self || !root) return;
            self->mRefitQueued = false;
            if (self->getParent() != root) { if (self->getParent()) self->getParent()->removeChild(self); root->addChild(self); }
            self->setShape(root->getLocalRect());
            root->sendChildToFront(self);
        });
    }
    if (auto* progress = gViewerWindow->getProgressView(); progress && progress->getVisible()) return;
    // A dialog that must be answered first (new accounts often get one at
    // login) takes every click until it is. Drawn over it, the tour would hide
    // it and nothing could be clicked: wait until it's answered.
    if (LLModalDialog::activeCount() > 0) return;
    step = clampStep(step);
    if (mEntered != step) enter();
    const auto& lesson = lessons[step];
    const F64 now = secondsNow();
    const bool still = AeloAppearance::tokens.reduceMotion;
    const LLRect area = getLocalRect();
    const S32 W = area.getWidth(), H = area.getHeight();
    if (W < 200 || H < 200) return;
    mShown = true;

    // The spotlight: the lesson's control, padded, gliding from the last one.
    LLRect want;
    bool has = false;
    if (auto* target = anchorView(lesson.target))
    {
        // Screen coordinates on both sides: no assumptions about where either view sits.
        const LLRect screen = target->calcScreenRect(), mine = calcScreenRect();
        want = screen;
        want.translate(-mine.mLeft, -mine.mBottom);
        want.stretch(8);
        has = want.getWidth() > 8 && want.getHeight() > 8 && want.overlaps(area);
        if (has) want.intersectWith(area);
        static std::string reported;
        if (!has && reported != lesson.target)
        {
            reported = lesson.target;
            LL_INFOS("AeloTour") << "Spotlight target " << lesson.target << " at " << screen << " is outside the tour layer " << mine << LL_ENDL;
        }
    }
    if (has != mHasHole || (has && want != mHoleTarget))
    {
        mHoleFrom = mHasHole ? mHole : area; // the first spotlight closes in from the whole screen
        mHoleTarget = want;
        mHasHole = has;
        mMoveAt = now;
    }
    const F32 glide = still ? 1.f : ease(F32((now - mMoveAt) / .45));
    mHole = has ? mixRect(mHoleFrom, mHoleTarget, glide) : LLRect();

    // Dim: deep around a spotlight, light on "try it" lessons, none while a menu is open.
    const F32 dimTarget = has ? .66f : .3f;
    mDim += (dimTarget - mDim) * llmin(1.f, F32(LLFrameTimer::getFrameDeltaTimeF32()) * 8.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const LLColor4 shade(.02f, .025f, .05f, mDim);
    if (mDim > .005f)
    {
        if (has)
        {
            gl_rect_2d(0, H, W, mHole.mTop, shade, true);
            gl_rect_2d(0, mHole.mBottom, W, 0, shade, true);
            gl_rect_2d(0, mHole.mTop, mHole.mLeft, mHole.mBottom, shade, true);
            gl_rect_2d(mHole.mRight, mHole.mTop, W, mHole.mBottom, shade, true);
        }
        else gl_rect_2d(0, H, W, 0, shade, true);
    }
    const LLColor4 accent(.53f, .57f, 1.f, 1.f);
    if (has)
    {
        const F32 pulse = still ? .8f : .55f + .45f * F32(std::sin(now * 3.4));
        ring(mHole, 14.f, 2.5f, accent % pulse);
        LLRect halo(mHole);
        halo.stretch(4);
        ring(halo, 18.f, 2.f, accent % (.25f * pulse));
    }

    // The bubble's text.
    const auto* titleFont = font("Large", true);
    const auto* bodyFont = font("Medium", false);
    const auto* smallBold = font("Small", true);
    const S32 bw = llmin(392, W - 32), pad = 20;
    const auto lines = wrap(bodyFont, lesson.body, bw - 2 * pad);
    const S32 lineH = S32(bodyFont->getLineHeight()) + 3;
    const S32 bh = pad + 16 + 8 + 26 + 8 + S32(lines.size()) * lineH + 16 + 34 + pad;
    const S32 mascotSize = 76, gap = 14;

    // Place the bubble beside the spotlight, with Aelo between them.
    LLRect bubble;
    LLVector2 feet;
    const auto clampX = [&](S32 x) { return llclamp(x, 16, W - 16 - bw); };
    const auto clampTop = [&](S32 top) { return llclamp(top, bh + 16, H - 16); };
    if (has)
    {
        // From where the spotlight is going, not where it is mid-glide: a moving
        // target would restart the glide every frame and the spotlight would never land.
        const LLRect& spot = mHoleTarget;
        const S32 cy = spot.getCenterY();
        const S32 rightX = spot.mRight + gap + mascotSize + gap, leftX = spot.mLeft - gap - mascotSize - gap - bw;
        if (rightX + bw <= W - 16)
        {
            const S32 top = clampTop(cy + bh / 2);
            bubble = LLRect(rightX, top, rightX + bw, top - bh);
            feet = LLVector2(F32(spot.mRight + gap + mascotSize / 2), F32(bubble.mBottom + 8));
        }
        else if (leftX >= 16)
        {
            const S32 top = clampTop(cy + bh / 2);
            bubble = LLRect(leftX, top, leftX + bw, top - bh);
            feet = LLVector2(F32(bubble.mRight + gap + mascotSize / 2), F32(bubble.mBottom + 8));
        }
        else
        {
            // Above or below, whichever has room; Aelo stands at the bubble's left.
            const bool below = spot.mBottom - gap - bh >= 16 || spot.mTop + gap + bh > H - 16;
            const S32 x = clampX(spot.getCenterX() - bw / 2 + mascotSize / 2);
            const S32 top = below ? clampTop(spot.mBottom - gap) : clampTop(spot.mTop + gap + bh);
            bubble = LLRect(x, top, x + bw, top - bh);
            feet = LLVector2(F32(llmax(16 + mascotSize / 2, bubble.mLeft - gap - mascotSize / 2)), F32(bubble.mBottom + 8));
        }
    }
    else
    {
        const S32 x = clampX(W / 2 - bw / 2 + mascotSize / 2), top = clampTop(H * 58 / 100 + bh / 2);
        bubble = LLRect(x, top, x + bw, top - bh);
        feet = LLVector2(F32(llmax(16 + mascotSize / 2, bubble.mLeft - gap - mascotSize / 2)), F32(bubble.mBottom + 8));
    }
    if (bubble != mBubbleTarget) { mBubbleFrom = mBubble.isEmpty() ? bubble : mBubble; mBubbleTarget = bubble; mBubbleAt = now; }
    mBubble = still ? bubble : mixRect(mBubbleFrom, mBubbleTarget, ease(F32((now - mBubbleAt) / .45)));
    if (mBubble.isEmpty()) mBubble = bubble;

    // Aelo: hops to a new spot, bobs while waiting, blinks and looks at the spotlight.
    placeMascot(feet, still ? now - 10. : now);
    {
        const F32 hopT = F32((now - mHopAt) / .6);
        LLVector2 at = mHopTo;
        F32 sx = 1.f, sy = 1.f;
        if (!still && hopT < 1.f)
        {
            const F32 e = ease(hopT);
            at = mHopFrom + (mHopTo - mHopFrom) * e;
            at.mV[VY] += std::sin(F_PI * hopT) * 64.f;
            sy = 1.f + .12f * std::sin(F_PI * hopT);
        }
        else if (!still && hopT < 1.35f)
        {
            sy = 1.f - .16f * std::sin(F_PI * (hopT - 1.f) / .35f); // squash on landing
        }
        else if (!still)
        {
            const F32 bounce = std::fabs(F32(std::sin(now * 2.6)));
            at.mV[VY] += bounce * 7.f;
            sy = .93f + .09f * bounce;
        }
        sx = 1.f / std::sqrt(llmax(.5f, sy));
        mFeet = at;
        const S32 w = S32(mascotSize * sx), h = S32(mascotSize * sy);
        const S32 left = S32(at.mV[VX]) - w / 2, bottom = S32(at.mV[VY]);
        mMascot = LLRect(left, bottom + h, left + w, bottom);
        // Shadow, smaller while in the air.
        const F32 lift = at.mV[VY] - mHopTo.mV[VY];
        const S32 sw = S32(F32(mascotSize) * .55f * (1.f - llclamp(lift / 120.f, 0.f, .6f)));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        Draw::ellipse(LLRect(S32(mHopTo.mV[VX]) - sw / 2, S32(mHopTo.mV[VY]) + 4, S32(mHopTo.mV[VX]) + sw / 2, S32(mHopTo.mV[VY]) - 4), LLColor4(0.f, 0.f, 0.f, .3f));
        const bool lightTheme = AeloRPDraw::colors().light;
        const LLColor4 body = lightTheme ? LLColor4(.09f, .1f, .14f, 1.f) : LLColor4::white;
        static LLUIImagePtr logo = LLUI::getUIImage("AurexaLoginLogo");
        if (logo) logo->draw(left, bottom, w, h, body);
        // Eyes on the upper sweep of the logo, following the spotlight.
        if (now >= mNextBlink) { mBlinkAt = now; mNextBlink = now + 2.5 + 3. * std::fmod(now * 7.13, 1.); }
        const F32 blink = now - mBlinkAt < .13 ? .15f : 1.f;
        const LLColor4 eye = lightTheme ? LLColor4(1.f, 1.f, 1.f, 1.f) : LLColor4(.1f, .11f, .19f, 1.f);
        const F32 r = F32(mascotSize) * .05f;
        F32 lookX = 0.f, lookY = 0.f;
        if (has)
        {
            lookX = llclamp((F32(mHole.getCenterX()) - at.mV[VX]) / 220.f, -1.f, 1.f) * r * .35f;
            lookY = llclamp((F32(mHole.getCenterY()) - (at.mV[VY] + h * .6f)) / 220.f, -1.f, 1.f) * r * .35f;
        }
        for (const auto& [nx, ny] : {std::pair{.31f, .40f}, std::pair{.44f, .32f}})
        {
            const F32 ex = F32(left) + nx * F32(w) + lookX, ey = F32(bottom + h) - ny * F32(h) + lookY;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            Draw::ellipse(LLRect(S32(ex - r), S32(ey + r * 1.3f * blink), S32(ex + r), S32(ey - r * 1.3f * blink)), eye);
            if (blink > .5f)
                Draw::ellipse(LLRect(S32(ex - r * .2f), S32(ey + r * .75f), S32(ex + r * .3f), S32(ey + r * .25f)), lightTheme ? LLColor4(.1f, .11f, .19f, .8f) : LLColor4(1.f, 1.f, 1.f, .95f));
        }
    }

    // The speech bubble: white, with a tail toward Aelo.
    {
        const LLColor4 paper(1.f, 1.f, 1.f, 1.f), ink(.11f, .12f, .19f, 1.f), soft(.3f, .32f, .42f, 1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        LLRect shadow(mBubble);
        shadow.translate(0, -4);
        Draw::rounded(shadow, 20.f, LLColor4(0.f, 0.f, 0.f, .22f), LLColor4(0.f, 0.f, 0.f, .22f));
        Draw::rounded(mBubble, 20.f, paper, paper);
        {
            const bool leftSide = mFeet.mV[VX] < F32(mBubble.getCenterX());
            const F32 edge = leftSide ? F32(mBubble.mLeft) : F32(mBubble.mRight), out = leftSide ? -14.f : 14.f;
            const F32 y = F32(mBubble.mBottom) + 34.f;
            gGL.color4fv(paper.mV);
            gGL.begin(LLRender::TRIANGLES);
            gGL.vertex2f(edge, y + 12.f);
            gGL.vertex2f(edge + out, y - 4.f);
            gGL.vertex2f(edge, y - 4.f);
            gGL.end();
        }
        S32 y = mBubble.mTop - pad - 8;
        const S32 x = mBubble.mLeft + pad;
        int inSection = 0, sectionSize = 0;
        for (int i = 0; i < count; ++i)
            if (std::string(lessons[i].section) == lesson.section) { ++sectionSize; if (i <= step) ++inSection; }
        std::string kicker = lesson.section;
        LLStringUtil::toUpper(kicker);
        write(smallBold, kicker + "  \xC2\xB7  " + std::to_string(inSection) + " of " + std::to_string(sectionSize), x, y, accent % .95f);
        // Close, top right: the same as Skip tour.
        {
            S32 cx = -1, cy = -1;
            LLUI::getInstance()->getMousePositionLocal(this, &cx, &cy);
            const LLRect close(mBubble.mRight - pad - 18, y + 11, mBubble.mRight - pad + 4, y - 11);
            write(font("Medium", true), "\xC3\x97", close.getCenterX(), y, close.pointInRect(cx, cy) ? ink : soft, LLFontGL::HCENTER);
            mHits.push_back({close, [] { doOnIdleOneTime([] { stop(); }); }});
        }
        write(font("Small", false), std::to_string(step + 1) + " / " + std::to_string(count), mBubble.mRight - pad - 26, y, soft, LLFontGL::RIGHT);
        y -= 8 + 14;
        write(titleFont, lesson.title, x, y, ink);
        y -= 8 + 18;
        for (const auto& line : lines) { if (!line.empty()) write(bodyFont, line, x, y, soft); y -= lineH; }

        // Buttons: Back · Skip, then an optional tool and Next.
        S32 mx = -1, my = -1;
        LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
        const S32 by = mBubble.mBottom + pad + 17;
        const auto textButton = [&](const std::string& label, S32 bx, std::function<void()> click)
        {
            const S32 tw = smallBold->getWidth(label);
            const LLRect box(bx - 6, by + 15, bx + tw + 6, by - 15);
            write(smallBold, label, bx, by, box.pointInRect(mx, my) ? ink : soft);
            mHits.push_back({box, std::move(click)});
            return bx + tw + 18;
        };
        S32 bx = x;
        if (step > 0) bx = textButton("Back", bx, [this] { step = clampStep(step - 1); });
        const bool last = step == count - 1;
        if (!last) bx = textButton("Skip tour", bx, [] { doOnIdleOneTime([] { stop(); }); });
        // Next / Finish, at the right.
        const std::string nextLabel = step == 0 ? "Let's go!" : last ? "Finish" : "Next";
        const S32 nw = smallBold->getWidth(nextLabel) + 36;
        const LLRect next(mBubble.mRight - pad - nw, by + 17, mBubble.mRight - pad, by - 17);
        const LLColor4 face = next.pointInRect(mx, my) ? Draw::mix(accent, LLColor4::black, .12f) : Draw::mix(accent, LLColor4(.3f, .33f, .9f, 1.f), .5f);
        Draw::rounded(next, 17.f, face, face);
        write(smallBold, nextLabel, next.getCenterX(), by, LLColor4::white, LLFontGL::HCENTER);
        mHits.push_back({next, [this, last] { if (last) doOnIdleOneTime([] { stop(); }); else step = clampStep(step + 1); }});
        if (*lesson.action)
        {
            const std::string label = lesson.action;
            const S32 aw = smallBold->getWidth(label) + 28;
            const LLRect act(next.mLeft - 10 - aw, by + 17, next.mLeft - 10, by - 17);
            if (act.mLeft > bx)
            {
                ring(act, 17.f, 1.5f, accent);
                if (act.pointInRect(mx, my)) Draw::rounded(act, 17.f, accent % .1f, accent % .1f);
                write(smallBold, label, act.getCenterX(), by, Draw::mix(accent, ink, .35f), LLFontGL::HCENTER);
                const std::string window = lesson.actionWindow;
                mHits.push_back({act, [window] { openWindow(window); }});
            }
        }
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

Overlay* current() { return dynamic_cast<Overlay*>(overlay.get()); }
}

void start(bool resume)
{
    if (!gViewerWindow || LLStartUp::getStartupState() != STATE_STARTED) return;
    int step = 0;
    if (resume)
    {
        const LLSD value = gSavedPerAccountSettings.getLLSD("AeloTourProgress");
        if (value.isMap() && !value["seen"].asBoolean()) step = clampStep(value["step"].asInteger());
    }
    auto* view = current();
    if (!view)
    {
        auto* root = gViewerWindow->getRootView();
        view = new Overlay;
        view->setRect(root->getLocalRect());
        view->setFollowsAll();
        root->addChild(view);
        overlay = view->getHandle();
    }
    view->step = step;
}

void stop()
{
    if (auto* view = current())
    {
        remember(view->step, true);
        delete view;
    }
    overlay = LLHandle<LLView>();
}

bool active() { return current() != nullptr; }

void update()
{
    static LLUUID checkedAccount;
    static std::weak_ptr<LLNotification> pendingOffer;

    // Help and the affirmative button share this one-shot request. Wait for
    // login dialogs to close before attaching the overlay to the root view.
    if (LLModalDialog::activeCount() > 0) return;
    if (gSavedSettings.getBOOL("AeloTourRun"))
    {
        gSavedSettings.setBOOL("AeloTourRun", false);
        checkedAccount = gAgentID;
        if (auto offer = pendingOffer.lock()) LLNotificationsUtil::cancel(offer);
        pendingOffer.reset();
        start(true);
        return;
    }

    if (checkedAccount == gAgentID) return;
    checkedAccount = gAgentID;
    if (!gSavedSettings.getBOOL("AeloTourOnFirstLogin") || !gSavedSettings.getBOOL("AurexaOnboardingEnabled")) return;
    LLSD tour = gSavedPerAccountSettings.getLLSD("AeloTourProgress");
    if (!tour.isMap()) tour = LLSD::emptyMap();
    if (tour["offered"].asBoolean() || tour["seen"].asBoolean() ||
        gSavedPerAccountSettings.getLLSD("AurexaOnboardingProgress")["seen"].asBoolean()) return;

    // Remember the invitation even if it fades or is dismissed. Preserve
    // unfinished lessons so Help can still resume them.
    tour["offered"] = true;
    gSavedPerAccountSettings.setLLSD("AeloTourProgress", tour);
    pendingOffer = LLNotificationsUtil::add("AeloTourOffer", LLSD(), LLSD(),
        [account = gAgentID, session = gAgent.getSessionID()](const LLSD&, const LLSD& response)
        {
            if (response["TakeTour"].asBoolean() && LLStartUp::getStartupState() == STATE_STARTED &&
                account == gAgentID && session == gAgent.getSessionID() && !active())
                gSavedSettings.setBOOL("AeloTourRun", true);
        });
}
}
