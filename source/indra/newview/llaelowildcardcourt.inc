// SPDX-License-Identifier: LGPL-2.1-only
// The Wild Court: nine animals who live in the cards and the hare who deals
// them. This file only draws and moves. What a card opens is decided in the HUD
// and at the Dealer's Table.
#include "llaelowildcardart.inc"
namespace Court=WildcardCourt;
namespace Props=WildcardTable;
using SignaturePiece::Cut;
using SignaturePiece::mixed;
using SignaturePiece::chance;

constexpr F32 CW=128.f,CH=184.f;
constexpr S32 Animals=9,Backs=4,Stage=9;
const auto navy=rgb(0x10142c),brass=rgb(0xd9ab52),bright=rgb(0xffe3a0),parchment=rgb(0xf7ecd2),ruby=rgb(0xb01a32),sepia=rgb(0x231703);

// The animal of each of the nine tools, in the order the table counts them.
struct Role {const char* rank;S32 suit;bool red;F32 rest,pop;S32 life;};
enum Suit : S32 { Club, Diamond, Spade, Heart, Star };
constexpr Role roles[]={
    {"10",Club,false,.385f,.600f,0},{"J",Diamond,true,.360f,.585f,1},{"Q",Spade,false,.410f,.640f,2},
    {"K",Heart,true,.360f,.570f,3},{"A",Spade,false,.375f,.600f,4},{"9",Spade,false,.370f,.580f,2},
    {"8",Diamond,true,.400f,.600f,1},{"7",Club,false,.400f,.600f,0},{"6",Heart,true,.370f,.570f,0}};
static_assert(sizeof(roles)/sizeof(roles[0])==Animals);
// Where the candles, lamps and moons burn in each room: across, down, reach.
struct Lamp {F32 x,y,r;};
constexpr Lamp lamps[Animals][4]={
    {{.23f,.17f,30},{.56f,.35f,18},{.45f,.75f,40},{}},{{.62f,.13f,40},{.15f,.55f,20},{.85f,.32f,24},{}},
    {{.75f,.17f,40},{.93f,.70f,16},{},{}},{{.50f,.42f,42},{.50f,.75f,40},{},{}},
    {{.72f,.17f,26},{.85f,.77f,20},{.20f,.40f,14},{}},{{.35f,.55f,30},{.80f,.50f,24},{},{}},
    {{.17f,.24f,30},{.67f,.24f,22},{.55f,.36f,34},{.50f,.62f,24}},{{.10f,.70f,28},{.75f,.17f,40},{.87f,.60f,20},{}},
    {{.80f,.12f,40},{.87f,.50f,22},{.37f,.62f,18},{}}};

// A weight on a spring. Everything that moves here moves like this.
struct Spring
{
    F32 w=12.f,z=.5f,x=0.f,to=0.f,v=0.f;
    void go(F32 dt,bool motion)
    {
        if(!motion){x=to;v=0.f;return;}
        for(F32 left=llmin(dt,.1f);left>0.f;left-=.008f)
        {
            const F32 h=llmin(left,.008f);
            v+=(w*w*(to-x)-2.f*z*w*v)*h;x+=v*h;
        }
    }
    void put(F32 at){x=to=at;v=0.f;}
};
// A painted figure. It changes its pose at the bottom of a squash, and its head
// trails behind its body.
struct Actor
{
    S32 pose=0,next=none;
    F32 wait=0.f;
    Spring squash{24.f,.32f},lean{8.5f,.24f};
    void set(S32 to,bool motion,F32 kick=1.f)
    {
        if((next==none?pose:next)==to)return;
        if(!motion){pose=to;next=none;return;}
        next=to;wait=.055f;squash.to=-.2f*kick;
    }
    void hop(F32 k=1.f){squash.v+=3.4f*k;}
    void go(F32 dt,bool motion)
    {
        if(next!=none && ((wait-=dt)<=0.f || !motion)){pose=next;next=none;squash.to=0.f;squash.v+=4.6f;}
        squash.go(dt,motion);lean.go(dt,motion);
    }
};

// A place on the screen with its own turn and size. Card pieces are laid out
// around the middle of the card, y up, one unit of the card at a time.
struct Spot
{
    F32 x=0.f,y=0.f,turn=0.f,sx=1.f,sy=1.f;
    LLVector2 at(F32 a,F32 b) const
    {
        const F32 c=std::cos(turn),s=std::sin(turn);
        a*=sx;b*=sy;
        return LLVector2(x+a*c-b*s,y+a*s+b*c);
    }
    Spot in(F32 a,F32 b,F32 k=1.f,F32 more=0.f) const
    {
        const auto p=at(a,b);
        return {p.mV[VX],p.mV[VY],turn+more,sx*k,sy*k};
    }
    SignaturePiece::Pose pose(const Cut& c,F32 a,F32 b,F32 k,F32 more=0.f) const
    {
        const auto p=at(a,b);
        return {p.mV[VX],p.mV[VY],c.w*k,turn+more,sx,sy};
    }
};

// Flat shapes with a soft rim, as many as you like in a single draw. Nothing
// else may be drawn while one of these lives.
struct Ink
{
    static inline SignatureAtlas* sheet=nullptr; // the one with the white spot
    Ink()
    {
        constexpr auto c=Props::White;
        if(!sheet || !sheet->ink(c.x+.5f*c.w,c.y+.5f*c.h))gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLES);
    }
    ~Ink(){gGL.end();gGL.color4f(1.f,1.f,1.f,1.f);}
    static constexpr S32 Most=40;
    // Points that can all be seen from their middle, given in the spot's units.
    void fan(const Spot& p,const LLVector2* pts,S32 n,const LLColor4& high,const LLColor4& low) const
    {
        if(n<3 || n>Most || (high.mV[3]<.004f && low.mV[3]<.004f))return;
        LLVector2 out[Most],rim[Most];
        LLColor4 tint[Most];
        F32 top=-1.e6f,foot=1.e6f,area=0.f;
        LLVector2 mid(0.f,0.f);
        for(S32 i=0;i<n;++i)
        {
            top=llmax(top,pts[i].mV[VY]);foot=llmin(foot,pts[i].mV[VY]);
            out[i]=p.at(pts[i].mV[VX],pts[i].mV[VY]);
            mid+=out[i];
        }
        mid*=1.f/n;
        for(S32 i=0;i<n;++i)
        {
            const auto &a=out[i],&b=out[(i+1)%n];
            area+=a.mV[VX]*b.mV[VY]-b.mV[VX]*a.mV[VY];
            tint[i]=AurexaProfileDraw::mix(low,high,(pts[i].mV[VY]-foot)/llmax(.001f,top-foot));
        }
        const F32 way=area<0.f?-1.f:1.f;
        for(S32 i=0;i<n;++i)
        {
            const auto &a=out[(i+n-1)%n],&b=out[(i+1)%n];
            LLVector2 d((b.mV[VY]-a.mV[VY])*way,(a.mV[VX]-b.mV[VX])*way);
            d.normalize();
            rim[i]=out[i]+d*.75f;
        }
        const LLColor4 heart=AurexaProfileDraw::mix(low,high,.5f);
        const auto put=[](const LLVector2& v,const LLColor4& c,F32 a=1.f)
        {
            gGL.color4f(c.mV[0],c.mV[1],c.mV[2],c.mV[3]*a);gGL.vertex2f(v.mV[VX],v.mV[VY]);
        };
        for(S32 i=0;i<n;++i)
        {
            const S32 j=(i+1)%n;
            put(mid,heart);put(out[i],tint[i]);put(out[j],tint[j]);
            put(out[i],tint[i]);put(rim[i],tint[i],0.f);put(rim[j],tint[j],0.f);
            put(out[i],tint[i]);put(rim[j],tint[j],0.f);put(out[j],tint[j]);
        }
    }
    void box(const Spot& p,F32 x,F32 y,F32 w,F32 h,F32 r,const LLColor4& high,const LLColor4& low) const
    {
        if(w<.2f || h<.2f)return;
        r=llclamp(r,.01f,.5f*llmin(w,h));
        LLVector2 pts[24];
        S32 n=0;
        // As many knots in a corner as can be seen.
        const S32 steps=r*p.sy<2.f?1:r*p.sy<5.f?2:r*p.sy<11.f?3:5;
        for(S32 k=0;k<4;++k)for(S32 i=0;i<=steps;++i)
        {
            const F32 a=F_PI_BY_TWO*(k+F32(i)/steps);
            const F32 cx=x+((k==0||k==3)?.5f*w-r:r-.5f*w),cy=y+(k<2?.5f*h-r:r-.5f*h);
            pts[n++]=LLVector2(cx+r*std::cos(a),cy+r*std::sin(a));
        }
        fan(p,pts,n,high,low);
    }
    void box(const Spot& p,F32 x,F32 y,F32 w,F32 h,F32 r,const LLColor4& c) const {box(p,x,y,w,h,r,c,c);}
    // A plate with a metal edge.
    void plate(const Spot& p,F32 x,F32 y,F32 w,F32 h,F32 r,const LLColor4& high,const LLColor4& low,const LLColor4& edge,F32 line=1.5f) const
    {
        box(p,x,y,w+line,h+line,r+.5f*line,edge);
        box(p,x,y,w-line,h-line,llmax(1.f,r-.5f*line),high,low);
    }
    void round(const Spot& p,F32 x,F32 y,F32 r,const LLColor4& c,F32 flat=1.f) const
    {
        LLVector2 pts[24];
        const S32 n=r*p.sy<2.f?6:r*p.sy<6.f?10:r*p.sy<14.f?16:24;
        for(S32 i=0;i<n;++i)pts[i]=LLVector2(x+r*flat*std::cos(i*F_TWO_PI/n),y+r*std::sin(i*F_TWO_PI/n));
        fan(p,pts,n,c,c);
    }
    // A round light with no edge. On a card it stops where the card does.
    void soft(const Spot& p,F32 x,F32 y,F32 r,const LLColor4& tint,F32 left=-1.e5f,F32 low=-1.e5f,F32 right=1.e5f,F32 high=1.e5f) const
    {
        const F32 x0=llmax(x-r,left),x1=llmin(x+r,right),y0=llmax(y-r,low),y1=llmin(y+r,high);
        if(tint.mV[3]<.01f || r<.5f || x1-x0<.5f || y1-y0<.5f)return;
        constexpr S32 Fine=8;
        const S32 n=r*p.sy<30.f?6:Fine;
        LLVector2 at[Fine+1][Fine+1];
        F32 lit[Fine+1][Fine+1];
        for(S32 j=0;j<=n;++j)for(S32 i=0;i<=n;++i)
        {
            const F32 a=mixed(x0,x1,F32(i)/n),b=mixed(y0,y1,F32(j)/n),d=llmax(0.f,1.f-((a-x)*(a-x)+(b-y)*(b-y))/(r*r));
            at[j][i]=p.at(a,b);lit[j][i]=tint.mV[3]*d*d*d;
        }
        const auto put=[&](S32 j,S32 i){gGL.color4f(tint.mV[0],tint.mV[1],tint.mV[2],lit[j][i]);gGL.vertex2f(at[j][i].mV[VX],at[j][i].mV[VY]);};
        for(S32 j=0;j<n;++j)for(S32 i=0;i<n;++i)
        {
            if(lit[j][i]+lit[j][i+1]+lit[j+1][i]+lit[j+1][i+1]<.006f)continue;
            put(j,i);put(j,i+1);put(j+1,i+1);
            put(j,i);put(j+1,i+1);put(j+1,i);
        }
    }
    void star(const Spot& p,F32 x,F32 y,F32 r,const LLColor4& c,S32 points=4,F32 waist=.24f,F32 turn=0.f) const
    {
        LLVector2 pts[12];
        const S32 n=2*llclamp(points,3,6);
        for(S32 i=0;i<n;++i)
        {
            const F32 a=turn+F_PI_BY_TWO+i*F_TWO_PI/n,d=i%2?r*waist:r;
            pts[i]=LLVector2(x+d*std::cos(a),y+d*std::sin(a));
        }
        fan(p,pts,n,c,c);
    }
    void suit(const Spot& p,S32 kind,F32 x,F32 y,F32 r,const LLColor4& c) const
    {
        if(kind==Star){star(p,x,y,r*1.12f,c,5,.42f);return;}
        LLVector2 pts[24];
        if(kind==Diamond)
        {
            const F32 d[][2]={{0.f,1.12f},{.78f,0.f},{0.f,-1.12f},{-.78f,0.f}};
            for(S32 i=0;i<4;++i)pts[i]=LLVector2(x+r*d[i][0],y+r*d[i][1]);
            fan(p,pts,4,c,c);return;
        }
        if(kind==Club)
        {
            round(p,x,y+.48f*r,.47f*r,c);round(p,x-.50f*r,y-.18f*r,.47f*r,c);round(p,x+.50f*r,y-.18f*r,.47f*r,c);
        }
        else
        {
            const F32 up=kind==Heart?1.f:-1.f;
            for(S32 i=0;i<24;++i)
            {
                const F32 t=i*F_TWO_PI/24.f,s=std::sin(t);
                pts[i]=LLVector2(x+r*s*s*s,y+up*r*(13.f*std::cos(t)-5.f*std::cos(2.f*t)-2.f*std::cos(3.f*t)-std::cos(4.f*t)+2.f)/16.f);
            }
            fan(p,pts,24,c,c);
        }
        if(kind!=Heart)
        {
            const F32 d[][2]={{0.f,.2f},{.40f,-1.05f},{-.40f,-1.05f}};
            for(S32 i=0;i<3;++i)pts[i]=LLVector2(x+r*d[i][0],y+r*d[i][1]);
            fan(p,pts,3,c,c);
        }
    }
};

// Light that adds to what is there: a flame, a flash. On its own it costs a
// draw, so the lamps on the cards are plain soft marks instead.
struct Glow
{
    Glow(){gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);}
    ~Glow(){gGL.setSceneBlendType(LLRender::BT_ALPHA);}
    void add(const Spot& p,F32 x,F32 y,F32 r,const LLColor4& tint) const {const Ink ink;ink.soft(p,x,y,r,tint);}
};

// Words lying on a card. They turn with it, and keep a size that can be read.
F32 wide(const std::string& words,F32 px,bool bold=true)
{
    const F32 drawn=px>21.f?24.f:px>17.f?20.f:16.f;
    const auto* font=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",drawn>22.f?"AeloDrift24":drawn>18.f?"AeloDrift20":"AeloDrift16",
        bold?LLFontGL::BOLD:LLFontGL::NORMAL));
    return font?font->getWidth(words)*px/drawn:.6f*px*words.size();
}
void write(const std::string& words,const Spot& p,F32 x,F32 y,F32 room,F32 px,const LLColor4& color,bool bold=true,LLFontGL::HAlign align=LLFontGL::HCENTER)
{
    if(words.empty() || room<4.f || color.mV[3]<.01f || std::abs(p.sx)<.05f || p.sy<.05f)return;
    // Never under ten units on the screen, and never wider than its plate.
    px=llmax(px,10.f/p.sy);
    px*=llclamp(room/llmax(1.f,wide(words,px,bold)),.70f,1.f);
    const F32 seen=px*p.sy,drawn=seen>21.f?24.f:seen>17.f?20.f:16.f;
    const auto* font=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",drawn>22.f?"AeloDrift24":drawn>18.f?"AeloDrift20":"AeloDrift16",
        bold?LLFontGL::BOLD:LLFontGL::NORMAL));
    if(!font)font=LLFontGL::getFontSansSerifBold();
    auto at=p.at(x,y);
    F32 turn=std::remainder(p.turn,F_TWO_PI);
    const F32 k=px/drawn;
    if(std::abs(turn)<.0004f)
    {
        const auto grid=LLUI::getScaleFactor();
        turn=0.f;
        at.set(std::round(at.mV[VX]*grid.mV[VX])/grid.mV[VX],std::round(at.mV[VY]*grid.mV[VY])/grid.mV[VY]);
    }
    const AurexaProfileDraw::Placed here(at.mV[VX],at.mV[VY],turn*RAD_TO_DEG,k*p.sx,k*p.sy);
    print(utf8str_to_wstring(words),0,0,color,llceil(room/k)+1,1.f,align,font,true);
}
void stamp(Icon icon,const Spot& p,F32 x,F32 y,F32 size,const LLColor4& color,F32 line)
{
    const auto at=p.at(x,y);
    const S32 d=llmax(6,ll_round(size*p.sy));
    AeloRPDraw::icon(icon,centered(ll_round(at.mV[VX]),ll_round(at.mV[VY]),d,d),color,line);
}
// While one lives, words and signs wait and come last, over all the shapes.
// Going from shapes to letters and back is what costs time, not their number.
class Hold
{
    struct Words {std::string words;Spot p;F32 x,y,room,px;LLColor4 color;bool bold;LLFontGL::HAlign align;};
    struct Sign {Icon icon;Spot p;F32 x,y,size;LLColor4 color;F32 line;};
    static inline std::vector<Words> sWords;
    static inline std::vector<Sign> sSigns;
    static inline S32 sHeld=0;
public:
    Hold(){++sHeld;}
    ~Hold()
    {
        if(--sHeld)return;
        for(const auto& w:sWords)write(w.words,w.p,w.x,w.y,w.room,w.px,w.color,w.bold,w.align);
        for(const auto& i:sSigns)stamp(i.icon,i.p,i.x,i.y,i.size,i.color,i.line);
        sWords.clear();sSigns.clear();
    }
    Hold(const Hold&)=delete;
    Hold& operator=(const Hold&)=delete;
    static bool on(){return sHeld>0;}
    static void keep(Words w){sWords.push_back(std::move(w));}
    static void keep(Sign i){sSigns.push_back(i);}
};
void say(const std::string& words,const Spot& p,F32 x,F32 y,F32 room,F32 px,const LLColor4& color,bool bold=true,LLFontGL::HAlign align=LLFontGL::HCENTER)
{
    if(Hold::on())Hold::keep({words,p,x,y,room,px,color,bold,align});
    else write(words,p,x,y,room,px,color,bold,align);
}
void mark(Icon icon,const Spot& p,F32 x,F32 y,F32 size,const LLColor4& color,F32 line=1.7f)
{
    if(Hold::on())Hold::keep({icon,p,x,y,size,color,line});
    else stamp(icon,p,x,y,size,color,line);
}

// Small things that fly: coins from the raccoon, feathers from the peacock,
// paper birds from the lion, petals from the fox.
enum Thing : S32 { Coin, Petal, Feather, Bird, Twinkle, Snore };
struct Flying
{
    S32 kind;F32 x,y,vx,vy,fall,age,life,turn,spin,size;LLColor4 tint;
};
struct Air
{
    std::vector<Flying> all;
    static F32 any(F32 a,F32 b){return a+(b-a)*ll_frand();}
    template<class Shape> void puff(S32 kind,F32 x,F32 y,S32 count,F32 k,const Shape& shape)
    {
        for(S32 i=0;i<count && all.size()<170;++i)
        {
            Flying f{kind,x+k*any(-8,8),y+k*any(-6,6),any(-70,70),any(40,150),240.f,0.f,any(.8f,1.6f),any(0,6),any(-7,7),k*any(.8f,1.25f),rgb(0xffe9a8)};
            shape(f,i);
            f.vx*=k;f.vy*=k;f.fall*=k;
            all.push_back(f);
        }
    }
    void go(F32 dt)
    {
        for(auto& f:all){f.age+=dt;f.vy-=f.fall*dt;f.x+=f.vx*dt;f.y+=f.vy*dt;f.turn+=f.spin*dt;}
        all.erase(std::remove_if(all.begin(),all.end(),[](const Flying& f){return f.age>=f.life;}),all.end());
    }
    void draw() const
    {
        if(all.empty())return;
        {
            const Ink ink;
            for(const auto& f:all)
            {
                const F32 a=llmin(1.f,(f.life-f.age)*4.f);
                Spot p{f.x,f.y,0.f,f.size,f.size};
                if(f.kind==Coin)
                {
                    const F32 flat=llmax(.14f,std::abs(std::cos(f.turn*2.f)));
                    ink.round(p,0,0,5.4f,rgb(0x8a5a14)%a,flat);ink.round(p,0,0,4.4f,rgb(0xf2c14e)%a,flat);
                    ink.box(p,-.8f*flat,.6f,1.5f*flat,4.f,.6f,rgb(0xfff0b8)%a);
                }
                else if(f.kind==Petal)
                {
                    p.turn=f.turn;p.sy*=.55f+.35f*std::sin(f.turn*2.f);
                    const LLVector2 leaf[]={{-6.f,0.f},{-2.5f,2.7f},{2.5f,2.7f},{6.f,0.f},{2.5f,-2.7f},{-2.5f,-2.7f}};
                    ink.fan(p,leaf,6,f.tint%a,f.tint%a);
                }
                else if(f.kind==Feather)
                {
                    p.turn=-(std::sin(f.age*3.f+f.spin)*.7f+1.2f);
                    ink.round(p,0,0,4.4f,rgb(0x1d7a5b)%a,2.9f);ink.round(p,5,0,3.6f,rgb(0xdba33a)%a,1.38f);ink.round(p,6,0,2.4f,rgb(0x1b4fc4)%a,1.25f);
                }
                else if(f.kind==Bird)
                {
                    const F32 beat=std::sin(f.age*16.f+f.spin);
                    p.sx*=f.vx<0.f?-1.f:1.f;
                    const LLVector2 back[]={{-3.f,0.f},{3.f,0.f},{-2.f,11.f*beat}},body[]={{-11.f,3.f},{0.f,-3.f},{8.f,3.f},{13.f,1.f},{3.f,-4.f}},wing[]={{-1.f,-1.f},{5.f,0.f},{3.f,12.f*beat}};
                    ink.fan(p,back,3,rgb(0xd9c79c)%a,rgb(0xd9c79c)%a);ink.fan(p,body,5,rgb(0xfff6dc)%a,rgb(0xfff6dc)%a);ink.fan(p,wing,3,rgb(0xefe0b8)%a,rgb(0xefe0b8)%a);
                }
                else if(f.kind==Twinkle)ink.star(p,0,0,5.4f*(1.f-f.age/f.life),f.tint%a,4,.24f,f.turn);
            }
        }
        for(const auto& f:all)if(f.kind==Snore)
            say("z",Spot{f.x+std::sin(f.age*3.f)*5.f,f.y,0.f,f.size,f.size},0,0,20,15,rgb(0xfff3d2)%llmin(1.f,(f.life-f.age)*3.f));
    }
    // What an animal throws into the air when it plays its part.
    void burst(S32 animal,F32 x,F32 y,F32 k,bool big)
    {
        const F32 n=big?1.f:.5f;
        const auto ring=[](Flying& f,F32 a,F32 b){const F32 t=any(0,F_TWO_PI),v=any(a,b);f.vx=std::cos(t)*v;f.vy=std::sin(t)*v;f.fall=0.f;};
        switch(animal)
        {
        case 0:puff(Coin,x+30*k,y-30*k,S32(16*n),k,[](Flying& f,S32){f.vx=any(-60,130);f.vy=any(90,250);f.fall=520;});break;
        case 1:puff(Feather,x,y+10*k,S32(8*n),k,[](Flying& f,S32){f.vx=any(-90,90);f.vy=any(20,90);f.fall=60;f.life=any(1.4f,2.4f);});break;
        case 2:puff(Twinkle,x-14*k,y-12*k,S32(10*n),k,[&](Flying& f,S32){ring(f,110,130);f.life=any(.3f,.7f);});break;
        case 3:puff(Bird,x+36*k,y+4*k,S32(6*n),k,[](Flying& f,S32){f.vx=any(20,120);f.vy=any(50,110);f.fall=-20;f.life=any(1.5f,2.4f);});break;
        case 4:puff(Petal,x-20*k,y-10*k,S32(14*n),k,[](Flying& f,S32 i){constexpr U32 c[]={0xb0203a,0xc8452a,0xd98a2b};f.vx=any(60,190);f.vy=any(-10,90);f.fall=30;f.life=any(1.2f,2.f);f.tint=rgb(c[i%3]);});break;
        case 5:puff(Twinkle,x+4*k,y+30*k,S32(16*n),k,[&](Flying& f,S32){ring(f,40,150);f.life=any(.6f,1.4f);});break;
        case 6:puff(Petal,x,y+20*k,S32(18*n),k,[](Flying& f,S32 i){constexpr U32 c[]={0xb0203a,0xf0d9a4,0xd9a441};f.vx=any(-130,130);f.vy=any(70,210);f.fall=230;f.life=any(1.2f,2.f);f.tint=rgb(c[i%3]);});break;
        case 7:puff(Twinkle,x+10*k,y-34*k,S32(12*n),k,[](Flying& f,S32){f.vx=any(-40,160);f.vy=any(-10,80);f.fall=0;f.life=any(.7f,1.5f);f.tint=rgb(0xffd25e);});break;
        case 8:puff(Twinkle,x+48*k,y+6*k,S32(22*n),k,[](Flying& f,S32 i){constexpr U32 c[]={0xff5a4a,0xffa22e,0xffe14d,0x5fd38a,0x4fb4ff,0xa56bff};f.vx=any(80,230);f.vy=any(20,120);f.fall=0;f.life=any(.6f,1.3f);f.tint=rgb(c[i%6]);});break;
        default:break;
        }
    }
    void sparks(F32 x,F32 y,S32 count,F32 k,F32 slow,F32 fast)
    {
        puff(Twinkle,x,y,count,k,[=](Flying& f,S32){const F32 t=any(0,F_TWO_PI),v=any(slow,fast);f.vx=std::cos(t)*v;f.vy=std::sin(t)*v;f.fall=0;f.life=any(.4f,1.f);});
    }
};

// What one card shows.
struct Face
{
    S32 animal=0;
    const Actor* actor=nullptr;     // none: standing still, or alive at rest
    F32 lift=0.f;                   // 0 in its frame, 1 leaning out of it
    F32 lookX=0.f,lookY=0.f;        // where the pointer is, -1 to 1
    F32 seed=0.f,gold=0.f,dim=0.f;
    bool live=false;
    std::string name,rank;
    S32 suit=none;                  // none: a mark instead
    Icon glyph=Icon::Star;
    S32 count=0;                    // a number on a seal in the corner
};

class Theatre
{
    SignatureAtlas mCourt{"aurexa/signature/wildcard-court.png"},mTable{"aurexa/signature/wildcard-table.png"};
public:
    Theatre(){Ink::sheet=&mTable;}
    ~Theatre(){if(Ink::sheet==&mTable)Ink::sheet=nullptr;}
    Theatre(const Theatre&)=delete;
    Theatre& operator=(const Theatre&)=delete;
    // One card is three layers. Cards that lie apart go out layer by layer.
    enum Layer : S32 { Room=1, Animal=2, Trim=4, Whole=7 };
    F32 clock=0.f;
    bool motion=false,night=false;
    SignatureAtlas& court(){return mCourt;}
    SignatureAtlas& table(){return mTable;}
    void prop(const Cut& c,const Spot& p,F32 x,F32 y,F32 k,const LLColor4& tint=LLColor4::white,F32 more=0.f)
    {
        SignaturePiece::put(mTable,c,p.pose(c,x,y,k,more),tint);
    }
    // Light round the whole outline, or a shade below it.
    void halo(const Spot& p,F32 strength)
    {
        if(strength>.01f)SignaturePiece::glow(mTable,Props::Frame,p.pose(Props::Frame,0,0,CW/Props::Frame.w),rgb(0xffcc60)%(.8f*unit(strength)));
    }
    void shade(const Spot& p,F32 strength=.55f)
    {
        SignaturePiece::outline(mTable,Props::Frame,p.in(4,-8).pose(Props::Frame,0,0,1.02f*CW/Props::Frame.w),LLColor4(0.f,0.f,.01f,strength));
        const Ink ink;
        ink.box(p,3,-6,CW-2,CH-2,12,LLColor4(0.f,0.f,.01f,.30f*strength));
    }
    void back(const Spot& p,S32 which,F32 light=1.f)
    {
        const auto& c=Props::Back[llclamp(which,0,Backs-1)];
        prop(c,p,0,0,CH/c.h,LLColor4(light,light,light,1.f));
    }
    void frame(const Spot& p)
    {
        const auto& c=Props::Frame;
        SignaturePiece::Pose at=p.pose(c,0,0,CW/c.w);
        at.sy*=(CH/c.h)/(CW/c.w);
        SignaturePiece::put(mTable,c,at,LLColor4::white);
    }
    // The room behind the frame. low() is where the part that shows ends.
    template<class Low> void room(const Spot& p,S32 which,F32 wide,F32 left,F32 top,bool foot,const Low& low)
    {
        const auto& c=Props::Scene[which];
        const F32 k=wide/c.w;
        LLVector2 here;
        mTable.weave(3,3,LLColor4::white,[&](F32 u,F32 v)
        {
            constexpr F32 across[]={-60.f,-52.f,52.f,60.f};
            const S32 i=ll_round(3.f*u),j=ll_round(3.f*v);
            F32 x=across[i];
            const F32 end=low(x);
            F32 y=j==0?end:j==1?end+8.f:j==2?80.f:88.f;
            // Round corners, under the frame's own.
            if((i==0 || i==3) && (j==3 || (j==0 && foot))){x*=.957f;y+=j?-2.6f:2.6f;}
            here.set(x,y);
            return p.at(x,y);
        },[&](F32,F32,const LLVector2&)
        {
            return LLVector2(c.x+llclamp((here.mV[VX]-left)/k,.5f,c.w-.5f),c.y+llclamp((top-here.mV[VY])/k,.5f,c.h-.5f));
        });
    }
    // An animal, standing at x,y. trim() keeps every knot in the part of the
    // card where it may be seen.
    template<class Edge> void figure(SignatureAtlas& art,const Cut& c,const Spot& p,F32 x,F32 y,F32 kx,F32 ky,F32 bow,const LLColor4& tint,const Edge& trim,S32 cols=8,S32 rows=12)
    {
        const F32 left=-c.px*c.w,foot=-c.py*c.h,reach=(1.f-c.py)*c.h;
        const auto lean=[&](F32 b){const F32 t=llmax(0.f,b/reach);return bow*t*t;};
        LLVector2 own;
        art.weave(cols,rows,tint,[&](F32 u,F32 v)
        {
            const F32 b=foot+v*c.h;
            F32 X=x+(left+u*c.w)*kx+lean(b),Y=y+b*ky;
            trim(X,Y);
            const F32 back=(Y-y)/ky;
            own.set((X-x-lean(back))/kx,back);
            return p.at(X,Y);
        },[&](F32,F32,const LLVector2&)
        {
            return LLVector2(c.x+llclamp(own.mV[VX]-left,.5f,c.w-.5f),c.y+llclamp(c.h-(own.mV[VY]-foot),.5f,c.h-.5f));
        });
    }
    void stand(const Cut& c,const Actor* a,const Spot& p,F32 x,F32 y,F32 k,F32 bow,F32 breath)
    {
        const F32 q=a?a->squash.x:0.f;
        figure(mCourt,c,p,x,y,k*(1.f-.55f*q),k*(1.f+q)*breath,bow+(a?a->lean.x:0.f),LLColor4::white,[](F32&,F32&){});
    }
    void lights(const Spot& p,S32 which,F32 wide,F32 left,F32 top,F32 strength,S32 most=4,F32 low=-86.f) const
    {
        const Ink ink;
        const F32 tall=wide*Props::Scene[which].h/Props::Scene[which].w;
        for(S32 i=0;i<most;++i)
        {
            const auto& l=lamps[which][i];
            if(l.r<1.f)break;
            const F32 flick=motion?std::sin(clock*(9.f+i*3.f)+i):0.f;
            const auto tint=which==2 || (which==4 && !i)?rgb(0xd6e6ff):rgb(0xffd488);
            ink.soft(p,left+l.x*wide,top-l.y*tall,l.r*1.3f*(1.f+(motion?.10f*std::sin(clock*(7.f+i)+i*2.f):0.f)),
                tint%(.72f*(strength+.14f*flick)),-58.f,low,58.f,86.f);
        }
    }
    // Something always moves in the room: gold winks, petals fall, a star shoots.
    void life(const Spot& p,S32 which,F32 wide,F32 left,F32 top) const
    {
        const F32 tall=wide*Props::Scene[which].h/Props::Scene[which].w,t=clock;
        const auto seen=[](F32 x,F32 y){return std::abs(x)<54.f && std::abs(y)<82.f;};
        const S32 kind=roles[which].life;
        if(kind==3)
        {
            for(S32 j=0;j<6;++j)
            {
                const F32 q=std::fmod(t*.17f+j/6.f,1.f),x=left+wide*(.5f+.24f*std::sin(q*6.f+j)),y=top-tall*(.62f-q*.42f);
                if(seen(x,y))write(std::string(1,"AELOHI"[j]),p,x,y,24,10.f+j%3*2.f,rgb(0xffd988)%std::sin(q*F_PI));
            }
            return;
        }
        const Ink ink;
        if(kind==0)for(S32 j=0;j<5;++j)
        {
            const F32 q=std::fmod(t*.5f+j*.37f,1.f),turn=std::floor(t*.5f+j*.37f);
            const F32 x=left+wide*(.2f+.16f*j),y=top-tall*(.56f+.05f*std::sin(j*9.f+turn*2.f));
            if(seen(x,y))ink.star(p,x,y,5.4f,rgb(0xfff3bd)%std::sin(q*F_PI),4,.24f,t);
        }
        else if(kind==1)for(S32 j=0;j<5;++j)
        {
            const F32 q=std::fmod(t*.13f+j*.21f,1.f),x=left+wide*std::fmod(j*.23f+.1f+std::sin(t+j)*.05f,1.f),y=top-tall*q*.8f;
            if(!seen(x,y))continue;
            Spot at=p.in(x,y,.6f,-(t*1.4f+j));
            at.sy*=.6f+.35f*std::sin(t*2.8f+j);
            const LLVector2 leaf[]={{-6.f,0.f},{-2.5f,2.7f},{2.5f,2.7f},{6.f,0.f},{2.5f,-2.7f},{-2.5f,-2.7f}};
            ink.fan(at,leaf,6,rgb(0xc2415c)%llmin(1.f,8.f*q),rgb(0xc2415c)%llmin(1.f,8.f*q));
        }
        else if(kind==2)
        {
            for(S32 j=0;j<7;++j)
            {
                const F32 s=std::sin(t*3.f+j*2.f),x=left+wide*std::fmod(j*.139f+.06f,1.f),y=top-tall*(.06f+std::fmod(j*.071f,.26f));
                if(seen(x,y))ink.round(p,x,y,1.2f,rgb(0xdfe9ff)%(.4f+.6f*s*s));
            }
            const F32 q=std::fmod(t*.22f,1.f);
            if(q<.2f)
            {
                const F32 x=left+wide*(.1f+q*3.f),y=top-tall*(.12f+q*.5f);
                if(seen(x,y) && seen(x-18.f,y+7.f))
                {
                    const LLVector2 tail[]={{x+.8f,y-.9f},{x+.8f,y+.9f},{x-18.f,y+7.f}};
                    ink.fan(p,tail,3,LLColor4::white%(1.f-q*5.f),LLColor4::white%(1.f-q*5.f));
                }
            }
        }
        else if(kind==4)for(S32 j=0;j<6;++j)
        {
            const F32 s=std::sin(t*2.2f+j*1.7f),w=9.f-j*.6f,x=left+wide*(.58f+.05f*(j%4))+std::sin(t+j)*3.f+.5f*w,y=top-tall*(.52f+j*.022f);
            if(seen(x+.5f*w,y))ink.box(p,x,y,w,1.4f,.7f,rgb(0xe9f2ff)%(.25f+.6f*s*s));
        }
    }
    LLColor4 suitInk(bool red) const {return night?rgb(red?0xff8f9c:0xf6e3b4):rgb(red?0xa3152e:0x1b1a22);}
    // The little plate with the rank, in the upper left.
    void tab(const Spot& p,const std::string& rank,S32 suit,Icon glyph,bool red)
    {
        const auto ink=suitInk(red);
        {
            const Ink shape;
            const auto paper=night?rgb(0x12162e):parchment;
            shape.plate(p,-46.5f,66.5f,23,37,5.5f,paper,paper,rgb(0x8d6420),1.4f);
            if(suit!=none)shape.suit(p,suit,-46.5f,rank.empty()?66.5f:57.5f,rank.empty()?8.f:6.3f,ink);
        }
        if(!rank.empty())say(rank,p,-46.5f,73.5f,rank.size()>1?20.f:22.f,rank.size()>1?14.f:16.f,ink);
        if(suit==none)mark(glyph,p,-46.5f,57.5f,14,ink,1.9f);
    }
    void nameplate(const std::string& name,const Spot& p,F32 y,F32 px,F32 most,F32 tall=23.f)
    {
        if(name.empty())return;
        const F32 w=llmin(most,llmax(tall*1.6f,wide(name,llmax(px,10.f/llmax(.05f,p.sy)))+22.f));
        {const Ink ink;ink.plate(p,0,y,w,tall,7,rgb(0x171c3c),navy,rgb(0xe0b45a));}
        say(name,p,0,y+.5f,w-9.f,px,rgb(0xfff3d6));
    }
    void seal(const Spot& p,F32 x,F32 y,F32 r,const std::string& words,const LLColor4& wax=ruby)
    {
        {const Ink ink;ink.round(p,x,y,r+1.4f,rgb(0xf0cc7a));ink.round(p,x,y,r,wax);}
        say(words,p,x,y+.3f,2.f*r,r*1.18f,LLColor4::white);
    }
    // A whole card, face up.
    void card(const Spot& p,const Face& f,bool lights_=true)
    {
        const Hold last;
        const S32 id=llclamp(f.animal,0,Animals-1);
        const auto& role=roles[id];
        const F32 h=llclamp(f.lift,0.f,1.25f),breath=motion?std::sin(clock*1.5f+f.seed*1.3f):0.f;
        const F32 wide=CW*1.2f,left=-.5f*wide-f.lookX*9.f*(1.f+h),top=.5f*CH+34.f-f.lookY*9.f-h*13.f;
        const F32 most=.5f*(wide-120.f);
        const F32 at=llclamp(left,-.5f*wide-most+.5f,-.5f*wide+most-.5f);
        room(p,id,wide,at,llmax(top,88.5f),true,[](F32){return -88.f;});
        if(lights_)lights(p,id,wide,at,top,.44f+.3f*h);
        if(motion && lights_)life(p,id,wide,at,top);
        {
            const Ink ink;
            ink.box(p,0,-48,120,80,8,navy%0.f,rgb(0x080714)%.82f);
        }
        frame(p);
        const auto& c=(f.actor?f.actor->pose:S32(f.live))?Court::Pop[id]:Court::Rest[id];
        const F32 k=mixed(role.rest,role.pop,h),q=f.actor?f.actor->squash.x:0.f;
        figure(mCourt,c,p,f.lookX*4.f*(.4f+h),-.5f*CH+7.f,k*(1.f-.55f*q),k*(1.f+q)*(1.f+breath*.012f),
            (f.actor?f.actor->lean.x:0.f)+f.lookX*7.f*(.6f+h)+breath*2.2f,LLColor4::white,[](F32& x,F32& y)
        {
            // Inside the frame low down, in front of it higher up.
            y=llmax(y,-84.f);
            const F32 t=(y+49.7f)/44.2f,w=t<0.f?58.f:t<1.f?58.f+44.f*t*t:llmin(230.f,102.f+(y+5.5f)*4.5f);
            x=llclamp(x,-w,w);
        });
        // The lower edge of the frame lies over its feet.
        const auto& e=Props::Frame;
        const S32 lip=41;
        SignaturePiece::paint(mTable,e.x,e.y+e.h-lip,e.w,lip,1,1,LLColor4::white,[&](F32 u,F32 v)
        {
            return p.at((u-.5f)*CW,-.5f*CH+v*lip*CH/e.h);
        });
        tab(p,f.rank.empty() && f.suit==none?role.rank:f.rank,f.rank.empty() && f.suit==none?role.suit:f.suit,f.glyph,f.suit==none && !f.rank.empty()?false:role.red);
        nameplate(f.name,p,-.5f*CH+13.5f,14.5f,CW-12.f);
        if(f.count>0)seal(p,.5f*CW-12.f,.5f*CH-14.f,11.f,f.count>99?"99+":std::to_string(f.count));
    }
    // A made card: two animals on one card, one the right way up and one the
    // other, as on any court card.
    void pair(const Spot& p,const std::vector<S32>& ids,const std::string& name,F32 gold_,bool live,F32 px=15.f,S32 layer=Whole)
    {
        if(ids.empty())return;
        const Hold last;
        const auto low=[](F32 x){return 13.f*x/60.f;};
        const auto half=[&](S32 j){Spot at=p;if(j)at.turn+=F_PI;return at;};
        const auto who=[&](S32 j){return llclamp(ids[j<S32(ids.size())?j:0],0,Animals-1);};
        if(layer&Room)
        {
            halo(p,gold_);
            const F32 wide=CW*1.1f,top=.5f*CH+46.f;
            for(S32 j=0;j<2;++j){room(half(j),who(j),wide,-.5f*wide,top,false,low);lights(half(j),who(j),wide,-.5f*wide,top,.4f,2,0.f);}
        }
        if(layer&Animal)for(S32 j=0;j<2;++j)
        {
            const S32 id=who(j);
            const F32 k=roles[id].rest*(live?.98f:.95f),bow=motion?std::sin(clock*1.3f+j*3.f)*3.f:0.f;
            figure(mCourt,live?Court::Pop[id]:Court::Rest[id],half(j),0,-12.f+(motion?std::sin(clock*1.6f+j*2.f)*.8f:0.f),k,k,bow,LLColor4::white,[&](F32& x,F32& y)
            {
                x=llclamp(x,-59.f,59.f);y=llclamp(y,low(x),86.f);
            },6,p.sy<.8f?7:10);
        }
        if(!(layer&Trim))return;
        {
            const Ink ink;
            const auto band=[&](F32 half_,const LLColor4& tint)
            {
                const LLVector2 pts[]={{-60.f,-13.f-half_},{60.f,13.f-half_},{60.f,13.f+half_},{-60.f,-13.f+half_}};
                ink.fan(p,pts,4,tint,tint);
            };
            band(2.6f,rgb(0x3b2708));band(1.6f,rgb(0xe9bf68));
        }
        frame(p);
        for(S32 j=0;j<2;++j)tab(half(j),roles[who(j)].rank,roles[who(j)].suit,Icon::Star,roles[who(j)].red);
        nameplate(name,p,0,px,CW+6.f,25.f);
        for(S32 j=2;j<S32(ids.size());++j)
            seal(p,(j-2-.5f*(ids.size()-3))*24.f,-.5f*CH+14.f,10.f,roles[llclamp(ids[j],0,Animals-1)].rank,navy);
    }
    // The same card, small: at the table and in a fan.
    void small(const Spot& p,const Face& f,bool named,S32 layer=Whole)
    {
        const Hold last;
        const S32 id=llclamp(f.animal,0,Animals-1);
        if(layer&Room)
        {
            halo(p,f.gold);
            const F32 wide=CW*1.15f;
            room(p,id,wide,-.5f*wide,.5f*CH+34.f,true,[](F32){return -88.f;});
        }
        if(layer&Animal)
        {
            const F32 k=roles[id].rest*1.08f;
            figure(mCourt,f.live?Court::Pop[id]:Court::Rest[id],p,0,-.5f*CH+4.f,k,k,0.f,LLColor4::white,[](F32& x,F32& y)
            {
                x=llclamp(x,-59.f,59.f);y=llclamp(y,-86.f,86.f);
            },6,8);
        }
        if(!(layer&Trim))return;
        frame(p);
        const F32 clear=1.f-.6f*f.dim;
        if(named)
        {
            {const Ink ink;ink.plate(p,0,-.5f*CH+19.5f,CW-4,36,9,rgb(0x171c3c),navy,rgb(0xe0b45a),2.4f);}
            say(f.name,p,0,-.5f*CH+20.f,CW-14,f.name.size()>8?24.f:27.f,rgb(0xfff3d6)%clear);
        }
        if(f.count>0)seal(p,.5f*CW-16.f,.5f*CH-18.f,18.f,std::to_string(f.count));
        if(f.dim>.01f){const Ink ink;ink.box(p,0,0,CW-6,CH-6,11,rgb(0x080818)%f.dim);}
    }
    // The hare himself, on a card of his own.
    void joker(const Spot& p,S32 pose,const std::string& name)
    {
        const F32 wide=CW*1.2f;
        room(p,Stage,wide,-.5f*wide,.5f*CH+20.f,true,[](F32){return -88.f;});
        {const Ink ink;ink.soft(p,0,30,84.f,rgb(0xffe6b4)%.5f,-58.f,-86.f,58.f,86.f);}
        frame(p);
        const auto& c=Court::Hare[pose];
        figure(mCourt,c,p,0,-.5f*CH+6.f,.36f,.36f,motion?std::sin(clock*2.f)*3.f:0.f,LLColor4::white,[](F32&,F32& y){y=llmax(y,-84.f);});
        tab(p,"",Star,Icon::Star,true);
        nameplate(name,p,-.5f*CH+15.5f,15.f,CW-8.f,25.f);
    }
    // A place where a card could lie.
    void empty(const Spot& p,F32 w,F32 h,const std::string& words,F32 px,F32 strength)
    {
        const auto tint=rgb(0xe9bf68)%strength;
        {
            const Ink ink;
            ink.box(p,0,0,w,h,12,rgb(0x0a1030)%(.35f*strength));
            const auto run=[&](F32 x0,F32 y0,F32 x1,F32 y1)
            {
                const F32 len=std::hypot(x1-x0,y1-y0),turn=std::atan2(y1-y0,x1-x0);
                const S32 n=llmax(1,ll_round(len/13.f));
                for(S32 i=0;i<n;++i)
                {
                    const F32 t=(i+.5f)/n;
                    ink.box(p.in(mixed(x0,x1,t),mixed(y0,y1,t),1.f,turn),0,0,7,2,1,tint);
                }
            };
            const F32 a=.5f*w,b=.5f*h;
            run(12-a,b,a-12,b);run(12-a,-b,a-12,-b);run(-a,12-b,-a,b-12);run(a,12-b,a,b-12);
        }
        say(words,p,0,0,w-10,px,tint);
    }
};

// A button of the court: dark blue enamel in a thin gold rim.
void button(const Spot& p,const std::string& words,F32 x,F32 y,F32 w,F32 h,F32 heat,bool on,F32 px=14.f,Icon icon=Icon::Star,bool hasIcon=false)
{
    if(w<4.f)return;
    {
        const Ink ink;
        ink.box(p,x,y-2.f,w+2.f,h+2.f,.5f*h,LLColor4(0.f,0.f,.01f,.38f));
        if(on)ink.plate(p,x,y,w,h,.5f*h,AurexaProfileDraw::mix(rgb(0xffe6a6),LLColor4::white,.35f*heat),rgb(0xd99a35),rgb(0xfff0c4));
        else ink.plate(p,x,y,w,h,.5f*h,AurexaProfileDraw::mix(rgb(0x1b2348),rgb(0x34427c),heat),AurexaProfileDraw::mix(rgb(0x0f1530),rgb(0x1e2a5c),heat),AurexaProfileDraw::mix(brass,bright,heat));
    }
    const auto ink=on?sepia:rgb(0xfff0cf);
    F32 mid=x,room=w-14.f;
    if(hasIcon)
    {
        mark(icon,p,words.empty()?x:x-.5f*w+13.f,y,14,on?sepia:bright,1.7f);
        mid+=8.f;room-=14.f;
    }
    say(words,p,mid,y+.5f,room,px,ink);
}
