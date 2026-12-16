// SPDX-License-Identifier: LGPL-2.1-only
// Night Line. Three local tool sets ride the same illustrated cars.
namespace Graffiti
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using WildCard::label;
using WildCard::plate;
using AurexaProfileDraw::mix;
using Icon=AeloIcons::Icon;
using Launch=std::function<bool(const std::string&,bool)>;
enum Item : S32
{
    Bag, Fits, Crew, Chat, Photo, Sky, Place, Profile, Gestures, Tools,
    Wallet, Talk, Alerts, Palette, Lab, Inbox, Custom, Close,
    Ink, Action=Ink+6, Stamp, Undo, Clear, Stick, Remove,
    Loop, Bolt, Check, Assign, Sounds, Motion, Options, Themes, Search, Map, Volume,
    Studio, Weather, Session, Graphics, Stickers, Local, Create, Social,
    LeftCar, RightCar, Word, Restore, Coat, Find, Count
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
    "Circle","Zigzag","Check","Edit tags","Sounds","Motion","Settings","Themes","Search","World map","Volume",
    "Photo Studio","Weather","Shared photo session","Graphics","Stickers","A Local","B Studio","C Social",
    "Paint the left train car","Paint the right train car","Word","Original","Spray on","Search places and tools"
};
static_assert(std::size(titles)==Count);
const auto black=rgb(0x101d31),milk=rgb(0xfff3d6);
const LLColor4 signals[]={rgb(0xff9438),rgb(0x8ce7fa),rgb(0xff6255)};
constexpr const char* lines[]={"Local","Studio","Social"};
struct Door {S32 id;Icon icon;const char* name;};
constexpr Door trains[][6]={
    {{Bag,Icon::Folder,"Items"},{Fits,Icon::Outfit,"Outfits"},{Chat,Icon::Chat,"Chat"},
     {Crew,Icon::People,"People"},{Photo,Icon::Photo,"Photo"},{Sky,Icon::Sky,"Sky"}},
    {{Photo,Icon::Photo,"Photo"},{Sky,Icon::Sky,"Sky"},{Weather,Icon::Weather,"Weather"},
     {Studio,Icon::SmartCamera,"Studio"},{Session,Icon::PhotoSession,"Session"},{Graphics,Icon::Sliders,"Graphics"}},
    {{Chat,Icon::Chat,"Chat"},{Crew,Icon::People,"People"},{Stickers,Icon::Stickers,"Stickers"},
     {Session,Icon::PhotoSession,"Session"},{Search,Icon::Search,"Search"},{Volume,Icon::Speaker,"Volume"}}
};
const LLColor4 colors[]={rgb(0xd9ff1b),rgb(0xff267b),rgb(0x22efff),rgb(0xffa22b),rgb(0xbc84ff),milk};
constexpr S32 palette[][2]={{0,1},{2,4},{3,1}};
enum class Mode { Home, Menu, Paint, PlaceTag, Draw, MapTags, Picker, Pin, Mural };
enum class Drag { Idle, Pen, Trace, Move, Drop, Spray, Sample };
struct Point { S32 x,y; };
struct Stroke { S32 pen;std::vector<Point> points; };
using Sketch=std::vector<Stroke>;
constexpr S32 limit=480;
constexpr char fileKey[]="AeloGraffitiStudio";

// A short, dry brush edge. Both colours share the same shear, leaving a
// solid reading area even when the second print is offset underneath.
void tape(const LLRect& r,const LLColor4& ink,const LLColor4& offset,S32 rise=2,F32 fill=1.f)
{
    if(r.isEmpty() || fill<=0.f)return;
    const F32 left=F32(r.mLeft),width=r.getWidth()*WildCard::unit(fill),height=F32(r.getHeight());
    const F32 cut=llmin(width*.1f,llmin(6.f,height*.16f));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 layer=0;layer<2;++layer)
    {
        if(!layer && offset.mV[3]<=0.f)continue;
        gGL.color4fv(layer?ink.mV:offset.mV);
        const F32 x=left+(layer?0.f:2.f),y=r.mBottom-(layer?0.f:3.f)-.5f*rise;
        const auto point=[&](F32 dx,F32 dy){gGL.vertex2f(x+dx,y+dy+rise*dx/width);};
        const auto edge=[&](F32 ax,F32 ay,F32 bx,F32 by)
        {
            point(width*.5f,height*.5f);point(ax,ay);point(bx,by);
        };
        edge(0,0,width-cut,0);
        edge(width-cut,0,width-1,height*.42f);
        edge(width-1,height*.42f,width-cut*.65f,height*.47f);
        edge(width-cut*.65f,height*.47f,width,height);
        edge(width,height,cut,height);
        edge(cut,height,0,height*.64f);
        edge(0,height*.64f,cut*.75f,height*.61f);
        edge(cut*.75f,height*.61f,0,0);
    }
    gGL.end();gGL.color4f(1,1,1,1);
}

// The cards and the drawing lesson use exactly the same stencil paths.
const Sketch& stencil(S32 shape)
{
    static const Sketch signs[]={
        {{0,{{129,12},{165,15},{190,33},{204,61},{198,88},{175,109},{137,120},
            {98,116},{69,99},{58,71},{64,46},{86,25},{118,12},{148,14}}}},
        {{1,{{46,30},{203,16},{75,73},{212,60},{98,118}}}},
        {{2,{{42,65},{81,104},{106,117},{124,87},{158,55},{218,14}}}}
    };
    return signs[shape];
}

// Chisel-tip letter paths. Stamps and hand-drawn strokes use one editable
// format, so a word can be combined with freehand marks and undone in pieces.
const Sketch& wordmark(S32 index)
{
    static const Sketch words[]={
        {{0,{{20,40},{48,28},{25,96},{81,80}}}, // L
         {1,{{101,32},{80,43},{67,76},{75,91},{95,83},{118,47},{115,31},{97,36}}},
         {2,{{126,37},{140,82},{186,19}}},
         {0,{{242,16},{197,26},{176,77},{223,61}}},
         {1,{{181,53},{221,39}}},
         {2,{{15,116},{118,94},{95,109},{230,81},{216,97},{250,73}}}},
        {{2,{{22,101},{87,25},{74,96}}},
         {0,{{19,80},{105,56}}},
         {1,{{94,89},{129,23},{172,16},{156,42},{117,53},{155,84}}},
         {2,{{169,35},{246,14},{233,27}}},
         {0,{{214,21},{179,77}}},
         {1,{{39,113},{206,78},{190,95},{241,70}}}},
        {{1,{{40,31},{80,63},{132,16},{80,63},{56,106}}},
         {2,{{168,31},{131,42},{114,72},{123,87},{163,76},{191,39},{183,23},{158,32}}},
         {0,{{213,57},{243,14},{219,28}}},{0,{{201,76}}},
         {1,{{103,110},{228,84},{214,100}}}}
    };
    return words[index];
}

// Project each original stroke into the same aspect ratio at both sizes.
// Three passes give every path a connected, die-cut edge without seams.
void printInk(const LLRect& r,const Sketch& strokes,F32 progress=1.f,Point* nozzle=nullptr)
{
    if(r.isEmpty() || strokes.empty() || progress<=0.f)return;
    // Reveal by distance, not sample count. A long straight line made with
    // one mouse movement should take as long as many small movements.
    const bool reveal=progress<1.f;
    F32 total=0.f;
    if(reveal)for(const auto& path:strokes)
    {
        total+=7.f;
        for(size_t j=1;j<path.points.size();++j)
        {
            const auto& a=path.points[j-1];const auto& b=path.points[j];
            total+=std::hypot(F32(b.x-a.x),F32(b.y-a.y));
        }
    }
    const F32 scale=llmin(r.getWidth()/264.f,r.getHeight()/132.f);
    if(scale<=0.f)return;
    const F32 x0=r.getCenterX()-132.f*scale,y0=r.getCenterY()+66.f*scale;
    const bool small=scale<.56f;
    const F32 cs=small?.5f:.8660254f,sn=small?.8660254f:.5f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 pass=0;pass<3;++pass)
    {
        F32 left=total*progress*scale;
        const F32 size=scale*(pass==0?10.f:pass==1?8.f:5.f);
        for(const auto& path:strokes)
        {
            const auto& color=pass==0?milk:pass==1?black:colors[path.pen];
            gGL.color4fv(color.mV);
            F32 ax=0,ay=0;
            bool first=true;
            for(const auto& p:path.points)
            {
                if(reveal && left<=0.f)break;
                F32 bx=x0+p.x*scale,by=y0-p.y*scale;
                if(reveal)
                {
                    const F32 dist=first?7.f*scale:std::hypot(bx-ax,by-ay);
                    if(!first && left<dist){bx=ax+(bx-ax)*left/dist;by=ay+(by-ay)*left/dist;}
                    left-=dist;
                }
                if(!first)
                {
                    const F32 k=size/llmax(.001f,std::hypot(bx-ax,by-ay));
                    const F32 u=(by-ay)*k,v=(ax-bx)*k;
                    gGL.vertex2f(ax+u,ay+v);gGL.vertex2f(bx+u,by+v);gGL.vertex2f(bx-u,by-v);
                    gGL.vertex2f(ax+u,ay+v);gGL.vertex2f(bx-u,by-v);gGL.vertex2f(ax-u,ay-v);
                }
                F32 u=size,v=0;
                for(S32 i=0;i<(small?6:12);++i)
                {
                    const F32 next=u*cs-v*sn;
                    gGL.vertex2f(bx,by);gGL.vertex2f(bx+u,by+v);
                    v=v*cs+u*sn;u=next;
                    gGL.vertex2f(bx+u,by+v);
                }
                ax=bx;ay=by;first=false;
            }
            if(nozzle && pass==2 && !first)*nozzle={ll_round(ax),ll_round(ay)};
            if(reveal && left<=0.f)break;
        }
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

class Hud final : public SignaturePanel
{
    Launch mRun;
    SignatureAtlas mRail{"aurexa/signature/graffiti-line.png"};
    LLRect mCar[2],mSwitch,mStand,mHead,mPass,mRadio,mCassette;
    SignatureRest::Part mTop,mLow;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    void rest(const LLCoordGL& mouse,bool covered,bool awake,F64 now,F32 dt);
    void mural();
    void doorNote();
    F32 mLevel=0.f,mReel=0.f,mEject=0.f;
    bool mTuning=false;
    S32 mLine=0,mOld=0,mFloor=120;
    F32 mRide=1.f,mArrival=1.f,mHeading=0.f,mMark=1.f;
    S32 mMarkedDoor=-1;
    F64 mWheelUntil=0.;
    bool mCompact=false;
    void station();
    void radio();
    void bindTag(S32 index);
    S32 doorAt(S32 x,S32 y) const;
    void platform();
    void carriage(S32 side,S32 route,S32 dx);
    void board(S32 route);
    static LLRect part(const LLRect& bounds,S32 x,S32 y,S32 w,S32 h)
    {
        const F32 k=bounds.getWidth()/368.f;
        return centered(bounds.mLeft+ll_round(x*k),bounds.mTop-ll_round(y*k),ll_round(w*k),ll_round(h*k));
    }
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{},mWork,mBoard;
    F32 mHeat[Count]{};
    LLUUID mUser;
    Mode mMode=Mode::Home;
    Drag mDrag=Drag::Idle;
    S32 mW=0,mH=0,mPen=1,mPalette=0,mStamp=0,mTool=Photo,mDraftTool=Photo;
    S32 mMap[3]={Bag,Sky,Fits};
    S32 mUnread=0,mHover=-1,mCount=0,mLastTag=-1,mBinding=-1,mAim=-1,mPin=Bag;
    Point mStart{},mMouse{},mCursor{},mOffset{},mBurst{},mOrigin{};
    F32 mX=.72f,mY=.35f,mClock=0,mFlight=0,mPop=1,mSpray=1,mFan=0;
    F64 mNow=0.,mRefresh=0.,mHintUntil=0.;
    bool mMotion=true,mVoice=false,mMoved=false;
    Sketch mTag,mDraft;
    Sketch mMurals[6];
    S32 mEnd=0,mWord=0;
    F32 mDry[6]{};
    F32 mWordReveal=1.f;
    void paintEnd(const LLRect& body,S32 route,S32 side);
    std::string mName,mHint;
    const LLColor4& paint()const{return colors[palette[mPalette][0]];}
    const LLColor4& alt()const{return colors[palette[mPalette][1]];}
    void tip(const std::string& msg){mHint=msg;mHintUntil=mNow+2.3;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    void cancel()
    {
        mDrag=Drag::Idle;mAim=-1;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void page(Mode mode)
    {
        cancel();stopVoice();mMode=mode;mHintUntil=0.;
        for(auto& value:mHeat)value=0.f;
        if(mode==Mode::Draw){mDraft.clear();mCount=0;}
        if(mMode==Mode::PlaceTag)mCursor={mW/2,mH/2};
        mPop=mMotion?0.f:1.f;
        layout();
        if(overlayOpen() && mode!=Mode::PlaceTag)mButton[Close]->setFocus(true);
        else if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
    }
    void burst(S32 x,S32 y){mSpray=mMotion?0.f:1.f;mBurst={x,y};}
    LLRect sprayCard(S32 index) const;
    void aim(S32 x,S32 y);
    void quickTags();
    void commitTag(S32 x,S32 y,bool replace);
    void save();
    void load();
    void layout();
    void act(S32 item);
    void addPoint(S32 x,S32 y);
    void recognize();
    void dialog();
    LLRect position(S32 x,S32 y) const;
    void tool(S32 id);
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
        mButton[Gestures]->setToolTip(std::string("Drag up to spray a shortcut · click to draw · right-click to assign"));
        mButton[Lab]->setToolTip(std::string("Tag Lab · draw your own clickable sticker"));
        mButton[LeftCar]->setToolTip(std::string("Paint this car · saved to the left mural on this line"));
        mButton[RightCar]->setToolTip(std::string("Paint this car · saved to the right mural on this line"));
        mButton[Word]->setToolTip(std::string("Add a hand-lettered word · LOVE, ART or YO!"));
        mButton[Restore]->setToolTip(std::string("Restore the original artwork on this car"));
        mButton[Coat]->setToolTip(std::string("Spray this design onto the train and save it on this account"));
        mButton[Themes]->setToolTip(std::string("Themes & appearance"));
        mButton[Talk]->setToolTip(std::string("Hold to talk · right-click for voice settings"));
        mButton[Tools]->setToolTip(std::string("Graffiti setup · shortcuts, settings, sound and motion"));
        mButton[Palette]->setToolTip(std::string("Switch paint colors for your spray shortcuts"));
        mButton[Place]->setToolTip(std::string("Open places and landmarks · scroll to switch lines"));
        mButton[Local]->setToolTip(std::string("Local · inventory, outfits, chat, people, photo and sky"));
        mButton[Create]->setToolTip(std::string("Studio · camera, lighting, weather, photo sessions and graphics"));
        mButton[Social]->setToolTip(std::string("Social · chat, friends, stickers, shared photos, search and volume"));
        for(const auto& line:trains)
            for(const auto& door:line)
                mButton[door.id]->setToolTip(std::string(titles[door.id])+" · drag up or right-click to pin · scroll to change lines");
    }
    void settings() override {page(Mode::Menu);playSignature("open");}
    S32 height() const override {return mFloor;}
    LLRect voiceBox() const override {return overlayOpen() || mTop<.06f?LLRect():mBox[Talk];}
    LLRect allToolsBox() const override {return overlayOpen() || mTop<.06f?LLRect():mCassette;}
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        const S32 y=box.mTop-23;
        const auto signal=signals[mLine];
        tape(LLRect(box.mLeft+12,y+14,box.mRight-49,y-12),milk,signal);
        AurexaProfileDraw::ellipse(centered(box.mLeft+31,y,21,21),black);
        label(std::string(1,char('A'+mLine)),box.mLeft+31,y,19,signal,1.f);
        label(title,box.mLeft+50,y,box.getWidth()-110,black,1.f,true);
        gl_rect_2d(LLRect(box.mLeft+16,box.mBottom+7,box.mRight-16,box.mBottom+5),signal);
    }
    bool overlayOpen() const override {return mMode!=Mode::Home || mDrag==Drag::Spray || (mDrag==Drag::Sample && mMoved);}
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void sleep() override
    {
        cancel();stopVoice();mMode=Mode::Home;mDraft.clear();mTag.clear();
        for(auto& art:mMurals)art.clear();
        mHover=-1;mName.clear();mUser.setNull();mNow=mRefresh=mHintUntil=0.;
        mLevel=mReel=mEject=0.f;mTuning=false;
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
        if(!overlayOpen() && clicks && (mCar[0].pointInRect(x,y) || mCar[1].pointInRect(x,y) ||
           mSwitch.pointInRect(x,y) || mBox[Place].pointInRect(x,y)))
        {
            // A trackpad continues to send wheel events after the fingers lift.
            // Consume its tail even while the doors are between platforms.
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
    mTag.clear();mTool=Photo;mX=.72f;mY=.35f;mPen=1;mStamp=0;
    mLine=mOld=llclamp(data["line"].asInteger(),0,2);mRide=1.f;
    mPalette=llclamp(data["palette"].asInteger(),0,2);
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

LLRect Hud::position(S32 x,S32 y) const
{
    const S32 width=llclamp(mW/9,90,144);
    const S32 pad=llmin(mW/2,width/2+12);
    const S32 cx=llclamp(x,pad,mW-pad);
    const S32 high=llmax(width/4,mH-(mW<592?130:76)-width/4);
    const S32 lo=llmin(high,mFloor+width/4+15);
    return centered(cx,llclamp(y,lo,high),width,width/2);
}

void Hud::board(S32 route)
{
    if(route==mLine || mMode!=Mode::Home || mDrag!=Drag::Idle)return;
    mOld=mLine;mLine=route;mRide=mArrival=mMotion?0.f:1.f;
    mMark=1.f;
    for(const Door& d:trains[mLine])mHeat[d.id]=0.f;
    save();layout();playSignature("shake");
}

void Hud::layout()
{
    const S32 w=mW,h=mH;
    for(auto& r:mBox)r=LLRect();
    if(mMode==Mode::Home || mMode==Mode::PlaceTag)
    {
        const bool slim=w<592,pass=w>=806;
        const S32 cx=w/2;
        // The pass and the boombox wait above the edge, the train stands small
        // on its track. Every box below is measured from these.
        const S32 top=h+ll_round((1.f-mTop)*94.f);
        const S32 sunk=ll_round((1.f-mLow)*150.f);
        // The ticket tears at the notification stub. The boombox has a
        // real handle and a cassette with its own fixed launcher target.
        mPass=pass?centered(128,top-42,232,68):centered(54,top-38,88,50);
        mBox[Profile]=pass?centered(49,top-42,68,55):centered(32,top-38,44,48);
        if(pass)mBox[Wallet]=centered(139,top-42,106,54);
        mBox[Alerts]=pass?centered(216,top-42,44,54):centered(76,top-38,44,48);
        mRadio=centered(w-111,top-40,202,68);
        const S32 rx=mRadio.getCenterX();
        mBox[Talk]=centered(rx-68,top-50,54,48);
        mBox[Themes]=centered(rx+68,top-50,54,48);
        mBox[Tools]=centered(rx,top-16,92,20);
        mCassette=centered(rx,top-50,76,42);
        const S32 left=mPass.mRight+6,right=mRadio.mLeft-6;
        const S32 loc=slim?cx:llclamp(cx,left+135,right-135);
        mHead=slim?centered(loc,h-106,192,54):centered(loc,h-38,270,76);
        mBox[Find]=slim?centered(mHead.mLeft+23,mHead.mTop-32,40,42):centered(mHead.mLeft+33,mHead.mTop-45,42,48);
        mBox[Place]=slim?centered(loc+20,mHead.mTop-32,146,42):centered(loc+25,mHead.mTop-45,210,52);

        mCompact=w<848;
        const bool stack=w<584;
        const S32 available=stack?llmin(w-28,llmax(0,h-188)*368/208):(w-(mCompact?26:272))/2;
        const S32 whole=llmax(2,llmin(368,available))&~1;
        const S32 car=ll_round(whole*SignatureRest::blend(.60f,1.f,mLow))&~1;
        const S32 ch=ll_round(car*104.f/368.f);
        for(S32 side=0;side<2;++side)
        {
            mCar[side]=centered(cx+(stack?0:(side*2-1)*car/2),8+ch/2+(stack?(1-side)*ch:0),car,ch);
            mBox[LeftCar+side]=part(mCar[side],side?288:80,49,110,82);
            for(S32 j=0;j<3;++j)
            {
                const S32 id=trains[mLine][side*3+j].id;
                mBox[id]=part(mCar[side],side?54+j*72:170+j*72,47,68,67);
            }
        }
        if(!mCompact)
        {
            mSwitch=centered(cx-whole-65,64-sunk,126,112);
            mStand=centered(cx+whole+65,64-sunk,116,112);
            for(S32 i=0;i<3;++i)mBox[Local+i]=centered(mSwitch.getCenterX(),mSwitch.mTop-23-i*31,112,30);
            mBox[Palette]=centered(mStand.mLeft+25,mStand.mTop-35,44,62);
            mBox[Lab]=centered(mStand.mLeft+80,mStand.mTop-35,66,62);
            mBox[Gestures]=centered(mStand.getCenterX(),mStand.mTop-87,110,40);
            mFloor=120;
        }
        else
        {
            const S32 step=llmin(90,(w-20)/6),base=mCar[0].mTop+20-sunk;
            mSwitch=centered(cx-step*3/2,base,step*3,36);
            constexpr S32 stops[]={Local,Create,Social,Palette,Lab,Gestures};
            for(S32 i=0;i<6;++i)mBox[stops[i]]=centered(cx+(2*i-5)*step/2,base,step-2,34);
            mFloor=8+ll_round(whole*104.f/368.f)*(stack?2:1)+39;
        }
        if(mMode==Mode::PlaceTag)mBox[Close]=centered(cx,mHead.mTop-45,116,36);
        else if(!mTag.empty())mBox[Custom]=position(ll_round(mX*w),ll_round(mY*h));
    }
    else
    {
        const bool picker=mMode==Mode::Picker,menu=mMode==Mode::Menu || picker,editor=mMode==Mode::Paint || mMode==Mode::Mural;
        const S32 wide=llmin(w-24,426),tall=llmin(h-24,picker?401:menu?354:editor?448:390);
        mWork=centered(w/2,h/2,wide,tall);
        const S32 l=mWork.mLeft+14,r=mWork.mRight-14,b=mWork.mBottom+15,t=mWork.mTop-16;
        mBox[Close]=centered(r-20,t-21,38,38);
        if(menu)
        {
            const S32 rows=picker?7:6,step=(t-b-48)/rows,col=(r-l)/3;
            const S32 count=picker?S32(std::size(actions)):S32(std::size(menuItems));
            for(S32 i=0;i<count;++i)
            {
                const S32 id=picker?actions[i]:menuItems[i];
                mBox[id]=centered(l+(i%3)*col+col/2,b+(rows-1-i/3)*step+step/2,col-8,step-7);
            }
        }
        else
        {
            const S32 top=t-54,lo=editor?b+147:b+101;
            const S32 width=llmin(r-l,2*(top-lo));
            mBoard=centered(w/2,(top+lo)/2,width,width/2);
            if(editor)
            {
                for(S32 i=0;i<6;++i)mBox[Ink+i]=centered(l+(2*i+1)*(r-l)/12,b+124,36,36);
                const S32 small=(r-l)/4,third=(r-l)/3;
                if(mMode==Mode::Mural)
                {
                    constexpr S32 ids[]={Word,Stamp,Undo,Clear};
                    for(S32 i=0;i<4;++i)mBox[ids[i]]=centered(l+i*small+small/2,b+77,small-6,39);
                    mBox[Restore]=centered(l+third/2,b+20,third-8,39);
                    mBox[Coat]=centered(r-third,b+20,2*third-8,39);
                }
                else
                {
                    mBox[Action]=centered(l+small,b+77,small*2-6,39);
                    mBox[Stamp]=centered(r-3*small/2,b+77,small-6,39);
                    mBox[Undo]=centered(r-small/2,b+77,small-6,39);
                    mBox[Clear]=centered(l+third/2,b+20,third-8,39);
                    if(!mTag.empty())mBox[Remove]=centered(w/2,b+20,third-8,39);
                    mBox[Stick]=centered(r-third/2,b+20,third-8,39);
                }
            }
            else
            {
                const S32 col=(r-l)/3;
                for(S32 i=0;i<3;++i)mBox[Loop+i]=centered(l+col*i+col/2,b+65,col-6,58);
                if(mMode!=Mode::Pin)mBox[Assign]=centered(w/2,b+15,176,32);
            }
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool transit=mMode==Mode::Home && mRide<1.f && (i<=Sky || i==Search || i==Volume ||
            i==LeftCar || i==RightCar || (i>=Studio && i<=Stickers));
        const bool show=!transit && !mBox[i].isEmpty() && (mMode!=Mode::PlaceTag || i==Close);
        if(show && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(show!=mButton[i]->getVisible())mButton[i]->setVisible(show);
    }
}

void Hud::tool(S32 id)
{
    if(id==Gestures){act(Gestures);return;}
    if(id==Tools){settings();return;}
    if((id==Bag || id==Fits || id==Place) && AurexaRLV::blocked("showinv"))return tip("Inventory is unavailable");
    if((id==Place || id==Map) && AurexaRLV::blocked("showloc"))return tip("Location is hidden");
    if(id==Map && AurexaRLV::blocked("showworldmap"))return tip("World map is unavailable");
    if((id==Crew || id==Profile) && AurexaRLV::blocked("shownames"))return tip("Names are hidden");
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
        if(!mRun(route,false))return tip("This tool is unavailable");
    }
    playSignature("select",id%6);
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
        if(mDrag==Drag::Spray || mDrag==Drag::Sample){cancel();return;}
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
    if(id==Motion || id==Sounds)
    {
        const char* key=id==Sounds?"AeloGraffitiSounds":"AeloGraffitiMotion";
        const bool on=!gSavedSettings.getBOOL(key);
        gSavedSettings.setBOOL(key,on);playSignature(on?"on":"off");return;
    }
    if(id==Palette)
    {
        mPalette=(mPalette+1)%3;save();playSignature("shake");
        burst(mBox[Palette].getCenterX(),mBox[Palette].getCenterY());
        tip(std::string("Spray paint · ")+titles[Ink+palette[mPalette][0]]+" + "+titles[Ink+palette[mPalette][1]]);
        return;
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
        if(mCount+added>limit || mDraft.size()+mark.size()>64)return tip("Undo a stroke or clear the canvas");
        mWordReveal=mMotion && mDraft.empty()?0.f:1.f;
        for(const auto& path:mark)mDraft.push_back({(mPen+path.pen)%6,path.points});
        mCount+=added;mWord=(mWord+1)%3;
        playSignature("stamp");return;
    }
    if(mMode==Mode::Mural && (id==Restore || id==Coat))
    {
        if(id==Coat && mDraft.empty())return tip("Draw a tag, add a word or pick a stamp first");
        if(mUser.isNull() || mUser!=gAgentID)return tip("Sign in to save this mural");
        if(id==Restore)mMurals[mEnd].clear();else mMurals[mEnd]=mDraft;
        mDry[mEnd]=mMotion && id==Coat?0.f:1.f;
        save();page(Mode::Home);
        const auto& face=mBox[LeftCar+mEnd%2];
        burst(face.getCenterX(),face.getCenterY());
        playSignature(id==Restore?"off":"spray");
        tip(id==Restore?"Original artwork restored":std::string("Saved on ")+lines[mLine]+(mEnd%2?" · right car":" · left car"));
        return;
    }
    if(id==Lab)
    {
        mDraft=mTag;mDraftTool=mTool;mCount=0;
        for(const auto& line:mDraft)mCount+=S32(line.points.size());
        page(Mode::Paint);playSignature("shake");return;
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
    if(id>=Ink && id<Ink+6){mPen=id-Ink;playSignature("select",mPen);return;}
    if(id==Action){mBinding=-1;page(Mode::Picker);playSignature("open");return;}
    if(id==Stamp)
    {
        static const Sketch signs={
            {0,{{54,100},{36,30},{93,70},{132,17},{167,70},{226,32},{205,99},{54,100},{67,113},{192,111}}},
            {0,{{142,13},{72,73},{120,71},{92,117},{192,55},{139,58},{172,15},{142,13}}},
            {0,{{131,114},{94,91},{65,63},{61,39},{75,23},{100,20},{130,43},{158,18},{189,24},{199,47},{190,65},{155,98},{131,114}}}
        };
        if(mCount+14>limit || mDraft.size()>=64)return tip("Undo a stroke or clear the canvas");
        mWordReveal=1.f;
        mDraft.push_back(signs[mStamp]);mStamp=(mStamp+1)%3;
        mDraft.back().pen=mPen;mCount+=S32(mDraft.back().points.size());
        burst(mBoard.getCenterX(),mBoard.getCenterY());playSignature("stamp");return;
    }
    if(id==Undo)
    {
        mWordReveal=1.f;
        if(!mDraft.empty()){mCount-=S32(mDraft.back().points.size());mDraft.pop_back();playSignature("off");}
        return;
    }
    if(id==Clear){mDraft.clear();mCount=0;playSignature("off");return;}
    if(id==Remove){mTag.clear();save();page(Mode::Home);playSignature("off");return;}
    if(id==Stick)
    {
        if(mDraft.empty())return tip("Draw a sticker or add a stamp first");
        page(Mode::PlaceTag);playSignature("spray");return;
    }
    if(id==Custom){if(!mTag.empty())tool(mTool);return;}
    if(mMode==Mode::Home && mRide>=1.f && (id<=Sky || (id>=Studio && id<=Stickers)))burst(mBox[id].getCenterX(),mBox[id].getCenterY());
    tool(id);
}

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
    mOrigin={mBoard.getCenterX(),mBoard.getCenterY()};
    tool(action);burst(mW/2,mH/2);
}

void Hud::bindTag(S32 index)
{
    if(index<0 || index>=3 || !canPin(mPin) || mUser.isNull() || mUser!=gAgentID)return;
    mMap[index]=mPin;save();page(Mode::Home);
    tip(std::string(titles[Loop+index])+" now opens "+titles[mPin]);
    burst(mBox[Gestures].getCenterX(),mBox[Gestures].getCenterY());playSignature("stamp");
}

S32 Hud::doorAt(S32 x,S32 y) const
{
    if(mMode==Mode::Home && mRide>=1.f)
        for(const auto& door:trains[mLine])if(mBox[door.id].pointInRect(x,y))return door.id;
    return -1;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mMode==Mode::Home && mRide<1.f && (mCar[0].pointInRect(x,y) || mCar[1].pointInRect(x,y)))return true;
    const S32 door=doorAt(x,y);
    if(door>=0)
    {
        // A click opens the tool immediately. Pulling its decal clear of
        // the carriage lets the player put it on any of the three tags.
        mPin=door;mDrag=Drag::Sample;mMoved=false;mAim=-1;mFan=mMotion?0.f:1.f;
    }
    else if(mMode==Mode::Home && mBox[Gestures].pointInRect(x,y))
    {
        mDrag=Drag::Spray;mMoved=false;mAim=-1;mFan=mMotion?0.f:1.f;
        mButton[Gestures]->setFocus(true);
        playSignature("shake");
    }
    else if(mMode==Mode::PlaceTag && !mBox[Close].pointInRect(x,y))mDrag=Drag::Drop;
    else if((mMode==Mode::Paint || mMode==Mode::Draw || mMode==Mode::Mural) && mBoard.pointInRect(x,y))
    {
        mWordReveal=1.f;
        if(mMode==Mode::Draw){mDraft.clear();mCount=0;}
        if(mCount>=limit || mDraft.size()>=64){tip("Undo a stroke or clear the canvas");return true;}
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
        if(overlayOpen() && mMode!=Mode::PlaceTag && !mWork.pointInRect(x,y)){act(Close);return true;}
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
    burst(box.getCenterX(),box.getCenterY());playSignature("stamp");
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    const Drag drag=mDrag;
    if(drag==Drag::Idle)return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
    handleHover(x,y,mask);
    const S32 target=mAim;
    cancel();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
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
        mOrigin={source.getCenterX(),source.getCenterY()};
        burst(source.getCenterX(),source.getCenterY());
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
    const S32 door=doorAt(x,y);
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
    if(fresh || mUser!=gAgentID)
    {
        cancel();stopVoice();mMode=Mode::Home;mUser=gAgentID;mClock=0.f;mRefresh=0.;
        mDraft.clear();load();mPop=mArrival=mMotion?0.f:1.f;mLastTag=-1;mSpray=mMark=1.f;mWheelUntil=0.;
    }
    if(now>=mRefresh)
    {
        LLAvatarName who;
        mName=LLAvatarNameCache::get(gAgentID,&who)?who.getDisplayName():"My profile";
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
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
        mEject+=((mTuning?1.f:0.f)-mEject)*(1.f-std::exp(-18.f*dt));
        mReel=std::fmod(mReel+dt*(1.32f+5.f*mEject+2.f*mLevel),2.f*F_PI);
    }
    else {mLevel=mEject=mReel=0.f;}
    mTuning=false;
    mWordReveal=mMotion?llmin(1.f,mWordReveal+dt*1.1f):1.f;
    for(auto& dry:mDry)dry=mMotion?llmin(1.f,dry+dt*.67f):1.f;
    if(mRide>=1.f || !mMotion)mArrival=mMotion?llmin(1.f,mArrival+dt*1.45f):1.f;
    mRide=mMotion?llmin(1.f,mRide+dt*1.56f):1.f;
    mMark=mMotion?llmin(1.f,mMark+dt*2.f):1.f;
    mPop=mMotion?llmin(1.f,mPop+dt*2.5f):1.f;
    mFan=mMotion?llmin(1.f,mFan+dt*5.f):1.f;
    mFlight=mMotion?llmin(1.f,mFlight+dt*2.6f):1.f;
    mSpray=mMotion?llmin(1.f,mSpray+dt*2.f):1.f;
    if(fresh){mTop.reset();mLow.reset();mPlace.reset();mTop.until=mLow.until=now+4.;}
    rest(mouse,covered,awake,now,dt);
    layout();
    S32 hover=-1;
    for(S32 i=0;i<Count;++i)
    {
        const bool hit=mButton[i]->getVisible() && !covered && awake && mDrag!=Drag::Spray &&
            (mDrag==Drag::Sample?i==mPin:mBox[i].pointInRect(mouse.mX,mouse.mY) || mButton[i]->hasFocus());
        if(hit)hover=i;
        mHeat[i]+=((hit?1.f:0.f)-mHeat[i])*(mMotion?1.f-std::exp(-18.f*dt):1.f);
    }
    if(hover!=mHover && hover>=0 && mDrag==Drag::Idle)
    {
        if(!overlayOpen() && (hover==Lab || hover==Profile))
        {
            burst(mBox[hover].getCenterX(),mBox[hover].getCenterY());playSignature("focus");
        }
        if(!overlayOpen() && mRide>=1.f)for(const auto& door:trains[mLine])if(hover==door.id)
        {
            mMarkedDoor=hover;mMark=mMotion?0.f:1.f;
            playSignature("focus");
        }
    }
    mHover=hover;
    S32 door=-1;
    if(!overlayOpen() && mRide>=1.f && mLow>.8f)
        for(const auto& each:trains[mLine])if(each.id==hover)door=hover;
    mNote.step(door,dt,mMotion);
}
// The train comes forward when you walk up to the platform.
void Hud::rest(const LLCoordGL& mouse,bool covered,bool awake,F64 now,F32 dt)
{
    const S32 x=mouse.mX,y=mouse.mY;
    const bool here=awake && !covered;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mDrag!=Drag::Idle;
    const LLRect cars(mCar[0].mLeft,llmax(mCar[0].mTop,mCar[1].mTop),llmax(mCar[0].mRight,mCar[1].mRight),0);
    const bool out=mLow>.5f;
    const bool top=here && (y>=mH-(mTop>.5f?100:6) || SignatureRest::near_(mHead,x,y,14));
    const bool low=here && (SignatureRest::near_(cars,x,y,out?24:14) || (out && (SignatureRest::near_(mSwitch,x,y,20) ||
        SignatureRest::near_(mStand,x,y,20))) || (y>=0 && y<5));
    mTop.step(top,keep || mVoice || mTuning,now,dt,mMotion);
    if(mLow.step(low,keep || mRide<1.f,now,dt,mMotion,1.6f))playSignature("wake");
    if(mPlace.step(now,dt) && !overlayOpen())playSignature("arrive");
}
// A new station: its name goes up on the wall, letter by letter.
void Hud::mural()
{
    if(!mPlace.standing())return;
    const F32 fade=mPlace.fade();
    const auto* base=LLFontGL::getFontSansSerifBold();
    const S32 room=llmin(mW-40,880);
    F32 size=3.75f;
    while(size>1.4f && LLFontGL::scaledWindowFont(base,size)->getWidth(mPlace.name)>room)size-=.25f;
    const auto* font=LLFontGL::scaledWindowFont(base,size);
    const F32 tall=13.f*size,wide=F32(font->getWidth(mPlace.name));
    const F32 left=.5f*(mW-wide),y=F32(mHead.mBottom)-tall*.95f-6.f;
    // One pass of the can underneath, thick in the middle, with runs.
    const F32 swept=mPlace.in(0.f,.55f);
    for(S32 i=0;i<46;++i)
    {
        const F32 u=(i+.5f)/46.f;
        if(u>swept)break;
        const F32 fleck=SignatureRest::chance(i,3)-.5f,r=tall*(.30f+.36f*std::sin(F_PI*u));
        const F32 px=left-24.f+(wide+48.f)*u,py=y-2.f+5.f*fleck;
        AurexaProfileDraw::ellipse(centered(ll_round(px),ll_round(py),ll_round(r*1.9f),ll_round(r*1.5f)),mix(paint(),alt(),u)%(.30f*fade));
        if(i%6==3)
        {
            const F32 run=mPlace.in(.5f+.02f*i,1.5f)*(14.f+30.f*SignatureRest::chance(i));
            gl_rect_2d(LLRect(ll_round(px),ll_round(py-r*.5f),ll_round(px)+2,ll_round(py-r*.5f-run)),mix(paint(),alt(),u)%(.8f*fade));
        }
    }
    SignatureRest::spell(mPlace.name,font,[&](S32 i,const std::string& letter,F32 at,F32 span)
    {
        const F32 t=mPlace.in(.16f+.045f*i,.34f);
        if(t<=0.f || letter==" ")return;
        const F32 lean=(SignatureRest::chance(i,1)-.5f)*13.f,hop=(SignatureRest::chance(i,2)-.5f)*tall*.16f;
        const F32 grow=1.f+.75f*(1.f-t);
        const AurexaProfileDraw::Placed pose(left+at+span*.5f,y+hop,lean+14.f*(1.f-t),grow,grow);
        const LLWString one=utf8str_to_wstring(letter);
        const auto lay=[&](S32 dx,S32 dy,const LLColor4& ink)
        {
            font->render(one,0,F32(dx),F32(dy),ink%(t*fade),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
        };
        lay(5,-5,alt());lay(3,-3,paint());
        constexpr S32 ring[8][2]={{2,0},{-2,0},{0,2},{0,-2},{2,2},{-2,2},{2,-2},{-2,-2}};
        for(const auto& side:ring)lay(side[0],side[1],black);
        lay(0,0,milk);
    });
    const F32 crown=mPlace.in(.62f,.4f);
    if(crown>0.f)mRail.draw(centered(ll_round(left-8.f),ll_round(y+tall*.95f-18.f*(1.f-crown)),56,47),600,1920,144,120,crown*fade,.24f);
    const F32 strip=mPlace.in(.7f,.4f);
    if(strip<=0.f)return;
    const S32 span=llmin(room,LLFontGL::scaledWindowFont(base,1.1f)->getWidth(mPlace.detail)+46);
    const S32 ty=ll_round(y-tall*.98f);
    tape(centered(mW/2,ty,span,27),black%fade,paint()%fade,3,strip);
    if(strip>.75f)label(mPlace.detail,mW/2,ty,span-16,milk%(fade*strip),1.02f);
}
// The tape over a door, torn off when you move on.
void Hud::doorNote()
{
    if(mNote.show<.01f || mNote.id<0)return;
    const char* line=SignatureRest::about(titles[mNote.id]);
    if(!line)return;
    const std::string words(line);
    const S32 span=LLFontGL::getFontSansSerifBold()->getWidth(words)+44;
    const S32 x=llclamp(mBox[mNote.id].getCenterX(),span/2+8,llmax(span/2+8,mW-span/2-8));
    const S32 y=(mCompact?mFloor+20:mCar[0].mTop+20)+ll_round(5.f*mNote.show);
    tape(centered(x,y,span,27),black%mNote.show,signals[mLine]%mNote.show,2,mNote.show);
    if(mNote.show>.5f)label(words,x,y,span-14,milk%mNote.show,.98f);
}

// The fan has a dead zone over its handle. A stroke can continue beyond a
// card without losing the selection. Return to the handle to safely cancel.
LLRect Hud::sprayCard(S32 index) const
{
    const S32 step=llclamp((mW-24)/3,12,128);
    const S32 anchor=mDrag==Drag::Sample?mBox[mPin].getCenterX():mBox[Gestures].getCenterX();
    const S32 cx=llclamp(anchor,step*3/2+10,mW-step*3/2-10);
    if(mDrag==Drag::Sample)return centered(cx+(index-1)*step,llmin(mH-76,mFloor+55),step-10,68);
    return centered(cx+(index-1)*step,llmin(mH-40,mFloor+(index==1?114:53)),step-10,68);
}

void Hud::aim(S32 x,S32 y)
{
    const bool sample=mDrag==Drag::Sample;
    if(!mMoved && (sample?y-mStart.y:std::abs(x-mStart.x)+std::abs(y-mStart.y))<8)return;
    if(!mMoved && sample){mFan=mMotion?0.f:1.f;mHintUntil=0.;playSignature("shake");}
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
            const F32 dx=F32(x-card.getCenterX())/card.getWidth(),dy=F32(y-card.getCenterY())/card.getHeight();
            const F32 score=dx*dx+dy*dy;
            if(score<closest){selected=i;closest=score;}
        }
    }
    if(selected!=mAim && selected>=0)
    {
        const auto at=sprayCard(selected);
        burst(at.getCenterX(),at.getCenterY());playSignature("focus");
    }
    mAim=selected;
}

void Hud::quickTags()
{
    const bool sample=mDrag==Drag::Sample && mMoved;
    const auto& grip=mBox[sample?mPin:S32(Gestures)];
    const S32 cx=grip.getCenterX(),cy=grip.getCenterY();
    const bool spraying=mDrag==Drag::Spray || sample;

    if(spraying)
    {
        const F32 t=WildCard::smooth(mFan);
        const S32 x=llclamp(mCursor.x,8,mW-8),y=llclamp(mCursor.y,8,mH-8);
        if(sample)
        {
            const auto anchor=sprayCard(1);
            const S32 mid=anchor.getCenterX(),line=anchor.mTop+20,width=llmin(320,mW-26);
            const std::string msg=mAim<0?std::string("Drop ")+titles[mPin]+" on a shortcut":
                std::string(titles[Loop+mAim])+"   /   "+titles[mMap[mAim]]+"   →   "+titles[mPin];
            tape(centered(mid,line,width,29),black,paint(),1);
            label(msg,mid,line,width-12,milk,.93f);
        }
        if(mMoved && (sample || mAim>=0))
        {
            // Marker follows the actual hand. Fixed card locations remain
            // selectable through the entire reveal, even on a fast swipe.
            const S32 endX=llclamp(x,8,mW-8),endY=llmin(y,mFloor+150);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            for(S32 i=0;i<22;++i)
            {
                const F32 u=i/22.f,v=(i+1)/22.f;
                const F32 a=cx+(endX-cx)*u*u,b=cy+(endY-cy)*u;
                const F32 c=cx+(endX-cx)*v*v,d=cy+(endY-cy)*v;
                const F32 width=11.f-8.f*u;
                gGL.color4fv(paint().mV);
                gGL.vertex2f(a-width,b);gGL.vertex2f(a+width,b);gGL.vertex2f(c+width,d);
                gGL.vertex2f(a-width,b);gGL.vertex2f(c+width,d);gGL.vertex2f(c-width,d);
                const F32 drop=a+(i%2?-1:1)*(width+F32(i*7%15));
                gGL.color4fv(alt().mV);
                gGL.vertex2f(drop-2,b);gGL.vertex2f(drop+2,b);gGL.vertex2f(drop,b+5);
            }
            gGL.end();gGL.color4f(1,1,1,1);
        }
        for(S32 i=0;i<3;++i)
        {
            const bool active=mAim==i;
            auto card=sprayCard(i);
            if(!sample)card.translate(0,-ll_round((1.f-t)*(i==1?22.f:14.f)));
            const S32 mid=card.getCenterX(),line=card.getCenterY();
            tape(card,active?milk:black,active?alt():paint(),(1-i)*4);
            printInk(centered(mid,line+11,69,34),stencil(i),WildCard::unit(.3f+t));
            label(titles[sample && active?mPin:mMap[i]],mid,line-16,card.getWidth()-13,active?black:milk,.94f);
        }
    }
}

void Hud::station()
{
    const auto& paintwork=signals[mLine];
    const auto& wallet=mBox[Wallet];
    if(!wallet.isEmpty())
    {
        if(!mRail.relief(mPass,1120,240,696,204,SignatureRest::pass(mMotion?mClock:0.f,9.f,.18f)))plate(mPass,6.f,black);
        const S32 x=wallet.mLeft+5,y=wallet.getCenterY();
        const std::string balance=gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?
            std::to_string(gStatusBar->getBalance()):std::string("••••");
        label(AurexaRLV::blocked("shownames")?"My profile":mName,x,y+8,wallet.getWidth()-9,milk,.98f,true);
        label("L$  "+balance,x,y-9,wallet.getWidth()-9,mHeat[Wallet]>.25f?milk:paintwork,.94f,true);
        if(mHeat[Profile]>.04f)mRail.draw(centered(mPass.mLeft+56,y+12,26,26),1760,1040,160,160,mHeat[Profile]);
    }
    else
    {
        const auto& p=mBox[Profile];
        plate(mPass,6.f,black);
        if(!mRail.draw(centered(p.getCenterX(),p.getCenterY(),44,37),1126,255,207,174))
            label("A",p.getCenterX(),p.getCenterY(),36,paintwork,1.35f);
        if(mHeat[Profile]>.1f)gl_rect_2d(centered(p.getCenterX(),p.mBottom+2,27,2),milk%mHeat[Profile]);
    }
    // A one-use ticket stub for notices. The tear line and the bell lift
    // together on focus, with a stationary caption and activation area.
    const auto& stub=mBox[Alerts];
    const S32 ax=stub.getCenterX(),ay=stub.getCenterY(),half=stub.getHeight()/2-2;
    const F32 peel=mHeat[Alerts];
    const S32 edge=ax-21+ll_round(peel*2.f);
    plate(LLRect(edge,ay+half,ax+21,ay-half),3.f,AurexaProfileDraw::mix(milk,paintwork,peel));
    for(S32 dy=-half+3;dy<half;dy+=6)gl_rect_2d(centered(edge+2,ay+dy,2,3),black);
    AeloIconDraw::draw(Icon::Bell,centered(ax+2,ay+6+ll_round(2.f*peel),18,18),black,false,false);
    label("Alerts",ax+2,ay-11,36,black,.79f);
    if(mMotion)
    {
        // The neon over the sign hums, and now and then it misses a beat.
        const F32 miss=std::fmod(mClock,7.3f);
        const F32 neon=(miss>6.9f && std::fmod(miss*13.f,1.f)<.5f)?.25f:.82f+.18f*std::sin(mClock*3.1f);
        const F32 nx=F32(mHead.getCenterX()),ny=F32(mHead.mTop-8);
        SignatureRest::glow(nx-34.f,ny,96.f,30.f,signals[0]%(.46f*neon));
        SignatureRest::glow(nx+44.f,ny,92.f,28.f,signals[1]%(.40f*neon));
    }
    if(!mRail.relief(mHead,1120,0,810,228,SignatureRest::pass(mMotion?mClock:0.f,9.f)))plate(mBox[Place],6.f,black);
    const bool narrow=mHead.getWidth()<270;
    const S32 x=mBox[Find].getCenterX(),y=mBox[Find].getCenterY(),d=narrow?24:32;
    const auto signal=AurexaProfileDraw::mix(paintwork,milk,mHeat[Find]);
    plate(centered(x,y,d,d),.5f*d,signal);
    const S32 lens=(narrow?14:18)+ll_round(mHeat[Find]*2.f);
    AeloIconDraw::draw(Icon::Search,centered(x,y,lens,lens),black,false,false);
    const std::string name=!AurexaRLV::blocked("showloc") && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
    label(name,mHead.getCenterX()+2,y+2,narrow?101:146,mHeat[Place]>.2f?paintwork:milk,narrow?.94f:1.15f);
    // West to east through north, with south at both ends of the line.
    constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
    const S32 px=mHead.getCenterX()+ll_round(mHeading*(narrow?48.f:68.f)/180.f),py=y-(narrow?11:16);
    const S32 dial=mHead.mRight-(narrow?23:32);
    const F32 radius=narrow?11.f:15.f;
    const F32 angle=mHeading*DEG;
    label(winds[(ll_round(mHeading/45.f)+8)%8],dial,y+1,25,milk,narrow?.73f:.87f);
    plate(centered(dial+ll_round(radius*std::sin(angle)),y+1+ll_round(radius*std::cos(angle)),5,5),2.5f,paintwork);
    plate(centered(px,py,8,8),4.f,black);
    plate(centered(px,py,6,6),3.f,paintwork);
    if(mMotion)
    {
        const F32 wave=std::sin(mClock*4.f);
        mRail.draw(centered(px,py,23,13),1520,1040,192,192,.52f+.24f*wave);
        mRail.draw(centered(mHead.mLeft+21,mHead.mTop-14,20,20),1760,1040,160,160,.59f+.38f*wave,.23f*wave);
    }
    radio();
}

// A portable tape deck. The speakers are the push-to-talk and theme
// controls. The VU meter reads only the local viewer's live mic level.
void Hud::radio()
{
    using AurexaProfileDraw::mix;
    using AurexaProfileDraw::rounded;
    const S32 x=mRadio.getCenterX(),y=mCassette.getCenterY();
    const auto& line=signals[mLine];
    const auto steel=rgb(0x8fa9b9),shade=rgb(0x070f20);
    const bool live=voiceOn() && LLVoiceClient::getInstance()->voiceEnabled();
    const auto& handle=mBox[Tools];
    const S32 top=handle.getCenterY()-1;
    const F32 mixHeat=mHeat[Tools];
    plate(centered(x,top-3,96,28),7.f,shade);
    rounded(centered(x,top-3,92,24),6.f,steel,black);
    plate(centered(x,top-1,84,18),5.f,mix(black,line,mixHeat));
    const auto setup=mixHeat>.42f?shade:milk;
    AeloIconDraw::draw(Icon::Sliders,centered(x-24,top-1,14,14),setup,false,false);
    label("Setup",x+10,top-1,47,setup,.94f);
    plate(centered(x-69,top-4,40,14),3.f,shade);
    for(S32 i=0;i<8;++i)
    {
        const bool on=live && (i==0 || F32(i)<mLevel*8.f);
        gl_rect_2d(centered(x-83+i*4,top-4,2,6),on?(i<6?signals[1]:signals[2]):rgb(0x475464));
    }
    // Folded steel lip, enamel body and the same train stripe on both ends.
    plate(centered(x,y-1,202,50),8.f,shade);
    rounded(centered(x,y,198,48),7.f,milk,steel);
    rounded(centered(x,y,194,44),6.f,rgb(0x344760),black);
    for(S32 side:{-1,1})
    {
        const bool mic=side<0;
        const S32 id=mic?Talk:Themes,u=mBox[id].getCenterX(),v=y+4;
        const bool held=mButton[id]->hasMouseCapture();
        const F32 heat=held?1.f:mHeat[id];
        const auto rim=mix(steel,line,mic && live?1.f:heat);
        const S32 cone=34+(mic?ll_round(mLevel*4.f):ll_round(heat*2.f));
        gl_rect_2d(centered(u,y+3,58,4),line);
        gl_rect_2d(centered(u,y-2,58,2),milk);
        plate(centered(u,v,44,44),22.f,shade);
        plate(centered(u,v,40,40),20.f,rim);
        rounded(centered(u,v,cone,cone),.5f*cone,shade,rgb(0x495978));
        plate(centered(u,v,26,26),13.f,shade);
        const auto tone=mic && live?signals[1]:milk;
        const S32 d=held?16:19;
        AeloIconDraw::draw(mic?Icon::Voice:Icon::Palette,centered(u,v,d,d),tone,false,false);
        if(mic && !live)gl_line_2d(u-9,v+9,u+9,v-9,tone);
        tape(centered(u,y-15,47,13),mix(milk,line,heat),shade,side*2);
        label(mic?(live?"Live":"Talk"):"Themes",u,y-15,44,black,.83f);
    }
    mRail.draw(centered(x+70,top-3,46,12),1650,404,153,40);
    const F32 tilt=mMotion?.09f*std::sin(mClock*3.f):0.f;
    mRail.draw(centered(x+80,top-1,22,19),600+mLine*148,1920,144,120,1.f,tilt);
    if(overlayOpen())drawAllTools(mCassette,false,false);
}

// Orbit supplies the hit target and the searchable drawer. Each spool turns
// independently of the latch so that the type stays crisp while scrubbing.
void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    using AurexaProfileDraw::mix;
    mTuning=over || down;
    const S32 x=box.getCenterX(),y=box.getCenterY();
    const S32 lift=down?-1:ll_round(mEject*2.f);
    const auto shade=rgb(0x070f20);
    const auto paper=mix(milk,signals[mLine],down?1.f:over?.60f:0.f);
    plate(box,4.f,shade);
    plate(centered(x,y+lift,72,36),3.f,paper);
    plate(centered(x,y+lift+7,64,16),7.f,black);
    for(S32 side:{-1,1})
    {
        const S32 u=x+side*21,v=y+lift+7;
        plate(centered(u,v,12,12),6.f,milk);
        plate(centered(u,v,8,8),4.f,shade);
        for(S32 i=0;i<3;++i)
        {
            const F32 a=mReel+2.0943951f*i+side*.6f;
            gl_rect_2d(centered(u+ll_round(std::cos(a)*4.f),v+ll_round(std::sin(a)*4.f),2,2),milk);
        }
    }
    const S32 cursor=mMotion?ll_round(8.f*std::sin(mReel)):0;
    gl_rect_2d(centered(x,y+lift+7,23,2),rgb(0x577186));
    gl_rect_2d(centered(x+cursor,y+lift+7,3,6),signals[mLine]);
    AeloIconDraw::draw(Icon::Apps,centered(x-24,y-9,13,13),black,false,false);
    label("All tools",x+7,y-9,52,black,.86f);
}

// Door halves retract behind the pillars. The tool glyphs, captions and
// mouse targets stay still. Only the train itself travels between services.
void Hud::carriage(S32 side,S32 route,S32 dx)
{
    auto body=mCar[side];body.translate(dx,0);
    const auto& lamp=signals[route];
    const F32 k=body.getWidth()/368.f,front=F32(side?body.mRight:body.mLeft),way=side?1.f:-1.f;
    if(mMotion)
    {
        // Neon under the car, and the light its windows throw on the platform.
        const F32 hum=.80f+.20f*std::sin(mClock*2.4f+side*1.3f);
        SignatureRest::glow(F32(body.getCenterX()),F32(body.mBottom)+9.f*k,body.getWidth()*.56f,30.f*k,lamp%(.58f*hum));
        SignatureRest::glow(F32(body.getCenterX()),F32(body.mTop)-8.f*k,body.getWidth()*.50f,26.f*k,rgb(0xffe2a9)%.20f);
    }
    const F32 passing=SignatureRest::pass(mMotion?mClock:0.f,6.5f)*1.2f;
    const F32 along=passing*2.f-F32(side);
    if(!mRail.relief(body,0,(route*2+side)*320,1104,312,along,.42f,4))plate(body,9.f,black);
    if(mMotion)
    {
        // Headlights, with a soft beam over the rails ahead.
        const F32 y=F32(body.mBottom)+43.f*k,reach=(92.f+8.f*std::sin(mClock*1.9f))*k;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
        gGL.begin(LLRender::TRIANGLES);
        const auto beam=rgb(0xfff0bf);
        for(S32 i=0;i<6;++i)
        {
            const F32 a=-30.f+9.f*i,b=a+9.f,edge=1.f-std::abs(i-2.5f)/3.4f;
            gGL.color4fv((beam%(.36f*edge)).mV);gGL.vertex2f(front-way*10.f*k,y);
            gGL.color4fv((beam%0.f).mV);gGL.vertex2f(front+way*reach,y+a*k);gGL.vertex2f(front+way*reach,y+b*k);
        }
        gGL.end();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        SignatureRest::glow(front-way*8.f*k,y,26.f*k,26.f*k,beam%.62f);
    }
    const auto partAt=[&](S32 x,S32 y,S32 w,S32 h){return part(body,x,y,w,h);};
    const auto mirror=[&](S32 x){return side?368-x:x;};
    const F32 brake=mMotion && route==mLine ?
        WildCard::smooth((mRide-.61f)/.39f)*(1.f-WildCard::smooth(mArrival*1.65f)):0.f;
    for(S32 at:{36,59,315,337})
    {
        mRail.draw(partAt(mirror(at),85,20,20),1380,1040,120,120,1.f,-dx*368.f/(9.f*body.getWidth()));
        if(brake>.01f && (at==36 || at==315))
        {
            const F32 spark=brake*(.65f+.35f*std::sin(mClock*31.f+at));
            mRail.draw(partAt(mirror(at),94,46,10),1520,1040,192,192,spark);
            mRail.draw(partAt(mirror(at),92,12,12),1760,1040,160,160,spark,mClock*4.f);
        }
    }
    mRail.draw(partAt(mirror(10),59,48,48),1520,1040,192,192,.62f+.22f*std::sin(mClock*4.f+side));
    if(brake>.01f)
    {
        mRail.draw(partAt(mirror(18),59,39,39),1040,1920,72,72,brake);
        mRail.draw(partAt(mirror(18),59,82,9),1040,1920,72,72,brake*.9f);
    }
    for(S32 j=0;j<3;++j)
    {
        const S32 index=side*3+j;
        const auto& action=trains[route][index];
        const S32 id=action.id;
        const bool current=mMode==Mode::Home && mRide>=1.f;
        const bool pressed=current && (mButton[id]->hasMouseCapture() || (mDrag==Drag::Sample && mPin==id && !mMoved));
        const F32 heat=current?mHeat[id]:0.f;
        const S32 x=side?54+72*j:170+72*j;
        const S32 width=ll_round(30.f-26.f*(pressed?1.f:heat));
        const auto doors=partAt(x,47,60,54);
        const S32 shown=ll_round(width*body.getWidth()/368.f);
        const LLRect left(doors.mLeft,doors.mTop,doors.mLeft+shown,doors.mBottom);
        const LLRect right(doors.mRight-shown,doors.mTop,doors.mRight,doors.mBottom);
        mRail.draw(left,1240-width*4,1040,width*4,216);
        mRail.draw(right,1240,1040,width*4,216);
        const F32 lit=heat>.26f?1.f:.18f;
        if(mMotion && current)
        {
            const F32 shine=WildCard::unit(1.f-std::abs(std::fmod(mClock*.40f,1.f)*9.f-index-1.f));
            if(shine>.01f)mRail.draw(partAt(x,36,62,42),1520,1040,192,192,shine*.77f);
        }
        if(mMotion && current)SignatureRest::glow(F32(doors.getCenterX()),F32(doors.getCenterY())+10.f*k,34.f*k,28.f*k,
            rgb(0xffcf7d)%(.22f+.10f*std::sin(mClock*1.7f+index*1.9f)+.34f*heat));
        const auto face=partAt(x,36,26,24);
        plate(face,5.f,heat>.27f?black:rgb(0xffe2a9));
        AeloIconDraw::draw(action.icon,partAt(x,36,pressed?16:20,pressed?16:20),heat>.27f?milk:black,false,false);
        const auto caption=partAt(x,62,63,19);
        plate(caption,3.f,heat>.27f?lamp:black);
        const S32 span=caption.getWidth();
        label(action.name,caption.getCenterX(),caption.getCenterY(),span-3,heat>.27f?black:milk,
              llclamp(span/67.f,.78f,.95f));
        gl_rect_2d(partAt(x,74,54,2),lamp%lit);
        if(id==Chat && mUnread>0)
        {
            const auto badge=partAt(x+21,28,22,16);
            plate(badge,7.f,rgb(0xa62924));
            label(mUnread>99?"99+":std::to_string(mUnread),badge.getCenterX(),badge.getCenterY(),badge.getWidth(),milk,.77f);
        }
    }
    paintEnd(body,route,side);
}

void Hud::paintEnd(const LLRect& body,S32 route,S32 side)
{
    const S32 slot=2*route+side,mid=side?288:80;
    const auto& mural=mMurals[slot];
    const F32 dry=mDry[slot];
    const auto at=[&](S32 x,S32 y,S32 w,S32 h){return part(body,x,y,w,h);};
    const F32 phase=std::fmod(mClock*.6f+side*.5f,1.f);
    if(!mural.empty())
    {
        const auto ground=at(mid,41,112,62);
        if(!mRail.draw(ground,0,1920,224,124))plate(ground,4.f,black);
        const auto r=at(mid,41,106,53);
        Point tipAt{r.getCenterX(),r.getCenterY()};
        printInk(r,mural,dry,&tipAt);
        if(mMotion && dry<1.f)
        {
            const F32 amount=WildCard::unit((1.f-dry)*7.f);
            mRail.draw(centered(tipAt.x,tipAt.y,39,39),464,1920,120,120,amount,mClock*6.f);
            for(S32 i=0;i<11;++i)
            {
                const F32 p=std::fmod(dry*8.f+i*.091f,1.f);
                const F32 a=i*2.4f;
                const S32 x=tipAt.x+ll_round(17.f*std::cos(a)*p);
                const S32 y=tipAt.y+ll_round((13.f*std::sin(a)-7.f*p)*p);
                plate(centered(x,y,3,3),1.f,colors[(mural.front().pen+i)%6]%((1.f-p)*amount));
            }
        }
    }
    else if(mMotion)
    {
        // The fresh topcoat follows the shape of the original lettering.
        const S32 sweep=ll_round(184.f*phase)-36;
        for(S32 i=-1;i<=1;++i)
        {
            const S32 a=llmax(0,sweep+i*13),b=llmin(112,sweep+i*13+13);
            if(b<=a)continue;
            mRail.draw(at(mid-56+(a+b)/2,44,b-a,68),1120+side*420+a*3,1360+route*220,
                       (b-a)*3,204,i==0?.94f:.43f);
        }
        if(sweep>=3 && sweep<109)
            mRail.draw(at(mid-56+sweep,39+ll_round(8.f*std::sin(phase*23.f)),27,27),464,1920,120,120,.8f);
    }
    if(mMotion && dry>=1.f)for(S32 i=0;i<4;++i)
    {
        const F32 p=std::fmod(phase+i*.25f,1.f);
        const S32 u=mid-43+i*29;
        const auto& tint=mural.empty()?signals[(route+i)%3]:colors[mural[size_t(i)%mural.size()].pen];
        const S32 run=2+ll_round(10.f*p*p);
        const F32 wet=WildCard::unit((1.f-p)*4.f);
        gl_rect_2d(at(u,54+run/2,2,run),tint%wet);
        plate(at(u,54+run,4,5),2.f,tint%wet);
        if(p<.26f)
        {
            const F32 shine=std::sin(p*12.083f);
            const S32 size=ll_round(9+22*shine);
            mRail.draw(at(u,i%2?18:53,size,size),1760,1040,160,160,shine,p*3.f);
        }
    }
    const bool hot=mMode==Mode::Home && mRide>=1.f && mHeat[LeftCar+side]>.2f;
    const auto badge=at(mid,78,72,20);
    if(!mRail.draw(badge,228,1920,216,60))plate(badge,4.f,milk);
    if(badge.getWidth()>=52)label(hot?"Edit":"Paint",badge.getCenterX()+5,badge.getCenterY(),badge.getWidth()-20,
          hot?rgb(0x9b222a):black,llclamp(badge.getWidth()/80.f,.76f,.92f));
}

void Hud::platform()
{
    const bool stack=mCar[0].mBottom!=mCar[1].mBottom;
    for(const auto& car:mCar)mRail.draw(part(car,184,99,368,12),1120,1290,736,24);
    {
        // The train changes tracks behind the fixed platform hardware.
        const S32 span=mCar[0].getWidth()*(stack?1:2);
        const LLLocalClipRect clip(LLRect(mCar[0].mLeft-2,mCar[0].mTop+2,mCar[1].mRight+2,5));
        if(mRide<1.f)
        {
            const F32 u=WildCard::smooth(mRide);
            const S32 travel=(span+10)*((mOld+1)%3==mLine?1:-1);
            const S32 dx=ll_round(travel*u);
            for(S32 side=0;side<2;++side)
            {
                carriage(side,mOld,-dx);
                carriage(side,mLine,travel-dx);
            }
        }
        else for(S32 side=0;side<2;++side)carriage(side,mLine,0);
    }
    // Pop a hand-drawn tag clear of the roof. Compact mode reserves that
    // space for the line buttons, so use the strip above the doors instead.
    if(mMotion && !overlayOpen() && mRide>=1.f && (mArrival<1.f || mMark<1.f))
    {
        const auto stamp=[&](S32 side,S32 x,F32 p)
        {
            if(p<0.f || p>=1.f)return;
            const F32 lift=WildCard::smooth(p*3.f);
            const F32 fade=1.f-WildCard::smooth((p-.45f)/.55f);
            const S32 h=ll_round((mCompact?16.f:34.f)*(.48f+.52f*lift+.18f*std::sin(p*F_PI*2.f)));
            const S32 y=mCompact?10:9-ll_round(22.f*lift+7.f*p);
            const auto& car=mCar[side];
            mRail.draw(part(car,x,y,h*6/5,h),600+148*mLine,1920,144,120,fade,(side?1.f:-1.f)*(.33f-.28f*lift));
            if(!mCompact)for(S32 i:{-1,1})
            {
                const S32 offset=i*ll_round(9.f+26.f*lift);
                mRail.draw(part(car,x+offset,y+i*7,12,12),1760,1040,160,160,fade*lift,p*4.f);
            }
        };
        for(S32 side=0;side<2;++side)
        {
            const S32 first=side?54:170;
            if(mArrival<1.f)stamp(side,first+72,mArrival*1.15f-side*.15f);
            if(mMark<1.f)for(S32 j=0;j<3;++j)
                if(trains[mLine][3*side+j].id==mMarkedDoor && (mArrival>=1.f || j!=1))
                    stamp(side,first+72*j,mMark);
        }
    }
    if(!mCompact)
    {
        if(!mRail.relief(mSwitch,1120,680,378,336,SignatureRest::pass(mMotion?mClock:0.f,8.f,.4f)))plate(mSwitch,5.f,black);
        if(!mRail.relief(mStand,1520,680,348,336,SignatureRest::pass(mMotion?mClock:0.f,8.f,.1f)))plate(mStand,5.f,black);
    }
    else
    {
        // Short platforms carry a single line diagram across the train
        // roof, with a transfer stop for each of the three services.
        plate(mSwitch,7.f,black);
        const S32 y=mSwitch.getCenterY()+8;
        gl_rect_2d(LLRect(mBox[Local].getCenterX(),y+1,mBox[Social].getCenterX(),y-1),milk%.74f);
    }
    for(S32 i=0;i<3;++i)
    {
        const auto& r=mBox[Local+i];
        const S32 x=r.getCenterX(),y=r.getCenterY();
        const bool selected=i==mLine,hover=mHeat[Local+i]>.2f;
        if(mCompact)
        {
            const S32 d=selected?13:9;
            plate(centered(x,y+8,d+2,d+2),8.f,black);
            plate(centered(x,y+8,d,d),7.f,signals[i]);
            if(!selected)plate(centered(x,y+8,5,5),3.f,black);
            label(lines[i],x,y-7,r.getWidth()-3,selected || hover?signals[i]:milk,.91f);
        }
        else
        {
            if(selected)plate(centered(x+5,y,58,21),3.f,signals[i]);
            if(selected || hover)
            {
                plate(centered(x+44,y,7,7),3.5f,signals[i]);
                mRail.draw(centered(x+44,y,26,26),1520,1040,192,192,.6f+.22f*std::sin(mClock*5.f));
            }
            label(lines[i],x+5,y,56,selected?black:hover?signals[i]:milk,.99f);
        }
    }
    const auto& lab=mBox[Lab];
    const auto& grip=mBox[Gestures];
    const auto& can=mBox[Palette];
    if(mCompact)
    {
        tape(LLRect(can.mLeft+2,can.mTop-2,grip.mRight-2,grip.mBottom+2),black,paint(),1);
        mRail.draw(centered(can.getCenterX()-2,can.getCenterY(),18,29),1568,699,110,177);
        plate(centered(can.getCenterX()+10,can.getCenterY()+4,9,9),5.f,paint());
        plate(centered(can.getCenterX()+10,can.getCenterY()-6,9,9),5.f,alt());
    }
    else
    {
        // The painted can is now live. Its two ink stripes match the
        // palette on the spray trail and the player can change them here.
        const S32 u=mStand.mLeft+32,v=mStand.mTop-55;
        tape(centered(u,v,22,3),paint(),alt(),4);
        if(mMotion)for(S32 i=0;i<13;++i)
        {
            const F32 t=std::fmod(mClock*1.3f+i*.075f,2.f);
            if(t>=1.f)continue;
            const S32 x=mStand.mLeft+26-ll_round((19+i%7)*t);
            const S32 y=mStand.mTop-12+ll_round((i%5-2)*t*5.f);
            plate(centered(x,y,3,3),1.5f,(i%2?paint():alt())%(1.f-t));
        }
    }
    if(mHeat[Palette]>.08f)
        mRail.draw(centered(can.getCenterX(),can.getCenterY()+9,21,21),1760,1040,160,160,mHeat[Palette],mHeat[Palette]*.8f);
    label("Tag Lab",lab.getCenterX(),lab.getCenterY()-(mCompact?0:9),mCompact?lab.getWidth()-3:56,
          mHeat[Lab]>.2f?signals[0]:milk,mCompact?.85f:.96f);
    const S32 y=grip.getCenterY();
    label("Spray",grip.getCenterX(),y+(mCompact?0:7),grip.getWidth()-6,
        mHeat[Gestures]>.2f?signals[1]:milk,1.f);
    if(!mCompact)label("Drag up",grip.getCenterX(),y-6,92,signals[1],.78f);
}

void Hud::dialog()
{
    gl_rect_2d(getLocalRect(),black%(mMode==Mode::PlaceTag?.36f:.54f));
    if(mMode==Mode::PlaceTag)
    {
        // Show existing controls behind the placement guide. Only Back can be
        // activated until this sticker is dropped or cancelled.
        platform();
        const auto& back=mBox[Close];
        gl_rect_2d(back,black);label("Back",back.getCenterX(),back.getCenterY(),110,milk);
        const auto pos=position(mCursor.x,mCursor.y);
        printInk(pos,mDraft);
        plate(centered(mW/2,40,llmin(mW-14,410),38),5.f,black);
        label("Click to place  /  Drag later to move  /  Right-click to edit",mW/2,40,llmin(mW-22,390),milk,.93f);
        return;
    }
    else
    {
        LLRect back=mWork;back.translate(6,-6);
        tape(back,alt(),black,-2);gl_rect_2d(mWork,black);
        back=mWork;back.stretch(-4);gl_rect_2d(back,milk);
        const S32 l=mWork.mLeft+14,r=mWork.mRight-14,y=mWork.mTop-37;
        const std::string title=mMode==Mode::Mural?std::string("PAINT  /  ")+lines[mLine]+(mEnd%2?"  ·  Right car":"  ·  Left car"):
            mMode==Mode::Pin?"PIN A STICKER":mMode==Mode::Draw?"SPRAY TAGS":mMode==Mode::MapTags?"EDIT SHORTCUTS":
            mMode==Mode::Picker?"CHOOSE A TOOL":mMode==Mode::Paint?"TAG LAB":"TOOLBOX";
        tape(LLRect(l,y+21,r,y-21),black,alt(),2);
        label(title,l+13,y,r-l-58,paint(),1.23f,true);
        for(S32 i=0;i<6;++i)
        {
            const S32 at=r-132+i*14;
            for(S32 j=0;j<10;++j)gl_rect_2d(at+j,mWork.mTop+4-j,at+j+9,mWork.mTop+3-j,i%2?black:paint());
        }
        if(mMode!=Mode::Menu && mMode!=Mode::Picker)
        {
            gl_rect_2d(mBoard,rgb(0x302c3a));
            if(mMode==Mode::Mural)mRail.draw(mBoard,0,1920,224,124);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);gGL.color4f(.4f,.37f,.47f,.85f);
            for(S32 i=mBoard.mLeft+9;i<mBoard.mRight-4;i+=13)
                for(S32 j=mBoard.mBottom+8;j<mBoard.mTop-4;j+=13)
                {
                    gGL.vertex2f(F32(i),F32(j));gGL.vertex2f(F32(i+2),F32(j));gGL.vertex2f(F32(i),F32(j+2));
                }
            gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
            const auto msg=mMode==Mode::Paint?"Draw here or pick a stamp":mMode==Mode::Draw?
                "Draw a shape or click its shortcut":"Choose a shape below to change its tool";
            if(mMode==Mode::Mural)
            {
                if(mDraft.empty())
                {
                    label("Draw here or add a word",mW/2,mBoard.getCenterY()+10,mBoard.getWidth()-18,milk,1.1f);
                    label("Pick a color below",mW/2,mBoard.getCenterY()-11,mBoard.getWidth()-18,signals[1],.93f);
                }
                else
                {
                    Point tipAt{mBoard.getCenterX(),mBoard.getCenterY()};
                    printInk(mBoard,mDraft,WildCard::smooth(mWordReveal),&tipAt);
                    if(mWordReveal<1.f)mRail.draw(centered(tipAt.x,tipAt.y,42,42),464,1920,120,120,.9f,mClock*6.f);
                }
                if(mDrag==Drag::Pen && mBoard.pointInRect(mCursor.x,mCursor.y))
                {
                    plate(centered(mCursor.x,mCursor.y,9,9),4.f,colors[mPen]);
                    if(mMotion)mRail.draw(centered(mCursor.x,mCursor.y,44,44),464,1920,120,120,.78f,mClock*6.f);
                }
            }
            else if(mMode==Mode::Pin)
            {
                const S32 d=llmin(118,mBoard.getHeight()-42);
                for(const auto& door:trains[mLine])if(door.id==mPin && d>8)
                {
                    const S32 size=llmin(d,54);
                    AeloIconDraw::draw(door.icon,centered(mW/2,mBoard.getCenterY()+14,size,size),paint(),false,false);
                    break;
                }
                label(std::string("Choose a shape for ")+titles[mPin],mW/2,mBoard.mBottom+18,mBoard.getWidth()-12,milk);
                label("This replaces that shortcut",mW/2,mWork.mBottom+29,mWork.getWidth()-35,black,.9f);
            }
            else if(mMode==Mode::MapTags || mDraft.empty())
            {
                const bool demo=mMode!=Mode::Paint && mBoard.getHeight()>95;
                if(demo)for(S32 j=0;j<3;++j)
                {
                    const F32 sweep=mMotion?std::fmod(mClock*.34f,1.f):1.f;
                    const F32 progress=WildCard::unit(.11f+(sweep-j*.17f)*4.1f);
                    const S32 dim=llmin(100,mBoard.getWidth()/3);
                    printInk(centered(mBox[Loop+j].getCenterX(),mBoard.getCenterY()+21,dim,dim/2),stencil(j),progress);
                }
                label(msg,mW/2,mBoard.getCenterY()-(demo?24:0),mBoard.getWidth()-14,milk,.95f);
            }
            else printInk(mBoard,mDraft);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const auto& r=mBox[i];
        if(r.isEmpty())continue;
        const S32 x=r.getCenterX(),y=r.getCenterY();
        if(i>=Ink && i<Ink+6)
        {
            const bool selected=mPen==i-Ink;
            if(selected)plate(r,18,black);
            if(selected)plate(centered(x,y,32,32),16,milk);
            plate(centered(x,y,28,28),14,black);plate(centered(x,y,24,24),12,colors[i-Ink]);continue;
        }
        const bool picked=mMode==Mode::Picker && i==(mBinding<0?mDraftTool:mMap[mBinding]);
        const bool active=picked || mHeat[i]>.33f || i==Stick || i==Coat || (i==Motion && mMotion) ||
            (i==Sounds && gSavedSettings.getBOOL("AeloGraffitiSounds"));
        if(i==Close)
        {
            AeloRPDraw::icon(Icon::Close,centered(x,y,18,18),active?paint():milk);
            continue;
        }
        tape(r,active?paint():black,active?black:rgb(0xc2bcae),i%2?1:-1);
        if(mMode==Mode::Menu || mMode==Mode::Picker)
        {
            const S32 column=llclamp((x-mWork.mLeft)*3/llmax(1,mWork.getWidth()),0,2);
            const F32 progress=WildCard::unit((mPop-column*.11f)*1.7f);
            if(progress<1.f)tape(r,alt(),black,1,progress);
        }
        const auto& color=active?black:milk;
        if(i>=Loop && i<=Check)
        {
            label(titles[i],x,y+10,r.getWidth()-6,active?black:paint());
            label(titles[mMap[i-Loop]],x,y-11,r.getWidth()-6,color);
            continue;
        }
        std::string value=titles[i];
        if(i==Word)value=mWord==0?"LOVE":mWord==1?"ART":"YO!";
        if(i==Action)value=std::string("Opens  ")+titles[mDraftTool]+"  >";
        if(i==Assign)value=mMode==Mode::MapTags?"Try gestures":"Edit shortcuts";
        if(i==Motion || i==Sounds)value+=(i==Motion?mMotion:gSavedSettings.getBOOL("AeloGraffitiSounds"))?"  On":"  Off";
        label(value,x,y,r.getWidth()-10,color,r.getWidth()<108?.87f:.96f);
    }
}

void Hud::draw()
{
    if(!getVisible() || mW<=0 || mH<=0)return;
    if(mMode==Mode::Home)
    {
        station();platform();
        mural();doorNote();
        if(!mTag.empty())
        {
            const auto r=mDrag==Drag::Move?position(mCursor.x-mOffset.x,mCursor.y-mOffset.y):mBox[Custom];
            printInk(r,mTag,WildCard::smooth(mPop));
            if(mHeat[Custom]>.15f)
            {
                plate(centered(r.getCenterX(),r.mBottom-8,110,24),4,black);
                label(titles[mTool],r.getCenterX(),r.mBottom-8,105,paint());
            }
        }
        if(mLastTag>=0 && mFlight<1.f && !mDraft.empty())
        {
            const F32 t=WildCard::smooth(mFlight);
            const auto& target=mBox[mBox[mLastTag].isEmpty()?S32(Tools):mLastTag];
            const S32 w=ll_round(109.f*(1.f-t)+22.f);
            printInk(centered(ll_round(mOrigin.x+(target.getCenterX()-mOrigin.x)*t),
                 ll_round(mOrigin.y+(target.getCenterY()-mOrigin.y)*t+32.f*std::sin(t*3.14159f)),w,w/2),mDraft);
        }
        quickTags();
    }
    else dialog();
    if(mSpray<1.f)
    {
        for(S32 j=0;j<17;++j)
        {
            const F32 angle=2.4f*j,rad=(24.f+F32((17*j)%52))*(1.f-std::pow(1.f-mSpray,3.f));
            const S32 x=mBurst.x+ll_round(std::cos(angle)*rad),y=mBurst.y+ll_round(std::sin(angle)*rad-15.f*mSpray*mSpray);
            const S32 d=2+j%5;plate(centered(x,y,d,d),d*.5f,(j%2?paint():alt())%(1.f-mSpray));
        }
    }
    if(mNow<mHintUntil)
    {
        const S32 width=llmin(360,mW-20);
        const S32 y=overlayOpen() && mMode!=Mode::PlaceTag?mWork.mTop-37:mFloor+28;
        tape(centered(mW/2-8,y,width,34),black,paint());
        label(mHint,mW/2-8,y,width-12,milk,.91f);
    }
    LLPanel::draw();
}
} // namespace Graffiti

