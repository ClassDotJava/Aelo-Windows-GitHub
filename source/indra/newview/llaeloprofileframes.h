/** Profile artwork with fixed reading openings and authored local activity. */
#pragma once
#include "llaelodecorationartdata.h"
#include "llaelobannerscene.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloProfileFrames {
using Bounds=AeloBannerScenes::Bounds;
struct Part { Bounds bounds; float x=0.f,y=0.f,turn=0.f,dx=0.f,dy=0.f; int mode=0; };
struct Fit { std::array<float,2> top{.42f,.58f},bottom{.42f,.58f};float linkX=32.f,linkY=32.f; };
struct Scene { const char* id; std::array<Part,3> parts; AeloBannerScenes::Activity activity;Fit fit{}; };
struct Rect {int left,top,right,bottom;int width()const{return right-left;}int height()const{return top-bottom;}};
struct Layout { std::array<float,6> x{},y{},u{},v{},topX{},topU{},bottomX{},bottomU{};float scale=0.f,w=0.f,h=0.f; };
inline void horizontal(std::array<float,6>& dst,std::array<float,6>& src,float left,float right,float w,float f,std::array<float,2> cuts,float link){
    // A full print repeat may be wider than the quiet middle band. Retain a
    // positive centre strip instead of reversing its texture or screen bounds.
    link=std::min(link,w*(cuts[1]-cuts[0])*.45f);
    src={0.f,cuts[0],cuts[0]+link/w,cuts[1]-link/w,cuts[1],1.f};
    const float centre=(left+right)*.5f+((cuts[0]+cuts[1])*.5f-.5f)*w*f;
    const float half=(w*(cuts[1]-cuts[0])-2.f*link)*f*.5f;
    dst={left,left+w*cuts[0]*f,centre-half,centre+half,right-w*(1.f-cuts[1])*f,right};
}
inline Layout layout(const AeloDecorationData::Entry& a,Rect box,const Fit& fit=Fit()){
    Layout out;const float w=float(a.width),h=float(a.height);
    if(w<=0.f||h<=0.f||box.width()<=20||box.height()<=20)return out;
    const float thickness=float(std::max(1,*std::max_element(a.margins.begin(),a.margins.end())));
    const float f=std::min({1.f,120.f/thickness,float(box.width()-20)/w,float(box.height()-20)/h});out.scale=f;out.w=w;out.h=h;
    // Complete corners and the central ornament keep a uniform scale. Only
    // narrow, quiet connector material fills a wider or taller profile.
    horizontal(out.x,out.u,float(box.left+6),float(box.right-6),w,f,{.42f,.58f},fit.linkX);
    horizontal(out.topX,out.topU,float(box.left+6),float(box.right-6),w,f,fit.top,fit.linkX);
    horizontal(out.bottomX,out.bottomU,float(box.left+6),float(box.right-6),w,f,fit.bottom,fit.linkX);
    const float link=fit.linkY,cy=float(box.top+box.bottom)*.5f;
    out.v={0.f,.30f,.30f+link/h,.70f-link/h,.70f,1.f};
    // y is top-down in source space, and native screen y increases upward.
    out.y={float(box.top-6),float(box.top-6)-h*.30f*f,cy+(h*.40f-2.f*link)*f*.5f,
           cy-(h*.40f-2.f*link)*f*.5f,float(box.bottom+6)+h*.30f*f,float(box.bottom+6)};
    return out;
}
inline float mapped(float p,const std::array<float,6>& src,const std::array<float,6>& dst){
    const float value=std::clamp(p,0.f,1.f);
    for(int i=0;i<5;++i)if(value<=src[std::size_t(i+1)]){
        const float t=(value-src[std::size_t(i)])/(src[std::size_t(i+1)]-src[std::size_t(i)]);
        return dst[std::size_t(i)]+t*(dst[std::size_t(i+1)]-dst[std::size_t(i)]);
    }
    return dst.back();
}
inline std::array<float,2> point(const Layout& l,float u,float v){
    return {v<=.30f?mapped(u,l.topU,l.topX):v>=.70f?mapped(u,l.bottomU,l.bottomX):mapped(u,l.u,l.x),mapped(v,l.v,l.y)};
}
inline float inverse(float p,const std::array<float,6>& src,const std::array<float,6>& dst){
    for(int i=0;i<5;++i){const auto n=std::size_t(i);if(p>=std::min(dst[n],dst[n+1])&&p<=std::max(dst[n],dst[n+1]))
        return src[n]+(src[n+1]-src[n])*(p-dst[n])/(dst[n+1]-dst[n]);}
    return p==dst.front()?0.f:1.f;
}
inline std::array<float,2> sourcePoint(const Layout& l,float x,float y){
    const float v=inverse(y,l.v,l.y);
    return {v<=.30f?inverse(x,l.topU,l.topX):v>=.70f?inverse(x,l.bottomU,l.bottomX):inverse(x,l.u,l.x),v};
}
inline Rect reading(const AeloDecorationData::Entry& a,Rect box,const Fit& fit=Fit()){
    const auto l=layout(a,box,fit);if(l.scale<=0.f)return box;
    // The rim keeps its own scale all the way round. Only plain connector
    // stretches, so it never takes room from what is read inside.
    const auto rim=[&](int side){return 16+int(std::ceil(float(a.margins[std::size_t(side)])*l.scale));};
    return {box.left+rim(0),box.top-rim(1),box.right-rim(2),box.bottom+rim(3)};
}
template<class Emit>void compose(const Layout& l,Emit emit,bool hollow=true){
    if(l.scale<=0.f)return;
    for(int r=0;r<5;++r)for(int c=0;c<5;++c){
        if(hollow&&r>0&&r<4&&c>0&&c<4)continue;
        const auto& x=r==0?l.topX:r==4?l.bottomX:l.x;
        const auto& u=r==0?l.topU:r==4?l.bottomU:l.u;
        const auto col=std::size_t(c),row=std::size_t(r);
        const float left=x[col],right=x[col+1],top=l.y[row],bottom=l.y[row+1];
        const float u0=u[col],u1=u[col+1],v0=l.v[row],v1=l.v[row+1];
        const bool across=(r==0||r==4)&&(c==1||c==3),down=(c==0||c==4)&&(r==1||r==3);
        if(!across&&!down){emit(left,top,right,bottom,u0,v0,u1,v1);continue;}
        const float length=across?right-left:top-bottom;
        const float natural=std::max(across?(u1-u0)*l.w*l.scale:(v1-v0)*l.h*l.scale,length/128.f);
        // Repeat only quiet connector material at its natural scale. Complete
        // buttons, portraits, clips and corner ornaments never enter a repeat.
        for(int tile=0;tile<128;++tile){
            const float offset=float(tile)*natural;if(offset>=length)break;
            const float end=std::min(length,offset+natural),fraction=(end-offset)/natural;
            const bool reverse=tile%2!=0;
            if(across){const float start=reverse?u1:u0,finish=start+(reverse?-1.f:1.f)*(u1-u0)*fraction;
                emit(left+offset,top,left+end,bottom,start,v0,finish,v1);
            }else{const float start=reverse?v1:v0,finish=start+(reverse?-1.f:1.f)*(v1-v0)*fraction;
                emit(left,top-offset,right,top-end,u0,start,u1,finish);}
        }
    }
}
inline std::array<float,2> sample(const Scene& scene,float u,float v,double time,bool motion,float aspect){
    if(!motion)return {u,v};
    const float p=AeloBannerScenes::phase(time,8.f,true);float du=0.f,dv=0.f;
    for(const auto& part:scene.parts){
        const float mask=AeloBannerScenes::edge(part.bounds,u,v);if(mask<=0.f)continue;
        const float angle=part.turn*(part.mode==3?p:std::sin(p)),x=(u-part.x)*aspect,y=v-part.y;
        if(part.mode==2){
            const float fold=.26f*(.5f-.5f*std::cos(2.f*p));
            const float cs=std::cos(part.turn),sn=std::sin(part.turn),across=-x*sn+y*cs;
            const float wing=AeloBannerScenes::smooth(.025f,.08f,std::abs(across));
            const float delta=across*fold/(1.f-fold)*wing*mask;
            du-=sn*delta/aspect;dv+=cs*delta;
        }else{
            const float weight=part.mode==3?mask*(1.f-AeloBannerScenes::smooth(.060f,.075f,std::sqrt(x*x+y*y))):mask;
            du+=((std::cos(angle)*x-std::sin(angle)*y-x)/aspect+part.dx*std::sin(p+v*3.f))*weight;
            dv+=(std::sin(angle)*x+std::cos(angle)*y-y+part.dy*std::sin(p+u*4.f))*weight;
        }
    }
    return {std::clamp(u+du,0.f,1.f),std::clamp(v+dv,0.f,1.f)};
}
}
