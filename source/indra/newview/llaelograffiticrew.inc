// SPDX-License-Identifier: LGPL-2.1-only
// The show on the wall: the chameleon who paints it, the six creatures he
// sprays on, and everything they do. The HUD says where the pointer is and
// what was clicked. All sizes are those of the mock-up, counted from the
// middle of the wall and from the bottom of the window.
namespace Graffiti
{
// Everyone who can stand on the wall. The number is also their voice in the select cue.
struct Creature {S32 ink;AeloBeat::Part plays;};
constexpr Creature creatures[]={
    {Orange,AeloBeat::Kick},{Pink,AeloBeat::Snare},{Yellow,AeloBeat::Vox},{Purple,AeloBeat::Hats},{Cyan,AeloBeat::Scratch},
    {Blue,AeloBeat::Bass},{Blue,AeloBeat::Kick},{Yellow,AeloBeat::Snare},{Pink,AeloBeat::Keys},{Purple,AeloBeat::Hats},
    {Orange,AeloBeat::Perc},{Cyan,AeloBeat::Bass},{Pink,AeloBeat::Kick},{Orange,AeloBeat::Perc}};
static_assert(std::size(creatures)==std::size(GraffitiCrew::Rest) && std::size(creatures)==std::size(GraffitiCrew::Pop));
constexpr S32 crews[][6]={{0,1,2,3,4,5},{4,5,6,7,8,9},{2,3,10,8,11,12}};

constexpr F32 Ground=98.f,ChamAt=-299.f,ChamSize=.395f,CrewSize=.365f,CanAt=309.f,InkAt=355.f,WallSize=.605f,WallTop=112.f;
// Where the wall stands in this window, and how large.
struct Stand
{
    F32 mid=799.f,k=1.f,sink=0.f;
    bool slim=false;
    F32 x(F32 u) const {return mid+u*k;}
    // A narrow window makes the crew smaller but keeps the wall under them.
    F32 y(F32 v) const {return (slim?Ground+(v-Ground)*k:v*k)-sink;}
    F32 seat(S32 j) const {return slim?mid+(j-2.5f)*83.f*k:x(-183.f+83.f*j);}
};

// A painted figure. It swaps pose at the bottom of a squash, and its head trails behind its body.
struct Actor
{
    Spring q{24.f,.32f},b{8.5f,.24f};
    S32 pose=0,next=-1;
    F32 hold=0.f;
    void set(S32 to,bool motion,F32 kick=1.f)
    {
        if((next<0?pose:next)==to)return;
        if(!motion){pose=to;next=-1;return;}
        next=to;hold=.055f;q.to=-.2f*kick;
    }
    void hop(F32 k) {q.v+=3.4f*k;}
    void step(F32 dt,bool motion)
    {
        if(next>=0 && (hold-=dt)<=0.f){pose=next;next=-1;q.to=0.f;q.v+=4.6f;}
        q.step(dt,motion);b.step(dt,motion);
    }
    F32 wide() const {return 1.f-.55f*q.x;}
    F32 tall() const {return 1.f+q.x;}
};
// Where a piece of a figure goes: standing on x,y, squashed, turned, its top bent aside.
struct Posture
{
    F32 x,y,wide,tall,bend=0.f,turn=0.f;
    LLVector2 at(const Cut& c,F32 u,F32 v) const
    {
        const F32 t=unit((v-c.py)/(1.f-c.py)),a=(u-c.px)*wide+bend*t*t,b=(v-c.py)*tall,o=std::cos(turn),s=std::sin(turn);
        return LLVector2(x+a*o-b*s,y+a*s+b*o);
    }
    S32 rows() const {return std::abs(bend)>.3f?9:1;}
};
inline void figure(SignatureAtlas& art,const Cut& c,const Posture& p,const LLColor4& tint,F32 shade=.34f)
{
    if(p.wide<.5f || p.tall<.5f)return;
    if(shade>0.f && c.sw>0)
    {
        // Its own soft shadow, a little lower, so it stands out in a bright world.
        Posture under=p;under.x+=1.2f;under.y-=3.f;
        const F32 du=c.pad/c.w,dv=c.pad/c.h;
        SignaturePiece::paint(art,c.sx,c.sy,c.sw,c.sh,1,p.rows(),LLColor4(0.f,0.f,.01f,shade*tint.mV[3]),
            [&](F32 u,F32 v){return under.at(c,u*(1.f+2.f*du)-du,v*(1.f+2.f*dv)-dv);});
    }
    SignaturePiece::paint(art,c.x,c.y,c.w,c.h,1,p.rows(),tint,[&](F32 u,F32 v){return p.at(c,u,v);});
}
// A piece that lies flat, by its middle or by the point it stands on.
inline void piece(SignatureAtlas& art,const Cut& c,F32 x,F32 y,F32 k,F32 turn=0.f,F32 alpha=1.f,F32 shade=0.f)
{
    if(k<.005f || alpha<.004f)return;
    const SignaturePiece::Pose p{x,y,c.w*k,turn};
    if(shade>0.f)SignaturePiece::shadow(art,c,p,shade*alpha,3.f);
    SignaturePiece::put(art,c,p,LLColor4(1.f,1.f,1.f,alpha));
}
// Paint that hit the wall. Five are painted in their own colour, the white one takes any other.
inline void splash(SignatureAtlas& wall,const LLColor4& paint,F32 x,F32 y,F32 k,F32 turn=0.f,F32 alpha=1.f)
{
    if(k<.005f || alpha<.004f)return;
    S32 own=5;
    for(S32 i=0;i<5;++i)if(paint.mV[0]==inks[i].mV[0] && paint.mV[1]==inks[i].mV[1] && paint.mV[2]==inks[i].mV[2])own=i;
    const auto& c=GraffitiWall::Splat[own];
    SignaturePiece::put(wall,c,{x,y,c.w*k,turn},(own<5?milk:paint)%alpha);
}

class Show
{
public:
    struct Mate
    {
        S32 id=0;
        bool out=false;
        Actor a;
        Spring g{15.f,.42f},sp{17.f,.5f},pull{13.f,.3f};
        F32 env=0.f,halo=0.f;
        F64 act=0.,did=0.;
        std::array<F32,4> eq{};
        S32 ink() const {return creatures[id].ink;}
    };
    std::array<Mate,6> crew;
    Bits bits;
    F32 front=9.f;
    Spring rise{10.f,.55f,1.f,1.f};
    bool motion=true,playing=false;

    void cue(const char* name,S32 index=0) const {AurexaAudio::playSignature(name,index);}
    void after(F32 wait,std::function<void()> run) {mLater.push_back({mNow+(motion?wait:0.f),std::move(run)});}
    bool here(S32 i) const {return crew[i].g.to>.5f;}
    S32 seatOf(S32 id) const {for(S32 i=0;i<6;++i)if(crew[i].id==id && here(i))return i;return -1;}
    // The can and the marker come up last.
    F32 kit() const {return motion?rush(front*1.1f-.9f):1.f;}
    F32 top() const {return rush(rise.x);}
    F32 clock() const {return mTime;}

    void reset(S32 line)
    {
        stop(false);
        mLater.clear();mDrips.clear();bits.all.clear();
        mTongue=-1;mCham.pose=0;mCham.next=-1;mCham.q.put(0.f);mCham.b.put(0.f);
        mFrom=mTo=Natural;mTurn=1.f;mBusy=0.;mNap=0.f;mLookUntil=0.;
        for(S32 j=0;j<6;++j)
        {
            auto& c=crew[j];
            c.id=crews[line][j];c.out=false;c.env=c.halo=0.f;c.act=0.;c.did=-9.;c.a.pose=0;c.a.next=-1;
            c.a.q.put(0.f);c.a.b.put(0.f);c.sp.put(0.f);c.pull.put(0.f);c.g.put(1.f);
        }
        rise.put(1.f);front=mStop=9.f;mAmbient=mNow+5.;
    }
    // He climbs up, shakes the can and sprays the wall and the crew on it, in time with the arrive cue.
    void begin(S32 line,F64 now)
    {
        mNow=now;reset(line);
        if(!motion)return;
        for(auto& c:crew)c.g.put(0.f);
        rise.put(0.f);front=-1.f;mStop=.17f;
        after(.02f,[this]{front=0.f;});
        after(.05f,[this]{pose(4,.42f);});
        after(.12f,[this]{rise.to=1.f;mCham.b.v=90.f;});
        after(.46f,[this]{pose(5,1.5f);mStop=9.f;});
        for(S32 i=0;i<6;++i)after(.80f+.163f*i,[this,i]
        {
            auto& c=crew[i];
            c.g.to=1.f;c.sp.v+=13.f;
            splash(i,13,190.f,40.f);drip(i,24.f,30.f,70.f);wear(c.ink());
        });
        after(2.05f,[this]{pose(6,1.1f);wear(Natural);});
    }
    // Another crew takes the wall.
    void change(S32 line)
    {
        mLater.clear();cue("shake");
        if(motion)after(.28f,[this]{cue("spray");});
        for(S32 j=0;j<6;++j)
        {
            after(.04f*j,[this,j]{crew[j].g.to=0.f;});
            after(.36f+.085f*j,[this,j,line]
            {
                auto& c=crew[j];
                c.id=crews[line][j];c.out=false;c.a.pose=0;c.a.next=-1;c.act=0.;c.g.to=1.f;c.sp.v+=13.f;
                splash(j,9,190.f,40.f);
                bits.mist(mStand.seat(j),mStand.y(Ground+46.f),inks[c.ink()],motion?16:0,0.f,0.f,70.f*mStand.k);
            });
        }
        pose(5,1.1f);
    }
    // Someone on the wall does their thing.
    void wake(S32 i,bool big,F32 hold)
    {
        auto& c=crew[i];
        if(c.g.x<.8f)return;
        if(mNow-c.did>.45 && motion)
        {
            c.did=mNow;c.sp.v+=big?16.f:5.f;
            splash(i,big?20:7,big?270.f:170.f,44.f);
            for(S32 j=0;j<(big?4:2);++j)drip(i,28.f,26.f,74.f);
        }
        c.a.set(1,motion);c.act=mNow+hold;
    }
    // He turns the same colour and grabs the clicked one with his tongue.
    void lick(S32 i)
    {
        const S32 id=crew[i].id;
        if(mStand.slim || !motion){cue("select",id);wake(i,true,2.f);return;}
        cue("tongue");
        after(.17f,[this,id]{cue("select",id);});
        wear(crew[i].ink());pose(3,.7f);mCham.b.v+=60.f;
        after(.02f,[this,i]{mTongue=i;mReach=0.f;mGrabbed=false;});
        after(.5f,[this]{pose(2,.45f);});
        after(.9f,[this]{pose(0,.2f);});
    }
    // The beat. He drops it, and everyone still on the wall comes in.
    void drop()
    {
        cue("drop");
        playing=true;AeloBeat::start(.5f);
        for(auto& c:crew){c.out=false;c.env=0.f;c.eq.fill(0.f);}
        pose(4,.45f);
        if(motion)after(.5f,[this]
        {
            pose(6,1.f);mCham.b.v+=120.f;
            for(S32 i=0;i<6;++i){crew[i].sp.v+=14.f;splash(i,16,260.f,44.f);}
        });
    }
    void stop(bool heard)
    {
        if(!playing)return;
        if(heard){cue("stop");pose(5,.8f);}
        playing=false;AeloBeat::stop();
        for(auto& c:crew){c.env=0.f;c.out=false;}
        mPerc=mSnap=0.f;
    }
    void sitOut(S32 i) {auto& c=crew[i];c.out=!c.out;cue(c.out?"off":"on");}
    void nudge() {mCham.b.v+=120.f;mCham.hop(1.f);}
    void splash(S32 i,S32 n,F32 v,F32 high)
    {
        if(motion)bits.drops(mStand.seat(i),mStand.y(Ground+high),inks[crew[i].ink()],n,v*mStand.k);
    }
    void drip(S32 i,F32 loose,F32 least,F32 most)
    {
        run(mStand.seat(i)+bits.dice(-loose,loose)*mStand.k,mStand.y(Ground-7.f),inks[crew[i].ink()],bits.dice(least,most)*mStand.k);
    }
    void run(F32 x,F32 y,const LLColor4& c,F32 length)
    {
        if(motion && mDrips.size()<90)mDrips.push_back({x,y,length,0.f,bits.dice(2.2f,3.6f)*mStand.k,c});
    }
    // hot is the crew member under the pointer, or -1.
    void step(const Stand& stand,F64 now,F32 dt,S32 hot,bool chamHot,F32 mx,F32 my,F64 moved)
    {
        mStand=stand;mNow=now;
        if(motion)mTime=std::fmod(mTime+dt,6283.1853f);
        std::vector<std::function<void()>> due;
        for(auto i=mLater.begin();i!=mLater.end();)
            if(i->at<=now){due.push_back(std::move(i->run));i=mLater.erase(i);}else ++i;
        for(const auto& run:due)run();
        rise.step(dt,motion);
        if(front>=0.f && front<3.f)front=llmin(mStop,front+dt/(mStop<1.f?.8f:1.35f));
        listen(dt);
        for(auto& d:mDrips)d.t+=dt;
        std::erase_if(mDrips,[](const Drip& d){return d.t>4.4f;});
        bits.step(dt);
        for(S32 i=0;i<6;++i)
        {
            auto& c=crew[i];
            const bool sits=playing && c.out,on=hot==i && !sits;
            if(on)c.act=llmax(c.act,now+.25);
            if(sits)c.act=0.;
            if(playing && motion && now>c.act && !on){c.a.pose=c.env>.34f?1:0;c.a.next=-1;c.a.q.to=0.f;}
            else if(now>c.act && c.a.pose==1 && c.a.next<0)c.a.set(0,motion);
            c.a.step(dt,motion);c.g.step(dt,motion);c.sp.step(dt,motion);c.pull.step(dt,motion);
            c.halo=mixed(c.halo,on || now<c.act?1.f:0.f,motion?1.f-std::exp(-9.f*dt):1.f);
        }
        paintBoy(dt,hot,chamHot,mx,my,now-moved);
    }

    // ---- what it looks like, from the back to the front ----
    void drawWall(SignatureAtlas& art) const
    {
        if(front<0.f)return;
        const auto& c=GraffitiWall::Wall;
        const F32 top=mStand.y(WallTop),x=mStand.mid;
        const F32 wide=(mStand.slim?83.f*6.f+26.f:c.w*WallSize)*mStand.k,tall=c.h*WallSize*(mStand.slim?1.f:mStand.k);
        const auto place=[&](F32 u,F32 v){return LLVector2(x+(u-.5f)*wide,top+(v-1.f)*tall);};
        if(front>=1.25f || !motion)SignaturePiece::paint(art,c.x,c.y,c.w,c.h,1,1,LLColor4::white,place);
        else art.bend(c.x,c.y,c.w,c.h,56,7,LLColor4::white,place,[&](F32 u,F32 v)
        {
            // It is sprayed on from the left, with a loose edge.
            const S32 i=ll_round(56.f*u),j=ll_round(7.f*v);
            return rush((front*1.18f-u-.07f*chance(i,j))*7.f);
        });
    }
    void drawDrips() const
    {
        if(mDrips.empty())return;
        const Wet wet;
        for(const auto& d:mDrips)wet.run(d.x,d.y,d.length*rush(d.t/1.5f),d.w,d.c,unit((4.4f-d.t)*1.6f));
    }
    void drawBars() const
    {
        if(!playing)return;
        const Wet wet;
        const F32 k=mStand.k,y=mStand.y(Ground+6.f);
        for(S32 i=0;i<6;++i)for(S32 j=0;j<4;++j)
        {
            const auto& c=crew[i];
            const F32 high=(14.f+c.eq[j]*138.f)*llmax(0.f,c.g.x)*k,x=mStand.seat(i)+(20.f*j-30.f)*k;
            if(high<2.f)continue;
            wet.sheet(x,y+.5f*high,17.f*k,high+3.f*k,8.f*k,black);
            wet.sheet(x,y+.5f*high,13.f*k,high,6.5f*k,inks[c.ink()]%(c.out?.25f:1.f));
            wet.bar(x-2.3f*k,y+high-6.f*k,x-2.3f*k,y+.65f*high,1.2f*k,milk%(c.out?.15f:.6f));
        }
    }
    void drawCrew(SignatureAtlas& art,SignatureAtlas& wall,S32 hot) const
    {
        const F32 k=mStand.k;
        for(S32 i=0;i<6;++i)
        {
            const auto& c=crew[i];
            const F32 s=llmax(0.f,c.g.x);
            if(s<.01f || (c.halo<.02f && c.sp.x<.02f))continue;
            Graffiti::splash(wall,inks[c.ink()],mStand.seat(i),mStand.y(Ground+46.f),(.50f*c.halo+.42f*llmax(0.f,c.sp.x))*s*k,
                -.7f*i-(motion?.02f*std::sin(9.f*mTime):0.f));
        }
        for(S32 i=0;i<6;++i)
        {
            const auto& c=crew[i];
            const F32 s=llmax(0.f,c.g.x);
            if(s<.01f)continue;
            const bool on=hot==i && !c.out;
            const F32 sway=mTime*9.739f,nod=playing?mSnap:llmax(0.f,std::sin(sway));
            const F32 bob=!motion || on?0.f:nod*(i%2?1.f:.55f)*2.2f,hop=playing && motion?c.env:0.f;
            const F32 size=CrewSize*s*(on?1.1f:1.f)*(1.f+.05f*hop)*k;
            const auto& cut=(c.a.pose?GraffitiCrew::Pop:GraffitiCrew::Rest)[c.id];
            Posture p{mStand.seat(i)+c.pull.x*k,mStand.y(Ground-1.f)+13.f*hop*k,cut.w*size*c.a.wide(),cut.h*size*c.a.tall()*(1.f-.012f*bob+.06f*hop)};
            p.bend=(c.a.b.x+(motion?1.6f*std::sin(.5f*sway+i):0.f))*k;
            p.turn=motion?-.008f*std::sin(7.f*mTime+2.f*i)-(on?.025f*std::sin(16.f*mTime):0.f):0.f;
            figure(art,cut,p,c.out?LLColor4(.30f,.30f,.35f,1.f):LLColor4(1.f,1.f,1.f,1.f));
        }
    }
    void drawPainter(SignatureAtlas& art,SignatureAtlas& wall) const
    {
        if(mStand.slim)return;
        const S32 n=mCham.pose;
        const auto& cut=GraffitiCrew::Cham[n];
        const F32 k=mStand.k,s=ChamSize*k,breath=motion?std::sin(2.2f*mTime):0.f;
        const F32 nod=!motion?0.f:playing?mSnap:llmax(0.f,std::sin(9.739f*mTime));
        Posture p{mStand.x(ChamAt),mStand.y(Ground)-(1.f-rise.x)*230.f*k,cut.w*s*mCham.wide(),cut.h*s*mCham.tall()*(1.f+.01f*breath-(n<2?.014f*nod:0.f))};
        if(motion && n==4)p.y+=2.f*k*std::sin(50.f*mTime);
        p.bend=(mCham.b.x+1.8f*breath+(n<2?3.f*nod:0.f))*k;
        p.turn=motion && n==4?.03f*std::sin(46.f*mTime):0.f;
        if(p.y+p.tall<0.f)return;
        figure(art,cut,p,LLColor4::white);
        // His skin over it, in the colour he wears. A new one spreads from his tail.
        const F32 wave=mTurn*430.f*s;
        const LLVector2 tail(p.x-130.f*s,p.y+90.f*s);
        const auto skin=[&](S32 ink,bool fresh)
        {
            if(ink==Natural)return;
            const bool whole=mTurn>=1.f;
            if(whole && !fresh)return;
            for(S32 deep=0;deep<2;++deep)
            {
                const auto& c=(deep?GraffitiWall::Deep:GraffitiWall::Skin)[n];
                const auto place=[&](F32 u,F32 v){return p.at(c,u,v);};
                const auto& tint=deep?spots[ink]:inks[ink];
                if(whole)SignaturePiece::paint(wall,c.x,c.y,c.w,c.h,1,p.rows(),tint,place);
                else wall.bend(c.x,c.y,c.w,c.h,12,12,tint,place,[&](F32 u,F32 v)
                {
                    const auto at=place(u,v)-tail;
                    const F32 a=unit((wave-at.length())/(48.f*s)+.5f);
                    return fresh?a:1.f-a;
                });
            }
        };
        skin(mFrom,false);skin(mTo,true);
        drawEyes(cut,p,n,s);
    }
    void drawTongue(SignatureAtlas& wall) const
    {
        if(mTongue<0 || mReach<=0.f)return;
        const F32 k=mStand.k,s=ChamSize*k,t=mReach;
        const F32 out=t<.12f?rush(t/.12f):t<.2f?1.f:1.f-smooth((t-.2f)/.24f);
        const auto& cut=GraffitiCrew::Cham[3];
        const F32 fx=mStand.x(ChamAt)+(311.f-cut.px*cut.w)*s+.6f*mCham.b.x*k,fy=mStand.y(Ground)+((1.f-cut.py)*cut.h-114.f)*s;
        const F32 ex=mixed(fx,mStand.seat(mTongue),out),ey=mixed(fy,mStand.y(Ground+44.f),out);
        const F32 qx=.5f*(fx+ex),qy=llmax(fy,ey)+34.f*out*k;
        const auto at=[&](F32 u){const F32 a=(1.f-u)*(1.f-u),b=2.f*u*(1.f-u),c=u*u;return LLVector2(a*fx+b*qx+c*ex,a*fy+b*qy+c*ey);};
        {
            const Wet wet;
            const std::pair<F32,LLColor4> coats[]={{8.5f,milk},{6.75f,black},{4.5f,inks[Pink]}};
            constexpr S32 bends=18;
            for(const auto& [r,c]:coats)
            {
                LLVector2 last=at(0.f);
                wet.disc(last.mV[VX],last.mV[VY],r*k,c);
                for(S32 i=1;i<=bends;++i){const auto now=at(F32(i)/bends);wet.stretch(last.mV[VX],last.mV[VY],now.mV[VX],now.mV[VY],r*k,c);last=now;}
            }
            LLVector2 last=at(.02f);
            for(S32 i=1;i<=bends;++i)
            {
                const auto now=at(.02f+.94f*i/bends);
                wet.stretch(last.mV[VX],last.mV[VY]+2.4f*k,now.mV[VX],now.mV[VY]+2.4f*k,1.f*k,mix(inks[Pink],milk,.62f));last=now;
            }
        }
        Cut tip=GraffitiWall::Tip;
        tip.py=.65f;
        piece(wall,tip,ex,ey,.30f*k,std::atan2(ey-qy,ex-qx)-F_PI_BY_TWO);
    }
    bool tangled() const {return mTongue>=0;}

private:
    struct Later {F64 at;std::function<void()> run;};
    struct Drip {F32 x,y,length,t,w;LLColor4 c;};
    Stand mStand;
    std::vector<Later> mLater;
    std::vector<Drip> mDrips;
    Actor mCham;
    F64 mNow=0.,mBusy=0.,mAmbient=0.,mLookUntil=0.;
    F32 mTime=0.f,mStop=9.f,mTurn=1.f,mNap=0.f,mBlink=3.f,mReach=0.f,mPerc=0.f,mSnap=0.f,mBeat=-1.f,mSpray=0.f;
    S32 mFrom=Natural,mTo=Natural,mTongue=-1,mLast=-1;
    bool mGrabbed=false;
    LLVector2 mLook,mEye[2];

    void pose(S32 to,F32 hold) {mCham.set(to,motion);mBusy=mNow+(motion?hold:0.f);}
    void wear(S32 ink)
    {
        if(mTo==ink)return;
        mFrom=mTo;mTo=ink;mTurn=motion?0.f:1.f;
    }
    // Which parts sound is decided here, every frame, by who is still in.
    void listen(F32 dt)
    {
        if(!playing)return;
        U32 parts=1u<<AeloBeat::Perc;
        for(const auto& c:crew)if(!c.out && c.g.x>.5f)parts|=1u<<creatures[c.id].plays;
        AeloBeat::mix(parts);
        mBeat=AeloBeat::position();
        const S32 step=S32(llmax(0.f,mBeat));
        constexpr F32 share[]={.62f,1.f,.86f,.55f};
        for(auto& c:crew)
        {
            c.env=c.out?0.f:loudness(creatures[c.id].plays,mBeat);
            for(S32 j=0;j<4;++j)
            {
                // With less motion the bars only show who is in.
                const F32 e=motion?c.env*share[(j+step)%4]:c.out?0.f:.45f*share[j];
                c.eq[j]=e>c.eq[j] || !motion?e:c.eq[j]*std::exp(-4.2f*dt);
            }
        }
        mPerc=loudness(AeloBeat::Perc,mBeat);mSnap=loudness(AeloBeat::Snare,mBeat);
    }
    void paintBoy(F32 dt,S32 hot,bool chamHot,F32 mx,F32 my,F64 idle)
    {
        const F32 k=mStand.k,x=mStand.x(ChamAt),ground=mStand.y(Ground);
        if(motion && !playing && mNow>mAmbient && hot<0 && crew[5].g.x>.9f)
        {
            const bool asleep=mCham.pose==7;
            mAmbient=mNow+(asleep?bits.dice(9.f,15.f):bits.dice(3.f,5.5f));
            S32 i=S32(bits.dice(0.f,5.99f));
            if(i==mLast)i=(i+1)%6;
            mLast=i;wake(i,false,1.2f);
            mLook.set(mStand.seat(i),mStand.y(Ground+40.f));mLookUntil=mNow+1.4;
        }
        // Somebody came back: he wakes with a jump.
        if(mCham.pose==7 && idle<1. && mNow>mBusy){mCham.hop(2.f);mCham.b.v+=150.f;cue("wake");}
        if(mNow>mBusy && mLater.empty())
        {
            if(playing && motion)
            {
                mCham.pose=mPerc>.45f?4:mSnap>.3f?6:0;mCham.next=-1;mCham.q.to=0.f;
                constexpr S32 turns[]={Cyan,Pink,Yellow,Purple,Orange,Blue};
                if(mBeat>0.f)wear(turns[S32(mBeat/4.f)%6]);
            }
            else mCham.set(idle>45. && motion && !playing?7:hot>=0?1:0,motion);
            if(hot>=0)wear(crew[hot].ink());
            else if(!playing && mCham.pose!=7 && mTongue<0 && mTurn>=1.f)wear(Natural);
        }
        if(mCham.pose==7)
        {
            if((mNap+=dt)>1.7f){mNap=0.f;wear((mTo+1)%6);}
            if(motion && bits.dice(0.f,1.f)<.8f*dt)bits.doze(x+34.f*k,ground+120.f*k,inks[mTo]);
        }
        mCham.b.to=mCham.pose==7?0.f:llclamp((mx-x)/(700.f*k),-1.f,1.f)*7.f+(chamHot?4.f:0.f);
        mCham.step(dt,motion);
        mTurn=llmin(1.f,mTurn+2.7f*dt);
        mBlink-=dt;
        if(mBlink<-.1f)mBlink=bits.dice(2.f,4.6f);
        const F32 ex=x+30.f*k,ey=ground+120.f*k;
        const auto gaze=[&](F32 tx,F32 ty)
        {
            const F32 dx=tx-ex,dy=ty-ey,d=llmax(1.f,std::hypot(dx,dy)),r=llmin(1.f,d/(130.f*k))/d;
            return LLVector2(dx*r,dy*r);
        };
        for(S32 j=0;j<2;++j)
        {
            LLVector2 to=gaze(mx,my);
            // One eye goes to whoever is doing something. Chameleons can.
            if(j==0 && mNow<mLookUntil)to=gaze(mLook.mV[VX],mLook.mV[VY]);
            if(mTongue>=0)to=gaze(mStand.seat(mTongue),mStand.y(Ground+40.f));
            const F32 q=motion?1.f-std::exp(-dt*(j?16.f:9.f)):1.f;
            mEye[j].set(mixed(mEye[j].mV[VX],to.mV[VX],q),mixed(mEye[j].mV[VY],to.mV[VY],q));
        }
        if(mCham.pose==5 && front>=0.f && front<1.3f && motion && !mStand.slim)
        {
            const F32 nx=x+78.f*k,ny=ground+92.f*k,tx=mStand.x(-392.f+front*820.f);
            const auto& c=inks[llclamp(S32(front*6.4f-.6f),0,5)];
            for(mSpray+=260.f*dt;mSpray>=1.f;mSpray-=1.f)
                bits.mist(nx,ny,c,1,(tx-nx)*bits.dice(1.2f,2.6f),-bits.dice(20.f,150.f)*k,34.f*k);
        }
        if(mTongue>=0)
        {
            // It waits for his mouth to open.
            if(mReach>0.f || mCham.pose==3 || mCham.next!=3)mReach+=dt;
            if(mReach>=.12f && !mGrabbed)
            {
                mGrabbed=true;
                auto& c=crew[mTongue];
                c.did=-9.;wake(mTongue,true,1.9f);c.pull.v=-260.f;c.a.b.v-=90.f;c.a.hop(1.4f);
                bits.stars(mStand.seat(mTongue),mStand.y(Ground+44.f),9,170.f*k);
            }
            if(mReach>.44f)mTongue=-1;
        }
    }
    void drawEyes(const Cut& cut,const Posture& p,S32 n,F32 s) const
    {
        if(n==7)return;
        const Wet wet;
        const F32 sx=p.wide/cut.w,sy=p.tall/cut.h;
        for(S32 j=0;j<2;++j)
        {
            const auto& e=GraffitiCrew::Eyes[n][j];
            const auto at=p.at(cut,e.x/cut.w,1.f-e.y/cut.h);
            const F32 rx=(e.rx+.5f)*sx,ry=(e.ry+.5f)*sy,r=.56f*llmin(rx,ry);
            const F32 x=at.mV[VX]+mEye[j].mV[VX]*llmax(0.f,rx-1.02f*r),y=at.mV[VY]+mEye[j].mV[VY]*llmax(0.f,ry-1.1f*r);
            wet.egg(x,y,r,1.08f*r,black);
            wet.disc(x-.32f*r,y+.36f*r,.3f*r,milk);
            const F32 shut=motion?unit(1.f-std::abs(mBlink)/.09f):0.f;
            if(shut<=.02f)continue;
            // The lid comes down over the round of the eye.
            const F32 edge=at.mV[VY]+ry-2.f*ry*shut;
            const auto lid=inks[mTo];
            constexpr S32 cols=12;
            gGL.color4fv(lid.mV);
            for(S32 i=0;i<cols;++i)
            {
                const F32 a=2.f*i/cols-1.f,b=2.f*(i+1)/cols-1.f,ha=ry*std::sqrt(1.f-a*a),hb=ry*std::sqrt(1.f-b*b);
                const F32 ax=at.mV[VX]+rx*a,bx=at.mV[VX]+rx*b,cy=at.mV[VY];
                const F32 la=llclamp(edge,cy-ha,cy+ha),lb=llclamp(edge,cy-hb,cy+hb);
                gGL.vertex2f(ax,cy+ha);gGL.vertex2f(ax,la);gGL.vertex2f(bx,lb);
                gGL.vertex2f(ax,cy+ha);gGL.vertex2f(bx,lb);gGL.vertex2f(bx,cy+hb);
            }
            const F32 h=(edge-at.mV[VY])/ry,half=rx*std::sqrt(llmax(0.f,1.f-h*h));
            wet.bar(at.mV[VX]-half,edge,at.mV[VX]+half,edge,1.6f*s/ChamSize*.8f,black);
        }
    }
};

// Paint on the screen itself, out of the can.
class Spray
{
public:
    struct Dab {F32 x,y;U16 seed;U8 ink;};
    bool empty() const {return mDabs.empty();}
    void clear() {mDabs.clear();}
    void wipe(F64 now) {mDry=llmin(mDry,now);mSeen=llmin(mSeen,.999f);}
    // hold keeps it wet. Without it the paint dries and is gone a few seconds after the last stroke.
    void step(F64 now,F32 dt,bool hold,bool motion)
    {
        if(hold && mSeen>=1.f)mDry=now+5.;
        const bool stay=now<mDry;
        mSeen=stay?1.f:motion?llmax(0.f,mSeen-1.1f*dt):0.f;
        if(!stay && mSeen<=0.f)mDabs.clear();
    }
    void at(F32 x,F32 y,S32 ink,F64 now)
    {
        if(mSeen<1.f)mDabs.clear();
        mSeen=1.f;mDry=now+5.;
        if(mDabs.size()>=640)mDabs.erase(mDabs.begin(),mDabs.begin()+16);
        mDabs.push_back({x,y,U16(mNext+=7919),U8(ink)});
    }
    void draw(const LLColor4* paints) const
    {
        if(mDabs.empty())return;
        const Wet wet;
        for(const auto& d:mDabs)
        {
            const auto c=paints[d.ink]%mSeen;
            wet.haze(d.x,d.y,14.f,c%.62f);
            for(S32 i=0;i<9;++i)
            {
                const F32 a=F_TWO_PI*chance(d.seed,i),r=4.f+22.f*chance(d.seed,i+20)*chance(d.seed,i+40);
                wet.speck(d.x+r*std::cos(a),d.y+r*std::sin(a),.7f+1.2f*chance(d.seed,i+60),c%.9f);
            }
        }
    }
private:
    std::vector<Dab> mDabs;
    F64 mDry=0.;
    F32 mSeen=1.f;
    U32 mNext=1;
};
}
