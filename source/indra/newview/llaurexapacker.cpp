/** Aelo product packing workbench. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexapacker.h"
#include "llagent.h"
#include "llbutton.h"
#include "llclipboard.h"
#include "llfloaterreg.h"
#include "llfloateraurexa.h"
#include "llfolderviewitem.h"
#include "llfolderviewmodelinventory.h"
#include "llinventorymodel.h"
#include "llinventorypanel.h"
#include "llselectmgr.h"
#include "llscrolllistctrl.h"
#include "lltexteditor.h"
#include "lltextbox.h"
#include "lltooldraganddrop.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "llviewerinventory.h"
#include "lldir.h"
#include <fstream>
#include <sstream>
#include <map>

bool LLFloaterAurexaPacker::postBuild()
{
    getChild<LLButton>("inventory")->setClickedCallback([](LLUICtrl*,const LLSD&){LLFloaterReg::showInstance("aurexa_inventory");});
    getChild<LLButton>("capture")->setClickedCallback([this](LLUICtrl*,const LLSD&){capture();});
    getChild<LLButton>("target")->setClickedCallback([this](LLUICtrl*,const LLSD&){target();});
    getChild<LLButton>("preview")->setClickedCallback([this](LLUICtrl*,const LLSD&){preview();});
    getChild<LLButton>("pack")->setClickedCallback([this](LLUICtrl*,const LLSD&){pack();});
    getChild<LLButton>("stop")->setClickedCallback([this](LLUICtrl*,const LLSD&){cancel();});
    getChild<LLButton>("refresh")->setClickedCallback([this](LLUICtrl*,const LLSD&){reload();});
    getChild<LLButton>("script")->setClickedCallback([this](LLUICtrl*,const LLSD&){copyScript();});
    controls(); return true;
}
void LLFloaterAurexaPacker::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if(mAccount!=gAgent.getID())
    {
        cancel();removeVOInventoryListener();mSources.clear();mSent.clear();mExisting.clear();
        mTarget.setNull();mRegion.setNull();mReady=false;mAccount=gAgent.getID();
        getChild<LLScrollListCtrl>("items")->deleteAllItems();
        getChild<LLTextBox>("source_label")->setText(std::string("No products selected"));
        getChild<LLTextBox>("target_label")->setText(std::string("No unpacker selected"));
    }
    controls();
}
void LLFloaterAurexaPacker::onClose(bool app_quitting)
{
    cancel();removeVOInventoryListener();mReady=false;LLFloater::onClose(app_quitting);
}
void LLFloaterAurexaPacker::report(const std::string& text) {getChild<LLTextEditor>("report")->setText(text);}
void LLFloaterAurexaPacker::controls()
{
    const bool busy=mSending||mVerify;
    for(const char* name:{"capture","target","preview","refresh"})getChild<LLButton>(name)->setEnabled(!busy);
    getChild<LLButton>("pack")->setEnabled(!busy&&mReady&&!mPlan.empty());
    getChild<LLButton>("stop")->setEnabled(busy);
}
LLViewerObject* LLFloaterAurexaPacker::destination() const
{
    auto* object=gObjectList.findObject(mTarget);
    if(!object||object->isDead()||!object->getRegion()||!gAgent.getRegion()
       ||object->getRegion()!=gAgent.getRegion()||object->getRegion()->getRegionID()!=mRegion
       ||!object->permYouOwner()||!object->permModify()||object->isAttachment()
       ||object->getRootEdit()!=object||mAccount!=gAgent.getID())return nullptr;
    return object;
}
bool LLFloaterAurexaPacker::eligible(LLViewerInventoryItem* item,LLViewerObject* object) const
{
    return item&&object&&item->isFinished()&&!item->getIsLinkType()
       &&item->getType()!=LLAssetType::AT_LSL_TEXT&&item->getType()!=LLAssetType::AT_LSL_BYTECODE
       &&gInventory.isObjectDescendentOf(item->getUUID(),gInventory.getRootFolderID())
       &&!gInventory.isObjectDescendentOf(item->getUUID(),gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH))
       &&item->getPermissions().allowCopyBy(gAgent.getID())
       &&LLToolDragAndDrop::isInventoryDropAcceptable(object,item);
}
void LLFloaterAurexaPacker::capture()
{
    mSources.clear();mPlan.clear();
    if(auto* f=LLFloaterReg::findTypedInstance<LLFloaterAurexa>("aurexa_inventory"))
        if(f->getVisible())mSources=f->creatorSelection();
    if(mSources.empty())if(auto* panel=LLInventoryPanel::getActiveInventoryPanel(false))
        for(auto* row:panel->getSelectedItems())if(auto* model=dynamic_cast<LLFolderViewModelItemInventory*>(row->getViewModelItem()))mSources.push_back(model->getUUID());
    getChild<LLScrollListCtrl>("items")->deleteAllItems();
    getChild<LLTextBox>("source_label")->setText(std::to_string(mSources.size())+" selected items / folders");
    report("Select your rezzed unpacker with Edit, then Use selected unpacker. Preview expands ordinary subfolders into flat object contents. Links and standalone scripts are skipped.");controls();
}
void LLFloaterAurexaPacker::target()
{
    mPlan.clear();mReady=false;removeVOInventoryListener();mTarget.setNull();mRegion.setNull();
    getChild<LLTextBox>("target_label")->setText(std::string("No unpacker selected"));
    auto selection=LLSelectMgr::getInstance()->getSelection();
    if(selection->getRootObjectCount()!=1){report("Select exactly one unpacker in the world with Edit.");controls();return;}
    auto* node=*selection->root_begin();auto* object=node->getObject();
    if(!node->mValid||node->mIndividualSelection||!object||object->isDead()||!object->getRegion())
    {report("Select the whole unpacker, not an individual linked part.");controls();return;}
    mTarget=object->getID();mRegion=object->getRegion()->getRegionID();
    if(!destination()){mTarget.setNull();report("Use a rezzed, editable unpacker that you own in this region. Attachments and group-owned objects are excluded.");controls();return;}
    getChild<LLTextBox>("target_label")->setText("Unpacker: "+node->mName+" | "+mTarget.asString());reload();
}
void LLFloaterAurexaPacker::reload()
{
    mPlan.clear();mReady=false;
    if(auto* object=destination())
    {
        registerVOInventoryListener(object,nullptr);mWait.reset();
        report("Loading unpacker contents from the region...");object->dirtyInventory();object->requestInventory();
    }
    else report("Choose an editable unpacker in your current region first.");
    controls();
}
void LLFloaterAurexaPacker::inventoryChanged(LLViewerObject* object,LLInventoryObject::object_list_t* inventory,S32,void*)
{
    if(!object||object->getID()!=mTarget||!inventory||!destination())return;
    mExisting.clear();for(const auto& entry:*inventory)if(entry->getType()!=LLAssetType::AT_CATEGORY)mExisting.insert(entry->getName());
    mReady=true;
    if(mVerify)
    {
        size_t found=0;
        for(const auto& sent:mSent)for(const auto& entry:*inventory)
        {
            const auto* item=dynamic_cast<const LLInventoryItem*>(entry.get());
            if(item&&item->getName()==sent.name&&item->getType()==sent.type
               &&(sent.asset.isNull()||item->getAssetUUID()==sent.asset)){++found;break;}
        }
        mVerify=false;mPlan.clear();
        report("Region contents reloaded: "+std::to_string(found)+" of "+std::to_string(mSent.size())+" sent products matched. If some are missing, wait and reload before previewing again. Test your unpacker before selling; internal product permissions can restrict delivery.");
    }
    else if(!mSending){mPlan.clear();report("Unpacker contents loaded. Click Preview package to check your products.");}
    controls();
}
void LLFloaterAurexaPacker::preview()
{
    mPlan.clear();auto* list=getChild<LLScrollListCtrl>("items");list->deleteAllItems();auto* object=destination();
    if(!mReady||!object||object->isInventoryPending()||object->isInventoryDirty())
    {report("Load the unpacker's current contents first using Reload contents.");controls();return;}
    if(mSources.empty()){report("Select products or a folder in Inventory, then Use selected products.");controls();return;}
    std::vector<LLUUID> pending=mSources,ids;std::set<LLUUID> visited;bool incomplete=false;
    while(!pending.empty())
    {
        const LLUUID id=pending.back();pending.pop_back();if(!visited.insert(id).second)continue;
        if(visited.size()>5000||ids.size()>200){report("Batch too large. Select at most 200 products in smaller folders. Nothing prepared.");controls();return;}
        if(gInventory.getCategory(id))
        {
            if(!gInventory.isCategoryComplete(id)){gInventory.fetchDescendentsOf(id);incomplete=true;continue;}
            LLInventoryModel::cat_array_t* cats=nullptr;LLInventoryModel::item_array_t* items=nullptr;
            gInventory.getDirectDescendentsOf(id,cats,items);
            if(cats)for(const auto& cat:*cats)pending.push_back(cat->getUUID());
            if(items)for(const auto& item:*items)pending.push_back(item->getUUID());
        }
        else if(auto* item=gInventory.getItem(id)){if(!item->isFinished()){item->fetchFromServer();incomplete=true;}ids.push_back(id);}
        else incomplete=true;
    }
    if(ids.size()>200){report("Select at most 200 products per batch. Nothing prepared.");controls();return;}
    if(incomplete){report("Some inventory is loading or unavailable. Open the selected folders in Inventory, wait, then Preview again. No partial package was prepared.");controls();return;}
    std::map<std::string,size_t> counts;for(const auto& id:ids)if(auto* item=gInventory.getItem(id))++counts[item->getName()];
    size_t skipped=0;
    for(const auto& id:ids)
    {
        auto* item=gInventory.getItem(id);if(!item)continue;std::string status="Ready";
        if(item->getIsLinkType())status="Skipped: inventory link";
        else if(item->getType()==LLAssetType::AT_LSL_TEXT||item->getType()==LLAssetType::AT_LSL_BYTECODE)status="Skipped: standalone script";
        else if(!item->getPermissions().allowCopyBy(gAgent.getID()))status="Skipped: no-copy original";
        else if(counts[item->getName()]>1)status="Skipped: duplicate source name";
        else if(mExisting.count(item->getName()))status="Skipped: already in unpacker";
        else if(!eligible(item,object))status="Skipped: permission / item state";
        else
        {
            mPlan.push_back({id,item->getAssetUUID(),item->getName(),item->getType(),item->getCRC32()});
            if(!(item->getPermissions().getMaskNextOwner()&PERM_COPY))status="Ready; buyer cannot copy";
            else if(!(item->getPermissions().getMaskNextOwner()&PERM_TRANSFER))status="Ready; buyer cannot transfer";
        }
        if(status.find("Skipped")==0)++skipped;
        LLSD row;row["id"]=id;row["columns"][0]["column"]="name";row["columns"][0]["value"]=item->getName();
        row["columns"][1]["column"]="status";row["columns"][1]["value"]=status;list->addElement(row);
    }
    report("PREVIEW: "+std::to_string(mPlan.size())+" copies ready; "+std::to_string(skipped)+" skipped. Pack copies adds only Ready rows to the named unpacker. Folders are flattened. Existing contents and originals are kept. Permissions are unchanged. Add standalone scripts separately; scripts inside product objects are kept.");controls();
}
void LLFloaterAurexaPacker::pack()
{
    auto* object=destination();if(mPlan.empty()||!mReady||!object)return;
    if(object->isInventoryDirty()||object->isInventoryPending()){mPlan.clear();report("Unpacker contents changed. Reload and Preview again.");controls();return;}
    mNext=0;mSent.clear();mSending=true;mTimer.reset();controls();
    report("Packing copies. Stop or close this window to stop unsent items. Already sent copies stay in the unpacker.");
}
void LLFloaterAurexaPacker::cancel()
{
    const bool busy=mSending||mVerify;mSending=false;mVerify=false;mPlan.clear();
    if(busy)report("Stopped. "+std::to_string(mSent.size())+" copy requests were sent and are not undone. Reload contents before trying again.");controls();
}
void LLFloaterAurexaPacker::draw()
{
    if((mSending||mVerify)&&!destination()){cancel();mReady=false;report("Stopped: unpacker, ownership or region changed. Reload before continuing.");}
    if(mSending&&mTimer.getElapsedTimeF32()>=.35f)
    {
        mTimer.reset();auto* object=destination();
        if(mNext<mPlan.size())
        {
            const auto entry=mPlan[mNext];auto* item=gInventory.getItem(entry.id);
            if(object->isInventoryDirty()||object->isInventoryPending()||!eligible(item,object)||item->getCRC32()!=entry.checksum||mExisting.count(entry.name))
            {cancel();mReady=false;report("Stopped: a product or unpacker changed after preview. Reload and Preview again; previously sent copies remain.");}
            else
            {
                // Native simulator update after copy/permission checks; no drag-singleton state.
                LLPointer<LLViewerInventoryItem> copy=new LLViewerInventoryItem(item);
                mSent.push_back(entry);++mNext;object->updateInventory(copy,TASK_INVENTORY_ITEM_KEY,true);mExisting.insert(entry.name);
                report("Sent "+std::to_string(mNext)+" / "+std::to_string(mPlan.size())+" copy requests. Region confirmation comes afterward.");
            }
        }
        else
        {
            mSending=false;mVerify=true;mReady=false;mWait.reset();controls();
            report("All requests sent. Reloading region contents to check the package...");object->dirtyInventory();object->requestInventory();
        }
    }
    if(mVerify&&mWait.getElapsedTimeF32()>30.f)
    {mVerify=false;mReady=false;mPlan.clear();report("Region confirmation timed out. Copies may already be present. Reload before retrying; do not assume the package is complete.");controls();}
    LLFloater::draw();
}
void LLFloaterAurexaPacker::copyScript()
{
    std::ifstream file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_unpacker.lsl"));std::ostringstream content;content<<file.rdbuf();
    if(!file||content.str().empty()){report("Starter script missing. Rebuild and install the complete kit.");return;}
    const LLWString script=utf8str_to_wstring(content.str());LLClipboard::instance().copyToClipboard(script,0,static_cast<S32>(script.size()));
    report("Script copied. For a NEW unpacker: Edit root prim > Contents > New Script; replace its text, Save and set Running. Owner touches to confirm unpacking. No-copy contents require a rezzed box. Keep your existing script if you already have an unpacker system. Test a separate copy before selling.");
}
