// SPDX-License-Identifier: LGPL-2.1-only
// Getting your own avatar on screen at login. It stays hidden until its outfit,
// its look, its skin and everything worn have arrived, and each of those is only
// ever asked for once: one lost answer hid it until the next login. This says
// when to ask again and when to stop waiting. Plain rules with no viewer types,
// so they can be checked on their own.
#pragma once

#include <algorithm>

namespace AeloAvatarStart
{
// What the avatar is still waiting for, in the order it is needed.
enum class Missing
{
    Outfit, // the body parts it is made of: shape, skin, hair, eyes
    Look,   // the server's word on which finished skins belong to it
    Skin,   // those skins, still downloading
    Worn,   // attachments and mesh
    Nothing
};

constexpr float NUDGE = .25f;     // seconds between moving its skin up the download queue
constexpr float LONGEST = .5f;    // the most one frame counts for: a frozen viewer isn't a slow server
constexpr float AGAIN_MOST = 60.f; // the longest pause between two tries
constexpr int TRIES = 20;         // then it is left alone until the next login
constexpr float SKIN_LIMIT = 45.f; // after this it appears, and its skin follows
constexpr float WORN_LIMIT = 20.f; // after this it appears, and what it wears follows

inline const char* name(Missing what)
{
    switch (what)
    {
    case Missing::Outfit: return "its outfit";
    case Missing::Look: return "its look from the server";
    case Missing::Skin: return "its skin";
    case Missing::Worn: return "what it wears";
    default: return "nothing";
    }
}

// Seconds before asking again. `failed`: the answer is known to be lost, so
// there is nothing to wait for. `busy`: the first try is still under way.
inline float pause(Missing what, int asked, bool failed, bool busy)
{
    if (asked >= TRIES) return 1e9f;
    float first = 25.f;
    if (what == Missing::Outfit) first = 15.f;
    else if (what == Missing::Look) first = failed ? 2.f : 10.f;
    else if (failed) first = 3.f;
    // The outfit loader gives a slow part 60 seconds of its own.
    if (what == Missing::Outfit && busy) return 70.f;
    return std::min(AGAIN_MOST, first * float(1 << std::clamp(asked, 0, 5)));
}

struct Turn
{
    bool ask = false;  // ask for it again now
    bool show = false; // it has waited long enough: appear with what is here
};

// Each thing keeps its own clock, so a skin that is lost, asked for and lost
// again still gets every try, further and further apart.
class Wait
{
public:
    Turn step(Missing what, float seconds, bool failed, bool busy)
    {
        Turn turn;
        if (what == Missing::Nothing) return turn;
        Clock& clock = mClocks[int(what)];
        seconds = std::clamp(seconds, 0.f, LONGEST);
        clock.waited += seconds;
        clock.quiet += seconds;
        if (what != Missing::Worn && clock.quiet >= pause(what, clock.asked, failed, busy))
        {
            turn.ask = true;
            clock.quiet = 0.f;
            ++clock.asked;
        }
        // Without an outfit or a look there is no avatar to show yet.
        turn.show = (what == Missing::Skin && clock.waited >= SKIN_LIMIT) ||
                    (what == Missing::Worn && clock.waited >= WORN_LIMIT);
        return turn;
    }
    int asked(Missing what) const { return what == Missing::Nothing ? 0 : mClocks[int(what)].asked; }
    float waited(Missing what) const { return what == Missing::Nothing ? 0.f : mClocks[int(what)].waited; }

private:
    struct Clock
    {
        float waited = 0.f;
        float quiet = 0.f;
        int asked = 0;
    };
    Clock mClocks[int(Missing::Nothing)];
};

// In llappearancemgr.cpp, which owns the outfit loader.
bool outfitBusy();      // still fetching the parts of an outfit
void wearOutfitAgain(); // fetch the current outfit afresh and put it on
}
