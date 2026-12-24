// SPDX-License-Identifier: LGPL-2.1-only
// The god behind the glass: an eye in a shrine of iron, bone and black roses.
// It opens last, watches the pointer, drinks a long look, and loses its temper.
// The six offerings that lie in front of its windows move by themselves.

// Everything about the shrine is measured in its own painting: 1002 across,
// from the middle of the opening, which is 690 wide and 240 high.
struct Hud::Socket
{
    F32 x,y,k;
    static constexpr F32 half=345.f,rise=120.f,radius=556.f;
    F32 arch(F32 at) const
    {
        const F32 d=llmin(half,std::abs(at-x)/k);
        return k*(rise-radius+std::sqrt(radius*radius-d*d));
    }
    F32 high(F32 at) const {return y+arch(at);}
    F32 low(F32 at) const {return y-arch(at);}
};

Hud::Socket Hud::socket() const
{
    const bool compact=mH<410,stacked=!compact && mW<=585;
    const F32 wide=compact?F32(mSeat.getWidth())+40.f:stacked?158.f:244.f*scale();
    return {.5f*mW,F32(mEye),wide/1002.f};
}

// One piece as it lies here: its shadow, the painting, then light on it.
void Hud::relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop)
{
    const F32 v=.86f+.14f*unit(heat);
    if(drop>0.f)shadow(mArt,c,p,.72f*alpha,drop);
    put(mArt,c,p,LLColor4(v,v,v,alpha));
    lift(mArt,c,p,LLColor4(1.f,.66f,.52f,.2f*heat*alpha));
}
void Hud::ember(F32 x,F32 y,F32 rx,F32 ry,F32 strength) const
{
    SignatureRest::glow(x,y,rx,ry,fire%strength);
}
// Sparks that rise from a place and die on the way.
void Hud::sparks(F32 x,F32 y,F32 spread,F32 height,S32 count,S32 seed,F32 strength) const
{
    if(!mMotion || strength<.02f)return;
    const F32 s=scale();
    for(S32 i=0;i<count;++i)
    {
        const F32 pace=.34f+.4f*chance(i,seed),t=mTime*pace+chance(i,seed+1);
        const F32 life=t-std::floor(t),out=chance(i+S32(t)*7,seed+2)-.5f;
        const F32 px=x+spread*out+3.f*s*drift(2.f*mTime,F32(i+seed)),py=y+height*life;
        const F32 a=strength*std::sin(F_PI*life)*(.5f+.5f*chance(i,seed+3)),r=s*(1.1f+1.1f*chance(i,seed+4))*(1.f-.5f*life);
        SignatureRest::glow(px,py,3.6f*r,3.6f*r,fire%(.5f*a));
        SignatureRest::glow(px,py,1.3f*r,1.3f*r,rgb(0xffd9a8)%a);
    }
}
void Hud::flame(F32 x,F32 y,F32 wide,F32 heat,S32 seed,F32 alpha)
{
    const F32 t=mMotion?mTime:0.f,n=drift(7.3f*t,F32(seed)),m=drift(11.f*t,F32(seed)+2.f);
    const F32 grown=(.72f+.42f*heat)*(1.f+.1f*n);
    SignatureRest::glow(x,y+1.3f*wide,3.4f*wide*(1.f+.2f*heat+.08f*m),3.9f*wide*(1.f+.2f*heat+.08f*m),fire%((.2f+.2f*heat+.05f*n)*alpha));
    const Pose p{x,y,wide*(1.f+.06f*m),.07f*m,1.f,grown};
    warp(mArt,Art::flame,p,1,5,LLColor4(1.f,1.f,1.f,alpha),[&](F32,F32 v,F32& a,F32&){a+=wide*.26f*v*v*drift(6.f*t+1.7f*v,F32(seed)+5.f);});
    lift(mArt,Art::flame,p,LLColor4(1.f,.8f,.6f,(.25f+.3f*heat)*alpha));
}

// The offerings. x and y are the middle of the sill, k one of this layout's
// units, h how much somebody wants it.
void Hud::offering(S32 id,F32 x,F32 y,F32 k,F32 h,F32 alpha)
{
    const F32 t=mMotion?mTime:0.f,s=k,want=llclamp(h,0.f,1.2f);
    switch(id)
    {
        case Inventory:
        {
            // The reliquary breathes. Wanted, its lid comes up and the red light gets out.
            const F32 open=want*(1.f+.05f*drift(5.f*t,1.f))+.045f*unit(drift(.9f*t,3.f));
            relic(Art::chest,{x,y,57.f*s},want,alpha,3.f*s);
            ember(x,y+22.f*s,(20.f+14.f*open)*s,(5.f+17.f*open)*s,(.12f+.62f*open)*alpha);
            sparks(x,y+20.f*s,34.f*s,34.f*s,7,11,open*alpha);
            relic(Art::cover,{x-2.4f*open*s,y+(19.4f+15.f*open)*s,59.2f*s,.12f*open,1.f,1.f-.12f*open},want,alpha,(open>.1f?2.f:0.f)*s);
            break;
        }
        case Outfits:
        {
            // Nobody wears the gown, and still it turns to look.
            const F32 sway=(1.1f*drift(1.1f*t,2.f)+3.4f*want*std::sin(3.1f*t))*s;
            const Pose p{x,y-1.f*s,46.f*s};
            shadow(mArt,Art::gown,p,.72f*alpha,3.f*s);
            const auto cloth=[&](F32 u,F32 v,F32& a,F32& b)
            {
                const F32 low=(1.f-v)*(1.f-v);
                a=a*(1.f+.07f*want*low)+sway*low*(v<.14f?.35f:1.f)+.7f*s*std::sin(3.4f*t+5.f*v+3.f*u)*low*want;
            };
            const F32 v=.9f+.1f*want;
            warp(mArt,Art::gown,p,4,9,LLColor4(v,v,v,alpha),cloth);
            {
                Bright on;
                warp(mArt,Art::gown,p,4,9,LLColor4(1.f,.7f,.58f,(.1f+.24f*want)*alpha),cloth);
            }
            break;
        }
        case Chat:
        {
            // The quill writes in red for as long as it is watched.
            const F32 roll=.93f+.07f*want+.008f*drift(1.3f*t,4.f);
            const Pose sheet{x,y+26.5f*s,49.f*s,.01f*drift(t,6.f),1.f,roll};
            shadow(mArt,Art::scroll,sheet,.72f*alpha,3.f*s);
            const F32 v=.66f+.2f*want;
            put(mArt,Art::scroll,sheet,LLColor4(v,.96f*v,.92f*v,alpha));
            constexpr S32 lines=3;
            const F32 clock=std::fmod(mQuill,F32(lines)+1.4f);
            const auto pen=[&](F32 at)
            {
                const S32 row=llmin(lines-1,S32(at));
                const F32 u=unit(at-row);
                return LLVector2(x+(-13.5f+27.f*u)*s,y+(37.f-8.6f*row+1.5f*std::sin(31.f*u+row)*(.5f+.5f*std::sin(11.f*u+2.f*row)))*s);
            };
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            const F32 dry=1.f-unit((clock-lines-.5f)/.8f);
            for(S32 row=0;row<lines;++row)for(S32 i=0;i<26;++i)
            {
                const F32 a=row+i/26.f,b=row+(i+.96f)/26.f;
                if(a>clock || chance(i,row)>.9f)continue;
                const LLVector2 p=pen(a),q=pen(llmin(b,F32(row)+.999f));
                const F32 w=.62f*s*(.7f+.6f*chance(i,row+4));
                gGL.color4fv((rgb(0x6d0a0b)%(.9f*dry*alpha)).mV);
                gGL.vertex2f(p.mV[VX],p.mV[VY]-w);gGL.vertex2f(q.mV[VX],q.mV[VY]-w);gGL.vertex2f(q.mV[VX],q.mV[VY]+w);
                gGL.vertex2f(p.mV[VX],p.mV[VY]-w);gGL.vertex2f(q.mV[VX],q.mV[VY]+w);gGL.vertex2f(p.mV[VX],p.mV[VY]+w);
            }
            gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
            const LLVector2 rest(x-3.f*s,y+17.f*s),at=clock<lines?pen(clock):rest;
            const F32 write=unit(4.f*want);
            const LLVector2 nib(mixed(rest.mV[VX],at.mV[VX],write),mixed(rest.mV[VY],at.mV[VY],write));
            relic(Art::quill,{nib.mV[VX],nib.mV[VY],25.f*s,.06f*drift(1.1f*t,8.f)-.16f*write+.07f*write*std::sin(13.f*t)},want,alpha,1.6f*s);
            break;
        }
        case Light:
        {
            const Pose p{x,y-1.f*s,50.f*s};
            relic(Art::candles,p,want,alpha,3.f*s);
            constexpr F32 wick[][2]={{29.6f,36.f},{95.f,6.f},{159.f,34.f}};
            for(S32 i=0;i<3;++i)
            {
                const LLVector2 at=spotAt(Art::candles,p,wick[i][0],wick[i][1]);
                flame(at.mV[VX],at.mV[VY]-1.f*s,(7.4f+1.4f*want)*s,want,3*i+1,alpha);
            }
            break;
        }
        case Lens:
        {
            const F32 cy=y+31.f*s,wide=60.f*s;
            shadow(mArt,Art::lens,{x,cy,wide},.72f*alpha,3.f*s);
            const F32 red=.55f+.3f*want+.1f*mPulse;
            put(mArt,Art::glass,{x,cy,.62f*wide},LLColor4(red,red,red,alpha));
            ember(x,cy,.3f*wide,.3f*wide,(.1f+.5f*want)*alpha);
            // Seven blades on their pins. They close to a slit and open for you.
            const F32 close=.62f-.5f*want+.05f*drift(1.3f*t,9.f)+.5f*mShutter.value;
            for(S32 i=0;i<7;++i)
            {
                const F32 a=F_TWO_PI*i/7.f+.12f*want;
                const F32 v=.5f+.18f*std::sin(a+2.2f)+.12f*want;
                put(mArt,Art::blade,{x+.292f*wide*std::cos(a),cy+.292f*wide*std::sin(a),.5f*wide,a-F_PI+close},LLColor4(v,v,v,alpha));
            }
            relic(Art::lens,{x,cy,wide,-.35f*want},want,alpha,0.f);
            break;
        }
        case Tools:
        {
            const F32 top=y+53.f*s;
            const auto hang=[&](const Cut& c,F32 dx,F32 dy,const SignaturePiece::Swing& w,F32 lean,F32 wide)
            {
                relic(c,{x+dx*s,top+dy*s,wide*s,w.turn+lean},want,alpha,2.4f*s);
            };
            hang(Art::keyA,-7.5f,-8.f,mKeys[0],-.42f,16.5f);
            hang(Art::keyC,7.5f,-8.f,mKeys[2],.42f,18.f);
            relic(Art::hoop,{x,top,29.f*s,.3f*mKeys[1].turn},want,alpha,2.f*s);
            hang(Art::keyB,0.f,-10.6f,mKeys[1],0.f,17.5f);
            break;
        }
        default:break;
    }
}

// A chapel window with its offering on the sill.
void Hud::keycap(S32 id,const LLRect& box,F32 heat,bool down)
{
    if(box.isEmpty())return;
    static constexpr const char* names[]={"Inventory","Outfits","Chat","Light","Lens","All tools"};
    const F32 s=scale(),h=llclamp(llmax(heat,mLift[id].value),0.f,1.12f);
    const F32 press=down?1.f:llclamp(mSink[id].value,0.f,1.f);
    const bool single=mW<=585 || mH<410;
    const F32 x=.5f*(box.mLeft+box.mRight);
    // They come down from the dark one after another, from the eye outwards.
    const S32 rank=id<3?2-id:id-3;
    const F32 come=mMotion?land((mArrive-.22f-.14f*rank)/1.05f):1.f;
    const F32 seen=mOpen*(mMotion?unit((mArrive-.22f-.14f*rank)/.22f):1.f);
    if(seen<.004f)return;
    const F32 k=single?llmin(F32(box.getWidth())/62.f,F32(box.getHeight())/62.f):s;
    const F32 y=box.mBottom+(single?3.f:29.f*s)+(1.f-come)*150.f*s+(3.f*h-2.4f*press)*k;
    const F32 burst=mMotion && id==mRippleKey?llmax(0.f,1.f-1.7f*(mTime-mRipple)):0.f;
    if(single)
    {
        SignaturePiece::Pose dark{x,y+27.f*k,64.f*k};
        outline(mArt,Art::blank,dark,ink%(.86f*seen));
        ember(x,y+24.f*k,32.f*k,30.f*k,(.42f*h+.4f*burst)*seen);
        offering(id,x,y,.92f*k,h,seen);
        return;
    }
    const Pose window{x,y,67.f*s,.012f*mSway*(rank+1.f),1.f+.012f*h,1.f+.012f*h};
    shadow(mArt,Art::window,window,.8f*seen,5.f*s);
    if(h>.01f || burst>.01f)glow(mArt,Art::window,window,fire%((.5f*h+.6f*burst)*seen));
    const F32 v=.8f+.2f*unit(h);
    put(mArt,Art::window,window,LLColor4(v,v,v,seen));
    // The red glass takes the light: weak at rest, a furnace when wanted.
    lift(mArt,Art::window,window,LLColor4(1.f,.5f,.36f,(.08f+.07f*mPulse+.5f*h+.7f*burst)*seen));
    ember(x,y+44.f*s,26.f*s,46.f*s,(.05f+.32f*h+.5f*burst)*seen);
    offering(id,x,y+1.5f*s,s,h,seen);
    const Pose band{x,box.mBottom+14.5f*s+(1.f-come)*110.f*s-1.2f*press*s,82.f*s,.01f*mSway,1.f,.86f};
    shadow(mArt,Art::ribbon,band,.7f*seen,2.5f*s);
    put(mArt,Art::ribbon,band,LLColor4(.92f,.92f,.92f,seen));
    F32 px=llmax(10.f,11.8f*s);
    px*=llclamp(72.f*s/llmax(1.f,measure(names[id],px,Face::Serif)),.8f,1.f);
    write(names[id],x,band.y,80.f*s,px,mix(bone,pearl,unit(h))%seen,Face::Serif);
}

// The thorn that joins them, growing out of the shrine.
void Hud::paintBriar()
{
    if(mW<=585 || mH<410)return;
    const F32 s=scale(),half=.5f*mW,t=mMotion?mTime:0.f;
    const F32 grown=mMotion?smooth(mArrive/1.15f):1.f;
    const F32 reach=llmin(half-14.f,F32(mBox[Tools].mRight)-half+96.f*s);
    for(S32 side:{-1,1})
    {
        const auto way=[&](F32 u)
        {
            const F32 x=half+side*(96.f*s+(reach-96.f*s)*u);
            const F32 y=mEye+(-12.f+9.f*std::sin(5.4f*u+.5f)-26.f*u*u+(1.4f+2.f*u)*drift(.8f*t+2.f*u,F32(side)+3.f)+7.f*mTwang.value*u*std::sin(9.f*u))*s;
            return LLVector2(x,y);
        };
        const F32 wide=.143f*(reach-96.f*s)*1.22f*(1.f+.16f*llclamp(mBristle.value,0.f,1.2f));
        const auto thick=[&](F32){return wide;};
        along(mArt,Art::briar,36,LLColor4(0.f,0.f,0.f,.42f*mOpen),grown,side<0,
            [&](F32 u){LLVector2 p=way(u);p.mV[VX]+=1.5f*s;p.mV[VY]-=4.5f*s;return p;},thick);
        const F32 v=.74f+.2f*mBlaze;
        along(mArt,Art::briar,36,LLColor4(v,v*.97f,v*.95f,mOpen),grown,side<0,way,thick);
        // What was touched runs back along the thorn, into the eye.
        const F32 age=mTime-mRipple;
        if(mMotion && mRippleKey>=Inventory && mRippleKey<=Tools && age>=0.f && age<.6f && (mRippleKey>2)==(side>0))
        {
            const F32 from=llclamp((std::abs(mBox[mRippleKey].getCenterX()-half)-96.f*s)/(reach-96.f*s),0.f,1.f);
            for(S32 i=0;i<9;++i)
            {
                const F32 at=from*(1.f-smooth((age-.028f*i)/.46f));
                const LLVector2 p=way(at);
                const F32 a=(1.f-i/9.f)*unit((.6f-age)*6.f);
                ember(p.mV[VX],p.mV[VY],(20.f-1.4f*i)*s,(15.f-1.f*i)*s,.7f*a*mOpen);
            }
        }
    }
}

void Hud::paintEye()
{
    const Socket e=socket();
    const F32 s=scale(),k=e.k,t=mMotion?mTime:0.f;
    const F32 away=mTime-mLooked;
    const F32 heavy=away>0.f && away<.8f?std::pow(llmax(0.f,std::sin(F_PI*away/.8f)),.6f):0.f;
    const F32 blink=mMotion?llmax(heavy,lidAt(mTime-mBlinked),lidAt(mTime-mStruck)):0.f;
    const F32 open=mWide*(1.f-blink),burn=llclamp(mBlaze,0.f,1.f);
    const F32 bristle=llclamp(mBristle.value,-.2f,1.25f);
    const Pose shrine{e.x,e.y,1002.f*k};
    // Dark behind it, then the heat of it on the stone.
    SignaturePiece::shadow(mArt,Art::shrine,shrine,.86f*mOpen,5.f*s);
    ember(e.x,e.y+20.f*k,560.f*k,400.f*k,(.1f+.07f*mPulse+.2f*burn+.12f*mDread.value)*mOpen);
    const F32 pale=.56f+.12f*burn,sore=.12f*mWrath+.1f*mPulse;
    put(mArt,Art::white,{e.x,e.y,800.f*k,0.f,1.f,1.06f},LLColor4(pale+.12f*sore,pale*(1.f-.45f*sore)-.05f,pale*(1.f-.5f*sore)-.07f,mOpen));
    // Its gaze carries the iris, and the slit leads by a little.
    const F32 dx=mGazeX*9.2f*k,dy=-mGazeY*5.4f*k,wide=272.f*k*(1.f+.025f*mPulse+.05f*burn);
    const F32 x=e.x+dx,y=e.y+dy;
    SignatureRest::glow(x,y,1.05f*wide,.8f*wide,rgb(0x9c0c08)%((.34f+.2f*burn)*mOpen));
    put(mArt,Art::iris,{x,y,wide,.05f*drift(.5f*t,1.f)},LLColor4(.92f,.92f,.92f,mOpen));
    {
        Bright on;
        put(mArt,Art::iris,{x,y,wide,-.05f*drift(.5f*t,1.f)},LLColor4(1.f,.7f,.5f,(.16f+.24f*mPulse+.62f*burn)*mOpen));
    }
    const F32 slit=.34f+1.75f*llclamp(mPupil.value,0.f,1.25f);
    put(mArt,Art::pupil,{x+.06f*dx,y+.06f*dy,.2f*.87f*wide,0.f,slit,1.f-.05f*slit},LLColor4(1.f,1.f,1.f,mOpen));
    if(burn>.01f)ember(x,y,.34f*wide,.5f*wide,.5f*burn*mOpen);
    // Two lids of cracked hide. They meet a little below the middle.
    const F32 shut=unit(1.f-open*(1.f-.3f*mScowl)),top=.03f+.6f*shut,low=.02f+.37f*unit(1.f-open);
    const auto upper=[&](F32 at){return mixed(e.high(at),e.low(at),top)-(1.f-shut)*mScowl*.1f*e.arch(at)*(1.f-std::abs(at-e.x)/(e.half*k));};
    const auto lower=[&](F32 at){return mixed(e.low(at),e.high(at),low);};
    veil(e,upper);
    for(S32 side:{1,-1})
    {
        const F32 shown=side>0?.34f+.66f*shut:.24f+.4f*unit(1.f-open);
        const F32 v=side>0?.74f+.16f*burn:.5f;
        mArt.weave(24,3,LLColor4(v,v*.94f,v*.92f,mOpen),[&](F32 u,F32 q)
        {
            const F32 at=e.x+(2.f*u-1.f)*(e.half+7.f)*k;
            const F32 rim=side>0?upper(at):lower(at),edge=side>0?e.high(at)+24.f*k:e.low(at)-24.f*k;
            return LLVector2(at,mixed(rim,edge,q));
        },[&](F32 u,F32 q,const LLVector2&)
        {
            return LLVector2(Art::lid.x+.5f+(Art::lid.w-1)*u,Art::lid.y+.5f+(Art::lid.h-1)*(1.f-shown*q));
        });
    }
    for(S32 i=-3;i<=3;++i)
    {
        const F32 at=e.x+i*.215f*e.half*k,flare=.16f*i*(1.f+.5f*bristle);
        const F32 v=.86f;
        put(mArt,Art::lash,{at,upper(at)+3.f*k,33.f*k,flare+.02f*drift(2.f*t,F32(i)),1.f,1.f+.25f*bristle-.25f*(1.f-shut)},LLColor4(v,v,v,mOpen));
    }
    // The iron itself. Its spikes rise with its temper and the chains swing.
    const auto iron=[&](F32 u,F32 v,F32& a,F32& b)
    {
        const F32 up=unit((v-.62f)/.38f),down=unit((.3f-v)/.3f);
        a*=1.f+.1f*bristle*up;b*=1.f+.13f*bristle*up*(1.f-.5f*std::abs(2.f*u-1.f));
        a+=down*down*(mChains.turn*300.f*k+3.f*k*drift(1.1f*t+3.f*u,2.f));
        a+=.8f*k*mTwang.value*up*std::sin(9.f*u);
    };
    const F32 v=.88f+.12f*burn;
    warp(mArt,Art::shrine,shrine,14,14,LLColor4(v,v,v,mOpen),iron);
    if(burn+mPulse>.02f)
    {
        Bright on;
        warp(mArt,Art::shrine,shrine,14,14,LLColor4(1.f,.42f,.3f,(.06f*mPulse+.3f*burn)*mOpen),iron);
    }
    if(mMotion)
    {
        const F32 at=SignatureRest::pass(mTime,11.f,.3f);
        gleam(mArt,Art::shrine,shrine,at,.3f*mOpen,.09f);
        // The roses bleed, slowly.
        for(S32 side:{-1,1})
        {
            const F32 beat=mTime/6.7f+(side<0?.45f:0.f),life=beat-std::floor(beat);
            if(life>.62f)continue;
            const F32 swell=unit(life/.3f),fall=llmax(0.f,life-.3f)/.32f;
            const F32 bx=e.x+side*(405.f+18.f*chance(S32(beat),side+4))*k,by=e.y-(100.f+430.f*fall*fall)*k;
            put(mArt,Art::drop,{bx,by,17.f*k*(.4f+.6f*swell),0.f,1.f,1.f+.5f*unit(fall)},LLColor4(1.f,1.f,1.f,swell*unit((1.f-fall)*3.f)*mOpen));
        }
    }
}

// The shade the brow throws over the ball.
template<class Edge> void Hud::veil(const Socket& e,const Edge& upper) const
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(S32 i=0;i<=20;++i)
    {
        const F32 at=e.x+(i/10.f-1.f)*e.half*e.k,h=e.arch(at),y=upper(at);
        gGL.color4fv((ink%(.82f*mOpen)).mV);gGL.vertex2f(at,y);
        gGL.color4fv((ink%0.f).mV);gGL.vertex2f(at,llmax(e.low(at),y-1.05f*h));
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Petals let go of the roses now and then, and turn on the way down.
void Hud::paintPetals()
{
    if(!mMotion || mW<=585 || mH<410)return;
    const Socket e=socket();
    const F32 s=scale();
    for(S32 i=0;i<6;++i)
    {
        const F32 every=9.f+5.f*chance(i,2),beat=mTime/every+chance(i,3),life=(beat-std::floor(beat))*every/6.5f;
        if(life>=1.f)continue;
        const S32 turn=S32(std::floor(beat)),side=(i+turn)%2?1:-1;
        const F32 ph=6.f*chance(i,turn+5);
        const F32 x=e.x+side*(400.f*e.k+(18.f+70.f*life)*s*chance(i,turn+6))+13.f*s*std::sin(4.2f*life+ph);
        const F32 y=e.y+(26.f-150.f*life*life-30.f*life)*s;
        const F32 a=unit(life*6.f)*unit((1.f-life)*3.f)*mOpen;
        const F32 v=.72f;
        put(mArt,i%3?Art::leaf:Art::petal,{x,y,(9.f+4.f*chance(i,8))*s,ph+3.4f*life*side,.35f+.65f*std::abs(std::cos(5.f*life+ph)),1.f},LLColor4(v,v,v,a));
    }
}

// Struck, it blazes. Struck too often, a thorn comes out after the hand.
void Hud::paintWrath()
{
    if(!mMotion || mOpen<=.005f)return;
    const F32 age=mTime-mStruck,out=mTime-mLashed,s=scale();
    const Socket e=socket();
    if(age<1.1f)
    {
        const F32 a=(1.f-age/1.1f)*(1.f-age/1.1f);
        ember(e.x,e.y,(120.f+460.f*age)*s,(60.f+260.f*age)*s,.36f*a*mOpen);
        for(S32 i=0;i<18+S32(8*mWrath);++i)
        {
            const F32 dir=chance(i,21)*F_TWO_PI,v=90.f+230.f*chance(i,22),reach=1.f-std::exp(-3.f*age);
            const F32 x=e.x+std::cos(dir)*(50.f+.42f*v*reach)*s,y=e.y+(std::sin(dir)*(24.f+.36f*v*reach)+26.f*age-60.f*age*age)*s;
            const F32 r=(1.f+1.2f*chance(i,23))*s*(1.f-.6f*age);
            SignatureRest::glow(x,y,4.f*r,4.f*r,fire%(.7f*a*mOpen));
            SignatureRest::glow(x,y,1.4f*r,1.4f*r,rgb(0xffd9a8)%(a*mOpen));
        }
    }
    if(out<1.7f && mMouseY>dockHeight(mW,mH))
    {
        const F32 k=out<.16f?smooth(out/.16f):smooth((1.7f-out)/.7f);
        const F32 dx=mMouseX-e.x,dy=mMouseY-e.y,dist=std::hypot(dx,dy);
        const F32 length=llmax(0.f,dist-14.f*s),nx=-dy/llmax(1.f,dist),ny=dx/llmax(1.f,dist);
        for(S32 i:{-1,1,0})
        {
            const F32 bend=(i*70.f+22.f*std::sin(9.f*out+i))*s;
            const auto way=[&](F32 u)
            {
                const F32 off=bend*std::sin(F_PI*u)*(1.f-.35f*u)+5.f*s*std::sin(16.f*u-22.f*out+i)*(1.f-u);
                return LLVector2(e.x+dx/llmax(1.f,dist)*length*u+nx*off,e.y+dy/llmax(1.f,dist)*length*u+ny*off);
            };
            const F32 v=.8f,thick=(i?34.f:46.f)*s;
            along(mArt,Art::briar,40,LLColor4(0.f,0.f,0.f,.4f*mOpen),k,i<0,[&](F32 u){LLVector2 p=way(u);p.mV[VY]-=5.f*s;return p;},[&](F32){return thick;});
            along(mArt,Art::briar,40,LLColor4(v,v,v,mOpen),k,i<0,way,[&](F32){return thick;});
        }
        ember(F32(mMouseX),F32(mMouseY),46.f*s,46.f*s,.5f*k*mOpen);
    }
}
