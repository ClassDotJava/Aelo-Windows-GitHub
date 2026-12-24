// SPDX-License-Identifier: LGPL-2.1-only
// The jacket: black denim, patches, bone thread, worn steel, and one red.

// One thread on the cloth, over its own small shade.
void Hud::stitch(F32 ax,F32 ay,F32 bx,F32 by,F32 thick,const LLColor4& tint) const
{
    const F32 dx=bx-ax,dy=by-ay,length=std::hypot(dx,dy);
    if(length<.3f || tint.mV[3]<.01f)return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 nx=-.5f*thick*dy/length,ny=.5f*thick*dx/length;
    gGL.begin(LLRender::TRIANGLES);
    const auto line=[&](F32 low,const LLColor4& colour)
    {
        gGL.color4fv(colour.mV);
        gGL.vertex2f(ax+nx,ay+ny-low);gGL.vertex2f(ax-nx,ay-ny-low);gGL.vertex2f(bx-nx,by-ny-low);
        gGL.vertex2f(ax+nx,ay+ny-low);gGL.vertex2f(bx-nx,by-ny-low);gGL.vertex2f(bx+nx,by+ny-low);
    };
    line(.8f*thick,ink%(.8f*tint.mV[3]));line(0.f,tint);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Denim for a square place. Every other piece is turned over, so no join shows.
void Hud::weave(F32 l,F32 t,F32 r,F32 b,F32 tile,F32 light,F32 alpha)
{
    const Cut& c=Art::denim;
    for(S32 j=0;t-j*tile>b+.5f;++j)for(S32 i=0;l+i*tile<r-.5f;++i)
    {
        const F32 x=l+i*tile,y=t-j*tile;
        mArt.weave(1,1,LLColor4(light,light,light,alpha),[&](F32 u,F32 v)
        {
            return LLVector2(mixed(x,llmin(r,x+tile),u),mixed(llmax(b,y-tile),y,v));
        },[&](F32,F32,const LLVector2& at)
        {
            const F32 p=(at.mV[VX]-x)/tile,q=(y-at.mV[VY])/tile;
            return LLVector2(c.x+.5f+(c.w-1)*(i%2?1.f-p:p),c.y+.5f+(c.h-1)*(j%2?1.f-q:q));
        });
    }
}

// Two rows of bone stitches along a line. They keep their length round a bend.
void Hud::piping(const LLVector2* at,S32 count,F32 wide,F32 light,F32 alpha)
{
    constexpr S32 most=48;
    count=llmin(count,most);
    if(count<2 || alpha<.01f)return;
    std::array<F32,most> run{};
    for(S32 i=1;i<count;++i)run[i]=run[i-1]+std::hypot(at[i].mV[VX]-at[i-1].mV[VX],at[i].mV[VY]-at[i-1].mV[VY]);
    const F32 length=run[count-1],tile=wide*Art::strip.w/Art::strip.h;
    const auto lay=[&](F32 d,F32 over)
    {
        S32 i=1;
        while(i+1<count && run[i]<d)++i;
        const F32 k=(d-run[i-1])/llmax(.01f,run[i]-run[i-1]);
        const LLVector2 way=at[llmin(count-1,k>.5f?i+1:i)]-at[llmax(0,k>.5f?i-1:i-2)];
        const F32 long_=llmax(.01f,std::hypot(way.mV[VX],way.mV[VY]));
        return LLVector2(mixed(at[i-1].mV[VX],at[i].mV[VX],k)-way.mV[VY]/long_*over,mixed(at[i-1].mV[VY],at[i].mV[VY],k)+way.mV[VX]/long_*over);
    };
    for(F32 from=0.f;from<length-.5f;from+=tile)
    {
        const F32 span=llmin(tile,length-from);
        mArt.weave(count>2?10:1,1,LLColor4(light,light,light,alpha),[&](F32 u,F32 v){return lay(from+span*u,(v-.5f)*wide);},
            [&](F32 u,F32 v,const LLVector2&)
            {
                return LLVector2(Art::strip.x+.5f+(Art::strip.w-1)*u*span/tile,Art::strip.y+.5f+(Art::strip.h-1)*(1.f-v));
            });
    }
}

void Hud::yarn(const LLVector2& a,const LLVector2& b,F32 sag,F32 thick,F32 alpha)
{
    if(alpha<.01f)return;
    const Cut& c=Art::thread;
    const auto run=[&](F32 low,const LLColor4& tint)
    {
        mArt.weave(1,14,tint,[&](F32 u,F32 v)
        {
            const F32 t=1.f-v,h=.02f;
            const LLVector2 at=SignaturePiece::hung(a,b,sag,t),p=SignaturePiece::hung(a,b,sag,t-h),q=SignaturePiece::hung(a,b,sag,t+h);
            LLVector2 n(p.mV[VY]-q.mV[VY],q.mV[VX]-p.mV[VX]);
            n.normalize();
            return LLVector2(at.mV[VX]+n.mV[VX]*(u-.5f)*thick,at.mV[VY]+n.mV[VY]*(u-.5f)*thick-low);
        },[&](F32 u,F32 v,const LLVector2&){return LLVector2(c.x+.5f+(c.w-1)*u,c.y+.5f+(c.h-1)*(1.f-v));});
    };
    run(.35f*thick,ink%(.8f*alpha));run(0.f,LLColor4(1.f,1.f,1.f,alpha));
}

// The soft shade of something square.
void Hud::cast(F32 l,F32 t,F32 r,F32 b,F32 soft,F32 low,F32 strength)
{
    const Cut& c=Art::leather;
    // Its outline is drawn with a border of its own, which keeps its width here.
    const F32 pad=c.pad/(c.w+2.f*c.pad),rise=c.pad/(c.h+2.f*c.pad);
    const F32 X[]={l-soft,l+soft,r-soft,r+soft},Y[]={b-soft-low,b+soft-low,t-soft-low,t+soft-low};
    const F32 U[]={0.f,2.f*pad,1.f-2.f*pad,1.f},V[]={0.f,2.f*rise,1.f-2.f*rise,1.f};
    mArt.weave(3,3,LLColor4(0.f,0.f,.005f,strength),[&](F32 u,F32 v){return LLVector2(X[ll_round(3.f*u)],Y[ll_round(3.f*v)]);},
        [&](F32 u,F32 v,const LLVector2&)
        {
            return LLVector2(c.sx+.5f+(c.sw-1)*U[ll_round(3.f*u)],c.sy+.5f+(c.sh-1)*(1.f-V[ll_round(3.f*v)]));
        });
}

// The flap, line by line up to its edge. Zipped up it slides away to the left
// and lies in folds.
void Hud::drawCloth()
{
    const F32 s=mScale,d=mDrop,fold=gather(),h=F32(mH);
    const Cut& c=Art::denim;
    F32 widest=0.f;S32 lines=0;
    for(S32 j=0;j<Edges;++j)if(mEdge[j]>0.f){widest=llmax(widest,mEdge[j]);lines=j+1;}
    if(lines<1)return;
    constexpr F32 tile=300.f;constexpr S32 rows=50;
    const F32 pack=1.f/mixed(.5f,1.f,fold),slide=230.f*(1.f-fold);
    const auto across=[&](F32 grain){return (grain-slide)/pack*s;};
    for(S32 i=S32(slide/tile);across(i*tile)<widest;++i)for(S32 n=0;n*rows<lines;++n)
    {
        const F32 l=llmax(0.f,across(i*tile)),r=across((i+1)*tile);
        const S32 count=llmin(rows,Edges-1-n*rows);
        if(count<1)break;
        mArt.weave(1,count,LLColor4(.86f,.85f,.88f,1.f),[&](F32 u,F32 v)
        {
            const S32 j=n*rows+ll_round((1.f-v)*count);
            return LLVector2(llmin(mixed(l,r,u),mEdge[j]),h-6.f*j*d);
        },[&](F32,F32 v,const LLVector2& at)
        {
            const F32 p=unit((at.mV[VX]/s*pack+slide)/tile-i),q=(1.f-v)*count/rows;
            return LLVector2(c.x+.5f+(c.w-1)*(i%2?1.f-p:p),c.y+.5f+(c.h-1)*(n%2?1.f-q:q));
        });
    }
    // Light from above on the left. Folds when it is gathered, a ripple when it moves.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 deep=.82f*std::pow(1.f-fold,.7f),rough=mMotion?unit(std::abs(mGather.velocity)*.16f+.02f*mWind)*.4f:0.f;
    constexpr S32 cols=22,step=5;
    const auto knot=[&](S32 i,S32 j)
    {
        const F32 u=F32(i)/cols,v=F32(j)/Edges;
        const F32 wave=.5f+.5f*std::sin(F_TWO_PI*3.6f*u+.9f*std::sin(5.f*v)-1.1f*mAge*(rough>.01f?1.f:0.f));
        const F32 shade=llmin(.94f,.10f+.30f*v+.20f*(1.f-ease(u*4.f))+(deep+rough)*wave*wave);
        gGL.color4fv((ink%shade).mV);gGL.vertex2f(mEdge[j]*u,h-6.f*j*d);
    };
    gGL.begin(LLRender::TRIANGLES);
    for(S32 j=0;j+step<Edges && mEdge[j]>0.f;j+=step)for(S32 i=0;i<cols;++i)
    {
        knot(i,j);knot(i,j+step);knot(i+1,j+step);knot(i,j);knot(i+1,j+step);knot(i+1,j);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    // A yoke across the chest.
    const F32 seen=rowAlpha(0.f),y=h-120.f*d;
    if(seen>.01f)hem(LLVector2(0.f,y),LLVector2(mEdge[20]-14.f*patchScale(),y),13.f*patchScale(),.72f,seen);
    // The edge is folded over, sewn down, and worn along the fold.
    drawTrim(0.f,mRun.back(),0.f,21.f,true,.95f);
    ribbon(-Head,mLength+Tail,4,[](const Rim& r,S32 j){constexpr F32 at[]={9.f,10.2f,12.5f,24.f};return at[j]+r.gap;},[](F32,S32 j)
    {
        const LLColor4 tone[]={ink%.9f,steel%.34f,steel%.08f,steel%0.f};
        return tone[j];
    });
}

// Stitched denim along the zipper: the fold of the flap, or the tape behind
// the far teeth. top and bottom count into the jacket.
void Hud::drawTrim(F32 a,F32 b,F32 top,F32 bottom,bool inner,F32 shade)
{
    const F32 tile=Art::strip.w*std::abs(bottom-top)/Art::strip.h;
    for(F32 from=a;from<b-.5f;from+=tile)
    {
        const F32 span=llmin(tile,b-from);
        mArt.weave(12,1,LLColor4(shade,shade,shade,1.f),[&](F32 u,F32 v)
        {
            const Rim r=rim(reach(from+span*u));
            return lip(r,mixed(bottom,top,v)+(inner?10.f+r.gap:0.f));
        },[&](F32 u,F32 v,const LLVector2&)
        {
            return LLVector2(Art::strip.x+.5f+(Art::strip.w-1)*u*span/tile,Art::strip.y+.5f+(Art::strip.h-1)*(1.f-v));
        });
    }
}

// Fangs, one row on each side. Where the slider has been they stand apart,
// where it has not they are locked together.
void Hud::drawTeeth(bool inner)
{
    const F32 k=pullScale(),pace=12.6f,most=mRun.back();
    const auto row=[&](const LLColor4& tint,F32 dx,F32 dy)
    {
        for(S32 i=0;(i+.5f)*pace<most;++i)
        {
            const F32 e=reach((i+(inner?.75f:.25f))*pace);
            const Rim r=rim(e);
            const LLVector2 p=lip(r,inner?12.f+r.gap:-2.f);
            // They grow a little where the dark is widest, and none is quite like the next.
            // Locked, each is as long as the way to the other side.
            const F32 wide=(mixed(16.f,23.f+.09f*r.gap,ease(r.gap/18.f))+2.f*(chance(i,inner?31:32)-.5f))*k;
            const F32 turn=std::atan2(r.ny,r.nx)+(inner?F_PI:0.f)+.09f*(chance(i,33)-.5f);
            put(mArt,Art::fang,{p.mV[VX]+dx,p.mV[VY]+dy,wide,turn,1.f,inner?-1.f:1.f},tint);
        }
    };
    row(ink%.72f,1.6f*k,-2.4f*k);
    row(LLColor4(1.f,1.f,1.f,1.f),0.f,0.f);
}

// The slider, a coffin for a pull, and a claw on its chain.
void Hud::drawPull()
{
    const F32 k=pullScale(),heat=mHover[Pull],rs=rowScale(),d=mDrop;
    const auto p=at(sliderAt());
    const auto ring=ringAt();
    const F32 hang=-pullAngle(ring.x,mSwing.value),claw=-mCharm.turn;
    const Pose body{p.x,p.y,39.f*k,std::atan2(p.tx,-p.ty)};
    const Pose tab{ring.x,ring.y,31.f*k*(1.f+.05f*heat),hang};
    const LLVector2 foot=spot(Art::tab,tab,.5f,.03f);
    const Pose charm{foot.mV[VX],foot.mV[VY],15.5f*k,claw+.02f*drift(.8f*mAge,2.f)};
    shadow(mArt,Art::slider,body,.95f,3.f*k);
    shadow(mArt,Art::charm,charm,.8f,4.f*k);
    shadow(mArt,Art::tab,tab,.9f,5.f*k);
    const F32 v=.90f+.10f*heat;
    put(mArt,Art::slider,body,LLColor4(v,v,v,1.f));
    put(mArt,Art::charm,charm,LLColor4(v,v,v,1.f));
    put(mArt,Art::tab,tab,LLColor4(v,v,v,1.f));
    // Something under the shut lid knows that you are there.
    const F32 stir=llmax(heat,mMotion?.32f*std::pow(unit(std::sin(.9f*mAge)),8.f):0.f);
    if(stir>.01f)
    {
        const LLVector2 eye=spot(Art::tab,tab,.5f,.53f);
        SignatureRest::glow(eye.mV[VX],eye.mV[VY],17.f*k,11.f*k,blood%(.62f*stir));
        lift(mArt,Art::tab,tab,LLColor4(1.f,.30f,.34f,.42f*stir));
    }
    const F32 speed=mMotion?unit(std::abs(mSwing.velocity)*.22f):0.f;
    gleam(mArt,Art::slider,body,.5f+.9f*mSwing.value,.55f*speed,.2f);
    if(mRush>.04f)
    {
        // The teeth strike sparks from it.
        Motes sparks;
        for(S32 i=0;i<18;++i)
        {
            const F32 life=std::fmod(2.3f*mAge+chance(i,41),1.f),way=F_TWO_PI*chance(i,42),far_=(14.f+34.f*chance(i,43))*life*k;
            sparks.add(p.x+far_*std::cos(way),p.y+far_*std::sin(way)-30.f*life*life*k,1.9f*k*(1.f-life),mix(pearl,blood,life)%(mRush*(1.f-life)),2.6f,way);
        }
    }
    // What it will do is written beside it, once it has come to rest there.
    const F32 come=mMotion?ease((mArrive-1.9f)/.5f):1.f;
    const F32 open=unit((rowAlpha(0.f)-.8f)*5.f)*come,shut=ease((mShown-.86f)/.14f)*(mMotion?ease((mArrive-.2f)/.4f):1.f);
    const auto tied=[&](const char* words,F32 x,F32 y,F32 on)
    {
        if(on<.02f)return;
        const F32 lean=-.05f+.05f*mSwing.value+(mMotion?.012f*drift(.9f*mAge,7.f):0.f),half=.5f*measure(words,13.f*rs,Face::Serif)+14.f*rs;
        yarn(spot(Art::tab,tab,.80f,.80f),LLVector2(x-half,y+2.f*rs),9.f*rs,5.5f*k,on);
        label(words,x,y,13.f*rs,heat,on,lean,0.f,on);
    };
    tied("Zip up",130.f*rs,mH-650.f*d,open);
    if(!mSettings)tied("Unzip",p.x+74.f*rs,p.y-46.f*k,shut);
}

// S E A M, cut from old canvas and sewn on one letter at a time.
void Hud::drawWord()
{
    const F32 seen=rowAlpha(0.f);
    if(seen<.01f)return;
    const F32 k=patchScale(),fold=gather(),s=mScale;
    struct Letter {const Cut* art;F32 x,turn;};
    constexpr Letter word[]={{&Art::letterS,60.f,.02f},{&Art::letterE,130.f,-.02f},{&Art::letterA,198.f,.015f},{&Art::letterM,275.f,-.015f}};
    Pose last;
    for(S32 i=0;i<4;++i)
    {
        const auto& c=*word[i].art;
        const F32 late=(mArrive-.95f-.12f*i)/.55f,come=mMotion?land(late):1.f;
        const F32 hop=mMotion?mLetter[i].value:0.f,size=.445f*k*c.w*(1.f+.9f*(1.f-come));
        const Pose p{word[i].x*fold*s,mH-57.f*mDrop+9.f*k*hop,size,word[i].turn+.10f*hop+.25f*(1.f-come),fold};
        const F32 on=seen*(mMotion?unit(3.f*late):1.f);
        shadow(mArt,c,p,.95f*on,(3.f+7.f*std::abs(hop)+26.f*(1.f-come))*k);
        const F32 v=.88f;
        put(mArt,c,p,LLColor4(v,v*.985f,v*.96f,on));
        last=p;
    }
    if(mMotion)
    {
        // A slow light over the word, now and then.
        const F32 pass=std::fmod(mAge,8.5f)/1.7f;
        if(pass<1.f)for(S32 i=0;i<4;++i)
        {
            const auto& c=*word[i].art;
            gleam(mArt,c,{word[i].x*fold*s,mH-57.f*mDrop,.445f*k*c.w,word[i].turn,fold},4.4f*pass-F32(i)-.2f,.22f*seen,.3f);
        }
    }
    // The last stitch was never tied off.
    const F32 on=seen*(mMotion?ease((mArrive-1.8f)/.6f):1.f);
    const LLVector2 end=spot(Art::letterM,last,.915f,.90f);
    const Pose thread{end.mV[VX],end.mV[VY],10.f*k,.06f+(mMotion?.05f*drift(.7f*mAge,1.f):0.f),1.f,mixed(.2f,1.f,on)};
    const auto sway=[&](F32,F32 v,F32& a,F32&)
    {
        const F32 low=1.f-v;
        a+=k*low*low*(6.f*drift(1.1f*mAge-2.2f*low,6.f)+1.6f*mWind*std::sin(9.f*mAge-5.f*low));
    };
    Pose under=thread;under.x+=2.f*k;under.y-=2.5f*k;
    warp(mArt,Art::thread,under,1,12,ink%(.8f*on),sway);
    warp(mArt,Art::thread,thread,1,12,LLColor4(1.f,1.f,1.f,on),sway);
    label("aelo signature",92.f*fold*s,mH-104.f*mDrop,10.5f*k,0.f,seen*unit((fold-.72f)*5.f)*(mMotion?ease((mArrive-1.7f)/.5f):1.f),-.012f);
}

// Where a patch lies. What is pinned comes along when the flap is closed, and
// ends up on the locked teeth.
Hud::Lie Hud::lie(S32 i) const
{
    const auto& p=patches[i];
    const F32 k=patchScale(),fold=gather(),rs=rowScale(),tall=p.wide*p.art->h/p.art->w;
    const bool stays=i==Tools || mPins[i];
    const F32 go=stays?ease((mShown-.45f)/.47f):0.f,size=mixed(k,llmin(43.f*rs,52.f*mDrop)/llmax(p.wide,tall),go);
    return {mixed(p.x*fold*mScale,387.f*fold*mScale+3.f*rs,go),mixed(mH-p.y*mDrop,rowY(i),go),p.wide*size,
        mixed(fold,1.f,go),p.turn*(1.f-go),stays?1.f:rowAlpha(0.f),size};
}

// The embroidery on a patch comes to life under the pointer, and sometimes
// when it thinks nobody looks.
void Hud::print(S32 i,const Pose& p,F32 heat,F32 alpha)
{
    const Cut& c=*patches[i].art;
    const F32 t=mMotion?mAge:0.f,v=.86f+.14f*unit(heat),wide=p.wide;
    const LLColor4 tint(v,v,v,alpha);
    const auto swell=[](F32 u,F32 from,F32 to){return u<=from || u>=to?0.f:std::sin(F_PI*(u-from)/(to-from));};
    switch(i)
    {
        case Inventory:
        {
            // The hand comes further out, and there is somebody behind it.
            warp(mArt,c,p,12,14,tint,[&](F32 u,F32 q,F32& a,F32& b)
            {
                const F32 in=swell(u,.12f,.80f)*swell(q,.12f,.72f)*heat;
                a+=wide*in*(.26f*(u-.42f)+.020f*std::sin(6.f*t+14.f*u));
                b+=wide*in*(.30f*(q-.52f)-.05f+.022f*std::sin(6.f*t+14.f*u+1.f));
            });
            const F32 blink=mMotion && std::fmod(t,2.7f)<.13f?0.f:1.f;
            if(heat>.02f)
            {
                Motes eyes_;
                for(F32 x:{.335f,.425f})
                {
                    const LLVector2 at=spot(c,p,x,.775f);
                    eyes_.add(at.mV[VX],at.mV[VY],.075f*wide,rose%(.75f*heat*alpha*blink));
                    eyes_.add(at.mV[VX],at.mV[VY],.024f*wide,LLColor4(1.f,.62f,.56f,heat*alpha*blink),1.5f,p.turn);
                }
            }
            break;
        }
        case Outfits:
        {
            // It breathes.
            const F32 breath=std::sin(1.6f*t+1.8f*std::sin(.3f*t))*(.010f+.032f*heat);
            warp(mArt,c,p,10,12,tint,[&](F32 u,F32 q,F32& a,F32& b)
            {
                const F32 in=swell(u,.04f,.96f)*swell(q,.06f,.86f);
                a+=wide*in*breath*7.f*(u-.5f);b+=wide*in*breath*(1.6f*(q-.3f));
            });
            break;
        }
        case Photo:
        {
            put(mArt,c,p,tint);
            // The lens has a better look at you.
            const LLVector2 at=spot(c,p,.388f,1.f-193.f/369.f);
            const F32 r=.196f*wide*p.sx,wake=heat*alpha;
            if(wake>.01f)
            {
                const F32 dx=mMouseX-at.mV[VX],dy=mMouseY-at.mV[VY],away=llmax(26.f*mScale,std::hypot(dx,dy));
                const F32 ox=mPointing?.18f*r*dx/away:0.f,oy=mPointing?.18f*r*dy/away:0.f;
                put(mArt,Art::iris,{at.mV[VX],at.mV[VY],2.f*r,.35f*std::sin(.7f*t)},LLColor4(.95f,.90f,.88f,wake));
                const F32 wideOpen=(.42f+.10f*std::sin(1.9f*t)-.22f*mPushed[Photo].value)*r;
                gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
                gGL.begin(LLRender::TRIANGLES);
                gGL.color4fv((pit%wake).mV);
                for(S32 j=0;j<24;++j)
                {
                    const F32 a=F_TWO_PI*j/24.f,b=F_TWO_PI*(j+1)/24.f,cx=at.mV[VX]+ox,cy=at.mV[VY]+oy;
                    gGL.vertex2f(cx,cy);gGL.vertex2f(cx+wideOpen*std::cos(a),cy+wideOpen*std::sin(a));
                    gGL.vertex2f(cx+wideOpen*std::cos(b),cy+wideOpen*std::sin(b));
                }
                gGL.end();
                gGL.color4f(1.f,1.f,1.f,1.f);
                Motes wet;
                wet.add(at.mV[VX]+.34f*r,at.mV[VY]+.40f*r,.20f*r,pearl%(.9f*wake),1.4f,.6f);
                wet.add(at.mV[VX]-.36f*r,at.mV[VY]-.42f*r,.16f*r,bone%(.4f*wake),1.6f,.7f);
            }
            break;
        }
        case Chat:
        {
            // Jaws. They open slowly and shut fast.
            const F32 beat=std::fmod(1.25f*t,1.f),bite=beat<.72f?ease(beat/.72f):ease((1.f-beat)/.28f),open=heat*(.25f+.75f*bite);
            warp(mArt,c,p,10,18,tint,[&](F32 u,F32 q,F32&,F32& b)
            {
                const F32 at=q-.555f,in=swell(u,.05f,.95f)*unit(1.f-std::abs(at)/.44f);
                b+=wide*.105f*open*in*std::tanh(22.f*at);
            });
            break;
        }
        case People:
        {
            // Two hands that have not touched for a long time.
            warp(mArt,c,p,14,8,tint,[&](F32 u,F32 q,F32& a,F32& b)
            {
                const F32 in=swell(u,.04f,.96f)*swell(q,.08f,.92f),side=u<.52f?1.f:-1.f,shy=std::tanh(9.f*std::abs(u-.52f));
                a+=wide*in*side*heat*shy*(.018f+.006f*std::sin(21.f*t+7.f*u));
                b+=wide*in*heat*(.010f*std::sin(17.f*t+9.f*u)+.012f*side*std::sin(2.3f*t));
            });
            break;
        }
        case Light:
        {
            // The flame reaches for the black sun.
            warp(mArt,c,p,8,18,tint,[&](F32 u,F32 q,F32& a,F32& b)
            {
                const F32 in=swell(u,.30f,.70f)*swell(q,.40f,.62f);
                a+=wide*in*(.018f+.05f*heat)*drift(6.3f*t+7.f*q,2.f);b+=wide*in*heat*.10f*(1.f+.5f*drift(7.f*t,5.f));
            });
            const LLVector2 sun=spot(c,p,.498f,1.f-118.f/422.f),flame=spot(c,p,.498f,1.f-222.f/422.f);
            const F32 n=1.f+.12f*drift(3.1f*t,3.f),lit=(.16f+.84f*heat)*alpha;
            SignatureRest::glow(sun.mV[VX],sun.mV[VY],.42f*wide*n,.42f*wide*n,bone%(.26f*lit));
            SignatureRest::glow(flame.mV[VX],flame.mV[VY],.30f*wide*n,.36f*wide*n,rose%(.52f*lit));
            // The sun itself stays black.
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            gGL.color4fv((pit%alpha).mV);
            for(S32 j=0;j<20;++j)
            {
                const F32 a=F_TWO_PI*j/20.f,b2=F_TWO_PI*(j+1)/20.f,r=.158f*wide;
                gGL.vertex2f(sun.mV[VX],sun.mV[VY]);
                gGL.vertex2f(sun.mV[VX]+r*p.sx*std::cos(a),sun.mV[VY]+r*std::sin(a));
                gGL.vertex2f(sun.mV[VX]+r*p.sx*std::cos(b2),sun.mV[VY]+r*std::sin(b2));
            }
            gGL.end();
            gGL.color4f(1.f,1.f,1.f,1.f);
            break;
        }
        default:
        {
            // The nails are driven in and draw back out. The eye minds them.
            const F32 strike=heat*.5f*(1.f+std::sin(5.2f*t));
            warp(mArt,c,p,14,14,tint,[&](F32 u,F32 q,F32& a,F32& b)
            {
                const F32 x=u-.5f,y=q-.5f,r=std::hypot(x,y),in=swell(r,.18f,.50f)*strike*.075f;
                a+=wide*in*x/llmax(.05f,r);b+=wide*in*y/llmax(.05f,r);
            });
            const LLVector2 at=spotAt(c,p,213.f*c.w/431.f,206.f*c.h/430.f);
            const F32 r=.094f*wide,wake=unit(1.6f*heat)*alpha;
            if(wake>.01f && wide>50.f)
            {
                const F32 dx=mMouseX-at.mV[VX],dy=mMouseY-at.mV[VY],away=llmax(40.f*mScale,std::hypot(dx,dy));
                const F32 ox=mPointing?.55f*r*dx/away:0.f,oy=mPointing?.28f*r*dy/away:0.f;
                const auto lid=[&](F32 x){const F32 f=unit(1.f-std::pow(std::abs(x-at.mV[VX])/(.157f*wide),2.f));return .072f*wide*f;};
                const auto low=[&](F32 x){return at.mV[VY]-.92f*lid(x);};
                const auto high=[&](F32 x){return at.mV[VY]+lid(x);};
                SignaturePiece::behind(mArt,Art::ember,at.mV[VX]+ox,at.mV[VY]+oy,2.1f*r,LLColor4(1.f,.92f,.90f,wake),low,high);
                SignaturePiece::behind(mArt,Art::slit,at.mV[VX]+ox,at.mV[VY]+oy,.50f*r,LLColor4(1.f,1.f,1.f,wake),low,high,6);
                SignatureRest::glow(at.mV[VX],at.mV[VY],.24f*wide,.15f*wide,rose%(.26f*wake));
            }
            else if(wake>.01f)SignatureRest::glow(at.mV[VX],at.mV[VY],.30f*wide,.22f*wide,rose%(.7f*wake));
        }
    }
}

// A safety pin: its arm springs up when it is undone and goes under the clasp
// when it is done up. x and y are the middle of it.
void Hud::safety(F32 x,F32 y,F32 wide,F32 turn,F32 shut,F32 heat,F32 alpha)
{
    if(alpha<.01f)return;
    const F32 cs=std::cos(turn),sn=std::sin(turn),v=.88f+.12f*heat;
    const Pose p{x-.42f*wide*cs,y-.42f*wide*sn,wide,turn};
    Pose arm=p;
    arm.turn+=-.205f*shut;arm.sx=mixed(1.f,1.14f,unit(shut));
    const auto metal=[&](const Pose& body,const Pose& needle,const LLColor4& tint)
    {
        put(mArt,Art::needle,needle,tint);put(mArt,Art::pin,body,tint);
    };
    Pose a=p,b=arm;
    a.x+=1.2f;b.x+=1.2f;a.y-=2.2f;b.y-=2.2f;
    metal(a,b,ink%(.75f*alpha));
    metal(p,arm,LLColor4(v,v,v,alpha));
    if(heat>.01f){Bright on;metal(p,arm,LLColor4(1.f,.96f,.92f,.45f*heat*alpha));}
}

// A woven name tag with a red cross at each end. It unrolls from its top edge,
// and a needle may sew a line under the word.
void Hud::label(const std::string& words,F32 x,F32 y,F32 px,F32 heat,F32 alpha,F32 turn,F32 sewn,F32 open)
{
    if(alpha<.01f || open<.03f)return;
    const Cut& c=Art::tag;
    const F32 tall=2.05f*px,k=tall/c.h,length=measure(words,px,Face::Serif),wide=length+108.f*k+.3f*px,top=y+.5f*tall,v=.90f+.10f*heat;
    SignaturePiece::slipShade(mArt,c,x+.10f*tall,top-.13f*tall,wide,tall*open,turn,LLColor4(0.f,0.f,0.f,.80f*alpha));
    slip(mArt,c,58,x,top,wide,tall,turn,open,LLColor4(v,v,v,alpha));
    const F32 seen=alpha*unit(3.f*open-2.f);
    write(words,x,y+.02f*px,wide,px,mix(bone,pearl,heat)%seen,Face::Serif,LLFontGL::HCENTER,turn);
    if(sewn<.01f)return;
    const F32 cs=std::cos(turn),sn=std::sin(turn),low=-.62f*px;
    const auto on=[&](F32 a){return LLVector2(x+a*cs-low*sn,y+a*sn+low*cs);};
    const F32 from=-.5f*length,to=from+length*sewn,pace=.52f*px;
    for(F32 a=from;a<to-.5f;a+=pace)
    {
        const LLVector2 p=on(a),q=on(llmin(to,a+.62f*pace));
        stitch(p.mV[VX],p.mV[VY],q.mV[VX],q.mV[VY],llmax(1.1f,.12f*px),blood%(.95f*seen));
    }
    if(sewn<.985f && mMotion)
    {
        // The needle dips in and out as it goes.
        const LLVector2 p=on(to);
        put(mArt,Art::sewing,{p.mV[VX],p.mV[VY],2.3f*px,turn+.35f*std::sin(30.f*sewn)},LLColor4(1.f,1.f,1.f,seen));
    }
}

void Hud::drawPatch(S32 i,F32 heat,bool down)
{
    const Lie q=lie(i);
    if(q.alpha<.01f)return;
    const auto& patch=patches[i];
    const Cut& c=*patch.art;
    const bool sealed=mShown>.92f;
    // They are slapped on one after another when the theme opens.
    constexpr F32 order[]={0.f,1.f,3.f,4.f,5.f,2.f,6.f};
    const F32 late=(mArrive-(mZipped?.35f:1.12f)-.085f*order[i])/.5f,come=mMotion?land(late):1.f;
    if(mMotion && late<=0.f)return;
    const F32 seen=q.alpha*(mMotion?unit(3.f*late):1.f),k=q.size;
    const F32 up=mMotion?mLift[i].value:heat,push=mMotion?mPushed[i].value:down?1.f:0.f;
    const F32 idle=mMotion?.55f*std::pow(unit(std::sin(mAge*F_TWO_PI/(8.f+1.7f*i)+7.f*chance(i,51))),24.f):0.f;
    const F32 alive=llmax(unit(up),idle);
    Pose p{q.x,q.y+2.5f*k*up,q.wide*(1.f+.055f*up-.05f*push)*(1.f+.8f*(1.f-come)),q.turn+.35f*(1.f-come),q.squash};
    if(mMotion)p.turn+=.030f*up*std::sin(3.1f*mAge+i)+.05f*mLift[i].velocity*.05f;
    shadow(mArt,c,p,.92f*seen,(3.2f+5.f*unit(up)-2.f*push+24.f*(1.f-come))*k);
    if(up>.01f)glow(mArt,c,p,LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],.55f*unit(up)*seen));
    print(i,p,alive,seen);
    const F32 tall=p.wide*c.h/c.w,fold=gather();
    if(mMotion && i<Tools && mPinAge[i]<.7f)gleam(mArt,c,p,1.5f*mPinAge[i]/.7f-.25f,.6f*seen,.2f);
    // How many are waiting: a red enamel pin on the lip.
    if(i==Chat && mUnread>0)
    {
        const F32 beat=mMotion && mBadge<.9f?land(mBadge/.9f):1.f,r=llmax(11.f,(sealed?10.5f:13.f)*(sealed?rowScale():patchScale()));
        const LLVector2 at=spot(c,p,sealed?.88f:.13f,.84f);
        const Pose pin{at.mV[VX],at.mV[VY],2.f*r*(1.f+.9f*(1.f-beat)),.3f*(1.f-beat)};
        const F32 pulse=mMotion?.5f+.5f*std::sin(3.4f*mAge):.4f;
        SignatureRest::glow(pin.x,pin.y,2.5f*r,2.5f*r,blood%(.40f*pulse*seen));
        shadow(mArt,Art::enamel,pin,.9f*seen,2.f*k);
        put(mArt,Art::enamel,pin,LLColor4(1.f,1.f,1.f,seen));
        const std::string many=mUnread>99?"99+":std::to_string(mUnread);
        write(many,pin.x,pin.y,2.f*r,(mUnread>99?.78f:mUnread>9?.98f:1.16f)*r,pearl%seen,Face::Bold);
    }
    // Its name, on a tag along the lower edge. Sealed, the tag unrolls beside it.
    const F32 gone=mShown>.5f?1.f:0.f,rs=rowScale();
    if(gone>0.f)
    {
        const F32 out=mMotion?ease(unit(up)):heat;
        const F32 px=13.f*rs,wide=measure(names[i],px,Face::Serif)+80.f*2.05f*px/Art::tag.h;
        label(names[i],q.x+.5f*q.wide+10.f*rs+.5f*wide,q.y,px,1.f,out*ease((mShown-.86f)/.14f),0.f,mSew[i],out);
        return;
    }
    const F32 px=12.2f*k,flat=unit((fold-.72f)*5.f)*(mMotion?ease((mArrive-1.55f-.05f*order[i])/.35f):1.f);
    const F32 legible=px<9.4f?unit(up):1.f;
    label(names[i],p.x,p.y-.47f*tall-3.f*k,llmax(px,9.4f),unit(up),seen*flat*legible,.35f*p.turn,mSew[i]);
    if(i==Tools)return;
    // Its safety pin.
    const F32 turned=mTurn[i].value,over=mHover[Pin+i],on=mMotion?land((mArrive-1.75f-.06f*order[i])/.5f):1.f;
    const F32 rest=.80f+.20f*unit(turned)+.2f*over;
    safety(p.x+patch.pinX*k*fold,p.y-patch.pinY*k,49.f*k*(1.f+.12f*over+.5f*(1.f-on)),patch.pinTurn+.42f*(1.f-turned)+.06f*over*std::sin(5.f*mAge),
        turned,over,seen*flat*unit(rest)*unit(3.f*on));
}

void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    if(box.isEmpty())return;
    drawPatch(Tools,over?1.f:mHover[Tools],down);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

// Leather, stretched to size between its four rivets. It turns about a point
// with everything that is on it.
void Hud::hide(F32 l,F32 t,F32 r,F32 b,F32 k,F32 turn,F32 px,F32 py)
{
    const Cut& c=Art::leather;
    const F32 cs=std::cos(turn),sn=std::sin(turn),ex=llmin(92.f*k,.5f*(r-l)),ey=llmin(74.f*k,.5f*(t-b));
    const F32 X[]={l,l+ex,r-ex,r},Y[]={b,b+ey,t-ey,t};
    const F32 U[]={.5f,92.f,c.w-92.f,c.w-.5f},V[]={c.h-.5f,c.h-74.f,74.f,.5f};
    cast(l,t,r,b,22.f*k,7.f*k,.92f);
    mArt.weave(3,3,LLColor4(.97f,.96f,.98f,1.f),[&](F32 u,F32 v)
    {
        const F32 x=X[ll_round(3.f*u)]-px,y=Y[ll_round(3.f*v)]-py;
        return LLVector2(px+x*cs-y*sn,py+x*sn+y*cs);
    },[&](F32 u,F32 v,const LLVector2&){return LLVector2(c.x+U[ll_round(3.f*u)],c.y+V[ll_round(3.f*v)]);});
}

// A cross in red thread, one stitch and then the other.
void Hud::cross(F32 x,F32 y,F32 size,F32 heat,F32 alpha)
{
    if(alpha<.01f)return;
    const F32 wide=size*(1.f+.10f*heat),v=.90f+.10f*heat;
    const Pose p{x,y,wide,.16f*heat};
    Pose under=p;under.x+=.05f*size;under.y-=.09f*size;
    put(mArt,Art::cross,under,ink%(.85f*alpha));
    put(mArt,Art::cross,p,LLColor4(v,v,v,alpha));
    lift(mArt,Art::cross,p,LLColor4(1.f,.7f,.7f,.4f*heat*alpha));
}

// A round pin on the leather: microphone, speaker, viewfinder. What is off is
// crossed out in red thread.
void Hud::badge(const Cut& c,S32 id,F32 x,F32 y,F32 size,F32 turn,F32 barred,F32 awake)
{
    const F32 heat=mHover[id],held=mButton[id] && mButton[id]->hasMouseCapture()?1.f:0.f,v=.88f+.12f*heat-.34f*unit(barred);
    const Pose p{x,y+1.5f*heat,size*(1.f+.07f*heat-.07f*held),turn+(mMotion?.05f*heat*std::sin(4.f*mAge):0.f)};
    if(awake>.01f)
    {
        // The louder it hears you, the redder.
        const F32 wide=size*(.92f+.62f*mLevel);
        SignatureRest::glow(x,y,wide,wide,rose%((.34f+.42f*mLevel)*awake));
    }
    shadow(mArt,c,p,.95f,.07f*size*(1.f+heat-.6f*held));
    glow(mArt,c,p,LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],.7f*heat));
    put(mArt,c,p,LLColor4(v,v,v,1.f));
    lift(mArt,c,p,LLColor4(1.f,.95f,.9f,.18f*heat));
    if(barred>.01f)cross(p.x,p.y,.66f*size*mixed(1.7f,1.f,unit(barred)),heat,unit(1.6f*barred));
}

// Top right: a strip of leather held to the edge of the window with safety
// pins, a wallet chain under it, and on it where you are and what you have.
void Hud::drawLeather()
{
    if(mLeather.isEmpty())return;
    const bool stack=narrow(mW);
    const F32 s=stack?llclamp(mBox[Compass].getWidth()/44.f,.5f,.82f):mScale,h=F32(mH);
    const F32 come=mMotion?land((mArrive-.25f)/1.1f):1.f,up=(1.f-come)*130.f*s;
    const F32 l=F32(mLeather.mLeft),r=F32(mLeather.mRight),t=mLeather.mTop+up,b=mLeather.mBottom+up;
    const F32 turn=mMotion?.022f*mBelt.turn:0.f,px=.5f*(l+r),py=h+20.f*s,cs=std::cos(turn),sn=std::sin(turn);
    const auto about=[&](F32 x,F32 y){x-=px;y+=up-py;return LLVector2(px+x*cs-y*sn,py+x*sn+y*cs);};
    if(!stack)
    {
        const LLVector2 a=about(l+20.f*s,b-up+14.f*s),e=about(r-20.f*s,b-up+14.f*s);
        const F32 sag=(27.f+4.f*mLinks.turn)*s;
        LLVector2 a2=a,e2=e;a2.mV[VY]-=3.f*s;e2.mV[VY]-=3.f*s;
        chain(mArt,Art::links,a2,e2,sag,14.f*s,ink%.42f);
        chain(mArt,Art::links,a,e,sag,14.f*s,LLColor4(.96f,.96f,.97f,1.f));
    }
    hide(l,t,r,b,stack?.30f:.40f*s,turn,px,py);
    if(!stack)for(F32 x:{l+88.f*s,r-160.f*s})
    {
        const LLVector2 at=about(x,h-5.f*s);
        safety(at.mV[VX],at.mV[VY],43.f*s,turn-F_PI*.5f+.10f,1.f,.25f,1.f);
    }
    // The compass: barbed wire, and a needle whose bone half finds north.
    const LLVector2 wheel=about(F32(mBox[Compass].getCenterX()),F32(mBox[Compass].getCenterY()));
    const F32 heat=mHover[Compass],across=50.f*s*(1.f+.06f*heat);
    const Pose wire{wheel.mV[VX],wheel.mV[VY],across,turn+(mMotion?.25f*heat*std::sin(1.4f*mAge):0.f)};
    shadow(mArt,Art::barb,wire,.95f,4.f*s);
    glow(mArt,Art::barb,wire,LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],.7f*heat));
    put(mArt,Art::barb,wire,LLColor4(.95f,.95f,.96f,1.f));
    const Pose north{wire.x,wire.y,.80f*across,F_PI*.5f+mNeedle.value+turn+(mMotion?.03f*drift(1.7f*mAge,4.f):0.f)};
    shadow(mArt,Art::north,north,.9f,3.f*s);
    put(mArt,Art::north,north,LLColor4(1.f,1.f,1.f,1.f));
    // Where this is.
    const auto& place=mBox[Place];
    const F32 left=F32(place.mLeft)+3.f*s,room=place.getWidth()-6.f*s,here=mHover[Place];
    const F32 y1=stack?h-15.f:place.getCenterY()+10.f*s,y2=stack?h-32.f:place.getCenterY()-11.f*s;
    const F32 big=fitted(mPlace,stack?13.f:16.5f*s,Face::Serif,room,.72f);
    const LLVector2 name=about(left,y1);
    write(mPlace,name.mV[VX],name.mV[VY],room,big,mix(bone,pearl,here),Face::Serif,LLFontGL::LEFT,turn);
    if(here>.01f)
    {
        const F32 length=llmin(room,measure(mPlace,big,Face::Serif))*ease(here),pace=6.5f*s;
        for(F32 a=0.f;a<length-1.f;a+=pace)
        {
            const LLVector2 p=about(left+a,y1-.66f*big),q=about(left+llmin(length,a+.6f*pace),y1-.66f*big);
            stitch(p.mV[VX],p.mV[VY],q.mV[VX],q.mV[VY],llmax(1.1f,1.5f*s),blood%.95f);
        }
    }
    // The hour, what is in the purse, and how fast it all runs.
    const std::string parts[]={mClock,mBalance,mRate};
    F32 line=stack?10.5f:llmax(9.f,12.f*s);
    const F32 space=1.45f*line;
    F32 total=measure(parts[0],line,Face::Plain)+space+measure(parts[1],line,Face::Plain);
    const F32 more=mRate.empty()?0.f:space+measure(parts[2],line,Face::Plain);
    const bool rate=more>0.f && total+more<room/.80f;
    if(rate)total+=more;
    const F32 fit=llclamp(room/llmax(1.f,total),.72f,1.f);
    line*=fit;
    F32 x=left;
    for(S32 i=0;i<(rate?3:2);++i)
    {
        if(i)
        {
            const LLVector2 at=about(x+.5f*space*fit,y2);
            put(mArt,Art::cross,{at.mV[VX],at.mV[VY],.62f*line,turn},LLColor4(1.f,1.f,1.f,.95f));
            x+=space*fit;
        }
        const LLVector2 at=about(x,y2);
        const F32 wide=measure(parts[i],line,Face::Plain);
        write(parts[i],at.mV[VX],at.mV[VY],llmin(wide+4.f,left+room-x+2.f),line,mix(ash,bone,i==1?.85f:.45f),Face::Plain,LLFontGL::LEFT,turn);
        x+=wide;
    }
    const Cut* pins[]={&Art::mic,&Art::speaker,&Art::finder};
    for(S32 i=0;i<3;++i)
    {
        const auto& box=mBox[Talk+i];
        const LLVector2 at=about(F32(box.getCenterX()),F32(box.getCenterY()));
        const F32 pop=mMotion?land((mArrive-.85f-.13f*i)/.5f):1.f;
        if(mMotion && mArrive<.85f+.13f*i)continue;
        badge(*pins[i],Talk+i,at.mV[VX],at.mV[VY],(stack?34.f:42.f)*s*(1.f+.8f*(1.f-pop)),turn,i<2?mBarred[i].value:0.f,i==0 && voiceOn()?1.f:0.f);
    }
}

// Split light: an eye sewn into the other corner of the jacket. It sees the
// world the way you tell it to.
void Hud::drawWatcher()
{
    const auto& box=mBox[Look];
    if(box.isEmpty())return;
    const bool tiny=smallDial();
    const F32 w=F32(mW),s=tiny?.42f:llmin(mScale,llmin(box.getWidth()/252.f,box.mTop/172.f)),t=mMotion?mAge:0.f;
    const F32 heat=llmax(mHover[Look],mSampling?1.f:0.f),wake=mMotion?mWatch.value:heat;
    const F32 come=mMotion?ease((mArrive-.55f)/.8f):1.f;
    if(come<.01f)return;
    const F32 x=tiny?w-43.f:w-117.f*s,y=tiny?50.f:103.f*s,down=(1.f-come)*190.f*s;
    if(!tiny)
    {
        // The corner of cloth it is sewn to. Two arms hold on from behind it.
        const F32 a=262.f*s,b=170.f*s;
        constexpr S32 count=30;
        std::array<LLVector2,count> edge;
        for(S32 i=0;i<count;++i)
        {
            const F32 q=F_PI*.5f*i/(count-1),c=std::cos(q),n=std::sin(q);
            edge[i]=LLVector2(w-a*std::pow(llmax(0.f,c),.62f),b*std::pow(llmax(0.f,n),.62f)-down);
        }
        constexpr Knot rising[]={{16,34},{4,4},{-12,-30},{-14,-62},{4,-86},{30,-88},{42,-68},{32,-50},{18,-54}};
        constexpr Knot creeping[]={{34,16},{0,4},{-34,-6},{-66,4},{-88,28},{-84,54},{-62,58},{-56,42}};
        const F32 force=unit(.7f*wake+(mBlade<1.15f?std::sin(F_PI*mBlade/1.15f):0.f));
        const LLVector2 up=edge[19],side=edge[7];
        limb(Art::gazer,.5f,true,rising,S32(std::size(rising)),{up.mV[VX],up.mV[VY],.82f*s,.82f*s,25.f*s,come*mixed(.66f,1.f,force),t+1.1f,.6f*force,9.f});
        limb(Art::suckers,.52f,true,creeping,S32(std::size(creeping)),{side.mV[VX],side.mV[VY],.62f*s,.62f*s,20.f*s,come*mixed(.55f,1.f,force),t+4.3f,.6f*force,9.f,0.f,0.f,1.f,true});
        // Its shade on the world, then the denim itself.
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        for(S32 i=0;i+1<count;++i)
        {
            const auto rimmed=[&](S32 j,F32 out,F32 dark)
            {
                const F32 dx=edge[j].mV[VX]-w,dy=edge[j].mV[VY]+down,long_=llmax(1.f,std::hypot(dx,dy));
                gGL.color4fv((ink%dark).mV);gGL.vertex2f(edge[j].mV[VX]+dx/long_*out*s,edge[j].mV[VY]+dy/long_*out*s);
            };
            rimmed(i,-6.f,.66f);rimmed(i+1,-6.f,.66f);rimmed(i+1,17.f,0.f);
            rimmed(i,-6.f,.66f);rimmed(i+1,17.f,0.f);rimmed(i,17.f,0.f);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        const Cut& c=Art::denim;
        const auto cloth=[&](F32 u,F32 v)
        {
            const LLVector2& at=edge[ll_round(v*(count-1))];
            return LLVector2(mixed(at.mV[VX],w+3.f,u),at.mV[VY]);
        };
        mArt.weave(1,count-1,LLColor4(.80f,.79f,.82f,1.f),cloth,[&](F32,F32,const LLVector2& at)
        {
            const F32 p=(at.mV[VX]-w+284.f*s)/(300.f*s),q=(at.mV[VY]+down)/(300.f*s);
            return LLVector2(c.x+.5f+(c.w-1)*unit(1.f-p),c.y+.5f+(c.h-1)*unit(1.f-q));
        });
        // Dark towards the corner, so that the eye and the words stand out.
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        const auto shade=[&](F32 u,S32 j)
        {
            const LLVector2 at=cloth(u,F32(j)/(count-1));
            const F32 dx=(at.mV[VX]-x)/(126.f*s),dy=(at.mV[VY]-y+down)/(78.f*s);
            gGL.color4fv((ink%(.12f+.62f*unit(1.25f-.8f*std::hypot(dx,dy)))).mV);gGL.vertex2f(at.mV[VX],at.mV[VY]);
        };
        for(S32 j=0;j+1<count;++j)for(S32 i=0;i<8;++i)
        {
            const F32 p=i/8.f,q=(i+1)/8.f;
            shade(p,j);shade(q,j);shade(q,j+1);shade(p,j);shade(q,j+1);shade(p,j+1);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        std::array<LLVector2,count> sewn;
        for(S32 i=0;i<count;++i)
        {
            const F32 q=F_PI*.5f*i/(count-1),c2=std::cos(q),n=std::sin(q);
            sewn[i]=LLVector2(w-(a-9.f*s)*std::pow(llmax(0.f,c2),.62f),(b-9.f*s)*std::pow(llmax(0.f,n),.62f)-down);
        }
        piping(sewn.data(),count,18.f*s,.92f,1.f);
    }
    // The eye. Its lids fall and rise again on the new look.
    const S32 look=shownLook();
    const F32 shut=mMotion && mBlade<.62f?std::sin(F_PI*mBlade/.62f):0.f;
    const F32 beat=std::fmod(t,5.9f),blink=mMotion && beat>5.66f?std::sin(F_PI*(beat-5.66f)/.24f):0.f;
    const F32 rise=mMotion?land((mArrive-1.55f)/.9f):1.f,open=llmax(0.f,rise*(.84f+.16f*wake)*(1.f-shut)*(1.f-blink));
    F32 lookX=.22f*drift(.29f*t,1.f),lookY=.22f*drift(.23f*t,8.f);
    if(mPointing || mSampling)
    {
        const F32 dx=mMouseX-x,dy=mMouseY-y,away=std::hypot(dx,dy),reach_=llmax(150.f*s,away);
        const F32 eager=mMotion?unit(1.35f-away/(900.f*mScale)):0.f;
        lookX=mixed(lookX,dx/reach_,eager);lookY=mixed(lookY,dy/reach_,eager);
    }
    // What it is looking through: bone, black, silver, blue steel.
    struct Sight {const Cut* iris;S32 pupil;LLColor4 tint;};
    const Sight sights[]={{&Art::iris,3,LLColor4(1.f,.95f,.90f,1.f)},{&Art::ember,0,LLColor4(.92f,.80f,.80f,1.f)},
        {&Art::ember,1,LLColor4(1.f,1.f,1.f,1.f)},{&Art::iris,2,LLColor4(.42f,.60f,.92f,1.f)}};
    // The old one stays until the lids have met.
    const auto& sight=sights[mMotion && mBlade<.31f?mPrevious:look];
    const F32 wide=(tiny?78.f:182.f*s)*(1.f+.03f*wake);
    shadow(mArt,Art::lids,{x,y-down,wide},.95f,6.f*s);
    if(wake>.01f)glow(mArt,Art::lids,{x,y-down,wide},LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],.6f*wake));
    gaze(x,y-down,wide,0.f,open,lookX,lookY,*sight.iris,mixed(.25f,.8f,wake),mDial.value,sight.pupil,.34f,sight.tint,1.f);
    SignatureRest::glow(x,y-down,.40f*wide,.26f*wide,rose%(.16f*open));
    if(tiny){label("Split light",x-4.f,18.f-down,10.5f,heat,1.f);return;}
    // Its name in black letter, and the look on a tag below.
    const F32 read=mMotion?ease((mArrive-1.7f)/.5f):1.f;
    write("Split light",x-3.f*s,38.f*s-down,200.f*s,23.f*s,mix(bone,pearl,heat)%read,Face::Gothic);
    label(looks[look].name,x-3.f*s,14.5f*s-down,llmax(8.2f,10.8f*s),heat,read,mMotion && mFlash<1.2f?.10f*std::exp(-3.f*mFlash)*std::sin(15.f*mFlash):0.f,mSampling?0.f:unit(mFlash*2.2f)*unit(3.f-2.f*mFlash));
}

// Four cloths on a strip that is drawn out of the eye. They lie exactly under
// the stops of the pointer.
void Hud::drawSamples()
{
    if(mRibbon<=.002f || mSettings)return;
    const F32 amount=ease(mRibbon),pitch=swatchPitch(),first=swatchStart(),k=llclamp(pitch/78.f,.55f,1.f)*llmax(.85f,llmin(1.15f,mScale));
    const F32 y=F32(swatchY()),edge=F32(mW)+4.f,end=first-(lookCount-1)*pitch,size=llmin(50.f*k,pitch-7.f);
    const F32 left=llmax(4.f,first-.5f*size-14.f-amount*(first-end)),top=y+.5f*size+13.f,low=y-.5f*size-(pitch<56.f?20.f:23.f);
    cast(left,top,edge,low,13.f,6.f,.95f*amount);
    weave(left,top,edge,low,190.f,.70f,amount);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gl_rect_2d(LLRect(ll_round(left),ll_round(top),mW,ll_round(low)),ink%(.34f*amount),true);
    hem(LLVector2(left,top-5.f),LLVector2(edge,top-5.f),10.f,.95f,amount);
    hem(LLVector2(left,low+5.f),LLVector2(edge,low+5.f),10.f,.95f,amount);
    hem(LLVector2(left+5.f,top),LLVector2(left+5.f,low),10.f,.95f,amount);
    const Cut* cloths[]={&Art::linen,&Art::velvet,&Art::satin,&Art::indigo};
    const bool few=pitch<68.f;
    for(S32 i=0;i<lookCount;++i)
    {
        const F32 x=first-i*pitch,seen=amount*ease((x-left-12.f)/24.f);
        if(seen<.01f)continue;
        const bool chosen=shownLook()==i;
        const F32 hop=chosen?(mMotion && mFlash<.5f?land(mFlash/.5f):1.f):0.f;
        const Pose p{x,y+4.f+3.f*hop,size*(1.f+.10f*hop),.03f*std::sin(9.f*i)+(chosen?-.05f:0.f)};
        shadow(mArt,Art::linen,p,.95f*seen,3.f+4.f*hop);
        if(chosen)glow(mArt,Art::linen,p,LLColor4(blood.mV[0],blood.mV[1],blood.mV[2],.7f*seen));
        const F32 v=chosen?1.f:.80f;
        put(mArt,*cloths[i],p,LLColor4(v,v,v,seen));
        if(chosen)safety(p.x,p.y+.40f*p.wide,.72f*p.wide,-.10f,hop,.3f,seen);
        if(!few)write(looks[i].name,x,low+15.f,pitch-2.f,11.5f,mix(ash,pearl,chosen?1.f:0.f)%seen,chosen?Face::Bold:Face::Plain);
    }
    if(few)write(looks[shownLook()].name,.5f*(left+mW),low+14.f,120.f,12.f,pearl%amount,Face::Bold);
}

// A pocket sewn on: denim, thread down its sides, and a flap that is held shut
// by a skull. above is how far the flap stands over it, lip how far it hangs in.
void Hud::pocket(F32 l,F32 t,F32 r,F32 b,F32 above,F32 lip_,F32 u,F32 on)
{
    cast(l,t,r,b,20.f*u,9.f*u,.96f*on);
    weave(l,t,r,b,230.f*u,.62f,on);
    // Deep under the flap, and dark enough to read on.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const F32 X[]={l,r},Y[]={t,t-lip_-20.f*u,b+.25f*(t-b),b};
    const F32 dark[]={.90f,.56f,.46f,.62f};
    for(S32 j=0;j<3;++j)
    {
        const auto corner=[&](S32 i,S32 k){gGL.color4fv((ink%(dark[k]*on)).mV);gGL.vertex2f(X[i],Y[k]);};
        corner(0,j);corner(0,j+1);corner(1,j+1);corner(0,j);corner(1,j+1);corner(1,j);
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    const F32 wide=14.f*u,in=.5f*wide;
    hem(LLVector2(l+in,t),LLVector2(l+in,b),wide,.95f,on);
    hem(LLVector2(r-in,b),LLVector2(r-in,t),wide,.95f,on);
    hem(LLVector2(l,b+in),LLVector2(r,b+in),wide,.95f,on);
    const Cut& c=Art::flap;
    const F32 across=r-l+16.f*u,tall=above+lip_,mid=.5f*(l+r);
    const Pose p{mid,t+above,across,0.f,1.f,tall/(across*c.h/c.w)};
    const Pose hangs{p.x+(c.px-.5f)*across,p.y-(1.f-c.py)*tall,across,0.f,1.f,p.sy};
    shadow(mArt,c,hangs,.98f*on,7.f*u);
    put(mArt,c,hangs,LLColor4(1.f,1.f,1.f,on));
    const LLVector2 at=spot(c,hangs,.5168f,.20f);
    const F32 beat=mMotion?1.f+.02f*std::sin(1.3f*mAge):1.f;
    const Pose head{at.mV[VX],at.mV[VY],33.f*u*beat};
    shadow(mArt,Art::death,head,.98f*on,4.f*u);
    put(mArt,Art::death,head,LLColor4(1.f,1.f,1.f,on));
    // Its sockets are not quite empty.
    const F32 look=mMotion?.55f+.45f*std::sin(.8f*mAge):.6f;
    for(F32 side:{-.21f,.21f})
    {
        const LLVector2 e=spot(Art::death,head,.5f+side,.565f);
        SignatureRest::glow(e.mV[VX],e.mV[VY],5.5f*u,5.5f*u,blood%(.75f*look*on));
    }
}

void Hud::drawPocket()
{
    const auto& r=mPocket;
    if(r.isEmpty())return;
    const F32 u=llclamp(r.getWidth()/258.f,.7f,1.25f),on=mMotion?ease(mSheet/.14f):1.f;
    const F32 dy=mMotion?-34.f*u*(1.f-land(mSheet/.55f)):0.f;
    const F32 l=F32(r.mLeft),e=F32(r.mRight),t=r.mTop+dy,b=r.mBottom+dy;
    pocket(l,t-7.f*u,e,b,llmin(11.f*u,mH-t+4.f),50.f*u,u,on);
    write("Seam",l+27.f*u,t-19.f*u,120.f*u,25.f*u,pearl%on,Face::Gothic,LLFontGL::LEFT);
    cross(F32(mBox[Close].getCenterX()),mBox[Close].getCenterY()+dy,17.f*u,mHover[Close],on);
    const char* rows[]={"Void & zipper motion","Seam sounds","Size","Themes","Notifications"};
    for(S32 i=0;i<Count-Choice;++i)
    {
        // The lines come up one after another as the pocket opens.
        const F32 seen=on*(mMotion?ease((mSheet-.08f-.06f*i)/.22f):1.f),heat=mHover[Choice+i];
        const auto& box=mBox[Choice+i];
        const F32 y=box.getCenterY()+dy,left=box.mLeft+8.f*u,right=box.mRight-6.f*u;
        if(i)
        {
            const F32 top=box.mTop+dy;
            for(F32 a=left;a<right-2.f;a+=9.f)stitch(a,top,llmin(right,a+5.f),top,1.f,ash%(.38f*seen));
        }
        if(heat>.01f)SignatureRest::glow(.5f*(left+right),y,.52f*(right-left),.55f*box.getHeight(),rose%(.34f*heat*seen));
        write(rows[i],left+4.f*u*heat-10.f*u*(1.f-seen),y,right-left-48.f*u,13.5f*u,mix(bone,pearl,heat)%seen,Face::Plain,LLFontGL::LEFT);
        if(i<2)
        {
            // Done up, it is on.
            const F32 shut=mSwitch[i].value,v=unit(shut);
            if(v>.01f)SignatureRest::glow(right-20.f*u,y,28.f*u,13.f*u,rose%(.42f*v*seen));
            safety(right-20.f*u,y+2.f*u,39.f*u,.20f*(1.f-v),shut,heat,seen*(.62f+.38f*v));
        }
        else if(i==Size-Choice)
        {
            // A small zipper. It is shut as far as the theme is large.
            const F32 from=mSize.from-7.f*u,to=mSize.to+7.f*u,x=mSize.handle(),pace=5.4f*u;
            const auto apart=[&](F32 e){return 4.2f*u*ease((e-x-3.f*u)/(26.f*u));};
            if(to-x>4.f)SignatureRest::glow(.5f*(x+to),y,.55f*(to-x),6.f*u,blood%((.50f+.30f*heat)*seen));
            for(S32 side=-1;side<=1;side+=2)
            {
                std::array<LLVector2,15> tape;
                for(S32 j=0;j<S32(tape.size());++j)
                {
                    const F32 e=mixed(from,to,F32(j)/(tape.size()-1));
                    tape[j]=LLVector2(e,y+side*(5.4f*u+apart(e)));
                }
                piping(tape.data(),S32(tape.size()),4.4f*u,.9f,seen);
                for(S32 j=0;(j+.75f)*pace<to-from;++j)
                {
                    const F32 e=from+(j+(side<0?.25f:.75f))*pace;
                    put(mArt,Art::fang,{e,y+side*(4.2f*u+apart(e)),(8.4f+.8f*heat)*u,-side*F_PI_BY_TWO,1.f,F32(side)},LLColor4(1.f,1.f,1.f,seen));
                }
            }
            const Pose body{x+3.f*u,y,(17.f+1.4f*heat+(mSizing?1.f:0.f))*u,-F_PI_BY_TWO};
            shadow(mArt,Art::slider,body,.95f*seen,2.f*u);
            put(mArt,Art::slider,body,LLColor4(1.f,1.f,1.f,seen));
            write(mSize.words(),right-4.f*u,y,56.f*u,12.5f*u,mix(ash,pearl,heat)%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else write("›",right-15.f*u+2.f*heat,y+1.f*u,20.f*u,20.f*u,mix(ash,blood,heat)%seen,Face::Serif);
    }
}

// The full list of tools is one big pocket. It lies over the flap, or beside
// the locked teeth.
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    // Under the name when there is room.
    const S32 above=62,below=ll_round(118.f*mDrop)+above;
    const S32 top=mH-(mShown<.5f && mH-below-tall>=20?below:llclamp((mH-tall-above)/2,8,46)+above);
    if(mPath.size()<2 || top-tall<6)return LLRect();
    const S32 open=ll_round(390.f*mScale),beside=mShown>.5f?stackEnd()+ll_round(64.f*rowScale()):0;
    const S32 left=beside?beside:llmax(14,(open-span)/2-6);
    if(left+span+14>mW)return LLRect();
    return LLRect(left,top,left+span,top-tall);
}

void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    mListed=mNow;
    const F32 above=llclamp(F32(mH-box.mTop)-2.f,16.f,58.f);
    pocket(box.mLeft-12.f,box.mTop+7.f,box.mRight+12.f,box.mBottom-16.f,above,46.f,1.f,1.f);
    write(title,.5f*(box.mLeft+box.mRight),box.mTop+.5f*above+7.f,box.getWidth()-60.f,llmin(29.f,.72f*above),pearl,Face::Gothic);
    cross(box.mRight-24.f,box.mTop-23.f,17.f,0.f,1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

// Pinned dock tools are buttons with barbed wire round them, along the hem.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mSettings || mPath.size()<2)return;
    const F32 k=llmax(.82f,patchScale());
    const S32 size=ll_round(43.f*k),step=size+5,left=ll_round(188.f*rowScale()),right=mBox[Look].mLeft-6;
    const S32 across=(right-left)/step;
    if(across<1)return;
    for(S32 i=0;i<places;++i)
    {
        const S32 row=i/across,y=9+size/2+row*(size+5);
        if(y+size/2>llmax(size+20,mH-ll_round(640.f*mDrop)+24))break;
        seats.push_back(centered(left+size/2+step*(i%across),y,size,size));
    }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // Pressed on like a rivet: it lands, rings and holds.
    const F32 hit=mMotion?AeloToolSeat::press(face,.42f):1.f,left=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.24f:face.open && !face.target?.55f:1.f,heat=face.target?1.f:face.heat;
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop),wide=1.05f*seat.getWidth()*hit*(1.f+.07f*heat-(face.down?.07f:0.f));
    const Pose p{x,y,wide,.3f*left*left*std::cos(19.f*left)+(mMotion?.10f*heat*std::sin(3.f*mAge):0.f)};
    if(!face.held)shadow(mArt,Art::barb,p,.95f*seen,.08f*wide);
    glow(mArt,Art::barb,p,LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],(.75f*heat+.8f*left*left)*seen));
    const F32 v=.88f+.12f*heat;
    put(mArt,Art::barb,p,LLColor4(v,v,v,seen));
    lift(mArt,Art::barb,p,LLColor4(1.f,.9f,.86f,(.16f*heat+.4f*left*left)*seen));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(face.open)
    {
        // An empty one wants a stitch.
        stitch(x-.15f*wide,y,x+.15f*wide,y,2.f,bone%seen);stitch(x,y-.15f*wide,x,y+.15f*wide,2.f,bone%seen);
        return;
    }
    const S32 size=ll_round(.42f*wide);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY()-1,size,size),ink%seen);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY(),size,size),mix(bone,pearl,heat)%seen);
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mPath.size()<2 || mOwner!=gAgentID)return;
    // From the back: the shade of the far tape, the dark and all that is in
    // it, then the denim, then what is sewn, pinned and hung on that.
    ribbon(-Head,mLength+Tail,3,[](const Rim&,S32 j){constexpr F32 at[]={-10.f,-17.f,-34.f};return at[j];},
        [](F32,S32 j){constexpr F32 dark[]={.80f,.55f,0.f};return ink%dark[j];});
    drawTrim(0.f,mRun.back(),-2.f,-16.f,false,.66f);
    drawDark();
    drawEyes();
    drawTeeth(false);
    drawArms();
    drawHand();
    drawPeek();
    drawCloth();
    drawTeeth(true);
    drawWord();
    if(rowAlpha(0.f)>.01f)
    {
        // The dead rose on the hem opens Seam's own settings.
        const F32 seen=rowAlpha(0.f),heat=mHover[Rose],k=patchScale(),come=mMotion?land((mArrive-1.7f)/.5f):1.f;
        const Pose p{40.f*gather()*mScale,mH-548.f*mDrop+2.f*k*heat,41.f*k*(1.f+.08f*heat+.8f*(1.f-come)),.05f+(mMotion?.05f*heat*std::sin(2.7f*mAge):0.f),gather()};
        const F32 on=seen*(mMotion?unit((mArrive-1.7f)*6.f):1.f),v=.86f+.14f*heat;
        shadow(mArt,Art::rose,p,.95f*on,(3.f+3.f*heat)*k);
        glow(mArt,Art::rose,p,LLColor4(rose.mV[0],rose.mV[1],rose.mV[2],.7f*heat*on));
        put(mArt,Art::rose,p,LLColor4(v,v,v,on));
        if(heat>.01f)label("Seam settings",p.x+78.f*k,p.y-2.f*k,11.5f*k,1.f,heat*on,0.f,0.f,heat);
    }
    for(S32 i=0;i<Tools;++i)
    {
        F32 heat=llmax(mHover[i],mHover[Pin+i]);
        for(S32 j=0;j<mStuds;++j)if(mShown>.92f && mStudTool[j]==i)heat=mHover[Stud+j];
        drawPatch(i,heat,false);
    }
    if(mSettings || mBox[Tools].isEmpty())drawPatch(Tools,mHover[Tools],false);
    drawPull();
    drawLeather();
    drawWatcher();
    drawSamples();
    if(mSettings)drawPocket();
    if(mUntil>mNow)
    {
        // Word from under the leather.
        const F32 px=12.5f*llclamp(mScale,.9f,1.2f),fade=unit(F32(mUntil-mNow)*3.f),wide=measure(mNote,px,Face::Serif)+110.f*2.05f*px/Art::tag.h;
        label(mNote,mW-14.f-.5f*wide,mLeather.mBottom-34.f*llclamp(mScale,.7f,1.2f),px,1.f,fade,0.f,0.f,mMotion?ease(F32(2.2-(mUntil-mNow))*6.f):1.f);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
