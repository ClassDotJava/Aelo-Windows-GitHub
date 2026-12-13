// SPDX-License-Identifier: LGPL-2.1-only
// Halo's astrolabe. Each wing carries real dock commands in their saved order.
// Its ellipse is shared by the hit targets, the gold rail and the light on it.
void Orbit::layoutMeridianWings(const std::array<S32,TOOL_SLOTS>& actionSizes,S32 overflowSize)
{
    const S32 width=getRect().getWidth(),height=getRect().getHeight();
    const F32 scale=mActionScalePercent*.01f;
    const auto px=[&](S32 size){return RPHudLayout::scaledSize(size,mActionScalePercent);};
    const bool show=mPage==Page::None && mManaged.actionSize>=24;
    if (!show)
    {
        mMeridianDial->setVisible(false);
        for (auto* button : mDockButtons[2]) button->setVisible(false);
        mOverflow->setVisible(false);
        mPremiumActionTray=LLRect();
        return;
    }
    // Keep the same overflow threshold and individual sizes as the other
    // premium layouts. Lose the air between tools first on a small screen.
    const S32 n=mDockVisible[2]+1;
    std::array<S32,TOOL_SLOTS+1> sizes{},widths{};
    S32 minimum=0,desired=0,tallest=0;
    for (S32 i=0;i<n;++i)
    {
        const S32 key=i==n-1?overflowSize:actionSizes[i];
        sizes[i]=key+px(10);
        widths[i]=llmax(sizes[i],RPHudLayout::premiumKeyWidth(key,mCaptionBand));
        minimum+=key;
        desired+=widths[i];
    }
    const S32 screen=width-2*px(8),gaps=llmax(0,n-2);
    S32 budget=llmax(0,screen-minimum);
    const S32 gap=gaps?llmin(px(8),llmax(2,(budget-164)/gaps)):0;
    budget=llmax(0,budget-gap*gaps);
    const S32 target=llclamp(128+ll_round((scale-1.f)*50.f),112,144);
    const S32 endStone=llmin(px(25),llmax(0,(budget-72)/2));
    const S32 diameter=budget>=64?llmin(target,budget-2*endStone-8)/2*2:0;
    const S32 collar=llmin(px(12),(budget-diameter-2*endStone)/2);
    const S32 margin=llmin(px(36),(budget-diameter-2*collar)/2);
    const S32 reserve=diameter+2*(collar+margin);
    const S32 extra=llmin(desired-minimum,budget-reserve);
    const S32 radius=diameter/2+collar;
    S32 total=0;
    for (S32 i=0;i<n;++i)
    {
        const S32 key=sizes[i]-px(10);
        widths[i]=key+(widths[i]-key)*extra/llmax(1,desired-minimum);
        sizes[i]=llmin(sizes[i],widths[i]);
        tallest=llmax(tallest,sizes[i]);
        total+=widths[i];
    }
    // Find the closest whole-tool break to the midpoint. If the count is
    // odd, distribute additional tracking over the shorter side only.
    S32 split=0,delta=total,left=0;
    for (S32 i=0;i<n-1;++i)
    {
        left+=widths[i];
        const S32 difference=total-2*left+(n-2*(i+1))*gap;
        if (std::abs(difference)<std::abs(delta)){split=i+1;delta=difference;}
    }
    std::array<S32,2> spread{};
    const S32 shortSide=delta>0?0:1;
    const S32 spaces=(shortSide==0?split:n-split)-1;
    if (spaces>0)
    {
        const S32 room=screen-total-reserve-gaps*gap;
        spread[shortSide]=llmin(px(24),llmin(room,std::abs(delta))/spaces);
    }
    const S32 separation[]={gap+spread[0],gap+spread[1]};
    S32 extent[]={radius+margin,radius+margin};
    for (S32 i=0;i<n;++i)
    {
        const S32 side=i<split?0:1;
        extent[side]+=widths[i]+((i==0 || i==split)?0:separation[side]);
    }
    const S32 span=extent[0]+extent[1],start=(width-span)/2,cx=start+extent[0];
    const S32 bottom=llmax(6,px(8));
    const LLRect clock=centered(cx,diameter/2+px(12),diameter,diameter);
    if (diameter) place(mMeridianDial,clock,true);
    else mMeridianDial->setVisible(false);
    mPremiumActionTray=LLRect(start,clock.mTop+px(7),start+span,bottom);
    const auto west=MeridianScene::wing(clock,mPremiumActionTray,tallest,mCaptionBand,scale,-1);
    const auto east=MeridianScene::wing(clock,mPremiumActionTray,tallest,mCaptionBand,scale,1);
    S32 x=start+margin;
    for (S32 i=0;i<n;++i)
    {
        if (i==split) x=cx+radius;
        const S32 y=(i<split?west:east).seat(x+widths[i]/2);
        const S32 top=y+sizes[i]/2;
        const LLRect hit(x,top,x+widths[i],top-sizes[i]-mCaptionBand);
        place(i==n-1?mOverflow:mDockButtons[2][i],hit,true);
        mPremiumActionTray.mTop=llmax(mPremiumActionTray.mTop,hit.mTop+px(10));
        x+=widths[i]+separation[i<split?0:1];
    }
    for (S32 i=n-1;i<TOOL_SLOTS;++i) mDockButtons[2][i]->setVisible(false);
    mPremiumActionTray.mTop=llmax(mPremiumActionTray.mTop,
        ll_round(llmax(west.height(1.f),east.height(1.f)))+px(14));
    // Recompute the shared walk/chat/notification exclusions against the
    // actual wing silhouette before the navigation and map are positioned.
    mManaged=RPHudLayout::arrangeRow(width,height,{n-1,span,mPremiumActionTray.getHeight()},
        mManaged.tooltip.left-8,0,bottom,0,gap);
}

void Orbit::drawMeridianWings()
{
    if (!mOverflow->getVisible() || mPage!=Page::None || mPremiumActionTray.isEmpty()) return;
    namespace Art=AeloNativePremium::Meridian;
    namespace Scene=MeridianScene;
    using AeloFluid::Part;
    const auto& p=Art::palette();
    const F32 scale=.01f*mActionScalePercent;
    const F32 t=MeridianHUD::phase(),shown=meridianShown();
    const S32 last=mDockVisible[2];
    const auto buttonAt=[&](S32 i){return i==last?mOverflow:mDockButtons[2][i];};
    const LLRect clock=mMeridianDial->getVisible()?mMeridianDial->getRect():
        centered(mPremiumActionTray.getCenterX(),0,0,0);
    S32 tallest=0;
    for (S32 i=0;i<=last;++i)
        tallest=llmax(tallest,buttonAt(i)->getRect().getHeight()-mCaptionBand);
    const std::array<Scene::Wing,2> wings{
        Scene::wing(clock,mPremiumActionTray,tallest,mCaptionBand,scale,-1),
        Scene::wing(clock,mPremiumActionTray,tallest,mCaptionBand,scale,1)};
    for (const auto& wing : wings) Scene::sweep(wing,scale,shown,t);
    const LLView* current=currentIsolineTool();
    const bool unread=mMessageNotices[0].typingUntil>LLFrameTimer::getElapsedSeconds() ||
                      (gIMMgr && gIMMgr->getNumberOfUnreadIM()>0);
    const LLButton* tip=nullptr;
    S32 tipIndex=0;
    static const std::string tools("all_tools");
    const auto nameAt=[&](S32 i)->const std::string&{return i==last?tools:mDockNames[2][i];};
    bool any=false;
    auto& heard=Scene::waves()[Scene::Dock];
    Scene::Wave wave;
    for (S32 i=0;i<=last;++i)
    {
        auto* button=buttonAt(i);
        if (!button->getVisible()) continue;
        const auto& box=button->getRect();
        const auto& name=nameAt(i);
        const S32 h=box.getHeight()-mCaptionBand,x=box.getCenterX(),y=box.mTop-h/2;
        const F32 r=.423f*h,opacity=button->getEnabled()?1.f:.48f;
        const bool active=button==current || button->getToggleState();
        const F32 hover=llclamp(llmax(i==last?mOverflowHover:mDockHover[2][i],button->aurexaReleaseGlow()),0.f,1.f);
        const auto f=MeridianHUD::feel(button,hover>.5f || button->hasFocus(),active);
        const F32 on=llmax(0.f,f.on);
        // Seats rise from the clock outwards as the dock opens.
        const F32 up=Art::land((shown*1.5f-.25f-.5f*std::abs(F32(x-clock.getCenterX()))/llmax(1.f,wings[0].span))/.6f);
        if (hover>.5f || button->hasFocus())
        {
            any=true;
            mLantern[2]=F32(x-clock.getCenterX());
        }
        const S32 drop=ll_round(10.f*(1.f-up)),lift=ll_round(2.f*hover*(1.f-f.down)+4.5f*heard.at(F32(x),F32(y)));
        const auto k=MeridianHUD::touch(button,f,hover,opacity*up);
        wave.hear(F32(x),F32(y),k.struck,k.force);
        const bool crown=((x<clock.getCenterX()?i:last-i)%2)==0;
        const auto tone=Scene::medal(F32(x),F32(y+lift-drop),r,crown?Scene::Cut::Crown:Scene::Cut::Lozenge,k,t);
        const S32 face=llmax(12,ll_round(.41f*h)),glyph=face+Scene::pop(k,face);
        const auto icon=AeloIcons::forTool(name);
        if (icon==AeloIcons::Icon::None && i<last && mToolGlyphs[2][i] &&
            mToolGlyphs[2][i]->getName()!="AurexaTransparent")
        {
            const auto& image=mToolGlyphs[2][i];
            const F32 ratio=F32(glyph)/llmax(1,llmax(image->getWidth(),image->getHeight()));
            image->draw(centered(x,y+lift-drop,llmax(1,ll_round(image->getWidth()*ratio)),
                llmax(1,ll_round(image->getHeight()*ratio))),tone);
        }
        else AeloRPDraw::icon(AeloHaloIcons::forTool(name),centered(x,y+lift-drop,glyph,glyph),tone,llclamp(.075f*glyph,1.2f,2.1f));
        if (unread && (name=="chat" || name=="aurexa_nearby" || name=="nearby_chat"))
        {
            const Art::Pen pen;
            const F32 u=x+.66f*r,v=y+.66f*r,beat=.5f+.5f*std::sin(t*2.6f);
            pen.halo(u,v,9.f+3.f*beat,AeloAppearance::rgb(0xFB9942)%(.5f*up));
            pen.disc(u,v,5.2f,p.face%up);
            pen.disc(u,v,3.7f,AeloAppearance::rgb(0xFB9942)%up);
        }
        if (AeloOriginMotion::hasMinimizedWindow(button))
        {
            const Art::Pen pen;
            pen.stone(F32(x)-.72f*r,F32(y)+.73f*r,5.f,p.accent%up,p.rim%up,p.face%up);
        }
        if (mCaptionBand>0)
        {
            auto& text=i==last?mOverflowCaption:mActionCaptions[i];
            text.set(dockCaption(name));
            const auto* font=LLFontGL::getFontSansSerifSmall();
            // Each name has its own pointed plate, so the world shows between
            // the medallions and the words read over snow or a dark sky.
            const F32 tall=F32(mCaptionBand),desired=font->getWidthF32(text.wide.c_str());
            const F32 half=llmin(.5f*box.getWidth(),llmax(tall,desired*scale*.5f+tall*.5f));
            const S32 width=llmax(1,ll_round(2.f*half-tall*.62f)),low=box.mBottom+mCaptionBand/2-drop;
            const F32 fit=llmin(scale,llmin(F32(width)/llmax(1.f,desired),tall/llmax(1,font->getLineHeight())));
            Scene::nameplate(F32(x),F32(low),half,tall,hover,Art::part(on),opacity*up);
            print(text.wide,x,low,AurexaProfileDraw::mix(p.ink,p.accent,Art::part(on))%(opacity*up),width,fit,LLFontGL::HCENTER,font,true);
        }
        else if (hover>.60f || button->hasFocus())
        {
            tip=button;
            tipIndex=i;
        }
    }
    heard=wave;
    // The lantern rides the scale to whichever tool you point at.
    const F32 glow=Art::part(Art::glide(&mLantern[2],Part::Show,any?1.f:0.f,AeloFluid::quick));
    const F32 at=Art::glide(&mLantern[2],Part::High,mLantern[2],AeloFluid::smooth);
    const auto& wing=wings[at<0.f?0:1];
    const F32 u=Art::part((std::abs(at)-wing.start)/wing.span);
    Scene::lantern(wing.x(u),wing.bow(u,scale),glow);
    if (tip)
    {
        const auto label=toolTitle(nameAt(tipIndex));
        const S32 w=llmin(getRect().getWidth()-8,AeloRPDraw::textWidth(label,true)+20);
        const S32 left=llclamp(tip->getRect().getCenterX()-w/2,4,getRect().getWidth()-w-4);
        const S32 b=llmin(mPremiumActionTray.mTop+6,getRect().getHeight()-30);
        const LLRect hint(left,b+26,left+w,b);
        Art::plate(hint,8.f);
        AeloRPDraw::text(label,hint.getCenterX(),hint.getCenterY(),p.ink,true,w-8,1);
    }
}
