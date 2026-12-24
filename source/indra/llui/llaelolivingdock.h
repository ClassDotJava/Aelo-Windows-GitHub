/** Material animation traced in each illustrated dock's coordinate space. LGPL-2.1-only. */
#pragma once

#include "llaelocraftedlayout.h"
#include <algorithm>
#include <cmath>

namespace AeloLivingDock
{
using AeloCrafted::Colored;
using AeloCrafted::Point;
using AeloCrafted::Tint;

inline constexpr float turn=6.283185307f;
inline float fract(float v) { return v-std::floor(v); }
inline Tint opacity(Tint color,float a) { color.a*=std::clamp(a,0.f,1.f); return color; }

template<class Map,class Emit> struct Paint
{
    float height;
    Map& map;
    Emit& emit;

    void face(Point a,Point b,Point c,Tint ca,Tint cb,Tint cc) const
    {
        a=map(a.x,a.y); b=map(b.x,b.y); c=map(c.x,c.y);
        emit(Colored{a.x,a.y,ca},Colored{b.x,b.y,cb},Colored{c.x,c.y,cc});
    }
    void stroke(Point a,Point b,float weight,Tint color) const
    {
        AeloCrafted::line(map(a.x,a.y),map(b.x,b.y),weight*height,color,emit);
    }
    void glow(Point center,float radius,Tint color) const
    {
        AeloCrafted::halo(map(center.x,center.y),radius*height,color,emit);
    }
    void oval(Point center,float rx,float ry,Tint core,Tint edge,int steps=20) const
    {
        Point prev{center.x+rx,center.y};
        for (int j=1;j<=steps;++j)
        {
            const float a=turn*float(j)/float(steps);
            const Point next{center.x+rx*std::cos(a),center.y+ry*std::sin(a)};
            face(center,prev,next,core,edge,edge);
            prev=next;
        }
    }
};

template<class P> void deepCurrent(const P& paint,float phase,float seconds,float action)
{
    // The original phosphor ray faces northeast. Tint only the scope glass
    // before redrawing its reticle so the moving ray has a single leading edge.
    constexpr Point hub{.829f,.548f};
    constexpr float rx=.0303f,ry=.194f;
    const auto glass=[=](float angle,float radius) {
        return Point{hub.x+rx*radius*std::cos(angle),hub.y+ry*radius*std::sin(angle)};
    };
    paint.oval(hub,rx,ry,{.005f,.074f,.080f,.97f},{.007f,.095f,.105f,.83f});
    for (int ring=1;ring<=3;++ring)
    {
        const float r=.29f*float(ring);
        Point prev=glass(0,r);
        for (int j=1;j<=20;++j)
        {
            const Point next=glass(turn*float(j)/20.f,r);
            paint.stroke(prev,next,.006f,{.13f,.67f,.65f,.54f}); prev=next;
        }
    }
    for (int j=0;j<8;++j)
        paint.stroke(hub,glass(turn*float(j)/8.f,.99f),.006f,{.16f,.59f,.54f,.55f});
    const float head=phase*3.f-.62f;
    for (int j=0;j<11;++j)
    {
        const float k=float(j)/11.f, next=float(j+1)/11.f;
        const Tint phosphor{.10f,.95f,.78f,1.f};
        paint.face(hub,glass(head-(1.f-k)*1.45f,1.f),glass(head-(1.f-next)*1.45f,1.f),
                   opacity(phosphor,.22f*next),opacity(phosphor,.70f*k*k),opacity(phosphor,.70f*next*next));
    }
    paint.stroke(hub,glass(head,.99f),.016f,{.52f,1.f,.88f,.94f});
    if(action>.01f)
    {
        // A sonar ping expands inside the brass rim. The outer glass and
        // the pressure gauge stay untouched, even on a compressed end cap.
        const float radius=.94f-.77f*action;
        Point last=glass(0,radius);
        for(int j=1;j<=20;++j)
        {
            const auto tip=glass(turn*float(j)/20.f,radius);
            paint.stroke(last,tip,.014f,{.61f,1.f,.9f,.86f*action});last=tip;
        }
    }
    for (int j=0;j<2;++j)
    {
        const float bearing=1.14f+3.28f*float(j);
        const float age=fract((head-bearing)/turn);
        const float echo=std::exp(-6.5f*age)*std::min(1.f,(1.f-age)*50.f);
        paint.glow(glass(bearing,.55f+.16f*float(j)),.032f,{.71f,1.f,.85f,echo});
    }
    // Air columns rise behind the jellyfish. Rim highlights and dark centers
    // stay legible against the blue tank at ordinary interface scale.
    for (int j=0;j<5;++j)
    {
        const float k=fract(seconds/4.f+.217f*float(j));
        const float fade=std::min(1.f,std::min(k,1.f-k)*10.f);
        const float x=.155f+.047f*float(j%2)+.012f*std::sin(turn*k+float(j));
        const Point p{x,.78f-.59f*k};
        paint.oval(p,.0038f,.023f,{.06f,.30f,.48f,.65f*fade},{.51f,.93f,1.f,.86f*fade},9);
        paint.glow({p.x-.001f,p.y-.009f},.014f,{.90f,1.f,1.f,fade});
    }
    const float pulse=.5f+.5f*std::cos(3.f*phase);
    paint.oval({.142f,.390f+.016f*std::sin(phase)},.026f,.071f,
               {.96f,.60f,1.f,.56f*pulse},{.74f,.41f,1.f,0.f});
}

template<class P> void velvetHour(const P& paint,float phase,float action)
{
    const float focus=std::max(action,.5f+.5f*std::cos(phase*3.f));
    // Amber light grazes the real velvet beneath the spotlight. Its feathered
    // tip ends before the central buttons, whose labels remain still.
    const Tint warm{1.f,.62f,.22f,1.f};
    const Point glass{.128f,.326f};
    const Point reach{.216f+.021f*focus,.425f-.076f*focus};
    const float beam=.26f+.42f*focus;
    for (int j=0;j<6;++j)
    {
        const float u=float(j)/6.f,v=float(j+1)/6.f;
        const auto ray=[&](float length,float side) {
            return Point{glass.x+(reach.x-glass.x)*length,
                         glass.y+(reach.y-glass.y)*length+side*(.036f+.115f*length)};
        };
        const Tint a=opacity(warm,beam*(1.f-u)*(1.f-u)), b=opacity(warm,beam*(1.f-v)*(1.f-v));
        const Tint clear=opacity(warm,0);
        for (float side:{-1.f,1.f})
        {
            paint.face(ray(u,0),ray(u,side),ray(v,side),a,clear,clear);
            paint.face(ray(u,0),ray(v,side),ray(v,0),a,clear,b);
        }
    }
    paint.oval(glass,.013f,.126f,{1.f,.87f,.50f,.40f+.43f*focus},{1.f,.61f,.15f,0.f});
    constexpr float bulbs[]={.052f,.153f,.248f,.344f,.440f,.535f,.636f,.736f,.831f};
    for (int j=0;j<9;++j)
    {
        const float x=bulbs[j];
        const float chase=.5f+.5f*std::cos(3.f*phase-.88f*float(j));
        const float lit=std::max(chase*chase,action);
        paint.oval({x,.879f},.0054f,.037f,{.36f,.112f,.024f,.80f*(1.f-lit)},
                   {.52f,.20f,.027f,.52f*(1.f-lit)},12);
        paint.glow({x,.879f},.092f,{1.f,.59f,.11f,.63f*lit});
        paint.glow({x,.879f},.038f,{1.f,.98f,.74f,lit});
    }
}

template<class P> void sakuraDaydream(const P& paint,float seconds,float action)
{
    // Two faces of a petal roll about their crease. Petals start on the
    // blossom side and settle onto the wood, fading at the ends of each path.
    for (int j=0;j<4;++j)
    {
        const float k=fract(seconds/6.f+.247f*float(j));
        const float fade=std::min(1.f,std::min(k,1.f-k)*9.f);
        const bool right=j==3;
        const float x=(right?.854f:.075f+.021f*float(j))+
                      (right?-.051f:.073f)*k+.013f*std::sin(1.5f*turn*k+float(j));
        const float y=.20f+.64f*k+.049f*std::sin(turn*k+float(j))-.14f*action*fade;
        const float angle=.64f*std::sin(1.7f*turn*k+float(j))+.20f;
        const float fold=.35f+.65f*std::abs(std::cos(1.5f*turn*k+float(j)));
        const float dx=.0078f*std::cos(angle),dy=.050f*std::sin(angle);
        const Point base{x-dx,y-dy},tip{x+dx,y+dy};
        const Point a{x+.0050f*fold*std::sin(angle),y-.035f*fold*std::cos(angle)};
        const Point b{x-.0050f*fold*std::sin(angle),y+.035f*fold*std::cos(angle)};
        const Tint pink{.96f,.47f,.55f,.94f*fade},cream{1.f,.88f,.83f,fade};
        const Point upper{a.x+.52f*dx,a.y+.52f*dy},lower{b.x+.44f*dx,b.y+.44f*dy};
        const Tint red{.72f,.29f,.40f,.92f*fade};
        paint.face(base,a,upper,pink,cream,cream);
        paint.face(base,upper,tip,pink,cream,cream);
        paint.face(base,tip,lower,pink,cream,red);
        paint.face(base,lower,b,pink,red,red);
    }
}

template<class P> void velvetSenpai(const P& paint,float phase,float action)
{
    // The mirror glass is a tilted oval. Clip a broad window reflection to
    // its interior analytically; the surrounding gold filigree stays solid.
    const auto mirror=[](float u,float v) {
        return Point{.094f+.029f*u+.012f*v,.415f-.047f*u+.234f*v};
    };
    const float sweep=.78f*std::sin(2.f*phase);
    for (int j=0;j<10;++j)
    {
        const float k=float(j)/10.f,next=float(j+1)/10.f;
        const float u=sweep+(k-.5f)*.62f, v=sweep+(next-.5f)*.62f;
        if (u<=-1.f||v>=1.f) continue;
        const float span=std::sqrt(1.f-u*u),nextSpan=std::sqrt(1.f-v*v);
        const Tint light{1.f,.88f,.76f,1.f};
        const Tint a=opacity(light,.65f*std::sin(k*turn*.5f));
        const Tint b=opacity(light,.65f*std::sin(next*turn*.5f));
        paint.face(mirror(u,-span),mirror(v,-nextSpan),mirror(v,nextSpan),a,b,b);
        paint.face(mirror(u,-span),mirror(v,nextSpan),mirror(u,span),a,b,a);
    }
    // Highlights roll across the two folds that turn away from the gem.
    // Their unequal slopes follow the two separately painted ribbon tails.
    for (int j=0;j<2;++j)
    {
        const float k=.5f+.5f*std::sin(2.f*phase+2.2f*float(j));
        const Point p=j==0?Point{.897f-.042f*k,.712f+.158f*k}
                          :Point{.935f+.008f*k,.676f+.177f*k};
        paint.oval(p,.012f,.043f,{1.f,.69f,.69f,.60f},{.99f,.63f,.69f,0.f},14);
    }
    const float sparkle=std::max(action,std::sin(3.f*phase-.7f));
    const Point jewel{.928f,.481f};
    paint.glow(jewel,.057f,{1.f,.80f,.74f,.80f*sparkle*sparkle});
}

template<class P> void seasideReverie(const P& paint,float phase,float action)
{
    // A travelling wave rolls inside the corked bottle. Both water lines
    // end on its inner walls. No animated quad crosses the front glass rim.
    constexpr int cells=20;
    const auto crest=[&](float k) {
        const float envelope=std::sin(k*turn*.5f);
        return Point{.126f+.070f*k,.610f+((.088f+.035f*action)*std::sin(k*turn-2.f*phase)+
                    .026f*std::sin(2.f*k*turn-4.f*phase))*envelope};
    };
    for (int j=0;j<cells;++j)
    {
        const float k=float(j)/float(cells),n=float(j+1)/float(cells);
        const Point a=crest(k),b=crest(n);
        const Point bottomA{a.x,.770f},bottomB{b.x,.770f};
        const Tint water{.025f,.52f,.53f,.78f},depth{.07f,.52f,.54f,0.f};
        paint.face(a,b,bottomB,water,water,depth);
        paint.face(a,bottomB,bottomA,water,depth,depth);
        const float foam=.30f+.64f*std::max(0.f,std::cos(k*turn-2.f*phase+.67f));
        paint.stroke(a,b,.019f,{.86f,1.f,.91f,foam});
    }
    for (int j=0;j<3;++j)
    {
        const float t=fract(phase/turn*2.f+.32f*float(j));
        const float fade=std::sin(t*turn*.5f);
        const float k=.17f+.25f*float(j)+.027f*std::sin(2.f*phase+float(j));
        const Point p=crest(k);
        paint.glow({p.x,p.y+.085f*(1.f-t)+.025f},.025f,{.78f,1.f,.92f,.85f*fade});
    }
    // Light bends through the faceted sea glass lying beside the bottle.
    // Follow the sloped cut face; its physical silhouette remains fixed.
    const float sun=.5f+.5f*std::cos(phase);
    const Point glint{.055f+.019f*sun,.799f-.046f*sun};
    paint.glow(glint,.067f,{.72f,1.f,.97f,.42f+.25f*sun});
    paint.stroke({glint.x-.006f,glint.y+.011f},{glint.x+.006f,glint.y-.011f},.012f,
                 {.80f,1.f,.96f,.65f});
}

template<class P> void arcadeCabinet(const P& paint,float seconds,float action)
{
    // Only the LCD runs the game. Its painted bevel, joystick and coin slot
    // stay in place. Follow the slight perspective of the original CRT.
    const auto lcd=[](float x,float y){return Point{.051f+.094f*x-.0078f*y+.010f*x*y,.204f+.401f*y-.010f*x};};
    const auto pixel=[&](float l,float t,float r,float b,Tint ink){
        const auto a=lcd(l,t),c=lcd(r,b);
        paint.face(a,lcd(r,t),c,ink,ink,ink);paint.face(a,c,lcd(l,b),ink,ink,ink);
    };
    pixel(0,0,1,1,{.032f,.035f,.178f,.99f});
    for(int j=0;j<5;++j){
        const float x=fract(.23f*float(j)-seconds/6.f);
        const float high=.63f+.045f*float(j%3);
        pixel(x,high,std::min(x+.083f,1.f),.98f,{.16f,.18f,.52f,1.f});
        if(x<.97f)pixel(x+.012f,high+.054f,std::min(x+.033f,1.f),high+.09f,{.69f,.38f,.85f,1.f});
    }
    for(int j=0;j<4;++j){
        const float x=.08f+.245f*float(j),y=.10f+.061f*float(j%2);
        const float light=.58f+.38f*std::cos(seconds*turn/3.f+float(j));
        pixel(x-.024f,y-.011f,x+.024f,y+.011f,{1.f,.85f,.31f,light});
        pixel(x-.008f,y-.046f,x+.008f,y+.046f,{1.f,.91f,.54f,light});
    }
    const float k=fract(seconds/3.f);
    const float arc=(k-.6f)/.22f,jump=std::max(action,1.f-arc*arc);
    const float x=.31f+.074f*std::sin(seconds*turn/6.f),y=.46f-.29f*jump;
    if(jump>.04f)
    {
        const float span=.116f-.07f*jump;
        pixel(x+.14f-span,.902f,x+.14f+span,.927f,{.025f,.011f,.096f,.9f-.65f*jump});
    }
    constexpr std::array<const char*,8> runner{{"00111100","01111110","11102200","00122200","00133000","01333320","00300300","00400040"}};
    constexpr Tint colors[]={{},{1.f,.23f,.59f,1.f},{1.f,.86f,.67f,1.f},{.72f,.44f,.96f,1.f},{.49f,.96f,1.f,1.f}};
    const bool stride=int(seconds*4.f)%2!=0;
    for(int j=0;j<8;++j)for(int i=0;i<8;++i){
        const int color=runner[std::size_t(j)][i]-'0';
        if(!color)continue;
        const float u=x+.036f*float(i)+(j>=6 && stride && jump<.1f?(i<4?.044f:-.044f):0.f);
        const float v=y+.054f*float(j);
        pixel(u,v,u+.036f,v+.054f,colors[color]);
    }
}

template<class P> void paperDistrict(const P& paint,float phase,float action)
{
    // The clock sits in the exposed right-side paper tower. Paper face and
    // hands share one pivot; the printed tower, frame and flag stay put.
    const Point hub{.9225f,.352f};
    paint.oval(hub,.0080f,.048f,{.99f,.92f,.80f,.96f},{.91f,.79f,.62f,.90f});
    const auto hand=[&](float a,float length,float weight){
        const Point tip{hub.x+.0075f*length*std::sin(a),hub.y-.044f*length*std::cos(a)};
        paint.stroke(hub,tip,weight,{.14f,.18f,.23f,1.f});
    };
    hand(2.f*phase,.98f,.012f);hand(-1.08f+.18f*std::sin(phase),.72f,.014f);
    for(int j=0;j<4;++j){
        const float x=j%2?.1315f:.0955f,y=j<2?.324f:.420f;
        const float lit=std::max(action,.5f+.5f*std::cos(phase*2.f-1.16f*float(j)));
        paint.oval({x,y},.0043f,.019f,{1.f,.79f,.39f,.82f*lit},{1.f,.64f,.21f,.31f*lit},10);
    }
    // A folded cream paper plane leaves the tree, banks over the tiled
    // roof and dives beside the shop. Its two faces flip about the same fold.
    const float flight=fract(2.f*phase/turn);
    const float air=std::min(1.f,std::min(flight,1.f-flight)*9.f);
    // In the second half of the twelve-second cycle, the plane reappears by
    // the clock tower and glides clear of its spire before the next take-off.
    const bool clockSide=phase>=turn*.5f;
    const float x=(clockSide?.854f+.108f*flight:.175f-.143f*flight);
    const float y=(clockSide?.230f:.303f)-.146f*std::sin(flight*turn*.5f)+.149f*flight;
    const float bank=std::sin(flight*turn-.9f+action*1.3f);
    const float forward=clockSide?-1.f:1.f;
    const Point nose{x-.023f*forward,y+.019f},tail{x+.021f*forward,y+.008f},fold{x+.005f*forward,y+.030f};
    const Point upper{x+.010f*forward,y-.098f+.019f*bank},lower{x+.012f*forward,y+.090f+.032f*bank};
    const Tint stock{1.f,.93f,.76f,air},shadow{.59f,.35f,.23f,air},edge{.96f,.77f,.52f,air};
    paint.face(nose,upper,fold,stock,stock,edge);
    paint.face(nose,fold,lower,edge,shadow,shadow);
    paint.face(fold,tail,lower,stock,edge,shadow);
    paint.stroke(nose,fold,.009f,opacity(shadow,.88f));
}

template<class P> void prism(const P& paint,float phase,float action)
{
    // Light rotates through the glass; each real facet goes from cool
    // attenuation to a broad spectral caustic as it meets the light.
    constexpr Point focus{.101f,.539f};
    constexpr std::array<Point,4> faces{{{.030f,.582f},{.118f,.096f},{.151f,.594f},{.195f,.826f}}};
    constexpr Tint tint[]={{.26f,.83f,1.f,1.f},{1.f,.26f,.80f,1.f},{.38f,1.f,.77f,1.f}};
    for(int j=0;j<3;++j){
        const float k=.5f+.5f*std::cos(phase*3.f+float(j)*2.1f);
        const auto other=faces[std::size_t(j)], edge=faces[std::size_t(j+1)];
        const Point split{other.x+(edge.x-other.x)*(.15f+.60f*k),other.y+(edge.y-other.y)*(.15f+.60f*k)};
        const Tint shade{.10f,.08f,.27f,1.f};
        paint.face(focus,other,edge,opacity(shade,.12f*(1.f-k)),opacity(shade,.59f*(1.f-k)),opacity(shade,.41f*(1.f-k)));
        paint.face(focus,other,split,opacity(tint[j],.83f*k),opacity(tint[j],.13f*k),opacity(tint[j],.55f*k));
        paint.stroke(focus,split,.017f,opacity(tint[j],.96f*k));
        if(action>.005f)
            paint.stroke(focus,other,.026f,opacity(tint[j],.78f*action));
    }
}

template<class P> void dreamOrrery(const P& paint,float phase,float action)
{
    // A changing terminator passes across the porcelain moon. Leave the gold
    // armillary in front of it, including the inclined band across the lunar face.
    constexpr Point moon{.110f,.404f};
    constexpr float rx=.034f,ry=.208f;
    const float angle=2.f*phase+.32f;
    const float sunX=std::sin(angle),sunZ=std::cos(angle);
    const auto surface=[&](float u,float v){
        const float z=std::sqrt(std::max(0.f,1.f-u*u-v*v));
        const float exposure=u*sunX+v*.16f+z*sunZ;
        const Point q{moon.x+rx*u,moon.y+ry*v};
        const float ringY=.578f-2.38f*(q.x-.069f);
        const float band=std::clamp((std::abs(q.y-ringY)-.024f)/.024f,0.f,1.f);
        const float shade=std::clamp(.54f-2.1f*exposure,0.f,1.f)*(.82f-.62f*action)*band;
        return opacity({.31f,.19f,.50f,1.f},shade);
    };
    const auto uv=[](int ring,int edge){
        const float radius=float(ring)/4.f,a=turn*float(edge)/24.f;
        return Point{radius*std::cos(a),radius*std::sin(a)};
    };
    const auto at=[&](Point q){return Point{moon.x+rx*q.x,moon.y+ry*q.y};};
    for(int ring=0;ring<4;++ring)for(int edge=0;edge<24;++edge){
        const auto a=uv(ring,edge),b=uv(ring+1,edge),c=uv(ring+1,edge+1),d=uv(ring,edge+1);
        paint.face(at(a),at(b),at(c),surface(a.x,a.y),surface(b.x,b.y),surface(c.x,c.y));
        if(ring)paint.face(at(a),at(c),at(d),surface(a.x,a.y),surface(c.x,c.y),surface(d.x,d.y));
    }
}

template<class P> void solarMeridian(const P& paint,float phase,float action)
{
    // The inner meridian turns about the vertical bearings of the orange
    // globe. Its far half vanishes behind the globe. The two copper stays
    // passing in front keep their original colour and occlude the moving band.
    constexpr Point center{.114f,.361f};
    const float yaw=2.f*phase;
    const auto rim=[&](float latitude){
        const float side=std::cos(latitude);
        return Point{center.x+.048f*side*std::cos(yaw),
                     center.y+.264f*std::sin(latitude)+.043f*side*std::sin(yaw)};
    };
    const auto visibility=[&](Point q,float latitude){
        const float depth=std::cos(latitude)*std::sin(yaw);
        const float front=std::clamp(7.f*depth,0.f,1.f);
        const float upper=.174f+3.18f*(q.x-.085f);
        const float lower=.408f+2.27f*(q.x-.080f);
        return front*std::clamp((std::abs(q.y-upper)-.020f)/.022f,0.f,1.f)*
                     std::clamp((std::abs(q.y-lower)-.020f)/.022f,0.f,1.f);
    };
    // A warm-to-cool reflection rolls around the actual glass sun. Moving
    // a wide reflection makes the rotation readable through the brass cage.
    const auto sphere=[&](float radius,float angle){
        return Point{center.x+.030f*radius*std::cos(angle),center.y+.180f*radius*std::sin(angle)};
    };
    const auto glass=[&](Point q){
        const float u=(q.x-center.x)/.030f,v=(q.y-center.y)/.180f;
        const float z=std::sqrt(std::max(0.f,1.f-u*u-v*v));
        const float exposure=u*std::sin(yaw)+z*std::cos(yaw)-.16f*v;
        const float clearance=std::min(std::abs(q.y-(.174f+3.18f*(q.x-.085f))),
                                       std::abs(q.y-(.408f+2.27f*(q.x-.080f))));
        const float coverage=std::clamp((clearance-.014f)/.026f,0.f,1.f);
        const float shine=std::clamp(1.8f*exposure-.30f+.85f*action,0.f,1.f);
        return Tint{.38f+.62f*shine,.115f+.75f*shine,.030f+.31f*shine,
                    (.56f+.16f*shine)*coverage};
    };
    for(int band=0;band<4;++band)for(int j=0;j<20;++j){
        const float a=turn*float(j)/20.f,b=turn*float(j+1)/20.f;
        const auto p=sphere(float(band)/4.f,a),q=sphere(float(band+1)/4.f,a);
        const auto r=sphere(float(band+1)/4.f,b),s=sphere(float(band)/4.f,b);
        paint.face(p,q,r,glass(p),glass(q),glass(r));
        if(band)paint.face(p,r,s,glass(p),glass(r),glass(s));
    }
    for(int j=0;j<36;++j){
        const float a=turn*float(j)/36.f,b=turn*float(j+1)/36.f,m=.5f*(a+b);
        const auto from=rim(a),to=rim(b),between=rim(m);
        const float cover=visibility(between,m);
        if(cover<.015f)continue;
        paint.stroke(from,to,.055f,{.37f,.16f,.032f,.94f*cover});
        paint.stroke({from.x,from.y-.008f},{to.x,to.y-.008f},.030f,{1.f,.77f,.34f,.98f*cover});
    }
    // A brass solar bead rides the exposed equatorial rail. Fade it behind the
    // frame on the far side instead of letting it shine through the armillary.
    const float orbit=2.f*phase+.35f,beadVisibility=std::clamp(4.f*std::sin(orbit),0.f,1.f);
    const Point bead{.112f+.065f*std::cos(orbit),.313f+.124f*std::cos(orbit)+.088f*std::sin(orbit)};
    paint.oval(bead,.0100f,.057f,{1.f,.86f,.47f,beadVisibility},{.48f,.24f,.075f,beadVisibility},14);
    paint.oval({bead.x-.0015f,bead.y-.011f},.0032f,.016f,{1.f,.97f,.79f,beadVisibility},{1.f,.87f,.57f,.26f*beadVisibility},10);
}

template<class P> void mushroomLanterns(const P& paint,float phase,float seconds,float action)
{
    constexpr Point gills[]={{.817f,.344f},{.861f,.233f},{.918f,.180f}};
    for(int j=0;j<3;++j){
        const auto from=gills[j];
        const float bright=std::max(action,.47f+.44f*std::sin(3.f*phase+float(j)*1.6f));
        paint.oval(from,.017f,.039f,{1.f,.84f,.26f,bright},{.98f,.58f,.08f,0.f});
        for(int s=0;s<2;++s){
            const float k=fract(seconds/3.f+float(j)*.32f+float(s)*.53f);
            const float x=from.x+.008f*std::sin(turn*k+float(j+s))+.009f*k;
            const float y=from.y+.038f+.252f*k;
            paint.glow({x,y},.024f,{1.f,.89f,.44f,.85f*std::sin(turn*.5f*k)});
        }
    }
}

template<class Map,class Emit> bool draw(int kind,float phase,float seconds,float height,Map map,Emit emit,float action=0.f)
{
    const Paint<Map,Emit> paint{height,map,emit};
    switch (kind)
    {
    case 2: deepCurrent(paint,phase,seconds,action); return true;
    case 3: velvetHour(paint,phase,action); return true;
    case 7: sakuraDaydream(paint,seconds,action); return true;
    case 8: velvetSenpai(paint,phase,action); return true;
    case 10: seasideReverie(paint,phase,action); return true;
    case 12: dreamOrrery(paint,phase,action); return true;
    case 14: arcadeCabinet(paint,seconds,action); return true;
    case 15: paperDistrict(paint,phase,action); return true;
    case 17: prism(paint,phase,action); return true;
    case 18: mushroomLanterns(paint,phase,seconds,action); return true;
    case 19: solarMeridian(paint,phase,action); return true;
    default: return false;
    }
}
}
