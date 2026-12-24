/** Native Flow controls and measured status, with no off-state UI instance. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpflow.h"
#include "llrpflowbenchmark.h"
#include "rpspaces/llrpspaces.h"
#include "llaeloappearance.h"
#include "llaurexaglass.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llagent.h"
#include "llagentcamera.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "lllineeditor.h"
#include "llmodaldialog.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llrptopbar.h"
#include "llviewermenu.h"
#include "llmenugl.h"

namespace RPFlow
{
namespace
{
class Graph final : public LLPanel
{
  public:
    void draw() override
    {
        const auto box = getLocalRect();
        const auto &t = AeloAppearance::tokens;
        AeloAppearance::shape(box, 4.f, t.surface % .96f);
        const auto *samples = measurements();
        if (!samples || samples->count == 0)
            return;
        const auto count = std::min(samples->count, std::size_t(120));
        const float width = F32(box.getWidth()) / F32(count);
        for (std::size_t n = 0; n < count; ++n)
        {
            const auto &s = samples->at(samples->count - count + n);
            const S32 x = ll_round(F32(n) * width),
                      height = ll_round(llclamp(F32(s.wallMs) / 100.f, 0.f, 1.f) * box.getHeight());
            AeloAppearance::shape(LLRect(x, height, x + llmax(1, ll_round(width) - 1), 0), 0.f,
                                  t.accent % .8f);
        }
    }
};
LLPanelInjector<Graph> graphInjector("aelo_flow_graph");
class Controls final : public LLFloater
{
  public:
    explicit Controls(const LLSD &key) : LLFloater(key) {}
    void onOpen(const LLSD &) override
    {
        if (gFloaterView)
        {
            auto box = getRect();
            box.mTop =
                box.mBottom +
                llmin(box.getHeight(), llmax(getMinHeight(), gFloaterView->getLocalRect().getHeight() - 48));
            setShape(box);
            gFloaterView->adjustToFitScreen(this, false);
        }
    }
    bool postBuild() override
    {
        for (unsigned n = 0; n < 3; ++n)
            getChild<LLButton>(n == 0   ? "off"
                               : n == 1 ? "balanced"
                                        : "smooth")
                ->setClickedCallback([n](LLUICtrl *, const LLSD &) { setPreset(n); });
        getChild<LLButton>("learn")->setClickedCallback([](LLUICtrl *, const LLSD &) { calibrate(); });
        getChild<LLButton>("reset")->setClickedCallback([](LLUICtrl *, const LLSD &) { resetCalibration(); });
        getChild<LLButton>("trace")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            if (tracing())
                stopTrace();
            else
                startTrace();
        });
        getChild<LLButton>("close")->setClickedCallback([this](LLUICtrl *, const LLSD &) { closeFloater(); });
        getChild<LLButton>("path_record")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            Benchmark::record();
        });
        getChild<LLButton>("path_stop")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            Benchmark::stop();
        });
        getChild<LLButton>("path_save")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            Benchmark::save();
        });
        getChild<LLButton>("path_play")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            Benchmark::play();
        });
        getChild<LLButton>("path_work")->setClickedCallback([](LLUICtrl *, const LLSD &) {
            Benchmark::play(true);
        });
        getChild<LLButton>("spaces_demo")->setClickedCallback([this](LLUICtrl *, const LLSD &) {
            if (RPSpaces::enabled())
                RPSpaces::runDemo();
            else
                RPSpaces::toggle();
            closeFloater();
        });
        return true;
    }
    void draw() override
    {
        if (LLFrameTimer::getElapsedSeconds() >= next)
        {
            next = LLFrameTimer::getElapsedSeconds() + .25;
            getChild<LLTextBox>("status")->setText(status() + "\n" + details());
            getChild<LLTextBox>("path_status")->setText(Benchmark::status());
            getChild<LLButton>("trace")->setLabel(tracing() ? std::string("Stop and save CSV…")
                                                            : std::string("Record local trace"));
            const auto chosen =
                gSavedSettings.getBOOL("RPFlowEnabled") ? gSavedSettings.getU32("RPFlowPreset") : 0;
            for (unsigned n = 0; n < 3; ++n)
                getChild<LLButton>(n == 0   ? "off"
                                   : n == 1 ? "balanced"
                                            : "smooth")
                    ->setToggleState(n == chosen);
        }
        LLFloater::draw();
    }

  private:
    F64 next = 0.;
};
class Status final : public LLFloater
{
  public:
    explicit Status(const LLSD &key) : LLFloater(key)
    {
        setFocusStealsFrontmost(false);
    }
    bool postBuild() override
    {
        getChild<LLButton>("status")->setClickedCallback(
            [](LLUICtrl *, const LLSD &) { LLFloaterReg::showInstance("aelo_flow"); });
        return true;
    }
    void draw() override
    {
        OwnedScope cost;
        if (LLFrameTimer::getElapsedSeconds() >= next)
        {
            next = LLFrameTimer::getElapsedSeconds() + .5;
            getChild<LLButton>("status")->setLabel(status());
            getChild<LLButton>("status")->setToolTip(details());
        }
        if (AeloNativePremium::isSignature(AurexaGlass::premiumStyle()))
            AeloRPDraw::card(getLocalRect(), false, 10.f); // the theme's own sheet
        else
            AeloAppearance::surface(getLocalRect(), AeloAppearance::Material::Popover, 1.f, false, 10.f);
        LLView::draw();
    }

  private:
    F64 next = 0.;
};
} // namespace
void registerUI()
{
    LLFloaterReg::add("aelo_flow", "floater_aelo_flow.xml", &LLFloaterReg::build<Controls>);
    LLFloaterReg::add("aelo_flow_status", "floater_aelo_flow_status.xml", &LLFloaterReg::build<Status>);
}
void updateUI()
{
    static LLHandle<LLFloater> handle;
    auto *ui = handle.get();
    if (!enabled())
    {
        if (ui)
            LLFloaterReg::destroyInstance("aelo_flow_status");
        return;
    }
    static LLCachedControl<bool> show(gSavedSettings, "RPFlowStatus", true);
    const bool visible = show() && gViewerWindow && gViewerWindow->getUIVisibility() && !capturing() &&
                         !gAgentCamera.cameraMouselook() && !gAgent.isDoNotDisturb() &&
                         LLModalDialog::activeCount() == 0 && !RPSpaces::overviewActive();
    if (!visible)
    {
        if (ui)
            ui->setVisible(false);
        return;
    }
    if (!ui)
    {
        ui = LLFloaterReg::getInstance("aelo_flow_status");
        if (ui)
            handle = ui->getHandle();
    }
    if (!ui || !gFloaterView)
        return;
    const auto area = gFloaterView->getLocalRect();
    const S32 bottom = RPTopBar::actionHeight() + 56;
    ui->setShape(LLRect(area.getWidth() / 2 - 115, bottom + 30, area.getWidth() / 2 + 115, bottom));
    ui->setVisible(true);
}
bool keyDown(KEY key, MASK mask, bool repeated)
{
    if (repeated || !enabled() || capturing() || gAgentCamera.cameraMouselook() ||
        LLModalDialog::activeCount() || gFocusMgr.getMouseCapture())
        return false;
    static LLCachedControl<U32> hotkey(gSavedSettings, "RPFlowDebugKey", 167),
        modifiers(gSavedSettings, "RPFlowDebugMask", 5);
    if (gMenuBarView && gMenuBarView->hasAccelerator(key, mask))
        return false;
    if (key != KEY(hotkey()) || mask != MASK(modifiers()))
        return false;
    LLFloaterReg::toggleInstance("aelo_flow");
    return true;
}
} // namespace RPFlow
