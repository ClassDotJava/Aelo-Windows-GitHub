// SPDX-License-Identifier: LGPL-2.1-only
// Ghostlight · Wisp. The lantern helps frame and compare photos in
// the live world. Only an explicit shutter press can schedule a local photo.
namespace Ghostlight
{
using AeloAppearance::rgb;
using AurexaAudio::playSignature;
enum Control : S32
{
    Inventory, Outfits, People, Tools, Shutter, Profile, Place, Talk, Roll,
    Print, Moth, Echo, Chat, Back, Previous, Next, First, Second, Third, Fourth,
    Remove, Studio, Motion, Sounds, Grain, Viewer, Themes, Sky, Sessions, Search, Alerts,
    Pins, Wallet, Match, Blend, Grid, Cues, Frame,
    Wisp, LeaveDouble, SpiritOne, SpiritTwo, SpiritThree, Density, Solid, Dissolve, Sight, Count
};
constexpr const char* titles[]={
    "Inventory","Outfits","People","Tools","Capture a private photo","My profile","Places",
    "Hold to talk","Private roll","View photo","Lantern","Time Echo","Conversations",
    "Close","Previous photo","Next photo","Photo 1","Photo 2","Photo 3","Photo 4",
    "Delete photo","Photo Studio","Animation","Sounds","Film grain","Viewer settings","Themes",
    "Sky and lighting","Shared photo sessions","Search","Notifications","Memory pins","Buy L$",
    "Match Cut","Photo opacity","Composition grid","Frame shot","Change framing",
    "The Other Side","Leave an Echo","Echo 1","Echo 2","Echo 3","Echo opacity",
    "Show at full opacity","Dissolve the selected echo","Spirit Sight"
};
static_assert(std::size(titles)==Count);
constexpr S32 capacity=Fourth-First+1;
constexpr F32 ratios[]={2.39f,16.f/9.f,1.f,.8f,0.f};
constexpr const char* formats[]={"Cinema","Wide","Square","Portrait","Full"};
constexpr const char* framing[]={"Cinema   ·   2.39:1","Wide   ·   16:9","Square   ·   1:1","Portrait   ·   4:5","Full window"};
enum class Page { World, Kit, Album, Lens, Curtain, Spirits };
LLHandle<LLView> sSpiritOwner;
const auto ivory=rgb(0xf2fffa),mint=rgb(0x97f5e9),brass=rgb(0xebca87),ebony=rgb(0x081e2b);
using Icon=AeloIcons::Icon;
LLColor4 fade(LLColor4 color,F32 a){color.mV[3]=llclamp(a,0.f,1.f);return color;}
std::string clockText()
{
    LLSD fields;
    fields["datetime"]=S32(time_corrected());
    std::string text=gSavedSettings.getBOOL("Use24HourClock")?
        "[hour, datetime, slt]:[min, datetime, slt] SLT":"[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
    LLStringUtil::format(text,fields);
    return text;
}

class Hud final : public SignaturePanel
{
public:
    using Launch=std::function<bool(const std::string&,bool)>;
    Hud(const LLPanel::Params& p,Launch launch):SignaturePanel(p),mRun(std::move(launch))
    {
        setFollowsAll();
        setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            mButton[i]=headerHitControl(*this,titles[i],[this,i]{activate(i);},false);
            mButton[i]->setVisible(false);
        }
        mButton[Cues]->setToolTip(std::string("Frame shot · Scroll to change the format · Esc to restore · Right-click to reveal the last photo"));
        mButton[Wisp]->setToolTip(std::string("Click for The Other Side · Hold for Spirit Sight · Scroll for framing"));
        mButton[LeaveDouble]->setToolTip(std::string("Leave your pose and outfit here · Only in your viewer and your pictures"));
        mButton[Density]->setToolTip(std::string("Drag, scroll or use the arrow keys to adjust opacity"));
        mButton[Sight]->setToolTip(std::string("Find your echoes, favorite places and camera angles · Esc to leave"));
        mButton[Frame]->setToolTip(std::string("Cycle framing · Cinema, Wide, Square, Portrait or Full window"));
        mButton[Shutter]->setToolTip(std::string("Take a private photo · last four until you switch themes or sign out · right-click for Photo Studio"));
        mButton[Moth]->setToolTip(std::string("Lantern · move the light over the world to reveal the selected photo"));
        mButton[Echo]->setToolTip(std::string("Time Echo · compare the selected photo with the live world"));
        mButton[Match]->setToolTip(std::string("Match Cut · trace the last pose or framing over your live view. Move the camera normally."));
        mButton[Blend]->setToolTip(std::string("Drag or scroll to adjust the reference photo"));
        mButton[Tools]->setToolTip(std::string("Ghostlight settings · Photo Studio, Sky and viewer settings"));
        mButton[Roll]->setToolTip(std::string("Open private roll · Hold and drag to compare photos"));
        mButton[Print]->setToolTip(std::string("Open photo · Hold to compare · Scroll for another exposure"));
        mButton[Search]->setToolTip(std::string("Search tools and places"));
        mButton[Profile]->setToolTip(std::string("Ghostlight · Open my profile"));
        mButton[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){mVoice=mRun("speak",false);});
        mButton[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        mButton[Talk]->setToolTip(std::string("Hold to talk · right-click for voice settings"));
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool pauseForMode() override
    {
        suspendSpirits();
        cancelDrag();stopVoice();mPage=Page::World;
        ++mTicket;mPending=false;mMatch=false;mProjection=0.f;mQuiet=false;mStage=0.f;
        mConfirm=false;mHover=-1;mNow=0.;setMouseOpaque(false);
        return true;
    }
    void sleep() override
    {
        mBirth=0.f;mBody.placed=false;mCard.reset();
        mHead.reset();mSide.reset();mFoot.reset();
        clearSpirits();
        cancelDrag();
        stopVoice();
        resetRoll();
        mPage=Page::World;
        mNow=0.;mHintUntil=0.;mHover=-1;
        mHeat.fill(0.f);
    }
    void settings() override{activate(Tools);}
    bool overlayOpen() const override {return mPage!=Page::World || mPeeking;}
    S32 height() const override {return mFloor;}
    LLRect voiceBox() const override {return mHead<.06f?LLRect():mBox[Talk];}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override
    {
        if(overlayOpen() || mQuiet || mSight || mSide<.06f)return {};
        return mKeyPrint;
    }
    void drawAllTools(const LLRect& box,bool over,bool down) override;
    void drawDirectory(const LLRect& box,const std::string& title) override
    {
        const S32 y=box.mTop-23;
        mount(box,12.f,0.f,false);
        phantom(box.mLeft+30,y,32,.55f,true,false);
        WildCard::label(title,box.mLeft+56,y,box.getWidth()-107,ivory,1.04f,true,true);
        for(S32 u=box.mLeft+14;u<box.mRight-18;u+=13)
            gl_rect_2d(centered(u,box.mBottom+6,6,3),brass%.52f);
    }
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleDoubleClick(S32 x,S32 y,MASK mask) override
    {
        if(overlayOpen() || hit(x,y)>=0)return true;
        return LLPanel::handleDoubleClick(x,y,mask);
    }
    void onMouseCaptureLost() override {releaseWisp();endPeek();mDragging=mBlendDrag=mDensityDrag=false;LLPanel::onMouseCaptureLost();}
    void renderDoubles();
    void guardHiddenSession();
    F32 sightStrength() const;
    void draw() override;
private:
    struct Photo
    {
        LLPointer<LLViewerTexture> image;
        std::string time;
        F32 aspect;
        S32 frame;
        LLVector3d camera,focus;
        LLUUID region;
    };
    Launch mRun;
    SignatureAtlas mPaper{"aurexa/signature/ghostlight-detail.png"};
    SignatureAtlas mAtlas{"aurexa/signature/ghostlight-theatre.png"};
    std::array<LLButton*,Count> mButton{};
    std::array<LLRect,Count> mBox{},mWings{};
    std::array<F32,Count> mHeat{};
    LLRect mPanel,mTitlePlate,mPlacePlate,mKeyPrint;
    F32 mKeyHeat=0.f,mVoiceLevel=0.f;
    // Something that hangs or bounces: where it is and how fast it goes.
    struct Swing
    {
        F32 a=0.f,v=0.f;
        void step(F32 dt,F32 goal,F32 pull,F32 drag)
        {
            for(F32 left=dt;left>0.f;left-=.008f)
            {
                const F32 h=llmin(left,.008f);
                v+=((goal-a)*pull-v*drag)*h;
                a+=v*h;
            }
        }
    };
    struct Body {F32 x=0.f,y=0.f,vx=0.f,vy=0.f;bool placed=false;};
    struct Spark {F32 x=0.f,y=0.f,age=9.f;};
    std::array<Swing,6> mHang{},mPop{};
    std::array<F32,4> mFlip{};
    Swing mLamp,mBell,mMoon,mNeedle,mLens,mSeal,mJelly;
    Body mBody;
    std::array<Spark,14> mTrail{};
    std::size_t mTrailAt=0;
    F32 mDrop=0.f,mBirth=0.f,mLastHeading=0.f,mLastMail=0.f;
    SignatureRest::Part mHead,mSide,mFoot;
    SignatureRest::Arrival mCard;
    SignatureRest::Note mNote;
    bool mKeyOver=false;
    // Hold the winding wheel to lay the private negatives over the live view.
    // The selected exposure only changes when the pointer is released.
    S32 mPeekId=-1,mStartX=0,mStartY=0,mNegative=0;
    F64 mPeekAt=0.;
    F32 mPeekIn=0.f,mInk=.55f,mTargetInk=.55f;
    bool mPeeking=false;
    bool mQuiet=false;
    F32 mStage=0.f,mFlight=0.f;
    S32 mPerchX=0,mPerchY=0,mVisitor=-1;
    F64 mArrived=0.,mWindingUntil=0.;
    S32 mFrame=0;
    LLUUID mUser,mSession;
    Page mPage=Page::World;
    std::vector<Photo> mRoll;
    U64 mTicket=0;
    S32 mW=0,mH=0,mD=0,mFloor=0,mHover=-1,mSelected=0,mUnread=0;
    S32 mMouseX=0,mMouseY=0,mLensX=0,mLensY=0;
    F64 mNow=0.,mHintUntil=0.,mRefresh=0.,mNextSound=0.,mReady=0.;
    F32 mTime=0.f,mReveal=1.f,mExpose=2.f,mSplit=.5f,mHeading=0.f,mRadius=146.f;
    F32 mOpacity=.42f,mProjection=0.f;
    bool mMatch=false,mGrid=true,mBlendDrag=false;
    bool mVoice=false,mMotion=false,mGrain=true,mPins=true,mDragging=false,mPending=false,mConfirm=false;
    std::string mHint,mRegion,mClock,mPhotographer;
    struct DoubleExposure
    {
        std::shared_ptr<AeloAvatarPhoto::Echo> mesh;
        F32 opacity=.54f, fading=0.f;
        bool solid=false;
    };
    struct PlaceLight
    {
        LLUUID id,asset;
        LLVector3d point;
        bool located=false;
    };
    std::array<DoubleExposure,3> mDoubles{};
    std::vector<PlaceLight> mPlaces;
    std::unique_ptr<AeloAvatarPhoto::Studio> mStudio;
    S32 mChosen=0,mLoading=-1;
    LLUUID mSpiritRegion;
    U64 mJob=0;
    F64 mJobStart=0.,mNextAttempt=0.,mNextPlace=0.,mDownAt=0.,mLastMove=0.,mSocialAt=0.;
    F32 mSightBloom=0.f,mMailBeat=0.f,mFriendBeat=0.f,mChase=0.f,mRest=0.f;
    std::set<LLUUID> mOnline;
    LLVector3d mRestPoint;
    bool mFriendsReady=false;
    bool mScheduled=false,mHolding=false,mSight=false,mDensityDrag=false,mHasUnread=false;
    void hauntWindows();
    void clearSpirits();
    void suspendSpirits();
    void cancelExposure();
    void developEcho();
    void spiritTick(F32 dt,bool moved,bool covered);
    void setSight(bool on);
    void releaseWisp();
    void spiritAction(S32 id);
    void densityAt(S32 x);
    void spiritLayout();
    void spiritDrawer();
    void spiritEffects();
    void sightOverlay();
    void companion();
    void ghost(F32 x,F32 y,F32 size,F32 heat,bool smile,bool asleep,F32 vx,F32 vy,F32 jelly);
    void letter(F32 x,F32 y,F32 size);
    template<class Bend> void cloth(S32 sx,S32 sy,S32 sw,S32 sh,F32 w,F32 h,S32 cols,S32 rows,const LLColor4& tint,const Bend& at);
    template<class Bend> void gleam(S32 sx,S32 sy,S32 sw,S32 sh,F32 w,F32 h,F32 at,F32 strength,const Bend& place);
    void plate(const LLRect& r,S32 sx,S32 sy,S32 sw,S32 sh,F32 at,F32 strength,S32 lift);
    void sprite(F32 x,F32 y,F32 w,F32 h,S32 sx,S32 sy,S32 sw,S32 sh,F32 alpha=1.f,F32 turn=0.f);
    void flame(F32 x,F32 y,F32 size,F32 alpha,F32 seed,F32 lean);
    F32 landed(F32 from,F32 seconds) const;
    F32 away(const SignatureRest::Part& part,F32 from) const;
    static const char* tells(S32 id);
    void rest(bool here,F32 dt);
    void live(F32 dt);
    void slip();
    void mist();
    void finder();
    void head();
    void wings();
    void peek();
    void camera();
    void projector(F32 lensX,F32 lensY);
    bool viewing() const {return mPage==Page::Curtain || mPage==Page::Lens;}
    bool album() const {return mPage==Page::Album;}
    const Photo* selected() const {return mSelected<S32(mRoll.size())?&mRoll[mSelected]:nullptr;}
    void hint(const std::string& text){mHint=text;mHintUntil=mNow+3.;}
    void stopVoice(){if(mVoice)mRun("speak",true);mVoice=false;}
    void cancelDrag()
    {
        releaseWisp();
        endPeek();
        mDragging=mBlendDrag=mDensityDrag=false;
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    S32 hit(S32 x,S32 y) const
    {
        for(S32 i=Count-1;i>=0;--i)if(mBox[i].pointInRect(x,y))return i;
        return -1;
    }
    void page(Page next);
    void activate(S32 id);
    void layout();
    void slide(S32 x);
    static bool restricted()
    {
        return AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showloc") ||
               AurexaRLV::blocked("setcam") || AurexaRLV::blocked("camunlock");
    }
    static bool available()
    {
        return gFocusMgr.getAppHasFocus() && !gFocusMgr.getTopCtrl() && !LLModalDialog::activeCount();
    }
    bool canExpose() const
    {
        return isInVisibleChain() && gViewerWindow && !gAgentID.isNull() && mUser==gAgentID &&
            !mSession.isNull() && mSession==gAgent.getSessionID() &&
            gAgent.getRegion() && gAgent.getTeleportState()==LLAgent::TELEPORT_NONE &&
            available() && !restricted() && !AeloPhoto::cameraMode() &&
            !AeloHudPack::active() && AurexaGlass::premiumStyle()=="ghostlight";
    }
    void resetRoll()
    {
        ++mTicket;
        mPending=false;mReady=0.;mConfirm=false;mSelected=0;mExpose=2.f;
        mMatch=false;mProjection=0.f;mQuiet=false;mStage=0.f;mFrame=0;
        mRoll.clear();
    }
    void expose();
    void develop(LLImageRaw* pixels,S32 frame);
    void text(const std::string& s,S32 x,S32 y,S32 w,const LLColor4& ink,F32 scale=1.f,bool bold=true) const
    {
        print(utf8str_to_wstring(s),x,y,ink,w,scale,LLFontGL::HCENTER,
              bold?LLFontGL::getFontSansSerifBold():LLFontGL::getFontSansSerifSmall(),true);
    }
    void lettering(const std::string& s,S32 x,S32 y,S32 w,const LLColor4& ink,F32 scale=1.f) const
    {
        const auto* face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
        print(utf8str_to_wstring(s),x,y,ink,w,scale,LLFontGL::HCENTER,face?face:LLFontGL::getFontSansSerifBold(),true);
    }
    void shade(S32 x,S32 y,S32 w,S32 h,F32 a=1.f){mPaper.draw(centered(x,y,w,h),256,1792,512,256,a);}
    void light(S32 x,S32 y,S32 d,F32 a){mAtlas.draw(centered(x,y,d,d),1450,0,280,280,a);}
    void sparkle(S32 x,S32 y,S32 d,F32 a){mAtlas.draw(centered(x,y,d,d),1740,0,240,240,a);}
    void button(S32 id,const std::string& label,bool active=false);
    void phantom(S32 x,S32 y,S32 size,F32 heat,bool smile=false,bool asleep=false);
    void lantern();
    void chime(S32 drop);
    void wingPrint(S32 index,const LLRect& box,F32 hot,bool down);
    void windFilm(S32 x,S32 y);
    void contactSheet();
    void endPeek(){mPeekId=-1;mPeeking=false;mPeekIn=0.f;}
    void rehearsal();
    void mount(const LLRect& r,F32 radius,F32 heat,bool lit=false) const;
    void adjust(S32 x);
    F32 press(S32 id) const {return gFocusMgr.getMouseCapture()==mButton[id]?1.f:0.f;}
    void drawer();
    void polaroid(const Photo* p,const LLRect& r,F32 tilt,bool caption);
    void photo(const Photo& p,const LLRect& area,F32 tilt=0.f,F32 opacity=1.f,bool compare=false);
};

#include "llaeloghostliving.inc"
#include "llaeloghosthaunt.inc"
#include "llaeloghostspirits.inc"

// The snapshot path renders a frame. Defer it until the click and the UI
// draw have both unwound. Recheck the weak handle after the nested render.
void Hud::expose()
{
    if(mPending || mNow<mReady)return;
    if(!canExpose())return hint("Can't capture this view. Return to the world and try again.");
    if(overlayOpen())page(Page::World);
    mPending=true;
    const auto ticket=++mTicket;
    playSignature("shutter");
    mExpose=2.f;
    // Keep the format from the shutter press even if the next UI tick
    // changes the active cue before the deferred exposure runs.
    const S32 frame=mQuiet?mFrame:S32(std::size(ratios))-1;
    doOnIdleOneTime([handle=getHandle(),ticket,frame]
    {
        auto* hud=dynamic_cast<Hud*>(handle.get());
        if(!hud || hud->mTicket!=ticket)return;
        if(!hud->canExpose())
        {
            hud->mPending=false;
            return hud->hint("Photo cancelled");
        }
        const S32 w=gViewerWindow->getWindowWidthRaw(),h=gViewerWindow->getWindowHeightRaw();
        if(w<32 || h<32)
        {
            hud->mPending=false;
            return hud->hint("Restore the viewer window to take a photo");
        }
        const F32 scale=llmin(1.f,1024.f/F32(llmax(w,h)));
        LLPointer<LLImageRaw> pixels=new LLImageRaw;
        const bool ok=gViewerWindow->rawSnapshot(pixels.get(),llmax(1,ll_round(w*scale)),llmax(1,ll_round(h*scale)),
                                                  false,false,false,false,false,false,false);
        hud=dynamic_cast<Hud*>(handle.get());
        if(!hud || hud->mTicket!=ticket)return;
        hud->mPending=false;
        hud->mReady=LLFrameTimer::getElapsedSeconds()+.65;
        if(!ok || !hud->canExpose())return hud->hint("Couldn't capture this view");
        // Copy only the area between the mattes. The raw source contains
        // neither the stage overlay nor the projected reference print.
        const F32 ratio=ratios[frame];
        if(ratio>0.f && !pixels->isBufferInvalid() && pixels->getWidth() && pixels->getHeight())
        {
            const S32 sw=pixels->getWidth(),sh=pixels->getHeight();
            const S32 cw=llclamp(ll_round(F32(sh)*ratio),1,sw),ch=llclamp(ll_round(F32(sw)/ratio),1,sh);
            const S8 channels=pixels->getComponents();
            if(channels!=3 && channels!=4)return hud->hint("Photo unavailable");
            if(cw<sw || ch<sh)
            {
                const U8* src=pixels->getData()+((sh-ch)/2*sw+(sw-cw)/2)*channels;
                LLPointer<LLImageRaw> crop=new LLImageRaw(U16(cw),U16(ch),channels);
                if(crop->isBufferInvalid() || !crop->setSubImage(0,0,U32(cw),U32(ch),src,U32(sw*channels)))
                    return hud->hint("Framing unavailable");
                pixels=crop;
            }
        }
        hud->develop(pixels.get(),frame);
    });
}

void Hud::develop(LLImageRaw* pixels,S32 frame)
{
    if(!pixels || pixels->isBufferInvalid() || !pixels->getHeight() || !pixels->getWidth() ||
       (pixels->getComponents()!=3 && pixels->getComponents()!=4))return hint("Photo unavailable");
    const F32 aspect=F32(pixels->getWidth())/pixels->getHeight();
    pixels->expandToPowerOfTwo(1024,true);
    if(pixels->isBufferInvalid())return hint("Photo unavailable");
    auto image=LLViewerTextureManager::getLocalTexture(pixels,false);
    if(image.isNull() || !image->hasGLTexture())return hint("Photo unavailable");
    image->setAddressMode(LLTexUnit::TAM_CLAMP);
    image->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    if(mRoll.size()==capacity)mRoll.erase(mRoll.begin());
    mRoll.push_back({image,clockText(),aspect,frame,gAgentCamera.getCameraPositionGlobal(),
                     gAgentCamera.getFocusGlobal(),gAgent.getRegion()->getRegionID()});
    mSelected=S32(mRoll.size())-1;
    mMatch=false;mProjection=0.f;
    layout();
    mExpose=0.f;
    hint("Private photo " + std::to_string(mSelected+1) + " of 4  ·  Hold Roll to compare");
}

void Hud::page(Page next)
{
    if(mSight)setSight(false);
    if((next==Page::Lens || next==Page::Curtain) && !selected())next=Page::Album;
    cancelDrag();
    stopVoice();
    mPage=next;mQuiet=false;mStage=0.f;mHintUntil=0.;
    mMatch=false;mProjection=0.f;
    mConfirm=false;
    mReveal=mMotion?0.f:1.f;
    if(next==Page::Curtain)mSplit=.5f;
    if(next==Page::Lens){mLensX=mW/2;mLensY=mH/2;}
    playSignature(next==Page::World?"close":next==Page::Lens?"lantern":next==Page::Curtain?"echo":"open");
    layout();
}

void Hud::activate(S32 id)
{
    if(id>=Wisp && id<Count)return spiritAction(id);
    if(id==Cues)
    {
        if(mPage==Page::Spirits)page(Page::World);
        cancelDrag();
        stopVoice();
        mQuiet=!mQuiet;
        mWindingUntil=0.;
        mMatch=false;mProjection=0.f;
        mHintUntil=0.;
        playSignature(mQuiet?"open":"close");
        layout();
        return;
    }
    if(id==Frame)
    {
        mFrame=(mFrame+1)%S32(std::size(ratios));
        playSignature("select",mFrame);
        return;
    }
    if(id==Shutter)
    {
        // A second click on the lantern must not take an unintended photograph.
        if(!overlayOpen() && mMotion && (mQuiet?mStage<.94f:mStage>.06f))return;
        return expose();
    }
    if(id==Talk)
    {
        if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");
        return;
    }
    if(id==Back)return page(Page::World);
    if(id==Match)
    {
        if(!selected())return page(Page::Album);
        const bool start=!mMatch;
        if(overlayOpen())page(Page::World);
        cancelDrag();
        if(start)mFrame=selected()->frame;
        mQuiet=true;
        mMatch=start;
        mHintUntil=0.;
        if(!mMotion)mProjection=start?1.f:0.f;
        playSignature(start?"echo":"close");
        layout();
        return;
    }
    if(id==Grid){mGrid=!mGrid;playSignature(mGrid?"on":"off");return;}
    if(id==Blend){mOpacity=.42f;return;}
    if(id==Tools)return page(mPage==Page::Kit?Page::World:Page::Kit);
    if(id==Roll || id==Print)return page(album()?Page::World:Page::Album);
    if(id==Moth)return page(mPage==Page::Lens?Page::World:Page::Lens);
    if(id==Echo)return page(mPage==Page::Curtain?Page::World:Page::Curtain);
    if(id==Previous || id==Next || (id>=First && id<=Fourth))
    {
        const S32 count=S32(mRoll.size());
        if(count==0)return page(Page::Album);
        const S32 index=id>=First?id-First:(mSelected+count+(id==Previous?-1:1))%count;
        if(index>=count)return page(Page::Album);
        if(index==mSelected && !overlayOpen())return page(Page::Album);
        mSelected=index;
        mConfirm=false;
        playSignature("select",index);
        return;
    }
    if(id==Remove && selected())
    {
        if(!mConfirm){mConfirm=true;playSignature("focus");return;}
        mConfirm=false;
        mRoll.erase(mRoll.begin()+mSelected);
        mSelected=llmax(0,llmin(mSelected,S32(mRoll.size())-1));
        playSignature("off");
        layout();
        return;
    }
    if(id==Motion || id==Sounds || id==Grain || id==Pins)
    {
        bool enabled;
        if(id==Pins)enabled=mPins=!mPins;
        else if(id==Grain)enabled=mGrain=!mGrain;
        else
        {
            const char* name=id==Motion?"AeloGhostlightMotion":"AeloGhostlightSounds";
            enabled=!gSavedSettings.getBOOL(name);
            gSavedSettings.setBOOL(name,enabled);
        }
        playSignature(enabled?"on":"off");
        return;
    }
    if((id==Inventory || id==Outfits) && AurexaRLV::blocked("showinv"))return hint("Inventory unavailable");
    if((id==People || id==Profile) && AurexaRLV::blocked("shownames"))return hint("Names hidden");
    if(id==Place && (AurexaRLV::blocked("showloc") || AurexaRLV::blocked("showinv")))return hint("Places unavailable");
    if(id==Profile){LLAvatarActions::showProfile(gAgentID);return;}
    const char* route=nullptr;
    switch(id)
    {
        case Inventory: route="aelo_inventory_flow";break;
        case Outfits: route="aelo_outfits";break;
        case People: route="aelo_people";break;
        case Place: route="places";break;
        case Chat: route="im_container";break;
        case Studio: route="aelo_photo_studio";break;
        case Viewer: route="aelo_settings";break;
        case Themes: route="aurexa_theme";break;
        case Search: route="aelo_search_everything";break;
        default: break;
    }
    if(overlayOpen())page(Page::World);
    else playSignature("open");
    if(route)
    {
        auto* opened=LLFloaterReg::showInstance(route,LLSD(),true);
        // People and Chat share one floater. On narrow windows its list
        // sits over the active conversation until it is dismissed.
        if(id==Chat)
            if(auto* chats=dynamic_cast<LLFloaterIMContainer*>(opened))chats->showAeloList(false);
    }
    else if(id==Wallet)LLBuyCurrencyHTML::openCurrencyFloater();
    else if(id==Sky || id==Sessions || id==Alerts)
    {
        if(!mRun(id==Sky?"aurexa_environment":id==Sessions?"aelo_photo_session":"notification_well_window",false))
            hint("That tool is unavailable");
    }
}

void Hud::layout()
{
    mBox.fill(LLRect());
    mPanel=LLRect();
    const S32 cx=mW/2,cy=mH/2;
    mD=llmin(llclamp(mW/10,66,102),llclamp((mH-198)*100/245,42,102));
    mFloor=mQuiet?62:160;
    if(mPeeking)
    {
        // The film wheel owns the pointer. No hidden key accepts a click.
    }
    else if(mPage==Page::Spirits)spiritLayout();
    else if(mSight)
    {
        mBox[Sight]=centered(cx,44,llmin(230,mW-26),44);
    }
    else if(!overlayOpen())
    {
        // The central fly space stays completely open for camera movement.
        // Keep the gear on the photographer's plate and the finder lens on
        // the compass. Each still gets an independent native focus target.
        const S32 side=llmin(226,mW/3-16),width=llmin(282,mW-2*(side+22));
        const S32 dial=llclamp(side/5,34,44),finder=llclamp(width*24/100,34,68);
        mTitlePlate=centered(10+side/2,mH-43,side,llmax(40,side*5/16));
        mPlacePlate=centered(cx,mH-46,width,llmax(40,width*15/53));
        mBox[Profile]=mTitlePlate;
        mBox[Profile].mRight-=dial;
        mBox[Tools]=centered(mTitlePlate.mRight-dial/2,mH-43,dial,dial);
        mBox[Place]=mPlacePlate;
        mBox[Place].mRight-=finder;
        mBox[Search]=centered(mPlacePlate.mRight-finder/2,mH-46,finder,finder);
        const bool narrow=mW<400;
        const S32 lamp=narrow?42:56;
        mBox[Talk]=centered(mW-10-lamp/2,mH-48,lamp,3*lamp/2);
        mBox[Alerts]=centered(mBox[Talk].mLeft-(narrow?22:29),mH-52,narrow?38:46,46);
        constexpr S32 wings[]={Inventory,Outfits,People,Chat,Themes};
        for(S32 i=0;i<6;++i)
        {
            const S32 x=10+mD/2+(i%3==1?mD/6:0);
            const S32 spacing=mD*81/100;
            const auto clip=centered(i<3?x:mW-x,cy+(1-i%3)*spacing,mD-6,spacing-1);
            if(i==5)mKeyPrint=clip;
            else mBox[wings[i]]=clip;
        }

        const S32 pitch=llmin(127,(mW-18)*127/404);
        mBox[Wisp]=centered(cx,97,llmin(128,pitch),112);
        mBox[Cues]=centered(cx,22,llmin(128,pitch),36);
        const S32 lensY=mH<370?60:76;
        mBox[Shutter]=centered(cx-pitch,lensY,pitch-10,60);
        mBox[Roll]=centered(cx+pitch,lensY,pitch-10,60);
        if(mPins && selected() && mH>530 && mW>690)
        {
            const S32 space=cy-mD*181/102;
            const S32 size=llmin(98,space-15);
            mBox[Print]=centered(mW-74,llmin(79,space-size/2-7),size,size);
        }
        mWings=mBox;
        // What has stepped back takes no clicks.
        const auto shut=[&](std::initializer_list<S32> ids){for(const S32 id:ids)mBox[id]=LLRect();};
        if(mHead<.5f)shut({Profile,Tools,Place,Search,Talk,Alerts});
        if(mSide<.5f)shut({Inventory,Outfits,People,Chat,Themes});
        if(mFoot<.5f)shut({Wisp,Cues,Shutter,Roll});
        if(mQuiet)
        {
            mBox.fill(LLRect());
            constexpr S32 ids[]={Cues,Frame,Shutter,Grid,Match};
            const S32 step=llmin(110,(mW-18)/5);
            for(S32 i=0;i<5;++i)
                mBox[ids[i]]=centered(cx+(i-2)*step,40,step-6,38);
            if(mMatch)mBox[Blend]=centered(cx,85,llmin(292,mW-36),32);
        }
    }
    else if(viewing())
    {
        mBox[Back]=centered(mW-44,mH-39,46,46);
        const S32 span=llmin(188,mW-194);
        const S32 centre=mW<432?cx-26:cx;
        mBox[Previous]=centered(centre-(span/2+27),mH-39,42,40);
        mBox[Next]=centered(centre+(span/2+27),mH-39,42,40);
        mBox[Roll]=centered(centre,mH-39,span,40);
        mBox[Echo]=centered(cx-77,39,140,40);
        mBox[Moth]=centered(cx+77,39,140,40);
    }
    else
    {
        const S32 w=llmin(mW-20,album()?588:482),h=llmin(mH-20,album()?366:388);
        mPanel=centered(cx,cy,w,h);
        const S32 top=mPanel.mTop,bottom=mPanel.mBottom;
        mBox[Back]=centered(mPanel.mRight-26,top-28,36,36);
        if(album())
        {
            const S32 side=llmin((w-48)/4,llmax(52,h-206));
            for(S32 i=0;i<S32(mRoll.size());++i)
                mBox[First+i]=centered(cx+(2*i-3)*(side+5)/2,top-86-side/2,side,side);
            const S32 lower=(w-42)/(selected()?3:2);
            mBox[Shutter]=centered(cx-(selected()?lower:lower/2),bottom+38,lower-8,38);
            mBox[Studio]=centered(cx+(selected()?lower:lower/2),bottom+38,lower-8,38);
            if(selected())
            {
                mBox[Match]=centered(cx,bottom+38,lower-8,38);
                const S32 step=(w-42)/3;
                mBox[Echo]=centered(cx-step,bottom+88,step-8,38);
                mBox[Moth]=centered(cx,bottom+88,step-8,38);
                mBox[Remove]=centered(cx+step,bottom+88,step-8,38);
            }
        }
        else
        {
            constexpr S32 ids[]={Studio,Roll,Sky,Sessions,Search,Alerts,Themes,Viewer,Motion,Sounds,Grain,Pins};
            const S32 step=(h-76)/6;
            for(S32 i=0;i<S32(std::size(ids));++i)
                mBox[ids[i]]=centered(cx+(i%2?1:-1)*(w-38)/4,top-62-step/2-step*(i/2),(w-54)/2,llmin(step-5,42));
            mBox[Wallet]=centered(mPanel.mLeft+86,top-30,56,32);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        const bool visible=!mBox[i].isEmpty();
        if(visible && mButton[i]->getRect()!=mBox[i])mButton[i]->setShape(mBox[i]);
        if(mButton[i]->getVisible()!=visible)mButton[i]->setVisible(visible);
    }
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 dt=mNow>0.?llclamp(F32(now-mNow),0.f,.075f):0.f;
    mNow=now;
    if(fresh || mUser!=gAgentID || mSession!=gAgent.getSessionID())
    {
        clearSpirits();
        cancelDrag();
        stopVoice();
        resetRoll();
        mUser=gAgentID;
        mSession=gAgent.getSessionID();
        mPage=Page::World;
        mRefresh=0.;
        mHover=-1;mKeyOver=false;mVoiceLevel=0.f;mKeyHeat=0.f;
        mHeat.fill(0.f);
        mBirth=0.f;mBody.placed=false;
        mHead.reset();mSide.reset();mFoot.reset();mNote=SignatureRest::Note{};
    }
    const bool ok=available();
    const LLUUID region=gAgent.getRegion()?gAgent.getRegion()->getRegionID():LLUUID::null;
    if(mSpiritRegion!=region || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE ||
       (restricted() && (mSight || mLoading>=0 || !mPlaces.empty() || mDoubles[0].mesh || mDoubles[1].mesh || mDoubles[2].mesh)))
    {
        clearSpirits();
        mSpiritRegion=region;
        if(mPage==Page::Spirits)page(Page::World);
    }
    if(sSpiritOwner.get()!=this)sSpiritOwner=LLView::getHandle();
    if(!ok || mW!=getRect().getWidth() || mH!=getRect().getHeight())
    {
        cancelDrag();
        stopVoice();
        if(mPending){++mTicket;mPending=false;}
    }
    if(mVoice && gFocusMgr.getMouseCapture()!=mButton[Talk])stopVoice();
    if((mPending || !mRoll.empty()) && restricted())
    {
        cancelDrag();
        resetRoll();
        mPage=Page::World;
        hint("Privacy restrictions cleared the private roll");
    }
    mW=getRect().getWidth();mH=getRect().getHeight();
    if(mW<=0 || mH<=0)return;
    mMotion=gSavedSettings.getBOOL("AeloGhostlightMotion") && AeloAppearance::tokens.premiumMotion &&
            !AeloAppearance::tokens.reduceMotion && !AeloHudPack::reduceDockMotion();
    const F32 advance=ok?dt:0.f;
    if(mMotion)mTime+=advance;
    mExpose=mMotion?llmin(2.f,mExpose+advance):2.f;
    mReveal=mMotion?llmin(1.f,mReveal+4.6f*advance):1.f;
    const F32 pull=mMotion?1.f-std::exp(-advance*18.f):1.f;
    if(mPeekId>=0)
    {
        if(!selected() || !canExpose() || mPending || gFocusMgr.getMouseCapture()!=this)cancelDrag();
        else
        {
            windFilm(mouse.mX,mouse.mY);
            if(mPeeking)
            {
                mPeekIn+=((1.f-mPeekIn)*pull);
                mInk+=(mTargetInk-mInk)*pull;
            }
        }
    }
    const auto level=mMotion && ok && voiceOn() && LLVoiceClient::getInstance()->voiceEnabled()?
        llclamp(LLVoiceClient::getInstance()->getCurrentPower(gAgentID)*2.5f,0.f,1.f):0.f;
    mVoiceLevel+=(level-mVoiceLevel)*pull;
    mStage+=((mQuiet?1.f:0.f)-mStage)*(mMotion?1.f-std::exp(-advance*10.f):1.f);
    mProjection+=((mMatch?1.f:0.f)-mProjection)*pull;
    mRegion=!AurexaRLV::blocked("showloc") && gAgent.getRegion()?gAgent.getRegion()->getName():"Location hidden";
    if(now>=mRefresh)
    {
        mClock=clockText();
        LLAvatarName who;
        mPhotographer=!AurexaRLV::blocked("shownames") && LLAvatarNameCache::get(gAgentID,&who)?
            who.getDisplayName():"My profile";
        const S32 unread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
        if(mHasUnread && unread>mUnread)mMailBeat=1.f;
        mHasUnread=true;
        mUnread=unread;
        mRefresh=now+.5;
    }
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    mHeading=RPTopBarPolicy::easedHeading(mHeading,std::atan2(forward.mV[0],forward.mV[1])/DEG,
                                         mMotion && !fresh?1.f-std::exp(-dt*16.f):1.f);
    if(fresh){mLastHeading=mHeading;mNeedle=Swing{mHeading,0.f};}
    const bool moved=mouse.mX!=mMouseX || mouse.mY!=mMouseY;
    spiritTick(advance,moved,covered);
    layout();
    mMouseX=mouse.mX;mMouseY=mouse.mY;
    const S32 old=mHover;
    mHover=ok && !covered?hit(mMouseX,mMouseY):-1;
    // The sixth print belongs to Orbit so searching All tools keeps its
    // native shortcut and permissions. It is part of Wisp's flight path.
    if(ok && !covered && allToolsBox().pointInRect(mMouseX,mMouseY))mHover=Count;
    mKeyHeat+=((mKeyOver || mHover==Count?1.f:0.f)-mKeyHeat)*pull;
    mKeyOver=false;
    if(ok && mPage==Page::Lens && mHover<0 && !covered && moved)
    {
        mLensX=llclamp(mMouseX,0,mW);mLensY=llclamp(mMouseY,0,mH);
    }
    if(!fresh && old!=mHover && mHover>=0 && now>mNextSound)
    {
        playSignature("focus",mHover%6);
        mNextSound=now+.16;
    }
    // A dwell prevents sending the ghost across the world on accidental passes.
    // Follow only fixed keys, leave the cursor and focus rectangles untouched.
    const bool visit=mHover==Inventory || mHover==Outfits || mHover==People ||
                     mHover==Chat || mHover==Themes || mHover==Count;
    if(old!=mHover)mArrived=now;
    if(!mMotion || fresh || mQuiet || overlayOpen() || mW<620 || mH<460)
    {
        mFlight=0.f;mVisitor=-1;
    }
    else if(ok)
    {
        const bool rest=visit && now-mArrived>.21;
        if(rest && mVisitor<0)
        {
            mVisitor=mHover;
            const auto& keyBox=mVisitor==Count?mKeyPrint:mBox[mVisitor];
            mPerchX=keyBox.getCenterX()+(keyBox.getCenterX()<mW/2?1:-1)*(mD/2+52);
            mPerchY=keyBox.getCenterY()+18;
        }
        const bool stay=rest && mVisitor==mHover && mPerchX<mW && mPerchY<mH;
        mFlight=llclamp(mFlight+dt*(stay?2.4f:-3.2f),0.f,1.f);
        if(!stay && mFlight==0.f)mVisitor=-1;
    }
    const F32 speed=pull;
    for(S32 i=0;i<Count;++i)
    {
        const bool on=mHover==i || (mButton[i]->getVisible() && mButton[i]->hasFocus());
        mHeat[i]+=((on?1.f:0.f)-mHeat[i])*speed;
    }
    rest(ok && !covered,advance);
    live(advance);
    hauntWindows();
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(mask!=MASK_NONE)return false;
    if(mPeekId>=0 && code==KEY_ESCAPE){cancelDrag();layout();return true;}
    if((mSight || mHolding) && code==KEY_ESCAPE){cancelDrag();setSight(false);return true;}
    if(mPage==Page::Spirits && mDoubles[mChosen].mesh && mButton[Density]->hasFocus() &&
       (code==KEY_LEFT || code==KEY_RIGHT || code==KEY_DOWN || code==KEY_UP))
    {
        auto& d=mDoubles[mChosen];
        d.opacity=llclamp((d.solid?1.f:d.opacity)+((code==KEY_LEFT || code==KEY_DOWN)?-.05f:.05f),.1f,1.f);
        d.solid=false;return true;
    }
    if(mQuiet && code==KEY_ESCAPE && (!gFocusMgr.getKeyboardFocus() || gFocusMgr.childHasKeyboardFocus(this)))
    {
        if(!repeated)activate(Cues);
        return true;
    }
    if(!overlayOpen())return false;
    if(code==KEY_ESCAPE){if(!repeated)page(Page::World);return true;}
    if(gFocusMgr.getKeyboardFocus() && !gFocusMgr.childHasKeyboardFocus(this))return false;
    if(mPage==Page::Lens && (code==KEY_UP || code==KEY_DOWN || code==KEY_LEFT || code==KEY_RIGHT))
    {
        mLensX=llclamp(mLensX+(code==KEY_LEFT?-16:code==KEY_RIGHT?16:0),0,mW);
        mLensY=llclamp(mLensY+(code==KEY_DOWN?-16:code==KEY_UP?16:0),0,mH);
        return true;
    }
    if((viewing() || album()) && (code==KEY_LEFT || code==KEY_RIGHT))
    {
        if(!repeated)activate(code==KEY_LEFT?Previous:Next);
        return true;
    }
    if(mPage==Page::Curtain && (code==KEY_UP || code==KEY_DOWN))
    {
        mSplit=llclamp(mSplit+(code==KEY_UP?.03f:-.03f),0.f,1.f);
        return true;
    }
    return false;
}

void Hud::slide(S32 x)
{
    mSplit=llclamp(F32(x)/F32(llmax(1,mW)),0.f,1.f);
}

void Hud::adjust(S32 x)
{
    const auto& r=mBox[Blend];
    const F32 ratio=llclamp(F32(x-r.mLeft-9)/llmax(1,r.getWidth()-18),0.f,1.f);
    mOpacity=.08f+.80f*ratio;
}

void Hud::windFilm(S32 x,S32 y)
{
    if(mPeekId<0 || !selected())return;
    const S32 dx=x-mStartX,dy=y-mStartY;
    if(!mPeeking)
    {
        if(mNow-mPeekAt<.26 && std::abs(dx)<9 && std::abs(dy)<9)return;
        mPeeking=true;
        mPeekIn=mMotion?0.f:1.f;
        mInk=.55f;
        mHintUntil=0.;
        playSignature("echo");
        layout();
    }
    // One detent per print. A continuous reel also works when starting at
    // the far right of the screen where there's only room to wind left.
    const S32 count=S32(mRoll.size());
    const S32 step=llclamp(mW/9,44,78);
    const S32 slot=((mSelected+ll_round(F32(dx)/step))%count+count)%count;
    if(slot!=mNegative)
    {
        mNegative=slot;
        if(mNow>=mNextSound){playSignature("select",slot);mNextSound=mNow+.1;}
    }
    mTargetInk=llclamp(.55f+F32(dy)/llclamp(mH/3,120,250),.08f,1.f);
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id>=0)AurexaAudio::reserveSignatureClick();
    if((id==Roll || id==Print) && !overlayOpen() && !mQuiet && !mPending && selected() && canExpose())
    {
        mPeekId=id;
        mStartX=x;mStartY=y;mNegative=mSelected;
        mPeekAt=LLFrameTimer::getElapsedSeconds();
        mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if(id==Wisp || id==Density)
    {
        if(id==Wisp){mHolding=true;mDownAt=LLFrameTimer::getElapsedSeconds();}
        else {mDensityDrag=true;densityAt(x);}
        mButton[id]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if(id==Blend)
    {
        mDragging=mBlendDrag=true;
        gFocusMgr.setMouseCapture(this);
        adjust(x);
        playSignature("focus");
        return true;
    }
    if(id<0 && mPage==Page::Curtain)
    {
        if(!selected()){activate(Echo);return true;}
        mDragging=true;
        gFocusMgr.setMouseCapture(this);
        slide(x);
        return true;
    }
    if(id<0 && overlayOpen())
    {
        if(!viewing() && !mPanel.pointInRect(x,y))page(Page::World);
        return true;
    }
    return LLPanel::handleMouseDown(x,y,mask);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mPeekId>=0)
    {
        const bool open=!mPeeking && hit(x,y)==mPeekId;
        if(mPeeking && canExpose() && mNegative<S32(mRoll.size()))mSelected=mNegative;
        cancelDrag();
        if(open && available())page(Page::Album);
        else layout();
        return true;
    }
    if(mHolding)
    {
        const bool tap=!mSight && hit(x,y)==Wisp && LLFrameTimer::getElapsedSeconds()-mDownAt<.36;
        cancelDrag();
        if(tap && available())activate(Wisp);
        return true;
    }
    if(mDensityDrag){densityAt(x);cancelDrag();return true;}
    if(mDragging){if(mBlendDrag)adjust(x);else slide(x);cancelDrag();return true;}
    return LLPanel::handleMouseUp(x,y,mask) || overlayOpen();
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mHolding || mPeekId>=0)return true;
    if(mDensityDrag){densityAt(x);return true;}
    if(mDragging){if(mBlendDrag)adjust(x);else slide(x);return true;}
    return LLPanel::handleHover(x,y,mask) || overlayOpen();
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(mHolding || mSight || mPeekId>=0)return true;
    if(mPage==Page::Spirits && hit(x,y)==Density)
    {
        auto& d=mDoubles[mChosen];
        d.opacity=llclamp((d.solid?1.f:d.opacity)-.05f*clicks,.1f,1.f);d.solid=false;
        return true;
    }
    if(mMatch && hit(x,y)==Blend)
    {
        mOpacity=llclamp(mOpacity-.04f*clicks,.08f,.88f);
        return true;
    }
    // Wind the camera to try film formats. Keep the wheel over the old
    // lens while it folds away so a second detent cannot zoom the world.
    if(!overlayOpen() && ((!mQuiet && (hit(x,y)==Cues || hit(x,y)==Wisp)) ||
                          (mQuiet && (hit(x,y)==Frame || (mNow<mWindingUntil &&
                           (mWings[Cues].pointInRect(x,y) || mWings[Wisp].pointInRect(x,y)))))))
    {
        if(clicks && available())
        {
            constexpr S32 count=S32(std::size(ratios));
            mFrame=(mFrame+count+(clicks>0?1:-1))%count;
            if(!mQuiet)activate(Cues);
            else playSignature("select",mFrame);
            mWindingUntil=mNow+.5;
        }
        return true;
    }
    if(mPage==Page::Lens)
    {
        mRadius=llclamp(mRadius-14.f*clicks,60.f,330.f);
        return true;
    }
    if(viewing() || album() || hit(x,y)==Print || hit(x,y)==Roll)
    {
        if(clicks && mRoll.size()>1)activate(clicks>0?Previous:Next);
        return true;
    }
    return overlayOpen() || LLPanel::handleScrollWheel(x,y,clicks);
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(mPeekId>=0){cancelDrag();layout();return true;}
    const auto id=hit(x,y);
    if(id==Talk)LLFloaterReg::showInstance("chat_voice");
    else if((id==Cues || id==Wisp) && !mQuiet)
    {
        if(selected())page(Page::Lens);
        else hint("Capture a photo first to reveal it with the lantern");
    }
    else if(id==Shutter)activate(Studio);
    else if(overlayOpen())page(Page::World);
    else return LLPanel::handleRightMouseDown(x,y,mask);
    return true;
}

// Match Cut and comparisons share one centered, aspect-correct print.
// Changing the matte clips the projection instead of moving its contents.
// Album prints use the same fit inside their paper margins.
void Hud::photo(const Photo& p,const LLRect& area,F32 tilt,F32 opacity,bool compare)
{
    if(area.isEmpty() || !p.image || p.aspect<=0.f)return;
    const bool projected=mQuiet && mProjection>.001f;
    const LLRect bounds=projected?getLocalRect():area;
    const F32 w=llmin(F32(bounds.getWidth()),F32(bounds.getHeight())*p.aspect),h=w/p.aspect;
    if(w<=0.f || h<=0.f)return;
    const F32 ox=F32(bounds.mLeft)+(F32(bounds.getWidth())-w)*.5f;
    const F32 oy=F32(bounds.mBottom)+(F32(bounds.getHeight())-h)*.5f;
    const bool lens=compare && mPage==Page::Lens;
    LLRect visible(ll_round(ox),ll_round(oy+h),ll_round(ox+w),ll_round(oy));
    visible.intersectWith(area);
    if(visible.isEmpty())return;
    // Do not let the feathered lens sample the clamped edge of the texture
    // outside the saved frame. Rotating thumbnails keep their own pivot.
    const LLLocalClipRect clip(visible,lens || projected);
    if(!gGL.getTexUnit(0)->bind(p.image.get()))return;
    const F32 c=std::cos(tilt),s=std::sin(tilt);
    const auto vertex=[&](F32 x,F32 y,F32 a)
    {
        gGL.color4f(1.f,1.f,1.f,a*opacity);
        gGL.texCoord2f(x/w,y/h);
        gGL.vertex2f(ox+w*.5f+c*(x-w*.5f)-s*(y-h*.5f),
                     oy+h*.5f+s*(x-w*.5f)+c*(y-h*.5f));
    };
    gGL.begin(LLRender::TRIANGLES);
    if(lens)
    {
        const F32 x=F32(mLensX)-ox,y=F32(mLensY)-oy,r=mRadius*(1.f-(1.f-mReveal)*(1.f-mReveal));
        F32 dx=1.f,dy=0.f;
        for(S32 i=1;i<=72;++i)
        {
            const F32 a=F_TWO_PI*F32(i)/72.f;
            const F32 nx=std::cos(a),ny=std::sin(a),outer=r+13.f;
            vertex(x,y,1);vertex(x+dx*r,y+dy*r,1);vertex(x+nx*r,y+ny*r,1);
            vertex(x+dx*r,y+dy*r,1);vertex(x+dx*outer,y+dy*outer,0);vertex(x+nx*outer,y+ny*outer,0);
            vertex(x+dx*r,y+dy*r,1);vertex(x+nx*outer,y+ny*outer,0);vertex(x+nx*r,y+ny*r,1);
            dx=nx;dy=ny;
        }
    }
    else
    {
        const F32 left=compare?llclamp(F32(mW)*mSplit-ox,0.f,w):0.f;
        vertex(left,0,1);vertex(w,0,1);vertex(w,h,1);
        vertex(left,0,1);vertex(w,h,1);vertex(left,h,1);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

// The paper and its image have the same pivot. The printed margin never
// cuts across the picture when the print banks on its way to the album.
void Hud::polaroid(const Photo* p,const LLRect& r,F32 tilt,bool caption)
{
    const S32 x=r.getCenterX(),y=r.getCenterY(),size=r.getWidth();
    const F32 k=F32(size)/256.f;
    shade(x,y-6,size*2,size*2);
    mPaper.draw(r,768,0,256,256,1.f,tilt);
    const auto inside=centered(x-ll_round(23.f*k*std::sin(tilt)),y+ll_round(23.f*k*std::cos(tilt)),
                               ll_round(211.f*k),ll_round(165.f*k));
    if(p)
    {
        photo(*p,inside,tilt);
        if(mGrain)mPaper.draw(inside,0,1792,256,256,.18f,tilt);
    }
    else
    {
        const S32 cy=inside.getCenterY();
        light(x,cy,size/2,.7f);
        sparkle(x,cy,size/4,.95f);
    }
    if(caption)text(p?p->time:"Private roll",x+ll_round(tilt*size*.35f),y-ll_round(size*.34f),
                    size-11,ebony,llclamp(size/145.f,.78f,1.05f),false);
}

// A momentary comparison uses the same four local textures as the album.
// The world stays live, and the strip never writes an extra snapshot.
void Hud::contactSheet()
{
    if(mNegative>=S32(mRoll.size()) || restricted())return;
    const auto& shot=mRoll[mNegative];
    photo(shot,getLocalRect(),0.f,mPeekIn*mInk);
    const S32 x=mW/2,y=50-ll_round(22.f*(1.f-mPeekIn));
    const S32 count=S32(mRoll.size());
    const S32 pitch=llmin((mW-38)/count,94),span=pitch*count+16;
    const S32 left=x-span/2;
    const F32 t=mMotion?mTime:0.f;
    shade(x,y,span*2,184,.75f);
    mount(centered(x,y,span,76),9.f,.15f);
    for(S32 side:{-1,1})
        for(S32 dx=12;dx<span-7;dx+=13)
            gl_rect_2d(centered(left+dx,y+side*31,7,4),
                       fade(brass,.5f+.24f*std::cos(t*2.4f-.047f*dx)));
    for(S32 i=0;i<count;++i)
    {
        const S32 mid=left+8+pitch*i+pitch/2;
        const bool active=i==mNegative;
        auto rect=centered(mid,y,pitch-5,48);
        gl_rect_2d(rect,active?mint:fade(brass,.45f));
        if(active)rect.stretch(-1);
        rect.stretch(-1);
        gl_rect_2d(rect,ebony);
        photo(mRoll[i],rect,0.f,active?1.f:.64f);
        if(active)
        {
            light(mid,y+31,42,.44f);
            sparkle(mid,y+31,16,.94f);
        }
    }
    const S32 info=llmin(mW-26,412);
    mount(centered(x,y+65,info,43),10.f,.18f);
    const std::string number=std::to_string(mNegative+1)+" / "+std::to_string(count);
    lettering(number+"   ·   "+shot.time+"   ·   "+std::to_string(ll_round(100.f*mInk))+"%",
              x,y+73,info-14,mint,1.04f);
    const std::string help=count==1?"Drag up to deepen   ·   Release to return":
        info<350?"Left / right to wind   ·   Up / down to blend":"Drag sideways to wind   ·   Up or down to blend   ·   Release to return";
    text(help,x,y+55,info-12,ivory,.92f,false);
}

// Brushed brass above dark enamel. The polished edge is the focus ring.
void Hud::mount(const LLRect& r,F32 radius,F32 heat,bool lit) const
{
    if(r.isEmpty())return;
    using AurexaProfileDraw::rounded;
    using AurexaProfileDraw::mix;
    const auto rim=lit?mint:mix(brass,ivory,heat);
    const auto base=lit?rgb(0x0a5760):mix(rgb(0x112e43),rgb(0x156073),heat);
    // It stands a little above what is behind it.
    for(S32 i=3;i>0;--i)rounded(LLRect(r.mLeft-i+1,r.mTop-2,r.mRight+i-1,r.mBottom-1-i),radius+i-1.f,fade(ebony,.10f),fade(ebony,.20f));
    if(heat>.01f)SignatureRest::glow(F32(r.getCenterX()),F32(r.getCenterY()),r.getWidth()*.62f,r.getHeight()*.95f,mint%(.16f*heat));
    rounded(r,radius,rim,lit?rgb(0x84ded3):mix(rgb(0x6d5230),brass,heat));
    rounded(LLRect(r.mLeft+1,r.mTop-1,r.mRight-1,r.mBottom+1),radius-1.f,base,mix(rgb(0x081a29),rgb(0x0c3345),heat));
    if(r.getWidth()>radius*2.f+8.f)
        gl_rect_2d(LLRect(r.mLeft+ll_round(radius),r.mTop-1,r.mRight-ll_round(radius),r.mTop-2),fade(ivory,.16f+.22f*heat));
}

void Hud::phantom(S32 x,S32 y,S32 size,F32 heat,bool smile,bool asleep)
{
    ghost(F32(x),F32(y),F32(size),heat,smile,asleep,0.f,0.f,0.f);
}

// A non-modal rehearsal. Only the cue buttons and opacity slider take
// input. The user can pose, move or orbit through the reference image.
void Hud::rehearsal()
{
    const F32 ratio=ratios[mFrame];
    const S32 mx=ratio>0.f?llmax(0,ll_round((F32(mW)-F32(mH)*ratio)*.5f*mStage)):0;
    const S32 my=ratio>0.f?llmax(0,ll_round((F32(mH)-F32(mW)/ratio)*.5f*mStage)):0;
    const LLRect area(mx,mH-my,mW-mx,my);
    if(selected() && mProjection>.001f)photo(*selected(),area,0.f,mOpacity*mProjection);
    const LLColor4 black=rgb(0x040f19);
    if(mx>0 || my>0)
    {
        gl_rect_2d(LLRect(0,mH,mx,my),black);
        gl_rect_2d(LLRect(mW-mx,mH,mW,my),black);
        gl_rect_2d(LLRect(0,my,mW,0),black);
        gl_rect_2d(LLRect(mx,mH,mW-mx,mH-my),black);
        gl_rect_2d(area,fade(brass,mStage),false);
    }
    if(mGrid)
    {
        const auto ink=fade(ivory,.54f*mStage);
        for(S32 i=1;i<=2;++i)
        {
            gl_rect_2d(centered(mx+area.getWidth()*i/3,mH/2,1,area.getHeight()),ink);
            gl_rect_2d(centered(mW/2,my+area.getHeight()*i/3,area.getWidth(),1),ink);
        }
    }
    if(!mQuiet)return;
    const S32 x=mW/2;
    if(my<76)shade(x,mH-48,430,140);
    // Two footlights follow the cue title, clear of the actual composition.
    if(mW>=400 && my>=76)
    {
        const F32 beat=mMotion?std::sin(mTime*2.5f):0.f;
        for(S32 side:{-1,1})
        {
            const S32 px=x+side*ll_round(127.f+24.f*beat);
            light(px,mH-48,56,.53f);
            sparkle(px,mH-48,16,.8f+.18f*beat);
        }
    }
    text("GHOSTLIGHT",x,mH-37,240,brass,.95f);
    lettering(framing[mFrame],x,mH-59,240,ivory,1.12f);
    const bool small=mW<480;
    button(Cues,small?"Exit":"Restore");
    button(Frame,formats[mFrame]);
    button(Shutter,small?"Take":"Capture",true);
    button(Grid,mGrid?"Grid on":"Grid off",mGrid);
    button(Match,small?"Match":"Match Cut",mMatch);
    if(mExpose<.48f)
    {
        const F32 pulse=std::sin(F_PI*mExpose/.48f);
        light(x,40,98,.72f*pulse);
        for(S32 sign:{-1,1})sparkle(x+sign*(mBox[Shutter].getWidth()/2-5),40,16,pulse);
    }
    if(mMatch)
    {
        const auto& r=mBox[Blend];
        mount(r,12.f,mHeat[Blend]);
        const S32 end=r.mLeft+9+ll_round((mOpacity-.08f)/.8f*F32(r.getWidth()-18));
        gl_rect_2d(centered(x,r.getCenterY(),r.getWidth()-18,2),fade(brass,.67f));
        light(end,r.getCenterY(),32,.85f);
        sparkle(end,r.getCenterY(),21,1.f);
    }
}

void Hud::button(S32 id,const std::string& label,bool active)
{
    auto r=mBox[id];
    if(r.isEmpty())return;
    // Rows settle one after another when a page opens.
    if(id!=Back && !viewing())
    {
        const F32 late=1.f-SignatureRest::unit((mReveal-.45f*(mPanel.mTop-r.mTop)/llmax(1,mPanel.getHeight()))*1.9f);
        r.translate(0,-ll_round(14.f*late*late));
    }
    const F32 hot=mHeat[id];
    const S32 cx=r.getCenterX(),cy=r.getCenterY();
    const S32 toggle=id==Motion?0:id==Sounds?1:id==Grain?2:id==Pins?3:-1;
    mount(r,id==Back?16.f:10.f,hot,(active && toggle<0) || press(id)>.5f);
    if(id==Back)
    {
        mPaper.draw(centered(cx,cy,19,19),768,384,128,128,1.f,hot*.12f);
        return;
    }
    Icon symbol=Icon::None;
    switch(id)
    {
        case Studio: symbol=Icon::Photo;break;
        case Shutter: symbol=Icon::SmartCamera;break;
        case Roll: symbol=Icon::Image;break;
        case Sky: symbol=Icon::Sky;break;
        case Sessions: symbol=Icon::PhotoSession;break;
        case Search: symbol=Icon::Search;break;
        case Alerts: symbol=Icon::Bell;break;
        case Themes: symbol=Icon::Palette;break;
        case Viewer: symbol=Icon::Sliders;break;
        case Motion: symbol=Icon::Animation;break;
        case Sounds: symbol=Icon::Speaker;break;
        case Grain: symbol=Icon::Material;break;
        case Pins: symbol=Icon::Pin;break;
        case Match: symbol=Icon::LivePreview;break;
        case Echo: symbol=Icon::Clock;break;
        case Moth: symbol=Icon::Sparkles;break;
        case LeaveDouble: symbol=Icon::Sparkles;break;
        case Cues: symbol=Icon::SmartCamera;break;
        case Sight: symbol=Icon::LivePreview;break;
        default:break;
    }
    const bool engraved=!viewing() && r.getWidth()>=154 && symbol!=Icon::None;
    if(engraved)
    {
        const S32 rise=mMotion?ll_round(2.f*hot-2.f*press(id)):0;
        const S32 d=llmin(28,r.getHeight()-4);
        AurexaProfileDraw::rounded(centered(r.mLeft+20,cy,d,d),d*.5f,fade(brass,.86f),fade(brass,.4f));
        AurexaProfileDraw::rounded(centered(r.mLeft+20,cy,d-2,d-2),d*.5f-1.f,rgb(0x174251),ebony);
        AeloIconDraw::draw(symbol,centered(r.mLeft+20,cy+rise,17,17),active?mint:brass,false,false);
        if(hot>.02f)sparkle(r.mLeft+29,cy+8,13,hot);
    }
    S32 right=0;
    if(toggle>=0)
    {
        // A small switch with a light for a knob.
        right=44;
        const F32 on=mFlip[toggle];
        const auto track=centered(r.mRight-27,cy,34,18);
        using AurexaProfileDraw::rounded;
        using AurexaProfileDraw::mix;
        rounded(track,9.f,mix(rgb(0x6d5230),mint,on),mix(rgb(0x4d3a22),rgb(0x4fb5ad),on));
        LLRect slot(track);slot.stretch(-1);
        rounded(slot,8.f,mix(rgb(0x05121d),rgb(0x0a5a60),on),mix(rgb(0x0c2233),rgb(0x117a78),on));
        const S32 knob=track.mLeft+9+ll_round(16.f*on);
        SignatureRest::glow(F32(knob),F32(cy),17.f,17.f,mint%(.6f*on));
        rounded(centered(knob,cy,12,12),6.f,mix(brass,ivory,on),mix(rgb(0x7d5a2c),mint,on));
    }
    const S32 left=engraved?36:5;
    text(label,(r.mLeft+left+r.mRight-right-5)/2,cy,r.getWidth()-left-right-8,active?mint:ivory,1.f,false);
}

void Hud::drawer()
{
    const S32 x=mW/2,top=mPanel.mTop,y=mPanel.getCenterY();
    const S32 w=mPanel.getWidth(),h=mPanel.getHeight();
    gl_rect_2d(getLocalRect(),fade(ebony,.44f*mReveal));
    shade(x,y-8,w*2,h*2);
    peek();
    AurexaProfileDraw::rounded(mPanel,13.f,brass,rgb(0x83623b));
    const LLRect inner(mPanel.mLeft+2,top-2,mPanel.mRight-2,mPanel.mBottom+2);
    AurexaProfileDraw::rounded(inner,12.f,rgb(0x12374b),rgb(0x071927));
    const F32 arrival=1.f-(1.f-mReveal)*(1.f-mReveal);
    const S32 trace=ll_round((w/2-20)*arrival);
    gl_rect_2d(centered(x,top-54,trace*2,1),fade(brass,.64f));
    for(S32 sign:{-1,1})sparkle(x+sign*trace,top-54,9,.9f);
    // Film sprockets follow the edge of the case. A tiny lantern stays
    // lit over the controls, clear of both the wallet and close targets.
    for(S32 sign:{-1,1})
    {
        const S32 edge=x+sign*(w/2-9);
        const S32 holes=(h-74)/17;
        for(S32 i=0;i<holes;++i)
        {
            const F32 glint=.38f+.22f*std::cos(.55f*i-(mMotion?2.2f*mTime:0.f));
            gl_rect_2d(centered(edge,top-68-17*i,4,7),fade(brass,glint));
        }
    }
    const S32 lampX=mPanel.mLeft+31,lightY=top-27;
    const auto lamp=centered(lampX,lightY,34,51);
    mAtlas.draw(lamp,0,0,400,600);
    light(lampX,lightY,54,.66f);
    phantom(lampX,lightY-3,23,.65f);
    mAtlas.draw(lamp,400,0,400,600);
    lettering(album()?"Private roll":"Ghostlight tools",x+(album()?0:31),top-28,w-(album()?120:176),ivory,w>450?1.36f:1.f);
    button(Back,"");
    if(album())
    {
        text("Last four photos  ·  Cleared on sign-out or theme change",x,top-68,w-40,mint,1.f,false);
        if(mRoll.empty())
        {
            const S32 size=llmin(82,h/4);
            const S32 centre=y+llmax(24,h/10);
            for(S32 sign:{-1,1})
            {
                const S32 reel=llmin(size,(w-size-42)/2);
                const S32 shift=mMotion?ll_round(std::sin(mTime*1.4f+sign)*4.f):0;
                mAtlas.draw(centered(x+sign*(size/2+reel/2),centre+shift,reel,reel*241/460),
                            1113,1792,460,241,.82f,sign*.15f);
            }
            phantom(x,centre,size,.3f);
            text("Take your first reference photo",x,y-27,w-40,ivory,1.08f);
            text("Match a pose, compare views or reveal a detail with Lantern.",x,y-49,w-40,mint,.96f,false);
        }
        else
        {
            for(S32 i=0;i<S32(mRoll.size());++i)
            {
                const LLRect& r=mBox[First+i];
                const bool active=mSelected==i;
                if(active)
                {
                    light(r.getCenterX(),r.getCenterY(),r.getWidth()*2,.7f);
                    gl_rect_2d(centered(r.getCenterX(),r.mBottom-5,r.getWidth()-12,2),mint);
                }
                const F32 wind=llclamp((mReveal-.09f*i)*1.45f,0.f,1.f);
                const S32 rise=ll_round(mHeat[First+i]*4.f-8.f*(1.f-wind)*(1.f-wind));
                polaroid(&mRoll[i],centered(r.getCenterX(),r.getCenterY()+rise,r.getWidth(),r.getHeight()),
                         (1.f-wind)*.08f*(i%2?1.f:-1.f),true);
            }
            button(Echo,"Time Echo");
            button(Moth,"Lantern");
            button(Match,"Match Cut");
            button(Remove,mConfirm?"Confirm delete":"Delete photo",mConfirm);
        }
        button(Shutter,"Capture",true);
        button(Studio,"Photo Studio");
    }
    else
    {
        for(S32 id:{Studio,Roll,Sky,Sessions,Search,Alerts,Themes,Viewer,Motion,Sounds,Grain,Pins,Wallet})
        {
            const bool toggle=id==Motion || id==Sounds || id==Grain || id==Pins;
            const bool on=toggle && (id==Motion?gSavedSettings.getBOOL("AeloGhostlightMotion"):
                                    id==Sounds?gSavedSettings.getBOOL("AeloGhostlightSounds"):id==Pins?mPins:mGrain);
            button(id,titles[id],on);
        }
    }
}

void Hud::draw()
{
    if(mW<=0 || mH<=0)return;
    const F32 t=mMotion?mTime:0.f;
    if(mPeeking)contactSheet();
    else if(viewing() && selected())
    {
        const bool lens=mPage==Page::Lens;
        photo(*selected(),getLocalRect(),0.f,mReveal,true);
        if(lens)
        {
            const F32 radius=mRadius*(1.f-(1.f-mReveal)*(1.f-mReveal))+6.f;
            for(S32 i=0;i<60;++i)
            {
                const F32 a=.12f*t+F_TWO_PI*F32(i)/60.f;
                const S32 x=mLensX+ll_round(std::cos(a)*radius),y=mLensY+ll_round(std::sin(a)*radius);
                if(i%10==0){light(x,y,23,.8f);sparkle(x,y,10,.93f);}
                else gl_rect_2d(centered(x,y,2,2),fade(mint,.8f));
            }
            // Keep the guide outside the area being compared.
            const S32 side=mLensX<mW/2?1:-1;
            const S32 guideX=llclamp(mLensX+side*ll_round(radius+26.f),32,mW-32);
            phantom(guideX,llclamp(mLensY+ll_round(5.f*std::sin(2.5f*t)),108,mH-98),49,.25f);
            light(mLensX,mLensY,42,.74f);
            sparkle(mLensX,mLensY,16,1.f);
        }
        else
        {
            const S32 x=ll_round(mW*mSplit);
            gl_rect_2d(centered(x,mH/2,4,mH),fade(ebony,.72f));
            gl_rect_2d(centered(x,mH/2,2,mH),brass);
            light(x,mH/2,78,.8f);
            sparkle(x,mH/2,31,1.f);
            for(S32 sign:{-1,1})
            {
                const S32 tx=x+sign*51;
                shade(tx,mH/2,132,57);
                text(sign<0?"LIVE":"PHOTO",tx,mH/2,74,ivory,.94f);
            }
        }
        button(Back,"");
        button(Previous,"<");button(Next,">");
        button(Roll,std::to_string(mSelected+1)+" / "+std::to_string(mRoll.size())+"   ·   "+selected()->time);
        button(Echo,"Time Echo",!lens);button(Moth,"Lantern",lens);
        shade(mW/2,80,624,69);
        text(lens?"Move the lantern  ·  Scroll to resize  ·  Esc to leave":
                  "Drag to compare  ·  Scroll for photos  ·  Esc to leave",mW/2,80,mW-26,ivory,1.f);
    }
    else if(mSight)sightOverlay();
    else if(mPage==Page::Spirits)spiritDrawer();
    else if(overlayOpen())drawer();
    else
    {
        if(mQuiet || mStage>.001f)rehearsal();
        if(mStage<.999f)lantern();
        const LLRect& r=mBox[Print];
        const S32 x=r.getCenterX(),y=r.getCenterY();
        if(!r.isEmpty() && mMotion && mExpose<1.26f && selected())
        {
            const F32 u=llclamp((mExpose-.22f)/1.04f,0.f,1.f),p=u*u*(3.f-2.f*u);
            const F32 lift=std::sin(p*F_PI);
            const S32 size=ll_round(r.getWidth()*(.16f+.84f*p+.38f*lift));
            const auto& start=mBox[Shutter];
            const auto flight=centered(ll_round((1.f-p)*start.getCenterX()+p*x),
                ll_round((1.f-p)*start.getCenterY()+p*y+lift*mH*.17f),size,size);
            if(u>0.f)polaroid(selected(),flight,.3f*lift-.072f,u>.78f);
        }
        else if(!r.isEmpty())
            polaroid(selected(),r,-.072f+.062f*mHeat[Print]+.011f*std::sin(.9f*t),true);
        spiritEffects();
    }
    if(mHintUntil>mNow && (!overlayOpen() || album() || mPage==Page::Spirits))
    {
        const S32 w=llmin(402,mW-24);
        const S32 y=overlayOpen()?llmin(mH-20,mPanel.mTop+24):llmin(mH-82,mFloor+34);
        AurexaProfileDraw::rounded(centered(mW/2,y,w,34),8.f,fade(ebony,.94f),fade(ebony,.96f));
        text(mHint,mW/2,y,w-14,ivory,.98f,false);
    }
    LLPanel::draw();
}
} // namespace Ghostlight

