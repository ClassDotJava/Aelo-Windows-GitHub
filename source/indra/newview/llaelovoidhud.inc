// SPDX-License-Identifier: LGPL-2.1-only
// VOID. The viewer's picture is a pane of glass and space is behind it. The
// tools hang in that space and are drawn there, with the hands that hold them
// and the black hole, by llaelovoid.cpp. This is what lies on the glass itself:
// names, numbers, the crack at the side that says how broken your view is, two
// small windows of its own, and what the pointer does.
namespace Void
{
namespace Art
{
using AeloVoid::THINGS;
#include "llaelovoidart.inc"
}
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
using AeloVoid::Point;
using AeloVoid::ramp;
using AeloVoid::landing;
using SignaturePiece::Face;
using SignaturePiece::mixed;
using SignaturePiece::measure;
using SignaturePiece::fitted;
using SignaturePiece::stain;
namespace Finish=AeloNativePremium::SignatureFinish;
namespace Hollow=Finish::Hollow;
namespace Lent=AeloVoidShare;

const auto pale=rgb(0xe9e0ff),haze=rgb(0xe4d8ff),violet=rgb(0x9a63ff),glowing=rgb(0x8a4dff),night=rgb(0x0a021a),warm=rgb(0xffc4d8),alarm=rgb(0xff5b86);

inline F32 unit(F32 t){return llclamp(t,0.f,1.f);}
inline SignatureSize::Fit fitOf(S32 w,S32 h){return SignatureSize::fit(w,h,.5f);}
inline S32 headerHeight(S32 w,S32 h){return ll_round(74.f*fitOf(w,h).now());}

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Inventory,Outfits,Chat,People,Camera,Places,Sky,Tools,Alerts,Talk,Volume,Find,Cog,Balance,Place,Hole,Star,Word,
        Kept,More=Kept+6,List=More+AeloVoid::MORE,Close,Choice,Size=Choice+2,Count=Choice+5,None=-1
    };
    static constexpr const char* names[]={"Inventory","Outfits","Chat","People","Camera","Places","Sky","All tools",
        "Alerts","Hold to talk · Right-click for voice settings","Mute or unmute sound · Right-click for every volume","Search",
        "Void settings · Right-click for Themes","Show or hide your balance","Places · Right-click for the world map",
        "Swallow the world, for you only","How broken your view is · Drag, scroll or use the arrow keys · Right-click for the usual",
        "Break in again · Right-click for Themes"};
    static constexpr const char* labels[]={"Inventory","Outfits","Chat","People","Camera","Places","Sky","All tools"};
    static constexpr const char* more[]={"World map","Profile","Themes","Sounds","Search","Graphics","Build","Settings"};
    static_assert(std::size(names)==Kept);

    // A window that fell in and drifts over the hole as a piece of glass.
    struct Piece
    {
        LLHandle<LLFloater> window;
        std::string name;
        S32 thing=AeloVoid::ALL;
        F32 x=0.f,y=0.f,seed=0.f;
        AeloMotion::Spring size;
    };

    Launch mLaunch;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/void.png"};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHover{};
    std::array<bool,AeloVoid::TOOLS> mThrown{};
    std::vector<LLHandle<LLFloater>> mTaken; // what the hole ate together with the world
    std::vector<Piece> mPieces;
    LLHandle<LLFloater> mDragged;
    LLUUID mOwner,mLogin;
    std::string mPlace,mClock,mBalance,mNote,mMore;
    S32 mW=0,mH=0,mHot=None,mUnread=0,mNews=0,mGo=None;
    U32 mTold=0;
    F32 mK=1.f,mAge=0.f,mSheet=0.f,mUnit=1.f,mWaited=0.f,mBadge=9.f,mGripAt=0.f;
    AeloMotion::Spring mLetters;
    F64 mNow=0.,mLast=0.,mReadAt=0.,mUntil=0.,mSince=0.,mGoAt=0.,mQuiet=0.;
    bool mMotion=false,mFocused=false,mTalking=false,mSettings=false,mFan=false,mPrivate=true;
    bool mGripped=false,mSizing=false,mApplied=false,mStills=false,mOver=false;
    SignatureSize::Line mSize;
    LLRect mPanel;

    static AeloVoid::Scene& scene(){return AeloVoid::scene();}
    void sound(const char* cue,S32 index=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloVoidSounds"))AurexaAudio::playSignature(cue,index);
    }
    void hint(const std::string& first,const std::string& then=std::string(),F32 seconds=2.4f)
    {
        mNote=first;mMore=then;mSince=mNow;mUntil=mNow+seconds;
    }
    void endVoice(){if(mTalking)mLaunch("speak",true);mTalking=false;}
    bool canRead() const
    {
        return mFocused && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("recvim") && pictureNotices() &&
            !RPTopBar::suppressNotificationPopups();
    }
    // Space is on the screen, or the paintings stand in for it.
    bool usable() const
    {
        const auto& s=scene();
        return s.ready() && s.playing && s.W==mW && s.H==mH && (mStills || AeloVoid::ready()==AeloVoid::Ready::Yes);
    }
    // How much of the interface is there: none of it in a view that has healed.
    F32 shown() const {const auto& s=scene();return ramp(s.level,.10f,.22f)*(s.calm?1.f:ramp(s.intro,.62f,.9f));}
    bool panel() const {return mFan || mSettings;}
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=0;--i)
            if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
        return None;
    }
    // The size of letters: never too small to read, however small the theme is.
    F32 px(F32 v) const {return llmax(v*scene().k,llmin(v,.78f*v+1.2f));}
    // Everything is planned from the top left; the interface counts from below.
    void write(const std::string& words,Point at,F32 size,const LLColor4& tone,Face face=Face::Plain,LLFontGL::HAlign align=LLFontGL::HCENTER,F32 room=900.f) const
    {
        SignaturePiece::write(words,at.x,mH-at.y,room,size,tone,face,align);
    }
    // How near the crack at the side a place is.
    F32 fromDial(F32 x,F32 y) const
    {
        const auto& s=scene();
        F32 best=1.e9f;
        for(S32 i=0;i+1<AeloVoid::Scene::NOTCHES;++i)
        {
            const Point a=s.notch(i),b=s.notch(i+1);
            const Point c=AeloVoid::closest({a.x,a.y,b.x,b.y},{x,mH-y});
            best=llmin(best,AeloVoid::length(c.x-x,c.y-(mH-y)));
        }
        return best;
    }
    bool overHole(S32 x,S32 y,F32 share) const
    {
        const auto& s=scene();
        return AeloVoid::length(x-s.holeX.x,mH-y-s.holeY.x)<s.holeW.x*share;
    }

    void letGo();
    void refresh();
    void layout();
    void open(S32 tool);
    void openMore(S32 which);
    void toggleFan(bool on);
    void activate(S32 id);
    void setLevel(F32 to,bool keep);
    void grip(S32 y);
    void feed();
    void take();
    void reopen();
    void sink(LLFloater& window);
    void rise(S32 piece);
    void news();
    void pieces(F32 dt);
    static bool eats(LLFloater& window);
    static const char* registry(S32 tool);
    static S32 thingFor(const std::string& name);

    void label(const std::string& words,Point at,F32 size,F32 lit,F32 alpha) const;
    void badge(S32 count,Point at,F32 alpha) const;
    void tip(const std::string& words,Point at,F32 alpha) const;
    void cut(const std::string& words,Point at,F32 size,F32 alpha) const;
    void drawWord(F32 alpha) const;
    void drawTop(F32 alpha);
    void drawDock(F32 alpha);
    void drawStills(F32 alpha);
    void drawPieces();
    void drawDial() const;
    void drawNote() const;
    void drawCross(const LLRect& box,F32 heat,F32 alpha) const;
    void drawFan();
    void drawSettings();
    LLRect grown(F32 seconds) const;
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            if(i==Tools)continue;
            const std::string name=i<Kept?std::string(names[i]):i<More?llformat("Window in the void %d",i-Kept+1):i<List?std::string(more[i-More]):
                i==List?std::string("Open the full list of tools"):i==Close?std::string("Close"):
                i==Size?std::string(SignatureSize::about):llformat("Void setting %d",i-Choice+1);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i);},false);
            // Their names already stand beside them.
            if(i<Tools || (i>=More && i<=List))button->setToolTip(std::string());
            button->setVisible(false);mButton[i]=button;
        }
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mTalking=mLaunch("speak",false);
        });
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){endVoice();});
    }
    void sleep() override
    {
        letGo();endVoice();
        AeloVoid::stop();reopen();
        for(S32 i=S32(mPieces.size())-1;i>=0;--i)rise(i);
        mPieces.clear();mTaken.clear();mDragged=LLHandle<LLFloater>();
        mSettings=mFan=mApplied=mStills=mOver=false;
        mHot=mGo=None;mUntil=mLast=mReadAt=mQuiet=0.;mUnread=mNews=0;
        mSheet=mWaited=mAge=0.f;mBadge=9.f;
        mThrown.fill(false);mHover.fill(0.f);mLetters.snap(1.f);
        mOwner.setNull();mLogin.setNull();
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    // Mouselook and the camera show the world as it is. What was broken before
    // is broken after, without breaking in a second time.
    bool pauseForMode() override
    {
        letGo();endVoice();
        auto& s=scene();
        const bool playing=s.playing;
        AeloVoid::stop();s.playing=playing;
        reopen();
        mLast=mReadAt=0.;mSettings=mFan=false;mGo=None;mThrown.fill(false);
        return true;
    }
    void settings() override
    {
        letGo();mFan=false;mSettings=!mSettings;mSheet=0.f;
        sound(mSettings?"lift":"mend");layout();
    }
    bool overlayOpen() const override {return panel();}
    S32 height() const override {return ll_round(150.f*mK*(usable()?shown():1.f))+1;}
    LLRect voiceBox() const override {return mBox[Talk];}
    LLRect allToolsBox() const override {return mSettings?LLRect():mBox[Tools];}
    void drawAllTools(const LLRect&,bool over,bool) override {mOver=over;}
    // The button opens the small window with eight more tools first. The full
    // list is one click further.
    bool allTools() override
    {
        if(mArranging || !usable())return false;
        if(mFan){toggleFan(false);return true;}
        if(mStills || mThrown[Tools]){toggleFan(true);return true;}
        const LLRect to=mPanel;
        mThrown[Tools]=true;
        auto& s=scene();
        s.launch(Tools,to.isEmpty()?Point{.5f*mW,.52f*mH}:Point{F32(to.getCenterX()),F32(mH-to.getCenterY())});
        sound("select",Tools);
        return true;
    }
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override
    {
        if(code==KEY_ESCAPE && (mGripped || mSizing)){letGo();return true;}
        const S32 way=code==KEY_LEFT || code==KEY_DOWN?-1:code==KEY_RIGHT || code==KEY_UP?1:0;
        if(way && mask==MASK_NONE && mSettings && mButton[Size]->hasFocus()){mSize.nudge(way,mNow);return true;}
        if(way && mask==MASK_NONE && !panel() && mFocused && mButton[Star]->hasFocus()){setLevel(scene().want+.05f*way,true);return true;}
        if(code!=KEY_ESCAPE || !panel())return false;
        if(mFan)toggleFan(false);else settings();
        return true;
    }
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        if(mGripped || mSizing)return true;
        const S32 id=hit(x,y);
        if(id!=None)AurexaAudio::reserveSignatureClick();
        if(panel() && id==None && !mPanel.pointInRect(x,y))
        {
            if(mFan)toggleFan(false);else settings();
            return true;
        }
        if(mFocused && id==Size)
        {
            mButton[Size]->setFocus(true);
            if(mSize.over(x)){mSizing=true;gFocusMgr.setMouseCapture(this);mSize.slide(x);}
            return true;
        }
        const auto& s=scene();
        if(mFocused && !panel() && usable() && !mStills && s.intro>=1.f && !(s.eat>0.f && s.eat<1.f) &&
           (id==Star || (id==None && fromDial(F32(x),F32(y))<13.f*llmax(.7f,s.k))))
        {
            mButton[Star]->setFocus(true);
            mGripped=true;mGripAt=s.level;
            gFocusMgr.setMouseCapture(this);
            if(id!=Star)grip(y);
            sound("lift");
            return true;
        }
        return LLPanel::handleMouseDown(x,y,mask) || (panel() && mPanel.pointInRect(x,y));
    }
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mSizing){mSize.slide(x);return true;}
        if(mGripped){grip(y);getWindow()->setCursor(UI_CURSOR_SIZENS);return true;}
        return LLPanel::handleHover(x,y,mask) || (panel() && mPanel.pointInRect(x,y));
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    void onMouseCaptureLost() override
    {
        if(mGripped)scene().want=scene().level;
        mGripped=mSizing=false;
        LLPanel::onMouseCaptureLost();
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override
    {
        const S32 id=hit(x,y);
        if(id==Size){mSize.reset(mNow);sound("tick");return true;}
        if(id==Star){setLevel(AeloVoid::Scene::USUAL,true);sound("mend");return true;}
        if(id==Word || id==Cog){LLFloaterReg::showInstance("aurexa_theme");return true;}
        if(id==Hole){settings();return true;}
        if(id==Talk){LLFloaterReg::showInstance("chat_voice");return true;}
        if(id==Volume){LLFloaterReg::showInstance("aelo_volume_mixer");return true;}
        if(id==Place){LLFloaterReg::toggleInstance("world_map");return true;}
        return LLPanel::handleRightMouseDown(x,y,mask) || (panel() && mPanel.pointInRect(x,y));
    }
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        const S32 id=hit(x,y);
        if(clicks && id==Size){mSize.nudge(-clicks,mNow);return true;}
        if(clicks && id==Star){setLevel(scene().want-.05f*clicks,true);return true;}
        return LLPanel::handleScrollWheel(x,y,clicks);
    }
    void draw() override;
};

#include "llaelovoidactions.inc"
#include "llaelovoidpaint.inc"
}
