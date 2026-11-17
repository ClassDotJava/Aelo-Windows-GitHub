/** Aelo camera/preset policies. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <array>
#include <cmath>
#include <cstdint>
namespace AurexaViewControls {
inline float rollDegrees(float angle) { return std::isfinite(angle) ? std::remainder(angle, 360.f) : 0.f; }
inline float rollStep(float dt) { return std::isfinite(dt) && dt > 0.f ? 45.f * (dt < .1f ? dt : .1f) : 0.f; }
inline int cycleIndex(int current, int direction, int count) {
    if (count <= 0) return -1;
    if (current < 0 || current >= count) return direction < 0 ? count - 1 : 0;
    return (current + (direction < 0 ? count - 1 : 1)) % count;
}
// Separate sky/water requests can complete independently. A day cycle replaces
// both; choosing either fixed component supersedes a pending day-cycle request.
class PresetRequests {
    std::array<std::uint64_t, 3> serial{};
public:
    using Ticket = std::uint64_t;
    void cancel() { for (auto& value : serial) ++value; }
    Ticket begin(int kind) { if (kind == 2) cancel(); else { ++serial[kind]; ++serial[2]; } return serial[kind]; }
    bool current(int kind, Ticket ticket) const { return serial[kind] == ticket; }
};
}
