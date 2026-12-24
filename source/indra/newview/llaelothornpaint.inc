// SPDX-License-Identifier: LGPL-2.1-only
// Torn cloth with room for a line. x and y are the middle of its flat band.
void Hud::banner(F32 x,F32 y,F32 wide,F32 tall,F32 alpha,F32 turn)
{
    const F32 natural=wide*Art::ribbon.h/Art::ribbon.w;
    shadow(mArt,Art::ribbon,{x,y,wide,turn,1.f,tall/natural},.75f*alpha,.06f*tall);
    const F32 top=y+(1.f-Art::ribbon.py)*tall,v=.94f;
    if(turn!=0.f || tall>=natural)put(mArt,Art::ribbon,{x,y,wide,turn,1.f,tall/natural},LLColor4(v,v,v,alpha));
    else SignaturePiece::frame<4,2>(mArt,Art::ribbon,x-.5f*wide,top,x+.5f*wide,top-tall,{0,84,256,340},{0,Art::ribbon.h},tall/Art::ribbon.h,LLColor4(v,v,v,alpha));
}

// A spiked seal. barred drives a bone thorn through it, awake lights it.
void Hud::medal(S32 id,const Cut& c,F32 barred,F32 awake)
{
    const auto& r=mBox[id];
    if(r.isEmpty())return;
    const F32 s=scale(),h=mHeat[id],wide=1.03f*r.getWidth()*(1.f+.07f*h-(mButton[id]->hasMouseCapture()?.06f:0.f));
    const F32 come=mMotion?land((mArrive-.42f-.1f*(Clean-id))/1.f):1.f,seen=mOpen*(come>0.f?1.f:0.f);
    const F32 x=.5f*(r.mLeft+r.mRight),y=.5f*(r.mBottom+r.mTop)+(1.f-come)*110.f*s;
    const Pose p{x,y,wide,.05f*mSway+.22f*h};
    shadow(mArt,c,p,.8f*seen,3.f*s);
    ember(x,y,.92f*wide,.92f*wide,(.36f*h+awake*(.42f+.2f*mPulse))*seen);
    const F32 v=(.82f+.18f*h)*(1.f-.28f*unit(barred));
    put(mArt,c,{x,y,wide},LLColor4(v,v,v,seen));
    lift(mArt,c,{x,y,wide},LLColor4(1.f,.55f,.42f,(.24f*h+.5f*awake)*seen));
    if(barred>.01f)
    {
        const F32 out=(1.f-barred)*.9f*wide;
        const Pose nail{x+.02f*wide+out,y+.02f*wide+out,.4f*wide,.75f*F_PI};
        shadow(mArt,Art::spike,nail,.8f*unit(barred)*seen,2.f*s);
        put(mArt,Art::spike,nail,LLColor4(.96f,.96f,.96f,unit(2.f*barred)*seen));
    }
}

void Hud::paintHeader()
{
    const F32 s=scale(),t=mMotion?mTime:0.f;
    const auto& logo=mBox[Brand];
    const F32 x=.5f*(logo.mLeft+logo.mRight),y=.5f*(logo.mBottom+logo.mTop),h=mHeat[Brand];
    if(logo.getWidth()<60)medal(Brand,Art::gear,0.f,0.f);
    else
    {
        const F32 come=mMotion?land((mArrive-.1f)/1.1f):1.f,seen=mOpen*unit(4.f*come);
        const F32 wide=llmin(F32(logo.getWidth()),logo.getHeight()*2.74f)*(1.f+.02f*h);
        const Pose word{x,y+(1.f-come)*90.f*s,wide};
        shadow(mArt,Art::word,word,.9f*seen,2.5f*s);
        ember(x,y,.62f*wide,.34f*wide,(.05f*mPulse+.24f*h)*seen);
        put(mArt,Art::word,word,LLColor4(.93f,.93f,.93f,seen));
        lift(mArt,Art::word,word,LLColor4(1.f,.5f,.38f,(.05f*mPulse+.34f*h)*seen));
        if(mMotion)gleam(mArt,Art::word,word,SignatureRest::pass(mTime,13.f,.62f),.3f*seen,.08f);
        // The T has not stopped bleeding.
        const F32 beat=t/5.3f,life=beat-std::floor(beat);
        if(mMotion && life<.6f)
        {
            const F32 swell=unit(life/.34f),fall=llmax(0.f,life-.34f)/.26f;
            const LLVector2 from=spotAt(Art::word,word,136.f,214.f);
            put(mArt,Art::drop,{from.mV[VX],from.mV[VY]-(3.f+62.f*fall*fall)*s,4.6f*s*(.35f+.65f*swell),0.f,1.f,1.f+.5f*fall},LLColor4(1.f,1.f,1.f,swell*unit(3.f*(1.f-fall))*seen));
        }
    }
    const auto& place=mBox[Region];
    if(!place.isEmpty())
    {
        // An iron board on two chains. It swings when somebody touches it.
        const F32 come=mMotion?land((mArrive-.2f)/1.15f):1.f,seen=mOpen*(come>0.f?1.f:0.f),hot=mHeat[Region];
        const F32 wide=F32(place.getWidth()),cx=.5f*(place.mLeft+place.mRight),cy=.5f*(place.mBottom+place.mTop);
        const F32 long_=mH-cy,a=mSign.turn,up=(1.f-come)*130.f*s;
        const Pose sign{cx+long_*std::sin(a),mH-long_*std::cos(a)+up,wide,a,1.f,1.32f};
        const F32 k=wide/Art::sign.w;
        for(S32 side:{-1,1})
        {
            const LLVector2 ring=spotAt(Art::sign,sign,side<0?159.f:738.f,14.f);
            chain(mArt,Art::links,LLVector2(cx+side*.3215f*wide,mH+6.f+up),ring,0.f,26.f*k,LLColor4(1.f,1.f,1.f,seen));
        }
        shadow(mArt,Art::sign,sign,.85f*seen,4.f*s);
        ember(sign.x,sign.y,.5f*wide,40.f*s,.3f*hot*seen);
        put(mArt,Art::sign,sign,LLColor4(.95f,.95f,.95f,seen));
        lift(mArt,Art::sign,sign,LLColor4(1.f,.55f,.42f,.24f*hot*seen));
        if(mMotion)gleam(mArt,Art::sign,sign,SignatureRest::pass(mTime,17.f,.1f),.26f*seen,.07f);
        const bool two=wide>150.f;
        const F32 size=llmax(10.5f,.05f*wide),room=.71f*wide,rise=two?.034f*wide:-.012f*wide;
        const F32 ox=-std::sin(a),oy=std::cos(a);
        const F32 low=.002f*wide;
        write(mPlace,sign.x+ox*(rise+low),sign.y+oy*(rise+low),room,size,mix(bone,pearl,hot)%seen,Face::Serif,LLFontGL::HCENTER,a);
        if(two)write(mClock,sign.x+ox*(low-.031f*wide),sign.y+oy*(low-.031f*wide),room,llmax(9.f,.0365f*wide),mix(mist,garnet,.3f*hot)%seen,Face::Serif,LLFontGL::HCENTER,a);
    }
    const bool talk=voiceOn();
    medal(Talk,Art::mic,mNail[0].value,talk?1.f:0.f);
    medal(Audio,Art::speaker,mNail[1].value,0.f);
    medal(Clean,Art::hide,0.f,0.f);
}

// The world as the camera would take it, seen through a pointed window.
void Hud::thumbnail(S32 id,F32 x,F32 y,F32 k,F32 active)
{
    // Where the stone ends, from the middle of the sill, in the painting's pixels.
    static constexpr F32 stone[][2]={{-64.f,176.f},{-58.f,184.f},{-53.f,217.f},{-47.f,231.f},{-36.f,246.f},{-24.f,257.f},{-12.f,264.f},{0.f,266.f},
        {12.f,263.f},{24.f,256.f},{36.f,245.f},{47.f,229.f},{53.f,211.f},{59.f,184.f},{64.f,176.f}};
    const auto& shot=mShots[id];
    const F32 hot=mHeat[Wide+id],bright=active+.7f*hot*(1.f-active);
    const F32 w=128.f*k,h=270.f*k,foot=y-4.f*k;
    const F32 ratio=(w/h)*mFilm.getHeight()/llmax(1.f,F32(mFilm.getWidth()));
    const F32 push=mMotion?.025f*(1.f+std::sin(.5f*mTime+2.f*id))+.14f*hot+
        (mPlaying && id==mShot?.1f*std::fmod(progress()*3.f,1.f):0.f):0.f;
    const F32 zoom=shot.zoom*(1.f+push);
    const F32 du=.5f*llmin(1.f,ratio)/zoom,dv=.5f*llmin(1.f,1.f/llmax(.01f,ratio))/zoom;
    const F32 cx=llclamp(.5f-shot.panX/shot.zoom,du,1.f-du),cy=llclamp(.5f-shot.panY/shot.zoom,dv,1.f-dv);
    const bool textured=mReady && !mPrivate && mFilm.isComplete() && gGL.getTexUnit(0)->bind(&mFilm);
    if(!textured)gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto strip=[&](const LLColor4& low,const LLColor4& high,F32 from,F32 to)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(const auto& p:stone)for(S32 up:{0,1})
        {
            const F32 px=x+p[0]*k,top=(p[1]+4.f)*k,py=mixed(from,up?to:from,1.f)*top;
            const F32 v=py/h;
            gGL.color4fv((up?high:low).mV);
            if(textured)gGL.texCoord2f(cx+du*2.f*(px-x)/w,cy+dv*(2.f*v-1.f));
            gGL.vertex2f(px,foot+py);
        }
        gGL.end();
    };
    // Dead glass until it is chosen: dim, and a little red.
    const F32 v=llclamp((.68f+.32f*bright)*(1.f+.01f*shot.exposure),.3f,1.f),red=1.f-.3f*(1.f-bright);
    if(textured)strip(LLColor4(v,v*red,v*red,mOpen),LLColor4(v,v*red,v*red,mOpen),0.f,1.f);
    else strip(rgb(0x4a0c0c)%mOpen,rgb(0x120406)%mOpen,0.f,1.f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    // The thickness of the wall lies over the top of it.
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for(const auto& p:stone)
    {
        const F32 top=foot+(p[1]+4.f)*k,side=std::abs(p[0])/64.f;
        gGL.color4fv((ink%(.9f*mOpen)).mV);gGL.vertex2f(x+p[0]*k,top);
        gGL.color4fv((ink%0.f).mV);gGL.vertex2f(x+p[0]*k,top-(52.f+40.f*side)*k);
    }
    gGL.end();
    for(S32 side:{-1,1})
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(S32 i=0;i<2;++i)
        {
            const F32 py=foot+i*190.f*k;
            gGL.color4fv((ink%(.8f*mOpen)).mV);gGL.vertex2f(x+side*63.f*k,py);
            gGL.color4fv((ink%0.f).mV);gGL.vertex2f(x+side*40.f*k,py);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
    if(!textured)put(mArt,Art::skull,{x,y+118.f*k,96.f*k},LLColor4(.8f,.7f,.7f,.9f*mOpen));
}

void Hud::paintRack()
{
    const F32 k=mRackK,t=mMotion?mTime:0.f,one=92.f/Art::arch.w*k;
    for(S32 i=0;i<3;++i)
    {
        const F32 come=mMotion?land((mArrive-.45f-.14f*i)/1.05f):1.f,seen=come>0.f?mOpen:0.f;
        if(seen<.004f)continue;
        const F32 on=mChosen[i],h=mHeat[Wide+i],x=mRackX+94.f*i*k,y=mRackY+(1.f-come)*190.f*k+2.f*h*k;
        const Pose arch{x,y,92.f*k*(1.f+.02f*h)};
        shadow(mArt,Art::arch,arch,.8f*seen,4.f*k);
        if(on+h>.01f)glow(mArt,Art::arch,arch,fire%((.52f*on+.24f*h)*seen));
        thumbnail(i,x,y,one*(1.f+.02f*h),on);
        const F32 v=.78f+.22f*unit(on+h);
        put(mArt,Art::arch,arch,LLColor4(v,v,v,seen));
        lift(mArt,Art::arch,arch,LLColor4(1.f,.46f,.32f,(.2f*on*(1.f+.5f*mPulse)+.14f*h)*seen));
        if(mMotion)gleam(mArt,Art::arch,arch,SignatureRest::pass(mTime,14.f,.21f*i),.26f*seen,.2f);
        // A small flame stands in the one the camera is in.
        if(on>.02f)
        {
            flame(x,y+3.f*k,7.f*k*on,.35f+.5f*h,40+i,on*seen);
            if(mMotion && i==mShot)sparks(x,y+12.f*k,30.f*k,70.f*k,5,60+i,.8f*on*seen);
        }
        banner(x,y-13.f*k,84.f*k,30.f*k,seen);
        write(cuts[i],x,y-13.f*k,62.f*k,llmax(9.5f,12.f*k),mix(mix(mist,bone,h),pearl,on)%seen,Face::Serif);
    }
    const F32 come=mMotion?smooth((mArrive-.5f)/.8f):1.f;
    if(come<.01f)return;
    // The rail, wet as far as the drop has come.
    const F32 y=mRackY-35.f*k,left=mRackX-30.f*k,wide=248.f*k*come,h=llmax(mHeat[Wire],mGrab==Wire?1.f:0.f);
    const auto bar=[&](F32 from,F32 to,F32 thick,const LLColor4& tint)
    {
        const auto& c=Art::rail;
        SignaturePiece::paint(mArt,c.x+ll_round(c.w*from),c.y,llmax(1,ll_round(c.w*(to-from))),c.h,1,1,tint,
            [&](F32 u,F32 v){return LLVector2(left+wide*mixed(from,to,u),y+(v-.5f)*thick);});
    };
    bar(0.f,1.f,8.4f*k,LLColor4(0.f,0.f,0.f,.5f*mOpen));
    bar(0.f,1.f,6.f*k,LLColor4(.95f,.95f,.95f,mOpen));
    const F32 slide=mPlaying && mMotion?llmin(2.f,progress()*2.5f):mSlide,at=mRackX+94.f*slide*k;
    {
        Bright on;
        bar(0.f,llclamp((at-left)/llmax(1.f,wide),0.f,1.f),6.f*k,garnet%((.75f+.25f*mPulse)*mOpen));
    }
    for(S32 i=0;i<3;++i)if(come>.99f)
        put(mArt,Art::star,{mRackX+94.f*i*k,y,17.f*k*(1.f+.2f*mChosen[i])},LLColor4(1.f,1.f,1.f,mOpen));
    for(S32 side:{0,1})put(mArt,Art::star,{left+side*wide,y,24.f*k,0.f},LLColor4(1.f,1.f,1.f,mOpen));
    if(come>.99f)
    {
        const F32 stretch=llclamp(std::abs(mGoal-mSlide),0.f,1.f);
        ember(at,y-7.f*k,(17.f+8.f*h)*k,(19.f+8.f*h)*k,(.42f+.24f*h+.12f*mPulse)*mOpen);
        put(mArt,Art::drop,{at,y-6.f*k,(10.5f+2.f*h)*k,.35f*llclamp(mGoal-mSlide,-1.f,1.f),1.f,1.f+.24f*stretch+.05f*mPulse},LLColor4(1.f,1.f,1.f,mOpen));
        lift(mArt,Art::drop,{at,y-6.f*k,(10.5f+2.f*h)*k},LLColor4(1.f,.8f,.7f,(.2f+.4f*h)*mOpen));
    }
    // How long the three of them take.
    const F32 d=mHeat[Duration],hx=mRackX-28.f*k,hy=mRackY-57.f*k;
    const Pose glass{hx,hy,15.f*k*(1.f+.06f*d),mFlip.value+.03f*drift(t,12.f)};
    relic(Art::hourglass,glass,d,mOpen,1.5f*k);
    const std::string lasts=llformat("%d seconds",mSeconds);
    const F32 size=llmax(9.5f,11.5f*k),reach=measure(lasts,size,Face::Serif);
    stain(hx+14.f*k+.5f*reach,hy,reach,1.15f*size,0.f,.78f*mOpen);
    write(lasts,hx+14.f*k,hy,90.f*k,size,mix(mist,pearl,d)%mOpen,Face::Serif,LLFontGL::LEFT);
}

// What the ribbon under the eye says.
void Hud::paintName()
{
    const bool compact=mH<410,stacked=!compact && mW<=585,dragging=mGrab==Wire || (mGrab==Play && mScrubbing);
    const F32 s=scale(),x=.5f*mW,h=mHeat[Play],come=mMotion?land((mArrive-.55f)/1.f):1.f;
    const F32 y=(compact?11.f:stacked?66.f:21.f*s)-(1.f-come)*70.f*s;
    const F32 px=llmax(9.5f,12.6f*s),wide=compact?F32(mSeat.getWidth())+18.f:stacked?120.f:164.f*s,tall=compact?22.f:stacked?30.f:42.f*s;
    banner(x,y,wide,tall,mOpen);
    if(h>.01f)ember(x,y,.45f*wide,.5f*tall,.34f*h*mOpen);
    std::string label=dragging?std::string(cuts[mShot]):mPlaying?(compact || stacked?std::string(cuts[mShot]):llformat("Playing  %s",cuts[mShot])):compact?"Play":"Play sequence";
    if(measure(label,px,Face::Serif)>.72f*wide)label=mPlaying || dragging?cuts[mShot]:"Play";
    const F32 rise=mPlaying?.1f*tall:0.f;
    write(label,x,y+rise,.72f*wide,px,mix(bone,pearl,h)%mOpen,Face::Serif);
    if(!mPlaying)return;
    // Three veins that fill, one for each window.
    const F32 full=.46f*wide,left=x-.5f*full,low=y-.13f*tall,thick=llmax(1.6f,2.f*s);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto vein=[&](F32 a,F32 b,const LLColor4& tint)
    {
        gGL.color4fv(tint.mV);
        gGL.vertex2f(a,low);gGL.vertex2f(b,low);gGL.vertex2f(b,low+thick);
        gGL.vertex2f(a,low);gGL.vertex2f(b,low+thick);gGL.vertex2f(a,low+thick);
    };
    for(S32 i=0;i<3;++i)
    {
        const F32 a=left+full*i/3.f+1.5f*s,b=left+full*(i+1)/3.f-1.5f*s,part=unit(3.f*progress()-i);
        vein(a,b,ink%(.8f*mOpen));
        if(part>0.f)vein(a,mixed(a,b,part),garnet%mOpen);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
    ember(left+full*progress(),low,12.f*s,12.f*s,.6f*mOpen);
}

// The frame of every window here: iron, bone and four roses.
void Hud::altar(F32 l,F32 t,F32 r,F32 b,F32 u,F32 on)
{
    const F32 k=.36f*u,e=Art::panel.pad*k;
    const auto around=[&](F32 dx,F32 dy,const LLColor4& tint)
    {
        SignaturePiece::paint(mArt,Art::panel.sx,Art::panel.sy,Art::panel.sw,Art::panel.sh,1,1,tint,
            [&](F32 p,F32 q){return LLVector2(mixed(l-e,r+e,p)+dx,mixed(b-e,t+e,q)+dy);});
    };
    around(2.f*u,-7.f*u,LLColor4(0.f,0.f,0.f,.85f*on));
    {
        Bright glowing;
        around(0.f,0.f,fire%((.12f+.06f*mPulse)*on));
    }
    SignaturePiece::frame<6,4>(mArt,Art::panel,l,t,r,b,{0,176,306,472,602,758},{0,232,286,429},k,LLColor4(1.f,1.f,1.f,on));
}

void Hud::paintSheet()
{
    const auto& panel=mPanel;
    const bool tight=mW<=585 || mH<410;
    const F32 u=tight?1.f:llclamp(mSize.sheet,1.f,1.25f);
    const F32 on=mMotion?smooth(mPanelAge/.16f):1.f,fall=mMotion?land(mPanelAge/.62f):1.f;
    // The whole altar comes down as one piece, then every line lights up.
    const F32 dy=(1.f-fall)*64.f*u;
    const F32 l=panel.mLeft-17.f*u,r=panel.mRight+17.f*u,t=panel.mTop+(tight?14.f:31.f*u)+dy,b=panel.mBottom-14.f*u+dy;
    altar(l,t,r,b,u,on);
    if(mMotion && mPanelAge<1.2f)ember(.5f*(l+r),t-14.f*u,150.f*u,46.f*u,.5f*unit(1.f-mPanelAge/1.2f));
    const F32 hy=mBox[Close].getCenterY()+dy,x=panel.mLeft+16.f*u,right=panel.mRight-15.f*u;
    static constexpr const char* titles[]={"Inventory","Outfits","Nearby chat","Light","Lens","Tools","Thorn"};
    const F32 middle=.5f*(l+r),title=llmin(28.f*u,.86f*(2.f*(panel.mTop-mBox[Close].getCenterY())));
    write(titles[llclamp(mSheet,0,6)],middle,hy,right-x-72.f*u,title,mix(bone,pearl,.4f)%on,Face::Gothic);
    if(panel.mTop-mBox[Close].getCenterY()>24.f*u)
    {
        // A line of iron grows out from under the title.
        const F32 grown=mMotion?smooth((mPanelAge-.12f)/.4f):1.f,low=hy-19.f*u;
        put(mArt,Art::rail,{middle,low,.78f*(right-x)*grown,0.f,1.f,.62f},LLColor4(1.f,1.f,1.f,.9f*on));
        put(mArt,Art::star,{middle,low,13.f*u*grown},LLColor4(1.f,1.f,1.f,on));
    }
    {
        const F32 h=mHeat[Close],cx=F32(mBox[Close].getCenterX()),wide=25.f*u*(1.f+.08f*h);
        ember(cx,hy,22.f*u,22.f*u,.5f*h*on);
        relic(Art::blank,{cx,hy,wide,.2f*h},h,on,2.f*u);
        for(S32 side:{-1,1})put(mArt,Art::spike,{cx,hy,5.4f*u,side*.785f+.5f*h*F_PI_BY_TWO},LLColor4(1.f,.95f,.9f,on));
    }
    S32 order=0;
    // One line: what lies there, its name, and a word or an eye at the end.
    const auto row=[&](S32 id,const Cut& mark,const std::string& label,const std::string& note=std::string(),S32 eye=-1)
    {
        const auto& box=mBox[id];
        if(box.isEmpty())return;
        const F32 seen=on*(mMotion?smooth((mPanelAge-.1f-.035f*order)/.16f):1.f),heat=mHeat[id];
        ++order;
        const F32 y=.5f*(box.mBottom+box.mTop)+dy,end=box.mRight-3.f,tall=F32(box.getHeight()),away=(1.f-seen)*14.f*u;
        if(heat>.01f)
        {
            ember(x+.4f*(right-x),y,.62f*(right-x),.8f*tall,.22f*heat*seen);
            put(mArt,Art::rail,{.5f*(x+right),y-.47f*tall,right-x,0.f,1.f,.4f},LLColor4(1.f,.8f,.7f,.7f*heat*seen));
        }
        // Every line has its seal. What is not one already lies on a blank.
        const F32 seal=llmin(29.f*u,.84f*tall)*(1.f+.07f*heat),cx=x+13.f*u;
        const bool struck=(mark.x==Art::skull.x && mark.y==Art::skull.y) || (mark.x==Art::bell.x && mark.y==Art::bell.y) ||
            (mark.x==Art::gear.x && mark.y==Art::gear.y);
        relic(struck?mark:Art::blank,{cx,y,seal,.12f*heat*(struck?0.f:1.f)},heat,seen,1.5f*u);
        if(!struck)
        {
            const F32 grown=llmin(.7f*seal,.8f*seal*mark.w/mark.h);
            const Pose at{cx+(mark.px-.5f)*grown,y+(mark.py-.5f)*grown*mark.h/mark.w,grown};
            put(mArt,mark,at,LLColor4(1.f,1.f,1.f,seen));
            lift(mArt,mark,at,LLColor4(1.f,.92f,.84f,(.42f+.3f*heat)*seen));
        }
        const F32 reserve=eye>=0?40.f*u:note.empty()?0.f:measure(note,11.5f*u,Face::Plain)+10.f*u;
        write(label,x+36.f*u-away,y,end-x-38.f*u-reserve,12.8f*u,mix(bone,pearl,heat)%seen,Face::Plain,LLFontGL::LEFT);
        if(eye>=0)
        {
            const F32 open=mToggle[eye],ex=end-15.f*u,w=33.f*u;
            if(open<.99f)put(mArt,Art::shut,{ex,y+2.f*u,w},LLColor4(.95f,.95f,.95f,(1.f-open)*seen));
            if(open>.01f)
            {
                ember(ex,y,.62f*w,.45f*w,.42f*open*seen);
                put(mArt,Art::white,{ex,y,w,0.f,1.f,open},LLColor4(.7f,.62f,.6f,seen));
                put(mArt,Art::iris,{ex+.05f*w*mGazeX/9.5f,y,.4f*w,0.f,1.f,open},LLColor4(1.f,1.f,1.f,seen));
                put(mArt,Art::pupil,{ex+.05f*w*mGazeX/9.5f,y,.07f*w,0.f,1.f,open*.9f},LLColor4(1.f,1.f,1.f,seen));
            }
        }
        else write(note,end,y,reserve,11.5f*u,mix(mist,pearl,heat)%seen,Face::Plain,LLFontGL::RIGHT);
    };
    // Iron, wet with blood as far as the star that is pulled along it.
    const auto pulled=[&](F32 left,F32 end,F32 y,F32 share,F32 h,F32 k,F32 seen)
    {
        const F32 at=mixed(left,end,share);
        const auto bar=[&](F32 a,F32 c,const LLColor4& tint){SignaturePiece::paint(mArt,Art::rail.x,Art::rail.y,Art::rail.w,Art::rail.h,1,1,tint,[&](F32 p,F32 q){return LLVector2(mixed(a,c,p),y+(q-.5f)*6.4f*u);});};
        bar(left-7.f,end+7.f,LLColor4(1.f,1.f,1.f,seen));
        {
            Bright wet;
            if(at>left+.5f)bar(left-7.f,at,garnet%seen);
        }
        ember(at,y,(24.f+8.f*h)*k*u,(24.f+8.f*h)*k*u,(.45f+.2f*h)*seen);
        relic(Art::star,{at,y,(30.f+4.f*h)*k*u,.8f*share},h,seen,1.5f*u);
        put(mArt,Art::drop,{at,y-1.f*u,7.f*k*u},LLColor4(1.f,1.f,1.f,seen));
    };
    if(mSheet==Brand)
    {
        row(Motion,Art::star,"Thorn motion","",0);
        row(Sounds,Art::bell,"Sound cues","",1);
        if(const auto& box=mBox[Size];!box.isEmpty())
        {
            const F32 seen=on*(mMotion?smooth((mPanelAge-.1f-.035f*order)/.16f):1.f);
            row(Size,Art::window,"Size",mSize.words());
            pulled(mSize.from,mSize.to,.5f*(box.mBottom+box.mTop)+dy,mSize.share(),mHeat[Size],.8f,seen);
        }
        row(Restore,Art::hourglass,"Restore the three shots");
        row(Themes,Art::skull,"Themes");row(Prefs,Art::gear,"Viewer settings");
    }
    else if(mSheet==Lens || mSheet==Light)
    {
        const bool lens=mSheet==Lens;
        const auto& box=mBox[Adjust];
        const auto& shot=mShots[mShot];
        const F32 y=.5f*(box.mBottom+box.mTop)+dy,up=y+box.getHeight();
        write(llformat("%s %s",cuts[mShot],lens?"zoom":"exposure"),x,up,right-x-70.f*u,13.f*u,bone%on,Face::Serif,LLFontGL::LEFT);
        write(lens?llformat("%.2f×",shot.zoom):llformat("%+d%%",ll_round(shot.exposure)),right,up,68.f*u,13.f*u,pearl%on,Face::Serif,LLFontGL::RIGHT);
        pulled(box.mLeft+7.f,box.mRight-7.f,y,level(),llmax(mHeat[Adjust],mGrab==Adjust?1.f:0.f),1.f,on);
        row(Reset,Art::hourglass,"Reset this shot");
        row(Preview,Art::iris,"Play sequence",llformat("%d s",mSeconds));
        row(Back,Art::arch,"Back to the windows");
    }
    else if(mSheet==Chat)
    {
        const auto& box=mBox[Send];
        LLRect field(ll_round(x),box.mTop-2,box.mLeft-3,box.mBottom+2);field.translate(0,ll_round(dy));
        gl_rect_2d(field,rgb(0x1b1210)%(.95f*on));
        put(mArt,Art::rail,{.5f*(field.mLeft+field.mRight),F32(field.mBottom),F32(field.getWidth()),0.f,1.f,.6f},LLColor4(1.f,1.f,1.f,on));
        const F32 h=mHeat[Send],cx=F32(box.getCenterX()),cy=box.getCenterY()+dy;
        if(h>.01f)ember(cx,cy,30.f*u,22.f*u,.5f*h*on);
        write("Send",cx,cy,box.getWidth()-2.f,12.8f*u,mix(bone,pearl,h)%on,Face::Bold);
        row(Nearby,Art::quill,"Nearby chat");row(Full,Art::scroll,"Conversations");
        row(People,Art::skull,"People");row(Back,Art::arch,"Back to the windows");
        if(mSay->getVisible() && std::abs(dy)<1.f)drawChild(mSay);
    }
    else
    {
        const bool looks=mSheet==Outfits;
        const auto& pins=mPins[looks];
        const auto& full=mBox[Full];
        if(mEntries.empty())write(AurexaRLV::blocked("showinv")?"Inventory hidden":looks?"No saved outfits":"No worn items",
            .5f*(x+right),panel.getCenterY()+dy,right-x,13.f*u,mist%on,Face::Serif);
        for(S32 i=0;i<3 && 3*mPage+i<S32(mEntries.size());++i)
        {
            const auto& item=mEntries[3*mPage+i];
            const bool pinned=std::find(pins.begin(),pins.end(),item.id)!=pins.end();
            row(Row+i,looks?Art::gown:Art::keyB,item.name);
            // A pinned thing has a thorn through it.
            const auto& box=mBox[Pin+i];
            const F32 h=mHeat[Pin+i],px=box.mRight-16.f*u,py=.5f*(box.mBottom+box.mTop)+dy;
            if(pinned || h>.01f)ember(px,py,16.f*u,16.f*u,(pinned?.4f:.3f*h)*on);
            put(mArt,Art::spike,{px,py,8.5f*u,pinned?2.7f:.7f-.3f*h},LLColor4(1.f,1.f,1.f,(pinned?1.f:.55f+.45f*h)*on));
        }
        if(!mEntries.empty())
        {
            const F32 mid=full.getCenterY()+full.getHeight()+dy;
            write(llformat("%s   %d / %d",looks?"Saved":"Wearing",mPage+1,(S32(mEntries.size())+2)/3),.5f*(x+right),mid,right-x-90.f,11.5f*u,mist%on,Face::Serif);
            for(S32 i=Prev;i<=Next;++i)if(!mBox[i].isEmpty())
                put(mArt,Art::spike,{F32(mBox[i].getCenterX()),mid,7.5f*u*(1.f+.2f*mHeat[i]),i==Prev?F_PI_BY_TWO:-F_PI_BY_TWO},LLColor4(1.f,1.f,1.f,(.7f+.3f*mHeat[i])*on));
        }
        row(Full,looks?Art::candles:Art::chest,looks?"All outfits":"Open inventory");
    }
}

void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(mClean || mSheet>=0 || mW<=585 || mBox[Region].isEmpty())return;
    // Seals on the same line as the sign, from its points outwards.
    const S32 y=mBox[Region].getCenterY(),cx=mBox[Region].getCenterX(),d=llmax(38,ll_round(38.f*scale())),step=d+5;
    const S32 reach=mBox[Region].getWidth()/2+d/2+6;
    const S32 left=mBox[Brand].mRight+d/2+4,right=mBox[Talk].mLeft-d/2-4;
    for(S32 a=cx-reach,b=cx+reach;S32(seats.size())<places && (a>=left || b<=right);a-=step,b+=step)
    {
        if(a>=left)seats.push_back(centered(a,y,d,d));
        if(b<=right && S32(seats.size())<places)seats.push_back(centered(b,y,d,d));
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // Struck like a coin: it lands hard, rings and settles.
    const F32 s=llmax(1.f,scale()),hit=mMotion?AeloToolSeat::press(face,.42f):1.f,left=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=face.held?.24f:face.open && !face.target?.5f:1.f,heat=face.target?1.f:face.heat;
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop),wide=1.06f*seat.getWidth()*hit*(1.f+.06f*heat-(face.down?.06f:0.f));
    const Pose p{x,y,wide,.3f*left*left*std::cos(19.f*left)};
    if(!face.held)shadow(mArt,Art::blank,p,.8f*seen,3.f*s);
    ember(x,y,.95f*wide,.95f*wide,(.45f*heat+.8f*left*left)*seen);
    const F32 v=.82f+.18f*heat;
    put(mArt,Art::blank,p,LLColor4(v,v,v,seen));
    lift(mArt,Art::blank,p,LLColor4(1.f,.55f,.42f,(.24f*heat+.5f*left*left)*seen));
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if(face.open)
    {
        for(S32 i=0;i<4;++i)put(mArt,Art::spike,{x,y,.09f*wide,i*F_PI_BY_TWO},LLColor4(1.f,1.f,1.f,seen));
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        return;
    }
    const S32 d=ll_round(.42f*wide);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY()-1,d,d),ink%seen);
    AeloRPDraw::icon(glyph,centered(seat.getCenterX(),seat.getCenterY(),d,d),mix(bone,pearl,heat)%seen);
}

void Hud::draw()
{
    if(mW<1 || mH<1)return;
    const F32 s=scale();
    if(mOpen>.005f)
    {
        const bool small=mW<=585 || mH<410;
        const auto windows=[&]
        {
            for(S32 i=Inventory;i<=Lens;++i)keycap(i,mBox[i],mHeat[i],mButton[i]->hasMouseCapture());
            if(mSheet>=0 || mClean)keycap(Tools,mBox[Tools],mHeat[Tools],false);
        };
        if(!small){paintBriar();windows();}
        paintEye();paintPetals();
        if(small)windows();
        paintName();
        if(mSheet<0)paintRack();
        paintHeader();
        if(mSheet>=0)paintSheet();
    }
    paintWrath();
    if(mClean)
    {
        const auto& r=mBox[Leave];
        const F32 y=F32(r.getCenterY()),x=F32(r.getCenterX()),h=mHeat[Leave],alpha=.84f+.16f*h;
        banner(x+8.f,y,F32(r.getWidth()),38.f,alpha);
        if(h>.01f)ember(x,y,70.f,24.f,.4f*h);
        put(mArt,Art::hide,{r.mLeft+20.f,y,34.f+3.f*h},LLColor4(1.f,1.f,1.f,alpha));
        write(mPlaying?"Stop":"Show controls",x+14.f,y,r.getWidth()-58.f,12.f,mix(bone,pearl,h)%alpha,Face::Serif);
    }
    else if(mNow<mUntil)
    {
        // Word from below the sign.
        const F32 px=12.5f*llmax(1.f,s),wide=llmin(mW-16.f,measure(mHint,px,Face::Serif)+90.f*llmax(1.f,s)),fade=unit(F32(mUntil-mNow)*3.f);
        const F32 x=.5f*mW,y=mH-headerHeight(mW,mH)-19.f*llmax(1.f,s);
        banner(x,y,wide,40.f*llmax(1.f,s),fade);
        write(mHint,x,y,wide-60.f,px,bone%fade,Face::Serif);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}
