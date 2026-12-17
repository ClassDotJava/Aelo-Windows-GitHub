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
    // The launcher remains one real, focusable viewer button. Its entire
    // face belongs to the instrument holding it, including the pressed pose.
    virtual void drawAllTools(const LLRect& box,bool over,bool down)=0;
    virtual void drawDirectory(const LLRect& box,const std::string& title)=0;
    virtual bool key(KEY key,MASK mask,bool repeated)=0;
};

// Sprites are measured from the top left of a 2048 square. Sample within
// the edge texels so neighbouring animation frames cannot bleed into the HUD.
class SignatureAtlas
{
    AeloSidekickArt::Flight::Plate mPlate;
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
    // relief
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

#include "llaelograffitihud.inc"
#include "llaeloswitchboardhud.inc"
#include "llaelopapercrafthud.inc"
#include "llaeloghostlighthud.inc"
#include "llaelotypesethud.inc"
#include "llaelodrifthud.inc"
#include "llaelochromahud.inc"
#include "llaelofrequencyhud.inc"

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
    if(AeloHudPack::active() || !AeloNativePremium::isWorld(id))return false;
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
            else if(id=="papercraft")hud=new Papercraft::Hud(p,launch);
            else if(id=="ghostlight")hud=new Ghostlight::Hud(p,launch);
            else if(id=="typeset")hud=new Typeset::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="drift")hud=new Drift::Hud(p,launch);
            else if(id=="chroma")hud=new Chroma::Hud(p,launch,[this]{show(Page::Tools);});
            else if(id=="frequency")hud=new Frequency::Hud(p,launch,[this]{show(Page::Tools);});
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
    const bool paper=id=="papercraft",spirit=id=="ghostlight",phone=id=="switchboard";
    // Keep the native windows out of the artwork. The exchange sign and
    // Night Line departure board drop to a second row at compact widths.
    const bool press=id=="typeset";
    const S32 header=id=="frequency"?Frequency::headerHeight(w,h):id=="chroma"?66:id=="drift"?72:press?Typeset::topHeight(w,h):phone?(w<444 && h>=480?188:120):spirit?96:paper?(w<466?100:80):(w<592?134:80);
    const S32 rightHeader=press?header+36:phone && w>=444?72:header;
    const S32 trayTop=llmax(36,h-rightHeader-6);
    const S32 rail=press && w>=650?Typeset::indexWidth(w)+8:spirit?140:paper?198:12;
    const S32 right=press && w>=820?w-166:spirit && w>=600?w-140:w-12;
    const S32 paperWidth=llclamp(llmin(w/4,h*2/5),139,260);
    const S32 foxTop=10+paperWidth*3/4;
    const S32 handleLeft=w-paperWidth-(w<466?10:llclamp(w/7,125,146)+12);
    mWorldWork=LLRect(rail,h-header-6,right,(paper?llmax(foxTop,floor):floor)+12);
    mManaged={};
    mManaged.actions={0,0,w,floor};
    mManaged.chiclets={llmax(4,w-194),trayTop-30,w-12,trayTop};
    mManaged.walk={llmax(4,w/2-92),floor+8,w/2+92,floor+74};
    const S32 beside=mWorld->stackEnd();
    const S32 chatLeft=beside && w-beside>=640?beside+10:w-rail>=316?rail:12;
    const S32 chatRight=llmin(chatLeft+394,right);
    const S32 chatTop=h-header-6;
    S32 chatBottom=spirit?floor+14:llmax(128,floor+20);
    if(paper && chatRight>handleLeft-10)
        chatBottom=llmax(chatBottom,llmax(foxTop,10+paperWidth*3/8+100)+10);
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

