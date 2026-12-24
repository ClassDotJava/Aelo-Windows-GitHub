// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp. The world HUD keeps its actual tools and hit
// targets. Only the watch, its time controls and the sky chart are new.
namespace MeridianHUD
{
namespace Art = AeloNativePremium::Meridian;
using Icon = AeloIcons::Icon;
namespace Clock = AeloMeridianClock;

bool starsAllowed()
{
    return !AurexaRLV::blocked("showminimap") && !AurexaRLV::blocked("showloc") &&
           !AurexaRLV::blocked("shownames");
}

struct Choice
{
    const char* label;
    const char* tip;
    Icon icon;
    Clock::Source mode;
    F32 hour;
};
constexpr Choice choices[] = {
    {"Live",   "Follow your local clock",  Icon::Clock, Clock::Local, 0.f},
    {"Region", "Follow the region sky",    Icon::Web,   Clock::Region,0.f},
    {"Dawn",   "Dawn · 06:15",             Icon::None,  Clock::Fixed, 6.25f},
    {"Day",    "Day · 12:30",              Icon::Sky,   Clock::Fixed, 12.5f},
    {"Dusk",   "Dusk · 18:42",             Icon::None,  Clock::Fixed, 18.7f},
    {"Night",  "Night · 23:15",            Icon::Moon,  Clock::Fixed, 23.25f},
    {"24h",    "Preview a full day",       Icon::Play,  Clock::Tour,  0.f}
};

F32 phase()
{
    return Art::seconds(!AeloHudPack::reduceDockMotion());
}

bool motionAllowed()
{
    return !AeloAppearance::tokens.reduceMotion && AeloAppearance::tokens.premiumMotion;
}

void choose(const Choice& choice)
{
    if (!AeloNativePremium::isMeridian(AurexaGlass::premiumStyle())) return;
    if (choice.mode==Clock::Fixed) Clock::setHour(choice.hour);
    else if (choice.mode==Clock::Tour && Clock::mode()==Clock::Tour) Clock::setHour(Art::palette().hour,false);
    else if (choice.mode!=Clock::Tour || motionAllowed()) Clock::setMode(choice.mode);
}

// Enamel with gold shoulders, for the layouts that keep a straight tray.
void casework(const LLRect& box,bool upright,F32 t)
{
    if (box.isEmpty()) return;
    const auto& p=Art::palette();
    const F32 radius=.5f*(upright?box.getWidth():box.getHeight());
    Art::plate(box,radius);
    if (llmin(box.getWidth(),box.getHeight())<24) return;
    const F32 length=F32(upright?box.getHeight():box.getWidth());
    if (!upright) Art::gleam(box.mLeft+radius,box.mRight-radius,F32(box.mTop)-.5f,t,1.f);
    // Two engraved strokes sweep in from each end and meet at a stone.
    const auto at=[&](F32 along,F32 across) {
        return upright ? MeridianScene::Point{F32(box.getCenterX())+across,box.mBottom+along} :
            MeridianScene::Point{box.mLeft+along,F32(box.getCenterY())+across}; };
    const F32 reach=llmin(radius*1.9f,length*.30f);
    for (const F32 end : {0.f,1.f}) for (const F32 side : {-1.f,1.f})
        Art::ribbon(21,[&](S32 i) {
            const F32 u=F32(i)/20.f,along=4.f+reach*u;
            return at(end>0.f?length-along:along,side*(radius-5.5f)*std::sin(llmin(1.f,u*1.5f)*F_PI_BY_TWO)); },
            [&](S32 i) { return AurexaProfileDraw::mix(p.rim,p.gold,.45f)%(.9f-.9f*F32(i)/20.f); },.4f);
    for (const F32 u : {3.f,length-3.f})
    {
        const auto q=at(u,0.f);
        MeridianScene::jewel(q[0],q[1],llmin(9.f,radius*.36f),t);
    }
}

// A bowed, graduated scale of the day. Its sun stands at the same hour as the
// large clock and the sky in Home, also while the rim is being turned.
void scale(S32 left,S32 right,S32 y,F32 t)
{
    const auto& p=Art::palette();
    const F32 width=F32(right-left);
    if (width<110.f) return;
    const F32 depth=llmin(11.f,width*.028f);
    const auto at=[&](F32 u){ return MeridianScene::Point{left+width*u,y+1.f-4.f*u*(1.f-u)*depth}; };
    constexpr S32 count=65;
    const auto along=[&](S32 i){ return at(F32(i)/(count-1)); };
    MeridianScene::shade(count,along,-7.f,.2f);
    Art::plain(); gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i=0;i<count;++i)
    {
        const auto q=along(i);
        Art::tint(p.raised); gGL.vertex2f(q[0],F32(y)+2.f);
        Art::tint(p.face); gGL.vertex2f(q[0],q[1]);
    }
    Art::done();
    MeridianScene::rail(count,along,[&](S32 i){ const F32 u=F32(i)/(count-1); return .6f+4.f*u*(1.f-u); },std::fmod(t*.09f,1.f)*1.5f-.25f,2.f);
    {
        const Art::Pen pen;
        const S32 ticks=width>=360.f?96:width>=210.f?48:24;
        for (S32 i=1;i<ticks;++i)
        {
            const F32 u=F32(i)/ticks;
            const auto q=at(u);
            const bool hour=i%(ticks/24)==0;
            pen.line(q[0],q[1]+2.4f,q[0],llmin(F32(y)+2.f,q[1]+(hour?6.4f:4.4f)),AurexaProfileDraw::mix(p.rim,p.accent,hour?.8f:.1f)%(hour?.85f:.5f),.22f);
        }
    }
    const auto sun=at(p.hour/24.f);
    Art::luminary(sun[0],sun[1],5.8f,1.f,1.1f,1.1f,t*.12f);
}

void clasp(const LLRect& tray,const LLRect& clock,F32 over,F32 held,F32 t)
{
    casework(tray,false,t);
    if (clock.isEmpty()) return;
    Art::fins(clock,t);
    MeridianScene::watch(clock,over,held,t);
}

// Thin brass rings on the home key and the compact Orbit bar, with the sun
// or moon going round.
void orrery(S32 x,S32 y,F32 t)
{
    const auto& p=Art::palette();
    const auto& air=Art::air();
    const F32 u=F32(x),v=F32(y);
    {
        const Art::Pen pen;
        pen.disc(u,v,13.f,AurexaProfileDraw::mix(p.rim,p.gold,.5f),p.rim);
        pen.disc(u,v,11.6f,air.zenith,AurexaProfileDraw::mix(air.zenith,air.haze,.7f));
        pen.ring(u,v,9.f,3.6f,p.gold%.8f,.4f);
        pen.ring(u,v,3.6f,9.f,p.gold%.5f,.3f);
        pen.stone(u,v,3.6f,p.spark,p.rim,p.shade%.5f);
    }
    const F32 a=F_TWO_PI*(p.hour/24.f-.25f);
    Art::luminary(u-7.f*std::cos(a),v+7.f*std::sin(a),3.f,1.f,.6f,.8f,t*.1f);
}

// How far a control has opened to the pointer, followed from frame to frame.
struct Feel { F32 over,on,down; Art::Beat beat; };
Feel feel(const LLButton* button,bool over,bool on)
{
    using AeloFluid::Part;
    const bool held=gFocusMgr.getMouseCapture()==button;
    return {Art::part(Art::glide(button,Part::Low,over?1.f:0.f,AeloFluid::quick)),
        Art::glide(button,Part::On,on?1.f:0.f,AeloFluid::springy),
        Art::part(Art::glide(button,Part::Press,held?1.f:0.f,AeloFluid::quick)),
        AurexaGlass::hudButtonFeedback()?Art::beat(button,over,false,on):Art::Beat{}};
}

// How strongly a click rings follows the same setting as every other HUD.
F32 force()
{
    static LLCachedControl<U32> intensity(gSavedSettings,"RPOrbitClickIntensity",1U);
    constexpr std::array<F32,3> strengths{.55f,.85f,1.15f};
    return strengths[llmin(intensity(),2U)];
}
MeridianScene::Touch touch(const LLButton* button,const Feel& f,F32 over,F32 alpha)
{
    return {over,llmax(0.f,f.on),f.down,button->hasFocus(),alpha,f.beat.entered,f.beat.struck,force()};
}

LLColor4 key(const LLRect& box,const LLRect& icon,bool active,const LLButton* button,F32 hover,F32 alpha)
{
    const bool caption=icon.getCenterY()>box.getCenterY()+2;
    const F32 r=llmin(icon.getWidth()*.5f+(caption?5.f:7.f),.46f*llmin(box.getWidth(),box.getHeight()));
    const auto f=feel(button,hover>.5f,active);
    return MeridianScene::medal(F32(icon.getCenterX()),F32(icon.getCenterY()),r,MeridianScene::Cut::Round,touch(button,f,Art::part(hover),alpha),phase());
}
}

void Orbit::createMeridian()
{
    mMeridianHome=control("Meridian overview",[]{ LLFloaterReg::showInstance("aurexa_home"); });
    mMeridianHome->setToolTip(std::string("Open the Meridian observatory"));
    mMeridianHome->setVisible(false);
    mMeridianDial=control("Meridian time",[]{ MeridianHUD::choose(MeridianHUD::choices[0]); });
    mMeridianDial->setToolTip(std::string("Turn the rim or use the arrow keys · Center for live time · Right-click for presets"));
    mMeridianDial->setVisible(false);
    static_assert(std::size(MeridianHUD::choices)==std::tuple_size_v<decltype(mMeridianKeys)>);
    for (size_t i=0; i<mMeridianKeys.size(); ++i)
    {
        const auto choice=MeridianHUD::choices[i];
        auto* key=control(std::string("Meridian ")+choice.label,[choice]{ MeridianHUD::choose(choice); });
        key->setToolTip(std::string(choice.tip));
        key->setVisible(false);
        mMeridianKeys[i]=key;
    }
}

void Orbit::meridianTimeRows(S32& row)
{
    namespace Clock=AeloMeridianClock;
    mTitle="Meridian · World time";
    for (const auto& c : MeridianHUD::choices)
    {
        if (c.mode==Clock::Tour && !MeridianHUD::motionAllowed()) continue;
        const bool playing=c.mode==Clock::Tour && Clock::mode()==Clock::Tour;
        setRow(row++,playing?"Hold the current sky":c.tip,[this,c]{
            MeridianHUD::choose(c);
            show(Page::None);
        });
    }
    if (haloLayout() && !mHaloMap.isEmpty())
        setRow(row++,gSavedSettings.getBOOL("AeloMeridianPeople")?"Hide nearby stars":"Show nearby stars",[this]{
            gSavedSettings.setBOOL("AeloMeridianPeople",!gSavedSettings.getBOOL("AeloMeridianPeople"));
            show(Page::None);
        });
}

void Orbit::dragMeridian(S32 x,S32 y)
{
    if (!mMeridianDial->getVisible()) return;
    getWindow()->setCursor(UI_CURSOR_HAND);
    const auto& box=mMeridianDial->getRect();
    const F32 dx=F32(x-box.getCenterX()),dy=F32(y-box.getCenterY());
    if (dx*dx+dy*dy<64.f) return;
    const F32 hour=AeloNativePremium::Meridian::wrap(std::atan2(dx,dy)*24.f/F_TWO_PI);
    if (AeloMeridianClock::mode()!=AeloMeridianClock::Fixed ||
        std::abs(hour-AeloNativePremium::Meridian::palette().hour)>.0001f)
        AeloMeridianClock::setHour(hour,false);
}

// Halo's sky hangs from three independent bearings. The centre carries the
// place, the heading and the hours. A quarter circle is set in each corner.
namespace MeridianSky
{
constexpr std::array<S32,4> navigation{5,4,3,6};
}

void Orbit::layoutMeridianSky(S32 percent)
{
    using namespace MeridianSky;
    const S32 w=getRect().getWidth(), top=getRect().getHeight(), cx=w/2;
    const auto curve=MeridianScene::arch(w,top,percent);
    const auto west=MeridianScene::quarter(w,railPx(61));
    const auto east=MeridianScene::quarter(w,(percent*61+50)/100);
    const auto at=[top](S32 x,S32 down,S32 size){return centered(x,top-down,size,size);};
    const bool rail=gSavedSettings.getBOOL("RPOrbitShowRail");
    for (auto* key:mRail) place(key,LLRect(),false);
    place(mMiniRail,LLRect(),false);
    mHaloRail=LLRect();
    std::array<LLButton*,4> sounds{mVoiceKey,mAudioMute,mAudioMixer,mSettingsKey};
    for (S32 i=0;i<4;++i)
    {
        const S32 id=navigation[i];
        const S32 base=llclamp(44+mDockSizes[0]-defaultDockSizes[0],24,64);
        const S32 size=llclamp(railPx(savedButtonSize(mIndividualSizes,railSizeKeys[id],base,64)),28,west.pitch-6);
        const auto face=at(west.x(i),ll_round(west.down(i/3.f)),size);
        mRailFaces[id]=face;
        place(mRail[id],face,rail);
        if (rail)
        {
            if (!i) mHaloRail=face;
            else mHaloRail.unionWith(face);
        }
        const S32 diameter=llclamp((percent*42+50)/100,30,east.pitch-6);
        place(sounds[i],at(w-east.x(i),ll_round(east.down(i/3.f)),diameter),true);
    }
    const S32 portrait=llclamp((percent*58+50)/100,46,64);
    place(mPortrait,at(51,48,portrait),true);
    place(mMeridianHome,LLRect(89,top-11,197,top-40),true);
    place(mGauges[0],LLRect(89,top-40,185,top-65),true);
    place(mGauges[3],at(w-51,48,portrait),true);
    place(mGauges[1],LLRect(w-197,top-11,w-89,top-40),true);
    place(mGauges[2],LLRect(w-178,top-40,w-89,top-65),true);
    const S32 eastLow=top-ll_round(east.down(0.f))-east.pitch/2-5;
    place(mRPLabel,centered(w-180,eastLow-21,112,30),mRoleplaySeen);
    place(mRPPause,centered(w-66,eastLow-21,104,30),mRoleplaySeen);
    mHaloYou=LLRect(8,top-5,llmax(204,mHaloRail.mRight+7),rail?mHaloRail.mBottom-9:top-88);
    mHaloAlerts=LLRect(llmin(w-246,sounds.back()->getRect().mLeft-8),top-5,w-8,eastLow-(mRoleplaySeen?40:0));
    mManaged.chiclets={w-189,mHaloAlerts.mBottom-38,w-16,mHaloAlerts.mBottom-8};

    const S32 span=curve.span;
    const S32 half=llclamp((span*74)/100-66,62,142);
    const S32 y=top-27;
    mCompass=LLRect(cx-half,y+21,cx+half,y-21);
    place(mDome,mCompass,true);
    place(mPlaceBack,centered(cx-half-16,y,30,30),true);
    place(mPlaceForward,centered(cx+half+16,y,30,30),true);
    place(mBarSearch,centered(cx-half-48,y,30,30),true);
    place(mFavoriteHere,centered(cx+half+48,y,30,30),true);
    place(mPlaceSearch,LLRect(),false);
    for (auto* pin:mPinButtons) place(pin,LLRect(),false);
    for (S32 i=0;i<S32(mMeridianKeys.size());++i)
    {
        const S32 x=cx+ll_round(curve.station(i)*span);
        const S32 size=llclamp((percent*32+50)/100,28,llmin(38,span/4));
        place(mMeridianKeys[i],centered(x,curve.stationY(i),size,size),true);
    }
    mHaloWhere=LLRect(cx-span-9,top,cx+span+9,top-curve.depth-32);
    mKeyStrip=mHaloWhere;
    place(mParcelSale,centered(cx,mHaloWhere.mBottom-14,124,24),mParcelSalePrice>=0);
    place(mRlvRelease,centered(cx,mHaloWhere.mBottom-(mParcelSalePrice>=0?42:14),148,24),mRlvActive);
    if (mParcelSalePrice>=0) mKeyStrip.mBottom-=28;
    if (mRlvActive) mKeyStrip.mBottom-=28;
    mBarRect=LLRect(8,top-2,w-8,mHaloAlerts.mBottom);
}

void Orbit::calmMeridian()
{
    const S32 width=getRect().getWidth(),top=getRect().getHeight(),half=llmin(176,width/2-12);
    if (half<40) return;
    MeridianScene::sliver(width/2,top,half,MeridianHUD::phase());
    PlaceSigns::meridianCalm(mLiving.place,width/2,top,half,AeloNativePremium::Meridian::motionEnabled());
    print(mRegionCaption.wide,width/2,top-16,MeridianScene::M::palette().ink,half*5/4,1.f,LLFontGL::HCENTER,MeridianScene::M::titleFace(22));
}

// 0 to 1 over the first second the HUD is on screen, and again after Calm.
F32 Orbit::meridianShown()
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if (now-mSkyDrawnAt>1.) mSkyOpenedAt=now;
    mSkyDrawnAt=now;
    if (!AeloNativePremium::Meridian::motionEnabled()) return 1.f;
    const F32 shown=llclamp(F32(now-mSkyOpenedAt)/1.25f,0.f,1.f);
    if (shown<1.f) dirtyRect();
    return shown;
}

void Orbit::drawMeridianHeader()
{
    namespace Scene=MeridianScene;
    namespace M=AeloNativePremium::Meridian;
    namespace Clock=AeloMeridianClock;
    using AeloFluid::Part;
    const auto& p=M::palette();
    const S32 w=getRect().getWidth(),top=getRect().getHeight(),cx=w/2;
    const F32 t=MeridianHUD::phase(),shown=meridianShown();
    const S32 percent=mIllustratedHeader.scalePercent;
    const auto over=[&](const LLButton* b) {
        return b->hasFocus() || gFocusMgr.getMouseCapture()==b ||
            (!mPointerCovered && b->getRect().pointInRect(mMouse.mX,mMouse.mY));
    };
    const auto touch=[&](const LLButton* b,bool hot,bool on,F32 alpha=1.f) {
        const auto f=MeridianHUD::feel(b,hot && b->getEnabled(),on);
        return MeridianHUD::touch(b,f,f.over,alpha*(b->getEnabled()?1.f:.45f));
    };
    const auto middle=[](const LLButton* b) {
        return Scene::Point{F32(b->getRect().getCenterX()),F32(b->getRect().getCenterY())}; };
    const auto* serif=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
    const std::array<LLButton*,4> sounds{mVoiceKey,mAudioMute,mAudioMixer,mSettingsKey};
    const auto* current=currentIsolineTool();
    const bool quiet=gSavedSettings.getBOOL("MuteAudio"),talking=voiceOn();
    for (const bool east : {false,true})
    {
        const auto* round=east?mGauges[3]:mPortrait;
        Scene::leaf(F32(w),F32(top),east,F32(round->getRect().getWidth()),M::part(M::glide(round,Part::Show,over(round)?1.f:0.f,AeloFluid::quick)),shown,t);
        if (!east && mHaloRail.isEmpty()) continue;
        const auto q=Scene::quarter(w,east?(percent*61+50)/100:railPx(61));
        Scene::fan(q,F32(w),F32(top),east,shown,t);
        // A light on the rail goes to the key you point at.
        bool any=false;
        auto& heard=Scene::waves()[east?Scene::East:Scene::West];
        Scene::Wave wave;
        for (S32 i=0;i<4;++i)
        {
            const S32 tool=MeridianSky::navigation[size_t(i)];
            const auto* button=east?sounds[size_t(i)]:mRail[tool];
            if (!button->getVisible()) continue;
            const auto box=button->getRect();
            const bool hot=over(button);
            const bool on=east ? (i==0?talking:i==1&&quiet) :
                current==button || button->getToggleState() || (mPage==Page::Rail && mRailPage==tool) || (tool==3 && mPage==Page::Search);
            if (hot) { any=true; mLantern[east]=q.angle(i); }
            // They are hung on the rail one after another as it is laid.
            const F32 up=M::land((shown-.10f-.09f*i)/.5f);
            const F32 x=F32(box.getCenterX()),rest=F32(box.getCenterY()),y=rest-8.f*(1.f-up)+4.f*heard.at(x,rest);
            const auto k=touch(button,hot,on,up);
            wave.hear(x,rest,k.struck,k.force);
            const auto tone=Scene::medal(x,y,box.getWidth()*.5f-1.f,Scene::Cut::Round,k,t);
            const S32 face=llclamp(box.getWidth()*46/100,14,26),size=face+Scene::pop(k,face);
            const auto icon=!east?AeloHaloIcons::forTool(railSizeKeys[tool]+4):i==0?AeloIcons::Icon::Voice:
                i==1?(quiet?AeloIcons::Icon::Muted:AeloIcons::Icon::Speaker):i==2?AeloIcons::Icon::Music:AeloIcons::Icon::Settings;
            const bool silent=east && i==0 && !LLVoiceClient::getInstance()->voiceEnabled();
            AeloRPDraw::icon(icon,centered(box.getCenterX(),ll_round(y),size,size),tone%(silent?.5f:1.f),1.8f);
            if (!east && AeloOriginMotion::hasMinimizedWindow(button))
            {
                const M::Pen pen;
                pen.stone(x,F32(box.mBottom),4.5f,p.accent,p.rim,p.face);
            }
        }
        heard=wave;
        const F32 glow=M::part(M::glide(&mLantern[east],Part::Show,any?1.f:0.f,AeloFluid::quick));
        const auto spot=q.at(M::glide(&mLantern[east],Part::High,mLantern[east],AeloFluid::smooth),q.pitch*.52f);
        Scene::lantern(east?w-spot[0]:spot[0],top-spot[1],glow);
    }
    const auto home=mMeridianHome->getRect();
    static const auto brand=utf8str_to_wstring("Meridian");
    const auto welcome=MeridianHUD::feel(mMeridianHome,over(mMeridianHome),false);
    print(brand,home.mLeft+5,home.getCenterY(),AurexaProfileDraw::mix(p.ink,p.accent,welcome.over),home.getWidth()-8,1.10f,LLFontGL::LEFT,serif);
    if (welcome.over>.01f)
    {
        const M::Pen pen;
        const F32 y=home.mBottom+3.f,reach=34.f*welcome.over;
        pen.line(home.mLeft+5.f,y,home.mLeft+5.f+reach,y,p.accent%welcome.over,p.accent%0.f,.45f);
        pen.stone(home.mLeft+7.f+reach,y,3.4f,p.accent%welcome.over,p.rim%welcome.over,p.face%0.f);
    }
    {
        // The portrait or its initial is drawn over this later.
        const auto q=middle(mPortrait);
        M::orb(q[0],q[1],mPortrait->getRect().getWidth()*.5f,p.raised,p.shade);
    }
    const auto bell=middle(mGauges[3]);
    Scene::medal(bell[0],bell[1],mGauges[3]->getRect().getWidth()*.42f,Scene::Cut::Round,touch(mGauges[3],over(mGauges[3]),mPage==Page::Notifications),t);

    const auto arch=Scene::arch(w,top,percent);
    // The name of a place you have just come to is let down from behind it.
    if (mPage==Page::None) PlaceSigns::meridian(mLiving.place,arch,F32(mKeyStrip.mBottom)-8.f,F32(w)-60.f,M::motionEnabled(),t);
    Scene::canopy(arch,shown,t);
    const F32 words=M::soft(shown*2.f-.5f);
    const S32 y=mCompass.getCenterY(),read=mCompass.getWidth()-4;
    const bool roleplay=mRPLabel->getVisible();
    const auto place=MeridianHUD::feel(mDome,over(mDome),false);
    print(roleplay?mRPPlace.wide:mRegionCaption.wide,cx,y+9,AurexaProfileDraw::mix(p.ink,p.accent,place.over)%words,read,1.2f,LLFontGL::HCENTER,serif);
    print(roleplay?mRPRoom.wide:mHaloParcelCaption.wide,cx,y-10,AurexaProfileDraw::mix(p.ink,p.muted,.5f)%words,read,1.f);
    for (auto* key : {mFavoriteHere,mBarSearch})
    {
        const auto q=middle(key);
        const auto ink=Scene::medal(q[0],q[1],key->getRect().getWidth()*.48f,Scene::Cut::Round,touch(key,over(key),key==mBarSearch && mPage==Page::Search,words),t);
        if (key==mBarSearch)
            AeloRPDraw::icon(AeloIcons::Icon::Search,centered(ll_round(q[0]),ll_round(q[1]),16,16),ink,1.8f);
    }
    // The heading stays live, whichever hour the sky shows.
    const S32 heading=(ll_round(std::fmod(mHeading,360.f))+360)%360;
    static const std::array<LLWString,8> compass{utf8str_to_wstring("N"),utf8str_to_wstring("NE"),
        utf8str_to_wstring("E"),utf8str_to_wstring("SE"),utf8str_to_wstring("S"),utf8str_to_wstring("SW"),
        utf8str_to_wstring("W"),utf8str_to_wstring("NW")};
    const S32 rule=top-58;
    Scene::bearings(arch,rule,mHeading);
    // Cache the 360 labels lazily, so a stationary camera costs no formatting.
    static std::array<LLWString,360> bearings;
    auto& bearing=bearings[heading];
    if (bearing.empty())
        bearing=compass[size_t((heading+22)/45)%8]+utf8str_to_wstring(llformat("  %03d°",heading));
    print(bearing,cx,rule+1,p.accent%words,74,.94f,LLFontGL::HCENTER,LLFontGL::getFontSansSerifBold());

    const S32 mode=Clock::mode();
    auto* cycle=mMeridianKeys.back();
    const bool allowed=MeridianHUD::motionAllowed();
    if (cycle->getEnabled()!=allowed) cycle->setEnabled(allowed);
    const char* tip=!allowed?"Enable theme motion to preview a day":
        mode==Clock::Tour?"Hold the current sky":"Preview a full day";
    if (cycle->getToolTip()!=tip) cycle->setToolTip(std::string(tip));
    auto& heard=Scene::waves()[Scene::Canopy];
    Scene::Wave wave;
    for (size_t i=0;i<mMeridianKeys.size();++i)
    {
        const auto* key=mMeridianKeys[i];
        const LLRect box=key->getRect();
        const auto& c=MeridianHUD::choices[i];
        const bool selected=mode==c.mode && (mode!=Clock::Fixed || std::abs(p.hour-c.hour)<.025f);
        // They come up one after another as the rail is laid.
        const F32 up=M::land((shown-.12f-.05f*i)/.5f),x=F32(box.getCenterX()),rest=F32(box.getCenterY()),cy=rest+9.f*(1.f-up)-3.f*heard.at(x,rest);
        const auto k=touch(key,over(key),selected && key->getEnabled(),up);
        wave.hear(x,rest,k.struck,k.force);
        const auto ink=Scene::medal(x,cy,box.getWidth()*.5f,Scene::Cut::Round,k,t);
        const S32 size=17+Scene::pop(k,17);
        if (c.icon==AeloIcons::Icon::None) Scene::halfSun(x,cy,c.hour<12.f,ink);
        else AeloRPDraw::icon(selected && mode==Clock::Tour?AeloIcons::Icon::Pause:c.icon,centered(box.getCenterX(),ll_round(cy),size,size),ink,1.6f);
    }
    heard=wave;
}

// Nearby people form a north-up constellation. Distances use a logarithmic
// scale to keep a small group readable without losing a distant friend.
const Orbit::SkyMark* Orbit::meridianPersonAt(S32 x,S32 y) const
{
    if (!mMeridian || mPage!=Page::None || mEditingTools || (mHaloCalm && !mHaloPeek) ||
        !mHaloMap.pointInRect(x,y) || !gSavedSettings.getBOOL("AeloMeridianPeople") ||
        !MeridianHUD::starsAllowed()) return nullptr;
    const SkyMark* hit=nullptr;
    S32 best=10*10;
    for (const auto& star : mSkyMarks)
    {
        const S32 dx=x-ll_round(star.atX),dy=y-ll_round(star.atY),d=dx*dx+dy*dy;
        if (d<best) { best=d; hit=&star; }
    }
    if (!hit || LLMuteList::getInstance()->isMuted(hit->id)) return nullptr;
    if (hit->distance>96.f)
    {
        const auto* buddy=LLAvatarTracker::instance().getBuddyInfo(hit->id);
        if (!buddy || !buddy->isRightGrantedFrom(LLRelationship::GRANT_MAP_LOCATION)) return nullptr;
    }
    return hit;
}

bool Orbit::openMeridianPerson(S32 x,S32 y)
{
    const auto* star=meridianPersonAt(x,y);
    if (!star) return false;
    LLPanelPeopleMenus::gNearbyPeopleContextMenu.show(this,uuid_vec_t{star->id},x,y+18);
    return true;
}

void Orbit::drawMeridianMap()
{
    namespace Art=AeloNativePremium::Meridian;
    const auto& p=Art::palette();
    const S32 cx=mHaloMap.getCenterX(),cy=mHaloMap.getCenterY(),r=mHaloMap.getWidth()/2;
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const F32 t=MeridianHUD::phase();
    static LLCachedControl<bool> people(gSavedSettings,"AeloMeridianPeople",true);
    if (!people() || !MeridianHUD::starsAllowed())
    {
        mSkyMarks.clear();
        mSkySurveyAt=0.;
    }
    else if (now>=mSkySurveyAt)
    {
        mSkySurveyAt=now+.2;
        const auto before=std::exchange(mSkyMarks,{});
        uuid_vec_t ids;
        std::vector<LLVector3d> positions;
        const LLVector3d here=gAgent.getPositionGlobal();
        LLWorld::getInstance()->getAvatars(&ids,&positions,here,512.f);
        auto& friends=LLAvatarTracker::instance();
        for (size_t i=0;i<ids.size() && i<positions.size();++i)
        {
            if (ids[i]==gAgentID || LLMuteList::getInstance()->isMuted(ids[i])) continue;
            const auto offset=positions[i]-here;
            const F32 distance=F32(offset.length());
            if (!std::isfinite(distance)) continue;
            const auto* buddy=friends.getBuddyInfo(ids[i]);
            // Same nearby limit and explicit location grant as ISOLINE.
            if (distance>96.f && !(buddy && buddy->isRightGrantedFrom(LLRelationship::GRANT_MAP_LOCATION))) continue;
            const F32 dx=F32(offset.mdV[VX]),dy=F32(offset.mdV[VY]);
            const F32 radius=11.f+(r-29.f)*std::log1p(distance)/std::log(513.f);
            const F32 scale=radius/llmax(.01f,std::hypot(dx,dy));
            SkyMark mark{ids[i],cx+ll_round(dx*scale),cy+ll_round(dy*scale),distance,buddy!=nullptr};
            mark.atX=F32(mark.x);
            mark.atY=F32(mark.y);
            // Someone already on the chart walks from where they were drawn.
            for (const auto& old : before)
                if (old.id==mark.id) { mark.atX=old.atX; mark.atY=old.atY; mark.seen=old.seen; }
            mSkyMarks.push_back(mark);
        }
        std::sort(mSkyMarks.begin(),mSkyMarks.end(),[](const SkyMark& a,const SkyMark& b) {
            return a.friendHere!=b.friendHere?a.friendHere:a.distance<b.distance;
        });
        // Dense gatherings otherwise make a single bright patch. Keep the
        // nearest star at its true bearing, with priority for friends.
        size_t kept=0;
        for (const auto& star : mSkyMarks)
        {
            const auto close=[&](const SkyMark& placed) {
                const S32 dx=star.x-placed.x,dy=star.y-placed.y;
                return dx*dx+dy*dy<100;
            };
            if (std::any_of(mSkyMarks.begin(),mSkyMarks.begin()+kept,close)) continue;
            mSkyMarks[kept++]=star;
            if (kept==18) break;
        }
        mSkyMarks.resize(kept);
    }
    const auto* hit=mPointerCovered || gFocusMgr.getMouseCapture()?nullptr:meridianPersonAt(mMouse.mX,mMouse.mY);
    namespace Scene=MeridianScene;
    Scene::chart(F32(cx),F32(cy),F32(r),mHeading,t);
    static const LLWString north=utf8str_to_wstring("N");
    print(north,cx,cy+r-22,p.ink,20,.98f,LLFontGL::HCENTER,LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD)));
    const F32 step=MeridianHUD::motionAllowed()?1.f-std::exp(-7.f*llclamp(LLFrameTimer::getFrameDeltaTimeF32(),0.f,.1f)):1.f;
    for (auto& star : mSkyMarks)
    {
        star.atX+=(star.x-star.atX)*step;
        star.atY+=(star.y-star.atY)*step;
        star.seen+=(1.f-star.seen)*step;
    }
    {
        // Faint lines join people who stand close together.
        const Art::Pen pen;
        for (size_t i=0;i<mSkyMarks.size();++i)
        {
            const auto& star=mSkyMarks[i];
            F32 nearest=26.f;
            const SkyMark* link=nullptr;
            for (size_t j=0;j<i;++j)
                if (const F32 d=std::hypot(star.atX-mSkyMarks[j].atX,star.atY-mSkyMarks[j].atY); d<nearest) { link=&mSkyMarks[j]; nearest=d; }
            if (link) pen.line(star.atX,star.atY,link->atX,link->atY,(p.light?p.accent:p.gold)%(.42f*llmin(star.seen,link->seen)),.3f);
        }
    }
    for (const auto& star : mSkyMarks)
        Scene::person(star.atX,star.atY,star.friendHere,&star==hit?1.f:0.f,std::sin(2.2f*t+.9f*star.id.mData[0]),star.seen);
    Scene::you(F32(cx),F32(cy),t);
    if (hit)
    {
        LLAvatarName avatar;
        const std::string label=(LLAvatarNameCache::get(hit->id,&avatar)?avatar.getDisplayName():std::string("Someone"))+
            " · "+std::to_string(ll_round(hit->distance))+" m";
        const S32 w=llmin(238,AeloRPDraw::textWidth(label,true)+26);
        const LLRect tip=centered(mHaloMap.mRight-w/2,mHaloMap.mTop+19,w,28);
        Art::plate(tip,14.f);
        print(utf8str_to_wstring(label),tip.getCenterX(),tip.getCenterY(),p.ink,w-18,1.f,
            LLFontGL::HCENTER,LLFontGL::getFontSansSerifBold());
    }
}
