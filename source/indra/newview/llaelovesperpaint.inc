// SPDX-License-Identifier: LGPL-2.1-only
// Something that lies or hangs here: its shade, the piece, more light when wanted.
void Hud::relic(const Cut& c,const Pose& p,F32 heat,F32 alpha,F32 drop)
{
    const F32 v=.84f+.16f*unit(heat);
    if(drop>0.f)shadow(mArt,c,p,.74f*alpha,drop);
    put(mArt,c,p,LLColor4(v,v,v,alpha));
    lift(mArt,c,p,LLColor4(.86f,1.f,.97f,.17f*heat*alpha));
}
// A pale flame on its wick. lean blows it to one side.
void Hud::flame(F32 x,F32 y,F32 wide,F32 strength,F32 lean,S32 seed)
{
    if(strength<.02f)return;
    const F32 t=mMotion?mTime:0.f,n=drift(7.1f*t,F32(seed)),m=drift(10.7f*t,F32(seed)+2.f),big=unit(strength);
    SignatureRest::glow(x,y+1.4f*wide,4.4f*wide*big*(1.f+.07f*m),4.8f*wide*big*(1.f+.07f*m),ember%((.20f+.04f*n)*big));
    const Pose p{x,y,wide*(1.f+.05f*m)*mixed(.6f,1.f,big),.05f*m,1.f,strength*(1.f+.08f*n)};
    const auto bend=[&](F32,F32 v,F32& a,F32&){a+=wide*v*v*(.26f*drift(5.6f*t+1.7f*v,F32(seed)+5.f)+1.3f*lean);};
    warp(mArt,Art::flame,p,1,6,LLColor4(1.f,1.f,1.f,big),bend);
    Bright on;
    warp(mArt,Art::flame,p,1,6,LLColor4(1.f,.9f,.72f,.35f*big),bend);
}
// Mourning ribbon with room for a word. x and y are its middle.
void Hud::band(F32 x,F32 y,F32 wide,F32 tall,F32 heat,F32 alpha,F32 turn)
{
    const F32 top=y+.5f*tall,v=.86f+.14f*heat;
    SignaturePiece::slipShade(mArt,Art::ribbon,x+.02f*tall,top-.09f*tall,wide,tall,turn,LLColor4(0.f,0.f,0.f,.78f*alpha));
    slip(mArt,Art::ribbon,86,x,top,wide,tall,turn,1.f,LLColor4(v,v,v,alpha));
    if(heat>.01f){Bright on;slip(mArt,Art::ribbon,86,x,top,wide,tall,turn,1.f,cold%(.16f*heat*alpha));}
}
// A small ring with a mark in it: an arrow, or a cross to close.
void Hud::pointer(F32 x,F32 y,F32 size,const char* mark,F32 heat,F32 alpha)
{
    const F32 wide=size*(1.f+.08f*heat);
    SignatureRest::glow(x,y,.9f*wide,.9f*wide,garnet%(.55f*heat*alpha));
    relic(Art::plate,{x,y,wide},heat,alpha,.08f*size);
    // Arrows and the cross sit a little above the middle of their line.
    write(mark,x,y+.05f*size,wide,.86f*size,mix(ivory,pearl,heat)%alpha,Face::Serif);
}
// An empty silver ring. What is chosen or on has wax in it.
void Hud::socket(F32 x,F32 y,F32 size,F32 filled,F32 heat,F32 alpha)
{
    relic(Art::plate,{x,y,size*(1.f+.06f*heat)},heat,alpha,.07f*size);
    if(filled>.01f)
    {
        const F32 in=unit(filled),big=.80f*size*(1.f+1.1f*(1.f-in));
        SignatureRest::glow(x,y,.9f*size,.9f*size,garnet%(.42f*in*alpha));
        put(mArt,Art::seal,{x,y,big,.35f*(1.f-in)},LLColor4(1.f,1.f,1.f,unit(2.f*in)*alpha));
    }
}
// The frame of every window here: black cloth in silver, a moth in each corner.
void Hud::shrine(F32 l,F32 t,F32 r,F32 b,F32 u,F32 on)
{
    const F32 k=.42f*u,e=Art::panel.pad*k;
    const auto around=[&](F32 dy,const LLColor4& tint)
    {
        SignaturePiece::paint(mArt,Art::panel.sx,Art::panel.sy,Art::panel.sw,Art::panel.sh,1,1,tint,
            [&](F32 p,F32 q){return LLVector2(mixed(l-e,r+e,p),mixed(b-e,t+e,q)+dy);});
    };
    around(-7.f*u,LLColor4(0.f,0.f,0.f,.88f*on));
    {
        Bright glowing;
        around(0.f,cold%(.10f*on));
    }
    SignaturePiece::frame<6,6>(mArt,Art::panel,l,t,r,b,{0,118,285,348,515,633},{0,118,165,226,273,391},k,LLColor4(1.f,1.f,1.f,on));
}

// Hush draws the curtains. The dark comes in from the edges and one beam of
// moonlight stays. Without Hush nothing here touches the world.
void Hud::night(F32 shade)
{
    if(shade<.004f)return;
    const F32 w=F32(mW),h=F32(mH),t=mMotion?mTime:0.f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    constexpr S32 cols=14,rows=9;
    const auto dark=[&](S32 i,S32 j)
    {
        const F32 x=2.f*i/cols-1.f,y=2.f*j/rows-1.f,edge=unit(.56f*(x*x*x*x+y*y*y*y)+.34f*(x*x+y*y));
        gGL.color4fv((ink%(shade*(.34f+.44f*edge))).mV);gGL.vertex2f(w*i/cols,h*j/rows);
    };
    gGL.begin(LLRender::TRIANGLES);
    for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i)
    {
        dark(i,j);dark(i+1,j);dark(i+1,j+1);dark(i,j);dark(i+1,j+1);dark(i,j+1);
    }
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
    constexpr F32 across[]={0.f,.12f,.30f,.55f,.80f,1.f},bright[]={0.f,.8f,1.f,.75f,.4f,0.f};
    const auto beam=[&](F32 s,F32 a){return LLVector2(w*(.16f+.30f*s+a*(.10f+.24f*s)),h*(1.f-s));};
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<5;++i)for(S32 j=0;j<8;++j)
    {
        const auto ray=[&](S32 a,S32 b)
        {
            const F32 s=b/8.f;
            const LLVector2 p=beam(s,across[a]+.012f*drift(.4f*t,F32(a)));
            gGL.color4fv((cold%(.13f*shade*bright[a]*(1.f-s))).mV);gGL.vertex2f(p.mV[VX],p.mV[VY]);
        };
        ray(i,j);ray(i+1,j);ray(i+1,j+1);ray(i,j);ray(i+1,j+1);ray(i,j+1);
    }
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
    Motes dust;
    for(S32 i=0;i<34;++i)
    {
        const F32 c=chance(i,23),s=std::fmod(chance(i,22)+t*.010f*(1.f+c),1.f);
        const LLVector2 p=beam(s,.1f+.8f*chance(i,21));
        dust.add(p.mV[VX]+14.f*drift(.5f*t,9.f*c),p.mV[VY],1.2f+1.8f*c,cold%(shade*(.5f+.3f*std::sin(1.3f*t+19.f*c))*(1.f-s)));
    }
}

void Hud::drawRack()
{
    const F32 d=mScale,come=mMotion?land((mArrive-.04f)/1.25f):1.f,up=(1.f-come)*250.f*d,y=rod()+up;
    const F32 fold=mMotion?smooth((mArrive-.02f)/.7f):1.f;
    put(mArt,Art::corner,{-1.f,mH+1.f,128.f*d*mixed(.6f,1.f,fold)},LLColor4(.95f,.95f,.95f,fold));
    // Two chains from the edge of the window carry the bar.
    const F32 sway=std::sin(mRope.turn);
    for(F32 x:{76.f,298.f})
        chain(mArt,Art::links,LLVector2(x*d,y+262.f*d),LLVector2(x*d,y),0.f,9.6f*d,LLColor4(.92f,.92f,.92f,1.f));
    const bool out=rackOut();
    if(out && !mInline)
    {
        // Two more hang from it, down to the envelope, and hold every letter.
        const F32 foot=mFoot+up;
        for(S32 side:{0,1})
        {
            // One ends in a garnet, a little below the last of them.
            const F32 x=side?mRack.mRight-34.f*d:mRack.mLeft+34.f*d,low=side?foot+16.f*d:foot;
            const LLVector2 end(x+sway*(y-low),low);
            chain(mArt,Art::links,LLVector2(x,y),end,0.f,7.6f*d,LLColor4(.80f,.80f,.80f,1.f));
            if(!side)continue;
            const Pose bead{end.mV[VX],end.mV[VY]+2.f*d,13.f*d,1.4f*mRope.turn+(mMotion?.05f*drift(1.1f*mTime,8.f):0.f)};
            SignatureRest::glow(bead.x,bead.y-15.f*d,17.f*d,19.f*d,garnet%.42f);
            relic(Art::drop,bead,.3f,1.f,2.f*d);
        }
    }
    constexpr F32 from[]={.5f,155.f,320.f,382.f,545.f,699.5f},to[]={8.f,95.3f,154.5f,189.4f,336.7f,424.f};
    const F32 k=.563f*d;
    SignaturePiece::paint(mArt,Art::bar.sx,Art::bar.sy,Art::bar.sw,Art::bar.sh,1,1,LLColor4(0.f,0.f,0.f,.8f),[&](F32 u,F32 v)
    {
        return LLVector2(mixed(to[0]*d-Art::bar.pad*k,to[5]*d+Art::bar.pad*k,u),y-5.f*d+mixed(-37.f*k-Art::bar.pad*k,40.f*k+Art::bar.pad*k,v));
    });
    mArt.weave(5,1,LLColor4(.96f,.96f,.96f,1.f),[&](F32 u,F32 v){return LLVector2(to[ll_round(5.f*u)]*d,y+mixed(-37.f,40.f,v)*k);},
        [&](F32 u,F32 v,const LLVector2&){return LLVector2(Art::bar.x+from[ll_round(5.f*u)],Art::bar.y+.5f+(Art::bar.h-1)*(1.f-v));});
    if(!out)return;
    drawFooter();
    // What folds away goes behind the others. What burns lies over the ones
    // that will take its place.
    for(const auto& h:mHung)if(h.gone>=0.f && !h.burns)drawLetter(h);
    for(auto h=mHung.rbegin();h!=mHung.rend();++h)if(h->gone<0.f)drawLetter(*h);
    for(const auto& h:mHung)if(h.gone>=0.f && h.burns)drawLetter(h);
    const auto& head=mBox[Conversations];
    const F32 hot=mHover[Conversations],hy=.5f*(head.mTop+head.mBottom)+up,cx=.5f*(head.mLeft+head.mRight)+sway*(y-hy);
    const char* title=mInline?"Chat":mReading?"Held":mQuiet?"Priority":"Messages";
    if(mInline)
    {
        band(cx,hy,F32(head.getWidth())+6.f,30.f,hot,1.f);
        write(title,cx,hy,head.getWidth()-10.f,12.5f,mix(ivory,pearl,hot),Face::Serif);
        return;
    }
    const F32 wide=F32(head.getWidth()),tall=llmax(28.f,37.f*d),size=llmax(16.f,22.5f*d);
    band(cx,hy,wide,tall,hot,1.f,.4f*mRope.turn);
    const F32 shift=mPrivate?.15f*wide:0.f,room=(mPrivate?.46f:.70f)*wide;
    write(title,cx-shift,hy+.02f*tall,room,fitted(title,size,Face::Gothic,room,.7f),mix(ivory,pearl,hot),Face::Gothic);
    if(mPrivate)write("Hidden",cx+.23f*wide,hy,.3f*wide,llmax(10.5f,11.5f*d),ash,Face::Serif);
    for(S32 id:{Previous,Next})if(!mBox[id].isEmpty())
        pointer(F32(mBox[id].getCenterX())+sway*(y-hy),hy,llmax(18.f,22.f*d),id==Previous?"‹":"›",mHover[id],1.f);
}

// One letter: who is in your circle, the name, the first words, and the wax.
void Hud::drawLetter(const Hung& h)
{
    if(h.age<=0.f)return;
    const F32 d=mScale,wide=F32(mRack.getWidth()),tall=mPitch-llmax(4.f,8.f*d);
    const F32 burn=h.burns?unit(h.gone):0.f,fold=h.burns || h.gone<0.f?1.f:1.f-smooth(h.gone);
    const F32 open=(mMotion?land(h.age/.62f):1.f)*fold,left=(1.f-smooth(1.7f*burn))*unit(4.f*fold);
    const F32 hang=rod()-h.y,turn=h.sway.turn,x=.5f*(mRack.mLeft+mRack.mRight)+std::sin(mRope.turn)*hang+burn*8.f*d,top=h.y-llmax(1.f,2.f*d)+burn*burn*16.f*d;
    const S32 line=h.line;
    const F32 heat=line==None?0.f:llmax(mHover[Mark+line],mHover[Letter+line]);
    const F32 co=std::cos(turn),si=std::sin(turn);
    // A place on it: from its left end, and down from its top edge.
    const auto at=[&](F32 a,F32 b){a-=.5f*wide;b*=-open;return LLVector2(x+a*co-b*si,top+a*si+b*co);};
    SignaturePiece::slipShade(mArt,Art::strip,x+1.5f*d,top-5.f*d,wide,tall*open,turn,LLColor4(0.f,0.f,0.f,.82f*left));
    if(heat>.01f){Bright on;SignaturePiece::slipShade(mArt,Art::strip,x,top,wide,tall*open,turn,garnet%(.55f*heat*left));}
    const F32 dim=mixed(.55f,1.f,unit(open));
    slip(mArt,Art::strip,64,x,top,wide,tall,turn,open,LLColor4(dim,dim,dim,left));
    slip(mArt,Art::singed,64,x,top,wide,tall,turn,open,LLColor4(.92f*dim,.86f*dim,.80f*dim,llmax(.9f*heat,burn)*left));
    // Whatever was brought down for this line, and when its wax went on.
    F32 pressed=9.f;
    for(const auto& p:mPost)if(p.id==h.id)
        pressed=llmin(pressed,p.stage==2?p.since-(courierSeal-courierDown):p.fresh?-1.f:9.f);
    const F32 shown=unit(3.f*open-2.f)*left*(mMotion?smooth(mUnseal*1.5f-.25f*llmax(0,line)):1.f),ink_=shown*(1.f-unit(3.f*burn));
    const bool star=AeloVesper::starred(h.id);
    {
        const F32 on=line==None?0.f:mHover[Mark+line],size=llmax(24.f,31.f*d)*(1.f+.08f*on);
        const LLVector2 p=at(llmax(18.f,24.f*d),.5f*tall);
        if(star)SignatureRest::glow(p.mV[VX],p.mV[VY],.9f*size,.9f*size,ember%((.26f+.07f*std::sin(2.2f*mTime))*shown));
        const F32 v=star?1.f:.44f+.3f*on;
        const Pose seat{p.mV[VX],p.mV[VY],size,turn+(star?.10f*drift(.8f*mTime,F32(h.id.mData[0])):0.f)+.785f*on};
        put(mArt,Art::star,seat,LLColor4(v,v,v,shown));
        if(star)lift(mArt,Art::star,seat,LLColor4(1.f,.92f,.75f,.28f*shown));
    }
    const S32 count=h.mail.unread;
    const F32 from=llmax(35.f,46.f*d),end=wide-llmax(34.f,46.f*d),big=llmax(12.5f,15.4f*d),small=llmax(11.f,12.6f*d);
    const std::string more=count>99?"99+":count>1?std::to_string(count):"";
    const F32 room=more.empty()?0.f:measure(more,small,Face::Bold)+7.f*d;
    const LLVector2 a=at(from,.35f*tall),b=at(from,.69f*tall),c=at(end,.35f*tall);
    write(h.mail.name,a.mV[VX],a.mV[VY],end-from-room,big,mix(ivory,pearl,heat)%ink_,Face::Serif,LLFontGL::LEFT,turn);
    write(h.mail.body,b.mV[VX],b.mV[VY],end-from+4.f*d,small,mix(rgb(0xc9c3ba),ivory,heat)%ink_,Face::Plain,LLFontGL::LEFT,turn);
    if(!more.empty())write(more,c.mV[VX],c.mV[VY],60.f,small,wax%ink_,Face::Bold,LLFontGL::RIGHT,turn);
    // The wax. It comes down large, lands a little flat and cools. It cracks
    // when you are about to open the letter.
    if(pressed>=0.f)
    {
        const LLVector2 p=at(wide-llmax(18.f,25.f*d),.5f*tall);
        const F32 hit=pressed>1.f?1.f:smooth(pressed/.15f),flat=pressed>1.f?0.f:std::sin(F_PI*unit((pressed-.14f)/.24f));
        const F32 size=llmax(26.f,37.f*d)*(2.3f-1.3f*hit)*(1.f+.12f*flat),crack=line==None?0.f:mHover[Letter+line];
        const F32 cool=pressed<4.f?1.f-unit(pressed/3.4f):0.f,alpha=shown*unit(5.f*pressed+(pressed>1.f?1.f:0.f));
        SignatureRest::glow(p.mV[VX],p.mV[VY],size*(1.f+.5f*cool),size*(1.f+.5f*cool),garnet%((.24f+.5f*cool+.26f*crack)*alpha));
        const Pose whole{p.mV[VX],p.mV[VY],size,turn,1.f,1.f-.16f*flat};
        if(crack<.05f)
        {
            shadow(mArt,Art::seal,whole,.7f*alpha,2.f*d);
            put(mArt,Art::seal,whole,LLColor4(1.f,1.f,1.f,alpha));
        }
        else for(S32 side:{-1,1})
        {
            const Cut& half=side<0?Art::sealA:Art::sealB;
            const Pose part{p.mV[VX]+side*(.235f*size+2.6f*d*crack),p.mV[VY]-1.4f*d*crack,size*half.w/Art::seal.w,turn-side*.16f*crack};
            put(mArt,half,part,LLColor4(1.f,1.f,1.f,alpha));
        }
        if(cool>.01f)lift(mArt,Art::seal,whole,LLColor4(1.f,.5f,.4f,.7f*cool*alpha));
        if(mMotion && pressed<.7f)
        {
            Motes splash;
            for(S32 i=0;i<12;++i)
            {
                const F32 t=unit((pressed-.12f)/.55f),dir=.52f*i+chance(i,41),out=(9.f+30.f*chance(i,42))*d*(1.f-(1.f-t)*(1.f-t));
                splash.add(p.mV[VX]+std::cos(dir)*out,p.mV[VY]+std::sin(dir)*out-26.f*d*t*t,(1.6f+1.6f*chance(i,43))*d*(1.f-.6f*t),wax%((pressed>.12f?1.f-t:0.f)));
            }
        }
    }
    if(burn<=0.f)return;
    // It goes from its left end to its right, as paper does, and leaves ash.
    {
        Motes sparks;
        for(S32 i=0;i<30;++i)
        {
            const F32 t=unit((burn-.55f*chance(i,51))/.45f),across=.06f+.88f*chance(i,51);
            const LLVector2 p=at(across*wide,(.15f+.7f*chance(i,52))*tall);
            sparks.add(p.mV[VX]+9.f*d*drift(5.f*mTime,F32(i)),p.mV[VY]+34.f*d*t,(1.f+1.6f*chance(i,53))*d,mix(ember,wax,t)%(std::sin(F_PI*t)));
        }
    }
    const Cut* flakes[]={&Art::ashA,&Art::ashB,&Art::ashC,&Art::ashD};
    for(S32 i=0;i<9;++i)
    {
        const F32 t=unit((burn-.4f*chance(i,61))/.6f);
        if(t<=0.f)continue;
        const LLVector2 p=at((.05f+.9f*chance(i,61))*wide,(.2f+.6f*chance(i,62))*tall);
        const F32 v=.75f;
        put(mArt,*flakes[i%4],{p.mV[VX]+(26.f*t+10.f*drift(3.f*mTime,F32(i)))*d,p.mV[VY]+(30.f*t-52.f*t*t)*d,(7.f+6.f*chance(i,63))*d,3.f*t+6.f*chance(i,64),1.f,.4f+.6f*std::abs(std::cos(7.f*t+i))},
            LLColor4(v,v,v,unit(6.f*t)*(1.f-t)));
    }
}

// The envelope under the letters: your Quiet Circle, or what Hush is keeping.
void Hud::drawFooter()
{
    const auto& box=mBox[Envelope];
    const F32 d=mScale,up=mMotion?(1.f-land((mArrive-.1f)/1.25f))*250.f*d:0.f,heat=mHover[Envelope],flap=unit(mFlap.value);
    const F32 y=mFoot+up,size=mInline?34.f:llmax(36.f,50.f*d),swing=std::sin(mRope.turn)*(rod()-y);
    const F32 x=box.mLeft+.5f*size+(mInline?2.f:llmax(4.f,10.f*d))+swing,shake=mStamp<.5f?std::sin(38.f*mStamp)*(1.f-2.f*mStamp):0.f;
    const std::string caption=mReading?(mInline?"Close held":"Close held mail"):mQuiet && !mPrivate?llformat("%d held",mHeld):mInline?"Quiet Circle":"Edit Quiet Circle";
    const F32 px=mInline?12.f:llmax(12.f,14.2f*d),tall=mInline?26.f:llmax(27.f,33.f*d);
    const F32 left=x+.40f*size,wide=llmin(measure(caption,px,Face::Serif)+2.5f*tall,box.mRight+swing-left);
    band(left+.5f*wide,y,wide,tall,heat,1.f,.4f*mRope.turn);
    write(caption,left+.5f*wide+.1f*tall,y,wide-1.1f*tall,px,mix(ivory,pearl,heat),Face::Serif);
    const F32 half=smooth(2.f*flap),beat=1.f+.06f*heat+.05f*shake;
    if(half<.995f)
    {
        const Pose shut{x,y,size*beat,.05f*shake};
        shadow(mArt,Art::envelope,shut,.8f*(1.f-half),4.f*d);
        SignatureRest::glow(x,y,.7f*size,.45f*size,garnet%((.20f+.3f*heat+(mStamp<1.f?.8f*(1.f-mStamp):0.f))*(1.f-half)));
        put(mArt,Art::envelope,shut,LLColor4(1.f,1.f,1.f,1.f-half));
    }
    if(half>.005f)
    {
        const F32 grown=mixed(.62f,1.f,smooth(2.f*flap-1.f));
        const Pose spread{x,y+.14f*size*grown,.92f*size*beat,.05f*shake,1.f,grown};
        shadow(mArt,Art::opened,spread,.8f*half,4.f*d);
        put(mArt,Art::opened,spread,LLColor4(1.f,1.f,1.f,half));
    }
    // Asked for quiet, everyone outside the circle folds up into it, and comes
    // out again when you are back.
    if(!mMotion || mTransit>1.2f)return;
    for(S32 i=0;i<mFlying;++i)
    {
        const F32 t=unit((mTransit-.11f*i)/.62f),u=mQuiet?smooth(t):1.f-smooth(t);
        if(t>=1.f || u>=1.f)continue;
        const LLVector2 from=mFlight[i];
        const F32 px_=mixed(from.mV[VX],x,u)+60.f*d*std::sin(F_PI*u),py=mixed(from.mV[VY],y+.2f*size,u)+30.f*d*std::sin(F_PI*u);
        const F32 w=mixed(F32(mRack.getWidth()),.7f*size,u),high=mixed(mPitch-8.f*d,.3f*size,u),lean=-.5f*std::sin(F_PI*u);
        SignaturePiece::slipShade(mArt,Art::strip,px_,py+.5f*high-5.f*d,w,high,lean,LLColor4(0.f,0.f,0.f,.7f*(1.f-u)));
        slip(mArt,Art::strip,64,px_,py+.5f*high,w,high,lean,1.f,LLColor4(1.f,1.f,1.f,unit(5.f*(1.f-u))));
    }
}

// The candle on the end of the bar. It burns until you ask for quiet. Then a
// snuffer comes down on it.
void Hud::drawCandle()
{
    const F32 d=mScale,come=mMotion?land((mArrive-.04f)/1.25f):1.f,up=(1.f-come)*250.f*d,y=rod()+up,x=352.f*d;
    const F32 heat=mHover[Hush],t=mMotion?mTime:0.f,lit=llmax(0.f,mFlame.value);
    const Pose stand{x,y+3.f*d,78.f*d};
    const LLVector2 wick=spotAt(Art::candle,stand,90.f,8.f);
    shadow(mArt,Art::candle,stand,.8f,4.f*d);
    SignatureRest::glow(x,y+40.f*d,74.f*d,64.f*d,mix(cold,ember,unit(lit))%((.05f+.12f*unit(lit)+.10f*heat)));
    put(mArt,Art::candle,stand,LLColor4::white);
    if(lit>.02f)lift(mArt,Art::candle,stand,LLColor4(1.f,.86f,.62f,.20f*unit(lit)*(1.f+.2f*drift(7.f*t,1.f))));
    flame(wick.mV[VX],wick.mV[VY]-1.f*d,(16.f+1.8f*heat)*d,lit*(.95f+.12f*heat),mLean.value,1);
    if(mMotion && mQuiet && mTransit>snuffed)
    {
        // What is left of it.
        const F32 since=mTransit-snuffed,thick=since<7.f?1.f-smooth((since-2.f)/5.f)*.72f:.28f;
        for(S32 i=0;i<2;++i)
        {
            const F32 life=since/3.2f+.5f*i,age=life-std::floor(life);
            if(since<1.6f*i)continue;
            const Pose wisp{wick.mV[VX]+4.f*d*drift(.9f*t,F32(i)),wick.mV[VY]+(4.f+20.f*age)*d,(17.f+22.f*age)*d,.1f*drift(.7f*t,F32(i)+3.f),i?-1.f:1.f,.55f+.75f*age};
            warp(mArt,Art::smoke,wisp,1,6,LLColor4(.9f,1.f,.97f,.6f*thick*unit(5.f*age)*(1.f-age)),[&](F32,F32 v,F32& a,F32&){a+=12.f*d*v*drift(1.7f*t-3.f*v,F32(i)+7.f);});
        }
    }
    // Asked for quiet, the snuffer leaves its hook, turns over and comes down.
    const F32 k=80.f*d/Art::snuffer.w,hx=409.f*d,hy=y-2.f*d,turn=F_PI_BY_TWO+mSnuffer.turn;
    const auto from=[&](F32 a){return LLVector2(hx-(233.f*std::cos(a)-51.f*std::sin(a))*k,hy-(233.f*std::sin(a)+51.f*std::cos(a))*k);};
    const LLVector2 rest=from(turn),over(wick.mV[VX],wick.mV[VY]+50.f*d),down(wick.mV[VX],wick.mV[VY]-7.f*d);
    LLVector2 at=rest;F32 lean=turn;
    if(mMotion && mQuiet && mTransit<1.5f)
    {
        const F32 a=smooth(mTransit/.32f),b=smooth((mTransit-.32f)/.18f),c=smooth((mTransit-.72f)/.2f),e=smooth((mTransit-.92f)/.5f);
        const F32 lifted=llmin(a,1.f-e),press=b*(1.f-c);
        at=LLVector2(mixed(mixed(rest.mV[VX],over.mV[VX],lifted),down.mV[VX],press),
            mixed(mixed(rest.mV[VY],over.mV[VY],lifted)+34.f*d*std::sin(F_PI*lifted),down.mV[VY],press));
        lean=turn*(1.f-lifted);
    }
    relic(Art::snuffer,{at.mV[VX],at.mV[VY],80.f*d,lean},heat,1.f,3.f*d);
    if(mMotion)
    {
        // Small grey moths keep to the flame. In the dark they look for the moon.
        const F32 bright=unit(lit)*unit(2.f*(mArrive-1.6f));
        for(S32 i=0;i<3;++i)
        {
            const F32 pace=(i==1?-1.f:1.f)*(1.5f+.5f*chance(i,71)),a=pace*t+2.1f*i,wide=(26.f+16.f*drift(.7f*t,F32(i)+1.f)+140.f*(1.f-bright)+90.f*unit(mRage))*d;
            const F32 mx=wick.mV[VX]+wide*std::cos(a)*1.2f,my=wick.mV[VY]+(24.f+8.f*drift(1.3f*t,F32(i)))*d+wide*.62f*std::sin(1.31f*a);
            const F32 beat=.25f+.75f*std::abs(std::sin((17.f+3.f*i)*t)),alpha=(.35f+.65f*bright)*unit(2.f*(mArrive-1.6f));
            put(mArt,Art::grey,{mx,my,(11.f+2.5f*chance(i,72))*d,a+(pace>0.f?0.f:F_PI)+.4f*drift(2.f*t,F32(i)),beat,1.f},LLColor4(1.f,.96f,.9f,alpha));
        }
    }
    // Its name hangs from the ring below.
    const F32 dark=smooth(mDusk.value),px=llmax(11.f,13.2f*d);
    const LLVector2 place(344.f*d,y-31.f*d);
    if(mInline)return;
    band(place.mV[VX],place.mV[VY],tag(),llmax(21.f,24.f*d),llmax(heat,.6f*dark),1.f);
    write(mQuiet?"Hushed":"Hush",place.mV[VX],place.mV[VY],tag()-13.f,px,mix(ivory,mQuiet?wax:pearl,mQuiet?.35f+.4f*heat:heat),Face::Serif);
}

// The sign over the room, held up by the two moths at its ends.
void Hud::drawSign()
{
    const auto& box=mBox[Location];
    if(box.isEmpty())return;
    const F32 d=mScale,heat=mHover[Location],t=mTime;
    const F32 come=mMotion?land((mArrive-.3f)/1.2f):1.f,x=F32(box.getCenterX()),wide=F32(box.getWidth());
    const bool hidden=AurexaRLV::blocked("showloc"),slim=wide<240.f;
    const F32 beat=t/7.3f,phase=(beat-std::floor(beat))*7.3f;
    const F32 burst=mMotion?llmax(llmax(phase<1.2f?std::sin(F_PI*phase/1.2f):0.f,heat),mArrive<1.6f?1.f:0.f):0.f;
    const F32 y=.5f*(box.mTop+box.mBottom)+(1.f-come)*150.f*d+1.6f*d*burst*std::sin(3.f*t),turn=mSign.turn*.5f;
    const bool parcel=!hidden && !mParcel.empty() && wide>=300.f;
    const std::string place=hidden?"Location hidden":mPlace;
    if(slim)
    {
        const F32 tall=llmin(40.f,F32(box.getHeight()));
        band(x,y,wide,tall,heat,1.f);
        write(place,x,y,wide-1.1f*tall,fitted(place,13.f,Face::Serif,wide-1.1f*tall),mix(ivory,pearl,heat),Face::Serif);
        return;
    }
    const F32 k=wide/Art::sign.w;
    const Pose board{x,y,wide,turn};
    const auto flap=[&](F32 u,F32,F32& a,F32& b)
    {
        // Only the outer wings move. They hinge where they meet the frame.
        const F32 reach=llmax(.112f-u,u-.888f)/.112f;
        if(reach<=0.f)return;
        const F32 up=burst*.95f*std::sin(24.f*t-1.1f*reach+(u<.5f?0.f:.35f));
        const F32 length=reach*.112f*wide;
        a+=(u<.5f?1.f:-1.f)*length*(1.f-std::cos(up));
        b+=length*.55f*std::sin(up);
    };
    shadow(mArt,Art::sign,board,.85f,5.f*d);
    glow(mArt,Art::sign,board,cold%(.10f+.30f*heat));
    const F32 v=.92f+.08f*heat;
    SignaturePiece::paint(mArt,Art::sign.x,Art::sign.y,Art::sign.w,Art::sign.h,36,3,LLColor4(v,v,v,1.f),[&](F32 u,F32 w)
    {
        F32 a=(u-Art::sign.px)*wide,b=(w-Art::sign.py)*Art::sign.h*k;
        flap(u,w,a,b);
        return LLVector2(x+a*std::cos(turn)-b*std::sin(turn),y+a*std::sin(turn)+b*std::cos(turn));
    });
    if(mMotion)gleam(mArt,Art::sign,board,SignatureRest::pass(mTime,15.f,.3f),.25f,.07f);
    const F32 room=.655f*wide,big=fitted(place,llmax(13.5f,.0425f*wide),Face::Serif,room,.7f),small=llmax(10.5f,.0290f*wide);
    const F32 rise=parcel?.0165f*wide:-.001f*wide;
    write(place,x,y+rise,room,big,mix(ivory,pearl,heat),Face::Serif,LLFontGL::HCENTER,turn);
    if(parcel)write(mParcel,x,y-.0265f*wide,room,small,mix(ash,ivory,heat),Face::Plain,LLFontGL::HCENTER,turn);
}

// A mourner's watch that keeps the world's time, and the same time in words.
void Hud::drawWatch()
{
    if(mW<820 || mBox[Talk].isEmpty())return;
    const F32 d=mScale,come=mMotion?land((mArrive-.5f)/1.2f):1.f,x=mBox[Talk].mLeft-llmax(47.f,60.f*d),top=mH+(1.f-come)*170.f*d;
    const F32 a=mWatch.turn,drop=7.f*d;
    const LLVector2 ring(x+drop*std::sin(a),top-drop*std::cos(a));
    chain(mArt,Art::links,LLVector2(x,top+52.f*d),ring,0.f,6.6f*d,LLColor4(.9f,.9f,.9f,1.f));
    const F32 wide=50.f*d,k=wide/Art::watch.w;
    const Pose body{ring.mV[VX],ring.mV[VY]+1.f*d,wide,a};
    shadow(mArt,Art::watch,body,.82f,4.f*d);
    put(mArt,Art::watch,body,LLColor4(.95f,.95f,.95f,1.f));
    const LLVector2 dial=spotAt(Art::watch,body,95.5f,152.f);
    // The hands race to the hour when the theme opens, and tremble on every second.
    const F32 race=mMotion?(1.f-smooth((mArrive-.8f)/1.5f))*13.f:0.f,s=F32(mNow-std::floor(mNow)),tick_=mMotion?.03f*std::exp(-9.f*s)*std::cos(46.f*s):0.f;
    const F32 hour=-(mHours/12.f)*F_TWO_PI+race*.4f+a,minute=-(mMinutes/60.f)*F_TWO_PI+race+a+tick_;
    put(mArt,Art::hour,{dial.mV[VX],dial.mV[VY],16.f*k,hour},LLColor4::white);
    put(mArt,Art::minute,{dial.mV[VX],dial.mV[VY],13.4f*k,minute},LLColor4::white);
    const F32 px=llmax(10.f,11.4f*d),y=mH-84.f*d+(1.f-come)*170.f*d;
    const F32 span=llmax(86.f,112.f*d);
    band(x,y,span,llmax(19.f,22.f*d),0.f,1.f);
    write(mClock,x,y,.77f*span,fitted(mClock,px,Face::Serif,.72f*span,.75f),ivory,Face::Serif);
}

// A medal on a chain. What is silent has been sealed with wax.
void Hud::drawMedal(S32 id,const Cut& c,F32 barred,F32 awake)
{
    const auto& box=mBox[id];
    if(box.isEmpty())return;
    const F32 d=mScale,heat=mHover[id],rank=F32(id-Talk),come=mMotion?land((mArrive-.55f-.12f*rank)/1.1f):1.f,up=(1.f-come)*150.f*d;
    const F32 cx=F32(box.getCenterX()),cy=F32(box.getCenterY()),wide=box.getWidth()*(1.04f+.06f*heat-(mButton[id]->hasMouseCapture()?.07f:0.f));
    const F32 long_=mH-cy,a=mMedal[id-Talk].turn;
    const LLVector2 at(cx+long_*std::sin(a),mH-long_*std::cos(a)+up);
    if(mH-headerHeight(mW,mH)<cy+4 && cy+.5f*wide<mH)
        chain(mArt,Art::links,LLVector2(cx,mH+52.f*d+up),LLVector2(at.mV[VX],at.mV[VY]+.46f*wide),0.f,6.6f*llmax(.7f,d),LLColor4(.9f,.9f,.9f,1.f));
    const Pose p{at.mV[VX],at.mV[VY],wide,a};
    SignatureRest::glow(p.x,p.y,wide,wide,mix(cold,ember,awake)%(.24f*heat+.5f*awake));
    relic(c,p,llmax(heat,awake),1.f,3.f*d);
    if(barred>.01f)
    {
        const F32 on=unit(barred),big=.62f*wide*(1.f+1.3f*(1.f-on));
        const Pose sealed{at.mV[VX]+.20f*wide,at.mV[VY]-.17f*wide,big,a-.18f};
        shadow(mArt,Art::seal,sealed,.8f*on,2.f*d);
        put(mArt,Art::seal,sealed,LLColor4(1.f,1.f,1.f,unit(2.f*on)));
    }
}

void Hud::drawSpider()
{
    if(!mMotion || mSpiderX<=0 || mSpider<=.002f)return;
    const F32 d=mScale,t=mTime,x=mSpiderX+2.f*d*drift(.9f*t,3.f),y=mH-(150.f*mSpider-14.f)*d,w=.5f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4fv((rgb(0xcfd6d2)%.42f).mV);
    gGL.vertex2f(mSpiderX-w,F32(mH));gGL.vertex2f(mSpiderX+w,F32(mH));gGL.vertex2f(x+w,y);
    gGL.vertex2f(mSpiderX-w,F32(mH));gGL.vertex2f(x+w,y);gGL.vertex2f(x-w,y);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
    const Pose p{x,y,27.f*d,.10f*drift(1.4f*t,1.f)};
    warp(mArt,Art::spider,p,6,6,LLColor4(.95f,.95f,.95f,1.f),[&](F32 u,F32 v,F32& a,F32& b)
    {
        // Its legs feel for something to hold.
        const F32 leg=unit((std::abs(u-.5f)-.12f)/.38f);
        a+=1.7f*d*leg*std::sin(7.f*t+9.f*v+(u<.5f?0.f:2.f));b+=1.3f*d*leg*std::sin(8.3f*t+6.f*u);
    });
}

// The mantel, its name, and whatever hangs from its hooks.
void Hud::drawMantel()
{
    const F32 j=mJewels,come=mMotion?land((mArrive-.12f)/1.15f):1.f,down=(1.f-come)*250.f*j;
    const F32 x=.5f*(mMantel.mLeft+mMantel.mRight),y=mMantel.mTop-down;
    const Pose shelf{x,y,F32(mMantel.getWidth())};
    shadow(mArt,Art::mantel,shelf,.85f,6.f*j);
    glow(mArt,Art::mantel,shelf,cold%.10f);
    put(mArt,Art::mantel,shelf,LLColor4(.97f,.97f,.97f,1.f));
    if(mMotion)gleam(mArt,Art::mantel,shelf,SignatureRest::pass(mTime,19.f,.55f),.24f,.06f);
    // The full list stands where its name is, so the name makes room.
    const auto& name=mBox[Brand];
    const F32 listed=mListed>0.?1.f-unit(F32(mNow-mListed)*5.f):0.f;
    if(!name.isEmpty() && listed<.99f)
    {
        const F32 heat=mHover[Brand],grown=(1.f-listed)*(mMotion?smooth((mArrive-.7f)/.7f):1.f),press=mButton[Brand]->hasMouseCapture()?1.f:0.f;
        const Pose word{mMantel.mLeft+84.f*j,y+13.5f*j-1.5f*j*press,150.f*j*(1.f+.02f*heat)};
        shadow(mArt,Art::word,word,.85f*grown,3.f*j);
        glow(mArt,Art::word,word,mix(cold,garnet,.4f)%((.08f+.42f*heat)*grown));
        put(mArt,Art::word,word,LLColor4(.95f,.95f,.95f,grown));
        lift(mArt,Art::word,word,LLColor4(.8f,1.f,.97f,.22f*heat*grown));
        if(mMotion)gleam(mArt,Art::word,word,SignatureRest::pass(mTime,12.f,.7f),.34f*grown,.08f);
    }
    for(S32 i=0;i<Tools;++i)drawTool(i,mHover[i],mButton[i]->hasMouseCapture());
    if(overlayOpen())drawTool(Tools,0.f,false);
}

void Hud::drawTool(S32 id,F32 heat,bool down)
{
    const auto& box=mBox[id];
    if(box.isEmpty())return;
    static constexpr const char* names[]={"Inventory","Outfits","People","Lighting","All tools"};
    static constexpr F32 lengths[]={58.f,72.f,58.f,62.f,60.f};
    const F32 j=mJewels,t=mMotion?mTime:0.f,want=llclamp(mLift[id].value,0.f,1.15f),press=llclamp(mPress[id].value,0.f,1.f),lit=llmax(unit(want),heat);
    const F32 come=mMotion?land((mArrive-.12f)/1.15f):1.f,fall=(1.f-come)*250.f*j;
    const F32 x=F32(box.getCenterX()),hook=140.f*j-fall;
    // On arrival each one is still swinging from the ride.
    const F32 ride=mMotion && mArrive<4.f?.26f*std::exp(-1.1f*mArrive)*std::sin(6.4f*mArrive+.8f*id):0.f;
    const F32 a=mTool[id].turn+ride+.012f*(mMotion?drift(.8f*t,F32(3*id)):0.f),big=j*(1.f+.05f*want-.05f*press);
    const F32 length=lengths[id]*j,cx=x+length*std::sin(a),cy=hook-length*std::cos(a);
    const auto hang=[&](F32 along,F32 aside=0.f){return LLVector2(x+along*std::sin(a)+aside*std::cos(a),hook-along*std::cos(a)+aside*std::sin(a));};
    // It has to be seen against a night sky and against snow.
    SignatureRest::glow(cx,cy,46.f*j,48.f*j,cold%(.07f+.26f*lit));
    const auto thing=[&](const Cut& c,const Pose& p)
    {
        shadow(mArt,c,p,.80f,4.f*j);
        glow(mArt,c,p,cold%(.20f+.45f*lit));
        const F32 v=.92f+.08f*lit;
        put(mArt,c,p,LLColor4(v,v,v,1.f));
    };
    switch(id)
    {
        case Inventory:
        {
            // A small coffin of a trunk. Its lid lifts, and something inside is awake.
            const LLVector2 low=hang(83.f*j);
            const Pose p{low.mV[VX],low.mV[VY],64.f*big,a};
            shadow(mArt,Art::trunk,p,.80f,4.f*j);
            glow(mArt,Art::trunk,p,cold%(.20f+.45f*lit));
            const LLVector2 top=hang(0.f);
            for(S32 side:{0,1})
            {
                const LLVector2 ring=spotAt(Art::trunk,p,side?203.f:7.f,45.f);
                chain(mArt,Art::links,top,ring,0.f,6.4f*j,LLColor4(.9f,.9f,.9f,1.f));
            }
            put(mArt,Art::trunk,p,LLColor4(.95f,.95f,.95f,1.f));
            const LLVector2 inside=spotAt(Art::trunk,p,105.f,16.f);
            SignatureRest::glow(inside.mV[VX],inside.mV[VY]+6.f*j*want,(20.f+16.f*want)*j,(9.f+20.f*want)*j,cold%(.10f+.55f*unit(want)));
            if(mMotion && want>.05f)
            {
                Motes rise;
                for(S32 i=0;i<11;++i)
                {
                    const F32 life=t*(.6f+.5f*chance(i,81))+chance(i,82),age=life-std::floor(life);
                    rise.add(inside.mV[VX]+(chance(i,83)-.5f)*46.f*j+4.f*j*drift(2.f*t,F32(i)),inside.mV[VY]+46.f*age*j,(1.f+1.5f*chance(i,84))*j,cold%(.9f*unit(want)*std::sin(F_PI*age)));
                }
            }
            const LLVector2 rim=spotAt(Art::trunk,p,105.f-7.f*want,27.f-26.f*want);
            const Pose lid{rim.mV[VX],rim.mV[VY],64.f*big*Art::cover.w/Art::trunk.w,a+.30f*want};
            put(mArt,Art::cover,lid,LLColor4(.95f,.95f,.95f,1.f));
            lift(mArt,Art::cover,lid,cold%(.16f*lit));
            break;
        }
        case Outfits:
        {
            // A widow's gown. Its veil never quite hangs still.
            const LLVector2 top=hang(1.f*j);
            const Pose p{top.mV[VX],top.mV[VY],60.f*big,a,1.f-.10f*want*std::sin(2.4f*t),1.f};
            shadow(mArt,Art::gown,p,.80f,4.f*j);
            glow(mArt,Art::gown,p,cold%(.22f+.45f*lit));
            const F32 v=.94f+.06f*lit;
            const auto sway=[&](F32 u,F32 y,F32& dx,F32&)
            {
                const F32 lower=(1.f-y)*(1.f-y),rim=std::abs(2.f*u-1.f);
                dx+=(1.f+1.9f*want)*j*lower*(1.3f*std::sin(1.7f*t+3.f*y+2.2f*u)+1.7f*rim*std::sin(2.3f*t-4.f*y))-26.f*j*lower*mTool[id].speed*.05f;
            };
            warp(mArt,Art::gown,p,5,8,LLColor4(v,v,v,1.f),sway);
            Bright on;
            warp(mArt,Art::gown,p,5,8,cold%(.16f*lit),sway);
            break;
        }
        case People:
        {
            // Two who will not be parted, under one veil.
            const LLVector2 top=hang(22.f*j);
            chain(mArt,Art::links,hang(-1.f*j),hang(25.f*j),0.f,6.4f*j,LLColor4(.9f,.9f,.9f,1.f));
            const Pose p{top.mV[VX],top.mV[VY],74.f*big,a};
            shadow(mArt,Art::skulls,p,.80f,4.f*j);
            glow(mArt,Art::skulls,p,cold%(.20f+.45f*lit));
            const auto veil=[&](F32 u,F32 y,F32& dx,F32& dy)
            {
                const F32 lower=unit((.5f-y)/.5f),rim=std::abs(2.f*u-1.f);
                dx+=j*lower*(.8f+1.8f*want)*std::sin(2.1f*t+5.f*u);
                dy+=j*lower*rim*(.7f+2.4f*want)*std::sin(2.9f*t+7.f*u)+5.f*j*want*lower*rim;
            };
            const F32 v=.94f+.06f*lit;
            warp(mArt,Art::skulls,p,8,5,LLColor4(v,v,v,1.f),veil);
            for(F32 ex:{96.f,130.f})
            {
                const LLVector2 eye=spotAt(Art::skulls,p,ex,64.f);
                SignatureRest::glow(eye.mV[VX],eye.mV[VY],7.f*j,7.f*j,cold%(.85f*unit(want)*(.8f+.2f*std::sin(5.f*t+ex))));
                SignatureRest::glow(eye.mV[VX],eye.mV[VY],2.6f*j,2.6f*j,pearl%(.9f*unit(want)));
            }
            break;
        }
        case Light:
        {
            // A lantern with cold fire in it.
            const LLVector2 top=hang(1.f*j);
            const Pose p{top.mV[VX],top.mV[VY],42.f*big,a};
            const LLVector2 heart=spotAt(Art::lantern,p,59.f,160.f);
            const F32 n=mMotion?drift(6.f*t,2.f):0.f,burn=.42f+.58f*unit(want)+.07f*n;
            SignatureRest::glow(heart.mV[VX],heart.mV[VY],(34.f+40.f*unit(want))*j,(36.f+42.f*unit(want))*j,cold%(.20f+.30f*burn));
            thing(Art::lantern,p);
            lift(mArt,Art::lantern,p,cold%(.10f+.26f*unit(want)));
            SignatureRest::glow(heart.mV[VX],heart.mV[VY],14.f*j,25.f*j,pearl%(.55f*burn));
            break;
        }
        case Tools:
        {
            // A key with the wings of a moth. It tries to leave.
            const LLVector2 top=hang(5.f*j);
            const Pose p{top.mV[VX],top.mV[VY],64.f*big,a};
            shadow(mArt,Art::key,p,.80f,4.f*j);
            glow(mArt,Art::key,p,cold%(.20f+.45f*lit));
            const F32 beat=t/5.1f,phase=(beat-std::floor(beat))*5.1f;
            const F32 stirred=mMotion?llmax(want,phase<.7f?.7f*std::sin(F_PI*phase/.7f):0.f):0.f,wing=.95f*stirred*std::sin(31.f*t);
            const F32 v=.94f+.06f*lit;
            const auto flap=[&](F32 u,F32 y,F32& dx,F32& dy)
            {
                const F32 out=unit((std::abs(u-.5f)-.09f)/.41f);
                if(out<=0.f || y<.62f)return;
                dx-=(u<.5f?-1.f:1.f)*out*.40f*p.wide*(1.f-std::cos(wing));
                dy+=out*.24f*p.wide*std::sin(wing);
            };
            warp(mArt,Art::key,p,10,8,LLColor4(v,v,v,1.f),flap);
            Bright on;
            warp(mArt,Art::key,p,10,8,cold%(.18f*lit),flap);
            break;
        }
        default:break;
    }
    // Where there is no room for five names, the one you reach for shows its own.
    const bool cramped=j<.74f;
    if(cramped && lit<.02f)return;
    const F32 ty=25.f*j-fall*.6f,px=llmax(10.f,11.6f*j),wide=llmax(cramped?78.f:50.f,75.f*j),tx=llmin(x,mW-.5f*wide-2.f),seen=cramped?unit(lit):1.f;
    band(tx,ty,wide,llmax(18.f,21.f*j),lit,seen);
    write(names[id],tx,ty,.88f*wide,fitted(names[id],px,Face::Serif,.83f*wide),mix(ivory,pearl,lit)%seen,Face::Serif);
}

void Hud::drawPocket()
{
    const auto& r=mPocket;
    const F32 u=llclamp(mSize.sheet,.9f,1.2f),on=mMotion?smooth(mSheetAge/.15f):1.f,rise=mMotion?1.f-land(mSheetAge/.6f):0.f,dy=-46.f*u*rise;
    shrine(r.mLeft-9.f*u,r.mTop+7.f*u+dy,r.mRight+9.f*u,r.mBottom-6.f*u+dy,u,on);
    const F32 middle=.5f*(r.mLeft+r.mRight),left=r.mLeft+10.f*u,right=r.mRight-10.f*u,hy=mBox[Close].getCenterY()+dy;
    const char* name=mPanel==Settings?"Vesper":mPanel==People?"Quiet Circle":mPanel==Light?"Lighting":labels[mPanel];
    write(name,middle,hy,148.f*u,fitted(name,27.f*u,Face::Gothic,146.f*u),mix(ivory,pearl,.3f)%on,Face::Gothic);
    pointer(F32(mBox[Close].getCenterX()),hy,24.f*u,"×",mHover[Close],on);
    if(mRows.empty())write(mPrivate && mPanel==People?"Message previews hidden":"Nothing here yet",middle,.5f*(r.mTop+r.mBottom)+dy,r.getWidth()-40.f*u,13.f*u,ash%on,Face::Serif);
    for(S32 i=0;i<mCapacity && mPage+i<S32(mRows.size());++i)
    {
        // The lines fall open one after another.
        const F32 seen=on*(mMotion?smooth((mSheetAge-.10f-.05f*i)/.2f):1.f);
        const auto& row=mRows[mPage+i];
        const auto& box=mBox[Choice+i];
        const F32 heat=llmax(mHover[Choice+i],mHover[Pin+i]),y=.5f*(box.mTop+box.mBottom)+dy,tall=F32(box.getHeight());
        if(heat>.01f)
        {
            {Bright glowing;SignaturePiece::slipShade(mArt,Art::strip,middle,y+.45f*tall,right-left+6.f*u,.9f*tall,0.f,garnet%(.5f*heat*seen));}
            slip(mArt,Art::singed,64,middle,y+.45f*tall,right-left+6.f*u,.9f*tall,0.f,1.f,LLColor4(.86f,.80f,.74f,.92f*heat*seen));
        }
        else
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gl_rect_2d(LLRect(ll_round(left),ll_round(y+.5f*tall)+1,ll_round(right),ll_round(y+.5f*tall)),ash%(.20f*seen),true);
        }
        const bool opens=mPanel==Settings && mPage+i>1,size=mPanel==Settings && mPage+i==SizeRow;
        const F32 mark=right-17.f*u;
        write(row.title,left+7.f*u-(1.f-seen)*14.f*u,y,mark-left-28.f*u,13.f*u,mix(ivory,pearl,heat)%seen,Face::Plain,LLFontGL::LEFT);
        if(size)
        {
            // A ruby that runs along a silver chain. Its weight goes with it.
            const F32 x=mSize.handle(),held=mSizing?1.f:0.f,over=y+8.5f*u,low=over-1.6f*u,thick=6.2f*u;
            const LLVector2 a(mSize.from-7.f*u,over),b(mSize.to+7.f*u,over),at(x,low);
            const auto hang=[&](const LLVector2& from,const LLVector2& to,F32 drop,const LLColor4& tint)
            {
                const F32 span=to.mV[VX]-from.mV[VX];
                if(span>2.f)chain(mArt,Art::links,LLVector2(from.mV[VX],from.mV[VY]-drop),LLVector2(to.mV[VX],to.mV[VY]-drop),.012f*span,thick,tint);
            };
            for(const auto& [drop,tint]:{std::pair<F32,LLColor4>{1.6f*u,ink%(.8f*seen)},std::pair<F32,LLColor4>{0.f,LLColor4(1.f,1.f,1.f,seen)}})
            {
                hang(a,at,drop,tint);hang(at,b,drop,tint);
            }
            {Bright lit;hang(a,at,0.f,garnet%((.55f+.25f*heat)*seen));}
            const Pose gem{x,low+2.2f*u,(14.f+1.2f*heat+.6f*held)*u,mBob.turn};
            const LLVector2 heart=spotAt(Art::drop,gem,27.f,68.f);
            SignatureRest::glow(heart.mV[VX],heart.mV[VY],(15.f+7.f*heat)*u,(15.f+7.f*heat)*u,garnet%((.42f+.34f*heat)*seen));
            relic(Art::drop,gem,heat,seen,2.f*u);
            write(mSize.words(),right-7.f*u,y,60.f*u,12.f*u,mix(ash,pearl,heat)%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else if(opens)pointer(mark,y,llmin(24.f*u,.74f*tall),"›",heat,seen);
        else if(mPanel==People)
        {
            const F32 lit=mTick[i],v=.42f+.58f*lit,size=llmin(27.f*u,.8f*tall)*(1.f+.08f*heat);
            if(lit>.02f)SignatureRest::glow(mark,y,size,size,ember%(.32f*lit*seen));
            put(mArt,Art::star,{mark,y,size,.785f*lit},LLColor4(v,v,v,seen));
        }
        else socket(mark,y,llmin(26.f*u,.78f*tall),mTick[i],heat,seen);
    }
    const auto& go=mBox[Open];
    const char* open=mPanel==Settings?"All tools":mPanel==People?"Open People":mPanel==Inventory?"Open Inventory":
        mPanel==Outfits?"Open Outfits":"Sky and lighting";
    const F32 heat=mHover[Open],gy=.5f*(go.mTop+go.mBottom)+dy,wide=F32(go.getWidth());
    band(middle,gy,wide,31.f*u,heat,on);
    write(open,middle,gy,wide-28.f*u,fitted(open,13.f*u,Face::Serif,wide-32.f*u),mix(ivory,pearl,heat)%on,Face::Serif);
    for(S32 id:{Back,Forward})if(!mBox[id].isEmpty())
        pointer(F32(mBox[id].getCenterX()),mBox[id].getCenterY()+dy,22.f*u,id==Back?"‹":"›",mHover[id],on);
}

void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mMantel.isEmpty())return;
    // They stand on the mantel, from its right end to the name, then in rows above.
    const S32 size=llmax(36,ll_round(40.f*mJewels)),step=size+4,foot=mMantel.mTop+1;
    const S32 first=llmax(1,(mMantel.mRight-8-(mBox[Brand].isEmpty()?mMantel.mLeft:mBox[Brand].mRight))/step);
    const S32 rest=llclamp((mMantel.getWidth()-8)/step,1,8);
    S32 row=0,col=0;
    for(S32 i=0;i<places;++i)
    {
        if(col>=(row?rest:first)){++row;col=0;}
        const S32 y=foot+size/2+row*(size+5);
        if(y+size/2>mH-headerHeight(mW,mH))break;
        seats.push_back(centered(mMantel.mRight-6-size/2-step*col++,y,size,size));
    }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // Set down on the shelf like a coin on a counter: it lands, rings and lies still.
    const F32 hit=mMotion?AeloToolSeat::press(face,.42f):1.f,left=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.24f:face.open && !face.target?.5f:1.f,heat=face.target?1.f:face.heat,d=llmax(.8f,mJewels);
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop),wide=1.04f*seat.getWidth()*hit*(1.f+.06f*heat-(face.down?.06f:0.f));
    const Pose p{x,y,wide,.3f*left*left*std::cos(19.f*left)};
    if(!face.held)shadow(mArt,Art::plate,p,.8f*seen,3.f*d);
    SignatureRest::glow(x,y,.95f*wide,.95f*wide,mix(cold,garnet,face.target?1.f:0.f)%((.30f*heat+.7f*left*left)*seen));
    const F32 v=.86f+.14f*heat;
    put(mArt,Art::plate,p,LLColor4(v,v,v,seen));
    lift(mArt,Art::plate,p,cold%((.22f*heat+.4f*left*left)*seen));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(face.open)
    {
        const LLColor4 tone=ivory%seen;
        gl_rect_2d(centered(ll_round(x),ll_round(y),14,2),tone,true);
        gl_rect_2d(centered(ll_round(x),ll_round(y),2,14),tone,true);
        return;
    }
    const S32 size=ll_round(.42f*wide);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY()-1,size,size),ink%seen);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY(),size,size),mix(ivory,pearl,heat)%seen);
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mMantel.isEmpty())return;
    const F32 shade=smooth(mDusk.value),d=mScale;
    night(shade);
    // An open panel puts this HUD in front of the views it shares the screen
    // with, such as the chiclets. The dark belongs under them, so they are
    // drawn again here, over it and under the rest of the HUD.
    if(shade>.004f && overlayOpen())
        if(const auto* host=getParent())
            for(auto i=host->getChildList()->rbegin();i!=host->getChildList()->rend();++i)
            {
                auto* view=*i;
                if(view==this || !view->getVisible())continue;
                LLUI::pushMatrix();
                LLUI::translate(F32(view->getRect().mLeft-getRect().mLeft),F32(view->getRect().mBottom-getRect().mBottom));
                view->draw();
                LLUI::popMatrix();
            }
    drawSpider();
    drawRack();
    drawCandle();
    drawSign();
    drawWatch();
    drawMedal(Talk,Art::mic,mBarred[0].value,voiceOn()?1.f:0.f);
    drawMedal(Volume,Art::speaker,mBarred[1].value,0.f);
    drawMantel();
    drawMoth();
    if(overlayOpen())drawPocket();
    if(mNow<mUntil)
    {
        // Word from below the sign.
        const F32 px=12.5f*llmax(1.f,d),wide=llmin(mW-16.f,measure(mNote,px,Face::Serif)+78.f*llmax(1.f,d)),fade=unit(F32(mUntil-mNow)*3.f);
        const F32 x=llclamp(F32(mBox[Location].getCenterX()),.5f*wide+6.f,mW-.5f*wide-6.f),y=mBox[Location].mBottom-20.f*llmax(1.f,d);
        band(x,y,wide,30.f*llmax(1.f,d),0.f,fade);
        write(mNote,x,y,wide-30.f,px,ivory%fade,Face::Serif);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}
