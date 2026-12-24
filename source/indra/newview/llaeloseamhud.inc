// SPDX-License-Identifier: LGPL-2.1-only
// SEAM. The front of a black battle jacket, and something that lives behind
// its zipper. Tools are patches sewn on denim, what you keep is held with
// safety pins, and the teeth, the pull and the thing in the dark all move.
namespace Seam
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
using SignaturePiece::mixed;
using SignaturePiece::land;
using SignaturePiece::drift;
using SignaturePiece::chance;
using SignaturePiece::spot;
using SignaturePiece::spotAt;
using SignaturePiece::put;
using SignaturePiece::warp;
using SignaturePiece::shadow;
using SignaturePiece::glow;
using SignaturePiece::lift;
using SignaturePiece::gleam;
using SignaturePiece::chain;
using SignaturePiece::slip;
using SignaturePiece::measure;
using SignaturePiece::fitted;
using SignaturePiece::write;

// Bone thread, worn steel, and one red.
const auto bone=rgb(0xe8dfcf),ash=rgb(0xa8a096),ink=rgb(0x050406),pearl=rgb(0xfffaf0),steel=rgb(0xb9c0ca);
const auto rose=rgb(0xc2253f),blood=rgb(0xff4d5e),pit=rgb(0x030204);

#include "llaeloseamart.inc"

inline F32 unit(F32 t){return llclamp(t,0.f,1.f);}
inline F32 ease(F32 t){t=unit(t);return t*t*(3.f-2.f*t);}
// The jacket is cut for a 1280 x 720 frame. Reserve enough room for its
// patches and their names even in a small, vertically stacked HUD.
inline SignatureSize::Fit fitOf(S32 w,S32 h)
{
    const F32 room=SignatureSize::room(w,h);
    return {llmax(llmin(w/585.f,.76f),llmin(1.f,room)),room,.5f};
}
inline F32 scaleFor(S32 w,S32 h) {return fitOf(w,h).now();}
inline bool narrow(S32 w){return w<580;}
S32 headerHeight(S32 w,S32 h){return narrow(w)?102:ll_round(105.f*scaleFor(w,h));}

// Split light: a local grade on the world, never written into the saved look.
struct Look {const char* name;AeloVesper::Grade grade;};
constexpr Look looks[]={
    {"Original",{}},
    {"Noir",{1.f,1.2f,0.f,-.04f}},
    {"Silver",{1.f,1.2f,0.f,-.04f,1.f}},
    {"Selvedge",{1.f,1.2f,0.f,-.04f,2.f}}};
constexpr S32 lookCount=S32(std::size(looks));

// Where each patch is sewn, in the designer's units from the top left of the
// flap: its middle, how wide it is, its lean, and where its safety pin goes.
struct Patch {const Cut* art;F32 x,y,wide,turn,pinX,pinY,pinTurn;};
constexpr Patch patches[]={
    {&Art::coffin,64.f,189.f,91.f,.05f,27.f,-44.f,-.72f},
    {&Art::corset,170.f,186.f,102.f,-.03f,31.f,-33.f,-.62f},
    {&Art::camera,88.f,330.f,129.f,-.035f,48.f,-44.f,-.80f},
    {&Art::mouth,239.f,327.f,125.f,.04f,42.f,-43.f,-.66f},
    {&Art::hands,94.f,451.f,148.f,.06f,53.f,-27.f,-.50f},
    {&Art::eclipse,277.f,187.f,83.f,-.05f,24.f,-43.f,-.75f},
    {&Art::nails,232.f,465.f,126.f,0.f,0.f,0.f,0.f}};
constexpr S32 patchCount=S32(std::size(patches));

// The five arms: how far down the zipper each one roots, and the stretch of
// the slider's run that lets it out.
struct Root {F32 at,from,span;};
constexpr Root roots[]={{104.f,60.f,150.f},{206.f,164.f,165.f},{352.f,318.f,170.f},{436.f,404.f,150.f},{520.f,480.f,190.f}};
// The hand comes out where the slider has gone well past.
constexpr Root wrist{284.f,250.f,150.f};
// A few points down a drawn arm, kept so that a touch can find the arm and
// the arm can find the pointer.
struct Limb
{
    static constexpr S32 Points=25;
    std::array<F32,Points> x{},y{},r{};
    bool out=false;
};
// The eyes in the dark: how far down the zipper, how far from the denim (0 to
// 1), how wide, their lean, and which kind.
struct Eye {F32 at,in,wide,turn;S32 kind;};
constexpr Eye eyes[]={{60.f,.50f,25.f,.20f,1},{152.f,.42f,32.f,-.12f,0},{246.f,.58f,27.f,.14f,2},{316.f,.46f,34.f,-.08f,1},
    {398.f,.52f,30.f,.10f,0},{474.f,.44f,37.f,.34f,2},{590.f,.52f,58.f,-.62f,0},{668.f,.50f,33.f,-.20f,1},{736.f,.48f,27.f,.06f,2}};
constexpr S32 eyeCount=S32(std::size(eyes));
struct Knot {F32 x,y;};

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Inventory,Outfits,Photo,Chat,People,Light,Tools,Pin,Pull=Pin+6,Place,Compass,Talk,Volume,Shot,Look,Rose,
        Stud,Close=Stud+6,Choice,Size=Choice+2,Count=Choice+5,None=-1
    };
    static constexpr S32 Rows=6;
    static constexpr const char* names[]={"Inventory","Outfits","Photo Studio","Chat","People","Lighting","All tools"};
    static constexpr const char* keys[]={"inventory","outfits","photo","chat","people","lighting"};
    static constexpr const char* labels[]={"Inventory","Outfits","Photo Studio","Chat","People","Lighting","All tools",
        "Pin Inventory","Pin Outfits","Pin Photo Studio","Pin Chat","Pin People","Pin Lighting",
        "Click or drag to open or seal the void · Right-click for Seam settings","Places","Compass · Right-click for the world map",
        "Hold to talk · Right-click for voice settings","Mute or unmute sound","Save a snapshot",
        "Split light · Click to cycle, hold for original, drag left to choose · Right-click for Seam settings",
        "Seam settings · Right-click for Themes"};
    static_assert(std::size(labels)==Stud);
    static_assert(patchCount==Tools+1);
    struct Point {F32 x=0.f,y=0.f,d=0.f;};
    struct Spot {F32 x,y,tx,ty;};
    Launch mLaunch;
    // Places along the zipper, worked out once a frame: the middle of its far
    // side, the way into the jacket, and how far the teeth stand apart there.
    struct Rim {F32 x,y,nx,ny,gap;};
    // Above its first stop and past its last the teeth run on to the edge of
    // the screen.
    static constexpr S32 Rims=165,Edges=106;
    static constexpr F32 Head=24.f,Tail=70.f;
    // How a tool's patch lies right now.
    struct Lie {F32 x,y,wide,squash,turn,alpha,size;};
    SignatureAtlas mArt{"aurexa/signature/seam.png"};
    std::function<void()> mDirectory;
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHover{};
    std::array<bool,Rows> mPins{};
    std::array<F32,Rows> mPinAge{9.f,9.f,9.f,9.f,9.f,9.f};
    std::array<S32,6> mStudTool{};
    std::vector<Point> mPath;
    std::array<Rim,Rims> mRims{};
    std::array<F32,Rims> mRun{};
    std::array<F32,Edges> mEdge{};
    F32 mLength=1.f;
    LLUUID mOwner,mLogin;
    std::string mPlace,mClock,mBalance,mRate,mNote;
    S32 mW=0,mH=0,mPathW=0,mPathH=0,mHot=None,mLook=1,mUnread=0,mStuds=0;
    // Clocks: since the theme opened, since a look was chosen, since a message
    // came, and of everything that moves on its own.
    F32 mScale=1.f,mDrop=1.f,mShown=1.f,mArrive=99.f,mFlash=9.f,mBadge=9.f,mAge=0.f,mHeading=0.f,mSheet=1.f;
    AeloMotion::Spring mDial,mNeedle,mSwing,mGather;
    F32 mLevel=0.f,mKnock=9.f,mRush=0.f;
    std::array<AeloMotion::Spring,Rows> mTurn{};
    std::array<AeloMotion::Spring,Tools+1> mLift{},mPushed{};
    std::array<AeloMotion::Spring,4> mLetter{};
    std::array<AeloMotion::Spring,2> mBarred{},mSwitch{};
    Swing mCharm,mBelt,mLinks;
    F64 mNow=0.,mLast=0.,mReadAt=0.,mUntil=0.,mListed=0.;
    bool mZipped=false,mMotion=false,mFocused=false,mTalking=false,mSettings=false,mPrivate=true,mAside=true;
    bool mHolding=false,mSizing=false,mDragging=false;
    SignatureSize::Line mSize;
    bool mUnzipPlayed=false;
    F64 mNextUnleash=0.;
    bool mSampling=false,mScrubbing=false,mCompare=false;
    S32 mSample=0;
    F64 mPressedAt=0.;
    F32 mRibbon=0.f,mAnchor=0.f;
    LLCoordGL mPress;
    F32 mPressAt=0.f;
    AeloVesper::Grade mGrade;
    LLRect mPocket,mLeather;
    // What lives in the lining. Each arm follows the slider out and is dragged
    // back in by it (mFree), shrinks from a touch (mFlinch) and leans after a
    // pointer that comes close; a touch runs through the rest as a shudder.
    // Zipped up, one arm comes out to meet a pointer by the seam (mPeek).
    static constexpr S32 Arms=S32(std::size(roots));
    std::array<Limb,Arms+1> mArm{};
    std::array<AeloMotion::Spring,Arms> mFlinch{},mResponse{},mLeanX{},mLeanY{};
    std::array<F32,Arms> mFree{};
    AeloMotion::Spring mShiver,mPeek,mYawn,mGrip,mWatch;
    std::array<F32,eyeCount> mSquint{};
    LLVector2 mGrasp;
    F32 mPeekY=300.f,mYawnAt=300.f,mGripFree=0.f;
    F32 mMouseX=0.f,mMouseY=0.f,mTick=9.f,mShy=0.f,mHide=0.f;
    bool mPointing=false;
    // A needle sews a stitch under the name of the patch in hand.
    std::array<F32,Tools+1> mSew{};
    F32 mWind=0.f;
    // The blade of light crosses once for a look that is chosen. Its clock is
    // its own, so a sample tried and let go cannot start it half way.
    F32 mBlade=9.f;
    F32 threshold() const
    {
        const F32 margin=80.f*mScale/(.6f*mW+mH);
        return 1.f+margin-(1.f+2.f*margin)*ease(mBlade/1.15f);
    }
    S32 mPrevious=0;
    S32 mBladeLook=0;

    void sound(const char* cue,S32 index=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloSeamSounds"))AurexaAudio::playSignature(cue,index);
    }
    void hint(const std::string& message){mNote=message;mUntil=mNow+2.2;}
    void endVoice(){if(mTalking)mLaunch("speak",true);mTalking=false;}
    bool canRead() const
    {
        return mFocused && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("recvim") && pictureNotices() &&
            !RPTopBar::suppressNotificationPopups();
    }
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=0;--i)
            if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
        return None;
    }
    // The zipper runs down the flap's right edge and sweeps to the lower left.
    // u is the fraction of its length from the top.
    Spot at(F32 u) const;
    F32 closedAt() const {return 0.f;}
    F32 sliderAt() const {return 1.f-unit(mShown);}
    F32 gather() const {return .058f+.942f*sliderAt();}
    F32 rowScale() const {return llmax(mScale,llmin(.81f,1.4f*mScale));}
    // Sealed, what is pinned stands in one column on the closed teeth.
    F32 rowY(S32 i) const {return F32(mH)-(190.f+56.f*i)*mDrop;}
    F32 rowAlpha(F32) const {return unit((sliderAt()-.45f)/.4f);}
    // What belongs to the zipper keeps its shape in a low window.
    F32 pullScale() const {return llmin(mScale,1.25f*mDrop);}
    F32 patchScale() const {return llmin(mScale,mDrop);}
    // Where the pull hangs, the ring at the end of the slider.
    Spot ringAt() const
    {
        auto p=at(sliderAt());
        p.x+=15.f*pullScale()*p.tx;p.y+=15.f*pullScale()*p.ty;
        return p;
    }
    // The pull has much less room to swing at the ends of the rail.
    F32 pullAngle(F32 x,F32 swing) const
    {
        const F32 space=llmin(x,mW-x)/llmax(.01f,pullScale());
        const F32 limit=llclamp((space-13.f)/88.f,.001f,1.2f);
        return limit*std::tanh(swing/limit);
    }
    Spot gripAt(F32 u) const;
    bool smallDial() const {return mW<460 && mH<495;}
    F32 project(F32 x,F32 y) const;
    void drag(S32 x,S32 y);
    void letGo();
    void buildPath();
    void readPins();
    void writePins();
    void refresh();
    void playUnzip();
    void zip(bool up);
    void pickLook(S32 look);
    void beginSwatch(S32 x,S32 y);
    void moveSwatch(S32 x,S32 y);
    void endSwatch(bool keep);
    // The samples come out over the eye, which shows what each of them does.
    S32 swatchY() const
    {
        const S32 over=mBox[Look].mTop+46;
        return smallDial() || over+150>mH?llmax(smallDial()?109:87,mPress.mY+42):over;
    }
    F32 swatchStart() const {return mAnchor;}
    F32 swatchPitch() const {return llclamp((swatchStart()-36.f)/(lookCount-1),40.f,78.f);}
    S32 shownLook() const {return mSampling && (mScrubbing || mCompare)?mSample:mLook;}
    S32 cycle() const {return mLook>=lookCount-1?1:mLook+1;}
    void open(S32 tool);
    void activate(S32 id);
    LLRect patchBox(S32 i) const;
    LLRect pinBox(S32 i) const;
    void layout();
    void swing(F32 dt);
    // What lives in the dark
    void being(F32 dt);
    bool touch(S32 x,S32 y);
    F32 gape(F32 e) const;
    void survey();
    Rim rim(F32 e) const;
    // Teeth and stitches keep their distance on the screen, however tightly
    // the cloth is gathered: the place on the zipper after so much of it.
    F32 reach(F32 run) const;
    LLVector2 lip(const Rim& r,F32 in) const {return LLVector2(r.x+r.nx*in*pullScale(),r.y+r.ny*in*pullScale());}
    // Bare colour along the zipper. in() says how far into the jacket each of
    // its lines runs, tone() what colour it has there.
    // Red yarn hung between two places.
    void yarn(const LLVector2& a,const LLVector2& b,F32 sag,F32 thick,F32 alpha);
    template<class In,class Tone> void ribbon(F32 from,F32 to,S32 lines,const In& in,const Tone& tone) const
    {
        if(to-from<2.f)return;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const S32 steps=llclamp(S32((to-from)/9.f),2,100);
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<steps;++i)
        {
            const F32 a=mixed(from,to,F32(i)/steps),b=mixed(from,to,F32(i+1)/steps);
            const Rim p=rim(a),q=rim(b);
            const auto corner=[&](const Rim& r,F32 e,S32 j)
            {
                const LLVector2 spot=lip(r,in(r,j));
                gGL.color4fv(tone(e,j).mV);gGL.vertex2f(spot.mV[VX],spot.mV[VY]);
            };
            for(S32 j=0;j+1<lines;++j)
            {
                corner(p,a,j);corner(q,b,j);corner(q,b,j+1);
                corner(p,a,j);corner(q,b,j+1);corner(p,a,j+1);
            }
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
    struct Reach {F32 x,y,sx,sy,thick,grown,time,excited,bend,leanX=0.f,leanY=0.f,alpha=1.f;bool flip=false;};
    void limb(const Cut& c,F32 axis,bool tapers,const Knot* spine,S32 knots,const Reach& r,Limb* kept=nullptr);
    void gaze(F32 x,F32 y,F32 wide,F32 turn,F32 open,F32 lookX,F32 lookY,const Cut& iris,F32 grown,F32 spin,S32 pupil,F32 wide2,const LLColor4& tint,F32 alpha);
    void drawDark();
    void drawEyes();
    void drawArms();
    void drawHand();
    void drawPeek();
    // The jacket
    void drawCloth();
    void drawTrim(F32 a,F32 b,F32 top,F32 bottom,bool inner,F32 shade);
    void drawTeeth(bool inner);
    void drawPull();
    void drawWord();
    Lie lie(S32 i) const;
    void drawPatch(S32 i,F32 heat,bool down);
    void print(S32 i,const Pose& p,F32 heat,F32 alpha);
    void safety(F32 x,F32 y,F32 wide,F32 turn,F32 shut,F32 heat,F32 alpha);
    void label(const std::string& words,F32 x,F32 y,F32 px,F32 heat,F32 alpha,F32 turn=0.f,F32 sewn=0.f,F32 open=1.f);
    void hide(F32 l,F32 t,F32 r,F32 b,F32 k,F32 turn,F32 px,F32 py);
    void badge(const Cut& c,S32 id,F32 x,F32 y,F32 size,F32 turn,F32 barred,F32 awake);
    void drawLeather();
    void drawWatcher();
    void drawSamples();
    void weave(F32 l,F32 t,F32 r,F32 b,F32 tile,F32 light,F32 alpha);
    void piping(const LLVector2* at,S32 count,F32 wide,F32 light,F32 alpha);
    void hem(const LLVector2& a,const LLVector2& b,F32 wide,F32 light,F32 alpha)
    {
        const LLVector2 ends[]={a,b};
        piping(ends,2,wide,light,alpha);
    }
    void cast(F32 l,F32 t,F32 r,F32 b,F32 soft,F32 low,F32 strength);
    void stitch(F32 ax,F32 ay,F32 bx,F32 by,F32 thick,const LLColor4& tint) const;
    void pocket(F32 l,F32 t,F32 r,F32 b,F32 above,F32 lip,F32 u,F32 on);
    void cross(F32 x,F32 y,F32 size,F32 heat,F32 alpha);
    void drawPocket();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            if(i==Tools)continue;
            const std::string name=i<Stud?std::string(labels[i]):i<Close?llformat("Seam pinned tool %d",i-Stud+1):
                i==Close?std::string("Close Seam settings"):i==Size?std::string(SignatureSize::about):llformat("Seam setting %d",i-Choice+1);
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
        letGo();endVoice();AeloVesper::stop();mGrade={};
        mSettings=false;mHot=None;mUntil=mLast=mReadAt=mNextUnleash=mListed=0.;mUnread=0;
        mUnzipPlayed=false;mAside=true;
        mSwing.snap(0.f);mGather.snap(1.f);mDial.snap(0.f);mNeedle.snap(0.f);
        mArrive=mLevel=mAge=mRush=mRibbon=0.f;mKnock=9.f;
        for(auto& turn:mTurn)turn.snap(0.f);
        for(auto& spring:mLift)spring.snap(0.f);
        for(auto& spring:mPushed)spring.snap(0.f);
        for(auto& spring:mLetter)spring.snap(0.f);
        for(auto& spring:mBarred)spring.snap(0.f);
        mCharm=mBelt=mLinks=Swing{};
        mFlash=mBadge=9.f;mHover.fill(0.f);mPinAge.fill(9.f);
        for(S32 i=0;i<Arms;++i)
        {
            mFlinch[i].snap(0.f);mResponse[i].snap(0.f);
            mLeanX[i].snap(0.f);mLeanY[i].snap(0.f);
        }
        for(auto& kept:mArm)kept.out=false;
        mFree.fill(0.f);mSew.fill(0.f);mSquint.fill(0.f);
        mPointing=false;mTick=9.f;mShy=mHide=mGripFree=0.f;mBlade=9.f;
        for(auto* spring:{&mShiver,&mPeek,&mYawn,&mGrip,&mWatch})spring->snap(0.f);
        mPeekY=mYawnAt=300.f;
        mWind=0.f;
        mOwner.setNull();mLogin.setNull();
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    bool pauseForMode() override
    {
        letGo();endVoice();mLast=0.;mReadAt=0.;mSettings=false;mRibbon=0.f;
        AeloVesper::preview({});mGrade={};return true;
    }
    void settings() override {letGo();mSettings=!mSettings;mSheet=0.f;sound(mSettings?"open":"close");layout();}
    bool overlayOpen() const override {return mSettings;}
    S32 height() const override {return 58;}
    S32 stackEnd() const override {return ll_round((400.f*gather()+12.f)*mScale);}
    LLRect voiceBox() const override {return mBox[Talk];}
    LLRect allToolsBox() const override {return mSettings?LLRect():mBox[Tools];}
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override
    {
        if(code==KEY_ESCAPE && mSampling){endSwatch(false);return true;}
        if(code==KEY_ESCAPE && mHolding){letGo();return true;}
        if(!mSampling && !mHolding && !mSettings && mFocused && mask==MASK_NONE && mButton[Look]->hasFocus())
        {
            const S32 step=code==KEY_LEFT || code==KEY_UP?1:code==KEY_RIGHT || code==KEY_DOWN?-1:0;
            if(step){if(!repeated)pickLook((mLook+step+lookCount)%lookCount);return true;}
        }
        const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
        if(way && mSettings && mask==MASK_NONE && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);return true;}
        if(code!=KEY_ESCAPE || !mSettings)return false;
        settings();return true;
    }
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    // The flap is solid cloth. What lies behind it is out of reach.
    bool overCloth(S32 x,S32 y) const;
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mSampling || mHolding || mSizing)return true;
        if(hit(x,y)!=None)AurexaAudio::reserveSignatureClick();
        if(mSettings && !mPocket.pointInRect(x,y) && hit(x,y)==None){settings();return true;}
        if(!mSettings && mFocused && hit(x,y)==Look){beginSwatch(x,y);return true;}
        if(mFocused && hit(x,y)==Size)
        {
            mButton[Size]->setFocus(true);
            if(mSize.over(x)){mSizing=true;gFocusMgr.setMouseCapture(this);mSize.slide(x);}
            return true;
        }
        if(!mSettings && hit(x,y)==Pull && mFocused)
        {
            mButton[Pull]->setFocus(true);
            mPress=LLCoordGL(x,y);mPressAt=sliderAt();
            mHolding=true;mDragging=false;mUnzipPlayed=false;mGather.snap(mShown);
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        // A click on the being stirs it. The world keeps the click.
        if(!mSettings && hit(x,y)==None)touch(x,y);
        return LLPanel::handleMouseDown(x,y,mask) || (mSettings && mPocket.pointInRect(x,y)) || overCloth(x,y);
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mSampling){moveSwatch(x,y);getWindow()->setCursor(UI_CURSOR_SIZEWE);return true;}
        if(mSizing){mSize.slide(x);return true;}
        if(!mHolding)return LLPanel::handleHover(x,y,mask) || (mSettings && mPocket.pointInRect(x,y));
        drag(x,y);
        // Play as the opening clears the first tools, even if the player
        // holds the pull here for a while before releasing the mouse.
        if(mDragging && mZipped && !mUnzipPlayed &&
           sliderAt()-mPressAt>.16f*(1.f-closedAt()))playUnzip();
        getWindow()->setCursor(UI_CURSOR_SIZEALL);return true;
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    void onMouseCaptureLost() override
    {
        mDragging=mHolding=mSampling=mSizing=mCompare=mScrubbing=false;
        LLPanel::onMouseCaptureLost();
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mSampling){endSwatch(false);return true;}
        const S32 id=hit(x,y);
        if(id==Pull || id==Look){mAside=id==Pull;settings();return true;}
        if(id==Size){mSize.reset(mNow);sound("reset");return true;}
        if(id==Rose){LLFloaterReg::showInstance("aurexa_theme");return true;}
        if(id==Talk){LLFloaterReg::showInstance("chat_voice");return true;}
        if(id==Volume){LLFloaterReg::showInstance("aelo_settings");return true;}
        if(id==Compass){LLFloaterReg::toggleInstance("world_map");return true;}
        return LLPanel::handleRightMouseDown(x,y,mask) || overCloth(x,y);
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        if(mSampling)return true;
        if(clicks && mBox[Look].pointInRect(x,y) && !mSettings){pickLook((mLook+(clicks>0?1:lookCount-1))%lookCount);return true;}
        if(clicks && hit(x,y)==Size){mSize.nudge(-clicks,mNow);return true;}
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    void draw() override;
};

#include "llaeloseamactions.inc"
#include "llaeloseambeing.inc"
#include "llaeloseampaint.inc"
}
