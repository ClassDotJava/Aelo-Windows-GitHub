/** Photo mode's camera chrome. LGPL-2.1-only.
 *
 * One drawn layer under the live Studio controls: smoked glass over the
 * picture, line icons, the film strip of looks and the lens dial. Tool pages
 * are in rpphotopages.cpp. Keys that stand for a classic control still commit
 * that control, so restore and RLV checks stay exactly where they were.
 * Rects come from rpphotolayout.h. */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "rpphotodraw.h"
#include "llaelophotostudio.h"
#include "llaelophotofx.h"
#include "llaeloflycam.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llviewercontrol.h"
#include "llviewercamera.h"
#include "llviewerparcelmgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfocusmgr.h"
#include "lllocalcliprect.h"
#include "llscrolllistcell.h"
#include "llscrolllistitem.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "llpanel.h"
#include "llui.h"
#include "llwindow.h"
#include <algorithm>
#include <array>
#include <ctime>
#include <tuple>

using namespace RPPhotoDraw;
namespace Looks = AeloPhotoLooks;

namespace
{
constexpr std::array<const char*, RPPhotoStudio::kTools> toolIcons{
    "path:4,5 20,5 20,19 4,19 4,5|8,5 8,19|16,5 16,19|4,9.5 8,9.5|4,14.5 8,14.5|16,9.5 20,9.5|16,14.5 20,14.5", // looks
    "path:12,3 13.8,8.2 19,10 13.8,11.8 12,17 10.2,11.8 5,10 10.2,8.2 12,3|19,16 19,20|17,18 21,18",          // effects
    "path:9,18 15,18|10,21 14,21|9.3,15.5 9,14.3 7,12 6.2,9.5 6.6,6.6 8.5,4.2 12,3 15.5,4.2 17.4,6.6 17.8,9.5 17,12 15,14.3 14.7,15.5 9.3,15.5", // light
    "path:c9,8.5,3.2|9,2 9,3.4|2.5,8.5 3.9,8.5|4.4,3.9 5.4,4.9|13.6,3.9 12.6,4.9|10,20 7.6,18.4 7.6,15.6 10,14 12.4,14 14,11.8 17.4,11.8 19.4,14.4 21.4,15.6 21.4,18.6 19.4,20 10,20", // sky
    "path:c12,12,9|c12,12,4",                                                                                 // lens
    "path:4,4 20,4 20,20 4,20 4,4|7.5,7.5 16.5,7.5 16.5,16.5 7.5,16.5 7.5,7.5",                               // frame
    "path:c12,5,2|5,10 12,9 19,10|12,9 12,15|12,15 8,21|12,15 16,21",                                        // pose
    "path:c6,12,1.4|c12,12,1.4|c18,12,1.4",                                                                   // more
};
constexpr std::array<const char*, RPPhotoStudio::kTools> toolNames{"Looks", "Effects", "Light", "Sky", "Lens", "Frame", "Pose", "More"};
constexpr std::array<const char*, RPPhotoStudio::kModes> modeNames{"Photo", "Strip", "Trails", "Loop", "Cut-out"};

std::string aspectLabel(const std::string& v)
{
    if (v == "square") return "1:1";
    if (v == "portrait") return "4:5";
    if (v == "tall") return "3:4";
    if (v == "story") return "9:16";
    if (v == "landscape") return "3:2";
    if (v == "wide") return "16:9";
    return "Full";
}
F32 eased(F64 since, F64 length)
{
    if (AeloAppearance::tokens.reduceMotion) return 1.f;
    const F32 t = llclamp(F32(since / length), 0.f, 1.f), back = 1.f - t;
    return 1.f - back * back * back;
}

// The drawn layer itself. Not mouse-opaque: only its keys take clicks; the
// rest of the screen stays the viewfinder.
class Chrome final : public LLPanel
{
public:
    Chrome() : LLPanel(LLPanel::Params()) { setMouseOpaque(false); }
    std::function<void(const LLRect&)> paint;
    std::function<bool(S32, S32)> press, over;
    std::function<void(S32, S32)> drag;
    std::function<bool()> held; // the press began a drag
    std::function<void()> drop;
    std::function<bool(S32, S32, S32)> wheel;
    void draw() override { if (paint) paint(getLocalRect()); }
    bool handleMouseDown(S32 x, S32 y, MASK) override
    {
        if (!press || !press(x, y)) return false;
        if (held && held()) gFocusMgr.setMouseCapture(this);
        return true;
    }
    bool handleMouseUp(S32, S32, MASK) override
    {
        if (!hasMouseCapture()) return false;
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    void onMouseCaptureLost() override { if (drop) drop(); }
    bool handleHover(S32 x, S32 y, MASK) override
    {
        if (hasMouseCapture()) { if (drag) drag(x, y); return true; }
        if (!over || !over(x, y)) return false;
        LLUI::getInstance()->getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override { return wheel && wheel(x, y, clicks); }
};
}

LLView* RPPhotoStudio::Controller::createChrome(Layer layer)
{
    auto* chrome = new Chrome;
    chrome->paint = [this, layer](const LLRect& rect)
    {
        if (layer == Layer::Front) drawChromeFront(rect);
        else if (layer == Layer::Dock) drawDockGlass();
        else drawChrome(rect);
    };
    if (layer != Layer::Front) return chrome;
    chrome->press = [this](S32 x, S32 y) { return chromeMouse(x, y); };
    chrome->drag = [this](S32 x, S32 y) { if (mDrag) mDrag(x, y); };
    chrome->held = [this] { return bool(mDrag); };
    chrome->drop = [this] { mDrag = nullptr; mDialTurning = false; };
    chrome->over = [this](S32 x, S32 y)
    {
        for (auto it = mChromeHits.rbegin(); it != mChromeHits.rend(); ++it)
            if (it->rect.pointInRect(x, y)) return bool(it->click) || bool(it->drag);
        return false;
    };
    chrome->wheel = [this](S32 x, S32 y, S32 clicks)
    {
        if (!active()) return false;
        for (auto it = mChromeHits.rbegin(); it != mChromeHits.rend(); ++it)
            if (it->wheel && it->rect.pointInRect(x, y)) { it->wheel(clicks); return true; }
        return false;
    };
    return chrome;
}

bool RPPhotoStudio::Controller::coversPoint(S32 x, S32 y) const
{
    if (!active() || mHost.mClean) return false;
    if (mReview || mDrag) return true;
    for (const auto& hit : mChromeHits) if (hit.rect.pointInRect(x, y)) return true;
    const auto& p = mLayout;
    const auto inside = [x, y](const Rect& r) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; };
    if (inside(p.tools) || inside(p.bottom) || inside(p.film) || inside(p.title) || inside(p.modeBar) || inside(p.quickBar)) return true;
    const LLView* sheets[] = {mUI.get() ? mUI.get()->findChild<LLView>("rp_phone_drawer") : nullptr, mHost.findChild<LLView>("settings_dock")};
    for (const auto* sheet : sheets) if (sheet && sheet->getVisible() && sheet->getRect().pointInRect(x, y)) return true;
    return !mTool.empty() && inside(p.drawer);
}

bool RPPhotoStudio::Controller::chromeMouse(S32 x, S32 y)
{
    if (!active()) return false;
    // Text fields, the shutter and the last photos take their own clicks.
    if (mMenu.empty()) for (const auto& live : mLive) if (live.pointInRect(x, y)) return false;
    // Later keys are drawn on top, so they win.
    for (auto it = mChromeHits.rbegin(); it != mChromeHits.rend(); ++it)
        if (it->rect.pointInRect(x, y) && (it->click || it->drag || it->solid))
        {
            const auto click = it->click;
            const auto drag = it->drag;
            if (!it->menu) mMenu.clear();
            gFocusMgr.setKeyboardFocus(nullptr);
            if (click) click();
            mDrag = drag;
            if (mDrag) mDrag(x, y);
            return true;
        }
    const bool open = !mMenu.empty();
    mMenu.clear();
    return open;
}

void RPPhotoStudio::Controller::addHit(const LLRect& rect, std::function<void()> click, bool menu)
{
    ChromeHit hit;
    hit.rect = rect; hit.click = std::move(click); hit.menu = menu;
    mChromeHits.push_back(std::move(hit));
}

// The picture that will be kept, in interface points.
LLRect RPPhotoStudio::Controller::keptFrame(const LLRect& rect) const
{
    const auto f = RPPhotoCapturePolicy::crop(0, 0, rect.getWidth(), rect.getHeight(), frameAspect());
    return LLRect(f.x, f.y + f.h, f.x + f.w, f.y);
}

F32 RPPhotoStudio::Controller::lensMM() const
{
    auto* lens = mHost.findChild<LLSpinCtrl>("lens_mm");
    return lens ? F32(lens->getValue().asReal()) : 50.f;
}
void RPPhotoStudio::Controller::setLens(F32 mm)
{
    auto* lens = mHost.findChild<LLSpinCtrl>("lens_mm");
    if (!lens) return;
    lens->setValue(llclamp(mm, 12.f, 300.f));
    mHost.applyLens();
}
void RPPhotoStudio::Controller::stepLens(S32 by)
{
    const auto& all = Looks::lenses();
    const F32 mm = lensMM();
    S32 nearest = 0;
    for (S32 i = 1; i < S32(all.size()); ++i)
        if (std::fabs(std::log(F32(all[size_t(i)].mm) / llmax(mm, 1.f))) < std::fabs(std::log(F32(all[size_t(nearest)].mm) / llmax(mm, 1.f)))) nearest = i;
    setLens(F32(all[size_t(llclamp(nearest + by, 0, S32(all.size()) - 1))].mm));
}

// The camera goes round what it is looking at and keeps its distance, as an Alt drag on the world does.
void RPPhotoStudio::Controller::turnCamera(F32 around, F32 over)
{
    if (around == 0.f && over == 0.f) return;
    AeloPhoto::pause();
    AeloFlycam::orbit(around, over);
}
F32 RPPhotoStudio::Controller::cameraTilt() const
{
    return std::remainder(AeloFlycam::active() ? AeloFlycam::sampleFrame().roll * RAD_TO_DEG : gAgentCamera.getAurexaRoll(), 360.f);
}
void RPPhotoStudio::Controller::tiltCamera(F32 degrees)
{
    AeloPhoto::pause();
    if (!AeloFlycam::active()) { gAgentCamera.setAurexaRoll(degrees); return; }
    auto frame = AeloFlycam::sampleFrame();
    frame.roll = degrees * DEG_TO_RAD;
    AeloFlycam::applyFrame(frame);
}

void RPPhotoStudio::Controller::openTool(const std::string& name)
{
    const bool same = mTool == name;
    if (!mPage.empty() || mReview) showPage("");
    mTool = same ? std::string() : name;
    mScroll = 0.f;
    mToolAt = LLFrameTimer::getElapsedSeconds();
    if (mTool == "light") AeloPhotoFX::lampsHere();
}

void RPPhotoStudio::Controller::drawChrome(const LLRect& rect)
{
    mChromeHits.clear();
    mLive.clear();
    mTipText.clear();
    auto* ui = mUI.get();
    auto* view = mChrome.get();
    if (!active() || !ui || !view) return;
    auto& fx = AeloPhotoFX::state();
    if (mState.state() != State::Capturing) fx.peek.reset();
    AeloPhotoFX::setFrame(frameAspect());
    AeloPhotoFX::prepareWords();
    prepareLabels();
    // Text boxes show only while the open page has room for them.
    struct Fields
    {
        LLView& ui; std::vector<std::string>& shown;
        ~Fields()
        {
            for (const char* id : {"rp_words", "rp_caption", "rp_look_name"}) if (auto* field = ui.findChild<LLUICtrl>(id))
            {
                const bool on = std::find(shown.begin(), shown.end(), id) != shown.end();
                if (!on && field->getVisible()) gFocusMgr.releaseFocusIfNeeded(field);
                field->setVisible(on);
            }
        }
    } fields{*ui, mShownFields};
    mShownFields.clear();
    if (mHost.mClean) return;

    const auto& p = mLayout;
    const LLColor4 accent = accentColor();
    S32 mx = -1, my = -1;
    LLUI::getInstance()->getMousePositionLocal(view, &mx, &my);
    const auto hot = [&](const LLRect& b) { return b.pointInRect(mx, my); };
    const auto key = [&](const LLRect& b, std::function<void()> click, bool menu = false) { addHit(b, std::move(click), menu); };
    const auto solid = [this](const LLRect& b) { ChromeHit hit; hit.rect = b; hit.solid = true; mChromeHits.push_back(std::move(hit)); };
    const auto tip = [this](const std::string& text, S32 cx, S32 cy)
    {
        const S32 tw = fontSmall(true)->getWidth(text) + 22;
        mTip = LLRect(cx - tw / 2, cy + 14, cx + tw / 2, cy - 14);
        mTipText = text; // painted by the front layer, above any open sheet
    };

    // Gallery: a dim lightbox behind the sheet, and its actions as pills.
    if (mReview)
    {
        untextured();
        gl_rect_2d(rect, LLColor4(0.f, 0.f, 0.f, .62f), true);
        const LLRect sheet = box(p.review);
        glass(sheet, 24.f, sheetTint());
        fill(box(p.reviewSurface, p.review.x, p.review.y), 16.f, LLColor4(0.f, 0.f, 0.f, .35f));
        constexpr std::array<const char*, 4> ids{"rp_retake", "rp_open_folder", "rp_save", "rp_share"};
        constexpr std::array<const char*, 4> icons{"path:19,12 5,12|11,6 5,12 11,18", "path:3,6 3,19 21,19 21,8 11,8 9,6 3,6",
            "path:12,3 12,15|7,10 12,15 17,10|4,17 4,20 20,20 20,17", "path:c6,12,2.5|c18,6,2.5|c18,18,2.5|8.2,10.8 15.8,7.2|8.2,13.2 15.8,16.8"};
        for (size_t i = 0; i < ids.size(); ++i)
        {
            auto* button = ui->findChild<LLButton>(ids[i]);
            if (!button) continue;
            const LLRect b = box(p.reviewActions[i], p.review.x, p.review.y);
            const bool enabled = button->getEnabled(), primary = i == 2, over = enabled && hot(b);
            LLColor4 face = primary ? accent : sheetInk() % (over ? .14f : .08f);
            if (primary && over) face = Draw::mix(accent, LLColor4::white, .14f);
            if (!enabled) face.mV[VALPHA] *= .4f;
            fill(b, 20.f, face);
            const std::string text = button->getCurrentLabel().getString();
            const LLColor4 color = (primary ? onPaper : sheetInk()) % (enabled ? 1.f : .5f);
            const S32 tw = fontBody(true)->getWidth(text), iconW = 18, total = iconW + 8 + tw;
            const S32 left = b.getCenterX() - llmin(total, b.getWidth() - 16) / 2;
            icon(icons[i], left + 9, b.getCenterY(), 9, color, 1.9f);
            label(fontBody(true), text, left + iconW + 8, b.getCenterY(), color, LLFontGL::LEFT, b.getWidth() - iconW - 32);
            if (enabled) key(b, [button] { button->onCommit(); });
        }
        const LLRect exit = box(p.title);
        const LLRect round(exit.mLeft, exit.mTop, exit.mLeft + 46, exit.mBottom);
        glass(round, 23.f);
        icon(Icon::close, round.getCenterX(), round.getCenterY(), 9, ink, 2.f);
        key(round, [this] { command("back"); });
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        return;
    }

    const LLRect kept = keptFrame(rect);
    drawFrames(rect, kept);

    // Before and after: a line you can pull across the picture.
    if (fx.split > 0.f)
    {
        const S32 x = kept.mLeft + S32(F32(kept.getWidth()) * fx.split), y = kept.getCenterY();
        untextured();
        gl_rect_2d(x - 1, kept.mTop, x + 1, kept.mBottom, white(.9f), true);
        const LLRect grip(x - 20, y + 20, x + 20, y - 20);
        disc(grip, paper);
        icon(Icon::split, x, y, 10, onPaper, 2.f);
        for (const auto& [text, side] : {std::pair{std::string("Before"), -1}, std::pair{std::string("After"), 1}})
        {
            const S32 tw = fontSmall(true)->getWidth(text) + 20;
            const LLRect tag = side < 0 ? LLRect(x - 10 - tw, y + 52, x - 10, y + 28) : LLRect(x + 10, y + 52, x + 10 + tw, y + 28);
            fill(tag, 12.f, LLColor4(0.f, 0.f, 0.f, .55f));
            label(fontSmall(true), text, tag.getCenterX(), tag.getCenterY(), ink);
        }
        ChromeHit hit;
        hit.rect = LLRect(x - 22, kept.mTop, x + 22, kept.mBottom);
        hit.drag = [kept](S32 px, S32) { AeloPhotoFX::state().split = llclamp(F32(px - kept.mLeft) / F32(llmax(1, kept.getWidth())), .03f, .97f); };
        mChromeHits.push_back(std::move(hit));
    }
    if (!mDrag) mSkyGrab = -1;     // whatever part of the sky was held has been let go
    if (mTool == "light") drawLamps(rect);
    else if (mTool == "sky") drawSkyLights(rect);

    // Exit and where you are.
    {
        const LLRect b = box(p.title);
        const LLRect exit = box(p.exit, p.title.x, p.title.y);
        std::string place = LLViewerParcelMgr::getInstance()->getAgentParcelName();
        LLStringUtil::trim(place);
        if (place.empty()) place = "Photo mode";
        const S32 room = b.getWidth() - 62;
        const S32 tw = room > 100 ? llmin(room, llmax(fontBody(true)->getWidth("Photo mode"), fontSmall()->getWidth(place))) : 0;
        const LLRect pill(b.mLeft, b.mTop, b.mLeft + (tw ? 46 + tw + 18 : 46), b.mBottom);
        glass(pill, 23.f);
        solid(pill);
        disc(exit, white(hot(exit) ? .24f : .12f));
        icon(Icon::close, exit.getCenterX(), exit.getCenterY(), 8, ink, 2.f);
        key(exit, [this] { command("exit"); });
        if (tw)
        {
            label(fontBody(true), "Photo mode", b.mLeft + 50, b.getCenterY() + 8, ink, LLFontGL::LEFT, tw);
            label(fontSmall(), place, b.mLeft + 50, b.getCenterY() - 9, soft, LLFontGL::LEFT, tw);
        }
    }
    // Ways to shoot. The white pill slides to the chosen one.
    {
        const LLRect bar = box(p.modeBar);
        glass(bar, F32(bar.getHeight()) * .5f);
        solid(bar);
        S32 chosen = 0;
        for (S32 i = 0; i < kModes; ++i) if (mMode == modeNames[size_t(i)]) chosen = i;
        const F32 step = llclamp(LLFrameTimer::getFrameDeltaTimeF32() * 14.f, 0.f, 1.f);
        mModeShown = AeloAppearance::tokens.reduceMotion || mModeShown < 0.f ? F32(chosen) : lerp(mModeShown, F32(chosen), step);
        LLRect on = box(p.modes[0], p.modeBar.x, p.modeBar.y);
        on.translate(S32(std::lround(mModeShown * F32(p.modes[0].w))), 0);
        fill(on, F32(on.getHeight()) * .5f, paper);
        for (S32 i = 0; i < kModes; ++i)
        {
            const LLRect b = box(p.modes[size_t(i)], p.modeBar.x, p.modeBar.y);
            const F32 near01 = llclamp(1.f - std::fabs(mModeShown - F32(i)), 0.f, 1.f);
            label(fontSmall(true), modeNames[size_t(i)], b.getCenterX(), b.getCenterY(), Draw::mix(hot(b) ? ink : soft, onPaper, near01), LLFontGL::HCENTER, b.getWidth() - 2);
            key(b, [this, i] { mode(modeNames[size_t(i)]); });
        }
    }
    // Quick keys.
    {
        auto* timer = ui->findChild<LLComboBox>("rp_timer");
        auto* aspect = ui->findChild<LLComboBox>("rp_aspect");
        auto* guides = ui->findChild<LLCheckBoxCtrl>("rp_guides");
        const S32 seconds = timer ? timer->getValue().asInteger() : 0;
        const std::string shape = aspect ? aspectLabel(aspect->getValue().asString()) : std::string("Full");
        const bool grid = guides && guides->getValue().asBoolean();
        struct Key { const char* icon; std::string text, name; bool on; std::function<void()> click; bool menu; };
        const S32 heads = AeloPhoto::headsInFocus();
        const bool locked = AeloPhoto::faceLocked();
        // Flying stays on until its key turns it off: a shot or a page only sets it down for a moment.
        if (mFly && !AeloFlycam::navigating() && AeloFlycam::active() && mPage.empty() && !mReview) AeloFlycam::setNavigation(true);
        const bool flying = AeloFlycam::navigating();
        auto* hudBox = mHost.findChild<LLCheckBoxCtrl>("workspace_huds");
        const bool huds = hudBox && hudBox->getValue().asBoolean();
        const std::array<Key, kQuick> keys{{
            {Icon::face, std::string(), heads > 1 ? std::to_string(heads) + " heads in focus" : std::string(locked ? "Head locked" : "Focus on head"), locked,
                [this] { const auto message = AeloPhoto::focusFace(); if (!message.empty()) notify(message); }, false},
            {Icon::timer, seconds ? std::to_string(seconds) + "s" : std::string(), "Timer", seconds > 0, [this] { cycleTimer(); }, false},
            {Icon::shape, shape == "Full" ? std::string() : shape, "Shape", shape != "Full" || mMenu == "aspect", [this] { mMenu = mMenu == "aspect" ? std::string() : std::string("aspect"); }, true},
            {Icon::grid, std::string(), "Guide lines", grid, [guides, grid] { if (!guides) return; guides->setValue(!grid); guides->onCommit(); }, false},
            {Icon::fly, std::string(), flying ? "Flying \xC2\xB7 click to stop" : "Fly the camera", flying, [this, flying]
                {
                    mFly = !flying;
                    AeloFlycam::setNavigation(mFly);
                    notify(mFly ? "Flying \xC2\xB7 W A S D move, E and C go up and down \xC2\xB7 click the picture to look, Tab frees the pointer" :
                        "Flying off \xC2\xB7 hold Alt and drag to circle around");
                }, false},
            {Icon::hud, std::string(), huds ? "My HUDs are showing" : "Show my HUDs", huds, [this, hudBox, huds]
                {
                    if (!hudBox) return;
                    hudBox->setValue(!huds);
                    notify(huds ? "HUDs hidden" : "Your HUDs are showing and work as usual \xC2\xB7 they are never in the photo");
                }, false},
            {Icon::split, std::string(), "Before and after", fx.split > 0.f, [] { auto& s = AeloPhotoFX::state(); s.split = s.split > 0.f ? 0.f : .5f; }, false},
            {Icon::hide, std::string(), "Hide controls", false, [this] { mHost.setCleanView(true); }, false},
        }};
        const LLRect bar = box(p.quickBar);
        glass(bar, 22.f);
        solid(bar);
        for (size_t i = 0; i < keys.size(); ++i)
        {
            const LLRect b = box(p.quicks[i], p.quickBar.x, p.quickBar.y);
            const bool over = hot(b);
            if (keys[i].on) fill(LLRect(b.mLeft + 2, b.mTop, b.mRight - 2, b.mBottom), 17.f, accent % .42f);
            else if (over) fill(LLRect(b.mLeft + 2, b.mTop, b.mRight - 2, b.mBottom), 17.f, white(.12f));
            const bool worded = !keys[i].text.empty();
            icon(keys[i].icon, b.getCenterX(), b.getCenterY() + (worded ? 7 : 0), worded ? 7 : 10, ink);
            if (worded) label(fontSmall(), keys[i].text, b.getCenterX(), b.mBottom + 10, ink);
            key(b, keys[i].click, keys[i].menu);
            if (over && mMenu.empty()) tip(keys[i].name, llclamp(b.getCenterX(), 70, rect.getWidth() - 70), bar.mBottom - 22);
        }
    }

    // Glass behind the live drawer, tool pages and status message.
    const auto closeKey = [&](const LLColor4& color)
    {
        const LLRect close = box(p.drawerClose, p.drawer.x, p.drawer.y);
        if (hot(close)) disc(close, color % .12f);
        icon(Icon::close, close.getCenterX(), close.getCenterY(), 8, color, 2.f);
        key(close, [this] { command("close"); });
    };
    if (auto* sheet = ui->findChild<LLView>("rp_phone_drawer"); sheet && sheet->getVisible())
    {
        glass(sheet->getRect(), 22.f, sheetTint());
        closeKey(sheetInk());
    }
    // The classic pages' dock sits outside this layer; its glass is drawn under
    // it (drawDockGlass), and only its close key here.
    if (auto* dock = mHost.findChild<LLView>("settings_dock"); dock && dock->getVisible()) closeKey(sheetInk());
    if (auto* status = mStatusPill.get(); status && status->getVisible())
    {
        // Only as wide as what it says.
        LLRect pill = status->getRect();
        if (auto* words = ui->findChild<LLTextBox>("rp_status"))
        {
            const S32 middle = pill.getCenterX(), want = llmin(pill.getWidth(), fontBody()->getWidth(words->getText()) + 44);
            pill.mLeft = middle - want / 2;
            pill.mRight = pill.mLeft + want;
        }
        glass(pill, F32(pill.getHeight()) * .5f, sheetTint());
    }

    // Tools.
    {
        const LLRect rail = box(p.tools);
        glass(rail, 24.f);
        solid(rail);
        for (S32 i = 0; i < kTools; ++i)
        {
            const LLRect b = box(p.actions[size_t(i)], p.tools.x, p.tools.y);
            const std::string name = toolNames[size_t(i)];
            std::string id = name;
            LLStringUtil::toLower(id);
            const bool on = mTool == id || (i == kTools - 1 && mTool.empty() && !mPage.empty()), over = hot(b);
            if (on) fill(b, 16.f, paper);
            else if (over) fill(b, 16.f, white(.11f));
            const LLColor4 color = on ? onPaper : ink;
            if (p.labelled)
            {
                icon(toolIcons[size_t(i)], b.getCenterX(), b.getCenterY() + 8, 10, color);
                label(fontSmall(on), name, b.getCenterX(), b.mBottom + 11, on ? onPaper : over ? ink : soft, LLFontGL::HCENTER, b.getWidth());
            }
            else
            {
                icon(toolIcons[size_t(i)], b.getCenterX(), b.getCenterY(), 10, color);
                if (over) { if (p.rail) tip(name, rail.mRight + 46, b.getCenterY()); else tip(name, llclamp(b.getCenterX(), 40, rect.getWidth() - 40), rail.mTop + 20); }
            }
            key(b, [this, id] { openTool(id); });
        }
    }

    if (p.film.h > 0) drawFilm(box(p.film), mx, my);

    // The corner your hand rests in: lens dial, shutter, last photos.
    {
        const LLRect deck = box(p.bottom);
        glass(deck, p.rail ? 36.f : 38.f);
        solid(deck);
        const LLRect dial = box(p.dial, p.bottom.x, p.bottom.y);
        const F32 cx = F32(dial.getCenterX()), cy = F32(dial.getCenterY()), r = F32(dial.getWidth()) * .5f, mm = lensMM();
        const F32 target = std::log2(llmax(mm, 1.f) / 24.f) * 48.f, step = llclamp(LLFrameTimer::getFrameDeltaTimeF32() * 12.f, 0.f, 1.f);
        mDialShown = AeloAppearance::tokens.reduceMotion || mDialShown < -900.f ? target : lerp(mDialShown, target, step);
        dot(cx, cy, r, LLColor4(.04f, .045f, .06f, .95f));
        untextured();
        gGL.begin(LLRender::LINES);
        for (S32 k = 0; k < 60; ++k)
        {
            const F32 a = (90.f - F32(k) * 6.f + mDialShown) * DEG_TO_RAD, len = k % 5 ? 5.f : 9.f;
            gGL.color4f(1.f, 1.f, 1.f, k % 5 ? .35f : .85f);
            gGL.vertex2f(cx + std::cos(a) * (r - 3.f), cy + std::sin(a) * (r - 3.f));
            gGL.vertex2f(cx + std::cos(a) * (r - 3.f - len), cy + std::sin(a) * (r - 3.f - len));
        }
        gGL.end();
        dot(cx, cy, r * .70f, hot(dial) ? LLColor4(.14f, .15f, .21f, 1.f) : LLColor4(.10f, .11f, .155f, 1.f));
        gGL.color4f(1.f, .70f, .49f, 1.f);
        gGL.begin(LLRender::TRIANGLES);
        gGL.vertex2f(cx, cy + r * .72f);
        gGL.vertex2f(cx - 5.f, cy + r * .72f + 8.f);
        gGL.vertex2f(cx + 5.f, cy + r * .72f + 8.f);
        gGL.end();
        LLFontGL::getFontSansSerifHuge()->renderUTF8(std::to_string(S32(std::lround(mm))), 0, cx, cy + 5.f, ink, LLFontGL::HCENTER, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW);
        label(fontSmall(), "mm", dial.getCenterX(), dial.getCenterY() - 15, soft);
        // The ring round the dial turns the camera itself: round what it looks
        // at, over it, and on its side. The middle is still the lens.
        ChromeHit hit;
        hit.rect = dial;
        hit.rect.stretch(9);
        const S32 dcx = dial.getCenterX(), dcy = dial.getCenterY(), reach = dial.getWidth() / 2;
        const DialPart part = hot(hit.rect) ? dialPart(mx - dcx, my - dcy, reach) : DialPart::None;
        const bool onRing = hot(hit.rect) && part != DialPart::Lens, turning = mDialTurning || onRing;
        const F32 orbit = r + 4.f, tilt = cameraTilt();
        const LLColor4 warm(1.f, .70f, .49f, 1.f);
        untextured();
        gGL.color4f(1.f, 1.f, 1.f, turning ? .6f : .24f);
        gGL.begin(LLRender::LINE_STRIP);
        for (S32 k = 0; k <= 48; ++k)
        {
            const F32 a = F32(k) * F_TWO_PI / 48.f;
            gGL.vertex2f(cx + std::cos(a) * orbit, cy + std::sin(a) * orbit);
        }
        gGL.end();
        // The horizon as the picture has it: level when the two marks lie flat.
        gGL.color4fv((std::fabs(tilt) > .5f ? warm : LLColor4(1.f, 1.f, 1.f, turning ? .9f : .5f)).mV);
        gGL.begin(LLRender::LINES);
        for (const F32 side : {0.f, F_PI})
        {
            const F32 a = tilt * DEG_TO_RAD + side;
            gGL.vertex2f(cx + std::cos(a) * (orbit - 3.f), cy + std::sin(a) * (orbit - 3.f));
            gGL.vertex2f(cx + std::cos(a) * (orbit + 3.f), cy + std::sin(a) * (orbit + 3.f));
        }
        gGL.end();
        // Where the camera stands, seen from above with north at the top.
        const F32 stands = AeloFlycam::sampleFrame().yaw + F_PI;
        dot(cx + std::cos(stands) * orbit, cy + std::sin(stands) * orbit, turning ? 4.5f : 3.5f, warm);
        untextured();
        hit.click = [this] { mDialFrom = -10000; };
        hit.drag = [this, dcx, dcy, reach](S32 x, S32 y)
        {
            if (mDialFrom < -9999)
            {
                mDialFrom = mTurnX = x;
                mTurnY = y;
                mDialStart = lensMM();
                mDialTurning = dialPart(x - dcx, y - dcy, reach) != DialPart::Lens;
                return;
            }
            if (mDialTurning)
            {
                // The same way round as an Alt drag on the world.
                turnCamera(-dialTurn(x - mTurnX), dialTurn(y - mTurnY));
                mTurnX = x;
                mTurnY = y;
            }
            else setLens(mDialStart * std::pow(2.f, F32(x - mDialFrom) / 90.f));
        };
        hit.wheel = [this, onRing](S32 clicks)
        {
            if (onRing) tiltCamera(dialTilt(cameraTilt(), clicks < 0 ? 1 : -1));
            else stepLens(clicks < 0 ? 1 : -1);
        };
        mChromeHits.push_back(std::move(hit));
        // A tilted camera gets a key that lays it flat again.
        bool overLevel = false;
        if (std::fabs(tilt) > .5f)
        {
            const S32 lx = dcx + S32((r + 2.f) * .707f), ly = dcy + S32((r + 2.f) * .707f);
            const LLRect level(lx - 9, ly + 9, lx + 9, ly - 9);
            overLevel = hot(level);
            dot(F32(lx), F32(ly), 9.f, LLColor4(.04f, .045f, .06f, .95f));
            dot(F32(lx), F32(ly), 7.5f, overLevel ? warm : LLColor4(.16f, .17f, .24f, 1.f));
            untextured();
            gGL.color4fv((overLevel ? LLColor4(.04f, .045f, .06f, 1.f) : ink).mV);
            gGL.begin(LLRender::LINES);
            gGL.vertex2f(F32(lx - 4), F32(ly));
            gGL.vertex2f(F32(lx + 4), F32(ly));
            gGL.end();
            key(level, [this] { tiltCamera(0.f); });
        }
        // Above the ways to shoot, which stand on the camera.
        const S32 tipX = llclamp(dcx, 130, llmax(130, rect.getWidth() - 130)), tipY = (p.rail ? box(p.modeBar).mTop : deck.mTop) + 20;
        if (overLevel) tip("Level the camera \xC2\xB7 tilted " + std::to_string(S32(std::lround(tilt))) + "\xC2\xB0", tipX, tipY);
        else if (onRing) tip("Turn the camera: drag \xC2\xB7 scroll to tilt", tipX, tipY);
        else if (part == DialPart::Lens) tip("Lens: drag or scroll", tipX, tipY);
        mLive.push_back(box(p.shutter, p.bottom.x, p.bottom.y));
        mLive.push_back(box(p.gallery, p.bottom.x, p.bottom.y));
    }

    if (!mTool.empty()) drawTool();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Looks on a strip of film: live small pictures of where you are now.
void RPPhotoStudio::Controller::drawFilm(const LLRect& film, S32 mx, S32 my)
{
    auto& fx = AeloPhotoFX::state();
    glass(film, 22.f);
    {
        ChromeHit hit;
        hit.rect = film; hit.solid = true;
        hit.wheel = [this](S32 clicks) { mFilmTo += F32(clicks) * 90.f; };
        mChromeHits.push_back(std::move(hit));
    }
    const auto all = AeloPhotoFX::looks();
    const bool tall = film.getHeight() >= 120;
    // Sprocket holes on a tall strip; a little air above the pictures on the camera's own.
    const S32 hole = tall ? 14 : film.getHeight() >= 100 ? 6 : 0, name = 20, ph = film.getHeight() - hole * 2 - name - 12, pw = ph * 16 / 9, pitch = pw + 12;
    const S32 left = film.mLeft + 16, width = film.getWidth() - 32, total = S32(all.size()) * pitch - 12;
    if (mFilmTo < -9999.f) mFilmTo = mFilmShown = F32(llmax(0, fx.chosen * pitch + pw / 2 - width / 2)); // opens on the look you left on
    mFilmTo = llclamp(mFilmTo, 0.f, F32(llmax(0, total - width)));
    mFilmShown = AeloAppearance::tokens.reduceMotion ? mFilmTo : lerp(mFilmShown, mFilmTo, llclamp(LLFrameTimer::getFrameDeltaTimeF32() * 14.f, 0.f, 1.f));
    const S32 shift = S32(std::lround(mFilmShown));
    LLLocalClipRect clip(LLRect(film.mLeft + 10, film.mTop - 2, film.mRight - 10, film.mBottom + 2));
    if (tall)
    {
        untextured();
        for (S32 x = film.mLeft + 20 - shift % 20; x < film.mRight; x += 20)
            for (const S32 y : {film.mTop - 10, film.mBottom + 5}) gl_rect_2d(x, y + 5, x + 9, y, white(.2f), true);
    }
    for (size_t i = 0; i < all.size(); ++i)
    {
        const S32 x = left + S32(i) * pitch - shift;
        if (x > film.mRight || x + pw < film.mLeft) continue;
        const LLRect b(x, film.mTop - hole - 4, x + pw, film.mTop - hole - 4 - ph), full(x, b.mTop, x + pw, film.mBottom + hole);
        const bool on = fx.chosen == S32(i), over = full.pointInRect(mx, my) && film.pointInRect(mx, my);
        AeloPhotoFX::drawThumb(AeloPhotoFX::LookCell + S32(i), b, 8.f);
        if (on) { LLRect o(b); o.stretch(3); ring(o, 11.f, 2.f, paper); }
        else if (over) ring(b, 8.f, 2.f, white(.6f));
        label(fontSmall(on), all[i].name, b.getCenterX(), b.mBottom - 12, on || over ? ink : soft, LLFontGL::HCENTER, pw + 6);
        LLRect hitRect(full);
        hitRect.intersectWith(film);
        addHit(hitRect, [this, i] { AeloPhotoFX::choose(S32(i)); notify(AeloPhotoFX::state().now.name); });
        if (over && !on && mState.state() != State::Capturing) fx.peek = all[i];
    }
}

// Lamps on the picture: a handle for each one that is on.
void RPPhotoStudio::Controller::drawLamps(const LLRect& rect)
{
    auto& fx = AeloPhotoFX::state();
    auto* camera = LLViewerCamera::getInstance();
    for (S32 i = 0; i < 3; ++i)
    {
        const auto& lamp = fx.lamps[size_t(i)];
        LLVector3 at;
        LLCoordGL screen;
        if (!lamp.on || !AeloPhotoFX::lampPoint(i, at) || !camera->projectPosAgentToScreen(at, screen, true)) continue;
        const S32 x = llclamp(screen.mX, 24, rect.getWidth() - 24), y = llclamp(screen.mY, 24, rect.getHeight() - 24);
        const LLColor4 tone(std::sqrt(lamp.tone[0]), std::sqrt(lamp.tone[1]), std::sqrt(lamp.tone[2]), 1.f);
        glowDot(F32(x), F32(y), 46.f, tone % .55f);
        dot(F32(x), F32(y), 15.f, tone);
        ring(LLRect(x - 19, y + 19, x + 19, y - 19), 19.f, fx.lamp == i ? 3.f : 1.5f, white(fx.lamp == i ? 1.f : .7f));
        const std::string name = Looks::lampNames()[size_t(i)];
        const S32 tw = fontSmall(true)->getWidth(name) + 18;
        const LLRect tag(x - tw / 2, y - 24, x + tw / 2, y - 46);
        fill(tag, 11.f, LLColor4(0.f, 0.f, 0.f, .5f));
        label(fontSmall(true), name, tag.getCenterX(), tag.getCenterY(), ink);
        ChromeHit hit;
        hit.rect = LLRect(x - 24, y + 24, x + 24, y - 24);
        hit.click = [this, i, at] { AeloPhotoFX::state().lamp = i; mLampFrom = at; mLampX = -10000; };
        // Across the screen it moves with the hand; the wheel brings it closer or sends it away.
        hit.drag = [this, i](S32 px, S32 py)
        {
            auto* camera = LLViewerCamera::getInstance();
            if (mLampX < -9999) { mLampX = px; mLampY = py; return; }
            const F32 depth = llmax(.2f, (mLampFrom - camera->getOrigin()) * camera->getAtAxis());
            const F32 metres = 2.f * depth * std::tan(camera->getView() * .5f) / F32(llmax(1, gViewerWindow->getWorldViewRectScaled().getHeight()));
            AeloPhotoFX::setLampPoint(i, mLampFrom - camera->getLeftAxis() * (F32(px - mLampX) * metres) + camera->getUpAxis() * (F32(py - mLampY) * metres));
        };
        hit.wheel = [i](S32 clicks)
        {
            LLVector3 at;
            if (AeloPhotoFX::lampPoint(i, at)) AeloPhotoFX::setLampPoint(i, at - LLViewerCamera::getInstance()->getAtAxis() * (F32(clicks) * .12f));
        };
        mChromeHits.push_back(std::move(hit));
    }
}

// Under the classic pages' dock (it belongs to the Studio window, not this layer).
void RPPhotoStudio::Controller::drawDockGlass()
{
    if (!active() || mHost.mClean) return;
    if (auto* dock = mHost.findChild<LLView>("settings_dock"); dock && dock->getVisible()) glass(dock->getRect(), 22.f, sheetTint());
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Above every live control: the hovered key's name and the open pick list.
void RPPhotoStudio::Controller::drawChromeFront(const LLRect& rect)
{
    auto* ui = mUI.get();
    auto* view = mChromeFront.get();
    if (!active() || !ui || !view || mHost.mClean) return;
    if (!mTipText.empty() && !mDrag)
    {
        glass(mTip, 14.f, darkSheet);
        label(fontSmall(true), mTipText, mTip.getCenterX(), mTip.getCenterY(), ink);
    }
    drawFlyingPrint(rect);
    if (mReview) return;
    const auto& p = mLayout;
    S32 mx = -1, my = -1;
    LLUI::getInstance()->getMousePositionLocal(view, &mx, &my);
    if (auto* combo = mMenu == "aspect" ? ui->findChild<LLComboBox>("rp_aspect") : nullptr)
    {
        // The shapes, each drawn as itself.
        const auto items = combo->getAllData();
        const LLRect anchor = box(p.quicks[2], p.quickBar.x, p.quickBar.y);
        const S32 row = 36, listW = 206, listH = S32(items.size()) * row + 12;
        const S32 left = llclamp(anchor.getCenterX() - listW / 2, 8, llmax(8, rect.getWidth() - listW - 8));
        const LLRect list(left, anchor.mBottom - 10, left + listW, anchor.mBottom - 10 - listH);
        glass(list, 18.f, darkSheet);
        const std::string current = combo->getValue().asString();
        S32 y = list.mTop - 6;
        for (auto* item : items)
        {
            if (!item) continue;
            const LLRect b(list.mLeft + 6, y, list.mRight - 6, y - row);
            y -= row;
            const std::string value = item->getValue().asString();
            const bool on = value == current;
            if (on) fill(b, 12.f, paper);
            else if (b.pointInRect(mx, my)) fill(b, 12.f, white(.1f));
            const F64 ratio = RPPhotoCapturePolicy::ratio(value, F64(rect.getWidth()) / llmax(1, rect.getHeight()));
            const F32 w = ratio >= 1. ? 20.f : F32(20. * ratio), h = ratio >= 1. ? F32(20. / ratio) : 20.f;
            const S32 cx = b.mLeft + 22, cy = b.getCenterY();
            ring(LLRect(cx - S32(w * .5f), cy + S32(h * .5f), cx + S32(w * .5f), cy - S32(h * .5f)), 2.f, 1.5f, on ? onPaper : soft);
            const std::string text = item->getColumn(0) ? item->getColumn(0)->getValue().asString() : value;
            label(fontSmall(on), text, b.mLeft + 44, cy, on ? onPaper : ink, LLFontGL::LEFT, b.getWidth() - 52);
            addHit(b, [this, combo, value] { mMenu.clear(); combo->setValue(value); combo->onCommit(); }, true);
        }
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// The last few photos, newest on top.
void RPPhotoStudio::Controller::drawPrints(const LLRect& rect)
{
    const F32 w = F32(rect.getWidth()), h = F32(rect.getHeight());
    if (mShots.empty())
    {
        untextured();
        gGL.color4f(1.f, 1.f, 1.f, .4f);
        gGL.begin(LLRender::LINES);
        const auto dash = [](F32 x0, F32 y0, F32 x1, F32 y1)
        {
            const S32 n = llmax(1, S32((llabs(x1 - x0) + llabs(y1 - y0)) / 7.f));
            for (S32 i = 0; i < n; ++i) { const F32 a = F32(i) / F32(n), b = (F32(i) + .55f) / F32(n); gGL.vertex2f(lerp(x0, x1, a), lerp(y0, y1, a)); gGL.vertex2f(lerp(x0, x1, b), lerp(y0, y1, b)); }
        };
        dash(1.f, 1.f, w - 1.f, 1.f); dash(w - 1.f, 1.f, w - 1.f, h - 1.f); dash(w - 1.f, h - 1.f, 1.f, h - 1.f); dash(1.f, h - 1.f, 1.f, 1.f);
        gGL.end();
        label(fontSmall(), "No photos", rect.getCenterX(), rect.getCenterY() + 8, soft);
        label(fontSmall(), "yet", rect.getCenterX(), rect.getCenterY() - 8, soft);
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        return;
    }
    constexpr std::array<F32, 4> turns{-4.f, 3.5f, -2.f, 5.f};
    const S32 first = mFlyAt > 0. ? 1 : 0, last = llmin(S32(mShots.size()), 3 + first);
    for (S32 i = last - 1; i >= first; --i)
    {
        const auto& shot = mShots[size_t(i)];
        const F32 aspect = llmax(.05f, F32(shot.aspect));
        F32 pw = w * .80f, ph = pw / aspect;
        if (ph > h * .82f) { ph = h * .82f; pw = ph * aspect; }
        // Each print keeps its own tilt as newer ones land on it.
        const F32 turn = turns[(mShots.size() - size_t(i)) % turns.size()];
        print(shot.thumb.get(), LLRectf(shot.thumbUV.left, shot.thumbUV.top, shot.thumbUV.right, shot.thumbUV.bottom), w * .5f, h * .5f, pw, ph, turn * DEG_TO_RAD, 1.f);
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// A new photo lands in the middle like a print, then drops onto the pile.
void RPPhotoStudio::Controller::drawFlyingPrint(const LLRect& rect)
{
    if (mFlyAt <= 0. || mShots.empty() || mReview) return;
    const F64 since = LLFrameTimer::getElapsedSeconds() - mFlyAt;
    auto* image = mShots.front().view.get();
    if (since > 1.45 || !image || AeloAppearance::tokens.reduceMotion) { mFlyAt = 0.; return; }
    const auto& p = mLayout;
    const LLRect to = box(p.gallery, p.bottom.x, p.bottom.y);
    const F64 aspect = llmax(.05, mShots.front().aspect);
    F32 h = F32(rect.getHeight()) * .46f, w = h * F32(aspect);
    if (w > F32(rect.getWidth()) * .5f) { w = F32(rect.getWidth()) * .5f; h = w / F32(aspect); }
    const F32 in = eased(since, .28), out = since > .85 ? llclamp(F32((since - .85) / .55), 0.f, 1.f) : 0.f, go = out * out * (3.f - 2.f * out);
    const F32 size = lerp(.92f + .08f * in, F32(to.getWidth()) / llmax(w, 1.f), go), angle = (-2.f + 7.f * go) * DEG_TO_RAD;
    const F32 cx = lerp(F32(rect.getWidth()) * .5f, F32(to.getCenterX()), go), cy = lerp(F32(rect.getHeight()) * .54f - 30.f * (1.f - in), F32(to.getCenterY()), go);
    print(image, LLRectf(mShots.front().viewUV.left, mShots.front().viewUV.top, mShots.front().viewUV.right, mShots.front().viewUV.bottom), cx, cy, w * size, h * size, angle, in * (1.f - .4f * go));
}
// A white-edged print, turned a little.
void RPPhotoStudio::Controller::print(LLViewerTexture* image, const LLRectf& uv, F32 cx, F32 cy, F32 w, F32 h, F32 angle, F32 alpha)
{
    const F32 c = std::cos(angle), s = std::sin(angle), edgeW = llclamp(llmin(w, h) * .035f, 2.f, 10.f);
    const auto quad = [&](F32 hw, F32 hh, F32 dx, F32 dy, const LLColor4& color, bool textured)
    {
        gGL.color4fv(color.mV);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (const auto& [x, y] : {std::pair{-1.f, -1.f}, std::pair{1.f, -1.f}, std::pair{-1.f, 1.f}, std::pair{1.f, 1.f}})
        {
            if (textured) gGL.texCoord2f(x < 0.f ? uv.mLeft : uv.mRight, y < 0.f ? uv.mBottom : uv.mTop);
            gGL.vertex2f(cx + dx + x * hw * c - y * hh * s, cy + dy + x * hw * s + y * hh * c);
        }
        gGL.end();
    };
    untextured();
    quad(w * .5f + edgeW + 3.f, h * .5f + edgeW + 3.f, 0.f, -3.f, LLColor4(0.f, 0.f, 0.f, .28f * alpha), false);
    quad(w * .5f + edgeW, h * .5f + edgeW, 0.f, 0.f, LLColor4(.98f, .98f, .96f, alpha), false);
    if (image && gGL.getTexUnit(0)->bind(image)) quad(w * .5f, h * .5f, 0.f, 0.f, white(alpha), true);
    untextured();
}
