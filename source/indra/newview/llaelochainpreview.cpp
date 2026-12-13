/** Accessory motion, a draggable articulated necklace. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelochainpreview.h"

#include "llaeloappearance.h"
#include "llaurexacomponents.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llwindow.h"

#include <algorithm>
#include <array>
#include <cmath>

namespace
{
using AeloChain::Solver;
using AeloChain::Vec;
constexpr int pendant = Solver::pendant;
constexpr F32 halfLength = .255f, drop = .055f;

// Stage coordinates are millimetres, positive downwards, with the neck at x=0.
struct StagePoint
{
    F32 x, y;
    Vec metres() const { return { x * .001f, y * .001f, 0.f }; }
};
StagePoint stagePoint(const Vec& p) { return { p.x * 1000.f, p.y * 1000.f }; }

struct StagePose
{
    StagePoint center;
    F32 c, s;
    StagePose(StagePoint p, F32 angle) : center(p), c(std::cos(angle)), s(std::sin(angle)) {}
    StagePoint at(F32 x, F32 y) const { return {center.x + c*x - s*y, center.y + s*x + c*y}; }
};

LLColor4 rgb(U32 color, F32 alpha = 1.f)
{
    return LLColor4(F32((color >> 16) & 255u) / 255.f, F32((color >> 8) & 255u) / 255.f,
                    F32(color & 255u) / 255.f, alpha);
}

struct DisplayStage
{
    F32 scale, x, y, height;
    DisplayStage(S32 width, S32 panelHeight) : height(F32(panelHeight))
    {
        scale = std::max(.001f, std::min(F32(width)/410.f, height/479.f));
        x = F32(width)*.5f;
        y = (height + 479.f*scale)*.5f;
    }
    void vertex(StagePoint p, const LLColor4& color) const
    {
        gGL.color4fv(color.mV);
        gGL.vertex2f(x + p.x*scale, y - p.y*scale);
    }
    void triangle(StagePoint a, StagePoint b, StagePoint d, const LLColor4& color) const
    {
        vertex(a, color); vertex(b, color); vertex(d, color);
    }
    void strip(StagePoint a, StagePoint b, StagePoint d, StagePoint e,
               const LLColor4& ca, const LLColor4& cb, const LLColor4& cd, const LLColor4& ce) const
    {
        vertex(a, ca); vertex(b, cb); vertex(d, cd);
        vertex(d, cd); vertex(b, cb); vertex(e, ce);
    }
};

// Reuse the viewer's unit circle for the gold links, pavé stones and bezel.
StagePoint circle(int i)
{
    const auto& v = AurexaProfileDraw::unitCircle()[i % AurexaProfileDraw::circleSegments];
    return {v.mV[VX], v.mV[VY]};
}

void oval(const DisplayStage& stage, const StagePose& pose, F32 w, F32 h,
          const LLColor4& center, const LLColor4& rim, int stride = 6)
{
    auto previous = pose.at(w, 0.f);
    for (int i = stride; i <= AurexaProfileDraw::circleSegments; i += stride)
    {
        const auto v = circle(i);
        const auto next = pose.at(w*v.x, h*v.y);
        stage.vertex(pose.center, center); stage.vertex(next, rim); stage.vertex(previous, rim);
        previous = next;
    }
}

void bust(const DisplayStage& stage, const StagePose& body)
{
    // Fixed warm studio light behind dark velvet. The cross sections describe
    // the outline of the form relative to its pivot, 120 mm below the top.
    const F32 sideEdge = stage.x / stage.scale;
    const F32 topEdge = (stage.y - stage.height) / stage.scale;
    const F32 bottomEdge = stage.y / stage.scale;
    stage.strip({-sideEdge,topEdge},{sideEdge,topEdge},{-sideEdge,bottomEdge},{sideEdge,bottomEdge},
                rgb(0x413b35),rgb(0xc7b397),rgb(0xa99678),rgb(0x6a625a));
    oval(stage, StagePose({-124,144},0), 500, 345, rgb(0xffe6b5,.57f), rgb(0xffe6b5,0.f));
    constexpr StagePoint sections[] = {{114,-500},{112,-118},{111,-50},{113,-40},{118,-30},
        {127,-20},{138,-12},{160,0},{191,11},{237,21},{285,34},{313,46},{337,62},
        {362,86},{386,118},{401,156},{420,264},{430,560}};
    constexpr std::array<U32,13> cloth{{0xe7d2af,0x766655,0x4e483e,0x2a2d2a,0x232522,0x171b18,
        0x1e2220,0x161917,0x101312,0x151916,0x21221f,0x645237,0xffdaa2}};
    constexpr std::array<F32,13> fractions{{-1,-.992f,-.97f,-.81f,-.58f,-.3f,0,.28f,.6f,.83f,.973f,.995f,1}};
    struct Sample { StagePoint p; LLColor4 color; };
    std::array<Sample,13> prev{};
    bool first = true;
    for (const auto& section : sections)
    {
        Sample left{}, upperLeft{};
        for (size_t i=0; i<fractions.size(); ++i)
        {
            const F32 f = fractions[i];
            const F32 shine = std::max(0.f, 1.f - std::abs(section.y-16.f)/38.f);
            const F32 rim = shine*f*f*f*f;
            const auto color = AurexaProfileDraw::mix(rgb(cloth[i]), rgb(0xe8cca2), rim*.4f);
            const Sample next{body.at(section.x*f,section.y),color};
            if (i && !first)
                stage.strip(upperLeft.p,prev[i].p,left.p,next.p,upperLeft.color,prev[i].color,left.color,next.color);
            upperLeft=prev[i]; prev[i]=next; left=next;
        }
        first=false;
    }
    for (F32 side : {-1.f,1.f})
    {
        const LLColor4 light = rgb(0xc2b799,.10f), clear = rgb(0xc2b799,0.f);
        stage.strip(body.at(86*side,-89),body.at(79*side,-90),body.at(72*side,7),body.at(42*side,1),
                    clear,clear,light,clear);
        stage.strip(body.at(72*side,7),body.at(42*side,1),body.at(10*side,75),body.at(10*side,75),
                    light,clear,clear,clear);
    }
    oval(stage,StagePose(body.at(-59,175),0),211,130,rgb(0x968d74,.13f),rgb(0x968d74,0.f));
}

// Highlight position follows the tangent relative to a world-space softbox,
// so a link catches light as it turns. The outer band feathers to transparent.
void gilt(const DisplayStage& stage,const StagePose& pose,F32 rx,F32 ry,F32 radius,int stride)
{
    struct Edge { StagePoint point; LLColor4 color; };
    std::array<Edge,5> prev{};
    constexpr std::array<F32,5> levels{{-1.f,-.56f,.26f,.83f,1.22f}};
    for (int i=0; i<=AurexaProfileDraw::circleSegments; i+=stride)
    {
        const auto v=circle(i);
        const F32 light=(v.x*pose.c-v.y*pose.s)*.55f+(v.y*pose.c+v.x*pose.s)*.83f;
        const F32 spec=std::min(1.f,std::abs(light));
        const F32 glint=spec*spec*spec*spec;
        const auto dark=rgb(0x643205), bright=rgb(0xfff4c9);
        const std::array<LLColor4,5> colors{{dark,
            AurexaProfileDraw::mix(rgb(0xb47129),bright,std::max(light,0.f)),
            AurexaProfileDraw::mix(rgb(0xfab956),bright,glint),
            AurexaProfileDraw::mix(dark,bright,std::max(-light,0.f)),rgb(0xffda87,0.f)}};
        Edge corner{},last{};
        for (size_t j=0;j<levels.size();++j)
        {
            const F32 t=levels[j]*radius;
            const Edge next{pose.at(v.x*(rx+t),v.y*(ry+t)),colors[j]};
            if(i && j)
                stage.strip(corner.point,prev[j].point,last.point,next.point,
                            corner.color,prev[j].color,last.color,next.color);
            corner=prev[j];prev[j]=next;last=next;
        }
    }
}

void brilliant(const DisplayStage& stage,StagePoint p,F32 r)
{
    const StagePoint a{p.x-r,p.y},b{p.x,p.y-r},d{p.x+r,p.y},e{p.x,p.y+r};
    stage.triangle(a,b,p,rgb(0xfffdf1));stage.triangle(b,d,p,rgb(0xc4b59b));
    stage.triangle(d,e,p,rgb(0xfff6de));stage.triangle(e,a,p,rgb(0x958769));
}

void stone(const DisplayStage& stage,const StagePose& gem,int choice)
{
    static constexpr U32 colors[3][6] = {
        {0x001f1c,0x073b2d,0x006347,0x16a477,0x72e7b6,0xe3fff5},
        {0x310722,0x620a23,0xaa1235,0xe72d49,0xff9892,0xfff3ed},
        {0x0a1433,0x112354,0x193f92,0x3d72da,0xa5cdff,0xf2f7ff}};
    const auto& palette=colors[choice];
    const auto gold=rgb(0xc89446);
    oval(stage,gem,32,42,gold,rgb(0x663809));
    gilt(stage,gem,30.5f,40.f,2.1f,4);
    for(int i=0;i<AurexaProfileDraw::circleSegments;i+=6)
    {
        const auto v=circle(i);
        brilliant(stage,gem.at(27.8f*v.x,37.1f*v.y),2.45f);
    }
    gilt(stage,gem,24.6f,34.f,1.65f,4);
    constexpr int outer[] = {1,2,4,3,1,2,3,2,4,3,1,2,3,1,3,0};
    constexpr int inner[] = {2,1,3,2,4,3,1,3,5,2,3,0,2,3,4,2};
    const auto edge=[&](int i){ const auto v=circle(i*12);return gem.at(v.x*23.4f,v.y*32.8f); };
    const auto table=[&](int i){ const auto v=circle(i*12+6);return gem.at(v.x*15.5f,v.y*21.7f); };
    const auto shade=[&](int i){
        const F32 t=circle(i*12+6).y;
        return AurexaProfileDraw::mix(rgb(palette[1]),rgb(palette[4]),t*t);
    };
    for(int i=0;i<16;++i)
    {
        const auto w=table(i),z=table((i+15)%16);
        stage.triangle(edge(i),edge(i+1),w,rgb(palette[outer[i]]));
        stage.triangle(edge(i),w,z,rgb(palette[inner[i]]));
        stage.vertex(gem.center,rgb(palette[0]));stage.vertex(w,shade(i));stage.vertex(z,shade((i+15)%16));
    }
    stage.triangle(gem.at(-14,-6),gem.at(-5,-20),gem.at(10,-15),rgb(0xfaffff,.26f));
    for(int i=2;i<16;i+=4)
        oval(stage,StagePose(edge(i),0),2.8f,3.5f,rgb(0xffffd9),rgb(0xab7728),16);
    const auto glint=gem.at(-19,-26);
    oval(stage,StagePose(glint,0),10,10,rgb(0xffe7a4,.68f),rgb(0xffdf87,0.f));
    brilliant(stage,glint,3.f);
    stage.triangle({glint.x-1,glint.y},{glint.x+1,glint.y},{glint.x,glint.y-10},rgb(0xfff5cf));
}

void necklace(const DisplayStage& stage,const Solver& sim,int gem,bool anchors)
{
    const auto point=[&](int i){return stagePoint(sim.points[i]);};
    // Cast shadows first, then place each oval between the two simulated pins.
    for(int i=0;i<Solver::count;++i)
    {
        const auto p=point(i);
        oval(stage,StagePose({p.x+1,p.y+5},0),12,12,rgb(0x030402,.9f),rgb(0x030402,0.f),16);
    }
    const StagePoint hub=point(Solver::middle),end=point(pendant);
    const F32 angle=std::atan2(hub.x-end.x,end.y-hub.y);
    oval(stage,StagePose({end.x+2,end.y+6},angle),43,54,rgb(0x030402),rgb(0x020402,0.f));
    for(int i=0;i<Solver::count;++i)
    {
        const auto a=point(i),b=point(i+1);
        const F32 len=std::hypot(b.x-a.x,b.y-a.y);
        const StagePose link({(a.x+b.x)*.5f,(a.y+b.y)*.5f},std::atan2(b.y-a.y,b.x-a.x));
        gilt(stage,link,len*.5f+2.2f,i%2 ? 3.15f : 4.7f,2.55f,12);
    }
    const StagePose bail(hub,angle);
    gilt(stage,StagePose(bail.at(0,5),angle),8.3f,10.8f,2.4f,8);
    const StagePose jewel(end,angle);
    stage.strip(bail.at(-5,6),bail.at(5,6),jewel.at(-7,-34),jewel.at(7,-34),
                rgb(0x9c5413),rgb(0xf6cf90),rgb(0xffdc95),rgb(0x985c19));
    brilliant(stage,bail.at(0,10),4.1f);
    stone(stage,jewel,gem);
    if(anchors)for(int i : {0,Solver::middle,Solver::count})
    {
        const StagePose pin(point(i),0);
        oval(stage,pin,14,14,rgb(0xe0fff2),rgb(0xe0fff2));
        oval(stage,pin,12,12,rgb(0x07513e),rgb(0x07513e));
        oval(stage,pin,5,5,rgb(0xa8f9d1),rgb(0xa8f9d1));
    }
}
}

LLPanelAeloChainPreview* LLPanelAeloChainPreview::create(const LLRect& rect)
{
    return new LLPanelAeloChainPreview(rect);
}

LLPanelAeloChainPreview::LLPanelAeloChainPreview(const LLRect& rect)
    : LLPanel(LLPanel::Params())
{
    setName("accessory_motion_preview");
    setMouseOpaque(true);
    setBackgroundVisible(false);
    setShape(rect);
    setFollowsAll();
    restart();
}

LLPanelAeloChainPreview::~LLPanelAeloChainPreview()
{
    release();
}

void LLPanelAeloChainPreview::release()
{
    mDragging=false;
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
}

void LLPanelAeloChainPreview::restart()
{
    release();
    mMotion="stop";
    mTime=mX=mY=mAngle=mSettle=0.f;
    mLastFrame=0.;
    mChain.reset({-.110f,.087f,0.f},{.110f,.087f,0.f},halfLength,drop);
    dirtyRect();
}

void LLPanelAeloChainPreview::setMotionSettings(const AeloChain::Settings& settings)
{
    const bool toggle=mSettings.enabled!=settings.enabled;
    if (!toggle && mSettings.grams==settings.grams && mSettings.damping==settings.damping &&
        mSettings.flexibility==settings.flexibility) return;
    mSettings=settings;
    if (toggle)
    {
        release();
        const StagePose body({mX,120.f+mY},mAngle);
        mChain.reset(body.at(-110,-33).metres(),body.at(110,-33).metres(),halfLength,drop);
    }
    mSettle=4.f;
    dirtyRect();
}

void LLPanelAeloChainPreview::setGem(int index)
{
    index=std::clamp(index,0,2);
    if (mGem==index) return;
    mGem=index;
    dirtyRect();
}

void LLPanelAeloChainPreview::setShowAnchors(bool show)
{
    if (mShowAnchors==show) return;
    mShowAnchors=show;
    dirtyRect();
}

void LLPanelAeloChainPreview::setLive(bool live)
{
    if (mLive==live) return;
    mLive=live;
    dirtyRect();
}

bool LLPanelAeloChainPreview::held(float& aside) const
{
    aside=(mChain.points[pendant].x-mX*.001f)/.28f;
    return mDragging;
}

void LLPanelAeloChainPreview::play(const std::string& mode)
{
    mMotion=(mode=="walk" || mode=="turn" || mode=="dance") ? mode : "stop";
    mTime=0.f;
    mSettle=5.f;
    dirtyRect();
}

void LLPanelAeloChainPreview::nudge()
{
    if (!mSettings.enabled) return;
    const F32 impulse=AeloAppearance::tokens.reduceMotion ? .31f : .72f;
    mChain.nudge(mChain.points[pendant].x>0 ? -impulse : impulse);
    mSettle=5.f;
    dirtyRect();
}

void LLPanelAeloChainPreview::advance(F32 seconds)
{
    mTime+=seconds;
    const F32 t=mTime;
    const F32 duration=mMotion=="walk" ? 5.2f : mMotion=="dance" ? 6.1f : 2.f;
    if (mMotion!="stop" && t>=duration) play("stop");

    // The gestures move only the shoulders. Gravity, inertia and the two
    // constraints determine the movement of the chain and the suspended gem.
    const F32 amount=(AeloAppearance::tokens.reduceMotion ? .4f : 1.f)*std::min(1.f,6.f*t);
    F32 x=0.f,y=0.f,angle=0.f;
    if (mMotion=="walk")
    {
        x=15.f*std::sin(t*6.f);
        y=-9.f*std::cos(t*12.f);
        angle=.057f*std::sin(t*6.f+.5f);
    }
    else if (mMotion=="turn")
    {
        const F32 turn=t<1.3f ? std::sin(t*4.83322f)*(t<.65f ? 1.f : .72f) : 0.f;
        x=58.f*turn;
        angle=.14f*turn;
    }
    else if (mMotion=="dance")
    {
        x=32.f*std::sin(t*5.6f)+14.f*std::cos(t*9.f);
        y=13.f*std::sin(t*11.2f);
        angle=.133f*std::cos(t*5.6f);
    }
    const F32 blend=1.f-std::exp(-seconds*(mMotion=="stop" ? 15.f : 28.f));
    mX+=(x*amount-mX)*blend;
    mY+=(y*amount-mY)*blend;
    mAngle+=(angle*amount-mAngle)*blend;
    const StagePose body({mX,120.f+mY},mAngle);
    mChain.step(seconds,body.at(-110,-33).metres(),body.at(110,-33).metres(),mSettings,
                mDragging ? &mGrab : nullptr);
    mSettle=std::max(0.f,mSettle-seconds);
}

void LLPanelAeloChainPreview::draw()
{
    const LLRect box=getLocalRect();
    if (box.isEmpty()) return;
    const F64 now=LLFrameTimer::getElapsedSeconds().value();
    if (!gFocusMgr.getAppHasFocus())
    {
        release();
        mLastFrame=0.;
    }
    else
    {
        if (mMotion!="stop" || mDragging || mSettle>0.f)
        {
            const F32 seconds=mLastFrame>0. ? F32(std::clamp(now-mLastFrame,0.,.066)) : 0.f;
            advance(seconds);
            AeloAppearance::premiumArtPainted=true;
        }
        mLastFrame=now;
    }

    LLLocalClipRect clip(box);
    const DisplayStage stage(box.getWidth(),box.getHeight());
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    bust(stage,StagePose({mX,120.f+mY},mAngle));
    necklace(stage,mChain,mGem,mShowAnchors);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);

    if (box.getHeight()>=240 && box.getWidth()>=140)
    {
        const char* hint=!mSettings.enabled ? "Rigid attachment" :
                         mDragging ? "Release to swing" :
                         mLive ? "Drag here to pull on yours" : "Drag the pendant";
        LLFontGL::getFontSansSerifSmall()->renderUTF8(hint,0,F32(box.getCenterX()),F32(box.mBottom+16),
            rgb(0xfff9eb),LLFontGL::HCENTER,LLFontGL::VCENTER,LLFontGL::NORMAL,LLFontGL::NO_SHADOW,
            S32_MAX,box.getWidth()-12,nullptr,true);
    }
}

Vec LLPanelAeloChainPreview::atMouse(S32 x,S32 y) const
{
    const DisplayStage stage(getRect().getWidth(),getRect().getHeight());
    return StagePoint{(F32(x)-stage.x)/stage.scale,(stage.y-F32(y))/stage.scale}.metres();
}

bool LLPanelAeloChainPreview::onPendant(S32 x,S32 y) const
{
    const Vec d=atMouse(x,y)-mChain.points[pendant];
    return mSettings.enabled && d.x*d.x + d.y*d.y <= .052f*.052f;
}

bool LLPanelAeloChainPreview::handleMouseDown(S32 x,S32 y,MASK)
{
    if (!onPendant(x,y)) return true;
    mGrab=mChain.points[pendant];
    mGrabOffset=mGrab-atMouse(x,y);
    mDragging=true;
    gFocusMgr.setMouseCapture(this);
    dirtyRect();
    return true;
}

bool LLPanelAeloChainPreview::handleHover(S32 x,S32 y,MASK)
{
    if (mDragging && hasMouseCapture())
    {
        const Vec target=atMouse(x,y)+mGrabOffset;
        mGrab={std::clamp(target.x,-.14f,.14f),std::clamp(target.y,.295f,.378f),0.f};
        getWindow()->setCursor(UI_CURSOR_TOOLGRAB);
    }
    else if (onPendant(x,y)) getWindow()->setCursor(UI_CURSOR_HAND);
    return true;
}

bool LLPanelAeloChainPreview::handleMouseUp(S32,S32,MASK)
{
    release();
    return true;
}

void LLPanelAeloChainPreview::onMouseCaptureLost()
{
    mDragging=false;
    mSettle=5.f;
    LLPanel::onMouseCaptureLost();
}

void LLPanelAeloChainPreview::onVisibilityChange(bool visible)
{
    if (!visible) release();
    mLastFrame=0.;
    LLPanel::onVisibilityChange(visible);
}
