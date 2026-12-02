/** Bounded mesh detection, no object edits or face selection.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexashoes.h"
#include "llaurexafootwear.h"
#include "llaurexashoecontact.h"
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
#include <map>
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
std::string message="Automatic shoe height is off.";
bool once=false;F64 onceUntil=0.;
LLUUID owner;bool running=false;F32 original=0.f,last=0.f;F64 next=0.,last_send=0.;
// The settled shoe height (without the clearance slider) and the outfit it was
// measured for. It holds until the outfit changes or you press Snap once.
F32 lockedBase=std::numeric_limits<F32>::quiet_NaN();
size_t lockedSignature=0,pendingSignature=0;
std::vector<F32> pending;
F64 loadingSince=0.;

// What you are wearing: attachments and the outfit folder's version.
size_t outfitSignature(LLVOAvatar& avatar)
{
    std::vector<std::string> ids;
    for(const auto& attachment:avatar.mAttachmentPoints)
        if(attachment.second && !attachment.second->getIsHUDAttachment())
            for(const auto& object:attachment.second->mAttachedObjects)
                if(object)ids.push_back(object->getID().asString());
    std::sort(ids.begin(),ids.end());
    std::string key;
    for(const auto& id:ids)key+=id;
    if(const auto* cof=gInventory.getCategory(LLAppearanceMgr::instance().getCOF()))key+="#"+std::to_string(cof->getVersion());
    return std::hash<std::string>()(key)|1u; // never 0, which means "none yet"
}

// Glide toward the held height, telling the simulator now and then and once settled.
void glideHeight(LLVOAvatar& avatar,F32 current,F32 target,F64 now)
{
    last=AurexaShoeContact::glideTo(current,target);
    const bool settled=last==target;
    const bool send=settled?std::abs(current-target)>0.f||now-last_send>5.:now-last_send>1.;
    avatar.setHoverOffset(LLVector3(0.f,0.f,last),send);
    if(send)last_send=now;
    if(!settled)next=now+.05; // a smooth glide, then quiet
}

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

void AurexaShoes::snapOnce(){once=true;onceUntil=LLFrameTimer::getTotalSeconds()+10.;next=0.;lockedSignature=0;pending.clear();message="Waiting for stable loaded shoe contact...";}
void AurexaShoes::update()
{
    if(!isAgentAvatarValid())return;
    auto* av=gAgentAvatarp.get();const F64 now=LLFrameTimer::getTotalSeconds();
    if (gSavedSettings.getBOOL("AurexaFootwearDetection")) updateFootwearProbe(*av, selfProbe);
    if(owner!=gAgent.getID()){owner=gAgent.getID();running=false;next=0.;}
    if(once&&now>onceUntil){once=false;message="Snap timed out. Stand still with loaded shoe mesh and try again.";}
    const bool automatic=gSavedSettings.getBOOL("AurexaAutoShoeHeight");
    const bool enabled=automatic||once;
    F32 current=av->getHoverOffset().mV[VZ];
    if(!enabled){
        if(running && fabsf(current-last)<.025f)av->setHoverOffset(LLVector3(0.f,0.f,original),true);
        running=false;message="Automatic shoe height is off. Manual hover height is available.";return;
    }
    if(!running){running=true;original=current;last=current;next=0.;}
    if(fabsf(current-last)>.025f){
        gSavedSettings.setBOOL("AurexaAutoShoeHeight",false);running=false;once=false;
        message="Paused: you changed hover height manually. Enable again to resume.";return;
    }
    if(now<next)return;next=now+.35;
    // Posing: the pose itself is lowered or raised onto the floor (Pose Studio,
    // "Keep the pose on the ground"), so kneeling, sitting on the floor and
    // one-leg poses stay in contact; the shoe height holds meanwhile.
    AurexaPose::session().grounded=gSavedSettings.getBOOL("AeloPoseKeepGrounded");
    if(AurexaPose::isTarget(*av)){
        if(AurexaPose::session().grounded){
            message=AurexaPose::groundPose()?"Keeping your pose on the ground.":"Holding: no floor found under your pose.";
            next=now+.12;
        }
        else message="Holding height while posing. Turn on \"Keep the pose on the ground\" in Pose Studio to ground the pose.";
        return;
    }
    if(!av->getRegion() || av->isSitting() || gAgent.getFlying() || av->getVelocity().length()>.4f){
        message="Holding height while moving, sitting or flying.";return;
    }
    // Already measured for this outfit: hold that height, no more scanning.
    const size_t signature=outfitSignature(*av);
    if(!once&&signature==lockedSignature&&std::isfinite(lockedBase)){
        const F32 target=llclamp(lockedBase+gSavedSettings.getF32("AurexaShoeBias"),-.3f,gSavedSettings.getF32("AurexaShoeMaxOffset"));
        glideHeight(*av,current,target,now);
        message=llformat("Holding your shoe height: %.3f m. It changes only when your outfit does.",target);
        return;
    }
    LLJoint* left=av->getJoint("mFootLeft");LLJoint* right=av->getJoint("mFootRight");
    if(!left || !right){message="Waiting for the avatar skeleton.";return;}
    const LLVector3 feet[2]={left->getWorldPosition(),right->getWorldPosition()};
    const F32 noSole=std::numeric_limits<F32>::infinity();
    F32 soles[2]={noSole,noSole};
    bool riggedSoles[2]={false,false};
    S32 counts[2]={0,0};
    S32 budget=60000,inspected=0,nearby=0;
    bool loading=false;
    std::vector<F32> samples[2];
    std::vector<LLViewerObject*> objects;
    for(const auto& attachment:av->mAttachmentPoints)
        if(attachment.second && !attachment.second->getIsHUDAttachment())
            for(const auto& object:attachment.second->mAttachedObjects)objects.push_back(object.get());
    std::set<LLViewerObject*> seen(objects.begin(),objects.end());
    for(size_t index=0;index<objects.size()&&index<128;++index)if(objects[index])for(const auto& child:objects[index]->getChildren())if(objects.size()<128&&child&&seen.insert(child.get()).second)objects.push_back(child.get());
    // Shoes first: what share of a mesh moves with the feet, from a quick look
    // at its vertices. Shoes made for any mesh body are rigged to the whole skeleton like the body itself, so the joint list
    // alone can't tell them apart; a body's many pieces would use the whole
    // sample budget before its shoes were ever read.
    std::map<LLViewerObject*,S32> rank;
    for(auto* object:objects)if(object)rank[object]=shoeRank(object,av);
    std::stable_sort(objects.begin(),objects.end(),[&](LLViewerObject* a,LLViewerObject* b){if(!a)return false;if(!b)return true;const S32 pa=rank[a],pb=rank[b];if(pa!=pb)return pa<pb;return (a->getRenderPosition()-feet[0]).lengthSquared()<(b->getRenderPosition()-feet[0]).lengthSquared();});
    for(size_t index=0;index<objects.size() && index<128 && budget>0;++index){
        auto* object=objects[index];if(!object || object->isDead())continue;

        auto* mesh=dynamic_cast<LLVOVolume*>(object);if(!mesh || !mesh->mDrawable)continue;
        LLVolume* volume=mesh->getVolume();if(!volume)continue;
        // A mesh still downloading, or whose rigging hasn't arrived, would be
        // read as a placeholder or as unrigged: wait instead of locking that in.
        if(mesh->isMesh()&&(!volume->isMeshAssetLoaded()||(!mesh->getSkinInfo()&&!mesh->isSkinInfoUnavaliable()))){loading=true;continue;}
        ++inspected;
        std::size_t vertices=0;for(S32 face=0;face<volume->getNumVolumeFaces();++face)vertices+=std::size_t(llmax(0,volume->getVolumeFace(face).mNumVertices));
        if(vertices<3)continue;
        const auto* skin=mesh->getSkinInfo();
        const bool rigged=skin!=nullptr;
        LLMatrix4a palette[LL_MAX_JOINTS_PER_MESH_OBJECT];
        int jointFeet[LL_MAX_JOINTS_PER_MESH_OBJECT];
        U32 joints=0;
        if(rigged){
            // The mesh came from our attachment tree. Linked shoe pieces can
            // lack the root prim's attachment flag and still use our skeleton.
            if(mesh->getControlAvatar())continue;
            joints=LLSkinningUtil::getMeshJointCount(skin);
            if(joints==0||joints>LL_MAX_JOINTS_PER_MESH_OBJECT||skin->mInvBindMatrix.size()<joints)continue;
            bool moves=false;
            for(U32 joint=0;joint<joints;++joint){
                jointFeet[joint]=AurexaShoeContact::jointFoot(skin->mJointNames[joint]);
                moves|=jointFeet[joint]>=0;
            }
            // Rigged hair, tops and the like never touch the floor.
            if(!moves)continue;
            LLSkinningUtil::initSkinningMatrixPalette(palette,S32(joints),skin,av);
        }
        // Meshes that move with the feet (shoes, and the feet of a mesh body)
        // are read more closely than loose objects near them.
        const S32 meshBudget=rigged?6000:2048;
        F32 low=noSole,high=-noSole;
        for(auto& footSamples:samples)footSamples.clear();
        for(S32 face=0;face<volume->getNumVolumeFaces();++face){
            if(face>=mesh->getNumTEs())continue;
            const auto* te=mesh->getTE(U8(face));if(!te)continue;
            const auto* material=te->getGLTFRenderMaterial();
            if(!AurexaShoeContact::visibleFace(te->getColor().mV[3],material!=nullptr,
                material&&material->mAlphaMode==LLGLTFMaterial::ALPHA_MODE_OPAQUE,material?material->mBaseColor.mV[3]:1.f))continue;
            const auto& geometry=volume->getVolumeFace(face);if(!geometry.mPositions)continue;
            const S32 faceSamples=AurexaShoeContact::faceSamples(geometry.mNumVertices,S32(llmin<std::size_t>(vertices,std::size_t(S32_MAX))),meshBudget);
            for(S32 sample=0;sample<faceSamples && budget>0;++sample){
                const S32 i=AurexaShoeContact::sampleVertex(geometry.mNumVertices,sample,faceSamples);
                if(i<0)continue;
                --budget;
                LLVector3 p;
                int riggedFoot=-1;
                if(rigged){
                    if(!geometry.mWeights)continue;
                    auto* weights=geometry.mWeights[i].getF32ptr();
                    if(!AurexaShoeContact::validSkinWeights(weights,S32(joints)))continue;
                    riggedFoot=AurexaShoeContact::weightedFoot(weights,jointFeet);
                    // Only what is skinned to a foot or lower leg: this is how the
                    // bare feet of a full mesh body are measured without the rest of it.
                    if(riggedFoot<0)continue;
                    LLMatrix4a transform;LLVector4a bound,posed;
                    LLSkinningUtil::getPerVertexSkinMatrix(weights,palette,false,transform,joints);
                    skin->mBindShapeMatrix.affineTransform(geometry.mPositions[i],bound);
                    transform.affineTransform(bound,posed);p=LLVector3(posed.getF32ptr());
                }else p=mesh->volumePositionToAgent(LLVector3(geometry.mPositions[i].getF32ptr()));
                if(!p.isFinite())continue;
                low=llmin(low,p.mV[VZ]);high=llmax(high,p.mV[VZ]);
                const LLVector3 leftDelta=p-feet[0],rightDelta=p-feet[1];
                const F32 dl=leftDelta.mV[VX]*leftDelta.mV[VX]+leftDelta.mV[VY]*leftDelta.mV[VY];
                const F32 dr=rightDelta.mV[VX]*rightDelta.mV[VX]+rightDelta.mV[VY]*rightDelta.mV[VY];
                const S32 foot=AurexaShoeContact::sampleFoot(dl,dr,leftDelta.mV[VZ],rightDelta.mV[VZ],riggedFoot);
                if(foot>=0)samples[foot].push_back(p.mV[VZ]);
            }
        }
        // Loose objects taller than a boot (skirts, gowns, props) are not shoes.
        // Rigged meshes only counted foot vertices above, so a body is fine here.
        if(low>high||(!rigged&&high-low>1.25f)||high<llmin(feet[0].mV[VZ],feet[1].mV[VZ])-1.f)continue;
        ++nearby;
        for(S32 f=0;f<2;++f){
            counts[f]+=S32(samples[f].size());
            if(AurexaShoeContact::lowerSole(samples[f],soles[f]))riggedSoles[f]=rigged;
        }
    }
    if(!loading)loadingSince=0.;
    else{
        if(loadingSince==0.)loadingSince=now;
        // A download that never finishes doesn't hold you up forever.
        if(now-loadingSince<15.){message="Waiting for your shoes to finish loading...";next=now+.5;return;}
    }
    // Ground on whichever feet were measured and stand over a readable floor.
    // The foot that needs the most lift is the planted one: a raised foot
    // (an idle that lifts a heel) never pulls you down into the floor.
    if(!std::isfinite(soles[0]) && !std::isfinite(soles[1])){message=llformat("Shoe scan: %d loaded objects, %d candidates, %d/%d foot samples. Stand still while shoes and feet load.",inspected,nearby,counts[0],counts[1]);return;}
    F32 correction=-noSole;
    F64 floorHeight[2]={0.,0.};
    bool grounded[2]={false,false};
    auto& world=LLWorld::instance();
    for(S32 f=0;f<2;++f){
        if(!std::isfinite(soles[f]))continue;
        const LLVector3d foot=gAgent.getPosGlobalFromAgent(feet[f]);
        const LLVector3d start=foot+LLVector3d(0.,0.,.7),end=foot-LLVector3d(0.,0.,.65);
        LLVector3d ground;
        LLVector3 normal;
        const F32 hit=world.resolveStepHeightGlobal(av,start,end,ground,normal,nullptr);
        if(!world.getRegionFromPosGlobal(start)||!std::isfinite(hit)||hit<=0.f||hit>=1.f||
            !ground.isFinite()||!normal.isFinite()||normal.mV[VZ]<.7f)continue;
        floorHeight[f]=ground.mdV[VZ];grounded[f]=true;
        correction=llmax(correction,gAgent.getPosAgentFromGlobal(ground).mV[VZ]-soles[f]);
    }
    if(!grounded[0]&&!grounded[1]){message="Holding height: uncertain or steep contact surface.";return;}
    // A foot on a step is fine: the higher floor decides (correction is the larger of the two).
    if(grounded[0]&&grounded[1]&&std::abs(floorHeight[0]-floorHeight[1])>.45){message="Holding height: feet are on very different surfaces.";return;}
    if(once){
        // Snap once also becomes the held height for this outfit.
        lockedBase=current+correction;
        lockedSignature=signature;
        pending.clear();
        last=llclamp(current+correction+gSavedSettings.getF32("AurexaShoeBias"),-.3f,gSavedSettings.getF32("AurexaShoeMaxOffset"));
        av->setHoverOffset(LLVector3(0.f,0.f,last),true);once=false;
        if(!automatic)running=false;
        message=llformat("Snapped loaded shoe geometry to ground: %.3f m",last);return;
    }
    // Measure a few times while you stand, then settle on the middle value and
    // hold it. The base does not depend on the current height (the soles move
    // with it), so measurements agree however high you stand right now.
    if(signature!=pendingSignature){pending.clear();pendingSignature=signature;}
    pending.push_back(current+correction);
    if(pending.size()<AurexaShoeContact::settleSamples){
        message=llformat("Measuring your %s... %d/%d. Stand still.",riggedSoles[0]||riggedSoles[1]?"shoes":"footwear",
            S32(pending.size()),S32(AurexaShoeContact::settleSamples));
        next=now+.25;
        return;
    }
    lockedBase=AurexaShoeContact::settledHeight(pending);
    lockedSignature=signature;
    pending.clear();
    const F32 target=llclamp(lockedBase+gSavedSettings.getF32("AurexaShoeBias"),-.3f,gSavedSettings.getF32("AurexaShoeMaxOffset"));
    glideHeight(*av,current,target,now);
    message=llformat("%s measured • holding %.3f m",riggedSoles[0]||riggedSoles[1]?"Rigged shoe or foot":"Unrigged shoe",target);
}
