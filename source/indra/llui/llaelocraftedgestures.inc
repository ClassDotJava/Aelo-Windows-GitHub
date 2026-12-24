/** Small reactions for the illustrated and tailored Premium controls.
 * SPDX-License-Identifier: LGPL-2.1-only
 * Included in AeloKeyMotion. Keep ornaments on the edge of the reading well.
 */
template<class Canvas>
inline void craftedGestures(Canvas& c, const Pose& p)
{
    const float w=p.w, h=p.h, s=p.s;
    const float t=p.t, a=std::max(p.hover,p.press), k=p.press;
    const float u=p.click, b=p.burst;
    const float rise=1.f-(1.f-u)*(1.f-u);
    const float inset=s*.105f;
    if (p.id=="moonveil")
    {
        // The two horns of a silver crescent grow towards a moving star.
        const float x=w-.205f*s, y=.5f*h;
        const float angle=.43f*std::sin(2.4f*t)-.42f*k;
        const float r=s*(.103f+.033f*a-.02f*k);
        const float tip=1.1f+.95f*a;
        c.arc(x,y,r,angle-tip,angle+tip,.075f*s,0x3B3243,.78f*a);
        c.arc(x,y,r+.017f*s,angle-tip,angle+tip,.026f*s,0xFFFBF2,a);
        const float sx=x+r*std::cos(angle-tip), sy=y+r*std::sin(angle-tip);
        c.glow(sx,sy,.13f*s,0xB9C8F9,.4f*a);
        c.star(sx,sy,.075f*s,0xFFFFFF,a);
        if (b>0.f)
        {
            // A lunar moth unfolds, then beats its wings as it lifts away.
            const float mx=w*.5f, my=(.255f-.145f*rise)*s;
            const float span=(.042f+.15f*rise-.037f*std::cos(2.f*tau*u))*s;
            for (int side : {-1,1})
            {
                const float dx=float(side)*span;
                c.tri(mx,my,mx+dx,my-.077f*s,mx+dx*.61f,my+.04f*s,0x423D56,.88f*b);
                c.tri(mx,my,mx+.60f*dx,my+.044f*s,mx+.24f*dx,my+.084f*s,0x756385,.85f*b);
                c.line(mx,my,mx+dx,my-.077f*s,.026f*s,0xF6F3FF,b);
                c.dot(mx+.59f*dx,my-.005f*s,.019f*s,0xE2E6FF,b);
                c.star(mx+dx*(1.f+rise),my+.16f*s*rise,.056f*s,0xE6EBFF,b);
            }
        }
    }
    else if (p.id=="contact_sheet")
    {
        // A focus finder latches onto the two corners of the proof.
        const float gutter=(.23f-.092f*a+.033f*k+.022f*std::cos(3.1f*t))*s;
        for (int side : {-1,1})
        {
            const float sign=float(side);
            const float x=side>0?gutter:w-gutter, y=side>0?gutter:h-gutter;
            c.line(x,y,x+.138f*s*sign,y,.046f*s,0xAC2D12,.93f*a);
            c.line(x,y,x,y+.132f*s*sign,.046f*s,0xAC2D12,.93f*a);
            c.dot(x+.078f*s*sign,y+.078f*s*sign,.023f*s,0x35291F,a);
        }
        const float focus=.5f*w+(.5f*w-.32f*s)*std::sin(3.1f*t)*(1.f-k);
        c.line(focus-.041f*s,gutter,focus+.041f*s,gutter,.031f*s,0xAF1407,.85f*a);
        if (b>0.f)
        {
            // Advance one film frame. Sprockets stop under the brass tab.
            const float x=w-inset;
            c.line(x,.20f*h,x,.8f*h,s*.105f,0x312419,.92f*b);
            for (int j=0;j<5;++j)
            {
                const float y=(.2f+.6f*std::fmod(.2f*float(j)+1.f-rise,1.f))*h;
                c.line(x-.022f*s,y,x+.022f*s,y,.052f*s,0xFFF1CF,b);
            }
            c.line(x-.057f*s,.25f*h,x+.035f*s,.25f*h,.061f*s,0xDA8934,b);
            c.glow(.24f*s,.19f*s,s*.41f,0xFFD08F,.85f*b*(1.f-rise));
        }
    }
    else if (p.id=="arcade_cabinet")
    {
        // The paddle follows a bouncing ball along the cabinet's bottom lip.
        const float phase=std::fmod(t*1.7f,1.f);
        const float mx=.5f*w+(.5f*w-.26f*s)*std::sin(t*3.05f);
        const float y=h-(.11f-.032f*k)*s;
        const float ball=y-(.07f+.43f*phase*(1.f-phase)*(1.f-k))*s;
        c.line(mx-.127f*s,y+.029f*s,mx+.127f*s,y+.029f*s,.059f*s,0x251045,.9f*a);
        c.line(mx-.125f*s,y,mx+.125f*s,y,.048f*s,0x4DFBFF,a);
        c.dot(mx,ball,.064f*s,0x822779,a);
        c.dot(mx,ball,.041f*s,0xFFF896,a);
        if (b>0.f)
        {
            // A coin flips on its vertical axis with a foreshortened stripe.
            const float x=w*.5f, cy=(.24f-.16f*4.f*u*(1.f-u))*s;
            const float face=.024f+.069f*std::abs(std::cos(1.6f*tau*u));
            for (int i=-2;i<=2;++i)
            {
                const float dy=.038f*s*float(i);
                const float r=s*face*(1.f-.12f*float(i*i));
                c.line(x-r,cy+dy,x+r,cy+dy,.043f*s,i<0?0xFFF882:0xFFA008,b);
            }
            c.line(x,cy-.041f*s,x,cy+.044f*s,.023f*s,0xA44212,b);
            for (int side : {-1,1})
            {
                const float dx=float(side)*(.13f+.22f*rise)*s;
                c.line(x+dx,cy,x+dx*1.17f,cy,.048f*s,0xFC45BA,b);
                c.dot(x+.79f*dx,cy+.12f*s,.029f*s,0x6CFFFF,b);
            }
        }
    }
    else if (p.id=="paper_district")
    {
        // Each folded townhouse stands up on its own hinge.
        const float start=.5f*w-.185f*s;
        for (int j=0;j<3;++j)
        {
            const float lift=smooth(1.5f*a-.25f*float(j))*(1.f-.32f*k);
            const float x=start+.185f*s*float(j);
            const float base=h-.059f*s;
            const float hinge=.016f*std::sin(4.1f*t-1.25f*float(j));
            const float y=base-lift*((j==1?.126f:.08f)+hinge)*s;
            c.line(x,base,x,y,.133f*s,0xB98756,.8f*lift);
            c.line(x-.016f*s,base,x-.016f*s,y,.11f*s,0xFFF2CB,lift);
            c.tri(x-.09f*s,y,x,y-.076f*s*lift,x+.087f*s,y,j==1?0xD1481A:0x203D60,lift);
            c.dot(x-.022f*s,y+.04f*s,.017f*s,0xF78F2F,lift*(.72f+.28f*std::sin(3.f*t+float(j))));
        }
        if (b>0.f)
        {
            const float x=.32f*s+(w-.53f*s)*smooth(u);
            const float y=(.19f-.088f*std::sin(pi*u))*s;
            c.line(x-.28f*s,y+.072f*s,x-.49f*s,y+.126f*s,.02f*s,0xCF673D,.69f*b);
            c.tri(x,y,x-.236f*s,y-.066f*s,x-.163f*s,y+.045f*s,0x284667,b);
            c.tri(x,y,x-.149f*s,y+.119f*s,x-.163f*s,y+.045f*s,0xE9562C,b);
            c.line(x,y,x-.163f*s,y+.045f*s,.026f*s,0xFFF8DB,b);
        }
    }
    else if (p.id=="sample_room")
    {
        // Baste a rose-thread seam. The needle rocks through the cloth.
        const float y=h-.107f*s, pitch=(w-.38f*s)/7.f;
        const float through=.5f-.5f*std::cos(3.3f*t);
        const float stroke=7.f*through;
        const float x=.19f*s+pitch*stroke, z=.063f*s*std::sin(tau*stroke)*(1.f-k);
        for (int j=0;j<7;++j)
        {
            const float px=.19f*s+pitch*float(j);
            const float stitch=smooth(stroke-float(j));
            c.line(px,y,px+.66f*pitch,y,.037f*s,0xBC4260,(.29f+.66f*stitch)*a);
        }
        const float tip=x+.114f*s, end=y-z-.07f*s;
        c.line(x,y,tip,end,.058f*s,0x504848,.82f*a);
        c.line(x,y-.016f*s,tip,end-.016f*s,.024f*s,0xF7FFFF,a);
        c.dot(tip,end-.01f*s,.015f*s,0x7D3943,a);
        if (b>0.f)
        {
            const float joint=.5f*w, spread=(.014f+.089f*std::abs(std::cos(pi*rise)))*s;
            for (int side : {-1,1})
            {
                const float dy=float(side)*spread;
                c.ring(joint-.123f*s,y-.043f*s-.63f*dy,.041f*s,.025f*s,0x572C32,b);
                c.line(joint-.087f*s,y-.043f*s-.56f*dy,joint+.17f*s,y-.043f*s+dy,.039f*s,0x474952,b);
                c.line(joint,y-.053f*s,joint+.17f*s,y-.053f*s+dy,.02f*s,0xE9F7FF,b);
                const float dx=float(side)*s;
                c.line(joint+.22f*dx,y,joint+dx*(.06f+.12f*smooth(2.f*rise-1.f)),y-.06f*s*rise,.038f*s,0xBE1945,b);
            }
            c.dot(joint,y-.043f*s,.033f*s,0xDFAA56,b);
        }
    }
    else if (p.id=="night_service")
    {
        // Passing carriage windows under the fixed steel station canopy.
        const float y=.111f*s, span=w-.4f*s;
        c.line(.20f*s,y,w-.2f*s,y,.105f*s,0x19212A,.9f*a);
        for (int j=0;j<7;++j)
        {
            const float q=std::fmod(t*.52f+float(j)/7.f,1.f);
            const float x=s*.2f+q*span;
            const float light=a*smooth(q*10.f)*smooth((1.f-q)*10.f);
            c.line(x-.036f*span,y,x+.036f*span,y,.047f*s,j==1?0xFFEFD0:0xFFAA38,light);
            if (j==1) c.glow(x,y,.14f*s,0xFFAA38,.58f*light);
        }
        c.dot(.19f*s,y,.04f*s,k>.4f?0x50E1A4:0xFF542E,a);
        if (b>0.f)
        {
            // Stamp the ticket one hole at a time. The signal turns green.
            const float x=w-.126f*s;
            for (int j=0;j<5;++j)
            {
                const float stamp=b*smooth((u-.094f*float(j))*16.f);
                const float cy=h*(.26f+.12f*float(j));
                c.dot(x,cy+.016f*s,.04f*s,0xFFF1BA,stamp);
                c.dot(x,cy,.036f*s,0x402613,stamp);
            }
            c.glow(.19f*s,y,.216f*s,0x36FFAE,.75f*b);
            c.dot(.19f*s,y,.043f*s,0xA8FFCE,b);
        }
    }
    else if (p.id=="kitty_hotline")
    {
        // The little pink handset teeters between its two cradle stops.
        const float x=.5f*w, y=(.126f+.045f*k)*s;
        const float tilt=.31f*std::sin(t*17.f)*smooth(.9f-std::cos(t*5.f))*(1.f-k);
        c.arc(x,y+.184f*s,.203f*s,1.5f*pi-.73f+tilt,1.5f*pi+.73f+tilt,.052f*s,0xAE1553,a);
        for (int side : {-1,1})
        {
            const float phi=.73f*float(side)+tilt;
            const float tip=x+.203f*s*std::sin(phi), end=y+.184f*s-.203f*s*std::cos(phi);
            c.line(tip-.027f*s,end,tip+.027f*s,end,.082f*s,0x9B0D54,a);
            c.line(tip-.022f*s,end-.016f*s,tip+.022f*s,end-.016f*s,.045f*s,0xFF76AD,a);
            c.dot(tip-.013f*s,end-.028f*s,.014f*s,0xFFF4DF,a);
            const float dir=float(side);
            const float signal=a*(.49f+.47f*std::sin(17.f*t));
            c.line(x+.23f*s*dir,y,x+.272f*s*dir,y-.045f*s,.034f*s,0xEB3075,signal);
        }
        if (b>0.f)
        {
            for (int side : {-1,1})
            {
                const float cx=side<0?.158f*s:w-.158f*s;
                const float cy=(.71f-.403f*rise+.043f*std::sin(tau*u)*float(side))*h;
                const float r=(.036f+.025f*std::sin(pi*u))*s;
                c.dot(cx-.79f*r,cy,r,0xF81768,b);
                c.dot(cx+.79f*r,cy,r,0xF81768,b);
                c.tri(cx-1.72f*r,cy+.39f*r,cx+1.72f*r,cy+.39f*r,cx,cy+2.32f*r,0xD71664,b);
                c.dot(cx-.90f*r,cy-.32f*r,.36f*r,0xFFFFFF,b);
            }
        }
    }
    else if (p.id=="chromaforge")
    {
        // Opposing facets bend around a travelling band of liquid chrome.
        for (int side : {-1,1})
        {
            const float sign=float(side);
            const float x=side>0?.109f*s:w-.109f*s;
            const float wave=.5f+.24f*std::sin(3.8f*t+float(side));
            const float dx=sign*s*(.075f+.044f*std::sin(4.1f*t)-.027f*k);
            const float y=h*wave;
            c.tri(x,.20f*h,x+dx,y,x,.80f*h,0x575499,.86f*a);
            c.tri(x,.20f*h,x+dx,y,x-.045f*s*sign,y+.064f*s,0xB1F3FF,.9f*a);
            c.line(x+dx,y,x,.80f*h,.034f*s,0x5C21D1,.86f*a);
            c.line(x,.20f*h,x+dx,y,.033f*s,0xFFFFFF,a);
            c.star(x+dx,y,.061f*s,0xF2FBFF,a);
        }
        if (b>0.f)
        {
            // A prism splits into three spectral blades across the bevel.
            const float from=.5f*w, edge=h-.13f*s;
            for (int j=0;j<3;++j)
            {
                const unsigned hue=j==0?0x1DE7F3:j==1?0x575AFE:0xB546F3;
                const float delta=.052f*s*float(j-1), reach=(.5f*w-.13f*s)*smooth(1.4f*rise-.15f*float(j));
                c.tri(from-.13f*s,edge+.043f*s,from+.13f*s,edge-.06f*s,from+reach,edge+delta,hue,.79f*b);
                c.tri(from-.13f*s,edge+.043f*s,from+.13f*s,edge-.06f*s,from-reach,edge-delta,hue,.79f*b);
            }
        }
    }
    else if (p.id=="lumen_grove")
    {
        // Fronds unfurl in pairs from a bent stem. A firefly follows the tip.
        const float x=w-.121f*s, y=.775f*h;
        const float reach=(.48f*a-.07f*k)*h;
        const float dx=.051f*s*std::sin(3.1f*t);
        c.line(x,y,x+dx,y-reach,.032f*s,0x24482B,a);
        for (int j=1;j<=4;++j)
        {
            const float along=float(j)*.2f, leaf=smooth(1.7f*a-along*.8f);
            const float tx=x+along*dx, ty=y-along*reach;
            for (int side : {-1,1})
            {
                const float radius=float(side)*s*(side<0?.099f:.058f)*leaf;
                c.tri(tx,ty,tx+radius,ty-.091f*s*leaf,tx+.19f*radius,ty-.058f*s,
                      side<0?0x177244:0x4CAB63,leaf);
            }
        }
        c.glow(x+dx,y-reach,.155f*s,0x99FF45,.7f*a);
        c.dot(x+dx,y-reach,.036f*s,0xFFF559,a);
        if (b>0.f)
        {
            for (int j=0;j<4;++j)
            {
                const float q=float(j)*.25f;
                const float fx=x-(w-.3f*s)*rise*(q+.22f);
                const float fy=(.29f-.181f*rise+.064f*std::sin(tau*(u+q)))*h;
                const float lit=b*(.7f+.3f*std::cos(tau*(q+u)));
                c.glow(fx,fy,.16f*s,0x96FF19,.8f*lit);
                c.dot(fx,fy,.043f*s,0x4F9121,lit);
                c.dot(fx,fy,.027f*s,0xFFFFA3,lit);
            }
        }
    }
    else if (p.id=="sunstone_relay")
    {
        // The brass dial seeks the pointer, then locks on press.
        const float x=.5f*w, y=.302f*s, r=.214f*s;
        const float angle=1.5f*pi+(.53f*(2.f*sat(p.x/w)-1.f)+.37f*std::sin(4.f*t))*(1.f-k);
        c.arc(x,y,r,1.5f*pi-.96f,1.5f*pi+.96f,.044f*s,0x743410,.9f*a);
        for (int j=-2;j<=2;++j)
        {
            const float mark=1.5f*pi+.45f*float(j);
            c.dot(x+r*std::cos(mark),y+r*std::sin(mark),.021f*s,0xFFEAAF,a);
        }
        c.line(x,y-.076f*s,x+r*std::cos(angle),y+r*std::sin(angle),.039f*s,0xED4B03,a);
        c.dot(x,y-.076f*s,.034f*s,0x8B340D,a);
        if (b>0.f)
        {
            const float cx=w-.174f*s, cy=.5f*h;
            c.glow(cx,cy,.27f*s,0xFF8B11,.85f*b);
            c.dot(cx,cy,.066f*s,0xEA550A,b);
            c.dot(cx,cy,.042f*s,0xFFF3A4,b);
            for (int j=0;j<8;++j)
            {
                const float phi=tau*float(j)/8.f+rise*.88f;
                const float vx=std::cos(phi)*s, vy=std::sin(phi)*s;
                const float r1=.074f+rise*.027f, r2=r1+(j%2?.06f:.119f)*std::sin(pi*u);
                c.line(cx+vx*r1,cy+vy*r1,cx+vx*r2,cy+vy*r2,.033f*s,0xF46706,b);
            }
        }
    }
    else if (p.id=="ink_mischief")
    {
        // A loaded nib traces a tapering, slightly untidy underline.
        const float start=.169f*s, span=w-2.f*start;
        const float stroke=smooth(std::min(1.f,2.6f*t));
        const auto paper=[&](float progress)
        {
            return h-s*(.093f+.034f*std::sin(5.3f*progress+.2f)+.031f*progress);
        };
        for (int j=0;j<6;++j)
        {
            const float q=stroke*float(j)/6.f, q1=q+stroke/6.f;
            c.line(start+q*span,paper(q),start+q1*span,paper(q1),
                   (.018f+.049f*(1.f-q))*s,0xB82C0A,.93f*a);
        }
        const float x=start+span*stroke, y=paper(stroke)-.021f*s*(1.f-k)*(1.f+std::sin(5.f*t));
        c.tri(x,y,x+.013f*s,y-.12f*s,x+.101f*s,y-.073f*s,0x151727,a);
        c.dot(x+.04f*s,y-.068f*s,.013f*s,0xFFF2C2,a);
        c.dot(x,paper(stroke),s*(.028f+.019f*std::sin(5.f*t)+.016f*k),0x9E2606,a);
        if (b>0.f)
        {
            // A cat stamps the page with an inked paw, then lifts its toes.
            const float px=.194f*s, py=.235f*s;
            const float unit=s*(.87f+.22f*std::sin(pi*std::min(1.f,3.f*u)));
            c.tri(px-.067f*unit,py+.038f*unit,px-.006f*unit,py-.054f*unit,
                  px+.065f*unit,py+.028f*unit,0x121321,b);
            c.dot(px-.037f*unit,py+.023f*unit,.041f*unit,0x121321,b);
            c.dot(px+.035f*unit,py+.012f*unit,.041f*unit,0x121321,b);
            c.dot(px-.007f*unit,py-.014f*unit,.045f*unit,0x121321,b);
            for (int j=0;j<4;++j)
            {
                const float phi=3.41f+float(j)*.784f;
                const float dx=std::cos(phi)*unit, dy=std::sin(phi)*unit;
                c.line(px+.091f*dx,py+.091f*dy,px+.123f*dx,py+.123f*dy,.05f*unit,0x121321,b);
            }
            c.dot(px+.148f*unit,py+.078f*unit,.026f*unit,0x852107,b);
            c.dot(px+.192f*unit,py+.11f*unit,.014f*unit,0x852107,b);
        }
    }
    else if (p.id=="koi_garden")
    {
        // A koi swims back and forth, leading each turn with its nose.
        const float phase=2.3f*t;
        const float x=.5f*w+(.5f*w-.29f*s)*std::sin(phase);
        const float y=(.137f+.025f*std::sin(phase*2.f))*s;
        const float along=s*std::tanh(3.6f*std::cos(phase));
        const float bend=.036f*s*std::sin(phase*5.f)*(1.f-k);
        c.line(x+.05f*along,y,x-.065f*along,y+.5f*bend,.094f*s,0xAF4520,a);
        c.line(x+.045f*along,y-.01f*s,x-.059f*along,y+.5f*bend,.065f*s,0xFF8723,a);
        c.dot(x-.02f*along,y+.26f*bend,.033f*s,0xFFFCDB,a);
        c.dot(x+.071f*along,y-.014f*s,.014f*s,0x311910,a);
        for (int side : {-1,1})
        {
            const float tip=bend+.067f*s*float(side);
            c.tri(x-.061f*along,y+.5f*bend,x-.177f*along,y+tip,x-.151f*along,y+bend,0xE1511D,.89f*a);
            c.tri(x+.02f*along,y,x-.046f*along,y,x-.053f*along,y+.074f*s*float(side),0xF88533,.74f*a);
        }
        if (b>0.f)
        {
            const float cx=std::clamp(p.x,.185f*s,w-.185f*s);
            const float cy=std::clamp(p.y,.185f*s,h-.185f*s);
            for (int j=0;j<2;++j)
            {
                const float q=sat(1.26f*u-.21f*float(j));
                if (q<=0.f) continue;
                const float r=(.057f+.48f*q)*s;
                c.ring(cx,cy,r,.045f*s,0x106953,.54f*b);
                c.arc(cx,cy,r-.015f*s,pi+q,pi*1.7f+q,.023f*s,0xFFF5BC,.93f*b);
            }
            for (int j=0;j<3;++j)
            {
                const float turn=tau*(float(j)/3.f+.084f);
                const float reach=s*(.066f+.41f*rise);
                c.dot(cx+reach*std::cos(turn),cy+reach*std::sin(turn),
                      .037f*s*(1.f-u),0x1E927B,.85f*b);
            }
        }
    }
    else if (p.id=="pixel_blush")
    {
        // The heart is drawn in horizontal pixel runs with a cherry shadow.
        const float pixel=std::max(1.f,std::floor(.043f*s+.5f));
        const float x=std::round((w-pixel)*.5f)+.5f*pixel;
        const float beat=std::max(0.f,std::sin(6.4f*t));
        const float py=(.048f+.042f*(1.f-beat)+.02f*k)*s;
        const float hop=b*(.036f-.079f*std::sin(pi*u));
        const float y=std::round(std::max(1.f,py+hop*s));
        const auto run=[&](float left,float top,float length,unsigned color,float opacity)
        {
            const float x0=x+left*pixel, x1=x0+length*pixel;
            const float y0=y+top*pixel, y1=y0+pixel;
            c.tri(x0,y0,x1,y0,x1,y1,color,opacity);
            c.tri(x0,y0,x1,y1,x0,y1,color,opacity);
        };
        const float heart=std::max(a,b);
        run(-2.5f,0.f,2.f,0xBB2154,heart);
        run(.5f,0.f,2.f,0xBB2154,heart);
        run(-2.5f,1.f,5.f,0xE82C64,heart);
        run(-1.5f,2.f,3.f,0xE82C64,heart);
        run(-.5f,3.f,1.f,0x992353,heart);
        // Roll a glint over the two lobes between discrete pixel hops.
        const float glint=.5f+.5f*std::sin(6.4f*t-.52f);
        run(-1.5f,1.f,1.f,0xFFE7F5,heart*(.31f+.69f*glint));
        run(.5f,0.f,1.f,0xFF9ABB,heart*(1.f-glint));
        // The smallest keys have less than a pixel of vertical clearance.
        // Step a reflected stitch along each side, in phase with the beat.
        if (a>0.f)
        {
            const float step=std::round(2.f*std::sin(6.4f*t-.52f));
            const float row=std::round(1.f+std::cos(6.4f*t-.52f));
            run(-4.5f-std::round(.5f*step),row,1.f,0xFF629D,.92f*a);
            run(3.5f+std::round(.5f*step),2.f-row,1.f,0xFFF2FC,.96f*a);
        }
        if (b>0.f)
        {
            // A matched pair of chunky pixel crosses bounce out in steps.
            for (int side : {-1,1})
            {
                const float gap=float(side)*std::round((.147f+.19f*rise)*s/pixel);
                const float top=std::round((.13f-.095f*std::sin(pi*u))*s/pixel);
                run(gap-1.5f,top,3.f,0xED4075,b);
                run(gap-.5f,top-1.f,1.f,0xED4075,b);
                run(gap-.5f,top+1.f,1.f,0xED4075,b);
            }
        }
    }
}

template<class Brush> inline void craftedFlourish(Brush& c, std::string_view id, float r, float q, float impulse)
{
    const float x=2.f*r, y=x, pulse=std::sin(pi*q);
    if (id=="moonveil")
    {
        c.arc(x,y,.68f*r,.1f*pi,1.38f*pi,.34f*r,0xE6EBFF,1.f);
        c.star(x+.42f*r,y-.41f*r,(.35f+.26f*pulse)*r,0xFFFBEC,1.f);
    }
    else if (id=="contact_sheet")
    {
        const float gap=r*(.7f-.17f*pulse);
        for (float side : {-1.f,1.f})
        {
            c.line(x+side*gap,y,x+side*gap,y+side*gap,.22f*r,0xFFF1CF,1.f);
            c.line(x,y+side*gap,x+side*gap,y+side*gap,.22f*r,0xFFF1CF,1.f);
        }
        c.star(x,y,r*(.54f+.4f*impulse),0xFF8032,1.f);
    }
    else if (id=="arcade_cabinet")
    {
        // The token turns edge-on, then shows its stamped centre.
        const float edge=r*(.19f+.46f*std::abs(std::cos(6.f*q)));
        c.line(x,y-.79f*r,x,y+.79f*r,edge*2.f,0xFFA008,1.f);
        c.line(x-.4f*edge,y-.71f*r,x-.4f*edge,y+.69f*r,edge*.6f,0xFFF896,1.f);
        c.line(x+.28f*edge,y-.35f*r,x+.28f*edge,y+.35f*r,edge*.4f,0xA44212,1.f);
    }
    else if (id=="paper_district")
    {
        const float fold=.2f*r*std::cos(7.f*q);
        c.tri(x-r,y,x+.83f*r,y-.69f*r,x-.2f*r,y+fold,0xFFF8DB,1.f);
        c.tri(x-.2f*r,y+fold,x+.83f*r,y-.69f*r,x-.45f*r,y+.75f*r,0xD1481A,1.f);
        c.tri(x+.04f*r,y+.15f*r+fold,x+.83f*r,y-.69f*r,x+.46f*r,y+.68f*r,0xFFC384,1.f);
    }
    else if (id=="sample_room")
    {
        c.line(x+.22f*r,y-.42f*r,x-.5f*r,y+.87f*r,.19f*r,0xE9F7FF,1.f);
        c.dot(x+.22f*r,y-.42f*r,.47f*r,0xCE335D,1.f);
        c.dot(x+.1f*r,y-.56f*r,.18f*r,0xFFF1CF,.94f);
    }
    else if (id=="night_service")
    {
        // Pass the signal from amber to green.
        const float change=smooth(4.f*q-.95f);
        c.line(x,y-.92f*r,x,y+.86f*r,1.17f*r,0x19212A,.93f);
        c.dot(x,y-.4f*r,.34f*r,0xFFAA38,1.f-.85f*change);
        c.dot(x,y+.4f*r,.34f*r,0x50FFAF,.16f+.84f*change);
    }
    else if (id=="kitty_hotline")
    {
        const float offset=(.12f+.32f*pulse)*r;
        for (float side : {-1.f,1.f})
        {
            c.dot(x+side*offset,y-.31f*r,.48f*r,0xFF76AD,1.f);
            c.tri(x,y+.87f*r,x+side*(offset+.41f*r),y-.14f*r,x,y-.34f*r,0xFF76AD,1.f);
        }
        c.star(x-.36f*r,y-.34f*r,.38f*r,0xFFF4DF,1.f);
    }
    else if (id=="chromaforge")
    {
        const float fold=.49f*r*std::cos(6.f*q);
        c.tri(x+.52f*r,y-r,x+fold,y+.15f*r,x-r,y+.5f*r,0xB1F3FF,1.f);
        c.tri(x-.46f*r,y+r,x+fold,y+.15f*r,x+.9f*r,y-.36f*r,0x9475FD,1.f);
        c.line(x-.58f*r,y+.43f*r,x+.83f*r,y-.34f*r,.19f*r,0xFFFFFF,1.f);
    }
    else if (id=="lumen_grove")
    {
        const float span=r*(.44f+.54f*std::abs(std::sin(15.f*q)));
        for (float side : {-1.f,1.f})
            c.tri(x,y,x+side*span,y-.69f*r,x+side*span,y+.07f*r,0xDCFFBA,.86f);
        c.glow(x,y+.24f*r,.83f*r,0x96FF19,.94f);
        c.dot(x,y+.21f*r,.38f*r,0xFFF9A5,1.f);
    }
    else if (id=="sunstone_relay")
    {
        for (int i=0;i<6;++i)
        {
            const float a=i*tau/6.f+q, dx=r*std::cos(a), dy=r*std::sin(a);
            c.line(x+.54f*dx,y+.54f*dy,x+dx,y+dy,.2f*r,0xFF8B11,1.f);
        }
        c.dot(x,y,.43f*r,0xFFF3A4,1.f);
    }
    else if (id=="ink_mischief")
    {
        c.dot(x-.17f*r,y-.16f*r,.61f*r,0xFFF2C2,.93f);
        c.dot(x-.17f*r,y-.16f*r,.46f*r,0x151727,1.f);
        c.tri(x-.35f*r,y-.23f*r,x+.18f*r,y-.5f*r,x+.32f*r,y+.79f*r,0x151727,1.f);
        c.dot(x+.66f*r,y-.5f*r,.23f*r,0xB82C0A,1.f);
    }
    else if (id=="koi_garden")
    {
        const float flick=r*.33f*std::sin(16.f*q);
        c.tri(x-.51f*r,y,x+.75f*r,y-.45f*r+flick,x+.9f*r,y+.51f*r+flick,0xFFA34D,1.f);
        c.dot(x-.31f*r,y,.57f*r,0xFFFADE,1.f);
        c.dot(x-.54f*r,y-.13f*r,.31f*r,0xF26024,1.f);
    }
    else if (id=="pixel_blush")
    {
        c.line(x-.94f*r,y,x+.94f*r,y,.67f*r,0xFF72B4,1.f);
        c.line(x,y-.94f*r,x,y+.94f*r,.67f*r,0xFF72B4,1.f);
        c.line(x-.35f*r,y,x+.35f*r,y,.65f*r,0xFFF2FC,1.f);
    }
    else illustratedFlourish(c,id,r,q,impulse);
}

template<class Emit> class Canvas;

// Keep these drawings separate from the clipped key face. Each motif uses
// a small local canvas, rotated as a unit around its centre. The emitter
// maps back to the same top-left origin and winding as the printed key.
template<class Emit> inline void flourish(const Pose& p, Emit emit, int dock=2)
{
    if (!p.hud || p.s<=0.f || (p.hover<=0.f && p.burst<=0.f)) return;
    const auto id=p.id;
    const bool pixel=id=="pixel_blush";
    const bool drift=id=="deep_current" || id=="lumen_grove" || id=="sakura_daydream";
    const auto lift=[&](int i,float q,float alpha,float impulse)
    {
        if (alpha<.006f) return;
        const float side=i==0?-1.f:(i==1?1.f:.075f);
        const float rise=q*(2.f-q);
        const float roll=std::sin(q*tau+.7f*i);
        const float radius=p.s*(i==0?.129f:(i==1?.107f:.094f))*
                           (.28f+.72f*smooth(q*4.4f))*(1.f-.48f*q*q);
        const float spread=.23f+.092f*q+.027f*impulse;
        const float sway=drift?.046f*roll:0.f;
        const float height=.282f*rise*(1.f-.3f*p.press)+.028f*impulse;
        // Leave a half-pixel fringe for the antialiased rim at compact sizes.
        const float margin=1.42f*radius+.5f;
        const float limit=std::max(0.f,.5f*p.s-margin);
        const float along=std::clamp(p.s*(side*spread+sway),-limit,limit);
        const float liftOff=std::min(p.s*height,.4f*p.s-margin);
        // Side rails send the motif towards the world, between adjacent
        // key centres. Change the trajectory only, keeping notes upright.
        const float x=dock==0?p.w+liftOff:(dock==1?-liftOff:.5f*p.w+along);
        const float y=dock==0 || dock==1?.5f*p.h+along:-liftOff;
        const float angle=pixel?0.f:side*(.67f-1.53f*q)+.13f*roll;
        const float cs=std::cos(angle), sn=std::sin(angle);
        const auto sink=[&](float u,float v,unsigned rgb,float coverage)
        {
            const float dx=u-2.f*radius, dy=v-2.f*radius;
            emit(x+dx*cs-dy*sn,y+dx*sn+dy*cs,rgb,sat(alpha*coverage));
        };
        Canvas<decltype(sink)> brush(4.f*radius,4.f*radius,0.f,.8f,sink);
        craftedFlourish(brush,id,radius,q,impulse);
    };

    // Follow the three staggered lifts of the painted-key preview. A tap
    // sends a faster, independent fan even between two hover samples.
    const float handoff=smooth(12.f*p.click)*(1.f-smooth((p.click-.46f)/.36f));
    for (int i=0;i<3;++i)
    {
        const float delay=i==0?0.f:(i==1?.12f:.26f);
        if (p.t>=delay && p.hover>0.f)
        {
            const float q=std::fmod((p.t-delay)/1.43f,1.f);
            const float fade=smooth(q*4.4f)*(1.f-smooth((q-.32f)/.54f));
            lift(i,q,fade*p.hover*(1.f-.6f*p.press)*(1.f-handoff),0.f);
        }
        if (p.burst>0.f)
        {
            const float q=sat(p.click-delay*.34f);
            lift(i,q,smooth(10.f*q)*p.burst,1.f-q);
        }
    }
}
