// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llrpstorebuilder.h"
#include "llrpstorebuilderpolicy.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llagent.h"
#include "llavatarname.h"
#include "llbase64.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "lldate.h"
#include "llfilepicker.h"
#include "llfloateravatarpicker.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "lllineeditor.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llscrollcontainer.h"
#include "llscrolllistctrl.h"
#include "llscrolllistitem.h"
#include "llsdutil.h"
#include "llspinctrl.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "lluicolortable.h"
#include "lluri.h"
#include "lluictrlfactory.h"
#include "llviewermenufile.h"
#include "llweb.h"
#include "workqueue.h"
#include <deque>

namespace RPStoreBuilder
{
namespace
{
const std::vector<std::string> types{"hero","featured","collections","new_arrivals","best_sellers","sale","about","fit_guide","gallery","video","announcements","links","reviews","faq","contact","spacer","divider"};
F64 timeNow(){return LLFrameTimer::getElapsedSeconds();}
}
struct Editor::Impl
{
    Editor& view;LLPanel* fields=nullptr;LLScrollContainer* scroll=nullptr;LLSD state,design;
    LLUUID agent,login;std::string base,token,id,selected,version,message="Connect your Aelo account to edit a store.",shown;
    bool conflictRetry=false; // a newer draft was saved elsewhere: take its number once and save on top
    std::deque<LLSD> undo,redo;U64 epoch=0;S32 revision=0,y=16,height=16000,width=800;
    F64 saveAt=0.,nextIdentity=0.;bool dirty=false,pending=false,saving=false,needsBlocks=false,previewAfterSave=false;
    std::string uploadRole="logo",uploadAlt,scheduleVersion,scheduleStarts,scheduleEnds;F64 focalX=.5,focalY=.5;bool rights=false,advanced=false;S32 collectionIndex=0;
    explicit Impl(Editor& editor):view(editor){}
    bool current()const{return agent==gAgent.getID()&&login==gAgent.getSessionID()&&base==AurexaShopAPI::endpoint()&&token==AurexaShopAccount::token();}
    LLRect rect(S32 left,S32 top,S32 w,S32 h)const{return LLRect(left,height-top,left+w,height-top-h);}
    void request(const std::string& action,LLSD body,std::function<void(Impl&,const LLSD&)> done)
    {
        if(!current()){message="The Aelo account changed. Reopen Store Studio.";return;}
        const auto handle=view.getHandle();const U64 generation=epoch;
        if(!body.isUndefined())body["store"]=id;
        AurexaShopAPI::request(base,"/v1/store-builder/"+action,token,body,[handle,generation,done](LLSD result)
        {
            auto* editor=dynamic_cast<Editor*>(handle.get());if(!editor||!editor->mState)return;auto& s=*editor->mState;
            if(!s.current()||generation!=s.epoch)return;done(s,result);
        });
    }
    void change(std::function<void(LLSD&)> work,bool rebuild=false)
    {
        undo.push_back(llsd_clone(design));if(undo.size()>40)undo.pop_front();redo.clear();work(design);pending=true;saveAt=timeNow()+1.;dirty=dirty||rebuild;needsBlocks=needsBlocks||rebuild;message="Private draft changed · autosaving after typing pauses.";
    }
    void load(const std::string& store)
    {
        if(!Policy::store(store))return;id=store;++epoch;pending=saving=false;undo.clear();redo.clear();state.clear();design.clear();dirty=needsBlocks=true;
        request("editor?store="+id,LLSD(),[](Impl& s,const LLSD& result)
        {
            if(result.has("error")){s.message=result["error"].asString();return;}
            if(!result["design"].isMap()||result["design"]["blocks"].size()>Policy::blockLimit){s.message="The store draft response was invalid.";return;}
            s.state=result;s.design=result["design"];s.revision=result["revision"].asInteger();s.version=result["versions"].size()?result["versions"][0]["id"].asString():"";
            s.selected=s.design["blocks"].size()?s.design["blocks"][0]["id"].asString():"";s.dirty=s.needsBlocks=true;s.message=result["owner"].asBoolean()?"Owner · Private draft. Submit an exact version for platform review before publishing.":"Editor · Draft editing only. The store owner handles publishing and schedules.";
        });
    }
    void mine()
    {
        request("mine",LLSD(),[](Impl& s,const LLSD& result)
        {
            if(result.has("error")){s.message=result["error"].asString();return;}
            auto* combo=s.view.getChild<LLComboBox>("stores");combo->removeall();
            for(const auto& store:llsd::inArray(result["stores"]))combo->add(store["name"].asString(),store["id"]);
            if(!s.id.empty())s.load(s.id);else if(result["stores"].size()){s.id=result["stores"][0]["id"].asString();combo->setValue(s.id);s.load(s.id);}
            else s.message="No creator store yet. Request one in Creator Studio; the platform owner approves new sellers.";
        });
    }
    void save()
    {
        if(!pending||saving||id.empty())return;saving=true;pending=false;LLSD data;data["design"]=design;data["revision"]=revision;
        request("save",data,[](Impl& s,const LLSD& result)
        {
            s.saving=false;
            if(result.has("error"))
            {
                const std::string error=result["error"].asString();
                s.pending=true;s.saveAt=0.;
                // Saved meanwhile on the website or in another window: take the newer number and save these edits on top.
                if(!s.conflictRetry&&(error.find("Another editor changed")!=std::string::npos||error.find("Reload")!=std::string::npos))
                {
                    s.conflictRetry=true;s.message="This draft was also changed somewhere else. Saving your edits on top of itâ¦";
                    s.request("editor?store="+s.id,LLSD(),[](Impl& st,const LLSD& latest){if(!latest.has("error"))st.revision=latest["revision"].asInteger();st.save();});
                    return;
                }
                s.conflictRetry=false;s.message="Not saved: "+error+" · Your edits are still here; they save again with your next change.";return;
            }
            s.conflictRetry=false;
            s.revision=result["revision"].asInteger();s.version=result["version"].asString();s.state["report"]=result["report"];
            LLSD entry;entry["id"]=s.version;entry["revision"]=s.revision;entry["state"]="draft";s.state["versions"].insert(0,entry);
            if(s.state["versions"].size()>100)s.state["versions"].erase(100);RPStoreBuilder::draftSaved(s.id);
            s.message="All changes saved";if(s.pending)s.saveAt=timeNow()+1.;
            else if(s.previewAfterSave){s.previewAfterSave=false;RPStoreBuilder::preview(s.id);}
        });
    }
    void history(bool forwards)
    {
        auto& from=forwards?redo:undo;auto& to=forwards?undo:redo;if(from.empty())return;to.push_back(llsd_clone(design));design=from.back();from.pop_back();pending=true;dirty=needsBlocks=true;saveAt=timeNow()+1.;
    }
    void blocks()
    {
        needsBlocks=false;auto* list=view.getChild<LLScrollListCtrl>("blocks");list->setCommitOnSelectionChange(false);list->deleteAllItems();
        for(const auto& block:llsd::inArray(design["blocks"]))
        {const auto title=block["title"].asString();list->addSimpleElement((block["visible"].asBoolean()?"":"Hidden · ")+(title.empty()?block["type"].asString():title),ADD_BOTTOM,block["id"]);}
        list->selectByValue(selected);list->setCommitOnSelectionChange(true);
    }
    void heading(const std::string& value)
    {
        LLTextBox::Params p;p.name("store_field_label");p.rect(rect(16,y,width-32,28));p.initial_value(value);p.text_color(LLUIColorTable::instance().getColor("AurexaText"));p.font(LLFontGL::getFontSansSerifBig());fields->addChild(LLUICtrlFactory::create<LLTextBox>(p));y+=40;
    }
    void info(const std::string& value)
    {
        LLTextBox::Params p;p.name("store_field_info");p.rect(rect(16,y,width-32,60));p.initial_value(value);p.wrap(true);p.text_color(LLUIColorTable::instance().getColor("AurexaMuted"));fields->addChild(LLUICtrlFactory::create<LLTextBox>(p));y+=72;
    }
    void button(const std::string& value,std::function<void(Impl&)> action)
    {
        LLButton::Params p;p.name("store_editor_action");p.rect(rect(16,y,width-32,30));p.label(value);auto* b=LLUICtrlFactory::create<LLButton>(p);const auto handle=view.getHandle();
        b->setClickedCallback([handle,action](LLUICtrl*,const LLSD&){if(auto* editor=dynamic_cast<Editor*>(handle.get());editor&&editor->mState)action(*editor->mState);});fields->addChild(b);y+=44;
    }
    void input(const std::string& title,const std::string& value,std::function<void(Impl&,const std::string&)> action,bool multiline=false)
    {
        LLTextBox::Params label;label.name("store_input_label");label.rect(rect(16,y,width-32,22));label.initial_value(title);label.text_color(LLUIColorTable::instance().getColor("AurexaText"));fields->addChild(LLUICtrlFactory::create<LLTextBox>(label));y+=26;
        const auto handle=view.getHandle();
        if(multiline)
        {
            LLTextEditor::Params p;p.name("store_multiline");p.rect(rect(16,y,width-32,100));auto* control=LLUICtrlFactory::create<LLTextEditor>(p);control->setText(value);
            control->setKeystrokeCallback([handle,action](LLTextEditor* caller){if(auto* editor=dynamic_cast<Editor*>(handle.get());editor&&editor->mState)action(*editor->mState,caller->getText());});fields->addChild(control);y+=114;
        }
        else
        {
            LLLineEditor::Params p;p.name("store_input");p.rect(rect(16,y,width-32,28));p.initial_value(value);p.keystroke_callback([handle,action](LLLineEditor* caller){if(auto* editor=dynamic_cast<Editor*>(handle.get());editor&&editor->mState)action(*editor->mState,caller->getText());});fields->addChild(LLUICtrlFactory::create<LLLineEditor>(p));y+=42;
        }
    }
    void select(const std::string& title,const LLSD& value,const std::vector<std::pair<std::string,LLSD>>& options,std::function<void(Impl&,const LLSD&)> action)
    {
        LLTextBox::Params label;label.name("store_select_label");label.rect(rect(16,y,width-32,22));label.initial_value(title);label.text_color(LLUIColorTable::instance().getColor("AurexaText"));fields->addChild(LLUICtrlFactory::create<LLTextBox>(label));y+=26;
        LLComboBox::Params p;p.name("store_select");p.rect(rect(16,y,width-32,30));auto* control=LLUICtrlFactory::create<LLComboBox>(p);
        for(const auto& option:options)control->add(option.first,option.second);control->setValue(value);const auto handle=view.getHandle();
        control->setCommitCallback([handle,action](LLUICtrl* caller,const LLSD&){if(auto* editor=dynamic_cast<Editor*>(handle.get());editor&&editor->mState)action(*editor->mState,caller->getValue());});fields->addChild(control);y+=44;
    }
    void select(const std::string& title,const LLSD& value,std::initializer_list<const char*> options,std::function<void(Impl&,const LLSD&)> action)
    {std::vector<std::pair<std::string,LLSD>> list;for(auto option:options)list.emplace_back(option,LLSD(option));select(title,value,list,std::move(action));}
    void chooseImage(const std::string& title,const LLSD& value,const std::string& role,std::function<void(Impl&,const LLSD&)> action)
    {
        std::vector<std::pair<std::string,LLSD>> list{{"Clean fallback",LLSD("")}};
        for(const auto& image:llsd::inArray(state["assets"]))if(role.empty()||image["role"].asString()==role)
        {auto name=image["alt"].asString();list.emplace_back((name.empty()?image["role"].asString():name)+" · "+image["state"].asString(),image["id"]);}
        select(title,value,list,std::move(action));
    }
    static LLSD imageRef(const LLSD& value){LLSD image;image["asset"]=value;image["alt"]="Store artwork";return image;}
    S32 selectedIndex()const
    {for(S32 i=0;i<design["blocks"].size();++i)if(design["blocks"][i]["id"].asString()==selected)return i;return -1;}
    void move(S32 direction)
    {
        const S32 index=selectedIndex(),destination=index+direction;if(index<0||destination<0||destination>=design["blocks"].size())return;
        change([index,destination](LLSD& doc){auto block=doc["blocks"][index];doc["blocks"].erase(index);doc["blocks"].insert(destination,block);},true);
    }
    void build()
    {
        dirty=false;fields->deleteAllChildren();width=llmax(280,scroll->getRect().getWidth()-20);height=100000;y=16;fields->reshape(width,height,false);
        const auto section=view.getChild<LLComboBox>("section")->getValue().asString();
        if(!design.isMap()){info(message);finish();return;}
        if(section=="design")designFields();else if(section=="block")blockFields();else if(section=="assets")assetFields();else if(section=="publish")publishFields();else if(section=="team")teamFields();else if(section=="collections")collectionFields();else stickerFields();finish();
    }
    void finish()
    {
        const S32 used=y+12,delta=height-used;for(auto* child:*fields->getChildList())child->translate(0,-delta);height=used;fields->reshape(width,height,false);
    }
    void designFields()
    {
        const LLSD& doc=design;
        heading("Your store, your design");info("Pick a template, add a store picture and banner, then submit the saved version for platform review. Basic customization is free.");
        select("Starting template",doc["template"],{"boutique","minimal","neon","cozy","catalog"},[](Impl& s,const LLSD& v){s.request("template?store="+s.id+"&name="+LLURI::escape(v.asString()),LLSD(),[](Impl& state,const LLSD& result){if(result.has("error")){state.message=result["error"].asString();return;}const auto preset=result["design"];state.change([preset](LLSD& d){d=llsd_clone(preset);},true);state.message="Template applied to the private draft. Undo restores the previous layout.";});});
        for(const auto* key:{"tagline","description","announcement","empty_message"})input(key,doc["branding"][key].asString(),[key](Impl& s,const std::string& v){s.change([key,v](LLSD& d){d["branding"][key]=v;});},std::string(key)=="description");
        chooseImage("Store picture",doc["logo"]["asset"],"logo",[](Impl& s,const LLSD& v){s.change([v](LLSD& d){if(v.asString().empty())d.erase("logo");else{d["logo"]=imageRef(v);d["logo"]["shape"]="circle";}},true);});
        if(doc["logo"].isMap())select("Store-picture shape",doc["logo"]["shape"],{"circle","rounded","squircle"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["logo"]["shape"]=v;});});
        select("Directory thumbnail source",doc["thumbnail"]["mode"],{"logo","banner","custom","collage"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["thumbnail"]["mode"]=v;},true);});
        chooseImage("Custom directory thumbnail",doc["thumbnail"]["image"]["asset"],"thumbnail",[](Impl& s,const LLSD& v){s.change([v](LLSD& d){if(v.asString().empty())d["thumbnail"].erase("image");else d["thumbnail"]["image"]=imageRef(v);});});
        chooseImage("Main store banner",doc["hero"]["images"][0]["asset"],"banner",[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["hero"]["mode"]="static";d["hero"]["images"]=LLSD::emptyArray();if(!v.asString().empty())d["hero"]["images"].append(imageRef(v));});});
        input("Banner heading",doc["hero"]["heading"].asString(),[](Impl& s,const std::string& v){s.change([v](LLSD& d){d["hero"]["mode"]="static";d["hero"]["heading"]=v;});});
        button(advanced?"Hide more options":"More options",[](Impl& s){s.advanced=!s.advanced;s.dirty=true;});if(!advanced)return;
        select("Banner mode",doc["hero"]["mode"].isString()?doc["hero"]["mode"]:LLSD("static"),{"static","slideshow","video"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["hero"]["mode"]=v;},true);});
        if(doc["hero"]["mode"].asString()=="slideshow")for(S32 i=1;i<5;++i)chooseImage("Slide "+std::to_string(i+1),doc["hero"]["images"][i]["asset"],"banner",[i](Impl& s,const LLSD& v){s.change([i,v](LLSD& d){auto& images=d["hero"]["images"];if(v.asString().empty()){if(i<images.size())images.erase(i);}else if(i<images.size())images[i]=imageRef(v);else images.append(imageRef(v));});});
        if(doc["hero"]["mode"].asString()=="video")chooseImage("Muted banner video",doc["hero"]["video"],"video",[](Impl& s,const LLSD& v){s.change([v](LLSD& d){if(v.asString().empty())d["hero"].erase("video");else d["hero"]["video"]=v;});});
        input("Banner overlay text",doc["hero"]["text"].asString(),[](Impl& s,const std::string& v){s.change([v](LLSD& d){d["hero"]["mode"]=d["hero"]["mode"].isString()?d["hero"]["mode"]:LLSD("static");d["hero"]["text"]=v;});});
        input("Accent color (#RRGGBB)",doc["style"]["accent"].asString(),[](Impl& s,const std::string& v){s.change([v](LLSD& d){d["style"]["accent"]=v;});});
        select("Button family",doc["style"]["button"],{"solid","outline","soft"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["style"]["button"]=v;});});
        select("Corners",doc["style"]["corners"],{"sharp","soft","round"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["style"]["corners"]=v;});});
        select("Cards",doc["style"]["cards"],{"flat","glass","outlined","shadowed"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["style"]["cards"]=v;});});
        select("Open-license font pairing",doc["style"]["fonts"],{"sans","editorial","mono","gothic"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["style"]["fonts"]=v;});});
        select("Background",doc["background"]["type"],{"solid","gradient","pattern","image"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["background"]["type"]=v;});});
        for(const auto* key:{"color","color2"})input(std::string("Background ")+key,doc["background"][key].asString(),[key](Impl& s,const std::string& v){s.change([key,v](LLSD& d){d["background"][key]=v;});});
        select("Background pattern",doc["background"]["pattern"],{"none","dots","grid","linen","waves"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["background"]["pattern"]=v;});});
        chooseImage("Background image",doc["background"]["image"]["asset"],"background",[](Impl& s,const LLSD& v){s.change([v](LLSD& d){if(v.asString().empty())d["background"].erase("image");else d["background"]["image"]=imageRef(v);});});
        select("Image fitting",doc["background"]["fit"],{"fill","fit","tile","parallax-lite"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["background"]["fit"]=v;});});
        select("Maturity",doc["maturity"],{"general","moderate","adult"},[](Impl& s,const LLSD& v){s.change([v](LLSD& d){d["maturity"]=v;});});
        std::vector<std::pair<std::string,LLSD>> packs{{"No store theme",LLSD("")}};for(const auto& pack:llsd::inArray(state["packs"]))if(pack["owned"].asBoolean())packs.emplace_back(pack["name"].asString(),pack["item"]);
        select("Optional purchased store theme",doc["theme_pack"],packs,[](Impl& s,const LLSD& value){if(value.asString().empty()){s.change([](LLSD& d){d.erase("theme_pack");});return;}if(s.pending||s.saving){s.message="Save the current draft before applying a theme.";return;}LLSD body;body["pack"]=value;body["revision"]=s.revision;s.request("apply_pack",body,[](Impl& state,const LLSD& result){if(result.has("error")){state.message=result["error"].asString();return;}state.load(state.id);});});
    }
    void blockFields()
    {
        const LLSD& doc=design;
        const S32 index=selectedIndex();if(index<0){info("Choose a block on the left.");return;}const auto block=doc["blocks"][index];heading("Selected block · "+block["type"].asString());
        input("Block title",block["title"].asString(),[index](Impl& s,const std::string& v){s.change([index,v](LLSD& d){d["blocks"][index]["title"]=v;});});
        input("Body text",block["text"].asString(),[index](Impl& s,const std::string& v){s.change([index,v](LLSD& d){d["blocks"][index]["text"]=v;});},true);
        select("Visibility",block["visible"].asBoolean()?LLSD("show"):LLSD("hide"),{"show","hide"},[index](Impl& s,const LLSD& v){s.change([index,v](LLSD& d){d["blocks"][index]["visible"]=v.asString()=="show";});});
        select("Columns",block["columns"].asInteger()?block["columns"]:LLSD(3),{{"One",LLSD(1)},{"Two",LLSD(2)},{"Three",LLSD(3)},{"Four",LLSD(4)}},[index](Impl& s,const LLSD& v){s.change([index,v](LLSD& d){d["blocks"][index]["columns"]=v;});});
        select("Sort",block["sort"].isString()?block["sort"]:LLSD("new"),{"new","best","name","price"},[index](Impl& s,const LLSD& v){s.change([index,v](LLSD& d){d["blocks"][index]["sort"]=v;});});
        if(block["type"].asString()=="video")input("Official video URL",block["video_url"].asString(),[index](Impl& s,const std::string& v){s.change([index,v](LLSD& d){d["blocks"][index]["video_url"]=v;});});
        chooseImage("Section banner",block["banner"]["asset"],"banner",[index](Impl& s,const LLSD& v){s.change([index,v](LLSD& d){if(v.asString().empty())d["blocks"][index].erase("banner");else d["blocks"][index]["banner"]=imageRef(v);});});
        if(block["type"].asString()=="gallery")for(S32 image=0;image<llmin(12,static_cast<S32>(block["images"].size())+1);++image)chooseImage("Gallery image "+std::to_string(image+1),block["images"][image]["asset"],"gallery",[index,image](Impl& s,const LLSD& value){s.change([index,image,value](LLSD& d){auto& images=d["blocks"][index]["images"];if(value.asString().empty()){if(image<images.size())images.erase(image);}else if(image<images.size())images[image]=imageRef(value);else images.append(imageRef(value));},true);});
        if(block["type"].asString()=="links"||block["type"].asString()=="contact")
        {
            for(S32 link=0;link<block["links"].size();++link)for(const auto* key:{"label","url"})input(key,block["links"][link][key].asString(),[index,link,key](Impl& s,const std::string& v){s.change([index,link,key,v](LLSD& d){d["blocks"][index]["links"][link][key]=v;});});
            button("Add an approved link",[index](Impl& s){if(s.design["blocks"][index]["links"].size()>=12)return;s.change([index](LLSD& d){LLSD link;link["label"]="Store";link["url"]="/shop";d["blocks"][index]["links"].append(link);},true);});
        }
        if(block["type"].asString()=="faq")
        {
            for(S32 faq=0;faq<block["faq"].size();++faq)for(const auto* key:{"question","answer"})input(key,block["faq"][faq][key].asString(),[index,faq,key](Impl& s,const std::string& v){s.change([index,faq,key,v](LLSD& d){d["blocks"][index]["faq"][faq][key]=v;});},std::string(key)=="answer");
            button("Add a question",[index](Impl& s){if(s.design["blocks"][index]["faq"].size()>=20)return;s.change([index](LLSD& d){LLSD faq;faq["question"]="New question";faq["answer"]="";d["blocks"][index]["faq"].append(faq);},true);});
        }
        if(block["type"].asString()=="featured"||block["type"].asString()=="new_arrivals"||block["type"].asString()=="best_sellers"||block["type"].asString()=="sale")for(const auto& item:llsd::inArray(state["items"]))
        {
            const auto ident=item["id"].asString();bool chosen=false;for(const auto& key:llsd::inArray(block["items"]))chosen=chosen||key.asString()==ident;
            button(std::string(chosen?"Included · ":"Include · ")+item["name"].asString(),[index,ident,chosen](Impl& s){s.change([index,ident,chosen](LLSD& d){auto& list=d["blocks"][index]["items"];if(!list.isArray())list=LLSD::emptyArray();if(chosen){for(S32 i=0;i<list.size();++i)if(list[i].asString()==ident){list.erase(i);break;}}else if(list.size()<80)list.append(ident);},true);});
        }
        button("Remove this block",[index](Impl& s){if(s.design["blocks"].size()>1)s.change([index](LLSD& d){d["blocks"].erase(index);},true);});
        info("Move and duplicate blocks on the left. Prices, Buy, Owned, item names and badges remain controlled by the platform.");
    }
    void assetFields()
    {
        heading("Original artwork and crops");info("Upload originals rather than decoration atlases. Processing creates supported 1×/2×/4× tiers; undersized artwork uses a clean fallback.");
        select("Artwork slot",LLSD(uploadRole),{"logo","thumbnail","banner","background","gallery","sticker","video"},[](Impl& s,const LLSD& v){s.uploadRole=v.asString();});
        input("Image description",uploadAlt,[](Impl& s,const std::string& v){s.uploadAlt=v;});
        input("Focal X (0 to 1)",llformat("%.2f",focalX),[](Impl& s,const std::string& v){try{s.focalX=llclamp(std::stod(v),0.,1.);}catch(const std::exception&){};});
        input("Focal Y (0 to 1)",llformat("%.2f",focalY),[](Impl& s,const std::string& v){try{s.focalY=llclamp(std::stod(v),0.,1.);}catch(const std::exception&){};});
        button("Choose and upload artwork",[](Impl& s){s.upload();});button("Refresh processing results",[](Impl& s){s.refreshAssets();});
        for(const auto& asset:llsd::inArray(state["assets"]))info((asset["alt"].asString().empty()?asset["role"].asString():asset["alt"].asString())+" · "+asset["state"].asString()+(asset["low_resolution"].asBoolean()?" · Replace with a larger original.":""));
        info("The web crop tool also shows desktop, tablet, mobile and in-viewer safe areas. Both editors save the same document.");
    }
    void refreshAssets()
    {
        request("editor?store="+id,LLSD(),[](Impl& s,const LLSD& result){if(result.has("error")){s.message=result["error"].asString();return;}s.state["assets"]=result["assets"];s.dirty=true;s.message="Artwork processing state refreshed.";});
    }
    void upload()
    {
        const auto handle=view.getHandle();const auto generation=epoch;const auto role=uploadRole,alt=uploadAlt;const F64 fx=focalX,fy=focalY;
        LLFilePickerReplyThread::startPicker([handle,generation,role,alt,fx,fy](const std::vector<std::string>& files,LLFilePicker::ELoadFilter,LLFilePicker::ESaveFilter)
        {
            auto* editor=dynamic_cast<Editor*>(handle.get());if(!editor||!editor->mState||editor->mState->epoch!=generation||files.size()!=1)return;
            const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
            const auto file=files[0];editor->mState->message="Reading the original artwork in the background…";
            main->postTo(worker,[file,role]()->std::string
            {
                llifstream input(file,std::ios::binary|std::ios::ate);if(!input)return {};
                const auto length=input.tellg();if(length<=0||length>(role=="video"?12:8)*1024*1024)return {};
                std::vector<U8> bytes(static_cast<std::size_t>(length));input.seekg(0);input.read(reinterpret_cast<char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
                return input?LLBase64::encode(bytes.data(),bytes.size()):std::string();
            },[handle,generation,role,alt,fx,fy](const std::string& encoded)
            {
                auto* editor=dynamic_cast<Editor*>(handle.get());if(!editor||!editor->mState||!editor->mState->current()||editor->mState->epoch!=generation)return;
                auto& state=*editor->mState;if(encoded.empty()){state.message="Choose an image up to 8 MiB, or a short video up to 12 MiB.";return;}
                LLSD body;body["role"]=role;body["alt"]=alt;body["focal"][0]=fx;body["focal"][1]=fy;body["image"]=encoded;
                state.request("asset",body,[](Impl& s,const LLSD& result){s.message=result.has("error")?result["error"].asString():"Artwork queued privately. Refresh results when processing finishes.";});
            });
        },uploadRole=="video"?LLFilePicker::FFLOAD_ALL:LLFilePicker::FFLOAD_IMAGE,false);
    }
    void publishFields()
    {
        heading("History, review and publishing");info("Restoring creates a new private draft. Platform approval applies only to the exact version reviewed; it never approves later edits automatically.");
        S32 entries=0;for(const auto& entry:llsd::inArray(state["versions"]))
        {
            if(++entries>30)break;const auto key=entry["id"].asString(),status=entry["state"].asString();heading("Revision "+entry["revision"].asString()+" · "+status);
            if(entry["review_note"].isString())info(entry["review_note"].asString());
            button("Restore as new draft",[key](Impl& s){LLSD body;body["version"]=key;body["revision"]=s.revision;s.request("restore",body,[](Impl& state,const LLSD& result){if(result.has("error")){state.message=result["error"].asString();return;}state.load(state.id);});});
            if(state["owner"].asBoolean()&&(status=="draft"||status=="rejected"))
                button("Submit this version for platform review",[key](Impl& s){LLSD args;args["MESSAGE"]="I have rights to all uploaded artwork and accept the current creator terms. Submit this saved version for review?";const auto handle=s.view.getHandle();const auto generation=s.epoch;LLNotificationsUtil::add("GenericAlertYesCancel",args,LLSD(),[handle,generation,key](const LLSD& notice,const LLSD& reply){auto* editor=dynamic_cast<Editor*>(handle.get());if(!editor||!editor->mState||editor->mState->epoch!=generation||LLNotificationsUtil::getSelectedOption(notice,reply)!=0)return false;LLSD body;body["version"]=key;body["rights"]=true;editor->mState->request("submit",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Submitted to the platform owner. Your live store is unchanged.";});return false;});});
            if(state["owner"].asBoolean()&&status=="approved")button("Publish this approved version",[key](Impl& s){LLSD body;body["version"]=key;s.request("publish",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Approved store design published.";});});
        }
        if(state["owner"].asBoolean())button("Unpublish customization",[](Impl& s){s.request("unpublish",LLSD::emptyMap(),[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Standard store presentation restored. Products and purchases remain available.";});});
    }
    void teamFields()
    {
        heading("Team and temporary looks");info("Team editors can edit drafts only. You control publishing, schedules and access. Temporary looks automatically revert to the normal published version.");
        for(const auto& person:llsd::inArray(state["team"]))
        {info(person["display_name"].asString());if(state["owner"].asBoolean()){const auto peer=person["key"];button("Remove this editor",[peer](Impl& s){LLSD body;body["avatar"]=peer;body["enabled"]=false;s.request("team",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Editor access removed.";});});}}
        if(state["owner"].asBoolean())button("Choose a resident to invite as editor",[](Impl& s)
        {
            const auto handle=s.view.getHandle();const auto generation=s.epoch;
            LLFloaterAvatarPicker::show([handle,generation](const uuid_vec_t& ids,const std::vector<LLAvatarName>&)
            {auto* editor=dynamic_cast<Editor*>(handle.get());if(!editor||!editor->mState||editor->mState->epoch!=generation||ids.size()!=1)return;LLSD body;body["avatar"]=ids[0];body["enabled"]=true;editor->mState->request("team",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Editor invited. They can open My store in Creator Stores.";});},false,true,true);
        });
        for(const auto& schedule:llsd::inArray(state["schedules"]))
        {info("Temporary look · "+LLDate(F64(schedule["starts"].asReal())).asString()+" to "+LLDate(F64(schedule["ends"].asReal())).asString());const auto key=schedule["id"];button("Cancel this scheduled look",[key](Impl& s){LLSD body;body["schedule"]=key;s.request("cancel_schedule",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Scheduled look cancelled.";});});}
        if(state["owner"].asBoolean())
        {
            std::vector<std::pair<std::string,LLSD>> versions;for(const auto& version:llsd::inArray(state["versions"]))if(version["state"].asString()=="approved")versions.emplace_back("Approved revision "+version["revision"].asString(),version["id"]);
            select("Temporary approved look",LLSD(scheduleVersion),versions,[](Impl& s,const LLSD& v){s.scheduleVersion=v.asString();});
            input("Start in UTC (2026-12-01T18:00:00Z)",scheduleStarts,[](Impl& s,const std::string& v){s.scheduleStarts=v;});input("Automatic reversion in UTC",scheduleEnds,[](Impl& s,const std::string& v){s.scheduleEnds=v;});
            button("Schedule temporary look",[](Impl& s){LLDate starts,ends;if(!starts.fromString(s.scheduleStarts)||!ends.fromString(s.scheduleEnds)){s.message="Use complete UTC dates such as 2026-12-01T18:00:00Z.";return;}LLSD body;body["version"]=s.scheduleVersion;body["starts"]=static_cast<S32>(starts.secondsSinceEpoch());body["ends"]=static_cast<S32>(ends.secondsSinceEpoch());s.request("schedule",body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Temporary look scheduled. The normal design returns automatically.";});});
        }
    }
    void collectionFields()
    {
        const LLSD& doc=design;
        heading("Collections");std::vector<std::pair<std::string,LLSD>> groups;
        for(S32 i=0;i<doc["collections"].size();++i)groups.emplace_back(doc["collections"][i]["name"].asString(),LLSD(i));
        select("Edit collection",LLSD(collectionIndex),groups,[](Impl& s,const LLSD& v){s.collectionIndex=v.asInteger();s.dirty=true;});
        if(collectionIndex>=0&&collectionIndex<doc["collections"].size())
        {
            const S32 i=collectionIndex;const auto& group=doc["collections"][i];input("Collection name",group["name"].asString(),[i](Impl& s,const std::string& v){s.change([i,v](LLSD& d){d["collections"][i]["name"]=v;});});
            chooseImage("Collection banner",group["banner"]["asset"],"banner",[i](Impl& s,const LLSD& v){s.change([i,v](LLSD& d){if(v.asString().empty())d["collections"][i].erase("banner");else d["collections"][i]["banner"]=imageRef(v);});});
            S32 shown=0;for(const auto& item:llsd::inArray(state["items"]))
            {
                if(++shown>80)break;const auto key=item["id"].asString();bool chosen=false;for(const auto& value:llsd::inArray(group["items"]))chosen=chosen||value.asString()==key;
                button(std::string(chosen?"Included · ":"Include · ")+item["name"].asString(),[i,key,chosen](Impl& s){s.change([i,key,chosen](LLSD& d){auto& list=d["collections"][i]["items"];if(chosen){for(S32 index=0;index<list.size();++index)if(list[index].asString()==key){list.erase(index);break;}}else if(list.size()<80)list.append(key);},true);});
            }
        }
        button("Add collection",[](Impl& s){if(s.design["collections"].size()>=24)return;s.change([](LLSD& d){LLSD group;group["id"]="collection_"+LLUUID::generateNewID().asString();group["name"]="New collection";group["items"]=LLSD::emptyArray();d["collections"].append(group);},true);});
    }
    void stickerFields()
    {
        const LLSD& doc=design;
        heading("Store stickers");info("Stickers sit behind cards by default. Foreground decoration is click-through and masked away from content and purchase controls.");
        chooseImage("Add an uploaded sticker",LLSD(""),"sticker",[](Impl& s,const LLSD& value){if(value.asString().empty()||s.design["stickers"].size()>=Policy::stickerLimit)return;s.change([value](LLSD& d){LLSD sticker;sticker["id"]="sticker_"+LLUUID::generateNewID().asString();sticker["image"]=imageRef(value);sticker["x"]=.05;sticker["y"]=.2;sticker["width"]=.12;sticker["rotation"]=0.;sticker["opacity"]=1.;sticker["layer"]="behind";d["stickers"].append(sticker);},true);});
        for(S32 i=0;i<doc["stickers"].size();++i)
        {heading("Sticker "+std::to_string(i+1));for(const auto* key:{"x","y","width","rotation","opacity"})input(key,doc["stickers"][i][key].asString(),[i,key](Impl& s,const std::string& text){try{const F64 value=std::stod(text);s.change([i,key,value](LLSD& d){d["stickers"][i][key]=value;});}catch(const std::exception&){};});select("Layer",doc["stickers"][i]["layer"],{"behind","front"},[i](Impl& s,const LLSD& value){s.change([i,value](LLSD& d){d["stickers"][i]["layer"]=value;});});button("Remove this sticker",[i](Impl& s){s.change([i](LLSD& d){d["stickers"].erase(i);},true);});}
    }
};

Editor::Editor(const LLSD& key):LLFloater(key),mState(std::make_unique<Impl>(*this)){}
Editor::~Editor()=default;
bool Editor::postBuild()
{
    mState->fields=getChild<LLPanel>("fields");mState->scroll=getChild<LLScrollContainer>("fields_scroll");
    auto* add=getChild<LLComboBox>("add_block");for(const auto& type:types)add->add(type,type);
    add->setCommitCallback([this](LLUICtrl* caller,const LLSD&){if(mState->design["blocks"].size()>=Policy::blockLimit)return;const auto type=caller->getValue().asString();mState->change([type](LLSD& d){LLSD block;block["id"]="block_"+LLUUID::generateNewID().asString();block["type"]=type;block["title"]=type;block["visible"]=true;d["blocks"].append(block);},true);});
    getChild<LLComboBox>("section")->setCommitCallback([this](LLUICtrl*,const LLSD&){mState->dirty=true;});
    getChild<LLComboBox>("stores")->setCommitCallback([this](LLUICtrl* caller,const LLSD&){if(mState->pending){mState->message="Save or resolve your current draft before switching stores.";return;}mState->load(caller->getValue().asString());});
    getChild<LLScrollListCtrl>("blocks")->setCommitOnSelectionChange(true);
    getChild<LLScrollListCtrl>("blocks")->setCommitCallback([this](LLUICtrl*,const LLSD&){mState->selected=getChild<LLScrollListCtrl>("blocks")->getSelectedValue().asString();getChild<LLComboBox>("section")->setValue("block");mState->dirty=true;});
    getChild<LLButton>("save")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->save();});
    getChild<LLButton>("preview")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mState->pending||mState->saving){mState->previewAfterSave=true;mState->save();}else RPStoreBuilder::preview(mState->id);});
    getChild<LLButton>("web")->setClickedCallback([this](LLUICtrl*,const LLSD&){LLWeb::loadURL(mState->base+"/store-studio#editor/"+mState->id);});
    getChild<LLButton>("connect")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect();});
    getChild<LLButton>("check")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->request("check",LLSD::emptyMap(),[](Impl& s,const LLSD& result){if(result.has("error")){s.message=result["error"].asString();return;}std::string text="Protected text and purchase controls. ";for(const auto& issue:llsd::inArray(result["messages"]))text+=issue["message"].asString()+"\n";LLSD args;args["MESSAGE"]=text;LLNotificationsUtil::add("GenericAlert",args);});});
    getChild<LLButton>("up")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->move(-1);});getChild<LLButton>("down")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->move(1);});
    getChild<LLButton>("duplicate")->setClickedCallback([this](LLUICtrl*,const LLSD&){const S32 i=mState->selectedIndex();if(i<0||mState->design["blocks"].size()>=Policy::blockLimit)return;mState->change([i](LLSD& d){auto block=llsd_clone(d["blocks"][i]);block["id"]="block_"+LLUUID::generateNewID().asString();d["blocks"].insert(i+1,block);},true);});
    getChild<LLButton>("undo")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->history(false);});getChild<LLButton>("redo")->setClickedCallback([this](LLUICtrl*,const LLSD&){mState->history(true);});return true;
}
void Editor::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);auto& s=*mState;++s.epoch;s.state.clear();s.design.clear();s.undo.clear();s.redo.clear();s.pending=s.saving=false;s.needsBlocks=true;s.revision=0;s.agent=gAgent.getID();s.login=gAgent.getSessionID();s.base=AurexaShopAPI::endpoint();s.token=AurexaShopAccount::token();s.id=key["store"].asString();s.dirty=true;
    if(s.token.empty()){s.message="Connect your existing Aelo account to manage creator stores.";return;}s.mine();
}
void Editor::onClose(bool quitting){if(!quitting)mState->save();LLFloater::onClose(quitting);}
void Editor::draw()
{
    auto& s=*mState;if(!isMinimized())
    {
        if(timeNow()>=s.nextIdentity&&!s.current()){++s.epoch;s.state.clear();s.design.clear();s.undo.clear();s.redo.clear();s.needsBlocks=true;s.agent=gAgent.getID();s.login=gAgent.getSessionID();s.base=AurexaShopAPI::endpoint();s.token=AurexaShopAccount::token();s.pending=s.saving=false;s.dirty=true;if(!s.token.empty())s.mine();else s.message="Reconnect your Aelo account to continue.";}
        if(timeNow()>=s.nextIdentity)s.nextIdentity=timeNow()+.25;
        if(s.needsBlocks)s.blocks();if(s.dirty)s.build();if(s.pending&&s.saveAt>0.&&timeNow()>=s.saveAt)s.save();
        if(s.shown!=s.message){s.shown=s.message;getChild<LLTextBox>("status")->setText(s.message);}
        getChild<LLButton>("connect")->setEnabled(s.token.empty());
    }LLFloater::draw();
}
bool Editor::handleKeyHere(KEY key,MASK mask)
{
    if(mask==MASK_CONTROL&&(key=='Z'||key=='Y')&&!dynamic_cast<LLLineEditor*>(gFocusMgr.getKeyboardFocus())&&!dynamic_cast<LLTextEditor*>(gFocusMgr.getKeyboardFocus()))
    {mState->history(key=='Y');return true;}return LLFloater::handleKeyHere(key,mask);
}
void Editor::reshape(S32 w,S32 h,bool parent){LLFloater::reshape(w,h,parent);if(mState)mState->dirty=true;}
}
