// SPDX-License-Identifier: LGPL-2.1-only
#pragma once

#include "llrprigmodel.h"
#include <algorithm>
#include <atomic>
#include <limits>
#include <numeric>

namespace RPRigPreview
{
struct FitResult
{
    int poses = 0;
    int sampled = 0;
    int penetrations = 0;
    bool needsWeights = false;
    std::array<int, 3> byPose{};
};

namespace FitDetail
{
using glm::vec3;
constexpr float searchRadius = .028f;
constexpr float significantDepth = .006f;

inline vec3 position(const Surface& surface, const Vertex& vertex, const std::vector<JointPose>& pose)
{
    if (surface.skin.empty()) return vertex.position;
    vec3 point{0.f};
    float total = 0.f;
    for (const float packed : vertex.weights)
    {
        const auto bindIndex = static_cast<std::size_t>(packed);
        const float weight = packed - std::floor(packed);
        if (weight <= 0.f || bindIndex >= surface.skin.size()) continue;
        const auto& bind = surface.skin[bindIndex];
        const auto transform = bind.joint < 0 ? bind.inverseBind : pose[bind.joint].matrix * bind.inverseBind;
        point += vec3(transform * glm::vec4(vertex.position, 1.f)) * weight;
        total += weight;
    }
    return total > 0.f ? point / total : vertex.position;
}

struct Triangle
{
    vec3 a, b, c, normal, center;
};

inline vec3 closest(const Triangle& t, const vec3& point)
{
    const vec3 ab = t.b - t.a, ac = t.c - t.a, ap = point - t.a;
    const float d1 = glm::dot(ab, ap), d2 = glm::dot(ac, ap);
    if (d1 <= 0.f && d2 <= 0.f) return t.a;
    const vec3 bp = point - t.b;
    const float d3 = glm::dot(ab, bp), d4 = glm::dot(ac, bp);
    if (d3 >= 0.f && d4 <= d3) return t.b;
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.f && d1 >= 0.f && d3 <= 0.f) return t.a + (d1 / (d1 - d3)) * ab;
    const vec3 cp = point - t.c;
    const float d5 = glm::dot(ab, cp), d6 = glm::dot(ac, cp);
    if (d6 >= 0.f && d5 <= d6) return t.c;
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.f && d2 >= 0.f && d6 <= 0.f) return t.a + (d2 / (d2 - d6)) * ac;
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.f && d4 >= d3 && d5 >= d6)
        return t.b + ((d4 - d3) / (d4 - d3 + d5 - d6)) * (t.c - t.b);
    const float barycentric = 1.f / (va + vb + vc);
    return t.a + ab * (vb * barycentric) + ac * (vc * barycentric);
}

class SurfaceTree
{
public:
    void build(const ImportedModel& model, const std::vector<JointPose>& pose, const std::atomic_bool& cancel)
    {
        for (const auto& surface : model.surfaces)
        {
            if (cancel.load()) return;
            std::vector<vec3> points;
            points.reserve(surface.vertices.size());
            for (const auto& vertex : surface.vertices) points.push_back(position(surface, vertex, pose));
            for (std::size_t i = 0; i + 2 < surface.indices.size(); i += 3)
            {
                const auto& a = points[surface.indices[i]];
                const auto& b = points[surface.indices[i + 1]];
                const auto& c = points[surface.indices[i + 2]];
                const vec3 normal = glm::cross(b - a, c - a);
                const float area = glm::dot(normal, normal);
                if (!std::isfinite(area) || area < 1e-14f) continue;
                mTriangles.push_back({a, b, c, normal / std::sqrt(area), (a + b + c) / 3.f});
            }
        }
        if (!mTriangles.empty() && !cancel.load()) split(0, mTriangles.size());
    }

    bool empty() const { return mNodes.empty(); }

    bool penetrates(const vec3& point) const
    {
        float best = searchRadius * searchRadius;
        float signedDepth = 0.f;
        if (!mNodes.empty()) nearest(0, point, best, signedDepth);
        return signedDepth < -significantDepth;
    }

private:
    struct Node
    {
        vec3 min{std::numeric_limits<float>::infinity()};
        vec3 max{-std::numeric_limits<float>::infinity()};
        std::size_t begin = 0, end = 0, lower = 0, upper = 0;
    };

    std::size_t split(std::size_t begin, std::size_t end)
    {
        Node node;
        node.begin = begin;
        node.end = end;
        for (std::size_t i = begin; i < end; ++i)
        {
            const auto& t = mTriangles[i];
            node.min = glm::min(node.min, glm::min(t.a, glm::min(t.b, t.c)));
            node.max = glm::max(node.max, glm::max(t.a, glm::max(t.b, t.c)));
        }
        const auto index = mNodes.size();
        mNodes.push_back(node);
        if (end - begin <= 8) return index;
        const auto extent = node.max - node.min;
        const int axis = extent.z >= std::max(extent.x, extent.y) ? 2 : extent.y >= extent.x ? 1 : 0;
        const auto mid = begin + (end - begin) / 2;
        std::nth_element(mTriangles.begin() + begin, mTriangles.begin() + mid, mTriangles.begin() + end,
            [axis](const auto& left, const auto& right) { return left.center[axis] < right.center[axis]; });
        const auto lower = split(begin, mid);
        const auto upper = split(mid, end);
        mNodes[index].lower = lower;
        mNodes[index].upper = upper;
        return index;
    }

    static float distanceSquared(const Node& node, const vec3& point)
    {
        const auto delta = glm::max(glm::max(node.min - point, point - node.max), vec3(0.f));
        return glm::dot(delta, delta);
    }

    void nearest(std::size_t index, const vec3& point, float& best, float& signedDepth) const
    {
        const auto& node = mNodes[index];
        if (distanceSquared(node, point) >= best) return;
        if (node.lower)
        {
            auto first = node.lower, second = node.upper;
            if (distanceSquared(mNodes[first], point) > distanceSquared(mNodes[second], point)) std::swap(first, second);
            nearest(first, point, best, signedDepth);
            nearest(second, point, best, signedDepth);
            return;
        }
        for (std::size_t i = node.begin; i < node.end; ++i)
        {
            const auto& triangle = mTriangles[i];
            const auto delta = point - closest(triangle, point);
            const float distance = glm::dot(delta, delta);
            if (distance >= best) continue;
            best = distance;
            signedDepth = glm::dot(delta, triangle.normal);
        }
    }

    std::vector<Triangle> mTriangles;
    std::vector<Node> mNodes;
};
}

inline FitResult checkMeshFit(const Rig& rig, const ImportedModel& model, const ImportedModel& body, const std::atomic_bool& cancel)
{
    FitResult result;
    result.needsWeights = model.unweighted != 0 ||
        std::none_of(model.surfaces.begin(), model.surfaces.end(), [](const auto& surface) { return !surface.skin.empty(); });
    constexpr std::array motions{Motion::Stand, Motion::TPose, Motion::APose};
    constexpr std::size_t sampleBudget = 6000;
    const auto totalVertices = std::accumulate(model.surfaces.begin(), model.surfaces.end(), std::size_t(0),
        [](std::size_t size, const auto& surface) { return size + surface.vertices.size(); });
    if (!totalVertices) return result;
    std::vector<JointPose> pose;
    const std::size_t poseCount = result.needsWeights ? 1 : motions.size();
    for (std::size_t i = 0; i < poseCount && !cancel.load(); ++i)
    {
        rig.sample(motions[i], Hand::Both, 0.f, pose);
        FitDetail::SurfaceTree tree;
        tree.build(body, pose, cancel);
        if (tree.empty()) continue;
        for (const auto& surface : model.surfaces)
        {
            if (cancel.load()) return result;
            const auto size = surface.vertices.size();
            const auto samples = std::min(size, std::max(std::size_t(1), size * sampleBudget / totalVertices));
            for (std::size_t n = 0; n < samples; ++n)
            {
                const auto& vertex = surface.vertices[n * size / samples];
                const auto point = FitDetail::position(surface, vertex, pose);
                ++result.sampled;
                if (tree.penetrates(point))
                {
                    ++result.byPose[i];
                    ++result.penetrations;
                }
            }
        }
        ++result.poses;
    }
    return result;
}
}
