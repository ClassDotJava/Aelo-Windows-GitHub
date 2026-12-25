// SPDX-License-Identifier: LGPL-2.1-only
// How FREQUENCY is drawn: glass, light and strings, all of it moved by the song.

// ---------------------------------------------------------------- shared shapes
void Hud::glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone)
{
    const Spot p=mPen.at(x,y);
    const S32 d=llmax(9,ll_round(size*mPen.size()));
    if(mPen.faded()*tone.mV[3]>.01f)AeloRPDraw::icon(sign,centered(ll_round(p.x),ll_round(p.y),d,d),tone%(tone.mV[3]*mPen.faded()));
    mPen.again();
}
// Two threads of light that wind round each other.
void Hud::twist(F32 x0,F32 y0,F32 x1,F32 y1,F32 turns,F32 wide,const LLColor4& tone,F32 phase)
{
    const F32 l=llmax(1.f,apart(x0,y0,x1,y1)),ux=(x1-x0)/l,uy=(y1-y0)/l;
    for(S32 s=0;s<2;++s)
    {
        const auto at=[&](S32 j)
        {
            const F32 u=j/26.f,k=std::sin(u*F_PI*turns+phase+s*F_PI)*wide*std::sin(unit(1.06f*u)*F_PI_BY_TWO)*(1.f-.5f*u);
            return Spot{x0+ux*l*u-uy*k,y0+uy*l*u+ux*k};
        };
        mPen.stroke(27,at,5.f,tone%.21f);
        mPen.stroke(27,at,1.5f,tone%.95f);
    }
}
void Hud::badge(S32 count,F32 x,F32 y,F32 r)
{
    if(count<1)return;
    const F32 come=mMotion?1.f+.9f*std::exp(-7.f*mBadge)*std::cos(16.f*mBadge):1.f;
    const std::string words=count>99?std::string("99+"):std::to_string(count);
    const F32 wide=llmax(2.f*r,mPen.measure(words,1.3f*r)+1.1f*r);
    Hold hold(mPen);
    mPen.translate(x,y);mPen.scale(come);
    mPen.round(-.5f*wide,-r,wide,2.f*r,r,rose);
    mPen.text(words,0.f,0.f,1.3f*r,LLColor4::white,LLFontGL::HCENTER);
}
void Hud::window(F32 x,F32 y,F32 w,F32 h,const std::string& title,Mark mark,const LLColor4& tone,F32 level,bool line)
{
    mPen.shade(x+.5f*w,y+.5f*h+10.f,.66f*w,.62f*h,rgb(0x04041e),.62f);
    mPen.nine(Art::Panel,x-4.f,y-6.f,w+8.f,h+10.f,{.119f,.119f,.181f,.141f},{28.f,28.f,36.f,28.f});
    mPen.light(true);
    mPen.glow(x+.2f*w,y+20.f,.6f*w,tone,.10f+.10f*mBeat);
    if(line)mPen.stroke(61,[&](S32 i){const F32 a=(w-44.f)*i/60.f;return Spot{x+22.f+a,y+49.f+std::sin(.05f*a-4.f*mT)*(1.2f+7.f*level)*std::sin(F_PI*i/60.f)};},1.5f,tone%.9f);
    mPen.light(false);
    mPen.icon(mark,x+34.f,y+27.f,.95f,tone);
    mPen.text(title,x+54.f,y+28.f,17.f,ink,LLFontGL::LEFT,true,w-110.f);
}

// ---------------------------------------------------------------- the strings
void Hud::drawStrings()
{
    if(!roomy())return;
    const F32 end=desk().x+30.f;
    static std::array<F32,96> ys;
    mPen.save();
    for(S32 i=0;i<8;++i)
    {
        const auto& l=mLeaf[i];
        if(!l.in)continue;
        const F32 from=tip(i).x,on=(l.on?1.f:.25f)*ramp(-90.f,-20.f,l.out.x),heat=l.heat.x+(mSolo==i?.5f:0.f);
        const S32 n=llclamp(S32((end-from)/15.f)+1,8,S32(ys.size()));
        const auto x=[&](S32 j){return from+(end-from)*j/(n-1);};
        for(S32 j=0;j<n;++j)ys[j]=along(i,x(j));
        mPen.light(true);
        mPen.stroke((n+1)/2,[&](S32 j){const S32 q=llmin(2*j,n-1);return Spot{x(q),ys[q]};},9.f,hues[i]%((.07f+.16f*l.level+.16f*heat)*on));
        mPen.stroke(n,[&](S32 j){return Spot{x(j),ys[j]};},1.35f+.9f*heat,hues[i]%unit((.46f+.5f*l.level+.4f*heat)*on));
        mPen.stroke(n,[&](S32 j){return Spot{x(j),ys[j]+std::sin(.05f*x(j)+3.f*mT+i)*(1.f+7.f*l.level)};},.8f,hues[i]%(.22f*on));
        // Something always runs along them, towards the mixer.
        const F32 u=fraction(.42f*mT+.137f*i),at=mixed(from+30.f,end,u);
        if(mMotion)mPen.glow(at,along(i,at),12.f,hues[i],(.5f+l.level)*std::sin(u*F_PI)*on);
    }
    mPen.restore();
}

// ---------------------------------------------------------------- the wheel
void Hud::drawWheel()
{
    const Spot c=wheel();
    const F32 born=mMotion?ramp(0.f,.9f,mAge):1.f;
    Hold hold(mPen);
    mPen.translate(c.x+any(-4.f,4.f)*mShake,c.y+any(-4.f,4.f)*mShake);
    mPen.glow(0.f,0.f,1.35f*reach,rgb(0x3c46be),.30f*born);
    for(S32 i=0;i<8;++i)
    {
        const auto& l=mLeaf[i];
        if(!l.in)continue;
        const auto& b=Art::SEAT[i];
        const F32 a=angle(i),out=l.out.x+(l.on?7.f*l.level:0.f)-9.f*mWind,w=b[2]*reach,h=b[3]*reach,cx=(b[0]+.5f*b[2])*reach,cy=(b[1]+.5f*b[3])*reach;
        const F32 fx=b[4]*reach-cx,fy=b[5]*reach-cy,lit=l.on?unit(.55f*l.level+.55f*l.heat.x):0.f;
        Hold blade(mPen);
        mPen.rotate(.35f*l.tilt.x);
        mPen.translate(std::cos(a)*out+cx,std::sin(a)*out+cy);
        mPen.scale(l.size.x);
        mPen.fade(ramp(-90.f,-20.f,l.out.x));
        mPen.img(*Art::BLADES[i],-.5f*w,-.5f*h,w,h,l.on?1.f:.55f);
        if(lit>.01f)
        {
            mPen.light(true);
            mPen.img(*Art::BLADES[i],-.5f*w,-.5f*h,w,h,lit);
            mPen.glow(fx,fy,64.f,hues[i],.42f*lit);
            mPen.light(false);
        }
        mPen.icon(marks[i],fx,fy,1.18f+.16f*l.heat.x,LLColor4::white%(l.on?1.f:.5f),1.55f);
        if(l.open)mPen.glow(fx,fy+19.f,7.f,hues[i],.95f),mPen.dot(fx,fy+19.f,2.f,LLColor4::white);
        if(i==3)badge(mNews.unread,fx+15.f,fy-13.f,8.5f);
    }
    mPen.fade(born);
    drawRecord();
    drawNeedle();
}
// Its light stands still. What is cut into it goes round.
void Hud::drawRecord()
{
    const F32 r=disc*(1.f-.03f*mWind+.008f*mBeat),hub=.472f*r,heat=mHover[Record].x;
    {
        Hold hold(mPen);
        mPen.rotate(.05f*std::sin(.5f*mSpin)+.4f*mWind);
        mPen.img(Art::Record,-r,-r,2.f*r,2.f*r);
    }
    {
        Hold hold(mPen);
        mPen.light(true);
        static const LLColor4 tones[]={rgb(0x61e6ff),rgb(0x8e96ff),rgb(0xfa96dc)};
        static std::array<Spot,96> ring;
        for(S32 s=0;s<3;++s)
        {
            for(S32 k=0;k<96;++k)
            {
                const F32 a=F_TWO_PI*k/96.f,w=mixed(mLeaf[k/12].level,mLeaf[(k/12+1)%8].level,(k%12)/12.f);
                const F32 q=r*(.735f+.05f*std::sin(5.f*a+2.1f*s+1.7f*mSpin)*(1.f+1.2f*w)+.034f*std::sin(11.f*a-2.f*mSpin+s)*(2.4f*w+.3f)+.05f*mWind*std::sin(40.f*a+30.f*mT));
                ring[k]={std::cos(a+mSpin)*q,std::sin(a+mSpin)*q};
            }
            const auto at=[&](S32 k){return ring[k];};
            mPen.stroke(96,at,5.f,tones[s]%(.16f+.10f*heat),true);
            mPen.stroke(96,at,1.25f,tones[s]%unit(.55f+.3f*mBeat+.25f*heat),true);
        }
    }
    {
        Hold hold(mPen);
        mPen.rotate(.5f*mSpin);
        const F32 half=r*Art::Hub.w/640.f;
        mPen.img(Art::Hub,-half,-half,2.f*half,2.f*half);
    }
    mPen.save();mPen.light(true);
    mPen.glow(0.f,0.f,1.5f*hub,rgb(0x6e96ff),.22f*mBeat+.5f*mWind+.25f*mHover[Hub].x);
    mPen.restore();
    mPen.dot(0.f,0.f,.82f*hub,rgb(0x050818),.55f);
    if(mWind>.06f)
    {
        mPen.ring(0.f,0.f,.74f*hub,4.f,LLColor4::white%.22f);
        mPen.arc(0.f,0.f,.74f*hub,.74f*hub,-F_PI_BY_TWO,F_TWO_PI*unit(mWind)-F_PI_BY_TWO,4.f,LLColor4::white);
        mPen.text(mWind>.97f?"Let go":"Hold",0.f,0.f,17.f,LLColor4::white,LLFontGL::HCENTER);
        return;
    }
    mPen.icon(marks[mChosen],0.f,-12.f,1.45f+.12f*mHover[Hub].x,hues[mChosen],1.6f);
    mPen.text(mChosen==5?"Photos":names[mChosen],0.f,19.f,14.f,ink,LLFontGL::HCENTER,true,.8f*2.f*hub*.82f);
}
void Hud::drawNeedle()
{
    constexpr F32 way=-.455f,far_=250.f;
    // Eight rounds of the song bring it from the edge to the middle.
    const F32 into=Beat::playing()?fraction(Beat::where()/(8.f*TURNED)):running()?fraction(mT/180.f):0.f;
    const F32 px=std::cos(way)*far_,py=std::sin(way)*far_,r=disc*mixed(.93f,.60f,into),tx=std::cos(way+.02f)*r,ty=std::sin(way+.02f)*r;
    const F32 down=std::atan2(ty-py,tx-px)-F_PI_BY_TWO,l=1.12f*apart(px,py,tx,ty),w=l*Art::Needle.w/Art::Needle.h;
    const F32 turn=mixed(down+.75f,down,mNeedle.x)+.004f*mBeat+any(-.02f,.02f)*(mMotion?mWind:0.f);
    const F32 high=1.f-unit(mNeedle.x);
    {
        Hold hold(mPen);
        mPen.translate(px+5.f+6.f*high,py+8.f+9.f*high);mPen.rotate(turn);
        mPen.img(Art::Needle,-.52f*w,-.12f*l,1.04f*w,1.02f*l,.38f-.14f*high,LLColor4::black);
    }
    Hold hold(mPen);
    mPen.translate(px,py);mPen.rotate(turn);
    mPen.img(Art::Needle,-.5f*w,-.12f*l,w,l);
}

// ---------------------------------------------------------------- the dome
void Hud::drawDome()
{
    const F32 k=mDome.x,s=unit(mSky.x);
    if(k<.01f || !roomy())return;
    const Spot o=dome();
    Hold hold(mPen);
    mPen.fade(unit(k));mPen.translate(o.x,o.y+(1.f-k)*150.f);
    constexpr F32 w=326.f,h=112.f,rx=147.f,ry=93.f;
    mPen.img(Art::Dome,-.5f*w,-h,w,h+2.f);
    const auto tone=[&](U32 night,U32 day){return mix(rgb(night),rgb(day),s);};
    const LLColor4 high=tone(0x0c0e34,0x468ca0),middle=tone(0x3a2a78,0xf6ba8c),low=tone(0x9656a0,0xffce78);
    // The sky under the glass follows the roof of it.
    const auto roof=[&](F32 x){return -9.f-ry*std::sqrt(llmax(0.f,1.f-x*x/(rx*rx)));};
    const auto air=[&](F32 y){const F32 v=unit((y+h)/h);return v<.6f?mix(high,middle,v/.6f):mix(middle,low,(v-.6f)/.4f);};
    const auto place=[&](F32 u,F32 v){const F32 x=-rx*std::cos(u*F_PI);return Spot{x,mixed(roof(x),-9.f,v)};};
    mPen.mesh(26,5,place,[&](F32 u,F32 v){return air(place(u,v).y)%.88f;});
    if(s<.98f)for(S32 i=0;i<34;++i)
    {
        const F32 x=-.5f*w+std::fmod(97.3f*i,w),y=-h+std::fmod(53.7f*i,70.f);
        if(std::abs(x)<rx-3.f && y>roof(x)+3.f)mPen.dot(x,y,.9f,LLColor4::white,(1.f-s)*(.45f+.40f*std::sin(2.f*mT+i)));
    }
    static constexpr U32 nights[]={0x463282,0x2c2060,0x16113a},days[]={0xc46e60,0x964a54,0x5c2c42};
    for(S32 j=0;j<3;++j)
    {
        const LLColor4 hill=tone(nights[j],days[j]);
        mPen.mesh(30,1,[&](F32 u,F32 v)
        {
            const F32 x=-rx*std::cos(u*F_PI),a=x+.5f*w,top=-14.f-(2-j)*11.f-std::sin(.024f*a+2.f*j)*7.f-std::sin(.05f*a+j)*3.f;
            return Spot{x,v>.5f?-9.f:llmin(-9.f,llmax(top,roof(x)))};
        },[&](F32,F32){return hill;});
    }
    // Its way over the sky.
    for(S32 i=0;i<=38;++i)
    {
        const F32 a=F_PI*(1.14f+.72f*i/38.f);
        mPen.dot(128.f*std::cos(a),-10.f+74.f*std::sin(a),1.05f,LLColor4::white,.55f);
    }
    const Spot at=sun();
    const F32 x=at.x-o.x,y=at.y-o.y,held=mSlide==Dome?1.f:mHover[Dome].x,r=21.f+3.f*held+1.5f*mBeat,day=ramp(.4f,.6f,s);
    mPen.light(true);
    mPen.glow(x,y,54.f+8.f*held,mix(rgb(0xb0aaff),rgb(0xffc46e),s),.6f);
    mPen.light(false);
    mPen.mid(Art::Moon,x,y,2.f*r,2.f*r,-3.f*mSky.x,1.f-day);
    mPen.mid(Art::Sun,x,y,2.24f*r,2.24f*r,mMotion?.1f*mT:0.f,day);
    const bool mine=Scene::active();
    const std::string words=mAuto?llformat("By itself, %d min",mAuto):!mine?std::string("The sky here"):Scene::custom(s<.5f)?std::string(s>.5f?"Your day sky":"Your night sky"):std::string(s>.5f?"Golden hour":"Midnight");
    mPen.shade(0.f,-24.f,.62f*mPen.measure(words,13.5f)+14.f,15.f,rgb(0x0a0828),.55f);
    mPen.text(words,0.f,-24.f,13.5f,LLColor4::white,LLFontGL::HCENTER);
}

// ---------------------------------------------------------------- the mixer
void Hud::drawDesk()
{
    const F32 k=mPanel.x;
    if(k<.01f || !roomy())return;
    const Spot m=desk();
    Hold hold(mPen);
    mPen.fade(unit(k));mPen.translate(m.x,m.y+(1.f-k)*340.f);
    mPen.nine(Art::Bar,0.f,0.f,432.f,44.f,{.1157f,.1157f,.4037f,.4037f},{26.f,26.f,16.f,16.f});
    static constexpr const char* tabs[]={"Mixer","Parts","Pads"};
    static constexpr F32 at[]={26.f,96.f,162.f};
    const F32 full=1.f-unit(mFold.x);
    for(S32 i=0;i<3;++i)
    {
        const bool on=mTab==i && full>.5f;
        mPen.text(tabs[i],at[i],20.f,15.f,mix(on?ink:dusk,LLColor4::white,.6f*mHover[Tab+i].x));
        if(!on)continue;
        const F32 wide=mPen.measure(tabs[i],15.f);
        mPen.stroke(20,[&](S32 j){const F32 a=wide*j/19.f;return Spot{at[i]+a,33.f+std::sin(.5f*a-6.f*mT)*1.8f};},1.8f,ice);
    }
    const bool on=running();
    mPen.text(mSolo!=None?std::string("Only ")+roles[mSolo]:mHere?std::string(on?"Music here":"Music here, off"):std::string("Velvet Rain")+(on?"":", off"),
        388.f,21.f,13.5f,mSolo!=None?hues[mSolo]:on?silver:dusk,LLFontGL::RIGHT,false,164.f);
    {
        const F32 y=21.f,bend=mixed(3.6f,-3.6f,unit(mFold.x)),s=6.5f+mHover[Fold].x;
        mPen.stroke(3,[&](S32 i){return Spot{411.f+(i-1)*s,y+(i==1?bend:-bend)};},2.f,mix(silver,LLColor4::white,mHover[Fold].x));
    }
    if(full<.02f)return;
    mPen.fade(full);
    if(mTab==0)
    {
        static const LLColor4 tones[]={rgb(0x61e6ff),rgb(0x8496ff),rgb(0xbe92ff),rgb(0xffbe78)};
        static constexpr Mark signs[]={Mark::Mic,Mark::Note,Mark::World,Mark::Sun};
        const F32 talk=LLVoiceClient::getInstance()->voiceEnabled() && gAgentID.notNull()?unit(2.5f*LLVoiceClient::getInstance()->getCurrentPower(gAgentID)):0.f;
        for(S32 i=0;i<4;++i)
        {
            const auto& f=mFader[i];
            const F32 x=12.f+102.f*i,v=f.at.x,gx=x+51.f,gy=250.f-160.f*v,heat=f.heat.x,alive=f.muted?.28f:1.f;
            const F32 level=i==1?.5f*mBeat+.5f*mLeaf[7].level:i==0?talk:.25f;
            mPen.nine(Art::Column,x,50.f,98.f,250.f,{.293f,.293f,.107f,.107f},{24.f,24.f,26.f,26.f});
            mPen.text(f.muted?std::string("Off"):llformat("%d",ll_round(100.f*unit(f.at.to))),gx,73.f,14.f,f.muted?dusk:ink,LLFontGL::HCENTER);
            mPen.line(gx,88.f,gx,250.f,2.f,LLColor4::white%.16f);
            mPen.save();mPen.fade(alive);mPen.light(true);
            twist(gx,252.f,gx,gy+6.f,1.2f+5.f*v,8.f+7.f*level+3.f*heat,tones[i],mT*(1.6f+.2f*i));
            mPen.glow(gx,gy,42.f+10.f*heat,tones[i],.5f+.3f*heat);
            mPen.restore();
            const auto& gem_=*Art::GEMS[i];
            const F32 w=52.f+7.f*heat,h=w*gem_.h/gem_.w;
            mPen.img(gem_,gx-.5f*w,gy-.5f*h,w,h,mixed(.6f,1.f,alive));
            const LLColor4 word=mix(f.muted?dusk:ink,LLColor4::white,mHover[Channel+i].x);
            mPen.icon(f.muted && i==0?Mark::Off:signs[i],gx,262.f,.70f+.06f*mHover[Channel+i].x,word);
            mPen.text(faders[i],gx,281.f,12.5f,word,LLFontGL::HCENTER,true,84.f);
        }
        return;
    }
    for(S32 i=0;i<8;++i)
    {
        const auto& l=mLeaf[i];
        const bool part=mTab==1,lit=!part || l.on;
        const F32 heat=mHover[Pad+i].x,level=part?(l.on?l.level:0.f):.35f*l.level;
        Hold cell(mPen);
        mPen.translate(63.f+102.f*(i%4),100.f+92.f*(i/4));
        mPen.scale(1.f+.03f*heat+.04f*level-.05f*mFlash[i]);
        mPen.nine(Art::Panel,-47.f,-40.f,94.f,80.f,{.102f,.102f,.141f,.121f},{18.f,18.f,20.f,18.f},lit?1.f:.5f);
        if(lit)
        {
            mPen.light(true);
            mPen.glow(0.f,0.f,54.f,hues[i],unit(.20f+.75f*level+.25f*heat+.7f*mFlash[i]));
            mPen.light(false);
        }
        std::string words;
        if(part)
        {
            mPen.icon(marks[i],0.f,-9.f,1.f,lit?LLColor4::white:rgb(0x8d95b8));
            words=roles[i]+4;words[0]=char(std::toupper(U8(words[0])));
        }
        else
        {
            glyph(padTools[mPads[i]].icon,0.f,-9.f,24.f,LLColor4::white);
            words=padTools[mPads[i]].name;
        }
        mPen.text(words,0.f,17.f,12.5f,lit?ink:dusk,LLFontGL::HCENTER,true,82.f);
    }
}

// ---------------------------------------------------------------- the player
void Hud::drawTop()
{
    const F32 k=mTop.x;
    if(k<.01f)return;
    Hold hold(mPen);
    mPen.translate(0.f,-96.f*(1.f-k));
    const bool sides=mW/mK>880.f;
    if(sides)
    {
        mPen.img(Art::Lean,14.f,10.f,222.f,53.f);
        const F32 h=150.f*Art::Word.h/Art::Word.w,heat=mHover[Brand].x;
        mPen.img(Art::Word,46.f,36.f-.5f*h,150.f,h);
        if(heat>.01f){mPen.light(true);mPen.img(Art::Lean,14.f,10.f,222.f,53.f,.35f*heat);mPen.light(false);}
    }
    {
        Hold middle(mPen);
        mPen.translate(799.f+mX,0.f);
        mPen.img(Art::Note,-199.f,6.f,398.f,99.f);
        mPen.text(mNews.place,0.f,32.f,15.5f,mix(ink,LLColor4::white,mHover[Region].x),LLFontGL::HCENTER,true,196.f);
        mPen.light(true);
        for(S32 s=0;s<2;++s)
            mPen.stroke(44,[&](S32 j){const F32 a=-86.f+4.f*j;return Spot{a,55.f+std::sin(.09f*a-4.f*mT+2.f*s)*(2.f+9.f*mLeaf[3].level+4.f*mLeaf[7].level)*std::cos(a/86.f*F_PI_BY_TWO)};},1.4f,(s?violet:ice)%.85f);
        mPen.light(false);
        // Where you look, in letters that slide past.
        static constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
        for(S32 i=0;i<8;++i)
        {
            const F32 off=std::remainder(i*F_PI/4.f-mHeading,F_TWO_PI)/(F_PI/4.f);
            if(std::abs(off)<1.42f)mPen.text(winds[i],62.f*off,55.f,12.5f,(i==0?amber:silver)%ramp(1.42f,1.05f,std::abs(off)),LLFontGL::HCENTER);
        }
        mPen.text(mNews.clock,0.f,79.f,13.f,silver,LLFontGL::HCENTER,false,150.f);
        const bool on=running();
        for(const S32 id:{S32(PlayTrack),S32(Source)})
        {
            const bool play=id==PlayTrack;
            const F32 heat=mHover[id].x,x=play?-153.f:153.f,s=50.f+5.f*heat+(play?2.f*mBeat:0.f)-(mDown==id?3.f:0.f);
            if((play && on) || (!play && mHere)){mPen.light(true);mPen.glow(x,54.f,38.f,play?ice:violet,.32f+.3f*(play?mBeat:mLeaf[7].level));mPen.light(false);}
            {
                Hold pick(mPen);
                mPen.translate(x,54.f);if(!play)mPen.scale(-1.f,1.f);
                mPen.img(Art::Pick,-.42f*s,-.5f*s,s*Art::Pick.w/Art::Pick.h,s);
            }
            mPen.icon(play?(on?Mark::Stop:Mark::Play):mHere?Mark::Pin:Mark::Note,x+(play?2.f:-2.f),54.f,.92f,LLColor4::white,1.8f);
        }
    }
    mPen.translate(mFar,0.f);
    if(sides)
    {
        mPen.img(Art::Lean,1360.f,10.f,224.f,53.f);
        mPen.text(mNews.balance,1386.f,37.f,14.5f,mix(ink,ice,mHover[Wallet].x),LLFontGL::LEFT,true,92.f);
        const F32 since=F32(mNow-mNews.changed);
        if(since<2.4f && !mNews.hidden && mNews.change)
            mPen.text((mNews.change>0?"+":"-")+News::grouped(std::abs(mNews.change)),1424.f,61.f+14.f*since,15.f,(mNews.change>0?mint:rose)%unit(2.4f-since),LLFontGL::HCENTER);
    }
    const bool voice=LLVoiceClient::getInstance()->voiceEnabled();
    const F32 talk=voice && gAgentID.notNull()?unit(3.f*LLVoiceClient::getInstance()->getCurrentPower(gAgentID)):0.f;
    for(const S32 id:{S32(Alerts),S32(Talk)})
    {
        const F32 x=id==Alerts?1502.f:1548.f,heat=mHover[id].x,d=34.f+4.f*heat-(mDown==id?3.f:0.f);
        if(id==Talk && (talk>.02f || mTalking)){mPen.light(true);mPen.glow(x,38.f,30.f,mint,mTalking?.55f+.4f*talk:.7f*talk);mPen.light(false);}
        mPen.mid(Art::Knob,x,38.f,d,d);
        mPen.icon(id==Alerts?Mark::Bell:voice?Mark::Mic:Mark::Off,x,38.f,.8f,LLColor4::white%(id==Talk && !voice?.6f:1.f),1.8f);
    }
    badge(mNews.unread,1514.f,27.f,7.5f);
}

// ---------------------------------------------------------------- a word or two
void Hud::drawNote()
{
    if(mNow>=mUntil || mNote.empty())return;
    const F32 seen=mMotion?ramp(0.f,.18f,F32(mNow-mNoteAt))*ramp(0.f,.35f,F32(mUntil-mNow)):1.f,wide=mPen.measure(mNote,15.f)+54.f;
    Hold hold(mPen);
    mPen.fade(seen);mPen.translate(799.f+mX,622.f+mY+8.f*(1.f-seen));
    mPen.shade(0.f,24.f,.62f*wide,34.f,rgb(0x04041e),.5f);
    mPen.nine(Art::Bar,-.5f*wide,0.f,wide,40.f,{.099f,.099f,.367f,.367f},{20.f,20.f,14.f,14.f});
    mPen.text(mNote,0.f,20.f,15.f,ink,LLFontGL::HCENTER);
}

// ---------------------------------------------------------------- settings
void Hud::drawSettings()
{
    const F32 open_=unit(mMouth.x);
    mPen.start(mUnit,F32(mH),mPanelX,mPanelY);
    Hold hold(mPen);
    mPen.fade(ramp(.05f,.7f,open_));
    if(mMotion){mPen.translate(0.f,-26.f*(1.f-mMouth.x));mPen.scale(1.f,.86f+.14f*mMouth.x);}
    window(0.f,0.f,mPanelW,mPanelH,"Frequency",Mark::Note,ice,mLeaf[7].level);
    mPen.icon(Mark::X,mPanelW-27.f,27.f,.9f+.12f*mHover[Close].x,mix(silver,LLColor4::white,mHover[Close].x),1.9f);
    constexpr F32 each=32.f;
    const F32 right=mPanelW-28.f;
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const F32 y=60.f+each*i,mid=y+.5f*each-.5f,heat=unit(mHover[id].x);
        const auto& tone=hues[i%8];
        if(heat>.01f)mPen.round(12.f,y,mPanelW-24.f,each-1.f,10.f,tone%(.30f*heat),tone%(.05f*heat),true);
        mPen.text(rows[i],26.f,mid,14.f,ink,LLFontGL::LEFT,true,id==Size?96.f:id<=World && id!=Song?230.f:204.f);
        const S32 flip=id==Motion?0:id==Sound?1:id==Sync?2:id==World?3:None;
        if(flip!=None)
        {
            // A string that lies still, or sounds.
            const F32 on=unit(mSwitch[flip]),x0=right-44.f,x1=mixed(x0+7.f,right-7.f,on);
            mPen.line(x0,mid,right,mid,2.f,LLColor4::white%.22f);
            mPen.light(true);
            mPen.stroke(24,[&](S32 j){const F32 a=(x1-x0)*j/23.f;return Spot{x0+a,mid+std::sin(.42f*a-7.f*mT)*4.2f*on*std::sin(F_PI*j/23.f)};},1.8f,tone%(.25f+.7f*on));
            mPen.glow(x1,mid,17.f,tone,.6f*on+.2f*heat);
            mPen.light(false);
            mPen.mid(Art::Knob,x1,mid,17.f+2.f*heat,17.f+2.f*heat);
            continue;
        }
        if(id==Size)
        {
            const F32 x0=(mFrom-mPanelX)/mUnit,x1=(mTo-mPanelX)/mUnit,x=(mSize.handle()-mPanelX)/mUnit;
            mPen.line(x0,mid,x1,mid,2.f,LLColor4::white%.18f);
            mPen.light(true);
            twist(x0,mid,x,mid,1.f+8.f*mSize.share(),5.f+2.f*heat,tone,-2.f*mT);
            mPen.glow(x,mid,26.f,tone,.55f);
            mPen.light(false);
            mPen.mid(Art::Gem2,x,mid,32.f+4.f*heat,(32.f+4.f*heat)*Art::Gem2.h/Art::Gem2.w,F_PI_BY_TWO);
            mPen.text(mSize.words(),right,mid,13.5f,silver,LLFontGL::RIGHT);
            continue;
        }
        const S32 song=gSavedSettings.getS32("AeloFrequencySong");
        const std::string value=id==Song?std::string(song<1?"Never by itself":song==1?"Two minutes":"Keeps playing"):id==Auto?(mAuto?llformat("Every %d min",mAuto):std::string("Off")):
            id==KeepDay || id==KeepNight?std::string(Scene::custom(id==KeepNight)?"Yours":"Keep"):id==Restore?std::string(Scene::active()?"Back":"You are there"):
            id==Defaults?std::string(mConfirm>mNow?"Sure?":"Reset"):std::string("Open");
        mPen.text(value,right,mid,13.5f,mix(silver,LLColor4::white,heat),LLFontGL::RIGHT,false,120.f);
    }
    mPen.finish();
}

// ---------------------------------------------------------------- the list of every tool
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    if(!usable())return LLRect();
    const S32 low=ll_round(150.f*mK),from=leftOf(mW,mH),to=rightOf(mW,mH),left=to-from>=span+24?from+(to-from-span)/2:(mW-span)/2;
    const S32 high=mH-headerHeight(mW,mH)-10;
    if(left<12 || low+tall>high)return LLRect();
    const S32 top=llmin(high,low+tall+(high-low-tall)/2);
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    mPen.start(1.f,F32(mH));
    window(box.mLeft-10.f,mH-box.mTop-8.f,box.getWidth()+20.f,box.getHeight()+18.f,title,Mark::All,hues[7],mLeaf[7].level,false);
    mPen.finish();
}

// ---------------------------------------------------------------- tools somebody added
// Small picks of glass beside the name, in as many rows as they need.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mSettings || !usable() || mTop.x<.6f)return;
    const F32 k=llmax(.82f,mK);
    const S32 size=ll_round(44.f*k),step=size+6,from=ll_round(248.f*mK),to=ll_round((592.f+mX)*mK);
    const bool beside=(to-from)/step>=3;
    const S32 left=beside?from:ll_round(16.f*mK),across=llmax(1,(to-left)/step),top=beside?ll_round(38.f*mK):ll_round(66.f*mK)+size/2+2;
    for(S32 i=0;i<places;++i)
    {
        const S32 y=mH-top-(i/across)*step;
        if(y-size/2<llmax(mH/2,mH-ll_round((wheel().y-reach-12.f)*mK)))break; // not over the blades
        seats.push_back(centered(left+size/2+step*(i%across),y,size,size));
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph sign,const AeloToolSeat::Face& face)
{
    // It lands, and rings like a string.
    const F32 land=mMotion?AeloToolSeat::press(face,.42f):1.f,ring=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.28f:face.open && !face.target?.6f:1.f,heat=face.target?1.f:unit(face.heat);
    const auto& tone=hues[face.rank%8];
    mPen.start(1.f,F32(mH));
    {
        Hold hold(mPen);
        const F32 s=1.08f*seat.getWidth()*land*(1.f+.07f*heat-(face.down?.07f:0.f)+(mMotion?.02f*mBeat:0.f));
        mPen.fade(seen);
        mPen.translate(.5f*(seat.mLeft+seat.mRight),mH-.5f*(seat.mTop+seat.mBottom));
        if(mMotion && !face.held)mPen.translate(ring*ring*3.f*std::sin(40.f*face.age),0.f);
        mPen.light(true);
        mPen.glow(0.f,0.f,.8f*s,tone,.14f+.4f*heat+.5f*ring);
        mPen.light(false);
        mPen.img(Art::Pick,-.42f*s,-.5f*s,s*Art::Pick.w/Art::Pick.h,s);
        if(face.open)mPen.icon(Mark::Plus,2.f,0.f,.03f*s*.8f,LLColor4::white,1.8f);
        else glyph(sign,2.f,0.f,.46f*s,mix(ink,LLColor4::white,heat));
    }
    mPen.finish();
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID)return;
    mPen.start(mK,F32(mH));
    if(!mPen.ready()){mPen.finish();return;}
    {
        Hold hold(mPen);
        if(mShake>.02f)mPen.translate(any(-5.f,5.f)*mShake,any(-5.f,5.f)*mShake);
        drawStrings();
        drawDome();
        drawDesk();
        drawWheel();
        drawTop();
    }
    drawNote();
    if(mSettings || mMouth.x>.02f)drawSettings();
    mPen.finish();
}
