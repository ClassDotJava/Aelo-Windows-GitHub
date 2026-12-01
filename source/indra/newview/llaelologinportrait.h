// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llrect.h"
#include "llsd.h"
#include <string>

// The picture on each account card at the login screen: you, as you looked
// when you last logged off. It is recorded as you log out, with the viewer's
// own renderer, so it looks exactly like you do in-world, and kept only on
// this computer. Nothing is uploaded and nothing you wear is changed.
namespace AeloLoginPortrait
{
// Every UI frame from the viewer window. Does nothing before login.
void update();
// Called as a quit begins. True when it starts recording your picture: the
// quit then waits a few seconds and is asked for again when the picture is saved.
bool recordBeforeQuit();
// A logout recording is under way.
bool recording();
// Records your login picture and its moving frames now (about 8 seconds), without quitting.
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
}
// The saved sheet for an account, or empty.
std::string motionFile(const std::string& user_key);
// {user_key: {name, user, region, time, grid}} for every account that has
// logged in on this computer.
LLSD accounts();
// Forget an account's picture and its last-seen details.
void forget(const std::string& user_key);
}
