// SPDX-License-Identifier: LGPL-2.1-only
// Wild Card is a child of the live HUD. The hand and both quick windows share
// one layout, so a card's rotated hit surface follows it throughout a deal.
namespace WildCard
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using Icon = AeloIcons::Icon;
using Entry = AeloSidekickCollection::Entry;
enum Control : S32
{
    Inventory, Outfits, Camera, Chat, Places,
    Profile, Location, Talk, Sound, Options, Deck, Fold, PrevHand, MainHand, NextHand, PinTools,
    Wallet, Inbox,
    LeftClose, LeftBack, LeftNext, LeftRow,
    RightClose=LeftRow+6, RightBack, RightNext, RightRow, PinRow=RightRow+6, Count=PinRow+6
};
constexpr const char* titles[] = {
    "Inventory", "Outfits", "Camera", "Chat", "Places", "My profile",
    "Current region and landmarks", "Microphone", "Card sounds", "Wild Card settings",
    "All tools", "Fold hand", "Previous hand", "Return to first hand", "Next hand", "Pin tools to your hand",
    "L$ balance · buy L$", "Conversations and unread messages"
};
static_assert(sizeof(titles)/sizeof(titles[0])==LeftClose);
constexpr S32 none=-1;
constexpr S32 handSize=5;
constexpr S32 pinLimit=4*handSize;
constexpr S32 perPage=6;
constexpr S32 base[] = {LeftClose,RightClose};
constexpr const char* finishes[] = {"Garnet","Emerald","Onyx"};
const auto gold=rgb(0xf4d28f);
const auto cream=rgb(0xfff2cf);
const auto shadow=rgb(0x08080a);
const auto garnet=rgb(0x8b1826);
F32 unit(F32 t) { return llclamp(t,0.f,1.f); }
F32 smooth(F32 t) { t=unit(t);return t*t*(3.f-2.f*t); }

void label(const std::string& text,S32 x,S32 y,S32 space,const LLColor4& color,
           F32 size=1.f,bool left=false,bool display=false)
{
    if(space<6 || text.empty())return;
    const auto* font=display?LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD))
                            :LLFontGL::getFontSansSerifBold();
    print(utf8str_to_wstring(text),x,y,color,space,size,left?LLFontGL::LEFT:LLFontGL::HCENTER,font,true);
}
void plate(const LLRect& r,F32 radius,const LLColor4& fill)
{
    if(!r.isEmpty())AurexaProfileDraw::rounded(r,radius,fill,fill);
}

// UI coordinates are y-up. Atlas coordinates use pixel edges from the top left.
// The 2048 square contains two complete hands, three backs, a chip and the crest.
struct Card
{
    F32 x=0.f,y=0.f,w=0.f,h=0.f,angle=0.f,bend=0.f;
    LLVector2 point(F32 u,F32 v) const
    {
        const F32 a=(u-.5f)*w,b=(v-.5f)*h+(4.f*u*(1.f-u)-.5f)*bend;
        const F32 c=std::cos(angle),s=std::sin(angle);
        return LLVector2(x+c*a-s*b,y+s*a+c*b);
    }
    bool contains(S32 px,S32 py) const
    {
        const F32 c=std::cos(angle),s=std::sin(angle);
        const F32 a=std::abs((px-x)*c+(py-y)*s),b=std::abs((py-y)*c-(px-x)*s);
        return w>1.f && a<w*.46f && b<h*.48f;
    }
    LLRect bounds() const {return centered(ll_round(x),ll_round(y),ll_round(.91f*w),ll_round(.94f*h));}
};

class Table
{
    AeloSidekickArt::Flight::Plate mPlate;
public:
    explicit Table(const char* path="aurexa/signature/wildcard-cards.png"):mPlate{path}{}
    LLUIImagePtr texture;
    void bind() { texture=mPlate.get(); }
    void image(S32 id,const Card& card,const LLColor4& color=LLColor4::white,F32 ink=1.f) const
    {
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return;
        const auto& clip=texture->getClipRegion();
        const auto vertex=[&](F32 u,F32 v)
        {
            const F32 s=(384.f*(id%5)+1.f+382.f*u)/2048.f;
            const F32 t=(512.f*(id/5)+1.f+510.f*(1.f-v))/2048.f;
            const auto p=card.point(u,v);
            gGL.texCoord2f(clip.mLeft+s*clip.getWidth(),clip.mTop-t*clip.getHeight());
            gGL.vertex2f(p.mV[0],p.mV[1]);
        };
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv(color.mV);
        const S32 strips=ink<1.f?34:std::abs(card.bend)>.05f?12:1;
        // Both the paper curve and capillary ink boundary follow the printed UVs.
        const auto edge=[ink](F32 u){
            return ink>=1.f?1.f:unit(ink*1.38f-.19f+.09f*std::sin(u*17.f+ink*6.f)+.07f*std::sin(80.f*u)+.03f*std::cos(39.f*u));
        };
        for(S32 j=0;j<strips;++j)
        {
            const F32 l=F32(j)/strips,r=F32(j+1)/strips,a=edge(l),b=edge(r);
            vertex(l,0);vertex(r,0);vertex(r,b);
            vertex(l,0);vertex(r,b);vertex(l,a);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    void crest(const LLRect& r,F32 light) const
    {
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return;
        const auto& clip=texture->getClipRegion();
        const auto vertex=[&](F32 u,F32 v)
        {
            gGL.texCoord2f(clip.mLeft+(1153.f+766.f*u)*clip.getWidth()/2048.f,
                           clip.mTop-(1537.f+276.f*(1.f-v))*clip.getHeight()/2048.f);
            gGL.vertex2f(r.mLeft+u*r.getWidth(),r.mBottom+v*r.getHeight());
        };
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4f(1.f,1.f,1.f,light);
        vertex(0,0);vertex(1,0);vertex(1,1);vertex(0,0);vertex(1,1);vertex(0,1);
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    // Sheen follows the foil stock and stays inside the rounded face.
    void glint(const Card& c,F32 phase,F32 intensity) const
    {
        if(phase<0.f || phase>1.f || intensity<=0.f)return;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        const auto vertex=[&](F32 u,F32 v)
        {
            const auto p=c.point(llclamp(u,.077f,.923f),v);
            const F32 strength=unit(1.f-std::abs(u-(phase*1.8f-.40f+(v-.5f)*.54f))/.15f);
            const F32 tint=std::sin(v*6.f+phase*4.f);
            gGL.color4f(.88f+.12f*tint,.96f-.06f*tint,.82f-.18f*tint,strength*intensity);
            gGL.vertex2f(p.mV[0],p.mV[1]);
        };
        for(S32 i=0;i<2;++i)
        {
            const F32 a=phase*1.8f-.40f+(i-1)*.15f;
            vertex(a-.24f,.055f);vertex(a-.09f,.055f);vertex(a+.39f,.945f);
            vertex(a-.24f,.055f);vertex(a+.39f,.945f);vertex(a+.24f,.945f);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
};

struct Window
{
    struct Row
    {
        Icon icon;
        std::string text,detail;
        std::function<void()> action;
        const RPToolCatalog::Tool* pin;
    };
    S32 id=none,offset=0,visible=0;
    F32 opened=0.f;
    LLRect area;
    std::string title,caption;
    std::vector<Row> rows;
    void add(Icon icon,const std::string& text,std::function<void()> fn,const std::string& detail={},
             const RPToolCatalog::Tool* pin=nullptr)
    {
        rows.push_back({icon,text,detail,std::move(fn),pin});
    }
};
#include "llaelowildcardpocket.inc"
#include "llaelowildcarddealer.h"

class Hud final : public LLPanel
{
    friend class Dealer;
    Pocket* mPocket=nullptr;
    Dealer* mDealer=nullptr;
    S32 mPair=none;
    F64 mPairSince=0.,mDeckDown=0.;
    bool mHoldDeck=false;
    S32 mergeTarget(S32 x,S32 y) const;
    void trackPair(S32 x,S32 y);
    using Launch=std::function<bool(const std::string&,bool)>;
    Launch mRun;
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{};
    Window mWindow[2];
    RPToolCatalog::Group mGroup=RPToolCatalog::Group::All;
    std::array<S32,handSize> mOrder{{0,1,2,3,4}},mStack{{0,4,1,3,2}};
    // The first hand is permanent. Extra hands contain only stable catalog
    // entries, never user supplied commands, targets or floater parameters.
    std::vector<const RPToolCatalog::Tool*> mExtras;
    S32 mHand=0;
    Card mCards[handSize]{};
    Table mArt;
    LLUUID mUser;
    S32 mWidth=0,mHeight=0,mBack=0,mBottom=0,mUnread=0,mHover=none,mDrag=none,mFront=0;
    S32 mStartX=0,mStartY=0,mX=0,mY=0;
    F32 mClock=0.f,mSize=0.f,mHeading=0.f,mDealt=1.f,mFlip=-1.f,mHoverAt=0.f;
    F32 mHeat[Count]{},mSlots[handSize]{};
    F64 mNow=0.,mRefresh=0.,mHintUntil=0.;
    bool mFolded=false,mMotion=false,mDark=false,mVoice=false,mNarrow=false,mCompact=false;
    std::string mRegion,mHint;
    void hint(const std::string& s) {mHint=s;mHintUntil=mNow+2.5;}
    void stopVoice()
    {
        if(mVoice)mRun("speak",true);
        mVoice=false;
    }
    void cancelDrag()
    {
        mDrag=mPair=none;mHoldDeck=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    S32 hands() const {return 1+(S32(mExtras.size())+handSize-1)/handSize;}
    S32 slotOf(S32 id) const {return S32(std::find(mOrder.begin(),mOrder.end(),id)-mOrder.begin());}
    const RPToolCatalog::Tool* extra(S32 id) const
    {
        const S32 pos=(mHand-1)*handSize+slotOf(id);
        return pos>=0 && pos<S32(mExtras.size())?mExtras[pos]:nullptr;
    }
    bool pinned(const RPToolCatalog::Tool* tool) const
    {
        return std::find(mExtras.begin(),mExtras.end(),tool)!=mExtras.end();
    }
    void cardTips()
    {
        for(S32 id=0;id<handSize;++id)
        {
            const auto* tool=extra(id);
            std::string tip;
            if(tool)tip=std::string(tool->title)+" · flick up to open · drag to move · right-click to unpin";
            else if(mHand)tip="Choose a tool and click its star";
            else if(id==Camera)tip="Photo Studio · full camera and capture settings";
            else tip=std::string(titles[id])+" · flick up to open · drag to move · right-click for the full window";
            mButton[id]->setToolTip(tip);
        }
    }
    void selectHand(S32 index)
    {
        cancelDrag();
        mHand=(index+hands())%hands();
        if(mFolded)
        {
            gSavedSettings.setBOOL("AeloWildCardFolded",false);
            mFolded=false;
            mButton[Fold]->setToolTip(std::string("Fold hand"));
        }
        mHover=none;
        mDealt=mMotion?0.f:1.f;
        mFlip=-1.f;
        cardTips();
        playSignature("deal");
    }
    void saveExtras()
    {
        std::string value;
        for(const auto* tool:mExtras)
        {
            if(!value.empty())value+=' ';
            value+=tool->id;
        }
        gSavedSettings.setString("AeloWildCardExtras",value);
    }
    void togglePin(const RPToolCatalog::Tool* tool)
    {
        if(!tool)return;
        const auto it=std::find(mExtras.begin(),mExtras.end(),tool);
        if(it!=mExtras.end())
        {
            mExtras.erase(it);
            if(mHand>=hands())selectHand(hands()-1);
            else {cardTips();playSignature("off");}
            hint(std::string(tool->title)+" unpinned");
        }
        else
        {
            if(S32(mExtras.size())>=pinLimit)return hint("20 cards pinned · unpin one first");
            mExtras.push_back(tool);
            if(mHand!=hands()-1 || mFolded)selectHand(hands()-1);
            else {cardTips();playSignature("chip");}
            hint(std::string(tool->title)+" · Hand "+std::to_string(mHand+1));
        }
        saveExtras();
    }
    void readHand()
    {
        const auto value=gSavedSettings.getString("AeloWildCardOrder");
        auto sorted=value;
        std::sort(sorted.begin(),sorted.end());
        for(S32 i=0;i<handSize;++i)
        {
            mOrder[i]=sorted=="01234"?value[i]-'0':i;
            mSlots[mOrder[i]]=F32(i-2);
        }
        mHand=0;
        mExtras.clear();
        std::istringstream input(gSavedSettings.getString("AeloWildCardExtras"));
        std::string name;
        while(S32(mExtras.size())<pinLimit && input>>name)
            if(const auto* tool=RPToolCatalog::find(name);tool && !pinned(tool))mExtras.push_back(tool);
        cardTips();
    }
    void saveHand()
    {
        std::string value;
        for(S32 id:mOrder)value.push_back(char('0'+id));
        gSavedSettings.setString("AeloWildCardOrder",value);
    }
    void moveCard(S32 id,S32 to)
    {
        if(mHand)
        {
            if(!extra(id) || to<0 || to>=handSize)return;
            const S32 firstSlot=(mHand-1)*handSize;
            auto start=mExtras.begin()+firstSlot;
            auto from=start+slotOf(id);
            auto target=start+llmin(to,S32(mExtras.size())-firstSlot-1);
            if(target==from)return;
            if(target<from)std::rotate(target,from,from+1);
            else std::rotate(from,from+1,target+1);
            saveExtras();
            cardTips();
            playSignature("shuffle");
            return;
        }
        auto first=mOrder.begin();
        const auto from=std::find(first,mOrder.end(),id);
        if(from==mOrder.end() || to<0 || to>=handSize || first+to==from)return;
        if(first+to<from)std::rotate(first+to,from,from+1);
        else std::rotate(from,from+1,first+to+1);
        saveHand();
        playSignature("shuffle");
    }
    void newHand(bool shuffle)
    {
        if(mHand && shuffle)
        {
            const S32 start=(mHand-1)*handSize;
            for(S32 i=llmin(handSize,S32(mExtras.size())-start)-1;i>0;--i)
                std::swap(mExtras[start+i],mExtras[start+ll_rand(i+1)]);
            saveExtras();
        }
        else
        {
            mHand=0;
            for(S32 i=0;i<handSize;++i)mOrder[i]=i;
            if(shuffle)for(S32 i=handSize-1;i>0;--i)std::swap(mOrder[i],mOrder[ll_rand(i+1)]);
            saveHand();
        }
        cardTips();
        mButton[Fold]->setToolTip(std::string("Fold hand"));
        gSavedSettings.setBOOL("AeloWildCardFolded",false);
        mFolded=false;
        mDealt=mMotion?0.f:1.f;
        playSignature(shuffle?"shuffle":"deal");
    }
    bool open(S32 id) const {return mWindow[0].id==id || mWindow[1].id==id;}
    void close(S32 side)
    {
        mWindow[side]=Window{};
        if(mFront==side)mFront=1-side;
    }
    void openFloater(const std::string& name,const LLSD& key=LLSD())
    {
        close(mFront);
        playSignature("open");
        LLFloaterReg::showInstance(name,key,true);
    }
    void run(const std::string& name)
    {
        if(!mRun(name,false)){ hint("This tool is currently unavailable");return; }
        close(mFront);
        playSignature(name=="snapshot"?"shutter":"open");
    }
    void show(S32 id,bool refresh=false);
    void populate(Window& window);
    void activate(S32 id);
    void play(S32 id)
    {
        if(!mHand || id>=handSize)activate(id);
        else if(const auto* tool=extra(id))run(tool->id);
        else if(!open(Deck))activate(Deck);
    }
    void layout(F32 dt);
    void paintHand();
    void paintExtra(const Card& card,S32 id,bool night);
    void paintTool(const Card& c,const RPToolCatalog::Tool* tool,S32 k,bool night,F32 heat);
    void paintSelector();
    void paintTop();
    void paintWindow(S32 side);
    void paintFelt();
    S32 hit(S32 x,S32 y) const
    {
        for(S32 side:{mFront,1-mFront})
        {
            if(!mWindow[side].area.pointInRect(x,y))continue;
            if(!side)for(S32 i=PinRow;i<Count;++i)if(mBox[i].pointInRect(x,y))return i;
            for(S32 i=base[side];i<base[side]+3+perPage;++i)
                if(mBox[i].pointInRect(x,y))return i;
            return none;
        }
        for(S32 id=Profile;id<=Inbox;++id)if(mBox[id].pointInRect(x,y))return id;
        if(!mFolded)
            for(auto i=mStack.rbegin();i!=mStack.rend();++i)
            {
                const S32 id=*i;
                if(mBox[id].isEmpty())continue;
                if(mCards[id].contains(x,y))return id;
                // Keep the unlifted paper under the pointer active as well.
                // Otherwise its bottom edge continually falls away on hover.
                if(id==mHover || open(id))
                {
                    const F32 sl=mSlots[id];
                    const Card resting{mWidth*.5f+sl*.907f*mSize,7.f+mSize*(1.125f-.069f*sl*sl),
                                       mSize*1.09f,mSize*1.09f*4.f/3.f,-sl*(mHand?6.f:10.f)*DEG};
                    if(resting.contains(x,y))return id;
                }
            }
        return none;
    }
    bool inside(S32 x,S32 y) const
    {
        return mWindow[0].area.pointInRect(x,y)||mWindow[1].area.pointInRect(x,y);
    }
public:
    Hud(const LLPanel::Params& p,Launch launch) : LLPanel(p),mRun(std::move(launch))
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const S32 item=(i-LeftClose)%(perPage+3);
            const std::string name=i<LeftClose?titles[i]:i>=PinRow?"Pin or unpin":item==0?"Close":item==1?"Previous":
                item==2?"Next":"Option "+std::to_string(item-2);
            mButton[i]=headerHitControl(*this,name,[this,i]{play(i);},false);
            mButton[i]->setVisible(false);
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        mButton[Talk]->setToolTip(std::string("Talk · right-click for voice settings"));
        mButton[Sound]->setToolTip(std::string("Card sounds · right-click for the volume mixer"));
        mButton[Deck]->setToolTip(std::string("Hold for the Dealer’s Table · click for tools · right-click to shuffle"));
        mPocket=Pocket::attach(*this);
        LLPanel::Params dealer;
        dealer.name("Dealer's Table");dealer.rect(getLocalRect());dealer.mouse_opaque(false);
        mDealer=new Dealer(dealer,*this);
        addChild(mDealer);
        cardTips();
    }
    void sleep()
    {
        cancelDrag();
        stopVoice();
        mDealer->sleep();mPocket->sleep();
        close(0);close(1);
        mHover=none;mHint.clear();mHintUntil=0.;
        mNow=0.;
        mArt.texture=nullptr;
    }
    void settings(){activate(Options);}
    bool overlayOpen() const {return mDealer->active() || mWindow[0].id!=none || mWindow[1].id!=none;}
    S32 height() const {return mBottom;}
    LLRect voiceBox() const {return mBox[Talk];}
    LLRect allToolsBox() const
    {
        if(overlayOpen() || mBox[Options].isEmpty())return {};
        auto box=mBox[Options];
        box.translate(box.getCenterX()-mBox[Sound].getCenterX(),0);
        return box;
    }
    bool key(KEY key,MASK mask,bool repeated);
    bool handleKeyHere(KEY code,MASK mask) override
    {
        return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override
    {
        if(mDealer->active() || mDealer->handles(x,y))return mDealer->handleDoubleClick(x,y,mask);
        if(hit(x,y)!=none || inside(x,y))return true;
        return LLPanel::handleDoubleClick(x,y,mask);
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mDealer->active())return mDealer->handleScrollWheel(x,y,clicks);
        if(mDealer->handles(x,y))return mDealer->handleScrollWheel(x,y,clicks);
        if(mPocket->handles(x,y))return LLPanel::handleScrollWheel(x,y,clicks);
        for(S32 side:{0,1})if(mWindow[side].area.pointInRect(x,y))
        {
            const S32 id=base[side]+(clicks>0?2:1);
            if(clicks && !mBox[id].isEmpty())activate(id);
            return true;
        }
        const S32 id=hit(x,y);
        if(hands()>1 && clicks && mDrag==none && ((id>=0 && id<handSize) || (id>=PrevHand && id<=PinTools)))
        {
            activate(clicks>0?NextHand:PrevHand);
            return true;
        }
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    void onMouseCaptureLost() override {mDrag=mPair=none;mHoldDeck=false;LLPanel::onMouseCaptureLost();}
    void tick(const LLCoordGL& mouse,bool covered,bool fresh);
    void draw() override;
};

#include "llaelowildcarddealer.inc"

void Hud::show(S32 id,bool refresh)
{
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return hint("Inventory is hidden");
    if(id==Places && AurexaRLV::blocked("showloc"))return hint("Location is hidden");
    const S32 side=(id==Options || id==Chat || id==Places)?1:0;
    auto& w=mWindow[side];
    if(!refresh && w.id==id)
    {
        close(side);
        playSignature("close");
        return;
    }
    if(mNarrow)close(1-side);
    mFront=side;
    const F32 started=w.opened;
    w=Window{};
    w.id=id;
    w.opened=refresh?started:mClock;
    if(id==Deck && !refresh)mGroup=RPToolCatalog::Group::All;
    populate(w);
    if(!refresh)playSignature("open");
}

void Hud::populate(Window& w)
{
    w.title=titles[w.id];w.caption="WILD CARD";
    auto folder=[this](LLFolderType::EType kind)
    {
        if(!gInventory.isInventoryUsable() || AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
        const auto target=gInventory.findCategoryUUIDForType(kind);
        if(target.isNull())return hint("Folder unavailable");
        openFloater("aelo_inventory_flow",LLSD().with("folder",target));
    };
    if(w.id==Options)
    {
        w.title="Table options";
        w.add(Icon::Moon,"Card faces",[this]{
            mDark=!mDark;
            AurexaThemePalette::setWildCardDark(mDark);
            mFlip=mClock;
            show(Options,true);
            playSignature("flick");
        },mDark?"Midnight":"Ivory");
        w.add(Icon::Palette,"Card backs",[this]{
            mBack=(mBack+1)%3;
            gSavedSettings.setS32("AeloWildCardBack",mBack);
            show(Options,true);
            playSignature("select",mBack);
        },finishes[mBack]);
        w.add(Icon::Speaker,"Card sounds",[this]{activate(Sound);},
            gSavedSettings.getBOOL("AeloWildCardSounds")?"On":"Off");
        w.add(Icon::Sparkles,"Motion",[this]{
            const bool next=!gSavedSettings.getBOOL("AeloWildCardMotion");
            gSavedSettings.setBOOL("AeloWildCardMotion",next);
            show(Options,true);
            playSignature(next?"on":"off");
        },gSavedSettings.getBOOL("AeloWildCardMotion")?"Full":"Reduced");
        w.add(Icon::Sort,"Shuffle hand",[this]{newHand(true);});
        w.add(Icon::Restore,"Reset first hand",[this]{newHand(false);});
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");});
        w.add(Icon::Palette,"Themes & appearance",[this]{openFloater("aurexa_theme");});
    }
    else if(w.id==Deck)
    {
        using Group=RPToolCatalog::Group;
        const auto browse=[this](Group group){
            mGroup=group;
            show(Deck,true);
            playSignature("chip");
        };
        if(mGroup!=Group::All)
        {
            w.caption="ALL TOOLS";
            for(const auto& section:RPToolCatalog::sections)
                if(section.group==mGroup)w.title=section.title;
            w.add(Icon::Back,"Back to all tools",[browse]{browse(Group::All);});
            for(const auto& item:RPToolCatalog::tools)
            {
                if(item.group!=mGroup || !toolAvailable(item.id))continue;
                const std::string name=item.id;
                w.add(AeloHaloIcons::forTool(name),item.title,[this,name]{run(name);},{},&item);
            }
            return;
        }
        w.caption="BUILD A HAND";
        w.add(Icon::Sparkles,"Dealer’s Table",[this]{mDealer->enter();},"Combine cards");
        w.add(Icon::Home,"Everyday & appearance",[browse]{browse(Group::Everyday);});
        w.add(Icon::Photo,"Camera & graphics",[browse]{browse(Group::Camera);});
        w.add(Icon::Build,"Creator tools & building",[browse]{browse(Group::Create);});
        w.add(Icon::Roleplay,"Roleplay & inventory",[browse]{browse(Group::Roleplay);});
        w.add(Icon::Shop,"Social & Decoration Shop",[browse]{browse(Group::Social);});
        w.add(Icon::People,"People & groups",[this]{openFloater("aelo_people");},{},RPToolCatalog::find("people"));
        w.add(Icon::Search,"Search everything",[this]{openFloater("aelo_search_everything");});
        w.add(Icon::Bell,"Notifications",[this]{openFloater("notification_well_window");},{},RPToolCatalog::find("notification_well_window"));
        w.add(Icon::Palette,"Themes & appearance",[this]{openFloater("aurexa_theme");},{},RPToolCatalog::find("aurexa_theme"));
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");},{},RPToolCatalog::find("preferences"));
        w.add(Icon::Map,"World map",[this]{
            if(AurexaRLV::blocked("showworldmap") || AurexaRLV::blocked("showloc"))return hint("Map unavailable");
            openFloater("world_map");
        });
        for(S32 i=0;i<handSize;++i)
        {
            constexpr Icon icons[]={Icon::Folder,Icon::Outfit,Icon::Photo,Icon::Chat,Icon::Pin};
            w.add(icons[i],titles[i],[this,i]{close(0);activate(i);});
        }
    }
    else if(w.id==Profile)
    {
        w.caption="MEMBER";
        LLAvatarName avatar;
        if(LLAvatarNameCache::get(gAgentID,&avatar))w.title=avatar.getDisplayName();
        w.add(Icon::Profile,"My profile",[this]{close(0);LLAvatarActions::showProfile(gAgentID);});
        w.add(Icon::Shop,"Buy L$",[this]{close(0);LLBuyCurrencyHTML::openCurrencyFloater();},
              gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
                  "L$ "+std::to_string(gStatusBar->getBalance()):"L$ ••••");
        w.add(Icon::Image,"Snapshots",[folder]{folder(LLFolderType::FT_SNAPSHOT_CATEGORY);});
        w.add(Icon::People,"Friends & groups",[this]{openFloater("aelo_people");});
        w.add(Icon::Pin,"My landmarks",[this]{show(Places);});
        w.add(Icon::Speaker,"Volume mixer",[this]{openFloater("aelo_volume_mixer");});
        w.add(Icon::Settings,"Viewer settings",[this]{openFloater("aelo_settings");});
    }
    else if(w.id==Inventory)
    {
        w.caption="COLLECTION";
        w.add(Icon::FolderOpen,"Open inventory",[this]{openFloater("aelo_inventory_flow");});
        w.add(Icon::Outfit,"Clothing",[folder]{folder(LLFolderType::FT_CLOTHING);});
        w.add(Icon::Package,"Objects & accessories",[folder]{folder(LLFolderType::FT_OBJECT);});
        w.add(Icon::Profile,"Body parts",[folder]{folder(LLFolderType::FT_BODYPART);});
        w.add(Icon::Image,"Snapshots",[folder]{folder(LLFolderType::FT_SNAPSHOT_CATEGORY);});
        w.add(Icon::Star,"Favorites",[folder]{folder(LLFolderType::FT_FAVORITE);});
    }
    else if(w.id==Outfits)
    {
        w.caption="SAVED LOOKS";
        w.add(Icon::Outfit,"Outfits & appearance",[this]{openFloater("appearance");});
        const auto current=LLAppearanceMgr::instance().getBaseOutfitUUID();
        for(const auto& look:AeloSidekickCollection::outfits())
            w.add(Icon::Outfit,look.name,[this,look]{
                if(LLAppearanceMgr::instance().getBaseOutfitUUID()==look.id)return hint("Already wearing this outfit");
                if(!AeloSidekickCollection::wear(look))hint("Outfit unavailable");
                else close(0);
            },look.id==current?"Wearing":"Wear");
    }
    else if(w.id==Chat)
    {
        w.caption="MESSAGES";
        w.add(Icon::Chat,"All conversations",[this]{openFloater("im_container");});
        w.add(Icon::Nearby,"Nearby chat",[this]{openFloater("im_container",LLSD().with("aelo_tab","nearby_chat"));});
        auto* list=LLFloaterIMContainer::findInstance();
        if(!list || !LLIMModel::instanceExists() || AurexaRLV::blocked("shownames"))return;
        auto& model=LLIMModel::instance();
        std::vector<Entry> sessions;
        for(const auto& [id,item]:list->aeloConversations())
            if(item && id.notNull() && model.findIMSession(id))sessions.push_back({id,item->getDisplayName()});
        std::stable_sort(sessions.begin(),sessions.end(),[&](const Entry& a,const Entry& b)
            {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
        for(const auto& session:sessions)
        {
            const S32 count=model.getNumUnread(session.id);
            w.add(Icon::Chat,session.name,[this,id=session.id]{
                if(AurexaRLV::blocked("shownames") || !LLIMModel::instanceExists() ||
                    !LLIMModel::instance().findIMSession(id))return hint("Conversation unavailable");
                close(1);
                if(auto* chat=LLFloaterIMSession::show(id))chat->setFocus(true);
                else LLFloaterReg::showInstance("im_container");
            },count>0?std::to_string(count)+" new":"");
        }
    }
    else if(w.id==Places)
    {
        w.caption="LANDMARKS";
        w.add(Icon::Pin,"Places & landmarks",[this]{openFloater("places");});
        w.add(Icon::Discover,"Go to…",[this]{run("aelo_go_to");});
        if(AurexaRLV::blocked("showinv") || !gInventory.isInventoryUsable())return;
        // Read direct favorites only. Opening a card never walks or fetches the
        // inventory tree. Leave teleport permission and confirmation to Places.
        const auto parent=gInventory.findCategoryUUIDForType(LLFolderType::FT_FAVORITE);
        if(parent.isNull())return;
        LLInventoryModel::cat_array_t* children=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(parent,children,items);
        if(items)for(const auto& item:*items)
        {
            if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK)continue;
            w.add(Icon::Star,item->getName(),[this,id=item->getUUID(),parent]{
                const auto* current=gInventory.getItem(id);
                if(!current || current->getParentUUID()!=parent || current->getType()!=LLAssetType::AT_LANDMARK ||
                   AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv"))return hint("Landmark unavailable");
                close(1);
                LLFloaterSidePanelContainer::showPanel("places",LLSD().with("type","landmark").with("id",id));
            });
            if(w.rows.size()>=42)break;
        }
    }
}

void Hud::activate(S32 id)
{
    if(!getVisible() || id<0 || id>=Count)return;
    if(id==Camera)
    {
        // Same native Snapshot Studio as the viewer command, with the entire
        // camera, lighting, pose and export workspace.
        run("snapshot");
    }
    else if(id==Fold)
    {
        cancelDrag();
        mFolded=!mFolded;
        gSavedSettings.setBOOL("AeloWildCardFolded",mFolded);
        if(mFolded){close(0);close(1);}
        playSignature(mFolded?"fold":"deal");
        mButton[Fold]->setToolTip(std::string(mFolded?"Deal hand":"Fold hand"));
    }
    else if(id==Sound)
    {
        const bool next=!gSavedSettings.getBOOL("AeloWildCardSounds");
        gSavedSettings.setBOOL("AeloWildCardSounds",next);
        playSignature(next?"on":"off");
        if(open(Options))show(Options,true);
    }
    else if(id==Talk)
    {
        if(!LLVoiceClient::getInstance()->voiceEnabled())openFloater("chat_voice");
    }
    else if(id>=PinRow)
    {
        const auto& w=mWindow[0];
        const S32 index=w.offset+id-PinRow;
        if(w.id==Deck && index<S32(w.rows.size()))togglePin(w.rows[index].pin);
    }
    else if(id==Wallet){playSignature("chip");LLBuyCurrencyHTML::openCurrencyFloater();}
    else if(id==Inbox)show(Chat);
    else if(id==PinTools)show(Deck);
    else if(id==MainHand)selectHand(0);
    else if(id==PrevHand || id==NextHand)selectHand(mHand+(id==PrevHand?-1:1));
    else if(id<LeftClose)show(id==Location?Places:id);
    else
    {
        const S32 side=id>=RightClose?1:0;
        mFront=side;
        auto& w=mWindow[side];
        if(w.id==none)return;
        const S32 action=id-base[side];
        if(action==0){close(side);playSignature("close");}
        else if(action==1 || action==2)
        {
            if(w.visible>0)
            {
                const S32 step=action==1?-w.visible:w.visible;
                w.offset=llclamp(w.offset+step,0,((S32(w.rows.size())-1)/w.visible)*w.visible);
                playSignature("chip");
            }
        }
        else
        {
            const S32 row=w.offset+action-3;
            if(row<S32(w.rows.size()))
            {
                // The action may replace or close this very window.
                const auto fn=w.rows[row].action;
                fn();
            }
        }
    }
    if(getVisible())layout(0.f);
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mDealer->active())return mDealer->key(code,mask,repeated);
    if(code==KEY_ESCAPE && mHoldDeck){cancelDrag();return true;}
    if(repeated || (gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))return false;
    if(code==KEY_ESCAPE && mask==MASK_NONE)
    {
        if(mDrag!=none)cancelDrag();
        else if(overlayOpen())activate(base[mFront]);
        else return false;
        return true;
    }
    // Never take movement or chat shortcuts while the world owns the keyboard.
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    if(mask==MASK_NONE && code=='F'){activate(Fold);return true;}
    if(mask==MASK_NONE && code>='1' && code<='5'){play(mOrder[code-'1']);return true;}
    if(mask==MASK_NONE && hands()>1 && (code==KEY_LEFT || code==KEY_RIGHT || code==KEY_HOME))
    {
        activate(code==KEY_HOME?MainHand:code==KEY_LEFT?PrevHand:NextHand);
        return true;
    }
    if(mask==MASK_SHIFT && (code==KEY_LEFT || code==KEY_RIGHT))
        for(S32 i=0;i<handSize;++i)if(mButton[mOrder[i]]->hasFocus())
        {
            moveCard(mOrder[i],i+(code==KEY_LEFT?-1:1));return true;
        }
    return false;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDealer->active() || mDealer->handles(x,y) || mPocket->handles(x,y))return LLPanel::handleMouseDown(x,y,mask);
    const S32 id=hit(x,y);
    if(id==Deck)
    {
        AurexaAudio::reserveSignatureClick();
        mHoldDeck=true;mDeckDown=LLFrameTimer::getElapsedSeconds();
        gFocusMgr.setMouseCapture(this);return true;
    }
    if(id==none)
    {
        if(inside(x,y))return true;
        if(overlayOpen()){close(0);close(1);layout(0.f);return true;}
        return false;
    }
    AurexaAudio::reserveSignatureClick();
    if(id<handSize)
    {
        mDrag=id;mStartX=mX=x;mStartY=mY=y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLPanel::handleMouseDown(x,y,mask);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mHoldDeck)
    {
        const bool held=LLFrameTimer::getElapsedSeconds()-mDeckDown>=.48;
        cancelDrag();
        if(hit(x,y)==Deck && gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount() && !gFocusMgr.getTopCtrl())
        {
            if(held)mDealer->enter();else activate(Deck);
        }
        return true;
    }
    if(mDrag==none)return LLPanel::handleMouseUp(x,y,mask) || inside(x,y);
    const S32 id=mDrag,dx=x-mStartX,dy=y-mStartY;
    trackPair(x,y);
    const S32 pair=mPair!=none && LLFrameTimer::getElapsedSeconds()-mPairSince>=.22?mPair:none;
    cancelDrag();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(pair!=none){mDealer->enter(0,mDealer->tool(id),mDealer->tool(pair));return true;}
    if(std::abs(dx)<9 && std::abs(dy)<9)
    {
        const AeloAppearance::ScopedWindowOrigin origin(mButton[id]->calcScreenRect());
        play(id);
    }
    else if(dy>llmax(22.f,mSize*.26f) && dy>std::abs(dx))
    {
        const AeloAppearance::ScopedWindowOrigin origin(mButton[id]->calcScreenRect());
        playSignature("flick");
        if(mHand || !open(id))play(id);
    }
    else if(std::abs(dx)>mSize*.34f && std::abs(dx)>std::abs(dy))
        moveCard(id,llclamp(ll_round((x-mWidth*.5f)/(.907f*mSize))+2,0,4));
    else if(!mHand && dy<-.24f*mSize && open(id))activate(id);
    return true;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mDealer->active() || (mDrag==none && (mPocket->handles(x,y) || mDealer->handles(x,y))))
        return LLPanel::handleHover(x,y,mask);
    if(mDrag!=none)trackPair(x,y);
    if(mDrag!=none || hit(x,y)!=none)
    {
        mX=x;mY=y;
        gViewerWindow->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return inside(x,y) || LLPanel::handleHover(x,y,mask);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDealer->active())return true;
    if(mDrag!=none || mHoldDeck){cancelDrag();return true;}
    const S32 id=hit(x,y);
    if(id==Talk)openFloater("chat_voice");
    else if(id==Sound)openFloater("aelo_volume_mixer");
    else if(id==Deck)newHand(true);
    else if(mHand && id>=0 && id<handSize)togglePin(extra(id));
    else if(id==Inventory || id==Outfits || id==Chat || id==Places)
    {
        if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return true;
        if(id==Places && AurexaRLV::blocked("showloc"))return true;
        openFloater(id==Inventory?"aelo_inventory_flow":id==Outfits?"appearance":id==Chat?"im_container":"places");
    }
    else return inside(x,y)||LLPanel::handleRightMouseDown(x,y,mask);
    return true;
}

void Hud::layout(F32 dt)
{
    if(mWidth<=0 || mHeight<=0)return;
    std::fill_n(mBox,Count,LLRect{});
    mNarrow=mWidth<700;
    mCompact=mWidth<850 || mHeight<590;
    if(mNarrow && mWindow[1-mFront].id!=none)close(1-mFront);
    const S32 pad=mNarrow?10:llclamp(mWidth/32,16,38);
    const S32 half=mWidth/2;
    const S32 step=mNarrow?38:llmin(49,(half-144-pad)/4);
    const S32 y=mHeight-(mNarrow?27:37);
    for(S32 i=0;i<3;++i)
        mBox[Talk+i]=centered(mWidth-pad-(3-i)*step-step/2,y,step-6,step-6);
    const S32 brand=llmin(mCompact?166:220,mBox[Talk].mLeft-pad-5);
    if(brand>48)mBox[Profile]=centered(pad+brand/2,y,brand,ll_round(brand*.362f));
    mBox[Location]=centered(half,mNarrow?mHeight-71:y,llmin(275,mWidth-20),mNarrow?31:58);
    if(!mNarrow && mBox[Location].mLeft-mBox[Profile].mRight>=154 &&
       mBox[Talk].mLeft-mBox[Location].mRight>=154)
    {
        mBox[Wallet]=centered(mBox[Profile].mRight+80,y,134,36);
        mBox[Inbox]=centered(mBox[Talk].mLeft-80,y,134,36);
    }

    // The outside corners have their own clearance; changing hand order never
    // changes its height. The two chips move above it on a narrow viewport.
    mSize=llmax(1.f,llmin(122.f,llmin(mHeight*.176f,mWidth*(mNarrow?.177f:.106f))));
    mSize=llmin(mSize,mWidth/5.6f);
    const S32 control=mCompact?76:96;
    const S32 above=ll_round(mSize*1.87f)+13;
    const S32 foot=mNarrow&&!mFolded?above+8:9;
    const S32 left=pad+control/2;
    if(!mNarrow || !overlayOpen())
    {
        const S32 depth=control+(mCompact?22:26);
        mBox[Deck]=centered(left,foot+depth/2,control,depth);
        mBox[Fold]=centered(mWidth-left,foot+depth/2,control,depth);
    }
    mBottom=mFolded?8:above;
    if(!mFolded && !(mNarrow && overlayOpen()))
    {
        // Clear the highest lifted card and keep the controls within the
        // two corner chips on compact screens. The center takes you home.
        const S32 room=mNarrow?mWidth-2*(pad+control+6):mWidth-32;
        const S32 cy=above+ll_round(.24f*mSize)+17;
        const bool small=room<266;
        const S32 mainWidth=small?40:104;
        const S32 pinWidth=hands()==1?llmin(room,130):small?32:94;
        const S32 nav=hands()==1?0:mainWidth+68;
        const S32 leftEdge=half-(nav+pinWidth)/2;
        if(nav)
        {
            mBox[PrevHand]=centered(leftEdge+15,cy,30,30);
            mBox[MainHand]=centered(leftEdge+32+mainWidth/2,cy,mainWidth,30);
            mBox[NextHand]=centered(leftEdge+49+mainWidth,cy,30,30);
        }
        mBox[PinTools]=centered(leftEdge+nav+pinWidth/2,cy,pinWidth,30);
        mBottom=cy+17;
    }
    const F32 ease=mMotion?1.f-std::exp(-dt*16.f):1.f;
    const F32 cardWidth=mSize*1.09f;
    for(S32 i=0;i<handSize;++i)
    {
        const S32 id=mOrder[i];
        auto& slot=mSlots[id];
        slot+=(i-2.f-slot)*ease;
        const F32 hover=mHeat[id];
        const F32 t=mMotion?smooth((mDealt-(4-i)*.074f)/.70f):(mFolded?0.f:1.f);
        const F32 turn=mMotion && mFlip>=0.f?smooth((mClock-mFlip-i*.038f)/.36f):1.f;
        const F32 originalAngle=-slot*(mHand?6.f:10.f)*DEG;
        const F32 lift=llmax(hover*(mMotion?mSize*.21f:0.f),(!mHand && open(id))?mSize*.075f:0.f);
        const F32 x=half+slot*.907f*mSize;
        const F32 cy=7.f+mSize*(1.125f-.069f*slot*slot)+lift;
        const F32 width=cardWidth*(.54f+.46f*t);
        auto& c=mCards[id];
        c={left+(x-left)*t,foot+control*.6f+(cy-foot-control*.6f)*t+std::sin(F_PI*t)*mSize*.4f,
           width*std::abs(std::cos(F_PI*t)*std::cos(F_PI*turn)),width*4.f/3.f,
           (1.f-t)*DEG*10.f+originalAngle*(1.f-.44f*hover)*t};
        if(id==mDrag)
        {
            c.x+=mX-mStartX;c.y+=mY-mStartY;
            c.angle=0.f;
            if(mPair!=none)
            {
                const F32 pull=mMotion?smooth(F32(mNow-mPairSince)/.22f):1.f;
                const F32 target=mSlots[mPair];
                c.x+=(half+target*.907f*mSize+cardWidth*.12f-c.x)*pull;
                c.y+=(7.f+mSize*(1.21f-.069f*target*target)-c.y)*pull;
                c.angle=-.12f*pull;
            }
            if(mMotion)c.bend=unit(std::abs(F32(mX-mStartX))/(mSize*1.3f))*cardWidth*.085f;
        }
        else if(mMotion)
        {
            const F32 lean=llclamp((mX-c.x)/cardWidth,-.5f,.5f);
            c.angle+=hover*lean*.13f;
            c.bend=cardWidth*(hover*.032f+std::sin(t*F_PI)*.09f);
        }
        if(!mFolded && t>.52f)mBox[id]=c.bounds();
    }
    for(S32 index=0;index<handSize;++index)
    {
        constexpr S32 order[]={0,4,1,3,2};
        mStack[index]=mOrder[order[index]];
    }
    const S32 active=mDrag!=none?mDrag:mHover;
    if(active>=0 && active<handSize)
    {
        auto found=std::find(mStack.begin(),mStack.end(),active);
        std::rotate(found,found+1,mStack.end());
    }
    for(S32 side=0;side<2;++side)
    {
        auto& w=mWindow[side];
        if(w.id==none)continue;
        const S32 top=mHeight-(mNarrow?96:82);
        const S32 bottom=llmin(mBottom+ll_round(mSize*.21f)+7,llmax(8,top-164));
        const S32 room=llmax(114,top-bottom);
        const S32 width=llmin(mCompact?316:344,(mNarrow?mWidth:half)-pad*2);
        const S32 stride=llclamp((room-118)/perPage,32,48);
        w.visible=llclamp((room-118)/stride,1,perPage);
        const S32 count=S32(w.rows.size());
        // Resizing changes the page length. Keep the previous first tool
        // in view and start at the boundary for the new number of rows.
        w.offset=llmin(w.offset/w.visible,(llmax(1,count)-1)/w.visible)*w.visible;
        const S32 rows=llmin(w.visible,count);
        const S32 height=78+rows*stride+(count>w.visible?40:0);
        const F32 slide=mMotion?1.f-smooth((mClock-w.opened)/.26f):0.f;
        const S32 cx=(mNarrow?half:side?mWidth-pad-width/2:pad+width/2);
        const S32 cy=top-height/2-llmax(0,(room-height)/3)-ll_round(slide*12.f);
        w.area=centered(cx,cy,width,height);
        const S32 id=base[side];
        mBox[id]=centered(w.area.mRight-31,w.area.mTop-32,32,32);
        if(count>w.visible)
        {
            if(w.offset>0)mBox[id+1]=centered(cx-81,w.area.mBottom+25,42,31);
            if(w.offset+w.visible<count)mBox[id+2]=centered(cx+81,w.area.mBottom+25,42,31);
        }
        for(S32 j=0;j<rows && j+w.offset<count;++j)
        {
            const S32 item=id+3+j;
            mBox[item]=centered(cx,w.area.mTop-62-stride/2-stride*j,width-28,stride-3);
            const auto& row=w.rows[j+w.offset];
            if(!side && row.pin)
            {
                auto& line=mBox[item];
                mBox[PinRow+j]=LLRect(line.mRight-36,line.mTop,line.mRight,line.mBottom);
                line.mRight-=38;
                mButton[PinRow+j]->setToolTip(std::string(pinned(row.pin)?"Unpin ":"Pin ")+row.text);
            }
            mButton[item]->setToolTip(row.text);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mDealer->active() && !mBox[i].isEmpty();
        if(visible && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(visible!=mButton[i]->getVisible())mButton[i]->setVisible(visible);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    const bool focused=gFocusMgr.getAppHasFocus();
    if(!focused || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount() ||
       mWidth!=getRect().getWidth() || mHeight!=getRect().getHeight())
    {
        cancelDrag();
        stopVoice();
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk])stopVoice();
    mWidth=getRect().getWidth();mHeight=getRect().getHeight();
    mX=mouse.mX;mY=mouse.mY;
    mMotion=gSavedSettings.getBOOL("AeloWildCardMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    const F32 elapsed=focused?dt:0.f;
    if(mMotion)mClock+=elapsed;
    if(fresh || mUser!=gAgentID)
    {
        close(0);close(1);
        mUser=gAgentID;
        readHand();
        mFolded=gSavedSettings.getBOOL("AeloWildCardFolded");
        mBack=llclamp(gSavedSettings.getS32("AeloWildCardBack"),0,2);
        mButton[Fold]->setToolTip(std::string(mFolded?"Deal hand":"Fold hand"));
        mDealt=0.f;mFlip=-1.f;mHover=none;mRefresh=0.;
        std::fill_n(mHeat,Count,0.f);
        if(!mFolded && focused)playSignature("deal");
    }
    mDark=gSavedSettings.getBOOL("AeloWildCardDark");
    if(!mMotion){mDealt=mFolded?0.f:1.f;mFlip=-1.f;}
    else mDealt=unit(mDealt+elapsed*(mFolded?-2.f:1.34f));
    const bool hidden=AurexaRLV::blocked("showloc");
    if((open(Inventory) || open(Outfits)) && AurexaRLV::blocked("showinv"))close(0);
    if(open(Places) && (hidden || AurexaRLV::blocked("showinv")))close(1);
    if(open(Chat) && AurexaRLV::blocked("shownames") && mWindow[1].rows.size()>2)close(1);
    if(now>=mRefresh)
    {
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        mRefresh=now+.45;
    }
    mRegion=!hidden && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
    const auto f=LLViewerCamera::getInstance()->getAtAxis();
    const F32 bearing=std::atan2(f.mV[0],f.mV[1])/DEG;
    mHeading=RPTopBarPolicy::easedHeading(mHeading,bearing,(mMotion&&!fresh)?1.f-std::exp(-elapsed*18.f):1.f);
    const S32 prev=mHover;
    mHover=focused && !covered && !mDealer->handles(mX,mY) && !mPocket->handles(mX,mY)?hit(mX,mY):none;
    if(mDrag!=none)mHover=mDrag;
    if(mHover!=prev && mHover>=0 && !fresh)
    {
        mHoverAt=mClock;
        if(mHover<handSize)playSignature("focus",mHover);
    }
    const F32 speed=mMotion?1.f-std::exp(-elapsed*19.f):1.f;
    for(S32 i=0;i<Count;++i)
    {
        const bool hot=mHover==i || (mButton[i]->getVisible() && mButton[i]->hasFocus());
        mHeat[i]+=((hot?1.f:0.f)-mHeat[i])*speed;
    }
    if(mHoldDeck && hit(mX,mY)!=Deck)cancelDrag();
    if(mHoldDeck && now-mDeckDown>=.48){cancelDrag();mDealer->enter();}
    if(mDrag!=none)trackPair(mX,mY);
    layout(elapsed);
    mPocket->tick(mBottom,mSize,mBack,mMotion,mDark,overlayOpen(),mClock);
    mDealer->tick(fresh,covered,elapsed);
}

void Hud::paintFelt()
{
    if(mDealt<=0.f)return;
    const F32 top=mSize*.84f;
    const F32 descend=(top+26.f)*(1.f-smooth(mDealt*2.f));
    const auto center=rgb(0x205247),edge=rgb(0x081f1b);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto point=[&](F32 u,F32 offset,const LLColor4& color)
    {
        const F32 v=2.f*u-1.f;
        const F32 height=top*(1.f-.35f*v*v)-descend;
        gGL.color4fv(color.mV);
        gGL.vertex2f(u*mWidth,offset< -900.f?0.f:llmax(0.f,height+offset));
    };
    const auto strip=[&](F32 l,F32 r,F32 low,F32 high,const LLColor4& baseColor,const LLColor4& rim)
    {
        point(l,low,baseColor);point(r,low,baseColor);point(r,high,rim);
        point(l,low,baseColor);point(r,high,rim);point(l,high,rim);
    };
    const S32 n=llclamp(mWidth/11,56,220);
    for(S32 i=0;i<n;++i)
    {
        const F32 l=F32(i)/n,r=F32(i+1)/n;
        const F32 glow=.5f+.5f*std::cos(6.283185f*(l-.5f));
        strip(l,r,7,24,shadow%.47f,shadow%0.f);
        strip(l,r,0,7,shadow%.85f,shadow%.72f);
        strip(l,r,6,7,gold%.54f,gold%.54f);
        strip(l,r,-999,0,edge%.97f,AurexaProfileDraw::mix(edge,center,glow*.92f)%.98f);
        strip(l,r,-1,0,gold%.70f,gold%.70f);
        strip(l,l+.56f/n,-11,-10,gold%.37f,gold%.37f);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Custom cards share the same die-cut paper as the illustrated first hand.
// Each tool family has a suit colour and an engraved guilloche around its glyph.
void Hud::paintExtra(const Card& c,S32 id,bool night)
{
    paintTool(c,extra(id),slotOf(id),night,mHeat[id]);
}
void Hud::paintTool(const Card& c,const RPToolCatalog::Tool* tool,S32 k,bool night,F32 heat)
{
    using Group=RPToolCatalog::Group;
    const auto family=tool?tool->group:Group::All;
    const auto seal=family==Group::Everyday?rgb(0x115249):family==Group::Camera?rgb(0x213653):
                    family==Group::Create?rgb(0x71402c):family==Group::Roleplay?rgb(0x523356):
                    family==Group::Social?garnet:rgb(0x333234);
    const auto ink=night?cream:seal;
    const auto edge=night?gold:rgb(0xb18b4e);
    const auto face=night?rgb(0x1b1a21):rgb(0xfff4d7);
    mArt.image(14,c,edge);
    if(c.w<6.f)return;
    Card inset=c;
    inset.w-=3.f;inset.h-=3.f;
    mArt.image(14,inset,face);
    if(c.w<(mDealer->active()?30.f:mSize*.86f))return;
    inset.w-=6.f;inset.h-=6.f;
    mArt.image(14,inset,edge%.72f);
    inset.w-=2.f;inset.h-=2.f;
    mArt.image(14,inset,face);
    const auto anchor=c.point(.50f,.595f);
    const S32 x=ll_round(anchor.mV[0]),y=ll_round(anchor.mV[1]);
    const F32 wave=mMotion?mClock*.37f+k*.75f+heat*.26f:0.f;
    const F32 rad=c.w*.267f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::LINES);
    for(S32 i=0;i<72;++i)
    {
        const F32 t=i*5.f*DEG+wave;
        const F32 a=t+F_PI*.365f;
        const F32 r=rad*(1.1f+.09f*std::sin(i*45.f*DEG));
        gGL.color4fv((edge%(tool?.78f:.38f)).mV);
        gGL.vertex2f(x+r*std::cos(t),y+r*std::sin(t));
        gGL.vertex2f(x+r*std::cos(a),y+r*std::sin(a));
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    const S32 d=ll_round(rad*1.82f);
    plate(centered(x,y,d,d),d*.5f,edge);
    plate(centered(x,y,d-3,d-3),d*.5f,tool?seal:face);
    const S32 glyph=ll_round(d*(.52f+(mMotion?.06f*heat:0.f)));
    AeloRPDraw::icon(tool?AeloHaloIcons::forTool(tool->id):Icon::Star,
                     centered(x,y,glyph,glyph),tool?cream:ink,1.65f);
    const auto rank=c.point(.195f,.848f);
    if(c.w>=82.f)
    {
        label(std::to_string(k+1),ll_round(rank.mV[0]),ll_round(rank.mV[1]),20,ink,1.f,false,true);
        const auto mark=c.point(.805f,.85f);
        AeloRPDraw::icon(Icon::Star,centered(ll_round(mark.mV[0]),ll_round(mark.mV[1]),10,10),edge);
    }
    const auto title=c.point(.5f,.235f);
    const S32 tx=ll_round(title.mV[0]),ty=ll_round(title.mV[1]),space=ll_round(c.w*.72f);
    std::string text=tool?tool->title:"Add tool";
    const auto split=text.rfind(' ',text.size()/2+3);
    if(c.w>=89.f && text.size()>10 && split!=std::string::npos)
    {
        label(text.substr(0,split),tx,ty+7,space,ink,.95f,false,true);
        label(text.substr(split+1),tx,ty-7,space,ink,.95f,false,true);
    }
    else
    {
        if(tool && text.size()>10)text=dockCaption(tool->id);
        label(text,tx,ty,space,ink,c.w<86.f?.88f:1.03f,false,true);
    }
}

void Hud::paintSelector()
{
    if(mBox[PinTools].isEmpty())return;
    const auto& pin=mBox[PinTools];
    const S32 cy=pin.getCenterY();
    for(S32 id=PrevHand;id<=PinTools;++id)
    {
        const auto& r=mBox[id];
        if(r.isEmpty())continue;
        const S32 x=r.getCenterX();
        const F32 hot=mHeat[id];
        LLRect box=r;
        box.translate(0,-2);
        plate(box,15.f,shadow%.55f);
        plate(r,15.f,hot>.25f?cream:gold);
        box=r;box.stretch(-1);
        plate(box,14.f,AurexaProfileDraw::mix(id==PinTools?garnet:rgb(0x092620),rgb(0x654628),hot*.65f));
        if(id==MainHand)
        {
            const std::string number=std::to_string(mHand+1)+" / "+std::to_string(hands());
            label(r.getWidth()<64?number:"Hand "+number,x,cy+3,r.getWidth()-3,cream,.94f);
            for(S32 n=0;n<hands();++n)
            {
                const S32 pos=x+6*n-3*(hands()-1);
                plate(centered(pos,cy-8,4,3),1.5f,n==mHand?gold:gold%.38f);
            }
        }
        else if(id==PinTools)
        {
            const bool compact=pin.getWidth()<76;
            AeloRPDraw::icon(Icon::Star,centered(compact?x:pin.mLeft+17,cy,14,14),gold);
            if(!compact)label(hands()==1?"Pin new tools":"Pin tools",x+9,cy,pin.getWidth()-27,cream,.95f);
        }
        else AeloRPDraw::icon(id==PrevHand?Icon::Back:Icon::Forward,centered(x,cy,14,14),cream);
    }
}

void Hud::paintHand()
{
    paintFelt();
    if(mDealt>0.f)
    {
        for(const S32 id:mStack)
        {
            const auto& c=mCards[id];
            if(c.w<.8f)continue;
            const S32 index=slotOf(id);
            const bool back=mMotion && mDealt<(4-index)*.074f+.35f;
            const bool previous=mMotion && mFlip>=0.f && mClock-mFlip<index*.038f+.18f;
            const S32 cell=back?10+mBack:id+(mDark!=previous?5:0);
            if(!mArt.texture)
            {
                plate(c.bounds(),7.f,mDark?shadow:cream);
                const auto* tool=extra(id);
                label(tool?tool->title:mHand?"Add tool":titles[id],ll_round(c.x),ll_round(c.y),ll_round(c.w*.9f),mDark?cream:shadow);
                continue;
            }
            Card under=c;under.y-=4.f;
            mArt.image(14,under,shadow%.51f);
            if((!mHand && open(id)) || mButton[id]->hasFocus() || mHover==id)
            {
                under=c;under.w+=6.f;under.h+=6.f;
                mArt.image(14,under,gold);
            }
            if(mHand && !back)paintExtra(c,id,mDark!=previous);
            else mArt.image(cell,c);
            if(mMotion && !back)
            {
                const bool over=mHover==id && mClock-mHoverAt<.48f;
                const F32 phase=over?(mClock-mHoverAt)/.48f:
                    std::fmod(mClock+5.25f-.16f*index,6.6f)-5.55f;
                mArt.glint(c,phase,over?.44f:.24f);
            }
            if(!mHand && id==Chat && !back && mUnread>0 && c.w>.75f*mSize)
            {
                const auto p=c.point(.805f,.84f);
                const S32 x=ll_round(p.mV[0]),y=ll_round(p.mV[1]);
                const F32 pulse=mMotion?1.f+.05f*std::sin(mClock*4.8f):1.f;
                const S32 h=ll_round(21.f*pulse),w=h+(mUnread>9?9:0);
                plate(centered(x,y,w+2,h+2),h*.5f,gold);
                plate(centered(x,y,w,h),h*.5f,garnet);
                label(mUnread>99?"99+":std::to_string(mUnread),x,y,w-3,LLColor4::white);
            }
        }
    }
    paintSelector();
    // Keep the intended gesture visible even while a captured card is off its
    // original slot. The labels mirror the mouse-up thresholds.
    if(!mFolded && !overlayOpen() && mNow>=mHintUntil && mHover>=0 && mHover<handSize &&
       (mDrag!=none || !mMotion || mClock-mHoverAt>.27f))
    {
        const auto* tool=extra(mHover);
        const std::string title=tool?tool->title:mHand?"Choose a tool":titles[mHover];
        const S32 dx=mX-mStartX,dy=mY-mStartY;
        std::string action;
        if(mDrag!=none)
        {
            if(mPair!=none)action=mNow-mPairSince>=.22?"Release to combine":"Hold to combine";
            else if(dy>llmax(22.f,mSize*.26f) && dy>std::abs(dx))action="Release to open";
            else if(std::abs(dx)>mSize*.34f && std::abs(dx)>std::abs(dy) && (!mHand || tool))
            {
                const S32 last=mHand?llmin(handSize,S32(mExtras.size())-(mHand-1)*handSize):handSize;
                const S32 to=llclamp(ll_round((mX-mWidth*.5f)/(.907f*mSize))+2,0,last-1);
                if(to!=slotOf(mDrag))
                {
                    action="Move to "+std::to_string(to+1);
                    const auto& target=mCards[mOrder[to]];
                    if(mArt.texture)mArt.image(14,target,gold%.29f);
                }
            }
            else if(std::abs(dx)<9 && std::abs(dy)<9)
                action=mHand && !tool?"Star to pin":"Flick up or drag sideways";
            else action="Release to cancel";
        }
        else if(tool)action="Right-click to unpin";
        else if(mHand)action="Star to pin";
        else action="Flick up to open";
        const S32 w=llmin(316,mWidth-22);
        const S32 x=mWidth/2,y=mBottom+19;
        const auto bg=centered(x,y,w,28);
        plate(bg,14.f,shadow%.95f);
        label(action.empty()?title:title+"   ·   "+action,x,y,w-20,cream,.95f);
    }
    if(mBox[Deck].isEmpty())return;
    for(S32 id:{Deck,Fold})
    {
        const auto& r=mBox[id];
        const F32 s=mCompact?.80f:1.f;
        const F32 rise=mMotion?mHeat[id]*5.f:0.f;
        const F32 x=F32(r.getCenterX()),y=r.mBottom+25.f+(id==Deck?53.f:44.f)*s+rise;
        if(mArt.texture)
        {
            if(id==Deck)mArt.image(15+mBack,{x,y,91.f*s,121.33f*s,-rise*.016f});
            else mArt.image(13,{x,y,79.f*s,105.33f*s,(mFolded?F_PI:0.f)-rise*.02f});
        }
        else
        {
            plate(centered(ll_round(x),ll_round(y),42,42),21.f,shadow);
            AeloRPDraw::icon(id==Deck?Icon::Apps:Icon::Dock,centered(ll_round(x),ll_round(y),20,20),gold);
        }
        const S32 ty=r.mBottom+11;
        const std::string text=id==Deck?(mHoldDeck?"Dealing…":"Tools · hold") :mFolded?"Deal hand":"Fold hand";
        label(text,r.getCenterX()+1,ty-1,r.getWidth(),shadow,1.f);
        label(text,r.getCenterX(),ty,r.getWidth(),mHeat[id]>.25f?LLColor4::white:cream,1.f);
    }
}

void Hud::paintTop()
{
    // A soft shade across the horizon keeps the lettering legible in full sun.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<3;++i)
    {
        const auto c=shadow%(i==0?.77f:i==1?.56f:0.f);
        gGL.color4fv(c.mV);
        const F32 y=F32(mHeight-i*(mNarrow?70:52));
        gGL.vertex2f(0.f,y);gGL.vertex2f(F32(mWidth),y);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    const auto& brand=mBox[Profile];
    if(!brand.isEmpty())
    {
        if(mArt.texture)mArt.crest(brand,.94f+.06f*mHeat[Profile]);
        else label("Wild Card",brand.getCenterX(),brand.getCenterY(),brand.getWidth(),cream,1.55f,false,true);
    }
    const auto& loc=mBox[Location];
    const S32 x=loc.getCenterX(),y=loc.getCenterY();
    const auto tone=mHeat[Location]>.35f?gold:cream;
    label(mRegion,x,y+(mNarrow?0:10),loc.getWidth()-28,tone,mNarrow?1.20f:1.46f,false,true);
    if(!mNarrow)
    {
        constexpr const char* points[]={"N","NE","E","SE","S","SW","W","NW"};
        const S32 index=(ll_round(mHeading/45.f)%8+8)%8;
        const S32 cy=y-15;
        for(S32 i=-1;i<=1;++i)
            label(points[(index+i+8)%8],x+i*94,cy,28,i==0?LLColor4::white:cream,1.f);
        for(S32 sign:{-1,1})for(S32 j=0;j<9;++j)
        {
            const S32 mark=x+sign*(20+j*7);
            gl_rect_2d(centered(mark,cy,1,j%4==0?8:5),gold%.77f);
        }
        gl_rect_2d(centered(x,cy+11,5,2),gold);
    }
    // A pair of brass counters flank the compass when the table has room.
    // Keep unread messages accessible while playing an alternate hand.
    for(S32 id:{Wallet,Inbox})
    {
        const auto& r=mBox[id];
        if(r.isEmpty())continue;
        const bool chat=id==Inbox;
        const bool bright=chat && (mUnread>0 || open(Chat));
        const F32 heat=mHeat[id];
        const S32 cx=r.mLeft+18,cy=r.getCenterY();
        const auto color=bright?garnet:rgb(0x10312a);
        plate(r,18.f,heat>.4f?cream:gold);
        auto insideBox=r;
        insideBox.stretch(-1);
        plate(insideBox,17.f,AurexaProfileDraw::mix(rgb(0x111516),color,.3f+.7f*heat));
        plate(centered(cx,cy,30,30),15.f,gold);
        plate(centered(cx,cy,28,28),14.f,color);
        const F32 yaw=mMotion?.4f*heat+(bright?.1f*mClock:0.f):0.f;
        for(S32 n=0;n<12;++n)
        {
            const F32 a=yaw+n*30.f*DEG;
            gl_rect_2d(centered(cx+ll_round(std::cos(a)*12.f),cy+ll_round(std::sin(a)*12.f),2,2),gold);
        }
        if(chat)AeloRPDraw::icon(Icon::Chat,centered(cx,cy,14,14),cream);
        else label("L$",cx,cy,20,cream,.91f,false,true);
        const std::string value=chat?(mUnread>0?std::to_string(mUnread)+" unread":"Messages"):
            gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
                std::to_string(gStatusBar->getBalance()):"••••";
        label(value,cx+60,cy,84,cream,1.02f,false,true);
    }
    for(S32 id=Talk;id<=Options;++id)
    {
        const auto& r=mBox[id];
        const bool volume=gSavedSettings.getBOOL("AeloWildCardSounds");
        const bool on=id==Talk?voiceOn():id==Sound?volume:open(Options);
        const auto icon=id==Talk?Icon::Voice:id==Sound?(volume?Icon::Speaker:Icon::Muted):Icon::Sliders;
        const S32 cx=r.getCenterX(),cy=r.getCenterY();
        const S32 d=r.getWidth()-3;
        plate(centered(cx,cy,d+1,d+1),d*.5f,mHeat[id]>.35f?cream:gold);
        plate(centered(cx,cy,d-1,d-1),d*.5f,on?garnet:rgb(0x17191d));
        plate(centered(cx,cy,d-7,d-7),d*.5f,gold%(.12f+.14f*mHeat[id]));
        plate(centered(cx,cy,d-9,d-9),d*.5f,on?garnet:rgb(0x18181d));
        AeloRPDraw::icon(icon,centered(cx,cy,18,18),on?cream:gold,1.45f);
        if(id==Talk && !on)gl_line_2d(cx-8,cy+8,cx+8,cy-8,gold);
    }
}

void Hud::paintWindow(S32 side)
{
    const auto& w=mWindow[side];
    if(w.id==none || w.area.isEmpty())return;
    const S32 id=base[side];
    const auto& r=w.area;
    const auto paper=mDark?rgb(0x171820):rgb(0xfff6e1);
    const auto ink=mDark?cream:rgb(0x281e17);
    const auto edge=mDark?gold:rgb(0xad803d);
    const auto accent=mDark?rgb(0xff9298):garnet;
    const auto shade=mDark?rgb(0x292832):rgb(0xf5e5c6);
    LLRect box=r;
    box.translate(0,-4);
    plate(box,15.f,shadow%.48f);
    plate(r,14.f,edge);
    box=r;box.stretch(-1);
    plate(box,13.f,paper);
    box.stretch(-5);
    plate(box,9.f,edge%.76f);
    box.stretch(-1);
    plate(box,8.f,paper);
    const S32 x=r.mLeft+20,space=r.getWidth()-80;
    const bool pinMessage=w.id==Deck && mWidth<1120 && !mHint.empty() && mNow<mHintUntil;
    const auto caption=pinMessage?mHint:w.id==Deck?"STAR TO PIN   ·   "+std::to_string(mExtras.size())+" / "+
        std::to_string(pinLimit):w.caption;
    label(caption,x,r.mTop-22,space,accent,.94f,true);
    label(w.title,x,r.mTop-43,space,ink,1.49f,true,true);
    const auto& closeBox=mBox[id];
    plate(closeBox,16.f,mHeat[id]>.2f?edge:shade);
    AeloRPDraw::icon(Icon::Close,centered(closeBox.getCenterX(),closeBox.getCenterY(),15,15),ink);
    const S32 count=S32(w.rows.size());
    for(S32 i=0;i<w.visible && i+w.offset<count;++i)
    {
        const auto& row=w.rows[i+w.offset];
        const S32 item=id+i+3;
        const auto& entry=mBox[item];
        const S32 cy=entry.getCenterY();
        if(mHeat[item]>.01f)plate(entry,7.f,shade%mHeat[item]);
        const S32 detail=row.detail.empty()?0:75;
        const S32 end=entry.mRight-26;
        const auto color=mHover==item?accent:ink;
        AeloRPDraw::icon(row.icon,centered(entry.mLeft+15,cy,18,18),color);
        label(row.text,entry.mLeft+32,cy,entry.getWidth()-60-detail,color,1.f,true);
        if(detail)label(row.detail,end-detail/2,cy,detail,accent,.96f);
        AeloRPDraw::icon(Icon::Forward,centered(entry.mRight-12,cy,13,13),edge);
        if(!side && row.pin)
        {
            const auto& chip=mBox[PinRow+i];
            const S32 cx=chip.getCenterX();
            const bool pin=pinned(row.pin);
            const F32 over=mHeat[PinRow+i];
            const S32 d=llmin(29,chip.getHeight()-1);
            plate(centered(cx,cy,d,d),d*.5f,pin?garnet:shade);
            const S32 star=16+(mMotion?ll_round(over*3.f):0);
            AeloRPDraw::icon(Icon::Star,centered(cx,cy,star,star),pin?gold:over>.25f?accent:ink);
        }
        if(i+1<w.visible && i+w.offset+1<count)
            gl_rect_2d(LLRect(entry.mLeft+7,entry.mBottom,entry.mRight-7,entry.mBottom-1),edge%.30f);
    }
    if(count>w.visible && w.visible)
    {
        label(std::to_string(w.offset/w.visible+1)+" / "+std::to_string((count+w.visible-1)/w.visible),
              r.getCenterX(),r.mBottom+25,100,ink);
        for(S32 i=1;i<=2;++i)
        {
            const auto& nav=mBox[id+i];
            if(nav.isEmpty())continue;
            plate(nav,9.f,mHeat[id+i]>.2f?edge:shade);
            AeloRPDraw::icon(i==1?Icon::Back:Icon::Forward,centered(nav.getCenterX(),nav.getCenterY(),18,18),ink);
        }
    }
}

void Hud::draw()
{
    if(mWidth<=0 || mHeight<=0)return;
    mArt.bind();
    if(mDealer->active())return; // Draw once through LLPopupView, above floating windows.
    paintTop();
    paintHand();
    paintWindow(1-mFront);paintWindow(mFront);
    if(!mHint.empty() && mNow<mHintUntil && (!open(Deck) || mWidth>=1120))
    {
        const S32 width=llmin(320,mWidth-18);
        const S32 y=llmin(mHeight-115,llmax(142,mBottom+26));
        plate(centered(mWidth/2,y,width,38),18.f,shadow%.95f);
        label(mHint,mWidth/2,y,width-14,cream);
    }
    LLPanel::draw();
}
} // namespace WildCard

void Orbit::sleepWildCard()
{
    if(!mWildCardActive)return;
    if(mPage==Page::Tools)show(Page::None);
    mWildCard->sleep();
    mWildCard->setVisible(false);
    mWildCardActive=false;
    mLayoutDirty=true;
    mNextSnapshot=0.;
    mHudTheme.clear();
    AeloNearbyRibbon::setCalm(false);
}

bool Orbit::updateWildCard(const LLCoordGL& mouse)
{
    if(AeloHudPack::active() || !AeloNativePremium::isWildCard(AurexaGlass::premiumStyle()))
    {
        sleepWildCard();
        return false;
    }
    const bool first=!mWildCardActive;
    if(!mWildCard)
    {
        LLPanel::Params p;
        p.name("Wild Card");
        p.rect(getLocalRect());
        p.mouse_opaque(false);
        mWildCard=new WildCard::Hud(p,[this](const std::string& command,bool stop)
        {
            return runSignatureCommand(command,stop);
        });
        addChildInBack(mWildCard);
    }
    if(first)
    {
        if(mSidekick && mBotProjected)LLFloaterReg::hideInstance("aelo_sidekick");
        mSidekick=false;
        stopVoice();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mHeld=KEY_NONE;
        show(Page::None);
        sRoleplayInBar=false;
        AeloNearbyRibbon::setCalm(true);
        mWildCardActive=true;
        mWildCard->setVisible(true);
    }
    for(auto* child:*getChildList())
        if(child!=mWildCard && child!=mVoiceAnchor && child->getVisible() && !launcherChild(child) && !dynamic_cast<LLChicletBar*>(child))child->setVisible(false);
    mWildCard->tick(mouse,pointerCoveredAt(mouse.mX,mouse.mY),first);
    if(mWildCard->overlayOpen())
    {
        if(getChildList()->front()!=mWildCard)sendChildToFront(mWildCard);
    }
    else if(getChildList()->back()!=mWildCard)sendChildToBack(mWildCard);

    const S32 w=getRect().getWidth(),h=getRect().getHeight(),floor=mWildCard->height();
    mManaged={};
    mManaged.actions={0,0,w,floor};
    mManaged.chiclets={llmax(4,w-194),h-120,w-12,h-90};
    mManaged.walk={llmax(4,w/2-92),floor+8,w/2+92,floor+74};
    const S32 chatBottom=llmin(h-160,llmax(128,floor+20));
    mManaged.chat={12,chatBottom,llmin(406,w-12),llmin(h-82,chatBottom+302)};
    mNoticeZone={llmax(8,w-372),llmax(floor+18,h-470),w-12,h-124};
    mVoiceAnchor->setShape(mWildCard->voiceBox());
    mVoiceAnchor->setVisible(!mWildCard->voiceBox().isEmpty());
    return true;
}

