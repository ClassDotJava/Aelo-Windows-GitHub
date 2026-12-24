// SPDX-License-Identifier: LGPL-2.1-only
// RIFT is a star atlas laid over the world: its tools are a constellation down the left edge, the heading
// runs along the top and the star map waits in the corner. The world stays interactive between them.
namespace Rift
{
namespace Finish = AeloNativePremium::SignatureFinish;
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using AeloSidekickCollection::Entry;
using Symbol = AeloIcons::Icon;
using TraceCity::Sheet;
using TraceCity::textAt;

enum Action : S32
{
    Inventory, Outfits, Portals, Chat, People, Camera, Voice, Sounds, Quick, Shift, Location,
    Preferences, Close, Full, Previous, Next, Choose, Model, Search, Map, Themes, Viewer,
    First, Second, Third, Fourth, Clock, Pulse, SwitchSet, EditPins, Core, Atlas, CatchStar, ShiftView, Slot=ShiftView+5,
    Option=Slot+8, Count=Option+16
};
constexpr S32 world=-1;
constexpr const char* names[ShiftView]={
    "Inventory","Outfits","Portals","Chat","People","Camera","Microphone","Glass sounds",
    "Quick Tools","Reality Shift","Places","RIFT settings","Back","Open full window",
    "Previous","Next","Open selected tool","Drag to rotate","Search","World map",
    "Themes","Viewer settings","First","Second","Third","Fourth",
    "Sky and lighting","Flow performance","Switch tools","Edit pins","Rift crystal","Starfall","Catch star"
};
constexpr Symbol symbols[]={
    Symbol::Package,Symbol::Outfit,Symbol::Discover,Symbol::Chat,Symbol::People,Symbol::Photo,
    Symbol::Voice,Symbol::Speaker,Symbol::Apps,Symbol::Sparkles,Symbol::Pin,Symbol::Sliders,
    Symbol::Close,Symbol::Forward,Symbol::Back,Symbol::Forward,Symbol::Play,Symbol::Necklace,
    Symbol::Search,Symbol::Map,Symbol::Palette,Symbol::Settings
};
constexpr S32 stars[]={Inventory,Outfits,Camera,Portals,Shift,People,Chat,Quick};
constexpr S32 wheel[]={Inventory,Outfits,Camera,Portals,Preferences,Voice,People,Chat};
// Only persist known, single-press tools. A stale settings file can never
// dispatch arbitrary commands or start a held action like push-to-talk.
struct Shortcut { const char* id; const char* label; Symbol icon; };
constexpr Shortcut tools[]={
    {"aurexa_environment","Lighting",Symbol::Sky},
    {"aurexa_ao_settings","AO",Symbol::Animation},
    {"aurexa_shop","Shop",Symbol::Shop},
    {"notification_well_window","Alerts",Symbol::Bell},
    {"aelo_weather","Weather",Symbol::Weather},
    {"voice_controls","Voice",Symbol::Voice},
    {"aelo_volume_mixer","Mixer",Symbol::Speaker},
    {"aelo_spaces","Spaces",Symbol::Spaces},
    {"aelo_flow","Flow",Symbol::Flow},
    {"aurexa_graphics","Graphics",Symbol::Performance},
    {"aelo_accessory_motion","Physics",Symbol::Necklace},
    {"aurexa_pose","Poses",Symbol::Pose},
    {"aelo_together","Together",Symbol::People},
    {"aelo_photo_session","Sessions",Symbol::PhotoSession},
    {"aelo_body_motion","Motion",Symbol::BodyMotion},
    {"rp_creator_stores","Stores",Symbol::Store}
};
static_assert(std::size(tools)==Count-Option);
using Pins=std::array<S32,Option-Slot>;
Pins pinsFrom(const std::string& value)
{
    Pins pins{};
    S32 n=0;
    const auto append=[&](S32 tool)
    {
        if(n<S32(pins.size()) && std::find(pins.begin(),pins.begin()+n,tool)==pins.begin()+n)
            pins[n++]=tool;
    };
    std::string_view list(value);
    while(!list.empty() && n<S32(pins.size()))
    {
        const auto comma=list.find(',');
        const auto id=list.substr(0,comma);
        for(S32 i=0;i<Count-Option;++i)if(id==tools[i].id)append(i);
        if(comma==std::string_view::npos)break;
        list.remove_prefix(comma+1);
    }
    for(S32 i=0;i<Option-Slot;++i)append(i);
    return pins;
}
constexpr S32 layers[]={Chat,Inventory,Portals,Outfits,People};
constexpr S32 layerCount=S32(std::size(layers));
static_assert(Slot-ShiftView==layerCount);
constexpr const char* prefs[]={"AeloRiftMotion","AeloRiftLabels","AeloRiftSounds"};
constexpr const char* options[]={"Motion","Tool labels","Glass sounds"};
constexpr const char* routes[]={"aelo_inventory_flow","appearance","places","im_container","aelo_people","aelo_photo_studio"};
constexpr const char* sections[]={"COLLECTION","WARDROBE","DESTINATIONS","MESSAGES","FRIENDS ONLINE"};
constexpr LLFolderType::EType categories[]={LLFolderType::FT_OBJECT,LLFolderType::FT_CLOTHING,LLFolderType::FT_BODYPART};
constexpr const char* labels[]={"Objects","Clothing","Body parts"};
const auto ink=rgb(0xF7F5FF),soft=rgb(0xC1BBD9),glow=rgb(0xCEB9FF),midnight=rgb(0x100D24);
const auto page=Finish::paper("rift");

void caption(const std::string& words,S32 x,S32 y,S32 width,F32 scale=1.f)
{
    textAt(words,x+1,y-1,width,rgb(0x050414),scale,true,true);
    textAt(words,x,y,width,ink,scale,true,true);
}

// Colour-interpolated facets for the compass and the stars.
struct CrystalCut
{
    const LLColor4 silver=rgb(0xCCDDFF), ice=rgb(0x94E9FF), iris=rgb(0xAA8DFF);
    const LLColor4 violet=rgb(0x7451CE), blue=rgb(0x44449F), dark=rgb(0x120E2B);
    const F32 time;
    explicit CrystalCut(F32 t):time(t)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
    }
    ~CrystalCut()
    {
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
    static void point(F32 x,F32 y,const LLColor4& c)
    {
        gGL.color4fv(c.mV);
        gGL.vertex2f(x,y);
    }
    static void face(F32 x,F32 y,F32 u,F32 v,F32 a,F32 b,
                     const LLColor4& c1,const LLColor4& c2,const LLColor4& c3)
    {
        point(x,y,c1);point(u,v,c2);point(a,b,c3);
    }
    void flare(F32 x,F32 y,F32 r) const
    {
        for(F32 s:{-1.f,1.f})
        {
            face(x,y+r*.2f,x+s*r,y,x,y-r*.2f,ink,ice%0.f,iris%.65f);
            face(x-r*.13f,y,x,y+s*r*.83f,x+r*.13f,y,ice,iris%0.f,ink);
        }
    }
    // A polished triangular blade, with its own off-axis ridge and reflection.
    void shard(F32 x,F32 y,F32 tipX,F32 tipY,F32 width,F32 phase) const
    {
        const F32 dx=tipX-x,dy=tipY-y;
        const F32 scale=width/std::sqrt(dx*dx+dy*dy+1.f);
        const F32 a=x-dy*scale,b=y+dx*scale,c=x+dy*scale,d=y-dx*scale;
        const F32 u=x+dx*.31f-dy*scale*.18f,v=y+dy*.31f+dx*scale*.18f;
        const F32 shine=.5f+.5f*std::sin(phase+time*2.4f);
        const auto light=AurexaProfileDraw::mix(iris,ice,shine);
        face(a,b,c,d,u,v,blue,dark,iris);
        face(a,b,u,v,tipX,tipY,light,violet,ink);
        face(u,v,c,d,tipX,tipY,dark,blue,light);
        face(a,b,u,v,x,y,ink%.64f,light%.37f,blue%.28f);
        face(a,b,a+dy*scale*.22f,b-dx*scale*.22f,tipX,tipY,ink,ice%.05f,ink);
        face(u,v,u+dy*scale*.13f,v-dx*scale*.13f,tipX,tipY,silver,iris%.18f,ice);
    }
};

// A moving glint follows the actual line between two fixed stars. Keep
// this out of the atlas batch so the glyphs and hit targets never drift.
void starThread(S32 x,S32 y,S32 tx,S32 ty,F32 phase,F32 heat)
{
    gl_line_2d(x,y,tx,ty,glow%(.28f+.34f*heat));
    const F32 f=phase-std::floor(phase);
    const F32 light=std::sin(F_PI*f);
    const S32 a=x+ll_round(f*(tx-x)),b=y+ll_round(f*(ty-y));
    Finish::diamond(a,b,5,glow%(.23f*light));
    Finish::diamond(a,b,2,ink%(.91f*light));
}

// Use a feathered pool of light. The centre has enough contrast on snow
// and the edge fades away over the scene without a rectangular backing.
void haze(F32 cx,F32 cy,F32 rx,F32 ry,const LLColor4& color)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto rim=color%0.f,mid=color%.78f;
    const S32 n=rx>80.f?36:18;
    const F32 du=std::cos(F_TWO_PI/n),dv=std::sin(F_TWO_PI/n);
    F32 u=1.f,v=0.f;
    for(S32 i=0;i<n;++i)
    {
        const F32 a=u*du-v*dv,b=u*dv+v*du;
        const F32 x=cx+rx*u,y=cy+ry*v,s=cx+rx*a,t=cy+ry*b;
        const F32 l=cx+rx*u*.51f,k=cy+ry*v*.51f,p=cx+rx*a*.51f,q=cy+ry*b*.51f;
        CrystalCut::face(cx,cy,l,k,p,q,color,mid,mid);
        CrystalCut::face(l,k,x,y,p,q,mid,rim,mid);
        CrystalCut::face(p,q,x,y,s,t,mid,rim,rim);
        u=a;v=b;
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void orbitLine(F32 cx,F32 cy,F32 rx,F32 ry,F32 tilt,F32 start,F32 arc,const LLColor4& color)
{
    const S32 n=llclamp(ll_round((rx+ry)*std::abs(arc)*.13f),6,112);
    const F32 c=std::cos(tilt),s=std::sin(tilt);
    const F32 du=std::cos(arc/n),dv=std::sin(arc/n);
    F32 u=std::cos(start),v=std::sin(start);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::LINE_STRIP);
    gGL.color4fv(color.mV);
    for(S32 i=0;i<=n;++i)
    {
        gGL.vertex2f(cx+c*rx*u-s*ry*v,cy+s*rx*u+c*ry*v);
        const F32 a=u*du-v*dv;
        v=u*dv+v*du;
        u=a;
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// The star map and the sign both notice a new place. It sounds once.
void welcome()
{
    static F64 last=-9.;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if(now-last>4.)playSignature("arrival");
    last=now;
}

#include "llaeloriftkit.inc"
#include "llaeloriftgalaxy.inc"
#include "llaelostarfall.inc"

class Hud final : public LLPanel
{
    Sheet mHorizon{{"aurexa/signature/rift-horizon.png"},8,8};
    Sheet mKeys{{"aurexa/signature/rift-anchors.png"},8,8};
    Sheet mJewels{{"aurexa/signature/rift-collection.png"},8,16};
    // The winged crystal over the heading, the fracture down the edge, and the painted night, chart and dial.
    Sheet mNexus{{"aurexa/signature/rift-nexus.png"},4,16};
    Sheet mFracture{{"aurexa/signature/rift-fracture.png"},16,4};
    Sheet mVeil{{"aurexa/signature/rift-atlas-veil.png"},1,1};
    Sheet mCrown{{"aurexa/signature/rift-atlas-crown.png"},1,1};
    Sheet mChart{{"aurexa/signature/rift-atlas-chart.png"},1,1};
    Sheet mDial{{"aurexa/signature/rift-atlas-dial.png"},2,1};
    std::array<LLButton*,Count> mKeysHit{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::array<std::string,4> mRowHints{};
    Pins mPins{};
    bool mFavorites=true,mEditing=false;
    S32 mChanging=world;
    F64 mNextStatus=0.;
    std::string mClock,mRate,mWhere;
    using Launch=std::function<bool(const std::string&,bool)>;
    Launch mRun;
    bool mVoice=false;
    void stopVoice()
    {
        if(mVoice)mRun("speak",true);
        mVoice=false;
    }
    LLRect mPanel;
    LLUUID mAccount,mConfirm;
    std::vector<Entry> mPlaces,mOutfits,mFriends,mChats;
    S32 mW=0,mH=0,mPage=world,mSaved=world,mIndex=0,mSelected=1,mItem=0,mHover=world;
    S32 mSavedIndex=0,mGrab=world,mStartX=0,mStartY=0,mUnread=0;
    S32 mCx=0,mCy=0,mAim=world;
    // Where the Atlas stands: the tools' column, the heading's reach and the star map's dial.
    S32 mRailTop=0,mRailStep=0,mRailWide=0,mTape=0,mDialX=0,mDialY=0,mDialR=0;
    static constexpr S32 railLabel=124;
    bool mExpanded=true,mBank=false,mDragged=false,mDock=false;
    F32 mSpread=0.f,mSwap=1.f;
    F64 mLastWheel=-1.,mPressedAt=0.;
    Starfall* mGalaxy=nullptr;
    static constexpr F64 holdTime=.48;
    F32 mTurn=0.f,mAtPress=0.f,mTime=0.f,mOpen=0.f,mHeading=0.f,mSlide=0.f;
    F64 mNow=0.,mConfirmUntil=0.,mHintUntil=0.,mHoverSound=0.;
    bool mMotion=true,mLabels=true,mHolding=false;
    std::string mHint;
    SignatureRest::Arrival mPlace;
    bool overlay() const {return mPage==Shift || mPage==Quick || mPage==Atlas;}
    bool panel() const {return mPage!=world && !overlay();}
    bool compactTools() const {return mW<450 || mH<430;}
    bool tight() const {return mW<520 || mH<430;}
    bool showLabels() const {return mLabels && !tight();}
    // The pins take the tools' places only where they have no room of their own.
    bool bank() const {return mBank && !mDock;}
    static bool satellite(S32 id)
    {
        return (id>=Slot && id<Option) || std::find(std::begin(stars),std::end(stars),id)!=std::end(stars);
    }
    bool canLocate() const {return !AurexaRLV::blocked("showloc");}
    S32 layerAt(S32 offset) const {return layers[(mSelected+offset+layerCount)%layerCount];}
    bool canBrowse() const {return !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable();}
    bool showNames() const {return !AurexaRLV::blocked("shownames");}
    S32 rows() const {return llclamp((mPanel.getHeight()-130)/48,1,4);}
    S32 step() const {return mPage==Portals?1:rows();}
    S32 entries() const
    {
        if(mPage==Portals)return S32(mPlaces.size());
        if(mPage==People)return S32(mFriends.size());
        if(mPage==Outfits)return S32(mOutfits.size());
        if(mPage==Chat)return S32(mChats.size())+1;
        return 0;
    }
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=0;i<Count;++i)
            if(!mBox[i].isEmpty() && mBox[i].pointInRect(x,y))return i;
        return world;
    }
    bool intercept(S32 x,S32 y) const
    {
        return overlay() || (panel() && mPanel.pointInRect(x,y)) || hit(x,y)!=world;
    }
    void hint(const std::string& text){mHint=text;mHintUntil=mNow+2.;}
    void releaseGrip()
    {
        mGrab=mAim=world;mDragged=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void loadEntries();
    void layout();
    void activate(S32 id);
    void choose(S32 next,bool back=false,bool favorites=true);
    void scroll(S32 direction);
    void showFull(S32 id,const LLSD& key=LLSD());
    void open(const char* name,const LLSD& key=LLSD())
    {
        choose(world);
        LLFloaterReg::showInstance(name,key,true);
    }
    void confirmTravel();
    void paintWorld();
    void paintPanel();
    void paintShift();
    void paintSky();
    void paintSatellites();
    void paintQuick();
    void paintPins();
    void layoutTop();
    void layoutRail();
    void layoutDial();
    void paintEdge();
    void paintTop();
    void paintTape();
    void paintRail();
    void paintDial();
    S32 railX(S32 i) const;
    LLRect railBox(S32 i) const;
    void label(const std::string& words,S32 x,S32 y,S32 width,const LLColor4& color,F32 scale=1.f)
    {
        textAt(words,x+1,y-1,width,rgb(0x050414)%color.mV[VALPHA],scale,true);
        textAt(words,x,y,width,color,scale,true);
    }
    S32 starId(S32 i) const {return bank()?Slot+i:stars[i];}
    S32 aim(S32 x,S32 y) const;
    void track(S32 x,S32 y);
    void pinTips();
    void editPin(S32 slot);
    void assign(S32 tool);
    void launch(S32 tool);
    void preview(const LLRect& r);
    void destination(const LLRect& r,S32 slot);
    void button(S32 id,const std::string& text,bool primary=false);
    void glyph(S32 id,S32 x,S32 y,S32 size,const LLColor4& color=ink)
    {
        const bool muted=(id==Sounds && !gSavedSettings.getBOOL("AeloRiftSounds"));
        AeloIconDraw::draw(muted?Symbol::Muted:symbols[id],centered(x,y,size,size),color,false,mMotion);
        if(id==Voice && !voiceOn())
            for(S32 j=-size/2;j<=size/2;++j)gl_rect_2d(x+j,y-j+1,x+j+2,y-j-1,color);
    }
public:
    Hud(const LLPanel::Params& params,Launch launch):LLPanel(params),mRun(std::move(launch))
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const std::string title=i>=Option?tools[i-Option].label:
                i>=Slot?"Pinned tool "+std::to_string(i-Slot+1):
                i>=ShiftView?"Show "+std::string(names[layers[i-ShiftView]]):std::string(names[i]);
            mKeysHit[i]=headerHitControl(*this,title,[this,i]{activate(i);},false);
            mKeysHit[i]->setVisible(false);
        }
        LLPanel::Params scene;
        scene.name("Starfall");scene.rect(getLocalRect());scene.mouse_opaque(true);
        mGalaxy=new Starfall(scene,[this](){choose(world,true);});
        addChild(mGalaxy);
        mKeysHit[Core]->setToolTip(std::string("Hold for Starfall · click to fold · drag to a tool · right-click for pins"));
        mKeysHit[Atlas]->setToolTip(std::string("Starfall · your star map"));
        mKeysHit[Location]->setToolTip(std::string("Places"));
        mKeysHit[CatchStar]->setToolTip(std::string("Save the place you just left to Planets"));
        mKeysHit[Quick]->setToolTip(std::string("Quick tools · right-click for pins"));
        mKeysHit[Voice]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mKeysHit[Voice]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        mKeysHit[Voice]->setToolTip(std::string("Talk · right-click for voice settings"));
        mKeysHit[Camera]->setToolTip(std::string("Photo Studio · full camera and capture settings"));
        mKeysHit[Sounds]->setToolTip(std::string("Glass sounds · right-click for the volume mixer"));
        mKeysHit[Shift]->setToolTip(std::string("Reality Shift · swipe or scroll between views · right-click for Essentials"));
    }
    void depart(){mGalaxy->depart();}
    void sleep()
    {
        mGalaxy->suspendFlight();
        releaseGrip();
        stopVoice();
        if(gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
        mSaved=mPage=mHover=world;mHolding=false;mTime=0.f;mNow=0.;mNextStatus=0.;
        mFavorites=true;mChanging=world;mEditing=false;
        mExpanded=true;mBank=false;mSpread=0.f;mSwap=1.f;mLastWheel=-1.;
        mConfirm.setNull();mHint.clear();mHeat.fill(0.f);mPlace.reset();
        mPlaces.clear();mOutfits.clear();mFriends.clear();mChats.clear();
    }
    const LLRect& voiceBox() const {return mBox[Voice];}
    // Where the viewer may put its own windows: right of the tools, and above the star map.
    S32 railEdge() const {return front() || mBox[starId(0)].isEmpty()?0:mRailWide;}
    S32 dialTop() const {return mBox[Atlas].isEmpty()?0:mBox[Atlas].mTop;}
    bool front() const {return overlay() || panel();}
    // Tools dropped on this HUD: where they sit in its artwork, and how each is painted.
    void toolSeats(S32 places,std::vector<LLRect>& seats) const;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face);
    LLRect allToolsBox() const
    {
        if(front() || mBox[Voice].isEmpty())return {};
        auto box=mBox[Voice];
        box.translate(3*(mBox[Sounds].getCenterX()-box.getCenterX()),0);
        return box;
    }
    void shift(){choose(Shift);}
    void tick(const LLCoordGL& mouse,bool covered);
    void draw() override;
    bool key(KEY key,MASK mask,bool repeated);
    bool release(KEY key)
    {
        if(key!=' ' || !mHolding)return false;
        mHolding=false;
        if(mPage==Shift && gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount() &&
           !gFocusMgr.getTopCtrl() && (!gFocusMgr.getKeyboardFocus() || gFocusMgr.childHasKeyboardFocus(this)))
            activate(Choose);
        return true;
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mPage==Atlas)return mGalaxy->handleScrollWheel(x,y,clicks);
        if(mPage==world)
        {
            const S32 id=hit(x,y);
            if(id!=Core && id!=SwitchSet && !satellite(id))return false;
            if(clicks && mGrab==world && !mDock && mNow-mLastWheel>.22)activate(SwitchSet);
            if(clicks)mLastWheel=mNow;
            return true;
        }
        if(mPage==Shift || (panel() && mPanel.pointInRect(x,y)))
        {
            if(clicks)scroll(clicks>0?1:-1);
            return true;
        }
        return overlay();
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 id=hit(x,y);
        if(mGrab==Core){releaseGrip();return true;}
        if(id==Core || (mPage==world && id==Quick)){choose(Quick);return true;}
        if(id>=Slot && id<Option){editPin(id-Slot);return true;}
        if(id==Shift){activate(Quick);return true;}
        if(id>=Inventory && id<=Camera){showFull(id);return true;}
        if(id==Voice){open("chat_voice");return true;}
        if(id==Sounds){open("aelo_volume_mixer");return true;}
        return LLPanel::handleRightMouseDown(x,y,mask) || intercept(x,y);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 id=hit(x,y);
        if(id!=world)AurexaAudio::reserveSignatureClick();
        if(id==Core || id==Model ||
           (mPage==Shift && id>=First && id<=Third))
        {
            if(id==Core)mPressedAt=LLFrameTimer::getElapsedSeconds();
            mGrab=id;mStartX=x;mStartY=y;mAtPress=mTurn;
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        return LLPanel::handleMouseDown(x,y,mask) || intercept(x,y);
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mGrab!=world)
        {
            if(mPage==Shift)mSlide=mMotion?llclamp((x-mStartX)/54.f,-1.f,1.f):0.f;
            else if(mGrab==Model)mTurn=mAtPress+(x-mStartX)*.022f;
            else if(mGrab==Core)track(x,y);
            return true;
        }
        return LLPanel::handleHover(x,y,mask) || intercept(x,y);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mGrab==world)return LLPanel::handleMouseUp(x,y,mask) || intercept(x,y);
        const S32 id=mGrab;
        if(mPage==Shift && llmax(std::abs(x-mStartX),std::abs(y-mStartY))>=32)
        {
            releaseGrip();
            if(std::abs(x-mStartX)>std::abs(y-mStartY))scroll(x<mStartX?1:-1);
            return true;
        }
        if(id==Core)track(x,y);
        if(id==Core && !mDragged && LLFrameTimer::getElapsedSeconds()-mPressedAt>=holdTime)
        {
            releaseGrip();
            if(gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount())activate(Atlas);
            return true;
        }
        const S32 target=id==Core && mDragged?mAim:(id!=Model && hit(x,y)==id?id:world);
        const auto source=mKeysHit[id]->calcScreenRect();
        releaseGrip();
        if(target!=world && gFocusMgr.getAppHasFocus() && !LLModalDialog::activeCount())
        {
            const AeloAppearance::ScopedWindowOrigin origin(source);
            activate(target);
        }
        return true;
    }
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override
    {
        if(intercept(x,y))return true;
        return LLPanel::handleDoubleClick(x,y,mask);
    }
    void onMouseCaptureLost() override {mGrab=mAim=world;mDragged=false;LLPanel::onMouseCaptureLost();}
};

// Snapshot only IDs and display labels on entry. Never load chat history or
// mark a conversation read until its actual window is requested.
void Hud::loadEntries()
{
    if((mPage==People || mPage==Shift) && showNames())mFriends=AeloSidekickCollection::friendsOnline();
    if((mPage==Outfits || mPage==Shift) && canBrowse())mOutfits=AeloSidekickCollection::outfits();
    if(mPage==Chat || mPage==Shift)
    {
        mChats.clear();
        auto* container=LLFloaterIMContainer::findInstance();
        if(container && LLIMModel::instanceExists() && showNames())
        {
            auto& model=LLIMModel::instance();
            for(const auto& [id,item]:container->aeloConversations())
                if(item && id.notNull() && model.findIMSession(id))mChats.push_back({id,item->getDisplayName()});
            std::stable_sort(mChats.begin(),mChats.end(),[&](const Entry& a,const Entry& b)
                {return model.getNumUnread(a.id)>model.getNumUnread(b.id);});
        }
    }
    if(mPage!=Portals && mPage!=Shift)return;
    mPlaces.clear();
    if(!canLocate() || !canBrowse())return;
    // Start in Favourites and only walk landmark subfolders, never all inventory.
    std::vector<LLUUID> pending;
    for(auto kind:{LLFolderType::FT_FAVORITE,LLFolderType::FT_LANDMARK})
    {
        const auto folder=gInventory.findCategoryUUIDForType(kind);
        if(folder.notNull())pending.push_back(folder);
    }
    for(size_t i=0;i<pending.size() && mPlaces.size()<40;++i)
    {
        LLInventoryModel::cat_array_t* subs=nullptr;
        LLInventoryModel::item_array_t* items=nullptr;
        gInventory.getDirectDescendentsOf(pending[i],subs,items);
        if(subs)for(const auto& sub:*subs)
            if(sub && pending.size()<64)pending.push_back(sub->getUUID());
        if(items)for(const auto& item:*items)
        {
            if(item && !item->getIsLinkType() && item->getType()==LLAssetType::AT_LANDMARK &&
               item->getAssetUUID().notNull())mPlaces.push_back({item->getUUID(),item->getName()});
            if(mPlaces.size()>=40)break;
        }
    }
}

void Hud::pinTips()
{
    for(S32 i=0;i<Option-Slot;++i)
    {
        const auto& tool=tools[mPins[i]];
        const std::string label=std::to_string(i+1)+" · "+tool.label;
        mKeysHit[Slot+i]->setToolTip(label+(mEditing?" · replace shortcut":" · right-click to replace"));
    }
    mKeysHit[SwitchSet]->setToolTip(mPage==world?
        std::string(bank()?"Show world tools":"Show pinned tools"):std::string(mFavorites?"Browse essential tools":"Show pinned tools"));
    mKeysHit[EditPins]->setToolTip(std::string(mEditing?"Finish editing":"Choose a pin to replace"));
}

void Hud::editPin(S32 slot)
{
    if(mPage!=Quick)choose(Quick);
    else playSignature("select",slot%6);
    mChanging=slot;
    mOpen=mTime;
    layout();
}

void Hud::assign(S32 tool)
{
    if(mChanging<0 || mChanging>=S32(mPins.size()))return;
    // Reassigning a current pin swaps the two shortcuts, keeping all eight distinct.
    const auto other=std::find(mPins.begin(),mPins.end(),tool);
    if(other!=mPins.end())*other=mPins[mChanging];
    mPins[mChanging]=tool;
    std::string list;
    for(const S32 pick:mPins)
    {
        if(!list.empty())list+=',';
        list+=tools[pick].id;
    }
    gSavedSettings.setString("AeloRiftFavorites",list);
    playSignature("select",mChanging%6);
    mChanging=world;
    mEditing=false;
    mOpen=mTime;
    pinTips();
    layout();
}

void Hud::launch(S32 tool)
{
    if(!mRun(tools[tool].id,false))return hint(std::string(tools[tool].label)+" unavailable");
    playSignature("open");
    choose(world);
}

void Hud::choose(S32 next,bool back,bool favorites)
{
    releaseGrip();
    stopVoice();
    if(mPage==Atlas)mGalaxy->leave();
    mFavorites=favorites;mEditing=false;mChanging=world;
    if(next==Shift || next==Quick)
    {
        if(!overlay()){mSaved=mPage;mSavedIndex=mIndex;}
        playSignature(next==Shift?"shift":"open");
    }
    else
    {
        mSaved=world;
        if(!back && next>=Inventory && next<=People)playSignature("select",next);
        for(S32 i=0;i<layerCount;++i)if(layers[i]==next)mSelected=i;
    }
    if(gFocusMgr.childHasKeyboardFocus(this))gFocusMgr.setKeyboardFocus(nullptr);
    mHolding=false;mPage=next;mOpen=mTime;mIndex=back && next!=world?mSavedIndex:0;mSlide=0.f;
    if(next==Atlas)mGalaxy->enter();
    if(next==Quick || next==world)pinTips();
    mConfirm.setNull();mHint.clear();
    loadEntries();
    layout();
}

void Hud::showFull(S32 id,const LLSD& args)
{
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
    if(id==Portals && !canLocate())return hint("Location hidden");
    if(id==People && !showNames())return hint("Names hidden");
    playSignature("open");
    if(id==Preferences)return open("aelo_settings");
    if(id>=Inventory && id<=Camera)open(routes[id],args);
}

void Hud::confirmTravel()
{
    if(mIndex>=S32(mPlaces.size()))return;
    const auto& entry=mPlaces[mIndex];
    auto* item=gInventory.getItem(entry.id);
    const auto trash=gInventory.findCategoryUUIDForType(LLFolderType::FT_TRASH);
    if(!item || item->getIsLinkType() || item->getType()!=LLAssetType::AT_LANDMARK ||
       item->getName()!=entry.name || item->getAssetUUID().isNull() || !gAgent.getRegion() ||
       (trash.notNull() && gInventory.isObjectDescendentOf(entry.id,trash)) ||
       gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || AurexaRLV::blocked("tplm") ||
       !canLocate() || !canBrowse())return hint("Teleport unavailable");
    if(mConfirm!=entry.id || mNow>=mConfirmUntil)
    {
        mConfirm=entry.id;mConfirmUntil=mNow+5.;
        playSignature("select",2);
        return;
    }
    const auto asset=item->getAssetUUID();
    choose(world);
    playSignature("travel");
    gAgent.teleportViaLandmark(asset);
}

void Hud::scroll(S32 direction)
{
    mConfirm.setNull();
    if(mPage==Shift)
    {
        mSelected=(mSelected+direction+layerCount)%layerCount;
        mSlide=mMotion?(direction>0?1.f:-1.f):0.f;
    }
    else if(mPage==Inventory){mItem=(mItem+direction+3)%3;mTurn=0.f;}
    else if(entries()>step())
    {
        const S32 pages=(entries()+step()-1)/step();
        mIndex=((mIndex/step()+direction+pages)%pages)*step();
    }
    else return;
    playSignature("select",mPage==Shift?layers[mSelected]:mPage==Inventory?mItem:mPage);
    layout();
}
void Hud::activate(S32 id)
{
    if(id==Atlas)
    {
        if(!canLocate() || !gAgent.getRegion())return hint("Location hidden");
        choose(Atlas);return;
    }
    if(id==CatchStar){hint(mGalaxy->catchStar());layout();return;}
    if(mPage==world && (id==Core || id==SwitchSet))
    {
        if(id==Core)mExpanded=!mExpanded;
        else
        {
            mBank=!mBank;
            mExpanded=true;
            mSwap=mMotion?0.f:1.f;
            pinTips();
        }
        playSignature(id==SwitchSet?"shift":mExpanded?"open":"back");
        layout();
        return;
    }
    if(id>=Option && id<Count)return assign(id-Option);
    if(id>=Slot && id<Option)
    {
        if(mEditing)return editPin(id-Slot);
        return launch(mPins[id-Slot]);
    }
    if(id>=ShiftView && id<Slot)
    {
        if(mPage!=Shift || id-ShiftView==mSelected)return;
        const S32 delta=id-ShiftView-mSelected;
        const S32 offset=(delta+layerCount+layerCount/2)%layerCount-layerCount/2;
        scroll(offset);
        return;
    }
    if(id==Clock)return launch(0);
    if(id==Pulse)return launch(8);
    if(id==EditPins || id==SwitchSet || (id==Close && (mChanging!=world || mEditing)))
    {
        stopVoice();
        if(id==SwitchSet){mFavorites=!mFavorites;mEditing=false;}
        else if(id==EditPins)mEditing=!mEditing;
        else if(mChanging!=world)mChanging=world;
        else mEditing=false;
        playSignature(id==Close?"back":"shift");
        mOpen=mTime;
        pinTips();
        layout();
        return;
    }
    if(id==Close)
    {
        choose(overlay()?mSaved:world,true);
        playSignature("back");
    }
    else if(id==Quick || id==Shift)
    {
        if(mPage==id)return activate(Close);
        choose(id,false,id!=Quick);
    }
    else if(id==Previous || id==Next)scroll(id==Previous?-1:1);
    else if(id==Full)showFull(mPage);
    else if(id==Voice)
    {
        if(!LLVoiceClient::getInstance()->voiceEnabled())open("chat_voice");
    }
    else if(id==Sounds || (mPage==Preferences && id>=First && id<=Third))
    {
        const char* pref=prefs[id==Sounds?2:id-First];
        const bool value=!gSavedSettings.getBOOL(pref);
        gSavedSettings.setBOOL(pref,value);
        playSignature(value?"on":"off");
    }
    else if(id==Location)showFull(Portals);
    else if(id==Search)open("aelo_search_everything");
    else if(id==Themes)open("aurexa_theme");
    else if(id==Viewer)open("aelo_settings");
    else if(id==Map)
    {
        if(!canLocate() || AurexaRLV::blocked("showworldmap"))return hint("Map unavailable");
        open("world_map");
    }
    else if(id==Camera)showFull(Camera);
    else if(id==Preferences || (id>=Inventory && id<=People))
    {
        if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
        if(id==Portals && !canLocate())return hint("Location hidden");
        if(id==People && !showNames())return hint("Names hidden");
        choose(id==mPage?world:id);
    }
    else if(mPage==Shift && (id==Choose || (id>=First && id<=Third)))
    {
        activate(layerAt(id==Choose?0:id-Second));
    }
    else if(id==Choose && mPage==Portals)confirmTravel();
    else if(mPage==Inventory && id==Choose)
    {
        if(!canBrowse())return hint("Inventory unavailable");
        const auto folder=gInventory.findCategoryUUIDForType(categories[mItem]);
        if(folder.isNull())return hint("Folder unavailable");
        showFull(Inventory,LLSD().with("folder",folder));
    }
    else if(id>=First && id<=Fourth)
    {
        const S32 offset=id-First;
        if(mPage==Inventory && offset<3)
        {
            mItem=offset;mTurn=0.f;
            playSignature("select",offset);
            return;
        }
        const S32 index=mIndex+offset;
        if(index>=entries())return;
        if(mPage==Outfits)
        {
            if(!canBrowse() || !AeloSidekickCollection::wear(mOutfits[index]))return hint("Outfit unavailable");
            choose(world);
        }
        else if(mPage==People)
        {
            if(!showNames() || !AeloSidekickCollection::message(mFriends[index]))return hint("Friend unavailable");
            choose(world);
        }
        else if(mPage==Chat)
        {
            if(!index)return showFull(Chat,LLSD().with("aelo_tab","nearby_chat"));
            const auto session=mChats[index-1].id;
            if(!showNames() || !LLIMModel::instanceExists() || !LLIMModel::instance().findIMSession(session))
                return hint("Conversation unavailable");
            choose(world);
            if(auto* chat=LLFloaterIMSession::show(session))chat->setFocus(true);
            else showFull(Chat);
        }
    }
}

bool Hud::key(KEY key,MASK mask,bool repeated)
{
    if(mask==MASK_NONE && key==KEY_ESCAPE && mGrab==Core){releaseGrip();return true;}
    if(mask!=MASK_NONE || (gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))return false;
    if(mPage==Atlas)return mGalaxy->key(key,mask,repeated);
    if(key==KEY_ESCAPE && mPage!=world)
    {
        if(!repeated)activate(Close);
        return true;
    }
    if(mPage==Quick && mFavorites && mChanging==world && key>='1' && key<='8')
    {
        if(!repeated)activate(Slot+key-'1');
        return true;
    }
    // Never take Space away from movement or a text editor in the world.
    if(key==' ' && (mHover==Shift || mPage==Shift))
    {
        if(!repeated){if(mPage!=Shift)shift();mHolding=true;}
        return true;
    }
    if(mPage!=Shift && mPage!=Inventory && mPage!=Portals)return false;
    if(key==KEY_LEFT || key==KEY_RIGHT){scroll(key==KEY_LEFT?-1:1);return true;}
    if(mPage==Shift && key==KEY_RETURN){if(!repeated)activate(Choose);return true;}
    return false;
}

// A drag from the crystal ends on a tool. It uses the places the stars will have,
// so a quick flick works while they are still flying out.
S32 Hud::aim(S32 x,S32 y) const
{
    for(S32 i=0;i<8;++i)
    {
        const LLRect box=railBox(i);
        if(x>=box.mLeft-8 && x<=box.mRight+8 && y>=box.mBottom-3 && y<=box.mTop+3)return starId(i);
    }
    return world;
}

void Hud::track(S32 x,S32 y)
{
    if(!mDragged && std::abs(x-mStartX)<7 && std::abs(y-mStartY)<7)return;
    mDragged=true;
    mAim=aim(x,y);
}

// The stars do not hang in a straight line: each stands a little to one side of the last.
S32 Hud::railX(S32 i) const
{
    static constexpr S32 sway[]={0,26,8,34,14,38,6,28};
    return tight()?34:52+sway[i&7];
}

LLRect Hud::railBox(S32 i) const
{
    const S32 x=railX(i),y=mRailTop-i*mRailStep,half=llmin(23,mRailStep/2-1);
    return LLRect(x-26,y+half,showLabels()?mRailWide-6:x+26,y-half);
}

// The crystal and the place stand in the top left corner. The mic, the sound and the settings hang under the
// notices in the top right one, with room at the end of the row for All tools.
void Hud::layoutTop()
{
    const bool compact=tight();
    mBox[Core]=centered(mCx,mCy,compact?52:64,compact?48:58);
    const S32 pitch=compact?40:mLabels?54:44,row=mH-(compact?62:68),end=mW-14-pitch/2;
    mBox[Voice]=centered(end-3*pitch,row,pitch-4,38);
    mBox[Sounds]=centered(end-2*pitch,row,pitch-4,38);
    mBox[Preferences]=centered(end-pitch,row,pitch-4,38);
    S32 edge=mBox[Voice].mLeft-10;
    const S32 left=mCx+(compact?28:42);
    if(!compact && edge-204>=left+150)
    {
        mBox[Pulse]=centered(edge-38,row,76,26);
        mBox[Clock]=centered(edge-140,row,112,26);
        edge-=204;
    }
    // The heading runs across the top when there is room between the two corners.
    const S32 half=llmin(230,mW/2-llmax(left+290,mW-edge+16));
    mTape=half>=110?half:0;
    const S32 right=llmin(left+(compact?190:270),(mTape?mW/2-mTape:edge)-14);
    if(right-left>=64)mBox[Location]=LLRect(left,mH-8,right,mH-(compact?56:70));
}

// The eight tools hang down the left edge as one constellation. The pins stand under them when the window
// is tall enough, and take their place at a click when it is not.
void Hud::layoutRail()
{
    const bool compact=tight();
    mRailTop=mH-(compact?100:136);
    // Where the column would reach the viewer's own stand button, it ends above that button.
    const S32 reach=showLabels()?244:compact?68:204;
    const S32 span=mRailTop-(reach>mW/2-96?80:34);
    mDock=!compact && (span-158)/7>=46;
    mRailStep=llclamp((span-(mDock?158:46))/7,18,mDock?62:56);
    mRailWide=showLabels()?244:compact?68:mDock?204:104;
    if(!mExpanded && !mDragged)return;
    for(S32 i=0;i<8;++i)mBox[starId(i)]=railBox(i);
    const S32 foot=mRailTop-7*mRailStep;
    if(mDock)
        for(S32 i=0;i<8;++i)mBox[Slot+i]=centered(40+44*(i%4),foot-84-44*(i/4),40,40);
    else mBox[SwitchSet]=centered(compact?36:64,foot-mRailStep/2-17,compact?60:84,24);
}

// The star map waits in the bottom right corner. A caught star flies into it.
void Hud::layoutDial()
{
    const bool compact=tight();
    mDialR=compact?32:58;
    mDialX=mW-mDialR-(compact?16:34);
    // In a very narrow window it stands above the viewer's own stand button.
    mDialY=mDialR+(compact?(mW<352?82:20):50);
    const LLRect box=centered(mDialX,mDialY,2*mDialR+8,2*mDialR+8);
    if(panel() && mPanel.mLeft<box.mRight && box.mLeft<mPanel.mRight && mPanel.mBottom<box.mTop && box.mBottom<mPanel.mTop)return;
    mBox[Atlas]=box;
    if(mPage!=world)return;
    const auto comet=mGalaxy->cometBox(mW,mH,mDialX,mDialY,mDialR);
    if(!comet.isEmpty())mBox[CatchStar]=comet;
}

void Hud::layout()
{
    mBox.fill(LLRect());
    const S32 x=mW/2,y=mH/2;
    mCx=tight()?32:46;mCy=mH-(tight()?32:46);
    if(mPage==Atlas)
    {
        if(mGalaxy->getRect()!=getLocalRect())mGalaxy->setShape(getLocalRect());
    }
    else if(mPage==Shift)
    {
        const bool three=mW>=660;
        const S32 width=llmin(300,three?(mW-64)/3:mW-48);
        const S32 height=llmin(324,mH-202);
        const S32 center=y+12;
        for(S32 i=-1;i<=1;++i)
        {
            if(i && !three)continue;
            mBox[Second+i]=centered(x+i*(width+12),center,width,height-(i?28:0));
        }
        for(S32 i=0;i<layerCount;++i)
            mBox[ShiftView+i]=centered(x+(2*i-layerCount+1)*23,mBox[Second].mTop+69,38,32);
        const S32 controls=mBox[Second].mBottom-30;
        mBox[Previous]=centered(x-104,controls,38,38);
        mBox[Next]=centered(x+104,controls,38,38);
        mBox[Choose]=centered(x,controls,154,38);
        mBox[Close]=centered(x,30,110,46);
    }
    else if(mPage==Quick && mChanging!=world)
    {
        const S32 col=llmin(130,(mW-16)/4),row=llmin(80,(mH-132)/4);
        for(S32 i=0;i<Count-Option;++i)
            mBox[Option+i]=centered(x+(2*(i%4)-3)*col/2,y+(3-2*(i/4))*row/2,col-5,row-5);
        mBox[Close]=centered(x,30,110,46);
    }
    else if(mPage==Quick)
    {
        S32 middle=y+10;
        if(compactTools())
        {
            const S32 col=llmin(96,(mW-12)/4),row=llmin(90,(mH-158)/2);
            middle=y-row+2;
            for(S32 i=0;i<8;++i)
                mBox[mFavorites?Slot+i:wheel[i]]=centered(x+(2*(i%4)-3)*col/2,middle+row*(2-i/4),col-2,row-4);
        }
        else
        {
            const S32 rx=llmin(210,(mW-106)/2),ry=llmin(177,(mH-166)/2);
            for(S32 i=0;i<8;++i)
            {
                const F32 angle=i*F_PI*.25f;
                mBox[mFavorites?Slot+i:wheel[i]]=centered(x+ll_round(rx*std::sin(angle)),y+18+ll_round(ry*std::cos(angle)),90,76);
            }
        }
        const S32 heading=compactTools()?mH-25:y+52;
        if(mFavorites)
        {
            mBox[SwitchSet]=centered(x-53,middle,100,34);
            mBox[EditPins]=centered(x+53,middle,100,34);
        }
        else
        {
            for(S32 i=0;i<4;++i)mBox[Search+i]=centered(x-78+52*i,middle,42,40);
            mBox[SwitchSet]=centered(x,heading,158,30);
        }
        mBox[Close]=centered(x,30,110,46);
    }
    else
    {
        const S32 w=llmin(360,mW-36);
        // Spend the unused bottom margin on controls first in short windows.
        const S32 room=llmin(mH-76,llmax(234,mH-128));
        const S32 h=llmin(room,mPage==Inventory?414:mPage==Preferences?290:348);
        // A sheet opens beside the tools when the window has room for both, and alone in the middle when it has not.
        const bool roomy=mPage==world || (mW>=700 && mH>=520);
        if(roomy){layoutTop();layoutRail();}
        const bool beside=roomy && mPage!=Preferences;
        const S32 at=!roomy?x:beside?(mExpanded?mRailWide:64)+34+w/2:mW-w/2-24;
        // Beside the tools it hangs from the top, level with the first of them.
        mPanel=centered(at,roomy?llmax(24+h/2,mH-(beside?116:128)-h/2):llmin(y+4,mH-69-h/2),w,h);
        if(roomy)layoutDial();
        if(panel())
        {
            // Reflow to the page containing the old first row when height changes.
            mIndex=entries()>mIndex?(mIndex/step())*step():0;
            const S32 t=mPanel.mTop,b=mPanel.mBottom,l=mPanel.mLeft,r=mPanel.mRight;
            mBox[Close]=centered(r-35,t-(h<232?29:38),36,36);
            const bool paging=entries()>step();
            mBox[Full]=centered(at,b+36,paging?llmin(177,w-140):w-44,36);
            if(paging || mPage==Inventory)
            {
                const S32 row=mPage==Inventory?llmax(b+154,(b+t)/2+28):b+36;
                mBox[Previous]=centered(l+39,row,36,36);
                mBox[Next]=centered(r-39,row,36,36);
            }
            if(mPage==Inventory)
            {
                mBox[Model]=LLRect(l+60,t-76,r-60,b+143);
                const S32 col=(w-42)/3;
                for(S32 i=0;i<3;++i)mBox[First+i]=centered(at+(i-1)*col,b+119,col-5,32);
                mBox[Choose]=centered(at,b+77,w-44,34);
            }
            else if(mPage==Portals)
            {
                if(!mPlaces.empty())mBox[Choose]=centered(at,b+83,w-44,38);
                else mBox[Map]=centered(at,b+94,w-44,38);
            }
            else
            {
                const S32 n=mPage==Preferences?3:llmin(rows(),entries()-mIndex);
                const S32 stride=llclamp(2*(h-151)/5,26,48);
                for(S32 i=0;i<n;++i)mBox[First+i]=centered(at,t-94-stride*i,w-40,llmin(stride-2,42));
            }
        }
    }
    // A row can represent a tool, setting or item depending on the open panel.
    // Keep the accessible action current without retaining a resident's name.
    for(S32 i=0;i<4;++i)if(!mBox[First+i].isEmpty())
    {
        const char* action=mPage==Shift?names[layerAt(i-1)]:
            mPage==Preferences?options[i]:mPage==Inventory?labels[i]:
            mPage==Chat?"Open chat":mPage==People?"Message friend":"Wear outfit";
        if(mRowHints[i]!=action)
        {
            mRowHints[i]=action;
            mKeysHit[First+i]->setToolTip(std::string(action));
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mBox[i].isEmpty();
        if(visible && mKeysHit[i]->getRect()!=mBox[i])mKeysHit[i]->setShape(mBox[i]);
        if(mKeysHit[i]->getVisible()!=visible)mKeysHit[i]->setVisible(visible);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered)
{
    if(mAccount!=gAgentID){sleep();mAccount=gAgentID;}
    if(mNow==0.)
    {
        mPins=pinsFrom(gSavedSettings.getString("AeloRiftFavorites"));
        pinTips();
    }
    const auto now=F64(LLFrameTimer::getElapsedSeconds());
    const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    const bool focused=gFocusMgr.getAppHasFocus();
    mMotion=focused && gSavedSettings.getBOOL("AeloRiftMotion") && AeloAppearance::tokens.premiumMotion &&
            !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    mLabels=gSavedSettings.getBOOL("AeloRiftLabels");
    if(mMotion)mTime+=dt;
    const bool spread=mExpanded || mDragged;
    mSpread=mMotion?llclamp(mSpread+dt*(spread?2.35f:-3.6f),0.f,1.f):(spread?1.f:0.f);
    mSwap=mMotion?llmin(1.f,mSwap+dt*2.9f):1.f;
    if(mVoice && (!focused || LLModalDialog::activeCount() || gFocusMgr.getMouseCapture()!=mKeysHit[Voice]))stopVoice();
    if(!focused || LLModalDialog::activeCount() || getRect().getWidth()!=mW || getRect().getHeight()!=mH)
    {
        releaseGrip();
        mHolding=false;
        mW=getRect().getWidth();mH=getRect().getHeight();
    }
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(forward.mV[0],forward.mV[1])/DEG,
        mMotion?1.f-std::exp(-dt*14.f):1.f);
    mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    if(!canLocate() || !canBrowse())mPlaces.clear();
    if(!canBrowse())mOutfits.clear();
    if(!showNames()){mFriends.clear();mChats.clear();}
    if(mIndex>=entries())mIndex=0;
    if(mNow>=mConfirmUntil)mConfirm.setNull();
    mGalaxy->tick(mouse,covered,mMotion,dt);
    if(mPlace.step(now,dt) && mPage==world)welcome();
    if(mGrab==Core && !mDragged && focused && mNow-mPressedAt>=holdTime)
    {
        track(mouse.mX,mouse.mY);
        if(!mDragged){releaseGrip();activate(Atlas);}
    }
    layout();
    const S32 over=mGrab==Core?mAim:(focused && !covered?hit(mouse.mX,mouse.mY):world);
    if(mHover!=over && over!=world && mNow>mHoverSound)
    {
        playSignature("focus");mHoverSound=mNow+.14;
    }
    mHover=over;
    const F32 blend=mMotion?1.f-std::exp(-dt*18.f):1.f;
    if(mGrab==world || mPage!=Shift || !mMotion)mSlide*=1.f-blend;
    for(S32 i=0;i<Count;++i)
    {
        const bool hot=i==mHover || i==mGrab || (mKeysHit[i]->getVisible() && mKeysHit[i]->hasFocus());
        mHeat[i]+=((hot?1.f:0.f)-mHeat[i])*blend;
    }
}
// Night leans in from the top and from the left edge, so the words read over snow as well as over a dark
// street. The fracture the theme is named for runs down that edge from its crystal.
void Hud::paintEdge()
{
    if(mBox[Core].isEmpty())return;
    const F32 flow=TraceCity::ease(mSpread);
    const F32 deep=AeloAppearance::tokens.reduceTransparency?1.f:.94f;
    const F32 crown=tight()?96.f:146.f;
    mCrown.batch([&](auto quad){quad(0,mW*.5f,mH-crown*.5f,F32(mW),crown,LLColor4::white%deep);});
    if(flow<=.01f)return;
    // It reaches as far down as the tools do, and thins away under them.
    const F32 wide=mRailWide+150.f,foot=llmax(0.f,mRailTop-7.f*mRailStep-(mDock?260.f:170.f));
    mVeil.batch([&](auto quad){quad(0,wide*.5f-(1.f-flow)*40.f,(mH+foot)*.5f,wide,mH-foot,LLColor4::white%(deep*flow));});
    const F32 tall=llclamp(7.f*mRailStep+190.f,250.f,700.f),top=mCy-(tight()?18.f:28.f);
    const S32 cell=S32(std::fmod(mTime,3.2f)*20.f)%64;
    mFracture.batch([&](auto quad){quad(cell,tall*.125f-(1.f-flow)*50.f,top-tall*.5f,tall*.25f,tall,LLColor4::white%flow);});
}

// The top of the screen: the crystal, the place, the heading, the hour and the three small lenses.
void Hud::paintTop()
{
    if(mBox[Core].isEmpty())return;
    const bool compact=tight();
    const auto night=rgb(0x0A081E),ice=rgb(0x94E9FF),iris=rgb(0xC9BDFF),dawn=rgb(0xFFBEA4);
    const F32 cx=F32(mCx),cy=F32(mCy),hot=mHeat[Core],flow=TraceCity::ease(mSpread);
    if(mNow>=mNextStatus)
    {
        mNextStatus=mNow+1.;
        LLSD substitutions;
        substitutions["datetime"]=S32(time_corrected());
        mClock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mClock,substitutions);
        const F32 rate=F32(LLTrace::get_frame_recording().getPeriodMeanPerSec(LLStatViewer::FPS));
        mRate=std::isfinite(rate) && rate>0.f?std::to_string(ll_round(rate))+" FPS":"Flow";
        mWhere.clear();
        if(canLocate() && gAgent.getRegion())
        {
            mWhere=LLViewerParcelMgr::getInstance()->getAgentParcelName();
            const auto& at=gAgent.getPositionAgent();
            if(!mWhere.empty())mWhere+=" \xC2\xB7 ";
            mWhere+=std::to_string(ll_round(at.mV[0]))+", "+std::to_string(ll_round(at.mV[1]))+", "+std::to_string(ll_round(at.mV[2]));
        }
    }
    // The crystal the whole theme hangs from. It swells a little when its stars are out.
    haze(cx,cy,compact?44.f:60.f,compact?40.f:54.f,night%.82f);
    haze(cx,cy,compact?30.f:42.f,compact?30.f:42.f,rgb(0x5B3FCB)%(.3f+.3f*hot));
    mHorizon.at(S32(std::fmod(mTime,3.2f)*20.f)%64,cx,cy,(compact?96.f:132.f)*(.9f+.1f*flow+.07f*hot),LLColor4::white);
    if(mGrab==Core && !mDragged)
    {
        const F32 progress=llclamp(F32((mNow-mPressedAt)/holdTime),0.f,1.f),ring=compact?27.f:34.f;
        orbitLine(cx,cy,ring,ring,0,F_PI_BY_TWO,-F_TWO_PI*progress,dawn);
    }
    if(!mBox[Location].isEmpty())
    {
        const auto& r=mBox[Location];
        const S32 l=r.mLeft+2,w=r.getWidth()-4;
        const F32 heat=mHeat[Location];
        const bool known=canLocate() && gAgent.getRegion();
        label(known?gAgent.getRegion()->getName():std::string("Location hidden"),l,mH-(compact?21:26),w,ink,compact?1.12f:1.36f);
        const S32 line=mH-(compact?35:43);
        Chart::rule(F32(l)+2.f,F32(line),w*(.72f+.28f*heat),AurexaProfileDraw::mix(iris,ice,heat)%.85f,mTime);
        Chart::starCut(F32(l)+2.f,F32(line),4.5f+2.f*heat,heat,mTime,ice);
        // Under the rule: where on the land you stand, and which way you face when the heading has no room.
        std::string detail=mWhere;
        if(!mTape)
        {
            static constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
            const S32 bearing=(ll_round(mHeading)%360+360)%360;
            const std::string facing=std::to_string(bearing)+"\xC2\xB0 "+winds[((bearing+22)/45)%8];
            detail=detail.empty()?facing:facing+" \xC2\xB7 "+detail;
        }
        label(detail,l+10,line-(compact?12:15),w-10,AurexaProfileDraw::mix(soft,ink,heat),.9f);
    }
    for(S32 id:{Clock,Pulse})
    {
        const auto& r=mBox[id];
        if(r.isEmpty())continue;
        const S32 y=r.getCenterY();
        Chart::chip(centered(r.getCenterX(),y,r.getWidth()-4,24),mHeat[id],id==Clock?ice:iris);
        const S32 size=gFocusMgr.getMouseCapture()==mKeysHit[id]?13:15;
        AeloIconDraw::draw(id==Clock?Symbol::Clock:Symbol::Flow,centered(r.mLeft+15,y,size,size),
                           mHeat[id]>.5f?ink:id==Clock?ice:iris,false,mMotion);
        textAt(id==Clock?mClock:mRate,r.getCenterX()+9,y,r.getWidth()-32,ink,.91f,true,true);
    }
    const bool worded=mLabels && !compact;
    for(S32 id:{Voice,Sounds,Preferences})
    {
        const S32 x=mBox[id].getCenterX(),y=mBox[id].getCenterY()+(worded?5:0);
        const bool down=gFocusMgr.getMouseCapture()==mKeysHit[id];
        const bool live=id==Voice && voiceOn();
        const F32 on=llmax(mHeat[id],id==Preferences && mPage==Preferences?1.f:0.f);
        Chart::lens(F32(x),F32(y),(compact?14.f:15.f)-(down?1.f:0.f),on,live?Chart::mint:id==Sounds?ice:iris,mTime+id);
        glyph(id,x,y,(compact?15:17)-(down?2:0),live?rgb(0x83FFD4):down?iris:ink);
        if(worded)caption(id==Voice?"Mic":id==Sounds?"Sound":"Settings",x,y-25,mBox[id].getWidth()+4,.8f);
    }
    paintTape();
}

// The heading runs along the top like the scale of an instrument. The winged crystal marks where you face.
void Hud::paintTape()
{
    if(!mTape)return;
    static constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
    const auto ice=rgb(0x94E9FF),iris=rgb(0xC9BDFF),night=rgb(0x0A081E);
    const F32 x=mW*.5f,reach=F32(mTape),perDegree=reach/56.f;
    const S32 line=mH-60;
    haze(x,mH-72.f,reach+120.f,46.f,night%.32f);
    Chart::ray(x,F32(line),reach,iris%.9f,mTime);
    const S32 first=S32(std::floor((mHeading-56.f)/5.f))*5;
    for(S32 mark=first;mark<=mHeading+56.f;mark+=5)
    {
        const F32 off=(mark-mHeading)*perDegree;
        const F32 fade=1.f-std::abs(off)/reach;
        if(fade<=0.f)continue;
        const F32 light=fade*(2.f-fade);
        const S32 px=ll_round(x+off);
        const bool wind=mark%45==0,third=mark%15==0;
        gl_rect_2d(px,line+(wind?11:third?7:4),px+(wind?2:1),line,(wind?ink:iris)%(light*(wind?1.f:.85f)));
        if(wind)
        {
            const S32 name=((mark%360)+360)%360/45;
            textAt(winds[name],px+1,line-14,30,rgb(0x050414)%light,name%2?.88f:1.06f,true,true);
            textAt(winds[name],px,line-13,30,(name%2?soft:name?ink:ice)%light,name%2?.88f:1.06f,true,true);
        }
    }
    // Its tip rests on the scale at the heading, and its wings lie along it.
    mNexus.batch([&](auto quad){quad(S32(std::fmod(mTime,3.2f)*20.f)%64,x,mH-27.f,248.f,62.f,LLColor4::white);});
    const S32 bearing=(ll_round(mHeading)%360+360)%360;
    caption(std::to_string(bearing)+"\xC2\xB0",ll_round(x),line-32,54,.94f);
}

// The tools are one constellation down the left edge. Each is a facet of glass with its sign in it and its
// name beside it. A thread of light joins them, and the one that is open wears a ring.
void Hud::paintRail()
{
    if(mBox[Core].isEmpty())return;
    const auto ice=rgb(0x94E9FF),iris=rgb(0xC9BDFF),dawn=rgb(0xFFBEA4),night=rgb(0x0A081E);
    const F32 flow=TraceCity::ease(mSpread),swap=TraceCity::ease(mSwap);
    const bool worded=showLabels(),pinned=bank();
    const auto tone=pinned?dawn:ice;
    if(flow>.02f)
    {
        std::array<F32,8> px{},py{},size{};
        for(S32 i=0;i<8;++i)
        {
            const F32 appear=TraceCity::ease((mSpread-.024f*i)/.832f);
            size[i]=appear*(.48f+.52f*swap);
            px[i]=mCx+(railX(i)-mCx)*size[i]+(1.f-swap)*(pinned?16.f:-16.f);
            py[i]=mCy+(mRailTop-i*mRailStep-mCy)*size[i];
        }
        const F32 base=llclamp(mRailStep*1.12f,30.f,60.f);
        // The thread first, so the facets sit on it.
        for(S32 i=0;i<7;++i)
            if(size[i]>.3f && size[i+1]>.3f)
                starThread(ll_round(px[i]),ll_round(py[i]),ll_round(px[i+1]),ll_round(py[i+1]),
                           mTime*.42f-i*.21f,llmax(mHeat[starId(i)],mHeat[starId(i+1)]));
        if(mGrab==Core && mDragged && mAim!=world)
            for(S32 i=0;i<8;++i)
                if(starId(i)==mAim)starThread(mCx,mCy,ll_round(px[i]),ll_round(py[i]),mTime*1.4f,1.f);
        for(S32 i=0;i<8;++i)
        {
            if(size[i]<.05f)continue;
            const S32 id=starId(i);
            const F32 on=llmax(mHeat[id],id==mPage?1.f:0.f);
            haze(px[i],py[i],base*.58f*size[i],base*.58f*size[i],night%.9f);
            if(on>.03f)haze(px[i],py[i],base*.82f,base*.82f,(pinned?rgb(0x904875):rgb(0x6443C4))%(.6f*on));
        }
        mKeys.batch([&](auto quad){
            const S32 beat=S32(std::fmod(mTime,4.f)*8.f);
            for(S32 i=0;i<8;++i)
            {
                if(size[i]<.05f)continue;
                const S32 id=starId(i);
                const F32 on=llmax(mHeat[id],id==mPage?1.f:0.f);
                const F32 tall=base*size[i]*(1.f+.14f*on);
                quad((i%3)*16+(beat+5*i)%16,px[i],py[i],2.f*tall,tall,LLColor4::white);
            }
        });
        for(S32 i=0;i<8;++i)
        {
            if(size[i]<.05f)continue;
            const S32 id=starId(i);
            const bool open=id==mPage,pressed=gFocusMgr.getMouseCapture()==mKeysHit[id];
            const F32 heat=mHeat[id],on=llmax(heat,open?1.f:0.f);
            const S32 x=ll_round(px[i]),y=ll_round(py[i]);
            const auto c=AurexaProfileDraw::mix(i%2?iris:tone,ink,heat);
            if(on>.03f)
            {
                // The tool you point at, or have open, wears a ring with a star running round it.
                const F32 ring=base*.47f,start=i*1.91f+mTime*(i%2?-.9f:1.f);
                orbitLine(px[i],py[i],ring,ring,0,start,open?F_TWO_PI:2.4f+2.2f*on,c%on);
                CrystalCut head(mTime);
                head.flare(px[i]+ring*std::cos(start),py[i]+ring*std::sin(start),3.f+4.f*on);
            }
            const S32 mark=ll_round((base*.34f+2.f*on-(pressed?2.f:0.f))*size[i]);
            if(mark>=8)
            {
                if(pinned)AeloIconDraw::draw(tools[mPins[i]].icon,centered(x,y,mark,mark),ink,false,mMotion);
                else glyph(id,x,y,mark);
            }
            if(worded && size[i]>.9f)
            {
                std::string name=pinned?tools[mPins[i]].label:id==Quick?"Tools":names[id];
                for(auto& letter:name)letter=char(std::toupper(static_cast<unsigned char>(letter)));
                // A dotted leader runs from the star to its name.
                for(S32 dot=x+ll_round(base*.42f);dot<railLabel-7;dot+=5)gl_rect_2d(dot,y+1,dot+2,y,c%(.32f+.6f*on));
                label(name,railLabel,y,mRailWide-railLabel-6,open?ice:AurexaProfileDraw::mix(soft,ink,.45f+.55f*heat),.88f);
            }
        }
        if(mDock && flow>.9f)
        {
            // The pins stand under the tools: eight small lenses, and the name of the one you point at.
            const S32 head=mRailTop-7*mRailStep-50;
            S32 pointed=world;
            for(S32 i=0;i<8;++i)if(mHeat[Slot+i]>.5f)pointed=i;
            label("PINS",24,head,62,Chart::lilac,.86f);
            if(pointed==world)Chart::rule(66.f,F32(head),124.f,iris%.6f,mTime);
            else label(tools[mPins[pointed]].label,70,head,124,ink,.94f);
            for(S32 i=0;i<8;++i)
            {
                const auto& r=mBox[Slot+i];
                if(r.isEmpty())continue;
                const F32 heat=mHeat[Slot+i];
                const bool down=gFocusMgr.getMouseCapture()==mKeysHit[Slot+i];
                const S32 x=r.getCenterX(),y=r.getCenterY();
                haze(F32(x),F32(y),24.f,24.f,night%.8f);
                Chart::lens(F32(x),F32(y),(down?13.5f:14.5f)+1.5f*heat,heat,i%2?iris:dawn,mTime+1.3f*i);
                const S32 mark=16+ll_round(2.f*heat)-(down?2:0);
                AeloIconDraw::draw(tools[mPins[i]].icon,centered(x,y,mark,mark),heat>.3f?ink:rgb(0xE4DDF8),false,mMotion);
            }
        }
        if(!mBox[SwitchSet].isEmpty() && flow>.87f)
        {
            const auto& r=mBox[SwitchSet];
            const F32 heat=mHeat[SwitchSet];
            haze(F32(r.getCenterX()),F32(r.getCenterY()),r.getWidth()*.7f,18.f,night%.8f);
            Chart::chip(r,heat,tone);
            textAt(pinned?"‹  Tools":"Pins  ›",r.getCenterX(),r.getCenterY(),r.getWidth()-8,heat>.25f?ink:tone,.95f,true,true);
        }
    }
    // A launch sends a wave out of the crystal. A new set of stars winds out of it.
    const F32 pulse=llmin(mSpread,mSwap);
    if(pulse>0.f && pulse<1.f)
    {
        const F32 d=28.f+170.f*pulse;
        orbitLine(F32(mCx),F32(mCy),d,d,0,0,F_TWO_PI,tone%(1.f-pulse));
    }
    if(mUnread>0)
    {
        S32 x=mCx+24,y=mCy+16;
        if(flow>.94f && !pinned && !mBox[Chat].isEmpty())
            for(S32 i=0;i<8;++i)
                if(stars[i]==Chat){x=railX(i)+18;y=mRailTop-i*mRailStep+14;}
        const S32 w=mUnread>9?28:19;
        // New messages are a warm star against the cold ones.
        haze(F32(x),F32(y),w*.95f,16.f,dawn%.45f);
        AurexaProfileDraw::ellipse(centered(x,y,w+3,21),rgb(0xFFEDE2));
        AurexaProfileDraw::ellipse(centered(x,y,w,18),dawn);
        {
            CrystalCut spark(mTime);
            spark.flare(x+w*.5f-1.f,y+8.f,4.f+1.5f*std::sin(mTime*2.6f));
        }
        textAt(mUnread>99?"99+":std::to_string(mUnread),x,y,w,midnight,.84f,true,true);
    }
}

// The star map's own instrument: a planisphere whose sky turns under its glass. It is the door to Starfall.
void Hud::paintDial()
{
    if(mBox[Atlas].isEmpty())return;
    const auto ice=rgb(0x94E9FF),dawn=rgb(0xFFBEA4),night=rgb(0x0A081E);
    const F32 x=F32(mDialX),y=F32(mDialY),heat=mHeat[Atlas];
    const bool down=gFocusMgr.getMouseCapture()==mKeysHit[Atlas];
    const F32 r=mDialR*(1.f+.05f*heat-(down?.03f:0.f)),size=2.f*r/.8f;
    haze(x,y,r*1.55f,r*1.55f,night%.72f);
    {
        const AurexaProfileDraw::Placed spin(x,y,-mTime*(2.2f+5.f*heat),1.f,1.f,x,y);
        mDial.batch([&](auto quad){quad(0,x,y,size,size,LLColor4::white);});
    }
    mDial.batch([&](auto quad){quad(1,x,y,size,size,LLColor4::white);});
    // Two arcs of light travel the rim, as they do round the crystal.
    const F32 turn=-mTime*.52f,orbit=r+5.f;
    orbitLine(x,y,orbit,orbit,0,turn,1.5f+1.2f*heat,ice%(.7f+.3f*heat));
    orbitLine(x,y,orbit,orbit,0,turn+F_PI,1.f,dawn%.8f);
    {
        CrystalCut head(mTime);
        head.flare(x+orbit*std::cos(turn),y+orbit*std::sin(turn),5.f+4.f*heat);
        head.flare(x-orbit*std::cos(turn),y-orbit*std::sin(turn),4.f);
    }
    if(tight())return;
    const S32 base=mDialY-mDialR-26;
    haze(x,F32(base),74.f,15.f,night%.8f);
    textAt("S T A R F A L L",mDialX+1,base-1,150,rgb(0x050414),.9f,true,true);
    textAt("S T A R F A L L",mDialX,base,150,heat>.2f?ink:dawn,.9f,true,true);
}

void Hud::paintWorld()
{
    paintEdge();
    paintTop();
    // The sign for a new place hangs under the heading, clear of the tools.
    const S32 y=mH-(mTape?172:mW<960?182:136);
    const auto spot=PlaceSigns::spot(mW/2,(mExpanded?mRailWide:0)+12,mW-12,720);
    if(mH>=360)PlaceSigns::rift(mPlace,spot.x,y,spot.wide,mMotion,mTime);
    paintRail();
    paintDial();
    mGalaxy->paintComet(mBox[CatchStar],mW,mH,mHeat[CatchStar]);
}

void Hud::button(S32 id,const std::string& words,bool primary)
{
    const auto& r=mBox[id];
    if(r.isEmpty())return;
    const bool down=gFocusMgr.getMouseCapture()==mKeysHit[id];
    Chart::pill(r,primary,mHeat[id],down,mTime);
    const S32 y=r.getCenterY()-(down?1:0);
    if(words.empty())glyph(id,r.getCenterX(),y,18);
    else textAt(words,r.getCenterX(),y,r.getWidth()-10,primary?midnight:ink,1.f,true,true);
}

void Hud::preview(const LLRect& r)
{
    if(r.getHeight()<24 || r.getWidth()<36)return;
    const F32 a=mTurn+(mMotion && mGrab!=Model?.48f*std::sin(mTime*.87f):0.f);
    const S32 cell=(ll_round(std::fmod(a,F_TWO_PI)*40.f/F_TWO_PI)%40+40)%40;
    const F32 span=llmin(F32(r.getWidth()),2.f*r.getHeight());
    const S32 x=r.getCenterX(),y=r.getCenterY();
    for(S32 layer=0;layer<7;++layer)
        AurexaProfileDraw::ellipse(centered(x,y-ll_round(span*.19f),ll_round(span*(.86f-layer*.085f)),18-layer*2),
                                   rgb(0x7857D1)%.075f);
    mJewels.batch([&](auto quad){quad(mItem*40+cell,F32(x),F32(y),span,span*.5f,LLColor4::white);});
}

void Hud::destination(const LLRect& r,S32 slot)
{
    if(r.getHeight()<10)return;
    if(canBrowse() && canLocate() && slot>=0 && slot<S32(mPlaces.size()))
    {
        const auto* item=gInventory.getItem(mPlaces[slot].id);
        if(item && item->getThumbnailUUID().notNull())
        {
            auto* photo=LLViewerTextureManager::getFetchedTexture(item->getThumbnailUUID(),FTT_DEFAULT,true,LLGLTexture::BOOST_UI);
            if(photo)
            {
                photo->addTextureStats(F32(r.getWidth()*r.getHeight()));
                if(photo->hasGLTexture() && photo->getFullWidth()>0 && photo->getFullHeight()>0)
                {
                    const auto clip=AurexaProfileDraw::clippedCover(LLRectf(0.f,1.f,1.f,0.f),
                        photo->getFullWidth(),photo->getFullHeight(),r.getWidth(),r.getHeight());
                    AurexaProfileDraw::rounded(r,4.f,LLColor4::white,LLColor4::white,photo,clip);
                    return;
                }
            }
        }
    }
    // A map projection, rather than a photo of an unrelated region.
    const S32 radius=llmin(r.getWidth(),r.getHeight())/2-5;
    AeloNativePremium::Isoline::globe(F32(r.getCenterX()),F32(r.getCenterY()),F32(radius),glow,mTime,.85f);
    if(radius>10)glyph(Location,r.getCenterX(),r.getCenterY(),24);
}

void Hud::paintPanel()
{
    const auto& r=mPanel;
    const S32 l=r.mLeft,t=r.mTop,b=r.mBottom,x=r.getCenterX(),w=r.getWidth();
    const F32 slide=mMotion?1.f-TraceCity::ease((mTime-mOpen)/.29f):0.f;
    // The sheet unrolls from the star that opened it.
    F32 fromX=F32(x),fromY=F32(r.getCenterY());
    S32 node=world;
    for(S32 i=0;i<8;++i)if(stars[i]==mPage && !mBox[mPage].isEmpty() && !bank())node=i;
    if(node!=world){fromX=F32(railX(node));fromY=F32(mRailTop-node*mRailStep);}
    else if(mPage==Preferences && !mBox[Preferences].isEmpty())
    {
        fromX=F32(mBox[Preferences].getCenterX());fromY=F32(mBox[Preferences].getCenterY());
    }
    const F32 homeY=r.getCenterY()+(fromY-r.getCenterY())*slide;
    const F32 homeX=x+(fromX-x)*slide;
    if(node!=world && slide<.5f)
    {
        // A thread of light runs from that star to the edge of its sheet.
        const S32 y=llclamp(ll_round(fromY),b+26,t-26),from=showLabels()?mRailWide-2:ll_round(fromX)+28;
        if(l-2>from)starThread(from,ll_round(fromY),l-2,y,mTime*.5f,1.f);
        Finish::diamond(l-2,y,4,Chart::ice);
    }
    AurexaProfileDraw::Placed appear(homeX,homeY,0.f,1.f-.65f*slide,1.f-.65f*slide,F32(x),F32(r.getCenterY()));
    Chart::paper(mChart,r,mTime,glow,.35f);
    // The winged crystal rests on the head of the sheet for as long as it is open.
    const F32 crest=llmin(F32(w)-44.f,300.f);
    if(mH-t>=30)
        mNexus.batch([&](auto quad){quad(S32(std::fmod(mTime,3.2f)*20.f)%64,F32(x),t+2.f,crest,crest*.25f,LLColor4::white);});
    textAt(mPage==Preferences?"R I F T":sections[mPage],l+25,t-28,w/2-52,soft,.86f,true);
    textAt(mPage==Preferences?"Settings":names[mPage],l+24,t-51,w-91,ink,1.55f,true);
    button(Close,"");
    // The rule under the title is a thread between two stars.
    starThread(l+20,t-69,r.mRight-20,t-69,mTime*.21f,.25f);
    Finish::diamond(l+20,t-69,3,glow);
    Finish::diamond(r.mRight-20,t-69,3,Chart::ice);
    if(entries()>step())
    {
        const S32 count=(entries()+step()-1)/step(),at=mIndex/step();
        if(count<=10)Chart::pages(r.mRight-66,t-44,count,at,mTime);
        else textAt(std::to_string(at+1)+" / "+std::to_string(count),r.mRight-94,t-44,64,soft,.9f,true,true);
    }
    if(mPage==Inventory)
    {
        Chart::well(Chart::inner(mBox[Model],-1),mTime);
        preview(mBox[Model]);
        for(S32 i=0;i<3;++i)button(First+i,labels[i],i==mItem);
        button(Choose,std::string("Browse ")+labels[mItem]);
    }
    else if(mPage==Portals)
    {
        const bool available=mIndex<S32(mPlaces.size()) && canLocate() && canBrowse();
        const LLRect view(l+22,t-76,r.mRight-22,b+145);
        Chart::well(view,mTime);
        destination(Chart::inner(view,3),mIndex);
        textAt(available?mPlaces[mIndex].name:"No saved landmarks",x,b+125,w-44,ink,1.06f,true,true);
        if(available)button(Choose,mConfirm.notNull()?"Confirm teleport":"Travel",true);
        else button(Map,"World map",true);
    }
    else if(mPage==Preferences)
    {
        for(S32 i=0;i<3;++i)
        {
            const auto& box=mBox[First+i];
            const bool on=gSavedSettings.getBOOL(prefs[i]);
            Chart::row(box,mHeat[First+i],false,mTime);
            textAt(options[i],box.mLeft+24,box.getCenterY(),w-137,ink,1.f,true);
            Chart::toggle(box.mRight-33,box.getCenterY(),on,mHeat[First+i],mTime);
        }
    }
    else
    {
        if(entries()==0)textAt(mPage==People?"No friends online":"No saved outfits",x,r.getCenterY(),w-48,soft,1.f,false,true);
        for(S32 i=0;i<rows() && mIndex+i<entries();++i)
        {
            const auto& row=mBox[First+i];
            const S32 index=mIndex+i;
            const bool chat=mPage==Chat;
            const auto* entry=chat?(index?&mChats[index-1]:nullptr):
                mPage==Outfits?&mOutfits[index]:&mFriends[index];
            const F32 heat=mHeat[First+i];
            Chart::row(row,heat,gFocusMgr.getMouseCapture()==mKeysHit[First+i],mTime);
            const S32 cy=row.getCenterY();
            // The list is one constellation: each row is a star and a thread joins it to the next.
            // The stars step from side to side, so the thread between them reads as a constellation and not a rule.
            const S32 sx=l+41+(i%2?5:-4);
            if(i+1<rows() && index+1<entries())
                starThread(sx,cy-9,l+41+(i%2?-4:5),mBox[First+i+1].getCenterY()+9,mTime*.4f+i*.3f,.3f+.7f*heat);
            Chart::star(sx,cy,heat,mTime,i%2?Chart::ice:glow);
            const bool hidden=chat?(index && !showNames()):mPage==People?!showNames():!canBrowse();
            textAt(hidden?"Unavailable":entry?entry->name:"Nearby chat",l+68,cy,w-129,ink,1.f,true);
            glyph(Next,r.mRight-39+ll_round(3.f*heat),cy,15,heat>.3f?ink:soft);
        }
    }
    button(Previous,"");button(Next,"");
    const std::string label=mPage==Preferences?"Viewer settings":mPage==Portals?"All places":std::string("Open ")+names[mPage];
    button(Full,label);
}

void Hud::paintShift()
{
    const S32 x=mW/2;
    const S32 roof=mBox[Second].mTop;
    // The five nodes are also direct targets, even in the single-card layout.
    for(S32 i=0;i<layerCount;++i)
    {
        const auto& zone=mBox[ShiftView+i];
        const S32 at=zone.getCenterX(),y=zone.getCenterY();
        const F32 hot=mHeat[ShiftView+i];
        const bool selected=i==mSelected;
        if(i)starThread(at-31,y,at-15,y,mTime*.5f+i*.25f,hot);
        const LLRect cut=centered(at,y,30,30);
        Chart::pill(cut,selected,hot,gFocusMgr.getMouseCapture()==mKeysHit[ShiftView+i],mTime);
        glyph(layers[i],at,y,16,selected?midnight:ink);
    }
    caption("Reality Shift",x,roof+34,260,1.50f);
    Finish::diamond(x,roof+11,4,ink);
    for(S32 offset:{-1,1,0})
    {
        const auto& r=mBox[Second+offset];
        if(r.isEmpty())continue;
        const S32 tool=layerAt(offset);
        const S32 l=r.mLeft,t=r.mTop,b=r.mBottom,w=r.getWidth(),cx=r.getCenterX(),cy=r.getCenterY();
        const F32 rise=mHeat[Second+offset]*(mMotion?6.f:0.f);
        const F32 open=mMotion?TraceCity::ease((mTime-mOpen)/.3f):1.f;
        AurexaProfileDraw::Placed tilt(cx+24.f*mSlide-offset*40.f*(1.f-open),cy+rise-16.f*(1.f-open),
            offset*2.3f,1.f,1.f,F32(cx),F32(cy));
        Chart::paper(mChart,r,mTime+1.7f*offset,offset?rgb(0x8E82BC):glow,offset?0.f:.7f);
        glyph(tool,l+27,t-31,19);
        textAt(names[tool],l+48,t-31,w-69,ink,1.15f,true);
        const LLRect well(l+16,t-56,r.mRight-16,b+46);
        Chart::well(well,mTime+offset);
        std::string detail;
        if(tool==Inventory)
        {
            preview(well);
            detail=canBrowse()?std::to_string(gInventory.getItemCount())+" items":"Inventory";
        }
        else if(tool==Portals)
        {
            destination(well,0);
            detail=mPlaces.empty() || !canLocate() || !canBrowse()?"Places":mPlaces.front().name;
        }
        else if(tool==Outfits)
        {
            // The first saved look is the current outfit, then favourites.
            // Only request a single picture, even when the wardrobe is large.
            auto* folder=canBrowse() && !mOutfits.empty()?
                AeloSidekickCollection::Detail::savedFolder(mOutfits.front().id):nullptr;
            detail=folder?mOutfits.front().name:"Saved outfits";
            const S32 d=llmin(well.getHeight(),well.getWidth())-16;
            if(d>=28)
            {
                const S32 y=well.getCenterY();
                AurexaProfileDraw::ellipse(centered(cx,y,d+6,d+6),glow%.52f);
                AurexaProfileDraw::ellipse(centered(cx,y,d+4,d+4),page.raised);
                if(!folder || !AeloSidekickCollection::Detail::showPhoto(
                    AeloSidekickCollection::Detail::lookImage(folder),centered(cx,y,d,d)))
                    glyph(Outfits,cx,y,llmin(54,d/2));
                for(S32 i=0;i<3;++i)
                {
                    const F32 arc=mTime*.58f+F_TWO_PI*i/3.f;
                    Finish::diamond(cx+ll_round((d+4)*.5f*std::cos(arc)),
                                    y+ll_round((d+4)*.5f*std::sin(arc)),i?2:4,ink);
                }
            }
        }
        else if(tool==People)
        {
            const bool visible=showNames();
            detail=!visible?"Names hidden":mFriends.empty()?"No friends online":"Friends online";
            const S32 count=visible?llclamp(well.getHeight()/40,0,llmin(3,S32(mFriends.size()))):0;
            const S32 y=well.getCenterY();
            if(!count && well.getHeight()>=30)glyph(People,cx,y,llmin(46,well.getHeight()-8),soft);
            for(S32 i=0;i<count;++i)
            {
                const S32 at=well.mLeft+18+10*(i%2),row=y+(count-1-2*i)*20;
                if(i)starThread(well.mLeft+18+10*((i-1)%2),row+40,at,row,mTime*.48f+i*.3f,.9f);
                Chart::star(at,row,.35f,mTime+i,Chart::mint);
                textAt(mFriends[i].name,at+16,row,well.mRight-at-26,ink,1.f,true);
            }
        }
        else
        {
            detail=mUnread>0?std::to_string(mUnread)+" unread":"Conversations";
            const S32 count=llmin(2,llmax(0,well.getHeight()/42));
            for(S32 i=0;i<count;++i)
            {
                const S32 y=cy+5+(count-1-2*i)*22;
                const LLRect bubble=centered(cx+(i?-9:9),y,w-64,36);
                Chart::chip(bubble,i?.1f:.75f,i?glow:Chart::ice);
                const bool known=i<S32(mChats.size()) && showNames();
                textAt(known?mChats[i].name:i?"People":"Nearby chat",bubble.getCenterX(),y,w-80,ink,1.f,true,true);
            }
        }
        textAt(detail,l+16,b+24,w-65,soft);
        glyph(Next,r.mRight-26,b+24,16,glow);
    }
    button(Previous,"");button(Next,"");
    button(Choose,std::string("Open ")+names[layers[mSelected]],true);
}

// The two large orbits expand from the same crystal that opened the picker.
// Dust has independent depth and speed. The actual controls remain still.
void Hud::paintSky()
{
    const F32 arrival=mMotion?TraceCity::ease((mTime-mOpen)/.42f):1.f;
    const F32 cx=mCx+(mW*.5f-mCx)*arrival,cy=mCy+(mH*.5f+14.f-mCy)*arrival;
    const F32 size=llmin(mH*.52f,mW*.46f)*(.45f+.55f*arrival);
    const auto ice=rgb(0x94E9FF),iris=rgb(0xAE97FF);
    haze(cx,cy,size*1.43f,size*1.25f,rgb(0x21164B)%.72f);
    haze(cx-size*.7f,cy+size*.3f,size*.79f,size*.53f,rgb(0x493599)%.33f);
    haze(cx+size*.75f,cy-size*.28f,size*.75f,size*.58f,rgb(0x13578A)%.31f);
    for(S32 i=0;i<3;++i)
    {
        const auto color=i==1?ice:iris;
        const F32 tilt=.38f-i*.38f+.12f*std::sin(i+mTime*.4f);
        const F32 start=i*2.1f+(i==1?-.49f:.37f)*mTime;
        const F32 rx=size*(1.23f+i*.12f),ry=size*(.64f-i*.11f);
        orbitLine(cx,cy,rx,ry,tilt,0,F_TWO_PI,color%.23f);
        orbitLine(cx,cy,rx,ry,tilt,start,i==1?.71f:-.71f,color%.74f);
        for(S32 j=0;j<2;++j)
        {
            const F32 a=start+j*F_PI,x=rx*std::cos(a),y=ry*std::sin(a);
            const F32 px=cx+x*std::cos(tilt)-y*std::sin(tilt),py=cy+x*std::sin(tilt)+y*std::cos(tilt);
            haze(px,py,28,28,color%.45f);
            CrystalCut star(mTime);
            star.flare(px,py,j?6.f:11.f);
        }
    }
    CrystalCut dust(mTime);
    for(S32 i=0;i<156;++i)
    {
        const F32 a=i*2.4f+.014f*(1+i%4)*mTime;
        const F32 z=.12f+std::fmod(i*.383f+mTime*.026f,1.f);
        const F32 speed=z*(.35f+.65f*arrival);
        const F32 u=std::sin(a)*mW*.63f,v=std::cos(a)*mH*.64f;
        const F32 x=cx+speed*u,y=cy+speed*v;
        const F32 trail=.001f+(1.f-arrival)*.12f;
        const F32 light=llclamp((1.12f-z)*3.f,0.f,1.f)*(.56f+.4f*std::sin(i*5.f+mTime*1.4f));
        dust.face(x-.9f,y+.8f,x+.9f,y-.8f,x-u*trail,y-v*trail+1.5f,ink%light,ice%light,iris%0.f);
        if(i%13==0)dust.flare(x,y,light*6.f);
    }
}

void Hud::paintSatellites()
{
    const bool compact=compactTools();
    const S32 dy=compact?8:10;
    const auto at=[&](S32 i){return mFavorites?Slot+i:wheel[i];};
    for(S32 i=0;i<8;++i)
    {
        if(compact && i%4==3)continue;
        const auto& a=mBox[at(i)];
        const auto& b=mBox[at((i+1)%8)];
        starThread(a.getCenterX(),a.getCenterY()+dy,b.getCenterX(),b.getCenterY()+dy,
                   mTime*.49f-i*.25f,mHeat[at(i)]);
    }
    mKeys.batch([&](auto quad){
        const S32 cell=S32(std::fmod(mTime,4.f)*8.f);
        for(S32 i=0;i<8;++i)
        {
            const auto& box=mBox[at(i)];
            const F32 h=llmin(compact?49.f:61.f,box.getHeight()*.75f)+5.f*mHeat[at(i)];
            quad((i%3)*16+(cell+5*i)%16,F32(box.getCenterX()),F32(box.getCenterY()+dy),2.f*h,h,LLColor4::white);
        }
    });
    for(S32 i=0;i<8;++i)
    {
        const S32 id=at(i);
        const auto& r=mBox[id];
        const S32 cx=r.getCenterX(),cy=r.getCenterY()+dy;
        const F32 appear=mMotion?TraceCity::ease((mTime-mOpen-.024f*i)/.27f):1.f;
        const F32 radius=(compact?20.f:24.f)+mHeat[id]*3.f;
        const F32 start=mTime*.72f+i*F_PI*.25f;
        orbitLine(F32(cx),F32(cy),radius,radius,0,start,appear*4.7f,glow%.78f);
        {
            CrystalCut star(mTime);
            star.flare(cx+radius*std::cos(start),cy+radius*std::sin(start),4.f+3.f*mHeat[id]);
        }
        const S32 size=(compact?16:20)+ll_round(2.f*mHeat[id]);
        const auto tint=gFocusMgr.getMouseCapture()==mKeysHit[id]?glow:ink;
        if(mFavorites)
        {
            AeloIconDraw::draw(tools[mPins[i]].icon,centered(cx,cy,size,size),tint,false,mMotion);
            textAt(std::to_string(i+1),cx+ll_round(radius),cy+12,12,glow,.81f,true,true);
        }
        else glyph(id,cx,cy,size,tint);
        const char* label=mFavorites?tools[mPins[i]].label:id==Voice?(voiceOn()?"Mic on":"Mic off"):
                          id==Preferences?"Settings":names[id];
        caption(label,cx,cy-(compact?29:35),r.getWidth(),compact?.9f:.98f);
    }
}

void Hud::paintPins()
{
    const S32 x=mW/2;
    if(mChanging!=world)
    {
        const S32 top=mBox[Option].mTop;
        caption("Replace "+std::string(tools[mPins[mChanging]].label),x,top+43,292,1.32f);
        caption("Choose a tool. A numbered pin swaps places.",x,top+19,mW-16,.93f);
        for(S32 i=0;i<Count-Option;++i)
        {
            const S32 id=Option+i;
            const auto& r=mBox[id];
            const S32 cx=r.getCenterX(),cy=r.getCenterY();
            const bool current=i==mPins[mChanging];
            Chart::pill(r,current,mHeat[id],gFocusMgr.getMouseCapture()==mKeysHit[id],mTime,mKeysHit[id]->hasFocus());
            const auto color=current?midnight:ink;
            AeloIconDraw::draw(tools[i].icon,centered(cx,cy+9,19,19),color,false,mMotion);
            textAt(tools[i].label,cx,cy-13,r.getWidth()-4,color,.94f,true,true);
            const auto slot=std::find(mPins.begin(),mPins.end(),i);
            if(slot!=mPins.end())
                textAt(std::to_string(1+(slot-mPins.begin())),r.mRight-17,r.mTop-14,13,current?midnight:glow,.8f,true,true);
        }
        return;
    }

    paintSatellites();
    const bool compact=compactTools();
    const S32 mid=mBox[SwitchSet].getCenterY();
    caption(mEditing?"Select a pin":"Constellation",x,compact?mH-25:mid+36,185,1.15f);
    button(SwitchSet,"Essentials");
    button(EditPins,mEditing?"Done":"Edit pins",mEditing);
    if(!compact && mH>=560)
        caption(mEditing?"Choose a pin to replace":"Press 1–8 to launch",x,mid-38,201,.9f);
}

void Hud::paintQuick()
{
    if(mFavorites)return paintPins();
    paintSatellites();
    button(SwitchSet,"Constellation");
    for(S32 id=Search;id<=Viewer;++id)button(id,"");
}

void Hud::draw()
{
    if(mW<1 || mH<1)return;
    if(mPage==Atlas){LLPanel::draw();return;}
    if(overlay())
    {
        gl_rect_2d(getLocalRect(),midnight%(AeloAppearance::tokens.reduceTransparency?1.f:.83f));
        paintSky();
        if(mPage==Shift)paintShift();else paintQuick();
        Chart::ray(mW*.5f,43.f,74.f,glow%.7f,mTime);
        Chart::star(mW/2,43,mHeat[Close],mTime,glow);
        caption("B A C K",mW/2,20,110,.9f);
    }
    else
    {
        if(panel()){paintEdge();paintTop();paintRail();paintDial();paintPanel();}else paintWorld();
    }
    if(!mHint.empty() && mNow<mHintUntil)
    {
        const auto r=centered(mW/2,119,llmin(310,mW-24),38);
        // A sliver of the same crystal, with a star at each end.
        haze(mW*.5f,119.f,r.getWidth()*.62f,36.f,midnight%.72f);
        Chart::paper(mChart,r,mTime,Chart::ice,.4f);
        Chart::star(r.mLeft+25,119,.5f,mTime,Chart::ice);
        Chart::star(r.mRight-25,119,.5f,mTime,glow);
        textAt(mHint,mW/2,119,r.getWidth()-76,ink,1.f,true,true);
    }
    LLPanel::draw();
}
} // namespace Rift

void Orbit::sleepRift()
{
    if(!mRiftActive)return;
    if(mPage==Page::Tools)show(Page::None);
    mRift->sleep();
    mRift->setVisible(false);
    mRiftActive=false;
    mLayoutDirty=true;
    mNextSnapshot=0.;
    mHudTheme.clear();
    AeloNearbyRibbon::setCalm(false);
}

bool Orbit::updateRift(const LLCoordGL& mouse)
{
    if(AeloHudPack::active() || !AeloNativePremium::isRift(AurexaGlass::premiumStyle()))
    {
        sleepRift();
        return false;
    }
    if(!mRift)
    {
        LLPanel::Params params;
        params.name("RIFT");
        params.rect(getLocalRect());
        params.mouse_opaque(false);
        mRift=new Rift::Hud(params,[this](const std::string& name,bool stop)
        {
            return runSignatureCommand(name,stop);
        });
        addChildInBack(mRift);
    }
    if(!mRiftActive)
    {
        if(mSidekick && mBotProjected)LLFloaterReg::hideInstance("aelo_sidekick");
        mSidekick=false;
        stopVoice();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mHeld=KEY_NONE;
        show(Page::None);
        sRoleplayInBar=false;
        AeloNearbyRibbon::setCalm(true);
        mRiftActive=true;
        mRift->setVisible(true);
    }
    for(auto* child:*getChildList())
        if(child!=mRift && child!=mVoiceAnchor && child->getVisible() && !launcherChild(child) && !dynamic_cast<LLChicletBar*>(child))child->setVisible(false);
    mRift->tick(mouse,pointerCoveredAt(mouse.mX,mouse.mY));
    if(mRift->front())
    {
        if(getChildList()->front()!=mRift)sendChildToFront(mRift);
    }
    else if(getChildList()->back()!=mRift)sendChildToBack(mRift);
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    mManaged={};
    mManaged.actions={0,0,w,0};
    mManaged.chiclets={llmax(w>=520?336:w-80,w-194),h-43,w-12,h-13};
    mManaged.walk={llmax(4,w/2-92),14,w/2+92,74};
    const S32 rail=mRift->railEdge();
    mManaged.chat={rail+12,18,llmin(rail+420,w-12),llmin(h-120,386)};
    const S32 sill=llmax(8,llmin(h-150,llmax(mRift->dialTop()+12,h-470)));
    mNoticeZone={llmax(8,w-372),sill,w-12,llmax(sill,h-118)};
    const auto& mic=mRift->voiceBox();
    mVoiceAnchor->setVisible(!mic.isEmpty());
    if(!mic.isEmpty())mVoiceAnchor->setShape(mic);
    return true;
}
