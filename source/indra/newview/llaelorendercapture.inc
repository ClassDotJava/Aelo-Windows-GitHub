// SPDX-License-Identifier: LGPL-2.1-only
// Main-thread adapters. Only copied numbers and texture pixels reach Rust jobs.
void storeBone(AeloRenderBone& bone, const glm::mat4& matrix)
{
    std::copy_n(glm::value_ptr(matrix),16,bone.transform);
}

// Where a texture sits on a face: a 2x3 affine {a, b, c, d, e, f} that turns
// a face's own coordinates (s, t) into u = a*s + c*t + e, v = b*s + d*t + f.
struct UvPlace
{
    std::array<F32, 6> m{1.f, 0.f, 0.f, 1.f, 0.f, 0.f};
    void apply(F32 s, F32 t, F32& u, F32& v) const { u = m[0]*s + m[2]*t + m[4]; v = m[1]*s + m[3]*t + m[5]; }
    // This placement after another one: this(other(s, t)).
    UvPlace after(const UvPlace& o) const
    {
        UvPlace r;
        r.m = {m[0]*o.m[0] + m[2]*o.m[1], m[1]*o.m[0] + m[3]*o.m[1],
               m[0]*o.m[2] + m[2]*o.m[3], m[1]*o.m[2] + m[3]*o.m[3],
               m[0]*o.m[4] + m[2]*o.m[5] + m[4], m[1]*o.m[4] + m[3]*o.m[5] + m[5]};
        return r;
    }
    // Undoes this placement; false when it squashes the texture flat.
    bool inverse(UvPlace& r) const
    {
        const F32 det = m[0]*m[3] - m[2]*m[1];
        if (!std::isfinite(det) || std::abs(det) < 1e-8f) return false;
        const F32 a = m[3]/det, b = -m[1]/det, c = -m[2]/det, d = m[0]/det;
        r.m = {a, b, c, d, -(a*m[4] + c*m[5]), -(b*m[4] + d*m[5])};
        return true;
    }
    bool finite() const { return std::all_of(m.begin(), m.end(), [](F32 x) { return std::isfinite(x) && std::abs(x) <= 65536.f; }); }
};

// Second Life's repeats, offset and rotation, turned about the face's middle
// the way the viewer places diffuse, normal and specular maps.
UvPlace legacyPlace(F32 rotation, F32 scale_s, F32 scale_t, F32 offset_s, F32 offset_t)
{
    const F32 cosine = std::cos(rotation), sine = std::sin(rotation);
    UvPlace p;
    p.m[0] = cosine * scale_s; p.m[2] = sine * scale_s;
    p.m[1] = -sine * scale_t; p.m[3] = cosine * scale_t;
    p.m[4] = offset_s + .5f - .5f * (p.m[0] + p.m[2]);
    p.m[5] = offset_t + .5f - .5f * (p.m[1] + p.m[3]);
    return p;
}

// A glTF texture transform (scale, rotate, offset) in glTF's flipped V.
UvPlace gltfPlace(const LLGLTFMaterial::TextureTransform& t)
{
    const F32 cosine = std::cos(t.mRotation), sine = std::sin(t.mRotation);
    const F32 sx = t.mScale.mV[0], sy = t.mScale.mV[1];
    UvPlace p;
    p.m = {cosine * sx, sine * sx, -sine * sy, cosine * sy, sine * sy + t.mOffset.mV[0], 1.f - cosine * sy - t.mOffset.mV[1]};
    return p;
}

// A detail map's placement measured from the base texture's, as Rust wants it.
// Falls back to "same as the base" when the base cannot be undone.
void storeDetailPlace(F32* out, const UvPlace& base, const UvPlace& detail)
{
    UvPlace undo, result;
    if (base.inverse(undo)) result = detail.after(undo);
    if (!result.finite()) result = UvPlace();
    std::copy(result.m.begin(), result.m.end(), out);
}

// Planar texture mapping: the viewer's projection of a face's position onto
// a plane picked from its normal, before repeats and offsets are applied.
void planarCoordinates(const LLVector4a& normal, const LLVector4a& position, F32& s, F32& t)
{
    LLVector4a binormal;
    const F32 d = normal[0];
    if (d >= .5f || d <= -.5f) binormal.set(0.f, d < 0.f ? -1.f : 1.f, 0.f);
    else binormal.set(normal[1] > 0.f ? -1.f : 1.f, 0.f, 0.f);
    LLVector4a tangent;
    tangent.setCross3(binormal, normal);
    t = -((tangent.dot3(position).getF32()) * 2.f - .5f);
    s = 1.f + ((binormal.dot3(position).getF32()) * 2.f - .5f);
}

// Largest texture edge worth keeping for a surface this far from the camera:
// as sharp as OpenGL shows it up close, smaller only where the extra pixels
// could never be seen.
U32 textureEdge(const Snapshot& scene, F32 distance)
{
    if (!scene.world) return AELO_RENDERER_MAX_TEXTURE_EXTENT;
    // Close to OpenGL's own detail: full size nearby, then half, quarter.
    // Cards with little video memory start from 1024 (see usualTexture);
    // with textures packed, what is within a few steps gets 2048.
    const U32 top=usualTexture();
    if (distance < 12.f) return largestTexture();
    return distance < 32.f ? top : distance < 96.f ? top/2 : distance < 256.f ? top/4 : std::max(top/8,128u);
}

U32 surfaceTexture(Snapshot& scene, LLViewerTexture* image, std::map<LLUUID,U32>& known, U32 edge)
{
    if (!image) return AELO_RENDERER_NO_TEXTURE;
    if (const auto found=known.find(image->getID()); found!=known.end())
    {
        // Shared by a nearer surface: keep the sharper size.
        auto& texture=scene.textures[found->second];
        texture.edge=std::max(texture.edge,edge);
        return found->second;
    }
    if (scene.textures.size()>=AELO_RENDERER_MAX_TEXTURES) { ++scene.missing_textures; return AELO_RENDERER_NO_TEXTURE; }
    const U32 index=static_cast<U32>(scene.textures.size());
    known.emplace(image->getID(),index);
    SurfaceTexture texture; texture.source=dynamic_cast<LLViewerFetchedTexture*>(image);
    if (!texture.source) texture.drawn=image; // made on the graphics card, e.g. while editing appearance
    texture.id=image->getID(); texture.edge=edge; texture.media=image->getType()==LLViewerTexture::MEDIA_TEXTURE;
    scene.textures.push_back(std::move(texture));
    return index;
}

std::vector<glm::mat4> systemPalette(LLAvatarJointMesh& part)
{
    auto* mesh=part.getMesh();
    if (!mesh) return {};
    if (!mesh->hasWeights()) return {glm::make_mat4(&part.getWorldMatrix().mMatrix[0][0])};
    const auto& joints=mesh->getReferenceMesh()->mJointRenderData;
    if (joints.empty() || joints.size()>256) return {};
    std::vector<glm::vec3> pivots;
    bool last=false;
    for (const auto* data:joints)
    {
        if (!data || !data->mWorldMatrix) return {};
        if (const auto* skin=data->mSkinJoint)
        {
            if (!last) pivots.push_back(glm::make_vec3(skin->mRootToParentJointSkinOffset.mV));
            pivots.push_back(glm::make_vec3(skin->mRootToJointSkinOffset.mV));
            last=true;
        }
        else last=false;
    }
    pivots.resize(joints.size(),glm::vec3(0.f));
    std::vector<glm::mat4> matrices;
    for (std::size_t i=0;i<joints.size();++i)
        matrices.push_back(glm::translate(glm::make_mat4(&joints[i]->mWorldMatrix->mMatrix[0][0]),pivots[i]));
    return matrices;
}

bool appendPalette(Snapshot& scene, BoneSource source, const std::vector<glm::mat4>& matrices)
{
    if (matrices.empty() || scene.bones.size()+matrices.size()>AELO_RENDERER_MAX_BONES) { scene.truncated=true; return false; }
    source.base=static_cast<U32>(scene.bones.size()); source.count=static_cast<U32>(matrices.size());
    for (const auto& matrix:matrices)
    {
        if (!std::isfinite(glm::determinant(matrix)) || std::abs(glm::determinant(matrix))<1e-12f)
            return false;
    }
    for (const auto& matrix:matrices) { AeloRenderBone bone{}; storeBone(bone,matrix); scene.bones.push_back(bone); }
    scene.bone_sources.push_back(std::move(source));
    return true;
}

// What the viewer draws at all, as the Develop menu's render types set it:
// avatars, objects, ground and water. A capture follows when this changes.
U32 shownTypes()
{
    U32 bits=0, bit=1;
    for (const U32 type:{U32(LLPipeline::RENDER_TYPE_AVATAR),U32(LLPipeline::RENDER_TYPE_VOLUME),U32(LLPipeline::RENDER_TYPE_TERRAIN),U32(LLPipeline::RENDER_TYPE_WATER)})
    { if (gPipeline.hasRenderType(type)) bits|=bit; bit<<=1; }
    return bits;
}
constexpr U32 SHOW_AVATARS=1u, SHOW_OBJECTS=2u, SHOW_GROUND=4u, SHOW_WATER=8u;

// The display necklace has a rigid frame for each link, the bail and the
// pendant. Its local positions and normals stay on the GPU between poses.
glm::mat4 accessoryMatrix(const AeloAccessoryMotion::Frame& frame)
{
    return glm::mat4(glm::vec4(glm::make_vec3(frame.x.mV),0.f),
                     glm::vec4(glm::make_vec3(frame.y.mV),0.f),
                     glm::vec4(glm::make_vec3(frame.z.mV),0.f),
                     glm::vec4(glm::make_vec3(frame.origin.mV),1.f));
}

void appendAccessory(Snapshot& scene, const LLUUID& wearer)
{
    const auto& model=AeloAccessoryMotion::sampleModel();
    const auto& frames=AeloAccessoryMotion::sampleFrames();
    const auto point_limit=scene.world ? worldVertexBudget() : std::size_t(AELO_RENDERER_MAX_VERTICES);
    const auto index_limit=scene.world ? std::min<std::size_t>(AELO_RENDERER_MAX_INDICES,point_limit*3)
                                      : std::size_t(AELO_RENDERER_MAX_INDICES);
    // Leave the same terrain reserve as the rest of a world capture.
    if (scene.vertices.size()+model.vertices.size()+(scene.world?2500u:0u)>point_limit ||
        scene.indices.size()+model.indices.size()+(scene.world?13900u:0u)>index_limit ||
        scene.draws.size()>=AELO_RENDERER_MAX_DRAWS)
    { scene.truncated=true; ++scene.skipped; return; }
    if (model.vertices.empty() || model.indices.empty() || model.indices.size()%3 ||
        std::any_of(model.vertices.begin(),model.vertices.end(),[&](const auto& v){return v.frame>=frames.size();}) ||
        std::any_of(model.indices.begin(),model.indices.end(),[&](auto i){return i>=model.vertices.size();}))
    { ++scene.skipped; return; }

    std::vector<glm::mat4> matrices;
    matrices.reserve(frames.size());
    for (const auto& frame:frames) matrices.push_back(accessoryMatrix(frame));
    BoneSource source; source.avatar=wearer; source.accessory=true;
    const U32 bone_base=static_cast<U32>(scene.bones.size());
    if (!appendPalette(scene,std::move(source),matrices)) { ++scene.skipped; return; }
    const U32 base=static_cast<U32>(scene.vertices.size());
    for (const auto& v:model.vertices)
    {
        AeloRenderVertex vertex{};
        std::copy_n(v.position.mV,3,vertex.position);
        std::copy_n(v.normal.mV,3,vertex.normal);
        std::copy_n(v.color.mV,3,vertex.color);
        vertex.color[3]=1.f;
        scene.vertices.push_back(vertex);
        AeloRenderInfluence influence{};
        influence.joints[0]=bone_base+v.frame;
        influence.weights[0]=1.f;
        scene.influences.push_back(influence);
    }
    const U32 first=static_cast<U32>(scene.indices.size());
    for (const auto i:model.indices) scene.indices.push_back(base+i);
    scene.draws.push_back(aelo_renderer_draw(first,static_cast<U32>(model.indices.size()),AELO_RENDERER_NO_TEXTURE,0));
}

// jelly: an avatar the viewer shows as a plain figure (too complex for the
// Graphics menu's avatar limit, or set to show that way): its body only, in
// the viewer's flat colour for it, without textures or attachments.
void appendAvatar(Snapshot& scene, LLVOAvatar& avatar, std::map<LLUUID,U32>& textures, bool jelly=false)
{
    using namespace LLAvatarAppearanceDefines;
    if (!avatar.isBuilt() || avatar.isDead()) { ++scene.skipped; return; }
    scene.included_avatars.insert(avatar.getID()); ++scene.avatars;
    const auto before=scene.vertices.size();
    for (S32 index=0;index<MESH_ID_NUM_INDICES;++index)
    {
        auto* part=avatar.getRenderPreviewMesh(index);
        auto* mesh=part?part->getMesh():nullptr;
        if (!mesh || !mesh->getCoords() || !mesh->getFaces() || mesh->getNumFaces()<=0) continue;
        const auto count=static_cast<std::size_t>(mesh->getNumVertices());
        const auto indices=static_cast<std::size_t>(mesh->getNumFaces())*3;
        if (scene.vertices.size()+count>AELO_RENDERER_MAX_VERTICES || scene.indices.size()+indices>AELO_RENDERER_MAX_INDICES ||
            scene.draws.size()>=AELO_RENDERER_MAX_DRAWS) { scene.truncated=true; ++scene.skipped; continue; }
        const auto* entry=LLAvatarAppearance::getDictionary()->getMeshEntry(static_cast<EMeshIndex>(index));
        if (!entry) continue;
        const auto te=LLAvatarAppearance::getDictionary()->bakedToLocalTextureIndex(entry->mBakedID);
        // Same rules the viewer draws by: a body part shows only while its baked
        // texture is visible (alpha layers and mesh bodies hide them), and the
        // skirt only while a skirt is worn.
        if (jelly && index!=MESH_ID_HEAD && index!=MESH_ID_UPPER_BODY && index!=MESH_ID_LOWER_BODY) continue;
        if (!jelly && !avatar.isTextureVisible(te)) continue;
        if (index==MESH_ID_SKIRT && !avatar.isWearingWearableType(LLWearableType::WT_SKIRT)) continue;
        const F32 distance=scene.world?(avatar.getPositionAgent()-LLViewerCamera::getInstance()->getOrigin()).length():0.f;
        auto* image=avatar.getTEImage(U8(te));
        if (!jelly && (!image || image->getID()==IMG_INVISIBLE)) continue;
        const auto matrices=systemPalette(*part);
        BoneSource source; source.avatar=avatar.getID(); source.system_mesh=index;
        const U32 bone_base=static_cast<U32>(scene.bones.size());
        if (!appendPalette(scene,std::move(source),matrices)) { ++scene.skipped; continue; }
        const U32 base=static_cast<U32>(scene.vertices.size());
        LLColor4 color; part->getColor(&color.mV[0],&color.mV[1],&color.mV[2],&color.mV[3]);
        if (jelly) { color=avatar.getMutedAVColor(); color.mV[3]=1.f; }
        for (std::size_t i=0;i<count;++i)
        {
            AeloRenderVertex vertex{};
            std::copy_n(mesh->getCoords()[i].getF32ptr(),3,vertex.position);
            if (mesh->getNormals()) std::copy_n(mesh->getNormals()[i].getF32ptr(),3,vertex.normal); else vertex.normal[2]=1.f;
            std::copy_n(color.mV,4,vertex.color);
            if (mesh->getTexCoords()) std::copy_n(mesh->getTexCoords()[i].mV,2,vertex.uv);
            scene.vertices.push_back(vertex);
            AeloRenderInfluence influence{};
            const F32 weight=mesh->hasWeights() && mesh->getWeights()?mesh->getWeights()[i]:0.f;
            const F32 packed=std::isfinite(weight)?llclamp(weight,0.f,F32(matrices.size()-1)):0.f;
            const U32 first=U32(std::floor(packed)); const F32 fraction=packed-F32(first);
            influence.joints[0]=bone_base+first; influence.weights[0]=1.f-fraction;
            influence.joints[1]=bone_base+std::min(first+1,static_cast<U32>(matrices.size()-1)); influence.weights[1]=fraction;
            scene.influences.push_back(influence);
        }
        const U32 first_index=static_cast<U32>(scene.indices.size());
        for (S32 f=0;f<mesh->getNumFaces();++f) for (S32 corner=0;corner<3;++corner)
        {
            const S32 value=mesh->getFaces()[f][corner];
            if (value<0 || static_cast<std::size_t>(value)>=count) throw std::runtime_error("Invalid system avatar triangle.");
            scene.indices.push_back(base+U32(value));
        }
        // The built-in body is hidden under mesh bodies by its baked texture's
        // alpha. Without that texture it would be drawn solid, so it is dropped.
        if (jelly) { scene.draws.push_back(aelo_renderer_draw(first_index,static_cast<U32>(indices),AELO_RENDERER_NO_TEXTURE,0)); continue; }
        scene.needs_texture.insert(scene.draws.size());
        scene.draws.push_back(aelo_renderer_draw(first_index,static_cast<U32>(indices),surfaceTexture(scene,image,textures,textureEdge(scene,distance)),AELO_RENDERER_ALPHA_MASK));
    }
    if (avatar.isSelf())
    {
        scene.sample_gem=AeloAccessoryMotion::sampleGem();
        scene.motion=AeloAccessoryMotion::motionKey();
        if (!jelly && scene.sample_gem>=0) appendAccessory(scene,avatar.getID());
    }
    if (scene.vertices.size()!=before) ++scene.objects;
}

// sections: a flexible prim's sections as captured, inverted, to find the
// one each vertex rides on.
struct VolumePalette { U32 base=0,count=0; bool sway=false; glm::mat4 bind{1.f}; glm::mat3 normal{1.f}; std::vector<glm::mat4> sections; };
glm::mat4 partWorld(LLVOVolume& part)
{
    // Animated children use their own drawable pose. Multiplying by their
    // parent-relative pose again would leave them behind.
    if (part.mDrawable->isActive() && part.mDrawable->isState(LLDrawable::ANIMATED_CHILD) && !part.isRiggedMesh())
    {
        const auto& matrix=part.mDrawable->getWorldMatrix();
        return glm::scale(glm::make_mat4(&matrix.mMatrix[0][0]),glm::make_vec3(part.getScale().mV));
    }
    const LLMatrix4 render=part.getRenderMatrix(); // returned by value: keep it alive
    auto world=glm::make_mat4(&render.mMatrix[0][0]);
    if (part.mDrawable->isActive()) world*=glm::make_mat4(&part.getRelativeXform().mMatrix[0][0]);
    else if (!part.isVolumeGlobal()) world=glm::scale(world,glm::make_vec3(part.getScale().mV));
    return world;
}
// Things that move by themselves: physical objects, vehicles someone sits on,
// anything moving or spinning, and what you are editing. They follow their
// object every frame, like attachments, so they never freeze until the next
// capture.
bool movesOnItsOwn(const LLVOVolume& part)
{
    const auto* root=part.getRootEdit();
    if (!root) return false;
    return root->flagUsePhysics() || root->isSeat() || root->isSelected() || !root->getVelocity().isExactlyZero() ||
        !root->getAngularVelocity().isExactlyZero() || !part.getAngularVelocity().isExactlyZero();
}

// A flexible prim's path as the viewer has it now (it rebuilds it as the
// prim sways).
std::vector<FlexFrame> flexFrames(LLVOVolume& part)
{
    std::vector<FlexFrame> result;
    const auto* volume=part.getVolume();
    if (!volume || !part.isFlexible()) return result;
    const auto& path=volume->getPath().mPath;
    if (path.size()<2 || path.size()>64) return result;
    for (S32 i=0;i<S32(path.size());++i)
    {
        const auto& point=path[i];
        FlexFrame frame;
        for (S32 k=0;k<3;++k) frame.place[k]=glm::vec4(glm::make_vec3(point.mRot.mMatrix[k].getF32ptr()),0.f);
        frame.place[3]=glm::vec4(glm::make_vec3(point.mPos.getF32ptr()),1.f);
        frame.scale=glm::vec2(point.mScale.getF32ptr()[0],point.mScale.getF32ptr()[1]);
        if (!std::isfinite(glm::determinant(frame.place)) || std::abs(glm::determinant(frame.place))<1e-6f) return {};
        result.push_back(frame);
    }
    return result;
}
// How one section moved since the capture, in the prim's own space.
glm::mat4 flexMove(const FlexFrame& then, const FlexFrame& now)
{
    glm::vec3 ratio(1.f);
    for (S32 k=0;k<2;++k) if (std::abs(then.scale[k])>1e-6f) ratio[k]=now.scale[k]/then.scale[k];
    return now.place*glm::scale(glm::mat4(1.f),ratio)*glm::inverse(then.place);
}
// The section a point of the prim lies on: every ring of the prim sits in
// its section's own plane.
U32 nearestSection(const std::vector<glm::mat4>& inverses, const glm::vec4& point)
{
    U32 best=0; F32 best_off=FLT_MAX, best_gap=FLT_MAX;
    for (U32 s=0;s<inverses.size();++s)
    {
        const auto local=inverses[s]*glm::vec4(glm::vec3(point),1.f);
        const F32 off=std::abs(local.z), gap=glm::length(glm::vec3(local));
        if (off<best_off-1e-5f || (off<best_off+1e-5f && gap<best_gap)) { best=s; best_off=off; best_gap=gap; }
    }
    return best;
}

// Scripted things (doors, gates, lifts, turning signs) can move at any
// moment without the viewer calling them moving: a door's script just sets
// a new rotation. Following an object costs a little every frame, so only
// likely movers follow it: small scripted linksets near the camera (a door,
// a gate, a lift), and anything already seen to move.
constexpr std::size_t SCRIPTED_BONES = AELO_RENDERER_MAX_BONES - 6000u;
constexpr std::size_t MOVER_BONES = 1024u; // bones for movers in one capture
constexpr S32 SMALL_LINKSET = 16;          // prims in a likely door or lift
constexpr S32 LARGE_LINKSET = 64;          // past this a moved child counts alone
constexpr F32 MOVER_REACH = 48.f;          // metres from the camera
constexpr std::size_t MOST_SEEN_MOVERS = 256u;
// Objects (or whole linksets) seen to move since login.
std::set<LLUUID>& seenMovers()
{
    static std::set<LLUUID> movers;
    return movers;
}
bool scriptedMover(const Snapshot& scene, const LLVOVolume& part)
{
    if (!scene.world || scene.bones.size() >= SCRIPTED_BONES || scene.mover_bones >= MOVER_BONES) return false;
    const auto* root=part.getRootEdit();
    if (!root) root=&part;
    const auto& seen=seenMovers();
    if (seen.count(part.getID()) || seen.count(root->getID())) return true;
    if (!part.flagScripted() && !root->flagScripted()) return false;
    if (root->numChildren()+1 > SMALL_LINKSET) return false;
    return dist_vec(part.getPositionAgent(), LLViewerCamera::getInstance()->getOrigin()) < MOVER_REACH;
}
// Where a still object is, its size and turn, as one number.
std::size_t objectPlace(const LLViewerObject& object)
{
    std::size_t hash = 1469598103934665603ull;
    const auto mix = [&hash](F64 value, F64 step) { hash = (hash ^ std::size_t(S64(std::llround(value / step)))) * 1099511628211ull; };
    const LLVector3d place = object.getPositionGlobal();
    for (S32 axis = 0; axis < 3; ++axis) mix(place.mdV[axis], .01);
    const LLVector3 scale = object.getScale();
    for (S32 axis = 0; axis < 3; ++axis) mix(scale.mV[axis], .001);
    const LLQuaternion turn = object.getRotation();
    for (S32 axis = 0; axis < 4; ++axis) mix(turn.mQ[axis], .001);
    return hash;
}
// After an edit was noticed: the objects that moved are remembered, so the
// next capture lets them follow themselves and they move smoothly from then on.
void noteMovers(const Snapshot& scene)
{
    auto& seen=seenMovers();
    for (const auto& [id, place] : scene.places)
    {
        if (seen.size() >= MOST_SEEN_MOVERS) return;
        auto* object = gObjectList.findObject(id);
        if (!object || object->isDead() || objectPlace(*object) == place) continue;
        const auto* root = object->getRootEdit();
        seen.insert(root && root->numChildren()+1 <= LARGE_LINKSET ? root->getID() : id);
    }
}

// A worn necklace that swings: the same part, moved a little further by each
// bone down its hanging line.
std::vector<glm::mat4> swayBones(LLVOVolume& part)
{
    const auto world=partWorld(part);
    std::vector<glm::mat4> result;
    for (const auto& offset:AeloAccessoryMotion::swayPose(part))
        result.push_back(glm::translate(glm::mat4(1.f),glm::make_vec3(offset.mV))*world);
    return result;
}

VolumePalette volumePalette(Snapshot& scene, LLVOVolume& part)
{
    VolumePalette result;
    auto* avatar=part.getAvatar();
    if (part.isAnimatedObject()) avatar=part.getControlAvatar();
    const auto flexi=part.isRiggedMesh() ? std::vector<FlexFrame>{} : flexFrames(part);
    if (!part.isRiggedMesh() && !avatar && !movesOnItsOwn(part) && flexi.empty() && !scriptedMover(scene, part)) return result;
    // A scripted mover only: it counts against the movers' budget.
    if (!part.isRiggedMesh() && !avatar && flexi.empty() && !movesOnItsOwn(part)) ++scene.mover_bones;
    BoneSource source; source.object=part.getID();
    std::vector<glm::mat4> matrices;
    if (part.isRiggedMesh())
    {
        const auto* skin=part.getSkinInfo();
        if (!avatar || !skin || skin->mJointNames.empty() || skin->mJointNames.size()>256 || skin->mInvBindMatrix.size()!=skin->mJointNames.size()) return result;
        source.avatar=avatar->getID();
        for (std::size_t i=0;i<skin->mJointNames.size();++i)
        {
            auto* joint=avatar->getJoint(skin->mJointNames[i]);
            if (!joint) return result;
            const auto inverse=glm::make_mat4(skin->mInvBindMatrix[i].getF32ptr());
            matrices.push_back(glm::make_mat4(&joint->getWorldMatrix().mMatrix[0][0])*inverse);
            source.names.push_back(skin->mJointNames[i]); source.inverse_bind.push_back(inverse);
        }
        result.bind=glm::make_mat4(skin->mBindShapeMatrix.getF32ptr());
        if (!std::isfinite(glm::determinant(result.bind)) || std::abs(glm::determinant(result.bind))<1e-12f) return {};
        result.normal=glm::transpose(glm::inverse(glm::mat3(result.bind)));
    }
    else if (!flexi.empty())
    {
        // Swaying: one bone per section, each moving its ring of the prim.
        source.flexi=flexi;
        matrices.assign(flexi.size(),partWorld(part));
        for (const auto& frame:flexi) result.sections.push_back(glm::inverse(frame.place));
    }
    else if (AeloAccessoryMotion::swings(part)) { matrices=swayBones(part); source.sway=result.sway=true; }
    else matrices.push_back(partWorld(part));
    // Followed every frame: moving it needs no new capture.
    if (!part.isRiggedMesh()) scene.followed.insert(part.getID());
    // Pieces of one mesh body usually share a skeleton binding: give them one
    // set of bones instead of a copy each, so the bone budget lasts.
    std::string key;
    if (part.isRiggedMesh())
    {
        key=source.avatar.asString();
        for (std::size_t i=0;i<source.names.size();++i)
        {
            key+='|'; key+=source.names[i]; key+='|';
            key.append(reinterpret_cast<const char*>(glm::value_ptr(source.inverse_bind[i])),sizeof(glm::mat4));
        }
        if (const auto found=scene.shared_palettes.find(key); found!=scene.shared_palettes.end())
        { result.base=found->second.first; result.count=found->second.second; return result; }
    }
    result.base=static_cast<U32>(scene.bones.size()); result.count=static_cast<U32>(matrices.size());
    if (!appendPalette(scene,std::move(source),matrices)) return {};
    if (!key.empty()) scene.shared_palettes.emplace(std::move(key),std::make_pair(result.base,result.count));
    return result;
}
AeloRenderInfluence meshInfluence(const F32* packed, U32 base, U32 count, bool rigged)
{
    AeloRenderInfluence result{}; F32 total=0.f;
    if (rigged && packed) for (S32 i=0;i<4;++i)
    {
        if (!std::isfinite(packed[i]) || packed[i]<0.f || std::floor(packed[i])>=F32(count)) continue;
        result.joints[i]=base+U32(std::floor(packed[i])); result.weights[i]=packed[i]-std::floor(packed[i]); total+=result.weights[i];
    }
    if (total<=0.f) { result.joints[0]=base; result.weights[0]=1.f; }
    return result;
}
glm::vec3 skinnedPosition(const Snapshot& scene, std::size_t index)
{
    const auto point=glm::make_vec3(scene.vertices[index].position);
    const auto& influence=scene.influences[index]; glm::vec3 result(0.f); F32 total=0.f;
    for (S32 i=0;i<4;++i) if (influence.weights[i]>0.f)
    { result+=glm::vec3(glm::make_mat4(scene.bones[influence.joints[i]].transform)*glm::vec4(point,1.f))*influence.weights[i]; total+=influence.weights[i]; }
    return total>0.f?result/total:point;
}

// Particles: the viewer moves them, Rust draws them each frame where the
// viewer has them now. Their groups sit behind LLViewerPartSim's protected
// list; a class derived only for that hands out a pointer to it.
struct ParticleGroups : LLViewerPartSim
{
    static group_list_t LLViewerPartSim::* list() { return &ParticleGroups::mViewerPartGroups; }
};
template <typename Visit> void eachParticle(Visit&& visit)
{
    if (!LLViewerPartSim::instanceExists() || !gPipeline.hasRenderType(LLPipeline::RENDER_TYPE_PARTICLES)) return;
    const auto& groups=(*LLViewerPartSim::getInstance()).*ParticleGroups::list();
    for (const auto* group:groups)
    {
        if (!group || group->mHud) continue;
        for (const auto* part:group->mParticles) if (part) visit(*part);
    }
}
// Most particle pictures a scene takes in.
constexpr std::size_t MAX_PARTICLE_PICTURES=64;
void captureParticlePictures(Snapshot& scene, std::map<LLUUID,U32>& known)
{
    std::set<LLUUID> seen;
    eachParticle([&](const LLViewerPart& part)
    {
        if (!part.mImagep || seen.size()>=MAX_PARTICLE_PICTURES || !seen.insert(part.mImagep->getID()).second) return;
        surfaceTexture(scene,part.mImagep.get(),known,256u);
    });
    scene.particle_pictures=seen.size();
}
// A ribbon particle as a strip from the particle before it (or, for the
// first, from its source) to this one: each end as wide as its particle,
// across that particle's axis, in its own colour and glow.
bool ribbonOf(const Snapshot& scene, const LLViewerPart& part, AeloRenderRibbon& ribbon)
{
    LLVector3 earlier, earlier_axis; F32 earlier_width=0.f; LLColor4 earlier_color; F32 earlier_glow=0.f;
    if (const auto* parent=part.mParent)
    {
        earlier=parent->mPosAgent; earlier_axis=parent->mAxis; earlier_width=parent->mScale.mV[0];
        earlier_color=parent->mColor; earlier_glow=parent->mGlow.mV[3]/255.f;
    }
    else if (part.mPartSourcep.notNull() && part.mPartSourcep->mSourceObjectp.notNull())
    {
        earlier=part.mPartSourcep->mPosAgent; earlier_axis=LLVector3(0.f,0.f,1.f)*part.mPartSourcep->mSourceObjectp->getRenderRotation();
        earlier_width=part.mStartScale.mV[0]; earlier_color=part.mStartColor; earlier_glow=part.mStartGlow;
    }
    else return false; // nothing to reach back to
    const auto place=[&](const LLVector3& v, F32 w) { return glm::vec3(scene.normalization*glm::vec4(v.mV[0],v.mV[1],v.mV[2],w)); };
    const glm::vec3 ends[2]={place(part.mPosAgent,1.f),place(earlier,1.f)};
    const glm::vec3 across[2]={place(part.mAxis,0.f)*(part.mScale.mV[0]*0.5f),place(earlier_axis,0.f)*(earlier_width*0.5f)};
    const LLColor4 colors[2]={part.mColor,earlier_color};
    const F32 glows[2]={part.mGlow.mV[3]/255.f,earlier_glow};
    for (S32 end=0;end<2;++end)
    {
        for (S32 k=0;k<3;++k)
        {
            if (!std::isfinite(ends[end][k]) || std::abs(ends[end][k])>1e6f || !std::isfinite(across[end][k])) return false;
            ribbon.ends[end][k]=ends[end][k]; ribbon.across[end][k]=llclamp(across[end][k],-1000.f,1000.f);
        }
        for (S32 k=0;k<4;++k) ribbon.colors[end][k]=std::isfinite(colors[end].mV[k]) ? llclamp(colors[end].mV[k],0.f,1.f) : 1.f;
        ribbon.glows[end]=std::isfinite(glows[end]) ? llclamp(glows[end],0.f,1.f) : 0.f;
    }
    return ribbon.colors[0][3]>0.f || ribbon.colors[1][3]>0.f;
}
// The particles and ribbons as the viewer has them now, nearest first when
// there are more than Rust takes.
std::vector<AeloRenderParticle> currentParticles(Snapshot& scene, std::vector<AeloRenderRibbon>& ribbons)
{
    std::vector<AeloRenderParticle> result;
    ribbons.clear();
    if (!scene.world) return result;
    if (!scene.pictures_listed)
    {
        for (U32 index=0;index<scene.textures.size();++index) scene.picture_ids.emplace(scene.textures[index].id,index);
        scene.pictures_listed=true;
    }
    const F32 unit=glm::length(glm::vec3(scene.normalization[0]));
    const auto eye=LLViewerCamera::getInstance()->getOrigin();
    std::vector<std::pair<F32,AeloRenderParticle>> nearby;
    std::vector<std::pair<F32,AeloRenderRibbon>> strips;
    eachParticle([&](const LLViewerPart& part)
    {
        const auto& at=part.mPosAgent;
        if (!at.isFinite()) return;
        U32 texture=AELO_RENDERER_NO_TEXTURE, flags=0;
        if (part.mImagep)
        {
            // A grey stand-in square is no picture: the plain particle shows until the real one is in.
            if (const auto found=scene.picture_ids.find(part.mImagep->getID()); found!=scene.picture_ids.end())
                texture=scene.textures[found->second].placeholder?AELO_RENDERER_NO_TEXTURE:found->second;
            else if (scene.particle_pictures<MAX_PARTICLE_PICTURES) scene.new_pictures=true;
        }
        if (part.mBlendFuncDest==LLPartData::LL_PART_BF_ONE) flags|=AELO_RENDERER_PARTICLE_ADDITIVE;
        if (part.mFlags&LLPartData::LL_PART_EMISSIVE_MASK) flags|=AELO_RENDERER_PARTICLE_EMISSIVE;
        if (part.mFlags&LLPartData::LL_PART_RIBBON_MASK)
        {
            AeloRenderRibbon ribbon{};
            if (!ribbonOf(scene,part,ribbon)) return;
            ribbon.texture=texture; ribbon.flags=flags;
            strips.emplace_back((at-eye).lengthSquared(),ribbon);
            return;
        }
        if (!(part.mColor.mV[3]>0.f)) return;
        const auto place=scene.normalization*glm::vec4(at.mV[0],at.mV[1],at.mV[2],1.f);
        AeloRenderParticle p{};
        p.position[0]=place.x; p.position[1]=place.y; p.position[2]=place.z;
        if (!std::isfinite(place.x+place.y+place.z) || std::abs(place.x)>1e6f || std::abs(place.y)>1e6f || std::abs(place.z)>1e6f) return;
        for (S32 k=0;k<2;++k) p.size[k]=std::isfinite(part.mScale.mV[k]) ? llclamp(part.mScale.mV[k]*unit,0.f,1000.f) : 0.f;
        for (S32 k=0;k<4;++k) p.color[k]=std::isfinite(part.mColor.mV[k]) ? llclamp(part.mColor.mV[k],0.f,1.f) : 1.f;
        p.glow=part.mGlow.mV[3]/255.f;
        p.texture=texture; p.flags=flags;
        if ((part.mFlags&LLPartData::LL_PART_FOLLOW_VELOCITY_MASK) && part.mVelocity.isFinite() && !part.mVelocity.isExactlyZero())
        {
            LLVector3 way=part.mVelocity; way.normalize();
            p.direction[0]=way.mV[0]; p.direction[1]=way.mV[1]; p.direction[2]=way.mV[2];
        }
        nearby.emplace_back((at-eye).lengthSquared(),p);
    });
    // Too many: the nearest, squares and ribbons alike.
    if (nearby.size()+strips.size()>AELO_RENDERER_MAX_PARTICLES)
    {
        std::vector<F32> gaps; gaps.reserve(nearby.size()+strips.size());
        for (const auto& item:nearby) gaps.push_back(item.first);
        for (const auto& item:strips) gaps.push_back(item.first);
        std::nth_element(gaps.begin(),gaps.begin()+(AELO_RENDERER_MAX_PARTICLES-1),gaps.end());
        const F32 limit=gaps[AELO_RENDERER_MAX_PARTICLES-1];
        const auto beyond=[limit](const auto& item) { return item.first>limit; };
        nearby.erase(std::remove_if(nearby.begin(),nearby.end(),beyond),nearby.end());
        strips.erase(std::remove_if(strips.begin(),strips.end(),beyond),strips.end());
        // Ties at the limit can leave a few too many; Rust drops the farthest.
    }
    result.reserve(nearby.size());
    for (const auto& [gap,p]:nearby) result.push_back(p);
    ribbons.reserve(strips.size());
    for (const auto& [gap,r]:strips) ribbons.push_back(r);
    return result;
}

std::vector<AeloRenderBone> currentBones(const Snapshot& scene)
{
    auto result=scene.bones;
    for (const auto& source:scene.bone_sources)
    {
        std::vector<glm::mat4> matrices;
        auto* avatar=dynamic_cast<LLVOAvatar*>(gObjectList.findObject(source.avatar));
        if (source.accessory)
        {
            // A capture may outlive the sample. Collapse it to a point
            // immediately while the replacement scene is being prepared.
            glm::mat4 folded(0.f);
            folded[3][3]=1.f;
            const bool visible=avatar && avatar->isSelf() && !avatar->isDead() &&
                (!scene.world || !avatar->isVisuallyMuted()) && scene.sample_gem>=0 &&
                AeloAccessoryMotion::sampleGem()==scene.sample_gem;
            const auto* frames=visible ? &AeloAccessoryMotion::sampleFrames() : nullptr;
            for (U32 i=0;i<source.count;++i)
                storeBone(result[source.base+i],frames && i<frames->size()
                    ? scene.normalization*accessoryMatrix((*frames)[i]) : folded);
            continue;
        }
        if (source.system_mesh>=0 && avatar)
        {
            if (auto* part=avatar->getRenderPreviewMesh(source.system_mesh)) matrices=systemPalette(*part);
        }
        else if (!source.names.empty() && avatar)
        {
            if (source.joints_of.get()!=avatar || source.joints.size()!=source.names.size())
            {
                source.joints.clear(); source.joints_of=avatar;
                for (const auto& name:source.names) source.joints.push_back(avatar->getJoint(name));
            }
            for (std::size_t i=0;i<source.names.size();++i)
            {
                auto* joint=source.joints[i];
                if (!joint) { matrices.clear(); break; }
                matrices.push_back(glm::make_mat4(&joint->getWorldMatrix().mMatrix[0][0])*source.inverse_bind[i]);
            }
        }
        else if (auto* part=dynamic_cast<LLVOVolume*>(gObjectList.findObject(source.object)); part && part->mDrawable)
        {
            const auto world=partWorld(*part);
            if (source.sway) matrices=swayBones(*part);
            else if (source.flexi.empty()) matrices.push_back(world);
            else
            {
                // A flexible prim: each section where the viewer has swung it
                // now; the captured shape if its sections changed.
                const auto now=flexFrames(*part);
                for (std::size_t i=0;i<source.flexi.size();++i)
                    matrices.push_back(now.size()==source.flexi.size() ? world*flexMove(source.flexi[i],now[i]) : world);
            }
        }
        if (matrices.size()!=source.count) continue; // Keep the last complete pose; recapture after outfit changes.
        for (std::size_t i=0;i<matrices.size();++i) storeBone(result[source.base+i],scene.normalization*matrices[i]);
    }
    return result;
}

F32 lookSetting(const char* name, F32 low, F32 high, F32 fallback);

// The region's four ground textures (or PBR ground materials), as the
// viewer paints them: each point blends its two nearest layers by the
// region's composition value (0 = first layer ... 3 = fourth).
void appendRegionTerrain(Snapshot& scene, std::map<LLUUID,U32>& textures, LLViewerRegion* region, F32 reach)
{
    if (!region || !region->getLand().hasZData()) return;
    auto& land=region->getLand();
    const auto origin=region->getOriginAgent();
    const auto camera=LLViewerCamera::getInstance()->getOrigin()-origin;
    const F32 left=llclamp(camera.mV[0]-reach,0.f,region->getWidth()), right=llclamp(camera.mV[0]+reach,0.f,region->getWidth());
    const F32 bottom=llclamp(camera.mV[1]-reach,0.f,region->getWidth()), top=llclamp(camera.mV[1]+reach,0.f,region->getWidth());
    if (right<=left || top<=bottom) return;
    // A point every 2 metres.
    const U32 cells_x=llclamp(U32(std::ceil((right-left)*.5f)),1u,256u), cells_y=llclamp(U32(std::ceil((top-bottom)*.5f)),1u,256u);
    const U32 edge=cells_x+1;
    if (scene.vertices.size()+edge*(cells_y+1)+4>AELO_RENDERER_MAX_VERTICES || scene.indices.size()+cells_x*cells_y*6+6>AELO_RENDERER_MAX_INDICES || scene.draws.size()+2>AELO_RENDERER_MAX_DRAWS)
    { scene.truncated=true; return; }
    // The ground textures, and how often they repeat.
    auto* composition=region->getComposition();
    const bool pbr=composition && composition->getMaterialType()==LLTerrainMaterials::Type::PBR;
    U32 layer[4]={AELO_RENDERER_NO_TEXTURE,AELO_RENDERER_NO_TEXTURE,AELO_RENDERER_NO_TEXTURE,AELO_RENDERER_NO_TEXTURE};
    bool textured=false;
    for (S32 i=0;composition && i<4;++i)
    {
        const LLUUID id=composition->getDetailAssetID(i);
        if (id.isNull()) continue;
        LLViewerTexture* image=nullptr;
        if (pbr) { if (auto* material=gGLTFMaterialList.getMaterial(id)) image=material->mBaseColorTexture.get(); }
        else image=LLViewerTextureManager::getFetchedTexture(id,FTT_DEFAULT,true,LLGLTexture::BOOST_TERRAIN,LLViewerTexture::LOD_TEXTURE);
        layer[i]=surfaceTexture(scene,image,textures,512u);
        textured|=layer[i]!=AELO_RENDERER_NO_TEXTURE;
    }
    // A layer whose texture is unknown borrows one that is, rather than show white.
    for (auto& slot:layer) if (slot==AELO_RENDERER_NO_TEXTURE) for (U32 other:layer) if (other!=AELO_RENDERER_NO_TEXTURE) { slot=other; break; }
    const F32 scale=pbr?1.f/lookSetting("RenderTerrainPBRScale",.01f,100.f,16.f):1.f/lookSetting("RenderTerrainScale",.01f,100.f,12.f);
    // Legacy ground textures line up across regions, from the grid's origin.
    const F32 shift_x=pbr?0.f:F32(std::fmod(region->getOriginGlobal().mdV[VX],1.0/F64(scale))),
              shift_y=pbr?0.f:F32(std::fmod(region->getOriginGlobal().mdV[VY],1.0/F64(scale)));
    const U32 base=static_cast<U32>(scene.vertices.size()), first=static_cast<U32>(scene.indices.size());
    // Each height once, then the slopes from the neighbouring points: reading
    // the land five times per point made big draw distances slow to capture.
    const F32 step_x=(right-left)/F32(cells_x), step_y=(top-bottom)/F32(cells_y);
    std::vector<F32> heights(std::size_t(edge)*(cells_y+1));
    for (U32 y=0;y<=cells_y;++y) for (U32 x=0;x<edge;++x)
        heights[std::size_t(y)*edge+x]=land.resolveHeightRegion(left+step_x*F32(x),bottom+step_y*F32(y));
    const auto height=[&](U32 x,U32 y) { return heights[std::size_t(y)*edge+x]; };
    for (U32 y=0;y<=cells_y;++y) for (U32 x=0;x<edge;++x)
    {
        const F32 px=left+step_x*F32(x), py=bottom+step_y*F32(y);
        const F32 z=height(x,y);
        const U32 x0=x>0?x-1:x, x1=x<cells_x?x+1:x, y0=y>0?y-1:y, y1=y<cells_y?y+1:y;
        const F32 dx=(height(x1,y)-height(x0,y))/llmax(step_x*F32(x1-x0),1e-3f);
        const F32 dy=(height(x,y1)-height(x,y0))/llmax(step_y*F32(y1-y0),1e-3f);
        const auto normal=glm::normalize(glm::vec3(-dx,-dy,1.f));
        AeloRenderVertex vertex{{px+origin.mV[0],py+origin.mV[1],z+origin.mV[2]}, {normal.x,normal.y,normal.z}, {1.f,1.f,1.f,1.f}, {0.f,0.f}};
        if (textured)
        {
            // Weights of the four layers: the two either side of the composition value.
            const F32 value=llclamp(region->getCompositionXY(S32(px),S32(py)),0.f,3.f);
            for (S32 i=0;i<4;++i) vertex.color[i]=llmax(0.f,1.f-std::abs(value-F32(i)));
            vertex.uv[0]=(px+shift_x)*scale; vertex.uv[1]=pbr?-py*scale:(py+shift_y)*scale;
        }
        else
        {
            // No ground textures known: sand near the water, grass above it.
            const F32 shore=llclamp((z-region->getWaterHeight()+2.f)/8.f,0.f,1.f);
            const auto color=glm::mix(glm::vec3(.56f,.49f,.32f),glm::vec3(.29f,.39f,.20f),shore);
            vertex.color[0]=color.r; vertex.color[1]=color.g; vertex.color[2]=color.b;
            vertex.uv[0]=px/16.f; vertex.uv[1]=py/16.f;
        }
        scene.vertices.push_back(vertex); scene.influences.push_back({});
    }
    for (U32 y=0;y<cells_y;++y) for (U32 x=0;x<cells_x;++x)
    { const U32 i=base+y*edge+x; for (U32 value:{i,i+1,i+edge,i+1,i+edge+1,i+edge}) scene.indices.push_back(value); }
    AeloRenderDraw ground=aelo_renderer_draw(first,cells_x*cells_y*6,AELO_RENDERER_NO_TEXTURE,0);
    if (textured)
    {
        ground.flags=AELO_RENDERER_TERRAIN|AELO_RENDERER_OPAQUE;
        ground.texture_index=layer[0]; ground.normal_texture=layer[1]; ground.specular_texture=layer[2]; ground.emissive_texture=layer[3];
    }
    // Ground hidden from the Develop menu: its points go again.
    const U32 shown=shownTypes();
    if (shown&SHOW_GROUND) scene.draws.push_back(ground);
    else { scene.indices.resize(first); scene.vertices.resize(base); scene.influences.resize(base); }
    if (!(shown&SHOW_WATER)) return;
    const U32 water=static_cast<U32>(scene.vertices.size()), start=static_cast<U32>(scene.indices.size());
    for (const auto& xy:std::array<glm::vec2,4>{glm::vec2(left,bottom),glm::vec2(right,bottom),glm::vec2(left,top),glm::vec2(right,top)})
    {
        scene.vertices.push_back({{xy.x+origin.mV[0],xy.y+origin.mV[1],region->getWaterHeight()+origin.mV[2]}, {0.f,0.f,1.f}, {1.f,1.f,1.f,1.f}, {xy.x,xy.y}});
        scene.influences.push_back({});
    }
    for (U32 index:{0u,1u,2u,1u,3u,2u}) scene.indices.push_back(water+index);
    scene.draws.push_back(aelo_renderer_draw(start,6,AELO_RENDERER_NO_TEXTURE,AELO_RENDERER_WATER|AELO_RENDERER_ALPHA_BLEND));
}

// Ground and water of every region within reach of the camera (metres).
void appendTerrain(Snapshot& scene, std::map<LLUUID,U32>& textures, F32 reach=48.f)
{
    for (auto* region:LLWorld::getInstance()->getRegionList()) appendRegionTerrain(scene,textures,region,reach);
}

// A viewer setting, kept in range; missing or broken values use the default.
F32 lookSetting(const char* name, F32 low, F32 high, F32 fallback)
{
    if (!gSavedSettings.controlExists(name)) return fallback;
    const F32 value=gSavedSettings.getF32(name);
    return std::isfinite(value) ? llclamp(value,low,high) : fallback;
}
bool lookFlag(const char* name, bool fallback)
{
    return gSavedSettings.controlExists(name) ? gSavedSettings.getBOOL(name) : fallback;
}
// A whole-number viewer setting (signed or not); missing ones use the default.
S32 lookNumber(const char* name, S32 fallback)
{
    if (!gSavedSettings.controlExists(name)) return fallback;
    const LLSD value=gSavedSettings.getControl(name)->getValue();
    return value.isInteger() ? value.asInteger() : fallback;
}

// Depth of field strength while it is switched on and the slider is at 0.
constexpr F32 DEFAULT_FOCUS=.45f;
// The preview's own picture options (Rust preview settings), read fresh for
// every frame so the sliders change the picture straight away.
void pictureOptions(AeloRenderEnvironment& env)
{
    // Above 100% only where the card has video memory to spare (see largestPictureScale).
    env.quality[0]=std::min(lookSetting("AeloRustPreviewScale",.5f,2.f,1.f),largestPictureScale());
    // Smooth edges also follow the Graphics menu's Anti-aliasing: None turns them off.
    env.quality[1]=lookFlag("AeloRustPreviewSmoothEdges",true) && lookNumber("RenderFSAAType",2)>0 ? 1.f : 0.f;
    env.quality[2]=lookSetting("AeloRustPreviewSharpen",0.f,1.f,.3f);
    env.quality[3]=lookSetting("AeloRustPreviewContactShadows",0.f,1.f,.6f);
    env.lighting[0]=lookSetting("AeloRustPreviewShadowSoftness",0.f,1.f,.5f);
    env.lighting[1]=lookSetting("AeloRustPreviewCornerShading",0.f,1.5f,.8f);
    env.lighting[2]=lookSetting("AeloRustPreviewGlow",0.f,2.f,1.f);
    // Reflections also follow the Graphics menu's reflection switch and detail.
    env.lighting[3]=lookFlag("AeloRustPreviewReflections",true) && lookFlag("RenderReflectionsEnabled",true) &&
        lookNumber("RenderReflectionProbeDetail",1)>=0 ? 1.f : 0.f;
    // Shadows set to None in the Graphics menu: none in Rust either.
    env.options=lookNumber("RenderShadowDetail",1)<=0 ? AELO_RENDERER_ENVIRONMENT_NO_SHADOWS : 0u;
    env.finish[0]=lookSetting("AeloRustPreviewBloom",0.f,1.f,.25f);
    env.finish[1]=lookSetting("AeloRustPreviewVignette",0.f,1.f,.1f);
    env.finish[2]=lookSetting("AeloRustPreviewSunRays",0.f,1.f,.35f);
    // Depth of field follows the Graphics menu's Depth of Field switch, as
    // OpenGL's does; the Rust slider only sets how strong it is.
    const F32 focus=lookSetting("AeloRustPreviewFocus",0.f,1.f,0.f);
    env.finish[3]=lookFlag("RenderDepthOfField",false) ? (focus>0.f ? focus : DEFAULT_FOCUS) : 0.f;
}

// Ready-made looks for the preview's Look menu.
void applyPicturePreset(const std::string& name)
{
    struct Look { F32 scale; bool smooth; F32 sharpen, contact, softness, corners, glow; bool reflections; F32 bloom, vignette, rays; };
    const Look fast{.75f,true,.4f,0.f,.3f,.6f,1.f,false,0.f,0.f,0.f};
    const Look balanced{1.f,true,.3f,.6f,.5f,.8f,1.f,true,.25f,.1f,.35f};
    const Look beautiful{1.5f,true,.35f,.9f,.7f,1.f,1.2f,true,.45f,.2f,.6f};
    const Look& look=name=="fast"?fast:name=="beautiful"?beautiful:balanced;
    gSavedSettings.setF32("AeloRustPreviewScale",look.scale);
    gSavedSettings.setBOOL("AeloRustPreviewSmoothEdges",look.smooth);
    gSavedSettings.setF32("AeloRustPreviewSharpen",look.sharpen);
    gSavedSettings.setF32("AeloRustPreviewContactShadows",look.contact);
    gSavedSettings.setF32("AeloRustPreviewShadowSoftness",look.softness);
    gSavedSettings.setF32("AeloRustPreviewCornerShading",look.corners);
    gSavedSettings.setF32("AeloRustPreviewGlow",look.glow);
    gSavedSettings.setBOOL("AeloRustPreviewReflections",look.reflections);
    gSavedSettings.setF32("AeloRustPreviewBloom",look.bloom);
    gSavedSettings.setF32("AeloRustPreviewVignette",look.vignette);
    gSavedSettings.setF32("AeloRustPreviewSunRays",look.rays);
}

// The main view's exposure, tone curve and colour grade, read the same way
// the viewer's own tone pass reads them, so the preview matches it.
void captureTone(AeloRenderEnvironment& env)
{
    const auto sky=LLEnvironment::instance().getCurrentSky();
    const bool adjust=lookFlag("RenderSkyAutoAdjustLegacy",false);
    const bool dynamic=lookFlag("RenderDynamicExposureEnabled",true)&&!lookFlag("AurexaGraphicsLockExposure",false);
    F32 low=1.f, high=1.f;
    if (sky&&lookFlag("RenderUseExposureSkySettings",false))
    {
        const F32 offset=sky->getHDROffset(adjust);
        low=dynamic?offset-sky->getHDRMin(adjust):offset;
        high=dynamic?offset+sky->getHDRMax(adjust):offset;
    }
    else if (sky&&dynamic&&sky->getReflectionProbeAmbiance(adjust)>0.f)
    {
        const F32 scale=sqrtf(llmax(sky->getGamma(),0.f))*2.f;
        if (scale>1.f) { low=1.f/scale; high=scale; }
    }
    low=std::isfinite(low)?llclamp(low,.05f,16.f):1.f;
    high=std::isfinite(high)?llclamp(high,low,16.f):low;
    env.tone[0]=lookSetting("RenderExposure",.5f,4.f,1.f);
    env.tone[1]=low; env.tone[2]=high;
    env.tone[3]=lookSetting("RenderDynamicExposureCoefficient",.01f,4.f,.175f);

    const bool grade=lookFlag("AurexaGraphicsEnabled",false)&&!lookFlag("AurexaEffectsCompare",false);
    env.curve[0]=gSavedSettings.controlExists("RenderTonemapType")&&gSavedSettings.getU32("RenderTonemapType")==1?1.f:0.f;
    const F32 sky_mix=sky?sky->getTonemapMix(adjust):1.f;
    env.curve[1]=grade?lookSetting("AurexaGraphicsToneMix",0.f,1.f,.95f):(std::isfinite(sky_mix)?llclamp(sky_mix,0.f,1.f):1.f);
    env.curve[2]=0.f;
    env.curve[3]=grade?lookSetting("AurexaEffectsVibrance",-1.f,1.f,0.f):0.f;
    env.grade[0]=grade?lookSetting("AurexaGraphicsStrength",0.f,1.f,.8f):0.f;
    env.grade[1]=lookSetting("AurexaGraphicsContrast",.5f,2.f,1.f);
    env.grade[2]=lookSetting("AurexaGraphicsSaturation",0.f,2.5f,1.f);
    env.grade[3]=lookSetting("AurexaGraphicsWarmth",-1.f,1.f,0.f);
    env.levels[0]=lookSetting("AurexaEffectsBlackPoint",0.f,.4f,0.f);
    env.levels[1]=lookSetting("AurexaEffectsWhitePoint",.5f,1.f,1.f);
    env.levels[2]=lookSetting("AurexaEffectsGamma",.5f,2.f,1.f);
    env.levels[3]=lookSetting("AurexaEffectsFade",0.f,1.f,0.f);
    pictureOptions(env);
}

// The current sky, sun or moon, clouds and water colour. Live world previews
// read it again every frame, so time-of-day and sky changes show at once.
void captureSky(AeloRenderEnvironment& env)
{
    const auto sky=LLEnvironment::instance().getCurrentSky();
    const auto water=LLEnvironment::instance().getCurrentWater();
    const auto color=[](F32* output,const auto& input) { for(S32 i=0;i<3;++i) output[i]=llclamp(input.mV[i],0.f,8.f); output[3]=1.f; };
    env.sun_direction[2]=1.f; env.sun_color[0]=env.sun_color[1]=env.sun_color[2]=.7f;
    env.ambient[0]=env.ambient[1]=env.ambient[2]=.3f;
    const LLColor3 blue(.15f,.35f,.65f), horizon(.6f,.7f,.8f), water_color(.04f,.18f,.24f);
    color(env.sky_color,blue); color(env.horizon_color,horizon); color(env.fog_color_density,horizon); color(env.water_color,water_color);
    if (sky)
    {
        // Whichever of sun or moon lights the scene, as the viewer does.
        std::copy_n(sky->getLightDirection().mV,3,env.sun_direction);
        color(env.sun_color,sky->getLightDiffuse()); color(env.ambient,sky->getAmbientColorClamped());
        color(env.sky_color,sky->getBlueDensity()); color(env.horizon_color,sky->getBlueHorizon());
        color(env.fog_color_density,sky->getHazeColor()); env.parameters[1]=gPipeline.hasRenderType(LLPipeline::RENDER_TYPE_CLOUDS) ? llclamp(sky->getCloudShadow(),0.f,1.f) : 0.f;
        // The main view brightens sun and sky light by these settings.
        if (sky->getReflectionProbeAmbiance(lookFlag("RenderSkyAutoAdjustLegacy",false))>0.f)
        {
            const F32 sun=lookSetting("RenderSkySunlightScale",0.f,4.f,1.5f), ambient=lookSetting("RenderSkyAmbientScale",0.f,4.f,1.5f);
            for (S32 i=0;i<3;++i) { env.sun_color[i]=llmin(env.sun_color[i]*sun,32.f); env.ambient[i]=llmin(env.ambient[i]*ambient,32.f); }
        }
    }
    if (water) color(env.water_color,water->getWaterFogColor());
    // Ripples travel with the water's two wave winds, as strong as its normal map is.
    std::fill(std::begin(env.waves),std::end(env.waves),0.f);
    std::fill(std::begin(env.ripples),std::end(env.ripples),0.f);
    env.ripples[0]=1.f;
    if (water)
    {
        const auto first=water->getWave1Dir(), second=water->getWave2Dir();
        const F32 winds[4]={first.mV[0],first.mV[1],second.mV[0],second.mV[1]};
        for (S32 k=0;k<4;++k) env.waves[k]=std::isfinite(winds[k]) ? llclamp(winds[k],-100.f,100.f) : 0.f;
        const auto scale=water->getNormalScale();
        const F32 strength=(scale.mV[0]+scale.mV[1]+scale.mV[2])/6.f;
        env.ripples[0]=std::isfinite(strength) ? llclamp(strength,0.f,4.f) : 1.f;
    }
    env.fog_color_density[3]=.04f; env.water_color[3]=.72f; env.parameters[2]=1.f/32.f;
    // Transparent water switched off: water you cannot see into, as OpenGL draws it.
    if (!lookFlag("RenderTransparentWater",true)) env.water_color[3]=1.f;
}

void captureEnvironment(Snapshot& scene)
{
    auto& env=scene.environment; env={}; env.struct_size=static_cast<U32>(sizeof(env)); env.abi_version=AELO_RENDERER_ABI; env.enabled=1;
    captureSky(env);
    // The nearest local lights, in the scene's own units.
    std::sort(scene.lights.begin(),scene.lights.end(),[](const auto& a,const auto& b) { return a.first<b.first; });
    const F32 unit=glm::length(glm::vec3(scene.normalization[0]));
    std::fill(std::begin(env.projector_textures),std::end(env.projector_textures),AELO_RENDERER_NO_TEXTURE);
    // As many as the Graphics menu's local light count allows (none when 0).
    const U32 most_lights=U32(llclamp(lookNumber("RenderLocalLightCount",256),0,S32(AELO_RENDERER_MAX_LIGHTS)));
    for (const auto& [gap,light]:scene.lights)
    {
        if (env.light_count>=most_lights) break;
        const auto place=scene.normalization*glm::vec4(light[0],light[1],light[2],1.f);
        auto& slot=env.lights[env.light_count++];
        slot[0]=place.x; slot[1]=place.y; slot[2]=place.z; slot[3]=llmax(light[3]*unit,.0001f);
        for (S32 i=4;i<7;++i) slot[i]=llclamp(light[i],0.f,32.f);
        slot[7]=llclamp(light[7],0.f,16.f);
        if (light[11]>0.f && std::isfinite(light[8]+light[9]+light[10]+light[11]))
        {
            auto& spot=env.spots[env.light_count-1];
            spot[0]=light[8]; spot[1]=light[9]; spot[2]=light[10]; spot[3]=llclamp(light[11],.01f,1.f);
            // Its picture, with the way that picture's top faces.
            auto& projector=env.projectors[env.light_count-1];
            const glm::vec3 up(light[12],light[13],light[14]);
            projector[3]=std::isfinite(light[15]) ? llclamp(light[15],0.f,1.f) : 0.f;
            if (light[16]>=0.f && std::isfinite(glm::dot(up,up)) && std::abs(glm::length(up)-1.f)<.005f &&
                std::abs(glm::dot(up,glm::vec3(light[8],light[9],light[10])))<.99f)
            {
                projector[0]=up.x; projector[1]=up.y; projector[2]=up.z;
                env.projector_textures[env.light_count-1]=U32(light[16]);
            }
        }
    }
    // The camera in scene units: world captures share one middle (see
    // worldCentre), so the camera is not always at the origin.
    const auto* camera=LLViewerCamera::getInstance();
    const auto at=scene.normalization*glm::vec4(camera->getOrigin().mV[0],camera->getOrigin().mV[1],camera->getOrigin().mV[2],1.f);
    scene.eye.set(at.x,at.y,at.z);
    scene.target=scene.eye+camera->getAtAxis(); scene.up=camera->getUpAxis(); scene.fov=camera->getView();
}
