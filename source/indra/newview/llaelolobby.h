// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llaelologindraw.h"
#include "llrect.h"
#include "v4color.h"
#include <string>
#include <vector>

// The Lobby: a room behind the sign-in screen, painted ahead of time and
// brought to life with a few moving parts (rain, lamp, television, record,
// elevator doors). This file only draws scenes; it knows nothing about
// accounts or passwords. The pictures load in the background, so signing in
// never waits for them, and they are let go once you are in-world.
namespace AeloLobby
{
// The scenes are laid out on a 1920 x 1080 picture, measured from its top left.
constexpr F32 pictureWidth = 1920.f, pictureHeight = 1080.f;

enum class View { Room, Record, Elevator };

// Where the picture sits in an area of the window.
struct Stage
{
    F32 k = 1.f, left = 0.f, top = 0.f;
    F32 x(F32 value) const { return left + value * k; }
    F32 y(F32 value) const { return top - value * k; }
    LLRect rect(F32 l, F32 t, F32 w, F32 h) const
    {
        return LLRect(ll_round(x(l)), ll_round(y(t)), ll_round(x(l + w)), ll_round(y(t + h)));
    }
};
// Fills the window when it can; never cuts off the things you can click.
Stage stage(const LLRect& area);

bool on();    // the Lobby is the sign-in screen
bool quick(); // Quick login: the same controls, with the room left off
bool still(); // reduced motion

void prepare();          // load the pictures once, in the background
// Load what the room itself needs before its first frame, so nothing else is
// ever seen in its place. The viewer's window is still hidden at this point.
void prepareRoom();
bool ready(View view);
// Draws one scene. `zoom` grows it about its middle; `open` slides the doors.
void draw(const LLRect& area, View view, F32 alpha, F32 zoom = 1.f, F32 open = 0.f);

// The elevator ride while the viewer signs in and loads, in place of the
// loading scene. False when the room is off or its pictures are not loaded.
bool drawRide(const LLRect& area, F32 alpha, const std::string& doing, const std::string& heading, const std::string& message);
// Every frame once in-world: lets the pictures go after the ride.
void idle();

// The Lobby's own colours and type, on its controls and on the ride's panel.
const LLColor4 amber(1.f, .722f, .420f, 1.f), amberOver(1.f, .784f, .541f, 1.f), amberInk(.149f, .086f, .039f, 1.f);
const LLColor4 cream(.969f, .937f, .894f, 1.f), dim(.769f, .718f, .651f, 1.f);
const LLColor4 pane(.078f, .063f, .059f, .95f), raised(1.f, .910f, .804f, .09f), raisedOver(1.f, .910f, .804f, .16f);
const LLColor4 chosen(1.f, .722f, .420f, .16f);

struct Type
{
    F32 u = 1.f; // everything is a little smaller in a small window
    const LLFontGL *title, *body, *strong, *small, *go;
    S32 px(F32 value) const { return ll_round(value * u); }
};
Type type(const LLRect& area);
std::vector<std::string> wrap(const LLFontGL* font, const std::string& value, S32 maxWidth, size_t maxLines);
// A dark panel with a soft shadow.
void sheet(const LLRect& box, F32 radius, F32 alpha);
}
