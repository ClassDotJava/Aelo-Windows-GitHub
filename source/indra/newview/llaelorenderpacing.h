// SPDX-License-Identifier: LGPL-2.1-only
// How long the viewer waits for the Rust main view's next picture. Plain
// arithmetic, so tests/test_rust_view_pacing.py can run it.
//
// A picture only counts once the graphics card has finished it. Showing the
// old one again until then makes the world move in uneven steps, a little
// behind the camera, while menus stay smooth. So the viewer waits for the
// picture on its way: every viewer frame shows a new one.
#pragma once
#include <algorithm>

namespace AeloRenderPacing
{
// Slower than this (about 28 a second), menus and typing matter more than an
// even world: nothing waits, and the last picture stays up meanwhile.
constexpr float SLOWEST_WAITED_FOR = 36.f;
constexpr float LONGEST_WAIT = 45.f;

struct Pacer
{
    float drawing = 0.f; // time a picture takes until it can be shown, smoothed; 0 = not known yet

    // One slow picture (a new scene swapping in) barely moves the average.
    void finished(float ms)
    {
        if (ms <= 0.f) return;
        ms = std::min(ms, 100.f);
        drawing = drawing > 0.f ? drawing * .9f + ms * .1f : ms;
    }

    // The longest to wait for the picture on its way, in ms; 0 = do not wait.
    float patience() const
    {
        if (drawing <= 0.f || drawing > SLOWEST_WAITED_FOR) return 0.f;
        return std::min(drawing * 1.5f + 4.f, LONGEST_WAIT);
    }
};
}
