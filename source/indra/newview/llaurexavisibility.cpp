#include "llviewerprecompiledheaders.h"
#include "llaurexavisibility.h"
#include "llaelophotostudio.h"
#include "llagent.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llvoavatar.h"
#include "llviewerobjectlist.h"
#include "llselectmgr.h"
#include "llframetimer.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llcheckboxctrl.h"
#include "llbutton.h"
#include "llfontgl.h"
#include "llrender2dutils.h"
namespace {
bool enabled=false,attachments=true;AurexaVisibilityPolicy::Mask mask{};LLUUID account;F64 nextSelection=0;std::set<LLUUID>& keepStore(){static std::set<LLUUID> value;return value;}
std::set<LLUUID>& excludeStore(){static std::set<LLUUID> value;return value;}
std::set<LLUUID>& keep=keepStore();std::set<LLUUID>& excluded=excludeStore();std::set<LLUUID> decorations,selection;
bool poseOn=false;AurexaVisibility::Snapshot beforePose;
bool aloneOn=false;AurexaVisibility::Snapshot beforeAlone;
const char* keys[]={"my_avatar","other_avatars","decorations","selected_objects","terrain","water","sky","particles"};
void invalidate(){AeloPhoto::refreshVisibility();}
class Visibility final:public LLFloater {
public:explicit Visibility(const LLSD& value):LLFloater(value){}
 bool postBuild() override{getChild<LLCheckBoxCtrl>("enabled")->setCommitCallback([](LLUICtrl* c,const LLSD&){AurexaVisibility::enable(c->getValue().asBoolean());});for(int i=0;i<AurexaVisibilityPolicy::Count;++i)getChild<LLCheckBoxCtrl>(keys[i])->setCommitCallback([i](LLUICtrl* c,const LLSD&){AurexaVisibility::setCategory(static_cast<AurexaVisibility::Category>(i),c->getValue().asBoolean());});getChild<LLButton>("restore")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaVisibility::enable(false);});return true;}
 void draw() override{getChild<LLCheckBoxCtrl>("enabled")->setValue(AurexaVisibility::active());for(int i=0;i<AurexaVisibilityPolicy::Count;++i)getChild<LLCheckBoxCtrl>(keys[i])->setValue(AurexaVisibility::category(static_cast<AurexaVisibility::Category>(i)));LLFloater::draw();}
};
}
std::set<LLUUID>& AurexaVisibility::keptSubjects(){return keepStore();}std::set<LLUUID>& AurexaVisibility::excludedSubjects(){return excludeStore();}
AurexaVisibility::Snapshot AurexaVisibility::snapshot(){if(aloneOn)return beforeAlone;return {enabled,attachments,mask,keep,excluded,selection};}
void AurexaVisibility::restore(const Snapshot& before){
 if(aloneOn){aloneOn=false;beforeAlone=Snapshot();}
 enabled=before.enabled;attachments=before.attachments;mask=before.mask;keep=before.keep;excluded=before.excluded;selection=before.selection;
 gSavedSettings.setBOOL("AurexaTransparencyActive",enabled);invalidate();
}
// The setting on disk never hears of this: after a crash the world is simply there.
void AurexaVisibility::solitude(bool on){
 if(on==aloneOn)return;
 if(on){
  endPose();beforeAlone=snapshot();aloneOn=true;
  enabled=true;attachments=true;mask.fill(false);keep={gAgent.getID()};excluded.clear();selection.clear();
 }else{
  aloneOn=false;const Snapshot before=std::move(beforeAlone);beforeAlone=Snapshot();
  enabled=before.enabled;attachments=before.attachments;mask=before.mask;keep=before.keep;excluded=before.excluded;selection=before.selection;
 }
 invalidate();
}
bool AurexaVisibility::solitary(){return aloneOn;}
void AurexaVisibility::pose(const LLUUID& root){
 solitude(false);
 if(poseOn){
  if(!enabled||(keep.size()==1&&keep.count(root)))return;
  std::vector<LLUUID> changed(keep.begin(),keep.end());changed.push_back(root);
  keep={root};AeloPhoto::refreshVisibility(changed);return;
 }
 beforePose=snapshot();poseOn=true;
 Snapshot alone;alone.enabled=true;alone.attachments=false;alone.keep.insert(root);restore(alone);
}
void AurexaVisibility::endPose(){
 if(!poseOn)return;
 poseOn=false;Snapshot before=std::move(beforePose);beforePose=Snapshot();
 if(!enabled)before.enabled=false; // switched off meanwhile, and that stays
 restore(before);
}
bool AurexaVisibility::posing(){return poseOn&&enabled;}
bool AurexaVisibility::active(){return enabled;}bool AurexaVisibility::category(Category c){return mask[c];}
void AurexaVisibility::enable(bool on,bool clear){if(aloneOn){solitude(false);if(!on)return;}if(on&&!enabled&&clear){mask.fill(false);keep.clear();excluded.clear();selection.clear();}if(enabled==on&&!clear)return;enabled=on;gSavedSettings.setBOOL("AurexaTransparencyActive",enabled);invalidate();}
void AurexaVisibility::toggle(){enable(!enabled);if(enabled)LLFloaterReg::showInstance("aurexa_visibility");}
void AurexaVisibility::reset(){const bool before=enabled;poseOn=false;beforePose=Snapshot();aloneOn=false;beforeAlone=Snapshot();enabled=false;mask.fill(false);keep.clear();excluded.clear();decorations.clear();selection.clear();attachments=true;gSavedSettings.setBOOL("AurexaTransparencyActive",false);if(before)invalidate();}
void AurexaVisibility::setCategory(Category c,bool on){solitude(false);if(mask[c]!=on){mask[c]=on;if(enabled)invalidate();}}
void AurexaVisibility::subjects(const std::set<LLUUID>& wanted,const std::set<LLUUID>& hidden,bool withAttachments){solitude(false);keep=wanted;excluded=hidden;attachments=withAttachments;if(enabled)invalidate();}
void AurexaVisibility::decoration(const LLUUID& id){if(id.isNull())return;decorations.insert(id);if(!aloneOn&&enabled&&gSavedPerAccountSettings.getBOOL("AurexaTransparencyAutoAdd")){keep.insert(id);invalidate();}}
bool AurexaVisibility::empty(){return keep.empty()&&std::none_of(mask.begin(),mask.end(),[](bool value){return value;});}
bool AurexaVisibility::hidden(LLViewerObject* object){if(!enabled||!object)return false;bool retained=false,denied=false;for(auto* node=object;node;node=dynamic_cast<LLViewerObject*>(node->getParent())){if(!(object->isAttachment()&&!attachments&&node->isAvatar()))retained|=keep.count(node->getID())!=0;denied|=excluded.count(node->getID())!=0;}auto* root=object->getRootEdit();auto* avatar=object->isAvatar()?object:object->isAttachment()?static_cast<LLViewerObject*>(object->getAvatar()):nullptr;if(avatar)denied|=excluded.count(avatar->getID())!=0;const bool ownedAvatar=avatar&&avatar->getID()==gAgent.getID();if(object->isAttachment()&&avatar&&attachments)retained|=keep.count(avatar->getID())!=0;if(denied)return true;
 int environment=-1;switch(object->getPCode()){
 case LL_PCODE_LEGACY_TREE:case LL_PCODE_TREE_NEW:case LL_PCODE_LEGACY_GRASS:case LLViewerObject::LL_VO_SURFACE_PATCH:environment=AurexaVisibilityPolicy::Terrain;break;
 case LLViewerObject::LL_VO_WATER:case LLViewerObject::LL_VO_VOID_WATER:environment=AurexaVisibilityPolicy::Water;break;
 case LLViewerObject::LL_VO_SKY:case LLViewerObject::LL_VO_WL_SKY:case LLViewerObject::LL_VO_CLOUDS:environment=AurexaVisibilityPolicy::Sky;break;
 case LLViewerObject::LL_VO_PART_GROUP:environment=AurexaVisibilityPolicy::Particles;break;
 case LLViewerObject::LL_VO_HUD_PART_GROUP:return true;
 default:break;}
 if(environment>=0)return !(retained||mask[environment]);
 return !AurexaVisibilityPolicy::objectVisible(mask,object->isAvatar(),ownedAvatar,object->isAttachment(),attachments,retained,denied,root&&decorations.count(root->getID()),root&&selection.count(root->getID()));}
void AurexaVisibility::update(){if(account!=gAgent.getID()){account=gAgent.getID();reset();}if(!enabled||poseOn||aloneOn||!gAgent.getRegion())return;const auto now=LLFrameTimer::getElapsedSeconds();if(now<nextSelection)return;nextSelection=now+.5;std::set<LLUUID> current;auto selected=LLSelectMgr::instance().getSelection();for(auto i=selected->root_begin();i!=selected->root_end()&&current.size()<128;++i)if(auto* object=(*i)->getObject())current.insert(object->getID());if(current!=selection){selection=current;if(gSavedPerAccountSettings.getBOOL("AurexaTransparencyAutoAdd"))keep.insert(current.begin(),current.end());if(mask[AurexaVisibilityPolicy::SelectedObjects]||gSavedPerAccountSettings.getBOOL("AurexaTransparencyAutoAdd"))invalidate();}}
void AurexaVisibility::drawBadge(int width,int height){if(!enabled||poseOn||aloneOn||AeloPhoto::cameraMode()||width<1||height<1)return;const int w=llmin(width-8,470);if(w<100)return;const int left=llmax(8,(width-w)/2);gl_rect_2d(left,height-100,left+w,height-126,LLColor4(.06f,.09f,.08f,.94f));LLFontGL::getFontSansSerifSmall()->renderUTF8("TRANSPARENCY ON · Ctrl+Alt+Y restores world",0,F32(left+8),F32(height-118),LLColor4(.88f,.96f,.8f,1),LLFontGL::LEFT,LLFontGL::BASELINE,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,w-24,nullptr,true);}
void AurexaVisibility::registerUI(){LLFloaterReg::add("aurexa_visibility","floater_aurexa_visibility.xml",(LLFloaterBuildFunc)&LLFloaterReg::build<Visibility>);LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("AurexaVisibility.Toggle",[](LLUICtrl*,const LLSD&){toggle();});LLUICtrl::EnableCallbackRegistry::currentRegistrar().add("AurexaVisibility.Active",[](LLUICtrl*,const LLSD&){return active();});}
