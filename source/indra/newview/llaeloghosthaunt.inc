// SPDX-License-Identifier: LGPL-2.1-only
// Paint Wisp in the same layer as the window so overlapping windows occlude
// the flight naturally. Only the original floater owns input and focus.
void Hud::hauntWindows()
{
    using Phase = AeloOriginMotion::HauntedWindows::Phase;
    auto& link = AeloOriginMotion::haunt;
    link.hud = LLView::getHandle();
    link.tick = AeloWindowMotion::clock.frame;
    link.moving = mMotion && !mQuiet && !overlayOpen() && !mSight && !mHolding &&
                  available() && mW >= 440 && mH >= 340;
    link.paint = [](LLView& owner, Phase phase, const LLRect& area, F32 progress)
    {
        auto& hud = static_cast<Hud&>(owner);
        const auto origin = gGL.getUITranslation();
        const S32 ox = ll_round(origin.mV[VX]), oy = ll_round(origin.mV[VY]);
        if (phase == Phase::Spirit)
        {
            // This badge is window-local. Both the body and its glow follow
            // the draggable title strip, even with left-handed controls.
            const S32 x = area.getCenterX(), y = area.getCenterY();
            const S32 size = llclamp(area.getHeight(), 16, 29);
            const F32 t = AeloOriginMotion::haunt.animated() ? hud.mTime : 0.f;
            S32 mx = 0, my = 0;
            LLUI::getInstance()->getMousePositionScreen(&mx, &my);
            const bool hot = area.pointInRect(mx-ox,my-oy);
            const S32 bob = t > 0.f ? ll_round(1.65f*std::sin(t*3.4f+ox*.021f)) : 0;
            hud.light(x,y,38,hot?.8f:.29f);
            hud.phantom(x,y+bob,size,hot?1.f:.28f,hot);
            hud.sparkle(x+12,y+4-bob,hot?11:7,hot?1.f:.63f);
            return;
        }
        const auto screen = hud.calcScreenRect();
        if (screen.getWidth()<100 || screen.getHeight()<100) return;
        if (phase == Phase::Release)
        {
            // A travelling front of sparks follows the disintegrating rows.
            // The local photo roll and the shared transition surface are separate.
            for (S32 i = 0; i < 25; ++i)
            {
                const F32 delay = .29f*F32((i*17)%29)/28.f;
                const F32 u = llclamp((progress-delay)/.58f,0.f,1.f);
                if (u <= 0.f || u >= 1.f) continue;
                const F32 heat = std::sin(u*F_PI);
                const F32 across = F32((i*7)%25)/24.f;
                const S32 x = area.mLeft+ll_round(across*area.getWidth()+heat*21.f*std::sin(2.3f*i));
                const S32 y = area.mBottom+ll_round(area.getHeight()*F32((i*13)%27)/26.f+u*72.f);
                if (!screen.pointInRect(x,y)) continue;
                if (i%3 == 0) hud.light(x-ox,y-oy,39,heat*.52f);
                hud.sparkle(x-ox,y-oy,7+ll_round(heat*F32(6+i%7)),heat);
            }
            return;
        }

        // A damped window drive has a long tail. Use it for the flight back
        // to the lens, leaving the actual window fully interactive throughout.
        const F32 p = 1.f-std::pow(llclamp(1.f-progress,0.f,1.f),.38f);
        const auto ease = AeloWindowMotion::smooth;
        const F32 landing = ease(p/.38f)*(1.f-ease((p-.53f)/.31f));
        const F32 perch = ease(hud.mFlight);
        const S32 homeX = screen.mLeft+ll_round(hud.mW*.5f*(1.f-perch)+hud.mPerchX*perch);
        const S32 homeY = screen.mBottom+ll_round(96.f*(1.f-perch)+hud.mPerchY*perch);
        const S32 pinX = llclamp(area.getCenterX(),screen.mLeft+38,screen.mRight-38);
        const S32 pinY = llclamp(area.getCenterY(),screen.mBottom+36,screen.mTop-10);
        const S32 above = llmin(pinY+34,screen.mTop-33);
        const auto flight = [&](F32 u, S32& x, S32& y)
        {
            const F32 k = ease(u/.38f)*(1.f-ease((u-.53f)/.31f));
            const F32 arc = std::sin(F_PI*k);
            const F32 side = u < .5f ? -1.f : 1.f;
            x = llclamp(homeX+ll_round(k*(pinX-homeX)+side*arc*74.f),screen.mLeft+32,screen.mRight-32);
            y = llclamp(homeY+ll_round(k*(above-homeY)+arc*52.f),screen.mBottom+32,screen.mTop-32);
        };
        S32 x=0, y=0;
        flight(p,x,y);
        if (landing > .6f)
        {
            const F32 glow = ease((landing-.6f)*2.5f);
            for (S32 side : {-1,1})
            {
                const S32 end = pinX+side*27;
                gl_line_2d(x-ox,y-oy-8,end-ox,pinY-oy,fade(mint,.68f*glow));
                hud.sparkle(end-ox,pinY-oy,18,glow);
            }
        }
        for (S32 i=1; i<=5; ++i)
        {
            S32 trailX=0, trailY=0;
            flight(llmax(0.f,p-i*.021f),trailX,trailY);
            if (std::abs(trailX-x)+std::abs(trailY-y)>18)
                hud.sparkle(trailX-ox,trailY-oy,17-2*i,1.f-.14f*i);
        }
        hud.phantom(x-ox,y-oy,63-ll_round(15.f*landing),landing,landing>.95f);
    };
}
