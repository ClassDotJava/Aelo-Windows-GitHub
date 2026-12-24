// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
// Included before the Signature HUDs. What they share while you play: pieces
// that step back when nobody uses them, the sign for a place you just reached
// and one line that says what a tool does. Each HUD draws these its own way.
namespace SignatureRest
{
inline F32 unit(F32 v) {return llclamp(v,0.f,1.f);}
inline F32 blend(F32 a,F32 b,F32 t) {return a+(b-a)*t;}
inline S32 blend(S32 a,S32 b,F32 t) {return ll_round(F32(a)+F32(b-a)*t);}
inline F32 ease(F32 v) {v=1.f-unit(v);return 1.f-v*v*v;}
inline bool near_(LLRect r,S32 x,S32 y,S32 reach)
{
    if(r.isEmpty())return false;
    r.stretch(reach);
    return r.pointInRect(x,y);
}

// 1 with everything out, 0 stepped back. It comes forward a little past its
// place and settles, and waits a moment before it goes.
struct Part
{
    F32 value=1.f,speed=0.f;
    F64 until=0.;
    operator F32() const {return value;}
    bool out(F64 now) const {return now<until;}
    // True in the moment somebody calls it back.
    bool step(bool wanted,bool keep,F64 now,F32 dt,bool motion,F32 linger=1.3f)
    {
        const bool called=wanted && !keep && now>=until && value<.35f;
        if(wanted || keep)until=now+linger;
        const F32 goal=now<until?1.f:0.f;
        if(!motion){value=goal;speed=0.f;return false;}
        for(F32 left=dt;left>0.f;left-=.008f)
        {
            const F32 h=llmin(left,.008f);
            speed+=((goal-value)*185.f-speed*22.f)*h;
            value+=speed*h;
        }
        if(std::abs(goal-value)<.0006f && std::abs(speed)<.005f){value=goal;speed=0.f;}
        return called;
    }
    void reset() {value=1.f;speed=0.f;until=0.;}
};
// The artwork stays out. Stepping back is there for whoever asks for it.
inline bool allowed()
{
    static LLCachedControl<bool> tuck(gSavedSettings,"AeloHudTuck",false);
    return tuck;
}

// The place you came to, for as long as its sign stands.
struct Arrival
{
    static constexpr F32 stay=4.6f;
    std::string name,detail;
    F32 age=stay;
    F64 look=0.;
    bool standing() const {return age<stay;}
    F32 in(F32 from,F32 seconds) const {return ease((age-from)/seconds);}
    F32 fade() const {return unit((stay-age)/.45f);}
    bool step(F64 now,F32 dt)
    {
        age=llmin(stay,age+dt);
        if(now<look)return false;
        look=now+.5;
        auto* region=gAgent.getRegion();
        if(!region || AurexaRLV::blocked("showloc")){age=stay;return false;}
        const auto* land=LLViewerParcelMgr::getInstance()->getAgentParcel();
        const std::string place=region->getName(),parcel=land?land->getName():"";
        if(parcel.empty() || (place==name && parcel==detail))return false;
        name=place;detail=parcel;age=0.f;
        return true;
    }
    void reset() {name.clear();detail.clear();age=stay;look=0.;}
};

// Hover a tool for a moment and one line says what it does.
struct Note
{
    S32 id=-1;
    F32 wait=0.f,show=0.f;
    void step(S32 over,F32 dt,bool motion)
    {
        if(over<0)wait=0.f;
        else if(show>.05f)
        {
            // Move along without blinking.
            wait=over==id?wait+dt:.28f;
            id=over;
        }
        else if(over!=id){id=over;wait=0.f;}
        else wait+=dt;
        const bool on=over>=0 && (wait>=.28f || show>.05f);
        const F32 goal=on?1.f:0.f;
        show=motion?show+(goal-show)*(1.f-std::exp(-dt*14.f)):goal;
        if(!on && show<.004f)show=0.f;
    }
};
inline const char* about(std::string_view tool)
{
    static constexpr std::pair<std::string_view,const char*> lines[]={
        {"Inventory","Find, sort and wear your things"},{"Outfits","Try on and save your looks"},
        {"People","Friends, groups and who is near you"},{"Chat","Your messages and nearby chat"},
        {"Open conversations","Your messages and nearby chat"},
        {"Photo","Frame, light and save a picture"},{"Photo Studio","Frame, light and save a picture"},
        {"Sky","Sun, clouds and water, just for you"},{"Sky and lighting","Sun, clouds and water, just for you"},
        {"Places","Landmarks and places you have been"},{"Search","Find places, people and tools"},
        {"Find","Find places, people and tools"},{"Volume","Every sound on its own slider"},
        {"Volume mixer","Every sound on its own slider"},{"Weather","Rain, snow and fog around you"},
        {"Shared photo session","Take pictures together"},{"Graphics","Looks and speed for your computer"},
        {"Stickers","Stickers for your chats"},{"Pose Studio","Bend joints and save a pose"},
        {"Alerts","What happened while you were busy"},{"Voice","Hold to talk to people near you"},
        {"Settings","Everything you can change"},{"Viewer settings","Everything you can change"},
        {"Themes & appearance","Change how everything looks"},
        {"Papercraft settings","Motion, sounds and paper"}};
    for(const auto& [name,line]:lines)if(name==tool)return line;
    return nullptr;
}
// A pool of light with no edge, added to what lies under it.
inline void glow(F32 x,F32 y,F32 rx,F32 ry,const LLColor4& light)
{
    if(light.mV[3]<.004f || rx<1.f || ry<1.f)return;
    const auto& ring=AurexaProfileDraw::unitCircle();
    constexpr S32 stride=AurexaProfileDraw::circleSegments/32;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    // Two rings, so the light falls off in a curve instead of a cone.
    const auto at=[&](S32 i,F32 k,F32 a)
    {
        gGL.color4fv((light%a).mV);
        gGL.vertex2f(x+rx*k*ring[i].mV[VX],y+ry*k*ring[i].mV[VY]);
    };
    for(S32 i=0;i<AurexaProfileDraw::circleSegments;i+=stride)
    {
        at(i,0.f,1.f);at(i,.42f,.40f);at(i+stride,.42f,.40f);
        at(i,.42f,.40f);at(i,1.f,0.f);at(i+stride,1.f,0.f);
        at(i,.42f,.40f);at(i+stride,1.f,0.f);at(i+stride,.42f,.40f);
    }
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Where a slow light is on its way across something, once every so many seconds.
inline F32 pass(F32 clock,F32 every,F32 from=0.f)
{
    const F32 u=clock/every+from;
    return (u-std::floor(u))*3.2f-.6f;
}
// Letters one by one, with the place and width of each.
template<class Draw> void spell(const std::string& words,const LLFontGL* font,const Draw& draw)
{
    const LLWString text=utf8str_to_wstring(words);
    F32 x=0.f;
    for(std::size_t i=0;i<text.size();++i)
    {
        const std::string one=wstring_to_utf8str(text.substr(i,1));
        const F32 wide=F32(font->getWidth(one));
        draw(S32(i),one,x,wide);
        x+=wide;
    }
}
// A repeatable number from 0 to 1 for each letter or fleck.
inline F32 chance(S32 i,S32 k=0)
{
    const F32 v=std::sin(F32(i)*12.9898f+F32(k)*78.233f)*43758.547f;
    return v-std::floor(v);
}
}
