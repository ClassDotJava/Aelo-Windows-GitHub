/** Aelo Decoration grid panel from the redesign. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelodecorgrid.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaurexaprofiledraw.h"
#include "llaurexatools.h"
#include "llagent.h"
#include "llbutton.h"
#include "llframetimer.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llselectmgr.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"
#include "llviewermenu.h"
#include <array>
#include <cmath>
#include <tuple>

namespace
{
constexpr F32 spacings[] = {.05f, .1f, .25f, .5f, 1.f};
const char* const spacingTitles[] = {"5 cm", "10 cm", "25 cm", "50 cm", "1 m"};

std::string metres(F64 value)
{
    char text[32];
    snprintf(text, sizeof(text), "%.2f m", value);
    return text;
}
}

bool LLFloaterAeloDecorGrid::postBuild()
{
    setBackgroundVisible(false);
    getChild<LLButton>("sw_snap")->setClickedCallback([](LLUICtrl*, const LLSD&)
    { gSavedSettings.setBOOL("AurexaDecoratorSnap", !gSavedSettings.getBOOL("AurexaDecoratorSnap")); });
    getChild<LLButton>("d_draw")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        AurexaTools::beginGridDraw();
        mNote = "Drag from one floor corner to the other. Right-click or Esc cancels.";
        mNoteUntil = LLFrameTimer::getElapsedSeconds() + 12.;
    });
    getChild<LLButton>("d_remove")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaTools::clearGrid(); });
    const auto height = [](F64 step)
    {
        LLVector3d lo, hi;
        if (AurexaTools::gridBox(lo, hi)) AurexaTools::setGridHeight(hi.mdV[VZ] - lo.mdV[VZ] + step);
    };
    getChild<LLButton>("h_down")->setClickedCallback([height](LLUICtrl*, const LLSD&) { height(-.25); });
    getChild<LLButton>("h_up")->setClickedCallback([height](LLUICtrl*, const LLSD&) { height(.25); });
    for (S32 i = 0; i < 5; ++i)
        getChild<LLButton>("sp_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&)
        { gSavedSettings.setF32("AurexaDecoratorSpacing", spacings[i]); });
    getChild<LLButton>("v_above")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaTools::setGridTopView(true); });
    getChild<LLButton>("v_normal")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaTools::setGridTopView(false); });
    getChild<LLButton>("sw_roof")->setClickedCallback([](LLUICtrl*, const LLSD&)
    { gSavedSettings.setBOOL("AeloDecorRoofOff", !gSavedSettings.getBOOL("AeloDecorRoofOff")); });
    getChild<LLButton>("sw_parcel")->setClickedCallback([](LLUICtrl*, const LLSD&)
    { gSavedSettings.setBOOL("AurexaParcelIsolation", !gSavedSettings.getBOOL("AurexaParcelIsolation")); });
    getChild<LLButton>("d_return")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        if (LLSelectMgr::getInstance()->getSelection()->isEmpty())
        {
            mNote = "Select objects in the world first.";
            mNoteUntil = LLFrameTimer::getElapsedSeconds() + 5.;
            return;
        }
        handle_object_return();
    });
    return true;
}

void LLFloaterAeloDecorGrid::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    // Dock on the left, under the top bar, the first time.
    if (gFloaterView && getRect().mLeft == 0 && getRect().mBottom == 0)
    {
        const auto view = gFloaterView->getRect();
        setOrigin(24, view.getHeight() - 80 - getRect().getHeight());
    }
}

void LLFloaterAeloDecorGrid::drawMeasurements()
{
    // The box's width and depth, beside its edges in the world.
    LLVector3d lo, hi;
    if (!AurexaTools::gridBox(lo, hi) || !LLViewerCamera::instanceExists()) return;
    const auto c = AeloRPDraw::colors();
    const LLRect screen = calcScreenRect();
    const auto label = [&](const LLVector3d& at, const std::string& text)
    {
        LLCoordGL point;
        if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(gAgent.getPosAgentFromGlobal(at), point, false)) return;
        const S32 x = point.mX - screen.mLeft, y = point.mY - screen.mBottom;
        const S32 w = AeloRPDraw::textWidth(text, true) + 18;
        const LLRect pill(x - w / 2, y + 11, x + w / 2, y - 11);
        AurexaProfileDraw::rounded(pill, 11.f, c.accent % .6f, c.surface % .9f);
        AeloRPDraw::text(text, x, y, c.text, true, w, 1);
    };
    const F64 floor = lo.mdV[VZ];
    label(LLVector3d((lo.mdV[VX] + hi.mdV[VX]) * .5, lo.mdV[VY], floor), metres(hi.mdV[VX] - lo.mdV[VX]));
    label(LLVector3d(hi.mdV[VX], (lo.mdV[VY] + hi.mdV[VY]) * .5, floor), metres(hi.mdV[VY] - lo.mdV[VY]));
}

void LLFloaterAeloDecorGrid::draw()
{
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"))
    {
        const LLRect box(W - 40, H - 12, W - 12, H - 40);
        if (close->getRect() != box) close->setShape(box);
    }
    LLVector3d lo, hi;
    const bool box = AurexaTools::gridBox(lo, hi);
    const bool drawing = AurexaTools::gridDrawing();
    getChild<LLButton>("d_remove")->setEnabled(box);
    getChild<LLButton>("h_down")->setEnabled(box);
    getChild<LLButton>("h_up")->setEnabled(box);
    getChild<LLButton>("v_above")->setEnabled(box);

    drawMeasurements();
    {
        LLColor4 face = c.surface, rim = c.rim;
        face.mV[VALPHA] = .97f;
        rim.mV[VALPHA] = 1.f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
        LLRect inner = getLocalRect();
        inner.stretch(-1);
        AurexaProfileDraw::rounded(inner, 13.f, face, face);
    }
    LLFloater::draw();

    const auto toggle = [&](const char* name, bool on)
    {
        const auto& b = getChild<LLButton>(name)->getRect();
        const LLColor4 fill = on ? c.accent : c.track;
        AurexaProfileDraw::rounded(b, 12.f, fill, fill);
        const S32 knob = on ? b.mRight - 12 : b.mLeft + 12;
        AurexaProfileDraw::ellipse(LLRect(knob - 8, b.getCenterY() + 8, knob + 8, b.getCenterY() - 8), LLColor4::white);
    };
    const auto heading = [&](const std::string& text, S32 top) { AeloRPDraw::text(text, 16, H - top, c.muted, true, 280); };

    // Header
    AeloRPDraw::icon("path:4,4 20,4 20,20 4,20 4,4|4,10 20,10|4,16 20,16|10,4 10,20|16,4 16,20", LLRect(16, H - 16, 36, H - 36), c.text);
    AeloRPDraw::text("Decoration grid", 44, H - 26, c.text, true, 170, 0, false);
    toggle("sw_snap", gSavedSettings.getBOOL("AurexaDecoratorSnap"));
    gl_rect_2d(0, H - 52, W, H - 53, c.text % .08f);

    heading("YOUR BOX", 70);
    auto* draw = getChild<LLButton>("d_draw");
    AeloRPDraw::primary(this, draw, drawing ? "Drawing\xE2\x80\xA6" : box ? "Redraw box" : "Draw box");
    AeloRPDraw::outlined(this, getChild<LLButton>("d_remove"), "Remove");
    const std::string size = box ? metres(hi.mdV[VX] - lo.mdV[VX]) + " \xC3\x97 " + metres(hi.mdV[VY] - lo.mdV[VY]) + " floor" :
        drawing ? std::string("Drag corner to corner on the floor") : std::string("No box yet \xC2\xB7 draw one over your floor");
    AeloRPDraw::text(size, 16, H - 136, c.muted, false, W - 32);

    heading("HEIGHT", 166);
    AeloRPDraw::outlined(this, getChild<LLButton>("h_down"), "\xE2\x88\x92");
    AeloRPDraw::outlined(this, getChild<LLButton>("h_up"), "+");
    const auto& down = getChild<LLButton>("h_down")->getRect();
    AeloRPDraw::text(box ? metres(hi.mdV[VZ] - lo.mdV[VZ]) : std::string("\xE2\x80\x94"), W / 2, down.getCenterY(), c.text, true, 120, 1, false);

    heading("SNAP EVERY", 236);
    const F32 spacing = gSavedSettings.getF32("AurexaDecoratorSpacing");
    for (S32 i = 0; i < 5; ++i)
    {
        auto* chip = getChild<LLButton>("sp_" + std::to_string(i));
        const bool on = std::abs(spacing - spacings[i]) < .001f;
        AeloRPDraw::wash(this, chip, on, 8.f);
        AeloRPDraw::text(spacingTitles[i], chip->getRect().getCenterX(), chip->getRect().getCenterY(), on ? c.text : c.muted, on,
            chip->getRect().getWidth() - 4, 1);
    }

    heading("VIEW", 306);
    const bool above = AurexaTools::gridTopView();
    AeloRPDraw::wash(this, getChild<LLButton>("v_above"), above, 9.f);
    AeloRPDraw::wash(this, getChild<LLButton>("v_normal"), !above, 9.f);
    const std::array<std::tuple<const char*, const char*, bool>, 2> views{{{"v_above", "From above", above},
        {"v_normal", "Normal view", !above}}};
    for (const auto& [name, title, on] : views)
    {
        const auto& b = getChild<LLButton>(name)->getRect();
        AeloRPDraw::text(title, b.getCenterX(), b.getCenterY(), on ? c.text : c.muted, on, b.getWidth() - 8, 1);
    }
    toggle("sw_roof", gSavedSettings.getBOOL("AeloDecorRoofOff"));
    AeloRPDraw::text("Hide the roof over the box", 16, getChild<LLButton>("sw_roof")->getRect().getCenterY(), c.text, false, 230);
    toggle("sw_parcel", gSavedSettings.getBOOL("AurexaParcelIsolation"));
    AeloRPDraw::text("Only show this parcel", 16, getChild<LLButton>("sw_parcel")->getRect().getCenterY(), c.text, false, 230);

    gl_rect_2d(16, H - 440, W - 16, H - 441, c.text % .08f);
    const std::string hint = now < mNoteUntil ? mNote :
        std::string("Move things with the normal arrows; they land on the grid. Hold Shift to place freely.");
    AeloRPDraw::text(hint.substr(0, hint.size() > 46 ? hint.rfind(' ', 46) : hint.size()), 16, H - 458, c.muted, false, W - 32);
    if (hint.size() > 46) AeloRPDraw::text(hint.substr(hint.rfind(' ', 46) + 1), 16, H - 476, c.muted, false, W - 32);
    AeloRPDraw::outlined(this, getChild<LLButton>("d_return"), "Return selected objects\xE2\x80\xA6");

    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
}
