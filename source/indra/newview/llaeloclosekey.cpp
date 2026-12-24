/** A window that paints its own header keeps one close key. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloclosekey.h"

#include "llbutton.h"
#include "llfloater.h"
#include "llfloateraurexarp.h"

namespace
{
LLButton* closeOf(LLFloater* window)
{
    if (!window) return nullptr;
    // One button in the header: the title bar's minimize button has no place there.
    if (window->isMinimizeable()) window->setCanMinimize(false);
    return window->findChild<LLButton>("llfloater_close_btn", false);
}
}

LLButton* AeloCloseKey::place(LLFloater* window, const LLRect& box)
{
    auto* close = closeOf(window);
    if (!close) return nullptr;
    // The window paints the mark, so the button only takes the click.
    close->setAeloAppearanceRole("hit");
    if (close->getRect() != box) close->setShape(box);
    return close;
}

void AeloCloseKey::paint(LLFloater* window)
{
    auto* close = window ? window->findChild<LLButton>("llfloater_close_btn", false) : nullptr;
    if (!close || !close->getVisible()) return;
    const auto c = AeloRPDraw::colors();
    const auto& b = close->getRect();
    if (AeloRPDraw::hovered(window, close)) AeloRPDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
    AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
}

void AeloCloseKey::hide(LLFloater* window)
{
    if (auto* close = closeOf(window)) close->setVisible(false);
}
