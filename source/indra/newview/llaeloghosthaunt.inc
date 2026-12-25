// SPDX-License-Identifier: LGPL-2.1-only
// Windows hang from ropes here, and a ghost looks over their upper edge. What
// is painted for a window goes into the same layer as that window, so other
// windows cover it. Only the original floater owns input and focus.
bool Hud::windowOf(S32 tool,Area& box) const
{
    if(tool==ToolCount)
    {
        if(mNow-mSheetAt>.2)return false;
        box={mSheetBox.mLeft/mK,(mH-mSheetBox.mTop)/mK,mSheetBox.getWidth()/mK,mSheetBox.getHeight()/mK};
        return true;
    }
    const char* id=registry(tool);
    if(!id)return false;
    auto* w=LLFloaterReg::findInstance(id);
    if(!w || w->isMinimized() || w->getHost() || !w->isInVisibleChain())return false;
    const LLRect screen=w->calcScreenRect();
    S32 l=0,t=0;
    screenPointToLocal(screen.mLeft,screen.mTop,&l,&t);
    box={l/mK,(mH-t)/mK,screen.getWidth()/mK,screen.getHeight()/mK};
    return true;
}
void Hud::windows(bool first)
{
    bool came=false,went=false;
    for(S32 i=0;i<10;++i)
    {
        auto& g=mGhost[i];
        Area box;
        const bool now=windowOf(tools[i],box);
        if(now!=g.open && !first && tools[i]!=ToolCount){came|=now;went|=!now;}
        g.open=now;
        if(now){g.wx=box.x;g.wy=box.y;g.ww=box.w;}
    }
    if(first || mArriving)return;
    if(came)sound("open");
    else if(went)sound("close");
}
// The two ropes of every window with a ghost, and the ghost.
void Hud::drawWindows()
{
    for(S32 i=0;i<10;++i)
    {
        const auto& g=mGhost[i];
        if(g.mode!=Perch)continue;
        if(tools[i]!=ToolCount)
            for(const F32 x:{g.wx+26.f,g.wx+g.ww-26.f}){rope(x,g.wy+6.f,-30.f,7.f,.95f);mPen.img(Art::Pulley,x-16.f,-16.f,32.f,38.7f);}
        ghost(g);
    }
}
void Hud::hauntWindows()
{
    using Phase=AeloOriginMotion::HauntedWindows::Phase;
    auto& link=AeloOriginMotion::haunt;
    link.hud=LLView::getHandle();
    link.tick=AeloWindowMotion::clock.frame;
    link.moving=mMotion && !mFraming && !mBusy && available() && mW>=440 && mH>=340;
    link.paint=[](LLView& owner,Phase phase,const LLRect& area,F32 progress)
    {
        auto& hud=static_cast<Hud&>(owner);
        if(!hud.mPen.ready())return;
        const auto origin=gGL.getUITranslation();
        const S32 ox=ll_round(origin.mV[VX]),oy=ll_round(origin.mV[VY]);
        auto& pen=hud.mPen;
        // Here y counts from the bottom of the window, so the plan is turned over.
        const auto spot=[&](F32 x,F32 y){return Spot{x,-y};};
        pen.start(1.f,0.f);
        if(phase==Phase::Spirit)
        {
            // This badge is local to its window. It follows the title strip.
            const F32 x=F32(area.getCenterX()),y=F32(area.getCenterY()),size=F32(llclamp(area.getHeight(),16,29));
            S32 mx=0,my=0;
            LLUI::getInstance()->getMousePositionScreen(&mx,&my);
            const bool hot=area.pointInRect(mx-ox,my-oy);
            const F32 t=AeloOriginMotion::haunt.animated()?hud.mT:0.f,bob=t>0.f?1.65f*std::sin(3.4f*t+.021f*ox):0.f;
            const Spot p=spot(x,y+bob);
            {Hold hold(pen);pen.light(true);pen.glow(p.x,p.y,22.f,rgb(0x6ef0dc),hot?.7f:.3f);}
            Hold hold(pen);
            pen.translate(p.x,p.y);pen.scale(size/54.f);
            Ghost g=hud.mGhost[TheKid];
            g.shade=0.f;g.dream=hot?0.f:1.f;g.happy=hot?hud.mT+1.f:-9.f;g.wide=-9.f;g.mode=Home;g.sq.x=g.lean.x=g.tail.x=0.f;g.ph=.03f*ox;
            hud.paint(g);
        }
        else if(phase==Phase::Release)
        {
            // It goes up in sparks, row by row.
            const auto screen=hud.calcScreenRect();
            Hold hold(pen);
            pen.light(true);
            for(S32 i=0;i<25;++i)
            {
                const F32 u=unit((progress-.29f*F32((i*17)%29)/28.f)/.58f);
                if(u<=0.f || u>=1.f)continue;
                const F32 heat=std::sin(u*F_PI),x=area.mLeft+F32((i*7)%25)/24.f*area.getWidth()+21.f*heat*std::sin(2.3f*i),y=area.mBottom+area.getHeight()*F32((i*13)%27)/26.f+72.f*u;
                if(!screen.pointInRect(ll_round(x),ll_round(y)))continue;
                const Spot p=spot(x-ox,y-oy);
                if(i%3==0)pen.glow(p.x,p.y,30.f,rgb(0x6ef0dc),.45f*heat);
                const F32 s=8.f+heat*(4.f+i%7);
                pen.mid(Art::Star,p.x,p.y,s,1.3f*s,.3f*std::sin(i+3.f*u),heat);
            }
        }
        else
        {
            // Two ropes let it down.
            const auto screen=hud.calcScreenRect();
            const F32 seen=ramp(0.f,.12f,progress)*(1.f-ramp(.82f,1.f,progress)),y=F32(area.getCenterY()-oy);
            Hold hold(pen);
            pen.fade(seen);
            for(const F32 s:{-1.f,1.f})
            {
                const Spot p=spot(area.getCenterX()-ox+s*27.f+1.5f*std::sin(9.f*hud.mT+s),y);
                hud.rope(p.x,p.y,p.y-F32(screen.mTop-area.getCenterY())-20.f,6.f);
                pen.mid(Art::Star,p.x,p.y,12.f,15.6f);
            }
        }
        pen.finish();
    };
}
