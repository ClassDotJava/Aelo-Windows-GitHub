// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llrpstorebuilder.h"
#include "llrpstorebuilderpolicy.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexashop.h"
#include "llaurexacomponents.h"
#include "llaurexarp.h"
#include "llagent.h"
#include "llaelooriginmotion.h"
#include "llavatarnamecache.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llcommandhandler.h"
#include "lldir.h"
#include "lldate.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llmutelist.h"
#include "llnotificationsutil.h"
#include "llpanel.h"
#include "llrender.h"
#include "llscrollcontainer.h"
#include "llsdutil.h"
#include "lltextbox.h"
#include "llui.h"
#include "lluictrlfactory.h"
#include "lluicolortable.h"
#include "llurlregistry.h"
#include "lluri.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llweb.h"
#include "workqueue.h"
#include <cmath>
#include <cctype>
#include <map>
#include <optional>
#include <set>
#include <cstring>

namespace RPStoreBuilder
{
namespace
{
constexpr const char* browserName="rp_creator_stores";
F64 now(){return LLFrameTimer::getElapsedSeconds();}
LLColor4 surface(){LLColor4 value=LLUIColorTable::instance().getColor("AurexaControl");value.mV[3]=1.f;return value;}
F32 luminance(const LLColor4& c){auto f=[](F32 v){return v<=.04045f?v/12.92f:std::pow((v+.055f)/1.055f,2.4f);};return .2126f*f(c.mV[0])+.7152f*f(c.mV[1])+.0722f*f(c.mV[2]);}
LLColor4 readable(const char* token){const LLColor4 preferred=LLUIColorTable::instance().getColor(token);const F32 bg=luminance(surface()),fg=luminance(preferred);if((llmax(bg,fg)+.05f)/(llmin(bg,fg)+.05f)>=4.5f)return preferred;return bg>.179f?LLColor4::black:LLColor4::white;}
LLColor4 ink(){return readable("AurexaText");}
LLColor4 muted(){return readable("AurexaMuted");}
std::string label(const LLSD& value,const std::string& fallback="Creator")
{
    auto text=value.asString();if(text.empty()||text.size()>1000||LLUUID::validate(text))return fallback;return text;
}
LLColor4 color(const LLSD& value)
{
    const auto text=value.asString();if(text.size()!=7||text[0]!='#')return surface();
    for(std::size_t i=1;i<text.size();++i)if(!std::isxdigit(static_cast<unsigned char>(text[i])))return surface();
    return LLColor4(F32(std::stoul(text.substr(1,2),nullptr,16))/255.f,F32(std::stoul(text.substr(3,2),nullptr,16))/255.f,F32(std::stoul(text.substr(5,2),nullptr,16))/255.f,1.f);
}
struct Motion{S32 frame=0;bool active=false;};
struct RawTile{LLPointer<LLImageRaw> image;S32 bottom=0,content=0,gutter=0;};
struct Decoded{std::vector<RawTile> tiles;S32 width=0,height=0;std::size_t bytes=0;};
struct Tile{LLUIImagePtr image;S32 bottom=0,content=0,gutter=0;};
struct Pixels{std::vector<Tile> tiles;S32 width=0,height=0;F64 touched=0.;std::size_t bytes=0;};
class Art final:public LLPanel
{
public:
    explicit Art(const LLPanel::Params& p):LLPanel(p){}
    std::string key,path,digest,stillPath,stillDigest;S32 expectedWidth=0,expectedHeight=0,frames=1,columns=1,cellWidth=0,cellHeight=0,shrink=1,stillWidth=0,stillHeight=0;
    F32 fps=1.f,opacity=1.f,rotation=0.f,focalX=.5f,focalY=.5f;std::string shape;bool cover=true,masked=false,fallback=true;LLColor4 accent=LLColor4(.25f,.3f,.45f,1.f);
    std::vector<LLRect> regions;
    std::shared_ptr<Pixels> pixels;std::shared_ptr<Motion> clock;
    void draw() override
    {
        if(masked){for(const auto& region:regions){LLLocalClipRect clip(region);paint();}}
        else paint();
        LLPanel::draw();
    }
    void paint()
    {
        const auto rect=getLocalRect();
        if(!pixels||pixels->tiles.empty())
        {
            if(!masked&&fallback)gl_rect_2d(rect,accent%(getDrawContext().mAlpha*opacity));return;
        }
        const S32 frame=frames>1&&clock&&clock->active?S32(F32(clock->frame)*fps/12.f)%frames:0;
        const S32 rows=(frames+columns-1)/columns;
        F32 u0=frames>1?F32(frame%columns)/F32(columns):0.f,u1=frames>1?F32(frame%columns+1)/F32(columns):1.f;
        F32 v1=frames>1?1.f-F32(frame/columns)/F32(rows):1.f,v0=frames>1?1.f-F32(frame/columns+1)/F32(rows):0.f;
        if(frames>1){const F32 du=.5f/llmax(1,pixels->width),dv=.5f/llmax(1,pixels->height);u0+=du;u1-=du;v0+=dv;v1-=dv;}
        const F32 iw=frames>1?F32(cellWidth):F32(pixels->width),ih=frames>1?F32(cellHeight):F32(pixels->height);
        F32 w=F32(rect.getWidth()),h=F32(rect.getHeight()),left=0.f,bottom=0.f;
        const F32 scale=cover?llmax(w/llmax(1.f,iw),h/llmax(1.f,ih)):llmin(w/llmax(1.f,iw),h/llmax(1.f,ih));
        if(cover)
        {
            const F32 du=(u1-u0)*(1.f-w/llmax(1.f,iw*scale)),dv=(v1-v0)*(1.f-h/llmax(1.f,ih*scale));
            u0+=du*focalX;u1-=du*(1.f-focalX);v0+=dv*(1.f-focalY);v1-=dv*focalY;
        }
        else{left=(w-iw*scale)*.5f;bottom=(h-ih*scale)*.5f;w=iw*scale;h=ih*scale;}
        gGL.color4f(1.f,1.f,1.f,getDrawContext().mAlpha*opacity);
        std::optional<AurexaProfileDraw::Placed> turned(std::in_place,w*.5f,h*.5f,rotation,1.f,1.f,w*.5f,h*.5f);
        const F32 radius=shape=="circle"?llmin(w,h)*.5f:shape=="squircle"?llmin(w,h)*.3f:shape=="rounded"?llmin(w,h)*.15f:0.f;
        for(const auto& tile:pixels->tiles)
        {
        auto* texture=tile.image->getImage().get();if(!texture)continue;
        const F32 sourceBottom=v0*pixels->height,sourceHeight=(v1-v0)*pixels->height;
        const F32 lo=llmax(sourceBottom,F32(tile.bottom)),hi=llmin(v1*pixels->height,F32(tile.bottom+tile.content));if(hi<=lo)continue;
        const F32 bandBottom=bottom+(lo-sourceBottom)/llmax(1.f,sourceHeight)*h,bandTop=bottom+(hi-sourceBottom)/llmax(1.f,sourceHeight)*h;
        gGL.getTexUnit(0)->bind(texture);
        auto vertex=[&](F32 x,F32 y){const F32 sx=(u0+(u1-u0)*(x-left)/llmax(1.f,w))*pixels->width,sy=(v0+(v1-v0)*(y-bottom)/llmax(1.f,h))*pixels->height;gGL.texCoord2f(sx/texture->getWidth(),(sy-tile.bottom+tile.gutter)/texture->getHeight());gGL.vertex2f(x,y);};
        auto triangle=[&](Policy::Point a,Policy::Point b,Policy::Point c){const Policy::Point input[3]={a,b,c};Policy::Point clipped[8];const int count=Policy::clipTriangle(input,bandBottom,bandTop,clipped);for(int i=1;i+1<count;++i){vertex(clipped[0].x,clipped[0].y);vertex(clipped[i].x,clipped[i].y);vertex(clipped[i+1].x,clipped[i+1].y);}};
        gGL.begin(LLRender::TRIANGLES);
        if(radius<=0.f){triangle({left,bottom},{left+w,bottom},{left+w,bottom+h});triangle({left,bottom},{left+w,bottom+h},{left,bottom+h});}
        else
        {
            const Policy::Point center{left+w*.5f,bottom+h*.5f};Policy::Point previous{left+w,bottom+h-radius};
            for(S32 corner=0;corner<4;++corner)for(S32 step=0;step<=12;++step)
            {
                const F32 angle=(F32(corner)*90.f+F32(step)*7.5f)*DEG_TO_RAD;
                const F32 x=left+(corner==0||corner==3?w-radius:radius),y=bottom+(corner<2?h-radius:radius);
                const Policy::Point point{x+std::cos(angle)*radius,y+std::sin(angle)*radius};triangle(center,previous,point);previous=point;
            }
            triangle(center,previous,{left+w,bottom+h-radius});
        }
        gGL.end();
        }
        turned.reset();
    }
};
class Backing final:public LLPanel
{
public:
    explicit Backing(const LLPanel::Params& p):LLPanel(p){}
    void draw() override{gl_rect_2d(getLocalRect(),surface()%getDrawContext().mAlpha);LLPanel::draw();}
};
class ProductArt final:public LLPanel
{
public:
    explicit ProductArt(const LLPanel::Params& p):LLPanel(p){}
    std::string item;
    void draw()override{const auto image=AurexaShop::storeItemPreview(item,false);if(image.notNull()){const F32 scale=llmin(F32(getRect().getWidth())/llmax(1,image->getWidth()),F32(getRect().getHeight())/llmax(1,image->getHeight()));const S32 w=S32(image->getWidth()*scale),h=S32(image->getHeight()*scale);image->draw((getRect().getWidth()-w)/2,(getRect().getHeight()-h)/2,w,h,LLColor4::white%getDrawContext().mAlpha);}LLPanel::draw();}
};
void web(const std::string& page){const auto base=AurexaShopAPI::endpoint();if(!base.empty())LLWeb::loadURL(base+page);}
class StoreLink final:public LLCommandHandler
{
public:
    StoreLink():LLCommandHandler("aelo_store",UNTRUSTED_CLICK_ONLY){}
    bool handle(const LLSD& tokens,const LLSD&,const std::string&,LLMediaCtrl*) override
    {if(tokens.size()>1)return false;const auto id=tokens.size()?tokens[0].asString():"";if(!id.empty()&&!Policy::store(id))return false;open(id);return true;}
};
class PreviewLink final:public LLCommandHandler
{
public:
    PreviewLink():LLCommandHandler("aelo_store_preview",UNTRUSTED_CLICK_ONLY){}
    bool handle(const LLSD& tokens,const LLSD&,const std::string&,LLMediaCtrl*)override
    {if(tokens.size()!=1||!Policy::store(tokens[0].asString()))return false;preview(tokens[0].asString());return true;}
};
class EditorLink final:public LLCommandHandler
{
public:
    EditorLink():LLCommandHandler("aelo_store_edit",UNTRUSTED_CLICK_ONLY){}
    bool handle(const LLSD& tokens,const LLSD&,const std::string&,LLMediaCtrl*)override
    {if(tokens.size()>1)return false;const auto id=tokens.size()?tokens[0].asString():"";if(!id.empty()&&!Policy::store(id))return false;edit(id);return true;}
};
}

bool enabled(){return gSavedSettings.getBOOL("AeloStoreBuilderEnabled");}
void registerLinks(){static StoreLink handler;static PreviewLink editorPreview;static EditorLink editor;(void)handler;(void)editorPreview;(void)editor;}
void open(const std::string& store){if(!enabled()){web("/shop#stores");return;}LLSD key;key["store"]=store;LLFloaterReg::showInstance(store.empty()?browserName:"rp_creator_store",key);}
void edit(const std::string& store){if(!enabled()){web("/store-studio");return;}LLSD key;key["store"]=store;LLFloaterReg::showInstance("rp_store_editor",key);}
void preview(const std::string& store){LLSD key;key["store"]=store;key["draft"]=true;LLFloaterReg::showInstance("rp_creator_store",key);}
void draftSaved(const std::string& store){LLSD key;key["store"]=store;key["draft"]=true;if(auto* view=LLFloaterReg::findTypedInstance<Browser>("rp_creator_store",key);view&&view->isInVisibleChain())view->refreshDraft();}

struct Browser::Impl
{
    Browser& view;LLPanel* document=nullptr;LLScrollContainer* scroll=nullptr;Art* backdrop=nullptr;
    LLSD page,detail,disk;LLUUID agent,login;std::string base,token,selected,nextCursor,lastMaturity;std::vector<std::string> cursors{""};std::size_t cursor=0;
    std::map<std::string,std::shared_ptr<Pixels>> cache;std::map<std::string,F64> failed;std::set<std::string> pending;
    std::vector<Art*> artwork;std::shared_ptr<Motion> motion=std::make_shared<Motion>();
    std::vector<Art*> slides;S32 slideIndex=0,slideInterval=10;F64 slideAt=0.;
    std::vector<std::pair<Art*,Art*>> hoverCards;
    std::map<std::string,S32> targets;
    U64 generation=0;F64 nextImages=0.,nextRefresh=0.,nextMotion=0.,nextIdentity=0.;bool dirty=false,busy=false,offline=false,draft=false;
    S32 width=1000,height=600,y=16;std::string message="Browse independent Aelo creator stores.",shownMessage,presentation="custom";
    std::vector<LLRect> protectedAreas;
    // Up to your Second Life maturity setting; the rating you chose on the Aelo
    // website (your account) decides what is actually shown, wherever you stand.
    std::string maturity()const{return gAgent.prefersAdult()?"adult":gAgent.prefersMature()?"moderate":"general";}
    explicit Impl(Browser& v):view(v){}
    bool current()const{return agent==gAgent.getID()&&login==gAgent.getSessionID()&&base==AurexaShopAPI::endpoint()&&token==AurexaShopAccount::token();}
    LLRect rect(S32 left,S32 top,S32 w,S32 h)const{return LLRect(left,height-top,left+w,height-top-h);}
    void clear(){++generation;pending.clear();failed.clear();for(auto* art:artwork)art->pixels.reset();cache.clear();motion->active=false;busy=false;}
    void diskCache(bool save)
    {
        const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
        const auto path=gDirUtilp->getExpandedFilename(LL_PATH_CACHE,"aelo-store-directory-"+AurexaShopAPI::sha256(base+agent.asString())+".json");
        const auto handle=view.getHandle();const auto account=agent,session=login;const auto address=base;
        if(save)
        {
            LLSD sanitized;sanitized["saved_at"]=LLDate::now().secondsSinceEpoch();sanitized["stores"]=LLSD::emptyArray();
            for(const auto& store:llsd::inArray(page["stores"]))
            {LLSD card;for(const auto* field:{"id","name","description","tagline","creator_key","followers"})card[field]=store[field];sanitized["stores"].append(card);}
            disk=sanitized;main->postTo(worker,[path,sanitized]{return AurexaRP::writeJSON(path,sanitized);},[](bool){});
        }
        else main->postTo(worker,[path]{return AurexaRP::readJSON(path,128*1024);},[handle,account,session,address](LLSD cached)
        {
            auto* browser=dynamic_cast<Browser*>(handle.get());if(!browser||!browser->mState)return;
            auto& s=*browser->mState;
            if(!s.current()||s.agent!=account||s.login!=session||s.base!=address||!cached["stores"].isArray()||cached["stores"].size()>Policy::pageLimit||LLDate::now().secondsSinceEpoch()-cached["saved_at"].asReal()>86400.)return;
            s.disk=cached;if(s.offline){s.page=cached;s.dirty=true;}
        });
    }
    void request(const std::string& path,const LLSD& body,std::function<void(Impl&,const LLSD&)> done)
    {
        if(!current()){message="The Aelo account changed. Reopen Creator Stores.";return;}
        const auto handle=view.getHandle();const auto stamp=generation;const auto account=agent,session=login;const auto authorization=token;
        const auto address=path+(path.find('?')==std::string::npos?"?":"&")+"maturity="+maturity();
        AurexaShopAPI::request(base,address,token,body,[handle,stamp,account,session,authorization,done](LLSD result)
        {
            auto* browser=dynamic_cast<Browser*>(handle.get());if(!browser||!browser->mState)return;auto& state=*browser->mState;
            if(!state.current()||stamp!=state.generation||state.agent!=account||state.login!=session||state.token!=authorization)return;
            done(state,result);
        });
    }
    void browse(bool reset=true)
    {
        if(reset){cursors={""};cursor=0;}selected.clear();detail.clear();++generation;pending.clear();busy=true;offline=false;draft=false;dirty=true;
        const auto q=LLURI::escape(view.getChild<LLLineEditor>("search")->getText());
        const auto category=LLURI::escape(view.getChild<LLLineEditor>("category")->getText());
        const auto sort=view.getChild<LLComboBox>("sort")->getValue().asString();
        request("/v1/store-builder/directory?q="+q+"&category="+category+"&sort="+sort+"&cursor="+LLURI::escape(cursors[cursor]),LLSD(),[](Impl& state,const LLSD& result)
        {
            state.busy=false;
            if(result.has("error")){state.offline=true;state.page=state.disk;state.dirty=true;state.message=result["error"].asString()+" · Cached store names only; reconnect for current artwork, prices and purchases. Legacy shop remains available.";state.nextCursor.clear();return;}
            if(!result["stores"].isArray()||result["stores"].size()>Policy::pageLimit){state.message="The store directory response was invalid.";return;}
            state.page=result;state.diskCache(true);state.nextCursor=result["next_cursor"].asString();state.dirty=true;state.message="Choose a store to open its native page. Prices and purchases use the normal Aelo checkout.";
        });
    }
    void select(const std::string& id)
    {
        if(!Policy::store(id)||busy)return;const bool refresh=selected==id&&detail["version"].isString();selected=id;if(!refresh){++generation;pending.clear();}busy=true;message="Opening store…";
        request(std::string("/v1/store-builder/")+(draft?"preview":"page")+"?store="+id,LLSD(),[](Impl& state,const LLSD& result)
        {
            state.busy=false;
            if(result.has("error")||!result["design"].isMap()||result["items"].size()>500||result["design"]["blocks"].size()>Policy::blockLimit)
            {state.clear();state.detail.clear();state.page.clear();state.selected.clear();state.dirty=true;state.message=result.has("error")?result["error"].asString():"This store could not be displayed safely.";return;}
            const LLUUID creator(result["creator_key"].asString());
            if(creator.notNull()&&LLMuteList::getInstance()->isMuted(creator)){state.detail.clear();state.selected.clear();state.dirty=true;state.message="This creator is blocked in your viewer.";return;}
            if(state.detail["version"]!=result["version"])state.clear();state.detail=result;state.dirty=true;state.offline=false;state.nextRefresh=now()+llclamp(result["expires_in"].asInteger(),1,60);
            state.message="Store presentation is local. Checkout, prices, badges and Owned state are supplied by Aelo.";
        });
    }
    void action(const std::string& name,const LLSD& fields=LLSD())
    {
        if(token.empty()){AurexaShopAccount::connect();message="Connect your Aelo account, then try again.";return;}
        LLSD body=fields;body["store"]=selected;
        request("/v1/store-builder/"+name,body,[](Impl& state,const LLSD& result){state.message=result.has("error")?result["error"].asString():"Store updated.";if(!result.has("error")){state.busy=false;state.select(state.selected);}});
    }
    LLButton* button(const std::string& text,S32 x,S32 top,S32 w,std::function<void(Impl&)> work)
    {
        LLButton::Params p;p.name("store_action");p.rect(rect(x,top,w,30));p.label(text);auto* b=LLUICtrlFactory::create<LLButton>(p);
        const auto handle=view.getHandle();b->setClickedCallback([handle,work](LLUICtrl*,const LLSD&){if(auto* browser=dynamic_cast<Browser*>(handle.get());browser&&browser->mState)work(*browser->mState);});
        document->addChild(b);return b;
    }
    void text(const std::string& value,S32 x,S32 top,S32 w,S32 h,bool heading=false,bool secondary=false)
    {
        const LLSD& read=detail;const auto family=read["design"]["style"]["fonts"].asString();const char* face=family=="mono"?"Monospace":heading&&family=="gothic"?"AurexaGothic":heading&&family=="editorial"?"AurexaCafe":"SansSerif";
        const auto* font=LLFontGL::getFont(LLFontDescriptor(face,heading?"Large":"Medium",LLFontGL::NORMAL));
        LLTextBox::Params p;p.name("store_text");p.rect(rect(x,top,w,h));p.initial_value(value);p.wrap(true);p.plain_text(true);p.parse_urls(false);p.use_ellipses(true);p.text_color(secondary?muted():ink());p.font(font?font:LLFontGL::getFontSansSerif());auto* control=LLUICtrlFactory::create<LLTextBox>(p);control->setToolTip(value);document->addChild(control);
    }
    Backing* backing(S32 x,S32 top,S32 w,S32 h)
    {LLPanel::Params p;p.name("store_backing");p.rect(rect(x,top,w,h));auto* panel=new Backing(p);document->addChild(panel);protectedAreas.push_back(rect(x-4,top-4,w+8,h+8));return panel;}
    Art* art(const LLSD& reference,const LLSD& data,S32 x,S32 top,S32 w,S32 h,bool cover=true,const std::string& shape={})
    {
        const auto id=reference["asset"].asString();const auto meta=data["assets"][id];LLSD chosen;
        const F32 scale=LLUI::getScaleFactor().mV[0];
        auto sufficient=[&](S32 iw,S32 ih){if(iw<=0||ih<=0)return false;const F32 target=cover?llmax(F32(w)/iw,F32(h)/ih):llmin(F32(w)/iw,F32(h)/ih);return target*scale<=1.0001f;};
        for(const auto& variant:llsd::inArray(meta["variants"]))if(variant["tier"].asInteger()>0&&sufficient(variant["width"].asInteger(),variant["height"].asInteger())&&
            (chosen.isUndefined()||variant["width"].asInteger()<chosen["width"].asInteger()))chosen=variant;
        LLPanel::Params p;p.name("store_artwork");p.rect(rect(x,top,w,h));p.mouse_opaque(false);auto* panel=new Art(p);panel->clock=motion;panel->shape=shape;panel->cover=cover;panel->accent=color(data["accent"].isString()?data["accent"]:data["design"]["style"]["accent"]);
        const auto focal=reference["focal"].isArray()?reference["focal"]:meta["focal"];if(focal.size()==2){panel->focalX=llclamp(F32(focal[0].asReal()),0.f,1.f);panel->focalY=llclamp(F32(focal[1].asReal()),0.f,1.f);}
        if(Policy::asset(id)&&chosen.isMap())
        {
            const auto file=chosen["file"].asString();
            if(file=="tier-1.png"||file=="tier-2.png"||file=="tier-4.png")
            {
                panel->path="/v1/store-builder/image/"+id+"/"+file;panel->key=panel->path;panel->digest=chosen["sha256"].asString();panel->expectedWidth=chosen["width"].asInteger();panel->expectedHeight=chosen["height"].asInteger();
            }
            const auto animation=meta["animation"];
            panel->stillPath=panel->path;panel->stillDigest=panel->digest;panel->stillWidth=panel->expectedWidth;panel->stillHeight=panel->expectedHeight;
            if(animation.isMap()&&animation["frames"].asInteger()>1&&animation["frames"].asInteger()<=24&&
               animation["columns"].asInteger()==4&&sufficient(animation["cell"][0].asInteger(),animation["cell"][1].asInteger())&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&presentation=="custom")
            {
                panel->path="/v1/store-builder/image/"+id+"/animation.png";panel->key=panel->path;panel->digest=animation["sha256"].asString();
                panel->expectedWidth=animation["width"].asInteger();panel->expectedHeight=animation["height"].asInteger();
                panel->frames=animation["frames"].asInteger();panel->columns=4;panel->cellWidth=animation["cell"][0].asInteger();panel->cellHeight=animation["cell"][1].asInteger();panel->fps=F32(animation["fps"].asReal());
                while(panel->shrink<4&&panel->cellWidth%(panel->shrink*2)==0&&panel->cellHeight%(panel->shrink*2)==0&&sufficient(panel->cellWidth/(panel->shrink*2),panel->cellHeight/(panel->shrink*2)))panel->shrink*=2;
                panel->key+="#"+std::to_string(panel->shrink);
            }
        }
        document->addChild(panel);artwork.push_back(panel);return panel;
    }
    void listing(const LLSD& item,const LLSD& data,S32 x,S32 top,S32 w)
    {
        backing(x,top,w,286);LLPanel::Params p;p.name("listing_art");p.rect(rect(x+14,top+12,w-28,104));p.mouse_opaque(false);auto* art=new ProductArt(p);art->item=item["id"].asString();document->addChild(art);
        const auto name=label(item["name"],"Item");text(name,x+14,top+128,w-28,42,true);
        text(label(data["creator_name"]),x+14,top+176,w-28,22,false,true);
        text("L$"+item["price"].asString()+" · "+label(data["design"]["maturity"],"General"),x+14,top+208,w-28,22);
        const auto id=item["id"].asString();const bool owned=AurexaShopAccount::owns(id);
        if(owned)text("Owned",x+14,top+246,w-28,24);
        else button("Buy in Aelo",x+14,top+240,w-28,[id](Impl&){AurexaShopAccount::buy(id);});
    }
    void build()
    {
        dirty=false;artwork.clear();slides.clear();hoverCards.clear();targets.clear();slideIndex=0;slideAt=now();protectedAreas.clear();delete backdrop;backdrop=nullptr;document->deleteAllChildren();width=llmax(1,scroll->getRect().getWidth()-20);height=100000;document->reshape(width,height,false);y=16;
        presentation=view.getChild<LLComboBox>("presentation")->getValue().asString();const LLSD overrides=gSavedPerAccountSettings.getLLSD("AeloStoreOverrides");if(!selected.empty()&&overrides[selected].isString())presentation=overrides[selected].asString();
        if(detail.isMap()&&detail["design"].isMap())buildStore();else buildDirectory();
        const S32 used=y+24,delta=height-used;
        for(auto* child:*document->getChildList())child->translate(0,-delta);
        height=used;document->reshape(width,height,false);nextImages=0.;
    }
    void buildDirectory()
    {
        const auto plan=Policy::grid(width,static_cast<S32>(page["stores"].size()));S32 index=0;
        for(const auto& data:llsd::inArray(page["stores"]))
        {
            if(index>=Policy::pageLimit)break;const auto id=data["id"].asString();if(!Policy::store(id))continue;
            const LLUUID creator(data["creator_key"].asString());if(creator.notNull()&&LLMuteList::getInstance()->isMuted(creator))continue;
            const S32 x=16+(index%plan.columns)*(plan.cell+16),top=16+(index/plan.columns)*282;
            auto* card=backing(x,top,plan.cell,266);const auto thumb=data["thumbnail"];LLSD image=data["logo"];
            if(thumb["mode"].asString()=="custom")image=thumb["image"];
            else if(thumb["mode"].asString()=="banner")image=data["banner"];
            if(thumb["mode"].asString()=="collage")
            {
                AurexaShop::registerStoreItems(data["featured"]);S32 cell=0;for(const auto& item:llsd::inArray(data["featured"]))
                {LLPanel::Params p;p.name("store_featured_thumbnail");p.rect(rect(x+8+(cell%2)*(plan.cell-16)/2,top+8+(cell/2)*58,(plan.cell-20)/2,54));p.mouse_opaque(false);auto* preview=new ProductArt(p);preview->item=item["id"].asString();document->addChild(preview);if(++cell==4)break;}
            }
            else
            {
                auto* normal=art(image,data,x+8,top+8,plan.cell-16,116,thumb["mode"].asString()!="logo");
                if(thumb["hover"].isMap()){auto* hover=art(thumb["hover"],data,x+8,top+8,plan.cell-16,116);hover->setVisible(false);hoverCards.emplace_back(normal,hover);}
            }
            text(label(data["name"],"Creator store"),x+14,top+136,plan.cell-28,28,true);
            text(label(data["tagline"],label(data["description"],"Original details by an independent creator.")),x+14,top+170,plan.cell-28,30,false,true);
            text(data["followers"].asString()+" followers"+(data["badges"].size()?" · "+label(data["badges"][0]["label"],"Aelo badge"):""),x+14,top+202,plan.cell-28,18,false,true);
            const auto anchor=card->getHandle();button("Open store",x+14,top+220,plan.cell-28,[id,anchor](Impl&){if(auto* card=anchor.get()){AeloOriginMotion::ScopedWidget origin(*card);RPStoreBuilder::open(id);}else RPStoreBuilder::open(id);});++index;
        }
        y=16+((index+plan.columns-1)/plan.columns)*282;
        if(!index){text(offline?"Offline. Reconnect or use the Legacy shop.":"No stores match. Try a different search, category or sort.",24,24,width-48,80,true);y=124;}
    }
    void buildStore()
    {
        const auto& data=detail;const auto design=data["design"],branding=design["branding"];AurexaShop::registerStoreItems(data["items"]);
        const bool plain=presentation=="plain";
        if(!plain)
        {
            const auto bg=design["viewer_background"].isMap()?design["viewer_background"]:design["background"];
            backdrop=art(presentation=="custom"?bg["image"]:LLSD(),data,0,0,scroll->getRect().getWidth(),scroll->getRect().getHeight());
            backdrop->accent=color(bg["color"]);document->removeChild(backdrop);view.addChildInBack(backdrop);backdrop->setShape(scroll->getRect());
        }
        const S32 inset=20,available=width-40;const auto hero=design["hero"];
        if(!plain&&hero["images"].isArray()&&hero["images"].size())
        {const S32 h=llmin(260,available/4);S32 index=0;for(const auto& image:llsd::inArray(hero["images"])) {auto* slide=art(image,data,inset,y,available,h);slide->setVisible(index++==0);slides.push_back(slide);if(hero["mode"].asString()!="slideshow"||index==5)break;}slideInterval=llclamp(hero["interval"].asInteger(),8,30);y+=h+12;}
        if(!plain&&(!hero["heading"].asString().empty()||!hero["text"].asString().empty()))
        {
            backing(inset,y,available,132);text(hero["heading"].asString(),inset+14,y+10,available-28,34,true);text(hero["text"].asString(),inset+14,y+48,available-28,34);S32 x=inset+14;
            for(const auto& action:llsd::inArray(hero["actions"]))
            {const auto target=action["target"]["type"].asString()+":"+action["target"]["id"].asString();button(action["label"].asString(),x,y+90,llmin(220,(available-42)/2),[target](Impl& state){if(auto found=state.targets.find(target);found!=state.targets.end())state.scroll->scrollToShowRect(LLRect(0,state.height-found->second,state.width,state.height-found->second-80));});x+=llmin(220,(available-42)/2)+14;}y+=144;
        }
        if(!plain&&hero["mode"].asString()=="video"){button("View muted banner · "+LLURI(base).authority(),inset,y,llmin(available,600),[](Impl& state){web("/creator-stores#store/"+state.selected);});y+=44;}
        backing(inset,y,available,148);
        if(!plain&&design["logo"].isMap())art(design["logo"],data,inset+12,y+12,84,84,true,design["logo"]["shape"].asString());
        text(label(data["name"],"Creator store"),inset+110,y+12,available-126,32,true);
        text(label(branding["tagline"],label(data["description"],"Original Aelo decorations")),inset+110,y+48,available-126,38,false,true);
        std::string creatorName=label(data["creator_name"]);LLAvatarName actual;const LLUUID creator(data["creator_key"].asString());if(creator.notNull()&&LLAvatarNameCache::get(creator,&actual))creatorName=actual.getDisplayName();
        text(creatorName,inset+110,y+88,available-126,22,false,true);
        button(data["following"].asBoolean()?"Following":"Follow",inset+12,y+112,120,[](Impl& state){LLSD body;body["following"]=!state.detail["following"].asBoolean();body["favorite"]=state.detail["favorite"];state.action("follow",body);});
        button(data["favorite"].asBoolean()?"Favorited":"Favorite",inset+144,y+112,120,[](Impl& state){LLSD body;body["favorite"]=!state.detail["favorite"].asBoolean();body["following"]=state.detail["following"];state.action("follow",body);});
        if(data["can_edit"].asBoolean())button("Edit store",inset+276,y+112,120,[](Impl& state){edit(state.selected);});
        y+=164;
        button(plain?"Show this store’s design":"Hide this store’s design",inset,y,llmin(available,280),[](Impl& state){auto overrides=gSavedPerAccountSettings.getLLSD("AeloStoreOverrides");if(overrides.size()>=256&&!overrides.has(state.selected))overrides=LLSD::emptyMap();overrides[state.selected]=state.presentation=="plain"?"custom":"plain";gSavedPerAccountSettings.setLLSD("AeloStoreOverrides",overrides);state.dirty=true;});y+=44;
        for(const auto& badge:llsd::inArray(data["badges"]))
        {backing(inset,y,available,34);text(label(badge["label"],"Aelo badge"),inset+12,y+6,available-24,26);y+=42;}
        if(branding["announcement"].isString()&&!branding["announcement"].asString().empty())
        {backing(inset,y,available,62);text(branding["announcement"].asString(),inset+12,y+10,available-24,44);y+=74;}
        S32 count=0;
        for(const auto& block:llsd::inArray(design["blocks"]))
        {
            if(++count>Policy::blockLimit)break;if(!block["visible"].asBoolean())continue;const auto type=block["type"].asString();if(type=="hero")continue;
            if(type=="spacer"){y+=llclamp(block["height"].asInteger(),8,128);continue;}
            if(type=="divider"){backing(inset,y,available,2);y+=22;continue;}
            const auto title=label(block["title"],type=="new_arrivals"?"New arrivals":type=="best_sellers"?"Best sellers":type);
            if(type=="sale")targets["sale:sale"]=y;
            backing(inset,y,available,48);text(title,inset+14,y+10,available-28,32,true);y+=48;
            if(!plain&&block["banner"].isMap()){const S32 h=llmin(240,available/4);art(block["banner"],data,inset,y,available,h);y+=h+16;}
            if(type=="featured"||type=="new_arrivals"||type=="best_sellers"||type=="sale")
            {
                const S32 columns=llclamp(block["columns"].asInteger()?block["columns"].asInteger():3,1,llmax(1,available/240)),cell=(available-16*(columns-1))/columns;S32 index=0;
                std::vector<LLSD> sorted;for(const auto& item:llsd::inArray(data["items"]))sorted.push_back(item);
                const auto sort=block["sort"].isString()?block["sort"].asString():type=="best_sellers"?"best":"new";
                std::stable_sort(sorted.begin(),sorted.end(),[sort](const LLSD& a,const LLSD& b){if(sort=="name")return a["name"].asString()<b["name"].asString();if(sort=="price")return a["price"].asInteger()<b["price"].asInteger();return sort=="best"?a["sale_count"].asInteger()>b["sale_count"].asInteger():a["created_at"].asReal()>b["created_at"].asReal();});
                for(const auto& item:sorted)
                {
                    if(index>=24)break;bool include=!block["items"].isArray()||!block["items"].size();
                    for(const auto& ref:llsd::inArray(block["items"]))include=include||ref.asString()==item["id"].asString();
                    if(block["collection"].isString()){bool member=false;for(const auto& group:llsd::inArray(design["collections"]))if(group["id"]==block["collection"])for(const auto& ref:llsd::inArray(group["items"]))member=member||ref==item["id"];include=include&&member;}
                    if(!include)continue;targets["item:"+item["id"].asString()]=y+(index/columns)*302;listing(item,data,inset+(index%columns)*(cell+16),y+(index/columns)*302,cell);++index;
                }
                if(!index){backing(inset,y,available,60);text(label(branding["empty_message"],"New pieces are on their way."),inset+14,y+12,available-28,40);y+=72;}
                else y+=((index+columns-1)/columns)*302;
            }
            else if(type=="gallery")
            {
                const S32 cols=llmax(1,available/240),cell=(available-16*(cols-1))/cols;S32 index=0;
                for(const auto& image:llsd::inArray(block["images"]))
                {if(index>=12)break;art(image,data,inset+(index%cols)*(cell+16),y+(index/cols)*(cell+16),cell,cell);++index;}
                y+=((index+cols-1)/cols)*(cell+16);
            }
            else if(type=="faq")
            {
                for(const auto& qa:llsd::inArray(block["faq"]))
                {backing(inset,y,available,116);text(label(qa["question"],"Question"),inset+14,y+10,available-28,32,true);text(qa["answer"].asString(),inset+14,y+50,available-28,58);y+=128;}
            }
            else if(type=="collections")
            {
                for(const auto& collection:llsd::inArray(design["collections"]))
                {
                    targets["collection:"+collection["id"].asString()]=y;backing(inset,y,available,56);text(label(collection["name"],"Collection"),inset+14,y+10,available-28,36,true);y+=64;
                    if(!plain&&collection["banner"].isMap()){const S32 h=llmin(240,available/4);art(collection["banner"],data,inset,y,available,h);y+=h+16;}
                    const S32 cols=llmax(1,available/240),cell=(available-16*(cols-1))/cols;S32 index=0;
                    for(const auto& item:llsd::inArray(data["items"]))
                    {bool include=false;for(const auto& ref:llsd::inArray(collection["items"]))include=include||ref==item["id"];if(!include)continue;listing(item,data,inset+(index%cols)*(cell+16),y+(index/cols)*302,cell);if(++index==4)break;}y+=((index+cols-1)/cols)*302;
                }
            }
            else if(type=="links"||type=="contact"||type=="video")
            {
                if(block["text"].isString()){backing(inset,y,available,70);text(block["text"].asString(),inset+14,y+10,available-28,52);y+=78;}
                for(const auto& item:llsd::inArray(block["links"]))
                {
                    const auto url=item["url"].asString();text(label(item["label"],"Store link"),inset+14,y,available-28,26);
                    const auto host=LLURI(url).authority();button("Open "+(host.empty()?"in-world location":host),inset+14,y+30,llmin(available-28,480),[url](Impl&){LLWeb::loadURL(url);});y+=78;
                }
                if(type=="video"&&block["video_url"].isString())
                {const auto url=block["video_url"].asString();button("Open official video · "+LLURI(url).authority(),inset+14,y,llmin(available-28,540),[url](Impl&){LLWeb::loadURL(url);});y+=42;}
            }
            else if(type=="reviews")
            {
                for(const auto& review:llsd::inArray(data["reviews"]))
                {backing(inset,y,available,100);text(label(review["display_name"],"Customer")+" · "+review["stars"].asString()+"/5",inset+14,y+8,available-28,26);text(review["body"].asString(),inset+14,y+40,available-28,50);y+=112;}
            }
            else
            {
                std::string body=block["text"].asString();if(type=="about"&&body.empty())body=branding["description"].asString();
                for(const auto& paragraph:llsd::inArray(block["rich_text"]))
                {body+="\n";for(const auto& run:llsd::inArray(paragraph["runs"]))body+=run["text"].asString();}
                const S32 lines=llclamp(static_cast<S32>(body.size())/llmax(20,available/9)+3,3,24),h=lines*20;
                backing(inset,y,available,h+24);text(body,inset+14,y+12,available-28,h);y+=h+36;
            }
            y+=16;
        }
        backing(inset,y,available,128);text("Prices, Owned state, verified badges and checkout are controlled by Aelo. Moderate and Adult stores follow the content rating you choose on the Aelo website, up to your Second Life maturity setting.",inset+14,y+12,available-28,44,false,true);
        if(data["rates"]["configured"].asBoolean())text("Platform commission: "+llformat("%.2f",data["rates"]["commission_bps"].asReal()/100.)+"% · Creator payouts follow the accepted terms.",inset+14,y+60,available-28,30,false,true);
        button("Report this store",inset+14,y+92,180,[](Impl& state){web("/creator-stores#store/"+state.selected);});y+=144;
        if(presentation=="custom")for(const auto& sticker:llsd::inArray(design["stickers"]))
        {
            const S32 size=llclamp(S32(sticker["width"].asReal()*width),16,width/2);
            auto* panel=art(sticker["image"],data,S32(sticker["x"].asReal()*width),S32(sticker["y"].asReal()*y),size,size,false);
            panel->fallback=false;panel->rotation=F32(sticker["rotation"].asReal());panel->opacity=F32(sticker["opacity"].asReal());
            if(sticker["layer"].asString()=="behind"){document->removeChild(panel);document->addChildInBack(panel);}
            else
            {
                panel->masked=true;panel->regions={panel->getLocalRect()};
                for(auto hole:protectedAreas)
                {
                    hole.translate(-panel->getRect().mLeft,-panel->getRect().mBottom);std::vector<LLRect> next;
                    for(const auto& region:panel->regions)
                    {
                        LLRect cut=region;cut.intersectWith(hole);if(cut.isEmpty()){next.push_back(region);continue;}
                        for(const auto& piece:{LLRect(region.mLeft,region.mTop,region.mRight,cut.mTop),LLRect(region.mLeft,cut.mBottom,region.mRight,region.mBottom),LLRect(region.mLeft,cut.mTop,cut.mLeft,cut.mBottom),LLRect(cut.mRight,cut.mTop,region.mRight,cut.mBottom)})if(!piece.isEmpty())next.push_back(piece);
                    }
                    panel->regions=std::move(next);if(panel->regions.size()>512){panel->regions.clear();break;}
                }
            }
        }
    }
    void imageFailed(const std::string& key)
    {
        pending.erase(key);failed[key]=now()+30.;
        for(auto* panel:artwork)if(panel->key==key&&panel->frames>1)
        {
            panel->path=panel->stillPath;panel->key=panel->path;panel->digest=panel->stillDigest;
            panel->expectedWidth=panel->stillWidth;panel->expectedHeight=panel->stillHeight;panel->frames=1;panel->shrink=1;panel->pixels.reset();
        }
        nextImages=0.;
    }
    void images()
    {
        const auto visible=scroll->getVisibleContentRect();
        for(auto* panel:artwork)if(!panel->getVisible()||(panel!=backdrop&&!panel->getRect().overlaps(visible)))panel->pixels.reset();
        for(auto* panel:artwork)
        {
            if(!panel->getVisible()||(panel!=backdrop&&!panel->getRect().overlaps(visible))||panel->path.empty())continue;
            if(auto found=cache.find(panel->key);found!=cache.end()){found->second->touched=now();panel->pixels=found->second;continue;}
            if(!pending.empty()||(failed.contains(panel->key)&&failed[panel->key]>now()))continue;
            const auto path=panel->path,key=panel->key,digest=panel->digest;const S32 w=panel->expectedWidth,h=panel->expectedHeight,shrink=panel->shrink;
            if(w<=0||h<=0||std::size_t(w)*std::size_t(h)*4>Policy::decodeBudget||Policy::uploadBytes(w/shrink,h/shrink)>Policy::gpuBudget){imageFailed(key);continue;}
            pending.insert(key);const auto handle=view.getHandle();const auto session=login;const U64 epoch=generation;const auto authorization=token;
            AurexaShopAPI::storeImage(base,path+"?maturity="+maturity(),token,[handle,session,epoch,authorization,key,digest,w,h,shrink](LLSD result)
            {
                auto* browser=dynamic_cast<Browser*>(handle.get());if(!browser||!browser->mState)return;auto& state=*browser->mState;
                if(!state.current()||session!=state.login||epoch!=state.generation||authorization!=state.token)return;
                const auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");
                if(!main||!worker||!result["image"].isBinary()){state.imageFailed(key);return;}
                const auto bytes=result["image"].asBinary();
                main->postTo(worker,[bytes,digest,w,h,shrink]()->std::shared_ptr<Decoded>
                {
                    if(AurexaShopAPI::sha256(std::string(bytes.begin(),bytes.end()))!=digest||std::size_t(w)*std::size_t(h)*4>Policy::decodeBudget)return nullptr;
                    LLPointer<LLImagePNG> png=new LLImagePNG;png->allocateData(static_cast<S32>(bytes.size()));std::copy(bytes.begin(),bytes.end(),png->getData());
                    LLPointer<LLImageRaw> raw=new LLImageRaw;
                    if(!png->decode(raw,0.f)||raw->getWidth()!=w||raw->getHeight()!=h||raw->getComponents()<1||raw->getComponents()>4)return nullptr;
                    if(shrink>1&&!raw->scale(w/shrink,h/shrink,true))return nullptr;
                    auto result=std::make_shared<Decoded>();result->width=raw->getWidth();result->height=raw->getHeight();result->bytes=Policy::uploadBytes(result->width,result->height);
                    if(result->bytes>Policy::gpuBudget)return nullptr;
                    const S32 paddedWidth=Policy::power2(result->width),components=raw->getComponents();
                    for(S32 bottom=0;bottom<result->height;)
                    {
                        const auto band=Policy::strip(result->height,bottom);LLPointer<LLImageRaw> padded=new LLImageRaw(static_cast<U16>(paddedWidth),static_cast<U16>(band.height),4);
                        if(!padded->getData())return nullptr;
                        for(S32 y=0;y<band.height;++y)
                        {
                            const U8* source=raw->getData()+std::size_t(Policy::sourceRow(band,y,result->height))*result->width*components;
                            U8* target=padded->getData()+std::size_t(y)*paddedWidth*4;
                            for(S32 x=0;x<paddedWidth;++x)
                            {
                                const U8* pixel=source+std::size_t(llmin(x,result->width-1))*components;
                                target[0]=pixel[0];target[1]=components<3?pixel[0]:pixel[1];target[2]=components<3?pixel[0]:pixel[2];target[3]=components==2?pixel[1]:components==4?pixel[3]:255;target+=4;
                            }
                        }
                        result->tiles.push_back({padded,bottom,band.content,band.gutter});bottom+=band.content;
                    }
                    return result;
                },[handle,session,epoch,key](std::shared_ptr<Decoded> raw)
                {
                    auto* browser=dynamic_cast<Browser*>(handle.get());if(!browser||!browser->mState)return;auto& current=*browser->mState;
                    if(!current.current()||session!=current.login||epoch!=current.generation)return;current.pending.erase(key);
                    if(!raw||!browser->isInVisibleChain()||!gGLManager.mInited){current.imageFailed(key);return;}
                    const auto bytes=raw->bytes;std::size_t used=0;for(const auto& entry:current.cache)used+=entry.second->bytes;
                    while(!current.cache.empty()&&used+bytes>Policy::gpuBudget)
                    {
                        auto oldest=current.cache.end();for(auto it=current.cache.begin();it!=current.cache.end();++it)if(it->second.use_count()==1&&(oldest==current.cache.end()||it->second->touched<oldest->second->touched))oldest=it;
                        if(oldest==current.cache.end()){current.imageFailed(key);return;}used-=oldest->second->bytes;current.cache.erase(oldest);
                    }
                    auto entry=std::make_shared<Pixels>();entry->width=raw->width;entry->height=raw->height;entry->bytes=bytes;entry->touched=now();
                    for(const auto& tile:raw->tiles)
                    {
                        if(tile.image->getWidth()>gGLManager.mGLMaxTextureSize||tile.image->getHeight()>gGLManager.mGLMaxTextureSize){current.imageFailed(key);return;}
                        auto texture=LLViewerTextureManager::getLocalTexture(tile.image.get(),false);texture->setAddressMode(LLTexUnit::TAM_CLAMP);texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                        entry->tiles.push_back({new LLUIImage("store_pixels",texture.get()),tile.bottom,tile.content,tile.gutter});
                    }
                    current.cache[key]=entry;current.nextImages=0.;
                });
            });
        }
    }
};

Browser::Browser(const LLSD& key):LLFloater(key),mState(std::make_unique<Impl>(*this)){}
Browser::~Browser()=default;
void Browser::refreshDraft(){if(mState->draft&&mState->current()&&!mState->busy)mState->select(mState->selected);}
bool Browser::postBuild()
{
    auto& state=*mState;state.document=getChild<LLPanel>("document");state.scroll=getChild<LLScrollContainer>("body");
    getChild<LLButton>("directory")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(!mState->selected.empty())RPStoreBuilder::open();else mState->browse();});
    getChild<LLButton>("my_store")->setClickedCallback([](LLUICtrl*,const LLSD&){edit();});
    getChild<LLButton>("connect")->setClickedCallback([](LLUICtrl*,const LLSD&){AurexaShopAccount::connect();});
    getChild<LLButton>("legacy")->setClickedCallback([](LLUICtrl*,const LLSD&){web("/shop#stores");});
    for(const auto* id:{"search","sort","category"})getChild<LLUICtrl>(id)->setCommitCallback([this](LLUICtrl*,const LLSD&){mState->browse();});
    getChild<LLComboBox>("presentation")->setCommitCallback([this](LLUICtrl*,const LLSD&){mState->dirty=true;});
    getChild<LLButton>("next")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mState->nextCursor.empty())return;mState->cursors.resize(mState->cursor+1);mState->cursors.push_back(mState->nextCursor);++mState->cursor;mState->browse(false);});
    getChild<LLButton>("previous")->setClickedCallback([this](LLUICtrl*,const LLSD&){if(mState->cursor){--mState->cursor;mState->browse(false);}else mState->browse();});
    return true;
}
void Browser::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);mState->clear();mState->agent=gAgent.getID();mState->login=gAgent.getSessionID();mState->base=AurexaShopAPI::endpoint();mState->token=AurexaShopAccount::token();
    mState->disk.clear();mState->lastMaturity=mState->maturity();mState->diskCache(false);
    reshape(getRect().getWidth(),getRect().getHeight(),false);
    mState->detail.clear();mState->page.clear();mState->dirty=true;mState->draft=key["draft"].asBoolean();
    if(key["store"].isString()&&Policy::store(key["store"].asString()))mState->select(key["store"].asString());else mState->browse();
}
void Browser::onClose(bool quitting){mState->clear();LLFloater::onClose(quitting);}
void Browser::draw()
{
    auto& state=*mState;
    if(!isMinimized())
    {
        const auto rating=state.maturity();if(state.lastMaturity!=rating){state.lastMaturity=rating;state.clear();const auto store=state.selected;state.detail.clear();state.page.clear();state.dirty=true;if(store.empty())state.browse();else state.select(store);}
        if(now()>=state.nextIdentity&&!state.current()){state.clear();state.agent=gAgent.getID();state.login=gAgent.getSessionID();state.base=AurexaShopAPI::endpoint();state.token=AurexaShopAccount::token();state.detail.clear();state.page.clear();state.disk.clear();state.diskCache(false);state.browse();}
        if(state.dirty)state.build();
        if(now()>=state.nextIdentity)state.nextIdentity=now()+.25;const bool motionTick=now()>=state.nextMotion;
        if(motionTick){state.motion->active=gFocusMgr.getAppHasFocus()&&!gSavedSettings.getBOOL("AurexaReducedMotion")&&getVisible()&&state.presentation=="custom";if(state.motion->active)++state.motion->frame;state.nextMotion=now()+1./12.;}
        if(state.slides.size()>1&&state.motion->active&&now()-state.slideAt>=state.slideInterval)
        {
            auto* current=state.slides[state.slideIndex];S32 x=0,y=0;LLUI::getInstance()->getMousePositionLocal(current,&x,&y);
            if(!current->getLocalRect().pointInRect(x,y)&&current->getRect().overlaps(state.scroll->getVisibleContentRect()))
            {current->setVisible(false);state.slideIndex=(state.slideIndex+1)%static_cast<S32>(state.slides.size());state.slides[state.slideIndex]->setVisible(true);state.nextImages=0.;}state.slideAt=now();
        }
        if(now()>=state.nextImages){state.images();state.nextImages=now()+.15;}
        if(motionTick)for(const auto& pair:state.hoverCards)
        {S32 x=0,y=0;LLUI::getInstance()->getMousePositionLocal(pair.first,&x,&y);const bool hover=state.motion->active&&pair.first->getLocalRect().pointInRect(x,y);if(pair.second->getVisible()!=hover){pair.first->setVisible(!hover);pair.second->setVisible(hover);state.nextImages=0.;}}
        if(!state.selected.empty()&&!state.busy&&state.nextRefresh>0.&&now()>=state.nextRefresh)state.select(state.selected);
        if(state.shownMessage!=state.message){state.shownMessage=state.message;getChild<LLTextBox>("status")->setText(state.message);}
        getChild<LLButton>("connect")->setEnabled(state.token.empty());getChild<LLButton>("next")->setEnabled(!state.busy&&state.selected.empty()&&!state.nextCursor.empty());getChild<LLButton>("previous")->setEnabled(!state.busy&&(state.cursor>0||!state.selected.empty()));
    }
    else state.motion->active=false;
    LLFloater::draw();
}
void Browser::reshape(S32 w,S32 h,bool fromParent)
{
    LLFloater::reshape(w,h,fromParent);if(!mState||!mState->document)return;
    const bool compact=w<850;const S32 bodyTop=compact?174:132;
    getChild<LLLineEditor>("search")->setShape(LLRect(20,h-86,compact?w/2-8:280,h-116));
    getChild<LLComboBox>("sort")->setShape(LLRect(compact?w/2+8:292,h-86,compact?w-20:452,h-116));
    getChild<LLLineEditor>("category")->setShape(LLRect(compact?20:464,h-(compact?128:86),compact?w/2-8:614,h-(compact?158:116)));
    getChild<LLComboBox>("presentation")->setShape(LLRect(compact?w/2+8:626,h-(compact?128:86),compact?w-20:766,h-(compact?158:116)));
    getChild<LLScrollContainer>("body")->setShape(LLRect(0,h-bodyTop,w,70));
    getChild<LLTextBox>("status")->setShape(LLRect(20,60,llmax(220,w-320),10));
    getChild<LLButton>("previous")->setShape(LLRect(w-290,54,w-156,24));getChild<LLButton>("next")->setShape(LLRect(w-144,54,w-20,24));mState->dirty=true;
}
}
