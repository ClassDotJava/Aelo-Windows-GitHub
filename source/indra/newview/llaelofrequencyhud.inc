// SPDX-License-Identifier: LGPL-2.1-only
// The player, platter and mixer all share Orbit's local coordinate space.
namespace Frequency
{
using AeloAppearance::rgb;
using AurexaProfileDraw::rounded;
using AurexaProfileDraw::ellipse;
using AurexaProfileDraw::mix;
using Glyph = AeloIcons::Icon;
namespace Scene = AeloFrequencyScene;
namespace Beat = AeloFrequencyBeat;

const auto ice = rgb(0x61E6FF), violet = rgb(0xAD91FF), amber = rgb(0xFFB666);
const auto ink = rgb(0xF4F8FF), silver = rgb(0xCDD7E9), coal = rgb(0x0C1017);

S32 headerHeight(S32 width, S32 height)
{
    return (width < 660 ? (height<290?32:46) : 0) + (height < 290 ? 68 : height < 475 ? 80 : 106);
}

// What a pad can do. Right-click a pad to step through these.
struct PadTool { const char* id; const char* name; Glyph icon; };
constexpr PadTool padTools[] = {
    {"aelo_weather","Weather",Glyph::Weather},{"aelo_flycam","Flycam",Glyph::Flycam},{"aurexa_pose","Pose",Glyph::Pose},{"aurexa_ao","AO",Glyph::Animation},
    {"map","Map",Glyph::Map},{"gestures","Gestures",Glyph::Gesture},{"aelo_smart_camera","Smart cam",Glyph::SmartCamera},{"aurexa_shop","Shop",Glyph::Shop},
    {"minimap","Mini-map",Glyph::Minimap},{"aelo_pose_stand","Stand",Glyph::Skeleton},{"aelo_dollhouse","Dollhouse",Glyph::Home},{"aurexa_environment","Sky",Glyph::Sky},
    {"aurexa_experience","Color lab",Glyph::ColorLab},{"aelo_accessory_motion","Cloth",Glyph::Necklace},{"aelo_go_to","Go to",Glyph::Pin},{"profile","Profile",Glyph::Profile},
    {"search","Search",Glyph::Search},{"aelo_now_playing","Playing",Glyph::Music}
};
constexpr S32 padChoices=S32(std::size(padTools));

inline F32 ease(F32 t){t=llclamp(t,0.f,1.f);return t*t*(3.f-2.f*t);}

class Hud final : public SignaturePanel
{
    using Launch = std::function<bool(const std::string&, bool)>;
    enum : S32
    {
        Inventory, Outfits, People, Chat, Places, Photo, Settings, Directory,
        Spindle, Brand, Region, PlayTrack, Sync, Wallet, Alerts, AllTools,
        Day, Night, Mix, Cues, Collapse, Talk, Fader, Channel = Fader+4,
        MixTab = Channel+4, PadTab, Source, Card, Pad, Close = Pad+8, CaptureA, CaptureB, Auto, Restore, Defaults, Motion, Sounds, Themes, Count
    };
    static constexpr const char* labels[] = {
        "Inventory", "Outfits", "People", "Chat", "Places", "Photo Studio", "Settings", "All tools",
        "Open selected tool", "Frequency settings · Right-click for Themes", "Places · Right-click for map",
        "Play or stop · You can also click the record · Right-click for volumes", "Sync the deck and window lights to music",
        "Buy L$", "Notifications", "All tools", "Scene A · Golden hour or saved sky", "Scene B · Midnight or saved sky",
        "Blend sky and weather · Right-click to return to your previous environment", "Scene mix and saved skies",
        "Expand or collapse mixer", "Hold to talk · Right-click for voice settings",
        "Voice volume", "Music volume", "World ambience", "Visuals · Camera exposure",
        "Mute incoming voice", "Mute music", "Mute world ambience", "Reset exposure · Right-click for graphics",
        "Mixer", "Pads", "Switch between Velvet Rain and the music here", "Open this tool",
        "Pad 1","Pad 2","Pad 3","Pad 4","Pad 5","Pad 6","Pad 7","Pad 8",
        "Close Frequency settings", "Save current sky and weather to A", "Save current sky and weather to B",
        "Fade slowly between A and B, there and back, until you stop it",
        "End mix and restore previous sky", "Restore both original scenes", "Animate Frequency", "Frequency sound cues", "Themes"
    };
    static_assert(std::size(labels)==Count);
    static constexpr Glyph glyphs[] = {Glyph::Folder,Glyph::Outfit,Glyph::People,Glyph::Chat,Glyph::Pin,Glyph::Photo,Glyph::Sliders,Glyph::Apps};
    static constexpr const char* volumes[] = {"AudioLevelVoice","AudioLevelMusic","AudioLevelAmbient"};
    static constexpr const char* mutes[] = {"MuteVoice","MuteMusic","MuteAmbient"};
    static constexpr U32 spectrum[] = {0x5FE3FF,0x5CB8FF,0x6F95FF,0x8C7BFF,0xB07CFF,0xDE7BF2,0xFF8FB8,0xFFB88A};
    static constexpr const char* notes[] = {"Everything you own","Change your look","Friends and who is here","Messages and groups",
        "Go somewhere new","Take a picture","Set up your viewer","Find any tool"};
    Launch mRun;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/frequency.png"};
    LLAvatarIconCtrl* mLoader = nullptr;
    LLPointer<LLViewerFetchedTexture> mImage;
    LLUUID mAccount, mSession, mPicture;
    std::array<LLRect, Count> mBox{};
    std::array<LLButton*, Count> mButton{};
    std::array<F32, Count> mHeat{};
    std::array<F32, 4> mLevel{};
    std::array<bool, 4> mMuted{};
    LLRect mWheel, mRack, mStrip, mScope, mSheet, mTuner, mPlate, mTill;
    LLCoordGL mPress, mMouse;
    S32 mW=0, mH=0, mChosen=0, mGrab=-1, mHot=-1, mUnread=0;
    bool mOpen=false, mExpanded=true, mDragged=false, mTalking=false, mMotion=false, mSync=true;
    bool mTween=false, mEntering=false, mFocused=false, mNarrow=false;
    F64 mNow=0., mLast=0., mRefresh=0., mUntil=0., mConfirm=0., mTransition=0., mMessageAt=0.;
    // The needle comes down with the music and moves in over one side. It
    // only follows the music; nothing waits for it.
    static constexpr F32 sideLength=180.f;
    F32 mLift=1.f, mGroove=0.f, mTurn=.12f, mBoot=1.f, mOut=1.f, mPage=0.f, mHeading=0.f;
    S32 mCover=0;
    std::vector<LLVector2> mGrid, mEdge, mNormal; // reused from one shape to the next
    std::array<F32, 4> mShown{}, mPeak{};
    std::array<F32, 8> mFlash{};
    std::array<S32, 8> mPads{0,1,2,3,4,5,6,7};
    S32 mStep=0, mAuto=0;
    bool mBank=false, mHere=false, mSpinning=false, mBeatLow=true, mStream=false;
    F64 mNextMix=0.;
    F32 mWay=1.f;
    F32 mFrom=0.f, mTo=0.f, mSpin=0.f, mArm=0.f, mLight=0.f, mTime=0.f, mTheta=0.f, mPanelAge=0.f, mOrbit=0.f;
    std::string mHint, mRegion, mMoney, mClock;
    SignatureRest::Arrival mPlace;
    void sound(const char* cue, S32 index=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloFrequencySounds")) AurexaAudio::playSignature(cue,index);
    }
    void hint(std::string message)
    {
        mHint=std::move(message); mUntil=mNow+2.8;
    }
    void release()
    {
        mGrab=-1;
        if(hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
    }
    void stopTalk()
    {
        if(mTalking) mRun("speak",true);
        mTalking=false;
    }
    void showPanel(bool on)
    {
        release(); stopTalk(); mConfirm=0.; mOpen=on; mPanelAge=0.f;
        sound(on?"open":"close"); layout();
    }
    void choose(S32 index)
    {
        index=(index+8)%8;
        if(mChosen==index) return;
        mChosen=index;
        mButton[Spindle]->setToolTip(std::string("Open ")+labels[index]);
        sound("select",index%6);
    }
    bool applyScene(F32 position,F32 startingWeight=0.f)
    {
        if(Scene::set(position,startingWeight)) return true;
        hint("Sky unavailable. Close any active sky editor or check restrictions.");
        mTween=false;mAuto=0;
        if(mGrab==Mix)release();
        return false;
    }
    void glide(bool night)
    {
        mTween=false;mAuto=0;
        mTo=night?1.f:0.f;
        if(!mMotion){applyScene(mTo);return;}
        mEntering=!Scene::active();
        mFrom=Scene::value();mTransition=mNow;mTween=true;
    }
    void endMix()
    {
        mTween=false;mAuto=0;Scene::reset();hint("Previous environment restored");sound("reset");
    }
    void activate(S32 id);
    bool startMusic();
    void stopMusic();
    void press(S32 pad);
    void nextTool(S32 pad);
    void readPads();
    void autoMix();
    bool running() const {return mHere?mStream:Beat::playing();}
    void live(F32 dt,bool fresh);
    void layout();
    void adjust(S32 id,F32 value);
    void move(S32 x,S32 y);
    S32 hit(S32 x,S32 y) const;
    void refresh();
    void text(const std::string& str,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,bool bold=false,
              LLFontGL::HAlign align=LLFontGL::HCENTER) const;
    void glow(S32 x,S32 y,S32 d,const LLColor4& color);
    void drawDeck();
    void drawBlades();
    void drawFigure();
    void drawNeedle();
    void drawCard();
    void drawPads();
    F32 dome(F32 x) const;
    void drawSky(const LLRect& box);
    void drawHeader();
    void drawMixer();
    void drawScenes();
    void drawCrossfader(const LLRect& r, S32 pad, F32 rise);
    void drawPanel();
    void icon(S32 id,Glyph symbol,S32 size,const LLColor4& color);
    void sheet(S32 across,S32 down,bool loop,const std::function<LLVector2(F32,F32)>& at,const LLColor4& tint,F32 lit,F32 alpha);
    void pane(const LLRect& r);
    void plate(const LLRect& r,F32 lean,const LLColor4& tint,F32 lit);
    void orb(S32 x,S32 y,S32 d,F32 lit,const LLColor4& tone,F32 point=F_PI);
    static LLColor4 hue(F32 k);
    void ring(F32 cx,F32 cy,F32 radius,F32 wide,S32 steps,F32 from,F32 to,const std::function<F32(F32)>& wave,const std::function<LLColor4(F32)>& tone);
public:
    Hud(const LLPanel::Params& p,Launch run,std::function<void()> directory)
        :SignaturePanel(p),mRun(std::move(run)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        LLAvatarIconCtrl::Params avatar;
        avatar.name("Frequency record label");avatar.visible(false);avatar.mouse_opaque(false);
        mLoader=LLUICtrlFactory::create<LLAvatarIconCtrl>(avatar);addChild(mLoader);
        for(S32 i=0;i<Count;++i)
        {
            if(i==AllTools)continue;
            auto* button=headerHitControl(*this,labels[i],[this,i]{activate(i);},false);
            button->setVisible(false);mButton[i]=button;
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mTalking=mRun("speak",false);
        });
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopTalk();});
    }
    void sleep() override
    {
        release();stopTalk();mTween=false;
        Beat::stop();Scene::reset();AeloNativePremium::SignatureFinish::frequencyLevel=0.f;
        mOpen=false;mAuto=0;mLift=1.f;mGroove=0.f;mImage=nullptr;mPicture.setNull();mAccount.setNull();mSession.setNull();
        mLast=mRefresh=mUntil=mMessageAt=mConfirm=0.;mTime=mSpin=mArm=mLight=mTheta=0.f;
        mUnread=0;mHeat.fill(0.f);mPlace.reset();
        for(auto* b:mButton)if(b)b->setVisible(false);
    }
    bool pauseForMode() override
    {
        release();stopTalk();mLast=0.;mTween=false;
        AeloNativePremium::SignatureFinish::frequencyLevel=0.f;
        return true;
    }
    void settings() override {showPanel(true);}
    bool overlayOpen() const override {return mOpen;}
    S32 height() const override {return llmax(mStrip.mTop+6,llmax(mWheel.mTop,mRack.mTop));}
    S32 stackEnd() const override {return llmax(mWheel.mRight,mBox[Card].mRight);}
    LLRect voiceBox() const override {return mBox[Talk];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return mOpen?LLRect():mBox[AllTools];}
    void drawAllTools(const LLRect& box,bool over,bool down) override
    {
        const S32 d=down?14:16;
        orb(box.getCenterX(),box.getCenterY(),box.getHeight(),down?.9f:over?.6f:0.f,ice);
        AeloRPDraw::icon(Glyph::Apps,centered(box.getCenterX(),box.getCenterY(),d,d),over || down?LLColor4::white:ink);
    }
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        glyphAt(Glyph::Apps,box.mLeft+25,box.mTop-23,18,ice);
        text(title,box.mLeft+46,box.mTop-23,box.getWidth()-92,15.f,ink,true,LLFontGL::LEFT);
    }
    static void glyphAt(Glyph symbol,S32 x,S32 y,S32 size,const LLColor4& color)
    {
        AeloRPDraw::icon(symbol,centered(x,y,size,size),color);
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {mGrab=-1;LLPanel::onMouseCaptureLost();}
    void draw() override;
};

#include "llaelofrequencycontrols.inc"
#include "llaelofrequencydeck.inc"
}

