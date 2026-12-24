/** Creator Mode drawing: glass panes, chips, sliders and swatches. LGPL-2.1-only. */
#pragma once
#include "llaelomotion.h"
#include "llfloateraurexarp.h" // AeloRPDraw, AeloIcons
#include "llpanel.h"
#include "lluuid.h"
#include <map>
#include <string>
#include <vector>

class LLTexture;

namespace RPCreatorDraw
{
constexpr F32 kPaneRadius = 22.f;
// Every colour comes from the theme. "Chosen" is the mockup's white chip with
// dark ink: the theme's ink with its surface written on it.
LLColor4 chosen();
LLColor4 chosenInk();
LLColor4 lift(F32 hover = 0.f); // a resting or hovered raised area
void glass(const LLRect& box, F32 radius = kPaneRadius, bool hot = false);
void title(const std::string& value, S32 x, S32 y, S32 maxWidth, F32 alpha = 1.f);
void chip(const LLRect& box, const std::string& label, bool on, F32 hover, bool quiet = false, bool enabled = true);
void button(const LLRect& box, const std::string& label, bool main, F32 hover, F32 able = 1.f); // at 0 it rests
// Long names often differ only at their end, so it is the middle that goes.
std::string fitted(const std::string& name, S32 room, bool bold);
void slider(const LLRect& box, F32 value, F32 hover, bool enabled = true);
void toggle(const LLRect& box, F32 on, bool enabled = true);
void swatch(const LLRect& box, F32 radius, LLTexture* picture, const LLColor4& tint, F32 shown = 1.f);
void line(F32 x1, F32 y1, F32 x2, F32 y2, F32 width, const LLColor4& color);
void arc(F32 x, F32 y, F32 radius, F32 share, F32 width, const LLColor4& color); // clockwise from the top
// A thin bar. Below zero it keeps gliding, for work that can't say how far it is.
void bar(const LLRect& box, F32 share, const LLColor4& color);
// A loaded texture ready to draw, or null while it is still arriving.
LLTexture* picture(const LLUUID& asset, S32 size);
}

// A pane that draws its own controls. paint() lays out and draws everything
// each frame and marks what can be clicked, so looks and clicks never disagree.
class LLRPCreatorPane : public LLPanel
{
public:
    LLRPCreatorPane();
    ~LLRPCreatorPane() override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;
    void onMouseCaptureLost() override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data,
                           EAcceptance* accept, std::string& tooltip) override;

protected:
    virtual void paint() = 0;
    virtual void press(const std::string& id) {}
    virtual void twice(const std::string& id) { press(id); }
    // A slider moved; `first` once at the start and `done` once at the end.
    virtual void slide(const std::string& id, F32 value, bool first, bool done) {}
    // Pulled off its place while held. Return true once it became an inventory drag.
    virtual bool carry(const std::string& id) { return false; }
    // Panes with a background keep every click; the stage lets the world have the rest.
    virtual bool solid() const { return true; }

    void spot(const LLRect& box, const std::string& id, const std::string& hint = std::string(), bool enabled = true);
    void track(const LLRect& box, const std::string& id, const std::string& hint = std::string(), bool enabled = true);
    void cover(const LLRect& box) { spot(box, std::string()); }
    // Eased 0 to 1 values: hover light, toggles and anything else that moves.
    F32 hover(const std::string& id);
    F32 ease(const std::string& id, F32 target);
    const std::string& over() const { return mHover; }
    S32 scroll() const { return mScroll; }

    // ---- movement. With reduced motion all of it is simply there, and none of it ever holds up a click.
    // The next page comes in from this side, out of the pane's own colour.
    void turn(S32 across, S32 up = 0);
    void beginPage();
    void endPage();
    // 0 to 1 the first time something shows up, each a moment after the one before.
    F32 arrive(const std::string& id, S32 order = 0);
    // A box that travels to its new place instead of jumping there.
    LLRect glide(const std::string& id, const LLRect& to);
    // A key gives a little while you hold it.
    LLRect give(LLRect box, const std::string& id);
    // A picture that fades in once it is here, and breathes softly until then.
    void art(const LLRect& box, F32 radius, LLTexture* picture, const LLColor4& tint, const std::string& id, bool coming = true);
    static F32 breath(S32 order = 0);
    // Only this part scrolls. What is marked until endView() can only be clicked inside it.
    void beginView(const LLRect& area) { mView = area; mInView = true; }
    void endView() { mInView = false; }
    void contentHeight(S32 height) { mContent = height; }
    void resetScroll() { mScroll = mScrollTo = 0; mRoll.snap(0.f); }
    void showAt(S32 top, S32 bottom); // scrolls just far enough to see this part of the page

private:
    struct Spot { LLRect box; std::string id, hint; bool enabled, slider; };
    const Spot* at(S32 x, S32 y) const;
    void drag(S32 x, bool first, bool done);
    std::vector<Spot> mSpots;
    struct Eased { AeloMotion::Spring spring; U32 frame = 0; };
    struct Come { F64 since = 0.; U32 frame = 0; };
    struct Travel { AeloMotion::Spring edge[4]; U32 frame = 0; };
    void prune();
    void marker(const LLRect& inner);
    S32 most() const { return llmax(0, mContent - viewHeight()); }
    std::map<std::string, Eased> mEase;
    std::map<std::string, Come> mCome;
    std::map<std::string, Travel> mTravel;
    AeloMotion::Spring mRoll, mTurn;
    S32 mTurnX = 0, mTurnY = 0, mScrollTo = 0, mBarFrom = 0;
    bool mBar = false, mPaged = false;
    LLRect mMark;
    std::string mHover, mPressed;
    LLRect mTrack, mView;
    bool mSliding = false, mInView = false;
    S32 mDownX = 0, mDownY = 0;
    S32 viewHeight() const { return mView.notEmpty() ? mView.getHeight() : getRect().getHeight(); }
    void mark(LLRect box, const std::string& id, const std::string& hint, bool enabled, bool slider);
    F32 mLast = 0.f;
    U32 mHoverFrame = 0;
    S32 mScroll = 0, mContent = 0;
};
