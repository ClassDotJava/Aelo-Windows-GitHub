// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include <algorithm>
#include <numeric>
#include <vector>

// Lining objects up, as numbers only: where each one reaches along one
// direction, and how far each has to go.
namespace AeloAlignPolicy
{
struct Span { double low = 0., high = 0.; };
enum class Edge { Low, Middle, High };

inline double at(const Span& span, Edge edge)
{
    return edge == Edge::Low ? span.low : edge == Edge::High ? span.high : (span.low + span.high) * .5;
}

// How far each one goes so they share an edge or a middle. key: the one that
// stays while the others come to it; -1 lines them up on the group itself
// (its lowest edge, its highest, or the middle of all it covers).
inline std::vector<double> line(const std::vector<Span>& spans, Edge edge, int key = -1)
{
    std::vector<double> moves(spans.size(), 0.);
    if (spans.size() < 2) return moves;
    Span all = spans.front();
    for (const auto& span : spans)
    {
        all.low = std::min(all.low, span.low);
        all.high = std::max(all.high, span.high);
    }
    const double target = key >= 0 && key < int(spans.size()) ? at(spans[size_t(key)], edge) : at(all, edge);
    for (size_t i = 0; i < spans.size(); ++i) moves[i] = target - at(spans[i], edge);
    return moves;
}

// Even gaps between neighbours. The two at the ends stay; the rest keep their
// order and share out the room between them (they overlap evenly when there
// is not enough of it).
inline std::vector<double> spread(const std::vector<Span>& spans)
{
    std::vector<double> moves(spans.size(), 0.);
    if (spans.size() < 3) return moves;
    std::vector<size_t> order(spans.size());
    std::iota(order.begin(), order.end(), size_t(0));
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) {
        return at(spans[a], Edge::Middle) < at(spans[b], Edge::Middle);
    });
    const Span& first = spans[order.front()];
    const Span& last = spans[order.back()];
    double filled = 0.;
    for (size_t i = 1; i + 1 < order.size(); ++i) filled += spans[order[i]].high - spans[order[i]].low;
    const double gap = (last.low - first.high - filled) / double(order.size() - 1);
    double cursor = first.high + gap;
    for (size_t i = 1; i + 1 < order.size(); ++i)
    {
        const Span& span = spans[order[i]];
        moves[order[i]] = cursor - span.low;
        cursor += span.high - span.low + gap;
    }
    return moves;
}
}
