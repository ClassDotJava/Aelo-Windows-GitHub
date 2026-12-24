// SPDX-License-Identifier: LGPL-2.1-only
// Smoked glass and light. Panels, keys and the record are still pictures; the
// music, the needle and every colour move over them in layers of their own.
// The labels and their targets never move under the hand.
void Hud::text(const std::string& s,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,
               bool bold,LLFontGL::HAlign align) const
{
    if(width<2 || s.empty() || color.mV[3]<=.003f)return;
    const F32 size=px<=14.f?16.f:20.f;
    const LLFontDescriptor desc("SansSerif",size==16.f?"AeloDrift16":"AeloDrift20",
        U8(LLFontGL::FILTER_GLYPHS | (bold?LLFontGL::BOLD:LLFontGL::NORMAL)));
    const auto* font=LLFontGL::getFont(desc);
    if(!font){print(utf8str_to_wstring(s),x,y,color,width,1.f,align,LLFontGL::getFontSansSerif(),true);return;}
    const F32 scale=px/size;
    const AurexaProfileDraw::Placed transform(F32(x),F32(y),0.f,scale,scale);
    print(utf8str_to_wstring(s),0,0,color,llceil(width/scale),1.f,align,font,true);
}

void Hud::glow(S32 x,S32 y,S32 d,const LLColor4& color)
{
    if(color.mV[3]>.004f)mArt.pigment(centered(x,y,d,d),768,1344,320,320,color);
}

// The colours run around the wheel from cyan to violet and back to rose, so
// every tool keeps one hue and they all belong together.
LLColor4 Hud::hue(F32 k)
{
    k=std::fmod(k+8.f,8.f);
    const S32 i=S32(k);
    return mix(rgb(spectrum[i%8]),rgb(spectrum[(i+1)%8]),k-i);
}

// Smoked glass in any outline. at(u,v) lays a unit square over the shape; a
// loop joins its two ends, so only v=1 is an edge. Light falls from the upper
// left, and a slow reflection crosses every piece at the same time.
void Hud::sheet(S32 across,S32 down,bool loop,const std::function<LLVector2(F32,F32)>& at,const LLColor4& tint,F32 lit,F32 alpha)
{
    if(alpha<=.004f)return;
    mGrid.clear();mEdge.clear();
    F32 low=1e9f,high=-1e9f;
    for(S32 j=0;j<=down;++j)for(S32 i=0;i<=across;++i)
    {
        const LLVector2 p=at(F32(i)/across,F32(j)/down);
        mGrid.push_back(p);low=llmin(low,p.mV[VY]);high=llmax(high,p.mV[VY]);
    }
    const auto knot=[&](S32 i,S32 j)->const LLVector2&{return mGrid[j*(across+1)+i];};
    // Where a side closes to a point, the outline keeps that point once.
    const auto edge=[&](const LLVector2& p)
    {
        const auto apart=[&](const LLVector2& q){return std::abs(p.mV[VX]-q.mV[VX])+std::abs(p.mV[VY]-q.mV[VY])>.3f;};
        if(mEdge.empty() || (apart(mEdge.back()) && apart(mEdge.front())))mEdge.push_back(p);
    };
    if(loop)for(S32 i=0;i<across;++i)edge(knot(i,down));
    else
    {
        for(S32 i=0;i<across;++i)edge(knot(i,0));
        for(S32 j=0;j<down;++j)edge(knot(across,j));
        for(S32 i=across;i>0;--i)edge(knot(i,down));
        for(S32 j=down;j>0;--j)edge(knot(0,j));
    }
    const S32 n=S32(mEdge.size());
    if(n<3)return;
    F32 area=0.f;
    for(S32 i=0;i<n;++i)
    {
        const auto& p=mEdge[i];const auto& q=mEdge[(i+1)%n];
        area+=p.mV[VX]*q.mV[VY]-q.mV[VX]*p.mV[VY];
    }
    const F32 side=area>0.f?1.f:-1.f;
    mNormal.resize(n);
    for(S32 i=0;i<n;++i)
    {
        // Ends may meet in one point: look past it for the direction.
        LLVector2 d(0.f,0.f);
        for(S32 k=1;k<4 && d.mV[VX]*d.mV[VX]+d.mV[VY]*d.mV[VY]<.04f;++k)d=mEdge[(i+k)%n]-mEdge[(i+n-k)%n];
        const F32 size=llmax(.001f,std::sqrt(d.mV[VX]*d.mV[VX]+d.mV[VY]*d.mV[VY]));
        mNormal[i]=LLVector2(side*d.mV[VY]/size,-side*d.mV[VX]/size);
    }
    const auto vertex=[](const LLVector2& p,const LLColor4& color){gGL.color4fv(color.mV);gGL.vertex2f(p.mV[VX],p.mV[VY]);};
    const auto band=[&](F32 from,F32 to,F32 fall,const std::function<LLColor4(S32)>& a,const std::function<LLColor4(S32)>& b)
    {
        for(S32 i=0;i<n;++i)
        {
            const S32 k=(i+1)%n;
            const LLVector2 p=mEdge[i]+mNormal[i]*from,q=mEdge[k]+mNormal[k]*from;
            LLVector2 r=mEdge[i]+mNormal[i]*to,s=mEdge[k]+mNormal[k]*to;
            r.mV[VY]-=fall;s.mV[VY]-=fall;
            vertex(p,a(i));vertex(q,a(k));vertex(s,b(k));
            vertex(p,a(i));vertex(s,b(k));vertex(r,b(i));
        }
    };
    const LLColor4 clear=LLColor4::black%0.f;
    const F32 span=llmax(1.f,high-low),sweep=mMotion?mTime*.045f:.2f;
    const auto body=[&](const LLVector2& p)
    {
        const F32 v=(p.mV[VY]-low)/span;
        LLColor4 c=v>.55f?mix(rgb(0x141A30),rgb(0x2C3763),(v-.55f)/.45f):mix(rgb(0x110F26),rgb(0x141A30),v/.55f);
        c=mix(c,mix(mix(tint,rgb(0x2A1C6E),.50f),mix(tint,LLColor4::white,.22f),v),lit);
        const F32 x=(p.mV[VX]*.55f+p.mV[VY])/420.f+sweep,t=x-std::floor(x),d=llmax(0.f,1.f-std::abs(t-.5f)*9.f);
        return mix(c,LLColor4::white,.15f*d*d)%(alpha*(.90f+.08f*lit));
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    band(-1.f,9.f,5.f,[&](S32){return LLColor4::black%(.34f*alpha);},[&](S32){return clear;});
    if(lit>.02f)band(0.f,11.f,0.f,[&](S32){return tint%(.34f*lit*alpha);},[&](S32){return tint%0.f;});
    for(S32 j=0;j<down;++j)for(S32 i=0;i<across;++i)
    {
        const auto &a=knot(i,j),&b=knot(i+1,j),&c=knot(i+1,j+1),&d=knot(i,j+1);
        const auto ca=body(a),cb=body(b),cc=body(c),cd=body(d);
        vertex(a,ca);vertex(b,cb);vertex(c,cc);vertex(a,ca);vertex(c,cc);vertex(d,cd);
    }
    const auto shine=[&](S32 i)
    {
        const F32 l=-.50f*mNormal[i].mV[VX]+.87f*mNormal[i].mV[VY];
        const LLColor4 c=l>0.f?mix(mix(ice,rgb(0x6F95FF),.35f),LLColor4::white,.65f*l):mix(rgb(0x59659C),violet,-l);
        return mix(c,mix(tint,LLColor4::white,.5f),.75f*lit)%(alpha*(.20f+.72f*std::abs(l)));
    };
    const auto faint=[&](S32 i){return shine(i)%.0f;};
    band(0.f,1.f,0.f,shine,faint);
    band(-1.1f,0.f,0.f,shine,shine);
    band(-3.4f,-1.1f,0.f,faint,[&](S32 i){return shine(i)%.42f;});
    gGL.end();
}

// A plectrum: every small key is one. point turns its tip, in radians
// clockwise from the top.
void Hud::orb(S32 x,S32 y,S32 d,F32 lit,const LLColor4& tone,F32 point)
{
    const F32 r=.5f*d;
    sheet(30,3,true,[&](F32 u,F32 v)
    {
        const F32 a=u*F_TWO_PI,out=r*(.93f+.125f*std::cos(3.f*(a-point))+.02f*std::cos(6.f*(a-point)));
        return LLVector2(x+out*v*std::sin(a),y+out*v*std::cos(a));
    },tone,lit,1.f);
}

void Hud::icon(S32 id,Glyph symbol,S32 size,const LLColor4& color)
{
    const auto& r=mBox[id];
    orb(r.getCenterX(),r.getCenterY(),llmin(r.getWidth(),r.getHeight()),.75f*mHeat[id],ice);
    glyphAt(symbol,r.getCenterX(),r.getCenterY()+1,size+ll_round(mHeat[id]),mix(color,LLColor4::white,mHeat[id]));
}

// A leaning plate with swept ends, like the bars of the wordmark.
void Hud::plate(const LLRect& r,F32 lean,const LLColor4& tint,F32 lit)
{
    const F32 w=F32(r.getWidth()),h=F32(r.getHeight());
    sheet(26,4,false,[&](F32 u,F32 v)
    {
        const F32 t=.5f-.5f*std::cos(F_PI*u),k=2.f*t-1.f;
        const F32 half=.5f*h*std::pow(llmax(0.f,1.f-std::pow(std::abs(k),26.f)),.5f);
        const F32 y=(v*2.f-1.f)*half;
        return LLVector2(r.mLeft+.5f*w+.5f*(w-std::abs(lean)*h)*k+lean*y,r.mBottom+.5f*h+y);
    },tint,lit,1.f);
}

// The settings sheet: its upper edge is a slow wave.
void Hud::pane(const LLRect& r)
{
    const F32 w=F32(r.getWidth()),h=F32(r.getHeight());
    sheet(48,10,false,[&](F32 u,F32 v)
    {
        const F32 t=.5f-.5f*std::cos(F_PI*u),k=2.f*t-1.f;
        const F32 cap=std::pow(llmax(0.f,1.f-std::pow(std::abs(k),40.f)),.5f);
        const F32 crest=4.f*std::sin(t*9.f+mTime*.9f)+2.f*std::sin(t*17.f-mTime*.7f);
        const F32 top=.5f*h*cap+crest*cap,bottom=-.5f*h*cap;
        return LLVector2(r.mLeft+w*t,r.mBottom+.5f*h+bottom+(top-bottom)*v);
    },violet,0.f,1.f);
}

// A soft line of light around a circle. wave() pushes it outwards.
void Hud::ring(F32 cx,F32 cy,F32 radius,F32 wide,S32 steps,F32 from,F32 to,const std::function<F32(F32)>& wave,const std::function<LLColor4(F32)>& tone)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 pass=0;pass<2;++pass)
    {
        const F32 half=pass?.5f*wide:1.7f*wide,strength=pass?1.f:.20f;
        for(S32 i=0;i<steps;++i)
        {
            const F32 u=F32(i)/steps,v=F32(i+1)/steps,a=from+(to-from)*u,b=from+(to-from)*v;
            const F32 p=radius+wave(u),q=radius+wave(v),sa=std::sin(a),ca=std::cos(a),sb=std::sin(b),cb=std::cos(b);
            const LLColor4 c=tone(u)%strength,d=tone(v)%strength;
            const auto dot=[&](F32 s,F32 k,F32 rad,const LLColor4& color){gGL.color4fv(color.mV);gGL.vertex2f(cx+s*rad,cy+k*rad);};
            dot(sa,ca,p-half,c);dot(sa,ca,p+half,c);dot(sb,cb,q+half,d);
            dot(sa,ca,p-half,c);dot(sb,cb,q+half,d);dot(sb,cb,q-half,d);
        }
    }
    gGL.end();
}

// Eight blades, like the vanes of a lens. Each one stands out a little
// further while its part of the music sounds.
void Hud::drawBlades()
{
    const F32 d=F32(mWheel.getWidth()),cx=mWheel.mLeft+.5f*d,cy=mWheel.mBottom+.5f*d;
    for(S32 i=0;i<8;++i)
    {
        const F32 rise=mBoot>=1.f?1.f:ease((mBoot-.06f*i)*3.f);
        if(rise<=.01f)continue;
        const S32 bin=8+i*11;
        const F32 heard=Beat::active && mMotion?(Beat::bins[bin]+Beat::bins[bin+4]+Beat::bins[bin+8])/3.f:.12f+.10f*std::sin(mTime*1.3f+i*.9f);
        const F32 lit=llmax(i==mChosen?.90f+.10f*mLight:.10f,.62f*mHeat[i]);
        const F32 reach=(.452f+.040f*heard+.012f*(i==mChosen?1.f:mHeat[i]))*d*(.82f+.18f*rise),from=.318f*d,mid=F32(i)*.7853982f;
        sheet(12,8,false,[&](F32 u,F32 v)
        {
            const F32 k=2.f*u-1.f,c=2.f*v-1.f;
            const F32 half=.366f*(1.f-.17f*std::pow(std::abs(c),5.f));
            const F32 a=mid+half*k+.20f*(v-.42f);
            const F32 outer=reach*(1.f-.030f*std::pow(std::abs(k),3.f)+.028f*k),r=from+(outer-from)*v;
            return LLVector2(cx+r*std::sin(a),cy+r*std::cos(a));
        },hue(F32(i)),lit,rise);
        const S32 gx=mBox[i].getCenterX(),gy=mBox[i].getCenterY();
        if(lit>.2f)glow(gx,gy,ll_round(.26f*d),hue(F32(i))%(.32f*lit*rise));
        glyphAt(glyphs[i],gx,gy,llclamp(ll_round(.078f*d),13,24)+ll_round(2.f*mHeat[i]),
            mix(mix(hue(F32(i)),LLColor4::white,.50f),LLColor4::white,llmax(mHeat[i],i==mChosen?1.f:0.f))%rise);
    }
    if(mUnread>0)
    {
        const auto& r=mBox[Chat];
        const S32 b=llmax(14,ll_round(.060f*d)),bx=r.getCenterX()+ll_round(.052f*d),by=r.getCenterY()+ll_round(.046f*d);
        ellipse(centered(bx,by,b,b),rgb(0xFF7A8F),rgb(0xF0386B));
        text(mUnread>9?"9+":std::to_string(mUnread),bx,by,b+4,b<16?8.5f:10.f,LLColor4::white,true);
    }
}

// What a tone does to sand on a plate: each tool draws a figure of its own.
// The strands open with the music and fold away before the next one forms.
void Hud::drawFigure()
{
    const F32 d=F32(mWheel.getWidth()),cx=mWheel.mLeft+.5f*d,cy=mWheel.mBottom+.5f*d;
    const F32 wake=mBoot>=1.f?1.f:ease(mBoot*1.6f-.5f),open=ease(mOut)*wake;
    static constexpr S32 folds[]={5,3,8,4,6,9,7,10};
    const S32 n=folds[mCover];
    for(S32 k=0;k<3;++k)
    {
        const F32 phase=k*F_TWO_PI/3.f+mTime*(k%2?-.55f:.40f);
        const F32 heard=Beat::active && mMotion?(Beat::bins[92-k*7]+Beat::bins[89-k*7]+Beat::bins[95-k*7])/3.f:.30f+.10f*std::sin(mTime*1.1f+k);
        const F32 swing=.050f*d*(.35f+.65f*heard)*open;
        ring(cx,cy,.226f*d,k?1.2f:1.6f,150,0.f,F_TWO_PI,[&](F32 u)
        {
            const F32 a=u*F_TWO_PI;
            return swing*(std::sin(n*a+phase)+.28f*std::sin(2*n*a-1.7f*phase));
        },[&](F32 u){return mix(hue(mCover+u*4.f*(u<.5f?1.f:-1.f)+k*1.4f),LLColor4::white,.18f)%((k?.62f:.95f)*wake*(.45f+.55f*open));});
    }
}

// The needle is a thread of light between two blades. Its bright point moves
// in along the record as the side plays.
void Hud::drawNeedle()
{
    const F32 d=F32(mWheel.getWidth()),cx=mWheel.mLeft+.5f*d,cy=mWheel.mBottom+.5f*d;
    constexpr F32 a=.3926991f;
    const F32 s=std::sin(a),c=std::cos(a),start=.315f*d;
    const F32 groove=(.290f-.110f*mGroove/sideLength)*d,reach=groove+(start-groove)*mLift;
    const S32 x=ll_round(cx+s*reach),y=ll_round(cy+c*reach);
    const F32 on=1.f-mLift;
    if(on<.02f)return;
    glow(x,y,ll_round(.16f*d),ice%((.60f+.40f*mLight)*on));
    ring(cx,cy,reach,1.5f,22,a-.52f*on,a,[](F32){return 0.f;},[&](F32 u){return mix(ice,LLColor4::white,u)%(u*u*on);});
    ellipse(centered(x,y,6,6),LLColor4::white%on);
}

void Hud::drawDeck()
{
    const S32 d=mWheel.getWidth(),cx=mWheel.getCenterX(),cy=mWheel.getCenterY();
    const LLColor4 tone=hue(mOrbit/F_TWO_PI*8.f);
    glow(cx-d/7,cy+d/7,d*13/10,ice%(.10f+.20f*mLight));
    glow(cx+d/7,cy-d/7,d*13/10,violet%(.12f+.22f*mLight));
    const S32 disc=ll_round(.632f*d);
    drawBlades();
    ellipse(centered(cx,cy,disc+3,disc+3),rgb(0x05070F));
    mArt.draw(centered(cx,cy,disc,disc),1024,0,768,768);
    mArt.draw(centered(cx,cy,disc,disc),0,1024,768,768,1.f,mSpin);
    drawFigure();
    drawNeedle();

    // Your picture in the middle, in a rim that swells with the beat.
    const F32 hot=mHeat[Spindle];
    const S32 hub=ll_round(.272f*d);
    glow(cx,cy,hub*3/2,tone%(.16f+.30f*mLight+.25f*hot));
    const F32 edge=.5f*hub+2.5f,swell=1.2f+2.6f*mLight+1.5f*hot;
    sheet(48,2,true,[&](F32 u,F32 v)
    {
        const F32 a=u*F_TWO_PI,r=(edge+swell*std::sin(8.f*a-mTime*.8f))*v;
        return LLVector2(cx+r*std::sin(a),cy+r*std::cos(a));
    },tone,.80f,1.f);
    const auto box=centered(cx,cy,hub-3,hub-3);
    const bool photo=mImage && mImage->hasGLTexture() && !AurexaRLV::blocked("shownames");
    ellipse(box,mix(rgb(0x232B4A),tone,.22f),rgb(0x0A0D19));
    if(photo)
    {
        rounded(box,.5f*box.getWidth(),LLColor4::white,LLColor4::white,mImage.get(),
            AurexaProfileDraw::cover(mImage->getWidth(),mImage->getHeight(),box.getWidth(),box.getWidth()));
        ellipse(box,coal%.10f,coal%.94f);
    }
    else glyphAt(glyphs[mChosen],cx,cy+hub*12/100,hub*34/100,mix(tone,LLColor4::white,.6f));
    const char* title=mChosen==Photo?"Photo":labels[mChosen];
    const F32 font=llclamp(.16f*hub,9.f,13.5f);
    const S32 ty=cy-hub*(photo?17:22)/100;
    text(title,cx,ty-1,hub-8,font,LLColor4::black%.8f,true);
    text(title,cx,ty,hub-8,font,LLColor4::white,true);
}

// The tool under the pointer, on a wavefront that leaves the wheel.
void Hud::drawCard()
{
    const auto& r=mBox[Card];
    if(r.isEmpty())return;
    const F32 out=mMotion?ease(mOut):1.f,hot=mHeat[Card];
    const LLColor4 tone=hue(F32(mCover));
    const F32 cx=F32(mWheel.getCenterX()),cy=F32(mWheel.getCenterY()),near0=F32(r.mLeft)-cx+6.f,high=F32(r.getHeight());
    const auto bow=[&](F32 y){return cx+std::sqrt(llmax(1.f,near0*near0-(y-cy)*(y-cy)));};
    const F32 lead=bow(F32(r.mTop)),wide=F32(r.mRight)-lead-14.f;
    const auto wave=[&](F32 x,F32 y){return bow(y)+x;};
    sheet(20,12,false,[&](F32 u,F32 v)
    {
        const F32 k=2.f*u-1.f,y=r.mBottom+high*v,c=2.f*v-1.f;
        const F32 pull=.5f*(1.f-std::pow(llmax(0.f,1.f-std::pow(std::abs(c),9.f)),.5f))*22.f;
        return LLVector2(wave(u*wide-k*pull,y),y);
    },tone,.06f+.22f*hot,1.f);
    // Two more fronts run ahead of it, in time with the beat.
    const F32 go=Beat::phase>=0.f && mMotion?Beat::phase:mMotion?std::fmod(mTime*.35f,1.f):.4f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 k=0;k<2;++k)
    {
        const F32 x=wide+4.f+7.f*k+5.f*go,fade=(k?.40f:.75f)*(1.f-.65f*go),shrink=.16f+.10f*k;
        for(S32 i=0;i<14;++i)
        {
            const F32 y0=r.mBottom+high*(shrink+(1.f-2.f*shrink)*i/14.f),y1=r.mBottom+high*(shrink+(1.f-2.f*shrink)*(i+1)/14.f);
            const F32 a=std::sin(F_PI*i/14.f),b=std::sin(F_PI*(i+1)/14.f);
            const auto v=[&](F32 vx,F32 vy,F32 q){gGL.color4fv((tone%(fade*q)).mV);gGL.vertex2f(vx,vy);};
            const F32 p=wave(x,y0),q=wave(x,y1),t=1.5f;
            v(p-t,y0,a);v(p+t,y0,a);v(q+t,y1,b);v(p-t,y0,a);v(q+t,y1,b);v(q-t,y1,b);
        }
    }
    gGL.end();
    const S32 shift=ll_round(10.f*(1.f-out));
    const auto left=[&](S32 y){return ll_round(bow(F32(y)))+18+shift;};
    const S32 y1=r.mTop-21,y2=r.mTop-41,y3=r.mBottom+17;
    const std::string note=mCover==Chat && mUnread>0?std::to_string(mUnread)+(mUnread==1?" new message":" new messages"):std::string(notes[mCover]);
    text(labels[mCover],left(y1),y1,ll_round(wide)-26,17.f,LLColor4::white%out,true,LLFontGL::LEFT);
    text(note,left(y2),y2,ll_round(wide)-24,11.5f,rgb(0xC3CFEE)%out,false,LLFontGL::LEFT);
    text("Open",left(y3),y3,50,11.5f,mix(tone,LLColor4::white,.35f+.65f*hot)%out,true,LLFontGL::LEFT);
    text("↗",left(y3)+34+ll_round(3.f*hot),y3,20,12.f,mix(tone,LLColor4::white,.35f+.65f*hot)%out,true,LLFontGL::LEFT);
}

void Hud::drawHeader()
{
    const bool tall=mTuner.getHeight()>66;
    const F32 wake=mBoot>=1.f?1.f:ease(mBoot*1.8f-.2f);
    const S32 y=mPlate.getCenterY();
    plate(mPlate,.34f,ice,.30f*mHeat[Brand]);
    const S32 wide=llmin(mPlate.getWidth()-44,132);
    glow(mPlate.getCenterX()-wide/2+12,y,60,ice%(.10f+.28f*mLight+.25f*mHeat[Brand]));
    if(!mArt.draw(LLRect(mPlate.getCenterX()-wide/2,y+wide/10,mPlate.getCenterX()+wide/2,y-wide/10),1024,800,800,160))
        text("FREQUENCY",mPlate.getCenterX(),y,wide,14.f,ink,true);

    plate(mTill,-.34f,violet,0.f);
    if(!mBox[Wallet].isEmpty())
    {
        const auto& r=mBox[Wallet];
        text(mMoney,r.getCenterX()+3,y,r.getWidth()-4,13.f,mix(ink,ice,mHeat[Wallet]),true);
    }
    icon(Alerts,Glyph::Bell,14,ink);
    if(mUnread>0)
    {
        const auto& r=mBox[Alerts];
        ellipse(centered(r.getCenterX()+11,y+11,14,14),rgb(0xFF7A8F),rgb(0xF0386B));
        text(mUnread>9?"9+":std::to_string(mUnread),r.getCenterX()+11,y+11,16,9.f,LLColor4::white,true);
    }

    // The player is one note held still: two bulbs and a belly, joined by
    // narrow necks. Its outline breathes with what is playing.
    const S32 cx=mScope.getCenterX(),width=mScope.getWidth(),ky=mBox[PlayTrack].getCenterY();
    const F32 tw=F32(mTuner.getWidth()),th=F32(mTuner.getHeight());
    const F32 bulb=llclamp(2.f*F32(mBox[PlayTrack].getCenterX()-mTuner.mLeft)/tw,.1f,.5f);
    sheet(64,6,false,[&](F32 u,F32 v)
    {
        const F32 t=.5f-.5f*std::cos(F_PI*u),k=std::abs(2.f*t-1.f),neck=1.f-1.85f*bulb;
        const F32 dip=std::exp(-30.f*(k-neck)*(k-neck));
        const F32 end=1.f-bulb,cap=k<=end?1.f:std::sqrt(llmax(0.f,1.f-(k-end)*(k-end)/(bulb*bulb)));
        const S32 bin=llclamp(S32(t*Beat::bins.size()),3,S32(Beat::bins.size())-4);
        const F32 heard=Beat::active && mMotion?(Beat::bins[bin-3]+Beat::bins[bin]+Beat::bins[bin+3])/3.f:0.f;
        const F32 half=(.5f*th*(1.f-.30f*dip)-1.f+2.6f*heard*(1.f-dip))*cap;
        return LLVector2(mTuner.mLeft+tw*t,mTuner.getCenterY()+(v*2.f-1.f)*half);
    },ice,0.f,1.f);
    const S32 row=mBox[Region].getCenterY(),low=mBox[Sync].getCenterY();
    const F32 high=F32(mBox[Region].mBottom),floor=F32(mBox[Sync].mTop),middle=.5f*(high+floor),peak=.5f*(high-floor)-.5f;
    glow(cx-width/5,ll_round(middle),width/3,ice%(.10f+.22f*mLight));
    glow(cx+width/5,ll_round(middle),width/3,violet%(.12f+.24f*mLight));
    const F32 l=F32(mScope.mLeft),r=F32(mScope.mRight),half=.5f*(r-l);
    const F32 message=mMotion && mMessageAt>0.?F32(mNow-mMessageAt)*1.25f:2.f;
    // Three strands twist through each other where the music is.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const S32 count=llmin(150,S32(half));
    for(S32 strand=0;strand<3;++strand)
    {
        const auto height=[&](S32 i)
        {
            const F32 k=F32(i)/count,edge=std::sin(F_PI*k);
            const S32 bin=llclamp(S32(k*Beat::bins.size()),2,S32(Beat::bins.size())-3);
            const F32 heard=(Beat::bins[bin-2]+2.f*Beat::bins[bin-1]+3.f*Beat::bins[bin]+2.f*Beat::bins[bin+1]+Beat::bins[bin+2])/9.f;
            const F32 level=Beat::active && mMotion?.10f+.90f*heard:.30f+.14f*std::sin(mTime*.9f+k*5.f);
            const F32 flash=llmax(0.f,1.f-14.f*std::abs(k-message));
            return peak*edge*llmin(1.f,level+flash)*std::sin(k*31.f+strand*F_TWO_PI/3.f-mTime*1.5f);
        };
        F32 before=height(0);
        for(S32 i=0;i<count;++i)
        {
            const F32 after=height(i+1),u=F32(i)/count,v=F32(i+1)/count,a=l+2.f*half*u,b=l+2.f*half*v;
            const auto tone=[&](F32 k){return mix(mix(mix(ice,rgb(0x6F95FF),llmin(1.f,k*2.f)),violet,llmax(0.f,k*2.f-1.f)),LLColor4::white,strand?0.f:.35f)%((strand?.72f:1.f)*std::sin(F_PI*k)*wake);};
            const LLColor4 c=tone(u),d=tone(v);
            for(S32 pass=0;pass<2;++pass)
            {
                const F32 t=pass?.75f:2.4f,s=pass?1.f:.20f;
                const auto vertex=[&](F32 vx,F32 vy,const LLColor4& color){gGL.color4fv((color%s).mV);gGL.vertex2f(vx,middle+vy);};
                vertex(a,before-t,c);vertex(a,before+t,c);vertex(b,after+t,d);
                vertex(a,before-t,c);vertex(b,after+t,d);vertex(b,after-t,d);
            }
            before=after;
        }
    }
    gGL.end();
    static constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
    const F32 perDegree=half/66.f;
    for(S32 i=0;i<8;++i)
    {
        const F32 off=std::remainder(45.f*i-mHeading,360.f)*perDegree;
        if(std::abs(off)>half-8.f)continue;
        const F32 fade=llmin(1.f,2.6f*(1.f-std::abs(off)/half))*wake;
        const S32 x=ll_round(.5f*(l+r)+off),my=ll_round(middle);
        glow(x,my,30,rgb(0x0A0D1C)%(.85f*fade));
        text(winds[i],x,my,30,i%2?10.5f:13.5f,(i?LLColor4::white:amber)%fade,true);
    }
    for(const F32 at:{high-1.f,floor+1.f})
    {
        const F32 dir=at>middle?-1.f:1.f;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv((amber%wake).mV);
        gGL.vertex2f(cx-3.5f,at);gGL.vertex2f(cx+3.5f,at);gGL.vertex2f(F32(cx),at+4.5f*dir);
        gGL.end();
    }

    const bool clock=width>190;
    glyphAt(Glyph::Pin,mScope.mLeft+6,row,tall?13:11,mix(ice,LLColor4::white,mHeat[Region]));
    text(mRegion,mScope.mLeft+18,row,width-(clock?104:26),tall?14.f:12.f,mix(LLColor4::white,ice,mHeat[Region]),true,LLFontGL::LEFT);
    if(clock)text(mClock,mScope.mRight,row,86,11.5f,rgb(0xC3CFEE),true,LLFontGL::RIGHT);
    const bool on=running();
    const auto tempo=Beat::bpm>0.f?std::to_string(ll_round(Beat::bpm))+" BPM":
                     Beat::active?std::string("Live"):on?std::string(mHere?"On air":"Muted"):std::string("Stopped");
    if(width>=150)text((mHere?"Music here":"Velvet Rain")+std::string(width>215?"  ·  "+tempo:""),mScope.mLeft+1,low,width-84,11.f,rgb(0xC3CFEE),true,LLFontGL::LEFT);
    const S32 sx=mBox[Sync].mRight-4;
    if(mSync)glow(sx,low,16+ll_round(mLight*14),ice%(.45f+.55f*mLight));
    ellipse(centered(sx,low,6,6),mSync?ice:rgb(0x56617F));
    text("Beat sync",sx-8,low,62,11.f,mix(mSync?LLColor4::white:rgb(0x8B97B8),ice,mHeat[Sync]),true,LLFontGL::RIGHT);

    // A plectrum that points forward plays; the other one picks the source.
    const auto& play=mBox[PlayTrack];
    orb(play.getCenterX(),ky,play.getWidth(),on?.86f+.14f*mLight:.22f+.5f*mHeat[PlayTrack],mix(ice,rgb(0x6F95FF),.30f),1.5707963f);
    glyphAt(on?Glyph::Pause:Glyph::Play,play.getCenterX(),ky,play.getWidth()*34/100+ll_round(mHeat[PlayTrack]),LLColor4::white);
    const auto& source=mBox[Source];
    orb(source.getCenterX(),ky,source.getWidth(),mHere?.80f:.16f+.5f*mHeat[Source],violet,-1.5707963f);
    glyphAt(mHere?Glyph::Pin:Glyph::Music,source.getCenterX(),ky,source.getWidth()*34/100+ll_round(mHeat[Source]),LLColor4::white);
}

void Hud::drawMixer()
{
    const auto& r=mRack;
    const S32 left=r.mLeft,hy=r.mTop-17;
    const bool mini=r.getWidth()<183;
    glow(r.getCenterX(),r.mBottom+r.getHeight()/3,r.getWidth()*5/4,violet%(.06f+.12f*mLight));
    plate(LLRect(left,r.mTop,r.mRight,r.mTop-34),.34f,violet,0.f);
    if(mini || !mExpanded)text(!mExpanded?"Mixer":mBank?"Pads":"Mix",left+20,hy,60,13.f,mix(ink,ice,mHeat[PadTab]),true,LLFontGL::LEFT);
    else
    {
        const auto& a=mBox[MixTab];
        const auto& b=mBox[PadTab];
        text("Mixer",a.getCenterX(),hy,a.getWidth(),12.5f,mix(rgb(0x98A4C6),LLColor4::white,llmax(1.f-mPage,mHeat[MixTab])),true);
        text("Pads",b.getCenterX(),hy,b.getWidth(),12.5f,mix(rgb(0x98A4C6),LLColor4::white,llmax(mPage,mHeat[PadTab])),true);
        // A short wave runs under the page you are on.
        const F32 x=a.getCenterX()+(b.getCenterX()-a.getCenterX())*mPage;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<20;++i)
        {
            const auto h=[&](S32 n){return hy-11.f+(1.f+1.6f*mLight)*std::sin(n*.9f-mTime*3.f)*std::sin(F_PI*n/20.f);};
            const F32 x0=x-18.f+1.8f*i,x1=x0+1.8f,y0=h(i),y1=h(i+1);
            gGL.color4fv((mix(ice,violet,i/20.f)%std::sin(F_PI*(i+.5f)/20.f)).mV);
            gGL.vertex2f(x0,y0-1.f);gGL.vertex2f(x0,y0+1.f);gGL.vertex2f(x1,y1+1.f);gGL.vertex2f(x0,y0-1.f);gGL.vertex2f(x1,y1+1.f);gGL.vertex2f(x1,y1-1.f);
        }
        gGL.end();
    }
    orb(mBox[Talk].getCenterX(),hy,28,mTalking?1.f:.75f*mHeat[Talk],mTalking?rgb(0xFF6C8B):ice);
    glyphAt(Glyph::Voice,mBox[Talk].getCenterX(),hy+1,12,LLColor4::white);
    orb(mBox[Collapse].getCenterX(),hy,28,.75f*mHeat[Collapse],ice);
    glyphAt(mExpanded?Glyph::Minimize:Glyph::Restore,mBox[Collapse].getCenterX(),hy+1,11,LLColor4::white);
    if(!mExpanded)return;
    if(mBank){drawPads();return;}
    const LLColor4 tones[]={ice,rgb(0x6F95FF),violet,amber};
    static constexpr Glyph symbols[]={Glyph::Voice,Glyph::Music,Glyph::Web,Glyph::Sky};
    static constexpr const char* names[]={"Voice","Music","World","Visuals"};
    const F32 span=F32(mBox[Fader+3].mRight-mBox[Fader].mLeft),begin=F32(mBox[Fader].mLeft);
    for(S32 i=0;i<4;++i)
    {
        const auto& f=mBox[Fader+i];
        const auto& button=mBox[Channel+i];
        const S32 x=f.getCenterX(),bottom=f.mBottom+10,top=f.mTop-29,length=top-bottom;
        const bool mute=mMuted[i];
        const F32 amount=mute?0.f:mShown[i],hover=mHeat[Fader+i];
        const LLColor4 tone=mute?rgb(0x6C7590):tones[i];
        // Four staves side by side; one wave runs through all their ends.
        const F32 x0=F32(f.mLeft)+1.5f,x1=F32(f.mRight)-1.5f;
        sheet(16,8,false,[&](F32 u,F32 v)
        {
            const F32 t=.5f-.5f*std::cos(F_PI*u),k=std::abs(2.f*t-1.f),px=x0+(x1-x0)*t;
            const F32 cap=9.f*(1.f-std::sqrt(llmax(0.f,1.f-std::pow(k,6.f)))),roll=5.f*std::sin((px-begin)/span*F_TWO_PI-mTime*.5f);
            const F32 upper=F32(f.mTop)-5.f+roll-cap,lower=F32(button.mBottom)+3.f+roll*.6f+cap;
            return LLVector2(px,lower+(upper-lower)*v);
        },tone,.05f+.10f*hover+(i==1?.07f*mLight:0.f),1.f);
        text(std::to_string(ll_round((mute?0.f:mLevel[i])*100.f)),x,f.mTop-18,f.getWidth()-4,12.5f,mix(ink,mix(tone,LLColor4::white,.4f),hover),true);
        // The level is a plucked string: two strands twist below the bead,
        // wider when there is something to hear. Above it the string is still.
        const F32 fy=bottom+amount*length;
        const F32 heard=i==1 && Beat::active?.35f+.65f*Beat::level:.42f+.12f*std::sin(mTime*1.1f+i*1.7f);
        const F32 wide=llmin(13.f,.23f*f.getWidth())*(mute?0.f:heard),rate=mMotion?mTime*(2.2f+.35f*i):0.f;
        if(!mute)glow(x,ll_round(.5f*(bottom+fy)),llmin(80,24+ll_round(.6f*(fy-bottom))),tone%(.18f+.20f*mLight+.14f*hover));
        rounded(LLRect(x-1,top+3,x+1,ll_round(fy)),1.f,LLColor4::white%.30f,LLColor4::white%.16f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        constexpr S32 steps=44;
        const F32 drop=fy-bottom+4.f;
        for(S32 strand=0;strand<2 && drop>3.f;++strand)for(S32 n=0;n<steps;++n)
        {
            const auto at=[&](S32 q)
            {
                const F32 s=F32(q)/steps,yy=fy-drop*s;
                return LLVector2(x+(strand?-1.f:1.f)*wide*llmin(1.f,llmin(s,1.f-s)*llmax(4.f,drop/14.f))*std::sin((fy-yy)*.115f+rate),yy);
            };
            const LLVector2 p=at(n),q=at(n+1);
            const F32 s=F32(n)/steps,front=.5f+.5f*std::cos((fy-p.mV[VY])*.115f+rate)*(strand?-1.f:1.f);
            const LLColor4 c=mix(mix(tone,LLColor4::white,.25f+.35f*front),mix(tone,rgb(0x4B35C8),.4f),s)%(.55f+.45f*front);
            for(S32 pass=0;pass<2;++pass)
            {
                const F32 t=pass?.8f+.7f*front:3.f;
                gGL.color4fv((pass?c:c%.18f).mV);
                gGL.vertex2f(p.mV[VX]-t,p.mV[VY]);gGL.vertex2f(p.mV[VX]+t,p.mV[VY]);gGL.vertex2f(q.mV[VX]+t,q.mV[VY]);
                gGL.vertex2f(p.mV[VX]-t,p.mV[VY]);gGL.vertex2f(q.mV[VX]+t,q.mV[VY]);gGL.vertex2f(q.mV[VX]-t,q.mV[VY]);
            }
        }
        gGL.end();
        // The bead is a cut stone that clamps the string.
        const F32 bw=llmin(17.f,.34f*f.getWidth())*(1.f+.10f*hover),bh=.62f*bw;
        sheet(24,2,true,[&](F32 u,F32 v)
        {
            const F32 a=u*F_TWO_PI,s=std::sin(a),c=std::cos(a),q=std::pow(std::pow(std::abs(s),1.35f)+std::pow(std::abs(c),1.35f),-1.f/1.35f);
            return LLVector2(x+bw*q*v*s,fy+bh*q*v*c);
        },mix(tone,LLColor4::white,.25f),.95f,1.f);
        gl_rect_2d(centered(x,ll_round(fy),ll_round(bw),1),LLColor4::white%.9f,true);
        const F32 heat=mHeat[Channel+i];
        const auto color=mute?rgb(0xFF7A8F):mix(mix(tone,LLColor4::white,.45f),LLColor4::white,heat);
        glyphAt(mute?Glyph::Muted:symbols[i],x,button.mTop-9,14+ll_round(heat),color);
        text(mute?"Muted":names[i],x,button.mBottom+15,button.getWidth()-6,mini?9.f:11.f,mute?color:mix(rgb(0xD3DCF2),LLColor4::white,heat),true);
    }
}

// Eight cells of a honeycomb. They take turns with the beat, and a struck one
// sends a ring through the glass.
void Hud::drawPads()
{
    for(S32 i=0;i<8;++i)
    {
        const LLRect& box=mBox[Pad+i];
        const auto& tool=padTools[mPads[i]];
        const LLColor4 tone=hue(i<4?F32(i):F32(11-i));
        const F32 hit=mFlash[i],hover=mHeat[Pad+i];
        const F32 turn=mSpinning && mSync && mMotion && i==mStep?mLight:0.f;
        const F32 wake=mBoot>=1.f?1.f:ease((mBoot-.3f-.05f*i)*4.f);
        const F32 on=llclamp(.20f+.36f*hover+.45f*turn+.8f*hit,0.f,1.f)*wake;
        const F32 cx=F32(box.mLeft+box.mRight)*.5f,cy=F32(box.mTop+box.mBottom)*.5f;
        const F32 rx=.5f*box.getWidth()*(1.04f-.05f*hit),ry=.5f*box.getHeight()*(1.135f-.05f*hit);
        sheet(36,3,true,[&](F32 u,F32 v)
        {
            // A hexagon with soft corners, standing on its point.
            const F32 a=u*F_TWO_PI,f=std::fmod(a+F_PI/6.f,F_PI/3.f)-F_PI/6.f,sharp=std::cos(F_PI/6.f)/std::cos(F_PI/6.f-std::abs(f));
            const F32 q=llmin(.955f,sharp)*v;
            return LLVector2(cx+rx*1.1547f*q*std::sin(a),cy+ry*q*std::cos(a));
        },tone,on,wake);
        if(hit>.04f)ring(cx,cy,.5f*box.getWidth()*(1.5f-hit),1.6f,40,0.f,F_TWO_PI,[](F32){return 0.f;},[&](F32){return mix(tone,LLColor4::white,.4f)%(hit*.8f);});
        const bool words=box.getHeight()>=40 && box.getWidth()>=40;
        const S32 size=llclamp(llmin(box.getWidth(),box.getHeight())*(words?36:46)/100,12,23);
        const LLColor4 mark=mix(mix(tone,LLColor4::white,.72f),LLColor4::white,on)%wake;
        glyphAt(tool.icon,box.getCenterX(),box.getCenterY()+(words?8:0),size,mark);
        if(words)text(tool.name,box.getCenterX(),box.getCenterY()-13,box.getWidth()-4,box.getWidth()<56?9.f:10.f,LLColor4::white%wake,true);
    }
}

// A dome of sky over the bay. x runs from -1 to 1 along the ground.
F32 Hud::dome(F32 x) const
{
    return std::pow(llmax(0.f,1.f-std::pow(std::abs(x),2.6f)),1.f/2.1f);
}

void Hud::drawSky(const LLRect& box)
{
    const F32 night=ease(Scene::value()),w=F32(box.getWidth()),h=F32(box.getHeight()),cx=box.mLeft+.5f*w;
    const auto at=[&](F32 u,F32 v,F32 in)
    {
        const F32 t=.5f-.5f*std::cos(F_PI*u),x=2.f*t-1.f,sag=.10f*h*(1.f-x*x);
        return LLVector2(cx+(.5f*w-in)*x,box.mBottom+.10f*h-sag+in*(dome(x)>.12f?1.f:0.f)*(1.f-v)+((.90f*h-in)*dome(x)+sag)*v);
    };
    sheet(44,6,false,[&](F32 u,F32 v){return at(u,v,0.f);},mix(amber,violet,night),.10f,1.f);
    const S32 high=llclamp(ll_round(940.f*h/w),60,150);
    for(S32 pass=0;pass<2;++pass)
    {
        const F32 a=pass?night:1.f;
        if(a>.003f)mArt.bend(1088,1712+pass*164+150-high,940,high,44,6,LLColor4::white%(.96f*a),
            [&](F32 u,F32 v){return at(u,v,3.f);},[](F32,F32){return 1.f;});
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(S32 i=0;i<16 && night>.25f;++i)
    {
        const F32 x=-.80f+1.60f*std::fmod(i*.6180340f,1.f),up=.45f+.45f*std::fmod(i*.7548777f,1.f);
        const F32 blink=mMotion?.5f+.5f*std::sin(mTime*1.9f+i*2.4f):.7f;
        const S32 sx=ll_round(cx+.5f*w*x),sy=box.mBottom+ll_round(h*dome(x)*up);
        gl_rect_2d(LLRect(sx,sy+1,sx+1,sy),LLColor4::white%(night*blink*.9f),true);
    }
}

// Drag the sun over the sky and it becomes the moon on the way.
void Hud::drawCrossfader(const LLRect& r,S32 pad,F32 rise)
{
    const F32 left=F32(r.mLeft+pad),wide=F32(r.getWidth()-2*pad),base=rise>0.f?F32(r.mBottom)+6.f:F32(r.getCenterY());
    const auto path=[&](F32 k){const F32 q=2.f*k-1.f;return LLVector2(left+wide*k,base+rise*(1.f-q*q));};
    const F32 at=Scene::value();
    const S32 dots=llmax(12,ll_round(wide/7.f));
    for(S32 i=0;i<=dots;++i)
    {
        const F32 k=F32(i)/dots,close=llmax(0.f,1.f-7.f*std::abs(k-at));
        const LLVector2 p=path(k);
        const S32 size=2+ll_round(1.6f*close+(k<=at?.6f:0.f));
        ellipse(centered(ll_round(p.mV[VX]),ll_round(p.mV[VY]),size,size),mix(mix(amber,violet,k),LLColor4::white,.45f)%(k<=at?1.f:.55f));
    }
    const LLVector2 p=path(at);
    const S32 x=ll_round(p.mV[VX]),y=ll_round(p.mV[VY]),d=llmin(26,r.getHeight()-4)+ll_round(2.f*mHeat[Mix]);
    const auto tone=mix(rgb(0xFFD27A),rgb(0xCBD2FF),ease(at));
    glow(x,y,d*3,tone%(.55f+.25f*mHeat[Mix]+.18f*mLight));
    // Rays by day, a shadow across the face by night.
    const F32 day=1.f-ease(llmin(1.f,at*1.6f));
    if(day>.02f)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i<12;++i)
        {
            const F32 a=i*F_PI/6.f+mTime*.25f,s=std::sin(a),c=std::cos(a),in=.5f*d+1.f,out=in+(i%2?3.5f:6.f)*day;
            gGL.color4fv((rgb(0xFFE4A8)%day).mV);
            gGL.vertex2f(x+s*in-c*1.7f,y+c*in+s*1.7f);gGL.vertex2f(x+s*in+c*1.7f,y+c*in-s*1.7f);gGL.vertex2f(x+s*out,y+c*out);
        }
        gGL.end();
    }
    ellipse(centered(x,y,d,d),mix(tone,LLColor4::white,.70f),tone);
    const F32 dark=ease(llmax(0.f,at*1.6f-.6f));
    if(dark>.02f)
    {
        ellipse(centered(x-d*14/100,y+d*10/100,d*22/100,d*22/100),rgb(0x9AA3DC)%(.55f*dark));
        ellipse(centered(x+d*18/100,y-d*8/100,d*28/100,d*28/100),rgb(0x9AA3DC)%(.45f*dark));
        ellipse(centered(x-d*6/100,y-d*24/100,d*16/100,d*16/100),rgb(0x9AA3DC)%(.50f*dark));
    }
}

void Hud::drawScenes()
{
    if(mStrip.isEmpty())return;
    const S32 cx=mW/2;
    drawSky(mStrip);
    for(S32 i:{Day,Night})
    {
        const bool night=i==Night;
        const auto tone=night?rgb(0xE0D6FF):rgb(0xFFF0CE);
        const S32 x=mBox[i].getCenterX(),y=mBox[i].getCenterY();
        if(mNarrow){glyphAt(night?Glyph::Moon:Glyph::Sky,x,y,16+ll_round(2*mHeat[i]),LLColor4::white);continue;}
        const char* name=Scene::custom(night)?(night?"Scene B":"Scene A"):(night?"Midnight":"Golden hour");
        glow(x,y,78,rgb(0x0A0C1C)%(.55f+.25f*mHeat[i]));
        text(name,x,y-1,84,11.5f,rgb(0x0A0C1C)%.85f,true);
        text(name,x,y,84,11.5f,mix(LLColor4::white,tone,mHeat[i]),true);
    }
    drawCrossfader(mBox[Mix],14,F32(mBox[Mix].getHeight())-(mNarrow?20.f:26.f));
    const auto& tab=mBox[Cues];
    const std::string title=mAuto?llformat("Auto  ·  %d min",mAuto):std::string("Scene mix");
    glow(cx,tab.getCenterY(),70,rgb(0x0A0C1C)%(.5f+.2f*mHeat[Cues]));
    text(title,cx,tab.getCenterY()-1,124,11.5f,rgb(0x0A0C1C)%.85f,true);
    text(title,cx,tab.getCenterY(),124,11.5f,mix(mAuto?ice:LLColor4::white,ice,mHeat[Cues]),true);
}

void Hud::drawPanel()
{
    const auto& sheet=mSheet;
    const S32 x=sheet.getCenterX(),y=sheet.mTop-21;
    gl_rect_2d(getLocalRect(),LLColor4::black%.31f,true);
    glow(sheet.mLeft+50,sheet.mTop-40,260,ice%.16f);glow(sheet.mRight-50,sheet.mBottom+40,280,violet%.18f);
    pane(sheet);
    glow(sheet.mLeft+22,y,20,ice%.6f);
    ellipse(centered(sheet.mLeft+22,y,7,7),ice);
    text("Frequency  /  Scene mix",sheet.mLeft+35,y,sheet.getWidth()-80,15.f,ink,true,LLFontGL::LEFT);
    icon(Close,Glyph::Close,13,ink);
    const auto& f=mBox[Mix];
    text("A",f.mLeft+23,f.getCenterY(),36,12.f,amber,true);
    text("B",f.mRight-23,f.getCenterY(),36,12.f,violet,true);
    drawCrossfader(f,59,0.f);
    for(S32 i=CaptureA;i<=Themes;++i)
    {
        const auto& row=mBox[i];
        const S32 yy=row.getCenterY();
        const F32 hot=mHeat[i];
        if(hot>.01f)rounded(row,10.f,ice%(.13f*hot),violet%(.13f*hot));
        const char* caption="";
        const char* value="";
        LLColor4 tone=ice;
        switch(i)
        {
            case CaptureA:case CaptureB:
                caption=i==CaptureA?"Save current scene to A":"Save current scene to B";
                value=Scene::custom(i==CaptureB)?"Saved":i==CaptureA?"Golden hour":"Midnight";
                tone=i==CaptureA?amber:violet;break;
            case Auto:caption="Auto mix, slowly back and forth";tone=mAuto?ice:silver%.8f;break;
            case Restore:caption="Return to previous environment";value=Scene::active()?"Restore":"";break;
            case Defaults:caption="Reset both scenes";value=mConfirm>mNow?"Confirm":"Reset";tone=amber;break;
            case Motion:caption="Animate Frequency";break;
            case Sounds:caption="Sound cues";break;
            case Themes:caption="Themes and appearance";value="Open  ↗";break;
            default:continue;
        }
        const S32 extent=sheet.getWidth()-40;
        text(caption,row.mLeft+10,yy,extent-80,extent<260?11.f:12.f,mix(ink,ice,hot),true,LLFontGL::LEFT);
        if(i==Motion || i==Sounds)
        {
            const bool on=gSavedSettings.getBOOL(i==Motion?"AeloFrequencyMotion":"AeloFrequencySounds");
            const LLRect track(row.mRight-40,yy+8,row.mRight-10,yy-8);
            rounded(LLRect(track.mLeft+3,yy+1,track.mRight-3,yy-1),1.f,on?ice:silver%.35f,on?violet:silver%.35f);
            orb(on?track.mRight-7:track.mLeft+7,yy,19,on?.9f:.12f,ice,on?1.5707963f:-1.5707963f);
        }
        else text(i==Auto?(mAuto?llformat("%d min",mAuto):std::string("Off")):std::string(value),row.mRight-10,yy,78,11.f,tone,true,LLFontGL::RIGHT);
        if(i==Auto || i==Defaults || i==Sounds)
            gl_rect_2d(centered(x,row.mBottom,extent,1),silver%.15f,true);
    }
    if(mMotion && mPanelAge<.23f)AeloFrequencyReveal::draw(sheet,mPanelAge/.23f);
}

void Hud::draw()
{
    if(mWheel.isEmpty())return;
    drawHeader();
    // Under the player, where the station would be.
    const S32 station=mTuner.mBottom-64;
    if(!mOpen && station-52>llmax(mStrip.mTop,llmax(mWheel.mTop,mRack.mTop)-60))
        PlaceSigns::frequency(mPlace,mW/2,station,llmin(700,mW-16),mMotion,mTime,Beat::active?llclamp(Beat::level,0.f,1.f):0.f);
    drawCard();
    drawDeck();
    drawMixer();
    drawScenes();
    if(mOpen)drawPanel();
    if(mUntil>mNow)
    {
        const S32 width=llmin(mW-10,llmax(170,S32(mHint.size())*7+40));
        const S32 y=mOpen?llmin(mH-15,mSheet.mTop+21):mH/2;
        const auto box=centered(mW/2,y,width,34);
        plate(box,.34f,ice,.06f);
        text(mHint,mW/2,y,width-26,12.f,ink,true);
    }
}
