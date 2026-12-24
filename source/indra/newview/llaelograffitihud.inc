// SPDX-License-Identifier: LGPL-2.1-only
// Wet Paint. A chameleon sprays your tools on a wall as six creatures. They
// open your windows, and when he drops the beat they are the band.
#include "llaelograffitiart.inc"
#include "llaelograffitipaint.inc"
#include "llaelograffitibeat.inc"
#include "llaelograffiticrew.inc"
#include "llaelograffitisketch.inc"
namespace Graffiti
{
using AurexaAudio::playSignature;
using Icon=AeloIcons::Icon;
using Launch=std::function<bool(const std::string&,bool)>;
enum Item : S32
{
    Bag, Fits, Crew, Chat, Photo, Sky, Place, Profile, Gestures, Tools,
    Wallet, Talk, Alerts, Palette, Lab, Inbox, Custom, Close,
    Ink, Action=Ink+6, Stamp, Undo, Clear, Stick, Remove,
    Loop, Bolt, Check, Assign, Sounds, Motion, Options, Themes, Search, Map, Volume,
    Studio, Weather, Session, Graphics, Stickers, Local, Create, Social,
    LeftCar, RightCar, Word, Restore, Coat, Find, Beat, World, Horn, Name, Count=Name+6
};
constexpr S32 actions[]={Bag,Fits,Crew,Chat,Photo,Sky,Place,Profile,Map,Search,Themes,Options,Volume,Wallet,Alerts,
    Studio,Weather,Session,Graphics,Stickers};
constexpr S32 menuItems[]={Bag,Fits,Crew,Chat,Photo,Sky,Place,Profile,Map,Search,Themes,Options,Volume,Wallet,Assign,Lab,Motion,Sounds};
static_assert(std::size(actions)==20 && std::size(menuItems)==18);
constexpr bool canPin(S32 action)
{
    for(S32 id:actions)if(id==action)return true;
    return false;
}
constexpr const char* titles[]={
    "Inventory","Outfits","People","Chat","Photo","Sky","Places","Profile","Spray shortcuts","Graffiti toolbox",
    "Buy L$","Microphone","Notifications","Change paint colors","Tag Lab","Conversations","My sticker","Close",
    "Lime","Pink","Cyan","Orange","Lilac","Ivory","Choose sticker action","Stamp","Undo","Clear","Stick it","Remove",
    "Circle","Zigzag","Check","Edit shortcuts","Sounds","Motion","Settings","Themes","Search","World map","Volume",
    "Photo Studio","Weather","Shared photo session","Graphics","Stickers","Local crew","Studio crew","Social crew",
    "Paint the left of the wall","Paint the right of the wall","Word","Original","Spray on","Search places and tools",
    "Drop the beat","Spray on your screen","Volume mixer","First name","Second name","Third name","Fourth name","Fifth name","Sixth name"
};
static_assert(std::size(titles)==Count);
constexpr const char* lines[]={"Local","Studio","Social"};
struct Door {S32 id;const char* name;};
constexpr Door doors[][6]={
    {{Bag,"Items"},{Fits,"Outfits"},{Chat,"Chat"},{Crew,"People"},{Photo,"Photo"},{Sky,"Sky"}},
    {{Photo,"Photo"},{Sky,"Sky"},{Weather,"Weather"},{Studio,"Studio"},{Session,"Session"},{Graphics,"Graphics"}},
    {{Chat,"Chat"},{Crew,"People"},{Stickers,"Stickers"},{Session,"Session"},{Search,"Search"},{Volume,"Volume"}}
};
// The creature that stands for a tool, or -1.
constexpr S32 creatureOf(S32 id)
{
    for(S32 i=0;i<3;++i)for(S32 j=0;j<6;++j)if(doors[i][j].id==id)return crews[i][j];
    return -1;
}
// The other way round: what the sticker under a creature says.
constexpr const Door& nameOf(S32 creature)
{
    for(S32 i=0;i<3;++i)for(S32 j=0;j<6;++j)if(crews[i][j]==creature)return doors[i][j];
    return doors[0][0];
}
constexpr Icon markOf(S32 id)
{
    switch(id)
    {
        case Place: return Icon::Pin;
        case Profile: return Icon::Profile;
        case Map: return Icon::Map;
        case Themes: return Icon::Palette;
        case Options: return Icon::Settings;
        case Wallet: return Icon::Store;
        case Alerts: return Icon::Bell;
        case Assign: return Icon::Gesture;
        case Lab: return Icon::ColorLab;
        case Motion: return Icon::Animation;
        case Sounds: return Icon::Speaker;
        case Bag: return Icon::Folder;
        case Fits: return Icon::Outfit;
        case Crew: return Icon::People;
        case Chat: return Icon::Chat;
        case Photo: return Icon::Photo;
        case Sky: return Icon::Sky;
        case Weather: return Icon::Weather;
        case Studio: return Icon::SmartCamera;
        case Session: return Icon::PhotoSession;
        case Graphics: return Icon::Sliders;
        case Stickers: return Icon::Stickers;
        case Search: return Icon::Search;
        case Volume: return Icon::Speaker;
        default: return Icon::Apps;
    }
}
enum class Mode { Home, Menu, Paint, PlaceTag, Draw, MapTags, Picker, Pin, Mural, World };
enum class Drag { Idle, Pen, Trace, Move, Drop, Spray, Sample, Can };
constexpr char fileKey[]="AeloGraffitiStudio";

// How far the signs hang into the screen; the place has its own row when narrow.
inline S32 headerHeight(S32 width) {return width<592?150:ll_round(112.f*llclamp(width/1010.f,.70f,1.f));}

class Hud final : public SignaturePanel
{
    Launch mRun;
    SignatureAtlas mArt{"aurexa/signature/graffiti-crew.png"},mWall{"aurexa/signature/graffiti-wall.png"};
    Show mShow;
    Spray mSprayed;
    Stand mStand;
    // The dropped tools ask for these two: the left and right half of the painted part of the wall.
    LLRect mCar[2],mHead,mHello,mPoster,mCassette,mCaps[4];
    F32 mTopSize=1.f,mSignSize=.62f;
    SignatureRest::Part mTop,mLow;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{},mWork,mBoard,mPage[2];
    F32 mHeat[Count]{};
    Spring mCap[5]{{14.f,.35f},{14.f,.35f},{14.f,.35f},{14.f,.35f},{14.f,.35f}},mNod{9.f,.3f},mSign{9.f,.35f},mCan{12.f,.3f};
    LLUUID mUser;
    Mode mMode=Mode::Home;
    Drag mDrag=Drag::Idle;
    S32 mW=0,mH=0,mPen=1,mPalette=3,mStamp=0,mTool=Photo,mDraftTool=Photo,mLine=0,mFloor=186;
    S32 mMap[3]={Bag,Sky,Fits};
    S32 mUnread=0,mPeople=-1,mMouseX=0,mMouseY=0,mHover=-1,mCount=0,mLastTag=-1,mBinding=-1,mAim=-1,mPin=Bag;
    Point mStart{},mMouse{},mCursor{},mOffset{};
    LLVector2 mOrigin,mDab;
    F32 mX=.72f,mY=.35f,mClock=0.f,mFlight=0.f,mPop=1.f,mFan=0.f,mRide=1.f,mLevel=0.f,mHeading=0.f,mSince=9.f;
    F64 mNow=0.,mRefresh=0.,mHintUntil=0.,mWheelUntil=0.,mStirred=0.,mHiss=0.;
    bool mMotion=true,mVoice=false,mMoved=false,mCompact=false,mHigh=false,mSpread=true,mTuning=false;
    Sketch mTag,mDraft;
    Sketch mMurals[6];
    S32 mEnd=0,mWord=0;
    F32 mDry[6]{},mWordReveal=1.f;
    std::string mName,mHint,mTime;

    const LLColor4& paint()const{return colors[palette[mPalette][0]];}
    const LLColor4& alt()const{return colors[palette[mPalette][1]];}
    void tip(const std::string& msg){mHint=msg;mHintUntil=mNow+2.6;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    void cancel()
    {
        mDrag=Drag::Idle;mAim=-1;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void page(Mode mode);
    void burst(F32 x,F32 y,S32 count=12)
    {
        if(!mMotion)return;
        mShow.bits.drops(x,y,paint(),count-count/3,150.f);mShow.bits.drops(x,y,alt(),count/3,150.f);
    }
    void burst(const LLRect& r,S32 count=12){burst(.5f*(r.mLeft+r.mRight),.5f*(r.mBottom+r.mTop),count);}
    LLRect sprayCard(S32 index) const;
    void aim(S32 x,S32 y);
    void bindTag(S32 index);
    void commitTag(S32 x,S32 y,bool replace);
    void save();
    void load();
    void layout();
    void layoutTop();
    void layoutBook();
    void act(S32 item);
    void addPoint(S32 x,S32 y);
    void recognize();
    LLRect position(S32 x,S32 y) const;
    bool launch(S32 id);
    void tool(S32 id,bool heard=false);
    void board(S32 route);
    void spraying(S32 x,S32 y);
    void names();
    S32 doorAt(S32 x,S32 y) const;
    S32 seatHot() const;
    void rest(const LLCoordGL& mouse,bool covered,bool awake,F64 now,F32 dt);
    // How it is painted: in llaelograffitipanels.inc.
    F32 slap(S32 turn) const;
    void station();
    void cap(S32 index,F32 heat,bool down);
    void wall();
    void labels();
    void muralAt(S32 side);
    void quickTags();
    void arrivalName();
    void doorNote();
    void placed();
    void book();
    void canvas(const std::string& empty);
    void cell(S32 id,bool picked);
    void shapes();
    void hints();
public:
    Hud(const LLPanel::Params& p,Launch run):SignaturePanel(p),mRun(std::move(run))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            mButton[i]=headerHitControl(*this,titles[i],[this,i]{act(i);},false);
            mButton[i]->setVisible(false);
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        const auto say=[this](S32 id,const char* words){mButton[id]->setToolTip(std::string(words));};
        say(Beat,"Drop the beat · click a name to sit someone out");
        say(World,"Spray on your screen · hold and paint");
        say(Horn,"Volume mixer · every sound on its own slider");
        say(Gestures,"Drag up to spray a shortcut · click to draw · right-click to assign");
        say(Lab,"Tag Lab · draw your own clickable sticker");
        say(LeftCar,"Paint the left of the wall · saved for this crew");
        say(RightCar,"Paint the right of the wall · saved for this crew");
        say(Word,"Add a hand-lettered word · LOVE, ART or YO!");
        say(Restore,"Take your painting off this part of the wall");
        say(Coat,"Spray this design on the wall and save it on this account");
        say(Themes,"Themes & appearance");
        say(Talk,"Hold to talk · right-click for voice settings");
        say(Tools,"Graffiti setup · shortcuts, settings, sound and motion");
        say(Palette,"Change the ink · it colors your spray, your pen and your shortcuts");
        say(Place,"Open places and landmarks · scroll to change the crew");
        say(Local,"Local · inventory, outfits, chat, people, photo and sky");
        say(Create,"Studio · camera, lighting, weather, photo sessions and graphics");
        say(Social,"Social · chat, friends, stickers, shared photos, search and volume");
        for(const auto& line:doors)
            for(const auto& door:line)
                mButton[door.id]->setToolTip(std::string(titles[door.id])+" · drag up or right-click to pin · scroll to change the crew");
        names();
    }
    ~Hud() {mShow.stop(false);}
    void settings() override {page(Mode::Menu);playSignature("open");}
    S32 height() const override {return mFloor;}
    LLRect voiceBox() const override {return overlayOpen() || mTop<.06f?LLRect():mBox[Talk];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return overlayOpen() || mTop<.06f?LLRect():mCassette;}
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    bool overlayOpen() const override {return mMode!=Mode::Home || mDrag==Drag::Spray || (mDrag==Drag::Sample && mMoved);}
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void sleep() override
    {
        cancel();stopVoice();mShow.reset(mLine);mSprayed.clear();mMode=Mode::Home;mDraft.clear();mTag.clear();
        for(auto& art:mMurals)art.clear();
        mHover=-1;mPeople=-1;mName.clear();mUser.setNull();mNow=mRefresh=mHintUntil=0.;
        mLevel=0.f;mTuning=false;
    }
    // Mouselook and a trip to another region keep the wall as it is, in silence.
    bool pauseForMode() override
    {
        cancel();stopVoice();mShow.stop(false);
        if(mMode!=Mode::Home)page(Mode::Home);
        mHover=-1;mNow=0.;mHintUntil=0.;
        return true;
    }
    bool key(KEY key,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override
    {
        return key(code,mask,false) || LLPanel::handleKeyHere(code,mask);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override {return handleMouseDown(x,y,mask);}
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        const LLRect crew(mCar[0].mLeft,mFloor,llmax(mCar[1].mRight,mBox[Local].mRight),0);
        if(!overlayOpen() && clicks && (crew.pointInRect(x,y) || mBox[Place].pointInRect(x,y)))
        {
            // A trackpad continues to send wheel events after the fingers lift.
            // Consume its tail even while the next crew is being sprayed on.
            const F64 now=LLFrameTimer::getElapsedSeconds();
            const bool start=now>=mWheelUntil;
            mWheelUntil=now+.22;
            if(start && mDrag==Drag::Idle && mRide>=1.f && gFocusMgr.getAppHasFocus() &&
               !gFocusMgr.getMouseCapture() && !LLModalDialog::activeCount() && !gFocusMgr.getTopCtrl())
                board((mLine+(clicks>0?1:2))%3);
            return true;
        }
        return overlayOpen() || LLPanel::handleScrollWheel(x,y,clicks);
    }
    void onMouseCaptureLost() override {mDrag=Drag::Idle;mAim=-1;LLPanel::onMouseCaptureLost();}
    void draw() override;
};

void Hud::page(Mode mode)
{
    cancel();stopVoice();mMode=mode;mHintUntil=0.;
    for(auto& value:mHeat)value=0.f;
    if(mode==Mode::Draw){mDraft.clear();mCount=0;}
    if(mode==Mode::PlaceTag)mCursor={mW/2,mH/2};
    mPop=mMotion?0.f:1.f;
    layout();
    if(overlayOpen() && mode!=Mode::PlaceTag && mode!=Mode::World)mButton[Close]->setFocus(true);
    else if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
}

void Hud::save()
{
    if(mUser.isNull() || mUser!=gAgentID)return;
    LLSD data=LLSD::emptyMap();
    data["line"]=mLine;data["owner"]=mUser;data["x"]=mX;data["y"]=mY;data["tool"]=mTool;data["palette"]=mPalette;
    for(S32 action:mMap)data["bindings"].append(action);
    const auto pack=[](const Sketch& art)
    {
        LLSD result=LLSD::emptyArray();
        for(const auto& stroke:art)
        {
            LLSD line=LLSD::emptyArray();line.append(stroke.pen);
            for(const auto& p:stroke.points)line.append(p.x+264*p.y);
            result.append(line);
        }
        return result;
    };
    data["strokes"]=pack(mTag);
    for(const auto& art:mMurals)data["murals"].append(pack(art));
    gSavedPerAccountSettings.setLLSD(fileKey,data);
}
void Hud::load()
{
    LLSD data=gSavedPerAccountSettings.getLLSD(fileKey);
    if(data["owner"].asUUID()!=mUser)data=LLSD();
    mTag.clear();mTool=Photo;mX=.72f;mY=.35f;mStamp=0;
    mLine=llclamp(data["line"].asInteger(),0,2);mRide=1.f;
    mPalette=data.has("palette")?llclamp(data["palette"].asInteger(),0,S32(std::size(palette))-1):3;
    mPen=palette[mPalette][0];
    constexpr S32 defaults[]={Bag,Sky,Fits};
    for(S32 i=0;i<3;++i)
    {
        const S32 id=data["bindings"].size()==3?data["bindings"][i].asInteger():defaults[i];
        mMap[i]=canPin(id)?id:defaults[i];
    }
    const auto unpack=[](const LLSD& paths,Sketch& art)
    {
        art.clear();
        if(!paths.isArray() || paths.size()>64)return;
        S32 count=0;
        for(S32 i=0;i<S32(paths.size()) && count<limit;++i)
        {
            const auto& row=paths[i];
            if(!row.isArray() || row.size()<2)continue;
            Stroke stroke{llclamp(row[0].asInteger(),0,5),{}};
            for(S32 j=1;j<S32(row.size()) && count<limit;++j)
            {
                const S32 pt=llclamp(row[j].asInteger(),0,264*132-1);
                stroke.points.push_back({pt%264,pt/264});++count;
            }
            art.push_back(std::move(stroke));
        }
    };
    unpack(data["strokes"],mTag);
    const auto& murals=data["murals"];
    for(S32 i=0;i<6;++i)
    {
        mMurals[i].clear();mDry[i]=1.f;
        if(murals.isArray() && murals.size()==6)unpack(murals[i],mMurals[i]);
    }
    if(!mTag.empty())
    {
        const S32 id=data["tool"].asInteger();
        mTool=canPin(id) || id==Gestures || id==Tools?id:Photo;
        const F32 x=F32(data["x"].asReal()),y=F32(data["y"].asReal());
        if(std::isfinite(x) && std::isfinite(y)){mX=llclamp(x,0.f,1.f);mY=llclamp(y,0.f,1.f);}
    }
}

// Where a sticker of your own may hang: clear of the wall and of the top row.
LLRect Hud::position(S32 x,S32 y) const
{
    const S32 width=llclamp(mW/9,90,144);
    const S32 pad=llmin(mW/2,width/2+12);
    const S32 cx=llclamp(x,pad,mW-pad);
    const S32 high=llmax(width/4,mH-(mHigh?160:104)-width/4);
    const S32 lo=llmin(high,mFloor+width/4+15);
    return centered(cx,llclamp(y,lo,high),width,width/2);
}

// ---- where everything is ----
void Hud::layoutTop()
{
    const F32 w=F32(mW),top=mH+(1.f-mTop)*122.f;
    // Names, money, place and five bottle caps. A small window makes them
    // smaller, then gives the place a row of its own.
    mHigh=mW<592;
    const bool money=mW>=806;
    const F32 k=mTopSize=llclamp(w/1010.f,mW<480?.62f:.70f,1.f);
    const auto box=[&](F32 x,F32 y,F32 wide,F32 tall){return centered(ll_round(x),ll_round(top-y),ll_round(wide),ll_round(tall));};
    mHello=box(92.f*k,58.f*k,156.f*k,106.f*k);mBox[Profile]=mHello;
    F32 left=174.f*k;
    mPoster=LLRect();
    if(money){mPoster=box(276.f*k,44.f*k,190.f*k,52.f*k);mBox[Wallet]=box(276.f*k,44.f*k,190.f*k,56.f*k);left=376.f*k;}
    const F32 right=w-300.f*k;
    for(S32 i=0;i<5;++i)
    {
        const auto r=box(w-(268.f-56.f*i)*k,42.f*k,52.f*k,52.f*k);
        if(i==4)mCassette=r;else mCaps[i]=mBox[i==0?Talk:i==1?Horn:i==2?Tools:Alerts]=r;
    }
    const F32 room=mHigh?w-20.f:right-left-10.f;
    mSignSize=.62f*llmin(k,room/338.f);
    if(mHigh)mSignSize=.62f*llmin(.86f,room/338.f);
    const F32 half=272.f*mSignSize,x=mHigh?.5f*w:llclamp(.5f*w,left+half+4.f,llmax(left+half+4.f,right-half-4.f));
    mHead=box(x,mHigh?108.f*k+38.f:46.f*k,2.f*half,132.f*mSignSize);
    const S32 lens=llmax(30,ll_round(56.f*mSignSize));
    mBox[Find]=centered(mHead.mLeft+ll_round(46.f*mSignSize),mHead.getCenterY(),lens,llmax(34,ll_round(100.f*mSignSize)));
    mBox[Place]=LLRect(mBox[Find].mRight,mHead.mTop,mHead.mRight-4,mHead.mBottom);
}

void Hud::layout()
{
    const S32 w=mW,h=mH;
    for(auto& r:mBox)r=LLRect();
    const bool scene=mMode==Mode::Home || mMode==Mode::PlaceTag || mMode==Mode::World;
    // The signs stay up behind an open sketchbook, where they are not in reach.
    layoutTop();
    if(!scene)for(auto& r:mBox)r=LLRect();
    if(scene)
    {
        mCompact=w<760;
        auto& s=mStand;
        s.slim=mCompact;s.mid=.5f*w;s.k=mCompact?llmin(1.f,(w-14)/504.f):llmin(1.f,w/960.f);
        s.sink=(1.f-mLow)*132.f*s.k;
        const auto box=[&](F32 x,F32 y,F32 wide,F32 tall){return centered(ll_round(x),ll_round(y),ll_round(wide),ll_round(tall));};
        const F32 k=s.k,down=s.sink;
        for(S32 j=0;j<6;++j)
        {
            const S32 step=ll_round(82.f*k),x=ll_round(s.seat(j));
            mBox[doors[mLine][j].id]=centered(x,ll_round(s.y(Ground+41.f)),step,ll_round(90.f*k));
            mBox[Name+j]=centered(x,ll_round(s.y(Ground-17.f)),step,24);
        }
        mFloor=ll_round(mCompact?Ground+86.f*k:186.f*k);
        if(mCompact)
        {
            // One row of stickers and one of paint under a small crew.
            const F32 step=llmin(84.f,(w-12)/6.f);
            constexpr S32 row[]={Local,Create,Social,Beat,Lab,Palette};
            for(S32 i=0;i<6;++i)mBox[row[i]]=box(s.mid+(i-2.5f)*step,50.f-down,step-3.f,25.f);
            const F32 side=llmin(200.f,.5f*w-44.f);
            mBox[LeftCar]=box(s.mid-side,18.f-down,72.f,34.f);mBox[RightCar]=box(s.mid+side,18.f-down,72.f,34.f);
            mBox[Gestures]=box(s.mid-34.f,19.f-down,86.f,28.f);
            mBox[World]=box(s.mid+48.f,19.f-down,64.f,28.f);
            const S32 roof=mFloor-38-ll_round(down);
            mCar[0]=LLRect(8,roof,w/2,0);mCar[1]=LLRect(w/2,roof,w-8,0);
        }
        else
        {
            mBox[Beat]=LLRect(ll_round(s.x(-371.f)),ll_round(s.y(244.f)),ll_round(s.x(-235.f)),ll_round(s.y(68.f)));
            mBox[World]=box(s.x(CanAt-1.f),s.y(139.f),46.f*k,88.f*k);
            mBox[Lab]=LLRect(ll_round(s.x(275.f)),ll_round(s.y(94.f)),ll_round(s.x(337.f)),ll_round(s.y(94.f))-ll_round(llmax(23.f,26.f*k)));
            mBox[Palette]=LLRect(ll_round(s.x(338.f)),ll_round(s.y(176.f)),ll_round(s.x(384.f)),mBox[Lab].mBottom);
            for(S32 i=0;i<3;++i)mBox[Local+i]=box(s.x(437.f),s.y(79.f-29.f*i),llmax(62.f,76.f*k),27.f*k);
            mBox[Gestures]=box(s.x(0.f),s.y(37.f),llmax(96.f,118.f*k),34.f*k);
            mBox[LeftCar]=box(s.x(-347.f),s.y(36.f),84.f*k,46.f*k);
            mBox[RightCar]=box(s.x(347.f),s.y(36.f),84.f*k,46.f*k);
            const S32 roof=ll_round(s.y(36.f))-5;
            mCar[0]=LLRect(ll_round(s.x(-391.f)),roof,w/2,0);mCar[1]=LLRect(w/2,roof,ll_round(s.x(391.f)),0);
        }
        if(mMode==Mode::PlaceTag)mBox[Close]=centered(w/2,mHead.mBottom-28,104,32);
        else if(mMode==Mode::World)
        {
            // The can is in your hand. Three stickers say what else there is.
            for(S32 id:{S32(Lab),S32(World),S32(Gestures),S32(LeftCar),S32(RightCar),S32(Beat)})mBox[id]=LLRect();
            for(S32 j=0;j<6;++j)mBox[Name+j]=LLRect();
            const S32 y=mFloor+40;
            mBox[Lab]=centered(w/2-112,y,124,32);mBox[Clear]=centered(w/2+4,y,92,32);mBox[Close]=centered(w/2+104,y,92,32);
        }
        else if(!mTag.empty())mBox[Custom]=position(ll_round(mX*w),ll_round(mY*h));
    }
    else layoutBook();
    for(S32 i=0;i<Count;++i)
    {
        const bool transit=scene && mRide<1.f && (i<=Sky || i==Search || i==Volume ||
            i==LeftCar || i==RightCar || (i>=Studio && i<=Stickers) || i>=Name);
        const bool show=!transit && !mBox[i].isEmpty() && (mMode!=Mode::PlaceTag || i==Close);
        if(show && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(show!=mButton[i]->getVisible())mButton[i]->setVisible(show);
    }
}

// The sketchbook lies open in the middle. A small window shows one page of it.
void Hud::layoutBook()
{
    const S32 w=mW,h=mH;
    mSpread=w>=760 && h>=430;
    const F32 k=mSpread?llmin(.80f,llmin((w-36)/955.f,(h-24)/574.f)):llmin(.88f,llmin((w-10)/477.f,(h-10)/574.f));
    mWork=centered(w/2,h/2,ll_round((mSpread?955.f:477.f)*k),ll_round(574.f*k));
    const auto leaf=[&](F32 from,F32 to)
    {
        return LLRect(mWork.mLeft+ll_round(from*k),mWork.mTop-ll_round(56.f*k),mWork.mLeft+ll_round(to*k),mWork.mBottom+ll_round(60.f*k));
    };
    if(mSpread){mPage[0]=leaf(50.f,448.f);mPage[1]=leaf(508.f,904.f);}
    else mPage[0]=mPage[1]=leaf(26.f,430.f);
    const auto &a=mPage[0],&b=mPage[1];
    mBox[Close]=centered(mWork.mRight-ll_round(30.f*k),mWork.mTop-ll_round(26.f*k),36,36);
    const bool picker=mMode==Mode::Picker,menu=mMode==Mode::Menu || picker,editor=mMode==Mode::Paint || mMode==Mode::Mural;
    constexpr S32 head=40;
    if(menu)
    {
        const S32 count=picker?S32(std::size(actions)):S32(std::size(menuItems));
        const S32 each=mSpread?count/2:count,rows=(each+2)/3;
        for(S32 i=0;i<count;++i)
        {
            const auto& r=mPage[i/each];
            const S32 n=i%each,col=r.getWidth()/3,step=(r.getHeight()-head)/rows;
            // The last row of ten stands in the middle.
            const S32 last=each%3 && n/3==rows-1?(3-each%3)*col/2:0;
            mBox[picker?actions[i]:menuItems[i]]=centered(r.mLeft+last+(n%3)*col+col/2,r.mTop-head-(n/3)*step-step/2,col-6,step-5);
        }
        return;
    }
    const S32 l=a.mLeft,r=a.mRight,mid=a.getCenterX(),W=r-l;
    if(mSpread)
    {
        const S32 room=a.getHeight()-head-(editor?112:58);
        const S32 width=llmin(W-6,2*room);
        mBoard=centered(mid,a.mTop-head-6-width/4,width,width/2);
        const S32 y=mBoard.mBottom,half=W/2,rx=b.getCenterX(),bw=b.getWidth();
        if(editor)
        {
            constexpr S32 four[]={Word,Stamp,Undo,Clear};
            const S32 gap=(y-a.mBottom)/2;
            const auto put=[&](S32 id,S32 i){mBox[id]=centered(l+half/2+(i%2)*half,y-gap/2-2-(i/2)*gap,half-10,llmin(40,gap-6));};
            if(mMode==Mode::Mural)for(S32 i=0;i<4;++i)put(four[i],i);
            else {mBox[Stamp]=centered(mid,y-gap/2-2,W-10,llmin(40,gap-6));put(Undo,2);put(Clear,3);}
            const S32 third=bw/3,pen=llmin(92,(b.getHeight()-head-128)/2);
            for(S32 i=0;i<6;++i)mBox[Ink+i]=centered(b.mLeft+third/2+(i%3)*third,b.mTop-head-6-pen/2-(i/3)*pen,llmin(third-6,pen+14),pen-2);
            if(mMode==Mode::Mural)
            {
                mBox[Restore]=centered(rx-bw/4,b.mBottom+24,bw/2-10,42);
                mBox[Coat]=centered(rx+bw/4,b.mBottom+24,bw/2-10,42);
            }
            else
            {
                mBox[Action]=centered(rx,b.mBottom+82,bw-10,54);
                if(!mTag.empty())mBox[Remove]=centered(rx-bw/4,b.mBottom+24,bw/2-10,42);
                mBox[Stick]=mTag.empty()?centered(rx,b.mBottom+24,bw-10,42):centered(rx+bw/4,b.mBottom+24,bw/2-10,42);
            }
        }
        else
        {
            const S32 step=(b.getHeight()-head)/3;
            for(S32 i=0;i<3;++i)mBox[Loop+i]=centered(rx,b.mTop-head-i*step-step/2,bw-6,step-8);
            if(mMode!=Mode::Pin)mBox[Assign]=centered(mid,a.mBottom+22,llmin(W-10,190),36);
        }
    }
    else
    {
        const S32 lo=a.mBottom+(editor?142:104),width=llmin(W-6,2*(a.mTop-head-6-lo));
        mBoard=centered(mid,(a.mTop-head+lo)/2,width,width/2);
        if(editor)
        {
            for(S32 i=0;i<6;++i)mBox[Ink+i]=centered(l+(2*i+1)*W/12,a.mBottom+116,llmin(40,W/6-2),40);
            const S32 small=W/4,third=W/3;
            if(mMode==Mode::Mural)
            {
                constexpr S32 four[]={Word,Stamp,Undo,Clear};
                for(S32 i=0;i<4;++i)mBox[four[i]]=centered(l+i*small+small/2,a.mBottom+68,small-6,36);
                mBox[Restore]=centered(l+third/2,a.mBottom+22,third-8,38);
                mBox[Coat]=centered(r-third,a.mBottom+22,2*third-8,38);
            }
            else
            {
                mBox[Action]=centered(l+small,a.mBottom+68,small*2-6,36);
                mBox[Stamp]=centered(r-3*small/2,a.mBottom+68,small-6,36);
                mBox[Undo]=centered(r-small/2,a.mBottom+68,small-6,36);
                mBox[Clear]=centered(l+third/2,a.mBottom+22,third-8,38);
                if(!mTag.empty())mBox[Remove]=centered(mid,a.mBottom+22,third-8,38);
                mBox[Stick]=centered(r-third/2,a.mBottom+22,third-8,38);
            }
        }
        else
        {
            const S32 col=W/3;
            for(S32 i=0;i<3;++i)mBox[Loop+i]=centered(l+col*i+col/2,a.mBottom+72,col-6,58);
            if(mMode!=Mode::Pin)mBox[Assign]=centered(mid,a.mBottom+20,176,32);
        }
    }
}

// ---- what a click does ----
bool Hud::launch(S32 id)
{
    const auto no=[this](const char* why){tip(why);return false;};
    if((id==Bag || id==Fits || id==Place) && AurexaRLV::blocked("showinv"))return no("Inventory is unavailable");
    if((id==Place || id==Map) && AurexaRLV::blocked("showloc"))return no("Location is hidden");
    if(id==Map && AurexaRLV::blocked("showworldmap"))return no("World map is unavailable");
    if((id==Crew || id==Profile) && AurexaRLV::blocked("shownames"))return no("Names are hidden");
    if(overlayOpen())page(Mode::Home);
    if(id==Crew)LLFloaterReg::showInstance("aelo_people",LLSD(),true);
    else if(id==Chat)
    {
        auto* opened=LLFloaterReg::showInstance("im_container",LLSD(),true);
        if(auto* chats=dynamic_cast<LLFloaterIMContainer*>(opened))chats->showAeloList(false);
    }
    else if(id==Profile)LLAvatarActions::showProfile(gAgentID);
    else if(id==Wallet)LLBuyCurrencyHTML::openCurrencyFloater();
    else if(id==Place)LLFloaterReg::showInstance("places",LLSD(),true);
    else if(id==Options)LLFloaterReg::showInstance("aelo_settings",LLSD(),true);
    else if(id==Themes)LLFloaterReg::showInstance("aurexa_theme",LLSD(),true);
    else if(id==Search)LLFloaterReg::showInstance("aelo_search_everything",LLSD(),true);
    else if(id==Volume)LLFloaterReg::showInstance("aelo_volume_mixer",LLSD(),true);
    else if(id==Studio)LLFloaterReg::showInstance("aelo_photo_studio",LLSD(),true);
    else if(id==Weather)LLFloaterReg::showInstance("aelo_weather",LLSD(),true);
    else if(id==Session)LLFloaterReg::showInstance("aelo_photo_session",LLSD(),true);
    else if(id==Graphics)LLFloaterReg::showInstance("aelo_graphics",LLSD(),true);
    else if(id==Stickers)LLFloaterReg::showInstance("aurexa_stickers",LLSD(),true);
    else
    {
        const char* route=id==Photo?"snapshot":id==Bag?"inventory":id==Fits?"appearance":
            id==Sky?"aurexa_environment":id==Map?"map":id==Alerts?"notification_well_window":"chat";
        if(!mRun(route,false))return no("This tool is unavailable");
    }
    return true;
}

void Hud::tool(S32 id,bool heard)
{
    if(id==Gestures){act(Gestures);return;}
    if(id==Tools){settings();return;}
    if(!launch(id) || heard)return;
    // Whoever stands for it on the wall is grabbed. The others only sing.
    const S32 who=creatureOf(id),seat=who<0?-1:mShow.seatOf(who);
    if(seat>=0)mShow.lick(seat);
    else playSignature("select",who<0?13:who);
}

void Hud::board(S32 route)
{
    if(route==mLine || (mMode!=Mode::Home && mMode!=Mode::World) || mDrag!=Drag::Idle)return;
    mLine=route;mRide=mMotion?0.f:1.f;
    for(const Door& d:doors[mLine])mHeat[d.id]=0.f;
    save();mShow.change(route);layout();names();
}

// What the name tags say when you rest on them.
void Hud::names()
{
    for(S32 j=0;j<6;++j)
        mButton[Name+j]->setToolTip(mShow.playing?std::string(doors[mLine][j].name)+(mShow.crew[j].out?" · click to come back in":" · click to sit out"):
            std::string(titles[doors[mLine][j].id])+" · drag up or right-click to pin · scroll to change the crew");
    mButton[Beat]->setToolTip(std::string(mShow.playing?"Stop the beat":"Drop the beat · click a name to sit someone out"));
}

void Hud::act(S32 id)
{
    if(!getVisible() || id<0 || id>=Count)return;
    if(id>=Local && id<=Social){board(id-Local);return;}
    if(id==Talk)
    {
        if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");
        return;
    }
    if(id==Find){tool(Search);return;}
    if(id==Close)
    {
        if(mDrag==Drag::Spray || mDrag==Drag::Sample || mDrag==Drag::Can){cancel();return;}
        if(mMode==Mode::Picker)page(mBinding<0?Mode::Paint:Mode::MapTags);
        else page(mMode==Mode::PlaceTag?Mode::Paint:Mode::Home);
        playSignature("close");return;
    }
    if(mMode==Mode::Picker)
    {
        if(!canPin(id))return;
        if(mBinding<0){mDraftTool=id;page(Mode::Paint);}
        else {mMap[mBinding]=id;save();page(Mode::MapTags);}
        playSignature("stamp");return;
    }
    if(id>=Name && id<Name+6)
    {
        if(!mShow.playing){act(doors[mLine][id-Name].id);return;}
        mShow.sitOut(id-Name);names();return;
    }
    if(id==Beat)
    {
        if(mShow.playing)mShow.stop(true);
        else {mShow.drop();tip("Click a name to sit them out");}
        names();return;
    }
    if(id==Motion || id==Sounds)
    {
        const char* key=id==Sounds?"AeloGraffitiSounds":"AeloGraffitiMotion";
        const bool on=!gSavedSettings.getBOOL(key);
        gSavedSettings.setBOOL(key,on);playSignature(on?"on":"off");return;
    }
    if(id==Palette)
    {
        mPalette=(mPalette+1)%S32(std::size(palette));mPen=palette[mPalette][0];save();playSignature("peel");
        burst(mBox[Palette],10);mShow.nudge();
        tip(std::string(titles[Ink+palette[mPalette][0]])+" with "+titles[Ink+palette[mPalette][1]]);
        return;
    }
    if(id==World)
    {
        page(Mode::World);mCan.v+=9.f;playSignature("shake");tip("Hold and paint anywhere");return;
    }
    if(id==LeftCar || id==RightCar)
    {
        if(mMode!=Mode::Home || mRide<1.f)return;
        mEnd=2*mLine+(id-LeftCar);
        mDraft=mMurals[mEnd];mWord=0;mCount=0;mWordReveal=1.f;
        for(const auto& path:mDraft)mCount+=S32(path.points.size());
        page(Mode::Mural);playSignature("shake");return;
    }
    if(mMode==Mode::Mural && id==Word)
    {
        const auto& mark=wordmark(mWord);
        S32 added=0;
        for(const auto& path:mark)added+=S32(path.points.size());
        if(mCount+added>limit || mDraft.size()+mark.size()>64)return tip("Undo a stroke or clear the page");
        mWordReveal=mMotion && mDraft.empty()?0.f:1.f;
        for(const auto& path:mark)mDraft.push_back({(mPen+path.pen)%6,path.points});
        mCount+=added;mWord=(mWord+1)%3;
        playSignature("stamp");return;
    }
    if(mMode==Mode::Mural && (id==Restore || id==Coat))
    {
        if(id==Coat && mDraft.empty())return tip("Draw something, add a word or pick a stamp first");
        if(mUser.isNull() || mUser!=gAgentID)return tip("Sign in to save this painting");
        if(id==Restore)mMurals[mEnd].clear();else mMurals[mEnd]=mDraft;
        mDry[mEnd]=mMotion && id==Coat?0.f:1.f;
        save();page(Mode::Home);
        burst(mBox[LeftCar+mEnd%2],16);
        playSignature(id==Restore?"off":"spray");
        tip(id==Restore?"The wall is as it was":std::string("Saved on the ")+(mEnd%2?"right":"left")+" of the "+lines[mLine]+" wall");
        return;
    }
    if(id==Lab)
    {
        mDraft=mTag;mDraftTool=mTool;mCount=0;mWordReveal=1.f;
        for(const auto& line:mDraft)mCount+=S32(line.points.size());
        page(Mode::Paint);playSignature("open");return;
    }
    if(id==Gestures || id==Assign)
    {
        page(id==Gestures || mMode==Mode::MapTags?Mode::Draw:Mode::MapTags);
        playSignature("open");return;
    }
    if(id>=Loop && id<=Check)
    {
        const S32 action=mMap[id-Loop];
        if(mMode==Mode::Pin){bindTag(id-Loop);return;}
        if(mMode==Mode::MapTags)
        {
            mBinding=id-Loop;page(Mode::Picker);playSignature("open");
        }
        else tool(action);
        return;
    }
    if(id>=Ink && id<Ink+6){mPen=id-Ink;playSignature("focus");return;}
    if(id==Action){mBinding=-1;page(Mode::Picker);playSignature("open");return;}
    if(id==Stamp)
    {
        const auto& sign=stamp(mStamp);
        if(mCount+S32(sign.points.size())>limit || mDraft.size()>=64)return tip("Undo a stroke or clear the page");
        mWordReveal=1.f;mDraft.push_back({mPen,sign.points});mStamp=(mStamp+1)%3;
        mCount+=S32(sign.points.size());
        burst(mBoard);playSignature("stamp");return;
    }
    if(id==Undo)
    {
        mWordReveal=1.f;
        if(!mDraft.empty()){mCount-=S32(mDraft.back().points.size());mDraft.pop_back();playSignature("off");}
        return;
    }
    if(id==Clear)
    {
        if(mMode==Mode::World)mSprayed.wipe(mNow);
        else {mDraft.clear();mCount=0;}
        playSignature("off");return;
    }
    if(id==Remove){mTag.clear();save();page(Mode::Home);playSignature("off");return;}
    if(id==Stick)
    {
        if(mDraft.empty())return tip("Draw a sticker or add a stamp first");
        page(Mode::PlaceTag);playSignature("peel");return;
    }
    if(id==Custom){if(!mTag.empty())tool(mTool);return;}
    // The signs at the top answer in their own way.
    if(id==Profile || id==Wallet || id==Place)
    {
        if(mMode==Mode::Home || mMode==Mode::World)
        {
            playSignature(id==Profile?"peel":id==Wallet?"on":"stamp");
            if(id==Profile)mNod.v+=2.4f;
            else if(id==Place)mSign.v+=2.6f;
            else if(mMotion)mShow.bits.drops(F32(mPoster.getCenterX()),F32(mPoster.getCenterY()),inks[Yellow],14,200.f);
            tool(id,true);return;
        }
    }
    if((id==Horn || id==Tools || id==Alerts) && (mMode==Mode::Home || mMode==Mode::World))
    {
        const S32 at=id==Horn?1:id==Tools?2:3;
        constexpr S32 tints[]={Cyan,Pink,Orange,Purple,Yellow};
        mCap[at].v+=16.f;
        if(mMotion)mShow.bits.mist(F32(mBox[id].getCenterX()),F32(mBox[id].getCenterY()),inks[tints[at]],16,0.f,0.f,70.f);
        playSignature("spray");
        if(id==Tools)page(Mode::Menu);
        else tool(id==Horn?Volume:id,true);
        return;
    }
    tool(id);
}

// ---- drawing on the canvas ----
void Hud::addPoint(S32 x,S32 y)
{
    if(mDraft.empty() || mCount>=limit || mBoard.isEmpty())return;
    const Point p{llclamp((x-mBoard.mLeft)*264/mBoard.getWidth(),11,253),
                  llclamp((mBoard.mTop-y)*132/mBoard.getHeight(),11,121)};
    auto& list=mDraft.back().points;
    if(!list.empty() && std::abs(list.back().x-p.x)+std::abs(list.back().y-p.y)<3)return;
    list.push_back(p);++mCount;
}

void Hud::recognize()
{
    if(mDraft.empty() || mDraft.back().points.empty())return;
    const auto& pts=mDraft.back().points;
    S32 left=264,right=0,top=132,bottom=0,turns=0,dir=0;
    Point pivot=pts.front(),last=pivot;
    F32 length=0;
    for(const auto& p:pts)
    {
        left=llmin(left,p.x);right=llmax(right,p.x);top=llmin(top,p.y);
        if(p.y>bottom){bottom=p.y;last=p;}
        const S32 dy=p.y-pivot.y;
        if(std::abs(dy)>=12 && (dy>0?1:-1)!=dir)
        {
            if(dir!=0)++turns;
            dir=dy>0?1:-1;
            pivot=p;
        }
        if((dir>0 && p.y>pivot.y) || (dir<0 && p.y<pivot.y))pivot=p;
    }
    const auto distance=[](const Point& a,const Point& b){return std::hypot(F32(a.x-b.x),F32(a.y-b.y));};
    for(size_t i=1;i<pts.size();++i)length+=distance(pts[i-1],pts[i]);
    const auto a=pts.front(),b=pts.back();
    const S32 span=llmax(right-left,bottom-top);
    S32 shape=-1;
    if(right-left>=22 && bottom-top>=19)
    {
        if(distance(a,b)<span*.42f && length>2.25f*span && length<4.6f*span)shape=0;
        else if(turns>=2 && turns<=6 && length>span*1.22f)shape=1;
        else if(a.y+10<bottom && b.y+18<bottom && last.x>a.x+4 && last.x<b.x-12 && turns==1)shape=2;
    }
    if(shape<0){tip("Try a circle, a zigzag or a check mark");return;}
    const S32 action=mMap[shape];mLastTag=action;mFlight=mMotion?0.f:1.f;
    mOrigin.set(F32(mBoard.getCenterX()),F32(mBoard.getCenterY()));
    burst(mBoard,18);tool(action);
}

void Hud::bindTag(S32 index)
{
    if(index<0 || index>=3 || !canPin(mPin) || mUser.isNull() || mUser!=gAgentID)return;
    mMap[index]=mPin;save();page(Mode::Home);
    tip(std::string(titles[Loop+index])+" now opens "+titles[mPin]);
    burst(mBox[Gestures]);playSignature("stamp");
}

// The tool whose creature or name is there, or -1. During the beat the names are the mixing desk.
S32 Hud::doorAt(S32 x,S32 y) const
{
    if(mMode==Mode::Home && mRide>=1.f)for(S32 j=0;j<6;++j)
    {
        const S32 id=doors[mLine][j].id;
        if(mBox[id].pointInRect(x,y) || (!mShow.playing && mBox[Name+j].pointInRect(x,y)))return id;
    }
    return -1;
}
// Who on the wall is under the pointer or has the focus, or -1.
S32 Hud::seatHot() const
{
    if(mHover>=0 && (mMode==Mode::Home || mMode==Mode::World) && mRide>=1.f)
        for(S32 j=0;j<6;++j)if(mHover==Name+j || mHover==doors[mLine][j].id)return j;
    return -1;
}

// One stroke of the can on the screen, a dab every few units.
void Hud::spraying(S32 x,S32 y)
{
    const LLVector2 to{F32(x),F32(y)};
    const auto way=to-mDab;
    const F32 length=way.length();
    const S32 n=llclamp(S32(length/6.f),0,60);
    for(S32 i=1;i<=n;++i)
    {
        const LLVector2 at=mDab+way*(F32(i)/n);
        mSprayed.at(at.mV[VX],at.mV[VY],mPen,mNow);
        if(mShow.bits.dice(0.f,1.f)<.05f)mShow.run(at.mV[VX],at.mV[VY],colors[mPen],mShow.bits.dice(24.f,80.f));
    }
    if(n)mDab=to;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mMode==Mode::Home && mRide<1.f && LLRect(mCar[0].mLeft,mFloor,mCar[1].mRight,mCar[0].mTop).pointInRect(x,y))return true;
    const S32 door=doorAt(x,y);
    if(door>=0)
    {
        // A click opens the tool at once. Pulling its creature off the wall
        // lets the player put it on any of the three spray shortcuts.
        mPin=door;mDrag=Drag::Sample;mMoved=false;mAim=-1;mFan=mMotion?0.f:1.f;
    }
    else if(mMode==Mode::Home && mBox[Gestures].pointInRect(x,y))
    {
        mDrag=Drag::Spray;mMoved=false;mAim=-1;mFan=mMotion?0.f:1.f;
        mButton[Gestures]->setFocus(true);
        playSignature("shake");
    }
    else if(mMode==Mode::PlaceTag && !mBox[Close].pointInRect(x,y))mDrag=Drag::Drop;
    else if(mMode==Mode::World)
    {
        for(S32 i=0;i<Count;++i)if(mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return LLPanel::handleMouseDown(x,y,mask) || true;
        mDrag=Drag::Can;mDab.set(F32(x),F32(y));mHintUntil=0.;
        mSprayed.at(F32(x),F32(y),mPen,mNow);mHiss=0.;
    }
    else if((mMode==Mode::Paint || mMode==Mode::Draw || mMode==Mode::Mural) && mBoard.pointInRect(x,y))
    {
        mWordReveal=1.f;
        if(mMode==Mode::Draw){mDraft.clear();mCount=0;}
        if(mCount>=limit || mDraft.size()>=64){tip("Undo a stroke or clear the page");return true;}
        mDraft.push_back({mPen,{}});addPoint(x,y);
        mDrag=mMode==Mode::Draw?Drag::Trace:Drag::Pen;
        playSignature("spray");
    }
    else if(!overlayOpen() && !mTag.empty() && mBox[Custom].pointInRect(x,y))
    {
        mDrag=Drag::Move;mMoved=false;
        mOffset={x-mBox[Custom].getCenterX(),y-mBox[Custom].getCenterY()};
    }
    else
    {
        if(overlayOpen() && mMode!=Mode::PlaceTag && !mWork.pointInRect(x,y) && !mBox[Close].pointInRect(x,y)){act(Close);return true;}
        return LLPanel::handleMouseDown(x,y,mask) || overlayOpen();
    }
    mStart=mCursor=mMouse=Point{x,y};AurexaAudio::reserveSignatureClick();
    gFocusMgr.setMouseCapture(this);return true;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(x!=mMouse.x || y!=mMouse.y || mDrag!=Drag::Idle)mCursor=mMouse=Point{x,y};
    if(mDrag==Drag::Idle)return LLPanel::handleHover(x,y,mask) || overlayOpen();
    if(mDrag==Drag::Spray || mDrag==Drag::Sample){aim(x,y);gViewerWindow->setCursor(UI_CURSOR_HAND);return true;}
    if(mDrag==Drag::Can)spraying(x,y);
    if(mDrag==Drag::Trace || mDrag==Drag::Pen)addPoint(x,y);
    if(mDrag==Drag::Move && std::abs(x-mStart.x)+std::abs(y-mStart.y)>5)mMoved=true;
    return true;
}
void Hud::commitTag(S32 x,S32 y,bool replace)
{
    const auto box=position(x,y);
    if(replace){mTag=mDraft;mTool=mDraftTool;}
    mX=F32(box.getCenterX())/llmax(1,mW);
    mY=F32(box.getCenterY())/llmax(1,mH);
    save();page(Mode::Home);
    burst(box,16);playSignature("stamp");
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    const Drag drag=mDrag;
    if(drag==Drag::Idle)return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
    handleHover(x,y,mask);
    const S32 target=mAim;
    cancel();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(drag==Drag::Can)return true;
    if(drag==Drag::Sample)
    {
        if(!mMoved && doorAt(x,y)==mPin)
        {
            const AeloAppearance::ScopedWindowOrigin origin(mButton[mPin]->calcScreenRect());
            act(mPin);
        }
        else if(mMoved && target>=0)bindTag(target);
        return true;
    }
    if(drag==Drag::Spray)
    {
        if(!mMoved){act(Gestures);return true;}
        if(target<0){playSignature("close");return true;}
        mLastTag=mMap[target];mFlight=mMotion?0.f:1.f;
        mDraft=stencil(target);
        const auto source=sprayCard(target);
        mOrigin.set(F32(source.getCenterX()),F32(source.getCenterY()));
        burst(source);
        const AeloAppearance::ScopedWindowOrigin origin(mButton[Gestures]->calcScreenRect());
        tool(mLastTag);return true;
    }
    if(drag==Drag::Trace)recognize();
    else if(drag==Drag::Drop || drag==Drag::Move)
    {
        if(drag==Drag::Move && !mMoved){act(Custom);return true;}
        const bool drop=drag==Drag::Drop;
        commitTag(x-(drop?0:mOffset.x),y-(drop?0:mOffset.y),drop);
    }
    return true;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDrag==Drag::Sample){cancel();return true;}
    if(overlayOpen()){act(Close);return true;}
    if(mBox[Talk].pointInRect(x,y)){LLFloaterReg::showInstance("chat_voice");return true;}
    if(!mTag.empty() && mBox[Custom].pointInRect(x,y)){act(Lab);return true;}
    if(mBox[Gestures].pointInRect(x,y)){act(Assign);return true;}
    S32 door=doorAt(x,y);
    if(door<0 && mRide>=1.f)for(S32 j=0;j<6;++j)if(mBox[Name+j].pointInRect(x,y))door=doors[mLine][j].id;
    if(door>=0)
    {
        mPin=door;page(Mode::Pin);playSignature("open");return true;
    }
    return LLPanel::handleRightMouseDown(x,y,mask);
}
bool Hud::key(KEY key,MASK mask,bool repeated)
{
    if(key==KEY_ESCAPE && (overlayOpen() || mDrag!=Drag::Idle))
    {
        if(!repeated)act(Close);
        return true;
    }
    if(mMode==Mode::PlaceTag && mask==MASK_NONE)
    {
        if(key==KEY_RETURN && !repeated)
        {
            commitTag(mCursor.x,mCursor.y,true);
            return true;
        }
        if(key==KEY_LEFT || key==KEY_RIGHT || key==KEY_DOWN || key==KEY_UP)
        {
            const auto box=position(mCursor.x+(key==KEY_LEFT?-16:key==KEY_RIGHT?16:0),
                                    mCursor.y+(key==KEY_DOWN?-16:key==KEY_UP?16:0));
            mCursor={box.getCenterX(),box.getCenterY()};return true;
        }
    }
    return false;
}

// The fan has a dead zone over its handle. A stroke can continue beyond a
// card without losing the selection. Return to the handle to safely cancel.
LLRect Hud::sprayCard(S32 index) const
{
    const S32 step=llclamp((mW-24)/3,12,132);
    const S32 anchor=mDrag==Drag::Sample?mBox[mPin].getCenterX():mBox[Gestures].getCenterX();
    const S32 cx=llclamp(anchor,step*3/2+10,llmax(step*3/2+10,mW-step*3/2-10));
    if(mDrag==Drag::Sample)return centered(cx+(index-1)*step,llmin(mH-76,mFloor+70),step-12,74);
    return centered(cx+(index-1)*step,llmin(mH-40,mFloor+(index==1?100:46)),step-12,74);
}

void Hud::aim(S32 x,S32 y)
{
    const bool sample=mDrag==Drag::Sample;
    if(!mMoved && (sample?y-mStart.y:std::abs(x-mStart.x)+std::abs(y-mStart.y))<8)return;
    if(!mMoved && sample){mFan=mMotion?0.f:1.f;mHintUntil=0.;playSignature("peel");}
    mMoved=true;
    S32 selected=-1;
    if(sample)
    {
        // Rebinding is persistent. Only commit an exact drop, never the
        // extended flick hit area used for launching a saved shortcut.
        for(S32 i=0;i<3;++i)if(sprayCard(i).pointInRect(x,y))selected=i;
    }
    else if(y>=mBox[Gestures].mTop+14 && x>=0 && x<mW && y<mH)
    {
        F32 closest=2.f;
        for(S32 i=0;i<3;++i)
        {
            const auto card=sprayCard(i);
            const F32 dx=F32(x-card.getCenterX())/card.getWidth(),dy=.4f*F32(y-card.getCenterY())/card.getHeight();
            const F32 score=dx*dx+dy*dy;
            if(score<closest){selected=i;closest=score;}
        }
    }
    if(selected!=mAim && selected>=0){burst(sprayCard(selected),8);playSignature("focus");}
    mAim=selected;
}

// ---- every frame ----
void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool awake=gFocusMgr.getAppHasFocus();
    const F32 dt=awake && mNow>0.?llclamp(F32(now-mNow),0.f,.1f):0.f;
    mNow=now;
    const bool changed=mW!=getRect().getWidth() || mH!=getRect().getHeight();
    if(!awake || changed || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())
    {
        cancel();stopVoice();
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk])stopVoice();
    mW=getRect().getWidth();mH=getRect().getHeight();
    mMotion=gSavedSettings.getBOOL("AeloGraffitiMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    mShow.motion=mMotion;
    if(fresh || mUser!=gAgentID)
    {
        cancel();stopVoice();mMode=Mode::Home;mUser=gAgentID;mClock=0.f;mRefresh=0.;
        mDraft.clear();mSprayed.clear();load();mLastTag=-1;mPop=1.f;mWheelUntil=0.;
        mSince=mMotion?0.f:9.f;
        mShow.begin(mLine,now);names();
        if(mMotion)playSignature("arrive");
    }
    if(now>=mRefresh)
    {
        LLAvatarName who;
        mName=LLAvatarNameCache::get(gAgentID,&who)?who.getDisplayName():"My profile";
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        LLSD args;args["datetime"]=S32(time_corrected());
        mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mTime,args);
        // Everybody within a shout, unless names or places are hidden.
        mPeople=-1;
        if(gAgent.getRegion() && !AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("shownames"))
        {
            uuid_vec_t people;
            LLWorld::getInstance()->getAvatars(&people,nullptr,gAgent.getPositionGlobal(),100.f);
            mPeople=0;
            for(const auto& person:people)if(person!=gAgentID)++mPeople;
        }
        mRefresh=now+.5;
    }
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(forward.mV[0],forward.mV[1])/DEG,
                                         mMotion && !fresh?1.f-std::exp(-dt*16.f):1.f);
    if(mMotion)
    {
        mClock+=dt;
        auto* voice=LLVoiceClient::getInstance();
        const F32 level=awake && voice && voice->getUserPTTState() && voice->voiceEnabled() && gAgentID.notNull()?
            voice->getCurrentPower(gAgentID):0.f;
        const F32 signal=std::isfinite(level)?llclamp(4.f*level,0.f,1.f):0.f;
        mLevel+=(signal-mLevel)*(1.f-std::exp(-(signal>mLevel?34.f:9.f)*dt));
    }
    else mLevel=0.f;
    mSince=llmin(9.f,mSince+dt);
    mWordReveal=mMotion?llmin(1.f,mWordReveal+dt*1.1f):1.f;
    for(auto& dry:mDry)dry=mMotion?llmin(1.f,dry+dt*.67f):1.f;
    mRide=mMotion?llmin(1.f,mRide+dt*1.2f):1.f;
    mPop=mMotion?llmin(1.f,mPop+dt*2.6f):1.f;
    mFan=mMotion?llmin(1.f,mFan+dt*5.f):1.f;
    mFlight=mMotion?llmin(1.f,mFlight+dt*2.6f):1.f;
    if(fresh){mTop.reset();mLow.reset();mPlace.reset();mTop.until=mLow.until=now+4.;}
    rest(mouse,covered,awake,now,dt);
    layout();
    S32 hover=-1;
    for(S32 i=0;i<Count;++i)
    {
        const bool hit=mButton[i]->getVisible() && !covered && awake && mDrag!=Drag::Spray && mDrag!=Drag::Can &&
            (mDrag==Drag::Sample?i==mPin:mBox[i].pointInRect(mouse.mX,mouse.mY) || mButton[i]->hasFocus());
        if(hit)hover=i;
        mHeat[i]+=((hit?1.f:0.f)-mHeat[i])*(mMotion?1.f-std::exp(-18.f*dt):1.f);
    }
    if(mouse.mX!=mMouseX || mouse.mY!=mMouseY){mStirred=now;mMouseX=mouse.mX;mMouseY=mouse.mY;}
    if(hover!=mHover)
    {
        mHover=hover;
        if(hover>=0 && mDrag==Drag::Idle && (mMode==Mode::Home || mMode==Mode::World))
        {
            const S32 seat=seatHot();
            if(seat>=0)mShow.wake(seat,!mShow.playing,.4f);
            if(seat>=0 || hover==Beat || hover==World || hover==Palette || hover==Lab || hover==Profile || hover==Horn || hover==Tools || hover==Alerts)
                playSignature("focus");
            if(hover==World)mCan.v+=2.6f;
        }
    }
    // Springs that belong to a sign follow the pointer.
    for(S32 i=0;i<5;++i)
    {
        const S32 id=i==0?Talk:i==1?Horn:i==2?Tools:Alerts;
        mCap[i].to=i==4?(mTuning?1.f:0.f):mHeat[id]>.5f?1.f:0.f;
        mCap[i].step(dt,mMotion);
    }
    mTuning=false;
    mNod.to=mHeat[Profile]>.5f?.05f:0.f;mNod.step(dt,mMotion);
    mSign.to=mHeat[Place]>.5f?.012f:0.f;mSign.step(dt,mMotion);
    mCan.to=0.f;mCan.step(dt,mMotion);
    const S32 hot=mDrag==Drag::Sample?-1:seatHot();
    mShow.step(mStand,now,dt,hot,mHover==Beat,F32(mouse.mX),F32(mouse.mY),mStirred);
    if(mDrag==Drag::Can)
    {
        // The can hisses for as long as it is held.
        mCursor={mouse.mX,mouse.mY};
        mSprayed.at(F32(mouse.mX)+mShow.bits.dice(-3.f,3.f),F32(mouse.mY)+mShow.bits.dice(-3.f,3.f),mPen,now);
        if(now>=mHiss){mHiss=now+.36;playSignature("spray");}
        if(mMotion)mShow.bits.mist(F32(mouse.mX),F32(mouse.mY),colors[mPen],1,0.f,0.f,46.f);
    }
    mSprayed.step(now,dt,mMode==Mode::World && !mSprayed.empty(),mMotion);
    S32 door=-1;
    if(!overlayOpen() && hot>=0 && !mShow.playing && mLow>.8f)door=doors[mLine][hot].id;
    mNote.step(door,dt,mMotion);
}
// The wall comes up when you walk up to it.
void Hud::rest(const LLCoordGL& mouse,bool covered,bool awake,F64 now,F32 dt)
{
    const S32 x=mouse.mX,y=mouse.mY;
    const bool here=awake && !covered;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mDrag!=Drag::Idle;
    const LLRect wall(mCar[0].mLeft,mFloor-ll_round(mStand.sink),llmax(mCar[1].mRight,mBox[Local].mRight),0);
    const bool out=mLow>.5f;
    const bool top=here && (y>=mH-(mTop>.5f?112:6) || SignatureRest::near_(mHead,x,y,14));
    const bool low=here && (SignatureRest::near_(wall,x,y,out?24:14) || (y>=0 && y<5));
    mTop.step(top,keep || mVoice || mTuning,now,dt,mMotion);
    if(mLow.step(low,keep || mRide<1.f || mShow.playing || mSince<4.f,now,dt,mMotion,1.6f))playSignature("wake");
    if(mPlace.step(now,dt) && !overlayOpen() && mSince>1.f)playSignature("spray");
}

void Hud::draw()
{
    if(!getVisible() || mW<=0 || mH<=0)return;
    if(mMode==Mode::Home || mMode==Mode::PlaceTag || mMode==Mode::World)
    {
        mSprayed.draw(colors);
        if(mMode==Mode::Home)arrivalName();
        station();wall();
        if(mMode==Mode::Home){placed();doorNote();quickTags();}
    }
    else book();
    mShow.bits.draw(1.f);
    hints();
    LLPanel::draw();
}
}
#include "llaelograffitipanels.inc"
