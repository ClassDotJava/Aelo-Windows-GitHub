/** Window, windowed fullscreen and fullscreen, switched while running. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

class LLWindow;

namespace AeloWindowMode
{
enum class Mode : int { Window = 0, Borderless = 1, Fullscreen = 2 };

inline Mode fromSetting(int value)
{
    return value == 1 ? Mode::Borderless : value == 2 ? Mode::Fullscreen : Mode::Window;
}

struct Box { long left = 0, top = 0, right = 0, bottom = 0; };

// Rows of the window that stand above the screen and are never seen. A window that
// covers a screen exactly is handed the whole screen by the graphics driver, which
// makes it blink on Alt+Tab. One hidden row keeps windowed fullscreen an ordinary
// window. With another screen right above, that row would show there, so it is left out.
inline int hiddenRows(Mode mode, bool screenAbove)
{
    return mode == Mode::Borderless && !screenAbove ? 1 : 0;
}

inline Box placed(const Box& screen, int hidden)
{
    return {screen.left, screen.top - hidden, screen.right, screen.bottom};
}

#if LL_WINDOWS && !LL_SDL_WINDOW
constexpr bool supported = true;
// Main thread. The graphics setup and the screen's own resolution stay as they are.
bool set(LLWindow* window, Mode mode);
Mode current();
// Called on the main thread when something else (a set window size) ends fullscreen.
void onLeft(void (*callback)());
#else
constexpr bool supported = false;
inline bool set(LLWindow*, Mode) { return false; }
inline Mode current() { return Mode::Window; }
inline void onLeft(void (*)()) {}
#endif
}
