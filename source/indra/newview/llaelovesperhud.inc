// SPDX-License-Identifier: LGPL-2.1-only
// VESPER. A death's-head moth keeps the post of a house in mourning. It
// clings above a rack of black letters, a candle burns until you ask for
// quiet, and what you reach for hangs from the hooks of a carved mantel.
namespace Vesper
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

// Old ivory, ash, sealing wax, and the light of a moon that is not quite white.
const auto ivory=rgb(0xe9e1d2),ash=rgb(0xaaa39b),ink=rgb(0x050507),pearl=rgb(0xfffaf0);
const auto garnet=rgb(0xc3142b),wax=rgb(0xff5a60),cold=rgb(0xa8cfc6),ember=rgb(0xffe0ae);

#include "llaelovesperart.inc"

inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.40f);}
inline F32 stageFit(S32 w,S32 h) {return fitOf(w,h).now();}
S32 headerHeight(S32 w,S32 h) {return h<310?44:w<540?92:llmax(66,ll_round(96.f*stageFit(w,h)));}
// A new letter's errand, in seconds: the moth is down on the rack with it at
// courierDown, the wax is pressed at courierSeal, and the moth is back on its
// bar at courierHome. When the theme opens it comes in at comes and lands at
// settles.
constexpr F32 courierDown=1.584f,courierSeal=1.95f,courierUp=2.64f,courierHome=4.4f,comes=.85f,settles=1.95f;
// The snuffer is down on the flame at snuffed, the envelope is sealed at
// stamped, and nobody is in the air any more at rested.
constexpr F32 snuffed=.52f,stamped=.874f,rested=2.08f;
// A letter in the moth's care. It waits for the moth (stage 0), is in the
// air with it (1), or has been set down, since seconds ago (2). A fresh one
// is from someone with no line in the rack yet: its line opens as it lands.
struct Parcel {LLUUID id;bool fresh=false;S32 stage=0;F32 since=0.f;};

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Inventory,Outfits,People,Light,Tools,Talk,Volume,Location,Moth,Hush,Conversations,Envelope,
        Previous,Next,Letter,Mark=Letter+3,Close=Mark+3,Back,Forward,Open,Choice,Pin=Choice+6,Brand=Pin+6,Count,
        Settings=Count,None=-1
    };
    // Where the settings say how large.
    static constexpr S32 SizeRow=2;
    static constexpr const char* labels[]={
        "Inventory","Outfits","People","Light","Tools","Hold to talk · Right-click for voice settings",
        "Mute or unmute sound · Right-click for all settings","Places","Touch the moth","Hush · Right-click for Vesper settings","Open conversations",
        "Edit Quiet Circle","Previous messages","Next messages","Open first conversation","Open second conversation",
        "Open third conversation","Change priority of first conversation","Change priority of second conversation",
        "Change priority of third conversation","Close panel","Previous page","Next page","Open tool"
    };
    static_assert(std::size(labels)==Choice);
    struct Thread
    {
        LLUUID id;
        std::string name,body;
        S32 stamp=0,unread=0;
    };
    struct Entry {LLUUID id;std::string title;bool pinned=false;};
    // A letter on the rack. It falls open, glides when others come or go,
    // folds away when it only leaves the page, and turns to ash once read.
    struct Hung
    {
        LLUUID id;
        Thread mail;
        F32 y=0.f,goal=0.f,age=0.f,gone=-1.f;
        S32 line=None;
        bool burns=false;
        Swing sway;
    };
    // Where the moth is, how wide it is, and its lean.
    struct Flight {F32 x,y,wide,turn;bool letter=false;};
    Launch mLaunch;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/vesper.png"};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHover{};
    std::array<LLVector2,3> mFlight{};
    std::vector<Thread> mMail;
    std::vector<Entry> mRows;
    std::vector<Hung> mHung;
    std::vector<Parcel> mPost;
    LLRect mMantel,mRack,mPocket;
    LLUUID mOwner,mLogin;
    std::string mPlace,mParcel,mClock,mNote;
    S32 mW=0,mH=0,mPanel=None,mOffset=0,mPage=0,mLines=3,mCapacity=5,mHot=None,mHeld=0;
    S32 mFlying=0,mLook=0,mPitch=52,mPokes=0,mSpiderX=0,mHungTop=0;
    F64 mNow=0.,mLast=0.,mReadAt=0.,mUntil=0.,mPoked=0.,mListed=0.;
    F32 mScale=1.f,mJewels=1.f,mHours=0.f,mMinutes=0.f;
    // Clocks: since the theme opened, of everything that moves on its own,
    // since Hush was last asked for, since the panel opened, since the moth
    // set out, was touched, or lost its temper.
    F32 mArrive=99.f,mTime=0.f,mTransit=99.f,mSheetAge=9.f,mUnseal=1.f,mCourier=9.f,mFlutter=9.f,mShriek=9.f,mDustFrom=0.f;
    // The moth: how far its wings beat and where in the beat they are, where
    // it was last seen, where it turned for home, and where it sets letters down.
    F32 mReach=.1f,mBeat=0.f,mSeenWide=1.f,mFromSize=1.f,mRage=0.f,mBlinked=-9.f,mBlinkAt=2.f,mGlanceAt=0.f,mGlanceX=0.f,mGlanceY=0.f;
    LLVector2 mSeenAt,mFrom,mLand,mPointer;
    AeloMotion::Spring mDusk,mFlap,mHeed,mRouse,mSpread,mLids,mPupil,mGazeX,mGazeY,mFlame,mLean;
    std::array<AeloMotion::Spring,5> mLift{},mPress{};
    std::array<AeloMotion::Spring,2> mBarred{};
    std::array<Swing,5> mTool{};
    std::array<Swing,2> mMedal{};
    Swing mRope,mSign,mWatch,mSnuffer;
    std::array<F32,Pin-Choice> mTick{};
    SignatureSize::Line mSize;
    Swing mBob;
    F32 mFoot=0.f,mStamp=9.f,mSpider=0.f,mSpiderNext=16.f,mSpiderStay=0.f;
    U32 mRoll=0;
    bool mInline=false,mSizing=false,mToolsDown=false,mToolsOver=false,mSealed=true,mHitSeal=true,mSnuffed=false;
    bool mQuiet=false,mReading=false,mMotion=false,mFocused=false,mTalking=false,mPrivate=true;
    AeloVesper::Grade mGrade;

    void sound(const char* cue,S32 index=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloVesperSounds"))AurexaAudio::playSignature(cue,index);
    }
    void hint(const std::string& message) {mNote=message;mUntil=mNow+2.6;}
    void endVoice() {if(mTalking)mLaunch("speak",true);mTalking=false;}
    void letGo()
    {
        mSizing=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    // The ruby on its chain, while the settings show it.
    S32 sizeLine() const
    {
        const S32 id=Choice+SizeRow-mPage;
        return mPanel==Settings && id>=Choice && id<Choice+mCapacity && !mBox[id].isEmpty()?id:None;
    }
    void pull(S32 x) {mBob.push(llclamp(.03f*(mPointer.mV[VX]-x),-.6f,.6f));mSize.slide(x);}
    bool canRead() const
    {
        return mFocused && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("shownametags") &&
            !AurexaRLV::blocked("recvim") && pictureNotices() && !RPTopBar::suppressNotificationPopups();
    }
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=0;--i)
            if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
        return None;
    }
    // The line of the rack a conversation is on, or None while it is out of sight.
    S32 rowOf(const LLUUID& id) const
    {
        if(mPrivate)return None;
        for(S32 i=0;i<mLines && i+mOffset<S32(mMail.size());++i)
            if(mMail[i+mOffset].id==id)return i;
        return None;
    }
    // Its letter has not been brought yet.
    bool awaited(const LLUUID& id) const
    {
        return std::any_of(mPost.begin(),mPost.end(),[&](const Parcel& p){return p.fresh && p.stage<2 && p.id==id;});
    }
    bool rackOut() const {return !overlayOpen() || mPocket.mLeft>mRack.mRight;}
    F32 rod() const {return mH-190.f*mScale;}
    // The word under the candle is this wide, and hangs from the ring at 344.
    F32 tag() const {return llmax(62.f,84.f*mScale);}
    F32 roll() {return chance(S32(++mRoll),31);}
    void refresh(bool watch);
    void readMail();
    void list();
    void tips();
    void side(S32 panel);
    void choose(S32 row,bool pin);
    void flip();
    void activate(S32 id);
    void layout();
    void deliver(F32 dt);
    void rehang(F32 dt);
    void stir(F32 dt,bool pointed);
    Flight flight() const;
    void relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop);
    void flame(F32 x,F32 y,F32 wide,F32 strength,F32 lean,S32 seed);
    void band(F32 x,F32 y,F32 wide,F32 tall,F32 heat,F32 alpha,F32 turn=0.f);
    void pointer(F32 x,F32 y,F32 size,const char* mark,F32 heat,F32 alpha);
    void socket(F32 x,F32 y,F32 size,F32 filled,F32 heat,F32 alpha);
    void shrine(F32 l,F32 t,F32 r,F32 b,F32 u,F32 on);
    void night(F32 shade);
    void drawRack();
    void drawLetter(const Hung& h);
    void drawFooter();
    void drawCandle();
    void drawMoth();
    void drawSign();
    void drawWatch();
    void drawMedal(S32 id,const Cut& c,F32 barred,F32 awake);
    void drawSpider();
    void drawMantel();
    void drawTool(S32 id,F32 heat,bool down);
    void drawPocket();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            if(i==Tools)continue;
            const std::string name=i<Choice?std::string(labels[i]):i==Brand?std::string("Vesper settings · Right-click for Themes"):
                llformat("Vesper choice %d",i-Choice+1);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i);},false);
            button->setVisible(false);mButton[i]=button;
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
        });
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){endVoice();});
    }
    void sleep() override
    {
        letGo();endVoice();AeloVesper::stop();mGrade={};mLook=0;
        mReading=mQuiet=mToolsDown=mToolsOver=mSnuffed=false;mPrivate=mSealed=mHitSeal=true;
        mPanel=mHot=None;mUntil=mLast=mReadAt=mPoked=mListed=0.;mOffset=mPage=mFlying=mHeld=mPokes=0;
        mArrive=mTime=mBeat=mDustFrom=mRage=mSpider=mSpiderStay=mFoot=0.f;mSpiderNext=16.f;
        mTransit=mSheetAge=99.f;mUnseal=1.f;mCourier=mFlutter=mShriek=mStamp=9.f;mReach=.1f;
        mBlinked=-9.f;mBlinkAt=4.f;mGlanceAt=mGlanceX=mGlanceY=0.f;mFromSize=mSeenWide=1.f;
        for(auto* spring:{&mDusk,&mFlap,&mHeed,&mRouse,&mSpread,&mLids,&mGazeX,&mGazeY,&mFlame,&mLean})spring->snap(0.f);
        mPupil.snap(1.f);
        for(auto& spring:mLift)spring.snap(0.f);
        for(auto& spring:mPress)spring.snap(0.f);
        for(auto& spring:mBarred)spring.snap(0.f);
        mTool={};mMedal={};mRope=mSign=mWatch=mSnuffer=mBob=Swing{};mTick.fill(0.f);
        mOwner.setNull();mLogin.setNull();mRows.clear();mMail.clear();mHung.clear();mPost.clear();mHover.fill(0.f);
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    bool pauseForMode() override
    {
        letGo();endVoice();mLast=0.;mReadAt=0.;mMail.clear();mRows.clear();mPanel=None;
        mHeld=0;mCourier=9.f;mSealed=true;mPost.clear();mHung.clear();
        AeloVesper::preview({});return true;
    }
    void settings() override {side(Settings);}
    bool overlayOpen() const override {return mPanel!=None;}
    S32 height() const override {return ll_round(204.f*mJewels);}
    S32 stackEnd() const override {return mRack.mRight;}
    LLRect voiceBox() const override {return mBox[Talk];}
    LLRect allToolsBox() const override {return overlayOpen()?LLRect():mBox[Tools];}
    void drawAllTools(const LLRect&,bool over,bool down) override
    {
        mToolsDown=down;mToolsOver=over;
        drawTool(Tools,mHover[Tools],down);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    // The full list stands on the mantel, over the key that called it.
    LLRect directoryPlace(S32 span,S32 tall) const override
    {
        const S32 foot=mMantel.mTop+26,right=mW-30;
        if(mMantel.isEmpty() || mW<span+60 || mH<foot+tall+60)return LLRect();
        return LLRect(right-span,foot+tall,right,foot);
    }
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        mListed=mNow;
        shrine(box.mLeft-17.f,box.mTop+27.f,box.mRight+17.f,box.mBottom-17.f,1.f,1.f);
        write(title,.5f*(box.mLeft+box.mRight),box.mTop-19.f,box.getWidth()-96.f,26.f,ivory,Face::Gothic);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK,bool) override
    {
        const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
        if(way && sizeLine()!=None && mButton[sizeLine()]->hasFocus()){mBob.push(-.5f*way);mSize.nudge(way,mNow);return true;}
        if(code!=KEY_ESCAPE)return false;
        if(overlayOpen()){side(None);return true;}
        if(mReading){activate(Envelope);return true;}
        return false;
    }
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(hit(x,y)!=None)AurexaAudio::reserveSignatureClick();
        if(overlayOpen() && !mPocket.pointInRect(x,y) && hit(x,y)==None){side(None);return true;}
        if(const S32 line=sizeLine();line!=None && mFocused && hit(x,y)==line)
        {
            mButton[line]->setFocus(true);
            if(mSize.over(x)){mSizing=true;gFocusMgr.setMouseCapture(this);pull(x);}
            return true;
        }
        return LLPanel::handleMouseDown(x,y,mask) || (overlayOpen() && mPocket.pointInRect(x,y));
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mSizing){pull(x);return true;}
        return LLPanel::handleHover(x,y,mask);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mSizing){pull(x);letGo();sound("snap");return true;}
        return LLPanel::handleMouseUp(x,y,mask);
    }
    void onMouseCaptureLost() override {mSizing=false;LLPanel::onMouseCaptureLost();}
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 id=hit(x,y);
        if(id!=None && id==sizeLine()){mSize.reset(mNow);sound("reset");return true;}
        if(id==Hush){side(Settings);return true;}
        if(id==Brand){LLFloaterReg::showInstance("aurexa_theme");return true;}
        if(id==Talk){LLFloaterReg::showInstance("chat_voice");return true;}
        if(id==Volume){LLFloaterReg::showInstance("aelo_settings");return true;}
        return LLPanel::handleRightMouseDown(x,y,mask);
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(clicks && sizeLine()!=None && hit(x,y)==sizeLine()){mBob.push(.5f*clicks);mSize.nudge(-clicks,mNow);return true;}
        const S32 page=overlayOpen()?(clicks>0?Forward:Back):(clicks>0?Next:Previous);
        if(clicks && (overlayOpen()?mPocket:mRack).pointInRect(x,y))
        {
            if(!mBox[page].isEmpty())activate(page);
            return true;
        }
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    void draw() override;
};

#include "llaelovesperactions.inc"
#include "llaelovespermoth.inc"
#include "llaelovesperpaint.inc"
}
