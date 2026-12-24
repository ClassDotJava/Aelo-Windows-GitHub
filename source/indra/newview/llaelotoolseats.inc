// SPDX-License-Identifier: LGPL-2.1-only
// Where a tool you drop on a Signature HUD lives. Each HUD is one painting, so
// a dropped tool becomes one more thing of that painting, cut from the same
// sheet as the rest of it: a paper lantern on its string, a framed picture on
// its chain, a card dealt into the hand. Every HUD answers two questions here:
// where its artwork has room (toolSeats, in the order tools fill it) and what
// one seat looks like (drawToolSeat: a tool, the empty seat while customizing,
// or the tool in the hand). The arrival is timed from face.age by the rules in
// llaelotoolstrippolicy.h. llaelotoolstrip.inc does the rest.
namespace AeloSeatDraw
{
// The empty seat's mark: two short bars.
inline void plus(S32 x,S32 y,S32 arm,const LLColor4& color)
{
    gl_rect_2d(LLRect(x-arm,y+1,x+arm,y-1),color);
    gl_rect_2d(LLRect(x-1,y+arm,x+1,y-arm),color);
}
// Seats first one side of a middle, then the other, working outwards.
inline void outward(std::vector<LLRect>& seats,const std::vector<LLRect>& first,const std::vector<LLRect>& second,S32 places)
{
    for(size_t i=0;S32(seats.size())<places && (i<first.size() || i<second.size());++i)
    {
        if(i<first.size())seats.push_back(first[i]);
        if(i<second.size() && S32(seats.size())<places)seats.push_back(second[i]);
    }
}
}

namespace Papercraft
{
// Paper lanterns on strings of their own, hung from the top either side of
// the place plaque at two heights. Talk and alerts are the same two lanterns.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mBoxes[Talk].isEmpty() || mBoxes[Search].isEmpty())return;
    constexpr S32 lw=30,lh=46,step=21;
    const S32 top=mHeight-9;
    const auto side=[&](S32 from,S32 to,bool outwardLeft)
    {
        std::vector<LLRect> row;
        for(S32 k=0;from+lw+k*step<=to && k<S32(AeloToolStrip::kMost);++k)
        {
            const S32 x=outwardLeft?to-lw/2-k*step:from+lw/2+k*step;
            row.push_back(centered(x,top-(k%2?22:0)-lh/2,lw,lh));
        }
        return row;
    };
    const auto right=side(mBoxes[Sky].mRight+12,mBoxes[Alerts].mLeft-10,false);
    const auto left=side(mBoxes[Talk].mRight+10,mBoxes[Search].mLeft-12,true);
    AeloSeatDraw::outward(seats,right,left,places);
    // A narrow window has no room beside the plaque: a row under it then.
    const S32 under=mHeight-(mStacked?112:92);
    for(S32 k=0;S32(seats.size())<places;++k)
    {
        const S32 x=mWidth/2+((k%2)?-1:1)*((k+1)/2)*(lw+6);
        if(x-lw/2<6 || x+lw/2>mWidth-6)break;
        seats.push_back(centered(x,under-lh/2,lw,lh));
    }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,Icon glyph,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    const S32 w=seat.getWidth(),h=seat.getHeight(),x=seat.getCenterX();
    const F32 seed=1.7f*F32(face.rank),turn=face.rank%2?1.f:-1.f;
    // It comes down on its string, swings itself out and takes light.
    const F32 come=arrived(face,.5f);
    const F32 lean=(mMotion && !face.carried?.05f*std::sin(2.2f*mClock+seed):0.f)+.55f*swing(face,3.f,1.7f)+turn*.09f*face.heat;
    const S32 cx=x+rr(.5f*h*std::sin(lean)),cy=seat.getCenterY()+rr((1.f-come)*F32(h+24))-(mMotion?rr(2.f*face.heat):0);
    const F32 seen=face.held?.28f:face.open?(face.target?.95f:.5f):1.f;
    const S32 tie=face.carried?seat.mTop+7:mHeight;
    gl_line_2d(x,tie,cx,cy+h/2-2,ink%seen);
    gl_line_2d(x+1,tie,cx+1,cy+h/2-2,gold%seen);
    const bool lit=face.target || face.heat>.45f || (arriving(face) && face.age>.4f && face.age<1.9f);
    if(mMotion && !face.held)
    {
        // A candle inside, never quite still. It flares as the lantern is hung.
        const F32 flame=.74f+.16f*std::sin(mClock*5.3f+seed)+.10f*std::sin(mClock*11.7f+2.f*seed);
        SignatureRest::glow(F32(cx),F32(cy),w*1.3f,h*.82f,
            (lit?rgb(0xff8a3c):rgb(0x7fb2ff))%(seen*come*(flame*(lit?.52f:.22f)+.2f*face.heat+.3f*ringing(face,1.1f))));
    }
    cut(lamps[lit?1:0],centered(cx,cy,w,h),seen,lean);
    const S32 ix=cx-rr(lean*h*.08f),iy=cy+h/12,size=llclamp(w*45/100,12,20)-(face.down?1:0);
    if(face.heat>.01f && !face.held)dot(F32(ix),F32(iy),F32(w)*.55f,gold%(.2f*face.heat));
    if(face.open)AeloSeatDraw::plus(ix,iy,size/3,cream%seen);
    else AeloRPDraw::icon(glyph,centered(ix,iy,size,size),cream%seen);
    if(face.heat>.15f && !face.open && !face.held)art(spark,F32(cx)+w*.38f,F32(cy)+h*.27f,12.f*face.heat,lean);
    // Blossom shaken loose by the swing.
    if(arriving(face) && face.age<1.6f)
        for(S32 i=0;i<4;++i)
        {
            const F32 t=face.age-.12f*F32(i);
            if(t<=0.f)continue;
            art(petal,F32(x)+(F32(i)-1.5f)*11.f+9.f*std::sin(3.1f*t+F32(i)),F32(seat.mBottom)-34.f*t-12.f*t*t,
                9.f,2.4f*t+F32(i),unit(1.5f-t)*.9f);
        }
}
}

namespace Ghostlight
{
// Spirit lanterns adrift on the stream either side of the camera deck: the
// brass cage and glass the tools page already lights, with the tool inside.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mQuiet || mSight || mW<430)return;
    constexpr S32 lw=34,lh=51,step=42;
    const S32 cx=mW/2,reach=llmin(127,(mW-18)*127/404)*3/2+34;
    std::vector<LLRect> right,left;
    for(S32 row=0;row<2;++row)
        for(S32 k=0;k<5 && cx+reach+k*step+lw/2<=mW-8;++k)
        {
            // They ride a little higher as they drift out, like the stream under them.
            const S32 y=44+row*58+k*5;
            right.push_back(centered(cx+reach+k*step,y,lw,lh));
            left.push_back(centered(cx-reach-k*step,y,lw,lh));
        }
    AeloSeatDraw::outward(seats,right,left,places);
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon glyph,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    const F32 seed=2.3f*F32(face.rank);
    const bool afloat=mMotion && !face.carried;
    const S32 w=seat.getWidth(),h=seat.getHeight();
    const S32 x=seat.getCenterX()+(afloat?ll_round(2.f*std::sin(.7f*mTime+seed)):0);
    const S32 y=seat.getCenterY()+(afloat?ll_round(3.f*std::sin(1.1f*mTime+seed)):0)+ll_round(3.f*face.heat);
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.42f):1.f;
    // A wisp comes down into the cage, and the lantern takes its light.
    const F32 come=arrived(face,.6f),flare=ringing(face,1.4f);
    const LLRect lamp=centered(x,y,w,h);
    mAtlas.draw(lamp,0,0,400,600,seen);
    const F32 glow=face.open?(face.target?.55f:.12f):(.5f+.3f*face.heat)*come+.5f*flare;
    light(x,y,ll_round(F32(w)*(1.6f+.6f*flare+.25f*face.heat)),glow*seen);
    if(come<1.f)flame(F32(x),F32(y)+(1.f-come)*72.f,F32(w)*.7f,1.f,seed,.3f*(1.f-come));
    const S32 size=llclamp(w*46/100,12,18)-(face.down?1:0);
    if(face.open)AeloSeatDraw::plus(x,y-3,size/3,fade(ivory,seen));
    else AeloRPDraw::icon(glyph,centered(x,y-3,size,size),fade(face.heat>.4f || face.target?ivory:mint,seen*come));
    mAtlas.draw(lamp,400,0,400,600,seen);
    if(flare>0.f)sparkle(x+w/3,y+h/3,ll_round(24.f*flare),flare);
    else if(face.heat>.2f && !face.open && !face.held)sparkle(x+w/3,y+h/3,ll_round(14.f*face.heat),face.heat);
}
}

namespace Graffiti
{
// Slap stickers along the wall, clear of the walk pad in the
// middle: cut out with a white edge like the crew, each in one
// of the paint colours and each a little crooked.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mCar[0].isEmpty() || mW<360)return;
    constexpr S32 d=38,step=43;
    const S32 cx=mW/2,y=llmax(mCar[0].mTop,mCar[1].mTop)+(mCompact?60:5);
    const S32 reach=mCompact?mW/2-8:llmax(mCar[1].mRight-cx,cx-mCar[0].mLeft)-10;
    std::vector<LLRect> right,left;
    for(S32 k=0;k<S32(AeloToolStrip::kMost) && 100+d+k*step<=reach;++k)
    {
        const S32 lift=(k%2)*5;
        right.push_back(centered(cx+100+d/2+k*step,y+lift,d,d));
        left.push_back(centered(cx-100-d/2-k*step,y+lift,d,d));
    }
    AeloSeatDraw::outward(seats,right,left,places);
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon glyph,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    static constexpr U32 paints[]={0xd9ff1b,0xff267b,0x35e6ff,0xff9d2e,0xc79bff};
    const auto paint=rgb(paints[face.rank%5]);
    const S32 d=seat.getWidth(),h=d/2;
    const F32 x=F32(seat.getCenterX()),y=F32(seat.getCenterY())+2.f*face.heat;
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.45f):1.f;
    const F32 tilt=(face.rank%2?1.f:-1.f)*(6.f+3.f*F32(face.rank%3))*(1.f-.7f*face.heat)+
        (face.carried && mMotion?7.f*std::sin(mClock*6.f):0.f);
    // Sprayed first: a cloud of its paint and a few runs down the car. Then the sticker is slapped on.
    F32 size=1.f;
    if(arriving(face))
    {
        const F32 cloud=ringing(face,1.8f),wide=F32(d)*(.6f+ease(face.age/.3f));
        SignatureRest::glow(x,y,wide,wide,paint%(.6f*cloud));
        for(S32 i=0;i<3;++i)
        {
            const S32 dx=ll_round(x)+(i-1)*d/4+((i*7+face.rank*3)%5-2);
            const S32 run=ll_round((14.f+9.f*F32((i+face.rank)%3))*ease((face.age-.15f*F32(i))/1.1f));
            if(run>0)gl_rect_2d(LLRect(dx-1,ll_round(y)-h+3,dx+1,ll_round(y)-h+3-run),paint%unit(cloud*1.7f));
        }
        const F32 slap=face.age-.22f;
        size=slap<0.f?0.f:slap<.1f?1.9f-9.8f*slap:slap<.3f?.92f+.08f*ease((slap-.1f)/.2f):1.f;
    }
    if(size<=0.f)return;
    const AurexaProfileDraw::Placed placed(x,y,tilt,size,size);
    const auto fill=face.open?black:paint;
    AurexaProfileDraw::rounded(LLRect(-h+2,h-4,h+2,-h-4),F32(d)*.3f,black%(.42f*seen),black%(.42f*seen));
    AurexaProfileDraw::rounded(LLRect(-h,h,h,-h),F32(d)*.3f,milk%seen,milk%seen);
    AurexaProfileDraw::rounded(LLRect(-h+3,h-3,h-3,-h+3),F32(d)*.24f,black%seen,black%seen);
    AurexaProfileDraw::rounded(LLRect(-h+5,h-5,h-5,-h+5),F32(d)*.19f,fill%seen,fill%seen);
    // A lick of gloss, as on the printed ones.
    gl_rect_2d(LLRect(-h+9,h-8,-h+17,h-10),milk%(.75f*seen));
    const S32 mark=d*44/100-(face.down?1:0);
    if(face.open)AeloSeatDraw::plus(0,0,mark/3,(face.target?paint:milk)%seen);
    else AeloRPDraw::icon(glyph,centered(0,-1,mark,mark),black%seen);
}
}

namespace Switchboard
{
// Lamp caps along the top of the case, either side of its middle. Each new one
// is wired up: it flashes, and its light runs along the wood.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    mSeated=places>0 && !overlayOpen();
    if(overlayOpen() || mWidth<360)return;
    const S32 size=llclamp(ll_round(38.f*mK),30,38),step=size+4;
    const S32 cx=mWidth/2,y=ll_round(Y(240.f))+size/2-3;
    // The ticket comes up on the right.
    const S32 rightEnd=ll_round(u(322.f)),leftEnd=ll_round(u(396.f));
    std::vector<LLRect> right,left;
    for(S32 k=0;k<S32(AeloToolStrip::kMost);++k)
    {
        if(k*step+size/2<=rightEnd)right.push_back(centered(cx+k*step,y,size,size));
        if((k+1)*step+size/2<=leftEnd)left.push_back(centered(cx-(k+1)*step,y,size,size));
    }
    AeloSeatDraw::outward(seats,right,left,places);
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon glyph,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    const F32 d=F32(seat.getWidth()),x=.5f*(seat.mLeft+seat.mRight);
    const F32 seen=face.held?.25f:face.open?(face.target?.92f:.45f):1.f;
    // It comes down onto the case, seats itself and burns for a moment.
    const F32 t=arriving(face)?face.age:9.f,drop=t<.24f?1.f-ease(t/.24f):0.f;
    const F32 y=.5f*(seat.mTop+seat.mBottom)+26.f*drop-(face.down?1.f:0.f)+(face.carried?0.f:1.5f*face.heat);
    const F32 lit=face.open?(face.target?.8f:0.f):unit(llmax(.75f*face.heat,t>=.24f && t<2.4f?1.f-(t-.24f)/2.16f:0.f)+(face.down?.4f:0.f));
    const Pose at{x,y,d};
    SignaturePiece::shadow(mArt,Art::Cap,at,.6f*seen,3.f);
    SignaturePiece::put(mArt,Art::Cap,at,LLColor4(1.f,1.f,1.f,seen));
    const Bulb lamp{x,y,.415f*d,lit,0.f,nullptr};
    bulbs(&lamp,1,seen);
    if(t>=.24f && t<1.1f && !face.carried)
    {
        const F32 run=(t-.24f)/.86f;
        const Bright on;
        for(F32 way:{-1.f,1.f})halo(x+way*run*90.f*mK,Y(262.f),u(26.f),amber,.8f*(1.f-run),.4f);
    }
    const S32 mark=ll_round(.44f*d);
    const auto tint=(lit>.3f?rgb(0x241004):rgb(0xffe9c8))%seen;
    if(face.open)AeloSeatDraw::plus(ll_round(x),ll_round(y),mark/3,tint);
    else AeloRPDraw::icon(glyph,centered(ll_round(x),ll_round(y),mark,mark),tint,2.f);
}
}

namespace Typeset
{
// A type case under the INDEX: a grid of compartments, each tool one sort (a
// block of type) with its number. The case belongs to the index sheet and
// slides off the page with it.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    mCase=0;
    if(overlayOpen() || mFold || mIndex.isEmpty() || places<=0)return;
    const S32 width=mIndex.getWidth(),top=mIndex.mBottom;
    const S32 room=top-(mFloor+mRise+16)-(mW<650?150:0);
    // The largest sorts that still give every tool a compartment.
    S32 size=30;
    for(S32 c=46;c>=30;c-=2)
        if((width/c)*(room/c)>=places){size=c;break;}
    const S32 across=width/size,down=room/size;
    if(across<1 || down<1)return;
    const S32 cell=width/across,slide=slid(Chat).mX;
    for(S32 i=0;i<places && i<across*down;++i)
    {
        const S32 x=slide+(i%across)*cell,y=top-(i/across)*cell;
        seats.push_back(LLRect(x,y,x+cell,y-cell));
    }
    mCase=((S32(seats.size())+across-1)/across)*cell;
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon glyph,const AeloToolSeat::Face& face)
{
    using namespace AeloToolSeat;
    const S32 d=seat.getWidth();
    LLRect r=seat;
    // In the hand it is a loose sort with the weight of card.
    if(face.carried)sheet(r);
    const F32 seen=face.held?.25f:1.f;
    const F32 t=arriving(face)?face.age:9.f;
    // The sort is dropped into its compartment and the press kisses it once.
    const bool kiss=t>=.26f && t<.38f;
    const bool reverse=!face.open && (face.heat>.43f || face.down || kiss);
    r.translate(0,ll_round((1.f-ease(t/.26f))*F32(d)*.7f));
    const LLColor4 paper=reverse?ink:stock,mark=reverse?stock:ink;
    if(face.open)
    {
        gl_rect_2d(r,stock%(face.target?.92f:.5f));
        if(face.target)gl_rect_2d(LLRect(r.mLeft,r.mBottom+3,r.mRight,r.mBottom),flame);
    }
    else gl_rect_2d(r,paper%seen);
    // The dividers of the case.
    gl_line_2d(r.mLeft,r.mTop,r.mRight,r.mTop,mark%(.35f*seen));
    gl_line_2d(r.mRight-1,r.mTop,r.mRight-1,r.mBottom,mark%(.35f*seen));
    const S32 cx=r.getCenterX(),cy=r.getCenterY()-(d>=40?3:0);
    const S32 size=llclamp(d*42/100,12,20);
    if(d>=40 && !face.carried)
    {
        const S32 n=face.rank+6;
        mono((n<10?"0":"")+std::to_string(n),r.mLeft+4,r.mTop-8,22,mark%(.7f*seen*(face.open?.6f:1.f)));
    }
    if(face.open){AeloSeatDraw::plus(cx,cy,size/3,(face.target?flame:ink)%.9f);return;}
    // Two plates: the flame one slides into register under the black.
    const F32 off=t<1.1f?(1.f-ease((t-.26f)/.7f))*7.f:0.f;
    if(off>.4f && t>=.26f)
        AeloRPDraw::icon(glyph,centered(cx+ll_round(off),cy-ll_round(off*.5f),size,size),flame%.85f);
    if(t>=.26f || face.carried)AeloRPDraw::icon(glyph,centered(cx,cy,size,size),mark%seen);
    const F32 bar=unit(face.heat+(t<1.1f?1.f-t/1.1f:0.f));
    if(bar>.02f)gl_rect_2d(LLRect(r.mLeft,r.mBottom+2,r.mLeft+ll_round(F32(d)*bar),r.mBottom),flame);
}
}

namespace Drift
{
// Small film cards of their own, leaning like the stack. They stand in a row
// on the line the tab bar stands on, and above it when the window is narrow.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mH<360)return;
    constexpr S32 cw=40,ch=50,step=37;
    // Clear of the tab bar at its widest, so nothing shifts as it opens.
    static constexpr S32 widths[]={96,66,78,70,64,68,68,66};
    S32 tabs=0,full=edge+5;
    while(tabs<8 && full+widths[tabs]<mW-edge-134)full+=widths[tabs++]+2;
    const S32 beside=full+6+124+14;
    const S32 above=llmax(mW/2+108,llmin(shelfEnd()+264,mW-edge-4-3*step));
    for(S32 row=0;row<4 && S32(seats.size())<places;++row)
        for(S32 k=0;S32(seats.size())<places;++k)
        {
            const S32 right=mW-edge-4-k*step,bottom=row?shelfFoot+(row-1)*(ch+8):edge;
            if(right-cw<(row?above:beside))break;
            seats.push_back(LLRect(right-cw,bottom+ch,right,bottom));
        }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const S32 w=seat.getWidth(),h=seat.getHeight();
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // Dealt in from the side: a little past its mark, then still.
    const F32 in=ease(t/.42f),past=t<.8f?std::sin(unit(t/.8f)*F_PI)*(1.f-unit(t/.8f)):0.f;
    const F32 lift=face.carried?0.f:face.heat;
    const F32 lean=face.carried?-9.f+(mMoving?3.f*std::sin(mClock*5.f):0.f):
        (-3.4f*(1.f-.8f*lift)-14.f*(1.f-in)+6.f*past)*mTilt/16.f;
    const F32 size=1.f+.07f*lift;
    const F32 a=(face.held?.25f:face.open?(face.target?.95f:.5f):1.f)*unit(in*1.6f);
    const Placed pose(F32(seat.getCenterX())+(1.f-in)*70.f,F32(seat.getCenterY())+6.f*lift-(face.down?1.f:0.f),
        lean,size,size,w*.5f,h*.5f);
    const LLRect card(0,h,w,0),art(3,h-3,w-3,15);
    if(!face.open)shadow(card,7.f,.85f*a);
    fill(card,7.f,paper%(face.open?.6f*a:a));
    if(face.open)
    {
        fill(art,5.f,rule%a);
        AeloSeatDraw::plus(w/2,(h+12)/2,5,(face.target?blue:grey)%a);
        return;
    }
    fill(art,5.f,(face.heat>.4f || face.carried?blue:ink)%a);
    glyph(mark,art,paper%a,llclamp(w*42/100,12,18));
    if(!face.carried)text(number(face.rank+21),4,8,w-8,grey%a,8.f,Face::Mono);
    // Its film runs once as it lands.
    const S32 run=t>.42f && t<2.f?ll_round(F32(w-10)*unit((t-.42f)/1.3f)):0;
    if(run>1)gl_rect_2d(LLRect(5,20,5+run,18),blue%(a*unit((2.f-t)*3.f)));
}
}

namespace Chroma
{
// More drops of the same smoked glass, budded off the launcher. They sit on
// rings round its open side and fold away into the core with the rest.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mBloom<.06f || mD<32.f || mW<300 || mH<250)return;
    const F32 cx=F32(llclamp(mW/62,8,26))+1.64f*mD,cy=mBead[Drop].y;
    const S32 d=llclamp(ll_round(mD*.5f),26,46);
    for(S32 ring=0;ring<3 && S32(seats.size())<places;++ring)
    {
        const F32 r=2.02f*mD+F32(d)*.5f+F32(ring*(d+7)),step=F32(d+7)/r;
        for(S32 k=0;S32(seats.size())<places;++k)
        {
            // Straight out first, then one above and one below.
            const F32 a=F32((k+1)/2)*step*(k%2?1.f:-1.f);
            if(std::abs(a)>1.15f)break;
            const auto seat=centered(ll_round(cx+r*std::cos(a)),ll_round(cy+r*std::sin(a)),d,d);
            if(seat.mRight<=mW-8 && seat.mBottom>=68 && seat.mTop<=mH-56)seats.push_back(seat);
        }
    }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // It buds off the core, wobbles like jelly and settles. The colour it
    // carried out drains away, and comes back while you point at it.
    const F32 fly=face.carried?1.f:SignatureRest::ease((mBloom-.2f)/.7f)*SignatureRest::ease(t/.5f);
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.42f):1.f;
    Liquid body;
    body.jelly.at=mAnimate && t<1.3f?.15f*std::sin(t*16.f)*(1.f-t/1.3f):0.f;
    body.slosh.at=mAnimate && t<1.8f?.5f*std::sin(t*9.f)*(1.f-t/1.8f):0.f;
    body.level.at=face.open?(face.target?.5f:0.f):
        SignatureRest::unit(face.heat+(t<1.8f?1.f-t/1.8f:0.f)+(face.carried?1.f:0.f));
    const F32 d=F32(seat.getWidth());
    Bead b;
    b.x=SignatureRest::blend(mBead[Drop].x,F32(seat.getCenterX()),fly);
    b.y=SignatureRest::blend(mBead[Drop].y,F32(seat.getCenterY()),fly)+
        (mAnimate && !face.carried?std::sin(mTime*1.9f+1.28f*F32(face.rank+7))*.011f*d:0.f);
    b.diameter=d*(.35f+.65f*fly)*(1.f+.07f*face.heat)-(face.down?2.f:0.f);
    b.opacity=seen*SignatureRest::unit(fly*3.f);
    material(b,white,face.heat,.82f*F32(face.rank+7),true,&body);
    const S32 x=ll_round(b.x),y=ll_round(b.y),size=ll_round(b.diameter*.48f);
    if(face.open)AeloSeatDraw::plus(x,y,size/3,white%b.opacity);
    else AeloRPDraw::icon(mark,centered(x,y,size,size),white%b.opacity);
}
}

namespace Frequency
{
// More pads of the same smoked glass, in the honeycomb of the pad bank. They
// stand on the rack, every other row half a cell along, one hue each.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(overlayOpen() || mRack.isEmpty())return;
    constexpr S32 cw=38,ch=40,pitch=cw+2;
    const S32 across=llmax(2,(mRack.getWidth()-cw/2-2)/pitch);
    const S32 top=mH-headerHeight(mW,mH)-8;
    for(S32 i=0;i<places;++i)
    {
        const S32 row=i/across,col=i%across;
        const S32 x=mRack.mRight-cw/2-2-col*pitch-(row%2?pitch/2:0);
        const S32 y=mRack.mTop+10+ch/2+row*(ch*3/4+3);
        if(y+ch/2>top)break;
        seats.push_back(centered(x,y,cw,ch));
    }
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const LLColor4 tone=hue(F32(face.rank)*.8f+2.f);
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // Struck like a pad: it lights, a ring runs out, and it settles to smoked glass.
    const F32 fade=llmax(0.f,1.f-t/1.2f),hit=fade*fade;
    const F32 grown=face.carried?1.f:AeloToolSeat::ease(t/.22f);
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.4f):1.f;
    const F32 on=llclamp(.20f+.36f*face.heat+.8f*hit+(face.target || face.carried?.4f:0.f),0.f,1.f);
    const F32 cx=F32(seat.getCenterX()),cy=F32(seat.getCenterY())-(face.down?1.f:0.f);
    const F32 rx=.5f*seat.getWidth()*(1.04f-.05f*hit)*grown,ry=.5f*seat.getHeight()*(1.135f-.05f*hit)*grown;
    sheet(36,3,true,[&](F32 u,F32 v)
    {
        // The pad bank's hexagon with soft corners, standing on its point.
        const F32 a=u*F_TWO_PI,f=std::fmod(a+F_PI/6.f,F_PI/3.f)-F_PI/6.f,sharp=std::cos(F_PI/6.f)/std::cos(F_PI/6.f-std::abs(f));
        const F32 q=llmin(.955f,sharp)*v;
        return LLVector2(cx+rx*1.1547f*q*std::sin(a),cy+ry*q*std::cos(a));
    },face.open?silver:tone,on,seen);
    if(hit>.04f && mMotion)
        ring(cx,cy,.5f*seat.getWidth()*(1.9f-hit),1.6f,40,0.f,F_TWO_PI,[](F32){return 0.f;},
             [&](F32){return mix(tone,LLColor4::white,.4f)%(hit*.8f);});
    const S32 size=llclamp(seat.getWidth()*46/100,12,20);
    if(face.open)AeloSeatDraw::plus(ll_round(cx),ll_round(cy),size/3,mix(tone,LLColor4::white,.6f)%seen);
    else glyphAt(mark,ll_round(cx),ll_round(cy),size,mix(mix(tone,LLColor4::white,.72f),LLColor4::white,on)%(seen*grown));
}
}

namespace Mono
{
// Round keys of the same black glass as the place and balance pills, in the
// row between them along the top of the picture.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mQuiet || mBox[Region].isEmpty() || mStage.isEmpty())return;
    constexpr S32 d=40,step=46;
    // Measured from the place pill at its widest, so a long name moves nothing.
    const S32 from=mBox[Region].mLeft+llmin(264,mStage.getWidth()/2-20)+12;
    const S32 to=(mBox[Money].isEmpty()?mStage.mRight-62:mBox[Money].mLeft)-12;
    const S32 y=mBox[Region].getCenterY();
    for(S32 row=0;row<2 && S32(seats.size())<places;++row)
        for(S32 k=0;S32(seats.size())<places && from+k*step+d<=to;++k)
            seats.push_back(centered(from+k*step+d/2,y-row*step,d,d));
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // The shutter: the key opens like an iris, with one flash of white.
    const F32 wide=face.carried?1.f:AeloToolSeat::ease(t/.3f),flash=t<.7f?1.f-t/.7f:0.f;
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.45f):1.f;
    const S32 x=seat.getCenterX(),y=seat.getCenterY();
    const F32 d=F32(seat.getWidth())*(.55f+.45f*wide)-(face.down?2.f:0.f);
    const LLRect r=centered(x,y,ll_round(d),ll_round(d));
    if(!face.open)lift(r,d*.5f,seen);
    rounded(r,d*.5f,mix(mSurface,white,.17f)%seen,mix(mBase,white,.07f)%seen);
    LLRect inner=r;inner.stretch(-1);
    rounded(inner,d*.5f-1.f,mSurface%(.98f*seen),mBase%(.99f*seen));
    dot(x,y,d-2.f,white%((.10f*face.heat+.5f*flash*flash)*seen));
    const F32 size=d*.44f+1.2f*face.heat;
    if(face.open)AeloSeatDraw::plus(x,y,ll_round(size/3.f),(face.target?white:ash)%seen);
    else glyph(mark,x,y,size,mix(ash,white,llmax(face.heat,flash))%(seen*wide));
}
}

namespace Rift
{
// Where star number rank of the second constellation stands. It leaves the
// star map and runs along the bottom towards the middle, in two tiers if it must.
inline bool toolStar(S32 w,S32 dialX,S32 dialR,S32 rank,S32& x,S32& y)
{
    static constexpr S32 rises[]={30,52,24,46,34,56};
    constexpr S32 step=46;
    const S32 from=dialX-dialR-38,most=(from-(w/2+118))/step;
    if(most<1 || rank<0 || rank>=2*most)return false;
    const S32 tier=rank/most,col=rank%most;
    x=from-col*step-(tier?step/2:0);
    y=rises[(col+tier*2)%6]+tier*52;
    return true;
}

// The tools hang down the left edge as one constellation. Dropped tools are
// the stars of a second one, threaded out of the star map.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(front() || mBox[Atlas].isEmpty())return;
    S32 x=0,y=0;
    for(S32 i=0;i<places && toolStar(mW,mDialX,mDialR,i,x,y);++i)seats.push_back(centered(x,y,40,40));
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const auto ice=rgb(0x94E9FF),iris=rgb(0xC9BDFF),night=rgb(0x0A081E);
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // A falling star: it comes down its own streak, lands with a flare, and
    // the thread of the constellation reaches out to it.
    const F32 fall=face.carried?1.f:AeloToolSeat::ease(t/.45f);
    const F32 seen=(face.held?.25f:face.open?(face.target?.9f:.4f):1.f)*AeloToolSeat::unit(fall*2.f);
    const F32 on=llmax(face.heat,face.target?1.f:0.f);
    const F32 x=F32(seat.getCenterX())+(1.f-fall)*80.f;
    const F32 y=F32(seat.getCenterY())+(1.f-fall)*140.f+
        (mMotion && !face.carried?1.5f*std::sin(mTime*1.3f+F32(face.rank)):0.f);
    const F32 base=F32(seat.getHeight())*1.1f;
    if(!face.carried && !face.held && (!face.open || face.target))
    {
        S32 px=mDialX-ll_round(mDialR*.72f),py=mDialY-ll_round(mDialR*.62f);
        if(face.rank>0)toolStar(mW,mDialX,mDialR,face.rank-1,px,py);
        const F32 reach=AeloToolSeat::ease((t-.4f)/.5f);
        if(reach>.02f)
            starThread(px,py,px+ll_round((x-F32(px))*reach),py+ll_round((y-F32(py))*reach),mTime*.42f-F32(face.rank)*.21f,on);
    }
    if(fall<1.f)
    {
        CrystalCut tail(mTime);
        tail.face(x-3.f,y,x+3.f,y,x+70.f*(1.f-fall)+20.f,y+120.f*(1.f-fall)+34.f,ink%.8f,ice%.6f,iris%0.f);
    }
    haze(x,y,base*.58f,base*.58f,night%(.9f*seen));
    if(on>.03f)haze(x,y,base*.82f,base*.82f,rgb(0x6443C4)%(.6f*on*seen));
    if(face.open)orbitLine(x,y,base*.36f,base*.36f,0.f,mTime*.6f,F_TWO_PI,(face.target?ice:iris)%(.7f*seen));
    else
    {
        // The same cut crystal as the stars of the rail.
        mKeys.batch([&](auto quad){
            const S32 beat=S32(std::fmod(mTime,4.f)*8.f);
            const F32 tall=base*(1.f+.14f*on)-(face.down?2.f:0.f);
            quad((face.rank%3)*16+(beat+5*face.rank)%16,x,y,2.f*tall,tall,LLColor4::white%seen);
        });
        if(on>.03f)
        {
            const F32 ring=base*.47f,start=F32(face.rank)*1.91f+mTime*(face.rank%2?-.9f:1.f);
            orbitLine(x,y,ring,ring,0.f,start,2.4f+2.2f*on,AurexaProfileDraw::mix(face.rank%2?iris:ice,ink,face.heat)%(on*seen));
            CrystalCut head(mTime);
            head.flare(x+ring*std::cos(start),y+ring*std::sin(start),3.f+4.f*on);
        }
    }
    const F32 flash=t>=.4f && t<1.3f?1.f-(t-.4f)/.9f:0.f;
    if(flash>0.f)
    {
        CrystalCut burst(mTime);
        burst.flare(x,y,base*(.5f+.9f*flash));
    }
    const S32 size=ll_round(base*.34f+2.f*on);
    if(face.open)AeloSeatDraw::plus(ll_round(x),ll_round(y),size/3,ink%seen);
    else AeloRPDraw::icon(mark,centered(ll_round(x),ll_round(y),size,size),ink%seen);
}
}

namespace WildCard
{
// Little cards dealt outwards from the ends of the hand. In a narrower window
// they lie in a row above it instead.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mFolded || overlayOpen() || mBox[Deck].isEmpty() || mBox[Fold].isEmpty())return;
    constexpr S32 cw=38,ch=54,step=43;
    const S32 half=mWidth/2;
    std::vector<LLRect> right,left;
    if(mRoom==Room::Full)
    {
        const S32 from=ll_round(566.f*mK)+12,to=half-14;
        for(S32 k=0;k<S32(AeloToolStrip::kMost);++k)
        {
            const S32 columns=llmin(4,(to-from+step-cw)/step);
            if(columns<1 || k/columns>2)break;
            const S32 dx=from+cw/2+(k%columns)*step,y=12+ch/2+(k/columns)*(ch+8);
            right.push_back(centered(half+dx,y,cw,ch));
            left.push_back(centered(half-dx,y,cw,ch));
        }
    }
    if(right.empty())
    {
        // Above the heads of the tallest animals, clear of the side windows.
        const S32 y=mBottom+ll_round(52.f*mK)+ch/2+6,reach=llmin(half-cw/2-8,ll_round(330.f*mK));
        if(y+ch/2>mHeight-150)return;
        for(S32 k=0;k<S32(AeloToolStrip::kMost) && step/2+k*step<=reach;++k)
        {
            right.push_back(centered(half+step/2+k*step,y,cw,ch));
            left.push_back(centered(half-step/2-k*step,y,cw,ch));
        }
    }
    AeloSeatDraw::outward(seats,right,left,places);
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon glyph,const AeloToolSeat::Face& face)
{
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // Dealt off the deck face down, and turned over where it lands.
    const F32 go=face.carried?1.f:smooth(t/.34f),turn=face.carried?1.f:smooth((t-.30f)/.30f);
    const F32 seen=face.held?.25f:face.open?(face.target?1.f:.55f):1.f;
    const F32 h=F32(seat.getHeight()),side=seat.getCenterX()<mWidth/2?-1.f:1.f;
    const F32 fromX=F32(mBox[Deck].getCenterX()),fromY=F32(mBox[Deck].getCenterY());
    Spot p;
    p.x=mixed(fromX,F32(seat.getCenterX()),go);
    p.y=mixed(fromY,F32(seat.getCenterY()),go)+std::sin(F_PI*go)*h*.5f+5.f*face.heat-(face.down?1.5f:0.f);
    p.sx=p.sy=h/CH*(1.f+.10f*face.heat);
    p.turn=face.carried?(mMotion?.10f*std::sin(mClock*5.f):0.f)-.12f:
        -side*(2.f+1.5f*F32(face.rank%3))*DEG*(1.f-.8f*face.heat)+(1.f-go)*1.4f;
    if(face.open)
    {
        // Room for one more.
        mArt.empty(p,CW-4.f,CH-4.f,"+",64.f,(face.target?1.f:.75f)*seen);
        return;
    }
    if(face.held)
    {
        mArt.empty(p,CW-4.f,CH-4.f,"",10.f,.4f);
        return;
    }
    mArt.shade(p,.4f);
    p.sx*=llmax(.02f,std::abs(std::cos(F_PI*turn)));
    if(turn<.5f){mArt.back(p,mBack);return;}
    mArt.halo(p,.9f*face.heat);
    const auto paper=mDark?rgb(0x161d42):rgb(0xfcf4e0),low=mDark?rgb(0x0d1232):rgb(0xefdfbd);
    {
        const Ink ink;
        ink.box(p,0.f,0.f,CW-7.f,CH-7.f,11.f,paper,low);
        const auto pip=mDark?rgb(0xf6e3b4):rgb(0xa3152e);
        ink.suit(p,face.rank%4,-40.f,68.f,11.f,pip);ink.suit(p,face.rank%4,40.f,-68.f,11.f,pip);
        ink.round(p,0.f,0.f,43.f,rgb(0xe0b45a));ink.round(p,0.f,0.f,39.f,AurexaProfileDraw::mix(rgb(0x8d1730),rgb(0xc42a47),face.heat));
    }
    mArt.frame(p);
    mark(glyph,p,0.f,0.f,56.f*(1.f+.06f*face.heat),cream,1.6f);
}
}

namespace TraceCity
{
// In the city they are small breaches along its foot, either side of the way
// in. In the workspace they are items in the status bar, where an editor
// keeps what its extensions add.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(sheet() || mFan)return;
    if(!mCity)
    {
        constexpr S32 cw=30;
        if(mBox[Location].isEmpty())return;
        const S32 from=mBox[Location].mRight+10;
        const S32 to=(mW>=960?mW-326:mW>=760?mW-226:mBox[Messages].mLeft)-8;
        for(S32 k=0;S32(seats.size())<places && from+(k+1)*cw<=to;++k)
            seats.push_back(LLRect(from+k*cw,statusHeight-4,from+(k+1)*cw-3,4));
        return;
    }
    if(mBox[Enter].isEmpty() || mBox[Account].isEmpty() || mBox[Options].isEmpty())return;
    constexpr S32 d=42,step=50;
    const S32 half=mW/2,y=llmax(27,mBox[Enter].mBottom/2);
    const S32 room=llmin(half-mBox[Account].mRight,mBox[Options].mLeft-half)-14;
    std::vector<LLRect> right,left;
    for(S32 k=0;k<S32(AeloToolStrip::kMost) && step/2+k*step+d/2<=room;++k)
    {
        right.push_back(centered(half+step/2+k*step,y,d,d));
        left.push_back(centered(half-step/2-k*step,y,d,d));
    }
    AeloSeatDraw::outward(seats,right,left,places);
}

void Hud::drawToolSeat(const LLRect& seat,const std::string&,AeloIcons::Icon mark,const AeloToolSeat::Face& face)
{
    const F32 t=AeloToolSeat::arriving(face)?face.age:9.f;
    // It breaks through: the signal tears, two displaced copies land first,
    // and the glyph settles between them.
    const F32 land=t<.7f?1.f-t/.7f:0.f;
    const F32 err=mMotion?AeloToolSeat::unit(land+.8f*std::sin(F_PI*face.heat)+(face.carried?.35f:0.f)):0.f;
    const F32 seen=face.held?.25f:face.open?(face.target?.9f:.45f):1.f;
    const S32 x=seat.getCenterX(),y=seat.getCenterY()-(face.down?1:0);
    const S32 size=llclamp(llmin(seat.getWidth(),seat.getHeight())*52/100,13,20);
    if(mCity)
    {
        // The same tear the city's own tools sit in.
        const F32 sample=std::fmod(mTime+F32(face.rank)*.437f,3.2f)*20.f;
        const F32 side=F32(seat.getWidth())*(1.9f+.2f*face.heat+.5f*land);
        mRift.batch([&](auto quad){quad(S32(sample)%64,F32(x),F32(y),side,side,LLColor4::white%seen);});
    }
    else
    {
        const auto border=face.heat>.4f || face.target?mSignal:rgb(0x414a57);
        AeloNativePremium::Isoline::plate(seat,4.f,border%seen,(face.open?editor:tab)%seen);
    }
    if(t<.5f)
    {
        const F32 wide=F32(size)*(.6f+2.4f*t);
        ring(F32(x),F32(y),wide,wide,mSignal%(1.f-t/.5f));
    }
    if(face.open)
    {
        AeloSeatDraw::plus(x,y,size/3,(face.target?mSignal:comment)%seen);
        return;
    }
    if(err>.04f)
    {
        const S32 shift=ll_round(6.f*err);
        const F32 ghost=AeloToolSeat::unit(.43f+err)*seen;
        AeloRPDraw::icon(mark,centered(x-shift,y-1,size,size),rgb(0xff56b6)%ghost);
        AeloRPDraw::icon(mark,centered(x+shift,y+1,size,size),rgb(0x66faff)%ghost);
    }
    AeloRPDraw::icon(mark,centered(x,y,size,size),(face.heat>.4f?mSignal:ink)%seen);
}
}
