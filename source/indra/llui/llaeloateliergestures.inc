/** Atelier button materials. Included inside AeloKeyMotion.
 * SPDX-License-Identifier: LGPL-2.1-only */
template<class Canvas>
inline void atelierGestures(Canvas& c, const Pose& p)
{
    const float w=p.w, h=p.h, s=p.s, t=p.t, u=p.click;
    const float over=p.hover*(1.f-.45f*p.press), held=p.press, hit=p.burst;
    const float light=over+.45f*held;
    // Printed HUD icons are below this pass. Keep the denser brushwork at
    // the rim and limit the opacity of light passing across the centre.
    const float wash=p.hud?.62f:1.f;
    if (p.id=="noir_studio")
    {
        // A panning projector. The lamp leads the broad pool on the stage.
        const float pan=smooth(t*2.05f);
        const float lamp=w*(.11f+.48f*pan+.19f*std::sin(2.6f*t));
        const float floorX=w*(.06f+.54f*pan+.27f*std::sin(2.6f*t-.65f));
        const float cone=(.47f-.31f*held)*s;
        for (int i=0;i<4;++i)
        {
            const float r=cone*(1.f-.22f*i);
            c.tri(lamp,0.f,floorX-r,h,floorX+r,h,0xFFE5BE,.061f*light*wash);
        }
        c.glow(lamp,1.f,.21f*s,0xFFE3BA,.79f*light);
        c.line(lamp-.07f*s,1.2f,lamp+.07f*s,1.2f,1.3f,0xFFFAE7,light);
        c.glow(floorX,h,.31f*s,0xFFC478,.37f*light);
        c.line(floorX-.63f*cone,h-1.6f,floorX+.63f*cone,h-1.6f,1.f,0xFFCF91,.81f*light);
        for (int i=0;i<4;++i)
        {
            const float v=std::fmod(t*.41f+i*.26f,1.f);
            const float x=lamp+(floorX-lamp+cone*.6f*std::sin(t+i*4.f))*v;
            c.dot(x,h*v,.72f,0xFFF0CC,.55f*light*std::sin(pi*v));
        }
        if (hit>0.f)
        {
            // The framing shutters spring apart on exposure.
            const float gap=smooth(3.6f*u);
            for (int i=0;i<2;++i)
            {
                const float y=i?h:0.f;
                const float lip=y+(i?-1.f:1.f)*s*(.05f+.22f*(1.f-gap));
                c.line(0.f,(y+lip)*.5f,w,(y+lip)*.5f,std::abs(y-lip),0x060609,.73f*hit);
                c.line(0.f,lip,w,lip,1.f,0xFFEBD3,.92f*hit);
            }
            c.glow(floorX,h*.46f,.58f*s,0xFFF7DD,.42f*hit*(1.f-gap)*wash);
        }
    }
    else if (p.id=="aura")
    {
        // Iridescent wavefronts originate at the actual point of contact.
        const float x=p.x, y=p.y;
        c.glow(x,y,(.42f-.16f*held)*s,0x954AE4,.38f*light*wash);
        for (int i=0;i<2;++i)
        {
            const float v=std::fmod(t*.66f+.5f*i,1.f);
            const float r=s*(.09f+.95f*v)*(1.f-.47f*held);
            const float a=light*std::sin(pi*v);
            const float angle=2.4f*t+pi*i;
            c.ring(x,y,r,1.5f,0x8E62EF,.36f*a);
            c.arc(x,y,r,angle,angle+2.1f,1.2f,0x4BE8F9,.81f*a);
            c.arc(x,y,r+.9f,angle+pi,angle+pi+1.9f,1.3f,0xFF85CE,.78f*a);
            c.dot(x+std::cos(angle)*r,y+std::sin(angle)*r,1.1f,0xFFFFFF,a);
        }
        if (hit>0.f)
        {
            const float ripple=s*(.07f+(w>1.6f*h?1.48f:.89f)*u*(2.f-u));
            c.ring(p.hitX,p.hitY,ripple,1.5f,0xF8FFFF,.88f*hit);
            c.ring(p.hitX,p.hitY,ripple*.69f,1.1f,0x7B42DA,.76f*hit);
            for (int i=0;i<5;++i)
            {
                const float angle=i*tau/5.f+.45f;
                const float radius=ripple*(i%2?.47f:.64f);
                c.glow(p.hitX+radius*std::cos(angle),p.hitY+radius*std::sin(angle),s*.11f,
                       i%2?0xFF77D9:0x00DFDA,.89f*hit);
            }
        }
    }
    else if (p.id=="oxblood")
    {
        // Lacquer spreads from the bottom edge. A pressure wave travels
        // through the meniscus on release, carrying its specular reflection.
        const float reach=.14f+.86f*smooth(t*2.7f);
        const float start=(w*.5f)*(1.f-reach);
        const float volume=s*(.096f+.047f*reach+.09f*held);
        const auto level=[&](float v)
        {
            const float distance=std::abs(v-.5f)*2.f;
            const float wave=std::sin(6.f*v+3.3f*t)*.028f;
            const float impulse=hit*.09f*std::cos(6.f*distance-12.f*u);
            return h-volume-s*(.09f*distance*distance+wave+impulse);
        };
        float x=start, y=level(0.f);
        for (int i=1;i<=8;++i)
        {
            const float v=.125f*i;
            const float nx=start+reach*w*v, ny=level(v);
            c.tri(x,y,x,h,nx,h,0xD30937,.55f*light);
            c.tri(x,y,nx,h,nx,ny,0xD30937,.55f*light);
            c.line(x,y,nx,ny,1.35f,0xFF728B,.7f*light);
            x=nx; y=ny;
        }
        const float glint=.5f+.32f*std::sin(3.3f*t);
        const float gx=start+reach*w*glint, gy=level(glint);
        c.glow(gx,gy,.10f*s,0xFF99AB,.95f*light);
        c.line(gx-.07f*s,gy,gx+.07f*s,gy,1.2f,0xFFF2E6,.98f*light);
        if (hit>0.f)
        {
            for (int i=0;i<3;++i)
            {
                const float v=sat(u*1.35f);
                const float dx=.5f*w+(i-1)*s*(.19f+.18f*v);
                const float dy=h-volume-s*(i==1?.43f:.26f)*4.f*v*(1.f-v);
                const float r=s*(i==1?.071f:.052f);
                c.dot(dx,dy,r,0xEF1744,.88f*hit);
                c.dot(dx-.29f*r,dy-.31f*r,r*.44f,0xFFF9EC,.91f*hit);
            }
        }
    }
    else if (p.id=="archive")
    {
        // The paper dog-ear pivots along its crease. Expose the leather
        // beneath and cast a narrow shadow onto the facing page.
        const float turn=smooth(t*3.9f);
        const float depth=s*(.09f+turn*(.22f+.038f*std::sin(t*4.f))-.055f*held);
        const float left=w-depth, flap=depth*(.72f+.20f*turn);
        c.tri(left,0.f,w,0.f,w,depth,0x5E3928,.85f*light);
        c.tri(left,0.f,w-flap-1.f,flap+2.f,w,depth,0x241912,.52f*light);
        c.tri(left,0.f,w-flap,flap,w,depth,0xF5D7A4,light);
        c.tri(left,0.f,w-.5f*depth,.5f*depth,w-flap,flap,0xFFFAE0,.72f*light);
        c.line(left,0.f,w,depth,.85f,0x8B5E40,.91f*light);
        c.line(left,0.f,w-flap,flap,1.f,0xFFF8CD,.98f*light);
        for (int i=0;i<3;++i)
        {
            const float x=w*(.19f+i*.075f);
            c.line(x,h-2.2f,x+.056f*w,h-2.2f,1.2f,i==1?0x305378:0xBB4628,
                   light*smooth(4.f*t-.36f*i));
        }
        if (hit>0.f)
        {
            // A small red cancellation stamp and three fresh ink strokes.
            const float x=.23f*s, y=h-.24f*s;
            const float r=.145f*s*(1.f+.32f*(1.f-smooth(7.f*u)));
            c.ring(x,y,r,1.25f,0xAF2D20,.95f*hit);
            c.star(x,y,.66f*r,0xB72513,.9f*hit);
            for (int i=0;i<3;++i)
            {
                const float dy=(i-1)*.079f*s;
                c.line(x+.7f*r,y+dy,x+r*(1.f+smooth(4.f*u)*(1.5f-.24f*i)),y+dy-.45f*r,
                       .95f,0x99231A,.8f*hit);
            }
        }
    }
    else if (p.id=="afterimage")
    {
        // Split the cyan and magenta channels of the painted icon into
        // staggered scan traces. On release the two halves lock together.
        for (int i=0;i<2;++i)
        {
            const unsigned tint=i?0xFF449F:0x28ECFF;
            const float sign=i?1.f:-1.f;
            const float split=.5f*w-.11f*s-.075f*s*std::sin(5.f*t+i*.62f);
            const float end=w*.5f+sign*(split-.09f*s*held);
            for (int j=0;j<3;++j)
            {
                const float v=std::fmod(t*1.16f+j*.28f+i*.14f,1.f);
                const float x=end-sign*s*.18f*v;
                const float y=h*.5f+sign*s*(.35f-.08f*j);
                const float a=light*smooth(8.f*v)*(1.f-v);
                c.line(x,y,x-sign*(.12f+.17f*v)*s,y,1.25f,tint,a);
                c.line(x,y,x,y-sign*.10f*s,.96f,tint,.74f*a);
            }
            if (hit>0.f)
            {
                const float v=smooth(u*1.9f);
                const float x=w*(.5f+sign*(1.f-v)*.47f);
                const float gap=s*(.07f+.16f*v);
                c.line(x,.09f*h,x,.5f*h-gap,2.f,tint,.92f*hit);
                c.line(x,.91f*h,x,.5f*h+gap,2.f,tint,.92f*hit);
                const float fuse=smooth((u-.24f)*3.f);
                const float y=.5f*h+sign*(.34f*s);
                c.line(.5f*w,y,.5f*w+sign*w*.44f*fuse,y,1.5f,0xFFFFFF,.95f*hit);
                c.glow(x,y,.19f*s,tint,hit);
            }
        }
    }
    else if (p.id=="milk_and_honey")
    {
        // A thick honey thread pools against the upper rim. A smaller
        // drop follows the head, stretching under its own weight.
        const float reach=.08f+.84f*smooth(2.2f*t);
        const float y=.105f*s;
        const float head=std::min(w-.195f*s,w*reach);
        c.line(.08f*w,y,head,y,.112f*s,0xDF7607,.9f*light);
        c.line(.08f*w,y-.5f,head,y-.5f,.069f*s,0xFFC344,light);
        c.line(.13f*w,y-.88f,head,y-.88f,.83f,0xFFF1A1,.93f*light);
        for (int i=0;i<2;++i)
        {
            const float x=i?head:std::min(head,w*.22f);
            if (!i && head<x+.01f*s) continue;
            const float a=i?light:light*smooth((head-x)/(.19f*s));
            const float drop=.5f+.5f*std::sin(3.7f*t+pi*i);
            const float r=s*(.065f+.023f*drop);
            const float bottom=y+s*(.08f+.109f*drop+.069f*held);
            c.tri(x-1.7f*r,y,x+1.7f*r,y,x,bottom,0xF3A315,.89f*a);
            c.line(x,y,x,bottom,r,0xF1A40A,a);
            c.dot(x,bottom,r,0xC26A03,.92f*a);
            c.dot(x,bottom-.55f,r*.91f,0xFFB923,a);
            c.dot(x-.24f*r,bottom-.42f*r,r*.45f,0xFFFFD0,a);
        }
        if (hit>0.f)
        {
            // Two interlocking cells of comb grow from the lower corner.
            for (int i=0;i<2;++i)
            {
                const float r=s*.132f*smooth(5.f*u+.35f-.42f*i);
                if (r<.05f) continue;
                const float cx=w-s*(.22f+i*.2286f), cy=h-.22f*s;
                float x=cx,previousY=cy-r;
                for (int j=1;j<=6;++j)
                {
                    const float angle=tau*j/6.f;
                    const float nx=cx+r*std::sin(angle), ny=cy-r*std::cos(angle);
                    c.line(x,previousY,nx,ny,1.32f,0xD78500,.95f*hit);
                    x=nx; previousY=ny;
                }
            }
        }
    }
    else if (p.id=="titanium")
    {
        // Cool and warm reflections cross the brushed grain at a bias.
        const float pass=smooth(t*1.95f);
        const float x=w*(.07f+pass*(.51f+.33f*std::sin(2.94f*t-.41f)));
        const float rake=s*(.42f-.22f*held);
        const auto streak=[&](float offset,float width,unsigned tint,float alpha)
        {
            const float top=x+s*offset+.5f*rake;
            c.line(top,0.f,top-rake,h,width,tint,alpha*light*wash);
        };
        streak(-.17f,.20f*s,0x2C476A,.18f);
        streak(.03f,.24f*s,0xFFFFFF,.37f);
        streak(.009f,1.4f,0xFFFFFF,.69f);
        streak(.20f,.06f*s,0xFFB47C,.37f);
        for (int i=0;i<7;++i)
        {
            const float v=.1f+i*.13f, y=v*h;
            const float tip=x+rake*(.5f-v);
            c.line(tip-.13f*s,y,tip+s*(.09f+.042f*(i%3)),y,.79f,
                   i%2?0xFFFFFF:0x324157,.27f*light*wash);
        }
        if (hit>0.f)
        {
            // Opposed machined catches recoil and return to their stops.
            const float slide=.23f*s*std::sin(11.f*u)*hit*hit*hit;
            for (int i=0;i<2;++i)
            {
                const float sign=i?1.f:-1.f;
                const float px=(i?w:0.f)-sign*(s*.10f+slide);
                const float cy=.5f*h;
                c.line(px,cy-.21f*s,px,cy+.21f*s,.086f*s,0x273240,.85f*hit);
                c.line(px,cy-.14f*s,px,cy+.14f*s,1.5f,0xFF5D00,hit);
                c.line(px,cy,px-.1f*s*sign,cy,1.f,0xF56A11,hit);
            }
        }
    }
    else if (p.id=="blush_index")
    {
        // A satin ribbon unfurls just above the hem. The sheen follows its
        // advancing fold, then diffuses across the gathered fabric.
        const float open=.07f+.86f*smooth(2.62f*t);
        const float crest=.5f+.42f*std::sin(3.85f*t);
        const auto hem=[&](float v)
        {
            return h-s*(.125f+.047f*std::sin(t*3.8f+v*tau)+.026f*held);
        };
        float x=.07f*w, y=hem(.07f);
        for (int i=1;i<=7;++i)
        {
            const float v=.07f+(open-.07f)*i/7.f;
            const float nx=w*v, ny=hem(v);
            const float shine=sat(1.f-4.9f*std::abs(v-crest));
            c.line(x,y,nx,ny,.116f*s,0xD13A78,.81f*light);
            c.line(x,y-.026f*s,nx,ny-.026f*s,.055f*s,0xFFD7EB,(.56f+.44f*shine)*light);
            x=nx; y=ny;
        }
        for (int i=0;i<3;++i)
        {
            const float v=.19f+.32f*i;
            const float pulse=.5f+.5f*std::sin(6.2f*t-2.5f*i);
            const float a=light*smooth((open-v)*9.f);
            const float cy=hem(v)-s*(.04f+.064f*pulse);
            c.glow(v*w,cy,.14f*s,0xED3F91,.54f*a);
            c.star(v*w,cy,(.042f+.081f*pulse)*s,0xFFF9FA,a);
        }
        if (hit>0.f)
        {
            // The folded end pops up as a small, two-tone heart.
            const float cx=w-.25f*s, cy=h-s*(.16f+.53f*u*(2.f-u));
            const float r=s*(.052f+.037f*std::sin(pi*u));
            c.tri(cx-1.82f*r,cy+.4f*r,cx+1.82f*r,cy+.4f*r,cx,cy+2.35f*r,0xB82060,hit);
            c.dot(cx-.86f*r,cy,r,0xB82060,hit);
            c.dot(cx+.86f*r,cy,r,0xEF427D,hit);
            c.tri(cx,cy+.41f*r,cx+1.82f*r,cy+.4f*r,cx,cy+2.35f*r,0xEF427D,hit);
            c.star(cx+.88f*r,cy-.28f*r,.68f*r,0xFFFBFD,.96f*hit);
        }
    }
}
