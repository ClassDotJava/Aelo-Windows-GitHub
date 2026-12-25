// SPDX-License-Identifier: LGPL-2.1-only
// FREQUENCY. Eight blades of glass round a record. Every blade is a tool and
// one part of the song. Hold the record and the world winds down; let go, and
// the sky drops into the other scene, for you only. Eight strings of light run
// from the blades to the mixer. What the song does to the world itself is in
// llaelotriopass.cpp and interface/aelofrequency.glsl.
namespace Frequency
{
using namespace AeloTrioKit;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
namespace Scene=AeloFrequencyScene;
namespace Beat=AeloFrequencyBeat;
namespace Art
{
#include "llaelofrequencyart.inc"
}

const auto ink=rgb(0xf4f8ff),silver=rgb(0xcdd7e9),dusk=rgb(0xa9b2d2),ice=rgb(0x61e6ff),violet=rgb(0xad91ff),amber=rgb(0xffb666),rose=rgb(0xff5f86),mint=rgb(0x78ffd6);
const LLColor4 hues[]={rgb(0x61e6ff),rgb(0x78c4ff),rgb(0x8eaaff),rgb(0xad91ff),rgb(0xce8cfa),rgb(0xf092d6),rgb(0xffa0b2),rgb(0xffbe82)};

constexpr F32 WIDE=1598.f,HIGH=838.f,TURNED=32.f*Beat::Beat;
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.5f);}
inline S32 headerHeight(S32 w,S32 h) {return ll_round(100.f*fitOf(w,h).now());}
// Windows open between the record and the mixer while there is room.
inline S32 leftOf(S32 w,S32 h) {const F32 k=fitOf(w,h).now();return w/k>=1230.f?ll_round(440.f*k):12;}
inline S32 rightOf(S32 w,S32 h) {const F32 k=fitOf(w,h).now();return w/k>=1230.f?w-ll_round(474.f*k):w-12;}

// What a pad can do. Right-click a pad to step through these.
struct PadTool {const char* id;const char* name;Glyph icon;};
constexpr PadTool padTools[]={
    {"aelo_weather","Weather",Glyph::Weather},{"aelo_flycam","Flycam",Glyph::Flycam},{"aurexa_pose","Pose",Glyph::Pose},{"aurexa_ao","AO",Glyph::Animation},
    {"map","Map",Glyph::Map},{"gestures","Gestures",Glyph::Gesture},{"aelo_smart_camera","Smart cam",Glyph::SmartCamera},{"aurexa_shop","Shop",Glyph::Shop},
    {"minimap","Mini-map",Glyph::Minimap},{"aelo_pose_stand","Stand",Glyph::Skeleton},{"aelo_dollhouse","Dollhouse",Glyph::Home},{"aurexa_environment","Sky",Glyph::Sky},
    {"aurexa_experience","Color lab",Glyph::ColorLab},{"aelo_accessory_motion","Cloth",Glyph::Necklace},{"aelo_go_to","Go to",Glyph::Pin},{"profile","Profile",Glyph::Profile},
    {"search","Search",Glyph::Search},{"aelo_now_playing","Playing",Glyph::Music}
};
constexpr S32 padChoices=S32(std::size(padTools));

class Hud final : public SignaturePanel
{
    enum : S32
    {
        Blade,Hub=Blade+8,Record,Dome,Brand,Region,PlayTrack,Source,Wallet,Alerts,Talk,
        Tab,Fold=Tab+3,Fader,Channel=Fader+4,Pad=Channel+4,Close=Pad+8,Choice,
        Motion=Choice,Sound,Song,Sync,World,Auto,KeepDay,KeepNight,Restore,Defaults,Size,Look,Count,None=-1
    };
    static constexpr Tool tools[]={Inventory,Outfits,People,Chat,Places,Camera,Settings,ToolCount};
    static constexpr Mark marks[]={Mark::Bag,Mark::Coat,Mark::Folk,Mark::Mail,Mark::Door,Mark::Lens,Mark::Gear,Mark::All};
    static constexpr const char* names[]={"Inventory","Outfits","People","Chat","Places","Photo Studio","Settings","All tools"};
    static constexpr const char* roles[]={"the beat","the velvet","the choir","the voice","the runner","the bells","the hats","the bass"};
    static constexpr const char* rows[]={"Motion","Sounds","The song","Follow the beat","Effects in the world","Sky by itself","Keep this sky for the sun","Keep this sky for the moon",
        "Back to the sky here","The two original skies","Size","Themes"};
    static_assert(std::size(rows)==Count-Choice);
    static constexpr const char* volumes[]={"AudioLevelVoice","AudioLevelMusic","AudioLevelAmbient"};
    static constexpr const char* mutes[]={"MuteVoice","MuteMusic","MuteAmbient"};
    static constexpr const char* faders[]={"Voice","Music","World","Visuals"};
    static constexpr F32 reach=196.f,disc=124.f;

    struct Leaf
    {
        Spring out{0.f,11.f,.5f},heat{0.f,15.f,.8f},size{1.f,17.f,.42f},tilt{0.f,10.f,.35f};
        bool on=true,in=false,open=false;
        F32 gain=0.f,level=0.f;
        F32 pluckX=0.f,pluck=0.f,pluckAt=-99.f;
    };
    struct Channels {Spring at{0.f,14.f,.75f},heat{0.f,14.f,.9f};bool muted=false;};

    Launch mLaunch;
    std::function<void()> mDirectory;
    Pen mPen{{"aurexa/signature/frequency-booth.png"},Art::White,Art::Soft,Art::Disc};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<Spring,Count> mHover{};
    std::array<Leaf,8> mLeaf{};
    std::array<Channels,4> mFader{};
    std::array<F32,8> mFlash{};
    std::array<S32,8> mPads{0,1,2,3,4,5,6,7};
    std::array<F32,4> mSwitch{};
    News mNews;
    LLUUID mOwner,mLogin;
    S32 mW=0,mH=0,mHot=None,mDown=None,mChosen=0,mSolo=None,mTab=0,mAuto=0,mFocus=None,mSlide=None;
    F32 mK=1.f,mX=0.f,mY=0.f,mFar=0.f,mPanelX=0.f,mPanelY=0.f,mPanelW=0.f,mPanelH=0.f,mUnit=1.f;
    F32 mT=0.f,mAge=0.f,mBeat=0.f,mSpin=0.f,mScratch=0.f,mWind=0.f,mShake=0.f,mLight=1.f,mLightTo=1.f,mBright=0.f,mPower=0.f;
    F32 mHeld=0.f,mSoloFor=0.f,mRing=-1.f,mRingPower=0.f,mRibLeft=0.f,mBadge=9.f,mWay=1.f,mWeight=0.f,mSet=-1.f,mSince=0.f,mHeading=0.f,mLift=0.f,mFrom=0.f,mTo=1.f,mFlipFor=0.f;
    LLCoordGL mMouse;
    Spring mRate{0.f,5.f,1.f},mNeedle{0.f,6.f,.7f},mSky{0.f,3.f,1.f},mRibs{0.f,2.2f,1.f},mPanel{0.f,9.f,.72f},mDome{0.f,9.f,.72f},mTop{0.f,7.f,.85f},mMouth{0.f,11.f,.72f},mFold{0.f,10.f,.8f},mRows{0.f,9.f,.8f};
    F64 mNow=0.,mLast=0.,mUntil=0.,mNoteAt=0.,mConfirm=0.,mNextMix=0.;
    std::string mNote;
    bool mMotion=false,mFocused=false,mSettings=false,mTalking=false,mHolding=false,mHere=false,mStream=false,mByHand=false,mSync=true,mCovered=false;
    bool mFlip=false,mArriving=false,mSinging=false,mKeyed=false;
    S32 mBar=-1;
    SignatureSize::Line mSize;

    static bool setting(const char* key) {return gSavedSettings.getBOOL(key);}
    void sound(const char* cue,S32 index=0) const {if(mFocused && setting("AeloFrequencySounds"))AurexaAudio::playSignature(cue,index);}
    void hint(std::string words,F32 seconds=2.8f) {mNote=std::move(words);mNoteAt=mNow;mUntil=mNow+seconds;}
    bool usable() const {return mW>0 && mH>0 && mOwner==gAgentID && mPen.ready();}
    bool roomy() const {return mW/mK>=1230.f;}

    // ---- the plan. Left things keep their place, right things go with the
    // right edge, and everything below hangs on the lower edge.
    Spot wheel() const {return {214.f,612.f+mY};}
    Spot dome() const {return {799.f+mX,800.f+mY};}
    Spot desk() const {return {1136.f+mFar,514.f+mY+mFold.x*232.f};}
    F32 angle(S32 i) const {return std::atan2(Art::SEAT[i][5],Art::SEAT[i][4]);}
    Spot face(S32 i) const {const Spot c=wheel();return {c.x+Art::SEAT[i][4]*reach,c.y+Art::SEAT[i][5]*reach};}
    Spot tip(S32 i) const {const Spot c=wheel();const F32 a=angle(i);return {c.x+.96f*reach*std::cos(a),c.y+.96f*reach*std::sin(a)};}
    Spot gem(S32 i) const {const Spot m=desk();return {m.x+63.f+102.f*i,m.y+250.f-160.f*mFader[i].at.x};}
    Spot pad(S32 i) const {const Spot m=desk();return {m.x+63.f+102.f*(i%4),m.y+100.f+92.f*(i/4)};}
    Spot sun() const {const Spot d=dome();const F32 a=F_PI-(.14f+.72f*unit(mSky.x))*F_PI;return {d.x+128.f*std::cos(a),d.y-10.f-74.f*std::sin(a)};}
    F32 along(S32 i,F32 x) const; // how low string i hangs at x
    S32 stringAt(F32 x,F32 y,F32 most) const;
    void strum(S32 i,F32 x,F32 push) {auto& l=mLeaf[i];l.pluckX=x;l.pluck=mMotion?push:0.f;l.pluckAt=mT;}

    void letGo();
    void endVoice() {if(mTalking)mLaunch("speak",true);mTalking=false;}
    void layout();
    void readPads();
    void nextPad(S32 pad);
    S32 hit(S32 x,S32 y) const;
    void press(S32 id);
    void activate(S32 id,bool keyed=false);
    void choose(S32 i,bool quiet=false);
    void mute(S32 i);
    void change(S32 id,F32 value);
    void slide(S32 x,S32 y);
    void nudge(S32 id,S32 steps);
    void hold();
    void drop(F32 power);
    bool running() const {return mHere?mStream:Beat::playing();}
    bool startMusic();
    void stopMusic();
    void arrive();
    void finish();
    bool toSky(F32 golden);
    static F32 outside() {return LLEnvironment::instanceExists() && !LLEnvironment::instance().getIsSunUp()?0.f:1.f;}
    void light();
    void follow(F32 dt);
    void music(F32 dt);
    void windows(bool first);
    void world() const;

    void window(F32 x,F32 y,F32 w,F32 h,const std::string& title,Mark mark,const LLColor4& tone,F32 level,bool line=true);
    void glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone);
    void badge(S32 count,F32 x,F32 y,F32 r);
    void twist(F32 x0,F32 y0,F32 x1,F32 y1,F32 turns,F32 wide,const LLColor4& tone,F32 phase);
    void drawStrings();
    void drawWheel();
    void drawRecord();
    void drawNeedle();
    void drawDome();
    void drawDesk();
    void drawTop();
    void drawNote();
    void drawSettings();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        static constexpr const char* tips[]={"Open the chosen tool","Hold the record, then let go · Right-click to play or stop","Drag the sun or the moon · Right-click for the sky here",
            "Frequency settings · Right-click for Themes","Places · Right-click for the world map","Play or stop · Right-click for volumes","The deck's own song, or the music here","Buy L$ · Right-click to hide or show your balance",
            "Notifications","Hold to talk · Right-click for voice settings","Mixer","The parts of the song","Tools of your own","Fold the mixer away",
            "Voice volume","Music volume","World sounds","Exposure","Mute voice","Mute music","Mute world sounds","Reset exposure"};
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i<Hub?std::string(names[i])+" · Right-click to take "+roles[i]+" out of the song":i<Pad?std::string(tips[i-Hub]):i<Close?llformat("Pad %d",i-Pad+1):
                i==Close?std::string("Close"):i==Size?std::string(SignatureSize::about):std::string(rows[i-Choice]);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i,true);},false);
            button->setVisible(false);mButton[i]=button;
            mHover[i]=Spring(0.f,17.f,.85f);
        }
    }
    void sleep() override
    {
        letGo();
        Beat::stop();Beat::hand={};Scene::reset();AeloTrio::stop();
        AeloNativePremium::SignatureFinish::frequencyLevel=0.f;
        mNews.forget();
        mSettings=mHolding=mKeyed=mFlip=mArriving=mSinging=mByHand=false;
        mHot=mSolo=mFocus=None;mAuto=0;mLast=mUntil=mConfirm=0.;
        mWind=mShake=mBright=mWeight=mBeat=mScratch=0.f;mRing=mSet=-1.f;mLight=mLightTo=1.f;mBadge=9.f;
        for(auto& s:mHover)s.snap(0.f);
        for(auto& l:mLeaf)l=Leaf();
        mMouth.snap(0.f);mRibs.snap(0.f);
        mOwner.setNull();mLogin.setNull();
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    // Mouselook and the camera show the world as it is. The song goes on.
    bool pauseForMode() override
    {
        letGo();if(mArriving)finish();
        AeloTrio::stop();
        AeloNativePremium::SignatureFinish::frequencyLevel=0.f;
        mLast=0.;mSettings=false;mMouth.snap(0.f);
        return true;
    }
    void settings() override
    {
        letGo();if(mArriving)finish();
        mSettings=!mSettings;mConfirm=0.;
        sound(mSettings?"open":"close");layout();
    }
    bool overlayOpen() const override {return mSettings;}
    S32 height() const override {return ll_round(mK*(roomy()?152.f:430.f));}
    S32 stackEnd() const override {return roomy()?ll_round(440.f*mK):0;}
    LLRect voiceBox() const override {return mBox[Talk];}
    // The viewer's own launcher lies on the blade that opens all tools.
    LLRect allToolsBox() const override {return mSettings || !usable()?LLRect():mBox[Blade+7];}
    void drawAllTools(const LLRect&,bool,bool) override {}
    bool allTools() override
    {
        // The list opens, and the blade it comes from jumps.
        if(!mArranging && usable()){press(Blade+7);mChosen=7;}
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
    // Taken away by something else: nothing is chosen, and the record runs on.
    void onMouseCaptureLost() override {mDown=mSlide=None;mHolding=mKeyed=false;endVoice();LLPanel::onMouseCaptureLost();}
    void draw() override;
};

#include "llaelofrequencycontrols.inc"
#include "llaelofrequencydeck.inc"
}
