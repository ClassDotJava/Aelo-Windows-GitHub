/** Sidekick's flight rig, projection lens and programmable visor.
 * SPDX-License-Identifier: LGPL-2.1-only
 */
#pragma once

#include "llaeloappearance.h"
#include "llimagegl.h"
#include "lltexture.h"
#include "lluiimage.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include <cmath>
#include <string>
#include <utility>

namespace AeloSidekickArt
{
// Cross the crown and return. A single pass, slow drift or tiny jitter shouldn't
// count as petting. Distances are fractions of the bot's current screen size.
struct Petting
{
    S32 side=0, passes=0;
    F64 first=0., until=0.;
    bool stroke(F64 now,F32 x,F32 y,bool available)
    {
        if (!available || now-first>1.5 || now<until) side=passes=0;
        if (!available || now<until || y<-.06f || y>.39f || std::abs(x)>.39f || std::abs(x)<.075f)
            return now<until;
        const S32 next=x<0.f?-1:1;
        if (!side) first=now;
        else if (side!=next && ++passes==2) until=now+2.;
        side=next;
        return now<until;
    }
};

inline LLColor4 glow()
{
    static LLCachedControl<std::string> choice(gSavedSettings,"AeloSidekickGlow","mint");
    const auto& name = choice();
    return AeloAppearance::rgb(name=="rose" ? 0xff79ad : name=="gold" ? 0xffc65b :
        name=="violet" ? 0xbd99ff : 0x58ffec);
}

namespace Flight
{
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
using Point = LLVector2;

// The viewer caches local textures by their file URL. Request a mip chain
// before the UI wrapper makes its first lookup, otherwise the 1254px shell
// would be sampled directly even at the folded companion's smallest size.
// LLUI still owns the image, the NPOT clipping callback and GL teardown.
struct Plate
{
    const std::string path;
    enum class State { Cold, Requested, Missing };
    State state = State::Cold;
    LLUIImagePtr get()
    {
        if (state == State::Missing) return nullptr;
        if (state == State::Cold)
        {
            auto* texture = LLViewerTextureManager::getFetchedTextureFromFile(
                path, FTT_LOCAL_FILE, MIPMAP_YES, LLGLTexture::BOOST_UI);
            if (!texture) return nullptr;
            if (texture->getUrl().empty())
            {
                // A missing file returns the shared fallback texture. Leave
                // it untouched and avoid repeating a file lookup each frame.
                state = State::Missing;
                return nullptr;
            }
            texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
            state = State::Requested;
        }
        const auto image = LLUI::getUIImage(path);
        if (!image || !image->getImage()) return nullptr;
        const auto* gl = image->getImage()->getGLTexture();
        if (!gl || !gl->getHasGLTexture()) return nullptr;
        return image;
    }
};

inline LLColor4 shellTint()
{
    static LLCachedControl<std::string> choice(gSavedSettings,"AeloSidekickShell","porcelain");
    const auto& name = choice();
    return rgb(name=="blush" ? 0xffb3cc : name=="midnight" ? 0x465481 : 0xffffff);
}

// The same number for the same step, so nothing idle repeats on a beat.
inline F32 chance(F32 step)
{
    const F32 v=std::sin(step*127.1f+3.7f)*4375.85f;
    return v-std::floor(v);
}
// Out past the end and back: how something light arrives.
inline F32 arrive(F32 t)
{
    const F32 u=llclamp(t,0.f,1.f)-1.f;
    return 1.f+2.4f*u*u*u+1.4f*u*u;
}

// What the companion feels. Every pose is a spring on its way somewhere, so
// a drag, a tap or a change of mood never snaps from one picture to the next.
struct Life
{
    struct Spring
    {
        F32 at=0.f, speed=0.f;
        void pull(F32 to,F32 stiff,F32 drag,F32 h) { speed+=((to-at)*stiff-speed*drag)*h; at+=speed*h; }
        void rest(F32 to) { at=to; speed=0.f; }
    };
    Spring lean, stretch, whip, left, right, power, beam;
    std::string face="idle", before="idle";
    F32 turned=1.f;                  // from the last face to this one
    F32 shock=0.f, dizzy=0.f, shaken=0.f, wave=0.f, joy=0.f;
    Point last, speed;               // in its own widths a second
    bool placed=false;

    // A finger on the shell: it ducks, blinks wide and bobs back up.
    void poke() { stretch.speed-=2.1f; whip.speed+=5.f; shock=.42f; }

    static F32 armLeft(const std::string& mood) { return mood=="sleep"?-1.3f:mood=="travel"?-.92f:mood=="mail"?.81f:mood=="happy"?.86f:mood=="dizzy"?.2f:.52f; }
    static F32 armRight(const std::string& mood) { return mood=="sleep"?-1.3f:mood=="travel"?-.92f:mood=="dizzy"?-.1f:-.6f; }
    static F32 thrust(const std::string& mood) { return mood=="sleep"?.25f:mood=="travel"?1.f:mood=="hot"?.9f:.63f; }

    void settle(const std::string& mood,bool projecting)
    {
        lean.rest(0.f); stretch.rest(0.f); whip.rest(0.f);
        left.rest(armLeft(mood)); right.rest(armRight(mood)); power.rest(thrust(mood)); beam.rest(projecting?1.f:0.f);
        face=before=mood;
        turned=1.f;
        shock=dizzy=shaken=wave=joy=0.f;
        speed=Point();
        placed=false;
    }
    void step(F32 dt,F32 t,Point centre,F32 size,std::string mood,bool projecting)
    {
        if (dt<=0.f || size<1.f) return;
        Point went;
        if (placed && dt<.09f) went=(centre-last)/(size*dt);
        last=centre;
        placed=true;
        const F32 most=went.length();
        if (most>9.f) went=went*(9.f/most);
        const bool back=went[VX]*speed[VX]<0.f && std::abs(went[VX])>1.4f;
        speed=speed+(went-speed)*(1.f-std::exp(-dt*22.f));
        // Shaken to and fro it gets dizzy.
        shaken=llmax(0.f,shaken-dt*.8f)+(back?.30f:0.f);
        if (shaken>1.f && dizzy<=0.f) { dizzy=2.4f; shaken=0.f; }
        dizzy=llmax(0.f,dizzy-dt);
        shock=llmax(0.f,shock-dt);
        wave=llmax(0.f,wave-dt);
        if (dizzy>0.f) mood="dizzy"; else if (shock>0.f) mood="shock";
        if (mood!=face)
        {
            if (mood=="happy" && face!="shock") wave=1.5f;
            if (mood=="love")
            {
                joy=0.f;
                stretch.speed+=1.15f;
                whip.speed-=3.8f;
                wave=0.f;
            }
            // Turned round half way, it closes from where it is.
            before=turned<.5f ? before : face;
            turned=turned<.5f ? turned : 1.f-turned;
            face=mood;
        }
        turned=llmin(1.f,turned+dt*5.2f);
        const bool asleep=mood=="sleep";
        const bool loved=mood=="love";
        if (loved) joy+=dt;
        const F32 bounce=loved?std::sin(joy*11.f)*std::exp(-joy*1.5f):0.f;
        // Now and then it cocks its head at something.
        const F32 idle=asleep||mood=="travel" ? 0.f : .10f*(chance(std::floor(t/4.7f))-.5f);
        const F32 breath=asleep ? .016f*std::sin(t*1.5f) : 0.f;
        const F32 swirl=dizzy>0.f ? .13f*std::sin(t*8.f)*llmin(1.f,dizzy) : 0.f;
        const F32 greet=wave>0.f ? .42f*std::sin(t*13.f)*llmin(1.f,wave*2.5f) : 0.f;
        const F32 dance=mood=="music" ? std::sin(t*8.f) : 0.f;
        const F32 hurry=mood=="mail" ? .32f*std::sin(t*8.f) : 0.f;
        const S32 parts=llclamp(S32(std::ceil(dt*120.f)),1,12);
        const F32 h=dt/parts;
        for (S32 i=0;i<parts;++i)
        {
            lean.pull(llclamp(-.085f*speed[VX],-.42f,.42f)+idle+swirl+.05f*dance+.16f*bounce+(mood=="travel"?-.16f:0.f),70.f,8.5f,h);
            stretch.pull(llclamp(.022f*std::abs(speed[VY])-.012f*std::abs(speed[VX]),-.06f,.10f)+breath+.022f*std::abs(dance)+.045f*bounce,150.f,13.f,h);
            whip.pull(llclamp(-.16f*speed[VX],-.8f,.8f),95.f,5.5f,h);
            left.pull(loved ? .99f+.72f*bounce : armLeft(mood)+greet+hurry+.42f*dance-llclamp(.14f*speed[VY],-.7f,.7f)+llclamp(.12f*speed[VX],-.5f,.5f),85.f,10.f,h);
            right.pull(loved ? .94f-.72f*bounce : armRight(mood)-.42f*dance-llclamp(.14f*speed[VY],-.7f,.7f)-llclamp(.12f*speed[VX],-.5f,.5f),85.f,10.f,h);
            power.pull(thrust(mood)+llclamp(.10f*speed.length(),0.f,.5f),40.f,12.f,h);
            beam.pull(projecting?1.f:0.f,60.f,12.f,h);
        }
    }
};
inline Life& companion() { static Life life; return life; }

// Coordinates are relative to the centre of the shell in a 320-unit square.
// The lens, artwork, eyes and limb pivots all inherit this same rigid motion.
struct Rig
{
    // Registration points on the original 1254px square shell, measured from
    // top left. Keep the padding so the animated parts stay seated in the art.
    static Point socket(F32 x,F32 y)
    {
        return Point(x-627.f,627.f-y)*(210.f/1254.f);
    }
    static Point projector() { return socket(417.f,170.f); }
    static Point display() { return socket(433.f,556.f); }
    Point centre, right, up;
    F32 scale;
    Rig(const LLRect& box,F32 t,const Life* life=nullptr)
    {
        const F32 bob = std::sin(t*2.65f);
        const F32 roll = .045f*std::sin(t*1.8f)+.014f*std::sin(t*4.9f)+(life?life->lean.at:0.f);
        scale = F32(llmin(box.getWidth(),box.getHeight()))/320.f;
        centre = Point(box.getCenterX()+scale*2.f*std::sin(t*1.22f),box.getCenterY()+scale*(5.f*bob-7.f));
        right = Point(std::cos(roll),std::sin(roll))*scale;
        up = Point(-right[VY],right[VX]);
        if (!life) return;
        const F32 tall = llclamp(life->stretch.at,-.16f,.16f);
        up = up*(1.f+tall);
        right = right*(1.f-.7f*tall);
    }
    Point at(Point v) const { return centre+right*v[VX]+up*v[VY]; }
};

// Untextured pieces draw in just two batches, behind and in front of the shell.
struct Paint
{
    const Rig& rig;
    const F32 pixel;
    explicit Paint(const Rig& frame): rig(frame),
        pixel(1.f/(frame.scale*llmax(.5f,LLUI::getScaleFactor().mV[VX])))
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
    }
    Paint(const Paint&) = delete;
    Paint& operator=(const Paint&) = delete;
    ~Paint() { gGL.end(); gGL.color4f(1.f,1.f,1.f,1.f); }
    void vertex(Point v,const LLColor4& colour) const
    {
        const auto p = rig.at(v);
        gGL.color4fv(colour.mV);
        gGL.vertex2f(p[VX],p[VY]);
    }
    void band(Point a,Point b,Point c,Point d,const LLColor4& inner,const LLColor4& outer) const
    {
        vertex(a,inner); vertex(b,inner); vertex(c,outer);
        vertex(c,outer); vertex(b,inner); vertex(d,outer);
    }
    // Convex glass dome or light pool. The one-pixel outer rim is transparent.
    void dome(Point centre,F32 rx,F32 ry,const LLColor4& lit,const LLColor4& edge,
              Point focus={}) const
    {
        const auto& unit = AurexaProfileDraw::unitCircle();
        const S32 step = rx>12.f*pixel ? 6 : rx>4.f*pixel ? 12 : 24;
        const F32 feather = llmin(.8f*pixel,llmin(rx,ry)*.5f);
        const Point spot = centre+focus;
        Point a = centre+Point(rx,0.f), c = a+Point(feather,0.f);
        for (S32 i=step;i<=AurexaProfileDraw::circleSegments;i+=step)
        {
            const auto& u = unit[size_t(i)];
            const Point b = centre+Point(u[VX]*rx,u[VY]*ry), d = b+u*feather;
            vertex(spot,lit); vertex(a,edge); vertex(b,edge);
            if (edge.mV[3]>.01f) band(a,b,c,d,edge,edge%0.f);
            a=b; c=d;
        }
    }
    void aura(Point at,F32 rx,F32 ry,const LLColor4& c) const { dome(at,rx,ry,c,c%0.f); }
    void line(Point a,Point b,F32 width,const LLColor4& c) const
    {
        const Point span=b-a;
        const F32 length=span.length();
        if (length<.001f) return;
        const Point n=Point(-span[VY],span[VX])/length;
        const Point core=n*llmax(.1f,width*.5f-.32f*pixel), rim=n*(width*.5f+.52f*pixel);
        band(a+core,b+core,a-core,b-core,c,c);
        band(a+core,b+core,a+rim,b+rim,c,c%0.f);
        band(a-core,b-core,a-rim,b-rim,c,c%0.f);
    }
    // A crescent of light just inside the round shell, brightest half way.
    void rim(F32 from,F32 to,F32 deep,const LLColor4& c) const
    {
        constexpr S32 steps=18;
        constexpr F32 edge=97.f;
        Point a,b;
        F32 last=0.f;
        for (S32 i=0;i<=steps;++i)
        {
            const F32 u=F32(i)/steps, angle=from+(to-from)*u, lit=std::sin(F_PI*u);
            const Point way(std::cos(angle),std::sin(angle));
            const Point outer=way*edge, inner=way*(edge-deep*lit);
            if (i)
            {
                vertex(a,c%last); vertex(b,c%0.f); vertex(outer,c%lit);
                vertex(outer,c%lit); vertex(b,c%0.f); vertex(inner,c%0.f);
            }
            a=outer; b=inner; last=lit;
        }
    }
};

inline void aerial(const Paint& p,F32 t,bool mail,F32 whip)
{
    const Point base=Rig::socket(835.f,157.f);
    // A thin rod bends more towards its tip, where the weight of the bulb is.
    const F32 sway=.34f+.09f*std::sin(t*2.65f-.6f)+.04f*std::sin(t*4.9f);
    Point tip=base;
    for (S32 i=1;i<=6;++i)
    {
        const F32 u=F32(i)/6.f, angle=sway+whip*u;
        const Point next=tip+Point(std::sin(angle),std::cos(angle))*(58.f/6.f);
        p.line(tip,next,5.6f-1.5f*u,rgb(0x333950));
        p.line(tip-Point(1.f,0.f),next-Point(1.f,0.f),1.8f,rgb(0xffefd6));
        tip=next;
    }
    p.line(base-Point(5.f,1.f),base+Point(5.f,1.f),5.f,rgb(0x7f8aa6));
    const LLColor4 signal=mail ? glow() : rgb(0xff8a14);
    p.aura(tip,22.f,22.f,signal%(.28f+.16f*std::sin(t*(mail?9.f:3.f))));
    p.dome(tip,9.f,9.f,mix(signal,LLColor4::white,.55f),signal,{-3.f,4.f});
    p.dome(tip+Point(-3.f,4.f),2.f,1.6f,LLColor4::white,LLColor4::white%.5f);
}

// Each flipper pivots on a cobalt ball joint. Sweep the changing cross-section
// of the forearm along its axis and shorten the projection as it turns in depth.
inline void flipper(const Paint& p,Point pivot,F32 side,F32 pitch,F32 yaw,const LLColor4& pearl)
{
    const Point axis(side*std::cos(pitch),std::sin(pitch)), n(-side*axis[VY],side*axis[VX]);
    const F32 reach=std::cos(yaw)*(side>0.f?1.12f:1.f);
    const LLColor4 blue=rgb(0x294dba),navy=rgb(0x071733),light=mix(pearl,LLColor4::white,.7f);
    const Point wrist=pivot+axis*(24.f*reach);
    p.dome(pivot,13.f,16.f,rgb(0x91cbff),navy,{-5.f,9.f});
    p.line(pivot,wrist,18.f,navy);
    p.line(pivot+n*3.f,wrist+n*3.f,9.f,blue);
    p.line(pivot+n*6.f,wrist+n*6.f,2.f,rgb(0xa5e5ff));
    for (F32 dist : {7.f,11.f})
    {
        const Point mark=pivot+axis*dist;
        p.line(mark-n*9.f,mark+n*9.f,1.5f,rgb(0x061634));
    }
    // Polished plastic, with a moving reflected strip and a darker underside.
    const LLColor4 shade=mix(pearl,rgb(0x5a3030),.46f);
    const F32 highlight=.4f+.17f*std::sin(pitch+yaw);
    const F32 stations[]={0.f,4.f,13.f,24.f,34.f,40.f,44.f,46.f};
    const F32 radii[]={10.f,14.f,15.f,14.f,11.f,8.f,4.5f,.1f};
    const F32 bands[]={-1.f,-.74f,0.f,highlight,.82f,1.f};
    const LLColor4 tones[]={mix(navy,shade,.6f),shade,mix(shade,pearl,.78f),light,pearl,shade};
    Point last[6];
    for(S32 i=0;i<8;++i)
    {
        const Point centre=wrist+axis*(stations[i]*reach)+n*(.0028f*stations[i]*stations[i]);
        Point here[6];
        for(S32 j=0;j<6;++j)
        {
            here[j]=centre+n*(radii[i]*bands[j]);
            if(i && j) p.band(last[j-1],here[j-1],last[j],here[j],tones[j-1],tones[j]);
        }
        if(i) for (S32 edge : {0,5})
        {
            const Point feather=n*(edge==0?-p.pixel:p.pixel);
            p.band(last[edge],here[edge],last[edge]+feather,here[edge]+feather,tones[edge],tones[edge]%0.f);
        }
        for(S32 j=0;j<6;++j) last[j]=here[j];
    }
    p.line(wrist-n*10.f,wrist+n*10.f,4.f,blue);
    p.line(wrist+axis*3.f-n*12.f,wrist+axis*3.f+n*12.f,2.f,rgb(0xff9425));
    p.line(wrist+axis*9.f*reach+n*8.f,wrist+axis*27.f*reach+n*8.f,1.7f,LLColor4::white%.8f);
    const Point panel=wrist+axis*31.f*reach+n*2.f;
    p.line(panel-axis*6.f,panel+axis*8.f,8.f,navy);
    p.line(panel-axis*5.f,panel+axis*6.f,6.f,blue);
    p.line(panel-axis*4.f+n*2.f,panel+axis*5.f+n*2.f,1.5f,rgb(0x92cdff));
}

// The jet streams away behind it: it bends against the way it goes.
inline void jet(const Paint& p,F32 t,F32 power,Point speed)
{
    if (t<=0.f) return;
    const Point hub=Rig::socket(570.f,1205.f);
    const Point drift(llclamp(-9.f*speed[VX],-34.f,34.f),llclamp(6.f*speed[VY],-8.f,26.f));
    const F32 flicker=.90f+.07f*std::sin(t*31.f)+.05f*std::sin(t*47.f+1.f);
    const auto cone=[&](F32 wide,F32 tall,const LLColor4& lit)
    {
        constexpr S32 steps=7;
        Point a=hub-Point(wide,0.f), b=hub, c=hub+Point(wide,0.f);
        LLColor4 tone=lit;
        for (S32 i=1;i<=steps;++i)
        {
            const F32 u=F32(i)/steps;
            const F32 sway=1.6f*std::sin(t*17.f-u*7.f)*u;
            const Point mid=hub-Point(0.f,tall*u)+drift*(u*u*tall/60.f)+Point(sway,0.f);
            const Point side(wide*(1.f-u)*(1.f+.55f*u),0.f);
            const LLColor4 next=lit%((1.f-u)*(1.1f-.5f*u));
            p.band(a,mid-side,b,mid,tone%0.f,tone);
            p.band(c,mid+side,b,mid,tone%0.f,tone);
            a=mid-side; b=mid; c=mid+side;
            tone=next;
        }
    };
    const F32 tall=(26.f+58.f*power)*flicker;
    cone(27.f,tall*1.25f,rgb(0xff5a08)%(.85f*power));
    cone(19.f,tall*.92f,rgb(0xff9a22)%llmin(1.f,1.25f*power));
    cone(11.f,tall*.58f,rgb(0xfff0b8)%llmin(1.f,1.6f*power));
    // Sparks and a warm ring drop out of it.
    for (S32 i=0;i<7;++i)
    {
        const F32 life=t*(.9f+.5f*power)+i*.391f, u=life-std::floor(life), side=chance(std::floor(life)+i*13.f)-.5f;
        const Point at=hub-Point(0.f,8.f+u*(34.f+40.f*power))+drift*(u*u*1.2f)+Point(side*(22.f+26.f*u),0.f);
        p.dome(at,1.9f*(1.f-.6f*u),1.9f*(1.f-.6f*u),rgb(0xffe9a8)%(power*(1.f-u)),rgb(0xff8a2a)%(power*(1.f-u)));
    }
}

inline void turbine(const Paint& p,F32 t,F32 power)
{
    const Point hub=Rig::socket(570.f,1190.f);
    const auto amber=rgb(0xff730a);
    const F32 glow0=power*(1.f+.10f*std::sin(t*8.f));
    p.aura(hub-Point(0.f,7.f),48.f,29.f,amber%(.60f*glow0));
    p.dome(hub,27.f,6.5f,amber,rgb(0xd54b07));
    p.dome(hub,24.f,5.4f,rgb(0x722008),rgb(0xffce52));
    p.dome(hub,15.f,3.8f,rgb(0xffef8c),rgb(0xee5009));
    for(S32 i=0;i<8;++i)
    {
        const F32 a=F32(i)*.78539816f+t*1.7f;
        const Point direction(std::cos(a),.22f*std::sin(a));
        p.line(hub+direction*15.f,hub+direction*24.f,2.f,rgb(0xfff5ca)%llmin(1.f,glow0));
    }
    p.aura(hub,24.f,9.f,LLColor4::white%llmin(1.f,glow0));
}

// Light from the engine and the projector falls on the shell, and the glass
// catches a slow reflection that moves against its gaze.
inline void lighting(const Paint& p,F32 t,F32 power,F32 beam,F32 lookX)
{
    const F32 warm=llmin(.62f,power*(.50f+.07f*std::sin(t*8.f)));
    p.rim(-2.72f,-.42f,36.f,rgb(0xff8a3a)%warm);
    p.rim(1.75f,3.55f,20.f,glow()%(.20f+.42f*beam));
    if (t<=0.f) return;
    const Point mid=Rig::display();
    const F32 cycle=std::fmod(t,7.3f)/1.5f;
    const F32 sweep=cycle<1.f ? -64.f+128.f*cycle : 999.f;
    const auto sheen=[&](F32 x,F32 wide,F32 bright)
    {
        // Slanted, and cut off where the glass ends.
        const auto inside=[](F32 v){ return llclamp(v,-49.f,49.f); };
        const Point a=mid+Point(inside(x+13.f),32.f), b=mid+Point(inside(x+13.f+wide),32.f);
        const Point c=mid+Point(inside(x-13.f),-32.f), d=mid+Point(inside(x-13.f+wide),-32.f);
        const Point m=(a+b)*.5f, n=(c+d)*.5f;
        const auto white=LLColor4::white%bright;
        p.band(a,c,m,n,white%0.f,white);
        p.band(m,n,b,d,white,white%0.f);
    };
    sheen(24.f-lookX*9.f,15.f,.10f);
    if (sweep<900.f) sheen(sweep,26.f,.24f*std::sin(F_PI*cycle));
}

// Asleep: the letters drift up from the shell and fade.
inline void dreams(const Paint& p,F32 t)
{
    for (S32 i=0;i<3;++i)
    {
        const F32 u=std::fmod(t*.27f+i/3.f,1.f), size=4.f+7.f*u;
        const Point at=Point(-52.f-34.f*u+6.f*std::sin(u*7.f+i),98.f+56.f*u);
        const auto ink=glow()%(std::sin(F_PI*u));
        const Point a=at+Point(-size,size), b=at+Point(size,size), c=at+Point(-size,-size), d=at+Point(size,-size);
        for (const auto& [m,n] : {std::pair(a,b),std::pair(b,c),std::pair(c,d)})
        {
            p.line(m,n,5.f,rgb(0x0b2536)%(.40f*std::sin(F_PI*u)));
            p.line(m,n,2.6f,ink);
        }
    }
}

// A luminous centre and a feathered edge keep the hearts legible on both
// the dark visor and the sky behind a folded companion.
inline void heart(const Paint& p,Point centre,F32 radius,F32 open,F32 alpha)
{
    const auto rim=rgb(0xff3981)%alpha;
    const auto core=rgb(0xffbfd5)%alpha;
    p.aura(centre,radius*1.7f,radius*1.6f*open,rim%.46f);
    Point last, outer;
    for (S32 i=0;i<=24;++i)
    {
        const F32 a=i*(F_PI/12.f), s=std::sin(a);
        const Point v(s*s*s,open*(13.f*std::cos(a)-5.f*std::cos(2.f*a)-2.f*std::cos(3.f*a)-std::cos(4.f*a)+2.f)/16.f);
        const Point edge=centre+v*radius, fade=centre+v*(radius+p.pixel);
        if (i)
        {
            p.vertex(centre,core); p.vertex(last,rim); p.vertex(edge,rim);
            p.band(last,edge,outer,fade,rim,rim%0.f);
        }
        last=edge;
        outer=fade;
    }
    p.dome(centre+Point(-radius*.46f,radius*.44f*open),radius*.19f,radius*.15f*open,
        LLColor4::white%alpha,core);
}

inline void kisses(const Paint& p,F32 elapsed)
{
    for (S32 i=0;i<3;++i)
    {
        const F32 u=(elapsed-.14f-.30f*i)/1.18f;
        if (u<=0.f || u>=1.f) continue;
        const F32 x=-32.f+(i==1?-31.f:i==2?27.f:0.f)+10.f*std::sin(u*5.f+i);
        const F32 pulse=std::sin(F_PI*u);
        heart(p,Point(x,83.f+70.f*u),6.f+8.f*pulse,1.f,llmin(1.f,2.f*pulse));
    }
}

// One picture on the visor. It opens from a line of light and closes into it.
inline void picture(const Paint& p,F32 t,F32 lookX,F32 lookY,const std::string& mood,F32 open)
{
    const auto ink=mood=="hot" ? rgb(0xff7839) : glow();
    const auto bright=mix(ink,LLColor4::white,.60f);
    const Point mid=Rig::display();
    const auto on=[&](F32 x,F32 y){ return mid+Point(x*(1.f+.30f*(1.f-open)),y*open); };
    const auto segment=[&](F32 x,F32 y,F32 u,F32 v,F32 width=4.f)
    {
        const Point a=on(x,y),b=on(u,v);
        p.line(a,b,width+5.f,ink%.17f);
        p.line(a,b,width,ink);
        p.line(a,b,width*.46f,bright);
    };
    if(mood=="love")
    {
        for (F32 side : {-1.f,1.f})
            heart(p,on(side*22.f,1.f),16.f+1.6f*std::sin(8.f*t),open,1.f);
        return;
    }
    if(mood=="chat" || mood=="menu")
    {
        // A typing bubble for conversations, a little folding panel for tools.
        const bool chat=mood=="chat";
        segment(-30.f,18.f,30.f,18.f);
        for (F32 s : {-1.f,1.f}) segment(s*30.f,18.f,s*30.f,-13.f);
        if (chat)
        {
            segment(-30.f,-13.f,-18.f,-13.f);
            segment(-18.f,-13.f,-18.f,-24.f);
            segment(-18.f,-24.f,-5.f,-13.f);
            segment(-5.f,-13.f,30.f,-13.f);
            for (S32 i=-1;i<=1;++i)
            {
                const F32 rise=llmax(0.f,std::sin(10.f*t-1.4f*i));
                p.dome(on(14.f*i,6.f*rise),4.3f,4.3f*open,bright,ink);
            }
        }
        else
        {
            segment(-30.f,-13.f,30.f,-13.f);
            segment(-30.f,8.f,30.f,8.f,2.5f);
            segment(-21.f,-2.f,14.f,-2.f,3.f);
            segment(-21.f,-8.f,4.f,-8.f,2.5f);
            p.dome(on(-23.f,13.f),2.f,2.f*open,LLColor4::white,ink);
        }
        return;
    }
    if(mood=="mail")
    {
        const F32 flap=9.f-12.f*std::cos(t*4.f);
        segment(-23.f,-15.f,23.f,-15.f);
        for(F32 s : {-1.f,1.f})
        {
            segment(s*23.f,-16.f,s*23.f,12.f);
            segment(s*23.f,11.f,0.f,flap);
            segment(s*23.f,11.f,0.f,-5.f);
        }
        return;
    }
    if(mood=="camera")
    {
        const F32 iris=9.f+4.f*std::cos(t*3.6f);
        p.aura(mid,32.f,30.f*open,ink%.64f);
        for(S32 i=0;i<8;++i)
        {
            const F32 a=F32(i)*.78539816f+t*.8f;
            segment(iris*std::cos(a),iris*std::sin(a),20.f*std::cos(a+.59f),20.f*std::sin(a+.59f),4.5f);
        }
        // Focus brackets round the iris and a blinking record light.
        for(F32 x : {-1.f,1.f}) for(F32 y : {-1.f,1.f})
        {
            segment(x*39.f,y*24.f,x*30.f,y*24.f,2.6f);
            segment(x*39.f,y*24.f,x*39.f,y*16.f,2.6f);
        }
        p.dome(mid,iris*.78f,iris*.78f*open,rgb(0x23555a),rgb(0x020414));
        p.aura(mid+Point(-3.f,3.f*open),3.5f,3.5f*open,LLColor4::white);
        if (std::fmod(t,1.2f)<.8f) p.dome(on(31.f,0.f),3.f,3.f*open,rgb(0xffc67d),rgb(0xff5400));
        return;
    }
    if(mood=="music")
    {
        for(S32 k=-4;k<=4;++k)
        {
            const F32 h=9.f+7.f*std::sin(9.f*t+1.2f*k)+4.f*std::sin(t*5.f+k);
            segment(k*8.6f,-llmax(3.f,h),k*8.6f,llmax(3.f,h),4.6f);
        }
        return;
    }
    if(mood=="travel")
    {
        // Chevrons race across the glass.
        for(S32 i=0;i<4;++i)
        {
            const F32 u=std::fmod(i*.25f+t*1.3f,1.f), x=38.f-76.f*u, lit=std::sin(F_PI*u);
            const Point a=on(x+6.f,13.f), b=on(x-7.f,0.f), c=on(x+6.f,-13.f);
            for (const auto& [m,n] : {std::pair(a,b),std::pair(b,c)})
            {
                p.line(m,n,11.f,ink%(.17f*lit));
                p.line(m,n,6.f,ink%lit);
                p.line(m,n,2.8f,bright%lit);
            }
        }
        return;
    }
    if(mood=="dizzy")
    {
        for(F32 s : {-1.f,1.f})
        {
            p.aura(on(s*23.f,0.f),23.f,20.f*open,ink%.36f);
            F32 px=0.f,py=0.f;
            for(S32 i=1;i<=18;++i)
            {
                const F32 a=s*(i*.62f-t*9.f), out1=.78f*i;
                const F32 x=out1*std::cos(a), y=out1*std::sin(a);
                segment(s*23.f+px,py,s*23.f+x,y,3.2f);
                px=x; py=y;
            }
        }
        return;
    }
    if(mood=="shock")
    {
        for(F32 s : {-1.f,1.f})
        {
            const Point centre=on(s*23.f,2.f);
            p.aura(centre,25.f,24.f*open,ink%.46f);
            p.dome(centre,12.5f,14.f*open,ink,ink);
            p.dome(centre,8.f,9.4f*open,rgb(0x0b2230),rgb(0x07131f));
            p.dome(centre+Point(-3.f,4.f*open),2.6f,2.6f*open,LLColor4::white,bright);
        }
        return;
    }
    // An eyelid sweeps over each curved bank of LEDs. The tracked gaze is
    // constrained to the middle of the visor, even at full cursor travel.
    const bool asleep=mood=="sleep", happy=mood=="happy", hot=mood=="hot";
    // Blinks come when they like, and sometimes twice.
    const F32 turn=std::floor(t/3.4f), since=t-turn*3.4f-.4f-2.2f*chance(turn);
    const auto lid=[](F32 at){ return llclamp(std::abs(at)*12.f,0.f,1.f); };
    const F32 blink=t>0.f ? llmin(lid(since),chance(turn+.5f)>.68f ? lid(since-.26f) : 1.f) : 1.f;
    // While the pointer rests, the eyes still wander a little.
    const F32 glance=t>0.f&&!asleep ? std::floor(t/1.7f) : 0.f;
    const F32 eased=llclamp((t/1.7f-glance)*9.f,0.f,1.f);
    const F32 roamX=glance>0.f ? lerp(chance(glance-1.f),chance(glance),eased)-.5f : 0.f;
    const F32 roamY=glance>0.f ? lerp(chance(glance+6.f),chance(glance+7.f),eased)-.5f : 0.f;
    const F32 arch=asleep ? -5.f : (happy?18.f:13.f)*blink;
    const F32 x=asleep ? 0.f : llclamp(lookX*9.f+roamX*5.f,-10.f,10.f);
    const F32 y=asleep ? -7.f : llclamp(lookY*8.f+roamY*3.f,-9.f,9.f)-(happy?1.f:0.f);
    const F32 squint=.5f+.5f*std::sin(t*2.f);
    for(F32 s : {-1.f,1.f})
    {
        // Looking aside, the further eye is a little narrower.
        const F32 wide=1.f+.10f*s*x/10.f;
        p.aura(on(x+s*23.f,y),23.f,20.f*open,ink%(asleep?.15f:.40f));
        if (happy) p.aura(on(x+s*37.f,y-14.f),11.f,7.f*open,rgb(0xff7fa8)%(.55f*open));
        // One smooth tube of light with round ends, crossed by hair-thin gaps.
        constexpr S32 parts=12;
        const F32 width=asleep ? 4.f : llmax(5.8f,1.9f*p.pixel);
        const auto at=[&](S32 i){ const F32 u=-1.f+2.f*i/parts; return on(x+s*23.f+14.5f*u*wide,y+(hot ? (9.f+2.f*squint)*s*u : arch*(.6f-u*u))); };
        for(S32 i=0;i<parts;++i) p.line(at(i),at(i+1),width+5.f,ink%.17f);
        for(S32 i : {0,parts}) p.dome(at(i),width*.5f,width*.5f*open,ink,ink);
        for(S32 i=0;i<parts;++i) p.line(at(i),at(i+1),width,ink);
        for(S32 i=0;i<parts;++i) p.line(at(i),at(i+1),width*.46f,bright);
        if(p.pixel<1.1f) for(S32 i : {3,6,9})
        {
            const Point side=at(i+1)-at(i-1);
            const F32 size=llmax(.01f,side.length());
            const Point n=Point(-side[VY],side[VX])*(width*.5f/size);
            p.line(at(i)-n,at(i)+n,1.f,rgb(0x07131f)%.75f);
        }
    }
}

inline void visor(const Paint& p,F32 t,F32 lookX,F32 lookY,const Life& life)
{
    // Off like an old television, then on with the next picture.
    const F32 u=life.turned, open=u<.5f ? 1.f-2.f*u : 2.f*u-1.f;
    const F32 shown=open*open*(3.f-2.f*open);
    if (shown>.04f) picture(p,t,lookX,lookY,u<.5f?life.before:life.face,shown);
    if (shown<.98f)
    {
        const F32 bright=1.f-shown, w=12.f+34.f*bright;
        const Point mid=Rig::display();
        p.aura(mid,w+8.f,11.f,glow()%(.7f*bright));
        p.line(mid-Point(w,0.f),mid+Point(w,0.f),3.f,mix(glow(),LLColor4::white,.7f)%bright);
    }
}

// Draw a transparent plate at fractional coordinates, so it can float without
// jumping from pixel to pixel. Native UI images can be padded to a power of
// two, so preserve the texture's clip.
inline bool paste(const Rig& rig,const LLUIImagePtr& image,Point half,const LLColor4& tint)
{
    if(!image) return false;
    const auto texture=image->getImage();
    if(!gGL.getTexUnit(0)->bind(texture.get())) return false;
    const auto& uv=image->getClipRegion();
    const auto corner=[&](F32 u,F32 v)
    {
        const Point q=rig.at(Point((2.f*u-1.f)*half[VX],(2.f*v-1.f)*half[VY]));
        gGL.texCoord2f(uv.mLeft+u*uv.getWidth(),uv.mBottom+v*uv.getHeight());
        gGL.vertex2f(q[VX],q[VY]);
    };
    gGL.color4fv(tint.mV);
    gGL.begin(LLRender::TRIANGLES);
    corner(0.f,0.f); corner(1.f,0.f); corner(1.f,1.f);
    corner(0.f,0.f); corner(1.f,1.f); corner(0.f,1.f);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    return true;
}

inline bool body(const Rig& rig,const LLColor4& tint)
{
    static Plate shell{"aurexa/signature/sidekick-body.png"};
    return paste(rig,shell.get(),Point(105.f,105.f),tint);
}

inline void fallback(const Paint& p,const LLColor4& pearl)
{
    p.dome({},100.f,98.f,pearl,mix(pearl,rgb(0x22375f),.48f),{-25.f,49.f});
    p.dome(Rig::display(),59.f,45.f,rgb(0x356baf),rgb(0x0a2037));
    p.dome(Rig::display(),56.f,42.f,rgb(0x22435a),rgb(0x040812),{-12.f,23.f});
    p.dome(p.rig.projector(),17.f,17.f,rgb(0x5485c3),rgb(0x02132b));
}
} // namespace Flight

inline LLUIImagePtr island()
{
    static Flight::Plate plate{"aurexa/signature/sidekick-island.png"};
    return plate.get();
}

inline LLVector2 lens(const LLRect& box,F32 time)
{
    const Flight::Rig frame(box,time,&Flight::companion());
    return frame.at(frame.projector());
}

inline void drawBot(const LLRect& box,F32 time,F32 lookX,F32 lookY,const Flight::Life& life)
{
    if(box.getWidth()<8 || box.getHeight()<8) return;
    using namespace Flight;
    if(time>0.f) AeloAppearance::premiumArtPainted=true;
    const auto pearl=shellTint();
    const Rig rig(box,time,&life);
    const F32 power=llclamp(life.power.at,.1f,1.5f), beam=llclamp(life.beam.at,0.f,1.2f);
    const F32 float1=.12f*std::sin(time*2.65f-.7f);
    const F32 gazeX=time>0.f?llclamp(lookX,-1.f,1.f):0.f, gazeY=time>0.f?llclamp(lookY,-1.f,1.f):0.f;
    {
        const Paint p(rig);
        // A soft dark halo keeps the white shell apart from a bright sky.
        p.aura({-2.f,-12.f},132.f,126.f,rgb(0x0a1a2c)%.34f);
        jet(p,time,power,life.speed);
        aerial(p,time,life.face=="mail",life.whip.at);
        flipper(p,{-90.f,-26.f},-1.f,life.left.at+float1,.73f+.09f*std::sin(time*2.f),pearl);
    }
    const bool loaded=body(rig,pearl);
    const Paint p(rig);
    if(!loaded) fallback(p,pearl);
    turbine(p,time,power);
    lighting(p,time,power,beam,gazeX);
    flipper(p,Rig::socket(964.f,870.f),1.f,life.right.at-float1,.30f+.17f*std::sin(time*2.2f),pearl);
    visor(p,time,gazeX,gazeY,life);
    if(life.face=="sleep" && time>0.f) dreams(p,time);
    if(life.face=="love" && time>0.f) kisses(p,life.joy);
    const auto light=glow();
    const Flight::Point lensPoint=rig.projector();
    p.aura(lensPoint,19.f+15.f*beam,19.f+15.f*beam,light%(.64f+.20f*std::sin(time*4.7f)));
    if(beam>.02f) for(S32 i=0;i<4;++i)
    {
        // A lens flare turns slowly while it projects.
        const F32 a=time*.5f+i*F_PI*.25f, reach=(i%2?17.f:30.f)*beam*(1.f+.12f*std::sin(time*6.f+i));
        const Flight::Point way(std::cos(a)*reach,std::sin(a)*reach);
        p.line(lensPoint-way,lensPoint,1.3f,LLColor4::white%(.55f*beam));
        p.line(lensPoint,lensPoint+way,1.3f,LLColor4::white%(.55f*beam));
    }
    p.dome(lensPoint,5.f+1.5f*beam,5.f+1.5f*beam,LLColor4::white,light,{-1.f,1.f});
}
} // namespace AeloSidekickArt
