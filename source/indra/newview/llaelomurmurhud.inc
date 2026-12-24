// SPDX-License-Identifier: LGPL-2.1-only
// MURMUR. A raven keeps three charms on a dead tree, under a moon that is
// only asleep. The charms set the shot. Crows carry them off and bring others.
// Sending them away changes neither the shot nor the underlying camera.
// Original lifts the shot off the world.
namespace Murmur
{
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;

using SignaturePiece::Cut;
using SignaturePiece::Pose;
using SignaturePiece::Bright;
using SignaturePiece::Swing;
using SignaturePiece::Motes;
using SignaturePiece::Face;
using SignaturePiece::unit;
using SignaturePiece::mixed;
using SignaturePiece::smooth;
using SignaturePiece::land;
using SignaturePiece::drift;
using SignaturePiece::chance;
using SignaturePiece::spotAt;
using SignaturePiece::put;
using SignaturePiece::warp;
using SignaturePiece::outline;
using SignaturePiece::shadow;
using SignaturePiece::glow;
using SignaturePiece::lift;
using SignaturePiece::gleam;
using SignaturePiece::chain;
using SignaturePiece::slip;
using SignaturePiece::measure;
using SignaturePiece::fitted;
using SignaturePiece::write;
using SignaturePiece::stain;

// Bone, ash, eyes like embers, and the light of a moon that is far too close.
const auto bone=rgb(0xe6decf),ash=rgb(0xa8a199),ink=rgb(0x050507),pearl=rgb(0xfffaf2);
const auto ember=rgb(0xff4526),blood=rgb(0xc0181c),frost=rgb(0xb3c6e6);

#include "llaelomurmurart.inc"

// Everything is planned on a view of 1280 by 720, X from the nearest side and
// Y from the top. One number takes the plan to the screen. The tree and all
// that belongs to it is a little smaller and stands on the ground.
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.34f);}
inline F32 stageFit(S32 w,S32 h) {return fitOf(w,h).now();}
S32 headerHeight(S32 w,S32 h) {return llmax(44,ll_round(150.f*stageFit(w,h)));}

enum Dial : S32 { Lens, Light, Film, Rain, Mist, Moon, Crop, Pan, Roll, Dials };
struct Tool
{
    const char* title;
    const char* label;
    S32 low, high, start;
    const char* unit;
    const char* left;
    const char* right;
};
constexpr Tool tools[]={
    {"Lens","Focal length",28,100,38," mm","Wide","Portrait"},
    {"Lighting","Exposure",-15,15,2," EV","Shade","Glow"},
    {"Film","Monochrome",0,100,62,"%","Color","Silver"},
    {"Rain","Rainfall",0,100,20,"%","Clear","Storm"},
    {"Fog","Haze",0,100,6,"%","Clear","Dense"},
    {"Moonlight","Cool light",0,100,10,"%","Neutral","Blue"},
    {"Zoom","Crop",100,185,100,"%","Full","Close"},
    {"Pan","Horizontal",-35,35,0,"%","Left","Right"},
    {"Roll","Angle",-12,12,0,"°","Left","Right"}
};
static_assert(std::size(tools)==Dials);
constexpr const char* flock[]={"Night shoot","Weather","Framing"};
constexpr const char* entries[]={"Lens · Lighting · Film","Rain · Fog · Moonlight","Zoom · Pan · Roll"};
// What a dial says, for people.
std::string reading(S32 dial,S32 value)
{
    if(dial==Light)return llformat("%+.1f%s",value/10.f,tools[dial].unit);
    if(dial>=Pan && value)return llformat("%+d%s",value,tools[dial].unit);
    return llformat("%d%s",value,tools[dial].unit);
}

// Where things stand in the plan. The bough goes down by sunk when the tools
// are sent away, and the raven rides it.
constexpr F32 sunk=348.f,moonX=214.f,moonY=214.f,rim=118.f;
constexpr F32 stubs[]={161.4f,275.5f,388.8f};
constexpr F32 firstCharm=54.f,charmStep=74.f;

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Brand, Region, Clock, Inventory, Photo, Chat, Alerts, Talk, Directory,
        First, Second, Third, Slider, Flocks, Original, Gather, Close,
        Night, Weather, Framing, Motion, Sounds, Flourish, Speed, Size, Defaults, Themes, Count
    };
    enum class Sheet { None, Groups, Setup };
    static constexpr const char* titles[]={
        "Murmur settings · Right-click for Themes", "Places · Right-click for map", "Local sky and lighting",
        "Inventory","Photo Studio","Conversations","Notifications","Hold to talk · Right-click for voice settings","All tools",
        "First tool","Second tool","Third tool","Adjust · Drag, scroll or use arrow keys · Right-click to reset",
        "Flocks · Choose your tools","Original · Compare to your live view · Right-click to reset the shot",
        "Send the tools away","Close","Night shoot","Weather","Framing","Animate Murmur","Murmur sound cues",
        "Feather flourishes","Flight speed · Click to cycle",SignatureSize::about,"Reset the shot","Themes"
    };
    static_assert(std::size(titles)==Count);
    // A feather on its way down.
    struct Plume {F32 x=0.f,y=0.f,vx=0.f,turn=0.f,size=0.f,age=99.f,seed=0.f;};
    // How the raven holds its head.
    enum class Look {Side,Turned,Front};
    Launch mRun;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/murmur.png"};
    std::array<LLRect,Count> mBox{};
    std::array<LLButton*,Count> mButton{};
    std::array<F32,Count> mHeat{};
    std::array<S32,Dials> mValue{};
    std::array<F32,Dials> mShown{};
    std::array<F32,3> mStroke{};
    LLRect mStage,mMeter,mDrawer,mInner;
    LLUUID mUser,mSession;
    std::string mRegion,mTime,mHint;
    S32 mW=0,mH=0,mDial=Lens,mHot=-1,mUnread=0,mSpeed=100,mHintBy=Slider;
    F32 mScale=1.f,mTree=.9f,mBlend=0.f,mHeading=0.f,mHours=0.f,mMinutes=0.f;
    // Clocks: of everything that moves by itself, since the theme opened,
    // since the raven was last asked, since a sheet opened.
    F32 mAge=0.f,mArrive=99.f,mFlight=99.f,mSheetAge=1.f;
    F64 mLast=0.,mRefresh=0.,mUntil=0.;
    bool mAway=false,mCompare=false,mVoice=false,mFocus=false,mMotion=false,mDragging=false,mTurning=false,mSizing=false,mFeathers=true;
    SignatureSize::Line mSize;
    Sheet mSheet=Sheet::None;
    // How far the tree is down, the moon set, the plate folded, each charm
    // carried off; and which charm each hook has right now.
    F32 mSink=0.f,mSet=0.f,mFold=0.f;
    std::array<F32,3> mTaken{};
    std::array<S32,3> mHung{{Lens,Light,Film}};
    std::array<Swing,3> mCharm{};
    std::array<Swing,Directory+1> mHook{};
    Swing mClapper,mStone;
    AeloMotion::Spring mBend,mTwig,mLids,mGazeX,mGazeY,mVane,mWings,mLean,mRing;
    std::array<AeloMotion::Spring,Count> mPress{};
    // The moon's eye, the flock around it, and the raven.
    F32 mWake=0.f,mWakeAt=14.f,mWinkAt=5.f,mWink=9.f,mGlanceAt=0.f,mGlanceX=0.f,mGlanceY=0.f;
    F32 mScatter=0.f,mCircle=0.f,mMass=99.f,mMassAt=24.f;
    F32 mRide=1.f,mCry=9.f,mShut=9.f,mShutAt=3.f,mPoseAt=1.f,mPosed=0.f,mFlash=9.f,mPreen=0.f;
    S32 mRoll=0,mNextPlume=0;
    bool mLeft=false,mLeaving=false;
    Look mLook=Look::Side;
    std::array<Plume,14> mPlume{};
    LLVector2 mPointer;

    void cue(const char* name,S32 note=0) const
    {
        if(mFocus && gSavedSettings.getBOOL("AeloMurmurSounds"))AurexaAudio::playSignature(name,note);
    }
    void hint(const std::string& message,S32 by=Slider){mHint=message;mHintBy=by;mUntil=mLast+2.8;}
    F32 roll() {return chance(++mRoll,17);}
    void release()
    {
        mDragging=mTurning=mSizing=false;
        if(hasMouseCapture())gFocusMgr.setMouseCapture(nullptr);
        if(mVoice)mRun("speak",true);
        mVoice=false;
    }
    void reset()
    {
        for(S32 i=0;i<Dials;++i)mValue[i]=tools[i].start;
        mCompare=false;
    }
    void name()
    {
        for(S32 i=0;i<3;++i)mButton[First+i]->setToolTip(std::string(tools[mDial/3*3+i].title));
        mButton[Gather]->setToolTip(std::string(mAway?"Call the tools back":"Send the tools away"));
    }
    void sheet(Sheet next)
    {
        release();
        mSheet=next;mSheetAge=0.f;
        cue(overlayOpen()?"open":"close");
        layout();
        if(next==Sheet::Groups)mButton[Night+mDial/3]->setFocus(true);
        else if(next==Sheet::Setup)mButton[Motion]->setFocus(true);
    }
    void gather()
    {
        release();mAway=!mAway;
        mFlight=0.f;mCry=0.f;mScatter=1.f;
        // Called back, it makes a round above the trees and lands again.
        if(!mAway && mMotion){mLeaving=true;mRide=0.f;}
        cue(mAway?"needle":"send");layout();name();
    }
    void choose(S32 dial,bool changed)
    {
        mDial=dial;mCompare=false;name();
        if(mAway)gather();
        else
        {
            mCharm[dial%3].push(1.7f*(dial%2?1.f:-1.f));mBend.velocity+=changed?26.f:9.f;
            if(changed){mScatter=1.f;mWake=llmax(mWake,3.4f);}
        }
        cue(changed?"apply":"select",dial%8);
    }
    void adjust(S32 value)
    {
        const auto& spec=tools[mDial];
        mValue[mDial]=llclamp(value,spec.low,spec.high);
        mCompare=false;
        if((mDial==Lens || mDial>=Crop) && !AeloMurmur::framingAvailable())
            hint("Framing is available in third-person view");
        else if(AurexaRLV::blocked("setenv"))hint("Scene adjustments are restricted");
    }
    // The pointer on the rail, or around the moon.
    void slide(S32 x,S32 y)
    {
        const auto& r=mBox[Slider];
        const auto& spec=tools[mDial];
        F32 at=F32(x-r.mLeft)/llmax(1,r.getWidth());
        if(mTurning)
        {
            const LLVector2 c=moonAt();
            const F32 turn=std::atan2(x-c.mV[VX],y-c.mV[VY])/(.75f*F_PI);
            // Past the bottom it stays at the end it came from.
            if(std::abs(turn)>1.f && turn*(mValue[mDial]*2-spec.low-spec.high)<0.f)return;
            at=.5f+.5f*turn;
        }
        adjust(spec.low+ll_round((spec.high-spec.low)*unit(at)));
    }
    F32 share(S32 dial) const
    {
        const auto& spec=tools[dial];
        return unit((mShown[dial]-spec.low)/F32(spec.high-spec.low));
    }
    // From the plan of the tree to the screen.
    F32 up(F32 y) const {return (720.f-y)*mTree;}
    LLRect plan(F32 l,F32 t,F32 r,F32 b) const {return LLRect(ll_round(l*mTree),ll_round(up(t)),ll_round(r*mTree),ll_round(up(b)));}
    LLVector2 at(F32 x,F32 y) const {return LLVector2(x*mTree,up(y));}
    // Words keep a size that can be read, however low the view is.
    F32 words(F32 px) const {return llmax(llmin(px,10.f),px*mScale);}
    // Where there is no room for every name, the one you reach for shows its own.
    bool charmsNamed() const {return mScale>.73f;}
    F32 named(S32 id) const {return charmsNamed()?1.f:unit(mHeat[id]);}
    bool onMoon(S32 x,S32 y,F32 inside,F32 outside) const
    {
        if(mAway || overlayOpen() || mStage.isEmpty())return false;
        const LLVector2 c=moonAt();
        const F32 off=std::hypot(x-c.mV[VX],y-c.mV[VY]);
        return off>=inside*mTree && off<=outside*mTree;
    }
    LLVector2 moonAt() const;
    LLVector2 wood(F32 x,F32 y) const;
    LLVector2 perch() const;
    LLVector2 glide(F32 t) const;
    bool flying() const {return mRide<1.f;}
    F32 charmX(S32 id) const {return mW-(firstCharm+(Directory-id)*charmStep)*mScale;}
    void activate(S32 id);
    S32 hit(S32 x,S32 y) const;
    void layout();
    void develop(F32 dt);
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void stir(F32 dt,bool pointed);
    void live(F32 dt,bool pointed);
    void shed(const LLVector2& from,S32 count,F32 size);
    void disc(F32 x,F32 y,F32 r,F32 soft,const LLColor4& tint) const;
    void skin(F32 x,F32 y,F32 wide,F32 turn,F32 open,const LLColor4& tint);
    void crow(F32 x,F32 y,F32 size,F32 turn,F32 beat,bool left,const LLColor4& tint);
    void drawCircle(bool behind);
    void drawMass();
    void drawMoon();
    void drawFlight();
    void drawRaven(bool over);
    void drawTree();
    void relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop);
    void label(const std::string& words,F32 x,F32 y,F32 wide,F32 tall,F32 heat,F32 alpha,F32 turn=0.f);
    void charmed(S32 dial,const LLVector2& ring,F32 k,F32 turn,F32 heat,F32 alpha,F32 loose);
    void drawCharms();
    void rail(F32 left,F32 right,F32 from,F32 at,F32 y,F32 d,F32 turn,F32 heat,F32 press,F32 alpha);
    void drawPlate();
    void drawGround();
    void drawBough();
    void drawHook(S32 id,F32 heat,bool down);
    void drawWord();
    void drawPlumes();
    void cross(F32 x,F32 y,F32 size,F32 heat,F32 alpha);
    LLRect casing(const LLRect& within,F32 k) const;
    void casket(const LLRect& within,F32 rise,F32 k,F32 on);
    void drawSheet();
    void drawHint();
public:
    Hud(const LLPanel::Params& p,Launch run,std::function<void()> directory)
        :SignaturePanel(p),mRun(std::move(run)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            if(i==Directory)continue;
            auto* button=headerHitControl(*this,titles[i],[this,i]{activate(i);},false);
            button->setVisible(false);mButton[i]=button;
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mVoice=mRun("speak",false);
        });
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){release();});
    }
    void sleep() override
    {
        release();AeloMurmur::shot={};mSheet=Sheet::None;
        mAway=false;mBlend=0.f;mDial=Lens;mFlight=mArrive=mMass=99.f;mAge=0.f;
        mLast=mRefresh=mUntil=0.;mHot=-1;mHeat.fill(0.f);mStroke={1.f,0.f,0.f};
        mSink=mSet=mFold=0.f;mTaken.fill(0.f);mHung={{Lens,Light,Film}};
        mCharm={};mHook={};mClapper=mStone=Swing{};
        for(auto* s:{&mBend,&mTwig,&mLids,&mGazeX,&mGazeY,&mWings,&mLean,&mRing})s->snap(0.f);
        mVane.snap(1.f);
        for(auto& s:mPress)s.snap(0.f);
        mWake=mGlanceX=mGlanceY=mGlanceAt=mScatter=mCircle=mPosed=mPreen=0.f;mWakeAt=14.f;mWinkAt=5.f;mMassAt=24.f;
        mWink=mCry=mShut=mFlash=9.f;mShutAt=3.f;mPoseAt=1.f;mRide=1.f;mLeaving=mLeft=false;mLook=Look::Side;
        mPlume.fill(Plume{});
        mUser.setNull();mSession.setNull();
        for(auto* b:mButton)if(b)b->setVisible(false);
    }
    bool pauseForMode() override { release();mLast=0.;return true; }
    void settings() override { sheet(Sheet::Setup); }
    bool overlayOpen() const override {return mSheet!=Sheet::None;}
    S32 height() const override {return mStage.isEmpty()?0:ll_round(60.f*mScale);}
    S32 stackEnd() const override {return mAway?0:mStage.mRight;}
    LLRect voiceBox() const override {return overlayOpen()?LLRect():mBox[Talk];}
    LLRect allToolsBox() const override {return overlayOpen()?LLRect():mBox[Directory];}
    void drawAllTools(const LLRect& r,bool over,bool down) override;
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& r,const std::string& title) override;
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& r,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {mDragging=mTurning=mSizing=false;LLPanel::onMouseCaptureLost();}
    void draw() override;
};

void Hud::layout()
{
    mBox.fill(LLRect());mStage=mMeter=mDrawer=mInner=LLRect();
    mScale=stageFit(mW,mH);mTree=.9f*mScale;
    if(mW<290 || mH<244)
    {
        for(auto* b:mButton)if(b)b->setVisible(false);
        return;
    }
    const F32 d=mScale;
    mStage=plan(0.f,88.f,468.f,720.f);
    mBox[Brand]=LLRect(ll_round(14.f*d),mH-ll_round(8.f*d),ll_round(254.f*d),mH-ll_round(84.f*d));
    for(S32 i=0;i<3;++i)mBox[First+i]=plan(stubs[i]-54.f,386.f,stubs[i]+54.f,544.f);
    mMeter=plan(62.f,549.f,480.f,650.f);
    mBox[Slider]=plan(133.f,593.f,409.f,625.f);
    // The book and the glass lie among the roots, or up on the bough when
    // that is all there is to stand on.
    mBox[Flocks]=mAway?plan(86.f,630.f,168.f,694.f):plan(84.f,658.f,284.f,716.f);
    mBox[Original]=mAway?plan(174.f,630.f,274.f,698.f):plan(288.f,658.f,476.f,716.f);
    mBox[Gather]=mAway?plan(278.f,498.f,404.f,716.f):plan(286.f,168.f,404.f,340.f);
    // The charms hang from the other bough, the first one at its thick end.
    // As many as there is room for beside the name.
    const F32 half=.5f*charmStep*d-1.f,clear=266.f*d;
    for(S32 i=Directory;i>=Region;--i)
    {
        const F32 x=charmX(i);
        if(x-half<clear)break;
        mBox[i]=LLRect(ll_round(x-half),mH-ll_round(34.f*d),ll_round(x+half),mH-ll_round(152.f*d));
    }
    if(overlayOpen())
    {
        const bool groups=mSheet==Sheet::Groups;
        const S32 count=groups?3:7;
        // It has a size of its own, see SignatureSize::Line. Never smaller
        // than it takes to read it, and never past the edge.
        const F32 tree=.9f*mSize.sheet;
        const F32 k=llmin(llmax(tree,.66f),(mW-12.f)/416.f,(mH-12.f)/(groups?396.f:436.f)),line=(groups?80.f:40.f)*k,head=38.f*k;
        const S32 left=ll_round(llmin(122.f*tree,.5f*mW-149.f*k)),foot=ll_round(llmax(46.f*k,48.f*tree));
        mInner=LLRect(left,foot+ll_round(head+count*line),left+ll_round(298.f*k),foot);
        mDrawer=casing(mInner,k);
        const S32 reach=llmax(15,ll_round(18.f*k));
        mBox[Close]=centered(mInner.mRight-ll_round(13.f*k),mInner.mTop-ll_round(13.f*k),2*reach,2*reach);
        for(S32 i=0;i<count;++i)
        {
            const F32 t=mInner.mTop-head-i*line;
            mBox[(groups?Night:Motion)+i]=LLRect(mInner.mLeft,ll_round(t),mInner.mRight,ll_round(t-line));
        }
        mSize.run(mInner.mLeft+70.f*k,mInner.mRight-74.f*k);
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButton[i];if(!b)continue;
        const bool seen=!mBox[i].isEmpty() && (overlayOpen()?i>=Close:(!mAway || i<First || i>Slider));
        if(b->getVisible()!=seen)b->setVisible(seen);
        if(seen && b->getRect()!=mBox[i])b->setShape(mBox[i]);
    }
}

void Hud::develop(F32 dt)
{
    // Damp the optical changes independently of the pointer. A different
    // scene can take over without snapshotting or restoring any viewer prefs.
    const auto approach=[this,dt](F32& current,F32 to,F32 rate){
        current+=(to-current)*(mMotion?1.f-std::exp(-rate*dt):1.f);
        if(std::abs(current-to)<.0005f)current=to;
    };
    approach(mBlend,mCompare?0.f:1.f,12.f);
    for(S32 i=0;i<Dials;++i)approach(mShown[i],F32(mValue[i]),mDragging?27.f:12.f);
    auto& look=AeloMurmur::shot;
    if(mUser.isNull() || !gAgent.getRegion() || mStage.isEmpty() || AurexaRLV::blocked("setenv"))
    {
        look={};return;
    }
    look.weight=mBlend;
    look.lens=mShown[Lens];look.crop=mShown[Crop]/100.f;look.pan=mShown[Pan]/100.f;look.roll=mShown[Roll];
    look.exposure=mShown[Light]/10.f;look.silver=mShown[Film]/100.f;look.moon=mShown[Moon]/100.f;
    look.rain=mShown[Rain]/100.f;look.mist=mShown[Mist]/100.f;
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool first=fresh || mUser!=gAgentID || mSession!=gAgent.getSessionID();
    if(first)
    {
        sleep();mUser=gAgentID;mSession=gAgent.getSessionID();reset();
        for(S32 i=0;i<Dials;++i)mShown[i]=F32(mValue[i]);
        name();
    }
    mFocus=gFocusMgr.getAppHasFocus();
    const F32 dt=mFocus && mLast>0.?llclamp(F32(now-mLast),0.f,.1f):0.f;
    mLast=now;
    const auto& r=getRect();
    if(!mFocus || mW!=r.getWidth() || mH!=r.getHeight() || LLModalDialog::activeCount() ||
       gFocusMgr.getTopCtrl() || (mVoice && !mButton[Talk]->hasMouseCapture()))release();
    mW=r.getWidth();mH=r.getHeight();
    mSize.step(fitOf(mW,mH),overlayOpen(),mSizing,mHot==Size,now,dt,mMotion);
    layout();
    static LLCachedControl<bool> motion(gSavedSettings,"AeloMurmurMotion",true);
    mMotion=motion && AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    if(first)
    {
        // It opens with nothing on the tree. Everything comes in by itself.
        if(mMotion){mArrive=0.f;mRide=0.f;mLeaving=false;mTaken.fill(1.f);mScatter=1.f;}
        cue("arrive");
    }
    const auto f=LLViewerCamera::instance().getAtAxis();
    mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(f.mV[0],f.mV[1])*RAD_TO_DEG,
                                        fresh || !mMotion?1.f:1.f-std::exp(-dt*14.f));
    if(now>=mRefresh)
    {
        const auto* place=gAgent.getRegion();
        mRegion=AurexaRLV::blocked("showloc")?"Location hidden":place?place->getName():"World";
        LLSD format;format["datetime"]=S32(time_corrected());
        mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mTime,format);
        // The hands of the watch read the same words.
        const auto colon=mTime.find(':');
        if(colon!=std::string::npos){mHours=F32(std::atoi(mTime.c_str()));mMinutes=F32(std::atoi(mTime.c_str()+colon+1));}
        const S32 before=mUnread;
        mUnread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        if(mUnread>before && !first)mHook[Chat].push(2.6f);
        mRefresh=now+.4;
    }
    const S32 previous=mHot;
    mHot=!mFocus || covered || mDragging || mSizing?-1:hit(mouse.mX,mouse.mY);
    if(mHot<0 && !mDragging && !covered && mFocus && !overlayOpen() && mBox[Directory].pointInRect(mouse.mX,mouse.mY))mHot=Directory;
    if(mHot>=0 && mHot!=previous && !first && !mDragging)
    {
        const F32 way=mouse.mX>=mPointer.mV[VX]?1.f:-1.f;
        if(mHot>=Region && mHot<=Directory)mHook[mHot].push(1.7f*way);
        else if(mHot>=First && mHot<=Third)mCharm[mHot-First].push(1.3f*way);
        cue("focus");
    }
    const bool over=mHot<0 && mFocus && !covered && onMoon(mouse.mX,mouse.mY,0.f,rim);
    for(S32 i=0;i<Count;++i)
    {
        const auto* b=mButton[i];
        const bool hot=mHot==i || (i==Slider && (mDragging || over)) || (b && b->getVisible() && b->hasFocus());
        mHeat[i]+=((hot?1.f:0.f)-mHeat[i])*(mMotion?1.f-std::exp(-dt*18.f):1.f);
    }
    for(S32 i=0;i<3;++i)mStroke[i]+=((mDial%3==i?1.f:0.f)-mStroke[i])*(mMotion?1.f-std::exp(-dt*13.f):1.f);
    mPointer=LLVector2(F32(mouse.mX),F32(mouse.mY));
    develop(dt);
    stir(dt,mFocus && !covered);
}

void Hud::activate(S32 id)
{
    if(id>=First && id<=Third){choose(mDial/3*3+id-First,false);return;}
    if(id>=Night && id<=Framing)
    {
        const S32 dial=3*(id-Night);
        const bool changed=mDial/3!=id-Night;
        sheet(Sheet::None);choose(changed?dial:mDial,changed);mButton[First+mDial%3]->setFocus(true);return;
    }
    switch(id)
    {
        case Brand:settings();return;
        case Flocks:sheet(Sheet::Groups);return;
        case Close:sheet(Sheet::None);return;
        case Gather:gather();return;
        case Original:mCompare=!mCompare;mWake=llmax(mWake,2.4f);cue(mCompare?"off":"on");return;
        case Slider:adjust(tools[mDial].start);cue("reset");return;
        case Talk:
            if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");
            return;
        case Motion:case Sounds:
        {
            const char* keyName=id==Motion?"AeloMurmurMotion":"AeloMurmurSounds";
            const bool enabled=!gSavedSettings.getBOOL(keyName);
            if(!enabled)cue("off");
            gSavedSettings.setBOOL(keyName,enabled);
            if(enabled)cue("on");
            return;
        }
        case Size:return;
        case Flourish:mFeathers=!mFeathers;cue(mFeathers?"on":"off");return;
        case Speed:mSpeed=mSpeed==160?60:mSpeed+20;cue("select",mSpeed/20-3);return;
        case Defaults:reset();if(overlayOpen())sheet(Sheet::None);cue("reset");hint("Shot reset");return;
        default:break;
    }
    if(overlayOpen())sheet(Sheet::None);
    bool ok=true;
    switch(id)
    {
        case Inventory:ok=!AurexaRLV::blocked("showinv") && mRun("inventory",false);break;
        case Region:ok=!AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("showinv") && mRun("places",false);break;
        case Photo:ok=mRun("snapshot",false);mFlash=0.f;break;
        case Chat:if(!mRun("chat",false))LLFloaterReg::showInstance("im_container");break;
        case Clock:ok=!AurexaRLV::blocked("setenv") && mRun("aurexa_environment",false);break;
        case Alerts:LLFloaterReg::showInstance("notification_well_window");mHook[Alerts].push(3.2f);mClapper.push(-5.f);break;
        case Themes:LLFloaterReg::showInstance("aurexa_theme");break;
        case Directory:mDirectory();break;
        default:return;
    }
    if(ok)cue(id==Region?"travel":id==Photo?"snap":"open");
    else hint("This tool is unavailable",id);
}

S32 Hud::hit(S32 x,S32 y) const
{
    for(S32 i=0;i<Count;++i)
        if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
    return -1;
}
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(overlayOpen() && !mDrawer.pointInRect(x,y)){sheet(Sheet::None);return true;}
    const S32 id=hit(x,y);
    const bool ring=id<0 && onMoon(x,y,58.f,rim);
    if(id>=0 || ring)AurexaAudio::reserveSignatureClick();
    if(id==Slider || ring)
    {
        mButton[Slider]->setFocus(true);mDragging=true;mTurning=ring;gFocusMgr.setMouseCapture(this);
        slide(x,y);cue("snap");return true;
    }
    if(id==Size)
    {
        mButton[Size]->setFocus(true);
        if(mSize.over(x)){mSizing=true;gFocusMgr.setMouseCapture(this);mSize.slide(x);cue("snap");}
        return true;
    }
    if(id<0 && onMoon(x,y,0.f,58.f))
    {
        // Poked in the eye.
        AurexaAudio::reserveSignatureClick();
        mWink=0.f;mWake=5.f;mScatter=1.f;cue("blink");return true;
    }
    return LLPanel::handleMouseDown(x,y,mask) || overlayOpen() || (!mAway && mMeter.pointInRect(x,y));
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mDragging){slide(x,y);return true;}
    if(mSizing){mSize.slide(x);return true;}
    return LLPanel::handleHover(x,y,mask) || overlayOpen() || (!mAway && mMeter.pointInRect(x,y)) || onMoon(x,y,0.f,rim);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mDragging){slide(x,y);release();return true;}
    if(mSizing){mSize.slide(x);release();return true;}
    return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==Brand)activate(Themes);
    else if(id==Talk)LLFloaterReg::showInstance("chat_voice");
    else if(id==Region && !AurexaRLV::blocked("showloc"))mRun("map",false);
    else if(id==Original)activate(Defaults);
    else if(id==Size){mSize.reset(mLast);cue("reset");}
    else if(!overlayOpen() && !mAway && (mMeter.pointInRect(x,y) || (id<0 && onMoon(x,y,0.f,rim))))activate(Slider);
    else return LLPanel::handleRightMouseDown(x,y,mask) || overlayOpen();
    return true;
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(!overlayOpen() && !mAway && (mMeter.pointInRect(x,y) || onMoon(x,y,0.f,rim)))
    {
        adjust(mValue[mDial]-clicks);return true;
    }
    if(clicks && hit(x,y)==Size){mSize.nudge(-clicks,mLast);return true;}
    return LLPanel::handleScrollWheel(x,y,clicks) || overlayOpen();
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE && (mDragging || overlayOpen()))
    {
        if(!repeated){if(mDragging || mSizing)release();else sheet(Sheet::None);}
        return true;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this))return false;
    const S32 direction=(code==KEY_LEFT || code==KEY_DOWN)?-1:(code==KEY_RIGHT || code==KEY_UP)?1:0;
    if(!direction)return false;
    if(!mAway && !overlayOpen() && mButton[Slider]->hasFocus()){adjust(mValue[mDial]+direction);return true;}
    if(mSheet==Sheet::Setup && mButton[Size]->hasFocus()){mSize.nudge(direction,mLast);return true;}
    for(S32 i=0;i<3;++i)
    {
        if(mSheet==Sheet::Groups && mButton[Night+i]->hasFocus())
        {
            // The groups are a list, the charms on the tree a row.
            const S32 way=code==KEY_LEFT || code==KEY_RIGHT?direction:-direction;
            mButton[Night+(i+way+3)%3]->setFocus(true);return true;
        }
        if(!overlayOpen() && !mAway && mButton[First+i]->hasFocus())
        {
            const S32 next=(i+direction+3)%3;
            mButton[First+next]->setFocus(true);choose(mDial/3*3+next,false);return true;
        }
    }
    return false;
}

#include "llaelomurmurraven.inc"
#include "llaelomurmurink.inc"
}
