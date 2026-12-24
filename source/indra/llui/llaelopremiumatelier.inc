/** Premium Atelier materials and motion. Included inside AeloNativePremium.
 * SPDX-License-Identifier: LGPL-2.1-only */
namespace Atelier
{
using AeloAtelier::Profile;
using AeloAtelier::Sheet;
using AurexaProfileDraw::mix;
using AurexaProfileDraw::rounded;
using AeloAppearance::rgb;
inline constexpr S32 titleHeight=94;

inline LLRect rect(S32 cx,S32 cy,S32 w,S32 h)
{
    return LLRect(cx-w/2,cy+(h+1)/2,cx+(w+1)/2,cy-h/2);
}
inline bool ready(const Profile& p)
{
    return artwork.id==p.id && artwork.texture;
}
inline void finish()
{
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Frames run left to right, starting at the top. Clamp each cell to texel
// centres, including the padded folder strip. Keep the native hit boxes fixed.
struct Cell
{
    F32 left,bottom,right,top;
    Cell(Sheet which,S32 index)
    {
        const auto& image=artwork.atelier[which];
        const auto& grid=AeloAtelier::sheets[which];
        const S32 col=index%grid.columns,row=index/grid.columns;
        left=image.usedU*(F32(col)/grid.columns+.5f/grid.width);
        right=image.usedU*(F32(col+1)/grid.columns-.5f/grid.width);
        top=image.usedV*(1.f-F32(row)/grid.rows-.5f/grid.height);
        bottom=image.usedV*(1.f-F32(row+1)/grid.rows+.5f/grid.height);
        gGL.getTexUnit(0)->bind(image.texture.get());
        gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    }
    void paint(const LLRect& box,F32 alpha,F32 x0=0.f,F32 y0=0.f,F32 x1=1.f,F32 y1=1.f) const
    {
        quad(box,left+(right-left)*x0,bottom+(top-bottom)*y0,
            left+(right-left)*x1,bottom+(top-bottom)*y1,alpha);
    }
};
inline F32 impulse()
{
    return artwork.motion ? AeloDockMotion::response(LLFrameTimer::getElapsedSeconds()) : 0.f;
}
inline S32 frame()
{
    if(!artwork.motion)return 0;
    AeloAppearance::premiumArtPainted=true;
    const F64 elapsed=LLFrameTimer::getElapsedSeconds()-artwork.readyAt;
    return S32(std::fmod(llmax(0.,elapsed)*20.,64.));
}
inline void sprite(Sheet sheet,const LLRect& box,F32 alpha,S32 index=-1)
{
    if(box.isEmpty() || !artwork.atelier[sheet].texture)return;
    Cell(sheet,index<0?frame():index).paint(box,alpha);
    finish();
}
inline void plate(const LLRect& box,F32 radius,const LLColor4& edge,const LLColor4& fill,F32 alpha)
{
    if(box.isEmpty())return;
    radius=llmin(radius,.5f*llmin(box.getHeight(),box.getWidth()));
    rounded(box,radius,edge%alpha,edge%alpha);
    auto inside=box;inside.stretch(-1);
    if(!inside.isEmpty())rounded(inside,llmax(0.f,radius-1.f),fill%alpha,fill%alpha);
}

// Fixed corner radii and edge thickness. Only extend the plain centre panel.
inline void trim(const Profile& p,Sheet sheet,const LLRect& box,F32 alpha)
{
    if(box.isEmpty())return;
    if(!ready(p)){plate(box,F32(p.radius),rgb(p.frame),rgb(p.material),alpha);return;}
    const bool rail=sheet==AeloAtelier::Rail;
    const bool bar=sheet==AeloAtelier::Bar;
    const S32 w=box.getWidth(),h=box.getHeight();
    const F32 cap=bar?28.f:rail?28.f:36.f;
    const F32 u=cap/(bar?400.f:620.f),v=cap/216.f;
    const S32 dx=rail?0:llmin(w/2,ll_round(cap*h/(bar?55.f:70.f)));
    const S32 dy=rail?llmin(h/2,ll_round(cap*w/56.f)):0;
    const Cell cell(sheet,0);
    if(rail)
    {
        cell.paint(LLRect(box.mLeft,box.mBottom+dy,box.mRight,box.mBottom),alpha,0,0,1,v);
        cell.paint(LLRect(box.mLeft,box.mTop-dy,box.mRight,box.mBottom+dy),alpha,0,v,1,1-v);
        cell.paint(LLRect(box.mLeft,box.mTop,box.mRight,box.mTop-dy),alpha,0,1-v,1,1);
    }
    else
    {
        cell.paint(LLRect(box.mLeft,box.mTop,box.mLeft+dx,box.mBottom),alpha,0,0,u,1);
        cell.paint(LLRect(box.mLeft+dx,box.mTop,box.mRight-dx,box.mBottom),alpha,u,0,1-u,1);
        cell.paint(LLRect(box.mRight-dx,box.mTop,box.mRight,box.mBottom),alpha,1-u,0,1,1);
    }
    finish();
}
inline void crest(const Profile& p,const LLRect& box,F32 alpha)
{
    if(!ready(p))return;
    const S32 w=llmin(box.getWidth(),ll_round(64.f*(1.f+.075f*impulse())));
    sprite(AeloAtelier::Crest,rect(box.getCenterX(),box.mTop-1,w,ll_round(w*.40625f)),alpha);
}
inline void tray(const Profile& p,const LLRect& box,F32 alpha,bool vertical,S32 room)
{
    trim(p,vertical?AeloAtelier::Rail:AeloAtelier::Dock,box,alpha);
    if(!ready(p))return;
    if(vertical){crest(p,box,alpha);return;}
    if(room<12)return;
    const S32 w=llmin(ll_round(box.getHeight()*1.31f),ll_round(room*1.16f));
    const S32 h=ll_round(w*76.f/92.f);
    const S32 offset=llmin(w/2,room/2);
    const S32 y=box.getCenterY()+ll_round(2.f*impulse());
    sprite(AeloAtelier::Left,rect(box.mLeft+offset,y,w,h),alpha);
    sprite(AeloAtelier::Right,rect(box.mRight-offset,y,w,h),alpha);
}
inline LLRect key(const LLRect& box,S32 column,bool rail,bool active,bool pressed,F32 hover,F32 alpha)
{
    // Empty wells for remapped commands retain the user's own tool icon.
    const S32 origin=column<0?(rail?39:38):(rail?32:0)+column;
    const S32 state=pressed?2:active?3:0;
    const F32 amount=llclamp(hover,0.f,1.f);
    const bool panel=!rail && artwork.id=="titanium";
    const S32 size=panel?llmin(box.getHeight()+4,box.getWidth()-1):
        ll_round(llmin(box.getHeight(),box.getWidth())*(rail?1.23f:1.13f));
    const auto face=rect(box.getCenterX(),box.getCenterY()+(artwork.motion?ll_round(amount):0),size,size);
    sprite(AeloAtelier::Keys,face,alpha,origin+state*8);
    if(!state && amount>.01f)sprite(AeloAtelier::Keys,face,alpha*amount,origin+8);

    // The sheet includes transparent room for the hover lift. Return only
    // the visible well so fine highlights land on the key and avoid labels.
    const float raised=state ? 0.f : amount;
    const float side=F32(size)/128.f;
    const float width=rail ? 104.f : panel ? 112.f : 80.f+6.f*raised;
    const float height=rail ? 104.f : panel ? 102.f : 78.f+6.f*raised;
    const float travel=rail || panel ? 0.f : 7.f*raised;
    return rect(face.getCenterX(),face.getCenterY()+ll_round(side*travel),
                ll_round(side*width),ll_round(side*height));
}
// Project a pair of displaced colour channels from the actual printed
// icon. Feather the sample before it reaches the painted edge of the key.
inline void iconEcho(const LLRect& well,S32 slot,F32 time,F32 over,F32 press,F32 release,F32 alpha)
{
    if (artwork.id!="afterimage" || !artwork.motion || !artwork.atelier[AeloAtelier::Keys].texture ||
        slot<0 || (slot>7 && (slot<32 || slot>35))) return;
    const F32 strength=llmax(over,release)*(1.f-.7f*press);
    if(strength<.01f)return;
    const Cell source(AeloAtelier::Keys,slot);
    const F32 scale=F32(well.getWidth())/(slot>=32?104.f:94.f);
    const F32 travel=scale*(4.f+3.f*(.5f+.5f*std::sin(time*5.f))+5.f*release);
    const F32 x=.5f*F32(well.mLeft+well.mRight), y=.5f*F32(well.mTop+well.mBottom);
    constexpr F32 stops[]={-30.f,-22.f,22.f,30.f};
    gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ONE);
    gGL.begin(LLRender::TRIANGLES);
    for(int side : {-1,1})
    {
        const auto point=[&](int i,int j)
        {
            const F32 gain=i && j && i<3 && j<3 ? alpha*strength*.39f : 0.f;
            gGL.color4f(side<0?0.f:gain,side<0?gain:0.f,gain,0.f);
            gGL.texCoord2f(source.left+(source.right-source.left)*(.5f+stops[i]/128.f),
                          source.bottom+(source.top-source.bottom)*(.5f+stops[j]/128.f));
            gGL.vertex2f(x+F32(side)*travel+stops[i]*scale,y+stops[j]*scale);
        };
        for(int j=0;j<3;++j)for(int i=0;i<3;++i)
        {
            point(i,j);point(i+1,j);point(i+1,j+1);
            point(i,j);point(i+1,j+1);point(i,j+1);
        }
    }
    gGL.end();
    finish();
}
inline LLColor4 customInk(const Profile& p,bool rail,bool active,bool down,F32 hover)
{
    // The unprinted key sheets differ: Archive is bare leather until selected
    // and Titanium retains its silver surface while pressed.
    const bool engaged=down || hover>.55f;
    if(p.id=="archive")return rgb((active&&!down)||(!rail&&engaged)?p.ink:p.barInk);
    if(p.id=="noir_studio")return rgb(rail&&active&&!down?p.onPrimary:p.ink);
    if(p.id=="titanium" || (rail && p.id!="aura"))return rgb(active&&!down?p.onPrimary:p.ink);
    return rgb(active||engaged?p.onPrimary:p.ink);
}
inline bool folder(std::string_view name,const LLRect& box,F32 alpha)
{
    if(!AeloAtelier::active || !ready(*AeloAtelier::active) || !artwork.atelier[AeloAtelier::Folders].texture)return false;
    constexpr std::array<std::string_view,6> labels{"Animations","Body Parts","Clothing","Hair","Landmarks","Objects"};
    for(S32 i=0;i<6;++i)
        if(name==labels[i] || (i==1 && name=="Body parts"))
        {
            sprite(AeloAtelier::Folders,box,alpha,i);
            return true;
        }
    return false;
}

// At wide sizes continue just the left edge behind the live title. At
// compact sizes crop that empty edge. Never scale the subject non-uniformly.
inline void banner(const LLRect& box,S32 radius,F32 alpha)
{
    const Cell art(AeloAtelier::Banner,frame());
    const S32 width=ll_round(box.getHeight()*360.f/92.f);
    const S32 start=box.mRight-width;
    const auto band=[&](S32 y0,S32 y1,S32 inset)
    {
        const S32 l=box.mLeft+inset,r=box.mRight-inset;
        const F32 v0=F32(y0-box.mBottom)/box.getHeight(),v1=F32(y1-box.mBottom)/box.getHeight();
        if(start>l)art.paint(LLRect(l,y1,start,y0),alpha,0,v0,0,v1);
        art.paint(LLRect(llmax(l,start),y1,r,y0),alpha,F32(llmax(0,l-start))/width,v0,F32(r-start)/width,v1);
    };
    band(box.mBottom,box.mTop-radius,0);
    for(S32 i=0;i<radius;++i)
    {
        const F32 d=F32(i)+.5f;
        band(box.mTop-radius+i,box.mTop-radius+i+1,ll_round(radius-std::sqrt(radius*radius-d*d)));
    }
    finish();
}
inline bool window(const LLRect& box,F32 alpha,S32 header,bool controlsLeft)
{
    const auto* p=AeloAtelier::active;
    if(!p || box.isEmpty())return false;
    const S32 radius=llmin(p->radius,15);
    const auto body=rgb(p->body),rule=rgb(p->frame);
    plate(box,F32(radius),rule,body,alpha);
    if(header>=48 && box.getHeight()>header+20)
    {
        auto page=box;
        page.stretch(-2);
        const F32 tone=p->id=="milk_and_honey" || p->id=="aura" || p->id=="afterimage"?.08f:.035f;
        rounded(page,F32(radius-2),body%alpha,mix(body,rgb(p->accent),tone)%alpha);
    }
    if(header<48 || box.getWidth()<300 || header>box.getHeight() || !ready(*p))return true;
    const LLRect top(box.mLeft+1,box.mTop-1,box.mRight-1,box.mTop-header);
    banner(top,radius-1,alpha);
    gl_line_2d(top.mLeft,top.mBottom,top.mRight,top.mBottom,rule%(.6f*alpha));
    const S32 x=top.mLeft+(p->id=="blush_index"?26:18);
    if(!controlsLeft)
    {
        LLFontGL::getFontSansSerifSmall()->renderUTF8(p->label,0,F32(x),F32(top.mTop-18),
            rgb(p->accent)%alpha,LLFontGL::LEFT,LLFontGL::VCENTER,LLFontGL::BOLD,LLFontGL::NO_SHADOW,S32_MAX,144);
    }
    if(p->id=="noir_studio")
    {
        for(S32 i=box.mLeft+24;i<box.mRight-26;i+=12)
            gl_rect_2d(i,box.mBottom+8,i+6,box.mBottom+3,rule%(.47f*alpha));
    }
    const S32 mid=box.getCenterX(),foot=box.mBottom+6;
    if(p->id=="titanium")
    {
        for(S32 x=mid-36;x<=mid+36;x+=4)
            gl_line_2d(x,foot-2,x,foot+3,rule%alpha);
    }
    if(p->id=="archive")
    {
        for(S32 x=box.mLeft+15;x<box.mRight-20;x+=14)
            for(S32 row=0;row<4;++row)
                gl_rect_2d(x+row,foot+row+1,x+row+7,foot+row,rgb(((x-box.mLeft)/14)%2?0xAB5039:0x3B5B7F)%(.71f*alpha));
    }
    if(p->id=="afterimage")
    {
        for(S32 i=0;i<12;++i)
        {
            const auto tint=rgb(i%2?0x66ECFF:0xBD75FF)%((.7f-.045f*i)*alpha);
            for(S32 side:{-1,1})
            {
                const S32 x=mid+side*(box.getWidth()/2-28-i*8);
                gl_line_2d(x-1,foot-2,x+1,foot+2,tint);
                gl_line_2d(x,foot-2,x+2,foot+2,tint);
            }
        }
    }
    if(p->id=="oxblood")
    {
        for(S32 y=-4;y<=4;++y)
            gl_rect_2d(mid-4+std::abs(y),foot+y+1,mid+5-std::abs(y),foot+y,rgb(y<0?0xAD0E32:0xFEB9BA)%alpha);
    }
    if(p->id=="milk_and_honey")
        for(S32 i=-1;i<=1;++i)
            rounded(rect(mid+10*i,foot,8,i==0?5:3),1.f,rgb(p->primary)%alpha,rule%alpha);
    if(p->id=="blush_index")
    {
        const S32 l=box.mLeft+2;
        for(S32 y=box.mTop-36;y>box.mBottom+14;y-=72)
            rounded(LLRect(l,y+3,l+15,y-3),2.f,LLColor4::white%alpha,rgb(0x71334D)%alpha);
    }
    return true;
}
inline bool draw(const Profile& p,Surface role,const LLRect& box,F32 alpha,F32 hover)
{
    if(role==Surface::Dock || role==Surface::VerticalDock)
        tray(p,box,alpha,role==Surface::VerticalDock,llmin(box.getWidth()/5,box.getHeight()));
    else if(role==Surface::Compass || role==Surface::TopBar)
        trim(p,AeloAtelier::Bar,box,alpha);
    else
    {
        const bool large=role==Surface::Window || role==Surface::Panel || role==Surface::Chat;
        const bool chosen=role==Surface::Selected || role==Surface::UtilitySelected;
        const bool down=role==Surface::Pressed || role==Surface::UtilityPressed;
        const bool field=role==Surface::Field || role==Surface::FieldFocused;
        const bool hot=role==Surface::Hover || role==Surface::UtilityHover || role==Surface::FieldFocused;
        const auto body=rgb(p.body),ink=rgb(p.ink),primary=rgb(p.primary);
        const F32 response=llclamp(hover,0.f,1.f);
        const auto surface=large?body:field?mix(body,p.light?LLColor4::white:LLColor4::black,.42f):
            chosen?primary:mix(body,ink,down?.20f:.055f+.055f*response);
        const auto edge=hot || down?rgb(p.accent):chosen?primary:rgb(p.frame);
        const F32 radius=large?F32(p.radius):llmin(F32(p.radius),F32(box.getHeight())*(p.radius>15?.50f:.29f));
        plate(box,radius,edge,surface,alpha);
        if(!large && !field && box.getHeight()>=14 && box.getWidth()>=14)
        {
            // Restrict highlights to the material inside the original bezel.
            // Keep the flat label area within the theme's contrast range.
            auto well=box;
            well.stretch(-1);
            const F32 sheen=p.id=="titanium"?.20f:p.id=="oxblood"?.115f:p.id=="milk_and_honey"?.095f:.045f;
            const F32 depth=p.id=="titanium"?.12f:p.id=="blush_index"?.07f:.045f;
            auto high=mix(surface,LLColor4::white,down?.012f:sheen);
            auto low=mix(surface,LLColor4::black,depth);
            if(chosen && p.id=="afterimage")low=mix(primary,rgb(0xE88AFF),.63f);
            if(chosen && p.id=="oxblood")high=mix(primary,rgb(0xFC295B),.28f);
            if(down)rounded(well,radius-1.f,low%alpha,high%alpha);
            else rounded(well,radius-1.f,high%alpha,low%alpha);
            if(p.id=="titanium" && chosen && box.getWidth()>40)
            {
                const S32 x=box.mRight-5,y=box.mTop-5;
                rounded(rect(x,y,4,4),2.f,rgb(0xFFA05D)%alpha,rgb(0xFF4C0D)%alpha);
            }
        }
    }
    return true;
}
}
