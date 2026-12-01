/** Shared UI transition compositing. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloappearance.h"
#include "llaelooriginmotion.h"
#include "llaelouiblend.h"
#include "llglslshader.h"
#include "lllocalcliprect.h"
#include "llrendertarget.h"

namespace AeloMotionRender
{
using namespace AeloOriginMotion;

struct Frame
{
    LLRenderTarget target;
    LLHandle<LLView> view;
    LLRect rect;
    S32 width = 0, height = 0;
    F32 scaleX = 0.f, scaleY = 0.f;
    F64 captured = -1.;
};

inline std::array<Frame, 4> frames;
inline F64 lastCapture = -1.;

inline void release()
{
    for (auto& frame : frames)
    {
        frame.target.release();
        frame.view.markDead();
        frame.captured = -1.;
    }
    lastCapture = -1.;
}

template<class Draw>
const Frame* snapshot(LLView& view, const LLRect& rect, F64 freshSince, Draw&& draw, bool boundedOverview = false)
{
    if (AeloUIBlend::capturing || rect.isEmpty() || (adaptive && !boundedOverview)) return nullptr;
    const auto& scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const S32 left = llfloor(static_cast<F32>(rect.mLeft) * sx);
    const S32 bottom = llfloor(static_cast<F32>(rect.mBottom) * sy);
    const S32 width = llceil(static_cast<F32>(rect.mRight) * sx) - left;
    const S32 height = llceil(static_cast<F32>(rect.mTop) * sy) - bottom;
    if (width <= 0 || height <= 0 || width > 2048 || height > 2048 || width * height > 1572864) return nullptr;

    const F64 now = LLFrameTimer::getElapsedSeconds();
    Frame* slot = &frames.front();
    for (auto& item : frames)
    {
        if (item.view.get() == &view)
        {
            if (item.captured >= freshSince && item.rect == rect && item.scaleX == sx && item.scaleY == sy &&
                item.target.isComplete()) return &item;
            slot = &item;
            break;
        }
        if (item.captured < slot->captured) slot = &item;
    }
    if (now == lastCapture) return nullptr;
    lastCapture = now;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    const auto tile = [](S32 value) { return U32((value + 63) / 64 * 64); };
    const U32 spaceX = tile(width), spaceY = tile(height);

    gGL.flush();
    if (!slot->target.isComplete() || slot->target.getWidth() != spaceX || slot->target.getHeight() != spaceY)
    {
        slot->view.markDead();
        if (!slot->target.allocate(spaceX, spaceY, GL_RGBA8)) return nullptr;
    }
    const auto oldTransform = AeloAppearance::windowTransform;
    const auto oldDirty = LLView::sDirtyRect;
    const bool oldDirtyBit = LLView::sIsRectDirty;
    auto* shader = LLGLSLShader::sCurBoundShaderPtr;
    GLboolean colorMask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
    GLint scissorBox[4];
    glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
    slot->target.bindTarget();
    gGL.setColorMask(true, true);
    {
        LLGLDisable scissor(GL_SCISSOR_TEST);
        constexpr GLfloat transparent[4]{};
        glClearBufferfv(GL_COLOR, 0, transparent);
    }
    gGL.matrixMode(LLRender::MM_PROJECTION);
    gGL.pushMatrix();
    gGL.loadIdentity();
    gGL.ortho(F32(left), F32(left) + F32(spaceX), F32(bottom), F32(bottom) + F32(spaceY), -1.f, 1.f);
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.pushMatrix();
    gGL.loadIdentity();
    AeloAppearance::windowTransform = {};
    AeloAppearance::captureOffsetX = left;
    AeloAppearance::captureOffsetY = bottom;
    AeloUIBlend::capturing = true;
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    LLView::sDirtyRect = rect;
    {
        LLScreenClipRect clip(rect);
        draw();
    }
    gGL.flush();
    AeloUIBlend::capturing = false;
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    AeloAppearance::windowTransform = oldTransform;
    AeloAppearance::captureOffsetX = 0;
    AeloAppearance::captureOffsetY = 0;
    LLView::sDirtyRect = oldDirty;
    LLView::sIsRectDirty = oldDirtyBit;
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_PROJECTION);
    gGL.popMatrix();
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    slot->target.flush();
    glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    gGL.setColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
    if (shader && shader != LLGLSLShader::sCurBoundShaderPtr) shader->bind();
    slot->view = view.getHandle();
    slot->rect = rect;
    slot->width = width;
    slot->height = height;
    slot->scaleX = sx;
    slot->scaleY = sy;
    slot->captured = now;
    return slot;
}

inline void composite(const Frame& frame, const Pose& pose, F32 elapsed = 1.f, F32 stagger = 0.f)
{
    const auto origin = gGL.getUITranslation();
    const F32 left = F32(frame.rect.mLeft), bottom = F32(frame.rect.mBottom);
    const F32 width = F32(frame.rect.getWidth()), height = F32(frame.rect.getHeight());
    const F32 center = left + width * .5f;
    const F32 alpha = pose.alpha * LLViewDrawContext::getCurrentContext().mAlpha;
    if (alpha <= 0.f) return;
    const F32 pixelX = 1.f / F32(frame.target.getWidth()), pixelY = 1.f / F32(frame.target.getHeight());
    const F32 u0 = .5f * pixelX, u1 = (F32(frame.width) - .5f) * pixelX;
    auto* unit = gGL.getTexUnit(0);
    unit->bindManual(LLTexUnit::TT_TEXTURE, frame.target.getTexture());
    unit->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
    unit->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    const S32 strips = pose.pinch == 0.f && stagger == 0.f ? 1 : 24;
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i <= strips; ++i)
    {
        const F32 v = F32(i) / F32(strips);
        const F32 delay = stagger * (1.f - v) * 4.f;
        const F32 rowAlpha = alpha * (stagger == 0.f ? 1.f : llclamp((elapsed - delay) / .08f, 0.f, 1.f));
        gGL.color4f(rowAlpha, rowAlpha, rowAlpha, rowAlpha);
        const F32 y = pose.scaleY * (bottom + height * v) + pose.y - origin.mV[VY];
        const F32 textureY = (.5f + v * F32(frame.height - 1)) * pixelY;
        gGL.texCoord2f(u0, textureY);
        gGL.vertex2f(pose.xAt(left, center, v) - origin.mV[VX], y);
        gGL.texCoord2f(u1, textureY);
        gGL.vertex2f(pose.xAt(left + width, center, v) - origin.mV[VX], y);
    }
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    unit->unbind(LLTexUnit::TT_TEXTURE);
}

// Overview copies at most the shared service's single capture each frame into
// density-sized card textures. It never redraws all windows on entry. The cache
// is constructed only while the Overview is open and owns no media readback.
class CardCache
{
public:
    static constexpr U64 byteLimit=32u*1024u*1024u;
    std::array<Frame,12> cards;
    const Frame* find(LLView& view)const{for(const auto& frame:cards)if(frame.view.get()==&view&&frame.target.isComplete())return &frame;return nullptr;}
    void clear(){for(auto& frame:cards){
        for(auto& shared:frames)if(shared.view==frame.view&&shared.captured==frame.captured){shared.target.release();shared.view.markDead();shared.captured=-1.;}
        frame.target.release();frame.view.markDead();frame.captured=-1.;
    }}
    U64 bytes()const{U64 count=0;for(const auto& f:cards)if(f.target.isComplete())count+=U64(f.target.getWidth())*f.target.getHeight()*4u;
        for(const auto& f:frames)if(f.target.isComplete())count+=U64(f.target.getWidth())*f.target.getHeight()*4u;return count;}
    template<class Draw> const Frame* refresh(LLView& view,const LLRect& rect,S32 displayWidth,S32 displayHeight,F64 freshSince,Draw&& draw)
    {
        if(const auto* cached=find(view);cached&&cached->captured>=freshSince&&cached->rect==rect)return cached;
        const auto& uiScale=LLUI::getScaleFactor();
        const S32 sw=llceil(rect.mRight*uiScale.mV[VX])-llfloor(rect.mLeft*uiScale.mV[VX]);
        const S32 sh=llceil(rect.mTop*uiScale.mV[VY])-llfloor(rect.mBottom*uiScale.mV[VY]);
        if(sw<=0||sh<=0||sw>2048||sh>2048||sw*sh>1572864)return find(view);
        const U64 reserve=U64((sw+63)/64*64)*U64((sh+63)/64*64)*4u;
        // Reserve the source readback as well as the density copy. Enforce the
        // quota before allocation, including the shared service's four slots.
        while(bytes()+reserve>byteLimit){
            Frame* victim=nullptr;for(auto& f:cards)if(f.target.isComplete()&&(!victim||f.captured<victim->captured))victim=&f;
            if(!victim)return find(view);victim->target.release();victim->view.markDead();victim->captured=-1.;
        }
        const auto* source=snapshot(view,rect,freshSince,std::forward<Draw>(draw),true);
        if(!source)return find(view);
        const F32 ratio=llmin(1.f,llmin(F32(llclamp(displayWidth,64,1024))/F32(source->width),F32(llclamp(displayHeight,64,576))/F32(source->height)));
        const S32 width=llmax(1,ll_round(source->width*ratio)),height=llmax(1,ll_round(source->height*ratio));
        const U32 tx=U32((width+63)/64*64),ty=U32((height+63)/64*64);const U64 required=U64(tx)*ty*4u;
        Frame* slot=&cards.front();for(auto& frame:cards){if(frame.view.get()==&view){slot=&frame;break;}if(frame.captured<slot->captured)slot=&frame;}
        const U64 old=slot->target.isComplete()?U64(slot->target.getWidth())*slot->target.getHeight()*4u:0u;
        while(bytes()-old+required>byteLimit){
            Frame* victim=nullptr;for(auto& f:cards)if(&f!=slot&&f.target.isComplete()&&(!victim||f.captured<victim->captured))victim=&f;
            if(!victim)return find(view);victim->target.release();victim->view.markDead();victim->captured=-1.;
        }
        gGL.flush();
        if(!slot->target.isComplete()||slot->target.getWidth()!=tx||slot->target.getHeight()!=ty){
            slot->view.markDead();if(!slot->target.allocate(tx,ty,GL_RGBA8))return nullptr;
        }
        GLboolean mask[4];glGetBooleanv(GL_COLOR_WRITEMASK,mask);
        slot->target.bindTarget();gGL.setColorMask(true,true);
        {
            LLGLDisable scissor(GL_SCISSOR_TEST);LLGLDisable depth(GL_DEPTH_TEST);
            constexpr GLfloat transparent[4]{};glClearBufferfv(GL_COLOR,0,transparent);
            gGL.matrixMode(LLRender::MM_PROJECTION);gGL.pushMatrix();gGL.loadIdentity();gGL.ortho(0.f,F32(tx),0.f,F32(ty),-1.f,1.f);
            gGL.matrixMode(LLRender::MM_MODELVIEW);gGL.pushMatrix();gGL.loadIdentity();
            gGL.getTexUnit(0)->bindManual(LLTexUnit::TT_TEXTURE,source->target.getTexture());
            gGL.blendFunc(LLRender::BF_ONE,LLRender::BF_ZERO);gGL.color4f(1.f,1.f,1.f,1.f);
            const F32 u=F32(source->width)/F32(source->target.getWidth()),v=F32(source->height)/F32(source->target.getHeight());
            gGL.begin(LLRender::TRIANGLE_STRIP);
            gGL.texCoord2f(0.f,0.f);gGL.vertex2f(0.f,0.f);gGL.texCoord2f(u,0.f);gGL.vertex2f(F32(width),0.f);
            gGL.texCoord2f(0.f,v);gGL.vertex2f(0.f,F32(height));gGL.texCoord2f(u,v);gGL.vertex2f(F32(width),F32(height));gGL.end();
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);gGL.setSceneBlendType(LLRender::BT_ALPHA);
            gGL.popMatrix();gGL.matrixMode(LLRender::MM_PROJECTION);gGL.popMatrix();gGL.matrixMode(LLRender::MM_MODELVIEW);
        }
        gGL.flush();slot->target.flush();gGL.setColorMask(mask[0],mask[1],mask[2],mask[3]);
        slot->view=view.getHandle();slot->rect=rect;slot->width=width;slot->height=height;slot->scaleX=source->scaleX;slot->scaleY=source->scaleY;slot->captured=source->captured;
        return slot;
    }
};

template<class Draw>
void live(const Pose& pose, Draw&& draw)
{
    const auto& scale = LLUI::getScaleFactor();
    const auto prior = AeloAppearance::windowTransform;
    const bool priorDraw = drawing;
    const bool priorBlur = AeloAppearance::skipMotionBlur;
    drawing = true;
    AeloAppearance::skipMotionBlur = priorBlur || adaptive;
    AeloAppearance::windowTransform = {pose.scaleX, pose.x, pose.y, pose.scaleY};
    LLViewDrawContext fade(pose.alpha);
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.pushMatrix();
    gGL.translatef(pose.x * scale.mV[VX], pose.y * scale.mV[VY], 0.f);
    gGL.scalef(pose.scaleX, pose.scaleY, 1.f);
    draw();
    gGL.matrixMode(LLRender::MM_MODELVIEW);
    gGL.popMatrix();
    AeloAppearance::windowTransform = prior;
    AeloAppearance::skipMotionBlur = priorBlur;
    drawing = priorDraw;
}

enum class Role { Popup, Tab };

struct Surface
{
    LLHandle<LLView> view;
    Anchor anchor;
    LLRect exitRect;
    Role role = Role::Popup;
    Settings recipe;
    F64 start = 0.;
    float from = 0.f, to = 1.f, seconds = 0.f;
    S32 direction = 0, otherHeight = 0;
    bool vertical = false;
    bool opacityOnly = false;
    Pose visual;

    F32 sample(F64 now) const { return seconds > 0.f ? progress(from, to, F32((now - start) / seconds), recipe) : to; }
};

inline std::array<Surface, 20> surfaces;
inline unsigned activeSurfaces = 0;

inline Surface* find(const LLView* view)
{
    for (auto& surface : surfaces) if (surface.view.get() == view) return &surface;
    return nullptr;
}

inline void advance()
{
    if (!activeSurfaces) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    unsigned playing = 0;
    for (auto& surface : surfaces)
    {
        if (surface.seconds <= 0.f) continue;
        if (surface.view.isDead() || now - surface.start >= surface.seconds || !available())
        {
            surface.seconds = 0.f;
            surface.visual = {};
        }
        else ++playing;
    }
    activeSurfaces = playing;
}

inline Surface& track(LLView& view, Role role)
{
    if (auto* current = find(&view); current && current->role == role) return *current;
    auto* replacement = &surfaces.front();
    for (auto& slot : surfaces)
    {
        if (slot.view.isDead()) { replacement = &slot; break; }
        if (slot.start < replacement->start) replacement = &slot;
    }
    *replacement = {};
    replacement->view = view.getHandle();
    replacement->role = role;
    return *replacement;
}

inline void retarget(LLView& view, Surface& surface, float to, float seconds, float from)
{
    const auto now = LLFrameTimer::getElapsedSeconds();
    surface.from = from;
    surface.to = to;
    surface.start = now;
    surface.seconds = seconds;
    surface.visual = {};
    if (seconds > 0.f)
    {
        ++activeSurfaces;
        view.dirtyRect();
    }
}

inline void open(LLView& view, LLView* source = nullptr, const LLRect& explicitOrigin = {}, bool opacityOnly = false)
{
    if (!available() || !view.getParent() || !view.getParent()->isInVisibleChain()) return;
    auto& surface = track(view, Role::Popup);
    const auto now = LLFrameTimer::getElapsedSeconds();
    const auto prev = surface.seconds > 0.f ? surface.sample(now) : 0.f;
    surface.recipe = configuredSettings(AeloAppearance::tokens.reduceMotion);
    surface.opacityOnly = opacityOnly;
    if (opacityOnly)
    {
        if (userReducedMotion() || systemMotionLimited(AeloAppearance::tokens.reduceMotion))
        {
            surface.seconds = 0.f;
            return;
        }
        surface.recipe.style = AeloOriginMotion::Style::Fade;
        surface.recipe.open = .19f;
        surface.recipe.stagger = 0.f;
        surface.recipe.overshoot = 0.f;
        surface.recipe.shadow = false;
    }
    if (source && source->isInVisibleChain()) surface.anchor = {source->calcScreenRect(), source->getHandle()};
    else if (!explicitOrigin.isEmpty()) surface.anchor = {explicitOrigin, {}};
    else if (const auto* root = LLUI::getInstance()->getRootView())
        surface.anchor = resolve({}, {}, root->calcScreenRect());
    if (surface.seconds > 0.f && surface.to == 1.f) return;
    retarget(view, surface, 1.f, llmin(surface.recipe.open, .24f), prev);
}

inline void close(LLView& view)
{
    auto* surface = find(&view);
    if (surface && surface->opacityOnly)
    {
        surface->seconds = 0.f;
        view.dirtyRect();
        return;
    }
    if (!available() || !surface || surface->role != Role::Popup || surface->to == 0.f) return;
    surface->exitRect = view.calcScreenRect();
    const float current = surface->sample(LLFrameTimer::getElapsedSeconds());
    retarget(view, *surface, 0.f, llmin(surface->recipe.close, .18f), current);
}

inline void tabs(LLView& oldPanel, LLView& newPanel, S32 direction, bool vertical)
{
    if (!available() || &newPanel == &oldPanel || !oldPanel.isInVisibleChain()) return;
    const Settings recipe = configuredSettings(AeloAppearance::tokens.reduceMotion);
    auto& leave = track(oldPanel, Role::Tab);
    auto& arrive = track(newPanel, Role::Tab);
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const float leaveFrom = leave.seconds > 0.f ? leave.sample(now) : 1.f;
    const float arriveFrom = arrive.seconds > 0.f ? arrive.sample(now) : 0.f;
    const float duration = llmin(recipe.open, .16f);
    leave.recipe = arrive.recipe = recipe;
    leave.exitRect = oldPanel.calcScreenRect();
    leave.direction = -direction;
    arrive.direction = direction;
    leave.otherHeight = newPanel.getRect().getHeight();
    arrive.otherHeight = oldPanel.getRect().getHeight();
    leave.vertical = arrive.vertical = vertical;
    retarget(oldPanel, leave, 0.f, duration, leaveFrom);
    retarget(newPanel, arrive, 1.f, duration, arriveFrom);
}

inline Surface* animation(const LLView* view)
{
    if (!activeSurfaces || AeloUIBlend::capturing || drawing) return nullptr;
    auto* surface = find(view);
    return surface && surface->seconds > 0.f ? surface : nullptr;
}

inline bool pointer(const LLView* view, S32& x, S32& y)
{
    if (auto* surface = animation(view))
    {
        if (surface->to == 0.f) return false;
        if (surface->opacityOnly) return true;
        if (surface->visual.alpha <= 0.f) return false;
        const auto& pose = surface->visual;
        const LLRect box = view->calcScreenRect();
        const F32 localY = (F32(y) - pose.y) / pose.scaleY;
        const F32 v = llclamp((localY - F32(box.mBottom)) / F32(llmax(1, box.getHeight())), 0.f, 1.f);
        x = llfloor(pose.xFrom(F32(x), F32(box.mLeft) + F32(box.getWidth()) * .5f, v));
        y = llfloor(localY);
    }
    return true;
}

template<class Draw>
void surface(LLView& child, Surface& state, Draw&& draw)
{
    const bool closing = state.to == 0.f;
    const LLRect bounds = closing ? state.exitRect : child.calcScreenRect();
    const F32 p = llclamp(state.sample(LLFrameTimer::getElapsedSeconds()), 0.f, 1.f + state.recipe.overshoot);
    Pose transform;
    if (state.role == Role::Popup) transform = pose(bounds, state.anchor.bounds(), p, state.recipe.style);
    else
    {
        const F32 phase = 1.f - llmin(p, 1.f);
        transform.alpha = llmin(p, 1.f);
        if (state.recipe.style != AeloOriginMotion::Style::Fade)
        {
            const F32 shift = F32(state.direction) * phase * 12.f;
            if (state.vertical) transform.y = shift;
            else transform.x = shift;
            const F32 ratio = F32(llmax(1, state.otherHeight)) / F32(llmax(1, bounds.getHeight()));
            transform.scaleY = 1.f + (llclamp(ratio, .75f, 1.25f) - 1.f) * phase;
            transform.y += (1.f - transform.scaleY) * F32(bounds.mTop);
        }
    }
    const F64 elapsed = LLFrameTimer::getElapsedSeconds() - state.start;
    const F64 refresh = state.start + .12 * std::floor(elapsed / .12);
    const F64 freshSince = closing ? state.start : llmax(refresh, lastInteraction);
    const auto* frame = snapshot(child, bounds, freshSince, draw);
    const LLScreenClipRect clip(child.getParent() ? child.getParent()->calcScreenRect() : bounds,
        state.role == Role::Tab);
    if (frame) composite(*frame, transform, F32(elapsed), closing ? 0.f : state.recipe.stagger);
    else
    {
        transform.pinch = transform.bend = 0.f;
        live(transform, draw);
    }
    state.visual = transform;
    child.dirtyRect();
}
}
