// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <string_view>
#include <vector>

namespace AurexaFootwear
{
enum class Kind { Unknown, Loading, Barefoot, System, Heel, Boot, Sneaker, Sandal, Flat };

struct Sample
{
    float forward;  // Units of the current skeleton's foot length.
    float side;
    float up;
};

struct Shape
{
    std::array<std::vector<Sample>, 2> feet;
    std::array<bool, 2> anchored{};
    std::array<bool, 2> weighted{};
    bool rigged = false;
    std::size_t outside = 0;
};

struct Scan
{
    std::vector<Shape> shapes;
    std::array<float, 2> footLength{};
    bool partial = false;
    bool systemShoes = false;
    bool bareFeetVisible = false;
};

struct Foot
{
    Kind kind = Kind::Unknown;
    float confidence = 0.f;
    float heel = 0.f;
    float platform = 0.f;
    float shaft = 0.f;
    bool covered = false;
    bool rigged = false;
    std::size_t samples = 0;
};

using Result = std::array<Foot, 2>;

inline std::string_view label(Kind kind)
{
    switch (kind)
    {
    case Kind::Loading: return "Waiting for mesh";
    case Kind::Barefoot: return "Barefoot";
    case Kind::System: return "System shoes";
    case Kind::Heel: return "Heels";
    case Kind::Boot: return "Boots";
    case Kind::Sneaker: return "Sneakers";
    case Kind::Sandal: return "Sandals";
    case Kind::Flat: return "Flats";
    case Kind::Unknown: return "Unknown";
    }
    return "Unknown";
}

inline float percentile(std::vector<float>& values, std::size_t percent)
{
    const auto middle = values.begin() + static_cast<std::ptrdiff_t>((values.size() - 1) * percent / 100);
    std::nth_element(values.begin(), middle, values.end());
    return *middle;
}

inline Foot measure(const Shape& shape, std::size_t side, float length)
{
    const auto& points = shape.feet[side];
    if (points.size() < 10 || !std::isfinite(length) || length <= 0.f) return {};
    const auto totalFeet = points.size() + shape.feet[1 - side].size();
    if (shape.outside > totalFeet || (shape.rigged && !shape.weighted[side])) return {};

    std::vector<float> toes, heels, height;
    for (const auto& point : points)
    {
        if (point.forward >= .62f && point.forward <= 1.55f) toes.push_back(point.up);
        if (point.forward < .35f) heels.push_back(point.up);
        if (std::abs(point.side) < .8f) height.push_back(point.up);
    }
    if (toes.size() < 3 || heels.size() < 3 || height.empty()) return {};
    const float sole = percentile(toes, 10);
    const float heelSeat = percentile(heels, 70);
    const float toeTop = percentile(toes, 75);
    const float upper = percentile(height, 90);
    const float ankleTop = std::max(0.f, upper);
    const float rise = std::max(0.f, heelSeat - toeTop);
    const float belowToe = std::max(0.f, -sole);
    // When there are no sole or upper samples below the ankle, a leg-only
    // garment may overlap this region without actually enclosing the foot.
    if (belowToe < .04f || toeTop - sole < .025f) return {};

    Foot foot;
    foot.samples = points.size();
    foot.rigged = shape.rigged;
    foot.heel = rise * length;
    foot.platform = std::max(0.f, std::min(-sole, toeTop - sole)) * length;
    foot.shaft = ankleTop * length;
    foot.covered = toeTop - sole >= .21f;
    const bool strong = shape.anchored[side] || shape.weighted[side];
    foot.confidence = strong ? .78f : .57f;
    if (ankleTop >= 1.1f) foot.kind = Kind::Boot;
    else if (rise >= .20f) foot.kind = Kind::Heel;
    else if (toeTop - sole < .15f) foot.kind = Kind::Sandal;
    else if (belowToe >= .22f && foot.covered) foot.kind = Kind::Sneaker;
    else foot.kind = Kind::Flat;
    return foot;
}

inline Result classify(const Scan& scan)
{
    Result result;
    for (std::size_t side = 0; side < result.size(); ++side)
    {
        auto& foot = result[side];
        for (const auto& shape : scan.shapes)
        {
            const auto candidate = measure(shape, side, scan.footLength[side]);
            if (candidate.confidence > foot.confidence ||
                (candidate.confidence == foot.confidence && candidate.samples > foot.samples)) foot = candidate;
        }
        if (foot.kind != Kind::Unknown) continue;
        if (scan.systemShoes) foot = {Kind::System, .90f};
        else if (scan.partial) foot.kind = Kind::Loading;
        else if (scan.bareFeetVisible) foot = {Kind::Barefoot, .80f};
    }
    return result;
}
}
