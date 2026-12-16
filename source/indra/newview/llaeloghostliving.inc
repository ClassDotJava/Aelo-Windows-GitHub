// SPDX-License-Identifier: LGPL-2.1-only
// What moves in Ghostlight. Prints, lantern and moons hang from real springs,
// Wisp is soft and lags behind its own head, and the camera throws the name of
// a place into the air. The painted art stays whole; it only gets a body.

// One painted piece on a soft sheet. at() turns a spot on the piece, counted
// from its middle, into a spot on the screen.
template<class Bend> void Hud::cloth(S32 sx,S32 sy,S32 sw,S32 sh,F32 w,F32 h,S32 cols,S32 rows,const LLColor4& tint,const Bend& at)
{
    mAtlas.bend(sx,sy,sw,sh,cols,rows,tint,[&](F32 u,F32 v){return at((u-.5f)*w,(v-.5f)*h);},[](F32,F32){return 1.f;});
}

// Light that crosses a piece from the left, softly, wherever it is bent or turned.
template<class Bend> void Hud::gleam(S32 sx,S32 sy,S32 sw,S32 sh,F32 w,F32 h,F32 at,F32 strength,const Bend& place)
{
    if(!mMotion || at<-.3f || at>1.3f || strength<=0.f)return;
    gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
    mAtlas.bend(sx,sy,sw,sh,22,2,LLColor4(1.f,1.f,1.f,strength),[&](F32 u,F32 v){return place((u-.5f)*w,(v-.5f)*h);},[&](F32 u,F32 v)
    {
        const F32 d=(u-at-(v-.5f)*h/w*.45f)/.17f;
        return std::exp(-d*d);
    });
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
}

// A painted plate with its shadow and that light.
void Hud::plate(const LLRect& r,S32 sx,S32 sy,S32 sw,S32 sh,F32 at,F32 strength,S32 lift)
{
    mAtlas.shade(r,sx,sy,sw,sh,lift,1.f);
    mAtlas.draw(r,sx,sy,sw,sh);
    const F32 x=(r.mLeft+r.mRight)*.5f,y=(r.mTop+r.mBottom)*.5f;
    gleam(sx,sy,sw,sh,F32(r.getWidth()),F32(r.getHeight()),at,strength,[&](F32 px,F32 py){return LLVector2(x+px,y+py);});
}

void Hud::sprite(F32 x,F32 y,F32 w,F32 h,S32 sx,S32 sy,S32 sw,S32 sh,F32 alpha,F32 turn)
{
    const F32 c=std::cos(turn),s=std::sin(turn);
    cloth(sx,sy,sw,sh,w,h,1,1,LLColor4(1.f,1.f,1.f,alpha),[&](F32 px,F32 py){return LLVector2(x+c*px-s*py,y+s*px+c*py);});
}

// How far a piece has come in when the HUD appears: 0 away, a little past 1, then 1.
F32 Hud::landed(F32 from,F32 seconds) const
{
    const F32 u=SignatureRest::unit((mBirth-from)/seconds)-1.f;
    return 1.f+u*u*(2.5f*u+1.5f);
}

F32 Hud::away(const SignatureRest::Part& part,F32 from) const
{
    return llmax(mStage,1.f-F32(part))+1.f-landed(from,.8f);
}

const char* Hud::tells(S32 id)
{
    switch(id)
    {
        case Inventory: return SignatureRest::about("Inventory");
        case Outfits: return SignatureRest::about("Outfits");
        case People: return SignatureRest::about("People");
        case Chat: return SignatureRest::about("Chat");
        case Themes: return "Change how everything looks";
        case Count: return "Every tool in one place";
        case Shutter: return "Take a private picture";
        case Roll: return "Your last four pictures";
        case Place: return SignatureRest::about("Places");
        case Search: return SignatureRest::about("Search");
        case Alerts: return SignatureRest::about("Alerts");
        case Talk: return SignatureRest::about("Voice");
        case Profile: return "Your profile";
        case Tools: return "Ghostlight settings";
        default: return nullptr;
    }
}

// The artwork stays out. These only step back for whoever turned that on.
void Hud::rest(bool here,F32 dt)
{
    const S32 x=mMouseX,y=mMouseY;
    const bool keep=!SignatureRest::allowed() || overlayOpen() || mQuiet || mSight || mHolding;
    const bool middle=std::abs(y-mH/2)<mD*2;
    const bool head=here && y>=mH-(mHead>.5f?100:6);
    const bool side=here && middle && (x<(mSide>.5f?mD+44:6) || x>=mW-(mSide>.5f?mD+44:6));
    const bool foot=here && y<(mFoot>.5f?150:8) && std::abs(x-mW/2)<230;
    mHead.step(head,keep || mVoice,mNow,dt,mMotion);
    const bool back=mSide.step(side,keep,mNow,dt,mMotion,1.5f);
    if(mFoot.step(foot,keep || mMailBeat>0.f,mNow,dt,mMotion,1.5f) || back)playSignature("wake");
    if(mCard.step(mNow,dt) && !overlayOpen() && !mQuiet)playSignature("arrive");
}

void Hud::live(F32 dt)
{
    constexpr S32 prints[]={Inventory,Outfits,People,Chat,Themes};
    mNote.step(!overlayOpen() && !mQuiet && !mHolding && tells(mHover)?mHover:-1,dt,mMotion);
    if(mPage==Page::Kit)
    {
        const bool on[]={gSavedSettings.getBOOL("AeloGhostlightMotion"),gSavedSettings.getBOOL("AeloGhostlightSounds"),mGrain,mPins};
        for(S32 i=0;i<4;++i)mFlip[i]=mMotion?mFlip[i]+((on[i]?1.f:0.f)-mFlip[i])*(1.f-std::exp(-14.f*dt)):on[i]?1.f:0.f;
    }
    const F32 u=mFlight*mFlight*(3.f-2.f*mFlight);
    const S32 cx=mW/2;
    const F32 lens=F32(mWings[Shutter].getCenterY())-200.f*away(mFoot,.1f);
    const F32 a=mTime*F_TWO_PI/5.f;
    if(!mMotion)
    {
        for(S32 i=0;i<6;++i){mHang[i]=Swing{};mPop[i]=Swing{i==5?mKeyHeat:mHeat[prints[i]],0.f};}
        mLamp=mBell=mMoon=Swing{};
        mNeedle=Swing{mHeading,0.f};
        mLens=Swing{std::max({mHeat[Shutter],mHeat[Roll],mHeat[Wisp],mHeat[Cues]}),0.f};
        mBirth=9.f;mBody={F32(cx),lens+3.f,0.f,0.f,true};
        return;
    }
    mBirth=llmin(9.f,mBirth+dt);
    // Turning the camera carries everything that hangs.
    const F32 turned=std::remainder(mHeading-mLastHeading,360.f);
    mLastHeading=mHeading;
    const F32 push=dt>0.f?llclamp(turned/dt,-150.f,150.f)*.0016f:0.f;
    for(S32 i=0;i<6;++i)
    {
        const F32 hot=i==5?mKeyHeat:mHeat[prints[i]];
        const F32 breeze=.020f*std::sin(mTime*1.25f+1.9f*i)+.011f*std::sin(mTime*2.3f+.8f*i);
        mHang[i].step(dt,(push+breeze)*(1.f-hot),58.f+5.f*i,3.2f);
        mPop[i].step(dt,hot,260.f,17.f);
    }
    mLamp.step(dt,push*1.5f+.030f*std::sin(mTime*1.7f)*(1.f-mHeat[Talk]),44.f,2.6f);
    mBell.step(dt,push*1.2f+.11f*mHeat[Alerts]*std::sin(mTime*15.f),95.f,3.6f);
    mMoon.step(dt,push*1.8f+.05f*std::sin(mTime*1.1f),30.f,2.f);
    const F32 off=std::remainder(mHeading-mNeedle.a,360.f);
    mNeedle.step(dt,mNeedle.a+off,70.f,7.f);
    mLens.step(dt,std::max({mHeat[Shutter],mHeat[Roll],mHeat[Wisp],mHeat[Cues]}),190.f,17.f);
    if(mMailBeat>mLastMail+.2f){mHang[3].v+=2.2f;mSeal.v+=12.f;}
    if(mLastMail>.62f && mMailBeat<=.62f)mBody.vy+=230.f;
    mLastMail=mMailBeat;
    mSeal.step(dt,0.f,170.f,9.f);

    // Wisp flies like something light on a string: it goes past the place a
    // little, comes back, and its tail arrives last.
    const bool visit=mFlight>.06f && mVisitor>=0;
    const F32 idle=(.5f-.5f*std::cos(2.f*a))*(1.f-u);
    const F32 hot=llmax(mHeat[Cues],mHeat[Wisp]);
    F32 gx=cx+11.f*idle*std::sin(a),gy=lens+4.f+30.f*idle+10.f*hot;
    gx+=mChase*llclamp((mMouseX-gx)*.17f,-26.f,26.f);
    gy+=mChase*llclamp((mMouseY-gy)*.17f,0.f,16.f)-9.f*mRest;
    if(mCard.standing() && mCard.age<3.f)gy+=26.f;
    if(visit){gx=F32(mPerchX);gy=F32(mPerchY)+9.f+3.f*std::sin(2.6f*mTime);}
    if(!mBody.placed)mBody={F32(cx),lens-70.f,0.f,0.f,true};
    const F32 before=mBody.vx;
    for(F32 left=dt;left>0.f;left-=.008f)
    {
        const F32 h=llmin(left,.008f);
        mBody.vx+=((gx-mBody.x)*48.f-mBody.vx*8.6f)*h;
        mBody.vy+=((gy-mBody.y)*48.f-mBody.vy*8.6f)*h;
        mBody.x+=mBody.vx*h;mBody.y+=mBody.vy*h;
    }
    const F32 speed=std::sqrt(mBody.vx*mBody.vx+mBody.vy*mBody.vy);
    // A soft thing keeps wobbling after a hard stop.
    mJelly.step(dt,llclamp((mBody.vx-before)*.0025f,-.22f,.22f),210.f,6.f);
    mDrop-=dt;
    if(speed>120.f && mDrop<=0.f)
    {
        mDrop=.035f;
        mTrail[mTrailAt++%mTrail.size()]={mBody.x,mBody.y,0.f};
    }
    for(auto& spark:mTrail)spark.age+=dt;
}

// Wisp, anywhere and at any size. vx and vy are how fast it goes there.
void Hud::ghost(F32 x,F32 y,F32 size,F32 heat,bool smile,bool asleep,F32 vx,F32 vy,F32 jelly)
{
    const F32 t=mMotion?mTime:0.f;
    const F32 lagX=llclamp(-vx*.034f,-.42f*size,.42f*size),lagY=llclamp(-vy*.022f,-.26f*size,.2f*size);
    const F32 tall=1.f+llclamp(std::abs(vy)*.00035f,0.f,.14f)+(asleep?.02f*std::sin(1.9f*t):.012f*std::sin(2.6f*t));
    const F32 breath=1.f+.07f*std::sin(2.6f*t);
    SignatureRest::glow(x,y-size*.04f,size*1.35f*breath,size*1.25f*breath,mint%(.20f+.14f*heat));
    const auto body=[&](F32 px,F32 py)
    {
        // The crown leads. Further down it follows later and waves more.
        const F32 low=SignatureRest::unit(.5f-py/size),soft=low*low;
        const F32 wave=mMotion?std::sin(t*4.6f+low*4.2f)*.055f*size*soft:0.f;
        return LLVector2(x+px*(2.f-tall)+lagX*soft+wave+jelly*size*(py/size),y+py*tall+lagY*soft);
    };
    cloth(800,0,400,400,size,size,6,7,LLColor4(1.f,1.f,1.f,1.f),body);
    const F32 blink=asleep?.1f:mMotion && !smile?1.f-.96f*std::pow(llmax(0.f,std::cos(3.77f*t+.4f)),45.f):1.f;
    const F32 lookX=mMotion?size*.055f*llclamp(F32(mMouseX-x)/110.f,-1.f,1.f):0.f;
    const F32 lookY=mMotion?size*.030f*llclamp(F32(mMouseY-y)/110.f,-1.f,1.f):0.f;
    const F32 fx=x+lookX+llclamp(vx*.006f,-.06f*size,.06f*size)+jelly*size*.07f,fy=y+size*.07f*tall+lookY;
    sprite(fx,fy,size*.5f,size*.2f*blink,820,smile?510:420,200,80);
    if(smile)for(S32 side:{-1,1})SignatureRest::glow(fx+side*size*.25f,fy-size*.13f,size*.14f,size*.10f,rgb(0xff8f9c)%.34f);
    for(S32 side:{-1,1})
    {
        const F32 wave=std::sin(3.77f*t+side),hello=side>0?heat:0.f;
        const F32 up=hello*(.11f+.035f*std::sin(13.f*t));
        sprite(x+side*size*.31f+lagX*.28f,y-size*(.098f+.055f*wave*(1.f-hello)-up)+lagY*.25f,size*.26f,size*.22f,
               1030,420,140,120,1.f,-side*.8f-.4f*wave*(1.f-hello)+hello*(1.15f+.3f*std::sin(13.f*t)));
    }
}

void Hud::companion()
{
    const F32 t=mMotion?mTime:0.f;
    const F32 u=mFlight*mFlight*(3.f-2.f*mFlight);
    const F32 rest_=mRest*(1.f-u),hot=llmax(mHeat[Cues],mHeat[Wisp]);
    const F32 joy=mMotion?llmax(mFriendBeat,mExpose<1.05f?1.f-mExpose/1.05f:0.f):0.f;
    const F32 jump=std::sin(F_PI*joy);
    const F32 k=llmin(404,mW-18)/404.f;
    const F32 size=(66.f+9.f*hot+3.f*rest_*std::sin(2.f*t)+10.f*jump)*llclamp(k,.72f,1.f)*SignatureRest::unit(landed(.45f,.6f));
    const F32 x=mBody.x,y=mBody.y+19.f*jump-70.f*SignatureRest::unit(mStage);
    if(size<6.f)return;
    for(std::size_t i=0;i<mTrail.size();++i)
    {
        const auto& spark=mTrail[i];
        const F32 left=1.f-spark.age/.75f;
        if(left<=0.f)continue;
        const F32 drift=14.f*(1.f-left),side=SignatureRest::chance(S32(i))*2.f-1.f;
        SignatureRest::glow(spark.x,spark.y,26.f*left+6.f,26.f*left+6.f,mint%(.30f*left));
        sprite(spark.x+side*12.f,spark.y-drift+8.f*side,17.f*left,17.f*left,1740,0,240,240,left);
    }
    if(mHolding && !mSight)
    {
        const F32 held=llclamp(F32(mNow-mDownAt)/.36f,0.f,1.f);
        for(S32 i=0;i<28;++i)
        {
            const F32 ang=F_TWO_PI*i/28.f;
            const bool lit=held*28.f>i;
            SignatureRest::glow(x+43.f*std::sin(ang),y+43.f*std::cos(ang),lit?9.f:4.f,lit?9.f:4.f,(lit?ivory:mint)%(lit?.95f:.4f));
        }
    }
    ghost(x,y,size,hot,joy>.06f || u>.94f || (mMailBeat>.04f && mMailBeat<.62f) || (mCard.standing() && mCard.age<2.2f),rest_>.75f,
          mBody.vx,mBody.vy,mJelly.a);
    if(rest_>.7f)
        for(S32 i=0;i<2;++i)
        {
            const F32 p=std::fmod(.38f*t+i*.5f,1.f);
            text("z",ll_round(x+22.f+14.f*p),ll_round(y+16.f+27.f*p),20,fade(ivory,std::sin(p*F_PI)),.92f);
        }
    if(joy>0.f)
        for(S32 i=0;i<7;++i)
        {
            const F32 ang=F_PI*(.05f+.9f*i/6.f),far_=size*(.45f+.75f*(1.f-joy));
            sprite(x+std::cos(ang)*far_,y+std::sin(ang)*far_,6.f+15.f*jump,6.f+15.f*jump,1740,0,240,240,jump,ang);
        }
    letter(x,y,size);
}

// Wisp looks over the top of an open page, half hidden behind it.
void Hud::peek()
{
    const F32 size=llmin(64.f,F32(mH-mPanel.mTop)*1.35f);
    // The empty roll has Wisp in the middle of it already.
    if(size<34.f || (album() && mRoll.empty()))return;
    const F32 u=SignatureRest::ease(SignatureRest::unit(mReveal*1.6f-.6f)),t=mMotion?mTime:0.f;
    const F32 x=mPanel.mRight-mPanel.getWidth()*.22f+5.f*std::sin(.7f*t);
    ghost(x,mPanel.mTop-size*.5f+size*.72f*u+2.f*std::sin(1.9f*t),size,.35f,mHeat[Back]>.4f,false,0.f,0.f,0.f);
}

// Mail leaves the Chat print, flies over and lands in Wisp's hands.
void Hud::letter(F32 x,F32 y,F32 size)
{
    if(mMailBeat<=.01f || !mMotion)return;
    const auto& chat=mWings[Chat];
    const F32 p=SignatureRest::unit((1.f-mMailBeat)/.38f),u=p*p*(3.f-2.f*p),lift=std::sin(F_PI*u);
    const F32 sx=F32(chat.getCenterX())+160.f*away(mSide,.2f),sy=F32(chat.getCenterY())+10.f;
    const F32 hx=x+size*.42f,hy=y-8.f;
    const F32 ex=SignatureRest::blend(sx,hx,u),ey=SignatureRest::blend(sy,hy,u)+lift*llmin(130.f,mH*.15f);
    const F32 a=llmin(1.f,llmin(9.f*(1.f-mMailBeat),5.f*mMailBeat)),turn=(1.f-u)*-.5f+.35f*lift*std::sin(9.f*p)+.08f*std::sin(5.f*mTime)*u;
    const F32 k=(.7f+.45f*lift+.3f*u);
    for(S32 i=1;i<6 && p<1.f;++i)
    {
        const F32 q=llmax(0.f,u-.045f*i);
        sprite(SignatureRest::blend(sx,hx,q),SignatureRest::blend(sy,hy,q)+std::sin(F_PI*q)*llmin(130.f,mH*.15f),15.f-2.f*i,15.f-2.f*i,1740,0,240,240,a*(1.f-.17f*i));
    }
    SignatureRest::glow(ex,ey,34.f*k,28.f*k,ivory%(.34f*a));
    const F32 c=std::cos(turn),s=std::sin(turn);
    const auto corner=[&](F32 px,F32 py){gGL.vertex2f(ex+k*(c*px-s*py),ey+k*(s*px+c*py));};
    const auto fold=[&](const LLColor4& ink,std::initializer_list<LLVector2> shape)
    {
        gGL.color4fv(fade(ink,a).mV);
        for(const auto& v:shape)corner(v.mV[VX],v.mV[VY]);
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    fold(rgb(0x7d5a2c),{{-16,-11},{16,-11},{16,11},{-16,-11},{16,11},{-16,11}});
    fold(rgb(0xfff3d6),{{-15,-10},{15,-10},{15,10},{-15,-10},{15,10},{-15,10}});
    fold(rgb(0xe9cf9d),{{-15,-10},{15,-10},{0,3}});
    fold(rgb(0xf8e3b8),{{-15,10},{0,-3},{15,10}});
    gGL.end();
    AurexaProfileDraw::ellipse(centered(ll_round(ex),ll_round(ey-2.f*k),ll_round(9.f*k),ll_round(9.f*k)),fade(rgb(0xe06a60),a),fade(rgb(0xa13339),a));
}

// A print on its clip. It hangs from the top, leans into the pointer and
// the paper lifts at the corners.
void Hud::wingPrint(S32 index,const LLRect& box,F32 hot,bool down)
{
    constexpr S32 actions[]={Inventory,Outfits,People,Chat,Themes,Tools};
    if(box.isEmpty())return;
    const S32 side=index<3?-1:1,id=actions[index],row=index%3;
    const F32 t=mMotion?mTime:0.f,pop=mPop[index].a;
    // The neighbours make room.
    F32 room=0.f;
    if(row>0)room-=mPop[index-1].a;
    if(row<2)room+=mPop[index+1].a;
    const F32 come=1.f-landed(.16f+.09f*row,.75f);
    const F32 w=mD*(1.f+.15f*pop-(down?.05f:0.f)),h=w*300.f/340.f;
    const F32 pinX=F32(box.getCenterX())-side*(9.f*pop-210.f*come);
    const F32 pinY=F32(box.getCenterY())+mD*300.f/680.f+9.f*room+4.f*pop;
    const F32 tilt=mHang[index].a+side*(row==1?-.05f:.035f)*(1.f-llclamp(pop,0.f,1.f))+.35f*come*side;
    const F32 c=std::cos(tilt),s=std::sin(tilt);
    const F32 lookX=llclamp((mMouseX-pinX)/(w*.5f),-1.f,1.f)*hot,lookY=llclamp((mMouseY-(pinY-h*.5f))/(h*.5f),-1.f,1.f)*hot;
    const auto paper=[&](F32 dx,F32 dy,F32 grow)
    {
        return [=,this](F32 px,F32 py)
        {
            const F32 low=SignatureRest::unit(.5f-py/h);
            // Lean toward the pointer, seen from the front.
            const F32 depth=1.f+(px/w*lookX+py/h*lookY)*.17f;
            const F32 curl=mMotion?low*low*(1.4f*std::sin(t*1.9f+index+px/w*4.f)+4.5f*hot*std::abs(px/w)):0.f;
            const F32 qx=px*grow*depth,qy=(py-h*.5f)*grow*depth+curl;
            return LLVector2(pinX+dx+c*qx-s*qy,pinY+dy+s*qx+c*qy);
        };
    };
    const S32 sx=index*340;
    cloth(sx,1228,340,300,w,h,4,4,LLColor4(0.f,.015f,.04f,.20f),paper(side*-4.f,-9.f-5.f*pop,1.06f));
    cloth(sx,1228,340,300,w,h,4,4,LLColor4(0.f,.015f,.04f,.34f),paper(side*-2.f,-4.f-3.f*pop,1.015f));
    cloth(sx,1228,340,300,w,h,4,4,LLColor4(1.f,1.f,1.f,1.f),paper(0.f,0.f,1.f));
    const auto spot=[&](F32 fx,F32 fy){return paper(0.f,0.f,1.f)(fx*w,fy*h);};
    // Wisp is the lamp here. Whatever it comes near is lit.
    const auto face=spot(0.f,.08f);
    const F32 gap=std::sqrt((mBody.x-face.mV[VX])*(mBody.x-face.mV[VX])+(mBody.y-face.mV[VY])*(mBody.y-face.mV[VY]));
    const F32 lit=SignatureRest::unit(1.f-gap/220.f);
    SignatureRest::glow(face.mV[VX],face.mV[VY],w*.52f,h*.42f,mint%(.10f+.16f*llmax(lit,hot)+.04f*std::sin(1.7f*t+index)));
    gleam(sx,1228,340,300,w,h,SignatureRest::pass(t,9.f,.14f*index),.34f,paper(0.f,0.f,1.f));
    // Painted stars that come and go in the dark of the picture.
    for(S32 i=0;i<3;++i)
    {
        const F32 beat=std::pow(.5f+.5f*std::sin(t*(1.3f+.3f*i)+2.1f*i+index),5.f);
        const auto star=spot(-.27f+.27f*i+.05f*SignatureRest::chance(i,index),.17f+.13f*SignatureRest::chance(index,i));
        sprite(star.mV[VX],star.mV[VY],w*.13f*beat,w*.13f*beat,1740,0,240,240,beat*(.5f+.5f*hot),.3f*t);
    }
    if(hot>.01f)
        for(S32 i=0;i<4;++i)
        {
            const F32 p=std::fmod(t*.55f+i*.25f,1.f),fly=std::sin(F_PI*p)*hot;
            const auto at=spot((i%2?.46f:-.46f)+.05f*std::sin(6.f*p+i),-.4f+.95f*p);
            sprite(at.mV[VX],at.mV[VY],13.f*fly,13.f*fly,1740,0,240,240,fly);
        }
    std::string label=titles[id];
    if(id==Inventory && mD<90)label="Items";
    if(index==5)label=mD<72?"Tools":"All tools";
    if(id==Chat)label="Chat";
    const auto line=spot(0.f,-.26f);
    lettering(label,ll_round(line.mV[VX]),ll_round(line.mV[VY]),ll_round(w*.74f),ebony,(mD>=96?.92f:mD<60?.68f:.8f)*(1.f+.08f*pop));
    if(id==Chat && mUnread>0)
    {
        // A wax seal instead of words, so the print keeps its name.
        const auto wax=spot(side*-.40f,.34f);
        const F32 d=(mUnread>9?25.f:22.f)*(1.f+.5f*mSeal.a)*llclamp(mD/96.f,.8f,1.f);
        const S32 ex=ll_round(wax.mV[VX]),ey=ll_round(wax.mV[VY]);
        SignatureRest::glow(wax.mV[VX],wax.mV[VY],d*1.1f,d*1.1f,rgb(0xff6d60)%(.24f+.08f*std::sin(2.4f*t)));
        AurexaProfileDraw::ellipse(centered(ex,ey-2,ll_round(d)+2,ll_round(d)+2),fade(ebony,.5f));
        AurexaProfileDraw::ellipse(centered(ex,ey,ll_round(d)+2,ll_round(d)+2),rgb(0xffb1a4),rgb(0x8f2a31));
        AurexaProfileDraw::ellipse(centered(ex,ey,ll_round(d),ll_round(d)),rgb(0xe0594f),rgb(0xb8383d));
        text(mUnread>99?std::string("99+"):std::to_string(mUnread),ex,ey,ll_round(d)+4,ivory,mUnread>99?.74f:.92f);
    }
}

void Hud::drawAllTools(const LLRect& box,bool over,bool down)
{
    if(overlayOpen() || mQuiet || mSight || box.isEmpty())return;
    mKeyOver=over;
    auto key=box;
    key.translate(ll_round(llmax(mStage,1.f-F32(mSide))*170.f),0);
    wingPrint(5,key,over && !mMotion?1.f:mKeyHeat,down);
    if(mVisitor==Count && mFlight>.06f && !AeloOriginMotion::haunt.flying())companion();
}

// One line about a tool, on a slip that slides out from behind it.
void Hud::slip()
{
    const F32 a=mNote.show;
    const char* line=tells(mNote.id);
    if(a<=.01f || !line)return;
    const auto& r=mNote.id==Count?mKeyPrint:mWings[mNote.id];
    if(r.isEmpty())return;
    const S32 w=llmin(mW-20,ll_round(LLFontGL::getFontSansSerifSmall()->getWidth(std::string(line))*1.04f)+34);
    const S32 slide=ll_round(16.f*(1.f-a));
    const bool print=mNote.id==Inventory || mNote.id==Outfits || mNote.id==People || mNote.id==Chat || mNote.id==Themes || mNote.id==Count;
    S32 x=r.getCenterX(),y=r.mBottom-24+slide;
    if(print)
    {
        const S32 side=x<mW/2?1:-1;
        x+=side*(mD/2+w/2+14-slide);
        y=r.getCenterY()-21;
    }
    else if(r.getCenterY()<mH/2)y=137-slide;
    x=llclamp(x,w/2+10,mW-w/2-10);
    const auto box=centered(x,y,w,30);
    shade(x,y-5,w+80,78,.75f*a);
    using AurexaProfileDraw::rounded;
    rounded(box,15.f,fade(brass,.95f*a),fade(rgb(0x7d5a2c),.95f*a));
    LLRect inner(box);inner.stretch(-1);
    rounded(inner,14.f,fade(rgb(0x12344a),.97f*a),fade(rgb(0x071825),.98f*a));
    for(S32 side:{-1,1})sprite(F32(side<0?box.mLeft:box.mRight),F32(y),11.f,11.f,1740,0,240,240,a);
    text(line,x,y,w-16,fade(ivory,a),1.04f,false);
}

// The lens throws the name of the place into the air above the scene.
void Hud::projector(F32 lensX,F32 lensY)
{
    if(!mCard.standing() || mW<560 || mH<560)return;
    const F32 a=mCard.fade(),t=mCard.age,open=mCard.in(.05f,.55f),x=mW*.5f,y=mH-158.f;
    const F32 flick=1.f-.16f*std::pow(SignatureRest::chance(ll_round(mTime*24.f)),9.f);
    const F32 half=llmin(250.f,mW*.3f)*open,beam=a*flick*SignatureRest::unit(1.5f-.75f*t);
    const F32 top=SignatureRest::blend(lensY+20.f,y-6.f,open);
    if(beam>.01f)
    {
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
        gGL.begin(LLRender::TRIANGLES);
        const auto v=[&](F32 px,F32 py,F32 k){gGL.color4fv(fade(mint,k*beam).mV);gGL.vertex2f(px,py);};
        // Brightest along the middle, nothing at the two edges.
        for(S32 i=0;i<3;++i)
        {
            const F32 wide=1.f-.28f*i,glow=.062f;
            for(S32 side:{-1,1})
            {
                v(lensX,lensY,glow);v(lensX+side*15.f*wide,lensY,0.f);v(x+side*half*wide,top,0.f);
                v(lensX,lensY,glow);v(x+side*half*wide,top,0.f);v(x,top,glow*.45f);
            }
        }
        gGL.end();
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        gGL.color4f(1.f,1.f,1.f,1.f);
        for(S32 i=0;i<14;++i)
        {
            const F32 p=std::fmod(SignatureRest::chance(i)+mTime*(.05f+.05f*SignatureRest::chance(i,1)),1.f)*open;
            const F32 wide=SignatureRest::blend(12.f,half*.8f,p)*(SignatureRest::chance(i,2)*2.f-1.f);
            const F32 d=3.f+4.f*SignatureRest::chance(i,3);
            SignatureRest::glow(SignatureRest::blend(lensX,x,p)+wide,SignatureRest::blend(lensY,top,p),d,d,ivory%(.8f*beam*std::sin(F_PI*p)));
        }
    }
    const std::string& name=mCard.name;
    const auto* face=LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Medium",LLFontGL::BOLD));
    if(!face)face=LLFontGL::getFontSansSerifBold();
    const F32 k=2.15f,natural=llmax(1.f,F32(face->getWidth(name))*k),fit=llmin(1.f,(mW-90.f)/natural)*k;
    const auto* big=LLFontGL::scaledWindowFont(face,fit);
    const F32 wide=F32(big->getWidth(name));
    shade(ll_round(x),ll_round(y-6.f),ll_round(wide*1.5f)+190,196,.82f*a*mCard.in(.2f,.5f));
    SignatureRest::glow(x,y,wide*.62f+70.f,66.f,mint%(.17f*a*flick*open));
    SignatureRest::spell(name,big,[&](S32 i,const std::string& one,F32 at,F32 w)
    {
        const F32 in=mCard.in(.28f+.035f*i,.5f);
        if(in<=0.f)return;
        const F32 px=x-wide*.5f+at+w*.5f,py=y+6.f-14.f*(1.f-in);
        SignatureRest::glow(px,py,w+9.f,23.f,mint%(.55f*a*(1.f-in)));
        big->render(utf8str_to_wstring(one),0,px,py,fade(ivory,a*in*flick),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW);
    });
    const F32 under=mCard.in(.62f,.5f);
    if(!mCard.detail.empty())text(mCard.detail,ll_round(x),ll_round(y-25.f-6.f*(1.f-under)),llmin(mW-60,520),fade(mint,a*under),1.16f,false);
    // The corners of the finder search for focus and settle.
    const F32 focus=mCard.in(.12f,.7f),spread=1.f+.5f*(1.f-focus)+.025f*std::sin(t*9.f)*SignatureRest::unit(1.2f-t);
    const F32 w=(wide*.5f+46.f)*spread,h=47.f*spread;
    const auto ink=fade(brass,a*focus);
    for(S32 sx:{-1,1})for(S32 sy:{-1,1})
    {
        const S32 px=ll_round(x+sx*w),py=ll_round(y-5.f+sy*h);
        gl_rect_2d(LLRect(llmin(px,px-sx*18),py+1,llmax(px,px-sx*18),py-1),ink);
        gl_rect_2d(LLRect(px-1,llmax(py,py-sy*18),px+1,llmin(py,py-sy*18)),ink);
    }
}

// A little fog on the floor, lit from inside by whoever floats in it.
void Hud::mist()
{
    if(!mMotion)return;
    const F32 a=(1.f-SignatureRest::unit(away(mFoot,.1f)))*.8f,x=mW*.5f;
    for(S32 i=0;i<8;++i)
    {
        const F32 u=std::fmod(SignatureRest::chance(i)+mTime*(i%2?.011f:-.009f)+4.f,1.f);
        const F32 edge=std::sin(F_PI*u),wide=130.f+90.f*SignatureRest::chance(i,1);
        SignatureRest::glow(x+(u-.5f)*llmin(mW*.8f,900.f),18.f+16.f*std::sin(mTime*.5f+i),wide,38.f,rgb(0x6fc8d8)%(.11f*a*edge));
    }
    SignatureRest::glow(mBody.x,22.f,170.f,44.f,mint%(.16f*a*SignatureRest::unit(1.f-(mBody.y-60.f)/260.f)));
}

// Corners of the picture you are about to take, while the pointer is on Capture.
void Hud::finder()
{
    const F32 a=mHeat[Shutter];
    if(a>.01f && !mQuiet)
    {
        const S32 in=ll_round(26.f+26.f*(1.f-a)),arm=34;
        const auto ink=fade(ivory,.85f*a);
        for(S32 sx:{-1,1})for(S32 sy:{-1,1})
        {
            const S32 x=sx<0?in:mW-in,y=sy<0?in:mH-in;
            gl_rect_2d(LLRect(llmin(x,x-sx*arm),y+1,llmax(x,x-sx*arm),y-1),ink);
            gl_rect_2d(LLRect(x-1,llmax(y,y-sy*arm),x+1,llmin(y,y-sy*arm)),ink);
        }
        gl_rect_2d(centered(mW/2,mH/2,17,1),ink%.8f);
        gl_rect_2d(centered(mW/2,mH/2,1,17),ink%.8f);
    }
}

// The two title plates.
void Hud::head()
{
    const S32 cx=mW/2;
    const F32 t=mMotion?mTime:0.f;
    const auto down=[&](F32 from){return ll_round(116.f*away(mHead,from));};
    auto title=mTitlePlate,place=mPlacePlate;
    title.translate(0,down(0.f));
    place.translate(0,down(.07f));
    const S32 ty=place.getCenterY();
    const auto& profile=mWings[Profile];
    title.mRight-=8;title.mTop-=1;title.mBottom+=1;
    if(title.getWidth()>=156)
    {
        plate(title,0,610,960,300,SignatureRest::pass(t,9.f,.1f),.42f,6);
        text(AurexaRLV::blocked("shownames")?"My profile":mPhotographer,
             title.getCenterX()+title.getWidth()*7/100,title.getCenterY()-title.getHeight()*17/100,
             title.getWidth()*49/100,mint,title.getWidth()>=181?.92f:.78f,false);
        for(S32 i=0;i<3;++i)
        {
            const F32 beat=std::pow(.5f+.5f*std::sin(t*(1.1f+.2f*i)+2.f*i),6.f);
            sprite(title.mLeft+title.getWidth()*(.36f+.19f*i),title.mTop-title.getHeight()*(.2f+.1f*(i%2)),17.f*beat,17.f*beat,1740,0,240,240,beat,.4f*t);
        }
        SignatureRest::glow(title.mLeft+title.getWidth()*.15f,F32(title.getCenterY()),48.f,44.f,mint%(.10f+.28f*mHeat[Profile]));
    }
    else
    {
        mount(title,19.f,mHeat[Profile]);
        phantom(profile.getCenterX(),title.getCenterY(),34,mHeat[Profile],mHeat[Profile]>.4f);
    }
    const auto& gear=mWings[Tools];
    const S32 gx=gear.getCenterX(),gy=gear.getCenterY()+down(0.f),gd=gear.getWidth();
    const F32 heat=mHeat[Tools],turn=mMotion?1.9f*SignatureRest::ease(heat)+press(Tools)*.3f+.06f*t+mHead*.6f:0.f;
    mAtlas.shade(centered(gx,gy,gd,gd),1700,340,240,240,4,.8f,-turn);
    sprite(F32(gx),F32(gy),gd*(1.f+.07f*heat),gd*(1.f+.07f*heat),1700,340,240,240,1.f,-turn);
    AurexaProfileDraw::ellipse(centered(gx,gy,gd*2/3,gd*2/3),rgb(0x16394d),ebony);
    SignatureRest::glow(F32(gx),F32(gy),gd*.5f,gd*.5f,mint%(.10f+.30f*heat));
    AeloIconDraw::draw(Icon::Sliders,centered(gx,gy,16,16),heat>.2f?mint:ivory,false,false);

    constexpr const char* winds[]={"N","NE","E","SE","S","SW","W","NW"};
    const std::string bearing=winds[(ll_round(mHeading/45.f)%8+8)%8];
    const bool tall=place.getWidth()>185;
    const auto& name=mWings[Place];
    if(place.getWidth()>=150)
    {
        plate(place,980,610,1060,300,SignatureRest::pass(t,10.f,.55f),.42f,6);
        // Slow stars in the dark of the plate.
        for(S32 i=0;i<7;++i)
        {
            const F32 u=std::fmod(SignatureRest::chance(i)+t*(.008f+.006f*SignatureRest::chance(i,1)),1.f);
            const F32 beat=std::sin(F_PI*u)*(.35f+.65f*std::pow(.5f+.5f*std::sin(t*1.7f+3.f*i),2.f));
            SignatureRest::glow(place.mLeft+place.getWidth()*(.26f+.5f*u),ty+place.getHeight()*(.26f*SignatureRest::chance(i,2)-.12f),3.4f,3.4f,ivory%(.85f*beat));
        }
        SignatureRest::glow(F32(cx),F32(ty),place.getWidth()*.3f,22.f,mint%(.16f*mHeat[Place]));
        lettering(mRegion,cx,ty+(tall?9:0),place.getWidth()*51/100,mHeat[Place]>.2f?mint:ivory,tall?1.13f:.86f);
        if(tall)text(mClock+"   ·   "+bearing,cx,ty-9,place.getWidth()*51/100,mint,.92f,false);
        const F32 nx=cx-place.getWidth()*.365f,d=place.getWidth()*.19f;
        SignatureRest::glow(nx,F32(ty),d*.5f,d*.5f,mint%(.10f+.0009f*llmin(200.f,std::abs(mNeedle.v))));
        sprite(nx,F32(ty),d,d,1200,340,240,240,1.f,-mNeedle.a*DEG);
    }
    else
    {
        mount(place,19.f,mHeat[Place]);
        text(name.getWidth()<74?"Places":mRegion,name.getCenterX(),ty,name.getWidth()-6,ivory,.9f);
    }
    // The finder opens like the iris of the camera, in the moon end of the plate.
    const auto& finder_=mWings[Search];
    const S32 sx=finder_.getCenterX(),d=llclamp(place.getWidth()/6,32,46);
    const F32 look=mHeat[Search],grow=1.f+.10f*look;
    mount(centered(sx,ty,ll_round(d*grow),ll_round(d*grow)),d*.5f*grow,look);
    sprite(F32(sx),F32(ty),(d-3)*grow,(d-3)*grow,1450,340,240,240,.78f,mMotion?look*1.6f+press(Search)*.3f+.05f*t:0.f);
    const S32 pupil=ll_round(d*(.64f+.12f*look));
    AurexaProfileDraw::ellipse(centered(sx,ty,pupil,pupil),rgb(0x143448),ebony);
    SignatureRest::glow(F32(sx),F32(ty),d*.6f,d*.6f,mint%(.06f+.28f*look));
    AeloIconDraw::draw(Icon::Search,centered(sx,ty,17,17),look>.2f?mint:ivory,false,false);
    chime(down(.14f));
}

// The microphone sits behind the lantern glass. The lantern hangs from its
// ring, and its flame follows the speaking level however talk was started.
void Hud::chime(S32 drop)
{
    const auto& talk=mWings[Talk];
    const auto& bell=mWings[Alerts];
    const F32 t=mMotion?mTime:0.f;
    using AurexaProfileDraw::ellipse;
    const bool live_=LLVoiceClient::getInstance()->voiceEnabled() && voiceOn();
    const F32 warmth=mHeat[Talk],ring=mHeat[Alerts];
    const F32 w=F32(talk.getWidth()),h=F32(talk.getHeight());
    const F32 hookX=F32(talk.getCenterX()),hookY=F32(talk.mTop+drop-3);
    const F32 c=std::cos(mLamp.a),s=std::sin(mLamp.a);
    // Everything in the lantern is measured down from its ring.
    const auto hang=[&](F32 px,F32 py){return LLVector2(hookX+c*px-s*py,hookY+s*px+c*py);};
    const F32 lip=F32(bell.getWidth()-6);
    const F32 bx=bell.getCenterX()+mBell.a*26.f,by=F32(bell.getCenterY()+drop)+(mMotion?1.4f*std::sin(1.9f*t):0.f)-2.f*press(Alerts);
    // Two arms of a hanging chime meet in the lamp's brass hook.
    for(S32 i=0;i<=12;++i)
    {
        const F32 f=i/12.f,sag=std::sin(F_PI*f);
        const F32 px=hookX+(bx-hookX)*f,py=hookY-4.f+(by+lip*.5f-hookY+4.f)*f-(7.f+1.6f*std::sin(2.1f*t+i*.4f))*sag;
        const S32 d=i%3==0?6:4;
        if(i%3==0)SignatureRest::glow(px,py,9.f,9.f,mint%(.35f+.2f*std::sin(2.6f*t+i)));
        ellipse(centered(ll_round(px),ll_round(py),d,d),ebony);
        ellipse(centered(ll_round(px),ll_round(py),d-2,d-2),i%3==0?mint:brass);
    }
    const S32 beadX=ll_round(bx),beadY=ll_round(by);
    SignatureRest::glow(bx,by,lip*.9f,lip*.9f,mint%(.10f+.28f*ring));
    mount(centered(beadX,beadY,ll_round(lip*(1.f+.06f*ring)),ll_round(lip*(1.f+.06f*ring))),lip*.55f,ring,press(Alerts)>.5f);
    AeloIconDraw::draw(Icon::Bell,centered(beadX,beadY,18,18),ring>.2f?mint:ivory,false,false);
    sprite(bx,by-lip*.5f,10.f+8.f*ring,10.f+8.f*ring,1740,0,240,240,.74f);
    const auto mid=hang(0.f,3.f-h*.5f),heart=hang(0.f,3.f-h*.5f-w/9.f);
    for(S32 k=3;k>0;--k)
    {
        cloth(0,0,400,600,w+2.f*k,h+2.f*k,1,1,LLColor4(0.f,.015f,.04f,.10f),[&](F32 px,F32 py){auto v=hang(px,py+3.f-h*.5f);v.mV[VY]-=4.f+k;return v;});
        cloth(400,0,400,600,w+2.f*k,h+2.f*k,1,1,LLColor4(0.f,.015f,.04f,.12f),[&](F32 px,F32 py){auto v=hang(px,py+3.f-h*.5f);v.mV[VY]-=4.f+k;return v;});
    }
    const F32 beat=1.f+.06f*std::sin(4.2f*t)+.04f*std::sin(7.7f*t);
    SignatureRest::glow(heart.mV[VX],heart.mV[VY],w*(1.15f+.35f*mVoiceLevel)*beat,w*(1.15f+.35f*mVoiceLevel)*beat,(live_?mint:rgb(0x58c9d6))%(live_?.42f:.16f+.2f*warmth));
    sprite(mid.mV[VX],mid.mV[VY],w,h,0,0,400,600,1.f,mLamp.a);
    flame(heart.mV[VX],heart.mV[VY]+w*.1f,w*(.62f+.07f*warmth+.3f*mVoiceLevel),live_?1.f:.62f,2.f,-mLamp.v*.12f);
    const S32 glass=ll_round(w*.55f),gx=ll_round(heart.mV[VX]),gy=ll_round(heart.mV[VY]);
    ellipse(centered(gx,gy,glass,glass),live_?rgb(0xc9fff6):rgb(0x143a4c),live_?mint:ebony);
    AeloIconDraw::draw(Icon::Voice,centered(gx,gy,18,18),live_?ebony:ivory,false,false);
    if(!live_)gl_line_2d(gx-9,gy+9,gx+9,gy-9,brass);
    sprite(mid.mV[VX],mid.mV[VY],w,h,400,0,400,600,1.f,mLamp.a);
    if(live_)
        for(S32 i=0;i<2;++i)
        {
            // Rings of sound.
            const F32 p=std::fmod(t*.8f+i*.5f,1.f);
            for(S32 k=0;k<44;++k)
                SignatureRest::glow(heart.mV[VX]+std::cos(k*.1428f)*w*(.5f+.5f*p),heart.mV[VY]+std::sin(k*.1428f)*w*(.5f+.5f*p),5.f,5.f,mint%((1.f-p)*(.05f+.34f*mVoiceLevel)));
        }
    // Two fireflies that cannot leave the lamp alone.
    for(S32 i=0;i<2 && mMotion;++i)
    {
        const F32 q=t*(.9f+.25f*i)+3.f*i;
        SignatureRest::glow(heart.mV[VX]+std::cos(q)*w*.66f,heart.mV[VY]+std::sin(1.7f*q)*w*.45f,6.f,6.f,ivory%(.35f+.5f*std::pow(.5f+.5f*std::sin(3.f*q),2.f)));
    }
}

// A tongue of spirit fire that licks upward and bends away from its own motion.
void Hud::flame(F32 x,F32 y,F32 size,F32 alpha,F32 seed,F32 lean)
{
    const F32 t=mMotion?mTime:0.f,reach=1.f+.07f*std::sin(6.3f*t+seed)+.04f*std::sin(10.7f*t+2.f*seed);
    SignatureRest::glow(x,y-size*.08f,size*.75f,size*.8f,mint%(.26f*alpha));
    cloth(1200,0,240,320,size*.75f,size,2,6,LLColor4(1.f,1.f,1.f,alpha),[&](F32 px,F32 py)
    {
        const F32 up=SignatureRest::unit(py/size+.5f),soft=up*up;
        return LLVector2(x+px*(1.f-.10f*soft*std::sin(8.f*t+seed))+soft*size*(.085f*std::sin(5.1f*t-up*3.4f+seed)+lean),y-size*.5f+(py+size*.5f)*reach);
    });
}

void Hud::wings()
{
    constexpr S32 bySide[]={Inventory,Outfits,People,Chat,Themes};
    const S32 cy=mH/2;
    const F32 k=mD/102.f;
    for(S32 side:{-1,1})
    {
        const S32 start=side<0?0:3;
        const F32 offset=side*(llmax(mStage,1.f-F32(mSide))*170.f+210.f*(1.f-landed(.12f,.8f))),x=mWings[bySide[start]].getCenterX()+offset;
        // Curve the chain out beyond the middle print. It stays attached
        // to the clips while each photograph lifts independently.
        constexpr F32 curve[]={0.f,26.f,43.f,26.f,0.f};
        for(S32 pass=0;pass<2;++pass)
            for(S32 i=-2;i<=2;++i)
            {
                const F32 sway=mHang[start+1].a*(26.f-4.f*i*i)+(mMotion?1.5f*std::sin(1.6f*mTime+i):0.f);
                const F32 px=x+(side*curve[i+2]+sway)*k,py=cy-i*53.f*k;
                cloth(1004,1792,101,246,27.f*k,64.f*k,1,1,pass?LLColor4(1.f,1.f,1.f,1.f):LLColor4(0.f,.015f,.04f,.34f),[&](F32 qx,F32 qy)
                {
                    const F32 turn=-side*i*.245f,c=std::cos(turn),s=std::sin(turn);
                    return LLVector2(px+c*qx-s*qy+(pass?0.f:2.f),py+s*qx+c*qy-(pass?0.f:4.f));
                });
            }
        if(cy-mD*166/102>92)flame(x+3.f*mHang[start].a*20.f,cy+141.f*k,44.f*k,1.f,side*1.7f,-mHang[start].v*.10f);
        if(mW>730 || cy-mD*177/102>116)
        {
            // The moon hangs below its last print.
            const F32 swing=mMoon.a+.05f*side,w=76.f*k,h=84.f*k,top=cy-107.f*k-9.f*mPop[start+2].a;
            const F32 mx=x+std::sin(swing)*h*.5f,my=top-std::cos(swing)*h*.5f;
            SignatureRest::glow(mx,my-h*.08f,w*.62f,w*.62f,mint%(.17f+.05f*std::sin(1.3f*mTime+side)));
            cloth(1590,1536,450,504,w+3.f,h+3.f,1,1,LLColor4(0.f,.015f,.04f,.32f),[&](F32 qx,F32 qy)
                {const F32 c=std::cos(swing),s=std::sin(swing);return LLVector2(mx+c*qx-s*qy,my+s*qx+c*qy-5.f);});
            sprite(mx,my,w,h,1590,1536,450,504,1.f,swing);
        }
        // The print under the pointer lies on top of the others.
        std::array<S32,3> order{0,1,2};
        std::sort(order.begin(),order.end(),[&](S32 l,S32 r){return mPop[start+l].a<mPop[start+r].a;});
        for(const S32 i:order)
        {
            const S32 index=start+i;
            // During framing Orbit hides its launcher. Carry its photograph
            // offstage with the other five, without leaving a live target.
            if(index==5 && !mQuiet)continue;
            const bool launcher=index==5;
            const S32 id=launcher?Tools:bySide[index];
            auto box=launcher?mKeyPrint:mWings[id];
            box.translate(side*ll_round(llmax(mStage,1.f-F32(mSide))*170.f),0);
            wingPrint(index,box,launcher?mKeyHeat:mHeat[id],!launcher && press(id)>.5f);
        }
    }
}

// The big camera. It breathes in when you come near and opens its iris.
void Hud::camera()
{
    const F32 t=mMotion?mTime:0.f,a=t*F_TWO_PI/5.f,wake=mLens.a;
    const S32 cx=mW/2;
    const F32 body=F32(llmin(404,mW-18)),k=body/404.f*(.93f+.07f*wake),down=200.f*away(mFoot,.1f);
    const F32 y=mWings[Shutter].getCenterY()-down+2.f*wake;
    const F32 plume=F32(llmin(280,cx-18)),reach=llmin(180.f,cx-8-plume*.5f);
    const F32 shutter=mMotion?llmax(0.f,1.f-std::abs(mExpose-.17f)/.16f):0.f;
    // Two long sleeves of light, like something breathing under water.
    for(S32 side:{-1,1})
        for(S32 pass=0;pass<2;++pass)
            cloth(side<0?0:796,1536,780,248,plume*(pass?1.12f:1.f),plume*248.f/780.f*(pass?1.5f:1.f),14,3,LLColor4(1.f,1.f,1.f,pass?.22f+.12f*wake:.98f),[&](F32 px,F32 py)
            {
                // It is held at the camera and free at the far end.
                const F32 free_=SignatureRest::unit(.5f+side*px/plume),flow=std::sin(free_*5.2f-2.3f*t+side+pass*.9f);
                return LLVector2(cx+side*reach+px+side*6.f*wake*free_,y-6.f+py*(1.f+.12f*std::sin(1.7f*t+free_*3.f))+free_*(11.f+4.f*pass)*flow);
            });
    for(S32 side:{-1,1})
        for(S32 i=0;i<5;++i)
        {
            const F32 f=std::fmod(t*(.22f+.06f*SignatureRest::chance(i,side+2))+SignatureRest::chance(i,side+5),1.f),p=std::sin(f*F_PI);
            sprite(cx+side*(150.f+f*150.f)*reach/180.f,y-12.f+34.f*f+9.f*std::sin(5.f*f+i),6.f+10.f*p,6.f+10.f*p,1740,0,240,240,p,f*2.f);
        }
    const auto shell=centered(cx,ll_round(y),ll_round(404.f*k),ll_round(100.f*k));
    plate(shell,820,920,1212,300,SignatureRest::pass(t,8.5f,.3f),.40f,8);
    // Glass first, then the blades, then whoever lives behind them.
    const F32 lens=92.f*k;
    AurexaProfileDraw::ellipse(centered(cx,ll_round(y),ll_round(lens),ll_round(lens)),rgb(0x0b2b3c),rgb(0x03101a));
    SignatureRest::glow(F32(cx),y-4.f*k,lens*.52f,lens*.52f,mint%(.11f+.16f*wake+.04f*std::sin(3.f*a)));
    // While Wisp is out, a small flame keeps the lens warm.
    const F32 gone=SignatureRest::unit(std::sqrt((mBody.x-cx)*(mBody.x-cx)+(mBody.y-y)*(mBody.y-y))/(80.f*k)-.6f);
    const F32 open=1.f+.34f*SignatureRest::unit(wake)-.30f*shutter;
    for(S32 pass=0;pass<2;++pass)
        sprite(F32(cx),y,lens*.9f*(pass?1.f:open),lens*.9f*(pass?1.f:open),1450,340,240,240,pass?.12f:.62f*(1.f-.6f*SignatureRest::unit(wake))+.4f*shutter,(pass?-.3f:1.f)*(.12f*t+1.1f*wake)-shutter*1.8f);
    if(gone>.02f)flame(F32(cx),y-3.f*k,46.f*k*gone,gone,.6f,0.f);
    if(shutter>.04f)sprite(F32(cx),y,lens,lens,1450,340,240,240,shutter*.95f,-shutter*1.8f);
    for(S32 side:{-1,1})
    {
        const S32 id=side<0?Shutter:Roll;
        const F32 x=cx+side*127.f*k,lit=mHeat[id],spin=side*(.10f*t+2.2f*SignatureRest::ease(lit)+1.4f*shutter);
        const F32 d=33.f*k,wx=cx+side*76.f*k;
        sprite(wx,y,d,d,1700,340,240,240,1.f,-spin);
        SignatureRest::glow(x,y,44.f*k,24.f*k,(side<0?rgb(0xff9d8a):mint)%(.05f+.30f*lit));
        const std::string label=side<0?"Capture":mRoll.empty()?"My roll":"Roll · "+std::to_string(mRoll.size());
        lettering(label,ll_round(x+side*2.f),ll_round(y-3.f-(mMotion?press(id)*2.f:0.f)),ll_round(72.f*k),lit>.3f?mint:ivory,(body<365?.8f:.96f)*(.96f+.06f*lit));
        sprite(x+side*41.f*k,y+26.f*k,11.f+8.f*lit,11.f+8.f*lit,1740,0,240,240,.35f+.65f*lit,.5f*t);
    }
    // A glint that runs round the rim, and the curve of the glass on top.
    const F32 run=.7f*t;
    SignatureRest::glow(cx+std::cos(run)*lens*.53f,y+std::sin(run)*lens*.53f,13.f,13.f,ivory%.55f);
    SignatureRest::glow(cx-lens*.2f,y+lens*.27f,lens*.17f,lens*.08f,ivory%.42f);
    const F32 tag=mWings[Cues].getWidth()*(.97f+.05f*mHeat[Cues]),cap=mWings[Cues].getCenterY()-down;
    plate(centered(cx,ll_round(cap),ll_round(tag),ll_round(tag*154.f/544.f)),0,1792,544,154,SignatureRest::pass(t,8.5f,.62f),.4f,4);
    SignatureRest::glow(F32(cx),cap,tag*.36f,13.f,mint%(.05f+.3f*mHeat[Cues]));
    text("Frame shot",cx,ll_round(cap),ll_round(tag*.75f),mHeat[Cues]>.3f?ivory:mint,tag<115?.86f:.96f);
    if(mCard.standing())projector(F32(cx),y+8.f);
}

void Hud::lantern()
{
    mist();
    finder();
    slip();
    head();
    wings();
    camera();
    // All tools is a button of its own and draws after this, so Wisp waits for it.
    if(!AeloOriginMotion::haunt.flying() && !(mVisitor==Count && mFlight>.06f))companion();
    // The picture is already taken. This is only its light.
    if(mMotion && mExpose<.42f)
    {
        const F32 u=1.f-mExpose/.42f;
        gl_rect_2d(getLocalRect(),fade(ivory,.42f*u*u));
    }
}
