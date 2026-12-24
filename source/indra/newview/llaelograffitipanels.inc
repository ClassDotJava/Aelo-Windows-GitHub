// SPDX-License-Identifier: LGPL-2.1-only
// How the HUD is painted: the signs along the top, the wall with everything on
// it, and the sketchbook that opens for the toolbox, the Tag Lab and the
// shortcuts. What a click does is in llaelograffitihud.inc.
namespace Graffiti
{
namespace
{
F32 midX(const LLRect& r) {return .5f*(r.mLeft+r.mRight);}
F32 midY(const LLRect& r) {return .5f*(r.mBottom+r.mTop);}
// A button cut from black paper. It takes the colour of the ink when you touch it.
Label tab(const LLRect& r,const std::string& words,F32 heat,const LLColor4& ink,F32 size=0.f,F32 turn=0.f)
{
    Label l;
    l.words=words;l.x=midX(r);l.y=midY(r);l.tall=r.getHeight()-9.f;l.wide=r.getWidth()-8.f;
    l.size=size>0.f?size:llclamp(.46f*r.getHeight(),12.f,17.f);l.turn=turn;
    l.paper=mix(black,ink,heat);
    l.ink=heat>.5f?AeloAppearance::readable(black,ink,4.5f):milk;
    return l;
}
}

// How far a sign has been slapped on while the HUD arrives: 0 not there yet, 1 in place.
F32 Hud::slap(S32 turn) const {return mMotion?(mSince-.12f-.09f*turn)/.34f:1.f;}

void Hud::cap(S32 index,F32 heat,bool down)
{
    const LLRect& r=index==4?mCassette:mCaps[index];
    if(r.isEmpty())return;
    const F32 in=slap(3+index);
    if(in<=0.f)return;
    const F32 x=midX(r),y=midY(r),k=mTopSize,land=SignaturePiece::land(in);
    const F32 size=.50f*k*(1.6f-.6f*land)*(1.f+.13f*mCap[index].x)*(down?.92f:1.f);
    const F32 turn=(1.f-land)*.6f+(mMotion?.10f*mCap[index].x*std::sin(9.f*mClock):0.f);
    if(index==0 && voiceOn() && LLVoiceClient::getInstance()->voiceEnabled())
    {
        // You are on air: the paint behind the microphone jumps with your voice.
        Graffiti::splash(mWall,inks[Pink],x,y,(.30f+.13f*mLevel)*k,mMotion?.25f*std::sin(1.4f*mClock):0.f);
        const Wet wet;
        wet.disc(x,y,(27.f+4.f*mLevel)*k,alarm);
    }
    piece(mWall,GraffitiWall::Cap[index],x,y,size,turn,unit(in*4.f),.4f);
}

// The signs you glance at: who you are, what you have, where you are.
void Hud::station()
{
    const F32 k=mTopSize,t=mMotion?mClock:0.f;
    const auto stuck=[&](S32 turn,const Cut& cut,F32 x,F32 y,F32 size,F32 lean)
    {
        const F32 in=slap(turn);
        if(in<=0.f)return false;
        const F32 land=SignaturePiece::land(in);
        piece(mWall,cut,x,y,size*(1.5f-.5f*land),lean+(1.f-land)*.25f,unit(in*4.f),.4f);
        return in>=.35f;
    };
    {
        const F32 x=midX(mHello),y=midY(mHello),lean=.035f+mNod.x+.008f*std::sin(1.3f*t);
        if(stuck(0,GraffitiWall::Hello,x,y,.54f*k,lean))
        {
            const std::string who=AurexaRLV::blocked("shownames")?"My profile":mName;
            sign(who,x-1.f*k,y-17.f*k,25.f*k,black,122.f*k,Hand::Pen,LLFontGL::HCENTER,lean);
        }
    }
    if(!mPoster.isEmpty())
    {
        const F32 x=midX(mPoster),y=midY(mPoster),lift=1.f+.05f*mHeat[Wallet];
        if(stuck(1,GraffitiWall::Poster,x,y,.35f*k*lift,-.012f))
        {
            const bool told=gStatusBar && !gSavedSettings.getBOOL("ObscureBalanceInStatusBar");
            std::string balance=told?std::to_string(gStatusBar->getBalance()):std::string("••••");
            if(told)for(S32 i=S32(balance.size())-3;i>(balance[0]=='-'?1:0);i-=3)balance.insert(i,",");
            sign(AeloWallet::shown("L$ "+balance),x,y,21.f*k*lift,inks[Yellow],140.f*k);
        }
    }
    {
        const F32 x=midX(mHead),y=midY(mHead),s=mSignSize/.62f,lean=mSign.x+.004f*std::sin(.9f*t);
        if(stuck(2,GraffitiWall::Poster,x,y,mSignSize,lean))
        {
            const bool hidden=AurexaRLV::blocked("showloc") || !gAgent.getRegion();
            std::string name=hidden?"Location hidden":gAgent.getRegion()->getName();
            LLStringUtil::toUpper(name);
            const F32 room=226.f*s;
            sign(name,x,y+5.f*s,23.f*s,mix(milk,inks[Yellow],mHeat[Place]),room);
            std::string about=mTime;
            if(mPeople>=0)about+="  ·  "+(mPeople==0?std::string("nobody nearby"):std::to_string(mPeople)+(mPeople==1?" person nearby":" people nearby"));
            sign(about,x,y-18.f*s,llmax(11.f,13.5f*s),lamp,room,Hand::Plain);
            // The lens sits in the blue paint, the compass in the pink.
            const F32 lx=x-139.f*s,ly=y-2.f*s,cx=x+140.f*s,cy=y-5.f*s,on=mHeat[Find];
            {
                const Wet wet;
                wet.disc(lx,ly,(13.5f+2.f*on)*s,black);
                wet.disc(lx,ly,(12.f+2.f*on)*s,mix(inks[Cyan],milk,on));
                // The point runs around the letter: up is where you look.
                const F32 a=-mHeading*DEG,dx=std::sin(a),dy=std::cos(a);
                const auto point=[&](F32 from,F32 to,F32 half,const LLColor4& c)
                {
                    gGL.color4fv(c.mV);gGL.vertex2f(cx+to*s*dx,cy+to*s*dy);
                    gGL.vertex2f(cx+(from*dx-half*dy)*s,cy+(from*dy+half*dx)*s);gGL.vertex2f(cx+(from*dx+half*dy)*s,cy+(from*dy-half*dx)*s);
                };
                point(8.f,23.f,11.5f,black);wet.disc(cx,cy,14.f*s,black);
                point(8.f,20.f,9.f,inks[Pink]);wet.disc(cx,cy,12.5f*s,inks[Pink]);
            }
            const S32 lens=ll_round((14.f+2.f*on)*s);
            AeloRPDraw::icon(Icon::Search,centered(ll_round(lx),ll_round(ly),lens,lens),black,1.9f);
            constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
            sign(winds[(ll_round(mHeading/45.f)+8)%8],cx,cy,llmax(10.f,12.5f*s),black,22.f*s);
        }
    }
    constexpr const char* called[]={"Talk","Volume","Setup","Alerts"};
    std::vector<Label> tags;
    for(S32 i=0;i<4;++i)
    {
        const S32 id=i==0?Talk:i==1?Horn:i==2?Tools:Alerts;
        const bool down=mButton[id]->hasMouseCapture();
        cap(i,mHeat[id],down);
        const bool live=i==0 && voiceOn() && LLVoiceClient::getInstance()->voiceEnabled();
        const F32 show=live?1.f:unit(2.f*mHeat[id]-.6f);
        if(show<.02f)continue;
        Label l;
        l.words=live?"Live":called[i];l.x=midX(mBox[id]);l.y=mBox[id].mBottom-13.f+3.f*(1.f-show);l.size=12.5f;l.alpha=show;
        if(live)l.paper=alarm;
        tags.push_back(l);
    }
    if(overlayOpen())cap(4,0.f,false);
    stickers(tags);
}

// The bar owns the button. This is its face, wherever the bar draws it.
void Hud::drawAllTools(const LLRect&,bool over,bool down)
{
    mTuning=over || down;
    cap(4,over?1.f:0.f,down);
    const F32 show=unit(mCap[4].x);
    if(!over || down || show<.1f)return;
    Label l;
    l.words="All tools";l.size=12.5f;l.alpha=show;
    l.x=llmin(midX(mCassette),mW-.5f*l.width()-6.f);l.y=mCassette.mBottom-13.f;
    sticker(l);
}

void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    // Wet tape across the head of the list, in the ink you picked.
    const F32 y=box.mTop-23.f,wide=span(title,17.f)+60.f;
    {
        const Wet wet;
        wet.run(box.mLeft+30.f,y-12.f,9.f,3.f,paint());wet.run(box.mLeft+26.f+.6f*wide,y-12.f,13.f,3.f,paint());
        wet.sheet(box.mLeft+16.f+.5f*wide,y,wide,28.f,4.f,black);
        wet.sheet(box.mLeft+16.f+.5f*wide,y,wide-3.f,25.f,3.f,paint());
    }
    AeloRPDraw::icon(Icon::Apps,centered(box.mLeft+33,ll_round(y),16,16),black,1.8f);
    sign(title,box.mLeft+48.f,y,17.f,black,wide-40.f,Hand::Sign,LLFontGL::LEFT);
}

// What the resident painted on one end of the wall. Clean brick until they do.
void Hud::muralAt(S32 side)
{
    const auto& r=mBox[LeftCar+side];
    if(r.isEmpty() || mRide<.5f || mShow.front<.9f)return;
    const S32 slot=2*mLine+side;
    const auto& mural=mMurals[slot];
    const F32 heat=mHeat[LeftCar+side],x=midX(r),y=midY(r);
    if(!mural.empty())
    {
        LLVector2 tipAt(x,y);
        printInk(x,y,r.getWidth()-4.f,mural,mDry[slot],&tipAt);
        if(mMotion && mDry[slot]<1.f)
            mShow.bits.mist(tipAt.mV[VX],tipAt.mV[VY],colors[mural.front().pen],1,0.f,0.f,40.f);
    }
    if(heat<.05f)return;
    {
        const Wet wet;
        // A dashed frame around what would be painted.
        const F32 w=.5f*r.getWidth(),h=.5f*r.getHeight(),dash=9.f;
        for(F32 at=-w;at<w-1.f;at+=dash)for(F32 v:{-h,h})wet.bar(x+at,y+v,x+llmin(w,at+.55f*dash),y+v,.9f,milk%heat);
        for(F32 at=-h;at<h-1.f;at+=dash)for(F32 u:{-w,w})wet.bar(x+u,y+at,x+u,y+llmin(h,at+.55f*dash),.9f,milk%heat);
    }
    Label l;
    l.words=mural.empty()?"Paint":"Edit";l.x=x;l.y=y;l.size=12.5f;l.alpha=heat;
    sticker(l);
}

void Hud::wall()
{
    const auto& s=mStand;
    const F32 k=s.k;
    const S32 hot=mDrag==Drag::Sample?-1:seatHot();
    mShow.drawWall(mWall);
    if(mMode!=Mode::World){muralAt(0);muralAt(1);}
    mShow.drawDrips();
    mShow.drawBars();
    mShow.drawCrew(mArt,mWall,mDrag==Drag::Sample && mMoved?-1:hot);
    mShow.drawPainter(mArt,mWall);
    const F32 kit=mShow.kit(),foot=s.y(Ground-1.f);
    if(!s.slim)
    {
        const F32 heat=mHeat[World];
        if(mMode!=Mode::World)
        {
            const F32 shake=mMotion?mCan.x+(heat>.4f?.05f*std::sin(26.f*mClock):0.f):0.f;
            const auto& can=GraffitiWall::CanShut;
            Cut stand=can;stand.py=.02f;
            if(heat>.1f)Graffiti::splash(mWall,colors[mPen],s.x(CanAt),s.y(Ground+44.f),.40f*heat*k,.3f);
            piece(mWall,stand,s.x(CanAt),foot,.41f*k*kit*(1.f+.08f*heat),shake,1.f,.34f);
        }
        const F32 ink=mHeat[Palette];
        Cut pen=GraffitiWall::Marker;pen.py=.02f;
        piece(mWall,pen,s.x(InkAt),foot,.43f*k*kit*(1.f+.08f*ink),mMotion?.06f*ink*std::sin(11.f*mClock):0.f,1.f,.34f);
        const Wet wet;
        const F32 r=8.f*k*kit*(1.f+.2f*ink),x=s.x(InkAt+14.f),y=s.y(Ground+62.f);
        wet.disc(x,y,r+3.4f*k*kit,black);wet.disc(x,y,r+2.2f*k*kit,milk);wet.disc(x,y,r,paint());
        wet.disc(x-.35f*r,y+.35f*r,.24f*r,milk);
    }
    // The marker of unread messages rides on whoever does the talking.
    for(S32 j=0;j<6;++j)if(mShow.crew[j].id==2 && mUnread>0 && mShow.crew[j].g.x>.8f)
    {
        const F32 x=s.seat(j)+(s.slim?26.f:35.f)*k,y=s.y(Ground+62.f)+(mMotion?1.4f*std::sin(3.f*mClock):0.f),r=llmax(9.f,10.f*k);
        const std::string count=mUnread>99?"99+":std::to_string(mUnread);
        {
            const Wet wet;
            const F32 w=llmax(2.f*r,span(count,13.f)+9.f);
            wet.sheet(x,y,w+5.f,2.f*r+5.f,r+2.5f,milk);wet.sheet(x,y,w,2.f*r,r,alarm);
        }
        sign(count,x,y,13.f,milk,40.f);
    }
    mShow.drawTongue(mWall);
    labels();
    // Held in the hand, its nozzle where you point.
    if(mMode==Mode::World)
    {
        const S32 x=mDrag==Drag::Can?mCursor.x:mMouseX,y=mDrag==Drag::Can?mCursor.y:mMouseY;
        const bool busy=mDrag==Drag::Can;
        {
            const Wet wet;
            wet.disc(F32(x),F32(y),busy?5.f:3.6f,milk);wet.disc(F32(x),F32(y),busy?3.6f:2.4f,colors[mPen]);
        }
        Cut can=GraffitiWall::CanOpen;can.px=.84f;can.py=.93f;
        piece(mWall,can,x-9.f,y-7.f,.42f,-.12f+(busy && mMotion?.03f*std::sin(50.f*mClock):0.f)+mCan.x,1.f,.4f);
    }
}

void Hud::labels()
{
    const auto& s=mStand;
    const F32 k=s.k,size=llmax(12.f,14.f*k),kit=mShow.kit();
    std::vector<Label> all;
    all.reserve(20);
    const bool paused=mMode==Mode::World;
    for(S32 j=0;j<6;++j)
    {
        const auto& c=mShow.crew[j];
        if(c.g.x<.05f)continue;
        // While the crew changes, whoever is still there keeps their own name.
        const auto& door=nameOf(c.id);
        const F32 heat=llmax(mHeat[door.id],mHeat[Name+j]),beat=mShow.playing && mMotion?c.env:0.f;
        const F32 lit=llmax(heat,beat>.3f?1.f:0.f);
        Label l;
        l.words=door.name;l.x=s.seat(j);l.y=s.y(Ground-17.f)-(1.f-unit(c.g.x))*10.f+3.f*beat;l.size=size;
        l.wide=llmin(span(l.words,size)+.95f*size,83.f*k-7.f);l.turn=(j%2?-.02f:.02f);l.alpha=unit(c.g.x);
        l.paper=mix(black,inks[c.ink()],lit);l.ink=lit>.5f?letters(c.ink()):milk;
        if(c.out){l.paper=black;l.ink=grey;}
        all.push_back(l);
    }
    const auto add=[&](S32 id,const std::string& words,F32 x,F32 y,F32 wide,const LLColor4& ink,bool on=false,F32 turn=0.f)
    {
        const F32 heat=on?1.f:mHeat[id];
        Label l;
        l.words=words;l.x=x;l.y=y;l.size=size;l.wide=wide;l.turn=turn;
        l.paper=mix(black,ink,heat);l.ink=heat>.5f?AeloAppearance::readable(black,ink,4.5f):milk;l.alpha=kit;
        all.push_back(l);
    };
    if(s.slim)
    {
        for(S32 i=0;i<3;++i)
        {
            const auto& r=mBox[Local+i];
            add(Local+i,lines[i],midX(r),midY(r),r.getWidth()-5.f,inks[Yellow],i==mLine);
        }
        if(!paused)
        {
            add(Beat,mShow.playing?"Stop":"Beat",midX(mBox[Beat]),midY(mBox[Beat]),mBox[Beat].getWidth()-5.f,inks[Pink],mShow.playing);
            add(Lab,"Tag Lab",midX(mBox[Lab]),midY(mBox[Lab]),mBox[Lab].getWidth()-5.f,inks[Cyan]);
            add(World,"Can",midX(mBox[World]),midY(mBox[World]),mBox[World].getWidth()-6.f,inks[Cyan]);
        }
        const auto& r=mBox[Palette];
        add(Palette,"Ink",midX(r),midY(r),r.getWidth()-5.f,paint(),true);
    }
    else
    {
        const F32 y=s.y(Ground-17.f);
        const S32 snap=mShow.playing?1:0;
        add(Beat,snap?"Stop":"Beat",s.x(ChamAt+4.f),y,span("Beat",size)+.95f*size,inks[Pink],snap==1,-.02f);
        if(!paused)add(Lab,"Tag Lab",s.x(CanAt-2.f),y,llmin(span("Tag Lab",size)+.8f*size,62.f*k),inks[Cyan],false,.02f);
        add(Palette,"Ink",s.x(InkAt+5.f),y,llmin(span("Ink",size)+.95f*size,42.f*k),paint(),false,-.02f);
        for(S32 i=0;i<3;++i)
        {
            Label l;
            const bool on=i==mLine;
            const F32 heat=mHeat[Local+i],in=mMotion?rush((mSince-1.3f-.12f*i)/.4f):1.f;
            l.words=lines[i];LLStringUtil::toUpper(l.words);
            l.x=s.x(437.f+94.f*(1.f-in))-3.f*heat;l.y=s.y(79.f-29.f*i);l.size=llmax(12.f,15.f*k);l.wide=llmax(56.f,66.f*k);
            l.turn=(i%2?.02f:-.02f);l.alpha=in;
            l.paper=on?inks[Yellow]:mix(black,milk,.85f*heat);l.ink=on || heat>.5f?black:milk;
            all.push_back(l);
        }
    }
    const auto& grip=mBox[Gestures];
    if(!paused && !grip.isEmpty())
    {
        Label l;
        const F32 heat=mDrag==Drag::Spray?1.f:mHeat[Gestures];
        l.words=heat>.5f && !s.slim?"Drag up":"Spray";l.x=midX(grip);l.y=midY(grip);l.size=size;l.wide=grip.getWidth()-(s.slim?6.f:34.f);l.alpha=kit;
        l.paper=mix(black,paint(),heat);l.ink=heat>.5f?AeloAppearance::readable(black,paint(),4.5f):milk;
        all.push_back(l);
    }
    if(paused)
    {
        all.push_back(tab(mBox[Lab],"Sketchbook",mHeat[Lab],inks[Cyan]));
        all.push_back(tab(mBox[Clear],"Clear",mHeat[Clear],inks[Pink]));
        all.push_back(tab(mBox[Close],"Done",1.f,mHeat[Close]>.5f?milk:inks[Yellow]));
    }
    stickers(all);
    if(!paused && !s.slim && !grip.isEmpty())
    {
        // Two painted arrows say which way to pull.
        const F32 hop=mMotion?2.5f*std::abs(std::sin(2.4f*mClock))*(.4f+mHeat[Gestures]):0.f;
        for(F32 side:{-1.f,1.f})piece(mWall,GraffitiWall::Arrow,midX(grip)+side*(.5f*grip.getWidth()-3.f),midY(grip)+hop,.21f*k*kit,F_PI_BY_TWO);
    }
}

// The sticker the resident drew, where they put it, and the one that is on its way to a tool.
void Hud::placed()
{
    if(!mTag.empty())
    {
        const auto r=mDrag==Drag::Move?position(mCursor.x-mOffset.x,mCursor.y-mOffset.y):mBox[Custom];
        const F32 pop=mMotion?1.f+.5f*(1.f-SignaturePiece::land(mPop)):1.f;
        printInk(midX(r),midY(r),r.getWidth()*pop*(1.f+.05f*mHeat[Custom]),mTag);
        if(mHeat[Custom]>.1f)
        {
            Label l;
            l.words=titles[mTool];l.x=midX(r);l.y=r.mBottom-9.f;l.size=13.f;l.alpha=mHeat[Custom];
            sticker(l);
        }
    }
    if(mLastTag<0 || mFlight>=1.f || mDraft.empty())return;
    const F32 t=smooth(mFlight);
    LLRect target=mBox[mBox[mLastTag].isEmpty()?S32(Tools):mLastTag];
    printInk(mixed(mOrigin.mV[VX],midX(target),t),mixed(mOrigin.mV[VY],midY(target),t)+32.f*std::sin(t*F_PI),109.f*(1.f-t)+22.f,mDraft);
}

// Three sprayed cards over the wall: throw one, or drop a creature on one.
void Hud::quickTags()
{
    const bool sample=mDrag==Drag::Sample && mMoved;
    if(mDrag!=Drag::Spray && !sample)return;
    const auto& grip=mBox[sample?mPin:S32(Gestures)];
    const F32 t=smooth(mFan),cx=midX(grip),cy=grip.mTop+2.f;
    const F32 x=F32(llclamp(mCursor.x,8,mW-8)),y=F32(llclamp(mCursor.y,8,mH-8));
    if(mMoved && !sample && mAim>=0)
    {
        // A wet stroke follows the hand, broad where it began.
        const Wet wet;
        constexpr S32 bends=22;
        for(S32 i=0;i<=bends;i+=2){const F32 u=F32(i)/bends;wet.haze(cx+(x-cx)*u*u,cy+(y-cy)*u,24.f-9.f*u,paint()%.30f);}
        for(const auto& [more,ink]:{std::pair<F32,LLColor4>{1.6f,black},{0.f,paint()}})
        {
            F32 ax=cx,ay=cy;
            wet.disc(cx,cy,9.f+more,ink);
            for(S32 i=1;i<=bends;++i)
            {
                const F32 u=F32(i)/bends,bx=cx+(x-cx)*u*u,by=cy+(y-cy)*u;
                wet.stretch(ax,ay,bx,by,9.f-5.f*u+more,ink);ax=bx;ay=by;
            }
            wet.disc(x,y,4.f+more,ink);
        }
        for(S32 i=0;i<14;++i)
        {
            const F32 u=chance(i,2),px=cx+(x-cx)*u*u+(chance(i,4)-.5f)*46.f,py=cy+(y-cy)*u;
            wet.disc(px,py,1.2f+1.8f*chance(i,6),alt());
        }
    }
    std::vector<Label> tags;
    {
        const Wet wet;
        for(S32 i=0;i<3;++i)
        {
            const bool on=mAim==i;
            const auto card=sprayCard(i);
            const F32 lift=sample?0.f:(1.f-t)*(i==1?34.f:22.f),turn=(1-i)*.045f*(1.f+.4f*(1.f-t));
            const F32 w=card.getWidth()*(on?1.05f:1.f),h=card.getHeight()*(on?1.05f:1.f),px=midX(card),py=midY(card)-lift;
            wet.sheet(px+2.f,py-4.f,w,h,9.f,black%(.35f*t),turn);
            wet.sheet(px,py,w,h,9.f,(on?paint():milk)%t,turn);
            wet.sheet(px,py,w-6.f,h-6.f,6.f,black%t,turn);
        }
    }
    for(S32 i=0;i<3;++i)
    {
        const auto card=sprayCard(i);
        const F32 lift=sample?0.f:(1.f-t)*(i==1?34.f:22.f);
        const bool on=mAim==i;
        printInk(midX(card),midY(card)+12.f-lift,82.f,stencil(i),unit(.3f+t));
        sign(titles[sample && on?mPin:mMap[i]],midX(card),midY(card)-23.f-lift,13.f,(on?paint():milk)%t,card.getWidth()-14.f);
    }
    if(!sample)return;
    const auto top=sprayCard(1);
    Label l;
    l.words=mAim<0?std::string("Drop ")+titles[mPin]+" on a shape":std::string(titles[Loop+mAim])+" will open "+titles[mPin];
    l.x=midX(top);l.y=top.mTop+22.f;l.size=14.f;l.wide=llmin(span(l.words,14.f)+18.f,mW-20.f);
    l.paper=mAim<0?black:paint();l.ink=mAim<0?milk:AeloAppearance::readable(black,paint(),4.5f);
    sticker(l);
    const S32 who=creatureOf(mPin);
    if(who<0)return;
    const auto& cut=GraffitiCrew::Pop[who];
    const F32 size=.31f;
    figure(mArt,cut,{x,y-.5f*cut.h*size,cut.w*size,cut.h*size,0.f,mMotion?.12f*std::sin(9.f*mClock):0.f},LLColor4::white);
}

// The name of the place you came to goes up over the world, letter by letter.
void Hud::arrivalName()
{
    if(!mPlace.standing())return;
    const F32 fade=mPlace.fade(),room=llmin(mW-60.f,880.f);
    const LLWString letters_=utf8str_to_wstring(mPlace.name);
    const F32 whole=F32(mPlace.age);
    F32 drawn=64.f;
    const auto* font=lettering(Hand::Sign,64.f,drawn);
    const F32 natural=font->getWidth(mPlace.name)*.92f;
    const F32 k=llclamp(room/llmax(1.f,natural),.28f,52.f/64.f*llclamp(mW/1100.f,.6f,1.f)),tall=drawn*k;
    const F32 wide=natural*k,left=.5f*(mW-wide),y=mHead.mBottom-tall*1.05f-8.f;
    // One pass of the can underneath, thick in the middle, with runs.
    {
        const Wet wet;
        const F32 swept=mPlace.in(0.f,.55f);
        for(S32 i=0;i<40;++i)
        {
            const F32 u=(i+.5f)/40.f;
            if(u>swept)break;
            const F32 fleck=chance(i,3)-.5f,r=tall*(.62f+.5f*std::sin(F_PI*u)),px=left-24.f+(wide+48.f)*u,py=y-2.f+8.f*fleck;
            const auto c=mix(paint(),alt(),u);
            wet.haze(px,py,r,c%(.26f*fade));
            for(S32 j=0;j<3;++j)wet.speck(px+(chance(i,j+7)-.5f)*1.9f*r,py+(chance(i,j+17)-.5f)*2.f*r,.7f+1.1f*chance(i,j+27),c%(.8f*fade));
            if(i%7==3)wet.run(px,py-.35f*r,mPlace.in(.5f+.02f*i,1.5f)*(18.f+34.f*chance(i)),3.f,c,fade);
        }
    }
    SignatureRest::spell(mPlace.name,font,[&](S32 i,const std::string& letter,F32 at,F32 width)
    {
        const F32 t=mPlace.in(.16f+.045f*i,.30f);
        if(t<=0.f || letter==" ")return;
        const F32 lean=(chance(i,1)-.5f)*9.f,hop=(chance(i,2)-.5f)*tall*.12f,grow=k*(1.f+.6f*(1.f-t));
        const AurexaProfileDraw::Placed pose(left+(at+.5f*width)*.92f*k,y+hop,lean+12.f*(1.f-t),grow*.92f,grow*1.05f);
        const LLWString one=utf8str_to_wstring(letter);
        const auto lay=[&](F32 dx,F32 dy,const LLColor4& ink)
        {
            font->render(one,0,dx/k,dy/k,ink%(t*fade),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
        };
        lay(4.5f,-4.5f,alt());lay(3.f,-3.f,paint());
        for(S32 n=0;n<10;++n){const F32 a=F_TWO_PI*n/10;lay(2.6f*std::cos(a),2.6f*std::sin(a),black);}
        lay(0.f,0.f,milk);
    });
    const F32 crown=mPlace.in(.62f,.4f);
    if(crown>0.f)piece(mWall,GraffitiWall::Crown,left-10.f,y+.62f*tall+20.f*(1.f-crown),.42f,.26f,crown*fade);
    if(whole<.7f)return;
    Label l;
    l.words=mPlace.detail;l.size=15.f;l.wide=llmin(span(l.words,15.f)+20.f,room);
    l.x=.5f*mW;l.y=y-.86f*tall-8.f*(1.f-mPlace.in(.7f,.3f));l.alpha=fade*mPlace.in(.7f,.25f);l.turn=-.012f;
    sticker(l);
}

// One line over a creature that says what it does.
void Hud::doorNote()
{
    if(mNote.show<.01f || mNote.id<0 || mBox[mNote.id].isEmpty())return;
    const char* line=SignatureRest::about(titles[mNote.id]);
    if(!line)return;
    Label l;
    l.words=line;l.size=13.f;l.alpha=mNote.show;
    const F32 half=.5f*l.width()+8.f;
    l.x=llclamp(midX(mBox[mNote.id]),half,llmax(half,mW-half));l.y=mFloor+17.f+5.f*mNote.show;
    sticker(l);
}

// ---- the sketchbook ----
void Hud::canvas(const std::string& empty)
{
    const F32 x=midX(mBoard),y=midY(mBoard),w=F32(mBoard.getWidth()),h=F32(mBoard.getHeight());
    {
        const Wet wet;
        wet.sheet(x,y,w+5.f,h+5.f,8.f,milk);wet.sheet(x,y,w,h,6.f,rgb(0x26242f));
        const auto dot=rgb(0x4b4858);
        for(F32 u=mBoard.mLeft+10.f;u<mBoard.mRight-4.f;u+=13.f)for(F32 v=mBoard.mBottom+9.f;v<mBoard.mTop-4.f;v+=13.f)wet.speck(u,v,.8f,dot);
    }
    if(mDraft.empty() || mMode==Mode::MapTags)
    {
        if(mMode==Mode::Draw || mMode==Mode::MapTags)
        {
            // The three shapes are drawn over and over: this is how they go.
            const F32 sweep=mMotion?std::fmod(mClock*.34f,1.f):1.f,dim=llmin(112.f,.32f*w);
            for(S32 j=0;j<3;++j)printInk(x+(j-1)*.32f*w,y+14.f,dim,stencil(j),unit(.11f+(sweep-j*.17f)*4.1f));
            sign(empty,x,mBoard.mBottom+17.f,13.f,milk,w-14.f,Hand::Plain);
        }
        else sign(empty,x,y,15.f,milk,w-18.f);
        return;
    }
    LLVector2 nozzle(x,y);
    printInk(mBoard,mDraft,smooth(mWordReveal),&nozzle);
    if(mWordReveal<1.f && mMotion)mShow.bits.mist(nozzle.mV[VX],nozzle.mV[VY],paint(),1,0.f,0.f,50.f);
}

// One tool in the toolbox: its creature, or its mark in a splash of paint, and its name.
void Hud::cell(S32 id,bool picked)
{
    const auto& r=mBox[id];
    const F32 heat=picked?1.f:mHeat[id],x=midX(r);
    const S32 who=creatureOf(id);
    std::string words=titles[id];
    bool on=picked;
    if(id==Motion || id==Sounds)
    {
        on=id==Motion?gSavedSettings.getBOOL("AeloGraffitiMotion"):gSavedSettings.getBOOL("AeloGraffitiSounds");
        words+=on?"  On":"  Off";
    }
    if(id==Session)words="Photo session";
    const S32 tint=who>=0?creatures[who].ink:id==Place || id==Themes?Pink:id==Profile || id==Motion?Cyan:id==Map || id==Assign || id==Alerts?Purple:id==Wallet || id==Sounds?Yellow:Orange;
    const F32 lit=llmax(heat,on?1.f:0.f);
    if(r.getHeight()<72)
    {
        auto l=tab(r,words,lit,inks[tint],12.5f);
        l.mark=markOf(id);l.marked=r.getWidth()>=88;l.ink=lit>.5f?letters(tint):milk;
        sticker(l);
        return;
    }
    const F32 foot=r.mBottom+30.f,room=r.getHeight()-34.f,bob=mMotion && heat>.3f?std::sin(9.f*mClock):0.f;
    if(who>=0)
    {
        if(heat>.05f)Graffiti::splash(mWall,inks[tint],x,foot+.45f*room,room/250.f*heat,.4f*tint);
        const auto& cut=(heat>.4f?GraffitiCrew::Pop:GraffitiCrew::Rest)[who];
        const F32 size=llmin(room/cut.h,(r.getWidth()-8.f)/cut.w)*(1.f+.07f*heat);
        figure(mArt,cut,{x,foot-2.f,cut.w*size*(1.f-.02f*bob),cut.h*size*(1.f+.03f*bob)},LLColor4::white);
    }
    else
    {
        const F32 size=room/250.f*(1.05f+.12f*heat);
        Graffiti::splash(mWall,inks[tint],x,foot+.48f*room,size,.35f*tint+.04f*bob);
        const S32 mark=ll_round(llclamp(.40f*room,16.f,30.f));
        AeloRPDraw::icon(markOf(id),centered(ll_round(x),ll_round(foot+.48f*room),mark,mark),letters(tint),2.f);
    }
    Label l;
    l.words=words;l.x=x;l.y=r.mBottom+15.f;l.size=13.f;l.wide=llmin(span(words,13.f)+13.f,r.getWidth()-4.f);
    l.paper=mix(black,inks[tint],lit);l.ink=lit>.5f?letters(tint):milk;
    sticker(l);
}

// The three shapes and what each of them opens.
void Hud::shapes()
{
    for(S32 i=0;i<3;++i)
    {
        const auto& r=mBox[Loop+i];
        if(r.isEmpty())continue;
        const F32 heat=mHeat[Loop+i],x=midX(r),y=midY(r),w=F32(r.getWidth()),h=F32(r.getHeight());
        const bool row=w>2.f*h;
        {
            const Wet wet;
            wet.sheet(x,y,w,h,8.f,mix(milk,paint(),heat));wet.sheet(x,y,w-5.f,h-5.f,6.f,black);
        }
        const std::string opens=titles[mMode==Mode::Pin && heat>.5f?mPin:mMap[i]];
        if(row)
        {
            const F32 wide=llmin(1.75f*(h-12.f),.40f*w);
            printInk(r.mLeft+12.f+.5f*wide,y,wide,stencil(i));
            const F32 left=r.mLeft+24.f+wide,room=r.mRight-left-14.f;
            sign(titles[Loop+i],left,y+13.f,18.f,colors[stencil(i).front().pen],room,Hand::Sign,LLFontGL::LEFT);
            sign(opens,left,y-11.f,14.f,milk,room,Hand::Plain,LLFontGL::LEFT);
        }
        else
        {
            sign(titles[Loop+i],x,y+11.f,14.f,colors[stencil(i).front().pen],w-10.f);
            sign(opens,x,y-11.f,13.f,milk,w-10.f,Hand::Plain);
        }
    }
}

void Hud::book()
{
    const F32 cx=midX(mWork),cy=midY(mWork),open=rush(mPop);
    gl_rect_2d(getLocalRect(),LLColor4(0.f,0.f,.01f,.50f*open));
    station();
    // Paint flies out from under it as it lands.
    const F32 w=F32(mWork.getWidth()),h=F32(mWork.getHeight());
    Graffiti::splash(mWall,paint(),cx-.46f*w,cy+.36f*h,1.05f*open,.4f);
    Graffiti::splash(mWall,alt(),cx+.47f*w,cy-.34f*h,1.15f*open,1.9f);
    const F32 pop=mMotion?.90f+.10f*SignaturePiece::land(mPop):1.f;
    const AurexaProfileDraw::Placed at(cx,cy,mMotion?1.6f*(1.f-SignaturePiece::land(mPop)):0.f,pop,pop,cx,cy);
    Cut page=GraffitiWall::Book;
    if(mSpread)piece(mWall,page,cx,cy,w/page.w,0.f,1.f,.6f);
    else {page.x+=478;page.w=477;page.sw=0;piece(mWall,page,cx,cy,w/page.w);}
    const auto &a=mPage[0],&b=mPage[1];
    const std::string title=mMode==Mode::Mural?std::string(lines[mLine])+" wall  ·  "+(mEnd%2?"right":"left"):
        mMode==Mode::Pin?"Save a shortcut":mMode==Mode::Draw?"Spray shortcuts":mMode==Mode::MapTags?"Edit shortcuts":
        mMode==Mode::Picker?"Choose a tool":mMode==Mode::Paint?"Tag Lab":"Toolbox";
    const auto heading=[&](const LLRect& r,const std::string& words,const LLColor4& ink)
    {
        const F32 y=r.mTop-15.f,wide=span(words,22.f);
        {
            const Wet wet;
            wet.bar(r.mLeft+8.f,y-15.f,r.mLeft+8.f+llmin(wide,r.getWidth()-50.f),y-16.5f,1.7f,ink);
            wet.disc(r.mLeft+14.f+llmin(wide,r.getWidth()-50.f),y-16.5f,1.6f,ink);
        }
        sign(words,r.mLeft+6.f,y,22.f,milk,r.getWidth()-44.f,Hand::Sign,LLFontGL::LEFT);
    };
    heading(a,title,paint());
    const bool picker=mMode==Mode::Picker,menu=mMode==Mode::Menu || picker,editor=mMode==Mode::Paint || mMode==Mode::Mural;
    if(menu)
    {
        for(S32 i=0;i<(picker?S32(std::size(actions)):S32(std::size(menuItems)));++i)
        {
            const S32 id=picker?actions[i]:menuItems[i];
            cell(id,picker && id==(mBinding<0?mDraftTool:mMap[mBinding]));
        }
    }
    else if(mMode==Mode::Pin)
    {
        const S32 who=creatureOf(mPin);
        const F32 x=midX(mBoard),y=midY(mBoard);
        Graffiti::splash(mWall,who<0?paint():inks[creatures[who].ink],x,y,mBoard.getHeight()/215.f,.5f);
        if(who>=0)
        {
            const auto& cut=GraffitiCrew::Pop[who];
            const F32 size=llmin(.55f,.95f*mBoard.getHeight()/cut.h),bob=mMotion?std::sin(5.f*mClock):0.f;
            figure(mArt,cut,{x,y-.5f*cut.h*size,cut.w*size*(1.f-.012f*bob),cut.h*size*(1.f+.016f*bob)},LLColor4::white);
        }
        sign(std::string("Which shape opens ")+titles[mPin]+"?",midX(a),mBoard.mBottom-14.f,15.f,milk,a.getWidth()-8.f);
        shapes();
    }
    else
    {
        canvas(mMode==Mode::Paint?"Draw here or pick a stamp":mMode==Mode::Mural?"Draw here or add a word":
            mMode==Mode::Draw?"Draw one here, or click it":"Pick a shape to change what it opens");
        if(!editor)shapes();
    }
    std::vector<Label> tabs;
    if(editor)
    {
        if(mSpread)heading(b,titles[Ink+mPen],colors[mPen]);
        for(S32 i=0;i<6;++i)
        {
            const auto& r=mBox[Ink+i];
            const bool on=mPen==i;
            const F32 size=llmin(F32(r.getWidth()),F32(r.getHeight()))/220.f*(on?1.12f:.86f)*(1.f+.1f*mHeat[Ink+i]);
            Graffiti::splash(mWall,colors[i],midX(r),midY(r),size,1.1f*i+(on && mMotion?.06f*std::sin(3.f*mClock):0.f));
            if(!on)continue;
            const Wet wet;
            wet.disc(midX(r),midY(r),4.6f,black);wet.disc(midX(r),midY(r),3.2f,milk);
        }
        for(S32 id:{S32(Word),S32(Stamp),S32(Undo),S32(Clear),S32(Restore),S32(Remove)})if(!mBox[id].isEmpty())
            tabs.push_back(tab(mBox[id],id==Word?(mWord==0?"LOVE":mWord==1?"ART":"YO!"):titles[id],mHeat[id],id==Restore || id==Remove || id==Clear?inks[Pink]:paint()));
        for(S32 id:{S32(Stick),S32(Coat)})if(!mBox[id].isEmpty())
        {
            auto l=tab(mBox[id],titles[id],1.f,mHeat[id]>.5f?milk:inks[Yellow]);
            tabs.push_back(l);
        }
        if(!mBox[Action].isEmpty())
        {
            auto l=tab(mBox[Action],std::string("Opens  ")+titles[mDraftTool],mHeat[Action],inks[Cyan]);
            l.mark=markOf(mDraftTool);l.marked=mBox[Action].getWidth()>=130;
            tabs.push_back(l);
        }
    }
    if(!mBox[Assign].isEmpty() && !menu)tabs.push_back(tab(mBox[Assign],mMode==Mode::MapTags?"Try them out":"Edit shortcuts",mHeat[Assign],inks[Cyan]));
    stickers(tabs);
    const auto& r=mBox[Close];
    {
        const Wet wet;
        const F32 heat=mHeat[Close];
        wet.disc(midX(r),midY(r),17.f+heat,milk);wet.disc(midX(r),midY(r),14.5f+heat,mix(black,alarm,heat));
    }
    AeloRPDraw::icon(Icon::Close,centered(r.getCenterX(),r.getCenterY(),15,15),milk,2.2f);
    if(mDrag==Drag::Pen || mDrag==Drag::Trace)
    {
        const Wet wet;
        wet.disc(F32(mCursor.x),F32(mCursor.y),5.6f,milk);wet.disc(F32(mCursor.x),F32(mCursor.y),4.f,colors[mPen]);
    }
}

void Hud::hints()
{
    if(mMode==Mode::PlaceTag)
    {
        const auto r=position(mCursor.x,mCursor.y);
        printInk(r,mDraft);
        const auto& back=mBox[Close];
        std::vector<Label> all{tab(back,"Back",mHeat[Close],inks[Pink])};
        Label l;
        l.words="Click to stick it here  ·  Drag it later  ·  Right-click to edit";l.size=14.f;l.x=.5f*mW;l.y=mFloor+24.f;
        l.wide=llmin(span(l.words,14.f)+20.f,mW-16.f);
        all.push_back(l);stickers(all);
    }
    if(mNow>=mHintUntil)return;
    const F32 left=F32(mHintUntil-mNow),show=mMotion?llmin(1.f,5.f*left):1.f;
    Label l;
    l.words=mHint;l.size=15.f;l.wide=llmin(span(mHint,15.f)+22.f,mW-20.f);l.alpha=show;
    l.paper=paint();l.ink=AeloAppearance::readable(black,paint(),4.5f);
    const bool scene=mMode==Mode::Home || mMode==Mode::PlaceTag || mMode==Mode::World;
    l.x=.5f*mW;l.y=scene?mFloor+(mMode==Mode::World?76.f:mMode==Mode::PlaceTag?58.f:46.f):F32(mWork.mBottom)-4.f;l.turn=-.01f;
    if(!scene)l.y=llmax(18.f,l.y);
    sticker(l);
}
}
