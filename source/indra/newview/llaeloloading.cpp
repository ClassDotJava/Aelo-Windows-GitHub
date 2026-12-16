// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloloading.h"

#include "llaelolobby.h"
#include "llaelologindraw.h"
#include "llaelologinportrait.h"
#include "llslurl.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include <algorithm>

namespace AeloLoading
{
namespace
{
struct Progress
{
    std::string status, message;
    F32 percent = 0.f;
};

Progress& progress()
{
    static Progress current;
    return current;
}

std::string destination(const LLSD& account)
{
    const auto& slurl = LLStartUp::getStartSLURL();
    if (slurl.getType() == LLSLURL::LOCATION && !slurl.getRegion().empty()) return slurl.getRegion();
    if (slurl.getType() == LLSLURL::HOME_LOCATION) return "Home";
    const auto region = account["region"].asString();
    return region.empty() ? std::string("Last location") : region;
}
}

bool enabled()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloLoadingScreen", true);
    return on();
}

void setText(const std::string& value) { progress().status = value; }
void setPercent(F32 percent) { progress().percent = llclamp(percent, 0.f, 100.f); }
void setMessage(const std::string& message)
{
    auto& copy = progress().message;
    copy = message;
    std::replace(copy.begin(), copy.end(), '\n', ' ');
    std::replace(copy.begin(), copy.end(), '\r', ' ');
}

bool draw(const LLRect& r, F32 alpha)
{
    using namespace AeloLoginDraw;
    const S32 w = r.getWidth(), h = r.getHeight();
    if (!enabled() || w < 32 || h < 32) return false;
    const auto& s = progress();
    const bool login = LLStartUp::getStartupState() < STATE_STARTED;
    const LLSD account = login ? AeloLoginPortrait::accounts()[LLStartUp::getUserId()] : LLSD();
    const auto name = account["name"].asString();
    const auto place = login ? destination(account) : std::string("Teleporting");
    // The optional Lobby has its own elevator transition, with no avatar.
    if (AeloLobby::on() && AeloLobby::drawRide(r, alpha, s.status, place, s.message)) return true;

    const auto black = fade(LLColor4(.055f, .061f, .074f, 1.f), alpha);
    const auto white = fade(LLColor4(.961f, .952f, .925f, 1.f), alpha);
    const auto gray = fade(LLColor4(.704f, .726f, .761f, 1.f), alpha);
    const auto spot = fade(LLColor4(1.f, .482f, .298f, 1.f), alpha);
    const auto rule = fade(white, .18f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    Draw::rounded(r, 0.f, black, black);

    // Keep the status, destination and native Quit button clear of the print.
    const bool wide = w >= 800 && h >= 480;
    const S32 span = llmin(w - 32, wide ? 980 : 456);
    const S32 left = r.getCenterX() - span / 2;
    const S32 copy = wide ? span * 48 / 100 : span;
    const S32 right = left + copy, y = r.getCenterY() + 10;
    if (wide)
    {
        const S32 size = llmin(span * 44 / 100, h - 150);
        const S32 edge = left + span;
        folio(LLRect(edge - size, y + size / 2, edge, y - size / 2), white, spot);
    }
    if (h >= 345)
    {
        if (!wide) folio(LLRect(left, y + 128, left + 42, y + 86), white, spot);
        const S32 x = left + (wide ? 0 : 54);
        text(titleFont(), "aelo", x, y + 107, white);
        const S32 after = x + width(titleFont(), "aelo") + 16;
        if (right - after > 96)
            text(smallFont(true), "V I E W E R", after, y + 105, gray);
    }

    const auto* title = w < 480 || h < 280 || width(displayFont(), place) > copy ? titleFont() : displayFont();
    const auto caption = login ? (name.empty() ? std::string("Signing in") : "Welcome back, " + name) : std::string("Travelling");
    if (h >= 230) text(bodyFont(), caption, left, y + 44, gray, LLFontGL::LEFT, copy);
    if (h >= 150) text(title, place, left, y + 4, white, LLFontGL::LEFT, copy);

    const S32 bar = h >= 230 ? y - 74 : h >= 150 ? y - 56 : r.getCenterY() - llmin(20, h / 4);
    const auto percent = llformat("%d%%", S32(s.percent));
    const S32 reserve = width(bodyFont(true), percent);
    if (copy > reserve + 18)
    {
        const auto status = s.status.empty() ? (login ? std::string("Connecting") : place) : s.status;
        text(bodyFont(), status, left, bar + 24, white, LLFontGL::LEFT, copy - reserve - 16);
        text(bodyFont(true), percent, right, bar + 24, spot, LLFontGL::RIGHT);
    }
    Draw::rounded(LLRect(left, bar + 2, right, bar - 1), 1.f, rule, rule);
    const S32 filled = ll_round(F32(copy) * (s.percent / 100.f));
    if (filled > 0) Draw::rounded(LLRect(left, bar + 2, left + filled, bar - 1), 1.f, spot, spot);
    if (h >= 320 && !s.message.empty())
        text(smallFont(), s.message, left, bar - 32, gray, LLFontGL::LEFT, copy);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    return true;
}
}
