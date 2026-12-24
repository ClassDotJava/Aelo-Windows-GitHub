// SPDX-License-Identifier: LGPL-2.1-only
// The dead tree, what hangs from it, and the words on black feathers.

// Something that lies or hangs here: its shade, the piece, more light when wanted.
void Hud::relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop)
{
    const F32 v=.85f+.15f*unit(heat);
    if(drop>0.f)shadow(mArt,c,p,.78f*alpha,drop);
    glow(mArt,c,p,ember%(.34f*heat*alpha));
    put(mArt,c,p,LLColor4(v,v,v,alpha));
    lift(mArt,c,p,frost%(.15f*heat*alpha));
}
// A name on a black feather. x and y are the middle of the words.
void Hud::label(const std::string& text,F32 x,F32 y,F32 wide,F32 tall,F32 heat,F32 alpha,F32 turn)
{
    if(alpha<.01f)return;
    const F32 top=y+.44f*tall,v=.50f+.22f*heat,px=fitted(text,words(12.f),Face::Serif,.84f*wide,.72f);
    stain(x,y,llmin(.92f*wide,measure(text,px,Face::Serif)),1.2f*px,turn,.84f*alpha);
    SignaturePiece::slipShade(mArt,Art::quill,x+.05f*tall,top-.08f*tall,wide,tall,turn,LLColor4(0.f,0.f,0.f,.92f*alpha));
    slip(mArt,Art::quill,120,x,top,wide,tall,turn,1.f,LLColor4(v,v,v,alpha));
    if(heat>.01f){Bright light;slip(mArt,Art::quill,120,x,top,wide,tall,turn,1.f,ember%(.20f*heat*alpha));}
    write(text,x,y,.94f*wide,px,mix(bone,pearl,heat)%alpha,Face::Serif,LLFontGL::HCENTER,turn);
}

void Hud::drawTree()
{
    if(mStage.isEmpty())return;
    const auto& c=Art::tree;
    const LLVector2 top=wood(300.f,130.f);
    if(top.mV[VY]<-20.f*mTree)return;
    // The painting began at 7, 12 of its sheet and is 1514 by 1005 of it.
    const auto place=[&](F32 u,F32 v){return wood(7.f+1514.f*u,12.f+1005.f*(1.f-v));};
    const F32 du=c.pad/c.w,dv=c.pad/c.h,drop=6.f*mTree;
    SignaturePiece::paint(mArt,c.sx,c.sy,c.sw,c.sh,12,12,LLColor4(0.f,0.f,0.f,.80f),[&](F32 u,F32 v)
    {
        LLVector2 p=place(u*(1.f+2.f*du)-du,v*(1.f+2.f*dv)-dv);
        p.mV[VX]+=.3f*drop;p.mV[VY]-=drop;
        return p;
    });
    SignaturePiece::paint(mArt,c.x,c.y,c.w,c.h,16,18,LLColor4(.84f,.84f,.86f,1.f),place);
    if(!mMotion)return;
    // Something lives in the hollow, and shuts its eyes when you look for too long.
    const LLVector2 hollow=wood(92.f,548.f);
    const F32 d=mTree,q=std::fmod(mAge+4.f,13.f),wide=smooth((q-2.f)/.25f)*smooth((9.f-q)/.12f)*(std::fmod(q,3.1f)<.12f?0.f:1.f);
    if(wide<.02f)return;
    const F32 gx=llclamp((mPointer.mV[VX]-hollow.mV[VX])/(500.f*d),-1.f,1.f),gy=llclamp((mPointer.mV[VY]-hollow.mV[VY])/(400.f*d),-1.f,1.f);
    for(const F32 side:{-1.f,1.f})SignatureRest::glow(hollow.mV[VX]+5.f*side*d,hollow.mV[VY],6.f*d,6.f*d,ember%(.45f*wide));
    Motes eyes;
    for(const F32 side:{-1.f,1.f})eyes.add(hollow.mV[VX]+(5.f*side+1.2f*gx)*d,hollow.mV[VY]+1.2f*gy*d,2.2f*d,LLColor4(1.f,.42f,.24f,wide),1.f);
}

// One charm. ring is where it hangs from, k one pixel of its painting, and
// every value it stands for shows on it.
void Hud::charmed(S32 dial,const LLVector2& ring,F32 k,F32 turn,F32 heat,F32 alpha,F32 loose)
{
    struct Trinket {const Cut* c;F32 scale;};
    static constexpr Trinket all[]={{&Art::lens,.6f},{&Art::lantern,.6f},{&Art::plate,.6f},{&Art::vial,.6f},{&Art::censer,.6f},
        {&Art::crescent,.6f},{&Art::spyglass,.6f},{&Art::vane,.52f},{&Art::level,.52f}};
    const auto& c=*all[dial].c;
    const F32 t=mMotion?mAge:0.f,on=share(dial);
    Pose p{ring.mV[VX],ring.mV[VY],c.w/all[dial].scale*k,turn};
    if(dial==Roll)p.turn-=1.7f*mShown[Roll]*DEG_TO_RAD;
    if(dial==Pan)p.sx=std::abs(mVane.value)<.12f?std::copysign(.12f,mVane.value):mVane.value;
    if(dial==Crop)p.sy=1.f+.15f*on;
    const F32 co=std::cos(p.turn),si=std::sin(p.turn);
    const auto off=[&](F32 a,F32 b){return LLVector2(p.x+k*(a*co-b*si),p.y+k*(a*si+b*co));};
    if(dial==Mist)for(S32 i=0;i<4;++i)
    {
        // Smoke, first behind it and then in front.
        const F32 life=t*(.16f+.03f*i)+.27f*i,q=life-std::floor(life);
        const LLVector2 a=off(26.f*std::sin(2.6f*q+2.f*i),-190.f+230.f*q);
        warp(mArt,Art::fog,{a.mV[VX],a.mV[VY],(120.f+190.f*q)*k,1.25f+.5f*std::sin(3.f*q+i),i%2?-1.f:1.f},6,1,
            LLColor4(.92f,.94f,1.f,(.16f+.72f*on)*std::sin(F_PI*q)*alpha),[&](F32 u,F32,F32&,F32& b){b+=14.f*k*std::sin(5.f*u-2.2f*t+i);});
    }
    relic(c,p,heat,alpha,17.f*k);
    switch(dial)
    {
        case Lens:
        {
            // An eye in the glass. The longer the lens, the closer it comes.
            const F32 awake=unit(.30f+.9f*heat),size=mixed(98.f,136.f,on);
            const LLVector2 a=off(.8f+9.f*mGazeX.value,-172.f+9.f*mGazeY.value);
            const Pose eye{a.mV[VX],a.mV[VY],size*k,p.turn,1.f,awake};
            put(mArt,Art::iris,eye,LLColor4(.9f,.9f,.92f,alpha*unit(2.f*awake)));
            lift(mArt,Art::iris,eye,mix(frost,ember,.35f)%(.30f*heat*alpha));
            break;
        }
        case Light:
        {
            const F32 n=drift(7.3f*t,1.f),r=(58.f+60.f*on)*(1.f+.08f*n);
            const LLVector2 a=off(0.f,-163.f);
            SignatureRest::glow(a.mV[VX],a.mV[VY],2.3f*r*k,2.3f*r*k,ember%((.10f+.36f*on)*alpha));
            SignatureRest::glow(a.mV[VX],a.mV[VY]+4.f*k,.62f*r*k,.85f*r*k,LLColor4(1.f,.72f,.42f,(.34f+.5f*on+.08f*n)*alpha));
            break;
        }
        case Film:
        {
            // She opens her eyes for whoever comes close.
            const F32 awake=smooth(1.6f*heat-.2f);
            const F32 red=1.f-on;
            if(red>.02f){Bright light;put(mArt,c,p,blood%(.30f*red*alpha));}
            if(awake>.01f)for(const F32 x:{82.f,95.f})
            {
                const LLVector2 a=spotAt(c,p,x,83.f);
                SignatureRest::glow(a.mV[VX],a.mV[VY],14.f*k,9.f*k,LLColor4(1.f,.34f,.2f,.95f*awake*alpha));
            }
            break;
        }
        case Rain:
        {
            if(!mMotion)break;
            const S32 count=3+ll_round(9.f*on);
            {
                Motes drops;
                for(S32 i=0;i<count;++i)
                {
                    const F32 life=t*(1.2f+.6f*chance(i,41))+chance(i,42),q=life-std::floor(life);
                    const LLVector2 a=off((chance(i,43)-.5f)*(40.f+50.f*q),mixed(-116.f,-190.f,q*q));
                    drops.add(a.mV[VX],a.mV[VY],2.6f*k,frost%(.85f*std::sin(F_PI*q)*alpha),5.f,p.turn+1.5708f);
                }
                const LLVector2 a=off(0.f,-191.f);
                drops.add(a.mV[VX],a.mV[VY],6.f*k,frost%((.18f+.22f*on)*alpha),11.f,.15f*std::sin(2.3f*t)*(.3f+on));
            }
            // It leaks.
            const F32 q=std::fmod(t+1.3f,2.7f)/2.7f,fall=unit((q-.35f)/.4f);
            const LLVector2 low=off(10.f,-322.f);
            if(q<.75f)put(mArt,Art::tear,{low.mV[VX],low.mV[VY]-190.f*fall*fall*k,15.f*k*smooth(3.f*q)},LLColor4(1.f,1.f,1.f,alpha*(1.f-fall*fall)));
            break;
        }
        case Mist:
        {
            const LLVector2 a=off(0.f,-196.f);
            SignatureRest::glow(a.mV[VX],a.mV[VY],(88.f+6.f*drift(3.f*t,3.f))*k,(88.f+6.f*drift(3.f*t,3.f))*k,ember%((.22f+.30f*on+.2f*heat)*alpha));
            break;
        }
        case Moon:
        {
            const LLVector2 a=off(-30.f,-170.f),hook=off(34.f,-61.f);
            SignatureRest::glow(a.mV[VX],a.mV[VY],240.f*k,240.f*k,frost%((.07f+.42f*on+.10f*heat)*alpha));
            lift(mArt,c,p,frost%(.40f*on*alpha));
            const Pose stone{hook.mV[VX],hook.mV[VY],46.7f*k,loose};
            put(mArt,Art::tear,stone,LLColor4(1.f,1.f,1.f,alpha));
            const LLVector2 light=spotAt(Art::tear,stone,14.f,40.f);
            SignatureRest::glow(light.mV[VX],light.mV[VY],26.f*k,26.f*k,mix(frost,ember,heat)%((.25f+.4f*on+.3f*heat)*alpha));
            break;
        }
        case Crop:
        {
            // A light comes down the tube and looks out of its end.
            const LLVector2 a=off(0.f,-300.f*p.sy);
            SignatureRest::glow(a.mV[VX],a.mV[VY],70.f*k,34.f*k,ember%((.16f+.5f*heat+.2f*on)*alpha));
            if(mMotion)gleam(mArt,c,p,1.6f*std::fmod(.11f*t,1.f)-.3f,.45f*alpha,.2f);
            break;
        }
        case Pan:
        {
            const LLVector2 a=off(77.f*p.sx,-70.f);
            SignatureRest::glow(a.mV[VX],a.mV[VY],20.f*k,20.f*k,ember%((.35f+.5f*heat)*alpha));
            break;
        }
        case Roll:
        {
            // The weight hangs straight down whatever the arc does.
            const LLVector2 a=off(0.f,-77.f);
            const Pose bob{a.mV[VX],a.mV[VY],42.3f*k,loose};
            shadow(mArt,Art::bob,bob,.8f*alpha,8.f*k);
            put(mArt,Art::bob,bob,LLColor4(1.f,1.f,1.f,alpha));
            break;
        }
        default:break;
    }
}

void Hud::drawCharms()
{
    if(mStage.isEmpty())return;
    static constexpr F32 at_[3][2]={{480.f,276.f},{812.f,286.f},{1142.f,276.f}};
    const F32 d=mTree,t=mMotion?mAge:0.f;
    for(S32 i=0;i<3;++i)
    {
        const F32 q=mTaken[i];
        if(q>=1.f)continue;
        const S32 dial=mHung[i];
        const F32 u=smooth(q),on=mStroke[i]*(1.f-u),heat=unit(llmax(mHeat[First+i],.62f*on));
        const LLVector2 stub=wood(at_[i][0],at_[i][1]);
        const F32 a=mCharm[i].turn,length=(15.f+5.f*on+2.f*mPress[First+i].value)*d;
        LLVector2 ring(stub.mV[VX]+length*std::sin(a),stub.mV[VY]-length*std::cos(a));
        F32 k=(dial==Pan?.232f:dial==Roll?.238f:.292f)*(1.f+.07f*on+.03f*mHeat[First+i])*d,alpha=1.f,turn=1.15f*a;
        const F32 plate=1.f-smooth(3.2f*q);
        if(q>0.f)
        {
            // In the claws of two crows, out over the world or back from it.
            const F32 side=mAway || mHung[i]!=mDial/3*3+i?1.f:-1.f;
            ring.mV[VX]+=(side*(70.f*u+270.f*u*u)+(side<0.f?0.f:40.f*i*u))*d;
            ring.mV[VY]+=(46.f*std::sin(F_PI*u)+236.f*u*u+5.f*u*std::sin(9.f*t+i))*d;
            k*=mixed(1.f,.26f,u);alpha=1.f-smooth((q-.74f)/.26f);turn+=.30f*unit(6.f*q)*std::sin(6.5f*t+2.f*i);
            const F32 up=ring.mV[VY]+20.f*k/.3f,size=230.f*k;
            for(const F32 s:{-1.f,1.f})crow(ring.mV[VX]+s*26.f*k/.3f*1.2f,up+(16.f+5.f*std::sin(11.f*t+s+i))*k/.3f,size,.18f*side,2.9f*t+.3f*s+.21f*i,side<0.f,LLColor4(.62f,.62f,.66f,alpha));
            chain(mArt,Art::links,LLVector2(ring.mV[VX],up+8.f*k/.3f),ring,0.f,19.f*k,LLColor4(.85f,.85f,.88f,alpha));
        }
        else chain(mArt,Art::links,LLVector2(stub.mV[VX],stub.mV[VY]+5.f*d),ring,0.f,7.6f*d,LLColor4(.92f,.92f,.95f,1.f));
        charmed(dial,ring,k,turn,heat,alpha,dial==Moon?turn+mStone.turn:dial==Roll?mStone.turn:0.f);
        const F32 said=plate*named(First+i);
        if(said<.01f)continue;
        const F32 x=stub.mV[VX]+34.f*d*a,y=stub.mV[VY]-130.f*d;
        const bool every=charmsNamed();
        label(tools[dial].title,x,y,llmin(llmax(every?0.f:74.f,107.f*d),F32(mW)),llmax(every?0.f:20.f,27.f*d),heat,said);
        const std::string value=reading(dial,ll_round(mShown[dial]));
        stain(x,y-20.f*d,measure(value,words(11.5f),Face::Serif),words(12.5f),0.f,.80f*said);
        write(value,x,y-20.f*d,100.f*d,words(11.5f),mix(bone%.86f,LLColor4(1.f,.66f,.54f,1.f),on)%said,Face::Serif);
    }
}

// The rail, the light under it from where the value starts, and a moon to pull.
void Hud::rail(F32 left,F32 right,F32 from,F32 at,F32 y,F32 d,F32 turn,F32 heat,F32 press,F32 alpha)
{
    const F32 s=26.f*d/Art::rail.h,v=.88f+.12f*heat;
    SignaturePiece::frame(mArt,Art::rail,left-70.f*s,y+.49f*26.f*d,right+71.f*s,y-.51f*26.f*d,std::array<S32,4>{0,74,386,460},std::array<S32,2>{0,76},s,LLColor4(v,v,v,alpha));
    const F32 mid=.5f*(from+at),span=.5f*std::abs(at-from);
    if(span>1.f){Motes light;light.add(mid,y,5.f*d,ember%((.55f+.3f*heat)*alpha),span/(4.2f*d));light.add(mid,y,2.f*d,LLColor4(1.f,.6f,.4f,.7f*alpha),span/(1.7f*d));}
    const Pose bead{at,y,(25.f+3.f*heat+2.f*press)*d,turn};
    shadow(mArt,Art::bead,bead,.8f*alpha,3.f*d);
    glow(mArt,Art::bead,bead,ember%((.25f+.6f*heat)*alpha));
    put(mArt,Art::bead,bead,LLColor4(1.f,1.f,1.f,alpha));
}

// The plate under the tree: what the chosen charm is set to, and the claws
// that hold its rail.
void Hud::drawPlate()
{
    const F32 come=mMotion?smooth((mArrive-1.45f)/.45f):1.f,open=come*(1.f-smooth(mFold));
    if(open<.01f || mMeter.isEmpty())return;
    const F32 d=mTree,cx=F32(mMeter.getCenterX()),cy=F32(mMeter.getCenterY()),half=.5f*mMeter.getWidth()*(.82f+.18f*open),tall=.5f*mMeter.getHeight()*(.12f+.88f*open);
    const F32 l=cx-half,r=cx+half,t=cy+tall,b=cy-tall,k=.5f*d,heat=mHeat[Slider];
    const auto& c=Art::plaque;
    const F32 e=c.pad*k;
    const auto around=[&](F32 drop,const LLColor4& tint)
    {
        SignaturePiece::paint(mArt,c.sx,c.sy,c.sw,c.sh,1,1,tint,[&](F32 u,F32 v){return LLVector2(mixed(l-e,r+e,u),mixed(b-e,t+e,v)-drop);});
    };
    around(5.f*d,LLColor4(0.f,0.f,0.f,.85f*open));
    if(heat>.01f){Bright light;around(0.f,ember%(.20f*heat*open));}
    const F32 v=.88f+.12f*heat;
    SignaturePiece::frame(mArt,c,l,t,r,b,std::array<S32,4>{0,144,485,610},std::array<S32,4>{0,38,102,137},k,LLColor4(v,v,v,open));
    const F32 seen=smooth((open-.55f)/.45f);
    if(seen<.01f)return;
    const auto& spec=tools[mDial];
    const auto& box=mBox[Slider].isEmpty()?plan(133.f,593.f,409.f,625.f):mBox[Slider];
    const F32 left=F32(box.mLeft),right=F32(box.mRight),line=up(580.f),y=box.getCenterY()+1.f*d;
    const F32 title=words(20.f);
    write(spec.title,left+4.f*d,line,150.f*d,title,mix(bone,pearl,heat)%seen,Face::Gothic,LLFontGL::LEFT);
    if(mScale>.55f)
    {
        const F32 after=left+4.f*d+measure(spec.title,title,Face::Gothic)+9.f*d;
        write(spec.label,after,line-2.f*d,right-after-70.f*d,words(10.5f),ash%(.95f*seen),Face::Serif,LLFontGL::LEFT);
    }
    write(reading(mDial,ll_round(mShown[mDial])),right-4.f*d,line,(mScale>.55f?110.f:190.f)*d,words(17.f),LLColor4(1.f,.80f,.70f,seen),Face::Serif,LLFontGL::RIGHT);
    const F32 at_=share(mDial);
    rail(left,right,mixed(left,right,spec.low<0?.5f:0.f),mixed(left,right,at_),y,d,-3.6f*at_,heat,mPress[Slider].value,seen);
    if(mScale<=.66f)return;
    const F32 low=up(629.f),px=words(10.5f);
    write(spec.left,left+4.f*d,low,120.f*d,px,mix(ash,bone,unit(1.f-2.f*at_))%seen,Face::Serif,LLFontGL::LEFT);
    write(spec.right,right-4.f*d,low,120.f*d,px,mix(ash,bone,unit(2.f*at_-1.f))%seen,Face::Serif,LLFontGL::RIGHT);
}

// The book of flocks and the glass that shows the world as it is. They lie
// among the roots, and hop onto the bough when it comes down to them.
void Hud::drawGround()
{
    if(mStage.isEmpty())return;
    const F32 d=mTree,s=smooth(mSink),hop=30.f*std::sin(F_PI*s),in=mMotion?land((mArrive-.7f)/.9f):1.f,t=mMotion?mAge:0.f;
    const F32 names=(1.f-unit(4.f*s))*(mMotion?smooth((mArrive-1.5f)/.4f):1.f);
    {
        const F32 heat=mHeat[Flocks];
        const LLVector2 a=at(127.f,mixed(713.f,691.f,s)-hop+130.f*(1.f-in)-3.f*heat+2.f*mPress[Flocks].value);
        const Pose book{a.mV[VX],a.mV[VY],82.f*d*(1.f+.05f*heat),.03f*heat+.10f*std::sin(F_PI*s)};
        relic(Art::book,book,heat,1.f,4.f*d);
        const LLVector2 eye=spotAt(Art::book,book,57.f,50.f);
        const F32 look=std::fmod(t,5.3f)<.13f?0.f:1.f;
        SignatureRest::glow(eye.mV[VX],eye.mV[VY],(10.f+7.f*heat)*d,(8.f+6.f*heat)*d,ember%((.35f+.5f*heat)*look));
        label(flock[mDial/3],228.f*d,up(690.f-3.f*heat),112.f*d,27.f*d,heat,names*named(Flocks));
        if(s>.6f)label("Flocks",127.f*d,up(618.f),84.f*d,25.f*d,heat,heat*unit((s-.6f)/.4f));
    }
    {
        const F32 heat=unit(llmax(mHeat[Original],mCompare?.9f:0.f));
        const LLVector2 a=at(mixed(364.f,250.f,s),mixed(687.f,669.f,s)-hop+130.f*(1.f-in)-3.f*heat+2.f*mPress[Original].value);
        const Pose lens{a.mV[VX],a.mV[VY],104.f*d*(1.f+.05f*heat),-.10f+.10f*heat-.12f*std::sin(F_PI*s)};
        relic(Art::glass,lens,heat,1.f,4.f*d);
        // Held up, it shows that somebody is on the other side.
        if(heat>.02f)
        {
            const Pose eye{a.mV[VX]+2.f*mGazeX.value*d,a.mV[VY]+2.f*mGazeY.value*d,36.f*d,.2f,1.f,smooth(1.3f*heat)};
            put(mArt,Art::iris,eye,LLColor4(1.f,1.f,1.f,unit(2.f*heat)));
            lift(mArt,Art::iris,eye,frost%(.35f*heat));
        }
        if(mMotion)gleam(mArt,Art::glass,lens,1.7f*std::fmod(.09f*t,1.f)-.3f,.4f,.10f);
        label("Original",432.f*d,up(690.f-3.f*heat),88.f*d,27.f*d,heat,names*named(Original));
        if(s>.6f)label("Original",240.f*d,up(618.f),88.f*d,25.f*d,mHeat[Original],unit(llmax(mHeat[Original],mCompare?1.f:0.f))*unit((s-.6f)/.4f));
    }
    // What the raven will do.
    const LLVector2 p=perch();
    const F32 seen=(flying()?.0f:1.f)*(mMotion?smooth((mArrive-2.2f)/.4f)*smooth((mFlight-1.7f)/.4f):1.f),heat=mHeat[Gather];
    label(mAway?"Call back":"Send away",p.mV[VX]+118.f*d,p.mV[VY]+(mAway?64.f:44.f)*d,96.f*d,26.f*d,heat,seen*(.80f+.20f*heat)*named(Gather));
}

namespace
{
// The middle of the other bough, from its thick end, in the pixels of its sheet.
F32 limb(F32 x)
{
    constexpr F32 line[][2]={{26,176},{100,170},{250,165},{350,150},{480,120},{600,130},{700,145},{760,165},{850,130},{950,105},{1000,115},
        {1080,155},{1150,150},{1250,115},{1330,130},{1480,90}};
    for(std::size_t i=1;i<std::size(line);++i)
        if(x<=line[i][0])return mixed(line[i-1][1],line[i][1],smooth((x-line[i-1][0])/(line[i][0]-line[i-1][0])));
    return 90.f;
}
constexpr F32 limbGrain=.4357f;
}
void Hud::drawBough()
{
    if(mBox[Directory].isEmpty())return;
    const F32 d=mScale,come=mMotion?land((mArrive-.35f)/1.1f):1.f;
    S32 shown=0;
    for(S32 i=Region;i<=Directory;++i)if(!mBox[i].isEmpty())++shown;
    const F32 x=mW+(3.f+charmStep*(8-shown)+700.f*(1.f-come))*d,y=mH-26.f*d,sag=mTwig.value*d;
    const Pose p{x,y,640.f*d,0.f,-1.f};
    shadow(mArt,Art::bough,p,.80f,6.f*d);
    warp(mArt,Art::bough,p,14,1,LLColor4(.84f,.84f,.86f,1.f),[&](F32 u,F32,F32&,F32& b){b-=sag*u*(.3f+.7f*u);});
}
void Hud::drawHook(S32 id,F32 heat,bool down)
{
    const auto& box=mBox[id];
    if(box.isEmpty())return;
    struct Piece {const Cut* c;F32 wide,drop;const char* name;};
    static constexpr Piece all[]={{&Art::map,64.f,12.f,""},{&Art::watch,46.f,20.f,""},{&Art::nest,63.f,14.f,"Inventory"},{&Art::camera,49.f,20.f,"Photo"},
        {&Art::letter,60.f,14.f,"Chat"},{&Art::bell,53.f,20.f,"Alerts"},{&Art::mic,50.f,13.f,"Talk"},{&Art::keys,57.f,17.f,"All tools"}};
    const auto& piece=all[id-Region];
    const auto& c=*piece.c;
    S32 shown=0;
    for(S32 i=Region;i<=Directory;++i)if(!mBox[i].isEmpty())++shown;
    const F32 d=mScale,t=mMotion?mAge:0.f,late=.90f+.075f*(Directory-id),come=mMotion?land((mArrive-late)/.85f):1.f;
    if(come<=0.f)return;
    const F32 from=firstCharm+(Directory-id)*charmStep,along=from+3.f+charmStep*(8-shown),u=unit(along/640.f);
    const F32 x=mW-from*d,y=mH-(26.f+(limb(26.f+along/limbGrain)-130.f)*limbGrain)*d-mTwig.value*u*(.3f+.7f*u)*d;
    const F32 a=mHook[id].turn+(come<1.f?.5f*(1.f-come)*std::sin(11.f*mArrive+id):0.f),length=((piece.drop+3.f*heat+3.f*(down?1.f:0.f))*come)*d;
    const LLVector2 ring(x+length*std::sin(a),y-length*std::cos(a));
    chain(mArt,Art::links,LLVector2(x,y+4.f*d),ring,0.f,7.f*d,LLColor4(.92f,.92f,.95f,1.f));
    Pose p{ring.mV[VX],ring.mV[VY],piece.wide*(1.f+.06f*heat)*d,1.15f*a};
    if(id==Talk)
    {
        // It has no ring of its own, so it hangs by its wreath.
        p.x+=.49f*p.wide*std::sin(a);p.y-=.49f*p.wide*std::cos(a);
    }
    if(id==Alerts)
    {
        const LLVector2 top=spotAt(c,p,71.f,40.f);
        put(mArt,Art::clapper,{top.mV[VX],top.mV[VY],.165f*p.wide,p.turn+mClapper.turn},LLColor4(.9f,.9f,.9f,1.f));
    }
    const bool shut=id==Talk && !LLVoiceClient::getInstance()->voiceEnabled();
    relic(c,p,heat,1.f,4.5f*d);
    const F32 g=p.wide/c.w;
    switch(id)
    {
        case Region:
        {
            const LLVector2 star=spotAt(c,p,81.f,67.f);
            put(mArt,Art::needle,{star.mV[VX],star.mV[VY],8.6f*d,p.turn-mHeading*DEG_TO_RAD},LLColor4::white);
            SignatureRest::glow(star.mV[VX],star.mV[VY],8.f*d,8.f*d,ember%(.35f+.4f*heat));
            break;
        }
        case Clock:
        {
            // The hands race to the hour when the theme opens.
            const F32 race=mMotion?(1.f-smooth((mArrive-1.f)/1.6f))*13.f:0.f,s=F32(mLast-std::floor(mLast)),tick_=mMotion?.03f*std::exp(-9.f*s)*std::cos(46.f*s):0.f;
            const LLVector2 dial=spotAt(c,p,64.f,98.f);
            const F32 hour=-(mHours/12.f+mMinutes/720.f)*F_TWO_PI+.4f*race+p.turn+F_PI,minute=-(mMinutes/60.f)*F_TWO_PI+race+p.turn+tick_+F_PI;
            for(const auto& hand:{LLVector2(hour,.27f),LLVector2(minute,.40f)})
                put(mArt,Art::bob,{dial.mV[VX],dial.mV[VY],22.f*g*hand.mV[VY]*1.02f,hand.mV[VX],1.f,1.f},LLColor4(1.f,.96f,.9f,1.f));
            SignatureRest::glow(dial.mV[VX],dial.mV[VY],14.f*d,14.f*d,frost%(.16f+.3f*heat));
            break;
        }
        case Inventory:
        {
            const LLVector2 eye=spotAt(c,p,89.f,66.f);
            const F32 look=std::fmod(t+2.1f,4.7f)<.13f?0.f:1.f;
            SignatureRest::glow(eye.mV[VX],eye.mV[VY],(9.f+7.f*heat)*d,(8.f+6.f*heat)*d,ember%((.30f+.5f*heat)*look));
            break;
        }
        case Photo:
        {
            const LLVector2 eye=spotAt(c,p,65.f,96.f);
            if(heat>.02f)
            {
                const Pose iris{eye.mV[VX],eye.mV[VY],15.f*d,0.f,1.f,smooth(1.3f*heat)};
                put(mArt,Art::iris,iris,LLColor4(1.f,1.f,1.f,unit(2.f*heat)));
            }
            const F32 flash=mFlash<.6f?std::exp(-7.f*mFlash):0.f;
            if(flash>.02f)SignatureRest::glow(eye.mV[VX],eye.mV[VY],120.f*d*(1.2f-flash),120.f*d*(1.2f-flash),pearl%(.9f*flash));
            break;
        }
        case Chat:
        {
            const LLVector2 seal=spotAt(c,p,79.f,63.f);
            SignatureRest::glow(seal.mV[VX],seal.mV[VY],16.f*d,14.f*d,ember%((mUnread?.45f+.2f*std::sin(3.2f*t):.10f)+.35f*heat));
            if(!mUnread)break;
            // What is waiting is a blot.
            const LLVector2 blot=spotAt(c,p,150.f,10.f);
            const Pose ink_{blot.mV[VX],blot.mV[VY],33.f*d,.4f};
            put(mArt,Art::splash,ink_,LLColor4(.8f,.10f,.09f,1.f));
            {Bright light;put(mArt,Art::splash,ink_,LLColor4(.55f,.04f,.04f,1.f));}
            disc(blot.mV[VX],blot.mV[VY],7.5f*d,2.f*d,LLColor4(.52f,.03f,.04f,1.f));
            write(mUnread>99?"99":llformat("%d",mUnread),blot.mV[VX],blot.mV[VY],22.f*d,words(11.5f),pearl,Face::Bold);
            break;
        }
        case Talk:
        {
            if(mVoice)SignatureRest::glow(p.x,p.y,(34.f+4.f*std::sin(9.f*t))*d,(34.f+4.f*std::sin(9.f*t))*d,ember%.75f);
            if(shut)
            {
                // A pin through it: nobody is listening.
                const Pose pin{p.x,p.y,9.5f*d,.8f+p.turn};
                disc(p.x,p.y,.42f*p.wide,2.f*d,ink%.55f);
                shadow(mArt,Art::needle,pin,.8f,3.f*d);put(mArt,Art::needle,pin,LLColor4::white);
            }
            break;
        }
        default:break;
    }
    const F32 seen=mMotion?smooth((mArrive-late-.45f)/.35f):1.f;
    const bool every=charmsNamed();
    const F32 wide=llmax(every?0.f:80.f,(charmStep+5.f)*d);
    label(id==Region?mRegion:id==Clock?mTime.substr(0,mTime.size()>4?mTime.size()-4:mTime.size()):std::string(piece.name),
        every?x+8.f*d*a:llmin(x,mW-.5f*wide-2.f),mH-135.f*d,wide,llmax(every?0.f:19.f,25.f*d),heat,seen*(every?1.f:unit(heat)));
}

void Hud::drawAllTools(const LLRect&,bool over,bool down)
{
    if(mMotion){if(down)mPress[Directory].value=1.f;}
    drawHook(Directory,unit(llmax(mHeat[Directory],over?.8f:0.f)),down);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

void Hud::drawWord()
{
    if(mBox[Brand].isEmpty())return;
    const F32 d=mScale,heat=mHeat[Brand],t=mMotion?mAge:0.f;
    const Pose p{131.f*d,mH-46.f*d,256.f*d*(1.f+.025f*heat-.02f*mPress[Brand].value),.004f*drift(.5f*t,3.f)};
    const auto& c=Art::word;
    const F32 ran=mMotion?(mArrive-.45f)/1.15f:9.f;
    if(ran<=0.f)return;
    shadow(mArt,c,p,.95f*unit(1.4f*ran-.4f),4.f*d);
    glow(mArt,c,p,ember%(.42f*heat));
    if(ran<1.25f)
    {
        // The letters bleed through from the left.
        const F32 edge=1.35f*ran-.1f;
        mArt.bend(c.x,c.y,c.w,c.h,30,6,LLColor4::white,[&](F32 u,F32 v){return SignaturePiece::spot(c,p,u,v);},[&](F32 u,F32 v)
        {
            return unit((edge-u+.10f*std::sin(9.f*v+14.f*u))/.16f);
        });
    }
    else put(mArt,c,p,LLColor4(.94f,.94f,.94f,1.f));
    if(!mMotion)return;
    if(ran>1.25f)gleam(mArt,c,p,2.4f*std::fmod(.07f*t,1.f)-.6f,.30f,.09f);
    // Between the letters something looks back at whoever comes close.
    static constexpr F32 eyes[][2]={{194.f,126.f},{305.f,112.f},{414.f,124.f},{519.f,108.f}};
    for(S32 i=0;i<4;++i)
    {
        const F32 wide=smooth(2.2f*heat-.28f*i)*(std::fmod(t+1.3f*i,2.9f)<.12f?0.f:1.f);
        if(wide<.02f)continue;
        for(const F32 s:{-5.5f,5.5f})
        {
            const LLVector2 e=spotAt(c,p,eyes[i][0]+s*1.6f,eyes[i][1]);
            SignatureRest::glow(e.mV[VX],e.mV[VY],4.6f*d,3.4f*d,ember%(.95f*wide));
        }
    }
}

void Hud::drawPlumes()
{
    if(!mMotion || !mFeathers)return;
    for(const auto& f:mPlume)
    {
        if(f.age<0.f || f.age>6.f)continue;
        const F32 wide=f.size*mScale*(.55f+.45f*std::abs(std::cos(1.3f*f.age+f.seed)));
        const Pose p{f.x,f.y,f.size*mScale,f.turn,wide/(f.size*mScale),1.f};
        const F32 a=unit(4.f*f.age)*unit(6.f-f.age);
        put(mArt,Art::feather,{p.x+2.f*mScale,p.y-5.f*mScale,p.wide,p.turn,p.sx},LLColor4(0.f,0.f,0.f,.4f*a));
        put(mArt,Art::feather,p,LLColor4(.80f,.80f,.82f,a));
    }
}

// Two pins, crossed.
void Hud::cross(F32 x,F32 y,F32 size,F32 heat,F32 alpha)
{
    const F32 wide=1.45f*size*Art::needle.w/Art::needle.h*(1.f+.10f*heat);
    if(heat>.01f)SignatureRest::glow(x,y,1.2f*size,1.2f*size,ember%(.5f*heat*alpha));
    for(const F32 side:{-1.f,1.f})
    {
        const Pose pin{x,y,wide*1.5f,side*(.785f+.12f*heat),1.f,.68f};
        shadow(mArt,Art::needle,pin,.7f*alpha,.08f*size);
        put(mArt,Art::needle,pin,LLColor4(1.f,1.f,1.f,alpha));
    }
}
// The frame of every window here, around the box that holds what is in it:
// boughs at a thickness of their own, feathers and rails as long as it takes.
LLRect Hud::casing(const LLRect& within,F32 k) const
{
    return LLRect(within.mLeft-ll_round(60.f*k),within.mTop+ll_round(78.f*k),within.mRight+ll_round(58.f*k),within.mBottom-ll_round(42.f*k));
}
void Hud::casket(const LLRect& within,F32 rise,F32 k,F32 on)
{
    const auto& c=Art::panel;
    const LLRect f=casing(within,k);
    const F32 l=F32(f.mLeft),r=F32(f.mRight),t=f.mTop-rise,b=f.mBottom-rise,e=c.pad*k;
    const auto around=[&](F32 drop,const LLColor4& tint)
    {
        SignaturePiece::paint(mArt,c.sx,c.sy,c.sw,c.sh,1,1,tint,[&](F32 u,F32 v){return LLVector2(mixed(l-e,r+e,u),mixed(b-e,t+e,v)-drop);});
    };
    around(8.f,LLColor4(0.f,0.f,0.f,.90f*on));
    {Bright light;around(0.f,frost%(.10f*on));}
    SignaturePiece::frame(mArt,c,l,t,r,b,std::array<S32,4>{0,60,360,420},std::array<S32,4>{0,104,384,438},k,LLColor4(.92f,.92f,.92f,on));
}
void Hud::drawSheet()
{
    if(!overlayOpen() || mDrawer.isEmpty())return;
    const F32 on=mMotion?smooth(mSheetAge):1.f,rise=(1.f-on)*18.f*mScale;
    const F32 k=mInner.getWidth()/298.f;
    casket(mInner,rise,k,on);
    const bool groups=mSheet==Sheet::Groups;
    write(groups?"Your flocks":"Murmur",mInner.mLeft+1.f*k,mInner.mTop-15.f*k-rise,mInner.getWidth()-40.f*k,llmax(18.f,25.f*k),pearl%on,Face::Gothic,LLFontGL::LEFT);
    cross(F32(mBox[Close].getCenterX()),mBox[Close].getCenterY()-rise,20.f*k,mHeat[Close],on);
    if(groups)for(S32 i=0;i<3;++i)
    {
        const auto& row=mBox[Night+i];
        const F32 heat=mHeat[Night+i],y=row.getCenterY()-rise,x=F32(row.mLeft)+1.f*k;
        const bool own=mDial/3==i;
        if(i){Motes line;line.add(.5f*(row.mLeft+row.mRight),row.mTop-rise,1.1f*k,bone%(.30f*on),.46f*row.getWidth()/1.1f/k);}
        if(heat>.01f || own){Motes light;light.add(F32(row.getCenterX()),y,27.f*k,ember%((.05f+.12f*heat+(own?.10f:0.f))*on),row.getWidth()/(42.f*k));}
        write(flock[i],x,y+11.f*k,150.f*k,llmax(15.f,19.f*k),mix(bone,pearl,heat)%on,Face::Gothic,LLFontGL::LEFT);
        write(entries[i],x,y-11.f*k,166.f*k,fitted(entries[i],llmax(9.5f,11.5f*k),Face::Serif,164.f*k,.7f),mix(ash,LLColor4(1.f,.66f,.54f,1.f),own?1.f:0.f)%on,Face::Serif,LLFontGL::LEFT);
        for(S32 j=0;j<3;++j)
        {
            const S32 dial=3*i+j;
            const F32 g=(dial==Pan?.142f:dial==Roll?.146f:.182f)*k*(1.f+.07f*heat),sway=mMotion?.05f*drift(1.1f*mAge,2.f*dial)*(1.f+1.6f*heat):0.f;
            charmed(dial,LLVector2(row.mRight-(122.f-50.f*j)*k,y+29.f*k),g,sway,own?llmax(.35f,heat):heat,on,dial==Moon || dial==Roll?-sway:0.f);
        }
    }
    else for(S32 i=0;i<7;++i)
    {
        const S32 id=Motion+i;
        const auto& row=mBox[id];
        const F32 heat=mHeat[id],y=row.getCenterY()-rise,x=F32(row.mLeft)+1.f*k;
        if(i){Motes line;line.add(.5f*(row.mLeft+row.mRight),row.mTop-rise,1.f*k,bone%(.26f*on),.46f*row.getWidth()/k);}
        if(heat>.01f){Motes light;light.add(F32(row.getCenterX()),y,17.f*k,ember%(.16f*heat*on),row.getWidth()/(26.f*k));}
        static constexpr const char* names[]={"Animate Murmur","Sound cues","Feather flourishes","Flight speed","Size","Reset the shot","Themes"};
        write(names[i],x,y,210.f*k,llmax(11.f,14.5f*k),mix(bone,pearl,heat)%on,Face::Serif,LLFontGL::LEFT);
        const F32 ex=F32(row.mRight)-19.f*k;
        if(i<3)
        {
            // Awake or asleep.
            const bool set=i==0?gSavedSettings.getBOOL("AeloMurmurMotion"):i==1?gSavedSettings.getBOOL("AeloMurmurSounds"):mFeathers;
            const Pose eye{ex,y,34.f*k*(1.f+.06f*heat)};
            const F32 v=set?1.f:.30f;
            if(set)SignatureRest::glow(ex,y,21.f*k,21.f*k,ember%(.34f*on));
            shadow(mArt,Art::eye,eye,.7f*on,2.f*k);
            put(mArt,Art::eye,eye,LLColor4(v,v,v,on));
            write(set?"On":"Off",ex-26.f*k,y,60.f*k,llmax(10.f,12.f*k),(set?LLColor4(1.f,.66f,.54f,1.f):ash)%on,Face::Serif,LLFontGL::RIGHT);
        }
        else if(id==Speed || id==Size)
        {
            write(id==Size?mSize.words():llformat("%d%%",mSpeed),F32(row.mRight)-3.f*k,y,80.f*k,llmax(11.f,14.f*k),LLColor4(1.f,.80f,.70f,on),Face::Serif,LLFontGL::RIGHT);
            if(id==Size)rail(mSize.from,mSize.to,mSize.from,mSize.handle(),y,.8f*k,-3.6f*mSize.share(),heat,mSizing?1.f:0.f,on);
        }
        else
        {
            const Cut& mark=id==Defaults?Art::bead:Art::feather;
            put(mArt,mark,{ex,y,(id==Defaults?21.f:31.f)*k,id==Defaults?0.f:.5f+.15f*heat},LLColor4(1.f,1.f,1.f,on));
        }
    }
}
void Hud::drawHint()
{
    if(mLast>=mUntil || mHint.empty())return;
    const F32 d=llmax(.8f,mScale),px=llmax(11.f,12.5f*d),wide=llmin(mW-16.f,measure(mHint,px,Face::Serif)+92.f*d),fade=unit(F32(mUntil-mLast)*3.f);
    const auto& by=mBox[llclamp(mHintBy,0,Count-1)];
    const bool below=mHintBy>=Region && mHintBy<=Directory;
    const F32 x=llclamp(by.isEmpty()?.5f*mStage.getWidth():F32(by.getCenterX()),.5f*wide+8.f,mW-.5f*wide-8.f);
    const F32 y=by.isEmpty()?mH-560.f*mScale:below?by.mBottom-20.f*d:mMeter.mTop+4.f*d;
    label(mHint,x,y,wide,35.f*d,.5f,fade);
}

namespace {F32 caseScale(F32 scale) {return llclamp(.86f*scale,.5f,1.f);}}
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    // In its own frame, under the names of the charms that called it when
    // there is room, and over them when there is not.
    const F32 k=caseScale(mScale);
    const S32 right=mW-ll_round(66.f*k),lowest=tall+ll_round(48.f*k),highest=mH-ll_round(70.f*k);
    const S32 top=llmin(highest,llmax(lowest,mH-ll_round(152.f*mScale+66.f*k)));
    if(mStage.isEmpty() || right-span<ll_round(60.f*k) || highest<lowest)return LLRect();
    return LLRect(right-span,top,right,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    casket(LLRect(box.mLeft-3,box.mTop-2,box.mRight+3,box.mBottom),0.f,caseScale(mScale),1.f);
    write(title,.5f*(box.mLeft+box.mRight),box.mTop-23.f,box.getWidth()-96.f,26.f,pearl,Face::Gothic);
    cross(box.mRight-24.f,box.mTop-23.f,19.f,0.f,1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mStage.isEmpty())return;
    // Wreaths in the free corner, the second row between those of the first.
    const F32 k=llmax(.80f,mScale);
    const S32 size=ll_round(45.f*k),step=size+3,left=mAway?ll_round(420.f*mScale):mStage.mRight+10;
    const S32 across=llclamp((mW-14-left)/step,0,8);
    if(across<1)return;
    for(S32 i=0;i<places;++i)
    {
        const S32 row=i/across,x=mW-13-size/2-(i%across)*step-(row%2?step/2:0),y=11+size/2+row*(size-2);
        if(y+size/2>mH-headerHeight(mW,mH) || x-size/2<left-step/2)break;
        seats.push_back(centered(x,y,size,size));
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // It drops onto its nail and swings.
    const F32 hit_=mMotion?AeloToolSeat::press(face,.42f):1.f,left=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.24f:face.open && !face.target?.55f:1.f,heat=face.target?1.f:face.heat;
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop),wide=.98f*seat.getWidth()*hit_*(1.f+.07f*heat-(face.down?.07f:0.f));
    const Pose p{x,y,wide,.3f*left*left*std::cos(17.f*left)+(mMotion?.05f*heat*std::sin(3.f*mAge):0.f)};
    if(!face.held)shadow(mArt,Art::amulet,p,.9f*seen,.08f*wide);
    glow(mArt,Art::amulet,p,ember%((.55f*heat+.7f*left*left)*seen));
    const F32 v=.86f+.14f*heat;
    put(mArt,Art::amulet,p,LLColor4(v,v,v,seen));
    lift(mArt,Art::amulet,p,frost%((.14f*heat+.4f*left*left)*seen));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(face.open)
    {
        const F32 size=.17f*wide;
        Motes plus;
        plus.add(x,y,1.5f,bone%seen,size/1.5f);plus.add(x,y,1.5f,bone%seen,size/1.5f,1.5708f);
        return;
    }
    const S32 size=ll_round(.40f*wide);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY()-1,size,size),ink%seen);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY(),size,size),mix(bone,pearl,heat)%seen);
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mStage.isEmpty())return;
    drawMass();
    drawCircle(true);
    drawMoon();
    drawCircle(false);
    drawRaven(false);
    drawTree();
    drawCharms();
    drawRaven(true);
    drawPlate();
    drawGround();
    drawBough();
    // The keys are drawn with the list they open, and here while they cannot.
    for(S32 i=Region;i<Directory+(overlayOpen()?1:0);++i)drawHook(i,mHeat[i],mPress[i].value>.5f);
    drawWord();
    drawFlight();
    drawPlumes();
    drawSheet();
    drawHint();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}
