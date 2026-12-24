// SPDX-License-Identifier: LGPL-2.1-only
// Windows of the dark Signatures, in the paint of their HUDs: Thorn's iron, bone and dead roses, Vesper's
// tarnished silver and moth wings, Seam's stitched hide and claws, Murmur's lashed twigs and raven skull.
// Ornaments keep one size at every window size; only the plain rails between them repeat. They reach up to
// 25px past the rim, inside what the opening animation captures (windowOutset), so the reading well stays
// matte and clear.
namespace SignatureFinish
{
namespace Night
{
// Where a painted piece lies on its sheet, its size in units, and the point it hangs on.
struct Cut { S32 l,t,w,h; F32 wide,tall,px,py; };
struct Frame { F32 inset; Cut roof,foot,beam,sill,post,crest,drop; };
#include "llaelonightwindowart.inc"
#include "llaelonightsheet.inc"
constexpr F32 SHEET=512.f;

inline F32 smooth(F32 x)
{
    x=llclamp(x,0.f,1.f);
    return x*x*(3.f-2.f*x);
}
// A slow rise and fall that stays at its rest value when motion is off.
inline F32 swing(F32 t,F32 speed,F32 from,F32 rest=0.f)
{
    return t!=0.f?std::sin(speed*t+from):rest;
}
inline F32 flash(F32 t,F32 speed,F32 from,F32 sharp,F32 rest)
{
    return t!=0.f?std::pow(.5f+.5f*std::sin(speed*t+from),sharp):rest;
}

struct Part { F32 from=0.f,to=1.f,low=0.f,high=1.f; };
// A piece of the bound sheet, hung on x,y. sx and sy squash or mirror it; part shows only some of it.
inline void stamp(const Cut& c,F32 x,F32 y,const LLColor4& tint,F32 size=1.f,F32 turn=0.f,F32 sx=1.f,F32 sy=1.f,const Part& part={})
{
    const F32 w=c.wide*size*sx,h=c.tall*size*sy,co=std::cos(turn),si=std::sin(turn);
    const F32 l=(part.from-c.px)*w,r=(part.to-c.px)*w,b=(part.low-c.py)*h,t=(part.high-c.py)*h;
    const F32 u0=(c.l+part.from*c.w)/SHEET,u1=(c.l+part.to*c.w)/SHEET;
    const F32 v0=1.f-(c.t+(1.f-part.low)*c.h)/SHEET,v1=1.f-(c.t+(1.f-part.high)*c.h)/SHEET;
    const auto at=[&](F32 a,F32 d,F32 u,F32 v){gGL.texCoord2f(u,v);gGL.vertex2f(x+a*co-d*si,y+a*si+d*co);};
    gGL.color4fv(tint.mV);
    gGL.begin(LLRender::TRIANGLES);
    at(l,b,u0,v0);at(r,b,u1,v0);at(r,t,u1,v1);at(l,b,u0,v0);at(r,t,u1,v1);at(l,t,u0,v1);
    gGL.end();
}
// A piece laid along a curve, repeated count times. thick is half its height; up says which side its top is on.
template<class At,class Ink> void ribbon(const Cut& c,F32 count,S32 steps,F32 thick,F32 up,At&& at,Ink&& ink)
{
    struct Rib { F32 x,y,nx,ny; };
    const auto rib=[&](F32 k)
    {
        const auto a=at(llmax(0.f,k-.01f)),b=at(llmin(1.f,k+.01f)),m=at(k);
        const F32 dx=b[0]-a[0],dy=b[1]-a[1],n=up*thick/llmax(.001f,std::sqrt(dx*dx+dy*dy));
        return Rib{m[0],m[1],-dy*n,dx*n};
    };
    const F32 v0=1.f-F32(c.t+c.h)/SHEET,v1=1.f-F32(c.t)/SHEET;
    Rib last=rib(0.f);
    F32 before=0.f;
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=1;i<=steps;++i)
    {
        const F32 k=F32(i)/steps;
        const Rib next=rib(k);
        // steps is a whole number of parts of every repeat, so no part runs over the end of the piece.
        const F32 a=before*count-std::floor(before*count+.0001f),b=a+(k-before)*count;
        const F32 u0=(c.l+a*c.w)/SHEET,u1=(c.l+b*c.w)/SHEET;
        const LLColor4 c0=ink(before),c1=ink(k);
        const auto put=[&](const Rib& r,F32 side,F32 u,F32 v,const LLColor4& tone)
        {gGL.color4fv(tone.mV);gGL.texCoord2f(u,v);gGL.vertex2f(r.x+side*r.nx,r.y+side*r.ny);};
        put(last,-1.f,u0,v0,c0);put(next,-1.f,u1,v0,c1);put(next,1.f,u1,v1,c1);
        put(last,-1.f,u0,v0,c0);put(next,1.f,u1,v1,c1);put(last,1.f,u0,v1,c0);
        last=next;before=k;
    }
    gGL.end();
}
// A round piece seen between two lids that open w to each side of x and h up and down.
inline void between(const Cut& c,F32 cx,F32 y,F32 size,F32 x,F32 w,F32 h,const LLColor4& tint)
{
    constexpr S32 steps=16;
    const F32 a=.5f*c.wide*size,b=.5f*c.tall*size,middle=1.f-(c.t+.5f*c.h)/SHEET;
    const auto half=[&](F32 at){const F32 k=(at-x)/w;return llmin(b,llmax(0.f,h*(1.f-k*k)));};
    gGL.color4fv(tint.mV);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<steps;++i)
    {
        const F32 x0=cx-a+2.f*a*i/steps,x1=cx-a+2.f*a*(i+1)/steps,h0=half(x0),h1=half(x1);
        const F32 u0=(c.l+F32(c.w)*i/steps)/SHEET,u1=(c.l+F32(c.w)*(i+1)/steps)/SHEET;
        const auto put=[&](F32 px,F32 d,F32 u){gGL.texCoord2f(u,middle+.5f*d/b*c.h/SHEET);gGL.vertex2f(px,y+d);};
        put(x0,-h0,u0);put(x1,-h1,u1);put(x1,h1,u1);put(x0,-h0,u0);put(x1,h1,u1);put(x0,h0,u0);
    }
    gGL.end();
}

// A curved, tapering blade from its root at a to its tip at b. bend pushes the
// middle sideways. The left side is lit, the right side falls into shadow.
inline void blade(F32 ax,F32 ay,F32 bx,F32 by,F32 root,F32 bend,const LLColor4& light,const LLColor4& dark)
{
    const F32 dx=bx-ax,dy=by-ay,length=llmax(.01f,std::sqrt(dx*dx+dy*dy));
    const F32 cx=(ax+bx)*.5f-dy/length*bend,cy=(ay+by)*.5f+dx/length*bend;
    constexpr S32 steps=8;
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<=steps;++i)
    {
        const F32 u=F32(i)/steps,v=1.f-u;
        const F32 x=v*v*ax+2.f*u*v*cx+u*u*bx,y=v*v*ay+2.f*u*v*cy+u*u*by;
        F32 tx=2.f*v*(cx-ax)+2.f*u*(bx-cx),ty=2.f*v*(cy-ay)+2.f*u*(by-cy);
        const F32 tl=llmax(.01f,std::sqrt(tx*tx+ty*ty));
        tx/=tl;ty/=tl;
        const F32 half=root*std::pow(v,1.1f);
        put(x-ty*half,y+tx*half,light);
        put(x+ty*half,y-tx*half,dark);
    }
    gGL.end();
}
// Light catching a point of polished bone or silver.
inline void glint(F32 x,F32 y,F32 size,const LLColor4& light,F32 amount)
{
    if(amount<.02f)return;
    const auto lit=light%amount,gone=light%0.f;
    for(const F32 side:{-1.f,1.f})
    {
        blade(x,y,x+side*size,y,.8f,0.f,lit,gone);
        blade(x,y,x,y+side*size,.8f,0.f,lit,gone);
    }
    disc(x,y,size*.45f,size*.45f,light%(.5f*amount),gone);
}

// The body behind the frame: its shadow, a rim, a dark gap and the well the window is read in.
inline void shell(const Paper& p,const LLRect& r,F32 radius,bool cut,const LLColor4& top,const LLColor4& bottom,F32 alpha)
{
    const auto fill=[&](S32 inset,const LLColor4& a,const LLColor4& b)
    {
        LLRect box(r);box.stretch(-inset);
        if(box.isEmpty())return;
        if(cut)bevel(box,llmax(0.f,radius-.5f*inset),a%alpha,b%alpha);
        else AurexaProfileDraw::rounded(box,llmax(0.f,radius-inset),a%alpha,b%alpha);
    };
    const auto black=rgb(0x000000);
    LLRect glow(r);glow.stretch(3);
    AurexaProfileDraw::rounded(glow,radius+3.f,black%(.35f*alpha),black%(.5f*alpha));
    fill(0,top,bottom);
    fill(1,mix(p.face,black,.5f),mix(p.face,black,.6f));
    fill(3,mix(p.face,p.raised,.6f),p.face);
}

// ---------------------------------------------------------------- The painted frame

inline const Frame& frame(const Paper& p)
{
    switch(p.world)
    {
        case Paper::World::Thorn: return ThornArt::frame;
        case Paper::World::Vesper: return VesperArt::frame;
        case Paper::World::Seam: return SeamArt::frame;
        default: return MurmurArt::frame;
    }
}
// The plain rail repeats from the middle outwards, so both ends meet their corner alike.
template<class Lay> void repeat(F32 from,F32 to,F32 length,Lay&& lay)
{
    const F32 middle=.5f*(from+to);
    const S32 count=S32(std::ceil((to-middle)/length));
    for(S32 i=-count;i<count;++i)
    {
        const F32 at=middle+i*length,a=llmax(from,at),b=llmin(to,at+length);
        if(b-a>.05f)lay(at,(a-at)/length,(b-at)/length);
    }
}
inline void rails(const Paper& p,const LLRect& r,F32 alpha,F32 t)
{
    const Frame& f=frame(p);
    const F32 l=r.mLeft+f.inset,e=r.mRight-f.inset,top=r.mTop-f.inset,b=r.mBottom+f.inset,mid=.5f*(l+e);
    const auto tint=LLColor4::white%alpha;
    const auto black=rgb(0x000000);
    // The frame stands over the well and shades its edge.
    Isoline::plain();
    quad({{{l,top},{e,top},{e,top-9.f},{l,top-9.f}}},black%(.55f*alpha),black%0.f);
    gGL.begin(LLRender::TRIANGLES);
    for(const F32 side:{-1.f,1.f})
    {
        const F32 x=side<0.f?l:e,in=x-side*7.f;
        put(x,top,black%(.42f*alpha));put(in,top,black%0.f);put(in,b,black%0.f);
        put(x,top,black%(.42f*alpha));put(in,b,black%0.f);put(x,b,black%(.42f*alpha));
    }
    gGL.end();
    if(!sheet(p))return;
    repeat(l,e,f.beam.wide,[&](F32 x,F32 from,F32 to){stamp(f.beam,x,top,tint,1.f,0.f,1.f,1.f,{from,to});});
    repeat(l,e,f.sill.wide,[&](F32 x,F32 from,F32 to){stamp(f.sill,x,b,tint,1.f,0.f,1.f,1.f,{from,to});});
    repeat(b,top,f.post.tall,[&](F32 y,F32 from,F32 to)
    {
        for(const F32 side:{1.f,-1.f})stamp(f.post,side>0.f?l:e,y,tint,1.f,0.f,side,1.f,{0.f,1.f,from,to});
    });
    const bool feathers=p.world==Paper::World::Murmur;
    for(const F32 side:{1.f,-1.f})
    {
        const F32 x=side>0.f?l:e;
        // Only feathers are light enough to stir.
        const F32 stir=feathers?.016f*swing(t,1.f,side):0.f;
        stamp(f.roof,x,top,tint,1.f,stir,side);
        stamp(f.foot,x,b,tint,1.f,-stir,side);
    }
    const F32 room=e-l;
    const bool crowned=room>f.crest.wide+72.f;
    if(room>170.f)
        stamp(f.drop,mid,b,tint,1.f,p.world==Paper::World::Thorn?0.f:.075f*swing(t,1.5f,.4f));
    if(!crowned)return;
    stamp(f.crest,mid,top,tint);
    if(p.world==Paper::World::Vesper)
    {
        // The small moth between the horns of the moon opens and closes her wings.
        const Cut& moth=VesperArt::moth;
        const F32 shut=.50f*flash(t,.75f,0.f,3.f,.10f)+.10f*flash(t,5.f,1.f,2.f,0.f),y=top+15.3f;
        const F32 waist=.10f;
        stamp(moth,mid,y,tint,1.f,0.f,1.f-shut,1.f,{0.f,moth.px-waist});
        stamp(moth,mid,y,tint,1.f,0.f,1.f-shut,1.f,{moth.px+waist,1.f});
        stamp(moth,mid,y,tint,1.f,0.f,1.f,1.f,{moth.px-waist-.02f,moth.px+waist+.02f});
    }
    else if(p.world==Paper::World::Seam)
    {
        // Something looks out between the teeth. It blinks.
        const Cut& eye=SeamArt::eye;
        const F32 open=t!=0.f?unit((1.f-std::sin(1.25f*t))*42.f)*unit((1.f-std::sin(.95f*t+2.f))*42.f):1.f;
        stamp(eye,mid+.3f+1.5f*swing(t,.5f,0.f),top+14.6f+.3f*swing(t,.75f,1.f),tint,1.f,0.f,1.f,llmax(.06f,open));
    }
    else if(p.world==Paper::World::Murmur)
    {
        // Embers in the sockets of the skull.
        Isoline::plain();
        const F32 burn=.42f+.30f*swing(t,1.f,.3f);
        for(const F32 side:{-1.f,1.f})
        {
            disc(mid+side*3.95f,top+15.1f,3.4f,3.4f,rgb(0xFF4A22)%(burn*alpha),rgb(0xFF2A10)%0.f);
            disc(mid+side*3.95f,top+15.1f,.8f,.8f,rgb(0xFFB48A)%(burn*alpha),rgb(0xFF5A2A)%(burn*alpha));
        }
    }
    else
    {
        // A point of light on the bone star, and the drop that gathers at the foot.
        Isoline::plain();
        glint(mid,top+16.4f,6.5f,rgb(0xFFF1DC),.85f*alpha*flash(t,.5f,.8f,40.f,0.f));
        const F32 fall=t!=0.f?std::fmod(t/F_TWO_PI*.5f,1.f):0.f;
        if(fall>.86f)
        {
            const F32 q=(fall-.86f)/.14f;
            disc(mid,b-18.f-17.f*q*q,.9f,1.5f,rgb(0xB31E22)%(alpha*(1.f-q*q)),rgb(0x4E0A0D)%(alpha*(1.f-q*q)));
        }
    }
}

// ---------------------------------------------------------------- Controls

// The small mark a key shows while it is under the pointer, or always when it is the main one.
inline void emblem(const Paper& p,F32 x,F32 y,F32 lit,F32 alpha,bool dark)
{
    if(alpha<.02f || !sheet(p))return;
    const auto tint=LLColor4::white%alpha;
    const F32 grow=.55f+.45f*lit;
    if(dark)
    {
        // Dark paint on a dark face: the theme's light comes up behind it.
        Isoline::plain();
        disc(x,y,8.f*grow,8.f*grow,mix(accent(p),p.ink,.25f)%(.62f*alpha),accent(p)%0.f);
        sheet(p);
    }
    switch(p.world)
    {
        case Paper::World::Thorn: stamp(ThornArt::star,x,y,tint,.56f*grow,F_PI_BY_TWO*(1.f-lit));break;
        case Paper::World::Vesper: stamp(VesperArt::grey,x,y,tint,.92f*grow,-.25f*lit);break;
        case Paper::World::Seam: stamp(SeamArt::cross,x,y,tint,.72f*grow);break;
        default: stamp(MurmurArt::feather,x,y,tint,.74f*grow,.9f-.5f*lit);
    }
    Isoline::plain();
}
// The thumb of a slider.
inline bool knob(const Paper& p,F32 x,F32 y,bool across,F32 hot,F32 alpha)
{
    if(!sheet(p))return false;
    const auto tint=LLColor4::white%alpha;
    const F32 grow=1.f+.12f*hot;
    if(p.world==Paper::World::Thorn)
    {
        // The star is set in a bead of iron, so it can be found and held.
        Isoline::plain();
        disc(x,y,6.9f*grow,6.9f*grow,rgb(0x000000)%(.9f*alpha),rgb(0x000000)%(.75f*alpha));
        disc(x,y,6.1f*grow,6.1f*grow,mix(p.rule,p.ink,.10f+.30f*hot)%alpha,mix(p.rule,p.ink,.30f+.40f*hot)%alpha);
        disc(x,y+.4f,5.1f*grow,5.1f*grow,mix(p.raised,p.rule,.35f)%alpha,mix(p.face,rgb(0x000000),.35f)%alpha);
        sheet(p);
    }
    switch(p.world)
    {
        case Paper::World::Thorn: stamp(ThornArt::star,x,y,tint,1.05f*grow,.25f*F_PI*hot);break;
        case Paper::World::Vesper: stamp(VesperArt::star,x,y,tint,.96f*grow,.25f*F_PI*hot);break;
        case Paper::World::Seam: stamp(SeamArt::slider,x,y,tint,.86f*grow,across?F_PI_BY_TWO:0.f);break;
        default: stamp(MurmurArt::bead,x,y,tint,.96f*grow,.25f*F_PI*hot);
    }
    Isoline::plain();
    return true;
}
// A groove worn into the face, filled as far as the thumb.
inline void slider(const Paper& p,const LLRect& box,bool across,F32 from,F32 to,F32 place,F32 size,F32 hot,F32 alpha)
{
    if(p.world==Paper::World::Void)return Hollow::slider(p,box,across,from,to,place,size,hot,alpha);
    if(p.world==Paper::World::Paradox)return Rupture::slider(p,box,across,from,to,place,size,hot,alpha);
    const S32 mid=across?box.getCenterY():box.getCenterX();
    const auto strip=[&](F32 a,F32 b,S32 high,S32 low,const LLColor4& tone)
    {
        const S32 x=ll_round(a),e=ll_round(b);
        if(e>x)gl_rect_2d(across?LLRect(x,mid+high,e,mid+low):LLRect(mid+low,e,mid+high,x),tone%alpha);
    };
    const auto foil=accent(p),black=rgb(0x000000);
    strip(from,to,2,-1,mix(p.face,black,.6f));
    strip(from,to,-1,-2,mix(p.rule,p.ink,.10f));
    strip(from,place,1,-1,mix(mix(foil,p.face,.30f),p.ink,.20f*hot));
    if(!knob(p,across?place:F32(mid)+.5f,across?F32(mid)+.5f:place,across,hot,alpha))
        diamond(across?ll_round(place):mid,across?mid:ll_round(place),ll_round(size),foil%alpha);
}
// A key: a lit rim round a dark face. The main one is a plate of old bone, silver, linen or ash.
inline void key(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 lit,F32 opacity)
{
    if(p.world==Paper::World::Void)return Hollow::key(p,r,solid,focus,down,lit,opacity);
    if(p.world==Paper::World::Paradox)return Rupture::key(p,r,solid,focus,down,lit,opacity);
    if(r.isEmpty() || opacity<=0.f)return;
    const bool contrast=AeloAppearance::tokens.increaseContrast;
    const auto foil=accent(p),black=rgb(0x000000);
    const F32 radius=llmin(nightRadius(p),.35f*llmin(r.getWidth(),r.getHeight()));
    const bool cut=p.world==Paper::World::Thorn;
    const auto fill=[&](const LLRect& box,F32 size,const LLColor4& a,const LLColor4& b)
    {
        if(box.isEmpty())return;
        if(cut)bevel(box,size,a%opacity,b%opacity);
        else AurexaProfileDraw::rounded(box,size,a%opacity,b%opacity);
    };
    const auto rim=focus?foil:solid?mix(p.ink,p.rule,.12f):mix(contrast?p.muted:mix(p.rule,p.ink,.20f),p.ink,.45f*lit);
    const auto heel=focus?mix(foil,black,.25f):solid?mix(p.rule,p.ink,.25f):contrast?p.muted:mix(p.rule,black,.35f-.2f*lit);
    fill(r,radius,rim,heel);
    LLRect face(r);
    face.stretch(focus && llmin(r.getWidth(),r.getHeight())>=16?-2:-1);
    const auto crown=solid?mix(p.ink,p.muted,.18f+.12f*down-.14f*lit):mix(p.raised,p.ink,.075f+.05f*lit);
    const auto foot=solid?mix(p.muted,p.rule,.34f-.20f*lit):mix(mix(p.face,p.raised,.45f),foil,.20f*lit);
    fill(face,llmax(0.f,radius-1.f),mix(crown,solid?foot:mix(p.face,foil,.16f),down),mix(foot,crown,down));
    if(face.getWidth()>12 && face.getHeight()>12)
        gl_rect_2d(face.mLeft+3,face.mTop,face.mRight-3,face.mTop-1,(solid?rgb(0xFFFFFF):p.ink)%(opacity*(solid?.38f:.10f+.12f*lit)*(1.f-down)));
    if(p.world==Paper::World::Seam)
        SeamHardware::teeth(r,focus?1.f:lit,solid?mix(p.rule,black,.4f):p.muted,solid?black:foil,opacity*(solid || focus?.7f:lit*.72f));
    if((solid || lit>.02f) && r.getWidth()>64 && r.getHeight()>17)
        emblem(p,F32(r.mLeft)+10.5f,F32(r.getCenterY()),solid?1.f:lit,opacity*(solid?1.f:lit),!solid);
}
// The row that is pointed at or chosen: a wash that fades across, marked at its beginning.
inline void row(const Paper& p,const LLRect& r,F32 hover,F32 chosen,F32 alpha)
{
    if(p.world==Paper::World::Void)return Hollow::row(p,r,hover,chosen,alpha);
    if(p.world==Paper::World::Paradox)return Rupture::row(p,r,hover,chosen,alpha);
    const F32 lit=llmax(hover,chosen);
    if(r.isEmpty() || lit<.01f)return;
    const F32 l=F32(r.mLeft),e=F32(r.mRight),t=F32(r.mTop),b=F32(r.mBottom);
    const auto foil=accent(p);
    const auto from=mix(p.ink%(.10f*hover),foil%.36f,chosen),to=mix(p.ink%(.03f*hover),foil%.07f,chosen);
    const auto line=mix(p.rule,foil,.45f*chosen);
    Isoline::plain();
    const auto across=[&](F32 high,F32 low,const LLColor4& a,const LLColor4& c)
    {
        gGL.begin(LLRender::TRIANGLES);
        put(l,low,a);put(e,low,c);put(e,high,c);put(l,low,a);put(e,high,c);put(l,high,a);
        gGL.end();
    };
    const auto of=[&](LLColor4 c){c.mV[VALPHA]*=alpha;return c;};
    across(t,b,of(from),of(to));
    across(t,t-1.f,line%(.75f*lit*alpha),line%(.12f*lit*alpha));
    across(b+1.f,b,line%(.75f*lit*alpha),line%(.12f*lit*alpha));
    if(chosen>.01f)gl_rect_2d(r.mLeft,r.mTop,r.mLeft+2,r.mBottom,foil%(chosen*alpha));
}
// A field is cut into the face: dark at its top edge, lit along its foot.
inline void field(const Paper& p,const LLRect& r,F32 focus,F32 alpha)
{
    if(p.world==Paper::World::Void)return Hollow::field(p,r,focus,alpha);
    if(p.world==Paper::World::Paradox)return Rupture::field(p,r,focus,alpha);
    if(r.isEmpty())return;
    const auto black=rgb(0x000000);
    const F32 radius=llmin(nightRadius(p),.35f*r.getHeight());
    const bool cut=p.world==Paper::World::Thorn;
    const auto lip=AeloAppearance::tokens.increaseContrast?p.muted:mix(p.rule,p.ink,.10f);
    const auto line=mix(lip,accent(p),focus),shade=mix(mix(p.rule,black,.35f),accent(p),focus);
    const auto fill=[&](const LLRect& box,F32 size,const LLColor4& a,const LLColor4& b)
    {
        if(box.isEmpty())return;
        if(cut)bevel(box,size,a%alpha,b%alpha);
        else AurexaProfileDraw::rounded(box,size,a%alpha,b%alpha);
    };
    fill(r,radius,shade,line);
    LLRect well(r);well.stretch(-1);
    fill(well,llmax(0.f,radius-1.f),mix(p.face,black,.62f),mix(p.face,p.raised,.30f));
}
}

inline void nightWindow(const Paper& p,const LLRect& r,F32 alpha,bool animate)
{
    if(p.world==Paper::World::Void)return Hollow::window(p,r,alpha,animate);
    if(p.world==Paper::World::Paradox)return Rupture::window(p,r,alpha,animate);
    const F32 t=Isoline::phase(animate && moves(p));
    const bool ornate=r.getWidth()>=150 && r.getHeight()>=90;
    Isoline::plain();
    const auto black=rgb(0x000000);
    const auto rim=mix(p.rule,p.ink,.16f),heel=mix(p.rule,black,.45f);
    Night::shell(p,r,nightRadius(p),p.world==Paper::World::Thorn,ornate?mix(rim,black,.72f):rim,ornate?mix(heel,black,.72f):heel,alpha);
    if(ornate)Night::rails(p,r,alpha,t);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// Menus, tips and notices keep all their room for words: the same body with a plain rim. One that
// matters (heat) is edged in the theme's colour.
inline void nightCard(const Paper& p,const LLRect& r,F32 alpha,F32 heat)
{
    if(p.world==Paper::World::Void)return Hollow::card(p,r,alpha,heat);
    if(p.world==Paper::World::Paradox)return Rupture::card(p,r,alpha,heat);
    Isoline::plain();
    const auto black=rgb(0x000000),foil=accent(p);
    Night::shell(p,r,nightRadius(p),p.world==Paper::World::Thorn,mix(mix(p.rule,p.ink,.28f),foil,.85f*heat),
        mix(mix(p.rule,black,.30f),foil,.45f*heat),alpha);
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// The title band and its divider. The band is a soft wash behind the title; the divider is the theme's own.
inline void nightHeader(const Paper& p,const LLRect& r,S32 header,F32 alpha)
{
    if(p.world==Paper::World::Void)return Hollow::header(p,r,header,alpha);
    if(p.world==Paper::World::Paradox)return Rupture::header(p,r,header,alpha);
    const F32 l=F32(r.mLeft)+5.f,e=F32(r.mRight)-5.f,top=F32(r.mTop)-9.f,y=F32(r.mTop-header);
    if(e-l<40.f || top<=y)return;
    Isoline::plain();
    const auto foil=accent(p),black=rgb(0x000000);
    quad({{{l,top},{e,top},{e,y},{l,y}}},p.raised%0.f,mix(p.raised,foil,.05f)%(.62f*alpha));
    const auto line=[&](F32 from,F32 to,F32 at,const LLColor4& a,const LLColor4& b)
    {
        gGL.begin(LLRender::TRIANGLES);
        put(from,at,a);put(to,at,b);put(to,at+1.f,b);put(from,at,a);put(to,at+1.f,b);put(from,at+1.f,a);
        gGL.end();
    };
    const auto metal=mix(p.rule,p.ink,.30f);
    const F32 mid=.5f*(l+e);
    line(l+3.f,e-3.f,y-1.f,black%(.7f*alpha),black%(.7f*alpha));
    if(p.world==Paper::World::Seam)
    {
        // A running stitch, with one end of raw thread left hanging.
        const auto thread=mix(p.muted,p.rule,.25f)%(.85f*alpha);
        for(F32 x=l+8.f;x+5.f<e-6.f;x+=8.f)quad({{{x,y+.4f},{x+5.f,y+1.f},{x+5.f,y-.1f},{x,y-.7f}}},thread,mix(thread,black,.35f)%(.85f*alpha));
        Night::blade(l+7.f,y,l+4.f,y-9.f,.8f,1.6f,foil%alpha,mix(foil,black,.4f)%alpha);
    }
    else
    {
        line(l+4.f,mid,y,metal%(.15f*alpha),metal%(.95f*alpha));line(mid,e-4.f,y,metal%(.95f*alpha),metal%(.15f*alpha));
        if(p.world==Paper::World::Thorn)
        {
            const auto light=mix(p.muted,p.ink,.4f)%(.9f*alpha),dark=mix(p.rule,black,.3f)%(.9f*alpha);
            const S32 barbs=llmax(1,S32((e-l-30.f)/46.f));
            for(S32 i=0;i<=barbs;++i)
            {
                const F32 x=l+15.f+(e-l-30.f)*i/barbs;
                Night::blade(x,y+.5f,x+3.2f,y+4.6f,1.f,.4f,light,dark);
                Night::blade(x,y+.5f,x-3.2f,y-3.6f,1.f,.4f,light,dark);
            }
        }
        const F32 k=p.world==Paper::World::Murmur?2.f:3.f;
        quad({{{mid,y+k+.5f},{mid+k,y+.5f},{mid,y-k+.5f},{mid-k,y+.5f}}},mix(foil,p.ink,.25f)%alpha,mix(foil,black,.45f)%alpha);
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// ---------------------------------------------------------------- Title bars
// A small living piece of the HUD sits between a window's name and its buttons.
namespace Night
{
// Where a piece this wide hangs: under the crest of the frame when the free span reaches that far.
inline F32 centre(const Scene& s,F32 half)
{
    const F32 mid=.5f*(s.l+s.e);
    return s.e-s.l>2.f*half?llclamp(s.axis,s.l+half,s.e-half):mid;
}

// Thorn: an iron eye on a branch. It follows something slowly, blinks, and opens with the window.
inline void watch(const Scene& s)
{
    using Isoline::Spot;
    if(s.width()<40.f || !sheet(s.p))return;
    const F32 size=llmin(.84f,1.72f*s.half/ThornArt::white.tall,(s.width()-8.f)/ThornArt::white.wide);
    const F32 w=.5f*ThornArt::white.wide*size,h=.5f*ThornArt::white.tall*size,x=centre(s,llmin(.42f*s.width(),w+30.f)),y=s.mid-.4f;
    const F32 born=s.live?ease(s.open/.75f):1.f;
    const F32 lids=s.live?unit((1.f-s.wave(6.f))*60.f)*unit((1.f-s.wave(4.6f,2.f))*60.f)*unit(std::abs(s.rouse-.95f)*9.f):1.f;
    const F32 open=llmax(.05f,born*lids),look=s.live?w*.26f*std::sin(1.6f*s.wave(9.f)+.4f*s.wave(3.f)):0.f;
    const auto tint=LLColor4::white%s.alpha;
    // The branch grows out of both corners of the eye.
    const F32 length=ThornArt::briar.wide*.74f;
    for(const F32 side:{-1.f,1.f})
        if(const F32 reach=(side<0.f?x-s.l:s.e-x)-w+2.f;reach>24.f)
        {
            const F32 k=llmin(1.f,reach/length),grown=s.live?ease(unit((s.open-.10f)/.8f)):1.f;
            stamp(ThornArt::briar,x+side*(w-3.f+.5f*length*k),y-.5f,tint,.74f,0.f,side*k,1.f,{0.f,llmax(.02f,grown)});
        }
    stamp(ThornArt::white,x,y,tint,size,0.f,1.f,open);
    between(ThornArt::iris,x+look,y,size*.90f,x,w,h*open,tint);
    between(ThornArt::pupil,x+look,y,size*.92f,x,w,h*open,tint);
    Isoline::plain();
    const auto iron=rgb(0x15110F)%s.alpha,bone=rgb(0xB9A98C)%s.alpha,dim=rgb(0x5B4F40)%s.alpha;
    for(const F32 side:{1.f,-1.f})
    {
        const auto lid=[&](F32 k,F32 out){return Spot{x+(w+1.5f)*k,y+side*(h*open*(1.f-k*k)+out*(1.f-.6f*k*k))};};
        for(S32 i=-2;i<=2;++i)
        {
            const F32 k=i*.34f;
            const auto root=lid(k,.8f);
            const F32 tall=(side>0.f?4.6f:3.2f)*(1.f-.42f*std::abs(k))*(size/.84f);
            blade(root[0],root[1],root[0]+k*3.4f,root[1]+side*tall,1.1f,0.f,bone,dim);
        }
        Isoline::trace(25,[&](S32 i){return lid((i-12)/12.f,.5f);},[&](S32){return iron;},1.25f);
        Isoline::trace(25,[&](S32 i){return lid((i-12)/12.f,1.5f);},[&](S32 i){return mix(dim,bone,1.f-std::abs(i-12)/12.f)%s.alpha;},.45f);
    }
}

// Vesper: a silver chain hung between two points, and the moth that sleeps on it.
inline void vesperChain(const Scene& s)
{
    using Isoline::Spot;
    if(s.width()<40.f || !sheet(s.p))return;
    const F32 x=centre(s,.34f*s.width()),w=llmin(llmin(x-s.l,s.e-x)-2.f,104.f),size=llmin(.84f,1.66f*s.half/VesperArt::body.tall);
    const F32 sway=s.live?s.wave(6.f):0.f,grown=s.live?ease(s.open/.8f):1.f;
    // She startles when the window comes forward, then settles.
    const F32 fright=s.live?unit(1.f-s.rouse/1.3f):0.f,beat=std::abs(std::sin(24.f*s.rouse))*fright;
    const F32 y=s.mid-.16f*s.half+1.8f*beat;
    const auto tint=LLColor4::white%s.alpha;
    const F32 tile=VesperArt::links.wide*.46f;
    const S32 count=llmax(2,ll_round(2.f*w/tile));
    ribbon(VesperArt::links,F32(count),count*2,VesperArt::links.tall*.23f,1.f,[&](F32 k)
    {
        const F32 u=2.f*k-1.f;
        return Spot{x+w*u*grown,s.mid+s.half*(1.02f*u*u-.34f+.07f*sway*(1.f-u*u))};
    },[&](F32 k){return tint%(s.alpha*unit(5.f*(1.f-std::abs(2.f*k-1.f))));});
    const F32 fold=llmin(.80f,.10f+.09f*(1.f+s.wave(5.f))*(s.live?1.f:.5f)+.70f*beat);
    for(const F32 side:{-1.f,1.f})
    {
        const F32 lift=-side*(.10f+.42f*beat-.05f*sway);
        stamp(VesperArt::hind,x+side*1.1f*size,y+1.5f*size,tint,size*.98f,.6f*lift+side*.30f,-side*(1.f-fold));
    }
    for(const F32 side:{-1.f,1.f})
    {
        const F32 lift=side*(.12f+.42f*beat+.05f*sway);
        stamp(VesperArt::fore,x+side*1.f*size,y+3.8f*size,tint,size,lift,-side*(1.f-fold));
    }
    stamp(VesperArt::body,x,y+4.2f*size,tint,size*.96f,.05f*sway);
    Isoline::plain();
}

// Seam: the zip closes as the window opens, and what lives inside reaches out behind the slider.
inline void seamZipper(const Scene& s)
{
    if(s.width()<40.f || !sheet(s.p))return;
    const F32 space=llmin(s.width()-6.f,212.f),k=llmin(1.f,s.half/11.f);
    const F32 start=s.e-space,end=s.e-13.f*k;
    const F32 closed=s.live?ease(unit((s.open-.04f)/.73f)):1.f;
    const F32 pull=start+(end-start)*closed,y=s.mid;
    const F32 wake=s.live?1.f-ease(unit(s.rouse/1.3f)):0.f;
    const F32 pitch=4.f,half=2.2f*k;
    const S32 count=S32((end-start)/pitch);
    const auto steel=rgb(0x9A948C),dark=rgb(0x26221F),tape=rgb(0x070607);
    Isoline::plain();
    bar(s,start-2.f,end+2.f,y-half-1.5f,y+half+1.5f,tape%s.alpha);
    for(S32 i=0;i<=count;++i)
    {
        const F32 x=start+pitch*i,side=i%2?1.f:-1.f;
        const F32 gap=unit((x-pull)*.045f)*(s.half-half)*.73f,light=unit(1.f-std::abs(x-pull)/18.f);
        const F32 a=y+side*(half+gap),b=y+side*(gap-.75f*half);
        const auto raised=mix(steel,s.p.ink,.7f*light)%s.alpha;
        quad({{{x-1.35f,a},{x+1.35f,a},{x+1.f,b},{x-1.f,b}}},side>0.f?raised:dark%s.alpha,side>0.f?dark%s.alpha:raised);
    }
    sheet(s.p);
    const auto tint=LLColor4::white%s.alpha;
    const F32 length=llmin(150.f,.80f*(pull-start)),phase=s.time*F_TWO_PI/3.f+3.2f*wake;
    if(length>14.f)
        ribbon(SeamArt::barbs,1.f,26,SeamArt::barbs.tall*.33f*k,-1.f,[&](F32 u)
        {
            const F32 loose=u*u*(s.live?1.f:.35f);
            return Isoline::Spot{pull-2.f-length*u*(1.f-.10f*wake),y+1.5f*u+loose*s.half*(.62f+.35f*wake)*std::sin(phase-5.2f*u+.8f)};
        },[&](F32){return tint;});
    stamp(SeamArt::slider,pull+2.5f*k,y,tint,.98f*k,F_PI_BY_TWO+(s.live?.10f*s.wave(3.75f)+.16f*wake*s.wave(.4f):0.f));
    Isoline::plain();
}

// Murmur: ravens on a bare branch. They burst up when the window comes forward and come back to sit.
inline void roost(const Scene& s)
{
    if(s.width()<40.f || !sheet(s.p))return;
    using namespace MurmurArt;
    const F32 size=llmin(.88f,2.f*s.half/bough.tall),wide=llmin(bough.wide*size,s.width()+4.f),k=wide/(bough.wide*size);
    const F32 root=s.e+3.f,y=s.mid-.40f*s.half,grown=s.live?ease(s.open/.7f):1.f;
    const auto tint=LLColor4::white%s.alpha;
    stamp(bough,root,y,tint,size,s.live?.008f*s.wave(7.5f):0.f,-k,1.f,{0.f,llmax(.02f,grown)});
    static constexpr std::array<const Cut*,8> flight{&crow0,&crow1,&crow2,&crow3,&crow4,&crow5,&crow6,&crow7};
    // Where the limb is thick enough to sit on: how far out, how high, how big the bird.
    struct Seat { F32 out,high,size; };
    static constexpr std::array<Seat,3> seats{Seat{.36f,.69f,.86f},Seat{.63f,.73f,.72f},Seat{.16f,.61f,.66f}};
    const S32 birds=wide<70.f?1:wide<105.f?2:3;
    for(S32 i=0;i<birds;++i)
    {
        const Seat& seat=seats[i];
        const F32 x=root-seat.out*wide,top=y+(seat.high-bough.py)*bough.tall*size,face=i==1?-1.f:1.f;
        const F32 q=s.live?(s.rouse-.09f*i)/(1.7f+.25f*i):1.f;
        if(q>0.f && q<1.f)
        {
            // Out, up and round, facing the way it goes.
            const F32 a=F_TWO_PI*q,out=face*(26.f+9.f*i);
            const F32 px=x+out*std::sin(a),py=top+5.f*size+(4.f+2.f*i)*std::sin(F_PI*q)+2.2f*std::sin(2.f*a);
            const F32 heading=out*std::cos(a)>0.f?1.f:-1.f;
            const S32 frame=S32(13.f*s.rouse+3.f*i)&7;
            stamp(*flight[frame],px,py,tint,seat.size*size*1.05f,heading*.22f*std::cos(a),heading);
        }
        else
        {
            const F32 nod=s.live?.05f*s.wave(5.f,2.1f*i)+.10f*std::pow(.5f+.5f*s.wave(4.f,1.3f*i),18.f):0.f;
            stamp(perch,x,top,tint,seat.size*size,-face*nod,face);
        }
    }
    Isoline::plain();
}
}
}
