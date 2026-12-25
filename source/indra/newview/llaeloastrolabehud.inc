// SPDX-License-Identifier: LGPL-2.1-only
// MERIDIAN. The watch, its two golden wings, the hanging sky chart and the
// star chart. Turn the watch, and the great astrolabe rises in the sky and the
// day turns with your hand, for you only. What it draws into the world is in
// llaelotriopass.cpp and interface/aelomeridian.glsl; the sky itself is turned
// in llaelomeridiansky.h. Its windows keep AeloNativePremium::Meridian.
namespace Astrolabe
{
using namespace AeloTrioKit;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
using Type=SignaturePiece::Face;
namespace Clock=AeloMeridianClock;
namespace Above=AeloMeridianSky;
namespace Hours=AeloNativePremium::Meridian;
namespace Art
{
#include "llaelomeridianart.inc"
}

const auto ivory=rgb(0xfffdf2),gilt=rgb(0xe8be70),bright=rgb(0xffecb8),bronze=rgb(0x865622),night_=rgb(0x040c1a);
constexpr F32 WIDE=1598.f,HIGH=838.f;
// The rail of the wings, the finer one over it, the lip of the chart and the
// quarter circles in the corners. The golden paintings follow the same lines.
constexpr F32 WingFrom=60.f,WingSpan=530.f,Span=404.f,Deep=108.f,Pitch=61.f,Radius=92.f;
inline F32 rise(F32 u) {return 78.f+94.f*(1.f-std::sqrt(llmax(0.f,1.f-.9f*u*u)))/.68377f;}
inline F32 bow(F32 u) {return rise(u)+46.f*4.f*u*(1.f-u);}
inline F32 drop(F32 u) {return 8.f+(Deep-8.f)*(1.f-u*u);}
inline F32 quarter(F32 u) {return 98.f+Pitch*1.32f*std::sqrt(llmax(0.f,1.f-u*u));}
inline F32 leaf(F32 u) {const F32 d=llmax(0.f,(u-.8f)/.2f);return 82.f+15.f*std::sin(u*F_PI*1.37f)-64.f*d*d;}
inline F32 land(F32 v) {v=1.f-unit(v);return 1.f-v*v*v;}
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.5f);}
inline F32 unitOf(S32 w,S32 h) {return llmin(fitOf(w,h).now(),w/1240.f);}
inline S32 headerHeight(S32 w,S32 h) {return ll_round(132.f*unitOf(w,h));}

class Hud final : public SignaturePanel
{
    enum : S32
    {
        Key,Nav=Key+10,Snd=Nav+4,Hour=Snd+4,Top=Hour+7,Me=Top+4,Bell,Medals,
        Home=Medals,Place,Wallet,Now,Frames,Rim,Middle,Chart,Sale,Free,Sliver,Close,Choice,
        Motion=Choice,Sound,World,Turn,People,Air,Quiet,Back,Size,Look,Count,None=-1
    };
    enum Lane : S32 {West,East,Lip,Wings,Lanes};
    enum Grab : S32 {Nothing,TheRim,TheMiddle,TheSun,TheLip};
    static constexpr Tool tools[]={Inventory,Outfits,AeloTrioKit::People,Chat,Places,Camera,Sky,Themes,Mixer,ToolCount};
    static constexpr const char* names[]={"Inventory","Outfits","People","Chat","Places","Photo","Sky","Themes","Sounds","All tools"};
    static constexpr Tool navs[]={Inventory,AeloTrioKit::People,Search,Map};
    static constexpr const char* rows[]={"Motion","Sounds","The astrolabe in the world","The watch turns the sky","People near you as stars","Quiet sounds of the hour",
        "Quiet mode","Back to the sky of this land","Size","Themes"};
    static_assert(std::size(rows)==Count-Choice);
    struct Hours_ {const char* name;const char* tip;Mark mark;S32 mode;F32 hour;};
    static constexpr Hours_ hours[]={{"Live","Your own clock · The sky of this land",Mark::Clock,Clock::Local,0.f},{"Region","The hour of the sky here",Mark::World,Clock::Region,0.f},
        {"Dawn","06:15",Mark::Rise,Clock::Fixed,6.25f},{"Day","12:30",Mark::Sun,Clock::Fixed,12.5f},{"Dusk","18:42",Mark::Sink,Clock::Fixed,18.7f},{"Night","23:15",Mark::Moon,Clock::Fixed,23.25f},
        {"24h","A whole day in one go",Mark::Play,Clock::Tour,0.f}};

    // Everything round that you can press.
    struct Medal
    {
        Spring over{0.f,14.f,.8f},on{0.f,9.f,.62f},down{0.f,20.f,.7f},pop{1.f,11.f,.45f},tx{0.f,10.f,.7f},ty{0.f,10.f,.7f};
        F32 x=0.f,y=0.f,r=20.f,struck=-9.f,entered=-9.f;
        S32 cut=0,lane=Lip,order=0;
    };
    // A strike runs along the rail it was made on.
    struct Wave {F32 t=-9.f,x=0.f,y=0.f;};
    struct Star
    {
        LLUUID id;
        F32 x=0.f,y=0.f,ax=0.f,ay=0.f,away=0.f,seen=0.f;
        bool friendly=false;
        Spring over{0.f,12.f,.6f};
    };
    struct Meteor {F32 t=0.f,lasts=1.25f,x=0.f,y=-20.f;S32 to=None;S32 money=0;};
    struct Sweep {bool on=false,soft=false,trip=false;F32 from=0.f,to=0.f,t=0.f,lasts=1.f;};

    Launch mLaunch;
    std::function<void()> mDirectory;
    Pen mPen{{"aurexa/signature/meridian-watch.png","aurexa/signature/meridian-sky.png"},Art::White,Art::Soft,Art::Disc};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<Spring,Count> mHover{};
    std::array<Medal,Medals> mMedal{};
    std::array<Wave,Lanes> mWave{};
    std::array<F32,6> mSwitch{};
    std::vector<Star> mStars;
    std::vector<Meteor> mMeteors;
    LLInventoryModel::item_array_t mSaved;
    News mNews;
    LLUUID mOwner,mLogin,mRegion;
    S32 mW=0,mH=0,mHot=None,mDown=None,mGrab=Nothing,mStar=None,mNotices=0,mSale=-1,mFps=0,mModeSeen=-1,mDial=0;
    F32 mK=1.f,mX=0.f,mY=0.f,mFar=0.f,mPanelX=0.f,mPanelY=0.f,mPanelW=0.f,mPanelH=0.f,mUnit=1.f,mFrom=0.f,mTo=1.f;
    F32 mT=0.f,mHour=0.f,mHeard=0.f,mFixedSeen=-1.f,mShown=0.f,mStruck=-9.f,mNoon=-9.f,mFlash=0.f,mHeading=0.f,mAngle=0.f,mTurned=0.f,mPressX=0.f,mPressY=0.f;
    F32 mTickAt=-9.f,mSunAt=-9.f,mBefore=0.f,mAim=0.f,mLit=-99.f,mPort=-1.f,mPortFor=0.f,mSignAt=-99.f,mMoneyAt=-99.f,mGoneAt=0.f,mGrabX=0.f,mSunCheck=-9.f,mLandHour=12.f,mLandUntil=-9.f,mOnSun=0.f;
    LLCoordGL mMouse;
    Spring mWake{0.f,5.f,.9f},mOut{1.f,6.f,.8f},mWatch{0.f,12.f,.8f},mHeld{0.f,16.f,.6f},mTalk{0.f,8.f,.5f},mMouth{0.f,11.f,.72f},mLantX{0.f,8.f,.8f},mLantA{0.f,12.f,.9f};
    Sweep mSweep;
    Later mLater;
    F64 mNow=0.,mLast=0.,mUntil=0.,mNoteAt=0.,mReadAt=0.,mSurveyAt=0.,mHoldHeart=0.;
    std::string mNote,mParcel,mSignName,mSignRoom,mMoney;
    bool mMotion=false,mFocused=false,mSettings=false,mTalking=false,mCovered=false,mActed=false,mWasLit=false,mGone=false,mArriving=false,mOpened=false,mQuiet=false,mHeart=false,mFree=false,mSunHot=false,mSlide=false;
    SignatureSize::Line mSize;
    struct {LLColor4 haze,glow,zenith,top;F32 weight[4]={0.f,0.f,0.f,1.f};} mTone;

    static bool setting(const char* key) {return gSavedSettings.getBOOL(key);}
    void sound(const char* cue,S32 index=0) const {if(mFocused && setting("AeloMeridianSounds"))AurexaAudio::playSignature(cue,index);}
    void hint(std::string words,F32 seconds=2.8f) {mNote=std::move(words);mNoteAt=mNow;mUntil=mNow+seconds;}
    bool usable() const {return mW>0 && mH>0 && mOwner==gAgentID && mPen.ready();}
    const Hours::Palette& tone() const {return Hours::palette();}

    // ---- the plan: from the middle, the right edge and the lower edge.
    F32 cx() const {return 799.f+mX;}
    F32 right() const {return WIDE+mFar;}
    F32 low() const {return HIGH+mY;}
    F32 watchY() const {return low()-10.f-Radius;}
    F32 along(F32 side,F32 u) const {return cx()+side*(WingFrom+WingSpan*u);}
    Spot chart() const {const bool beside=right()>1530.f;return {right()-86.f,low()-(beside?92.f:292.f)};}
    static constexpr F32 chartR=78.f;
    F32 hidden(bool below) const {return (1.f-mOut.x)*(below?190.f:-190.f);}
    F32 up(const Medal& m) const {return land((mShown*2.2f-.35f-.13f*m.order-(m.lane==Wings?.25f:0.f))/.6f);}
    Spot place(const Medal& m,F32& alpha) const;
    static F32 contour(S32 cut,F32 a);
    F32 wave(S32 lane,F32 x,F32 y) const;
    void strike(S32 lane,F32 x,F32 y) {mWave[lane]={mT,x,y};}
    void everywhere();
    void set();

    // ---- the hours
    S32 mode() const {return Clock::mode();}
    static std::string told(F32 hour);
    F32 lipAt(F32 hour) const;
    F32 hourAtLip(F32 u) const;
    void sweep(F32 to,F32 lasts=1.7f,bool soft=false);
    void take();        // the watch is yours now, and stands where you leave it
    void keep();        // and that is the hour you left it at
    void release();     // the sky of this land again
    F32 goal() const;
    void choose(S32 i);
    void turn(F32 steps);
    void bells(F32 before);
    void hold(F32 dt);
    void sky(F32 dt);
    F32 heading() const;
    bool sunFree(S32 px,S32 py) const; // whether you point at the sun, and nothing is before it

    void letGo();
    void endVoice() {if(mTalking)mLaunch("speak",true);mTalking=false;}
    void layout();
    S32 hit(S32 x,S32 y) const;
    bool body(F32 x,F32 y) const;
    S32 starAt(F32 x,F32 y) const;
    bool lit(S32 id) const;
    void press(S32 id);
    void activate(S32 id,bool keyed=false);
    void quiet(bool on);
    void read();
    void heart();
    void survey(F32 dt);
    void arrive();
    void finish();
    void leave();
    void come();
    void fall(S32 to,S32 money);
    void world();
    void hum() const;

    // ---- how it is drawn
    void star(F32 x,F32 y,F32 r,const LLColor4& c,F32 a=1.f) {mPen.img(Art::Star,x-r,y-r,2.f*r,2.f*r,a,c);}
    void heading(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align=LLFontGL::LEFT,F32 room=0.f);
    void sun(F32 x,F32 y,F32 r,F32 a);
    void jewel(F32 x,F32 y,F32 r,F32 a);
    void gleam(S32 cut,F32 r,F32 thick,F32 a,F32 strong);
    void enamelled(S32 cut,F32 r);
    void medal(S32 id);
    void sign(S32 id,F32 r,F32 over,F32 on);
    void plate(F32 x,F32 y,F32 half,F32 tall,F32 over,F32 on,F32 a=1.f);
    void count(S32 n,F32 x,F32 y,F32 a);
    void glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone);
    void frame(F32 x,F32 y,F32 w,F32 h,const std::string& title);
    void drawEnamel();
    void drawGold();
    void drawLights();
    void drawWords();
    void drawSliver();
    void drawWatch();
    void drawChart();
    void drawPlates();
    void drawLetDown();
    void drawVoice();
    void drawMeteors();
    void drawNote();
    void drawSettings();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        static constexpr const char* tips[]={"Inventory","People","Search everything","World map · Right-click for the mini-map",
            "Hold to talk · Right-click for voice settings","Mute all sound · Right-click for volumes","Music and sounds","Settings · Right-click for Meridian's own",
            "","","","","","","","Back","Forward","Search everything","Favorite this place","Your profile","Notifications",
            "Open the Meridian observatory","Places · Right-click for the world map","Buy L$ · Right-click to hide or show your balance","Time and environment","Graphics",
            "Turn the rim or use the arrow keys · Right-click for the sky of this land","Back to your own clock","People near you · Right-click to hide or show them",
            "This land is for sale","Release the restrictions","Bring everything back"};
        static_assert(std::size(tips)==Close-Nav);
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i<Nav?std::string(names[i]):i>=Hour && i<Top?std::string(hours[i-Hour].name)+" · "+hours[i-Hour].tip:i<Close?std::string(tips[i-Nav]):
                i==Close?std::string("Close"):i==Size?std::string(SignatureSize::about):std::string(rows[i-Choice]);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i,true);},false);
            button->setVisible(false);mButton[i]=button;
            mHover[i]=Spring(0.f,17.f,.85f);
        }
        set();
    }
    void sleep() override;
    bool pauseForMode() override;
    void settings() override
    {
        letGo();if(mArriving)finish();
        if(mQuiet)quiet(false);
        mSettings=!mSettings;
        sound(mSettings?"open":"close");layout();
    }
    bool overlayOpen() const override {return mSettings;}
    S32 height() const override {return ll_round(mK*(mQuiet?12.f:196.f));}
    LLRect voiceBox() const override {return mBox[Snd];}
    // The viewer's own launcher lies on the medallion that opens all tools.
    LLRect allToolsBox() const override {return mSettings || !usable()?LLRect():mBox[Key+9];}
    void drawAllTools(const LLRect&,bool,bool) override {}
    bool allTools() override
    {
        if(!mArranging && usable())press(Key+9);
        return false;
    }
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false) || LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override {return handleMouseDown(x,y,mask);}
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override;
    void draw() override;
};

#include "llaeloastrolabecontrols.inc"
#include "llaeloastrolabedraw.inc"
}
