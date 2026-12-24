// SPDX-License-Identifier: LGPL-2.1-only
// What moves on the switchboard: weights on springs, and the braided cords
// that hang between a plug and the hole it came out of. Lengths are units of
// the interface and y goes up.
namespace Switchboard
{
using SignaturePiece::Cut;
using SignaturePiece::mixed;
using SignaturePiece::smooth;
using SignaturePiece::unit;

// A weight on a spring. It goes past its place and settles.
struct Spring
{
    F32 w=10.f,z=.5f,x=0.f,to=0.f,v=0.f;
    F32 step(F32 dt,bool motion)
    {
        if(!motion){x=to;v=0.f;return x;}
        for(F32 left=dt;left>0.f;left-=.008f)
        {
            const F32 h=llmin(left,.008f);
            v+=(w*w*(to-x)-2.f*z*w*v)*h;x+=v*h;
        }
        if(std::abs(to-x)<.0004f && std::abs(v)<.004f){x=to;v=0.f;}
        return x;
    }
    void put(F32 at) {x=to=at;v=0.f;}
};

// A cord as a smooth line: its places, the way across it, and how far along each one is.
struct Path
{
    static constexpr S32 most=73;
    struct Spot {F32 x=0.f,y=0.f,nx=0.f,ny=0.f,s=0.f;};
    std::array<Spot,most> at{};
    S32 count=0;
    F32 length() const {return count?at[count-1].s:0.f;}
    void add(F32 x,F32 y)
    {
        if(count>=most)return;
        auto& p=at[count];
        p.x=x;p.y=y;p.s=count?at[count-1].s+std::hypot(x-at[count-1].x,y-at[count-1].y):0.f;
        ++count;
    }
    void finish()
    {
        for(S32 i=0;i<count;++i)
        {
            const auto &a=at[llmax(0,i-1)],&b=at[llmin(count-1,i+1)];
            const F32 dx=b.x-a.x,dy=b.y-a.y,l=llmax(.001f,std::hypot(dx,dy));
            at[i].nx=-dy/l;at[i].ny=dx/l;
        }
    }
    Spot along(F32 s) const
    {
        S32 low=0,high=count-1;
        while(high-low>1){const S32 mid=(low+high)/2;(at[mid].s<=s?low:high)=mid;}
        const auto &a=at[low],&b=at[high];
        const F32 t=unit((s-a.s)/llmax(.0001f,b.s-a.s));
        return {mixed(a.x,b.x,t),mixed(a.y,b.y,t),mixed(a.nx,b.nx,t),mixed(a.ny,b.ny,t),s};
    }
};

// Weights on a line. Always the same small steps in time, so it hangs and
// swings alike at any frame rate, and it costs nothing once it is still.
struct Cord
{
    static constexpr S32 Links=18;
    static constexpr F32 Beat=1.f/180.f;
    struct Node {F32 x=0.f,y=0.f,px=0.f,py=0.f;};
    std::array<Node,Links+1> n{};
    std::array<F32,4> ends{};
    F32 wait=0.f,size=0.f;
    bool out=false,still=false;

    void drop() {out=still=false;wait=0.f;}
    void lay()
    {
        for(S32 i=0;i<=Links;++i)
        {
            const F32 u=F32(i)/Links;
            auto& p=n[i];
            p.x=p.px=mixed(ends[0],ends[2],u);p.y=p.py=mixed(ends[1],ends[3],u);
        }
    }
    void pin()
    {
        n[0].x=ends[0];n[0].y=ends[1];n[Links].x=ends[2];n[Links].y=ends[3];
    }
    // One beat. Says how fast the quickest weight still is.
    F32 beat(F32 keep)
    {
        const F32 k=size,link=(std::hypot(ends[0]-ends[2],ends[1]-ends[3])*1.035f+9.f*k)/Links;
        for(S32 i=1;i<Links;++i)
        {
            auto& p=n[i];
            const F32 vx=(p.x-p.px)*keep,vy=(p.y-p.py)*keep;
            p.px=p.x;p.py=p.y;p.x+=vx;p.y+=vy-1500.f*k*Beat*Beat;
        }
        for(S32 round=0;round<14;++round)
        {
            pin();
            for(S32 i=0;i<Links;++i)
            {
                auto &a=n[i],&b=n[i+1];
                const F32 dx=b.x-a.x,dy=b.y-a.y,l=llmax(.0001f,std::hypot(dx,dy));
                if(l<=link && round>3)continue;
                const F32 e=(l-link)/l*.5f;
                a.x+=dx*e;a.y+=dy*e;b.x-=dx*e;b.y-=dy*e;
            }
        }
        pin();
        F32 fast=0.f;
        for(S32 i=1;i<Links;++i)fast=llmax(fast,std::abs(n[i].x-n[i].px)+std::abs(n[i].y-n[i].py));
        return fast;
    }
    void step(F32 dt,F32 ax,F32 ay,F32 bx,F32 by,F32 k,bool motion)
    {
        const std::array<F32,4> now{ax,ay,bx,by};
        const bool fresh=!out || size!=k;
        if(fresh || now!=ends)still=false;
        ends=now;size=k;out=true;
        if(fresh)lay();
        if(still)return;
        if(!motion)
        {
            lay();
            for(S32 i=0;i<150;++i)beat(.9f);
            for(auto& p:n){p.px=p.x;p.py=p.y;}
            still=true;return;
        }
        wait=llmin(wait+dt,.1f);
        F32 fast=1.f;
        while(wait>=Beat){wait-=Beat;fast=beat(.988f);}
        pin();
        still=fast<.012f*k;
    }
    void kick(F32 v)
    {
        if(!out)return;
        still=false;
        for(S32 i=2;i<Links-1;++i)
        {
            const F32 w=std::sin(F_PI*i/Links);
            n[i].px-=v*w;n[i].py+=.6f*std::abs(v)*w;
        }
    }
    Path path(S32 last=Links) const
    {
        Path p;
        for(S32 i=0;i<last;++i)
        {
            const auto &a=n[llmax(0,i-1)],&b=n[i],&c=n[i+1],&d=n[llmin(Links,i+2)];
            for(S32 j=0;j<4;++j)
            {
                const F32 t=.25f*j,u=t*t,v=u*t;
                const auto blend=[&](F32 a,F32 b,F32 c,F32 d){return .5f*(2.f*b+(c-a)*t+(2.f*a-5.f*b+4.f*c-d)*u+(3.f*b-a-3.f*c+d)*v);};
                p.add(blend(a.x,b.x,c.x,d.x),blend(a.y,b.y,c.y,d.y));
            }
        }
        p.add(n[last].x,n[last].y);
        p.finish();
        return p;
    }
};

// The painted braid along a path. The painting is one length that follows itself.
inline void braid(SignatureAtlas& art,const Path& p,const Cut& c,F32 wide,const LLColor4& tint)
{
    const F32 turn=wide*c.w/c.h,whole=p.length();
    for(F32 from=0.f;from<whole-.05f;from+=turn)
    {
        const F32 to=llmin(whole,from+turn);
        art.weave(llclamp(ll_round((to-from)/(.8f*wide)),1,24),1,tint,[&](F32 u,F32 v)
        {
            const auto at=p.along(mixed(from,to,u));
            return LLVector2(at.x+(v-.5f)*wide*at.nx,at.y+(v-.5f)*wide*at.ny);
        },[&](F32 u,F32 v,const LLVector2&){return LLVector2(c.x+c.w*(to-from)/turn*u,c.y+.5f+(c.h-1)*(1.f-v));});
    }
}
// The same line in one colour: what it throws on the wood behind it.
inline void band(SignatureAtlas& art,const Path& p,F32 wide,F32 dx,F32 dy,const LLColor4& tint)
{
    const auto& w=SwitchboardArt::White;
    const LLVector2 plain(w.x+.5f*w.w,w.y+.5f*w.h);
    const F32 whole=p.length();
    if(whole<1.f)return;
    art.weave(llclamp(ll_round(whole/(1.1f*wide)),2,72),1,tint,[&](F32 u,F32 v)
    {
        const auto at=p.along(whole*u);
        return LLVector2(at.x+dx+(v-.5f)*wide*at.nx,at.y+dy+(v-.5f)*wide*at.ny);
    },[&](F32,F32,const LLVector2&){return plain;});
}
}
