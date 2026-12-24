// SPDX-License-Identifier: LGPL-2.1-only
// The glass and chrome are ray-traced by design/chroma-2026/liquid.py. Ink,
// pigment, the liquid's level and the room's reflections stay separate, so
// labels hold still while the liquid stretches, sloshes and lets go.
void Hud::word(const std::string& s,S32 x,S32 y,S32 width,F32 px,const LLColor4& color,
               bool bold,LLFontGL::HAlign align) const
{
    if(width<2 || s.empty() || color.mV[3]<=.003f)return;
    const F32 size=px<=14.f?16.f:px<=19.f?20.f:px<=23.f?24.f:36.f;
    const char* name=size==16.f?"AeloDrift16":size==20.f?"AeloDrift20":size==24.f?"AeloDrift24":"AeloDrift36";
    const LLFontDescriptor desc("SansSerif",name,U8(LLFontGL::FILTER_GLYPHS | (bold?LLFontGL::BOLD:LLFontGL::NORMAL)));
    const auto* font=LLFontGL::getFont(desc);
    if(!font){print(utf8str_to_wstring(s),x,y,color,width,1.f,align,LLFontGL::getFontSansSerif(),true);return;}
    const F32 scale=px/size;
    const AurexaProfileDraw::Placed transform(F32(x),F32(y),0.f,scale,scale);
    print(utf8str_to_wstring(s),0,0,color,llceil(width/scale),1.f,align,font,true);
}

void Hud::glyph(const LLRect& r,S32 tile,S32 size,const LLColor4& color)
{
    const auto box=centered(r.getCenterX(),r.getCenterY(),size,size);
    if(mArt.pigment(box,tile*128,1536,128,128,color))return;
    using I=AeloIcons::Icon;
    static constexpr I symbols[]={I::ColorLab,I::Folder,I::Outfit,I::Chat,I::Photo,I::Map,I::Apps,I::ColorLab,
        I::Palette,I::Close,I::Menu,I::Speaker,I::Sort,I::Voice,I::Speaker,I::Bell};
    AeloRPDraw::icon(symbols[tile],box,color);
}

// The Style Match sheet.
void Hud::glass(const LLRect& r,S32 radius)
{
    if(r.isEmpty())return;
    const auto base=mix(rgb(0x101017),mTint,.18f);
    LLRect edge=r;edge.stretch(2);edge.translate(0,-2);
    rounded(edge,F32(radius+2),ink%.12f,rgb(0x030209)%.22f);
    rounded(r,F32(radius),rgb(0x968c96)%.93f,rgb(0x857889)%.87f);
    auto well=r;well.stretch(-1);
    // Use the viewer's existing, bounded scene blur where available.
    const bool opaque=AeloAppearance::tokens.reduceTransparency;
    bool sampled=false;
    if(!opaque && AeloAppearance::sampleScene)
        sampled=AeloAppearance::sampleScene(well,F32(radius-1),1.f,.88f,0.f,1.f);
    const F32 alpha=opaque?1.f:sampled?.86f:.96f;
    rounded(well,F32(radius-1),mix(base,white,.05f)%alpha,
        mix(base,rgb(0x08070b),.48f)%llmin(1.f,alpha+.07f));
    // Your color soaks in from the two corners where the chrome swells.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 breathe=.30f+.05f*std::sin(mTime*1.1f);
    for(F32 side:{1.f,-1.f})
    {
        const F32 x=side>0.f?F32(well.mLeft):F32(well.mRight),y=side>0.f?F32(well.mTop):F32(well.mBottom);
        const F32 wide=side*well.getWidth()*.40f,tall=-side*well.getHeight()*.52f,curve=side*radius;
        const auto put=[&](F32 px,F32 py,F32 a){gGL.color4fv((mTint%a).mV);gGL.vertex2f(px,py);};
        const auto wash=[&](F32 x0,F32 y0,F32 x1,F32 y1,bool flat)
        {
            // Strongest along the outer edge, gone before the text.
            constexpr S32 cells=8;
            for(S32 i=0;i<cells;++i)
            {
                gGL.begin(LLRender::TRIANGLE_STRIP);
                for(S32 j=0;j<=cells;++j)for(S32 k=0;k<2;++k)
                {
                    const F32 along=F32(j)/cells,deep=F32(i+k)/cells;
                    const F32 a=breathe*(1.f-deep)*(1.f-deep)*std::sin(F_PI*along)*std::sin(F_PI*along);
                    if(flat)put(x0+(x1-x0)*along,y0+(y1-y0)*deep,a);
                    else put(x0+(x1-x0)*deep,y0+(y1-y0)*along,a);
                }
                gGL.end();
            }
        };
        wash(x,y-curve,x+wide*.55f,y+tall,false);
        wash(x+curve,y,x+wide,y+tall*.30f,true);
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
    AeloNativePremium::SignatureFinish::chromaRim(r,F32(radius),mTime*1.4f,.8f);
    // The chrome swells round the real corner: its radius is a quarter of the art.
    const S32 size=llmin(radius*4,llmin(r.getWidth(),r.getHeight())*3/4),out=llmax(1,size/90);
    mArt.draw(LLRect(r.mLeft-out,r.mTop+out,r.mLeft-out+size,r.mTop+out-size),512,1664,384,384);
    mArt.draw(LLRect(r.mRight+out-size,r.mBottom-out+size,r.mRight+out,r.mBottom-out),512,1664,384,384,1.f,F_PI);
}

// A bar as it stands this frame. Its click area is the rectangle and stays so.
Glass::Body Hud::body(const LLRect& r,S32 id) const
{
    Glass::Body b;
    const auto& liquid=mLiquid[id];
    b.y=.5f*(r.mTop+r.mBottom);
    b.time=mAnimate?mTime:0.f;
    b.tilt=liquid.slosh.at;
    const F32 hot=id<Count?mHeat[id]:mSay->hasFocus()?.5f:0.f;
    b.ripple=mAnimate?.010f+.040f*hot+.35f*std::abs(liquid.jelly.at):0.f;
    b.at=liquid.at;b.push=mAnimate?.15f*hot:0.f;
    return b;
}

void Hud::bar(const Glass::Body& b,const LLColor4& color,F32 hot,F32 stir,F32 alpha)
{
    const bool opaque=AeloAppearance::tokens.reduceTransparency;
    bool sampled=false;
    if(!opaque && alpha>.98f && AeloAppearance::sampleScene)
        for(S32 i=0;i<b.count;++i)
        {
            const auto& l=b.lumps[i];
            const S32 w=ll_round(2.f*(l.half+l.radius))-2,h=ll_round(2.f*l.radius)-2;
            if(w>8 && h>8)sampled=AeloAppearance::sampleScene(centered(ll_round(l.x),ll_round(b.y),w,h),.5f*h,1.f,.88f,0.f,1.f) || sampled;
        }
    const auto base=mix(rgb(0x101017),mTint,.09f);
    const F32 thick=opaque?1.f:sampled?.62f:.80f;
    const Glass::Outline path(b);
    Glass::glass(b,path,mix(base,white,.06f+.08f*hot)%thick,mix(base,rgb(0x08070b),.48f)%llmin(1.f,thick+.10f),alpha);
    Glass::pour(b,path,Glass::dye(color),alpha,stir);
    Glass::shine(b,path,color,alpha,hot);
    // The same window stands in every drop of glass.
    for(S32 i=0;i<b.count;++i)
    {
        const auto& l=b.lumps[i];
        if(l.radius<10.f)continue;
        const S32 size=ll_round(l.radius*.52f);
        const auto at=centered(ll_round(l.x-l.half-l.radius*.40f),ll_round(b.y+l.radius*.42f),size,size);
        mArt.draw(at,598,112,136,136,alpha*(.42f+.2f*hot));
    }
}

// A small tool has no room for its name, so it grows out underneath.
void Hud::name(S32 id)
{
    if(id<=Drop || id>Tools || mHeat[id]<.02f || mBloom<.9f)return;
    const Bead b=posed(id,false);
    if(mD>=76.f && !pinned(id))return;
    const F32 shown=ease(mHeat[id]);
    const std::string text(labels[id]);
    const F32 wide=26.f+7.6f*text.size(),edge=.5f*b.diameter;
    // Away from the other tools: up, down or out to the side.
    const bool right=!pinned(id) && (id==Chat || id==Tools);
    const bool up=pinned(id)?b.y-edge<90.f:id==Inventory || id==Outfits;
    const F32 reach=SignatureRest::blend(edge-6.f,edge+17.f,shown);
    Glass::Body tag;
    tag.y=right?b.y:b.y+(up?reach:-reach);tag.time=mAnimate?mTime:0.f;tag.ripple=mAnimate?.05f*(1.f-shown)+.01f:0.f;
    const F32 half=.5f*wide*shown;
    const F32 x=llclamp(right?b.x+edge+6.f+half:b.x,.5f*wide+4.f,mW-.5f*wide-4.f);
    tag.add(x,12.f*(.5f+.5f*shown),half-12.f,.30f);
    bar(tag,pigment(),.4f,0.f,shown);
    word(text,ll_round(x),ll_round(tag.y),ll_round(wide)-8,13.f,white%unit(shown*2.f-1.f),true);
}

// One of sixteen poses of the chrome ring (row 512) or drop (row 1024).
// The next pose comes up over the last, so slow movement stays smooth.
bool Hud::metal(const LLRect& r,S32 row,F32 turn,F32 alpha)
{
    turn=(turn-std::floor(turn))*16.f;
    const S32 pose=S32(turn)%16,next=(pose+1)%16;
    const F32 blend=turn-std::floor(turn);
    if(!mArt.draw(r,pose%8*256,row+pose/8*256,256,256,alpha))return false;
    if(blend>.03f)mArt.draw(r,next%8*256,row+next/8*256,256,256,alpha*blend);
    return true;
}

// Liquid standing in a round glass, seen a little from above.
void Hud::pool(F32 x,F32 y,F32 rx,F32 ry,F32 level,F32 tilt,const LLColor4& color,F32 alpha)
{
    if(level<.015f || rx<3.f || alpha<=.01f)return;
    constexpr S32 columns=28;
    const F32 high=llmin(1.04f,level*1.06f)*2.f-1.f,ripple=.018f+.16f*std::abs(tilt);
    const auto deep=mix(color,rgb(0x08040a),.52f),bright=mix(color,white,.30f);
    const F32 chord=std::sqrt(llmax(0.f,1.f-high*high));
    struct Column {F32 x,floor,face,back,top;};
    std::array<Column,columns+1> cut;
    for(S32 i=0;i<=columns;++i)
    {
        const F32 c=-1.f+2.f*i/columns,edge=std::sqrt(llmax(0.f,1.f-c*c));
        const F32 wave=high+tilt*c+ripple*std::sin(4.1f*c+mTime*5.2f);
        const F32 face=llclamp(wave,-edge,edge);
        const F32 u=chord>.05f?c/chord:2.f;
        const F32 back=std::abs(u)<1.f?llclamp(wave+.17f*chord*std::sqrt(1.f-u*u),-edge,edge):face;
        cut[i]={x+c*rx,y-edge*ry,y+face*ry,y+back*ry,y+edge*ry};
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto strip=[&](auto&& low,auto&& up,const LLColor4& a,const LLColor4& b)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(const auto& c:cut)
        {
            gGL.color4fv(a.mV);gGL.vertex2f(c.x,low(c));
            gGL.color4fv(b.mV);gGL.vertex2f(c.x,up(c));
        }
        gGL.end();
    };
    strip([](const Column& c){return c.floor;},[](const Column& c){return c.face;},deep%(.96f*alpha),color%(.92f*alpha));
    strip([](const Column& c){return c.face;},[](const Column& c){return c.back;},bright%(.88f*alpha),mix(color,bright,.4f)%(.80f*alpha));
    // The meniscus: a hairline of light where the liquid meets the glass.
    const auto line=mix(color,white,.72f);
    strip([](const Column& c){return llmax(c.floor,c.face-1.1f);},[](const Column& c){return c.back>c.face+.02f || c.top>c.face+1.f?c.face+.5f:c.face;},
        line%0.f,line%(.85f*alpha*unit(chord*3.f)));
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::material(const Bead& b,const LLColor4& color,F32 hot,F32 phase,bool neutral,const Liquid* liquid)
{
    if(b.opacity<.002f || b.diameter<2.f)return;
    const S32 x=ll_round(b.x),y=ll_round(b.y);
    const F32 alpha=unit(b.opacity),jelly=liquid?liquid->jelly.at:0.f;
    const S32 w=ll_round(b.diameter*(1.f+jelly)),h=ll_round(b.diameter*(1.f-jelly));
    const bool little=w<25;
    const auto box=centered(x,y,w,h);
    if(!little)mArt.draw(centered(x,y-h/15,w*5/4,h*5/4),1024,0,512,512,alpha*.46f);
    const LLColor4 tint=mix(color,white,.10f*hot);
    const bool solid=AeloAppearance::tokens.reduceTransparency;
    if(neutral)
    {
        if(!little && !solid && alpha>.98f && AeloAppearance::sampleScene)
        {
            LLRect sample=box;sample.stretch(-2);
            AeloAppearance::sampleScene(sample,w*.5f,1.f,.9f,0.f,.55f);
        }
        const auto smoke=mix(rgb(0x14121a),mTint,.07f);
        ellipse(box,smoke%(alpha*(solid?1.f:.42f)),smoke%(alpha*(solid?1.f:.60f)));
        if(liquid)pool(b.x,b.y,w*.5f-1.f,h*.5f-1.f,liquid->level.at,liquid->slosh.at,wet(),alpha);
    }
    else ellipse(box,mix(tint,rgb(0x0b050d),.30f)%(alpha*(solid?1.f:.93f)),mix(tint,rgb(0x0b050d),.10f)%(alpha*(solid?1.f:.95f)));
    const F32 full=neutral && liquid?unit(liquid->level.at):neutral?0.f:1.f;
    mArt.pigment(box,0,0,512,512,mix(white,mix(tint,white,.30f),full)%alpha);
    mArt.draw(box,512,0,512,512,alpha*(.86f+.14f*hot),.05f*std::sin(mTime*.9f+phase)+(liquid?liquid->slosh.at*.35f:0.f));
}

// A tool as it stands this frame: it swells under the pointer and floats a little.
Hud::Bead Hud::posed(S32 id,bool down) const
{
    Bead b=mBead[id];
    const F32 wave=std::sin(mTime*1.9f+id*1.28f);
    b.diameter*=1.f+.055f*mHeat[id]-(down?.07f:0.f);
    b.y+=wave*.011f*b.diameter;
    return b;
}

// The neck between the core and a tool. Its outline is the smooth union of
// both circles, so it leaves each one exactly along its edge. Pulled too far
// it thins and breaks; the pigment creeps along it as a tool fills.
void Hud::link(S32 id,bool down)
{
    const auto a=posed(Drop,mGrab==Drop),b=posed(id,down);
    const auto& liquid=mLiquid[id];
    if(!liquid.joined || b.opacity<.02f || mBloom<.02f)return;
    const F32 dx=b.x-a.x,dy=b.y-a.y,distance=std::sqrt(dx*dx+dy*dy);
    const F32 r1=.5f*a.diameter,r2=.5f*b.diameter,size=llmin(a.diameter,b.diameter),gap=distance-r1-r2;
    if(distance<size*.4f || gap>size*1.25f)return;
    const F32 fill=unit(liquid.level.at),strain=unit((gap/size-.30f)/.90f);
    const F32 waist=size*(.098f+.028f*fill-.074f*strain)*(1.f+.07f*std::sin(mTime*2.3f+id));
    const F32 middle=(distance*distance+r1*r1-r2*r2)/(2.f*distance);
    const F32 blend=4.f*(waist*waist-r1*r1+middle*middle);
    if(blend<=0.f)return;
    const F32 half=blend/(2.f*distance);
    const F32 from=llmax(0.f,middle-half),to=llmin(distance,middle+half);
    if(to-from<2.f)return;
    const F32 ax=dx/distance,ay=dy/distance,px=-ay,py=ax;
    const F32 lit=py*.83f-px*.55f;             // the lamps hang upper left
    const auto smooth=[](F32 low,F32 up,F32 v){const F32 t=unit((v-low)/(up-low));return t*t*(3.f-2.f*t);};
    struct Section {F32 x,y,h,alpha,along,swell;};
    constexpr S32 cuts=24;
    std::array<Section,cuts+1> path;
    const auto clear=rgb(0x6b6875),ink=mix(wet(),rgb(0x0b050d),.16f);
    for(S32 i=0;i<=cuts;++i)
    {
        const F32 u=F32(i)/cuts,x=from+(to-from)*u;
        const F32 one=r1*r1-x*x,two=r2*r2-(x-distance)*(x-distance);
        const F32 k=llmax(0.f,blend-std::abs(one-two));
        F32 square=llmax(one,two)+k*k/(4.f*blend);
        // A hovered tool drinks: small swells travel out of the core.
        const F32 along=unit((x-r1)/llmax(1.f,gap)),beat=along*1.2f-mTime*1.15f;
        const F32 swell=std::pow(.5f+.5f*std::cos(F_TWO_PI*beat),3.f)*mHeat[id];
        square+=waist*waist*.75f*swell*std::sin(F_PI*along);
        const F32 rise=smooth(llmin(r1*.80f,from+r1*.3f),r1*.98f,x),fall=1.f-smooth(distance-r2*.98f,llmax(distance-r2*.78f,to-r2*.3f),x);
        path[i]={a.x+ax*x,a.y+ay*x,std::sqrt(llmax(0.f,square)),rise*fall*b.opacity*unit(mBloom*4.f),
                 x,swell};
    }
    static constexpr F32 bands[]={-1.f,-.95f,-.86f,-.72f,-.55f,-.36f,-.12f,.12f,.30f,.42f,.52f,.62f,.76f,.88f,.95f,1.f};
    constexpr S32 count=S32(std::size(bands));
    const auto night=rgb(0x0c0810);
    const auto shade=[&](const Section& s,F32 v)
    {
        // The pigment's front is a circle round the core. It swells towards the tool.
        const F32 rho=std::hypot(s.along,v*s.h),front=r1+fill*(to-r1)+.10f*r1*s.swell;
        const F32 red=1.f-smooth(front*.99f,front+r1*.30f,rho);
        const F32 inside=(1.f-smooth(r1*.93f,r1*1.01f,rho))*(1.f-smooth(.05f,.5f,fill));
        const auto tint=mix(clear,ink,red);
        const F32 body=SignatureRest::blend(.36f,.93f,red),seen=s.alpha*(1.f-inside);
        const F32 m=std::abs(v),side=v*(lit<0.f?-1.f:1.f),power=.45f+.55f*std::abs(lit);
        const F32 edge=smooth(.86f,.98f,m),dark=smooth(.34f,.86f,m)*(1.f-edge);
        const F32 lamp=std::exp(-(side-.50f)*(side-.50f)/.012f)*power,glow=std::exp(-(side+.52f)*(side+.52f)/.055f)*power;
        auto c=mix(tint,night,.66f*dark);
        c=mix(c,mix(tint,white,.42f),.60f*glow);
        c=mix(c,white,llmax(.86f*lamp,.55f*edge));
        return c%(seen*llmax(body,llmax(.88f*lamp,llmax(.74f*edge,.80f*dark))));
    };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for(S32 band=-1;band<count;++band)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for(const auto& s:path)for(S32 k=0;k<2;++k)
        {
            const S32 i=llclamp(band+k,0,count-1);
            const bool outside=band+k<0 || band+k>=count;
            const F32 reach=bands[i]*s.h+(outside?(bands[i]<0.f?-1.f:1.f):0.f);
            const auto c=outside?shade(s,bands[i])%0.f:shade(s,bands[i]);
            gGL.color4fv(c.mV);
            gGL.vertex2f(s.x+px*reach,s.y+py*reach);
        }
        gGL.end();
    }
    gGL.color4f(1.f,1.f,1.f,1.f);
}

void Hud::paintBead(S32 id,bool over,bool down)
{
    if(mBead[id].opacity<.01f || (!mPanel.isEmpty() && mBead[id].rect().mRight>=mPanel.mLeft && !(mDragging && mGrab==id)))return;
    const Bead b=posed(id,down);
    const F32 hot=llmax(mHeat[id],over?.32f:0.f);
    const bool detached=pinned(id) || (mDragging && mGrab==id);
    const auto tint=wet();
    material(b,id==Drop?tint:white,hot,.82f*id,id!=Drop,&mLiquid[id]);
    if(id!=Drop)link(id,down);
    const F32 reveal=id==Drop || detached?1.f:unit((mBloom-.42f)/.49f);
    // White ink sits on a smoked center, independent of sampled hue.
    const F32 full=id==Drop?1.f:unit(mLiquid[id].level.at);
    const F32 glare=unit((AeloAppearance::luminance(tint)-.16f)/.22f)*full;
    if(glare>.02f)
    {
        const S32 shade=ll_round(b.diameter*.98f);
        mArt.draw(centered(ll_round(b.x),ll_round(b.y),shade,shade),1024,0,512,512,.52f*glare);
    }
    if(id!=Drop && reveal<=0.f)return;
    const auto c=white%reveal;
    const S32 d=ll_round(b.diameter),x=ll_round(b.x),y=ll_round(b.y);
    const bool caption=id!=Drop && mD>=76.f && !detached;
    if(id==Drop)
    {
        // The ring breathes on its own. The drop turns over when something happens.
        const S32 ring=ll_round(d*(.80f+.05f*mPulse)),gem=ll_round(d*(.50f+.03f*hot));
        metal(centered(x,y,ring,ring),512,mTime*.055f+.5f*ease(mBloom),.94f);
        const F32 turn=ease(mSpin)*-1.f;
        if(!metal(centered(x,y,gem,gem),1024,turn))glyph(centered(x,y,d,d),Drop,gem,c);
    }
    else
    {
        const S32 glyphSize=ll_round(b.diameter*(caption?.38f:.48f));
        glyph(centered(x,y+(caption?d/15:0),d,d),id,glyphSize,c);
    }
    if(caption)
    {
        std::string label(labels[id]);LLStringUtil::toUpper(label);
        word(label,x,y-ll_round(d*.204f),ll_round(mD)-6,llclamp(.11f*mD,8.5f,14.f),c,true);
    }
    const S32 unread=id==Chat && gIMMgr?gIMMgr->getNumberOfUnreadIM():0;
    if(unread>0)
    {
        const F32 size=llclamp(mD*.25f,17.f,25.f);
        const S32 bx=x+ll_round(d*.36f),by=y+ll_round(d*.36f);
        ellipse(centered(bx,by,ll_round(size)+3,ll_round(size)+3),white%reveal);
        material({F32(bx),F32(by),size,reveal},rgb(0xd8374f),.2f,1.f);
        word(unread>9?"9+":std::to_string(unread),bx,by,ll_round(size)+4,size*.56f,c,true);
    }
    if(mButtons[id] && mButtons[id]->hasFocus())
    {
        const S32 ring=ll_round(d*1.12f);
        metal(centered(x,y,ring,ring),512,mTime*.11f);
    }
}

void Hud::paintWorld()
{
    const S32 y=mStatus.getCenterY();
    const auto& brand=mBox[Brand];
    const S32 d=llclamp(mH/13,38,brand.getWidth()<75?40:68);
    const S32 start=brand.mLeft+(brand.getWidth()<75?19:d/2);
    const S32 mark=ll_round(llmin(d,2*(mH-y-6))*(1.f+.07f*mHeat[Brand]+.5f*mLiquid[Brand].jelly.at));
    if(!metal(centered(start,y,mark,mark),1024,-ease(mSpin)-.16f*ease(mHeat[Brand])))
        glyph(centered(start,y,d,d),Drop,28,white);
    if(brand.getWidth()>=75)
    {
        const S32 l=start+d/2+2;
        const F32 size=llclamp(brand.getWidth()*.10f,18.f,34.f);
        word("aelo",l+1,y-1,90,size,ink, false,LLFontGL::LEFT);
        word("aelo",l,y,90,size,white,false,LLFontGL::LEFT);
        if(brand.getWidth()>177)
        {
            const S32 bar=l+ll_round(size*2.15f)+12;
            gl_rect_2d(LLRect(bar,y+12,bar+1,y-12),silver%.52f);
            const F32 face=llclamp(brand.getWidth()*.048f,11.f,16.f);
            const S32 x=bar+15,w=brand.mRight-x;
            const std::string name=w>=132?"C H R O M A":"CHROMA";
            word(name,x+1,y-1,w,face,ink,false,LLFontGL::LEFT);
            word(name,x,y,w,face,white,false,LLFontGL::LEFT);
        }
    }
    // Every bar runs out of one drop when you arrive, and its words come last.
    const F32 grown=ease(mBorn),said=unit(mBorn*2.4f-1.4f);
    const auto level=[&](S32 id){return mLiquid[id].level.at;};
    const auto swell=[&](S32 id){return 1.f+.05f*mHeat[id]+.8f*mLiquid[id].jelly.at;};
    // A capsule between two sides, as far as it has run out from one of them.
    const auto capsule=[&](Glass::Body& b,F32 l,F32 r,F32 from,S32 id,F32 height)
    {
        l=from+(l-from)*grown;r=from+(r-from)*grown;
        const F32 radius=llmin(.5f*height*(1.f+.5f*mLiquid[id].jelly.at),llmax(2.f,.5f*(r-l)));
        b.add(.5f*(l+r),radius,.5f*(r-l)-radius,level(id));
    };
    const auto& place=mBox[Region];
    if(!place.isEmpty())
    {
        const auto* here=gAgent.getRegion();
        const std::string name=AurexaRLV::blocked("showloc")?"Location hidden":here?here->getName():"World";
        const bool roomy=place.getWidth()>125;
        const F32 h=F32(place.getHeight()),pin=place.mLeft+.5f*h;
        const S32 left=place.mLeft+(roomy?place.getHeight()+6:0);
        auto b=body(place,Region);
        if(roomy)b.add(pin,.5f*h*swell(Region),0.f,llmax(level(Region),.30f));
        capsule(b,F32(left),F32(place.mRight),roomy?pin+h*.6f:F32(place.getCenterX()),Region,h);
        bar(b,pigment(),mHeat[Region],mHeat[Region]);
        if(roomy)
        {
            glyph(centered(ll_round(pin),y,22,22),Places,20,white);
            glyph(centered(place.mRight-19,y,18,18),10,18,white%said);
        }
        word(name,(left+place.mRight)/2-(roomy?6:0),y,place.mRight-left-(roomy?52:12),roomy?16.f:12.f,white%said);
    }
    {
        // Money and the three drops. The sound drop stands as high as the volume.
        auto b=body(mStatus,mHover>=Wallet && mHover<=Alerts?mHover:S32(Wallet));
        F32 warm=0.f;
        const auto& cash=mBox[Wallet];
        if(!cash.isEmpty())capsule(b,F32(cash.mLeft),F32(cash.mRight),F32(cash.mRight),Wallet,F32(cash.getHeight()));
        for(S32 i=Talk;i<=Alerts;++i)b.add(F32(mBox[i].getCenterX()),.5f*mBox[i].getWidth()*swell(i),0.f,level(i));
        for(S32 i=Wallet;i<=Alerts;++i)warm=llmax(warm,mHeat[i]);
        b.push*=.5f;
        bar(b,pigment(),warm*.6f,warm);
        if(!cash.isEmpty())
        {
            const auto money=!gStatusBar || gSavedSettings.getBOOL("ObscureBalanceInStatusBar")?"L$ ••••":
                AeloWallet::shown("L$ "+std::to_string(gStatusBar->getBalance()));
            word(money,cash.getCenterX(),y,cash.getWidth()-12,cash.getWidth()<90?12.f:16.f,white%said);
        }
        for(S32 i=Talk;i<=Alerts;++i)
        {
            const auto& r=mBox[i];
            if(i==Talk && voiceOn())
            {
                // While you speak the microphone fills with green, to your voice.
                Glass::Body live;
                live.y=F32(y);live.time=b.time;live.add(F32(r.getCenterX()),.5f*r.getWidth()*swell(i)-1.f,0.f,level(i));
                Glass::pour(live,Glass::Outline(live),rgb(0x2B9A75),1.f,1.f);
            }
            const bool muted=i==Sound && gSavedSettings.getBOOL("MuteAudio");
            glyph(r,13+i-Talk,r.getWidth()<34?18:21,muted?white%.5f:white);
        }
    }
    const auto& pick=mBox[Pick];
    {
        const bool wide=pick.getWidth()>110;
        const F32 h=F32(pick.getHeight()),jewel=pick.mRight-.5f*h;
        const S32 right=pick.mRight-(wide?pick.getHeight()+6:0);
        auto b=body(pick,Pick);
        capsule(b,F32(pick.mLeft),F32(right),wide?jewel-h*.6f:F32(pick.getCenterX()),Pick,h);
        if(wide)b.add(jewel,.5f*h*swell(Pick),0.f,1.f);
        bar(b,pigment(),mHeat[Pick],mHeat[Pick]);
        const S32 cy=pick.getCenterY();
        glyph(centered(pick.mLeft+23,cy,22,22),7,20,white%said);
        word("Pick color",(pick.mLeft+38+right-12)/2,cy,right-pick.mLeft-44,wide?16.f:12.f,white%said);
        if(wide)
        {
            // The drop you would carry out into the world.
            const S32 ring=ll_round(h*.66f*(1.f+.08f*mHeat[Pick]));
            metal(centered(ll_round(jewel),cy,ring,ring),512,mTime*.05f+.3f*mHeat[Pick],.9f);
            mArt.draw(centered(ll_round(jewel),cy,ring*2/5,ring*2/5),1536,0,512,512,.95f);
        }
    }
    {
        const F32 h=F32(mChat.getHeight()),from=mChat.mLeft+.5f*h;
        auto b=body(mChat,Say);
        b.add(from,.5f*h*(1.f+.8f*mLiquid[Say].jelly.at),0.f,llmax(.34f,level(Say)));
        capsule(b,mChat.mLeft+h+6.f,F32(mChat.mRight),from+h*.6f,Say,h);
        const F32 lit=mSay->hasFocus()?1.f:0.f;
        bar(b,pigment(),lit,.6f*lit);
        glyph(centered(ll_round(from),mChat.getCenterY(),22,22),Chat,20,white);
        if(mSay->getVisible() && said>.5f)drawChild(mSay);
    }
    const auto visible=[&](const Bead& b){return mPanel.isEmpty() || b.x+b.diameter<mPanel.mLeft;};
    // The core lies lowest: every neck climbs over its edge and melts in.
    paintBead(Drop,false,mGrab==Drop);
    for(S32 i=0;i<S32(mPearl.size());++i)
    {
        // Recent colors. The one on its way home is still in the air.
        if(!visible(mPearl[i]) || (mReturn.remaining>.12f && mReturn.into==Pearl+i))continue;
        auto pearl=mPearl[i];
        pearl.diameter*=1.f+.34f*mHeat[Pearl+i];
        material(pearl,mPearls[i],mHeat[Pearl+i],F32(i));
    }
    if(mBloom>.6f)for(S32 i=0;i<5;++i)
    {
        // Stray drops of chrome drift round the necks.
        const F32 a=i*2.39996f+.4f+.10f*std::sin(mTime*.6f+i),reach=mD*(.80f+.10f*std::sin(mTime*.43f+i*2.1f)+(i%2)*1.02f);
        const S32 size=ll_round(llmax(4.f,mD*(.045f+.014f*(i%3))));
        const Bead stray{mBead[Drop].x+reach*std::cos(a),mBead[Drop].y+reach*std::sin(a),F32(size),1.f};
        if(visible(stray))mArt.draw(centered(ll_round(stray.x),ll_round(stray.y),size,size),1536,0,512,512,unit((mBloom-.6f)/.4f)*.95f);
    }
    // Orbit paints the native Tools button once it can be clicked.
    if(mBox[Tools].isEmpty())paintBead(Tools,false,mGrab==Tools);
    const auto free=[&](S32 i){return pinned(i) || (mDragging && mGrab==i);};
    for(S32 i=Inventory;i<Tools;++i)
        if(!free(i))paintBead(i,false,mGrab==i);
    for(S32 i=Inventory;i<Tools;++i)
        if(free(i))paintBead(i,false,mGrab==i);
    if(mGrab<0)for(S32 i=Inventory;i<=Tools;++i)name(i);
}

void Hud::paintPanel()
{
    if(mPanel.isEmpty() || mReveal<.001f)return;
    const LLLocalClipRect clip(getLocalRect());
    const auto& r=mPanel;
    const S32 h=r.getHeight();
    const F32 scale=llclamp(h/774.f,.65f,1.02f);
    const S32 radius=ll_round(scale*44.f);
    glass(r,radius);
    if(mBox[Apply].isEmpty())return;
    const S32 l=mItems.mLeft,right=mItems.mRight,span=right-l;
    const S32 head=mBox[Close].getCenterY()-3;
    word("Style Match",l,head,span-20,36.f*scale,white,false,LLFontGL::LEFT);
    const auto drop=[&](S32 id,F32 size,F32 seen)
    {
        // A small round key: clear until you point at it, then it fills.
        const F32 hot=mHeat[id];
        if(hot<.02f && mLiquid[id].level.at<.02f)return;
        auto b=body(mBox[id],id);
        b.push=0.f;b.add(F32(mBox[id].getCenterX()),.5f*size*(1.f+.8f*mLiquid[id].jelly.at),0.f,mLiquid[id].level.at);
        bar(b,pigment(),hot,hot,seen*unit(hot*3.f));
    };
    drop(Close,31.f,1.f);
    glyph(mBox[Close],9,20+ll_round(mHeat[Close]*2.f),white);
    if(!mBox[Follow].isEmpty())
    {
        const S32 y=mBox[Follow].getCenterY();
        const S32 side=span>=286?93:66;
        const auto text=mFollow?mOutfit.status():colorName(mColors[mChosen])+"   "+hex(mColors[mChosen]);
        word(text,l,y,span-side,18.f*scale,white,false,LLFontGL::LEFT);
        if(span>=286)word("Follow",right-62,y,49,13.f,silver);
        else glyph(centered(right-48,y,20,20),Outfits,17,silver);
        // The tube fills behind a drop of chrome that rolls across.
        auto tube=body(centered(right-18,y,36,20),Follow);
        tube.push=0.f;tube.add(right-18.f,10.f,8.f,mLiquid[Follow].level.at);
        bar(tube,mix(pigment(),white,.12f),mHeat[Follow],0.f);
        const F32 over=mLiquid[Follow].level.at;
        mArt.draw(centered(ll_round(right-26.f+16.f*over),y,16+ll_round(20.f*std::abs(mLiquid[Follow].level.speed)*.05f),16),1536,0,512,512);
    }
    for(S32 i=0;i<5;++i)
        if(i || mPour.remaining<.16f || mPour.into!=Swatch)
            lens(mBox[Swatch+i],mColors[i],mHeat[Swatch+i],mChosen==i);
    const S32 section=mBox[Filter].getCenterY();
    if(h>=325)
    {
        const S32 rule=(section+mBox[Swatch].mBottom)/2;
        gl_rect_2d(LLRect(l,rule,right,rule-1),silver%.26f);
    }
    word(filters[mFilter],l,section,span-103,18.f*scale,white,false,LLFontGL::LEFT);
    glyph(centered(mBox[Filter].mRight-9,section,18,18),12,17,mHeat[Filter]>.5f?white:silver);
    for(S32 id=Previous;id<=Next;++id)
    {
        const auto& box=mBox[id];
        const bool enabled=id==Previous?mPage>0:mPage<maxPage();
        if(enabled)drop(id,28.f,1.f);
        AeloRPDraw::icon(id==Next?AeloIcons::Icon::Forward:AeloIcons::Icon::Back,
            centered(box.getCenterX(),section,14,14),white%(enabled?.95f:.26f));
    }
    if(mMatches.size()==0)
    {
        const S32 y=mItems.getCenterY();
        if(mItems.getHeight()>=118)
        {
            const S32 x=mItems.getCenterX();
            material({F32(x),F32(y+32),43.f,1.f},mColors[mChosen],.6f,0.f);
            glyph(centered(x,y+32,20,20),Drop,21,white);
            word("Items need a visible thumbnail",x,y-30,span,12.f,silver);
        }
        word(mMatches.status(),mItems.getCenterX(),y+(mItems.getHeight()>=118?-9:0),span,14.f,white,true);
    }
    for(S32 i=Result;i<Pearl;++i)
    {
        const auto& slot=mBox[i];
        if(slot.isEmpty())continue;
        const S32 cap=llclamp(slot.getHeight()/6,17,30);
        const LLRect image(slot.mLeft,slot.mTop,slot.mRight,slot.mBottom+cap);
        if(mHeat[i]>.01f)
        {
            auto edge=image;edge.stretch(2);
            rounded(edge,12.f,white%mHeat[i],mix(mTint,white,.55f)%mHeat[i]);
        }
        rounded(image,10.f,rgb(0xb9b4b7),rgb(0x847b81));
        if(!mMatches.draw(index(i),image))
            glyph(image,Drop,25,white%.72f);
        const auto label=mMatches.name(index(i));
        word(label,slot.getCenterX(),slot.mBottom+cap/2,slot.getWidth()-2,13.f*llmax(.84f,scale),white,true);
    }
    const auto& button=mBox[Apply];
    const S32 y=button.getCenterY();
    {
        // The button holds the color you chose and fills as you reach for it.
        auto b=body(button,Apply);
        const F32 tall=.5f*button.getHeight();
        b.add(F32(button.getCenterX()),tall*(1.f+.5f*mLiquid[Apply].jelly.at),.5f*button.getWidth()-tall,mLiquid[Apply].level.at);
        bar(b,mColors[mChosen],.35f+.65f*mHeat[Apply],mHeat[Apply]);
    }
    const S32 x=button.getCenterX();
    const S32 jewel=ll_round(29.f*scale);
    const bool same=packed(mColors[mChosen])==packed(AurexaThemePalette::chromaColor());
    const std::string action=same?"Wearing "+colorName(mColors[mChosen]):"Pour "+colorName(mColors[mChosen]);
    material({F32(x-ll_round((19.f+5.4f*action.size())*scale)),F32(y),F32(jewel)*(1.f+.08f*mHeat[Apply]),1.f},mColors[mChosen],mHeat[Apply],.18f);
    word(action,x+ll_round(14.f*scale),y,span-45,20.f*scale,white,true);
    if(h>=325 && mMatches.size()>0)
    {
        const auto status=maxPage()>0?mMatches.status()+"   ·   "+std::to_string(mPage+1)+" / "+std::to_string(maxPage()+1):mMatches.status();
        word(status,x,button.mTop+11,span,11.f,silver);
    }
}
// A palette swatch: the same glass, leaning, filled to the brim.
void Hud::lens(const LLRect& slot,const LLColor4& color,F32 hot,bool selected)
{
    const F32 d=slot.getWidth()*(.93f+.05f*hot);
    const AurexaProfileDraw::Placed lean(F32(slot.getCenterX()),F32(slot.getCenterY()),-24.f+7.f*hot,.84f,1.f);
    const S32 edge=ll_round(d);
    if(selected)
    {
        ellipse(centered(0,0,edge+7,edge+7),white);
        ellipse(centered(0,0,edge+3,edge+3),ink);
    }
    material({0.f,0.f,d,1.f},color,hot,color.mV[0]*9.f);
}
// A short, tapered string of droplets. Follow the live target as it moves.
void Hud::stream(const Pour& pour,F32 x1,F32 y1)
{
    const F32 lift=llmax(0.f,llmin(.16f*mW,.68f*(mH-llmax(pour.y,y1)-35.f)))*
        llmin(1.f,std::hypot(x1-pour.x,y1-pour.y)/llmax(1.f,mD*4.f));
    const F32 size=llclamp(mD*.31f,17.f,32.f);
    const F32 progress=1.f-pour.remaining;
    for(S32 i=10;i>=0;--i)
    {
        const F32 u=(progress-i*.016f)/.84f;
        if(u<=0.f || u>=1.f)continue;
        const F32 t=u*u*(3.f-2.f*u);
        const F32 x=SignatureRest::blend(pour.x,x1,t);
        const F32 y=SignatureRest::blend(pour.y,y1,t)+lift*std::sin(F_PI*t);
        const F32 fade=unit(llmin(u,1.f-u)*7.f);
        const F32 d=size*(i==0?1.f:.62f-.046f*i)*(.7f+.3f*fade);
        material({x,y,d,fade*(1.f-i*.05f)},mix(pour.to,white,.03f*i),.24f,.4f*i);
    }
}
void Hud::paintPour()
{
    if(mPour.remaining>0.f)
    {
        const auto& box=mBox[mPour.into];
        if(mPour.into==Drop){if(!mBox[Drop].isEmpty())stream(mPour,mBead[Drop].x,mBead[Drop].y);}
        else if(!box.isEmpty())stream(mPour,F32(box.getCenterX()),F32(box.getCenterY()));
    }
    if(mReturn.remaining>0.f && mReturn.into>=Pearl)
    {
        const auto& home=mPearl[mReturn.into-Pearl];
        stream(mReturn,home.x,home.y);
    }
    for(const auto& s:mSplash)
        if(s.life>0.f)material({s.x,s.y,s.size*(.45f+.55f*unit(s.life*1.6f)),unit(s.life*2.2f)},s.color,.5f,s.size);
}
void Hud::paintTag(S32 x,S32 y)
{
    const S32 limit=mPanel.isEmpty()?mW:mPanel.mLeft;
    if(x>limit-12 || limit<200)return;
    const std::string name=colorName(mColors[0]);
    const S32 wide=116+ll_round(7.2f*name.size());
    const S32 dir=x+wide+92<limit?1:-1;
    const S32 end=x+dir*llmin(66,dir>0?limit-x-wide-4:x-wide-4);
    if((end-x)*dir<12)return;
    gl_rect_2d(LLRect(llmin(x,end),y+1,llmax(x,end),y),white%.86f);
    const S32 ring=ll_round(30.f+2.f*std::sin(mTime*2.4f));
    metal(centered(x,y,ring,ring),512,mTime*.16f);
    ellipse(centered(x,y,11,11),white);ellipse(centered(x,y,8,8),mColors[0]);
    const auto r=centered(end+dir*wide/2,y,wide,32);
    auto tag=Glass::Body(r,.22f);
    tag.time=mAnimate?mTime:0.f;tag.ripple=mAnimate?.012f:0.f;
    bar(tag,mColors[0],.3f);
    material({F32(r.mLeft+17),F32(y),22.f,1.f},mColors[0],.3f,0.f);
    word(name,r.mLeft+34,y,wide-100,14.f,white,true,LLFontGL::LEFT);
    word(hex(mColors[0]),r.mRight-12,y,74,12.f,silver,false,LLFontGL::RIGHT);
}
void Hud::paintPicker()
{
    const S32 x=mPending?mSampleX:mX,y=mPending?mSampleY:mY;
    const F32 t=.5f+.5f*std::sin(4.3f*mTime);
    const S32 d=ll_round(40+5*t);
    metal(centered(x,y,d+10,d+10),512,mTime*.35f);
    if(mDragging)
    {
        // Keep the selected pixel clear as the drop is pulled into the world.
        const F32 dx=x+50<mW?34.f:-34.f,dy=y+50<mH?34.f:-34.f;
        material({x+dx,y+dy,25.f+2.f*t,1.f},mTint,.85f,.7f);
        material({x+dx*.61f,y+dy*.61f,7.f+3.f*t,.94f},mTint,.35f,.1f);
    }
    for(S32 k:{-1,1})
    {
        const S32 dx=x+k*16,dy=y+k*16;
        gl_rect_2d(LLRect(dx-6,y+1,dx+6,y-1),white);
        gl_rect_2d(LLRect(x-1,dy+6,x+1,dy-6),white);
    }
    const auto guide=centered(mW/2,41,llmin(354,mW-20),42);
    auto tube=Glass::Body(guide,.24f);
    tube.time=mAnimate?mTime:0.f;tube.ripple=mAnimate?.012f:0.f;
    bar(tube,mTint,.3f);
    word(mDragging?"Release to sample   ·   Esc to cancel":"Click a color   ·   Esc to cancel",
         mW/2,41,guide.getWidth()-14,15.f,white);
}
void Hud::draw()
{
    if(mW<300 || mH<250)return;
    if(sampling()){paintPicker();return;}
    paintWorld();
    if(mNow<mTagUntil)paintTag(mSampleX,mSampleY);
    paintPanel();
    paintPour();
    if(mNow<mHintUntil)
    {
        const S32 l=mPanelOpen?mPanel.mLeft:mW;
        const S32 x=l>300?l/2:mW/2;
        const auto msg=centered(x,85,llmin(352,mW-18),33);
        // It drains while you read it.
        const F32 left=unit(F32(mHintUntil-mNow)/3.f),come=mAnimate?ease((1.f-left)*9.f):1.f,gone=mAnimate?unit(left*14.f):1.f;
        auto note=Glass::Body(centered(x,85,ll_round(SignatureRest::blend(33.f,F32(msg.getWidth()),come)),33),.08f+.62f*left);
        note.time=mAnimate?mTime:0.f;note.ripple=mAnimate?.012f+.05f*(1.f-come):0.f;
        bar(note,pigment(),.3f,0.f,gone);
        word(mHint,x,85,msg.getWidth()-16,13.f,white%(gone*unit(come*2.f-1.f)));
    }
}
