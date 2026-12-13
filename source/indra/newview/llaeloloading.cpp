// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaeloloading.h"

#include "llaeloappearance.h"
#include "llaelolobby.h"
#include "llaelologinportrait.h"
#include "llaurexaprofiledraw.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "llrender.h"
#include "llslurl.h"
#include "llstartup.h"
#include "lluicolortable.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "workqueue.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloLoading
{
namespace
{
namespace Draw = AurexaProfileDraw;
namespace Sheet = AeloLoginPortrait::Sheet;

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

struct State
{
    std::string text, message;
    F32 percent = 0.f;
    // Your flight, loaded from the account's living-picture sheet.
    std::string key;
    LLPointer<LLViewerTexture> sheet;
    F64 stamp = -1.;
    bool loading = false;
};
// Never destroyed: its texture must not be released after the window closes.
State& state()
{
    static State* value = new State;
    return *value;
}

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}

void text(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color, S32 maxWidth = S32_MAX,
    LLFontGL::HAlign align = LLFontGL::HCENTER)
{
    if (value.empty()) return;
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

F32 hash(F32 n) { const F32 v = std::sin(n * 12.9898f) * 43758.5453f; return v - std::floor(v); }

// Loads the account's sheet in the background, once per new recording.
LLViewerTexture* flightSheet()
{
    auto& s = state();
    const std::string key = LLStartUp::getUserId();
    if (key != s.key) { s.key = key; s.sheet = nullptr; s.stamp = -1.; }
    if (key.empty()) return nullptr;
    const auto path = AeloLoginPortrait::motionFile(key);
    const F64 stamp = path.empty() ? 0. : llmax(1., AeloLoginPortrait::accounts()[key]["motion"].asReal());
    if (!s.loading && s.stamp != stamp)
    {
        s.stamp = stamp;
        s.sheet = nullptr;
        const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        if (!path.empty() && main && worker)
        {
            s.loading = true;
            if (!main->postTo(worker, [path]() -> LLPointer<LLImageRaw>
                {
                    LLPointer<LLImagePNG> png = new LLImagePNG;
                    LLPointer<LLImageRaw> raw = new LLImageRaw;
                    if (!png->load(path) || !png->decode(raw, 0.f) || raw->getWidth() != Sheet::width ||
                        raw->getHeight() != Sheet::height || raw->getComponents() != 4) return {};
                    if (!raw->scale(2048, 2048) || raw->isBufferInvalid()) return {};
                    return raw;
                },
                [key](LLPointer<LLImageRaw> raw)
                {
                    auto& s = state();
                    s.loading = false;
                    if (key != s.key || raw.isNull()) return;
                    auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
                    if (texture.isNull() || !texture->hasGLTexture()) return;
                    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
                    texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
                    s.sheet = texture;
                })) s.loading = false;
        }
    }
    return s.sheet.get();
}

// Where the login is going, in words.
std::string destination(const std::string& key)
{
    const auto& slurl = LLStartUp::getStartSLURL();
    if (slurl.getType() == LLSLURL::LOCATION && !slurl.getRegion().empty()) return slurl.getRegion();
    if (slurl.getType() == LLSLURL::HOME_LOCATION) return "your home";
    const auto region = AeloLoginPortrait::accounts()[key]["region"].asString();
    return region.empty() ? std::string("where you left off") : region;
}

constexpr std::array<const char*, 6> tips{
    "Ctrl+Alt+H turns on the holographic interface.",
    "Ctrl+P opens Settings: every option, searchable.",
    "Ctrl+Alt+F finds objects nearby by name.",
    "Right-click the location star to copy a link to where you are.",
    "In Photo Studio, the face key locks focus on the nearest face.",
    "Weather Studio can soak the ground and leave footprints in snow.",
};
}

bool enabled()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloLoadingScreen", true);
    return on();
}

void setText(const std::string& value) { state().text = value; }
void setPercent(F32 percent) { state().percent = llclamp(percent, 0.f, 100.f); }
void setMessage(const std::string& message) { state().message = message; }

bool draw(const LLRect& r, F32 alpha)
{
    if (!enabled() || r.getWidth() < 32 || r.getHeight() < 32) return false;
    auto& s = state();
    {
        // Signing in from the Lobby is a ride in its elevator.
        const std::string key = LLStartUp::getUserId();
        const auto name = AeloLoginPortrait::accounts()[key]["name"].asString();
        const auto heading = (name.empty() ? std::string() : name + " \xC2\xB7 ") + "Heading to " + destination(key);
        if (AeloLobby::drawRide(r, alpha, s.text, heading, s.message)) return true;
    }
    const bool still = AeloAppearance::tokens.reduceMotion;
    const F64 now = secondsNow();
    const F32 t = still ? 0.f : F32(std::fmod(now, 3600.));
    const S32 w = r.getWidth(), h = r.getHeight();
    const F32 progress = s.percent / 100.f;
    const auto fade = [alpha](LLColor4 c) { c.mV[VALPHA] *= alpha; return c; };
    LLColor4 accent = LLUIColorTable::instance().getColor("AurexaAccent");
    accent = Draw::mix(accent, LLColor4(.66f, .69f, 1.f, 1.f), .45f);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);

    // Night sky, deepest at the top.
    Draw::rounded(r, 0.f, fade(LLColor4(.02f, .025f, .05f, 1.f)), fade(LLColor4(.07f, .075f, .16f, 1.f)));
    const S32 horizon = r.mBottom + S32(h * .3f), cx = r.getCenterX();

    // Stars stream outward from the horizon, as if you were moving toward it.
    {
        const S32 vy = horizon + S32(h * .04f);
        const F32 reach = F32(llmax(w, h)) * .75f;
        gGL.begin(LLRender::TRIANGLES);
        for (S32 i = 0; i < 180; ++i)
        {
            const F32 angle = hash(F32(i) + .3f) * F_TWO_PI;
            const F32 speed = .035f + .05f * hash(F32(i) + 7.1f);
            const F32 z = std::fmod(hash(F32(i) + 3.7f) + t * speed, 1.f);
            const F32 radius = 12.f + reach * z * z;
            const F32 x = F32(cx) + std::cos(angle) * radius, y = F32(vy) + std::sin(angle) * radius * .7f;
            if (y < F32(horizon) || x < r.mLeft || x > r.mRight || y > r.mTop) continue;
            const F32 size = .6f + 1.8f * z, a = llmin(1.f, z * 1.6f) * (.45f + .55f * hash(F32(i) + 11.f));
            gGL.color4fv(fade(LLColor4(.86f, .9f, 1.f, a)).mV);
            gGL.vertex2f(x - size, y - size); gGL.vertex2f(x + size, y - size); gGL.vertex2f(x + size, y + size);
            gGL.vertex2f(x - size, y - size); gGL.vertex2f(x + size, y + size); gGL.vertex2f(x - size, y + size);
        }
        gGL.end();
    }

    // The glow over the horizon brightens as you near arrival.
    const F32 glow = .55f + .45f * progress;
    for (S32 i = 0; i < 6; ++i)
    {
        const F32 k = 1.f - F32(i) / 6.f;
        const S32 gw = S32(w * (.35f + .95f * k)), gh = S32(h * (.08f + .5f * k));
        const LLRect halo(cx - gw / 2, horizon + gh / 2, cx + gw / 2, horizon - gh / 2);
        Draw::ellipse(halo, fade(accent % (.055f * glow)));
    }
    // Ground: a dark plain that fades out toward you.
    Draw::rounded(LLRect(r.mLeft, horizon, r.mRight, r.mBottom), 0.f, fade(LLColor4(.03f, .035f, .07f, .97f)), fade(LLColor4(.005f, .006f, .012f, 1.f)));
    // The horizon line, brightest at the centre.
    {
        const F32 y = F32(horizon), half = 1.2f;
        const LLColor4 edge = fade(accent % 0.f), core = fade(LLColor4(.9f, .92f, 1.f, .75f * glow));
        gGL.begin(LLRender::TRIANGLE_STRIP);
        for (const auto& [x, c] : {std::pair{F32(r.mLeft), edge}, std::pair{F32(cx), core}, std::pair{F32(r.mRight), edge}})
        {
            gGL.color4fv(c.mV);
            gGL.vertex2f(x, y + half);
            gGL.vertex2f(x, y - half);
        }
        gGL.end();
    }

    // You, flying toward it: rising a little and growing smaller as you near arrival,
    // drifting on a slow swell, with a faint trail of light behind.
    if (auto* sheet = flightSheet())
    {
        const S32 fh = S32(h * .5f * (1.f - .3f * progress)), fw = fh * Sheet::frameWidth / Sheet::frameHeight;
        const F32 drift = still ? 0.f : F32(std::sin(now * .9));
        const S32 bottom = horizon - S32(h * .1f) + S32(h * .12f * progress) + S32(drift * h * .012f);
        const S32 x = cx + S32((still ? 0.f : F32(std::sin(now * .55))) * w * .012f);
        const LLRect frame(x - fw / 2, bottom + fh, x + fw / 2, bottom);
        for (S32 i = 0; i < 5; ++i)
        {
            const S32 tw = fw / 6 - i * 3, ty = bottom + fh / 3 - i * fh / 9;
            Draw::ellipse(LLRect(x - tw / 2, ty + 5, x + tw / 2, ty - 5), fade(accent % (.12f - .02f * F32(i))));
        }
        // A seamless loop. A new sheet's flight ends where it begins, so it
        // plays straight round; an older recording dissolves its end over its start.
        const bool exact = AeloLoginPortrait::seamless(AeloLoginPortrait::motionFile(s.key));
        const auto loop = Sheet::loopAt(still ? 0. : F64(now), Sheet::flightSeconds, Sheet::flightFrames, exact ? 0 : 4, still);
        const S32 a = loop.a, b = loop.b;
        // Hold each frame, then dissolve over its last half, so the figure reads
        // crisp rather than doubled.
        const F32 raw = loop.t, t = llclamp((raw - .5f) / .5f, 0.f, 1.f);
        const F32 blend = t * t * (3.f - 2.f * t);
        const auto layer = [&](S32 index, F32 opacity)
        {
            if (opacity <= .004f) return;
            const auto uv = Sheet::cell(Sheet::flightStart + index);
            const auto tint = fade(LLColor4(1.f, 1.f, 1.f, opacity));
            Draw::rounded(frame, 0.f, tint, tint, sheet, uv);
        };
        // Stronger of start and end underneath at full strength, the other fading on top.
        const auto pair = [&](S32 first, S32 next, F32 opacity) { layer(first, opacity); layer(next, opacity * blend); };
        if (loop.tail >= .5f) { pair(loop.tailA, loop.tailB, 1.f); pair(a, b, 1.f - loop.tail); }
        else { pair(a, b, 1.f); pair(loop.tailA, loop.tailB, loop.tail); }
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    }

    // Where you are going.
    const bool loggingIn = LLStartUp::getStartupState() < STATE_STARTED;
    const auto ink = fade(LLColor4(.95f, .96f, 1.f, 1.f)), soft = fade(LLColor4(.76f, .79f, .9f, 1.f)), faint = fade(LLColor4(.62f, .66f, .8f, .8f));
    {
        const S32 top = r.mTop - S32(h * .09f);
        std::string kicker, title, line;
        if (loggingIn)
        {
            const auto name = AeloLoginPortrait::accounts()[s.key]["name"].asString();
            kicker = name.empty() ? "LOGGING IN" : "WELCOME BACK";
            title = name.empty() ? std::string("Second Life") : name;
            line = "Heading to " + destination(s.key);
        }
        else
        {
            kicker = "TRAVELLING";
            title = s.text.empty() ? std::string("Teleporting") : s.text;
        }
        text(font("Medium", true), kicker, cx, top, faint);
        text(font("Huge", true), title, cx, top - 34, ink, w - 80);
        text(font("Large", false), line, cx, top - 66, soft, w - 80);
    }

    // Progress: a thin line, and the steps along the way.
    {
        const S32 lw = llmin(360, w - 80), y = r.mBottom + 78;
        const LLRect track(cx - lw / 2, y + 2, cx + lw / 2, y - 1);
        Draw::rounded(track, 1.5f, fade(LLColor4(1.f, 1.f, 1.f, .12f)), fade(LLColor4(1.f, 1.f, 1.f, .12f)));
        const S32 filled = S32(F32(lw) * llclamp(progress, .02f, 1.f));
        Draw::rounded(LLRect(track.mLeft, track.mTop, track.mLeft + filled, track.mBottom), 1.5f, fade(accent), fade(accent));
        if (!still && filled > 24)
        {
            // A soft light runs along the filled part.
            const S32 at = track.mLeft + S32(std::fmod(t * 140.f, F32(filled + 60))) - 30;
            const LLRect shine(llmax(track.mLeft, at - 20), track.mTop + 1, llmin(track.mLeft + filled, at + 20), track.mBottom - 1);
            if (shine.getWidth() > 0) Draw::rounded(shine, 2.f, fade(LLColor4(1.f, 1.f, 1.f, .5f)), fade(LLColor4(1.f, 1.f, 1.f, .5f)));
        }
        if (loggingIn)
        {
            constexpr std::array<const char*, 4> steps{"Connecting", "Your world", "Your look", "Arriving"};
            constexpr std::array<F32, 4> until{25.f, 60.f, 85.f, 101.f};
            S32 current = 0;
            while (current < 3 && s.percent >= until[size_t(current)]) ++current;
            const auto* f = font("Medium", false);
            S32 total = 0;
            std::array<S32, 4> widths{};
            for (size_t i = 0; i < steps.size(); ++i) { widths[i] = f->getWidth(std::string(steps[i]) + " \xE2\x9C\x93") + 22; total += widths[i]; }
            S32 x = cx - total / 2;
            for (S32 i = 0; i < 4; ++i)
            {
                const bool done = i < current, active = i == current;
                std::string label = steps[size_t(i)];
                if (done) label += " \xE2\x9C\x93";
                else if (active) label += "\xE2\x80\xA6";
                text(f, label, x + widths[size_t(i)] / 2, y - 26, done || active ? ink : faint);
                x += widths[size_t(i)];
            }
        }
        else text(font("Medium", false), s.text, cx, y - 26, soft, w - 80);
        // The grid's message of the day, quietly.
        if (!s.message.empty())
        {
            std::string message = s.message;
            std::replace(message.begin(), message.end(), '\n', ' ');
            text(font("Small", false), message, cx, r.mBottom + 22, faint, llmin(w - 80, 720));
        }
    }

    // One tip at a time.
    {
        const auto* tip = tips[size_t(S32(std::floor(now / 7.)) % S32(tips.size()))];
        const S32 tw = llmin(400, w / 3);
        text(font("Small", false), std::string("Tip \xC2\xB7 ") + tip, r.mRight - 24, r.mBottom + 120, faint, tw, LLFontGL::RIGHT);
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    return true;
}
}
