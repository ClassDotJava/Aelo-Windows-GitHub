// SPDX-License-Identifier: LGPL-2.1-only
// The operator's board. Eight lamps open the tools, three braided cords join
// two of them on a line of their own, and the jacks on the right belong to the
// friends who are online. A cord between a friend and a tool does something
// for the two of you, a cord between two friends puts them in one chat.
#include "llaeloswitchboardart.inc"
#include "llaeloswitchboardcords.inc"
namespace Switchboard
{
namespace Art=SwitchboardArt;
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using SignaturePiece::Bright;
using SignaturePiece::Face;
using SignaturePiece::Pose;
using Icon=AeloIcons::Icon;
enum Control : S32
{
    Lamp, Lamp2, Lamp3, Lamp4, Lamp5, Lamp6, Lamp7, Lamp8, Friend1, Friend2, Friend3,
    Line1, Line2, Line3, Key1, Key2, Key3, Plug1, Plug2, Plug3, Plug4, Plug5, Plug6,
    Digit1, Digit2, Digit3, Digit4, Digit5, Digit6, Digit7, Digit8, Digit9, Digit10, DialCard, Handset, Fold,
    Profile, Location, Talk, Alerts, QuickSearch, Themes, Level, Ticket, Dismiss,
    Close, Tab1, Tab2, Tab3, Tab4, Tab5, Back, Forward, Extra1, Extra2, Row, Count=Row+15
};
constexpr const char* labels[] = {
    "Inventory","Outfits","Photo Studio","Pose Studio","Sky and lighting","Weather","Places","People",
    "Friend","Friend","Friend",
    "Line 1","Line 2","Line 3","Line 1 key","Line 2 key","Line 3 key",
    "Red plug","Red plug","Green plug","Green plug","Ivory plug","Ivory plug",
    "1","2","3","4","5","6","7","8","9","0","Speed dial · choose what each number opens",
    "Hold to talk · right-click for voice settings","Fold the board away or bring it back",
    "My profile","Places and landmarks","Hold to talk · right-click for voice settings",
    "Messages and notifications","Search tools and places","Themes & Appearance",
    "Your voice level · click for the volume mixer","Answer","Put the ticket away",
    "Close","Tools","Dial","Friends","Messages","Setup","Previous","Next","",""
};
static_assert(std::size(labels)==Row);
enum class Sheet {None, Tools, Dial, Friends, Messages, Setup};
constexpr const char* sheets[]={"","Tools","Dial","Friends","Messages","Setup"};
struct Keycap { const char* id; const char* name; Icon icon; };
constexpr Keycap keys[]={
    {"inventory","Inventory",Icon::Folder},{"appearance","Outfits",Icon::Outfit},
    {"aurexa_environment","Sky and lighting",Icon::Sky},{"snapshot","Photo Studio",Icon::Photo},
    {"chat","Conversations",Icon::Chat},
    {"aurexa_pose","Pose Studio",Icon::Pose},{"aelo_weather","Weather Studio",Icon::Weather},
    {"aurexa_graphics","Graphics",Icon::Sliders},{"aelo_photo_session","Shared photos",Icon::PhotoSession},
    {"aurexa_creator","Creator tools",Icon::Build},
    {"people","People",Icon::People},{"places","Landmarks",Icon::Pin},
    {"notification_well_window","Notifications",Icon::Bell},{"aelo_volume_mixer","Volume mixer",Icon::Speaker},
    {"aurexa_shop","Decoration Shop",Icon::Shop}
};
static_assert(std::size(keys)==Count-Row);
// The lamps from left to right, the windows a cord between two of them opens
// and closes, and what their paper strips say.
constexpr S32 wheel[]={0,1,3,5,2,6,11,10};
constexpr const char* targets[]={"aelo_inventory_flow","aelo_outfits","aelo_photo_studio","aurexa_pose",
                                 "aurexa_environment","aelo_weather","places","people"};
constexpr const char* strips[]={"Items","Looks","Photo","Pose","Sky","Rain","Places","People"};
static_assert(std::size(wheel)==8 && std::size(targets)==8 && std::size(strips)==8);
enum Lamps : S32 {Items, Looks, Photo, PoseLamp, Sky, Rain, Places, People};
constexpr S32 idle=-1,Tools=8,Rows=3,Jacks=Tools+Rows,Bulbs=52,Digits=10;
using Direct=std::array<S32,2>;
constexpr Direct loose={idle,idle};
constexpr std::array<Direct,3> factory={{{Items,Looks},{Sky,Rain},loose}};
constexpr char presetKey[]="AeloSwitchboardPresets";
using Preset=std::array<S32,Digits>;
constexpr Preset starter={0,1,3,4,10,idle,idle,idle,idle,idle};
constexpr const char* colours[]={"red","green","ivory"};

// The plan is the painting: 1672 pixels across. One of them is this much of a unit.
constexpr F32 S=.492f,Standing=-24.f,Folded=-226.f,Gone=-276.f;
constexpr F32 column(S32 i) {return 418.5f+119.7f*i;}
constexpr F32 shelf(S32 i) {return 342.f+71.7f*i;}
constexpr F32 keyway(S32 i) {return 636.5f+200.f*i;}
// The directory, in units from its middle, y downwards: its paper and its tabs.
constexpr F32 PanelWide=664.f,PanelTall=355.f,PaperLeft=-291.8f,PaperTop=-131.2f,PaperRight=269.6f,PaperLow=134.3f;
constexpr F32 tabY[]={.21388f,.35836f,.50283f,.64731f,.79037f};
// What the caps over the bar show, from their middle in parts of their width.
constexpr F32 capX[]={-.36011f,-.18053f,-.00095f,.17958f,.35917f};

const auto ink=rgb(0x2a1c10),faded=rgb(0x8a7a5e),brown=rgb(0x6d5638),cream=rgb(0xfff3dc),red=rgb(0xb3261e),amber=rgb(0xffb048);
const LLColor4 shine[]={rgb(0xff4632),rgb(0x46c882),rgb(0xffebbe)};

struct Message
{
    LLUUID session;
    S32 index=-1,stamp=0;
    std::string who,text,time;
    bool matches(const Message& item) const { return session==item.session && index==item.index; }
};
struct Friend
{
    LLUUID id;
    std::string who;
};
// Somebody whose message you have not read.
struct Caller
{
    Friend from;
    LLUUID session;
    std::string text;
    S32 count=0;
};
bool hideNames()
{
    return AurexaRLV::blocked("shownames") || AurexaRLV::blocked("shownametags");
}
bool canPatch()
{
    return gIMMgr && !hideNames() && !AurexaRLV::blocked("startim") && !AurexaRLV::blocked("sendim");
}
bool available(const LLUUID& id)
{
    auto& tracker=LLAvatarTracker::instance();
    return id.notNull() && tracker.isBuddy(id) && tracker.isBuddyOnline(id) && !LLMuteList::getInstance()->isMuted(id);
}
std::string plain(const std::string& words)
{
    std::string text=AeloFramePolicy::systemDisplay(AeloChatHeads::withoutNoLink(AeloLinkText::readable(words)));
    LLStringUtil::replaceChar(text,'\n',' ');
    LLStringUtil::replaceChar(text,'\r',' ');
    return utf8str_truncate(text,256);
}

// The signs over the world. Two rows in a narrow window.
struct Top
{
    F32 k=1.f;
    bool two=false,plate=true;
    static Top of(S32 w)
    {
        if(w<555)return {llclamp((w-16)/346.f,.8f,1.f),true,false};
        const F32 k=llclamp(w/960.f,.78f,1.f);
        return {k,false,w>=950.f*k};
    }
};
inline S32 headerHeight(S32 w) {const auto top=Top::of(w);return ll_round((top.two?158.f:84.f)*top.k);}

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    struct Plug
    {
        S32 line=0,side=0,at=idle,to=idle;
        bool moving=false,held=false,in=false,rung=true,quiet=false,tell=false;
        F32 x=0.f,y=0.f,fx=0.f,fy=0.f,t=0.f,d=.3f;
        Cord cord;
        S32 goal() const {return moving?to:at;}
        bool rests() const {return at==idle && !moving && !held;}
    };
    // saved is what the resident keeps. temp is in the jacks for the moment,
    // and the saved pair comes back when it leaves.
    struct Wire
    {
        Direct saved=loose,temp=loose;
        S32 order=0;
        F64 until=0.;
        bool busy() const {return temp!=loose;}
        const Direct& ends() const {return busy()?temp:saved;}
    };
    enum class Slip {None, Call, Teleport, Give, Photos, About, Beside, Group};
    struct Note
    {
        Slip kind=Slip::None;
        LLUUID who,session;
        S32 tool=idle,lines=0;
        uuid_vec_t group;
        std::string head,name,action;
        std::array<std::string,3> text;
    };
    struct Known {S32 rung=0,heard=0;};
    struct Sign {F32 x=0.f,y=0.f;};
    struct Bulb {F32 x,y,r,lit,press;const Cut* sign;};

    Launch mRun;
    SignatureAtlas mArt{"aurexa/signature/switchboard-board.png"};
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{},mLauncher,mSheetBox;
    F32 mOver[Count]{};
    SignatureRest::Part mSigns,mBoard;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    // How it stands.
    S32 mWidth=0,mHeight=0;
    F32 mK=1.f,mZoom=1.f,mPanelX=0.f,mPanelY=0.f;
    Top mTop;
    Sign mPlate,mCard,mCaps,mMeter;
    Spring mLift{7.5f,.86f},mPhone{13.f,.55f},mSlip{11.f,.72f},mOpening{11.f,.8f},mNeedle{18.f,.35f};
    std::array<Spring,Jacks> mLamp,mPress;
    std::array<Spring,3> mKey,mButtonIn;
    std::array<Spring,5> mCap;
    std::array<F64,Jacks> mLitUntil{};
    std::array<F32,Bulbs> mRail{},mRailFlash{};
    F32 mPower=0.f,mSince=0.f,mTest=-1.f,mClock=0.f,mFlip=1.f,mJitter=0.f;
    bool mFolded=false,mTested=false,mWoken=false,mTucked=false;
    // Its cords.
    std::array<Plug,6> mPlug;
    std::array<Wire,3> mWire;
    Cord mPhoneCord;
    S32 mStamp=3,mKeep=idle,mHeld=idle;
    bool mFromPlug=false,mWasIn=false;
    std::array<Direct,3> mPut{};
    bool mCanPut=false;
    // Its dial.
    Preset mMix=starter;
    enum class Wheel {Still, Winding, Back} mWheel=Wheel::Still;
    S32 mDigit=idle,mShown=idle,mChange=idle;
    F32 mWound=0.f,mFrom=0.f,mDialT=0.f,mShownFor=0.f,mLastAngle=0.f;
    // Who and what is on the line.
    std::vector<Friend> mFriends;
    std::array<Friend,Rows> mRows;
    std::vector<Caller> mCalls;
    std::map<LLUUID,Known> mKnown;
    std::vector<Message> mTape;
    std::vector<LLUUID> mChosen;
    Message mMark;
    Note mSlipNote;
    F64 mCallAt=0.;
    S32 mAgain=0,mOnline=0,mPeople=-1,mUnread=0,mPage=0;
    bool mBuzz=true,mSave=true;
    // The rest.
    LLUUID mUser;
    Sheet mSheet=Sheet::None,mLast=Sheet::Tools;
    bool mMotion=false,mVoice=false,mPrivate=true,mPulling=false,mTabbed=false;
    bool mOpen[Tools]{};
    S32 mDrag=idle,mHover=idle,mMouseX=0,mMouseY=0,mGrabX=0,mGrabY=0;
    F32 mGain=0.f,mLevel=0.f,mHeading=0.f;
    F64 mNow=0.,mRefresh=0.,mLook=0.,mScanAt=0.,mHintEnd=0.,mCue=0.,mStirred=0.,mIdle=0.;
    std::string mHint,mTime,mShownPlace,mNextPlace;
    mutable bool mSeated=false;

    // Places on the painting, in the interface. y goes up.
    F32 X(F32 x) const {return .5f*mWidth+(x-836.f)*S*mK;}
    F32 Y(F32 y) const {return (mLift.x-(y-753.f)*S)*mK;}
    F32 u(F32 units) const {return units*mK;}
    static LLRect around(F32 x,F32 y,F32 w,F32 h)
    {
        return LLRect(ll_round(x-.5f*w),ll_round(y+.5f*h),ll_round(x+.5f*w),ll_round(y-.5f*h));
    }
    LLRect area(F32 x,F32 y,F32 w,F32 h) const {return around(x,y,w*mK,h*mK);}
    LLVector2 socket(S32 j) const {return j<Tools?LLVector2(X(column(j)),Y(489.f)-u(5.f)):LLVector2(X(1362.f),Y(shelf(j-Tools))-u(5.f));}
    LLVector2 hole(const Plug& p) const {return LLVector2(X(keyway(p.line)+(p.side?36.f:-36.f)),Y(591.f)+u(17.f));}
    // Places on the directory, in units from its middle, y downwards.
    F32 PX(F32 x) const {return mPanelX+x*mZoom;}
    F32 PY(F32 y) const {return mPanelY-y*mZoom;}
    LLRect sheet(F32 x,F32 y,F32 w,F32 h) const {return around(PX(x),PY(y),w*mZoom,h*mZoom);}
    static LLVector2 toolRow(S32 i) {return LLVector2(PaperLeft+34.f+(i%3)*177.f,PaperTop+66.f+(i/3)*36.3f);}
    static LLVector2 digitRow(S32 i) {return LLVector2(PaperLeft+30.f+(i/5)*278.f,PaperTop+66.f+(i%5)*36.3f);}
    static F32 friendRow(S32 i) {return PaperTop+66.f+i*31.f;}
    static F32 letterRow(S32 i) {return PaperTop+63.f+i*49.f;}
    static constexpr S32 friendRows=6,letterRows=4,setupRows=6;
    static constexpr F32 SlideFrom=PaperLeft+236.f,SlideTo=PaperRight-62.f;

    Plug& plug(S32 line,S32 side) {return mPlug[2*line+side];}
    const Plug& plug(S32 line,S32 side) const {return mPlug[2*line+side];}
    S32 lineAt(S32 jack) const
    {
        for(const auto& p:mPlug)if(!p.held && p.goal()==jack && jack!=idle)return p.line;
        return idle;
    }
    bool wiring() const {return mDrag>=Lamp && mDrag<=Friend3 || mDrag>=Plug1 && mDrag<=Plug6;}
    bool dialling() const {return mDrag>=Digit1 && mDrag<=Digit10;}
    void hint(const std::string& words){mHint=words;mHintEnd=mNow+3.2;}
    void stopVoice(){if(mVoice){mRun("speak",true);playSignature("hang");}mVoice=false;}
    void startVoice()
    {
        auto* voice=LLVoiceClient::getInstance();
        mVoice=mRun("speak",false);
        if(mVoice && voice && voice->voiceEnabled())playSignature("lift");
    }
    void cancelDrag();
    bool permitted(S32 index) const;
    bool launchTool(S32 index);
    void showConversations()
    {
        auto* opened=LLFloaterReg::showInstance("im_container",LLSD(),true);
        if(auto* chats=dynamic_cast<LLFloaterIMContainer*>(opened))chats->showAeloList(false);
    }
    void loadPresets();
    void savePresets() const;
    // Cords.
    void send(Plug& p,S32 jack,F32 wait,bool quiet);
    void settle(F32 step=.06f,bool quiet=false);
    void letGo(S32 line);
    void letGoAll();
    S32 nearest(S32 x,S32 y) const;
    S32 spareLine() const;
    void beginCord();
    void dropCord(S32 x,S32 y);
    void joined(S32 line);
    void stepPlugs(F32 dt);
    std::string nameOf(S32 jack) const {return jack<0?std::string():jack<Tools?std::string(strips[jack]):mRows[jack-Tools].who;}
    void light(S32 jack,F32 seconds) {if(jack>=0 && jack<Jacks)mLitUntil[jack]=llmax(mLitUntil[jack],mNow+seconds);}
    bool connectPair(const Direct& pair);
    void line(S32 number);
    // Friends.
    const Caller* calling(const LLUUID& id) const;
    void answer(S32 row);
    void write(Note note);
    void clearTicket(bool heard=true);
    void actTicket();
    void refreshFriends();
    void refreshCalls();
    void refreshTape();
    void bringIn(const Friend& who);
    void turnRows(S32 by);
    S32 rowOf(const LLUUID& id) const
    {
        for(S32 i=0;i<Rows;++i)if(mRows[i].id==id && id.notNull())return i;
        return idle;
    }
    // The dial.
    static F32 windOf(S32 digit) {return ((digit+1)*30.f+22.f)*DEG_TO_RAD;}
    static F32 windTime(S32 digit) {return .28f+.035f*digit;}
    F32 angleAt(S32 x,S32 y) const {return std::atan2((y-Y(638.f))/.565f,x-X(300.f));}
    void windUp(S32 digit);
    void dialTurn(S32 x,S32 y);
    void dialled(S32 digit);
    void stepDial(F32 dt);
    // The directory.
    void open(Sheet sheet);
    S32 pages() const;
    const Friend* friendAt(S32 n) const
    {
        const S32 i=mPage*friendRows+n;
        return n<friendRows && i<S32(mFriends.size())?&mFriends[i]:nullptr;
    }
    const Message* letterAt(S32 n) const
    {
        const S32 i=mPage*letterRows+n;
        return n<letterRows && i<S32(mTape.size())?&mTape[i]:nullptr;
    }
    bool chosen(const LLUUID& id) const {return std::find(mChosen.begin(),mChosen.end(),id)!=mChosen.end();}
    bool heardIn(const LLUUID& id) const
    {
        auto* voice=LLVoiceClient::getInstance();
        return available(id) && voice && voice->isParticipant(id);
    }
    void gain(S32 row,F32 value)
    {
        const auto* who=friendAt(row);
        if(mSheet==Sheet::Friends && who && !hideNames() && heardIn(who->id))
            LLVoiceClient::getInstance()->setUserVolume(who->id,llclamp(value,0.f,1.f));
    }
    F32 gainAt(S32 x) const {return unit((x-PX(SlideFrom))/llmax(1.f,PX(SlideTo)-PX(SlideFrom)));}
    void pick(S32 row);
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=0;--i)if(!mBox[i].isEmpty() && mBox[i].pointInRect(x,y))return i;
        return idle;
    }
    // The case is solid: nothing behind it is touched through the wood.
    bool onCase(S32 x,S32 y) const {return y<Y(250.f) && std::abs(x-X(836.f))<u(406.f);}
    void activate(S32 id);
    void layout();
    void layoutTop();
    void layoutSheet();
    void rest(const LLCoordGL& mouse,bool covered,bool focused,F64 now,F32 dt);
    void refresh();
    void awaken(F32 dt);
    // How it is painted: in llaeloswitchboardpanels.inc.
    void say(const std::string& words,F32 x,F32 y,F32 width,F32 px,const LLColor4& color,Face face=Face::Bold,
             LLFontGL::HAlign align=LLFontGL::HCENTER,F32 turn=0.f,F32 squash=1.f) const;
    void fill(F32 x,F32 y,F32 w,F32 h,const LLColor4& color);
    void paper(F32 x,F32 y,F32 w,F32 h,F32 seen);
    void halo(F32 x,F32 y,F32 r,const LLColor4& color,F32 strength,F32 squash=1.f);
    void bulbs(const Bulb* first,S32 count,F32 seen=1.f);
    void drawBoard();
    void drawDial();
    void drawPhone();
    void drawCords();
    void drawSigns();
    void drawTicket();
    void drawSheet();
    void drawHint();
    void tape(const LLRect& r,const std::string& words,F32 heat,F32 seen,bool on=true);
public:
    Hud(const LLPanel::Params& p,Launch launch):SignaturePanel(p),mRun(std::move(launch))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            mButton[i]=headerHitControl(*this,i>=Row?keys[i-Row].name:labels[i],[this,i]{activate(i);},false);
            mButton[i]->setVisible(false);
        }
        for(S32 i=0;i<Tools;++i)
            mButton[Lamp+i]->setToolTip(std::string(labels[Lamp+i])+" · click to open, drag to another lamp or a friend to connect");
        for(S32 i:{S32(Talk),S32(Handset)})
        {
            mButton[i]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){startVoice();});
            mButton[i]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        }
        for(auto& s:mLamp)s=Spring{16.f,.8f};
        for(auto& s:mPress)s=Spring{30.f,.45f};
        for(auto& s:mKey)s=Spring{26.f,.5f};
        for(auto& s:mButtonIn)s=Spring{32.f,.5f};
        for(auto& s:mCap)s=Spring{16.f,.8f};
        for(S32 i=0;i<S32(mPlug.size());++i){mPlug[i].line=i/2;mPlug[i].side=i%2;}
        mLift.put(Gone);
    }
    void sleep() override;
    void settings() override{open(mSheet==Sheet::Setup?Sheet::None:Sheet::Setup);}
    bool overlayOpen() const override{return mSheet!=Sheet::None;}
    S32 height() const override{return llmax(0,ll_round(Y(240.f)))+4;}
    LLRect voiceBox() const override {return mSigns<.06f && !overlayOpen()?LLRect():mBox[Talk];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return overlayOpen() || mSigns<.06f?LLRect():mLauncher;}
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    void drawDirectory(const LLRect& box,const std::string& title) override;
    LLRect directoryPlace(S32 span,S32 tall) const override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override
    {
        if(code==KEY_TAB)mTabbed=true;
        return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);
    }
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    bool handleDragAndDrop(S32 x,S32 y,MASK mask,bool drop,EDragAndDropType type,void* cargo,EAcceptance* accept,std::string& tip) override;
    void onMouseCaptureLost() override {cancelDrag();LLPanel::onMouseCaptureLost();}
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void draw() override;
};

void Hud::sleep()
{
    cancelDrag();stopVoice();
    mFriends.clear();mCalls.clear();mKnown.clear();mTape.clear();mChosen.clear();mMark=Message{};
    for(auto& row:mRows)row=Friend{};
    for(auto& w:mWire)w=Wire{};
    for(auto& p:mPlug){p.at=p.to=idle;p.moving=p.held=p.in=p.tell=false;p.rung=true;p.cord.drop();}
    mPhoneCord.drop();
    mSlipNote=Note{};mSlip.put(0.f);mOpening.put(0.f);mPhone.put(0.f);mNeedle.put(0.f);
    for(auto& s:mLamp)s.put(0.f);
    for(auto& s:mPress)s.put(0.f);
    for(auto& s:mKey)s.put(0.f);
    for(auto& s:mButtonIn)s.put(0.f);
    for(auto& s:mCap)s.put(0.f);
    mLitUntil.fill(0.);mRail.fill(0.f);mRailFlash.fill(0.f);
    mSheet=Sheet::None;mUser.setNull();mPrivate=true;mCanPut=false;
    mWheel=Wheel::Still;mDigit=mShown=mChange=idle;mWound=mShownFor=0.f;
    mNow=mRefresh=mLook=mScanAt=mHintEnd=mCue=mStirred=mIdle=mCallAt=0.;
    mPower=mSince=mClock=mLevel=0.f;mTest=-1.f;mFlip=1.f;mTested=mWoken=false;
    mOnline=mUnread=mPage=0;mPeople=-1;mShownPlace.clear();mNextPlace.clear();
    std::fill_n(mOpen,Tools,false);
    if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
}

// Only what is in the fixed lists above is kept. Who you talked to and what
// they wrote never leaves the session.
void Hud::loadPresets()
{
    mMix=starter;mBuzz=mSave=true;
    const LLSD saved=gSavedPerAccountSettings.getLLSD(presetKey);
    const LLSD& mix=saved["keys"];
    if(mix.isArray() && (mix.size()==5 || mix.size()==Digits))
    {
        Preset parsed;parsed.fill(idle);
        bool valid=true;
        for(S32 slot=0;slot<S32(mix.size());++slot)
        {
            const std::string name=mix[slot].asString();
            if(name.empty())continue;
            S32 index=0;
            while(index<S32(std::size(keys)) && name!=keys[index].id)++index;
            if(index==S32(std::size(keys))){valid=false;break;}
            parsed[slot]=index;
        }
        if(valid)mMix=parsed;
    }
    if(saved.has("ring"))mBuzz=saved["ring"].asBoolean();
    if(saved.has("keep"))mSave=saved["keep"].asBoolean();
    for(S32 i=0;i<3;++i){mWire[i]=Wire{};mWire[i].saved=factory[i];mWire[i].order=3-i;}
    mStamp=3;
    const LLSD& lines=saved["lines"];
    if(mSave && lines.isArray() && lines.size()==3)for(S32 i=0;i<3;++i)
    {
        if(!lines[i].isArray())continue;
        if(lines[i].size()!=2){mWire[i].saved=loose;continue;}
        Direct pair{};
        for(S32 j=0;j<2;++j)
            while(pair[j]<Tools && lines[i][j].asString()!=keys[wheel[pair[j]]].id)++pair[j];
        if(pair[0]<Tools && pair[1]<Tools && pair[0]!=pair[1])mWire[i].saved=pair;
    }
}

void Hud::savePresets() const
{
    if(mUser.isNull() || mUser!=gAgentID)return;
    LLSD saved;
    for(const S32 i:mMix)saved["keys"].append(i==idle?std::string():std::string(keys[i].id));
    for(const auto& wire:mWire)
    {
        LLSD row=LLSD::emptyArray();
        if(wire.saved!=loose)for(S32 i:wire.saved)row.append(keys[wheel[i]].id);
        saved["lines"].append(row);
    }
    saved["ring"]=mBuzz;saved["keep"]=mSave;
    gSavedPerAccountSettings.setLLSD(presetKey,saved);
}

bool Hud::permitted(S32 index) const
{
    if((index==0 || index==1 || index==11) && AurexaRLV::blocked("showinv"))return false;
    if(index==10 && hideNames())return false;
    if(index==11 && AurexaRLV::blocked("showloc"))return false;
    return true;
}

bool Hud::launchTool(S32 index)
{
    if(index<0 || !permitted(index)){hint("This tool is unavailable");return false;}
    if(index==4){showConversations();return true;}
    if(index==10){LLFloaterReg::showInstance("people",LLSD(),true);return true;}
    if(mRun(keys[index].id,false))return true;
    hint("This tool is unavailable");
    return false;
}

// ---- cords ----
void Hud::send(Plug& p,S32 jack,F32 wait,bool quiet)
{
    p.held=false;p.fx=p.x;p.fy=p.y;p.to=jack;p.moving=true;p.t=-wait;p.rung=false;p.quiet=quiet;
    p.d=!mMotion?.001f:jack==idle?.33f:.30f;
    if(!mMotion)p.t=0.f;
}

// Every plug goes where its line wants it. A jack takes one plug, so what you
// did last comes first and an older cord hangs down until the jack is free.
void Hud::settle(F32 step,bool quiet)
{
    std::array<S32,3> order={0,1,2};
    std::stable_sort(order.begin(),order.end(),[this](S32 a,S32 b)
    {
        return mWire[a].busy()!=mWire[b].busy()?mWire[a].busy():mWire[a].order>mWire[b].order;
    });
    std::array<bool,Jacks> taken{};
    std::array<Direct,3> want{};
    if(mHeld!=idle && mKeep!=idle)taken[mKeep]=true;
    for(S32 l:order)
    {
        want[l]=loose;
        if(mHeld!=idle && mPlug[mHeld].line==l){want[l][1-mPlug[mHeld].side]=mKeep;continue;}
        const auto& ends=mWire[l].ends();
        if((ends[0]!=idle && taken[ends[0]]) || (ends[1]!=idle && taken[ends[1]]))continue;
        for(S32 side=0;side<2;++side)if(ends[side]!=idle)taken[ends[side]]=true;
        want[l]=ends;
    }
    F32 wait=0.f;
    for(auto& p:mPlug)
    {
        const S32 to=want[p.line][p.side];
        if(p.held || p.goal()==to)continue;
        send(p,to,wait,quiet || (to==idle && wait>0.f));
        wait+=step;
    }
}

// What lay in the jacks for a moment goes, and a saved pair returns.
void Hud::letGo(S32 l)
{
    if(!mWire[l].busy())return;
    mWire[l].temp=loose;mWire[l].until=0.;
    settle();
}
void Hud::letGoAll()
{
    if(mSlipNote.kind!=Slip::None)clearTicket(false);
    bool any=false;
    for(auto& w:mWire)if(w.busy()){w.temp=loose;w.until=0.;any=true;}
    if(any){settle(.085f,true);playSignature("unplug");return;}
    any=std::any_of(mWire.begin(),mWire.end(),[](const Wire& w){return w.saved!=loose;});
    if(any)
    {
        for(S32 i=0;i<3;++i){mPut[i]=mWire[i].saved;mWire[i].saved=loose;}
        mCanPut=true;hint("All cords down. Right-click again to put them back");
        playSignature("clear");
    }
    else if(mCanPut)
    {
        for(S32 i=0;i<3;++i)mWire[i].saved=mPut[i];
        mCanPut=false;hint("Your cords are back");
    }
    else return;
    settle(.085f,any);savePresets();
}

S32 Hud::nearest(S32 x,S32 y) const
{
    S32 found=idle;
    F32 best=30.f*mK;
    for(S32 j=0;j<Jacks;++j)
    {
        const bool tool=j<Tools;
        const F32 jx=tool?X(column(j)):X(1362.f),jy=tool?Y(489.f):Y(shelf(j-Tools));
        if(!tool && mRows[j-Tools].id.isNull())continue;
        // The whole row of a friend counts, up to the end of the name.
        const F32 d=tool?llmin(std::hypot(x-jx,y-jy),std::hypot(x-jx,y-Y(400.f))+4.f*mK):
            std::hypot(llmax(0.f,llmax(jx-x,x-X(1552.f))),F32(y)-jy);
        if(d<best){best=d;found=j;}
    }
    return found;
}

// A line with nothing on it, else one that only holds a saved pair.
S32 Hud::spareLine() const
{
    for(S32 l=2;l>=0;--l)if(mWire[l].ends()==loose)return l;
    for(S32 l=2;l>=0;--l)if(!mWire[l].busy())return l;
    return 2;
}

void Hud::beginCord()
{
    mPulling=true;mFromPlug=mDrag>=Plug1;mWasIn=false;
    if(mFromPlug)
    {
        mHeld=mDrag-Plug1;
        auto& p=mPlug[mHeld];
        mWasIn=p.goal()!=idle;
        mKeep=plug(p.line,1-p.side).goal();
    }
    else
    {
        const S32 jack=mDrag,mine=lineAt(jack);
        S32 l=spareLine();
        if(mWire[l].ends()!=loose && mine!=idle)l=mine;
        const S32 side=plug(l,1).goal()==jack?0:1;
        mHeld=2*l+side;mKeep=jack;
    }
    auto& p=mPlug[mHeld];
    p.held=true;p.moving=false;p.at=idle;
    playSignature("pull");
    settle(0.f);
    hint(mKeep==idle?"Drop it on any lamp or friend":"Drop it on another lamp or a friend to connect them");
}

void Hud::dropCord(S32 x,S32 y)
{
    const S32 to=nearest(x,y),keep=mKeep,held=mHeld;
    auto& p=mPlug[held];
    const S32 l=p.line,side=p.side;
    const bool fromPlug=mFromPlug,wasIn=mWasIn;
    mHintEnd=0.;
    p.held=false;p.fx=p.x;p.fy=p.y;mHeld=mKeep=idle;
    auto& wire=mWire[l];
    const auto withdraw=[&]
    {
        // p hangs in the air: it runs home, or back into its jack.
        p.at=idle;send(p,idle,0.f,false);settle(.05f,true);
    };
    if(to==idle || to==keep)
    {
        if(fromPlug && wasIn)
        {
            if(wire.busy()){if(mSlipNote.lines>>l&1)clearTicket(false);wire.temp=loose;}
            else {wire.saved=loose;savePresets();hint(llformat("Line %d is free",l+1));}
        }
        return withdraw();
    }
    if(to>=Tools && (!canPatch() || !available(mRows[to-Tools].id)))
    {
        hint("This friend is unavailable");return withdraw();
    }
    Direct pair;
    pair[side]=to;pair[1-side]=keep;
    if(keep==idle)
    {
        // One end only. With a friend that is a call, with a tool it waits.
        wire.temp=pair;wire.until=0.;send(p,to,0.f,false);settle(.05f);
        if(to>=Tools)answer(to-Tools);
        else hint(std::string("One end is in ")+strips[to]+". Now drag the other plug");
        return;
    }
    const bool friends=to>=Tools && keep>=Tools;
    if(to<Tools && keep<Tools)
    {
        wire.temp=loose;wire.saved=pair;wire.order=++mStamp;mCanPut=false;
        savePresets();
    }
    else
    {
        // A friend who is already on a line with others brings the next one in.
        if(friends && lineAt(to)!=idle && lineAt(to)!=l)pair[side]=idle;
        else if(const S32 other=lineAt(to);other!=idle && other!=l && mWire[other].busy())mWire[other].temp=loose;
        wire.temp=pair;wire.until=0.;
    }
    if(pair[side]==idle)
    {
        const S32 other=lineAt(to);
        withdraw();
        auto note=mSlipNote;
        if(note.kind!=Slip::Group){note=Note{};note.group.push_back(mRows[to-Tools].id);}
        note.group.push_back(mRows[keep-Tools].id);
        note.lines|=1<<l|1<<other;
        note.kind=Slip::Group;
        mSlipNote=note;
        return joined(l);
    }
    send(p,to,0.f,false);p.tell=true;
    settle(.05f,true);
}

// Both ends are in. Say what that means, and wait for a yes where something
// goes to somebody else.
void Hud::joined(S32 l)
{
    const Direct ends=mWire[l].ends();
    for(S32 j:ends)light(j,3.f);
    if(ends[0]<Tools && ends[1]<Tools && ends[0]!=idle && ends[1]!=idle)
    {
        hint(llformat("%s + %s. The %s button opens both",strips[ends[0]],strips[ends[1]],colours[l]));
        return;
    }
    Note note;
    note.lines=1<<l;
    if(mSlipNote.kind==Slip::Group && (mSlipNote.lines>>l&1) || (ends[0]>=Tools && ends[1]>=Tools))
    {
        if(mSlipNote.kind==Slip::Group && (mSlipNote.lines>>l&1))note=mSlipNote;
        else for(S32 j:ends)note.group.push_back(mRows[j-Tools].id);
        std::sort(note.group.begin(),note.group.end());
        note.group.erase(std::unique(note.group.begin(),note.group.end()),note.group.end());
        std::vector<std::string> names;
        for(const auto& id:note.group)for(const auto& who:mFriends)if(who.id==id)names.push_back(who.who);
        note.kind=Slip::Group;note.head="GROUP CALL";note.action="Open chat";
        note.name.clear();
        for(size_t i=0;i<names.size();++i)note.name+=(i?i+1==names.size()?" and ":", ":"")+names[i];
        note.text={"You put them","through. One chat","for all of you."};
        playSignature("party");
        return write(note);
    }
    const S32 seat=llmax(ends[0],ends[1])-Tools,tool=llmin(ends[0],ends[1]);
    if(seat<0 || tool<0)return;
    const auto& who=mRows[seat];
    if(!permitted(wheel[tool]))
    {
        hint("This tool is unavailable");return letGo(l);
    }
    note.who=who.id;note.tool=tool;note.head=llformat("LINE %d",l+1);note.action="Open";
    switch(tool)
    {
        case Items: note.kind=Slip::Give;note.name="Give to "+who.who;note.text={"Drop an item","on this ticket, or","click to choose."};note.action="Choose";break;
        case Photo: note.kind=Slip::Photos;note.name="Photos with "+who.who;note.text={"Take pictures","together in one","photo session."};break;
        case Places: note.kind=Slip::Teleport;note.name="Bring "+who.who+" here";note.text={"Send a teleport","to where you","stand now?"};note.action="Send it";break;
        case People: note.kind=Slip::About;note.name=who.who;note.text={"Their profile,","picks and groups.",""};break;
        default: note.kind=Slip::Beside;note.name=who.who+" · "+strips[tool];note.text={labels[Lamp+tool],"opens beside","your chat."};break;
    }
    write(note);
}

void Hud::stepPlugs(F32 dt)
{
    for(auto& p:mPlug)
    {
        const LLVector2 home=hole(p);
        if(p.held)
        {
            const F32 f=mMotion?llmin(1.f,30.f*dt):1.f;
            p.x+=(mMouseX-p.x)*f;p.y+=(mMouseY-p.y)*f;
        }
        else if(p.moving)
        {
            p.t+=dt;
            const F32 t=unit(p.t/p.d);
            const LLVector2 to=p.to==idle?home:socket(p.to);
            if(!mMotion || p.t>0.f)
            {
                const F32 e=!mMotion?1.f:p.to==idle?t*t:smooth(t);
                p.x=mixed(p.fx,to.mV[VX],e);p.y=mixed(p.fy,to.mV[VY],e)+(p.to==idle || !mMotion?0.f:std::sin(F_PI*t)*u(34.f));
            }
            if(!p.rung && p.t>=(p.to==idle || !mMotion?0.f:.12f))
            {
                p.rung=true;
                if(!p.quiet)playSignature(p.to==idle?"unplug":"patch");
            }
            if(t>=1.f || (!mMotion && p.t>=0.f))
            {
                p.at=p.to;p.moving=false;
                if(p.at!=idle){p.cord.kick(u(1.6f));mPress[p.at].v+=5.f;}
                if(p.tell && p.at!=idle){p.tell=false;joined(p.line);}
                p.tell=false;
            }
        }
        if(!p.held && !p.moving)
        {
            const LLVector2 at=p.at==idle?home:socket(p.at);
            p.x=at.mV[VX];p.y=at.mV[VY];
        }
        p.in=!p.held && (p.moving?p.to!=idle && p.t/p.d>.86f:p.at!=idle);
        if(p.rests())p.cord.drop();
        else p.cord.step(dt,p.x,p.y-u(p.in?6.5f:30.f),home.mV[VX],home.mV[VY]-u(17.f),mK,mMotion);
    }
    const F32 q=mPhone.x,x=X(1384.f),y=Y(648.f)+u(26.f*q),turn=.10f*q,reach=u(164.f*.455f);
    mPhoneCord.step(dt,x+std::cos(turn)*reach,y+std::sin(turn)*reach-u(3.f),X(1602.f),Y(716.f),mK,mMotion);
}

// ---- lines ----
bool Hud::connectPair(const Direct& pair)
{
    // Both ends are checked before either one opens.
    for(S32 i:pair)
        if(i<0 || i>=Tools || !permitted(wheel[i]) || !LLFloaterReg::isRegistered(targets[i]))
        {
            hint("A tool on this line is unavailable");
            return false;
        }
    for(S32 i:pair)LLFloaterReg::showInstance(targets[i],LLSD(),true);
    mScanAt=0.;
    return true;
}

// The button and the key do the same: both tools open, or both close.
void Hud::line(S32 number)
{
    mButtonIn[number].v+=22.f;
    const auto& wire=mWire[number];
    if(wire.busy())
    {
        const Direct ends=wire.temp;
        playSignature("lever");
        if(ends[0]!=idle && ends[1]!=idle)joined(number);
        return;
    }
    if(wire.saved==loose)
    {
        playSignature("press");
        return hint(llformat("Line %d is free. Drag from one lamp to another",number+1));
    }
    const Direct pair=wire.saved;
    playSignature("lever");
    for(S32 side=0;side<2;++side)plug(number,side).cord.kick(u(2.2f));
    if(mOpen[pair[0]] && mOpen[pair[1]])
    {
        for(S32 i:pair)LLFloaterReg::hideInstance(targets[i]);
        mScanAt=0.;
        return;
    }
    if(!connectPair(pair))return;
    playSignature("select",pair[0]);
}

// ---- friends ----
const Caller* Hud::calling(const LLUUID& id) const
{
    if(id.isNull())return nullptr;
    for(const auto& c:mCalls)if(c.from.id==id)
    {
        const auto known=mKnown.find(id);
        return known==mKnown.end() || c.count>known->second.heard?&c:nullptr;
    }
    return nullptr;
}

// Three lines of typing that fit on the ticket.
std::array<std::string,3> typed(const std::string& words)
{
    constexpr size_t wide=16;
    std::array<std::string,3> out;
    LLWString left=utf8str_to_wstring(words);
    for(S32 i=0;i<3 && !left.empty();++i)
    {
        size_t cut=left.size();
        if(cut>wide)
        {
            cut=left.rfind(' ',wide);
            if(cut==LLWString::npos || cut<6)cut=wide;
        }
        LLWString row=left.substr(0,cut);
        while(cut<left.size() && left[cut]==' ')++cut;
        left=left.substr(cut);
        if(i==2 && !left.empty())
        {
            if(row.size()>wide-1)row.resize(wide-1);
            row+=LLWString(1,0x2026);
        }
        out[i]=wstring_to_utf8str(row);
    }
    return out;
}

// You go through to them: their message on a ticket, or a chat if they are quiet.
void Hud::answer(S32 row)
{
    const Friend who=mRows[row];
    if(who.id.isNull())return;
    if(!canPatch() || !available(who.id))return hint("This friend is unavailable");
    const S32 jack=Tools+row;
    light(jack,6.f);
    S32 l=lineAt(jack);
    if(l==idle)
    {
        l=spareLine();
        mWire[l].temp={idle,jack};
        settle(.05f);
    }
    else playSignature("press");
    if(mWire[l].busy() && (mWire[l].temp[0]==idle || mWire[l].temp[1]==idle))mWire[l].until=0.;
    if(const auto* call=calling(who.id))
    {
        Note note;
        note.kind=Slip::Call;note.who=who.id;note.session=call->session;note.lines=mWire[l].busy()?1<<l:0;
        note.head=call->count>1?llformat("%d MESSAGES",call->count):std::string("INCOMING");
        note.name=who.who;note.text=typed(call->text);note.action="Reply";
        mKnown[who.id].heard=call->count;
        write(note);
        return;
    }
    LLAvatarActions::startIM(who.id);
    if(mWire[l].busy())mWire[l].until=mNow+3.5;
}

void Hud::write(Note note)
{
    // One ticket at a time. The one before it takes its cords along.
    const S32 before=mSlipNote.kind==Slip::None?0:mSlipNote.lines&~note.lines;
    for(S32 l=0;l<3;++l)if(before>>l&1)mWire[l].temp=loose;
    if(before)settle(.05f,true);
    mSlipNote=std::move(note);
    if(mMotion && mSlip.to<.5f)mSlip.put(0.f);
    mSlip.to=1.f;
    if(mSlipNote.kind!=Slip::Group)playSignature("open");
    mButton[Ticket]->setToolTip(mSlipNote.action+" · "+mSlipNote.name);
}

void Hud::clearTicket(bool heard)
{
    if(mSlipNote.kind==Slip::None || mSlip.to<.5f)return;
    mSlip.to=0.f;
    if(!mMotion)mSlip.put(0.f);
    if(heard)playSignature("close");
    for(S32 l=0;l<3;++l)if((mSlipNote.lines>>l&1) && mWire[l].busy())mWire[l].until=mNow+(heard?.35:.01);
}

void Hud::actTicket()
{
    const Note note=mSlipNote;
    if(note.kind==Slip::None || mSlip.to<.5f)return;
    const bool one=note.kind!=Slip::Group;
    if(!canPatch() || (one && !available(note.who))){hint("This friend is unavailable");return clearTicket();}
    clearTicket(false);
    for(S32 l=0;l<3;++l)if((note.lines>>l&1) && mWire[l].busy())mWire[l].until=mNow+1.8;
    playSignature("press");
    switch(note.kind)
    {
        case Slip::Call:
            if(LLIMModel::instanceExists() && LLIMModel::instance().findIMSession(note.session))
            {
                if(auto* chat=LLFloaterIMSession::show(note.session))chat->setFocus(true);
            }
            else LLAvatarActions::startIM(note.who);
            break;
        case Slip::Teleport:
            if(AurexaRLV::blocked("showloc") || !LLAvatarActions::canOfferTeleport(note.who))hint("They cannot be brought here");
            else LLAvatarActions::offerTeleport(note.who);
            break;
        case Slip::Give: LLAvatarActions::share(note.who);break;
        case Slip::Photos: launchTool(8);break;
        case Slip::About: LLAvatarActions::showProfile(note.who);break;
        case Slip::Beside: if(launchTool(wheel[note.tool]))LLAvatarActions::startIM(note.who);break;
        case Slip::Group:
        {
            uuid_vec_t ids;
            for(const auto& id:note.group)if(available(id))ids.push_back(id);
            if(ids.size()<2)hint("A friend went offline");
            else LLAvatarActions::startConference(ids);
            break;
        }
        default:break;
    }
}

// Somebody you were not looking at comes to a jack nobody uses.
void Hud::bringIn(const Friend& who)
{
    if(rowOf(who.id)!=idle)return;
    for(bool strict:{true,false})for(S32 i=Rows-1;i>=0;--i)
    {
        if(lineAt(Tools+i)!=idle || (strict && calling(mRows[i].id)))continue;
        mRows[i]=who;return;
    }
}

void Hud::turnRows(S32 by)
{
    if(mFriends.size()<=Rows)return;
    // The rows with a cord keep still while the others move on.
    std::vector<S32> open_;
    for(S32 i=0;i<Rows;++i)if(lineAt(Tools+i)==idle)open_.push_back(i);
    if(open_.empty())return hint("Pull a cord first");
    std::vector<Friend> rest;
    S32 at=0;
    const LLUUID first=mRows[open_.front()].id;
    for(const auto& who:mFriends)
    {
        const S32 row=rowOf(who.id);
        if(row!=idle && lineAt(Tools+row)!=idle)continue;
        if(who.id==first)at=S32(rest.size());
        rest.push_back(who);
    }
    const S32 n=S32(rest.size()),seats=S32(open_.size());
    if(n<=seats)return;
    at=((at+by*seats)%n+n)%n;
    for(S32 i=0;i<seats;++i)mRows[open_[i]]=rest[(at+i)%n];
    playSignature("press");
}

void Hud::refreshFriends()
{
    const S32 before=mOnline;
    mFriends.clear();
    if(canPatch())
    {
        LLAvatarTracker::buddy_map_t buddies;
        LLAvatarTracker::instance().copyBuddyList(buddies);
        for(const auto& [id,buddy]:buddies)
        {
            if(!buddy || !buddy->isOnline() || LLMuteList::getInstance()->isMuted(id))continue;
            LLAvatarName name;
            if(LLAvatarNameCache::get(id,&name))
                mFriends.push_back({id,AeloFramePolicy::systemDisplay(name.getDisplayName())});
        }
        std::stable_sort(mFriends.begin(),mFriends.end(),[](const Friend& a,const Friend& b){return a.who<b.who;});
    }
    mOnline=llmin(Bulbs,S32(mFriends.size()));
    // The lamp of whoever came or went blinks.
    if(before!=mOnline && mWoken)mRailFlash[llclamp(llmax(before,mOnline)-1,0,Bulbs-1)]=1.f;
    const auto here=[this](const LLUUID& id){return std::any_of(mFriends.begin(),mFriends.end(),[&](const Friend& f){return f.id==id;});};
    std::erase_if(mChosen,[&](const LLUUID& id){return !here(id);});
    bool moved=false;
    for(S32 i=0;i<Rows;++i)
    {
        if(mRows[i].id.isNull() || here(mRows[i].id))continue;
        if(mDrag==Friend1+i || mKeep==Tools+i)cancelDrag();
        for(auto& w:mWire)if(w.temp[0]==Tools+i || w.temp[1]==Tools+i){w.temp=loose;w.until=0.;moved=true;}
        mRows[i]=Friend{};
    }
    if(moved)settle();
    if(mSlipNote.kind!=Slip::None && mSlip.to>.5f)
    {
        const auto& g=mSlipNote.group;
        if(mSlipNote.kind==Slip::Group?std::any_of(g.begin(),g.end(),[&](const LLUUID& id){return !here(id);}):!here(mSlipNote.who))
        {
            clearTicket();hint("Your friend went offline");
        }
    }
    for(S32 i=0;i<Rows;++i)
    {
        if(mRows[i].id.notNull()){for(const auto& f:mFriends)if(f.id==mRows[i].id)mRows[i].who=f.who;}
        else for(const auto& f:mFriends)if(rowOf(f.id)==idle){mRows[i]=f;break;}
    }
    mPage=llclamp(mPage,0,llmax(0,pages()-1));
}

void Hud::refreshCalls()
{
    mCalls.clear();
    if(mPrivate || !LLIMModel::instanceExists())return;
    for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
    {
        if(id.isNull() || !session || !session->isP2PSessionType() || session->mParticipantUnreadMessageCount<1)continue;
        const auto& peer=session->mOtherParticipantID;
        if(!allowsPictureNotice(0,peer))continue;
        const auto who=std::find_if(mFriends.begin(),mFriends.end(),[&](const Friend& f){return f.id==peer;});
        if(who==mFriends.end())continue;
        S32 scanned=0;
        for(const auto& msg:session->mMsgs)
        {
            if(++scanned>48)break;
            if(msg["is_history"].asBoolean() || msg["is_region_msg"].asBoolean() || msg["from_id"].asUUID()!=peer)continue;
            mCalls.push_back({*who,id,plain(msg["message"].asString()),session->mParticipantUnreadMessageCount});
            break;
        }
    }
    std::erase_if(mKnown,[this](const auto& known)
    {
        return std::none_of(mCalls.begin(),mCalls.end(),[&](const Caller& c){return c.from.id==known.first;});
    });
    bool ring=false;
    for(const auto& c:mCalls)
    {
        auto& known=mKnown[c.from.id];
        known.heard=llmin(known.heard,c.count);known.rung=llmin(known.rung,c.count);
        // They write on while you read: the ticket keeps up with them.
        if(mSlipNote.kind==Slip::Call && mSlip.to>.5f && mSlipNote.who==c.from.id)
        {
            if(c.count>known.heard)mSlipNote.text=typed(c.text);
            known.heard=known.rung=c.count;
        }
        if(c.count<=known.rung)continue;
        known.rung=c.count;ring=true;
        bringIn(c.from);
    }
    if(!ring)return;
    mCallAt=mNow;mAgain=1;
    if(mBuzz)playSignature("call");
}

void Hud::refreshTape()
{
    if(mPrivate || !LLIMModel::instanceExists()){mTape.clear();mMark=Message{};return;}
    std::vector<Message> latest;
    for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
    {
        if(id.isNull() || !session || !session->isP2PSessionType())continue;
        const auto& peer=session->mOtherParticipantID;
        if(peer.isNull() || peer==gAgentID || LLMuteList::getInstance()->isMuted(peer) || !allowsPictureNotice(0,peer))continue;
        S32 scanned=0;
        for(const auto& msg:session->mMsgs)
        {
            if(++scanned>48)break;
            if(msg["is_history"].asBoolean() || msg["is_region_msg"].asBoolean() || msg["from_id"].asUUID()!=peer)continue;
            Message item;
            item.index=msg["index"].asInteger();
            item.session=id;
            item.stamp=msg["timestamp"].asInteger();
            item.who=AeloFramePolicy::systemDisplay(msg["from"].asString());
            item.text=plain(msg["message"].asString());
            item.time=msg["time"].asString();
            if(item.time.size()>5)item.time=item.time.substr(item.time.size()-5);
            if(!item.text.empty())latest.push_back(std::move(item));
        }
    }
    std::stable_sort(latest.begin(),latest.end(),[](const Message& a,const Message& b){return a.stamp>b.stamp;});
    if(latest.size()>48)latest.resize(48);
    // The one with a bookmark stays on top.
    const auto marked=std::find_if(latest.begin(),latest.end(),[this](const Message& m){return m.matches(mMark);});
    if(marked==latest.end())mMark=Message{};
    else std::rotate(latest.begin(),marked,marked+1);
    mTape.swap(latest);
    mPage=llclamp(mPage,0,llmax(0,pages()-1));
}

// ---- the dial ----
void Hud::windUp(S32 digit)
{
    if(mWheel==Wheel::Winding)return;
    mDigit=mShown=digit;mShownFor=1.6f;
    playSignature("wind");
    if(!mMotion){mWound=0.f;return dialled(digit);}
    mWheel=Wheel::Winding;mDialT=0.f;mWound=0.f;
}
void Hud::dialTurn(S32 x,S32 y)
{
    const F32 a=angleAt(x,y),turned=std::remainder(mLastAngle-a,F_TWO_PI);
    mLastAngle=a;
    if(!mPulling && std::abs(x-mGrabX)+std::abs(y-mGrabY)<=5)return;
    if(!mPulling){mPulling=true;playSignature("wind");}
    const S32 before=S32(mWound*2.1f);
    mWound=llclamp(mWound+turned,0.f,windOf(mDrag-Digit1));
    if(before!=S32(mWound*2.1f) && mNow>mCue){playSignature("focus");mCue=mNow+.085;}
}
void Hud::dialled(S32 digit)
{
    if(mMotion)playSignature("dial");
    const S32 tool=mMix[digit];
    if(tool==idle)return hint(llformat("Number %d is free. Click the middle of the dial to set it",(digit+1)%10));
    if(!launchTool(tool))return;
    for(S32 i=0;i<Tools;++i)if(wheel[i]==tool){light(i,2.6f);mPress[i].v+=12.f;playSignature("select",i);return;}
}
void Hud::stepDial(F32 dt)
{
    mShownFor=llmax(0.f,mShownFor-dt);
    if(dialling() || mWheel==Wheel::Still)return;
    mDialT+=dt;
    if(!mMotion){mWheel=Wheel::Still;mWound=0.f;return;}
    if(mWheel==Wheel::Winding)
    {
        mWound=smooth(mDialT/windTime(mDigit))*windOf(mDigit);
        if(mDialT<windTime(mDigit))return;
        mWheel=Wheel::Back;mFrom=mWound;mDialT=0.f;
        dialled(mDigit);
        return;
    }
    mWound=mFrom*(1.f-unit(mDialT/.56f));
    if(mDialT>=.56f)mWheel=Wheel::Still;
}

// ---- the directory ----
S32 Hud::pages() const
{
    const S32 n=mSheet==Sheet::Friends?S32(mFriends.size()):mSheet==Sheet::Messages?S32(mTape.size()):0;
    const S32 size=mSheet==Sheet::Friends?friendRows:letterRows;
    return llmax(1,(n+size-1)/size);
}

void Hud::open(Sheet next)
{
    if(next==mSheet)return;
    stopVoice();cancelDrag();
    const bool was=mSheet!=Sheet::None;
    if(next!=Sheet::None)mLast=next;
    mSheet=next;mPage=0;mChange=idle;mHintEnd=0.;
    if(next==Sheet::Messages)refreshTape();
    if(next==Sheet::Friends)refreshFriends();
    mOpening.to=next==Sheet::None?0.f:1.f;
    if(!mMotion)mOpening.put(mOpening.to);
    playSignature(next==Sheet::None?"close":was?"press":"open");
    layout();
    if(next!=Sheet::None)mButton[Close]->setFocus(true);
    else if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
}

void Hud::pick(S32 row)
{
    if(mSheet==Sheet::Tools || (mSheet==Sheet::Dial && mChange!=idle))
    {
        if(mChange!=idle)
        {
            // A tool that already has a number moves to this one.
            for(auto& used:mMix)if(used==row)used=idle;
            mMix[mChange]=row;mChange=idle;savePresets();playSignature("mark");
            return layout();
        }
        open(Sheet::None);
        if(launchTool(row))playSignature("select",row%Tools);
    }
    else if(mSheet==Sheet::Dial){if(row<Digits){mChange=row;playSignature("press");layout();}}
    else if(mSheet==Sheet::Friends)
    {
        const auto* who=friendAt(row);
        if(!who)return;
        if(const auto at=std::find(mChosen.begin(),mChosen.end(),who->id);at!=mChosen.end())mChosen.erase(at);
        else if(mChosen.size()>=8)return hint("Eight friends at most");
        else mChosen.push_back(who->id);
        playSignature(chosen(who->id)?"on":"off");
    }
    else if(mSheet==Sheet::Messages)
    {
        const auto* item=letterAt(row%letterRows);
        if(!item || mPrivate)return;
        if(row>=letterRows)
        {
            const bool same=mMark.matches(*item);
            mMark=same?Message{}:*item;playSignature(same?"off":"mark");
            mPage=0;return refreshTape();
        }
        const auto id=item->session;
        if(!LLIMModel::instanceExists() || !LLIMModel::instance().findIMSession(id))return;
        open(Sheet::None);
        if(auto* chat=LLFloaterIMSession::show(id))chat->setFocus(true);
    }
    else if(mSheet==Sheet::Setup)
    {
        if(row<2)
        {
            const char* setting=row==0?"AeloSwitchboardSounds":"AeloSwitchboardMotion";
            const bool on=!gSavedSettings.getBOOL(setting);
            gSavedSettings.setBOOL(setting,on);playSignature(on?"on":"off");
        }
        else if(row<4)
        {
            bool& on=row==2?mBuzz:mSave;
            on=!on;savePresets();playSignature(on?"on":"off");
        }
        else
        {
            open(Sheet::None);
            LLFloaterReg::showInstance(row==4?"aurexa_theme":"aelo_settings",LLSD(),true);
        }
    }
}

void Hud::activate(S32 i)
{
    if(i<0 || i>=Count || mBox[i].isEmpty())return;
    if(i<=Lamp8)
    {
        mPress[i].v+=16.f;
        if(!launchTool(wheel[i]))return;
        light(i,2.6f);playSignature("select",i);
    }
    else if(i<=Friend3)answer(i-Friend1);
    else if(i<=Line3)line(i-Line1);
    else if(i<=Key3)line(i-Key1);
    else if(i<=Plug6)
    {
        const auto& p=mPlug[i-Plug1];
        auto& wire=mWire[p.line];
        if(p.goal()==idle)return hint("Drag the plug to any lamp or friend");
        if(wire.busy())
        {
            if(mSlipNote.lines>>p.line&1)clearTicket(false);
            return letGo(p.line);
        }
        wire.saved=loose;settle();savePresets();
        hint(llformat("Line %d is free",p.line+1));
    }
    else if(i<=Digit10)windUp(i-Digit1);
    else if(i==DialCard)open(Sheet::Dial);
    else if(i==Handset || i==Talk)
    {
        auto* voice=LLVoiceClient::getInstance();
        if(!voice || !voice->voiceEnabled())LLFloaterReg::showInstance("chat_voice");
    }
    else if(i==Fold){mFolded=!mFolded;cancelDrag();playSignature(mFolded?"close":"open");}
    else if(i==Profile){LLAvatarActions::showProfile(gAgentID);playSignature("press");}
    else if(i==Location)
    {
        if(AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv"))return hint("Location hidden");
        LLFloaterReg::showInstance("places");playSignature("lever");
    }
    else if(i==Alerts)open(Sheet::Messages);
    else if(i==QuickSearch){LLFloaterReg::showInstance("aelo_search_everything");playSignature("press");}
    else if(i==Themes){LLFloaterReg::showInstance("aurexa_theme",LLSD(),true);playSignature("press");}
    else if(i==Level){LLFloaterReg::showInstance("aelo_volume_mixer");playSignature("press");}
    else if(i==Ticket)actTicket();
    else if(i==Dismiss)clearTicket();
    else if(i==Close){if(mChange!=idle){mChange=idle;playSignature("press");layout();}else open(Sheet::None);}
    else if(i>=Tab1 && i<=Tab5)open(Sheet(i-Tab1+1));
    else if(i==Back || i==Forward)
    {
        const S32 n=pages();
        mPage=(mPage+(i==Back?n-1:1))%n;
        playSignature("press");layout();
    }
    else if(i==Extra1 || i==Extra2)
    {
        const bool first=i==Extra1;
        if(mSheet==Sheet::Dial && mChange!=idle){mMix[mChange]=idle;mChange=idle;savePresets();playSignature("off");layout();}
        else if(mSheet==Sheet::Messages)
        {
            open(Sheet::None);
            if(first)showConversations();else mRun("notification_well_window",false);
        }
        else if(mSheet==Sheet::Friends && !first){open(Sheet::None);LLFloaterReg::showInstance("aelo_volume_mixer");}
        else if(mSheet==Sheet::Friends)
        {
            uuid_vec_t ids;
            for(const auto& id:mChosen)if(available(id))ids.push_back(id);
            if(!canPatch() || ids.empty())return hint("Choose who to talk to first");
            open(Sheet::None);mChosen.clear();
            if(ids.size()==1)LLAvatarActions::startIM(ids.front());
            else {LLAvatarActions::startConference(ids);playSignature("party");}
        }
    }
    else if(i>=Row)pick(i-Row);
}

// ---- hands on it ----
void Hud::cancelDrag()
{
    const S32 was=mDrag;
    mDrag=idle;mPulling=false;
    if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    if(mHeld!=idle)
    {
        auto& p=mPlug[mHeld];
        mHeld=mKeep=idle;p.held=false;p.at=idle;
        send(p,idle,0.f,false);settle(.05f,true);
    }
    if(was>=Digit1 && was<=Digit10 && mWound>0.f){mWheel=Wheel::Back;mFrom=mWound;mDialT=0.f;}
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(repeated || mask!=MASK_NONE || (gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))return false;
    if(code==KEY_ESCAPE)
    {
        if(mDrag!=idle){cancelDrag();return true;}
        if(overlayOpen()){activate(Close);return true;}
        if(mSlipNote.kind!=Slip::None && mSlip.to>.5f){clearTicket();return true;}
    }
    if(mSheet==Sheet::Dial && mChange==idle && code>='0' && code<='9')
    {
        const S32 digit=code=='0'?9:S32(code-'1');
        open(Sheet::None);windUp(digit);
        return true;
    }
    if(mSheet==Sheet::Friends && (code==KEY_LEFT || code==KEY_RIGHT))
        for(S32 i=0;i<friendRows;++i)if(mButton[Row+friendRows+i]->hasFocus() && friendAt(i) && heardIn(friendAt(i)->id))
        {
            gain(i,LLVoiceClient::getInstance()->getUserVolume(friendAt(i)->id)+(code==KEY_LEFT?-.05f:.05f));
            return true;
        }
    if((code==KEY_LEFT || code==KEY_RIGHT) && !mBox[Back].isEmpty())
    {
        activate(code==KEY_LEFT?Back:Forward);return true;
    }
    return false;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    mTabbed=false;
    if(id==idle)
    {
        if(!overlayOpen())return onCase(x,y);
        if(!mSheetBox.pointInRect(x,y))open(Sheet::None);
        return true;
    }
    AurexaAudio::reserveSignatureClick();
    const bool cord=id<=Friend3 || (id>=Plug1 && id<=Plug6),digit=id>=Digit1 && id<=Digit10;
    const bool slider=mSheet==Sheet::Friends && id>=Row+friendRows;
    if(cord || digit || slider)
    {
        // A click opens. A drag pulls a cord, winds the dial or sets a volume.
        mDrag=id;mPulling=false;mGrabX=mMouseX=x;mGrabY=mMouseY=y;
        if(digit){mWheel=Wheel::Still;mWound=0.f;mLastAngle=angleAt(x,y);}
        if(slider){mGain=gainAt(x);gain(id-Row-friendRows,mGain);}
        mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    return LLPanel::handleMouseDown(x,y,mask);
}

bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mDrag==idle)return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
    const S32 id=mDrag;
    const bool moved=mPulling;
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl()){cancelDrag();return true;}
    if(dialling())
    {
        if(moved)dialTurn(x,y);
        const S32 digit=id-Digit1;
        const bool through=mWound>=windOf(digit)-.24f;
        cancelDrag();
        if(!moved)windUp(digit);
        else if(through){mShown=digit;mShownFor=1.6f;dialled(digit);}
        return true;
    }
    if(mHeld!=idle)
    {
        mDrag=idle;mPulling=false;
        dropCord(x,y);
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    cancelDrag();
    if(id<Row && hit(x,y)==id)activate(id);
    return true;
}

bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mDrag==idle)
    {
        if(LLPanel::handleHover(x,y,mask) || overlayOpen())return true;
        if(!onCase(x,y))return false;
        gViewerWindow->setCursor(UI_CURSOR_ARROW);
        return true;
    }
    mMouseX=x;mMouseY=y;
    if(dialling())dialTurn(x,y);
    else if(wiring()){if(!mPulling && std::abs(x-mGrabX)+std::abs(y-mGrabY)>8)beginCord();}
    else {mGain=gainAt(x);gain(mDrag-Row-friendRows,mGain);}
    return true;
}

bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDrag!=idle){cancelDrag();return true;}
    const S32 id=hit(x,y);
    if(id==Talk || id==Handset){LLFloaterReg::showInstance("chat_voice");return true;}
    if(id==Ticket || id==Dismiss){clearTicket();return true;}
    const Friend* who=id>=Friend1 && id<=Friend3?&mRows[id-Friend1]:
        mSheet==Sheet::Friends && id>=Row && id<Row+friendRows?friendAt(id-Row):nullptr;
    if(mSheet==Sheet::Friends && id>=Row+friendRows){gain(id-Row-friendRows,LLVoiceClient::VOLUME_DEFAULT);return true;}
    if(who)
    {
        if(!hideNames() && available(who->id))LLAvatarActions::showProfile(who->id);
        return true;
    }
    if(id>=Digit1 && id<=DialCard){open(Sheet::Dial);if(id<=Digit10){mChange=id-Digit1;layout();}return true;}
    if(!overlayOpen() && !mFolded && onCase(x,y)){letGoAll();return true;}
    return LLPanel::handleRightMouseDown(x,y,mask) || overlayOpen() || onCase(x,y);
}

bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(overlayOpen()){if(clicks && !mBox[Back].isEmpty())activate(clicks>0?Forward:Back);return true;}
    const S32 id=hit(x,y);
    if(clicks && id>=Friend1 && id<=Friend3){turnRows(clicks>0?1:-1);return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}

// Something from your inventory, dropped on the ticket of a friend.
bool Hud::handleDragAndDrop(S32 x,S32 y,MASK mask,bool drop,EDragAndDropType type,void* cargo,EAcceptance* accept,std::string& tip)
{
    const bool here=mSlipNote.kind==Slip::Give && mSlip.to>.5f && mBox[Ticket].pointInRect(x,y);
    if(!here)return LLPanel::handleDragAndDrop(x,y,mask,drop,type,cargo,accept,tip);
    *accept=ACCEPT_NO;
    if(!canPatch() || !available(mSlipNote.who) || AurexaRLV::blocked("showinv"))return true;
    LLToolDragAndDrop::handleGiveDragAndDrop(mSlipNote.who,LLUUID::null,drop,type,cargo,accept);
    if(drop && *accept>=ACCEPT_YES_COPY_SINGLE){playSignature("mark");clearTicket(false);}
    return true;
}

// ---- where everything lies ----
void Hud::layoutTop()
{
    mTop=Top::of(mWidth);
    const F32 k=mTop.k,w=F32(mWidth),up=(1.f-mSigns)*120.f*k,top=mHeight+up;
    mCaps={w-(mTop.two?139.f:152.f)*k,top-40.f*k};
    mMeter={w-(mTop.two?312.f:330.f)*k,top-42.f*k};
    mPlate={134.f*k,top-38.f*k};
    mCard=mTop.two?Sign{.5f*w,top-118.f*k}:Sign{llmin(.5f*w,w-538.f*k),top-42.f*k};
}

void Hud::layoutSheet()
{
    // Between the signs and the board when both fit, else in the middle.
    const F32 head=F32(headerHeight(mWidth)),floor=F32(llmax(0,ll_round(Y(240.f))));
    mZoom=llclamp(llmin((mWidth-20.f)/PanelWide,(mHeight-20.f)/PanelTall),.5f,1.f);
    const F32 tall=PanelTall*mZoom,room=mHeight-head-floor;
    mPanelX=.5f*mWidth;
    mPanelY=room>=tall+8.f?floor+.5f*room:llclamp(.5f*(mHeight-head+20.f),.5f*tall+6.f,mHeight-.5f*tall-6.f);
    mSheetBox=sheet(0.f,0.f,PanelWide,PanelTall);
    for(S32 i=0;i<5;++i)mBox[Tab1+i]=sheet(-.5f*PanelWide+.97879f*PanelWide,(tabY[i]-.5f)*PanelTall,28.f,46.f);
    mBox[Close]=sheet(PaperRight-19.f,PaperTop+20.f,28.f,26.f);
    if((mSheet==Sheet::Friends || mSheet==Sheet::Messages) && pages()>1)
    {
        mBox[Back]=sheet(PaperRight-76.f,PaperTop+20.f,26.f,26.f);
        mBox[Forward]=sheet(PaperRight-49.f,PaperTop+20.f,26.f,26.f);
    }
    const bool change=mSheet==Sheet::Dial && mChange!=idle;
    if(mSheet==Sheet::Friends || mSheet==Sheet::Messages)
    {
        mBox[Extra1]=sheet(PaperRight-262.f,PaperTop+20.f,112.f,22.f);
        mBox[Extra2]=sheet(PaperRight-146.f,PaperTop+20.f,104.f,22.f);
    }
    if(change)mBox[Extra1]=sheet(PaperRight-94.f,PaperTop+20.f,104.f,22.f);
    if(mSheet==Sheet::Tools || change)for(S32 i=0;i<15;++i)
    {
        const auto at=toolRow(i);
        mBox[Row+i]=sheet(at.mV[VX]+70.f,at.mV[VY],172.f,33.f);
    }
    else if(mSheet==Sheet::Dial)for(S32 i=0;i<Digits;++i)
    {
        const auto at=digitRow(i);
        mBox[Row+i]=sheet(at.mV[VX]+112.f,at.mV[VY],262.f,33.f);
    }
    else if(mSheet==Sheet::Friends)for(S32 i=0;i<friendRows;++i)
    {
        const auto* who=friendAt(i);
        if(!who)break;
        mBox[Row+i]=sheet(PaperLeft+116.f,friendRow(i),204.f,28.f);
        if(heardIn(who->id))mBox[Row+friendRows+i]=sheet(.5f*(SlideFrom+SlideTo),friendRow(i),SlideTo-SlideFrom+18.f,26.f);
    }
    else if(mSheet==Sheet::Messages)for(S32 i=0;i<letterRows;++i)
    {
        if(!letterAt(i))break;
        mBox[Row+i]=sheet(.5f*(PaperLeft+PaperRight)-18.f,letterRow(i),PaperRight-PaperLeft-62.f,44.f);
        mBox[Row+letterRows+i]=sheet(PaperRight-28.f,letterRow(i),30.f,34.f);
    }
    else if(mSheet==Sheet::Setup)for(S32 i=0;i<setupRows;++i)
        mBox[Row+i]=sheet(.5f*(PaperLeft+PaperRight),friendRow(i),PaperRight-PaperLeft-30.f,29.f);
}

void Hud::layout()
{
    // One unit of the plan is one unit of the interface until the window is too small for it.
    mK=llclamp(llmin((mWidth-14.f)/830.f,(mHeight-headerHeight(mWidth)-30.f)/300.f),.38f,1.f);
    layoutTop();
    std::fill_n(mBox,Count,LLRect());
    const F32 k=mTop.k;
    const bool signs=mSigns>=.06f;
    const LLRect talk=around(mCaps.x+capX[0]*262.f*k,mCaps.y,44.f*k,46.f*k);
    mLauncher=around(mCaps.x+capX[4]*262.f*k,mCaps.y,44.f*k,46.f*k);
    if(overlayOpen())
    {
        layoutSheet();
        // The microphone stays where it is for whoever anchors to it.
        mBox[Talk]=LLRect();
    }
    else
    {
        if(signs)
        {
            if(mTop.plate)mBox[Profile]=around(mPlate.x,mPlate.y,206.f*k,46.f*k);
            mBox[Location]=around(mCard.x,mCard.y,330.f*k,70.f*k);
            mBox[Talk]=talk;
            for(S32 i=1;i<4;++i)mBox[Talk+i]=around(mCaps.x+capX[i]*262.f*k,mCaps.y,44.f*k,46.f*k);
            mBox[Level]=around(mMeter.x,mMeter.y,70.f*k,64.f*k);
        }
        if(mSlipNote.kind!=Slip::None && mSlip.to>.5f)
        {
            const F32 x=llmin(.5f*mWidth+u(401.f),mWidth-u(72.f));
            mBox[Ticket]=area(x,Y(250.f)+u(94.f),134.f,188.f);
            mBox[Dismiss]=area(x+u(54.f),Y(250.f)+u(166.f),26.f,26.f);
        }
        const bool away=mFolded || mLift.x<Standing-40.f;
        mBox[Fold]=away?area(X(836.f),llmax(u(9.f),Y(278.f)),760.f,30.f):area(X(836.f),Y(258.f),730.f,12.f);
        if(!away)
        {
            for(S32 j=0;j<Tools;++j)mBox[Lamp+j]=area(X(column(j)),Y(415.f),50.f,96.f);
            for(S32 i=0;i<Rows;++i)if(mRows[i].id.notNull())mBox[Friend1+i]=area(X(1470.f),Y(shelf(i)),116.f,31.f);
            for(S32 l=0;l<3;++l)
            {
                mBox[Line1+l]=area(X(208.f),Y(shelf(l)),118.f,31.f);
                mBox[Key1+l]=area(X(keyway(l)),Y(668.f),54.f,42.f);
                for(S32 side=0;side<2;++side)
                {
                    const auto& p=plug(l,side);
                    const auto at=p.goal()==idle?hole(p):socket(p.goal());
                    mBox[Plug1+2*l+side]=p.goal()==idle?area(at.mV[VX],at.mV[VY]-u(2.f),24.f,46.f):area(at.mV[VX],at.mV[VY]-u(3.f),26.f,26.f);
                }
            }
            for(S32 i=0;i<Digits;++i)
                mBox[Digit1+i]=area(X(300.f)+u(56.f*Art::Holes[i][0]),Y(638.f)-u(56.f*.565f*Art::Holes[i][1]),18.f,14.f);
            mBox[DialCard]=area(X(300.f),Y(638.f),46.f,26.f);
            mBox[Handset]=area(X(1384.f),Y(645.f),162.f,48.f);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mBox[i].isEmpty();
        if(visible && mBox[i]!=mButton[i]->getRect())mButton[i]->setShape(mBox[i]);
        if(visible!=mButton[i]->getVisible())mButton[i]->setVisible(visible);
    }
}

LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    // The full list hangs under its cap, inside a frame like the directory's.
    constexpr S32 edge=30;
    const S32 left=llclamp(mLauncher.getCenterX()-span/2,llmin(edge,(mWidth-span)/2),llmax(edge,mWidth-span-edge));
    const S32 top=llclamp(mHeight-headerHeight(mWidth)-edge,llmin(mHeight-10,tall+edge),mHeight-10);
    return LLRect(left,top,left+span,top-tall);
}

// ---- time ----
void Hud::rest(const LLCoordGL& mouse,bool covered,bool focused,F64 now,F32 dt)
{
    const S32 x=mouse.mX,y=mouse.mY;
    const bool here=focused && !covered;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mDrag!=idle;
    const bool ringing=std::any_of(mCalls.begin(),mCalls.end(),[this](const Caller& c){return calling(c.from.id)!=nullptr;});
    const bool ticket=mSlipNote.kind!=Slip::None && mSlip.to>.5f;
    const F32 edge=Y(240.f);
    const bool low=here && std::abs(x-X(836.f))<u(420.f) && y<edge+18.f;
    const bool top=here && y>=mHeight-(mSigns>.5f?headerHeight(mWidth)+20:6);
    mSigns.step(top,keep || mVoice,now,dt,mMotion,1.6f);
    if(mBoard.step(low,keep || mVoice || ringing || ticket,now,dt,mMotion,2.f) && !mFolded)playSignature("wake");
    if(mPlace.step(now,dt) && mWoken)playSignature("lever");
}

void Hud::refresh()
{
    const bool focused=gFocusMgr.getAppHasFocus();
    refreshFriends();
    refreshCalls();
    if(mSheet==Sheet::Messages)refreshTape();
    mUnread=gIMMgr && !mPrivate?gIMMgr->getNumberOfUnreadIM():0;
    LLSD args;
    args["datetime"]=S32(time_corrected());
    mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt]":
        "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt]";
    LLStringUtil::format(mTime,args);
    mPeople=-1;
    if(focused && gAgent.getRegion() && !AurexaRLV::blocked("showloc") && !hideNames())
    {
        uuid_vec_t people;
        LLWorld::getInstance()->getAvatars(&people,nullptr,gAgent.getPositionGlobal(),100.f);
        mPeople=0;
        for(const auto& id:people)if(id!=gAgentID)++mPeople;
    }
}

// The board comes up, its lamps are tried once, then the cords go in.
void Hud::awaken(F32 dt)
{
    mSince=llmin(60.f,mSince+dt);
    const auto due=[&](F32 at){return !mMotion || mSince>=at;};
    if(due(.28f))mPower=mMotion?llmin(1.f,mPower+3.f*dt):1.f;
    if(!mTested && due(.34f)){mTested=true;if(mMotion)mTest=0.f;}
    if(!mWoken && due(1.05f)){mWoken=true;settle(.13f);}
    if(mTest>=0.f){mTest+=.95f*dt;if(mTest>1.25f)mTest=-1.f;}
    // Left alone, it moves a little now and then.
    if(mMotion && mWoken && mDrag==idle && mNow-mStirred>11. && mNow>mIdle)
    {
        mIdle=mNow+7.+5.*SignaturePiece::chance(S32(mNow));
        if(SignaturePiece::chance(S32(mNow),3)<.4f)mTest=0.f;
        else for(auto& p:mPlug)p.cord.kick(u(1.6f*(2.f*SignaturePiece::chance(S32(mNow),p.line+5)-1.f)));
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool focused=gFocusMgr.getAppHasFocus();
    const F32 dt=mNow>0. && focused?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    if(!focused || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount() ||
       mWidth!=getRect().getWidth() || mHeight!=getRect().getHeight())
    {
        cancelDrag();stopVoice();
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk] && gFocusMgr.getMouseCapture()!=mButton[Handset])stopVoice();
    mWidth=getRect().getWidth();mHeight=getRect().getHeight();
    mMotion=gSavedSettings.getBOOL("AeloSwitchboardMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    if(fresh || mUser!=gAgentID)
    {
        sleep();mUser=gAgentID;mNow=mStirred=now;
        loadPresets();mHover=idle;std::fill_n(mOver,Count,0.f);
        mSigns.reset();mBoard.reset();mPlace.reset();mSigns.until=mBoard.until=now+4.;
        mLift.put(mMotion?Gone:Standing);
        playSignature("arrive");
    }
    if(mouse.mX!=mMouseX || mouse.mY!=mMouseY)mStirred=now;
    mMouseX=mouse.mX;mMouseY=mouse.mY;
    mClock+=dt;
    rest(mouse,covered,focused,now,dt);
    mLift.to=mFolded || !mBoard.out(now)?Folded:Standing;
    mLift.step(dt,mMotion);
    awaken(dt);

    const bool privacy=!focused || hideNames() || AurexaRLV::blocked("recvim") ||
        !pictureNotices() || RPTopBar::suppressNotificationPopups();
    if(mPrivate!=privacy)
    {
        mPrivate=privacy;mRefresh=0.;
        if(privacy)
        {
            mCalls.clear();mTape.clear();mMark=Message{};
            if(mSlipNote.kind==Slip::Call)clearTicket(false);
        }
    }
    if(now>=mRefresh && mDrag==idle){mRefresh=now+.6;refresh();}
    if(now>=mScanAt)
    {
        mScanAt=now+.24;
        for(S32 i=0;i<Tools;++i)
        {
            auto* window=permitted(wheel[i])?LLFloaterReg::findInstance(targets[i]):nullptr;
            mOpen[i]=window && window->isShown() && !window->isMinimized();
        }
    }
    // The buzzer goes once more if nobody answers.
    if(mAgain>0 && now-mCallAt>5.4)
    {
        --mAgain;
        if(mBuzz && std::any_of(mCalls.begin(),mCalls.end(),[this](const Caller& c){return calling(c.from.id)!=nullptr;}))playSignature("call");
    }
    for(S32 l=0;l<3;++l)if(mWire[l].busy() && mWire[l].until>0. && now>=mWire[l].until && mHeld==idle)letGo(l);

    layout();
    const S32 hot=focused && !covered && mDrag==idle?hit(mouse.mX,mouse.mY):idle;
    if(hot!=mHover && hot!=idle && hot!=Fold && now>mCue){playSignature("focus");mCue=now+.16;}
    mHover=hot;
    const F32 step=mMotion?1.f-std::exp(-dt*19.f):1.f;
    for(S32 i=0;i<Count;++i)
        mOver[i]+=((i==hot || (mButton[i]->hasFocus() && !mBox[i].isEmpty() && mDrag==idle)?1.f:0.f)-mOver[i])*step;

    // Your own voice moves the needle, and a little of every call does.
    auto* voice=LLVoiceClient::getInstance();
    const bool live=voice && voice->voiceEnabled() && voice->getUserPTTState();
    const F32 power=focused && live && gAgentID.notNull()?voice->getCurrentPower(gAgentID):0.f;
    mLevel=std::isfinite(power)?unit(2.f*power):0.f;
    if((mJitter-=dt)<=0.f)
    {
        mJitter=.07f;
        const bool talk=std::any_of(mPlug.begin(),mPlug.end(),[](const Plug& p){return p.at>=Tools;});
        mNeedle.to=live?.08f+.92f*mLevel:talk?.05f+.35f*SignaturePiece::chance(S32(14.f*mClock)):.02f;
    }
    if(mMotion)mNeedle.step(dt,true);else mNeedle.put(live?mLevel:0.f);
    mPhone.to=live || mVoice?1.f:0.f;mPhone.step(dt,mMotion);
    mSlip.step(dt,mMotion);mOpening.step(dt,mMotion);
    if(mSlip.to<.5f && mSlip.x<.01f && mSlipNote.kind!=Slip::None)mSlipNote=Note{};

    for(S32 j=0;j<Jacks;++j)
    {
        F32 to=mLitUntil[j]>now?1.f:lineAt(j)!=idle?.34f:0.f;
        if(j<Tools){if(mOpen[j])to=1.f;to=llmax(to,.62f*mOver[Lamp+j]);}
        else if(mRows[j-Tools].id.notNull())
        {
            to=llmax(to,llmax(.40f,.70f*mOver[Lamp+j]));
            if(calling(mRows[j-Tools].id))to=!mMotion || std::fmod(now-mCallAt,.9)<.5?1.f:.06f;
        }
        to*=mPower;
        if(mTest>=0.f)to=llmax(to,unit(1.f-std::abs(11.f*mTest-1.f-j)/1.3f));
        mLamp[j].to=to;mLamp[j].step(dt,mMotion);mPress[j].step(dt,mMotion);
    }
    for(S32 i=0;i<Bulbs;++i)
    {
        mRailFlash[i]=llmax(0.f,mRailFlash[i]-1.2f*dt);
        const F32 wave=mTest>=0.f?unit(1.f-std::abs(60.f*mTest-4.f-i)/5.f):0.f;
        const F32 to=(i<mOnline?.85f:mRailFlash[i])*mPower+wave;
        mRail[i]=mMotion?mRail[i]+(to-mRail[i])*llmin(1.f,9.f*dt):to;
    }
    for(S32 l=0;l<3;++l)
    {
        const auto& pair=mWire[l].saved;
        mKey[l].to=!mWire[l].busy() && pair!=loose && mOpen[pair[0]] && mOpen[pair[1]]?1.f:0.f;
        mKey[l].step(dt,mMotion);mButtonIn[l].step(dt,mMotion);
    }
    const bool pending=mUnread>0;
    for(S32 i=0;i<4;++i)
    {
        const F32 calm=i==0 && live?1.f:i==1 && pending?(mMotion?.55f+.3f*std::sin(3.f*mClock):.7f):0.f;
        mCap[i].to=llmax(calm,.75f*mOver[Talk+i])*mPower;mCap[i].step(dt,mMotion);
    }

    // The card turns over when you come somewhere new.
    auto* region=gAgent.getRegion();
    const std::string place=AurexaRLV::blocked("showloc")?std::string("Location hidden"):region?region->getName():std::string("Connecting…");
    if(place!=mNextPlace){mNextPlace=place;mFlip=mShownPlace.empty()?1.f:0.f;if(mShownPlace.empty())mShownPlace=place;}
    mFlip=mMotion?llmin(1.f,mFlip+2.6f*dt):1.f;
    if(mFlip>=.5f)mShownPlace=mNextPlace;
    const auto ahead=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=std::atan2(ahead.mV[0],ahead.mV[1]);

    stepDial(dt);
    stepPlugs(dt);
    mNote.step(!overlayOpen() && mDrag==idle && hot>=Lamp && hot<=Lamp8?hot:-1,dt,mMotion);
}
} // namespace Switchboard
#include "llaeloswitchboardpanels.inc"
