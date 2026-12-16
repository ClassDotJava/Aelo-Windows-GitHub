// SPDX-License-Identifier: LGPL-2.1-only
// Included in AeloMaterialize's private namespace after VoxelGrid.

using BodyPalette = std::array<glm::mat4, LL_CHARACTER_MAX_JOINTS_PER_MESH>;

// Mirror LLViewerJointMesh::uploadJointMatrices without its model-view step.
// A run of skin joints has one parent pivot followed by the child pivots.
S32 bodyPalette(LLAvatarJointMesh& part, LLPolyMesh& mesh, BodyPalette& palette)
{
    if (!mesh.hasWeights())
    {
        palette[0] = glm::make_mat4(&part.getWorldMatrix().mMatrix[0][0]);
        return 1;
    }
    const auto& joints = mesh.getReferenceMesh()->mJointRenderData;
    if (joints.empty() || joints.size() > palette.size() || !mesh.getWeights()) return 0;
    for (std::size_t i = 0; i < joints.size(); ++i)
    {
        if (!joints[i] || !joints[i]->mWorldMatrix) return 0;
        palette[i] = glm::make_mat4(&joints[i]->mWorldMatrix->mMatrix[0][0]);
    }
    std::size_t next = 0;
    const auto pivot = [&](const LLVector3& offset)
    {
        if (next >= joints.size()) return;
        auto& matrix = palette[next++];
        matrix[3] += matrix * glm::vec4(glm::make_vec3(offset.mV), 0.f);
    };
    bool chain = false;
    for (const auto* joint : joints)
    {
        const auto* skin = joint->mSkinJoint;
        if (skin)
        {
            if (!chain) pivot(skin->mRootToParentJointSkinOffset);
            pivot(skin->mRootToJointSkinOffset);
        }
        chain = skin != nullptr;
    }
    return S32(joints.size());
}

// A true result suppresses the skeletal fallback when the wearer has hidden
// a body region, including a fully masked bake underneath a mesh replacement.
bool sampleBody(LLVOAvatar& avatar, VoxelGrid& grid)
{
    using namespace LLAvatarAppearanceDefines;
    if (!avatar.isBuilt() || avatar.isDead()) return false;
    const bool hideHead = avatar.isSelf() && !gAgent.needsRenderHead();
    bool hidden = hideHead;
    // Keep broad coverage even on the high-detail torso. The quotas total
    // 5,400 triangles and the face stride samples each part end to end.
    struct Part { EMeshIndex id; ETextureIndex bake; S32 quota; };
    static constexpr Part parts[] = {
        {MESH_ID_HEAD,          TEX_HEAD_BAKED,  1100},
        {MESH_ID_UPPER_BODY,    TEX_UPPER_BAKED, 1800},
        {MESH_ID_LOWER_BODY,    TEX_LOWER_BAKED, 1450},
        {MESH_ID_HAIR,          TEX_HAIR_BAKED,   550},
        {MESH_ID_SKIRT,         TEX_SKIRT_BAKED,  300},
        {MESH_ID_EYELASH,       TEX_HEAD_BAKED,    50},
        {MESH_ID_EYEBALL_LEFT,  TEX_EYES_BAKED,    75},
        {MESH_ID_EYEBALL_RIGHT, TEX_EYES_BAKED,    75}
    };

    BodyPalette palette;
    std::vector<LLVector3> posed;
    for (const auto& part : parts)
    {
        const bool mainBody = part.id == MESH_ID_HEAD || part.id == MESH_ID_UPPER_BODY ||
                              part.id == MESH_ID_LOWER_BODY;
        if (hideHead && (part.bake == TEX_HEAD_BAKED || part.bake == TEX_EYES_BAKED ||
                         part.bake == TEX_HAIR_BAKED)) continue;
        if (part.id == MESH_ID_SKIRT && !avatar.isWearingWearableType(LLWearableType::WT_SKIRT)) continue;
        auto* image = avatar.getTEImage(U8(part.bake));
        if (!image) continue;
        if (image->getID() == IMG_INVISIBLE)
        {
            if (mainBody) hidden = true;
            continue;
        }
        if (grid.full() || !avatar.isTextureVisible(part.bake)) continue;
        auto* joint = avatar.getRenderPreviewMesh(part.id);
        auto* mesh = joint ? joint->getMesh() : nullptr;
        if (!mesh || !mesh->getCoords() || !mesh->getFaces() || mesh->getNumFaces() <= 0 ||
            !mesh->getNumVertices() || mesh->getNumVertices() > 4096u) continue;
        const S32 count = bodyPalette(*joint, *mesh, palette);
        if (!count) continue;

        // The system mesh stores one packed weight per vertex. Its integer
        // part selects a joint, its fraction blends towards the next joint.
        const auto* weights = mesh->hasWeights() ? mesh->getWeights() : nullptr;
        const S32 vertices = S32(mesh->getNumVertices());
        posed.resize(vertices);
        for (S32 i = 0; i < vertices; ++i)
        {
            const glm::vec4 p(glm::make_vec3(mesh->getCoords()[i].getF32ptr()), 1.f);
            const F32 w = weights && std::isfinite(weights[i]) ? llclamp(weights[i], 0.f, F32(count - 1)) : 0.f;
            const S32 first = S32(w);
            const F32 fraction = w - F32(first);
            glm::vec4 position = palette[first] * p;
            if (fraction > 0.f) position = glm::mix(position, palette[first + 1] * p, fraction);
            posed[i] = LLVector3(position);
        }

        // Use the resident pick mask, if any. Never read back a texture or
        // request a higher mip level for the loading effect.
        const auto* uv = image->getGLTexture() ? mesh->getTexCoords() : nullptr;
        const S32 samples = llmin(part.quota, mesh->getNumFaces());
        S32 masked = 0;
        for (S32 i = 0; i < samples && !grid.full(); ++i)
        {
            const auto& face = mesh->getFaces()[i * mesh->getNumFaces() / samples];
            const S32 a = face[0], b = face[1], c = face[2];
            if (a < 0 || a >= vertices || b < 0 || b >= vertices || c < 0 || c >= vertices) continue;
            if (!posed[a].isFinite() || !posed[b].isFinite() || !posed[c].isFinite()) continue;
            if (uv && !image->getMask((uv[a] + uv[b] + uv[c]) * (1.f / 3.f)))
            {
                ++masked;
                continue;
            }
            grid.triangle(posed[a], posed[b], posed[c]);
        }
        if (mainBody && masked == samples) hidden = true;
    }
    return hidden;
}

void sampleCollisionVolumes(LLVOAvatar& avatar, VoxelGrid& grid)
{
    if (!avatar.isBuilt() || avatar.isDead() || !avatar.mCollisionVolumes) return;
    // The viewer's picking volumes are unit spheres transformed by the
    // current pose. Reuse the same evenly spaced directions for every limb.
    static const auto sphere = []()
    {
        std::array<glm::vec4, 89> points;
        for (std::size_t i = 0; i < points.size(); ++i)
        {
            const F32 z = 1.f - 2.f * (F32(i) + .5f) / F32(points.size());
            const F32 r = std::sqrt(1.f - z*z);
            const F32 angle = F32(i) * 2.39996323f;
            points[i] = glm::vec4(r * std::cos(angle), r * std::sin(angle), z, 1.f);
        }
        return points;
    }();
    for (S32 i = 0; i < avatar.mNumCollisionVolumes && i < 64 && !grid.full(); ++i)
    {
        auto& volume = avatar.mCollisionVolumes[i];
        volume.updateWorldMatrix();
        const auto matrix = glm::make_mat4(&volume.getXform()->getWorldMatrix().mMatrix[0][0]);
        for (const auto& p : sphere)
        {
            if (grid.full()) return;
            const LLVector3 position(matrix * p);
            if (position.isFinite()) grid.point(position);
        }
    }
}

// A hair mesh or a single collapsed picking volume can arrive well before
// the rest of the avatar. Check coverage in all axes so sitting and prone
// poses still qualify. This check only applies while the avatar is loading.
bool spansBody(const Shell& shell, F32 height)
{
    if (shell.cells.size() < 32) return false;
    LLVector3 lo(shell.cells.front().mV), hi(lo);
    for (const auto& cell : shell.cells)
    {
        for (int axis = 0; axis < 3; ++axis)
        {
            lo.mV[axis] = llmin(lo.mV[axis], cell.mV[axis]);
            hi.mV[axis] = llmax(hi.mV[axis], cell.mV[axis]);
        }
    }
    return (hi - lo).lengthSquared() >= .25f * height * height;
}

// An anonymous, single-batch figure for frames with no usable posed mesh.
// Each row gives front-to-back depth in blocks, from the feet to the crown.
// It uses no appearance data and never fills holes in a sampled mesh.
void loadingFigure(Shell& figure, F32 height)
{
    static constexpr U8 rows[][7] = {
        {0,0,3,0,3,0,0}, // shoes
        {0,0,1,0,1,0,0},
        {0,0,1,0,1,0,0},
        {0,0,1,0,1,0,0},
        {0,0,1,0,1,0,0},
        {0,0,2,0,2,0,0},
        {0,0,2,0,2,0,0},
        {0,0,2,0,2,0,0},
        {0,0,2,0,2,0,0},
        {1,0,2,2,2,0,1}, // hands and hips
        {1,0,2,2,2,0,1},
        {1,0,2,2,2,0,1},
        {1,0,2,2,2,0,1},
        {1,0,2,2,2,0,1},
        {1,0,2,2,2,0,1},
        {1,1,2,2,2,1,1}, // shoulders
        {0,0,0,1,0,0,0},
        {0,0,2,2,2,0,0},
        {0,0,2,3,2,0,0},
        {0,0,2,2,2,0,0}
    };
    figure.cells.clear();
    figure.cells.reserve(CELLS_PER_DRAW);
    figure.pitch = height / F32(std::size(rows));
    const F32 pitch = figure.pitch;
    for (std::size_t z = 0; z < std::size(rows); ++z)
    {
        for (int y = -3; y <= 3; ++y)
        {
            const int depth = rows[z][y + 3];
            for (int x = 0; x < depth; ++x)
            {
                const U32 seed = (U32(figure.cells.size()) * 2654435761u) >> 16;
                const F32 forward = F32(x) - .5f * F32(depth - 1) + (z == 0 ? .5f : 0.f);
                figure.cells.emplace_back(forward * pitch, F32(y) * pitch,
                                          (F32(z) + .5f) * pitch, F32(seed) / 65535.f);
            }
        }
    }
}
