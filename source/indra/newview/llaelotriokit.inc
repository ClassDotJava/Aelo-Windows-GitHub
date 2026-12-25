// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
// What Frequency, Chroma, Ghostlight, Meridian and Papercraft are drawn with. Their plans count from
// the top left with y downwards, in units of the interface; the pen takes them
// to the screen, at the size the resident chose.
namespace AeloTrioKit
{
#include "llaelotrioicons.inc"
using Colour=LLColor4;
struct Sprite {S32 sheet,x,y,w,h;};
struct Spot {F32 x=0.f,y=0.f;};
inline F32 unit(F32 v) {return llclamp(v,0.f,1.f);}
inline F32 mixed(F32 a,F32 b,F32 t) {return a+(b-a)*t;}
inline F32 ramp(F32 a,F32 b,F32 v) {v=unit((v-a)/(b-a));return v*v*(3.f-2.f*v);}
inline F32 apart(F32 a,F32 b,F32 c,F32 d) {return std::hypot(a-c,b-d);}
// Never the same twice, and never on a beat.
inline F32 any(F32 from=0.f,F32 to=1.f)
{
    static U32 seed=0x9E3779B9u;
    seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;
    return from+(to-from)*F32(seed&0xFFFFFF)/16777215.f;
}
inline F32 fraction(F32 v) {return v-std::floor(v);}

// A spring. It may overshoot: that is what makes a thing look like a thing.
struct Spring
{
    F32 x=0.f,to=0.f,v=0.f,w=16.f,z=.7f;
    Spring()=default;
    Spring(F32 at,F32 speed,F32 damping):x(at),to(at),w(speed),z(damping){}
    void go(F32 dt,bool motion)
    {
        if(!motion){x=to;v=0.f;return;}
        const S32 steps=llclamp(S32(std::ceil(dt*w*3.f)),3,24);
        const F32 d=dt/steps;
        for(S32 i=0;i<steps;++i){v+=(w*w*(to-x)-2.f*z*w*v)*d;x+=v*d;}
    }
    void hit(F32 push) {v+=push;}
    void snap(F32 at) {x=to=at;v=0.f;}
};
// Things that happen a moment from now.
struct Later
{
    struct One {F32 at;std::function<void()> what;};
    std::vector<One> list;
    void in(F32 now,F32 wait,std::function<void()> what) {list.push_back({now+wait,std::move(what)});}
    void run(F32 now)
    {
        for(size_t i=0;i<list.size();)
        {
            if(list[i].at>now){++i;continue;}
            auto what=std::move(list[i].what);
            list.erase(list.begin()+S32(i));
            what();
        }
    }
    void clear() {list.clear();}
};

class Pen
{
    struct State {F32 a=1.f,b=0.f,c=0.f,d=1.f,e=0.f,f=0.f,fade=1.f;bool add=false;};
    std::vector<AeloSidekickArt::Flight::Plate> mPlates;
    std::vector<LLUIImagePtr> mSheets;
    const Sprite &mWhite,&mSoft,&mDisc;
    std::vector<State> mStack;
    State s;
    F32 mHigh=0.f,mPixel=1.f;
    S32 mBound=-1;
    bool mAdding=false;

    void vertex(const Spot& p,F32 alpha,const Colour& c) const
    {
        gGL.color4f(c.mV[0],c.mV[1],c.mV[2],alpha);
        gGL.vertex2f(p.x,p.y);
    }
    void blend()
    {
        if(s.add==mAdding)return;
        mAdding=s.add;
        gGL.setSceneBlendType(mAdding?LLRender::BT_ADD_WITH_ALPHA:LLRender::BT_ALPHA);
    }
    bool sheet(S32 i)
    {
        blend();
        if(mBound==i)return true;
        if(i>=S32(mSheets.size()) || mSheets[i].isNull() || !gGL.getTexUnit(0)->bind(mSheets[i]->getImage().get()))return false;
        mBound=i;
        return true;
    }
    void corner(const Sprite& p,F32 u,F32 v) const
    {
        const auto& clip=mSheets[p.sheet]->getClipRegion();
        gGL.texCoord2f(clip.mLeft+(p.x+.5f+(p.w-1)*u)*clip.getWidth()/2048.f,clip.mTop-(p.y+.5f+(p.h-1)*v)*clip.getHeight()/2048.f);
    }
    // Plain colour comes from a white spot, so it goes out with the paintings.
    void plain()
    {
        if(sheet(mBound>=0?mBound:mWhite.sheet) && mBound==mWhite.sheet){corner(mWhite,.5f,.5f);return;}
        if(sheet(mWhite.sheet)){corner(mWhite,.5f,.5f);return;}
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);mBound=-1;
    }
public:
    Pen(std::vector<const char*> files,const Sprite& white,const Sprite& soft,const Sprite& disc):mWhite(white),mSoft(soft),mDisc(disc)
    {
        for(const char* file:files)mPlates.push_back({file});
        mSheets.resize(mPlates.size());
    }
    // Asks for the paintings; they may take a moment to arrive.
    void look() {for(size_t i=0;i<mPlates.size();++i)mSheets[i]=mPlates[i].get();}
    // scale is the size of one unit of the plan. x and y move all of it.
    void start(F32 scale,F32 high,F32 x=0.f,F32 y=0.f)
    {
        look();
        mStack.clear();s=State();
        s.a=s.d=scale;s.e=x;s.f=y;mHigh=high;
        mPixel=1.f/llmax(.5f,LLUI::getScaleFactor().mV[VX]);
        mBound=-1;mAdding=false;
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }
    void finish()
    {
        s.add=false;blend();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        mBound=-1;
    }
    // Something else has drawn in between.
    void again() {mBound=-1;blend();}
    bool ready() const {return !mSheets.empty() && std::all_of(mSheets.begin(),mSheets.end(),[](const LLUIImagePtr& p){return p.notNull();});}

    void save() {mStack.push_back(s);}
    void restore() {if(!mStack.empty()){s=mStack.back();mStack.pop_back();}}
    void translate(F32 x,F32 y) {s.e+=s.a*x+s.c*y;s.f+=s.b*x+s.d*y;}
    void rotate(F32 r)
    {
        const F32 o=std::cos(r),i=std::sin(r),a=s.a*o+s.c*i,b=s.b*o+s.d*i,c=s.c*o-s.a*i,d=s.d*o-s.b*i;
        s.a=a;s.b=b;s.c=c;s.d=d;
    }
    void scale(F32 x,F32 y) {s.a*=x;s.b*=x;s.c*=y;s.d*=y;}
    void scale(F32 k) {scale(k,k);}
    // Leans over: what lies further to the right (or further down) moves along.
    void lean(F32 down,F32 across=0.f)
    {
        const F32 a=s.a+s.c*down,b=s.b+s.d*down,c=s.c+s.a*across,d=s.d+s.b*across;
        s.a=a;s.b=b;s.c=c;s.d=d;
    }
    void fade(F32 a) {s.fade*=a;}
    F32 faded() const {return s.fade;}
    void light(bool on) {s.add=on;}
    F32 size() const {return std::sqrt(std::abs(s.a*s.d-s.b*s.c));}
    // Where a spot of the plan lies on the panel.
    Spot at(F32 x,F32 y) const {return {s.a*x+s.c*y+s.e,mHigh-(s.b*x+s.d*y+s.f)};}
    // While one lives, everything goes back afterwards to how it was.
    struct Hold {Pen& q;explicit Hold(Pen& pen):q(pen){q.save();}~Hold(){q.restore();}Hold(const Hold&)=delete;Hold& operator=(const Hold&)=delete;};

    // ---- paintings
    void img(const Sprite& p,F32 x,F32 y,F32 w,F32 h,F32 a=1.f,const Colour& tint=LLColor4::white)
    {
        part(p,0.f,0.f,1.f,1.f,x,y,w,h,a,tint);
    }
    // Only a part of it: from u, v and as wide and tall as du, dv, all of 1.
    void part(const Sprite& p,F32 u,F32 v,F32 du,F32 dv,F32 x,F32 y,F32 w,F32 h,F32 a=1.f,const Colour& tint=LLColor4::white)
    {
        a*=s.fade*tint.mV[3];
        if(a<.003f || p.sheet>=S32(mSheets.size()) || mSheets[p.sheet].isNull() || !sheet(p.sheet))return;
        const Spot k[]={at(x,y),at(x+w,y),at(x+w,y+h),at(x,y+h)};
        const F32 uv[][2]={{u,v},{u+du,v},{u+du,v+dv},{u,v+dv}};
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4f(tint.mV[0],tint.mV[1],tint.mV[2],llmin(1.f,a));
        for(const S32 i:{0,1,2,0,2,3}){corner(p,uv[i][0],uv[i][1]);gGL.vertex2f(k[i].x,k[i].y);}
        gGL.end();
    }
    void mid(const Sprite& p,F32 x,F32 y,F32 w,F32 h,F32 turn=0.f,F32 a=1.f,const Colour& tint=LLColor4::white)
    {
        if(a*s.fade<.003f)return;
        Hold hold(*this);
        translate(x,y);if(turn!=0.f)rotate(turn);
        img(p,-.5f*w,-.5f*h,w,h,a,tint);
    }
    // The painting on a sheet of knots. to(u,v) says where each one goes, u and
    // v from the top left; tone(u,v) how much of it is there.
    template<class To,class Tone> void bend(const Sprite& p,S32 cols,S32 rows,const Colour& tint,const To& to,const Tone& tone)
    {
        const F32 a=s.fade*tint.mV[3];
        if(a<.003f || p.sheet>=S32(mSheets.size()) || mSheets[p.sheet].isNull() || !sheet(p.sheet))return;
        const auto knot=[&](S32 i,S32 j)
        {
            const F32 u=F32(i)/cols,v=F32(j)/rows;
            const Spot k=to(u,v),q=at(k.x,k.y);
            gGL.color4f(tint.mV[0],tint.mV[1],tint.mV[2],llmin(1.f,a*tone(u,v)));
            corner(p,u,v);gGL.vertex2f(q.x,q.y);
        };
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i){knot(i,j);knot(i+1,j);knot(i+1,j+1);knot(i,j);knot(i+1,j+1);knot(i,j+1);}
        gGL.end();
    }
    template<class To> void bend(const Sprite& p,S32 cols,S32 rows,const Colour& tint,const To& to) {bend(p,cols,rows,tint,to,[](F32,F32){return 1.f;});}
    // Any part of a painting on any sheet of knots: to(u,v) places them, from(u,v)
    // says where in the painting they lie, from 0 to 1, of(u,v) colours them.
    template<class To,class From,class Of> void lay(const Sprite& p,S32 cols,S32 rows,const To& to,const From& from,const Of& of)
    {
        if(s.fade<.003f || p.sheet>=S32(mSheets.size()) || mSheets[p.sheet].isNull() || !sheet(p.sheet))return;
        const auto knot=[&](S32 i,S32 j)
        {
            const F32 u=F32(i)/cols,v=F32(j)/rows;
            const Spot k=to(u,v),q=at(k.x,k.y),w=from(u,v);
            const Colour c=of(u,v);
            gGL.color4f(c.mV[0],c.mV[1],c.mV[2],llmin(1.f,c.mV[3]*s.fade));
            corner(p,w.x,w.y);gGL.vertex2f(q.x,q.y);
        };
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i){knot(i,j);knot(i+1,j);knot(i+1,j+1);knot(i,j);knot(i+1,j+1);knot(i,j+1);}
        gGL.end();
    }
    // Corners keep their size. from: the four margins in shares of the painting
    // (left, right, top, bottom); to: how large they are here.
    void nine(const Sprite& p,F32 x,F32 y,F32 w,F32 h,const std::array<F32,4>& from,const std::array<F32,4>& to,F32 a=1.f,const Colour& tint=LLColor4::white)
    {
        a*=s.fade*tint.mV[3];
        if(a<.003f || p.sheet>=S32(mSheets.size()) || mSheets[p.sheet].isNull() || !sheet(p.sheet))return;
        const F32 kx=llmin(1.f,w/llmax(1.f,to[0]+to[1])),ky=llmin(1.f,h/llmax(1.f,to[2]+to[3]));
        const F32 us[]={0.f,from[0],1.f-from[1],1.f},vs[]={0.f,from[2],1.f-from[3],1.f};
        const F32 xs[]={x,x+to[0]*kx,x+w-to[1]*kx,x+w},ys[]={y,y+to[2]*ky,y+h-to[3]*ky,y+h};
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4f(tint.mV[0],tint.mV[1],tint.mV[2],llmin(1.f,a));
        const auto knot=[&](S32 i,S32 j){const Spot q=at(xs[i],ys[j]);corner(p,us[i],vs[j]);gGL.vertex2f(q.x,q.y);};
        for(S32 j=0;j<3;++j)for(S32 i=0;i<3;++i){knot(i,j);knot(i+1,j);knot(i+1,j+1);knot(i,j);knot(i+1,j+1);knot(i,j+1);}
        gGL.end();
    }

    // ---- light and plain shapes
    void glow(F32 x,F32 y,F32 r,const Colour& c,F32 a=1.f) {if(a>.004f && r>0.f)img(mSoft,x-r,y-r,2.f*r,2.f*r,a,c);}
    void dot(F32 x,F32 y,F32 r,const Colour& c,F32 a=1.f) {img(mDisc,x-r,y-r,2.f*r,2.f*r,a,c);}
    void oval(F32 x,F32 y,F32 rx,F32 ry,const Colour& c,F32 a=1.f) {img(mDisc,x-rx,y-ry,2.f*rx,2.f*ry,a,c);}
    void shade(F32 x,F32 y,F32 rx,F32 ry,const Colour& c,F32 a=1.f) {img(mSoft,x-rx,y-ry,2.f*rx,2.f*ry,a,c);}
    void box(F32 x,F32 y,F32 w,F32 h,const Colour& c) {wash(x,y,w,h,c,c);}
    // From one colour at the top (or the left) to another.
    void wash(F32 x,F32 y,F32 w,F32 h,const Colour& a,const Colour& b,bool across=false)
    {
        plain();
        const Spot k[]={at(x,y),at(x+w,y),at(x+w,y+h),at(x,y+h)};
        gGL.begin(LLRender::TRIANGLES);
        for(const S32 i:{0,1,2,0,2,3}){const Colour& c=(across?i==1 || i==2:i>=2)?b:a;vertex(k[i],c.mV[3]*s.fade,c);}
        gGL.end();
    }
    // A sheet of colour: to(u,v) places it, of(u,v) colours it.
    template<class To,class Of> void mesh(S32 cols,S32 rows,const To& to,const Of& of)
    {
        plain();
        const auto knot=[&](S32 i,S32 j)
        {
            const F32 u=F32(i)/cols,v=F32(j)/rows;
            const Spot k=to(u,v);const Colour c=of(u,v);
            vertex(at(k.x,k.y),c.mV[3]*s.fade,c);
        };
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i){knot(i,j);knot(i+1,j);knot(i+1,j+1);knot(i,j);knot(i+1,j+1);knot(i,j+1);}
        gGL.end();
    }
    // A line of any shape with soft edges. point(i) counts from 0 to count-1.
    // thick is its width; taper(i) says how much of that there is.
    template<class Point,class Taper> void stroke(S32 count,const Point& point,F32 thick,const Colour& c,bool closed,const Taper& taper)
    {
        const F32 a=c.mV[3]*s.fade;
        if(count<2 || a<.003f)return;
        plain();
        static std::vector<Spot> p,n;
        p.clear();
        for(S32 i=0;i<count;++i)
        {
            const Spot k=point(i),q=at(k.x,k.y);
            if(p.empty() || apart(q.x,q.y,p.back().x,p.back().y)>.02f || !closed)p.push_back(q);
        }
        const S32 m=S32(p.size());
        if(m<2)return;
        n.resize(size_t(m));
        const auto normal=[&](S32 i,S32 j){Spot d{p[j].y-p[i].y,p[i].x-p[j].x};const F32 l=llmax(1e-5f,std::hypot(d.x,d.y));d.x/=l;d.y/=l;return d;};
        for(S32 i=0;i<m;++i)
        {
            const bool first=!closed && i==0,last=!closed && i==m-1;
            const Spot u=first?normal(0,1):normal((i+m-1)%m,i),v=last?u:normal(i,(i+1)%m);
            Spot b{u.x+v.x,u.y+v.y};
            const F32 l=std::hypot(b.x,b.y);
            if(l<.35f)n[i]=v;
            else {const F32 k=llmin(2.2f,2.f/(l*l));n[i]={b.x*k,b.y*k};}
        }
        const F32 half=.5f*thick*size(),edge=.6f*mPixel;
        const auto wide=[&](S32 i,F32& in,F32& out,F32& on){const F32 h=llmax(0.f,half*taper(i));out=llmax(h,.35f*mPixel)+edge;in=llmax(0.f,h-edge);on=a*llmin(1.f,h/(.5f*mPixel));};
        const auto to=[&](S32 i,F32 by){return Spot{p[i].x+n[i].x*by,p[i].y+n[i].y*by};};
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<(closed?m:m-1);++i)
        {
            const S32 j=(i+1)%m;
            F32 ai,ao,aa,bi,bo,ba;
            wide(i,ai,ao,aa);wide(j,bi,bo,ba);
            for(const F32 side:{-1.f,1.f})
            {
                const Spot a0=to(i,side*ai),a1=to(i,side*ao),b0=to(j,side*bi),b1=to(j,side*bo);
                vertex(a0,aa,c);vertex(a1,0.f,c);vertex(b1,0.f,c);vertex(a0,aa,c);vertex(b1,0.f,c);vertex(b0,ba,c);
            }
            if(ai>0.f || bi>0.f)
            {
                const Spot l0=to(i,-ai),l1=to(i,ai),r0=to(j,-bi),r1=to(j,bi);
                vertex(l0,aa,c);vertex(l1,aa,c);vertex(r1,ba,c);vertex(l0,aa,c);vertex(r1,ba,c);vertex(r0,ba,c);
            }
        }
        gGL.end();
    }
    template<class Point> void stroke(S32 count,const Point& point,F32 thick,const Colour& c,bool closed=false) {stroke(count,point,thick,c,closed,[](S32){return 1.f;});}
    void line(F32 x0,F32 y0,F32 x1,F32 y1,F32 thick,const Colour& c) {stroke(2,[&](S32 i){return i?Spot{x1,y1}:Spot{x0,y0};},thick,c);}
    void arc(F32 x,F32 y,F32 rx,F32 ry,F32 from,F32 to,F32 thick,const Colour& c)
    {
        const S32 steps=llclamp(S32(std::abs(to-from)*llmax(rx,ry)*size()/7.f),6,72);
        stroke(steps+1,[&](S32 i){const F32 a=from+(to-from)*F32(i)/steps;return Spot{x+rx*std::cos(a),y+ry*std::sin(a)};},thick,c,false);
    }
    void ring(F32 x,F32 y,F32 r,F32 thick,const Colour& c)
    {
        const S32 steps=llclamp(S32(r*size()),14,72);
        stroke(steps,[&](S32 i){const F32 a=F_TWO_PI*F32(i)/steps;return Spot{x+r*std::cos(a),y+r*std::sin(a)};},thick,c,true);
    }
    // Any round-ended outline, filled, with a soft edge. The points go round it.
    template<class Point,class Of> void fill(S32 count,const Point& point,F32 cx,F32 cy,const Of& of)
    {
        plain();
        const Spot c=at(cx,cy);const Colour in=of(cx,cy);
        gGL.begin(LLRender::TRIANGLES);
        Spot plan=point(0),here=at(plan.x,plan.y);
        for(S32 i=1;i<=count;++i)
        {
            const Spot next=point(i%count),there=at(next.x,next.y);
            const Colour a=of(plan.x,plan.y),b=of(next.x,next.y);
            vertex(c,in.mV[3]*s.fade,in);vertex(here,a.mV[3]*s.fade,a);vertex(there,b.mV[3]*s.fade,b);
            const auto out=[&](const Spot& p){const F32 l=llmax(1e-4f,std::hypot(p.x-c.x,p.y-c.y)),k=1.f+1.1f*mPixel/l;return Spot{c.x+(p.x-c.x)*k,c.y+(p.y-c.y)*k};};
            const Spot o=out(here),t=out(there);
            vertex(here,a.mV[3]*s.fade,a);vertex(o,0.f,a);vertex(t,0.f,b);vertex(here,a.mV[3]*s.fade,a);vertex(t,0.f,b);vertex(there,b.mV[3]*s.fade,b);
            plan=next;here=there;
        }
        gGL.end();
    }
    void round(F32 x,F32 y,F32 w,F32 h,F32 r,const Colour& top,const Colour& low,bool across=false)
    {
        r=llmin(r,.5f*llmin(w,h));
        constexpr S32 each=6;
        fill(4*(each+1),[&](S32 i)
        {
            const S32 k=i/(each+1);
            const F32 a=F_PI_BY_TWO*(k+F32(i%(each+1))/each)-F_PI;
            const F32 cx=k==0 || k==3?x+r:x+w-r,cy=k<2?y+r:y+h-r;
            return Spot{cx+r*std::cos(a),cy+r*std::sin(a)};
        },x+.5f*w,y+.5f*h,[&](F32 px,F32 py){const F32 t=across?unit((px-x)/w):unit((py-y)/h);Colour c;for(S32 i=0;i<4;++i)c.mV[i]=mixed(top.mV[i],low.mV[i],t);return c;});
    }
    void round(F32 x,F32 y,F32 w,F32 h,F32 r,const Colour& c) {round(x,y,w,h,r,c,c);}

    void icon(Mark mark,F32 x,F32 y,F32 k,const Colour& c,F32 thick=1.7f)
    {
        Hold hold(*this);
        translate(x,y);scale(k);
        S32 from=MARK_FROM[S32(mark)];
        const S32 end=MARK_FROM[S32(mark)+1];
        const auto point=[&](S32 i){return Spot{.1f*MARK_LINES[i][0],.1f*MARK_LINES[i][1]};};
        for(S32 i=from;i<end;++i)
        {
            if(MARK_LINES[i][0]!=999)continue;
            const S32 count=i-from;
            const bool closed=count>2 && MARK_LINES[from][0]==MARK_LINES[i-1][0] && MARK_LINES[from][1]==MARK_LINES[i-1][1];
            stroke(closed?count-1:count,[&](S32 j){return point(from+j);},thick,c,closed);
            if(!closed)for(const S32 j:{from,i-1}){const Spot q=point(j);dot(q.x,q.y,.5f*thick,c);}
            from=i+1;
        }
    }

    // ---- words
    F32 measure(const std::string& words,F32 px,bool bold=true) const {return SignaturePiece::measure(words,px,bold?SignaturePiece::Face::Bold:SignaturePiece::Face::Plain);}
    // The serif has one weight. A second impression beside the first makes it a bold one.
    void title(const std::string& words,F32 x,F32 y,F32 px,const Colour& c,LLFontGL::HAlign align=LLFontGL::LEFT,F32 room=0.f)
    {
        const F32 step=1.f/llmax(.5f,LLUI::getScaleFactor().mV[VX]*size());
        text(words,x,y,px,c,align,true,room,SignaturePiece::Face::Serif);
        text(words,align==LLFontGL::RIGHT?x-step:x+step,y,px,c,align,true,room,SignaturePiece::Face::Serif);
    }
    void text(const std::string& words,F32 x,F32 y,F32 px,const Colour& c,LLFontGL::HAlign align=LLFontGL::LEFT,bool bold=true,F32 room=0.f,SignaturePiece::Face face=SignaturePiece::Face::Plain)
    {
        const F32 a=c.mV[3]*s.fade;
        if(words.empty() || a<.01f)return;
        s.add=false;blend();
        if(bold && face==SignaturePiece::Face::Plain)face=SignaturePiece::Face::Bold;
        F32 drawn=16.f;
        const auto* font=SignaturePiece::type(face,px*size(),drawn);
        if(!font){font=LLFontGL::getFontSansSerif();drawn=13.33f;}
        // Letters stay readable, however small the theme is.
        const F32 k=std::hypot(s.a,s.b),want=llmax(px*k,llmin(px,.78f*px+1.2f)*llmin(1.f,k*1.15f));
        F32 set=want/drawn;
        if(room>0.f)
        {
            const F32 wide=font->getWidth(words)*set,most=room*k;
            if(wide>most)set*=llmax(.8f,most/wide);
        }
        Spot p=at(x,y);
        F32 turn=-std::atan2(s.b,s.a);
        if(std::abs(turn)<.002f)
        {
            const auto grid=LLUI::getScaleFactor();
            p.x=std::round(p.x*grid.mV[VX])/grid.mV[VX];p.y=std::round(p.y*grid.mV[VY])/grid.mV[VY];turn=0.f;
        }
        {
            const AurexaProfileDraw::Placed placed(p.x,p.y,turn*RAD_TO_DEG,set,set);
            print(utf8str_to_wstring(words),0,0,Colour(c.mV[0],c.mV[1],c.mV[2],a),room>0.f?llceil(room*k/set):S32_MAX,1.f,align,font,true);
        }
        mBound=-1;
    }
};
using Hold=Pen::Hold;

// ---- what every one of these HUDs can open and read
enum Tool : S32 {Inventory,Outfits,Chat,People,Camera,Places,Sky,Map,Profile,Themes,Mixer,Search,Graphics,Build,Settings,ToolCount};
constexpr const char* TOOL_NAMES[]={"Inventory","Outfits","Chat","People","Photo Studio","Places","Sky","World map","Profile","Themes","Sounds","Search","Graphics","Build","Settings"};
constexpr Mark TOOL_MARKS[]={Mark::Bag,Mark::Coat,Mark::Mail,Mark::Folk,Mark::Lens,Mark::Door,Mark::Sun,Mark::Map,Mark::Person,Mark::Brush,Mark::Note,Mark::Find,Mark::Chart,Mark::Build,Mark::Gear};
static_assert(std::size(TOOL_NAMES)==ToolCount && std::size(TOOL_MARKS)==ToolCount);
inline const char* registry(S32 tool)
{
    static constexpr const char* list[]={"aelo_inventory_flow","aelo_outfits","im_container","aelo_people","aelo_photo_studio","places","aurexa_environment",
        "world_map",nullptr,"aurexa_theme","aelo_volume_mixer","aelo_search_everything","aelo_graphics","build","aelo_settings"};
    static_assert(std::size(list)==ToolCount);
    return list[tool];
}
using Launch=std::function<bool(const std::string&,bool)>;
// Opens it, or puts it away when it is the window in front. False: not now.
inline bool open(S32 tool,const Launch& launch)
{
    if(const char* id=registry(tool);id && gFloaterView)
        if(auto* w=LLFloaterReg::findInstance(id);w && w->isInVisibleChain() && !w->isMinimized() && !w->getHost() &&
            gFloaterView->getFrontmost()==w && w->isCloseable()){w->closeFloater();return true;}
    switch(tool)
    {
        case Inventory:return !AurexaRLV::blocked("showinv") && launch("inventory",false);
        case Outfits:return launch("appearance",false);
        case Chat:if(!launch("chat",false))LLFloaterReg::showInstance("im_container");return true;
        case People:LLFloaterReg::showInstance("aelo_people");return true;
        case Camera:return launch("snapshot",false);
        case Places:return !AurexaRLV::blocked("showloc") && launch("places",false);
        case Sky:LLFloaterReg::showInstance("aurexa_environment");return true;
        case Map:LLFloaterReg::showInstance("world_map");return true;
        case Profile:LLAvatarActions::showProfile(gAgentID);return true;
        case Themes:LLFloaterReg::showInstance("aurexa_theme");return true;
        case Mixer:LLFloaterReg::showInstance("aelo_volume_mixer");return true;
        case Search:LLFloaterAeloSearchEverything::show();return true;
        case Graphics:LLFloaterReg::showInstance("aelo_graphics");return true;
        case Build:return launch("build",false);
        case Settings:LLFloaterReg::showInstance("aelo_settings");return true;
        default:return false;
    }
}
inline bool shown(S32 tool) {const char* id=registry(tool);return id && LLFloaterReg::instanceVisible(id);}

// Place, time, people, balance and messages, read about twice a second.
struct News
{
    std::string place,clock,balance;
    S32 nearby=0,unread=0,money=0,change=0;
    F64 at=0.,changed=-99.;
    bool hidden=true,counted=false,quiet=true;
    void forget() {*this=News();}
    static bool mayRead(bool focused)
    {
        return focused && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("recvim") && pictureNotices() && !RPTopBar::suppressNotificationPopups();
    }
    // Returns how many messages are new.
    S32 read(F64 now,bool focused)
    {
        const bool still=!mayRead(focused);
        if(still!=quiet){quiet=still;at=0.;}
        if(now<at)return 0;
        at=now+.45;
        const auto* region=gAgent.getRegion();
        place=AurexaRLV::blocked("showloc")?"Location hidden":region?region->getName():"World";
        LLSD values;values["datetime"]=S32(time_corrected());
        clock=gSavedSettings.getBOOL("Use24HourClock")?"[hour, datetime, slt]:[min, datetime, slt] SLT":
            "[hour12, datetime, slt]:[min, datetime, slt] [ampm, datetime, slt] SLT";
        LLStringUtil::format(clock,values);
        nearby=0;
        if(region && !AurexaRLV::blocked("shownames") && !AurexaRLV::blocked("shownearby"))
        {
            uuid_vec_t who;std::vector<LLVector3d> where;
            LLWorld::getInstance()->getAvatars(&who,&where,gAgent.getPositionGlobal(),100.f);
            nearby=S32(std::count_if(who.begin(),who.end(),[](const LLUUID& id){return id!=gAgentID;}));
        }
        hidden=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
        if(gStatusBar)
        {
            const S32 now_=gStatusBar->getBalance();
            if(counted && now_!=money){change=now_-money;changed=now;}
            // The first balance arrives a little after login.
            counted=now_!=0 || counted;money=now_;
        }
        balance=hidden?"L$ ••••":AeloWallet::shown((money<0?"L$ -":"L$ ")+grouped(std::abs(money)));
        S32 count=0;
        if(!quiet && LLIMModel::instanceExists())
            for(const auto& [id,session]:LLIMModel::instance().mId2SessionMap)
            {
                if(id.isNull() || !session || LLMuteList::getInstance()->isMuted(id))continue;
                if(session->isP2PSessionType() && LLMuteList::getInstance()->isMuted(session->mOtherParticipantID))continue;
                count+=llmax(0,session->mParticipantUnreadMessageCount);
            }
        const S32 fresh=llmax(0,count-unread);
        unread=count;
        return fresh;
    }
    static std::string grouped(S32 value)
    {
        std::string digits=std::to_string(value);
        for(S32 i=S32(digits.size())-3;i>0;i-=3)digits.insert(size_t(i),",");
        return digits;
    }
};

// A dropped tool, a name on a tag: short words that never overflow.
inline std::string shortened(const std::string& words,F32 px,F32 room)
{
    if(SignaturePiece::measure(words,px,SignaturePiece::Face::Bold)<=room)return words;
    LLWString wide=utf8str_to_wstring(words);
    while(wide.size()>2 && SignaturePiece::measure(wstring_to_utf8str(wide)+"…",px,SignaturePiece::Face::Bold)>room)wide.pop_back();
    return wstring_to_utf8str(wide)+"…";
}
}
