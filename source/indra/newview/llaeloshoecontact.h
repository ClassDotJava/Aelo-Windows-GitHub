// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llaurexashoes.h"
#include "llaeloclosekey.h"
#include "llaurexaprofiledraw.h"
#include "llbutton.h"
#include "llfloater.h"
#include "llfloateraurexarp.h"
#include "llframetimer.h"
#include "llrender2dutils.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"

// One click puts the soles of whatever is on your feet on the floor (llaurexashoes.cpp).
namespace AeloShoes
{
enum class State { Off, Working, Right, Waiting, Yours };
void fix(bool tell);        // tell: also say how it went, for a click outside the window
State state();
bool gap(F32& metres);      // from the floor to your soles; false when not measured
bool nudge(F32& metres);    // how much higher you like these shoes; false until they are measured
void move(F32 by);          // a little higher or lower, kept for these shoes
void registerMenu();
}

// Shoe contact: one button, a tick to keep it right, and a small nudge for taste.
// A side view shows your sole over the floor as it was measured.
class LLFloaterAeloShoeContact final : public LLFloater
{
public:
    explicit LLFloaterAeloShoeContact(const LLSD& key) : LLFloater(key) {}

    bool postBuild() override
    {
        const auto click = [this](const char* name, void (*action)())
        {
            getChild<LLButton>(name)->setClickedCallback([action](LLUICtrl*, const LLSD&) { action(); });
        };
        click("fix_height", [] { AeloShoes::fix(false); });
        click("lower", [] { AeloShoes::move(-.005f); });
        click("higher", [] { AeloShoes::move(.005f); });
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
        const auto state = AeloShoes::state();
        using AeloShoes::State;
        const std::string pill = state == State::Right ? "On the floor" : state == State::Working ? "Measuring" :
            state == State::Waiting ? "Holding" : state == State::Yours ? "Your own height" : "Not set";
        const LLRect pillBox(W - 78 - AeloRPDraw::textWidth(pill, true), H - 14, W - 48, H - 38);
        if (!AeloRPDraw::window(this, 14.f, {53, 44 + AeloRPDraw::textWidth("Shoe contact", true, false), pillBox.mLeft}))
            gl_rect_2d(1, H - 52, W - 1, H - 53, c.text % .08f);
        AeloCloseKey::place(this, LLRect(W - 40, H - 12, W - 12, H - 40));
        F32 nudge = 0.f;
        const bool measured = AeloShoes::nudge(nudge) && state != State::Working;
        getChild<LLButton>("fix_height")->setEnabled(state != State::Working);
        getChild<LLButton>("lower")->setEnabled(measured);
        getChild<LLButton>("higher")->setEnabled(measured);
        LLFloater::draw();

        // Header: what it is and how it stands.
        AeloRPDraw::icon("path:3,17 3,13 9,12 13,9 17,9 20,12 21,17 3,17|3,20 21,20", LLRect(16, H - 16, 36, H - 36), c.text);
        AeloRPDraw::text("Shoe contact", 44, H - 26, c.text, true, 200, 0, false);
        {
            const LLColor4 tone = state == State::Right ? c.good : state == State::Working ? c.accent :
                state == State::Waiting ? c.warn : c.muted;
            AeloRPDraw::rounded(pillBox, 12.f, tone % .16f, tone % .16f);
            AurexaProfileDraw::ellipse(LLRect(pillBox.mLeft + 10, pillBox.getCenterY() + 4, pillBox.mLeft + 18, pillBox.getCenterY() - 4), tone);
            AeloRPDraw::text(pill, pillBox.mLeft + 24, pillBox.getCenterY(), tone, true, pillBox.getWidth() - 28);
        }
        if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
        {
            const auto& b = close->getRect();
            if (AeloRPDraw::hovered(this, close)) AeloRPDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
            AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
        }

        drawSide(LLRect(14, H - 64, W - 14, H - 204), state);
        AeloRPDraw::primary(this, getChild<LLButton>("fix_height"), state == State::Working ? "Measuring..." : "Fix my height");

        // Taste: these shoes a little higher or lower.
        const S32 middle = getChild<LLView>("lower")->getRect().getCenterY();
        const S32 room = getChild<LLView>("lower")->getRect().mLeft - 26;
        AeloRPDraw::text("Want it a bit different?", 18, middle + 9, c.text, true, room);
        AeloRPDraw::text(!measured ? std::string("After the button") : nudge == 0.f ? std::string("Right on the floor") :
            llformat("%.1f cm %s, kept for these", std::abs(nudge) * 100.f, nudge > 0.f ? "higher" : "lower"),
            18, middle - 9, c.muted, false, room);
        AeloRPDraw::outlined(this, getChild<LLButton>("lower"), "Lower");
        AeloRPDraw::outlined(this, getChild<LLButton>("higher"), "Higher");
        const S32 line = getChild<LLView>("pose_ground")->getRect().mTop + 11;
        gl_rect_2d(18, line, W - 18, line - 1, c.text % .08f);
    }

private:
    // The floor from the side, and your sole where it was measured (1 cm = 6 units).
    void drawSide(const LLRect& card, AeloShoes::State state)
    {
        const auto c = AeloRPDraw::colors();
        AeloRPDraw::card(card, false, 12.f);
        F32 gap = 0.f;
        const bool known = AeloShoes::gap(gap);
        mShown += ((known ? gap : 0.f) - mShown) * .2f;
        const S32 floorY = card.mBottom + 34, cx = card.getCenterX() + 42; // clear of the words on the left
        const S32 sole = floorY + S32(std::lround(llclamp(mShown * 600.f, -18.f, 26.f)));
        const LLColor4 shoe = known ? c.accent % .9f : c.muted % .45f;
        // A 24 x 24 drawing at five times that, its sole at 'sole'.
        const LLRect line(cx - 60, sole + 102, cx + 60, sole - 18);
        AeloRPDraw::icon("path:5.6,9.6 5.5,5|10,8.4 10.1,5", line, c.text % .3f, 2.f);
        AeloRPDraw::icon("path:4.2,9 3.7,11 3.6,13.5 3.8,16 3.9,18|20.6,18 20.7,16.6 20,15.4 18.6,14.6 16.8,14.2 15,13.4 13.4,12.2 12.2,10.6 11.2,9 10,8.4 8.8,9.2 7.2,9.7 5.6,9.6 4.2,9", line, shoe, 2.4f);
        AeloRPDraw::icon("path:12.4,13.4 13.8,12.2|14.2,14.6 15.5,13.4|16.9,18 17,16.4 17.6,15.2 18.4,14.6|3.7,14.6 5.8,14.8 6.8,16.2 7,18", line, shoe % .6f, 1.8f);
        AeloRPDraw::icon("path:3.4,18 20.6,18 21.2,19 20.8,20.4 4,20.4 3.2,19.2 3.4,18", line, shoe, 2.4f);
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        const bool touching = known && std::abs(gap) < .006f && state == AeloShoes::State::Right;
        gl_rect_2d(card.mLeft + 24, floorY, card.mRight - 24, floorY - 2, touching ? c.good % .8f : c.text % .35f, true);
        for (S32 x = card.mLeft + 30; x < card.mRight - 24; x += 14)
            gl_line_2d(x, floorY - 2, x - 8, floorY - 10, c.text % .14f);

        const std::string where = !known ? std::string("Not measured yet") : std::abs(gap) < .006f ? std::string("Sole on the floor") :
            llformat(gap > 0.f ? "%.1f cm above the floor" : "%.1f cm into the floor", std::abs(gap) * 100.f);
        AeloRPDraw::text(where, card.mLeft + 18, card.mTop - 24, c.text, true, 168);
        const std::string& worn = AurexaShoes::footwearSummary();
        if (!worn.empty()) AeloRPDraw::text(worn, card.mLeft + 18, card.mTop - 44, c.muted, false, 168);
        const F32 hover = isAgentAvatarValid() ? gAgentAvatarp->getHoverOffset().mV[VZ] : 0.f;
        AeloRPDraw::text(llformat("%+.1f cm", hover * 100.f), card.mRight - 18, card.mTop - 24, c.text, true, 120, 2);
        AeloRPDraw::text("your hover height", card.mRight - 18, card.mTop - 44, c.muted, false, 140, 2);
    }

    void refreshStatus()
    {
        mNextRefresh = LLFrameTimer::getTotalSeconds() + 0.1;
        auto* status = getChild<LLTextBox>("shoe_status");
        const auto& current = AurexaShoes::status();
        if (status->getText() != current) status->setText(current);

        auto* details = getChild<LLTextBox>("footwear_details");
        const bool detecting = gSavedSettings.getBOOL("AurexaFootwearDetection");
        details->setVisible(detecting);
        if (detecting && details->getText() != AurexaShoes::footwearDetails())
            details->setText(AurexaShoes::footwearDetails());
        // No empty space at the bottom while there are no details.
        const S32 height = detecting ? 552 : 480, was = getRect().getHeight();
        if (height != was)
        {
            reshape(getRect().getWidth(), height);
            translate(0, was - height);
        }
    }

    F64 mNextRefresh = 0.0;
    F32 mShown = 0.f;
};
