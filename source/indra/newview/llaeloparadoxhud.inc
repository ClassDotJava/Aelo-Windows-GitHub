// SPDX-License-Identifier: LGPL-2.1-only
// PARADOX. Time has torn, from the top left down the side and along the bottom,
// and the tear ends in a clock that never does. All of that, and the cuts you
// make with its hand, is drawn by llaeloparadox.cpp. This is what can be read
// and touched: the plaque, names, one small window of its own, and the hand
// itself, which lies over every other window while it is yours.
namespace Paradox
{
namespace Art
{
using AeloParadox::THINGS;
#include "llaeloparadoxart.inc"
}
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
using AeloParadox::Point;
using AeloParadox::Hit;
using AeloParadox::On;
using AeloParadox::Act;
using AeloParadox::ramp;
using SignaturePiece::Face;
using SignaturePiece::mixed;
using SignaturePiece::measure;
using SignaturePiece::fitted;
namespace Finish=AeloNativePremium::SignatureFinish;
namespace Rupture=Finish::Rupture;
namespace Lent=AeloParadoxShare;
namespace Kept=AeloParadox::Places;

const auto ink=rgb(0x1f1747),soft=rgb(0x5b4f8c),rose=rgb(0xa01f6c),violet=rgb(0x5b43cf),plum=rgb(0xa2358f),alarm=rgb(0xd3127c);

inline F32 unit(F32 t){return llclamp(t,0.f,1.f);}
inline SignatureSize::Fit fitOf(S32 w,S32 h){return SignatureSize::fit(w,h,.5f);}
inline S32 headerHeight(S32 w,S32 h){return ll_round(80.f*fitOf(w,h).now());}
// Windows open between the small tools and the clock while there is room.
inline S32 leftOf(S32 w,S32 h){return w<700?12:ll_round(66.f*fitOf(w,h).now())+8;}
inline S32 rightOf(S32 w,S32 h){const S32 to=w-ll_round(412.f*fitOf(w,h).now());return to-leftOf(w,h)>=560?to:w-12;}

class Hud;
// The hand of the clock lies over all windows while you hold it. A click still
// reaches what is under it; a stroke is a cut, whatever it goes through.
class Grasp final : public LLView
{
    Hud* mHud;
    bool mAside=false,mPass=false;
    void toHud(S32& x,S32& y) const;
public:
    Grasp(const LLView::Params& p,Hud* hud):LLView(p),mHud(hud){}
    void letGo(){mHud=nullptr;}
    // Something else of the interface is there.
    bool under(S32 x,S32 y,MASK mask);
    void pass(S32 x,S32 y,MASK mask);
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override {return handleMouseDown(x,y,mask);}
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override;
    void draw() override;
};

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Inventory,Outfits,Chat,People,Camera,Places,Sky,Moments,Map,Profile,Themes,Mixer,Search,Graphics,Build,Settings,
        Alerts,Talk,Volume,Find,Cog,Clock,Gem,Balance=Gem+AeloParadox::SLOTS,Place,Close,Choice,
        Motion=Choice,Sound,Torn,Slips,Hue,Keep,Size,List,Look,Notices,Count,None=-1
    };
    static_assert(Alerts==AeloParadox::TOOLS && Clock-Alerts==AeloParadox::SMALL);
    static constexpr const char* labels[]={"Inventory","Outfits","Chat","People","Camera","Places","Sky","Moments",
        "World map","Profile","Themes","Sounds","Search","Graphics","Build","Settings"};
    static constexpr const char* tips[]={"Notifications","Hold to talk","Mute or unmute sound","Search","Paradox settings"};
    static constexpr const char* rows[]={"Motion","Sounds","How torn","Small tears","Colour shift","Remember places","Size","All tools","Themes","Notifications"};
    static_assert(std::size(rows)==Count-Choice);
    // The same place in another age, for as long as there is nothing to go back to.
    static constexpr const char* ages[]={"Here, long after","Here, a hundred years ago","Here, still to come","Here, centuries ago","Here, before it was built"};
    static_assert(std::size(ages)==AeloParadox::SLOTS);

    Launch mLaunch;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/paradox.png"},mSpace{"aurexa/signature/paradox-space.png"};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHover{};
    std::array<bool,AeloParadox::TOOLS> mShown{};
    std::array<F32,3> mSwitch{};
    LLHandle<LLView> mGrasp;
    LLUUID mOwner,mLogin;
    std::string mPlace,mClock,mCrowd,mBalance,mNote,mMore;
    S32 mW=0,mH=0,mHot=None,mUnread=0,mNews=0,mSlide=None,mFocus=None;
    U32 mTold=0;
    F32 mK=1.f,mAge=0.f,mSheet=0.f,mUnit=1.f,mWaited=0.f,mUndrawn=0.f,mAsked=0.f,mBadge=9.f,mPurse=108.f,mWide=372.f,mFrom=0.f,mTo=1.f;
    AeloMotion::Spring mMouth;
    F64 mNow=0.,mLast=0.,mReadAt=0.,mUntil=0.,mSince=0.,mSnipAt=0.;
    bool mMotion=false,mFocused=false,mTalking=false,mSettings=false,mPrivate=true;
    bool mPressing=false,mStills=false,mOver=false,mHidden=false,mCovered=false;
    SignatureSize::Line mSize;
    LLRect mPanel;

    static AeloParadox::Scene& scene(){return AeloParadox::scene();}
    void sound(const char* cue,S32 index=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloParadoxSounds"))AurexaAudio::playSignature(cue,index);
    }
    void hint(const std::string& first,const std::string& then=std::string(),F32 seconds=2.6f)
    {
        mNote=first;mMore=then;mSince=mNow;mUntil=mNow+seconds;
    }
    void endVoice(){if(mTalking)mLaunch("speak",true);mTalking=false;}
    bool canRead() const
    {
        return mFocused && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("recvim") && pictureNotices() &&
            !RPTopBar::suppressNotificationPopups();
    }
    // The tear is on the screen, or the paintings stand in for it.
    bool usable() const
    {
        const auto& s=scene();
        return s.ready() && s.playing && s.W==mW && s.H==mH && (mStills || AeloParadox::ready()==AeloParadox::Ready::Yes);
    }
    F32 shown() const {const auto& s=scene();return mStills?1.f:ramp(s.bar())*(s.flight.on && s.flight.leaving?0.f:1.f);}
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=Balance;--i)
            if(mButton[i] && mButton[i]->getVisible() && mBox[i].pointInRect(x,y))return i;
        return None;
    }
    // The size of letters: never too small to read, however small the theme is.
    F32 px(F32 v) const {return llmax(v*scene().k,llmin(v,.78f*v+1.2f));}
    // Two rulers: the clock's own, and that of the picture. Both from the top left.
    Point clk(F32 x,F32 y) const {const F32 k=scene().k;return {x*k,y*k};}
    Point scr(F32 x,F32 y) const {const F32 k=scene().fit;return {x*k,y*k};}
    // Dark letters on something clear: no shadow under them.
    void write(const std::string& words,Point at,F32 size,const LLColor4& tone,Face face=Face::Plain,LLFontGL::HAlign align=LLFontGL::HCENTER,F32 room=900.f) const;
    std::string nameOf(S32 slot) const {const auto* m=Kept::slot(slot);return m?m->region:std::string(ages[slot]);}
    std::string whenOf(S32 slot) const {return Kept::slot(slot)?Kept::when(slot):std::string();}

    void letGo();
    void refresh();
    void layout();
    void open(S32 tool);
    void activate(S32 id);
    void chosen(const Hit& at);
    void visit(S32 slot,On from,S32 cut=0);
    void slide(S32 x);
    void nudge(S32 row,S32 steps);
    void news();
    void windows(bool first);
    void hold();
    void release();
    static bool severs(LLFloater& window);
    static bool set(S32 row){return gSavedSettings.getBOOL(row==Motion?"AeloParadoxMotion":row==Sound?"AeloParadoxSounds":"AeloParadoxKeep");}
    static const char* registry(S32 tool);
    static const char* valueKey(S32 row){return row==Torn?"AeloParadoxTorn":row==Slips?"AeloParadoxSlips":"AeloParadoxHue";}

    void name(const std::string& words,Point at,F32 size,F32 heat,F32 alpha) const;
    void tip(const std::string& words,Point at,F32 alpha) const;
    void badge(S32 count,Point at,F32 alpha) const;
    void drawPlaque(F32 alpha) const;
    void drawNames(F32 alpha);
    void drawPlaces(F32 alpha) const;
    void drawTips(F32 alpha) const;
    void drawNote() const;
    void drawStills();
    void drawSettings();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i<Alerts?std::string(labels[i]):i<Clock?std::string(tips[i-Alerts]):i==Clock?std::string("Take the hand off the clock, or put it back"):
                i<Balance?llformat("Place you were, %d",i-Gem+1):i==Balance?std::string("Show or hide your balance"):i==Place?std::string("Places · Right-click for the world map"):
                i==Close?std::string("Close"):i==Size?std::string(SignatureSize::about):i==Keep?std::string("Pictures of the last five places, on this computer only. Off deletes them"):
                std::string(rows[i-Choice]);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i);},false);
            // Their names are drawn beside them.
            if(i<Balance)button->setToolTip(std::string());
            button->setVisible(false);mButton[i]=button;
        }
    }
    ~Hud() override {if(auto* hand=static_cast<Grasp*>(mGrasp.get()))hand->letGo();}
    void sleep() override
    {
        letGo();release();
        AeloParadox::stop();
        mSettings=mStills=mOver=mCovered=false;
        mHot=mFocus=None;mUntil=mLast=mReadAt=0.;mUnread=mNews=0;
        mSheet=mWaited=mUndrawn=mAge=0.f;mBadge=9.f;mMouth.snap(0.f);
        mHover.fill(0.f);mShown.fill(false);
        mOwner.setNull();mLogin.setNull();
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    // Mouselook and the camera show the world as it is. Time runs again, and
    // the tear is simply there when you come back.
    bool pauseForMode() override
    {
        letGo();release();
        auto& s=scene();
        const bool playing=s.playing;
        AeloParadox::stop();s.playing=playing;
        mLast=mReadAt=0.;mSettings=false;mMouth.snap(0.f);
        return true;
    }
    void settings() override
    {
        letGo();
        if(!mSettings && scene().blade)scene().put();
        mSettings=!mSettings;mSheet=0.f;
        sound(mSettings?"open":"close");layout();
    }
    bool overlayOpen() const override {return mSettings;}
    S32 height() const override {return ll_round(112.f*mK*(usable()?shown():1.f))+1;}
    LLRect voiceBox() const override {return mBox[Talk];}
    // The viewer's own launcher lies on the magnifying glass.
    LLRect allToolsBox() const override {return mSettings?LLRect():mBox[Find];}
    void drawAllTools(const LLRect&,bool over,bool) override {mOver=over;}
    bool allTools() override
    {
        if(mArranging || !usable())return false;
        activate(Find);
        return true;
    }
    LLRect directoryPlace(S32 span,S32 tall) const override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,Glyph glyph,const AeloToolSeat::Face& face) override;
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}

    // ---- the pointer. The hand uses the same ones.
    bool holding() const {return scene().blade && usable() && !mStills;}
    bool press(S32 x,S32 y,bool covered);
    void glide(S32 x,S32 y){scene().move(F32(x),F32(mH-y));}
    // True: it was something. False: a plain click on whatever else is there.
    bool lift(S32 x,S32 y);
    void slash();
    bool wheel(S32 x,S32 y,S32 clicks);
    bool coveredAt(S32 x,S32 y) const;
    void drop(){mPressing=false;scene().letGo();}
    void drawHand();

    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override {return handleMouseDown(x,y,mask);}
    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if(mSlide!=None){slide(x);return true;}
        if(mPressing){glide(x,y);return true;}
        return LLPanel::handleHover(x,y,mask) || (mSettings && mPanel.pointInRect(x,y)) || (usable() && scene().broke);
    }
    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if(mSlide!=None){slide(x);letGo();sound("lock");return true;}
        if(!mPressing)return LLPanel::handleMouseUp(x,y,mask);
        mPressing=false;
        gFocusMgr.setMouseCapture(nullptr);
        lift(x,y);
        return true;
    }
    void onMouseCaptureLost() override
    {
        // Taken away by something else: nothing is chosen.
        if(mPressing)drop();
        mSlide=None;endVoice();
        LLPanel::onMouseCaptureLost();
    }
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override
    {
        const S32 id=hit(x,y);
        if(clicks && mSettings && (id==Size || (id>=Torn && id<=Hue))){nudge(id,-clicks);return true;}
        return wheel(x,y,clicks) || LLPanel::handleScrollWheel(x,y,clicks);
    }
    void draw() override;
};

#include "llaeloparadoxactions.inc"
#include "llaeloparadoxpaint.inc"
}
