// SPDX-License-Identifier: LGPL-2.1-only
// Wet paint. What Graffiti draws by hand: dots, bars and stickers with a clean
// edge at any scale, runs of paint, spray, and the lettering on its signs.
// Everything takes real numbers, so slow motion never steps between pixels.
namespace Graffiti
{
using AeloAppearance::rgb;
using SignaturePiece::Cut;
using SignaturePiece::mixed;
using SignaturePiece::unit;
using SignaturePiece::smooth;
using SignaturePiece::chance;
using AurexaProfileDraw::mix;

const auto black=rgb(0x0d0d13),milk=rgb(0xffffff),grey=rgb(0x55555f),lamp=rgb(0xffe14d),alarm=rgb(0xe8112d);
// The crew's six paints. Every creature wears one of them.
const LLColor4 inks[]={rgb(0xff7a1a),rgb(0xff2e93),rgb(0xffe100),rgb(0xa042ff),rgb(0x19d3ea),rgb(0x3f6dff)};
enum : S32 {Orange,Pink,Yellow,Purple,Cyan,Blue};
constexpr S32 Natural=Cyan;
// The dark spots on the chameleon while he wears each of them.
const LLColor4 spots[]={rgb(0xe0230f),rgb(0xb51fd0),rgb(0xff8a00),rgb(0x4b2bea),rgb(0x2f55f0),rgb(0x1787dc)};
// Dark letters on the three bright ones, white on the others.
inline const LLColor4& letters(S32 ink) {return ink==Pink || ink==Purple || ink==Blue?milk:black;}

inline F32 rush(F32 t) {t=1.f-unit(t);return 1.f-t*t*t;}

// Numbers for things that should never look the same twice.
struct Dice
{
    U32 seed=2463534242u;
    F32 operator()(F32 from,F32 to)
    {
        seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
        return from+(to-from)*F32(seed&0xffffff)/16777215.f;
    }
};

// A weight on a spring. It goes past its place and settles.
struct Spring
{
    F32 w=10.f,z=.5f,x=0.f,to=0.f,v=0.f;
    void step(F32 dt,bool motion)
    {
        if(!motion){x=to;v=0.f;return;}
        for(F32 left=dt;left>0.f;left-=.008f)
        {
            const F32 h=llmin(left,.008f);
            v+=(w*w*(to-x)-2.f*z*w*v)*h;x+=v*h;
        }
    }
    void put(F32 at) {x=to=at;v=0.f;}
};

// Plain colour, one draw for as long as one of these lives. Nothing else may be
// drawn meanwhile. Edges fade over one real pixel.
struct Wet
{
    struct Edge {F32 x,y,nx,ny;};
    static constexpr S32 most=64;
    F32 px=1.f;
    Wet()
    {
        px=1.f/llmax(.25f,LLUI::getScaleFactor().mV[VX]);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
    }
    ~Wet() {gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);}
    Wet(const Wet&)=delete;
    Wet& operator=(const Wet&)=delete;

    void fan(const Edge* e,S32 n,F32 cx,F32 cy,const LLColor4& c) const
    {
        const F32 in=-.45f*px,out=.6f*px;
        const LLColor4 none=c%0.f;
        const auto at=[](const Edge& p,F32 d){gGL.vertex2f(p.x+d*p.nx,p.y+d*p.ny);};
        gGL.color4fv(c.mV);
        for(S32 i=0;i<n;++i){gGL.vertex2f(cx,cy);at(e[i],in);at(e[(i+1)%n],in);}
        for(S32 i=0;i<n;++i)
        {
            const Edge &a=e[i],&b=e[(i+1)%n];
            gGL.color4fv(c.mV);at(a,in);gGL.color4fv(none.mV);at(a,out);at(b,out);
            gGL.color4fv(c.mV);at(a,in);gGL.color4fv(none.mV);at(b,out);gGL.color4fv(c.mV);at(b,in);
        }
    }
    S32 sides(F32 r) const {return llclamp(4*S32(1.5f+.62f*std::sqrt(llmax(0.f,r)/px)),8,48);}
    void egg(F32 x,F32 y,F32 rx,F32 ry,const LLColor4& c,F32 turn=0.f) const
    {
        if(rx<=.05f || ry<=.05f || c.mV[3]<.004f)return;
        Edge e[most];
        const S32 n=sides(llmax(rx,ry));
        const F32 o=std::cos(turn),s=std::sin(turn);
        for(S32 i=0;i<n;++i)
        {
            const F32 a=F_TWO_PI*i/n,u=std::cos(a),v=std::sin(a);
            F32 nu=u*ry,nv=v*rx;
            const F32 l=1.f/llmax(.0001f,std::hypot(nu,nv));nu*=l;nv*=l;
            const F32 p=rx*u,q=ry*v;
            e[i]={x+p*o-q*s,y+p*s+q*o,nu*o-nv*s,nu*s+nv*o};
        }
        fan(e,n,x,y,c);
    }
    void disc(F32 x,F32 y,F32 r,const LLColor4& c) const {egg(x,y,r,r,c);}
    // A round-ended bar from a to b.
    void bar(F32 ax,F32 ay,F32 bx,F32 by,F32 r,const LLColor4& c) const
    {
        if(r<=.05f || c.mV[3]<.004f)return;
        const F32 dx=bx-ax,dy=by-ay,l=std::hypot(dx,dy);
        if(l<.02f){disc(ax,ay,r,c);return;}
        Edge e[most];
        const S32 half=sides(r)/2;
        const F32 way=std::atan2(dy,dx);
        S32 n=0;
        for(S32 i=0;i<=half;++i)
        {
            const F32 a=way-F_PI_BY_TWO+F_PI*i/half,u=std::cos(a),v=std::sin(a);
            e[n++]={bx+r*u,by+r*v,u,v};
        }
        for(S32 i=0;i<=half;++i)
        {
            const F32 a=way+F_PI_BY_TWO+F_PI*i/half,u=std::cos(a),v=std::sin(a);
            e[n++]={ax+r*u,ay+r*v,u,v};
        }
        fan(e,n,.5f*(ax+bx),.5f*(ay+by),c);
    }
    // A sheet with round corners, by its middle.
    void sheet(F32 x,F32 y,F32 w,F32 h,F32 r,const LLColor4& c,F32 turn=0.f) const
    {
        if(w<=.1f || h<=.1f || c.mV[3]<.004f)return;
        r=llclamp(r,0.f,.5f*llmin(w,h));
        Edge e[most];
        const S32 quarter=llclamp(sides(r)/4,2,10);
        const F32 o=std::cos(turn),s=std::sin(turn);
        S32 n=0;
        for(S32 k=0;k<4;++k)for(S32 i=0;i<=quarter;++i)
        {
            const F32 a=F_PI_BY_TWO*(k+F32(i)/quarter),u=std::cos(a),v=std::sin(a);
            const F32 p=(k==0 || k==3?.5f*w-r:r-.5f*w)+r*u,q=(k<2?.5f*h-r:r-.5f*h)+r*v;
            e[n++]={x+p*o-q*s,y+p*s+q*o,u*o-v*s,u*s+v*o};
        }
        fan(e,n,x,y,c);
    }
    void box(F32 l,F32 t,F32 r,F32 b,F32 round,const LLColor4& c) const {sheet(.5f*(l+r),.5f*(t+b),r-l,t-b,round,c);}
    // One stretch of a brush: its end is round enough to turn a corner on.
    void stretch(F32 ax,F32 ay,F32 bx,F32 by,F32 r,const LLColor4& c) const
    {
        const F32 l=std::hypot(bx-ax,by-ay);
        gGL.color4fv(c.mV);
        if(l>.02f)
        {
            const LLColor4 none=c%0.f;
            const F32 nx=(ay-by)/l,ny=(bx-ax)/l,in=llmax(.1f,r-.45f*px),out=r+.6f*px;
            const auto at=[&](F32 x,F32 y,F32 d){gGL.vertex2f(x+nx*d,y+ny*d);};
            at(ax,ay,in);at(bx,by,in);at(bx,by,-in);at(ax,ay,in);at(bx,by,-in);at(ax,ay,-in);
            for(F32 k:{1.f,-1.f})
            {
                gGL.color4fv(c.mV);at(ax,ay,k*in);at(bx,by,k*in);gGL.color4fv(none.mV);at(bx,by,k*out);
                gGL.color4fv(c.mV);at(ax,ay,k*in);gGL.color4fv(none.mV);at(bx,by,k*out);at(ax,ay,k*out);
            }
            gGL.color4fv(c.mV);
        }
        const S32 n=r>4.f*px?12:8;
        const F32 d=llmax(.1f,r-.2f*px);
        for(S32 i=0;i<n;++i)
        {
            const F32 a=F_TWO_PI*i/n,b=F_TWO_PI*(i+1)/n;
            gGL.vertex2f(bx,by);gGL.vertex2f(bx+d*std::cos(a),by+d*std::sin(a));gGL.vertex2f(bx+d*std::cos(b),by+d*std::sin(b));
        }
    }
    // A cloud with no edge.
    void haze(F32 x,F32 y,F32 r,const LLColor4& c) const
    {
        const LLColor4 none=c%0.f,half=c%.55f;
        constexpr S32 n=14;
        for(S32 i=0;i<n;++i)
        {
            const F32 a=F_TWO_PI*i/n,b=F_TWO_PI*(i+1)/n,ax=std::cos(a),ay=std::sin(a),bx=std::cos(b),by=std::sin(b),m=.55f*r;
            gGL.color4fv(c.mV);gGL.vertex2f(x,y);gGL.color4fv(half.mV);gGL.vertex2f(x+m*ax,y+m*ay);gGL.vertex2f(x+m*bx,y+m*by);
            gGL.vertex2f(x+m*ax,y+m*ay);gGL.color4fv(none.mV);gGL.vertex2f(x+r*ax,y+r*ay);gGL.vertex2f(x+r*bx,y+r*by);
            gGL.color4fv(half.mV);gGL.vertex2f(x+m*ax,y+m*ay);gGL.color4fv(none.mV);gGL.vertex2f(x+r*bx,y+r*by);gGL.color4fv(half.mV);gGL.vertex2f(x+m*bx,y+m*by);
        }
    }
    // One speck of spray.
    void speck(F32 x,F32 y,F32 d,const LLColor4& c) const
    {
        gGL.color4fv(c.mV);
        const F32 a=.5f*d,b=.87f*d;
        const F32 at[][2]={{d,0.f},{a,b},{-a,b},{-d,0.f},{-a,-b},{a,-b}};
        for(S32 i=1;i<5;++i){gGL.vertex2f(x+at[0][0],y+at[0][1]);gGL.vertex2f(x+at[i][0],y+at[i][1]);gGL.vertex2f(x+at[i+1][0],y+at[i+1][1]);}
    }
    // A run of paint with a fat drop at its end, in its own black line.
    void run(F32 x,F32 y,F32 length,F32 thick,const LLColor4& c,F32 alpha=1.f) const
    {
        const F32 r=.5f*thick;
        bar(x,y,x,y-length,r+1.4f,black%alpha);disc(x,y-length,thick+1.2f,black%alpha);
        bar(x,y,x,y-length,r,c%alpha);disc(x,y-length,thick-.2f,c%alpha);
        if(length>9.f)disc(x-.3f*thick,y-length+.35f*thick,.22f*thick,milk%(.75f*alpha));
    }
    // Paint thrown from the middle: used under signs that are being touched.
    void burst(F32 x,F32 y,F32 r,const LLColor4& c,S32 seed) const
    {
        constexpr S32 arms=11;
        for(S32 pass=0;pass<2;++pass)
        {
            const F32 rim=pass?0.f:1.8f;
            const auto& tone=pass?c:black;
            egg(x,y,.70f*r+rim,.60f*r+rim,tone);
            for(S32 i=0;i<arms;++i)
            {
                const F32 a=F_TWO_PI*(i+.5f*chance(i,seed))/arms,reach=r*(.72f+.42f*chance(i,seed+3)),d=r*(.09f+.09f*chance(i,seed+5));
                bar(x,y,x+reach*std::cos(a),y+.86f*reach*std::sin(a),d+rim,tone);
                disc(x+1.1f*reach*std::cos(a),y+.95f*reach*std::sin(a),1.35f*d+rim,tone);
            }
        }
    }
};

// Three hands: painted signs, plain words and the marker on a name tag.
enum class Hand {Sign,Plain,Pen};
inline const LLFontGL* lettering(Hand hand,F32 size,F32& drawn)
{
    drawn=size>44.f?64.f:size>21.f?36.f:size>17.5f?20.f:16.f;
    const auto* font=LLFontGL::getFont(LLFontDescriptor(hand==Hand::Pen?"AeloInk":"SansSerif",
        drawn>60.f?"AeloDrift64":drawn>30.f?"AeloDrift36":drawn>18.f?"AeloDrift20":"AeloDrift16",
        U8(LLFontGL::FILTER_GLYPHS|(hand==Hand::Sign?LLFontGL::BOLD:LLFontGL::NORMAL))));
    if(!font){font=LLFontGL::getFontSansSerif();drawn=13.33f;}
    return font;
}
// Signs are narrow and tall, like letters cut for a stencil.
inline F32 narrow(Hand hand) {return hand==Hand::Sign?.88f:1.f;}
inline F32 span(const std::string& words,F32 size,Hand hand=Hand::Sign)
{
    F32 drawn=16.f;
    const auto* font=lettering(hand,size,drawn);
    return font->getWidth(words)*size/drawn*narrow(hand)+(hand==Hand::Sign?.05f*size:0.f);
}
// Words around a middle, or from their left. They squeeze a little to fit, then end in dots.
inline void sign(const std::string& words,F32 x,F32 y,F32 size,const LLColor4& ink,F32 room=100000.f,Hand hand=Hand::Sign,
    LLFontGL::HAlign align=LLFontGL::HCENTER,F32 turn=0.f)
{
    if(words.empty() || ink.mV[3]<.005f || room<3.f)return;
    F32 drawn=16.f;
    const auto* font=lettering(hand,size,drawn);
    F32 k=size/drawn,tight=narrow(hand);
    const F32 wide=span(words,size,hand);
    if(wide>room)
    {
        const F32 fit=llmax(.78f,room/wide);
        tight*=llmax(fit,.88f);k*=llmin(1.f,fit/llmax(fit,.88f));
    }
    if(std::abs(turn)<.0004f)
    {
        const auto grid=LLUI::getScaleFactor();
        x=std::round(x*grid.mV[VX])/grid.mV[VX];y=std::round(y*grid.mV[VY])/grid.mV[VY];turn=0.f;
    }
    const F32 tall=hand==Hand::Sign?1.06f:1.f;
    const AurexaProfileDraw::Placed at(x,y,turn*RAD_TO_DEG,k*tight,k*tall);
    const auto line=utf8str_to_wstring(words);
    const S32 most=room>90000.f?S32_MAX:llceil(room/(k*tight))+1;
    // The heavy hand goes over every letter twice.
    const F32 twice=hand==Hand::Sign?.021f*drawn:0.f;
    for(S32 pass=twice>0.f?-1:0;pass<=1;pass+=2)
    {
        font->render(line,0,pass*twice,0.f,ink,align,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,most,nullptr,true);
        if(twice<=0.f)break;
    }
}

// A black sticker with a white rim. Several go out together: first all the
// paper, then all the words.
struct Label
{
    std::string words;
    F32 x=0.f,y=0.f,size=14.f,wide=0.f,turn=0.f;
    LLColor4 paper=black,ink=milk;
    F32 alpha=1.f,tall=0.f;
    AeloIcons::Icon mark=AeloIcons::Icon::Close;
    bool marked=false;
    F32 width() const {return wide>0.f?wide:span(words,size)+.95f*size;}
    F32 height() const {return tall>0.f?tall:size+9.f;}
};
inline void stick(const Wet& wet,const Label& l)
{
    const F32 w=l.width(),h=l.height();
    wet.sheet(l.x+.8f,l.y-2.2f,w+6.f,h+6.f,6.f,LLColor4(0.f,0.f,.01f,.30f*l.alpha),l.turn);
    wet.sheet(l.x,l.y,w+5.f,h+5.f,5.f,milk%l.alpha,l.turn);
    wet.sheet(l.x,l.y,w,h,3.f,l.paper%l.alpha,l.turn);
}
inline void lettered(const Label& l)
{
    const F32 w=l.width();
    if(l.marked)
    {
        const S32 d=ll_round(l.size+3.f);
        const F32 left=l.words.empty()?l.x:l.x-.5f*w+.55f*d+4.f;
        AeloRPDraw::icon(l.mark,centered(ll_round(left),ll_round(l.y),d,d),l.ink%l.alpha);
        if(!l.words.empty())sign(l.words,left+.62f*d+.5f*(w-1.17f*d-8.f),l.y,l.size,l.ink%l.alpha,w-1.2f*d-8.f);
    }
    else sign(l.words,l.x,l.y,l.size,l.ink%l.alpha,w-4.f);
}
inline void stickers(const std::vector<Label>& all)
{
    if(all.empty())return;
    {
        const Wet wet;
        for(const auto& l:all)stick(wet,l);
    }
    for(const auto& l:all)lettered(l);
}
inline void sticker(const Label& one) {{const Wet wet;stick(wet,one);}lettered(one);}

// Little flying things: drops, spray, stars and the odd z.
struct Bits
{
    enum Kind : U8 {Drop,Mist,Star,Doze};
    struct Bit {Kind kind;F32 x,y,vx,vy,g,l,m,r,w,s;LLColor4 c;};
    std::vector<Bit> all;
    Dice dice;
    void add(const Bit& b) {if(all.size()<420)all.push_back(b);}
    void drops(F32 x,F32 y,const LLColor4& c,S32 n,F32 v)
    {
        for(S32 i=0;i<n;++i)
        {
            const F32 a=dice(0.f,F_PI);
            add({Drop,x+dice(-8.f,8.f),y+dice(-6.f,6.f),std::cos(a)*dice(.4f,1.f)*v,std::sin(a)*dice(.5f,1.2f)*v,-620.f,0.f,dice(.5f,1.1f),0.f,0.f,dice(.5f,1.2f),c});
        }
    }
    void mist(F32 x,F32 y,const LLColor4& c,S32 n,F32 dx,F32 dy,F32 loose=26.f)
    {
        for(S32 i=0;i<n;++i)
            add({Mist,x+dice(-8.f,8.f),y+dice(-6.f,6.f),dx+dice(-loose,loose),dy+dice(-loose,loose),0.f,0.f,dice(.3f,.8f),0.f,dice(-7.f,7.f),dice(.8f,2.4f),c});
    }
    void stars(F32 x,F32 y,S32 n,F32 v)
    {
        for(S32 i=0;i<n;++i)
        {
            const F32 a=dice(0.f,F_TWO_PI);
            add({Star,x,y,std::cos(a)*v,std::sin(a)*v,0.f,0.f,.5f,dice(0.f,6.f),dice(-7.f,7.f),dice(.8f,1.25f),milk});
        }
    }
    void doze(F32 x,F32 y,const LLColor4& c) {add({Doze,x,y,12.f,24.f,0.f,0.f,2.2f,0.f,0.f,dice(.8f,1.25f),c});}
    void step(F32 dt)
    {
        for(auto& b:all){b.l+=dt;b.vy+=b.g*dt;b.x+=b.vx*dt;b.y+=b.vy*dt;b.r+=b.w*dt;}
        std::erase_if(all,[](const Bit& b){return b.l>=b.m;});
    }
    void draw(F32 k) const
    {
        if(all.empty())return;
        {
            const Wet wet;
            for(const auto& b:all)
            {
                const F32 left=b.m-b.l,a=llmin(1.f,4.f*left),s=b.s*k;
                if(b.kind==Drop)
                {
                    wet.disc(b.x,b.y,5.f*s,black%a);wet.disc(b.x,b.y,3.7f*s,b.c%a);
                    wet.speck(b.x-1.2f*s,b.y+1.3f*s,1.f*s,milk%(.85f*a));
                }
                else if(b.kind==Mist)
                {
                    const F32 q=1.f-b.l/b.m,r=(5.f+b.l*34.f)*s;
                    wet.haze(b.x,b.y,.85f*r,b.c%(.22f*q*a));
                    for(S32 i=0;i<9;++i)
                    {
                        const F32 turn=2.4f*i+b.w,spread=i*.37f+.1f*b.w+2.f,d=r*(spread-std::floor(spread));
                        wet.speck(b.x+std::cos(turn)*d,b.y+std::sin(turn)*d,(.55f+.32f*(i%3))*s,b.c%(q*a));
                    }
                }
                else if(b.kind==Star)
                {
                    const F32 q=1.f-b.l/b.m;
                    const LLColor4 c=b.c%a;
                    gGL.color4fv(c.mV);
                    for(S32 i=0;i<4;++i)
                    {
                        const F32 at=b.r+F_PI_BY_TWO*i,o=std::cos(at),n=std::sin(at),tip=7.f*q*s,in=1.7f*q*s;
                        gGL.vertex2f(b.x+tip*o,b.y+tip*n);gGL.vertex2f(b.x-in*n,b.y+in*o);gGL.vertex2f(b.x+in*n,b.y-in*o);
                    }
                }
            }
        }
        for(const auto& b:all)if(b.kind==Doze)
        {
            const F32 a=llmin(.9f,4.f*(b.m-b.l)),x=b.x+5.f*k*std::sin(3.f*b.l);
            sign("z",x+k,b.y-k,17.f*b.s*k,black%(.75f*a),100000.f,Hand::Sign,LLFontGL::HCENTER,.001f);
            sign("z",x,b.y,17.f*b.s*k,b.c%a,100000.f,Hand::Sign,LLFontGL::HCENTER,.001f);
        }
    }
};
}
