// SPDX-License-Identifier: LGPL-2.1-only
// MONO. The image inside the frame is the live viewer. Orbit keeps its
// normal tool directory and command permissions, even with the drawer folded.
namespace Mono
{
namespace Glide = AeloMono::Glide;
using AeloAppearance::rgb;
using AurexaProfileDraw::rounded;
using AurexaProfileDraw::ellipse;
using AurexaProfileDraw::mix;
using Glyph = AeloIcons::Icon;
LLHandle<LLView> sampler;

enum PageId : S32 { Camera, Light, Inventory, Outfits, Chat, People, Places, Sound, Shots, Alerts, Prefs, Profile, Tools };
constexpr const char* titles[] = {"Camera","Lighting","Inventory","Outfits","Chat","People","Places","Sound","Shots","Alerts","Settings","Profile","All tools"};
constexpr Glyph symbols[] = {Glyph::Photo,Glyph::Sky,Glyph::Folder,Glyph::Outfit,Glyph::Chat,Glyph::People,Glyph::Web,
    Glyph::Speaker,Glyph::Image,Glyph::Bell,Glyph::Sliders,Glyph::Profile,Glyph::Apps};
constexpr PageId sections[] = {Camera,Light,Inventory,Outfits,Chat,People,Tools};
enum Param : S32 { Lens, Exposure, Blur, Warmth, Colour, Vignette, Level, Pitch, Decay, Size, Speed, Pan };
struct Range
{
    const char* title;
    const char* key;
    const char* unit;
    F32 low, high, step;
    Glyph symbol;
};
constexpr Range ranges[] = {
    {"Focal length","lens","mm",24,110,1,Glyph::Photo},
    {"Exposure","ev","EV",-2,2,.1f,Glyph::Sky},
    {"Depth blur","blur","%",0,100,1,Glyph::View},
    {"Warmth","tone","",-100,100,1,Glyph::Sky},
    {"Saturation","colour","%",0,100,1,Glyph::View},
    {"Vignette","vign","%",0,100,1,Glyph::Moon},
    {"Click volume","AeloMonoLevel","%",0,100,1,Glyph::Speaker},
    {"Tick pitch","AeloMonoPitch","st",-12,12,1,Glyph::Sliders},
    {"Release","AeloMonoDecay","ms",25,190,1,Glyph::Clock},
    {"Sculpture size","AeloMonoSize","%",80,110,1,Glyph::Sliders},
    {"Glide time","speed","s",1,7,.5f,Glyph::Clock},
    {"Framing","pan","%",-100,100,1,Glyph::Move}
};
constexpr S32 groupFor(PageId p) {return p==Light?1:p==Sound?2:p==Prefs?3:0;}
constexpr bool instrument(PageId p) {return p==Camera || p==Light || p==Sound || p==Prefs;}
const auto white=rgb(0xf9f9fa), ash=rgb(0xb8b9be), graphite=rgb(0x0a0a0c), needle=rgb(0xecedff);

// Every pill, knob and panel rides on one of these.
struct Glider
{
    F32 at=0.f,speed=0.f;
    bool placed=false;
    operator F32() const {return at;}
    void step(F32 goal,F32 dt,bool motion,F32 pull=430.f,F32 drag=1.72f);
};

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    // The same rectangles are used for drawing, focus, hover and drag.
    enum : S32
    {
        Rail, Mic=Rail+7, Audio, Bell, Settings, User, Region, Money, Quiet,
        Play, Film, OpenShots, Save, Nearby, Back, Undo, Close, Dial, Cycle, Ruler,
        Mode, Meter=Mode+3, Option=Meter+2, Action=Option+2, Full, Prev, Next,
        Row, Earlier=Row+12, DeleteShot=Earlier+12, Count=DeleteShot+4, World
    };
    struct Item
    {
        std::string name, detail, command;
        Glyph icon=Glyph::Forward;
        LLUUID id;
        LLUUID image;
        LLUUID asset; // What a landmark points at, so a second press means the same place.
        Item(std::string title,std::string note,std::string action,Glyph symbol,
             LLUUID target=LLUUID::null,LLUUID cover=LLUUID::null):
            name(std::move(title)),detail(std::move(note)),command(std::move(action)),icon(symbol),id(target),image(cover){}
    };
    Launch mRun;
    std::function<void()> mDirectory;
    LLAvatarIconCtrl* mLoader=nullptr;
    LLLineEditor* mSay=nullptr;
    LLUUID mLook;
    bool mLocal=true;
    LLPointer<LLViewerFetchedTexture> mPortrait;
    LLUUID mUser,mSession,mPhoto,mRegionID,mConfirmID;
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::array<std::string,Count> mTips{};
    std::array<Param,4> mSelected{Lens,Warmth,Level,Size};
    std::vector<Item> mItems;
    std::vector<LLPointer<LLViewerFetchedTexture>> mCovers;
    // Only small GPU surfaces, scoped to this login and region.
    static constexpr S32 frames=13;
    static constexpr S32 capacity=4;
    std::array<LLRenderTarget,frames+capacity> mFrames;
    LLRenderTarget mResolve;
    std::array<bool,frames+capacity> mReady{};
    std::array<S32,capacity> mSlots{frames,frames+1,frames+2,frames+3};
    LLRect mDrawer,mStage,mBar,mCapsule,mLogo,mInner;
    S32 mW=0,mH=0,mHead=0,mLeft=0,mPane=0,mPad=0,mOffset=0,mMax=0,mHot=-1,mGrab=-1;
    S32 mAxis=0,mUnread=0,mPageStart=0,mConfirm=-1;
    // Where the first row of the open list lies and how far apart rows are.
    LLRect mRowBox;
    S32 mRowStep=0,mRowSide=1,mFloor=0;
    PageId mPage=Camera,mLastPage=Camera;
    Param mDrag=Lens;
    LLCoordGL mMouse,mPress;
    bool mFold=false,mQuiet=false,mMotion=true,mVoice=false,mFresh=false,mCompact=false,mTall=false;
    bool mNeedSample=false,mPlaying=false,mHeld=false,mPrivate=false;
    F32 mPop=1.f,mDial=.3f,mShape=0.f,mAngle=0.f,mAt=0.f,mPan=0.f,mFlash=0.f;
    F64 mNow=0.,mLast=0.,mTime=0.,mRefresh=0.,mNextSample=0.,mUntil=0.,mConfirmUntil=0.,mLastCue=0.;
    std::string mPlace,mParcel,mMoney,mHint;
    S32 mPlaceRoom=0,mMoneyRoom=0;
    Glider mPlaceWide,mMoneyWide;
    LLCoordGL mStill{-9999,-9999};
    // Motion. None of it decides what a press does.
    SignatureRest::Part mRest;
    SignatureRest::Arrival mSign;
    SignatureRest::Note mNote;
    Glider mHide,mSlide,mOut,mRailAt,mRailWide,mTab,mNoteAt,mNoteUp,mNoteWide,mRoll,mRise,mScroll;
    std::array<F32,7> mGrow{};
    std::array<F32,Count> mPush{};
    std::array<F32,2> mFlip{},mRail{};
    std::array<F32,capacity> mShift{};
    F32 mBirth=9.f,mTurn=9.f,mTurnSide=1.f,mSaved=9.f,mGone=0.f,mToast=0.f,mPeek=0.f,mLogoHeat=0.f,mCountUp=0.f,mNoteTurn=0.f,mPlay=0.f,mPeekX=0.f;
    F32 mSunAt=0.f,mSunUp=0.f,mLight=0.f,mGleam=0.f;
    F64 mSkyAt=0.,mDesk=0.,mNextTick=0.,mListen=0.;
    S32 mNoted=-1,mLastHot=-1,mUsed=-1,mSeenPage=-1,mSeenParam=-1,mSeenStart=0;
    bool mKeys=false,mLogoOver=false,mHushed=false;
    std::string mNoteName,mNoteLine;
    struct Bubble
    {
        std::string name,text,mark;
        std::vector<std::string> lines;
        LLUUID who;
        S32 width=0,height=0,times=1;
        bool mine=false,first=false; // The first of a run carries the name for all of it.
        S32 gap() const {return first?(mine?9:26):3;}
    };
    std::vector<Bubble> mBubbles;
    std::size_t mHeard=0;
    S32 mBubbleRoom=0,mTalk=0;
    F32 mGrew=0.f,mBeat=0.f;
    LLColor4 mBase,mSurface,mRaised;
    void hint(const std::string& s) {mHint=s;mUntil=mNow+2.7;}
    void problem() {const auto s=Glide::notice();hint(s.empty()?"This control is unavailable here":s);}
    void sound(S32 n=AeloMono::Tap) const {if(gFocusMgr.getAppHasFocus())AeloMono::cue(n);}
    void begin();
    void live(bool covered,F32 dt);
    void rest(bool covered,F32 dt);
    void settle(F32 dt);
    F32 away(F32 from) const;
    F32 shown(S32 i) const;
    S32 choice() const;
    bool noted(S32 id) const;
    void tells(S32 id,std::string& name,std::string& line) const;
    void put(S32 id,LLRect box,const std::string& tip);
    void layout(F32 dt);
    void drawerLayout();
    void browserLayout();
    void change(PageId page);
    void fold(bool folded);
    void quiet(bool on);
    void reset();
    void refresh();
    void rebuild();
    void choose(S32 index);
    void launch(const std::string& command);
    void activate(S32 id);
    void move(S32 x,S32 y);
    bool ownsInput(S32 x,S32 y) const;
    S32 hit(S32 x,S32 y) const;
    void release();
    void stopTalk();
    void play();
    void clearFilm();
    void forgetShot(S32 index);
    void resetStrip() {std::fill_n(mReady.begin(),frames,false);mNextSample=0.;mNeedSample=true;}
    Param param() const {return mSelected[groupFor(mPage)];}
    Param meter(S32 slot) const;
    F32 value(Param k) const;
    F32 fraction(Param k) const;
    std::string number(Param k,bool units=true) const {return number(k,units,value(k));}
    static std::string number(Param k,bool units,F32 v);
    void adjust(Param k,F32 v);
    void select(Param k);
    void seek(F32 t);
    bool confirm(S32 action,const std::string& message,const LLUUID& id=LLUUID::null);
    void label(const std::string& s,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,
        bool bold=false,LLFontGL::HAlign align=LLFontGL::LEFT) const;
    static const LLFontGL* face(F32 px,bool bold,F32& scale);
    static F32 wide(const std::string& s,F32 px,bool bold);
    static F32 letters(const LLWString& words,F32 px);
    static void letter(const std::string& one,F32 x,F32 y,F32 px,const LLColor4& ink);
    static void notch(F32 x,F32 y,F32 half,F32 thick,const LLColor4& ink);
    template<class Ink> static void band(const LLRect& r,F32 radius,F32 inner,F32 outer,const Ink& ink);
    void lift(LLRect r,F32 radius,F32 strength) const;
    void plate(LLRect r,F32 radius,const LLColor4& fill,F32 heat=0.f) const;
    template<class Draw> void arriving(S32 order,const LLRect& r,const Draw& paint) const;
    void segments(const LLRect& strip,S32 count,F32 radius) const;
    void center(const std::string& s,const LLRect& r,F32 px,const LLColor4& color,bool bold=false) const
    {label(s,r.getCenterX(),r.getCenterY(),r.getWidth()-4,px,color,bold,LLFontGL::HCENTER);}
    static void box(LLRect r,F32 radius,LLColor4 color);
    static void dot(S32 x,S32 y,F32 d,const LLColor4& color);
    static void slab(F32 x,F32 y,F32 w,F32 h,F32 radius,const LLColor4& color);
    static void shape(const LLVector2* at,S32 n,const LLColor4& ink);
    static void glyph(Glyph icon,S32 x,S32 y,F32 d,const LLColor4& color);
    void keyFace(S32 id,Glyph icon,S32 size,bool wash=false) const;
    void pill(S32 id,const std::string& title,bool bright=false) const;
    void toggle(S32 id,Glyph icon,const std::string& title,F32 on);
    void paintPlay(F32 x,F32 y,F32 size) const;
    template<class Draw> void rolling(S32 count,const Draw& row) const;
    void listen();
    static std::vector<std::string> wrap(const std::string& words,F32 px,S32 room,S32 most);
    static void fade(const LLRect& r,const LLColor4& top,const LLColor4& foot);
    void paintFrame();
    void paintHeader();
    void paintBar();
    void paintInstrument();
    void paintBrowser();
    void paintChat();
    void paintLooks();
    void sendNearby();
    void favorite(S32 index);
    void paintShot(S32 i,const LLRect& dest);
    void paintRuler();
    void paintMeter(S32 index);
    void paintDial();
    void paintDrawer();
    void paintGuides();
    void paintRim(F32 show) const;
    void paintIris() const;
    void paintKeep();
    void paintPeek();
    bool naming() const;
    void paintDusk() const;
    void paintSign();
    void paintNote();
    void paintToast();
    void paintFocus() const;
    S32 nearest(F32 at,F32& gap) const;
    void mini(F32 at,const LLRect& r,F32 alpha=1.f,S32 shotIndex=-1,F32 radius=0.f);
    static void photo(const LLRect& r,F32 radius,U32 name,const LLRectf& uv,const LLColor4& ink);
    void stroke(const char* path,S32 x,S32 y,F32 d,const LLColor4& color,F32 weight) const;
public:
    Hud(const LLPanel::Params& params,Launch launchCommand,std::function<void()> directory);
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void sleep() override;
    void settings() override {change(Prefs);}
    bool overlayOpen() const override {return false;}
    // Windows and chat keep their place while the camera steps back.
    S32 height() const override {return mQuiet?0:mFloor+6;}
    S32 stackEnd() const override {return mQuiet || mCompact || mFold ? 12 : mPane+21;}
    S32 topInset() const {return mQuiet?0:mHead+60;}
    LLRect voiceBox() const override {return mBox[Mic];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return mLogo;}
    void drawAllTools(const LLRect& rect,bool over,bool pressed) override;
    void drawDirectory(const LLRect& r,const std::string& title) override;
    void sample();
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false) || LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {mGrab=-1;LLPanel::onMouseCaptureLost();}
    void draw() override;
};

#include "llaelomonoliving.inc"
#include "llaelomonocontrols.inc"
#include "llaelomonobrowser.inc"
#include "llaelomonopaint.inc"
} // namespace Mono
