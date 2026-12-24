// SPDX-License-Identifier: LGPL-2.1-only
// How the operator's board is painted. Every piece lies on one sheet, so the
// whole board goes out in a few draws: what covers first, light after it.
namespace Switchboard
{
using SignaturePiece::put;

// Words on paper, in ink, without the dark cast words on stone have.
void Hud::say(const std::string& words,F32 x,F32 y,F32 width,F32 px,const LLColor4& color,Face face,
              LLFontGL::HAlign align,F32 turn,F32 squash) const
{
    if(words.empty() || width<3.f || color.mV[3]<.01f)return;
    px=SignaturePiece::fitted(words,px,face,width,.74f);
    F32 drawn=16.f;
    const auto* font=SignaturePiece::type(face,px,drawn);
    if(!font){font=LLFontGL::getFontSansSerif();drawn=13.33f;}
    const F32 k=px/drawn;
    if(std::abs(turn)<.0004f)
    {
        const auto grid=LLUI::getScaleFactor();
        x=std::round(x*grid.mV[VX])/grid.mV[VX];y=std::round(y*grid.mV[VY])/grid.mV[VY];turn=0.f;
    }
    const AurexaProfileDraw::Placed at(x,y,turn*RAD_TO_DEG,k,k*squash);
    print(utf8str_to_wstring(words),0,0,color,llceil(width/k)+1,1.f,align,font,true);
}

// Bare colour from the white spot of the sheet.
void Hud::fill(F32 x,F32 y,F32 w,F32 h,const LLColor4& color)
{
    const auto& c=Art::White;
    const LLVector2 spot(c.x+.5f*c.w,c.y+.5f*c.h);
    mArt.weave(1,1,color,[&](F32 a,F32 b){return LLVector2(x+(a-.5f)*w,y+(b-.5f)*h);},[&](F32,F32,const LLVector2&){return spot;});
}

// A strip of the directory's own paper, with an edge and a shadow.
void Hud::paper(F32 x,F32 y,F32 w,F32 h,F32 seen)
{
    if(seen<.01f)return;
    fill(x+1.f,y-2.5f,w+2.f,h+2.f,LLColor4(0.f,0.f,0.f,.30f*seen));
    fill(x,y,w+1.6f,h+1.6f,rgb(0x5a4024)%seen);
    const auto& c=Art::Panel;
    SignaturePiece::paint(mArt,c.x+130,c.y+130,llclamp(ll_round(2.f*w),8,960),llclamp(ll_round(2.f*h),8,420),1,1,LLColor4(1.f,1.f,1.f,seen),
        [&](F32 a,F32 b){return LLVector2(x+(a-.5f)*w,y+(b-.5f)*h);});
}

void Hud::halo(F32 x,F32 y,F32 r,const LLColor4& color,F32 strength,F32 squash)
{
    if(strength>.01f)put(mArt,Art::Halo,Pose{x,y,2.f*r,0.f,1.f,squash},color%llmin(1.f,strength));
}

// Lamps with or without a sign on the glass. They are painted unlit into the
// wood: a dark skin keeps them quiet, the burning one lies over that.
void Hud::bulbs(const Bulb* first,S32 count,F32 seen)
{
    const auto dark=rgb(0x1a0800);
    for(const auto* b=first;b<first+count;++b)
    {
        const F32 r=b->r*(1.f-.05f*b->press),skin=(b->sign?.52f:.74f)*(1.f-unit(b->lit*(b->sign?1.5f:1.8f)));
        if(skin>.01f)put(mArt,Art::Disc,Pose{b->x,b->y,2.f*r*104.f/96.f},dark%(skin*seen));
        if(b->lit>.01f)put(mArt,Art::Lit,Pose{b->x,b->y,2.16f*r},LLColor4(1.f,1.f,1.f,unit(b->lit)*seen));
    }
    {
        const Bright on;
        for(const auto* b=first;b<first+count;++b)halo(b->x,b->y,2.9f*b->r,amber,.55f*unit(b->lit)*seen);
    }
    for(const auto* b=first;b<first+count;++b)if(b->sign)
    {
        // Ink on a burning lamp, light on a dark one.
        const F32 k=unit((b->lit-.12f)/.14f);
        const Pose at{b->x,b->y-.4f,1.24f*b->r};
        if(k>0.f)put(mArt,*b->sign,at,rgb(0x2a1405)%(.94f*k*seen));
        if(k<1.f)put(mArt,*b->sign,at,rgb(0xffe9c8)%(.88f*(1.f-k)*seen));
    }
}

// A strip from a label maker: raised letters on black tape.
void Hud::tape(const LLRect& r,const std::string& words,F32 heat,F32 seen,bool on)
{
    if(r.isEmpty())return;
    const F32 x=.5f*(r.mLeft+r.mRight),y=.5f*(r.mTop+r.mBottom),w=F32(r.getWidth()),h=F32(r.getHeight());
    fill(x+.8f,y-1.6f,w,h,LLColor4(0.f,0.f,0.f,.26f*seen));
    fill(x,y,w,h,AurexaProfileDraw::mix(rgb(0x211a14),red,on?heat:0.f)%seen);
    fill(x,y+.5f*h-.8f,w,1.f,LLColor4(1.f,1.f,1.f,.16f*seen));
    say(words,x,y,w-10.f,12.f*mZoom,cream%(seen*(on?1.f:.45f)),Face::Bold);
}

void Hud::drawBoard()
{
    const F32 w=F32(mWidth);
    put(mArt,Art::Console,Pose{X(836.f),Y(500.5f),u(Art::Console.w*S)},LLColor4::white);
    if(mPower<1.f)
    {
        // Before the current is on, the front and the shelf lie in the dark.
        const auto& c=Art::White;
        const LLVector2 spot(c.x+.5f*c.w,c.y+.5f*c.h);
        const LLColor4 dark=rgb(0x050403)%(.55f*(1.f-mPower));
        for(S32 part=0;part<2;++part)
        {
            const F32 a=part?46.f:42.f,b=part?1626.f:1630.f,c0=part?20.f:42.f,d=part?1654.f:1630.f,top=part?556.f:250.f,low=part?752.f:556.f;
            mArt.weave(1,1,dark,[&](F32 p,F32 q){return LLVector2(X(mixed(mixed(c0,d,p),mixed(a,b,p),q)),Y(mixed(low,top,q)));},[&](F32,F32,const LLVector2&){return spot;});
        }
    }
    // One small lamp for each friend online.
    std::array<Bulb,Bulbs> rail;
    for(S32 i=0;i<Bulbs;++i)rail[i]={X(114.3f+28.55f*i),Y(279.f),u(3.9f*(1.f+.5f*mRailFlash[i])),mRail[i],0.f,nullptr};
    bulbs(rail.data(),Bulbs);
    if(mFolded && mLift.x<Folded+20.f)
    {
        if(mOver[Fold]>.02f){const Bright on;halo(.5f*w,Y(262.f),u(320.f),amber,.16f*mOver[Fold],.10f);}
        return;
    }

    std::array<Bulb,Jacks> lamps;
    for(S32 j=0;j<Jacks;++j)
        lamps[j]=j<Tools?Bulb{X(column(j)),Y(400.f),u(17.2f),mLamp[j].x,llclamp(mPress[j].x,-1.f,2.f),&Art::Tool[j]}:
                         Bulb{X(1407.5f),Y(shelf(j-Tools)),u(7.1f),mLamp[j].x,0.f,nullptr};
    bulbs(lamps.data(),Jacks);
    {
        const Bright on;
        // They light their paper and the shelf, and the line buttons glow.
        for(S32 j=0;j<Tools;++j)
        {
            halo(X(column(j)),Y(606.f),u(22.f),amber,.22f*mLamp[j].x,.9f);
            halo(X(column(j)),Y(328.f),u(26.f),rgb(0xffc46e),.13f*mLamp[j].x,.5f);
        }
        for(S32 l=0;l<3;++l)
        {
            const F32 burn=llmax(unit(mButtonIn[l].x),llmax(mKey[l].x,mWire[l].busy()?.6f:0.f));
            halo(X(104.5f),Y(shelf(l)),u(17.f),shine[l],(.32f*mOver[Line1+l]+.45f*burn)*mPower);
        }
    }
    for(S32 j=0;j<Tools;++j)say(strips[j],X(column(j)),Y(328.5f),u(46.f),u(12.4f),ink);
    for(S32 l=0;l<3;++l)
    {
        const auto& ends=mWire[l].ends();
        const bool full=ends[0]!=idle && ends[1]!=idle;
        const S32 one=ends[0]!=idle?ends[0]:ends[1];
        say(full?nameOf(ends[0])+" + "+nameOf(ends[1]):one!=idle?nameOf(one):llformat("Line %d is free",l+1),
            X(234.f),Y(shelf(l)),u(86.f),u(11.8f),full || one!=idle?ink:faded,full || one!=idle?Face::Bold:Face::Plain);
    }
    for(S32 i=0;i<Rows;++i)
    {
        const bool some=mRows[i].id.notNull();
        const std::string words=some?mRows[i].who:i==0?(canPatch()?"Nobody yet":"Hidden"):"";
        say(words,X(1510.f),Y(shelf(i)),u(66.f),u(12.2f),some?ink:faded,some?Face::Bold:Face::Plain);
    }
    drawDial();
    // The keys stand up while both tools of their line are open.
    for(S32 l=0;l<3;++l)
    {
        const bool up=mKey[l].x>.5f;
        if(mOver[Key1+l]>.02f){const Bright on;halo(X(keyway(l)),Y(668.f),u(24.f),rgb(0xffdcaa),.22f*mOver[Key1+l]);}
        Cut lever=Art::Lever[up?1:0];
        lever.py=1.f-211.f/444.f;
        put(mArt,lever,Pose{X(keyway(l)),Y(667.f),u(212.f*.131f)},LLColor4::white);
    }
}

void Hud::drawDial()
{
    const F32 x=X(300.f),y=Y(638.f),r=u(56.f);
    for(S32 i=0;i<Digits;++i)
    {
        const bool set=mMix[i]!=idle;
        say(std::to_string((i+1)%10),x+r*Art::Holes[i][0],y-r*.565f*Art::Holes[i][1],u(16.f),u(9.6f),
            mOver[Digit1+i]>.4f?red:set?rgb(0x1c1510):faded);
    }
    const auto disc=[&](F32 dx,F32 dy,const LLColor4& tint)
    {
        const F32 c=std::cos(-mWound),s=std::sin(-mWound);
        const auto& w=Art::Wheel;
        SignaturePiece::paint(mArt,w.x,w.y,w.w,w.h,1,1,tint,[&](F32 u,F32 v)
        {
            const F32 a=(2.f*u-1.f)*r,b=(2.f*v-1.f)*r;
            return LLVector2(x+dx+a*c-b*s,y+dy+(a*s+b*c)*.565f);
        });
    };
    disc(u(1.5f),-u(2.5f),LLColor4(0.f,0.f,0.f,.3f));
    disc(0.f,0.f,LLColor4::white);
    if(mOver[DialCard]>.02f){const Bright on;halo(x,y,u(30.f),amber,.28f*mOver[DialCard],.565f);}
    say(mShownFor>0.f && mShown!=idle?std::to_string((mShown+1)%10):"DIAL",x,y,u(28.f),u(mShownFor>0.f?12.f:8.4f),ink);
}

void Hud::drawPhone()
{
    const F32 q=mPhone.x,x=X(1384.f),y=Y(648.f)+u(26.f*q);
    const F32 turn=.10f*q-(mMotion && q>.5f?.012f*std::sin(7.f*mClock):0.f);
    halo(x,Y(690.f),u(76.f),LLColor4(0.f,0.f,0.f,1.f),.62f-.3f*q,.17f);
    const auto path=mPhoneCord.path();
    band(mArt,path,u(5.5f),u(2.f),-u(4.f),LLColor4(0.f,0.f,0.f,.32f));
    braid(mArt,path,Art::Cord[3],u(4.2f),LLColor4::white);
    const Pose at{x,y,u(164.f),turn};
    put(mArt,Art::Phone,at,LLColor4::white);
    const F32 heat=llmax(mOver[Handset],q);
    if(heat>.02f)SignaturePiece::lift(mArt,Art::Phone,at,rgb(0xffe1b4)%(.20f*heat));
}

void Hud::drawCords()
{
    // A plug at rest stands in its hole: only what is above the shelf is seen.
    for(const auto& p:mPlug)if(p.rests())
    {
        const auto h=hole(p);
        const auto& c=Art::Plug[p.line];
        const F32 wide=u(12.6f),tall=wide*c.h/c.w,up=u(3.f*mOver[Plug1+2*p.line+p.side]);
        const F32 low=h.mV[VY]-u(17.5f),bottom=h.mV[VY]-u(31.f)+up,shown=unit((bottom+tall-low)/tall);
        SignaturePiece::paint(mArt,c.x,c.y,c.w,ll_round(c.h*shown),1,1,LLColor4::white,[&](F32 a,F32 b)
        {
            return LLVector2(h.mV[VX]+(a-.5f)*wide,mixed(low,bottom+tall,b));
        });
    }
    for(const auto& p:mPlug)if(!p.rests() && p.cord.out)
    {
        const auto path=p.cord.path();
        band(mArt,path,u(8.f),u(2.f),-u(4.5f),LLColor4(0.f,0.f,0.f,.18f));
        band(mArt,path,u(5.f),u(2.f),-u(4.5f),LLColor4(0.f,0.f,0.f,.32f));
        braid(mArt,path,Art::Cord[p.line],u(5.f),LLColor4::white);
    }
    for(const auto& p:mPlug)if(!p.rests())
    {
        if(p.in)
        {
            put(mArt,Art::Seated[p.line],Pose{p.x,p.y-u(3.4f),u(16.5f)},LLColor4::white);
            put(mArt,Art::Disc,Pose{p.x,p.y-u(6.6f),u(5.6f)},rgb(0x0a0706));
            braid(mArt,p.cord.path(2),Art::Cord[p.line],u(4.6f),LLColor4::white);
        }
        else put(mArt,Art::Plug[p.line],Pose{p.x,p.y,u(13.4f)},LLColor4::white);
    }
    if(mHeld!=idle)
    {
        const S32 over=nearest(mMouseX,mMouseY);
        const Bright on;
        // The jacks it could go to breathe, and the one under it burns.
        for(S32 j=0;j<Jacks;++j)
        {
            if(j==mKeep || (j>=Tools && mRows[j-Tools].id.isNull()))continue;
            const auto at=socket(j);
            halo(at.mV[VX],at.mV[VY]+u(5.f),u(j<Tools?24.f:16.f),amber,j==over?.75f:mMotion?.13f+.07f*std::sin(5.f*mClock+j):.16f);
        }
    }
}

void Hud::drawSigns()
{
    if(mSigns<.01f)return;
    const F32 k=mTop.k;
    const auto hang=[&](const Cut& c,F32 x,F32 y,F32 wide)
    {
        const Pose at{x,y,wide*k};
        SignaturePiece::shadow(mArt,c,at,.55f,4.f*k);
        put(mArt,c,at,LLColor4::white);
        return at;
    };
    if(mTop.plate)
    {
        const auto at=hang(Art::Name,mPlate.x,mPlate.y,206.f);
        SignaturePiece::lift(mArt,Art::Name,at,rgb(0xffe1b4)%(.22f*mOver[Profile]));
    }
    // The place, the hour, the way you face and who is about.
    {
        const auto at=hang(Art::Card,mCard.x,mCard.y,330.f);
        SignaturePiece::lift(mArt,Art::Card,at,rgb(0xffe1b4)%(.14f*mOver[Location]));
        const F32 squash=llmax(.05f,std::abs(std::cos(F_PI*mFlip)));
        const bool fresh=mPlace.standing() && mFlip>=.5f && !mPlace.detail.empty() && mPlace.detail!=mShownPlace;
        std::string top=mShownPlace;
        LLStringUtil::toUpper(top);
        say(top,mCard.x,mCard.y+7.5f*k,218.f*k,15.5f*k,ink,Face::Mono,LLFontGL::HCENTER,0.f,squash);
        constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
        const S32 wind=S32(std::floor(mHeading/(F_PI/4.f)+8.5f))%8;
        std::string low=mTime+"  "+winds[wind];
        if(mPeople>=0)low+="  "+std::to_string(mPeople)+" nearby";
        say(fresh?mPlace.detail:low,mCard.x,mCard.y-10.5f*k,226.f*k,12.f*k,fresh?red:rgb(0x3f301e),Face::Mono,LLFontGL::HCENTER,0.f,squash);
        for(F32 side:{-.4485f,.4476f})
        {
            const Bulb lamp{mCard.x+side*330.f*k,mCard.y,4.f*k,.8f*mPower*(fresh && mMotion?.6f+.4f*std::cos(9.f*mClock):1.f),0.f,nullptr};
            bulbs(&lamp,1);
        }
    }
    {
        hang(Art::Caps,mCaps.x,mCaps.y,262.f);
        std::array<Bulb,5> caps;
        for(S32 i=0;i<5;++i)caps[i]={mCaps.x+capX[i]*262.f*k,mCaps.y,.0605f*262.f*k,i<4?mCap[i].x:0.f,0.f,&Art::Sign[i]};
        // The last cap is the bar's own button and is painted by it, unless a page covers it.
        bulbs(caps.data(),overlayOpen()?5:4);
        if(mUnread>0)
        {
            const F32 x=caps[1].x+13.f*k,y=mCaps.y+13.f*k;
            put(mArt,Art::Disc,Pose{x,y,17.6f*k*104.f/96.f},rgb(0xf6ead0));
            put(mArt,Art::Disc,Pose{x,y,15.2f*k*104.f/96.f},rgb(0xc9302a));
            say(mUnread>99?std::string("99"):std::to_string(mUnread),x,y,14.f*k,10.5f*k,LLColor4::white);
        }
    }
    {
        const auto at=hang(Art::Meter,mMeter.x,mMeter.y,70.f);
        SignaturePiece::lift(mArt,Art::Meter,at,rgb(0xffe1b4)%(.2f*mOver[Level]));
        const F32 tall=70.f*k*Art::Meter.h/Art::Meter.w,a=mixed(-.70f,.72f,llclamp(mNeedle.x,-.03f,1.08f));
        // The needle comes out of the case under the scale.
        const F32 px=mMeter.x,py=mMeter.y-.31f*tall,from=.17f*tall,to=.56f*tall;
        Path needle;
        needle.add(px+std::sin(a)*from,py+std::cos(a)*from);needle.add(px+std::sin(a)*to,py+std::cos(a)*to);needle.finish();
        band(mArt,needle,1.4f*k,0.f,0.f,rgb(0x16110c));
    }
}

// It stands behind the board and comes up from there.
void Hud::drawTicket()
{
    if(mSlip.x<.01f || mSlipNote.kind==Slip::None)return;
    const F32 q=mSlip.x,h=u(204.f),w=h*Art::Ticket.w/Art::Ticket.h;
    const F32 x=llmin(.5f*mWidth+u(401.f),mWidth-u(72.f)),y=Y(250.f)+.5f*h-u(15.f)-(1.f-q)*(h+u(16.f));
    const F32 turn=.035f-.02f*(1.f-q),c=std::cos(turn),s=std::sin(turn),seen=unit(2.f*q);
    const Pose at{x,y,w,turn};
    SignaturePiece::shadow(mArt,Art::Ticket,at,.6f*seen,u(5.f));
    put(mArt,Art::Ticket,at,LLColor4(1.f,1.f,1.f,seen));
    SignaturePiece::lift(mArt,Art::Ticket,at,LLColor4(1.f,.95f,.8f,.10f*mOver[Ticket]*seen));
    // a and b in parts of its height, b downwards.
    const auto on=[&](const std::string& words,F32 a,F32 b,F32 wide,F32 px,const LLColor4& color,Face face)
    {
        say(words,x+(a*c+b*s)*h,y+(a*s-b*c)*h,wide*w,u(px),color%seen,face,LLFontGL::HCENTER,turn);
    };
    on(mSlipNote.head,-.02f,-.372f,.66f,10.5f,cream,Face::Bold);
    on("x",.265f,-.372f,.1f,12.f+2.f*mOver[Dismiss],mOver[Dismiss]>.3f?LLColor4::white:cream,Face::Bold);
    on(mSlipNote.name,0.f,-.19f,.84f,15.f,ink,Face::Bold);
    for(S32 i=0;i<3;++i)on(mSlipNote.text[i],0.f,-.040f+.1335f*i,.86f,11.6f,ink,Face::Mono);
    on(mSlipNote.action,-.04f,.375f,.66f,13.f+.8f*mOver[Ticket],red,Face::Bold);
}

void Hud::drawSheet()
{
    const F32 q=mOpening.x;
    if(q<.01f)return;
    const Sheet shown=mSheet==Sheet::None?mLast:mSheet;
    const F32 seen=unit(1.6f*q),zoom=mZoom,down=mPanelY;
    // It comes up a little as it opens. The words travel with it.
    mZoom*=.96f+.04f*q;mPanelY-=(1.f-q)*46.f*zoom;
    const Pose at{mPanelX,mPanelY,PanelWide*mZoom};
    SignaturePiece::shadow(mArt,Art::Panel,at,.75f*seen,12.f*mZoom);
    put(mArt,Art::Panel,at,LLColor4(1.f,1.f,1.f,seen));
    const F32 z=mZoom,wide=(PaperRight-PaperLeft)*z;
    const auto text=[&](const std::string& words,F32 x,F32 y,F32 width,F32 px,const LLColor4& color,Face face=Face::Bold,LLFontGL::HAlign align=LLFontGL::LEFT)
    {
        say(words,PX(x),PY(y),width*z,px*z,color%seen,face,align);
    };
    const bool change=shown==Sheet::Dial && mChange!=idle;
    text(change?llformat("Number %d opens",(mChange+1)%10):std::string(sheets[S32(shown)]),PaperLeft+18.f,PaperTop+20.f,220.f,17.f,ink,Face::Mono);
    fill(mPanelX+.5f*(PaperLeft+PaperRight)*z,PY(PaperTop+37.f),wide-30.f*z,1.f,brown%(.6f*seen));
    // A line under a row, and the row itself while the pointer is on it.
    const auto rule=[&](F32 x,F32 y,F32 width){fill(PX(x),PY(y),width*z,1.f,brown%(.26f*seen));};
    for(S32 i=Row;i<Count;++i)if(!mBox[i].isEmpty() && mOver[i]>.02f)
    {
        const auto& r=mBox[i];
        fill(.5f*(r.mLeft+r.mRight),.5f*(r.mTop+r.mBottom),F32(r.getWidth()),F32(r.getHeight()),amber%(.20f*mOver[i]*seen));
    }
    const auto cap=[&](F32 x,F32 y,F32 size,F32 lit)
    {
        const Pose p{PX(x),PY(y),size*z};
        SignaturePiece::shadow(mArt,Art::Cap,p,.4f*seen,2.f*z);
        put(mArt,Art::Cap,p,LLColor4(1.f,1.f,1.f,seen));
        if(lit>.01f)
        {
            put(mArt,Art::Lit,Pose{p.x,p.y,.90f*size*z},LLColor4(1.f,1.f,1.f,lit*seen));
            const Bright on;
            halo(p.x,p.y,1.15f*size*z,amber,.35f*lit*seen);
        }
    };
    if(shown==Sheet::Tools || change)
    {
        std::array<F32,15> lit{};
        for(S32 i=0;i<15;++i)
        {
            const auto p=toolRow(i);
            lit[i]=mOver[Row+i];
            for(S32 j=0;j<Tools;++j)if(wheel[j]==i && mOpen[j])lit[i]=1.f;
            cap(p.mV[VX],p.mV[VY],28.f,lit[i]);
        }
        for(S32 i=0;i<15;++i)
        {
            const auto p=toolRow(i);
            const S32 size=ll_round(14.f*z);
            const F32 x=PX(p.mV[VX]),y=PY(p.mV[VY]);
            AeloRPDraw::icon(keys[i].icon,around(x,y,F32(size),F32(size)),(lit[i]>.3f?rgb(0x241004):rgb(0xffe9c8))%seen,1.9f);
            // Its number on the dial stands behind the name.
            const auto number=std::find(mMix.begin(),mMix.end(),i);
            const F32 room=number!=mMix.end()?112.f:132.f;
            text(keys[i].name,p.mV[VX]+20.f,p.mV[VY],room,13.6f,ink);
            if(number!=mMix.end())text(std::to_string((S32(number-mMix.begin())+1)%10),
                p.mV[VX]+27.f+llmin(room,SignaturePiece::measure(keys[i].name,13.6f,Face::Bold)),p.mV[VY],16.f,13.f,red,Face::Mono);
        }
    }
    else if(shown==Sheet::Dial)for(S32 i=0;i<Digits;++i)
    {
        const auto p=digitRow(i);
        const bool set=mMix[i]!=idle;
        rule(p.mV[VX]+118.f,p.mV[VY]+16.f,236.f);
        text(std::to_string((i+1)%10),p.mV[VX],p.mV[VY],24.f,19.f,red,Face::Mono,LLFontGL::HCENTER);
        text(set?keys[mMix[i]].name:"Free",p.mV[VX]+22.f,p.mV[VY],140.f,14.f,set?ink:faded,set?Face::Bold:Face::Plain);
        text(set?"Change":"Choose",p.mV[VX]+232.f,p.mV[VY],60.f,12.f,mOver[Row+i]>.3f?red:brown,Face::Bold,LLFontGL::RIGHT);
    }
    else if(shown==Sheet::Friends)
    {
        if(mFriends.empty())text(canPatch()?"None of your friends are online":"Names are hidden here",.5f*(PaperLeft+PaperRight),20.f,400.f,14.f,brown,Face::Mono,LLFontGL::HCENTER);
        for(S32 i=0;i<friendRows;++i)
        {
            const auto* who=friendAt(i);
            if(!who)break;
            const F32 y=friendRow(i);
            rule(.5f*(PaperLeft+PaperRight),y+15.f,520.f);
            cap(PaperLeft+30.f,y,22.f,chosen(who->id)?1.f:.6f*mOver[Row+i]);
            text(who->who,PaperLeft+50.f,y,160.f,13.6f,ink);
            if(!heardIn(who->id)){text("Not in your voice chat",PaperRight-24.f,y,240.f,12.f,faded,Face::Plain,LLFontGL::RIGHT);continue;}
            const F32 v=mDrag==Row+friendRows+i?mGain:unit(LLVoiceClient::getInstance()->getUserVolume(who->id));
            fill(PX(.5f*(SlideFrom+SlideTo)),PY(y),(SlideTo-SlideFrom)*z,3.f*z,brown%(.55f*seen));
            fill(PX(.5f*(SlideFrom+mixed(SlideFrom,SlideTo,v))),PY(y),(SlideTo-SlideFrom)*v*z,3.f*z,red%seen);
            cap(mixed(SlideFrom,SlideTo,v),y,17.f,mOver[Row+friendRows+i]);
            text("Voice",PaperRight-24.f,y,40.f,12.f,brown,Face::Bold,LLFontGL::RIGHT);
        }
    }
    else if(shown==Sheet::Messages)
    {
        if(mTape.empty())text(mPrivate?"Messages are hidden here":"No messages since you logged in",.5f*(PaperLeft+PaperRight),20.f,440.f,14.f,brown,Face::Mono,LLFontGL::HCENTER);
        for(S32 i=0;i<letterRows;++i)
        {
            const auto* item=letterAt(i);
            if(!item)break;
            const F32 y=letterRow(i);
            rule(.5f*(PaperLeft+PaperRight),y+23.f,525.f);
            text(item->who,PaperLeft+22.f,y-8.f,300.f,14.2f,ink);
            text(item->time,PaperRight-56.f,y-8.f,80.f,12.4f,brown,Face::Mono,LLFontGL::RIGHT);
            text(item->text,PaperLeft+22.f,y+10.f,484.f,12.8f,rgb(0x2f2114),Face::Mono);
            cap(PaperRight-28.f,y,22.f,item->matches(mMark)?1.f:.55f*mOver[Row+letterRows+i]);
        }
    }
    else if(shown==Sheet::Setup)
    {
        constexpr const char* names[]={"Sounds","Moving cords","Buzz when a friend writes","Keep my cords after I log out","Themes & Appearance","Viewer settings"};
        for(S32 i=0;i<setupRows;++i)
        {
            const F32 y=friendRow(i);
            rule(.5f*(PaperLeft+PaperRight),y+15.f,520.f);
            text(names[i],PaperLeft+26.f,y,320.f,14.f,ink);
            if(i>=4){text("Open",PaperRight-26.f,y,60.f,12.f,mOver[Row+i]>.3f?red:brown,Face::Bold,LLFontGL::RIGHT);continue;}
            const bool on=i==0?gSavedSettings.getBOOL("AeloSwitchboardSounds"):i==1?gSavedSettings.getBOOL("AeloSwitchboardMotion"):i==2?mBuzz:mSave;
            text(on?"On":"Off",PaperRight-58.f,y,40.f,12.f,on?ink:faded,Face::Bold,LLFontGL::RIGHT);
            cap(PaperRight-38.f,y,24.f,on?1.f:.4f*mOver[Row+i]);
        }
    }
    for(S32 i=0;i<5;++i)
    {
        const auto& tint=i==2 || i==3?ink:cream;
        const F32 x=PX((.97879f-.5f)*PanelWide-1.f),y=PY((tabY[i]-.5f)*PanelTall);
        if(shown==Sheet(i+1) || mOver[Tab1+i]>.02f)
        {
            const Bright on;
            halo(x,y,30.f*z,amber,seen*(shown==Sheet(i+1)?.42f:.3f*mOver[Tab1+i]),1.2f);
        }
        say(sheets[i+1],x,y,45.f*z,10.8f*z,tint%seen,Face::Bold,LLFontGL::HCENTER,-F_PI_BY_TWO);
    }
    if(mSheet!=Sheet::None)
    {
        const auto mark=[&](S32 id,Icon icon,F32 size)
        {
            if(mBox[id].isEmpty())return;
            const auto& r=mBox[id];
            const S32 d=ll_round(size*z);
            AeloRPDraw::icon(icon,centered(r.getCenterX(),r.getCenterY(),d,d),(mOver[id]>.3f?red:ink)%seen,2.f);
        };
        mark(Close,Icon::Close,14.f);mark(Back,Icon::Back,15.f);mark(Forward,Icon::Forward,15.f);
        if(change)tape(mBox[Extra1],"Leave it free",mOver[Extra1],seen);
        else if(shown==Sheet::Messages){tape(mBox[Extra1],"All chats",mOver[Extra1],seen);tape(mBox[Extra2],"Notifications",mOver[Extra2],seen);}
        else if(shown==Sheet::Friends)
        {
            const bool any=!mChosen.empty();
            tape(mBox[Extra1],mChosen.size()>1?llformat("Group chat (%d)",S32(mChosen.size())):std::string("Start chat"),mOver[Extra1],seen,any);
            tape(mBox[Extra2],"Volume mixer",mOver[Extra2],seen);
        }
    }
    mZoom=zoom;mPanelY=down;
}

// One line of typing on a strip of paper: what just happened, or what the lamp
// under the pointer does.
void Hud::drawHint()
{
    const F32 left=F32(mHintEnd-mNow);
    const bool told=left>0.f && !mHint.empty();
    const char* about=mNote.id>=Lamp && mNote.id<=Lamp8?SignatureRest::about(labels[mNote.id]):nullptr;
    const F32 seen=told?unit(left/.35f):about?mNote.show:0.f;
    if(seen<.01f)return;
    const std::string words=told?mHint:std::string(about);
    const F32 px=12.6f,wide=llmin(mWidth-30.f,SignaturePiece::measure(words,px,Face::Mono)+28.f);
    const F32 y=overlayOpen()?18.f:llmax(18.f,Y(240.f)+(mSeated?64.f:22.f));
    paper(.5f*mWidth,y,wide,24.f,seen);
    say(words,.5f*mWidth,y,wide-16.f,px,ink%seen,Face::Mono);
}

void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    if(box.isEmpty())return;
    const F32 k=mTop.k;
    const Bulb cap{mCaps.x+capX[4]*262.f*k,mCaps.y,.0605f*262.f*k,(down?1.f:over?.75f:0.f)*mPower,down?1.f:0.f,&Art::Sign[4]};
    bulbs(&cap,1);
}

// The full list lies on dark bakelite inside the directory's walnut frame.
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    constexpr F32 k=.36f,edge=27.f;
    const F32 x=.5f*(box.mLeft+box.mRight),y=.5f*(box.mTop+box.mBottom),w=F32(box.getWidth()),h=F32(box.getHeight());
    const auto& c=Art::Panel;
    for(S32 i=3;i>0;--i)fill(x+2.f,y-6.f,w+2.f*edge+4.f*i,h+2.f*edge+4.f*i,LLColor4(0.f,0.f,0.f,.12f));
    SignaturePiece::frame(mArt,c,box.mLeft-edge,box.mTop+edge,box.mRight+edge,box.mBottom-edge,
        std::array<S32,4>{0,110,1080,1192},std::array<S32,4>{0,110,550,c.h},k,LLColor4::white);
    fill(x,y,w+2.f,h+2.f,rgb(0x15110d));
    fill(x,box.mTop-22.f,w,44.f,rgb(0x1f1913));
    const F32 span=llmin(w-70.f,SignaturePiece::measure(title,14.f,Face::Mono)+34.f);
    paper(box.mLeft+16.f+.5f*span,box.mTop-23.f,span,24.f,1.f);
    say(title,box.mLeft+16.f+.5f*span,box.mTop-23.f,span-14.f,14.f,ink,Face::Mono);
}

void Hud::draw()
{
    if(mWidth<1)return;
    drawTicket();
    drawBoard();
    if(!mFolded || mLift.x>Folded+20.f){drawPhone();drawCords();}
    drawSigns();
    drawSheet();
    drawHint();
    // Whoever walks through it with the keyboard sees where they are.
    if(mTabbed)for(S32 i=0;i<Count;++i)if(!mBox[i].isEmpty() && mButton[i]->hasFocus() && mDrag==idle && gFocusMgr.getKeyboardFocus()==mButton[i])
    {
        const auto& r=mBox[i];
        fill(.5f*(r.mLeft+r.mRight),r.mBottom+1.f,llmax(8.f,r.getWidth()-12.f),2.f,shine[0]%.9f);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    LLPanel::draw();
}
} // namespace Switchboard
