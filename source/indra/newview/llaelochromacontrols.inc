// SPDX-License-Identifier: LGPL-2.1-only
// The picker asks for one small patch of the final world frame. It never
// captures overlays, saves a screenshot, or continuously stalls the GPU.
void Hud::sampleWorld()
{
    if(!mPending)return;
    if(!gViewerWindow || !isInVisibleChain() || !gFocusMgr.getAppHasFocus() ||
       mSession!=gAgent.getSessionID() || mAccount!=gAgentID || !gAgent.getRegion() ||
       gAgent.getTeleportState()!=LLAgent::TELEPORT_NONE || AeloPhoto::cameraMode() ||
       mPickUntil<LLFrameTimer::getElapsedSeconds() || AurexaGlass::premiumStyle()!="chroma" ||
       AeloHudPack::active() || LLRender::sNsightDebugSupport || restricted())
    {cancelPicker();hint("Color pick cancelled");return;}
    S32 sx=0,sy=0;
    localPointToScreen(mSampleX,mSampleY,&sx,&sy);
    const S32 x=llfloor(F32(sx)*gViewerWindow->getWindowWidthRaw()/llmax(1,gViewerWindow->getWindowWidthScaled()));
    const S32 y=llfloor(F32(sy)*gViewerWindow->getWindowHeightRaw()/llmax(1,gViewerWindow->getWindowHeightScaled()));
    const auto view=gViewerWindow->getWorldViewRectRaw();
    constexpr S32 d=48;
    if(!view.pointInRect(x,y) || view.getWidth()<d || view.getHeight()<d)
    {cancelPicker();hint("Pick a color inside the world");return;}
    const S32 left=llclamp(x-d/2,view.mLeft,view.mRight-d);
    const S32 bottom=llclamp(y-d/2,view.mBottom,view.mTop-d);
    std::array<U8,d*d*4> patch{};
    gGL.flush();
    // Replay can leave a pixel transfer buffer or a padded stride bound.
    // Read into our own tightly packed CPU memory, then restore every setting.
    GLint buffer=0,stride=0,skipX=0,skipY=0,alignment=0;
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING,&buffer);
    glGetIntegerv(GL_PACK_ROW_LENGTH,&stride);
    glGetIntegerv(GL_PACK_SKIP_PIXELS,&skipX);
    glGetIntegerv(GL_PACK_SKIP_ROWS,&skipY);
    glGetIntegerv(GL_PACK_ALIGNMENT,&alignment);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,0);
    glPixelStorei(GL_PACK_ROW_LENGTH,0);
    glPixelStorei(GL_PACK_SKIP_PIXELS,0);
    glPixelStorei(GL_PACK_SKIP_ROWS,0);
    glPixelStorei(GL_PACK_ALIGNMENT,1);
    glReadPixels(left,bottom,d,d,GL_RGBA,GL_UNSIGNED_BYTE,patch.data());
    glPixelStorei(GL_PACK_ALIGNMENT,alignment);
    glPixelStorei(GL_PACK_SKIP_ROWS,skipY);
    glPixelStorei(GL_PACK_SKIP_PIXELS,skipX);
    glPixelStorei(GL_PACK_ROW_LENGTH,stride);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,static_cast<GLuint>(buffer));
    const auto colorAt=[&](S32 i){
        return LLColor4(patch[i*4]/255.f,patch[i*4+1]/255.f,patch[i*4+2]/255.f,1.f);
    };
    const LLColor4 target=colorAt((y-bottom)*d+x-left);
    palette(target,"Sampled from world");
    // Gather the strongest neighboring hues, always preserving the exact
    // center pixel. Quiet areas retain harmonious tints in the empty slots.
    struct Bin { S32 n=0; LLColor4 color=LLColor4::black; };
    std::array<Bin,512> bins{};
    for(S32 i=0;i<d*d;++i)
    {
        auto& bin=bins[(patch[i*4]>>5)*64+(patch[i*4+1]>>5)*8+(patch[i*4+2]>>5)];
        ++bin.n;
        bin.color=mix(bin.color,colorAt(i),1.f/bin.n);
    }
    S32 colors=1;
    for(S32 pick=0;pick<4;++pick)
    {
        S32 best=-1;F32 weight=0.f;
        for(S32 i=0;i<S32(bins.size());++i)
        {
            const auto& b=bins[i];if(b.n<18)continue;
            F32 distance=3.f;
            for(S32 j=0;j<colors;++j)
            {
                F32 delta=0.f;
                for(S32 k=0;k<3;++k){const F32 z=mColors[j].mV[k]-b.color.mV[k];delta+=z*z;}
                distance=llmin(distance,delta);
            }
            if(distance>.045f && b.n*distance>weight){best=i;weight=b.n*distance;}
        }
        if(best<0)break;
        mColors[colors++]=bins[best].color;
    }
    cancelPicker();mPanelOpen=true;mTagUntil=mNow+4.;
    // The drop you touched flies into the first swatch.
    if(mAnimate)mPour={1.f,F32(mSampleX),F32(mSampleY),mTint,target,Swatch};
    splash(F32(mSampleX),F32(mSampleY),target,7,9.f);
    if(mFollow)setFollow(false);
    sound("pick");
}

void Hud::panelLayout()
{
    const S32 height=llmin(790,llmin(mH-136,llmax(226,ll_round(.83f*mH))));
    mRows=height>=476?2:1;
    const bool tiny=height<325;
    const S32 width=llmin(mW-24,llclamp(ll_round(height*.64f),tiny?260:302,498));
    const S32 gap=mW>=1100?22:12;
    const S32 right=mW-gap+ll_round((1.f-ease(mReveal))*(width+gap));
    const S32 x=right-width/2,y=mH/2,top=y+height/2,bottom=top-height;
    mPanel=LLRect(right-width,top,right,bottom);
    const S32 pad=llclamp(width/10,17,46),l=mPanel.mLeft+pad,r=right-pad;
    const S32 head=llclamp(height/11,32,68),title=top-head;
    mBox[Close]=centered(r+3,title+3,32,32);
    const S32 stride=(r-l)/5;
    const S32 d=llmin(stride-4,llclamp(height/10,22,73));
    const S32 row=title-(tiny?44:llclamp(height/14,32,55)+16)-d/2;
    mBox[Follow]=LLRect(l,title-15,r,row+d/2+1);
    for(S32 i=0;i<5;++i)mBox[Swatch+i]=centered(l+stride*i+stride/2,row,d,d);
    const S32 section=row-d/2-(tiny?16:llclamp(height/15,32,54));
    mBox[Filter]=LLRect(l,section+15,r-74,section-15);
    mBox[Previous]=centered(r-48,section,30,30);
    mBox[Next]=centered(r-13,section,30,30);
    const S32 button=llclamp(height/12,28,60);
    mBox[Apply]=centered(x,bottom+llclamp(height/20,9,39)+button/2,r-l,button);
    mItems=LLRect(l,section-(tiny?15:llclamp(height/23,20,34)),r,mBox[Apply].mTop+(tiny?4:23));
    const S32 cell=(mItems.getWidth()-12)/2,tall=mItems.getHeight()/mRows;
    for(S32 i=0;i<capacity();++i)
    {
        const S32 a=l+i%2*(cell+12),b=mItems.mTop-i/2*tall;
        if(index(Result+i)<mMatches.size() && tall>=32)mBox[Result+i]=LLRect(a,b,a+cell,b-tall+2);
    }
}

// Small steps keep a stiff spring calm at a low frame rate.
void Hud::settle(Liquid& liquid,F32 dt,F32 level,F32 push)
{
    const S32 steps=llclamp(llceil(dt*120.f),1,15);
    for(S32 k=0;k<steps;++k)
    {
        const F32 h=dt/steps;
        liquid.jelly.step(h,0.f,310.f,11.5f);
        liquid.level.step(h,level,46.f,9.5f);
        liquid.slosh.speed-=push*26.f*h;
        liquid.slosh.step(h,0.f,105.f,4.2f);
    }
    liquid.jelly.at=llclamp(liquid.jelly.at,-.16f,.16f);
    liquid.slosh.at=llclamp(liquid.slosh.at,-.55f,.55f);
}

// The bars hold standing liquid that means something: the sound drop shows the
// volume, the microphone your voice, the chat bar how much you have written.
void Hud::stir(F32 dt)
{
    mBorn=mAnimate?unit(mBorn+dt*1.15f):1.f;
    const size_t typed=mSay->getText().size();
    if(typed!=mTyped)
    {
        mLiquid[Say].slosh.speed+=typed>mTyped?1.1f:-1.1f;
        kick(Say,typed>mTyped?.5f:-.5f);
        mTyped=typed;
    }
    for(S32 id=Brand;id<=Say;++id)
    {
        if(id>=Pearl && id<Say)continue;
        auto& liquid=mLiquid[id];
        const auto& r=id==Say?mChat:mBox[id];
        const bool over=id==Say?!mCovered && !sampling() && r.pointInRect(mX,mY):mHover==id;
        F32 level=over?1.f:.14f;
        switch(id)
        {
        case Region: level=over?1.f:.20f;break;
        case Wallet: level=over?1.f:.16f;break;
        case Sound:
            if(!over)level=gSavedSettings.getBOOL("MuteAudio")?0.f:.10f+.70f*unit(gSavedSettings.getF32("AudioLevelMaster"));
            break;
        case Talk:
            if(voiceOn())level=.34f+.62f*unit(LLVoiceClient::getInstance()->getCurrentPower(gAgentID)*3.f);
            break;
        case Pick: level=over?1.f:.20f;break;
        case Close: case Previous: case Next: level=over?1.f:0.f;break;
        case Follow: level=mFollow?1.f:0.f;break;
        case Apply: level=over?1.f:.19f;break;
        case Say:
            // Never so deep that it stands behind the words.
            level=(mSay->hasFocus()?.18f:over?.16f:.11f)+.12f*unit(typed/160.f);
            break;
        default: level=0.f;break;
        }
        if(!mAnimate){liquid.jelly={};liquid.slosh={};liquid.level={level,0.f};liquid.x=F32(mX);liquid.at=F32(r.getCenterX());continue;}
        // Moving the pointer through a bar stirs it.
        const F32 push=over && dt>0.f?llclamp((mX-liquid.x)/(dt*llmax(120.f,2.f*r.getWidth())),-2.2f,2.2f):0.f;
        liquid.x=F32(mX);
        if(over)liquid.at=mHeat[llmin(id,Count-1)]<.05f && id!=Say?F32(mX):liquid.at+(mX-liquid.at)*(1.f-std::exp(-dt*13.f));
        settle(liquid,dt,level,push);
    }
}

// Springs, levels and flying drops. Nothing here decides where a click lands.
void Hud::flow(F32 dt)
{
    if(!mAnimate)
    {
        for(auto& s:mSplash)s.life=0.f;
        mSpin=0.f;
    }
    const S32 unread=gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    for(S32 id=Drop;id<=Tools;++id)
    {
        auto& liquid=mLiquid[id];
        const auto& b=mBead[id];
        const bool held=mGrab==id && mDragging, idle=mGrab<0 || mGrab==id, away=held || pinned(id);
        // Hover fills a tool with your color. Unread messages keep Chat partly full.
        F32 level=(mHover==id && idle) || held || (id==Outfits && mPanelOpen)?1.f:0.f;
        if(id==Chat && unread>0)level=llmax(level,.26f+.09f*llmin(unread,4));
        if(id!=Drop)
        {
            const F32 size=llmin(b.diameter,mBead[Drop].diameter);
            const F32 gap=std::hypot(b.x-mBead[Drop].x,b.y-mBead[Drop].y)-.5f*(b.diameter+mBead[Drop].diameter);
            if(liquid.joined && away && gap>size*1.2f)
            {
                // The neck lets go: both ends spring back and shed a few drops.
                liquid.joined=false;
                kick(id,-3.f);kick(Drop,2.2f);
                splash((b.x+mBead[Drop].x)*.5f,(b.y+mBead[Drop].y)*.5f,mix(mTint,white,.2f),6,3.f);
                if(held)sound("snap");
            }
            else if(!liquid.joined && !away && gap<size*.5f)
            {
                liquid.joined=true;
                kick(id,2.4f);kick(Drop,-2.f);
            }
        }
        if(!mAnimate){liquid.jelly={};liquid.slosh={};liquid.level={level,0.f};liquid.x=b.x;continue;}
        const F32 push=dt>0.f?llclamp((b.x-liquid.x)/(dt*llmax(30.f,mD)),-9.f,9.f):0.f;
        liquid.x=b.x;
        settle(liquid,dt,level,push);
    }
    mSpin=llmax(0.f,mSpin-dt*.95f);
    for(auto& s:mSplash)
    {
        if(s.life<=0.f)continue;
        s.life-=dt*1.75f;
        s.vy-=mD*7.f*dt;
        s.x+=s.vx*dt;s.y+=s.vy*dt;
    }
}

void Hud::layout()
{
    mBox.fill(LLRect());mPanel=LLRect();
    if(mW<300 || mH<250)
    {
        mChat=LLRect();
        for(auto* b:mButtons)if(b)b->setVisible(false);
        mSay->setVisible(false);
        return;
    }
    const S32 margin=llclamp(mW/62,8,26),top=mH-llclamp(mH/25,26,40);
    const bool narrow=mW<620,small=mW<925;
    const S32 chip=narrow?31:40;
    const S32 end=mW-margin;
    // Four drops in a row, close enough to melt into one another.
    const S32 gap=narrow?3:6,pitch=chip+gap;
    mBox[Alerts]=centered(end-chip/2,top,chip,chip);
    mBox[Sound]=centered(end-pitch-chip/2,top,chip,chip);
    mBox[Talk]=centered(end-pitch*2-chip/2,top,chip,chip);
    const S32 cash=narrow?0:small?86:117;
    if(cash)mBox[Wallet]=centered(end-3*pitch-cash/2,top,cash,chip);
    mStatus=LLRect(end-3*pitch+gap-(cash?cash+gap:0),top+chip/2,end,top-(chip+1)/2);
    const S32 brandW=narrow?40:small?117:llclamp(ll_round(mW*.22f),205,350);
    mBox[Brand]=centered(margin+brandW/2,top,brandW,chip);
    const S32 room=mStatus.mLeft-mBox[Brand].mRight-18;
    const S32 place=llmin(room,232);
    if(place>=74)mBox[Region]=centered(llclamp(mW/2,mBox[Brand].mRight+8+place/2,
        mStatus.mLeft-8-(place+1)/2),top,place,chip);
    if(mH>=372 && (mPanelOpen || mReveal>.002f))panelLayout();
    mD=llclamp(llmin(mW*.050f,mH*.094f),42.f,104.f)*mSize;
    mD=llmax(32.f,llmin(mD,(mH-128.f)/3.66f));
    const F32 cx=margin+1.64f*mD;
    const F32 cy=llclamp(mH*.425f,64.f+1.82f*mD,mH-64.f-1.82f*mD);
    const F32 shown=ease(mBloom);
    mBead[Drop]={SignatureRest::blend(mD*.32f+margin,cx,shown),cy,
        mD*(.64f+.53f*shown)+5.f*mPulse,1.f};
    static constexpr F32 offsets[][2]={{-1.10f,.63f},{0.f,1.26f},{1.10f,.63f},
                                       {-1.10f,-.63f},{0.f,-1.26f},{1.10f,-.63f}};
    // Reserve the full launcher even when folded. Recheck normalized pins
    // on resize without overwriting positions that fit a larger window.
    mLauncherBounds=LLRect(0,llceil(cy+1.82f*mD),llceil(cx+1.66f*mD),llfloor(cy-1.82f*mD));
    mPlacedPins={};
    for(S32 id=Inventory;id<=Tools;++id)
    {
        const auto& offset=offsets[id-1];
        const F32 u=unit((mBloom-.027f*(id-1))/.865f);
        const F32 fly=ease(u)+.085f*std::sin(F_PI*u)*u;
        auto& b=mBead[id];
        b={mBead[Drop].x+offset[0]*mD*fly,cy+offset[1]*mD*fly,mD*(.35f+.65f*fly),unit(u*3.5f)};
        if(mPins[id].set)
        {
            const auto pin=pinAt(mPins[id].x*mW,mPins[id].y*mH);
            if(!pin.rect().overlaps(mLauncherBounds) && !pinCrowded(id,pin))
                b=mPlacedPins[id]=pin;
        }
        const auto& flight=mFlight[id];
        if(mAnimate && flight.until>mNow)
        {
            // A returning pin follows a short arc and joins the live socket,
            // even when the launcher was folded during the drag.
            const F32 u=unit(1.f-F32((flight.until-mNow)/.36));
            const F32 settle=ease(u),lift=std::sin(F_PI*u);
            const auto& a=flight.start;
            b.x=SignatureRest::blend(a.x,b.x,settle);
            b.y=SignatureRest::blend(a.y,b.y,settle)+lift*llmin(mD*.34f,(mH-a.y)*.25f);
            b.diameter=SignatureRest::blend(a.diameter,b.diameter,settle)*(1.f-.14f*lift);
            b.opacity=SignatureRest::blend(1.f,b.opacity,settle);
        }
        if(mGrab==id && mDragging)b={F32(mX),F32(mY),pinSize(),1.f};
    }
    for(S32 i=Drop;i<=Tools;++i)
    {
        if(i!=Drop && !pinned(i) && mBloom<.76f)continue;
        const auto box=mBead[i].rect();
        if(!mPanel.isEmpty() && box.mRight>=mPanel.mLeft)continue;
        mBox[i]=box;
    }
    // Pearls sit in the gaps between the tools.
    static constexpr S32 ring[]={Inventory,Outfits,Chat,Tools,Places,Camera,Inventory};
    const F32 grown=unit((mBloom-.55f)/.45f);
    for(S32 i=0;i<S32(mPearl.size());++i)
    {
        const auto& one=offsets[ring[i]-1];
        const auto& two=offsets[ring[i+1]-1];
        const F32 reach=mD*.62f*(.55f+.45f*ease(grown));
        const F32 sway=mAnimate?std::sin(mTime*1.3f+i*1.9f):0.f;
        auto& p=mPearl[i];
        p={mBead[Drop].x+(one[0]+two[0])*reach,cy+(one[1]+two[1])*reach+sway*1.4f,
           llclamp(mD*.22f,14.f,25.f)*ease(grown),grown};
        const auto box=centered(ll_round(p.x),ll_round(p.y),llmax(18,ll_round(p.diameter)+2),llmax(18,ll_round(p.diameter)+2));
        if(grown>.95f && (mPanel.isEmpty() || box.mRight<mPanel.mLeft))mBox[Pearl+i]=box;
    }
    const S32 pickWidth=narrow?102:184;
    const S32 pickX=llmax(mW/2,margin+llmin(165,mW/3)+pickWidth/2+10);
    mChat=LLRect(margin,55,llmin(margin+342,pickX-pickWidth/2-12),13);
    mBox[Pick]=centered(pickX,34,pickWidth,42);
    for(S32 i=0;i<Count;++i)
    {
        auto* b=mButtons[i];if(!b)continue;
        const bool visible=!sampling() && !mBox[i].isEmpty() && (i<Close || i>=Pearl || (mPanelOpen && mReveal>=.72f));
        if(visible!=b->getVisible())b->setVisible(visible);
        if(visible && mBox[i]!=b->getRect())b->setShape(mBox[i]);
    }
    const LLRect edit(mChat.mLeft+60,mChat.mTop-3,mChat.mRight-14,mChat.mBottom+3);
    if(mSay->getRect()!=edit)mSay->setShape(edit);
    if(mSay->getVisible()==sampling())mSay->setVisible(!sampling());
}

void Hud::tick(const LLCoordGL& mouse,bool covered,bool fresh)
{
    const F64 now=LLFrameTimer::getElapsedSeconds();
    const bool reset=fresh || mAccount!=gAgentID || mSession!=gAgent.getSessionID();
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    mFocused=gFocusMgr.getAppHasFocus();mCovered=covered || !mFocused;
    if(reset)
    {
        sleep();mAccount=gAgentID;mSession=gAgent.getSessionID();mExpanded=true;mWake=now+5.;
        mTint=AurexaThemePalette::chromaColor();palette(mTint,"Current palette");readPins();readPearls();
        mFollow=gSavedSettings.getBOOL("AeloChromaFollow");mFilter=0;
    }
    if(!mFocused || w!=mW || h!=mH || LLModalDialog::activeCount() || gFocusMgr.getTopCtrl())
    {release();cancelPicker();stopVoice();mPour.remaining=mReturn.remaining=0.f;}
    if(mPending && now>mPickUntil){cancelPicker();hint("Please pick again");}
    if(mVoice && !mButtons[Talk]->hasMouseCapture())stopVoice();
    mW=w;mH=h;mX=mouse.mX;mY=mouse.mY;
    const F32 dt=mFocused && mNow>0.?llclamp(F32(now-mNow),0.f,.12f):0.f;
    mNow=now;
    mAnimate=!AeloAppearance::tokens.reduceMotion && AeloAppearance::tokens.premiumMotion &&
        !AeloHudPack::reduceDockMotion() && gSavedSettings.getBOOL("AeloChromaMotion");
    if(mAnimate)mTime+=dt;
    else mFlight={};
    if((mH<372 || mW<300) && mPanelOpen){mPanelOpen=false;mMatches.pause();hint("Enlarge the viewer to use Style Match");}
    if(restricted())
    {
        if(mPanelOpen || sampling()){mPanelOpen=false;cancelPicker();mReveal=0.f;}
        mMatches.clear();mOutfit.clear();
    }
    else if(mFocused)
    {
        if(mFollow)
            if(const auto color=mOutfit.tick())
            {
                keep(*color);palette(*color,"Sampled from outfit");AurexaThemePalette::setChromaColor(*color);
                mPulse=mSpin=1.f;kick(Drop,2.8f);sound("arrive");
            }
        if(mPanelOpen && !sampling())
        {
            mMatches.tick(mColors[mChosen],mFilter);
            mPage=llclamp(mPage,0,maxPage());
        }
    }
    mTint=AeloAppearance::chromaPigment;
    if(!mCovered && (mX<8 || (mX<mD*3.4f+28 && mBloom>.2f) || inside(mBead[Drop],mX,mY)))mWake=now+2.7;
    const bool expand=mExpanded && (!SignatureRest::allowed() || now<mWake || mPanelOpen || mGrab>=0 || covered);
    const auto advance=[&](F32 value,bool on,F32 speed){return mAnimate?unit(value+(on?dt:-dt)*speed):(on?1.f:0.f);};
    mBloom=advance(mBloom,expand,2.45f);
    mReveal=advance(mReveal,mPanelOpen,3.7f);
    mPulse=mAnimate?unit(mPulse-dt*1.75f):0.f;
    static LLCachedControl<F32> size(gSavedSettings,"AeloChromaSize",1.f);
    mSize=llclamp(F32(size),.75f,1.5f);
    layout();
    flow(dt);
    stir(dt);
    if(mPour.remaining>0.f)
    {
        if(!mAnimate || sampling() || restricted() || mBox[Drop].isEmpty())mPour.remaining=0.f;
        else
        {
            const F32 previous=mPour.remaining;
            mPour.remaining=unit(previous-dt*1.38f);
            if(previous>.19f && mPour.remaining<=.19f)
            {
                const auto& into=mBox[mPour.into];
                sound("land");
                if(mPour.into==Drop)
                {
                    mPulse=mSpin=1.f;kick(Drop,3.4f);
                    splash(mBead[Drop].x,mBead[Drop].y,mPour.to,9,mBead[Drop].diameter*.45f);
                }
                else if(!into.isEmpty())
                    splash(F32(into.getCenterX()),F32(into.getCenterY()),mPour.to,6,into.getWidth()*.4f);
            }
        }
    }
    mReturn.remaining=mPour.remaining>0.f || mReturn.remaining<.8f?unit(mReturn.remaining-dt*1.25f):0.f;
    const S32 old=mHover;
    mHover=mCovered || sampling()?-1:hit(mX,mY);
    if(mHover!=old && mHover>=Drop && mHover<=Tools && mGrab<0 && mBloom>=.98f)sound("focus");
    for(S32 i=0;i<Count;++i)
    {
        const F32 target=(mHover==i || (mButtons[i] && mButtons[i]->getVisible() && mButtons[i]->hasFocus()))?1.f:0.f;
        mHeat[i]+=(target-mHeat[i])*(mAnimate?1.f-std::exp(-dt*16.f):1.f);
    }
}
bool Hud::key(KEY code,MASK mask,bool repeated)
{
    // The shared shortcut normally goes through the visible Tools button.
    // Restore its anchor first if the player tucked it away or covered it.
    if(code=='K' && mask==(MASK_CONTROL | MASK_ALT) && !sampling() && !gFocusMgr.getMouseCapture() &&
       !AeloPhoto::cameraMode() && !AeloFlycam::active() && !(gMenuBarView && gMenuBarView->hasAccelerator(code,mask)))
    {
        if(!repeated)
        {
            if(mPanelOpen){mReveal=0.f;inspect(false);}
            mExpanded=true;mBloom=1.f;mWake=mNow+4.;layout();
            if(!mBox[Tools].isEmpty())mDirectory();
        }
        return true;
    }
    if(mask!=MASK_NONE)return false;
    if(code==KEY_ESCAPE && (sampling() || mGrab>=0 || mPanelOpen))
    {
        if(!repeated)
        {
            if(sampling() || mGrab>=0){release();cancelPicker();}
            else inspect(false);
        }
        return true;
    }
    if(mPanelOpen && gFocusMgr.childHasKeyboardFocus(this) && !mSay->hasFocus() &&
       (code==KEY_PAGE_UP || code==KEY_PAGE_DOWN))
    {if(!repeated)turn(code==KEY_PAGE_UP?-1:1);return true;}
    return false;
}
bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    if(mPending)return true;
    if(mArmed){requestPick(x,y);return true;}
    const S32 i=hit(x,y);
    if(i>=0)AurexaAudio::reserveSignatureClick();
    if((i>=Drop && i<=Tools) || (i>=Result && i<Pearl))
    {
        mGrab=i;mStartX=mX=x;mStartY=mY=y;mDragging=false;
        if(i<=Tools)mFlight[i]={};
        if(i>=Result)mPressedItem=mMatches.id(index(i));
        if(mButtons[i])mButtons[i]->setFocus(true);
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    if(i<0 && mPanel.pointInRect(x,y))return true;
    if(i<0 && mChat.pointInRect(x,y))
    {
        if(!mSay->getRect().pointInRect(x,y) || !LLPanel::handleMouseDown(x,y,mask))mSay->setFocus(true);
        return true;
    }
    if(i<0)return false;
    return LLPanel::handleMouseDown(x,y,mask);
}
bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mGrab>=0)
    {
        if(mGrab<=Tools && (std::abs(x-mStartX)>6 || std::abs(y-mStartY)>6))mDragging=true;
        mX=x;mY=y;return true;
    }
    if(sampling())return true;
    return LLPanel::handleHover(x,y,mask) || mPanel.pointInRect(x,y);
}
bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mGrab<0)return sampling() || LLPanel::handleMouseUp(x,y,mask);
    const S32 id=mGrab;
    const auto item=mPressedItem;
    const bool dragged=mDragging || (id<=Tools && (std::abs(x-mStartX)>6 || std::abs(y-mStartY)>6));
    const bool same=hit(x,y)==id;
    release();
    if(!mFocused)return true;
    if(dragged && id==Drop)requestPick(x,y);
    else if(dragged)
    {
        if(mPanel.pointInRect(x,y)){hint("Pin beside Style Match");return true;}
        const bool dock=std::hypot(mBead[Drop].x-x,mBead[Drop].y-y)<mD*(mExpanded?1.82f:.62f);
        savePin(id,x,y,dock);
    }
    else if(same)
    {
        const AeloAppearance::ScopedWindowOrigin origin(mBox[id]);
        if(id>=Result && id<Pearl)openItem(item);else activate(id);
    }
    return true;
}
bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    if(sampling() || mGrab>=0){cancelPicker();release();return true;}
    const S32 id=hit(x,y);
    if(pinned(id))savePin(id,x,y,true);
    else if(id==Drop || id==Pick || id==Outfits)inspect(!mPanelOpen);
    else if(id==Brand)mRun("aurexa_theme",false);
    else if(id==Talk)LLFloaterReg::showInstance("chat_voice");
    else if(id==Region && !AurexaRLV::blocked("showloc"))mRun("map",false);
    else if(id==Apply)
    {
        palette(rgb(0x981D34),"Cherry");activate(Apply);
    }
    else return LLPanel::handleRightMouseDown(x,y,mask) || mPanel.pointInRect(x,y);
    return true;
}
// Scroll on the middle drop to make the whole launcher bigger or smaller.
void Hud::resize(S32 clicks)
{
    const F32 next=llclamp(.05f*ll_round(20.f*mSize)-.05f*llclamp(clicks,-2,2),.75f,1.5f);
    if(next!=mSize)
    {
        mSize=next;
        gSavedSettings.setF32("AeloChromaSize",mSize);
        for(S32 id=Drop;id<=Tools;++id)kick(id,clicks<0?1.6f:-1.6f);
        sound("focus");layout();
    }
    mWake=mNow+4.;
    hint("Launcher size   "+std::to_string(ll_round(100.f*mSize))+"%");
}
bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    if(sampling())return true;
    if(mPanelOpen && mPanel.pointInRect(x,y)){turn(clicks);return true;}
    if(!mBox[Drop].isEmpty() && inside(mBead[Drop],x,y)){resize(clicks);return true;}
    return LLPanel::handleScrollWheel(x,y,clicks);
}
