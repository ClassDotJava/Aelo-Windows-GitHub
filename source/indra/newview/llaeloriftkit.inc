// SPDX-License-Identifier: LGPL-2.1-only
// RIFT's star atlas. A window is a sheet of the star chart, a button is a bar of light on it and a tool is
// a star. Everything is a hairline, soft light or the theme's own crystal, and nothing is a flat box.
// Included in namespace Rift after CrystalCut, haze and orbitLine.
namespace Chart
{
using AurexaProfileDraw::mix;
const auto abyss=rgb(0x070515),depth=rgb(0x120E2E),dusk=rgb(0x1E1848),plum=rgb(0x30256B),amethyst=rgb(0x5B43B8);
const auto iris=rgb(0xAA8DFF),lilac=rgb(0xCEB9FF),ice=rgb(0x94E9FF),frost=rgb(0xE6EEFF);
const auto dawn=rgb(0xFFBEA4),rose=rgb(0xF2A0D6),mint=rgb(0x9FF3DE);

inline LLRect inner(const LLRect& r,S32 by){LLRect in(r);in.stretch(-by);return in;}
// The same answer for the same speck every frame, so dust stays where it is.
inline F32 scatter(S32 i,F32 k)
{
    const F32 v=std::sin(F32(i)*12.9898f+k*78.233f)*43758.547f;
    return v-std::floor(v);
}

// Dust on the chart. It only twinkles, so nothing drifts across the words.
inline void dust(const LLRect& r,S32 count,F32 time,F32 alpha)
{
    if(r.getWidth()<12 || r.getHeight()<12)return;
    CrystalCut specks(time);
    for(S32 i=0;i<count;++i)
    {
        const F32 x=r.mLeft+3.f+scatter(i,1.f)*(r.getWidth()-6.f),y=r.mBottom+3.f+scatter(i,2.f)*(r.getHeight()-6.f);
        const F32 light=alpha*(.25f+.75f*(.5f+.5f*std::sin(time*(.7f+scatter(i,3.f))+F_TWO_PI*scatter(i,4.f))));
        if(i%9==4)specks.flare(x,y,1.2f+2.6f*light);
        else specks.face(x-.9f,y-.6f,x+.9f,y-.6f,x,y+1.2f,lilac%(.5f*light),frost%light,ice%(.6f*light));
    }
}

// A hairline round a box.
inline void frame(const LLRect& r,const LLColor4& color)
{
    if(r.getWidth()<3 || r.getHeight()<3)return;
    gl_rect_2d(r.mLeft,r.mTop,r.mRight,r.mTop-1,color);
    gl_rect_2d(r.mLeft,r.mBottom+1,r.mRight,r.mBottom,color);
    gl_rect_2d(r.mLeft,r.mTop-1,r.mLeft+1,r.mBottom+1,color);
    gl_rect_2d(r.mRight-1,r.mTop-1,r.mRight,r.mBottom+1,color);
}

// A line of light that thins away at both ends.
inline void ray(F32 x,F32 y,F32 reach,const LLColor4& color,F32 time)
{
    CrystalCut line(time);
    line.face(x-reach,y,x,y+1.f,x,y-.6f,color%0.f,color,color);
    line.face(x+reach,y,x,y+1.f,x,y-.6f,color%0.f,color,color);
}

// A rule that starts bright at the left and fades as it runs right.
inline void rule(F32 x,F32 y,F32 length,const LLColor4& color,F32 time)
{
    CrystalCut line(time);
    line.face(x,y+.8f,x,y-.8f,x+length,y,color,color,color%0.f);
}

// A star on the chart: four long blades and four short ones. Each blade has a lit side and a shaded side,
// so it is cut like the theme's crystal and not printed.
inline void starCut(F32 x,F32 y,F32 size,F32 heat,F32 time,const LLColor4& tone=lilac)
{
    CrystalCut cut(time);
    const auto peak=mix(tone,frost,.55f+.4f*heat),shade=mix(tone,abyss,.5f);
    for(S32 i=0;i<8;++i)
    {
        const F32 a=i*F_PI*.25f+F_PI*.5f,reach=size*(i%2?.44f:1.f),half=size*(i%2?.11f:.15f);
        const F32 u=std::cos(a),v=std::sin(a);
        const F32 tx=x+u*reach,ty=y+v*reach,kx=x+u*half,ky=y+v*half;
        cut.face(x,y,kx-v*half,ky+u*half,tx,ty,peak,mix(tone,frost,.35f),frost);
        cut.face(x,y,kx+v*half,ky-u*half,tx,ty,shade,mix(tone,plum,.4f),tone);
    }
    cut.flare(x,y,size*(.42f+.5f*heat));
}

// The star at the head of a row.
inline void star(S32 x,S32 y,F32 heat,F32 time,const LLColor4& tone=lilac)
{
    const F32 size=7.f+2.5f*heat;
    Finish::diamond(x,y,ll_round(size)+5,tone%(.1f+.2f*heat));
    starCut(F32(x),F32(y),size,heat,time,tone);
}

// A window is a sheet of the star chart: night paper, a fine double frame, a star pinned at each corner
// and one glint that walks round the frame.
inline void paper(Sheet& art,const LLRect& r,F32 time,const LLColor4& tone=lilac,F32 lit=0.f)
{
    if(r.getWidth()<12 || r.getHeight()<12)return;
    const F32 cx=F32(r.getCenterX()),cy=F32(r.getCenterY()),w=F32(r.getWidth()),h=F32(r.getHeight());
    // Night gathers behind the sheet, so it reads on snow as well as on a dark street.
    haze(cx,cy-4.f,w*.66f,h*.68f,abyss%.6f);
    haze(cx,cy,w*.6f,h*.62f,mix(amethyst,tone,.3f)%(.18f+.2f*lit));
    LLRect edge(r);edge.stretch(1);
    gl_rect_2d(edge,mix(tone,abyss,.42f)%.95f);
    gl_rect_2d(r,depth);
    art.batch([&](auto quad){quad(0,cx,cy,w,h,LLColor4::white);});
    // Light falls from above: the top edge of the paper catches it.
    gl_rect_2d(r.mLeft,r.mTop+1,r.mRight,r.mTop,mix(tone,frost,.5f)%(.75f+.25f*lit));
    const LLRect line=inner(r,6);
    frame(line,tone%(.36f+.24f*lit));
    frame(inner(r,9),tone%.13f);
    dust(inner(r,14),llclamp(ll_round(w*h/5200.f),6,26),time,.55f);
    for(S32 i=0;i<4;++i)
        starCut(F32(i%2?line.mRight:line.mLeft),F32(i/2?line.mBottom:line.mTop),5.5f,i==1?.6f:.15f,time,i%3?tone:ice);
    // The glint keeps to the frame.
    const F32 lap=2.f*(line.getWidth()+line.getHeight()),at=std::fmod(time*46.f,lap);
    const F32 across=F32(line.getWidth()),down=F32(line.getHeight());
    const F32 gx=at<across?line.mLeft+at:at<across+down?F32(line.mRight):at<2.f*across+down?line.mRight-(at-across-down):F32(line.mLeft);
    const F32 gy=at<across?F32(line.mTop):at<across+down?line.mTop-(at-across):at<2.f*across+down?F32(line.mBottom):line.mBottom+(at-2.f*across-down);
    CrystalCut glint(time);
    glint.flare(gx,gy,4.5f);
}

// A button is a bar of light on the chart: filled when it is the thing to do, an outline otherwise.
inline void pill(const LLRect& r,bool primary,F32 heat,bool down,F32 time,bool focus=false)
{
    if(r.getWidth()<6 || r.getHeight()<6)return;
    const LLRect box=down?inner(r,1):r;
    const F32 radius=llmin(box.getHeight()*.5f,17.f);
    const F32 cx=F32(r.getCenterX()),cy=F32(r.getCenterY());
    if(primary || heat>.03f)
        haze(cx,cy,r.getWidth()*.62f,r.getHeight()*1.1f,(primary?iris:lilac)%(primary?.2f+.25f*heat:.22f*heat));
    if(focus)
    {
        LLRect ring(box);ring.stretch(3);
        AurexaProfileDraw::rounded(ring,radius+3.f,ice%.9f,ice%.6f);
    }
    if(primary)
    {
        AurexaProfileDraw::rounded(box,radius,frost,mix(lilac,ice,.35f));
        AurexaProfileDraw::rounded(inner(box,1),radius-1.f,mix(frost,lilac,.55f-.3f*heat),mix(iris,lilac,.3f+.35f*heat));
    }
    else
    {
        AurexaProfileDraw::rounded(box,radius,mix(lilac,frost,heat)%(.6f+.4f*heat),iris%(.38f+.4f*heat));
        AurexaProfileDraw::rounded(inner(box,1),radius-1.f,mix(dusk,plum,.3f+.55f*heat)%.95f,mix(abyss,dusk,.35f+.45f*heat)%.95f);
    }
    // A glint rests on the upper edge and grows when you point at it.
    CrystalCut glint(time);
    glint.flare(box.mRight-radius-2.f,F32(box.mTop)-1.5f,3.f+3.5f*heat+(primary?1.f:0.f));
}

// A small label that can be pressed: a hairline capsule on dark glass.
inline void chip(const LLRect& r,F32 heat,const LLColor4& tone=lilac)
{
    if(r.getWidth()<6 || r.getHeight()<6)return;
    const F32 radius=r.getHeight()*.5f;
    AurexaProfileDraw::rounded(r,radius,mix(tone,frost,.5f*heat)%(.5f+.45f*heat),tone%(.26f+.4f*heat));
    AurexaProfileDraw::rounded(inner(r,1),radius-1.f,mix(depth,plum,.6f*heat)%.9f,abyss%.9f);
}

// A row lights as a band that fades along its length, over a hairline.
inline void row(const LLRect& r,F32 heat,bool chosen,F32 time)
{
    if(r.isEmpty())return;
    const F32 l=F32(r.mLeft),t=F32(r.mTop),b=F32(r.mBottom),e=F32(r.mRight);
    const F32 on=llmax(heat,chosen?.85f:0.f);
    CrystalCut band(time);
    const auto head=mix(iris,ice,on)%(.05f+.27f*on),tail=iris%0.f;
    band.face(l,b,e,b,e,t,head,tail,tail);
    band.face(l,b,e,t,l,t,head,tail,head);
    const auto line=lilac%(.2f+.55f*on);
    band.face(l,b,l,b+1.f,l+(e-l)*(.45f+.55f*on),b,line,line,line%0.f);
    if(on>.02f)
    {
        const auto lead=ice%on;
        band.face(l,b,l+2.5f,b,l+2.5f,t,lead,lead,lead%.5f);
        band.face(l,b,l+2.5f,t,l,t,lead,lead%.5f,lead%.5f);
    }
}

// A window in the sheet onto deeper sky, for a picture.
inline void well(const LLRect& r,F32 time)
{
    if(r.getWidth()<8 || r.getHeight()<8)return;
    gl_rect_2d(r,abyss%.66f);
    frame(r,lilac%.3f);
    const F32 cx=F32(r.getCenterX()),cy=F32(r.getCenterY());
    haze(cx,cy,r.getWidth()*.5f,r.getHeight()*.5f,amethyst%.16f);
    dust(inner(r,4),llclamp(r.getWidth()*r.getHeight()/2600,4,22),time,.7f);
    // The corners are marked the way a chart marks a plate.
    for(S32 i=0;i<4;++i)
    {
        const S32 x=i%2?r.mRight:r.mLeft,y=i/2?r.mBottom:r.mTop,sx=i%2?-1:1,sy=i/2?1:-1;
        gl_rect_2d(llmin(x,x+9*sx),y+(sy>0?2:0),llmax(x,x+9*sx),y-(sy>0?0:2),ice%.75f);
        gl_rect_2d(x-(sx>0?0:2),llmax(y,y+9*sy),x+(sx>0?2:0),llmin(y,y+9*sy),ice%.75f);
    }
}

// A round lens: dark glass, a rim that is bright on its lit side and one arc of light that travels round it.
inline void lens(F32 x,F32 y,F32 r,F32 heat,const LLColor4& tone,F32 time)
{
    const S32 cx=ll_round(x),cy=ll_round(y),d=ll_round(2.f*r);
    if(d<6)return;
    AurexaProfileDraw::ellipse(centered(cx,cy,d+3,d+3),mix(tone,frost,.35f+.5f*heat)%(.7f+.3f*heat),mix(tone,abyss,.55f)%.7f);
    AurexaProfileDraw::ellipse(centered(cx,cy,d,d),mix(dusk,plum,.35f+.5f*heat)%.94f,abyss%.94f);
    const F32 start=time*.8f,orbit=r+3.5f;
    orbitLine(x,y,orbit,orbit,0,start,1.2f+1.9f*heat,tone%(.55f+.45f*heat));
    CrystalCut spark(time);
    spark.flare(x+orbit*std::cos(start),y+orbit*std::sin(start),2.6f+3.4f*heat);
}

// A switch: the star slides to the lit end.
inline void toggle(S32 cx,S32 cy,bool on,F32 heat,F32 time)
{
    const LLRect track=centered(cx,cy,44,20);
    AurexaProfileDraw::rounded(track,10.f,(on?ice:mix(iris,lilac,heat))%(.7f+.3f*heat),(on?iris:plum)%.8f);
    AurexaProfileDraw::rounded(inner(track,1),9.f,on?mix(plum,ice,.45f):mix(abyss,dusk,.6f),on?mix(dusk,iris,.4f):abyss);
    const S32 x=cx+(on?12:-12);
    if(on)haze(F32(x),F32(cy),16.f,16.f,ice%.45f);
    AurexaProfileDraw::ellipse(centered(x,cy,14,14),on?frost:rgb(0x9A92C4),on?ice:rgb(0x5A5388));
    if(on)
    {
        CrystalCut spark(time);
        spark.flare(x+3.f,cy+3.f,3.5f+1.4f*std::sin(time*2.1f));
    }
}

// How far through a list you are: one small star a page, ending at `right`. The lit one is yours.
inline void pages(S32 right,S32 y,S32 count,S32 at,F32 time)
{
    if(count<2)return;
    const S32 gap=count>7?9:13,left=right-gap*(count-1);
    for(S32 i=0;i<count;++i)
    {
        const bool here=i==at;
        Finish::diamond(left+gap*i,y,here?5:3,here?ice:lilac%.45f);
    }
    CrystalCut spark(time);
    spark.flare(F32(left+gap*at),F32(y),5.f);
}
} // namespace Chart
