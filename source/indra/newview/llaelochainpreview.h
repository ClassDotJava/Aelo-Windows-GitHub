/** Interactive studio sample for Accessory motion. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaelochainphysics.h"
#include "llpanel.h"
#include <string>

// The display bust is entirely local. Its two moving anchors drive the same
// solver used for a compatible attachment, without accessing a worn object.
class LLPanelAeloChainPreview final : public LLPanel
{
public:
    static LLPanelAeloChainPreview* create(const LLRect& rect);
    ~LLPanelAeloChainPreview() override;

    void setMotionSettings(const AeloChain::Settings& settings);
    void setGem(int index);
    void setShowAnchors(bool show);
    void setLive(bool live); // it moves a worn item along
    void play(const std::string& mode);
    std::string motion() const { return mMotion; }
    // What to pass on to the worn item: shoulders to the side, up and leaning,
    // and how far the pendant is held aside as a share of its drop.
    AeloChain::Vec shoulders() const { return {mX * .001f, -mY * .001f, -mAngle}; }
    bool held(float& aside) const;
    void nudge();
    void restart();

    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    void onMouseCaptureLost() override;
    void onVisibilityChange(bool visible) override;

private:
    explicit LLPanelAeloChainPreview(const LLRect& rect);
    void advance(F32 seconds);
    AeloChain::Vec atMouse(S32 x, S32 y) const;
    bool onPendant(S32 x, S32 y) const;
    void release();

    AeloChain::Settings mSettings;
    AeloChain::Solver mChain;
    AeloChain::Vec mGrab{}, mGrabOffset{};
    std::string mMotion = "stop";
    int mGem = 0;
    bool mShowAnchors = false, mDragging = false, mLive = false;
    F64 mLastFrame = 0.;
    F32 mTime = 0.f, mSettle = 0.f;
    F32 mX = 0.f, mY = 0.f, mAngle = 0.f;
};
