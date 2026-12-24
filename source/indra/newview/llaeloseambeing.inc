// SPDX-License-Identifier: LGPL-2.1-only
// What lives behind the zipper: the dark it lives in, its eyes, its arms, and
// one hand that would like to get out.

// How far the teeth stand apart at this length of the zipper, in the
// designer's units. It gapes where the hem turns, breathes, and opens a
// little wider for a pointer that comes to look.
F32 Hud::gape(F32 e) const
{
    const F32 shut=ease((e-4.f)/104.f)*ease((sliderAt()*mLength-e-10.f)/118.f);
    if(shut<.002f)return 0.f;
    const F32 bend=(e-566.f)/118.f,here=(e-mYawnAt)/70.f;
    const F32 breath=mMotion?1.7f*std::sin(1.15f*mAge-.017f*e)+.8f*std::sin(.43f*mAge+.05f*e):0.f;
    // Beside the first patches there is only so much room.
    return shut*(34.f+11.f*ease((e-226.f)/70.f)+8.f*std::exp(-bend*bend)+breath+7.f*unit(mYawn.value)*std::exp(-here*here));
}

// The zipper and the edge of the cloth, once a frame.
void Hud::survey()
{
    for(S32 i=0;i<Rims;++i)
    {
        const F32 e=(Head+mLength+Tail)*i/(Rims-1)-Head;
        const auto p=at(e/mLength);
        mRims[i]={p.x-llmax(0.f,e-mLength)*gather()*mScale,p.y+llmax(0.f,-e)*mDrop,p.ty,-p.tx,gape(e)};
        mRun[i]=i?mRun[i-1]+std::hypot(mRims[i].x-mRims[i-1].x,mRims[i].y-mRims[i-1].y)/pullScale():0.f;
    }
    // How far right the denim reaches on each of its lines.
    std::array<LLVector2,Rims> edge;
    for(S32 i=0;i<Rims;++i)edge[i]=lip(mRims[i],10.f+mRims[i].gap);
    for(S32 j=0;j<Edges;++j)
    {
        const F32 y=mH-6.f*j*mDrop;
        F32 x=y>=edge[0].mV[VY]?edge[0].mV[VX]:0.f;
        for(S32 i=0;i+1<Rims;++i)
        {
            const F32 a=edge[i].mV[VY],b=edge[i+1].mV[VY];
            if((a-y)*(b-y)>0.f || a==b)continue;
            x=llmax(x,mixed(edge[i].mV[VX],edge[i+1].mV[VX],(a-y)/(a-b)));
        }
        mEdge[j]=x;
    }
}

Hud::Rim Hud::rim(F32 e) const
{
    const F32 at=unit((e+Head)/(Head+mLength+Tail))*(Rims-1);
    const S32 i=llmin(S32(at),Rims-2);
    const F32 k=at-i;
    const auto& a=mRims[i];const auto& b=mRims[i+1];
    return {mixed(a.x,b.x,k),mixed(a.y,b.y,k),mixed(a.nx,b.nx,k),mixed(a.ny,b.ny,k),mixed(a.gap,b.gap,k)};
}

F32 Hud::reach(F32 run) const
{
    S32 i=S32(std::upper_bound(mRun.begin(),mRun.end(),run)-mRun.begin())-1;
    i=llclamp(i,0,Rims-2);
    const F32 k=unit((run-mRun[i])/llmax(.001f,mRun[i+1]-mRun[i]));
    return (Head+mLength+Tail)*(i+k)/(Rims-1)-Head;
}

bool Hud::overCloth(S32 x,S32 y) const
{
    const F32 line=(mH-y)/(6.f*mDrop);
    return mOwner==gAgentID && line>=0.f && line<Edges && x<mEdge[S32(line)];
}

// Between the teeth there is no lining. There is this.
void Hud::drawDark()
{
    const F32 to=sliderAt()*mLength;
    if(to<30.f)return;
    ribbon(-Head,to,2,[](const Rim& r,S32 j){return j?12.f+r.gap:-6.f;},[](F32,S32){return pit;});
    // It moves the way ink moves, too slowly to catch.
    constexpr F32 run=150.f;
    const F32 dx=mMotion?34.f*std::sin(.13f*mAge):0.f,dy=mMotion?58.f*std::sin(.09f*mAge+1.f):0.f;
    for(S32 n=0;n*run<to;++n)
    {
        const F32 from=n*run,span=llmin(run,to-from);
        mArt.weave(9,2,LLColor4(1.f,.96f,1.f,.92f),[&](F32 u,F32 v)
        {
            const Rim r=rim(from+span*u);
            return lip(r,mixed(-5.f,11.f+r.gap,v));
        },[&](F32 u,F32 v,const LLVector2&)
        {
            const F32 f=span*u/run;
            return LLVector2(Art::dark.x+50.f+dx+200.f*(n%2?1.f-f:f),Art::dark.y+96.f+dy+104.f*v);
        });
    }
    // Deep in the middle, deeper under the cloth.
    ribbon(-Head,to,5,[](const Rim& r,S32 j)
    {
        const F32 wide=16.f+r.gap;
        constexpr F32 at[]={0.f,.24f,.55f,.80f,1.f};
        return -5.f+wide*at[j];
    },[](F32,S32 j)
    {
        constexpr F32 dark[]={.80f,.12f,0.f,.52f,.96f};
        return ink%dark[j];
    });
}

// One eye. The painted lids close over it, a wet iris follows what moves, and
// grown is how far its pupil has opened. pupil: 0 upright, 1 level, 2 two of
// them, 3 round.
void Hud::gaze(F32 x,F32 y,F32 wide,F32 turn,F32 open,F32 lookX,F32 lookY,const Cut& iris,F32 grown,F32 spin,S32 pupil,F32 wide2,const LLColor4& tint,F32 alpha)
{
    if(alpha<.01f || wide<2.f)return;
    const Cut& c=Art::lids;
    const F32 k=wide/c.w,cs=std::cos(turn),sn=std::sin(turn);
    // The opening, in the painting's own pixels from its top left.
    const auto arch=[](F32 px)
    {
        const F32 f=unit((px-29.f)/532.f),a=std::sin(F_PI*f);
        return a*std::sqrt(llmax(0.f,a));
    };
    constexpr F32 middle=163.f;
    const auto upper=[&](F32 px){return middle-90.f*arch(px)*open;};
    const auto lower=[&](F32 px){return middle+84.f*arch(px)*open;};
    const auto place=[&](F32 px,F32 py)
    {
        const F32 a=(px-.5f*c.w)*k,b=(middle-py)*k;
        return LLVector2(x+a*cs-b*sn,y+a*sn+b*cs);
    };
    mArt.weave(14,4,LLColor4(1.f,1.f,1.f,alpha),[&](F32 u,F32 v)
    {
        const F32 px=u*c.w;
        const S32 row=ll_round(4.f*v);
        return place(px,row==0?F32(c.h):row==1?lower(px):row==2?middle:row==3?upper(px):0.f);
    },[&](F32 u,F32 v,const LLVector2&)
    {
        const F32 px=u*c.w,a=arch(px);
        const S32 row=ll_round(4.f*v);
        const F32 py=row==0?c.h-.5f:row==1?middle+84.f*a:row==2?middle:row==3?middle-90.f*a:.5f;
        return LLVector2(c.x+llclamp(px,.5f,c.w-.5f),c.y+py);
    });
    if(open<.06f)return;
    // Something seen through the opening: only what the lids leave free.
    const auto through=[&](const Cut& art,F32 px,F32 py,F32 halfWide,F32 halfTall,bool round,F32 lean,const LLColor4& colour)
    {
        const F32 lc=std::cos(lean),ls=std::sin(lean);
        mArt.weave(18,2,colour,[&](F32 u,F32 v)
        {
            const F32 a=2.f*u-1.f,h=halfTall*(round?std::sqrt(llmax(0.f,1.f-a*a)):1.f),at=px+a*halfWide;
            const F32 top=llmin(llmax(py-h,upper(at)+1.f),py+h),low=llmax(top,llmin(py+h,lower(at)-1.f));
            return place(at,mixed(low,top,v));
        },[&](F32 u,F32 v,const LLVector2& where)
        {
            // Back into the painting from where the knot came to lie.
            const F32 ox=where.mV[VX]-x,oy=where.mV[VY]-y;
            const F32 a=((ox*cs+oy*sn)/k+.5f*c.w-px)/halfWide,b=((ox*sn-oy*cs)/k+middle-py)/halfTall;
            const F32 p=a*lc-b*ls,q=a*ls+b*lc;
            return LLVector2(art.x+llclamp((.5f+.5f*p)*art.w,.5f,art.w-.5f),art.y+llclamp((.5f+.5f*q)*art.h,.5f,art.h-.5f));
        });
    };
    const F32 radius=wide2*c.w*.5f,px=.5f*c.w+lookX*70.f,py=middle+2.f-lookY*34.f;
    through(iris,px,py,radius,radius,true,spin,LLColor4(tint.mV[0],tint.mV[1],tint.mV[2],alpha));
    const LLColor4 black(1.f,1.f,1.f,alpha);
    const F32 deep=px+lookX*9.f;
    if(pupil==1)through(Art::bar,deep,py,radius*.62f,radius*(.13f+.15f*grown),false,0.f,black);
    else if(pupil==2)for(F32 side:{-1.f,1.f})through(Art::slit,deep+side*radius*.27f,py,radius*(.07f+.09f*grown),radius*.60f,false,0.f,black);
    else if(pupil==3)through(Art::slit,deep,py,radius*(.26f+.20f*grown),radius*(.30f+.20f*grown),false,0.f,black);
    else through(Art::slit,deep,py,radius*(.10f+.16f*grown),radius*.74f,false,0.f,black);
    // The upper lid shades it.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const F32 thick=llmin(40.f,80.f*open);
    for(S32 i=0;i<12;++i)
    {
        const F32 a=40.f+510.f*i/12.f,b=40.f+510.f*(i+1)/12.f;
        const auto corner=[&](F32 at,bool down)
        {
            const F32 top=upper(at),low=llmin(lower(at),top+thick*arch(at));
            const LLVector2 spot=place(at,down?low:top);
            gGL.color4fv((ink%(down?0.f:.86f*alpha)).mV);gGL.vertex2f(spot.mV[VX],spot.mV[VY]);
        };
        corner(a,false);corner(b,false);corner(b,true);corner(a,false);corner(b,true);corner(a,true);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::drawEyes()
{
    const F32 to=sliderAt()*mLength,k=pullScale();
    for(S32 i=0;i<eyeCount;++i)
    {
        const auto& e=eyes[i];
        const Rim r=rim(e.at);
        // They open once there is room, one after another, and shut before the slider.
        const F32 late=mMotion?unit((mArrive-1.7f-.17f*i)/.5f):1.f;
        F32 open=ease((to-e.at-62.f)/76.f)*ease(late);
        const F32 room=.62f*(r.gap+8.f)/llmax(1.f,.54f*e.wide);
        if(open<.02f || room<.3f)continue;
        const F32 wide=e.wide*llmin(1.f,room)*k*1.30f;
        const LLVector2 at=lip(r,mixed(0.f,8.f+r.gap,e.in));
        F32 lookX=.25f*drift(.31f*mAge,F32(i)),lookY=.3f*drift(.27f*mAge,F32(i)+4.f),grown=.22f;
        if(mMotion)
        {
            // Each blinks to a beat of its own.
            const F32 beat=mAge/(3.7f+2.9f*chance(i,1))+chance(i,2),since=(beat-std::floor(beat))*(3.7f+2.9f*chance(i,1));
            open*=1.f-(since<.20f?std::sin(F_PI*since/.20f):0.f);
            open*=1.f-.93f*unit(3.f*mSquint[i]);
            if(mPointing)
            {
                const F32 dx=mMouseX-at.mV[VX],dy=mMouseY-at.mV[VY],away=std::hypot(dx,dy);
                const F32 eager=unit(1.25f-away/(620.f*mScale)),reach=llmax(60.f*mScale,away);
                const F32 cs=std::cos(e.turn),sn=std::sin(e.turn);
                lookX=mixed(lookX,(dx*cs+dy*sn)/reach,eager);lookY=mixed(lookY,(dy*cs-dx*sn)/reach,eager);
                grown=mixed(.20f,.75f,unit(1.f-away/(260.f*mScale)));
            }
            // They see the slider coming.
            open=llmin(1.f,open*(1.f+.16f*unit(mHover[Pull])));
        }
        const auto& iris=e.kind==1?Art::ember:Art::iris;
        const F32 v=.92f;
        gaze(at.mV[VX],at.mV[VY],wide,e.turn,open,lookX,lookY,iris,grown,.6f*i,e.kind,.36f,LLColor4(v,v,v,1.f),1.f);
        SignatureRest::glow(at.mV[VX],at.mV[VY],.5f*wide,.36f*wide,rose%(.13f*open));
    }
}

// One arm of it: the painting laid along a spine that never rests. lean draws
// it after something, more the further out along it. axis is where the middle
// of the arm runs in the painting, tapers whether its ends can be cut close.
void Hud::limb(const Cut& c,F32 axis,bool tapers,const Knot* spine,S32 knots,const Reach& r,Limb* kept)
{
    if(r.grown<.03f || r.alpha<.01f)return;
    constexpr S32 count=34;
    std::array<LLVector2,count+1> spots,side;
    for(S32 i=0;i<=count;++i)
    {
        const F32 t=F32(i)/count*r.grown,dist=t*(knots-1);
        const S32 j=llmin(S32(dist),knots-2);
        const F32 q=dist-j;
        const auto &a=spine[llmax(0,j-1)],&b=spine[j],&d=spine[j+1],&e=spine[llmin(j+2,knots-1)];
        const auto spline=[q](F32 a0,F32 a1,F32 a2,F32 a3)
        {
            return a1+.5f*q*((a2-a0)+q*((2.f*a0-5.f*a1+4.f*a2-a3)+q*(3.f*(a1-a2)+a3-a0)));
        };
        // A pulse of tension travels out from the anchored root. The last
        // joint has extra curl, most of all as it withdraws.
        const F32 wave=1.86f*r.time-6.8f*t,sway=r.bend*t*(.55f+.45f*t);
        const F32 dx=sway*(std::cos(wave)+.34f*std::sin(3.2f*r.time+9.f*t)+.79f*r.excited);
        const F32 dy=sway*(.72f*std::sin(wave+.84f)+.44f*std::cos(9.f*t-2.2f*r.time)-r.excited);
        const F32 x=spline(a.x,b.x,d.x,e.x)+dx,y=spline(a.y,b.y,d.y,e.y)+dy;
        spots[i]=LLVector2(r.x+r.sx*x+r.leanX*t*t,r.y-r.sy*y+r.leanY*t*t);
    }
    for(S32 i=0;i<=count;++i)
    {
        const LLVector2 way=spots[llmin(i+1,count)]-spots[llmax(0,i-1)];
        side[i]=LLVector2(-way.mV[VY],way.mV[VX]);side[i].normalize();
    }
    const F32 thick=r.thick*(.55f+.45f*r.grown)*(1.f+.05f*std::sin(2.4f*r.time)+.10f*r.excited);
    // The painting is cut close to the arm, so a tight curl does not fold over itself.
    const auto reach=[&](F32 u,F32 v){return (v<.5f?-(1.f-axis):axis)*(tapers?1.06f-.92f*u:1.f)*std::abs(2.f*v-1.f);};
    const auto lay=[&](F32 ox,F32 oy,const LLColor4& tint)
    {
        mArt.weave(count,2,tint,[&](F32 u,F32 v)
        {
            const S32 i=ll_round(u*count);
            const F32 w=thick*reach(u,v)*(r.flip?-1.f:1.f);
            return LLVector2(spots[i].mV[VX]+side[i].mV[VX]*w+ox,spots[i].mV[VY]+side[i].mV[VY]*w+oy);
        },[&](F32 u,F32 v,const LLVector2&)
        {
            return LLVector2(c.x+llclamp(u*c.w,.5f,c.w-.5f),c.y+llclamp((axis-reach(u,v))*c.h,.5f,c.h-.5f));
        });
    };
    lay(.10f*thick,-.24f*thick,ink%(.42f*r.alpha));
    lay(0.f,0.f,LLColor4(1.f,1.f,1.f,r.alpha));
    if(r.excited>.02f){Bright on;lay(0.f,0.f,LLColor4(1.f,.70f,.74f,.20f*r.excited*r.alpha));}
    if(!kept)return;
    for(S32 k=0;k<Limb::Points;++k)
    {
        const S32 i=k*count/(Limb::Points-1);
        kept->x[k]=spots[i].mV[VX];kept->y[k]=spots[i].mV[VY];kept->r[k]=.5f*thick*(1.f-.85f*i/count);
    }
    kept->out=true;
}

// Their spines are drawn from the teeth outward, y down.
constexpr Knot bony[]={{-34,-6},{6,-10},{46,-24},{84,-25},{110,-4},{118,30}};
constexpr Knot watching[]={{-30,16},{4,6},{42,-12},{76,-44},{94,-88},{84,-126},{54,-138},{34,-120},{42,-100},{58,-102}};
constexpr Knot hooked[]={{-30,-6},{16,6},{58,26},{90,60},{94,100},{72,124},{46,118},{40,98},{54,88}};
constexpr Knot thin[]={{-26,8},{22,-6},{64,-10},{104,4},{140,8},{166,-10},{166,-36},{146,-44},{134,-32}};
constexpr Knot great[]={{-40,-26},{4,2},{52,24},{104,26},{148,0},{160,-42},{138,-74},{104,-74},{92,-50},{108,-36}};

void Hud::drawArms()
{
    const F32 s=mScale,time=mMotion?mAge+.35f*mShiver.value:3.f;
    for(auto& kept:mArm)kept.out=false;
    const auto arm=[&](S32 i,const Cut& c,F32 axis,bool tapers,const auto& spine,F32 thick,F32 bend,F32 rest,bool flip)
    {
        const F32 force=unit(mResponse[i].value);
        // At rest only the end of each hangs out. It reaches when something calls it.
        const F32 grown=mFree[i]*mixed(rest,1.f,force)*(1.f-.80f*unit(mFlinch[i].value));
        if(grown<.03f)return;
        const Rim r=rim(roots[i].at);
        const LLVector2 from=lip(r,.42f*r.gap);
        const F32 sx=llmin(.95f*s,(mW-from.mV[VX]-8.f)/200.f),sy=llmin(.95f*s,1.2f*mDrop);
        limb(c,axis,tapers,spine,S32(std::size(spine)),{from.mV[VX],from.mV[VY],sx,sy,thick*llmin(sx,sy),grown,time+2.7f*i,force,bend,
            mLeanX[i].value,mLeanY[i].value,ease(4.f*mFree[i]),flip},&mArm[i]);
    };
    arm(1,Art::gazer,.5f,true,watching,27.f,11.f,.62f,true);
    arm(3,Art::suckers,.52f,true,thin,20.f,14.f,.60f,true);
    arm(0,Art::finger,.47f,false,bony,24.f,6.f,.66f,false);
    arm(2,Art::barbs,.44f,true,hooked,30.f,12.f,.60f,false);
    arm(4,Art::suckers,.52f,true,great,36.f,15.f,.64f,true);
}

// Four long fingers hold on to the far side of the teeth.
void Hud::drawHand()
{
    const F32 out=unit(mGrip.value),k=pullScale();
    mGrasp=LLVector2(-999.f,-999.f);
    if(out<.02f)return;
    const Rim r=rim(wrist.at);
    // It comes from deep in the dark, and the denim and the teeth cover its wrist.
    const LLVector2 at=lip(r,mixed(62.f,18.f,out));
    const Pose p{at.mV[VX],at.mV[VY],78.f*k,F_PI*.5f+(mMotion?.035f*drift(.7f*mAge,3.f):0.f)};
    mGrasp=spot(Art::hand,p,.5f,.4f);
    const F32 beat=mMotion?std::fmod(mAge,6.3f):9.f,tense=unit(mHover[Pull]);
    const auto fingers=[&](F32 u,F32 v,F32& a,F32& b)
    {
        // They drum, one after another, and dig in when the slider comes.
        const F32 n=llclamp(4.f*u-.5f,0.f,3.f),drum=unit(1.f-std::abs(beat-.35f-.13f*n)/.13f);
        const F32 low=unit((.66f-v)/.60f);
        b+=k*low*(7.f*ease(drum)-5.f*tense);a+=k*low*(1.2f*std::sin(1.3f*mAge+1.7f*n)+2.f*tense*(1.5f-n)*.5f);
    };
    {
        Pose cast=p;
        cast.x+=2.f*k;cast.y-=5.f*k;
        warp(mArt,Art::hand,cast,8,6,ink%(.5f*out),fingers);
    }
    warp(mArt,Art::hand,p,8,6,LLColor4(1.f,1.f,1.f,ease(3.f*out)),fingers);
}

// Zipped up, something still finds its way out between two teeth.
void Hud::drawPeek()
{
    const F32 sealed=ease((mShown-.7f)/.3f),come=unit(mPeek.value);
    if(sealed<.01f || !mMotion)return;
    const F32 s=mScale,d=mDrop,right=390.f*gather()*s,time=mAge;
    constexpr Knot wisp[]={{-6,0},{16,3},{36,-3},{48,-14},{50,-27},{43,-32},{36,-28},{38,-21}};
    const Reach tip{right-3.f*s,mH-151.f*d,.95f*s,.95f*d,11.f*s,.62f+.2f*std::sin(.7f*time),time,.3f*come,5.f,0.f,0.f,sealed,true};
    limb(Art::suckers,.52f,true,wisp,S32(std::size(wisp)),tip);
    if(come<.03f)return;
    const F32 y=mH-mPeekY*d,dx=mMouseX-right,dy=mMouseY-y,lean=llmin(.6f,60.f*s/llmax(1.f,std::hypot(dx,dy)));
    SignatureRest::glow(right,y,24.f*s,52.f*d,rose%(.30f*come*sealed));
    const Reach arm{right-6.f*s,y-6.f*d,1.5f*s,1.5f*d,17.f*s,come,time+1.7f,.8f,6.f,dx*lean,dy*lean,sealed,true};
    limb(Art::gazer,.5f,true,wisp,S32(std::size(wisp)),arm,&mArm[Arms]);
}

// How it feels. Each tip bends towards the pointer, and a tool in hand wakes
// the arms at its height.
void Hud::being(F32 dt)
{
    const F32 depth=sliderAt()*mLength,range=200.f*mScale;
    const auto rowHeat=[&](S32 i){return i==Tools?mHover[i]:llmax(mHover[i],mHover[Pin+i]);};
    const F32 high=llmax(rowHeat(Inventory),llmax(rowHeat(Outfits),rowHeat(Light)));
    const F32 middle=llmax(rowHeat(Photo),rowHeat(Chat)),low=llmax(rowHeat(People),rowHeat(Tools));
    const F32 heat[]={high,high,middle,llmax(middle,.6f*low),low};
    // The pointer by the teeth, and how far down it is.
    F32 close=1.e9f,where=mYawnAt;
    if(mPointing && mMotion)for(S32 i=0;i<Rims;i+=2)
    {
        const LLVector2 at=lip(mRims[i],.5f*mRims[i].gap);
        const F32 dx=mMouseX-at.mV[VX],dy=mMouseY-at.mV[VY],gap=dx*dx+dy*dy;
        if(gap<close){close=gap;where=(Head+mLength+Tail)*i/(Rims-1)-Head;}
    }
    const bool by=std::sqrt(close)<46.f*mScale;
    if(by)mYawnAt+=(where-mYawnAt)*(mYawn.value<.05f?1.f:1.f-std::exp(-dt*7.f));
    mTick+=dt;mHide=llmax(0.f,mHide-dt);
    for(auto& shut:mSquint)shut=llmax(0.f,shut-dt);
    const F32 grip=ease((depth-wrist.from)/wrist.span);
    if(mMotion && grip<mGripFree && mGripFree==1.f && grip<1.f)sound("needle");
    mGripFree=grip;
    // After the theme opens, everything takes a moment to dare.
    const F32 dare=mMotion?ease((mArrive-1.25f)/1.1f):1.f;
    for(S32 i=0;i<Arms;++i)
    {
        const F32 free=ease((depth-roots[i].from)/roots[i].span)*mixed(1.f,dare,unit(2.6f-mArrive));
        if(mMotion && free<mFree[i] && free<1.f && mFree[i]==1.f && mTick>.09f){sound("needle");mTick=0.f;}
        mFree[i]=free;
        if(!mMotion || free<.01f)
        {
            mLeanX[i].snap(0.f);mLeanY[i].snap(0.f);
            mFlinch[i].snap(0.f);mResponse[i].snap(0.f);
            continue;
        }
        // A moving root tows the arm out of the lining. The tapered tip
        // is the last part to settle, both on a tug and on a miss.
        F32 leanX=llclamp(mGather.velocity*6.f,-13.f,13.f)*mScale,leanY=0.f;
        mFlinch[i].step(0.f,dt,34.f,6.5f);
        const auto& kept=mArm[i];
        F32 beside=0.f;
        if(mPointing && kept.out)
        {
            const F32 dx=mMouseX-kept.x.back(),dy=mMouseY-kept.y.back(),gap=llmax(1.f,std::hypot(dx,dy));
            beside=unit(1.f-gap/range);
            const F32 pull=40.f*mScale*beside*llmin(1.f,gap/(70.f*mScale))*(1.f-unit(mFlinch[i].value));
            leanX+=dx/gap*pull;leanY=dy/gap*pull;
        }
        const F32 stiffness=155.f+12.f*i;
        mLeanX[i].step(leanX,dt,stiffness,17.f);
        mLeanY[i].step(leanY,dt,stiffness,17.f);
        // Now and then one stretches for no reason you will ever know.
        const F32 beat=mAge/(9.f+3.f*i)+chance(i,7),idle=std::pow(unit(std::sin(F_TWO_PI*beat)),6.f);
        mResponse[i].step(llmax(llmax(heat[i],.55f*idle),llmax(.95f*beside,.9f*unit(1.f-1.4f*mKnock))),dt,46.f,10.f);
    }
    if(!mMotion)
    {
        for(auto* spring:{&mShiver,&mPeek,&mYawn,&mWatch})spring->snap(0.f);
        mGrip.snap(grip);mShy=0.f;return;
    }
    mYawn.step(by?1.f:0.f,dt,60.f,11.f);
    mGrip.step(mHide>0.f?0.f:grip*dare,dt,mHide>0.f?190.f:34.f,mHide>0.f?22.f:9.f);
    mWatch.step(llmax(mHover[Look],mSampling?1.f:0.f),dt,90.f,13.f);
    mShiver.step(0.f,dt,300.f,9.f);
    mShy=llmax(0.f,mShy-dt);
    const F32 y=(mH-mMouseY)/mDrop;
    const bool near_=mPointing && mShown>.92f && mShy<=0.f && mMouseX<130.f*mScale && y>60.f && y<600.f;
    if(near_)mPeekY+=(y-mPeekY)*(1.f-std::exp(-dt*5.f));
    mPeek.step(near_?1.f:0.f,dt,70.f,11.f);
}

// A click that lands on no control. An eye squeezes shut, the hand is gone at
// once, an arm snatches itself back into the dark and the others shudder. A
// letter only hops.
bool Hud::touch(S32 x,S32 y)
{
    if(!mMotion || !mFocused || mOwner!=gAgentID)return false;
    const F32 px=F32(x),py=F32(y),s=mScale;
    const auto shudder=[&](F32 most)
    {
        for(auto& flinch:mFlinch)if(flinch.value<.28f)flinch.velocity=llmax(flinch.velocity,most);
        mShiver.velocity+=16.f;
        sound("needle");
    };
    const auto on=[&](const Limb& kept)
    {
        if(!kept.out)return false;
        for(S32 k=0;k+1<Limb::Points;++k)
        {
            // The nearest point of this stretch of the arm.
            const F32 ax=kept.x[k],ay=kept.y[k],bx=kept.x[k+1]-ax,by=kept.y[k+1]-ay;
            const F32 along=unit(((px-ax)*bx+(py-ay)*by)/llmax(.01f,bx*bx+by*by));
            const F32 dx=px-ax-bx*along,dy=py-ay-by*along,girth=llmax(kept.r[k],kept.r[k+1])+9.f*s;
            if(dx*dx+dy*dy<girth*girth)return true;
        }
        return false;
    };
    bool struck=false;
    for(S32 i=0;i<Arms;++i)if(on(mArm[i]))
    {
        // Recoil peaks about 180 ms after contact and runs through the
        // remaining arms without popping them to a new length.
        mFlinch[i].velocity=11.f*(1.f-unit(mFlinch[i].value));
        struck=true;
    }
    if(on(mArm[Arms])){mShy=1.8f;struck=true;}
    if(struck){shudder(3.f);return true;}
    if(std::hypot(px-mGrasp.mV[VX],py-mGrasp.mV[VY])<44.f*s){mHide=2.6f;shudder(2.f);return true;}
    for(S32 i=0;i<eyeCount;++i)
    {
        const Rim r=rim(eyes[i].at);
        const LLVector2 at=lip(r,mixed(0.f,8.f+r.gap,eyes[i].in));
        if(std::hypot(px-at.mV[VX],py-at.mV[VY])>.62f*eyes[i].wide*s)continue;
        for(S32 j=llmax(0,i-1);j<=llmin(eyeCount-1,i+1);++j)mSquint[j]=j==i?1.5f:.5f;
        shudder(1.6f);
        return true;
    }
    const F32 lx=px/llmax(.01f,gather()*s),ly=(mH-py)/mDrop;
    if(lx>22.f && lx<286.f && ly>30.f && ly<94.f && rowAlpha(0.f)>.5f)
    {
        mLetter[lx<95.f?0:lx<164.f?1:lx<237.f?2:3].velocity+=11.f;
        mWind+=4.f;
        sound("focus");
        return true;
    }
    return false;
}
