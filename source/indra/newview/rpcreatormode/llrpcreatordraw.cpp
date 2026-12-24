/** Creator Mode drawing: glass panes, chips, sliders and swatches. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatordraw.h"
#include "llaelonativepremium.h"
#include "llaurexacomponents.h"
#include "llaurexaglass.h"
#include "llaurexathemepalette.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "lltooltip.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llwindow.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace
{
void fill(const LLRect& box, F32 radius, const LLColor4& color) { AeloRPDraw::rounded(box, radius, color, color); }
LLColor4 blend(const LLColor4& a, const LLColor4& b, F32 t) { return AurexaProfileDraw::mix(a, b, t); }
}

namespace RPCreatorDraw
{
LLColor4 chosen() { return AeloRPDraw::colors().text; }
LLColor4 chosenInk()
{
    LLColor4 ink = AeloRPDraw::colors().surface;
    ink.mV[VALPHA] = 1.f;
    return ink;
}
LLColor4 lift(F32 hover) { return AeloRPDraw::colors().text % (.09f + .08f * hover); }

void glass(const LLRect& box, F32 radius, bool hot)
{
    if (box.getWidth() < 4 || box.getHeight() < 4) return;
    const auto c = AeloRPDraw::colors();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    radius = llmin(radius, box.getHeight() * .5f);
    if (!AurexaGlass::drawPackSurface && AeloNativePremium::isSignature(AurexaGlass::premiumStyle()))
    {
        AeloRPDraw::card(box, hot, radius);
        return;
    }
    // A soft shadow keeps the pane readable over bright places.
    for (S32 i = 3; i > 0; --i)
    {
        LLRect shade(box);
        shade.stretch(i * 3);
        shade.translate(0, -3);
        fill(shade, radius + F32(i * 3), LLColor4::black % .055f);
    }
    fill(box, radius, (hot ? c.accent : c.text) % (hot ? .95f : .16f));
    LLRect face(box);
    face.stretch(hot ? -2 : -1);
    const LLColor4 body = c.surface % .90f;
    AurexaProfileDraw::rounded(face, radius - 1.f, blend(body, LLColor4(c.text.mV[0], c.text.mV[1], c.text.mV[2], .92f), .035f), body);
}

void title(const std::string& value, S32 x, S32 y, S32 maxWidth, F32 alpha)
{
    const auto* font = LLFontGL::getFontSansSerifBig();
    font->renderUTF8(value, 0, F32(x), F32(y), AeloRPDraw::colors().text % alpha, LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

void chip(const LLRect& box, const std::string& label, bool on, F32 hover, bool quiet, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 radius = box.getHeight() * .5f, alpha = enabled ? 1.f : .4f;
    if (on) fill(box, radius, chosen() % alpha);
    else if (!quiet || hover > .01f) fill(box, radius, (quiet ? c.text % (.12f * hover) : lift(hover)) % alpha);
    const LLColor4 ink = on ? chosenInk() : quiet ? blend(c.muted, c.text, hover) : c.text;
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), ink % alpha, on, box.getWidth() - 10, 1);
}

void button(const LLRect& box, const std::string& label, bool main, F32 hover, F32 able)
{
    const F32 radius = llmin(14.f, box.getHeight() * .5f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const auto c = AeloRPDraw::colors();
    // What you can't press lies flat and quiet, and you can still read what it says.
    fill(box, radius, blend(c.text % .06f, main ? blend(chosen(), c.accent, .16f * hover) : lift(hover), able));
    AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), blend(c.muted % (main ? 1.f : .7f), main ? chosenInk() : c.text, able), true, box.getWidth() - 16, 1);
}

std::string fitted(const std::string& name, S32 room, bool bold)
{
    if (S32(name.size()) * 13 <= room) return name;
    // Looked up once and kept for a few seconds, since the same names are drawn every frame.
    static std::map<std::string, std::string> known;
    static F64 since = 0.;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now - since > 5. || now < since || known.size() > 400) { known.clear(); since = now; }
    const auto [found, fresh] = known.try_emplace(name + (bold ? "\n1" : "\n0") + std::to_string(room), name);
    if (!fresh || AeloRPDraw::textWidth(name, bold) <= room) return found->second;
    std::vector<size_t> at; // where each letter starts
    for (size_t i = 0; i < name.size(); ++i) if ((static_cast<unsigned char>(name[i]) & 0xc0) != 0x80) at.push_back(i);
    if (at.size() < 2) return found->second;
    const auto shortened = [&](size_t letters)
    {
        const size_t front = letters * 2 / 5, back = letters - front;
        std::string start = name.substr(0, at[front]), end = back ? name.substr(at[at.size() - back]) : std::string();
        while (!start.empty() && start.back() == ' ') start.pop_back();
        end.erase(0, end.find_first_not_of(' '));
        return start + "\xE2\x80\xA6" + end;
    };
    size_t low = 0, high = at.size() - 1;
    while (low < high)
    {
        const size_t letters = (low + high + 1) / 2;
        if (AeloRPDraw::textWidth(shortened(letters), bold) <= room) low = letters; else high = letters - 1;
    }
    return found->second = shortened(low);
}

void slider(const LLRect& box, F32 value, F32 hover, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    const F32 alpha = enabled ? 1.f : .35f;
    const S32 y = box.getCenterY(), span = box.getWidth() - 14;
    const S32 knob = box.mLeft + 7 + ll_round(llclamp(value, 0.f, 1.f) * span);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    fill(LLRect(box.mLeft, y + 2, box.mRight, y - 2), 2.f, c.text % (.18f * alpha));
    if (knob > box.mLeft + 2) fill(LLRect(box.mLeft, y + 2, knob, y - 2), 2.f, c.accent % alpha);
    const S32 r = 7 + ll_round(hover);
    AurexaProfileDraw::ellipse(LLRect(knob - r - 1, y + r, knob + r + 1, y - r - 2), LLColor4::black % (.22f * alpha));
    AurexaProfileDraw::ellipse(LLRect(knob - r, y + r, knob + r, y - r), chosen() % alpha);
}

void toggle(const LLRect& box, F32 on, bool enabled)
{
    AeloRPDraw::toggle(box, on, enabled ? 1.f : .4f);
}

void swatch(const LLRect& box, F32 radius, LLTexture* picture, const LLColor4& tint, F32 shown)
{
    const auto c = AeloRPDraw::colors();
    fill(box, radius, c.text % .10f);
    LLColor4 solid(tint);
    solid.mV[VALPHA] = llmax(.25f, tint.mV[VALPHA]);
    LLRect face(box);
    face.stretch(-1);
    if (picture) AeloRPDraw::rounded(face, radius - 1.f, solid % shown, solid % shown, picture);
    else fill(face, radius - 1.f, solid % shown);
}

void line(F32 x1, F32 y1, F32 x2, F32 y2, F32 width, const LLColor4& color)
{
    const F32 dx = x2 - x1, dy = y2 - y1, length = std::sqrt(dx * dx + dy * dy);
    if (length < .5f) return;
    const F32 nx = -dy / length, ny = dx / length, half = width * .5f;
    const LLColor4 clear = color % 0.f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    // A solid middle with a one pixel fade each side, so slanted lines stay clean.
    const F32 edge[] = {-half - .8f, -half, half, half + .8f};
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 i = 0; i < 3; ++i)
        for (S32 side = 0; side < 2; ++side)
        {
            const S32 e = i + side;
            gGL.color4fv((e == 0 || e == 3 ? clear : color).mV);
            gGL.vertex2f(x1 + nx * edge[e], y1 + ny * edge[e]);
            gGL.vertex2f(x2 + nx * edge[e], y2 + ny * edge[e]);
        }
    gGL.end();
}

void arc(F32 x, F32 y, F32 radius, F32 share, F32 width, const LLColor4& color)
{
    share = llclamp(share, 0.f, 1.f);
    if (share < .004f) return;
    const S32 steps = llmax(3, ll_round(share * 44.f));
    const LLColor4 clear = color % 0.f;
    const F32 half = width * .5f, edge[] = {radius - half - .8f, radius - half, radius + half, radius + half + .8f};
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (S32 band = 0; band < 3; ++band)
    {
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (S32 i = 0; i <= steps; ++i)
        {
            const F32 angle = F_PI_BY_TWO - F_TWO_PI * share * F32(i) / F32(steps), across = std::cos(angle), up = std::sin(angle);
            gGL.color4fv((band == 0 ? clear : color).mV);
            gGL.vertex2f(x + across * edge[band], y + up * edge[band]);
            gGL.color4fv((band == 2 ? clear : color).mV);
            gGL.vertex2f(x + across * edge[band + 1], y + up * edge[band + 1]);
        }
        gGL.end();
    }
}

void bar(const LLRect& box, F32 share, const LLColor4& color)
{
    const F32 radius = box.getHeight() * .5f;
    const S32 wide = box.getWidth();
    if (wide < 8) return;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    fill(box, radius, AeloRPDraw::colors().text % .13f);
    S32 from = 0, to = ll_round(llclamp(share, 0.f, 1.f) * F32(wide));
    if (share < 0.f && AeloMotion::reduced()) to = wide;
    else if (share < 0.f)
    {
        // Both ends ease on their own, so it stretches as it leaves and gathers as it lands.
        const F32 t = F32(std::fmod(LLFrameTimer::getElapsedSeconds(), 1.35) / 1.35);
        from = ll_round(AeloMotion::easeInOut(llclamp(t * 1.45f - .35f, 0.f, 1.f)) * F32(wide));
        to = ll_round(AeloMotion::easeInOut(llclamp(t * 1.45f, 0.f, 1.f)) * F32(wide));
    }
    if (to - from > 1) fill(LLRect(box.mLeft + from, box.mTop, box.mLeft + llmax(to, from + box.getHeight()), box.mBottom), radius, color);
}

LLTexture* picture(const LLUUID& asset, S32 size)
{
    if (asset.isNull()) return nullptr;
    auto image = LLViewerTextureManager::getFetchedTexture(asset, FTT_DEFAULT, true, LLGLTexture::BOOST_THUMBNAIL,
        LLViewerTexture::LOD_TEXTURE);
    if (!image) return nullptr;
    image->addTextureStats(F32(size * size));
    return image->getDiscardLevel() >= 0 && image->hasGLTexture() ? image : nullptr;
}
}

LLRPCreatorPane::LLRPCreatorPane() : LLPanel()
{
    setBackgroundVisible(false);
    setMouseOpaque(false);
}

LLRPCreatorPane::~LLRPCreatorPane()
{
    if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
}

void LLRPCreatorPane::spot(const LLRect& box, const std::string& id, const std::string& hint, bool enabled)
{
    mark(box, id, hint, enabled, false);
}

void LLRPCreatorPane::mark(LLRect box, const std::string& id, const std::string& hint, bool enabled, bool slider)
{
    if (mInView)
    {
        // Half scrolled away is half clickable, never through the edge.
        if (!box.overlaps(mView)) return;
        box.intersectWith(mView);
    }
    mSpots.push_back({box, id, hint, enabled, slider});
}

void LLRPCreatorPane::track(const LLRect& box, const std::string& id, const std::string& hint, bool enabled)
{
    LLRect wide(box);
    wide.mTop = box.getCenterY() + 11;
    wide.mBottom = box.getCenterY() - 11;
    mark(wide, id, hint, enabled, true);
}

F32 LLRPCreatorPane::hover(const std::string& id)
{
    return ease("~" + id, !id.empty() && (mHover == id || mPressed == id) ? 1.f : 0.f);
}

F32 LLRPCreatorPane::ease(const std::string& id, F32 target)
{
    const auto [found, fresh] = mEase.try_emplace(id);
    // Things start where they are; only later changes move.
    if (fresh) found->second.spring.snap(target);
    const U32 frame = LLFrameTimer::getFrameCount();
    if (found->second.frame != frame) AeloMotion::step(found->second.spring, target);
    found->second.frame = frame;
    return llclamp(found->second.spring.value, 0.f, 1.f);
}

// Only what has not been drawn for a while is forgotten, so nothing that still moves ever jumps.
void LLRPCreatorPane::prune()
{
    const U32 frame = LLFrameTimer::getFrameCount();
    const auto sweep = [frame](auto& list, size_t most)
    {
        if (list.size() <= most) return;
        for (auto it = list.begin(); it != list.end();) it = frame - it->second.frame > 90 ? list.erase(it) : std::next(it);
    };
    sweep(mEase, 500);
    sweep(mCome, 300);
    sweep(mTravel, 40);
}

// ---------------------------------------------------------------- movement

void LLRPCreatorPane::turn(S32 across, S32 up)
{
    mTurnX = across;
    mTurnY = up;
    mTurn.snap(AeloMotion::reduced() ? 0.f : 1.f);
}

void LLRPCreatorPane::beginPage()
{
    AeloMotion::step(mTurn, 0.f, AeloMotion::gentle);
    const F32 left = llclamp(mTurn.value, 0.f, 1.f);
    LLUI::pushMatrix();
    LLUI::translate(F32(ll_round(F32(mTurnX) * left)), F32(ll_round(F32(mTurnY) * left)));
    mPaged = true;
}

void LLRPCreatorPane::endPage()
{
    if (!mPaged) return;
    mPaged = false;
    LLUI::popMatrix();
    const LLColor4 surface = AeloRPDraw::colors().surface;
    const auto solid = [&](F32 alpha) { return LLColor4(surface.mV[VRED], surface.mV[VGREEN], surface.mV[VBLUE], alpha); };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const F32 left = llclamp(mTurn.value, 0.f, 1.f);
    if (left > .01f) fill(mView, 0.f, solid(left));
    // What goes on above or below melts away instead of being cut off.
    constexpr S32 soft = 18;
    const F32 above = llclamp(F32(mScroll) / F32(soft), 0.f, 1.f), below = llclamp(F32(most() - mScroll) / F32(soft), 0.f, 1.f);
    if (above > .01f) AurexaProfileDraw::rounded(LLRect(mView.mLeft, mView.mTop, mView.mRight, mView.mTop - soft), 0.f, solid(.92f * above), solid(0.f));
    if (below > .01f) AurexaProfileDraw::rounded(LLRect(mView.mLeft, mView.mBottom + soft, mView.mRight, mView.mBottom), 0.f, solid(0.f), solid(.92f * below));
}

F32 LLRPCreatorPane::arrive(const std::string& id, S32 order)
{
    const U32 frame = LLFrameTimer::getFrameCount();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    auto [found, fresh] = mCome.try_emplace(id);
    auto& come = found->second;
    // Rolling past something is not its arrival.
    if (fresh || frame - come.frame > 3)
        come.since = std::abs(mRoll.value - F32(mScrollTo)) > 2.f || mBar ? 0. : now + .028 * llclamp(order, 0, 9);
    come.frame = frame;
    return AeloMotion::reduced() ? 1.f : AeloMotion::easeOut(AeloMotion::clamp01(F32((now - come.since) / .26)));
}

LLRect LLRPCreatorPane::glide(const std::string& id, const LLRect& to)
{
    const U32 frame = LLFrameTimer::getFrameCount();
    auto& travel = mTravel[id];
    const S32 page = mInView ? mScroll : 0; // it belongs to the page, so scrolling carries it along
    const F32 target[4] = {F32(to.mLeft), F32(to.mTop - page), F32(to.mRight), F32(to.mBottom - page)};
    if (frame - travel.frame > 3) for (S32 i = 0; i < 4; ++i) travel.edge[i].snap(target[i]);
    else if (frame != travel.frame) for (S32 i = 0; i < 4; ++i) AeloMotion::step(travel.edge[i], target[i]);
    travel.frame = frame;
    return LLRect(ll_round(travel.edge[0].value), ll_round(travel.edge[1].value) + page, ll_round(travel.edge[2].value), ll_round(travel.edge[3].value) + page);
}

LLRect LLRPCreatorPane::give(LLRect box, const std::string& id)
{
    box.stretch(-ll_round(2.f * ease("!" + id, !mSliding && mPressed == id && !id.empty() ? 1.f : 0.f)));
    return box;
}

F32 LLRPCreatorPane::breath(S32 order)
{
    if (AeloMotion::reduced()) return .5f;
    return .5f + .5f * std::sin(F32(std::fmod(LLFrameTimer::getElapsedSeconds(), 1000.)) * 3.4f - F32(order) * .55f);
}

void LLRPCreatorPane::art(const LLRect& box, F32 radius, LLTexture* picture, const LLColor4& tint, const std::string& id, bool coming)
{
    const F32 shown = ease("^" + id, picture ? 1.f : 0.f);
    const auto c = AeloRPDraw::colors();
    if (!picture)
    {
        fill(box, radius, c.text % (coming ? .07f + .07f * breath((box.mLeft + box.mTop) / 46) : .10f));
        return;
    }
    RPCreatorDraw::swatch(box, radius, picture, tint, shown);
}

void LLRPCreatorPane::showAt(S32 top, S32 bottom)
{
    const S32 high = viewHeight();
    if (top < mScrollTo) mScrollTo = top;
    else if (bottom > mScrollTo + high) mScrollTo = bottom - high;
}

void LLRPCreatorPane::draw()
{
    if (LLFrameTimer::getFrameCount() > mHoverFrame + 2) mHover.clear();
    mSpots.clear();
    prune();
    mScrollTo = llclamp(mScrollTo, 0, most());
    if (mBar) mRoll.snap(F32(mScrollTo)); else AeloMotion::step(mRoll, F32(mScrollTo));
    mScroll = llclamp(ll_round(mRoll.value), 0, most());
    mInView = false;
    if (solid())
    {
        RPCreatorDraw::glass(getLocalRect());
        LLRect inner(getLocalRect());
        inner.stretch(-3);
        LLLocalClipRect clip(inner);
        paint();
        endPage();
        LLPanel::draw();
        marker(inner);
    }
    else
    {
        paint();
        LLPanel::draw();
    }
}

// A slim marker shows there is more to scroll to. It is wider under the pointer, and you can pull it.
void LLRPCreatorPane::marker(const LLRect& whole)
{
    mMark = LLRect();
    if (most() <= 0) return;
    LLRect inner(whole);
    if (mView.notEmpty()) { inner.mTop = mView.mTop; inner.mBottom = mView.mBottom; }
    const S32 H = inner.getHeight() - 6, tall = llmax(28, H * H / llmax(1, mContent));
    const S32 top = inner.mTop - 3 - (H - tall) * mScroll / most();
    mMark = LLRect(inner.mRight - 11, inner.mTop, inner.mRight, inner.mBottom);
    const F32 near_ = ease("~~bar", mBar || mHover == "~bar" ? 1.f : 0.f);
    const S32 wide = 3 + ll_round(3.f * near_);
    const F32 going = ease("~~roll", std::abs(mRoll.value - F32(mScrollTo)) > 1.f ? 1.f : 0.f);
    fill(LLRect(inner.mRight - 2 - wide, top, inner.mRight - 2, top - tall), F32(wide) * .5f, AeloRPDraw::colors().text % (.20f + .16f * going + .26f * near_));
}

const LLRPCreatorPane::Spot* LLRPCreatorPane::at(S32 x, S32 y) const
{
    for (auto it = mSpots.rbegin(); it != mSpots.rend(); ++it)
        if (it->box.pointInRect(x, y)) return &*it;
    return nullptr;
}

void LLRPCreatorPane::drag(S32 x, bool first, bool done)
{
    if (first || !done) mLast = llclamp(F32(x - mTrack.mLeft - 7) / F32(llmax(1, mTrack.getWidth() - 14)), 0.f, 1.f);
    slide(mPressed, mLast, first, done);
}

bool LLRPCreatorPane::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (childrenHandleMouseDown(x, y, mask)) return true;
    if (mMark.notEmpty() && mMark.pointInRect(x, y))
    {
        // Pressing beside the marker brings it to the pointer; then it follows you.
        const S32 H = mMark.getHeight() - 6, tall = llmax(28, H * H / llmax(1, mContent)), top = mMark.mTop - 3 - (H - tall) * mScroll / llmax(1, most());
        mBarFrom = y <= top && y >= top - tall ? top - y : tall / 2;
        mBar = true;
        gFocusMgr.setMouseCapture(this);
        return handleHover(x, y, mask);
    }
    const auto* hit = at(x, y);
    if (!hit) return solid();
    // Clicking anywhere else finishes typing first.
    if (auto* focus = dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus()); focus && focus->hasAncestor(this))
        gFocusMgr.setKeyboardFocus(nullptr);
    if (hit->id.empty() || !hit->enabled) return true;
    mPressed = hit->id;
    mSliding = hit->slider;
    mTrack = hit->box;
    mDownX = x;
    mDownY = y;
    gFocusMgr.setMouseCapture(this);
    if (mSliding) drag(x, true, false);
    return true;
}

bool LLRPCreatorPane::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (!hasMouseCapture()) return childrenHandleMouseUp(x, y, mask) != nullptr || (solid() || at(x, y));
    if (mBar)
    {
        mBar = false;
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    const std::string id = mPressed;
    const bool sliding = mSliding;
    const auto* hit = at(x, y);
    const bool same = hit && hit->id == id && hit->enabled;
    if (sliding)
    {
        drag(x, false, false);
        mSliding = false;
        drag(x, false, true);
    }
    mPressed.clear();
    gFocusMgr.setMouseCapture(nullptr);
    if (!sliding && same && !id.empty()) press(id);
    return true;
}

void LLRPCreatorPane::onMouseCaptureLost()
{
    // Interrupted slides still finish, so what you see is what gets saved.
    if (mSliding)
    {
        mSliding = false;
        drag(0, false, true);
    }
    mBar = false;
    mPressed.clear();
}

bool LLRPCreatorPane::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    if (childrenHandleDoubleClick(x, y, mask)) return true;
    const auto* hit = at(x, y);
    if (!hit) return solid();
    if (hit->slider) return handleMouseDown(x, y, mask);
    if (!hit->id.empty() && hit->enabled) { const std::string id = hit->id; twice(id); }
    return true;
}

bool LLRPCreatorPane::handleHover(S32 x, S32 y, MASK mask)
{
    mHoverFrame = LLFrameTimer::getFrameCount();
    if (hasMouseCapture() && mBar)
    {
        const S32 H = mMark.getHeight() - 6, tall = llmax(28, H * H / llmax(1, mContent));
        if (H > tall) mScrollTo = llclamp(ll_round(F32(mMark.mTop - 3 - y - mBarFrom) * F32(most()) / F32(H - tall)), 0, most());
        getWindow()->setCursor(UI_CURSOR_ARROW);
        return true;
    }
    if (hasMouseCapture())
    {
        if (mSliding) drag(x, false, false);
        else if (!mPressed.empty() && std::abs(x - mDownX) + std::abs(y - mDownY) > 6)
        {
            const std::string held = mPressed;
            if (carry(held)) { mPressed.clear(); return true; }
        }
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    if (childrenHandleHover(x, y, mask)) { mHover.clear(); return true; }
    if (mMark.notEmpty() && mMark.pointInRect(x, y)) { mHover = "~bar"; getWindow()->setCursor(UI_CURSOR_ARROW); return true; }
    const auto* hit = at(x, y);
    mHover = hit && hit->enabled ? hit->id : std::string();
    if (!hit && !solid()) return false;
    getWindow()->setCursor(mHover.empty() ? UI_CURSOR_ARROW : UI_CURSOR_HAND);
    return true;
}

bool LLRPCreatorPane::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (childrenHandleScrollWheel(x, y, clicks)) return true;
    if (!solid()) return false;
    mScrollTo = llclamp(mScrollTo + clicks * 64, 0, most());
    return true;
}

bool LLRPCreatorPane::handleToolTip(S32 x, S32 y, MASK mask)
{
    if (childrenHandleToolTip(x, y, mask)) return true;
    const auto* hit = at(x, y);
    if (!hit || hit->hint.empty()) return hit || solid();
    if (!gSavedSettings.getBOOL("BasicUITooltips")) return true;
    // The name stays for as long as the pointer rests on the control.
    LLRect area;
    localRectToScreen(hit->box, &area);
    LLToolTipMgr::instance().show(LLToolTip::Params().message(hit->hint).sticky_rect(area).delay_time(.35f)
        .visible_time_near(std::numeric_limits<F32>::max()).visible_time_over(std::numeric_limits<F32>::max()).visible_time_far(0.f));
    return true;
}

bool LLRPCreatorPane::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                                        EAcceptance* accept, std::string& tooltip)
{
    if (childrenHandleDragAndDrop(x, y, mask, drop, type, data, accept, tooltip)) return true;
    if (!solid()) return false;
    // A pane is never a way through to the ground behind it.
    *accept = ACCEPT_NO;
    return true;
}
