// SPDX-License-Identifier: LGPL-2.1-only
// Starfall sky, in the same bottom-up coordinates as tools/rift_galaxy.cjs.
// Included in namespace Rift after CrystalCut and orbitLine.
void galaxySky(F32 cx,F32 cy,F32 width,F32 height,F32 time,F32 mouseX,F32 mouseY)
{
    const F32 size=llmin(width,height);
    if(size<2.f)return;
    const auto cold=rgb(0x9CBFFF),pearl=rgb(0xEAF5FF),rose=rgb(0xFFB693);
    const auto indigo=rgb(0x7661FF),blue=rgb(0x4383FF);
    const F32 rx=llmin(.54f*width,1.08f*height),ry=llmin(.45f*height,.59f*rx);
    const F32 scale=llclamp(size/530.f,.64f,1.35f);
    constexpr F32 tilt=.19f;
    const F32 cs=std::cos(tilt),sn=std::sin(tilt);
    U32 seed=19389;
    const auto sample=[&](){
        seed=seed*1664525u+1013904223u;
        return F32(seed>>8)*(1.f/16777216.f);
    };
    // Taper uncapped cloudlets inside the same triangle batch as the dust.
    // Twelve sides for small wisps, sixty for the silhouette of the lens.
    const auto cloud=[&](F32 x,F32 y,F32 w,F32 h,const LLColor4& color,
                         bool inclined=false,bool solid=false)
    {
        const S32 n=solid?60:w>65.f?24:12;
        const F32 du=std::cos(F_TWO_PI/n),dv=std::sin(F_TWO_PI/n);
        const F32 c=inclined?cs:1.f,s=inclined?sn:0.f;
        const auto rim=solid?color:color%0.f;
        F32 u=1.f,v=0.f,ox=x+w*c,oy=y+w*s;
        for(S32 i=0;i<n;++i)
        {
            const F32 next=u*du-v*dv;
            v=u*dv+v*du;u=next;
            const F32 px=x+w*u*c-h*v*s,py=y+w*u*s+h*v*c;
            CrystalCut::face(x,y,ox,oy,px,py,color,rim,rim);
            ox=px;oy=py;
        }
    };
    const auto point=[](F32 x,F32 y,F32 d,const LLColor4& color){
        const F32 h=d*.5f;
        CrystalCut::face(x-h,y-h,x+h,y-h,x+h,y+h,color,color,color);
        CrystalCut::face(x-h,y-h,x+h,y+h,x-h,y+h,color,color,color);
    };
    const F32 r=size*.053f;
    {
        CrystalCut sky(time);
        cloud(cx,cy,rx,ry*1.27f,rgb(0x24346E)%.67f,true);
        cloud(cx,cy,.62f*rx,.9f*ry,rgb(0x442071)%.4f,true);
        for(S32 i=0;i<440;++i)
        {
            const F32 u=sample()-.5f,v=sample()-.5f;
            const F32 fade=llmin(1.f,(.5f-llmax(std::abs(u),std::abs(v)))*13.f);
            const F32 x=cx+u*width,y=cy+v*height,light=sample();
            const F32 pulse=.68f+.32f*std::sin(i+time*(.66f+light*2.5f));
            point(x,y,scale*(.55f+light*.97f),(i%6?cold:rose)%(light*fade*pulse));
            if(light>.974f && fade>.5f)
            {
                cloud(x,y,8.f,8.f,indigo%(.39f*pulse));
                sky.flare(x,y,scale*5.f*pulse);
            }
        }
        for(S32 arm=0;arm<4;++arm)
        {
            const bool majorArm=(arm%2)==0;
            const auto tone=majorArm?blue:indigo;
            for(S32 j=0;j<56;++j)
            {
                const F32 f=(j+1)/56.f,angle=arm*F_PI*.5f+4.72f*std::sqrt(f)+time*.082f;
                const F32 c=std::cos(angle),s=std::sin(angle);
                const F32 px=cx+rx*f*c*cs-ry*f*s*sn,py=cy+rx*f*c*sn+ry*f*s*cs;
                const F32 fade=(majorArm?1.f:.72f)*(1.f-f*f);
                const F32 scatter=(.04f+.06f*f)*size*(.74f+.55f*sample());
                cloud(px,py,scatter*1.45f,scatter*.99f,tone%(.155f*fade));
                const F32 hot=sample();
                if(hot>.74f)cloud(px,py,scatter*.72f,scatter*.53f,rose%(.19f*fade));
                for(S32 k=0;k<9;++k)
                {
                    // Separate samples preserve order on all supported compilers.
                    const F32 dx1=sample(),dx2=sample(),dy1=sample(),dy2=sample();
                    const F32 a=sample(),p=sample(),b=sample();
                    F32 x=px+scatter*(dx1-dx2)*1.35f,y=py+scatter*(dy1-dy2)*.71f;
                    const F32 mx=mouseX-x,my=mouseY-y;
                    const F32 flow=.32f*scale*scale/(scale*scale+(mx*mx+my*my)/2800.f);
                    x+=flow*(mx-.55f*my);y+=flow*(my+.55f*mx);
                    const F32 pulse=.72f+.28f*std::sin(a*63.f+time*(.7f+2.4f*p));
                    const auto color=hot>.74f && b<.64f?rose:b>.55f?cold:pearl;
                    point(x,y,scale*(.48f+1.29f*a*a),color%((.29f+.72f*p)*fade*pulse));
                    if(a>.978f && f<.88f)
                    {
                        const F32 d=scale*(4.f+9.f*p);
                        cloud(x,y,d,d,color%(.54f*pulse*fade));
                        sky.flare(x,y,d*.45f*fade*pulse);
                    }
                }
            }
        }
        cloud(cx,cy,3.25f*r,2.63f*r,rgb(0x6F49FC)%.84f);
        cloud(cx,cy,2.32f*r,1.87f*r,rgb(0xFFC4AE)%.55f);
        cloud(cx,cy,4.27f*r,.63f*r,rgb(0xFFBF96)%.71f,true);
        cloud(cx,cy,1.64f*r,1.64f*r,rgb(0xFFF9EC)%.98f);
        cloud(cx,cy,r,r,rgb(0x040418),false,true);
        cloud(cx-.1f*r,cy+.41f*r,.82f*r,.48f*r,rgb(0x301F77)%.56f,true);
    }
    // The photon ring stays circular. Only the in-front half of the dust
    // disk crosses the shadow, foreshortened by the inclination of the plane.
    for(S32 i=0;i<6;++i)
    {
        const F32 d=(1.f+i*.052f)*r;
        orbitLine(cx,cy,d,d,0,i*1.85f+time*.72f,2.3f,pearl%(.69f-i*.092f));
    }
    orbitLine(cx,cy,r,r,0,0,F_TWO_PI,pearl%.91f);
    orbitLine(cx,cy,r*.95f,r*.95f,0,0,F_TWO_PI,rgb(0xFF8964)%.62f);
    for(S32 i=0;i<9;++i)
    {
        const F32 d=r*(1.25f+i*.196f);
        orbitLine(cx,cy,d,d*.16f,tilt,F_PI,F_PI,(i<4?pearl:rose)%(.69f-i*.069f));
    }
    CrystalCut sparks(time);
    for(S32 i=0;i<9;++i)
    {
        const F32 d=r*(1.25f+i*.196f);
        const F32 a=F_PI+F_PI*std::fmod(time*.45f+i*.63f,1.f);
        const F32 u=std::cos(a),v=.16f*std::sin(a);
        cloud(cx+d*(cs*u-sn*v),cy+d*(sn*u+cs*v),r*.56f,r*.14f,
              (i%2?rose:pearl)%(-.81f*std::sin(a)),true);
    }
    cloud(cx,cy-.23f*r,r*4.3f,r*.099f,rgb(0xFFF3DB)%.84f,true);
    for(F32 side:{-1.f,1.f})
    {
        const F32 pulse=.77f+.22f*std::sin(time*1.9f+side);
        const F32 x=cx+side*r*cs,y=cy+side*r*sn;
        cloud(x,y,r*.7f,r*.7f,(side>0?rose:cold)%(.88f*pulse));
        sparks.flare(x,y,.57f*r*pulse);
    }
    for(S32 i=0;i<3;++i)
    {
        const F32 z=std::fmod(time*.23f+i*.34f+.081f,1.f);
        if(z<=0.f || z>=.28f)continue;
        const F32 u=z/.28f,glint=std::sin(F_PI*u),z0=i==0?.445f:i==1?.25f:-.13f;
        const F32 x=cx+width*(.405f-i*.24f-.27f*u),y=cy+height*(z0-.175f*u);
        const F32 dx=.12f*width*glint,dy=.07778f*height*glint;
        sparks.face(x,y-scale,x+dx,y+dy,x,y+scale,pearl%glint,blue%0.f,pearl%glint);
        cloud(x,y,15,15,cold%(.47f*glint));
        sparks.flare(x,y,glint*6.f*scale);
    }
}

