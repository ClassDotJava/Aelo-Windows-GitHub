/** Illustrated Premium key details. Included inside AeloKeyMotion.
 * SPDX-License-Identifier: LGPL-2.1-only */
template<class Canvas> inline void illustratedGestures(Canvas& c, const Pose& p)
{
    // Size the moving subject from the short edge, even on a wide text button.
    const float w=p.w, h=p.h, s=p.s, cx=w*.5f, cy=h*.5f;
    const float unit=std::clamp(s/32.f,.78f,1.6f);
    const float arm=std::max(p.hover,p.press), t=p.t;
    const float hit=p.burst, u=p.click;
    if(p.id=="mecha_pulse")
    {
        // The two scanner shoes converge on the chamfers. A release fires the
        // amber interlocks from the centre out and recoils the shoes.
        const float clampIn=.065f+.074f*smooth(arm)+.042f*p.press;
        const float kick=hit*std::sin(2.f*tau*u);
        for(int i=0;i<2;++i)
        {
            const float d=i?-1.f:1.f, edge=i?w:0.f;
            const float x=edge+d*s*(clampIn-.065f*kick);
            const float y=cy+s*(.13f*std::sin(t*3.2f)-.07f*p.press);
            const float power=std::max(arm,.9f*hit);
            c.line(x,cy-.22f*s,x,cy+.22f*s,2.8f*unit,0x143744,.8f*power);
            c.line(x,cy-.22f*s,x,cy+.22f*s,unit,0x40F5FF,.86f*power);
            for(int j=0;j<2;++j)
            {
                const float v=j?1.f:-1.f;
                c.line(x,cy+.22f*v*s,x+.09f*d*s,cy+.31f*v*s,1.35f*unit,0x9BFAFF,power);
                if(hit>0.f)
                {
                    const float a=cx+d*(.05f+.12f*j+.22f*smooth(u))*s;
                    c.line(a,.12f*h,a+.075f*d*s,.12f*h,2.f*unit,0xFF912B,hit);
                }
            }
            c.glow(x,y,.16f*s,0x1EEAFF,.55f*power);
            c.line(x,y-.042f*s,x,y+.042f*s,2.f*unit,0xEEFFFF,power);
        }
    }
    else if(p.id=="crimson_court")
    {
        // Light catches the gold around the medallion, then seats a cut ruby
        // between a pair of crown points on the upper finial.
        const float span=t*.98f+.7f*arm;
        for(int i=0;i<2;++i)
        {
            const float x=i?w-.5f*s:.5f*s;
            const float a=pi*(i?0.f:1.f)+1.22f*std::sin(span);
            const float radius=.438f*s;
            c.arc(x,cy,radius,a-.42f,a+.42f,2.8f*unit,0xF49930,.43f*arm);
            c.arc(x,cy,radius,a-.23f,a+.19f,1.35f*unit,0xFFEBA9,.98f*arm);
            c.star(x+radius*std::cos(a),cy+radius*std::sin(a),.105f*s,0xFFF8D5,arm);
        }
        if(hit>0.f)
        {
            const float r=(.044f+.065f*smooth(u*4.f))*s;
            const float y=.14f*s-.026f*s*std::sin(tau*u);
            for(int i=0;i<2;++i)
            {
                const float d=i?-1.f:1.f;
                const float tip=cx+d*s*(.115f+.11f*smooth(3.f*u));
                c.tri(cx,y,tip,.063f*s,tip-d*.044f*s,.181f*s,0xB26A17,hit);
                c.line(cx,y,tip,.063f*s,unit,0xFFF5B4,hit);
                c.tri(cx,y-r,cx+d*r,y,cx,y+r,i?0x78072E:0xFC284D,hit);
                c.line(cx+d*r,y,cx,y+r,unit,0xFFE28A,hit);
            }
            c.star(cx+.36f*r,y-.46f*r,.72f*r,0xFFF2DF,hit);
        }
    }
    else if(p.id=="deep_current")
    {
        // Paired plumes follow the inside of the porthole as bubbles rise.
        // An impulse sends two displaced sonar fronts through the sea glass.
        for(int i=0;i<4;++i)
        {
            const float q=std::fmod(.61f*t+.25f*i+.16f,1.f);
            const float y=h*(.8f-.62f*q);
            const float inset=s*(.21f+.072f*std::cos(tau*q)+.022f*std::sin(6.f*t+i));
            const float x=(i%2)?inset:w-inset;
            const float r=(.034f+.026f*q+.017f*(i/2))*s;
            const float light=arm*std::sin(pi*q);
            c.glow(x,y,r*2.2f,0x11DFDB,.45f*light);
            c.ring(x,y,r,.85f*unit,0x51F6EC,.79f*light);
            c.dot(x-r*.35f,y-r*.45f,.74f*unit,0xEDFFFF,light);
        }
        if(hit>0.f)
        {
            for(int i=0;i<2;++i)
            {
                const float q=sat((u-i*.17f)*1.36f);
                const float r=(.1f+.37f*q)*s;
                const float alpha=hit*(1.f-smooth((q-.8f)*5.f))*(i?smooth(q*9.f):1.f);
                for(int j=0;j<2;++j)
                {
                    const float x=j?w-.5f*s:.5f*s, a=j?-.5f*pi:.5f*pi;
                    c.arc(x,cy,r,a,a+pi,1.6f*unit,0x6CFBFF,.82f*alpha);
                    if(w>s)c.line(.5f*s,cy+(j?r:-r),w-.5f*s,cy+(j?r:-r),unit,0x94FFFF,.7f*alpha);
                }
            }
        }
    }
    else if(p.id=="velvet_hour")
    {
        // A chase of footlights. The velvet panels pull back in folds and
        // little beams fan across the stage from the two outer lamps.
        const float lift=hit*smooth(5.f*u);
        const float open=std::max(arm,hit)*(1.f-.82f*lift);
        for(int i=0;i<7;++i)
        {
            const float x=.19f*s+(w-.38f*s)*i/6.f;
            const float v=.5f+.5f*std::cos(t*6.f-i*.9f);
            const float power=std::max(arm*(.28f+.72f*v*v),hit);
            c.glow(x,.905f*h,.095f*s,0xFF9B20,.76f*power);
            c.dot(x,.905f*h,1.1f*unit,0xFFF3B6,power);
        }
        for(int i=0;i<2;++i)
        {
            const float x=i?w:0.f, d=i?-1.f:1.f;
            const float fold=x+d*s*(.07f+.078f*open+.04f*p.press);
            c.tri(x,.075f*h,fold,.075f*h,x+.044f*s*d,.84f*h,0x730D2F,.85f*open);
            c.line(fold,.1f*h,x+d*s*.042f,.8f*h,unit,0xC04E57,.8f*open);
            c.line(x+.035f*s*d,.58f*h,x+.106f*s*d,.565f*h,1.2f*unit,0xFFE286,open);
            if(hit>0.f)
            {
                const float aim=x+d*(.24f*s+u*.42f*w);
                c.tri(x+.19f*s*d,.905f*h,aim,.04f*h,aim+.16f*s*d,.04f*h,0xFFE0A2,.22f*hit);
            }
        }
    }
    else if(p.id=="glasshouse")
    {
        // A shoot climbs the antique brass rib. Each leaf opens from its
        // attachment point. A butterfly lifts off as the shoot springs back.
        float x=.11f*s,y=.84f*h;
        const float grow=std::max(arm,hit);
        for(int i=1;i<=5;++i)
        {
            const float unfurl=smooth(grow*6.f-i+.5f);
            const float bend=.017f*i*std::sin(2.8f*t-i*.22f);
            const float xx=s*(.136f+.016f*i+bend), yy=h*(.84f-.132f*i);
            const float d=(i%2)?1.f:-1.f;
            const float tipX=xx+.103f*s*d*unfurl, tipY=yy-.098f*s*unfurl;
            c.line(x,y,xx,yy,unit,0x40643C,unfurl);
            c.tri(xx,yy,tipX,tipY,tipX,yy,0x227057,unfurl);
            c.tri(xx,yy,tipX,tipY,xx,tipY,0x8EAE41,unfurl);
            c.line(xx,yy,tipX,tipY,.67f*unit,0xFFE99C,.85f*unfurl);
            x=xx;y=yy;
        }
        if(hit>0.f)
        {
            const float bx=x+(w-.39f*s)*u, by=.16f*h-.039f*s*std::sin(pi*u);
            const float flap=s*(.024f+.105f*std::abs(std::cos(9.f*u)));
            for(int i=0;i<2;++i)
            {
                const float tip=bx+(i?-flap:flap);
                c.tri(bx,by,tip,by-.103f*s,tip,by+.041f*s,0x187466,hit);
                c.tri(bx,by,tip,by+.04f*s,bx,by+.09f*s,0x8ACF86,hit);
                c.line(bx,by,tip,by-.103f*s,.87f*unit,0xFFF5BF,hit);
            }
            c.line(bx,by-.024f*s,bx,by+.093f*s,unit,0x73481A,hit);
        }
    }
    else if(p.id=="gothic_eclipse")
    {
        // The two lines of the pointed arch light up towards its keystone.
        // On release a pair of silver-edged bat wings breaks away from it.
        const float ascent=smooth(t*2.55f);
        for(int i=0;i<2;++i)
        {
            const float d=i?-1.f:1.f;
            const float side=cx-d*(cx-.085f*s), shoulder=cx-.26f*d*s;
            const float meet=side+(shoulder-side)*ascent;
            const float rise=h*(.47f-.268f*ascent);
            const float light=arm*(.85f+.15f*std::sin(t*4.f));
            c.line(side,.49f*h,meet,rise,1.65f*unit,0x9928CF,.84f*light);
            c.line(meet,rise,cx,.066f*h,1.1f*unit,0xDEC7FF,light*ascent);
            c.star(meet,rise,.108f*s,0xFFF3FF,light);
            if(hit>0.f)
            {
                const float tipX=cx+d*(.095f+.32f*smooth(2.6f*u))*s;
                const float wingY=s*(.129f+.071f*std::cos(3.7f*pi*u));
                const float joint=cx+d*.134f*s;
                c.tri(cx,.186f*s,joint,.052f*s,joint,.205f*s,0x411754,hit);
                c.tri(joint,.052f*s,tipX,wingY,joint,.162f*s,0x682090,hit);
                c.line(joint,.052f*s,tipX,wingY,unit,0xE5D7FF,hit);
            }
        }
        const float light=std::max(arm*ascent,hit);
        c.glow(cx,.13f*s,.177f*s,0xA148F9,.63f*light);
        c.arc(cx,.11f*s,.064f*s,.18f*pi,1.41f*pi,1.46f*unit,0xFDF1FF,light);
    }
    else if(p.id=="lofi_afterhours")
    {
        // Amber VU bars sit on the vertical face of the walnut key. A stylus
        // cues a tiny record on the left and the meter peaks on the downbeat.
        const float baseline=h-(p.hud?.063f:.052f)*s;
        for(int i=0;i<8;++i)
        {
            const float x=cx+(i-3.5f)*.077f*s;
            const float beat=.5f+.5f*std::sin(6.f*t-.91f*i+std::cos(9.f*t+1.2f*i));
            const float height=s*(.032f+.077f*beat+.05f*hit);
            const float light=std::max(arm*(.63f+.36f*beat),hit);
            c.line(x,baseline,x,baseline-height,1.78f*unit,0x793009,.82f*light);
            c.line(x,baseline,x,baseline-.87f*height,unit,i>5?0xFF761C:0xFFD864,light);
        }
        if(hit>0.f)
        {
            const float x=.17f*s,y=.27f*h,r=.121f*s;
            const float a=tau*u*1.46f;
            c.dot(x,y,r,0x241832,hit);
            c.arc(x,y,.74f*r,a,a+1.35f,unit,0xE0BCC0,.8f*hit);
            c.arc(x,y,.74f*r,a+pi,a+pi+1.35f,unit,0xA195AC,.65f*hit);
            c.dot(x,y,.38f*r,0xF18D32,hit);
            const float head=x+r*(1.15f-.63f*smooth(4.f*u));
            c.line(x+r,y-r,head,y+r*.23f,1.23f*unit,0xB45822,hit);
            c.dot(head,y+r*.23f,unit,0xFFF1CC,hit);
        }
    }
    else if(p.id=="sakura_daydream")
    {
        // Two-tone petals roll through the air beside the print. The branch
        // flowers from five separate, staggered buds in the lower left.
        for(int i=0;i<3;++i)
        {
            const float q=std::fmod(.52f*t+i/3.f+.09f,1.f);
            const float sway=std::sin(q*tau+i);
            const float x=(i==1?.14f*s:w-.14f*s)+.059f*s*sway;
            const float y=h*(.08f+.8f*q);
            const float light=arm*std::sin(pi*q);
            const float dx=.055f*s*sway, dy=.072f*s;
            const float halfWidth=s*(.019f+.031f*std::abs(std::cos(tau*q*1.5f+i)));
            c.tri(x-dx,y-dy,x+dx,y+dy,x+halfWidth,y,0xCE477B,.94f*light);
            c.tri(x-dx,y-dy,x+dx,y+dy,x-halfWidth,y,0xF98FA6,.95f*light);
            c.dot(x-.3f*halfWidth,y-.2f*dy,.7f*unit,0xFFF1EA,light);
        }
        if(hit>0.f)
        {
            const float x=.17f*s,y=h-.198f*s;
            c.line(.037f*s,h-.095f*s,x,y,1.15f*unit,0x934755,hit);
            for(int i=0;i<5;++i)
            {
                const float a=tau*i/5.f-1.4f;
                const float r=s*(.03f+.067f*smooth(4.5f*u-.24f*i));
                const float bx=x+r*std::cos(a), by=y+r*std::sin(a);
                c.dot(bx,by,.57f*r,0xE14474,hit);
                c.line(x,y,bx,by,.79f*r,0xFF9FAE,hit);
                c.dot(bx-.016f*s,by-.017f*s,.75f*unit,0xFFE7D7,.92f*hit);
            }
            c.dot(x,y,.039f*s,0xFFC14E,hit);
        }
    }
    else if(p.id=="velvet_senpai")
    {
        // A short string of pink pearls drapes across the rose-gold trim.
        // Pull the two loops outward, letting the satin tails fall afterwards.
        const float centerY=.126f*s;
        const float stretch=smooth(3.f*u)*hit;
        for(int i=-3;i<=3;++i)
        {
            const float q=i/3.f;
            const float x=cx+q*(cx-.188f*s);
            const float y=centerY+.127f*s*q*q+.026f*s*std::sin(t*3.3f-q*1.4f);
            const float pearl=.044f*s*(1.f-.13f*std::abs(q));
            const float lit=.5f+.5f*std::cos(4.4f*t-.76f*i);
            const float opacity=arm*(1.f-.62f*stretch);
            c.dot(x,y,pearl,0xA23D59,opacity);
            c.dot(x-.23f*pearl,y-.25f*pearl,pearl*(.46f+.34f*lit),0xFFFAEF,opacity);
        }
        if(hit>0.f)
        {
            for(int i=0;i<2;++i)
            {
                const float d=i?-1.f:1.f;
                const float tip=cx+d*(.042f+.164f*smooth(u*4.f))*s;
                const float tail=cx+d*s*(.102f+.027f*std::sin(2.f*pi*u));
                const float y=centerY+s*(.027f+.102f*smooth(3.3f*u-.48f));
                c.tri(cx,centerY,cx+d*.049f*s,centerY,tail,y,0xB62658,hit);
                c.tri(cx,centerY,tip,.05f*s,tip,.187f*s,0xDA4778,hit);
                c.line(cx,centerY,tip,.083f*s,1.14f*unit,0xFFABBE,hit);
            }
            c.dot(cx,centerY,.054f*s,0xFFF3EA,hit);
            c.star(cx,centerY,.102f*s,0xFFFFFF,.72f*hit);
        }
    }
    else if(p.id=="static_hearts")
    {
        // A split phosphor heart beats at the edge of the tube. The horizontal
        // sync slips in opposite directions on release, with RGB separation.
        const float beat=.5f+.5f*std::cos(7.f*t);
        const float r=s*(.054f+.014f*beat*beat);
        const float x=.18f*s,y=.24f*s;
        const float brightness=std::max(arm,hit);
        c.glow(x,y,r*2.65f,0xFF007C,.63f*brightness);
        for(int i=0;i<2;++i)
        {
            const float d=i?-1.f:1.f;
            const float a=x+d*(.86f*r+.043f*s*hit);
            const float b=y+d*(.53f*r*beat+.053f*s*hit);
            const unsigned tint=i?0xFF51CB:0xFF91DA;
            c.dot(a,b,.87f*r,tint,brightness);
            c.tri(a-d*.86f*r,b+1.68f*r,a-d*.86f*r,b,a+d*.86f*r,b,tint,brightness);
            const float q=std::fmod(t*.68f+i*.5f,1.f);
            const float track=h*(.08f+.79f*q);
            c.line(w-.19f*s,track,w-.05f*s,track,unit,0xFF54D4,arm*std::sin(pi*q));
        }
        if(hit>0.f)
        {
            for(int i=0;i<5;++i)
            {
                const float d=(i%2)?1.f:-1.f;
                const float offset=.067f*s*std::sin(17.f*u+2.6f*i);
                const float a=(d>0.f?.09f*s:w-.09f*s)+offset;
                const float b=h*(.37f+.11f*i);
                const float end=a+d*(.12f*s+.21f*w*(1.f-u));
                c.line(a,b,end,b,1.48f*unit,0xFF0778,.76f*hit);
                c.line(a-offset,b+unit,end-offset,b+unit,unit,0x72F6FF,.65f*hit);
            }
        }
    }
    else if(p.id=="seaside_reverie")
    {
        // A turquoise swell rolls along the porcelain lip. Its white cap
        // crests under the pointer and throws a little ballistic spray.
        const float shore=std::clamp(p.x,.19f*s,w-.19f*s);
        const float breaking=hit*std::sin(pi*u);
        const float strength=std::max(arm,hit);
        float x0=.1f*s, y0=.886f*h;
        for(int i=1;i<=12;++i)
        {
            const float q=i/12.f;
            const float x=.1f*s+q*(w-.2f*s);
            const float swell=std::sin(tau*q*1.7f-4.55f*t);
            const float y=.889f*h-s*std::sin(pi*q)*(.045f*swell+.108f*breaking*sat(1.f-std::abs(x-shore)/(.35f*s)));
            c.line(x0,y0,x,y,2.6f*unit,0x16848E,.82f*strength);
            c.line(x0,y0-unit,x,y-unit,.89f*unit,0xEEFFFF,(.66f+.32f*swell)*strength);
            x0=x;y0=y;
        }
        if(hit>0.f)
        {
            for(int i=-2;i<=2;++i)
            {
                const float height=.28f-.076f*std::abs(i);
                const float travel=std::min(.32f*s,(i<0?shore:w-shore)-.058f*s);
                const float x=shore+.5f*travel*i*u;
                const float y=h-.136f*s-height*s*4.f*u*(1.f-u);
                c.dot(x,y,(1.4f-.24f*std::abs(i))*unit,i%2?0x10B9BB:0xFFFFFF,hit);
            }
        }
    }
    else if(p.id=="cozy_breeze")
    {
        // The wooden chime hangs from three pins. The striker moves first,
        // then the two outer tubes lag with different periods.
        const float origin=w-.214f*s;
        const float power=std::max(arm,hit);
        c.line(origin-.091f*s,.185f*s,origin+.091f*s,.185f*s,1.24f*unit,0x91632F,power);
        for(int i=-1;i<=1;++i)
        {
            const float angle=.157f*std::sin((3.5f+i*.22f)*t-.48f*i)+
                .34f*hit*std::sin(10.f*u-i*.63f);
            const float x=origin+i*.077f*s, y=.185f*s;
            const float len=(i?.19f+.034f*i:.257f)*s;
            const float dx=len*std::sin(angle),dy=len*std::cos(angle);
            c.line(x,y,x+dx,y+dy,.75f*unit,0x715124,power);
            c.line(x+dx*.32f,y+dy*.32f,x+dx,y+dy,1.73f*unit,i?0x628342:0xB5783F,power);
            c.dot(x+dx,y+dy,unit,0xFFD780,power);
        }
        if(hit>0.f)
        {
            const float x=.192f*s+u*(w-.356f*s);
            const float y=s*(.206f-.074f*std::sin(pi*u));
            const float lift=s*.095f*std::sin(13.f*u);
            c.line(x-.112f*s,y,x+.09f*s,y-.018f*s,1.62f*unit,0x533C29,hit);
            c.tri(x-.084f*s,y,x+.045f*s,y,x-.042f*s,y+lift,0x4B5739,hit);
            c.tri(x-.054f*s,y,x+.034f*s,y,x-.094f*s,y-lift,0x859753,hit);
            c.line(x-.117f*s,y,x-.175f*s,y-.04f*s,unit,0x533C29,hit);
            c.line(x-.117f*s,y,x-.162f*s,y+.05f*s,unit,0x533C29,hit);
        }
    }
    else if(p.id=="dreem")
    {
        // Crystal stars drift through little lilac cloud banks. A release
        // traces a shooting star in two colours above the sleeping clouds.
        for(int i=0;i<2;++i)
        {
            const float x=i?w-.156f*s:.153f*s;
            const float y=h-(i?.24f:.174f)*s+.022f*s*std::sin(2.6f*t+i*2.1f);
            const float v=.5f+.5f*std::cos(t*3.95f+pi*i);
            const float radius=s*(.069f+.02f*hit);
            c.dot(x,y,radius*1.27f,0x9D82D0,.71f*arm);
            c.dot(x-.74f*radius,y,.82f*radius,0xD4B7EE,arm);
            c.dot(x+.72f*radius,y,.78f*radius,0xE1CAFD,arm);
            c.dot(x,y-.45f*radius,radius,0xFFF6FF,.93f*arm);
            const float sy=y-(.19f+.086f*v)*s;
            c.star(x,sy,(.081f+.037f*v)*s,0x8853BD,arm);
            c.star(x,sy,.059f*s,0xFFFFED,arm);
        }
        if(hit>0.f)
        {
            const float q=1.f-(1.f-u)*(1.f-u);
            const float x=w-.148f*s-q*(w-.296f*s);
            const float y=s*(.245f-.158f*std::sin(pi*q));
            const float tail=std::min(w-.05f*s,x+.336f*s);
            c.tri(x,y-.063f*s,x,y+.063f*s,tail,y+.07f*s,0x9460C7,hit);
            c.line(x,y,tail,y+.075f*s,unit,0xFFECCA,hit);
            c.glow(x,y,.17f*s,0xCBC0FF,.76f*hit);
            c.star(x,y,.137f*s,0x8E6DC3,hit);
            c.star(x,y,.094f*s,0xFFFFFF,hit);
        }
    }
}

// Small silhouettes above a painted key. The caller turns each local drawing
// around its centre, so the colours and moving parts stay registered in flight.
template<class Brush> inline void illustratedFlourish(Brush& c, std::string_view id, float r, float q, float impulse)
{
    const float x=2.f*r, y=x, fan=std::sin(pi*q);
    if (id=="lofi_afterhours")
    {
        // A pair of joined eighth notes, with a warm edge from the VU lamps.
        c.glow(x,y,1.25f*r,0xFF8239,.6f);
        for (int i=0;i<2;++i)
        {
            const float bx=x+(.69f*i-.36f)*r, by=y+(.54f-.19f*i)*r;
            c.line(bx,by,bx,by-1.1f*r,.22f*r,0xFFF497,1.f);
            c.dot(bx-.17f*r,by,.30f*r,0xFFF497,1.f);
        }
        c.line(x-.46f*r,y-.55f*r,x+.43f*r,y-.77f*r,.35f*r,0xFFF7B1,1.f);
    }
    else if (id=="glasshouse")
    {
        const float unfold=r*(.19f+.23f*fan+.04f*impulse);
        for (float side : {-1.f,1.f})
        {
            float ax=x-.77f*r, ay=y+.77f*r;
            for (int j=1;j<=6;++j)
            {
                const float t=j/3.f-1.f, curl=side*unfold*(1.f-t*t);
                const float bx=x+.77f*r*t+curl, by=y-.77f*r*t+curl;
                c.tri(x,y,ax,ay,bx,by,side<0.f?0xB9DF65:0x52823D,1.f);
                ax=bx; ay=by;
            }
        }
        c.line(x-.8f*r,y+.8f*r,x+.64f*r,y-.64f*r,.16f*r,0xFFFBBC,1.f);
    }
    else if (id=="static_hearts")
    {
        // The five-point phosphor star briefly loses horizontal sync.
        const float shift=impulse*.3f*r*std::sin(21.f*q);
        c.line(x-.89f*r+shift,y,x+.9f*r+shift,y,.23f*r,0x72F6FF,impulse);
        for (int i=0;i<5;++i)
        {
            const float a=tau*.2f*i+pi, dx=.48f*r*std::cos(a), dy=.48f*r*std::sin(a);
            c.tri(x-dx+.35f*dy,y-dy-.35f*dx,x+dx+.35f*dy,y+dy-.35f*dx,
                  x-2.f*dy-shift,y+2.f*dx,0xFF74CE,1.f);
        }
        c.star(x,y,.55f*r,0xFFE7FB,.9f);
    }
    else if (id=="mecha_pulse")
    {
        // Nested locking chevrons separate as the scanner unloads.
        for (int i=0;i<2;++i)
        {
            const float top=y+r*(-.7f+i*(.52f+.19f*impulse));
            for (float side : {-1.f,1.f})
                c.line(x,top,x+side*.73f*r,top+.5f*r,.3f*r,i?0xFF912B:0x86FCFF,1.f);
        }
    }
    else if (id=="crimson_court")
    {
        c.tri(x,y-r,x-.72f*r,y,x,y+r,0xFF5371,1.f);
        c.tri(x,y-r,x+.72f*r,y,x,y+r,0xAA083A,1.f);
        c.line(x-.72f*r,y,x,y-r,.2f*r,0xFFDC79,1.f);
        c.star(x-.33f*r,y-.55f*r,r*(.25f+.43f*fan),0xFFFFD5,1.f);
    }
    else if (id=="deep_current")
    {
        const float rim=(.47f+.24f*fan+.09f*impulse)*r;
        c.ring(x,y,rim,.19f*r,0x68FFFF,.88f);
        c.arc(x,y,rim*.68f,pi,1.6f*pi,.25f*r,0xEEFFFF,1.f);
        c.dot(x+.72f*r,y-.63f*r,.19f*r,0x94FFFF,.9f);
    }
    else if (id=="velvet_hour")
    {
        // Reflections follow the changing angle of the stage lights.
        c.tri(x,y+.8f*r,x-.74f*r,y-.73f*r,x+.74f*r,y-.73f*r,0xFFA545,.39f);
        c.glow(x,y,.91f*r,0xFFAA31,.92f);
        c.star(x,y,(.5f+.48f*fan)*r,0xFFF8C3,1.f);
    }
    else if (id=="gothic_eclipse")
    {
        const float flap=r*(.43f*std::sin(17.f*q)-.31f);
        for (float side : {-1.f,1.f})
        {
            const float tip=x+side*r;
            c.tri(x,y,tip,y+flap,x+.39f*side*r,y+.41f*r,0x882DBC,1.f);
            c.line(x,y,tip,y+flap,.18f*r,0xE5D7FF,1.f);
        }
        c.tri(x-.32f*r,y-.21f*r,x+.32f*r,y-.21f*r,x,y+.7f*r,0x441657,1.f);
    }
    else if (id=="sakura_daydream")
    {
        const float spread=r*(.38f+.23f*std::abs(std::cos(5.f*q)));
        for (float side : {-1.f,1.f})
        {
            c.dot(x+.49f*side*spread,y-.26f*r,.7f*spread,side<0?0xFF9AB6:0xFFE1DC,1.f);
            c.tri(x,y+.86f*r,x+side*spread,y-.23f*r,x,y-.26f*r,0xFFC1D0,1.f);
        }
    }
    else if (id=="velvet_senpai")
    {
        for (float side : {-1.f,1.f})
        {
            const float tip=x+side*r*(.66f+.24f*fan);
            c.tri(x,y,tip,y-.55f*r,tip,y+.37f*r,0xFF86AC,1.f);
            c.line(x,y,tip,y-.55f*r,.17f*r,0xFFF3EA,1.f);
            c.line(x,y,tip,y+.37f*r,.18f*r,0xA23D59,1.f);
        }
        c.dot(x,y,.3f*r,0xFFF2D7,1.f);
    }
    else if (id=="seaside_reverie")
    {
        const float wing=(.28f+.36f*std::sin(10.f*q))*r;
        for (float side : {-1.f,1.f})
        {
            c.line(x,y+.23f*r,x+.49f*side*r,y-wing,.26f*r,0xF5FFFF,1.f);
            c.line(x+.49f*side*r,y-wing,x+side*r,y-.7f*wing,.18f*r,0xB3EFF5,1.f);
        }
    }
    else if (id=="cozy_breeze")
    {
        const float bend=.21f*std::sin(7.f*q);
        for (int i=0;i<2;++i)
            c.arc(x+.16f*r,y+r*(bend+.45f*i-.18f),r*(.62f-.23f*i),-.93f*pi,-.09f*pi,
                  .22f*r,i?0xFEE2A1:0xACDC85,1.f);
    }
    else if (id=="dreem")
    {
        c.tri(x,y-.6f*r,x-.4f*r,y,x+.85f*r,y+.83f*r,0xC6ABFF,.8f);
        c.glow(x-.18f*r,y-.23f*r,r,0xB097FF,.8f);
        c.star(x-.18f*r,y-.23f*r,.83f*r,0xFFF9DF,1.f);
    }
}
