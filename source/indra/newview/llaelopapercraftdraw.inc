// SPDX-License-Identifier: LGPL-2.1-only
// How PAPERCRAFT looks: folded, painted paper with a small shadow under every
// piece. The pieces are painted once; what moves is drawn here.

// ---------------------------------------------------------------- paper
void Hud::glyph(Glyph mark,F32 x,F32 y,F32 size,const LLColor4& c)
{
    mPen.again();
    const Spot p=mPen.at(x,y);
    const S32 d=llmax(9,ll_round(size*mPen.size()));
    if(mPen.faded()*c.mV[3]>.01f)AeloRPDraw::icon(mark,centered(ll_round(p.x),ll_round(p.y),d,d),c%(c.mV[3]*mPen.faded()));
    mPen.again();
}
// The soft shadow of something flat with straight sides.
void Hud::cast(F32 x,F32 y,F32 w,F32 h,F32 soft_,F32 a)
{
    constexpr F32 third=1.f/3.f;
    mPen.nine(Art::Cast,x-soft_,y-soft_,w+2.f*soft_,h+2.f*soft_,{third,third,third,third},{2.f*soft_,2.f*soft_,2.f*soft_,2.f*soft_},a,dark);
}
// A painted piece with its own shadow, as high over the rest as lift says.
void Hud::lay(const Sprite& p,F32 x,F32 y,F32 w,F32 h,F32 lift,F32 a)
{
    for(S32 i=0;i<3;++i)
    {
        const F32 by=lift*(.10f+.24f*i);
        mPen.img(p,x-by,y-by+.55f*lift,w+2.f*by,h+2.f*by,.23f*a,dark);
    }
    mPen.img(p,x,y,w,h,a);
}
// Patterned paper cut to a shape of straight bands: side(i) says how far down
// each edge is, and how much is cut off on the left and on the right.
template<class Side> void Hud::sheet(Paper paper,S32 bands,const Side& side,F32 x,F32 y,F32 w,F32 h,F32 k,F32 a)
{
    const auto to=[&](F32 u,F32 v){const std::array<F32,3> s=side(ll_round(v*bands));return Spot{x+mixed(s[1],w-s[2],u),y+s[0]};};
    if(paper!=White)
    {
        const Sprite& p=paper==Cream?Art::Page:paper==Rust?Art::RustPaper:Art::NavyPaper;
        const F32 z=llmin(k,.97f*p.w/llmax(1.f,w),.97f*p.h/llmax(1.f,h));
        mPen.lay(p,1,bands,to,[&](F32 u,F32 v){const Spot q=to(u,v);return Spot{.015f+(q.x-x)*z/p.w,.015f+(q.y-y)*z/p.h};},[&](F32,F32){return LLColor4::white%a;});
    }
    if(paper==Cream)return;
    const LLColor4 over=paper==White?rgb(0xfffcf2)%(.95f*a):paper==Rust?rgb(0x9c2a18)%(.60f*a):rgb(0x121e3e)%(.64f*a);
    mPen.mesh(1,bands,to,[&](F32,F32){return over;});
}
// A strip of paper with its corners cut.
void Hud::strip(F32 x,F32 y,F32 w,F32 h,Paper paper,F32 cut,F32 a)
{
    cut=llmin(cut,.45f*h);
    cast(x,y+3.f,w,h,6.f,.50f*a);
    const F32 down[]={0.f,cut,h-cut,h};
    sheet(paper,3,[&](S32 i){const F32 in_=i==0 || i==3?cut:0.f;return std::array<F32,3>{down[i],in_,in_};},x,y,w,h,2.4f,a);
    const Spot at[]={{x+cut,y},{x+w-cut,y},{x+w,y+cut},{x+w,y+h-cut},{x+w-cut,y+h},{x+cut,y+h},{x,y+h-cut},{x,y+cut}};
    mPen.stroke(8,[&](S32 i){return at[i];},1.3f,gold%a,true);
}
// A slip with one corner folded over. It folds a little more under the pointer.
void Hud::note(F32 x,F32 y,F32 w,F32 h,Paper paper,F32 lit,F32 a)
{
    const F32 e=llmin(8.f+9.f*lit,.7f*h);
    const bool coloured=paper==Rust || paper==Navy;
    cast(x,y+2.f+2.f*lit,w,h,4.f+3.f*lit,(.34f+.12f*lit)*a);
    const F32 down[]={0.f,h-e,h};
    sheet(paper,2,[&](S32 i){return std::array<F32,3>{down[i],0.f,i==2?e:0.f};},x,y,w,h,2.4f,a);
    const Spot at[]={{x,y},{x+w,y},{x+w,y+h-e},{x+w-e,y+h},{x,y+h}};
    mPen.stroke(5,[&](S32 i){return at[i];},1.1f,(coloured?rgb(0xe9c37c):rgb(0xc6923c)%.75f)%a,true);
    const Spot ear[]={{x+w-e,y+h},{x+w,y+h-e},{x+w-e,y+h-e}};
    const LLColor4 c=(coloured?rgb(0xf4e3bd):gold)%a;
    mPen.fill(3,[&](S32 i){return ear[i];},x+w-.7f*e,y+h-.7f*e,[&](F32,F32){return c;});
}
// A picture cut round. u, v and du are shares of the painting.
void Hud::roundel(const Sprite& p,F32 x,F32 y,F32 r,F32 u,F32 v,F32 du)
{
    const F32 dv=du*p.w/p.h;
    mPen.lay(p,28,1,[&](F32 a,F32 d){return Spot{x+r*d*std::cos(F_TWO_PI*a),y+r*d*std::sin(F_TWO_PI*a)};},
        [&](F32 a,F32 d){return Spot{u+.5f*du*(1.f+d*std::cos(F_TWO_PI*a)),v+.5f*dv*(1.f+d*std::sin(F_TWO_PI*a))};},[](F32,F32){return LLColor4::white;});
    mPen.ring(x,y,r,1.6f,gold);
}
void Hud::tip(const std::string& words,F32 x,F32 y,F32 a,LLFontGL::HAlign align)
{
    if(a<.02f)return;
    const F32 w=SignaturePiece::measure(words,15.f,SignaturePiece::Face::Serif)+32.f;
    const F32 left=align==LLFontGL::LEFT?x:align==LLFontGL::RIGHT?x-w:llclamp(x-.5f*w,4.f,llmax(4.f,right()-w-4.f));
    Hold hold(mPen);
    mPen.fade(unit(a));
    mPen.translate(0.f,-5.f*(1.f-unit(a)));
    strip(left,y-14.5f,w,29.f,Cream);
    title(words,left+.5f*w,y+.5f,15.f,ink,LLFontGL::HCENTER);
}
void Hud::badge(F32 x,F32 y,S32 n)
{
    mPen.shade(x,y+2.f,19.f,19.f,dark,.6f);
    mPen.dot(x,y,12.2f,pale);mPen.dot(x,y,10.4f,rust);
    mPen.text(n>99?"99+":std::to_string(n),x,y+.6f,n>99?10.f:13.f,LLColor4::white,LLFontGL::HCENTER);
}
void Hud::craneAt(F32 x,F32 y,F32 w,F32 bank,bool flying)
{
    const F32 h=w*Art::Crane.h/Art::Crane.w,f=mMotion?std::sin(mT*(flying?9.f:3.4f)+.01f*x):0.f;
    Hold hold(mPen);
    mPen.translate(x,y+.04f*f*w);mPen.rotate(bank+.04f*f);mPen.scale(1.f,.80f+.32f*f);
    lay(Art::Crane,-.5f*w,-.72f*h,w,h,.055f*w);
}
void Hud::lampAt(F32 x,F32 y,F32 w,F32 h,F32 warm)
{
    mPen.glow(x,y+.46f*h,(.9f+.5f*warm)*h,rgb(0xffaa5a),.32f+.6f*warm+(mMotion?.08f*std::sin(3.f*mT+x):0.f));
    lay(Art::Lantern,x-.5f*w,y,w,h,.08f*h);
}
// A window of folded paper: patterned head, a ribbon with its name, and one corner turned over.
void Hud::sheetOf(F32 x,F32 y,F32 w,F32 h,const std::string& words,S32 head)
{
    constexpr F32 e=30.f;
    cast(x,y+9.f,w,h,20.f,.62f);
    const F32 down[]={0.f,h-e,h};
    sheet(Cream,2,[&](S32 i){return std::array<F32,3>{down[i],0.f,i==2?e:0.f};},x,y,w,h,2.2f);
    const Sprite& p=*Art::HEADS[head%3];
    const F32 tall=llmin((w+6.f)*p.h/p.w,92.f),share=llmin(1.f,tall/((w+6.f)*p.h/p.w));
    cast(x,y+3.f,w,tall-5.f,8.f,.45f);
    mPen.part(p,0.f,.5f*(1.f-share),1.f,share,x-3.f,y-2.f,w+6.f,tall);
    // The creases it was folded along.
    const LLColor4 low_=rgb(0x5a4628)%.20f,high=LLColor4::white%.60f;
    for(const F32 by:{0.f,1.2f})
    {
        const auto& c=by>0.f?high:low_;
        mPen.line(x+.5f*w+by,y+tall,x+.5f*w+by,y+h-2.f,1.3f,c);
        mPen.line(x+2.f,y+.55f*h+by,x+w-2.f,y+.55f*h+by,1.3f,c);
    }
    mPen.wash(x,y+tall,.5f*w,h-tall-e,rgb(0x785a32)%0.f,rgb(0x785a32)%.09f,true);
    const Spot at[]={{x,y},{x+w,y},{x+w,y+h-e},{x+w-e,y+h},{x,y+h}};
    mPen.stroke(5,[&](S32 i){return at[i];},2.f,rgb(0xc6923c),true);
    const Spot ear[]={{x+w-e,y+h},{x+w,y+h-e},{x+w-e,y+h-e}};
    mPen.shade(x+w-e,y+h-e,.8f*e,.8f*e,dark,.4f);
    mPen.fill(3,[&](S32 i){return ear[i];},x+w-.7f*e,y+h-.7f*e,[&](F32,F32){return rust;});
    mPen.stroke(3,[&](S32 i){return ear[i];},1.2f,gold,true);
    const F32 tw=llmax(170.f,SignaturePiece::measure(words,19.f,SignaturePiece::Face::Serif)+110.f);
    lay(Art::Ribbon,x+.5f*(w-tw),y+tall-22.f,tw,43.f,5.f);
    title(words,x+.5f*w,y+tall-1.f,19.f,ink,LLFontGL::HCENTER,tw-70.f);
}

// ---------------------------------------------------------------- the air
void Hud::drawPetals()
{
    const F32 seen=mTrip.on?ramp(1.4f,2.2f,mTrip.t):1.f;
    if(seen<.01f)return;
    for(const auto& p:mPetals)
    {
        const F32 w=17.f*p.z;
        Hold hold(mPen);
        mPen.fade(unit(p.z)*seen);
        mPen.translate(p.x,p.y);mPen.rotate(p.q);mPen.scale(std::cos(p.p),.55f+.45f*std::sin(p.q));
        mPen.img(Art::Petal,-.5f*w,-.6f*w,w,1.2f*w);
    }
}
// Clouds, hills and a small fox, while the plane is in the air.
void Hud::drawFlight()
{
    const auto& f=mTrip;
    const F32 a=ramp(FOLD-.2f,FOLD+.4f,f.t)*(f.opening?1.f-ramp(0.f,.6f,f.open):1.f);
    if(a<.01f)return;
    static constexpr F32 wide[]={520.f,240.f,640.f,300.f},fast[]={2.2f,1.7f,3.1f,1.4f},high[]={90.f,250.f,330.f,40.f};
    for(S32 i=0;i<4;++i)
    {
        const Sprite& p=i%2?Art::Puff:Art::Cloud;
        const F32 h=wide[i]*p.h/p.w,x=right()+300.f-std::fmod(mScroll*fast[i]+560.f*i,right()+900.f);
        mPen.img(p,x,high[i]*low()/HIGH,wide[i],h,.96f*a);
    }
    {
        constexpr F32 W=2300.f;
        const F32 H=W*Art::Hills.h/Art::Hills.w,x=-std::fmod(1.6f*mScroll,2.f*W),y=low()-H+70.f+340.f*(1.f-a);
        // Every second one is mirrored, so that they join.
        for(S32 i=0;i<4;++i)
        {
            const F32 at=x+i*W;
            if(at>right() || at+W<0.f)continue;
            i%2?mPen.img(Art::Hills,at+W,y,-W,H):mPen.img(Art::Hills,at,y,W,H);
        }
    }
    if(!mFoxy.flies)return;
    Hold hold(mPen);
    mPen.fade(a);
    mPen.translate(0.f,low()-64.f-foxY());
    drawFox();
}
// Gold paper waves go out from you while you talk.
void Hud::drawVoice()
{
    if(mTalk.x<.02f || !mMotion)return;
    const auto& seen=AeloTrio::seen();
    const bool you=AeloTrio::active(AeloTrio::PAPERCRAFT) && seen.here;
    const F32 x=you?seen.x:cx(),y=you?seen.y-.72f*seen.tall:.5f*low();
    for(S32 i=0;i<5;++i)
    {
        const F32 u=fraction(.55f*mT+i/5.f),r=50.f+230.f*u;
        Hold hold(mPen);
        mPen.fade(unit(mTalk.x)*(1.f-u));
        for(S32 j=0;j<3;++j){mPen.arc(x+20.f,y,r-8.f*j,r-8.f*j,-.62f,.62f,3.f-j,lit_);mPen.arc(x-20.f,y,r-8.f*j,r-8.f*j,F_PI-.62f,F_PI+.62f,3.f-j,lit_);}
    }
}

// ---------------------------------------------------------------- behind the page
void Hud::drawBehind()
{
    const F32 k=lifted();
    if(k<.12f || mTrip.on)return;
    for(S32 i=0;i<mCards;++i)
    {
        F32 wide=0.f,turned=0.f;
        const Spot at=card(i,wide,turned);
        // A card stands up when the page has passed over it.
        const F32 s=mCardUp[i].x*ramp(40.f,130.f,uncovered(at.x,at.y)),u=unit(mCardOver[i].x);
        if(s<.01f)continue;
        const Sprite& p=*Art::CARDS[i];
        const F32 w=wide*(1.f+.08f*u),h=w*p.h/p.w,base=.28f*h,up=llclamp(s,0.f,1.25f)*.72f*h;
        Hold hold(mPen);
        mPen.translate(at.x-14.f*mLeanX.x,at.y-10.f*mLeanY.x+.5f*h-12.f*u);mPen.rotate(turned*(1.f-u));
        mPen.glow(0.f,-.4f*h,.8f*w,rgb(0xffc878),(.16f+.24f*u)*unit(s));
        for(S32 j=0;j<3;++j)
        {
            const F32 by=(1.2f+3.2f*j)*(1.f+.8f*u);
            mPen.part(p,0.f,.72f,1.f,.28f,-.5f*w-by,-base-by+8.f+6.f*u,w+2.f*by,base+2.f*by,.24f,dark);
            mPen.part(p,0.f,0.f,1.f,.72f,-.5f*w-by,-base-up-by+8.f+6.f*u,w+2.f*by,up+2.f*by,.18f,dark);
        }
        mPen.part(p,0.f,.72f,1.f,.28f,-.5f*w,-base,w,base);
        mPen.part(p,0.f,0.f,1.f,.72f,-.5f*w,-base-up,w,up+.5f);
        mPen.fade(unit(2.f*s-1.f));
        const auto* item=landmark(mCard[i]);
        const bool here=i==mHere,asked=i==mAsked;
        const std::string name=asked?std::string("Press again to fly there"):shortened(item?item->getName():"Unavailable",15.f,190.f);
        const F32 tw=SignaturePiece::measure(name,15.f,SignaturePiece::Face::Serif)+36.f;
        strip(-.5f*tw,8.f,tw,30.f,here || asked?Rust:Cream);
        title(name,0.f,23.5f,15.f,here || asked?cream:ink,LLFontGL::HCENTER,tw-16.f);
        for(S32 j=0;j<mDone && j<S32(mRoute.size());++j)if(mRoute[j].asset==mCard[i].asset){mPen.mid(Art::Seal,.40f*w,-.86f*h,40.f,41.f,.25f);break;}
    }
    const F32 t=ramp(.55f,1.f,k);
    if(t<.01f)return;
    Hold hold(mPen);
    mPen.fade(t);
    const F32 x=right()-36.f,y=low()*.862f;
    const S32 over=mHot>=Card && mHot<Card+mCards?mHot-Card:mAsked;
    const auto* chosen=over>=0 && over<mCards?landmark(mCard[over]):nullptr;
    const std::string line=chosen && over==mHere?"You are here. Press it to fold the page back":chosen?"Your screen folds itself and flies to "+shortened(chosen->getName(),15.f,260.f):mCards?"Pick a place, or press the page to fold it back":places()?"Save a landmark and it stands here":"Your landmarks are hidden here";
    mPen.shade(x-200.f,y+14.f,330.f,66.f,dark,.6f);
    title("Behind the page",x,y,34.f,cream,LLFontGL::RIGHT);
    mPen.text(line,x,y+32.f,15.f,rgb(0xffe2a6),LLFontGL::RIGHT);
}

// ---------------------------------------------------------------- the folding fan
void Hud::drawFan()
{
    const F32 open_=llclamp(mFan.x,0.f,1.05f),tall=(5.f*Stride+178.f)*smooth(open_);
    if(tall>3.f)
    {
        const F32 w=tall*Art::Ribs.w/Art::Ribs.h;
        {
            Hold hold(mPen);
            mPen.translate(-4.f,fanY());mPen.rotate(.05f*mGust.x+(mMotion?.006f*std::sin(.8f*mT):0.f));
            lay(Art::Ribs,0.f,-.5f*tall,w,tall,10.f);
        }
        if(mMotion)for(S32 i=0;i<7;++i)
        {
            const F32 a=-1.25f+.416f*i+.02f*std::sin(.6f*mT+i),r=.5f*tall,twinkle=.5f+.5f*std::sin(2.2f*mT+1.7f*i);
            mPen.glow(.62f*r*std::cos(a),fanY()+.96f*r*std::sin(a),12.f+7.f*twinkle,rgb(0xffd682),.5f*twinkle);
        }
    }
    LeafPose leaves[5];
    for(S32 i=0;i<5;++i)leaves[i]=leafPose(i);
    for(S32 i=0;i<5;++i)
    {
        const auto& l=leaves[i];
        if(l.open<.01f)continue;
        const F32 hot=unit(l.hot),seat=-.305f*FanW;
        Hold hold(mPen);
        mPen.fade(unit(1.6f*l.open));
        mPen.translate(l.x,l.y);mPen.rotate(l.turn);mPen.scale(1.f,llmax(.03f,l.edge));
        lay(l.back?Art::Navy:Art::Cream,-.5f*FanW,-.5f*FanH,FanW,FanH,7.f+6.f*hot);
        if(hot>.01f)mPen.img(Art::Rust,-.5f*FanW,-.5f*FanH,FanW,FanH,hot);
        if(mMotion)if(const F32 s=std::fmod(.10f*mT+.13f*i,1.6f);s<1.f)
        {
            // Light runs over the leaf.
            const F32 from=-.5f*FanW+16.f,to=.5f*FanW-26.f,at=-.5f*FanW+FanW*s;
            const auto bit=[&](F32 a,F32 b,F32 ca,F32 cb){const F32 x0=llclamp(a,from,to),x1=llclamp(b,from,to);if(x1>x0)mPen.wash(x0,-.5f*FanH+8.f,x1-x0,FanH-16.f,rgb(0xfffae6)%mixed(ca,cb,(x0-a)/(b-a)),rgb(0xfffae6)%mixed(ca,cb,(x1-a)/(b-a)),true);};
            bit(at-40.f,at,0.f,.30f);bit(at,at+40.f,.30f,0.f);
        }
        if(l.back){mPen.dot(seat,0.f,21.5f,gold);mPen.dot(seat,0.f,19.6f,teal);}
        mPen.glow(seat,0.f,36.f,rgb(0xffce78),.22f+.45f*hot);
        title(names[l.toy],-.175f*FanW+9.f*hot,.5f,18.5f,hot>.4f || l.back?cream:ink,LLFontGL::LEFT,150.f);
    }
    for(S32 i=0;i<5;++i)if(leaves[i].open>.7f && leaves[i].edge>.55f && leaves[i].back==mReverse)toy(i,leaves[i]);
    // The two small tags at the hinge.
    if(mTags.x<.01f)return;
    const F32 y=hingeY(),off=-240.f*(1.f-llclamp(mTags.x,0.f,1.1f));
    const auto tag=[&](S32 id,const Sprite& p,F32 x,F32 w,const std::string& words,const LLColor4& tone_,F32 by)
    {
        const F32 o=mHover[id].x;
        Hold hold(mPen);
        mPen.translate(x+off+4.f*o,y);mPen.scale(1.f+.05f*o);
        lay(p,-.5f*w,-19.f,w,38.f,5.f);
        title(words,by,.5f,15.5f,tone_,LLFontGL::HCENTER);
    };
    tag(Hinge,Art::Tag,46.f,96.f,mFanned?"Fold":"Open",ink,-8.f);
    tag(Flip,Art::Navy,160.f,124.f,mReverse?"Back":"Themes +",mHover[Flip].x>.4f?lit_:cream,0.f);
    // What the leaf under the pointer does.
    if(mTold.show>.01f && mTold.id>=0 && mTold.id<Hinge)
        if(const char* line=SignatureRest::about(tools[mTold.id]==Mixer?"Volume mixer":tools[mTold.id]==Themes?"Themes & appearance":names[mTold.id]))
            tip(line,FanW+34.f-14.f*(1.f-mTold.show),fanY()+(mTold.id%5-2)*Stride,mTold.show,LLFontGL::LEFT);
}
// A small origami stands on every leaf. Point at it and it stands up.
void Hud::toy(S32 i,const LeafPose& leaf)
{
    const S32 id=leaf.toy;
    const auto& t=mToy[id];
    const F32 u=llmax(0.f,t.up.x),s=llclamp(t.pop.x,0.f,1.35f),H=mixed(45.f,66.f,llclamp(u,0.f,1.15f)),T=mMotion?mT:0.f;
    const F32 seat=-.305f*FanW,c=std::cos(leaf.turn),n=std::sin(leaf.turn);
    const F32 x=leaf.x+seat*c,y=leaf.y+seat*n;
    if(s>.02f)
    {
        Hold hold(mPen);
        mPen.translate(x-5.f*u,y+.46f*H-9.f*u);
        mPen.shade(0.f,9.f*u,30.f*s,8.f*s,rgb(0x0a0e24),.6f);
        mPen.rotate(.5f*t.tilt.x+.6f*leaf.turn+(mMotion?.016f*std::sin(1.4f*T+1.3f*id):0.f));
        mPen.scale(s);
        const Sprite& p=*Art::TOYS[id];
        F32 h=H,w=h*p.w/p.h;
        const bool hot=u>.3f;
        const auto put=[&](F32 px,F32 py,F32 pw,F32 ph){lay(p,px,py,pw,ph,4.f);};
        switch(tools[id])
        {
            case Themes:
                // A windmill on its pole.
                mPen.scale(H/74.f);
                mPen.img(Art::ToyPole,-4.f,-38.f,8.f,40.f);
                mPen.translate(0.f,-43.f);mPen.rotate(t.spin);
                put(-31.f,-31.f,62.f,62.f);
                break;
            case Sky:
                mPen.glow(0.f,-.5f*h,.75f*h,rgb(0xffd682),.34f+.3f*u+.06f*std::sin(3.f*T));
                mPen.rotate(.05f*std::sin(1.7f*T));put(-.5f*w,-h,w,h);
                break;
            case Chat:
            {
                w=mixed(52.f,74.f,unit(u));h=w*p.h/p.w;
                const F32 f=hot?1.f+.16f*u*std::sin(22.f*T):1.f;
                put(-.5f*w,-.22f*H-2.f*std::abs(std::sin(2.f*T))-8.f*u-h*f,w,h*f);
                break;
            }
            case Places:mPen.rotate(.055f*(1.f+2.f*u)*std::sin(1.9f*T));put(-.5f*w,-h,w,h);break;
            case People:mPen.lean(0.f,(.02f+.07f*u)*std::sin(T*(hot?7.f:1.6f)));put(-.5f*w,-h,w,h);break;
            case Mixer:{const F32 b=1.f+std::abs(std::sin(T*(hot?8.f:2.6f)))*(.012f+.06f*u);mPen.scale(1.f/b,b);put(-.5f*w,-h,w,h);break;}
            case ToolCount:{const F32 b=1.f+std::sin(T*(hot?12.f:2.f))*(.02f+.10f*u);mPen.scale(b,2.f-b);put(-.47f*w,-.94f*h,.94f*w,.94f*h);break;}
            default:{const F32 b=1.f+std::sin(T*(hot?9.f:1.8f)+id)*(.008f+.03f*u);mPen.scale(b,2.f-b);put(-.5f*w,-h,w,h);break;}
        }
    }
    if(tools[id]==Chat && mNews.unread>0)badge(leaf.x+.40f*FanW,leaf.y-(mMotion?4.f*std::abs(std::sin(4.f*T)):0.f),mNews.unread);
}

// ---------------------------------------------------------------- the fox and its theatre
void Hud::drawFox()
{
    const auto& f=mFoxy;
    const bool flies=f.flies && mTrip.on,runs=mMotion && (flies || std::abs(f.v)>40.f),close=!mCovered && std::abs(mPointX-f.x)<130.f && std::abs(mPointY-foxY()+60.f)<120.f;
    S32 n=0;
    F32 side=1.f;
    if(runs){n=S32(f.frame)%8;side=flies || f.v>0.f?1.f:-1.f;}
    else if(f.asleep)n=3;
    else if(mT<f.happy)n=2;
    else if(mT-f.howl<2.2f){n=7;side=-1.f;}
    else if(close || mT<f.look || mPage==Page::Fold)n=1;
    else if(mMotion)
    {
        const S32 c=S32(mT/3.4f)%5;
        n=c==1?5:c==3?1:0;
        if(c==1)side=mPointX<f.x?-1.f:1.f;
    }
    const Sprite& p=runs?*Art::RUNS[n]:*Art::FOXS[n];
    const F32 k=mixed(.50f,.74f,unit(f.home.x)),q=.5f*f.squash.x,breath=runs || !mMotion?0.f:.014f*std::sin(mT*(f.asleep?1.6f:2.4f));
    Hold hold(mPen);
    mPen.translate(f.x,foxY());
    mPen.shade(0.f,llmax(0.f,f.hop.x),120.f*k,22.f*k,rgb(0x0c1028),.75f);
    {
        Hold body_(mPen);
        mPen.scale(side*k*(1.f-q),k*(1.f+q+breath));
        lay(p,-.5f*p.w+(runs?.6f*Art::RUN_AT[n].x:0.f),-p.h-(runs?Art::RUN_AT[n].y:0.f)+3.f,F32(p.w),F32(p.h),8.f);
    }
    if(f.asleep && mMotion)for(S32 i=0;i<3;++i)
    {
        const F32 u=fraction(.4f*mT+i/3.f);
        Hold z(mPen);
        mPen.fade(.9f*std::sin(F_PI*u));
        title("z",30.f+30.f*u+1.f,-71.f-50.f*u,14.f+10.f*u,dark,LLFontGL::HCENTER);
        title("z",30.f+30.f*u,-72.f-50.f*u,14.f+10.f*u,cream,LLFontGL::HCENTER);
    }
}
void Hud::drawTheatre()
{
    const F32 in_=mStage.x;
    if(in_<.01f)return;
    const F32 x=stageX(),off=270.f*(1.f-in_),H=StageW*Art::Stage.h/Art::Stage.w,top=ribbonY()+10.f-H,hot=unit(mHover[Trail].x),T=mMotion?mT:0.f;
    {
        Hold hold(mPen);
        mPen.translate(0.f,off);
        mPen.glow(x,top+.5f*H,.95f*StageW,rgb(0xffc878),.30f+.05f*std::sin(1.3f*T)+.12f*hot);
        lay(Art::Stage,x-.5f*StageW,top,StageW,H,12.f);
        mPen.glow(x,top+.40f*H,.40f*StageW,rgb(0xfff0c4),.30f+.07f*std::sin(1.3f*T));
        if(mMotion)
        {
            // Cranes over the moon and fireflies inside the arch.
            for(S32 i=0;i<2;++i)
            {
                const F32 u=fraction(mT/(13.f+4.f*i)+.45f*i),f=std::sin(F_PI*u);
                if(f>.05f)craneAt(x-90.f+180.f*u,top+44.f+18.f*i-14.f*f,(26.f-5.f*i)*(.6f+.4f*f),.12f-.24f*u,true);
            }
            for(S32 i=0;i<8;++i)
            {
                const F32 a=mT*(.35f+.03f*i)+2.1f*i,b=std::pow(.5f+.5f*std::sin(1.9f*mT+4.f*i),3.f);
                mPen.glow(x-118.f+F32((i*67)%236)+13.f*std::sin(a),top+.62f*H+F32((i*31)%46)-10.f*std::cos(1.3f*a),14.f,rgb(0xf0ffaa),b);
            }
        }
    }
    if(mFoxy.home.x>.5f || (mFoxy.home.to>.5f && std::abs(mFoxy.x-x)<10.f))drawFox();
    Hold hold(mPen);
    mPen.translate(0.f,off);
    if(mMotion)for(S32 i=0;i<7;++i)
    {
        const F32 u=fraction(.2f*mT+i/7.f),a=std::sin(F_PI*u),size=10.f+10.f*a;
        mPen.mid(i%2?Art::Petal:Art::Blossom,x+(i%2?-104.f:98.f)+22.f*std::cos(F_TWO_PI*u+i),top+38.f+96.f*u,size,size,4.f*u+i,a);
    }
    // Mail and stamps, on the two bands below.
    const auto band=[&](S32 id,F32 by,Paper paper,const std::string& words,S32 count)
    {
        const F32 u=mHover[id].x;
        Hold one(mPen);
        mPen.translate(x+by,low()-27.f+2.f*u);mPen.scale(1.f+.05f*u);
        strip(-70.f,-17.f,140.f,34.f,paper,9.f);
        title(words,count?-10.f:0.f,1.f,15.5f,u>.4f?rgb(0xffe2a6):cream,LLFontGL::HCENTER);
        if(count)badge(36.f,1.f,count);
    };
    band(Post,-74.f,Rust,"Mail",mNews.unread);
    band(Album,74.f,Navy,"Stamps",0);
    const F32 y=ribbonY()+1.f+std::sin(1.1f*T),lift=1.f+.03f*hot;
    lay(Art::Ribbon,x-173.f*lift,ribbonY()-43.f*lift+4.f+std::sin(1.1f*T),346.f*lift,86.f*lift,7.f);
    if(mGuiding.isNull())
    {
        title(hot>.4f?"Open trail":"Paper Trails",x,y,21.f,ink,LLFontGL::HCENTER);
        return;
    }
    // A needle that points at your stop, and how far it still is.
    {
        Hold needle(mPen);
        mPen.translate(x-78.f,y);
        mPen.dot(0.f,0.f,20.f,gold);mPen.dot(0.f,0.f,18.f,ink);
        mPen.rotate(mLocated?-mBearing:.5f*std::sin(2.4f*T));
        const Spot a[]={{0.f,-14.f},{6.f,9.f},{0.f,5.f}},b[]={{0.f,-14.f},{-6.f,9.f},{0.f,5.f}};
        mPen.fill(3,[&](S32 i){return a[i];},2.f,0.f,[](F32,F32){return rust;});
        mPen.fill(3,[&](S32 i){return b[i];},-2.f,0.f,[](F32,F32){return cream;});
    }
    const auto* item=landmark(mShortcut.id.notNull()?mShortcut:mDone<S32(mRoute.size())?mRoute[mDone]:Stop{});
    title(mLocated?(mMeters<1000.f?std::to_string(ll_round(mMeters))+" m":llformat("%.1f km",mMeters*.001f))+(mLevel>8.f?"  ↑":mLevel<-8.f?"  ↓":""):"Finding it…",x+18.f,y-8.f,18.f,ink,LLFontGL::HCENTER);
    mPen.text(shortened(item?item->getName():"Your stop",12.5f,150.f),x+18.f,y+11.f,12.5f,soft,LLFontGL::HCENTER);
}
// The way to a stop: petals over the ground, as far as it can be seen.
void Hud::drawGuide()
{
    if(mGuiding.isNull() || !mLocated || !mMotion || mPeel || mTrip.on)return;
    const auto& seen=AeloTrio::seen();
    const bool you=AeloTrio::active(AeloTrio::PAPERCRAFT) && seen.here;
    const F32 a=mMeters<14.f?mMeters/14.f:1.f,side=-std::sin(mBearing),ahead=std::cos(mBearing);
    const F32 x0=you?seen.x:cx(),y0=you?llmin(seen.y+14.f,low()-20.f):.9f*low(),far_=you?llclamp(seen.horizon+30.f,.3f*low(),y0-80.f):.55f*low();
    const F32 x1=x0+side*(ahead>0.f?.42f:.50f)*right(),y1=ahead>0.f?mixed(y0-30.f,far_,ahead):y0+20.f;
    for(S32 i=0;i<17;++i)
    {
        const F32 u=fraction(i/17.f+.05f*mT),e=.35f*u*u+.65f*u,z=mixed(1.9f,ahead>0.f?.5f:1.3f,e);
        const F32 x=mixed(x0,x1,e)+30.f*std::sin(2.6f*u+.2f)*(1.f-u),y=mixed(y0,y1,std::sqrt(e)*(ahead>0.f?1.f:.6f));
        Hold hold(mPen);
        mPen.fade(a*std::sin(F_PI*u));
        mPen.glow(x,y,22.f*z,rgb(0xffce78),.6f);
        mPen.translate(x,y-4.f*std::abs(std::sin(2.f*mT+i)));mPen.rotate(1.7f*i+.4f*mT);mPen.scale(1.f,.55f);
        mPen.img(i%3?Art::Petal:Art::Blossom,-9.f*z,-9.f*z,18.f*z,18.f*z);
    }
}
// The crane beside it: press or pull, and your bookmarks fan out.
void Hud::drawQuick()
{
    if(mStage.x<.01f)return;
    const Spot t=tab();
    const F32 k=mFold.x,u=mHover[Quick].x;
    if(k>.02f)mPen.box(0.f,0.f,right(),low(),ink%(.34f*unit(k)));
    {
        Hold hold(mPen);
        mPen.translate(t.x,t.y+200.f*(1.f-mStage.x));mPen.scale(1.f+.05f*u);
        lay(Art::Navy,-83.f,-24.f,166.f,48.f,7.f);
        const bool ends=mShortcut.id.notNull();
        title(mPage==Page::Fold?"Cancel":ends?"Stop guide":"Quick Fold",0.f,.5f,16.5f,u>.4f?lit_:cream,LLFontGL::HCENTER);
        if(k<.6f)craneAt(0.f,-44.f-7.f*u,104.f,-.03f,u>.3f);
    }
    if(k<.01f || mPage!=Page::Fold)return;
    for(S32 i=mChoices-1;i>=0;--i)
    {
        const S32 slot=llclamp((bookmarks-mChoices)/2+i,0,bookmarks-1);
        const F32 a=smooth(1.5f*k-.12f*slot),v=unit(mHover[Slip+i].x);
        if(a<.01f)continue;
        const Spot to=slip(i);
        const bool lit=v>.4f;
        Hold hold(mPen);
        mPen.fade(unit(2.f*a));
        mPen.translate(mixed(t.x,to.x,a)-8.f*v,mixed(t.y-30.f,to.y,a)-40.f*std::sin(F_PI*a));
        mPen.rotate(1.6f*(1.f-a)+(mMotion?.012f*std::sin(1.3f*mT+i):0.f));mPen.scale(1.f+.07f*v);
        lay(lit?Art::Rust:Art::Cream,-126.f,-33.f,252.f,66.f,8.f+5.f*v);
        roundel(*Art::CARDS[i],-78.f,0.f,22.f,.18f,.08f,.64f);
        const auto* item=landmark(mFavorites[i]);
        title(shortened(item?item->getName():"Unavailable",13.f,122.f),-48.f,.5f,16.f,lit?cream:ink,LLFontGL::LEFT,128.f);
    }
    if(k>.6f)craneAt(mBirdX.x,mBirdY.x-22.f,86.f,-.0016f*(mBirdX.to-mBirdX.x),std::hypot(mBirdX.to-mBirdX.x,mBirdY.to-mBirdY.x)>8.f);
    if(mChoice<0 || mChoice>=mChoices)return;
    const auto* item=landmark(mFavorites[mChoice]);
    const F32 x=stageX(),y=ribbonY()-250.f;
    Hold hold(mPen);
    mPen.fade(unit(mHover[Slip+mChoice].x));
    strip(x-130.f,y-34.f,260.f,68.f,Navy,14.f);
    title(shortened(item?item->getName():"Unavailable",18.f,226.f),x,y-11.f,18.f,cream,LLFontGL::HCENTER,230.f);
    mPen.text(mHolding?"Let go to walk there":"Press to walk there",x,y+13.f,13.5f,lit_,LLFontGL::HCENTER);
}

// ---------------------------------------------------------------- along the top
void Hud::garland(F32 x0,F32 y0,F32 x1,F32 y1,S32 seed)
{
    const F32 w=x1-x0;
    if(w<60.f)return;
    const S32 n=ll_round(w/21.f);
    const F32 T=mMotion?mT:0.f;
    const auto at=[&](F32 u){return Spot{x0+w*u+1.8f*std::sin(1.1f*T+seed)*std::sin(F_PI*u),y0+(y1-y0)*u+120.f*u*(1.f-u)+6.f*mGust.x*std::sin(F_PI*u)};};
    static const LLColor4 tones[]={rust,teal,gold,cream,rgb(0x3f7f78)};
    for(S32 i=0;i<n;++i)
    {
        if(i%5==2)continue;
        const Spot p=at((i+.5f)/n);
        Hold hold(mPen);
        mPen.translate(p.x,p.y);mPen.rotate(-(.20f*std::sin(2.2f*T-.6f*i+seed)+.05f+.5f*mGust.x));
        const Spot whole[]={{-8.f,0.f},{8.f,0.f},{0.f,18.f}},half[]={{0.f,0.f},{8.f,0.f},{0.f,18.f}};
        const LLColor4& c=tones[(i*3+seed)%5];
        mPen.shade(1.f,9.f,11.f,13.f,dark,.42f);
        mPen.fill(3,[&](S32 j){return whole[j];},0.f,6.f,[&](F32,F32){return c;});
        mPen.fill(3,[&](S32 j){return half[j];},2.7f,6.f,[](F32,F32){return ink%.20f;});
    }
    mPen.stroke(41,[&](S32 i){return at(i/40.f);},1.5f,string_);
    for(S32 i=2;i<n;i+=5)
    {
        const Spot p=at((i+.5f)/n);
        mPen.glow(p.x,p.y+13.f,30.f,rgb(0xffa74f),.62f*(.72f+.18f*std::sin(5.7f*T+1.7f*i+seed)));
        Hold hold(mPen);
        mPen.translate(p.x,p.y-2.f);mPen.rotate(.10f*std::sin(2.f*T+i)-.4f*mGust.x);
        constexpr F32 h=29.f;const F32 wide=h*Art::Lantern.w/Art::Lantern.h;
        mPen.img(Art::Lantern,-.5f*wide,0.f,wide,h);
    }
}
void Hud::drawTop()
{
    if(mTop.x<.004f)return;
    const F32 off=-(1.f-llclamp(mTop.x,0.f,1.2f))*190.f,T=mMotion?mT:0.f,c=cx();
    garland(284.f,30.f+off,c-209.f,24.f+off,1);garland(c+209.f,24.f+off,right()-294.f,30.f+off,3);
    {
        Hold hold(mPen);
        mPen.translate(0.f,off);
        const F32 sway=.006f*std::sin(.9f*T)+.03f*mGust.x;
        {
            Hold left(mPen);
            mPen.translate(0.f,40.f);mPen.rotate(sway);
            lay(Art::Pennant,4.f,-34.f,280.f,70.f,7.f);
            title(shortened(mName,18.f,165.f),74.f,-9.f,19.f,mix(cream,lit_,unit(mHover[Me].x)),LLFontGL::LEFT,180.f);
            mPen.text(mNews.balance,74.f,13.f,15.f,mix(lit_,LLColor4::white,unit(mHover[Wallet].x)),LLFontGL::LEFT,true,170.f);
        }
        {
            Hold right_(mPen);
            mPen.translate(right()-80.f,36.f);mPen.rotate(-sway);
            {Hold turned(mPen);mPen.scale(-1.f,1.f);lay(Art::Pennant,0.f,-30.f,212.f,58.f,7.f);}
            title(mNews.clock,-56.f,-8.f,17.f,cream,LLFontGL::RIGHT,130.f);
            mPen.text(mHover[Clock].x>.4f || (!mCovered && mPointX>right()-292.f && mPointX<right()-80.f && mPointY<66.f)?std::string("All tools"):llformat("%d fps",mFps),-56.f,12.f,13.f,lit_,LLFontGL::RIGHT);
        }
        {
            Hold plaque(mPen);
            mPen.translate(c,1.2f*std::sin(1.1f*T)-2.f);
            lay(Art::Plaque,-226.f,-5.f,452.f,128.f*(Art::Plaque.h*452.f/Art::Plaque.w)/146.f,9.f);
            for(S32 i=0;i<2;++i)mPen.shade(0.f,43.f,176.f,62.f,rgb(0x121e3e),.85f);
            const F32 o=unit(mHover[Place].x);
            title(shortened(mNews.place,22.f,284.f),0.f,33.f,23.f,mix(cream,lit_,o),LLFontGL::HCENTER,274.f);
            const S32 n=mNews.nearby;
            mPen.text(o>.4f?std::string("Your places"):n==0?std::string("Nobody near you"):n==1?std::string("1 person near you"):llformat("%d people near you",n),0.f,60.f,14.f,lit_,LLFontGL::HCENTER,true,200.f);
        }
        for(const S32 id:{S32(Find),S32(Gear)})
        {
            const F32 u=mHover[id].x,x=c+(id==Find?-172.f:172.f);
            Hold seal(mPen);
            mPen.translate(x,44.f+1.2f*std::sin(1.1f*T));mPen.scale(1.f+.14f*u);
            mPen.shade(0.f,3.f,29.f,29.f,dark,.6f);
            mPen.dot(0.f,0.f,20.f,rgb(0xefbc66));mPen.dot(0.f,0.f,17.8f,mix(teal,rust,unit(1.6f*u)));
            mPen.rotate(id==Gear?1.2f*u*std::fmod(T,5.236f):.3f*u*std::sin(6.f*T));
            mPen.icon(id==Find?Mark::Find:Mark::Gear,0.f,0.f,.95f,rgb(0xfff7e2),2.2f);
        }
    }
    for(S32 i=0;i<2;++i)
    {
        const auto& l=mLamp[i];
        const F32 u=l.up.x,x=i?right()-336.f:326.f,warm=i?(mNotices?.35f+.2f*std::sin(4.f*T):0.f):unit(mTalk.x);
        Hold hold(mPen);
        mPen.translate(x,off-6.f);mPen.rotate(-l.swing.x);
        mPen.line(0.f,0.f,0.f,30.f,1.8f,string_);
        mPen.translate(0.f,26.f);mPen.scale(1.f+.10f*u);
        lampAt(0.f,0.f,55.f,90.f,warm);
        mPen.icon(i?Mark::Bell:Mark::Mic,0.f,40.f,1.05f,rgb(0xfff7e2),2.3f);
        if(i && mNotices)badge(22.f,14.f,mNotices);
    }
    if(!overlayOpen())
    {
        for(S32 i=0;i<2;++i)if(mLamp[i].up.x>.05f){const Spot p=lamp(i);tip(i?"Notifications":"Hold to talk",p.x,p.y+70.f,mLamp[i].up.x);}
        tip("Search",c-172.f,88.f+off,mHover[Find].x);tip("Settings",c+172.f,88.f+off,mHover[Gear].x);
    }
    if(const F32 u=(mT-mPaidAt)/3.f;u>=0.f && u<1.f && !mMoney.empty() && !mNews.hidden)
    {
        Hold hold(mPen);
        mPen.fade(1.f-u*u);
        title(mMoney,231.f,93.f-(mMotion?20.f*u:0.f),21.f,dark%.8f,LLFontGL::HCENTER);
        title(mMoney,230.f,92.f-(mMotion?20.f*u:0.f),21.f,mMoney[0]=='+'?lit_:rgb(0xffb49c),LLFontGL::HCENTER);
    }
}

// ---------------------------------------------------------------- what flies by
void Hud::drawBirds()
{
    if(!mMotion)return;
    if(const F32 u=(mT-mCrane)/3.6f;u>=0.f && u<1.f)
    {
        // It brings money to your purse, and is gone again.
        const F32 a=u<.5f?2.f*u:1.f,e=ramp(0.f,1.f,a),out_=ramp(.5f,1.f,u);
        const F32 x=u<.5f?mixed(right()+100.f,210.f,e):mixed(210.f,-200.f,out_),y=u<.5f?mixed(330.f,170.f,e)-60.f*std::sin(F_PI*a):mixed(170.f,40.f,out_);
        craneAt(x,y,130.f,-.05f,true);
    }
    if(const F32 u=(mT-mPostAt)/1.95f;u>=0.f && u<1.f)
    {
        const F32 k=smooth(u),x1=stageX()-74.f,y1=low()-52.f;
        const auto way=[&](F32 e){return Spot{mixed(-40.f,x1,e),mixed(.38f*low(),y1,e)-140.f*std::sin(F_PI*e)};};
        for(S32 i=1;i<10;++i)
        {
            const Spot p=way(llmax(0.f,k-.022f*i));
            const F32 size=15.f-1.2f*i;
            mPen.mid(i%2?Art::Petal:Art::Blossom,p.x,p.y+8.f,size,size,9.f*k+i,1.f-.1f*i);
        }
        const Spot p=way(k);
        craneAt(p.x,p.y,mixed(108.f,66.f,k),.22f*std::cos(F_PI*k),true);
    }
}
void Hud::drawGliders()
{
    for(const auto& g:mGliders)
    {
        const F32 u=unit((mT-g.t)/g.lasts);
        const auto way=[&](F32 v){const F32 e=ramp(0.f,1.f,v);return Spot{mixed(g.x0,g.x1,e),mixed(g.y0,g.y1,e)-90.f*std::sin(F_PI*unit(v))};};
        const Spot p=way(u),q=way(u+.04f);
        const F32 a=std::atan2(q.y-p.y,q.x-p.x),s=mixed(1.f,.5f,ramp(0.f,1.f,u));
        Hold hold(mPen);
        mPen.translate(p.x,p.y);mPen.rotate(a);
        if(std::abs(a)>F_PI_BY_TWO)mPen.scale(1.f,-1.f);
        lay(Art::Plane,-46.f*s,-26.f*s,92.f*s,52.f*s,7.f);
    }
    for(const auto& b:mBits)
    {
        const F32 u=unit((mT-b.t)/b.lasts);
        const Sprite& p=b.petal?Art::Petal:Art::Blossom;
        Hold hold(mPen);
        mPen.fade(1.f-u*u);
        mPen.translate(b.x,b.y);mPen.rotate(b.r);mPen.scale(std::cos(1.3f*b.r),1.f);
        mPen.img(p,-.5f*b.s,-.5f*b.s,b.s,b.s*p.h/p.w);
    }
}
void Hud::drawStamp()
{
    const F32 u=mT-mStamped;
    if(u<0.f || u>=4.f || book())return;
    const F32 a=mMotion?ramp(0.f,.18f,u):1.f,z=mixed(3.2f,1.f,a*a)+(u>.18f && mMotion?.12f*std::exp(-14.f*(u-.18f)):0.f),x=cx()+252.f;
    {
        Hold hold(mPen);
        mPen.fade(llmin(unit(8.f*u),1.f-ramp(3.2f,4.f,u)));
        mPen.translate(x,84.f);mPen.rotate(-.22f);mPen.scale(z);
        lay(Art::Seal,-38.f,-39.f,76.f,78.f,6.f);
    }
    if(u>.4f)tip(llformat("Passport: %d of %d",mDone,stops),x,146.f,ramp(.4f,.8f,u)*(1.f-ramp(3.2f,4.f,u)));
}
// A scroll opens from its middle and says where you are.
void Hud::drawArrival()
{
    if(!mArrival.standing() || overlayOpen() || mTrip.on || mQuiet)return;
    const F32 open_=mMotion?mArrival.in(0.f,.55f):1.f,fade=mArrival.fade(),c=cx(),y=178.f;
    const F32 room=llmin(right()-560.f,560.f),px=mArrival.name.size()>26?24.f:30.f;
    const F32 wide=llclamp(SignaturePiece::measure(mArrival.name,px,SignaturePiece::Face::Serif)+130.f,320.f,llmax(320.f,room)),w=wide*(.10f+.90f*open_);
    Hold hold(mPen);
    mPen.fade(fade*unit(3.f*open_));
    if(mMotion)for(S32 i=0;i<9;++i)
    {
        const F32 u=fraction(mArrival.age*(.22f+.10f*SignatureRest::chance(i))+SignatureRest::chance(i,1)),size=12.f+9.f*SignatureRest::chance(i,3);
        mPen.mid(i%3?Art::Petal:Art::Blossom,c+(SignatureRest::chance(i,2)-.5f)*wide*1.25f+22.f*std::sin(F_TWO_PI*u+i),y-70.f+150.f*u,size,size,5.f*u+i,std::sin(F_PI*u)*open_);
    }
    strip(c-.5f*w,y-38.f,w,76.f,Cream,12.f);
    // The two rods it is rolled on.
    for(const F32 s:{-1.f,1.f})
    {
        const F32 x=c+s*.5f*w;
        cast(x-6.f,y-43.f,12.f,90.f,6.f,.4f);
        mPen.wash(x-6.f,y-45.f,6.f,90.f,rgb(0x8f2a19),rust,true);mPen.wash(x,y-45.f,6.f,90.f,rust,rgb(0x74200f),true);
        mPen.dot(x,y-46.f,6.5f,gold);mPen.dot(x,y+46.f,6.5f,gold);
    }
    const F32 words=mMotion?mArrival.in(.30f,.45f):1.f;
    mPen.fade(words);
    title(mArrival.name,c,y-11.f,px,ink,LLFontGL::HCENTER,wide-80.f);
    mPen.text(shortened(mArrival.detail,14.5f,wide-90.f),c,y+19.f,14.5f,rust,LLFontGL::HCENTER);
}
void Hud::drawNote()
{
    if(mUntil<=mNow || mNote.empty())return;
    const F32 a=mMotion?ramp(0.f,.2f,F32(mNow-mNoteAt))*ramp(0.f,.35f,F32(mUntil-mNow)):1.f;
    const F32 w=SignaturePiece::measure(mNote,17.f,SignaturePiece::Face::Serif)+64.f,x=book()?cx():mPeel?.32f*right():cx();
    const F32 y=(book()?llmin(low()-24.f,(mBookY+404.f*mBookK)/mK+34.f):mPeel?.5f*low():mArrival.standing()?262.f:160.f)-8.f*(1.f-a);
    Hold hold(mPen);
    mPen.fade(a);
    strip(x-.5f*w,y-19.f,w,38.f,Cream);
    title(mNote,x,y+.5f,17.f,ink,LLFontGL::HCENTER,llmin(w-30.f,right()-60.f));
}

// ---------------------------------------------------------------- the journal
void Hud::button(S32 id,const std::string& words,bool main)
{
    if(mBox[id].isEmpty())return;
    const auto& b=mBox[id];
    const F32 k=1.f/mBookK,x=(b.mLeft-mBookX)*k,y=(mH-b.mTop-mBookY)*k,w=b.getWidth()*k,h=b.getHeight()*k,o=unit(mHover[id].x);
    if(id==Close)
    {
        Hold hold(mPen);
        mPen.translate(x+.5f*w,y+.5f*h);
        mPen.dot(0.f,0.f,13.f+2.f*o,mix(ink,rust,o));mPen.ring(0.f,0.f,13.f+2.f*o,1.2f,pale);
        mPen.rotate(1.57f*o);mPen.icon(Mark::X,0.f,0.f,.78f,rgb(0xfff7e2),2.2f);
        return;
    }
    note(x,y-1.5f*o,w,h,main?Rust:Navy,o);
    mPen.text(words,x+.5f*w,y+.5f*h-1.5f*o,main?15.f:14.f,rgb(0xfff7e2),LLFontGL::HCENTER,true,w-14.f);
}
// A painted map with your trail on it.
void Hud::map(const std::vector<Stop>& trip)
{
    constexpr F32 X=26.f,Y=58.f,W=296.f,H=250.f;
    static constexpr Spot at[]={{52.f,282.f},{92.f,232.f},{192.f,132.f},{262.f,226.f}};
    mPen.part(Art::Land,330.f/1598.f,190.f/838.f,760.f/1598.f,642.f/838.f,X,Y,W,H);
    mPen.box(X,Y,W,H,rgb(0xfff0ce)%.20f);
    const auto way=[&](F32 k)
    {
        const S32 i=llclamp(S32(k*3.f),0,2);
        const F32 f=3.f*k-i;
        const Spot a=at[i],b=at[i+1],h{.5f*(a.x+b.x)+(i%2?30.f:-26.f),.5f*(a.y+b.y)-30.f};
        return Spot{(1.f-f)*(1.f-f)*a.x+2.f*f*(1.f-f)*h.x+f*f*b.x,(1.f-f)*(1.f-f)*a.y+2.f*f*(1.f-f)*h.y+f*f*b.y};
    };
    const S32 n=llmin(stops,S32(trip.size()));
    const F32 seen=(mMotion?unit((mT-mPageAt-.35f)/1.4f):1.f)*n/3.f;
    for(S32 i=1;i<=54;++i)
    {
        if(i/54.f>seen)break;
        const Spot p=way(i/54.f);
        mPen.shade(p.x,p.y+1.f,4.f,4.f,dark,.6f);mPen.dot(p.x,p.y,1.8f,rgb(0xffe2a6));
    }
    for(S32 i=0;i<n;++i)
    {
        const F32 z=unit((seen-(i+1)/3.f+.12f)*6.f+(mMotion?0.f:1.f));
        if(z<=0.f)continue;
        const Sprite& p=*Art::CARDS[i];
        Hold hold(mPen);
        mPen.translate(at[i+1].x,at[i+1].y);mPen.scale(z);
        lay(p,-31.f,-54.f,62.f,62.f*p.h/p.w,5.f,i<mDone?.75f:1.f);
        if(i<mDone)mPen.mid(Art::Seal,0.f,-26.f,44.f,45.f,-.2f);
        mPen.dot(26.f,4.f,11.4f,pale);mPen.dot(26.f,4.f,10.f,rust);
        mPen.text(std::to_string(i+1),26.f,4.5f,12.5f,LLColor4::white,LLFontGL::HCENTER);
    }
    if(mMotion && n>0)
    {
        const F32 u=fraction(.09f*mT)*n/3.f;
        const Spot p=way(u),q=way(llmin(1.f,u+.01f));
        Hold hold(mPen);
        mPen.translate(p.x,p.y-16.f);mPen.rotate(std::atan2(q.y-p.y,q.x-p.x));
        if(q.x<p.x)mPen.scale(1.f,-1.f);
        lay(Art::Plane,-19.f,-11.f,38.f,21.5f,4.f);
    }
    const Spot edge[]={{X,Y},{X+W,Y},{X+W,Y+H},{X,Y+H}};
    mPen.stroke(4,[&](S32 i){return edge[i];},1.6f,gold,true);
}
void Hud::bookLeft()
{
    const bool trail=mPage==Page::Trail,passport=mPage==Page::Stamps,draft=mPage==Page::Draft;
    title(trail?"Paper Trails":draft?"Surprise trip":mPage==Page::Choose?"Pick a landmark":passport?"Passport":mPage==Page::Letter?"Write a letter":"Airmail",174.f,38.f,22.f,ink,LLFontGL::HCENTER);
    if(passport)
    {
        // A stamp for each stop.
        static constexpr Spot at[]={{100.f,124.f},{248.f,124.f},{174.f,232.f}};
        for(S32 i=0;i<stops;++i)
        {
            const bool have=i<mDone;
            const Spot p=at[i];
            if(!have)mPen.dot(p.x,p.y,38.f,rgb(0x785428),.10f);
            for(S32 j=0;j<18;++j)mPen.arc(p.x,p.y,38.f,38.f,F_TWO_PI*j/18.f,F_TWO_PI*(j+.55f)/18.f,1.8f,rgb(0x8a6a3a)%(have?.9f:.6f));
            if(have)lay(Art::Seal,p.x-39.f,p.y-40.f,78.f,80.f,5.f);
            const auto* item=i<S32(mRoute.size())?landmark(mRoute[i]):nullptr;
            title(shortened(item?item->getName():i<S32(mRoute.size())?"Unavailable":"Open stop",13.5f,136.f),p.x,p.y+52.f,14.f,have?ink:soft,LLFontGL::HCENTER);
        }
    }
    else map(draft?mDraft:mRoute);
    if(trail && mDone<stops)
    {
        button(Shuffle,"Surprise me");
        if(!mBox[Guide].isEmpty())button(Guide,mGuiding==mRoute[mDone].id && mShortcut.id.isNull()?"Stop guide":"Guide me");
    }
    else if(picker() && S32(mMatches.size())>lines)
    {
        button(Prev,"‹");button(Next,"›");
        mPen.text(std::to_string(1+mFirst/lines)+" / "+std::to_string((S32(mMatches.size())+lines-1)/lines),175.f,338.f,14.f,ink,LLFontGL::HCENTER);
    }
    else mPen.text(draft?"From your saved landmarks":passport?"One stamp for every stop":mPage==Page::Letter || mPage==Page::Inbox?"Letters go out only when you press Send":trail?"Trail complete":"Favorites first, then your landmarks",
        174.f,338.f,13.5f,soft,LLFontGL::HCENTER,true,280.f);
}
void Hud::bookRight()
{
    constexpr F32 X=384.f,W=282.f;
    const bool trail=mPage==Page::Trail,passport=mPage==Page::Stamps,draft=mPage==Page::Draft;
    const auto place=[&](S32 id){const auto& b=mBox[id];const F32 k=1.f/mBookK;return std::array<F32,4>{(b.mLeft-mBookX)*k,(mH-b.mTop-mBookY)*k,b.getWidth()*k,b.getHeight()*k};};
    const auto head=[&](const std::string& words){title(words,X,38.f,20.f,rust,LLFontGL::LEFT,240.f);};
    if(trail || passport || draft)
    {
        const auto& trip=draft?mDraft:mRoute;
        const S32 n=S32(trip.size());
        const bool sure=mConfirm>mNow;
        head(draft?"Trip preview":passport?"My travel stamps":sure?"Confirm teleport?":"My stops");
        for(S32 i=0;i<stops;++i)
        {
            const auto* item=i<n?landmark(trip[i]):nullptr;
            const F32 y=72.f+56.f*i,mid=y+24.f;
            const std::string name=item?item->getName():i<n?"Unavailable":"Open stop";
            if(passport || i<mDone)
            {
                note(X,y,W,48.f,White,0.f,i<mDone?1.f:.55f);
                mPen.mid(Art::Seal,X+28.f,mid,40.f,41.f,.1f*(i-1),i<mDone?1.f:.25f);
                title(shortened(name,15.5f,200.f),X+58.f,mid,15.5f,i<mDone?ink:soft,LLFontGL::LEFT,W-74.f);
            }
            else if(draft && i<n)
            {
                // Each one tumbles from the spine and settles in its turn.
                const F32 t=mMotion?land((mT-mPageAt-.09f*(i-mDone))*2.6f):1.f;
                Hold hold(mPen);
                mPen.fade(t);mPen.translate(X+.5f*W-30.f*(1.f-t),mid);mPen.rotate(.12f*(1.f-t));
                note(-.5f*W,-24.f,W,48.f,White,0.f);
                mPen.dot(-.5f*W+25.f,0.f,13.f,teal);mPen.text(std::to_string(i+1),-.5f*W+25.f,.5f,14.f,cream,LLFontGL::HCENTER);
                title(shortened(name,15.5f,210.f),-.5f*W+48.f,0.f,15.5f,ink,LLFontGL::LEFT,W-64.f);
            }
            else if(trail && i<=n && !mBox[Row+i].isEmpty())
            {
                const auto b=place(Row+i);
                const F32 o=unit(mHover[Row+i].x);
                const bool next=i==mDone && i<n;
                note(b[0],b[1]-2.f*o,b[2],b[3],next?Navy:White,o);
                if(i==n){title("+ Add a stop",b[0]+.5f*b[2],mid-2.f*o,16.f,mix(soft,rust,o),LLFontGL::HCENTER);continue;}
                title(shortened(std::to_string(i+1)+".  "+name,15.5f,200.f),b[0]+14.f,mid-9.f-2.f*o,15.5f,next?cream:ink,LLFontGL::LEFT,b[2]-26.f);
                mPen.text(next?(o>.4f?"Guide me there":"Next stop"):o>.4f?"Make it the next stop":"Later",b[0]+14.f,mid+11.f-2.f*o,12.5f,next?lit_:soft);
                const auto r=place(Unpin+i);
                const F32 q=unit(mHover[Unpin+i].x);
                mPen.dot(r[0]+.5f*r[2],r[1]+.5f*r[3],11.f+2.f*q,mix(gold,rust,q));
                mPen.icon(Mark::X,r[0]+.5f*r[2],r[1]+.5f*r[3],.6f,rgb(0xfff7e2),2.2f);
            }
        }
        const std::string help=draft?(mDone<S32(mRoute.size())?"Replaces unvisited stops only":"Keep to save. Fly when ready."):
            passport?std::to_string(mDone)+" of 3 stamps":mDone+1<n?"Press a later stop to visit it next":mDone<n?"Walk within 12 m, or fly there":n?"":"Choose up to three landmarks";
        mPen.text(help,X+.5f*W,256.f,13.f,soft,LLFontGL::HCENTER,true,W);
        if(draft){button(Primary,"Keep trip",true);button(Secondary,"Cancel");button(Tertiary,"Shuffle again");return;}
        button(Primary,passport?"Paper Trails":sure?"Confirm teleport":mDone<n?"Fly to stop "+std::to_string(mDone+1):n==stops?"View stamps":"Choose landmark",true);
        button(Secondary,passport?(sure?"Clear it all":"Reset trail"):"Passport");
        button(Tertiary,"Mail trail");
        return;
    }
    if(mPage==Page::Letter)
    {
        std::string to;
        for(const auto& item:mItems)if(item.id==mSession)to=item.name;
        head(shortened("To "+to,20.f,220.f));
        mPen.text(mLinks?"Sharing these landmarks:":"No locations attached",X,146.f,13.5f,soft);
        if(mLinks)for(S32 i=0;i<S32(mRoute.size());++i)
        {
            const auto* obj=landmark(mRoute[i]);
            title(shortened(obj?obj->getName()+(mLinks->urls[i].empty()?" · locating":""):"Unavailable",14.5f,250.f),X+8.f,172.f+24.f*i,14.5f,teal,LLFontGL::LEFT,W-10.f);
        }
        button(Primary,"Send note",true);button(Secondary,"Back to mail");button(Tertiary,mLinks?"Detach trail":"Attach trail");
        return;
    }
    const bool choosing=mPage==Page::Choose;
    head(choosing?"Favorites & landmarks":mAttach?"Choose a recipient":"Conversations");
    if(mMatches.empty())mPen.text(!mItems.empty()?"No matches":choosing?"No more landmarks found":"Start a chat in People",X+.5f*W,180.f,15.f,soft,LLFontGL::HCENTER,true,W);
    for(S32 i=0;i<lines && i+mFirst<S32(mMatches.size());++i)
    {
        if(mBox[Row+i].isEmpty())continue;
        const auto b=place(Row+i);
        const F32 o=unit(mHover[Row+i].x);
        note(b[0],b[1],b[2],b[3],o>.4f?Rust:White,o);
        title(shortened(mItems[mMatches[i+mFirst]].name,14.5f,240.f),b[0]+14.f+3.f*o,b[1]+.5f*b[3],14.5f,o>.4f?cream:ink,LLFontGL::LEFT,b[2]-30.f);
    }
    button(Primary,choosing?"Back to trail":"All chats",true);button(Secondary,choosing?"Places":"People");button(Tertiary,"Refresh");
}
void Hud::drawBook()
{
    const F32 a=unit(mBook.x);
    if(a<.01f || !book())return;
    mPen.start(mK,F32(mH));
    mPen.box(0.f,0.f,right(),low(),rgb(0x101430)%(.42f*a));
    mPen.start(mBookK,F32(mH),mBookX,mBookY);
    constexpr F32 W=700.f,H=404.f,M=.5f*W;
    // It comes out of the theatre, and its cover opens to the left.
    const F32 f=ramp(0.f,.45f,a),r=ramp(.38f,1.f,a),turned=std::cos(F_PI*r);
    Hold hold(mPen);
    if(a<1.f)
    {
        const F32 z=mixed(.2f,1.f,f),sx=(stageX()*mK-mBookX)/mBookK,sy=(ribbonY()*mK-mBookY)/mBookK;
        mPen.translate(mixed(sx,mixed(.25f*W,M,r),f),mixed(sy,.5f*H,f)-60.f*std::sin(F_PI*f));
        mPen.rotate(-.5f*(1.f-f));mPen.scale(z);mPen.translate(-M,-.5f*H);
    }
    const auto half=[&](F32 x,bool left)
    {
        cast(x-(left?7.f:0.f),2.f,M+7.f,H+10.f,22.f,.55f);
        mPen.round(x-(left?8.f:0.f),-8.f,M+8.f,H+16.f,8.f,gold);
        mPen.round(x-(left?6.5f:0.f),-6.5f,M+6.5f,H+13.f,7.f,rgb(0x1b2a4c),rgb(0x121c38));
        for(S32 i=3;i>0;--i)mPen.box(left?x-1.4f*i:x,F32(i),M+1.4f*i,H-2.f*i,i%2?rgb(0xe2d0a4):rgb(0xf3e6c6));
        mPen.part(Art::Page,left?.015f:.5f,.01f,.485f,.98f,x,0.f,M,H);
        // Darker into the spine, a little at the rim.
        const LLColor4 c=rgb(0x6e481e);
        if(left){mPen.wash(x,0.f,35.f,H,c%.10f,c%0.f,true);mPen.wash(x+.76f*M,0.f,.24f*M,H,c%0.f,c%.40f,true);}
        else{mPen.wash(x,0.f,.24f*M,H,c%.40f,c%0.f,true);mPen.wash(x+M-35.f,0.f,35.f,H,c%0.f,c%.10f,true);}
        const F32 l=left?x+12.f:x+14.f,w=M-26.f;
        const Spot edge[]={{l,12.f},{l+w,12.f},{l+w,H-12.f},{l,H-12.f}};
        mPen.stroke(4,[&](S32 i){return edge[i];},1.2f,rgb(0xc6923c)%.8f,true);
        mPen.img(Art::Blossom,left?11.f:W-37.f,left?11.f:H-37.f,26.f,25.f);
    };
    half(M,false);
    const F32 words=ramp(.72f,1.f,a);
    {
        Hold cover(mPen);
        mPen.translate(M,0.f);mPen.scale(llmax(.004f,std::abs(turned)),1.f);mPen.lean((1.f-std::abs(turned))*(turned>0.f?-.10f:.10f));mPen.translate(-M,0.f);
        if(turned>0.f)
        {
            cast(M,0.f,M+4.f,H+8.f,14.f,.5f);
            sheet(Navy,1,[&](S32 i){return std::array<F32,3>{i?H+4.f:-4.f,0.f,0.f};},M,0.f,M+4.f,H+4.f,1.7f);
            const Spot edge[]={{M+12.f,8.f},{W-8.f,8.f},{W-8.f,H-8.f},{M+12.f,H-8.f}};
            mPen.stroke(4,[&](S32 i){return edge[i];},2.f,gold,true);
            mPen.img(Art::Moon,1.5f*M-62.f,.5f*H-92.f,124.f,124.f*Art::Moon.h/Art::Moon.w);
            title("Paper Trails",1.5f*M,H-86.f,25.f,cream,LLFontGL::HCENTER);
        }
        else
        {
            half(0.f,true);
            Hold text(mPen);
            mPen.fade(words);
            bookLeft();
        }
    }
    if(r>.9f)for(S32 i=0;i<17;++i)mPen.line(M,16.f+22.f*i,M,28.f+22.f*i,1.6f,rust);
    mPen.fade(words);
    // A leaf turns whenever another page is opened.
    if(const F32 t=mMotion?(mT-mPageAt)/.42f:1.f;t>0.f && t<1.f && a>.95f)
    {
        const F32 c=std::cos(F_PI*ramp(0.f,1.f,t));
        bookRight();
        button(Close,"");
        Hold leaf(mPen);
        mPen.translate(M,0.f);mPen.scale(c>0.f?llmax(.004f,c):llmin(-.004f,c),1.f);mPen.lean((1.f-std::abs(c))*-.08f);
        mPen.part(Art::Page,.5f,.01f,.485f,.98f,0.f,0.f,M,H);
        mPen.wash(0.f,0.f,M,H,rgb(0x6e481e)%.40f,rgb(0x6e481e)%(.12f*(1.f-std::abs(c))),true);
        return;
    }
    bookRight();
    button(Close,"");
    if(mWrite && mBook.x>.96f)
    {
        // The slip you write on. The viewer's own field lies on top of it.
        const auto& b=mEditor->getRect();
        const F32 k=1.f/mBookK;
        note((b.mLeft-mBookX)*k-4.f,(mH-b.mTop-mBookY)*k-3.f,b.getWidth()*k+8.f,b.getHeight()*k+6.f,White,0.f);
    }
}

// ---------------------------------------------------------------- its own settings
void Hud::drawSettings()
{
    const F32 open_=unit(mMouth.x);
    if(open_<.02f)return;
    mPen.start(mUnit,F32(mH),mPanelX,mPanelY);
    Hold hold(mPen);
    mPen.fade(ramp(.05f,.6f,open_));
    if(mMotion)
    {
        // It unfolds from the seal above it.
        mPen.translate(.5f*mPanelW,-20.f);mPen.rotate(.10f*(1.f-mMouth.x));mPen.scale(1.f,.2f+.8f*mMouth.x);mPen.translate(-.5f*mPanelW,20.f);
    }
    sheetOf(0.f,0.f,mPanelW,mPanelH,"Papercraft",2);
    {
        const F32 o=unit(mHover[Close].x);
        Hold turned(mPen);
        mPen.translate(mPanelW-29.f,27.f);
        mPen.dot(0.f,0.f,12.5f+1.5f*o,mix(ink,rust,o));mPen.ring(0.f,0.f,12.5f+1.5f*o,1.3f,pale);
        mPen.rotate(1.57f*o);mPen.icon(Mark::X,0.f,0.f,.78f,rgb(0xfff7e2),2.2f);
    }
    constexpr F32 each=31.f;
    const F32 right_=mPanelW-28.f;
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const F32 y=122.f+each*i,mid=y+.5f*each-1.f,o=unit(mHover[id].x);
        note(14.f,y,mPanelW-28.f,each-4.f,White,.7f*o,.55f+.45f*o);
        mPen.text(rows[i],27.f+3.f*o,mid,14.f,ink,LLFontGL::LEFT,true,id==Size?96.f:id==Air?210.f:236.f);
        if(id>=Motion && id<=Petals)
        {
            // A strip of paper that folds over: rust when it is on.
            const F32 on=unit(mSwitch[i]),x0=right_-46.f,x=mixed(x0+9.f,right_-9.f,on);
            mPen.round(x0,mid-7.f,46.f,14.f,7.f,mix(rgb(0xcdbb94),rust,on));
            mPen.glow(x,mid,17.f,rgb(0xffd682),.7f*on);
            mPen.shade(x,mid+2.f,14.f,14.f,dark,.5f);
            mPen.mid(on>.5f?Art::Blossom:Art::Petal,x,mid,24.f,24.f,mMotion?2.f*on:0.f);
            continue;
        }
        if(id==Size)
        {
            const F32 x0=(mSize.from-mPanelX)/mUnit,x1=(mSize.to-mPanelX)/mUnit,x=(mSize.handle()-mPanelX)/mUnit;
            const auto wave=[&](F32 q){return mid+3.f+2.4f*std::sin(.13f*q-(mMotion?2.2f*mT:0.f));};
            mPen.stroke(31,[&](S32 j){const F32 q=mixed(x0,x1,j/30.f);return Spot{q,wave(q)};},4.5f,teal%.28f);
            mPen.stroke(31,[&](S32 j){const F32 q=mixed(x0,x,j/30.f);return Spot{q,wave(q)};},4.5f,teal);
            // A paper boat on the water: the fan's own little door does for one.
            const F32 s=26.f+4.f*o;
            Hold boat(mPen);
            mPen.translate(x,wave(x)+3.f);mPen.rotate(mMotion?.16f*std::cos(.13f*x-2.2f*mT):0.f);
            lay(Art::ToyDoor,-.5f*s,-.92f*s,s,s*Art::ToyDoor.h/Art::ToyDoor.w,3.f);
        }
        if(id==Size){mPen.text(mSize.words(),right_,mid,13.5f,rust,LLFontGL::RIGHT);continue;}
        const S32 air_=gSavedSettings.getS32("AeloPapercraftAir");
        const std::string value=id==Air?std::string(air_<1?"Never":air_==1?"At times":"Always"):id==Quiet?std::string("Fold it all away"):std::string("Open");
        mPen.text(value,right_,mid,13.5f,mix(soft,rust,o),LLFontGL::RIGHT,true,130.f);
    }
}

// ---------------------------------------------------------------- the list of every tool
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    if(!usable())return LLRect();
    // Between the plaque and the edge below, clear of the fan and the theatre when there is room.
    const S32 high=mH-ll_round(96.f*mK)-78,low_=24,from=leftOf(mW,mH),to=theatreLeft(mW,mH);
    const S32 left=to-from>=span?from+(to-from-span)/2:(mW-span)/2;
    if(left<12 || high-tall<low_)return LLRect();
    const S32 top=low_+tall+(high-low_-tall)*6/10;
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& words)
{
    mPen.start(1.f,F32(mH));
    const F32 y=mH-box.mTop-74.f;
    sheetOf(box.mLeft-14.f,y,box.getWidth()+28.f,mH-box.mBottom+14.f-y,words,1);
    mPen.finish();
}

// ---------------------------------------------------------------- tools somebody added
// Paper lanterns on strings of their own, among the flags either side of the plaque.
void Hud::toolSeats(S32 count,std::vector<LLRect>& out) const
{
    if(overlayOpen() || mSettings || !usable() || mTop.x<.6f || mTrip.on)return;
    const F32 k=llmax(.8f,mK)/mK,step=36.f*k,from=212.f+18.f*k,room=cx()-392.f-18.f*k;
    const S32 each=llmax(0,S32((room-from)/step)+1);
    const auto put=[&](F32 x,F32 y){out.push_back(centered(ll_round(x*mK),mH-ll_round(y*mK),ll_round(31.f*mK*k),ll_round(48.f*mK*k)));};
    for(S32 i=0;i<count;++i)
    {
        const S32 at=i/2;
        if(at<each){const F32 off=from+step*at;put(cx()+(i%2?off:-off),at%2?122.f:98.f);continue;}
        // No room left beside it: a row under the plaque.
        const S32 j=i-2*each;
        const F32 x=((j%2)?-1.f:1.f)*((j+1)/2)*step;
        if(std::abs(x)>.5f*right()-300.f)break;
        put(cx()+x,176.f);
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph mark,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    // It comes down on its string, swings itself out and takes light.
    const F32 come_=mMotion?arrived(face,.5f):1.f,heat=face.target?1.f:AeloTrioKit::unit(face.heat),seen=face.held?.28f:face.open && !face.target?.55f:1.f;
    const F32 lean_=(mMotion && !face.carried?.05f*std::sin(2.2f*mT+1.7f*face.rank):0.f)+(mMotion?.55f*swing(face,3.f,1.7f):0.f)+(face.rank%2?.08f:-.08f)*heat;
    const F32 w=F32(seat.getWidth()),h=F32(seat.getHeight()),top=mH-F32(seat.mTop),rope=face.carried?6.f:top;
    mPen.start(1.f,F32(mH));
    {
        Hold hold(mPen);
        mPen.fade(seen);
        mPen.translate(.5f*(seat.mLeft+seat.mRight),top-rope-(1.f-come_)*(h+24.f)-2.f*heat);mPen.rotate(-lean_*(face.carried?1.f:.55f));
        mPen.line(0.f,0.f,0.f,rope+3.f,1.5f,string_);
        mPen.translate(0.f,rope);mPen.scale(1.f+.08f*heat-(face.down?.06f:0.f));
        const F32 ring=mMotion?ringing(face,1.1f):0.f;
        mPen.glow(0.f,.46f*h,1.05f*h,rgb(0xffaa5a),.22f+.5f*heat+.5f*ring);
        lay(Art::Lantern,-.5f*w,0.f,w,h,.08f*h);
        if(face.open)mPen.icon(Mark::Plus,0.f,.47f*h,.034f*h,rgb(0xfff7e2),1.9f);
        else glyph(mark,0.f,.47f*h,.42f*h,rgb(0xfff7e2));
    }
    // Blossom shaken loose by the swing.
    if(mMotion && arriving(face) && face.age<1.6f)for(S32 i=0;i<4;++i)
    {
        const F32 t=face.age-.12f*i;
        if(t>0.f)mPen.mid(Art::Petal,.5f*(seat.mLeft+seat.mRight)+(i-1.5f)*11.f+9.f*std::sin(3.1f*t+i),top+h+34.f*t+12.f*t*t,10.f,12.f,2.4f*t+i,.9f*AeloTrioKit::unit(1.5f-t));
    }
    mPen.finish();
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mWho!=gAgentID)return;
    mPen.start(mK,F32(mH));
    if(!mPen.ready()){mPen.finish();return;}
    drawPetals();
    if(mTrip.on)drawFlight();
    drawBehind();
    drawVoice();
    if(!mTrip.on && !mArriving)
    {
        drawGuide();
        if(!(mFoxy.home.x>.5f || (mFoxy.home.to>.5f && std::abs(mFoxy.x-stageX())<10.f)) && !mPeel && !mQuiet)drawFox();
        drawFan();
        drawTheatre();
        drawQuick();
        drawTop();
        drawBirds();
    }
    if(mBox[Ear].notEmpty() && !overlayOpen())tip("Pull: look behind",right()-14.f,107.f,mHover[Ear].x,LLFontGL::RIGHT);
    if(mQuiet && !mTrip.on)
    {
        // One small crane keeps watch at the top.
        const F32 o=unit(mHover[Wake].x);
        mPen.fade(.55f+.45f*o);
        craneAt(cx(),22.f+4.f*o,46.f+10.f*o,0.f,o>.3f);
        if(o>.05f)tip("Bring everything back",cx(),62.f,o);
        mPen.start(mK,F32(mH));
    }
    drawArrival();
    drawStamp();
    if(book())
    {
        drawBook();
        if(mEditor->getVisible()){mPen.finish();LLPanel::draw();}
        mPen.start(mK,F32(mH));
    }
    drawNote();
    drawGliders();
    if(mFlash>0.f)mPen.box(0.f,0.f,right(),low(),rgb(0xfffaeb)%(.8f*mFlash));
    if(mFade>0.f)mPen.box(0.f,0.f,right(),low(),rgb(0xf4ead6)%smooth(mFade));
    drawSettings();
    mPen.finish();
}
