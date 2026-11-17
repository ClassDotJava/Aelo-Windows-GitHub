#include "llviewerprecompiledheaders.h"
#include "llaurexashapeimport.h"
#include "llaurexashapeimportpolicy.h"
#include "llagent.h"
#include "llvoavatarself.h"
#include "llviewervisualparam.h"
#include "llwearablelist.h"
#include "llviewerinventory.h"
#include "llinventorymodel.h"
#include "llappearancemgr.h"
#include "llfilepicker.h"
#include "llviewermenufile.h"
#include "llfile.h"
#include "lldir.h"
#include "llxmlnode.h"
#include "llbutton.h"
#include "lllineeditor.h"
#include "lltextbox.h"
#include <cmath>
#include <set>

void LLFloaterAurexaShapeImport::status(const std::string& text){getChild<LLTextBox>("status")->setText(text);}
bool LLFloaterAurexaShapeImport::postBuild(){
 getChild<LLButton>("choose")->setClickedCallback([this](LLUICtrl*,const LLSD&){choose();});
 getChild<LLButton>("create")->setClickedCallback([this](LLUICtrl*,const LLSD&){create();});
 getChild<LLButton>("wear")->setClickedCallback([this](LLUICtrl*,const LLSD&){
  if(gAgent.getID()==mAccount && mCreatedItem.notNull() && gInventory.getItem(mCreatedItem))
   LLAppearanceMgr::instance().wearItemOnAvatar(mCreatedItem,true,true);
 });
 return true;
}
void LLFloaterAurexaShapeImport::onOpen(const LLSD& key){
 LLFloater::onOpen(key);
 if(mAccount!=gAgent.getID()){
  mAccount=gAgent.getID();mParams.clear();mCreatedItem.setNull();mCreating=false;++mGeneration;
  getChild<LLButton>("choose")->setEnabled(true);getChild<LLLineEditor>("name")->setText(std::string());
  getChild<LLButton>("create")->setEnabled(false);getChild<LLButton>("wear")->setEnabled(false);
  status("Choose a creator shape XML file. Your worn shape stays unchanged until you choose Wear new shape.");
 }
}
void LLFloaterAurexaShapeImport::choose(){
 if(mAccount!=gAgent.getID())onOpen(LLSD());
 if(mCreating)return;
 if(!isAgentAvatarValid()||!gAgent.getRegion()){status("Log in and wait for your avatar before importing a shape.");return;}
 const auto handle=getHandle();const LLUUID account=gAgent.getID();const U32 generation=++mGeneration;
 getChild<LLButton>("choose")->setEnabled(false);getChild<LLButton>("create")->setEnabled(false);
 LLFilePickerReplyThread::startPicker([handle,account,generation](const std::vector<std::string>& files,LLFilePicker::ELoadFilter,LLFilePicker::ESaveFilter){
  auto* self=dynamic_cast<LLFloaterAurexaShapeImport*>(handle.get());
  if(!self||gAgent.getID()!=account||self->mAccount!=account||self->mGeneration!=generation)return;
  self->getChild<LLButton>("choose")->setEnabled(true);
  if(!files.empty())self->load(files.front());
  else self->getChild<LLButton>("create")->setEnabled(!self->mParams.empty()&&!self->mCreating&&self->mCreatedItem.isNull());
 },LLFilePicker::FFLOAD_XML,false);
}
void LLFloaterAurexaShapeImport::load(const std::string& path){
 mParams.clear();mCreatedItem.setNull();getChild<LLButton>("create")->setEnabled(false);getChild<LLButton>("wear")->setEnabled(false);
 llifstream input(path,std::ios::binary);if(!input){status("Could not read this XML file.");return;}
 input.seekg(0,std::ios::end);const auto length=input.tellg();
 if(length<=0||length>1024*1024){status("Choose a non-empty shape XML file up to 1 MB.");return;}
 input.seekg(0);std::string xml(std::size_t(length),'\0');input.read(&xml[0],std::streamsize(length));
 // No external entities, DTDs, XML includes or referenced texture assets.
 if(!input||!AurexaShapeImport::allowedDocument(xml)){status("This file contains unsupported XML declarations.");return;}
 LLXMLNodePtr root;if(!LLXMLNode::parseBuffer(xml.data(),xml.size(),root)||!root){status("Invalid XML. Nothing was imported.");return;}
 LLXMLNodePtr archetype;
 if(root->hasName("archetype"))archetype=root;
 else if(root->hasName("linden_genepool"))for(auto node=root->getFirstChild();node;node=node->getNextSibling())if(node->hasName("archetype")){
  if(archetype){status("Choose XML containing one shape archetype, not several avatars.");return;}archetype=node;
 }
 if(!archetype||!isAgentAvatarValid()){status("Expected linden_genepool / archetype shape XML with param id and value entries.");return;}
 std::vector<AurexaShapeImport::Parameter> entries;S32 total=0;
 for(auto node=archetype->getFirstChild();node;node=node->getNextSibling())if(node->hasName("param")){
  if(++total>4096){status("Too many XML parameters. Nothing was imported.");return;}
  S32 id;F32 value;
  if(!node->getAttributeS32("id",id)||!node->getAttributeF32("value",value)){status("Invalid parameter values. Nothing was imported.");return;}
  auto* param=dynamic_cast<LLViewerVisualParam*>(gAgentAvatarp->getVisualParam(id));
  const bool shape=param&&param->getWearableType()==LLWearableType::WT_SHAPE&&param->isTweakable();
  entries.push_back({id,value,shape,shape?param->getMinWeight():0.f,shape?param->getMaxWeight():0.f});
 }
 std::map<int,float> params;int ignored=0;std::string error;
 if(!AurexaShapeImport::validate(entries,params,ignored,error)){status(error);return;}
 mParams=std::move(params);getChild<LLLineEditor>("name")->setText(utf8str_truncate(gDirUtilp->getBaseFileName(path,true),63));
 getChild<LLButton>("create")->setEnabled(true);
 status(std::to_string(mParams.size())+" shape parameters ready; "+std::to_string(ignored)+" unrelated parameters ignored. Unlisted shape values use defaults; textures are not imported.");
}
void LLFloaterAurexaShapeImport::create(){
 if(mCreating||mParams.empty()||gAgent.getID()!=mAccount||!gAgent.getRegion()||!isAgentAvatarValid())return;
 std::string name=getChild<LLLineEditor>("name")->getText();LLStringUtil::trim(name);
 if(name.empty()||name.size()>63){status("Enter a shape name between 1 and 63 UTF-8 bytes.");return;}
 auto* wearable=LLWearableList::instance().createShapeWearable(gAgentAvatarp.get(),name,mParams);
 if(!wearable){status("Could not prepare the new shape. Your worn shape is unchanged.");return;}
 mCreating=true;getChild<LLButton>("create")->setEnabled(false);getChild<LLButton>("choose")->setEnabled(false);
 const auto handle=getHandle();const LLUUID account=mAccount;const U32 generation=mGeneration;
 LLPointer<LLInventoryCallback> callback=new LLBoostFuncInventoryCallback([handle,account,generation](const LLUUID& id){
  auto* self=dynamic_cast<LLFloaterAurexaShapeImport*>(handle.get());
  if(!self||gAgent.getID()!=account||self->mAccount!=account||self->mGeneration!=generation)return;
  self->mCreating=false;self->mCreatedItem=id;
  self->getChild<LLButton>("choose")->setEnabled(true);
  self->getChild<LLButton>("create")->setEnabled(id.isNull());
  self->getChild<LLButton>("wear")->setEnabled(id.notNull());
  self->status(id.notNull()?"New shape created in Body Parts. Your current shape is unchanged. Choose Wear new shape when ready.":"Inventory creation failed. Your current shape is unchanged; try again.");
 });
 status("Creating a new inventory shape...");
 create_inventory_wearable(account,gAgent.getSessionID(),gInventory.findCategoryUUIDForType(LLFolderType::FT_BODYPART),
  wearable->getTransactionID(),wearable->getName(),wearable->getDescription(),wearable->getAssetType(),wearable->getType(),wearable->getPermissions().getMaskNextOwner(),callback);
}
