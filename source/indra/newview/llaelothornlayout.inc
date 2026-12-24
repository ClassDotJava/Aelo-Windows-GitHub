// SPDX-License-Identifier: LGPL-2.1-only
void Hud::layout()
{
    mBox.fill(LLRect());mPanel=mEdit=LLRect();
    const bool compact=mH<410, narrow=mW<=585, stacked=narrow && !compact;
    const F32 s=designScale(mW,mH);
    const S32 head=headerHeight(mW,mH);
    const S32 size=compact?32:stacked?36:llmax(34,ll_round(45*s));
    const S32 right=mW-(compact || stacked?6:ll_round(14*s));
    const S32 rise=mH-(compact?21:stacked?25:ll_round(37*s));
    for(S32 i=0;i<3;++i)mBox[Talk+i]=centered(right-(3-i)*size+size/2,stacked?mH-64:rise,size,size);
    const S32 left=compact || stacked?8:ll_round(16*s);
    const S32 span=compact?(narrow?36:98):stacked?124:ll_round(162*s);
    mBox[Brand]=centered(left+span/2,rise,span,compact?36:stacked?45:ll_round(60*s));
    // The sign hangs in the middle, or as close to it as there is room.
    const S32 edge=stacked?mW-6:mBox[Talk].mLeft-8,gap=mBox[Brand].mRight+8;
    const S32 sign=llmin(stacked?230:compact?190:ll_round(276*s),llmax(0,edge-gap));
    if(sign>=90)
        mBox[Region]=centered(llclamp(mW/2,gap+sign/2,edge-sign/2),rise,sign,compact?32:stacked?38:ll_round(48*s));

    // Three chapel windows on either side of the eye. Between them clicks
    // still reach the world. A narrow screen sets the offerings in one row.
    const S32 middle=compact?llclamp(mW/6,64,88):stacked?80:ll_round(244*s);
    const S32 pitch=llmin(ll_round(79*s),(mW/2-middle/2-6)/3);
    for(S32 i=0;i<6;++i)
    {
        if(stacked || compact)
        {
            const S32 step=(mW-20-(stacked?0:middle))/6,w=llmin(step,56);
            mBox[i]=centered(mW/2+(i-3)*step+step/2+(stacked?0:i<3?-middle/2:middle/2),compact?31:30,w,50);
        }
        else
        {
            const S32 rank=i<3?2-i:i-3,x=mW/2+(i<3?-1:1)*(middle/2+rank*pitch+pitch/2),w=llmin(ll_round(72*s),pitch-2);
            mBox[i]=LLRect(x-w/2,ll_round(140*s),x-w/2+w,ll_round(2*s));
        }
    }
    mEye=stacked?94:compact?37:ll_round(87*s);
    const S32 reach=compact?middle/2:stacked?64:ll_round(88*s);
    mSeat=LLRect(mW/2-reach,mEye+(compact?22:stacked?28:ll_round(34*s)),mW/2+reach,stacked?58:3);
    mBox[Play]=mSeat;
    if(mClean)mBox[Leave]=centered(mW-88,36,150,44);

    // An open sheet has a size of its own, see SignatureSize::Line.
    const bool fixed=compact || stacked || mSheet<0;
    const F32 p=fixed?s:mSize.sheet;
    const S32 over=fixed?head:ll_round(78*p);
    const S32 floor=(fixed?dockHeight(mW,mH):ll_round(146*p))+(mSheet>=0 && mW<640 && !compact?38:0);
    const S32 room=llmax(124,mH-over-floor);
    if(mSheet<0)
    {
        // Three narrow windows over one iron rail. The drop on the rail is
        // the camera on its way between them.
        const F32 k=llclamp(llmin((room-6)/204.f,(mW-20)/290.f),.42f,compact?.62f:stacked?.74f:s);
        mRackK=k;mStep=ll_round(94.f*k);
        mRackX=(compact || stacked?6.f:18.f*s)+48.f*k;
        const F32 tall=204.f*k,foot=llclamp(.52f*mH-.5f*tall,F32(floor),llmax(F32(floor),mH-head-tall));
        mRackY=foot+72.f*k;
        const auto part=[&](F32 l,F32 t,F32 r,F32 b){return LLRect(ll_round(mRackX+l*k),ll_round(mRackY+t*k),ll_round(mRackX+r*k),ll_round(mRackY+b*k));};
        for(S32 i=0;i<3;++i)mBox[Wide+i]=part(94.f*i-45.f,128.f,94.f*i+45.f,-28.f);
        mBox[Wire]=part(-26.f,-28.f,214.f,-44.f);
        mBox[Duration]=part(-42.f,-44.f,72.f,-72.f);
    }
    else
    {
        const F32 u=fixed?1.f:llclamp(p,1.f,1.25f);
        const S32 x=fixed?20:ll_round(36*p);
        const S32 width=llmin(mW-2*x,ll_round(284*u));
        const S32 header=room<206?28:room<260?ll_round(44*u):ll_round(56*u);
        const S32 rows=mSheet==Brand && !fixed?6:5;
        const S32 row=llclamp((room-header-12)/rows,18,ll_round(35*u));
        const S32 h=header+rows*row+llclamp(room-header-rows*row,4,ll_round(18*u));
        const S32 crest=room<260?4:ll_round(30*u);
        const S32 y=llclamp(ll_round(.55f*mH)+h/2,floor+h,llmax(mH-over-crest,floor+h));
        mPanel=LLRect(x,y,x+width,y-h);
        mBox[Close]=centered(mPanel.mRight-ll_round(room<260?19*u:32*u),y-ll_round(room<260?.5f*header:29*u),32,llmin(header,36));
        const S32 l=x+ll_round(15*u),r=mPanel.mRight-ll_round(15*u);
        auto line=[&](S32 id,S32 i)
        {
            const S32 a=y-header-i*row;
            mBox[id]=LLRect(l,a,r,a-row);
        };
        if(mSheet==Brand)
        {
            line(Motion,0);line(Sounds,1);line(Restore,rows-3);line(Themes,rows-2);line(Prefs,rows-1);
            if(rows>5){line(Size,2);mSize.run(l+80*u,r-57*u);}
        }
        else if(mSheet==Lens || mSheet==Light)
        {
            line(Adjust,1);line(Reset,2);line(Preview,3);line(Back,4);
        }
        else if(mSheet==Chat)
        {
            line(Send,0);mBox[Send].mLeft=r-50;
            mEdit=LLRect(l+9,mBox[Send].mTop-3,r-54,mBox[Send].mBottom+3);
            line(Nearby,1);line(Full,2);line(People,3);line(Back,4);
        }
        else
        {
            for(S32 i=0;i<3 && i+3*mPage<S32(mEntries.size());++i)
            {
                line(Row+i,i);line(Pin+i,i);
                mBox[Row+i].mRight=r-56;mBox[Pin+i].mLeft=r-56;
            }
            if(mPage>0)
            {
                line(Prev,3);mBox[Prev].mRight=l+45;
            }
            if((mPage+1)*3<S32(mEntries.size()))
            {
                line(Next,3);mBox[Next].mLeft=r-45;
            }
            line(Full,4);
        }
    }
    for(S32 i=0;i<Count;++i)
    {
        auto* button=mButton[i];
        if(!button)continue;
        const bool visible=!mBox[i].isEmpty() && (mClean==(i==Leave));
        const LLRect& shape=i==Play?mSeat:mBox[i];
        if(visible && button->getRect()!=shape)button->setShape(shape);
        if(button->getVisible()!=visible)button->setVisible(visible);
    }
    const bool edit=!mClean && !mEdit.isEmpty();
    if(edit && mSay->getRect()!=mEdit)mSay->setShape(mEdit);
    if(edit!=mSay->getVisible())mSay->setVisible(edit);
}

S32 Hud::hit(S32 x,S32 y) const
{
    const auto shown=[&](S32 i){return (i==Tools?!mClean:mButton[i]->getVisible()) && mBox[i].pointInRect(x,y);};
    for(S32 i=Count-1;i>=0;--i)
        if(shown(i))return i;
    return -1;
}

void Hud::move(S32 x,S32 y)
{
    if(mGrab==Play)
    {
        const S32 dx=x-mPress.mX;
        if(!mScrubbing && std::abs(dx)<6)return;
        mScrubbing=true;
        const F32 step=llclamp(.087f*mW,50.f,112.f);
        const F32 target=llclamp(mScrubBase+dx/step,0.f,2.f);
        if(target!=mSlide)seek(target,true);
    }
    else if(mGrab==Wire)
        seek((x-mRackX)/llmax(1,mStep),true);
    else if(mGrab==Adjust)
        adjust(F32(x-mBox[Adjust].mLeft-7)/llmax(1,mBox[Adjust].getWidth()-14));
    else if(mGrab==Size)
        mSize.slide(x);
    else if(mGrab==Pan)
    {
        auto& s=mShots[mShot];
        s.panX=llclamp(mBase.panX+F32(x-mPress.mX)/llmax(1,mW),-.25f,.25f);
        s.panY=llclamp(mBase.panY+F32(y-mPress.mY)/llmax(1,mH),-.25f,.25f);
        mGoal=F32(mShot);apply(mGoal);
    }
}

bool Hud::handleMouseDown(S32 x,S32 y,MASK mask)
{
    S32 id=hit(x,y);
    if(id>=0)AurexaAudio::reserveSignatureClick();
    if(id==Tools && mSheet>=0){launch(Tools);return true;}
    if(id==Play)
    {
        // Keep the full-width drag captured by the eye. No motion threshold
        // crossed means an ordinary Play click. Keyboard activation is intact.
        mButton[Play]->setFocus(true);
        mGrab=Play;mScrubbing=false;mScrubBase=mSlide;mScrubWasLive=!mComposed;
        mPress=LLCoordGL(x,y);gFocusMgr.setMouseCapture(this);
        return true;
    }
    // In normal use clicks must reach world objects. Drag on the stage
    // directly in Lens, or Shift-drag with just the shot rail showing.
    if(id<0 && !mClean && !mPanel.pointInRect(x,y) && (mSheet==Lens || (mask==MASK_SHIFT && mSheet<0)))
    {
        if(mShots[mShot].zoom<=1.f){hint("Increase Lens zoom before framing");return true;}
        mBase=mShots[mShot];mPress=LLCoordGL(x,y);id=Pan;
    }
    if(id==Size && !mSize.over(x)){mButton[Size]->setFocus(true);return true;}
    if(id==Wire || id==Adjust || id==Pan || id==Size)
    {
        if(id!=Pan)mButton[id]->setFocus(true);
        mGrab=id;gFocusMgr.setMouseCapture(this);move(x,y);
        return true;
    }
    if(id<0 && mSheet>=0 && !mPanel.pointInRect(x,y)){show(-1);return true;}
    return LLPanel::handleMouseDown(x,y,mask) || mPanel.pointInRect(x,y);
}

bool Hud::handleHover(S32 x,S32 y,MASK mask)
{
    if(mGrab>=0)
    {
        move(x,y);getWindow()->setCursor(mGrab==Pan?UI_CURSOR_SIZEALL:UI_CURSOR_SIZEWE);
        return true;
    }
    return LLPanel::handleHover(x,y,mask) || mPanel.pointInRect(x,y);
}

bool Hud::handleMouseUp(S32 x,S32 y,MASK mask)
{
    if(mGrab<0)return LLPanel::handleMouseUp(x,y,mask) || mPanel.pointInRect(x,y);
    const S32 id=mGrab;move(x,y);
    if(mGrab<0)return true; // Camera ownership changed during the drag.
    release();
    if(id==Play)
    {
        if(mScrubbing)seek(F32(ll_round(mSlide)),false,true);
        else if(mBox[Play].pointInRect(x,y))activate(Play);
        return true;
    }
    if(id!=Wire && id!=Size)save();
    sound("snap");
    return true;
}

bool Hud::handleRightMouseDown(S32 x,S32 y,MASK mask)
{
    const S32 id=hit(x,y);
    if(id>=Inventory && id<=Lens)launch(id);
    else if(id==Brand)launch(Themes);
    else if(id==Talk)LLFloaterReg::showInstance("chat_voice");
    else if(id==Audio)LLFloaterReg::toggleInstance("aelo_volume_mixer");
    else if(id==Region && !AurexaRLV::blocked("showloc"))mRun("map",false);
    else if(id==Size){mSize.reset(mNow);sound("reset");}
    else if(id==Play){release();resetCamera();sound("reset");hint("Live camera restored");}
    else return LLPanel::handleRightMouseDown(x,y,mask) || mPanel.pointInRect(x,y);
    return true;
}

bool Hud::handleScrollWheel(S32 x,S32 y,S32 clicks)
{
    const S32 id=hit(x,y);
    if(id==Play)
    {
        const S32 next=llclamp(mShot+(clicks<0?1:-1),0,2);
        if(clicks && mGrab<0 && next!=mShot)seek(F32(next),false);
    }
    else if(id==Wire || (id>=Wide && id<=Detail))seek(mGoal+.08f*clicks,true);
    else if(id==Adjust){adjust(level()-.02f*clicks);save();}
    else if(id==Size)mSize.nudge(-clicks,mNow);
    else if(mPanel.pointInRect(x,y))
    {
        if((mSheet==Inventory || mSheet==Outfits) && clicks)activate(clicks>0?Next:Prev);
    }
    else return LLPanel::handleScrollWheel(x,y,clicks);
    return true;
}

bool Hud::key(KEY code,MASK mask,bool repeated)
{
    if(code==KEY_ESCAPE && mask==MASK_NONE && !repeated)
    {
        if(mGrab==Play)
        {
            release();
            if(mScrubbing && mScrubWasLive)resetCamera();
            else if(mScrubbing)seek(mScrubBase,true);
        }
        else if(mClean)leave();
        else if(mSheet>=0)show(-1);
        else if(mComposed){resetCamera();hint("Live camera restored");}
        else return false;
        return true;
    }
    if(!gFocusMgr.childHasKeyboardFocus(this) || mClean || mSay->hasFocus() || mask!=MASK_NONE)return false;
    const S32 d=code==KEY_UP || code==KEY_RIGHT?1:code==KEY_LEFT || code==KEY_DOWN?-1:0;
    if(!d)return false;
    if(mButton[Play]->hasFocus())
    {
        const S32 next=llclamp(mShot+d,0,2);
        if(mGrab<0 && next!=mShot)seek(F32(next),false);
    }
    else if(mButton[Adjust]->hasFocus()){adjust(level()+.01f*d);save();}
    else if(mButton[Size]->hasFocus())mSize.nudge(d,mNow);
    else if(mButton[Wire]->hasFocus())seek(mSlide+.02f*d,true);
    else return false;
    return true;
}
