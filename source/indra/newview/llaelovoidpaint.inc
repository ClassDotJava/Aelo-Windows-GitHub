// SPDX-License-Identifier: LGPL-2.1-only
// The part of VOID that lies on the glass: letters cut with it, badges broken
// out of it, the crack that is the dial, and its own two windows.

// A shape with straight sides, filled from its middle.
template<class Tone> void shape(const Point* at,S32 count,const Tone& tone)
{
    Point m;
    for(S32 i=0;i<count;++i){m.x+=at[i].x/count;m.y+=at[i].y/count;}
    const auto corner=[&](const Point& p){gGL.color4fv(LLColor4(tone(p)).mV);gGL.vertex2f(p.x,p.y);};
    for(S32 i=0;i<count;++i){corner(m);corner(at[i]);corner(at[(i+1)%count]);}
}
inline void line(const Point& a,const Point& b,F32 half,const LLColor4& tone){Hollow::crack(a.x,a.y,b.x,b.y,half,half,tone,tone);}
inline void begin(){AeloNativePremium::Isoline::plain();gGL.begin(LLRender::TRIANGLES);}
inline void end(){gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);}

// ---------------------------------------------------------------- words
void Hud::label(const std::string& words,Point at,F32 size,F32 lit,F32 alpha) const
{
    if(alpha<.01f)return;
    const F32 wide=measure(words,size,Face::Bold),y=mH-at.y;
    stain(at.x,y,wide,1.35f*size,0.f,.74f*alpha);
    write(words,at,size,mix(pale,LLColor4::white,lit)%alpha,Face::Bold);
    if(lit<.02f)return;
    // The crack under it opens from its middle.
    const F32 w=.5f*wide*lit,u=size/14.5f;
    const Point p[]={{at.x-w,y-11.5f*u},{at.x-4.f*u,y-13.f*u},{at.x+3.f*u,y-11.f*u},{at.x+w,y-12.5f*u}};
    begin();
    for(S32 i=0;i<3;++i)line(p[i],p[i+1],.55f*u,warm%(lit*alpha));
    end();
}
void Hud::badge(S32 count,Point at,F32 alpha) const
{
    if(count<=0 || alpha<.01f)return;
    // It drops in out of the dark and settles.
    const F32 come=mMotion?SignaturePiece::land(mBadge/.7f):1.f,k=llmax(.78f,scene().k)*(1.f+.9f*(1.f-come)),x=at.x,y=mH-at.y;
    const auto word=count>99?std::string("99+"):std::to_string(count);
    const F32 more=llmax(0.f,measure(word,13.f*k,Face::Bold)-9.f*k);
    SignatureRest::glow(x,y,(23.f*k+more),23.f*k,glowing%(.85f*alpha));
    const F32 c=std::cos(-.2f),n=std::sin(-.2f);
    Point p[]={{-11.f,6.f},{2.f,12.f},{12.f,3.f},{8.f,-10.f},{-7.f,-9.f}};
    for(auto& v:p){const F32 a=v.x*k+(v.x>0.f?.5f:-.5f)*more,b=v.y*k;v={x+a*c-b*n,y+a*n+b*c};}
    begin();
    shape(p,5,[&](const Point& v){return mix(pale,LLColor4::white,unit(.5f+(v.y-y)/(20.f*k)))%alpha;});
    for(S32 i=0;i<5;++i)line(p[i],p[(i+1)%5],.4f*k,LLColor4::white%alpha);
    end();
    write(word,at,13.f*k,rgb(0x2a0a52)%alpha,Face::Plain);
}
void Hud::tip(const std::string& words,Point at,F32 alpha) const
{
    const F32 size=px(13.f),wide=measure(words,size,Face::Bold)+22.f,tall=1.95f*size;
    const F32 x=llclamp(at.x,.5f*wide+6.f,mW-.5f*wide-6.f),y=mH-at.y;
    const auto s=Hollow::slab(LLRect(ll_round(x-.5f*wide),ll_round(y+.5f*tall),ll_round(x+.5f*wide),ll_round(y-.5f*tall)),6.f);
    AeloNativePremium::Isoline::plain();
    Hollow::fill(s,rgb(0x1a0f33)%(.96f*alpha),rgb(0x08030f)%(.96f*alpha));
    Hollow::edges(s,.45f,LLColor4::white%(.85f*alpha),violet%(.9f*alpha));
    write(words,{x,at.y},size,LLColor4::white%alpha,Face::Bold);
}
// Type that was cut in two when the glass went. The cut runs up to the right.
void Hud::cut(const std::string& words,Point at,F32 size,F32 alpha) const
{
    const F32 wide=measure(words,size,Face::Bold),y=mH-at.y,left=at.x-.5f*wide-9.f,right=at.x+.5f*wide+9.f;
    stain(at.x,y,wide,1.3f*size,0.f,.80f*alpha);
    constexpr S32 strips=6;
    for(S32 i=0;i<strips;++i)
    {
        const S32 l=ll_round(mixed(left,right,F32(i)/strips)),r=ll_round(mixed(left,right,F32(i+1)/strips));
        const S32 middle=ll_round(y+size*mixed(-.17f,.14f,(i+.5f)/strips));
        {
            const LLLocalClipRect clip(LLRect(l,ll_round(y+size)+2,r,middle));
            write(words,{at.x+1.f,at.y-.6f},size,LLColor4::white%alpha,Face::Bold);
        }
        {
            const LLLocalClipRect clip(LLRect(l,middle-1,r,ll_round(y-size)-2));
            write(words,{at.x-1.f,at.y+.4f},size,mix(LLColor4::white,pale,.6f)%alpha,Face::Bold);
        }
    }
}
// V O I D, in pieces that keep a little apart. Reached for, they close up.
void Hud::drawWord(F32 alpha) const
{
    struct Part {S32 count;Point at[5];};
    static constexpr Part parts[]={
        {4,{{0,0},{17,0},{33,45},{24,62}}},{5,{{33,45},{49,0},{66,0},{42,62},{24,62}}},
        {5,{{86,14},{100,0},{108,17},{102,24},{102,31}}},{4,{{86,14},{102,31},{102,38},{86,48}}},{4,{{100,0},{126,0},{118,17},{108,17}}},
        {5,{{126,0},{140,14},{140,30},{124,26},{118,17}}},{5,{{140,30},{140,48},{126,62},{118,45},{124,38}}},{3,{{140,30},{124,38},{124,26}}},
        {5,{{126,62},{100,62},{102,45},{108,45},{118,45}}},{4,{{100,62},{86,48},{102,38},{108,45}}},
        {4,{{160,0},{177,0},{177,30},{160,22}}},{4,{{160,22},{177,30},{177,62},{160,62}}},
        {4,{{197,0},{214,0},{214,62},{197,62}}},{5,{{214,0},{230,0},{250,17},{232,23},{214,16}}},{4,{{250,17},{250,44},{232,40},{232,23}}},
        {5,{{250,44},{230,62},{214,62},{214,46},{232,40}}}};
    const auto& s=scene();
    const F32 b=mLetters.value,k=.72f*s.k;
    const Point o=s.left(22.f,20.f);
    SignatureRest::glow(o.x+125.f*k,mH-o.y-31.f*k,170.f*k,58.f*k,glowing%(.34f*alpha));
    begin();
    for(S32 i=0;i<S32(std::size(parts));++i)
    {
        const auto& q=parts[i];
        Point m;
        for(S32 j=0;j<q.count;++j){m.x+=q.at[j].x/q.count;m.y+=q.at[j].y/q.count;}
        const F32 r0=SignaturePiece::chance(i,1)-.5f,r1=SignaturePiece::chance(i,2)-.5f,r2=SignaturePiece::chance(i,3)-.5f;
        const F32 out=b*(2.f+(mMotion?.8f*std::sin(.7f*mAge+2.1f*i):0.f)),turn=.16f*r2*b,c=std::cos(turn),n=std::sin(turn);
        Point at[5];
        for(S32 j=0;j<q.count;++j)
        {
            const F32 x=q.at[j].x-m.x,y=q.at[j].y-m.y;
            at[j]={o.x+(m.x+2.4f*r0*out+x*c-y*n)*k,mH-o.y-(m.y+2.4f*r1*out+x*n+y*c)*k};
        }
        shape(at,q.count,[&](const Point& v)
        {
            // White above, the light of the hole below.
            const F32 e=unit((mH-o.y-v.y)/(62.f*k));
            const auto low=i%3?rgb(0xb58cff):rgb(0xffb3cc);
            return (e<.5f?mix(LLColor4::white,rgb(0xded2ff),2.f*e):e<.78f?mix(rgb(0xded2ff),low,(e-.5f)/.28f):mix(low,rgb(0xfff1f6),(e-.78f)/.22f))%alpha;
        });
        for(S32 j=0;j<q.count;++j)line(at[j],at[(j+1)%q.count],.12f,LLColor4::white%(.55f*alpha));
    }
    end();
}

// ---------------------------------------------------------------- the top and the dock
void Hud::drawTop(F32 alpha)
{
    const auto& s=scene();
    const F32 k=s.k;
    drawWord(alpha);
    const F32 money=px(15.5f),wide=measure(mBalance,money,Face::Bold);
    const Point coin{s.coinX+22.f*k,s.coinY+.5f*k};
    stain(coin.x+.5f*wide,mH-coin.y,wide,1.3f*money,0.f,.66f*alpha);
    write(mBalance,coin,money,mix(pale,LLColor4::white,.55f+.45f*mHover[Balance])%alpha,Face::Bold,LLFontGL::LEFT);

    const Point name=s.top(799.f,32.f),under=s.top(799.f,54.f);
    cut(mPlace,name,fitted(mPlace,px(19.f),Face::Bold,llmin(420.f*k,.34f*mW),.62f),alpha);
    const F32 small=px(13.f),span=measure(mClock,small,Face::Plain),lit=mHover[Place];
    stain(under.x,mH-under.y,span,1.3f*small,0.f,.72f*alpha);
    write(mClock,under,small,mix(haze,LLColor4::white,lit)%alpha);

    // A crack through what is off.
    begin();
    for(const auto& t:s.small)if(!t.on)
        line({t.x-14.f*k,mH-t.y-14.f*k},{t.x+14.f*k,mH-t.y+14.f*k},.9f*k,alarm%alpha);
    end();
}
void Hud::drawDock(F32 alpha)
{
    const auto& s=scene();
    const F32 k=s.k;
    for(S32 i=0;i<=Tools;++i)
    {
        const auto& t=s.tools[i];
        const F32 a=alpha*ramp(t.in,.6f,1.f)*(1.f-unit(t.deep.x));
        label(labels[i],s.dock(t.hx,821.f),px(14.5f),unit(llmax(mHover[i],i==Tools && mOver?1.f:0.f,t.lit.x)),a);
        if(i==Chat){const Point p=s.dock(t.x+36.f,t.y-34.f);badge(mUnread,p,a);}
    }
    const bool falling=!mDragged.isDead() && s.holeLit.to>.9f;
    const F32 lit=llmax(mHover[Hole],falling?1.f:0.f);
    if(lit>.02f && !(s.eat>0.f && s.eat<1.f))
    {
        const bool gone=s.eating || (mStills && !mTaken.empty());
        const Point at=s.alone || s.level>.9f?Point{s.holeX.x,s.holeY.x+.30f*s.holeW.x}:s.dock(799.f,828.f);
        label(falling?"Let go and it falls in":gone?"Give the world back":mStills?"Swallow every window":"Swallow the world",at,px(14.5f),lit,alpha*lit);
    }
}
// What the paintings show while the living tools cannot be drawn.
void Hud::drawStills(F32 alpha)
{
    const auto& s=scene();
    const F32 k=s.k;
    AeloNativePremium::Isoline::plain();
    Hollow::veil(-40.f,-40.f,mW+40.f,86.f*k,70.f*k,LLColor4(.012f,.004f,.03f,.90f*alpha));
    Hollow::veil(-40.f,mH-52.f*k,mW+40.f,mH+40.f,34.f*k,LLColor4(.012f,.004f,.03f,.80f*alpha));
    const auto put=[&](S32 thing,Point at,F32 wide,F32 turn,F32 seen)
    {
        const auto& c=Art::STILLS[thing];
        const F32 fit=c.h>c.w?wide*c.w/c.h:wide;
        const SignaturePiece::Cut cut{c.x,c.y,c.w,c.h,.5f*c.w,.5f*c.h,0,0,0,0,0.f};
        SignaturePiece::put(mArt,cut,{at.x,mH-at.y,fit,turn},LLColor4(1.f,1.f,1.f,seen));
    };
    Hollow::hole(s.holeX.x,mH-s.holeY.x,.8f*s.holeW.x,alpha,0.f,s.holeLit.x);
    for(const auto& t:s.tools)put(t.thing,s.dock(t.x,t.y),96.f*k*t.size.x,0.f,alpha);
    for(const auto& t:s.small)put(t.thing,{t.x,t.y},40.f*k*t.size.x,0.f,alpha*(t.on?1.f:.5f));
    put(AeloVoid::COIN,{s.coinX,s.coinY},32.f*k,0.f,alpha);
}
// Windows that fell in: pieces of glass with what they were behind it.
void Hud::drawPieces()
{
    const auto& s=scene();
    const F32 k=llmax(.72f,s.k),seen=shown();
    if(seen<.01f)return;
    for(S32 i=0;i<S32(mPieces.size());++i)
    {
        const auto& p=mPieces[i];
        const F32 heat=mHover[Kept+i],grow=unit(p.size.value)*(1.f+.10f*heat);
        if(grow<.02f)continue;
        const F32 turn=mMotion?.14f*std::sin(.5f*mAge+p.seed)+.10f:.06f;
        SignatureRest::glow(p.x,mH-p.y,54.f*k*grow,48.f*k*grow,glowing%((.42f+.4f*heat)*seen));
        {
            const AurexaProfileDraw::Placed at(p.x,mH-p.y,turn*RAD_TO_DEG*(1.f-heat),k*grow,k*grow);
            const auto shape_=Hollow::slab(LLRect(-31-i%3,26,31+i%2,-26),13.f);
            AeloNativePremium::Isoline::plain();
            Hollow::fill(shape_,rgb(0x1b1036)%(.95f*seen),rgb(0x05020c)%(.95f*seen));
            if(!Hollow::living(p.thing,0.f,1.f,76.f,seen))Hollow::hole(0.f,0.f,40.f,seen,0.f,heat);
            AeloNativePremium::Isoline::plain();
            Hollow::edges(shape_,.65f+.3f*heat,LLColor4::white%(.95f*seen),violet%seen);
        }
        if(heat>.02f)label(p.name,{p.x,p.y-44.f*k},px(13.f),heat,heat*seen);
    }
}

// ---------------------------------------------------------------- the dial
void Hud::drawDial() const
{
    const auto& s=scene();
    if(mStills || s.intro<1.f)return;
    using AeloVoid::Scene;
    const F32 k=llmax(.62f,s.k),lit=mGripped?1.f:unit(mHover[Star]),fade=(.35f+.65f*ramp(s.level,.02f,.12f))*(s.eat>0.f && s.eat<1.f?.4f:1.f);
    const auto at=[&](S32 i){const Point p=s.notch(i);return Point{p.x,mH-p.y};};
    const Point star=[&]{const Point p=s.star(s.level);return Point{p.x,mH-p.y};}();
    begin();
    for(S32 i=0;i+1<Scene::NOTCHES;++i)line(at(i),at(i+1),2.1f*k,night%(.62f*fade));
    for(S32 i=0;i+1<Scene::NOTCHES;++i)line(at(i),at(i+1),.3f*k,rgb(0xf0e8ff)%(.62f*fade));
    // It is alight as far as your view is broken.
    for(S32 pass=0;pass<3;++pass)for(S32 i=0;i+1<Scene::NOTCHES;++i)
    {
        const Point a=at(i),b=at(i+1);
        if(a.y>=star.y)break;
        const Point c=b.y>star.y?star:b;
        const LLColor4 tone=pass==0?glowing%(.20f*fade):pass==1?rgb(0x783cff)%(.8f*fade):rgb(0xfff3f8)%fade;
        line(a,c,pass==0?8.f*k:pass==1?2.8f*k:.95f*k,tone);
    }
    end();
    const F32 r=(26.f+7.f*lit)*k*(1.f+(mMotion?.07f*std::sin(2.6f*mAge):0.f));
    SignatureRest::glow(star.x,star.y,1.7f*r,1.7f*r,glowing%(.8f*fade));
    SignatureRest::glow(star.x,star.y,.72f*r,.72f*r,rgb(0xffc4d8)%fade);
    SignatureRest::glow(star.x,star.y,.34f*r,.34f*r,LLColor4::white%fade);
    begin();
    const F32 spin=mMotion?-.16f*mAge:-.2f;
    for(S32 i=0;i<4;++i)
    {
        const F32 a=spin+i*F_PI_BY_TWO,c=std::cos(a),n=std::sin(a),long_=r*(i%2?.8f:1.25f),half=2.2f*k;
        const Point p[]={{star.x-n*half,star.y+c*half},{star.x+c*long_,star.y+n*long_},{star.x+n*half,star.y-c*half}};
        shape(p,3,[&](const Point& v){return LLColor4::white%((AeloVoid::length(v.x-star.x,v.y-star.y)>.5f*long_?.25f:.95f)*fade);});
    }
    end();
    if(lit>.02f || (s.want!=s.level && std::abs(s.want-s.level)>.02f) || s.level<.05f)
    {
        const std::string words=s.level<.05f?"Healed":s.level>.97f?"Only you":llformat("%d%% broken",ll_round(100.f*s.level));
        const F32 room=.5f*measure(words,px(13.f),Face::Bold)+40.f*k;
        tip(words,{star.x-room,mH-star.y},lit>.02f?llmax(.35f,lit):.85f);
    }
}
void Hud::drawNote() const
{
    if(mUntil<=mNow || mNote.empty())return;
    const auto& s=scene();
    const F32 a=unit(F32(mUntil-mNow)*2.5f)*(mMotion?ramp(F32(mNow-mSince),0.f,.35f):1.f);
    const F32 top=px(17.f),low=px(14.f);
    const Point at=s.dock(799.f,mMore.empty()?612.f:596.f);
    const F32 room=mW-36.f,rise=mMotion?10.f*(1.f-landing(F32(mNow-mSince)/.5f)):0.f;
    const auto put=[&](const std::string& words,F32 y,F32 size,Face face,const LLColor4& tone)
    {
        size=fitted(words,size,face,room,.6f);
        const F32 wide=measure(words,size,face);
        stain(at.x,mH-y,wide,2.1f*size,0.f,.86f*a);
        write(words,{at.x,y},size,tone%a,face,LLFontGL::HCENTER,room+4.f);
    };
    put(mNote,at.y+rise,top,Face::Bold,LLColor4::white);
    if(!mMore.empty())put(mMore,at.y+rise+1.45f*top,low,Face::Plain,haze);
}

// ---------------------------------------------------------------- its own windows
// They tear open from the middle and are read when they are open.
LLRect Hud::grown(F32 seconds) const
{
    const F32 g=mMotion?mixed(.18f,1.f,landing(mSheet/seconds)):1.f;
    const S32 x=mPanel.getCenterX(),y=mPanel.getCenterY(),w=ll_round(.5f*g*mPanel.getWidth()),h=ll_round(.5f*g*mPanel.getHeight());
    return LLRect(x-w,y+h,x+w,y-h);
}
void Hud::drawCross(const LLRect& box,F32 heat,F32 alpha) const
{
    const F32 x=F32(box.getCenterX()),y=F32(box.getCenterY()),r=(6.4f+1.2f*heat)*llmax(.8f,mUnit);
    if(heat>.01f)SignatureRest::glow(x,y,2.6f*r,2.6f*r,glowing%(.8f*heat*alpha));
    begin();
    line({x-r,y-r},{x+r,y+r},.8f,mix(pale,LLColor4::white,heat)%alpha);
    line({x-r,y+r},{x+r,y-r},.8f,mix(pale,LLColor4::white,heat)%alpha);
    end();
}
void Hud::drawFan()
{
    const auto paper=Finish::paper("void");
    const F32 u=mUnit,on=mMotion?unit(mSheet/.12f):1.f,read=mMotion?ramp(mSheet,.22f,.46f):1.f;
    Hollow::window(paper,grown(.40f),on,mMotion);
    const F32 left=F32(mPanel.mLeft),top=F32(mPanel.mTop),cx=F32(mPanel.getCenterX()),cy=F32(mPanel.getCenterY());
    if(read<.01f)return;
    write("More that it took from you",{left+24.f*u,mH-top+24.f*u},llmax(12.5f,15.f*u),LLColor4::white%read,Face::Bold,LLFontGL::LEFT,440.f*u);
    drawCross(mBox[Close],mHover[Close],read);
    for(S32 i=0;i<AeloVoid::MORE;++i)
    {
        // They come up out of the middle, one after another.
        const F32 t=mMotion?landing((mSheet-.14f-.025f*i)/.42f):1.f,heat=unit(mHover[More+i]),kick=Lent::kick[AeloVoid::MAP+i];
        const F32 hx=left+(290.f+(i%4-1.5f)*138.f)*u,hy=top-(104.f+(i/4)*136.f)*u;
        const F32 x=mixed(cx,hx,t),y=mixed(cy,hy,t)+(mMotion?3.5f*u*std::sin(.9f*mAge+1.9f*i):0.f)+4.f*u*heat;
        const F32 wide=(1.f+.20f*heat+.18f*std::sin(F_PI*kick))*80.f*u*mixed(.4f,1.f,t),seen=read*unit(1.4f*t);
        SignatureRest::glow(x,y,.86f*wide,.86f*wide,rgb(0x5729e6)%((.16f+.5f*heat)*seen));
        if(!Hollow::living(AeloVoid::MAP+i,x,y,1.72f*wide,seen,mMotion?.05f*std::sin(.42f*mAge+i):0.f))
        {
            const auto& c=Art::STILLS[AeloVoid::MAP+i];
            const SignaturePiece::Cut still{c.x,c.y,c.w,c.h,.5f*c.w,.5f*c.h,0,0,0,0,0.f};
            SignaturePiece::put(mArt,still,{x,y,wide*c.w/llmax(c.w,c.h)},LLColor4(1.f,1.f,1.f,seen));
        }
        label(more[i],{hx,mH-hy+62.f*u},llmax(11.5f,14.f*u),heat,seen);
    }
    const auto& key=mBox[List];
    Hollow::key(paper,key,false,mButton[List] && mButton[List]->hasFocus(),mButton[List] && mButton[List]->hasMouseCapture()?1.f:0.f,unit(mHover[List]),read);
    write("Full list of tools",{F32(key.getCenterX()),F32(mH-key.getCenterY())},llmax(11.5f,13.5f*u),mix(pale,LLColor4::white,mHover[List])%read,Face::Bold);
}
void Hud::drawSettings()
{
    const auto paper=Finish::paper("void");
    const F32 u=mUnit,on=mMotion?unit(mSheet/.12f):1.f,read=mMotion?ramp(mSheet,.18f,.40f):1.f;
    Hollow::window(paper,grown(.34f),on,mMotion);
    if(read<.01f)return;
    write("Void",{mPanel.mLeft+18.f*u,F32(mH-mPanel.mTop)+22.f*u},17.f*u,LLColor4::white%read,Face::Bold,LLFontGL::LEFT);
    drawCross(mBox[Close],mHover[Close],read);
    static constexpr const char* rows[]={"Motion","Sounds","Size","Themes","Notifications"};
    const bool set[]={gSavedSettings.getBOOL("AeloVoidMotion"),gSavedSettings.getBOOL("AeloVoidSounds")};
    for(S32 i=0;i<Count-Choice;++i)
    {
        const auto& box=mBox[Choice+i];
        const F32 heat=unit(mHover[Choice+i]),seen=read*(mMotion?ramp(mSheet,.16f+.05f*i,.40f+.05f*i):1.f);
        const F32 y=F32(mH-box.getCenterY()),l=box.mLeft+12.f*u,r=box.mRight-12.f*u;
        LLRect lying=box;lying.stretch(0,-2);
        Hollow::row(paper,lying,heat,0.f,seen);
        write(rows[i],{l+3.f*heat,y},13.5f*u,mix(pale,LLColor4::white,heat)%seen,Face::Bold,LLFontGL::LEFT);
        if(i<2)
        {
            // Alive when it is on, shut when it is off.
            const F32 x=r-11.f*u;
            if(set[i])Hollow::hole(x,F32(box.getCenterY()),(46.f+6.f*heat)*u,seen,mMotion?.4f*mAge:0.f,heat);
            else {begin();line({x-9.f*u,box.getCenterY()-2.f*u},{x+9.f*u,box.getCenterY()+2.f*u},.7f,violet%(.9f*seen));end();}
            write(set[i]?"On":"Off",{x-26.f*u,y},12.5f*u,(set[i]?LLColor4(LLColor4::white):paper.muted)%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else if(i==Size-Choice)
        {
            Hollow::slider(paper,box,true,mSize.from,mSize.to,mSize.handle(),6.4f*u,mSizing?1.f:heat,seen);
            write(mSize.words(),{r,y},12.5f*u,mix(paper.muted,LLColor4::white,heat)%seen,Face::Plain,LLFontGL::RIGHT);
        }
        else
        {
            const F32 x=r-7.f*u+2.f*heat,c=F32(box.getCenterY()),q=4.6f*u;
            begin();
            line({x-.6f*q,c+q},{x+.4f*q,c},.6f,mix(violet,LLColor4::white,.4f+.6f*heat)%seen);
            line({x+.4f*q,c},{x-.6f*q,c-q},.6f,mix(violet,LLColor4::white,.4f+.6f*heat)%seen);
            end();
        }
    }
}
LLRect Hud::directoryPlace(S32 span,S32 tall) const
{
    const S32 low=ll_round(170.f*mK),left=(mW-span)/2;
    if(left<24 || low+tall+58>mH-8)return LLRect();
    const S32 top=llmin(mH-58-8,low+tall+(mH-58-8-low-tall)/2);
    return LLRect(left,top,left+span,top-tall);
}
void Hud::drawDirectory(const LLRect& box,const std::string& title)
{
    Hollow::window(Finish::paper("void"),LLRect(box.mLeft-12,llmin(mH-6,box.mTop+44),box.mRight+12,box.mBottom-12),1.f,mMotion);
    SignaturePiece::write(title,box.mLeft+8.f,box.mTop+22.f,F32(box.getWidth()-60),17.f,LLColor4::white,Face::Bold,LLFontGL::LEFT);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

// ---------------------------------------------------------------- tools somebody added
// Loose pieces of glass at the lower left, in as many rows as they need.
void Hud::toolSeats(S32 places,std::vector<LLRect>& seats) const
{
    if(panel() || !usable() || shown()<.6f)return;
    const auto& s=scene();
    const F32 k=llmax(.82f,s.k);
    const S32 size=ll_round(44.f*k),step=size+6,right=ll_round(s.dock(250.f,0.f).x);
    const bool beside=(right-14)/step>=1;
    const S32 across=beside?(right-14)/step:llmax(1,(mW-28)/step),low=beside?14:ll_round(172.f*s.k);
    for(S32 i=0;i<places;++i)
    {
        const S32 y=low+size/2+(i/across)*step;
        if(y+size/2>mH-ll_round(90.f*s.k))break;
        seats.push_back(centered(14+size/2+step*(i%across),y,size,size));
    }
}
void Hud::drawToolSeat(const LLRect& seat,const std::string&,Glyph glyph,const AeloToolSeat::Face& face)
{
    // It falls out of the dark, lands and rings.
    const F32 land=mMotion?AeloToolSeat::press(face,.42f):1.f,ring=mMotion?AeloToolSeat::ringing(face,.9f):0.f;
    const F32 seen=(face.held?.24f:face.open && !face.target?.55f:1.f)*(face.carried?1.f:shown()),heat=face.target?1.f:face.heat;
    const F32 x=.5f*(seat.mLeft+seat.mRight),y=.5f*(seat.mBottom+seat.mTop)+(mMotion && !face.held?1.6f*std::sin(.9f*mAge+.07f*seat.mLeft):0.f);
    const F32 grow=land*(1.f+.08f*heat-(face.down?.07f:0.f));
    SignatureRest::glow(x,y,.95f*seat.getWidth(),.95f*seat.getWidth(),glowing%((.22f+.5f*heat+.6f*ring*ring)*seen));
    const S32 half=seat.getWidth()/2;
    {
        const AurexaProfileDraw::Placed at(x,y,(.25f*ring*ring*std::cos(19.f*ring)+.04f*std::sin(.31f*seat.mLeft))*RAD_TO_DEG,grow,grow);
        const auto s=Hollow::slab(LLRect(-half,half,half,-half),9.f);
        AeloNativePremium::Isoline::plain();
        Hollow::fill(s,mix(rgb(0x1d1238),violet,.30f*heat)%(.94f*seen),rgb(0x05020c)%(.94f*seen));
        Hollow::edges(s,.45f+.35f*heat,LLColor4::white%((.62f+.38f*heat)*seen),violet%((.7f+.3f*heat)*seen));
        if(face.open)
        {
            begin();
            line({-.22f*half,0.f},{.22f*half,0.f},.7f,pale%seen);line({0.f,-.22f*half},{0.f,.22f*half},.7f,pale%seen);
            end();
        }
    }
    if(!face.open)
    {
        const S32 size=ll_round(1.02f*half*grow);
        AeloRPDraw::icon(glyph,centered(ll_round(x),ll_round(y),size,size),mix(pale,LLColor4::white,heat)%seen);
    }
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
}

void Hud::draw()
{
    if(mW<1 || mH<1 || mOwner!=gAgentID || !usable())return;
    const F32 alpha=shown();
    if(mStills)drawStills(alpha);
    if(alpha>.01f){drawTop(alpha);drawDock(alpha);}
    drawPieces();
    drawDial();
    drawNote();
    if(mFan)drawFan();
    else if(mSettings)drawSettings();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f,1.f,1.f,1.f);
}
