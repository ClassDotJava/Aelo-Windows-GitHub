/** Shared UI transition compositing. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloappearance.h"
#include "llaelooriginmotion.h"
#include "llaelouiblend.h"
#include "llaelovoidshare.h"
#include "llaeloparadoxshare.h"
#include "llglslshader.h"
#include "lllocalcliprect.h"
#include "llrendertarget.h"

#include <functional>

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

// Draws a view into a picture of its own. The picture is complete and correctly
// see-through, so it can fade as one piece.
template<class Draw>
bool capture(Frame& slot, LLView& view, const LLRect& rect, S32 longest, S32 most, bool grow, Draw&& draw)
{
    if (AeloUIBlend::capturing || rect.isEmpty()) return false;
    const auto& scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const S32 left = llfloor(static_cast<F32>(rect.mLeft) * sx);
    const S32 bottom = llfloor(static_cast<F32>(rect.mBottom) * sy);
    const S32 width = llceil(static_cast<F32>(rect.mRight) * sx) - left;
    const S32 height = llceil(static_cast<F32>(rect.mTop) * sy) - bottom;
    if (width <= 0 || height <= 0 || width > longest || height > longest || width * height > most) return false;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    const auto tile = [](S32 value) { return U32((value + 63) / 64 * 64); };
    U32 spaceX = tile(width), spaceY = tile(height);

    gGL.flush();
    if (grow && slot.target.isComplete())
    {
        spaceX = llmax(spaceX, U32(slot.target.getWidth()));
        spaceY = llmax(spaceY, U32(slot.target.getHeight()));
    }
    if (!slot.target.isComplete() || slot.target.getWidth() != spaceX || slot.target.getHeight() != spaceY)
    {
        slot.view.markDead();
        if (!slot.target.allocate(spaceX, spaceY, GL_RGBA8)) return false;
    }
    const auto oldTransform = AeloAppearance::windowTransform;
    const auto oldDirty = LLView::sDirtyRect;
    const bool oldDirtyBit = LLView::sIsRectDirty;
    auto* shader = LLGLSLShader::sCurBoundShaderPtr;
    GLboolean colorMask[4];
    glGetBooleanv(GL_COLOR_WRITEMASK, colorMask);
    GLint scissorBox[4];
    glGetIntegerv(GL_SCISSOR_BOX, scissorBox);
    slot.target.bindTarget();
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
    slot.target.flush();
    glScissor(scissorBox[0], scissorBox[1], scissorBox[2], scissorBox[3]);
    gGL.setColorMask(colorMask[0], colorMask[1], colorMask[2], colorMask[3]);
    if (shader && shader != LLGLSLShader::sCurBoundShaderPtr) shader->bind();
    slot.view = view.getHandle();
    slot.rect = rect;
    slot.width = width;
    slot.height = height;
    slot.scaleX = sx;
    slot.scaleY = sy;
    slot.captured = LLFrameTimer::getElapsedSeconds();
    return true;
}

// A kept picture, taken at most once a frame. Only the Overview's cards use it.
template<class Draw>
const Frame* snapshot(LLView& view, const LLRect& rect, F64 freshSince, Draw&& draw)
{
    const auto& scale = LLUI::getScaleFactor();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    Frame* slot = &frames.front();
    for (auto& item : frames)
    {
        if (item.view.get() == &view)
        {
            if (item.captured >= freshSince && item.rect == rect && item.scaleX == scale.mV[VX] &&
                item.scaleY == scale.mV[VY] && item.target.isComplete()) return &item;
            slot = &item;
            break;
        }
        if (item.captured < slot->captured) slot = &item;
    }
    if (now == lastCapture) return nullptr;
    if (!capture(*slot, view, rect, 2048, 1572864, false, std::forward<Draw>(draw))) return nullptr;
    lastCapture = now;
    return slot;
}

// Ghostlight only. The live window is already closed. Break its existing
// premultiplied picture into flakes in one batch, with no extra frame capture.
inline void dissolvePicture(const Frame& frame, const Pose& pose, F32 t)
{
    const auto origin = gGL.getUITranslation();
    const F32 left = F32(frame.rect.mLeft), bottom = F32(frame.rect.mBottom);
    const F32 width = F32(frame.rect.getWidth()), height = F32(frame.rect.getHeight());
    const F32 pixelX = 1.f / F32(frame.target.getWidth()), pixelY = 1.f / F32(frame.target.getHeight());
    const F32 alpha = std::sqrt(llclamp(pose.alpha, 0.f, 1.f)) * LLViewDrawContext::getCurrentContext().mAlpha;
    constexpr S32 cols = 16, rows = 10;
    gGL.begin(LLRender::TRIANGLES);
    for (S32 j = 0; j < rows; ++j)
    {
        for (S32 i = 0; i < cols; ++i)
        {
            const F32 seed = F32((i * 31 + j * 43 + i * j * 11) % 73) / 72.f;
            const F32 lift = AeloWindowMotion::smooth((t - .29f * seed - .21f * F32(j) / rows) * 2.f);
            if (lift >= 1.f) continue;
            const F32 a = alpha * (1.f - lift);
            gGL.color4f(a, a, a, a);
            const auto vertex = [&](F32 u, F32 v)
            {
                const F32 s = (F32(i) + .5f + (u - .5f) * (1.f - lift)) / cols;
                const F32 r = (F32(j) + .5f + (v - .5f) * (1.f - lift)) / rows;
                const F32 x = pose.xAt(left + s * width, left + .5f * width, r);
                const F32 y = pose.scaleY * (bottom + r * height) + pose.y;
                gGL.texCoord2f((.5f + s * F32(frame.width - 1)) * pixelX,
                               (.5f + r * F32(frame.height - 1)) * pixelY);
                gGL.vertex2f(x + (seed - .5f) * 40.f * lift - origin.mV[VX],
                             y + (14.f + seed * 42.f) * lift - origin.mV[VY]);
            };
            vertex(0,0); vertex(1,0); vertex(1,1);
            vertex(0,0); vertex(1,1); vertex(0,1);
        }
    }
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

// Void only. A window is a hole in the glass: it breaks open from its middle and
// heals from its rim, splinter by splinter. When the black hole is feeding, the
// splinters go round it and down instead. gone: 0 whole, 1 nothing left.
inline void shatter(const Frame& frame, F32 gone, bool hole)
{
    namespace Lent = AeloVoidShare;
    const F32 left = F32(frame.rect.mLeft), bottom = F32(frame.rect.mBottom);
    const F32 width = F32(frame.rect.getWidth()), height = F32(frame.rect.getHeight());
    const F32 fade = LLViewDrawContext::getCurrentContext().mAlpha;
    if (gone >= 1.f || fade <= 0.f || width < 1.f || height < 1.f) return;
    gone = llmax(gone, 0.f);
    const S32 cols = llclamp(S32(width / 66.f), 3, 13), rows = llclamp(S32(height / 58.f), 3, 10);
    const F32 pixelX = 1.f / F32(frame.target.getWidth()), pixelY = 1.f / F32(frame.target.getHeight());
    const auto roll = [](S32 i, S32 k) { const F32 v = std::sin(F32(i) * 12.9898f + F32(k) * 78.233f) * 43758.547f; return v - std::floor(v); };
    struct Point { F32 x, y; };
    // Corners of the pieces, in parts of the picture. Those on the border stay on it.
    const auto corner = [&](S32 i, S32 j)
    {
        const S32 n = i * 31 + j * 17;
        return Point{(F32(i) + (i > 0 && i < cols ? (roll(n, 1) - .5f) * .72f : 0.f)) / F32(cols),
                     (F32(j) + (j > 0 && j < rows ? (roll(n, 2) - .5f) * .72f : 0.f)) / F32(rows)};
    };
    F32 reach = 1.f;
    for (const F32 u : {0.f, 1.f}) for (const F32 v : {0.f, 1.f})
        reach = llmax(reach, std::hypot(left + u * width - Lent::holeX, bottom + v * height - Lent::holeY));
    const auto origin = gGL.getUITranslation();
    struct Piece { std::array<Point, 3> from, to; F32 alpha, light; };
    std::array<Piece, 13 * 10 * 2> pieces;
    S32 count = 0;
    for (S32 j = 0; j < rows; ++j) for (S32 i = 0; i < cols; ++i)
    {
        const Point a = corner(i, j), b = corner(i + 1, j), c = corner(i + 1, j + 1), d = corner(i, j + 1);
        const bool other = roll(i * 7 + j * 29, 3) > .5f;
        for (S32 half = 0; half < 2; ++half)
        {
            Piece& p = pieces[count];
            if (other) p.from = half ? std::array<Point, 3>{b, c, d} : std::array<Point, 3>{a, b, d};
            else p.from = half ? std::array<Point, 3>{a, c, d} : std::array<Point, 3>{a, b, c};
            const S32 n = i * 13 + j * 57 + half * 5;
            const F32 seed = roll(n, 4);
            const F32 u = (p.from[0].x + p.from[1].x + p.from[2].x) / 3.f, v = (p.from[0].y + p.from[1].y + p.from[2].y) / 3.f;
            F32 x = left + u * width, y = bottom + v * height, q, size, turn;
            const F32 homeX = x, homeY = y;
            if (hole)
            {
                const F32 dx = x - Lent::holeX, dy = y - Lent::holeY, r = std::hypot(dx, dy);
                q = AeloWindowMotion::smooth((gone - .46f * r / reach - .10f * seed) / .44f);
                turn = 3.f * q * q;
                const F32 way = std::atan2(dy, dx) + turn, now = r * std::pow(1.f - q, 1.2f);
                x = Lent::holeX + now * std::cos(way);
                y = Lent::holeY + now * std::sin(way);
                turn += (seed - .5f) * 3.f * q;
                size = 1.f - .94f * q;
                p.alpha = llmin(1.f, (1.f - q) * 7.f);
            }
            else
            {
                const F32 dx = 2.f * u - 1.f, dy = 2.f * v - 1.f, far_ = llmin(1.f, std::hypot(dx, dy) * .75f);
                q = AeloWindowMotion::smooth((gone - .50f * (1.f - far_) - .12f * seed) / .38f);
                turn = (seed - .5f) * 1.5f * q;
                x += dx * (12.f + 30.f * seed) * q;
                y += dy * (12.f + 30.f * seed) * q;
                size = 1.f - q;
                p.alpha = 1.f - q * q * q;
            }
            if (q >= .999f) continue;
            const F32 co = std::cos(turn) * size, si = std::sin(turn) * size;
            for (S32 k = 0; k < 3; ++k)
            {
                const F32 px = left + p.from[k].x * width - homeX, py = bottom + p.from[k].y * height - homeY;
                p.to[k] = {x + px * co - py * si - origin.mV[VX], y + px * si + py * co - origin.mV[VY]};
            }
            p.light = q > .004f ? std::sin(F_PI * std::sqrt(q)) : 0.f;
            ++count;
        }
    }
    auto* unit = gGL.getTexUnit(0);
    unit->bindManual(LLTexUnit::TT_TEXTURE, frame.target.getTexture());
    unit->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
    unit->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < count; ++i)
    {
        const Piece& p = pieces[i];
        const F32 a = p.alpha * fade;
        gGL.color4f(a, a, a, a);
        for (S32 k = 0; k < 3; ++k)
        {
            gGL.texCoord2f((.5f + p.from[k].x * F32(frame.width - 1)) * pixelX, (.5f + p.from[k].y * F32(frame.height - 1)) * pixelY);
            gGL.vertex2f(p.to[k].x, p.to[k].y);
        }
    }
    gGL.end();
    unit->unbind(LLTexUnit::TT_TEXTURE);
    // Their broken edges catch the light while they are loose.
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < count; ++i)
    {
        const Piece& p = pieces[i];
        if (p.light < .02f) continue;
        const F32 a = .85f * p.light * p.alpha * fade;
        for (S32 k = 0; k < 3; ++k)
        {
            const Point &m = p.to[k], &n = p.to[(k + 1) % 3];
            const F32 dx = n.x - m.x, dy = n.y - m.y, length = llmax(.01f, std::hypot(dx, dy)), nx = -dy / length * .7f, ny = dx / length * .7f;
            const F32 lit = k == 0 ? a : .45f * a;
            gGL.color4f(.93f * lit, .87f * lit, lit, lit);
            gGL.vertex2f(m.x + nx, m.y + ny); gGL.vertex2f(m.x - nx, m.y - ny); gGL.vertex2f(n.x - nx, n.y - ny);
            gGL.vertex2f(m.x + nx, m.y + ny); gGL.vertex2f(n.x - nx, n.y - ny); gGL.vertex2f(n.x + nx, n.y + ny);
        }
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
}

// Paradox only. A window is a slit torn into the picture: it opens from a thin line
// and closes to one, and what lies on it shows as far as it is open. When the hand
// of the clock has gone through it, its halves slide off each other and close.
// after: seconds since it was cut, or less than nothing.
inline bool torn(const Frame& frame, const LLRect& window, F32 open, F32 after, const AeloParadoxShare::Chord& chord)
{
    namespace Lent = AeloParadoxShare;
    const F32 fade = LLViewDrawContext::getCurrentContext().mAlpha;
    if (!Lent::on() || window.isEmpty()) return false;
    const bool halves = after >= 0.f;
    if (halves) open = 1.f - Lent::step(after, .42f, 1.f);
    if (open <= .004f || fade <= 0.f) return true;
    const F32 left = F32(frame.rect.mLeft), bottom = F32(frame.rect.mBottom);
    const F32 pixelX = 1.f / F32(frame.target.getWidth()), pixelY = 1.f / F32(frame.target.getHeight());
    const F32 e = 1.f - std::exp(-6.f * llmax(0.f, after));
    const F32 halfX = .5f * F32(window.getWidth()) * Lent::across(open), halfY = .5f * F32(window.getHeight()) * Lent::along(open);
    const F32 cx = window.mLeft + .5f * window.getWidth(), cy = window.mBottom + .5f * window.getHeight();
    const F32 seen = (halves ? llmin(1.f, 4.f * open) : Lent::step(open, .42f, .95f)) * fade;
    const auto origin = gGL.getUITranslation();
    for (S32 half = 0; half < (halves ? 2 : 1); ++half)
    {
        const F32 side = half ? -1.f : 1.f;
        Lent::Slit o;
        o.left = F32(window.mLeft); o.bottom = F32(window.mBottom);
        o.width = F32(window.getWidth()); o.height = F32(window.getHeight());
        if (AeloAppearance::tokens.increaseContrast) o.world = 0.f;
        o.open = open; o.alpha = fade; o.seed = Lent::numberOf(window.getWidth(), window.getHeight());
        if (halves)
        {
            const F32 away = side * (5.f + 30.f * e + 60.f * after * after), along = side * 46.f * e;
            o.nx = chord.nx; o.ny = chord.ny; o.d = chord.d; o.side = side;
            o.shiftX = chord.nx * away + chord.ny * along;
            o.shiftY = chord.ny * away - chord.nx * along - 60.f * after * after;
            o.kick = llmax(0.f, .5f - after) * 1.2f;
        }
        else o.strands = Lent::step(open, .55f, 1.f);
        if (!Lent::slit(o)) return false;
        if (seen <= .003f) continue;
        // What lies on it, as far as it is open, on this side of the cut.
        struct Point { F32 x, y; };
        std::array<Point, 8> shape{Point{cx - halfX, cy - halfY}, {cx + halfX, cy - halfY}, {cx + halfX, cy + halfY}, {cx - halfX, cy + halfY}};
        S32 count = 4;
        if (halves)
        {
            const auto depth = [&](const Point& p) { return side * (p.x * chord.nx + p.y * chord.ny - chord.d) - 6.f; };
            std::array<Point, 8> kept{};
            S32 n = 0;
            for (S32 i = 0; i < count; ++i)
            {
                const Point &a = shape[i], &b = shape[(i + 1) % count];
                const F32 p = depth(a), q = depth(b);
                if (p >= 0.f) kept[n++] = a;
                if ((p >= 0.f) != (q >= 0.f)) { const F32 k = p / (p - q); kept[n++] = {a.x + (b.x - a.x) * k, a.y + (b.y - a.y) * k}; }
            }
            shape = kept; count = n;
        }
        if (count < 3) continue;
        auto* unit = gGL.getTexUnit(0);
        unit->bindManual(LLTexUnit::TT_TEXTURE, frame.target.getTexture());
        unit->setTextureFilteringOption(LLTexUnit::TFO_BILINEAR);
        unit->setTextureAddressMode(LLTexUnit::TAM_CLAMP);
        gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_ALPHA);
        gGL.begin(LLRender::TRIANGLES);
        gGL.color4f(seen, seen, seen, seen);
        for (S32 i = 1; i + 1 < count; ++i) for (const S32 k : {0, i, i + 1})
        {
            const Point& p = shape[k];
            gGL.texCoord2f((.5f + (p.x - left) / F32(frame.rect.getWidth()) * F32(frame.width - 1)) * pixelX,
                           (.5f + (p.y - bottom) / F32(frame.rect.getHeight()) * F32(frame.height - 1)) * pixelY);
            gGL.vertex2f(p.x + o.shiftX - origin.mV[VX], p.y + o.shiftY - origin.mV[VY]);
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        unit->unbind(LLTexUnit::TT_TEXTURE);
    }
    return true;
}

inline void composite(const Frame& frame, const Pose& pose, F32 dissolve = 0.f)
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
    if (dissolve > 0.f)
    {
        dissolvePicture(frame, pose, dissolve);
        gGL.setSceneBlendType(LLRender::BT_ALPHA);
        unit->unbind(LLTexUnit::TT_TEXTURE);
        return;
    }
    const S32 strips = pose.pinch == 0.f && pose.bend == 0.f ? 1 : 24;
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4f(alpha, alpha, alpha, alpha);
    for (S32 i = 0; i <= strips; ++i)
    {
        const F32 v = F32(i) / F32(strips);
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
        const auto* source=snapshot(view,rect,freshSince,std::forward<Draw>(draw));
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
    AeloAppearance::windowTransform = {prior.scale * pose.scaleX, prior.x(pose.x), prior.y(pose.y),
                                       prior.yScale() * pose.scaleY};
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

// Permanent zoom uses the live matrix and its matching clip/glass transform.
// No render target is needed once an opening transition has settled.
template<class Draw>
void scaled(F32 zoom, F32 pivotX, F32 pivotY, Draw&& draw)
{
    if (zoom == 1.f) { draw(); return; }
    Pose pose;
    AeloWindowMotion::place(pose, zoom, pivotX, pivotY, 0.f, 0.f);
    live(pose, draw);
}

// One shared picture, redrawn every frame for whatever is moving. Nothing inside
// a moving window freezes, and moving several things at once needs no more memory.
inline Frame scratch;
inline F64 scratchUsed = -1.;
inline constexpr S32 layerLongest = 4096, layerMost = 10485760;

// gone: how much of it is still missing, for Void's splinters.
template<class Draw>
void layer(LLView& view, const LLRect& rect, Pose pose, Draw&& draw, F32 gone = 0.f)
{
    if (capture(scratch, view, rect, layerLongest, layerMost, true, draw))
    {
        scratchUsed = LLFrameTimer::getElapsedSeconds();
        if (gone > 0.f) shatter(scratch, gone, scratchUsed - AeloVoidShare::gave < 2.5);
        else composite(scratch, pose);
        return;
    }
    pose.pinch = pose.bend = 0.f;
    live(pose, draw);
}

// Paradox: the same, as an opening that tears. False: it has to arrive like any other window.
template<class Draw>
bool tear(LLView& view, const LLRect& rect, const LLRect& window, F32 open, Draw&& draw)
{
    if (!AeloParadoxShare::on()) return false;
    AeloParadoxShare::bare = true;
    const bool taken = capture(scratch, view, rect, layerLongest, layerMost, true, draw);
    AeloParadoxShare::bare = false;
    if (!taken) return false;
    scratchUsed = LLFrameTimer::getElapsedSeconds();
    return torn(scratch, window, open, -1.f, {});
}

// ---------------------------------------------------------------- leaving
// A window that closes or minimizes is finished at once. What fades away is a
// picture of it, so no window is ever half closed and nothing waits on a timer.
struct Ghost
{
    Frame frame;
    LLHandle<LLView> parent, owner;
    std::string name;
    LLRect bounds;
    Anchor anchor;
    Kind kind = Kind::Arrive;
    Feel feel;
    AeloWindowMotion::Drive drive;
    bool active = false;
    bool dissolve = false;
    bool splinters = false, pulled = false; // Void: see shatter()
    bool tears = false;                     // Paradox: see torn()
    AeloParadoxShare::Chord chord;
    F64 since = 0.;
    LLRect shape;                           // where it stood, at its own size
    F64 used = -1.;
};
inline std::array<Ghost, 6> ghosts;

// The viewer readies the 2D interface state so a picture can be taken between frames.
inline void (*betweenFrames)(const std::function<void()>&) = nullptr;

// `from` is how far the window had arrived, if it was still opening.
inline bool leave(LLView& window, std::string_view name, const LLRect& picture, const Anchor& anchor, Kind kind,
    const AeloWindowMotion::Drive* from = nullptr, bool dissolve = false, F32 zoom = 1.f, bool splinters = false,
    bool tears = false)
{
    if (!betweenFrames || LLView::sIsDrawing || AeloUIBlend::capturing || !available() ||
        !window.getParent() || !window.isInVisibleChain() || (overviewOwns && overviewOwns(&window))) return false;
    Ghost* slot = &ghosts.front();
    for (auto& ghost : ghosts)
    {
        if (ghost.active && ghost.owner.get() == &window) { slot = &ghost; break; }
        if (!ghost.active && slot->active) slot = &ghost;
        else if (ghost.active == slot->active && ghost.used < slot->used) slot = &ghost;
    }
    const LLRect bounds = window.calcScreenRect();
    bool taken = false;
    AeloParadoxShare::bare = tears;
    betweenFrames([&]
    {
        LLUI::translate(F32(bounds.mLeft), F32(bounds.mBottom));
        taken = capture(slot->frame, window, picture, layerLongest, layerMost, false, [&]
        {
            scaled(zoom, F32(bounds.mLeft), F32(bounds.mTop), [&] { window.draw(); });
        });
    });
    AeloParadoxShare::bare = false;
    slot->active = taken;
    if (!taken) return false;
    slot->parent = window.getParent()->getHandle();
    slot->owner = window.getHandle();
    slot->name = std::string(name);
    slot->bounds = bounds;
    slot->anchor = anchor;
    slot->kind = kind;
    slot->feel = configuredFeel(AeloAppearance::tokens.reduceMotion);
    slot->dissolve = dissolve && !slot->feel.still;
    if (slot->dissolve) slot->feel.close = llclamp(slot->feel.close * .54f, 11.f, 25.f);
    slot->splinters = splinters && !slot->feel.still;
    slot->pulled = slot->splinters && AeloVoidShare::pulling;
    if (slot->splinters) slot->feel.close = slot->pulled ? 5.2f : 11.f;
    slot->used = LLFrameTimer::getElapsedSeconds();
    slot->tears = tears;
    slot->chord = tears && !slot->feel.still ? AeloParadoxShare::chord : AeloParadoxShare::Chord{};
    slot->since = slot->used;
    if (tears) slot->feel.close = 10.5f;
    slot->shape = bounds;
    slot->shape.mRight = bounds.mLeft + ll_round(bounds.getWidth() * zoom);
    slot->shape.mBottom = bounds.mTop - ll_round(bounds.getHeight() * zoom);
    if (from)
    {
        slot->drive = *from;
        slot->drive.turn(0.f);
    }
    else slot->drive.begin(1.f, 0.f, slot->feel.close);
    window.getParent()->dirtyRect();
    return true;
}

// Reopened while its picture was still fading: carry on from there.
inline bool recall(const LLView& window, std::string_view name, AeloWindowMotion::Drive& drive)
{
    for (auto& ghost : ghosts)
        if (ghost.active && (ghost.owner.get() == &window || (!name.empty() && ghost.name == name)))
        {
            // Cut in two, it cannot grow together again. It opens anew.
            if (ghost.chord.on) { ghost.active = false; return false; }
            drive = ghost.drive;
            drive.turn(1.f);
            ghost.active = false;
            return true;
        }
    return false;
}
// The window stayed open after all.
inline void forget(const LLView& window)
{
    for (auto& ghost : ghosts) if (ghost.owner.get() == &window) ghost.active = false;
}

inline void drawGhosts(LLView& parent)
{
    if (AeloUIBlend::capturing) return;
    for (auto& ghost : ghosts)
        if (ghost.active && ghost.parent.get() == &parent)
        {
            if (ghost.splinters)
            {
                shatter(ghost.frame, 1.015f - ghost.drive.value, ghost.pulled);
                parent.dirtyRect();
                continue;
            }
            if (ghost.tears && torn(ghost.frame, ghost.shape, ghost.drive.value,
                ghost.chord.on ? F32(LLFrameTimer::getElapsedSeconds() - ghost.since) : -1.f, ghost.chord))
            {
                parent.dirtyRect();
                continue;
            }
            const auto pose = AeloWindowMotion::pose(box(ghost.bounds), box(ghost.anchor.bounds()),
                ghost.drive.value, ghost.kind, ghost.feel);
            const F32 t = ghost.dissolve && haunt.animated() ?
                1.f - std::sqrt(llclamp(ghost.drive.value, 0.f, 1.f)) : 0.f;
            composite(ghost.frame, pose, t);
            if (t > 0.f) haunt.draw(HauntedWindows::Phase::Release, ghost.bounds, t);
            parent.dirtyRect();
        }
}

// ---------------------------------------------------------------- menus, lists, tooltips and tabs
enum class Role { Popup, Tab };

struct Surface
{
    LLHandle<LLView> view;
    Anchor anchor;
    LLRect exitRect;
    Role role = Role::Popup;
    Feel feel;
    float rate = 20.f;
    AeloWindowMotion::Drive drive;
    bool active = false, fresh = false;
    F64 ended = -1., used = -1.;
    S32 direction = 0;
    bool vertical = false;
    bool opacityOnly = false;
    Pose visual;

    bool closing() const { return drive.closing(); }
};

inline std::array<Surface, 20> surfaces;
inline unsigned activeSurfaces = 0;

inline Surface* find(const LLView* view)
{
    for (auto& surface : surfaces) if (surface.view.get() == view) return &surface;
    return nullptr;
}

// Once a frame, before anything is drawn.
inline void advance(F32 frameSeconds)
{
    auto& clock = AeloWindowMotion::clock;
    clock.tick(frameSeconds);
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool allowed = available();
    for (auto& ghost : ghosts)
    {
        if (ghost.active)
        {
            ghost.drive.step(clock.seconds, ghost.feel.close);
            ghost.used = now;
            const bool done = ghost.chord.on ? now - ghost.since > 1. : AeloWindowMotion::gone(ghost.drive);
            if (!allowed || ghost.parent.isDead() || done) ghost.active = false;
        }
        else if (ghost.frame.target.isComplete() && now - ghost.used > 8.) ghost.frame.target.release();
    }
    if (scratch.target.isComplete() && now - scratchUsed > 20.) scratch.target.release();
    if (!activeSurfaces) return;
    unsigned playing = 0;
    for (auto& surface : surfaces)
    {
        if (!surface.active) continue;
        if (surface.fresh) surface.fresh = false;
        else surface.drive.step(clock.seconds, surface.rate);
        const bool done = surface.closing() ? AeloWindowMotion::gone(surface.drive) : surface.drive.value > .995f;
        if (done && surface.ended < 0.) surface.ended = now;
        auto* view = surface.view.get();
        // Something that has faded out but is still about to be hidden stays faded out.
        const bool waiting = done && surface.closing() && view && view->getVisible() && now - surface.ended < .4;
        if (!view || !allowed || (done && !waiting))
        {
            surface.active = false;
            surface.drive.snap(surface.drive.target);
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
        // The one unused for longest; never one that is moving while another is free.
        if (slot.active != replacement->active ? replacement->active : slot.used < replacement->used) replacement = &slot;
    }
    *replacement = {};
    replacement->view = view.getHandle();
    replacement->role = role;
    replacement->drive.snap(0.f);
    return *replacement;
}

inline void play(LLView& view, Surface& surface, float to, float rate)
{
    if (surface.active) surface.drive.turn(to); // keeps its place and its speed
    else surface.drive.begin(1.f - to, to, rate);
    surface.rate = rate;
    surface.ended = -1.;
    surface.used = LLFrameTimer::getElapsedSeconds();
    surface.active = surface.fresh = true;
    ++activeSurfaces;
    view.dirtyRect();
}

inline void open(LLView& view, LLView* source = nullptr, const LLRect& explicitOrigin = {}, bool opacityOnly = false)
{
    if (!available() || !view.getParent() || !view.getParent()->isInVisibleChain()) return;
    auto& surface = track(view, Role::Popup);
    surface.feel = configuredFeel(AeloAppearance::tokens.reduceMotion);
    surface.opacityOnly = opacityOnly;
    if (opacityOnly)
    {
        if (userReducedMotion() || systemMotionLimited(AeloAppearance::tokens.reduceMotion))
        {
            surface.active = false;
            return;
        }
        surface.feel.still = true;
    }
    if (source && source->isInVisibleChain()) surface.anchor = {source->calcScreenRect(), source->getHandle()};
    else if (!explicitOrigin.isEmpty()) surface.anchor = {explicitOrigin, {}};
    else if (const auto* root = LLUI::getInstance()->getRootView())
        surface.anchor = resolve({}, {}, root->calcScreenRect());
    if (surface.active && !surface.closing()) return;
    play(view, surface, 1.f, surface.feel.open * 1.6f);
}

inline void close(LLView& view)
{
    auto* surface = find(&view);
    if (surface && surface->opacityOnly)
    {
        surface->active = false;
        view.dirtyRect();
        return;
    }
    if (!available() || !surface || surface->role != Role::Popup || (surface->active && surface->closing())) return;
    surface->exitRect = view.calcScreenRect();
    play(view, *surface, 0.f, surface->feel.close * 1.5f);
}

// The old page goes quickly and stays put; the new one slides in a little way.
// Two pages are never readable on top of each other.
inline void tabs(LLView& oldPanel, LLView& newPanel, S32 direction, bool vertical)
{
    if (!available() || &newPanel == &oldPanel || !oldPanel.isInVisibleChain()) return;
    auto& leaving = track(oldPanel, Role::Tab);
    if (!leaving.active) leaving.drive.snap(1.f);
    leaving.exitRect = oldPanel.calcScreenRect();
    leaving.feel = configuredFeel(AeloAppearance::tokens.reduceMotion);
    leaving.direction = 0;
    play(oldPanel, leaving, 0.f, leaving.feel.close * 2.6f);
    auto& arriving = track(newPanel, Role::Tab);
    arriving.feel = configuredFeel(AeloAppearance::tokens.reduceMotion);
    arriving.direction = direction;
    arriving.vertical = vertical;
    play(newPanel, arriving, 1.f, arriving.feel.open * 1.3f);
}

inline Surface* animation(const LLView* view)
{
    if (!activeSurfaces || AeloUIBlend::capturing || drawing) return nullptr;
    auto* surface = find(view);
    return surface && surface->active ? surface : nullptr;
}

inline bool pointer(const LLView* view, S32& x, S32& y)
{
    if (auto* surface = animation(view))
    {
        if (surface->closing()) return false;
        if (surface->opacityOnly) return true;
        const auto& pose = surface->visual;
        const LLRect bounds = view->calcScreenRect();
        const F32 localY = (F32(y) - pose.y) / pose.scaleY;
        x = llfloor(pose.xFrom(F32(x), F32(bounds.mLeft) + F32(bounds.getWidth()) * .5f, 1.f));
        y = llfloor(localY);
    }
    return true;
}

template<class Draw>
void surface(LLView& child, Surface& state, Draw&& draw)
{
    const LLRect bounds = state.closing() ? state.exitRect : child.calcScreenRect();
    Pose transform;
    if (state.role == Role::Popup)
        transform = AeloWindowMotion::pose(box(bounds), box(state.anchor.bounds()), state.drive.value, Kind::Popup, state.feel);
    else
    {
        const F32 p = llclamp(state.drive.value, 0.f, 1.f);
        transform.alpha = AeloWindowMotion::smooth(state.closing() ? p : p * 1.2f);
        if (!state.feel.still)
        {
            const F32 shift = F32(state.direction) * (1.f - p) * llmin(state.feel.travel, 14.f);
            if (state.vertical) transform.y = -shift;
            else transform.x = shift;
        }
    }
    LLRect picture = bounds;
    // Shadows and raised edges sit just outside a menu.
    if (state.role == Role::Popup) picture.stretch(12);
    {
        const LLScreenClipRect clip(child.getParent() ? child.getParent()->calcScreenRect() : bounds,
            state.role == Role::Tab);
        layer(child, picture, transform, draw);
    }
    state.visual = transform;
    child.dirtyRect();
}

// Drops every picture, for a lost graphics context or a window resize.
inline void releaseAll()
{
    release();
    scratch.target.release();
    for (auto& ghost : ghosts)
    {
        ghost.frame.target.release();
        ghost.active = false;
    }
}
}
