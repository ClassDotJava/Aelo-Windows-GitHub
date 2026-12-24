// SPDX-License-Identifier: LGPL-2.1-only
// Each shot is relative to the current view. Persist composition and local
// shortcuts per account, never a screenshot, location or chat draft.
bool Hud::live() const
{
    return !gDisconnected && mUser.notNull() && mUser==gAgentID &&
        mSession.notNull() && mSession==gAgent.getSessionID();
}

void Hud::read()
{
    std::copy_n(defaults,3,mShots.begin());
    mSeconds=6;
    for(auto& v:mPins)v.clear();
    if(!live() || !gSavedPerAccountSettings.controlExists(sequence))return;
    const LLSD data=gSavedPerAccountSettings.getLLSD(sequence);
    if(data["version"].asInteger()!=1)return;
    const S32 duration=data["seconds"].asInteger();
    if(duration==3 || duration==6 || duration==9)mSeconds=duration;
    auto field=[](const LLSD& v,F32 lo,F32 hi,F32 fallback)
    {
        if(!v.isReal() && !v.isInteger())return fallback;
        const F32 number=F32(v.asReal());
        return std::isfinite(number)?llclamp(number,lo,hi):fallback;
    };
    for(S32 i=0;i<3;++i)
    {
        const auto& d=data["shots"][i];
        auto& s=mShots[i];
        s.zoom=field(d["zoom"],1.f,3.6f,s.zoom);
        s.exposure=field(d["light"],-38.f,58.f,s.exposure);
        s.panX=field(d["x"],-.25f,.25f,s.panX);
        s.panY=field(d["y"],-.25f,.25f,s.panY);
    }
    for(S32 i=0;i<2;++i)
    {
        const auto& list=data[i?"looks":"items"];
        auto& pins=mPins[i];
        if(list.isArray())for(auto p=list.beginArray();p!=list.endArray() && pins.size()<3;++p)
        {
            const auto id=p->asUUID();
            if(id.notNull() && std::find(pins.begin(),pins.end(),id)==pins.end())pins.push_back(id);
        }
    }
}

void Hud::save() const
{
    if(!live() || !gSavedPerAccountSettings.controlExists(sequence))return;
    LLSD data;
    data["version"]=1;data["seconds"]=mSeconds;
    for(const auto& frame:mShots)
    {
        LLSD d;
        d["zoom"]=frame.zoom;d["light"]=frame.exposure;
        d["x"]=frame.panX;d["y"]=frame.panY;
        data["shots"].append(d);
    }
    for(S32 i=0;i<2;++i)for(const auto& id:mPins[i])data[i?"looks":"items"].append(id);
    gSavedPerAccountSettings.setLLSD(sequence,data);
}

Frame Hud::frame(F32 slide) const
{
    const S32 i=slide<1.f?0:1;
    const F32 t=ease(slide-i);
    const auto& a=mShots[i];
    const auto& b=mShots[i+1];
    const auto blend=[t](F32 from,F32 to){return from+(to-from)*t;};
    return {blend(a.zoom,b.zoom),blend(a.exposure,b.exposure),
            blend(a.panX,b.panX),blend(a.panY,b.panY)};
}

void Hud::resetCamera()
{
    Shot::release();
    mSlide=mGoal=mStart=0.f;mShot=0;
    mComposed=mClean=mPlaying=false;
    mNextSample=mNow+.15;
}

bool Hud::apply(F32 t)
{
    mSlide=llclamp(t,0.f,2.f);
    Frame view=frame(mSlide);
    // Each take pushes in from the live view and eases back out at the cut.
    // Never write the temporary push into the resident's framing.
    if(mPlaying && mMotion)
    {
        const F32 phase=std::fmod(3.f*progress(),1.f);
        const F32 mixIn=ease(6.f*llmin(phase,1.f-phase));
        view.zoom=1.f+mixIn*(llmin(3.6f,view.zoom*(1.f+.08f*phase))-1.f);
        view.panX*=mixIn;view.panY*=mixIn;view.exposure*=mixIn;
    }
    if(!live() || !Shot::submit(view))
    {
        resetCamera();release();
        hint("Use a free third-person camera while standing still");
        return false;
    }
    mComposed=true;
    return true;
}

void Hud::seek(F32 slide,bool snap,bool lock)
{
    mPlaying=false;
    mStart=mSlide;mSince=mNow;mGoal=llclamp(slide,0.f,2.f);
    const S32 next=ll_round(mGoal);
    const bool changed=next!=mShot;
    if(!apply(snap || !mMotion?mGoal:mStart))return;
    if(lock)sound("apply");
    else if(!snap || changed)sound("select",next);
    if(mMotion && (!snap || changed))mJudged=mTime;
    mShot=next;
}

void Hud::play()
{
    if(mPlaying || mClean){leave();return;}
    mSince=mNow;mPlaying=true;mShot=0;mGoal=0.f;
    if(!apply(0.f))return;
    show(-1);sound("needle");
}

void Hud::leave(bool finish)
{
    if(mPlaying)resetCamera();
    mClean=false;
    sound(finish?"travel":"open");
    gFocusMgr.releaseFocusIfNeeded(this);
    layout();
}

void Hud::advance()
{
    if(!mComposed)return;
    // Manual camera actions and changes to camera ownership win immediately.
    if(!Shot::engaged()){resetCamera();release();return;}
    const F32 age=llmax(0.f,F32(mNow-mSince));
    if(mPlaying)
    {
        const F32 fraction=progress();
        if(fraction>=1.f){leave(true);return;}
        const S32 next=llmin(2,S32(3.f*fraction));
        mShot=next;mGoal=F32(next);
        apply(mGoal);
    }
    else if(mGoal!=mSlide)
    {
        const F32 t=mMotion?age/.83f:1.f;
        apply(t>=1.f?mGoal:mStart+(mGoal-mStart)*ease(t));
    }
}

F32 Hud::level() const
{
    const auto& s=mShots[mShot];
    return mSheet==Light?(s.exposure+38.f)/96.f:(s.zoom-1.f)/2.6f;
}

void Hud::adjust(F32 amount)
{
    const F32 v=llclamp(amount,0.f,1.f);
    auto& s=mShots[mShot];
    if(mSheet==Light)s.exposure=F32(ll_round(v*96.f))-38.f;
    else
    {
        s.zoom=1.f+F32(ll_round(v*260.f))*.01f;
        if(s.zoom<=1.f)s.panX=s.panY=0.f;
    }
    mGoal=F32(mShot);apply(mGoal);
}

void Hud::clearFilm()
{
    if(sampler.get()==this)sampler=LLHandle<LLView>();
    if(mFilm.isComplete())mFilm.release();
    if(mResolve.isComplete())mResolve.release();
    mReady=false;mNextSample=0.;
}

void Hud::sample()
{
    sampler=LLHandle<LLView>();
    if(!live() || mNow<mNextSample || !isInVisibleChain() || !gViewerWindow ||
       !gFocusMgr.getAppHasFocus() || mClean || mComposed || mPrivate ||
       Shot::engaged() || AurexaGlass::premiumStyle()!="thorn" ||
       LLRenderTarget::getCurrentBoundTarget() || !gAgent.getRegion() ||
       gAgent.getRegion()->getRegionID()!=mRegion || AurexaRLV::blocked("showloc") ||
       AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showinv"))return;
    // One reduced, pre-UI GPU image shared across all three cuts. Frame
    // changes only move UVs, even when scrubbing at full frame rate.
    mNextSample=mNow+.42;
    const LLRect view=gViewerWindow->getWorldViewRectRaw();
    const S32 width=view.getWidth(),height=view.getHeight();
    if(width<32 || height<32)return;
    const U32 w=512,h=U32(llclamp(ll_round(512.f*height/width),64,1024));
    if(mFilm.isComplete() && mFilm.getHeight()!=h){mReady=false;mFilm.release();}
    if(!mFilm.isComplete())
    {
        if(!mFilm.allocate(w,h,GL_RGBA8,false,LLTexUnit::TT_TEXTURE,LLTexUnit::TMG_AUTO))return;
        mFilm.bindTexture(0,0,LLTexUnit::TFO_BILINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_A,GL_ONE);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    gGL.flush();
    LLGLDisable scissor(GL_SCISSOR_TEST);
    GLint samples=0;
    glGetIntegerv(GL_SAMPLES,&samples);
    U32 source=0;
    S32 left=view.mLeft,bottom=view.mBottom;
    if(samples>1)
    {
        // Multisampled framebuffers require a 1:1 resolve before scaling.
        if(!mResolve.isComplete() || mResolve.getWidth()!=U32(width) || mResolve.getHeight()!=U32(height))
        {
            mResolve.release();
            if(!mResolve.allocate(width,height,GL_RGBA8))return;
        }
        mResolve.bindTarget();
        source=LLRenderTarget::sCurFBO;
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glReadBuffer(GL_BACK);
        glBlitFramebuffer(left,bottom,view.mRight,view.mTop,0,0,width,height,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
        mResolve.flush();left=bottom=0;
    }
    mFilm.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
    glReadBuffer(source?GL_COLOR_ATTACHMENT0:GL_BACK);
    glBlitFramebuffer(left,bottom,left+width,bottom+height,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,LLRenderTarget::sCurFBO);
    mFilm.flush();
    mReady=true;
}
