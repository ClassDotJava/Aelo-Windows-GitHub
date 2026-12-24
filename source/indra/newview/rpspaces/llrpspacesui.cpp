/** Native entries; shortcuts defer to native owners and gestures. LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpspaces.h"
#include "llrpspacesoverview.h"
#include "llrptopbar.h"
#include "llaeloappearance.h"
#include "llaurexaglass.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llagentcamera.h"
#include "llaelophotostudio.h"
#include "llbutton.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llmodaldialog.h"
#include "llviewermenu.h"
#include "llmenugl.h"
#include <array>

namespace RPSpaces
{
namespace
{
class Switcher final : public LLFloater
{
  public:
    explicit Switcher(const LLSD &key) : LLFloater(key)
    {
        setFocusStealsFrontmost(false);
    }
    bool postBuild() override
    {
        getChild<LLButton>("overview")->setClickedCallback([](LLUICtrl *, const LLSD &) { toggle(); });
        for (std::size_t n = 0; n < ids.size(); ++n)
            getChild<LLButton>("space" + std::to_string(n))
                ->setClickedCallback([this, n](LLUICtrl *, const LLSD &) {
                    if (!ids[n].empty())
                        select(ids[n]);
                });
        return true;
    }
    void draw() override
    {
        if (LLFrameTimer::getElapsedSeconds() >= next)
        {
            next = LLFrameTimer::getElapsedSeconds() + .25;
            auto *d = document();
            if (d)
            {
                std::size_t selected = 0;
                for (std::size_t n = 0; n < d->spaces.size(); ++n)
                    if (d->spaces[n].id == d->selected)
                        selected = n;
                const auto first = selected > 1 ? selected - 1 : 0;
                for (std::size_t n = 0; n < ids.size(); ++n)
                {
                    auto *button = getChild<LLButton>("space" + std::to_string(n));
                    const auto index = first + n;
                    button->setVisible(index < d->spaces.size());
                    if (index < d->spaces.size())
                    {
                        const auto &s = d->spaces[index];
                        ids[n] = s.id;
                        if (button->getLabelSelected() != s.name)
                            button->setLabel(s.name);
                        button->setToolTip(s.name + " · " + s.icon + " · Mode: " + s.mode +
                                           " · Theme: " + s.theme);
                        button->setToggleState(s.id == d->selected);
                    }
                    else
                        ids[n].clear();
                }
            }
        }
        if (AeloNativePremium::isSignature(AurexaGlass::premiumStyle()))
            AeloRPDraw::card(getLocalRect(), false, 10.f); // the theme's own sheet
        else
            AeloAppearance::surface(getLocalRect(), AeloAppearance::Material::Popover, 1.f, false, 10.f);
        LLView::draw();
    }

  private:
    std::array<std::string, 4> ids;
    F64 next = 0.;
};
} // namespace
void registerUI()
{
    LLFloaterReg::add("aelo_spaces", "floater_aelo_spaces.xml", &LLFloaterReg::build<Overview>);
    LLFloaterReg::add("aelo_spaces_card", "floater_aelo_spaces_card.xml", &LLFloaterReg::build<Card>);
    LLFloaterReg::add("aelo_spaces_switcher", "floater_aelo_spaces_switcher.xml",
                      &LLFloaterReg::build<Switcher>);
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("RPSpaces.Toggle",
                                                             [](LLUICtrl *, const LLSD &) { toggle(); });
}
void updateUI()
{
    static LLHandle<LLFloater> handle;
    static LLCachedControl<bool> show(gSavedSettings, "RPSpacesSwitcher", true);
    const bool visible = enabled() && show() && gViewerWindow && gViewerWindow->getUIVisibility() &&
                         !gAgentCamera.cameraMouselook() && !AeloPhoto::cameraMode() &&
                         LLModalDialog::activeCount() == 0 && !overviewActive();
    auto *ui = handle.get();
    if (!enabled())
    {
        if (ui)
            LLFloaterReg::destroyInstance("aelo_spaces_switcher");
        return;
    }
    if (!visible)
    {
        if (ui)
            ui->setVisible(false);
        return;
    }
    if (!ui)
    {
        ui = LLFloaterReg::getInstance("aelo_spaces_switcher");
        if (ui)
            handle = ui->getHandle();
    }
    if (!ui || !gFloaterView)
        return;
    const auto area = gFloaterView->getLocalRect();
    const S32 width = llmin(644, area.getWidth() - 48), bottom = RPTopBar::actionHeight() + 8;
    ui->setShape(LLRect((area.getWidth() - width) / 2, bottom + 40, (area.getWidth() + width) / 2, bottom));
    ui->setVisible(true);
}
bool keyDown(KEY key, MASK mask, bool repeated)
{
    if (repeated || !available() || gFocusMgr.focusLocked())
        return false;
    auto *focus = dynamic_cast<LLUICtrl *>(gFocusMgr.getKeyboardFocus());
    if (focus && focus->acceptsTextInput() && (mask & MASK_ALT))
        return false;
    if (gMenuBarView && gMenuBarView->hasAccelerator(key, mask))
        return false;
    static LLCachedControl<U32> overviewKey(gSavedSettings, "RPSpacesOverviewKey", 32),
        overviewMask(gSavedSettings, "RPSpacesOverviewMask", 5);
    if (key == KEY(overviewKey()) && mask == MASK(overviewMask()))
    {
        toggle();
        return true;
    }
    if (!enabled())
        return false;
    if (key == KEY_ESCAPE && mask == MASK_NONE)
    {
        cancelSwitch();
        return false;
    }
    static LLCachedControl<U32> switchMask(gSavedSettings, "RPSpacesSwitchMask", 3),
        firstKey(gSavedSettings, "RPSpacesFirstKey", 49);
    if (mask == MASK(switchMask()) && key >= firstKey() && U32(key) < firstKey() + 9)
    {
        auto *d = document();
        const auto index = std::size_t(U32(key) - firstKey());
        if (d && index < d->spaces.size())
            return select(d->spaces[index].id);
    }
    return false;
}
} // namespace RPSpaces
