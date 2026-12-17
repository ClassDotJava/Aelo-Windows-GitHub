// SPDX-License-Identifier: LGPL-2.1-only
// Chroma's bars, buttons and sliders are all one thing: smoked glass holding
// your color. A body is a row of drops and capsules whose outlines melt into
// each other. It is only a picture: click areas and labels never move with it.
namespace Liquid
{
inline F32 unit(F32 v) { return llclamp(v,0.f,1.f); }
struct Lump { F32 x=0.f,radius=0.f,half=0.f,level=0.f; };  // half makes a drop into a capsule
struct Node { F32 x,high,foot,nx,ny,reach; };

// A very dark color would vanish in dark glass, so it is poured as mercury.
// A very light one is deepened where white words have to stand on it.
inline LLColor4 dye(const LLColor4& color,bool words=true)
{
    const F32 light=.30f*color.mV[0]+.59f*color.mV[1]+.11f*color.mV[2];
    if(light<.20f)return mix(color,rgb(0x9298AA),.52f*(1.f-light/.20f));
    if(words && light>.42f)return mix(color,rgb(0x100C14),llmin(.62f,(light-.42f)*1.5f));
    return color;
}

struct Body
{
    std::array<Lump,6> lumps{};
    S32 count=0;
    F32 y=0.f;                          // the middle
    F32 neck=2.1f;                      // how readily two drops melt together
    F32 time=0.f,ripple=0.f;            // small waves running along the skin
    F32 at=0.f,push=0.f;                // the skin swells under the pointer
    F32 tilt=0.f;                       // the liquid leans when it is moved

    Body()=default;
    explicit Body(const LLRect& r,F32 level=0.f):y(.5f*(r.mTop+r.mBottom))
    {
        const F32 radius=.5f*llmin(r.getWidth(),r.getHeight());
        add(.5f*(r.mLeft+r.mRight),radius,.5f*r.getWidth()-radius,level);
    }
    void add(F32 x,F32 radius,F32 half=0.f,F32 level=0.f)
    {
        if(count<S32(lumps.size()) && radius>.5f)lumps[count++]={x,radius,llmax(0.f,half),level};
    }
    F32 left() const { F32 v=1e9f; for(S32 i=0;i<count;++i)v=llmin(v,lumps[i].x-lumps[i].half-lumps[i].radius); return v; }
    F32 right() const { F32 v=-1e9f; for(S32 i=0;i<count;++i)v=llmax(v,lumps[i].x+lumps[i].half+lumps[i].radius); return v; }
    F32 radius() const { F32 v=0.f; for(S32 i=0;i<count;++i)v=llmax(v,lumps[i].radius); return v; }

    // The squared height of the outline. A circle is a parabola here, which
    // keeps the union exact and its foot on the middle line easy to find.
    F32 square(F32 x,F32 side) const
    {
        F32 all=-1e9f;
        for(S32 i=0;i<count;++i)
        {
            const auto& l=lumps[i];
            const F32 d=llmax(0.f,std::abs(x-l.x)-l.half),one=l.radius*l.radius-d*d;
            const F32 blend=neck*l.radius*l.radius,k=llmax(0.f,blend-std::abs(all-one));
            all=llmax(all,one)+(blend>0.f?k*k/(4.f*blend):0.f);
        }
        F32 swell=1.f;
        if(ripple>0.f)swell+=ripple*(std::sin(x*.115f-time*4.6f+side*.9f)+.6f*std::sin(x*.061f+time*3.1f));
        if(push>0.f){const F32 d=(x-at)/(1.1f*radius()+4.f);swell+=push*std::exp(-d*d);}
        return all*swell;
    }
    F32 level(F32 x) const
    {
        if(count<2)return count?lumps[0].level:0.f;
        for(S32 i=0;i+1<count;++i)
        {
            const F32 a=lumps[i].x+lumps[i].half+.45f*lumps[i].radius,b=lumps[i+1].x-lumps[i+1].half-.45f*lumps[i+1].radius;
            if(x<=a)return lumps[i].level;
            if(x<b){const F32 u=(x-a)/(b-a);return lumps[i].level+(lumps[i+1].level-lumps[i].level)*u*u*(3.f-2.f*u);}
        }
        return lumps[count-1].level;
    }
};

// Worked out once for a body, then shared by its glass, its liquid and its light.
struct Outline
{
    static constexpr S32 most=150;
    std::array<F32,most> x;
    std::array<std::array<Node,most>,2> skin;   // the upper side, then the lower
    S32 count=0;
    explicit Outline(const Body& b)
    {
        if(!b.count)return;
        // Close together round the ends, then only as fine as the skin moves.
        const F32 l=b.left(),r=b.right(),first=b.lumps[0].radius,last=b.lumps[b.count-1].radius;
        const S32 caps=llclamp(S32(b.radius()*.45f),5,11);
        for(S32 i=0;i<caps;++i)x[count++]=l+first*(1.f-std::cos(F_PI*.5f*i/caps));
        const F32 from=l+first,to=llmax(from,r-last);
        const bool still=b.count<2 && b.ripple<=0.f && b.push<=0.f && (b.lumps[0].level<=.015f || b.lumps[0].level>=1.f);
        const S32 steps=llclamp(S32((to-from)/(still?34.f:b.count>1?2.6f:4.5f)),to-from<.5f?0:4,most-2*caps-2);
        if(steps)for(S32 i=0;i<=steps;++i)x[count++]=from+(to-from)*i/steps;
        else x[count++]=from;
        for(S32 i=caps-1;i>=0;--i)x[count++]=r-last*(1.f-std::cos(F_PI*.5f*i/caps));
        for(S32 i=0;i<count;++i)
        {
            skin[0][i]=node(b,i,1.f);
            skin[1][i]=b.ripple>0.f?node(b,i,-1.f):skin[0][i];
        }
    }
private:
    Node node(const Body& b,S32 i,F32 side) const
    {
        const F32 at=x[i],s=llmax(0.f,b.square(at,side));
        F32 g=.25f*(b.square(at+1.f,side)-b.square(at-1.f,side));
        if(i==0)g=b.lumps[0].radius;
        if(i==count-1)g=-b.lumps[b.count-1].radius;
        const F32 reach=llmax(.5f,std::sqrt(s+g*g)),high=std::sqrt(s);
        return {at,high,at+g,-g/reach,high/reach,reach};
    }
};

// Standing liquid, seen a little from above, with a bright line where it
// meets the glass and bubbles when it is stirred.
inline void pour(const Body& b,const Outline& path,const LLColor4& color,F32 alpha,F32 stir=0.f)
{
    bool any=false;
    for(S32 i=0;i<b.count;++i)any=any || b.lumps[i].level>.015f;
    if(!any || alpha<=.01f)return;
    const F32 R=b.radius(),l=b.left(),r=b.right(),middle=.5f*(l+r),half=llmax(1.f,.5f*(r-l));
    struct Cut { F32 x,floor,face,back,top; };
    std::array<Cut,Outline::most> cuts;
    const S32 count=path.count-1;
    const F32 swing=(b.time!=0.f?.045f:0.f)+.10f*stir+.14f*std::abs(b.tilt);
    for(S32 i=0;i<=count;++i)
    {
        const F32 x=path.x[i],u=(x-middle)/half,up=path.skin[0][i].high,down=path.skin[1][i].high;
        const F32 v=b.level(x),still=llmin(1.06f,v*1.08f)*2.f-1.f,calm=unit(v*9.f)*unit((1.05f-v)*7.f);
        const F32 face=R*(still+calm*(b.tilt*u+swing*(std::sin(x*.085f+b.time*3.7f)+.55f*std::sin(x*.19f-b.time*5.3f))));
        const F32 floor=-llmax(0.f,down-.8f),top=llmax(0.f,up-.8f),y=llclamp(v>.985f?R*1.1f:face,floor,top);
        const F32 room=unit((top-y)/(.35f*R))*unit((y-floor)/(.35f*R)),back=llmin(top,y+.15f*R*room*(1.f-.35f*u*u));
        cuts[i]={x,b.y+floor,b.y+y,b.y+back,b.y+top};
    }
    const auto deep=mix(color,rgb(0x08040A),.50f),bright=mix(color,rgb(0xFFFCFA),.32f),line=mix(color,rgb(0xFFFCFA),.76f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto strip=[&](auto&& low,auto&& up,auto&& a,auto&& c)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<=count;++i)
        {
            const auto& q=cuts[i];
            gGL.color4fv((a(q)%alpha).mV);gGL.vertex2f(q.x,low(q));
            gGL.color4fv((c(q)%alpha).mV);gGL.vertex2f(q.x,up(q));
        }
        gGL.end();
    };
    const auto wet=[](const Cut& q){return unit((q.face-q.floor)*.7f);};
    strip([](const Cut& q){return q.floor;},[](const Cut& q){return q.face;},
        [&](const Cut& q){return deep%(.96f*wet(q));},[&](const Cut& q){return color%(.93f*wet(q));});
    strip([](const Cut& q){return q.face;},[](const Cut& q){return q.back;},
        [&](const Cut& q){return bright%(.85f*wet(q));},[&](const Cut& q){return mix(color,bright,.35f)%(.72f*wet(q));});
    const auto edge=[&](const Cut& q){return line%(.90f*wet(q)*unit((q.back-q.face)*1.2f));};
    strip([](const Cut& q){return llmax(q.floor,q.face-1.6f);},[](const Cut& q){return q.face;},
        [&](const Cut&){return line%0.f;},edge);
    strip([](const Cut& q){return q.face;},[](const Cut& q){return llmin(q.top,q.face+1.2f);},
        edge,[&](const Cut&){return line%0.f;});
    if(stir>.05f && b.time!=0.f && R>7.f)
        for(S32 i=0;i<7;++i)
        {
            // They rise, swing a little and go out at the surface.
            const F32 u=b.time*(.42f+.07f*(i%3))+i*.381f,rise=u-std::floor(u);
            const F32 x=l+(r-l)*(.08f+.84f*(.5f+.5f*std::sin(i*2.39996f+std::floor(u)*1.7f)))+1.6f*std::sin(u*9.f);
            const S32 k=llclamp(S32(std::lower_bound(path.x.begin(),path.x.begin()+count,x)-path.x.begin()),0,count);
            const F32 depth=cuts[k].face-cuts[k].floor;
            if(depth<R*.4f)continue;
            const S32 d=2+(i%3),px=ll_round(x),py=ll_round(cuts[k].floor+depth*rise);
            AurexaProfileDraw::ellipse(LLRect(px-d/2,py-d/2+d,px-d/2+d,py-d/2),line%(.55f*alpha*stir*std::sin(F_PI*rise)));
        }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// The glass over it: a dark turn just inside the edge, the lamps at the upper
// left, and your color gathered by the thick lower edge.
inline void shine(const Body& b,const Outline& path,const LLColor4& color,F32 alpha,F32 hot)
{
    if(!b.count || alpha<=.01f)return;
    static constexpr std::array rings{-1.f,0.f,1.f,2.1f,4.f,6.6f,10.f,14.5f};
    const F32 R=b.radius(),grow=llclamp(R/20.f,.35f,2.2f);
    const auto white=rgb(0xFFFCFA),night=rgb(0x07050A),steel=rgb(0xA7A5B0);
    const auto glow=mix(color,white,.46f);
    const F32 slide=b.time*.55f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(F32 side:{1.f,-1.f})
    {
        const auto& nodes=path.skin[side>0.f?0:1];
        const auto put=[&](const Node& n,S32 ring)
        {
            const bool out=ring<1;
            const F32 depth=llmin(ring<3?rings[ring]:rings[ring]*grow+(1.f-grow)*1.2f,n.reach);
            // The lamps hang upper left, so +1 faces them and -1 turns away.
            const F32 facing=-.50f*n.nx+.866f*side*n.ny,up=llmax(0.f,facing),away=llmax(0.f,-facing);
            const F32 run=.5f+.5f*std::cos((n.x-b.left())/(2.6f*R)-slide);
            LLColor4 c=night; F32 a=0.f;
            switch(ring)
            {
                case 0: case 1:c=mix(mix(steel,white,llmin(1.f,up*1.2f+.6f*hot)),glow,.75f*away);a=.46f+.50f*up*up+.40f*away+.25f*hot;break;
                case 2:c=mix(mix(steel,white,up),glow,.8f*away);a=.30f+.46f*up*up*(.55f+.45f*run)+.44f*away;break;
                case 3:c=night;a=.52f-.20f*away;break;
                case 4:c=mix(night,white,unit(1.9f*up*up*run-.35f));a=.20f+.40f*up*up*up*run;break;
                case 5:c=mix(white,glow,unit(away*2.f));a=.36f*up*up*up*run+.25f*away*away;break;
                case 6:c=glow;a=.13f*away*away;break;
                default:break;
            }
            if(out && ring==0)a=0.f;
            const F32 fade=ring>3?unit((n.reach-depth)/(.25f*n.reach)+.15f):1.f;
            gGL.color4fv((c%llmin(1.f,a*fade*alpha)).mV);
            gGL.vertex2f(n.x-n.nx*depth,b.y+side*(n.high-n.ny*depth));
        };
        for(S32 ring=0;ring+1<S32(rings.size());++ring)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 i=0;i<path.count;++i){put(nodes[i],ring);put(nodes[i],ring+1);}
            gGL.end();
        }
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// The glass itself, and the soft shade it drops.
inline void glass(const Body& b,const Outline& path,const LLColor4& top,const LLColor4& foot,F32 alpha,F32 shade=.30f)
{
    if(!b.count || alpha<=.01f)return;
    const F32 R=b.radius();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto skirt=[&](F32 grow,F32 drop,const LLColor4& inner)
    {
        for(F32 side:{1.f,-1.f})
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            F32 last=-1e9f;
            for(S32 i=0;i<path.count;++i)
            {
                // In the dip between two drops the shade must not fold over itself.
                const auto& n=path.skin[side>0.f?0:1][i];
                last=llmax(last,n.x+n.nx*grow);
                gGL.color4fv(inner.mV);gGL.vertex2f(n.x,b.y+side*n.high-drop);
                gGL.color4fv((inner%0.f).mV);gGL.vertex2f(last,b.y+side*(n.high+n.ny*grow)-drop);
            }
            gGL.end();
        }
    };
    if(shade>0.f)skirt(.42f*R+1.5f,.10f*R+.8f,rgb(0x030209)%(shade*alpha));
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<path.count;++i)
    {
        const F32 up=path.skin[0][i].high,down=path.skin[1][i].high;
        gGL.color4fv((mix(foot,top,.5f+.5f*up/R)%alpha).mV);gGL.vertex2f(path.x[i],b.y+up);
        gGL.color4fv((mix(foot,top,.5f-.5f*down/R)%alpha).mV);gGL.vertex2f(path.x[i],b.y-down);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Color standing in the foot of a window or a field, inside its round corners.
inline void tide(const LLRect& box,F32 radius,const LLColor4& color,F32 deep,F32 time,F32 alpha)
{
    LLRect r(box);r.stretch(-1);
    if(r.getWidth()<16 || r.getHeight()<8 || deep<.6f || alpha<=.01f)return;
    radius=llclamp(radius-1.f,0.f,.5f*llmin(r.getWidth(),r.getHeight()));
    const F32 wide=F32(r.getWidth()),low=F32(r.mBottom);
    deep=llmin(deep,.8f*r.getHeight());
    constexpr S32 most=150,caps=8;
    const S32 steps=llclamp(S32((wide-2.f*radius)/9.f),6,most-2*caps-1);
    std::array<std::array<F32,3>,most> cuts;
    S32 count=0;
    const auto cut=[&](F32 x)
    {
        const F32 in=llmin(x-r.mLeft,r.mRight-x),d=radius-llmin(radius,in);
        const F32 floor=radius-std::sqrt(llmax(0.f,radius*radius-d*d));
        const F32 sway=time==0.f?0.f:std::sin(x*.021f+time*1.25f)+.6f*std::sin(x*.047f-time*1.9f)+.25f*std::sin(x*.11f+time*3.1f);
        // It climbs the glass a little at both sides.
        const F32 climb=2.2f*std::exp(-in/7.f);
        cuts[count++]={x,low+floor,low+llmax(floor,deep*(1.f+.17f*sway)+climb)};
    };
    for(S32 i=0;i<caps;++i)cut(r.mLeft+radius*(1.f-std::cos(F_PI*.5f*i/caps)));
    for(S32 i=0;i<=steps;++i)cut(r.mLeft+radius+(wide-2.f*radius)*i/steps);
    for(S32 i=caps-1;i>=0;--i)cut(r.mRight-radius*(1.f-std::cos(F_PI*.5f*i/caps)));
    const auto dark=mix(color,rgb(0x08040A),.45f),line=mix(color,rgb(0xFFFCFA),.70f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto strip=[&](F32 a,F32 b,const LLColor4& one,const LLColor4& two,bool whole)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<count;++i)
        {
            const auto& c=cuts[i];
            const F32 seen=alpha*unit((c[2]-c[1])*.5f);
            gGL.color4fv((one%seen).mV);gGL.vertex2f(c[0],whole?c[1]:llmax(c[1],c[2]+a));
            gGL.color4fv((two%seen).mV);gGL.vertex2f(c[0],c[2]+b);
        }
        gGL.end();
    };
    strip(0.f,0.f,dark%.80f,color%.62f,true);
    strip(-1.5f,0.f,line%0.f,line%.80f,false);
    strip(0.f,1.3f,line%.80f,line%0.f,false);
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// All of it at once, for a button or a bar in a window.
inline void vessel(const Body& b,const LLColor4& top,const LLColor4& foot,const LLColor4& color,F32 alpha,F32 hot,F32 stir=0.f)
{
    const Outline path(b);
    glass(b,path,top,foot,alpha);
    pour(b,path,color,alpha,stir);
    shine(b,path,color,alpha,hot);
}
}
