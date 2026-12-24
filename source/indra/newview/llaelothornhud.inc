// SPDX-License-Identifier: LGPL-2.1-only
// THORN. An eye in a shrine of iron and bone, six chapel windows with what
// people left in front of them, and three takes seen through dead stone.
namespace Thorn
{
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
using Frame=AeloThorn::Shot::Frame;
namespace Shot=AeloThorn::Shot;

using SignaturePiece::Cut;
using SignaturePiece::Pose;
using SignaturePiece::Bright;
using SignaturePiece::Swing;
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
using SignaturePiece::along;
using SignaturePiece::chain;
using SignaturePiece::Face;
using SignaturePiece::measure;
using SignaturePiece::write;
using SignaturePiece::stain;

// Old bone, dried blood, and the light behind the glass.
const auto bone=rgb(0xe8dcc6), mist=rgb(0xa99d8c), ink=rgb(0x050406), garnet=rgb(0xd3201f);
const auto pearl=rgb(0xfff2dc), fire=rgb(0xff2a16);
constexpr const char* sequence="AeloThornSequence";
constexpr Frame defaults[]={{1.f,0.f,0.f,0.f},{1.46f,5.f,0.f,-.04f},{2.55f,14.f,-.03f,-.11f}};
constexpr const char* cuts[]={"Wide","Portrait","Detail"};
LLHandle<LLView> sampler;

#include "llaelothornart.inc"

F32 ease(F32 value)
{
    const F32 x=llclamp(value,0.f,1.f);
    return x*x*(3.f-2.f*x);
}

SignatureSize::Fit fitOf(S32 width,S32 height)
{
    const F32 room=SignatureSize::room(width,height);
    return {llclamp(room,.66f,1.f),room,.5f};
}
// Very small windows have one size, which only just fits.
F32 designScale(S32 width,S32 height)
{
    if(height<410)return .47f;
    if(width<=585)return .55f;
    return fitOf(width,height).now();
}

S32 headerHeight(S32 width,S32 height)
{
    if(height<410)return 44;
    if(width<=585)return 84;
    return ll_round(78.f*designScale(width,height));
}

S32 dockHeight(S32 width,S32 height)
{
    if(height<410)return 68;
    if(width<=585)return 122;
    return ll_round(146.f*designScale(width,height));
}

// A steady random number in 0..1 for the n-th event, so the eye's blinks and
// glances never fall into a pattern.
F32 roll(U32 n)
{
    n=(n<<13U)^n;
    n=n*(n*n*15731U+789221U)+1376312589U;
    return F32(n&0x7fffffffU)/F32(0x7fffffff);
}

F32 lidAt(F32 t)
{
    return t>0.f && t<.17f?std::sin(t*F_PI/.17f):0.f;
}

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    using Entry=AeloSidekickCollection::Entry;
    enum : S32
    {
        Inventory, Outfits, Chat, Light, Lens, Tools, Brand, Region, Talk, Audio,
        Clean, Leave, Play, Wide, Portrait, Detail, Wire, Duration, Close, Adjust,
        Reset, Preview, Back, Full, Nearby, People, Send, Row, Pin=Row+3, Prev=Pin+3,
        Next, Motion, Sounds, Size, Themes, Restore, Prefs, Count, Pan
    };
    static constexpr const char* tips[]={
        "Inventory · Right-click to open directly","Outfits · Right-click to open directly","Chat · Right-click to open directly",
        "Light · Change shot exposure","Lens · Change shot zoom and framing","All tools",
        "Thorn settings · Right-click for Themes","Places · Right-click for map","Hold to talk · Right-click for voice settings",
        "Mute sound · Right-click for the volume mixer","Hide controls · Esc to return","Show controls or stop playback",
        "Click to play or stop · Drag across the eye or scroll to change shots · Right-click for live camera","Wide","Portrait","Detail",
        "Scrub camera sequence · Drag or use the arrow keys","Change duration · 3, 6 or 9 seconds","Back to shots",
        "Adjust this shot · Drag or use the arrow keys","Reset this shot","Play sequence","Back to shots",
        "Open the full window","Nearby chat","People","Send to nearby chat",
        "First item","Second item","Third item","Pin first item","Pin second item","Pin third item",
        "Previous three","Next three","Thorn motion","Thorn sound cues",SignatureSize::about,"Themes","Restore all three shots","Viewer settings"
    };
    static_assert(std::size(tips)==Count);
    Launch mRun;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/thorn.png"};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::array<F32,3> mChosen{};
    std::array<Frame,3> mShots{};
    std::array<std::vector<LLUUID>,2> mPins;
    std::vector<Entry> mEntries;
    LLLineEditor* mSay=nullptr;
    LLRect mPanel, mEdit;
    LLCoordGL mPress;
    LLUUID mUser, mSession, mRegion;
    LLRenderTarget mFilm,mResolve;
    std::string mPlace,mClock,mHint;
    S32 mW=0,mH=0,mSheet=-1,mHot=-1,mGrab=-1,mPage=0,mStep=0,mShot=0,mSeconds=6,mEye=0;
    F64 mNow=0.,mLast=0.,mSince=0.,mRefresh=0.,mUntil=0.,mNextSample=0.;
    F32 mTime=0.f,mOpen=1.f,mPanelAge=0.f,mSlide=0.f,mStart=0.f,mGoal=0.f,mGazeX=0.f,mGazeY=0.f;
    bool mMotion=true,mPrivate=false,mReady=false,mTalking=false,mPlaying=false,mClean=false,mComposed=false;
    Frame mBase{};
    // The eye stays in its socket. Only its gaze, slit and lids move.
    LLRect mSeat;
    AeloMotion::Spring mLookX,mLookY,mTwang,mPupil,mBristle,mLid,mDread,mShutter,mFlip;
    std::array<AeloMotion::Spring,6> mLift{},mSink{};
    std::array<AeloMotion::Spring,3> mBarb{};
    std::array<AeloMotion::Spring,2> mNail{};
    std::array<F32,2> mToggle{{1.f,1.f}};
    SignatureSize::Line mSize;
    std::array<Swing,3> mKeys{};
    Swing mChains,mSign;
    F32 mArrive=99.f,mQuill=2.4f,mSway=0.f,mRackX=0.f,mRackY=0.f,mRackK=1.f;
    F32 mBlinked=-9.f,mBlinkAt=2.2f,mGlanceAt=0.f,mGlanceX=0.f,mGlanceY=0.f,mStill=0.f;
    F32 mJudged=-9.f,mScrubBase=0.f,mBeatPhase=0.f,mPulse=0.f,mRipple=-9.f;
    S32 mRippleKey=-1;
    bool mScrubbing=false,mScrubWasLive=false;
    F32 mFix=0.f,mWide=0.f,mScowl=0.f,mBlaze=0.f,mSeen=0.f,mHeld=0.f,mWrath=0.f;
    F32 mStruck=-9.f,mLashed=-9.f,mLooked=-9.f;
    bool mOnEye=false,mArmed=false;
    U32 mBeat=0;
    S32 mMouseX=0,mMouseY=0;
    bool mTwice=false,mToolsDown=false;
    void sound(const char* cue,S32 index=0) const
    {
        if(gFocusMgr.getAppHasFocus() && gSavedSettings.getBOOL("AeloThornSounds"))
            AurexaAudio::playSignature(cue,index);
    }
    void hint(const std::string& message) {mHint=message;mUntil=mNow+2.6;}
    void release();
    void stopTalk();
    void read();
    void save() const;
    void refresh();
    void populate();
    void choose(S32 index,bool pin);
    void show(S32 page);
    void send();
    void activate(S32 id);
    void launch(S32 id);
    void layout();
    S32 hit(S32 x,S32 y) const;
    bool live() const;
    void clearFilm();
    void advance();
    void play();
    void leave(bool finish=false);
    void resetCamera();
    bool apply(F32 t);
    void seek(F32 slide,bool snap,bool lock=false);
    void move(S32 x,S32 y);
    void adjust(F32 amount);
    F32 level() const;
    Frame frame(F32 slide) const;
    F32 scale() const {return designScale(mW,mH);}
    F32 progress() const {return mPlaying?llclamp(F32(mNow-mSince)/mSeconds,0.f,1.f):0.f;}
    // The shrine around the eye, then everything that lives in it.
    struct Socket;
    Socket socket() const;
    template<class Edge> void veil(const Socket& e,const Edge& upper) const;
    void paintEye();
    void paintBriar();
    void paintPetals();
    void paintWrath();
    void provoke();
    void relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop);
    void ember(F32 x,F32 y,F32 rx,F32 ry,F32 strength) const;
    void sparks(F32 x,F32 y,F32 spread,F32 height,S32 count,S32 seed,F32 strength) const;
    void flame(F32 x,F32 y,F32 wide,F32 heat,S32 seed,F32 alpha);
    void offering(S32 id,F32 x,F32 y,F32 k,F32 h,F32 alpha);
    void keycap(S32 id,const LLRect& box,F32 heat,bool down);
    void medal(S32 id,const Cut& c,F32 barred,F32 awake);
    void paintRack();
    void paintHeader();
    void paintName();
    void altar(F32 l,F32 t,F32 r,F32 b,F32 u,F32 on);
    void paintSheet();
    void thumbnail(S32 id,F32 x,F32 y,F32 k,F32 active);
    void banner(F32 x,F32 y,F32 wide,F32 tall,F32 alpha,F32 turn=0.f);
public:
    Hud(const LLPanel::Params& p,Launch run,std::function<void()> directory);
    void sleep() override;
    bool pauseForMode() override {sleep();return true;}
    void settings() override {if(mClean)leave();show(Brand);}
    bool overlayOpen() const override {return mSheet>=0;}
    S32 height() const override {return mClean?0:dockHeight(mW,mH);}
    S32 stackEnd() const override {return mClean?0:llmax(mPanel.mRight,mBox[Detail].mRight);}
    LLRect voiceBox() const override {return mClean?LLRect():mBox[Talk];}
    LLRect allToolsBox() const override {return mClean || mSheet>=0?LLRect():mBox[Tools];}
    void drawAllTools(const LLRect& box,bool over,bool down) override
    {
        if(mMotion && down && !mToolsDown)
        {
            mRipple=mTime;mRippleKey=Tools;
            mTwang.velocity=llmin(48.f,mTwang.velocity+5.f);
            for(auto& key:mKeys)key.push(2.6f*(chance(++mBeat)-.5f)+1.2f);
        }
        mToolsDown=down;
        keycap(Tools,box,over||down?llmax(.37f,mHeat[Tools]):mHeat[Tools],down);
    }
    // The full list opens over the key that called it.
    LLRect directoryPlace(S32 span,S32 tall) const override
    {
        const auto& key=mBox[Tools];
        if(key.isEmpty() || mW<span+56 || mH<key.mTop+tall+72)return LLRect();
        const S32 left=llclamp(key.getCenterX()-span/2,28,mW-span-28),foot=key.mTop+30;
        return LLRect(left,foot+tall,left+span,foot);
    }
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        altar(box.mLeft-17.f,box.mTop+31.f,box.mRight+17.f,box.mBottom-15.f,1.f,1.f);
        write(title,.5f*(box.mLeft+box.mRight),box.mTop-19.f,box.getWidth()-96.f,26.f,mix(bone,pearl,.4f),Face::Gothic);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {mGrab=-1;LLPanel::onMouseCaptureLost();}
    void sample();
    void draw() override;
};

#include "llaelothornsequence.inc"
#include "llaelothorncontrols.inc"
#include "llaelothorncrown.inc"
#include "llaelothornpaint.inc"
}
