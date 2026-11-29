// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llaurexashoes.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llfloater.h"
#include "llfloateraurexarp.h"
#include "llframetimer.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"

// Shoe contact: keeps your soles on the floor while you stand, and (with Pose
// Studio) keeps a pose resting on the floor. The window shows a live side view
// of the shoe over the floor and the height being used.
class LLFloaterAeloShoeContact final : public LLFloater
{
public:
    explicit LLFloaterAeloShoeContact(const LLSD& key) : LLFloater(key) {}

    bool postBuild() override
    {
        getChild<LLButton>("snap_ground")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaShoes::snapOnce(); });
        return true;
    }

    void onOpen(const LLSD& key) override
    {
        LLFloater::onOpen(key);
        refreshStatus();
    }

    void draw() override
    {
        if (isMinimized()) { LLFloater::draw(); return; }
        if (LLFrameTimer::getTotalSeconds() >= mNextRefresh) refreshStatus();
        const auto c = AeloRPDraw::colors();
        const S32 W = getRect().getWidth(), H = getRect().getHeight();
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        {
            LLColor4 face = c.surface, rim = c.rim;
            face.mV[VALPHA] = .98f;
            rim.mV[VALPHA] = 1.f;
            AurexaProfileDraw::rounded(getLocalRect(), 14.f, rim, rim);
            LLRect inner = getLocalRect();
            inner.stretch(-1);
            AurexaProfileDraw::rounded(inner, 13.f, face, face);
        }
        gl_rect_2d(1, H - 52, W - 1, H - 53, c.text % .08f);
        if (auto* close = findChild<LLButton>("llfloater_close_btn"))
        {
            const LLRect box(W - 40, H - 12, W - 12, H - 40);
            if (close->getRect() != box) close->setShape(box);
        }
        LLFloater::draw();

        // Header: what it is and whether it is working.
        const bool automatic = gSavedSettings.getBOOL("AurexaAutoShoeHeight");
        const std::string& status = AurexaShoes::status();
        const bool holding = status.find("Holding") != std::string::npos || status.find("Paused") != std::string::npos;
        AeloRPDraw::icon("path:3,17 3,13 9,12 13,9 17,9 20,12 21,17 3,17|3,20 21,20", LLRect(16, H - 16, 36, H - 36), c.text);
        AeloRPDraw::text("Shoe contact", 44, H - 26, c.text, true, 200, 0, false);
        {
            const std::string pill = !automatic ? "Off" : holding ? "Holding" : "Live";
            const LLColor4 tone = !automatic ? c.muted : holding ? c.warn : c.bar;
            const S32 w = AeloRPDraw::textWidth(pill, true) + 30, x = W - 48 - w;
            const LLRect box(x, H - 14, x + w, H - 38);
            AurexaProfileDraw::rounded(box, 12.f, tone % .16f, tone % .16f);
            AurexaProfileDraw::ellipse(LLRect(box.mLeft + 10, box.getCenterY() + 4, box.mLeft + 18, box.getCenterY() - 4), tone);
            AeloRPDraw::text(pill, box.mLeft + 24, box.getCenterY(), tone, true, w - 28);
        }
        if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
        {
            const auto& b = close->getRect();
            if (AeloRPDraw::hovered(this, close)) AurexaProfileDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
        }

        // Live side view: the floor, the shoe at the height being used, and that height.
        {
            const LLRect card(14, H - 64, W - 14, H - 214);
            AeloRPDraw::card(card, false, 12.f);
            F32 hover = 0.f;
            if (isAgentAvatarValid()) hover = gAgentAvatarp->getHoverOffset().mV[VZ];
            mShown += (hover - mShown) * .2f;
            const S32 floorY = card.mBottom + 34, cx = card.getCenterX();
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gl_rect_2d(card.mLeft + 24, floorY, card.mRight - 24, floorY - 2, c.text % .35f, true);
            for (S32 x = card.mLeft + 30; x < card.mRight - 24; x += 14)
                gl_line_2d(x, floorY - 2, x - 8, floorY - 10, c.text % .14f);
            // The shoe, lifted by the hover offset (1 cm = 3 px, clamped to the card).
            const S32 lift = S32(llclamp(mShown * 300.f, -24.f, 70.f));
            const S32 sole = floorY + 1 + lift;
            const LLColor4 shoe = c.accent % .9f;
            AurexaProfileDraw::rounded(LLRect(cx - 70, sole + 12, cx + 60, sole), 6.f, shoe, shoe);                // sole
            AurexaProfileDraw::rounded(LLRect(cx - 70, sole + 40, cx - 20, sole + 8), 10.f, shoe, shoe);           // heel and counter
            AurexaProfileDraw::rounded(LLRect(cx - 34, sole + 30, cx + 54, sole + 8), 12.f, shoe, shoe);           // vamp
            AurexaProfileDraw::rounded(LLRect(cx - 66, sole + 66, cx - 30, sole + 34), 8.f, c.text % .25f, c.text % .25f); // ankle
            // The gap or overlap with the floor, measured.
            const std::string height = llformat("%+.1f cm", mShown * 100.f);
            const S32 tx = card.mRight - 26;
            AeloRPDraw::text(height, tx, card.mTop - 24, c.text, true, 120, 2);
            AeloRPDraw::text(automatic ? "height used now" : "your hover height", tx, card.mTop - 44, c.muted, false, 160, 2);
            if (std::abs(lift) > 3)
            {
                const S32 ax = cx + 74;
                gl_line_2d(ax, floorY, ax, sole, c.accent);
                gl_line_2d(ax - 4, floorY, ax + 4, floorY, c.accent);
                gl_line_2d(ax - 4, sole, ax + 4, sole, c.accent);
            }
            const std::string& summary = AurexaShoes::footwearSummary();
            AeloRPDraw::text(summary.empty() ? std::string("Stand still with your shoes loaded") : summary,
                card.mLeft + 18, card.mTop - 24, c.muted, false, card.getWidth() - 160, 0, false);
        }

        AeloRPDraw::outlined(this, getChild<LLButton>("snap_ground"), "Snap once");
        AeloRPDraw::text("FINE TUNING", 18, getChild<LLView>("bias")->getRect().mTop + 14, c.muted, true, 200);
    }

private:
    void refreshStatus()
    {
        mNextRefresh = LLFrameTimer::getTotalSeconds() + 0.25;
        auto* status = getChild<LLTextBox>("shoe_status");
        const auto& current = AurexaShoes::status();
        if (status->getText() != current) status->setText(current);

        auto* details = getChild<LLTextBox>("footwear_details");
        const bool detectionEnabled = gSavedSettings.getBOOL("AurexaFootwearDetection");
        details->setVisible(detectionEnabled);
        if (detectionEnabled && details->getText() != AurexaShoes::footwearDetails())
            details->setText(AurexaShoes::footwearDetails());
    }

    F64 mNextRefresh = 0.0;
    F32 mShown = 0.f;
};
