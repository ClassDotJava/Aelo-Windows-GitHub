// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrect.h"
#include "llsd.h"
#include <algorithm>
#include <cmath>
#include <string>
#include <string_view>

// The picture on each account card at the login screen: you, as you looked
// last time. It is drawn quietly while you are in-world by the Rig Preview
// renderer, once for each look, and kept only on this computer. Nothing is uploaded and nothing
// you wear is changed.
namespace AeloLoginPortrait
{
// Every UI frame from the viewer window. Does nothing before login.
void update();
// Called as a quit begins: drops a picture that isn't finished, so quitting
// never waits. The one from before stays.
void stop();
// Records your login picture and its moving frames now (a few seconds).
bool recordNow();
// The saved picture for an account (its saved-login key), or empty.
std::string pictureFile(const std::string& user_key);

// The living picture: recorded with each picture when AeloLoginLivePortraits
// is on, one sheet of frames. The idle loop starts and ends at rest; the wave
// starts and ends in that same rest pose, so either can follow the other.
namespace Sheet
{
constexpr int columns = 8, frameWidth = 240, frameHeight = 320, idleFrames = 24, waveFrames = 24, flightFrames = 16;
constexpr int frames = idleFrames + waveFrames + flightFrames;
constexpr int flightStart = idleFrames + waveFrames; // flying, seen from behind, for the loading screen
constexpr int width = columns * frameWidth, height = (frames + columns - 1) / columns * frameHeight;
constexpr float idleSeconds = 4.f, waveSeconds = 2.6f, flightSeconds = 1.8f;
// Where a frame sits on the sheet, as texture coordinates (rows from the bottom).
inline LLRectf cell(int frame)
{
    const int column = frame % columns, row = frame / columns;
    constexpr float w = float(frameWidth) / width, h = float(frameHeight) / height;
    return LLRectf(column * w, (row + 1) * h, (column + 1) * w, row * h);
}

// A recording rarely lasts exactly one turn of the animation (stands and AOs
// have their own length), so its last frame doesn't meet its first. Playing it
// as a loop that is `overlap` frames shorter, and dissolving those spare frames
// over the start, hides the restart instead of jumping back.
struct Loop
{
    int a = 0, b = 0;  // frames to show (indexes within the clip), b dissolving in by t
    float t = 0.f;
    int tailA = 0, tailB = 0; // the clip's end, laid over the start while tail > 0
    float tail = 0.f;
};
inline Loop loopAt(double time, double seconds, int frames, int overlap, bool firstPass = false)
{
    Loop l;
    if (frames < 2 || seconds <= 0.) return l;
    overlap = std::clamp(overlap, 0, frames / 3);
    const int span = frames - overlap;
    const double perFrame = seconds / frames;
    double turns = time / (perFrame * span);
    turns -= std::floor(turns);
    const float p = float(turns) * float(span);
    l.a = std::clamp(int(p), 0, span - 1);
    l.b = overlap ? l.a + 1 : (l.a + 1) % frames;
    l.t = std::clamp(p - float(l.a), 0.f, 1.f);
    // The very first time through starts at rest, where the recording began.
    if (overlap && !firstPass && p < float(overlap))
    {
        float u = p / float(overlap);
        u = u * u * (3.f - 2.f * u);
        l.tail = 1.f - u;
        l.tailA = l.a + span;
        l.tailB = std::min(l.b + span, frames - 1);
    }
    return l;
}
}
// The saved sheet for an account, or empty.
std::string motionFile(const std::string& user_key);
// True for a sheet whose clips loop exactly (each ends where it begins):
// play it straight through, with no dissolve over the restart.
inline bool seamless(const std::string& motion_file)
{
    constexpr std::string_view tail = ".motion4.png";
    return motion_file.size() >= tail.size() && motion_file.compare(motion_file.size() - tail.size(), tail.size(), tail) == 0;
}
// {user_key: {name, user, region, time, grid}} for every account that has
// logged in on this computer.
LLSD accounts();
// Removes only the account's picture and moving frames.
void clearPicture(const std::string& user_key);
// Forget an account's picture and its last-seen details.
void forget(const std::string& user_key);
}
