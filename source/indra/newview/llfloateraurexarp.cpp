/** Roleplay panels/HUD. Bounded drawing; no per-frame world scans. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraurexarp.h"
#include "llaurexarphudrenderer.h"
#include "llaurexarphudpolicy.h"
#include "llaurexarp.h"
#include "llaurexarpobjects.h"
#include "llaurexarpfood.h"
#include "llaurexarpobjectpicker.h"
#include "llaelorplabels.h"
#include "llaurexarpwardrobe.h"
#include "llaurexathemepalette.h"
#include "lltabcontainer.h"
#include "llselectmgr.h"
#include "llviewermenufile.h"
#include "llsdjson.h"
#include "workqueue.h"
#include "llviewercontrol.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llinventorymodel.h"
#include "llinventoryfunctions.h"
#include "llinventoryicon.h"
#include "llinventorypanel.h"
#include "lltooldraganddrop.h"
#include "llviewerinventory.h"
#include "llfolderviewitem.h"
#include "llpanel.h"
#include "llstring.h"
#include "llfolderviewmodelinventory.h"
#include "llaelowatchtogether.h"
#include "llviewerobjectlist.h"
#include "llfloaterreg.h"
#include "llnotificationsutil.h"
#include "llbutton.h"
#include "llfocusmgr.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lllineeditor.h"
#include "llspinctrl.h"
#include "llscrolllistctrl.h"
#include "llscrollcontainer.h"
#include "lltextbox.h"
#include "lliconctrl.h"
#include "llfilepicker.h"
#include "llclipboard.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llfontgl.h"
#include "lluiimage.h"
#include "llrender2dutils.h"
#include "llrender.h"
#include "llsdutil.h"
#include "llaurexaprofiledraw.h"
#include "llrptopbar.h"
#include "llaelorpbuild.h"
#include "llcallbacklist.h"
#include "llavatarnamecache.h"
#include <cmath>
#include <tuple>
#include <set>
#include <sstream>
namespace {
using InteractionKind=AurexaRP::InteractionKind;
struct SpeedSlider
{
    const char* control;
    InteractionKind kind;
    const char* activity;
};
constexpr SpeedSlider speedSliders[]{
    {"zone_speed_bed",InteractionKind::Zone,"Bed"},
    {"zone_speed_shower",InteractionKind::Zone,"Shower"},
    {"zone_speed_toilet",InteractionKind::Zone,"Toilet/Bath"},
    {"zone_speed_tv",InteractionKind::Zone,"TV"},
    {"zone_speed_other",InteractionKind::Zone,"Other"},
    {"zone_speed_kitchen",InteractionKind::Zone,"Fridge/Kitchen"},
    {"object_speed_bed",InteractionKind::Object,"Bed"},
    {"object_speed_shower",InteractionKind::Object,"Shower"},
    {"object_speed_toilet",InteractionKind::Object,"Toilet/Bath"},
    {"object_speed_tv",InteractionKind::Object,"TV"},
    {"object_speed_other",InteractionKind::Object,"Other"},
    {"object_speed_kitchen",InteractionKind::Object,"Fridge/Kitchen"},
    {"meal_speed_food",InteractionKind::Meal,"Food"},
    {"meal_speed_drink",InteractionKind::Meal,"Drink"},
};

std::string selected(LLScrollListCtrl* list){auto* row=list->getFirstSelected();return row?row->getValue().asString():"";}
LLSD* assignment(const std::string& id){auto& list=AurexaRP::data()["objects"];for(S32 i=0;i<list.size();++i)if(list[i]["id"].asString()==id)return &list[i];return nullptr;}
}
void LLFloaterAurexaRP::refreshObjects(){
 auto* nearby=getChild<LLScrollListCtrl>("nearby");nearby->deleteAllItems();for(const auto& o:llsd::inArray(AurexaRPObjects::nearby())){LLSD row;row["value"]=o["id"];row["columns"][0]["column"]="name";row["columns"][0]["value"]=o["name"];row["columns"][1]["column"]="type";row["columns"][1]["value"]=llformat("%.1f m",o["distance"].asReal());nearby->addElement(row);}
 auto* mine=getChild<LLScrollListCtrl>("assigned");const auto keep=selected(mine);mine->deleteAllItems();for(const auto& e:llsd::inArray(AurexaRP::data()["objects"])){LLSD row;row["value"]=e["id"];row["columns"][0]["column"]="name";row["columns"][0]["value"]=e["name"];row["columns"][1]["column"]="type";row["columns"][1]["value"]=e["type"];mine->addElement(row);}mine->selectByValue(keep);
}
void LLFloaterAurexaRP::selectObject(){if(auto* e=assignment(selected(getChild<LLScrollListCtrl>("assigned")))){
 getChild<LLComboBox>("object_type")->setValue((*e)["type"]);getChild<LLLineEditor>("object_name")->setValue((*e)["name"]);getChild<LLSpinCtrl>("radius")->setValue((*e)["radius"]);getChild<LLSpinCtrl>("duration")->setValue((*e)["duration"]);getChild<LLComboBox>("object_mode")->setValue((*e)["mode"]);for(int i=0;i<4;++i)getChild<LLSpinCtrl>("effect_"+std::to_string(i))->setValue((*e)["effects"][i]);
}}
namespace {
constexpr std::array<std::pair<const char*,const char*>,8> foodFields{{
    {"food_value","food"},{"food_health","health"},{"food_sanity","sanity"},{"food_cooldown","cooldown"},
    {"food_secondary","secondary"},{"food_energy","energy"},{"food_hygiene","hygiene"},{"food_daily_cap","daily_cap"}}};
}

void LLFloaterAurexaRP::refreshFood()
{
    auto* list=getChild<LLScrollListCtrl>("food_rules");
    list->deleteAllItems();
    const auto& foods=AurexaRP::savedData()["food"];
    auto search=getChild<LLLineEditor>("food_search")->getText();
    LLStringUtil::toLower(search);
    const auto category=getChild<LLComboBox>("filter_category")->getValue().asString();
    const auto sort=getChild<LLComboBox>("food_sort")->getValue().asString();
    const bool favorites=getChild<LLCheckBoxCtrl>("food_favorites")->getValue().asBoolean();
    struct Entry{int index;std::string name,category;double amount,cooldown,used;};
    std::vector<Entry> rows;
    for(int i=0;i<foods.size();++i)
    {
        const auto& recipe=foods[i];
        if(favorites&&!recipe["favorite"].asBoolean()) continue;
        const auto type=AurexaRPFood::category(recipe);
        if(category!="all"&&!category.empty()&&category!=type) continue;
        auto name=recipe["name"].asString();
        if(name.empty()) name=recipe["keyword"].asString();
        auto folded=name+" "+recipe["keyword"].asString();
        LLStringUtil::toLower(folded);
        if(folded.find(search)==std::string::npos) continue;
        const auto used=AurexaRP::savedData()["food_cooldowns"][AurexaRPFood::canonical(recipe)].asReal();
        rows.push_back({i,name,type,recipe["food"].asReal(),recipe["cooldown"].asReal(),used});
    }
    std::stable_sort(rows.begin(),rows.end(),[&sort](const Entry& a,const Entry& b){
        if(sort=="recent"&&a.used!=b.used) return a.used>b.used;
        if(sort=="value"&&a.amount!=b.amount) return a.amount>b.amount;
        return a.name<b.name;
    });
    mFoodResults.clear();
    for(const auto& row:rows) mFoodResults.push_back(row.index);
    const int pageSize=mFoodGrid?9:35;
    mFoodPage=llclamp(mFoodPage,0,std::max(0,(int(rows.size())-1)/pageSize));
    const int end=std::min(int(rows.size()),(mFoodPage+1)*pageSize);
    for(int i=mFoodPage*pageSize;i<end;++i)
    {
        const auto& entry=rows[i];
        const auto& recipe=foods[entry.index];
        LLSD row;
        row["value"]=entry.index;
        const std::array<std::pair<const char*,std::string>,5> columns{{
            {"keyword",(recipe["favorite"].asBoolean()?"★  ":"")+entry.name},
            {"category",entry.category},
            {"food",llformat("%.0f",entry.amount)},
            {"cooldown",llformat("%.0fs",entry.cooldown)},
            {"owned",gInventory.getItem(LLUUID(recipe["item"].asString()))?"Owned":"Unknown"}}};
        for(int i=0;i<int(columns.size());++i)
        {
            row["columns"][i]["column"]=columns[i].first;
            row["columns"][i]["value"]=columns[i].second;
        }
        list->addElement(row);
    }
    if(mFoodSelection>=0) list->selectByValue(mFoodSelection);
    renderFoodCards();
}

namespace {
bool insideChild(LLView* parent,LLView* child,S32 x,S32 y)
{
    if(!child||!child->isInVisibleChain()) return false;
    S32 localX=0,localY=0;
    return parent->localPointToOtherView(x,y,&localX,&localY,child)&&child->pointInView(localX,localY);
}

int foodLabelIndex(const LLSD& library,const LLSD& recipe)
{
    const auto item=recipe["item"].asUUID(),asset=recipe["asset"].asUUID(),object=recipe["world_object"].asUUID();
    for(int i=0;i<library.size();++i)
        if(object.notNull()?library[i]["world_object"].asUUID()==object:
            library[i]["world_object"].asUUID().isNull()&&
                ((item.notNull()&&library[i]["item"].asUUID()==item)||(asset.notNull()&&library[i]["asset"].asUUID()==asset)))
            return i;
    return static_cast<int>(library.size());
}

const LLViewerInventoryItem* foodInventoryObject(const LLUUID& id)
{
    const auto* item=gInventory.getLinkedItem(id);
    if(!item||item->getType()!=LLAssetType::AT_OBJECT||
        !gInventory.isObjectDescendentOf(item->getUUID(),gInventory.getRootFolderID()))
        return nullptr;
    return item;
}

LLSD foodLabelFor(const LLUUID& id)
{
    const auto* item=foodInventoryObject(id);
    if(!item) return {};
    LLSD recipe;
    recipe["item"]=item->getUUID().asString();
    recipe["asset"]=item->getAssetUUID();
    const auto& library=AurexaRP::savedData()["food"];
    const int index=foodLabelIndex(library,recipe);
    if(index<library.size()) recipe=library[index];
    else
    {
        auto name=item->getName().substr(0,80);
        LLStringUtil::trim(name);
        if(name.empty()) name="Inventory object";
        recipe["name"]=name;
        recipe["keyword"]=name;
        recipe["category"]="meals";
        recipe["food"]=20;
        recipe["sanity"]=2;
        recipe["cooldown"]=180;
        recipe["daily_cap"]=6;
    }
    recipe["item"]=item->getUUID().asString();
    recipe["asset"]=item->getAssetUUID();
    recipe["original"]=item->getName();
    return recipe;
}

LLSD foodLabelThumbnail(const LLSD& recipe)
{
    const auto* item=gInventory.getItem(recipe["item"].asUUID());
    if(!item) return recipe["world_object"].asUUID().notNull() ?
        LLSD(LLInventoryIcon::getIconName(LLAssetType::AT_OBJECT,LLInventoryType::IT_OBJECT,0)) : LLSD();
    const auto thumbnail=item->getThumbnailUUID();
    return thumbnail.notNull()?LLSD(thumbnail):
        LLSD(LLInventoryIcon::getIconName(item->getType(),item->getInventoryType(),item->getFlags()));
}
}

bool LLFloaterAurexaRP::handleDragAndDrop(S32 x,S32 y,MASK mask,bool drop,
    EDragAndDropType type,void* cargo,EAcceptance* accept,std::string& tooltip)
{
    const bool quick=insideChild(this,findChildView("food_quick_drop"),x,y);
    const bool advanced=insideChild(this,findChildView("food_scroll"),x,y)&&insideChild(this,findChildView("food_label_drop"),x,y);
    if(!quick&&!advanced)
        return LLFloater::handleDragAndDrop(x,y,mask,drop,type,cargo,accept,tooltip);
    *accept=ACCEPT_NO;
    if(!AurexaRP::active()||type!=DAD_OBJECT||!cargo||
        LLToolDragAndDrop::getInstance()->getSource()!=LLToolDragAndDrop::SOURCE_AGENT)
        return true;
    *accept=quick?ACCEPT_YES_SINGLE:ACCEPT_YES_MULTI;
    mFoodDropHighlight=LLFrameTimer::getElapsedSeconds()+.15;
    if(drop)
    {
        const auto id=static_cast<LLInventoryItem*>(cargo)->getUUID();
        if(queueFoodLabel(id)&&quick) showFoodAdvanced(true);
    }
    return true;
}

bool LLFloaterAurexaRP::queueFoodLabel(const LLUUID& id)
{
    if(!AurexaRP::active()) return false;
    const auto recipe=foodLabelFor(id);
    if(!recipe.isMap())
    {
        AurexaRP::setStatus("Choose an object from your own inventory.");
        return false;
    }
    const auto itemID=recipe["item"].asString();
    const auto asset=recipe["asset"].asUUID();
    if(mFoodLabels.size()>=20)
    {
        AurexaRP::setStatus("Finish or skip a food label before adding more. The queue holds 20 items.");
        return false;
    }
    for(const auto& queued:mFoodLabels)
        if(queued["item"].asString()==itemID||(asset.notNull()&&queued["asset"].asUUID()==asset)) return true;
    mFoodLabels.push_back(recipe);
    if(mFoodLabels.size()==1) showFoodLabel();
    else getChild<LLTextBox>("food_label_count")->setText(llformat("%d in queue",int(mFoodLabels.size())));
    return true;
}

void LLFloaterAurexaRP::showFoodLabel()
{
    childSetVisible("food_label_card",!mFoodLabels.empty());
    if(mFoodLabels.empty())
    {
        getChild<LLIconCtrl>("food_label_thumbnail")->setValue(LLSD());
        if (mHomeSimpleFood) homePage("home_guide");
        return;
    }
    const auto& recipe=mFoodLabels.front();
    const bool world=recipe["world_object"].asUUID().notNull();
    childSetVisible("food_world_fields",world);
    childSetVisible("food_label_save_eat",!world);
    childSetVisible("food_label_eat",!world);
    if(world)
    {
        for(const auto* field:{"servings","eat_seconds","attach_to","world_click","disposal","quick_eat","cooldown"})
            getChild<LLUICtrl>("food_world_"+std::string(field))->setValue(recipe[field]);
        getChild<LLLineEditor>("food_world_animation")->setValue(recipe["animation"]);
    }
    getChild<LLTextBox>("food_label_original")->setText(recipe["original"].asString());
    getChild<LLTextBox>("food_label_count")->setText(llformat("%d in queue",int(mFoodLabels.size())));
    getChild<LLIconCtrl>("food_label_thumbnail")->setValue(foodLabelThumbnail(recipe));
    getChild<LLLineEditor>("food_label_name")->setValue(recipe["name"]);
    getChild<LLComboBox>("food_label_category")->setValue(AurexaRPFood::category(recipe));
    for(const auto* need:AurexaRPStats::keys)
    {
        const std::string key(need);
        const bool drink=recipe["drink"].asBoolean();
        const auto field=key=="food"?(drink?"secondary":"food"):key=="drink"?(drink?"food":"secondary"):need;
        getChild<LLUICtrl>("food_label_"+key)->setValue(recipe[field]);
    }
    previewFoodLabel();
}

void LLFloaterAurexaRP::previewFoodLabel()
{
    using namespace AurexaRPStats;
    for(int i=0;i<Count;++i)
    {
        const std::string key(keys[i]);
        const auto change=getChild<LLUICtrl>("food_label_"+key)->getValue().asReal();
        auto* meter=getChild<LLUICtrl>("food_label_meter_"+key);
        const auto projected=AurexaRPStats::clampNeed(AurexaRP::stats()[i]+change);
        meter->setValue(projected);
        meter->setToolTip(llformat("%s after effects: %.0f%% before serving modifiers",labels[i],projected));
    }
}

void LLFloaterAurexaRP::commitFoodLabel(bool save,bool eat,bool share)
{
    if(mFoodLabels.empty()||!AurexaRP::active()) return;
    auto recipe=mFoodLabels.front();
    auto name=getChild<LLLineEditor>("food_label_name")->getText();
    LLStringUtil::trim(name);
    if(name.empty()){AurexaRP::setStatus("Enter a label for this item.");return;}
    recipe["name"]=name;
    const auto category=getChild<LLComboBox>("food_label_category")->getValue().asString();
    const bool drink=category=="drinks"||category=="alcohol";
    recipe["category"]=category;
    recipe["drink"]=drink;
    for(const auto* need:AurexaRPStats::keys)
    {
        const std::string key(need);
        const auto field=key=="food"?(drink?"secondary":"food"):key=="drink"?(drink?"food":"secondary"):need;
        recipe[field]=getChild<LLUICtrl>("food_label_"+key)->getValue();
    }
    const bool world=recipe["world_object"].asUUID().notNull();
    if(world)
    {
        for(const auto* field:{"servings","eat_seconds","attach_to","world_click","disposal","quick_eat","cooldown","animation"})
            recipe[field]=getChild<LLUICtrl>("food_world_"+std::string(field))->getValue();
        recipe.erase("servings_left");
    }
    if(share)
    {
        if(!world) return;
        if(recipe["disposal"].asString()=="trash")
        {
            LLSD args;
            args["FOOD"]=recipe["name"];
            const auto avatar=gAgent.getID();
            LLNotificationsUtil::add("AurexaRPSharedFoodTrashConsent",args,LLSD(),
                [avatar,recipe](const LLSD& notification,const LLSD& response)
                {
                    if(avatar==gAgent.getID()&&LLNotificationsUtil::getSelectedOption(notification,response)==0)
                        AurexaRPFood::publishShared(recipe);
                    return false;
                });
        }
        else AurexaRPFood::publishShared(recipe);
        return;
    }
    if(!applyFoodLabel(recipe,save,eat)) return;
    if(world&&save) mLastWorldFood=AurexaRPFood::clean(recipe);
    if(save)
    {
        mFoodLabels.erase(mFoodLabels.begin());
        showFoodLabel();
        if (mHomeSimpleFood && !mFoodLabels.empty()) showHomeFood();
        if(world&&save&&mBatchWorldFood&&mFoodLabels.empty()) beginFoodPick(true);
    }
    else previewFoodLabel();
}

bool LLFloaterAurexaRP::applyFoodLabel(LLSD recipe,bool save,bool eat)
{
    if(!AurexaRP::active()) return false;
    if(save&&recipe["shared_food_nonce"].asUUID().notNull())
    {
        AurexaRP::setStatus("Use Publish / refill to update this shared food.");
        return false;
    }
    if(recipe["world_object"].asUUID().isNull()&&!foodInventoryObject(recipe["item"].asUUID()))
    {
        AurexaRP::setStatus("Find this food in your inventory first.");
        return false;
    }
    recipe=AurexaRPFood::clean(recipe);
    if(recipe.isUndefined()){AurexaRP::setStatus("This label could not be saved.");return false;}
    if(save)
    {
        auto& library=AurexaRP::data()["food"];
        const int index=foodLabelIndex(library,recipe);
        if(index>=2000){AurexaRP::setStatus("Your library can hold 2,000 recipes.");return false;}
        library[index]=recipe;
        AurexaRP::save();
        AurexaRP::setStatus("Food label saved.");
        mFoodSelection=index;
        refreshFood();
    }
    if(eat) AurexaRPFood::eatLabel(recipe);
    return true;
}

void LLFloaterAurexaRP::resetFoodLabelAccount()
{
    if(mFoodLabelAccount==gAgent.getID()) return;
    mFoodLabelAccount=gAgent.getID();
    mFoodLabels.clear();
    mQuickFood=mQuickChoices=mDeletedFood=LLSD();
    mLastWorldFood=LLSD();
    mHomeObject.setNull();
    mHomeSuggestions = LLSD();
    mHomeSimpleFood = false;
    mBatchWorldFood=false;
    mFoodUndoUntil=0.;
    showFoodLabel();
    renderQuickFood();
}

void LLFloaterAurexaRP::openFoodLabeler()
{
    resetFoodLabelAccount();
    mHomeSimpleFood = false;
    getChild<LLTabContainer>("pages")->selectTabByName("rp_food");
    mQuickFood=LLSD();
    showFoodAdvanced(false);
    refreshQuickChoices(true);
    renderQuickFood();
}

bool LLFloaterAurexaRP::queueWorldFood(LLSD recipe)
{
    if (!recipe.isMap()) return false;
    const auto object=recipe["world_object"].asUUID();
    const auto previous=std::find_if(mFoodLabels.begin(),mFoodLabels.end(),[&object](const LLSD& row){
        return row["world_object"].asUUID()==object;
    });
    if(previous!=mFoodLabels.end()) mFoodLabels.erase(previous);
    else if (mFoodLabels.size() >= 20)
    {
        AurexaRP::setStatus("Finish or skip a food label before adding more.");
        return false;
    }
    mFoodLabels.insert(mFoodLabels.begin(), std::move(recipe));
    getChild<LLTabContainer>("pages")->selectTabByName("rp_food");
    showFoodAdvanced(true);
    showFoodLabel();
    if (mHomeSimpleFood) showHomeFood();
    return true;
}

void LLFloaterAurexaRP::inspectWorldFood(const LLSD& recipe)
{
    resetFoodLabelAccount();
    mHomeSimpleFood = gSavedSettings.getBOOL("AeloRoleplayHomeTool");
    mFoodSelection=foodLabelIndex(AurexaRP::savedData()["food"],recipe);
    queueWorldFood(recipe);
}

void LLFloaterAurexaRP::beginFoodPick(bool batch, bool same)
{
    resetFoodLabelAccount();
    if (same && !mLastWorldFood.isMap())
    {
        AurexaRP::setStatus("Save a world food label before reusing its settings.");
        return;
    }
    const auto handle = getHandle();
    const bool started = AurexaRPObjectPicker::begin(
        {batch ? "Label several foods" : "Label food", {}, true},
        [handle,batch,same](const AurexaRPObjectPicker::Hit* hit)
        {
            auto* self = dynamic_cast<LLFloaterAurexaRP*>(handle.get());
            if (!self || !AurexaRP::active()) return;
            if (!hit)
            {
                self->mBatchWorldFood = false;
                self->setVisible(true);
                return;
            }
            auto recipe = AurexaRPFood::worldRecipe(hit->object);
            if (same && recipe.isMap())
            {
                for (const auto* key : {"food","secondary","health","sanity","energy","hygiene","category",
                    "drink","cooldown","daily_cap","servings","eat_seconds","attach_to","world_click","disposal","quick_eat","animation"})
                    recipe[key] = self->mLastWorldFood[key];
                if (self->applyFoodLabel(recipe,true,false) && batch)
                {
                    self->beginFoodPick(true,true);
                    return;
                }
            }
            else self->queueWorldFood(std::move(recipe));
            self->setVisible(true);
        });
    if (started)
    {
        mBatchWorldFood=batch;
        setVisible(false);
    }
}

void LLFloaterAurexaRP::refreshFoodHistory()
{
    auto* list=getChild<LLScrollListCtrl>("food_history");
    const auto current=selected(list);
    list->deleteAllItems();
    mFoodHistory=AurexaRPFood::worldHistory();
    for(const auto& entry:llsd::inArray(mFoodHistory))
    {
        LLSD row;
        row["value"]=entry["id"];
        row["columns"][0]["column"]="food";
        row["columns"][0]["value"]=entry["name"];
        row["columns"][1]["column"]="disposition";
        row["columns"][1]["value"]=entry["disposition"];
        row["columns"][2]["column"]="date";
        row["columns"][2]["value"]=LLDate(entry["time"].asReal()).asString();
        list->addElement(row,ADD_TOP);
    }
    list->selectByValue(current);
}

void LLFloaterAurexaRP::beginServingPick(const std::string& recipe)
{
    const auto zone=AurexaRPZones::current();
    if(recipe.empty()||zone["type"].asString()!="Fridge/Kitchen")
    {
        AurexaRP::setStatus("Choose a recipe and stand inside a Kitchen zone.");
        return;
    }
    const auto handle=getHandle();
    const auto label=getChild<LLLineEditor>("serving_name")->getText();
    const auto id=zone["id"].asUUID();
    if(AurexaRPObjectPicker::begin({"Pick a serving surface",{},false,true},
        [handle,label,recipe,id](const AurexaRPObjectPicker::Hit* hit){
            if(auto* self=handle.get();self&&AurexaRP::active()) self->setVisible(true);
            if(!hit) return;
            const auto zone=AurexaRPZones::current();
            const bool saved=zone["id"].asUUID()==id&&
                AurexaRPZones::setServingSpot(label,recipe,LLUUID::null,&hit->point);
            AurexaRP::setStatus(saved?"Serving spot placed.":"Pick a surface inside the same Kitchen zone.");
        }))
        setVisible(false);
}

void LLFloaterAurexaRP::showFoodAdvanced(bool advanced)
{
    childSetVisible("food_quick",!advanced);
    childSetVisible("food_scroll",advanced);
    getChild<LLButton>("food_mode")->setLabel(std::string(advanced?"Quick Label":"Advanced · Food Library"));
    if(advanced) getChild<LLScrollContainer>("food_scroll")->goToTop();
    else setQuickInventory(false);
}

void LLFloaterAurexaRP::setQuickInventory(bool visible)
{
    childSetVisible("food_quick_inventory",visible);
    childSetVisible("food_quick_home",!visible);
    if(visible) getChild<LLLineEditor>("food_quick_search")->setFocus(true);
}

void LLFloaterAurexaRP::refreshQuickChoices(bool suggest)
{
    const auto items=AurexaRPFood::learnable();
    auto* picker=getChild<LLComboBox>("food_quick_held");
    if(items!=mQuickChoices||suggest)
    {
        const auto previous=suggest?LLUUID::null:picker->getValue().asUUID();
        picker->removeall();
        picker->add("Choose a held or worn item",LLSD());
        std::set<LLUUID> added;
        std::vector<LLUUID> held;
        for(bool hands:{true,false})
        {
            for(const auto& row:llsd::inArray(items))
            {
                const auto id=row["item"].asUUID();
                if(row["held"].asBoolean()!=hands||!foodInventoryObject(id)||
                    !added.insert(id).second) continue;
                const auto name=row["name"].asString();
                picker->add(hands?name+" · Held":name,LLSD(id));
                if(hands) held.push_back(id);
            }
        }
        picker->setCurrentByIndex(0);
        picker->setEnabled(!added.empty());
        if(suggest&&held.size()==1)
        {
            picker->setValue(held.front());
            selectQuickFood(held.front());
        }
        else if(added.count(previous)) picker->setValue(previous);
        mQuickChoices=items;
    }
}

void LLFloaterAurexaRP::selectQuickFood(const LLUUID& id)
{
    if(id.isNull()||!AurexaRP::active()) return;
    auto recipe=foodLabelFor(id);
    if(!recipe.isMap()){AurexaRP::setStatus("Choose an object from your own inventory.");return;}
    mQuickFood=std::move(recipe);
    setQuickInventory(false);
    renderQuickFood();
}

void LLFloaterAurexaRP::renderQuickFood()
{
    const bool selected=mQuickFood.isMap();
    childSetVisible("food_quick_card",selected);
    auto* thumbnail=getChild<LLIconCtrl>("food_quick_thumbnail");
    thumbnail->setValue(selected?foodLabelThumbnail(mQuickFood):LLSD());
    if(!selected) return;
    const auto& recipe=static_cast<const LLSD&>(mQuickFood);
    const auto category=AurexaRPFood::category(recipe);
    const bool drink=recipe["drink"].asBoolean();
    const auto& library=AurexaRP::savedData()["food"];
    const int index=foodLabelIndex(library,recipe);
    const bool saved=index<library.size()&&library[index]==AurexaRPFood::clean(recipe);
    getChild<LLTextBox>("food_quick_name")->setText(recipe["name"].asString());
    getChild<LLTextBox>("food_quick_original")->setText(recipe["original"].asString()==recipe["name"].asString()?
        "Uses the name from your inventory":recipe["original"].asString());
    for(const auto* type:{"meals","snacks","drinks"})
        getChild<LLButton>("food_quick_"+std::string(type))->setToggleState(category==type);
    const auto cooldown=ll_round(F32(recipe["cooldown"].asReal()));
    const auto effects=llformat("Food +%.0f   ·   Drink +%.0f   ·   %d:%02d between servings",
        recipe[drink?"secondary":"food"].asReal(),recipe[drink?"food":"secondary"].asReal(),cooldown/60,cooldown%60);
    getChild<LLTextBox>("food_quick_effect")->setText(effects);
    getChild<LLButton>("food_quick_save")->setEnabled(!saved);
    auto* eat=getChild<LLButton>("food_quick_eat");
    eat->setLabel(std::string(saved?(drink?"Drink":"Eat"):(drink?"Save & Drink":"Save & Eat")));
}

void LLFloaterAurexaRP::saveQuickFood(bool eat)
{
    if(!mQuickFood.isMap()) return;
    const auto& library=AurexaRP::savedData()["food"];
    const auto index=foodLabelIndex(library,mQuickFood);
    const bool save=index>=library.size()||library[index]!=AurexaRPFood::clean(mQuickFood);
    if(applyFoodLabel(mQuickFood,save,eat)) renderQuickFood();
}

void LLFloaterAurexaRP::bindFoodLabeler()
{
    getChild<LLButton>("food_world_pick")->setClickedCallback([this](LLUICtrl*,const LLSD&){beginFoodPick();});
    getChild<LLButton>("food_world_batch")->setClickedCallback([this](LLUICtrl*,const LLSD&){beginFoodPick(true);});
    getChild<LLButton>("food_world_same")->setClickedCallback([this](LLUICtrl*,const LLSD&){beginFoodPick(true,true);});
    getChild<LLButton>("food_history_open")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        showFoodAdvanced(true);
        refreshFoodHistory();
        getChild<LLScrollContainer>("food_scroll")->goToBottom();
    });
    getChild<LLButton>("food_pick_another")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        if(!mFoodLabels.empty()) mFoodLabels.erase(mFoodLabels.begin());
        showFoodLabel();
        beginFoodPick(mBatchWorldFood);
    });
    for(const auto* key:{"food_eat_click","food_labels","food_range","food_label_range","food_trash_default"})
        getChild<LLUICtrl>(key)->setCommitCallback([key](LLUICtrl* control,const LLSD&){
            if(!AurexaRP::active()) return;
            AurexaRP::data()["options"][key]=control->getValue();
            AurexaRP::save();
        });
    for(bool undo:{false,true})
        getChild<LLButton>(undo?"food_history_undo":"food_history_restore")->setClickedCallback([this,undo](LLUICtrl*,const LLSD&){
            const LLUUID id(selected(getChild<LLScrollListCtrl>("food_history")));
            if(!AurexaRPFood::restoreWorldMeal(id,undo))
                AurexaRP::setStatus(undo?"Choose a meal eaten in the last 30 seconds.":"Choose an item that is still in Trash.");
            else AurexaRP::setStatus(undo?"Meal undone.":"Item restored to inventory.");
            refreshFoodHistory();
        });
    getChild<LLButton>("food_mode")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        showFoodAdvanced(getChild<LLPanel>("food_quick")->getVisible());
    });
    getChild<LLComboBox>("food_quick_held")->setCommitCallback([this](LLUICtrl* control,const LLSD&){
        selectQuickFood(control->getValue().asUUID());
    });
    getChild<LLButton>("food_quick_browse")->setClickedCallback([this](LLUICtrl*,const LLSD&){setQuickInventory(true);});
    getChild<LLButton>("food_quick_back")->setClickedCallback([this](LLUICtrl*,const LLSD&){setQuickInventory(false);});
    auto* inventory=getChild<LLInventoryPanel>("food_quick_items");
    inventory->setFilterTypes((1ULL<<LLInventoryType::IT_OBJECT)|(1ULL<<LLInventoryType::IT_ATTACHMENT));
    getChild<LLLineEditor>("food_quick_search")->setKeystrokeCallback([](LLLineEditor* editor,void* data){
        static_cast<LLInventoryPanel*>(data)->setFilterSubString(editor->getText());
    },inventory);
    getChild<LLButton>("food_quick_choose")->setClickedCallback([this,inventory](LLUICtrl*,const LLSD&){
        const auto items=inventory->getSelectedItems();
        const auto* model=items.size()==1?dynamic_cast<LLFolderViewModelItemInventory*>((*items.begin())->getViewModelItem()):nullptr;
        if(model) selectQuickFood(model->getUUID());
        else AurexaRP::setStatus("Select one inventory object to label.");
    });
    for(const auto* type:{"meals","snacks","drinks"})
        getChild<LLButton>("food_quick_"+std::string(type))->setClickedCallback([this,category=std::string(type)](LLUICtrl*,const LLSD&){
            if(!mQuickFood.isMap()) return;
            const bool drink=category=="drinks",snack=category=="snacks";
            mQuickFood["category"]=category;
            mQuickFood["drink"]=drink;
            mQuickFood["food"]=snack?10:20;
            mQuickFood["secondary"]=0;
            mQuickFood["sanity"]=2;
            for(const auto* need:{"health","energy","hygiene"}) mQuickFood[need]=0;
            mQuickFood["cooldown"]=snack?90:drink?120:180;
            renderQuickFood();
        });
    getChild<LLButton>("food_quick_save")->setClickedCallback([this](LLUICtrl*,const LLSD&){saveQuickFood(false);});
    getChild<LLButton>("food_quick_eat")->setClickedCallback([this](LLUICtrl*,const LLSD&){saveQuickFood(true);});
    getChild<LLButton>("food_quick_customize")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        if(!mQuickFood.isMap()) return;
        const auto index=foodLabelIndex(AurexaRP::savedData()["food"],mQuickFood);
        auto queued=std::find_if(mFoodLabels.begin(),mFoodLabels.end(),[this](const LLSD& row){
            return row["item"].asUUID()==mQuickFood["item"].asUUID()||
                (row["asset"].asUUID().notNull()&&row["asset"].asUUID()==mQuickFood["asset"].asUUID());
        });
        if(queued!=mFoodLabels.end()) mFoodLabels.erase(queued);
        else if(mFoodLabels.size()>=20){AurexaRP::setStatus("Finish or skip an advanced label before adding another.");return;}
        mFoodLabels.insert(mFoodLabels.begin(),mQuickFood);
        mQuickFood=LLSD();
        mFoodSelection=index<AurexaRP::savedData()["food"].size()?index:-1;
        showFoodLabel();
        renderQuickFood();
        showFoodAdvanced(true);
    });
    getChild<LLButton>("food_label_resolve")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        auto* editor=getChild<LLLineEditor>("food_label_uuid");
        auto input=editor->getText();
        LLStringUtil::trim(input);
        if(input.size()!=36||!LLUUID::validate(input)){AurexaRP::setStatus("Enter a valid world, inventory, or asset UUID.");return;}
        const LLUUID id(input);
        if(id.isNull()){AurexaRP::setStatus("Enter a valid world, inventory, or asset UUID.");return;}
        if(queueWorldFood(AurexaRPFood::worldRecipe(id)))
        {
            editor->setValue("");
            return;
        }
        if(gInventory.getItem(id))
        {
            if(queueFoodLabel(id)) editor->setValue("");
            return;
        }
        LLInventoryModel::cat_array_t folders;
        LLInventoryModel::item_array_t items;
        LLAssetIDMatches match(id);
        gInventory.collectDescendentsIf(gInventory.getRootFolderID(),folders,items,false,match);
        for(const auto& item:items)
            if(item->getType()==LLAssetType::AT_OBJECT&&queueFoodLabel(item->getUUID())){editor->setValue("");return;}
        AurexaRP::setStatus("No matching object was found in your loaded inventory.");
    });
    getChild<LLButton>("food_label_worn")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto id=getChild<LLComboBox>("food_label_worn_choice")->getValue().asUUID();
        if(id.isNull()) AurexaRP::setStatus("Choose a worn or held object from the list.");
        else queueFoodLabel(id);
    });
    getChild<LLButton>("food_label_edit")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto& library=AurexaRP::savedData()["food"];
        if(mFoodSelection>=0&&mFoodSelection<library.size()&&library[mFoodSelection]["world_object"].asUUID().notNull())
        {
            queueWorldFood(library[mFoodSelection]);
            return;
        }
        if(mFoodSelection<0||mFoodSelection>=library.size()||library[mFoodSelection]["item"].asUUID().isNull())
            AurexaRP::setStatus("Select a library entry that links to an inventory object.");
        else queueFoodLabel(library[mFoodSelection]["item"].asUUID());
    });
    getChild<LLButton>("food_label_skip")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        if(!mFoodLabels.empty()) mFoodLabels.erase(mFoodLabels.begin());
        showFoodLabel();
    });
    getChild<LLButton>("food_label_save")->setClickedCallback([this](LLUICtrl*,const LLSD&){commitFoodLabel(true,false);});
    getChild<LLButton>("food_world_publish")->setClickedCallback([this](LLUICtrl*,const LLSD&){commitFoodLabel(false,false,true);});
    getChild<LLButton>("food_world_copy_script")->setClickedCallback([](LLUICtrl*,const LLSD&){
        llifstream file(gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_shared_food.lsl"));
        std::ostringstream source;
        source<<file.rdbuf();
        const auto script=utf8str_to_wstring(source.str());
        if(script.empty())
        {
            AurexaRP::setStatus("Shared food script is missing from this installation.");
            return;
        }
        LLClipboard::instance().copyToClipboard(script,0,static_cast<S32>(script.size()));
        AurexaRP::setStatus("Script copied. In the food root prim, go to Edit → Contents → New Script. Paste, save, then Publish / refill.");
    });
    getChild<LLButton>("food_label_save_eat")->setClickedCallback([this](LLUICtrl*,const LLSD&){commitFoodLabel(true,true);});
    getChild<LLButton>("food_label_eat")->setClickedCallback([this](LLUICtrl*,const LLSD&){commitFoodLabel(false,true);});
    for(const auto* need:AurexaRPStats::keys)
        getChild<LLUICtrl>("food_label_"+std::string(need))->setCommitCallback([this](LLUICtrl*,const LLSD&){previewFoodLabel();});
    getChild<LLComboBox>("food_label_category")->setCommitCallback([this](LLUICtrl*,const LLSD& value){
        const auto category=value.asString();
        const bool drink=category=="drinks"||category=="alcohol";
        getChild<LLUICtrl>("food_label_food")->setValue(drink?0:category=="meals"?20:category=="snacks"?10:category=="desserts"?12:0);
        getChild<LLUICtrl>("food_label_drink")->setValue(drink?20:0);
        getChild<LLUICtrl>("food_label_sanity")->setValue(category=="alcohol"?-2:category=="desserts"?4:2);
        previewFoodLabel();
    });
    getChild<LLButton>("food_label_undo")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        if(!AurexaRP::active()||mFoodUndoUntil<=LLFrameTimer::getElapsedSeconds()||!mDeletedFood.isMap()) return;
        auto& library=AurexaRP::data()["food"];
        const auto key=AurexaRPFood::canonical(mDeletedFood);
        for(const auto& recipe:llsd::inArray(library))
            if(AurexaRPFood::canonical(recipe)==key){AurexaRP::setStatus("A matching recipe already exists.");return;}
        if(library.size()>=2000){AurexaRP::setStatus("Your library can hold 2,000 recipes.");return;}
        library.append(mDeletedFood);
        mDeletedFood=LLSD();
        mFoodUndoUntil=0.;
        AurexaRP::save();
        AurexaRP::setStatus("Recipe restored.");
        refreshFood();
    });
}

bool LLFloaterAurexaRP::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mask==MASK_NONE&&mFoodGrid&&AurexaRP::active())
        for(int cell=0;cell<9;++cell)
        {
            const int slot=mFoodPage*9+cell;
            if(slot>=int(mFoodResults.size())||!insideChild(this,findChildView("recipe_card_"+std::to_string(cell)),x,y)) continue;
            mDraggedRecipe=mFoodResults[slot];
            mDragAvatar=gAgent.getID();
            setFocus(true);
            gFocusMgr.setMouseCapture(this);
            return true;
        }
    return LLFloater::handleMouseDown(x,y,mask);
}

bool LLFloaterAurexaRP::handleHover(S32 x,S32 y,MASK mask)
{
    if(mDraggedRecipe<0) return LLFloater::handleHover(x,y,mask);
    auto* target=getChild<LLButton>("serving_drop");
    const bool over=insideChild(this,target,x,y);
    if(over!=mOverServing)
    {
        mOverServing=over;
        target->setToggleState(over);
        target->setLabel(std::string(over?"Release to place serving spot":"Drop recipe to place a spot"));
    }
    return true;
}

bool LLFloaterAurexaRP::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mDraggedRecipe<0) return LLFloater::handleMouseUp(x,y,mask);
    const auto index=mDraggedRecipe;
    const auto avatar=mDragAvatar;
    gFocusMgr.setMouseCapture(nullptr);
    if(avatar!=gAgent.getID()||!AurexaRP::active()) return true;
    const auto& foods=AurexaRP::savedData()["food"];
    if(index>=foods.size()) return true;
    const auto& recipe=foods[index];
    if(insideChild(this,findChildView("serving_drop"),x,y))
    {
        beginServingPick(AurexaRPFood::canonical(recipe));
    }
    else
    {
        mFoodSelection=index;
        getChild<LLScrollListCtrl>("food_rules")->selectByValue(index);
        selectFood();
        renderFoodCards();
    }
    return true;
}

void LLFloaterAurexaRP::onMouseCaptureLost()
{
    mDraggedRecipe=-1;
    mDragAvatar.setNull();
    mOverServing=false;
    auto* target=getChild<LLButton>("serving_drop");
    target->setToggleState(false);
    target->setLabel(std::string("Drop recipe to place a spot"));
    LLFloater::onMouseCaptureLost();
}

void LLFloaterAurexaRP::renderFoodCards()
{
    getChild<LLPanel>("recipe_grid")->setVisible(mFoodGrid);
    getChild<LLScrollListCtrl>("food_rules")->setVisible(!mFoodGrid);
    getChild<LLButton>("food_view")->setLabel(std::string(mFoodGrid?"List":"Cards"));
    const auto& foods=AurexaRP::savedData()["food"];
    for(int cell=0;cell<9;++cell)
    {
        auto* button=getChild<LLButton>("recipe_card_"+std::to_string(cell));
        const int slot=mFoodPage*9+cell;
        const bool present=mFoodGrid&&slot<int(mFoodResults.size());
        button->setVisible(present);
        if(!present) continue;
        const auto& row=foods[mFoodResults[slot]];
        const auto name=row["name"].asString().empty()?row["keyword"].asString():row["name"].asString();
        button->setLabel(utf8str_truncate(name,24));
        button->setImageOverlay(std::string(row["drink"].asBoolean()?"AurexaRPHygiene":"AurexaRPFood"),LLFontGL::LEFT);
        button->setToggleState(mFoodSelection==mFoodResults[slot]);
        button->setToolTip(llformat("%s  ·  +%.0f %s  ·  %.0fs cooldown",name.c_str(),row["food"].asReal(),
            row["drink"].asBoolean()?"Drink":"Food",row["cooldown"].asReal()));
    }
    const int pageSize=mFoodGrid?9:35;
    getChild<LLTextBox>("food_pages")->setText(llformat("%d / %d",mFoodPage+1,std::max(1,(int(mFoodResults.size())+pageSize-1)/pageSize)));
    getChild<LLButton>("food_prev")->setEnabled(mFoodPage>0);
    getChild<LLButton>("food_next")->setEnabled((mFoodPage+1)*pageSize<int(mFoodResults.size()));
}

void LLFloaterAurexaRP::selectFood()
{
    auto* row=getChild<LLScrollListCtrl>("food_rules")->getFirstSelected();
    if(row) mFoodSelection=row->getValue().asInteger();
    if(mFoodSelection<0) return;
    const auto recipe=AurexaRPFood::clean(AurexaRP::savedData()["food"][mFoodSelection]);
    if(recipe.isUndefined()) return;
    for(const auto* field:{"keyword","item","animation","name"})
        getChild<LLLineEditor>("food_"+std::string(field))->setValue(recipe[field]);
    getChild<LLCheckBoxCtrl>("food_drink")->setValue(recipe["drink"]);
    getChild<LLCheckBoxCtrl>("food_favorite")->setValue(recipe["favorite"]);
    getChild<LLComboBox>("food_category")->setValue(recipe["category"]);
    for(const auto& field:foodFields) getChild<LLSpinCtrl>(field.first)->setValue(recipe[field.second]);
}
bool LLFloaterAurexaRP::postBuild(){
 getChild<LLCheckBoxCtrl>("enabled")->setCommitCallback([](LLUICtrl* control,const LLSD&){AurexaRP::setEnabled(control->getValue().asBoolean());});
 getChild<LLButton>("toggle_hud")->setClickedCallback([](LLUICtrl*,const LLSD&){if(AurexaRP::active())LLFloaterReg::showInstance("aurexa_rp_hud");});
 getChild<LLButton>("unlock")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaRPWardrobe::unlockTemporarily();});
 for(const auto& slider:speedSliders)
     getChild<LLUICtrl>(slider.control)->setCommitCallback([slider](LLUICtrl* control,const LLSD&){
         AurexaRP::setInteractionSpeed(slider.kind,slider.activity,control->getValue().asReal());
     });
 getChild<LLButton>("refresh_nearby")->setClickedCallback([this](LLUICtrl*,const LLSD&){refreshObjects();});
 getChild<LLButton>("pick_world")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaRPObjects::beginPick(getChild<LLComboBox>("object_type")->getValue().asString());});
 getChild<LLButton>("assign")->setClickedCallback([this](LLUICtrl*,const LLSD&){const auto id=selected(getChild<LLScrollListCtrl>("nearby"));LLSD effects;const auto type=getChild<LLComboBox>("object_type")->getValue().asString();if(type=="Other"){effects=LLSD::emptyArray();for(int i=0;i<4;++i)effects.append(getChild<LLSpinCtrl>("effect_"+std::to_string(i))->getValue());}AurexaRPObjects::assign(gObjectList.findObject(LLUUID(id)),type,getChild<LLLineEditor>("object_name")->getText(),effects);refreshObjects();});
 getChild<LLButton>("remove")->setClickedCallback([this](LLUICtrl*,const LLSD&){AurexaRPObjects::remove(selected(getChild<LLScrollListCtrl>("assigned")));refreshObjects();});
 getChild<LLButton>("save_object")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(auto* e=assignment(selected(getChild<LLScrollListCtrl>("assigned")))){
 const auto type=getChild<LLComboBox>("object_type")->getValue().asString();if(!AurexaRP::config()["objects"].has(type))return;(*e)["type"]=type;(*e)["name"]=getChild<LLLineEditor>("object_name")->getText().substr(0,80);(*e)["radius"]=std::clamp(getChild<LLSpinCtrl>("radius")->getValue().asReal(),.5,20.);(*e)["duration"]=std::clamp(getChild<LLSpinCtrl>("duration")->getValue().asReal(),1.,300.);(*e)["mode"]=getChild<LLComboBox>("object_mode")->getValue();(*e)["effects"]=AurexaRP::config()["objects"][type];if(type=="Other")for(int i=0;i<4;++i)(*e)["effects"][i]=std::clamp(getChild<LLSpinCtrl>("effect_"+std::to_string(i))->getValue().asReal(),-.25,.25);AurexaRP::save();refreshObjects();}});
 getChild<LLScrollListCtrl>("assigned")->setCommitCallback([this](LLUICtrl*,const LLSD&){selectObject();});
 bindFood();
 getChild<LLButton>("apply_debug")->setClickedCallback([this](LLUICtrl*,const LLSD&){auto values=AurexaRP::stats();for(int i=0;i<AurexaRPStats::Count;++i)values[i]=getChild<LLSpinCtrl>("debug_"+std::to_string(i))->getValue().asReal();AurexaRP::setStats(values);AurexaRP::save();});
 using namespace AurexaRPStats;
 const auto setOption=[](const char* key,const LLSD& value){
     if(!AurexaRP::active()) return;
     AurexaRP::data()["options"][key]=value;
     AurexaRP::save();
 };
 for(const auto& item:std::array<std::pair<const char*,const char*>,7>{{
         {"rp_offline","offline"},{"rp_split","split_drink"},{"rp_energy","energy"},{"rp_chat","chat_warnings"},
         {"rp_sanity_wash","sanity_desaturation"},{"rp_sanity_edges","sanity_vignette"},{"rp_bed_recovery","collapse_requires_rest"}}})
     getChild<LLCheckBoxCtrl>(item.first)->setCommitCallback([key=item.second,setOption](LLUICtrl* control,const LLSD&){
         setOption(key,control->getValue());
     });
 getChild<LLComboBox>("rp_preset")->setCommitCallback([setOption](LLUICtrl* control,const LLSD&){
     setOption("preset",control->getValue());
 });
 for(int i=0;i<4;++i)
     getChild<LLLineEditor>("meter_color_"+std::to_string(i))->setCommitCallback([i](LLUICtrl* control,const LLSD&){
         if(!AurexaRP::active()) return;
         const auto color=control->getValue().asString();
         if(!color.empty()&&(color.size()!=6||color.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos))
         {
             AurexaRP::setStatus("Enter a six-digit meter color, such as 32B7C9.");
             return;
         }
         AurexaRP::data()["options"]["hud_colors"][keys[i]]=color;
         AurexaRP::save();
     });
 getChild<LLButton>("pause_now")->setClickedCallback([setOption](LLUICtrl*,const LLSD&){
     setOption("paused",!AurexaRP::savedData()["options"]["paused"].asBoolean());
 });
 getChild<LLButton>("advance_debug")->setClickedCallback([this](LLUICtrl*,const LLSD&){
     AurexaRP::simulate(getChild<LLSpinCtrl>("debug_seconds")->getValue().asReal());
     for(int i=0;i<Count;++i) getChild<LLSpinCtrl>("debug_"+std::to_string(i))->setValue(AurexaRP::stats()[i]);
 });
 getChild<LLButton>("show_food")->setClickedCallback([this](LLUICtrl*,const LLSD&){
     openFoodLabeler();
 });
 getChild<LLButton>("show_zones")->setClickedCallback([this](LLUICtrl*,const LLSD&){
     getChild<LLTabContainer>("pages")->selectTabByName("rp_zones");
 });
 getChild<LLButton>("rp_party")->setClickedCallback([](LLUICtrl*,const LLSD&){
     if(!AurexaRP::active()){AurexaRP::setStatus("Enable Roleplay Mode before opening Party.");return;}
     auto* party=LLFloaterReg::getTypedInstance<LLFloaterAeloWatchTogether>("aelo_watch_together");
     if(!party) return;
     if(!party->getVisible()) LLFloaterReg::showInstance("aelo_watch_together");
     else party->setFocus(true);
     party->showParty();
 });
 bindZones();
 bindHomeTool();
 getChild<LLComboBox>("object_type")->setValue("Shower");getChild<LLComboBox>("object_mode")->setValue("either");return true;
}

namespace
{
struct HomeRole { const char* key; const char* room; const char* hint; const char* title; };
constexpr std::array<HomeRole, 6> homeRoles{{
    {"Bed", "Bedroom", "bed", "Pick a bed"}, {"Shower", "Bathroom", "shower", "Pick a shower"},
    {"Fridge/Kitchen", "Kitchen", "fridge", "Pick a kitchen object"}, {"TV", "Living room", "tv", "Pick a fun spot"},
    {"Wardrobe", "Closet", "closet", "Pick a closet"}, {"Other", "Custom room", "", "Custom"},
}};
constexpr int guideSteps = 5;
constexpr std::array<std::string_view, 5> fillingNames{"Tiny", "Small", "Medium", "Big", "Feast"};
constexpr std::array<double, 5> fillingValue{5., 12., 24., 39., 60.};
constexpr std::array<const char*, 4> homeBonus{"home_food_comfort", "home_food_healthy", "home_food_fancy", "home_food_spicy"};
}

void LLFloaterAurexaRP::homePage(const char* page)
{
    if (!gSavedSettings.getBOOL("AeloRoleplayHomeTool")) return;
    getChild<LLTabContainer>("pages")->selectTabByName("rp_home_tool");
    const std::string_view current(page);
    for (const auto* card : {"home_guide", "home_assign", "home_room_card", "home_food_card"})
        childSetVisible(card, current == card);
    for (const auto& [button, card] : std::array<std::pair<const char*, const char*>, 3>{{
        {"home_pick", "home_assign"}, {"home_room", "home_room_card"}, {"home_label", "home_food_card"}}})
        getChild<LLButton>(button)->setToggleState(current == card);
    if (current == "home_guide") refreshHomeGuide();
}

void LLFloaterAurexaRP::refreshHomeGuide()
{
    const auto& data = AurexaRP::savedData();
    const int skipped = data["options"]["home_guide_skipped"].asInteger();
    std::array<bool, guideSteps> done{};
    for (int index = 0; index < guideSteps; ++index) done[index] = (skipped & (1 << index)) != 0;
    for (const auto* list : {"objects", "zones"})
        for (const auto& row : llsd::inArray(data[list]))
            for (int index = 0; index < guideSteps; ++index)
                if (row["type"].asString() == homeRoles[index].key) done[index] = true;
    mHomeStep = static_cast<int>(std::find(done.begin(), done.end(), false) - done.begin());
    const auto completed = static_cast<int>(std::count(done.begin(), done.end(), true));
    getChild<LLUICtrl>("home_guide_progress")->setValue(100. * completed / guideSteps);
    const bool active = AurexaRP::active();
    getChild<LLTextBox>("home_guide_step")->setText(std::string(!active ? "Set up your home" :
        mHomeStep == guideSteps ? "Home setup complete" : homeRoles[mHomeStep].title));
    getChild<LLTextBox>("home_guide_hint")->setText(std::string(!active ? "Enable Roleplay Mode above to start." :
        mHomeStep == guideSteps ? "Use Pick or Room to add to your setup. Edit opens your existing objects and rooms." :
        "Pick an object in-world or find a nearby object using the list."));
    getChild<LLButton>("home_guide_pick")->setEnabled(active && mHomeStep < guideSteps);
    getChild<LLButton>("home_guide_skip")->setEnabled(active && mHomeStep < guideSteps);
    getChild<LLButton>("home_restart")->setEnabled(active && skipped != 0);
    getChild<LLComboBox>("home_difficulty")->setValue(data["options"]["preset"].asString());
}

void LLFloaterAurexaRP::homeNearby(bool suggestions)
{
    if (!AurexaRP::active()) return;
    const auto nearby = AurexaRPObjects::nearby();
    auto* list = getChild<LLScrollListCtrl>("home_nearby");
    list->deleteAllItems();
    mHomeSuggestions = LLSD::emptyArray();
    std::array<bool, guideSteps> seen{};
    for (const auto& entry : llsd::inArray(nearby))
    {
        auto name = entry["name"].asString();
        if (name.empty() || name == entry["id"].asString()) continue;
        if (suggestions)
        {
            auto normalized = name;
            LLStringUtil::toLower(normalized);
            int matched = 0;
            for (; matched < guideSteps; ++matched)
                if (!seen[matched] && normalized.find(homeRoles[matched].hint) != std::string::npos) break;
            if (matched == guideSteps) continue;
            seen[matched] = true;
            LLSD candidate = entry;
            candidate["role"] = matched;
            mHomeSuggestions.append(candidate);
            name = std::string(homeRoles[matched].room) + " · " + name;
        }
        LLSD row;
        row["value"] = entry["id"];
        row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = name;
        list->addElement(row);
    }
    childSetVisible("home_starter_apply", suggestions && mHomeSuggestions.size() > 0);
    if (list->getItemCount() == 0) AurexaRP::setStatus("No named nearby objects are ready. Pick in world or try Find nearby again.");
}

void LLFloaterAurexaRP::pickHomeObject(bool guide)
{
    if (!AurexaRP::active()) return;
    const auto handle = getHandle();
    const auto owner = gAgent.getID();
    if (AurexaRPObjectPicker::begin({"Choose a home object", {}, false}, [handle, owner, guide](const AurexaRPObjectPicker::Hit* hit)
        {
            auto* self = dynamic_cast<LLFloaterAurexaRP*>(handle.get());
            if (!self || owner != gAgent.getID() || !AurexaRP::active()) return;
            self->setVisible(true);
            if (hit) self->useHomeObject(hit->object, guide);
        })) setVisible(false);
}

void LLFloaterAurexaRP::useHomeObject(const LLUUID& id, bool guide)
{
    auto* object = gObjectList.findObject(id);
    if (!object || object->isDead() || object->getRegion() != gAgent.getRegion()) return;
    if (guide && mHomeStep < guideSteps)
    {
        const auto& role = homeRoles[mHomeStep];
        if (AurexaRPObjects::assign(object, role.key, AurexaRPObjects::name(object), LLSD(), true))
        {
            AurexaRP::notice(std::string(role.room) + " is ready.");
            refreshHomeGuide();
        }
        return;
    }
    mHomeObject = id;
    getChild<LLTextBox>("home_object_name")->setText(AurexaRPObjects::name(object));
    homePage("home_assign");
}

void LLFloaterAurexaRP::showHomeFood()
{
    if (mFoodLabels.empty()) return;
    const auto& recipe = mFoodLabels.front();
    getChild<LLLineEditor>("home_food_name")->setValue(recipe["name"]);
    const auto category = AurexaRPFood::category(recipe);
    getChild<LLComboBox>("home_food_category")->setValue(category == "alcohol" ? "drinks" : category);
    const double amount = recipe["food"].asReal();
    const auto nearest = std::min_element(fillingValue.begin(), fillingValue.end(), [amount](double a, double b)
        { return std::abs(amount - a) < std::abs(amount - b); });
    getChild<LLUICtrl>("home_food_size")->setValue(static_cast<int>(nearest - fillingValue.begin()));
    for (const auto* name : homeBonus) getChild<LLCheckBoxCtrl>(name)->setValue(false);
    mHomeFoodAdjusted = false;
    homePage("home_food_card");
    fillHomeFood(false);
}

void LLFloaterAurexaRP::fillHomeFood(bool changed)
{
    if (mFoodLabels.empty()) return;
    mHomeFoodAdjusted |= changed;
    const int size = std::clamp(getChild<LLUICtrl>("home_food_size")->getValue().asInteger(), 0, 4);
    getChild<LLTextBox>("home_food_size_name")->setText(std::string(fillingNames[size]));
    const auto values = [this](const char* name) { return getChild<LLCheckBoxCtrl>(name)->getValue().asBoolean(); };
    using namespace AurexaRPStats;
    const auto category = getChild<LLComboBox>("home_food_category")->getValue();
    auto* previous = getChild<LLComboBox>("food_label_category");
    if (mHomeFoodAdjusted)
    {
        previous->setValue(category);
        const bool drink = category.asString() == "drinks";
        const double amount = fillingValue[size];
        getChild<LLUICtrl>("food_label_food")->setValue(drink ? 0. : amount);
        getChild<LLUICtrl>("food_label_drink")->setValue(drink ? amount : (values("home_food_spicy") ? 0. : amount * .15));
        getChild<LLUICtrl>("food_label_sanity")->setValue((values("home_food_comfort") ? 8. : 0.) +
            (values("home_food_fancy") ? 5. : 0.) + (values("home_food_spicy") ? 3. : 0.));
        getChild<LLUICtrl>("food_label_health")->setValue(values("home_food_healthy") ? 5. : 0.);
    }
    for (const auto& [label, field, need] : std::array<std::tuple<const char*, const char*, Need>, 3>{{
        {"home_food_meter_food", "food_label_food", Food}, {"home_food_meter_drink", "food_label_drink", Drink},
        {"home_food_meter_mood", "food_label_sanity", Sanity}}})
        getChild<LLUICtrl>(label)->setValue(clampNeed(AurexaRP::stats()[need] + getChild<LLUICtrl>(field)->getValue().asReal()));
}

void LLFloaterAurexaRP::saveHomeFood(bool eat, bool advanced)
{
    if (mFoodLabels.empty()) return;
    getChild<LLLineEditor>("food_label_name")->setValue(getChild<LLLineEditor>("home_food_name")->getValue());
    if (advanced)
    {
        mHomeSimpleFood = false;
        getChild<LLTabContainer>("pages")->selectTabByName("rp_food");
        showFoodAdvanced(true);
        previewFoodLabel();
        return;
    }
    const auto id = mFoodLabels.front()["world_object"].asUUID();
    const auto before = mFoodLabels.size();
    if (eat) mBatchWorldFood = false;
    commitFoodLabel(true, eat && id.isNull());
    if (eat && id.notNull() && mFoodLabels.size() < before) AurexaRPFood::eatWorldLabel(id);
}

void LLFloaterAurexaRP::bindHomeTool()
{
    auto* tabs = getChild<LLTabContainer>("pages");
    const bool feature = gSavedSettings.getBOOL("AeloRoleplayHomeTool");
    tabs->setTabVisibility(getChild<LLPanel>("rp_home_tool"), feature);
    if (!feature) tabs->selectTabByName("rp_dashboard");
    const auto click = [this](const std::string& name, auto callback)
    {
        getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); });
    };
    click("home_pick", [this] { pickHomeObject(false); });
    click("home_guide_pick", [this] { pickHomeObject(true); });
    click("home_room", [this] { homePage("home_room_card"); });
    click("home_label", [this] { mHomeSimpleFood = true; beginFoodPick(); });
    click("home_edit", [tabs] { tabs->selectTabByName("rp_zones"); });
    click("home_food_inventory", [this] { openFoodLabeler(); });
    click("home_room_cancel", [this] { AurexaRPZones::cancel(); homePage("home_guide"); });
    click("home_assign_back", [this] { mHomeObject.setNull(); homePage("home_guide"); });
    click("home_food_back", [this] { mHomeSimpleFood = false; homePage("home_guide"); });
    click("home_food_more", [this] { saveHomeFood(false, true); });
    click("home_food_save", [this] { saveHomeFood(false, false); });
    click("home_food_save_eat", [this] { saveHomeFood(true, false); });
    click("home_room_here", [this] { if (AurexaRPZones::starter(homeRoles[mHomeRoom].key)) homePage("home_guide"); });
    click("home_food_batch", [this] { mHomeSimpleFood = true; beginFoodPick(true); });
    click("home_food_same", [this] { mHomeSimpleFood = true; beginFoodPick(true, true); });
    click("home_starter", [this] { homeNearby(true); });
    click("home_nearby_refresh", [this] { homeNearby(false); });
    click("home_nearby_choose", [this] { useHomeObject(LLUUID(selected(getChild<LLScrollListCtrl>("home_nearby"))), true); });
    click("home_screen", [] { LLFloaterReg::showInstance("aelo_watch_together"); });
    click("home_pause_lock", [] { AurexaRPWardrobe::unlockTemporarily(); });
    click("home_guide_skip", [this]
    {
        if (!AurexaRP::active() || mHomeStep >= guideSteps) return;
        auto& skipped = AurexaRP::data()["options"]["home_guide_skipped"];
        skipped = skipped.asInteger() | (1 << mHomeStep);
        AurexaRP::save();
        refreshHomeGuide();
    });
    click("home_restart", [this]
    {
        if (!AurexaRP::active()) return;
        AurexaRP::data()["options"].erase("home_guide_skipped");
        AurexaRP::save();
        refreshHomeGuide();
    });
    click("home_starter_apply", [this]
    {
        if (!AurexaRP::active()) return;
        for (const auto& candidate : llsd::inArray(mHomeSuggestions))
        {
            const auto& role = homeRoles[candidate["role"].asInteger()];
            AurexaRPObjects::assign(gObjectList.findObject(candidate["id"].asUUID()), role.key, candidate["name"].asString(), LLSD(), true);
        }
        mHomeSuggestions.clear();
        childSetVisible("home_starter_apply", false);
        refreshHomeGuide();
    });
    for (std::size_t index = 0; index < homeRoles.size(); ++index)
    {
        click("home_action_" + std::to_string(index), [this, index]
        {
            auto* object = gObjectList.findObject(mHomeObject);
            if (object && AurexaRPObjects::assign(object, homeRoles[index].key, AurexaRPObjects::name(object), LLSD(), true)) homePage("home_guide");
        });
        click("home_room_" + std::to_string(index), [this, index]
        {
            mHomeRoom = static_cast<int>(index);
            const auto& role = homeRoles[index];
            if (AurexaRPZones::begin(role.key, role.room, false)) setFocus(false);
        });
    }
    for (const auto* name : homeBonus)
        getChild<LLCheckBoxCtrl>(name)->setCommitCallback([this](LLUICtrl*, const LLSD&) { fillHomeFood(true); });
    for (const auto* name : {"home_food_size", "home_food_category"})
        getChild<LLUICtrl>(name)->setCommitCallback([this](LLUICtrl*, const LLSD&) { fillHomeFood(true); });
    getChild<LLComboBox>("home_difficulty")->setCommitCallback([this](LLUICtrl* control, const LLSD&)
    {
        if (!AurexaRP::active()) return;
        AurexaRP::data()["options"]["preset"] = control->getValue();
        getChild<LLComboBox>("rp_preset")->setValue(control->getValue());
        AurexaRP::save();
    });
}

bool LLFloaterAeloHomeActions::postBuild()
{
    setBackgroundVisible(false);
    for (S32 i = 0; i < 3; ++i)
        getChild<LLButton>("act_" + std::to_string(i))->setClickedCallback([this, i](LLUICtrl*, const LLSD&) { run(i); });
    getChild<LLButton>("home_object_relabel")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const auto object = mObject;
        closeFloater();
        if (auto* label = dynamic_cast<LLFloaterAeloRPLabel*>(LLFloaterReg::showInstance("aelo_rp_label")))
            label->showFor(object);
    });
    return true;
}

void LLFloaterAeloHomeActions::run(S32 index)
{
    const auto& kind = AeloRPLabels::byKey(mKind);
    if (!AurexaRP::active() || mAccount != gAgent.getID() || index < 0 || size_t(index) >= kind.actionCount)
    {
        closeFloater();
        return;
    }
    const std::string id = kind.actions[size_t(index)].id;
    if (id == "outfit") LLFloaterReg::showInstance("appearance");
    else if (id == "screen") LLFloaterReg::showInstance("aelo_watch_together");
    else if (!AurexaRPObjects::enqueue(mAssignment, id == "use" ? -1 : index))
        AurexaRP::setStatus("The object moved or is out of range.");
    closeFloater();
}

void LLFloaterAeloHomeActions::showFor(const LLSD& assignment, S32 x, S32 y)
{
    mAssignment = assignment["id"].asUUID();
    mAccount = gAgent.getID();
    mObject = assignment["object"].asUUID();
    const auto& kind = AeloRPLabels::kindOf(assignment["kind"].asString(), assignment["type"].asString());
    mKind = kind.key;
    mOpened = LLFrameTimer::getElapsedSeconds();
    std::string heading = assignment["name"].asString();
    LLStringUtil::toUpper(heading);
    getChild<LLTextBox>("home_object_focus")->setText(heading);
    // Back to full size first: rows keep their distance from the top.
    constexpr S32 fullHeight = 208;
    if (getRect().getHeight() != fullHeight) reshape(getRect().getWidth(), fullHeight);
    // One row per action; while something runs, timed ones line up next.
    S32 bottom = 0;
    for (S32 i = 0; i < 3; ++i)
    {
        auto* button = getChild<LLButton>("act_" + std::to_string(i));
        const bool shown = size_t(i) < kind.actionCount;
        button->setVisible(shown);
        if (!shown) continue;
        const auto& action = kind.actions[size_t(i)];
        const bool queues = AurexaRPObjects::busy() && action.seconds > 0;
        button->setToolTip(std::string(queues ? "Do this next" : action.verb));
        bottom = button->getRect().mBottom;
    }
    auto* relabel = getChild<LLButton>("home_object_relabel");
    const S32 rowHeight = relabel->getRect().getHeight();
    relabel->setShape(LLRect(8, bottom - 6, 212, bottom - 6 - rowHeight));
    // Trim the unused space under the last row.
    const S32 unused = relabel->getRect().mBottom - 6;
    if (unused > 0) reshape(getRect().getWidth(), fullHeight - unused);
    AurexaRPObjects::focus(mObject);
    if (gFloaterView)
    {
        // Beside the object, on the side with room, like the mockup.
        const auto rect = gFloaterView->getLocalRect();
        const auto width = getRect().getWidth(), h = getRect().getHeight();
        const S32 left = x - width - 24 >= 8 ? x - width - 24 : x + 24;
        setOrigin(llclamp(left, 8, llmax(8, rect.getWidth() - width - 8)),
            llclamp(y - h / 2, 8, llmax(8, rect.getHeight() - h - 8)));
    }
    getChild<LLButton>("act_0")->setFocus(true);
}

void LLFloaterAeloHomeActions::draw()
{
    // Walk away or lose the object and the menu goes with it.
    auto* object = gObjectList.findObject(mObject);
    if (!AurexaRP::active() || !object || object->isDead() ||
        (object->getPositionGlobal() - gAgent.getPositionGlobal()).length() > 24.)
    {
        doOnIdleOneTime([] { if (auto* menu = LLFloaterReg::findInstance("aelo_rp_home_actions")) menu->closeFloater(); });
        return;
    }
    const auto c = AeloRPDraw::colors();
    const auto& kind = AeloRPLabels::byKey(mKind);
    AeloRPDraw::card(getLocalRect(), false, 14.f);
    for (S32 i = 0; i < 3; ++i)
        AeloRPDraw::wash(this, getChild<LLButton>("act_" + std::to_string(i)), false, 10.f);
    AeloRPDraw::wash(this, getChild<LLButton>("home_object_relabel"), false, 10.f);
    LLFloater::draw();
    for (S32 i = 0; i < 3; ++i)
    {
        auto* button = getChild<LLButton>("act_" + std::to_string(i));
        if (!button->getVisible() || size_t(i) >= kind.actionCount) continue;
        const auto& action = kind.actions[size_t(i)];
        const auto& box = button->getRect();
        const bool queues = AurexaRPObjects::busy() && action.seconds > 0;
        const std::string verb = queues ? std::string("Next: ") + action.verb : std::string(action.verb);
        const S32 gainWidth = *action.gain ? AeloRPDraw::textWidth(action.gain, true) + 8 : 0;
        AeloRPDraw::text(verb, box.mLeft + 12, box.getCenterY(), c.text, false, box.getWidth() - 24 - gainWidth, 0, false);
        if (gainWidth) AeloRPDraw::text(action.gain, box.mRight - 12, box.getCenterY(), c.good, true, gainWidth, 2);
    }
    const auto& relabel = getChild<LLButton>("home_object_relabel")->getRect();
    AeloRPDraw::text("Rename or relabel", relabel.mLeft + 12, relabel.getCenterY(), c.muted, false,
        relabel.getWidth() - 24, 0, false);
}

void LLFloaterAurexaRP::bindFood()
{
    bindFoodLabeler();
    const auto getIndex=[this](){return mFoodSelection;};
    const auto editor=[this](){
        LLSD recipe;
        for(const auto* field:{"keyword","item","animation","name"})
            recipe[field]=getChild<LLLineEditor>("food_"+std::string(field))->getText();
        for(const auto& field:foodFields) recipe[field.second]=getChild<LLSpinCtrl>(field.first)->getValue();
        recipe["drink"]=getChild<LLCheckBoxCtrl>("food_drink")->getValue();
        recipe["favorite"]=getChild<LLCheckBoxCtrl>("food_favorite")->getValue();
        recipe["category"]=getChild<LLComboBox>("food_category")->getValue();
        return AurexaRPFood::clean(recipe);
    };
    for(const auto* control:{"food_search","food_favorites","food_sort","filter_category"})
        getChild<LLUICtrl>(control)->setCommitCallback([this](LLUICtrl*,const LLSD&){mFoodPage=0;refreshFood();});
    getChild<LLLineEditor>("food_search")->setKeystrokeCallback([](LLLineEditor*,void* data){
        static_cast<LLFloaterAurexaRP*>(data)->mFoodSearchAt=LLFrameTimer::getElapsedSeconds()+.2;
    },this);
    getChild<LLScrollListCtrl>("food_rules")->setCommitCallback([this](LLUICtrl*,const LLSD&){selectFood();});
    getChild<LLButton>("food_view")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        mFoodGrid=!mFoodGrid;
        mFoodPage=0;
        refreshFood();
    });
    getChild<LLButton>("food_prev")->setClickedCallback([this](LLUICtrl*,const LLSD&){--mFoodPage;refreshFood();});
    getChild<LLButton>("food_next")->setClickedCallback([this](LLUICtrl*,const LLSD&){++mFoodPage;refreshFood();});
    for(int i=0;i<9;++i)
        getChild<LLButton>("recipe_card_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){
            const int slot=mFoodPage*9+i;
            if(slot>=int(mFoodResults.size())) return;
            mFoodSelection=mFoodResults[slot];
            getChild<LLScrollListCtrl>("food_rules")->selectByValue(mFoodSelection);
            selectFood();
            renderFoodCards();
        });
    getChild<LLButton>("consume")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        if(!AurexaRPFood::consume(getChild<LLComboBox>("foods_worn")->getValue().asUUID(),true))
            AurexaRP::setStatus("Choose an eligible worn item. Check cooldown and simulation pause.");
    });
    getChild<LLButton>("save_food")->setClickedCallback([this,getIndex,editor](LLUICtrl*,const LLSD&){
        if(!AurexaRP::active()) return;
        auto list=AurexaRP::savedData()["food"];
        auto recipe=editor();
        if(recipe.isUndefined()){AurexaRP::setStatus("Enter a keyword or choose an inventory item.");return;}
        const auto id=AurexaRPFood::canonical(recipe);
        int index=getIndex();
        if(index<0) index=int(list.size());
        else if(list[index]["world_object"].asUUID().notNull())
        {
            AurexaRP::setStatus("Use Edit selected library label to change a world food.");
            queueWorldFood(list[index]);
            return;
        }
        else if(list[index].has("original")&&recipe["item"]==list[index]["item"])
        {
            recipe["original"]=list[index]["original"];
            if(list[index].has("asset")) recipe["asset"]=list[index]["asset"];
        }
        if(index>=2000){AurexaRP::setStatus("Your library can hold 2,000 recipes.");return;}
        for(int i=0;i<list.size();++i)
            if(i!=index&&AurexaRPFood::canonical(list[i])==id){AurexaRP::setStatus("A matching recipe already exists.");return;}
        list[index]=recipe;
        AurexaRP::data()["food"]=list;
        AurexaRP::save();
        mFoodSelection=index;
        refreshFood();
    });
    getChild<LLButton>("new_food")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        mFoodSelection=-1;
        getChild<LLScrollListCtrl>("food_rules")->deselectAllItems();
        renderFoodCards();
        for(const auto* field:{"keyword","item","animation","name"})
            getChild<LLLineEditor>("food_"+std::string(field))->setValue("");
        getChild<LLCheckBoxCtrl>("food_drink")->setValue(false);
        getChild<LLCheckBoxCtrl>("food_favorite")->setValue(false);
    });
    getChild<LLButton>("remove_food")->setClickedCallback([this,getIndex](LLUICtrl*,const LLSD&){
        const int index=getIndex();
        if(!AurexaRP::active()||index<0||index>=AurexaRP::savedData()["food"].size()) return;
        mDeletedFood=AurexaRP::savedData()["food"][index];
        mFoodUndoUntil=LLFrameTimer::getElapsedSeconds()+10.;
        AurexaRP::setStatus("Recipe deleted. Use Undo delete in Food Labeler.");
        AurexaRP::data()["food"].erase(index);
        mFoodSelection=-1;
        AurexaRP::save();
        refreshFood();
    });
    getChild<LLButton>("food_preview")->setClickedCallback([editor](LLUICtrl*,const LLSD&){
        const auto recipe=editor();
        if(recipe.isUndefined()) return;
        AurexaRP::setStatus(llformat("Food %+.0f  ·  Drink %+.0f  ·  Health %+.0f  ·  Sanity %+.0f  ·  Hygiene %+.0f  ·  Energy %+.0f",
            recipe[recipe["drink"].asBoolean()?"secondary":"food"].asReal(),
            recipe[recipe["drink"].asBoolean()?"food":"secondary"].asReal(),recipe["health"].asReal(),
            recipe["sanity"].asReal(),recipe["hygiene"].asReal(),recipe["energy"].asReal()));
    });
    const auto learn=[this](const LLUUID& id,const std::string& name){
        mFoodSelection=-1;
        getChild<LLScrollListCtrl>("food_rules")->deselectAllItems();
        renderFoodCards();
        getChild<LLLineEditor>("food_item")->setValue(id.notNull()?id.asString():"");
        getChild<LLLineEditor>("food_name")->setValue(name);
        getChild<LLLineEditor>("food_keyword")->setValue(name);
        AurexaRP::setStatus("Review the effects and save this recipe.");
    };
    getChild<LLButton>("learn_food")->setClickedCallback([this,learn](LLUICtrl*,const LLSD&){
        auto* choices=getChild<LLComboBox>("learn_choices");
        if(choices->getCurrentIndex()>=0) learn(choices->getValue().asUUID(),choices->getSimple());
        else AurexaRP::setStatus("Wear or hold an item and select it from the list.");
    });
    getChild<LLButton>("food_inventory")->setClickedCallback([learn](LLUICtrl*,const LLSD&){
        auto* inventory=LLInventoryPanel::getActiveInventoryPanel(false);
        const auto ids=inventory?inventory->getSelectedItems():LLInventoryPanel::selected_items_t();
        const auto* model=ids.size()==1?dynamic_cast<LLFolderViewModelItemInventory*>((*ids.begin())->getViewModelItem()):nullptr;
        if(model)
            if(auto* item=gInventory.getItem(model->getUUID()))
            {
                learn(item->getLinkedUUID(),item->getName());
                return;
            }
        AurexaRP::setStatus("Select one inventory item before using this button.");
    });
    getChild<LLButton>("zone_serving")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        getChild<LLTabContainer>("pages")->selectTabByName("rp_food");
        showFoodAdvanced(true);
        AurexaRP::setStatus("Stand in a Kitchen zone, select a recipe and use the serving controls at the bottom.");
    });
    getChild<LLButton>("serving_drop")->setClickedCallback([](LLUICtrl*,const LLSD&){
        AurexaRP::setStatus("Drag a recipe card here while standing in the Kitchen zone.");
    });
    getChild<LLButton>("food_category_spot")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto category=getChild<LLComboBox>("filter_category")->getValue().asString();
        if(category.empty()||category=="all")
            AurexaRP::setStatus("Choose a category in the library and stand inside a Kitchen zone.");
        else beginServingPick("category:"+category);
    });
    getChild<LLButton>("food_add_spot")->setClickedCallback([this,getIndex](LLUICtrl*,const LLSD&){
        const int index=getIndex();
        beginServingPick(index<0?std::string():AurexaRPFood::canonical(AurexaRP::savedData()["food"][index]));
    });
    getChild<LLButton>("food_serve")->setClickedCallback([this,getIndex](LLUICtrl*,const LLSD&){
        const auto id=getChild<LLComboBox>("serving_choices")->getValue().asUUID();
        for(const auto& spot:llsd::inArray(AurexaRPZones::servingSpots(true)))
            if(spot["id"].asUUID()==id)
            {
                auto key=spot["recipe"].asString();
                if(key.rfind("category:",0)==0)
                {
                    const auto index=getIndex();
                    const auto row=index>=0?AurexaRP::savedData()["food"][index]:LLSD();
                    if(index<0||"category:"+AurexaRPFood::category(row)!=key)
                    {AurexaRP::setStatus("Select a recipe in this serving spot’s category first.");return;}
                    key=AurexaRPFood::canonical(row);
                }
                if(AurexaRPFood::serveLocal(key)) AurexaRP::setStatus("Serving enjoyed.");
                return;
            }
        AurexaRP::setStatus("Move closer to the serving spot.");
    });
    getChild<LLButton>("food_remove_spot")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto id=getChild<LLComboBox>("serving_choices")->getValue().asUUID();
        if(id.notNull()) AurexaRPZones::setServingSpot("","",id);
    });
    getChild<LLButton>("import_food")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto avatar=gAgent.getID();
        const auto handle=getHandle();
        LLFilePickerReplyThread::startPicker([avatar,handle](const auto& files,auto,auto){
            auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
            if(files.empty()||!main||!worker||gAgent.getID()!=avatar) return;
            const auto path=files.front();
            main->postTo(worker,[path](){return AurexaRP::readJSON(path,1024*1024);},[avatar,handle](const LLSD& raw){
                if(gAgent.getID()!=avatar||!AurexaRP::active()) return;
                const auto rows=raw.isArray()?raw:raw["recipes"];
                if(!rows.isArray()||rows.size()>2000){AurexaRP::setStatus("Choose a food pack with at most 2,000 recipes.");return;}
                auto foods=AurexaRP::savedData()["food"];
                std::set<std::string> ids;
                for(const auto& recipe:llsd::inArray(foods)) ids.insert(AurexaRPFood::canonical(recipe));
                int added=0;
                for(const auto& row:llsd::inArray(rows))
                {
                    const auto recipe=AurexaRPFood::clean(AurexaRPFood::portable(row));
                    if(recipe.isUndefined()){AurexaRP::setStatus("Invalid recipe. The library was kept.");return;}
                    if(ids.insert(AurexaRPFood::canonical(recipe)).second)
                    {
                        if(foods.size()>=2000){AurexaRP::setStatus("Import would exceed the library limit.");return;}
                        foods.append(recipe);
                        ++added;
                    }
                }
                AurexaRP::data()["food"]=foods;
                AurexaRP::save();
                AurexaRP::setStatus(llformat("Imported %d recipes. Existing matches were kept.",added));
                if(auto* self=dynamic_cast<LLFloaterAurexaRP*>(handle.get())) self->refreshFood();
            });
        },LLFilePicker::FFLOAD_ALL,false);
    });
    getChild<LLButton>("export_food")->setClickedCallback([](LLUICtrl*,const LLSD&){
        if(!AurexaRP::active()) return;
        LLSD pack;
        pack["version"]=1;
        pack["recipes"]=LLSD::emptyArray();
        for(const auto& row:llsd::inArray(AurexaRP::savedData()["food"]))
        {
            const auto recipe=AurexaRPFood::portable(row);
            if(!recipe["keyword"].asString().empty()) pack["recipes"].append(recipe);
        }
        const auto avatar=gAgent.getID();
        LLFilePickerReplyThread::startPicker([avatar,payload=boost::json::serialize(LlsdToJson(pack))](const auto& files,auto,auto){
            auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
            if(files.empty()||!main||!worker||gAgent.getID()!=avatar) return;
            const auto path=files.front();
            main->postTo(worker,[path,payload](){return AurexaRP::writeJSONText(path,payload);},[avatar](bool ok){
                if(gAgent.getID()==avatar) AurexaRP::setStatus(ok?"Recipe pack exported.":"Could not write the recipe pack.");
            });
        },LLFilePicker::FFSAVE_ALL,"aelo-food.json");
    });
}

namespace {
constexpr std::array<const char*,5> wizardTypes{{"Wardrobe","Fridge/Kitchen","Shower","Bed","TV"}};
int zoneIndex(const std::string& key)
{
    const auto& zones=AurexaRP::savedData()["zones"];
    for(int i=0;i<zones.size();++i)
        if(zones[i]["id"].asString()==key) return i;
    return -1;
}
}

void LLFloaterAurexaRP::refreshZones()
{
    auto* list=getChild<LLScrollListCtrl>("zone_list");
    const auto keep=selected(list);
    const auto& zones=AurexaRP::savedData()["zones"];
    list->deleteAllItems();
    for(const auto& zone:llsd::inArray(zones))
    {
        LLSD row;
        row["value"]=zone["id"];
        row["columns"][0]["column"]="name";
        row["columns"][0]["value"]=zone["name"];
        row["columns"][1]["column"]="type";
        row["columns"][1]["value"]=zone["type"];
        row["columns"][2]["column"]="enabled";
        row["columns"][2]["value"]=zone["enabled"].asBoolean()?"Enabled":"Paused";
        list->addElement(row);
    }
    list->selectByValue(keep);
    for(int i=0;i<int(wizardTypes.size());++i)
    {
        bool done=false;
        for(const auto& zone:llsd::inArray(zones))
            if(zone["type"].asString()==wizardTypes[i]){done=true;break;}
        getChild<LLButton>("setup_place_"+std::to_string(i))->setLabel(std::string(done?"Add another":"Place starter here"));
    }
}

void LLFloaterAurexaRP::selectZone()
{
    using namespace AurexaRPStats;
    const auto index=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
    if(index<0) return;
    const auto& zone=AurexaRP::savedData()["zones"][index];
    getChild<LLComboBox>("zone_type")->setValue(zone["type"]);
    getChild<LLLineEditor>("zone_name")->setValue(zone["name"]);
    getChild<LLLineEditor>("zone_color")->setValue(zone["color"]);
    getChild<LLCheckBoxCtrl>("zone_enabled")->setValue(zone["enabled"]);
    getChild<LLComboBox>("zone_activation")->setValue(zone["activation"].isDefined()?zone["activation"]:LLSD("presence"));
    for(const auto& field:std::array<std::pair<const char*,double>,5>{{
         {"height",3.},{"duration",12.},{"cooldown",60.},{"strength",1.},{"priority",0.}}})
        getChild<LLSpinCtrl>("zone_"+std::string(field.first))->setValue(zone[field.first].isDefined()?zone[field.first]:LLSD(field.second));
    for(int i=0;i<Count;++i)
        getChild<LLSpinCtrl>("zone_effect_"+std::to_string(i))->setValue(zone["effects"][keys[i]].asReal());
}

void LLFloaterAurexaRP::bindZones()
{
    using namespace AurexaRPStats;
    const auto setZone=[this](const std::function<bool(LLSD&)>& change){
        if(!AurexaRP::active()) return;
        const auto index=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
        if(index<0){AurexaRP::setStatus("Select a zone first.");return;}
        auto zone=AurexaRP::savedData()["zones"][index];
        if(!change(zone)) return;
        AurexaRP::data()["zones"][index]=zone;
        AurexaRP::save();
        refreshZones();
        selectZone();
    };
    getChild<LLScrollListCtrl>("zone_list")->setCommitCallback([this](LLUICtrl*,const LLSD&){selectZone();});
    getChild<LLComboBox>("zone_type")->setValue("Wardrobe");
    getChild<LLComboBox>("zone_edit_mode")->setValue("move");
    for(bool polygon:{false,true})
        getChild<LLButton>(polygon?"draw_polygon":"draw_box")->setClickedCallback([this,polygon](LLUICtrl*,const LLSD&){
            if(AurexaRPZones::begin(getChild<LLComboBox>("zone_type")->getValue().asString(),
                                   getChild<LLLineEditor>("zone_name")->getText(),polygon)) setFocus(false);
            else AurexaRP::setStatus("Enable Roleplay and wait for your current parcel to load.");
        });
    getChild<LLButton>("zone_camera")->setClickedCallback([](LLUICtrl*,const LLSD&){
        // The top view is now the build mode: roof off, floors and room tools.
        if(AeloRPBuild::active()) AeloRPBuild::end();
        else { AeloRPBuild::begin(); if(!AeloRPBuild::active()) AurexaRP::setStatus("Enable Roleplay outside mouselook to use the top view."); }
    });
    getChild<LLButton>("zone_world_edit")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto i=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
        if(i<0||!AurexaRPZones::beginEdit(AurexaRP::savedData()["zones"][i],
                   getChild<LLComboBox>("zone_edit_mode")->getValue().asString()))
            AurexaRP::setStatus("Select a zone in your current parcel to edit it on the grid.");
        else setFocus(false);
    });
    getChild<LLButton>("finish_polygon")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaRPZones::finish();});
    getChild<LLButton>("cancel_zone")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaRPZones::cancel();});
    getChild<LLCheckBoxCtrl>("zone_outline")->setCommitCallback([](LLUICtrl* control,const LLSD&){
        if(!AurexaRP::active()) return;
        AurexaRP::data()["options"]["show_zones"]=control->getValue();
        AurexaRP::save();
    });
    getChild<LLButton>("zone_save")->setClickedCallback([this,setZone](LLUICtrl*,const LLSD&){
        setZone([this](LLSD& zone){
            const auto value=[this](const char* field){return getChild<LLSpinCtrl>(field)->getValue().asReal();};
            const auto x=value("zone_x"),y=value("zone_y"),z=value("zone_z"),angle=value("zone_yaw"),scale=value("zone_scale");
            const auto color=getChild<LLLineEditor>("zone_color")->getText();
            if(!color.empty()&&(color.size()!=6||color.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos))
            {AurexaRP::setStatus("Use a six-digit zone color or leave the field blank.");return false;}
            if((x||y||z||angle||scale!=1.)&&!AurexaRPZones::transform(zone,x,y,z,angle,scale))
            {AurexaRP::setStatus("That transform cannot be applied in this parcel.");return false;}
            const auto title=getChild<LLLineEditor>("zone_name")->getText();
            zone["type"]=getChild<LLComboBox>("zone_type")->getValue();
            zone["name"]=title.empty()?zone["type"].asString():title.substr(0,80);
            zone["color"]=color;
            zone["enabled"]=getChild<LLCheckBoxCtrl>("zone_enabled")->getValue();
            zone["activation"]=getChild<LLComboBox>("zone_activation")->getValue();
            for(const auto* field:{"height","duration","cooldown","strength","priority"})
                zone[field]=value(("zone_"+std::string(field)).c_str());
            if(zone["type"].asString()=="Other")
                for(int i=0;i<Count;++i)
                    zone["effects"][keys[i]]=getChild<LLSpinCtrl>("zone_effect_"+std::to_string(i))->getValue();
            else zone.erase("effects");
            for(const auto* field:{"zone_x","zone_y","zone_z","zone_yaw"}) getChild<LLSpinCtrl>(field)->setValue(0.);
            getChild<LLSpinCtrl>("zone_scale")->setValue(1.);
            return true;
        });
    });
    for(bool anchor:{false,true})
        getChild<LLButton>(anchor?"zone_anchor":"zone_assign")->setClickedCallback([this,anchor,setZone](LLUICtrl*,const LLSD&){
            const auto id=selected(getChild<LLScrollListCtrl>("zone_list"));
            if(zoneIndex(id)<0){AurexaRP::setStatus("Select a zone first.");return;}
            const auto handle=getHandle();
            if(AurexaRPObjectPicker::begin({anchor?"Pick zone anchor":"Pick zone object",{},!anchor},
                [handle,anchor,id,setZone](const AurexaRPObjectPicker::Hit* hit){
                    auto* self=dynamic_cast<LLFloaterAurexaRP*>(handle.get());
                    if(!self||!AurexaRP::active()) return;
                    self->setVisible(true);
                    if(!hit||selected(self->getChild<LLScrollListCtrl>("zone_list"))!=id) return;
                    setZone([anchor,hit](LLSD& zone){
                        if(AurexaRPZones::assign(zone,hit->object,anchor)) return true;
                        AurexaRP::setStatus("Pick a world object inside the selected zone.");
                        return false;
                    });
                }))
                setVisible(false);
        });
    getChild<LLButton>("zone_unanchor")->setClickedCallback([setZone](LLUICtrl*,const LLSD&){
        setZone([](LLSD& zone){
            AurexaRPZones::transform(zone,0,0,0,0,1.);
            zone.erase("anchor");
            zone.erase("anchor_origin");
            return true;
        });
    });
    getChild<LLButton>("zone_duplicate")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto i=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
        if(i>=0&&!AurexaRPZones::importZone(AurexaRPZones::portable(AurexaRP::savedData()["zones"][i])))
            AurexaRP::setStatus("This zone could not be placed at your avatar.");
    });
    getChild<LLButton>("zone_delete")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto i=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
        if(!AurexaRP::active()||i<0) return;
        AurexaRP::data()["zones"].erase(i);
        AurexaRP::save();
        refreshZones();
    });
    getChild<LLButton>("zone_import")->setClickedCallback([](LLUICtrl*,const LLSD&){
        const auto avatar=gAgent.getID();
        LLFilePickerReplyThread::startPicker([avatar](const auto& files,auto,auto){
            auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
            if(files.empty()||!main||!worker||gAgent.getID()!=avatar) return;
            const auto path=files.front();
            main->postTo(worker,[path](){return AurexaRP::readJSON(path,32*1024);},[avatar](const LLSD& recipe){
                if(gAgent.getID()!=avatar||!AurexaRP::active()) return;
                if(recipe["version"].asInteger()!=1||!AurexaRPZones::importZone(recipe["zone"]))
                    AurexaRP::setStatus("The selected zone recipe could not be imported here.");
            });
        },LLFilePicker::FFLOAD_ALL,false);
    });
    getChild<LLButton>("zone_export")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto i=zoneIndex(selected(getChild<LLScrollListCtrl>("zone_list")));
        if(i<0) return;
        LLSD recipe;
        recipe["version"]=1;
        recipe["zone"]=AurexaRPZones::portable(AurexaRP::savedData()["zones"][i]);
        const auto avatar=gAgent.getID();
        LLFilePickerReplyThread::startPicker([avatar,payload=boost::json::serialize(LlsdToJson(recipe))](const auto& files,auto,auto){
            auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
            if(files.empty()||!main||!worker||gAgent.getID()!=avatar) return;
            const auto path=files.front();
            main->postTo(worker,[path,payload](){return AurexaRP::writeJSONText(path,payload);},[avatar](bool ok){
                if(gAgent.getID()==avatar) AurexaRP::setStatus(ok?"Zone recipe exported.":"Could not write the zone recipe.");
            });
        },LLFilePicker::FFSAVE_ALL,"aelo-zone.json");
    });
    for(int i=0;i<int(wizardTypes.size());++i)
    {
        getChild<LLButton>("setup_draw_"+std::to_string(i))->setClickedCallback([this,i](LLUICtrl*,const LLSD&){
            getChild<LLTabContainer>("pages")->selectTabByName("rp_zones");
            getChild<LLComboBox>("zone_type")->setValue(wizardTypes[i]);
            getChild<LLLineEditor>("zone_name")->setValue(wizardTypes[i]);
            if(AurexaRPZones::begin(wizardTypes[i],"",false)) setFocus(false);
        });
        getChild<LLButton>("setup_place_"+std::to_string(i))->setClickedCallback([i](LLUICtrl*,const LLSD&){
            if(!AurexaRPZones::starter(wizardTypes[i])) AurexaRP::setStatus("Stand in an open area of your parcel to place this zone.");
        });
    }
    getChild<LLCheckBoxCtrl>("rp_cloud")->setCommitCallback([](LLUICtrl* control,const LLSD&){
        AurexaRP::cloudConsent(control->getValue().asBoolean());
    });
    getChild<LLButton>("cloud_restore")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaRP::restoreCloud();});
    getChild<LLButton>("cloud_delete")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaRP::deleteCloud();});
    getChild<LLButton>("cloud_place")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto* list=getChild<LLComboBox>("cloud_templates");
        if(list->getCurrentIndex()<0) return;
        const auto index=list->getValue().asInteger();
        if(!AurexaRPZones::importZone(AurexaRP::savedData()["zone_templates"][index]))
            AurexaRP::setStatus("Stand in an open area of your parcel to place this template.");
    });
    getChild<LLButton>("studio_preview")->setClickedCallback([](LLUICtrl*,const LLSD&){
        if(!AurexaRPZones::studio(false)) AurexaRP::setStatus("Move to an open spot with room for the Studio Apartment layout.");
    });
    getChild<LLButton>("studio_apply")->setClickedCallback([](LLUICtrl*,const LLSD&){
        if(!AurexaRPZones::studio(true)) AurexaRP::setStatus("Preview the Studio Apartment layout in this parcel first.");
    });
    getChild<LLButton>("setup_done")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        AurexaRPZones::cancel();
        if(AurexaRP::active()){AurexaRP::data()["options"]["setup_complete"]=true;AurexaRP::save();}
        getChild<LLTabContainer>("pages")->selectTabByName("rp_dashboard");
    });
}

void LLFloaterAurexaRP::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    for(const auto& slider:speedSliders)
        getChild<LLUICtrl>(slider.control)->setValue(AurexaRP::interactionSpeed(slider.kind,slider.activity));
    resetFoodLabelAccount();
    mFoodSelection=-1;
    refreshObjects();
    refreshFood();
    refreshZones();
    mNext=0.;
    mOptionsLoaded=false;
}

void LLFloaterAurexaRP::draw()
{
    using namespace AurexaRPStats;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    resetFoodLabelAccount();
    getChild<LLButton>("food_label_drop")->setToggleState(now<mFoodDropHighlight);
    getChild<LLButton>("food_quick_drop")->setToggleState(now<mFoodDropHighlight);
    childSetVisible("food_label_undo",now<mFoodUndoUntil);
    if(mFoodSearchAt>0.&&now>=mFoodSearchAt){mFoodSearchAt=0.;mFoodPage=0;refreshFood();}
    if(now>=mNext)
    {
        mNext=now+1.;
        const bool active=AurexaRP::active();
        if (getChild<LLPanel>("home_guide")->isInVisibleChain()) refreshHomeGuide();
        if(active&&getChild<LLPanel>("food_quick")->isInVisibleChain()) refreshQuickChoices(false);
        if(active&&getChild<LLScrollListCtrl>("food_history")->isInVisibleChain()
            && mFoodHistory!=AurexaRPFood::worldHistory()) refreshFoodHistory();
        getChild<LLTextBox>("status")->setText(AurexaRP::status());
        getChild<LLCheckBoxCtrl>("enabled")->setValue(AurexaRP::enabled());
        getChild<LLButton>("pause_now")->setEnabled(active);
        getChild<LLButton>("pause_now")->setLabel(std::string(AurexaRP::savedData()["options"]["paused"].asBoolean()?
                                                           "Resume simulation":"Pause simulation"));
        getChild<LLTextBox>("drain_sources")->setText(active?AurexaRP::healthBreakdown():"Enable Roleplay Mode to see your needs.");
        for(int i=0;i<Count;++i)
        {
            auto* meter=getChild<LLTextBox>("overview_"+std::to_string(i));
            meter->setText(i==Energy&&!AurexaRP::energyEnabled()?"Energy · off":
                llformat("%s  ·  %.0f%%",labels[i],AurexaRP::stats()[i]));
        }
        if(active&&!mOptionsLoaded)
        {
            mOptionsLoaded=true;
            refreshObjects();
            refreshFood();
            refreshZones();
            const auto options=AurexaRP::savedData()["options"];
            for(const auto* key:{"food_eat_click","food_labels","food_trash_default"})
                getChild<LLCheckBoxCtrl>(key)->setValue(options.has(key)?options[key]:LLSD(true));
            getChild<LLSpinCtrl>("food_range")->setValue(options.has("food_range")?options["food_range"]:LLSD(3.));
            getChild<LLSpinCtrl>("food_label_range")->setValue(options.has("food_label_range")?options["food_label_range"]:LLSD(12.));
            getChild<LLComboBox>("rp_preset")->setValue(options["preset"].isDefined()?options["preset"]:LLSD("standard"));
            getChild<LLCheckBoxCtrl>("rp_offline")->setValue(options["offline"]);
            getChild<LLCheckBoxCtrl>("rp_split")->setValue(options["split_drink"]);
            getChild<LLCheckBoxCtrl>("rp_energy")->setValue(options["energy"]);
            getChild<LLCheckBoxCtrl>("rp_chat")->setValue(options["chat_warnings"]);
            getChild<LLCheckBoxCtrl>("rp_sanity_wash")->setValue(options["sanity_desaturation"]);
            getChild<LLCheckBoxCtrl>("rp_sanity_edges")->setValue(options["sanity_vignette"]);
            getChild<LLCheckBoxCtrl>("rp_bed_recovery")->setValue(options.has("collapse_requires_rest")?
                options["collapse_requires_rest"]:AurexaRP::config()["collapse_requires_rest"]);
            getChild<LLCheckBoxCtrl>("zone_outline")->setValue(options["show_zones"]);
            for(int i=0;i<4;++i)
                getChild<LLLineEditor>("meter_color_"+std::to_string(i))->setValue(options["hud_colors"][keys[i]]);
            for(int i=0;i<Count;++i)
                getChild<LLSpinCtrl>("debug_"+std::to_string(i))->setValue(AurexaRP::stats()[i]);
        }
        getChild<LLCheckBoxCtrl>("rp_cloud")->setValue(AurexaRP::savedData()["options"]["cloud"]);
        const auto& templates=AurexaRP::savedData()["zone_templates"];
        if(templates!=mTemplates)
        {
            mTemplates=templates;
            auto* list=getChild<LLComboBox>("cloud_templates");
            list->removeall();
            for(int i=0;i<templates.size()&&i<128;++i)
                list->add(templates[i]["name"].asString(),LLSD(i));
        }
        const auto& zones=AurexaRP::savedData()["zones"];
        if(zones!=mZoneSnapshot){mZoneSnapshot=zones;refreshZones();}
        auto* list=getChild<LLComboBox>("foods_worn");
        const auto old=list->getValue();
        list->removeall();
        for(const auto& row:llsd::inArray(AurexaRPFood::candidates())) list->add(row["name"].asString(),row["id"]);
        list->setValue(old);
        const auto learnable=AurexaRPFood::learnable();
        for(const auto* control:{"learn_choices","food_label_worn_choice"})
        {
            auto* learn=getChild<LLComboBox>(control);
            const auto selection=learn->getValue();
            learn->removeall();
            for(const auto& row:llsd::inArray(learnable)) learn->add(row["name"].asString(),row["item"]);
            learn->setValue(selection);
        }
        auto* serve=getChild<LLComboBox>("serving_choices");
        const auto chosen=serve->getValue();
        serve->removeall();
        for(const auto& spot:llsd::inArray(AurexaRPZones::servingSpots(false)))
            serve->add(spot["name"].asString(),spot["id"]);
        serve->setValue(chosen);
    }
    LLFloater::draw();
    if(auto* graph=findChildView("history_graph");graph&&graph->isInVisibleChain())
    {
        LLRect bounds;
        graph->localRectToOtherView(graph->getLocalRect(),&bounds,this);
        const auto& colors=AurexaThemePalette::current();
        gl_rect_2d(bounds,colors.surface);
        for(int i=0;i<=4;++i)
        {
            const int y=bounds.mBottom+i*(bounds.getHeight()-1)/4;
            gl_line_2d(bounds.mLeft,y,bounds.mRight,y,colors.frame);
        }
        const auto history=AurexaRP::savedData()["history"];
        for(int i=1;i<history.size();++i)
        {
            const int x=bounds.mRight-(int(history.size())-i)*bounds.getWidth()/144;
            const int previous=bounds.mRight-(int(history.size())-i+1)*bounds.getWidth()/144;
            const int y=bounds.mBottom+ll_round(F32(AurexaRPStats::clampNeed(history[i]["health"].asReal())/100.)*(bounds.getHeight()-1));
            const int py=bounds.mBottom+ll_round(F32(AurexaRPStats::clampNeed(history[i-1]["health"].asReal())/100.)*(bounds.getHeight()-1));
            gl_line_2d(previous,py,x,y,colors.fills[Health]);
        }
    }
}

bool LLFloaterAurexaRPHUD::postBuild()
{
    setBackgroundVisible(false);
    getChild<LLButton>(std::string("hud_dashboard"))->setClickedCallback([](LLUICtrl*,const LLSD&){
        LLFloaterReg::toggleInstance("aelo_rp_dashboard");
    });
    getChild<LLButton>(std::string("hud_label"))->setClickedCallback([](LLUICtrl*,const LLSD&){
        LLFloaterAeloRPLabel::beginLabelMode();
    });
    getChild<LLButton>(std::string("hud_pause"))->setClickedCallback([](LLUICtrl*,const LLSD&){
        if(!AurexaRP::active()) return;
        AurexaRP::data()["options"]["paused"]=!AurexaRP::savedData()["options"]["paused"].asBoolean();
        AurexaRP::save();
    });
    // The NOW chip's cross stops what is running; the next action then starts.
    getChild<LLButton>(std::string("hud_stop"))->setClickedCallback([](LLUICtrl*,const LLSD&){
        AurexaRPObjects::cancelCurrent();
    });
    for(S32 i=0;i<3;++i)
        getChild<LLButton>("q_next_"+std::to_string(i))->setClickedCallback([i](LLUICtrl*,const LLSD&){
            AurexaRPObjects::dequeue(size_t(i));
        });
    return true;
}

void LLFloaterAurexaRPHUD::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    mShown=AurexaRP::stats();
    mLast=mShown;
    mFlash.fill(0.);
    mAt=mOpened=LLFrameTimer::getElapsedSeconds();
    mPlace=true;
}

// The life-sim HUD from the redesign: a character card with the mood in plain
// words and labelled need bars, and above it what you are doing now, next and
// then. Theme colours come from the current theme.
void LLFloaterAurexaRPHUD::draw()
{
    using namespace AurexaRPStats;
    if(!AurexaRP::active()||gAgentCamera.cameraMouselook()) return;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool reduced=gSavedSettings.getBOOL("AurexaReducedMotion");
    const auto c=AeloRPDraw::colors();

    // Which needs this resident tracks, in the mockup's order.
    std::vector<AeloRPLabels::Need> needs;
    std::array<bool,AeloRPLabels::NeedCount> tracked{};
    for(const auto need:AeloRPLabels::shownOrder)
    {
        if(need==AeloRPLabels::Drink&&!AurexaRP::splitDrink()) continue;
        if(need==AeloRPLabels::Energy&&!AurexaRP::energyEnabled()) continue;
        needs.push_back(need);
        tracked[size_t(need)]=true;
    }

    // What is happening: an object action, a zone or a meal.
    std::string doing;
    double left=0.,progress=0.;
    if(!AurexaRP::paused())
    {
        doing=AurexaRPObjects::interaction();
        left=AurexaRPObjects::remaining();
        progress=AurexaRPObjects::progress();
    }
    if(const auto food=AurexaRPFood::worldInteraction();!food.empty())
    {
        doing=food;
        left=0.;
        progress=AurexaRPFood::worldProgress();
    }
    const auto waiting=AurexaRPObjects::queued();
    const bool queueRow=!doing.empty()||waiting.size()>0;

    const S32 rows=(S32(needs.size())+1)/2;
    const S32 width=430,cardHeight=14+48+14+rows*25+llmax(0,rows-1)*12+14,queueHeight=queueRow?48:0;
    const S32 height=cardHeight+queueHeight;
    if(width!=getRect().getWidth()||height!=getRect().getHeight())
    {
        // The card stays put; the queue grows above it.
        const S32 bottom=getRect().mBottom;
        reshape(width,height);
        setOrigin(getRect().mLeft,bottom);
    }
    if(getParent())
    {
        const auto area=getParent()->getLocalRect();
        const int maxX=llmax(0,area.getWidth()-getRect().getWidth());
        const int maxY=llmax(0,area.getHeight()-getRect().getHeight());
        if(mPlace)
        {
            const auto pos=AurexaRP::savedData()["hud_position"];
            if(pos.isArray()&&pos.size()==2)
                setOrigin(ll_round(F32(std::clamp(pos[0].asReal(),0.,1.)*maxX)),
                          ll_round(F32(std::clamp(pos[1].asReal(),0.,1.)*maxY)));
            else setOrigin(std::min(16,maxX),std::min(16,maxY)); // bottom left, as in the mockup
            mPlace=false;
        }
        const int x=llclamp(getRect().mLeft,0,maxX),y=llclamp(getRect().mBottom,0,maxY);
        if(x!=getRect().mLeft||y!=getRect().mBottom) setOrigin(x,y);
        if(now>=mSaved)
        {
            mSaved=now+1.;
            const F64 px=F64(getRect().mLeft)/llmax(1,maxX);
            const F64 py=F64(getRect().mBottom)/llmax(1,maxY);
            const auto before=AurexaRP::savedData()["hud_position"];
            if(before.size()!=2||std::abs(before[0].asReal()-px)>.001||std::abs(before[1].asReal()-py)>.001)
            {
                LLSD pos=LLSD::emptyArray();
                pos.append(px);
                pos.append(py);
                AurexaRP::data()["hud_position"]=pos;
            }
            setToolTip(AurexaRP::healthBreakdown());
        }
    }
    const F32 fade=reduced?1.f:F32(std::clamp((now-mOpened)/.26,0.,1.));
    const auto& raw=AurexaRP::stats();
    for(int i=0;i<Count;++i)
    {
        if(std::abs(raw[i]-mLast[i])>=.25) mFlash[i]=raw[i]<mLast[i]?-now:now;
        // Add up what a need gains while it rises; the total floats beside it.
        if(raw[i]-mLast[i]>.01)
        {
            if(now-mGainAt[i]>1.6) mGain[i]=0.;
            mGain[i]+=raw[i]-mLast[i];
            mGainAt[i]=now;
        }
        mShown[i]=AurexaRPHUDPolicy::tween(mShown[i],raw[i],now-mAt,reduced);
        mLast[i]=raw[i];
    }
    mAt=now;
    const auto rising=AurexaRPObjects::rising();

    // ---- now / next / then
    auto* stop=getChild<LLButton>(std::string("hud_stop"));
    stop->setVisible(false);
    for(S32 i=0;i<3;++i) getChild<LLButton>("q_next_"+std::to_string(i))->setVisible(false);
    if(queueRow)
    {
        S32 x=0;
        const S32 top=height,bottom=height-40;
        const auto chip=[&](const char* tag,const std::string& label,const std::string& time,bool current,LLButton* cross)
        {
            const S32 tagWidth=AeloRPDraw::textWidth(tag,true);
            const S32 labelWidth=llmin(170,AeloRPDraw::textWidth(label,current,false));
            const S32 timeWidth=time.empty()?0:AeloRPDraw::textWidth(time,false)+8;
            const S32 chipWidth=12+tagWidth+8+labelWidth+8+timeWidth+(cross?30:6);
            if(x+chipWidth>width) return;
            const LLRect box(x,top,x+chipWidth,bottom);
            AeloRPDraw::card(box,current,12.f,fade);
            S32 cursor=x+12;
            AeloRPDraw::text(tag,cursor,box.getCenterY(),(current?c.accent:c.muted)%fade,true,tagWidth);
            cursor+=tagWidth+8;
            AeloRPDraw::text(label,cursor,box.getCenterY(),c.text%fade,current,labelWidth,0,false);
            cursor+=labelWidth+8;
            if(timeWidth) AeloRPDraw::text(time,cursor,box.getCenterY(),c.muted%fade,false,timeWidth);
            if(current&&progress>0.)
            {
                // A thin progress line along the chip's foot.
                const S32 fill=llclamp(S32(F64(chipWidth-24)*progress),0,chipWidth-24);
                gl_rect_2d(x+12,bottom+3,x+12+fill,bottom+1,c.accent%fade);
            }
            if(cross)
            {
                cross->setShape(LLRect(box.mRight-34,box.getCenterY()+14,box.mRight-6,box.getCenterY()-14));
                cross->setVisible(true);
            }
            x+=chipWidth+8;
        };
        if(!doing.empty())
            chip("NOW",doing,left>0.?AeloRPLabels::clock(left):std::string(),true,
                 AurexaRPObjects::busy()?stop:nullptr);
        for(S32 i=0;i<waiting.size()&&i<3;++i)
            chip(i==0?"NEXT":"THEN",waiting[i].asString(),i==0&&doing.empty()?std::string("Walk over to start"):std::string(),false,
                 getChild<LLButton>("q_next_"+std::to_string(i)));
    }

    // ---- character card
    const LLRect cardBox(0,cardHeight,width,0);
    AeloRPDraw::card(cardBox,false,14.f,fade);
    std::array<double,AeloRPLabels::NeedCount> values{};
    for(int i=0;i<Count;++i) values[size_t(i)]=raw[i];
    bool anyLow=false;
    for(const auto need:needs) anyLow=anyLow||AeloRPLabels::low(raw[need]);
    std::string mood=AeloRPLabels::mood(values,tracked);
    if(AurexaRP::collapsed()) mood="Collapsed \xC2\xB7 rest in a bed to recover";
    else if(AurexaRP::paused()) mood="Needs paused \xC2\xB7 nothing drains while paused";
    LLAvatarName avatar;
    std::string name=LLAvatarNameCache::get(gAgent.getID(),&avatar)?avatar.getDisplayName():std::string();
    if(name.empty()) name="You";
    const S32 headerY=cardHeight-14-24;
    const LLRect portrait(14,headerY+24,62,headerY-24);
    const LLColor4 ring=(anyLow||AurexaRP::collapsed()?c.warnFill:c.accent)%fade;
    AurexaProfileDraw::ellipse(portrait,ring);
    LLRect face(portrait);
    face.stretch(-3);
    AurexaProfileDraw::ellipse(face,AurexaProfileDraw::mix(c.surface,c.accent,.35f)%fade);
    std::string initial=name.substr(0,1);
    if(!name.empty()&&(unsigned char)name[0]>=0x80)
    {
        // Keep a whole UTF-8 character.
        size_t length=1;
        while(length<name.size()&&((unsigned char)name[length]&0xC0)==0x80) ++length;
        initial=name.substr(0,length);
    }
    LLStringUtil::toUpper(initial);
    AeloRPDraw::text(initial,portrait.getCenterX(),portrait.getCenterY(),c.text%fade,true,40,1,false);

    // Header buttons: Label and Pause live in the top bar when it is shown.
    auto* settings=getChild<LLButton>(std::string("hud_dashboard"));
    settings->setShape(LLRect(width-14-32,headerY+16,width-14,headerY-16));
    const bool inBar=RPTopBar::roleplayControlsInBar();
    auto* label=getChild<LLButton>(std::string("hud_label"));
    auto* pause=getChild<LLButton>(std::string("hud_pause"));
    label->setVisible(!inBar);
    pause->setVisible(!inBar);
    S32 textRight=settings->getRect().mLeft-10;
    if(!inBar)
    {
        pause->setShape(LLRect(textRight-66,headerY+14,textRight,headerY-14));
        label->setShape(LLRect(textRight-66-6-58,headerY+14,textRight-66-6,headerY-14));
        textRight=label->getRect().mLeft-10;
    }
    AeloRPDraw::text(name,74,headerY+10,c.text%fade,true,textRight-74,0,false);
    AeloRPDraw::text(mood,74,headerY-10,(anyLow||AurexaRP::collapsed()?c.warn:c.muted)%fade,false,textRight-74);

    // Need grid: two columns, each a title, a word and a bar.
    const S32 columnWidth=(width-28-20)/2;
    const S32 gridTop=cardHeight-14-48-14;
    for(size_t i=0;i<needs.size();++i)
    {
        const auto need=needs[i];
        const S32 x=14+S32(i%2)*(columnWidth+20);
        const S32 top=gridTop-S32(i/2)*(25+12);
        const double value=std::clamp(mShown[need],0.,100.);
        const bool low=AeloRPLabels::low(raw[need]);
        const bool critical=raw[need]<10.;
        const LLColor4 tone=critical?c.bad:low?c.warn:c.text;
        const std::string title=AeloRPLabels::needTitles[size_t(need)];
        AeloRPDraw::text(title,x,top-7,tone%fade,true,columnWidth/2);
        // Going up: an arrow after the name while something raises it, and
        // the amount gained so far floating up and fading once it stops.
        const bool up=rising[size_t(need)]>0.||now-mGainAt[need]<.5;
        const S32 arrowX=x+AeloRPDraw::textWidth(title,true)+6;
        if(up)
        {
            const F32 bob=reduced?0.f:F32(std::sin(now*6.))*1.5f;
            const F32 ax=F32(arrowX),ay=F32(top-7)+bob;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            gGL.color4fv((c.good%fade).mV);
            gGL.vertex2f(ax,ay-3.f);
            gGL.vertex2f(ax+8.f,ay-3.f);
            gGL.vertex2f(ax+4.f,ay+3.f);
            gGL.end();
        }
        const F64 since=now-mGainAt[need];
        if(mGain[need]>=.5&&since<1.6)
        {
            const F32 lift=reduced?0.f:F32(llmax(0.,since-.4))*8.f;
            const F32 alpha=fade*F32(since<1.?1.:1.-(since-1.)/.6);
            AeloRPDraw::text("+"+std::to_string(S32(mGain[need]+.5)),arrowX+(up?12:0),top-7+S32(lift),
                c.good%alpha,true,40);
        }
        AeloRPDraw::text(AeloRPLabels::word(raw[need]),x+columnWidth,top-7,(low?c.warn:c.muted)%fade,false,columnWidth/2,2);
        const LLRect track(x,top-17,x+columnWidth,top-25);
        AurexaProfileDraw::rounded(track,4.f,c.track%fade,c.track%fade);
        const S32 fillRight=x+S32(F64(columnWidth)*value/100.);
        if(fillRight>x+2)
        {
            LLColor4 bar=critical?c.bad:low?c.warnFill:c.bar;
            // A change pulses the bar briefly: brighter when it rose.
            const F64 since=now-std::abs(mFlash[need]);
            if(!reduced&&mFlash[need]!=0.&&since<.6)
                bar=AurexaProfileDraw::mix(bar,mFlash[need]>0.?LLColor4::white:c.bad,F32(.35*(1.-since/.6)));
            AurexaProfileDraw::rounded(LLRect(x,top-17,fillRight,top-25),4.f,bar%fade,bar%fade);
            if(rising[size_t(need)]>0.&&!reduced)
            {
                // A soft light runs along a bar that is filling.
                const S32 span=fillRight-x,band=llmin(28,span/2);
                const S32 at=x+S32(std::fmod(now*90.,F64(span+band)))-band;
                const S32 from=llmax(x,at),to=llmin(fillRight,at+band);
                if(to>from)
                {
                    const LLColor4 shine=LLColor4::white%(.35f*fade);
                    AurexaProfileDraw::rounded(LLRect(from,top-17,to,top-25),4.f,shine,shine);
                }
            }
        }
        if(rising[size_t(need)]>0.&&fillRight<x+columnWidth)
        {
            // Where the bar is heading: a faint segment for what is still to come.
            const S32 target=llmin(x+columnWidth,fillRight+S32(F64(columnWidth)*rising[size_t(need)]/100.*(1.-AurexaRPObjects::progress())));
            if(target>fillRight+1)
            {
                const LLColor4 ghost=c.bar%(.30f*fade);
                AurexaProfileDraw::rounded(LLRect(fillRight,top-17,target,top-25),4.f,ghost,ghost);
            }
        }
    }

    LLFloater::draw();

    // Icons and labels over the transparent buttons.
    AeloRPDraw::wash(this,settings,false,8.f);
    AeloRPDraw::icon("settings",LLRect(settings->getRect().getCenterX()-8,settings->getRect().getCenterY()+8,
        settings->getRect().getCenterX()+8,settings->getRect().getCenterY()-8),c.text%fade);
    if(label->getVisible()) AeloRPDraw::outlined(this,label,"Label");
    if(pause->getVisible()) AeloRPDraw::outlined(this,pause,AurexaRP::savedData()["options"]["paused"].asBoolean()?"Resume":"Pause");
    for(auto* cross:{stop,getChild<LLButton>(std::string("q_next_0")),getChild<LLButton>(std::string("q_next_1")),getChild<LLButton>(std::string("q_next_2"))})
    {
        if(!cross->getVisible()) continue;
        if(AeloRPDraw::hovered(this,cross)) AeloRPDraw::wash(this,cross,false,7.f);
        const auto& box=cross->getRect();
        AeloRPDraw::icon("close",LLRect(box.getCenterX()-8,box.getCenterY()+8,box.getCenterX()+8,box.getCenterY()-8),c.muted%fade);
    }
}
