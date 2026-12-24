// SPDX-License-Identifier: LGPL-2.1-only
// What lives here: a moon that wakes, the flock that circles it, and the raven.

// One beat of the wings in eight paintings, for birds up close and for birds
// that are only a mark in the sky.
constexpr const Cut* flies[]={&Art::fly0,&Art::fly1,&Art::fly2,&Art::fly3,&Art::fly4,&Art::fly5,&Art::fly6,&Art::fly7};
constexpr const Cut* crows[]={&Art::crow0,&Art::crow1,&Art::crow2,&Art::crow3,&Art::crow4,&Art::crow5,&Art::crow6,&Art::crow7};
inline S32 beatOf(F32 beat) {return S32((beat-std::floor(beat))*8.f)&7;}

// A place on the painted tree, counted in the painting's own pixels. Its trunk
// is as long as the view needs, and the bough gives under a weight.
LLVector2 Hud::wood(F32 x,F32 y) const
{
    constexpr F32 grain=.34346f,crown=288.f,knee=290.f,heel=900.f,ground=720.f;
    constexpr F32 upper=crown+(knee-12.f)*grain,lower=ground-(1012.f-heel)*grain;
    F32 Y=y<knee?crown+(y-12.f)*grain:y>heel?ground-(1012.f-y)*grain:mixed(upper,lower,(y-knee)/(heel-knee));
    const F32 out=unit((x-150.f)/1370.f);
    Y+=mBend.value*out*(.3f+.7f*out)*unit((560.f-y)/160.f)+sunk*smooth(mSink);
    if(mMotion && mArrive<2.f)Y+=480.f*(1.f-land((mArrive-.12f)/1.3f));
    return at((x-10.f)*grain,Y);
}
LLVector2 Hud::perch() const {return wood(964.f,137.f);}
LLVector2 Hud::moonAt() const
{
    F32 Y=moonY+640.f*smooth(mSet);
    if(mMotion)Y+=1.5f*drift(.35f*mAge,1.f)+(mArrive<2.f?440.f*(1.f-land(mArrive/1.45f)):0.f);
    return at(moonX,Y);
}
// The raven's way through the air, for t from 0 to 1: off the bough and out
// over the top, or in past the moon and up onto its perch.
LLVector2 Hud::glide(F32 t) const
{
    const F32 d=mTree,o=1.f-t;
    const LLVector2 p=perch();
    const F32 px=p.mV[VX],py=p.mV[VY];
    std::array<LLVector2,4> way;
    if(mLeaving)way={LLVector2(px,py+52.f*d),LLVector2(px+90.f*d,py+70.f*d),LLVector2(px+230.f*d,py+190.f*d),LLVector2(px+300.f*d,mH+150.f*d)};
    else way={LLVector2(-190.f*d,mH-60.f*d),LLVector2(110.f*d,mH-70.f*d),LLVector2(px-130.f*d,py-30.f*d),LLVector2(px,py+52.f*d)};
    const F32 a=o*o*o,b=3.f*o*o*t,c=3.f*o*t*t,e=t*t*t;
    return LLVector2(a*way[0].mV[VX]+b*way[1].mV[VX]+c*way[2].mV[VX]+e*way[3].mV[VX],
                     a*way[0].mV[VY]+b*way[1].mV[VY]+c*way[2].mV[VY]+e*way[3].mV[VY]);
}

// Feathers come off and drift down.
void Hud::shed(const LLVector2& from,S32 count,F32 size)
{
    if(!mMotion || !mFeathers)return;
    for(S32 i=0;i<count;++i)
    {
        auto& p=mPlume[mNextPlume];
        mNextPlume=(mNextPlume+1)%S32(mPlume.size());
        const F32 side=2.f*roll()-1.f;
        p.x=from.mV[VX]+44.f*side*mTree;p.y=from.mV[VY]+(70.f*roll()-20.f)*mTree;
        p.vx=52.f*side;p.turn=F_TWO_PI*roll();p.size=size*(.7f+.6f*roll());p.age=-.12f*i*roll();p.seed=30.f*roll();
    }
}

// Everything that happens in its own time.
void Hud::stir(F32 dt,bool pointed)
{
    const F32 pace=mSpeed/100.f;
    const auto spring=[&](AeloMotion::Spring& s,F32 goal,F32 stiffness,F32 damping)
    {
        if(mMotion)s.step(goal,dt,stiffness,damping);
        else s.snap(goal);
    };
    const auto ramp=[&](F32& v,F32 goal,F32 length)
    {
        const F32 by=mMotion?dt*pace/length:9.f;
        v=v<goal?llmin(goal,v+by):llmax(goal,v-by);
    };
    if(mMotion)
    {
        mAge+=dt;
        mArrive=llmin(99.f,mArrive+dt);mFlight=llmin(99.f,mFlight+dt*pace);mMass=llmin(99.f,mMass+dt*pace);
        mSheetAge=llmin(1.f,mSheetAge+dt/.26f);
        for(auto* clock:{&mCry,&mWink,&mShut,&mFlash})*clock=llmin(9.f,*clock+dt);
    }
    else
    {
        mArrive=mFlight=mMass=99.f;mSheetAge=1.f;mCry=mWink=mShut=mFlash=9.f;
        mRide=1.f;mLeaving=false;mScatter=0.f;
    }
    // Sent away, the crows take the charms, the moon sets and the tree goes
    // down with the raven on it. Called back, it all happens the other way.
    const F32 away=mAway?1.f:0.f;
    if(mFlight>(mAway?.72f:.10f))ramp(mSink,away,1.05f);
    if(mFlight>(mAway?.36f:.42f))ramp(mSet,away,1.15f);
    if(mFlight>(mAway?.28f:1.20f))ramp(mFold,away,.40f);
    for(S32 i=0;i<3;++i)
    {
        // What hangs here has to be what was asked for.
        const S32 wanted=mDial/3*3+i;
        const bool leave=mAway || mHung[i]!=wanted;
        if(!mMotion){mHung[i]=wanted;mTaken[i]=away;continue;}
        if(mArrive<1.12f+.15f*i || mFlight<(mAway?.34f:1.05f)+.11f*i)continue;
        const F32 before=mTaken[i];
        ramp(mTaken[i],leave?1.f:0.f,leave?.52f+.09f*i:.70f+.07f*i);
        if(mTaken[i]>=1.f)mHung[i]=wanted;
        if(before>0.f && mTaken[i]<=0.f)
        {
            // Back on its hook with a jolt.
            mCharm[i].push(i%2?1.9f:-1.9f);mBend.velocity+=44.f;mStone.push(2.f);
        }
    }
    for(S32 i=0;i<3;++i)mCharm[i].step(.022f*drift(.8f*mAge,3.f*i),dt,mMotion,44.f+5.f*i,1.7f);
    for(S32 i=Region;i<=Directory;++i)
    {
        mHook[i].step(.020f*drift(.7f*mAge,2.3f*i),dt,mMotion,40.f+4.f*(i%3),1.6f);
        const bool down=mButton[i] && mButton[i]->hasMouseCapture();
        if(down && mPress[i].value<.05f && mPress[i].velocity<1.f)
        {
            // Pull on one and its neighbours feel it.
            mTwig.velocity+=34.f;
            for(S32 j=Region;j<=Directory;++j)if(j!=i)mHook[j].push((j>i?1.f:-1.f)*1.3f/(1.f+std::abs(F32(j-i))));
        }
        if(i!=Directory)spring(mPress[i],down?1.f:0.f,800.f,28.f);
    }
    for(S32 i=First;i<=Gather;++i)spring(mPress[i],mButton[i]->hasMouseCapture()?1.f:0.f,800.f,28.f);
    // A letter that waits does not wait quietly.
    if(mMotion && mUnread>0 && std::fmod(mAge,6.5f)<dt)mHook[Chat].push(1.8f);
    mClapper.step(-1.5f*mHook[Alerts].turn-.10f*mHook[Alerts].speed,dt,mMotion,70.f,1.5f);
    mStone.step(-1.1f*mCharm[2].turn-.08f*mCharm[2].speed,dt,mMotion,62.f,1.6f);
    spring(mBend,0.f,70.f,4.6f);spring(mTwig,0.f,70.f,4.6f);
    spring(mVane,mValue[Pan]<0?-1.f:1.f,160.f,15.f);
    spring(mRing,-.42f*(share(mDial)-.5f)+(mMotion && mArrive<1.6f?-1.9f*(1.f-smooth(mArrive/1.5f)):0.f),120.f,15.f);
    live(dt,pointed);
}

void Hud::live(F32 dt,bool pointed)
{
    const auto spring=[&](AeloMotion::Spring& s,F32 goal,F32 stiffness,F32 damping)
    {
        if(mMotion)s.step(goal,dt,stiffness,damping);
        else s.snap(goal);
    };
    const F32 d=llmax(.1f,mTree),px=mPointer.mV[VX],py=mPointer.mV[VY];
    // The moon sleeps with its eye not quite shut. It wakes when it is touched,
    // when the flock changes, and sometimes for no reason at all.
    const LLVector2 moon=moonAt();
    const bool touched=pointed && onMoon(ll_round(px),ll_round(py),0.f,rim);
    mWake=llmax(0.f,mWake-dt);
    if(mMotion && mAge>mWakeAt){mWake=3.4f+3.f*roll();mWakeAt=mAge+24.f+24.f*roll();}
    const bool awake=(touched || mDragging || mWake>0.f) && mArrive>1.7f && !mAway;
    if(mAge>mWinkAt){mWink=0.f;mWinkAt=mAge+(!awake?5.f+6.f*roll():roll()<.2f?.34f:2.4f+3.4f*roll());}
    const F32 rest=mArrive>1.7f && !mAway?.25f+(mMotion?.05f*drift(.31f*mAge,6.f):0.f):0.f;
    spring(mLids,awake?1.f:rest,awake?120.f:52.f,awake?12.f:13.f);
    if(mAge>mGlanceAt)
    {
        F32 x=(px-moon.mV[VX])/d,y=(py-moon.mV[VY])/d;
        if(!pointed || (std::hypot(x,y)>620.f && roll()<.4f)){x=500.f*(roll()-.4f);y=-360.f*roll()+60.f;}
        const F32 off=std::sqrt(x*x+y*y+9000.f);
        mGlanceX=x/off;mGlanceY=y/off;
        mGlanceAt=mAge+(touched?.02f:.08f+.5f*roll());
    }
    spring(mGazeX,mGlanceX,620.f,40.f);spring(mGazeY,mGlanceY,620.f,40.f);
    // The flock scatters when something happens and finds its circle again.
    mScatter*=std::exp(-.85f*dt);
    if(mMotion)mCircle=std::fmod(mCircle+dt*mSpeed/100.f*(1.f+2.6f*mScatter),6000.f);
    if(mFeathers && mMotion && mAge>mMassAt){mMass=0.f;mMassAt=mAge+66.f+50.f*roll();}
    // The raven.
    const LLVector2 p=perch();
    if(flying())
    {
        const F32 before=mRide;
        mRide+=dt*mSpeed/100.f/(mLeaving?.85f:1.2f);
        if(mRide>=1.f && mLeaving){mLeaving=false;mRide=-.62f;}
        else if(mRide>=1.f)
        {
            // Down, with all its weight.
            mRide=1.f;mWings.snap(1.f);mWings.velocity=1.5f;mBend.velocity+=86.f;mCry=-.10f;mScatter=1.f;
            mLook=Look::Side;mLeft=false;mPoseAt=mAge+1.1f;shed(p,5,24.f);
            cue("land");
        }
        else if(before<0.f && mRide>=0.f)shed(LLVector2(90.f*d,mH-60.f*d),2,18.f);
    }
    const F32 x=(px-p.mV[VX])/d-20.f,y=(py-p.mV[VY])/d-130.f,reach=std::hypot(x,y);
    const bool crying=mCry<.9f;
    if(mMotion && mAge>mPoseAt && !crying)
    {
        Look look=mLook;
        bool left=mLeft;
        const F32 pick=roll();
        if(pointed && reach<470.f && pick<.82f)
        {
            look=std::abs(x)<62.f && y<110.f?Look::Front:std::abs(x)<190.f?Look::Turned:Look::Side;left=x<0.f;
        }
        else {look=pick<.45f?Look::Side:pick<.8f?Look::Turned:Look::Front;left=roll()<.42f;}
        // A bird does not turn its head. It has turned it.
        if(look!=mLook || left!=mLeft){mPosed=mAge;mLean.velocity+=(left?.9f:-.9f);}
        mLook=look;mLeft=left;
        mPoseAt=mAge+(pointed && reach<470.f?.30f+.6f*roll():.8f+2.8f*roll());
    }
    else if(!mMotion){mLook=Look::Side;mLeft=false;}
    if(mAge>mShutAt){mShut=0.f;mShutAt=mAge+1.4f+3.6f*roll();}
    // Now and then it stretches a wing and loses a feather.
    mPreen=llmax(0.f,mPreen-dt);
    if(mMotion && !flying() && roll()<dt/26.f){mPreen=1.1f;shed(p,1,20.f);}
    spring(mWings,mMotion && crying?1.f:mPreen>.25f?.62f:.34f*mHeat[Gather],crying?170.f:60.f,crying?14.f:11.f);
    spring(mLean,crying?-.07f:mMotion?.018f*drift(.7f*mAge,7.f):0.f,90.f,9.f);
    if(!mMotion)return;
    for(auto& f:mPlume)
    {
        if(f.age>7.f)continue;
        f.age+=dt;
        if(f.age<0.f)continue;
        f.vx*=std::exp(-1.1f*dt);
        const F32 sway=std::sin(1.9f*f.age+f.seed);
        f.x+=(f.vx+26.f*sway)*d*dt;f.y-=(21.f+13.f*std::abs(std::cos(1.9f*f.age+f.seed)))*d*dt;
        f.turn+=(.9f*std::cos(1.9f*f.age+f.seed)+.15f)*dt;
    }
}

// A round patch of one colour with a soft rim.
void Hud::disc(F32 x,F32 y,F32 r,F32 soft,const LLColor4& tint) const
{
    if(r<.3f || tint.mV[3]<.004f)return;
    constexpr S32 sides=44;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const LLColor4 none(tint.mV[0],tint.mV[1],tint.mV[2],0.f);
    const auto dot=[&](F32 c,F32 s,F32 out,const LLColor4& colour){gGL.color4fv(colour.mV);gGL.vertex2f(x+out*c,y+out*s);};
    for(S32 i=0;i<sides;++i)
    {
        const F32 a=F_TWO_PI*i/sides,b=F_TWO_PI*(i+1)/sides,ca=std::cos(a),sa=std::sin(a),cb=std::cos(b),sb=std::sin(b);
        dot(ca,sa,0.f,tint);dot(ca,sa,r,tint);dot(cb,sb,r,tint);
        dot(ca,sa,r,tint);dot(ca,sa,r+soft,none);dot(cb,sb,r+soft,none);
        dot(ca,sa,r,tint);dot(cb,sb,r+soft,none);dot(cb,sb,r,tint);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
// The face of the moon, in two halves. Each keeps its outer edge, and the skin
// between it and the lid stretches until the lids meet.
void Hud::skin(F32 x,F32 y,F32 wide,F32 turn,F32 open,const LLColor4& tint)
{
    constexpr F32 seam=.4718f;
    constexpr F32 upper[]={seam,.4742f,.4930f,.5258f,.5563f,.5822f,.6009f,.6174f,.6221f,.6197f,.6033f,.5798f,.5540f,.5235f,seam,seam,seam};
    constexpr F32 under[]={seam,seam,seam,.4484f,.4155f,.3826f,.3615f,.3474f,.3427f,.3498f,.3662f,.3897f,.4225f,.4554f,seam,seam,seam};
    const auto& c=Art::moon;
    const F32 tall=wide*c.h/c.w,co=std::cos(turn),si=std::sin(turn);
    const auto edge=[](const F32* lid,F32 u)
    {
        const F32 s=16.f*unit(u);
        const S32 i=llmin(15,S32(s));
        return mixed(lid[i],lid[i+1],s-i);
    };
    // Asleep, the line between the lids sags like the lid of anything asleep.
    const auto shut=[&](F32 u){return seam-.050f*std::sin(F_PI*unit((u-.05f)/.83f));};
    for(S32 side:{0,1})
    {
        const F32* lid=side?upper:under;
        const F32 rest=side?1.f:0.f;
        mArt.weave(32,8,tint,[&](F32 u,F32 v)
        {
            const F32 e=edge(lid,u),h=mixed(e,rest,v)-(e-shut(u))*(1.f-open)*(1.f-v)*(1.f-v);
            const F32 a=(u-c.px)*wide,b=(h-c.py)*tall;
            return LLVector2(x+a*co-b*si,y+a*si+b*co);
        },[&](F32 u,F32 v,const LLVector2&)
        {
            const F32 h=mixed(edge(lid,u)+(side?.004f:-.004f),rest,v);
            return LLVector2(c.x+.5f+(c.w-1)*u,c.y+.5f+(c.h-1)*(1.f-h));
        });
    }
}
void Hud::crow(F32 x,F32 y,F32 size,F32 turn,F32 beat,bool left,const LLColor4& tint)
{
    // Up close the large paintings, so that no bird is ever a smear.
    const bool large=size*LLUI::getScaleFactor().mV[VX]>60.f;
    const auto& c=*(large?flies:crows)[beatOf(beat)];
    put(mArt,c,{x,y,size*c.w/(large?250.f:52.f),turn,left?-1.f:1.f},tint);
}

// The birds around the moon. The far half of the circle goes behind it. When
// the moon is down a few of them stay above the raven.
void Hud::drawCircle(bool behind)
{
    if(!mMotion || !mFeathers || mStage.isEmpty())return;
    const LLVector2 moon=moonAt(),p=perch();
    const F32 d=mTree,gone=smooth(mSet),in=smooth((mArrive-.55f)/1.9f);
    if(in<.01f)return;
    const F32 cx=mixed(moon.mV[VX],p.mV[VX]+14.f*d,gone),cy=mixed(moon.mV[VY],p.mV[VY]+150.f*d,gone);
    for(S32 i=0;i<34;++i)
    {
        const F32 stays=i<10?1.f:1.f-gone;
        if(stays<.02f)continue;
        const F32 way=chance(i,1)<.62f?1.f:-1.f,angle=F_TWO_PI*chance(i,3)+way*(.30f+.32f*chance(i,2))*mCircle;
        const F32 depth=std::sin(angle);
        if((depth>0.f)!=behind)continue;
        const F32 tilt=1.1f*(chance(i,4)-.42f),ct=std::cos(tilt),st=std::sin(tilt);
        const F32 wide=(88.f+76.f*chance(i,5))*(1.f+mScatter*(.3f+1.9f*chance(i,6)))*mixed(1.f,.62f,gone)*mixed(5.f,1.f,in)*d;
        const F32 a=wide*std::cos(angle),b=.36f*wide*depth+8.f*d*drift(.9f*mAge,F32(i));
        const F32 va=-wide*depth*way,vb=.36f*wide*std::cos(angle)*way;
        const F32 vx=va*ct-vb*st,vy=va*st+vb*ct;
        const bool left=vx<0.f;
        // They beat their wings for a while, then ride the air.
        const F32 rests=std::sin(.8f*mAge+5.f*chance(i,10));
        const F32 beat=rests>.45f && mScatter<.3f?.16f:chance(i,8)+mAge*(1.7f+.9f*chance(i,9))*(1.f+.8f*mScatter);
        const F32 size=(14.f+9.f*chance(i,7))*(1.f-.26f*depth)*d;
        const F32 shade=behind?.34f:.46f;
        crow(cx+a*ct-b*st,cy+a*st+b*ct,size,.8f*std::atan2(left?-vy:vy,std::abs(vx)),beat,left,LLColor4(shade,shade,shade*1.08f,in*stays));
    }
}
// Once in a while the whole sky moves: a murmuration that folds, thins and
// gathers again on its way across.
void Hud::drawMass()
{
    if(!mMotion || !mFeathers || mMass>9.f || mStage.isEmpty())return;
    const F32 d=mScale,t=mMass;
    for(S32 i=0;i<170;++i)
    {
        const F32 r=std::sqrt(chance(i,21)),a=F_TWO_PI*chance(i,22)+.55f*t;
        F32 ex=r*std::cos(a),ey=r*std::sin(a);
        ey+=.42f*std::sin(3.4f*ex+2.1f*t);
        const F32 u=(t-.75f*(ex+1.f)*.5f)/8.2f;
        const F32 X=mixed(mW/d+260.f,-260.f,u),Y=232.f+54.f*std::sin(4.8f*u+.7f)+16.f*std::sin(11.f*u);
        const F32 fold=.6f*std::sin(.95f*t+.8f),ct=std::cos(fold),st=std::sin(fold);
        const F32 wide=118.f+46.f*std::sin(1.25f*t),tall=38.f+18.f*std::sin(1.9f*t+1.f);
        const F32 x=X+wide*ex*ct-tall*ey*st,y=Y-(wide*ex*st+tall*ey*ct);
        const F32 size=(6.5f+4.f*chance(i,23))*(1.f+.25f*ey)*d;
        crow(x*d,mH-y*d,size,.35f*std::sin(2.f*t+3.f*ex),chance(i,24)+t*(2.f+chance(i,25)),true,LLColor4(.36f,.36f,.40f,.88f));
    }
}

// The moon is the shot in small: the lens and the crop bring it closer, pan
// and roll move it, light, film and weather are on its face.
void Hud::drawMoon()
{
    const LLVector2 c=moonAt();
    const F32 d=mTree,big=rim*d,cx=c.mV[VX],cy=c.mV[VY];
    if(cy<-1.3f*big || mStage.isEmpty())return;
    const F32 t=mMotion?mAge:0.f,heat=mHeat[Slider],show=mMotion?smooth(mArrive/.5f):1.f;
    const F32 film=share(Film),cool=share(Moon),rain=share(Rain),mist=share(Mist),ev=mShown[Light]/10.f;
    const F32 cover=smooth(1.f-mBlend)*(mArrive>.6f?1.f:0.f);
    const F32 wink=mWink<.26f?std::sin(F_PI*mWink/.26f):0.f,open=llclamp(1.16f*mLids.value,0.f,1.3f)*(1.f-wink);
    SignatureRest::glow(cx,cy,1.75f*big,1.75f*big,frost%((.10f+.30f*cool+.07f*unit(open)+.10f*llmax(0.f,ev))*show*(1.f-.6f*cover)));
    const Pose ring{cx,cy,2.f*big,mRing.value};
    shadow(mArt,Art::ring,ring,.88f*show,5.f*d);
    disc(cx,cy,76.f*d,3.f*d,ink%show);
    const F32 closer=llclamp((.955f+.085f*(mShown[Lens]-38.f)/62.f)*(1.f+.17f*(mShown[Crop]-100.f)/85.f),.93f,1.24f);
    const F32 wide=162.f*closer*d,tilt=-1.5f*mShown[Roll]*DEG_TO_RAD+.02f*drift(.3f*t,5.f);
    const F32 mx=cx+.26f*mShown[Pan]*d,my=cy;
    // From the red of an eclipse to silver, warm to cold, dim to bright.
    const F32 grey=1.f-std::pow(1.f-film,2.2f),bright=.84f*std::exp2(.30f*ev);
    LLColor4 light=mix(LLColor4(.88f,.13f,.07f,1.f),LLColor4(1.f,1.f,1.f,1.f),grey);
    light=LLColor4(light.mV[0]*mixed(1.f,.74f,cool),light.mV[1]*mixed(1.f,.87f,cool),light.mV[2]*mixed(1.f,1.08f,cool),1.f);
    const LLColor4 face(llmin(1.f,light.mV[0]*bright),llmin(1.f,light.mV[1]*bright),llmin(1.f,light.mV[2]*bright),show);
    if(open>.02f)
    {
        // What was behind the lids all along.
        const F32 co=std::cos(tilt),si=std::sin(tilt),a=.150f*wide*mGazeX.value,b=-.029f*wide+.048f*wide*mGazeY.value;
        const F32 size=.315f*wide*(1.f+.05f*drift(1.7f*t,2.f));
        const Pose eye{mx+a*co-b*si,my+a*si+b*co,size,.05f*drift(.6f*t,9.f)};
        put(mArt,Art::iris,eye,mix(face,LLColor4(1.f,1.f,1.f,show),.5f));
        lift(mArt,Art::iris,eye,frost%(.18f*show));
    }
    skin(mx,my,wide,tilt,open,face);
    const F32 more=llmax(0.f,bright-.95f)+.10f*heat+.5f*cover;
    if(more>.01f){Bright on;skin(mx,my,wide,tilt,open,light%(more*show));}
    if(mist>.01f)for(S32 i=0;i<3;++i)
    {
        const F32 side=i%2?-1.f:1.f,x=cx+side*(12.f*std::sin(.23f*t+2.f*i)+4.f)*d,y=cy+(26.f*i-34.f)*d;
        warp(mArt,Art::fog,{x,y,(126.f-9.f*std::abs(i-1.f))*d,.05f*side,side,1.15f},8,1,LLColor4(.92f,.94f,1.f,unit(1.5f*mist)*(.62f+.2f*std::sin(.6f*t+i))*show),
            [&](F32 u,F32,F32&,F32& b){b+=4.f*d*std::sin(5.f*u+1.1f*t+i);});
    }
    if(rain>.01f && mMotion)
    {
        Motes drops;
        const S32 count=ll_round(34.f*rain);
        for(S32 i=0;i<count;++i)
        {
            const F32 life=t*(1.5f+.8f*chance(i,31))+chance(i,32),q=life-std::floor(life),x=(2.f*chance(i,33)-1.f)*66.f;
            const F32 half=std::sqrt(llmax(0.f,70.f*70.f-x*x)),y=mixed(half,-half,q);
            drops.add(cx+(x-.12f*y)*d,cy+y*d,.85f*d,frost%(.75f*std::sin(F_PI*q)*show),8.f,1.46f);
        }
    }
    // Original: something passes in front of it.
    if(cover>.004f)disc(cx,cy,mixed(0.f,68.f,cover)*d,mixed(1.f,3.5f,cover)*d,ink);
    const F32 v=.86f+.14f*heat;
    put(mArt,Art::ring,ring,LLColor4(v,v,v,show));
    lift(mArt,Art::ring,ring,frost%((.10f*heat+.16f*cool)*show));
    // A pin in the ring marks the value of the charm that is chosen.
    const F32 k=2.f*big/461.f,hand=(share(mDial)-.5f)*1.5f*F_PI,out=mMotion?smooth((mArrive-1.f)/.6f):1.f,far_=(93.f+26.f*(1.f-out))*d;
    const Pose pin{cx+far_*std::sin(hand),cy+far_*std::cos(hand),41.f*k*(1.f+.10f*heat),F_PI-hand};
    shadow(mArt,Art::needle,pin,.8f*out,3.f*d);
    glow(mArt,Art::needle,pin,ember%((.22f+.5f*heat)*out));
    put(mArt,Art::needle,pin,LLColor4(1.f,1.f,1.f,out));
    const F32 burn=(13.f+2.f*drift(2.1f*t,4.f))*d;
    SignatureRest::glow(pin.x,pin.y,burn,burn,ember%((.55f+.4f*heat)*out));
}

void Hud::drawFlight()
{
    if(!flying() || mRide<0.f || mStage.isEmpty())return;
    const F32 d=mTree,t=mLeaving?mRide*(.45f+.55f*mRide):mRide*(1.45f-.45f*mRide);
    const LLVector2 a=glide(t),b=glide(llmin(1.f,t+.02f)),c=glide(llmin(.98f,t)-.02f);
    const F32 vx=b.mV[VX]-c.mV[VX],vy=b.mV[VY]-c.mV[VY],flare=mLeaving?0.f:smooth((mRide-.7f)/.3f);
    const bool left=vx<0.f;
    const F32 turn=.62f*std::atan2(left?-vy:vy,std::abs(vx))+.32f*flare,size=(mLeaving?mixed(214.f,250.f,mRide):mixed(270.f,214.f,mRide))*d;
    const auto& cut=*flies[beatOf(mAge*(mLeaving?3.6f:2.9f+1.6f*flare))];
    const Pose p{a.mV[VX],a.mV[VY],size*cut.w/250.f,turn,left?-1.f:1.f};
    put(mArt,cut,{p.x+3.f*d,p.y-9.f*d,p.wide,turn,p.sx},LLColor4(0.f,0.f,0.f,.42f));
    put(mArt,cut,p,LLColor4(.92f,.92f,.94f,1.f));
    const F32 k=p.wide/cut.w*.72f,co=std::cos(turn),si=std::sin(turn);
    for(const F32 up:{43.f,58.f})
    {
        const F32 x=(up>50.f?52.f:61.f)*k*p.sx,y=up*k;
        SignatureRest::glow(p.x+x*co-y*si,p.y+x*si+y*co,8.f*d,8.f*d,ember%.75f);
    }
}

// The raven, counted from its grip on the branch in the pixels of its
// painting: a to the right, b up. First the bird behind the branch, then
// what is in front of it.
void Hud::drawRaven(bool over)
{
    if(flying() || mStage.isEmpty())return;
    const LLVector2 grip=perch();
    const F32 d=mTree,k=.2f*d*(1.f+.02f*mPress[Gather].value);
    if(grip.mV[VY]<-230.f*d)return;
    const F32 t=mMotion?mAge:0.f,lean=mLean.value,co=std::cos(lean),si=std::sin(lean),heat=mHeat[Gather];
    const F32 breath=mMotion?std::sin(1.7f*t):0.f,cry=mMotion && mCry>0.f?smooth(mCry/.09f)*smooth((.95f-mCry)/.3f):0.f;
    const auto on=[&](F32 a,F32 b){return LLVector2(grip.mV[VX]+k*(a*co-b*si),grip.mV[VY]+k*(a*si+b*co));};
    const F32 v=.88f+.12f*heat;
    const LLColor4 dress(v,v,v*1.02f,1.f);
    if(!over)
    {
        const F32 wings=llclamp(mWings.value,0.f,1.15f),flap=.10f*cry*std::sin(21.f*t);
        if(wings>.02f)
        {
            // Raised behind the back, the one behind first.
            const LLVector2 r=on(70.f,360.f),l=on(-96.f,341.f);
            const F32 size=766.f*k*mixed(.42f,1.f,wings);
            const LLColor4 back(.70f*v,.70f*v,.72f*v,unit(6.f*wings)),front(.86f*v,.86f*v,.88f*v,unit(6.f*wings));
            put(mArt,Art::sweep,{r.mV[VX],r.mV[VY],.9f*size,lean-.10f-1.55f*(1.f-wings)-flap},back);
            put(mArt,Art::sweep,{l.mV[VX],l.mV[VY],size,lean+.36f+1.65f*(1.f-wings)+flap,-1.f},front);
        }
        const Pose body{grip.mV[VX],grip.mV[VY],538.f*k,lean};
        shadow(mArt,Art::body,body,.82f,5.f*d);
        glow(mArt,Art::body,body,mix(frost,ember,.5f*heat+.5f*cry)%(.13f+.22f*heat+.2f*cry));
        warp(mArt,Art::body,body,3,9,dress,[&](F32 u,F32 w,F32& a,F32&)
        {
            // The breast fills with air, and the tail moves after everything else.
            const F32 chest=std::exp(-22.f*(w-.72f)*(w-.72f)),tail=unit((.36f-w)/.36f);
            a+=k*(7.f*breath*chest*(u-.3f)+30.f*tail*tail*(drift(.9f*t,2.f)+6.f*lean));
        });
        const F32 folded=1.f-smooth((wings-.35f)/.4f);
        if(folded>.01f)
        {
            const LLVector2 s=on(32.f,350.f+3.f*breath);
            put(mArt,Art::wing,{s.mV[VX],s.mV[VY],472.8f*k,lean+.012f*breath},LLColor4(dress.mV[0],dress.mV[1],dress.mV[2],folded));
        }
        return;
    }
    put(mArt,Art::claws,{grip.mV[VX],grip.mV[VY],225.9f*k,.4f*lean},dress);
    // Ink runs off the end of its tail.
    if(mMotion)
    {
        const F32 q=std::fmod(t,3.1f)/3.1f,fall=unit(4.f*q-.6f);
        const LLVector2 tip=on(-262.f+30.f*drift(.9f*t,2.f),-352.f);
        if(q<.5f)put(mArt,Art::tear,{tip.mV[VX],tip.mV[VY]-120.f*fall*fall*d,3.4f*d*smooth(5.f*q),0.f,1.f,1.f+.6f*fall},LLColor4(1.f,1.f,1.f,1.f-fall*fall));
    }
    struct Skull {const Cut* c;F32 wide;S32 eyes;F32 eye[4][2];};
    static constexpr Skull sideways{&Art::head,407.f,3,{{34.f,198.f},{48.f,172.f},{55.f,132.f}}},
        turned{&Art::turned,308.f,2,{{25.f,174.f},{18.f,131.f}}},
        front{&Art::facing,348.f,4,{{-57.f,165.f},{56.f,167.f},{-62.f,119.f},{63.f,119.f}}},
        open{&Art::shriek,417.f,2,{{89.f,184.f},{102.f,140.f}}};
    const bool crying=cry>.12f,blink=mShut<.13f && mMotion && !crying && mLook!=Look::Front;
    const Skull& skull=crying?open:mLook==Look::Front?front:mLook==Look::Turned && !blink?turned:sideways;
    const F32 since=mMotion?t-mPosed:9.f,snap=since<.11f?mixed(.62f,1.f,smooth(since/.11f)):1.f,flip=mLeft && !crying?-1.f:1.f;
    const LLVector2 neck=on(98.f+10.f*cry,559.f+5.f*breath-6.f*cry);
    const F32 nod=lean+flip*(.05f*drift(.55f*t,11.f)+(mMotion?.09f*mGazeY.value:0.f))+.20f*cry+.05f*cry*std::sin(34.f*t);
    const Pose head{neck.mV[VX],neck.mV[VY],(blink?404.7f:skull.wide)*k,nod,flip*snap};
    put(mArt,blink?Art::shut:*skull.c,head,dress);
    if(blink)return;
    const F32 cn=std::cos(nod),sn=std::sin(nod),burn=.55f+.30f*heat+.45f*cry+.10f*drift(2.3f*t,6.f);
    for(S32 i=0;i<skull.eyes;++i)
    {
        const F32 a=skull.eye[i][0]*k*flip*snap,b=skull.eye[i][1]*k;
        SignatureRest::glow(neck.mV[VX]+a*cn-b*sn,neck.mV[VY]+a*sn+b*cn,(5.5f+4.f*cry)*d,(5.5f+4.f*cry)*d,ember%burn);
    }
}
