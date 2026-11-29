/** Reversible local UI state. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llrpmodemanager.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaurexarlv.h"
#include "llaeloflycam.h"
#include "llfocusmgr.h"
#include "llmodaldialog.h"
#include "llrptopbar.h"
#include "lltoolmgr.h"
#include "llviewercamera.h"
#include "llviewerregion.h"

void RPModeManager::Snapshot::capture()
{
    captureUI();
    mCameraView = gAgentCamera.capturePhotoView();
    mWasFlycam = AeloFlycam::active();
    if(mWasFlycam)mFlycam=AeloFlycam::capture();
    mOrbitProfile = RPTopBar::toolProfile();
    mToolset = LLToolMgr::instance().getCurrentToolset();
    mTool = LLToolMgr::instance().getCurrentTool();
}

void RPModeManager::Snapshot::captureUI()
{
    clear();
    mAccount = gAgent.getID();
    mSession = gAgent.getSessionID();
    if (gAgent.getRegion()) mRegion = gAgent.getRegion()->getRegionID();
    if (auto* focus = dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus())) mFocus = focus->getHandle();
    if (gFloaterView)
        for (auto* view : *gFloaterView->getChildList())
            if (auto* window = dynamic_cast<LLFloater*>(view); window && !dynamic_cast<LLModalDialog*>(window))
            {
                const auto& name=window->getInstanceName();
                if(name.compare(0,11,"aelo_spaces")==0||name.compare(0,9,"aelo_flow")==0)continue;
                mWindows.push_back({window->getHandle(), window->aeloLayoutRect(), window->getVisible()&&!window->aeloWorkspaceHidden(), window->isMinimized(), window->isDocked()});
            }
}

bool RPModeManager::Snapshot::sameSession() const
{
    return mAccount.notNull() && mAccount == gAgent.getID() && mSession == gAgent.getSessionID();
}

void RPModeManager::Snapshot::replaceWindow(const LLHandle<LLFloater>& before, LLFloater& after)
{
    for(auto& window:mWindows)if(window.handle==before)window.handle=after.getHandle();
}

void RPModeManager::Snapshot::restore(bool camera)
{
    if (!sameSession()) { clear(); return; }
    RPTopBar::selectToolProfile(mOrbitProfile);
    applyWindows(mWindows);
    if (mToolset && !gFocusMgr.getMouseCapture())
    {
        LLToolMgr::instance().setCurrentToolset(mToolset);
        if (mTool) mToolset->selectTool(mTool);
    }
    const bool sameRegion = gAgent.getRegion() && gAgent.getRegion()->getRegionID() == mRegion;
    // Camera restrictions are checked again, not remembered from entry.
    if (camera && sameRegion && !gAgentCamera.cameraMouselook() && !AurexaRLV::active())
    {
        if(!mWasFlycam||!AeloFlycam::restore(mFlycam))gAgentCamera.restorePhotoView(mCameraView);
    }
    restoreFocus();
    clear();
}

void RPModeManager::Snapshot::applyWindows(const std::vector<Window>& windows, bool animate)
{
    // Modes and Spaces use the same back-to-front engine. Never close or
    // recreate an editor; hidden drafts and native undo stay with their owner.
    for (auto it = windows.rbegin(); it != windows.rend(); ++it)
        if (auto* window = it->handle.get())
        {
            const LLRect from=window->aeloSampledScreenRect();
            const bool wasVisible=window->getVisible()&&!window->aeloWorkspaceHidden();
            const bool changed=window->aeloLayoutRect()!=it->rect||window->isMinimized()!=it->minimized||window->isDocked()!=it->docked;
            if(window->isDockable()&&window->isDocked()!=it->docked)window->setDocked(it->docked,false);
            if(it->minimized){
                if(!window->isMinimized()){window->setShape(it->rect);window->setMinimized(true);}
                window->aeloSetLayoutRect(it->rect);
            }else{
                if(window->isMinimized())window->setMinimized(false);
                window->setShape(it->rect);
                if(gFloaterView)gFloaterView->adjustToFitScreen(window,false);
            }
            if(animate&&!it->visible&&window->getVisible())window->aeloHideToLauncher();else window->setVisible(it->visible);
            if (it->visible && window->getParent()) window->getParent()->sendChildToFront(window);
            if (animate && it->visible && !it->minimized && (!wasVisible||changed)) window->aeloAnimateFrom(from);
        }
}

void RPModeManager::Snapshot::restoreUI(bool release, bool animate)
{
    if(!sameSession()){clear();return;}
    applyWindows(mWindows,animate);
    restoreFocus();
    if(release)clear();
}

void RPModeManager::Snapshot::restoreFocus()
{
    if (LLModalDialog::activeCount() == 0)
        if (auto* focus = dynamic_cast<LLUICtrl*>(mFocus.get()); focus && focus->isInVisibleChain() && focus->isInEnabledChain())
            focus->setFocus(true);
}

void RPModeManager::Snapshot::clear()
{
    std::vector<Window>{}.swap(mWindows); mFocus.markDead();
    mAccount.setNull(); mSession.setNull(); mRegion.setNull();
    mToolset = nullptr; mTool = nullptr; mOrbitProfile.clear();
    mFlycam=LLSD();mWasFlycam=false;
}
