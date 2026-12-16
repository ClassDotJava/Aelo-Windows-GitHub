// SPDX-License-Identifier: LGPL-2.1-only
// TYPESET compositor. One 16 x 8 sheet of ASCII sorts, with a solid tile
// in the first cell. Decorative letters never pass through the font cache.
namespace Typeset
{
inline S32 topHeight(S32 w,S32 h) {return w<560 || h<480?78:llclamp(h/5,112,142);}
inline S32 indexWidth(S32 w) {return w<560?104:llclamp(w/7,148,178);}

using Icon=AeloIcons::Icon;
const LLColor4 cream=AeloAppearance::rgb(0xf2f0e6);
const LLColor4 carbon=AeloAppearance::rgb(0x151514);
const LLColor4 flame=AeloAppearance::rgb(0xff582c);

inline void type(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& ink,
                 F32 scale=1.f,bool middle=false,const LLFontGL* font=nullptr)
{
    if(span<=0 || s.empty())return;
    print(utf8str_to_wstring(s),x,y,ink,span,scale,middle?LLFontGL::HCENTER:LLFontGL::LEFT,
          font?font:LLFontGL::getFontSansSerifBold(),true);
}
inline void mono(const std::string& s,S32 x,S32 y,S32 span,const LLColor4& ink,bool middle=false)
{
    type(s,x,y,span,ink,1.f,middle,LLFontGL::getFontMonospace());
}
inline U32 hashCell(S32 row,S32 col)
{
    U32 n=U32(row)*0x9e3779b1u+U32(col)*0x85ebca6bu;
    n^=n>>16;n*=0x7feb352du;n^=n>>15;
    return n;
}

class Press
{
    LLUIImagePtr sheet;
    S32 letters=0;
public:
    Press():sheet(LLUI::getUIImage("AeloTypesetType"))
    {
        if(!sheet || !sheet->getImage() || !sheet->getImage()->getGLTexture() ||
           !sheet->getImage()->getGLTexture()->getHasGLTexture() ||
           !gGL.getTexUnit(0)->bind(sheet->getImage().get()))
        {
            sheet=nullptr;
            return;
        }
        gGL.begin(LLRender::TRIANGLES);
    }
    ~Press()
    {
        if(!sheet)return;
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }
    void mark(F32 x,F32 y,F32 w,F32 h,const LLColor4& ink,S32 code=0,F32 angle=0.f)
    {
        if(!sheet || w<=0.f || h<=0.f || ink.mV[3]<=0.f)return;
        if(++letters==220){gGL.end();gGL.begin(LLRender::TRIANGLES);letters=0;}
        const auto& r=sheet->getClipRegion();
        const F32 a=angle==0.f?1.f:std::cos(angle),b=angle==0.f?0.f:std::sin(angle);
        const F32 u=r.mLeft+((code&15)+.5f)*r.getWidth()/16.f;
        const F32 v=r.mTop-((code>>4)+.5f)*r.getHeight()/8.f;
        const F32 du=code?7.5f*r.getWidth()/256.f:0.f,dv=code?7.5f*r.getHeight()/128.f:0.f;
        auto corner=[&](F32 dx,F32 dy)
        {
            gGL.texCoord2f(u+dx*du,v+dy*dv);
            gGL.vertex2f(x+.5f*(w*dx*a-h*dy*b),y+.5f*(w*dx*b+h*dy*a));
        };
        gGL.color4f(ink.mV[0],ink.mV[1],ink.mV[2],ink.mV[3]);
        corner(-1,-1);corner(1,-1);corner(1,1);
        corner(-1,-1);corner(1,1);corner(-1,1);
    }

    // A spot-colour roller runs around the masthead and under the loose type.
    // Its footprint has a soft shoulder so neighbouring sorts lift in sequence.
    static F32 pressure(F32 distance,F32 radius)
    {
        return WildCard::smooth(1.f-std::abs(distance)/radius);
    }
    void fringe(F32 x,F32 y,F32 dx,F32 dy,S32 n,F32 time,const LLColor4& stock,const LLColor4& ink,F32 load)
    {
        static constexpr char sorts[]="AELO+*:?24375&%JHSX";
        const U32 key=hashCell(n,5);
        const F32 reach=3.f+F32(key%19)+4.f*std::sin(time*2.4f+n*.45f)-8.f*load;
        for(S32 j=0;j<7;++j)
        {
            const F32 d=4.f*j;
            const U32 k=hashCell(n,j);
            if(d>reach && (k%4)!=0)continue;
            const F32 px=x+dx*d,py=y+dy*d;
            if(d<=reach)mark(px,py,4.3f,4.3f,stock);
            if(k%7>3)continue;
            const F32 pull=load*(3.f+F32(k%7));
            const F32 em=6.3f+pull*.58f;
            mark(px+dx*pull,py+dy*pull,em,em,((load>.38f && k%3)?flame:(d<=reach?ink:stock))%.94f,
                 sorts[k%(sizeof(sorts)-1)],load*(F32(k%7)-3.f)*.14f);
        }
    }

    void masthead(S32 width,S32 height,S32 top,F32 cx,F32 cy,F32 time,F32 hover,const LLColor4& stock,const LLColor4& ink)
    {
        const bool compact=top<100;
        const F32 w=F32(width),h=F32(height),base=h-F32(top);
        const F32 head=std::fmod(time*.41f+.15f,1.f)*(w+F32(top)+90.f)-45.f;
        if(!compact)
        {
            for(S32 i=0;i<width;i+=4)
                fringe(F32(i+2),base,0.f,-1.f,i/4,time,stock,ink,pressure(F32(i)-head,55.f));
            for(S32 j=0;j<top+15;j+=4)
                fringe(w,h-F32(j),1.f,0.f,111+j/4,time,stock,ink,pressure(w+F32(top-j)-head,55.f));
        }
        // Twelve leaves open around a counter. The three long petals make
        // the turn readable even at half scale.
        const F32 scale=compact?.72f:1.f;
        for(S32 i=0;i<12;++i)
        {
            const F32 a=F_TWO_PI*F32(i)/12.f+time*.85f+hover*.54f;
            const F32 leaf=.5f+.5f*std::cos(F32(i)*F_PI_BY_TWO-time*2.1f);
            const F32 r=(6.f+1.8f*leaf+1.5f*hover)*scale;
            mark(cx+r*std::cos(a),cy+r*std::sin(a),(6.f+2.f*leaf)*scale,2.1f*scale,flame,0,a+.28f);
        }
        mark(cx,cy,2.7f*scale,2.7f*scale,ink,0,time*.85f);
        if(width<262)return;
        // Proof strip in the unprinted end of the title line.
        for(S32 i=0;i<5;++i)
        {
            const F32 x=w-56.f+F32(i)*8.f;
            const F32 contact=pressure(x-head,38.f);
            mark(x,cy,6.f,8.f+contact*7.f,i==4?flame:ink%(.17f+.20f*F32(i)));
        }
    }

    void tide(S32 width,S32 floor,S32 rise,F32 time,F32 pointer,F32 lift,
              const LLColor4& stock,const LLColor4& ink,const std::string& ribbon)
    {
        const F32 stride=llmax(5.f,F32(width)/380.f);
        const F32 roller=std::fmod(time*145.f+132.f,508.f);
        const auto impression=[&](F32 x)
        {
            const F32 distance=x-roller;
            return pressure(distance-508.f*std::round(distance/508.f),74.f);
        };
        const auto crest=[&](F32 x)
        {
            const F32 u=2.f*x/width-1.f;
            const F32 dx=(x-pointer)*.01f;
            return F32(floor)+F32(rise)*(.11f+.65f*u*u+.065f*std::sin(10.f*u+1.3f*time)+
                .04f*std::cos(15.f*u-time*.87f)+.24f*lift*std::exp(-dx*dx));
        };
        for(S32 i=0;i*stride<width;++i)
        {
            const F32 x=(i+.5f)*stride,y=crest(x);
            mark(x,(floor+y)*.5f-1.f,stride+.6f,y-floor+2.f,stock);
            fringe(x,y,0.f,1.f,i,time,stock,ink,impression(x));
        }
        if(ribbon.empty())return;
        // Advance by whole sorts and one sub-cell offset. Only visit the
        // columns on the page, even with long region names.
        constexpr F32 pitch=9.5f;
        const F32 advance=std::fmod(time*2.75f,F32(ribbon.size()));
        const S32 first=S32(advance);
        const F32 drift=(advance-F32(first))*pitch;
        for(S32 i=0;F32(i)*pitch<F32(width)+drift;++i)
        {
            const auto c=static_cast<unsigned char>(ribbon[(i+first)%ribbon.size()]);
            if(c<=32 || c>=127)continue;
            const F32 x=pitch*F32(i)-drift;
            if(x<7.f || x>F32(width)-7.f)continue;
            const F32 liftInk=impression(x);
            const F32 y=crest(x)+35.f+13.f*liftInk;
            const F32 a=std::atan2(crest(x+6.f)-crest(x-6.f),12.f);
            const F32 em=14.f+2.f*liftInk;
            const F32 edge=llclamp((llmin(x,F32(width)-x)-7.f)/19.f,0.f,1.f);
            mark(x+1.f,y-1.f,em,em,carbon%(.9f*edge),c,a);
            mark(x,y,em,em,cream%edge,c,a);
            if(liftInk>0.f)
            {
                mark(x,y,em,em,flame%(edge*liftInk),c,a);
                mark(x,y-10.f,pitch+.5f,2.f,flame%(edge*liftInk),0,a);
            }
        }
    }

    // Sample the actual surface of a rotated tube, flower or sphere. Resolve
    // depth per type cell so the strands can pass in front of one another.
    void sculpture(S32 x,S32 y,S32 size,S32 shape,F32 clock,const LLColor4& ink,bool full,F32 hover,F32 hold)
    {
        struct Dot {F32 depth=-4.f,light=0.f,spot=0.f;};
        constexpr S32 side=97,mid=side/2;
        std::array<Dot,side*side> dots{};
        const F32 step=llmax(full?5.f:2.45f,size/90.f),r=.5f*size/step;
        const F32 t=clock*.85f;
        const F32 tilt=.28f+.43f*std::sin(t*.89f)+hover*.34f,sx=std::sin(tilt),cx=std::cos(tilt);
        const F32 sy=shape==2?std::sin(t):.43f*std::sin(t*.76f);
        const F32 cy=shape==2?std::cos(t):std::sqrt(1.f-sy*sy);
        const F32 spin=t*.62f+hover*.44f,sz=std::sin(spin),cz=std::cos(spin);
        // V repeats at every longitude. Sample the cross section once so
        // depth, shading and the spot ink all share the same projection.
        constexpr S32 maxRings=42;
        const S32 count=full?220:112,rings=full?maxRings:23;
        std::array<F32,maxRings> cosine{},sine{},latitude{};
        const F32 equator=.23f*std::sin(t*2.f);
        for(S32 j=0;j<rings;++j)
        {
            const F32 v=shape==2?F_PI*(F32(j)/F32(rings-1)-.5f):F_TWO_PI*F32(j)/F32(rings);
            cosine[j]=std::cos(v);sine[j]=std::sin(v);
            if(shape==2)latitude[j]=pressure(sine[j]+equator,.26f);
        }
        const F32 bloom=.5f+.5f*std::sin(t*2.7f);
        const F32 chase=std::fmod(clock*.285f,1.f);
        for(S32 i=0;i<count;++i)
        {
            const F32 u=F_TWO_PI*i/count,c=std::cos(u),s=std::sin(u);
            const F32 a=std::sin(2.f*u),b=std::cos(2.f*u);
            const F32 X=.266f*(s+2.f*a),Y=.266f*(c-2.f*b),Z=-.266f*std::sin(3.f*u);
            const F32 dx=c+4.f*b,dy=-s+4.f*a,dz=-3.f*std::cos(3.f*u);
            const F32 len=std::sqrt(dx*dx+dy*dy),norm=std::sqrt(len*len+dz*dz);
            const F32 path=F32(i)/F32(count)-chase;
            const F32 spot=pressure(path-std::round(path),.105f);
            const F32 ax=-dy/len,ay=dx/len,rad=.122f+.032f*spot;
            const F32 petal=shape==1?(.11f+.09f*bloom)*std::cos(5.f*u):0.f;
            const F32 fold=shape==1?(.34f-.16f*bloom)*std::sin(5.f*u):0.f;
            const bool meridian=shape==2 && (i*12)%count<12;
            for(S32 j=0;j<rings;++j)
            {
                const F32 cv=cosine[j],sv=sine[j];
                F32 nx=ax*cv-ay*dz/norm*sv,ny=ay*cv+ax*dz/norm*sv,nz=len/norm*sv;
                F32 px=X+rad*nx,py=Y+rad*ny,pz=Z+rad*nz;
                if(shape)
                {
                    nx=c*cv;ny=s*cv;nz=sv;
                    const F32 d=shape==1?.54f+.21f*cv+petal:.88f*cv;
                    px=d*c;py=d*s;pz=shape==1?.28f*sv+fold:.88f*sv;
                }
                const F32 p=px*cy+pz*sy,q=py*cx-(pz*cy-px*sy)*sx,z=py*sx+(pz*cy-px*sy)*cx;
                const S32 col=mid+ll_round((p*cz-q*sz)*r),row=mid+ll_round((p*sz+q*cz)*r);
                if(col<0 || col>=side || row<0 || row>=side)continue;
                auto& dot=dots[row*side+col];
                if(z<=dot.depth)continue;
                const F32 light=llclamp(.51f+.35f*(nz*cy-nx*sy)+.15f*z-.24f*ny-.17f*nx,0.f,1.f);
                // On the globe the press inks meridians and sweeps the equator.
                // On a knot it follows the thread, disappearing under each crossing.
                const F32 band=shape==2?latitude[j]:spot;
                dot={z,meridian?.97f:(shape==2?.64f*light:light),band};
            }
        }
        constexpr char levels[]="..:,;+=xO%#@";
        for(S32 n=0;n<side*side;++n)
        {
            const auto& dot=dots[n];
            if(dot.depth<-3.f)continue;
            const F32 px=x+(n%side-mid)*step,py=y-(n/side-mid)*step;
            const S32 glyph=levels[ll_round(llmax(dot.light,dot.spot)*11.f)];
            if(!full)mark(px+.6f,py-.8f,step*1.64f,step*1.64f,carbon%.86f,glyph);
            const LLColor4 pigment=dot.spot>0.f?AurexaProfileDraw::mix(ink,flame,dot.spot):ink;
            mark(px,py,step*1.65f,step*1.65f,pigment%(.68f+.32f*llmax(dot.light,dot.spot)),glyph);
        }
        constexpr char halo[]="TYPESET     /     AELO SIGNATURE     /     ";
        const bool miniature=!full && size<72;
        const F32 radius=F32(size)*.518f;
        const S32 glyphs=miniature?24:S32(sizeof(halo)-1);
        for(S32 i=0;i<glyphs;++i)
        {
            const F32 a=1.25f-.38f*clock+hover*.32f-F_TWO_PI*F32(i)/F32(glyphs);
            const F32 px=x+radius*std::cos(a),py=y+radius*std::sin(a);
            const LLColor4& face=hold*F32(glyphs)>F32(i)?flame:ink;
            if(miniature)
            {
                mark(px,py,i%6==0?4.f:2.f,1.4f,i%6==0?flame:face,0,a);
                continue;
            }
            if(halo[i]==' ')
            {
                if(i==9 || i==34)mark(px,py,full?9.f:5.f,full?9.f:5.f,flame,0,a);
                continue;
            }
            const F32 em=full?19.f:11.f;
            if(!full)mark(px+1,py-1,em,em,carbon,halo[i],a-F_PI_BY_TWO);
            mark(px,py,em,em,face,halo[i],a-F_PI_BY_TWO);
        }
    }
};
} // namespace Typeset
