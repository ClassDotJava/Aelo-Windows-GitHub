// SPDX-License-Identifier: LGPL-2.1-only
// Where the moth is. It comes in from the dark, clings over its bar, and goes
// down to the rack and back with every letter.
Hud::Flight Hud::flight() const
{
    const F32 d=mScale,full=300.f*d,x=172.f*d,y=mH-92.f*d;
    Flight f{x,y,full,0.f};
    if(!mMotion)return f;
    const auto bend=[](const LLVector2& a,const LLVector2& b,const LLVector2& c,F32 t)
    {
        const F32 s=1.f-t;
        return LLVector2(s*s*a.mV[VX]+2.f*s*t*b.mV[VX]+t*t*c.mV[VX],s*s*a.mV[VY]+2.f*s*t*b.mV[VY]+t*t*c.mV[VY]);
    };
    const LLVector2 perch(x,y);
    if(mArrive<settles)
    {
        const F32 t=unit((mArrive-comes)/(settles-comes)),u=1.f-(1.f-t)*(1.f-t);
        const LLVector2 at=bend(LLVector2(mW*.5f,mH+230.f*d),LLVector2(430.f*d,mH-430.f*d),perch,u);
        f={at.mV[VX],at.mV[VY],full*mixed(1.55f,1.f,u),.55f*(1.f-u)};
        if(mArrive<comes)f.y=mH+600.f*d;
        return f;
    }
    if(mCourier<courierHome)
    {
        if(mCourier<courierDown)
        {
            // It crouches, drops off the bar and comes round to the letter.
            const F32 t=unit((mCourier-.16f)/(courierDown-.16f)),u=smooth(t),dip=std::sin(F_PI*unit(mCourier/.3f));
            const LLVector2 at=bend(LLVector2(x,y+6.f*d*dip),LLVector2(mLand.mV[VX]+190.f*d,.5f*(y+mLand.mV[VY])+60.f*d),mLand,u);
            f={at.mV[VX],at.mV[VY],full*mixed(1.f,.36f,unit(1.25f*u)),-.62f*std::sin(F_PI*u)*(1.f-.4f*u)+.12f*dip,true};
        }
        else if(mCourier<courierUp)
        {
            const F32 since=mCourier-courierSeal,press=std::exp(-since*since*130.f);
            f={mLand.mV[VX],mLand.mV[VY]-4.5f*d*press,.36f*full*(1.f-.07f*press),.05f*std::sin(9.f*mCourier)};
        }
        else
        {
            const F32 t=unit((mCourier-courierUp)/(courierHome-courierUp)),u=smooth(t);
            const LLVector2 at=bend(mFrom,LLVector2(mFrom.mV[VX]+120.f*d,y-150.f*d),perch,u);
            f={at.mV[VX],at.mV[VY],full*mixed(mFromSize,1.f,u*u),.5f*std::sin(F_PI*u)};
        }
        return f;
    }
    // At rest it breathes, leans toward the pointer and lifts when roused.
    const F32 wild=mShriek<1.9f?(1.f-mShriek/1.9f):0.f;
    f.turn=-.055f*mHeed.value+.012f*drift(.7f*mTime,1.f)+.03f*wild*std::sin(61.f*mTime);
    f.x+=3.f*d*mHeed.value+2.6f*d*wild*std::sin(83.f*mTime);
    f.y+=(1.4f*drift(1.1f*mTime,4.f)+5.f*mRouse.value+(mFlutter<.95f?7.f*std::sin(F_PI*mFlutter/.95f):0.f))*d;
    f.wide*=1.f+.035f*mRouse.value+.06f*wild;
    return f;
}

void Hud::drawMoth()
{
    const Flight f=flight();
    mSeenAt=LLVector2(f.x,f.y);mSeenWide=f.wide;
    if(f.y-.4f*f.wide>mH)return;
    const F32 q=f.wide/1150.f,co=std::cos(f.turn),si=std::sin(f.turn),t=mMotion?mTime:0.f,rage=unit(mRage);
    const F32 hush=smooth(mDusk.value),spread=llclamp(mSpread.value,-.5f,1.5f);
    // Everything on it is counted from the middle of its back, in the pixels
    // of the whole creature: a to the right, b up.
    const auto at=[&](F32 a,F32 b) {return LLVector2(f.x+q*(a*co-b*si),f.y+q*(a*si+b*co));};
    // A wing hinges on the back. Raised, it looks shorter and comes closer, and
    // its edge follows a moment later. The paintings are left wings; px and py
    // count one of them from its own top left.
    struct Wing {const Cut* c;F32 across,x,y,tip,late;};
    const Wing fore{&Art::fore,560.f,30.f,4.f,.16f-.27f*spread,.62f},hind{&Art::hind,400.f,34.f,-28.f,-.14f-.16f*spread,1.05f};
    const auto where=[&](const Wing& w,S32 side,F32 px,F32 py)
    {
        const F32 k=w.across/w.c->w,a=(w.c->px*w.c->w-px)*k,b=((1.f-w.c->py)*w.c->h-py)*k,c=std::cos(w.tip),s=std::sin(w.tip);
        const F32 out=a*c+b*s,up=b*c-a*s,span=unit(out/560.f);
        const F32 raised=mReach*std::sin(mBeat-w.late*span)*(.55f+.45f*span)+.10f*mReach;
        const F32 close=1.f+.17f*span*std::sin(raised);
        return at(side*(w.x+out*std::cos(raised)*close),w.y+up*close+.09f*out*std::sin(raised));
    };
    const auto wing=[&](const Wing& w,S32 side,const LLColor4& tint)
    {
        const auto& c=*w.c;
        SignaturePiece::paint(mArt,c.x,c.y,c.w,c.h,9,3,tint,[&](F32 u,F32 v){return where(w,side,u*c.w,(1.f-v)*c.h);});
    };
    const auto around=[&](const Wing& w,S32 side,F32 dx,F32 dy,const LLColor4& tint)
    {
        const auto& c=*w.c;
        SignaturePiece::paint(mArt,c.sx,c.sy,c.sw,c.sh,6,2,tint,[&](F32 u,F32 v)
        {
            const LLVector2 p=where(w,side,u*(c.w+2.f*c.pad)-c.pad,(1.f-v)*(c.h+2.f*c.pad)-c.pad);
            return LLVector2(p.mV[VX]+dx,p.mV[VY]+dy);
        });
    };
    const F32 spine=.93f*q*190.f;
    const LLVector2 back=at(0.f,32.f);
    const Pose trunk{back.mV[VX],back.mV[VY],spine,f.turn};
    // Its shade on the world, then a cold rim so it never drowns in a dark one.
    const F32 drop=34.f*q;
    for(S32 side:{-1,1}){around(hind,side,.3f*drop,-drop,LLColor4(0.f,0.f,0.f,.55f));around(fore,side,.3f*drop,-drop,LLColor4(0.f,0.f,0.f,.72f));}
    {
        Bright on;
        const LLColor4 rim=mix(cold,garnet,rage)%(.15f+.10f*unit(mRouse.value)+.6f*rage);
        for(S32 side:{-1,1}){around(hind,side,0.f,0.f,rim);around(fore,side,0.f,0.f,rim);}
    }
    if(f.letter)
    {
        // What it carries hangs from its legs.
        const LLVector2 grip=at(0.f,-70.f),low=at(24.f*std::sin(5.f*t),-330.f);
        put(mArt,Art::legs,{grip.mV[VX],grip.mV[VY],330.f*q,f.turn},LLColor4(.95f,.95f,.95f,1.f));
        const Pose post{low.mV[VX],low.mV[VY]-60.f*q,470.f*q,.5f*f.turn+.08f*std::sin(5.f*t)};
        shadow(mArt,Art::envelope,post,.7f,.6f*drop);
        put(mArt,Art::envelope,post,LLColor4::white);
    }
    // A wing that is raised turns away from the light.
    const F32 facing=mReach*std::sin(mBeat-.5f),v=(.95f-.16f*std::abs(facing))*(1.f-.22f*hush);
    const LLColor4 dress(v,v*(1.f-.10f*rage),v*(1.f-.13f*rage),1.f);
    for(S32 side:{-1,1})wing(hind,side,dress);
    const F32 shut=mMotion?llclamp(1.f-llclamp(mLids.value,0.f,1.1f),0.f,1.f):hush*.5f;
    const F32 since=mTime-mBlinked,wink=mMotion && since>0.f && since<.2f?std::pow(std::sin(F_PI*since/.2f),.7f):0.f;
    const F32 closed=unit(llmax(shut,wink));
    const LLColor4 stare=mix(LLColor4(.92f,.97f,.95f,1.f),LLColor4(1.f,.20f,.16f,1.f),rage);
    // An eye sits in each wing and goes where the wing goes. size is its
    // iris in the wing's pixels.
    const auto eye=[&](const Wing& w,S32 side,F32 ex,F32 ey,F32 size,F32 room,F32 open,bool lids)
    {
        const LLVector2 c=where(w,side,ex,ey),r=where(w,side,ex+9.f,ey),l=where(w,side,ex-9.f,ey),u=where(w,side,ex,ey-9.f),b=where(w,side,ex,ey+9.f);
        const LLVector2 ax((r.mV[VX]-l.mV[VX])/18.f,(r.mV[VY]-l.mV[VY])/18.f),ay((u.mV[VX]-b.mV[VX])/18.f,(u.mV[VY]-b.mV[VY])/18.f);
        const auto lay=[&](const Cut& cut,F32 dx,F32 dy,F32 wide,F32 tall,const LLColor4& tint)
        {
            SignaturePiece::paint(mArt,cut.x,cut.y,cut.w,cut.h,1,1,tint,[&](F32 p,F32 s)
            {
                const F32 a=dx+(p-.5f)*wide,o=dy+(s-.5f)*tall;
                return LLVector2(c.mV[VX]+ax.mV[VX]*a+ay.mV[VX]*o,c.mV[VY]+ax.mV[VY]*a+ay.mV[VY]*o);
            });
        };
        const F32 gx=-side*room*mGazeX.value,gy=room*.8f*mGazeY.value,pupil=llclamp(mPupil.value,.3f,3.f);
        if(open>.02f)
        {
            const LLColor4 tint(stare.mV[0],stare.mV[1],stare.mV[2],open);
            lay(Art::iris,.55f*gx,.55f*gy,size,size*(lids?1.f:open),tint);
            lay(Art::slit,1.15f*gx,1.15f*gy,.105f*size*pupil,.80f*size*(1.f-.07f*pupil)*(lids?1.f:open),LLColor4(1.f,1.f,1.f,open));
            {
                Bright on;
                lay(Art::iris,.55f*gx,.55f*gy,size,size*(lids?1.f:open),mix(cold,wax,rage)%((.14f+.12f*unit(mRouse.value)+.5f*rage)*open));
            }
        }
        if(!lids)return;
        // The lids come together over it, first half way and then all the way.
        if(closed>.02f)lay(Art::half,0.f,-1.f,2.08f*size,1.24f*size,LLColor4(v,v,v,unit(2.6f*closed)));
        if(closed>.5f)lay(Art::shut,0.f,-1.f,2.08f*size,1.24f*size,LLColor4(v,v,v,unit(2.6f*(closed-.5f))));
    };
    // The small ones behind only open for whoever comes too close.
    const F32 second=mMotion?unit(llmax(1.4f*mRouse.value-.35f,rage))*(1.f-wink):0.f;
    for(S32 side:{-1,1})eye(hind,side,233.f,64.7f,31.f,3.f,second,false);
    for(S32 side:{-1,1})wing(fore,side,LLColor4(dress.mV[0]*1.04f,dress.mV[1]*1.04f,dress.mV[2]*1.04f,1.f));
    for(S32 side:{-1,1})eye(fore,side,332.7f,112.f,67.f,7.f,1.f,true);
    for(S32 side:{-1,1})
    {
        const LLVector2 root=at(16.f*side,118.f);
        const F32 sweep=.42f+.07f*drift(1.9f*t,F32(side)+2.f)+.16f*unit(mRouse.value)-.35f*rage-.05f*side*mHeed.value;
        put(mArt,Art::feeler,{root.mV[VX],root.mV[VY],76.f*q,f.turn-side*sweep,F32(side),1.f},dress);
    }
    shadow(mArt,Art::body,trunk,.62f,.7f*drop);
    warp(mArt,Art::body,trunk,2,9,dress,[&](F32 u,F32 y,F32& a,F32&)
    {
        // The abdomen breathes, and trails behind in flight.
        const F32 low=unit((.72f-y)/.72f);
        a*=1.f+.035f*low*std::sin(1.5f*t+2.f*low);
        a+=spine*low*low*(.10f*drift(.9f*t,6.f)+.55f*f.turn);
    });
    if(rage>.01f || mRouse.value>.02f)
        lift(mArt,Art::body,trunk,mix(cold,garnet,rage)%(.10f*unit(mRouse.value)+.30f*rage));
    // The skull on its back has lights in it.
    for(S32 side:{-1,1})
    {
        const LLVector2 socket_=at(17.f*side,-12.f);
        SignatureRest::glow(socket_.mV[VX],socket_.mV[VY],19.f*q,19.f*q,mix(cold,wax,rage)%(.10f+.35f*unit(mRouse.value)+.5f*rage));
    }
    if(!mMotion)return;
    // Dust comes off it when it beats its wings hard, and all the way down.
    const bool shaken=mFlutter<2.4f && mArrive>settles;
    const bool trail=mCourier<courierHome && mCourier>.1f;
    if(!shaken && !trail && !(mArrive>comes && mArrive<settles+1.6f))return;
    Motes dust;
    const LLColor4 grain=mix(rgb(0xd9d2c4),wax,.6f*rage);
    if(shaken)for(S32 i=0;i<46;++i)
    {
        const F32 late=.45f*chance(i,3),age=mFlutter-late;
        if(age<0.f || age>1.7f)continue;
        const F32 side=i%2?1.f:-1.f,out=(90.f+420.f*chance(i,4)),fall=age*(60.f+120.f*chance(i,5))+90.f*age*age;
        const LLVector2 p=at(side*(out+70.f*age*chance(i,6)),60.f-190.f*chance(i,7));
        const F32 a=unit(5.f*age)*unit(1.2f*(1.7f-age))*(.4f+.6f*chance(i,8));
        dust.add(p.mV[VX]+7.f*mScale*drift(3.f*mTime,F32(i)),p.mV[VY]-fall*.42f*mScale,(1.1f+1.8f*chance(i,9))*mScale,grain%(.75f*a));
    }
    else for(S32 i=0;i<26;++i)
    {
        const F32 life=mTime*(.7f+.5f*chance(i,12))+chance(i,13),age=life-std::floor(life);
        const LLVector2 p=at((chance(i,14)-.5f)*900.f*(1.f-.4f*age),(chance(i,15)-.6f)*220.f);
        dust.add(p.mV[VX]-24.f*mScale*age*std::sin(f.turn),p.mV[VY]-52.f*mScale*age*age,(1.f+1.5f*chance(i,16))*mScale,grain%(.6f*std::sin(F_PI*age)));
    }
}
