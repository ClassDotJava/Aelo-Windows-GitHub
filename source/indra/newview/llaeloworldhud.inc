// SPDX-License-Identifier: LGPL-2.1-only
#include "llaelosignaturerest.inc"
// Orbit owns the panels. Only the active scene receives input or animation ticks.
class SignaturePanel : public LLPanel
{
public:
    explicit SignaturePanel(const LLPanel::Params& p):LLPanel(p){}
    virtual void tick(const LLCoordGL& mouse,bool covered,bool fresh)=0;
    virtual void sleep()=0;
    // A temporary HUD hide may span a region change or a camera session.
    // A panel can keep its local session data if it releases all input.
    virtual bool pauseForMode(){return false;}
    virtual void settings()=0;
    virtual bool overlayOpen() const=0;
    virtual S32 height() const=0;
    // Where a stack of tools in the lower left corner ends, or 0.
    virtual S32 stackEnd() const {return 0;}
    virtual LLRect voiceBox() const=0;
    virtual LLRect allToolsBox() const=0;
    // A theme may answer the All tools button itself first.
    virtual bool allTools() {return false;}
    // The launcher remains one real, focusable viewer button. Its entire
    // face belongs to the instrument holding it, including the pressed pose.
    virtual void drawAllTools(const LLRect& box,bool over,bool down)=0;
    virtual void drawDirectory(const LLRect& box,const std::string& title)=0;
    // Where the full list opens, for a theme with a frame of its own. Empty
    // leaves the place to the bar.
    virtual LLRect directoryPlace(S32 span,S32 tall) const {return LLRect();}
    virtual bool key(KEY key,MASK mask,bool repeated)=0;
    // Tools the user dropped on this HUD live in its artwork. It says where
    // each one sits, in order, and paints it there in its own material: a
    // tool, the empty seat while customizing, or the tool in the hand.
    virtual void toolSeats(S32 places,std::vector<LLRect>& seats) const {}
    virtual void drawToolSeat(const LLRect& seat,const std::string& title,AeloIcons::Icon glyph,const AeloToolSeat::Face& face){}
    // True when the seat itself shows what the tool is called.
    virtual bool toolSeatsNamed() const {return false;}
    // True while the tools window is up: a HUD that tucks itself away stays out.
    bool mArranging=false;
};

// Sprites are measured from the top left of a 2048 square. Sample within
// the edge texels so neighbouring animation frames cannot bleed into the HUD.
class SignatureAtlas
{
    AeloSidekickArt::Flight::Plate mPlate;
    std::vector<std::array<LLVector2,2>> mKnots;
public:
    explicit SignatureAtlas(const char* path):mPlate{path}{}
    bool pigment(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,const LLColor4& tint,F32 angle=0.f)
    {
        return paint(dest,x,y,w,h,tint,angle);
    }
    bool draw(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,F32 opacity=1.f,F32 radiansCCW=0.f)
    {
        return paint(dest,x,y,w,h,LLColor4(1.f,1.f,1.f,opacity),radiansCCW);
    }
    // The painting on a soft sheet of knots. place() gives each knot its spot:
    // u counts from the left and v from the bottom, both from 0 to 1.
    // tone() says how much of the tint is there.
    template<class Place,class Tone> bool bend(S32 x,S32 y,S32 w,S32 h,S32 cols,S32 rows,const LLColor4& tint,const Place& place,const Tone& tone)
    {
        if(tint.mV[3]<=0.f)return false;
        auto texture=mPlate.get();
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return false;
        const auto& clip=texture->getClipRegion();
        const auto knot=[&](S32 i,S32 j)
        {
            const F32 u=F32(i)/cols,v=F32(j)/rows;
            const LLVector2 at=place(u,v);
            gGL.color4fv((tint%tone(u,v)).mV);
            gGL.texCoord2f(clip.mLeft+(x+.5f+(w-1)*u)*clip.getWidth()/2048.f,
                           clip.mTop-(y+.5f+(h-1)*(1.f-v))*clip.getHeight()/2048.f);
            gGL.vertex2f(at.mV[VX],at.mV[VY]);
        };
        gGL.begin(LLRender::TRIANGLES);
        for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i)
        {
            knot(i,j);knot(i+1,j);knot(i+1,j+1);
            knot(i,j);knot(i+1,j+1);knot(i,j+1);
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        return true;
    }
    // The same sheet of knots in one colour. from() says which spot of the
    // atlas, in its pixels from the top left, a knot shows once it is placed.
    // The atlas stays bound: the pieces of one HUD go out in a single draw.
    // Whoever draws bare colour next unbinds it, as after any text.
    template<class Place,class From> bool weave(S32 cols,S32 rows,const LLColor4& tint,const Place& place,const From& from)
    {
        if(tint.mV[3]<=.002f)return false;
        auto texture=mPlate.get();
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return false;
        const auto& clip=texture->getClipRegion();
        mKnots.resize(std::size_t(cols+1)*(rows+1));
        auto knot=mKnots.begin();
        for(S32 j=0;j<=rows;++j)for(S32 i=0;i<=cols;++i,++knot)
        {
            const F32 u=F32(i)/cols,v=F32(j)/rows;
            const LLVector2 at=place(u,v),spot=from(u,v,at);
            *knot={at,LLVector2(clip.mLeft+spot.mV[VX]*clip.getWidth()/2048.f,clip.mTop-spot.mV[VY]*clip.getHeight()/2048.f)};
        }
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv(tint.mV);
        for(S32 j=0;j<rows;++j)for(S32 i=0;i<cols;++i)
        {
            const S32 a=j*(cols+1)+i,b=a+cols+1;
            for(S32 k:{a,a+1,b+1,a,b+1,b})
            {
                gGL.texCoord2f(mKnots[k][1].mV[VX],mKnots[k][1].mV[VY]);
                gGL.vertex2f(mKnots[k][0].mV[VX],mKnots[k][0].mV[VY]);
            }
        }
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        return true;
    }
    // Bare colour from a white spot of the sheet, so plates and marks go out
    // in the same draw as the paintings round them.
    bool ink(F32 x,F32 y)
    {
        auto texture=mPlate.get();
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return false;
        const auto& clip=texture->getClipRegion();
        gGL.texCoord2f(clip.mLeft+x*clip.getWidth()/2048.f,clip.mTop-y*clip.getHeight()/2048.f);
        return true;
    }
    // relief
    // Continuous specular band for small pieces of metal. Keep the atlas UVs
    // fixed and interpolate the light between knots in one textured draw.
    // At dock scale, cutting the art into separate pixel strips causes shimmer.
    void polish(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,F32 at,F32 strength,F32 wide=.16f)
    {
        if(dest.isEmpty() || w<1 || h<1 || wide<=0.f || strength<=.002f ||
           at<-2.f*wide || at>1.f+2.f*wide)return;
        const S32 columns=llclamp(ll_round(4.f/wide),12,40);
        gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
        bend(x,y,w,h,columns,3,LLColor4::white,
            [&](F32 u,F32 v){return LLVector2(dest.mLeft+u*dest.getWidth(),dest.mBottom+v*dest.getHeight());},
            [&](F32 u,F32 v){
                const F32 d=(u-at)/wide-1.5f*(v-.5f);
                const F32 falloff=llmax(0.f,1.f-d*d);
                return strength*falloff*falloff;
            });
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }

    // The painting's own outline, soft and dark, a little below it. Every
    // cut edge, crown and wheel throws its real shadow.
    void shade(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,S32 lift,F32 strength,F32 radiansCCW=0.f)
    {
        for(S32 k=3;k>0;--k)
        {
            LLRect r(dest);
            r.stretch(k);r.translate(k-1,-lift);
            paint(r,x,y,w,h,LLColor4(.01f,.015f,.04f,strength*(.17f+.05f*(3-k))),radiansCCW);
        }
    }
    // Light that runs across the painted surface and keeps to its outline.
    // at goes from 0 to 1 over the piece; outside of that there is nothing.
    void sheen(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,F32 at,F32 strength,F32 wide=.16f)
    {
        if(at<-.35f || at>1.35f || dest.getWidth()<24 || strength<=0.f)return;
        constexpr S32 rows=4,steps=9;
        gGL.setSceneBlendType(LLRender::BT_ADD_WITH_ALPHA);
        for(S32 j=0;j<rows;++j)
        {
            const S32 t=dest.mTop-dest.getHeight()*j/rows,b=dest.mTop-dest.getHeight()*(j+1)/rows;
            const F32 slant=.5f*wide*(1.5f-F32(j));
            for(S32 i=0;i<steps;++i)
            {
                const F32 d=(F32(i)+.5f)/steps*2.f-1.f;
                const F32 u0=llclamp(at+slant+wide*(d-1.f/steps),0.f,1.f),u1=llclamp(at+slant+wide*(d+1.f/steps),0.f,1.f);
                const S32 l=dest.mLeft+ll_round(dest.getWidth()*u0),r=dest.mLeft+ll_round(dest.getWidth()*u1);
                const S32 sl=S32(w*u0),sr=S32(w*u1);
                if(r<=l || sr<=sl)continue;
                paint(LLRect(l,t,r,b),x+sl,y+h*j/rows,sr-sl,llmax(1,h/rows),LLColor4(1.f,1.f,1.f,strength*(1.f-d*d)));
            }
        }
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
    }
    // All of it at once: shadow, painting, and a slow passing light.
    bool relief(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,F32 at,F32 strength=.34f,S32 lift=5)
    {
        shade(dest,x,y,w,h,lift,1.f);
        const bool drawn=draw(dest,x,y,w,h);
        if(drawn)sheen(dest,x,y,w,h,at,strength);
        return drawn;
    }
    // end relief
private:
    bool paint(const LLRect& dest,S32 x,S32 y,S32 w,S32 h,const LLColor4& tint,F32 radiansCCW=0.f)
    {
        const F32 opacity=tint.mV[3];
        if(dest.isEmpty() || opacity<=0.f || w<1 || h<1)return false;
        auto texture=mPlate.get();
        if(!texture || !gGL.getTexUnit(0)->bind(texture->getImage().get()))return false;
        const auto& clip=texture->getClipRegion();
        const F32 c=std::cos(radiansCCW),s=std::sin(radiansCCW);
        const F32 dx=static_cast<F32>(dest.getWidth());
        const F32 dy=static_cast<F32>(dest.getHeight());
        const auto vertex=[&](F32 u,F32 v)
        {
            const F32 a=dx*(u-.5f),b=dy*(v-.5f);
            gGL.texCoord2f(clip.mLeft+(x+.5f+(w-1)*u)*clip.getWidth()/2048.f,
                           clip.mTop-(y+.5f+(h-1)*(1.f-v))*clip.getHeight()/2048.f);
            gGL.vertex2f(dest.mLeft+.5f*dx+c*a-s*b,dest.mBottom+.5f*dy+s*a+c*b);
        };
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4fv(tint.mV);
        vertex(0,0);vertex(1,0);vertex(1,1);
        vertex(0,0);vertex(1,1);vertex(0,1);
        gGL.end();
        gGL.color4f(1.f,1.f,1.f,1.f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        return true;
    }
};

#include "llaelosignaturepiece.inc"
#include "llaelotriokit.inc"
#include "llaelowildcardhud.inc"
#include "llaelograffitihud.inc"
#include "llaeloswitchboardhud.inc"
#include "llaelopapercrafthud.inc"
#include "llaeloghostlighthud.inc"
#include "llaelotypesethud.inc"
#include "llaelodrifthud.inc"
#include "llaelochromahud.inc"
#include "llaelofrequencyhud.inc"
#include "llaelomonohud.inc"
#include "llaelomurmurhud.inc"
#include "llaelothornhud.inc"
#include "llaelovesperhud.inc"
#include "llaeloseamhud.inc"
#include "llaelovoidhud.inc"
#include "llaeloparadoxhud.inc"
#include "llaeloastrolabehud.inc"

bool Orbit::worldTools() {return mWorld && mWorld->allTools();}

void Orbit::sleepWorld(bool temporary)
{
    if(!mWorld)return;
    if(mPage==Page::Tools)show(Page::None);
    if(temporary && !AeloHudPack::active() && mWorldId==AurexaGlass::premiumStyle() && mWorld->pauseForMode())
    {
        gFocusMgr.releaseFocusIfNeeded(mWorld);
        return;
    }
    mWorld->sleep();
    gFocusMgr.releaseFocusIfNeeded(mWorld);
    mWorld->setVisible(false);
    mWorld=nullptr;
    mWorldId.clear();
    mLayoutDirty=true;
    mNextSnapshot=0.;
    mHudTheme.clear();
    AeloNearbyRibbon::setCalm(false);
}

bool Orbit::updateWorld(const LLCoordGL& mouse)
{
    const auto id=AurexaGlass::premiumStyle();
    // Meridian keeps the windows it has, so it is not one of isWorld()'s.
    if(AeloHudPack::active() || !(AeloNativePremium::isWorld(id) || AeloNativePremium::isMeridian(id)))return false;
    const bool first=!mWorld;
    if(first)
    {
        mWorldId=std::string(id);
        auto& hud=mWorldPanels[mWorldId];
        if(!hud)
        {
            LLPanel::Params p;
            p.name(mWorldId);
            p.rect(getLocalRect());
            p.mouse_opaque(false);
            auto launch=[this](const std::string& command,bool stop){return runSignatureCommand(command,stop);};
            if(id=="graffiti")hud=new Graffiti::Hud(p,launch);
            else if(id=="switchboard")hud=new Switchboard::Hud(p,launch);
            else if(id=="papercraft")hud=new Papercraft::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="ghostlight")hud=new Ghostlight::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="typeset")hud=new Typeset::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="drift")hud=new Drift::Hud(p,launch);
            else if(id=="chroma")hud=new Chroma::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="frequency")hud=new Frequency::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="mono")hud=new Mono::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="murmur")hud=new Murmur::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="thorn")hud=new Thorn::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="vesper")hud=new Vesper::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="seam")hud=new Seam::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="void")hud=new Void::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="paradox")hud=new Paradox::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="meridian")hud=new Astrolabe::Hud(p,launch,[this]{show(Page::Tools);});
            else return false;
            addChildInBack(hud);
        }
        if(mSidekick && mBotProjected)LLFloaterReg::hideInstance("aelo_sidekick");
        mSidekick=false;
        stopVoice();
        if(gFocusMgr.getMouseCapture()==this)gFocusMgr.setMouseCapture(nullptr);
        mHeld=KEY_NONE;
        show(Page::None);
        sRoleplayInBar=false;
        AeloNearbyRibbon::setCalm(true);
        mWorld=hud;
        mWorld->setVisible(true);
    }
    for(auto* child:*getChildList())
        if(child!=mWorld && child!=mVoiceAnchor && child->getVisible() && !launcherChild(child) && !dynamic_cast<LLChicletBar*>(child))child->setVisible(false);
    mWorld->tick(mouse,mPage==Page::Tools || pointerCoveredAt(mouse.mX,mouse.mY),first);
    if(mWorld->overlayOpen())
    {
        if(getChildList()->front()!=mWorld)sendChildToFront(mWorld);
    }
    else if(getChildList()->back()!=mWorld)sendChildToBack(mWorld);

    const S32 w=getRect().getWidth(),h=getRect().getHeight(),floor=mWorld->height();
    const bool paper=id=="papercraft",spirit=id=="ghostlight";
    // Keep the native windows out of the artwork. The exchange sign and
    // Graffiti's place sign drop to a second row at compact widths.
    const bool press=id=="typeset";
    const auto* mono=id=="mono"?static_cast<const Mono::Hud*>(mWorld):nullptr;
    const S32 header=mono?mono->topInset():
        id=="murmur"?Murmur::headerHeight(w,h):id=="thorn"?Thorn::headerHeight(w,h):id=="vesper"?Vesper::headerHeight(w,h):id=="seam"?Seam::headerHeight(w,h):id=="void"?Void::headerHeight(w,h):id=="paradox"?Paradox::headerHeight(w,h):id=="meridian"?Astrolabe::headerHeight(w,h):
        id=="frequency"?Frequency::headerHeight(w,h):id=="graffiti"?Graffiti::headerHeight(w):id=="chroma"?Chroma::headerHeight(w,h):id=="drift"?72:press?Typeset::topHeight(w,h):id=="switchboard"?Switchboard::headerHeight(w):spirit?Ghostlight::headerHeight(w,h):paper?Papercraft::headerHeight(w,h):(w<592?134:80);
    const S32 rightHeader=press?header+36:header;
    const S32 trayTop=llmax(36,h-rightHeader-6);
    // Keep newly opened floaters clear of the live camera strip, inbox
    // and open sleeve when there is enough room for a usable window.
    const S32 beside=mWorld->stackEnd();
    const bool inset=(id=="thorn" || id=="vesper" || id=="seam") && beside>0 && w-beside>=460;
    const S32 rail=mono?mono->stackEnd():id=="paradox"?Paradox::leftOf(w,h):id=="frequency"?Frequency::leftOf(w,h):id=="chroma"?Chroma::leftOf(w,h):inset?beside+8:id=="murmur" && w>=700?llmax(12,beside):press && w>=650?Typeset::indexWidth(w)+8:spirit?Ghostlight::leftOf(w,h):paper?Papercraft::leftOf(w,h):12;
    const S32 right=id=="paradox"?Paradox::rightOf(w,h):id=="frequency"?Frequency::rightOf(w,h):id=="chroma"?static_cast<const Chroma::Hud*>(mWorld)->rightOf():press && w>=820?w-166:spirit?Ghostlight::rightOf(w,h):w-12;
    mWorldWork=LLRect(rail,h-header-6,right,floor+12);
    mManaged={};
    mManaged.actions={0,0,w,floor};
    mManaged.chiclets={llmax(4,w-194),trayTop-30,w-12,trayTop};
    // The walking controls stay clear of the lamp on the stage.
    const S32 deckTop=spirit?Ghostlight::lampTop(w,h):floor;
    mManaged.walk={llmax(4,w/2-92),deckTop+8,w/2+92,deckTop+74};
    const S32 chatLeft=beside && w-beside>=640?beside+10:w-rail>=316?rail:12;
    const S32 chatRight=llmin(chatLeft+394,right);
    const S32 chatTop=h-header-6;
    S32 chatBottom=spirit?floor+14:llmax(128,floor+20);
    // Papercraft's theatre stands in the corner, and its crane beside it.
    if(paper && chatRight>Papercraft::theatreLeft(w,h)-10)chatBottom=llmax(chatBottom,Papercraft::theatreTop(w,h)+10);
    // Leave the window where it is if the remaining space is below its minimum.
    chatBottom=llmin(chatBottom,llmax(0,chatTop));
    mManaged.chat={chatLeft,chatBottom,chatRight,llmax(chatBottom,llmin(chatTop,chatBottom+302))};
    const S32 noticeTop=trayTop-36;
    mNoticeZone={llmax(8,right-360),llmax(0,llmin(llmax(floor+18,h-470),noticeTop-52)),right,noticeTop};
    const LLRect voice=mWorld->voiceBox();
    const bool showVoice=!voice.isEmpty();
    if(showVoice && voice!=mVoiceAnchor->getRect())mVoiceAnchor->setShape(voice);
    if(mVoiceAnchor->getVisible()!=showVoice)mVoiceAnchor->setVisible(showVoice);
    return true;
}

