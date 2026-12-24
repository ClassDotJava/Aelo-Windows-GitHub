// SPDX-License-Identifier: LGPL-2.1-only
// Drift • Orbit owns the one All tools directory. The studio is local to
// this panel, including its playback clock, search and camera treatment.
namespace Drift
{
#include "llaelodriftart.inc"

using Icon = AeloIcons::Icon;
using AurexaProfileDraw::Placed;
using AurexaProfileDraw::rounded;
using AurexaProfileDraw::mix;
using AeloAppearance::rgb;

constexpr const char* categories[] = {"Everything", "World", "Camera", "Avatar", "Social", "Create", "Sound", "Setup"};
struct Tool
{
    const char* name;
    S32 group;
    const char* copy;
    std::array<const char*,3> words;
    const char* sample;
    const char* slug;
    const char* command;
};
// Index is also the tile number on the contact sheet. Sample strings are
// captions in the preview, never viewer commands or user input.
constexpr std::array<Tool,20> catalogue{{
    {"Inventory",3,"Find saved items, folders and recent purchases.",
        {"Find it.","Sort it.","Wear it."},"open inventory /recent","inventory","inventory"},
    {"World Map",1,"Explore regions, drop a pin and teleport to a new place.",
        {"Find it.","Pin it.","Go there."},"map dream-isles --orbit","world-map","map"},
    {"Photo Studio",2,"Adjust the light, frame a shot and save a photograph.",
        {"Frame it.","Light it.","Shoot it."},"photo sunset --wide","photo-studio","snapshot"},
    {"Materialize",3,"See your avatar take shape in three dimensions.",
        {"Trace it.","Build it.","Reveal it."},"preview materialize --3d","materialize",""},
    {"Instant Replay",2,"Trim a moment from the last few seconds in-world.",
        {"Catch it.","Cut it.","Replay it."},"replay last 6s --trim","instant-replay",""},
    {"Themes",7,"Preview a new look across your entire workspace.",
        {"Try it.","Tune it.","Make it yours."},"theme drift --preview","themes","aurexa_theme"},
    {"Voice",6,"Check microphone levels and nearby voice volume.",
        {"Check in.","Tune in.","Speak."},"audio voice --monitor","voice","voice_controls"},
    {"Places",1,"Revisit landmarks and favorite destinations.",
        {"Browse.","Select.","Return."},"places show --favorites","places","places"},
    {"People",4,"See who is nearby or online in your friends list.",
        {"Find them.","Say hi.","Meet up."},"people list --nearby","people",""},
    {"Outfits",3,"Browse saved looks and pieces you already wear.",
        {"Pick it.","Style it.","Save it."},"outfits preview --saved","outfits","appearance"},
    {"Camera",2,"Set a focus point and smooth out camera motion.",
        {"Focus.","Pan.","Glide."},"camera orbit --smooth","camera","snapshot"},
    {"Weather",1,"Change the atmosphere with local rain, snow and fog.",
        {"Clouds.","Rain.","Glow."},"weather evening --rain","weather","aelo_weather"},
    {"Build Tools",5,"Position and align the objects in your scene.",
        {"Place it.","Align it.","Link it."},"build align --surface","build-tools","build"},
    {"Chat",4,"Switch between conversations, groups and nearby chat.",
        {"Listen.","Reply.","Connect."},"chat show --nearby","chat","chat"},
    {"Hair Physics",3,"Preview how hair and necklaces react to movement.",
        {"Move it.","Swing it.","Settle."},"physics motion --chain","hair-physics","aelo_accessory_motion"},
    {"Sky & Light",1,"Tune the sky, water and time of day for your scene.",
        {"Sunrise.","Midday.","Twilight."},"sky set --blue-hour","sky-light","aurexa_environment"},
    {"Music",6,"See what’s playing in your Spotify desktop app.",
        {"Pick it.","Mix it.","Listen."},"audio music --local","music","aelo_now_playing"},
    {"Poser",5,"Adjust joints and save a pose for a group photograph.",
        {"Turn.","Pose.","Hold."},"pose edit --joints","poser","aurexa_pose"},
    {"Quick Setup",7,"Adjust graphics and movement preferences.",
        {"View it.","Tune it.","Apply it."},"settings open --movement","quick-setup","preferences"},
    {"Teleport History",1,"Go back to the regions you visited most recently.",
        {"Look back.","Pick one.","Return."},"history list --places","teleport-history",""}
}};
constexpr S32 toolCount = S32(catalogue.size());
// While you play the stack starts with what is used most. Same tools, own order.
constexpr std::array<S32,toolCount> shelfOrder{13,0,9,1,2,8,5,7,15,16,6,10,4,17,12,11,14,3,19,18};

class Hud final : public SignaturePanel
{
    using Launch = std::function<bool(const std::string&,bool)>;
    enum class Page { World, Deck, Grid, Film };
    enum : S32
    {
        Region, Bearing, Mic, Stack, Find, ReturnWorld, ViewMode, Submit,
        Reel, Previous, Next, Index, Address, Preview, Back, LaunchTool, Playback,
        Tab, Tile=Tab+8, Count=Tile+toolCount,
        Scrub=Count, Zoom, Exposure, Tone, Shelf
    };
    static constexpr const char* labels[]={
        "Current place","World Map","Talk • Right-click for voice controls","The stack",
        "Search every tool","Return to world",
        "Switch between stack and index","Preview selection or launch from the studio","Play or stop the reel","Previous tool","Next tool",
        "Browse the index","Open tool in viewer","Preview tool","Back to collection",
        "Launch tool","Play or pause preview"
    };
    struct Position
    {
        F32 x=0.f,y=0.f,scale=1.f,angle=0.f,alpha=0.f;
        LLRect bounds() const { return centered(ll_round(x),ll_round(y),ll_round(220*scale),ll_round(375*scale)); }
        bool contains(F32 px,F32 py) const
        {
            const F32 a=angle*DEG_TO_RAD, c=std::cos(a), s=std::sin(a);
            px-=x;py-=y;
            return alpha>.10f && std::abs(px*c+py*s)<110.f*scale && std::abs(py*c-px*s)<187.5f*scale;
        }
    };

    Launch mRun;
    DriftArt mArt;
    Page mPage=Page::World, mCollection=Page::Deck;
    LLUUID mAccount;
    LLLineEditor* mInput=nullptr;
    std::array<LLButton*,Count> mButtons{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::array<S32,toolCount> mResults{};
    std::array<F32,3> mKnob{};
    std::array<std::string,toolCount> mKeywords;
    LLRect mFrame,mAll,mPill,mFrom;
    std::string mQuery,mHint;
    S32 mW=0,mH=0,mSize=toolCount,mIndex=1,mSelected=1,mHover=-1;
    S32 mGrab=-1,mStart=0,mReelStep=-1;
    F32 mScale=1.f,mPos=1.f,mOrigin=1.f,mClock=0.f,mAge=0.f,mTime=0.f,mReelTime=0.f,mTilt=16.f;
    // The HUD while you play.
    struct Spring
    {
        F32 value=0.f,speed=0.f;
        operator F32() const {return value;}
        // A little past its mark, then still. Small steps keep any frame rate alike.
        void follow(F32 goal,F32 dt,F32 stiff,F32 damp)
        {
            if(dt>1.f){value=goal;speed=0.f;return;}
            for(F32 left=dt;left>0.f;left-=.008f)
            {
                const F32 h=llmin(left,.008f);
                speed+=((goal-value)*stiff-speed*damp)*h;
                value+=speed*h;
            }
            if(std::abs(goal-value)<.0004f && std::abs(speed)<.004f){value=goal;speed=0.f;}
        }
    };
    std::array<Spring,toolCount> mLift{};
    Spring mWake,mStir;
    LLRect mBar;
    S32 mDrop=0;
    F64 mTopUntil=0.,mLowUntil=0.;
    F32 mHeading=0.f,mTalk=0.f,mShelf=0.f,mShelfStart=0.f,mInfoShow=0.f,mHero=0.f,mHeroAge=0.f,mTabFrom=0.f,mTabTo=0.f;
    S32 mUnread=0,mShelfGoal=0,mInfo=-1,mInfoLast=-1,mHeld=-1;
    std::string mWhere,mHour,mSeen;
    F64 mNow=0.,mHintUntil=0.,mStatusAt=0.,mHeroUntil=0.,mIntroUntil=0.;
    bool mMoving=false,mPaused=false,mDrag=false,mVoice=false,mCovered=false,mFocused=false;

    static F32 unit(F32 v) {return llclamp(v,0.f,1.f);}
    static F32 ease(F32 v) {const F32 k=1.f-unit(v);return 1.f-k*k*k;}
    static LLRect box(S32 x,S32 y,S32 w,S32 h) {return LLRect(x,900-y,x+w,900-y-h);}
    LLRect screen(const LLRect& r) const
    {
        return LLRect(mFrame.mLeft+ll_round(r.mLeft*mScale),mFrame.mBottom+ll_round(r.mTop*mScale),
                      mFrame.mLeft+ll_round(r.mRight*mScale),mFrame.mBottom+ll_round(r.mBottom*mScale));
    }
    F32 localX(S32 x) const {return (x-mFrame.mLeft)/mScale;}
    F32 localY(S32 y) const {return (y-mFrame.mBottom)/mScale;}
    static std::string number(S32 n) {return (n<10?"0":"")+std::to_string(n);}
    static std::string upper(std::string v) {LLStringUtil::toUpper(v);return v;}
    static std::string lower(std::string v) {LLStringUtil::toLower(v);return v;}
    static std::string region()
    {
        if(AurexaRLV::blocked("showloc"))return "Location hidden";
        const auto* r=gAgent.getRegion();
        return r?r->getName():"World";
    }
    static std::string parcel()
    {
        if(AurexaRLV::blocked("showloc"))return "Second Life";
        const auto* p=LLViewerParcelMgr::getInstance()->getAgentParcel();
        return p?p->getName():"";
    }
    void sound(const char* cue) const
    {
        if(mReelStep<0 && gSavedSettings.getBOOL("AeloDriftSounds"))AurexaAudio::playSignature(cue);
    }
    void hint(const std::string& s) {mHint=s;mHintUntil=LLFrameTimer::getElapsedSeconds()+2.6;}
    void stopVoice()
    {
        if(mVoice){mVoice=false;mRun("speak",true);}
    }
    void release()
    {
        mGrab=-1;mDrag=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void stopReel() {mReelStep=-1;}
    void page(Page next)
    {
        release(); stopVoice();
        if(mInput->hasFocus())mInput->setFocus(false);
        mPage=next;mAge=0.f;mHover=-1;
        mHeat.fill(0.f);
        setMouseOpaque(overlayOpen());
        if(next==Page::World)
        {
            stopReel();
            if(hasFocus())setFocus(false);
            mArt.rest();
        }
    }
    // Rank and tool ID differ during a search. The deck advances by rank
    // while the art, actions and keyboard focus stay attached to the ID.
    void results()
    {
        mSize=0;mIndex=0;
        std::string query=lower(mQuery);
        LLStringUtil::trim(query);
        for(S32 i=0;i<toolCount;++i)
        {
            if(!query.empty() && mKeywords[i].find(query)==std::string::npos)continue;
            if(i==mSelected)mIndex=mSize;
            mResults[mSize++]=i;
        }
        if(mSize)mSelected=mResults[mIndex];
        mPos=F32(mIndex);
    }
    void resetSearch()
    {
        mQuery.clear();
        mInput->setText(mQuery);
        results();
    }
    void browse(Page next)
    {
        mCollection=next;
        page(next);
        mPos=F32(mIndex);
    }
    void choose(S32 rank)
    {
        if(!mSize)return;
        mIndex=llclamp(rank,0,mSize-1);
        mSelected=mResults[mIndex];
    }
    void film(S32 rank)
    {
        if(!mSize)return;
        mFrom=mPage==Page::Grid?cell(rank):mPage==Page::Deck?position(rank).bounds():LLRect();
        choose(rank);mPos=F32(mIndex);
        page(Page::Film);
        mPaused=!mMoving;mKnob.fill(0.f);mTime=0.f;
        sound("open");
    }
    void step(S32 direction)
    {
        if(mSize<2)return;
        const S32 rank=(mIndex+direction+mSize)%mSize;
        if(mPage==Page::Film)film(rank);
        else
        {
            if(std::abs(mIndex-rank)>1)mPos=F32(rank)-direction*.8f;
            choose(rank);sound("slide");
        }
    }
    void toWorld() {page(Page::World);sound("close");}
    void back()
    {
        if(mPage==Page::Film){browse(mCollection);sound("close");}
        else toWorld();
    }
    void launch(S32 id)
    {
        if(id<0 || id>=toolCount)return;
        const bool hidden=((id==0 || id==9) && AurexaRLV::blocked("showinv")) ||
            ((id==1 || id==7 || id==19) && AurexaRLV::blocked("showloc")) ||
            (id==1 && AurexaRLV::blocked("showworldmap")) || (id==8 && AurexaRLV::blocked("shownames"));
        if(hidden){hint("This tool is restricted");return;}
        const auto& tool=catalogue[id];
        page(Page::World);
        sound("open");
        switch(id)
        {
            case 3: LLFloaterReg::showInstance("aelo_settings",LLSD("avatar"),true);return;
            case 4: LLFloaterReg::showInstance("aelo_replay");return;
            case 8: LLFloaterReg::showInstance("aelo_people");return;
            case 19:
                LLFloaterSidePanelContainer::showPanel("places",LLSD().with("type","open_teleport_history_tab"));
                return;
            default:if(!mRun(tool.command,false))hint(std::string(tool.name)+" is unavailable");
        }
    }

    void search()
    {
        const auto text=mInput->getText();
        if(text==mQuery)return;
        stopReel();release();
        mQuery=text;results();
        if(mPage==Page::Film)
        {
            browse(Page::Grid);
            mInput->setFocus(true);
        }
    }
    void activate(S32 id)
    {
        const bool playing=mReelStep>=0;
        stopReel();
        if(id>=Tile)
        {
            for(S32 i=0;i<mSize;++i)if(mResults[i]==id-Tile){film(i);break;}
            return;
        }
        if(id>=Tab && !overlayOpen())
        {
            // The tabs turn the stack to the next tool of their kind.
            const S32 group=id-Tab;
            if(!group){resetSearch();browse(Page::Grid);sound("grid");return;}
            const S32 first=shelved(mShelfGoal).group==group?mShelfGoal+1:0;
            for(S32 i=0;i<toolCount;++i)
            {
                const S32 rank=(first+i)%toolCount;
                if(shelved(rank).group==group){mShelfGoal=rank;break;}
            }
            sound("slide");return;
        }
        if(id>=Tab)
        {
            // A category cycles through its cards in the full deck. It
            // never strands the visitor in a one-card filtered stack.
            const S32 group=id-Tab;
            resetSearch();
            if(!group){browse(Page::Grid);sound("grid");return;}
            const S32 first=mPage==Page::Deck && catalogue[mSelected].group==group?mIndex+1:0;
            for(S32 i=0;i<mSize;++i)
            {
                const S32 rank=(first+i)%mSize;
                if(catalogue[mResults[rank]].group==group){choose(rank);break;}
            }
            if(mPage!=Page::Deck)browse(Page::Deck);
            sound("slide");return;
        }
        switch(id)
        {
            case Stack: settings();break;
            case Find:
                settings();browse(Page::Grid);layout(-1,-1);
                mInput->setFocus(true);break;
            case Region: launch(7);break;
            case Bearing: launch(1);break;
            case Mic: if(!LLVoiceClient::getInstance()->voiceEnabled())launch(6);break;
            case ReturnWorld: toWorld();break;
            case Back: back();break;
            case ViewMode:
                if(mPage==Page::Film)back();
                else {browse(mPage==Page::Grid?Page::Deck:Page::Grid);sound("grid");}
                break;
            case Submit:
                search();
                if(!mSize){hint("No matching tools");break;}
                if(mPage==Page::Film)launch(mSelected);else film(mIndex);
                break;
            case Preview: film(mIndex);break;
            case Address: case LaunchTool: if(mSize)launch(mSelected);break;
            case Index: browse(Page::Grid);sound("grid");break;
            case Previous: step(-1);break;
            case Next: step(1);break;
            case Playback:
                if(mMoving){mPaused=!mPaused;sound("slide");}
                else hint("Enable interface and Drift motion to play");
                break;
            case Reel:
                if(playing)break;
                if(!mMoving){hint("Enable interface and Drift motion to play");break;}
                resetSearch();mIndex=mSelected=0;browse(Page::Deck);
                sound("open");mReelStep=0;mReelTime=0.f;break;
            default:break;
        }
    }
    // This choreography only changes the preview. It cannot execute any tool.
    void reel(F32 dt)
    {
        static constexpr struct Cue {F32 at;S32 card;} cues[]={
            {.48f,1},{.87f,2},{1.27f,3},{1.68f,4},{2.16f,1},{2.96f,-1},
            {6.75f,-2},{7.f,3},{7.3f,5},{7.5f,7},{7.75f,9},{7.95f,11},
            {8.18f,14},{8.45f,16},{8.72f,18},{9.f,19},{9.63f,-3},{11.38f,-4}
        };
        mReelTime+=dt;
        while(mReelStep>=0 && mReelStep<S32(std::size(cues)) && mReelTime>=cues[mReelStep].at)
        {
            const S32 card=cues[mReelStep++].card;
            if(card>=0)choose(card);
            else if(card==-1)film(mIndex);
            else if(card==-2)browse(Page::Deck);
            else if(card==-3)browse(Page::Grid);
            else stopReel();
        }
        if(mPage==Page::Film)
        {
            mKnob[0]=.72f*ease((mReelTime-3.65f)/1.2f);
            mKnob[1]=.52f*ease((mReelTime-4.07f)/1.2f);
            mKnob[2]=ease((mReelTime-4.5f)/1.3f);
        }
    }

    Position position(S32 rank) const
    {
        const F32 d=F32(rank)-mPos, q=std::abs(d);
        const F32 s=llmax(.58f,1.f-.078f*llmin(q,5.f)-.019f*llmax(0.f,q-5.f));
        const F32 dx=d>=0.f?102.f*(1.f-std::pow(.87f,d))/.13f+122.f*(1.f-s):d*141.f;
        const F32 dy=(llmin(1.8f,q)*.028f+llmin(q,7.f)*.008f+.33f*(1.f-s))*375.f;
        const F32 lift=mHeat[Tile+mResults[rank]];
        return {175.f+dx,543.f-187.5f-dy+lift*9.f,s,
                -(llclamp(d,-1.f,1.f)*2.9f+1.25f)*mTilt/16.f+lift,
                d<0.f?unit(1.f+d*.68f):unit(1.f-(q-7.f)*.32f)};
    }
    S32 cardAt(S32 x,S32 y) const
    {
        if(mPage!=Page::Deck || !mSize || !mFrame.pointInRect(x,y))return -1;
        const F32 px=localX(x),py=localY(y);
        if(box(590,336,278,354).pointInRect(ll_round(px),ll_round(py)))return -1;
        for(S32 i=0;i<mSize;++i)if(position(i).contains(px,py))return i;
        return -1;
    }
    LLRect cell(S32 rank) const
    {
        const S32 x=20+rank%5*170;
        const S32 y=199+rank/5*144;
        const F32 enter=mMoving?ease((mAge-.037f*rank)/.42f):1.f;
        return box(x,y+ll_round(21.f*(1.f-enter)-5.f*mHeat[Tile+mResults[rank]]),160,135);
    }
    static LLRect control(S32 id)
    {
        return id==Scrub?box(93,471,471,79):box(596,434+(id-Zoom)*43,264,28);
    }
    void adjust(S32 id,S32 x)
    {
        const auto r=control(id);
        const F32 t=unit((localX(x)-r.mLeft-8.f)/(r.getWidth()-16.f));
        if(id==Scrub){mTime=t*5.999f;mPaused=true;}
        else mKnob[id-Zoom]=t;
    }
    void worldLayout()
    {
        const S32 w=mW,h=mH;
        const S32 y=h-edge-barTall/2;
        // The bar grows out of the island in the middle.
        const S32 ruler=w>=420?190:0,open=llmin(w-2*edge,1120),closed=ruler+96;
        const S32 half=across(closed,open,mWake)/2;
        mBar=LLRect(w/2-half,h-edge,w/2+half,h-edge-barTall);
        mBox[Stack]=LLRect(mBar.mLeft+5,y+19,mBar.mLeft+5+across(38,126,mWake),y-19);
        mBox[Mic]=LLRect(mBar.mRight-5-across(38,124,mWake),y+19,mBar.mRight-5,y-19);
        const bool room=open>=860;
        if(ruler && (room || mWake<.35f))mBox[Bearing]=centered(w/2,y,across(ruler,open>=1080?300:220,room?mWake:0.f),40);
        const S32 from=mBox[Stack].mRight+6,to=mBox[Bearing].isEmpty()?mBox[Mic].mLeft-10:mBox[Bearing].mLeft-14;
        if(mWake>.65f && to-from>=70)mBox[Find]=LLRect(from,y+19,llmin(from+360,to),y-19);
        // The place card steps down only while the bar is above it.
        const S32 name=llceil(face(Face::Bold,14.f).width(region()))+58;
        const S32 card=across(llclamp(name,110,220),262,mWake),tall=across(36,64,mWake);
        mDrop=ll_round((barTall+10)*unit((edge+card+14.f-mBar.mLeft)/90.f));
        if(mHero<.5f && h>=360)
            mBox[Region]=LLRect(edge,h-edge-mDrop,edge+llmin(card,w-2*edge),h-edge-mDrop-tall);

        static constexpr S32 widths[]={96,66,78,70,64,68,68,66};
        const S32 group=shelved(llclamp(ll_round(mShelf),0,toolCount-1)).group;
        S32 tabs=0,full=edge+5;
        while(tabs<8 && full+widths[tabs]<w-edge-134)full+=widths[tabs++]+2;
        const S32 tucked=edge+5+widths[group];
        mPill=LLRect(edge,edge+barTall,across(tucked,full+6,mStir)+124,edge);
        mAll=centered(mPill.mRight-24,mPill.getCenterY(),38,38);
        S32 x=edge+5;
        for(S32 i=0;i<8;++i)
        {
            const bool there=i<tabs && mStir>.65f;
            const S32 at=i==group?across(edge+5,i<tabs?x:edge+5,mStir):x;
            if(there || i==group)mBox[Tab+i]=LLRect(at,mPill.mTop-5,at+widths[i],mPill.mBottom+5);
            x+=widths[i]+2;
        }
    }
    static LLRect categoryBox(S32 id)
    {
        static constexpr S32 widths[]={104,68,82,73,67,69,69,70};
        S32 x=25;
        for(S32 i=0;i<id;++i)x+=widths[i]+1;
        return box(x,840,widths[id],38);
    }
    void studioLayout()
    {
        const bool filmPage=mPage==Page::Film;
        mScale=llclamp(llmin((mW-18)/880.f,(mH-18)/900.f),.1f,1.10f);
        mFrame=centered(mW/2,mH/2,ll_round(880*mScale),ll_round(900*mScale));
        const auto place=[this](S32 id,const LLRect& r){mBox[id]=screen(r);};
        place(ReturnWorld,box(736,6,124,36));
        place(ViewMode,box(25,54,114,38));
        place(Submit,box(817,54,38,38));
        const auto entry=screen(box(170,54,581,38));
        if(mInput->getRect()!=entry)mInput->setShape(entry);
        place(Reel,box(20,779,100,40));
        if(mSize>1)
        {
            place(Previous,box(782,781,36,36));
            place(Next,box(822,781,36,36));
        }
        for(S32 i=0;i<8;++i)place(Tab+i,categoryBox(i));
        if(!mSize)return;
        if(filmPage)
        {
            place(Back,box(827,108,33,33));
            place(LaunchTool,box(723,679,117,37));
            place(Playback,box(508,396,36,36));
        }
        else if(mPage==Page::Deck)
        {
            place(Index,box(766,349,85,40));
            place(Address,box(602,559,140,109));
            place(Preview,box(761,623,84,38));
        }
        else for(S32 i=0;i<mSize;++i)
        {
            if(!mMoving || mAge>.037f*i)place(Tile+mResults[i],cell(i));
        }
    }
    void layout(S32 x,S32 y)
    {
        mBox.fill(LLRect());mAll=LLRect();
        if(overlayOpen())studioLayout();else worldLayout();
        if(mInput->getVisible()!=overlayOpen())mInput->setVisible(overlayOpen());
        mHover=-1;
        for(S32 i=0;i<Count;++i)
        {
            auto* b=mButtons[i];
            const bool show=!mBox[i].isEmpty();
            if(b->getVisible()!=show)b->setVisible(show);
            if(!show)continue;
            if(mBox[i]!=b->getRect())b->setShape(mBox[i]);
            if(!mCovered && mBox[i].pointInRect(x,y))mHover=i;
        }
        if(!mCovered && mHover<0)
        {
            const S32 rank=cardAt(x,y);
            if(rank>=0)mHover=Tile+mResults[rank];
        }
    }

public:
    Hud(const LLPanel::Params& p,Launch run):SignaturePanel(p),mRun(std::move(run))
    {
        setFollowsAll();setFocusRoot(true);
        static_assert(std::size(labels)==Tab);
        for(S32 i=0;i<toolCount;++i)
        {
            const auto& t=catalogue[i];
            mKeywords[i]=lower(std::string(t.name)+" "+categories[t.group]+" "+t.copy+" "+t.slug);
        }
        for(S32 i=0;i<Count;++i)
        {
            const std::string caption=i<Tab?labels[i]:i<Tile?std::string("Category • ")+categories[i-Tab]:
                std::string("Preview • ")+catalogue[i-Tile].name;
            auto* b=headerHitControl(*this,caption,[this,i]{activate(i);},false);
            b->setVisible(false);mButtons[i]=b;
        }
        mButtons[Mic]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mVoice=mRun("speak",false);
        });
        mButtons[Mic]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        LLLineEditor::Params edit;
        edit.name("Search Drift tools");
        edit.font(LLFontGL::getFontSansSerif());
        edit.max_length.bytes(100);edit.commit_on_focus_lost(false);edit.draw_focus_border(false);
        edit.text_color(LLUIColor(rgb(0x101014)));edit.cursor_color(LLUIColor(rgb(0x285eff)));
        mInput=LLUICtrlFactory::create<LLLineEditor>(edit);
        mInput->setBgImage(LLUI::getUIImage("AurexaTransparent"));
        mInput->setBgImageFocused(LLUI::getUIImage("AurexaTransparent"));
        mInput->setTextPadding(6,0);
        mInput->setCommitCallback([this](LLUICtrl*,const LLSD&){activate(Submit);});
        mInput->setVisible(false);addChild(mInput);
        results();
    }
    void sleep() override
    {
        page(Page::World);
        mArt.clear();
        mShelf=F32(mShelfGoal=0);mInfo=mInfoLast=-1;mInfoShow=mHero=0.f;mSeen.clear();
        mWake=mStir={};mTopUntil=mLowUntil=0.;
        resetSearch();mInput->setVisible(false);
        for(auto* b:mButtons)b->setVisible(false);
        mNow=mHintUntil=0.;mAccount.setNull();mClock=mTime=0.f;
        mCollection=Page::Deck;mSelected=1;results();
    }
    bool pauseForMode() override
    {
        page(Page::World);
        mNow=0.;
        return true;
    }
    bool overlayOpen() const override {return mPage!=Page::World;}
    S32 height() const override {return edge+barTall+6;}
    S32 stackEnd() const override {return mW>=900 && mH>=360?shelfEnd():0;}
    LLRect voiceBox() const override {return overlayOpen()?LLRect():mBox[Mic];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return overlayOpen()?LLRect():mAll;}
    void settings() override
    {
        stopReel();resetSearch();browse(Page::Deck);sound("open");
        gFocusMgr.setKeyboardFocus(this);
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override
    {
        const F64 now=LLFrameTimer::getElapsedSeconds();
        const F32 dt=mNow?llclamp(F32(now-mNow),0.f,.12f):0.f;
        mNow=now;
        const S32 w=getRect().getWidth(),h=getRect().getHeight();
        mFocused=gFocusMgr.getAppHasFocus();
        mCovered=covered || !mFocused;
        if(fresh || !mFocused || w!=mW || h!=mH){release();stopVoice();}
        if(mVoice && !mButtons[Mic]->hasMouseCapture())stopVoice();
        mW=w;mH=h;
        if(mAccount!=gAgentID)
        {
            if(mAccount.notNull())sleep();
            mAccount=gAgentID;
            if(mAccount.notNull())browse(Page::Deck);
        }
        mMoving=!AeloAppearance::tokens.reduceMotion && AeloAppearance::tokens.premiumMotion &&
                gSavedSettings.getBOOL("AeloDriftMotion");
        if(!mMoving)stopReel();
        if(overlayOpen())search();
        mTilt=llclamp(gSavedSettings.getF32("AeloDriftTilt"),0.f,30.f);
        const F32 speed=llclamp(gSavedSettings.getF32("AeloDriftPace"),60.f,160.f)*.01f;
        const F32 elapsed=mFocused && mMoving?dt*speed:0.f;
        if(elapsed>0.f){mClock=std::fmod(mClock+elapsed,60.f);mAge+=elapsed;}
        if(overlayOpen() && elapsed>0.f)
        {
            if(mReelStep>=0)reel(elapsed);
            if(mPage==Page::Film && !mPaused)mTime=std::fmod(mTime+elapsed,6.f);
        }
        if(!mMoving)mAge=10.f;
        if(mGrab<Tile || mGrab>=Count)
            mPos+=(F32(mIndex)-mPos)*(mMoving?1.f-std::exp(-elapsed*13.f):1.f);
        if(fresh)mIntroUntil=now+4.;
        if(!overlayOpen())status(now,dt,fresh);
        layout(mouse.mX,mouse.mY);
        if(!overlayOpen())play(mouse.mX,mouse.mY,now,mMoving?dt*speed:9.f);
        for(S32 i=0;i<Count;++i)
        {
            const F32 goal=(i==mHover || mButtons[i]->hasFocus())?1.f:0.f;
            mHeat[i]+=(goal-mHeat[i])*(mMoving?1.f-std::exp(-elapsed*18.f):1.f);
        }
    }
    // Where you are, which way you look, who wrote and how loud you are.
    void status(F64 now,F32 dt,bool fresh)
    {
        const auto& ahead=LLViewerCamera::getInstance()->getAtAxis();
        mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(ahead.mV[VX],ahead.mV[VY])*RAD_TO_DEG,
                                             mMoving && !fresh?1.f-std::exp(-dt*16.f):1.f);
        const F32 level=voiceOn() && gAgentID.notNull()?LLVoiceClient::getInstance()->getCurrentPower(gAgentID)*3.5f:0.f;
        const F32 loud=std::isfinite(level)?unit(level):0.f;
        mTalk+=(loud-mTalk)*(mMoving?1.f-std::exp(-dt*(loud>mTalk?30.f:8.f)):1.f);
        if(now<mStatusAt)return;
        mStatusAt=now+.5;
        const S32 unread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        if(unread>mUnread && !mSeen.empty())
            hint(std::string("Chat  \xE2\x86\x92  ")+std::to_string(unread)+(unread==1?" new message":" new messages"));
        mUnread=unread;
        LLSD args;args["datetime"]=S32(time_corrected());
        mHour=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt]":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt]";
        LLStringUtil::format(mHour,args);
        const bool hidden=AurexaRLV::blocked("showloc") || !gAgent.getRegion();
        const LLVector3 at=hidden?LLVector3():gAgent.getPositionAgent();
        mWhere=hidden?"Second Life":llformat("%d, %d, %d",ll_round(at.mV[VX]),ll_round(at.mV[VY]),ll_round(at.mV[VZ]));
        const std::string here=region()+"/"+parcel();
        if(hidden || parcel().empty() || here==mSeen)return;
        mSeen=here;mHeroAge=0.f;mHeroUntil=now+4.4;
        sound("arrive");
    }
    // Comes forward for the pointer and steps back a moment after it leaves.
    void wake(S32 x,S32 y,F64 now,F32 dt)
    {
        const auto near_=[x,y](LLRect r,S32 reach){r.stretch(reach);return !r.isEmpty() && r.pointInRect(x,y);};
        const bool stay=!gSavedSettings.getBOOL("AeloDriftTuck") || now<mIntroUntil;
        const LLRect stack(0,shelfFoot+ll_round(between(58.f,178.f,mStir)),mStir>.5f?shelfEnd():mPill.mRight,0);
        const bool top=!mCovered && (near_(mBar,mWake>.5f?30:22) || near_(mBox[Region],14) || y>=mH-5);
        const bool low=!mCovered && (near_(mPill,mStir>.5f?24:12) || stack.pointInRect(x,y) || (mInfo>=0 && near_(infoBox(),16)) ||
                                     (y>=0 && y<5 && x<mPill.mRight));
        if(top || stay || mVoice)mTopUntil=now+1.1;
        if(low || stay || mGrab==Shelf)
        {
            if(now>=mLowUntil && low && mStir<.3f)sound("fan");
            mLowUntil=now+1.3;
        }
        mWake.follow(now<mTopUntil?1.f:0.f,dt,190.f,24.f);
        mStir.follow(now<mLowUntil?1.f:0.f,dt,190.f,23.f);
    }
    // Everything that follows the pointer or settles into place.
    void play(S32 x,S32 y,F64 now,F32 dt)
    {
        const auto follow=[dt](F32& value,F32 goal,F32 rate){value+=(goal-value)*(1.f-std::exp(-dt*rate));};
        if(mGrab!=Shelf)follow(mShelf,F32(mShelfGoal),9.f);
        wake(x,y,now,dt);
        const S32 over=mCovered || (mGrab==Shelf && mDrag)?-1:shelfAt(x,y);
        // Moving across to the information card keeps it open.
        if(over>=0 && mStir>.6f)
        {
            if(mInfo!=over)sound("peek");
            mInfo=mInfoLast=over;
        }
        else if(mInfo>=0 && !(!mCovered && mGrab!=Shelf && mInfoShow>.4f && infoBox().pointInRect(x,y)))mInfo=-1;
        follow(mInfoShow,mInfo>=0?1.f:0.f,14.f);
        for(S32 i=0;i<toolCount;++i)mLift[i].follow(i==mInfo?1.f:0.f,dt,300.f,24.f);
        mHeroAge+=dt;
        follow(mHero,now<mHeroUntil?1.f:0.f,now<mHeroUntil?9.f:5.f);
        const auto& tab=mBox[Tab+shelved(llclamp(ll_round(mShelf),0,toolCount-1)).group];
        const bool none=tab.isEmpty();
        follow(mTabFrom,none?mTabFrom:F32(tab.mLeft),13.f);
        follow(mTabTo,none?mTabFrom:F32(tab.mRight),13.f);
    }
    bool key(KEY code,MASK mask,bool repeated) override
    {
        if(!mFocused || (gFocusMgr.getKeyboardFocus() && !hasFocus()))return false;
        if(code=='K' && mask==MASK_CONTROL && !repeated && (!mCovered || overlayOpen()))
        {
            stopReel();
            if(!overlayOpen())settings();
            layout(-1,-1);mInput->setFocus(true);mInput->selectAll();return true;
        }
        if(mask!=MASK_NONE || !overlayOpen())return false;
        if(code==KEY_ESCAPE)
        {
            if(repeated)return true;
            if(mGrab>=0)release();
            else if(mReelStep>=0)stopReel();
            else if(mInput->hasFocus() || !mQuery.empty()){resetSearch();mInput->setFocus(false);}
            else back();
            return true;
        }
        if(mInput->hasFocus() || mGrab>=0)return false;
        if(code==KEY_LEFT || code==KEY_RIGHT){stopReel();step(code==KEY_LEFT?-1:1);return true;}
        if(gFocusMgr.getKeyboardFocus() && gFocusMgr.getKeyboardFocus()!=this)return false;
        if(code==KEY_RETURN){if(!repeated)activate(mPage==Page::Film?LaunchTool:Preview);return true;}
        if(code==' ' && mPage==Page::Film){if(!repeated)activate(Playback);return true;}
        return false;
    }
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(overlayOpen())
        {
            if(!mFrame.pointInRect(x,y)){toWorld();return true;}
            if(!mInput->getRect().pointInRect(x,y))gFocusMgr.setKeyboardFocus(this);
            if(mPage==Page::Film)
                for(S32 i=Scrub;i<=Tone;++i)if(screen(control(i)).pointInRect(x,y))
                {
                    stopReel();mGrab=i;gFocusMgr.setMouseCapture(this);adjust(i,x);return true;
                }
            const S32 rank=cardAt(x,y);
            if(rank>=0)
            {
                stopReel();mInput->setFocus(false);mGrab=Tile+rank;mOrigin=mPos;mStart=x;mDrag=false;
                gFocusMgr.setMouseCapture(this);return true;
            }
            if(mInput->getRect().pointInRect(x,y))stopReel();
        }
        else if(const S32 rank=shelfAt(x,y);rank>=0 || (mInfo>=0 && infoBox().pointInRect(x,y)))
        {
            AurexaAudio::reserveSignatureClick();
            mGrab=Shelf;mHeld=rank>=0?rank:mInfo;mShelfStart=mShelf;mStart=x;mDrag=false;
            gFocusMgr.setMouseCapture(this);return true;
        }
        for(const auto& r:mBox)if(!r.isEmpty() && r.pointInRect(x,y)){AurexaAudio::reserveSignatureClick();break;}
        return LLPanel::handleMouseDown(x,y,mask) || overlayOpen();
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mGrab==Shelf)
        {
            if(std::abs(x-mStart)>5)mDrag=true;
            if(mDrag)mShelf=llclamp(mShelfStart+(mStart-x)/66.f,0.f,F32(toolCount-1));
            return true;
        }
        if(!overlayOpen())
        {
            if(shelfAt(x,y)<0 && !(mInfo>=0 && infoBox().pointInRect(x,y)))return LLPanel::handleHover(x,y,mask);
            getWindow()->setCursor(UI_CURSOR_HAND);return true;
        }
        if(mGrab>=Scrub){adjust(mGrab,x);return true;}
        if(mGrab>=Tile)
        {
            if(std::abs(x-mStart)>4)mDrag=true;
            if(mDrag)mPos=llclamp(mOrigin+(mStart-x)/(118.f*mScale),0.f,F32(mSize-1));
            return true;
        }
        if(cardAt(x,y)>=0){getWindow()->setCursor(UI_CURSOR_HAND);return true;}
        return LLPanel::handleHover(x,y,mask) || overlayOpen();
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mGrab<0)return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
        handleHover(x,y,mask);
        const S32 held=mGrab;
        const bool drag=mDrag;
        release();
        if(held==Shelf)
        {
            if(drag){mShelfGoal=llclamp(ll_round(mShelf),0,toolCount-1);sound("slide");}
            else if(mHeld>=0 && (shelfAt(x,y)==mHeld || infoBox().pointInRect(x,y)))launch(shelfOrder[mHeld]);
            mHeld=-1;
            return true;
        }
        if(held>=Scrub){sound("slide");return true;}
        const S32 rank=held-Tile;
        if(drag)
        {
            const F32 distance=mPos-mOrigin;
            const S32 steps=std::abs(distance)<.22f?0:llmax(1,ll_round(std::abs(distance)));
            choose(ll_round(mOrigin)+(distance<0.f?-steps:steps));sound("slide");
        }
        else if(cardAt(x,y)==rank)
        {
            if(rank==mIndex)film(rank);
            else {choose(rank);sound("slide");}
        }
        return true;
    }
    void onMouseCaptureLost() override
    {
        mGrab=-1;mDrag=false;LLPanel::onMouseCaptureLost();
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(!overlayOpen() && mBox[Mic].pointInRect(x,y)){launch(6);return true;}
        return LLPanel::handleRightMouseDown(x,y,mask) || overlayOpen();
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(!overlayOpen())
        {
            // Over the cards the wheel turns the stack. Elsewhere it zooms the camera.
            if(!clicks || (shelfAt(x,y)<0 && !mPill.pointInRect(x,y)))return false;
            const S32 goal=llclamp(mShelfGoal+(clicks>0?1:-1),0,toolCount-1);
            if(goal!=mShelfGoal){mShelfGoal=goal;sound("slide");}
            return true;
        }
        if(mGrab<0 && clicks && mFrame.pointInRect(x,y)){stopReel();step(clicks>0?1:-1);}
        return true;
    }

#include "llaelodriftpaint.inc"
#include "llaelodriftworld.inc"
};
} // namespace Drift
