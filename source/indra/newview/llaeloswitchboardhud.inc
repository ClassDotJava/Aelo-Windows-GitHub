// SPDX-License-Identifier: LGPL-2.1-only
// Exchange No. 8. The eight ivory keys launch tools. The neighboring
// brass jacks patch any two of those tools to a numbered recall line.
namespace Switchboard
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
using AurexaProfileDraw::mix;
using Icon=AeloIcons::Icon;
enum Control : S32
{
    Dial, Dial2, Dial3, Dial4, Dial5, Dial6, Dial7, Dial8, LinkTools, Line1, Line2, Line3, Handset, Friends, Connect,
    Location, Power, Talk, QuickSearch, Alerts, QuickTools,
    Jack, Jack2, Jack3, Previous, Next, Unplug, Mixer, Recall, Mark,
    Close, Action, Option1, Option2, Option3, Themes, ViewerSettings, Tune,
    Slot1, Slot2, Slot3, Slot4, Slot5, Pick, Count=Pick+15
};
constexpr const char* labels[] = {
    "Inventory","Outfits","Photo Studio","Pose Studio","Sky and lighting","Weather","Places","People",
    "Patch two tools · select two keys or drag between sockets","Direct line 1","Direct line 2","Direct line 3",
    "Chat · right-click for message recall","Friends · start a chat or mix voices","Open both tools without saving a line",
    "Places and landmarks","Hide or restore the switchboard","Hold to talk · right-click for voice settings",
    "Search tools and places","Notifications","Switchboard settings · recall, sounds and viewer preferences",
    "Choose friend","Choose friend","Choose friend","Previous","Next","Clear selection","Mix voices",
    "Open conversation","Bookmark message · right-click to clear",
    "Close","Confirm","Recall recent messages","Sound effects","Mechanical motion",
    "Themes & Appearance","Viewer settings","Speed dial · click to open or pull down to choose a favorite",
    "Key 1","Key 2","Key 3","Key 4","Key 5"
};
static_assert(std::size(labels)==Pick);
enum class Sheet {None, Tools, Review, Mix, Presets, Contacts, Messages, Favorites};
struct Keycap { const char* id; const char* name; const char* caption; Icon icon; };
constexpr Keycap keys[]={
    {"inventory","Inventory","Items",Icon::Folder},{"appearance","Outfits","Looks",Icon::Outfit},
    {"aurexa_environment","Sky and lighting","Sky",Icon::Sky},{"snapshot","Photo Studio","Photo",Icon::Photo},
    {"chat","Conversations","Chat",Icon::Chat},
    {"aurexa_pose","Pose Studio","Pose",Icon::Pose},{"aelo_weather","Weather Studio","Rain",Icon::Weather},
    {"aurexa_graphics","Graphics","GFX",Icon::Sliders},{"aelo_photo_session","Shared photos","Shoot",Icon::PhotoSession},
    {"aurexa_creator","Creator tools","Build",Icon::Build},
    {"people","People","People",Icon::People},{"places","Landmarks","Places",Icon::Pin},
    {"notification_well_window","Notifications","Alerts",Icon::Bell},{"aelo_volume_mixer","Volume mixer","Mix",Icon::Speaker},
    {"aurexa_shop","Decoration Shop","Shop",Icon::Shop}
};
static_assert(std::size(keys)==Count-Pick);

constexpr S32 wheel[]={0,1,3,5,2,6,11,10};
constexpr const char* targets[]={"aelo_inventory_flow","aelo_outfits","aelo_photo_studio","aurexa_pose",
                                 "aurexa_environment","aelo_weather","places","people"};
constexpr const char* dials[]={"Items","Looks","Photo","Pose","Sky","Rain","Places","People"};
static_assert(std::size(wheel)==8 && std::size(targets)==8 && std::size(dials)==8);
using Direct=std::array<S32,2>;
using Lines=std::array<Direct,3>;
constexpr Lines factory={{{0,1},{2,3},{4,5}}};
constexpr char presetKey[]="AeloSwitchboardPresets";
using Preset=std::array<S32,5>;
constexpr Preset starter={0,1,3,4,10};
constexpr S32 idle=-1;
constexpr S32 pageSize=3;
constexpr S32 setupRows=ViewerSettings-Option1+1;
constexpr S32 rowPitch=39;
const auto mint=rgb(0x89f2dc),gold=rgb(0xffbc46),ivory=rgb(0xffe8b5);
const auto ink=rgb(0x071a1b),orange=rgb(0xe95843),brass=rgb(0xc89450);
const LLColor4 cable[]={orange,rgb(0x39c6b9),gold};
const LLColor4 braid[]={rgb(0xff9b7e),rgb(0x94fff1),rgb(0xffe696)};
struct PanelSpace
{
    S32 x=0, y=0;
    F32 scale=1.f;
    LLRect rect(S32 left,S32 top,S32 width,S32 height) const
    {
        return rectF(F32(left),F32(top),F32(width),F32(height));
    }
    // Keep fractional positions until the final screen-space rounding.
    LLRect rectF(F32 left,F32 top,F32 width,F32 height) const
    {
        return LLRect(x+ll_round(left*scale),y-ll_round(top*scale),
                      x+ll_round((left+width)*scale),y-ll_round((top+height)*scale));
    }
};
struct Message
{
    LLUUID session;
    S32 index=-1;
    S32 stamp=0;
    std::string who,text,time;
    bool matches(const Message& item) const { return session==item.session && index==item.index; }
};
struct Friend
{
    LLUUID id;
    std::string who;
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

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    Launch mRun;
    SignatureAtlas mAtlas{"aurexa/signature/switchboard-exchange.png"};
    LLButton* mButton[Count]{};
    LLRect mBox[Count]{};
    F32 mOver[Count]{};
    PanelSpace mBay,mBase,mLinesPanel,mScreen,mCalls,mSheet;
    LLRect mPull;
    SignatureRest::Part mPhone,mBoard;
    SignatureRest::Arrival mPlace;
    SignatureRest::Note mNote;
    void rest(const LLCoordGL& mouse,bool covered,bool focused,F64 now,F32 dt);
    void flaps();
    void valve(F32 x,F32 base,F32 size,F32 heat,S32 index);
    void calling();
    F32 mExtension=1.f,mLift=0.f;
    F64 mScanAt=0.;
    bool mOpen[8]{};
    S32 mLeadX=0,mLeadY=0,mGrabX=0,mGrabY=0;
    bool mPulling=false;
    Sheet mPanel=Sheet::None;
    bool mPower=true,mMotion=false,mVoice=false,mPrivate=true,mRecall=false,mPairing=false;
    S32 mWidth=0,mHeight=0,mDrag=idle,mHover=idle,mSlot=0,mFirst=idle,mSecond=idle,mLit=idle;
    F32 mSlide=1.f,mGain=0.f,mClock=0.f,mNeedle=0.f,mSignal=0.f,mRing=0.f;
    F64 mNow=0.,mRefresh=0.,mHintEnd=0.,mCue=0.;
    LLUUID mUser;
    std::string mHint,mTime;
    std::vector<Message> mTape;
    Message mMark;
    S32 mIndex=0,mPage=0,mUnread=0;
    std::vector<Friend> mFriends,mPatched,mChannels;
    Preset mMix=starter,mDraft=starter;
    Lines mLines=factory;
    S32 mRotary=idle,mPicked=idle;
    F32 mAngle=0.f,mLastAngle=0.f,mReturn=0.f,mPressed=0.f;
    bool winding() const {return mDrag>=Slot1 && mDrag<=Slot5 && mPanel==Sheet::Favorites;}
    static F32 notch(S32 i){return (-34.f-53.f*F32(i))*(F_PI/180.f);}
    static F32 stopAngle(S32 i){return F_PI*.25f-notch(i);}
    F32 phaseAt(S32 x,S32 y) const
    {
        const auto center=mSheet.rect(110,149,1,1);
        return std::atan2(F32(center.mTop-y),F32(x-center.mLeft));
    }
    bool onRing(S32 x,S32 y) const
    {
        const auto c=mSheet.rect(110,149,1,1);
        const F32 radius=std::hypot(F32(x-c.mLeft),F32(y-c.mTop))/mSheet.scale;
        return radius>=30.f && radius<=121.f;
    }
    S32 dialHit(S32 x,S32 y) const
    {
        if(mPanel!=Sheet::Favorites)return idle;
        for(S32 i=0;i<5;++i)
        {
            const F32 a=notch(i)+mAngle;
            const auto pt=mSheet.rectF(110.f+68.f*std::cos(a),149.f+68.f*std::sin(a),1.f,1.f);
            if(std::hypot(F32(x-pt.mLeft),F32(y-pt.mTop))<=22.f*mSheet.scale)return Slot1+i;
        }
        return idle;
    }
    void dialTurn(S32 x,S32 y)
    {
        if(!winding())return;
        const F32 a=phaseAt(x,y);
        if(!onRing(x,y)){mLastAngle=a;return;}
        if(std::abs(x-mGrabX)+std::abs(y-mGrabY)>5)mPulling=true;
        const F32 delta=std::remainder(a-mLastAngle,F_TWO_PI);
        mLastAngle=a;
        const F32 stop=stopAngle(mDrag-Slot1);
        const auto previous=S32(mAngle*2.1f);
        mAngle=llclamp(mAngle+delta,0.f,stop);
        if(previous!=S32(mAngle*2.1f) && mNow>mCue){playSignature("focus");mCue=mNow+.085;}
    }
    void drawDial(const PanelSpace& p,S32 cx,S32 cy,F32 scale,S32 active);
    void panelTrim(const PanelSpace& p,S32 width,S32 h);
    void drawFavorites();
    void hint(const std::string& message){mHint=message;mHintEnd=mNow+2.4;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    void cancelDrag()
    {
        if(winding()){mReturn=mAngle;mPressed=mClock;}
        mDrag=idle;mPulling=false;mRotary=idle;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void clearTape(){mMark=Message{};mTape.clear();mIndex=0;}
    void clearPair(){mPairing=false;mFirst=mSecond=idle;}
    void open(Sheet panel);
    void selectDial(S32 number);
    void line(S32 number);
    bool connectPair(const Direct& pair);
    bool ready() const {return mPairing && mFirst!=idle && mSecond!=idle;}
    // The valves follow what your pointer wakes on the board.
    F32 focusHeat(S32 i) const
    {
        if(i<4)return .45f*llmax(mOver[QuickTools],llmax(mOver[LinkTools],mOver[Themes]))+.35f*mSignal;
        return .55f*mOver[Line1+i-4]+.35f*mSignal;
    }
    LLRect directory() const {return mCalls.rect(135,71,96,26);}
    void drawPull();
    bool permitted(S32 index) const;
    void showConversations()
    {
        auto* opened=LLFloaterReg::showInstance("im_container",LLSD(),true);
        if(auto* chats=dynamic_cast<LLFloaterIMContainer*>(opened))chats->showAeloList(false);
    }
    bool launchTool(S32 index)
    {
        if(!permitted(index))return false;
        if(index==4){showConversations();return true;}
        if(index!=10)return mRun(keys[index].id,false);
        LLFloaterReg::showInstance("people",LLSD(),true);
        return true;
    }
    void loadPresets();
    void savePresets() const;
    void drawConsole();
    void drawLead(S32 index,S32 from,S32 to,bool front,bool loose=false);
    bool wiring() const {return mDrag>=Dial && mDrag<=Dial8;}
    void lamp(const PanelSpace& p,S32 x,S32 y,F32 a)
    {
        if(a<=.01f)return;
        mAtlas.draw(p.rect(x-24,y-24,48,48),1490,580,192,192,WildCard::unit(a));
        // The bulb lights the brass around it.
        const auto at=p.rect(x,y,0,0);
        SignatureRest::glow(F32(at.mLeft),F32(at.mTop),34.f*p.scale,30.f*p.scale,rgb(0xffb04a)%(.46f*WildCard::unit(a)));
    }
    void drawSheet();
    void drawPresets();
    void drawHeader();
    void layout();
    void activate(S32 id);
    void art(const PanelSpace& p,S32 x,S32 y,S32 sx,S32 sy,S32 w,S32 h,const LLColor4& fallback=ink)
    {
        const auto dest=p.rect(x,y,w,h);
        // The large pieces stand off the wall, and their brass takes the light.
        if(w>=140 && h>=60)
        {
            mAtlas.shade(dest,sx,sy,3*w,3*h,5,1.f);
            if(mAtlas.draw(dest,sx,sy,3*w,3*h))
                mAtlas.sheen(dest,sx,sy,3*w,3*h,SignatureRest::pass(mMotion?mClock:0.f,8.5f,.31f*(sx%7)),.36f,w>300?.10f:.18f);
            else WildCard::plate(dest,6.f,fallback);
            return;
        }
        if(!mAtlas.draw(p.rect(x,y,w,h),sx,sy,3*w,3*h))WildCard::plate(p.rect(x,y,w,h),6.f,fallback);
    }
    S32 sheetHeight() const
    {
        switch(mPanel)
        {
            case Sheet::Tools:return 110+setupRows*rowPitch;
            case Sheet::Presets:return 410;
            case Sheet::Contacts:return 326;
            case Sheet::Favorites:return 300;
            default:return 250;
        }
    }
    const Friend* row(S32 n) const
    {
        const S32 i=mPage*pageSize+n;
        return i>=0 && i<S32(mFriends.size())?&mFriends[i]:nullptr;
    }
    S32 linked(const LLUUID& id) const
    {
        for(S32 i=0;i<S32(mPatched.size());++i)if(mPatched[i].id==id)return i;
        return -1;
    }
    S32 hit(S32 x,S32 y) const
    {
        if(mPanel==Sheet::Favorites)
        {
            const S32 slot=dialHit(x,y);
            if(slot!=idle)return slot;
        }
        for(S32 i=Count-1;i>=0;--i)if(!mBox[i].isEmpty() && mBox[i].pointInRect(x,y))return i;
        return idle;
    }
    void refreshTape();
    void refreshFriends();
    void turn(S32 index);
    void page(S32 direction);
    void patch(const LLUUID& id);
    void confirm();
    void gain(S32 id,F32 value)
    {
        const S32 index=id-Option1;
        if(mPanel!=Sheet::Mix || index<0 || index>=S32(mChannels.size()) || hideNames())return;
        const auto& who=mChannels[index].id;
        auto* voice=LLVoiceClient::getInstance();
        if(available(who) && voice && voice->isParticipant(who))
            voice->setUserVolume(who,llclamp(value,0.f,1.f));
    }
    F32 gainAt(S32 x) const
    {
        const auto bar=mSheet.rect(30,0,235,1);
        return llclamp(F32(x-bar.mLeft)/llmax(1,bar.getWidth()),0.f,1.f);
    }
    void text(const PanelSpace& p,const std::string& value,S32 x,S32 y,S32 width,const LLColor4& color,
              F32 size=1.f,bool center=false,bool mono=false) const
    {
        const auto pos=p.rect(x,y,width,1);
        const auto* font=mono?LLFontGL::getFontMonospace():LLFontGL::getFontSansSerifBold();
        print(utf8str_to_wstring(value),pos.mLeft,pos.mTop,color,pos.getWidth(),llmax(.72f,size*p.scale),
              center?LLFontGL::HCENTER:LLFontGL::LEFT,font,true);
    }
public:
    Hud(const LLPanel::Params& p,Launch launch):SignaturePanel(p),mRun(std::move(launch))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            mButton[i]=headerHitControl(*this,i>=Pick?keys[i-Pick].name:labels[i],[this,i]{activate(i);},false);
            mButton[i]->setVisible(false);
        }
        for(S32 i=0;i<8;++i)
            mButton[Dial+i]->setToolTip(std::string(labels[Dial+i])+" · press the key to open, drag the socket to pair");
        for(S32 i=0;i<3;++i)
            mButton[Line1+i]->setToolTip("Line "+std::to_string(i+1)+" · open both tools, or save a new pair here");
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
    }
    void sleep() override
    {
        cancelDrag();stopVoice();clearTape();clearPair();
        mFriends.clear();mPatched.clear();mChannels.clear();mPanel=Sheet::None;mRecall=false;
        mUser.setNull();mRefresh=0.;mNow=0.;mHintEnd=0.;mPage=0;mLit=idle;
        mAngle=mReturn=0.f;mPicked=mRotary=idle;
        mPrivate=true;mPower=true;mCue=0.;mClock=mSignal=mRing=mNeedle=0.f;mUnread=0;
        mExtension=1.f;mLift=0.f;mScanAt=0.;std::fill_n(mOpen,8,false);
        if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
    }
    void settings() override{open(mPanel==Sheet::Tools?Sheet::None:Sheet::Tools);}
    bool overlayOpen() const override{return mPanel!=Sheet::None;}
    S32 height() const override{return mPull.mTop+4;}
    LLRect voiceBox() const override {return mPhone<.06f && !overlayOpen()?LLRect():mBox[Talk];}
    LLRect allToolsBox() const override {return overlayOpen() || mPhone<.06f?LLRect():directory();}
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        const PanelSpace folder{box.mLeft,box.mTop,1.f};
        panelTrim(folder,box.getWidth(),box.getHeight());
        const auto engraving=folder.rect(16,9,box.getWidth()-62,30);
        if(!mAtlas.draw(engraving,0,1780,468,80))WildCard::plate(engraving,4.f,ivory);
        WildCard::label(title,engraving.getCenterX(),engraving.getCenterY(),engraving.getWidth()-36,ink,1.f,false,true);
    }
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override
    {
        if(winding()){mReturn=mAngle;mPressed=mClock;}
        mDrag=idle;mPulling=false;mRotary=idle;LLPanel::onMouseCaptureLost();
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    void draw() override;
};

// Store IDs from the fixed catalog only. Friend and message data stay in memory.
void Hud::loadPresets()
{
    mMix=starter;
    const LLSD saved=gSavedPerAccountSettings.getLLSD(presetKey);
    const LLSD& mix=saved["keys"];
    if(mix.isArray() && mix.size()==5)
    {
        Preset parsed{};
        bool valid=true;
        for(S32 slot=0;slot<5;++slot)
        {
            S32 idx=0;
            while(idx<S32(std::size(keys)) && mix[slot].asString()!=keys[idx].id)++idx;
            if(idx==S32(std::size(keys)) || std::find(parsed.begin(),parsed.begin()+slot,idx)!=parsed.begin()+slot)
            {valid=false;break;}
            parsed[slot]=idx;
        }
        if(valid)mMix=parsed;
    }
    mLines=factory;
    const LLSD& lines=saved["lines"];
    if(lines.isArray() && lines.size()==3)for(S32 i=0;i<3;++i)
    {
        if(!lines[i].isArray() || lines[i].size()!=2)continue;
        Direct candidate{};
        for(S32 j=0;j<2;++j)
            while(candidate[j]<8 && lines[i][j].asString()!=keys[wheel[candidate[j]]].id)++candidate[j];
        if(candidate[0]<8 && candidate[1]<8 && candidate[0]!=candidate[1])mLines[i]=candidate;
    }
}

void Hud::savePresets() const
{
    if(mUser.isNull() || mUser!=gAgentID)return;
    LLSD saved;
    for(const S32 i:mMix)saved["keys"].append(keys[i].id);
    for(const auto& pair:mLines)
    {
        LLSD row;
        for(S32 i:pair)row.append(keys[wheel[i]].id);
        saved["lines"].append(row);
    }
    gSavedPerAccountSettings.setLLSD(presetKey,saved);
}

bool Hud::permitted(S32 index) const
{
    if((index==0 || index==1 || index==11) && AurexaRLV::blocked("showinv"))return false;
    if(index==10 && hideNames())return false;
    if(index==11 && AurexaRLV::blocked("showloc"))return false;
    return true;
}

void Hud::selectDial(S32 number)
{
    mLit=idle;mSignal=1.f;
    if(!mPairing)
    {
        if(!launchTool(wheel[number]))return hint("This tool is unavailable");
        playSignature("select",number%6);
        return;
    }
    if(mFirst==idle || mSecond!=idle){mFirst=number;mSecond=idle;}
    else if(mFirst==number)mFirst=idle;
    else mSecond=number;
    playSignature("patch");
}

bool Hud::connectPair(const Direct& pair)
{
    // Preflight both ends before opening either one. A temporary patch
    // follows the same rules as a saved line, but never writes preferences.
    for(S32 i:pair)
        if(i<0 || i>=8 || !permitted(wheel[i]) || !LLFloaterReg::isRegistered(targets[i]))
        {
            hint("A tool on this line is unavailable");
            return false;
        }
    for(S32 i:pair)LLFloaterReg::showInstance(targets[i],LLSD(),true);
    mSignal=1.f;mScanAt=0.;playSignature("patch");
    return true;
}

void Hud::line(S32 number)
{
    if(mPairing)
    {
        if(mSecond==idle)return hint("Choose two different keys or sockets first");
        mLines[number]={mFirst,mSecond};
        clearPair();savePresets();playSignature("mark");hint("Line saved · click it to open both tools");
    }
    else if(!connectPair(mLines[number]))return;
    mSignal=1.f;mLit=number;
}

void Hud::open(Sheet panel)
{
    stopVoice();cancelDrag();clearPair();
    mPanel=panel;mHintEnd=0.;mSlide=mMotion?0.f:1.f;
    mRecall=panel==Sheet::Messages;
    if(mRecall)refreshTape();else clearTape();
    if(panel==Sheet::Favorites){mPicked=mRotary=idle;mAngle=mReturn=0.f;}
    if(panel==Sheet::Presets){mSlot=0;mDraft=mMix;}
    if(panel==Sheet::Contacts)refreshFriends();
    mChannels.clear();
    if(panel==Sheet::Mix)
    {
        mChannels=mPatched;
        if(mChannels.empty())for(S32 i=0;i<pageSize;++i)
            if(const auto* person=row(i))mChannels.push_back(*person);
    }
    for(S32 i=Option1;i<=Option3;++i)
        mButton[i]->setToolTip(std::string(panel==Sheet::Mix?"Drag for volume · right-click to reset":labels[i]));
    mButton[Action]->setToolTip(std::string(panel==Sheet::Review?"Start chat with listed recipients":
        panel==Sheet::Mix?"Open full volume mixer":panel==Sheet::Presets?"Save favorites":
        panel==Sheet::Contacts?"Review friends":panel==Sheet::Messages?"Open conversations":
        panel==Sheet::Favorites?"Edit My tools":"Search tools and places"));
    playSignature(panel==Sheet::None?"close":"open");
    layout();
    if(panel!=Sheet::None)mButton[Close]->setFocus(true);
    else if(gFocusMgr.childHasKeyboardFocus(this))setFocus(false);
}

void Hud::refreshTape()
{
    if(!mRecall || mPrivate || !LLIMModel::instanceExists()){clearTape();return;}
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
            item.text=AeloFramePolicy::systemDisplay(AeloChatHeads::withoutNoLink(AeloLinkText::readable(msg["message"].asString())));
            LLStringUtil::replaceChar(item.text,'\n',' ');
            LLStringUtil::replaceChar(item.text,'\r',' ');
            item.text=utf8str_truncate(item.text,256);
            item.time=msg["time"].asString();
            if(item.time.size()>5)item.time=item.time.substr(item.time.size()-5);
            if(!item.text.empty())latest.push_back(std::move(item));
        }
    }
    std::stable_sort(latest.begin(),latest.end(),[](const Message& a,const Message& b){return a.stamp>b.stamp;});
    if(latest.size()>48)latest.resize(48);
    S32 cursor=0;
    bool marked=false;
    for(S32 i=0;i<S32(latest.size());++i)
    {
        if(mIndex>0 && latest[i].matches(mTape[mIndex]))cursor=i;
        if(latest[i].matches(mMark))marked=true;
    }
    if(!marked)mMark=Message{};
    if(!latest.empty() && (mTape.empty() || !latest.front().matches(mTape.front())))mRing=1.f;
    mTape.swap(latest);mIndex=cursor;
}

void Hud::refreshFriends()
{
    if(!canPatch())
    {
        mFriends.clear();mPatched.clear();mPage=0;
        if(mPanel==Sheet::Review || mPanel==Sheet::Mix)open(Sheet::None);
        return;
    }
    LLAvatarTracker::buddy_map_t buddies;
    LLAvatarTracker::instance().copyBuddyList(buddies);
    mFriends.clear();
    for(const auto& [id,buddy]:buddies)
    {
        if(!buddy || !buddy->isOnline() || LLMuteList::getInstance()->isMuted(id))continue;
        LLAvatarName name;
        if(LLAvatarNameCache::get(id,&name))
            mFriends.push_back({id,AeloFramePolicy::systemDisplay(name.getDisplayName())});
    }
    std::stable_sort(mFriends.begin(),mFriends.end(),[](const Friend& a,const Friend& b){return a.who<b.who;});
    mPage=llmin(mPage,llmax(0,S32(mFriends.size())-1)/pageSize);
    if(mPanel==Sheet::Mix && std::any_of(mChannels.begin(),mChannels.end(),
        [](const Friend& person){return !available(person.id);}))
    {
        open(Sheet::None);
        hint("Friend unavailable · reopen the mixer to refresh");
    }
    for(const auto& link:mPatched)
    {
        if(available(link.id))continue;
        if(mPanel==Sheet::Review)open(Sheet::None);
        mPatched.clear();
        hint("Friend unavailable · group selection reset");
        break;
    }
}

void Hud::turn(S32 index)
{
    if(!mRecall)return;
    if(mTape.empty()){hint(mPrivate?"Recall hidden by privacy settings":"No recent direct messages");return;}
    index=llclamp(index,0,S32(mTape.size())-1);
    if(index!=mIndex)
    {
        if(mNow>mCue){playSignature("rewind");mCue=mNow+.11;}
        mIndex=index;
    }
}

void Hud::page(S32 direction)
{
    const S32 pages=(S32(mFriends.size())+pageSize-1)/pageSize;
    if(pages<=1)return;
    mPage=(mPage+direction+pages)%pages;
    playSignature("select",mPage%6);
    layout();
}

void Hud::patch(const LLUUID& id)
{
    if(!canPatch() || !available(id))return hint("This friend is unavailable");
    const S32 current=linked(id);
    if(current>=0)
    {
        mPatched.erase(mPatched.begin()+current);
        playSignature("off");
        return;
    }
    if(mPatched.size()>=pageSize)return hint("Three lines in use · click a cable to disconnect");
    for(const auto& person:mFriends)if(person.id==id)
    {
        mPatched.push_back(person);
        playSignature("patch");
        break;
    }
}

void Hud::confirm()
{
    if(mPanel!=Sheet::Review)return;
    open(Sheet::None);
    if(!canPatch() || mPatched.empty())return;
    uuid_vec_t ids;
    for(const auto& person:mPatched)
    {
        if(!available(person.id))return hint("A friend went offline · check your lines");
        ids.push_back(person.id);
    }
    if(ids.size()==1)LLAvatarActions::startIM(ids.front());
    else LLAvatarActions::startConference(ids);
}

void Hud::activate(S32 i)
{
    if(i<0 || i>=Count || mBox[i].isEmpty())return;
    if(mPanel==Sheet::Mix && i>=Option1 && i<=Option3)return;
    if(i>=Dial && i<=Dial8)return selectDial(i-Dial);
    if(i>=Line1 && i<=Line3)return line(i-Line1);
    if(i==LinkTools)
    {
        const bool start=!mPairing;
        clearPair();mPairing=start;mHintEnd=0.;
        playSignature(start?"on":"off");
    }
    else if(i==Friends)open(Sheet::Contacts);
    else if(i==Tune)open(Sheet::Favorites);
    else if(i==Connect)
    {
        if(ready() && connectPair({mFirst,mSecond}))
        {
            clearPair();mHintEnd=0.;mLit=idle;layout();
        }
    }
    else if(i==Handset){mRing=1.f;showConversations();playSignature("open");}
    else if(i==Alerts)mRun("notification_well_window",false);
    else if(i==Power){stopVoice();clearPair();mPower=!mPower;layout();playSignature(mPower?"on":"off");}
    else if(i==Talk)
    {
        auto* voice=LLVoiceClient::getInstance();
        if(!voice || !voice->voiceEnabled())LLFloaterReg::showInstance("chat_voice");
    }
    else if(i>=Slot1 && i<=Slot5 && mPanel==Sheet::Favorites)
    {
        const S32 k=mMix[i-Slot1];open(Sheet::None);
        mPicked=i-Slot1;mSignal=1.f;mLit=idle;
        mAngle=mReturn=mMotion?stopAngle(mPicked):0.f;mPressed=mClock;
        playSignature("rewind");
        if(!launchTool(k))hint("This tool is unavailable");
    }
    else if(i>=Slot1 && i<=Slot5){mSlot=i-Slot1;playSignature("select",mSlot);}
    else if(i>=Pick)
    {
        const S32 picked=i-Pick;
        auto existing=std::find(mDraft.begin(),mDraft.end(),picked);
        if(existing!=mDraft.end())std::swap(*existing,mDraft[mSlot]);
        else mDraft[mSlot]=picked;
        mSlot=(mSlot+1)%5;
        mSignal=1.f;playSignature("mark");
    }
    else if(i==Option1)open(Sheet::Messages);
    else if(i==Recall)
    {
        if(mPrivate || mTape.empty())return;
        const auto id=mTape[mIndex].session;
        if(!LLIMModel::instanceExists() || !LLIMModel::instance().findIMSession(id))return;
        open(Sheet::None);
        if(auto* chat=LLFloaterIMSession::show(id))chat->setFocus(true);
    }
    else if(i==Mark)
    {
        if(mTape.empty())return hint("Enable Recall and select a message first");
        if(mMark.session.isNull()){mMark=mTape[mIndex];playSignature("mark");hint("Marked · press again here to clear");}
        else if(mMark.matches(mTape[mIndex])){mMark=Message{};playSignature("off");}
        else for(S32 n=0;n<S32(mTape.size());++n)if(mMark.matches(mTape[n])){turn(n);break;}
    }
    else if(i==QuickTools)settings();
    else if(i==QuickSearch){LLFloaterReg::showInstance("aelo_search_everything");playSignature("open");}
    else if(i==Unplug){mPatched.clear();playSignature("off");}
    else if(i==Location)
    {
        if(AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv"))return hint("Location hidden");
        LLFloaterReg::showInstance("places");playSignature("open");
    }
    else if(i==Mixer)open(Sheet::Mix);
    else if(i==Previous || i==Next)
    {
        const S32 delta=i==Previous?-1:1;
        if(mRecall)turn(mIndex+delta);else page(delta);
    }
    else if(i>=Jack && i<Jack+pageSize)
    {
        if(const auto* who=row(i-Jack))patch(who->id);
    }
    else if(i==Close)open(mPanel==Sheet::Review || mPanel==Sheet::Mix?Sheet::Contacts:
                          mPanel==Sheet::Presets?Sheet::Favorites:Sheet::None);
    else if(i==Action)
    {
        if(mPanel==Sheet::Favorites)open(Sheet::Presets);
        else if(mPanel==Sheet::Presets){mMix=mDraft;savePresets();open(Sheet::Favorites);}
        else if(mPanel==Sheet::Messages){open(Sheet::None);showConversations();}
        else if(mPanel==Sheet::Contacts)
        {
            if(!canPatch() || mPatched.empty())return hint("Choose up to three online friends");
            open(Sheet::Review);
        }
        else if(mPanel==Sheet::Review)confirm();
        else if(mPanel==Sheet::Mix){open(Sheet::None);LLFloaterReg::showInstance("aelo_volume_mixer");}
        else {open(Sheet::None);LLFloaterReg::showInstance("aelo_search_everything");}
    }
    else if(i==Option2 || i==Option3)
    {
        const char* setting=i==Option2?"AeloSwitchboardSounds":"AeloSwitchboardMotion";
        const bool on=!gSavedSettings.getBOOL(setting);
        gSavedSettings.setBOOL(setting,on);playSignature(on?"on":"off");
    }
    else if(i==Themes || i==ViewerSettings)
    {
        if(overlayOpen())open(Sheet::None);
        LLFloaterReg::showInstance(i==Themes?"aurexa_theme":"aelo_settings",LLSD(),true);
    }
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(repeated || mask!=MASK_NONE || (gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this)))return false;
    if(code==KEY_ESCAPE)
    {
        if(mDrag!=idle){cancelDrag();return true;}
        if(overlayOpen()){activate(Close);return true;}
        if(mPairing){clearPair();playSignature("close");return true;}
    }
    if(mPanel==Sheet::Favorites && mDrag==idle)
    {
        if(code>='1' && code<='5'){activate(Slot1+S32(code-'1'));return true;}
        if(code==KEY_UP || code==KEY_LEFT || code==KEY_DOWN || code==KEY_RIGHT)
        {
            const bool back=code==KEY_UP || code==KEY_LEFT;
            mRotary=mRotary<0?(back?4:0):(mRotary+(back?4:1))%5;
            mButton[Slot1+mRotary]->setFocus(true);
            playSignature("select",mRotary);return true;
        }
        if(code==KEY_RETURN && mRotary>=0 && mButton[Slot1+mRotary]->hasFocus())
        {activate(Slot1+mRotary);return true;}
    }
    if(mPanel==Sheet::Mix && LLVoiceClient::getInstance() && (code==KEY_LEFT || code==KEY_RIGHT))
    {
        for(S32 i=0;i<S32(mChannels.size());++i)if(mButton[Option1+i]->hasFocus())
        {
            gain(Option1+i,LLVoiceClient::getInstance()->getUserVolume(mChannels[i].id)+(code==KEY_LEFT?-.05f:.05f));
            return true;
        }
    }
    if((mRecall || mPanel==Sheet::Contacts) && (code==KEY_LEFT || code==KEY_RIGHT))
    {
        activate(code==KEY_LEFT?Previous:Next);return true;
    }
    return false;
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id==idle)
    {
        if(!overlayOpen())return false;
        if(!mSheet.rect(0,0,mPanel==Sheet::Favorites?428:300,sheetHeight()).pointInRect(x,y))open(Sheet::None);
        return true;
    }
    AurexaAudio::reserveSignatureClick();
    if(id==Tune && !overlayOpen())
    {
        open(Sheet::Favorites);mGrabX=x;mGrabY=y;mDrag=Tune;
        gFocusMgr.setMouseCapture(this);return true;
    }
    if(mPanel==Sheet::Favorites && dialHit(x,y)!=idle)
    {
        mDrag=id;mGrabX=x;mGrabY=y;mPulling=false;mRotary=id-Slot1;
        mLastAngle=phaseAt(x,y);mButton[id]->setFocus(true);gFocusMgr.setMouseCapture(this);
        return true;
    }
    if(!overlayOpen() && id>=Dial && id<=Dial8 && y<=mBay.rect(0,52,1,1).mTop)
    {
        // A click selects a jack. A drag is a preview until release, and
        // cannot replace a stored line without a separate numbered press.
        mDrag=id;mPulling=false;
        mLeadX=mGrabX=x;mLeadY=mGrabY=y;
        mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if(mPanel==Sheet::Mix && id>=Option1 && id<=Option3)
    {
        mDrag=id;mGain=gainAt(x);mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);return true;
    }
    return LLPanel::handleMouseDown(x,y,mask);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mDrag==idle)return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
    const S32 id=mDrag;
    const bool wheelTurn=winding();
    if(wheelTurn)dialTurn(x,y);
    const bool moved=mPulling || std::abs(x-mGrabX)+std::abs(y-mGrabY)>6;
    cancelDrag();
    if(!gFocusMgr.getAppHasFocus() || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())return true;
    if(id==Tune)
    {
        const S32 slot=hit(x,y);
        if(moved && slot>=Slot1 && slot<=Slot5)activate(slot);
        return true;
    }
    if(wheelTurn)
    {
        if((!moved && dialHit(x,y)==id) || (moved && onRing(x,y) && mAngle>=stopAngle(id-Slot1)-.23f))
            activate(id);
        return true;
    }
    if(id>=Dial && id<=Dial8)
    {
        const S32 target=hit(x,y);
        if(!mPower || overlayOpen() || target<Dial || target>Dial8)return true;
        if(target==id)
        {
            if(moved)return true;
            mPairing=true;mHintEnd=0.;selectDial(id-Dial);
            if(mFirst==idle)clearPair();
        }
        else
        {
            mFirst=id-Dial;mSecond=target-Dial;mPairing=true;
            mSignal=1.f;mLit=idle;mHintEnd=0.;playSignature("patch");
        }
        return true;
    }
    const auto& r=mBox[id];
    if(!r.isEmpty() && y>=r.mBottom-28 && y<=r.mTop+28)gain(id,gainAt(x));
    return true;
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(winding()){dialTurn(x,y);return true;}
    if(mDrag==Tune)
    {
        const S32 slot=hit(x,y);
        mRotary=slot>=Slot1 && slot<=Slot5?slot-Slot1:idle;
        return true;
    }
    if(wiring())
    {
        mLeadX=x;mLeadY=y;
        if(!mPulling && std::abs(x-mGrabX)+std::abs(y-mGrabY)>6){mPulling=true;playSignature("patch");}
        return true;
    }
    if(mDrag!=idle){mGain=gainAt(x);return true;}
    return LLPanel::handleHover(x,y,mask) || overlayOpen();
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mDrag!=idle || mPairing){cancelDrag();clearPair();playSignature("close");return true;}
    const auto id=hit(x,y);
    if(mPanel==Sheet::Mix && id>=Option1 && id<=Option3){gain(id,LLVoiceClient::VOLUME_DEFAULT);return true;}
    if(id==Mark){mMark=Message{};playSignature("off");return true;}
    if(id==Talk){LLFloaterReg::showInstance("chat_voice");return true;}
    if(id==Handset){open(Sheet::Messages);return true;}
    if(id>=Jack && id<Jack+pageSize)
    {
        if(const auto* person=row(id-Jack);person && !hideNames() && available(person->id))
            LLAvatarActions::showProfile(person->id);
        return true;
    }
    return LLPanel::handleRightMouseDown(x,y,mask) || overlayOpen();
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(mRecall)turn(mIndex+clicks);
    else if(mPanel==Sheet::Contacts && clicks)page(clicks>0?1:-1);
    return overlayOpen() || LLPanel::handleScrollWheel(x,y,clicks);
}

void Hud::layout()
{
    const bool stacked=mWidth<680,low=mHeight<472;
    const F32 s=llclamp(llmin((mWidth-22.f)/(stacked?548.f:880.f),
        (mHeight-(low?153.f:190.f))/(stacked?280.f:140.f)),.5f,1.f);
    const S32 board=(mWidth-ll_round(880*s))/2;
    const S32 bay=stacked?(mWidth-ll_round(548*s))/2:board+ll_round(144*s);
    const S32 side=stacked?(mWidth-ll_round(332*s))/2:board;
    // Retract the complete instrument behind the sill. The brass pull
    // stays attached to the same edge through a reversal or a resize.
    const S32 boardHeight=ll_round(140*s)*(stacked?2:1);
    const S32 inset=ll_round((1.f-WildCard::smooth(mExtension))*F32(boardHeight+5));
    const S32 base=10+ll_round(140*s)-inset;
    mBase={side,base,s};
    mBay={bay,base+(stacked?ll_round(140*s):0),s};
    mLinesPanel={stacked?side+ll_round(144*s):bay+ll_round(548*s),base,s};

    const S32 lip=ready()?llmin(248,mWidth-30):142;
    mPull=centered(mWidth/2,mBay.y+12,lip,30);
    // Only two instruments across the top. Keep the sign centered until
    // the phone reaches it, then let it slide right before scaling either.
    const bool wrap=mWidth<444 && mHeight>=480;
    const F32 hs=llclamp((mWidth-32.f)/(wrap?282.f:526.f),.5f,1.f);
    // The telephone hangs out of sight until it is needed, or rings.
    mCalls={10,mHeight-10+ll_round((1.f-mPhone)*126.f*hs),hs};
    const S32 signX=(mWidth-ll_round(282*hs))/2;
    mScreen={wrap?signX:llmax(signX,mCalls.rect(0,0,244,110).mRight+10),mHeight-(wrap?124:4),hs};
    const bool dial=mPanel==Sheet::Favorites;
    const S32 sw=dial?428:300;
    const F32 z=llclamp(llmin((mWidth-24.f)/F32(sw),(mHeight-28.f)/F32(sheetHeight())),.6f,1.08f);
    const S32 slide=ll_round((1.f-WildCard::smooth(mSlide))*14.f);
    const S32 sheetTop=dial?llmax(ll_round(300.f*z)+10,mHeight-ll_round(114*hs)-10):
                       (mHeight+ll_round(sheetHeight()*z))/2;
    mSheet={dial?12:(mWidth-ll_round(sw*z))/2,llmax(ll_round(sheetHeight()*z)+6,sheetTop-slide),z};
    std::fill_n(mBox,Count,LLRect());
    if(overlayOpen())
    {
        mBox[Close]=mSheet.rect(231,9,36,34);
        mBox[Action]=mSheet.rect(15,sheetHeight()-54,270,40);
        if(mPanel==Sheet::Favorites)
        {
            mBox[Close]=mSheet.rect(350,6,36,38);
            mBox[Action]=mSheet.rect(216,250,195,36);
            for(S32 i=0;i<5;++i)mBox[Slot1+i]=mSheet.rect(216,52+38*i,195,34);
        }
        if(mPanel==Sheet::Contacts)
        {
            mBox[Mixer]=mSheet.rect(18,49,127,34);
            mBox[Unplug]=mSheet.rect(155,49,127,34);
            for(S32 i=0;i<pageSize;++i)if(row(i))mBox[Jack+i]=mSheet.rect(18,89+45*i,264,42);
            if(mFriends.size()>pageSize)
            {
                mBox[Previous]=mSheet.rect(18,228,47,34);
                mBox[Next]=mSheet.rect(235,228,47,34);
            }
        }
        if(mPanel==Sheet::Messages && !mTape.empty() && !mPrivate)
        {
            mBox[Recall]=mSheet.rect(16,49,268,94);
            mBox[Previous]=mSheet.rect(16,149,60,38);
            mBox[Next]=mSheet.rect(224,149,60,38);
            mBox[Mark]=mSheet.rect(82,149,136,38);
        }
        if(mPanel==Sheet::Presets)
        {
            for(S32 i=0;i<5;++i)mBox[Slot1+i]=mSheet.rect(18+54*i,77,48,52);
            for(S32 i=0;i<15;++i)mBox[Pick+i]=mSheet.rect(17+90*(i%3),158+38*(i/3),86,34);
        }
        if(mPanel==Sheet::Tools)for(S32 i=0;i<setupRows;++i)mBox[Option1+i]=mSheet.rect(15,49+i*rowPitch,270,32);
        if(mPanel==Sheet::Mix)for(S32 i=0;i<S32(mChannels.size());++i)
            if(available(mChannels[i].id) && LLVoiceClient::getInstance() &&
                LLVoiceClient::getInstance()->isParticipant(mChannels[i].id))
                mBox[Option1+i]=mSheet.rect(20,65+46*i,258,26);
    }
    else
    {
        mBox[Alerts]=mScreen.rect(6,8,50,52);
        mBox[Location]=mScreen.rect(56,9,170,51);
        mBox[QuickSearch]=mScreen.rect(226,8,50,52);
        // The wheel starts at y=28. Its upper numbers must never key the mic.
        mBox[Talk]=mCalls.rect(12,1,121,27);
        mBox[Tune]=mCalls.rect(38,28,78,74);
        mBox[Handset]=mCalls.rect(135,17,96,26);
        mBox[Friends]=mCalls.rect(135,44,96,26);
        mBox[ready()?Connect:Power]=mPull;
        if(mPower && mExtension>=1.f)
        {
            mBox[QuickTools]=mBase.rect(18,14,111,56);
            mBox[LinkTools]=mBase.rect(18,70,111,34);
            mBox[Themes]=mBase.rect(18,104,111,28);
            for(S32 i=0;i<3;++i)mBox[Line1+i]=mLinesPanel.rect(9,18+34*i,158,32);
            for(S32 i=0;i<8;++i)mBox[Dial+i]=mBay.rect(12+i*66,15,62,82);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mBox[i].isEmpty();
        if(visible && mBox[i]!=mButton[i]->getRect())mButton[i]->setShape(mBox[i]);
        if(visible!=mButton[i]->getVisible())mButton[i]->setVisible(visible);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const auto now=LLFrameTimer::getElapsedSeconds();
    const bool focused=gFocusMgr.getAppHasFocus();
    const F32 dt=mNow>0. && focused?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    if(!focused || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount() ||
       mWidth!=getRect().getWidth() || mHeight!=getRect().getHeight())
    {
        cancelDrag();stopVoice();
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk])stopVoice();
    mWidth=getRect().getWidth();mHeight=getRect().getHeight();
    if(fresh || mUser!=gAgentID)
    {
        sleep();mUser=gAgentID;mNow=now;
        loadPresets();mHover=idle;std::fill_n(mOver,Count,0.f);
    }
    mMotion=gSavedSettings.getBOOL("AeloSwitchboardMotion") && AeloAppearance::tokens.premiumMotion &&
        !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    if(mMotion)
    {
        mClock+=dt;
        mSlide=llmin(1.f,mSlide+dt*6.f);
        mSignal=llmax(0.f,mSignal-dt*1.6f);
        mRing=llmax(0.f,mRing-dt*.96f);
        // Read the viewer's existing voice level only while transmitting.
        // With the mic closed, the needle reacts to the patch relay instead.
        auto* voice=LLVoiceClient::getInstance();
        const F32 level=voice && focused && voice->getUserPTTState() && voice->voiceEnabled() && gAgentID.notNull()?
            voice->getCurrentPower(gAgentID):0.f;
        const F32 target=llmax(.72f*mSignal+.07f,.46f*mRing);
        mNeedle+=(llmax(target,std::isfinite(level)?WildCard::unit(level*2.f):0.f)-mNeedle)*(1.f-std::exp(-dt*16.f));
    }
    else {mSignal=mRing=0.f;mSlide=1.f;mNeedle=.07f;}
    if(fresh){mPhone.reset();mBoard.reset();mPlace.reset();mPhone.until=mBoard.until=now+4.;}
    rest(mouse,covered,focused,now,dt);
    const bool raised=mPower && mBoard.out(now);
    const F32 raise=raised?1.f:0.f;
    mExtension=mMotion?WildCard::unit(mExtension+(raised?dt*4.3f:-dt*3.4f)):raise;
    if(mPower && focused && now>=mScanAt)
    {
        mScanAt=now+.24;
        for(S32 i=0;i<8;++i)
        {
            auto* window=permitted(wheel[i])?LLFloaterReg::findInstance(targets[i]):nullptr;
            mOpen[i]=window && window->isShown() && !window->isMinimized();
        }
    }
    if(!winding())
    {
        const F32 t=mMotion?WildCard::unit((mClock-mPressed)/.57f):1.f;
        mAngle=mReturn*(1.f-WildCard::smooth(t));
        if(t>=1.f)mPicked=idle;
    }
    const bool privacy=!focused || hideNames() || AurexaRLV::blocked("recvim") ||
        !pictureNotices() || RPTopBar::suppressNotificationPopups();
    if(mPrivate!=privacy){mPrivate=privacy;mRefresh=0.;if(privacy){clearTape();mRing=0.f;}}
    if(!canPatch() && (!mFriends.empty() || !mChannels.empty())){cancelDrag();refreshFriends();}
    if(now>=mRefresh && mDrag==idle)
    {
        mRefresh=now+.75;
        if(mRecall)refreshTape();
        if(mPanel==Sheet::Contacts || mPanel==Sheet::Mix || mPanel==Sheet::Review)refreshFriends();
        const S32 unread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        if(mMotion && !mPrivate && unread>mUnread)mRing=1.f;
        mUnread=unread;
        LLSD args;
        args["datetime"]=S32(time_corrected());
        mTime=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(mTime,args);
    }
    layout();
    const S32 hot=focused && !covered?hit(mouse.mX,mouse.mY):idle;
    if(hot!=mHover && hot!=idle && mDrag==idle && now>mCue)
    {
        playSignature("focus");mCue=now+.16;
    }
    if(mPanel==Sheet::Favorites && mDrag==idle && hot!=mHover && hot>=Slot1 && hot<=Slot5)
        mRotary=idle;
    mHover=hot;
    const F32 step=mMotion?1.f-std::exp(-dt*19.f):1.f;
    for(S32 i=0;i<Count;++i)
        mOver[i]+=((i==hot || (mButton[i]->hasFocus() && !mBox[i].isEmpty())?1.f:0.f)-mOver[i])*step;
    const F32 lift=mVoice?1.f:(mHover==Talk?.58f:0.f);
    mLift+=(lift-mLift)*step;
    mNote.step(!overlayOpen() && !mPairing && mDrag==idle && mExtension>=1.f && hot>=Dial && hot<=Dial8?hot:-1,dt,mMotion);
}
void Hud::rest(const LLCoordGL& mouse,bool covered,bool focused,F64 now,F32 dt)
{
    const S32 x=mouse.mX,y=mouse.mY;
    const bool here=focused && !covered;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mDrag!=idle;
    const LLRect casing(mBase.x-6,mPull.mTop,mWidth-mBase.x+6,0);
    const bool out=mExtension>.5f;
    const bool low=here && (SignatureRest::near_(mPull,x,y,out?24:16) || (out && SignatureRest::near_(casing,x,y,20)) || (y>=0 && y<5));
    const bool top=here && x<mWidth/2+170 && (y>=mHeight-(mPhone>.5f?132:6) || (x<26 && y>mHeight-120));
    // A call brings the telephone down by itself.
    mPhone.step(top,keep || mVoice || mRing>.03f,now,dt,mMotion,1.5f);
    if(mBoard.step(low,keep || mPairing,now,dt,mMotion,1.6f) && mPower)playSignature("wake");
    if(mPlace.step(now,dt) && !overlayOpen())playSignature("arrive");
}
// A departure board. Every leaf flips through a few letters and lands.
void Hud::flaps()
{
    if(!mPlace.standing())return;
    const F32 drop=mPlace.in(0.f,.45f),shown=mPlace.fade()*drop;
    LLWString name=utf8str_to_wstring(mPlace.name);
    if(name.size()>26)name.resize(26);
    const S32 count=llmax(1,S32(name.size()));
    const S32 cell=llclamp((mWidth-64)/count,11,30),tall=cell*3/2;
    const S32 span=llmax(cell*count+26,210),high=tall+46;
    const S32 cx=mWidth/2,top=mScreen.rect(0,0,282,64).mBottom-14+ll_round((1.f-drop)*70.f);
    const LLRect body(cx-span/2,top,cx+span/2,top-high);
    // Two chains, then the walnut case with its brass rim.
    for(S32 side:{-1,1})
        for(S32 i=0;i<5;++i)WildCard::plate(centered(cx+side*(span/2-22),top+3+i*5,3,4),1.5f,(i%2?brass:gold)%shown);
    LLRect rim(body);
    AurexaProfileDraw::rounded(rim,9.f,rgb(0x6d4426)%shown,rgb(0x2c1a0f)%shown);
    rim.stretch(-2);AurexaProfileDraw::rounded(rim,8.f,gold%shown,brass%shown);
    rim.stretch(-1);AurexaProfileDraw::rounded(rim,7.f,rgb(0x12302e)%shown,ink%shown);
    const S32 y=top-13-tall/2,left=cx-cell*count/2;
    for(S32 i=0;i<count;++i)
    {
        const F32 lands=.34f+.055f*i+.16f*SignatureRest::chance(i);
        const F32 beat=llmax(0.f,mPlace.age-.10f)/.075f;
        const bool done=mPlace.age>=lands || !mMotion;
        const std::string letter=done?wstring_to_utf8str(name.substr(i,1)):
            std::string(1,char('A'+S32(25.9f*SignatureRest::chance(i,S32(beat)))));
        const LLRect leaf(left+i*cell+1,y+tall/2,left+(i+1)*cell-1,y-tall/2);
        AurexaProfileDraw::rounded(leaf,3.f,rgb(0x46524e)%shown,rgb(0x1c2826)%shown);
        const F32 squash=done?1.f:llmax(.12f,std::abs(std::cos(F_PI*(beat-std::floor(beat)))));
        {
            const AurexaProfileDraw::Placed flip(F32(leaf.getCenterX()),F32(y),0.f,1.f,squash);
            WildCard::label(letter,0,0,cell,(done?ivory:mint)%shown,cell*.068f);
        }
        // The seam across the middle, and a flash as the leaf lands.
        gl_rect_2d(LLRect(leaf.mLeft,y+1,leaf.mRight,y),rgb(0x050c0c)%(.85f*shown));
        const F32 flash=done && mMotion?SignatureRest::unit(1.f-(mPlace.age-lands)/.30f):0.f;
        if(flash>0.f)AurexaProfileDraw::rounded(leaf,3.f,gold%(.42f*flash*shown),gold%(.10f*flash*shown));
    }
    WildCard::label(mPlace.detail,cx,body.mBottom+16,span-40,mint%(mPlace.in(.5f,.5f)*shown),.95f);
    for(S32 side:{-1,1})
    {
        const F32 glow=mMotion?.5f+.5f*std::cos(mClock*6.f+side):1.f;
        AurexaProfileDraw::ellipse(centered(cx+side*(span/2-13),body.mBottom+16,7,7),mix(rgb(0x6e4526),gold,glow)%shown);
    }
}

void Hud::panelTrim(const PanelSpace& p,S32 width,S32 h)
{
    // Scale only the uninterrupted center enamel and straight brass rails.
    constexpr S32 sx[]={0,22,108,130},sy[]={0,22,106,128};
    const S32 u[]={0,22,width-22,width},v[]={0,22,h-22,h};
    for(S32 i=0;i<3;++i)for(S32 j=0;j<3;++j)
        mAtlas.draw(p.rect(u[i],v[j],u[i+1]-u[i],v[j+1]-v[j]),
                    890+3*sx[i],1640+3*sy[j],3*(sx[i+1]-sx[i]),3*(sy[j+1]-sy[j]));
}

void Hud::drawDial(const PanelSpace& p,S32 cx,S32 cy,F32 scale,S32 active)
{
    const auto area=[&](F32 x,F32 y,F32 w,F32 h){
        return p.rectF(F32(cx)+x*scale,F32(cy)+y*scale,w*scale,h*scale);
    };
    // Draw the five caps upright as they travel around the moving finger wheel.
    const F32 angle=(mMotion || winding())?mAngle:0.f;
    mAtlas.draw(area(-96,-96,192,192),1300,1300,720,720);
    mAtlas.draw(area(-99,-99,198,198),480,1640,396,396,1.f,-angle);
    for(S32 i=0;i<5;++i)
    {
        const F32 a=notch(i)+angle;
        mAtlas.draw(area(68.f*std::cos(a)-15.f,68.f*std::sin(a)-15.f,30.f,30.f),660+i%3*94,1088+i/3*94,90,90);
    }
    if(active>=0 && active<5)
    {
        const F32 a=notch(active)+angle;
        AurexaProfileDraw::ellipse(area(68.f*std::cos(a)-15.f,68.f*std::sin(a)-15.f,30.f,30.f),mint%.49f);
    }
    mAtlas.draw(area(52,48,42,35),1740,880,250,210);
}

void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    if(box.isEmpty())return;
    const auto& p=mCalls;
    const S32 drop=down && mMotion?1:0;
    if(over || down)
        WildCard::plate(p.rect(137,74+drop,90,20),4.f,mint%(down?.86f:.56f));
    AurexaProfileDraw::ellipse(p.rect(140,75+drop,14,14),ink);
    AeloRPDraw::icon(Icon::Apps,p.rect(142,77+drop,10,10),over?mint:ivory);
    text(p,"All tools",191,84+drop,70,ink,.92f,true);
    if(over)WildCard::plate(p.rect(166,91,50,2),1.f,ink);
}

void Hud::drawHeader()
{
    const auto& p=mScreen;
    art(p,0,0,0,880,282,64);
    art(mCalls,0,0,480,1300,244,110);
    const auto* region=gAgent.getRegion();
    const std::string place=AurexaRLV::blocked("showloc")?"Location hidden":region?region->getName():"Connecting…";
    text(p,place,141,28,148,mOver[Location]>.2f?mint:ivory,1.f,true);
    text(p,mTime,141,45,130,mint,.85f,true,true);

    // The outer telltale tracks the heading while the two end caps operate
    // the bell and the directory search. Keep the bell's hit circle fixed.
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    const F32 heading=std::atan2(forward.mV[0],forward.mV[1]);
    AurexaProfileDraw::ellipse(p.rectF(30.f+17.f*std::sin(heading),32.f-17.f*std::cos(heading),6,6),mint);
    const F32 tilt=mMotion?mOver[Alerts]*std::sin(10.f*mClock)*1.5f:0.f;
    AeloRPDraw::icon(Icon::Bell,p.rectF(25.f+tilt,28,16,16),mOver[Alerts]>.2f?mint:ivory);
    const S32 lens=18+ll_round(mOver[QuickSearch]*3.f);
    AeloRPDraw::icon(Icon::Search,p.rect(249-lens/2,35-lens/2,lens,lens),ivory);

    // Hold the actual receiver to talk. It rises off the cradle and the
    // capsule inside the grip carries the mic light, including latched voice.
    auto* voice=LLVoiceClient::getInstance();
    const bool enabled=voice && voice->voiceEnabled();
    const bool live=enabled && voice->getUserPTTState();
    const bool pending=mUnread>0 && !mPrivate;
    const F32 bell=mMotion && !mPrivate?mRing:0.f;
    const F32 lift=mMotion?6.f*llmax(mLift,bell*.65f):0.f;
    const F32 rock=-.055f*std::sin(mClock*25.f)*bell;
    mAtlas.draw(mCalls.rectF(13,4.f-lift,119,37),0,1080,645,200,1.f,rock);
    const S32 grip=ll_round(14.f-lift);
    WildCard::plate(mCalls.rect(47,grip-8,53,16),7.f,live?mint:rgb(0x471912));
    AeloRPDraw::icon(Icon::Voice,mCalls.rect(51,grip-6,12,12),live?ink:ivory);
    text(mCalls,live?"LIVE":enabled?"Talk":"Off",80,grip,32,live?ink:ivory,.78f,true);
    drawDial(mCalls,77,64,.36f,mPicked);
    AurexaProfileDraw::ellipse(mCalls.rect(64,51,26,26),mOver[Tune]>.15f?mint:ivory);
    if(mCalls.scale>=.84f)text(mCalls,"Dial",77,64,26,ink,.72f,true);
    else AeloRPDraw::icon(Icon::Star,mCalls.rect(70,57,14,14),ink);
    for(S32 i=0;i<2;++i)
    {
        const S32 y=30+27*i;
        AeloRPDraw::icon(i?Icon::People:Icon::Chat,mCalls.rect(141,y-6,12,12),ivory);
        const std::string caption=i?"Friends":pending?
            "Chat "+(mUnread>99?std::string("99+"):std::to_string(mUnread)):"Chat";
        text(mCalls,caption,191,y,70,ink,.92f,true);
    }
    lamp(mCalls,124,83,pending?.69f+(mMotion?.28f*std::cos(mClock*7.f):0.f):.12f+.66f*bell);
    // Local sheets suspend the shared hit target. Keep its engraving intact.
    if(overlayOpen())drawAllTools(directory(),false,false);
}


void Hud::drawFavorites()
{
    const auto& p=mSheet;
    mAtlas.draw(p.rect(25,10,374,32),0,1780,468,80);
    text(p,"MY TOOLS    /    SPEED DIAL",204,26,290,ink,1.f,true,true);
    AeloRPDraw::icon(Icon::Close,p.rect(360,18,16,16),ink);
    const S32 active=mRotary>=0?mRotary:mHover>=Slot1 && mHover<=Slot5?mHover-Slot1:idle;
    drawDial(p,110,149,1.f,active);
    text(p,winding()?"Turn to the stop":"Click a number or turn",110,258,186,ivory,.92f,true);
    text(p,winding()?(mAngle>=stopAngle(mDrag-Slot1)-.23f?"Release to open":"Reverse to cancel"):"clockwise to the stop",110,272,186,winding()?mint:ivory,.92f,true);
    for(S32 i=0;i<5;++i)
    {
        const auto& key=keys[mMix[i]];
        const S32 y=52+38*i;
        const bool lit=i==active;
        const auto& r=mBox[Slot1+i];
        if(!mAtlas.draw(r,0,1780,468,80))WildCard::plate(r,4.f,ivory);
        AurexaProfileDraw::ellipse(p.rect(227,y+6,22,22),lit?mint:ink);
        text(p,std::to_string(i+1),238,y+17,19,lit?ink:ivory,1.f,true);
        AeloRPDraw::icon(key.icon,p.rect(257,y+9,16,16),ink);
        text(p,key.name,281,y+17,118,ink,.96f);
        if(lit)WildCard::plate(p.rect(255,y+27,139,2),1.f,rgb(0x297469));
    }
    WildCard::plate(mBox[Action],5.f,mint);
    text(p,"Edit My tools",313,268,182,ink,1.f,true);
}



// Share a socket by fitting smaller plugs side by side. The three separate
// catenaries flatten into lanes along the bottom of the instrument.
void Hud::drawLead(S32 index,S32 from,S32 to,bool front,bool loose)
{
    const auto& p=mBay;
    const auto lane=[&](S32 jack,bool& shared)
    {
        S32 count=0,rank=idle;
        for(S32 n=0;n<3;++n)
        {
            if(mLines[n][0]!=jack && mLines[n][1]!=jack)continue;
            if(n==index)rank=count;
            ++count;
        }
        shared=count>1;
        return rank==idle?0.f:(rank-.5f*(count-1))*11.f;
    };
    bool firstShared=false,secondShared=false;
    const F32 scale=p.scale;
    const F32 snap=mMotion && front && mLit==index?mSignal:0.f;
    const F32 jump=std::sin(snap*9.42f)*snap*3.f;
    const F32 ax=p.x+(43.f+from*66+lane(from,firstShared))*scale,ay=p.y-(94.f+jump)*scale;
    const F32 bx=loose?llclamp(F32(mLeadX),14.f,mWidth-14.f):p.x+(43.f+to*66+lane(to,secondShared))*scale;
    const F32 by=loose?llclamp(mLeadY-22.f*scale,8.f,mHeight-36.f*scale):p.y-(94.f+jump)*scale;
    const F32 t=mClock*2.513274f+index*2.15f;
    const F32 sway=mMotion?scale*(1.7f*std::sin(t)+5.f*snap*std::sin(16.f*snap)):0.f;
    const F32 sag=scale*(14.f+10.f*index+(mMotion?1.1f*std::sin(t*2.f):0.f)+jump);
    const F32 shine=front?1.f:.88f;
    const auto& color=cable[index];
    constexpr S32 n=56;
    struct Point { F32 x,y,nx,ny; };
    Point path[n+1];
    for(S32 i=0;i<=n;++i)
    {
        const F32 u=F32(i)/n,v=u*u*(3.f-2.f*u),edge=2.f*u-1.f;
        const F32 sq=edge*edge,flow=1.f-sq*sq*sq;
        auto& q=path[i];
        q.x=ax+(bx-ax)*v+sway*flow;
        q.y=ay+(by-ay)*v-sag*flow;
    }
    for(S32 i=0;i<=n;++i)
    {
        const auto& a=path[llmax(0,i-1)];
        const auto& b=path[llmin(n,i+1)];
        const F32 dx=b.x-a.x,dy=b.y-a.y,k=scale/llmax(.01f,std::hypot(dx,dy));
        path[i].nx=-dy*k;path[i].ny=dx*k;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex=[&](S32 i,F32 d){const auto& q=path[i];gGL.vertex2f(q.x+q.nx*d,q.y+q.ny*d);};
    const auto segment=[&](S32 i,F32 a,F32 b,F32 c,F32 d){
        vertex(i,a);vertex(i+1,c);vertex(i,b);
        vertex(i+1,c);vertex(i+1,d);vertex(i,b);
    };
    const auto band=[&](F32 u,F32 v,const LLColor4& inkColor){
        gGL.color4fv(inkColor.mV);
        for(S32 i=0;i<n;++i)segment(i,u,v,u,v);
    };
    band(-4.5f,4.5f,rgb(0x090c0b));
    band(-3.35f,3.35f,color%shine);
    band(-2.8f,-1.2f,rgb(0x1b1510)%.42f);
    band(1.2f,2.45f,braid[index]%(.64f*shine));
    gGL.color4f(.09f,.04f,.02f,.57f);
    for(S32 i=0;i<n;i+=2)segment(i,-3.f,-1.6f,1.4f,3.f);
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
    if(front && mMotion)
    {
        const auto& lit=path[llclamp(ll_round(std::fmod(mClock*1.8f,1.f)*F32(n)),0,n)];
        const auto size=ll_round(42.f*scale);
        mAtlas.draw(centered(ll_round(lit.x),ll_round(lit.y),size,size),1490,580,192,192,.95f);
    }
    if(!front && mMotion && !loose)
    {
        // Three beads of light on their way through the braid.
        for(S32 b=0;b<3;++b)
        {
            const F32 u=std::fmod(mClock*.22f+b/3.f+index*.17f,1.f)*F32(n-1);
            const S32 k=llclamp(S32(u),0,n-1);
            const F32 f=u-F32(k),x=path[k].x+(path[k+1].x-path[k].x)*f,y=path[k].y+(path[k+1].y-path[k].y)*f;
            SignatureRest::glow(x,y,11.f*scale,11.f*scale,braid[index]%.62f);
            WildCard::plate(centered(ll_round(x),ll_round(y),llmax(2,ll_round(3.f*scale)),llmax(2,ll_round(3.f*scale))),1.5f,rgb(0xfff6d8)%.85f);
        }
    }
    const auto ferrule=[&](F32 x,F32 y,bool shared)
    {
        if(shared)
        {
            const LLRect collar=centered(ll_round(x),ll_round(y+6.5f*scale),ll_round(8.f*scale),ll_round(17.f*scale));
            WildCard::plate(collar,2.f,rgb(0x090c0b));
            WildCard::plate(centered(collar.getCenterX(),collar.getCenterY(),ll_round(5.f*scale),collar.getHeight()),1.f,color);
        }
        const F32 k=shared?.5f*scale:scale;
        const auto bounds=centered(ll_round(x),ll_round(y+(shared?18.5f:15.f)*scale),ll_round(24.f*k),ll_round(38.f*k));
        mAtlas.draw(bounds,1060+index*140,580,120,190);
    };
    ferrule(ax,ay,firstShared);ferrule(bx,by,secondShared);
}

void Hud::drawPull()
{
    const bool pair=ready();
    const S32 id=pair?Connect:Power;
    const bool down=mButton[id]->hasMouseCapture();
    auto tab=mPull;
    if(mMotion && down)tab.mTop-=2;
    // The catch rises from the top rail; the casing covers its bottom lip.
    auto socket=tab;socket.stretch(2);
    WildCard::plate(socket,6.f,rgb(0x311e11));
    if(mExtension>0.f)
        for(S32 x:{tab.mLeft+11,tab.mRight-11})
            AurexaProfileDraw::rounded(centered(x,tab.mBottom,12,16),2.f,ivory,brass);
    if(!mAtlas.draw(tab,0,1780,468,80))WildCard::plate(tab,5.f,ivory);
    const S32 y=tab.getCenterY();
    if(pair)
    {
        const std::string label=std::string("Open once  ·  ")+dials[mFirst]+" + "+dials[mSecond];
        WildCard::label(label,mPull.getCenterX(),y,tab.getWidth()-34,ink,.92f);
    }
    else
    {
        const S32 x=tab.mLeft+24,d=mPower && mBoard.out(mNow)?3:-3;
        gl_line_2d(x-5,y+d,x,y-d,ink);
        gl_line_2d(x,y-d,x+5,y+d,ink);
        WildCard::label(!mPower?"Open board":mBoard.out(mNow)?"Fold board":"Switchboard",tab.getCenterX()+8,y,98,ink,.87f);
    }
    if(mOver[id]>.01f || pair)
        WildCard::plate(LLRect(tab.mLeft+17,tab.mBottom+6,tab.mRight-17,tab.mBottom+4),1.f,
                        pair?rgb(0x197669):ink%mOver[id]);
}

// A glass valve. Its wire glows with the meter and warms the wood below.
void Hud::valve(F32 x,F32 base,F32 size,F32 heat,S32 index)
{
    const F32 flick=mMotion?.88f+.08f*std::sin(mClock*7.1f+index*2.3f)+.04f*std::sin(mClock*17.f+index):1.f;
    const F32 lit=SignatureRest::unit(heat*flick);
    const S32 w=ll_round(15.f*size),h=ll_round(29.f*size),cx=ll_round(x),b=ll_round(base);
    SignatureRest::glow(x,base+h*.45f,w*2.1f,h*1.05f,rgb(0xff8f32)%(.50f*lit));
    const LLRect glass(cx-w/2,b+h,cx+(w+1)/2,b);
    AurexaProfileDraw::rounded(glass,w*.5f,rgb(0xfff3dc)%.62f,rgb(0xc98f4e)%.55f);
    LLRect inner(glass);inner.stretch(-1);
    AurexaProfileDraw::rounded(inner,w*.5f-1.f,rgb(0x1c2a27)%.78f,mix(rgb(0x1b130c),rgb(0xd9601c),.80f*lit)%.88f);
    // Plate, grid and the wire itself.
    gl_rect_2d(LLRect(cx-w/4,b+h*2/3,cx+w/4,b+h/4),rgb(0x39423f)%.85f);
    for(S32 k:{-1,1})
    {
        const S32 at=cx+k*llmax(1,w/7);
        gl_rect_2d(LLRect(at,b+h*3/4,at+1,b+h/5),mix(rgb(0x7a2c0c),rgb(0xffd98a),lit));
    }
    SignatureRest::glow(x,base+h*.45f,w*.55f,h*.42f,rgb(0xffc56a)%(.85f*lit));
    gl_rect_2d(LLRect(cx-w/3,b+h-4,cx-w/3+1,b+h/3),rgb(0xffffff)%.45f);
    AurexaProfileDraw::rounded(LLRect(cx-w/2-1,b+4,cx+(w+1)/2+1,b-3),2.f,gold,brass);
    gl_rect_2d(LLRect(cx-w/2,b+1,cx+(w+1)/2,b),rgb(0x5a3a22));
}
// The bell of the telephone, as rings in the air.
void Hud::calling()
{
    if(!mMotion || mRing<=.03f || mPrivate)return;
    const auto at=mCalls.rect(72,18,0,0);
    for(S32 k=0;k<3;++k)
    {
        const F32 u=std::fmod(mClock*1.1f+k/3.f,1.f),radius=(34.f+46.f*u)*mCalls.scale,a=mRing*(1.f-u)*std::sin(F_PI*llmin(1.f,u*3.f+.2f));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<=22;++i)
        {
            const F32 angle=-2.75f+2.35f*i/22.f,c=std::cos(angle),s=std::sin(angle);
            const F32 thick=1.6f*std::sin(F_PI*i/22.f)+.3f;
            gGL.color4fv((gold%a).mV);
            gGL.vertex2f(at.mLeft+(radius+thick)*c,at.mTop+(radius+thick)*s);
            gGL.vertex2f(at.mLeft+(radius-thick)*c,at.mTop+(radius-thick)*s);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::drawConsole()
{
    const auto& p=mBay;
    if(mExtension>.6f && mBay.x>mBase.x)
    {
        // Seven valves stand behind the rail, four on one end and three on the other.
        const F32 stand=mBase.rect(0,0,0,0).mTop-3.f,size=1.45f*mBase.scale*llmin(1.f,(mExtension-.6f)*4.f);
        for(S32 i=0;i<7;++i)
        {
            const auto at=i<4?mBase.rect(30+28*i,0,0,0):mLinesPanel.rect(52+34*(i-4),0,0,0);
            const F32 busy=focusHeat(i);
            valve(F32(at.mLeft),stand,size*(i%2?.86f:1.f),.66f+.42f*mNeedle+busy,i);
        }
    }
    art(p,0,0,0,0,548,140);
    art(mBase,0,0,0,438,144,140);
    art(mLinesPanel,0,0,460,438,188,140,ivory);
    {
        // The meter is lit from inside and breathes with the needle.
        const auto glass=mBase.rect(74,38,0,0);
        const F32 heat=.34f+.36f*mNeedle+(mMotion?.05f*std::sin(mClock*2.1f):0.f);
        SignatureRest::glow(F32(glass.mLeft),F32(glass.mTop),58.f*mBase.scale,34.f*mBase.scale,rgb(0xffb65c)%heat);
    }
    mAtlas.draw(mBase.rect(35,26,78,78),0,1300,468,468,1.f,.94f-1.88f*mNeedle);
    // The meter glass opens the operator settings. The engraved theme
    // plate covers the old printed instruction below the patch selector.
    AeloRPDraw::icon(Icon::Settings,mBase.rect(30,49,15,15),ink);
    if(mOver[QuickTools]>.1f)
    {
        WildCard::plate(mBase.rect(48,49,61,15),3.f,ivory);
        text(mBase,"Settings",78,56,58,ink,.8f,true);
    }
    if(!mAtlas.draw(mBase.rect(24,104,101,22),137,667,226,75))
        WildCard::plate(mBase.rect(24,104,101,22),2.f,ink);
    const auto themeInk=mOver[Themes]>.2f?mint:ivory;
    AeloRPDraw::icon(Icon::Palette,mBase.rect(38,108,14,14),themeInk);
    text(mBase,"Themes",79,115,58,themeInk,.9f,true);
    const bool connecting=mPairing || (wiring() && mPulling);
    lamp(mBase,36,89,connecting?.98f:.14f+.6f*mOver[LinkTools]);
    text(mBase,mPairing?"Cancel":"Patch",80,89,73,connecting?mint:ivory,1.f,true);
    const S32 socket=wiring()?hit(mLeadX,mLeadY):idle;
    S32 focus=mHover>=Line1 && mHover<=Line3?mHover-Line1:mSignal>.01f?mLit:idle;
    if(!connecting && mHover>=Dial && mHover<=Dial8)
    {
        const S32 jack=mHover-Dial;
        for(S32 i=0;i<3;++i)
            if(mLines[i][0]==jack || mLines[i][1]==jack){focus=i;break;}
    }
    const bool save=mPairing && mSecond!=idle;
    for(S32 i=0;i<8;++i)
    {
        const S32 x=43+i*66;
        const bool active=mFirst==i || mSecond==i || mDrag==Dial+i || socket==Dial+i ||
            (focus!=idle && (mLines[focus][0]==i || mLines[focus][1]==i));
        const bool heated=active || mOver[Dial+i]>.28f;
        const bool down=gFocusMgr.getMouseCapture()==mButton[Dial+i];
        const S32 drop=mMotion?(down?2:-ll_round(mOver[Dial+i]*2.f)):0;
        if(!mAtlas.draw(p.rect(x-30,18+drop,60,33),heated?1320:1060,438,240,132))
            WildCard::plate(p.rect(x-29,18,58,32),3.f,ivory);
        // A lit key throws its light on the panel and lifts its picture.
        const F32 reach=mOver[Dial+i];
        if(mMotion && (heated || mOpen[i]))
        {
            const auto at=p.rect(x,52,0,0);
            SignatureRest::glow(F32(at.mLeft),F32(at.mTop),44.f*p.scale,22.f*p.scale,(heated?mint:gold)%(.20f+.28f*reach));
        }
        const S32 art_=13+ll_round(2.f*reach);
        AeloRPDraw::icon(keys[wheel[i]].icon,p.rect(x-art_/2,26+drop-art_/2,art_,art_),heated?rgb(0x0b3a35):ink);
        text(p,dials[i],x,40+drop,53,ink,.80f,true);
        if(mOpen[i])WildCard::plate(p.rect(x-11,48+drop,22,2),1.f,rgb(0x156052));
        const F32 wave=mMotion?.5f+.5f*std::cos(mClock*2.513274f-i*.71f):0.f;
        lamp(p,x+23,72,heated?1.f:mOpen[i]?.78f+.2f*wave:.09f+.36f*wave*wave*wave*wave);
    }
    for(S32 i=0;i<3;++i)
    {
        const auto& pair=mLines[i];
        const S32 y=34+i*34;
        if(focus==i)WildCard::plate(mLinesPanel.rect(47,y+10,94,2),1.f,cable[i]);
        if(save)text(mLinesPanel,"Save to line "+std::to_string(i+1),94,y,104,ink,.92f,true);
        else
        {
            for(S32 side=0;side<2;++side)
            {
                const S32 at=side?98:42;
                AeloRPDraw::icon(keys[wheel[pair[side]]].icon,mLinesPanel.rect(at,y-6,12,12),ink);
                text(mLinesPanel,dials[pair[side]],at+30,y,34,ink,.76f,true);
            }
            text(mLinesPanel,"+",92,y,10,ink,.8f,true);
        }
        lamp(mLinesPanel,154,y,save || focus==i?1.f:.13f);
    }
    // Multiple shortcuts may share a socket. The selected pair is always
    // routed on top, and a working lead never alters a saved line.
    for(S32 i=0;i<3;++i)if(focus!=i)drawLead(i,mLines[i][0],mLines[i][1],false);
    if(focus!=idle)drawLead(focus,mLines[focus][0],mLines[focus][1],true);
    if(wiring() && mPulling)
    {
        const bool target=socket>=Dial && socket<=Dial8 && socket!=mDrag;
        drawLead(1,mDrag-Dial,target?socket-Dial:idle,true,!target);
    }
    else if(save)drawLead(1,mFirst,mSecond,true);
    else if(mFirst!=idle)mAtlas.draw(p.rect(31+66*mFirst,60,24,38),1200,580,120,190);
    if(overlayOpen() || mNow<mHintEnd || mPull.mTop+31>=mScreen.y-ll_round(mScreen.scale*64.f))return;
    std::string guide;
    if(wiring() && mPulling)guide="Release over another socket to connect the tools";
    else if(save)guide="Open once or save to a numbered line";
    else if(mPairing)guide=mFirst==idle?"Choose two keys, then a line to save them":
        std::string(dials[mFirst])+"   +   Choose a second tool";
    else if(mHover>=Dial && mHover<=Dial8)
    {
        // What the key does first. Wait a little longer for the trick.
        const char* line=SignatureRest::about(labels[mHover]);
        guide=std::string(keys[wheel[mHover-Dial]].name)+"   ·   "+
            (line && mNote.wait<2.6f?line:"Drag from a socket to pair");
    }
    else if(mHover>=Line1 && mHover<=Line3)
    {
        const auto& pair=mLines[mHover-Line1];
        guide=std::string("Open ")+keys[wheel[pair[0]]].name+" + "+keys[wheel[pair[1]]].name;
    }
    if(!guide.empty())
    {
        const S32 width=llmin(mWidth-20,LLFontGL::getFontSansSerifBold()->getWidth(guide)+58);
        const auto r=centered(mWidth/2,mPull.mTop+18,width,28);
        LLRect edge(r);edge.translate(0,-3);
        AurexaProfileDraw::rounded(edge,7.f,ink%.45f,ink%.45f);
        AurexaProfileDraw::rounded(r,7.f,rgb(0x6d4426),rgb(0x2c1a0f));
        edge=r;edge.stretch(-1);AurexaProfileDraw::rounded(edge,6.f,gold,brass);
        edge.stretch(-1);AurexaProfileDraw::rounded(edge,5.f,rgb(0x1a3f3b),ink);
        for(S32 side:{-1,1})
        {
            const S32 x=r.getCenterX()+side*(width/2-12);
            AurexaProfileDraw::ellipse(centered(x,r.getCenterY(),6,6),gold,brass);
            gl_rect_2d(centered(x,r.getCenterY(),4,1),rgb(0x5a3a22));
        }
        WildCard::label(guide,r.getCenterX(),r.getCenterY(),width-34,ivory,.94f);
    }
}


void Hud::drawPresets()
{
    const auto& p=mSheet;
    text(p,"1   Choose a key",20,61,255,ivory,.95f);
    for(S32 i=0;i<5;++i)
    {
        const auto& k=keys[mDraft[i]];
        const auto& r=mBox[Slot1+i];
        const S32 cx=42+54*i;
        WildCard::plate(p.rect(18+54*i,81,48,52),4.f,rgb(0x0c0b09));
        AurexaProfileDraw::rounded(r,4.f,i==mSlot?gold:ivory,i==mSlot?orange:rgb(0xba8348));
        AeloRPDraw::icon(k.icon,p.rect(cx-9,86,18,18),ink);
        text(p,k.caption,cx,116,44,ink,.81f,true);
    }
    text(p,"2   Assign a tool or swap keys",20,146,258,ivory,.95f);
    constexpr const char* names[]={"Inventory","Outfits","Sky","Photo","Chat","Pose","Weather","Graphics",
                                  "Sessions","Creator","People","Places","Alerts","Volume","Shop"};
    static_assert(std::size(names)==std::size(keys));
    for(S32 i=0;i<S32(std::size(keys));++i)
    {
        const auto& r=mBox[Pick+i];
        const auto used=std::find(mDraft.begin(),mDraft.end(),i);
        const bool selected=mDraft[mSlot]==i;
        const bool assigned=used!=mDraft.end();
        WildCard::plate(r,3.f,selected?mint:assigned?rgb(0x34534b):rgb(0x324d48));
        const S32 x=17+90*(i%3),y=158+38*(i/3);
        text(p,names[i],x+43,y+17,80,selected?ink:ivory,.89f,true);
        if(assigned && !selected)WildCard::plate(p.rect(x+29,y+29,28,2),1.f,mint);
    }
}

void Hud::drawSheet()
{
    const auto& p=mSheet;
    const bool review=mPanel==Sheet::Review;
    const bool mixing=mPanel==Sheet::Mix;
    art(p,19,6,950,1080,262,41,ivory);
    const char* title=review?"Confirm conversation":mixing?"Voice levels":mPanel==Sheet::Contacts?"Friends":
        mPanel==Sheet::Presets?"Edit favorites":mRecall?"Message recall":"Switchboard";
    text(p,title,38,26,190,ink,1.1f);
    AeloRPDraw::icon(Icon::Close,p.rect(241,18,16,16),ink);
    auto keycap=[&](const LLRect& r,bool lit)
    {
        AurexaProfileDraw::rounded(r,5.f,lit?mint:brass,ink);
        LLRect inner(r);inner.stretch(-1);
        AurexaProfileDraw::rounded(inner,4.f,lit?mint:rgb(0x28564b),lit?rgb(0x6cdbc5):rgb(0x102922));
    };
    const auto option=[&](S32 id,const std::string& value,bool lit=false)
    {
        const auto& r=mBox[id];if(r.isEmpty())return;
        keycap(r,lit);WildCard::label(value,r.getCenterX(),r.getCenterY(),r.getWidth()-8,lit?ink:ivory,.94f);
    };
    if(mPanel==Sheet::Contacts)
    {
        option(Mixer,"Voice levels");option(Unplug,"Clear");
        if(!hideNames() && gFocusMgr.getAppHasFocus() && canPatch())
        {
            if(mFriends.empty())text(p,"No friends online",150,146,244,ivory,1.f,true);
            for(S32 i=0;i<pageSize;++i)if(const auto* person=row(i))
            {
                const S32 n=linked(person->id);
                keycap(mBox[Jack+i],n>=0);
                text(p,person->who,36,110+45*i,194,n>=0?ink:ivory);
                text(p,n>=0?"−":"+",254,110+45*i,26,n>=0?ink:mint,1.3f,true);
            }
            option(Previous,"‹");option(Next,"›");
            text(p,std::to_string(mPatched.size())+" / 3 selected",150,245,160,mint,.93f,true);
        }
        else text(p,"Friends unavailable",150,146,246,ivory,1.f,true);
    }
    else if(mRecall)
    {
        if(!mPrivate && !mTape.empty())
        {
            keycap(mBox[Recall],false);
            const auto& msg=mTape[mIndex];
            text(p,msg.who,26,68,182,mint);
            text(p,msg.time,248,68,60,gold,.83f,true);
            text(p,msg.text,26,95,245,ivory);
            text(p,"Open chat   ·   "+std::to_string(mIndex+1)+" / "+std::to_string(mTape.size()),26,123,248,mint,.87f);
            option(Previous,"‹");option(Next,"›");option(Mark,mMark.session.isNull()?"Mark":mMark.matches(msg)?"Clear mark":"Go to mark");
        }
        else text(p,mPrivate?"Hidden by privacy settings":"No recent messages",150,110,256,ivory,1.f,true);
    }
    else if(mPanel==Sheet::Presets)drawPresets();
    else if(mixing)
    {
        if(!hideNames() && gFocusMgr.getAppHasFocus())
        {
            if(mChannels.empty())text(p,"No friends to mix",150,119,238,ivory,1.f,true);
            for(S32 n=0;n<S32(mChannels.size());++n)
            {
                const auto& who=mChannels[n];
                const S32 y=59+46*n;
                text(p,who.who,26,y,152,ivory);
                const bool live=!mBox[Option1+n].isEmpty();
                const F32 v=mDrag==Option1+n?mGain:live?LLVoiceClient::getInstance()->getUserVolume(who.id):0.f;
                text(p,live?std::to_string(ll_round(100*v))+"%":"No voice",240,y,82,live?mint:gold,.87f,true,true);
                WildCard::plate(p.rect(30,y+17,235,5),2.f,rgb(0x110f0c));
                if(!live)continue;
                WildCard::plate(p.rectF(30,F32(y+17),235*v,5),2.f,cable[n]);
                AurexaProfileDraw::rounded(p.rectF(23+235*v,F32(y+11),14,17),2.f,ivory,rgb(0xb4956b));
            }
        }
    }
    else if(review)
    {
        text(p,mPatched.size()>1?"Start a group chat with":"Start a direct chat with",25,65,250,gold);
        if(gFocusMgr.getAppHasFocus() && canPatch())for(S32 i=0;i<S32(mPatched.size());++i)
        {
            const auto& who=mPatched[i];
            const S32 y=94+32*i;
            AurexaProfileDraw::ellipse(p.rect(26,y-5,10,10),ivory,cable[i]);
            LLAvatarName name;
            const std::string user=LLAvatarNameCache::get(who.id,&name)?name.getUserName():"";
            text(p,who.who,46,y-6,230,ivory);
            text(p,user,46,y+7,230,ivory%.75f,.8f,false,true);
        }
    }
    else
    {
        const bool enabled[]={false,bool(gSavedSettings.getBOOL("AeloSwitchboardSounds")),bool(gSavedSettings.getBOOL("AeloSwitchboardMotion"))};
        for(S32 i=0;i<setupRows;++i)
        {
            const S32 y=65+i*rowPitch;
            keycap(mBox[Option1+i],false);text(p,labels[Option1+i],27,y,209,ivory);
            if(i==1 || i==2)text(p,enabled[i]?"ON":"OFF",257,y,34,enabled[i]?mint:ivory,.94f,true,true);
            else AeloRPDraw::icon(Icon::Forward,p.rect(251,y-6,12,12),ivory);
        }
    }
    option(Action,review?(mPatched.size()>1?"Start group chat":"Start direct chat"):
        mixing?"Open full volume mixer":mPanel==Sheet::Presets?"Save favorites":mPanel==Sheet::Contacts?"Review selection":
        mRecall?"Open conversations":"Search tools and places",true);
}

void Hud::draw()
{
    drawHeader();
    calling();
    drawPull();
    if(mExtension>0.f)drawConsole();
    if(!overlayOpen())flaps();
    if(overlayOpen())
    {
        const auto& p=mSheet;
        const bool phone=mPanel==Sheet::Favorites;
        const S32 sw=phone?428:300;
        WildCard::plate(p.rect(-3,0,sw+6,sheetHeight()+4),13.f,rgb(0x0e0b09)%.78f);
        WildCard::plate(p.rect(2,2,sw-4,sheetHeight()-4),10.f,ink);
        panelTrim(p,sw,sheetHeight());
        if(phone)drawFavorites();else drawSheet();
    }
    for(S32 i=0;i<Count;++i)
    {
        const auto& r=mBox[i];
        if(r.isEmpty() || mOver[i]<.01f)continue;
        if(overlayOpen() || (i>=Line1 && i<=Friends))WildCard::plate(r,5.f,ivory%(.13f*mOver[i]));
        if(mButton[i]->hasFocus())WildCard::plate(LLRect(r.mLeft+6,r.mBottom+3,r.mRight-6,r.mBottom+1),1.f,orange);
    }
    if(mNow<mHintEnd && !mHint.empty())
    {
        const S32 width=llmin(370,mWidth-14);
        const auto r=centered(mWidth/2,overlayOpen()?24:llmin(mHeight-20,mPull.mTop+19),width,34);
        WildCard::plate(r,7.f,ink);
        WildCard::label(mHint,r.getCenterX(),r.getCenterY(),width-16,ivory,.96f);
    }
    LLPanel::draw();
}
} // namespace Switchboard
