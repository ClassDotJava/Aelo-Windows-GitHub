/** Native guided onboarding. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexahelp.h"
#include "llaurexaonboarding.h"
#include "llaurexaguidepolicy.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lldir.h"
#include "llfile.h"
#include "llfloaterreg.h"
#include "llrender2dutils.h"
#include "llprogressview.h"
#include "llscrolllistctrl.h"
#include "llsdserialize.h"
#include "lltextbox.h"
#include "lltooltip.h"
#include "lluicolortable.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llvoavatarself.h"
#include "llweb.h"
#include <cmath>

void LLFloaterAurexaHelp::updateOnboarding(){AurexaOnboarding::update();}

bool LLFloaterAurexaHelp::postBuild()
{
    getChild<LLButton>("previous")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        mStep = AurexaGuide::advance(mStep, -1); refresh();
    });
    getChild<LLButton>("next")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (mWelcome)
        {
            gSavedSettings.setBOOL("AurexaTourPending", true);
            gSavedSettings.setBOOL("AurexaTourComplete", false);
            gSavedSettings.setS32("AurexaTourStep", 0);
            closeFloater();
        }
        else if (mStep == AurexaGuide::count - 1)
        {
            gSavedSettings.setBOOL("AurexaTourComplete", true);
            closeFloater();
        }
        else { mStep = AurexaGuide::advance(mStep, 1); refresh(); }
    });
    getChild<LLButton>("pause")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        gSavedSettings.setBOOL("AurexaTourPending", false); closeFloater();
    });
    getChild<LLButton>("skip_avatar")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (mWelcome)
        {
            gSavedSettings.setBOOL("AurexaTourPending", false);
            gSavedSettings.setBOOL("AurexaTourComplete", true); closeFloater();
        }
        else { mStep = AurexaGuide::count - 1; refresh(); }
    });
    getChild<LLButton>("open_tool")->setClickedCallback([this](LLUICtrl*, const LLSD&) { openTool(); });
    getChild<LLButton>("stores")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_stores");
    });
    getChild<LLComboBox>("section")->setCommitCallback([this](LLUICtrl* control, const LLSD&) {
        mStep = AurexaGuide::clampStep(control->getValue().asInteger()); refresh();
    });
    getChild<LLCheckBoxCtrl>("help_enabled")->setCommitCallback([](LLUICtrl*, const LLSD&) {
        LLToolTipMgr::instance().hideToolTips();
    });
    return true;
}
void LLFloaterAurexaHelp::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mWelcome = key["welcome"].asBoolean();
    mStep = AurexaGuide::clampStep(gSavedSettings.getS32("AurexaTourStep"));
    refresh();
}
void LLFloaterAurexaHelp::refresh()
{
    mAnimation.reset();
    mStep = AurexaGuide::clampStep(mStep);
    const auto& lesson = AurexaGuide::lessons[mStep];
    setTitle(mWelcome ? "Welcome to Aelo" : "Aelo Beginner Guide");
    getChild<LLTextBox>("lesson_title")->setText(std::string(mWelcome ? "Your Second Life starts here" : lesson.title));
    getChild<LLTextBox>("lesson_body")->setText(std::string(mWelcome ?
        "New here? Let us show you around. Start with camera and chat, then learn to find clothes, unpack purchases and save outfits.\n\nWant help building your avatar? There is an optional guide for heads, bodies, skins and alphas, plus places to shop.\n\nChoose Start after login. We will wait until your avatar loads. You can skip, pause or return through Help at any time." : lesson.body));
    getChild<LLTextBox>("progress")->setText(mWelcome ? "WELCOME / OPTIONAL TOUR" :
        "Step " + std::to_string(mStep + 1) + " / " + std::to_string(AurexaGuide::count));
    getChild<LLComboBox>("section")->setValue(mStep < 3 ? "0" : mStep < 8 ? "3" : "8");
    getChild<LLComboBox>("section")->setVisible(!mWelcome);
    getChild<LLButton>("open_tool")->setLabel(lesson.action);
    getChild<LLButton>("open_tool")->setVisible(!mWelcome);
    getChild<LLButton>("stores")->setVisible(!mWelcome);
    getChild<LLButton>("previous")->setVisible(!mWelcome);
    getChild<LLButton>("previous")->setEnabled(mStep > 0);
    getChild<LLButton>("skip_avatar")->setVisible(mWelcome || mStep == 8);
    getChild<LLButton>("skip_avatar")->setLabel(mWelcome ? "I know Second Life" : "I already have an avatar");
    getChild<LLButton>("next")->setLabel(mWelcome ? "Start after login" : mStep == 8 ? "Guide me" : mStep == AurexaGuide::count - 1 ? "Finish" : "Next");
    getChild<LLButton>("pause")->setLabel(mWelcome || mStep == 8 ? "Maybe later" : "Pause tour");
    if (!mWelcome) gSavedSettings.setS32("AurexaTourStep", mStep);
}
void LLFloaterAurexaHelp::openTool()
{
    if (LLStartUp::getStartupState() != STATE_STARTED) return;
    auto* tool = LLFloaterReg::showInstance(AurexaGuide::lessons[mStep].floater);
    if (!tool || !getParent() || !gViewerWindow) return;
    // Put the guide beside the requested window when space permits. Never move
    // the user's tools; keep the guide on-screen when the desktop is narrower.
    LLRect screen; tool->localRectToScreen(tool->getLocalRect(), &screen);
    LLRect local; getParent()->screenRectToLocal(screen, &local);
    const S32 width = getParent()->getRect().getWidth();
    const S32 height = getParent()->getRect().getHeight();
    S32 left = local.mRight + 16;
    if (left + getRect().getWidth() > width) left = local.mLeft - getRect().getWidth() - 16;
    setOrigin(llclamp(left, 0, llmax(0, width - getRect().getWidth())),
        llclamp(local.mTop - getRect().getHeight(), 0, llmax(0, height - getRect().getHeight())));
    setFocus(true);
    mAnimation.reset();
}
void LLFloaterAurexaHelp::draw()
{
    const bool ready = LLStartUp::getStartupState() == STATE_STARTED;
    getChild<LLButton>("open_tool")->setEnabled(ready);
    getChild<LLTextBox>("status")->setText(std::string(mWelcome ? "No changes to your avatar are made by the tour." : ready ?
        "Open the tool to try this step. Continue when you are ready." : "Log in to use the tools. You can read the guide now."));
    LLFloater::draw();
    const bool reduced = gSavedSettings.getBOOL("AurexaReducedMotion");
    const F32 time = mAnimation.getElapsedTimeF32();
    const F32 pulse = reduced || time > 4.f ? 1.f : .80f + .20f * std::sin(time * 3.f);
    LLColor4 color = LLUIColorTable::instance().getColor("AurexaAccent").get();
    color.mV[VALPHA] *= pulse;
    // Lightweight progress animation, no textures, blur buffers or timers.
    const F32 fraction = mWelcome ? 1.f : F32(mStep + 1) / F32(AurexaGuide::count);
    const F32 enter = reduced ? 1.f : llmin(1.f, time / .18f);
    gl_rect_2d(24, getRect().getHeight()-113, 24+ll_round(432.f*fraction*enter), getRect().getHeight()-116, color);
    if (!mWelcome && ready)
    {
        auto* tool = LLFloaterReg::findInstance(AurexaGuide::lessons[mStep].floater);
        if (tool && tool != this && tool->isInVisibleChain() && !tool->isMinimized())
        {
            // A short pointer connects the card to the real tool. It never
            // consumes input or draws over the tool's content.
            LLRect screen; tool->localRectToScreen(tool->getLocalRect(), &screen);
            LLRect local; screenRectToLocal(screen, &local);
            const S32 y = getRect().getHeight() - 152;
            if (local.mRight < 0 && local.mRight > -80)
                gl_line_2d(local.mRight + 4, y, 0, y, color);
            else if (local.mLeft > getRect().getWidth() && local.mLeft < getRect().getWidth() + 80)
                gl_line_2d(getRect().getWidth(), y, local.mLeft - 4, y, color);
        }
    }
}

bool LLFloaterAurexaStores::postBuild()
{
    getChild<LLComboBox>("category")->setCommitCallback([this](LLUICtrl*, const LLSD&) { filter(); });
    getChild<LLScrollListCtrl>("store_list")->setCommitOnSelectionChange(true);
    getChild<LLScrollListCtrl>("store_list")->setCommitCallback([this](LLUICtrl*, const LLSD&) { selection(); });
    getChild<LLButton>("visit")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        auto* list = getChild<LLScrollListCtrl>("store_list");
        if (!list->getFirstSelected()) return;
        const S32 index = list->getSelectedValue().asInteger();
        if (index < 0 || index >= mStores.size()) return;
        const auto url = mStores[index]["url"].asString();
        if (url.rfind("https://", 0) == 0) LLWeb::loadURLExternal(url);
    });
    getChild<LLButton>("resume")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        closeFloater(); LLFloaterReg::showInstance("aurexa_help");
    });
    return true;
}
void LLFloaterAurexaStores::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mStores = LLSD::emptyArray();
    // Local owner-editable directory. No remote executable content or checkout.
    for (auto location : {LL_PATH_APP_SETTINGS, LL_PATH_USER_SETTINGS})
    {
        llifstream file(gDirUtilp->getExpandedFilename(location,"aurexa_starter_stores.xml"));
        LLSD data;
        if (file.is_open() && LLSDSerialize::fromXML(data,file) > 0 && data.isArray() && data.size() <= 100)
        {
            LLSD valid = LLSD::emptyArray();
            for (const auto& row : llsd::inArray(data))
                if (row.isMap() && row["name"].isString() && row["category"].isString() &&
                    row["url"].asString().rfind("https://",0) == 0 && row["url"].asString().size() <= 2048 &&
                    row["name"].asString().size() <= 100 && row["details"].asString().size() <= 600)
                    valid.append(row);
            if (valid.size() > 0) mStores = valid;
        }
    }
    getChild<LLComboBox>("category")->setValue("All");
    filter();
}
void LLFloaterAurexaStores::filter()
{
    auto* list = getChild<LLScrollListCtrl>("store_list"); list->deleteAllItems();
    const auto category = getChild<LLComboBox>("category")->getValue().asString();
    for (S32 i=0; i<mStores.size(); ++i)
    {
        const auto& row = mStores[i];
        if (category != "All" && row["category"].asString() != category) continue;
        LLSD item; item["value"] = i;
        item["columns"][0]["value"] = row["category"].asString()+"  /  "+row["name"].asString();
        list->addElement(item);
    }
    list->selectFirstItem(); selection();
}
void LLFloaterAurexaStores::selection()
{
    auto* list = getChild<LLScrollListCtrl>("store_list");
    const S32 i = list->getSelectedValue().asInteger();
    const bool valid = list->getFirstSelected() && i >= 0 && i < mStores.size();
    getChild<LLButton>("visit")->setEnabled(valid);
    getChild<LLTextBox>("details")->setText(valid ? mStores[i]["details"].asString() : "No stores in this category. Try All.");
}
