/** Rigid world-object loading shells. SPDX-License-Identifier: LGPL-2.1-only */

// One entry per link, never an entire linkset's bounding box. Keep only IDs,
// local cell centres and the inputs needed to invalidate those centres.
constexpr int WORLD_SLOTS = 32;
constexpr int WORLD_DRAWS = 10;
constexpr int WORLD_CELLS = 72 * CELLS_PER_DRAW;
constexpr int WORLD_SAMPLES = 2;
struct WorldArrival
{
    Shell shell;
    LLUUID region, colour;
    LLVector3 scale;
    F32 priority = 0.f;
    S32 face = -1, lod = -1, sculpt = -1;
    double queued = -1., eligible = -1., started = -1., ready = -1.;
};
std::array<WorldArrival, WORLD_SLOTS> worldArrivals;

// The squared ratio of object radius to camera distance. Skip sub-detail
// surfaces and objects large enough to engulf the camera.
bool traceCoverage(F32 coverage)
{
    return coverage >= .00018f && coverage <= 1.25f;
}

bool arriving()
{
    const auto state = gAgent.getTeleportState();
    return state == LLAgent::TELEPORT_START_ARRIVAL || state == LLAgent::TELEPORT_ARRIVING;
}

// Called during geometry rebuild. Never walk triangles or touch GL here.
bool queueWorld(LLVOVolume& object, float priority, double now)
{
    if (!program.isComplete() || !gAgent.getRegion() || object.isFlexible() || object.isVolumeGlobal() ||
        object.isAnimatedObject()) return false;

    const auto& region = gAgent.getRegion()->getRegionID();
    WorldArrival* slot = nullptr;
    for (auto& entry : worldArrivals)
    {
        if (entry.queued < 0. || entry.region != region || now - entry.queued > 12.)
        {
            slot = &entry;
            break;
        }
        if (entry.started < 0. && entry.priority < priority && (!slot || entry.priority < slot->priority))
            slot = &entry;
    }
    if (!slot) return false;

    slot->shell.cells.clear();
    slot->shell.id = object.getID();
    slot->region = region;
    slot->priority = priority;
    slot->queued = now;
    slot->eligible = slot->started = slot->ready = -1.;
    slot->face = -1;
    return true;
}

bool sampleWorld(WorldArrival& entry, const LLVOVolume& object, int limit)
{
    const auto& volume = *object.getVolume();
    const auto& scale = object.getScale();
    const F32 x = scale.mV[VX], y = scale.mV[VY], z = scale.mV[VZ];
    if (!(x > 0.f && y > 0.f && z > 0.f)) return false;

    struct Surface
    {
        const LLVolumeFace* face;
        LLFace* mask;
        S32 weight;
    };
    std::array<Surface, 256> surfacesByFace;
    const S32 count = llmin(volume.getNumVolumeFaces(), S32(object.getNumTEs()));
    S32 used = 0, total = 0;
    for (S32 f = 0; f < count; ++f)
    {
        const auto& face = volume.getVolumeFace(f);
        LLFace* mask = nullptr;
        if (skipWorldFace(object, f) || !shellFace(object, f, face, mask)) continue;
        const S32 weight = llmin(256, S32(std::sqrt(F32(face.mNumIndices / 3))));
        surfacesByFace[used++] = {&face, mask, weight};
        total += weight;
    }
    if (!used) return false;

    auto& shell = entry.shell;
    // Area controls the density, while the longest dimension bounds work
    // on very thin rods. Scale before quantization so cells stay cubic.
    shell.pitch = llmax(llmax(x, llmax(y, z)) / 30.f, 1.12f * std::sqrt(2.f * (x*y + y*z + z*x) / F32(limit)));
    shell.cells.reserve(limit);
    for (int attempt = 0; attempt < 2; ++attempt)
    {
        shell.cells.clear();
        voxelMask.reset();
        VoxelGrid grid{shell, LLVector3::zero, 1.f, 0.f, std::size_t(limit), 0, voxelMask};
        S32 budget = 3200, remaining = total;
        for (S32 i = 0; i < used && budget > 0 && !grid.full(); ++i)
        {
            const auto& surface = surfacesByFace[i];
            const auto& face = *surface.face;
            const S32 triangles = face.mNumIndices / 3;
            const S32 samples = llmin(triangles, llmax(1, budget * surface.weight / remaining));
            budget -= samples;
            remaining -= surface.weight;
            for (S32 j = 0; j < samples && !grid.full(); ++j)
            {
                const S32 tri = AurexaShoeContact::sampleVertex(triangles, j, samples);
                const U16* idx = face.mIndices + 3 * tri;
                if (idx[0] >= face.mNumVertices || idx[1] >= face.mNumVertices || idx[2] >= face.mNumVertices ||
                    maskedTriangle(face, idx, surface.mask)) continue;
                LLVector3 a(face.mPositions[idx[0]].getF32ptr());
                LLVector3 b(face.mPositions[idx[1]].getF32ptr());
                LLVector3 c(face.mPositions[idx[2]].getF32ptr());
                a.scaleVec(scale);
                b.scaleVec(scale);
                c.scaleVec(scale);
                grid.triangle(a, b, c);
            }
        }
        // Retry at lower density rather than display just the first faces
        // of a complex piece of furniture.
        if (!grid.full())
        {
            entry.scale = scale;
            entry.lod = object.getLOD();
            entry.sculpt = volume.getSculptLevel();
            return !shell.cells.empty();
        }
        shell.pitch *= 1.65f;
    }
    shell.cells.clear();
    return false;
}

bool rigidWorldLink(LLVOVolume& object)
{
    const auto* root = object.getRootEdit();
    const auto* volume = object.getVolume();
    return root && !root->isAttachment() && !root->isHUDAttachment() && !root->isSelected() &&
        !object.isSelected() && !object.isAnimatedObject() && !object.isFlexible() && !object.isVolumeGlobal() &&
        !object.isReflectionProbe() && !AurexaTools::hideObject(&object) && volume &&
        (object.isMesh() ? volume->isMeshAssetLoaded() : !object.isSculpted() || volume->getSculptLevel() >= 0) &&
        object.mDrawable && !object.mDrawable->isDead() &&
        !object.mDrawable->isState(LLDrawable::FORCE_INVISIBLE) && !object.mDrawable->isState(LLDrawable::RIGGED);
}

// Start on the first main-camera draw, even for an already cached colour.
// Let the shell pulse while waiting. Higher mips never start another reveal.
void updateWorldColour(WorldArrival& entry, LLVOVolume& object, double now)
{
    if (entry.started < 0.)
    {
        entry.started = now;
        auto* colour = representativeColour(object, entry.face);
        if (colour && !drawableImage(*colour))
            entry.colour = colour->getID();
        else
            entry.ready = now;
    }
    if (entry.ready >= 0.) return;
    auto* face = entry.face >= 0 && entry.face < object.mDrawable->getNumFaces() ?
        object.mDrawable->getFace(entry.face) : nullptr;
    auto* image = face ? surfaceImage(object, *face) : nullptr;
    if (!image || image->getID() != entry.colour || image->isMissingAsset() ||
        drawableImage(*image) || now - entry.started >= 8.)
    {
        // A newly decoded cutout invalidates the opaque shell. Re-sample
        // its remaining faces under the normal per-frame triangle budget.
        if (!face || skipWorldFace(object, face->getTEOffset())) entry.shell.cells.clear();
        entry.ready = now;
    }
}

struct WorldDraw
{
    Instance item;
    LLQuaternion rotation;
};

int prepareWorld(std::array<WorldDraw, WORLD_DRAWS>& draws, const LLViewerCamera& camera, double now)
{
    const auto& region = gAgent.getRegion()->getRegionID();
    std::array<WorldArrival*, WORLD_SLOTS> visibleLinks;
    int links = 0;
    for (auto& entry : worldArrivals)
    {
        if (entry.queued < 0.) continue;
        if (entry.eligible < 0.) entry.eligible = now; // Ignore time behind the teleport screen.
        if (entry.region != region || now < entry.queued || now - entry.queued > 12. ||
            (entry.ready >= 0. && now - entry.ready >= WORLD_SECONDS) ||
            (entry.started < 0. && now - entry.eligible > .55))
        {
            entry.queued = -1.;
            continue;
        }
        visibleLinks[links++] = &entry;
    }
    if (!links) return 0;
    // Reserve the budget for in-flight effects first. Ranking new arrivals
    // by screen coverage keeps distant clutter from taking all the slots.
    std::sort(visibleLinks.begin(), visibleLinks.begin() + links, [](const auto* a, const auto* b)
    {
        if ((a->started < 0.) != (b->started < 0.)) return a->started >= 0.;
        return a->priority > b->priority;
    });
    static U32 sampleFrame = ~U32(0);
    static int samples = 0;
    if (sampleFrame != gFrameCount) { samples = 0; sampleFrame = gFrameCount; }
    int cells = WORLD_CELLS, count = 0;
    for (int i = 0; i < links; ++i)
    {
        auto& entry = *visibleLinks[i];
        auto* object = dynamic_cast<LLVOVolume*>(gObjectList.findObject(entry.shell.id));
        if (!object || object->isDead() || !rigidWorldLink(*object))
        {
            entry.queued = -1.;
            continue;
        }
        if (entry.started >= 0. && entry.ready < 0.) updateWorldColour(entry, *object, now);
        if (count >= WORLD_DRAWS || !object->mDrawable->getEntry() || !object->mDrawable->isVisible()) continue;
        const auto centre = object->getRenderPosition();
        const auto rotation = object->getRenderRotation();
        const auto& scale = object->getScale();
        if (!centre.isFinite() || !rotation.isFinite() || !scale.isFinite()) continue;
        const F32 distance2 = (centre - camera.getOrigin()).lengthSquared();
        const F32 radius2 = .25f * scale.lengthSquared();
        if (distance2 < .01f || distance2 > 48.f * 48.f) continue;
        const F32 coverage = radius2 / distance2;
        if (!traceCoverage(coverage) || !camera.sphereInFrustum(centre, std::sqrt(radius2))) continue;

        auto& shell = entry.shell;
        if (shell.cells.empty() || scale != entry.scale || object->getLOD() != entry.lod ||
            object->getVolume()->getSculptLevel() != entry.sculpt)
        {
            if (samples >= WORLD_SAMPLES || cells < 5 * CELLS_PER_DRAW) continue;
            ++samples;
            const int batches = coverage > .025f ? 20 : coverage > .004f ? 12 : 6;
            const int limit = llmin(MAX_CELLS, llmin(cells, batches * CELLS_PER_DRAW));
            if (!sampleWorld(entry, *object, limit))
            {
                entry.queued = -1.;
                continue;
            }
        }
        if (int(shell.cells.size()) > cells) continue;
        cells -= int(shell.cells.size());
        if (entry.started < 0.) updateWorldColour(entry, *object, now);
        const F32 reveal = entry.ready < 0. ? -1.f : F32((now - entry.ready) / WORLD_SECONDS);
        const F32 span = scale.mV[VZ] + .5f * scale.mV[VX] + .24f * scale.mV[VY];
        auto& draw = draws[count++];
        draw.item.originHeight = LLVector4(centre, span);
        // Keep room-scale geometry readable up close.
        const F32 opacity = .76f - .44f * llclamp((coverage - .2f) / .9f, 0.f, 1.f);
        draw.item.controls = LLVector4(.79f, opacity, 1.f, reveal);
        draw.item.distanceSquared = distance2;
        draw.item.shell = &shell;
        draw.rotation = rotation;
    }
    return count;
}
