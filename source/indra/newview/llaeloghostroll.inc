// SPDX-License-Identifier: LGPL-2.1-only
// My Roll: six spirits on film, your last photos, your echoes and the settings
// of GHOSTLIGHT, in a brass frame that hangs from two ropes. Pictures stay on
// this computer and only for as long as you are here.

const LLColor4 night=rgb(0x061328),glassy=rgb(0x287890);

// ---------------------------------------------------------------- taking them
void Hud::expose()
{
    if(!mExposure.on)return;
    if(!gViewerWindow || !isInVisibleChain() || !mFocused || mOwner!=gAgentID || mLogin!=gAgent.getSessionID() || !gAgent.getRegion() ||
       restricted() || AeloPhoto::cameraMode() || AeloHudPack::active() || LLRender::sNsightDebugSupport)return;
    const Exposure e=mExposure;
    mExposure=Exposure();
    if(shutter.get()==this)shutter=LLHandle<LLView>();
    S32 sx=0,sy=0,tx=0,ty=0;
    localPointToScreen(ll_round(e.x*mK),mH-ll_round((e.y+e.h)*mK),&sx,&sy);
    localPointToScreen(ll_round((e.x+e.w)*mK),mH-ll_round(e.y*mK),&tx,&ty);
    const F32 kx=F32(gViewerWindow->getWindowWidthRaw())/llmax(1,gViewerWindow->getWindowWidthScaled()),ky=F32(gViewerWindow->getWindowHeightRaw())/llmax(1,gViewerWindow->getWindowHeightScaled());
    const auto view=gViewerWindow->getWorldViewRectRaw();
    const S32 left=llclamp(ll_round(sx*kx),view.mLeft,view.mRight),right=llclamp(ll_round(tx*kx),view.mLeft,view.mRight);
    const S32 low=llclamp(ll_round(sy*ky),view.mBottom,view.mTop),top=llclamp(ll_round(ty*ky),view.mBottom,view.mTop);
    const S32 w=right-left,h=top-low;
    if(w<48 || h<48 || w>8192 || h>8192){hint("Photo unavailable");return;}
    LLPointer<LLImageRaw> pixels=new LLImageRaw(U16(w),U16(h),3);
    if(pixels->isBufferInvalid()){hint("Photo unavailable");return;}
    gGL.flush();
    // Read into our own tightly packed memory, then restore every setting.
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
    glReadPixels(left,low,w,h,GL_RGB,GL_UNSIGNED_BYTE,pixels->getData());
    glPixelStorei(GL_PACK_ALIGNMENT,alignment);
    glPixelStorei(GL_PACK_SKIP_ROWS,skipY);
    glPixelStorei(GL_PACK_SKIP_PIXELS,skipX);
    glPixelStorei(GL_PACK_ROW_LENGTH,stride);
    glBindBuffer(GL_PIXEL_PACK_BUFFER,static_cast<GLuint>(buffer));

    pixels->expandToPowerOfTwo(1024,true);
    if(pixels->isBufferInvalid()){hint("Photo unavailable");return;}
    if(setting("AeloGhostlightGrain"))
    {
        // Old film: a little grain, and no black that is quite black.
        U8* p=pixels->getData();
        const S32 count=pixels->getWidth()*pixels->getHeight(),each=pixels->getComponents();
        U32 r=0x2545F491u^U32(mT*1000.f);
        for(S32 i=0;i<count;++i,p+=each)
        {
            r^=r<<13;r^=r>>17;r^=r<<5;
            const S32 n=S32(r&31)-15;
            for(S32 c=0;c<llmin(each,3);++c)p[c]=U8(llclamp(S32(p[c])+n+(c==0?5:c==1?3:0),0,255));
        }
    }
    auto image=LLViewerTextureManager::getLocalTexture(pixels.get(),false);
    if(image.isNull() || !image->hasGLTexture()){hint("Photo unavailable");return;}
    image->setAddressMode(LLTexUnit::TAM_CLAMP);
    image->setFilteringOption(LLTexUnit::TFO_BILINEAR);
    const F32 aspect=F32(w)/h;

    // The light goes off after the picture has been taken.
    mFlash=1.15f;mFlashX=e.x+.5f*e.w;mFlashY=e.format!=None?.36f*high():e.y+.5f*e.h;
    Flight f;
    f.image=image;f.spirit=e.spirit;f.aspect=aspect;f.x0=mFlashX;f.y0=mFlashY;
    f.x=llclamp(mFlashX+150.f,llmin(200.f,.5f*wide()),llmax(.5f*wide(),wide()-218.f));f.y=llclamp(mFlashY-40.f,llmin(200.f,.4f*high()),llmax(.4f*high(),high()-318.f));
    mLater.in(mClock,.3f,[this]{sound("print");});
    if(e.spirit!=None)
    {
        const S32 i=e.spirit;
        auto& s=mSpirit[i];
        f.name=performers[i];
        mFlight.push_back(f);
        if(s.found){mLater.in(mClock,.4f,[this,i]{sound("hee",i%2);});return;}
        s.found=true;
        gSavedSettings.setS32("AeloGhostlightFound",gSavedSettings.getS32("AeloGhostlightFound")|1<<i);
        mGhost[Wisp].happy=mT+2.f;
        mLater.in(mClock,.45f,[this]{sound("found");});
        mLater.in(mClock,.95f,[this]{sound("hee");smile(1.4f);tug(1.f,4.f);});
        const S32 n=found();
        hint(std::string(performers[i])+llformat(" joins the company · %d of 6",n),4.f);
        if(n==6)mLater.in(mClock,3.2f,[this]{opening();});
        return;
    }
    f.name=e.format!=None?std::string("Frame Shot"):shortened(mNews.place.empty()?std::string("Nobody there"):mNews.place,15.f,150.f);
    mFlight.push_back(f);
    addFilm(image,e,aspect);
    if(e.format==None)
    {
        mLater.in(mClock,.35f,[this]{sound("eek");});
        if(!mQuiet++ && found()<6 && !mShow)hint("Nobody there. Look for two small eyes, or a shadow without a person.",5.f);
    }
}
void Hud::addFilm(LLPointer<LLViewerTexture> image,const Exposure& e,F32 aspect)
{
    if(S32(mRoll.size())>=FILMS)mRoll.erase(mRoll.begin());
    Film f;
    f.image=image;f.time=mNews.clock;f.format=e.format;f.aspect=aspect;
    f.x=e.x/wide();f.y=e.y/high();f.w=e.w/wide();f.h=e.h/high();
    f.camera=gAgentCamera.getCameraPositionGlobal();f.focus=gAgentCamera.getFocusGlobal();
    f.region=gAgent.getRegion()->getRegionID();
    mRoll.push_back(f);
    mSelected=S32(mRoll.size())-1;
}

// ---------------------------------------------------------------- looking at them
// Where it was taken when you still stand there, otherwise large in the middle.
Hud::Area Hud::spread(const Film& f) const
{
    if(gAgent.getRegion() && gAgent.getRegion()->getRegionID()==f.region && (gAgentCamera.getCameraPositionGlobal()-f.camera).length()<1.5)
        return {f.x*wide(),f.y*high(),f.w*wide(),f.h*high()};
    F32 h=.74f*high(),w=h*f.aspect;
    if(w>.86f*wide()){w=.86f*wide();h=w/f.aspect;}
    return {.5f*(wide()-w),.46f*high()-.5f*h,w,h};
}
void Hud::look(S32 view)
{
    if(!selected() || restricted())return;
    if(mBusy)finish();
    show(false,mPage);
    if(view==Matched)
    {
        if(selected()->format!=None)mFormat=selected()->format;
        frameShot(true);
        if(mFraming){mView=Matched;hint("Line up the old picture with the world, then take the new one",5.f);}
        return;
    }
    if(view==Revealed)
    {
        mView=Revealed;
        if(!mCarry)lift();
        if(!mCarry){mView=Plainly;return;}
        hint("Your photo is in the light of the lantern · Right-click to put it back",5.f);
        return;
    }
    mView=Compared;sound("cloth",1);hint("Then on the left, now on the right · Click when you are done",5.f);
}
void Hud::endLook()
{
    if(mView==Plainly)return;
    const S32 was=mView;
    mView=Plainly;mUntil=mNow;
    if(was==Revealed && mCarry)putBack();
    if(was==Compared)sound("cloth",2);
}
void Hud::drawLook()
{
    const Film* f=selected();
    if(mView==Plainly || !f || f->image.isNull())return;
    const Area r=spread(*f);
    if(mView==Revealed)
    {
        // Only where the lantern shines.
        const Spot at=lampAt();
        const F32 radius=.96f*mGo[Reach].x,seen=unit(mGo[Dark].x);
        if(radius<8.f || !f->image->hasGLTexture())return;
        gGL.flush();
        gGL.getTexUnit(0)->bind(f->image.get());
        constexpr S32 RAYS=48,RINGS=12;
        const auto knot=[&](S32 i,S32 j)
        {
            const F32 a=F_TWO_PI*i/RAYS,d=radius*j/RINGS,x=at.x+d*std::cos(a),y=at.y+d*std::sin(a);
            const F32 u=(x-r.x)/r.w,v=(y-r.y)/r.h,edge=llmin(llmin(u,1.f-u)*r.w,llmin(v,1.f-v)*r.h);
            const Spot p=mPen.at(x,y);
            gGL.color4f(1.f,1.f,1.f,seen*unit(.5f+edge/16.f)*(1.f-ramp(.66f,1.f,F32(j)/RINGS)));
            gGL.texCoord2f(unit(u),1.f-unit(v));gGL.vertex2f(p.x,p.y);
        };
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<RINGS;++j)for(S32 i=0;i<RAYS;++i){knot(i,j);knot(i+1,j);knot(i+1,j+1);knot(i,j);knot(i+1,j+1);knot(i,j+1);}
        gGL.end();gGL.flush();
        mPen.again();
        return;
    }
    if(mView==Compared)
    {
        const F32 x=llclamp(mPX,r.x+2.f,r.x+r.w-2.f),part=(x-r.x)/r.w;
        texture(f->image,0.f,0.f,part,1.f,r.x,r.y,x-r.x,r.h,1.f);
        mPen.wash(x,r.y,14.f,r.h,LLColor4::black%.35f,LLColor4::black%0.f,true);
        rope(x,r.y+r.h,r.y,6.f);
        mPen.img(Art::Dial,x-23.f,r.y+.5f*r.h-23.f,46.f,46.f);
        for(const F32 s:{-1.f,1.f})mPen.stroke(3,[&](S32 i){return Spot{x+s*(i==1?11.f:6.f),r.y+.5f*r.h+(i-1)*5.f};},2.f,cream,false);
        label("Then",llmax(r.x+44.f,x-60.f),r.y+26.f,16.f,cream);label("Now",llmin(r.x+r.w-44.f,x+60.f),r.y+26.f,16.f,mint);
        mPen.stroke(4,[&](S32 i){return Spot{i==0 || i==3?r.x:r.x+r.w,i<2?r.y:r.y+r.h};},2.f,gold,true);
    }
}

// ---------------------------------------------------------------- Frame Shot: the curtain makes the frame
void Hud::drawFrame()
{
    const F32 c=unit(mGo[Frame].x);
    if(c<.004f)return;
    const F32 shape=aspectOf(mFormat);
    if(shape>0.f)
    {
        const Area f=framing(shape);
        const F32 sway=llclamp(-14.f*mGo[Frame].v,-26.f,26.f);
        const auto side=[&](bool right)
        {
            Hold hold(mPen);
            if(right){mPen.translate(wide(),0.f);mPen.scale(-1.f,1.f);}
            const F32 w=f.x+2.f,at=-(1.f-c)*(w+60.f);
            mPen.wash(at+w-2.f,-10.f,26.f,high()+20.f,LLColor4::black%.45f,LLColor4::black%0.f,true);
            mPen.bend(Art::Cloth,1,14,LLColor4::white,[&](F32 u,F32 v){return Spot{at-90.f+(w+90.f+sway*v*v)*u,-6.f+(high()+16.f)*v};});
        };
        side(false);side(true);
        // Below and above, so the picture has a floor and a border.
        const F32 low=high()-f.y-f.h,drop=(1.f-c)*(low+30.f);
        const S32 folds=llclamp(ll_round((f.w+2.f)/300.f),1,12);
        const F32 fold=(f.w+2.f)/folds,share=llclamp(fold/300.f,.4f,1.f);
        for(S32 i=0;i<folds;++i)mPen.part(Art::Cloth,.02f,.62f,.96f*share,.96f*share*(low+6.f)/fold*.36f,f.x-1.f+fold*i,f.y+f.h+drop,fold+.6f,low+6.f,1.f,LLColor4(.82f,.82f,.86f,1.f));
        mPen.wash(f.x,f.y+f.h-16.f+drop,f.w,16.f,LLColor4::black%0.f,LLColor4::black%.35f);
        for(S32 i=0;i<folds;++i)mPen.part(Art::Cloth,.02f,.02f,.96f*share,.96f*share*(f.y+6.f)/fold*.36f,f.x-1.f+fold*i,-6.f-(1.f-c)*(f.y+30.f),fold+.6f,f.y+6.f,1.f,LLColor4(.74f,.74f,.80f,1.f));
        // Its fringe ends where the picture begins.
        const F32 hangs=llmax(120.f,(wide()+20.f)*Art::Valance.h/Art::Valance.w);
        valance(llmin(-6.f,f.y+4.f-hangs)-hangs*(1.f-unit(1.4f*c)));
        const F32 seen=ramp(.82f,1.f,c);
        for(const F32 more:{0.f,5.f})
            mPen.stroke(4,[&](S32 i){return Spot{i==0 || i==3?f.x-more:f.x+f.w+more,i<2?f.y-more:f.y+f.h+more};},more>0.f?1.2f:2.4f,gold%seen,true);
    }
    const Area f=framing(shape);
    if(mCompose && mView==Matched)if(const Film* old=selected();old && old->image.notNull())film(old->image,old->aspect,f.x,f.y,f.w,f.h,mBlend*c,true);
    if(mCompose && mLines)
    {
        for(S32 i=1;i<3;++i)
        {
            mPen.line(f.x+f.w*i/3.f,f.y,f.x+f.w*i/3.f,f.y+f.h,1.f,cream%.45f);
            mPen.line(f.x,f.y+f.h*i/3.f,f.x+f.w,f.y+f.h*i/3.f,1.f,cream%.45f);
        }
    }
}
void Hud::drawBar()
{
    if(!mCompose)return;
    const auto at=[&](S32 id){const auto& r=mBox[id];return Area{r.mLeft/mK,(mH-r.mTop)/mK,r.getWidth()/mK,r.getHeight()/mK};};
    const auto put=[&](S32 id,const std::string& words,bool main=false,bool lit=false)
    {
        if(mBox[id].isEmpty())return;
        const Area r=at(id);
        mPen.shade(r.x+.5f*r.w,r.y+.5f*r.h+3.f,.62f*r.w,1.1f*r.h,LLColor4::black,.5f);
        button(id,r.x,r.y,r.w,r.h,words,main,lit);
    };
    put(Format,formatName(mFormat));put(Take,"Take the picture",true);put(Grid,"Lines",false,mLines);put(Match,"Match cut",false,mView==Matched);put(Done,"Done");
    if(!mBox[Blend].isEmpty())
    {
        const Area r=at(Blend);
        mPen.shade(r.x+.5f*r.w,r.y+.5f*r.h,.62f*r.w,1.1f*r.h,LLColor4::black,.5f);
        slider(Blend,r.x,r.y+.5f*r.h,r.w,(mBlend-.08f)/.80f);
    }
}

// ---------------------------------------------------------------- a new print flies to its peg
void Hud::drawFlight()
{
    for(const auto& p:mFlight)
    {
        const bool peg=p.spirit!=None && lined();
        const Spot to=peg?hookAt(p.spirit):dialAt(3);
        const F32 a=ramp(0.f,.28f,p.t),g=ramp(1.9f,2.55f,p.t);
        const F32 x=mixed(mixed(p.x0,p.x,a),to.x,g),y=mixed(mixed(p.y0,p.y,a),to.y+(peg?26.f:0.f),g)-70.f*std::sin(g*F_PI),w=mixed(40.f,218.f,a)*(1.f-g)+(peg?58.f:14.f)*g;
        Hold hold(mPen);
        mPen.translate(x,y);mPen.rotate(mixed(.5f,-.05f,a)*(1.f-g)+.03f*std::sin(3.f*p.t));
        card(-.5f*w,-.5f*w,w,1.04f*w,w>120.f?p.name:std::string(),false,ramp(.45f,1.6f,p.t),[&](F32 px,F32 py,F32 pw,F32 ph){film(p.image,p.aspect,px,py,pw,ph);});
    }
}

// ---------------------------------------------------------------- the pieces they are made of
void Hud::texture(const LLPointer<LLViewerTexture>& image,F32 u,F32 v,F32 du,F32 dv,F32 x,F32 y,F32 w,F32 h,F32 a)
{
    a*=mPen.faded();
    if(image.isNull() || !image->hasGLTexture() || a<.004f)return;
    const Spot k[]={mPen.at(x,y),mPen.at(x+w,y),mPen.at(x+w,y+h),mPen.at(x,y+h)};
    const F32 uv[][2]={{u,1.f-v},{u+du,1.f-v},{u+du,1.f-v-dv},{u,1.f-v-dv}};
    mPen.light(false);
    gGL.flush();
    mPen.again();
    gGL.getTexUnit(0)->bind(image.get());
    gGL.begin(LLRender::TRIANGLES);
    gGL.color4f(1.f,1.f,1.f,a);
    for(const S32 i:{0,1,2,0,2,3}){gGL.texCoord2f(uv[i][0],uv[i][1]);gGL.vertex2f(k[i].x,k[i].y);}
    gGL.end();gGL.flush();
    mPen.again();
}
void Hud::film(const LLPointer<LLViewerTexture>& image,F32 aspect,F32 x,F32 y,F32 w,F32 h,F32 a,bool whole)
{
    const F32 box=w/llmax(1.f,h);
    if(whole)
    {
        const F32 pw=aspect>box?w:h*aspect,ph=aspect>box?w/aspect:h;
        texture(image,0.f,0.f,1.f,1.f,x+.5f*(w-pw),y+.5f*(h-ph),pw,ph,a);
    }
    else if(aspect>box)texture(image,.5f-.5f*box/aspect,0.f,box/aspect,1.f,x,y,w,h,a);
    else texture(image,0.f,.36f*(1.f-aspect/box),1.f,aspect/box,x,y,w,h,a);
}
void Hud::cell(S32 i,F32 x,F32 y,F32 w,F32 h,F32 a)
{
    const F32 sw=372.f*Art::FILLS[i][0],sh=372.f*Art::FILLS[i][1],k=llmin(w/sw,h/sh);
    Hold hold(mPen);
    mPen.light(true);
    mPen.part(Art::Spirits,((i%3)*384.f+.5f*(384.f-sw))/1152.f,((i/3)*384.f+378.f-sh)/768.f,sw/1152.f,sh/768.f,x+.5f*(w-k*sw),y+.5f*(h-k*sh),k*sw,k*sh,a);
}
void Hud::card(F32 x,F32 y,F32 w,F32 h,const std::string& name,bool dim,F32 developed,const std::function<void(F32,F32,F32,F32)>& picture)
{
    const F32 k=.97f*llmin(w/232.f,h/300.f),t=62.f*k,b=80.f*k,s=24.f*k;
    mPen.shade(x+.5f*w,y+.5f*h+3.f,.62f*w,.60f*h,rgb(0x00000c),.55f);
    // The picture first: the brass corners of the mount lie over its edge.
    const F32 px=x+s,py=y+t,pw=w-2.f*s,ph=h-t-b;
    mPen.nine(Art::Photo,x,y,w,h,{60.f/232.f,60.f/232.f,84.f/300.f,96.f/300.f},{60.f*k,60.f*k,84.f*k,96.f*k});
    mPen.box(px,py,pw,ph,night);
    if(developed>0.f)
    {
        {Hold hold(mPen);mPen.fade(unit(developed));picture(px,py,pw,ph);}
        if(developed<1.f)mPen.box(px,py,pw,ph,rgb(0x0e5a63)%(.6f*(1.f-unit(developed))));
    }
    if(!name.empty())serif(name,x+.5f*w,y+h-.52f*b,llclamp(.088f*w,9.f,15.f),dim?rgb(0x7d6f58):rgb(0x1b2540),LLFontGL::HCENTER,w-20.f*k);
}
void Hud::hexagon(F32 x,F32 y,F32 w,F32 h,F32 cut,const LLColor4& top,const LLColor4& low,const LLColor4& rim,F32 thick)
{
    const auto at=[&](S32 i){return i==0?Spot{x,y+.5f*h}:i==1?Spot{x+cut,y}:i==2?Spot{x+w-cut,y}:i==3?Spot{x+w,y+.5f*h}:i==4?Spot{x+w-cut,y+h}:Spot{x+cut,y+h};};
    if(top.mV[3]>.003f || low.mV[3]>.003f)mPen.fill(6,at,x+.5f*w,y+.5f*h,[&](F32,F32 py){return mix(top,low,unit((py-y)/h));});
    if(thick>0.f && rim.mV[3]>.003f)mPen.stroke(6,at,thick,rim,true);
}
void Hud::button(S32 id,F32 x,F32 y,F32 w,F32 h,const std::string& words,bool main,bool lit)
{
    const F32 heat=unit(mHover[id].x),s=1.f+.03f*heat-(mDown==id?.05f:0.f);
    Hold hold(mPen);
    mPen.translate(x+.5f*w,y+.5f*h);mPen.scale(s);mPen.translate(-.5f*w,-.5f*h);
    if(main)
    {
        // Brass has a dark band in its middle.
        const auto at=[&](S32 i){return i==0?Spot{0.f,.5f*h}:i==1?Spot{12.f,0.f}:i==2?Spot{w-12.f,0.f}:i==3?Spot{w,.5f*h}:i==4?Spot{w-12.f,h}:Spot{12.f,h};};
        mPen.fill(6,at,.5f*w,.5f*h,[&](F32,F32 py){const F32 v=py/h;return v<.5f?mix(rgb(0xf8dc98),rgb(0xc98f45),2.f*v):mix(rgb(0xc98f45),rgb(0xf0c878),2.f*v-1.f);});
        mPen.stroke(6,at,1.5f,rgb(0xfff0c4),true);
    }
    else hexagon(0.f,0.f,w,h,12.f,mix(glassy,rgb(0x50b4b4),lit?1.f:heat)%(lit?.72f:.38f+.12f*heat),mix(glassy,rgb(0x3c96a0),lit?1.f:heat)%(lit?.60f:.38f),lit?mint:gold,1.5f);
    serif(words,.5f*w,.5f*h+.5f,14.f,main?rgb(0x1a1a30):lit?mint:cream,LLFontGL::HCENTER,w-20.f);
}
void Hud::slider(S32 id,F32 x,F32 y,F32 w,F32 value)
{
    const F32 heat=mSlide==id?1.f:unit(mHover[id].x),at=x+14.f+(w-28.f)*unit(value),s=30.f+4.f*heat,f=17.f+3.f*heat+(mMotion?.6f*std::sin(9.f*mT):0.f);
    hexagon(x+2.f,y-5.f,w-4.f,10.f,5.f,rgb(0x0c2742),rgb(0x0c2742),gold,1.2f);
    const F32 to=llmax(12.f,at-x-5.f);
    mPen.wash(x+7.f,y-2.5f,to-2.f,5.f,rgb(0x3caab4)%.6f,rgb(0xb6fff0),true);
    mPen.img(Art::Dial,at-.5f*s,y-.5f*s,s,s);
    mPen.img(Art::Flame,at-.32f*f,y-.56f*f,.63f*f,f);
}
void Hud::glyph(Glyph sign,F32 x,F32 y,F32 size,const LLColor4& tone)
{
    const Spot p=mPen.at(x,y);
    const S32 d=llmax(9,ll_round(size*mPen.size()));
    if(mPen.faded()*tone.mV[3]>.01f)AeloRPDraw::icon(sign,centered(ll_round(p.x),ll_round(p.y),d,d),tone%(tone.mV[3]*mPen.faded()));
    mPen.again();
}

// ---------------------------------------------------------------- the brass frame
void Hud::show(bool on,S32 page)
{
    if(on)
    {
        if(mView==Compared)endLook();
        if(!mOpen){sound("open");mTilt.hit(any(.25f,.42f)*(mW%2?-1.f:1.f));mTurn=1.f;}
        else if(page!=mPage){sound("tick",page);mTilt.hit(page>mPage?.12f:-.12f);mTurn=0.f;}
    }
    else if(mOpen)
    {
        sound("close");
        if(mSlide==Fade || mSlide==Size)letGo();
        if(gFocusMgr.childHasKeyboardFocus(this) && !mSay->hasFocus())gFocusMgr.setKeyboardFocus(nullptr);
    }
    mOpen=on;mPage=page;mPane.to=on?1.f:0.f;
    layout();
}
void Hud::layoutPane()
{
    const F32 p=llclamp(mSize.sheet>0.f?mSize.sheet:mK,.82f,1.5f),u=mUnit=llclamp(llmin(llmin(p,(mH-16)/(PH+84.f)),(mW-16)/(PW+42.f)),.45f,1.25f);
    const F32 room=mW-104.f*mK-(PW+19.f)*u;
    mPanelX=room>=25.f*u?room:.5f*(mW-PW*u);
    mPanelY=llclamp(150.f*mK,64.f*u,llmax(64.f*u,mH-(PH+22.f)*u));
    if(!mOpen || mFraming)return;
    mBox[Close]=on(PW-52.f,28.f,32.f,32.f);mBox[Gear]=on(20.f,28.f,32.f,32.f);
    if(mPage==Setup)
    {
        for(S32 i=0;i<Count-Choice;++i)mBox[Choice+i]=on(18.f,72.f+32.f*i,PW-36.f,32.f);
        mFrom=mPanelX+126.f*mUnit;mTo=mPanelX+(PW-96.f)*mUnit;mSize.run(mFrom,mTo);
        return;
    }
    for(S32 i=0;i<3;++i)mBox[Tab+i]=on(25.f+103.f*i,74.f,99.f,29.f);
    if(mPage==Spirits)
    {
        for(S32 i=0;i<6;++i)mBox[Card+i]=on(24.f+104.f*(i%3),110.f+134.f*(i/3),100.f,130.f);
        if(found()==6)mBox[Gala]=on(24.f,386.f,178.f,36.f);
        mBox[Frame_]=on(PW-130.f,386.f,106.f,36.f);
    }
    else if(mPage==Photos)
    {
        const S32 n=S32(mRoll.size());
        for(S32 i=0;i<n;++i)mBox[Shot+i]=on(24.f+78.f*i,274.f,74.f,54.f);
        if(n)for(S32 i=0;i<3;++i)mBox[Reveal+i]=on(24.f+103.f*i,338.f,101.f,36.f);
        mBox[Frame_]=on(24.f,386.f,101.f,36.f);mBox[Studio]=on(127.f,386.f,101.f,36.f);
        if(n)mBox[Discard]=on(230.f,386.f,101.f,36.f);
    }
    else
    {
        mBox[Leave]=on(24.f,114.f,PW-48.f,36.f);
        for(S32 i=0;i<3;++i)if(mDoubles[i].mesh)mBox[Double+i]=on(24.f+103.f*i,160.f,101.f,96.f);
        if(const auto& d=mDoubles[mChosen];d.mesh && d.fading<=0.f){mBox[Fade]=on(24.f,284.f,PW-48.f,32.f);mBox[Solid]=on(24.f,330.f,150.f,36.f);mBox[Dissolve]=on(PW-174.f,330.f,150.f,36.f);}
        mBox[Other]=on(24.f,386.f,PW-48.f,36.f);
    }
}
void Hud::blendAt(S32 x) {const auto& r=mBox[Blend];if(!r.isEmpty())mBlend=.08f+.80f*unit((x-r.mLeft-14.f*mK)/llmax(1.f,r.getWidth()-28.f*mK));}
void Hud::fadeAt(S32 x)
{
    auto& d=mDoubles[mChosen];
    const auto& r=mBox[Fade];
    if(!d.mesh || r.isEmpty())return;
    d.solid=false;d.opacity=.1f+.9f*unit((x-r.mLeft-14.f*mUnit)/llmax(1.f,r.getWidth()-28.f*mUnit));
}
void Hud::frame(F32 x,F32 y,F32 w,F32 h)
{
    constexpr F32 k=.60f;
    const F32 fx=x-19.f,fy=y-62.f,fw=w+38.f,fh=h+80.f,mid=fx+.5f*fw;
    mPen.shade(x+.5f*w,y+.5f*h+8.f,.66f*fw,.60f*fh,rgb(0x000210),.62f);
    mPen.box(x+8.f,y+8.f,w-16.f,h-16.f,night);
    // Corners, crest and the three stones keep their shape.
    const F32 sx[]={0.f,172.f,176.f,340.f,344.f,440.f,503.f},sy[]={0.f,172.f,496.f,670.f};
    const F32 dx[]={fx,fx+172.f*k,mid-83.f*k-1.f,mid+83.f*k+1.f,fx+fw-63.f*k,fx+fw-63.f*k,fx+fw},dy[]={fy,fy+172.f*k,fy+fh-174.f*k,fy+fh};
    for(S32 i=0;i<6;++i)for(S32 j=0;j<3;++j)
        if(dx[i+1]>dx[i] && dy[j+1]>dy[j])
            mPen.part(Art::Frame,sx[i]/503.f,sy[j]/670.f,(sx[i+1]-sx[i])/503.f,(sy[j+1]-sy[j])/670.f,dx[i],dy[j],dx[i+1]-dx[i],dy[j+1]-dy[j]);
    mPen.mesh(8,8,[&](F32 u,F32 v){return Spot{x+8.f+(w-16.f)*u,y+8.f+(h-16.f)*v};},[&](F32 u,F32 v){return rgb(0x28beb9)%(.30f*unit(1.f-std::hypot((u-.5f)*w,v*h)/(.8f*h)));});
    for(S32 i=0;i<16;++i)
        mPen.box(x+16.f+std::fmod(i*97.3f,llmax(1.f,w-32.f)),y+16.f+std::fmod(i*61.7f,llmax(1.f,h-40.f)),1.5f,1.5f,rgb(0xfff0cd)%(.55f*(.25f+.5f*std::abs(std::sin(.9f*(mMotion?mT:0.f)+2.f*i)))));
}
// The two ropes of the frame, behind the signs along the upper edge.
void Hud::drawLines()
{
    const F32 k=mPane.x,u=mUnit/mK;
    if(k<.01f && !mOpen)return;
    const F32 left=mPanelX/mK,end=mPanelY/mK-(1.f-k)*(PH*u+mPanelY/mK+30.f*u)+12.f*u;
    for(const F32 s:{44.f,PW-44.f}){const F32 x=left+(s-90.f*llclamp(mTilt.x,-.09f,.09f))*u;rope(x,end,-30.f,8.4f*u);mPen.img(Art::Pulley,x-19.f*u,-14.f*u,38.f*u,46.f*u);}
}
void Hud::drawPane()
{
    const F32 k=mPane.x;
    if(k<.01f && !mOpen)return;
    const F32 dy=-(1.f-k)*(PH+mPanelY/mUnit+30.f),turn=llclamp(mTilt.x,-.09f,.09f);
    Hold hold(mPen);
    mPen.translate(.5f*PW,-90.f);mPen.rotate(turn);mPen.translate(-.5f*PW,90.f+dy);
    frame(0.f,0.f,PW,PH);
    static constexpr const char* titles[]={"My Roll","My Roll","My Roll","Ghostlight"};
    serif(titles[mPage],.5f*PW,50.f,23.f,mint);
    const auto sign=[&](S32 id,Mark mark,F32 x,const LLColor4& hot){const F32 heat=unit(mHover[id].x);Hold in(mPen);mPen.translate(x,44.f);mPen.rotate(.4f*heat);mPen.icon(mark,0.f,0.f,1.05f+.2f*heat-(mDown==id?.12f:0.f),mix(cream,hot,heat),2.1f);};
    sign(Close,Mark::X,PW-36.f,coral);sign(Gear,mPage==Setup?Mark::Film:Mark::Gear,36.f,mint);
    if(mPage==Setup){drawSettings();return;}
    static constexpr const char* tabs[]={"Spirits","Photos","Echoes"};
    for(S32 i=0;i<3;++i)
    {
        const F32 heat=unit(mHover[Tab+i].x),x=25.f+103.f*i;
        const bool lit=mPage==i;
        hexagon(x,74.f,99.f,29.f,10.f,rgb(0x3abeb8)%(lit?.55f:.18f*heat),rgb(0x1a6078)%(lit?.34f:.14f*heat),gold%(lit?1.f:.45f+.4f*heat),1.3f);
        serif(tabs[i],x+49.5f,89.f,14.5f,lit?mint:mix(cream,mint,heat));
    }
    Hold page(mPen);
    mPen.fade(.25f+.75f*mTurn);mPen.translate(0.f,8.f*(1.f-mTurn));
    drawPage();
}
void Hud::drawPage()
{
    if(mPage==Spirits)
    {
        for(S32 i=0;i<6;++i)
        {
            const auto& s=mSpirit[i];
            const F32 heat=unit(mHover[Card+i].x),x=24.f+104.f*(i%3),y=110.f+134.f*(i/3);
            Hold hold(mPen);
            mPen.translate(x+50.f,y+65.f);mPen.rotate((i%2?.02f:-.02f)*(1.f-heat)+(mMotion?.006f*std::sin(1.3f*mT+i):0.f));mPen.scale(1.f+.04f*heat-(mDown==Card+i?.04f:0.f));
            card(-50.f,-65.f,100.f,130.f,s.found?performers[i]:"?   ?   ?",!s.found,1.f,[&](F32 px,F32 py,F32 pw,F32 ph)
            {
                if(s.found && s.image.notNull()){film(s.image,s.aspect,px,py,pw,ph);return;}
                mPen.wash(px,py,pw,ph,rgb(0x141a40),rgb(0x0a3344));
                cell(i,px,py+2.f,pw,ph-2.f,s.found?.95f:.16f+.12f*heat);
                if(s.found)return;
                mPen.box(px,py,pw,ph,rgb(0x040c20)%.35f);
                const F32 size=12.5f*llmin(1.f,(pw-7.f)/llmax(1.f,llmax(serifs(hints[i][0],12.5f),serifs(hints[i][1],12.5f))));
                serif(hints[i][0],px+.5f*pw,py+.5f*ph-8.f,size,cream,LLFontGL::HCENTER,pw-4.f);serif(hints[i][1],px+.5f*pw,py+.5f*ph+9.f,size,cream,LLFontGL::HCENTER,pw-4.f);
            });
        }
        if(found()==6)button(Gala,24.f,386.f,178.f,36.f,"Opening Night",true);
        else serif(llformat("%d of 6 on film",found()),60.f,404.f,16.f,gold,LLFontGL::LEFT,152.f);
        button(Frame_,PW-130.f,386.f,106.f,36.f,"Frame Shot",found()<6);
        return;
    }
    if(mPage==Photos)
    {
        const Film* f=selected();
        if(f)
        {
            mPen.box(24.f,112.f,PW-48.f,152.f,rgb(0x020816)%.75f);
            film(f->image,f->aspect,26.f,114.f,PW-52.f,148.f,1.f,true);
            mPen.stroke(4,[](S32 i){return Spot{i==0 || i==3?24.f:PW-24.f,i<2?112.f:264.f};},1.4f,gold%.8f,true);
            mPen.wash(26.f,238.f,PW-52.f,24.f,night%0.f,night%.88f);
            serif(f->time,34.f,253.f,12.5f,cream,LLFontGL::LEFT,150.f);serif(f->format==None?"By lamplight":formatName(f->format),PW-34.f,253.f,12.5f,gold,LLFontGL::RIGHT,130.f);
            for(S32 i=0;i<S32(mRoll.size());++i)
            {
                const F32 heat=unit(mHover[Shot+i].x),x=24.f+78.f*i;
                film(mRoll[i].image,mRoll[i].aspect,x+2.f,276.f,70.f,50.f);
                mPen.stroke(4,[&](S32 j){return Spot{j==0 || j==3?x+1.f:x+73.f,j<2?275.f:327.f};},i==mSelected?2.4f:1.2f,mix(gold,mint,i==mSelected?1.f:heat)%(i==mSelected?1.f:.6f+.4f*heat),true);
            }
            button(Reveal,24.f,338.f,101.f,36.f,"By lamplight");button(Compare,127.f,338.f,101.f,36.f,"Then & now");button(Match,230.f,338.f,101.f,36.f,"Match cut");
            button(Discard,230.f,386.f,101.f,36.f,"Delete");
        }
        else
        {
            mPen.icon(Mark::Film,.5f*PW,186.f,2.6f,gold%.8f,1.4f);
            serif("No photos yet",.5f*PW,238.f,19.f,cream);
            serif("Take one with the lantern in your hand,",.5f*PW,270.f,14.5f,mint,LLFontGL::HCENTER,PW-56.f);serif("or let the curtain make the frame.",.5f*PW,290.f,14.5f,mint,LLFontGL::HCENTER,PW-56.f);
            serif("They stay with you, and only until you leave.",.5f*PW,336.f,13.f,gold,LLFontGL::HCENTER,PW-56.f);
        }
        button(Frame_,24.f,386.f,101.f,36.f,"Frame Shot",true);button(Studio,127.f,386.f,101.f,36.f,"Studio");
        return;
    }
    const bool busy=mLoading>=0;
    button(Leave,24.f,114.f,PW-48.f,36.f,busy?"Hold your pose…  Click to cancel":"Leave an echo of yourself",!busy,busy);
    for(S32 i=0;i<3;++i)
    {
        const auto& d=mDoubles[i];
        const F32 heat=unit(mHover[Double+i].x),x=24.f+103.f*i;
        const bool there=bool(d.mesh),lit=there && mChosen==i;
        hexagon(x,160.f,101.f,96.f,14.f,rgb(0x3abeb8)%(lit?.42f:there?.16f+.12f*heat:.05f),rgb(0x1a6078)%(lit?.30f:there?.12f:.05f),(lit?mint:gold)%(there?1.f:.35f),lit?1.8f:1.2f);
        {
            Hold hold(mPen);
            mPen.translate(x+50.5f,200.f+(there && mMotion?2.f*std::sin(1.6f*mT+2.f*i):0.f));mPen.scale(.62f);
            mPen.fade(there?(d.solid?1.f:.35f+.65f*d.opacity)*(d.fading>0.f?d.fading:1.f):mLoading==i?.5f+.3f*std::sin(6.f*mT):.14f);
            Ghost g=mGhost[TheKid];g.body=i==1?0:i==2?5:3;g.h=92.f;g.ph=2.f*i;g.shade=0.f;g.lean.x=g.tail.x=g.sq.x=0.f;g.dream=0.f;
            paint(g);
        }
        serif(there?llformat("Echo %d",i+1):"Empty",x+50.5f,242.f,13.f,there?cream:cream%.55f);
    }
    if(const auto& d=mDoubles[mChosen];d.mesh && d.fading<=0.f)
    {
        serif("How much of it there is",26.f,276.f,14.f,cream,LLFontGL::LEFT);serif(d.solid?"All of it":llformat("%d%%",ll_round(100.f*d.opacity)),PW-26.f,276.f,14.f,gold,LLFontGL::RIGHT);
        slider(Fade,24.f,300.f,PW-48.f,d.solid?1.f:(d.opacity-.1f)/.9f);
        button(Solid,24.f,330.f,150.f,36.f,d.solid?"Make it a spirit":"Make it solid",false,d.solid);button(Dissolve,PW-174.f,330.f,150.f,36.f,"Dissolve");
    }
    else
    {
        serif("A copy of you, in this pose, stays where you stand.",.5f*PW,290.f,13.5f,mint,LLFontGL::HCENTER,PW-52.f);
        serif("Only you see it, also on your photos.",.5f*PW,310.f,13.5f,mint,LLFontGL::HCENTER,PW-52.f);
        serif("It fades when you leave the region.",.5f*PW,330.f,13.5f,mint,LLFontGL::HCENTER,PW-52.f);
    }
    button(Other,24.f,386.f,PW-48.f,36.f,mSight?"Leave Spirit Sight":"Spirit Sight",false,mSight);
}
void Hud::drawSettings()
{
    const F32 right=PW-30.f;
    for(S32 i=0;i<Count-Choice;++i)
    {
        const S32 id=Choice+i;
        const F32 y=72.f+32.f*i,mid=y+16.f,heat=unit(mHover[id].x);
        if(heat>.01f)hexagon(18.f,y+1.f,PW-36.f,30.f,11.f,rgb(0x3abeb8)%(.38f*heat),rgb(0x1a6078)%(.24f*heat),gold%heat,1.2f);
        serif(rows[i],30.f,mid,14.5f,cream,LLFontGL::LEFT,id==Size?86.f:id==Music?120.f:232.f);
        const S32 flip=id==Motion?0:id==Sound?1:id==Scenes?3:id==Pins?4:id==Grain?5:None;
        if(flip!=None)
        {
            const F32 on=unit(mSwitch[flip]),x=right-46.f,at=mixed(x+10.f,x+36.f,on);
            hexagon(x,mid-8.f,46.f,16.f,8.f,mix(rgb(0x0c2742),rgb(0x2f9c9c),on),mix(rgb(0x0c2742),rgb(0x1c6c78),on),gold,1.2f);
            mPen.img(Art::Dial,at-12.f,mid-12.f,24.f,24.f);
            if(on>.03f){const F32 f=15.f*on+(mMotion?.5f*std::sin(9.f*mT+i):0.f);mPen.img(Art::Flame,at-.32f*f,mid-.56f*f,.63f*f,f);}
            continue;
        }
        if(id==Size)
        {
            const F32 x0=(mFrom-mPanelX)/mUnit-14.f,x1=(mTo-mPanelX)/mUnit+14.f,x=(mSize.handle()-mPanelX)/mUnit;
            slider(Size,x0,mid,x1-x0,(x-x0-14.f)/llmax(1.f,x1-x0-28.f));
            serif(mSize.words(),right,mid,13.5f,gold,LLFontGL::RIGHT);
            continue;
        }
        const S32 music=llclamp(gSavedSettings.getS32("AeloGhostlightMusic"),0,2);
        serif(id==Music?(music==0?"Never":music==1?"When you arrive":"Always"):id==Again?"Reset":"Open",right,mid,13.5f,mix(gold,mint,heat),LLFontGL::RIGHT,150.f);
    }
}

// ---------------------------------------------------------------- a word from the house
void Hud::drawNote()
{
    std::string words=mNote;
    F32 seen=mNow<mUntil && !mNote.empty()?(mMotion?ramp(0.f,.18f,F32(mNow-mNoteAt))*ramp(0.f,.35f,F32(mUntil-mNow)):1.f):0.f;
    if(mLoading>=0){words="Hold your pose while your echo develops · Esc to cancel";seen=1.f;}
    if(seen<.01f || mFinale)return;
    // Two lines when one is too long.
    const F32 most=llmin(620.f,wide()-70.f);
    std::string second;
    if(serifs(words,15.5f)>most)
    {
        size_t best=std::string::npos;F32 off=1e9f;
        for(size_t i=words.find(' ');i!=std::string::npos;i=words.find(' ',i+1))
            if(const F32 d=std::abs(F32(i)-.5f*words.size());d<off){off=d;best=i;}
        if(best!=std::string::npos){second=words.substr(best+1);words.resize(best);}
    }
    const F32 w=llmin(wide()-20.f,llmax(serifs(words,15.5f),second.empty()?0.f:serifs(second,15.5f))+58.f),h=second.empty()?38.f:58.f;
    const F32 x=.5f*wide(),y=mFraming?llmax(60.f,high()-70.f-h):high()+(HOMEY-HIGH)*stage()-22.f-.5f*h+8.f*(1.f-seen);
    Hold hold(mPen);
    mPen.fade(seen);
    mPen.shade(x,y+4.f,.6f*w,h,LLColor4::black,.55f);
    hexagon(x-.5f*w,y-.5f*h,w,h,16.f,rgb(0x0b2038)%.94f,night%.94f,gold,1.5f);
    if(second.empty())serif(words,x,y+.5f,15.5f,cream,LLFontGL::HCENTER,w-40.f);
    else {serif(words,x,y-9.f,15.5f,cream,LLFontGL::HCENTER,w-40.f);serif(second,x,y+11.f,15.5f,cream,LLFontGL::HCENTER,w-40.f);}
}

// ---------------------------------------------------------------- the list of every tool
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    if(!usable())return LLRect();
    const S32 low=ll_round((HIGH-EDGE+76.f)*stage()*mK)+40,from=leftOf(mW,mH),to=rightOf(mW,mH),left=to-from>=span+60?from+(to-from-span)/2:(mW-span)/2;
    const S32 top_=mH-112;
    if(left<12 || low+tall>top_)return LLRect();
    const S32 top=llmin(top_,low+tall+(top_-low-tall)/2);
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    if(mNow-mSheetAt>.2){sound("open");mGhost[1].sq.hit(5.f);}
    const F32 x=box.mLeft-14.f,y=mH-box.mTop-40.f,w=box.getWidth()+28.f,h=box.getHeight()+58.f;
    mSheetAt=mNow;mSheetBox=LLRect(ll_round(x),mH-ll_round(y-62.f),ll_round(x+w),mH-ll_round(y+h+18.f));
    mPen.start(1.f,F32(mH));
    for(const F32 s:{44.f,w-44.f}){rope(x+s,y-40.f,-30.f,8.4f);mPen.img(Art::Pulley,x+s-19.f,-16.f,38.f,46.f);}
    frame(x,y,w,h);
    serif(title,x+.5f*w,y+52.f,21.f,mint,LLFontGL::HCENTER,w-150.f);
    mPen.finish();
}

// ---------------------------------------------------------------- tools somebody added
// More brass dials, in columns under the four.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(!usable() || mGo[Top].x<.6f || overlayOpen())return;
    const F32 floor_=high()-(.5f*wide()+.5f*APRON*stage()>wide()-90.f?150.f*stage():44.f);
    const S32 d=llclamp(ll_round(52.f*mK),28,56);
    for(S32 column=0;column<3 && S32(seats.size())<places;++column)
        for(S32 row=0;S32(seats.size())<places;++row)
        {
            const F32 x=1554.f+mFar-64.f*column,y=502.f+64.f*row;
            if(y+30.f>floor_ || x<30.f)break;
            seats.push_back(centered(ll_round(x*mK),mH-ll_round(y*mK),d,d));
        }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph sign,const AeloToolSeat::Face& face)
{
    // It comes down on a rope and swings out.
    const F32 t=mMotion && AeloToolSeat::arriving(face)?face.age:9.f,fly=face.carried?1.f:ramp(0.f,.5f,t);
    const F32 seen=face.held?.28f:face.open?(face.target?.9f:.45f):1.f,heat=face.target?1.f:unit(face.heat);
    const F32 d=F32(seat.getWidth()),x=.5f*(seat.mLeft+seat.mRight),y=mH-.5f*(seat.mTop+seat.mBottom)-(1.f-fly)*160.f;
    const F32 turn=(t<1.8f?.45f*std::sin(9.f*t)*(1.f-t/1.8f):0.f)+(face.carried?.10f*std::sin(6.f*mT):0.f),k=(1.f+.10f*heat-(face.down?.07f:0.f))*d/52.f;
    mPen.start(1.f,F32(mH));
    {
        Hold hold(mPen);
        mPen.fade(seen*unit(3.f*fly));
        if(t<1.2f && !face.carried){Hold line(mPen);mPen.fade(1.f-ramp(.7f,1.2f,t));rope(x,y-.5f*d,y-.5f*d-190.f,6.f);}
        mPen.translate(x,y);mPen.rotate(turn);mPen.scale(k);
        if(heat>.03f){Hold g(mPen);mPen.light(true);mPen.glow(0.f,0.f,42.f,rgb(0x6ef0dc),.5f*heat);}
        mPen.img(Art::Dial,-26.f,-26.f,52.f,52.f);
        if(face.open)mPen.icon(Mark::Plus,0.f,0.f,1.f,mint,1.7f);
        else glyph(sign,0.f,0.f,23.f,mix(cream,mint,heat));
    }
    mPen.finish();
}

// ---------------------------------------------------------------- all of it, back to front
void Hud::drawFlies()
{
    const F32 seen=(1.f-unit(mGo[Wave].x/1500.f))*unit(mGo[Rise].x);
    if(seen<.02f || !mMotion)return;
    Hold hold(mPen);
    mPen.light(true);
    for(S32 i=0;i<12;++i)
    {
        const F32 p=2.4f*i,x=wide()*fraction(.37f+.618f*i)+70.f*std::sin(.31f*mT+p),y=high()*(.46f+.36f*fraction(.17f+.414f*i))+36.f*std::sin(.43f*mT+2.f*p);
        mPen.glow(x,y,11.f*(.6f+.5f*fraction(.71f*i)),rgb(0x96ffe1),.55f*seen*llmax(0.f,std::sin(1.3f*mT+3.f*p)));
    }
}
void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID)return;
    mPen.start(mK,F32(mH));
    if(!mPen.ready()){mPen.finish();return;}
    if(!mArriving || mBegun)
    {
        const bool set=mGo[Wave].x>3.f;
        const F32 hang=unit(mGo[Hang].x);
        drawFlies();
        if(set){drawPieces();drape(.52f*hang,-64.f-(1.f-hang)*170.f);drawBeams();}
        for(const auto& p:mPaper)
        {
            Hold hold(mPen);
            mPen.translate(p.x,p.y);mPen.rotate(.6f*p.p);mPen.scale(1.f,std::cos(p.p));
            mPen.box(-p.w,-.55f*p.w,2.f*p.w,1.1f*p.w,p.c);
        }
        drawLook();
        if(mBloom>.01f)drawSight();
        drawFading();
        if(!mFraming){drawRope();drawLines();}
        drawTop();drawDials();drawLine();
        for(const auto& g:mGhost)if(g.mode==Haul)ghost(g);
        {
            const F32 z=stage(),w=STAND*z*Art::Stand.w/Art::Stand.h;
            mPen.img(Art::Stand,bx(.5f*WIDE)-.5f*w,by(HOMEY)+(LAMP-.19f*STAND)*z,w,STAND*z,1.f,dimmed(LLColor4::white,mCarry?.66f*unit(mGo[Dark].x):0.f));
        }
        if(!mCarry && mGhost[TheKid].on)ghost(mGhost[TheKid]);
        for(S32 i=0;i<10;++i)if(mGhost[i].mode==Home)ghost(mGhost[i]);
        if(!mCarry)drawLantern();
        drawApron();
        if(const auto& g=mGhost[TheMail];mNews.unread>0 && g.on && g.mode==Home && g.y.x<high() && mGo[Dark].x<.5f)
        {
            const F32 z=stage(),x=g.x.x+27.f*z,y=g.y.x+12.f*z,r=llmax(7.f,8.5f*z);
            mPen.dot(x,y,r+1.5f,cream);mPen.dot(x,y,r,coral);
            mPen.text(mNews.unread>99?"99+":std::to_string(mNews.unread),x,y+.5f,mNews.unread>9?.98f*r:1.3f*r,rgb(0x2a0a10),LLFontGL::HCENTER);
        }
        drawWindows();
        if(mCarry)
        {
            if(mHot==Lamp)label("Put it back",bx(.5f*WIDE),by(HOMEY)+60.f*stage(),15.f,cream);
            const Spot at=lampAt();
            if(const F32 speed=std::hypot(mVX,mVY);speed>90.f && mMotion)
            {
                Hold hold(mPen);
                mPen.light(true);mPen.translate(at.x,at.y);mPen.rotate(std::atan2(mVY,mVX));
                mPen.img(Art::Mist,-250.f,-32.f,250.f,64.f,.5f*unit((speed-90.f)/700.f));
            }
            if(mGhost[TheKid].on)ghost(mGhost[TheKid]);
            ghost(mGhost[Wisp]);
            drawLantern();
        }
        drawFinder();
        for(const auto& g:mGhost)if(g.mode==Grab || g.mode==Fly)ghost(g);
        drawFrame();
        drawFlight();
        curtain();
        drawBar();
    }
    mPen.finish();
    if(mSay->getVisible())drawChild(mSay);
    if((mPane.x>.01f || mOpen) && !mFraming){mPen.start(mUnit,F32(mH),mPanelX,mPanelY);drawPane();mPen.finish();}
    mPen.start(mK,F32(mH));
    drawNote();
    mPen.finish();
}
