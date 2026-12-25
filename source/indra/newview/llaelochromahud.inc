// SPDX-License-Identifier: LGPL-2.1-only
// CHROMA. Drops of dark liquid glass that hang together over a pool. Take the
// middle one and drink a colour out of the world, or pour another one in: for
// your eyes only. Style Match finds what you own in the colour you took. The
// glass itself is drawn by llaelotriopass.cpp and interface/aelochroma.glsl;
// without that pass a plainer one of lines and light takes its place.
namespace Chroma
{
using namespace AeloTrioKit;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Glyph=AeloIcons::Icon;
namespace Art
{
#include "llaelochromaart.inc"
}
#include "llaelochromamatch.inc"

// What people call a color. The nearest entry wins, compared the way the
// matcher compares inventory pictures.
struct Named { U32 color; const char* name; };
inline std::string colorName(const LLColor4& color)
{
    static constexpr Named names[]={
        {0x981D34,"Cherry"},{0x5E1224,"Burgundy"},{0xB3122F,"Ruby"},{0xD5202B,"Scarlet"},{0xF0705A,"Coral"},
        {0x9C4230,"Brick"},{0xB25A28,"Rust"},{0xF08A24,"Tangerine"},{0xE0A01E,"Amber"},{0xC9A23A,"Gold"},
        {0xF2DE4B,"Lemon"},{0xEFE6CF,"Cream"},{0xCDB38E,"Sand"},{0xA97F52,"Camel"},{0x6B4630,"Cocoa"},
        {0x35241C,"Espresso"},{0x6C6B2E,"Olive"},{0xA5CF3A,"Lime"},{0x56713A,"Moss"},{0x1F8A5B,"Emerald"},
        {0x1F4D36,"Forest"},{0xA5DCC0,"Mint"},{0x1B7F80,"Teal"},{0x55C4CF,"Aqua"},{0x86BCEB,"Sky"},
        {0x1E63C8,"Cobalt"},{0x2A3FB0,"Royal blue"},{0x1B2648,"Navy"},{0x4A6A92,"Denim"},{0x566070,"Slate"},
        {0x3F2F8F,"Indigo"},{0x6F45C4,"Violet"},{0xB7A6E4,"Lavender"},{0x5A2A55,"Plum"},{0xB660B8,"Orchid"},
        {0xC4208A,"Magenta"},{0xF0509A,"Hot pink"},{0xD96A88,"Rose"},{0xEDB9BE,"Blush"},{0x9A7386,"Mauve"},
        {0xFAFAFA,"White"},{0xDEDCE0,"Pearl"},{0xB4B5BC,"Silver"},{0x84858B,"Ash"},{0x3B3C42,"Charcoal"},{0x121214,"Black"}};
    static const auto tones=[]
    {
        std::array<MatchDetail::Lab,std::size(names)> list;
        for(size_t i=0;i<list.size();++i)list[i]=MatchDetail::Lab::from(rgb(names[i].color));
        return list;
    }();
    const auto want=MatchDetail::Lab::from(color);
    size_t best=0;
    for(size_t i=1;i<tones.size();++i)
        if(tones[i].difference(want)<tones[best].difference(want))best=i;
    return names[best].name;
}

constexpr F32 WIDE=1598.f,HIGH=838.f,ORBIT=124.f,REACH=173.f; // the tools' orbit, and how far they reach
constexpr S32 WAVES=96;
inline SignatureSize::Fit fitOf(S32 w,S32 h) {return SignatureSize::fit(w,h,.5f);}
inline S32 headerHeight(S32 w,S32 h) {return ll_round(66.f*fitOf(w,h).now());}
// The launcher stands between the top and the pills, as large as you like it
// and the window allows.
struct Place {F32 x=232.f,y=556.f,z=1.f;};
inline Place standing(F32 wide,F32 high,F32 want)
{
    const F32 z=llmax(.4f,llmin(want,(high-178.f)/(2.f*REACH))),r=REACH*z;
    return {llmax(232.f,r+16.f),llmax(66.f+r,llmin(high-282.f,high-104.f-r)),z};
}
inline S32 leftOf(S32 w,S32 h)
{
    const F32 k=fitOf(w,h).now();
    const auto c=standing(w/k,h/k,llclamp(gSavedSettings.getF32("AeloChromaSize"),.75f,1.5f));
    const F32 end=c.x+REACH*c.z+18.f;
    return w/k-end>=560.f?ll_round(end*k):12;
}

// The picker asks for one small patch of the final world frame when the pass
// over the world is not there. See RPTopBar::sampleChroma().
LLHandle<LLView> picker;
bool requested=false;

class Hud final : public SignaturePanel
{
    enum : S32
    {
        Core,Drops,Brand=Drops+6,Region,Purse,Talk,Volume,Alerts,Say,Take,Match,Pearl,
        Close=Pearl+5,Gear,Swatch,Filter=Swatch+5,Card,Apply=Card+4,More,Choice,
        Motion=Choice,Sound,Room,World,Follow,Cherry,Size,Look,Count,
        None=-1,Pane=-2,Pool=-3   // glass with nothing to press on it, and the water
    };
    static constexpr S32 tools[]={Outfits,Chat,ToolCount,Places,Camera,Inventory};
    static constexpr Mark marks[]={Mark::Coat,Mark::Mail,Mark::All,Mark::Door,Mark::Lens,Mark::Bag};
    static constexpr const char* names[]={"Outfits","Chat","Tools","Places","Camera","Inventory"}; // the pins are kept under these
    static constexpr const char* rows[]={"Motion","Sounds","Rain and glass music","Change colours in the world","Follow your outfit","Back to the first red","Size","Themes"};
    static_assert(std::size(rows)==Count-Choice);
    static constexpr const char* filters[]={"In your inventory","Clothing","Objects","Outfits"};
    static constexpr F32 PW=352.f,PH=448.f;

    struct Drop
    {
        Spring x{0.f,13.f,.34f},y{0.f,13.f,.34f},r{0.f,11.f,.42f},level{0.f,7.f,.5f},heat{0.f,14.f,.85f},neck{0.f,10.f,.5f},fill{0.f,7.f,.9f},tilt{0.f,7.f,.16f};
        F32 born=0.f,px=0.f,py=0.f;
        bool on=false,was=false,open=false,pinned=false;
    };
    struct Bead {LLColor4 c,exact;Spring r{0.f,10.f,.4f},on{0.f,14.f,.9f};U32 age=0;};
    // One hue that was taken out of the world, and what was poured in instead.
    struct Slot {F32 hue=0.f,width=.075f,x=0.f,y=0.f,r=.01f,v=120.f,dr=0.f,dv=0.f,from=0.f;bool dyed=false,home=false,again=false;LLColor4 dye;};
    struct Act {bool on=false,pour=false;F32 at=0.f,x=0.f,y=0.f;LLColor4 c;};
    enum Then : S32 {Nothing,Keep,Arrive};
    struct Fall {bool on=false;F32 x=0.f,y=0.f,r=0.f,v=0.f;LLColor4 c,exact;Then then=Nothing;} mFall;
    struct Splash {F32 x,y,vx,vy,r;LLColor4 c;};
    struct Pill {Spring level{0.f,6.f,.4f},tilt{0.f,5.f,.12f};};
    struct Shape {F32 x=0.f,y=0.f,w=0.f,h=20.f;};   // the middle, half as wide and half as tall
    // What the drop in your hand would do here.
    struct Found {S32 kind=0,slot=None;bool plain=false;LLColor4 c,exact;};

    Launch mLaunch;
    std::function<void()> mDirectory;
    Pen mPen{{"aurexa/signature/chroma-pool.png"},Art::White,Art::Soft,Art::Disc};
    MatchIndex mMatches;
    OutfitWatch mOutfit;
    LLLineEditor* mSay=nullptr;
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{};
    std::array<Spring,Count> mHover{};
    std::array<Drop,6> mTool{};
    std::array<Pill,5> mPill{};
    std::vector<Bead> mBeads;
    std::vector<Slot> mSlots;
    std::vector<Splash> mSplash;
    Act mAct;
    Later mLater;
    Found mHint;
    News mNews;
    std::array<F32,WAVES> mWave{},mPush{};
    std::array<F32,4> mSwitch{};
    LLUUID mOwner,mLogin;
    S32 mW=0,mH=0,mHot=None,mDown=None,mGrab=None,mSlide=None,mChosen=0,mFilter=0,mPage=0,mTastes=0;
    F32 mK=1.f,mX=0.f,mY=0.f,mFar=0.f,mPanelX=0.f,mPanelY=0.f,mUnit=1.f,mFrom=0.f,mTo=1.f;
    F32 mT=0.f,mClock=0.f,mAge=0.f,mLight=1.f,mWash=4000.f,mWashX=0.f,mWashY=0.f,mRise=0.f,mFace=0.f,mSpinAt=-9.f,mBadge=9.f,mTurn=1.f,mWay=118.f;
    F32 mGrabX=0.f,mGrabY=0.f,mWantX=0.f,mWantY=0.f,mPaneX=0.f,mPaneY=0.f;
    LLCoordGL mMouse;
    Place mC;
    Spring mCore{0.f,9.f,.4f},mLevel{0.f,5.f,.45f},mTilt{0.f,6.f,.14f},mHand{0.f,15.f,.5f},mGrow{1.f,9.f,.6f},mPills{0.f,7.f,.6f},mPane{0.f,7.5f,.66f},mSheet{0.f,7.5f,.66f};
    F64 mNow=0.,mLast=0.,mUntil=0.,mNoteAt=0.,mSince=0.,mWantTill=0.,mTastedAt=0.,mNextTaste=0.,mSheetAt=-9.;
    LLRect mSheetBox;
    std::string mNote;
    LLColor4 mPig=rgb(0x981D34),mPigTo=rgb(0x981D34),mKnown=rgb(0x981D34),mHome=rgb(0x981D34);
    U32 mAges=0;
    size_t mTyped=0;
    LLUUID mItem;
    bool mMotion=false,mFocused=false,mCovered=false,mTalking=false,mPulled=false,mBroken=false,mDrop=false,mWant=false;
    bool mArriving=false,mBegun=false,mWashing=false,mStood=false,mOpen=false,mSetup=false,mFollow=false;
    SignatureSize::Line mSize;

    static bool setting(const char* key) {return gSavedSettings.getBOOL(key);}
    void sound(const char* cue,S32 index=0) const {if(mFocused && setting("AeloChromaSounds"))AurexaAudio::playSignature(cue,index);}
    void hint(std::string words,F32 seconds=2.8f) {mNote=std::move(words);mNoteAt=mNow;mUntil=mNow+seconds;}
    bool usable() const {return mW>=240 && mH>=200 && mOwner==gAgentID && mPen.ready();}
    static bool restricted() {return AurexaRLV::blocked("showinv");}
    static bool glass() {return AeloTrio::active(AeloTrio::CHROMA);}
    bool leaking() const {return !mSlots.empty();}

    // ---- the plan. Everything below hangs on the lower edge, the purse and the
    // window on the right one.
    F32 wide() const {return mW/mK;}
    F32 high() const {return mH/mK;}
    F32 pool() const {return 806.f+mY-mRise;}
    F32 surface(F32 x) const;
    Spot seat(S32 i) const {const F32 a=-F_PI_BY_TWO+i*F_TWO_PI/6.f,b=mTool[i].born*ORBIT*mC.z;return {mC.x+b*std::cos(a),mC.y+b*std::sin(a)};}
    Spot pinAt(S32 i) const {return {llclamp(mTool[i].px*wide(),56.f,llmax(56.f,wide()-56.f)),llclamp((1.f-mTool[i].py)*high(),118.f,llmax(118.f,high()-154.f))};}
    bool away(S32 i) const {const Spot p=pinAt(i);return mTool[i].pinned && apart(p.x,p.y,mC.x,mC.y)>(REACH+44.f)*mC.z;}
    Spot home(S32 i) const {return away(i)?pinAt(i):seat(i);}
    Spot spot(S32 i) const {const auto& t=mTool[i];const Spot h=home(i);return {h.x+t.x.x+std::sin(.9f*mT+2.1f*i)*2.2f,h.y+t.y.x+std::cos(.8f*mT+1.7f*i)*2.2f};}
    struct Row {F32 say=0.f,take=0.f,match=0.f,sayHalf=140.f,matchHalf=72.f,bead=1180.f,step=66.f;};
    Row row() const;
    Shape shape(S32 pill) const;
    Spot bead(S32 i) const {const auto r=row();const F32 x=r.bead+r.step*i;return {x,surface(x)-11.f+std::sin(1.6f*mT+i)*1.5f};}

    void letGo();
    void endVoice() {if(mTalking)mLaunch("speak",true);mTalking=false;}
    void layout();
    void readPins();
    void savePins() const;
    void readBeads();
    void saveBeads() const;
    S32 hit(S32 x,S32 y) const;
    void press(S32 id);
    void activate(S32 id,bool keyed=false);
    void pull(F32 x,F32 y);
    void drop(F32 x,F32 y);
    void dock(S32 i);
    void resize(S32 way);

    // ---- colours
    static LLColor4 paint(F32 hue,F32 sat,F32 value);
    static F32 hueGap(F32 a,F32 b) {return std::abs(fraction(a-b+1.5f)-.5f);}
    static bool same(const LLColor4& a,const LLColor4& b) {return std::abs(a.mV[0]-b.mV[0])<.02f && std::abs(a.mV[1]-b.mV[1])<.02f && std::abs(a.mV[2]-b.mV[2])<.02f;}
    static std::string hex(const LLColor4& c) {return llformat("#%02X%02X%02X",U32(ll_round(unit(c.mV[0])*255.f)),U32(ll_round(unit(c.mV[1])*255.f)),U32(ll_round(unit(c.mV[2])*255.f)));}
    static LLColor4 wet(const LLColor4& c); // black is poured as mercury, or nobody would see it
    LLColor4 tone(S32 swatch,bool exact=false) const;
    S32 slotFor(F32 hue) const {for(S32 i=0;i<S32(mSlots.size());++i)if(!mSlots[i].home && hueGap(mSlots[i].hue,hue)<mSlots[i].width+.008f)return i;return None;}
    Found judge(const AeloTrio::Taste& t) const;
    void colour(const LLColor4& c);
    void addBead(const LLColor4& c,const LLColor4& exact);
    void choose(S32 bead);
    void take(bool on);
    void pick(F32 x,F32 y);
    void act(const Found& what,F32 x,F32 y);
    void drink(const Found& what,F32 x,F32 y);
    void pour(const Found& what,F32 x,F32 y);
    void giveBack();
    void taste();

    // ---- water
    void stir(F32 x,F32 push,F32 width=30.f);
    void drops(const Spot& from,S32 count,const LLColor4& c,F32 force=1.f);
    void ribbon(std::array<Spot,15>& at,std::array<F32,15>& r) const;
    void arrive();
    void begin();
    void finish();
    void follow(F32 dt);
    void flow(F32 dt);
    void windows(bool first);
    void hum();
    void world();

    // ---- the window
    void show(bool on,bool setup);
    LLRect on(F32 x,F32 y,F32 w,F32 h) const {return LLRect(ll_round(mPanelX+x*mUnit),mH-ll_round(mPanelY+y*mUnit),ll_round(mPanelX+(x+w)*mUnit),mH-ll_round(mPanelY+(y+h)*mUnit));}
    S32 pages() const {return llmax(1,(mMatches.size()+3)/4);}
    void turn(S32 way);
    void openItem(const LLUUID& item);

    void glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone);
    void pose(S32 row,F32 frame,F32 x,F32 y,F32 size,F32 a=1.f);
    void frame(F32 x,F32 y,F32 w,F32 h,F32 r,F32 thick,const LLColor4& c);
    void chip(F32 x,F32 y,const std::string& words,const std::string& more,const LLColor4& c);
    void orb(F32 x,F32 y,F32 r,F32 level,F32 tilt,const LLColor4& c,F32 phase);
    void slab(F32 x,F32 y,F32 w,F32 h,F32 r,F32 level,const LLColor4& c);
    void tube(F32 x,F32 y,F32 w,F32 h,F32 level,F32 heat);
    void drawPlain();
    void drawTools();
    void drawPills();
    void drawBeads();
    void drawPane();
    void drawMatches();
    void drawSettings();
    void drawHand();
    void drawNote();
public:
    Hud(const LLPanel::Params& p,Launch launch,std::function<void()> directory):
        SignaturePanel(p),mLaunch(std::move(launch)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        static constexpr const char* tips[]={"Style Match · Right-click for Themes","Places · Right-click for the world map","Buy L$ · Right-click to hide or show your balance",
            "Hold to talk · Right-click for voice settings","Volume mixer","Notifications","Say something nearby","Take the drop","Style Match: what you own in this colour"};
        for(S32 i=0;i<Count;++i)
        {
            const std::string name=i==Core?std::string("Take the drop, then click a colour · Scroll to resize · Right-click to give the colours back"):
                i<Brand?std::string(names[i-Drops])+(tools[i-Drops]==Outfits?" · Right-click for Style Match · Pull it away to keep it there":" · Pull it away to keep it there"):
                i<Pearl?std::string(tips[i-Brand]):i<Close?llformat("Colour %d in your glass",i-Pearl+1):i==Close?std::string("Close"):i==Gear?std::string("Chroma settings"):
                i<Filter?llformat("Palette colour %d",i-Swatch+1):i==Filter?std::string("What to look through"):i<Apply?llformat("Match %d",i-Card+1):i==Apply?std::string("Give the theme this colour"):
                i==More?std::string("More matches"):i==Size?std::string(SignatureSize::about):std::string(rows[i-Choice]);
            auto* button=headerHitControl(*this,name,[this,i]{activate(i,true);},false);
            button->setVisible(false);mButton[i]=button;
            mHover[i]=Spring(0.f,14.f,.85f);
        }
        LLLineEditor::Params say;
        say.name("Chroma nearby chat");say.max_length.bytes(1023);say.commit_on_focus_lost(false);
        say.font(LLFontGL::getFontSansSerif());say.draw_focus_border(false);say.border.border_thickness(0);
        say.text_color(LLUIColor(LLColor4::white));say.cursor_color(LLUIColor(LLColor4::white));say.text_tentative_color(LLUIColor(rgb(0xe6e6ec)));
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
                // What you said falls into the pool.
                const Shape s=shape(2);
                mPill[2].level.hit(4.f);mPill[2].tilt.hit(6.f);
                drops({s.x+.7f*s.w,s.y},3,mPig,.7f);sound("touch",2);
            }
            mSay->clear();
        });
        mSay->setVisible(false);addChild(mSay);
    }
    void sleep() override
    {
        letGo();
        AeloTrio::stop();AeloTrioHum::stop();
        if(picker.get()==this){requested=false;picker=LLHandle<LLView>();}
        mMatches.clear();mOutfit.clear();mNews.forget();mLater.clear();
        mSay->clear();mSay->setVisible(false);
        mSlots.clear();mSplash.clear();mBeads.clear();
        mAct=Act();mFall=Fall();mHint=Found();
        mDrop=mWant=mArriving=mBegun=mWashing=mStood=mOpen=mSetup=false;
        mHot=None;mLast=mUntil=0.;mSheetAt=-9.;
        mLight=1.f;mWash=4000.f;mRise=0.f;mBadge=9.f;mSpinAt=-9.f;mTyped=0;
        mWave.fill(0.f);mPush.fill(0.f);
        for(auto& s:mHover)s.snap(0.f);
        for(auto& t:mTool)t=Drop();
        for(auto& p:mPill)p=Pill();
        for(auto* s:{&mCore,&mLevel,&mTilt,&mHand,&mPills,&mPane,&mSheet})s->snap(0.f);
        mOwner.setNull();mLogin.setNull();
        for(auto* button:mButton)if(button)button->setVisible(false);
    }
    // Mouselook and the camera show the world as it is. The colours wait.
    bool pauseForMode() override
    {
        letGo();if(mArriving)finish();
        AeloTrio::stop();AeloTrioHum::stop();
        mMatches.pause();
        mDrop=mWant=false;mHand.snap(0.f);mLast=0.;
        return true;
    }
    void settings() override {show(!(mOpen && mSetup),true);}
    bool overlayOpen() const override {return mOpen && mSetup;}
    S32 height() const override {return ll_round(100.f*mK);}
    S32 stackEnd() const override {return ll_round((mC.x+REACH*mC.z+18.f)*mK);}
    // Where windows end: before Style Match while it is open.
    S32 rightOf() const
    {
        const S32 end=ll_round(mPanelX)-14;
        return mOpen && end-leftOf(mW,mH)>=480?end:mW-12;
    }
    LLRect voiceBox() const override {return mBox[Talk];}
    // The viewer's own launcher is the lowest drop but one: All tools.
    LLRect allToolsBox() const override {return usable() && !mPulled?mBox[Drops+2]:LLRect();}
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
    // Taken away by something else: what you pulled goes back where it was.
    void onMouseCaptureLost() override;
    void sampleWorld();
    void draw() override;
};

#include "llaelochromacontrols.inc"
#include "llaelochromaglass.inc"
}
