/** Aelo Dollhouse: the slice that opens a building up on your screen.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelodollhousecut.h"
#include "llaelodollhousepolicy.h"
#include "llaelodollhouseworld.h"
#include "llaelomotion.h"
#include "llappviewer.h"
#include "llcharacter.h"
#include "llframetimer.h"
#include "llglslshader.h"
#include "llvector4a.h"
#include "llviewercamera.h"
#include "llviewerobject.h"
#include "llviewershadermgr.h"
#include "llvoavatarself.h"
#include <array>

namespace
{
using namespace AeloDollhousePolicy;

constexpr size_t mostPeople = 8;

Cut sCut;
LLVector3 sFloor, sToward = LLVector3::x_axis, sAcross = LLVector3::y_axis;
F64 sRoof = 1., sNextLook = 0.;
bool sCovered = true;

// What the shaders get while the world is drawn.
bool sPassOn = false, sEverOn = false;
LLVector4 sAt, sUp, sTowardEye, sSize;
std::array<LLVector4, mostPeople> sKeep;

Vec local(const LLVector3& at)
{
    const LLVector3 from = at - sFloor;
    return {from * sToward, from * sAcross, from.mV[VZ]};
}

void dirtyShaders()
{
    auto* shaders = LLViewerShaderMgr::instance();
    for (auto it = shaders->beginShaders(); it != shaders->endShaders(); ++it)
    {
        it->mUniformsDirty = true;
        for (auto& variant : it->mGLTFVariants) variant.mUniformsDirty = true;
    }
    gPBRGlowProgram.mUniformsDirty = true;
}
}

namespace AeloDollhouseCut
{
bool on() { return sCut.on; }

void clear()
{
    sCut = Cut();
    sNextLook = 0.;
}

void place(const LLVector3& floor, const LLVector3& toward, F64 pitch, F32 shown, bool snap)
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    const bool fresh = !sCut.on || snap;
    sFloor = floor;
    sToward = toward;
    sToward.mV[VZ] = 0.f;
    if (sToward.normalize() < .01f) sToward = LLVector3::x_axis;
    sAcross = LLVector3::z_axis % sToward;
    // Outdoors there is no roof to take off, so trees and houses behind you stay whole.
    if (fresh || now >= sNextLook)
    {
        sNextLook = now + .6;
        sCovered = AeloDollhouseWorld::covered(floor, 1.9f, 30.f);
    }
    const F64 roof = sCovered ? 1. : 0.;
    sRoof = fresh || AeloMotion::reduced() ? roof : ease(sRoof, roof, gFrameIntervalSeconds.value(), .12);
    const F32 tall = isAgentAvatarValid() ? gAgentAvatarp->mBodySize.mV[VZ] : 1.9f;
    sCut = cutFor(pitch, tall + .25, sRoof, AeloMotion::easeInOut(shown));
}

bool hides(const LLVector3& at, F32 low)
{
    Vec p = local(at);
    p.z = low - sFloor.mV[VZ];
    return cutAway(sCut, p);
}

bool cuts(LLViewerObject* object)
{
    return object && !object->isAvatar() && !object->isAttachment() &&
        (object->getPCode() == LL_PCODE_VOLUME || object->getPCode() == LL_PCODE_LEGACY_TREE || object->getPCode() == LL_PCODE_LEGACY_GRASS);
}

bool openFrom(const LLVector4a& start, const LLVector4a& end, LLVector4a& open)
{
    open = start;
    if (!sCut.on) return true;
    const LLVector3 a(start.getF32ptr()), b(end.getF32ptr());
    const F64 t = AeloDollhousePolicy::openFrom(sCut, local(a), local(b));
    if (t <= 0.) return true;
    if (t >= 1.) return false;
    open.load3(lerp(a, b, F32(t)).mV);
    return true;
}

Pass::Pass()
{
    if (!sCut.on) return;
    mOn = sPassOn = sEverOn = true;
    const auto* camera = LLViewerCamera::getInstance();
    // To what the shaders see: x right, y up, z towards you.
    const auto turned = [&](const LLVector3& v)
    { return LLVector3(-(v * camera->getLeftAxis()), v * camera->getUpAxis(), -(v * camera->getAtAxis())); };
    const auto seen = [&](const LLVector3& at) { return turned(at - camera->getOrigin()); };
    sAt = LLVector4(seen(sFloor), 1.f);
    sUp = LLVector4(turned(LLVector3::z_axis), F32(sCut.reach));
    sTowardEye = LLVector4(turned(sToward), 0.f);
    sSize = LLVector4(F32(sCut.high), F32(sCut.low), F32(stepFrom), F32(stepTo));
    sKeep.fill(LLVector4(0.f, 0.f, 0.f, 0.f));
    size_t people = 0;
    for (auto* character : LLCharacter::sInstances)
    {
        auto* avatar = dynamic_cast<LLVOAvatar*>(character);
        if (people >= mostPeople) break;
        if (!avatar || avatar->isDead() || avatar->isControlAvatar() || avatar->isUIAvatar()) continue;
        const LLVector3 at = avatar->getRenderPosition(), from = at - sFloor;
        const F32 half = llclamp(avatar->mBodySize.mV[VZ] * .5f, .2f, 2.f);
        // People on the floor you look at, not the ones upstairs.
        if (from.mV[VZ] - half > 1.5f || from.mV[VZ] + half < 0.f || from.lengthSquared() > 900.f) continue;
        sKeep[people++] = LLVector4(seen(at), from.mV[VZ] + half + .2f);
    }
    dirtyShaders();
}

Pass::~Pass()
{
    if (!mOn) return;
    sPassOn = false;
    dirtyShaders();
}

void apply(LLGLSLShader* shader)
{
    if (!sEverOn || !shader) return;
    static const LLStaticHashedString at("aeloCutAt"), up("aeloCutUp"), toward("aeloCutToward"), size("aeloCutSize"), keep("aeloCutKeep");
    // Bodies and worn mesh, land and water are never cut.
    bool whole = !sPassOn || shader->mFeatures.hasSkinning || shader->mFeatures.hasObjectSkinning ||
        shader == &gDeferredAvatarEyesProgram || shader == &gDeferredTerrainProgram ||
        shader == &gWaterProgram || shader == &gUnderWaterProgram;
    for (const auto& land : gDeferredPBRTerrainProgram) whole |= shader == &land;
    if (whole)
    {
        static const LLVector4 off(0.f, 0.f, 0.f, 0.f);
        shader->uniform4fv(at, 1, off.mV);
        return;
    }
    shader->uniform4fv(at, 1, sAt.mV);
    shader->uniform4fv(up, 1, sUp.mV);
    shader->uniform4fv(toward, 1, sTowardEye.mV);
    shader->uniform4fv(size, 1, sSize.mV);
    shader->uniform4fv(keep, U32(sKeep.size()), sKeep[0].mV);
}
}
