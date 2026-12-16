// SPDX-License-Identifier: LGPL-2.1-only
// Window materials for the Signature HUDs. UI coordinates stay fixed.
namespace SignatureFinish
{
using Isoline::Paper;
using AeloAppearance::rgb;
using AurexaProfileDraw::mix;
inline bool riftMotion=true, cardMotion=true, worldMotion=true;
inline bool moves(const Paper& p)
{
    return p.world!=Paper::World::None?worldMotion:p.rift?riftMotion:cardMotion;
}

inline Paper paper(std::string_view id)
{
    const bool dark=AeloAppearance::wildCardDark;
    Paper p(isWorld(id)?id!="papercraft" && id!="drift":isRift(id) || dark);
    if(id=="drift")
    {
        p.world=Paper::World::Drift;
        p.face=rgb(0xF6F6F7);p.ink=rgb(0x101012);p.raised=rgb(0xFFFFFF);
        p.rule=rgb(0xD9DBE3);p.muted=rgb(0x62656F);
        return p;
    }
    if(id=="typeset")
    {
        const bool light=AeloAppearance::typesetPaper;
        p.world=Paper::World::Typeset;
        p.face=rgb(light?0xF2F0E7:0x151514);p.ink=rgb(light?0x191A18:0xF2F0E6);
        p.raised=rgb(light?0xFCFBF6:0x1E1E1D);p.rule=rgb(light?0xB8B7AE:0x50504C);
        p.muted=rgb(light?0x5C5B53:0xBDBCB1);
        return p;
    }
    if(id=="graffiti")
    {
        p.world=Paper::World::Graffiti;
        p.face=rgb(0x101D31);p.ink=rgb(0xFFF3D6);p.raised=rgb(0x203651);
        p.rule=rgb(0x8CE7FA);p.muted=rgb(0xCDDFEF);
        return p;
    }
    if(id=="switchboard")
    {
        p.world=Paper::World::Switchboard;
        p.face=rgb(0x0B2222);p.ink=rgb(0xFFE8B5);p.raised=rgb(0x1B3B38);
        p.rule=rgb(0xDBAA60);p.muted=rgb(0xCFC7AC);
        return p;
    }
    if(id=="papercraft")
    {
        p.world=Paper::World::Papercraft;
        p.face=rgb(0xFFF1D5);p.ink=rgb(0x172744);p.raised=rgb(0xFFFAE9);
        p.rule=rgb(0xA26534);p.muted=rgb(0x684C43);
        return p;
    }
    if(id=="ghostlight")
    {
        p.world=Paper::World::Ghostlight;
        p.face=rgb(0x081E2B);p.ink=rgb(0xF2FFFA);p.raised=rgb(0x12374B);
        p.rule=rgb(0xEBCA87);p.muted=rgb(0xB5D6DA);
        return p;
    }
    p.rift=isRift(id);
    p.wildCard=isWildCard(id);
    p.face=rgb(p.rift?0x17152B:dark?0x16191D:0xFFF6E3);
    p.ink=rgb(p.rift?0xF7F5FF:dark?0xFFF3D8:0x241A15);
    p.raised=rgb(p.rift?0x211D39:dark?0x22252B:0xFFFBEF);
    p.rule=rgb(p.rift?0x746998:dark?0x98733E:0xB99862);
    p.muted=rgb(p.rift?0xC1BBD9:dark?0xD5C7B0:0x665441);
    return p;
}
inline LLColor4 accent(const Paper& p)
{
    if(p.world==Paper::World::Drift)return rgb(0x235FF4);
    if(p.world==Paper::World::Graffiti)return rgb(0xFF9438);
    if(p.world==Paper::World::Switchboard)return rgb(0x77E2D3);
    if(p.world==Paper::World::Papercraft)return rgb(0xB33520);
    if(p.world==Paper::World::Ghostlight)return rgb(0x97F5E9);
    if(p.world==Paper::World::Typeset)return rgb(AeloAppearance::typesetPaper?0xB33310:0xFF7143);
    return rgb(p.rift?0xCEB9FF:AeloAppearance::wildCardDark?0xF0C478:0x932130);
}
// Opposite bevels remain the same size as the window is resized.
inline void bevel(const LLRect& r,F32 cut,const LLColor4& top,const LLColor4& bottom)
{
    const F32 l=F32(r.mLeft),t=F32(r.mTop),b=F32(r.mBottom),e=F32(r.mRight);
    cut=llmin(cut,.35f*llmin(r.getWidth(),r.getHeight()));
    const AurexaProfileDraw::EdgePoint corners[]={
        {l,b,-.71f,-.71f},{e-cut,b,.38f,-.92f},{e,b+cut,.92f,-.38f},
        {e,t,.71f,.71f},{l+cut,t,-.38f,.92f},{l,t-cut,-.92f,.38f}};
    AurexaProfileDraw::fillContour(r,top,bottom,6,[&](S32 i){return corners[i];});
}
inline void plate(const Paper& p,const LLRect& box,const LLColor4& line,const LLColor4& fill,
                  F32 alpha,F32 size=7.f)
{
    if(box.isEmpty())return;
    if(p.world==Paper::World::Drift)
        return Isoline::plate(box,size,line%alpha,fill%alpha);
    if(p.world==Paper::World::Typeset)
    {
        gl_rect_2d(box,line%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())gl_rect_2d(inner,fill%alpha);
        return;
    }
    if(p.world==Paper::World::Switchboard || p.world==Paper::World::Ghostlight)
    {
        const bool exchange=p.world==Paper::World::Switchboard;
        const F32 radius=exchange?llmin(size,5.f):size;
        const auto shadow=exchange?rgb(0x553420):rgb(0x18667B);
        AurexaProfileDraw::rounded(box,radius,mix(line,p.ink,.14f)%alpha,mix(line,shadow,.65f)%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())
            AurexaProfileDraw::rounded(inner,radius-1.f,mix(fill,accent(p),.035f)%alpha,fill%alpha);
        return;
    }
    if(p.world==Paper::World::Papercraft)size=llmin(size,2.f);
    if(p.rift || p.world==Paper::World::Graffiti)
    {
        bevel(box,size,mix(line,rgb(0xDDEAFF),.24f)%alpha,line%alpha);
        LLRect inner(box);inner.stretch(-1);
        if(!inner.isEmpty())bevel(inner,size-.5f,mix(fill,p.ink,.028f)%alpha,fill%alpha);
    }
    else Isoline::plate(box,size,line%alpha,fill%alpha);
}

inline void diamond(S32 x,S32 y,S32 size,const LLColor4& color)
{
    const LLRect box(x-size,y+size,x+size,y-size);
    const AurexaProfileDraw::EdgePoint tips[]={{F32(x),F32(y-size),0,-1},{F32(x+size),F32(y),1,0},
        {F32(x),F32(y+size),0,1},{F32(x-size),F32(y),-1,0}};
    AurexaProfileDraw::fillContour(box,color,color,4,[&](S32 i){return tips[i];});
}
// Small title ornaments use the clear span between the title and controls.
// Each facet is drawn at UI resolution, including on high-DPI displays.
inline void ornament(const Paper& p,F32 cx,F32 cy,S32 header,F32 time,F32 alpha)
{
    const F32 unit=llmin(1.f,(header-5.f)/18.f);
    const auto point=[&](F32 x,F32 y){gGL.vertex2f(cx+unit*x,cy+unit*y);};
    const auto tint=[&](const LLColor4& color){gGL.color4fv((color%alpha).mV);};
    const auto oval=[&](F32 x,F32 y,F32 rx,F32 ry)
    {
        const auto& ring=AurexaProfileDraw::unitCircle();
        constexpr S32 stride=AurexaProfileDraw::circleSegments/16;
        for(S32 i=0;i<AurexaProfileDraw::circleSegments;i+=stride)
        {
            point(x,y);
            point(x+rx*ring[i].mV[VX],y+ry*ring[i].mV[VY]);
            point(x+rx*ring[i+stride].mV[VX],y+ry*ring[i+stride].mV[VY]);
        }
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    if(p.world==Paper::World::Drift)
    {
        // The same scalloped studio stamp as the launcher. The light turns
        // under a stationary mark so the title and controls stay still.
        const F32 u=std::cos(time),v=std::sin(time);
        const auto blue=accent(p),sky=rgb(0xADC6FF);
        const auto rim=[&](S32 i)
        {
            const F32 a=F_TWO_PI*i/48.f;
            const F32 x=std::cos(a),y=std::sin(a),radius=8.1f+.55f*std::cos(8.f*a);
            tint(mix(blue,sky,.44f+.43f*(u*y-v*x)));
            point(radius*x,radius*y);
        };
        for(S32 i=0;i<48;++i)
        {
            tint(blue);point(0,0);rim(i);rim(i+1);
        }
        tint(p.raised);
        for(F32 sign:{-1.f,1.f})
        {
            point(-4,sign*2.2f);point(-2.8f,sign*3.5f);point(.8f,0);
            point(-4,sign*2.2f);point(.8f,0);point(-1.7f,0);
        }
        point(.7f,-3.f);point(4.7f,-3.f);point(4.7f,-1.3f);
        point(.7f,-3.f);point(4.7f,-1.3f);point(.7f,-1.3f);
    }
    else if(p.world==Paper::World::Typeset)
    {
        // Eighteen strokes of a printer's rosette. Advance by a single tooth
        // between idle beats, so the proof mark rests perfectly registered.
        const F32 beat=F32(std::fmod(time/F_TWO_PI*2.f,1.f));
        const F32 k=llclamp((beat-.68f)/.32f,0.f,1.f);
        const F32 turn=k*k*(3.f-2.f*k);
        tint(rgb(0xFC5528));
        for(S32 i=0;i<18;++i)
        {
            const F32 a=(i+turn)*(F_TWO_PI/18.f);
            const F32 c=std::cos(a),s=std::sin(a);
            const auto dot=[&](F32 u,F32 v){point(u*c-v*s,u*s+v*c);};
            dot(0,-.66f);dot(8.4f,-.66f);dot(8.4f,.66f);
            dot(0,-.66f);dot(8.4f,.66f);dot(0,.66f);
        }
    }
    else if(p.world==Paper::World::Graffiti)
    {
        // A tilted aerosol can. Each fleck leaves the nozzle on its own arc.
        tint(p.ink);point(-10,-6);point(-3,-8);point(0,3);
        point(-10,-6);point(0,3);point(-7,5);
        tint(accent(p));point(-9,-5);point(-4,-6);point(-1,2);
        point(-9,-5);point(-1,2);point(-6,3);
        tint(p.face);point(-8,-3);point(-3,1);point(-4,-3);
        tint(p.rule);point(-7,5);point(0,3);point(-2,7);
        tint(p.ink);oval(-2,7,1.9f,1.2f);
        for(S32 i=0;i<7;++i)
        {
            const F32 progress=time*1.35f+.38f*F32(i);
            const F32 u=progress-std::floor(progress);
            const F32 drift=.95f*F32(i)-3.4f;
            tint((i%2?p.rule:rgb(0xD9FF1B))%(1.f-u*u));
            oval(1.f+13.f*u,6.5f+drift*u-9.f*u*u,1.2f-u*.7f,1.f-u*.4f);
        }
    }
    else if(p.world==Paper::World::Switchboard)
    {
        // Two brass jacks joined by a slack patch cord. The lamps pass the call along.
        const auto cord=accent(p);
        const F32 sag=5.f+.6f*std::sin(2.f*time);
        for(S32 i=0;i<3;++i)
        {
            const F32 x=6.f*F32(i-1);
            const F32 bulb=llmax(0.f,std::cos(2.f*time-F32(i)*F_TWO_PI/3.f));
            tint(rgb(0xFFAB36)%(.35f*bulb));oval(x,5.5f,3.4f,3.4f);
            tint(mix(rgb(0x80522D),rgb(0xFFDB77),bulb));oval(x,5.5f,1.8f,1.8f);
            tint(p.ink);oval(x-.45f,6.f,.55f,.55f);
        }
        for(F32 side:{-1.f,1.f})
        {
            const F32 x=side*9.f;
            tint(p.rule);oval(x,-1.f,3.8f,3.8f);
            tint(p.face);oval(x,-1.f,2.7f,2.7f);
            tint(cord);oval(x,-1.f,1.5f,1.5f);
            for(S32 i=0;i<6;++i)
            {
                const F32 u=F32(i)/6.f,v=F32(i+1)/6.f;
                const F32 a=sag*(u*u-1.f),b=sag*(v*v-1.f);
                point(x*u,a);point(x*u,a-2.f);point(x*v,b);
                point(x*v,b);point(x*u,a-2.f);point(x*v,b-2.f);
            }
        }
    }
    else if(p.world==Paper::World::Papercraft)
    {
        // The two wings hinge at the same crease as the crane on the fan.
        const F32 flap=std::cos(time*3.2f);
        tint(p.rule);point(-4,-1);point(4,0);point(6,4.f+4.f*flap);
        tint(p.ink);point(-5,-3);point(-10,6);point(-1,0);
        point(-10,6);point(-8,4);point(-14,2);
        tint(accent(p));point(-5,-3);point(14,4);point(4,-4);
        tint(rgb(0xE66E42));point(-5,-3);point(4,-4);point(-1,2);
        tint(p.ink);point(-2,1);point(5,-1);point(9,-5.f-4.f*flap);
        tint(accent(p));point(-2,1);point(1,-5);point(9,-5.f-4.f*flap);
    }
    else if(p.world==Paper::World::Ghostlight)
    {
        // A tiny Wisp floats under the lantern hood. At rest both eyes stay open.
        const F32 lift=std::sin(2.f*time)-.5f;
        const F32 eye=1.5f-1.2f*std::pow(llmax(0.f,-std::cos(1.5f*time)),48.f);
        const auto mist=accent(p);
        tint(mist%.14f);oval(0,lift,8.5f,7.f);
        tint(p.rule);point(-7,6);point(7,6);point(0,9);
        tint(mist);point(-3,lift-3);point(4,lift-3);point(5,lift-7);
        oval(0,lift,5.8f,5.2f);
        tint(mix(mist,p.ink,.73f));oval(0,lift+.5f,5.35f,4.5f);
        for(F32 s:{-1.f,1.f})
        {
            tint(p.face);oval(s*2.f,lift+.4f,.92f,eye);
            tint(rgb(0xFFAFBF));oval(s*3.5f,lift-1.f,1.f,.65f);
            const F32 x=10.5f*s,y=2.f*std::sin(2.f*time+s),shine=2.3f+.9f*std::cos(3.f*time+s);
            tint(mist);point(x-1.5f,y);point(x,y-shine);point(x+1.5f,y);
            point(x-1.5f,y);point(x+1.5f,y);point(x,y+shine);
        }
    }
    else if(p.rift)
    {
        // Rotating bipyramid. Faces turn around a fixed vertical spine.
        const F32 spin=.5f*time;
        const auto violet=rgb(0x9162F8),aqua=rgb(0x96F5FF);
        for(S32 i=0;i<6;++i)
        {
            const F32 a=spin+F_TWO_PI*i/6.f,b=a+F_TWO_PI/6.f;
            const F32 ax=7.f*std::cos(a),bx=7.f*std::cos(b);
            if(bx<=ax)continue;
            const F32 ay=2.4f*std::sin(a),by=2.4f*std::sin(b);
            const F32 light=.5f+.5f*std::cos((a+b)*.5f+1.4f);
            const auto face=mix(violet,aqua,light*light);
            tint(rgb(0xF3EEFF));point(0,9);
            tint(face);point(ax,ay);
            tint(mix(p.face,face,.68f));point(bx,by);
            tint(rgb(0x634BCB));point(0,-9);
            tint(mix(p.face,face,.54f));point(bx,by);
            tint(mix(face,p.ink,.36f));point(ax,ay);
        }
    }
    else
    {
        // Printed backs fan open in sequence beneath a garnet diamond.
        const bool dark=AeloAppearance::wildCardDark;
        const auto stock=dark?rgb(0x262328):rgb(0xFFF7E4);
        const auto gold=dark?rgb(0xF0C884):rgb(0x976D35);
        for(S32 side:{-1,1,0})
        {
            const F32 tilt=side*(.37f+.12f*std::sin(time*2.f+.42f*side));
            const F32 c=std::cos(tilt),s=std::sin(tilt);
            const auto card=[&](F32 x,F32 y)
            {
                point(x*c+(y+6.f)*s+side*3.f,y*c-x*s-(side?1.f:0.f));
            };
            const auto sheet=[&](F32 w,F32 h,const LLColor4& ink)
            {
                tint(ink);
                card(-w,-h);card(w,-h);card(w,h);
                card(-w,-h);card(w,h);card(-w,h);
            };
            sheet(5.5f,7.6f,gold);
            sheet(4.45f,6.55f,side?mix(stock,gold,.3f):stock);
            tint(side?gold:dark?rgb(0xFF7B76):rgb(0xAB2134));
            card(0,4);card(-2.6f,0);card(0,-4);
            card(0,4);card(0,-4);card(2.6f,0);
        }
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

inline void edge(const Paper& p,const LLRect& r,F32 time,F32 alpha)
{
    if(p.world==Paper::World::Drift)return;
    if(r.getWidth()<60 || r.getHeight()<9)return;
    const F32 t=moves(p)?time:0.f;
    if(p.world==Paper::World::Typeset)
    {
        // Print the lead rule in one flat spot colour. Keep this mark in the
        // first three rows even on the smallest draggable utility window.
        const S32 end=r.mLeft+llclamp(r.getWidth()/5,24,150);
        gl_rect_2d(r.mLeft,r.mTop,end,r.mTop-3,rgb(0xFC5528)%alpha);
        return;
    }
    const S32 y=r.mTop-1,from=r.mLeft+12,wide=r.getWidth()-24;
    const auto light=p.world!=Paper::World::None?accent(p):p.rift?rgb(0xD8F7FF):rgb(0xF8D684);
    // Each theme lights its top edge in its own way. One pixel, outside the
    // reading area, and the clock comes back to where it started.
    const F32 seconds=t*6.f/F_TWO_PI;
    const auto dash=[&](F32 a,F32 b,const LLColor4& c)
    {
        const S32 x0=llmax(from,from+ll_round(a)),x1=llmin(from+wide,from+ll_round(b));
        if(x1>x0)gl_rect_2d(x0,y+1,x1,y,c);
    };
    if(p.world==Paper::World::Graffiti)
    {
        // Track lights run ahead of the train.
        const S32 count=llclamp(wide/70,2,8);
        for(S32 i=0;i<count;++i)
        {
            F32 u=seconds/6.f+F32(i)/count;
            u-=std::floor(u);
            const F32 x=u*wide,fade=alpha*llmin(1.f,10.f*u*(1.f-u));
            dash(x-9.f,x,light%(.45f*fade));dash(x,x+4.f,rgb(0xD9FF1B)%fade);
        }
    }
    else if(p.world==Paper::World::Switchboard)
    {
        // Lamps along the board answer one after another.
        const S32 count=llclamp(wide/46,3,12);
        for(S32 i=0;i<count;++i)
        {
            const F32 x=wide*(i+.5f)/count,lit=std::pow(.5f+.5f*std::cos(2.f*t-i*F_TWO_PI/count),6.f);
            dash(x-3.f,x+4.f,p.rule%(.35f*alpha));
            dash(x-3.f,x+4.f,rgb(0xFFD684)%(lit*alpha));
        }
    }
    else if(p.world==Paper::World::Papercraft)
    {
        // A cutting line. The blade goes along it, dash by dash.
        const F32 blade=.5f-.5f*std::cos(.5f*t);
        for(S32 x=0;x+5<wide;x+=10)
        {
            const F32 near_=llmax(0.f,1.f-std::abs(F32(x)/wide-blade)*wide/44.f);
            dash(F32(x),F32(x+5),mix(p.rule,light,near_)%(alpha*(.22f+.78f*near_)));
        }
    }
    else if(p.world==Paper::World::Ghostlight)
    {
        // Two lights leave the middle, reach the corners and come home.
        const F32 away=.5f-.5f*std::cos(t);
        for(F32 side:{-1.f,1.f})for(S32 i=0;i<7;++i)
        {
            const F32 x=.5f*wide+side*(away*(.5f*wide-6.f)-5.f*i*std::sin(t));
            dash(x-2.f,x+3.f,light%(alpha*(1.f-i/7.f)*.8f));
        }
    }
    else if(p.rift)
    {
        // A comet, always the same way round.
        F32 u=seconds/4.f;
        u-=std::floor(u);
        const F32 x=u*(wide+90.f);
        for(S32 i=0;i<15;++i)dash(x-6.f*(i+1),x-6.f*i,mix(light,rgb(0x9162F8),i/15.f)%(alpha*(1.f-i/15.f)));
    }
    else
    {
        // Foil catches the light once as you pass.
        F32 u=seconds/4.f;
        u-=std::floor(u);
        const F32 x=u*u*(3.f-2.f*u)*(wide+120.f)-60.f;
        for(S32 i=-10;i<=10;++i)dash(x+i*5.f-2.5f,x+i*5.f+2.5f,light%(alpha*(1.f-std::abs(i)/11.f)));
    }
}
inline void window(const Paper& p,const LLRect& r,F32 alpha,bool animate=true)
{
    if(r.isEmpty() || alpha<=0.f)return;
    if(p.world==Paper::World::Drift)
    {
        // Keep the reading surface matte. Let the light move at the foot
        // of the sheet without changing the contrast of text and controls.
        const F32 t=Isoline::phase(animate && moves(p));
        const F32 radius=llmin(16.f,.5f*llmin(r.getWidth(),r.getHeight()));
        AurexaProfileDraw::rounded(r,radius,p.raised%alpha,p.rule%alpha);
        LLRect inner(r);inner.stretch(-1);
        const auto wash=mix(rgb(0xE6E3FF),rgb(0xDBEDFF),.5f+.5f*std::sin(t));
        if(!inner.isEmpty())AurexaProfileDraw::rounded(inner,llmax(0.f,radius-1.f),p.face%alpha,mix(p.face,wash,.56f)%alpha);
        return;
    }
    plate(p,r,p.rule,p.face,alpha,p.rift?12.f:10.f);
    if(p.world==Paper::World::Typeset)
    {
        edge(p,r,0.f,alpha);
        return;
    }
    const F32 t=Isoline::phase(animate && moves(p));
    if(r.getWidth()>=112 && r.getHeight()>=64)
    {
        const auto metal=p.rift?rgb(0xA596FF):p.rule;
        const S32 y=r.mBottom+4,cx=r.getCenterX();
        // Hairline rails sit inside the bottom margin, clear of resize handles.
        gl_rect_2d(r.mLeft+15,y+1,cx-10,y,metal%(.45f*alpha));
        gl_rect_2d(cx+10,y+1,r.mRight-15,y,metal%(.45f*alpha));
        diamond(cx,y,3,accent(p)%alpha);
        for(S32 sign:{-1,1})
        {
            const S32 side=sign<0?r.mLeft+2:r.mRight-3;
            const S32 height=llmin(52,r.getHeight()/4);
            if(p.rift)
            {
                // A pair of light pulses travels up the crystal cuts.
                const S32 track=ll_round((.5f+.5f*std::sin(2.f*t+.7f*sign))*(height-6));
                const S32 at=sign<0?r.mBottom+12+track:r.mTop-12-track;
                gl_rect_2d(side,at+5,side+1,at-5,metal%(.55f*alpha));
                gl_rect_2d(side,at+2,side+1,at-2,rgb(0xCCF6FF)%alpha);
            }
            else
            {
                gl_rect_2d(side,r.mTop-10,side+1,r.mTop-10-height,metal%(.38f*alpha));
                gl_rect_2d(side,r.mBottom+10+height,side+1,r.mBottom+10,metal%(.38f*alpha));
            }
            diamond(cx+sign*7,y,1,metal%alpha);
        }
    }
    if(t!=0.f)edge(p,r,t,alpha);
}
// Drawn in llaelosignaturetitles.inc. open and rouse are the seconds since the
// window appeared and since it last came forward, shown how far it is in front.
inline void title(const Paper& p,const LLRect& r,S32 header,F32 wordsTo,F32 keys,bool front,F32 alpha,
                  F32 open,F32 rouse,F32 shown);
inline void source(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown);
inline void companion(const LLRect& r,S32 header,F32 wordsTo,F32 keys,F32 alpha,F32 open,F32 rouse,F32 shown);
inline void button(const Paper& p,const LLRect& r,bool solid,bool focus,F32 down,F32 heat,F32 alpha,bool rim)
{
    const F32 lit=llclamp(heat+.45f*down,0.f,1.f);
    const auto foil=accent(p);
    if(!rim && !solid && !focus && lit<.01f)return;
    if(p.world==Paper::World::Drift)
    {
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto fill=solid?mix(p.ink,foil,lit):mix(p.raised,rgb(0xE9EFFF),lit);
        const auto line=focus?(solid?p.ink:foil):solid?fill:mix(p.rule,rgb(0xADC6FF),lit);
        return plate(p,r,line,fill,opacity,r.getHeight()*.5f);
    }
    if(p.world==Paper::World::Typeset)
    {
        if(r.isEmpty())return;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto line=focus?foil:solid?p.ink:mix(p.rule,p.ink,lit);
        const auto fill=solid?mix(p.ink,p.face,.1f*down):mix(p.raised,p.ink,.08f*lit+.06f*down);
        plate(p,r,line,fill,opacity);
        if((focus || lit>.01f) && r.getWidth()>14 && r.getHeight()>=12)
        {
            const S32 end=r.mLeft+ll_round(r.getWidth()*(focus?1.f:lit));
            if(end>r.mLeft)gl_rect_2d(r.mLeft,r.mBottom+2,end,r.mBottom,rgb(0xFC5528)%opacity);
        }
        return;
    }
    if(p.world==Paper::World::Graffiti || p.world==Paper::World::Papercraft)
    {
        if(r.isEmpty())return;
        const bool train=p.world==Paper::World::Graffiti;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto edge=focus?p.ink:mix(p.rule,foil,lit);
        const auto lip=solid?mix(foil,train?p.ink:p.face,train?.18f:.025f):mix(p.raised,p.rule,.11f*lit);
        const auto foot=solid?foil:mix(p.raised,train?p.face:rgb(0xF2C484),.34f);
        const F32 corner=train?5.f:3.f+2.f*lit;
        bevel(r,corner,edge%opacity,mix(edge,p.face,focus?0.f:.38f)%opacity);
        LLRect inset(r);
        const S32 pad=focus && llmin(r.getWidth(),r.getHeight())>=16?2:1;
        inset.stretch(-pad);
        if(inset.isEmpty())return;
        bevel(inset,corner-1.f,mix(lip,foot,down)%opacity,mix(foot,lip,down)%opacity);
        if(inset.getWidth()<38 || inset.getHeight()<17)return;
        if(train)
        {
            // A station light runs along the enamel strip as the door arms.
            const S32 x=inset.mLeft+6,y=inset.mBottom+2;
            const S32 width=inset.getWidth()-12;
            const auto track=solid?p.face:p.rule;
            gl_rect_2d(x,y+1,x+width,y,track%(.27f*opacity));
            const S32 stop=x+ll_round(F32(width)*lit);
            gl_rect_2d(stop-1,y+2,stop+2,y-1,(solid?p.face:foil)%opacity);
        }
        else
        {
            // Turn back a corner, keeping the text, icon and hit box still.
            const F32 x=F32(inset.mRight),y=F32(inset.mBottom);
            const F32 fold=6.f+lit*2.f-down;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            gGL.color4fv(((solid?p.face:p.rule)%opacity).mV);
            gGL.vertex2f(x-fold,y);gGL.vertex2f(x,y+fold);gGL.vertex2f(x-fold,y+fold);
            gGL.color4fv((rgb(0xF8CB81)%opacity).mV);
            gGL.vertex2f(x-fold,y);gGL.vertex2f(x,y+fold);gGL.vertex2f(x-fold*.73f,y+fold*.72f);
            gGL.end();
        }
        return;
    }
    if(p.world==Paper::World::Switchboard || p.world==Paper::World::Ghostlight)
    {
        if(r.isEmpty())return;
        const bool exchange=p.world==Paper::World::Switchboard;
        const F32 radius=exchange?5.f:10.f;
        const F32 opacity=alpha*((rim||solid||focus)?1.f:lit);
        const auto bezel=exchange?mix(p.rule,foil,lit):mix(foil,p.rule,lit);
        const auto edgeColor=focus?(exchange?foil:p.rule):mix(p.face,bezel,.65f+.35f*lit);
        const auto low=exchange?rgb(0x603F25):rgb(0x1D687A);
        AurexaProfileDraw::rounded(r,radius,mix(edgeColor,p.ink,.19f)%opacity,
            (focus?edgeColor:mix(edgeColor,low,.52f))%opacity);
        LLRect inner(r);
        const S32 inset=focus && llmin(r.getWidth(),r.getHeight())>=16?2:1;
        inner.stretch(-inset);
        if(inner.isEmpty())return;

        // Ivory keys seated in walnut, or mint glass catching light from below.
        // The label uses the dark face ink on selected keys and stays anchored.
        const auto cap=exchange?p.ink:foil;
        const auto crown=solid?mix(cap,rgb(0xFFFFFF),.35f):mix(p.raised,foil,.04f+.09f*lit);
        const auto foot=solid?mix(cap,exchange?p.rule:rgb(0x43C3D0),.65f):mix(p.raised,p.face,.35f);
        const auto upper=exchange?crown:foot,lower=exchange?foot:crown;
        AurexaProfileDraw::rounded(inner,radius-F32(inset),mix(upper,lower,down)%opacity,
            mix(lower,upper,down)%opacity);
        if(r.getWidth()>36 && r.getHeight()>=20 && lit>.02f)
        {
            const S32 mid=r.getCenterX(),half=ll_round((F32(r.getWidth())*.5f-11.f)*lit);
            const S32 y=exchange?r.mTop-4:r.mBottom+3;
            const auto glow=solid?p.face:exchange?rgb(0xFFCE73):foil;
            gl_rect_2d(mid-half,y+1,mid+half+1,y,glow%(.52f*lit*opacity));
            if(exchange)
            {
                gl_rect_2d(mid-half-1,y+2,mid-half+2,y-1,glow%(.7f*lit*opacity));
                gl_rect_2d(mid+half-1,y+2,mid+half+2,y-1,glow%(.7f*lit*opacity));
            }
            else diamond(mid,y,2,glow%(.9f*lit*opacity));
        }
        return;
    }
    const auto fill=solid?mix(foil,p.ink,.16f*lit):mix(p.raised,foil,.13f*lit);
    plate(p,r,focus?foil:mix(p.rule,foil,lit),fill,alpha,p.rift?6.f:8.f);
    if(lit>.02f && r.getWidth()>36 && r.getHeight()>=20)
    {
        const S32 middle=r.getCenterX();
        const S32 half=ll_round((r.getWidth()*.5f-10.f)*lit);
        const auto edgeInk=solid?p.face:p.rift?rgb(0xCFF2FF):p.rule;
        const S32 y=down>.35f?r.mBottom+2:r.mTop-3;
        gl_rect_2d(middle-half,y+1,middle+half,y,edgeInk%(.72f*lit*alpha));
    }
}
inline void draw(const Paper& p,Surface role,const LLRect& r,F32 alpha,F32 hover,bool animate)
{
    switch(role)
    {
        case Surface::Window: case Surface::TopBar: case Surface::Compass:
        case Surface::Dock: case Surface::VerticalDock:return window(p,r,alpha,animate);
        case Surface::Panel: case Surface::Chat:return plate(p,r,p.rule,p.raised,alpha);
        case Surface::Field: case Surface::FieldFocused:
            if(p.world==Paper::World::Drift)
                return plate(p,r,role==Surface::FieldFocused?accent(p):p.rule,p.raised,alpha,llmin(16.f,r.getHeight()*.5f));
            return plate(p,r,role==Surface::FieldFocused?accent(p):p.rule,p.face,alpha);
        default:break;
    }
    button(p,r,false,role==Surface::Selected||role==Surface::UtilitySelected,
           role==Surface::Pressed||role==Surface::UtilityPressed?1.f:0.f,hover,alpha,true);
}
}
