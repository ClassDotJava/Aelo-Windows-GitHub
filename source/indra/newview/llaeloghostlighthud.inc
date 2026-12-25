// SPDX-License-Identifier: LGPL-2.1-only
// GHOSTLIGHT. After closing time one lamp stays lit on the stage, for the
// ghosts. Lift it and the lights go out. Pull the rope, and your world turns
// out to be a stage set. Ten of the company are your tools; six more are out
// there and want to be photographed. The dark, the shadows and the boards are
// drawn by llaelotriopass.cpp and interface/aeloghostlight.glsl.
namespace Ghostlight
{
using namespace AeloTrioKit;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
namespace Art
{
#include "llaeloghostlightart.inc"
}

constexpr F32 WIDE=1598.f,HIGH=838.f;
constexpr F32 APRON=1120.f,STEP=APRON*152.f/1680.f,EDGE=HIGH-STEP+7.f; // the front of the stage: how wide, how tall, where its upper edge is
constexpr F32 LAMP=122.f,STAND=64.f,HOMEY=EDGE+.40f*STEP-STAND+18.f+.19f*STAND-LAMP;
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.5f);}
inline S32 headerHeight(S32 w,S32 h) {return ll_round(92.f*fitOf(w,h).now());}
inline S32 leftOf(S32,S32) {return 12;}
// Windows end before the four dials.
inline S32 rightOf(S32 w,S32 h) {const F32 k=fitOf(w,h).now();return w/k>=900.f?w-ll_round(84.f*k):w-12;}
// Over the lamp, where the viewer puts its walking controls.
inline S32 lampTop(S32 w,S32 h) {const F32 k=fitOf(w,h).now();return ll_round((HIGH-HOMEY+8.f)*k*llmin(1.f,(w/k-12.f)/APRON));}

// Your doubles live in the world, also while the HUD is hidden for a picture.
LLHandle<LLView> sSpiritOwner;
// Who wants the finished picture of the world. See RPTopBar::sampleChroma().
LLHandle<LLView> shutter;

class Hud final : public SignaturePanel
{
    enum : S32
    {
        Crew,Lamp=Crew+10,Rope,Dial,Word=Dial+4,Region,Purse,Talk,Volume,Alerts,Say,Piece,Print=Piece+6,
        Close=Print+6,Gear,Tab,Card=Tab+3,Gala=Card+6,Frame_,Shot,Reveal=Shot+4,Compare,Match,Discard,Studio,
        Leave,Double,Fade=Double+3,Solid,Dissolve,Other,
        Format,Take,Grid,Blend,Done,
        Choice,Motion=Choice,Sound,Music,Scenes,Pins,Grain,Session,Again,Size,Look,Count,
        None=-1,Pane=-2
    };
    static constexpr S32 tools[]={Mixer,ToolCount,Themes,Inventory,Outfits,Chat,People,Camera,Places,Sky};
    static constexpr const char* names[]={"Sounds","All tools","Themes","Inventory","Outfits","Chat","People","Camera","Places","Sky"};
    static constexpr const char* rows[]={"Motion","Sounds","Music box","Change the scene when you teleport","Photos on the line","Film grain","Take photos together","Find the six again","Size","Themes"};
    static_assert(std::size(rows)==Count-Choice && std::size(names)==Lamp-Crew);
    static constexpr const char* dials[]={"Spirit Sight","Time Echo","Frame Shot","My Roll"};
    static constexpr const char* performers[]={"The Last Waltz","Odette","The Doorman","Mr. Fiddle","Madame Plume","Biscuit"};
    static constexpr const char* hints[][2]={{"Two shadows,","one dance"},{"On her toes,","always"},{"Still taking","tickets"},{"He never","stopped playing"},{"Follow","the perfume"},{"Low down,","near the floor"}};
    static constexpr F32 TALL[]={1.95f,1.70f,1.85f,1.70f,1.95f,.85f}; // metres
    static constexpr F32 SHELL[]={.0714f,.1505f,.2297f,.3099f,.389f,.611f,.690f,.769f,.8495f,.9286f};
    static constexpr F32 PW=356.f,PH=448.f;
    static constexpr S32 FILMS=4;
    enum Page : S32 {Spirits,Photos,Doubles,Setup};
    enum View : S32 {Plainly,Revealed,Compared,Matched};

    // ---- the company
    enum Mode : S32 {Home,Perch,Haul,Grab,Fly};
    struct Ghost
    {
        S32 i=0,body=0,note=0;
        F32 hx=0.f,h=92.f,ph=0.f;
        Spring x{0.f,8.f,.62f},y{0.f,8.f,.55f},z{1.f,10.f,.6f},sq{0.f,13.f,.26f},lean{0.f,8.f,.35f},tail{0.f,5.f,.22f},lx{0.f,12.f,.8f},ly{0.f,12.f,.8f},mo{0.f,18.f,.7f};
        F32 blink=1.f,lid=1.f,happy=-9.f,wide=-9.f,wave=-9.f,sing=-9.f,up=-9.f,free=-9.f,vx=0.f,vy=0.f,rot=0.f,rx=0.f,dream=0.f,shade=0.f,hat=1.f,wx=0.f,wy=0.f,ww=0.f;
        S32 mode=Home,dress=-1;
        bool on=false,was=false,pulled=false,popped=false,open=false;
    };
    // ---- the six who perform
    struct Spirit
    {
        AeloTrio::Show::Spot at,now;     // where they stand, and where they are while they dance
        F32 x=0.f,y=0.f,h=0.f,away=0.f; // on the plan, now
        F32 see=0.f;
        F64 lost=0.;
        Spring bow{0.f,6.f,.3f},glow{0.f,5.f,.8f},swing{0.f,5.f,.10f};
        bool placed=false,found=false,here=false;
        F32 aspect=1.36f;
        LLPointer<LLViewerTexture> image;
    };
    // ---- pictures. They stay on this computer, and only while you are here.
    struct Film
    {
        LLPointer<LLViewerTexture> image;
        std::string time;
        S32 format=None;
        F32 aspect=1.f,x=0.f,y=0.f,w=1.f,h=1.f; // where on the screen that was, in shares of it
        LLVector3d camera,focus;
        LLUUID region;
    };
    struct Flight {LLPointer<LLViewerTexture> image;S32 spirit=None;std::string name;F32 aspect=1.f,t=0.f,x0=0.f,y0=0.f,x=0.f,y=0.f;};
    struct Exposure {bool on=false;F32 x=0.f,y=0.f,w=0.f,h=0.f;S32 spirit=None,format=None;F64 until=0.;} mExposure;
    struct Bit {F32 x,y,vx,v,p,w;LLColor4 c;};
    struct Area {F32 x=0.f,y=0.f,w=0.f,h=0.f;};
    struct Prop_ {Spring swing{0.f,3.4f,.05f},px{0.f,9.f,.6f},py{0.f,9.f,.6f};F32 fly=-9.f;};
    struct Beam {Spring x{799.f,3.f,1.f},y{700.f,3.f,1.f},a{0.f,6.f,1.f};};

    // Everything on this stage that moves on its own spring.
    enum Part : S32 {Dark,Reach,Shine,Seeing,Many,Lit,Frame,Shut,Top,Rise,Wave,Spread,Foot,SkyCloth,Middle,Wings,Front,Hang,LookX,LookY,Shown,Ring,Bows,Lonely,Hold_,Swing,LampX,LampY,Nearer,Aim,RopeX,RopeY,PARTS};
    std::array<Spring,PARTS> mGo;
    std::array<Spring,4> mShake;
    std::array<Spring,4> mDial;
    std::array<Beam,3> mBeam;
    std::array<Prop_,6> mPiece;
    std::array<Ghost,12> mGhost; // ten tools, the little one, and Wisp
    std::array<Spirit,6> mSpirit;

    // ---- your doubles, standing where you left them
    struct DoubleExposure {std::shared_ptr<AeloAvatarPhoto::Echo> mesh;F32 opacity=.54f,fading=0.f;bool solid=false;};
    struct PlaceLight {LLUUID id,asset;LLVector3d point;bool located=false;};
    std::array<DoubleExposure,3> mDoubles;
    std::vector<PlaceLight> mPlaces;
    std::unique_ptr<AeloAvatarPhoto::Studio> mStudio;
    std::set<LLUUID> mOnline;
    LLUUID mRegion;
    S32 mChosen=0,mLoading=None;
    U32 mJob=0;
    F64 mJobStart=0.,mNextAttempt=0.,mNextPlace=0.,mSocialAt=0.;
    bool mScheduled=false,mFriendsReady=false;
    F32 mBloom=0.f;

    Launch mLaunch;
    std::function<void()> mDirectory;
    Pen mPen{{"aurexa/signature/ghostlight-company.png","aurexa/signature/ghostlight-set.png"},Art::White,Art::Soft,Art::Disc};
    LLLineEditor* mSay=nullptr;
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<Spring,Count> mHover{};
    std::vector<Film> mRoll;
    std::vector<Flight> mFlight;
    std::vector<Bit> mPaper;
    Later mLater;
    News mNews;
    LLUUID mOwner,mLogin;
    S32 mW=0,mH=0,mHot=None,mDown=None,mGrab=None,mSlide=None,mPage=Spirits,mSelected=0,mView=Plainly,mFormat=1,mWheel=0,mBeat=-1,mAimed=None,mTries=0,mQuiet=0;
    F32 mK=1.f,mX=0.f,mY=0.f,mFar=0.f,mPanelX=0.f,mPanelY=0.f,mUnit=1.f,mFrom=0.f,mTo=1.f;
    F32 mT=0.f,mClock=0.f,mAge=0.f,mStirred=0.f,mShotAt=-9.f,mFlash=0.f,mFlashX=0.f,mFlashY=0.f,mPushed=0.f,mDance=0.f,mWaveX=0.f,mWaveY=0.f,mTurn=1.f,mBlend=.45f,mPieceX=0.f,mPieceY=0.f,mRopeBy=0.f,mRopeLast=150.f,mWispX=0.f,mWispY=0.f;
    F32 mPX=-99.f,mPY=-99.f,mVX=0.f,mVY=0.f,mGrabX=0.f,mGrabY=0.f;
    F32 mTime=.35f,mBright=.5f,mMist=0.f;   // the moon, the star and the clouds: over your picture of the world, not over the world
    std::array<F32,6> mSwitch{};
    Spring mPane{0.f,8.f,.72f},mTilt{0.f,5.f,.12f};
    LLCoordGL mMouse;
    F64 mNow=0.,mLast=0.,mUntil=0.,mNoteAt=0.,mSince=0.,mSheetAt=-9.;
    LLRect mSheetBox;
    std::string mNote;
    size_t mTyped=0;
    LLVector3 mAcross{1.f,0.f,0.f},mAhead{0.f,1.f,0.f};
    bool mMotion=false,mFocused=false,mCovered=false,mTalking=false,mArriving=false,mBegun=false,mOpen=false;
    bool mCarry=false,mSight=false,mShow=false,mBusy=false,mFinale=false,mCompose=false,mFraming=false,mLines=false,mHeld=false,mGone=false,mSlept=false,mPulledOnce=false;
    SignatureSize::Line mSize;

    static bool setting(const char* key) {return gSavedSettings.getBOOL(key);}
    void sound(const char* cue,S32 index=0) const {if(mFocused && setting("AeloGhostlightSounds"))AurexaAudio::playSignature(cue,index);}
    void hint(std::string words,F32 seconds=3.4f) {mNote=std::move(words);mNoteAt=mNow;mUntil=mNow+seconds;}
    bool usable() const {return mW>=240 && mH>=200 && mOwner==gAgentID && mPen.ready();}
    static bool glass() {return AeloTrio::active(AeloTrio::GHOSTLIGHT);}
    // A picture could show who is here and where this is.
    static bool restricted()
    {
        return AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showloc") || AurexaRLV::blocked("setcam") || AurexaRLV::blocked("camunlock");
    }
    static bool available() {return gFocusMgr.getAppHasFocus() && !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount();}
    bool canExpose() const
    {
        return isInVisibleChain() && gViewerWindow && !gAgentID.isNull() && mOwner==gAgentID && !mLogin.isNull() && mLogin==gAgent.getSessionID() &&
            gAgent.getRegion() && gAgent.getTeleportState()==LLAgent::TELEPORT_NONE && available() && !restricted() && !AeloPhoto::cameraMode() &&
            !AeloHudPack::active() && AurexaGlass::premiumStyle()=="ghostlight";
    }

    // ---- the plan. The stage hangs on the middle of the lower edge.
    F32 wide() const {return mW/mK;}
    F32 high() const {return mH/mK;}
    F32 stage() const {return llmin(1.f,(wide()-12.f)/APRON);}
    F32 bx(F32 x) const {return .5f*wide()+(x-.5f*WIDE)*stage();}
    F32 by(F32 y) const {return high()+(y-HIGH)*stage()+(1.f-mGo[Rise].x)*210.f;}
    F32 reach() const {return llmax(2300.f,1.25f*std::hypot(wide(),high()));}
    F32 lampSize() const {return stage()*mGo[Hold_].x*(mCarry?mixed(.80f,1.10f,unit(.5f+mGo[Nearer].x)):1.f);}
    Spot lampAt() const {const F32 z=lampSize(),p=mGo[Swing].x,l=LAMP*z*.60f;return {mGo[LampX].x-std::sin(p)*l,mGo[LampY].x+std::cos(p)*l};}
    Spot dialAt(S32 i) const {return {1554.f+mFar,238.f+66.f*i};}
    Spot hookAt(S32 i) const {return {52.f+64.f*i,112.f+15.f*std::sin((i+.5f)/6.f*F_PI)};}
    Spot plate() const {return {10.f,.5f*(wide()-APRON*stage())>=236.f?high()-48.f:by(EDGE)-158.f*stage()};}
    bool wordy() const {return wide()>=560.f;}
    bool timely() const {return wide()>=910.f;}
    bool lined() const {return setting("AeloGhostlightPins") && .5f*wide()-(timely()?165.f:0.f)>=420.f;}
    F32 pieceTall(S32 i) const {static constexpr F32 tall[]={140.f,88.f,78.f,84.f,84.f,70.f};return tall[i];}
    F32 pieceWide(S32 i) const;
    Spot pieceAt(S32 i) const;
    Area framing(F32 aspect) const;
    static F32 aspectOf(S32 format) {static constexpr F32 all[]={2.39f,16.f/9.f,1.f,.8f,0.f};return all[llclamp(format,0,4)];}
    static const char* formatName(S32 format) {static constexpr const char* all[]={"Cinema","Wide","Square","Portrait","Full"};return all[llclamp(format,0,4)];}
    S32 found() const {S32 n=0;for(const auto& s:mSpirit)n+=s.found;return n;}

    void letGo();
    void endVoice() {if(mTalking)mLaunch("speak",true);mTalking=false;}
    void layout();
    void layoutPane();
    S32 hit(S32 x,S32 y) const;
    void press(S32 id);
    void activate(S32 id,bool keyed=false);
    void drag(F32 x,F32 y);

    // ---- the stage
    void arrive();
    void begin();
    void finish();
    void lift();
    void putBack(bool quiet=false);
    void sight(bool on,bool quiet=false);
    void photo(F32 x,F32 y);
    S32 aimedAt(F32 x,F32 y) const;
    bool lampOn(F32 x,F32 y,F32 more=0.f) const;
    void spreadOut(bool on,F32 x,F32 y,F32 speed=2.7f);
    void startShow(bool quiet=false);
    void endShow(bool quick=false);
    void strike();
    void raise(F32 from);
    void haul(F32 from,F32 lasts);
    void travel();
    void arrived();
    void opening();
    void confetti(S32 count,F32 x=-1.f,F32 y=0.f);
    void frameShot(bool stay);
    void endFrame();
    void dial(S32 i);
    void letRope();
    void piece(S32 i);
    void sing(Ghost& g,F32 lasts=.45f);
    void tug(F32 from,F32 to) {for(S32 i=0;i<10;++i)mGhost[i].sq.hit(any(from,to));}
    void smile(F32 seconds) {for(S32 i=0;i<10;++i)mGhost[i].happy=mT+seconds;}

    // ---- every frame
    void follow(F32 dt);
    void lampTick(F32 dt);
    void ropeTick(F32 dt);
    void place(F32 dt);
    void crew(F32 dt);
    void moveGhost(Ghost& g,F32 dt,bool idle);
    bool windowOf(S32 tool,Area& box) const;
    void windows(bool first);
    void hum();
    void world();

    // ---- your doubles, and what Spirit Sight shows
    void cancelExposure();
    void clearSpirits();
    void developEcho();
    void leaveEcho();
    void echoTick(F32 dt);
    void readFavorites();
    void drawSight();
    void drawFading();
    void hauntWindows();

    // ---- the frame that hangs from two ropes
    void show(bool on,S32 page);
    LLRect on(F32 x,F32 y,F32 w,F32 h) const {return LLRect(ll_round(mPanelX+x*mUnit),mH-ll_round(mPanelY+y*mUnit),ll_round(mPanelX+(x+w)*mUnit),mH-ll_round(mPanelY+(y+h)*mUnit));}
    void addFilm(LLPointer<LLViewerTexture> image,const Exposure& e,F32 aspect);
    void look(S32 view);
    Area spread(const Film& f) const;
    void endLook();
    void blendAt(S32 x);
    void fadeAt(S32 x);
    const Film* selected() const {return mSelected>=0 && mSelected<S32(mRoll.size())?&mRoll[mSelected]:nullptr;}

    // ---- painting
    void serif(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align=LLFontGL::HCENTER,F32 room=0.f) {mPen.text(words,x,y,px,c,align,true,room,SignaturePiece::Face::Serif);}
    static F32 serifs(const std::string& words,F32 px) {return SignaturePiece::measure(words,px,SignaturePiece::Face::Serif);}
    void label(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align=LLFontGL::HCENTER);
    void texture(const LLPointer<LLViewerTexture>& image,F32 u,F32 v,F32 du,F32 dv,F32 x,F32 y,F32 w,F32 h,F32 a);
    void film(const LLPointer<LLViewerTexture>& image,F32 aspect,F32 x,F32 y,F32 w,F32 h,F32 a=1.f,bool whole=false);
    void card(F32 x,F32 y,F32 w,F32 h,const std::string& name,bool dim,F32 developed,const std::function<void(F32,F32,F32,F32)>& picture);
    void cell(S32 spirit,F32 x,F32 y,F32 w,F32 h,F32 a);
    void hexagon(F32 x,F32 y,F32 w,F32 h,F32 cut,const LLColor4& top,const LLColor4& low,const LLColor4& rim,F32 thick);
    void rope(F32 x,F32 y,F32 to,F32 thick,F32 a=1.f);
    void ghost(const Ghost& g);
    void paint(const Ghost& g);
    void drawApron();
    void drawLantern();
    void drawPieces();
    void drawBeams();
    void drape(F32 closed,F32 lift);
    void valance(F32 y);
    void curtain();
    void drawFrame();
    void drawBar();
    void drawLook();
    void drawWindows();
    void drawFlies();
    void drawTop();
    void drawRope();
    void drawDials();
    void drawLine();
    void drawFlight();
    void drawFinder();
    void drawLines();
    void drawPane();
    void drawPage();
    void drawSettings();
    void drawNote();
    void frame(F32 x,F32 y,F32 w,F32 h);
    void button(S32 id,F32 x,F32 y,F32 w,F32 h,const std::string& words,bool main=false,bool lit=false);
    void slider(S32 id,F32 x,F32 y,F32 w,F32 value);
    void glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone);
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        static constexpr const char* tops[]={"My Roll, your echoes and settings · Right-click for Themes","Places · Right-click for the world map","Buy L$ · Right-click to hide or show your balance",
            "Hold to talk · Right-click for voice settings","Volume mixer","Notifications","Say something nearby"};
        static constexpr const char* pieces[]={"The moon · Pull it down for night","A cloud · Pull it in for mist","A cloud · Pull it in for mist","The star · Lift it for more light","The comet · Let it fly","The bird"};
        static constexpr const char* turns[]={"Spirit Sight · Your echoes, your shots and your favorite places","Time Echo · Everywhere you stood a moment ago","Frame Shot · Scroll for another format · Right-click to stay and compose","My Roll"};
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i<Lamp?std::string(names[i-Crew])+(tools[i-Crew]==ToolCount?" · Right-click to choose what this HUD holds":tools[i-Crew]==Camera?" · Right-click for My Roll":tools[i-Crew]==Places?" · Right-click for the world map":" · Pick them up and throw them"):
                i==Lamp?std::string("The ghostlight · Lift it, and look for the six"):i==Rope?std::string("Pull the rope, and see what your world is made of"):
                i<Word?std::string(turns[i-Dial]):i<Piece?std::string(tops[i-Word]):i<Print?std::string(pieces[i-Piece]):i<Close?std::string(performers[i-Print]):
                i==Close?std::string("Close"):i==Gear?std::string("Ghostlight settings"):i<Card?std::string(i==Tab?"Ghosts on film":i==Tab+1?"Your photos":"Your echoes"):
                i<Gala?std::string(performers[i-Card])+" · Once found, they come when you call":i==Gala?std::string("Opening Night"):i==Frame_?std::string("Frame Shot"):i<Reveal?llformat("Photo %d",i-Shot+1):
                i==Reveal?std::string("See it by lamplight"):i==Compare?std::string("Then and now"):i==Match?std::string("Take the same picture again"):i==Discard?std::string("Delete this photo"):i==Studio?std::string("Photo Studio"):
                i==Leave?std::string("Leave an echo of yourself"):i<Fade?llformat("Echo %d",i-Double+1):i==Fade?std::string("How much of it there is"):i==Solid?std::string("Solid or a spirit"):i==Dissolve?std::string("Dissolve this echo"):i==Other?std::string("Spirit Sight"):
                i==Format?std::string("Format"):i==Take?std::string("Take the picture"):i==Grid?std::string("Lines for composing"):i==Blend?std::string("How much of the old picture you see"):i==Done?std::string("Open the curtain"):
                i==Size?std::string(SignatureSize::about):std::string(rows[i-Choice]);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i,true);},false);
            button->setVisible(false);mButton[i]=button;
            mHover[i]=Spring(0.f,14.f,.85f);
        }
        LLLineEditor::Params say;
        say.name("Ghostlight nearby chat");say.max_length.bytes(1023);say.commit_on_focus_lost(false);
        say.font(LLFontGL::getFontSansSerif());say.draw_focus_border(false);say.border.border_thickness(0);
        say.text_color(LLUIColor(LLColor4::white));say.cursor_color(LLUIColor(LLColor4::white));say.text_tentative_color(LLUIColor(rgb(0xf3e8cf)));
        say.background_image(LLUI::getUIImage("AurexaTransparent"));
        say.background_image_focused(LLUI::getUIImage("AurexaTransparent"));
        say.background_image_disabled(LLUI::getUIImage("AurexaTransparent"));
        mSay=LLUICtrlFactory::create<LLLineEditor>(say);
        mSay->setLabel(LLStringExplicit("Say something…"));
        mSay->setCommitCallback([this](LLUICtrl*,const LLSD&)
        {
            const auto words=mSay->getText();
            if(!words.empty())
            {
                AeloNearbyRibbon::say(words);
                // Whoever stands next to you repeats it, without a sound.
                auto& g=mGhost[S32(any(0.f,9.99f))];
                g.happy=mT+1.2f;g.mo.to=1.f;g.sing=mT+llmin(1.6f,.05f*words.size());
                sound("touch",3);
            }
            mSay->clear();
        });
        mSay->setVisible(false);addChild(mSay);
        reset();
    }
    void reset();
    void sleep() override;
    bool pauseForMode() override;
    void settings() override {show(!(mOpen && mPage==Setup),Setup);}
    bool overlayOpen() const override {return mOpen || mFraming;}
    S32 height() const override {return ll_round(150.f*mK*stage());}
    S32 stackEnd() const override {return 0;}
    LLRect voiceBox() const override {return mBox[Talk];}
    // The viewer's own launcher is the ghost with the usher's cap.
    LLRect allToolsBox() const override {return usable() && !mFraming?mBox[Crew+1]:LLRect();}
    void drawAllTools(const LLRect&,bool,bool) override {}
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
    // Called with the finished picture of the world, before the interface.
    void expose();
    void renderDoubles();
    void guardHiddenSession();
    // The spirits see the world without colours, also where the pass over it is not to be had.
    F32 sightStrength() const
    {
        return mBloom>0.f && !glass() && mLogin==gAgent.getSessionID() && !restricted() && gAgent.getRegion() && mRegion==gAgent.getRegion()->getRegionID()?mBloom*.61f:0.f;
    }
};

#include "llaeloghostcontrols.inc"
#include "llaeloghostcrew.inc"
#include "llaeloghostroll.inc"
#include "llaeloghostspirits.inc"
#include "llaeloghosthaunt.inc"
}
