// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
// Included after SignatureAtlas. Murmur, Thorn, Vesper and Seam are built from
// painted pieces of iron, bone, feather and cloth. A piece turns on its own
// point, bends as one soft picture, throws a shadow of its own shape and glows
// along its own outline. Everything here takes real numbers, so slow motion
// never steps from one pixel to the next.
namespace SignaturePiece
{
// Where a piece lies on its sheet, the point it turns on (from the left, from
// the bottom), then its soft outline and how far that reaches past the piece.
struct Cut {S32 x,y,w,h;F32 px,py;S32 sx,sy,sw,sh;F32 pad;};
// Where that point goes, how wide the piece is, its turn, and how it is squashed.
struct Pose {F32 x,y,wide,turn=0.f,sx=1.f,sy=1.f;};
using Colour=LLColor4;

inline F32 unit(F32 v) {return llclamp(v,0.f,1.f);}
inline F32 mixed(F32 a,F32 b,F32 t) {return a+(b-a)*t;}
inline F32 smooth(F32 v) {v=unit(v);return v*v*(3.f-2.f*v);}
// Down onto its place with weight: past it once, back, and still.
inline F32 land(F32 t)
{
    if(t<=0.f)return 0.f;
    if(t>=1.f)return 1.f;
    return 1.f-std::exp(-5.6f*t)*std::cos(9.2f*t)*(1.f-t*t*t);
}
// The same number for the same step, so nothing idle repeats on a beat.
inline F32 chance(S32 i,S32 k=0)
{
    const F32 v=std::sin(F32(i)*12.9898f+F32(k)*78.233f)*43758.547f;
    return v-std::floor(v);
}
// Slow air: three waves that never line up.
inline F32 drift(F32 t,F32 seed) {return .52f*std::sin(t+seed)+.31f*std::sin(1.71f*t+2.3f*seed)+.17f*std::sin(2.93f*t+4.1f*seed);}

inline LLVector2 spot(const Cut& c,const Pose& p,F32 u,F32 v)
{
    const F32 k=p.wide/c.w,a=(u-c.px)*c.w*k*p.sx,b=(v-c.py)*c.h*k*p.sy,s=std::sin(p.turn),o=std::cos(p.turn);
    return LLVector2(p.x+a*o-b*s,p.y+a*s+b*o);
}
// Some place on a piece, counted in the piece's own pixels from its top left.
inline LLVector2 spotAt(const Cut& c,const Pose& p,F32 x,F32 y) {return spot(c,p,x/c.w,1.f-y/c.h);}

// While one lives, what is drawn adds light instead of covering.
struct Bright
{
    Bright() {gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);}
    ~Bright() {gGL.setSceneBlendType(LLRender::BT_ALPHA);}
};
// Part of the sheet on a grid of knots, each at place(u,v).
template<class Place> void paint(SignatureAtlas& art,S32 x,S32 y,S32 w,S32 h,S32 cols,S32 rows,const Colour& tint,const Place& place)
{
    art.weave(cols,rows,tint,place,[&](F32 u,F32 v,const LLVector2&){return LLVector2(x+.5f+(w-1)*u,y+.5f+(h-1)*(1.f-v));});
}
inline void put(SignatureAtlas& art,const Cut& c,const Pose& p,const Colour& tint)
{
    paint(art,c.x,c.y,c.w,c.h,1,1,tint,[&](F32 u,F32 v){return spot(c,p,u,v);});
}
// move() shifts each knot, in the piece's own frame, before it is turned and placed.
template<class Move> void warp(SignatureAtlas& art,const Cut& c,const Pose& p,S32 cols,S32 rows,const Colour& tint,const Move& move)
{
    const F32 k=p.wide/c.w,s=std::sin(p.turn),o=std::cos(p.turn);
    paint(art,c.x,c.y,c.w,c.h,cols,rows,tint,[&](F32 u,F32 v)
    {
        F32 a=(u-c.px)*c.w*k*p.sx,b=(v-c.py)*c.h*k*p.sy;
        move(u,v,a,b);
        return LLVector2(p.x+a*o-b*s,p.y+a*s+b*o);
    });
}
inline void outline(SignatureAtlas& art,const Cut& c,const Pose& p,const Colour& tint)
{
    if(c.sw<1 || tint.mV[3]<.004f)return;
    const F32 du=c.pad/c.w,dv=c.pad/c.h;
    paint(art,c.sx,c.sy,c.sw,c.sh,1,1,tint,[&](F32 u,F32 v){return spot(c,p,u*(1.f+2.f*du)-du,v*(1.f+2.f*dv)-dv);});
}
inline void shadow(SignatureAtlas& art,const Cut& c,Pose p,F32 strength,F32 drop)
{
    p.x+=.3f*drop;p.y-=drop;
    outline(art,c,p,Colour(0.f,0.f,.005f,strength));
}
// Light along the outline, and the painting itself brighter.
inline void glow(SignatureAtlas& art,const Cut& c,const Pose& p,const Colour& tint) {if(tint.mV[3]>.004f){Bright on;outline(art,c,p,tint);}}
inline void lift(SignatureAtlas& art,const Cut& c,const Pose& p,const Colour& tint) {if(tint.mV[3]>.004f){Bright on;put(art,c,p,tint);}}
// A narrow light that crosses the painting and keeps to its outline.
inline void gleam(SignatureAtlas& art,const Cut& c,const Pose& p,F32 at,F32 strength,F32 wide=.12f)
{
    if(at<-2.f*wide || at>1.f+2.f*wide || strength<.004f)return;
    Bright on;
    art.bend(c.x,c.y,c.w,c.h,24,3,LLColor4::white,[&](F32 u,F32 v){return spot(c,p,u,v);},[&](F32 u,F32 v)
    {
        const F32 d=(u-at)/wide-1.2f*(v-.5f),f=llmax(0.f,1.f-d*d);
        return strength*f*f;
    });
}

// A frame keeps its corners and ornaments while the lengths between them grow.
// u and v are the borders between its parts in the piece's pixels, from the
// left and from the top: fixed, growing, fixed, growing, fixed. k is the size
// of one of those pixels.
template<std::size_t N,std::size_t M> void frame(SignatureAtlas& art,const Cut& c,F32 left,F32 top,F32 right,F32 bottom,
    const std::array<S32,N>& u,const std::array<S32,M>& v,F32 k,const Colour& tint)
{
    const auto spread=[k](const auto& cut,F32 from,F32 to,auto& out)
    {
        F32 fixed=0.f,loose=0.f;
        for(std::size_t i=0;i+1<cut.size();++i)(i%2?loose:fixed)+=F32(cut[i+1]-cut[i]);
        const F32 span=std::abs(to-from),keep=llmin(k,span/llmax(1.f,fixed)),grow=llmax(0.f,span-fixed*keep)/llmax(1.f,loose);
        const F32 way=to<from?-1.f:1.f;
        out[0]=from;
        for(std::size_t i=0;i+1<cut.size();++i)out[i+1]=out[i]+way*(cut[i+1]-cut[i])*(i%2?grow:keep);
    };
    std::array<F32,N> x{};std::array<F32,M> y{};
    spread(u,left,right,x);spread(v,top,bottom,y);
    // One sheet with a knot at every border. Its parts share their edges, so
    // no hairline ever opens between them.
    art.weave(S32(N)-1,S32(M)-1,tint,[&](F32 p,F32 q)
    {
        return LLVector2(x[ll_round(p*(N-1))],y[M-1-ll_round(q*(M-1))]);
    },[&](F32 p,F32 q,const LLVector2&)
    {
        return LLVector2(c.x+llclamp(F32(u[ll_round(p*(N-1))]),.5f,c.w-.5f),c.y+llclamp(F32(v[M-1-ll_round(q*(M-1))]),.5f,c.h-.5f));
    });
}

// A long slip that hangs by its top edge. Its two ends keep their shape, open
// lets it fall from folded up (0) to flat (1).
inline void slip(SignatureAtlas& art,const Cut& c,S32 end,F32 x,F32 top,F32 wide,F32 tall,F32 turn,F32 open,const Colour& tint)
{
    if(tint.mV[3]<.004f)return;
    const F32 k=tall/c.h,keep=llmin(end*k,.5f*wide),o=std::cos(turn),s=std::sin(turn);
    const F32 across[]={-.5f*wide,-.5f*wide+keep,.5f*wide-keep,.5f*wide},from[]={.5f,F32(end),F32(c.w-end),c.w-.5f};
    art.weave(3,1,tint,[&](F32 u,F32 v)
    {
        const F32 a=across[ll_round(3.f*u)],b=(v-1.f)*tall*open;
        return LLVector2(x+a*o-b*s,top+a*s+b*o);
    },[&](F32 u,F32 v,const LLVector2&){return LLVector2(c.x+from[ll_round(3.f*u)],c.y+.5f+(c.h-1)*(1.f-v));});
}
// Its shade, or a light behind it.
inline void slipShade(SignatureAtlas& art,const Cut& c,F32 x,F32 top,F32 wide,F32 tall,F32 turn,const Colour& tint)
{
    if(c.sw<1 || tint.mV[3]<.004f)return;
    const F32 e=c.pad*tall/c.h,o=std::cos(turn),s=std::sin(turn);
    paint(art,c.sx,c.sy,c.sw,c.sh,1,1,tint,[&](F32 u,F32 v)
    {
        const F32 a=(u-.5f)*(wide+2.f*e),b=(v-1.f)*(tall+2.f*e)+e;
        return LLVector2(x+a*o-b*s,top+a*s+b*o);
    });
}

// Something long laid along a curve: a briar, an arm, a branch. way(t) gives
// the middle for t from 0 to 1, thick(t) how wide it is there. Only the part up
// to grown is out, and it always keeps its tip.
template<class Way,class Thick> void along(SignatureAtlas& art,const Cut& c,S32 cols,const Colour& tint,F32 grown,bool flip,const Way& way,const Thick& thick)
{
    if(grown<.01f)return;
    paint(art,c.x,c.y,c.w,c.h,cols,2,tint,[&](F32 u,F32 v)
    {
        const F32 t=u*grown,h=.004f;
        const LLVector2 at=way(t),a=way(llmax(0.f,t-h)),b=way(llmin(1.f,t+h));
        LLVector2 n(a.mV[VY]-b.mV[VY],b.mV[VX]-a.mV[VX]);
        n.normalize();
        const F32 w=(flip?.5f-v:v-.5f)*thick(u);
        return LLVector2(at.mV[VX]+n.mV[VX]*w,at.mV[VY]+n.mV[VY]*w);
    });
}
// Links hung between two places, sagging by its own weight. The painting is a
// few links that repeat.
inline LLVector2 hung(const LLVector2& a,const LLVector2& b,F32 sag,F32 t)
{
    return LLVector2(mixed(a.mV[VX],b.mV[VX],t),mixed(a.mV[VY],b.mV[VY],t)-4.f*sag*t*(1.f-t));
}
inline void chain(SignatureAtlas& art,const Cut& c,const LLVector2& a,const LLVector2& b,F32 sag,F32 thick,const Colour& tint)
{
    F32 length=0.f;
    LLVector2 last=a;
    for(S32 i=1;i<=12;++i)
    {
        const LLVector2 at=hung(a,b,sag,i/12.f);
        length+=std::hypot(at.mV[VX]-last.mV[VX],at.mV[VY]-last.mV[VY]);last=at;
    }
    const S32 count=llclamp(ll_round(length/llmax(1.f,thick*c.w/c.h)),1,40);
    for(S32 i=0;i<count;++i)paint(art,c.x,c.y,c.w,c.h,3,1,tint,[&](F32 u,F32 v)
    {
        const F32 t=(i+u)/count,h=.01f;
        const LLVector2 at=hung(a,b,sag,t),p=hung(a,b,sag,t-h),q=hung(a,b,sag,t+h);
        LLVector2 n(p.mV[VY]-q.mV[VY],q.mV[VX]-p.mV[VX]);
        n.normalize();
        return LLVector2(at.mV[VX]+n.mV[VX]*(v-.5f)*thick,at.mV[VY]+n.mV[VY]*(v-.5f)*thick);
    });
}
// The round painting of an eye behind its lids. low(x) and high(x) are the
// lids for x from the middle of the opening, as places on the screen.
template<class Low,class High> void behind(SignatureAtlas& art,const Cut& c,F32 x,F32 y,F32 wide,const Colour& tint,const Low& low,const High& high,S32 cols=16)
{
    const F32 r=.5f*wide,k=c.w/wide;
    art.weave(cols,1,tint,[&](F32 u,F32 v)
    {
        const F32 a=x+(2.f*u-1.f)*r,h=r*std::sqrt(llmax(0.f,1.f-(2.f*u-1.f)*(2.f*u-1.f)));
        const F32 b=llclamp(low(a),y-h,y+h),t=llclamp(high(a),b,y+h);
        return LLVector2(a,mixed(b,t,v));
    },[&](F32,F32,const LLVector2& at)
    {
        return LLVector2(c.x+llclamp((at.mV[VX]-x)*k+.5f*c.w,.5f,c.w-.5f),c.y+llclamp((y-at.mV[VY])*k+.5f*c.h,.5f,c.h-.5f));
    });
}
// Words on stone, cloth and paper. Each letter has a dark cast, and a line that
// lies straight stays on whole pixels.
enum class Face {Plain,Bold,Serif,Gothic,Mono};
inline const LLFontGL* type(Face face,F32 px,F32& drawn)
{
    drawn=face==Face::Gothic?(px>24.f?36.f:20.f):16.f;
    const char* family=face==Face::Serif?"AurexaCafe":face==Face::Gothic?"AurexaGothic":face==Face::Mono?"Monospace":"SansSerif";
    return LLFontGL::getFont(LLFontDescriptor(family,drawn>30.f?"AeloDrift36":drawn>18.f?"AeloDrift20":"AeloDrift16",
        U8(LLFontGL::FILTER_GLYPHS|(face==Face::Bold?LLFontGL::BOLD:LLFontGL::NORMAL))));
}
inline F32 measure(const std::string& words,F32 px,Face face)
{
    F32 drawn=16.f;
    const auto* font=type(face,px,drawn);
    return font?font->getWidth(words)*px/drawn:.56f*px*words.size();
}
// The size at which words fit, but never below the least part of it.
inline F32 fitted(const std::string& words,F32 px,Face face,F32 width,F32 least=.8f)
{
    return px*llclamp(width/llmax(1.f,measure(words,px,face)),least,1.f);
}
inline void write(const std::string& words,F32 x,F32 y,F32 width,F32 px,const Colour& color,Face face=Face::Plain,
    LLFontGL::HAlign align=LLFontGL::HCENTER,F32 turn=0.f)
{
    if(width<2.f || words.empty() || color.mV[3]<.005f)return;
    F32 drawn=16.f;
    const auto* font=type(face,px,drawn);
    if(!font){font=LLFontGL::getFontSansSerif();drawn=13.33f;}
    const F32 k=px/drawn;
    if(std::abs(turn)<.0004f)
    {
        const auto grid=LLUI::getScaleFactor();
        x=std::round(x*grid.mV[VX])/grid.mV[VX];y=std::round(y*grid.mV[VY])/grid.mV[VY];turn=0.f;
    }
    const AurexaProfileDraw::Placed at(x,y,turn*RAD_TO_DEG,k,k);
    const auto line=utf8str_to_wstring(words);
    const S32 room=llceil(width/k);
    if(face!=Face::Plain)print(line,0,-llmax(1,ll_round(1.f/k)),Colour(.02f,.016f,.024f,.9f*color.mV[3]),room,1.f,align,font,true);
    print(line,0,0,color,room,1.f,align,font,true);
}
// A soft dark stain under words that lie on nothing else, so a bright world
// never takes them. wide and tall are the words themselves.
inline void stain(F32 x,F32 y,F32 wide,F32 tall,F32 turn,F32 strength)
{
    if(strength<.01f || wide<1.f)return;
    const auto& ring=AurexaProfileDraw::unitCircle();
    constexpr S32 stride=AurexaProfileDraw::circleSegments/32;
    const F32 o=std::cos(turn),s=std::sin(turn);
    const auto at=[&](S32 i,F32 reach,F32 dark)
    {
        const F32 a=ring[i].mV[VX]*reach*tall+(ring[i].mV[VX]>.001f?.5f:-.5f)*wide,b=ring[i].mV[VY]*reach*tall;
        gGL.color4fv(Colour(.014f,.011f,.016f,strength*dark).mV);
        gGL.vertex2f(x+a*o-b*s,y+a*s+b*o);
    };
    // Dark as far as the letters go, then away in a curve.
    static constexpr F32 reach[]={0.f,.48f,.70f,.94f,1.26f},dark[]={1.f,1.f,.62f,.24f,0.f};
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<AurexaProfileDraw::circleSegments;i+=stride)for(S32 r=0;r<4;++r)
    {
        at(i,reach[r],dark[r]);at(i,reach[r+1],dark[r+1]);at(i+stride,reach[r+1],dark[r+1]);
        at(i,reach[r],dark[r]);at(i+stride,reach[r+1],dark[r+1]);at(i+stride,reach[r],dark[r]);
    }
    gGL.end();
}
// Many small lights in a single draw: dust, embers, sparks. Nothing else may
// be drawn while one of these lives.
struct Motes
{
    Motes()
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
        gGL.begin(LLRender::TRIANGLES);
    }
    ~Motes()
    {
        gGL.end();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
    void add(F32 x,F32 y,F32 r,const Colour& tint,F32 stretch=1.f,F32 turn=0.f) const
    {
        if(tint.mV[3]<.01f || r<.2f)return;
        const F32 c=std::cos(turn),s=std::sin(turn);
        constexpr F32 rim[][2]={{1.f,0.f},{.5f,.866f},{-.5f,.866f},{-1.f,0.f},{-.5f,-.866f},{.5f,-.866f}};
        for(S32 i=0;i<6;++i)
        {
            gGL.color4fv(tint.mV);gGL.vertex2f(x,y);
            gGL.color4f(tint.mV[0],tint.mV[1],tint.mV[2],0.f);
            for(const auto* p:{rim[i],rim[(i+1)%6]})
            {
                const F32 a=r*stretch*p[0],b=r*p[1];
                gGL.vertex2f(x+a*c-b*s,y+a*s+b*c);
            }
        }
    }
};
// A weight on a thread. It swings from its own momentum and settles.
struct Swing
{
    F32 turn=0.f,speed=0.f;
    void step(F32 rest,F32 dt,bool motion,F32 stiff=46.f,F32 drag=2.2f)
    {
        if(!motion){turn=rest;speed=0.f;return;}
        for(F32 left=llmin(dt,.1f);left>0.f;left-=.006f)
        {
            const F32 h=llmin(left,.006f);
            speed+=((rest-turn)*stiff-speed*drag)*h;turn+=speed*h;
        }
    }
    void push(F32 by) {speed=llclamp(speed+by,-6.f,6.f);}
};
}

// How large the four are drawn. One unit of their plan is one unit of the
// interface, so Windows scale and the interface size reach them as they reach
// every other theme. A small window shrinks them until they fit, and the
// resident's own size, in percent, goes on top of that.
namespace SignatureSize
{
constexpr S32 Least=60,Usual=100,Most=150;
inline S32 wanted()
{
    static LLCachedControl<S32> percent(gSavedSettings,"AeloSignatureScale",Usual);
    return llclamp(S32(percent),Least,Most);
}
inline void want(S32 percent)
{
    percent=llclamp(percent,Least,Most);
    if(percent!=wanted())gSavedSettings.setS32("AeloSignatureScale",percent);
}
// A theme at 100%, what the window has room for, and the smallest that can
// still be read. It never grows past the room.
struct Fit
{
    F32 usual=1.f,room=1.f,floor=.5f;
    F32 now() const {return llclamp(.01f*wanted()*usual,llmin(floor,usual),llmax(usual,room));}
    // The smallest and the largest that still change something in this window.
    S32 least() const {return llclamp(S32(std::ceil(100.f*floor/usual-.01f)),Least,Usual);}
    S32 most() const {return llclamp(S32(100.f*room/usual),Usual,Most);}
    S32 shown() const {return llclamp(wanted(),least(),most());}
};
inline F32 room(S32 w,S32 h) {return llmin(w/1280.f,h/720.f);}
inline Fit fit(S32 w,S32 h,F32 floor) {return {llclamp(room(w,h),floor,1.f),room(w,h),floor};}

// The line in their settings that says how large. The theme follows the hand
// at once. The sheet around the line keeps still until the hand is gone, and
// only then comes to the new size.
struct Line
{
    Fit fit;
    F32 sheet=1.f,from=0.f,to=1.f;
    F64 busy=0.;
    bool turned=false;
    void step(const Fit& here,bool open,bool held,bool resting,F64 now,F32 dt,bool motion)
    {
        const bool moved=here.usual!=fit.usual || here.room!=fit.room;
        const F32 goal=here.now();
        fit=here;
        // A wheel that still rests on the line may turn again.
        turned=turned && resting;
        if(held || turned)busy=llmax(busy,now+.25);
        if(!open || moved)sheet=goal;
        else if(now>=busy)
        {
            sheet+=(goal-sheet)*(motion?1.f-std::exp(-dt*9.f):1.f);
            if(std::abs(goal-sheet)<.002f)sheet=goal;
        }
    }
    // Where on its row the line runs, and how far along it the handle is.
    void run(F32 left,F32 right) {from=left;to=llmax(left+1.f,right);}
    F32 share() const {return SignaturePiece::unit(F32(fit.shown()-fit.least())/llmax(1,fit.most()-fit.least()));}
    F32 handle() const {return SignaturePiece::mixed(from,to,share());}
    bool over(S32 x) const {return x>=from-14.f;}
    void slide(S32 x) const
    {
        const S32 at=fit.least()+ll_round((fit.most()-fit.least())*SignaturePiece::unit((x-from)/(to-from)));
        want(std::abs(at-Usual)<3?Usual:at);
    }
    // A notch of the wheel or an arrow key goes to the next five.
    void nudge(S32 steps,F64 now)
    {
        const S32 at=fit.shown();
        want(llclamp(5*((steps<0?at+4:at)/5+steps),fit.least(),fit.most()));
        turned=true;busy=now+1.1;
    }
    void reset(F64 now) {want(Usual);turned=true;busy=now+1.1;}
    std::string words() const {return llformat("%d%%",fit.shown());}
};
constexpr const char* about="Size · Drag, scroll or use the arrow keys · Right-click for 100%";
}
