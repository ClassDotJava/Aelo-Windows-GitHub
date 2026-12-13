/** Serpent's Eye. Shared, indexed local necklace geometry. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloaccessorymotion.h"
#include "llaelochainmodel.h"
#include "llrender.h"
#include "llviewercamera.h"
#include "llviewershadermgr.h"
#include "pipeline.h"

#include <algorithm>
#include <cmath>

namespace AeloAccessoryMotion
{
namespace
{
constexpr F32 turn = 6.28318530718f;
constexpr U32 bail = AeloChain::Solver::count, stone = bail + 1, collar = stone + 1;
const LLVector3 gold(.97f, .68f, .29f);
const LLVector3 pearl(1.f, .98f, .88f);

void hoop(Model& mesh, U32 joint, F32 width, F32 height, F32 wire,
          const Frame& axis, int segments, const LLVector3& tint)
{
    constexpr int sides = 5;
    const U32 start = U32(mesh.vertices.size());
    for (int i = 0; i < segments; ++i)
    {
        const F32 angle = turn * F32(i) / F32(segments);
        const F32 u = std::cos(angle), v = std::sin(angle);
        const LLVector3 p = axis.origin + axis.x * (width * u) + axis.y * (height * v);
        LLVector3 radial = axis.x * (height * u) + axis.y * (width * v);
        radial.normalize();
        for (int j = 0; j < sides; ++j)
        {
            const F32 a = turn * F32(j) / sides;
            const LLVector3 n = radial * std::cos(a) + axis.z * std::sin(a);
            mesh.vertices.push_back({p + n * wire, n, tint, joint});
            const U32 next = start + U32((i + 1) % segments) * sides;
            const U32 here = start + U32(i) * sides;
            const U32 k = U32((j + 1) % sides);
            mesh.indices.insert(mesh.indices.end(), {here + U32(j), next + U32(j), next + k,
                                                      here + U32(j), next + k, here + k});
        }
    }
}

void facet(Model& mesh, LLVector3 a, LLVector3 b, LLVector3 c, LLVector3 tint)
{
    LLVector3 n = (b - a) % (c - a);
    n.normalize();
    for (const auto& point : {a, b, c})
    {
        mesh.indices.push_back(U32(mesh.vertices.size()));
        mesh.vertices.push_back({point, n, tint, stone});
    }
}

Model makeModel(int gem)
{
    Model mesh;
    const auto plane = [](F32 x, F32 y, F32 z)
    {
        return Frame{LLVector3(x, y, z), LLVector3::x_axis, LLVector3::y_axis, LLVector3::z_axis};
    };
    // Interleaved gold links down to the bail. The front is articulated,
    // while the neck and clasp stay seated as a continuous rear arc.
    for (U32 i = 0; i < bail; ++i)
        hoop(mesh, i, .0042f, .0077f, .00122f, plane(0, 0, 0), 10, gold);
    constexpr int links = 22;
    const auto pin = [](int i)
    {
        const F32 t = turn * .5f * F32(i) / links;
        return LLVector3(.070f * std::cos(t), .020f * std::sin(t), -.108f * std::sin(t));
    };
    for (int i = 0; i < links; ++i)
    {
        const LLVector3 a = pin(i), b = pin(i + 1);
        LLVector3 y = b - a;
        const F32 length = y.normalize();
        LLVector3 x = y % LLVector3::y_axis;
        x.normalize();
        x = x * LLQuaternion((i % 2 ? .8f : -.8f), y);
        hoop(mesh, collar, .0042f, length * .62f, .00122f, {(a + b) * .5f, x, y, x % y}, 10, gold);
    }
    hoop(mesh, collar, .005f, .005f, .0016f, plane(0, .020f, -.108f), 12, gold);
    hoop(mesh, bail, .006f, .009f, .0019f, plane(0, -.006f, 0), 16, gold);

    // Double bezel, small white stones and a brilliant cut crown. Vary the
    // facet tint in object space so the table keeps depth in flat lighting.
    hoop(mesh, stone, .024f, .032f, .0023f, plane(0, 0, 0), 32, gold);
    hoop(mesh, stone, .020f, .028f, .0016f, plane(0, 0, .002f), 32, gold);
    const LLVector3 palette[] = {{.035f, .79f, .49f}, {.94f, .075f, .22f}, {.12f, .36f, .96f}};
    const LLVector3 tint = palette[gem];
    const LLVector3 tip(0, 0, -.008f), center(0, 0, .010f);
    const auto edge = [](F32 t) { return LLVector3(.020f * std::cos(t), .028f * std::sin(t), .002f); };
    const auto table = [](F32 t) { return LLVector3(.012f * std::cos(t), .017f * std::sin(t), .009f); };
    constexpr int cuts = 16;
    for (int i = 0; i < cuts; ++i)
    {
        const F32 t = turn * F32(i) / cuts, step = turn / cuts;
        const auto a = edge(t), b = edge(t + step);
        const auto c = table(t + .5f * step), d = table(t - .5f * step);
        facet(mesh, a, b, c, tint * (i % 3 ? .6f : .98f));
        facet(mesh, a, c, d, tint * (i % 2 ? .92f : .36f));
        facet(mesh, d, c, center, tint * (.54f + .25f * std::sin(t * 3.f)));
        facet(mesh, b, a, tip, tint * .44f);
        const F32 x = .022f * std::cos(t), y = .030f * std::sin(t);
        for (int j = 0; j < 4; ++j)
        {
            const auto base = [=](int k)
            {
                const F32 angle = turn * .25f * F32(k);
                return LLVector3(x + .0024f * std::cos(angle), y + .0024f * std::sin(angle), .001f);
            };
            facet(mesh, base(j), base(j + 1), LLVector3(x, y, .004f), pearl);
        }
    }
    return mesh;
}

struct LitVertex { LLVector3 position, color; };
}

const Model& sampleModel()
{
    static std::array<Model, 3> models;
    const int gem = std::clamp(sampleGem(), 0, 2);
    auto& mesh = models[gem];
    if (mesh.vertices.empty()) mesh = makeModel(gem);
    return mesh;
}

void render()
{
    if (sampleGem() < 0 || LLPipeline::sRenderingHUDs || LLPipeline::sImpostorRender ||
        LLPipeline::sReflectionRender || LLPipeline::sShadowRender ||
        !gPipeline.hasRenderType(LLPipeline::RENDER_TYPE_AVATAR)) return;
    const auto& frames = sampleFrames();
    LLVector3 eye = LLViewerCamera::getInstance()->getOrigin() - frames[stone].origin;
    if (eye.normalize() > 24.f) return;
    const auto& model = sampleModel();
    static std::vector<LitVertex> lit;
    lit.resize(model.vertices.size());
    const LLVector3 key(.46f, -.37f, .808f);
    LLVector3 highlight = eye + key;
    highlight.normalize();
    for (std::size_t i = 0; i < lit.size(); ++i)
    {
        const auto& v = model.vertices[i];
        const auto& frame = frames[v.frame];
        LLVector3 n = frame.rotate(v.normal);
        n.normalize();
        const F32 diffuse = .40f + .62f * (std::max)(0.f, n * key);
        F32 specular = (std::max)(0.f, n * highlight);
        specular *= specular;
        specular *= specular;
        specular *= specular;
        specular *= specular;
        specular *= specular;
        lit[i] = {frame.origin + frame.rotate(v.position), v.color * diffuse + pearl * specular};
    }
    auto* previous = LLGLSLShader::sCurBoundShaderPtr;
    gGL.flush();
    LLGLDepthTest depth(GL_TRUE, GL_TRUE);
    LLGLDisable cull(GL_CULL_FACE);
    LLGLDisable blend(GL_BLEND);
    gUIProgram.bind();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    for (const auto index : model.indices)
    {
        const auto& v = lit[index];
        gGL.color4f((std::min)(1.f, v.color.mV[0]), (std::min)(1.f, v.color.mV[1]), (std::min)(1.f, v.color.mV[2]), 1.f);
        gGL.vertex3fv(v.position.mV);
    }
    gGL.end();
    gGL.flush();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    if (previous) previous->bind();
    else gUIProgram.unbind();
}
}
