// SPDX-License-Identifier: LGPL-2.1-only
// Included in AeloNativePremium. All strokes are in local UI units. Neither
// the live scene nor the user's texture budget depends on these meshes.
namespace Isoline
{
struct Paper
{
    LLColor4 face, ink, rule, raised, muted;
    bool meridian = false;
    bool sidekick = false;
    bool trace = false;
    bool rift = false, wildCard = false;
    enum class World { None, Graffiti, Switchboard, Papercraft, Ghostlight, Typeset, Drift, Chroma, Frequency, Mono, Murmur, Thorn, Vesper, Seam, Void, Paradox };
    World world = World::None;
    bool signatureFinish() const { return rift || wildCard || world!=World::None; }
    explicit Paper(bool dark):
        face(AeloAppearance::rgb(dark ? 0x1B1E23u : 0xFFFFFFu)),
        ink(AeloAppearance::rgb(dark ? 0xF6F8FBu : 0x15171Au)),
        rule(AeloAppearance::rgb(dark ? 0x353942u : 0xDBE0E5u)),
        raised(AeloAppearance::rgb(dark ? 0x101215u : 0xF5F6F8u)),
        muted(AeloAppearance::rgb(dark ? 0xBFC4CDu : 0x636770u)) {}
};

inline F32 phase(bool animate)
{
    if (!animate || !artwork.motion || !gFocusMgr.getAppHasFocus() ||
        !AeloAppearance::tokens.premiumMotion || AeloAppearance::tokens.reduceMotion) return 0.f;
    AeloAppearance::premiumArtPainted=true;
    return F32(std::fmod(LLFrameTimer::getElapsedSeconds(), 120.0)) * F_TWO_PI / 6.f;
}

inline void plate(const LLRect& box,F32 radius,const LLColor4& outside,const LLColor4& inside)
{
    if (box.isEmpty()) return;
    radius=llmin(radius,F32(llmin(box.getWidth(),box.getHeight()))*.5f);
    AurexaProfileDraw::rounded(box,radius,outside,outside);
    LLRect face(box);
    face.stretch(-1);
    if (!face.isEmpty()) AurexaProfileDraw::rounded(face,llmax(0.f,radius-1.f),inside,inside);
}

// The whole key stays clickable. Only its inner surface responds to focus.
inline LLColor4 key(LLRect box,const Paper& p,bool on,bool pressed,bool focus,F32 hover,F32 alpha)
{
    const S32 inset=llclamp(llmin(box.getWidth(),box.getHeight())/12,2,6);
    box.stretch(-inset);
    const F32 amount=pressed?.18f:llclamp(hover,0.f,1.f)*.095f;
    if (on || focus || amount>0.f)
    {
        const auto base=on?p.ink:p.face;
        const auto tint=on?p.face:p.ink;
        const auto fill=AurexaProfileDraw::mix(base,tint,amount)%alpha;
        plate(box,llmin(12.f,box.getHeight()*.23f),focus?(tint%alpha):fill,fill);
    }
    return (on?p.face:p.ink)%alpha;
}

// One measured stack for the icon and its caption. Keep both inside the
// original target even when auto-fit shrinks an individual tool.
struct Stack
{
    S32 iconY, size, labelY, labelHeight;
    Stack(const LLRect& target,F32 scale,bool captions)
    {
        const S32 w=target.getWidth(),h=target.getHeight();
        const S32 inset=llclamp(llmin(w,h)/12,2,6)+1;
        const S32 available=llmax(1,h-2*inset);
        labelHeight=captions?llmin(ll_round(scale*15.f),available*2/5):0;
        const S32 gap=captions?llmin(ll_round(4.f*scale),available/10):0;
        size=llmax(1,llmin(llmin(w-2*inset,available-labelHeight-gap),ll_round(scale*(captions?20.f:21.f))));
        const S32 base=target.mBottom+(h-size-labelHeight-gap)/2;
        labelY=base+labelHeight/2;
        iconY=base+labelHeight+gap+size/2;
    }
};

inline void dot(F32 x,F32 y,S32 diameter,const LLColor4& color)
{
    const S32 left=ll_round(x)-diameter/2,bottom=ll_round(y)-diameter/2;
    AurexaProfileDraw::ellipse(LLRect(left,bottom+diameter,left+diameter,bottom),color);
}

// A projected graticule with an inclined axis. Fade the far hemisphere
// through the sphere. The satellite follows a slightly larger inclined orbit.
inline void globe(F32 x,F32 y,F32 radius,const LLColor4& ink,F32 t,F32 alpha)
{
    if (radius < 6.f) return;
    constexpr S32 segments=24;
    static const auto circle=[]{
        std::array<std::array<F32,2>,25> values{};
        for (S32 i=0; i<=24; ++i)
        {
            const F32 angle=F_TWO_PI*F32(i)/24.f;
            values[i]={std::cos(angle),std::sin(angle)};
        }
        return values;
    }();
    const F32 spin=t*.5f, tilt=.35f+.22f*std::sin(t);
    const F32 c=std::cos(tilt),s=std::sin(tilt);
    const auto vertex=[&](F32 u,F32 v,F32 z){
        const F32 north=.94f*v+.34f*z;
        gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],alpha*(.43f+.32f*(.94f*z-.34f*v)));
        gGL.vertex2f(x+radius*(u*c-north*s),y+radius*(u*s+north*c));
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (S32 line=0; line<8; ++line)
    {
        const F32 longitude=spin+F_PI*F32(line)/8.f;
        const F32 a=std::cos(longitude),b=std::sin(longitude);
        gGL.begin(LLRender::LINE_STRIP);
        for (const auto& p:circle) vertex(a*p[0],p[1],b*p[0]);
        gGL.end();
    }
    for (S32 band=-3;band<=3;++band)
    {
        const F32 v=F32(band)*.24f, r=std::sqrt(1.f-v*v);
        gGL.begin(LLRender::LINE_STRIP);
        for (const auto& p:circle) vertex(r*p[0],v,r*p[1]);
        gGL.end();
    }
    gGL.begin(LLRender::LINE_STRIP);
    gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],alpha*.84f);
    for (S32 i=0;i<=segments;++i) gGL.vertex2f(x+circle[i][0]*radius,y+circle[i][1]*radius);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    dot(x+radius*1.12f*std::cos(t),y+radius*1.12f*std::sin(t),llclamp(ll_round(radius*.28f),3,6),
        LLColor4(.98f,.28f,.12f,alpha));
}

// The folded thread mark is a stack of independently turning ellipses.
inline void mark(const LLRect& area,const LLColor4& ink,F32 t)
{
    const F32 scale=F32(llmin(area.getWidth(),area.getHeight()))/32.f;
    if (scale<.35f) return;
    const F32 x=F32(area.getCenterX()),y=F32(area.getCenterY());
    const F32 pitch=2.f+.18f*std::sin(t);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],ink.mV[3]*.9f);
    for (S32 j=-3;j<=3;++j)
    {
        const F32 radius=3.f+.44f*std::sin(t+.55f*j);
        gGL.begin(LLRender::LINE_STRIP);
        for (S32 i=0;i<=30;++i)
        {
            const F32 angle=F_TWO_PI*F32(i)/30.f;
            const F32 c=std::cos(angle);
            gGL.vertex2f(x+scale*(10.f*c+j),y+scale*(6.f*c+radius*std::sin(angle)-pitch*j));
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// A contour plot confined to the gutter. Its moving peaks never displace
// application text, even when a window is resized during the animation.
inline void contour(const LLRect& box,F32 t,const LLColor4& ink,F32 alpha)
{
    if (box.getWidth()<24 || box.getHeight()<3) return;
    const F32 h=.46f*F32(box.getHeight());
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (S32 line=0;line<5;++line)
    {
        const F32 k=F32(line)*.25f;
        gGL.begin(LLRender::LINE_STRIP);
        for (S32 i=0;i<=48;++i)
        {
            const F32 u=F32(i)/48.f;
            const F32 ridge=std::sin(u*9.f-t+k*2.5f)*.48f+.24f*std::sin(16.f*u+t+k);
            gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],alpha*(.22f+.34f*k)*4.f*u*(1.f-u));
            gGL.vertex2f(F32(box.mLeft)+u*F32(box.getWidth()),F32(box.getCenterY())+h*(ridge+.5f*k-.25f));
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline void foot(const LLRect& box,const LLColor4& ink,F32 t); // llaeloisolineland.inc
inline void draw(std::string_view id,Surface role,const LLRect& box,F32 alpha,F32 hover,bool animate)
{
    const Paper p(id=="isoline_dark");
    const LLColor4 ink=p.ink%alpha,face=p.face%alpha,rule=p.rule%alpha;
    const S32 w=box.getWidth(),h=box.getHeight();
    switch (role)
    {
    case Surface::Window:
        plate(box,10.f,rule,face);
        if (h>=72 && w>=100) foot(box,ink,phase(animate));
        return;
    case Surface::Dock:
        plate(box,llmin(20.f,h*.29f),rule,face);
        return;
    case Surface::VerticalDock:
        plate(box,llmin(17.f,w*.32f),rule,face);
        return;
    case Surface::TopBar:
        plate(box,12.f,rule,face);
        return;
    case Surface::Compass:
        plate(box,h*.5f,rule,face);
        if (w>h*3) globe(F32(box.mLeft)+.46f*h,F32(box.getCenterY()),h*.19f,ink,phase(animate),alpha);
        return;
    case Surface::Chat:
    case Surface::Panel:
        plate(box,role==Surface::Chat?13.f:8.f,rule,face);
        return;
    case Surface::Field:
    case Surface::FieldFocused:
        plate(box,llmin(10.f,h*.34f),role==Surface::FieldFocused?ink:rule,p.raised%alpha);
        return;
    default: break;
    }
    const bool pressed=role==Surface::Pressed || role==Surface::UtilityPressed;
    const bool selected=role==Surface::Selected || role==Surface::UtilitySelected;
    const bool quiet=role==Surface::Button || role==Surface::Close || role==Surface::Minimize ||
                     role==Surface::Hover || role==Surface::Pressed || role==Surface::Selected;
    const F32 amount=pressed?.21f:selected?.115f:llclamp(hover,0.f,1.f)*.075f;
    if (quiet && amount<=0.f) return;
    const auto fill=AurexaProfileDraw::mix(p.face,p.ink,amount)%alpha;
    plate(box,7.f,selected?ink:quiet?fill:rule,fill);
    if (selected && w>=22 && h>=18)
        gl_rect_2d(box.getCenterX()-4,box.mBottom+3,box.getCenterX()+4,box.mBottom+1,ink);
}
}
