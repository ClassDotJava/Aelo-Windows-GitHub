// SPDX-License-Identifier: LGPL-2.1-only
// MONO • native UI geometry. All coordinates are logical viewer pixels.
const LLFontGL* Hud::face(F32 px,bool bold,F32& scale)
{
    struct SizeName {F32 px;const char* id;};
    static constexpr SizeName sizes[]={{16.f,"AeloDrift16"},{20.f,"AeloDrift20"},{24.f,"AeloDrift24"},
        {36.f,"AeloDrift36"},{64.f,"AeloDrift64"},{88.f,"AeloDrift88"}};
    // The viewer keeps these for as long as it runs, also when its scale changes.
    static std::array<const LLFontGL*,2*std::size(sizes)> known{};
    S32 best=0;
    for(S32 i=0;i<S32(std::size(sizes));++i)
    {
        if(sizes[i].px*llmax(LLFontGL::sHorizDPI,LLFontGL::sVertDPI)>256.f*96.f)break;
        best=i;if(sizes[i].px>=px*1.08f)break;
    }
    auto& font=known[2*best+(bold?1:0)];
    if(!font)font=LLFontGL::getFont(LLFontDescriptor("SansSerif",sizes[best].id,
        U8(LLFontGL::FILTER_GLYPHS | (bold?LLFontGL::BOLD:LLFontGL::NORMAL))));
    scale=font?px/sizes[best].px:1.f;
    return font;
}
void Hud::label(const std::string& s,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,
                bool bold,LLFontGL::HAlign align) const
{
    if(width<2 || s.empty() || color.mV[3]<.005f)return;
    F32 scale=1.f;
    const auto* font=face(px,bold,scale);
    if(!font){print(utf8str_to_wstring(s),x,y,color,width,1.f,align,LLFontGL::getFontSansSerif(),true);return;}
    const AurexaProfileDraw::Placed transform(F32(x),F32(y),0.f,scale,scale);
    print(utf8str_to_wstring(s),0,0,color,llceil(width/scale),1.f,align,font,true);
}

void Hud::box(LLRect r,F32 radius,LLColor4 color)
{
    if(!r.isEmpty() && color.mV[3]>.002f)rounded(r,radius,color,color);
}
// Round things grow and travel between pixels, so nothing jumps by one.
void Hud::dot(S32 x,S32 y,F32 d,const LLColor4& color)
{
    const S32 even=2*ll_round(d*.5f);
    if(even<2 || color.mV[3]<=.002f)return;
    if(std::abs(d-even)<.04f){ellipse(centered(x,y,even,even),color);return;}
    const AurexaProfileDraw::Placed size(F32(x),F32(y),0.f,d/even,d/even);
    ellipse(centered(0,0,even,even),color);
}
void Hud::slab(F32 x,F32 y,F32 w,F32 h,F32 radius,const LLColor4& color)
{
    const S32 across=2*ll_round(w*.5f),high=2*ll_round(h*.5f);
    if(across<2 || high<2 || color.mV[3]<=.002f)return;
    const AurexaProfileDraw::Placed at(x,y,0.f,w/across,h/high);
    rounded(centered(0,0,across,high),radius,color,color);
}
void Hud::glyph(Glyph icon,S32 x,S32 y,F32 d,const LLColor4& ink)
{
    const S32 even=2*ll_round(d*.5f);
    if(even<4 || ink.mV[3]<.005f)return;
    if(std::abs(d-even)<.04f){AeloRPDraw::icon(icon,centered(x,y,even,even),ink,1.35f);return;}
    const AurexaProfileDraw::Placed size(F32(x),F32(y),0.f,d/even,d/even);
    AeloRPDraw::icon(icon,centered(0,0,even,even),ink,1.35f);
}

void Hud::stroke(const char* path,S32 x,S32 y,F32 d,const LLColor4& ink,F32 weight) const
{
    if(d<3.f || ink.mV[3]<.005f)return;
    // These paths are fixed literals. Tessellate their curves only once.
    static std::map<std::string,AeloIconGeometry::Geometry> paths;
    auto it=paths.find(path);
    if(it==paths.end())it=paths.emplace(path,AeloIconGeometry::parse(path)).first;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex=[&](const AeloIconGeometry::Vertex& v)
    {
        gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],ink.mV[3]*v.alpha);
        gGL.vertex2f(x-d*.5f+v.point.x,y+d*.5f-v.point.y);
    };
    AeloIconGeometry::mesh(it->second,d/24.f,weight,.85f,[&](const auto& a,const auto& b,const auto& c)
    {vertex(a);vertex(b);vertex(c);});
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::keyFace(S32 id,Glyph icon,S32 size,bool wash) const
{
    const LLRect& r=mBox[id];
    if(r.isEmpty())return;
    const S32 x=r.getCenterX(),y=r.getCenterY();
    const F32 h=mHeat[id],down=mPush[id];
    dot(x,y,llmin(r.getWidth(),r.getHeight())-2-3.f*down,white%((wash?.045f:0.f)+h*.10f+down*.06f));
    glyph(icon,x,y,size+1.2f*h-2.2f*down,mix(ash,white,h));
}
void Hud::pill(S32 id,const std::string& title,bool bright) const
{
    const auto& r=mBox[id];
    if(r.isEmpty())return;
    const F32 x=F32(r.getCenterX()),y=F32(r.getCenterY()),k=1.f-.022f*mPush[id];
    const AurexaProfileDraw::Placed press(x,y,0.f,k,k,x,y);
    box(r,24.f,bright?mix(white,ash,.3f*mHeat[id]):mix(mRaised,white,.10f*mHeat[id]+.05f*mPush[id]));
    center(title,r,12.5f,bright?graphite:white,true);
}
void Hud::toggle(S32 id,Glyph icon,const std::string& title,F32 on)
{
    const auto& r=mBox[id];
    if(r.isEmpty())return;
    const S32 y=r.getCenterY();
    glyph(icon,r.mLeft+8,y,15,mix(ash,white,mHeat[id]));
    label(title,r.mLeft+24,y,r.getWidth()-70,12.5f,white);
    const S32 x=r.mRight-18;
    const F32 lit=llclamp(on,0.f,1.f);
    box(centered(x,y,35,21),11.f,mix(mix(mRaised,white,.13f+mHeat[id]*.17f),white,lit));
    // The knob stretches a little on its way, like a bead on a rail.
    const F32 travel=1.f-std::abs(2.f*lit-1.f);
    slab(x-7.f+14.f*lit,F32(y),15.f+4.f*travel+2.f*mPush[id],15.f,7.5f,mix(white,graphite,lit));
}

void Hud::drawAllTools(const LLRect& r,bool over,bool pressed)
{
    if(r.isEmpty())return;
    mLogoOver=mLogoOver || over || pressed;
    const S32 x=r.getWidth()>45?r.mLeft+30:r.getCenterX(),y=r.getCenterY();
    const F32 heat=SignatureRest::ease(mLogoHeat),born=mMotion?SignatureRest::ease((mBirth-.05f)/.9f):1.f;
    // Three rings make an iris. It opens for the pointer and shuts under a press.
    const F32 a=F32(std::fmod(mTime*.15,6.283185))+.55f*heat+1.6f*(1.f-born);
    const F32 radius=(pressed?11.8f:13.8f+.9f*heat)*(.55f+.45f*born),squash=.58f+.20f*heat-(pressed?.22f:0.f);
    for(S32 j=0;j<3;++j)
    {
        const F32 turn=j*1.04719755f*born+a;
        const F32 cs=std::cos(turn),sn=std::sin(turn);
        const auto at=[&](F32 t,F32 w,F32 opacity)
        {
            const F32 u=std::cos(t)*(radius+w),v=std::sin(t)*(radius*squash+w);
            gGL.color4f(1.f,1.f,1.f,opacity);
            gGL.vertex2f(x+u*cs-v*sn,y+v*cs+u*sn);
        };
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        for(S32 h=-1;h<=1;++h)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 k=0;k<=48;++k)
            {
                const F32 t=k*6.2831853f/48.f;
                at(t,h-.5f,h==-1?0.f:1.f);
                at(t,h+.5f,h==1?0.f:1.f);
            }
            gGL.end();
        }
        gGL.color4f(1.f,1.f,1.f,1.f);
    }
    if(r.getWidth()>45)label("mono",x+23,y,76,24.f,white%born,true);
}
void Hud::drawDirectory(const LLRect& r,const std::string& title)
{
    mDesk=mNow+.4; // The camera stays while its directory is open.
    glyph(Glyph::Apps,r.mLeft+24,r.mTop-23,18,white);
    label(title,r.mLeft+43,r.mTop-23,r.getWidth()-92,15.f,white,true);
}

void Hud::paintHeader()
{
    plate(mCapsule,23.f,mSurface);
    const S32 y=mCapsule.getCenterY();
    // Without an open section the plate draws in to one key and goes out.
    const F32 lens=llmax(36.f,F32(mRailWide)),there=SignatureRest::unit((F32(mRailWide)-3.f)/30.f);
    if(there>0.f)slab(mRailAt,F32(y),lens,38.f,19.f,white%there);
    for(S32 i=0;i<7;++i)
    {
        const LLRect& r=mBox[i];
        const F32 named=r.getWidth()>46?mGrow[i]:0.f,h=mHeat[i];
        const S32 x=SignatureRest::blend(r.getCenterX(),r.mLeft+20,named);
        // The ink turns while the light plate passes under it.
        const F32 cover=there*SignatureRest::unit((lens*.5f-std::abs(x-mRailAt))/8.f);
        dot(x,y,llmin(34,r.getWidth()-2)-3.f*mPush[i],white%((.09f*h+.05f*mPush[i])*(1.f-cover)));
        const auto ink=mix(mix(ash,white,h),graphite,cover);
        const F32 born=mMotion?SignatureRest::ease((mBirth-.20f-.035f*i)/.34f):1.f;
        const F32 d=(20.f+1.5f*h-2.2f*mPush[i])*born;
        if(i==0)stroke("M22 12C22 17.5 17.5 22 12 22C6.5 22 2 17.5 2 12C2 6.5 6.5 2 12 2C17.5 2 22 6.5 22 12ZM9 2.6V13.8L18.8 19.2M2 10L11.8 15.4L21 10M5.2 4.8L15 10.3V21.5M3.6 17.4L13.2 11.9M9 10.3L18.5 4.8",x,y,d,ink,1.25f);
        else if(i==2)stroke("M4.5 7H19.5L21 19Q21 22 18 22H6Q3 22 3 19ZM8 10V6C8 0 16 0 16 6V10",x,y,d,ink,1.35f);
        else if(i==3)stroke("M9 6C9 1 16 1 15 6Q15 7.5 12 9V11L22 18Q23 20 20 20H4Q1 20 2 18L12 11",x,y,d,ink,1.35f);
        else glyph(symbols[sections[i]],x,y,d,ink);
        if(named>.05f)
        {
            LLLocalClipRect clip(r);
            label(titles[sections[i]],x+15,y,80,11.8f,graphite%(named*named*cover),true);
        }
    }
    keyFace(Mic,Glyph::Voice,18);
    if(!LLVoiceClient::getInstance()->getUserPTTState())
        stroke("M3 2L21 22",mBox[Mic].getCenterX(),mBox[Mic].getCenterY(),17,white,1.5f);
    else if(!mBox[Mic].isEmpty())
    {
        // A live microphone is the one thing that has to be seen at a glance.
        const F32 beat=mMotion?.5f+.5f*std::sin(F32(std::fmod(mTime*6.,6.283185))):1.f;
        band(centered(mBox[Mic].getCenterX(),mBox[Mic].getCenterY(),32,32),16.f,0.f,1.6f+1.4f*beat,
             [&](F32,F32){return std::make_pair(needle,needle%(.55f*beat));});
    }
    static LLCachedControl<bool> mute(gSavedSettings,"MuteAudio",false);
    keyFace(Audio,mute?Glyph::Muted:Glyph::Speaker,18);
    keyFace(Bell,Glyph::Bell,18);
    if(mUnread && !mBox[Bell].isEmpty())dot(mBox[Bell].getCenterX()+8,mBox[Bell].getCenterY()+9,6,needle);
    const auto& r=mBox[Settings];
    const S32 cy=r.getCenterY();
    dot(r.getCenterX(),cy,33.f-3.f*mPush[Settings],white%(.09f*mHeat[Settings]+.05f*mPush[Settings]));
    stroke("M3 7H7M12 7H21M3 17H12M17 17H21M12 7C12 10 7 10 7 7C7 4 12 4 12 7ZM17 17C17 20 12 20 12 17C12 14 17 14 17 17Z",
        r.getCenterX(),cy,19.f+1.2f*mHeat[Settings]-2.f*mPush[Settings],mix(ash,white,mHeat[Settings]),1.4f);
    const S32 d=llmin(mBox[User].getWidth()-2,36);
    const LLRect photo=centered(mBox[User].getCenterX(),cy,d,d);
    dot(photo.getCenterX(),cy,d+2.f,mix(mRaised,white,mHeat[User]));
    if(mPortrait && mPortrait->hasGLTexture() && mPortrait->getWidth()>0 && mPortrait->getHeight()>0)
        rounded(photo,d*.5f,white,white,mPortrait.get(),AurexaProfileDraw::cover(mPortrait->getWidth(),mPortrait->getHeight(),d,d));
    else glyph(Glyph::Profile,photo.getCenterX(),cy,19,white);
}

void Hud::paintFrame()
{
    const auto& r=mStage;
    const auto fill=[&](S32 l,S32 t,S32 right,S32 b)
    {
        if(l<right && b<t)gl_rect_2d(LLRect(l,t,right,b),mBase);
    };
    fill(0,mH,mW,r.mTop);fill(0,r.mBottom,mW,0);
    fill(0,r.mTop,r.mLeft,r.mBottom);fill(r.mRight,r.mTop,mW,r.mBottom);
    // Inverted rounded mask, leaving the live world completely untouched.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 radius=23.f*(1.f-away(0.f));
    if(radius<.5f)return;
    for(S32 side:{-1,1})for(S32 end:{-1,1})
    {
        const F32 x=F32(side<0?r.mLeft:r.mRight),y=F32(end<0?r.mBottom:r.mTop);
        for(S32 layer=0;layer<2;++layer)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for(S32 i=0;i<=24;++i)
            {
                const F32 a=i*1.570796327f/24.f,u=std::cos(a),v=std::sin(a);
                const F32 px=x-side*radius*(1.f-u),py=y-end*radius*(1.f-v);
                gGL.color4fv(mBase.mV);gGL.vertex2f(px,py);
                if(layer)
                {
                    gGL.color4fv((mBase%0.f).mV);gGL.vertex2f(px-side*u,py-end*v);
                }
                else gGL.vertex2f(x,y);
            }
            gGL.end();
        }
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::paintGuides()
{
    const F32 out=away(0.f),seen=SignatureRest::unit(1.f-1.6f*out);
    const auto& eye=mBox[Quiet];
    if(mQuiet)
    {
        // The way back stays in sight, faint until somebody looks for it.
        if(eye.isEmpty())return;
        const F32 alpha=llmax(1.f-F32(mHide)*.8f,mHeat[Quiet]);
        dot(eye.getCenterX(),eye.getCenterY(),40.f-3.f*mPush[Quiet],graphite%(.7f*alpha));
        glyph(Glyph::View,eye.getCenterX(),eye.getCenterY(),18.f+1.2f*mHeat[Quiet],white%alpha);
    }
    if(mBox[Region].isEmpty() || seen<.01f)return;
    const auto& region=mBox[Region];
    const S32 y=region.getCenterY();
    const S32 x=region.mLeft+22;
    const S32 width=mStage.getWidth();
    static LLCachedControl<bool> grid(gSavedSettings,"AeloMonoGrid",false);
    if(grid)
    {
        for(S32 i=1;i<=2;++i)
        {
            const S32 u=mStage.mLeft+i*width/3,v=mStage.mBottom+i*mStage.getHeight()/3;
            gl_rect_2d(LLRect(u,mStage.mTop,u+1,mStage.mBottom),white%(.33f*seen));
            gl_rect_2d(LLRect(mStage.mLeft,v+1,mStage.mRight,v),white%(.33f*seen));
        }
    }
    // A breath of shade at the top, and a calm well behind every line, so
    // they read on snow, on fog and over lit windows.
    const LLRect shadow(mStage.mLeft,mStage.mTop,mStage.mRight,mStage.mTop-106);
    rounded(shadow,22.f,graphite%(.34f*seen),graphite%0.f);
    paintRim(seen);
    box(region,21,graphite%((.66f+.12f*mHeat[Region])*seen));
    dot(x-1,y,36.f-2.f*mPush[Region],white%((.10f+.12f*mHeat[Region])*seen));
    glyph(Glyph::Pin,x-1,y,16.f+1.5f*mHeat[Region]-2.f*mPush[Region],white%seen);
    const S32 room=region.mRight-x-38;
    if(room>20)
    {
        label(mPlace,x+26,y+(mParcel.empty()?0:8),room,14.5f,white%seen,true);
        label(mParcel,x+26,y-10,room,11.8f,white%(.86f*seen));
    }
    if(width>=624)
    {
        const S32 mid=mStage.getCenterX();
        box(centered(mid,y,184,42),21,graphite%(.62f*seen));
        const char* const compass[]={"N","NE","E","SE","S","SW","W","NW"};
        const S32 first=ll_round(mAngle/4.5f);
        for(S32 i=first-10;i<=first+10;++i)
        {
            const F32 dx=(i*4.5f-mAngle)*1.6f,k=SignatureRest::unit(1.f-std::abs(dx)/78.f);
            const auto ink=white%(seen*(.22f+.78f*k)*SignatureRest::unit((76.f-std::abs(dx))/12.f));
            const S32 point=(i%80+80)%80;
            if(point%10==0)
            {
                const AurexaProfileDraw::Placed between(dx,0.f,0.f);
                label(compass[point/10],mid,y+4,26,10.f+1.6f*k,ink,true,LLFontGL::HCENTER);
            }
            else if(point%10!=1 && point%10!=9)notch(mid+dx,y+3.f,(point%5?1.6f:3.6f)+1.4f*k*k,1.f,ink%.7f);
        }
        dot(mid,y-11,4,white%seen);
    }
    const auto& money=mBox[Money];
    if(!money.isEmpty())
    {
        // One well for both, so the corner stays one piece.
        box(LLRect(money.mLeft,money.mTop,mQuiet || eye.isEmpty()?money.mRight:eye.mRight,money.mBottom),21,graphite%(.66f*seen));
        LLRect lit=money;lit.stretch(-3);
        box(lit,18,white%(.13f*mHeat[Money]*seen));
        label(mMoney,money.mRight-6,y,money.getWidth()-14,12.5f,white%seen,true,LLFontGL::RIGHT);
    }
    if(mQuiet || eye.isEmpty())return;
    if(money.isEmpty())dot(eye.getCenterX(),y,42.f,graphite%(.66f*seen));
    dot(eye.getCenterX(),y,36.f-2.f*mPush[Quiet],white%((.10f+.12f*mHeat[Quiet])*seen));
    glyph(Glyph::View,eye.getCenterX(),y,17.f+1.2f*mHeat[Quiet],white%seen);
    stroke("M3 2L21 22",eye.getCenterX(),y,16,white%seen,1.25f);
}

void Hud::clearFilm()
{
    if(sampler.get()==this)sampler=LLHandle<LLView>();
    for(auto& target:mFrames)if(target.isComplete())target.release();
    if(mResolve.isComplete())mResolve.release();
    mNeedSample=false;mReady.fill(false);mNextSample=0.;
}

void Hud::forgetShot(S32 index)
{
    if(index<0 || index>=capacity)return;
    mReady[mSlots[index]]=false;
    std::rotate(mSlots.begin()+index,mSlots.begin()+index+1,mSlots.end());
}

void Hud::sample()
{
    sampler=LLHandle<LLView>();
    if(!mNeedSample || Glide::transitioning() || mNow<mNextSample || !isInVisibleChain() || !gViewerWindow || !gFocusMgr.getAppHasFocus()
       || mPrivate || mQuiet || AurexaGlass::premiumStyle()!="mono" || LLRenderTarget::getCurrentBoundTarget()
       || mSession!=gAgent.getSessionID() || !gAgent.getRegion() || gAgent.getRegion()->getRegionID()!=mRegionID
       || AurexaRLV::blocked("showloc") || AurexaRLV::blocked("shownames") || AurexaRLV::blocked("showinv"))return;
    const LLRect view=gViewerWindow->getWorldViewRectRaw();
    if(view.getWidth()<16 || view.getHeight()<16)return;
    mNeedSample=false;mNextSample=mNow+.1;
    // Keep the key images separate from the transient scrub samples. The
    // slots travel with their shots across reorders and starter replacement.
    S32 index=llclamp(ll_round(Glide::frame()*(frames-1)),0,frames-1);
    if(Glide::selected()>=0 && Glide::selected()<Glide::count())
        index=mSlots[Glide::selected()];
    else if(mPlaying && Glide::count()>1)
    {
        const F32 k=Glide::frame()*(Glide::count()-1);
        if(std::abs(k-ll_round(k))<.08f)index=mSlots[ll_round(k)];
    }
    auto& target=mFrames[index];
    // Twice the size it is shown at, with smaller copies, so a film of tiny
    // pictures is as smooth as the one under the pointer.
    constexpr S32 w=320,h=180;
    if(!target.isComplete())
    {
        if(!target.allocate(w,h,GL_RGBA8,false,LLTexUnit::TT_TEXTURE,LLTexUnit::TMG_AUTO))return;
        target.bindTexture(0,0,LLTexUnit::TFO_BILINEAR);
        glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_SWIZZLE_A,GL_ONE);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    const S32 sx=llmin(view.getWidth(),view.getHeight()*w/h)/2;
    const S32 sy=llmin(view.getHeight(),view.getWidth()*h/w)/2;
    const S32 cx=view.getCenterX(),cy=view.getCenterY();
    gGL.flush();
    LLGLDisable scissor(GL_SCISSOR_TEST);
    GLint samples=0;
    glGetIntegerv(GL_SAMPLES,&samples);
    S32 left=cx-sx,bottom=cy-sy;
    U32 source=0;
    if(samples>1)
    {
        // A multisample resolve cannot also resize. Resolve at 1:1 first.
        const U32 rw=2*sx,rh=2*sy;
        if(!mResolve.isComplete() || mResolve.getWidth()!=rw || mResolve.getHeight()!=rh)
        {
            mResolve.release();
            if(!mResolve.allocate(rw,rh,GL_RGBA8))return;
        }
        mResolve.bindTarget();
        source=LLRenderTarget::sCurFBO;
        glBindFramebuffer(GL_READ_FRAMEBUFFER,0);glReadBuffer(GL_BACK);
        glBlitFramebuffer(left,bottom,cx+sx,cy+sy,0,0,rw,rh,GL_COLOR_BUFFER_BIT,GL_NEAREST);
        glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
        mResolve.flush();left=bottom=0;
    }
    target.bindTarget();
    glBindFramebuffer(GL_READ_FRAMEBUFFER,source);
    glReadBuffer(source?GL_COLOR_ATTACHMENT0:GL_BACK);
    glBlitFramebuffer(left,bottom,left+2*sx,bottom+2*sy,0,0,w,h,GL_COLOR_BUFFER_BIT,GL_LINEAR);
    glBindFramebuffer(GL_READ_FRAMEBUFFER,LLRenderTarget::sCurFBO);
    target.flush();mReady[index]=true;
}

// The picture closest in time to a place on the film, or -1.
S32 Hud::nearest(F32 at,F32& gap) const
{
    S32 n=-1;
    gap=F32(frames);
    for(S32 i=0;i<frames+Glide::count();++i)
    {
        const S32 candidate=i<frames?i:mSlots[i-frames];
        const F32 time=i<frames?F32(i)/(frames-1):F32(i-frames)/llmax(1,Glide::count()-1);
        const F32 delta=std::abs(time-at);
        if(mReady[candidate] && delta<gap){n=candidate;gap=delta;}
    }
    return n;
}

// One of those small surfaces with round, smooth corners.
void Hud::photo(const LLRect& r,F32 radius,U32 name,const LLRectf& uv,const LLColor4& ink)
{
    constexpr S32 step=6,quarter=AurexaProfileDraw::circleSegments/4,corners=quarter/step+1;
    const auto& circle=AurexaProfileDraw::unitCircle();
    AurexaProfileDraw::fillContour(r,ink,ink,corners*4,[&](S32 i)
    {
        const S32 corner=i/corners;
        const auto& v=circle[corner*quarter+(i%corners)*step];
        const F32 cx=corner==0 || corner==3?r.mRight-radius:r.mLeft+radius;
        const F32 cy=corner<2?r.mTop-radius:r.mBottom+radius;
        return AurexaProfileDraw::EdgePoint{cx+v.mV[VX]*radius,cy+v.mV[VY]*radius,v.mV[VX],v.mV[VY]};
    },nullptr,uv,name);
}
void Hud::mini(F32 at,const LLRect& r,F32 alpha,S32 shotIndex,F32 radius)
{
    if(r.isEmpty() || alpha<.01f)return;
    F32 gap=0.f;
    const S32 n=shotIndex<0?nearest(at,gap):mReady[mSlots[shotIndex]]?mSlots[shotIndex]:-1;
    if(mPrivate || n<0 || !mFrames[n].isComplete() || !gGL.getTexUnit(0)->bind(&mFrames[n]))
    {
        const bool large=r.getHeight()>=70;
        box(r,llmax(4.f,radius),mRaised%alpha);glyph(Glyph::Image,r.getCenterX(),r.getCenterY(),large?20.f:14.f,ash%alpha);
        // An empty viewfinder until the camera has been there.
        if(large)for(const S32 side:{-1,1})for(const S32 up:{-1,1})
        {
            const S32 cx=r.getCenterX()+side*(r.getWidth()/2-12),cy=r.getCenterY()+up*(r.getHeight()/2-12);
            gl_rect_2d(LLRect(llmin(cx,cx-side*9),cy+1,llmax(cx,cx-side*9),cy),ash%(.45f*alpha));
            gl_rect_2d(LLRect(llmin(cx,cx-side),llmax(cy,cy-up*9)+(up>0?1:0),llmax(cx,cx-side),llmin(cy,cy-up*9)+(up>0?1:0)),ash%(.45f*alpha));
        }
        return;
    }
    // Preserve the source aspect ratio even at the ends of the reel.
    const F32 ratio=F32(r.getWidth())/r.getHeight()*(9.f/16.f);
    const F32 u=.5f*llmin(1.f,ratio),v=.5f*llmin(1.f,1.f/ratio);
    if(radius>0.f){photo(r,radius,mFrames[n].getTexture(),LLRectf(.5f-u,.5f+v,.5f+u,.5f-v),white%alpha);return;}
    gGL.color4f(1.f,1.f,1.f,alpha);gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.texCoord2f(.5f-u,.5f-v);gGL.vertex2i(r.mLeft,r.mBottom);
    gGL.texCoord2f(.5f+u,.5f-v);gGL.vertex2i(r.mRight,r.mBottom);
    gGL.texCoord2f(.5f-u,.5f+v);gGL.vertex2i(r.mLeft,r.mTop);
    gGL.texCoord2f(.5f+u,.5f+v);gGL.vertex2i(r.mRight,r.mTop);
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

void Hud::paintBar()
{
    if(mBar.isEmpty())return;
    const S32 y=mBar.getCenterY();
    lift(mBar,34.f,1.f);
    rounded(mBar,34.f,mix(mSurface,white,.17f),mix(mBase,white,.07f));LLRect inner=mBar;inner.stretch(-1);
    rounded(inner,33,mSurface%.98f,mBase%.99f);
    if(mBox[Play].isEmpty())return; // On its way in or out it is only its plate.
    const LLRect& p=mBox[Play];
    dot(p.mLeft+24,y,46.f-3.f*mPush[Play],mix(white,ash,.26f*mHeat[Play]));
    paintPlay(F32(p.mLeft+24),F32(y),1.f-.07f*mPush[Play]);
    if(p.getWidth()>90)
    {
        label("Glide",p.mLeft+57,y+8,55,13.f,white,true);
        label(llformat("%.1f / %.1fs",value(Speed)*Glide::frame(),value(Speed)),p.mLeft+57,y-8,62,10.2f,ash);
    }
    const LLRect& f=mBox[Film];
    if(!f.isEmpty())
    {
        const S32 w=f.getWidth(),h=llmin(36,mBar.getHeight()-18);
        const S32 n=llclamp(w/53,1,30);
        // The film rolls out of its can when the camera is picked up.
        const F32 roll=mMotion?SignatureRest::ease((mBirth-.45f)/.85f):1.f;
        for(S32 i=0;i<n;++i)
        {
            const F32 there=SignatureRest::unit(roll*(n+3)-i);
            if(there<=0.f)break;
            const S32 side=ll_round((1.f-there)*h*.5f);
            mini((i+.5f)/n,LLRect(f.mLeft+i*w/n,y+h/2-side,f.mLeft+(i+1)*w/n-2,y-h/2+side),(.78f+.19f*mHeat[Film])*there);
        }
        for(S32 i=0;i<Glide::count();++i)
        {
            const S32 x=f.mLeft+3+i*(w-6)/llmax(1,Glide::count()-1);
            // A kept picture lands on its mark.
            const F32 landed=i==Glide::selected() && mMotion?std::sin(F_PI*SignatureRest::unit((mSaved-.66f)/.38f)):0.f;
            const F32 d=1.f+.9f*landed;
            const AurexaProfileDraw::Placed rotate(F32(x),F32(y),45.f,d,d);
            box(centered(0,0,10,10),2,graphite%(.55f*roll));
            box(centered(0,0,7,7),1,white%roll);
        }
        if(mPeek>.02f && mGrab<0)notch(std::round(mPeekX)+.5f,F32(y),18.f,1.f,white%(.72f*mPeek));
        const F32 x=f.mLeft+w*Glide::frame();
        const F32 held=mGrab==Film?1.f:0.f;
        slab(x,F32(y),4.f,44.f,2.f,graphite%(.5f*roll));slab(x,F32(y),2.f,44.f*roll,1.f,needle);
        slab(x,y+20.f*roll,9.f+3.f*held,6.f,3.f,needle%roll);
    }
    keyFace(OpenShots,Glyph::Apps,17);
    const LLRect& save=mBox[Save];
    {
        const F32 cx=F32(save.getCenterX()),k=1.f-.03f*mPush[Save];
        const AurexaProfileDraw::Placed press(cx,F32(y),0.f,k,k,cx,F32(y));
        box(save,24,mix(white,ash,.27f*mHeat[Save]));
        const S32 x=save.mLeft+25;
        dot(x,y,19,graphite);dot(x,y,16,white);dot(x,y,12.f-6.f*mFlash-2.5f*mPush[Save],graphite);
        if(save.getWidth()>80)label("Save shot",x+19,y,save.getWidth()-48,13.f,graphite,true);
    }
}

// A filled outline with soft edges. Corners run counter-clockwise.
void Hud::shape(const LLVector2* at,S32 n,const LLColor4& ink)
{
    std::array<LLVector2,8> out;
    n=llmin(n,S32(out.size()));
    for(S32 i=0;i<n;++i)
    {
        const auto edge=[&](S32 a)
        {
            const LLVector2 d=at[(a+1)%n]-at[a%n];
            const F32 k=1.f/llmax(.001f,std::sqrt(d.mV[VX]*d.mV[VX]+d.mV[VY]*d.mV[VY]));
            return LLVector2(d.mV[VY]*k,-d.mV[VX]*k);
        };
        const LLVector2 a=edge(i+n-1),b=edge(i);
        const F32 k=1.f/llmax(.35f,1.f+a.mV[VX]*b.mV[VX]+a.mV[VY]*b.mV[VY]);
        out[i]=(a+b)*k;
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto v=[&](S32 i,F32 far_,F32 alpha)
    {
        gGL.color4fv((ink%alpha).mV);
        gGL.vertex2f(at[i%n].mV[VX]+out[i%n].mV[VX]*far_,at[i%n].mV[VY]+out[i%n].mV[VY]*far_);
    };
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=1;i+1<n;++i){v(0,-.45f,1.f);v(i,-.45f,1.f);v(i+1,-.45f,1.f);}
    for(S32 i=0;i<n;++i)
    {
        v(i,-.45f,1.f);v(i,.6f,0.f);v(i+1,.6f,0.f);
        v(i,-.45f,1.f);v(i+1,.6f,0.f);v(i+1,-.45f,1.f);
    }
    gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
}
// Two bars and a wedge are the same thing on the way to each other.
void Hud::paintPlay(F32 x,F32 y,F32 size) const
{
    const F32 k=mMotion?SignatureRest::unit(mPlay):mPlaying?1.f:0.f;
    using SignatureRest::blend;
    const auto at=[&](F32 a,F32 b){return LLVector2(x+a*size,y+b*size);};
    if(k<.03f)
    {
        const LLVector2 wedge[]={at(-4.f,-7.f),at(8.f,0.f),at(-4.f,7.f)};
        shape(wedge,3,graphite);
        return;
    }
    const auto piece=[&](F32 l,F32 r,F32 left,F32 right)
    {
        const LLVector2 bar[]={at(l,-left),at(r,-right),at(r,right),at(l,left)};
        shape(bar,4,graphite);
    };
    piece(blend(-4.f,-6.f,k),blend(2.f,-2.f,k),7.f,blend(3.5f,7.f,k));
    piece(blend(2.f,2.f,k),blend(8.f,6.f,k),blend(3.5f,7.f,k),blend(0.f,7.f,k));
}

void Hud::paintDial()
{
    const auto& figure=mBox[Dial];
    const auto& info=mBox[Cycle];
    const S32 x=mInner.mLeft;
    if(!figure.isEmpty())
    {
        const S32 cx=figure.getCenterX(),cy=figure.getCenterY();
        const S32 size=llmin(figure.getWidth(),figure.getHeight());
        const bool ring=size>88;
        const F32 rim=size*.5f-1.f;
        const F32 d=(ring?size*.82f:F32(size))*(value(Size)*.01f)*(.9f+.10f*mPop+.05f*mHeat[Dial]-.03f*mPush[Dial]);
        // The dial around the figure. The lit part runs up to the value and
        // the marks next to it stand out, like those of the ruler below.
        if(ring)
        {
            constexpr S32 marks=72;
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            const F32 sweep=mMotion?SignatureRest::ease((mTurn+.05f)/.7f):1.f;
            for(S32 i=0;i<=marks;++i)
            {
                const F32 u=F32(i)/marks;
                if(u>sweep)break;
                // Open at the foot, from lower left to lower right.
                const F32 a=F_PI*(1.25f-1.5f*u),cs=std::cos(a),sn=std::sin(a);
                const F32 off=(u-mDial)*marks/2.2f,close=std::exp(-off*off);
                const F32 in=rim-(i%6?3.2f:5.6f)-3.4f*close,half=.55f+.45f*close;
                const F32 alpha=llmin(1.f,u<=mDial+.001f?.62f+.38f*close:.17f+.10f*mHeat[Dial]+.5f*close);
                const auto corner=[&](F32 r,F32 side,F32 k)
                {
                    gGL.color4f(1.f,1.f,1.f,alpha*k);
                    gGL.vertex2f(cx+cs*r-sn*side,cy+sn*r+cs*side);
                };
                const F32 core=llmax(0.f,half-.5f),edge=half+.5f;
                const auto strip=[&](F32 p,F32 pk,F32 q,F32 qk)
                {
                    corner(in,p,.75f*pk);corner(rim,p,pk);corner(rim,q,qk);
                    corner(in,p,.75f*pk);corner(rim,q,qk);corner(in,q,.75f*qk);
                };
                strip(-edge,0.f,-core,1.f);strip(-core,1.f,core,1.f);strip(core,1.f,edge,0.f);
            }
            gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);
        }
        const S32 side=llmax(2,2*ll_round(d*.5f));
        const AurexaProfileDraw::Placed scaled(F32(cx),F32(cy),0.f,d/side,d/side);
        // The studio lights turn with the sun, so the metal belongs to this place.
        AeloMono::drawLustre(centered(0,0,side,side),mTime,mDial,mShape,mMotion?.55f*mGleam*std::sin(mLight*DEG_TO_RAD):0.f);
    }
    if(info.isEmpty())return;
    const Param k=param();
    const auto& range=ranges[k];
    const S32 w=info.mRight-x,h=info.getHeight(),mid=info.getCenterY();
    // The number runs to its value like a zoom lens. Its size is chosen for
    // the longest value, so digits never change size on the way.
    const F32 now=std::abs(mCountUp-fraction(k))<.004f?value(k):range.low+(range.high-range.low)*mCountUp;
    const std::string s=number(k,false,now);
    const bool named=*range.unit!=0;
    F32 px=llclamp((h-14)*.68f,18.f,62.f);
    const F32 room=F32(w-8),full=llmax(wide(number(k,false,range.low),px,false),wide(number(k,false,range.high),px,false))+
        (named?5.f+wide(range.unit,llmin(16.f,px*.42f),false):0.f);
    if(full>room)px=llmax(16.f,px*room/full);
    const S32 nameY=mid+llmin(h/2-7,ll_round(px*.56f));
    label(range.title,x,nameY,w-8,12.f,mix(ash,white,mHeat[Cycle]));
    const S32 caret=mTall?x+ll_round(wide(range.title,12.f,false))+12:info.mRight-5;
    stroke("M6 9L12 15L18 9",caret,nameY-ll_round(2.f*mHeat[Cycle]),11,mix(ash,white,mHeat[Cycle]),1.2f);
    const S32 y=mid-llmin(12,h/5);
    label(s,x-2,y,w+20,px,white);
    if(named)label(range.unit,x+ll_round(wide(s,px,false))+3,y-ll_round(px*.23f),40,llmin(16.f,px*.42f),ash);
}

void Hud::paintRuler()
{
    const auto& r=mBox[Ruler];
    if(r.isEmpty())return;
    const S32 y=r.getCenterY(),w=r.getWidth()-10;
    const S32 ticks=llclamp(w/5,20,58);
    const F32 pos=mDial*ticks,held=llmax(mPush[Ruler],mGrab==Dial || mGrab==World?1.f:0.f);
    const F32 sweep=mMotion?SignatureRest::ease((mTurn+.02f)/.6f)*(ticks+8):1000.f;
    for(S32 i=0;i<=ticks;++i)
    {
        const F32 grown=SignatureRest::unit((sweep-i)/8.f);
        if(grown<=0.f)break;
        const F32 distance=std::abs(F32(i)-pos);
        const F32 half=.5f*grown*((i%5==0?15.f:10.f)+(22.f+3.f*held)*std::exp(-.048f*distance*distance));
        // A mark lights up as the thumb goes past, not all at once.
        const F32 lit=SignatureRest::unit(pos-i+.5f),dim=.27f+.14f*mHeat[Ruler];
        notch(r.mLeft+5.f+std::round(F32(i*w)/ticks),F32(y),half,2.f,white%(dim+(1.f-dim)*lit));
    }
    const F32 thumb=r.mLeft+5.f+w*mDial;
    slab(thumb,F32(y),10.f+2.f*held,40.f,5.f,mSurface);
    slab(thumb,F32(y),6.f+2.f*llmax(held,.4f*mHeat[Ruler]),33.f+2.f*held,4.f,white);
}

void Hud::paintMeter(S32 index)
{
    const S32 id=Meter+index;
    const auto& r=mBox[id];
    if(r.isEmpty())return;
    const Param k=meter(index);
    const S32 h=r.getHeight(),w=r.getWidth(),x=r.mLeft;
    const S32 y=r.getCenterY()+llmin(12,h/4);
    const S32 track=r.getCenterY()-llmin(15,h/4);
    glyph(ranges[k].symbol,x+8,y,15,mix(ash,white,mHeat[id]));
    label(ranges[k].title,x+24,y,w-104,12.4f,white);
    label(number(k),r.mRight,y,72,12.4f,white,false,LLFontGL::RIGHT);
    const F32 thumb=x+5.f+(w-10)*llclamp(mRail[index],0.f,1.f);
    const S32 edge=ll_round(thumb);
    const LLColor4 base=mix(mRaised,white,.075f+.05f*mHeat[id]);
    if(k==Blur || k==Vignette)
    {
        for(S32 u=x+1;u<r.mRight-1;u+=5)
            gl_rect_2d(LLRect(u,track+4,u+2,track-4),mix(base,white,SignatureRest::unit((thumb-u)/5.f+.5f)));
    }
    else
    {
        const LLRect rail=centered(r.getCenterX(),track,w,7);
        box(rail,4,base);
        const S32 extent=k==Exposure?rail.mRight:edge;
        box(LLRect(x,rail.mTop,extent,rail.mBottom),4,ash);
        if(k==Exposure)
        {
            box(LLRect(edge,rail.mTop,rail.mRight,rail.mBottom),4,white%.65f);
            for(S32 u=x+2;u<edge;u+=5)
                gl_rect_2d(LLRect(u,track+3,u+1,track-3),graphite%.65f);
        }
    }
    const S32 d=llmin(19,h/2-1);
    slab(thumb,F32(track),13.f+2.f*mPush[id],d+4.f,6.f,mSurface);
    slab(thumb,F32(track),8.f+2.f*mHeat[id]+mPush[id],d+2.f*mPush[id],5.f,white);
}

// Keys side by side share one plate that glides to the chosen one.
void Hud::segments(const LLRect& strip,S32 count,F32 radius) const
{
    const F32 w=F32(strip.getWidth())/count,y=F32(strip.getCenterY()),high=strip.getHeight()-6.f;
    for(S32 i=0;i<count;++i)if(mHeat[Mode+i]>.01f)
        slab(strip.mLeft+(i+.5f)*w,y,w-6.f,high,radius-3.f,white%(.075f*mHeat[Mode+i]));
    const F32 at=llclamp(F32(mTab),-.02f,count-.98f),stretch=llmin(1.f,std::abs(mTab.speed)*.02f);
    slab(strip.mLeft+(at+.5f)*w,y,w-6.f+8.f*stretch*(1.f-std::abs(2.f*at/llmax(1,count-1)-1.f)),high,radius-3.f,white%.165f);
}

// A row on its way in. The drawer is one flat colour, so a veil of that
// colour over the row is a fade, whatever the row is made of.
template<class Draw> void Hud::arriving(S32 order,const LLRect& r,const Draw& paint) const
{
    const F32 k=shown(order);
    if(k>=.999f){paint();return;}
    {
        const AurexaProfileDraw::Placed slide(mTurnSide*24.f*(1.f-k),0.f,0.f);
        paint();
    }
    LLRect veil=r;veil.stretch(26,2);
    gl_rect_2d(veil,mSurface%(1.f-k));
}

void Hud::paintInstrument()
{
    // The figure turns into the next one, so it is the only thing that stays.
    paintDial();paintRuler();
    if(!mBox[Mode].isEmpty())
    {
        LLRect strip=mBox[Mode];strip.mRight=mBox[Mode+2].mRight;
        arriving(1,strip,[&]
        {
            box(strip,21,mBase);
            segments(strip,3,21.f);
            const S32 active=choice();
            for(S32 i=0;i<3;++i)
                center(mTips[Mode+i],mBox[Mode+i],mPane<275?11.f:12.f,white,i==active);
        });
    }
    arriving(2,mBox[Meter],[&]{paintMeter(0);});
    if(mPage!=Prefs)arriving(3,mBox[Meter+1],[&]{paintMeter(1);});
    const S32 line=mBox[Option].mTop+3;
    gl_rect_2d(LLRect(mInner.mLeft,line,mInner.mRight,line-1),white%.08f);
    arriving(4,mBox[Option],[&]
    {
        if(mPage==Camera)toggle(Option,Glyph::Apps,mTips[Option],mFlip[0]);
        if(mPage==Light)pill(Option,"Original light");
        if(mPage==Sound)toggle(Option,Glyph::Speaker,mTips[Option],mFlip[0]);
        if(mPage==Prefs)toggle(Option,Glyph::Play,mTips[Option],mFlip[0]);
    });
    if(!mBox[Option+1].isEmpty())arriving(5,mBox[Option+1],[&]
    {
        if(mPage==Sound)pill(Option+1,"Test click");
        if(mPage==Prefs)toggle(Option+1,Glyph::Image,mTips[Option+1],mFlip[1]);
    });
}

void Hud::paintShot(S32 i,const LLRect& dest)
{
    const S32 y=dest.getCenterY(),x=dest.mLeft;
    const bool active=i==Glide::selected();
    box(dest,14,mix(mSurface,white,(active?.10f:.025f)+.08f*mHeat[Row+i]));
    if(i>0)
    {
        const LLRect& up=mBox[Earlier+i];
        dot(up.getCenterX(),y,27,white%(.08f*mHeat[Earlier+i]));
        stroke("M12 20V4M5 11L12 4L19 11",up.getCenterX(),y,15,mix(ash,white,mHeat[Earlier+i]),1.3f);
    }
    keyFace(DeleteShot+i,Glyph::Close,14);
    // A narrow drawer keeps the lens and leaves the exposure to the page itself.
    const std::string name=llformat("Shot %02d",i+1),lens=llformat("%.0fmm",Glide::shot(i,"lens"));
    const std::string both=lens+llformat("  %+.1f EV",Glide::shot(i,"ev"));
    const auto facts=[&](S32 space) -> const std::string& {return wide(both,10.8f,false)<=space?both:lens;};
    if(dest.getHeight()>=110)
    {
        // The whole frame, with its name and lens on one line below.
        const S32 across=llmin(dest.getWidth()-12,(dest.getHeight()-36)*16/9),high=across*9/16;
        const LLRect frame=centered(dest.getCenterX(),dest.mTop-6-high/2,across,high);
        if(active){LLRect rim=frame;rim.stretch(2);box(rim,11.f,white);}
        mini(F32(i)/llmax(1,Glide::count()-1),frame,1.f,i,9.f);
        const S32 foot=(frame.mBottom+dest.mBottom)/2;
        const S32 space=dest.getWidth()-32-llceil(wide(name,12.8f,true));
        label(name,dest.mLeft+11,foot,80,12.8f,white,true);
        label(facts(space),dest.mRight-11,foot,space,10.8f,ash,false,LLFontGL::RIGHT);
        return;
    }
    const S32 h=llmin(42,dest.getHeight()-10),w=llmin(57,h*3/2);
    const LLRect thumb=centered(x+w/2+8,y,w,h);
    if(active){LLRect rim=thumb;rim.stretch(2);box(rim,8,white);}
    mini(F32(i)/llmax(1,Glide::count()-1),thumb,1.f,i,6.f);
    const S32 l=thumb.mRight+10,space=dest.mRight-l-4;
    const bool two=dest.getHeight()>=37;
    label(name,l,y+(two?9:0),space,12.8f,white,true);
    if(two)label(facts(space),l,y-10,space,10.8f,ash);
}

// A message on as many lines as it needs. The last one allowed takes the rest.
std::vector<std::string> Hud::wrap(const std::string& words,F32 px,S32 room,S32 most)
{
    std::vector<std::string> lines;
    F32 scale=1.f;
    const auto* font=face(px,false,scale);
    LLWString rest=utf8str_to_wstring(words);
    while(!rest.empty())
    {
        S32 n=S32(rest.size());
        if(font && S32(lines.size())+1<most)
            n=llclamp(font->maxDrawableChars(rest.c_str(),room/scale,n,LLFontGL::WORD_BOUNDARY_IF_POSSIBLE),1,n);
        std::string line=wstring_to_utf8str(rest.substr(0,n));
        LLStringUtil::trim(line);
        if(!line.empty())lines.push_back(std::move(line));
        rest.erase(0,n);
    }
    return lines;
}

// Reads the newest lines again only when something about them may have changed.
void Hud::listen()
{
    const auto* nearby=LLFloaterReg::findTypedInstance<LLFloaterIMNearbyChat>("nearby_chat");
    const bool hidden=AurexaRLV::blocked("shownames") || AurexaRLV::blocked("recvchat") || AurexaRLV::blocked("showloc");
    const S32 w=mInner.getWidth();
    const std::size_t heard=nearby?nearby->getMessageArchive().size():0;
    if(heard==mHeard && w==mBubbleRoom && hidden==mHushed && mNow<mListen)return;
    const Bubble last=mBubbles.empty()?Bubble():std::move(mBubbles.front());
    const bool first=mBubbleRoom!=w || hidden!=mHushed || mListen==0.;
    mHeard=heard;mBubbleRoom=w;mHushed=hidden;mListen=mNow+.5;
    mBubbles.clear();mTalk=0;
    if(!nearby || hidden)return;
    const auto& history=nearby->getMessageArchive();
    S32 back=200;
    for(auto it=history.rbegin();it!=history.rend() && back-->0;++it)
    {
        if(it->mMuted || it->mSourceType==CHAT_SOURCE_SYSTEM || it->mText.empty() ||
            (it->mFromID.notNull() && LLMuteList::getInstance()->isMuted(it->mFromID)))continue;
        std::string text=AeloChatHeads::previewLine(AeloLinkText::readable(it->mText),140);
        if(!mBubbles.empty())
        {
            auto& next=mBubbles.back();
            if(next.who==it->mFromID && next.name==it->mFromName && next.text==text){++next.times;continue;}
            if(mBubbles.size()==24)break;
        }
        Bubble line;
        line.who=it->mFromID;line.name=it->mFromName;line.text=std::move(text);
        line.mine=it->mFromID==gAgentID;
        line.mark=llformat("%.3f ",it->mTime)+it->mText;
        mBubbles.push_back(std::move(line));
    }
    for(std::size_t i=0;i<mBubbles.size();++i)
    {
        auto& line=mBubbles[i];
        line.first=i+1==mBubbles.size() || mBubbles[i+1].who!=line.who || mBubbles[i+1].name!=line.name;
        line.lines=wrap(line.text,12.3f,w-44-(line.times>1?24:0),4);
        F32 most=0.f;
        for(const auto& part:line.lines)most=llmax(most,wide(part,12.3f,false));
        line.width=llmin(w-22-(line.times>1?24:0),llceil(most)+23);
        line.height=S32(line.lines.size())*16+12;
        mTalk+=line.height+line.gap();
    }
    // Only a line that came in while the page was open moves the others.
    if(first || mBubbles.empty() || last.mark.empty() || mBubbles.front().mark==last.mark)return;
    const auto& line=mBubbles.front();
    const S32 grew=line.height+line.gap();
    if(line.times>1 && line.who==last.who && line.text==last.text)mBeat=mMotion?1.f:0.f;
    else if(mOffset>0){mOffset+=grew;mScroll.at+=grew;} // Whoever reads back keeps their place.
    else if(mMotion){mRise.at=1.f;mRise.speed=0.f;mRise.placed=true;mGrew=F32(grew);}
}

void Hud::paintChat()
{
    const S32 x=mInner.mLeft,r=mInner.mRight,w=r-x;
    const LLRect strip(x,mBox[Mode].mTop,r,mBox[Mode].mBottom);
    box(strip,16,mBase);
    segments(strip,2,16.f);
    for(S32 i=0;i<2;++i)
    {
        const bool selected=(i==0)==mLocal;
        center(mTips[Mode+i],mBox[Mode+i],11.8f,selected?white:mix(ash,white,mHeat[Mode+i]),selected);
    }
    if(!mLocal)return;
    LLRect field=mBox[Action];field.mLeft=x;
    const S32 top=strip.mBottom-7,foot=field.mTop+8;
    {
        LLLocalClipRect clip(LLRect(x-4,top,r+4,foot-4));
        // A new line pushes the others up and fades in below them.
        const F32 rise=llclamp(F32(mRise),0.f,1.f),down=F32(mScroll)+mGrew*rise;
        const AurexaProfileDraw::Placed roll(0.f,-down,0.f);
        S32 y=foot;
        for(std::size_t i=0;i<mBubbles.size() && y-down<top;++i)
        {
            const auto& line=mBubbles[i];
            const S32 l=line.mine?r-line.width:x,high=y+line.height;
            const bool named=line.first && !line.mine;
            const LLRect b(l,high,l+line.width,y),all(x,high+(named?17:0),r,y);
            y=high+line.gap();
            if(all.mTop-down<foot-4)continue;
            arriving(S32(i),all,[&]
            {
                box(b,13,line.mine?white:mix(mSurface,white,.105f));
                const auto ink=line.mine?graphite:white;
                for(std::size_t k=0;k<line.lines.size();++k)
                    label(line.lines[k],b.mLeft+11,high-14-16*S32(k),line.width-20,12.3f,ink);
                // One name for everything somebody says in a row.
                if(named)label(line.name,x+2,high+9,w-6,10.8f,ash,true);
                if(line.times>1)
                {
                    // Said again is the same line, counted.
                    const std::string count=llformat("×%d",line.times);
                    const F32 beat=i?0.f:mBeat;
                    label(count,line.mine?b.mLeft-7:b.mRight+7,b.getCenterY(),30,11.f+2.5f*beat,mix(ash,white,beat),true,
                          line.mine?LLFontGL::RIGHT:LLFontGL::LEFT);
                }
                if(!i && rise>.01f)gl_rect_2d(LLRect(x-1,all.mTop+1,r+1,b.mBottom-1),mSurface%rise);
            });
        }
    }
    // There is more above, or below for whoever went back.
    const F32 above=SignatureRest::unit((mMax-F32(mScroll))/12.f),below=SignatureRest::unit(F32(mScroll)/12.f);
    if(above>.01f)fade(LLRect(x-4,top,r+4,top-16),mSurface%above,mSurface%0.f);
    if(below>.01f)fade(LLRect(x-4,foot+12,r+4,foot-4),mSurface%0.f,mSurface%below);
    if(mBubbles.empty())label(mHushed?"Chat preview hidden":"No recent messages",mInner.getCenterX(),mInner.getCenterY(),
                              w-12,12.f,ash%shown(0),false,LLFontGL::HCENTER);
    box(field,23,mSay->hasFocus()?ash:mix(mRaised,white,.06f*mHeat[Action]));field.stretch(-1);box(field,22,mBase);
    const S32 cx=mBox[Action].getCenterX(),cy=field.getCenterY();
    const bool ready=!mSay->getText().empty();
    dot(cx,cy,30.f-2.f*mPush[Action],ready?mix(white,ash,.27f*mHeat[Action]):white%(.1f*mHeat[Action]));
    stroke("M5 19L19 5M6 5H19V18",cx,cy,16.f-2.f*mPush[Action],ready?graphite:white,1.5f);
    if(mSay->getVisible())drawChild(mSay);
}

// Draws the visible rows, and the ones still leaving while the list rolls.
template<class Draw> void Hud::rolling(S32 count,const Draw& row) const
{
    if(mRowStep<1 || mRowBox.isEmpty())return;
    const F32 roll=mRoll;
    const bool moving=std::abs(roll)>=.01f;
    const S32 rows=(mAxis+mRowSide-1)/mRowSide,spare=moving?mRowSide*(1+S32(std::abs(roll))):0;
    LLLocalClipRect clip(LLRect(mInner.mLeft-3,mRowBox.mTop+(moving?1:4),mInner.mRight+3,
                                mRowBox.mBottom-(rows-1)*mRowStep-(moving?1:4)));
    const AurexaProfileDraw::Placed up(0.f,roll*mRowStep,0.f);
    for(S32 i=-spare;i<mAxis+spare;++i)
    {
        const S32 index=mPageStart+i;
        if(index<0 || index>=count)continue;
        const bool here=i>=0 && i<mAxis;
        const S32 line=i>=0?i/mRowSide:-((mRowSide-1-i)/mRowSide),side=i-line*mRowSide;
        LLRect r=mRowBox;
        r.translate(side*(mRowBox.getWidth()+8),-line*mRowStep);
        row(index,here?mBox[Row+i]:r,here?i:-1);
    }
}

void Hud::paintLooks()
{
    rolling(S32(mItems.size()),[&](S32 index,LLRect card,S32 i)
    {
        const auto& entry=mItems[index];
        const auto& image=mCovers[index];
        const bool selected=mLook==entry.id;
        const F32 hot=i<0?0.f:mHeat[Row+i],star=i<0?0.f:mHeat[Earlier+i],down=i<0?0.f:mPush[Row+i];
        const F32 mx=F32(card.getCenterX()),my=F32(card.getCenterY()),k=1.f-.02f*down;
        const AurexaProfileDraw::Placed press(mx,my,0.f,k,k,mx,my);
        box(card,17,selected?white:mix(mRaised,white,.10f+.24f*hot));
        card.stretch(-1);
        rounded(card,16,mix(mRaised,white,.07f*hot),mix(mSurface,mRaised,.40f));
        const S32 side=llmin(card.getWidth()-16,card.getHeight()-32);
        const S32 cx=card.getCenterX(),cy=card.getCenterY()+8;
        if(image && image->hasGLTexture() && image->getWidth()>0 && image->getHeight()>0 && side>=26)
        {
            // The picture comes closer inside its own frame.
            auto uv=AurexaProfileDraw::cover(image->getWidth(),image->getHeight(),side,side);
            const F32 in=.035f*hot,across=uv.getWidth()*in,high=uv.getHeight()*in;
            uv=LLRectf(uv.mLeft+across,uv.mTop-high,uv.mRight-across,uv.mBottom+high);
            rounded(centered(cx,cy,side,side),12,white,white,image.get(),uv);
        }
        else glyph(Glyph::Outfit,cx,cy,llclamp(side-9,18,42)+2.f*hot,mix(ash,white,hot));
        const S32 fx=card.mLeft+14,fy=card.mTop-13;
        dot(fx,fy,23,graphite%(.56f+.35f*star));
        glyph(Glyph::Star,fx,fy,14.f+2.f*star,entry.icon==Glyph::Star?white:mix(ash%.52f,white,star));
        if(entry.detail=="Wearing")
        {
            dot(card.mRight-15,fy,20,white);
            stroke("M4 12L10 18L20 6",card.mRight-15,fy,14,graphite,1.6f);
        }
        label(entry.name,cx,card.mBottom+14,card.getWidth()-10,11.8f,white,selected,LLFontGL::HCENTER);
        if(i>=0 && shown(i)<.999f)
        {
            card.stretch(2);
            rounded(card,18,mSurface%(1.f-shown(i)),mSurface%(1.f-shown(i)));
        }
    });
    keyFace(Prev,Glyph::Back,16,true);keyFace(Next,Glyph::Forward,16,true);
    pill(Action,mTips[Action],mLook.notNull());
}

void Hud::paintBrowser()
{
    if(mPage==Chat){paintChat();if(mLocal)return;}
    if(mPage==Outfits && !mBox[Earlier].isEmpty()){paintLooks();return;}
    if(mPage==Tools)
    {
        for(S32 i=0;i<12;++i)
        {
            const LLRect& r=mBox[Row+i];
            if(r.isEmpty())continue;
            const F32 hover=mHeat[Row+i],down=mPush[Row+i],show=shown(i);
            const F32 cx=F32(r.getCenterX()),cy=F32(r.getCenterY()),k=(.92f+.08f*show)*(1.f-.03f*down);
            const AurexaProfileDraw::Placed grow(cx,cy,0.f,k,k,cx,cy);
            const bool both=r.getHeight()>=46;
            const S32 y=r.getCenterY();
            box(r,16,white%((.033f+.1f*hover+.04f*down)*show));
            if(both)glyph(symbols[i],r.getCenterX(),y+12,21.f+2.f*hover,white%show);
            label(titles[i],r.getCenterX(),y-(both?13:0),r.getWidth()-4,mPane<275?10.6f:12.3f,white%show,false,LLFontGL::HCENTER);
        }
        pill(Action,mTips[Action]);pill(Full,mTips[Full],true);return;
    }
    const S32 count=mPage==Shots?Glide::count():S32(mItems.size());
    if(mPage==Shots)for(S32 i=0;i<mAxis && i<count;++i)
    {
        LLRect line=mBox[Row+i];line.mRight=mInner.mRight;
        const AurexaProfileDraw::Placed swap(0.f,-mShift[i]*mRowStep,0.f);
        arriving(i,line,[&]{paintShot(i,mBox[Row+i]);});
    }
    else rolling(count,[&](S32 idx,const LLRect& r,S32 i)
    {
        const auto& item=mItems[idx];
        const S32 x=r.mLeft,y=r.getCenterY();
        const F32 hover=i<0?0.f:mHeat[Row+i],down=i<0?0.f:mPush[Row+i];
        const bool confirmItem=mConfirm>=0 && mConfirmUntil>mNow && mConfirmID.notNull() && mConfirmID==item.asset;
        arriving(llmax(i,0),r,[&]
        {
            box(r,15,white%(.03f+.075f*hover+.04f*down+(confirmItem?.09f:0.f)));
            const auto& picture=mCovers[idx];
            if(picture && picture->hasGLTexture() && picture->getWidth()>0 && picture->getHeight()>0)
                rounded(centered(x+25,y,34,34),8,white,white,picture.get(),AurexaProfileDraw::cover(picture->getWidth(),picture->getHeight(),34,34));
            else glyph(item.icon,x+23,y,19.f+1.5f*hover,white);
            const S32 l=x+48,room=r.getWidth()-82;
            label(item.name,l,y+9,room,13.f,white,true);
            label(confirmItem?"Press again to confirm":item.detail,l,y-10,room,11.4f,confirmItem?white:ash);
            // The mark leans the way a press will take you.
            const S32 lean=ll_round(2.f*hover);
            if(mPage==Chat || mPage==People)glyph(Glyph::Chat,r.mRight-17,y,16.f+1.5f*hover,mix(ash,white,hover));
            else stroke("M6 18L18 6M6 6H18V18",r.mRight-17+lean,y+lean,14,mix(ash,white,hover),1.3f);
        });
    });
    if(!count)
    {
        const char* empty=mPage==People?"No friends online":mPage==Chat?"No open conversations":
            mPage==Outfits?"No saved looks to show":mPage==Places?"No landmarks to show":"Save a shot to begin";
        label(empty,mInner.getCenterX(),mInner.getCenterY(),mInner.getWidth()-10,13.f,ash%shown(0),false,LLFontGL::HCENTER);
    }
    if(mPage==Shots)
    {
        const S32 y=mBox[Prev].getCenterY();
        if(mInner.getHeight()>=200)
        {
            label("Glide time",mInner.mLeft+4,y,90,12.f,white);
            label(number(Speed),mBox[Prev].mLeft-7,y,49,12.f,white,false,LLFontGL::RIGHT);
        }
        for(S32 id:{Prev,Next})
        {
            const S32 x=mBox[id].getCenterX();
            dot(x,y,33.f-3.f*mPush[id],mix(mRaised,white,.13f*mHeat[id]));
            box(centered(x,y,12,2),1,white);
            if(id==Next)box(centered(x,y,2,12),1,white);
        }
    }
    else if(!mBox[Prev].isEmpty() || !mBox[Next].isEmpty())
    {
        label(llformat("%d–%d of %d",mPageStart+1,llmin(mPageStart+mAxis,count),count),
              mInner.mLeft+5,mBox[Action].mTop+27,mInner.getWidth()-85,12.f,ash);
        keyFace(Prev,Glyph::Back,16,true);keyFace(Next,Glyph::Forward,16,true);
    }
    if(mPage==Shots && mInner.getHeight()<200)pill(Action,mPlaying?"Pause":"Glide",true);
    else pill(Action,mTips[Action],mPage==Shots);
}

void Hud::paintDrawer()
{
    if(mDrawer.isEmpty())return;
    plate(mDrawer,24.f,mSurface);
    const S32 x=mInner.mLeft+(mBox[Back].isEmpty()?0:28);
    const bool camera=mPage==Camera && !mBox[Action].isEmpty();
    const S32 right=(camera?mBox[Action]:mBox[Undo].isEmpty()?mBox[Close]:mBox[Undo]).mLeft;
    const S32 y=mBox[Close].getCenterY();
    const bool nearby=mPage==Chat && mLocal;
    const std::string title=nearby?"Nearby chat":titles[mPage];
    F32 size=nearby?26.f:30.f;
    const F32 full=wide(title,size,false);
    if(full>right-x-6)size=llmax(16.f,size*(right-x-6)/full);
    {
        const LLRect line(mInner.mLeft-3,y+22,right-2,y-22);
        LLLocalClipRect clip(line);
        arriving(0,line,[&]{label(title,x,y,right-x,size,white);});
    }
    keyFace(Back,Glyph::Back,16);keyFace(Close,Glyph::Close,15,true);
    if(!mBox[Undo].isEmpty())
    {
        const S32 u=mBox[Undo].getCenterX();
        dot(u,y,33.f-3.f*mPush[Undo],white%(.045f+.1f*mHeat[Undo]+.05f*mPush[Undo]));
        // A press winds the arrow back.
        const AurexaProfileDraw::Placed wind(F32(u),F32(y),70.f*mPush[Undo]);
        stroke("M10 4L4 10L10 16M4 10H14C22 10 22 20 14 20H10",0,0,15,mix(ash,white,mHeat[Undo]),1.5f);
    }
    if(camera)
    {
        // Out of the page and into the camera itself.
        const S32 u=mBox[Action].getCenterX();
        dot(u,y,33.f-3.f*mPush[Action],white%(.045f+.1f*mHeat[Action]+.05f*mPush[Action]));
        glyph(Glyph::Image,u,y,16.f+mHeat[Action]-2.f*mPush[Action],mix(ash,white,mHeat[Action]));
    }
    {
        LLRect room=mInner;room.stretch(4,0);
        LLLocalClipRect clip(room);
        if(instrument(mPage))paintInstrument();else paintBrowser();
    }
    const LLRect& r=mBox[Nearby];
    const S32 mid=r.getCenterY();
    const F32 hot=mHeat[Nearby];
    plate(r,26.f,mix(mSurface,white,.05f*hot+.03f*mPush[Nearby]),hot);
    glyph(Glyph::Chat,r.mLeft+26,mid,16.f+hot,mix(ash,white,hot));
    label(mTips[Nearby],r.mLeft+46,mid,r.getWidth()-98,12.5f,white);
    dot(r.mRight-26,mid,32,mix(white%.065f,white,hot));
    stroke("M5 19L19 5M6 5H19V18",r.mRight-26+ll_round(hot),mid+ll_round(hot),16,mix(white,graphite,hot),1.6f);
}
void Hud::draw()
{
    if(mW<1 || mH<1)return;
    paintDusk();
    if(mGone<1.f){paintIris();paintFrame();paintHeader();}
    paintGuides();
    paintSign();
    if(mGone<1.f){paintBar();paintKeep();paintDrawer();paintPeek();}
    paintToast();
    paintNote();
    paintFocus();
}
