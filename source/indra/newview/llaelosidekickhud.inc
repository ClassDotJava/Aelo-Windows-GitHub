/** Sidekick's companion, orbit and corner controls. SPDX-License-Identifier: LGPL-2.1-only */

namespace SidekickHUD
{
struct Section
{
    const char* id;
    const char* label;
    const char* shortcut;
    AeloIcons::Icon icon;
};
constexpr std::array<Section,ToolsKey> sections{{
    {"places",   "Places",    "World map",         AeloIcons::Icon::Pin},
    {"bag",      "Looks",     "Full inventory",    AeloIcons::Icon::Package},
    {"people",   "People",    "Friends and groups",AeloIcons::Icon::People},
    {"chat",     "Chat",      "Nearby chat",       AeloIcons::Icon::Chat},
    {"camera",   "Camera",    "Snapshot Studio",   AeloIcons::Icon::Photo},
    {"settings", "Settings",  "Viewer settings",   AeloIcons::Icon::Settings}
}};
constexpr F32 keyAngle(F32 index) { return (73.f - 30.f * index) * (F_PI / 180.f); }
constexpr F64 holdTime = .38;

// A high parked companion can share the usual notification corner. Shift the
// card inwards only when it would obscure the bot or a usable shortcut.
S32 noticeEdge(const LLRect& orbit,S32 right,S32 top,S32 width,S32 height)
{
    if (orbit.mTop<=top-height || orbit.mBottom>=top || orbit.mRight<=right-width ||
        orbit.mLeft>=right || orbit.mLeft<width+32) return right;
    return orbit.mLeft-16;
}

// The orbit and the three feathers use the same subpixel brushes as the bot.
// A stationary rig keeps their coordinate system independent of its flight.
AeloSidekickArt::Flight::Rig fixed(S32 x,S32 y)
{
    AeloSidekickArt::Flight::Rig rig(centered(x,y,320,320),0.f);
    rig.centre = LLVector2(F32(x),F32(y));
    return rig;
}

void wing(S32 x,S32 y,F32 t)
{
    const auto rig = fixed(x,y);
    const AeloSidekickArt::Flight::Paint pen(rig);
    const auto gold = AeloAppearance::rgb(0xffb533);
    const auto amber = AeloAppearance::rgb(0xff7412);
    const F32 flick = 1.f-std::cos(t*2.5f);
    pen.band({-23.f-flick,11.f},{2.f,11.f},{-17.f-flick,5.f},{7.f,5.f},gold,amber);
    pen.band({-14.f,3.f},{2.f,3.f},{-9.f,-2.f},{6.f,-2.f},gold,amber);
    pen.band({-5.f,-4.f},{4.f,-4.f},{1.f,-11.f},{5.f,-11.f},gold,amber);
    pen.band({13.f,11.f},{22.f,11.f},{0.f,-11.f},{5.f,-11.f},gold,amber);
}

// The hold ring lives outside the painted shell. All of the guide lighting
// is in HUD coordinates, independent of the bot's rotation and the key art.
void guide(const LLRect& frame,F32 progress,const LLVector2& lens,const LLRect& target,bool still)
{
    const auto rig=fixed(0,0);
    const AeloSidekickArt::Flight::Paint pen(rig);
    const auto glow=AeloSidekickArt::glow();
    const F32 r=frame.getWidth()*.369f;
    const auto at=[&](F32 turn)
    {
        const F32 a=turn*2.f*F_PI;
        return LLVector2(frame.getCenterX()+r*std::sin(a),frame.getCenterY()+r*std::cos(a));
    };
    LLVector2 last=at(0.f);
    for (S32 i=1;i<=56;++i)
    {
        const F32 turn=i/56.f;
        const auto end=at(turn);
        pen.line(last,end,4.f,AeloAppearance::rgb(0x071e32)%.65f);
        if (turn<=progress) pen.line(last,end,2.2f,glow);
        last=end;
    }
    if (!still) pen.dome(at(progress),3.2f,3.2f,LLColor4::white,glow);
    if (target.isEmpty()) return;
    const LLVector2 end(F32(target.getCenterX()),F32(target.getCenterY()));
    pen.line(lens,end,6.f,glow%.2f);
    pen.line(lens,end,1.7f,glow);
}

// Light strikes the closest edge of the actual window. Never throw a beam
// across the content or hold a pointer to a floater that could be closed.
void project(const LLVector2& lens,const LLRect& dest,F32 age)
{
    if (dest.isEmpty() || age<0.f || age>=.86f) return;
    const F32 x=llclamp(lens[VX],F32(dest.mLeft),F32(dest.mRight));
    const F32 y=llclamp(lens[VY],F32(dest.mBottom),F32(dest.mTop));
    const LLVector2 ray=LLVector2(x,y)-lens;
    const F32 length=ray.length();
    if (length<36.f) return;
    const auto rig=fixed(0,0);
    const AeloSidekickArt::Flight::Paint pen(rig);
    const auto glow=AeloSidekickArt::glow();
    const F32 rise=llclamp(age*4.8f,0.f,1.f);
    const F32 power=rise*llclamp((.86f-age)*2.f,0.f,1.f);
    const LLVector2 end=lens+ray*(rise*(2.f-rise));
    const LLVector2 side=LLVector2(-ray[VY],ray[VX])*(llmin(length*.14f,34.f)*power/length);
    for (F32 sign : {-1.f,1.f})
    {
        const auto edge=end+side*sign;
        pen.vertex(lens,glow%(.50f*power));
        pen.vertex(end,glow%(.28f*power));
        pen.vertex(edge,glow%0.f);
        pen.line(lens,edge,1.2f,glow%(.57f*power));
    }
    pen.line(end-side,end+side,2.f,glow%power);
    pen.aura(end,16.f,16.f,glow%power);
    pen.dome(end,3.f,3.f,LLColor4::white%power,glow%power);
}

// One tool as it looks this frame. The button underneath never moves.
struct Drone
{
    LLVector2 at, drift;              // drift is how far it trails its own place
    F32 width=0.f, roll=0.f, warmth=0.f, shown=0.f;
    bool pressed=false, active=false;
    F32 facing() const { return std::cos(F_PI*roll); }   // 1 porcelain, -1 amber
};
using Swarm = std::array<Drone,KeyCount>;

void path(S32 cx,S32 cy,F32 rx,F32 ry,F32 t,bool simple,bool projected,F32 drawn,const Swarm& swarm)
{
    const auto rig = fixed(cx,cy);
    const AeloSidekickArt::Flight::Paint pen(rig);
    const auto glow = AeloSidekickArt::glow();
    const S32 last = projected ? SettingsKey : ToolsKey;
    const S32 steps = last*(simple?6:11);
    for (S32 step=1;step<steps;++step)
    {
        const F32 s = F32(last)*step/steps;
        // It runs out from the middle to both ends as the tools unfold.
        const F32 lit = llclamp(3.5f*drawn-std::abs(s-3.f)*.8f,0.f,1.f);
        if (lit<=0.f) continue;
        const F32 angle = keyAngle(s);
        // The line of light bends with the tools that hang on it.
        const S32 from = llmin(S32(s),S32(KeyCount)-2);
        const auto drift = swarm[from].drift+(swarm[from+1].drift-swarm[from].drift)*(s-from);
        const LLVector2 at = LLVector2(rx*std::cos(angle),ry*std::sin(angle))+drift;
        const F32 shine = std::pow(llmax(0.f,std::cos(1.2f*s-t*2.5f)),6.f);
        if (!simple) pen.aura(at,4.f+2.f*shine,4.f+2.f*shine,glow%(lit*(.3f+.6f*shine)));
        const auto colour = AurexaProfileDraw::mix(LLColor4::white,glow,.25f+.6f*shine);
        pen.dome(at,1.f+.8f*shine,1.f+.8f*shine,colour%lit,colour%(.88f*lit));
    }
}

void backpack(S32 x,S32 y,S32 d,const LLColor4& ink,const LLColor4& fill)
{
    using AurexaProfileDraw::rounded;
    const S32 seam = llmax(1,d/12);
    const S32 w = ll_round(d*.78f);
    const S32 handle = y+d/3;
    rounded(centered(x,handle,w/2,d/3),.13f*d,ink,ink);
    rounded(centered(x,handle,w/2-seam*2,d/3-seam*2),.08f*d,fill,fill);
    rounded(centered(x,y-seam,w,w),.16f*d,ink,ink);
    rounded(centered(x,y-seam,w-seam*2,w-seam*2),.11f*d,fill,fill);
    gl_rect_2d(x-w/2,y-seam,x+w/2,y-2*seam,ink);
    for (S32 side : {-1,1})
    {
        const S32 clasp = x+side*w/4;
        gl_rect_2d(clasp-seam/2,y,clasp+(seam+1)/2,y-3*seam,ink);
    }
}

// The tools are the companion's own little drones: porcelain in front, amber
// behind. One turns over when its page is open. Each hangs on a small flame.
void backpack(S32 x,S32 y,S32 d,const LLColor4& ink,const LLColor4& fill);
void key(const LLRect& box, AeloIcons::Icon icon, F32 focus, bool pressed, bool selected, F32 t);
void drones(const Swarm& swarm, const std::array<AeloIcons::Icon,KeyCount>& icons, F32 t)
{
    using AeloAppearance::rgb;
    using namespace AeloSidekickArt::Flight;
    const auto lit = AeloSidekickArt::glow();
    {
        const auto rig = fixed(0,0);
        const Paint pen(rig);
        for (S32 i=0;i<KeyCount;++i)
        {
            const auto& d = swarm[i];
            if (d.shown<=.02f) continue;
            const F32 k = d.width/58.f, flicker = .86f+.14f*std::sin(t*23.f+i*2.1f);
            const LLVector2 foot = d.at-LLVector2(0.f,d.width*.47f);
            // Faster when it trails behind, so it looks like it is catching up.
            const F32 push = (6.f+.16f*llmin(60.f,d.drift.length())+4.f*d.warmth)*k*flicker;
            const LLVector2 blow = d.drift*-.10f;
            pen.aura(foot,13.f*k,8.f*k,rgb(0xff8a2a)%(.46f*d.shown));
            for (F32 wide : {6.f,3.f})
            {
                const auto tone = rgb(wide>4.f?0xff7a1a:0xffe7a8)%(.85f*d.shown);
                const LLVector2 end = foot-LLVector2(0.f,push*(wide>4.f?1.5f:.9f))+blow;
                pen.vertex(foot-LLVector2(wide*k,-2.f),tone); pen.vertex(foot+LLVector2(wide*k,2.f),tone); pen.vertex(end,tone%0.f);
            }
            if (d.warmth>.02f) pen.aura(d.at,d.width*.80f,d.width*.80f,lit%(.50f*d.warmth*d.shown));
            if (d.active && t>0.f)
            {
                // The open tool sends out a slow ring.
                const F32 pulse = std::fmod(t*.7f,1.f);
                const F32 r = d.width*(.50f+.22f*pulse);
                LLVector2 last = d.at+LLVector2(r,0.f);
                for (S32 step=1;step<=36;++step)
                {
                    const F32 a = step*F_PI/18.f;
                    const LLVector2 next = d.at+LLVector2(r*std::cos(a),r*std::sin(a));
                    pen.line(last,next,1.6f,rgb(0xffa64d)%(.75f*(1.f-pulse)));
                    last = next;
                }
            }
        }
    }
    bool painted = false;
    {
        const Parts parts;
        painted = parts.ready;
        if (painted) for (S32 i=0;i<KeyCount;++i)
        {
            const auto& d = swarm[i];
            if (d.shown<=.02f) continue;
            const F32 wide = d.width*(d.pressed?.95f:1.f);
            parts.disc(d.at-LLVector2(0.f,wide*.09f),wide*1.30f,Kit::shadow,LLColor4::white%d.shown);
            // It banks as it trails behind the companion.
            const S32 pose = S32(std::lround(d.roll*16.f-d.drift[VX]*.06f+32.f));
            parts.disc(d.at,wide,Kit::drone(pose),LLColor4::white%d.shown);
        }
    }
    for (S32 i=0;i<KeyCount;++i)
    {
        const auto& d = swarm[i];
        if (d.shown<=.02f) continue;
        const S32 x = ll_round(d.at[VX]), y = ll_round(d.at[VY]);
        if (!painted) { key(centered(x,y,ll_round(d.width),ll_round(d.width)),icons[i],d.warmth,d.pressed,d.active,t); continue; }
        const F32 face = d.facing(), clear = llclamp((std::abs(face)-.45f)*2.6f,0.f,1.f)*d.shown;
        if (clear<=.02f) continue;
        const S32 glyph = ll_round(d.width*(d.pressed?.46f:.50f));
        const auto ink = face<0.f ? LLColor4::white : AurexaProfileDraw::mix(rgb(0x102433),rgb(0x0b5f66),d.warmth);
        if (icons[i]==AeloIcons::Icon::Package && glyph>=17 && clear>.9f)
        {
            backpack(x,y,glyph+2,ink,face<0.f ? rgb(0xff8f2c) : rgb(0xfaf6f2));
            continue;
        }
        if (face<0.f) AeloRPDraw::icon(icons[i],centered(x,y-1,glyph,glyph),rgb(0x8a3200)%(.55f*clear),2.2f);
        AeloRPDraw::icon(icons[i],centered(x,y,glyph,glyph),ink%clear,2.2f);
    }
}

// The rim and face have separate highlights. Only the face sinks on a press.
void key(const LLRect& box, AeloIcons::Icon icon, F32 focus, bool pressed, bool selected, F32 t)
{
    using namespace AurexaProfileDraw;
    using AeloAppearance::rgb;
    const S32 x = box.getCenterX(), y = box.getCenterY();
    const S32 size = box.getWidth();
    const LLColor4 deep = rgb(0x102433);
    const LLColor4 lit = AeloSidekickArt::glow();
    if (focus > .02f)
    {
        ellipse(centered(x,y,size+10,size+10),lit % (.18f*focus));
        ellipse(centered(x,y,size+4,size+4),lit % (.85f*focus));
    }
    if (selected && t>0.f)
    {
        // The open tool sends out a slow ring.
        const F32 pulse = std::fmod(t*.7f,1.f);
        const S32 wide = size+ll_round(4.f+16.f*pulse);
        ellipse(centered(x,y,wide,wide),rgb(0xff9a3d) % (.42f*(1.f-pulse)*(1.f-pulse)));
    }
    ellipse(centered(x,y-4,size+6,size+5),deep % .13f);
    ellipse(centered(x,y-3,size+2,size+2),deep % .28f);
    ellipse(box,rgb(0xffffff),rgb(0x96a5ac));
    ellipse(centered(x,y+1,size-2,size-2),rgb(0xfff9f4),rgb(0xe1c6b2));
    const S32 face = size - (pressed ? 8 : 6);
    const S32 lift = y + (pressed ? -1 : 2);
    ellipse(centered(x,lift-2,face,face), selected ? rgb(0xbf571e) : rgb(0xbfa898));
    ellipse(centered(x,lift,face,face),selected ? rgb(0xffbd69) : rgb(0xffffff),
        selected ? rgb(0xff7421) : mix(rgb(0xefe3da),lit,.22f*focus));
    const S32 glyph = ll_round(face*(pressed ? .53f : .59f));
    const auto ink = selected ? LLColor4::white : deep;
    if (icon==AeloIcons::Icon::Package && glyph>=17)
        backpack(x,lift,glyph,ink,selected ? rgb(0xff903b) : rgb(0xf9f5f2));
    else AeloRPDraw::icon(icon,centered(x,lift,glyph,glyph),ink,2.1f);
}

// The name of a tool while the pointer is on it, on a small glass tag.
void nameTag(const char* words, const LLRect& key, S32 room, F32 shown, const LLWString& detail={})
{
    using AeloAppearance::rgb;
    const LLWString text = utf8str_to_wstring(words);
    const auto* font = LLFontGL::getFontSansSerifSmall();
    const S32 first = ll_round(font->getWidthF32(text.c_str())*1.04f);
    const S32 second = detail.empty() ? 0 : llmin(150,ll_round(font->getWidthF32(detail.c_str())*1.04f)+2);
    const S32 span = first+(second?second+10:0)+24;
    const S32 x = llclamp(key.getCenterX(),span/2+6,llmax(span/2+6,room-span/2-6));
    const S32 y = key.mTop+14-ll_round(5.f*(1.f-shown));
    AurexaProfileDraw::rounded(centered(x,y,span+2,24),12.f,AeloSidekickArt::glow()%(.75f*shown),AeloSidekickArt::glow()%(.32f*shown));
    AurexaProfileDraw::rounded(centered(x,y,span,22),11.f,rgb(0x14344a)%(.95f*shown),rgb(0x0a1f2c)%(.95f*shown));
    if (!second)
    {
        print(text,x,y,LLColor4::white%shown,span-10,1.04f,LLFontGL::HCENTER,font,true);
        return;
    }
    print(text,x-span/2+12,y,LLColor4::white%shown,first+4,1.04f,LLFontGL::LEFT,font,true);
    print(detail,x-span/2+22+first,y,AeloSidekickArt::glow()%shown,second,1.04f,LLFontGL::LEFT,font,true);
}

// What the companion says: a note in the projector's light, typed out as it
// speaks. `age` runs from the first letter and `shown` fades the whole note.
void speech(const LLRect& box,const LLVector2& lens,const LLWString& words,AeloIcons::Icon icon,
            F32 age,F32 shown,bool opens,bool hot)
{
    using AeloAppearance::rgb;
    using AurexaProfileDraw::rounded;
    const auto light = AeloSidekickArt::glow();
    const F32 grown = AeloSidekickArt::Flight::arrive(age*3.6f)*shown;
    const S32 wide = ll_round(box.getWidth()*(.35f+.65f*grown)), tall = ll_round(box.getHeight()*(.25f+.75f*grown));
    const bool right = box.getCenterX()>lens[VX];
    const S32 x = right ? box.mLeft+wide/2 : box.mRight-wide/2, y = box.getCenterY();
    const LLRect note = centered(x,y,wide,tall);
    {
        const auto rig = fixed(0,0);
        const AeloSidekickArt::Flight::Paint pen(rig);
        const F32 side = F32(right?note.mLeft+14:note.mRight-14);
        const LLVector2 low(side,F32(note.mBottom)), other(F32(right?note.mLeft+wide/2:note.mRight-wide/2),F32(note.mBottom));
        pen.vertex(lens,light%(.60f*shown)); pen.vertex(low,light%(.10f*shown)); pen.vertex(other,light%(.03f*shown));
        pen.line(lens,low,1.f,light%(.42f*shown));
        pen.aura({F32(x),F32(y)},wide*.62f,tall*1.25f,light%(.20f*shown));
    }
    rounded(note,tall*.5f,(hot?LLColor4::white:light)%(.92f*shown),light%(.40f*shown));
    LLRect face = note;
    face.stretch(-1);
    rounded(face,face.getHeight()*.5f,rgb(hot?0x1a5268:0x143c50)%(.95f*shown),rgb(0x081c2b)%(.95f*shown));
    if (grown<.6f) return;
    const S32 left = box.mLeft+34;
    AeloRPDraw::icon(icon,centered(box.mLeft+20,y,17,17),light%shown,2.f);
    // Its size comes from the whole sentence, so no letter ever moves.
    const size_t typed = llmin(words.size(),size_t(llmax(0.f,(age-.22f)*38.f)));
    const auto* font = LLFontGL::getFontSansSerifSmall();
    const LLWString part = words.substr(0,typed);
    print(part,left,y,LLColor4::white%shown,box.getWidth()-34-(opens?30:12),1.10f,LLFontGL::LEFT,font,true);
    if (typed<words.size())
    {
        const S32 end = left+ll_round(font->getWidthF32(part.c_str())*1.10f)+3;
        gl_rect_2d(end,y+6,end+2,y-6,light%shown);
    }
    else if (opens) AeloRPDraw::icon(AeloIcons::Icon::Forward,centered(box.mRight-19,y,15,15),(hot?LLColor4::white:light)%shown,2.f);
}

void label(const LLWString& text, S32 x, S32 y, S32 width, bool bold, bool hot)
{
    const auto* font = bold ? LLFontGL::getFontSansSerifBold() : LLFontGL::getFontSansSerifSmall();
    const F32 scale = bold ? 1.42f : 1.14f;
    const auto shade = AeloAppearance::rgb(0x0a1f2c);
    for (S32 dx : {-1,1})
        print(text,x+dx,y-1,shade%.65f,width,scale,LLFontGL::LEFT,font,true);
    print(text,x,y+1,shade%.48f,width,scale,LLFontGL::LEFT,font,true);
    print(text,x,y,hot ? AeloSidekickArt::glow() : LLColor4::white,width,scale,LLFontGL::LEFT,font,true);
}
}

void Orbit::createSidekick()
{
    mBuddy = control("Sidekick", [this]{ toggleSidekick(); });
    mBuddy->setVisible(false);
    mBotSpeech = control("Sidekick says", [this]{
        const S32 page = mBotSayKey;
        mBotSayUntil = 0.;
        mLayoutDirty = true;
        if (page>=0 && page<S32(SidekickHUD::sections.size())) mSatellites[page]->onCommit();
    });
    mBotSpeech->setVisible(false);
    for (S32 i=0;i<S32(SidekickHUD::sections.size());++i)
    {
        const auto& section = SidekickHUD::sections[i];
        auto* button = control(std::string("Sidekick ")+section.label,[this,i] {
            AurexaAudio::playSignature("select",i);
            if (i==SidekickHUD::ChatKey) return sidekickChat(false);
            mBotPage = i;
            if (i==SidekickHUD::CameraKey) mBotCameraUntil = F64(LLFrameTimer::getElapsedSeconds())+2.;
            if (LLFloaterReg::showInstance("aelo_sidekick",LLSD(SidekickHUD::sections[i].id),true))
            {
                mBotWindow = {};
                mBotLaunchAt = LLFrameTimer::getElapsedSeconds();
                layout();
            }
        });
        button->setToolTip(std::string(section.label)+" · Right-click for "+section.shortcut);
        button->setVisible(false);
        mSatellites[i] = button;
    }
    mSatellites.back() = mOverflow;
}

LLRect Orbit::sidekickLens() const
{
    const bool still = !AeloAppearance::tokens.premiumMotion || AeloAppearance::tokens.reduceMotion ||
        AeloHudPack::reduceDockMotion() || !gFocusMgr.getAppHasFocus();
    const auto lens = AeloSidekickArt::lens(sidekickFrame(),still ? 0.f : F32(LLFrameTimer::getElapsedSeconds()));
    LLRect screen;
    localRectToScreen(centered(ll_round(lens[VX]),ll_round(lens[VY]),16,16),&screen);
    return screen;
}

void Orbit::sidekickWindow(LLFloater* window)
{
    if (!window || !window->isShown() || dynamic_cast<LLModalDialog*>(window) ||
        window->getInstanceName()=="aelo_sidekick") return;
    mBotWindow = window->getHandle();
    mBotLaunchAt = LLFrameTimer::getElapsedSeconds();
}

void Orbit::launchSidekickWindow(const std::string& name,const LLSD& key)
{
    const AeloAppearance::ScopedWindowOrigin origin(sidekickLens());
    sidekickWindow(LLFloaterReg::showInstance(name,key,true));
}

void Orbit::sidekickChat(bool nearby)
{
    LLFloaterReg::hideInstance("aelo_sidekick");
    // Reuse the resident's conversation window, including its current draft.
    launchSidekickWindow("im_container",LLSD().with("aelo_tab",nearby ? "nearby_chat" : "all"));
}

bool Orbit::openSidekick()
{
    if (!mSidekick) return false;
    mHaloCalm = mHaloPeek = false;
    if (!mBotOpen) toggleSidekick();
    mBotPage = SidekickHUD::PlacesKey;
    mLayoutDirty = true;
    show(Page::None);
    if (!LLFloaterReg::showInstance("aelo_sidekick",LLSD("places"),true)) return false;
    layout();
    return true;
}

bool Orbit::sidekickContext(S32 x,S32 y)
{
    if (!mBuddy->getVisible()) return false;
    if (mBarSearch->getVisible() && mBarSearch->getRect().pointInRect(x,y))
    {
        show(Page::Tools);
        return true;
    }
    if (mBuddy->getRect().pointInRect(x,y))
    {
        gSavedSettings.setF32("AeloSidekickX", -1.f);
        gSavedSettings.setF32("AeloSidekickY", -1.f);
        return true;
    }
    for (S32 i=0;i<S32(SidekickHUD::sections.size());++i)
    {
        auto* key = mSatellites[i];
        if (!key->getVisible() || !key->getRect().pointInRect(x,y)) continue;
        if (i==SidekickHUD::ChatKey) { sidekickChat(true); return true; }
        if (mBotProjected) LLFloaterReg::hideInstance("aelo_sidekick");
        const AeloAppearance::ScopedWindowOrigin origin(sidekickLens());
        auto* previous = gFloaterView ? gFloaterView->getFrontmost() : nullptr;
        switch (i)
        {
        case SidekickHUD::PlacesKey: if (!AurexaRLV::blocked("showworldmap") && !AurexaRLV::blocked("showloc")) runCommand("map"); break;
        case SidekickHUD::LooksKey: handleRail(5); break;
        case SidekickHUD::PeopleKey: LLFloaterReg::toggleInstanceOrBringToFront("aelo_people"); break;
        case SidekickHUD::CameraKey: mBotCameraUntil = F64(LLFrameTimer::getElapsedSeconds())+2.; runCommand("snapshot"); break;
        case SidekickHUD::SettingsKey: LLFloaterReg::toggleInstance("aelo_settings"); break;
        }
        if (gFloaterView && gFloaterView->getFrontmost()!=previous)
            sidekickWindow(gFloaterView->getFrontmost());
        return true;
    }
    return false;
}

// The projection can draw before the companion. Sample the same frame clock
// in either order, including when a second tap reverses a fold in progress.
F32 Orbit::sidekickReveal() const
{
    static LLCachedControl<bool> motion(gSavedSettings,"AurexaPremiumMotion",true);
    const F32 goal = mBotOpen ? 1.f : 0.f;
    if (mBotRevealFrom==goal || !motion() || AeloAppearance::tokens.reduceMotion ||
        AeloHudPack::reduceDockMotion() || !gFocusMgr.getAppHasFocus()) return goal;
    const F32 since = F32(F64(LLFrameTimer::getElapsedSeconds())-mBotSince);
    // It springs open a little past its size, and folds without a bounce.
    if (mBotOpen) return lerp(mBotRevealFrom,goal,AeloSidekickArt::Flight::arrive(since*3.f));
    const F32 t = llclamp(since*4.5f,0.f,1.f);
    return lerp(mBotRevealFrom,goal,t*t*(3.f-2.f*t));
}

LLRect Orbit::sidekickFrame() const
{
    const S32 size = 2*ll_round(mBotFullSize*(.29f+.21f*sidekickReveal()));
    return centered(mBotCenter.mX,mBotCenter.mY,size,size);
}

// It only speaks when something has happened, and never over Do Not Disturb.
void Orbit::sidekickSay(const std::string& words,AeloIcons::Icon icon,S32 page)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    mBotWords.set(words);
    mBotSayIcon = icon;
    mBotSayKey = page;
    mBotSayAt = now;
    mBotSayUntil = now+llclamp(3.2+.055*F64(mBotWords.wide.size()),4.2,7.5);
    mLayoutDirty = true;
    AurexaAudio::playSignature("talk");
}

void Orbit::sidekickNews(F64 now)
{
    static LLCachedControl<bool> talks(gSavedSettings,"AeloSidekickTalk",true);
    const bool quiet = !talks() || gAgent.isDoNotDisturb() || snoozed();
    if (mBotSayUntil>0. && (quiet || now>=mBotSayUntil))
    {
        mBotSayUntil = 0.;
        mLayoutDirty = true;
    }
    auto& heard = mBotNews;
    const bool back = heard.away && !gAgent.getAFK();
    const bool mail = heard.unread>=0 && mUnreadIMs>heard.unread && !LLFloaterReg::instanceVisible("im_container");
    const bool landed = heard.landing<mBotTravelUntil && !mRegion.empty();
    if (mFPS<=0 || mFPS>=12) heard.slowSince = now;
    const bool hello = !heard.met && !mRegion.empty();
    heard.away = gAgent.getAFK();
    heard.unread = mUnreadIMs;
    if (landed) heard.landing = mBotTravelUntil;
    if (hello || landed)
    {
        AeloSidekickArt::Flight::companion().loop();
        AurexaAudio::playSignature("arrive");
    }
    if (hello) heard.met = true;
    if (quiet) return;
    const std::string here = AurexaRLV::blocked("showloc") ? "" : mRegion;
    if (hello)
    {
        const std::time_t clock = std::time(nullptr);
        const auto* local = std::localtime(&clock);
        const S32 hour = local ? local->tm_hour : 12;
        sidekickSay(hour<5 || hour>=17 ? "Good evening!" : hour<12 ? "Good morning!" : "Good afternoon!",AeloIcons::Icon::Sparkles,-1);
    }
    else if (landed) sidekickSay(here.empty() ? "We made it!" : "Welcome to "+here,AeloIcons::Icon::Pin,-1);
    else if (mail) sidekickSay(mUnreadIMs==1 ? "You have a new message" : std::to_string(mUnreadIMs)+" unread messages",
        AeloIcons::Icon::Chat,SidekickHUD::ChatKey);
    else if (back) sidekickSay("Welcome back!",AeloIcons::Icon::Sparkles,-1);
    else if (now-heard.slowSince>12. && now>heard.warnAfter)
    {
        heard.warnAfter = now+900.;
        sidekickSay("It's heavy here: "+std::to_string(mFPS)+" FPS",AeloIcons::Icon::Activity,-1);
    }
}

// The line beside a tool's name while the pointer rests on it.
std::string Orbit::sidekickDetail(S32 page) const
{
    switch (page)
    {
    case SidekickHUD::PlacesKey: return AurexaRLV::blocked("showloc") ? std::string() : mRegion;
    case SidekickHUD::PeopleKey:
    {
        if (AurexaRLV::blocked("shownames")) return {};
        const auto online = AeloSidekickCollection::friendsOnline().size();
        return online ? std::to_string(online)+" online" : "Nobody online";
    }
    case SidekickHUD::ChatKey: return mUnreadIMs>0 ? std::to_string(mUnreadIMs)+" unread" : "All read";
    case SidekickHUD::SettingsKey: return mFPS>0 ? std::to_string(mFPS)+" FPS" : std::string();
    default: return {};
    }
}

void Orbit::toggleSidekick()
{
    mBotRevealFrom = sidekickReveal();
    mBotOpen = !mBotOpen;
    if (!mBotOpen) LLFloaterReg::hideInstance("aelo_sidekick");
    mBotSince = LLFrameTimer::getElapsedSeconds();
    AurexaAudio::playSignature(mBotOpen ? "open" : "close");
    AeloSidekickArt::Flight::companion().poke();
    mLayoutDirty = true;
    dirtyRect();
}

bool Orbit::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(signatureHUD() && mPage==Page::Tools)return true;
    if(signatureHUD())return LLPanel::handleScrollWheel(x,y,clicks);
    if (mPage==Page::Notifications && mNoticeTab==1 && haloLayout() && mDrawer.pointInRect(x,y))
    {
        mMoneyScroll = llmax(0, mMoneyScroll+clicks);
        return true;
    }
    if (!mSidekick || !mBuddy->getVisible() || !mBuddy->getRect().pointInRect(x,y))
        return LLPanel::handleScrollWheel(x,y,clicks);
    const F32 current = gSavedSettings.getF32("AeloSidekickSize");
    const F32 scale = llclamp(current-.05f*clicks,.7f,1.4f);
    if (scale!=current) gSavedSettings.setF32("AeloSidekickSize",scale);
    return true;
}

void Orbit::dragSidekick(S32 x, S32 y)
{
    if (mBotSelecting) return;
    const S32 dx = x - mBotDown.mX, dy = y - mBotDown.mY;
    if (!mBotDragged && llmax(std::abs(dx),std::abs(dy)) < 5) return;
    mBotDragged = true;
    mBotX = llclamp(F32(mBotOrigin.mX+dx)/llmax(1,getRect().getWidth()),0.f,1.f);
    mBotY = llclamp(F32(mBotOrigin.mY+dy)/llmax(1,getRect().getHeight()),0.f,1.f);
    mLayoutDirty = true;
    layout();
    dirtyRect();
}

// A drag that started before the ring filled stays a drag, even when paused.
// A hold can borrow the folded orbit without changing its parked position.
void Orbit::checkSidekickHold(F64 now)
{
    if (!mSidekick || !mBuddy->getVisible() || mPage!=Page::None ||
        !gFocusMgr.getAppHasFocus() || gFocusMgr.getTopCtrl() || LLModalDialog::activeCount())
    {
        if (gFocusMgr.getMouseCapture()==this) gFocusMgr.setMouseCapture(nullptr);
        return;
    }
    if (mBotDragged || mBotSelecting || now-mBotPressAt<SidekickHUD::holdTime) return;
    mBotSelecting = true;
    mBotPeek = !mBotOpen;
    if (mBotPeek)
    {
        toggleSidekick();
        layout();
    }
    dirtyRect();
}

S32 Orbit::sidekickTarget(S32 x,S32 y) const
{
    if (!mBotSelecting || mPointerCovered) return -1;
    for (S32 i=0;i<S32(mSatellites.size());++i)
    {
        const auto* button = mSatellites[i];
        if (button->getVisible() && button->getEnabled() && button->getRect().pointInRect(x,y))
            return i;
    }
    return -1;
}

void Orbit::layoutSidekick()
{
    const S32 w = getRect().getWidth(), h = getRect().getHeight();
    // Keep the shared notification drawer, chat and All Tools launcher. None
    // of the ordinary dock rectangles should intercept clicks in the world.
    mBar = true;
    mOrbitThemeBar = mSlimCompass = false;
    mIllustratedHeader.fit(nullptr,w,h,false);
    arrangePixelActions(mIllustratedHeader,mPixelActions);
    mDome->setAeloAppearanceRole("hit");
    mKeyStrip = mPremiumActionTray = mHaloRail = mHaloMap = LLRect();
    mCaptionBand = mActionSplit = 0;
    mDockVisible = {};
    mResizeHandles = {};
    mToolTargets = {};
    AeloOriginMotion::bottomDock = {};
    for (auto& bank : mDockButtons)
        for (auto* button : bank) place(button,LLRect(),false);
    for (auto* pin : mPinButtons) place(pin,LLRect(),false);
    for (auto* button : mRail) place(button,LLRect(),false);
    for (auto* button : {mMiniRail,mPlaceSearch,mPlaceBack,mPlaceForward,mFavoriteHere,
                         mRPLabel,mRPPause,mGauges[0],mGauges[2],mAudioMute,mSettingsKey})
        place(button,LLRect(),false);
    sRoleplayInBar = false; // the roleplay HUD retains its own Label and Pause

    const bool header = mBarSetting && w>=400;
    const bool toolsInHeader = !mBotOpen || mBotProjected;
    const S32 span = llclamp(w-(toolsInHeader?246:226),120,306);
    mCompass = LLRect(16,h-12,span,h-42);
    mBarRect = LLRect(12,h-12,span,h-66);
    mHaloWhere = mBarRect;
    place(mDome,mCompass,header);
    place(mGauges[1],LLRect(68,h-42,span,h-66),header);
    place(mParcelSale,LLRect(16,h-72,140,h-96),mParcelSalePrice>=0);
    place(mRlvRelease,centered(mParcelSalePrice>=0?222:90,h-84,148,24),mRlvActive);
    mHaloAlerts = centered(w-38,h-34,36,36);
    mHaloYou = centered(w-82,h-34,36,36);
    place(mGauges[3],mHaloAlerts,true);
    place(mPortrait,mHaloYou,true);
    place(mGauges[4],centered(w-126,h-34,36,36),w>=270);
    place(mBarSearch,centered(w-170,h-34,36,36),w>=340);

    // Keep the entire arc inside the viewport at both size extremes. Its
    // centre stays put when folded. Mirroring lets it park on either side.
    const F32 zoom = llclamp(mBotScale,.7f,1.4f);
    const F32 u = mBotX<0.f ? .82f : mBotX, v = mBotY<0.f ? .44f : mBotY;
    const bool left = u<.5f;
    // The mic and all three chat lines live in the opposite corner so the
    // lowest buttons never cover a recent message when parked near the floor.
    const S32 mic = left ? llmax(16,w-240) : 16;
    place(mVoiceKey,LLRect(mic,52,mic+179,14),true);
    place(mAudioMixer,centered(mic+206,33,36,36),w>=270);
    mVoiceAnchor->setShape(mVoiceKey->getRect());
    mVoiceAnchor->setVisible(true);
    const S32 shelf = w<740 ? 60 : 8;
    const F32 chatRoom = (w/2 - llmin(340,w/3) - 24.f)/99.f;
    const F32 fit = llmax(.10f,llmin(llmin(zoom,chatRoom),llmin((w-24.f)/468.f,(h-shelf-118.f)/390.f)));
    const S32 diameter = llmin(ll_round(58.f*mActionScalePercent*.01f),ll_round(66.f*fit));
    mBotRadiusX = (left ? -185.f : 185.f)*fit;
    mBotRadiusY = 160.f*fit;
    const S32 reachX = ll_round(std::abs(mBotRadiusX)) + diameter/2 + 10;
    const S32 reachY = ll_round(mBotRadiusY) + diameter/2 + 10;
    // The projection infers which side is free from the integer anchor.
    // Keep the sign of the orbit consistent after rounding at the midpoint.
    const S32 halfEdge = left ? w/2-1 : w/2+1;
    const S32 cx = llclamp(ll_round(u*w),left ? llmin(reachX,halfEdge) : halfEdge,
        left ? halfEdge : llmax(w-reachX,halfEdge));
    const S32 roof = h-94-reachY;
    const S32 floor = llmin(roof,reachY+shelf);
    const S32 cy = llclamp(ll_round(v*h),floor,roof);
    // Even sides keep the projection lens centred through a resize. The
    // viewer rounds the two vertical edges of odd-height boxes differently.
    mBotFullSize = 2*ll_round(99.f*fit);
    const S32 size = mBotOpen ? mBotFullSize : 2*ll_round(mBotFullSize*.29f);
    mBotCenter = LLCoordGL(cx,cy);
    mBotKeySize = diameter;
    mBotBounds = centered(cx,cy,size,size);
    const bool available = mPage==Page::None && mBotFullSize>=22;
    place(mBuddy,centered(cx,cy,ll_round(size*.78f),ll_round(size*.84f)),available);
    mBuddy->setToolTip(std::string(mBotOpen ? "Fold Sidekick" : "Open Sidekick")+
        " · Double-click for Places\nHold, slide to a tool and release\nDrag to move · Scroll to resize · Right-click to reset position"
        "\nPet the top of the shell with your pointer");
    for (S32 i=0; i<S32(mSatellites.size()); ++i)
    {
        // Keep a direct launcher even when the tool satellite is folded away.
        if (toolsInHeader && mSatellites[i]==mOverflow)
        {
            const S32 offset=w>=340?214:w>=270?170:126;
            place(mOverflow,centered(w-offset,h-34,36,36),mPage==Page::None && w>=180);
            continue;
        }
        const F32 angle = SidekickHUD::keyAngle(F32(i));
        const S32 d = i==SidekickHUD::ToolsKey ? ll_round(diameter*.76f) : diameter;
        const auto box = centered(cx+ll_round(mBotRadiusX*std::cos(angle)),
            cy+ll_round(mBotRadiusY*std::sin(angle)),d,d);
        const bool visible = available && mBotOpen;
        place(mSatellites[i],box,visible);
        if (visible) mBotBounds.unionWith(box);
    }
    // Its notes open on the side without tools, above the projector.
    const S32 words = ll_round(LLFontGL::getFontSansSerifSmall()->getWidthF32(mBotWords.wide.c_str())*1.10f);
    const S32 note = llclamp(words+(mBotSayKey>=0?68:50),90,llmax(90,w/3));
    const S32 inset = ll_round(size*.22f);
    const S32 noteX = llclamp(left ? cx+inset : cx-inset-note,12,llmax(12,w-12-note));
    const S32 noteY = llclamp(cy+ll_round(size*.5f)+14,60,llmax(60,h-140));
    mBotSayBox = LLRect(noteX,noteY+34,noteX+note,noteY);
    place(mBotSpeech,mBotSayBox,available && mBotSayUntil>0. && mBotSayKey>=0 && !mBotProjected);
    mManaged.screen = {0,0,w,h};
    mManaged.actions = {w/2,0,w/2,54};
    mManaged.actionSize = llmax(24,diameter);
    mManaged.actionGap = 6;
    mManaged.walk = {w/2-66,64,w/2+67,180};
    mManaged.chiclets = {w-192,h-92,w-16,h-62};
    mManaged.tooltip = {llmax(8,w-336),h-130,w-16,h-102};
    const S32 chatSpan = llclamp(w-416,0,884);
    const S32 chatLeft = left ? llmax(16,w-16-chatSpan) : 16;
    mManaged.chat = {chatLeft,62,chatLeft+chatSpan,llmax(62,h-96)};
    mNoticeZone = {llmax(8,w-380),llmax(8,h-480),w-16,h-96};
    mManaged.toasts = mNoticeZone;
}

void Orbit::drawSidekick(F64 now, bool still)
{
    using namespace AurexaProfileDraw;
    using AeloAppearance::rgb;
    using Icon = AeloIcons::Icon;
    const auto hot = [&](LLButton* key) {
        return key->getVisible() && (key->hasFocus() ||
            (!mPointerCovered && !mBotDragged && key->getRect().pointInRect(mMouse.mX,mMouse.mY)));
    };
    const F32 time = still ? 0.f : F32(now);
    const auto teal = AeloSidekickArt::glow();
    const auto night = rgb(0x102636);
    const auto orange = rgb(0xff862f);
    const auto tag = [&](LLButton* key, Icon icon) {
        if (!key->getVisible()) return;
        const auto& box = key->getRect();
        const bool focus = hot(key);
        bool glass = false;
        {
            using namespace AeloSidekickArt::Flight;
            const Parts parts;
            glass = parts.ready;
            if (glass) parts.disc({F32(box.getCenterX()),F32(box.getCenterY())},F32(box.getWidth()),focus?Kit::glassLit:Kit::glass);
        }
        if (!glass) ellipse(box,night % (focus?.88f:.46f),night % .72f);
        const S32 d = key->hasMouseCapture()?14:17;
        AeloRPDraw::icon(icon,centered(box.getCenterX(),box.getCenterY(),d,d),
            focus ? teal : LLColor4::white,1.9f);
    };
    if (mDome->getVisible())
    {
        SidekickHUD::wing(mCompass.mLeft+24,mCompass.getCenterY()-6,time);
        const S32 tx = mCompass.mLeft+56, span = mCompass.mRight-tx;
        SidekickHUD::label(mRegionCaption.wide,tx,mCompass.getCenterY(),span,true,hot(mDome));
        SidekickHUD::label(mClockCaption.wide,tx,mGauges[1]->getRect().getCenterY(),span,false,hot(mGauges[1]));
    }
    tag(mBarSearch,Icon::Search);
    if(!mBotOpen || mBotProjected)tag(mOverflow,Icon::Apps);
    tag(mGauges[4],Icon::Activity);
    tag(mPortrait,Icon::Profile);
    if (mImage && mImage->hasGLTexture())
    {
        LLRect picture = mHaloYou;
        picture.stretch(-2);
        const auto uv = cover(mImage->getWidth(),mImage->getHeight(),picture.getWidth(),picture.getHeight());
        rounded(picture,picture.getWidth()*.5f,LLColor4::white,LLColor4::white,mImage.get(),uv);
    }
    const auto status = gAgent.isDoNotDisturb() ? rgb(0xff785e) : gAgent.getAFK() ? rgb(0xffca50) :
        mCreating ? rgb(0xbfa0ff) : rgb(0x63fbb2);
    ellipse(centered(mHaloYou.mRight-3,mHaloYou.mBottom+4,12,12),night);
    ellipse(centered(mHaloYou.mRight-3,mHaloYou.mBottom+4,8,8),status);
    tag(mGauges[3],Icon::Bell);
    if (!mNoticeBadge.empty())
    {
        const S32 x = mHaloAlerts.mRight-4, y = mHaloAlerts.mTop-3;
        const S32 span = mNoticeBadge.size()>2?28:20;
        rounded(centered(x,y,span,17),8.f,rgb(0xffb762),orange);
        print(mBadgeCaption.wide,x,y,night,span-1,.9f);
    }
    tag(mAudioMixer,Icon::Sliders);
    const bool speaking = voiceOn();
    const auto& mic = mVoiceKey->getRect();
    const S32 y = mic.getCenterY();
    const auto tone = speaking || hot(mVoiceKey) ? teal : LLColor4::white;
    rounded(mic,19.f,teal%(speaking?.80f:.34f),teal%.12f);
    LLRect well = mic;
    well.stretch(-1);
    rounded(well,18.f,rgb(0x15384b)%.80f,rgb(0x0a1c2a)%.86f);
    AeloRPDraw::icon(Icon::Voice,centered(mic.mLeft+20,y,20,20),tone,2.f);
    static const LLWString nearby = utf8str_to_wstring("Nearby");
    print(nearby,mic.mLeft+39,y,tone,64,1.14f,LLFontGL::LEFT);
    const F32 level = speaking ? llclamp(LLVoiceClient::getInstance()->getCurrentPower(gAgentID)*4.f,0.f,1.f) : 0.f;
    if (level>.08f) mBotVoiceUntil = now+.45;
    for (S32 i=0;i<12;++i)
    {
        const F32 phase = std::abs(std::sin(i*1.9f+time*(speaking?7.f:1.8f)));
        const S32 h = ll_round(3.f+(5.f+15.f*level)*phase);
        rounded(centered(mic.mLeft+108+5*i,y,3,h),1.5f,tone,tone);
    }
    // When a menu takes input the robot stays on stage, with its orbit tucked away.
    const bool menu=mPage!=Page::None;
    if (!mBuddy->getVisible() && (!menu || mBotFullSize<22)) return;
    const F32 dt = llclamp(F32(now-mBotFrame),0.f,.1f);
    mBotFrame = now;
    const S32 cx = mBotCenter.mX, cy = mBotCenter.mY;
    const auto frame = sidekickFrame();
    const S32 choice=sidekickTarget(mMouse.mX,mMouse.mY);
    auto* window=mBotWindow.get();
    const F32 age=F32(now-mBotLaunchAt);
    LLRect destination;
    if (age>=0.f && age<1.05f && !mBotHeld)
    {
        if (menu) destination=mDrawer;
        else if (window && window->isShown()) screenRectToLocal(window->calcScreenRect(),&destination);
    }
    const bool launching=!destination.isEmpty();
    const bool chatting=launching && !menu && window && window->getInstanceName()=="im_container";
    // The hologram draws its own beam. Match the visor to each fresh page,
    // keeping the camera's dedicated shutter expression.
    const bool openingPage=mBotProjected && !menu && !window && !mBotHeld &&
        mBotPage!=SidekickHUD::CameraKey && age>=0.f && age<.85f;
    const F32 span=F32(llmax(1,frame.getWidth()));
    const bool pet=mBotPet.stroke(now,(mMouse.mX-cx)/span,(mMouse.mY-cy)/span,
        !menu && !mPointerCovered && !gFocusMgr.getMouseCapture() && gFocusMgr.getAppHasFocus());
    if (pet && !mBotPurring) AurexaAudio::playSignature("purr");
    mBotPurring = pet;
    // Left alone for a while, it makes itself a butterfly and follows it round.
    using AeloSidekickArt::Flight::Flutter;
    const bool bored = !still && mBotOpen && !menu && !launching && !mBotProjected && !mBotHeld && !mLightEffects &&
        mBotSayUntil<=0. && now-mLastInput>6. && !gAgent.getAFK() && !gAgent.getFlying();
    if (mBotPlayNext<=0.) mBotPlayNext = now+24.;
    if (bored && now>mBotPlayNext)
    {
        mBotPlayAt = now;
        mBotPlayNext = now+60.+40.*AeloSidekickArt::Flight::chance(F32(std::fmod(now,977.)));
    }
    const F32 play = F32(now-mBotPlayAt);
    const bool playing = !still && mBotOpen && !menu && !mBotProjected && !mBotHeld && play>=0.f && play<Flutter::length;
    const auto flutter = [&](F32 at) {
        const LLVector2 tip = AeloSidekickArt::feeler(frame,time);
        return Flutter::at(at,AeloSidekickArt::lens(frame,time),tip,F32(mBotFullSize),mBotRadiusX>0.f ? -1.f : 1.f);
    };
    const LLVector2 wings = playing ? flutter(play) : LLVector2();
    S32 aimed = -1;
    if (mBotOpen && !menu && !launching) for (S32 i=0;i<S32(mSatellites.size());++i) if (hot(mSatellites[i])) aimed = i;
    const S32 aimX=launching?destination.getCenterX():playing?ll_round(wings[VX]):mMouse.mX;
    const S32 aimY=launching?destination.getCenterY():playing?ll_round(wings[VY]):mMouse.mY;
    const F32 look = still ? 1.f : 1.f-std::exp(-dt*9.f);
    mBotLookX += (llclamp((aimX-cx)/240.f,-1.f,1.f)-mBotLookX)*look;
    mBotLookY += (llclamp((aimY-cy)/240.f,-1.f,1.f)-mBotLookY)*look;
    const bool camera = now<mBotCameraUntil || hot(mSatellites[SidekickHUD::CameraKey]) ||
        (mBotProjected && mBotPage==SidekickHUD::CameraKey) ||
        LLFloaterReg::instanceVisible("aelo_photo_studio");
    const bool travel = now<mBotTravelUntil || gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE;
    const bool mail = !gAgent.isDoNotDisturb() && !snoozed() &&
        ((mUnreadIMs>0 && now<mBotMailUntil) || (mNoticeSince>0. && mNoticeCount>0 && now-mNoticeSince<4.));
    static LLCachedControl<bool> muted(gSavedSettings,"MuteAudio",false);
    static LLCachedControl<bool> musicMuted(gSavedSettings,"MuteMusic",false);
    static LLCachedControl<F32> masterGain(gSavedSettings,"AudioLevelMaster",1.f);
    static LLCachedControl<F32> streamGain(gSavedSettings,"AudioLevelMusic",1.f);
    const bool music = !muted() && !musicMuted() && masterGain()>.001f && streamGain()>.001f &&
        LLFloaterAeloVolumeMixer::musicPlaying();
    const bool asleep = gAgent.getAFK() || (!mBotOpen && now-mLastInput>10.);
    const bool speakingUp = mBotSayUntil>now && now-mBotSayAt<.5+mBotWords.wide.size()/38.;
    const bool awake = (playing && play>Flutter::length-1.1f) || hot(mBuddy) || mBotHeld || now-mBotSince<1.2;
    const std::string mood = travel ? "travel" : chatting ? "chat" : (launching || openingPage) ? "menu" :
        choice==SidekickHUD::ChatKey || speakingUp ? "chat" : pet ? "love" : camera ? "camera" : awake ? "happy" :
        asleep ? "sleep" : mail ? "mail" : gAgent.getFlying() ? "travel" : now<mBotVoiceUntil || music ? "music" :
        (mFPS>0 && mFPS<12) ? "hot" : "idle";
    auto& life = AeloSidekickArt::Flight::companion();
    life.gaze = LLVector2(mBotLookX,mBotLookY);
    life.reach = LLVector2();
    if (aimed>=0 && !playing)
    {
        const auto& tool = mSatellites[aimed]->getRect();
        life.reach = LLVector2(F32(tool.getCenterX()-cx),F32(tool.getCenterY()-cy))/span;
    }
    LLVector2 moved;
    if (mBotPlaced) moved = LLVector2(F32(cx-mBotLast.mX),F32(cy-mBotLast.mY));
    if (moved.length()>260.f) moved = LLVector2();
    mBotLast = mBotCenter;
    mBotPlaced = true;
    const bool steady = life.dizzy<=0.f;
    if (still) life.settle(mood,mBotProjected);
    else life.step(dt,time,LLVector2(F32(cx),F32(cy)),span,mood,mBotProjected || launching || mBotSelecting);
    if (steady && life.dizzy>0.f) AurexaAudio::playSignature("dizzy");
    const auto lens=AeloSidekickArt::lens(frame,time);
    if (launching && !still) SidekickHUD::project(lens,destination,age);
    if (mBotHeld && !mBotDragged)
    {
        const F32 progress=mBotSelecting ? 1.f : still ? 0.f :
            llclamp(F32((now-mBotPressAt)/SidekickHUD::holdTime),0.f,1.f);
        SidekickHUD::guide(frame,progress,lens,choice>=0 ? mSatellites[choice]->getRect() : LLRect(),still);
    }
    // The tools fly out from behind the companion and back in again. Only the
    // pictures travel: each button is where it belongs from the first frame.
    const F32 since = F32(now-mBotSince);
    const F32 drawn = still ? (mBotOpen ? 1.f : 0.f) : mBotOpen ? llmin(1.f,since*2.6f) : llmax(0.f,1.f-since*5.f);
    if (drawn>0.f && !menu)
    {
        S32 named = -1;
        LLRect namedBox;
        SidekickHUD::Swarm swarm;
        std::array<Icon,SidekickHUD::KeyCount> icons{};
        for (S32 i=0;i<S32(mSatellites.size());++i)
        {
            auto* key = mSatellites[i];
            auto& drone = swarm[i];
            auto& flight = mBotFlight[i];
            icons[i] = i<S32(SidekickHUD::sections.size()) ? SidekickHUD::sections[i].icon : Icon::Apps;
            const bool active=mBotSelecting ? i==choice : chatting ? i==SidekickHUD::ChatKey :
                mBotProjected ? i==mBotPage : i==SidekickHUD::CameraKey && camera;
            flight.step(dt,still,moved,std::abs(i-3),active);
            drone.drift = flight.drift();
            if ((mBotOpen && !key->getVisible()) || ((!mBotOpen || mBotProjected) && key==mOverflow)) continue;
            const F32 target = mBotOpen && (mBotSelecting ? i==choice : hot(key))?1.f:0.f;
            auto& warmth = mSatelliteHover[i];
            warmth += (target-warmth)*(still || mBotSelecting?1.f:1.f-std::exp(-dt*19.f));
            const F32 t = still ? 1.f : i==choice ? 1.f : mBotOpen ? llclamp((since-.032f*std::abs(F32(i)-3.f))*3.4f,0.f,1.f) : drawn;
            if (t<=.02f) continue;
            const F32 out = mBotOpen ? AeloSidekickArt::Flight::arrive(t) : t*t;
            const F32 angle = SidekickHUD::keyAngle(lerp(3.f,F32(i),out)), reach = lerp(.34f,1.f,out);
            drone.at = LLVector2(F32(cx),F32(cy))+LLVector2(mBotRadiusX*std::cos(angle),mBotRadiusY*std::sin(angle))*reach+drone.drift;
            drone.width = (i==SidekickHUD::ToolsKey ? .76f : 1.f)*mBotKeySize*llmin(1.f,.30f+.70f*t)*(1.f+.08f*warmth);
            // They come out spinning, and turn their amber side up when open.
            drone.roll = flight.roll.at+(mBotOpen && !still ? 2.f*(1.f-t)*(1.f-t) : 0.f);
            drone.warmth = warmth;
            drone.shown = llmin(1.f,t*2.5f);
            drone.pressed = key->hasMouseCapture() || i==choice;
            drone.active = active;
            const S32 d = ll_round(drone.width);
            if (warmth>.05f && (named<0 || warmth>mSatelliteHover[named]))
            {
                named = i;
                namedBox = centered(ll_round(drone.at[VX]),ll_round(drone.at[VY]),d,d);
            }
        }
        SidekickHUD::path(cx,cy,mBotRadiusX,mBotRadiusY,time,mLightEffects,mBotProjected,drawn,swarm);
        SidekickHUD::drones(swarm,icons,time);
        const auto& post = swarm[SidekickHUD::ChatKey];
        if (post.shown>=1.f && mUnreadIMs>0 && !gAgent.isDoNotDisturb() && !snoozed())
        {
            const S32 x = ll_round(post.at[VX]+post.width*.5f)-6, badgeY = ll_round(post.at[VY]+post.width*.5f)-5;
            const S32 width = mUnreadIMs>99 ? 28 : 22;
            rounded(centered(x,badgeY,width,19),9.f,night,night);
            rounded(centered(x,badgeY,width-2,17),8.f,teal,mix(teal,LLColor4::white,.44f));
            print(mBotUnread.wide,x,badgeY,night,width-3,.9f);
        }
        if (named!=mBotNamed || now>mBotNamedUntil)
        {
            if (named>=0 && named!=mBotNamed) AurexaAudio::playSignature("focus");
            mBotNamed = named;
            mBotNamedUntil = now+2.;
            mBotDetail.set(named>=0 ? sidekickDetail(named) : std::string());
        }
        if (named>=0)
            SidekickHUD::nameTag(named<S32(SidekickHUD::sections.size()) ? SidekickHUD::sections[named].label : "All tools",
                namedBox,getRect().getWidth(),llmin(1.f,mSatelliteHover[named]),mBotDetail.wide);
    }
    if (mBotSayUntil>now && !menu && !mBotProjected && mBuddy->getVisible())
    {
        const F32 spoken = still ? 9.f : F32(now-mBotSayAt);
        SidekickHUD::speech(mBotSayBox,lens,mBotWords.wide,mBotSayIcon,spoken,
            still ? 1.f : llclamp(F32(mBotSayUntil-now)*3.f,0.f,1.f),mBotSayKey>=0,hot(mBotSpeech));
    }
    AeloSidekickArt::drawBot(frame,time,mBotLookX,mBotLookY,life);
    if (playing)
    {
        const auto rig = SidekickHUD::fixed(0,0);
        const AeloSidekickArt::Flight::Paint pen(rig);
        for (S32 i=1;i<=9;++i)
        {
            const F32 left = 1.f-i*.1f, when = play-i*.075f;
            if (when<=0.f) break;
            const auto at = flutter(when)-LLVector2(0.f,7.f*(1.f-left));
            pen.aura(at,3.4f*left,3.4f*left,teal%(.65f*left*llclamp((Flutter::length-play)*1.6f,0.f,1.f)));
        }
        Flutter::draw(pen,wings,flutter(play-.05f),play,llmax(.80f,1.15f*mBotFullSize/198.f),teal);
    }
    if (mBotSelecting && choice<0)
        SidekickHUD::nameTag("Slide to a tool",frame,getRect().getWidth(),1.f);
}
