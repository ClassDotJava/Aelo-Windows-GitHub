// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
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

// The weather window: presets as cards, live sliders, wind dial, ground
// state and your saved looks. Everything stays local to your view.
class Floater final:public LLFloater
{
public:
    explicit Floater(const LLSD& key):LLFloater(key){}
    bool postBuild() override;
    void draw() override;
    bool handleMouseDown(S32 x,S32 y,MASK mask) override;
    bool handleMouseUp(S32 x,S32 y,MASK mask) override;
    bool handleHover(S32 x,S32 y,MASK mask) override;
    bool handleScrollWheel(S32 x,S32 y,S32 clicks) override;
private:
    struct Hit{LLRect rect;std::function<void()> click;std::function<void(S32,S32)> drag;};
    void hit(const LLRect& box,std::function<void()> click);
    void drag(const LLRect& box,std::function<void(S32,S32)> move);
    bool over(const LLRect& box) const;
    void slider(const std::string& label,const char* setting,F32 high,const std::string& value,S32 y,S32 left,S32 right);
    void toggle(const std::string& label,const std::string& detail,const char* setting,S32 y,S32 left,S32 right);
    std::vector<Hit> mHits;
    std::function<void(S32,S32)> mDrag;
    LLLineEditor* mName=nullptr;
    std::string mPendingDelete;
    S32 mMouseX=-1,mMouseY=-1,mScroll=0,mMaxScroll=0;
};
}
