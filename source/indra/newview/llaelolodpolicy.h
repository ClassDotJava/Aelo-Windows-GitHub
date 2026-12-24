/** Detail levels (LODs) for mesh uploads: how much of the full mesh each one keeps. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstring>

namespace AeloLodPolicy
{
// A share is the part of the full mesh's triangles a level keeps, from 2% to all
// of it. 0 leaves the level to Second Life, which keeps a third of the one before.
struct Shares
{
    float medium = 0.f, low = 0.f, lowest = 0.f;
};

// Second Life numbers the levels 2 medium, 1 low, 0 lowest; 3 is the full mesh.
constexpr int lowestLevel = 0, mediumLevel = 2;
constexpr float least = .02f;
constexpr float stock[] = {1.f / 27.f, 1.f / 9.f, 1.f / 3.f};

inline float clean(float share)
{
    if (!std::isfinite(share) || share <= 0.f) return 0.f;
    return std::clamp(share, least, 1.f);
}

inline float asked(const Shares& shares, int level)
{
    return clean(level == mediumLevel ? shares.medium : level == 1 ? shares.low : shares.lowest);
}

// What a level ends up keeping. A level never keeps more than the one above it:
// Second Life refuses a mesh whose further-away level is the heavier one.
inline float kept(const Shares& shares, int level)
{
    float above = 1.f;
    for (int at = mediumLevel; at >= lowestLevel; --at)
    {
        const float mine = asked(shares, at);
        above = std::min(mine > 0.f ? mine : stock[at], above);
        if (at == level) break;
    }
    return above;
}

enum class Source { Automatic, Above, Limit };
struct Plan
{
    Source source = Source::Automatic;
    int triangles = 0;
};

// How the viewer's uploader is told to make one level of a mesh with this many triangles.
inline Plan plan(const Shares& shares, int level, int fullTriangles)
{
    if (level < lowestLevel || level > mediumLevel || fullTriangles <= 0) return {};
    const float above = level == mediumLevel ? 1.f : kept(shares, level + 1), mine = kept(shares, level);
    // Left alone, unless Second Life's own share would be heavier than the level above it.
    if (asked(shares, level) <= 0.f && stock[level] <= above + 1e-5f) return {};
    // The same as the one above is a copy of it, which always fits.
    if (mine >= above - 1e-4f) return {Source::Above, 0};
    return {Source::Limit, std::max(1, int(std::lround(double(fullTriangles) * mine)))};
}

struct Preset
{
    const char* id;
    const char* name;
    const char* hint;
    Shares shares;
};
constexpr Preset presets[] = {
    {"auto", "Automatic", "Second Life's own: each level keeps a third of the one before", {0.f, 0.f, 0.f}},
    {"detail", "Keep detail", "Whole from far away. Costs the most land impact", {1.f, .5f, .25f}},
    {"balanced", "Balanced", "Holds its shape at a distance for a fair land impact", {.5f, .25f, .1f}},
    {"light", "Lightest", "Lowest land impact. Loses its shape sooner at a distance", {.25f, .08f, .02f}},
};

inline bool same(float a, float b) { return std::fabs(clean(a) - clean(b)) < .004f; }

// The preset these shares are, or "custom".
inline const char* preset(const Shares& shares)
{
    for (const auto& one : presets)
        if (same(shares.medium, one.shares.medium) && same(shares.low, one.shares.low) && same(shares.lowest, one.shares.lowest))
            return one.id;
    return "custom";
}

inline bool find(const char* id, Shares& out)
{
    for (const auto& one : presets)
        if (!std::strcmp(one.id, id))
        {
            out = one.shares;
            return true;
        }
    return false;
}

// What the three sliders show: what each level ends up keeping.
inline Shares shown(const Shares& shares)
{
    return {kept(shares, 2), kept(shares, 1), kept(shares, 0)};
}

// A slider runs from the least a level can keep to all of the mesh.
inline float dial(float share) { return (std::clamp(share, least, 1.f) - least) / (1.f - least); }
inline float fromDial(float position) { return least + (1.f - least) * std::clamp(std::isfinite(position) ? position : 0.f, 0.f, 1.f); }

// One slider moved. Every level becomes your own from then on, and the others
// give way so the order stays: medium at least low, low at least lowest.
inline Shares moved(const Shares& before, int level, float share)
{
    Shares out = shown(before);
    share = std::clamp(std::isfinite(share) ? share : least, least, 1.f);
    if (level == mediumLevel)
    {
        out.medium = share;
        out.low = std::min(out.low, share);
        out.lowest = std::min(out.lowest, out.low);
    }
    else if (level == 1)
    {
        out.low = share;
        out.medium = std::max(out.medium, share);
        out.lowest = std::min(out.lowest, share);
    }
    else if (level == lowestLevel)
    {
        out.lowest = share;
        out.low = std::max(out.low, share);
        out.medium = std::max(out.medium, out.low);
    }
    return out;
}
}
