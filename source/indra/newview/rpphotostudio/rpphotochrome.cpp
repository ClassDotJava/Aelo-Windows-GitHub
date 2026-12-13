/** Picture mode's 2026 camera chrome. LGPL-2.1-only.
 *
 * One drawn layer under the live Studio controls: floating smoked glass over
 * the viewfinder, line icons and a mode carousel. It owns no state of its own:
 * every key presses the classic control it stands for (the same button,
 * checkbox or list), so behaviour, restore and RLV checks stay exactly where
 * they were. Rects come from rpphotolayout.h. */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "rpphotolayout.h"
#include "llaelophotostudio.h"
#include "llviewercontrol.h"
#include "llaeloappearance.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llscrolllistcell.h"
#include "llscrolllistitem.h"
#include "llspinctrl.h"
#include "llfontgl.h"
#include "llpanel.h"
#include "llrender.h"
#include "lluicolortable.h"
#include "llui.h"
#include "llviewercontrol.h"
#include "llwindow.h"
#include "llrender2dutils.h"
#include <array>
#include <cmath>
#include <functional>
#include <tuple>

namespace
{
namespace Draw = AurexaProfileDraw;
using RPPhotoStudio::Rect;

const LLColor4 glassTint(.05f, .055f, .07f, .58f);
// Pickers and name tips: the camera's own dark glass.
const LLColor4 darkSheet(.05f, .055f, .07f, .9f);
const LLColor4 edge(1.f, 1.f, 1.f, .12f);
const LLColor4 ink(.96f, .97f, 1.f, 1.f);
const LLColor4 soft(.80f, .82f, .88f, 1.f);

LLColor4 accentColor() { return LLUIColorTable::instance().getColor("AurexaAccent"); }
// Sheets that hold the classic controls (drawer, gallery, status) follow the
// theme, so its own text colours stay readable on them.
LLColor4 sheetTint() { LLColor4 c = LLUIColorTable::instance().getColor("FloaterDefaultBackgroundColor"); c.mV[VALPHA] = .93f; return c; }
LLColor4 sheetInk() { return LLUIColorTable::instance().getColor("AurexaText"); }

LLRect box(const Rect& r, S32 dx = 0, S32 dy = 0) { return LLRect(dx + r.x, dy + r.y + r.h, dx + r.x + r.w, dy + r.y); }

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

// Frosted where the theme samples the scene, smoked everywhere else.
void glass(const LLRect& b, F32 radius, const LLColor4& tint = glassTint)
{
    if (b.getWidth() < 4 || b.getHeight() < 4) return;
    const auto& tokens = AeloAppearance::tokens;
    const bool frosted = AeloAppearance::sampleScene && !tokens.reduceTransparency &&
        AeloAppearance::sampleScene(b, radius, 22.f, 1.1f, 0.f, 1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLColor4 fill = tint;
    if (frosted) fill.mV[VALPHA] *= .7f;
    if (tokens.reduceTransparency) fill.mV[VALPHA] = llmax(fill.mV[VALPHA], .92f);
    Draw::rounded(b, radius, fill, fill);
    ring(b, radius, 1.f, edge);
}

void disc(const LLRect& b, const LLColor4& color) { gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE); Draw::ellipse(b, color); }

const LLFontGL* fontSmall(bool bold = false) { return bold ? LLFontGL::getFontSansSerifSmallBold() : LLFontGL::getFontSansSerifSmall(); }
const LLFontGL* fontBody(bool bold = false) { return bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerif(); }

void label(const LLFontGL* f, const std::string& text, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::HCENTER, S32 maxWidth = S32_MAX)
{
    f->renderUTF8(text, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

// Line icons on a 24-unit board, y down (AeloRPDraw path syntax).
constexpr std::array<const char*, RPPhotoStudio::kTools> toolIcons{
    "path:c12,4.5,2|12,7 12,14|12,9 7,12|12,9 17,11|12,14 8,21|12,14 16,21",                                  // pose
    "today",                                                                                                   // windlight
    "path:c9,9,3.5|9,2.5 9,4|3,9 4.5,9|4.8,4.8 5.8,5.8|13.2,4.8 12.2,5.8|7,20 18,20 20.5,17.5 19.5,14.5 16.5,13.5 15,11 11.5,10.5 9.5,12.5 8.5,14.5 6,15 4.5,17.5 7,20", // light & weather
    "settings",                                                                                                // graphics
    "path:c9,10,5|c15,10,5|c12,15,5",                                                                          // looks
    "path:4,4 20,4 20,20 4,20 4,4|9.3,4 9.3,20|14.7,4 14.7,20|4,9.3 20,9.3|4,14.7 20,14.7",                   // frame
    "path:c12,12,8.5|c12,12,3|12,3.5 14.6,9.4|20.5,12 14.6,14.6|12,20.5 9.4,14.6|3.5,12 9.4,9.4",             // lens
    "path:c6,18,2|c18,6,2|8,18 15,18 15,12 9,12 9,6 16,6",                                                     // scenes
    "path:c9,8,3|3,20 3,17 5,14.5 9,13.5 13,14.5 15,17 15,20|c17,8.5,2.5|17,13.5 19.5,14.5 21,17 21,20",       // shared shoot
    "path:c12,9,3.5|6,21 6,18.5 8.5,15 12,14 15.5,15 18,18.5 18,21|3,3 6.5,3|3,3 3,6.5|21,3 17.5,3|21,3 21,6.5", // subjects
};
constexpr std::array<const char*, RPPhotoStudio::kTools> toolNames{
    "Pose", "Windlight", "Light & weather", "Graphics", "Looks", "Frame", "Lens & focus", "Scenes", "Shared shoot", "Subjects"};
constexpr std::array<const char*, RPPhotoStudio::kTools> toolButtons{
    "rp_pose", "rp_windlight", "rp_more_light", "rp_graphics", "rp_looks", "rp_frame", "rp_camera", "rp_scenes", "rp_shared", "rp_export"};
constexpr std::array<const char*, RPPhotoStudio::kTools> toolPages{
    "library", "windlight", "lighting", "graphics", "effects", "composition", "camera", "scenes", "", "output"};
constexpr std::array<const char*, 5> modeNames{"Photo", "Portrait", "Transparent", "Selfie", "Pro"};
constexpr std::array<F32, 4> lensMM{18.f, 35.f, 70.f, 140.f};
constexpr std::array<const char*, 4> lensIds{"rp_lens_05", "rp_lens_1", "rp_lens_2", "rp_lens_4"};
constexpr std::array<const char*, 4> lensShort{".5", "1", "2", "4"};
constexpr std::array<const char*, 4> lensLong{".5\xC3\x97", "1\xC3\x97", "2\xC3\x97", "4\xC3\x97"};

std::string aspectLabel(const std::string& v)
{
    if (v == "square") return "1:1";
    if (v == "portrait") return "4:5";
    if (v == "tall") return "3:4";
    if (v == "landscape") return "3:2";
    if (v == "wide") return "16:9";
    return "Full";
}
std::string qualityLabel(const std::string& v)
{
    if (v == "hd") return "HD";
    if (v == "2k") return "2K";
    if (v == "4k") return "4K";
    if (v == "8k") return "8K";
    if (v == "custom") return "Custom";
    return "Screen";
}

// The drawn layer itself. Not mouse-opaque: only its keys take clicks; the
// rest of the screen stays the viewfinder.
class Chrome final : public LLPanel
{
public:
    Chrome() : LLPanel(LLPanel::Params()) { setMouseOpaque(false); }
    std::function<void(const LLRect&)> paint;
    std::function<bool(S32, S32)> press, over;
    void draw() override { if (paint) paint(getLocalRect()); }
    bool handleMouseDown(S32 x, S32 y, MASK) override { return press && press(x, y); }
    bool handleHover(S32 x, S32 y, MASK) override
    {
        if (!over || !over(x, y)) return false;
        LLUI::getInstance()->getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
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
    chrome->over = [this](S32 x, S32 y)
    {
        for (const auto& hit : mChromeHits) if (hit.rect.pointInRect(x, y)) return true;
        return false;
    };
    return chrome;
}

bool RPPhotoStudio::Controller::coversPoint(S32 x, S32 y) const
{
    if (!active() || mHost.mClean) return false;
    if (mReview) return true;
    for (const auto& hit : mChromeHits) if (hit.rect.pointInRect(x, y)) return true;
    const auto& p = mLayout;
    const auto inside = [x, y](const Rect& r) { return x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h; };
    if (inside(p.quick) || inside(p.bottom) || inside(p.header) || inside(p.status)) return true;
    const LLView* sheets[] = {mUI.get() ? mUI.get()->findChild<LLView>("rp_phone_drawer") : nullptr, mHost.findChild<LLView>("settings_dock")};
    for (const auto* sheet : sheets) if (sheet && sheet->getVisible() && sheet->getRect().pointInRect(x, y)) return true;
    return false;
}

bool RPPhotoStudio::Controller::chromeMouse(S32 x, S32 y)
{
    if (!active()) return false;
    // Later keys are drawn on top, so they win.
    for (auto it = mChromeHits.rbegin(); it != mChromeHits.rend(); ++it)
        if (it->rect.pointInRect(x, y))
        {
            const auto click = it->click;
            const bool menu = it->menu;
            if (!menu) mMenu.clear();
            click();
            return true;
        }
    mMenu.clear();
    return false;
}

void RPPhotoStudio::Controller::drawChrome(const LLRect& rect)
{
    mChromeHits.clear();
    mTipText.clear();
    auto* ui = mUI.get();
    auto* view = mChrome.get();
    if (!active() || !ui || !view || mHost.mClean) return;
    const auto& p = mLayout;
    const LLColor4 accent = accentColor();
    S32 mx = -1, my = -1;
    LLUI::getInstance()->getMousePositionLocal(view, &mx, &my);
    const auto hot = [&](const LLRect& b) { return b.pointInRect(mx, my); };
    const auto key = [&](const LLRect& b, std::function<void()> click, bool menu = false) { mChromeHits.push_back({b, std::move(click), menu}); };
    const auto press = [ui](const char* name) { if (auto* b = ui->findChild<LLButton>(name)) b->onCommit(); };

    // Gallery: a dim lightbox behind the sheet, and its actions as pills.
    if (mReview)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl_rect_2d(rect, LLColor4(0.f, 0.f, 0.f, .62f), true);
        const LLRect sheet = box(p.review);
        glass(sheet, 24.f, sheetTint());
        const LLRect well = box(p.reviewSurface, p.review.x, p.review.y);
        Draw::rounded(well, 16.f, LLColor4(0.f, 0.f, 0.f, .35f), LLColor4(0.f, 0.f, 0.f, .35f));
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
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            Draw::rounded(b, 20.f, face, face);
            const std::string text = button->getCurrentLabel().getString();
            const LLColor4 color = (primary ? LLColor4(.06f, .07f, .1f, 1.f) : sheetInk()) % (enabled ? 1.f : .5f);
            const S32 tw = fontBody(true)->getWidth(text), iconW = 18, total = iconW + 8 + tw;
            const S32 left = b.getCenterX() - llmin(total, b.getWidth() - 16) / 2;
            AeloRPDraw::icon(icons[i], LLRect(left, b.getCenterY() + 9, left + iconW, b.getCenterY() - 9), color, 1.9f);
            label(fontBody(true), text, left + iconW + 8, b.getCenterY(), color, LLFontGL::LEFT, b.getWidth() - iconW - 32);
            if (enabled) key(b, [button] { button->onCommit(); });
        }
    }

    // Top strip: exit, title capsule, Keep view and Classic.
    {
        const LLRect exit = box(p.exit, p.header.x, p.header.y);
        glass(exit, 22.f);
        if (hot(exit)) disc(exit, LLColor4(1.f, 1.f, 1.f, .1f));
        AeloRPDraw::icon("close", LLRect(exit.getCenterX() - 9, exit.getCenterY() + 9, exit.getCenterX() + 9, exit.getCenterY() - 9), ink, 2.f);
        key(exit, [this] { command("exit"); });

        const LLRect space = box(p.brand, p.header.x, p.header.y);
        std::vector<std::string> chips{mMode};
        if (auto* aspect = ui->findChild<LLComboBox>("rp_aspect"))
        {
            std::string size = aspectLabel(aspect->getValue().asString());
            size += " \xC2\xB7 " + qualityLabel(gSavedSettings.getString("RPPhotoStudioQuality"));
            chips.push_back(size);
        }
        if (auto* lens = mHost.findChild<LLSpinCtrl>("lens_mm"))
        {
            std::string optics = std::to_string(S32(std::lround(lens->getValue().asReal()))) + " mm";
            if (gSavedSettings.getBOOL("RenderDepthOfField")) optics += " \xC2\xB7 f/" + llformat("%.1f", gSavedSettings.getF32("CameraFNumber"));
            chips.push_back(optics);
        }
        if (gSavedSettings.getBOOL("RenderDepthOfField"))
        {
            const S32 heads = AeloPhoto::headsInFocus();
            chips.push_back(heads > 1 ? std::to_string(heads) + " heads in focus" : AeloPhoto::faceLocked() ? "Head locked" : AeloPhoto::headHeld() ? "Head focus" : AeloPhoto::autoFocusing() ? "Auto focus" : "Manual focus");
        }
        const std::string title = "Photo Studio";
        S32 width = 16 + fontBody(true)->getWidth(title) + 16;
        std::vector<S32> chipW;
        for (const auto& chip : chips)
        {
            const S32 cw = fontSmall()->getWidth(chip) + 16;
            if (width + cw + 6 > space.getWidth()) break;
            chipW.push_back(cw);
            width += cw + 6;
        }
        width = llmin(width, space.getWidth());
        const LLRect capsule(space.mLeft, space.mTop, space.mLeft + width, space.mBottom);
        glass(capsule, 22.f);
        label(fontBody(true), title, capsule.mLeft + 16, capsule.getCenterY(), ink, LLFontGL::LEFT, capsule.getWidth() - 24);
        S32 x = capsule.mLeft + 16 + fontBody(true)->getWidth(title) + 10;
        for (size_t i = 0; i < chipW.size(); ++i)
        {
            const LLRect chip(x, capsule.getCenterY() + 11, x + chipW[i], capsule.getCenterY() - 11);
            const LLColor4 face = i == 0 ? accent % .32f : LLColor4(1.f, 1.f, 1.f, .1f);
            Draw::rounded(chip, 11.f, face, face);
            label(fontSmall(i == 0), chips[i], chip.getCenterX(), chip.getCenterY(), i == 0 ? ink : soft);
            x += chipW[i] + 6;
        }

        const LLRect actions = box(p.actionsCapsule, p.header.x, p.header.y);
        glass(actions, 22.f);
        for (const auto& [part, text, action] : {std::tuple{p.keep, std::string(p.narrow ? "Keep" : "Keep view"), "keep-view"},
                                                 std::tuple{p.classic, std::string("Classic"), "classic"}})
        {
            const LLRect b = box(part, p.header.x, p.header.y);
            if (hot(b)) Draw::rounded(b, 16.f, LLColor4(1.f, 1.f, 1.f, .12f), LLColor4(1.f, 1.f, 1.f, .12f));
            label(fontSmall(true), text, b.getCenterX(), b.getCenterY(), ink, LLFontGL::HCENTER, b.getWidth() - 8);
            key(b, [this, action = std::string(action)] { command(action); });
        }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gl_rect_2d(actions.getCenterX(), actions.getCenterY() + 10, actions.getCenterX() + 1, actions.getCenterY() - 10,
            LLColor4(1.f, 1.f, 1.f, .16f), true);
    }

    // Glass behind the live drawer, tool pages and status message.
    const auto sheetBehind = [&](LLView* panel)
    {
        if (!panel || !panel->getVisible()) return false;
        glass(panel->getRect(), 22.f, sheetTint());
        return true;
    };
    if (sheetBehind(ui->findChild<LLView>("rp_phone_drawer")))
    {
        const LLRect close = box(p.drawerClose, p.drawer.x, p.drawer.y);
        if (hot(close)) disc(close, sheetInk() % .12f);
        AeloRPDraw::icon("close", LLRect(close.getCenterX() - 8, close.getCenterY() + 8, close.getCenterX() + 8, close.getCenterY() - 8), sheetInk(), 2.f);
        key(close, [this] { command("close"); });
    }
    // The tool pages' dock sits outside this layer; its glass is drawn under it
    // (drawDockGlass), and only its close key here.
    if (auto* dock = mHost.findChild<LLView>("settings_dock"); dock && dock->getVisible())
    {
        const LLRect close = box(p.drawerClose, p.drawer.x, p.drawer.y);
        if (hot(close)) disc(close, sheetInk() % .12f);
        AeloRPDraw::icon("close", LLRect(close.getCenterX() - 8, close.getCenterY() + 8, close.getCenterX() + 8, close.getCenterY() - 8), sheetInk(), 2.f);
        key(close, [this] { command("close"); });
    }
    if (auto* status = mStatusPill.get(); status && status->getVisible())
    {
        glass(status->getRect(), F32(status->getRect().getHeight()) * .5f, sheetTint());
    }
    if (mReview) return;

    // Tool keys.
    {
        const LLRect rail = box(p.quick);
        glass(rail, 26.f);
        for (S32 i = 0; i < kTools; ++i)
        {
            const LLRect b = box(p.actions[size_t(i)], p.quick.x, p.quick.y);
            const bool on = !mPage.empty() && mPage == toolPages[size_t(i)], over = hot(b);
            if (on) disc(b, accent % .38f);
            else if (over) disc(b, LLColor4(1.f, 1.f, 1.f, .12f));
            AeloRPDraw::icon(toolIcons[size_t(i)], LLRect(b.getCenterX() - 11, b.getCenterY() + 11, b.getCenterX() + 11, b.getCenterY() - 11), ink, 1.8f);
            const std::string page = toolPages[size_t(i)];
            key(b, [this, i, page, press]
            {
                if (!page.empty() && mPage == page) command("close");
                else press(toolButtons[size_t(i)]);
            });
            if (over)
            {
                // The key's name, beside the rail (or under the strip).
                const std::string name = toolNames[size_t(i)];
                const S32 tw = fontSmall(true)->getWidth(name) + 22;
                mTip = p.rail ? LLRect(rail.mLeft - 10 - tw, b.getCenterY() + 14, rail.mLeft - 10, b.getCenterY() - 14)
                              : LLRect(b.getCenterX() - tw / 2, rail.mBottom - 8, b.getCenterX() + tw / 2, rail.mBottom - 36);
                mTipText = name; // painted by the front layer, above any open sheet
            }
        }
    }

    // Capture deck.
    const S32 bx = p.bottom.x, by = p.bottom.y;
    glass(box(p.dock, bx, by), 32.f);
    // Head focus: keeps the head in focus (or nearest the centre); press again to add the next person.
    {
        const LLRect b = box(p.focus, bx, by);
        const bool on = AeloPhoto::faceLocked(), over = hot(b);
        const S32 heads = AeloPhoto::headsInFocus();
        const std::string name = heads > 1 ? std::to_string(heads) + " heads" : on ? "Head locked" : "Focus on head";
        if (p.focusLabelled)
        {
            glass(b, 20.f);
            if (on) Draw::rounded(b, 20.f, accent % .34f, accent % .34f);
            else if (over) Draw::rounded(b, 20.f, LLColor4(1.f, 1.f, 1.f, .1f), LLColor4(1.f, 1.f, 1.f, .1f));
        }
        else disc(b, on ? accent % .42f : LLColor4(1.f, 1.f, 1.f, over ? .18f : .1f));
        const S32 r = p.focusLabelled ? 9 : b.getWidth() / 2 - 8;
        const S32 cx = p.focusLabelled ? b.mLeft + 21 : b.getCenterX();
        if (p.focusLabelled) label(fontSmall(true), name, cx + r + 8, b.getCenterY(), ink, LLFontGL::LEFT, b.mRight - 10 - (cx + r + 8));
        AeloRPDraw::icon("path:3,8 3,3 8,3|16,3 21,3 21,8|21,16 21,21 16,21|8,21 3,21 3,16|c12,10.5,3.5|6.5,19.5 8.5,16.5 12,15.5 15.5,16.5 17.5,19.5",
            LLRect(cx - r, b.getCenterY() + r, cx + r, b.getCenterY() - r), ink, 1.8f);
        key(b, [this] { const auto message = AeloPhoto::focusFace(); if (!message.empty()) notify(message); });
        if (over && !p.focusLabelled)
        {
            mTip = LLRect(b.getCenterX() - 70, b.mTop + 38, b.getCenterX() + 70, b.mTop + 10);
            mTipText = name;
        }
    }
    // Quick settings: timer, frame, size and grid.
    {
        auto* timer = ui->findChild<LLComboBox>("rp_timer");
        auto* aspect = ui->findChild<LLComboBox>("rp_aspect");
        auto* quality = ui->findChild<LLComboBox>("rp_quality");
        auto* guides = ui->findChild<LLCheckBoxCtrl>("rp_guides");
        const S32 seconds = timer ? timer->getValue().asInteger() : 0;
        const bool grid = guides && guides->getValue().asBoolean();
        struct Tile { Rect r; const char* icon; std::string text; bool on; std::function<void()> click; };
        const std::array<Tile, 4> tiles{{
            {p.timer, "path:c12,13,8|12,13 12,9|10,2.5 14,2.5", seconds ? std::to_string(seconds) + "s" : std::string("Off"), seconds > 0,
                [timer, seconds] { if (!timer) return; timer->setValue(seconds == 0 ? "3" : seconds == 3 ? "10" : "0"); timer->onCommit(); }},
            {p.aspect, "path:6,2 6,18 22,18|2,6 18,6 18,22", aspect ? aspectLabel(aspect->getValue().asString()) : std::string(), mMenu == "aspect",
                [this] { mMenu = mMenu == "aspect" ? std::string() : std::string("aspect"); }},
            {p.quality, "path:3,5 21,5 21,19 3,19 3,5|3,16 8,11 12,15 15,12 21,18|c16,9,1.5", qualityLabel(gSavedSettings.getString("RPPhotoStudioQuality")), mMenu == "quality",
                [this] { mMenu = mMenu == "quality" ? std::string() : std::string("quality"); }},
            {p.guides, toolIcons[5], std::string("Grid"), grid,
                [guides, grid] { if (!guides) return; guides->setValue(!grid); guides->onCommit(); }},
        }};
        for (const auto& tile : tiles)
        {
            const LLRect b = box(tile.r, bx, by);
            const bool over = hot(b);
            if (p.narrow) glass(b, 18.f);
            if (tile.on) Draw::rounded(b, 16.f, accent % .34f, accent % .34f);
            else if (over) Draw::rounded(b, 16.f, LLColor4(1.f, 1.f, 1.f, .1f), LLColor4(1.f, 1.f, 1.f, .1f));
            if (b.getHeight() >= 48)
            {
                AeloRPDraw::icon(tile.icon, LLRect(b.getCenterX() - 10, b.getCenterY() + 18, b.getCenterX() + 10, b.getCenterY() - 2), ink, 1.8f);
                label(fontSmall(), tile.text, b.getCenterX(), b.getCenterY() - 14, soft, LLFontGL::HCENTER, b.getWidth() - 4);
            }
            else
            {
                const S32 tw = fontSmall()->getWidth(tile.text), total = 18 + 6 + tw, left = b.getCenterX() - llmin(total, b.getWidth() - 8) / 2;
                AeloRPDraw::icon(tile.icon, LLRect(left, b.getCenterY() + 9, left + 18, b.getCenterY() - 9), ink, 1.8f);
                label(fontSmall(), tile.text, left + 24, b.getCenterY(), soft, LLFontGL::LEFT, b.getWidth() - 36);
            }
            key(b, tile.click, true);
        }
    }

    // Mode carousel.
    for (size_t i = 0; i < modeNames.size(); ++i)
    {
        const LLRect b = box(p.modes[i], bx, by);
        const bool on = mMode == modeNames[i], over = hot(b);
        std::string name = modeNames[i];
        if (p.narrow && name == "Transparent") name = "PNG alpha";
        LLStringUtil::toUpper(name);
        const LLColor4 color = on ? accent : over ? ink : LLColor4(1.f, 1.f, 1.f, .78f);
        // A soft backing keeps the words readable over any scene.
        if (on || over)
        {
            const S32 tw = fontSmall(true)->getWidth(name) + 20;
            const LLRect pill(b.getCenterX() - tw / 2, b.getCenterY() + 12, b.getCenterX() + tw / 2, b.getCenterY() - 12);
            const LLColor4 face(0.f, 0.f, 0.f, on ? .42f : .3f);
            Draw::rounded(pill, 12.f, face, face);
        }
        label(fontSmall(true), name, b.getCenterX(), b.getCenterY() + 1, color, LLFontGL::HCENTER, b.getWidth() - 4);
        key(b, [press, i] { press((std::string("rp_mode_") + modeNames[i]).c_str()); });
    }

    // Lens chips.
    {
        glass(box(p.lensRow, bx, by), 20.f);
        size_t chosen = 1;
        if (auto* lens = mHost.findChild<LLSpinCtrl>("lens_mm"))
        {
            const F32 mm = F32(lens->getValue().asReal());
            F32 best = 1e9f;
            for (size_t i = 0; i < lensMM.size(); ++i)
                if (const F32 d = std::fabs(std::log(llmax(mm, 1.f) / lensMM[i])); d < best) { best = d; chosen = i; }
        }
        for (size_t i = 0; i < lensIds.size(); ++i)
        {
            LLRect b = box(p.lenses[i], bx, by);
            const bool on = i == chosen, over = hot(b);
            if (!on) b.stretch(-4);
            disc(b, on ? LLColor4(0.f, 0.f, 0.f, .5f) : LLColor4(1.f, 1.f, 1.f, over ? .2f : .1f));
            label(fontSmall(on), on ? lensLong[i] : lensShort[i], b.getCenterX(), b.getCenterY(), on ? accent : ink);
            key(box(p.lenses[i], bx, by), [press, i] { press(lensIds[i]); });
        }
    }

    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Under the tool pages' dock (it belongs to the Studio window, not this layer).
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
    if (!mTipText.empty())
    {
        glass(mTip, 14.f, darkSheet);
        label(fontSmall(true), mTipText, mTip.getCenterX(), mTip.getCenterY(), ink);
    }
    if (mReview) return;
    const auto& p = mLayout;
    const LLColor4 accent = accentColor();
    const S32 bx = p.bottom.x, by = p.bottom.y;
    S32 mx = -1, my = -1;
    LLUI::getInstance()->getMousePositionLocal(view, &mx, &my);
    const auto hot = [&](const LLRect& b) { return b.pointInRect(mx, my); };
    const auto key = [&](const LLRect& b, std::function<void()> click, bool menu = false) { mChromeHits.push_back({b, std::move(click), menu}); };
    // Frame and size lists open above their keys.
    if (mMenu == "aspect" || mMenu == "quality")
    {
        auto* combo = ui->findChild<LLComboBox>(mMenu == "aspect" ? "rp_aspect" : "rp_quality");
        const LLRect anchor = box(mMenu == "aspect" ? p.aspect : p.quality, bx, by);
        if (combo)
        {
            const auto items = combo->getAllData();
            const S32 row = 32, listW = 188, listH = S32(items.size()) * row + 12;
            S32 left = llclamp(anchor.getCenterX() - listW / 2, 8, rect.getWidth() - listW - 8);
            const LLRect list(left, anchor.mTop + 10 + listH, left + listW, anchor.mTop + 10);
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
                if (on) Draw::rounded(b, 12.f, accent % .3f, accent % .3f);
                else if (hot(b)) Draw::rounded(b, 12.f, LLColor4(1.f, 1.f, 1.f, .1f), LLColor4(1.f, 1.f, 1.f, .1f));
                const std::string text = item->getColumn(0) ? item->getColumn(0)->getValue().asString() : value;
                label(fontSmall(on), text, b.mLeft + 12, b.getCenterY(), on ? ink : soft, LLFontGL::LEFT, b.getWidth() - 20);
                key(b, [this, combo, value] { mMenu.clear(); combo->setValue(value); combo->onCommit(); }, true);
            }
        }
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
