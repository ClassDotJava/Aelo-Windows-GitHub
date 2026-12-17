/**
 * @file llprogressbar.cpp
 * @brief LLProgressBar class implementation
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "linden_common.h"
#include "llaurexaglass.h"

#include "llprogressbar.h"

#include "indra_constants.h"
#include "llmath.h"
#include "llgl.h"
#include "llui.h"
#include "llfontgl.h"
#include "lltimer.h"
#include "llglheaders.h"

#include "llfocusmgr.h"
#include "lluictrlfactory.h"
#include "lluiimage.h"

static LLDefaultChildRegistry::Register<LLProgressBar> r("progress_bar");

LLProgressBar::Params::Params()
:   image_bar("image_bar"),
    image_fill("image_fill"),
    color_bar("color_bar"),
    color_bg("color_bg")
{}


LLProgressBar::LLProgressBar(const LLProgressBar::Params& p)
:   LLUICtrl(p),
    mImageBar(p.image_bar),
    mImageFill(p.image_fill),
    mColorBackground(p.color_bg()),
    mColorBar(p.color_bar()),
    mPercentDone(0.f)
{}

LLProgressBar::~LLProgressBar()
{
    gFocusMgr.releaseFocusIfNeeded( this );
}

void LLProgressBar::draw()
{
    static LLTimer timer;
    F32 alpha = getDrawContext().mAlpha;

    if (AeloAppearance::enabled())
    {
        const auto& token = AeloAppearance::tokens;
        LLRect progress = getLocalRect();
        const F32 radius = llmin(progress.getHeight() * .5f, 6.f);
        AeloAppearance::shape(progress, radius, token.edge % alpha);
        progress.mRight = progress.mLeft + ll_round(progress.getWidth() * mPercentDone / 100.f);
        AeloAppearance::shape(progress, radius, token.accent % alpha);
        return;
    }

    if (const auto isoline = AurexaGlass::isoline(this))
    {
        // A well that fills with ink, its leading edge lit.
        const LLRect well = getLocalRect();
        if (isoline->world == AeloNativePremium::Isoline::Paper::World::Chroma && well.getWidth() > well.getHeight())
        {
            namespace Glass = AeloNativePremium::SignatureFinish::Liquid;
            const F32 time = AeloNativePremium::Isoline::phase(AeloNativePremium::SignatureFinish::worldMotion);
            Glass::Body tube(well);
            tube.time = time;
            const Glass::Outline whole(tube);
            Glass::glass(tube, whole, AurexaProfileDraw::mix(isoline->raised, isoline->ink, .06f), isoline->face, alpha, .15f);
            LLRect part(well);
            part.stretch(-1);
            part.mRight = part.mLeft + ll_round(F32(part.getWidth()) *
                llclamp(AeloNativePremium::Isoline::glide(this, AeloFluid::Part::High, mPercentDone), 0.f, 100.f) / 100.f);
            if (part.getWidth() > 2 && part.getHeight() > 1)
            {
                Glass::Body full(part, 1.f);
                full.time = time;
                full.ripple = time != 0.f ? .05f : 0.f;
                Glass::pour(full, Glass::Outline(full), AurexaProfileDraw::mix(Glass::stock(), isoline->ink, .14f), alpha, mPercentDone < 100.f ? 1.f : 0.f);
            }
            Glass::shine(tube, whole, Glass::stock(), alpha, .3f);
            return;
        }
        const F32 radius = llmin(well.getHeight() * .5f, 6.f);
        AeloNativePremium::Isoline::plate(well, radius, isoline->rule % alpha, isoline->raised % alpha);
        LLRect done(well);
        done.stretch(-2);
        done.mRight = done.mLeft + ll_round(F32(done.getWidth()) *
            llclamp(AeloNativePremium::Isoline::glide(this, AeloFluid::Part::High, mPercentDone), 0.f, 100.f) / 100.f);
        if (done.getWidth() > 2 && done.getHeight() > 1)
        {
            AurexaProfileDraw::rounded(done, llmax(1.f, radius - 2.f), isoline->ink % alpha, isoline->ink % alpha);
            const S32 tip = llmin(done.getHeight(), done.getWidth());
            const auto glow = AeloNativePremium::Isoline::signal() % alpha;
            if (mPercentDone < 100.f) AurexaProfileDraw::rounded(LLRect(done.mRight - tip, done.mTop, done.mRight, done.mBottom), F32(tip) * .5f, glow, glow);
        }
        return;
    }

    if (mImageBar) // optional according to parameters
    {
        LLColor4 image_bar_color = mColorBackground.get();
        image_bar_color.setAlpha(alpha);
        if (AurexaGlass::enabled(this)) AurexaGlass::draw(getLocalRect(), alpha);
        else mImageBar->draw(getLocalRect(), image_bar_color);
    }

    if (mImageFill)
    {
        alpha *= 0.5f + 0.5f*0.5f*(1.f + (F32)sin(3.f*timer.getElapsedTimeF32()));
        LLColor4 bar_color = mColorBar.get();
        bar_color.mV[VALPHA] *= alpha; // modulate alpha
        LLRect progress_rect = getLocalRect();
        progress_rect.mRight = ll_round(getRect().getWidth() * (mPercentDone / 100.f));
        mImageFill->draw(progress_rect, bar_color);
    }
}

void LLProgressBar::setValue(const LLSD& value)
{
    mPercentDone = llclamp((F32)value.asReal(), 0.f, 100.f);
}
