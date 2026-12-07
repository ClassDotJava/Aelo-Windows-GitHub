/**
 * @file llaelonametagscale.h
 * @brief The size people choose for name tags over avatars.
 */
#pragma once

#include <algorithm>

namespace AeloNameTagScale
{
    // Size of the tag being drawn now. 1 is normal; name tags set it while
    // they draw so their text grows with the plate behind it.
    inline float current = 1.f;

    inline float clamp(float value) { return std::clamp(value, .5f, 2.f); }

    struct Scope
    {
        float previous;
        explicit Scope(float value) : previous(current) { current = clamp(value); }
        ~Scope() { current = previous; }
        Scope(const Scope&) = delete;
        Scope& operator=(const Scope&) = delete;
    };
}
