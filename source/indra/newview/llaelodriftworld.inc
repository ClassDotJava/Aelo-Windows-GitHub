// SPDX-License-Identifier: LGPL-2.1-only
// Included inside Drift::Hud. Drift while you play: the studio's own pieces
// laid round the edges of the world. A search bar, the leaning stack of film
// cards, its information card and the tab bar with the sliding pill. Left
// alone they draw back to a small island and a tucked away stack, and open
// again when the pointer comes near. mWake is the top, mStir the bottom.
private:
    static constexpr S32 cardWide=126, cardTall=158, barTall=48, edge=14;
    static constexpr S32 shelfFoot=edge+barTall+12;

    F32 arrive(F32 delay,F32 seconds=.5f) const {return mMoving?ease((mAge-delay)/seconds):1.f;}
    const Tool& shelved(S32 rank) const {return catalogue[shelfOrder[rank]];}
    S32 shelfMost() const {return mW<620?3:mW<980?5:7;}
    F32 shelfShown() const {return between(3.4f,F32(shelfMost()),mStir);}
    static F32 between(F32 a,F32 b,F32 t) {return a+(b-a)*t;}
    static S32 across(S32 a,S32 b,F32 t) {return ll_round(between(F32(a),F32(b),t));}

    // The same slope as the big deck: each card further back is smaller, lower and closer.
    Position stand(S32 rank) const
    {
        const F32 d=F32(rank)-mShelf, q=std::abs(d);
        const F32 s=llmax(.60f,1.f-.070f*q);
        const F32 dx=d>=0.f?66.f*(1.f-std::pow(.90f,d))/.10f:d*100.f;
        const F32 lift=mLift[rank];
        const F32 bob=mMoving?1.4f*std::sin(mClock*F_TWO_PI/5.f+.9f*rank):0.f;
        const F32 up=arrive(.10f+.045f*llclamp(d,0.f,7.f));
        // Tucked away the stack is small and stands behind the bar.
        const F32 small_=between(.60f,1.f,mStir),size=s*small_*(1.f+.07f*lift);
        const F32 tucked=F32(edge+barTall)+50.f*(.45f+.55f*s)-cardTall*.5f*size, stood=shelfFoot+cardTall*.5f*size;
        return {edge+8.f+(cardWide*.5f+dx)*small_,between(tucked,stood,mStir)+bob*(1.f-lift)*mStir+13.f*lift-(1.f-up)*90.f,size,
                (-(llclamp(d,-1.f,1.f)*2.4f+1.f)*(1.f-.8f*lift))*mTilt/16.f,
                (d<0.f?unit(1.f+d*1.05f):unit(shelfShown()-d))*up};
    }
    static bool touches(const Position& p,S32 x,S32 y)
    {
        const F32 a=p.angle*DEG_TO_RAD,c=std::cos(a),s=std::sin(a),px=x-p.x,py=y-p.y;
        return p.alpha>.5f && std::abs(px*c+py*s)<.5f*cardWide*p.scale && std::abs(py*c-px*s)<.5f*cardTall*p.scale;
    }
    S32 shelfAt(S32 x,S32 y) const
    {
        if(overlayOpen() || mH<360)return -1;
        // The raised card is in front of its neighbours.
        if(mInfo>=0 && touches(stand(mInfo),x,y))return mInfo;
        for(S32 i=0;i<toolCount;++i)if(touches(stand(i),x,y))return i;
        return -1;
    }
    S32 shelfEnd() const
    {
        // Measured for the open stack, so its neighbours never shift.
        const F32 d=F32(shelfMost()-1);
        return ll_round(edge+16.f+cardWide*.5f+66.f*(1.f-std::pow(.90f,d))/.10f+.5f*cardWide*llmax(.60f,1.f-.070f*d));
    }
    LLRect infoBox() const
    {
        const S32 left=shelfEnd()+6;
        return mStir<.7f || left+254>mW-edge?LLRect():LLRect(left,shelfFoot+184,left+250,shelfFoot);
    }

    void shelfCard(S32 rank)
    {
        const auto p=stand(rank);
        if(p.alpha<.01f)return;
        const S32 id=shelfOrder[rank];
        const auto& item=catalogue[id];
        const F32 a=p.alpha;
        const Placed pose(p.x,p.y,p.angle,p.scale,p.scale,cardWide*.5f,cardTall*.5f);
        const LLRect card(0,cardTall,cardWide,0);
        shadow(card,13.f,.85f*a);
        fill(card,13.f,paper%a);
        const LLRect art(5,cardTall-5,cardWide-5,60);
        fill(art,9.f,rule%a);
        // One film plays: the card you point at, or the one in front.
        const bool film=mInfo>=0?rank==mInfo:rank==ll_round(mShelf);
        if(film && mMoving && mStir>.5f)mArt.draw(id,art,mClock,a,0.f,0.f,0.f,9.f);
        else mArt.still(id,art,a,9.f);
        fill(LLRect(11,79,51,65),6.f,ink%(.65f*a));
        text("\xE2\x96\xB6 AELO",15,72,36,paper%a,7.5f,Face::Mono);
        headline(item.name,9,46,cardWide-16,ink%a,14.f,Face::Bold);
        text(std::string("aelo/")+item.slug,9,30,cardWide-16,grey%a,10.f);
        text(number(rank+1),9,12,20,grey%a,8.f,Face::Mono);
        text(upper(categories[item.group]),cardWide-9,12,60,grey%a,8.f,Face::Mono,LLFontGL::RIGHT);
        if(id==13 && mUnread>0)
        {
            const std::string count=mUnread>99?"99+":std::to_string(mUnread);
            const auto dot=centered(cardWide-6,cardTall-5,mUnread>9?29:21,21);
            fill(dot,11.f,paper%a);
            LLRect core(dot);core.stretch(-2);
            fill(core,9.f,blue%a);
            label(count,core,paper%a,10.f,Face::Bold);
        }
    }
    void shelf()
    {
        if(mH<360)return;
        for(S32 i=toolCount-1;i>=0;--i)if(i!=mInfo)shelfCard(i);
        if(mInfo>=0)shelfCard(mInfo);
        const auto box=infoBox();
        if(mInfoShow<.01f || mInfoLast<0 || box.isEmpty())return;
        const F32 a=mInfoShow;
        const auto& item=shelved(mInfoLast);
        const Placed slide(-14.f*(1.f-a),0.f,0.f);
        const S32 x=box.mLeft+16,right=box.mRight-16,t=box.mTop;
        shadow(box,18.f,1.3f*a);
        fill(box,18.f,paper%a);
        text(number(mInfoLast+1)+" / 020",x,t-17,80,grey%a,9.f,Face::Mono);
        text("aelo/"+lower(categories[item.group]),x,t-38,190,blue%a,10.f,Face::Mono);
        text(item.name,x,t-59,right-x,ink%a,20.f,Face::Bold);
        // The description, on two lines at the last space that fits.
        const std::string copy=item.copy;
        const auto type=face(Face::Text,12.f);
        std::size_t cut=copy.size();
        while(cut!=std::string::npos && type.width(copy.substr(0,cut))>right-x)cut=copy.rfind(' ',cut-1);
        if(cut==std::string::npos)cut=copy.size();
        text(copy.substr(0,cut),x,t-83,right-x+4,grey%a,12.f);
        if(cut<copy.size())text(copy.substr(cut+1),x,t-99,right-x+4,grey%a,12.f);
        const LLRect tag(x,box.mBottom+34,x+74,box.mBottom+14);
        fill(tag,10.f,ink%a);
        label(upper(categories[item.group]),tag,paper%a,9.f,Face::Mono);
        const LLRect go(right-76,box.mBottom+42,right,box.mBottom+10);
        fill(go,16.f,ink%a);
        label("Open \xE2\x86\x97",go,paper%a,13.f,Face::Bold);
    }

    void tabs()
    {
        const F32 in=arrive(0.f);
        const Placed rise(0.f,-70.f*(1.f-in),0.f);
        shadow(mPill,24.f,1.1f);
        fill(mPill,24.f,paper);
        // The black pill slides to the kind of tool in front.
        const LLRect on(ll_round(mTabFrom),mPill.mTop-5,ll_round(mTabTo),mPill.mBottom+5);
        if(on.getWidth()>8)fill(on,19.f,ink);
        const S32 group=shelved(llclamp(ll_round(mShelf),0,toolCount-1)).group;
        for(S32 i=0;i<8;++i)
        {
            const auto& r=mBox[Tab+i];
            if(r.isEmpty())continue;
            const F32 shown=i==group?1.f:unit(mStir*2.6f-1.6f);
            const F32 over=unit((llmin(mTabTo,F32(r.mRight))-llmax(mTabFrom,F32(r.mLeft)))/llmax(1.f,F32(r.getWidth())));
            if(over<.5f)fill(r,19.f,rule%(.9f*mHeat[Tab+i]*shown));
            label(categories[i],r,mix(ink,paper,over)%shown,13.f);
        }
        const S32 right=mAll.mLeft-10;
        fill(centered(right-56,mPill.getCenterY(),6,6),3.f,mUnread>0 && mMoving?mix(blue,rgb(0xa9bdff),.5f+.5f*std::sin(mClock*F_TWO_PI/2.f)):blue);
        text(number(ll_round(mShelf)+1)+" / 20",right,mPill.getCenterY(),52,ink,11.f,Face::Mono,LLFontGL::RIGHT);
    }

    // Search, the way you face and your voice, on one line. Drawn back it is
    // an island with the mark, the compass and the microphone.
    void topBar()
    {
        const F32 in=arrive(0.f),wide=unit(mWake*2.6f-1.6f);
        const Placed drop(0.f,70.f*(1.f-in),0.f);
        shadow(mBar,24.f,1.f);
        fill(mBar,24.f,paper);
        const auto& key=mBox[Stack];
        fill(key,19.f,mix(ink,blue,mHeat[Stack]));
        {
            const Placed spin(F32(key.mLeft+19),F32(key.getCenterY()),mMoving?-18.f*std::sin(mClock*F_TWO_PI/6.f)-90.f*mHeat[Stack]:0.f);
            mArt.mark(centered(0,0,20,20));
        }
        text("The stack",key.mLeft+35,key.getCenterY(),66,paper%wide,13.f);
        text("20",key.mRight-13,key.getCenterY(),18,mist%wide,9.f,Face::Mono,LLFontGL::RIGHT);
        const auto& f=mBox[Find];
        if(!f.isEmpty())
        {
            const auto tone=mix(grey,blue,mHeat[Find])%wide;
            glyph(Icon::Search,LLRect(f.mLeft+8,f.mTop,f.mLeft+28,f.mBottom),tone,15);
            text("Search tools\xE2\x80\xA6",f.mLeft+36,f.getCenterY(),f.getWidth()-92,mix(mist,ink,mHeat[Find])%wide,14.f);
            if(f.getWidth()>210)
            {
                const auto chip=centered(f.mRight-27,f.getCenterY(),46,20);
                fill(chip,6.f,rule%wide);
                label("Ctrl K",chip,grey%wide,9.f,Face::Mono);
            }
        }
        bearing();
        microphone(wide);
        if(mBar.getWidth()>=820)text(mHour+" SLT",mBox[Mic].mLeft-14,mBar.getCenterY(),110,grey%wide,11.f,Face::Mono,LLFontGL::RIGHT);
    }
    // The ruler slides under a fixed mark, so turning around is smooth.
    void bearing()
    {
        const auto& b=mBox[Bearing];
        if(b.isEmpty())return;
        static constexpr const char* dirs[]={"N","NE","E","SE","S","SW","W","NW"};
        const F32 step=llclamp(b.getWidth()/190.f,.9f,1.5f), half=b.getWidth()*.5f;
        const S32 y=b.getCenterY()+5, middle=b.getCenterX();
        for(S32 k=S32(std::ceil((mHeading-half/step)/15.f));k<=S32(std::floor((mHeading+half/step)/15.f));++k)
        {
            const F32 dx=(k*15.f-mHeading)*step, near_=unit(1.f-std::abs(dx)/30.f), alpha=unit((half-std::abs(dx))/40.f);
            const S32 x=middle+ll_round(dx);
            if(k%3==0)
            {
                const S32 d=((k/3)%8+8)%8;
                text(dirs[d],x,y,34,mix(mix(grey,blue,mHeat[Bearing]),ink,near_)%alpha,d%2?10.f:12.f+near_,d%2?Face::Mono:Face::Bold,LLFontGL::HCENTER);
            }
            else fill(centered(x,y,2,5),1.f,mist%alpha);
        }
        const S32 degrees=(ll_round(mHeading)%360+360)%360;
        text(llformat("%03d\xC2\xB0",degrees),middle+2,b.mBottom+8,40,blue,9.f,Face::Mono,LLFontGL::HCENTER);
        fill(centered(middle,b.mTop-2,14,3),1.5f,blue);
    }
    void microphone(F32 wide)
    {
        const auto& m=mBox[Mic];
        const bool live=voiceOn();
        const F32 lit=mHeat[Mic];
        fill(m,19.f,live?blue:mix(ink,blue,lit));
        const auto knob=centered(m.mLeft+19,m.getCenterY(),26,26);
        // The ring opens with your voice.
        if(live && mTalk>.02f)fill(centered(knob.getCenterX(),knob.getCenterY(),28+ll_round(8.f*mTalk),28+ll_round(8.f*mTalk)),18.f,paper%.30f);
        fill(knob,13.f,paper);
        glyph(Icon::Voice,knob,live?blue:ink,14);
        if(wide<.02f)return;
        text(live?"Live":"Mic off",m.mLeft+39,m.getCenterY(),52,paper%wide,13.f);
        for(S32 i=0;i<4;++i)
        {
            const F32 wave=live?.22f+.78f*mTalk*(.55f+.45f*std::sin(mClock*F_TWO_PI*(1.f+.25f*i)+1.7f*i)):.20f;
            fill(centered(m.mRight-31+i*6,m.getCenterY(),3,llmax(4,ll_round(18.f*wave))),1.5f,paper%((live?1.f:.55f)*wide));
        }
    }

    // Arriving somewhere sets its name as the headline, on light that fades
    // into the world. A few seconds later it folds into the small card.
    void headlinePlace()
    {
        const F32 a=mHero;
        if(a<.01f)return;
        const S32 w=llmin(mW,1180), top=mH, tall=llmin(mH-120,390);
        constexpr S32 nx=10,ny=8;
        const auto tone=[&](S32 i,S32 j)
        {
            const F32 u=F32(i)/nx,v=F32(j)/ny,k=unit(1.35f*(1.f-std::sqrt(u*u+v*v)));
            return mix(rgb(0xf7f7fa),rgb(0xdfe6ff),unit(u*.9f+v*.35f))%(.96f*a*k*k*(3.f-2.f*k));
        };
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
        const auto point=[&](S32 i,S32 j){gGL.color4fv(tone(i,j).mV);gGL.vertex2f(F32(w)*i/nx,top-F32(tall)*j/ny);};
        for(S32 i=0;i<nx;++i)for(S32 j=0;j<ny;++j)
        {
            point(i,j);point(i,j+1);point(i+1,j+1);point(i,j);point(i+1,j+1);point(i+1,j);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        const S32 y=mH-edge+8-mDrop;
        const auto line=[&](F32 from){return ease((mHeroAge-from)/.55f)*a;};
        const F32 first=line(0.f),second=line(.09f),third=line(.18f);
        text("WORLD /",24,y-23,66,blue%first,10.f,Face::Mono);
        text(mWhere,82,y-23,320,grey%first,10.f,Face::Mono);
        const LLRect tile(24,y-40+ll_round(10.f*(1.f-first)),76,y-92+ll_round(10.f*(1.f-first)));
        shadow(tile,14.f,first);
        fill(tile,14.f,paper%first);
        if(first>.02f)mArt.mark(centered(tile.getCenterX(),tile.getCenterY(),40,40),first);
        headline(region(),90,y-66-ll_round(26.f*(1.f-second)),llmin(w,mW)-150,ink%second,56.f);
        headline(parcel(),24,y-122-ll_round(26.f*(1.f-third)),llmin(w,mW)-90,rgb(0x84858f)%third,50.f);
    }
    // Small it is a globe and a name. Open it says exactly where.
    void place()
    {
        const auto& r=mBox[Region];
        const F32 in=arrive(.05f)*(1.f-mHero),lit=mHeat[Region],more=unit(mWake*2.f-1.f);
        if(in<.01f || r.isEmpty())return;
        const Placed slide(-20.f*(1.f-in),0.f,0.f);
        shadow(r,17.f,in);
        fill(r,17.f,mix(paper,rgb(0xeef2ff),lit)%in);
        const S32 pad=across(6,8,mWake),size=r.getHeight()-2*pad;
        const LLRect tile(r.mLeft+pad,r.mTop-pad,r.mLeft+pad+size,r.mTop-pad-size);
        rounded(tile,between(11.f,12.f,mWake),mix(rgb(0x6f92ff),rgb(0x8ea9ff),lit)%in,mix(blue,rgb(0x3f70ff),lit)%in);
        AeloNativePremium::Isoline::globe(F32(tile.getCenterX()),F32(tile.getCenterY()),size*.31f+lit,paper,
                                          mMoving?mClock*F_TWO_PI/12.f:.7f,in);
        const S32 x=tile.mRight+across(8,11,mWake),span=r.mRight-x-8;
        text("WORLD /",x,r.mTop-14,50,blue%(in*more),9.f,Face::Mono);
        text(mWhere,x+46,r.mTop-14,span-46,grey%(in*more),9.f,Face::Mono);
        text(region(),x,across(r.getCenterY(),r.mTop-32,mWake),span,ink%in,14.f,Face::Bold);
        text(parcel(),x,r.mTop-50,span,grey%(in*more),12.f);
    }
    void world()
    {
        headlinePlace();
        place();
        shelf();
        topBar();
        tabs();
    }
