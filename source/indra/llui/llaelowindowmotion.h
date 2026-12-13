/** How every window, menu, tooltip and tab moves. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths with no viewer dependencies, so it can be tested on its own.
 *  - Clock: one shared, evened-out frame time. A slow frame makes the motion a
 *    little later, never a jump.
 *  - Drive: a spring that cannot overshoot and keeps its speed when reversed.
 *  - pose(): where to draw. Windows keep their shape; nothing is squashed. */
#pragma once
#include <algorithm>
#include <cmath>

namespace AeloWindowMotion
{
struct Clock
{
    float average = 1.f / 60.f; // what a frame usually takes
    float seconds = 1.f / 60.f; // how far motion moves this frame
    unsigned frame = 1;         // counts frames; 0 means "never drawn"

    void tick(float raw)
    {
        raw = std::isfinite(raw) ? std::clamp(raw, 0.f, .05f) : average;
        // One long frame, such as a window building itself, hardly counts.
        // A steadily slow machine soon gets its full speed back.
        seconds = std::min(raw, std::max(average * 1.5f, 1.f / 120.f));
        average += (raw - average) * .12f;
        if (++frame == 0) frame = 1;
    }
};
inline Clock clock;

// Critically damped, solved exactly, so it is the same at 30 and 240 frames a second.
struct Drive
{
    float value = 1.f, velocity = 0.f, target = 1.f;

    void snap(float to) { value = target = to; velocity = 0.f; }
    // Starts with a push, so a click is answered at once, then settles softly.
    void begin(float from, float to, float rate)
    {
        value = from;
        target = to;
        velocity = (to - from) * rate * .5f;
    }
    // Changes direction without losing the speed it has.
    void turn(float to) { target = to; }
    void step(float dt, float rate)
    {
        if (dt <= 0.f || rate <= 0.f) return;
        const float gap = value - target;
        const float pull = velocity + rate * gap;
        const float fade = std::exp(-rate * dt);
        value = target + (gap + pull * dt) * fade;
        velocity = (velocity - pull * rate * dt) * fade;
    }
    bool closing() const { return target < .5f; }
};

enum class Kind
{
    Arrive, // a window opening or closing: a short drift from where you clicked
    Launch, // minimizing and restoring: all the way to the dock button
    Morph,  // moving between two layouts: exact start and end shapes, no fade
    Popup   // menus, lists and tooltips: from the corner nearest the pointer
};

struct Feel
{
    float open = 20.f, close = 30.f; // spring rates; about 6 / rate seconds
    float depth = .05f;              // how much smaller a window starts
    float travel = 18.f;             // furthest drift, in interface pixels
    float bend = 0.f;                // the Genie style's curve
    bool still = false;              // Reduce motion and Fade: opacity only
};

struct Box
{
    float left = 0.f, bottom = 0.f, width = 0.f, height = 0.f;
    bool empty() const { return width <= 0.f || height <= 0.f; }
    float centerX() const { return left + width * .5f; }
    float centerY() const { return bottom + height * .5f; }
};

struct Pose
{
    float scaleX = 1.f, scaleY = 1.f, x = 0.f, y = 0.f, alpha = 1.f;
    float pinch = 0.f, bend = 0.f;

    float rowWidth(float v) const { return 1.f - pinch * (1.f - v) * (1.f - v); }
    float rowShift(float v) const { return bend * (1.f - v) * (1.f - v); }
    float xAt(float logicalX, float centerX, float v) const
    {
        return scaleX * (centerX + (logicalX - centerX) * rowWidth(v)) + x + rowShift(v);
    }
    float xFrom(float screenX, float centerX, float v) const
    {
        return centerX + ((screenX - x - rowShift(v)) / scaleX - centerX) / rowWidth(v);
    }
};

inline float smooth(float t)
{
    t = std::clamp(t, 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Scales about (pivotX, pivotY), then moves by (shiftX, shiftY).
inline void place(Pose& pose, float scale, float pivotX, float pivotY, float shiftX, float shiftY)
{
    pose.scaleX = pose.scaleY = scale;
    pose.x = pivotX * (1.f - scale) + shiftX;
    pose.y = pivotY * (1.f - scale) + shiftY;
}

inline Pose pose(const Box& target, const Box& source, float progress, Kind kind, const Feel& feel)
{
    Pose result;
    const float p = std::clamp(progress, 0.f, 1.f), rest = 1.f - p;
    if (rest == 0.f || target.empty()) return result;
    if (kind == Kind::Morph)
    {
        if (feel.still || source.empty()) return result;
        const float startX = source.width / target.width, startY = source.height / target.height;
        result.scaleX = std::max(.01f, startX + (1.f - startX) * p);
        result.scaleY = std::max(.01f, startY + (1.f - startY) * p);
        result.x = rest * source.centerX() + (p - result.scaleX) * target.centerX();
        result.y = rest * source.centerY() + (p - result.scaleY) * target.centerY();
        return result;
    }
    if (feel.still)
    {
        result.alpha = smooth(p);
        return result;
    }
    if (kind == Kind::Launch && !source.empty())
    {
        const float small = std::clamp(source.width / target.width, .08f, .5f);
        const float scale = small + (1.f - small) * p;
        place(result, scale, target.centerX(), target.centerY(),
            (source.centerX() - target.centerX()) * rest, (source.centerY() - target.centerY()) * rest);
        result.alpha = smooth(p * 2.f);
        if (feel.bend > 0.f)
        {
            const float curve = std::sin(3.14159265f * p) * feel.bend;
            result.pinch = curve;
            result.bend = std::clamp((source.centerX() - target.centerX()) * .25f, -target.width * .3f, target.width * .3f) * curve;
        }
        return result;
    }
    if (kind == Kind::Popup)
    {
        // Grows from the point nearest what opened it, so it never jumps about.
        const float pivotX = source.empty() ? target.centerX() : std::clamp(source.centerX(), target.left, target.left + target.width);
        const float pivotY = source.empty() ? target.centerY() : std::clamp(source.centerY(), target.bottom, target.bottom + target.height);
        place(result, 1.f - feel.depth * .8f * rest, pivotX, pivotY, 0.f, 0.f);
        result.alpha = smooth(p * 1.6f);
        return result;
    }
    // A window drifts in from the side you clicked; with nothing to come from, it rises.
    float shiftX = 0.f, shiftY = -feel.travel * .6f;
    if (!source.empty())
    {
        const float dx = source.centerX() - target.centerX(), dy = source.centerY() - target.centerY();
        const float distance = std::sqrt(dx * dx + dy * dy);
        const float reach = distance > 1.f ? std::min(feel.travel, distance * .12f) / distance : 0.f;
        shiftX = dx * reach;
        shiftY = dy * reach;
    }
    place(result, 1.f - feel.depth * rest, target.centerX(), target.centerY(), shiftX * rest, shiftY * rest);
    result.alpha = smooth(p * 1.35f);
    return result;
}

// Arrived once the picture is within a third of a pixel of its place, so the
// change from moving to still cannot be seen.
inline bool arrived(const Pose& pose, const Box& target, const Drive& drive)
{
    if (std::abs(drive.value - drive.target) > .06f || pose.alpha < .999f) return false;
    const auto off = [](float at, float scale, float shift) { return std::abs(at * scale + shift - at); };
    return std::max({off(target.left, pose.scaleX, pose.x), off(target.left + target.width, pose.scaleX, pose.x),
        off(target.bottom, pose.scaleY, pose.y), off(target.bottom + target.height, pose.scaleY, pose.y)}) < .35f;
}
// Gone once nothing of it can be seen.
inline bool gone(const Drive& drive) { return drive.closing() && drive.value < .015f; }
}
