/** Animated details mounted on the original four illustrated skins. LGPL-2.1-only. */
#pragma once
#include "llaelocraftedlayout.h"
#include "llaeloeditoriallayout.h"
#include "llaelopixelblushlayout.h"

namespace AeloLegacyScene
{
using AeloCrafted::Point;
using AeloCrafted::Tint;
using AeloCrafted::halo;
using AeloCrafted::line;
using AeloCrafted::triangle;
constexpr float tau=6.283185307f;

// Source-space anchors are crop-local, as in the original fitted chrome painters.
// The cap stays the same size when the bar gets longer or a user hides shortcuts.
template<class Emit> void dock(std::string_view id,int width,int height,double seconds,bool motion,
                                Emit emit,double shutterAt=-100.,float action=0.f)
{
    if(!motion||width<30||height<20)return;
    const float w=float(width),h=float(height),phase=float(std::fmod(seconds,12.))/12.f;
    if(const auto material=AeloCrafted::theme(id);material!=AeloCrafted::Theme::None)
    {
        AeloCrafted::scene(material,AeloCrafted::Part::Dock,width,height,seconds,true,emit);
        const auto cap=AeloCrafted::dockInsets(material,height);
        const auto [left,right]=AeloDockFit::ends(w,float(cap[0]),float(cap[1]));
        if(material==AeloCrafted::Theme::SampleRoom)
        {
            // Tension travels from the pinned swatch to the needle. Catch the
            // shaft on the upstroke and tighten the last loop when a tool opens.
            const float u=.5f-.5f*std::cos(tau*phase*2.f),lift=std::sin(tau*phase*6.f);
            const auto stitch=[&](float x,float y){return Point{w-right+(44.f+86.f*u+x)/355.f*right,
                (171.f-23.f*u+y)/410.f*h};};
            const auto glint=stitch(.75f*(13.f+6.f*lift),-.75f*(40.f+20.f*lift));
            halo(glint,h*.046f,{1.f,.97f,.83f,.4f+.23f*lift+.36f*action},emit);
            Point prev=stitch(0,0);
            for(int n=1;n<=10;++n)
            {
                const float k=float(n)*.1f;
                const auto end=stitch(-21.f*k,(-7.f-6.f*lift)*(1.f-.82f*action)*std::sin(k*tau*.5f)+6.f*k);
                line(prev,end,std::clamp(.011f*h,.64f,1.4f),{.55f,.18f,.24f,.78f},emit);prev=end;
            }
        }
        else
        {
            // Both locomotive lamps wash the wet metal below them. A short
            // passing reflection lengthens, then recedes into the platform.
            for(float lamp:{128.f,218.f})
            {
                const float x=lamp*left/330.f;
                const float wash=.5f-.5f*std::cos(phase*tau*3.f-.007f*lamp);
                const float y=h*(.788f+.088f*wash+.068f*action);
                const float radius=std::min(.074f*h,.13f*left);
                const auto edge=[&](float dx,float dy,float a){return AeloCrafted::Colored{x+dx,dy,{1.f,.68f,.31f,a}};};
                const auto hot=edge(0,h*.714f,.31f+.22f*wash+.42f*action);
                const auto end=edge(0,y,0);
                emit(hot,edge(-radius,y,0),end);
                emit(hot,end,edge(radius,y,0));
            }
        }
        return;
    }
    if(id=="contact_sheet")
    {
        const auto cap=AeloEditorial::dockInsets(height);
        const auto [left,right]=AeloDockFit::ends(w,float(cap[0]),float(cap[1]));
        const auto map=[&](float x,float y){return Point{x<368?x/368*left:w-right+(x-1808)/364*right,y/408*h};};
        const float exposure=float(std::fmod(seconds,4.));
        const double click=seconds-shutterAt;
        const float elapsed=click>=0.&&click<.72?float(click):exposure;
        const float closed=elapsed<.72f?std::pow(std::sin(elapsed*tau/1.44f),2.f):0.f;
        // Six overlapping blades close around the actual entrance pupil. The brass barrel stays put.
        const Point hub=map(226,199);
        const float rx=left*64.f/368,ry=h*64.f/408;
        const auto iris=[&](float angle,float radius){return Point{hub.x+std::cos(angle)*rx*radius,hub.y+std::sin(angle)*ry*radius};};
        for(int i=0;closed>.001f&&i<6;++i){const float a=tau*float(i)/6,b=a+tau/6;
            const float inner=1.f-.87f*closed;
            const Tint blade{.14f+.013f*float(i),.115f,.097f,.92f*closed};
            triangle(iris(a,1),iris(b,1),iris(b+.34f*closed,inner),blade,emit);
            triangle(iris(a,1),iris(b+.34f*closed,inner),iris(a+.34f*closed,inner),blade,emit);
            line(iris(a,1),iris(a+.34f*closed,inner),.8f,{.73f,.57f,.39f,.68f*closed},emit);}
        // An exposure develops within the tilted print borders, never across its paper mount.
        for(int i=0;i<4;++i){const float u=float(i%2)*.5f,v=float(i/2)*.5f;
            const auto cell=[&](float s,float t){return map(1944.f+177.f*s-64.f*t,100.f+53.f*s+183.f*t);};
            const float develop=.5f-.5f*std::cos(tau*phase*3.f-float(i)*.98f);
            const Tint emulsion{.19f,.10f,.052f,.46f*develop*develop*(1.f-.83f*action)};
            if(i==3)triangle(cell(u+.035f,v+.035f),cell(u+.44f,v+.035f),cell(u+.035f,v+.43f),emulsion,emit);
            else{triangle(cell(u+.035f,v+.035f),cell(u+.46f,v+.035f),cell(u+.46f,v+.46f),emulsion,emit);
                triangle(cell(u+.035f,v+.035f),cell(u+.46f,v+.46f),cell(u+.035f,v+.46f),emulsion,emit);}}
        const float irisLight=std::max(closed,action);
        if(irisLight>.005f)
        {
            // A cyan lens coating catches light as the shutter releases.
            const auto glint=iris(-2.65f+.96f*irisLight,.84f);
            halo(glint,std::min(rx,ry)*.46f,{.58f,.94f,1.f,.78f*irisLight},emit);
        }
        return;
    }
    if(id!="pixel_blush")return;
    const auto cap=AeloPixelBlush::consoleInsets(height);
    const auto ends=AeloDockFit::ends(w,float(cap[0]),float(cap[1]));
    const float left=std::round(ends[0]),right=std::round(ends[1]);
    const auto map=[&](float x,float y){
        using namespace AeloPixelBlush;
        return Point{x<dockLeftCut?x/dockLeftCut*left:w-right+(x-dockRightCut)/(dockWidth-dockRightCut)*right,
            y/dockHeight*h};};
    const auto pixel=[&](Point p,float step,Tint color){const float x=std::round(p.x),y=std::round(p.y);
        triangle({x,y},{x+step,y},{x+step,y+step},color,emit);
        triangle({x,y},{x+step,y+step},{x,y+step},color,emit);};
    // The little handheld face sends a pixel heart; the rabbit snores on its cushion.
    const float size=std::max(1.f,std::round(h/48.f));
    for(int i=0;i<2;++i){const float beat=std::fmod(phase*3.f+float(i)*.5f,1.f);
        const Point origin=i?map(1510+17*beat+9*std::sin(beat*tau),78-39*beat):map(210,111-19*beat-13*action);
        const float opacity=std::max(std::sin(beat*tau*.5f),action);
        const Tint tint=i?Tint{.65f,.25f,.45f,.86f*opacity}:Tint{.83f,.22f,.46f,.95f*opacity};
        const std::array<unsigned,4> rows=i?std::array<unsigned,4>{7,2,4,7}:std::array<unsigned,4>{10,15,6,0};
        const float step=size+(!i&&action>.63f&&h>=48.f?1.f:0.f);
        for(int row=0;row<4;++row)for(int col=0;col<4;++col)if(rows[row]&(1u<<unsigned(3-col)))
            pixel({origin.x+float(col)*step-1.5f*(step-size),origin.y+float(row)*step},step,tint);}
}

template<class Emit> void window(std::string_view id,int w,int h,double seconds,bool motion,Emit emit)
{
    if(!motion||w<60||h<45)return;
    const float turn=float(std::fmod(seconds,12.))/12.f;
    // Find each illustrated subject in the production texture patches. This also handles
    // short/folded title bars and different border widths without animating live labels.
    const auto detail=[&](const auto& p){
        const auto mount=[&](float u,float v,auto effect){
            if(u<p.sx||v<p.sy||u>=p.sx+p.sw||v>=p.sy+p.sh||p.sw<=0||p.sh<=0||p.w<=0||p.h<=0)return;
            const Point at{float(p.x)+(u-float(p.sx))/float(p.sw)*float(p.w),float(p.y)+(v-float(p.sy))/float(p.sh)*float(p.h)};
            const float scale=std::clamp(std::min(float(p.w)/float(p.sw),float(p.h)/float(p.sh)),.18f,.85f);
            effect(at,scale);};
        const auto gleam=[&](Point at,float r,float intensity,Tint tint){
            if(intensity<.015f)return;
            tint.a*=intensity;halo(at,r*1.7f,tint,emit);
            line({at.x-r,at.y},{at.x+r,at.y},1.f,tint,emit);
            line({at.x,at.y-r*.85f},{at.x,at.y+r*.85f},1.f,tint,emit);};
        if(id=="pixel_blush"&&p.asset==2){
            // Three stepped highlights chase the satin folds from the knot to the tail.
            constexpr std::array points{Point{113,36},Point{55,44},Point{29,91}};
            for(std::size_t i=0;i<points.size();++i)mount(points[i].x,points[i].y,[&](Point at,float s){
                const float pulse=std::max(0.f,std::cos(tau*(turn*3.f-float(i)*.12f)));
                gleam({std::round(at.x),std::round(at.y)},std::max(2.f,std::round(8*s)),pulse*pulse,{1.f,.94f,.97f,.9f});});
        }else if(id=="contact_sheet"&&p.asset==0){
            // A warm reflection turns along the brass closure. The paper corners lift in mesh().
            mount(719,147,[&](Point at,float s){const float r=std::max(2.5f,23.f*s);
                Point prev{at.x+r*std::cos(tau*turn*2),at.y+r*std::sin(tau*turn*2)};
                for(int n=1;n<=8;++n){const float a=tau*turn*2+float(n)*.13f;
                    Point tip{at.x+r*std::cos(a),at.y+r*std::sin(a)};
                    line(prev,tip,1.25f,{1.f,.83f,.52f,.82f*float(n)/8.f},emit);prev=tip;}});
        }else if(id=="sample_room"&&p.asset==2){
            // Two pins retain the hem. Light travels along their heads and the loose diagonal threads.
            for(auto pin:{Point{103,583},Point{1142,583}})mount(pin.x,pin.y,[&](Point at,float s){
                const float pulse=std::max(0.f,std::cos(tau*turn*2.f+pin.x*.003f));
                gleam(at,std::max(2.f,14.f*s),pulse*pulse,{1.f,.89f,.70f,.9f});});
        }else if(id=="night_service"&&p.asset==2){
            // A moving station light catches the golden screws and skims along the lower metal sill.
            for(auto pin:{Point{298,43},Point{981,43}})mount(pin.x,pin.y,[&](Point at,float s){
                const float pulse=.5f+.5f*std::cos(tau*(turn*3.f-pin.x/1266.f));
                gleam(at,std::max(2.f,s*14.f),pulse*pulse,{1.f,.69f,.29f,.9f});});
            const float x=160.f+950.f*(.5f-.5f*std::cos(tau*turn*2.f));
            mount(x,592.f,[&](Point at,float s){const float r=std::max(4.f,s*25.f);
                line({at.x-r,at.y},{at.x+r,at.y},1.4f,{1.f,.67f,.32f,.65f},emit);
                halo(at,3.f,{1.f,.77f,.44f,.55f},emit);});
        }
    };
    if(id=="pixel_blush")AeloPixelBlush::chrome(AeloPixelBlush::Surface::Window,w,h,detail);
    else if(id=="contact_sheet")AeloEditorial::chrome(AeloEditorial::Part::Window,w,h,detail);
    else if(const auto theme=AeloCrafted::theme(id);theme!=AeloCrafted::Theme::None)
        AeloCrafted::chrome(theme,AeloCrafted::Part::Window,w,h,detail);
}

// Only action keys use the moving material highlight. The dense rows of utility controls
// and edit fields keep their original paint so text and focus feedback remain clear.
template<class Emit> void key(std::string_view id,int width,int height,double seconds,bool motion,Emit emit,int position=0)
{
    if(!motion||width<20||height<20)return;
    const float w=float(width),h=float(height);
    const float turn=float(std::fmod(seconds,12.))/12.f;
    const float phase=std::fmod(turn*2.f+float(unsigned(position)%17u)/17.f,1.f);
    if(phase>=.36f)return;
    const float u=phase/.36f,pulse=std::sin(u*tau*.5f);
    if(id=="contact_sheet"){
        const float cap=std::min(8.f,h*.22f);
        const Point fold{w-cap*(.45f+u*.48f),h-cap*(.42f+(1.f-u)*.48f)};
        line({fold.x-1.7f,fold.y+1.5f},{fold.x+1.7f,fold.y-1.5f},1.1f,{1.f,.94f,.76f,.82f*pulse},emit);
    }else if(id=="sample_room"){
        // Follow the brass eyelet in the top band of the actual hanging tag.
        const float eye=std::min(10.f,w*.17f),top=std::min(24.f,h*.40f),a=3.7f+1.75f*u;
        const Point p{w*.5f+std::cos(a)*eye*.48f,top*(.31f+.15f*std::sin(a))};
        halo(p,2.4f,{1.f,.88f,.61f,.78f*pulse},emit);
    }else if(id=="night_service"){
        // The gilded lower-left corner of the perforated ticket catches the station lamps.
        const float x=5.f+u*std::min(w*.25f,20.f),y=h-5.f;
        line({x-2.f,y},{x+2.f,y},1.2f,{1.f,.82f,.43f,.83f*pulse},emit);
    }
}
}
