// SPDX-License-Identifier: LGPL-2.1-only
// The glass body of the Aelo loading ring: the avatar's own body meshes, made
// finer and smoothed into one closed figure the way the approved mockup's was
// (design/avatar-loading-2026/figure, part_ghost). Nothing of the viewer is
// used here, so the shaping can be built and tested on its own.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <unordered_map>
#include <vector>

namespace AeloGlassBody
{
struct Part
{
    const float* points = nullptr;        // x, y, z
    int stride = 3;                       // floats from one point to the next
    int count = 0;
    const int* faces = nullptr;           // three corners each
    int faceCount = 0;
    const float* weights = nullptr;       // the body's packed joint weight: joint + share of the next one
    int joints = 0;                       // joints this part moves with
    int firstJoint = 0;                   // where they start in the whole body's list
    const unsigned char* shade = nullptr; // baked shading per point, or none
};

struct Point
{
    float p[3] = {};
    float n[3] = {};
    float joint[4] = {};  // joint + share, the form the viewer's skinned shaders read
    float shade = 1.f;
};

struct Mesh
{
    std::vector<Point> points;
    std::vector<std::uint32_t> faces;
    std::vector<std::uint32_t> ends; // where each part's corners end in faces, so a part can be left out
};

namespace detail
{
struct V3
{
    double x = 0., y = 0., z = 0.;
    V3 operator+(const V3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    V3 operator-(const V3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    V3 operator*(double k) const { return {x * k, y * k, z * k}; }
    V3& operator+=(const V3& o) { x += o.x; y += o.y; z += o.z; return *this; }
};
inline V3 cross(const V3& a, const V3& b) { return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x}; }

// Up to four joints a point moves with.
struct Skin
{
    int joint[4] = {0, 0, 0, 0};
    float share[4] = {0.f, 0.f, 0.f, 0.f};
    void add(int which, float amount)
    {
        if (amount <= 0.f) return;
        int least = 0;
        for (int i = 0; i < 4; ++i)
        {
            if (share[i] > 0.f && joint[i] == which) { share[i] += amount; return; }
            if (share[i] < share[least]) least = i;
        }
        if (amount > share[least]) { joint[least] = which; share[least] = amount; }
    }
    void add(const Skin& other, float amount) { for (int i = 0; i < 4; ++i) add(other.joint[i], other.share[i] * amount); }
    void pack(float* out) const
    {
        float sum = 0.f;
        for (float s : share) sum += s;
        for (int i = 0; i < 4; ++i)
            out[i] = sum > 0.f && share[i] > 0.f ? float(joint[i]) + std::min(share[i] / sum, .999f) : 0.f;
        if (sum <= 0.f) out[0] = .999f;
    }
};

struct Raw
{
    std::vector<V3> p;
    std::vector<Skin> skin;
    std::vector<float> shade;
    std::vector<std::uint32_t> f;
};

inline std::uint64_t cell(const V3& p, double step)
{
    const auto part = [step](double v) { return std::uint64_t(std::llround(v / step) + (1ll << 20)) & 0x1fffffull; };
    return part(p.x) | part(p.y) << 21 | part(p.z) << 42;
}
inline std::uint64_t pairKey(std::uint32_t a, std::uint32_t b) { return a < b ? std::uint64_t(a) << 32 | b : std::uint64_t(b) << 32 | a; }

// Points that sit on top of one another become one, the first of them.
inline std::uint32_t weld(const std::vector<V3>& p, double step, std::vector<std::uint32_t>& one, std::vector<std::uint32_t>& first)
{
    std::unordered_map<std::uint64_t, std::uint32_t> seen;
    seen.reserve(p.size() * 2);
    one.resize(p.size());
    first.clear();
    for (std::uint32_t i = 0; i < p.size(); ++i)
    {
        const auto found = seen.emplace(cell(p[i], step), std::uint32_t(first.size()));
        if (found.second) first.push_back(i);
        one[i] = found.first->second;
    }
    return std::uint32_t(first.size());
}

// One round of Loop subdivision. Doubled points along texture seams move as one, so the skin stays closed.
inline void finer(const Raw& in, Raw& out)
{
    const std::uint32_t n = std::uint32_t(in.p.size()), faces = std::uint32_t(in.f.size() / 3);
    std::vector<std::uint32_t> one, first;
    const std::uint32_t m = weld(in.p, 1e-5, one, first);
    std::vector<V3> V(m);
    for (std::uint32_t g = 0; g < m; ++g) V[g] = in.p[first[g]];

    struct Edge { std::uint32_t a, b, count; V3 other; };
    std::vector<Edge> edges;
    std::unordered_map<std::uint64_t, std::uint32_t> groupEdge, pointEdge;
    groupEdge.reserve(faces * 3);
    pointEdge.reserve(faces * 3);
    std::vector<std::uint32_t> ends, group, corner(faces * 3); // per new point: its two ends, and the edge it sits on
    for (std::uint32_t f = 0; f < faces; ++f)
    {
        for (int c = 0; c < 3; ++c)
        {
            const std::uint32_t i = in.f[f * 3 + c], j = in.f[f * 3 + (c + 1) % 3], k = in.f[f * 3 + (c + 2) % 3];
            const std::uint32_t a = std::min(one[i], one[j]), b = std::max(one[i], one[j]);
            const auto found = groupEdge.emplace(pairKey(a, b), std::uint32_t(edges.size()));
            if (found.second) edges.push_back({a, b, 0, {}});
            auto& edge = edges[found.first->second];
            ++edge.count;
            edge.other += V[one[k]];
            const auto point = pointEdge.emplace(pairKey(i, j), std::uint32_t(group.size()));
            if (point.second)
            {
                ends.push_back(std::min(i, j));
                ends.push_back(std::max(i, j));
                group.push_back(found.first->second);
            }
            corner[f * 3 + c] = n + point.first->second;
        }
    }

    std::vector<V3> around(m), rimAround(m);
    std::vector<int> valence(m, 0), rim(m, 0);
    for (const auto& edge : edges)
    {
        around[edge.a] += V[edge.b]; around[edge.b] += V[edge.a];
        ++valence[edge.a]; ++valence[edge.b];
        if (edge.count != 1) continue;
        rimAround[edge.a] += V[edge.b]; rimAround[edge.b] += V[edge.a];
        ++rim[edge.a]; ++rim[edge.b];
    }
    std::vector<V3> W(m);
    for (std::uint32_t g = 0; g < m; ++g)
    {
        const double k = valence[g], turn = .375 + .25 * std::cos(6.283185307179586 / std::max(k, 3.));
        const double beta = (.625 - turn * turn) / std::max(k, 1.);
        W[g] = rim[g] == 2 ? V[g] * .75 + rimAround[g] * .125 : rim[g] > 0 ? V[g] : V[g] * (1. - k * beta) + around[g] * beta;
    }

    const std::uint32_t added = std::uint32_t(group.size());
    out.p.resize(n + added);
    out.skin.resize(n + added);
    out.shade.resize(n + added);
    for (std::uint32_t i = 0; i < n; ++i)
    {
        out.p[i] = W[one[i]];
        out.skin[i] = in.skin[i];
        out.shade[i] = in.shade[i];
    }
    for (std::uint32_t e = 0; e < added; ++e)
    {
        const auto& edge = edges[group[e]];
        out.p[n + e] = edge.count == 2 ? (V[edge.a] + V[edge.b]) * .375 + edge.other * .125 : (V[edge.a] + V[edge.b]) * .5;
        const std::uint32_t i = ends[e * 2], j = ends[e * 2 + 1];
        Skin skin;
        skin.add(in.skin[i], .5f);
        skin.add(in.skin[j], .5f);
        out.skin[n + e] = skin;
        out.shade[n + e] = .5f * (in.shade[i] + in.shade[j]);
    }
    out.f.clear();
    out.f.reserve(std::size_t(faces) * 12);
    for (std::uint32_t f = 0; f < faces; ++f)
    {
        const std::uint32_t a = corner[f * 3], b = corner[f * 3 + 1], c = corner[f * 3 + 2];
        const std::uint32_t tri[12] = {in.f[f * 3], a, c, in.f[f * 3 + 1], b, a, in.f[f * 3 + 2], c, b, a, b, c};
        out.f.insert(out.f.end(), tri, tri + 12);
    }
}

inline void read(const Part& part, Raw& raw)
{
    raw.p.resize(part.count);
    raw.skin.assign(part.count, Skin{});
    raw.shade.assign(part.count, 1.f);
    const int last = std::max(part.joints, 1) - 1;
    for (int i = 0; i < part.count; ++i)
    {
        const float* p = part.points + std::size_t(i) * part.stride;
        raw.p[i] = {p[0], p[1], p[2]};
        const float w = part.weights && std::isfinite(part.weights[i]) ? std::min(std::max(part.weights[i], 0.f), float(last)) : 0.f;
        const int joint = int(w);
        const float next = joint < last ? w - float(joint) : 0.f;
        raw.skin[i].add(part.firstJoint + joint, 1.f - next);
        raw.skin[i].add(part.firstJoint + joint + 1, next);
        if (part.shade) raw.shade[i] = float(part.shade[i]) / 255.f;
    }
    raw.f.clear();
    raw.f.reserve(std::size_t(part.faceCount) * 3);
    for (int f = 0; f < part.faceCount; ++f)
    {
        const int* c = part.faces + std::size_t(f) * 3;
        if (c[0] < 0 || c[1] < 0 || c[2] < 0 || c[0] >= part.count || c[1] >= part.count || c[2] >= part.count) continue;
        raw.f.push_back(std::uint32_t(c[0])); raw.f.push_back(std::uint32_t(c[1])); raw.f.push_back(std::uint32_t(c[2]));
    }
}
} // namespace detail

// keep(x, y, z) says how much smoothing a point takes: 1 for all of it, .1 where
// the shape must stay (hands, the face). With shaped false the parts come back
// as they are, only joined: the avatar's own body, for skin that is on its way.
template <class Keep>
bool build(const Part* parts, int count, Keep&& keep, Mesh& mesh, bool shaped = true)
{
    using namespace detail;
    Raw all;
    std::vector<std::size_t> rawEnds(std::size_t(std::max(count, 0)), 0);
    for (int i = 0; i < count; ++i)
    {
        const Part& part = parts[i];
        rawEnds[std::size_t(i)] = all.f.size();
        if (!part.points || !part.faces || part.count <= 0 || part.faceCount <= 0 || part.stride < 3) continue;
        Raw raw, fine;
        read(part, raw);
        if (shaped) finer(raw, fine);
        const Raw& use = shaped ? fine : raw;
        const std::uint32_t base = std::uint32_t(all.p.size());
        all.p.insert(all.p.end(), use.p.begin(), use.p.end());
        all.skin.insert(all.skin.end(), use.skin.begin(), use.skin.end());
        all.shade.insert(all.shade.end(), use.shade.begin(), use.shade.end());
        for (std::uint32_t index : use.f) all.f.push_back(base + index);
        rawEnds[std::size_t(i)] = all.f.size();
    }
    if (all.p.empty() || all.f.empty()) return false;

    std::vector<std::uint32_t> one, first;
    const std::uint32_t m = weld(all.p, shaped ? 4e-4 : 1e-5, one, first);
    std::vector<V3> P(m);
    for (std::uint32_t g = 0; g < m; ++g) P[g] = all.p[first[g]];
    std::vector<std::uint32_t> faces;
    faces.reserve(all.f.size());
    std::vector<std::uint32_t> ends(rawEnds.size(), 0);
    std::size_t ended = 0;
    for (std::size_t f = 0; f + 2 < all.f.size(); f += 3)
    {
        while (ended < rawEnds.size() && f >= rawEnds[ended]) ends[ended++] = std::uint32_t(faces.size());
        const std::uint32_t a = one[all.f[f]], b = one[all.f[f + 1]], c = one[all.f[f + 2]];
        if (a == b || b == c || a == c) continue;
        faces.push_back(a); faces.push_back(b); faces.push_back(c);
    }
    while (ended < rawEnds.size()) ends[ended++] = std::uint32_t(faces.size());
    if (faces.empty()) return false;

    if (shaped)
    {
        std::vector<std::uint64_t> edges;
        edges.reserve(faces.size());
        for (std::size_t f = 0; f < faces.size(); f += 3)
            for (int c = 0; c < 3; ++c) edges.push_back(pairKey(faces[f + c], faces[f + (c + 1) % 3]));
        std::sort(edges.begin(), edges.end());
        edges.erase(std::unique(edges.begin(), edges.end()), edges.end());
        std::vector<double> valence(m, 0.), hold(m);
        for (std::uint64_t edge : edges) { valence[edge >> 32] += 1.; valence[edge & 0xffffffffull] += 1.; }
        for (std::uint32_t g = 0; g < m; ++g) hold[g] = double(keep(float(P[g].x), float(P[g].y), float(P[g].z)));
        std::vector<V3> sum(m);
        const auto pass = [&](double amount)
        {
            std::fill(sum.begin(), sum.end(), V3{});
            for (std::uint64_t edge : edges)
            {
                const std::uint32_t a = std::uint32_t(edge >> 32), b = std::uint32_t(edge & 0xffffffffull);
                sum[a] += P[b];
                sum[b] += P[a];
            }
            for (std::uint32_t g = 0; g < m; ++g)
                if (valence[g] > 0.) P[g] += (sum[g] * (1. / valence[g]) - P[g]) * (amount * hold[g]);
        };
        // Out and back in fourteen times takes the folds away without shrinking it; three more settle it.
        for (int i = 0; i < 14; ++i) { pass(.55); pass(-.57); }
        for (int i = 0; i < 3; ++i) pass(.5 * .8);
    }

    std::vector<V3> normal(m);
    for (std::size_t f = 0; f < faces.size(); f += 3)
    {
        const V3 n = cross(P[faces[f + 1]] - P[faces[f]], P[faces[f + 2]] - P[faces[f]]);
        normal[faces[f]] += n; normal[faces[f + 1]] += n; normal[faces[f + 2]] += n;
    }
    mesh.points.resize(m);
    for (std::uint32_t g = 0; g < m; ++g)
    {
        Point& point = mesh.points[g];
        const V3 n = normal[g];
        const double length = std::max(std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z), 1e-12);
        point.p[0] = float(P[g].x); point.p[1] = float(P[g].y); point.p[2] = float(P[g].z);
        point.n[0] = float(n.x / length); point.n[1] = float(n.y / length); point.n[2] = float(n.z / length);
        all.skin[first[g]].pack(point.joint);
        point.shade = all.shade[first[g]];
    }
    mesh.faces = std::move(faces);
    mesh.ends = std::move(ends);
    return true;
}

inline float ramp(float x, float a, float b)
{
    const float t = std::min(std::max((x - a) / (b - a), 0.f), 1.f);
    return t * t * (3.f - 2.f * t);
}
}
