/** Meridian Home. SPDX-License-Identifier: LGPL-2.1-only */
#include "llcallbacklist.h"
#include "llnotifications.h"
#include "llviewerparcelmgr.h"
#include "llaelofluid.h"
#include "llaelomeridianscene.inc"

namespace
{
namespace MeridianHomeArt
{
namespace M = AeloNativePremium::Meridian;
namespace Scene = MeridianScene;
using AeloFluid::Part;
using AurexaProfileDraw::mix;
using AeloAppearance::rgb;
using AeloRPDraw::text;

struct Point { F32 x, y; };
inline F32 ease(F32 v)
{
    v = llclamp(v, 0.f, 1.f);
    return v * v * (3.f - 2.f * v);
}
inline Point radial(Point c, F32 r, F32 angle)
{
    return {c.x + r*std::cos(angle), c.y + r*std::sin(angle)};
}
inline void begin(LLRender::eGeomModes mode)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(mode);
}
inline void end()
{
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void vertex(Point p, const LLColor4& color)
{
    gGL.color4fv(color.mV);
    gGL.vertex2f(p.x,p.y);
}
inline void fadeBand(F32 left, F32 right, F32 top, const LLColor4& a, const LLColor4& b)
{
    begin(LLRender::TRIANGLE_STRIP);
    vertex({left,top},a); vertex({left,0.f},a);
    vertex({right,top},b); vertex({right,0.f},b);
    end();
}
inline LLRect square(S32 x, S32 y, S32 r) { return LLRect(x-r,y+r,x+r,y-r); }
inline void serif(const std::string& s, S32 x, S32 y, S32 width, S32 size, const LLColor4& ink)
{
    const LLFontGL* face = LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Large",LLFontGL::NORMAL));
    if (!face) face=LLFontGL::getFontSansSerifBig();
    const S32 measured=face->getWidth(s);
    const F32 scale=llmin(F32(size)/llmax(1,face->getLineHeight()),
        llmax(F32(size)*.64f/llmax(1,face->getLineHeight()), F32(width)/llmax(1,measured)));
    LLFontGL::scaledWindowFont(face,scale)->renderUTF8(s,0,F32(x),F32(y),ink,LLFontGL::LEFT,LLFontGL::VCENTER,
        LLFontGL::NORMAL,LLFontGL::NO_SHADOW,S32_MAX,width,nullptr,true);
}
// A soft line round a key that holds the keyboard.
inline void outline(const LLRect& box, F32 radius, const LLColor4& ink)
{
    const F32 x=F32(box.getCenterX()),y=F32(box.getCenterY()),a=.5f*box.getWidth()-radius,b=.5f*box.getHeight()-radius;
    M::ribbon(97,[&](S32 i) {
        const F32 turn=F_TWO_PI*F32(i)/96.f+.001f,c=std::cos(turn),s=std::sin(turn);
        return std::array<F32,2>{x+(c<0.f?-a:a)+radius*c,y+(s<0.f?-b:b)+radius*s}; },
        [&](S32) { return ink; },.7f);
}

struct View
{
    F32 w, h, lake;
    Point sun;
    F32 radius;
    LLRect background;
    View(S32 width, S32 height, const M::Palette& p)
        : w(F32(width)), h(F32(height)), lake(.359f*h)
    {
        // Cover the page without stretching the mountains. Crop mostly from the
        // west, keeping the observatory and waterline in register on every page.
        const S32 wide = llmax(width,ll_round(h*16.f/9.f));
        const S32 tall = llmax(height,ll_round(w*9.f/16.f));
        const S32 left = ll_round(.86f*(width-wide)), bottom=ll_round(.359f*(height-tall));
        background=LLRect(left,bottom+tall,left+wide,bottom);
        const F32 day = llmax(0.f,1.f-std::abs(p.hour-13.f)/5.8f);
        sun={w*(.70f+.031f*std::sin((p.hour-12.f)*F_TWO_PI/24.f)),
             h*(.556f+.044f*p.night+.055f*day)};
        radius=llmax(28.f,llmin(llmin(.27f*h,.207f*w),llmin((h-77.f-sun.y)/1.19f,(w-sun.x-8.f)/1.29f)));
    }

    void landscape(const M::Palette& p) const
    {
        // The four still paintings are quiet plates. Only the two adjacent
        // finishes participate in a fade, including the late-night wrap.
        static constexpr std::array<const char*,4> names =
            {"AeloMeridian_dawn","AeloMeridian_day","AeloMeridian_dusk","AeloMeridian_night"};
        const auto now=M::phase(p.hour);
        const S32 first=now.from;
        const F32 f=now.to;
        const auto from=LLUI::getUIImage(names[first]);
        const auto to=f>0.f ? LLUI::getUIImage(names[(first+1)%4]) : LLUIImagePtr{};
        AurexaProfileDraw::rounded(LLRect(0,S32(h),S32(w),0),0.f,p.sky,p.horizon);
        if (from && (!to || f<1.f)) from->draw(background,LLColor4::white);
        if (to) to->draw(background,LLColor4::white%(from ? f : 1.f));
    }

    void atmosphere(const M::Palette& p, F32 t) const
    {
        if (p.night>.02f)
        {
            // Overlapping ribbons lift from a moving lower seam, with fine
            // curtains running across the slope at different speeds.
            for (S32 k=0;k<2;++k)
            {
                const LLColor4 light=rgb(k ? 0xab97ff : 0x58e5d9);
                const F32 intensity=.34f*p.night*p.night;
                const auto base=[&](F32 u) {
                    return h*(.74f+.052f*k+.09f*std::sin(6.9f*u+.18f*t+k)+
                        .031f*std::sin(16.f*u-.3f*t+k)+.009f*std::sin(32.f*u+.44f*t));
                };
                for (S32 j=0;j<2;++j)
                {
                    begin(LLRender::TRIANGLE_STRIP);
                    for (S32 i=0;i<=144;++i)
                    {
                        const F32 u=F32(i)/144.f,y=base(u);
                        const F32 a=intensity*(.81f+.19f*std::sin(139.f*u-t))*(.52f+.46f*std::sin(11.f*u+.6f*t+k));
                        vertex({w*u,y},light%a);
                        vertex({w*(u+(j?.074f:-.01f)),y+h*(j?.13f+.043f*std::cos(9.f*u-.23f*t):-.026f)},light%0.f);
                    }
                    end();
                }
            }
            const std::array<Point,10> stars={{{.356f,.81f},{.405f,.772f},{.46f,.79f},{.504f,.731f},{.49f,.67f},
                                             {.821f,.81f},{.857f,.75f},{.905f,.773f},{.946f,.729f},{.966f,.793f}}};
            const M::Pen pen;
            for (size_t i=1;i<stars.size();++i)
                if (i!=5) pen.line(stars[i-1].x*w,stars[i-1].y*h,stars[i].x*w,stars[i].y*h,p.spark%(.26f*p.night),.25f);
            for (size_t i=0;i<stars.size();++i)
            {
                const F32 beat=p.night*(.75f+.24f*std::sin(1.8f*t+F32(i)));
                pen.halo(stars[i].x*w,stars[i].y*h,i%2?6.f:11.f,p.spark%(.5f*beat));
                pen.disc(stars[i].x*w,stars[i].y*h,i%2?1.1f:1.7f,p.spark%beat);
            }
            const F32 u=std::fmod(t,8.8f)/1.65f;
            if (t>0.f && u<1.f)
            {
                const Point a={w*(.97f-.39f*u),h*(.935f-.29f*u)};
                const F32 seen=std::sin(F_PI*u)*p.night;
                pen.line(a.x,a.y,a.x+.107f*w,a.y+.08f*h,p.spark%seen,p.spark%0.f,.6f);
                pen.halo(a.x,a.y,7.f,p.spark%seen);
            }
        }
        if (p.night<.9f)
        {
            const M::Pen pen;
            for (S32 i=0;i<7;++i)
            {
                const F32 q=std::fmod(.028f*t+.41f,1.f);
                const F32 x=w*(q*1.34f-.17f-.034f*std::abs(i-3));
                const F32 y=lake+h*(.21f+.022f*std::sin(q*8.f)-.024f*(i-3));
                const F32 span=llmin(8.f,w*.01f)*(.75f+.22f*std::cos(F32(i)));
                const F32 beat=span*.46f*std::sin(t*3.9f+i*4.1f);
                const LLColor4 wing=rgb(0x102534)%(.87f*(1.f-p.night)*ease((x/w-.44f)/.08f));
                for (F32 side : {-1.f,1.f})
                {
                    const Point joint={x+side*span*.38f,y+span*.23f};
                    pen.line(x,y-span*.21f,joint.x,joint.y,wing,.5f);
                    pen.line(joint.x,joint.y,x+side*span,y+beat,wing,wing%.4f,.4f);
                }
            }
        }
    }

    void water(const M::Palette& p, F32 t) const
    {
        // Short, broken glints shimmer independently down the path of the light.
        const LLColor4 glint=mix(rgb(0xfff5c9),rgb(0xc1ffff),p.night);
        const F32 x=w*(.644f+.084f*std::sin(.083f*t));
        const F32 y=lake-.073f*h+1.2f*std::sin(1.74f*t);
        const F32 v=llmin(h*.071f,w*.048f);
        const LLColor4 hull=rgb(0x102533);
        const M::Pen pen;
        // A glint is brightest in its middle and has no ends.
        const auto shine=[&](F32 mid,F32 d,F32 depth,const LLColor4& c,F32 half) {
            pen.line(mid-d,depth,mid,depth,c%0.f,c,half);
            pen.line(mid,depth,mid+d,depth,c,c%0.f,half);
        };
        for (S32 i=0;i<101;++i)
        {
            const F32 u=F32(i)/101.f;
            const F32 wave=std::sin(1.9f*t+103.6f*i), pulse=.5f+.5f*std::sin(t*3.6f+i*91.f);
            const F32 mid=sun.x+(.034f+.081f*u)*w*std::sin(i*38.1f)+8.f*wave;
            const F32 depth=lake-3.f-.252f*u*h+wave*2.f;
            const F32 d=(.002f+.02f*pulse)*w;
            shine(mid,d*1.5f,depth,glint%((.24f+.59f*pulse)*(1.f-u)),.4f);
        }
        for (S32 i=0;i<18;++i)
        {
            const F32 u=F32(i)/18.f;
            const F32 mid=x+.115f*v*std::sin(3.1f*t+3.6f*i);
            const F32 depth=y-v*(.125f+.59f*u);
            const F32 d=v*(.47f-.35f*u);
            shine(mid,d*1.2f,depth,(i<4?hull:glint)%(.61f*(1.f-u)),.5f);
        }

        // Sails tilt around the mast foot. The luff stays attached to the hull.
        const F32 lean=.058f*v*std::sin(1.74f*t+.25f);
        const Point head={x+lean,y+.94f*v};
        const LLColor4 cloth=rgb(0xfff8e4);
        pen.tri(x-.43f*v,y,hull,x+.43f*v,y,hull,x-.29f*v,y-.085f*v,hull);
        pen.tri(x-.29f*v,y-.085f*v,hull,x+.43f*v,y,hull,x+.3f*v,y-.085f*v,hull);
        pen.tri(head.x,head.y,p.spark,x-.32f*v,y+.092f*v,mix(cloth,M::air().glow,.35f),x-.025f*v,y+.05f*v,cloth);
        pen.tri(head.x+1.f,head.y-.142f*v,p.gold,x+.034f*v,y+.05f*v,cloth,x+.34f*v,y+.105f*v,mix(rgb(0xf3ad56),rgb(0x9be4ff),p.night));
        // A fine edge keeps the moving cloth smooth.
        pen.line(head.x,head.y,x-.32f*v,y+.092f*v,cloth%.8f,.2f);
        pen.line(head.x+1.f,head.y-.142f*v,x+.34f*v,y+.105f*v,mix(rgb(0xf3ad56),rgb(0x9be4ff),p.night)%.8f,.2f);
        pen.line(x,y,x+lean,y+v,hull,.35f);
        shine(x-.04f*v,.6f*v,y-4.f,glint%.85f,.4f);
    }

    // An astrolabe hangs in the sky with the sun or moon at its heart. Its
    // plates turn against one another, its satellites run on tilted tracks,
    // and entering the world folds all of it down into the clock.
    void orrery(const M::Palette& p, F32 t, F32 fold, const LLRect& clock, F32 opened) const
    {
        const auto& air=M::air();
        const F32 laid=M::land(opened);
        const F32 r=(radius+(clock.getWidth()*.42f-radius)*fold)*(.88f+.12f*laid);
        const Point c={sun.x+(clock.getCenterX()-sun.x)*fold,
                       sun.y+(clock.getCenterY()-sun.y)*fold+.09f*h*std::sin(fold*F_PI)};
        const LLColor4 brass=mix(p.rim,p.gold,p.light?.10f:.80f), sheen=rgb(0xfff9de);
        // The lowest arcs sink softly behind the far ridge.
        const auto seen=[&](const Point& q) { return ease((q.y-lake-h*(.045f-fold))/(.06f*h)); };
        const F32 turn=t*.06f+fold*F_PI, drawn=laid*1.06f;
        const auto curve=[&](const auto& path,const LLColor4& ink,F32 alpha,F32 half) {
            M::ribbon(161,[&](S32 i){ const Point q=path(F32(i)/160.f); return std::array<F32,2>{q.x,q.y}; },
                [&](S32 i){ const F32 u=F32(i)/160.f; return ink%(alpha*seen(path(u))*M::part((drawn-u)*10.f)); },half); };
        const auto circle=[&](F32 size) { return [&,size](F32 u){ return radial(c,size*r,F_PI_BY_TWO-F_TWO_PI*u); }; };
        M::Pen().halo(c.x,c.y,1.3f*r,mix(air.glow,rgb(0xbae5ff),p.night)%(.34f*laid));

        // The rim is a band of polished metal, and light chases round it.
        begin(LLRender::TRIANGLE_STRIP);
        for (S32 i=0;i<=160;++i)
        {
            const F32 a=F_TWO_PI*i/160.f;
            const LLColor4 polish=mix(brass,sheen,.5f+.5f*std::cos(a*5.f-turn*5.f));
            const Point edge=radial(c,.942f*r,a);
            const F32 opacity=seen(edge)*laid;
            vertex(edge,polish%((.40f+.18f*p.night)*opacity));
            vertex(radial(c,.885f*r,a),polish%(.10f*opacity));
        }
        end();
        // Each ray tapers to a point and is lit along one side only.
        {
            const M::Pen pen;
            for (S32 i=0;i<48;++i)
            {
                const F32 a=F_TWO_PI*i/48.f+.022f*t+fold*2.4f;
                const bool major=i%3==0;
                const F32 length=.49f+((major?.32f:.15f)+.035f*std::sin(a*9.f+t*.4f))*laid;
                const Point peak=radial(c,r*length,a),root=radial(c,.49f*r,a);
                const F32 opacity=seen(peak)*laid;
                for (const F32 side : {-1.f,1.f})
                {
                    const Point foot=radial(c,.49f*r,a+side*(major?.023f:.011f));
                    const auto paint=side<0.f?(major?sheen:brass):mix(brass,p.rim,.6f);
                    pen.tri(peak.x,peak.y,paint%(.9f*opacity),root.x,root.y,paint%(.75f*opacity),foot.x,foot.y,paint%(.40f*opacity));
                    pen.line(peak.x,peak.y,foot.x,foot.y,paint%(.5f*opacity),paint%(.2f*opacity),.15f);
                }
            }
            pen.line(c.x,c.y+.31f*r,c.x,c.y+1.16f*r,brass%0.f,brass%(.8f*laid),.45f);
            pen.line(c.x,c.y-.31f*r,c.x,llmax(lake+.05f*h*(1.f-fold),c.y-1.18f*r),brass%(.5f*laid),brass%0.f,.45f);
        }
        curve(circle(.378f),brass,.80f,.4f);
        curve(circle(.410f),brass,.80f,.3f);
        curve(circle(.645f),brass,.60f,.35f);
        curve(circle(.826f),brass,.80f,.3f);
        curve(circle(.927f),sheen,.90f,.6f);
        curve(circle(.957f),brass,.85f,.3f);
        curve(circle(1.f),sheen,.92f,.85f);
        {
            const M::Pen pen;
            for (S32 i=0;i<180;++i)
            {
                const F32 a=F_TWO_PI*i/180.f+fold*.7f,shown=laid*M::part((drawn-F32(i)/180.f)*8.f);
                const F32 tick=i%15==0?.09f:i%5==0?.052f:.019f;
                const Point from=radial(c,r*.966f,a),to=radial(c,r*(.965f-tick),a);
                pen.line(from.x,from.y,to.x,to.y,(i%5?brass:sheen)%((i%5?.62f:.95f)*seen(from)*shown),i%15==0?.6f:.25f);
                if (i%3==0)
                {
                    const F32 angle=a+turn*.8f;
                    const Point in=radial(c,r*.387f,angle),out=radial(c,r*(i%15?.405f:.472f),angle);
                    pen.line(in.x,in.y,out.x,out.y,sheen%(.82f*seen(in)*shown),i%15?.25f:.45f);
                }
            }
        }
        // Inclined counter-rotating tracks carry the satellites.
        const auto orbit=[&](F32 a,F32 s) {
            const F32 x=r*(s<0.f?.97f:1.29f)*std::cos(a), y=r*(s<0.f?.31f:.40f)*std::sin(a);
            const F32 tilt=(s<0.f?-.55f:.37f)+.04f*std::sin(.22f*t)+fold*1.75f;
            return Point{c.x+x*std::cos(tilt)-y*std::sin(tilt),c.y+x*std::sin(tilt)+y*std::cos(tilt)};
        };
        for (const F32 s : {-1.f,1.f})
        {
            // The track glows just behind the satellite, so you see it travel.
            const F32 at=.85f+s*turn*3.f;
            M::ribbon(161,[&](S32 i){ const Point q=orbit(at-s*F_TWO_PI*F32(i)/160.f,s); return std::array<F32,2>{q.x,q.y}; },
                [&](S32 i){ const F32 u=F32(i)/160.f; return mix(brass,sheen,M::part(1.f-u*3.f))%((.55f+.4f*M::part(1.f-u*3.f))*laid*seen(orbit(at-s*F_TWO_PI*u,s))); },.5f);
            const Point ball=orbit(at,s);
            const F32 size=(s<0.f?.041f:.056f)*r,shown=laid*seen(ball);
            const M::Pen pen;
            pen.halo(ball.x,ball.y,size*2.6f,sheen%(.75f*shown));
            pen.disc(ball.x,ball.y,size,sheen%shown,mix(s<0.f?p.spark:p.gold,p.rim,.35f)%shown);
            pen.ring(ball.x,ball.y,1.41f*size,1.41f*size,brass%shown,.45f);
        }
        {
            const M::Pen pen;
            pen.halo(c.x,c.y+1.14f*r,.13f*r,air.glow%(.7f*laid));
            pen.stone(c.x,c.y+1.14f*r,llmax(6.f,.06f*r),sheen%laid,p.rim%laid,p.shade%(.7f*laid));
            for (S32 i=0;i<3;++i)
            {
                // Night-blue roundels are set at the quarters of the rim.
                const Point q=radial(c,r,F_PI_BY_TWO*i+fold*F_PI);
                const F32 shown=laid*seen(q);
                pen.disc(q.x,q.y,.092f*r,mix(brass,sheen,.4f)%shown,p.rim%shown);
                pen.disc(q.x,q.y,.076f*r,rgb(0x102533)%shown);
                pen.ring(q.x,q.y,.064f*r,.064f*r,sheen%(.7f*shown),.25f);
                pen.stone(q.x,q.y,.052f*r,sheen%shown,p.gold%shown,p.rim%shown);
            }
            for (S32 i=1;i<=11;++i)
            {
                if (i%3==0) continue;
                const Point q=radial(c,r,F_TWO_PI*i/12.f+fold*F_PI);
                pen.stone(q.x,q.y,llmax(4.f,.032f*r),sheen%(laid*seen(q)),p.gold%(laid*seen(q)),p.rim%(laid*seen(q)));
            }
        }
        if (fold<.5f && r>98.f)
        {
            static constexpr const char* figures[]={"II","I","XI","X","VIII","VII","V","IV"};
            S32 n=0;
            for (const S32 i : {1,2,4,5,7,8,10,11})
            {
                const Point q=radial(c,.87f*r,F_TWO_PI*i/12.f);
                if (q.y>lake+.09f*h)
                {
                    const S32 x=ll_round(q.x),y=ll_round(q.y);
                    AurexaProfileDraw::Placed type{F32(x),F32(y),i*30.f-90.f,1.f,1.f,F32(x),F32(y)};
                    text(figures[n],x+1,y-1,rgb(0x071020)%((.53f-fold)*laid),true,27,1);
                    text(figures[n],x,y,sheen%((1.f-2.f*fold)*laid),true,27,1);
                }
                ++n;
            }
        }

        // The sun's bright limb recedes into a crescent as the night comes on.
        const F32 body=r*.289f;
        M::luminary(c.x,c.y,body*.92f,laid,1.30f+.06f*std::sin(t*1.1f),.55f,t*.05f);
        {
            const M::Pen pen;
            pen.ring(c.x,c.y,body,body,sheen%(.75f*laid),.4f);
            pen.ring(c.x,c.y,body*1.15f,body*1.15f,brass%(.85f*laid),.6f);
            static constexpr std::array<F32,5> start={-2.55f,-1.3f,-.3f,2.88f,-.78f};
            static constexpr std::array<F32,5> reach={.823f,.642f,.38f,.642f,.823f};
            for (S32 i=0;i<5;++i)
            {
                const Point q=radial(c,r*reach[size_t(i)],-start[size_t(i)]+(i%2?-.066f:.086f)*t+fold*F_PI);
                const F32 shown=laid*seen(q);
                if (i==0)
                {
                    pen.halo(q.x,q.y,.13f*r,sheen%(.5f*shown));
                    pen.disc(q.x,q.y,.066f*r,sheen%shown);
                    pen.disc(q.x+.018f*r,q.y+.010f*r,.054f*r,rgb(0x314653)%shown);
                    pen.ring(q.x,q.y,.108f*r,.108f*r,sheen%(.92f*shown),.4f);
                }
                else
                {
                    pen.halo(q.x,q.y,.075f*r,sheen%(.7f*shown));
                    pen.disc(q.x,q.y,.020f*r,sheen%shown);
                    if (i==1 || i==4) pen.glint(q.x,q.y,r*(.063f+.026f*std::sin(1.87f*t+2.36f*i)),sheen%shown);
                }
            }
        }
    }
};

class AeloMeridianHome final : public LLPanel
{
    using Icon=AeloIcons::Icon;
    enum Key : S32 {
        Profile, Local, Region, Dawn, Day, Dusk, Night, Cycle, Notices, Pause,
        Search, Map, People, Photo, Parcel, Enter, Home, Inventory, Outfits,
        Dial, Chat, Sky, Tools, Count
    };
    LLFloaterAurexaHome& mOwner;
    std::array<LLButton*,Count> mKeys{};
    static constexpr std::array<F32,4> hours={6.25f,12.5f,18.7f,23.25f};
    F64 mLast=0., mNextCheck=0.;
    F32 mTime=0.f, mFold=0.f, mOpened=0.f;
    S32 mSlot=0;
    F32 mLantern=0.f;
    bool mAnimate=false, mLeaving=false, mPaused=false, mAlerts=false;

public:
    explicit AeloMeridianHome(LLFloaterAurexaHome& owner)
        : LLPanel(LLPanel::Params()), mOwner(owner)
    {
        setName("meridian_home");
        setMouseOpaque(true);
        setFocusRoot(true);
        static constexpr std::array<const char*,Count> labels = {
            "Your profile", "Follow your local clock", "Follow the region sky",
            "Dawn · 06:15", "Day · 12:30", "Dusk · 18:42", "Night · 23:15",
            "Preview a full day", "Notifications", "Pause motion",
            "Search Aelo", "World map", "People", "Photo Studio", "Places",
            "Enter world", "Home · return to local time", "Inventory", "Outfits",
            "Drag the rim to set the time, or use the arrow keys. Press the center for live time.",
            "Conversations", "Sky and lighting", "Toolbar tools"
        };
        for (S32 i=0; i<Count; ++i)
        {
            LLButton::Params params;
            params.name(labels[i]); params.label(labels[i]); params.tool_tip(labels[i]);
            params.tab_stop(true); params.hover_hand_cursor(true);
            auto* button=LLUICtrlFactory::create<LLButton>(params);
            mKeys[i]=button;
            addChild(button);
            button->setClickedCallback([this,i](LLUICtrl*,const LLSD&){ activate(i); });
        }
    }

    bool handleMouseDown(S32 x,S32 y,MASK mask) override
    {
        const LLRect& box=mKeys[Dial]->getRect();
        if (!mLeaving && box.pointInRect(x,y))
        {
            const F32 r=box.getWidth()*.5f;
            const F32 d=std::hypot(F32(x-box.getCenterX()), F32(y-box.getCenterY()));
            if (d>r*.55f && d<=r)
            {
                mKeys[Dial]->setFocus(true);
                gFocusMgr.setMouseCapture(this);
                setAngle(x,y);
                return true;
            }
        }
        return LLPanel::handleMouseDown(x,y,mask);
    }

    bool handleHover(S32 x,S32 y,MASK mask) override
    {
        if (!hasMouseCapture()) return LLPanel::handleHover(x,y,mask);
        setAngle(x,y);
        return true;
    }

    bool handleMouseUp(S32 x,S32 y,MASK mask) override
    {
        if (!hasMouseCapture()) return LLPanel::handleMouseUp(x,y,mask);
        setAngle(x,y);
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    bool handleKeyHere(KEY key,MASK mask) override
    {
        if (mKeys[Dial]->hasFocus() && !mask && !mLeaving &&
            (key==KEY_LEFT || key==KEY_RIGHT || key==KEY_DOWN || key==KEY_UP))
        {
            AeloMeridianClock::setHour(M::palette().hour+((key==KEY_RIGHT||key==KEY_UP)?.25f:-.25f),false);
            return true;
        }
        return LLPanel::handleKeyHere(key,mask);
    }

    void draw() override
    {
        const LLRect area=getLocalRect();
        const S32 w=area.getWidth(),h=area.getHeight();
        if (w<415 || h<322) return;
        const F64 now=LLFrameTimer::getElapsedSeconds();
        const F32 dt=F32(llclamp(now-mLast,0.,.07));
        if (now-mLast>1.) { mLeaving=false; mFold=mOpened=0.f; }
        mLast=now;
        if (now>=mNextCheck)
        {
            mNextCheck=now+1.;
            const auto channel=LLNotifications::instance().getChannel("Visible");
            mAlerts=channel && channel->size()>0;
        }
        mAnimate=motionAllowed() && !mPaused && gFocusMgr.getAppHasFocus();
        if (mAnimate)
        {
            AeloAppearance::premiumArtPainted=true;
            mTime+=dt;
        }
        mOpened=mAnimate ? llmin(1.f,mOpened+dt*.85f) : 1.f;
        if (mLeaving) mFold=mAnimate ? llmin(1.f,mFold+dt*1.55f) : 1.f;
        const auto& p=M::palette();
        const LLLocalClipRect clip(area);
        const bool compact=h<472 || w<600;
        const S32 cy=compact?44:60;
        const LLRect clock=square(w/2,cy,cy-5);
        const View scene(w,h,p);
        scene.landscape(p);
        scene.atmosphere(p,mTime);
        scene.water(p,mTime);
        scene.orrery(p,mTime,ease(mFold),clock,mOpened);
        const LLColor4 shade=rgb(0x091528);
        fadeBand(0.f,.312f*w,F32(h),shade%.58f,shade%.55f);
        fadeBand(.312f*w,.59f*w,F32(h),shade%.55f,shade%0.f);
        header(w,h,p);
        rail(w,h,p);
        title(w,h,p);
        dock(w,clock,p);
        for (const auto* button:mKeys)
        {
            if (!button->hasFocus()) continue;
            const LLRect focus=button->getRect();
            const bool onPainting=button==mKeys[Parcel] || button==mKeys[Enter];
            outline(focus,.5f*llmin(focus.getWidth(),focus.getHeight()),onPainting?M::air().ivory:p.accent);
        }
        if (mFold>=1.f)
        {
            mLeaving=false;
            mFold=0.f;
            doOnIdleOneTime([handle=getHandle()] {
                auto* panel=dynamic_cast<AeloMeridianHome*>(handle.get());
                if (panel && panel->isInVisibleChain() && AeloNativePremium::isMeridian(AurexaGlass::presentation()))
                    panel->mOwner.closeFloater();
            });
        }
        gGL.color4f(1.f,1.f,1.f,1.f);
    }

private:
    static bool motionAllowed()
    {
        return AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion;
    }
    void setAngle(S32 x,S32 y)
    {
        const LLRect& box=mKeys[Dial]->getRect();
        const F32 dx=F32(x-box.getCenterX()),dy=F32(y-box.getCenterY());
        if (dx*dx+dy*dy<64.f) return;
        const F32 hour=M::wrap(std::atan2(dx,dy)*24.f/F_TWO_PI);
        if (AeloMeridianClock::mode()!=AeloMeridianClock::Fixed || std::abs(hour-M::palette().hour)>.0001f)
            AeloMeridianClock::setHour(hour,false);
    }
    void activate(S32 key)
    {
        namespace C=AeloMeridianClock;
        if (!AeloNativePremium::isMeridian(AurexaGlass::presentation()) || mLeaving) return;
        switch (key)
        {
        case Local: case Dial: case Home: C::setMode(C::Local); break;
        case Region: C::setMode(C::Region); break;
        case Dawn: case Day: case Dusk: case Night: C::setHour(hours[key-Dawn],mAnimate); break;
        case Cycle:
            if (C::mode()==C::Tour) C::setHour(M::palette().hour,false);
            else if (motionAllowed() && !mPaused) C::setMode(C::Tour);
            break;
        case Pause:
            if (motionAllowed())
            {
                mPaused=!mPaused;
                if (mPaused && C::mode()==C::Tour) C::setHour(M::palette().hour,false);
                mKeys[Pause]->setToolTip(std::string(mPaused?"Resume motion":"Pause motion"));
            }
            break;
        case Enter:
            if (mAnimate) mLeaving=true;
            else mOwner.closeFloater();
            break;
        case Profile: LLAvatarActions::showProfile(gAgentID); break;
        case Search: LLFloaterAeloSearchEverything::show(); break;
        case Notices: LLFloaterReg::showInstance("notification_well_window"); break;
        case Map:
            if (!AurexaRLV::blocked("showloc") && !AurexaRLV::blocked("showworldmap"))
                LLFloaterReg::showInstance("world_map");
            break;
        case People: LLFloaterReg::showInstance("aelo_people"); break;
        case Photo: LLFloaterReg::showInstance("aelo_photo_studio"); break;
        case Parcel:
            if (!AurexaRLV::blocked("showloc")) LLFloaterReg::showInstance("places");
            break;
        case Inventory: LLFloaterReg::showInstance("aelo_inventory_flow"); break;
        case Outfits: LLFloaterReg::showInstance("appearance"); break;
        case Chat: LLFloaterReg::showInstance("im_container"); break;
        case Sky: LLFloaterReg::showInstance("aurexa_environment"); break;
        case Tools: LLFloaterReg::showInstance("aurexa_toolbar_tools"); break;
        }
    }
    bool place(S32 key,const LLRect& area)
    {
        auto* button=mKeys[key];
        if (button->getRect()!=area) button->setShape(area);
        return button->getEnabled() &&
            (button->hasMouseCapture() || button->hasFocus() || AeloRPDraw::hovered(this,button));
    }
    static void fill(const LLRect& area,F32 radius,const LLColor4& color)
    {
        AurexaProfileDraw::rounded(area,radius,color,color);
    }
    F32 glide(const void* owner,Part channel,F32 target,AeloFluid::Feel response) const
    {
        return mAnimate ? M::glide(owner,channel,target,response) : target;
    }
    struct Feel { F32 over,on; M::Beat beat; };
    Feel feel(S32 key,bool hot,bool on) const
    {
        return {M::part(glide(mKeys[key],Part::Low,hot?1.f:0.f,AeloFluid::quick)),
            llmax(0.f,glide(mKeys[key],Part::On,on?1.f:0.f,AeloFluid::springy)),
            mAnimate ? M::beat(mKeys[key],hot,false,on) : M::Beat{}};
    }
    // A medallion on enamel, set as it is on the HUD.
    void orb(S32 key,S32 x,S32 y,S32 r,Icon icon,S32 size,bool hot,bool on=false) const
    {
        auto* button=mKeys[size_t(key)];
        const auto f=feel(key,hot,on);
        const F32 down=M::part(glide(button,Part::Press,button->hasMouseCapture()?1.f:0.f,AeloFluid::quick));
        const Scene::Touch touch{f.over,f.on,down,false,button->getEnabled()?1.f:.45f,f.beat.entered,f.beat.struck,.85f};
        const auto tone=Scene::medal(F32(x),F32(y),r-.5f,Scene::Cut::Round,touch,mTime);
        AeloRPDraw::icon(icon,square(x,y,size+Scene::pop(touch,size)),tone,1.75f);
    }
    // Two waves of engraving meet at a small stone.
    void filigree(S32 left,S32 right,S32 y,const M::Palette& p) const
    {
        if (right-left<40) return;
        const F32 x=.5f*(left+right),reach=.5f*(right-left)-9.f,v=F32(y);
        const auto ink=p.light?mix(p.rim,p.accent,.35f):p.gold;
        for (const F32 side : {-1.f,1.f}) for (const F32 way : {-1.f,1.f})
            M::ribbon(33,[&](S32 i){ const F32 u=F32(i)/32.f; return std::array<F32,2>{x+side*(8.f+reach*u),v+way*3.2f*std::sin(u*F_PI*3.f)*(1.f-.55f*u)}; },
                [&](S32 i){ const F32 u=F32(i)/32.f; return mix(ink,p.spark,.6f*M::bump((u-std::fmod(mTime*.16f+.5f*way,1.4f))/.14f))%(.95f*(1.f-u*u)); },.35f);
        const M::Pen pen;
        pen.ring(x,v,6.f,6.f,ink,.35f);
        pen.stone(x,v,4.6f+.3f*std::sin(mTime*1.7f+x),p.light?p.accent:p.spark,p.rim,p.face%0.f);
    }
    void header(S32 w,S32 h,const M::Palette& p)
    {
        namespace C=AeloMeridianClock;
        const S32 y=h-(h<460?32:40),r=h<460?22:27;
        const S32 margin=w<600?9:16;
        const LLRect bar(margin,y+r,w-margin,y-r);
        M::plate(bar,F32(r));
        M::gleam(F32(bar.mLeft+r),F32(bar.mRight-r),F32(bar.mTop)-.5f,mTime,1.f);
        const S32 cell=llclamp((w-220)/7,30,68);
        const S32 l=(w-cell*7)/2,right=l+7*cell;
        const bool wide=cell>=63;
        const S32 cap=llmin(r-6,19);
        const S32 mode=C::mode();
        static constexpr std::array<Icon,7> icons={
            Icon::Clock,Icon::Web,Icon::None,Icon::Sky,Icon::None,Icon::Moon,Icon::Play};
        static constexpr std::array<const char*,7> labels={"Live","Region","Dawn","Day","Dusk","Night","24h"};
        mKeys[Cycle]->setEnabled(motionAllowed() && !mPaused);
        mKeys[Cycle]->setToolTip(std::string(!motionAllowed()?"Enable theme motion to preview a day":
            mPaused?"Resume motion to preview a day":mode==C::Tour?"Hold the current sky":"Preview a full day"));
        mKeys[Pause]->setEnabled(motionAllowed());
        const auto chosen=[&](S32 key) {
            return (key==Local && mode==C::Local) || (key==Region && mode==C::Region) ||
                (key==Cycle && mode==C::Tour) || (mode==C::Fixed && key>=Dawn && key<=Night &&
                std::abs(p.hour-hours[size_t(key-Dawn)])<.04f);
        };
        // The choices lie in a channel cut into the enamel.
        AurexaProfileDraw::rounded(LLRect(l-3,y+cap+1,right+3,y-cap-1),F32(cap+1),mix(p.rim,p.gold,.35f),mix(p.rim,p.gold,.7f));
        AurexaProfileDraw::rounded(LLRect(l-2,y+cap,right+2,y-cap),F32(cap),mix(p.face,p.shade,.9f),mix(p.face,p.raised,.3f));
        // One capsule slides from choice to choice, and fades between hours.
        S32 slot=-1;
        for (S32 i=0;i<7;++i) if (chosen(Local+i)) slot=i;
        if (slot>=0) mSlot=slot;
        const F32 here=glide(&mSlot,Part::High,F32(mSlot),AeloFluid::smooth);
        const F32 pill=M::part(glide(&mSlot,Part::Show,slot>=0?1.f:0.f,AeloFluid::quick));
        if (pill>.01f)
        {
            const F32 x=l+(here+.5f)*cell,reach=llmin(cell*.5f-1.f,wide?40.f:F32(cap-1));
            const auto& air=M::air();
            M::halo(x,F32(y),cap*2.2f,mix(p.accent,air.glow,.5f)%(.25f*pill));
            AurexaProfileDraw::rounded(LLRect(ll_round(x-reach),y+cap-2,ll_round(x+reach),y-cap+2),F32(cap-2),
                p.accent%pill,mix(p.accent,air.haze,.22f)%pill);
        }
        for (S32 i=0;i<7;++i)
        {
            const S32 key=Local+i;
            const LLRect box(l+i*cell+1,y+cap-2,l+(i+1)*cell-1,y-cap+2);
            const bool hot=place(key,box);
            const bool on=chosen(key);
            const auto f=feel(key,hot && mKeys[key]->getEnabled(),on);
            if (f.over>.01f && !on) fill(box,F32(cap-2),p.accent%(.13f*f.over));
            const LLColor4 ink=mKeys[key]->getEnabled()?mix(mix(p.ink,p.accent,f.over),p.face,M::part(1.f-std::abs(here-F32(i))*1.6f)*pill):p.muted%.58f;
            const S32 cx=box.getCenterX();
            const S32 ix=wide && key!=Region ? box.mLeft+13 : cx;
            if (key==Dawn || key==Dusk) Scene::halfSun(F32(ix),F32(y),key==Dawn,ink);
            else AeloRPDraw::icon(on && key==Cycle?Icon::Pause:icons[i],square(ix,y,8),ink,1.6f);
            if (wide && key!=Region) text(labels[i],ix+11,y,ink,on,cell-25);
        }

        const S32 x=margin+19;
        const bool brand=place(Profile,LLRect(margin+4,y+cap,llmin(x+154,l-4),y-cap));
        // The mark is the sky of this hour, with two moons going round it.
        const auto& air=M::air();
        {
            const M::Pen pen;
            pen.disc(F32(x+3),F32(y),11.5f,mix(p.rim,p.gold,.5f),p.rim);
            pen.disc(F32(x+3),F32(y),10.4f,air.zenith,mix(air.zenith,air.haze,.75f));
            for (const F32 a : {.82f,3.96f})
            {
                const Point moon=radial({x+3.f,F32(y)},11.f,mTime*.66f+a);
                pen.disc(moon.x,moon.y,a<1.f?2.9f:2.2f,p.rim);
                pen.disc(moon.x,moon.y,a<1.f?2.f:1.4f,p.spark);
            }
        }
        M::luminary(F32(x+3),F32(y)+.5f,4.2f,1.f,.6f,.8f,mTime*.1f);
        const F32 welcome=feel(Profile,brand,false).over;
        serif("aelo",x+21,y,42,23,mix(p.ink,p.accent,welcome));
        if (l-x>156)
        {
            text("M E R I D I A N",x+72,y,p.accent,true,82);
            filigree(x+158,l-10,y,p);
        }
        const S32 pause=bar.mRight-24,notice=pause-36;
        const bool running=motionAllowed() && !mPaused;
        for (S32 i=0;i<2;++i)
        {
            const S32 cx=i?pause:notice;
            const bool hot=place(Notices+i,square(cx,y,16));
            orb(Notices+i,cx,y,16,i?(running?Icon::Pause:Icon::Play):Icon::Bell,9,hot);
        }
        if (mAlerts)
        {
            const M::Pen pen;
            pen.disc(F32(notice+7),F32(y+7),4.8f,p.face);
            pen.disc(F32(notice+7),F32(y+7),3.5f,rgb(0xfb9942));
        }
        if (notice-right>=114)
        {
            std::string amount="••••";
            if (gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar"))
            {
                amount=std::to_string(gStatusBar->getBalance());
                for (S32 i=S32(amount.size())-3;i>0;i-=3) amount.insert(size_t(i),",");
            }
            text(AeloWallet::shown("L$ "+amount),notice-28,y,p.ink,true,llmin(89,notice-right-33),2);
            filigree(right+12,notice-117,y,p);
        }

        // A bowed 24-hour scale hangs from the bar, and the sun is where you
        // are in the day.
        const F32 span=F32(cell*7),foot=F32(bar.mBottom)+1.f,deep=h<460?8.f:11.f;
        const auto bow=[&](F32 u) { return std::array<F32,2>{l+span*u,foot-deep*std::sin(F_PI*u)}; };
        begin(LLRender::TRIANGLE_STRIP);
        for (S32 i=0;i<=64;++i)
        {
            const auto q=bow(F32(i)/64.f);
            vertex({q[0],foot+1.f},mix(p.face,p.shade,.35f));
            vertex({q[0],q[1]},p.face);
        }
        end();
        Scene::rail(81,[&](S32 i){ return bow(F32(i)/80.f); },[&](S32 i){ const F32 u=F32(i)/80.f; return .5f+4.4f*u*(1.f-u); },std::fmod(mTime*.08f,1.f)*1.5f-.25f,2.f);
        {
            const M::Pen pen;
            for (S32 i=2;i<95;++i)
            {
                const auto q=bow(F32(i)/96.f);
                const F32 length=(i%4?3.6f:6.6f)*std::sin(F_PI*i/96.f);
                pen.line(q[0],q[1]+2.f,q[0],q[1]+2.f+length,mix(p.rim,p.accent,i%4?.2f:.8f)%(i%4?.6f:.9f),.22f);
            }
        }
        const auto at=bow(p.hour/24.f);
        M::luminary(at[0],at[1],5.6f,M::part(llmin(p.hour,24.f-p.hour)*2.f),1.1f,1.1f,mTime*.1f);
    }

    void rail(S32 w,S32 h,const M::Palette& p)
    {
        const bool compactHome=w<600 || h<460;
        const S32 x=compactHome?29:43,r=compactHome?19:26;
        const S32 cy=h/2-(h<500?0:8);
        const S32 step=llclamp((h-187)/4,31,46);
        const S32 half=step*2+(compactHome?4:8);
        // Feathers of gold open above and below the case, behind a jewel.
        for (const F32 side : {-1.f,1.f})
        {
            const F32 gemY=cy+side*(half+4.f);
            for (S32 k=-3;k<=3;++k)
            {
                const F32 lean=F32(k)*.36f,rise=r*(1.02f-.085f*k*k)*(.5f+.5f*M::land(mOpened)),sway=.03f*std::sin(mTime*1.1f+k);
                const auto vane=[&](S32 i) {
                    const F32 u=F32(i)/14.f,a=lean*(1.f+.5f*u)+sway*u;
                    return std::array<F32,2>{x+rise*u*std::sin(a),gemY-side*4.f+side*rise*u*std::cos(a)}; };
                begin(LLRender::TRIANGLE_STRIP);
                for (S32 i=0;i<=14;++i)
                {
                    const F32 u=F32(i)/14.f,wide=r*.115f*std::sin(F_PI*std::sqrt(u));
                    const auto q=vane(i);
                    vertex({q[0]-wide,q[1]},mix(p.rim,p.spark,.35f+.3f*std::sin(4.f*u-mTime*1.4f+k)));
                    vertex({q[0]+wide,q[1]},mix(p.rim,p.shade,.25f));
                }
                end();
                M::ribbon(15,vane,[&](S32 i){ return mix(p.gold,p.spark,.5f+.5f*std::sin(4.f*F32(i)/14.f-mTime*1.4f+k)); },.35f);
            }
        }
        M::plate(LLRect(x-r,cy+half,x+r,cy-half),F32(r));
        for (const F32 side : {-1.f,1.f}) Scene::jewel(F32(x),cy+side*(half+1.f),compactHome?6.f:8.f,mTime);
        static constexpr std::array<Icon,4> icons={Icon::Search,Icon::Map,Icon::People,Icon::Photo};
        for (S32 i=0;i<4;++i)
        {
            const S32 mid=cy+step*2-step/2-i*step;
            const S32 reach=llmin(step/2,r-3);
            const bool hot=place(Search+i,square(x,mid,reach));
            orb(Search+i,x,mid,reach,icons[i],10,hot);
        }
    }

    void title(S32 w,S32 h,const M::Palette& p)
    {
        const bool compactHome=w<600 || h<460;
        const S32 x=llmax(compactHome?65:89,ll_round(.119f*w));
        const S32 width=ll_round(.468f*w)-x;
        const S32 cy=ll_round(.587f*h);
        const S32 size=llclamp(ll_round(llmin(.14f*h,.088f*w)),30,90);
        const S32 top=cy+size/2+(compactHome?10:16);
        const LLColor4 ivory=rgb(0xfff8e9);
        const LLColor4 glowInk=mix(ivory,p.gold,.68f);
        const F32 hour=p.hour;
        const char* phase=hour<4.8f?"MIDNIGHT":hour<7.8f?"ROSE DAWN":hour<11.f?"MORNING":
                          hour<15.5f?"HIGH SUN":hour<18.f?"GOLDEN HOUR":hour<19.7f?"SUNSET":
                          hour<21.25f?"BLUE HOUR":"MOONLIGHT";
        const S32 minutes=llclamp(S32(std::floor(hour*60.f+.0005f)),0,1439);
        const auto time=llformat("%02d:%02d",minutes/60,minutes%60);
        if (width>=183)
        {
            const M::Pen pen;
            pen.line(F32(x),F32(top),F32(x+26),F32(top),glowInk%0.f,glowInk,.5f);
            pen.halo(x+30.f,F32(top),8.f,glowInk%.6f);
            pen.stone(x+30.f,F32(top),4.6f,ivory,p.gold,p.rim%.5f);
        }
        const S32 offset=width>=183?40:0;
        text(std::string(phase)+"  ·  "+time,x+offset,top,glowInk,true,width-offset);
        const auto* region=AurexaRLV::blocked("showloc") ? nullptr : gAgent.getRegion();
        const std::string placeName=region?region->getName():"Welcome";
        serif(placeName,x+1,cy-2,width,size,rgb(0x071423)%.40f);
        serif(placeName,x,cy,width,size,ivory);
        std::string parcel=region?LLViewerParcelMgr::getInstance()->getAgentParcelName():"";
        if (parcel.empty()) parcel="Places";
        const S32 location=cy-size/2-(compactHome?8:13);
        const bool hover=place(Parcel,LLRect(x,location+13,x+width,location-13));
        AeloRPDraw::icon(Icon::Pin,square(x+8,location,8),hover?p.gold:ivory);
        text(parcel,x+22,location,hover?p.gold:ivory,false,width-22,0,false);

        const S32 y=location-(compactHome?40:59);
        const S32 r=compactHome?18:22;
        const LLRect enter(x,y+r,x+llmin(width,150),y-r);
        const bool hot=place(Enter,enter);
        const auto f=feel(Enter,hot,false);
        const auto ink=rgb(0x112234);
        M::halo(F32(enter.getCenterX()),F32(y-4),enter.getWidth()*.62f,M::air().glow%(.16f+.34f*f.over));
        AurexaProfileDraw::rounded(enter,F32(r),mix(p.gold,ivory,.6f),p.rim);
        LLRect seat(enter); seat.stretch(-2);
        AurexaProfileDraw::rounded(seat,r-2.f,mix(p.spark,ivory,.35f+.65f*f.over),mix(p.gold,p.spark,f.over));
        M::gleam(F32(enter.mLeft+r),F32(enter.mRight-r),F32(enter.mTop)-.5f,mTime,1.f);
        M::sparks(F32(enter.getCenterX()),F32(y),enter.getWidth()*.34f,52.f,f.beat.struck,1.f,20);
        text("Enter world",x+(compactHome?14:22),y,ink,true,enter.getWidth()-(compactHome?42:56),0,false);
        AeloRPDraw::icon(Icon::Forward,square(enter.mRight-24+ll_round(3.f*f.over),y,8),ink,2.1f);
    }

    void dock(S32 w,const LLRect& clock,const M::Palette& p)
    {
        const S32 cy=clock.getCenterY();
        const S32 half=llmin(w/2-16,352);
        const S32 depth=cy<50?26:34;
        const LLRect tray(w/2-half,cy+depth,w/2+half,cy-depth);
        M::tray(tray,clock,mTime);
        bool any=false;
        const S32 shoulder=llmin(83,half/5);
        const S32 gap=llmax(clock.getWidth()/2+7,shoulder);
        const S32 cell=(half-gap-17)/3;
        static constexpr std::array<Icon,6> icons={
            Icon::Home,Icon::Folder,Icon::Outfit,Icon::Chat,Icon::Sky,Icon::Apps};
        static constexpr std::array<const char*,6> labels={
            "Home","Inventory","Outfits","Chat","Sky","Tools"};
        for (S32 i=0;i<6;++i)
        {
            const S32 left=i<3?w/2-gap-cell*(3-i):w/2+gap+cell*(i-3);
            const LLRect area(left,cy+depth-5,left+cell,cy-depth+5);
            const bool hot=place(i<3?Home+i:Chat+(i-3),area);
            const S32 key=i<3?Home+i:Chat+(i-3),cx=area.getCenterX();
            const auto f=feel(key,hot,false);
            if (hot) { any=true; mLantern=F32(cx); }
            if (f.over>.01f)
            {
                LLRect wash=area;
                wash.stretch(-2);
                AurexaProfileDraw::rounded(wash,llmin(14.f,wash.getHeight()*.5f),p.accent%(.06f*f.over),p.accent%(.20f*f.over));
            }
            const bool words=cell>=66 && depth>=32;
            M::sparks(F32(cx),F32(cy+(words?9:0)),9.f,26.f,f.beat.struck,.85f,12);
            AeloRPDraw::icon(icons[i],square(cx,cy+(words?9:0)+ll_round(2.f*f.over),10),i==0?p.accent:mix(p.ink,p.accent,f.over),1.8f);
            if (words) text(labels[i],cx,cy-13,i==0?p.accent:mix(p.ink,p.accent,f.over),i==0,cell-2,1);
        }
        const F32 lit=M::part(glide(&mLantern,Part::Show,any?1.f:0.f,AeloFluid::quick));
        Scene::lantern(glide(&mLantern,Part::High,mLantern,AeloFluid::smooth),F32(tray.mTop)-1.f,lit);
        const bool turn=place(Dial,clock);
        Scene::watch(clock,feel(Dial,turn,false).over,
            glide(mKeys[Dial],Part::Press,hasMouseCapture()?1.f:0.f,AeloFluid::springy),mTime,
            mAnimate ? M::beat(&mFold,turn,hasMouseCapture() || mKeys[Dial]->hasMouseCapture(),false).struck : 9.f,.85f);
    }
};
} // namespace MeridianHomeArt
using MeridianHomeArt::AeloMeridianHome;
} // anonymous namespace
