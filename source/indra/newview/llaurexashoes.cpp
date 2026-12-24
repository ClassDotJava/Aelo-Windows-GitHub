/** Shoe contact: the soles of whatever is on your feet, on the floor you see.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * One click reads the shoes (or the bare feet) you stand on, sets your hover
 * height to them and keeps it right from then on. The rules are in
 * llaurexashoecontact.h; the window is llaeloshoecontact.h. Meshes are only
 * read, never edited or selected. */
#include "llviewerprecompiledheaders.h"
#include "llaurexashoes.h"
#include "llaurexafootwear.h"
#include "llaurexashoecontact.h"
#include "llaeloshoecontact.h"
#include "llaeloworldline.h"
#include "llaurexapose.h"
#include "llagent.h"
#include "llagentwearables.h"
#include "llappearancemgr.h"
#include "llvoavatarself.h"
#include "llviewerjointattachment.h"
#include "llvovolume.h"
#include "llviewercontrol.h"
#include "llviewerregion.h"
#include "llvolume.h"
#include "lltextureentry.h"
#include "llgltfmaterial.h"
#include "llmodel.h"
#include "llskinningutil.h"
#include "lldrawable.h"
#include "llface.h"
#include "llfetchedgltfmaterial.h"
#include "llfocusmgr.h"
#include "llmaterial.h"
#include "llnotificationsutil.h"
#include "llviewerinventory.h"
#include "llviewerobjectlist.h"
#include "pipeline.h"
#include <unordered_map>
#include "llmatrix4a.h"
#include "lljoint.h"
#include "llworld.h"
#include "workqueue.h"
#include <limits>
#include <vector>
#include <cmath>
#include <algorithm>
#include <set>
#include <functional>
#include <string>
#include "llinventorymodel.h"
namespace {
struct FootFrame
{
    LLVector3 toe;
    LLVector3 forward;
    LLVector3 side;
    F32 length = 0.f;
};

struct FootwearProbe
{
    LLUUID avatar;
    LLUUID region;
    U64 generation = 0;
    F64 nextScan = 0.;
    bool pending = false;
    std::string summary;
    std::string details;
};

FootwearProbe selfProbe, hoverProbe;

// 0: mostly moves with the feet (shoes, mesh feet), 1: loose objects near them,
// 2: little of it on the feet (bodies, clothes), 3: nothing on the feet.
S32 shoeRank(LLViewerObject* object,LLVOAvatar* avatar)
{
    auto* mesh=dynamic_cast<LLVOVolume*>(object);if(!mesh||!mesh->getVolume())return 1;
    const auto* skin=mesh->getSkinInfo();if(!skin)return 1;
    const U32 joints=LLSkinningUtil::getMeshJointCount(skin);
    if(joints==0||joints>LL_MAX_JOINTS_PER_MESH_OBJECT||skin->mJointNames.size()<joints)return 3;
    int jointFeet[LL_MAX_JOINTS_PER_MESH_OBJECT];bool moves=false;
    for(U32 joint=0;joint<joints;++joint){jointFeet[joint]=AurexaShoeContact::jointFoot(skin->mJointNames[joint]);moves|=jointFeet[joint]>=0;}
    if(!moves)return 3;
    const LLVolume* volume=mesh->getVolume();
    S32 valid=0,onFeet=0;
    for(S32 face=0;face<volume->getNumVolumeFaces()&&valid<96;++face){
        const auto& geometry=volume->getVolumeFace(face);if(!geometry.mWeights||geometry.mNumVertices<=0)continue;
        const S32 count=llmin(geometry.mNumVertices,24);
        for(S32 sample=0;sample<count;++sample){
            const S32 i=AurexaShoeContact::sampleVertex(geometry.mNumVertices,sample,count);if(i<0)continue;
            auto* weights=geometry.mWeights[i].getF32ptr();
            if(!AurexaShoeContact::validSkinWeights(weights,S32(joints)))continue;
            ++valid;onFeet+=AurexaShoeContact::weightedFoot(weights,jointFeet)>=0;
        }
    }
    (void)avatar;
    if(valid==0)return 2;
    return onFeet*2>=valid?0:2;
}

bool footFrame(LLVOAvatar& avatar, const char* footName, const char* toeName, FootFrame& frame)
{
    auto* foot = avatar.getJoint(footName);
    auto* toe = avatar.getJoint(toeName);
    if (!foot || !toe) return false;
    frame.toe = toe->getWorldPosition();
    frame.forward = frame.toe - foot->getWorldPosition();
    frame.length = frame.forward.length();
    frame.forward.mV[VZ] = 0.f;
    if (!frame.toe.isFinite() || !std::isfinite(frame.length) || frame.length < .035f || frame.forward.normalize() < .012f)
        return false;
    frame.side = LLVector3(-frame.forward.mV[VY], frame.forward.mV[VX], 0.f);
    return true;
}

// Copy a fixed number of representative, already-loaded samples. The worker
// never dereferences viewer objects, drawable volumes, or live joint data.
AurexaFootwear::Scan stageFootwear(LLVOAvatar& avatar)
{
    AurexaFootwear::Scan scan;
    const bool self = avatar.isSelf();
    std::set<LLUUID> declaredBody;
    if (self)
    {
        auto outfit = LLAppearanceMgr::instance().getBaseOutfitUUID();
        if(outfit.isNull())outfit=LLAppearanceMgr::instance().getCOF();
        const auto choices = gSavedPerAccountSettings.getLLSD("AeloRigPreviewBodyParts")[outfit.asString()];
        for (const auto* field : {"part_body", "part_feet"})
            if (choices[field].asUUID().notNull()) declaredBody.insert(choices[field].asUUID());
    }
    const bool wearablesReady = !self || gAgentWearables.areWearablesLoaded();
    scan.systemShoes = self && wearablesReady && avatar.isWearingWearableType(LLWearableType::WT_SHOES);
    scan.partial = !avatar.isFullyLoaded() || !wearablesReady;
    FootFrame feet[2];
    if (!footFrame(avatar, "mFootLeft", "mToeLeft", feet[0]) || !footFrame(avatar, "mFootRight", "mToeRight", feet[1]))
    {
        scan.partial = true;
        return scan;
    }
    for (std::size_t side = 0; side < 2; ++side) scan.footLength[side] = feet[side].length;

    struct Part { LLViewerObject* object; int anchor; };
    std::array<Part, 64> parts{};
    std::size_t partCount = 0;
    const auto addPart = [&](LLViewerObject* object, int anchor)
    {
        if (!object || object->isDead()) return;
        if (self && declaredBody.contains(object->getAttachmentItemID())) return;
        if (partCount == parts.size()) { scan.partial = true; return; }
        parts[partCount++] = {object, anchor};
    };
    for (const auto& [index, point] : avatar.mAttachmentPoints)
    {
        if (!point || point->getIsHUDAttachment()) continue;
        const auto& name = point->getName();
        const int anchor = name == "Left Foot" ? 0 : name == "Right Foot" ? 1 : -1;
        for (const auto& object : point->mAttachedObjects) addPart(object.get(), anchor);
    }

    for (std::size_t index = 0; index < partCount; ++index)
        for (const auto& child : parts[index].object->getChildren()) addPart(child.get(), parts[index].anchor);
    // Shoes first, whatever body they're made for: a body's pieces would
    // otherwise use the whole budget before its shoes were read.
    S32 ranks[64];
    for (std::size_t index = 0; index < partCount; ++index) ranks[index] = shoeRank(parts[index].object, &avatar);
    std::size_t order[64];
    for (std::size_t index = 0; index < partCount; ++index) order[index] = index;
    std::stable_sort(order, order + partCount, [&](std::size_t a, std::size_t b) { return ranks[a] < ranks[b]; });

    int budget = 2600;
    for (std::size_t step = 0; step < partCount; ++step)
    {
        const auto [object, anchor] = parts[order[step]];
        const auto* mesh = dynamic_cast<LLVOVolume*>(object);
        if (!mesh || mesh->getControlAvatar()) continue;
        if (!mesh->mDrawable || !mesh->getVolume() || (mesh->isMesh() && !mesh->getVolume()->isMeshAssetLoaded()))
        {
            scan.partial = true;
            continue;
        }
        const auto* volume = mesh->getVolume();
        const auto* skin = mesh->getSkinInfo();
        if (mesh->isMesh() && !skin && !mesh->isSkinInfoUnavaliable())
        {
            scan.partial = true;
            continue;
        }
        if (!skin && anchor < 0)
        {
            const LLVector3 center = mesh->getRenderPosition();
            if ((center - feet[0].toe).lengthSquared() > .75f && (center - feet[1].toe).lengthSquared() > .75f)
                continue;
        }
        LLMatrix4a palette[LL_MAX_JOINTS_PER_MESH_OBJECT];
        int sides[LL_MAX_JOINTS_PER_MESH_OBJECT];
        U32 joints = 0;
        if (skin)
        {
            joints = LLSkinningUtil::getMeshJointCount(skin);
            if (!joints || joints > LL_MAX_JOINTS_PER_MESH_OBJECT || skin->mInvBindMatrix.size() < joints || skin->mJointNames.size() < joints)
            {
                scan.partial = true;
                continue;
            }
            bool hasFootJoint = false;
            for (U32 joint = 0; joint < joints; ++joint)
            {
                sides[joint] = AurexaShoeContact::jointFoot(skin->mJointNames[joint]);
                hasFootJoint |= sides[joint] >= 0;
            }
            if (!hasFootJoint) continue;
            LLSkinningUtil::initSkinningMatrixPalette(palette, static_cast<S32>(joints), skin, &avatar);
        }
        if (budget <= 0) { scan.partial = true; break; }

        AurexaFootwear::Shape shape;
        shape.rigged = skin != nullptr;
        if (anchor >= 0) shape.anchored[static_cast<std::size_t>(anchor)] = true;
        const S32 maxFaces = llmin(volume->getNumVolumeFaces(), mesh->getNumTEs());
        const S32 perFace = llclamp(144 / llmax(1, maxFaces), 5, 144);
        for (S32 face = 0; face < maxFaces && budget > 0; ++face)
        {
            const auto* te = mesh->getTE(static_cast<U8>(face));
            if (!te) continue;
            const auto* material = te->getGLTFRenderMaterial();
            if (!AurexaShoeContact::visibleFace(te->getColor().mV[3], material != nullptr,
                material && material->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE,
                material ? material->mBaseColor.mV[3] : 1.f)) continue;
            const auto& geometry = volume->getVolumeFace(face);
            if (!geometry.mPositions || (skin && !geometry.mWeights)) continue;
            const S32 count = llmin(geometry.mNumVertices, perFace);
            for (S32 sample = 0; sample < count && budget > 0; ++sample, --budget)
            {
                const S32 vertex = AurexaShoeContact::sampleVertex(geometry.mNumVertices, sample, count);
                LLVector3 position;
                int weighted = -1;
                if (skin)
                {
                    auto packed = geometry.mWeights[vertex];
                    F32* weights = packed.getF32ptr();
                    if (!AurexaShoeContact::validSkinWeights(weights, static_cast<S32>(joints))) continue;
                    weighted = AurexaShoeContact::weightedFoot(weights, sides);
                    if (weighted < 0) { ++shape.outside; continue; }
                    LLMatrix4a transform;
                    LLVector4a bound, posed;
                    LLSkinningUtil::getPerVertexSkinMatrix(weights, palette, false, transform, joints);
                    skin->mBindShapeMatrix.affineTransform(geometry.mPositions[vertex], bound);
                    transform.affineTransform(bound, posed);
                    position = LLVector3(posed.getF32ptr());
                }
                else position = mesh->volumePositionToAgent(LLVector3(geometry.mPositions[vertex].getF32ptr()));
                if (!position.isFinite()) continue;
                const int closest = (position - feet[0].toe).lengthSquared() <= (position - feet[1].toe).lengthSquared() ? 0 : 1;
                const auto side = static_cast<std::size_t>(weighted >= 0 ? weighted : anchor >= 0 ? anchor : closest);
                const auto& frame = feet[side];
                const LLVector3 delta = position - frame.toe;
                const F32 forward = 1.f + delta * frame.forward / frame.length;
                const F32 lateral = delta * frame.side / frame.length;
                const F32 up = delta.mV[VZ] / frame.length;
                if (forward < -.85f || forward > 2.4f || std::abs(lateral) > 1.2f || up < -1.8f || up > 6.f)
                {
                    ++shape.outside;
                    continue;
                }
                shape.feet[side].push_back({forward, lateral, up});
                shape.weighted[side] = weighted >= 0;
            }
        }
        if (!shape.feet[0].empty() || !shape.feet[1].empty()) scan.shapes.push_back(std::move(shape));
    }
    // An avatar without attachments can show visible system feet. An unknown
    // custom body or obscured foot does not establish barefoot on its own.
    scan.bareFeetVisible = self && !scan.partial && partCount == 0 &&
        avatar.isTextureVisible(LLAvatarAppearanceDefines::TEX_LOWER_BAKED);
    return scan;
}

void updateFootwearProbe(LLVOAvatar& avatar, FootwearProbe& probe)
{
    if (avatar.isDead() || !avatar.isBuilt() || !avatar.getRegion() || !gAgent.getRegion() ||
        (!avatar.isSelf() && avatar.isImpostor())) return;
    const auto& region = gAgent.getRegion()->getRegionID();
    if (probe.avatar != avatar.getID() || probe.region != region)
    {
        probe.avatar = avatar.getID();
        probe.region = region;
        ++probe.generation;
        probe.nextScan = 0.;
        probe.pending = false;
        probe.summary.clear();
        probe.details.clear();
    }
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (probe.pending || now < probe.nextScan) return;
    probe.nextScan = now + (avatar.isSelf() ? 2. : 3.);
    if (avatar.isSitting() || avatar.getVelocity().lengthSquared() > .16f) return;
    const auto main = LL::WorkQueue::getInstance("mainloop");
    const auto worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    auto scan = stageFootwear(avatar);
    const U64 generation = probe.generation;
    probe.pending = main->postTo(worker, [scan = std::move(scan)] { return AurexaFootwear::classify(scan); },
        [target = &probe, generation](const AurexaFootwear::Result& result)
        {
            if (target->generation != generation) return;
            target->pending = false;
            std::string labels[2];
            std::string descriptions[2];
            for (std::size_t side = 0; side < result.size(); ++side)
            {
                const auto& foot = result[side];
                labels[side] = AurexaFootwear::label(foot.kind);
                if (foot.heel >= .02f) labels[side] += llformat(" %.0f cm", static_cast<double>(foot.heel) * 100.);
                descriptions[side] = labels[side] + llformat(" · %.0f%% · %zu samples", static_cast<double>(foot.confidence) * 100., foot.samples);
                if (foot.samples)
                    descriptions[side] += llformat(" (%s), platform %.0f cm, shaft %.0f cm, %s toes",
                        foot.rigged ? "rigged" : "unrigged", static_cast<double>(foot.platform) * 100.,
                        static_cast<double>(foot.shaft) * 100., foot.covered ? "covered" : "exposed");
            }
            target->details = "Left: " + descriptions[0] + "\nRight: " + descriptions[1];
            const bool known = std::any_of(result.begin(), result.end(), [](const auto& foot) { return foot.confidence > 0.f; });
            target->summary = !known ? std::string{} : "Footwear: " + (labels[0] == labels[1]
                ? labels[0] : "Left " + labels[0] + " · Right " + labels[1]);
        });
}

// ---------------------------------------------------------------------------
// Reading the soles

using AeloShoes::State;
namespace Rules = AurexaShoeContact;

// One foot, from its bones.
struct FootBones
{
    LLVector3 ankle, ball, toe;
    LLVector3 along, across; // level with the floor
    F32 length = 0.f;
    Rules::FootPlan plan;
};

bool footBones(LLVOAvatar& av, S32 side, FootBones& foot)
{
    auto* ankle = av.getJoint(side ? "mAnkleRight" : "mAnkleLeft");
    auto* ball = av.getJoint(side ? "mFootRight" : "mFootLeft");
    auto* toe = av.getJoint(side ? "mToeRight" : "mToeLeft");
    if (!ankle || !ball || !toe) return false;
    foot.ankle = ankle->getWorldPosition();
    foot.ball = ball->getWorldPosition();
    foot.toe = toe->getWorldPosition();
    if (!foot.ankle.isFinite() || !foot.ball.isFinite() || !foot.toe.isFinite()) return false;
    const LLVector3 reach = foot.toe - foot.ankle;
    foot.length = reach.length();
    if (foot.length < .03f) return false;
    foot.along = reach;
    foot.along.mV[VZ] = 0.f;
    // In ballet heels the foot points straight down: use the way you face.
    if (foot.along.length() < foot.length * .15f)
    {
        foot.along = LLVector3::x_axis * av.mRoot->getWorldRotation();
        foot.along.mV[VZ] = 0.f;
    }
    if (foot.along.normalize() < .001f) return false;
    foot.across = LLVector3(-foot.along.mV[VY], foot.along.mV[VX], 0.f);
    foot.plan.ball = ((foot.ball - foot.ankle) * foot.along) / foot.length;
    foot.plan.toe = (reach * foot.along) / foot.length;
    return true;
}

// A worn mesh in the pose you are in now.
class PosedMesh
{
public:
    // False when no part of it moves with a foot.
    bool begin(LLVOVolume& mesh, LLVOAvatar& av)
    {
        mMesh = &mesh;
        mVolume = mesh.getVolume();
        mSkin = mesh.getSkinInfo();
        mJoints = 0;
        if (!mVolume || mesh.getControlAvatar()) return false;
        if (!mSkin) return true;
        mJoints = LLSkinningUtil::getMeshJointCount(mSkin);
        if (!mJoints || mJoints > LL_MAX_JOINTS_PER_MESH_OBJECT || mSkin->mInvBindMatrix.size() < mJoints ||
            mSkin->mJointNames.size() < mJoints) return false;
        bool any = false;
        for (U32 joint = 0; joint < mJoints; ++joint)
        {
            mSides[joint] = Rules::soleJoint(mSkin->mJointNames[joint]);
            any |= mSides[joint] >= 0;
        }
        if (any) LLSkinningUtil::initSkinningMatrixPalette(mPalette, S32(mJoints), mSkin, &av);
        return any;
    }
    // Which foot a point moves with: 0 left, 1 right, -1 neither, -2 no telling. Unrigged: -1.
    S32 foot(const LLVolumeFace& face, S32 vertex) const
    {
        if (!mSkin) return -1;
        if (!face.mWeights) return -2;
        const F32* weights = face.mWeights[vertex].getF32ptr();
        return Rules::validSkinWeights(weights, S32(mJoints)) ? Rules::weightedFoot(weights, mSides) : -2;
    }
    LLVector3 place(const LLVolumeFace& face, S32 vertex) const
    {
        if (!mSkin) return mMesh->volumePositionToAgent(LLVector3(face.mPositions[vertex].getF32ptr()));
        LLMatrix4a turn;
        LLVector4a bound, posed;
        LLVector4a weights = face.mWeights[vertex];
        LLSkinningUtil::getPerVertexSkinMatrix(weights.getF32ptr(), mPalette, false, turn, mJoints);
        mSkin->mBindShapeMatrix.affineTransform(face.mPositions[vertex], bound);
        turn.affineTransform(bound, posed);
        return LLVector3(posed.getF32ptr());
    }
    bool rigged() const { return mSkin != nullptr; }
    const LLVolume* volume() const { return mVolume; }

private:
    LLVOVolume* mMesh = nullptr;
    const LLVolume* mVolume = nullptr;
    const LLMeshSkinInfo* mSkin = nullptr;
    U32 mJoints = 0;
    LLMatrix4a mPalette[LL_MAX_JOINTS_PER_MESH_OBJECT];
    int mSides[LL_MAX_JOINTS_PER_MESH_OBJECT];
};

// You can't stand on what isn't there to see: a face turned invisible, or the
// part of a body that an alpha layer or a see-through picture leaves out.
class FaceLook
{
public:
    FaceLook(LLVOVolume& mesh, S32 index)
    {
        const auto* te = index < mesh.getNumTEs() ? mesh.getTE(U8(index)) : nullptr;
        if (!te) return;
        auto* material = te->getGLTFRenderMaterial();
        mShown = Rules::visibleFace(te->getColor().mV[3], material != nullptr,
            material && material->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE, material ? material->mBaseColor.mV[3] : 1.f);
        if (!mShown) return;
        LLViewerTexture* picture = nullptr;
        if (material)
        {
            const auto* fetched = dynamic_cast<const LLFetchedGLTFMaterial*>(material);
            if (material->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE || !fetched || !(material->
                mTextureTransform[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR] == LLGLTFMaterial::TextureTransform())) return;
            picture = fetched->mBaseColorTexture.get();
        }
        else
        {
            if (const auto params = te->getMaterialParams())
            {
                const U8 mode = params->getDiffuseAlphaMode();
                if (mode == LLMaterial::DIFFUSE_ALPHA_MODE_NONE || mode == LLMaterial::DIFFUSE_ALPHA_MODE_EMISSIVE ||
                    (mode == LLMaterial::DIFFUSE_ALPHA_MODE_MASK && params->getAlphaMaskCutoff() == 0)) return;
            }
            if (te->getTexGen() != LLTextureEntry::TEX_GEN_DEFAULT || index >= mesh.mDrawable->getNumFaces()) return;
            mFace = mesh.mDrawable->getFace(index);
            picture = mFace ? mFace->getTexture() : nullptr;
        }
        if (!picture) return;
        mSure = picture->hasGLTexture();
        if (mSure) mPicture = picture;
    }
    bool shown() const { return mShown; }
    bool sure() const { return mSure; } // its picture is loaded, or it needs none
    bool shows(const LLVolumeFace& face, S32 vertex) const
    {
        if (!mShown) return false;
        if (!mPicture || !face.mTexCoords) return true;
        LLVector2 at = face.mTexCoords[vertex];
        if (mFace) at = mFace->surfaceToTexture(at, face.mPositions[vertex], face.mPositions[vertex]);
        return mPicture->getMask(at);
    }

private:
    bool mShown = false, mSure = true;
    LLFace* mFace = nullptr;
    LLViewerTexture* mPicture = nullptr;
};

// The points of your soles, found once and then followed.
struct Touch { S32 piece = 0, face = 0, vertex = 0; };
struct Piece { LLUUID object; const void* volume = nullptr; S32 detail = 0; };
struct Soles
{
    std::vector<Piece> pieces;
    std::array<std::vector<Touch>, 2> touch;
    std::string name; // what you stand on, for what is remembered about it
    void clear() { *this = Soles(); }
};
struct Spot : Rules::FootSpot { Touch at; };

LLVOVolume* wornMesh(LLViewerObject* object)
{
    auto* mesh = object && !object->isDead() ? dynamic_cast<LLVOVolume*>(object) : nullptr;
    return mesh && mesh->mDrawable && mesh->getVolume() ? mesh : nullptr;
}

// Still coming in. It would be read as a placeholder, or as not rigged.
bool stillLoading(LLVOVolume& mesh)
{
    return mesh.isMesh() && (!mesh.getVolume()->isMeshAssetLoaded() ||
        (!mesh.getSkinInfo() && !mesh.isSkinInfoUnavaliable()));
}

template<class Visit> void eachWorn(LLVOAvatar& av, Visit&& visit)
{
    for (const auto& [index, point] : av.mAttachmentPoints)
    {
        if (!point || point->getIsHUDAttachment()) continue;
        const auto& name = point->getName();
        const bool atFoot = name == "Left Foot" || name == "Right Foot";
        for (const auto& object : point->mAttachedObjects)
        {
            if (!object || object->isDead()) continue;
            visit(object.get(), object.get(), atFoot);
            for (const auto& child : object->getChildren()) visit(object.get(), child.get(), atFoot);
        }
    }
}

// Finds what you stand on and the points of its soles. False when your skeleton
// isn't there yet. Nothing found: your avatar's own feet, from their bones.
bool findSoles(LLVOAvatar& av, Soles& soles, bool& loading)
{
    soles.clear();
    loading = false;
    FootBones feet[2];
    if (!footBones(av, 0, feet[0]) || !footBones(av, 1, feet[1])) return false;

    struct Worn
    {
        LLViewerObject* root = nullptr;
        bool rigged = false, seen = true;
        S32 points = 0, onFeet = 0;
        std::vector<Spot> spots[2];
    };
    std::vector<Worn> worn;
    static PosedMesh posed;
    eachWorn(av, [&](LLViewerObject* root, LLViewerObject* object, bool atFoot)
    {
        auto* mesh = wornMesh(object);
        if (!mesh) return;
        if (stillLoading(*mesh)) { loading = true; return; }
        if (!mesh->getSkinInfo() && !atFoot)
        {
            const LLVector3 centre = mesh->getRenderPosition();
            if ((centre - feet[0].toe).lengthSquared() > .75f && (centre - feet[1].toe).lengthSquared() > .75f) return;
        }
        if (!posed.begin(*mesh, av)) return;
        if (worn.empty() || worn.back().root != root) { worn.push_back({}); worn.back().root = root; }
        auto& item = worn.back();
        item.rigged |= posed.rigged();
        const auto* volume = posed.volume();
        const S32 piece = S32(soles.pieces.size());
        soles.pieces.push_back({mesh->getID(), volume, mesh->getLOD()});
        S32 all = 0;
        for (S32 index = 0; index < volume->getNumVolumeFaces(); ++index) all += llmax(0, volume->getVolumeFace(index).mNumVertices);
        for (S32 index = 0; index < volume->getNumVolumeFaces(); ++index)
        {
            const auto& face = volume->getVolumeFace(index);
            const FaceLook look(*mesh, index);
            if (!look.shown() || !face.mPositions || face.mNumVertices <= 0) continue;
            const S32 count = Rules::faceSamples(face.mNumVertices, all, 24000);
            for (S32 sample = 0; sample < count; ++sample)
            {
                const S32 vertex = Rules::sampleVertex(face.mNumVertices, sample, count);
                if (vertex < 0) continue;
                S32 side = posed.foot(face, vertex);
                if (side == -2) continue;
                ++item.points;
                if (posed.rigged() && side < 0) continue;
                if (side >= 0) ++item.onFeet;
                const LLVector3 at = posed.place(face, vertex);
                if (!at.isFinite()) continue;
                if (side < 0) side = (at - feet[0].ball).lengthSquared() <= (at - feet[1].ball).lengthSquared() ? 0 : 1;
                const auto& foot = feet[side];
                const LLVector3 from = at - foot.ankle;
                Spot spot;
                spot.along = (from * foot.along) / foot.length;
                spot.across = (from * foot.across) / foot.length;
                spot.height = at.mV[VZ];
                if (from.mV[VZ] > .3f || from.mV[VZ] < -.9f || !Rules::underFoot(foot.plan, spot.along, spot.across) ||
                    !look.shows(face, vertex)) continue;
                item.seen &= look.sure();
                spot.at = {piece, index, vertex};
                item.spots[side].push_back(spot);
            }
        }
    });

    std::set<std::string> names;
    for (S32 side = 0; side < 2; ++side)
    {
        std::vector<Rules::Carrier> choices(worn.size());
        for (size_t i = 0; i < worn.size(); ++i)
        {
            const auto& spots = worn[i].spots[side];
            if (spots.size() < 3) continue;
            std::vector<F32> heights;
            heights.reserve(spots.size());
            for (const auto& spot : spots) heights.push_back(spot.height);
            auto& choice = choices[i];
            choice.low = Rules::contactHeight(heights);
            choice.shoe = !worn[i].rigged || worn[i].onFeet * 10 >= worn[i].points * 3;
            choice.seen = worn[i].seen;
            choice.carries = Rules::carries(feet[side].plan, spots, choice.low, choice.shoe ? .1f : .04f);
        }
        const S32 stood = Rules::standingOn(choices);
        if (stood < 0) continue;
        names.insert(worn[size_t(stood)].root->getAttachmentItemID().asString());
        // The lowest two points of every bit of the underside, so the sole is
        // still followed when a stand rolls the foot onto its heel or toes.
        std::map<S32, std::array<const Spot*, 2>> underside;
        for (const auto& spot : worn[size_t(stood)].spots[side])
        {
            if (spot.height < choices[size_t(stood)].low - .0005f || spot.height > choices[size_t(stood)].low + .08f) continue;
            auto& kept = underside[S32((spot.along + .5f) / .2f) * 3 + S32((spot.across + .45f) / .3f)];
            if (!kept[0] || spot.height < kept[0]->height) { kept[1] = kept[0]; kept[0] = &spot; }
            else if (!kept[1] || spot.height < kept[1]->height) kept[1] = &spot;
        }
        for (const auto& [cell, kept] : underside)
            for (const auto* spot : kept) if (spot) soles.touch[side].push_back(spot->at);
    }
    for (const auto& name : names) soles.name += (soles.name.empty() ? "" : ",") + name;
    if (soles.name.empty()) soles.name = "feet";
    return true;
}

enum class Follow { Fine, Changed, CantTell };

// How high your soles are at this moment. Quick: a few dozen points.
Follow followSoles(LLVOAvatar& av, const Soles& soles, F32 (&heights)[2])
{
    heights[0] = heights[1] = std::numeric_limits<F32>::infinity();
    if (soles.name.empty()) return Follow::Changed;
    if (soles.touch[0].empty() && soles.touch[1].empty())
    {
        // Your avatar's own feet.
        const F32 heel = av.getVisualParamWeight("Heel Height"), platform = av.getVisualParamWeight("Platform Height");
        for (S32 side = 0; side < 2; ++side)
        {
            FootBones foot;
            if (!footBones(av, side, foot)) return Follow::CantTell;
            heights[side] = llmin(foot.ball.mV[VZ], foot.toe.mV[VZ]) - Rules::ownSole(foot.length, heel, platform);
        }
        return Follow::Fine;
    }
    static PosedMesh posed;
    S32 hidden = 0, all = 0;
    for (S32 piece = 0; piece < S32(soles.pieces.size()); ++piece)
    {
        const auto uses = [piece](const Touch& touch) { return touch.piece == piece; };
        if (std::none_of(soles.touch[0].begin(), soles.touch[0].end(), uses) &&
            std::none_of(soles.touch[1].begin(), soles.touch[1].end(), uses)) continue;
        const auto& known = soles.pieces[size_t(piece)];
        auto* mesh = wornMesh(gObjectList.findObject(known.object));
        if (!mesh) return Follow::Changed;
        if (stillLoading(*mesh)) return Follow::CantTell;
        // Drawn with less detail while the camera is far away. That says nothing about the shoe.
        if (mesh->getVolume() != known.volume) return mesh->getLOD() < known.detail ? Follow::CantTell : Follow::Changed;
        if (!posed.begin(*mesh, av)) return Follow::Changed;
        for (S32 side = 0; side < 2; ++side)
            for (const auto& touch : soles.touch[side])
            {
                if (touch.piece != piece) continue;
                if (touch.face >= posed.volume()->getNumVolumeFaces()) return Follow::Changed;
                const auto& face = posed.volume()->getVolumeFace(touch.face);
                if (!face.mPositions || touch.vertex >= face.mNumVertices || (posed.rigged() && !face.mWeights)) return Follow::Changed;
                ++all;
                if (!FaceLook(*mesh, touch.face).shows(face, touch.vertex)) { ++hidden; continue; }
                const LLVector3 at = posed.place(face, touch.vertex);
                if (at.isFinite()) heights[side] = llmin(heights[side], at.mV[VZ]);
            }
    }
    return hidden * 3 > all ? Follow::Changed : Follow::Fine;
}

// ---------------------------------------------------------------------------
// Reading the floor

bool isFloor(LLViewerObject* object)
{
    return object && !object->isAvatar() && !object->isAttachment() &&
        (object->getPCode() == LL_PCODE_VOLUME || object->getPCode() == LLViewerObject::LL_VO_SURFACE_PATCH);
}

F32 floorSeenAt(F32 x, F32 y, F32 told)
{
    const AeloWorldLine::Only floors(&isFloor); // it may be below the screen
    LLVector4a start, end, hit;
    start.set(x, y, told + .35f, 0.f);
    end.set(x, y, told - .45f, 0.f);
    hit = end;
    auto* floor = gPipeline.lineSegmentIntersectInWorld(start, end, false, false, true, false, nullptr, nullptr, nullptr, &hit);
    return isFloor(floor) ? hit[VZ] : std::numeric_limits<F32>::quiet_NaN();
}

// Where the region says you stand. False in the air.
bool floorTold(LLVOAvatar& av, F32& told)
{
    const LLVector3 middle = av.getRenderPosition();
    const LLVector3d start = gAgent.getPosGlobalFromAgent(middle), end = start - LLVector3d(0., 0., 3.);
    LLVector3d ground;
    LLVector3 normal;
    auto& world = LLWorld::instance();
    const F32 part = world.resolveStepHeightGlobal(&av, start, end, ground, normal, nullptr);
    if (!world.getRegionFromPosGlobal(start) || !std::isfinite(part) || part <= 0.f || part >= 1.f || !ground.isFinite()) return false;
    told = gAgent.getPosAgentFromGlobal(ground).mV[VZ];
    return std::isfinite(told);
}

// The hover height that puts your lowest sole on its floor. NaN without a floor.
F32 heightNeeded(LLVOAvatar& av, const F32 (&soles)[2], F32 current)
{
    F32 told = 0.f;
    FootBones feet[2];
    if (!floorTold(av, told) || !footBones(av, 0, feet[0]) || !footBones(av, 1, feet[1])) return std::numeric_limits<F32>::quiet_NaN();
    F32 seen[2];
    for (S32 side = 0; side < 2; ++side)
    {
        const LLVector3 under = (feet[side].ankle + feet[side].toe) * .5f;
        seen[side] = floorSeenAt(under.mV[VX], under.mV[VY], told);
    }
    const LLVector3 middle = av.getRenderPosition();
    const auto floors = Rules::floorsUnder(seen[0], seen[1], floorSeenAt(middle.mV[VX], middle.mV[VY], told), told);
    return current + Rules::liftToFloor(soles[0], soles[1], floors);
}

// How straight your legs are: 1 standing, about half kneeling, 0 lying down.
F32 upright(LLVOAvatar& av)
{
    F32 best = 0.f;
    for (const auto& names : {std::array{"mHipLeft", "mKneeLeft", "mAnkleLeft"}, std::array{"mHipRight", "mKneeRight", "mAnkleRight"}})
    {
        auto *hip = av.getJoint(names[0]), *knee = av.getJoint(names[1]), *ankle = av.getJoint(names[2]);
        if (!hip || !knee || !ankle) return 0.f;
        const LLVector3 top = hip->getWorldPosition(), middle = knee->getWorldPosition(), bottom = ankle->getWorldPosition();
        const F32 leg = (top - middle).length() + (middle - bottom).length();
        if (leg > .05f) best = llmax(best, (top.mV[VZ] - bottom.mV[VZ]) / leg);
    }
    return best;
}

// ---------------------------------------------------------------------------
// Keeping it right

const char* const heightSetting = "AvatarHoverOffsetZ"; // the viewer's own: every region starts you at it
const char* const nudgeSetting = "AeloShoeNudges";
constexpr F32 unknown = std::numeric_limits<F32>::quiet_NaN();
constexpr F32 highest = 2.f; // regions take no more

struct Keeper
{
    LLUUID owner, region;
    bool running = false;
    F32 saved = 0.f;         // the setting as I last wrote or found it
    F32 last = 0.f;          // the height I last gave you
    F32 held = unknown;      // what your shoes need, without your nudge
    F32 nudge = 0.f;         // how much higher or lower you like these
    F32 gap = unknown;       // from the floor to your soles now
    F32 goal = 0.f;
    bool gliding = false;
    Soles soles;
    size_t outfit = 0, heldOutfit = 0;
    F64 outfitSince = 0., regionSince = 0., nextOutfit = 0., nextWatch = 0., resting = 0.;
    LLVector3d watchedFrom;
    Rules::Watch watch;
};
Keeper keeper;

struct Job
{
    bool on = false, byHand = false, tell = false, found = false;
    F64 since = 0., next = 0.;
    std::vector<F32> readings;
};
Job job;
State shown = State::Off;
const char* const invitation = "Press the button and your soles go on the floor.";
std::string message = invitation;
F64 saidAt = 0., answerUntil = 0.;

void say(State state, std::string text)
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (now < answerUntil) return; // why your click didn't work stays up long enough to read
    shown = state;
    if (text == message) return;
    message = std::move(text);
    saidAt = now;
}

bool keeping()
{
    static LLCachedControl<bool> started(gSavedSettings, "AurexaAutoShoeHeight", false);
    static LLCachedControl<bool> follow(gSavedSettings, "AeloShoeFollow", true);
    return started && follow;
}

F32 target() { return llclamp(keeper.held + keeper.nudge, -highest, highest); }

void tellYou(const std::string& text)
{
    if (!job.tell) return;
    LLSD args;
    args["MESSAGE"] = text;
    LLNotificationsUtil::add("SystemMessageTip", args);
}

void giveUp(const std::string& why)
{
    say(State::Waiting, why);
    if (job.byHand) answerUntil = LLFrameTimer::getTotalSeconds() + 6.;
    tellYou(why);
    job = Job();
}

void startJob(bool byHand, bool tell, F64 now)
{
    job = Job();
    if (byHand) answerUntil = 0.;
    job.on = true;
    job.byHand = byHand;
    job.tell = tell;
    job.since = now;
    say(State::Working, "Finding your soles...");
}

void goTo(F32 height)
{
    keeper.goal = llclamp(height, -highest, highest);
    keeper.gliding = true;
}

// A glide, and then the viewer's own setting: that sends it to the region once,
// and it is what you start with after a teleport or the next time you log in.
void glide(LLVOAvatar& av, F32 current)
{
    static LLCachedControl<bool> still(gSavedSettings, "AurexaReducedMotion", false);
    keeper.last = still ? keeper.goal : Rules::glideTo(current, keeper.goal, LLFrameTimer::getFrameDeltaTimeF32());
    if (keeper.last != keeper.goal)
    {
        av.setHoverOffset(LLVector3(0.f, 0.f, keeper.last), false);
        return;
    }
    keeper.gliding = false;
    gSavedPerAccountSettings.setF32(heightSetting, keeper.goal);
    keeper.saved = gSavedPerAccountSettings.getF32(heightSetting);
    av.setHoverOffset(LLVector3(0.f, 0.f, keeper.goal), true);
}

F32 rememberedNudge(const std::string& name)
{
    const F32 kept = F32(gSavedPerAccountSettings.getLLSD(nudgeSetting)[name].asReal());
    return std::isfinite(kept) ? llclamp(kept, -Rules::nudgeMost, Rules::nudgeMost) : 0.f;
}

void setNudge(F32 value)
{
    keeper.nudge = llclamp(value, -Rules::nudgeMost, Rules::nudgeMost);
    if (std::abs(keeper.nudge) < .0015f) keeper.nudge = 0.f;
    if (keeper.soles.name.empty()) return;
    LLSD all = gSavedPerAccountSettings.getLLSD(nudgeSetting);
    if (!all.isMap()) all = LLSD::emptyMap();
    if (keeper.nudge == 0.f) all.erase(keeper.soles.name);
    else
    {
        if (all.size() >= 200 && !all.has(keeper.soles.name)) all.erase(all.beginMap()->first);
        all[keeper.soles.name] = keeper.nudge;
    }
    gSavedPerAccountSettings.setLLSD(nudgeSetting, all);
}

// You moved the hover slider. A little is how you like these shoes; a lot means
// you want to be somewhere else, and then it is yours until you press the button.
void movedByHand(F32 setting)
{
    if (!std::isfinite(keeper.held)) return;
    const F32 wanted = setting - keeper.held;
    if (std::abs(wanted) <= Rules::nudgeMost)
    {
        setNudge(wanted);
        return;
    }
    gSavedSettings.setBOOL("AurexaAutoShoeHeight", false);
    job = Job();
    answerUntil = 0.;
    say(State::Yours, "You set your own height. Press the button to go back to your soles.");
}

// Changes when something else is on your feet, or other feet of your body show.
// Meshes that have nothing to do with feet (hair, tops) don't count.
size_t onYourFeet(LLVOAvatar& av)
{
    static std::unordered_map<LLUUID, bool> known; // by mesh: does any of it move with a foot
    if (known.size() > 2000) known.clear();
    size_t sum = 1469598103934665603ull;
    const auto mix = [&sum](size_t value) { sum = (sum ^ value) * 1099511628211ull; };
    eachWorn(av, [&](LLViewerObject*, LLViewerObject* object, bool atFoot)
    {
        auto* mesh = wornMesh(object);
        if (!mesh) return;
        if (const auto* skin = mesh->getSkinInfo())
        {
            auto [entry, fresh] = known.try_emplace(skin->mMeshID, false);
            if (fresh) for (const auto& joint : skin->mJointNames) entry->second |= Rules::soleJoint(joint) >= 0;
            if (!entry->second) return;
        }
        else if (!atFoot) return;
        mix(std::hash<LLUUID>()(mesh->getID()));
        size_t faces = 1;
        for (S32 index = 0; index < llmin(S32(mesh->getNumTEs()), 32); ++index)
        {
            const auto* te = mesh->getTE(U8(index));
            const auto* material = te ? te->getGLTFRenderMaterial() : nullptr;
            faces = faces << 1 | size_t(te && Rules::visibleFace(te->getColor().mV[3], material != nullptr,
                material && material->mAlphaMode == LLGLTFMaterial::ALPHA_MODE_OPAQUE, material ? material->mBaseColor.mV[3] : 1.f));
        }
        mix(faces);
    });
    return sum | 1u;
}

// After a login, a teleport or a new outfit, what you wear comes in over some seconds.
bool stillArriving(LLVOAvatar& av, F64 now)
{
    const F64 patience = now - keeper.regionSince < 60. ? 20. : 4.; // something that never comes doesn't hold it up
    if (now - keeper.outfitSince > patience) return false;
    LLInventoryModel::cat_array_t* folders = nullptr;
    LLInventoryModel::item_array_t* items = nullptr;
    gInventory.getDirectDescendentsOf(LLAppearanceMgr::instance().getCOF(), folders, items);
    if (!items) return true;
    for (const auto& item : *items)
        if (item && item->getIsLinkType() && item->getType() == LLAssetType::AT_OBJECT &&
            !gAgentAvatarp->isWearingAttachment(item->getLinkedUUID())) return true;
    return !av.isFullyLoaded();
}

void runJob(LLVOAvatar& av, F32 current, F64 now)
{
    if (now < job.next) return;
    job.next = now + .1;
    if (!job.found)
    {
        bool loading = false;
        const bool body = findSoles(av, keeper.soles, loading);
        // One slow earring doesn't hold up a click when your shoes are there.
        const F64 patience = !job.byHand ? 20. : body && keeper.soles.name != "feet" ? 2. : 8.;
        if ((!body || loading) && now - job.since < patience)
        {
            say(State::Working, "Waiting for your shoes to load...");
            job.next = now + .4;
            return;
        }
        if (!body) { giveUp("Your avatar isn't here yet. Try again in a moment."); return; }
        job.found = true;
        keeper.nudge = rememberedNudge(keeper.soles.name);
    }
    F32 soles[2];
    const auto follow = followSoles(av, keeper.soles, soles);
    const F32 needed = follow == Follow::Fine ? heightNeeded(av, soles, current) : unknown;
    if (!std::isfinite(needed))
    {
        if (now - job.since > 12.) { giveUp("I can't find a floor under you here. Try it on level ground."); return; }
        if (follow == Follow::Changed) { job.found = false; job.next = now + .5; }
        return;
    }
    keeper.gap = current - needed;
    job.readings.push_back(needed);
    // Go there at once. The next second only makes sure.
    if (job.byHand && job.readings.size() == 1) goTo(needed + keeper.nudge);
    const F32 spread = Rules::spread(job.readings);
    if (job.readings.size() < Rules::settleSamples || (spread > Rules::steadyWithin && now - job.since < 4.))
    {
        say(State::Working, "Putting your soles on the floor...");
        return;
    }
    if (!job.byHand && spread > .05f)
    {
        // Dancing: no height is right for long, so the one you have stays.
        job = Job();
        keeper.resting = now + 6.;
        say(State::Waiting, "Holding your height while you move.");
        return;
    }
    keeper.held = Rules::settledHeight(job.readings);
    keeper.heldOutfit = keeper.outfit;
    if (job.byHand) keeper.watch.reset();
    goTo(keeper.held + keeper.nudge);
    say(State::Right, keeping() ? "Your soles are on the floor, and they stay there." : "Your soles are on the floor.");
    tellYou("Your soles are on the floor.");
    job = Job();
}
}
const std::string& AurexaShoes::status(){return message;}
const std::string& AurexaShoes::footwearSummary()
{
    static const std::string empty;
    return gSavedSettings.getBOOL("AurexaFootwearDetection") && selfProbe.avatar == gAgent.getID() ? selfProbe.summary : empty;
}

const std::string& AurexaShoes::footwearDetails()
{
    static const std::string waiting = "Waiting for a standing avatar with loaded footwear.";
    return selfProbe.avatar == gAgent.getID() && !selfProbe.details.empty() ? selfProbe.details : waiting;
}

std::string AurexaShoes::hoveredFootwear(LLVOAvatar& avatar)
{
    if (!gSavedSettings.getBOOL("AurexaFootwearDetection") || avatar.isSelf() || avatar.isImpostor()) return {};
    updateFootwearProbe(avatar, hoverProbe);
    return hoverProbe.avatar == avatar.getID() ? hoverProbe.summary : std::string{};
}

void AurexaShoes::snapOnce(){AeloShoes::fix(false);}

void AeloShoes::fix(bool tell)
{
    const F64 now = LLFrameTimer::getTotalSeconds();
    // From the first time on it keeps itself right, unless you switched that off.
    if (gSavedSettings.getBOOL("AeloShoeFollow")) gSavedSettings.setBOOL("AurexaAutoShoeHeight", true);
    startJob(true, tell, now);
}

State AeloShoes::state() { return shown; }

bool AeloShoes::gap(F32& metres)
{
    metres = keeper.gap;
    return std::isfinite(metres);
}

bool AeloShoes::nudge(F32& metres)
{
    metres = keeper.nudge;
    return std::isfinite(keeper.held) && !keeper.soles.name.empty();
}

void AeloShoes::move(F32 by)
{
    if (!std::isfinite(keeper.held) || job.on) return;
    setNudge(keeper.nudge + by);
    goTo(keeper.held + keeper.nudge);
}

void AeloShoes::registerMenu()
{
    LLUICtrl::CommitCallbackRegistry::defaultRegistrar().add("Aelo.FixHeight", [](LLUICtrl*, const LLSD&) { fix(true); });
}

void AurexaShoes::update()
{
    if (!isAgentAvatarValid()) return;
    auto& av = *gAgentAvatarp;
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (gSavedSettings.getBOOL("AurexaFootwearDetection")) updateFootwearProbe(av, selfProbe);
    if (keeper.owner != gAgent.getID())
    {
        keeper = Keeper();
        keeper.owner = gAgent.getID();
        job = Job();
    }
    const bool on = keeping();
    if (!on && !job.on && !keeper.gliding)
    {
        keeper.running = false;
        if (shown != State::Yours && now - saidAt > 10.) say(State::Off, invitation);
        return;
    }
    auto* region = av.getRegion();
    if (!region) return;
    if (region->getRegionID() != keeper.region)
    {
        keeper.region = region->getRegionID();
        keeper.regionSince = now;
    }
    if (region->simulatorFeaturesReceived() && !region->avatarHoverHeightEnabled())
    {
        if (job.on) giveUp("This region doesn't allow hover height.");
        return;
    }

    // Has something else set your height? The slider changes the setting. A new
    // region puts you at the saved height, which is no reason to stop.
    const F32 current = av.getHoverOffset().mV[VZ];
    const F32 setting = gSavedPerAccountSettings.getF32(heightSetting);
    if (!keeper.running)
    {
        keeper.running = true;
        keeper.saved = setting;
        keeper.last = current;
    }
    if (std::abs(setting - keeper.saved) > .0005f)
    {
        keeper.saved = setting;
        keeper.last = current;
        keeper.gliding = false;
        movedByHand(setting);
        if (!keeping()) return;
    }
    else if (std::abs(current - keeper.last) > .0005f)
    {
        if (gFocusMgr.getMouseCapture()) return; // you are dragging the slider
        keeper.last = current;
        if (!job.on && std::isfinite(keeper.held) && std::abs(current - target()) > .0005f) goTo(target());
    }
    if (keeper.gliding) glide(av, current);

    // Posing: the pose itself is lowered or raised onto the floor (Pose Studio,
    // "Keep the pose on the ground"), so kneeling, sitting on the floor and
    // one-leg poses stay in contact; the shoe height holds meanwhile.
    AurexaPose::session().grounded = gSavedSettings.getBOOL("AeloPoseKeepGrounded");
    if (AurexaPose::isTarget(av))
    {
        if (job.on && job.byHand) { giveUp("You're posing. Stop the pose first, then press it again."); return; }
        if (now < keeper.nextWatch) return;
        keeper.nextWatch = now + .12;
        if (!AurexaPose::session().grounded) say(State::Waiting, "Holding your height while you pose.");
        else say(State::Waiting, AurexaPose::groundPose() ? "Keeping your pose on the ground." : "There's no floor under your pose.");
        return;
    }

    // Only while you stand. A kneel or a sit on the floor isn't on its soles.
    const F32 legs = upright(av);
    if (av.isSitting() || gAgent.getFlying() || av.getVelocity().length() > .2f || legs < (job.byHand ? .35f : .7f))
    {
        if (job.on && job.byHand && now - job.since > 4.) giveUp("Stand still, then press it again.");
        else if (job.on && job.byHand) say(State::Working, "Stand still for a second...");
        else say(State::Waiting, "Holding your height until you stand still.");
        job.readings.clear();
        if (!job.byHand) job.since = now;
        keeper.resting = llmax(keeper.resting, now + .6);
        return;
    }

    if (now >= keeper.nextOutfit)
    {
        keeper.nextOutfit = now + .5;
        const size_t outfit = onYourFeet(av);
        if (outfit != keeper.outfit)
        {
            keeper.outfit = outfit;
            keeper.outfitSince = now;
        }
    }
    if (job.on) { runJob(av, current, now); return; }
    if (!on || now < keeper.resting) return;

    // Something else on your feet: look again once it has all come in.
    if (!std::isfinite(keeper.held) || keeper.outfit != keeper.heldOutfit)
    {
        if (now - keeper.outfitSince < 1.) return;
        if (stillArriving(av, now)) { say(State::Waiting, "Waiting for everything you wear to come in."); return; }
        keeper.watch.reset();
        startJob(false, false, now);
        return;
    }
    if (keeper.gliding || now < keeper.nextWatch) return;
    keeper.nextWatch = now + .5;
    // A walk ends on another floor: start watching afresh.
    if (const LLVector3d here = av.getPositionGlobal(); (here - keeper.watchedFrom).lengthSquared() > 1.)
    {
        keeper.watchedFrom = here;
        keeper.watch.reset();
    }
    F32 soles[2];
    switch (followSoles(av, keeper.soles, soles))
    {
    case Follow::Changed: startJob(false, false, now); keeper.resting = now + 4.; return;
    case Follow::CantTell: return;
    case Follow::Fine: break;
    }
    const F32 needed = heightNeeded(av, soles, current);
    if (!std::isfinite(needed)) return;
    keeper.gap = current - needed;
    if (keeper.watch.wantsFix(needed - keeper.held, now)) startJob(false, false, now);
    else say(State::Right, "Your soles are on the floor, and they stay there.");
}
