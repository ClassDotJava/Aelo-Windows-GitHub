// SPDX-License-Identifier: LGPL-2.1-only
// One coordinate system for the glass, its native focus targets and drag capture.
namespace Chroma
{
using AurexaProfileDraw::mix;
using AurexaProfileDraw::rounded;
using AurexaProfileDraw::ellipse;
using AeloAppearance::rgb;
using SignatureRest::unit;
using SignatureRest::ease;
namespace Glass=AeloNativePremium::SignatureFinish::Liquid;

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

LLHandle<LLView> picker;
bool requested=false;

class Hud final : public SignaturePanel
{
    using Launch=std::function<bool(const std::string&,bool)>;
    enum : S32
    {
        Drop,Inventory,Outfits,Chat,Camera,Places,Tools,Brand,Region,Wallet,Talk,Sound,Alerts,Pick,
        Close,Follow,Filter,Previous,Next,Apply,Swatch,Result=Swatch+5,Pearl=Result+4,Count=Pearl+6
    };
    static constexpr const char* labels[]={
        "Open or merge tools · Drag to sample · Scroll to resize · Right-click for Style Match",
        "Inventory","Outfits","Chat","Camera","Places","Tools",
        "Style Match · Right-click for Themes","Places · Right-click for world map",
        "Buy L$","Hold to talk · Right-click for voice settings","Volume mixer","Notifications",
        "Pick a world color · Right-click for Style Match","Close Style Match",
        "Follow outfit thumbnail colors when changing looks","Filter by item type",
        "Previous matches","More matches","Apply palette · Right-click to restore Cherry"
    };
    static_assert(std::size(labels)==Swatch);
    static constexpr const char* filters[]={"In your inventory","Clothing","Objects","Outfits"};
    struct Bead
    {
        F32 x=0.f,y=0.f,diameter=0.f,opacity=1.f;
        LLRect rect() const
        {
            const S32 d=ll_round(diameter);
            return centered(ll_round(x),ll_round(y),d,d);
        }
    };
    struct Pin {bool set=false; F32 x=0.f,y=0.f;};
    struct ReturnFlight {Bead start; F64 until=0.;};
    Launch mRun;
    std::function<void()> mDirectory;
    SignatureAtlas mArt{"aurexa/signature/chroma-glass.png"};
    MatchIndex mMatches;
    OutfitWatch mOutfit;
    LLLineEditor* mSay=nullptr;
    std::array<LLButton*,Count> mButtons{};
    std::array<LLRect,Count> mBox{};
    std::array<F32,Count> mHeat{};
    std::array<Bead,Tools+1> mBead{};
    std::array<Pin,Tools+1> mPins{};
    std::array<Bead,Tools+1> mPlacedPins{};
    LLRect mLauncherBounds;
    std::array<ReturnFlight,Tools+1> mFlight{};
    std::array<LLColor4,5> mColors{};
    // A pour is visual only. The preference commits even if the animation is skipped.
    struct Pour
    {
        F32 remaining=0.f,x=0.f,y=0.f;
        LLColor4 from, to;
        S32 into=Drop;
    } mPour,mReturn;
    // The liquid's own movement. It never moves a click target.
    struct Spring
    {
        F32 at=0.f,speed=0.f;
        void step(F32 dt,F32 target,F32 pull,F32 drag)
        {
            speed+=((target-at)*pull-speed*drag)*dt;
            at+=speed*dt;
        }
    };
    struct Liquid {Spring jelly,level,slosh; F32 x=0.f; bool joined=true; F32 at=0.f;};
    static constexpr S32 Say=Count;             // the chat bar is glass too
    std::array<Liquid,Count+1> mLiquid{};
    size_t mTyped=0;
    F32 mBorn=0.f;                              // the bars run out of single drops
    F32 mSize=1.f;                              // the launcher, as you like it
    struct Splash {F32 x=0.f,y=0.f,vx=0.f,vy=0.f,size=0.f,life=0.f; LLColor4 color;};
    std::array<Splash,24> mSplash{};
    size_t mNextSplash=0;
    F32 mSpin=0.f;
    // The last colors stay beside the core, one click away.
    std::array<LLColor4,6> mPearls{};
    std::array<Bead,6> mPearl{};
    LLRect mPanel,mChat,mStatus,mItems;
    LLUUID mAccount,mSession,mPressedItem;
    S32 mW=0,mH=0,mHover=-1,mGrab=-1,mX=0,mY=0,mStartX=0,mStartY=0;
    S32 mSampleX=0,mSampleY=0,mChosen=0,mFilter=0,mPage=0,mRows=2;
    F32 mD=0.f,mBloom=0.f,mReveal=0.f,mTime=0.f,mPulse=0.f;
    F64 mNow=0.,mHintUntil=0.,mPickUntil=0.,mTagUntil=0.,mWake=0.;
    bool mExpanded=true,mPanelOpen=false,mArmed=false,mDragging=false,mVoice=false;
    bool mAnimate=false,mCovered=false,mPending=false,mFollow=false,mFocused=false;
    std::string mHint,mSource;
    LLColor4 mTint=rgb(0x981D34);
    const LLColor4 white=rgb(0xfffcfa),ink=rgb(0x19181e),silver=rgb(0xdcdbe3);
    bool sampling() const {return mArmed || mPending || (mGrab==Drop && mDragging);}
    bool restricted() const {return AurexaRLV::blocked("showinv");}
    S32 capacity() const {return mRows*2;}
    S32 maxPage() const {return llmax(0,mMatches.size()-1)/capacity();}
    S32 index(S32 id) const {return mPage*capacity()+id-Result;}
    bool pinned(S32 id) const {return id>Drop && id<=Tools && mPlacedPins[id].diameter>0.f;}
    static std::string hex(const LLColor4& c)
    {
        return llformat("#%02X%02X%02X",U32(ll_round(unit(c.mV[0])*255.f)),
            U32(ll_round(unit(c.mV[1])*255.f)),U32(ll_round(unit(c.mV[2])*255.f)));
    }
    void sound(const char* cue,S32 step=0) const
    {
        if(mFocused && gSavedSettings.getBOOL("AeloChromaSounds"))AurexaAudio::playSignature(cue,step);
    }
    void hint(const std::string& s){mHint=s;mHintUntil=mNow+3.;}
    void stopVoice(){if(mVoice){mVoice=false;mRun("speak",true);}}
    void release()
    {
        mGrab=-1;mDragging=false;mPressedItem.setNull();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
    }
    void cancelPicker()
    {
        if(picker.get()==this){requested=false;picker=LLHandle<LLView>();}
        mArmed=mPending=false;
        setMouseOpaque(false);
    }
    void setFollow(bool on)
    {
        mFollow=on;
        gSavedSettings.setBOOL("AeloChromaFollow",on);
        if(!on)mOutfit.clear();
    }
    static U32 packed(const LLColor4& c)
    {
        U32 value=0;
        for(S32 k=0;k<3;++k)value=value<<8|U32(ll_round(unit(c.mV[k])*255.f));
        return value;
    }
    void readPearls()
    {
        static constexpr U32 first[]={0x1E63C8,0x1F8A5B,0xE0A01E,0x6F45C4,0xD96A88,0xB4B5BC};
        const LLSD values=gSavedSettings.getLLSD("AeloChromaPearls");
        for(S32 i=0;i<S32(mPearls.size());++i)
        {
            const U32 value=values.isArray() && i<S32(values.size())?U32(llclamp(values[i].asInteger(),0,0xFFFFFF)):first[i];
            mPearls[i]=rgb(value);
        }
        labelPearls();
    }
    void labelPearls()
    {
        for(S32 i=0;i<S32(mPearls.size());++i)
            if(mButtons[Pearl+i])mButtons[Pearl+i]->setToolTip("Pour back "+colorName(mPearls[i])+" · "+hex(mPearls[i]));
    }
    void savePearls()
    {
        LLSD values=LLSD::emptyArray();
        for(const auto& c:mPearls)values.append(LLSD::Integer(packed(c)));
        gSavedSettings.setLLSD("AeloChromaPearls",values);
        labelPearls();
    }
    // The color that is leaving takes the place of the new one, or the oldest.
    S32 keep(const LLColor4& next)
    {
        const auto old=AurexaThemePalette::chromaColor();
        if(packed(old)==packed(next))return -1;
        S32 slot=S32(mPearls.size())-1;
        for(S32 i=0;i<S32(mPearls.size());++i)
        {
            if(packed(mPearls[i])==packed(old))return -1;
            if(packed(mPearls[i])==packed(next))slot=i;
        }
        mPearls[slot]=old;
        savePearls();
        return slot;
    }
    void recall(S32 slot)
    {
        const auto next=mPearls[slot];
        const auto from=mPearl[slot];
        if(mAnimate && !mBox[Drop].isEmpty())mPour={1.f,from.x,from.y,mTint,next};
        else mPour.remaining=0.f;
        const S32 home=keep(next);
        if(home>=0 && mPour.remaining>0.f)mReturn={1.f,mBead[Drop].x,mBead[Drop].y,next,mPearls[home],Pearl+home};
        setFollow(false);
        palette(next,"Current palette");
        AurexaThemePalette::setChromaColor(next);
        sound("apply");
        hint(colorName(next)+"   "+hex(next));
    }
    void palette(const LLColor4& base,const std::string& source)
    {
        mSource=source;mPage=mChosen=0;
        mColors[0]=base;
        LLColor4 light=base;
        const F32 peak=llmax(.01f,llmax(base.mV[0],llmax(base.mV[1],base.mV[2])));
        for(S32 k=0;k<3;++k)light.mV[k]=unit(base.mV[k]/peak);
        mColors[1]=peak>.92f?mix(base,white,.32f):mix(light,white,.055f);
        mColors[2]=mix(base,rgb(0x251d1b),.68f);
        mColors[3]=mix(base,rgb(0x0c0d11),.93f);
        mColors[4]=mix(base,rgb(0xe8e7ec),.94f);
    }
    void inspect(bool on)
    {
        cancelPicker();release();
        if(on && restricted()){hint("Inventory is unavailable");return;}
        if(mPanelOpen!=on)sound(on?"open":"close");
        mPanelOpen=on;
        if(!on){mMatches.pause();mTagUntil=0.;}
        layout();
    }
    void requestPick(S32 x,S32 y)
    {
        if(!mFocused || !gViewerWindow || !gAgent.getRegion() || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE)
        {cancelPicker();return;}
        mArmed=false;mPending=true;mSampleX=x;mSampleY=y;mPickUntil=mNow+1.;
        picker=getHandle();requested=true;
    }
    void openItem(const LLUUID& item)
    {
        if(item.isNull() || restricted() || !mMatches.open(item))hint("This item is no longer available");
        else sound("open");
    }
    void activate(S32 id)
    {
        if(sampling() || id<0 || id>=Count)return;
        if(id>=Pearl){recall(id-Pearl);return;}
        if(id>=Result){openItem(mMatches.id(index(id)));return;}
        if(id>=Swatch){mChosen=id-Swatch;mPage=0;sound("select",mChosen);return;}
        if(id>=Inventory && id<=Tools)sound("select",id-Inventory);
        if(id>Tools)
        {
            // A press rings through the glass and throws a few drops.
            const auto& r=mBox[id];
            const bool here=r.pointInRect(mX,mY);
            kick(id,2.2f);mLiquid[id].slosh.speed+=mAnimate?2.4f:0.f;
            splash(here?F32(mX):F32(r.getCenterX()),F32(r.getCenterY()),mix(mTint,white,.25f),id==Close || id==Filter?0:4,.3f*r.getHeight());
        }
        if(id<=Tools){kick(id,2.6f);splash(mBead[id].x,mBead[id].y,id==Drop?mTint:mix(mTint,white,.25f),id==Drop?9:5,mBead[id].diameter*.46f);}
        switch(id)
        {
        case Drop:
            mExpanded=!mExpanded || mBloom<.52f;mWake=mNow+4.;mSpin=1.f;
            sound(mExpanded?"open":"close");break;
        case Tools: mDirectory();break;
        case Brand: inspect(!mPanelOpen);break;
        case Inventory: if(!restricted())mRun("inventory",false);else hint("Inventory is unavailable");break;
        case Outfits: if(!restricted())mRun("appearance",false);else hint("Outfits are unavailable");break;
        case Camera: mRun("snapshot",false);break;
        case Places: case Region:
            if(!AurexaRLV::blocked("showloc") && !restricted())mRun("places",false);
            else hint("Places unavailable");
            break;
        case Chat: mRun("chat",false);break;
        case Wallet: LLBuyCurrencyHTML::openCurrencyFloater();break;
        case Talk: if(!LLVoiceClient::getInstance()->voiceEnabled())LLFloaterReg::showInstance("chat_voice");break;
        case Sound: LLFloaterReg::toggleInstance("aelo_volume_mixer");break;
        case Alerts: mRun("notification_well_window",false);break;
        case Pick:
            if(restricted()){hint("Style Match is unavailable");break;}
            stopVoice();mArmed=true;setMouseOpaque(true);sound("focus");
            break;
        case Close: inspect(false);break;
        case Follow:
            setFollow(!mFollow);sound(mFollow?"on":"off");
            hint(mFollow?"Following outfit thumbnails":"Manual palette");break;
        case Filter: mFilter=(mFilter+1)%4;mPage=0;sound("select",mFilter);break;
        case Previous: case Next: turn(id==Next?1:-1);break;
        case Apply:
        {
            const auto& source=mBox[Swatch+mChosen];
            if(mAnimate && !source.isEmpty() && !mBox[Drop].isEmpty())
                mPour={1.f,F32(source.getCenterX()),F32(source.getCenterY()),mTint,mColors[mChosen]};
            else mPour.remaining=0.f;
            keep(mColors[mChosen]);
            setFollow(false);AurexaThemePalette::setChromaColor(mColors[mChosen]);
            sound("apply");
            if(mPour.remaining>0.f)mHintUntil=0.;
            else hint(colorName(mColors[mChosen])+"   "+hex(mColors[mChosen]));
            break;
        }
        default: break;
        }
    }
    void turn(S32 increment)
    {
        const S32 page=llclamp(mPage+increment,0,maxPage());
        if(mPage!=page){mPage=page;sound("select",page%5);layout();}
    }
    void readPins()
    {
        const LLSD values=gSavedSettings.getLLSD("AeloChromaPins");
        mPins={};
        for(S32 id=Inventory;id<=Tools;++id)
        {
            const auto& p=values[labels[id]];
            if(!p.isArray() || p.size()!=2)continue;
            F32 x=F32(p[0].asReal()),y=F32(p[1].asReal());
            if(std::isfinite(x) && std::isfinite(y))mPins[id]={true,unit(x),unit(y)};
        }
    }
    Bead pinAt(F32 x,F32 y) const
    {
        const F32 d=pinSize(),inset=d*.5f;
        return {llclamp(x,inset+6,mW-inset-6),llclamp(y,inset+66,mH-inset-68),d,1.f};
    }
    bool pinCrowded(S32 id,const Bead& pin) const
    {
        for(S32 i=Inventory;i<=Tools;++i)
            if(i!=id && pinned(i) && std::hypot(mPlacedPins[i].x-pin.x,mPlacedPins[i].y-pin.y)<pin.diameter+5.f)
                return true;
        return false;
    }
    void savePin(S32 id,S32 x,S32 y,bool dock)
    {
        const Bead pin=pinAt(F32(x),F32(y));
        const auto bounds=pin.rect();
        dock=dock || bounds.overlaps(mLauncherBounds);
        if(!dock)
        {
            if(!mPanel.isEmpty() && bounds.mRight>=mPanel.mLeft){hint("Pin beside Style Match");return;}
            if(pinCrowded(id,pin)){hint("Leave a little room between pins");return;}
        }
        if(dock && mAnimate)
        {
            mFlight[id]={mBead[id],mNow+.36};
            mWake=mNow+3.;
        }
        mPins[id]=dock?Pin{}:Pin{true,pin.x/mW,pin.y/mH};
        LLSD values=LLSD::emptyMap();
        for(S32 i=Inventory;i<=Tools;++i)if(mPins[i].set)
        {
            LLSD point=LLSD::emptyArray();point.append(mPins[i].x);point.append(mPins[i].y);
            values[labels[i]]=point;
        }
        gSavedSettings.setLLSD("AeloChromaPins",values);
        hint(dock?"Returned to launcher":"Pinned   ·   Right-click to return");
        sound(dock?"close":"pin");
    }
    F32 pinSize() const {return llclamp(.67f*mD,44.f,78.f);}
    static bool inside(const Bead& b,S32 x,S32 y)
    {
        const F32 dx=b.x-x,dy=b.y-y;
        return dx*dx+dy*dy<=.25f*b.diameter*b.diameter;
    }
    S32 hit(S32 x,S32 y) const
    {
        const bool panel=mPanelOpen && mReveal>=.72f;
        for(S32 i=Count-1;i>=0;--i)
        {
            if(i>=Close && i<Pearl && !panel)continue;
            if(!mBox[i].isEmpty() && mBox[i].pointInRect(x,y) && (i>Tools || inside(mBead[i],x,y)))return i;
        }
        return -1;
    }
    void kick(S32 id,F32 strength)
    {
        if(mAnimate && id>=0 && id<=Count)mLiquid[id].jelly.speed+=strength;
    }
    void splash(F32 x,F32 y,const LLColor4& color,S32 count,F32 edge)
    {
        if(!mAnimate)return;
        for(S32 i=0;i<count;++i)
        {
            // A golden-angle fan looks loose and needs no random numbers.
            const F32 a=2.39996f*(i+mNextSplash)+mTime,push=mD*(.9f+.22f*((i*7)%5));
            auto& s=mSplash[mNextSplash++%mSplash.size()];
            s={x+edge*std::cos(a),y+edge*std::sin(a),push*std::cos(a),push*(std::sin(a)+.55f),
               llclamp(mD*(.045f+.016f*((i*5)%4)),4.f,12.f),1.f,color};
        }
    }
    Bead posed(S32 id,bool down) const;
    // Everything the core feeds changes when the new drop lands in it.
    LLColor4 pigment() const
    {
        return mPour.remaining>0.f && mPour.into==Drop?mix(mPour.from,mPour.to,ease(unit(1.f-mPour.remaining/.29f))):mTint;
    }
    static void settle(Liquid& liquid,F32 dt,F32 level,F32 push);
    void flow(F32 dt);
    void stir(F32 dt);
    void resize(S32 clicks);
    void layout();
    void panelLayout();
    void paintWorld();
    void paintPanel();
    void paintPour();
    void stream(const Pour& pour,F32 x,F32 y);
    void lens(const LLRect& slot,const LLColor4& color,F32 hot,bool selected);
    void pool(F32 x,F32 y,F32 rx,F32 ry,F32 level,F32 tilt,const LLColor4& color,F32 alpha);
    bool metal(const LLRect& r,S32 row,F32 turn,F32 alpha=1.f);
    void paintPicker();
    void paintTag(S32 x,S32 y);
    void paintBead(S32 id,bool over,bool down);
    void material(const Bead& b,const LLColor4& color,F32 hot,F32 phase,bool neutral=false,const Liquid* liquid=nullptr);
    void link(S32 id,bool down);
    void glass(const LLRect& r,S32 radius);
    Glass::Body body(const LLRect& r,S32 id) const;
    void bar(const Glass::Body& b,const LLColor4& color,F32 hot,F32 stir=0.f,F32 alpha=1.f);
    void name(S32 id);
    // The color as it stands in smoked glass: black is poured as mercury.
    LLColor4 wet() const {return Glass::dye(pigment(),false);}
    void glyph(const LLRect& r,S32 tile,S32 size,const LLColor4& color);
    void word(const std::string& s,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,
              bool bold=false,LLFontGL::HAlign align=LLFontGL::HCENTER) const;
public:
    Hud(const LLPanel::Params& p,Launch run,std::function<void()> directory):
        SignaturePanel(p),mRun(std::move(run)),mDirectory(std::move(directory))
    {
        setFollowsAll();setFocusRoot(true);
        for(S32 i=0;i<Count;++i)
        {
            if(i==Tools)continue; // Orbit supplies a native All tools button.
            const std::string caption=i<Swatch?std::string(labels[i]):
                i<Result?"Palette color "+std::to_string(i-Swatch+1):
                i<Pearl?"Show inventory match "+std::to_string(i-Result+1):"Recent color "+std::to_string(i-Pearl+1);
            auto* b=headerHitControl(*this,caption,[this,i]{activate(i);},false);
            if(i>=Inventory && i<=Places)b->setToolTip(caption+" · Drag to pin or right-click to return");
            mButtons[i]=b;b->setVisible(false);
        }
        mButtons[Talk]->setMouseDownCallback([this](LLUICtrl*,const LLSD&){
            if(LLVoiceClient::getInstance()->voiceEnabled())mVoice=mRun("speak",false);
        });
        mButtons[Talk]->setMouseUpCallback([this](LLUICtrl*,const LLSD&){stopVoice();});
        LLLineEditor::Params pSay;
        pSay.name("Chroma nearby chat");pSay.max_length.bytes(1023);pSay.commit_on_focus_lost(false);
        pSay.font(LLFontGL::getFontSansSerif());pSay.draw_focus_border(false);pSay.border.border_thickness(0);
        pSay.text_color(LLUIColor(white));pSay.cursor_color(LLUIColor(white));pSay.text_tentative_color(LLUIColor(silver));
        pSay.background_image(LLUI::getUIImage("AurexaTransparent"));
        pSay.background_image_focused(LLUI::getUIImage("AurexaTransparent"));
        pSay.background_image_disabled(LLUI::getUIImage("AurexaTransparent"));
        mSay=LLUICtrlFactory::create<LLLineEditor>(pSay);
        mSay->setLabel(LLStringExplicit("Say something…"));
        mSay->setCommitCallback([this](LLUICtrl*,const LLSD&){
            const auto s=mSay->getText();
            if(!s.empty())
            {
                AeloNearbyRibbon::say(s);
                // What you said leaves the glass, and the Chat tool takes it in.
                kick(Count,3.f);kick(Chat,2.4f);
                splash(mChat.mRight-24.f,F32(mChat.mTop),mix(mTint,white,.2f),7,4.f);
            }
            mSay->clear();
        });
        mSay->setVisible(false);addChild(mSay);
    }
    void sleep() override
    {
        cancelPicker();release();stopVoice();mMatches.clear();mOutfit.clear();mSay->clear();
        mSay->setVisible(false);
        for(auto* b:mButtons)if(b)b->setVisible(false);
        mPanelOpen=false;mNow=mTagUntil=mHintUntil=0.;mBloom=mBorn=mReveal=mPulse=mSpin=mPour.remaining=mReturn.remaining=0.f;
        mLiquid={};mSplash={};
        mHeat.fill(0.f);mFlight={};mSession.setNull();mAccount.setNull();
    }
    bool pauseForMode() override
    {
        cancelPicker();release();stopVoice();mMatches.pause();mPour.remaining=mReturn.remaining=0.f;mNow=0.;return true;
    }
    void settings() override {inspect(true);}
    bool overlayOpen() const override {return sampling();}
    void toolSeats(S32 places,std::vector<LLRect>& seats) const override;
    void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face) override;
    LLRect allToolsBox() const override {return sampling()?LLRect():mBox[Tools];}
    LLRect voiceBox() const override {return sampling()?LLRect():mBox[Talk];}
    S32 height() const override {return 60;}
    S32 stackEnd() const override {return mExpanded?ll_round(3.34f*mD)+22:0;}
    void drawAllTools(const LLRect&,bool over,bool down) override {paintBead(Tools,over,down);}
    void drawDirectory(const LLRect& r,const std::string& title) override
    {
        metal(centered(r.mLeft+25,r.mTop-22,33,33),1024,0.f);
        word(title,r.mLeft+48,r.mTop-23,r.getWidth()-92,15.f,AurexaThemePalette::current().text,true,LLFontGL::LEFT);
    }
    void tick(const LLCoordGL& mouse,bool covered,bool fresh) override;
    bool key(KEY code,MASK mask,bool repeated) override;
    bool handleKeyHere(KEY code,MASK mask) override {return key(code,mask,false)||LLPanel::handleKeyHere(code,mask);}
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleRightMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override {mGrab=-1;mDragging=false;mPressedItem.setNull();LLPanel::onMouseCaptureLost();}
    void sampleWorld();
    void draw() override;
};
#include "llaelochromacontrols.inc"
#include "llaelochromaglass.inc"
}
