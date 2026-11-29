// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"

#include "llrprigformats.h"

#include "llagent.h"
#include "lldaeloader.h"
#include "gltf/llgltfloader.h"
#include "llfile.h"
#include "lljoint.h"
#include "llmodel.h"
#include "llmodelloader.h"
#include "llskinningutil.h"
#include "llviewercontrol.h"
#include "llvoavatarself.h"
#include "glm/gtc/type_ptr.hpp"

#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <unordered_map>

namespace RPRigPreview
{
namespace
{
constexpr std::size_t maxVertices = 1000000;

glm::mat4 toGlm(const LLMatrix4a& matrix) { return glm::make_mat4(matrix.getF32ptr()); }
glm::mat4 toGlm(const LLMatrix4& matrix) { return glm::make_mat4(&matrix.mMatrix[0][0]); }

// What the uploader's loader needs to stay alive until it reports back.
struct Job
{
    JointTransformMap transforms;
    JointNameSet fromNodes;
    std::map<std::string, std::string, std::less<>> aliases;
    std::vector<LLJointData> skeleton;
    LoadDone done;
    Rig rig;
    std::string format;
    std::atomic<U32> state{0};
};

std::string loadError(U32 state, const std::string& format)
{
    switch (state)
    {
        case LLModelLoader::ERROR_MATERIALS: return "This model has more than 8 materials on one object. Combine some, then export again.";
        case LLModelLoader::ERROR_NEED_MORE_MEMORY: return "This model is too large to read. Try a lighter version.";
        case LLModelLoader::ERROR_INVALID_FILE:
        case LLModelLoader::ERROR_FILE_VERSION_INVALID: return "This isn't a " + format + " file Second Life can read. Export it again.";
        case LLModelLoader::ERROR_OUT_OF_RANGE: return "Part of this model is out of range for Second Life (too many vertices on one material).";
        default:
            if (state >= LLModelLoader::ERROR_MODEL)
                return "Upload Model would refuse this file. Open it in Build > Upload > Model for the exact reason.";
            return "This " + format + " couldn't be read. Export it again from your modeling tool.";
    }
}

// Which way the file's skeleton faces, and its size, against Second Life's.
void checkSkeleton(const Rig& rig, const std::vector<std::pair<int, glm::vec3>>& file, ImportedModel& out)
{
    const auto rest = restPose(rig);
    std::vector<glm::vec3> mine, theirs;
    std::set<int> seen;
    for (const auto& [joint, position] : file)
    {
        if (rig.joints()[std::size_t(joint)].volume || !seen.insert(joint).second) continue;
        mine.push_back(rest[std::size_t(joint)].position);
        theirs.push_back(position);
    }
    if (mine.size() < 6) return;
    glm::vec3 a(0.f), b(0.f);
    for (std::size_t i = 0; i < mine.size(); ++i) { a += mine[i]; b += theirs[i]; }
    a /= float(mine.size());
    b /= float(mine.size());
    float spreadMine = 0.f, spreadTheirs = 0.f;
    for (std::size_t i = 0; i < mine.size(); ++i)
    {
        spreadMine += glm::dot(mine[i] - a, mine[i] - a);
        spreadTheirs += glm::dot(theirs[i] - b, theirs[i] - b);
    }
    if (spreadMine < 1e-4f || spreadTheirs < 1e-8f) return;
    const float size = std::sqrt(spreadTheirs / spreadMine);
    if (size > 2.f || size < .5f)
        out.problems.push_back(llformat("The skeleton is about %.3g times Second Life's size. Export in metres with scale 1, "
                                        "or apply the armature's scale before exporting.", size));
    float best = 0.f, straight = 0.f;
    int bestTurn = 0;
    for (int turn = 0; turn < 4; ++turn)
    {
        const float angle = float(turn) * F_PI_BY_TWO, c = std::cos(angle), s = std::sin(angle);
        float error = 0.f;
        for (std::size_t i = 0; i < mine.size(); ++i)
        {
            const glm::vec3 q = (theirs[i] - b) / size;
            const glm::vec3 d = glm::vec3(c * q.x - s * q.y, s * q.x + c * q.y, q.z) - (mine[i] - a);
            error += glm::dot(d, d);
        }
        if (turn == 0) straight = error;
        if (turn == 0 || error < best) { best = error; bestTurn = turn; }
    }
    if (bestTurn != 0 && best < straight * .5f)
    {
        static const char* const facing[] = {"", "faces its right side", "faces backwards", "faces its left side"};
        out.problems.push_back(std::string("It ") + facing[bestTurn] + " and will look the same after upload. Turn the "
                               "armature and mesh to face +X, then apply the rotation and export again.");
    }
}

ImportedModel convert(LLModelLoader::scene& scene, LLModelLoader::model_list& models, Job& job)
{
    ImportedModel out;
    out.format = job.format;
    if (job.state >= LLModelLoader::ERROR_PARSING || models.empty() || scene.empty())
    {
        out.error = job.state >= LLModelLoader::ERROR_PARSING ? loadError(job.state, job.format)
            : "No meshes were found in this " + job.format + ".";
        return out;
    }
    const Rig& rig = job.rig;
    const auto rest = restPose(rig);
    std::set<const LLModel*> riggedSeen;
    std::set<int> bonesUsed;
    std::vector<std::pair<int, glm::vec3>> fileJoints;
    std::map<std::string, std::size_t> unknownBones;
    std::size_t vertexCount = 0;
    bool first = true, tooManyBones = false;
    for (auto& [placement, instances] : scene)
    {
        for (auto& instance : instances)
        {
            LLModel* model = instance.mModel.get();
            if (!model) continue;
            const auto& skin = model->mSkinInfo;
            const bool skinned = !skin.mJointNames.empty() && !model->mSkinWeights.empty();
            // A rigged mesh sits on the avatar the same way wherever it is placed.
            if (skinned && !riggedSeen.insert(model).second) continue;
            out.materials += model->mMaterialList.size();
            out.rigged |= skinned;
            const glm::mat4 place = skinned ? toGlm(skin.mBindShapeMatrix) : toGlm(instance.mTransform);
            const glm::mat3 turnNormal = glm::transpose(glm::inverse(glm::mat3(place)));
            std::vector<SkinJoint> joints;
            if (skinned)
            {
                for (std::size_t i = 0; i < skin.mJointNames.size(); ++i)
                {
                    SkinJoint joint;
                    joint.name = skin.mJointNames[i];
                    joint.joint = rig.find(joint.name);
                    if (i < skin.mInvBindMatrix.size()) joint.inverseBind = toGlm(skin.mInvBindMatrix[i]);
                    if (joint.joint >= 0)
                    {
                        fileJoints.emplace_back(joint.joint, glm::vec3(glm::inverse(joint.inverseBind)[3]));
                        if (i < skin.mAlternateBindMatrix.size())
                        {
                            const glm::vec3 local(toGlm(skin.mAlternateBindMatrix[i])[3]);
                            if (glm::distance(local, rig.joints()[std::size_t(joint.joint)].position) > .0001f)
                                out.jointPositions.emplace_back(joint.joint, local);
                        }
                    }
                    joints.push_back(std::move(joint));
                }
            }
            for (S32 f = 0; f < model->getNumVolumeFaces(); ++f)
            {
                const LLVolumeFace& face = model->getVolumeFace(f);
                if (face.mNumVertices <= 0 || face.mNumIndices < 3) continue;
                vertexCount += std::size_t(face.mNumVertices);
                if (vertexCount > maxVertices)
                {
                    out.error = "This model has more than a million vertices, too many to preview.";
                    return out;
                }
                Surface surface;
                surface.vertices.resize(std::size_t(face.mNumVertices));
                surface.unweighted.assign(std::size_t(face.mNumVertices), 0);
                std::vector<int> remap(joints.size(), -1);
                std::vector<SkinJoint> used;
                const auto use = [&](std::size_t original) -> float
                {
                    if (remap[original] < 0)
                    {
                        remap[original] = int(used.size());
                        used.push_back(joints[original]);
                    }
                    return float(remap[original]);
                };
                for (S32 v = 0; v < face.mNumVertices; ++v)
                {
                    auto& vertex = surface.vertices[std::size_t(v)];
                    const F32* p = face.mPositions[v].getF32ptr();
                    vertex.position = glm::vec3(place * glm::vec4(p[0], p[1], p[2], 1.f));
                    if (face.mNormals)
                    {
                        const F32* n = face.mNormals[v].getF32ptr();
                        const glm::vec3 normal = turnNormal * glm::vec3(n[0], n[1], n[2]);
                        vertex.normal = glm::dot(normal, normal) > 1e-12f ? glm::normalize(normal) : glm::vec3(0.f, 0.f, 1.f);
                    }
                    if (face.mTexCoords) vertex.uv = glm::vec2(face.mTexCoords[v].mV[0], face.mTexCoords[v].mV[1]);
                    out.boundsMin = first ? vertex.position : glm::min(out.boundsMin, vertex.position);
                    out.boundsMax = first ? vertex.position : glm::max(out.boundsMax, vertex.position);
                    first = false;
                    if (!skinned) continue;
                    // The same per-vertex weights Upload Model sends, keeping the four largest.
                    const auto& influences = model->getJointInfluences(LLVector3(p[0], p[1], p[2]));
                    std::vector<std::pair<float, std::size_t>> kept;
                    for (const auto& influence : influences)
                    {
                        if (influence.mJointIdx < 0 || std::size_t(influence.mJointIdx) >= joints.size() || influence.mWeight <= 0.f) continue;
                        const auto& joint = joints[std::size_t(influence.mJointIdx)];
                        if (joint.joint < 0) { ++unknownBones[joint.name]; continue; } // the uploader leaves these out
                        kept.emplace_back(influence.mWeight, std::size_t(influence.mJointIdx));
                    }
                    std::sort(kept.begin(), kept.end(), [](const auto& l, const auto& r) { return l.first > r.first; });
                    if (kept.size() > 4) kept.resize(4);
                    float sum = 0.f;
                    for (const auto& [weight, joint] : kept) sum += weight;
                    if (kept.empty() || sum <= 0.f)
                    {
                        surface.unweighted[std::size_t(v)] = 1;
                        const auto anchor = std::find_if(joints.begin(), joints.end(), [](const auto& joint) { return joint.joint >= 0; });
                        if (anchor != joints.end()) vertex.weights[0] = use(std::size_t(anchor - joints.begin())) + .9999f;
                        continue;
                    }
                    for (std::size_t w = 0; w < kept.size(); ++w)
                        vertex.weights[w] = use(kept[w].second) + std::min(.9999f, kept[w].first / sum);
                }
                if (skinned)
                {
                    if (used.size() > LL_MAX_JOINTS_PER_MESH_OBJECT)
                    {
                        // Too many bones for Second Life: show it at rest and say why.
                        tooManyBones = true;
                        for (auto& vertex : surface.vertices) vertex.weights = {};
                        used.clear();
                    }
                    for (const auto& joint : used) bonesUsed.insert(joint.joint);
                    surface.skin = std::move(used);
                }
                surface.indices.assign(face.mIndices, face.mIndices + face.mNumIndices);
                surface.indices.resize(surface.indices.size() / 3 * 3);
                out.triangles += surface.indices.size() / 3;
                out.surfaces.push_back(std::move(surface));
            }
        }
    }
    out.vertices = vertexCount;
    out.bonesUsed = bonesUsed.size();
    if (out.surfaces.empty()) { out.error = "No meshes were found in this " + job.format + "."; return out; }
    if (tooManyBones)
        out.problems.push_back(llformat("Part of this mesh is weighted to more than %d bones, the most Second Life allows on one "
                                        "mesh. Split it into two objects, or remove weights from bones it doesn't need.",
                                        LL_MAX_JOINTS_PER_MESH_OBJECT));
    if (out.materials > 8 * std::max<std::size_t>(1, out.surfaces.size()))
        out.problems.push_back("Some objects have more than 8 materials.");
    for (const auto& [name, count] : unknownBones)
        out.notes.push_back(llformat("\"%s\" isn't a Second Life bone. %zu vertices use it; the uploader ignores those weights, "
                                     "so this preview does too.", name.c_str(), count));
    std::size_t unweighted = 0;
    for (const auto& surface : out.surfaces)
        unweighted += std::size_t(std::count(surface.unweighted.begin(), surface.unweighted.end(), std::uint8_t(1)));
    out.unweighted = unweighted;
    if (out.rigged) checkSkeleton(rig, fileJoints, out);
    return out;
}
}

std::string formatOf(const std::string& path)
{
    std::string lower = path;
    LLStringUtil::toLower(lower);
    const auto ends = [&](const char* suffix) { return lower.size() >= strlen(suffix) && lower.compare(lower.size() - strlen(suffix), std::string::npos, suffix) == 0; };
    if (ends(".dae")) return "DAE";
    if (ends(".glb")) return "GLB";
    if (ends(".gltf")) return "glTF";
    if (ends(".obj")) return "OBJ";
    return {};
}

bool loadWithUploader(const std::string& path, const Rig& standard, LoadDone done)
{
    const auto format = formatOf(path);
    if ((format != "DAE" && format != "GLB" && format != "glTF") || !isAgentAvatarValid() || standard.joints().empty()) return false;
    auto job = std::make_unique<Job>();
    job->done = std::move(done);
    job->rig = standard;
    job->format = format;
    job->aliases = standard.aliases();
    // The loader calls these on its own thread. Nothing here touches your avatar:
    // joint positions arrive in the model's skin, and textures aren't needed.
    const auto loaded = [](LLModelLoader::scene& scene, LLModelLoader::model_list& models, S32, void* opaque)
    {
        std::unique_ptr<Job> owned(static_cast<Job*>(opaque));
        owned->done(convert(scene, models, *owned));
    };
    const auto lookup = [](const std::string&, void*) -> LLJoint* { return nullptr; };
    const auto textures = [](LLImportMaterial&, void*) -> U32 { return 0; };
    const auto state = [](U32 value, void* opaque) { static_cast<Job*>(opaque)->state = value; };
    LLModelLoader* loader = nullptr;
    if (format == "DAE")
    {
        loader = new LLDAELoader(path, LLModel::LOD_HIGH, loaded, lookup, textures, state, job.get(), job->transforms,
            job->fromNodes, job->aliases, LLSkinningUtil::getMaxJointCount(), gSavedSettings.getU32("ImporterModelLimit"),
            0, gSavedSettings.getBOOL("ImporterPreprocessDAE"));
    }
    else
    {
        gAgentAvatarp->getJointMatricesAndHierarhy(job->skeleton);
        loader = new LLGLTFLoader(path, LLModel::LOD_HIGH, loaded, lookup, textures, state, job.get(), job->transforms,
            job->fromNodes, job->aliases, LLSkinningUtil::getMaxJointCount(), gSavedSettings.getU32("ImporterModelLimit"),
            0, job->skeleton);
    }
    loader->mTrySLM = false;
    job.release(); // owned by the callback from here
    loader->start();
    return true;
}

ImportedModel importObj(const std::string& path, const std::atomic_bool& cancelled)
{
    ImportedModel out;
    out.format = "OBJ";
    llifstream input(path, std::ios::binary | std::ios::ate);
    if (!input) { out.error = "This OBJ couldn't be opened."; return out; }
    const auto bytes = input.tellg();
    if (bytes <= 0 || bytes > std::streamoff(96 * 1024 * 1024)) { out.error = "Choose an OBJ under 96 MB."; return out; }
    input.seekg(0);
    std::vector<glm::vec3> positions, normals;
    std::vector<glm::vec2> uvs;
    struct Key { int v, t, n; bool operator==(const Key& o) const { return v == o.v && t == o.t && n == o.n; } };
    struct Hash { std::size_t operator()(const Key& k) const { return std::size_t(k.v) * 73856093u ^ std::size_t(k.t) * 19349663u ^ std::size_t(k.n) * 83492791u; } };
    Surface surface;
    std::unordered_map<Key, std::uint16_t, Hash> index;
    std::set<std::string> materials;
    // OBJ is Y-up with the front facing +Z; Second Life is Z-up facing +X.
    const auto toSL = [](float x, float y, float z) { return glm::vec3(z, x, y); };
    const auto flush = [&]()
    {
        if (!surface.indices.empty())
        {
            out.triangles += surface.indices.size() / 3;
            out.surfaces.push_back(std::move(surface));
        }
        surface = {};
        index.clear();
    };
    const auto resolve = [](int i, std::size_t count) { return i > 0 ? i - 1 : i < 0 ? int(count) + i : -1; };
    std::string line;
    std::size_t lines = 0;
    while (std::getline(input, line))
    {
        if ((++lines & 4095) == 0 && cancelled) { out.error = "Load cancelled."; return out; }
        std::istringstream words(line);
        std::string kind;
        words >> kind;
        if (kind == "v") { float x = 0, y = 0, z = 0; words >> x >> y >> z; positions.push_back(toSL(x, y, z)); }
        else if (kind == "vn") { float x = 0, y = 0, z = 0; words >> x >> y >> z; normals.push_back(toSL(x, y, z)); }
        else if (kind == "vt") { float u = 0, v = 0; words >> u >> v; uvs.emplace_back(u, v); }
        else if (kind == "usemtl") { std::string name; words >> name; materials.insert(name); flush(); }
        else if (kind == "f")
        {
            // A surface holds at most 65535 vertices; start a new one between faces.
            if (surface.vertices.size() > 65000) flush();
            std::vector<std::uint16_t> corners;
            std::string token;
            while (words >> token)
            {
                Key key{-1, -1, -1};
                std::istringstream parts(token);
                std::string part;
                for (int slot = 0; slot < 3 && std::getline(parts, part, '/'); ++slot)
                {
                    if (part.empty()) continue;
                    const int value = std::atoi(part.c_str());
                    (slot == 0 ? key.v : slot == 1 ? key.t : key.n) =
                        resolve(value, slot == 0 ? positions.size() : slot == 1 ? uvs.size() : normals.size());
                }
                if (key.v < 0 || std::size_t(key.v) >= positions.size()) { out.error = "This OBJ has a face that points past its vertices."; return out; }
                auto found = index.find(key);
                if (found == index.end())
                {
                    if (surface.vertices.size() >= 65535) { out.error = "One face of this OBJ is too large."; return out; }
                    Vertex vertex;
                    vertex.position = positions[std::size_t(key.v)];
                    if (key.n >= 0 && std::size_t(key.n) < normals.size()) vertex.normal = normals[std::size_t(key.n)];
                    if (key.t >= 0 && std::size_t(key.t) < uvs.size()) vertex.uv = uvs[std::size_t(key.t)];
                    found = index.emplace(key, std::uint16_t(surface.vertices.size())).first;
                    surface.vertices.push_back(vertex);
                }
                corners.push_back(found->second);
            }
            for (std::size_t i = 2; i < corners.size(); ++i)
            {
                surface.indices.push_back(corners[0]);
                surface.indices.push_back(corners[i - 1]);
                surface.indices.push_back(corners[i]);
            }
            if (out.triangles + surface.indices.size() / 3 > 2000000) { out.error = "This OBJ has too many faces to preview."; return out; }
        }
    }
    flush();
    if (out.surfaces.empty()) { out.error = "No faces were found in this OBJ."; return out; }
    bool first = true;
    for (auto& s : out.surfaces)
    {
        // Faces without normals get smooth ones from their triangles.
        bool missing = false;
        for (const auto& v : s.vertices) missing |= glm::dot(v.normal, v.normal) < 1e-12f;
        if (missing)
        {
            for (auto& v : s.vertices) v.normal = glm::vec3(0.f);
            for (std::size_t i = 0; i + 2 < s.indices.size(); i += 3)
            {
                auto& a = s.vertices[s.indices[i]]; auto& b = s.vertices[s.indices[i + 1]]; auto& c = s.vertices[s.indices[i + 2]];
                const glm::vec3 n = glm::cross(b.position - a.position, c.position - a.position);
                a.normal += n; b.normal += n; c.normal += n;
            }
        }
        for (auto& v : s.vertices)
        {
            v.normal = glm::dot(v.normal, v.normal) > 1e-12f ? glm::normalize(v.normal) : glm::vec3(0.f, 0.f, 1.f);
            out.boundsMin = first ? v.position : glm::min(out.boundsMin, v.position);
            out.boundsMax = first ? v.position : glm::max(out.boundsMax, v.position);
            first = false;
        }
        out.vertices += s.vertices.size();
    }
    out.materials = std::max<std::size_t>(1, materials.size());
    if (out.materials > 8) out.problems.push_back("This OBJ uses more than 8 materials; Second Life allows 8 per object.");
    return out;
}
}
