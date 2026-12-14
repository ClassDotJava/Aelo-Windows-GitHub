// SPDX-License-Identifier: LGPL-2.1-only
// TRACE window hardware. Keep the type and hit boxes on a stationary layer.
namespace TraceStyle
{
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
inline S32& signalIndex = AeloAppearance::traceSignalIndex;
inline bool moving = true;
inline LLColor4 signal(S32 i)
{
    return AeloAppearance::traceSignal(i);
}
inline LLColor4 accent() { return signal(signalIndex); }

// The live header appears first. Each completed line stays still while the
// scan head trades the remaining syntax for real controls.
inline S32 scanY(const LLRect& r,F32 progress)
{
    const S32 body=llmax(0,r.getHeight()-64);
    return r.mBottom+ll_round(body*(1.f-progress)*(1.f-.6f*progress));
}
inline void assembly(const LLRect& r,F32 progress,F32 alpha)
{
    if(progress>=1.f || r.getWidth()<106 || r.getHeight()<86)return;
    const S32 y=scanY(r,progress),l=r.mLeft,b=r.mBottom,w=r.getWidth();
    const S32 frame=S32(progress*12.f);
    const F32 strength=alpha*llclamp((1.f-progress)*6.f,0.f,1.f);
    const auto mint=accent();
    const auto blue=rgb(0x83ccff),violet=rgb(0xc5a4ff),orange=rgb(0xffb889);
    if(y>b+2)
    {
        gl_rect_2d(l+2,y,l+w-2,b+2,AeloAppearance::traceSurface(false)%strength);
        const S32 rows=llmin(26,(r.getHeight()-72)/16);
        for(S32 i=0;i<rows;++i)
        {
            const S32 baseline=r.mTop-80-16*i;
            if(baseline>y-5 || baseline<b+10)continue;
            const S32 indent=(i%5==0?0:i%5==3?2:1)*12;
            const S32 x=l+34+indent;
            const F32 density=strength*(.23f+.57f*llclamp(1.f-(y-baseline)/70.f,0.f,1.f));
            gl_rect_2d(l+14,baseline+1,l+20,baseline-1,blue%(density*.6f));
            gl_rect_2d(x,baseline+2,x+17,baseline-2,(i%3?violet:orange)%density);
            const S32 end=llmin(l+w-12,x+56+(i*43)%90);
            gl_rect_2d(x+23,baseline+2,end,baseline-2,(i%2?blue:mint)%density);
            if(end+56<l+w)gl_rect_2d(end+6,baseline+2,end+44,baseline-2,orange%density);
        }
    }
    // Short colour splits spill just over the edge, never across the scene.
    gl_rect_2d(l+4,y+4,l+w-4,y-5,mint%(.16f*strength));
    gl_rect_2d(l-3,y+1,l+w+3,y-1,mint%(.92f*strength));
    for(S32 i=0;i<9;++i)
    {
        const S32 key=i*47+frame*23;
        const S32 x=l+(i==0?-10:i==1?w-24:(key*37)%(w-70));
        const S32 v=y+(key%19)-9,span=i<2?34:12+key%55;
        gl_rect_2d(x,v+2,x+span,v,(i%2?blue:violet)%(.87f*strength));
        gl_rect_2d(x+4,v,x+span+4,v-1,mint%strength);
    }
}
inline Isoline::Paper paper()
{
    Isoline::Paper p(true);
    p.trace = true;
    p.face = AeloAppearance::traceSurface(false);
    p.raised = AeloAppearance::traceSurface(true);
    p.ink = rgb(0xeafff5);
    p.rule = rgb(0x30363e);
    p.muted = rgb(0xaab6c6);
    return p;
}
inline void pulse(const LLRect& r,F32 time,F32 alpha)
{
    if (r.getWidth()<52 || r.getHeight()<7) return;
    const S32 x=r.mLeft+8+ll_round((r.getWidth()-40)*(.5f+.5f*std::sin(time*1.42f)));
    const S32 y=r.mTop-2;
    for(S32 i=0;i<4;++i)
        gl_rect_2d(x+6*i,y,x+6*i+4,y-2,accent()%(alpha*(.35f+.2f*i)));
}
inline void plate(const LLRect& r,const LLColor4& edge,const LLColor4& fill,F32 alpha)
{
    if(r.getWidth()<3||r.getHeight()<3)return;
    Isoline::plate(r,llmin(7.f,.22f*r.getHeight()),edge%alpha,fill%alpha);
}
inline void window(const LLRect& r,F32 alpha,bool animate=true)
{
    const auto p=paper();
    plate(r,p.rule,p.face,alpha);
    if(r.getWidth()<40||r.getHeight()<18)return;
    if(animate && moving)pulse(r,Isoline::phase(true),alpha*.42f);
}
inline void title(const LLRect& r,S32 header,F32 wordsTo,F32 keys,bool front,F32 alpha)
{
    const auto p=paper();
    const LLRect band(r.mLeft+1,r.mTop-1,r.mRight-1,r.mTop-header);
    const S32 left=band.mLeft;
    const S32 limit=llclamp(ll_round(keys)-5,left+22,band.mRight-2);
    const S32 end=llclamp(ll_round(wordsTo)+20,llmin(left+116,limit),limit);
    plate(band,p.rule,p.face,alpha);
    // Treat the actual window title as the active editor tab. The two free
    // edges are measured by the floater, including reversed window controls.
    gl_rect_2d(left+2,band.mTop-2,end,band.mBottom+1,(front?p.raised:p.face)%alpha);
    gl_rect_2d(end,band.mTop-2,end+1,band.mBottom+1,p.rule%alpha);
    if(front)gl_rect_2d(left+5,band.mTop,end,band.mTop-2,accent()%alpha);
    if(!front || header<19 || limit-end<94 || ll_round(wordsTo)>end)return;
    // Three short lines of syntax highlighting in the unused title space.
    // Only the caret moves, keeping text and window controls stationary.
    const S32 x=limit-79,y=band.getCenterY();
    const auto mark=[&](S32 offset,S32 row,S32 width,const LLColor4& color)
    {
        gl_rect_2d(x+offset,y+row+1,x+offset+width,y+row-1,color%(alpha*.76f));
    };
    mark(0,4,13,rgb(0xc5a4ff));mark(16,4,22,rgb(0x83ccff));
    mark(8,0,17,accent());mark(28,0,12,rgb(0xffb889));mark(43,0,20,p.muted);
    mark(0,-4,8,rgb(0xc5a4ff));
    const F32 phase=moving?Isoline::phase(true):0.f;
    const S32 caret=moving?ll_round(9.f+7.f*std::sin(phase*2.f)):11;
    mark(11,-4,caret,accent());
}
inline void button(const LLRect& r,bool solid,bool focus,F32 down,F32 heat,F32 alpha,bool rim)
{
    const auto p=paper();
    const F32 lit=llclamp(heat+.38f*down,0.f,1.f);
    const auto edge=focus?accent():mix(p.rule,accent(),lit);
    const auto fill=solid?mix(accent(),p.ink,.18f*lit):mix(p.raised,accent(),.13f*lit);
    plate(r,rim||focus?edge:fill,fill,alpha);
    if (!solid && r.getHeight()>14 && lit>.05f)
        gl_rect_2d(r.mLeft+2,r.mTop-4,r.mLeft+4,r.mBottom+4,accent()%(lit*alpha));
}
inline void draw(Surface role,const LLRect& r,F32 alpha,F32 hover,bool animate)
{
    const auto p=paper();
    switch(role)
    {
        case Surface::Panel: case Surface::Chat: return plate(r,p.rule,p.raised,alpha);
        case Surface::TopBar: case Surface::Compass: case Surface::Dock: case Surface::VerticalDock:
        case Surface::Window: return window(r,alpha,animate);
        case Surface::Field: case Surface::FieldFocused:
            return plate(r,role==Surface::FieldFocused?accent():p.rule,p.face,alpha);
        default: break;
    }
    button(r,false,role==Surface::Selected||role==Surface::UtilitySelected,
           role==Surface::Pressed||role==Surface::UtilityPressed?1.f:0.f,hover,alpha,true);
}
}
