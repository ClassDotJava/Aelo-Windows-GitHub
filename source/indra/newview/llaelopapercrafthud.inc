// SPDX-License-Identifier: LGPL-2.1-only
// PAPERCRAFT. A folding fan of tools, a fox in its little theatre, lanterns and
// a crane. Your screen is a sheet of paper as well: lift its corner and look
// behind it, and when you travel it folds itself into a plane. What it does to
// the picture is in llaelotriopass.cpp and interface/aelopapercraft.glsl.
// Trips, route sharing and teleports always require explicit confirmation.
namespace Papercraft
{
using namespace AeloTrioKit;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
namespace Art
{
#include "llaelopapercraftart.inc"
}

constexpr const char* storeKey="AeloPapercraftPassport";
constexpr S32 stops=3,lines=6,bookmarks=5,seats=5;
const auto ink=rgb(0x172744),rust=rgb(0xb3371f),cream=rgb(0xfff3da),gold=rgb(0xd9a54e),soft=rgb(0x4d5870),teal=rgb(0x214162),string_=rgb(0x774327),lit_=rgb(0xffd98a),pale=rgb(0xf3d79b),dark=rgb(0x060a1c);
constexpr F32 WIDE=1598.f,HIGH=838.f,FanW=232.f,FanH=64.f,Stride=54.f,StageW=312.f;
// How long the sheet takes to fold itself, and to open again.
constexpr F32 FOLD=2.35f,OPEN=1.95f,FOCAL=1500.f,KEEL=104.f;
inline F32 land(F32 v) {v=1.f-unit(v);return 1.f-v*v*v;}
inline F32 smooth(F32 v) {v=unit(v);return v*v*(3.f-2.f*v);}
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.5f);}
inline F32 unitOf(S32 w,S32 h) {return llmin(fitOf(w,h).now(),w/1240.f);}
// What the windows of the viewer keep clear of.
inline S32 headerHeight(S32 w,S32 h) {return ll_round(122.f*unitOf(w,h));}
inline S32 leftOf(S32 w,S32 h) {return ll_round(258.f*unitOf(w,h));}
inline S32 theatreLeft(S32 w,S32 h) {return w-ll_round(500.f*unitOf(w,h));}
inline S32 theatreTop(S32 w,S32 h) {return ll_round(196.f*unitOf(w,h));}

class Hud final : public SignaturePanel
{
    enum : S32
    {
        Leaf,Hinge=Leaf+10,Flip,Quick,Trail,Post,Album,Pet,Find,Gear,Place,Me,Wallet,Clock,Talk,Bell,Ear,Wake,
        Slip,Card=Slip+bookmarks,Close=Card+bookmarks,Prev,Next,Primary,Secondary,Tertiary,Shuffle,Guide,Row,Unpin=Row+lines,
        Shut=Unpin+stops,Choice,Motion=Choice,Sound,Corner,Flight,Petals,Air,Quiet,Size,Look,Count,None=-1
    };
    enum class Page {World,Trail,Draft,Choose,Stamps,Inbox,Letter,Fold};
    enum Grab : S32 {Nothing,TheEar,ThePage};
    enum Paper : S32 {Cream,Rust,Navy,White};
    static constexpr Tool tools[]={Inventory,Outfits,People,Camera,Chat,Themes,Places,Mixer,Sky,ToolCount};
    static constexpr const char* names[]={"Inventory","Outfits","People","Photo","Chat","Themes","Places","Sounds","Sky","All tools"};
    static constexpr const char* rows[]={"Motion","Sounds","The corner you can lift","Fold the screen when you travel","Petals in the air",
        "Quiet sounds of day and night","Quiet mode","Size","Themes"};
    static_assert(std::size(rows)==Count-Choice);
    static constexpr const char* keys[]={"AeloPapercraftMotion","AeloPapercraftSounds","AeloPapercraftWorld","AeloPapercraftFlight","AeloPapercraftPetals"};

    struct Stop {LLUUID id,asset;};
    struct Item {LLUUID id;std::string name;};
    struct Links
    {
        std::array<std::string,stops> urls{};
        std::array<bool,stops> requested{};
    };
    // A small origami on every leaf. It is gone while its window is open.
    struct Toy
    {
        Spring up{0.f,12.f,.42f},tilt{0.f,8.f,.22f},pop{0.f,8.f,.42f};
        F32 x=0.f,y=0.f,spin=0.f,rate=.9f;
        bool away=false;
        Spot from{799.f,400.f};
    };
    struct Lamp {Spring swing{0.f,5.2f,.06f},up{0.f,12.f,.5f};};
    struct Drift {F32 x=0.f,y=0.f,z=1.f,p=0.f,q=0.f,v=20.f,vx=0.f,vy=0.f;};
    struct Bit {F32 x=0.f,y=0.f,vx=0.f,vy=0.f,r=0.f,w=0.f,t=0.f,lasts=1.f,s=12.f;bool petal=true;};
    struct Glider {F32 x0=0.f,y0=0.f,x1=0.f,y1=0.f,t=0.f,lasts=.62f;S32 toy=None;};
    struct LeafPose {F32 x=0.f,y=0.f,turn=0.f,open=0.f,edge=1.f,hot=0.f;S32 toy=0;bool back=false;};
    struct Fox
    {
        Spring hop{0.f,12.f,.3f},squash{0.f,14.f,.25f},home{1.f,7.f,.8f};
        F32 x=0.f,to=0.f,v=0.f,frame=0.f,look=-9.f,happy=-9.f,howl=-9.f,idle=0.f,dir=-1.f;
        S32 petted=0;
        bool asleep=false,flies=false;
        std::function<void()> then;
    };
    // The way from one place to another. t is its time: under 0 the page still
    // falls back, then the sheet folds, flies on until the new place is there,
    // and opens again.
    struct Trip {bool on=false,opening=false,landed=false,first=false,looped=false;F32 t=0.f,open=0.f,rate=1.f,mixed_=0.f,quietFor=0.f,lap=0.f,trick=-1.f;};
    struct Pose {F32 a[3]={0.f,0.f,0.f},x=0.f,y=0.f,z=0.f,roll=0.f,yaw=0.f,pitch=0.f,p=0.f;};

    Launch mLaunch;
    std::function<void()> mDirectory;
    Pen mPen{{"aurexa/signature/papercraft-fan.png","aurexa/signature/papercraft-stage.png"},Art::White,Art::Soft,Art::Disc};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<Spring,Count> mHover{};
    std::array<Toy,10> mToy{};
    std::array<Lamp,2> mLamp{};
    std::array<F32,5> mSwitch{};
    std::array<Spring,bookmarks> mCardUp{},mCardOver{};
    std::vector<Drift> mPetals;
    std::vector<Bit> mBits;
    std::vector<Glider> mGliders;
    Fox mFoxy;
    Trip mTrip;
    News mNews;
    Later mLater;
    LLLineEditor* mEditor=nullptr;
    Page mPage=Page::World;
    LLUUID mWho,mLogin;
    S32 mW=0,mH=0,mHot=None,mDown=None,mGrab=Nothing,mFps=0,mNotices=0,mHere=-1,mRubbed=0;
    F32 mK=1.f,mFar=0.f,mY=0.f,mBookK=1.f,mBookX=0.f,mBookY=0.f,mPanelX=0.f,mPanelY=0.f,mPanelW=0.f,mPanelH=0.f,mUnit=1.f;
    F32 mT=0.f,mTurned=-9.f,mPageAt=-9.f,mCome=0.f,mCrane=-99.f,mPostAt=-99.f,mPaidAt=-99.f,mStamped=-99.f,mRub=-9.f,mFlash=0.f,mFade=0.f,mScroll=0.f,mPace=0.f,mAge=0.f;
    F32 mPressX=0.f,mPressY=0.f,mPulled=0.f,mStartX=0.f,mStartY=0.f,mPointX=0.f,mPointY=0.f,mPaceX=0.f,mPaceY=0.f;
    LLCoordGL mMouse;
    // The fan, the theatre, everything along the top, and what they do on their own.
    Spring mFan{0.f,6.f,.72f},mStage{0.f,6.f,.7f},mTop{0.f,5.f,.6f},mGust{0.f,7.f,.3f},mTags{0.f,7.f,.8f},mTalk{0.f,8.f,.6f},mMouth{0.f,11.f,.72f},mFold{0.f,6.f,.8f},mBook{0.f,5.f,.9f};
    Spring mHandX{WIDE,9.f,.72f},mHandY{0.f,9.f,.72f},mLeanX{0.f,5.f,.9f},mLeanY{0.f,5.f,.9f},mBirdX{0.f,6.f,.8f},mBirdY{0.f,6.f,.8f};
    SignatureRest::Part mSky,mFox,mPalm;
    SignatureRest::Arrival mArrival;
    SignatureRest::Note mTold;
    F64 mNow=0.,mLast=0.,mUntil=0.,mNoteAt=0.,mReadAt=0.;
    std::string mNote,mName,mMoney;
    bool mMotion=false,mFocused=false,mCovered=false,mSettings=false,mVoice=false,mSlide=false,mGone=false,mArriving=false,mQuiet=false,mPeel=false;
    bool mFanned=true,mReverse=false,mTurning=false,mHolding=false,mWrite=false;
    SignatureSize::Line mSize;

    // ---- the passport, the letters and the way there: llaelopapercrafttrips.inc
    S32 mFirst=0,mDone=0,mChoices=0,mChoice=-1,mCards=0,mAsked=-1;
    bool mAttach=false,mLocated=false;
    F64 mCheckAt=0.,mConfirm=0.,mDeparted=0.,mFindUntil=0.;
    std::string mQuery;
    LLUUID mOwner,mSession,mRecipient,mPending,mGuiding;
    std::vector<Stop> mRoute,mDraft;
    std::vector<Item> mItems;
    std::vector<S32> mMatches;
    std::shared_ptr<Links> mLinks;
    LLVector3d mTarget,mWaypoint;
    F32 mBearing=0.f,mMeters=0.f,mLevel=0.f;
    // The crane carries one temporary waypoint, never a passport entry.
    std::array<Stop,bookmarks> mFavorites{},mCard{};
    Stop mShortcut{};
    boost::signals2::scoped_connection mSuccess,mFailure,mPurge;

    bool owner() const {return mOwner.notNull() && mOwner==gAgentID && gAgent.getRegion();}
    bool places() const
    {
        return owner() && !AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("showinv") && gInventory.isInventoryUsable();
    }
    bool letters() const
    {
        return owner() && LLIMModel::instanceExists() && !AurexaRLV::blocked("shownames") &&
               !AurexaRLV::blocked("sendim") && !AurexaRLV::blocked("startim");
    }
    LLUUID participant(const LLUUID& id) const;
    const LLViewerInventoryItem* landmark(const Stop& stop) const;
    bool point(S32 i,LLVector3d& at) const;
    void save();
    void load();
    bool picker() const {return mPage==Page::Choose || mPage==Page::Inbox;}
    bool book() const {return mPage!=Page::World && mPage!=Page::Fold;}
    void filterItems();
    void collect();
    void deal();
    void stopGuide() {mGuiding.setNull();mLocated=false;mShortcut={};}
    void toggleGuide();
    void trackGuide();
    S32 gather(std::array<Stop,bookmarks>& into) const;
    void quickFold();
    void followBookmark(S32 index);
    void stamp();
    bool mayTravel();
    void travel();
    void chooseCard(S32 index);
    void arrive(const LLVector3d& at);
    void resolveLinks();
    void post();
    void turn(Page next);
    void openPage(Page next);
    void bookAction(S32 id);

    // ---- the plan
    static bool setting(const char* key) {return gSavedSettings.getBOOL(key);}
    void sound(const char* cue,S32 index=0) const {if(mFocused && setting("AeloPapercraftSounds"))AurexaAudio::playSignature(cue,index);}
    void hint(std::string words,F32 seconds=3.f) {mNote=std::move(words);mNoteAt=mNow;mUntil=mNow+seconds;}
    bool usable() const {return mW>0 && mH>0 && mWho.notNull() && mWho==gAgentID && mPen.ready();}
    F32 right() const {return WIDE+mFar;}
    F32 low() const {return HIGH+mY;}
    F32 cx() const {return .5f*right();}
    F32 fanY() const {return .5f*low()-15.f;}
    F32 stageX() const {return right()-170.f;}
    F32 ribbonY() const {return low()-80.f;}
    Spot tab() const {return {stageX()-242.f,low()-40.f};}
    Spot slip(S32 i) const;
    Spot card(S32 i,F32& size,F32& turn) const;
    F32 hingeY() const {return fanY()+(2.5f*Stride+30.f)*smooth(mFan.x);}
    F32 topY() const {return -(1.f-mTop.x)*190.f;}
    Spot lamp(S32 i) const;
    F32 turnOf(S32 i) const {return mMotion?smooth((mT-mTurned-.065f*i)/.46f):1.f;}
    LeafPose leafPose(S32 i) const;
    F32 foxY() const;
    F32 uncovered(F32 x,F32 y) const; // how far a spot lies behind the fold
    // Where the corner is held. A spring may swing past the edge, but paper cannot.
    Spot hand() const
    {
        const F32 a=llmax(0.f,right()-mHandX.x),b=llmax(0.f,mHandY.x);
        return {right()-llmax(a,.25f*b),llmax(b,.12f*a)};
    }
    F32 lifted() const {const Spot h=hand();return unit((std::hypot(h.x-right(),h.y)-76.f)/760.f);}
    bool away() const {return mQuiet || mPeel || mTrip.on || mArriving;}

    // ---- what it does
    void letGo();
    void stopVoice() {if(mVoice)mLaunch("speak",true);mVoice=false;}
    void layout();
    S32 hit(S32 x,S32 y) const;
    bool body(F32 x,F32 y) const;
    void press(S32 id);
    void activate(S32 id,bool keyed=false);
    void go(S32 tool);
    void floater(const char* name);
    void flipFan(bool audible=true);
    void foldFan(bool open);
    void quiet(bool on);
    bool corner() const;
    void peel();
    void unpeel(bool fast=false);
    void foxTo(F32 x,std::function<void()> then=nullptr);
    void foxHome();
    void pet();
    void fox(F32 dt);
    void burst(F32 x,F32 y,S32 count=9);
    void wind(F32 x,F32 y,F32 strong);
    void air(F32 dt);
    void read();
    void rest(const LLCoordGL& mouse,bool covered,F32 dt);
    void mail();
    void paid(S32 change);
    void leave();
    void come();
    void begin();
    void finishTrip();
    void assemble();
    Pose pose() const;
    void folds(AeloTrio::Show& s,const Pose& at) const;
    void trip(F32 dt);
    void world();
    void hum() const;

    // ---- how it is drawn
    void title(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align=LLFontGL::LEFT,F32 room=0.f) {mPen.title(words,x,y,px,c,align,room);}
    void glyph(Glyph mark,F32 x,F32 y,F32 size,const LLColor4& tone);
    void cast(F32 x,F32 y,F32 w,F32 h,F32 soft_,F32 a);
    void lay(const Sprite& p,F32 x,F32 y,F32 w,F32 h,F32 lift,F32 a=1.f);
    template<class Side> void sheet(Paper paper,S32 bands,const Side& side,F32 x,F32 y,F32 w,F32 h,F32 k,F32 a=1.f);
    void strip(F32 x,F32 y,F32 w,F32 h,Paper paper,F32 cut=7.f,F32 a=1.f);
    void note(F32 x,F32 y,F32 w,F32 h,Paper paper,F32 lit,F32 a=1.f);
    void roundel(const Sprite& p,F32 x,F32 y,F32 r,F32 u,F32 v,F32 du);
    void tip(const std::string& words,F32 x,F32 y,F32 a,LLFontGL::HAlign align=LLFontGL::HCENTER);
    void badge(F32 x,F32 y,S32 n);
    void craneAt(F32 x,F32 y,F32 w,F32 bank,bool flying);
    void lampAt(F32 x,F32 y,F32 w,F32 h,F32 warm);
    void sheetOf(F32 x,F32 y,F32 w,F32 h,const std::string& words,S32 head);
    void drawPetals();
    void drawBehind();
    void drawVoice();
    void drawFlight();
    void drawFan();
    void toy(S32 i,const LeafPose& leaf);
    void drawFox();
    void drawTheatre();
    void drawQuick();
    void drawGuide();
    void garland(F32 x0,F32 y0,F32 x1,F32 y1,S32 seed);
    void drawTop();
    void drawBirds();
    void drawGliders();
    void drawStamp();
    void drawArrival();
    void drawNote();
    void button(S32 id,const std::string& words,bool main=false);
    void drawBook();
    void bookLeft();
    void bookRight();
    void map(const std::vector<Stop>& trip);
    void drawSettings();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory);
    void sleep() override;
    bool pauseForMode() override;
    void settings() override;
    bool overlayOpen() const override {return mSettings || mPeel || mPage!=Page::World;}
    S32 height() const override {return ll_round(mK*(mQuiet?12.f:70.f));}
    LLRect voiceBox() const override {return overlayOpen() || mTop.x<.06f?LLRect():mBox[Talk];}
    // The viewer's own launcher lies on the pennant with the time.
    LLRect allToolsBox() const override {return overlayOpen() || mTop.x<.06f?LLRect():mBox[Clock];}
    void drawAllTools(const LLRect&,bool,bool) override {}
    bool allTools() override
    {
        if(!mArranging && usable())sound("open");
        return false;
    }
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& box,const std::string& words) override;
    void toolSeats(S32 count,std::vector<LLRect>& out) const override;
    void drawToolSeat(const LLRect& seat,const std::string& words,Glyph mark,const AeloToolSeat::Face& face) override;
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

#include "llaelopapercrafttrips.inc"
#include "llaelopapercraftcontrols.inc"
#include "llaelopapercraftdraw.inc"
} // namespace Papercraft
