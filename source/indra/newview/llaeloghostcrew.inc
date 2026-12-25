// SPDX-License-Identifier: LGPL-2.1-only
// The company of GHOSTLIGHT: ten blank bodies that hold your tools, and
// everything they stand on, hang from and pull at.

const LLColor4 cream=rgb(0xfff4d8),mint=rgb(0xb4ffec),gold=rgb(0xe6bd6c),coral=rgb(0xff8a80),deep=rgb(0x0a1a3c),letters=rgb(0xf6e3b6);
constexpr U32 LIGHT[]={0xf4fffc,0xf1f4ff,0xfff4f3,0xf0fffd,0xfffbea,0xf4fbff}; // the skin of each body
constexpr F32 FACE[][3]={{.46f,.42f,1.f},{.47f,.38f,.80f},{.49f,.44f,1.02f},{.47f,.44f,.86f},{.49f,.42f,1.f},{.46f,.52f,.88f}};
struct Hat {const Sprite* art;F32 wide,at,turn;bool low;};
const Hat HATS[]={{&Art::Tophat,.58f,-.02f,.05f,false},{&Art::Usher,.44f,.03f,0.f,false},{&Art::Beret,.64f,.05f,-.12f,false},{&Art::Post,.66f,.05f,0.f,false},
    {&Art::Bow,.42f,.07f,0.f,true},{&Art::Helmet,.70f,.06f,0.f,false},{&Art::Cap,.74f,.03f,.05f,false},{&Art::Crown,.62f,.10f,0.f,true}};
// What each of the ten holds, how tall it is and how far down; and what is on its head.
struct Holds {S32 prop;F32 tall,down;S32 hat;};
constexpr Holds HOLDS[]={{9,.70f,.02f,0},{8,.62f,.06f,1},{7,.52f,0.f,2},{0,.62f,.02f,-1},{1,.62f,.02f,-1},{2,.54f,-.02f,3},{3,.64f,.08f,4},{4,.64f,.02f,-1},{5,.62f,.02f,5},{6,.62f,.03f,6}};
constexpr S32 WARDROBE[]={0,7,4,2};
enum : S32 {TheMail=5,TheFolk=6,TheLens=7,TheMoon=9,TheKid=10,Wisp=11};
inline LLColor4 dimmed(const LLColor4& c,F32 d)
{
    const F32 k=.93f*unit(d);
    return LLColor4(c.mV[0]*(1.f-.984f*k),c.mV[1]*(1.f-.949f*k),c.mV[2]*(1.f-.871f*k),c.mV[3]);
}

// ---------------------------------------------------------------- the six in the world
void Hud::place(F32 dt)
{
    const auto& me=AeloTrio::seen();
    auto* camera=LLViewerCamera::getInstance();
    if(mGo[Ring].x<.01f || mGo[Shown].to<.5f)
    {
        LLVector3 left=camera->getLeftAxis();
        left.mV[VZ]=0.f;
        if(left.normalize()>.05f){mAcross=left;mAhead=LLVector3(left.mV[VY],-left.mV[VX],0.f);}
    }
    const bool stood=me.feet.x!=0. || me.feet.y!=0.;
    const bool wanted=(mCarry || mSight) && !mGone && glass() && stood;
    if(wanted)
    {
        // Somewhere on the floor you can see, one try at a time.
        S32 next=None;
        for(S32 i=0;i<6 && next==None;++i)if(!mSpirit[i].placed)next=i;
        if(next!=None && (++mTries<50 || mTries%5==0))
        {
            auto& s=mSpirit[next];
            AeloTrio::Show::Spot at;
            bool good=false;
            if(mTries<360)good=AeloTrio::floorAt(wide()*any(.05f,.95f),high()*any(.40f,.97f),18.f,at);
            else
            {
                const F32 a=any(0.f,F_TWO_PI),r=any(3.f,6.f);
                at={me.feet.x+r*std::cos(a),me.feet.y+r*std::sin(a),me.feet.z};good=true;
            }
            if(good && std::hypot(at.x-me.feet.x,at.y-me.feet.y)<1.6)good=false;
            // Nor so close to the camera that it fills the picture.
            if(F32 x=0.f,y=0.f,metre=0.f,away=0.f;good && mTries<200 && AeloTrio::project(at,x,y,metre,away) && away<.85f*me.away)good=false;
            for(const auto& o:mSpirit)if(good && o.placed && std::hypot(o.at.x-at.x,o.at.y-at.y)<1.5)good=false;
            if(good){s.at=at;s.placed=true;s.lost=mNow;mTries=llmin(mTries,40);}
        }
    }
    else mTries=0;
    const F32 ring=unit(mGo[Ring].x),blend=1.f-std::exp(-5.f*dt);
    const Spot lamp=lampAt();
    for(S32 i=0;i<6;++i)
    {
        auto& s=mSpirit[i];
        const F32 a0=i*F_TWO_PI/6.f+.40f*mDance,a=a0-.42f*std::cos(a0);
        const F32 side=-2.1f*std::cos(a)-.12f*std::sin(.3f*mDance),front=-1.3f*std::sin(a),up=.09f*std::abs(std::sin(2.05f*mDance+i));
        const AeloTrio::Show::Spot dance={me.feet.x+mAcross.mV[VX]*side+mAhead.mV[VX]*front,me.feet.y+mAcross.mV[VY]*side+mAhead.mV[VY]*front,me.feet.z+up};
        s.now=s.at;
        if(!s.placed)s.now=dance;
        else if(ring>.001f)s.now={s.at.x+(dance.x-s.at.x)*ring,s.at.y+(dance.y-s.at.y)*ring,s.at.z+(dance.z-s.at.z)*ring};
        F32 metre=0.f;
        s.here=(s.placed || ring>.5f) && AeloTrio::project(s.now,s.x,s.y,metre,s.away) && s.x>-80.f && s.x<wide()+80.f && s.y>0.f && s.y<high()+400.f;
        s.h=s.here?TALL[i]*metre:0.f;
        if(s.here)s.lost=mNow;
        if(s.placed && ring<.01f && (std::hypot(s.at.x-me.feet.x,s.at.y-me.feet.y)>24. || mNow-s.lost>12.))s.placed=false;
        const F32 seen=!s.placed?0.f:mSight?1.f:mCarry && s.here?unit(1.55f-apart(s.x,s.y-.5f*s.h,lamp.x,lamp.y)/llmax(60.f,mGo[Reach].x)):0.f;
        s.see+=(seen-s.see)*blend;
        s.glow.to=s.found?1.f:0.f;s.bow.to=s.swing.to=0.f;
        s.bow.go(dt,mMotion);s.glow.go(dt,mMotion);s.swing.go(dt,mMotion);
    }
}

// ---------------------------------------------------------------- every ghost, every moment
void Hud::crew(F32 dt)
{
    const S32 beat=S32(std::floor(1.3f*mDance));
    const bool bar=beat!=mBeat,idle=mT-mStirred>13.f && !mShow && !mBusy && !mCarry && !mSight && !mOpen && mSay->getText().empty();
    mBeat=beat;
    for(auto& g:mGhost)
    {
        moveGhost(g,dt,idle);
        if(bar && mFinale && mShow && mGo[Shut].to<.5f && g.i<10 && (beat+g.i)%2==0){g.mo.to=1.f;g.sing=mT+.5f;g.happy=mT+.5f;}
    }
    if(idle && !mSlept){mSlept=true;if(mMotion)sound("yawn");}
    if(!idle)mSlept=false;
}
void Hud::moveGhost(Ghost& g,F32 dt,bool idle)
{
    const F32 dark=unit(mGo[Dark].x),z0=stage(),bob=mMotion?1.f:0.f;
    const Spot lamp=lampAt();
    const bool crew=g.i<10,hot=crew && mHot==Crew+g.i;
    F32 tx=g.x.x,ty=g.y.x,lookx=mCovered?g.x.x:mPX,looky=mCovered?g.y.x-40.f:mPY,w=9.f,zt=1.f;
    if(crew && (g.mode==Home || g.mode==Perch))
    {
        // It looks over the upper edge of its window, when there is room.
        const bool perch=g.open && mMotion && g.wy>74.f && g.wy<high()-120.f && !mFraming && !mBusy;
        if(perch && g.mode!=Perch){g.mode=Perch;g.sq.hit(4.f);}
        if(!perch && g.mode==Perch){g.mode=Home;g.sq.hit(3.f);if(!g.open)sound("hee",g.i%2);}
    }
    if(crew && g.mode==Home)
    {
        tx=bx(g.hx);ty=by(EDGE)-47.f*z0+bob*2.4f*std::sin(1.5f*mT+g.ph);
        if(!g.on || mGo[Rise].to<.5f)ty=high()+90.f;
        if(hot || mT<g.up || g.open)ty-=17.f*z0;
        if(mShow && mGo[Foot].to>.5f)ty-=bob*13.f*llmax(0.f,std::sin(4.1f*mDance+.5f*F_PI*g.i));
        ty+=9.f*g.dream;
    }
    else if(g.mode==Perch){tx=llclamp(g.wx+58.f+13.f*(g.i%3),30.f,wide()-30.f);ty=g.wy-18.f+bob*1.6f*std::sin(1.5f*mT+g.ph);zt=.80f;w=20.f;}
    else if(g.mode==Haul)
    {
        const F32 c=fraction(1.55f*mT+.37f*g.i);
        tx=g.rx;ty=mixed(300.f,420.f,c<.6f?ramp(0.f,.6f,c):1.f-ramp(.6f,1.f,c));w=11.f;
        g.lean.to=.12f*std::sin(9.f*mT+g.i);
        if(c<.08f && !g.pulled){g.pulled=true;g.sq.hit(3.f);}
        if(c>.5f)g.pulled=false;
    }
    else if(g.mode==Grab)
    {
        const F32 hx=bx(g.hx),hy=by(EDGE)-47.f*z0;
        if(!g.popped && apart(mPX,mPY,hx,hy)<150.f)
        {
            // It holds on for as long as it can.
            tx=mixed(hx,mPX,.5f);ty=mixed(hy,mPY,.5f);w=30.f;
            g.sq.x=mixed(g.sq.x,unit(std::abs(mPY-hy)/g.h*.62f),.5f);g.sq.v=0.f;
            g.lean.to=llclamp((mPX-hx)/g.h*1.15f,-1.5f,1.5f);
        }
        else
        {
            if(!g.popped){g.popped=true;g.sq.v=-9.f;sound("boing",1);sound("whee",g.i%3);}
            tx=mPX;ty=mPY+14.f;w=15.f;
            g.lean.to=llclamp(-.0011f*mVX,-1.f,1.f);g.tail.to=llclamp(-.0016f*mVX,-1.4f,1.4f);
        }
    }
    if(g.mode==Fly)
    {
        g.vy+=260.f*dt;g.vx*=std::exp(-.7f*dt);
        g.x.x+=g.vx*dt;g.y.x+=g.vy*dt;g.rot+=.004f*g.vx*dt;
        const auto bounce=[&](F32& v,F32 squash){v*=-.74f;g.sq.hit(squash);sound("boing",S32(any(0.f,2.99f)));};
        if((g.x.x<36.f && g.vx<0.f) || (g.x.x>wide()-36.f && g.vx>0.f))bounce(g.vx,5.f);
        if((g.y.x<44.f && g.vy<0.f) || (g.y.x>by(EDGE-20.f) && g.vy>0.f))bounce(g.vy,-6.f);
        g.wide=mT+.3f;
        if(mT-g.free>1.7f || !mMotion)
        {
            g.mode=Home;g.happy=mT+1.2f;g.rot=std::remainder(g.rot,F_TWO_PI);g.x.v=g.vx;g.y.v=g.vy;
            sound("hee",g.i%2);
        }
        g.lean.to=llclamp(-.0006f*g.vx,-.7f,.7f);g.tail.to=llclamp(-.001f*g.vx,-1.f,1.f);
    }
    if(g.i==TheKid)
    {
        const auto& folk=mGhost[TheFolk];
        g.on=folk.on;zt=1.f;
        if(mCarry){tx=mWispX+(lamp.x>mPX?46.f:-46.f)*z0+4.f*std::sin(2.f*mT);ty=mWispY+16.f+5.f*std::sin(2.4f*mT);w=5.5f;zt=.9f;}
        else {tx=folk.x.x+34.f*z0;ty=folk.y.x+14.f*z0;}
    }
    if(g.i==Wisp)
    {
        g.on=true;
        if(mCarry)
        {
            const F32 pull=1.f-std::exp(-9.f*dt);
            mWispX+=(lamp.x+(mPX<220.f?62.f:-62.f)*z0-mWispX)*pull;mWispY+=(lamp.y+10.f+6.f*std::sin(2.1f*mT)-mWispY)*pull;
            tx=mWispX;ty=mWispY;w=30.f;
        }
        else {tx=mGo[LampX].x+llclamp(.005f*(mPX-.5f*wide()),-3.f,3.f);ty=mGo[LampY].x+LAMP*lampSize()*.60f;w=40.f;mWispX=tx;mWispY=ty;}
    }
    if(g.mode!=Fly)
    {
        g.x.to=tx;g.y.to=ty;g.x.w=g.y.w=w;
        g.x.go(dt,mMotion);g.y.go(dt,mMotion);
        g.rot*=std::exp(-5.f*dt);
        if(g.mode!=Grab && g.mode!=Haul)
        {
            g.lean.to=llclamp(-.0012f*g.x.v,-.8f,.8f)+(hot?llclamp(.004f*(mPX-g.x.x),-.14f,.14f):0.f);
            g.tail.to=llclamp(-.002f*g.x.v,-1.3f,1.3f)+(mShow?.5f*std::sin(4.1f*mDance+g.i):0.f);
        }
    }
    g.z.to=zt;g.z.go(dt,mMotion);
    g.sq.to=0.f;
    if(!(g.mode==Grab && !g.popped))g.sq.go(dt,mMotion);
    g.sq.x=llclamp(g.sq.x,-.42f,1.1f);
    g.lean.go(dt,mMotion);g.tail.go(dt,mMotion);
    if(hot && !g.was)
    {
        sing(g);g.sq.hit(3.4f);g.dream=0.f;
        if(g.i==TheMail && mNews.unread>0)g.wave=mT;
    }
    g.was=hot;
    // Somebody close by looks at whoever is singing. In the dark they all look at the lamp.
    if(!hot)for(const auto& o:mGhost)if(&o!=&g && o.i<10 && mT<o.sing-.05f && std::abs(o.hx-g.hx)<200.f){lookx=o.x.x;looky=o.y.x;break;}
    if(mCarry && crew){lookx=lamp.x;looky=lamp.y;}
    if(g.mode==Haul){lookx=g.x.x;looky=-200.f;}
    const F32 dx=lookx-g.x.x,dy=looky-g.y.x,far_=llmax(1.f,std::hypot(dx,dy)),much=llmin(1.f,far_/60.f);
    g.lx.to=dx/far_*much;g.ly.to=dy/far_*much;
    g.lx.go(dt,mMotion);g.ly.go(dt,mMotion);
    if(g.sing>-9.f && mT>g.sing)g.mo.to=0.f;
    g.mo.go(dt,mMotion);
    if(mT>g.blink){g.lid=mMotion?0.f:1.f;g.blink=mT+any(1.4f,5.f);}
    g.lid=llmin(1.f,g.lid+7.f*dt);
    if(tools[llclamp(g.i,0,9)]==Outfits && g.i<10)
    {
        // It cannot decide what to wear.
        const F32 e=(mT+3.f)/4.2f;
        if(const S32 now=S32(e);mMotion && now!=g.dress){if(g.dress>=0)g.sq.hit(2.6f);g.dress=now;}
        g.hat=mMotion?1.f-.35f*(1.f-ramp(0.f,.1f,fraction(e))):1.f;
    }
    // Light falls on them, or it does not.
    const F32 lit=mCarry || mSight?unit(1.35f-apart(g.x.x,g.y.x,lamp.x,lamp.y)/llmax(40.f,1.05f*mGo[Reach].x)):1.f,soft=1.f-std::exp(-7.f*dt);
    if(g.i==Wisp)g.shade=0.f;
    else
    {
        g.shade+=((mSight?.25f:dark*(1.f-lit))-g.shade)*soft;
        const F32 alone=mGo[Lonely].x;
        if(alone>.2f && crew)g.shade=llmax(g.shade,(1.f-unit(1.4f-std::abs(g.x.x-bx(.5f*WIDE))/420.f)-.2f*mGo[Foot].x)*.7f*alone*(1.f-unit(mGo[Foot].x)));
    }
    if(crew)
    {
        const bool nap=mMotion && g.on && g.mode==Home && mT>g.happy && (idle || (g.i==TheMoon && !hot && !g.open && !mShow && !mCarry && !mBusy));
        g.dream+=((nap?1.f:0.f)-g.dream)*(1.f-std::exp(-dt*(nap?1.2f:9.f)));
    }
}

// ---------------------------------------------------------------- painting a ghost: one blank body, everything else is alive
void Hud::ghost(const Ghost& g)
{
    if((g.y.x>high()+70.f && g.mode==Home) || (!g.on && g.i!=Wisp && g.y.x>high()+50.f))return;
    const F32 z=g.z.x*stage();
    if(g.mode==Haul)rope(g.x.x,g.y.x-.55f*g.h*z,-40.f,7.5f);
    {
        Hold hold(mPen);
        mPen.translate(g.x.x,g.y.x);mPen.rotate(g.rot);mPen.scale(z);
        paint(g);
    }
    if(g.dream>.6f && g.shade<.5f)
        for(S32 i=0;i<2;++i)
        {
            const F32 u=fraction(.42f*mT+.5f*i+.13f*g.i);
            Hold hold(mPen);
            mPen.fade(.9f*std::sin(u*F_PI)*g.dream);
            label("z",g.x.x+14.f*z+13.f*u,g.y.x-.46f*g.h*z-22.f*u,llmax(8.f,(9.f+8.f*u)*z),cream);
        }
}
void Hud::paint(const Ghost& g)
{
    const Sprite& body=*Art::BODIES[g.body];
    const F32 h=g.h,w=h*body.w/body.h,sy=1.f+g.sq.x,sx=llmax(.55f,1.f-.40f*g.sq.x),lean=g.lean.x,tail=g.tail.x,t=mMotion?mT:0.f,d=unit(g.shade);
    const auto off=[&](F32 v){return lean*std::pow(1.f-v,1.4f)*.5f*h+std::sin(2.3f*t+g.ph-3.2f*v)*v*v*.045f*h+tail*v*v*v*.34f*h;};
    const auto pt=[&](F32 u,F32 v){return Spot{(u-.5f)*w*sx+off(v),(v-.5f)*h*sy};};
    const LLColor4 white=dimmed(LLColor4::white,d),skin=dimmed(rgb(LIGHT[g.body]),d),line=dimmed(deep,d);
    const bool up=g.mode==Haul || g.mode==Grab || g.mode==Fly;
    const auto mitt=[&](F32 x,F32 y,F32 r,F32 turn,bool other=false)
    {
        Hold hold(mPen);
        mPen.translate(x,y);if(other)mPen.scale(-1.f,1.f);if(turn!=0.f)mPen.rotate(turn);
        const F32 rim=.012f*h;
        const auto thumb=[&](F32 more,const LLColor4& c){Hold b(mPen);mPen.translate(.62f*r,-.50f*r);mPen.rotate(-.7f);mPen.oval(0.f,0.f,.40f*r+more,.30f*r+more,c);};
        mPen.oval(0.f,0.f,r+rim,.86f*r+rim,line);thumb(rim,line);
        mPen.oval(0.f,0.f,r-rim,.86f*r-rim,skin);thumb(-rim,skin);
        mPen.oval(.3f*r,-.2f*r,.5f*r,.45f*r,skin);
    };
    const auto arm=[&](const Spot& a,const Spot& b)
    {
        const Spot bend{a.x+.75f*a.x,.5f*(a.y+b.y)};
        const auto at=[&](S32 i){const F32 k=i/9.f,j=1.f-k;return Spot{j*j*a.x+2.f*j*k*bend.x+k*k*b.x,j*j*a.y+2.f*j*k*bend.y+k*k*b.y};};
        mPen.stroke(10,at,.108f*h,line,false);mPen.stroke(10,at,.074f*h,skin,false);
    };
    mPen.bend(body,2,14,white,pt);
    // The lantern lights them from its side, the footlights from below.
    if(mCarry && d<.95f)
    {
        const Spot lamp=lampAt();
        const F32 dx=lamp.x-g.x.x,dy=lamp.y-g.y.x,l=llmax(1.f,std::hypot(dx,dy));
        const auto toward=[&](F32 u,F32 v){const Spot p=pt(u,v);return llclamp((p.x*dx+p.y*dy)/(.5f*h*l),-1.f,1.f);};
        mPen.bend(body,3,8,LLColor4(.01f,.05f,.13f,1.f),pt,[&](F32 u,F32 v){return .62f*(1.f-d)*(g.i==Wisp?.3f:1.f)*llmax(0.f,-toward(u,v));});
        mPen.bend(body,3,8,rgb(0xbeffee),pt,[&](F32 u,F32 v){return .34f*(1.f-d)*llmax(0.f,toward(u,v));});
    }
    if(const F32 foot=unit(mGo[Foot].x)*(g.y.x>.6f*high()?1.f:.35f)*(1.f-d);foot>.02f)
    {
        mPen.bend(body,1,6,rgb(0xffce82),pt,[&](F32,F32 v){return .42f*foot*llmax(0.f,2.f*v-1.f);});
        mPen.bend(body,1,6,rgb(0x0a1032),pt,[&](F32,F32 v){return .22f*foot*llmax(0.f,1.f-2.f*v);});
    }

    // ---- the face
    const F32* b=FACE[g.body];
    const F32 turn=.45f*lean,f=h*b[2],lx=g.lx.x*.055f*f,ly=g.ly.x*.04f*f,apart_=.155f*f;
    const bool wide_=mT<g.wide,happy=mT<g.happy && !wide_,asleep=g.dream>.55f;
    const Spot face=pt(b[0],b[1]);
    {
        Hold hold(mPen);
        mPen.translate(face.x,face.y);mPen.rotate(turn);
        for(const F32 s:{-1.f,1.f})
        {
            mPen.oval(.6f*lx+s*1.62f*apart_,.6f*ly+.115f*f,.062f*f,.038f*f,rgb(0xff807a),.55f*(1.f-.9f*d));
            const F32 x=lx+s*apart_;
            if(asleep)mPen.arc(x,ly-.02f*f,.055f*f,.055f*f,.15f*F_PI,.85f*F_PI,.036f*f,line);
            else if(happy)mPen.arc(x,ly+.035f*f,.055f*f,.055f*f,1.12f*F_PI,1.88f*F_PI,.036f*f,line);
            else
            {
                const F32 m=wide_?1.32f:1.f,lid=wide_?1.f:g.lid;
                mPen.oval(x,ly,.052f*f*m,llmax(.010f*f,.080f*f*m*lid),line);
                if(lid>.5f)
                {
                    mPen.oval(x+.012f*f*g.lx.x,ly+.036f*f*m,.028f*f*m,.026f*f*m,dimmed(rgb(0x2fb7b2),d));
                    mPen.dot(x-.016f*f*m,ly-.030f*f*m,.021f*f*m,white);mPen.dot(x+.020f*f*m,ly+.012f*f*m,.010f*f*m,white);
                }
            }
        }
        const F32 open_=llclamp(g.mo.x,0.f,1.2f),my=ly+.125f*f;
        if(open_>.12f || wide_)
        {
            const F32 a=wide_?.7f:open_;
            mPen.oval(lx,my+.02f*f*a,.042f*f*(1.f+.2f*a),.058f*f*a+.01f*f,line);
            mPen.oval(lx,my+.045f*f*a,.026f*f,.022f*f*a,dimmed(coral,d));
        }
        else if(asleep)mPen.ring(lx,my+.02f*f,.018f*f,.024f*f,line);
        else mPen.arc(lx,my-.018f*f,.040f*f,.040f*f,.18f*F_PI,.82f*F_PI,.028f*f,line);
        if(g.i==TheLens){const F32 s=.62f*f;mPen.img(Art::Specs,.8f*lx-.5f*s,ly-.215f*s,s,s*130.f/301.f,.92f,white);}
    }

    // ---- arms, and what they hold
    if(up)
    {
        const bool haul_=g.mode==Haul;
        const F32 jig=std::sin(t*(haul_?9.f:15.f)+g.ph)*.05f*h;
        for(const F32 s:{-1.f,1.f})
        {
            Spot to=pt(.5f+s*(haul_?.10f:.56f),.40f);
            to.y+=-(haul_?.62f:.44f)*.8f*h+jig*s;
            arm(pt(.5f+.36f*s,.42f),to);mitt(to.x,to.y,.085f*h,s<0.f?-1.6f:0.f);
        }
    }
    else if(g.i<10)
    {
        const auto& in=HOLDS[g.i];
        const Sprite& prop=*Art::PROPS[in.prop];
        const F32 ph=h*in.tall,pw=ph*prop.w/prop.h,waving=mT-g.wave<1.2f?.22f*std::sin(13.f*(mT-g.wave)):0.f,r=.080f*h;
        Spot at=pt(.47f,.70f);
        at.y+=h*(.10f+in.down)-(waving!=0.f?.12f*h:0.f)-.03f*h*llclamp(g.mo.x,0.f,1.f);
        Hold hold(mPen);
        mPen.translate(at.x,at.y);mPen.rotate(.045f*std::sin(1.6f*t+g.ph)+.25f*lean+waving);
        mPen.img(prop,-.5f*pw,-.5f*ph,pw,ph,1.f,white);
        if(in.prop==9)
        {
            mitt(-.40f*pw,.18f*ph,r,0.f);
            mPen.translate(.52f*pw,-.02f*ph);mPen.rotate(-.5f+.35f*std::sin(2.6f*t+g.ph)+.5f*llclamp(g.mo.x,0.f,1.f));
            mPen.img(Art::Baton,0.f,-.34f*h,.40f*h,.31f*h,1.f,white);
            mitt(.03f*h,-.03f*h,r,0.f);
        }
        else if(in.prop==7)
        {
            mitt(-.44f*pw,.10f*ph,r,0.f);
            mPen.translate(.56f*pw,0.f);mPen.rotate(.22f*std::sin(2.1f*t));
            mPen.img(Art::Brush,-.02f*h,-.36f*h,.36f*h,.32f*h,1.f,white);
            mitt(.03f*h,-.06f*h,r,0.f);
        }
        else {mitt(-.46f*pw,.06f*ph,r,-.3f);mitt(.46f*pw,.06f*ph,r,-.3f,true);}
    }
    else if(g.i==TheKid || mCarry)
        for(const F32 s:{-1.f,1.f}){const Spot p=pt(.5f+.42f*s,.60f);mitt(p.x,p.y+1.5f*std::sin(3.f*t+s),.08f*h,s<0.f?-1.5f:0.f);}
    const S32 on=g.i==4?WARDROBE[llmax(0,g.dress)%4]:g.i<10?HOLDS[g.i].hat:None;
    if(on>=0)
    {
        const auto& hat=HATS[on];
        const F32 hw=w*hat.wide*g.hat,hh=hw*hat.art->h/hat.art->w;
        const Spot p=pt(b[0]+.01f,hat.at);
        Hold hold(mPen);
        mPen.translate(p.x,p.y+.045f*h);mPen.rotate(1.15f*turn+hat.turn+.006f*llclamp(g.sq.v,-30.f,30.f));
        mPen.img(*hat.art,-.5f*hw,-hh*(hat.low?.5f:.92f),hw,hh,1.f,white);
    }
    // In the dark there are only eyes.
    if(d>.45f && !asleep)
    {
        const F32 a=ramp(.45f,.9f,d);
        Hold hold(mPen);
        mPen.translate(face.x,face.y);mPen.rotate(turn);
        mPen.light(true);
        for(const F32 s:{-1.f,1.f}){const F32 x=lx+s*apart_;mPen.glow(x,ly,.20f*f,rgb(0x8cffe2),.35f*a);mPen.oval(x,ly,.045f*f,llmax(.006f*f,.070f*f*g.lid),rgb(0xbeffee),.95f*a);}
    }
}

// ---------------------------------------------------------------- words that stay readable over any place
void Hud::label(const std::string& words,F32 x,F32 y,F32 px,const LLColor4& c,LLFontGL::HAlign align)
{
    const F32 w=serifs(words,px),mid=align==LLFontGL::LEFT?x+.5f*w:align==LLFontGL::RIGHT?x-.5f*w:x;
    mPen.shade(mid,y+1.f,.62f*w+px,1.15f*px,LLColor4::black,.55f*c.mV[3]);
    serif(words,x+1.f,y+1.f,px,LLColor4::black%(.7f*c.mV[3]),align);
    serif(words,x,y,px,c,align);
}
void Hud::rope(F32 x,F32 y,F32 to,F32 thick,F32 a)
{
    for(F32 yy=y;yy>to;yy-=7.f*thick)mPen.img(Art::Rope,x-.5f*thick,yy-7.f*thick,thick,7.1f*thick,a);
}

// ---------------------------------------------------------------- the front of the stage
void Hud::drawApron()
{
    const F32 z=stage(),w=APRON*z,h=STEP*z,x=bx(.5f*(WIDE-APRON)),y=by(EDGE),foot=unit(mGo[Foot].x);
    if(y>high()+4.f)return;
    const F32 d=.72f*llmax(unit(mGo[Dark].x),.8f*unit(mGo[Lonely].x)*(1.f-foot));
    mPen.img(Art::Apron,x,y,w,h,1.f,LLColor4(1.f-.98f*.62f*d/.72f,1.f-.95f*.62f*d/.72f,1.f-.87f*.62f*d/.72f,1.f));
    const F32 px=llmax(9.2f,12.8f*z);
    for(S32 i=0;i<10;++i)
    {
        const auto& g=mGhost[i];
        const F32 u=x+SHELL[i]*w,at=u+(i==0?.006f:i==9?-.006f:0.f)*w,heat=unit(mHover[Crew+i].x);
        const F32 l=llmax(llmax(foot,g.open?.8f:0.f),llmax(.9f*heat,.8f*unit(g.mo.x)));
        if(l>.03f)
        {
            Hold hold(mPen);
            mPen.light(true);mPen.glow(u,y+.24f*h,46.f*z,foot>.4f?rgb(0xffce82):rgb(0x82ffe2),.55f*l);
        }
        if(z<.72f)continue;
        // The name is painted on the step, so it goes dark with it.
        mPen.shade(at,y+.655f*h,34.f*z,9.f*z,rgb(0x00020c),.35f);
        serif(names[i],at,y+.655f*h,px,mix(dimmed(letters,.7f*d),mint,g.open?1.f:heat),LLFontGL::HCENTER,.0745f*w);
        if(g.open)mPen.dot(at,y+.86f*h,2.2f*z,mint);
    }
}
void Hud::drawLantern()
{
    const F32 z=lampSize(),h=LAMP*z,w=h*Art::Lantern.w/Art::Lantern.h,l=llclamp(mGo[Lit].x,0.f,1.2f),t=mMotion?mT:0.f;
    const F32 flick=1.f+.03f*std::sin(11.f*t)+.025f*std::sin(17.3f*t);
    const Spot at=lampAt();
    if(l>.01f){Hold hold(mPen);mPen.light(true);mPen.glow(at.x,at.y,(mCarry?130.f:112.f)*z*flick,rgb(0x6ef0d7),.36f*l);}
    {
        Hold hold(mPen);
        mPen.translate(mGo[LampX].x,mGo[LampY].x);mPen.rotate(mGo[Swing].x);
        const F32 heat=unit(mHover[Lamp].x);
        if(heat>.01f){const F32 k=1.f+.04f*heat;mPen.translate(0.f,.6f*h);mPen.scale(k);mPen.translate(0.f,-.6f*h);}
        mPen.img(Art::Lantern,-.452f*w,0.f,w,h);
        // Light behind the glass.
        const F32 x=-.267f*w,y=.408f*h,gw=.54f*w,gh=.375f*h,r=16.f*z;
        const auto lit=[&](F32 px,F32 py)
        {
            const F32 k=unit(std::hypot(px,py-.60f*h)/(.27f*h));
            const LLColor4 in=rgb(0xbefff0)%.95f,mid=rgb(0x32bebe)%.72f,out=rgb(0x083250)%.15f;
            LLColor4 c=k<.45f?mix(in,mid,k/.45f):mix(mid,out,(k-.45f)/.55f);
            c.mV[3]=(k<.45f?mixed(.95f,.72f,k/.45f):mixed(.72f,.15f,(k-.45f)/.55f))*l;
            return c;
        };
        mPen.mesh(8,8,[&](F32 u,F32 v)
        {
            // Rounded at the corners.
            const F32 in=r*llmax(0.f,1.f-llmin(v,1.f-v)*gh/r),cut=r-std::sqrt(llmax(0.f,r*r-in*in));
            return Spot{x+cut+(gw-2.f*cut)*u,y+gh*v};
        },[&](F32 u,F32 v){return lit(x+gw*u,y+gh*v);});
        if(mCarry || l<.9f)
        {
            const F32 fh=.33f*h*flick*l,sway=.06f*std::sin(7.f*t)-.8f*mGo[Swing].x;
            mPen.bend(Art::Flame,1,6,LLColor4::white,[&](F32 u,F32 v){return Spot{(-.34f+.64f*u)*fh-sway*(1.f-v)*fh,.76f*h-(1.f-v)*fh};});
        }
        if(!mCarry && l>.05f)
        {
            // Wisp lives in there.
            const F32 s=.36f*h/66.f;
            Hold in(mPen);
            mPen.fade(unit(1.4f*l));
            mPen.translate(0.f,.605f*h+1.5f*std::sin(1.8f*t));mPen.scale(s);
            paint(mGhost[Wisp]);
        }
        mPen.fill(4,[&](S32 i){return i==0?Spot{x+.08f*gw,y+3.f*z}:i==1?Spot{x+.24f*gw,y+3.f*z}:i==2?Spot{x+.12f*gw,y+.8f*gh}:Spot{x+.08f*gw,y+.8f*gh};},x+.13f*gw,y+.35f*gh,[&](F32,F32){return rgb(0xebfffa)%.16f;});
    }
    if(mCarry){Hold hold(mPen);mPen.light(true);mPen.glow(at.x,at.y,44.f*z*flick,rgb(0xd2fff5),.55f);}
}

// ---------------------------------------------------------------- pieces of cardboard sky
void Hud::drawPieces()
{
    if(mGo[Hang].x<.01f)return;
    static constexpr const Sprite* art[]={&Art::Moon,&Art::Cloud,&Art::Drift,&Art::Bright,&Art::Comet,&Art::Bird};
    static constexpr const char* tips[]={"Pull it down for night","Pull it in for mist","Pull it in for mist","Lift it for more light","Let it fly",""};
    const F32 t=mMotion?mT:0.f;
    for(S32 i=0;i<6;++i)
    {
        const F32 h=pieceTall(i),w=pieceWide(i),a=.10f*mPiece[i].swing.x+.02f*std::sin(.8f*t+1.7f*i),heat=mGrab==Piece+i?1.f:unit(mHover[Piece+i].x);
        const Spot p=pieceAt(i);
        const F32 flip=i==2 || (i==5 && std::cos(.42f*t)>0.f)?-1.f:1.f;
        for(const F32 s:{-.24f,.24f})mPen.line(p.x+1.05f*s*w-40.f*a,-10.f,p.x+s*w,p.y-h*(i==5?.18f:.40f),1.2f,gold%.75f);
        {
            Hold hold(mPen);
            mPen.translate(p.x,p.y);mPen.rotate(a+(i==5?.06f*std::sin(3.1f*t):0.f));mPen.scale(flip*(1.f+.05f*heat),1.f+.05f*heat);
            // It hangs in front of the painted sky.
            mPen.img(*art[i],-.5f*w+9.f*flip,-.5f*h+9.f,w,h,.38f,rgb(0x000418));
            mPen.img(*art[i],-.5f*w,-.5f*h,w,h);
        }
        if(heat>.05f && *tips[i]){Hold hold(mPen);mPen.fade(heat);label(tips[i],llclamp(p.x,150.f,wide()-150.f),p.y+.5f*h+16.f,15.f,cream);}
    }
}
void Hud::drawBeams()
{
    const F32 f=unit(mGo[Foot].x)*unit(mGo[Wave].x/1200.f);
    if(f<.02f)return;
    for(S32 i=0;i<3;++i)
    {
        if(unit(mBeam[i].a.x)*f<.01f)continue;
        const F32 x=.5f*wide()+(i-1)*440.f,y=34.f,tx=mBeam[i].x.x,ty=mBeam[i].y.x;
        const bool right=tx>x+60.f;
        const F32 a=std::atan2(ty-y,tx-x);
        Hold hold(mPen);
        mPen.translate(x,y-8.f);if(right)mPen.scale(-1.f,1.f);
        mPen.rotate(llclamp((right?F_PI-a:a)-2.36f,-.9f,.9f));
        mPen.img(Art::Spot,-36.f,-42.f,72.f,77.f);
    }
}
// Velvet at both sides. closed: how far it is drawn in.
void Hud::drape(F32 closed,F32 lift_)
{
    if(closed<.004f)return;
    const F32 tall=high()+34.f,w=llmin(.30f*wide(),tall*Art::Drape.w/Art::Drape.h),x=-(1.f-closed)*1.1f*w-6.f,t=mMotion?mT:0.f;
    for(S32 s=0;s<2;++s)
    {
        const F32 g=1.f+.004f*std::sin(.9f*t+s);
        Hold hold(mPen);
        if(s){mPen.translate(wide(),0.f);mPen.scale(-1.f,1.f);}
        mPen.wash(x+.55f*w,-10.f,.62f*w,high()+20.f,rgb(0x00000a)%.40f,rgb(0x00000a)%0.f,true);
        mPen.img(Art::Drape,x,-20.f,w*g,tall);
    }
    valance(lift_-(lift_!=0.f?0.f:(1.f-closed)*230.f)-6.f);
}
void Hud::valance(F32 y)
{
    const F32 w=wide()+20.f,h=llmax(120.f,w*Art::Valance.h/Art::Valance.w);
    if(y<-h)return;
    mPen.wash(0.f,y+.30f*h,wide(),.50f*h,rgb(0x00000a)%0.f,rgb(0x00000a)%.36f);
    mPen.wash(0.f,y+.80f*h,wide(),.45f*h,rgb(0x00000a)%.36f,rgb(0x00000a)%0.f);
    mPen.img(Art::Valance,-10.f,y,w,h);
}
// The whole curtain, for one evening.
void Hud::curtain()
{
    const F32 c=unit(mGo[Shut].x);
    if(c<.004f)return;
    const F32 t=mMotion?mT:0.f,w=(.5f*wide()+34.f)*ramp(0.f,1.f,c),sway=5.f*std::sin(2.2f*t)*(1.f-c)+llclamp(-26.f*mGo[Shut].v,-40.f,40.f);
    for(S32 s=0;s<2;++s)
    {
        Hold hold(mPen);
        if(s){mPen.translate(wide(),0.f);mPen.scale(-1.f,1.f);}
        mPen.wash(w-4.f,-10.f,34.f,high()+20.f,rgb(0x00000a)%.6f,rgb(0x00000a)%0.f,true);
        mPen.bend(Art::Cloth,1,16,LLColor4::white,[&](F32 u,F32 v){return Spot{-14.f+(w+14.f+sway*v*v)*u,-6.f+(high()+16.f)*v};});
    }
    valance(-6.f-190.f*(1.f-unit(1.6f*c)));
    if(mFinale && c>.5f)
    {
        Hold hold(mPen);
        mPen.fade(ramp(.8f,1.f,c));
        label("Opening Night",.5f*wide(),.48f*high(),llmin(58.f,.062f*wide()),cream);
        label(mGo[Bows].to<.5f && mDance>12.f && mGo[Shut].to>.5f?"Good night":"with the company of the Old Theatre, and you",.5f*wide(),.48f*high()+52.f,llmin(21.f,.03f*wide()),gold);
    }
}

// ---------------------------------------------------------------- what hangs from above
void Hud::drawRope()
{
    const F32 x=mGo[RopeX].x,y=mGo[RopeY].x,heat=mGrab==Rope?1.f:unit(mHover[Rope].x),d=.62f*.9f*unit(mGo[Dark].x),t=mMotion?mT:0.f;
    rope(x,y+16.f,20.f,8.4f);
    {
        Hold hold(mPen);
        mPen.translate(x,y);mPen.rotate(llclamp(-.0016f*mGo[RopeX].v,-.3f,.3f)+.03f*std::sin(1.3f*t));mPen.scale(1.f+.08f*heat);
        mPen.img(Art::Tassel,-26.f,0.f,52.f,90.f,1.f,dimmed(LLColor4::white,d));
    }
    const bool first=!mPulledOnce && !mBusy && !mShow && mGo[Dark].x<.2f && mClock<90.f;
    if(heat>.05f || first)
    {
        Hold hold(mPen);
        mPen.fade(llmax(heat,first?.75f+.25f*std::sin(2.4f*t):0.f));
        label(mShow?"Pull to strike the set":"Pull",x-34.f,y+46.f,16.f,cream,LLFontGL::RIGHT);
    }
}
void Hud::drawTop()
{
    const F32 top=mGo[Top].x;
    if(top<.01f)return;
    {
        Hold hold(mPen);
        mPen.translate(0.f,-120.f*(1.f-top));
        if(wordy())
        {
            const F32 k=1.f+.02f*unit(mHover[Word].x);
            Hold in(mPen);
            mPen.translate(146.f,46.f);mPen.scale(k);mPen.translate(-146.f,-46.f);
            mPen.img(Art::Word,12.f,6.f,268.f,80.f);
            serif(llformat("Ghosts on film   %d of 6",found()),173.f,63.f,12.5f,cream,LLFontGL::HCENTER,172.f);
        }
        if(timely())
        {
            Hold in(mPen);
            mPen.translate(mX,0.f);
            const F32 heat=unit(mHover[Region].x);
            mPen.img(Art::Clock,634.f,2.f,330.f,86.6f);
            // Second Life time, on a real clock.
            const S32 seconds=S32(time_corrected()%86400);
            LLSD values;values["datetime"]=S32(time_corrected());
            std::string hour="[hour, datetime, slt]",minute="[min, datetime, slt]";
            LLStringUtil::format(hour,values);LLStringUtil::format(minute,values);
            const F32 m=F32(atoi(minute.c_str()))/60.f,h=(F32(atoi(hour.c_str())%12)+m)/12.f,cx=674.8f,cy=44.f;
            const auto hand=[&](F32 turn,F32 l,F32 thick,const LLColor4& c){const F32 a=F_TWO_PI*turn;mPen.line(cx,cy,cx+std::sin(a)*l,cy-std::cos(a)*l,thick,c);mPen.dot(cx+std::sin(a)*l,cy-std::cos(a)*l,.5f*thick,c);};
            hand(h,14.f,3.f,gold);hand(m,22.f,2.f,cream);hand((seconds%60)/60.f,24.f,1.f,coral);
            mPen.dot(cx,cy,2.6f,gold);
            // Between the clock and the moon: a long name gets smaller letters first.
            const F32 size=llclamp(17.f*170.f/llmax(1.f,serifs(mNews.place,17.f)),12.f,17.f);
            serif(shortened(mNews.place,size,176.f),803.f,36.f,size,mix(cream,mint,heat),LLFontGL::HCENTER,176.f);
            mPen.text(mNews.clock+(mNews.nearby>0?llformat("  ·  %d nearby",mNews.nearby):std::string()),803.f,55.f,12.5f,mint,LLFontGL::HCENTER,false,182.f);
        }
        {
            Hold in(mPen);
            mPen.translate(mFar,0.f);
            mPen.img(Art::Tag,1318.f,10.f,268.f,62.f);
            serif(mNews.balance,1370.f,41.f,15.f,mix(cream,mint,unit(mHover[Purse].x)),LLFontGL::LEFT,82.f);
            const bool voice=LLVoiceClient::getInstance()->voiceEnabled();
            const auto sign=[&](S32 id,Mark mark,F32 x,F32 thick,const LLColor4& c){const F32 heat=unit(mHover[id].x);mPen.icon(mark,x,41.f-1.5f*heat+(mDown==id?1.5f:0.f),.82f+.10f*heat,mix(c,cream,heat),thick);};
            if(mTalking){Hold g(mPen);mPen.light(true);mPen.glow(1466.f,41.f,24.f,rgb(0x6ef0d7),.7f+.2f*std::sin(9.f*mT));}
            sign(Talk,Mark::Mic,1466.f,1.8f,voice?mint:mint%.45f);
            sign(Volume,Mark::Note,1496.f,1.7f,mint);sign(Alerts,Mark::Bell,1526.f,1.8f,mint);
            if(const F32 since=F32(mNow-mNews.changed);since<2.4f && !mNews.hidden && mNews.change)
                label((mNews.change>0?"+":"-")+News::grouped(std::abs(mNews.change)),1392.f,84.f+14.f*(mMotion?since:0.f),16.f,(mNews.change>0?rgb(0xb4ffec):coral)%(1.f-ramp(1.2f,2.4f,since)));
        }
    }
    {
        Hold hold(mPen);
        mPen.translate(0.f,90.f*(1.f-top));
        const Spot p=plate();
        mPen.img(Art::Plate,p.x,p.y,222.f,40.f,1.f,dimmed(LLColor4::white,.5f*unit(mGo[Dark].x)));
        if(!mSay->getVisible())serif("Say something…",p.x+28.f,p.y+20.f,13.f,cream,LLFontGL::LEFT);
    }
}
void Hud::drawDials()
{
    const F32 top=mGo[Top].x;
    if(top<.01f)return;
    static constexpr Mark marks[]={Mark::Eye,Mark::Echo,Mark::Drape,Mark::Film};
    const bool on[]={mSight,mGo[Many].to>.5f,mFraming,mOpen && mPage!=Setup};
    Hold hold(mPen);
    mPen.translate(120.f*(1.f-top),0.f);
    for(S32 i=0;i<4;++i)
    {
        const Spot p=dialAt(i);
        const F32 k=mDial[i].x,s=58.f*(1.f+.10f*k-(mDown==Dial+i?.06f:0.f));
        if(on[i] || k>.05f){Hold g(mPen);mPen.light(true);mPen.glow(p.x,p.y,46.f,rgb(0x6ef0dc),on[i]?.6f:.4f*unit(k));}
        mPen.img(Art::Dial,p.x-.5f*s,p.y-.5f*s,s,s*150.f/148.f);
        mPen.icon(marks[i],p.x,p.y,1.15f*(1.f+.08f*k),on[i]?mint:cream,1.7f);
        if(k>.05f && !mOpen){Hold in(mPen);mPen.fade(unit(k));label(i==2?std::string(dials[i])+" · "+formatName(mFormat):std::string(dials[i]),p.x-40.f,p.y,15.f,cream,LLFontGL::RIGHT);}
    }
}
// Pegged up to dry.
void Hud::drawLine()
{
    if(!lined() || mGo[Top].x<.01f)return;
    bool any_=false;
    for(const auto& s:mSpirit)any_|=s.found;
    if(!any_)return;
    Hold hold(mPen);
    mPen.fade(unit(mGo[Top].x));mPen.translate(0.f,-120.f*(1.f-mGo[Top].x));
    mPen.stroke(25,[](S32 i){const F32 u=i/24.f;return Spot{10.f+402.f*u,112.f+15.f*std::sin(u*F_PI)};},1.8f,gold,false);
    for(S32 i=0;i<6;++i)
    {
        const auto& s=mSpirit[i];
        const bool coming=std::any_of(mFlight.begin(),mFlight.end(),[&](const Flight& f){return f.spirit==i;});
        if(!s.found || (coming && s.image.isNull()))continue;
        const Spot p=hookAt(i);
        Hold in(mPen);
        mPen.translate(p.x,p.y);mPen.rotate(.12f*s.swing.x+.02f*std::sin(1.1f*mT+i));mPen.scale(1.f+.10f*unit(mHover[Print+i].x));
        card(-30.f,-4.f,60.f,62.f,"",false,1.f,[&](F32 x,F32 y,F32 w,F32 h){if(s.image.notNull())film(s.image,s.aspect,x,y,w,h);else cell(i,x,y,w,h,.95f);});
    }
}

// ---------------------------------------------------------------- where the picture will be
void Hud::drawFinder()
{
    if(mBusy || mFraming || mCovered || mGrab!=None || mSlide!=None)return;
    if(!((mCarry || mSight) && mHot==None) && mAimed==None)return;
    const F32 a=llclamp(mGo[Aim].x,0.f,1.2f);
    const Spirit* s=mAimed!=None?&mSpirit[mAimed]:nullptr;
    const F32 w=mixed(40.f,s?.52f*s->h:40.f,a),h=mixed(30.f,s?.54f*s->h:30.f,a),x=s?mixed(mPX,s->x,.8f*a):mPX,y=s?mixed(mPY,s->y-.5f*s->h,.8f*a):mPY,l=mixed(12.f,24.f,a),thick=mixed(2.f,3.f,a);
    const LLColor4 c=a>.5f?rgb(0xffd98a):cream;
    for(S32 pass=0;pass<2;++pass)
    {
        const LLColor4 k=pass?c:rgb(0x000814)%.55f;
        const F32 more=pass?0.f:2.6f;
        for(const F32 i:{-1.f,1.f})for(const F32 j:{-1.f,1.f})
            mPen.stroke(3,[&](S32 n){return n==0?Spot{x+i*(w-l),y+j*h}:n==1?Spot{x+i*w,y+j*h}:Spot{x+i*w,y+j*(h-l)};},thick+more,k,false);
        mPen.line(mPX-5.f,mPY,mPX+5.f,mPY,thick+more,k);mPen.line(mPX,mPY-5.f,mPX,mPY+5.f,thick+more,k);
    }
    if(s && a>.4f)label(s->found?performers[mAimed]:"Take the picture",x,y+h>.74f*high()?y-h-15.f:y+h+17.f,16.f,cream);
}
