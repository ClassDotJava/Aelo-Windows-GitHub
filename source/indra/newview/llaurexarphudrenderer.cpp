/** Original procedural artwork: separately drawn frame, badge, icon, fill and gloss. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarphudrenderer.h"
#include "llaurexashoes.h"
#include "llaurexarphudpolicy.h"
#include "llaurexaprofiledraw.h"
#include "llaurexaglass.h"
#include "llviewercontrol.h"
#include "llaurexathemepalette.h"
#include "llrender2dutils.h"
#include "llfontgl.h"
#include <vector>
#include <utility>
namespace {
F32 luminance(const LLColor4& color)
{
    const auto linear=[](F32 value){
        value=llclamp(value,0.f,1.f);
        return value<=.04045f?value/12.92f:std::pow((value+.055f)/1.055f,2.4f);
    };
    return .2126f*linear(color.mV[0])+.7152f*linear(color.mV[1])+.0722f*linear(color.mV[2]);
}

bool readable(const LLColor4& ink,const LLColor4& background)
{
    const auto text=luminance(ink),surface=luminance(background);
    return (std::max(text,surface)+.05f)/(std::min(text,surface)+.05f)>=4.5f;
}

// A word tells a new resident more than "37%" does.
const char* level(double value,double warning,double critical)
{
    return value<=critical?"Urgent":value<=warning?"Low":value<65.?"Okay":value<85.?"Good":"Great";
}

void icon(const std::string& name,F32 x,F32 y,F32 scale,const LLColor4& color)
{
    const auto px=[&](F32 dx){return ll_round(x+dx*scale);};
    const auto py=[&](F32 dy){return ll_round(y+dy*scale);};
    const auto triangle=[&](F32 ax,F32 ay,F32 bx,F32 by,F32 cx,F32 cy){
        gl_triangle_2d(px(ax),py(ay),px(bx),py(by),px(cx),py(cy),color,true);
    };
    const auto circle=[&](F32 dx,F32 dy,F32 radius){
        gGL.color4fv(color.mV);
        gl_circle_2d(x+dx*scale,y+dy*scale,radius*scale,20,true);
    };
    if(name=="heart"){circle(-5,4,7);circle(5,4,7);triangle(-12,3,12,3,0,-13);}
    else if(name=="food"){circle(0,0,10);gl_line_2d(px(0),py(9),px(4),py(16),color);triangle(3,13,11,15,6,8);}
    else if(name=="drop"){circle(0,-4,9);triangle(-8,0,8,0,0,15);}
    else if(name=="bolt"){triangle(4,15,-9,-2,4,-2);triangle(-4,-15,9,2,-4,2);}
    else{gl_rect_2d(px(-11),py(12),px(11),py(-1),color);triangle(-11,0,11,0,0,-14);}
}
}
void AurexaRPHUDRenderer::draw(const AurexaRPStats::Values& shown,const AurexaRPStats::Values& raw,
                               const AurexaRPStats::Values& flash,F64 now,F64 warning,F64 critical,
                               const Options& o)
{
    using namespace AurexaRPStats;
    using AurexaProfileDraw::mix;
    const auto& p=AurexaThemePalette::current();
    const auto frame=o.frame=="auto"?p.frameStyle:o.frame;
    const auto fill=o.fill=="auto"?p.fillStyle:o.fill;
    const bool light=luminance(p.surface)>.29f;
    const LLColor4 base=mix(p.surface,light?LLColor4::white:LLColor4::black,.22f);
    const LLColor4 safeInk=light?LLColor4(.075f,.085f,.105f,1):LLColor4(.96f,.97f,.99f,1);
    const LLColor4 ink=readable(p.text,base)?p.text:safeInk;
    const LLColor4 muted=readable(p.muted,base)?p.muted:mix(ink,base,.21f);
    const LLColor4 edge=mix(p.frame,ink,light?.24f:.20f);
    const LLColor4 bed=mix(base,ink,light?.09f:.13f);
    const LLColor4 highlight=mix(base,p.accent,light?.17f:.22f);
    const F32 radius=frame=="block"?4.f:frame=="organic"?16.f:10.f;
    const F32 alpha=o.opacity;
    auto* font=LLFontGL::getFont(LLFontDescriptor(p.font,"Small",LLFontGL::NORMAL));
    if(!font) font=LLFontGL::getFontSansSerifSmall();
    if(!font) return;
    // Scale floater-local geometry so the parent UI origin is only applied once.
    const auto pixel=[&](int value){return ll_round(F32(value)*o.scale);};
    const auto triangle=[&](int ax,int ay,int bx,int by,int cx,int cy,const LLColor4& color){
        gl_triangle_2d(pixel(ax),pixel(ay),pixel(bx),pixel(by),pixel(cx),pixel(cy),color,true);
    };
    const auto box=[&](int x,int y,int w,int h,F32 rounding,const LLColor4& top,const LLColor4& bottom){
        AurexaProfileDraw::rounded(LLRect(pixel(x),pixel(y+h),pixel(x+w),pixel(y)),rounding*o.scale,top%alpha,bottom%alpha);
    };
    const auto label=[&](const std::string& text,int x,int y,const LLColor4& color,int width,
                         LLFontGL::HAlign align=LLFontGL::LEFT,U8 style=LLFontGL::NORMAL){
        font->renderUTF8(text,0,F32(pixel(x)),F32(pixel(y)),color%alpha,align,LLFontGL::BASELINE,style,
                         LLFontGL::NO_SHADOW,S32_MAX,pixel(width),nullptr,true);
    };

    const int count=4+int(o.split)+int(o.energy);
    const auto size=AurexaRPHUDPolicy::size(o.horizontal,o.compact,1.,o.columns,count);
    const int rowHeight=o.compact?29:43;
    const int width=(size.width-28)/o.columns;
    const std::array<Need,6> order{{Health,Food,Hygiene,Sanity,o.split?Drink:Energy,Energy}};
    box(1,1,size.width-2,size.height-2,radius,edge,mix(edge,base,.7f));
    box(2,2,size.width-4,size.height-4,radius,highlight,base);
    const auto artwork=AurexaGlass::artStyle();
    if(!artwork.empty())
        AurexaPremium::frame(artwork,LLRect(pixel(2),pixel(size.height-2),pixel(size.width-2),pixel(2)),F32(now),
                            !o.reduced&&gSavedSettings.getBOOL("AurexaPremiumMotion"),alpha*.82f,o.compact);
    box(12,size.height-36,size.width-24,1,0,edge,edge);
    if(frame=="organic"||frame=="glossy")
    {
        const LLColor4 jewel=mix(p.accent,ink,.3f)%alpha;
        triangle(13,size.height-33,17,size.height-29,21,size.height-33,jewel);
        triangle(13,size.height-33,17,size.height-37,21,size.height-33,jewel);
    }

    for(int i=0;i<count;++i)
    {
        const auto need=order[i];
        const bool combined=need==Food&&!o.split;
        const double current=combined?std::min(shown[Food],shown[Drink]):shown[need];
        const double real=combined?std::min(raw[Food],raw[Drink]):raw[need];
        const int x=14+i%o.columns*width;
        const int y=size.height-44-(i/o.columns+1)*rowHeight;
        const int barLeft=x+(o.compact?28:36);
        const int barWidth=width-(o.compact?38:46);
        const int barY=y+(o.compact?2:5);
        const auto colorIndex=need==Drink?Hygiene:need==Energy?Food:need;
        const auto tone=o.custom[colorIndex]?o.fillOverrides[colorIndex]:p.fills[colorIndex];
        const auto color=mix(tone,light?LLColor4::black:LLColor4::white,.10f);
        const auto bright=mix(color,LLColor4::white,.18f+p.gloss*.15f);
        const auto dark=mix(color,LLColor4::black,.22f);
        const auto iconName=need==Drink?"drop":need==Energy?"bolt":o.icons[need];

        if(!o.compact) box(x,y+1,width-4,rowHeight-4,radius*.65f,mix(bed,highlight,.58f),base);
        const int iconY=y+(o.compact?15:22);
        box(x+3,iconY-11,22,22,frame=="block"?3.f:8.f,mix(tone,base,.69f),bed);
        icon(iconName,F32(x+14)*o.scale,F32(iconY)*o.scale,.54f*o.scale,mix(color,ink,.32f)%alpha);
        const int textY=y+(o.compact?13:21);
        label(combined?"Food & Drink":need==Sanity?"Fun":labels[need],barLeft,textY,ink,barWidth-43);
        const auto pulse=F32(AurexaRPHUDPolicy::pulse(real,warning,now,o.reduced));
        label(o.words?std::string(level(real,warning,critical)):llformat("%.0f%%",real),barLeft+barWidth,textY,real<=critical?mix(color,ink,.45f):muted,
              45,LLFontGL::RIGHT,LLFontGL::BOLD);
        const int thickness=o.compact?5:8;
        box(barLeft,barY,barWidth,thickness,4,bed,bed);
        const int end=ll_round(F32(AurexaRPHUDPolicy::fraction(current))*F32(barWidth));
        const auto lit=mix(dark,bright,pulse);
        if(fill=="segmented"||frame=="block")
        {
            const int segments=12;
            for(int segment=0;segment<segments;++segment)
            {
                const int left=segment*barWidth/segments;
                const int segmentWidth=(segment+1)*barWidth/segments-left-2;
                box(barLeft+left,barY,std::min(segmentWidth,end-left),thickness,1,lit,dark);
            }
        }
        else if(end>0)
        {
            const int tip=fill=="angled"?std::min(5,end):0;
            box(barLeft,barY,end-tip,thickness,tip?1.f:4.f,lit,dark);
            if(tip) triangle(barLeft+end-tip,barY,barLeft+end,barY+thickness,
                             barLeft+end-tip,barY+thickness,lit%alpha);
            if(!o.reduced&&end>12)
            {
                const int glint=int(std::fmod(now*.25+i*.17,1.)*barWidth);
                if(glint<end-5) box(barLeft+glint,barY+thickness-2,5,1,1,bright,bright);
            }
        }
        const auto change=flash[need];
        const auto age=now-std::abs(change);
        if(!o.reduced&&change&&age<.5)
        {
            const auto tint=change<0?LLColor4(1,.31f,.38f,1):LLColor4(.32f,.88f,.63f,1);
            box(barLeft,barY,end,thickness,4,tint%F32(.5-age),tint%F32(.5-age));
        }
    }

    // One plain sentence: how you feel and, when there is a single problem,
    // what fixes it.
    std::string effects;
    if(o.collapsed) effects="Collapsed · rest to recover";
    else if(o.paused) effects="Needs paused";
    else
    {
        std::vector<std::pair<const char*,const char*>> problems;
        if(raw[Food]<=warning) problems.push_back({"hungry","eating will fix it"});
        if(raw[Drink]<=warning) problems.push_back({"thirsty","have a drink"});
        if(raw[Hygiene]<=warning) problems.push_back({"grubby","a wash will fix it"});
        if(raw[Sanity]<=warning) problems.push_back({"bored","do something fun"});
        if(o.energy&&raw[Energy]<=warning) problems.push_back({"tired","get some sleep"});
        if(problems.empty())
            effects=std::min({raw[Food],raw[Drink],raw[Hygiene],raw[Sanity]})>=85?"Feeling great":"Feeling fine";
        else
        {
            effects="Feeling ";
            for(size_t i=0;i<problems.size();++i)
            {
                if(i) effects+=i+1==problems.size()?" and ":", ";
                effects+=problems[i].first;
            }
            if(problems.size()==1){effects+=" · ";effects+=problems[0].second;}
        }
    }
    box(14,25,size.width-28,20,radius*.6f,bed,base);
    label(effects,22,31,ink,size.width-44);
    if(!o.interaction.empty())
    {
        const auto tint=mix(p.accent,ink,.36f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4fv((bed%alpha).mV);
        gl_circle_2d(22*o.scale,14*o.scale,7*o.scale,24,false);
        const F32 progress=F32(std::clamp(o.progress,0.,1.));
        const auto ring=tint%alpha;
        gGL.color4fv(ring.mV);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(int i=0;i<=28;++i)
        {
            const F32 angle=1.5707963f-F32(i)*progress*.2243995f;
            const F32 x=std::cos(angle),y=std::sin(angle);
            gGL.vertex2f((22+7*x)*o.scale,(14+7*y)*o.scale);
            gGL.vertex2f((22+5*x)*o.scale,(14+5*y)*o.scale);
        }
        gGL.end();
        label("Now: "+o.interaction+(o.next.empty()?std::string():"  ·  Next: "+o.next),35,9,muted,size.width-54);
    }
    else if(!o.next.empty()) label("Next: "+o.next+" · walk over to start",19,9,muted,size.width-38);
    else if (const auto& footwear = AurexaShoes::footwearSummary(); !footwear.empty())
        label(footwear, 19, 9, muted, size.width-38);
    else label(llformat("Food %.0f%%  ·  Drink %.0f%%",raw[Food],raw[Drink]),
               19,9,muted,size.width-38);
}
