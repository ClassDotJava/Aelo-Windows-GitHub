/** Nonmodal, skippable first-run setup. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexaonboarding.h"
#include "llaelotour.h"
#include "llaurexatheme.h"
#include "llaurexarp.h"
#include "llaurexashopaccount.h"
#include "llaurexastickers.h"
#include "llaurexathemepalette.h"
#include "llagent.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfloaterreg.h"
#include "llscrolllistctrl.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llstartup.h"
#include "llvoavatarself.h"
#include "llprogressview.h"
#include "llrender2dutils.h"
namespace {LLUUID offered;}
void AurexaOnboarding::open(bool replay){LLSD key;key["replay"]=replay;LLFloaterReg::showInstance("aurexa_onboarding",key);}
void AurexaOnboarding::update(){
 // The beginner tour goes first on a new account (and starts from Help); the welcome waits for it.
 if(LLStartUp::getStartupState()==STATE_STARTED&&!gAgentID.isNull()&&isAgentAvatarValid()&&gViewerWindow&&
    !(gViewerWindow->getProgressView()&&gViewerWindow->getProgressView()->getVisible())&&(AeloTour::firstRun()||AeloTour::active()))return;
 if(LLStartUp::getStartupState()!=STATE_STARTED||gAgentID.isNull()||!isAgentAvatarValid()||!gViewerWindow||!gSavedSettings.getBOOL("AurexaOnboardingEnabled"))return;
 if(offered==gAgentID)return;
 if(gViewerWindow->getProgressView()&&gViewerWindow->getProgressView()->getVisible())return;
 offered=gAgentID;
 if(!gSavedPerAccountSettings.getLLSD("AurexaOnboardingProgress")["seen"].asBoolean())open();
}
void LLFloaterAurexaOnboarding::save(){
 if(mOwner!=gAgentID||mOwner.isNull())return;mState.normalize();LLSD value;value["version"]=1;value["seen"]=true;value["step"]=mState.step;value["completed"]=S32(mState.completed);value["skipped"]=S32(mState.skipped);value["finished"]=mFinished;gSavedPerAccountSettings.setLLSD("AurexaOnboardingProgress",value);
}
bool LLFloaterAurexaOnboarding::postBuild(){
 getChild<LLButton>("next")->setClickedCallback([this](LLUICtrl*,const LLSD&){advance(false);});
 getChild<LLButton>("skip")->setClickedCallback([this](LLUICtrl*,const LLSD&){advance(true);});
 getChild<LLButton>("previous")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState.step=llmax(0,mState.step-1);save();refresh();});
 getChild<LLButton>("later")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});
 getChild<LLButton>("open_tool")->setClickedCallback([this](LLUICtrl*,const LLSD&){tool();});
 getChild<LLButton>("apply_theme")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  const auto choice=getChild<LLComboBox>("theme")->getValue().asString();
  if(auto* theme=LLFloaterReg::getTypedInstance<LLFloaterAurexaTheme>("aurexa_theme"))theme->selectTheme(choice);
 });
 getChild<LLCheckBoxCtrl>("rp_enabled")->setCommitCallback([](LLUICtrl* control,const LLSD&){AurexaRP::setEnabled(control->getValue().asBoolean());});
 auto* list=getChild<LLScrollListCtrl>("checklist");list->setCommitOnSelectionChange(true);
 list->setCommitCallback([this,list](LLUICtrl*,const LLSD&){
  if(!list->getFirstSelected())return;
  const S32 step=llclamp(list->getSelectedValue().asInteger(),0,AurexaOnboardingPolicy::count-1);
  if(step==mState.step)return;
  mState.step=step;save();refresh();
 });
 return true;
}
void LLFloaterAurexaOnboarding::onOpen(const LLSD& key){
 LLFloater::onOpen(key);mOwner=gAgentID;const auto value=gSavedPerAccountSettings.getLLSD("AurexaOnboardingProgress");mState={};
 if(value["version"].asInteger()==1){mState.step=value["step"].asInteger();mState.completed=U32(value["completed"].asInteger());mState.skipped=U32(value["skipped"].asInteger());}
 if(key["replay"].asBoolean())mState.step=0;
 mFinished=false;mState.normalize();save();refresh();
 if(getParent()){const auto area=getParent()->getLocalRect();reshape(llmin(580,area.getWidth()),llmin(700,area.getHeight()));setOrigin(llmax(0,(area.getWidth()-getRect().getWidth())/2),llmax(0,(area.getHeight()-getRect().getHeight())/2));}
}
void LLFloaterAurexaOnboarding::onClose(bool quitting){save();LLFloater::onClose(quitting);}
void LLFloaterAurexaOnboarding::advance(bool skip){const bool last=mState.step==AurexaOnboardingPolicy::count-1;mState.mark(skip);if(last)mFinished=true;save();if(last)closeFloater();else refresh();}
void LLFloaterAurexaOnboarding::refresh(){
 mState.normalize();const auto& step=AurexaOnboardingPolicy::steps[mState.step];
 getChild<LLTextBox>("heading")->setText(std::string(step.title));getChild<LLTextBox>("body")->setText(std::string(step.body));
 getChild<LLTextBox>("progress")->setText("Step "+std::to_string(mState.step+1)+" / "+std::to_string(AurexaOnboardingPolicy::count)+" · "+std::to_string(mState.done())+" completed");
 getChild<LLButton>("open_tool")->setLabel(step.action);getChild<LLButton>("previous")->setEnabled(mState.step>0);getChild<LLButton>("next")->setLabel(mState.step==AurexaOnboardingPolicy::count-1?"Finish setup":"Done · continue");
 for(const auto* name:{"theme","apply_theme"})getChild<LLView>(name)->setVisible(mState.step==1);
 getChild<LLCheckBoxCtrl>("rp_enabled")->setVisible(mState.step==3);getChild<LLCheckBoxCtrl>("rp_enabled")->setValue(AurexaRP::enabled());
 mLinked=AurexaShopAccount::linked();getChild<LLTextBox>("context")->setText(std::string(mState.step==2?(mLinked?"Connected. Your collection is ready.":"You can skip linking and return later."):""));
 auto* list=getChild<LLScrollListCtrl>("checklist");
 // Restoring a programmatic selection must not invoke the user navigation
 // callback: it refreshes this list and would recurse until stack exhaustion.
 list->setCommitOnSelectionChange(false);list->deleteAllItems();
 for(int i=0;i<AurexaOnboardingPolicy::count;++i){LLSD row;row["value"]=i;row["columns"][0]["column"]="status";row["columns"][0]["value"]=(mState.completed&(1u<<i))?"Done":(mState.skipped&(1u<<i))?"Skipped":"Try later";row["columns"][1]["column"]="step";row["columns"][1]["value"]=AurexaOnboardingPolicy::steps[i].title;list->addElement(row);}
 list->selectByValue(mState.step);
 list->setCommitOnSelectionChange(true);
}
void LLFloaterAurexaOnboarding::tool(){
 if(LLStartUp::getStartupState()!=STATE_STARTED)return;
 if(mState.step==2){AurexaShopAccount::connect();return;}
 if(mState.step==6){AurexaStickers::open();return;}
 auto* window=LLFloaterReg::showInstance(AurexaOnboardingPolicy::steps[mState.step].tool);
 if(window&&getParent()){const auto area=getParent()->getLocalRect();LLRect rect;window->localRectToOtherView(window->getLocalRect(),&rect,getParent());const S32 left=rect.mRight+12;if(left+getRect().getWidth()<=area.getWidth())setOrigin(left,llclamp(rect.mTop-getRect().getHeight(),0,llmax(0,area.getHeight()-getRect().getHeight())));}
}
void LLFloaterAurexaOnboarding::draw(){
 if(mOwner!=gAgentID){setVisible(false);return;}
 const bool ready=LLStartUp::getStartupState()==STATE_STARTED&&!mOwner.isNull();
 for(const auto* name:{"next","skip","open_tool","apply_theme","theme","rp_enabled","checklist"})getChild<LLView>(name)->setEnabled(ready);
 getChild<LLButton>("previous")->setEnabled(ready&&mState.step>0);
 if(!ready)getChild<LLTextBox>("progress")->setText(std::string("Log in to start setup. You can close this window and return later."));
 if(mLinked!=AurexaShopAccount::linked())refresh();
 LLFloater::draw();const auto& p=AurexaThemePalette::current();
 const S32 width=getRect().getWidth()-40;gl_rect_2d(20,getRect().getHeight()-76,20+ll_round(F32(width)*F32(mState.step+1)/F32(AurexaOnboardingPolicy::count)),getRect().getHeight()-79,p.accent);
}
