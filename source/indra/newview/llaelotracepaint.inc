// SPDX-License-Identifier: LGPL-2.1-only
// The skyline is static. Trails, trains, projected light and rifts have separate
// clocks and surfaces. Never transform the captions or their click targets.
void Hud::line(S32 x,S32 y,S32 x2,S32 y2,const LLColor4& color)
{
    gl_line_2d(x,y,x2,y2,color);
}
void Hud::ring(F32 x,F32 y,F32 rx,F32 ry,const LLColor4& color,F32 span)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::LINE_STRIP);
    const S32 n=span<1.f?28:80;
    for(S32 j=0;j<=n;++j)
    {
        const F32 a=F_TWO_PI*span*j/n+(span<1.f?mTime*1.7f:0.f);
        gGL.vertex2f(x+rx*std::cos(a),y+ry*std::sin(a));
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
void Hud::rain(F32 coverage,bool whole)
{
    const S32 pitch=whole?22:18;
    const S32 cols=llmin(128,mW/pitch);
    const F32 reach=mH*(whole?1.f:.44f);
    mGlyph.batch([&](auto quad)
    {
        for(S32 i=0;i<cols;++i)
        {
            const F32 x=(i+.5f)*mW/cols;
            if(!whole && (i*31%7<2 || std::abs(x-.5f*mW)<.075f*mW))continue;
            const F32 phase=(i*173%257)/257.f;
            const F32 speed=29.f+F32(i*113%56);
            const F32 head=std::fmod(mTime*speed+phase*(reach+224.f),reach+224.f);
            for(S32 j=0;j<(whole?21:14);++j)
            {
                const F32 y=mH-head+j*14.f;
                if(y>=mH+8.f || y<mH-reach)continue;
                const F32 a=coverage*(j?(.30f-.011f*j):.76f)*unit((reach+y-mH)/84.f);
                quad((i*11+j*17+S32(mTime*3.f+phase))%56,x,y,13,13,(j?mSignal:ink)%a);
            }
        }
    });
}
void Hud::trains()
{
    for(S32 dir:{-1,1})
    {
        const F32 p=mTime*(dir>0?122.f:-87.f)+(dir>0?458.f:1050.f);
        const F32 front=p-std::floor(p/1290.f)*1290.f-45.f;
        for(S32 j=0;j<6;++j)
        {
            const F32 u=front-j*dir*7.f;
            if(u<4 || u>1196)continue;
            const F32 v=(u<300.f?476.f+u*.506f:u>900.f?476.f+(1200.f-u)*.506f:
                         584.f-62.f*std::cos((u-600.f)*F_PI/240.f))+dir*2.f;
            const S32 x=ll_round(u*mW/1200.f),y=mH-ll_round(v*mH/700.f);
            if(!j)dot(F32(x),F32(y),14,mSignal%.15f);
            dot(F32(x),F32(y),j?3:5,j?mSignal%(.97f-.12f*j):ink);
        }
    }
}

void Hud::projection()
{
    const F32 x=mW*.5f,y=mH*.438f;
    const F32 s=llmin(mH*.179f,mW*.165f);
    for(S32 j=0;j<10;++j)
    {
        const F32 radius=(1.16f-.084f*j)*s;
        AurexaProfileDraw::ellipse(centered(ll_round(x),ll_round(y),ll_round(radius*2),ll_round(radius*.61f)),
                                   mSignal%(.026f+j*.007f));
    }
    ring(x,y,s*.94f,s*.28f,mSignal%.64f);
    ring(x,y,s*.94f,s*.28f,ink,.21f);
    ring(x,y+3,s*.81f,s*.23f,mSignal%.68f);
    ring(x,y+6,s*.68f,s*.19f,mSignal%.51f);
    ring(x,y+s*1.1f,s*1.02f,s*1.1f,mSignal%.17f,.42f);
    ring(x,y+s*1.1f,-s*1.08f,-s*1.1f,mSignal%.13f,.37f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::LINES);
    for(S32 j=0;j<96;++j)
    {
        const F32 a=F_TWO_PI*j/96.f+.22f*mTime;
        const F32 vx=std::cos(a)*s,vy=std::sin(a)*s*.305f;
        const F32 length=j%6==0?1.055f:.986f;
        gGL.color4fv((mSignal%(j%6==0?.9f:.5f)).mV);
        gGL.vertex2f(x+.95f*vx,y+.95f*vy);
        gGL.vertex2f(x+length*vx,y+length*vy);
    }
    for(S32 j=0;j<75;++j)
    {
        const F32 f=std::fmod(.44f*mTime+j*.371f,1.f);
        const F32 px=x+s*std::sin(j*9.21f)*(.32f+.43f*f),py=y+f*s*1.88f;
        gGL.color4fv((mSignal%(.72f*(1.f-f))).mV);
        gGL.vertex2f(px,py);gGL.vertex2f(px,py+2+j%4);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);

    const F32 t=mMotion?llmin(mTime-mBurst,std::fmod(mTime+2.8f,7.8f)):1.f;
    const F32 fault=1.f-ease(t/.46f);
    const F32 size=s*2.32f;
    const F32 px=x+.076f*s+(mMotion?10.f*mLook:0.f);
    const F32 py=y+1.15f*s+(mMotion?6.f*mTilt+3.f*std::sin(mTime*1.7f):0.f);
    // The head turns toward the pointer with exponential damping. Cross-fade
    // adjacent samples, including the wrap, on the same fractional clock.
    const F32 sample=64.f*std::fmod(1.f+mTime/6.8f+(mMotion?.28f*mLook:0.f),1.f);
    const S32 frame=S32(sample)%64;
    const F32 blend=sample-std::floor(sample);
    mFace.batch([&](auto quad)
    {
        if(fault>.01f)
        {
            quad(frame,px-13.f*fault,py,size,size,rgb(0xff69be)%(.63f*fault));
            quad(frame,px+14.f*fault,py,size,size,rgb(0x66eeff)%(.75f*fault));
        }
        const S32 strips=fault>.01f?28:1;
        for(S32 j=0;j<strips;++j)
        {
            const F32 offset=j%4==1?fault*std::sin(j*91.f+std::floor(t*30.f))*s*.25f:0.f;
            const F32 low=F32(j)/strips,high=F32(j+1)/strips;
            quad(frame,px+offset,py,size,size,LLColor4::white%(1.f-blend*blend),low,high);
            if(blend>.001f)quad((frame+1)%64,px+offset,py,size,size,LLColor4::white%blend,low,high);
        }
    });
    ring(x,y+.12f*s,.52f*s,.13f*s,mSignal%.8f);
}
void Hud::breach(S32 id,S32 x,S32 y,F32 size,F32 heat)
{
    const F32 t=mTime+id*.437f;
    const F32 age=mMotion && id==mShot?unit((mTime-mClick)/.42f):1.f;
    const F32 kick=std::sin(age*F_PI);
    const F32 fault=mMotion?unit(1.f-std::fmod(t+1.06f,4.7f)*6.f):0.f;
    const F32 sample=std::fmod(t,3.2f)*20.f;
    const S32 frame=S32(sample)%64;
    const F32 blend=sample-std::floor(sample);
    const F32 radius=size*(1.f+.12f*heat+.11f*kick);
    const F32 impact=mMotion?std::sin(F_PI*heat):0.f;
    const F32 lift=mMotion?heat*4.f+kick*5.f+impact*7.f:0.f;
    const F32 err=mMotion?kick+fault+.18f*heat+.86f*impact:0.f;

    mRift.batch([&](auto quad)
    {
        const F32 side=3.42f*radius;
        quad(frame,F32(x),F32(y),side,side,LLColor4::white%(1.f-blend*blend));
        if(blend>.001f)quad((frame+1)%64,F32(x),F32(y),side,side,LLColor4::white%blend);
    });
    if(age<1.f)ring(F32(x),F32(y),size*(.48f+age),size*(.48f+age),mSignal%(1.f-age));
    // Two displaced copies are visible only at the fracture. A stationary,
    // high-contrast foreground keeps the tool instantly recognizable.
    mIcons.batch([&](auto quad)
    {
        if(err>.04f)
        {
            quad(glyph(id),x-6*err,y+lift-1,radius,radius,rgb(0xff56b6)%unit(.43f+err));
            quad(glyph(id),x+6*err,y+lift+1,radius,radius,rgb(0x66faff)%unit(.43f+err));
        }
        quad(glyph(id),F32(x),y+lift-1,radius+2,radius+2,night);
        if(impact>.08f)
        {
            const F32 shift=impact*radius*.15f;
            quad(glyph(id),F32(x),y+lift,radius,radius,ink,0.f,.28f);
            quad(glyph(id),x-shift,y+lift,radius,radius,ink,.28f,.40f);
            quad(glyph(id),F32(x),y+lift,radius,radius,ink,.40f,.66f);
            quad(glyph(id),x+shift,y+lift,radius,radius,ink,.66f,.76f);
            quad(glyph(id),F32(x),y+lift,radius,radius,ink,.76f,1.f);
        }
        else quad(glyph(id),F32(x),y+lift,radius,radius,ink);
    });
    if(err>.1f)
    {
        for(S32 j=0;j<7;++j)
        {
            const S32 ox=x+(j%2?1:-1)*ll_round(size*(.54f+.22f*err)+j);
            const S32 oy=y+j*4-12+S32(std::sin(t*12.f+j)*3.f);
            gl_rect_2d(ox,oy+1,ox+2+ll_round(err*(5+j)),oy,(j%3?mSignal:rgb(0xff79cf))%unit(err));
        }
    }
}

void Hud::cityPaint()
{
    gl_rect_2d(getLocalRect(),night);
    mGrid.batch([&](auto quad){quad(0,mW*.5f,mH*.5f,F32(mW),F32(mH),LLColor4::white);});
    if(!sheet())trains();
    rain(sheet()?.46f:.88f,false);
    if(sheet())gl_rect_2d(getLocalRect(),night%.58f);
    const bool tight=compact();
    const S32 pad=tight?10:26;
    const S32 logo=tight?99:136;
    if(!sheet() || mW>=760)
    {
        const S32 top=mH-pad-logo/8;
        mLogo.batch([&](auto quad){quad(0,pad+logo*.5f,F32(top),F32(logo),logo*.25f,ink);});
        if(mH>=500)
        {
            const S32 row=top-logo/8-14;
            const std::string path="~/start.scene";
            const S32 len=mMotion?llclamp(ll_round((mTime-mSummon)*20.f),0,S32(path.size())):S32(path.size());
            mono(path.substr(0,len),pad+2,row,137,mSignal);
        }
    }
    if(!sheet())projection();
    for(S32 i=0;i<destinations && mBox[i].getWidth()>0;++i)
    {
        const auto& b=mBox[i];
        const S32 x=b.mLeft+llmin(42,b.getWidth()/4),y=cy(i);
        const S32 width=b.mRight-x-3;
        const S32 tx=ll_round(mW*roofX[i]),ty=ll_round(mH*(1.f-roofY[i]));
        const F32 heat=llmax(mHeat[i],i==mPage?1.f:0.f);
        const F32 a=.38f+.59f*heat;
        const F32 p=std::fmod(.84f*mTime+i*.33f,1.f);
        const S32 ex=cx(i),ey=y-b.getHeight()/2;
        line(tx,ty,tx,ty+15,mSignal%a);
        line(tx,ty+15,ex,ey,mSignal%a);
        line(ex,ey,ex,y-13,mSignal%a);
        const F32 pulse=8.f+21.f*p;
        ring(F32(tx),F32(ty),pulse,pulse*.36f,mSignal%((1.f-p)*a));
        dot(F32(tx),F32(ty),4+ll_round(heat*3),ink);
        dot(tx+(ex-tx)*p,ty+15+(ey-ty-15)*p,3,mSignal%a);
        const S32 inset=width<100?27:37;
        const S32 caption=x+inset;
        const S32 available=b.mRight-caption;
        const F32 scale=available>=106?1.35f:available>=82?1.13f:1.f;
        const bool detail=available>=78 && b.getHeight()>=62;
        const auto matte=centered(x+width/2,y,width,detail?55:33);
        AurexaProfileDraw::rounded(matte,7,night%.86f,night%.86f);
        if(mButton[i]->hasFocus())gl_rect_2d(b,mSignal,false);
        breach(i,x,y,tight?29.f:36.f,heat);
        textAt(names[i],caption,y+(detail?8:0),available,hot(i)||mPage==i?mSignal:ink,scale,true);
        if(detail)
        {
            std::string sub;
            switch(i)
            {
                case Inventory: sub="4 folders"; break;
                case Looks: sub=!mOutfits.empty() && mOutfits.front().id==mWorn?
                    mOutfits.front().name:std::to_string(mOutfits.size())+" saved"; break;
                case WorldMap: sub="World map"; break;
                case Places: sub=std::to_string(mPlaces.size())+" saved"; break;
                case People: sub=std::to_string(mFriends.size())+" online"; break;
                default: sub=mUnread?std::to_string(mUnread)+" unread":"Conversations";break;
            }
            textAt(sub,caption,y-13,available,soft,.96f);
        }
        if(i==Chat && mUnread)
        {
            dot(F32(x+21),F32(y+21),21,rgb(0xffaf68));
            textAt(mUnread>9?"9+":std::to_string(mUnread),x+21,y+21,21,night,.9f,true,true);
        }
    }
    if(sheet())return;

    const S32 mid=mW/2;
    const S32 maxWidth=ll_round(mW*.34f);
    const S32 nameY=ll_round(.305f*mH);
    for(S32 j=0;j<5;++j)
        AurexaProfileDraw::ellipse(centered(mid,nameY-19,maxWidth+40-j*14,ll_round(mH*.22f)-j*6),night%.31f);
    textAt(mRegion,mid,nameY,maxWidth,ink,tight?1.55f:2.35f,true,true);
    textAt(mParcel,mid,nameY-(tight?23:35),maxWidth-16,soft,1.f,false,true);
    button(Enter,"Enter world",20,true);

    const S32 bx=mBox[Account].mLeft+24,by=cy(Account);
    dot(F32(bx),F32(by),46,night);
    ring(F32(bx),F32(by),22,22,hot(Account)?mSignal:rule);
    mIcons.at(26,F32(bx),F32(by),21,mSignal);
    dot(F32(bx+16),F32(by-15),8,mSignal);
    textAt(mName,bx+34,by+9,117,ink,1.f,true);
    textAt(mBalance,bx+34,by-10,117,mSignal);
    for(S32 id:{Find,Options})
    {
        const S32 left=mBox[id].mLeft+12;
        if(hot(id))Style::plate(mBox[id],rule,rgb(0x0e251b),1.f);
        mIcons.at(id==Find?6:7,F32(left+9),F32(cy(id)),20,mSignal);
        textAt(id==Find?"Commands":names[id],left+27,cy(id),id==Find?86:70,ink,1.f,true);
    }
    textAt("/",mBox[Find].mRight-12,cy(Find),14,soft,1.f,true,true);
    if(mMotion && mTime-mSummon<.28f)
        gl_rect_2d(getLocalRect(),night%(1.f-ease((mTime-mSummon)/.28f)));
}

void Hud::fanPaint()
{
    const F32 fade=mMotion?ease((mTime-mOpen)/.165f):1.f;
    gl_rect_2d(getLocalRect(),night%(.78f*fade));
    rain(.32f*fade,true);
    for(S32 i=0;i<destinations;++i)
    {
        const bool chosen=i==mPick;
        const F32 heat=mHeat[i];
        const S32 x=cx(i),y=cy(i);
        const S32 ex=mAimX+ll_round((x-mAimX)*fade),ey=mAimY+ll_round((y-mAimY)*fade);
        line(mAimX,mAimY,ex,ey,mSignal%(chosen?.96f:.34f));
        if(chosen)
        {
            line(mAimX+1,mAimY,ex+1,ey,ink%.68f);
            for(S32 r=0;r<7;++r)dot(F32(x),F32(y),170-r*19,mSignal%(.052f*heat));
            const F32 pulse=std::fmod(mTime*1.65f,1.f);
            dot(F32(mAimX)+(ex-mAimX)*pulse,F32(mAimY)+(ey-mAimY)*pulse,6,ink);
        }
        // A projection expands from the contact point. Labels and hit
        // regions remain at their destination throughout the animation.
        const F32 spread=.62f+.38f*fade;
        breach(i,mAimX+ll_round((x-mAimX)*spread),mAimY+ll_round((y-mAimY)*spread)+9,
               32.f*(.64f+.36f*fade),heat);
        const auto caption=centered(x,y-26,84,26);
        AeloNativePremium::Isoline::plate(caption,13.f,chosen?mSignal:rule,chosen?mSignal:night);
        textAt(names[i],x,y-26,84,chosen?night:ink,1.f,true,true);
    }
    const F32 ax=F32(mAimX),ay=F32(mAimY);
    dot(ax,ay,48,night);
    ring(ax,ay,23,23,rule);
    ring(ax,ay,23,23,mSignal,.26f);
    ring(ax,ay,-23,-23,mSignal,.26f);
    dot(ax,ay,10,mSignal);
    const auto hintBox=centered(mAimX,mAimY-48,174,32);
    AeloNativePremium::Isoline::plate(hintBox,7.f,mPick!=none?mSignal:rule,editor);
    if(mPick==none)textAt("Slide to a tool",mAimX,mAimY-48,158,ink,1.f,true,true);
    else
    {
        mIcons.at(20,mAimX-71.f,mAimY-48.f,16,mSignal);
        callPaint(mPick,mAimX-55,mAimY-48,136);
        textAt("Release to open",mAimX,mAimY+41,153,ink,1.f,true,true);
    }
}

// The logo stays aligned to the editor grid during its scan-line split.

void Hud::signaturePaint()
{
    const auto& b=mBox[Home];
    const F32 heat=mHeat[Home];
    const F32 phase=mMotion?std::fmod(mTime+.35f,7.6f):1.f;
    const F32 split=mMotion?llmax(unit(1.f-phase/.24f),std::sin(heat*F_PI)):0.f;
    const S32 mid=cy(Home);
    const F32 w=b.getWidth()>100?79.f:55.f;
    const F32 x=b.mLeft+b.getWidth()*.45f,y=F32(mid);
    const F32 pulse=mMotion?.72f+.28f*std::sin(4.f*mTime):1.f;
    const S32 caret=ll_round(x+w*.5f)+5;
    gl_rect_2d(LLRect(caret,mid+6,caret+4,mid-7),mSignal%pulse);
    // Displace two narrow scans. The rest of the wordmark remains in register.
    mLogo.batch([&](auto quad)
    {
        if(split<.02f){quad(0,x,y,w,w*.25f,ink);return;}
        const F32 shift=split*7.f;
        quad(0,x,y,w,w*.25f,ink,0.f,.23f);
        quad(0,x-shift,y,w,w*.25f,mSignal,.23f,.39f);
        quad(0,x,y,w,w*.25f,ink,.39f,.65f);
        quad(0,x+shift,y,w,w*.25f,rgb(0xa7eeff),.65f,.79f);
        quad(0,x,y,w,w*.25f,ink,.79f,1.f);
    });
}

void Hud::worldIcon(S32 id,S32 icon,S32 x,S32 y,const LLColor4& color)
{
    // Give the hovered glyph depth. The rift swells behind it, the displaced
    // scan lines land first, then the solid glyph settles above the surface.
    const bool opening=sheet() && id==mPage;
    const F32 heat=opening?1.f-ease((mTime-mClick)/.38f):mHeat[id];
    const F32 kick=mMotion?std::sin(F_PI*heat):0.f;
    const bool sidebar=!opening && x<rail() && y>statusHeight && y<mH-titleHeight;
    const F32 strength=mMotion?unit(.75f*heat+.57f*kick)*(sidebar?kick:1.f):0.f;
    const F32 direction=opening?.35f:y>mH/2?-1.f:1.f;
    const F32 px=F32(x)+(sidebar?-6.f*kick:0.f);
    const F32 py=y+direction*(sidebar?3.f*kick:8.f*strength+10.f*kick);
    const F32 size=18.f+5.f*strength+3.f*kick;
    if(strength>.02f)
    {
        const F32 age=std::fmod(mTime+.17f*id,3.2f)*20.f;
        const S32 frame=S32(age)%64;
        const F32 side=size*3.1f;
        const F32 blend=age-std::floor(age);
        mRift.batch([&](auto quad)
        {
            quad(frame,px,py,side,side,LLColor4::white%(strength*(1.f-blend*blend)));
            quad((frame+1)%64,px,py,side,side,LLColor4::white%(strength*blend));
        });
        // A short burst of code travels across the edge toward the world.
        mGlyph.batch([&](auto quad)
        {
            for(S32 j=0;j<8;++j)
            {
                const F32 f=std::fmod(mTime*1.38f+.381f*j,1.f);
                const F32 vx=(j%2?1.f:-1.f)*(8.f+F32(j%3)*4.f+6.f*f);
                const F32 vy=direction*(10.f+f*(18.f+13.f*kick));
                const F32 tx=sidebar?px+vx*.88f:px+vx;
                const F32 ty=sidebar?py+(j%2?-1.f:1.f)*(9.f+16.f*f):py+vy;
                quad((j*11+id+S32(mTime*9.f))%56,tx,ty,11,11,
                     (j%3?mSignal:ink)%(strength*(1.f-f)));
            }
        });
    }
    mIcons.batch([&](auto quad)
    {
        if(kick>.07f)
        {
            quad(icon,px-7.f*kick,py,size,size,rgb(0x75eaff)%kick,.18f,.41f);
            quad(icon,px+8.f*kick,py,size,size,rgb(0xff89bd)%kick,.56f,.75f);
        }
        if(strength>.02f)quad(icon,px,py-1.f,size+2.f,size+2.f,night%strength);
        quad(icon,px,py,size,size,!opening && hot(id)?ink:color);
    });
}

void Hud::wave(S32 x,S32 y,F32 heat)
{
    // A short oscilloscope trace lives in the terminal key.
    constexpr S32 samples=40;
    static const auto envelope=[]{
        std::array<F32,samples+1> result{};
        for(S32 j=0;j<=samples;++j)result[j]=std::sin(F_PI*j/samples);
        return result;
    }();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(S32 side:{-1,1})
    {
        for(S32 i=0;i<7;++i)
        {
            const F32 phase=mTime*1.4f+.24f*i+side*.5f;
            const F32 amp=8.f+3.5f*std::sin(i*.33f+mTime*.93f)+heat*3.f;
            const auto color=mSignal%(i==2?.96f:.19f+.12f*heat);
            gGL.color4fv(color.mV);
            gGL.begin(LLRender::LINE_STRIP);
            for(S32 j=0;j<=samples;++j)
            {
                const F32 u=F32(j)/samples;
                const F32 v=.68f*std::sin(u*7.f-phase)+.32f*std::sin(u*11.f+mTime+i*.1f);
                gGL.vertex2f(x+side*u*25.f,y+envelope[j]*(amp*v+(i-3)*1.24f));
            }
            gGL.end();
        }
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// The lower pane is a live readout. The skyline uses a cover crop, so short
// windows lose sky instead of compressing the buildings.
void Hud::inspectorPaint(S32 top)
{
    const S32 w=rail();
    const auto& frame=mBox[Skyline];
    const S32 sky=frame.getHeight();
    if(sky>=minSky)
    {
        const F32 heat=mHeat[Skyline];
        if(const auto image=mGrid.art.get())
        {
            auto uv=image->getClipRegion();
            const F32 ratio=F32(w)/(2.f*sky);
            if(ratio<1.f)
            {
                const F32 trim=uv.getWidth()*(1.f-ratio)*.5f;
                uv.mLeft+=trim;
                uv.mRight-=trim;
            }
            else
            {
                const F32 trim=uv.getHeight()*(1.f-1.f/ratio);
                uv.mTop-=.7f*trim;
                uv.mBottom+=.3f*trim;
            }
            AurexaProfileDraw::rounded(frame,1.f,LLColor4::white,LLColor4::white,image->getImage().get(),uv);
            AurexaProfileDraw::rounded(frame,1.f,editor,editor%.04f);
        }
        mGlyph.batch([&](auto quad)
        {
            for(S32 i=0;i<13;++i)
            {
                const F32 t=std::fmod(.618f*i+mTime*(.19f+.025f*(i%4)),1.f);
                for(S32 j=0;j<5;++j)
                {
                    const F32 v=t-.051f*j;
                    if(v<0.f)continue;
                    const F32 alpha=std::sin(F_PI*v)*(j?.28f:.72f);
                    quad((i*7+j*3+S32(mTime*4.f))%56,12.f+i*(w-24.f)/12.f,
                        statusHeight+sky-6.f-v*(sky-12.f),10.f,10.f,mSignal%alpha);
                }
            }
        });
        const S32 base=statusHeight+23;
        if(sky>=82)
        {
            // A pair of lights follows the isometric streets into the city.
            for(S32 sign:{-1,1})
            {
                const F32 t=std::fmod(mTime*.41f+(sign>0?.52f:0.f),1.f);
                const F32 x=.5f*w+sign*(1.f-t)*(.5f*w-10.f);
                const F32 y=statusHeight+sky*(.19f+.27f*t);
                const auto color=mSignal%std::sin(F_PI*t);
                line(ll_round(x),ll_round(y),ll_round(x+sign*9.f),ll_round(y-4.f),color);
                dot(x,y,3,color);
            }
        }
        const auto tag=centered(w/2,base,136,28);
        AeloNativePremium::Isoline::plate(tag,6.f,hot(Skyline)?mSignal:rule,night%.91f);
        mono("run",tag.mLeft+12,base,30,keyword);
        mono("city()",tag.mLeft+45,base,54,ink);
        mIcons.at(20,tag.mRight-17.f+heat*2.f,F32(base),16,mSignal);
    }
    if(top-statusHeight<inspectorHeight+minSky)return;
    line(0,top,w,top,seam);
    mono("{ }",16,top-21,30,literal);
    mono("scene.json",49,top-21,w-83,ink);
    const F32 ping=mMotion?std::fmod(mTime*.64f,1.f):0.f;
    if(mMotion)ring(w-21.f,top-21.f,4.f+6.f*ping,4.f+6.f*ping,mSignal%(.58f*(1.f-ping)));
    dot(w-21.f,top-21.f,6,mSignal);
    const S32 first=top-51;
    for(S32 i=0;i<5;++i)mono(std::to_string(i+1),16,first-i*20,18,comment%.8f);
    line(34,first+7,34,first-87,seam);
    mono("{",45,first,12,literal);
    mono("\"code\":",59,first-20,75,fieldInk);
    mono(mCode?"true,":"false,",132,first-20,w-137,keyword);
    mono("\"fps\":",59,first-40,75,fieldInk);
    mono(mFps.empty()?"null,":mFps+",",132,first-40,w-137,literal);
    mono("\"unread\":",59,first-60,75,fieldInk);
    mono(std::to_string(mUnread),132,first-60,w-137,literal);
    mono("}",45,first-80,12,literal);
    // Spare height becomes a sampling graph. Zero means a missing reading,
    // so the line starts at the first measured frame rate.
    const S32 space=top-inspectorHeight-frame.mTop;
    if(space<76)return;
    const S32 height=llmin(space-34,98);
    const S32 bottom=top-inspectorHeight-23-height;
    const F32 peak=llmax(60.f,*std::max_element(mFrames.begin(),mFrames.end()));
    mono("// frame rate",16,top-inspectorHeight-3,w-32,comment);
    for(S32 i=0;i<4;++i)
        line(16,bottom+height*i/3,w-16,bottom+height*i/3,seam%.72f);
    const S32 count=S32(mFrames.size());
    S32 lastX=0,lastY=0;
    for(S32 i=0;i<count;++i)
    {
        const S32 x=16+i*(w-32)/(count-1);
        const S32 y=bottom+ll_round(mFrames[i]*height/peak);
        if(mFrames[i]>0.f)
        {
            if(i && mFrames[i-1]>0.f)line(lastX,lastY,x,y,mSignal);
            if(i==count-1)dot(F32(x),F32(y),5,mSignal);
        }
        lastX=x;
        lastY=y;
    }
}

void Hud::explorerPaint()
{
    const S32 w=rail(),top=mH-titleHeight;
    const bool wide=wideExplorer();
    gl_rect_2d(LLRect(0,top,w,statusHeight),editor);
    if(wide)
    {
        mono("~/",16,top-23,24,mSignal);
        mono("workspace",36,top-23,w-50,ink);
        inspectorPaint(mBox[Chat].mBottom-15);
    }
    line(w-1,statusHeight,w-1,top,seam);
    for(S32 id:explorerRows)
    {
        const auto& b=mBox[id];
        const S32 y=cy(id);
        if(wide && (id==Inventory || id==WorldMap || id==People))
        {
            const char* group=id==Inventory?"ASSETS":id==WorldMap?"WORLD":"SOCIAL";
            mono("//",16,y+33,22,comment);
            textAt(group,40,y+33,w-52,comment,.92f,true);
            line(97,y+33,w-17,y+33,seam);
            const S32 bottom=cy(id==Inventory?ScriptsFolder:id==WorldMap?Places:Chat);
            line(17,y+10,17,bottom,seam);
        }
        const bool selected=(sheet() && mPage==id) || mPending==id;
        const bool active=selected || hot(id);
        const auto tint=id==Inventory || id==WorldMap?fieldInk:id==ScriptsFolder || id==Places?
            literal:id==Looks || id==People?keyword:mSignal;
        const F32 heat=selected?1.f:mHeat[id];
        if(heat>.01f)
        {
            const auto fill=Style::mix(editor,tint,.14f*heat);
            AurexaProfileDraw::rounded(b,6.f,fill,fill);
            gl_rect_2d(LLRect(b.mLeft,y+10,b.mLeft+2,y-10),tint%heat);
            if(mPending==id)
            {
                const S32 x=b.mLeft+5+ll_round((b.getWidth()-10)*typed());
                gl_rect_2d(b.mLeft+5,b.mBottom+2,x,b.mBottom+1,tint%.75f);
            }
        }
        if(wide)line(17,y,25,y,active?tint:seam);
        worldIcon(id,glyph(id),wide?40:w/2,y,tint);
        if(wide)
        {
            textAt(names[id],60,y,w-119,active?ink:rgb(0xd5dce5),1.1f,active);
            if(id==ScriptsFolder)mono(".lsl",w-55,y,44,comment);
            else if(active && !(id==Chat && mUnread>0))mIcons.at(8,w-23.f,F32(y),16.f,tint);
        }
        if(id==Chat && mUnread>0)
        {
            if(wide)
            {
                const auto badge=centered(w-27,y,28,20);
                AurexaProfileDraw::rounded(badge,6.f,mSignal,mSignal);
                textAt(mUnread>99?"99+":std::to_string(mUnread),w-27,y,26,night,.92f,true,true);
            }
            else dot(w-13.f,y+8.f,6,mSignal);
        }
    }
}

// Reveal the same local command that the palette can complete and run.
// Measure each token with the viewer's active font, including UI scaling.
void Hud::callPaint(S32 id,S32 x,S32 y,S32 width,F32 reveal,F32 alpha)
{
    const std::string call=commandText(id);
    if(call.empty() || width<24)return;
    const auto* font=LLFontGL::scaledWindowFont(LLFontGL::getFontMonospace(),1.25f);
    const S32 length=S32(call.size()),shown=ll_round(unit(reveal)*length);
    const S32 edge=x+width;
    const auto token=[&](S32 start,S32 stop,const LLColor4& tint)
    {
        const S32 count=llmin(stop,shown)-start;
        if(count<=0 || x>=edge)return;
        const auto part=call.substr(start,count);
        mono(part,x,y,edge-x,tint%alpha);
        x+=font->getWidth(part);
    };
    token(0,5,keyword);
    token(5,length-2,mSignal);
    token(length-2,length,literal);
    if(shown<length && x+3<edge)gl_rect_2d(x+1,y+6,x+3,y-6,ink%alpha);
}

void Hud::editorTabs()
{
    const auto& scene=mBox[Scene];
    if(!scene.getWidth())return;
    const S32 y=cy(Scene);
    const bool current=!sheet() || mPage==Find;
    gl_rect_2d(scene,hot(Scene)?rgb(0x242c33):current?tab:editor);
    if(current)gl_rect_2d(LLRect(scene.mLeft,mH,scene.mRight,mH-2),mSignal);
    mono("</>",scene.mLeft+13,y,30,mSignal);
    mono("world.scene",scene.mLeft+43,y,90,current?ink:comment);
    dot(scene.mRight-14.f,F32(y),6,mSignal);
    for(S32 id:{Recent0,Recent1})
    {
        const auto& b=mBox[id];
        if(!b.getWidth())continue;
        const S32 tool=mRecent[id-Recent0];
        if(tool==none)continue;
        const bool selected=mPage==tool;
        const F32 active=selected?1.f:mHeat[id];
        gl_rect_2d(b,Style::mix(editor,tab,active));
        line(b.mLeft,b.mBottom,b.mLeft,mH,seam);
        if(selected)
        {
            const F32 t=mMotion?ease((mTime-mClick)/.24f):1.f;
            gl_rect_2d(b.mLeft,mH,b.mLeft+ll_round(t*b.getWidth()),mH-2,keyword);
        }
        mIcons.at(glyph(tool),b.mLeft+19.f,F32(y),17,selected?keyword:fieldInk);
        textAt(names[tool],b.mLeft+35,y,b.getWidth()-41,hot(id)||selected?ink:comment,1.02f,selected);
    }
}

// Each row has a fixed hit target. Paint its projection into the world only
// after a short dwell, so moving down the explorer does not flash seven calls.
void Hud::peekPaint()
{
    if(mPeek==none || hasPanel() || mFan)return;
    const S32 id=mPeek;
    const F32 dt=mTime-mPeekAt-.075f;
    if(mMotion && dt<=0.f)return;
    const F32 alpha=mExitAt<0.f?1.f:1.f-unit((mTime-mExitAt)/.115f);
    const F32 t=mMotion?ease(dt/.215f):1.f;
    const F32 kick=mMotion?std::sin(F_PI*unit(dt/.26f)):0.f;
    const S32 x=rail(),y=cy(id);
    const S32 distance=ll_round(30.f*t+9.f*kick);
    const S32 px=x+distance;
    const S32 cardWidth=178;
    const LLRect face(px+2,y+17,px+cardWidth,y-17);
    const F32 opacity=t*alpha;
    AeloNativePremium::Isoline::plate(face,7.f,Style::mix(seam,mSignal,.35f)%opacity,editor%opacity);
    callPaint(id,px+22,y,cardWidth-26,mMotion?unit((dt-.045f)/.27f):1.f,opacity);
    // A ribbon of torn scan lines crosses the panel seam. The projected
    // icon leaves a short chromatic trail, then locks onto the code prompt.
    if(mMotion)
    {
        for(S32 j=0;j<7;++j)
        {
            const S32 row=y-13+4*j;
            const F32 beat=.5f+.5f*std::sin(j*8.7f+mTime*22.f);
            const S32 span=ll_round(t*(6.f+beat*(9.f+14.f*kick)));
            gl_rect_2d(x-span,row+2,x+span,row,(j%2?fieldInk:mSignal)%(opacity*(.12f+.48f*kick)));
        }
        const S32 frame=S32(std::fmod(mTime+.17f*id,3.2f)*20.f)%64;
        mRift.at(frame,F32(px),F32(y),78.f+24.f*kick,LLColor4::white%opacity);
        mGlyph.batch([&](auto quad)
        {
            for(S32 i=0;i<9;++i)
            {
                const F32 u=std::fmod(.37f*i+mTime*1.2f,1.f);
                const F32 tx=x+5.f+(17.f+11.f*(i%4))*u;
                const F32 ty=y+(i%2?-1.f:1.f)*(16.f+(22.f+11.f*kick)*u);
                quad((id+i*9+S32(mTime*8.f))%56,tx,ty,10,10,
                    (i%3?mSignal:keyword)%(opacity*(1.f-u)));
            }
        });
    }
    dot(F32(px),F32(y),32,night%opacity);
    const F32 size=21.f+kick*6.f;
    mIcons.batch([&](auto quad)
    {
        if(kick>.04f)
        {
            quad(glyph(id),px-10.f*kick,F32(y),size,size,fieldInk%(kick*alpha),.22f,.46f);
            quad(glyph(id),px+8.f*kick,F32(y),size,size,rgb(0xff89bd)%(kick*alpha),.58f,.79f);
        }
        quad(glyph(id),F32(px),F32(y),size,size,ink%opacity);
    });
}

// Fold the command into the status line. Collapsed rails and the city get a
// temporary prompt above the footer, leaving the location and chat hits intact.
void Hud::terminalEcho()
{
    const bool inlinePrompt=!mCity && mBox[Tools].getWidth()>=208;
    const S32 width=inlinePrompt?mBox[Tools].getWidth():llmin(228,mW-16);
    const S32 left=inlinePrompt?0:mCity?(mW-width)/2:8;
    const S32 row=inlinePrompt?statusHeight/2:mCity?24:statusHeight+24;
    if(width<96 || (sheet() && !dockedPanel() && mPanel.mBottom<row+19))return;
    const bool typing=mPending!=none;
    const F32 reveal=typed();
    const F32 fade=typing?1.f:unit((.74f-F32(mNow-mLaunchedAt))/.14f);
    const auto face=Style::mix(editor,mSignal,.12f);
    const LLRect strip(left,row+18,left+width,row-18);
    if(inlinePrompt)gl_rect_2d(strip,face%fade);
    else AeloNativePremium::Isoline::plate(strip,7.f,mSignal%(.55f*fade),face%fade);
    const S32 x=left+21,end=strip.mRight-16;
    AurexaProfileDraw::rounded(centered(x,row,28,22),5.f,mSignal%fade,mSignal%fade);
    mono(">_",x-8,row,21,night%fade);
    callPaint(mEcho,left+44,row,width-68,reveal,fade);
    gl_rect_2d(left+7,row+17,left+7+ll_round((width-14)*reveal),row+16,mSignal%fade);
    if(!typing)
    {
        line(end-5,row,end-2,row-3,mSignal%fade);
        line(end-2,row-3,end+4,row+4,mSignal%fade);
    }
}

void Hud::terminalPaint()
{
    const S32 row=cy(Tools);
    const auto& b=mBox[Tools];
    const F32 heat=mHeat[Tools];
    const auto tint=Style::mix(editor,mSignal,.12f+.08f*heat);
    gl_rect_2d(b,tint);
    gl_rect_2d(0,b.mTop,b.mRight,b.mTop-1,mSignal%.45f);
    const S32 x=b.getWidth()==52?26:21;
    const auto key=centered(x,row,28,22);
    AurexaProfileDraw::rounded(key,5.f,mSignal,mSignal);
    mono(">_",x-8,row,21,night);
    if(b.getWidth()>52)
    {
        textAt(mHold?"Hold & slide":"Commands",44,row,100,hot(Tools)?mSignal:ink,1.03f,true);
        if(b.getWidth()>175 && mHold)wave(b.mRight-37,row,hudPress()?1.f:heat);
        else mono("/",b.mRight-18,row,14,mSignal);
    }
    if(mEcho==none && hot(Tools) && !sheet() && mPress==Press::Idle)
    {
        const S32 wide=mHold?262:170;
        AeloNativePremium::Isoline::plate(LLRect(8,76,wide,42),6.f,seam,editor);
        textAt(mHold?"Click for commands or hold for tools":"Click for commands",20,59,wide-30,ink);
    }
}

void Hud::worldPaint()
{
    const S32 y=cy(Home),top=mH-titleHeight;
    const auto& find=mBox[Find];
    const auto& code=mBox[Code];
    gl_rect_2d(LLRect(0,mH,mW,top),editor);
    line(0,top,mW,top,seam);
    signaturePaint();
    if(mBox[ToggleExplorer].getWidth()>0)
    {
        const S32 x=cx(ToggleExplorer);
        const auto color=hot(ToggleExplorer)?mSignal:comment;
        AeloNativePremium::Isoline::plate(centered(x,y,18,16),3.f,color,editor);
        line(x-3,y-7,x-3,y+7,color);
        if(wideExplorer())gl_rect_2d(LLRect(x-7,y+6,x-4,y-6),color);
    }
    editorTabs();
    AeloNativePremium::Isoline::plate(find,8.f,hot(Find)?mSignal:seam,tab);
    if(find.getWidth()<158)worldIcon(Find,6,cx(Find),y,ink);
    else
    {
        mono(">_",find.mLeft+13,y,25,mSignal);
        textAt(find.getWidth()>=266?"Search or type open.inventory()":"Commands",
            find.mLeft+40,y,find.getWidth()-80,hot(Find)?ink:comment,1.06f);
        const S32 x=find.mRight-18;
        AeloNativePremium::Isoline::plate(centered(x,y,21,21),4.f,rgb(0x414a57),editor);
        textAt("/",x,y,18,ink,1.f,false,true);
    }
    const auto fill=Style::mix(tab,mSignal,mCode?.18f:.065f*mHeat[Code]);
    AeloNativePremium::Isoline::plate(code,8.f,mCode?mSignal:seam,fill);
    worldIcon(Code,10,code.mLeft+20,y,mSignal);
    if(code.getWidth()>50)textAt(mCode?"World view":"Code view",code.mLeft+39,y,86,ink,1.f,true);
    worldIcon(Options,7,cx(Options),y,ink);
    dot(F32(cx(Account)),F32(y),34,tab);
    worldIcon(Account,26,cx(Account),y,ink);
    dot(cx(Account)+12.f,y-11.f,9,editor);
    dot(cx(Account)+12.f,y-11.f,6,mSignal);
    explorerPaint();

    // The terminal and its gesture share one target.
    const S32 row=statusHeight/2;
    gl_rect_2d(LLRect(0,statusHeight,mW,0),editor);
    line(0,statusHeight,mW,statusHeight,seam);
    terminalPaint();
    const auto& place=mBox[Location];
    const S32 start=place.mLeft+18;
    const auto forward=LLViewerCamera::getInstance()->getAtAxis();
    const F32 angle=std::atan2(forward.mV[0],forward.mV[1]);
    constexpr const char* bearings[]={"N","NE","E","SE","S","SW","W","NW"};
    const S32 direction=(ll_round(angle*8.f/F_TWO_PI)+8)%8;
    const F32 u=std::sin(angle),v=std::cos(angle);
    const auto point=[&](F32 a,F32 b){gGL.vertex2f(start+v*a+u*b,row-u*a+v*b);};
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(mSignal.mV);
    gGL.begin(LLRender::TRIANGLES);
    for(S32 side:{-1,1})
    {
        point(0,8);point(side*5.f,-6);point(0,-3);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    mono(bearings[direction],start+14,row,25,comment);
    textAt(place.getWidth()>265 && !mParcel.empty()?mRegion+"  /  "+mParcel:mRegion,
        start+44,row,place.getWidth()-69,hot(Location)?mSignal:ink,1.03f);
    peekPaint();
    if(mW>=760)mono(mClock,mW-216,row,118,comment);
    if(mW>=960 && !mFps.empty())
    {
        mIcons.at(24,mW-303.f,F32(row),18.f,mSignal);
        mono(mFps+" FPS",mW-286,row,68,ink);
    }
    line(mW-92,row-9,mW-92,row+9,seam);
    worldIcon(Messages,5,mW-70,row,mSignal);
    textAt(mUnread>0?(mUnread>99?"99+":std::to_string(mUnread)):"Chat",mW-51,row,47,
        hot(Messages)?mSignal:ink,1.f,true);
    if(mPress!=Press::Idle)
    {
        const F32 progress=unit(F32(mPressTimer.getElapsedTimeF32())/holdSeconds);
        const F32 px=F32(mStartX),py=F32(mStartY);
        ring(px,py,14,14,night);
        ring(px,py,13,13,mSignal,progress);
        ring(px,py,12,12,mSignal,progress);
    }
}
