// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaelowind.h"
#include "llaeloscrollfloater.h"
#include "v2math.h"
#include "v3color.h"
#include "v3math.h"
#include <functional>
#include <vector>
class LLGLSLShader;
class LLLineEditor;
namespace AeloWeather
{
void tick();
bool bind(LLGLSLShader& shader,bool permitted);
// Camera matrices, sky tint, sun direction and floor height for the final pass.
// settled: snow lying on the ground (0 when weather is not drawn).
void bindSky(LLGLSLShader& shader,F32 settled=0.f);
LLSD snapshot();
bool restore(const LLSD& value);
// How soaked the ground is and how much snow lies on it (0-1); both build
// up while it rains or snows and dry or melt slowly afterwards.
F32 groundWetness();
F32 snowCover();

// The wind on what you wear, for this frame. It follows the weather, or is
// its own when you ask for that in Appearance, Motion.
struct Air
{
    LLVector3 wind;      // metres a second, region axes
    F32 strength=0.f;    // after gusts, 0 to about 1.4
    F32 wet=0.f;         // how rain-soaked you are, 0 to 1
    bool sheltered=false;
};
const Air& air();
// The strength and gusts the wind has now, wherever they come from.
AeloWind::Setting wind();
// Somebody else's wind at this moment, in the open.
LLVector3 blowing(const AeloWind::Setting& wind);
// A look by its name, as in the window ("clear", "rain" or one you saved).
void choose(const std::string& id);
std::string chosen();
struct Look{const char* id;const char* name;const char* icon;};
std::vector<Look> looks(); // the built-in ones

// What the clouds need for this frame (llaeloclouds).
struct Overhead
{
    F32 cover=0.f,storm=0.f;
    F32 east=0.f,north=0.f,churn=0.f; // how far they have drifted, km
    F32 flash=0.f,shape=0.f;          // lightning now, and which bolt it is
    LLVector2 strike;                 // the way to it
    LLVector3 light;                  // towards the sun or moon
    F32 glow=0.f;
    LLColor3 sun,air;
};
const Overhead& overhead();

// The weather window: presets as cards, live sliders, wind dial, ground
// state and your saved looks. Everything stays local to your view.
class Floater final:public LLAeloScrollFloater
{
public:
    explicit Floater(const LLSD& key):LLAeloScrollFloater(key){}
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
    void onMouseCaptureLost() override;
private:
    struct Hit{LLRect rect;std::function<void()> click;std::function<void(S32,S32)> drag;};
    void hit(const LLRect& box,std::function<void()> click);
    void drag(const LLRect& box,std::function<void(S32,S32)> move);
    bool over(const LLRect& box) const;
    void slider(const std::string& label,const char* setting,F32 high,const std::string& value,S32 y,S32 left,S32 right);
    void toggle(const std::string& label,const std::string& detail,const char* setting,S32 y,S32 left,S32 right);
    std::vector<Hit> mHits;
    std::function<void(S32,S32)> mDrag;
    S32 drawMine(S32 y,S32 left,S32 right);
    S32 drawLiving(S32 y,S32 left,S32 right);
    S32 drawReal(S32 y,S32 left,S32 right,const LLRect& body);
    S32 segments(const std::vector<std::string>& names,S32 chosen,S32 y,S32 left,S32 right,std::function<void(S32)> pick);
    LLLineEditor* mName=nullptr;
    LLLineEditor* mCity=nullptr;
    std::string mPendingDelete;
    S32 mMouseX=-1,mMouseY=-1,mScroll=0,mMaxScroll=0;
};
}
