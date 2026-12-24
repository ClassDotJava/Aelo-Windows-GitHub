/** Wall audio: walls, floors and doors between a sound and you make it
 * quieter and duller. They count from where you stand, wherever the camera
 * is: you hear outside when you are outside. Everything happens on your
 * computer; nothing is sent anywhere and nobody else hears a difference.
 * SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloocclusion.h"
#include "llaelowallaudiopolicy.h"
#include "llaeloworldline.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llaudioengine.h"
#include "llaurexatools.h"
#include "llframetimer.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llvoavatarself.h"
#include "pipeline.h"
#include <array>
#include <map>

namespace
{
struct Entry
{
    F64 tested = -1.;   // when its walls were last counted
    F64 updated = 0.;   // when it was last asked for
    F32 target = 0.f, value = 0.f, distance = 0.f;
    bool first = true;  // not yet counted: its first answer is used at once
};

// Lines through the world cost time, so only so many are cast per moment.
// A count that has begun is finished, and what it overspent is paid back
// before the next one starts. A sound heard for the first time may borrow
// ahead: it should not start loud and then drop. No single count may run
// away with a frame either.
constexpr int kPerTick = 14, kBorrow = 12, kPerCount = 32;
constexpr F64 kTick = .05;
int budget = 0, left = 0;
F64 budgetAt = 0.;

// While walls are counted: the thing making the sound, and what you drive.
LLUUID sounding, vehicle;

// Walls, floors and doors are large in at least two directions; cups, lamps
// and plants are not. People, what they wear, the thing making the sound,
// the car you are in and roofs hidden by build mode do not count.
bool isWall(LLViewerObject* object)
{
    if (!object || object->isAvatar() || object->isAttachment()) return false;
    const LLVector3 size = object->getScale();
    int large = 0;
    for (int i = 0; i < 3; ++i) if (size.mV[i] >= .8f) ++large;
    if (large < 2 || object->getID() == sounding) return false;
    if (auto* root = object->getRootEdit())
    {
        if (root->getID() == sounding || (vehicle.notNull() && root->getID() == vehicle)) return false;
    }
    return !AurexaTools::hideObject(object);
}

// A seat shows that it is a vehicle by moving, and stays one until you get
// up, so parking changes nothing. A sofa that is part of a house never moves,
// and the house keeps its walls.
void noticeVehicle()
{
    LLViewerObject* seat = nullptr;
    if (isAgentAvatarValid() && gAgentAvatarp->isSitting()) seat = static_cast<LLViewerObject*>(gAgentAvatarp->getParent());
    if (seat) seat = seat->getRootEdit();
    if (!seat) vehicle.setNull();
    else if (seat->flagUsePhysics() || seat->getVelocity().length() > 1.f) vehicle = seat->getID();
    else if (seat->getID() != vehicle) vehicle.setNull();
}

// Walls crossed from one point to another, or -1 when this count has no
// lines left. The line starts right at your ears: a wall you have your back
// against still counts.
int wallsBetween(LLVector3 start, const LLVector3& end)
{
    LLVector3 direction = end - start;
    if (direction.normalize() <= .2f) return 0;
    int walls = 0;
    LLUUID last;
    LLVector3 lastHit;
    for (int step = 0; step < 6 && walls < AeloWallAudio::kMostWalls; ++step)
    {
        if (left <= 0) return -1;
        --left;
        --budget;
        LLVector4a from, to, hit;
        from.load3(start.mV);
        to.load3(end.mV);
        S32 face = -1;
        auto* object = gPipeline.lineSegmentIntersectInWorld(from, to, false, false, true, false, &face, nullptr, nullptr, &hit);
        if (!object) break;
        const LLVector3 at(hit.getF32ptr());
        const bool wall = isWall(object); // someone's name tag stops a line too
        if (wall)
        {
            // The two faces of one wall count once. Two walls of one house,
            // a room apart, count twice even though they are one object.
            const LLUUID root = object->getRootEdit() ? object->getRootEdit()->getID() : object->getID();
            if (root != last || (at - lastHit).length() > AeloWallAudio::kApart) ++walls;
            last = root;
            lastHit = at;
        }
        // Past the wall by more than most walls are thick, so its far face is
        // not paid for with another line. Whatever is hit within kApart of
        // here would count as this wall anyway.
        start = at + direction * (wall ? .45f : .05f);
        if ((end - start) * direction <= .15f) break;
    }
    return walls;
}

// How shut in a sound is, 0 to 1, or -1 when not even the straight line
// could be followed to its end. Out of lines later on, it answers with what
// it knows by then, which is never more open than the truth.
// quick: the straight line only, for a sound that has just begun.
F32 measure(const LLUUID& id, const LLVector3& source, const LLVector3& ear, F32& distance, bool quick)
{
    left = kPerCount;
    LLVector3 way = source - ear;
    distance = way.normalize();
    if (distance <= .4f || distance >= AeloWallAudio::kReach) return 0.f;
    sounding = id;
    noticeVehicle();
    const AeloWorldLine::Only only(&isWall); // also the wall behind the camera
    // Stop just short of the source, so what it stands on is not a wall.
    const LLVector3 to = source - way * llmin(.15f, distance * .25f);
    const int direct = wallsBetween(ear, to);
    if (direct < 0) return -1.f;
    if (direct == 0) return 0.f; // nothing in the way: one line was enough
    if (quick) return AeloWallAudio::blocked(direct);
    // Lines that pass just beside the source, to either side and above and
    // below: the edge of a wall, a gap, an open window.
    LLVector3 side = way % LLVector3::z_axis;
    if (side.normalize() < .01f) side = LLVector3::x_axis;
    LLVector3 up = side % way;
    up.normalize();
    const F32 r = AeloWallAudio::spread(distance);
    const std::array<LLVector3, 4> beside{to + side * r, to - side * r, to + up * r, to - up * r};
    const F32 straight = AeloWallAudio::blocked(direct);
    std::array<F32, 4> sides{};
    for (size_t i = 0; i < beside.size(); ++i)
    {
        const int walls = wallsBetween(ear, beside[i]);
        if (walls < 0) return straight;
        sides[i] = AeloWallAudio::blocked(walls);
    }
    F32 best = AeloWallAudio::around(straight, sides.data(), int(sides.size()));
    if (best >= .45f)
    {
        // Still shut in. Sound also comes the long way round, through a
        // doorway off to one side: quieter for the bend, but not walled off.
        const F32 out = AeloWallAudio::swing(distance);
        const LLVector3 middle = (ear + to) * .5f;
        for (const F32 sign : {1.f, -1.f})
        {
            const LLVector3 corner = middle + side * (out * sign);
            const int first = wallsBetween(ear, corner);
            if (first < 0) return best;
            if (first >= AeloWallAudio::kMostWalls) continue;
            const int second = wallsBetween(corner, to);
            if (second < 0) return best;
            best = AeloWallAudio::detour(best, first + second);
        }
    }
    return best;
}

// About where your ears are, standing or sitting. Walls count from here.
LLVector3 you() { return gAgent.getPositionAgent() + LLVector3(0.f, 0.f, .6f); }

// Where the sound engine listens from: it makes a sound louder or quieter and
// puts it to one side, and has nothing to do with walls.
LLVector3 listener()
{
    static LLCachedControl<S32> where(gSavedSettings, "MediaSoundsEarLocation", 0);
    return where() == 1 ? gAgent.getPositionAgent() : gAgent.getPosAgentFromGlobal(gAgentCamera.getCameraPositionGlobal());
}

F32 strength()
{
    static LLCachedControl<F32> chosen(gSavedSettings, "AeloWallStrength", .7f);
    return llclamp(F32(chosen()), 0.f, 1.f);
}

bool objectsOn()
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloWallObjects", false);
    return on();
}

// What walls take off a sound at a place, with your strength.
F32 muffled(const LLUUID& id, const LLVector3& source)
{
    const F32 shut = AeloOcclusion::amount(id, source, you());
    return AeloWallAudio::closer(shut, (source - gAgent.getPositionAgent()).length(), (source - listener()).length()) * strength();
}

// A one-shot sound at a place in the world, which walls can muffle.
class PointSource final : public LLAudioSource
{
public:
    PointSource(const LLUUID& id, const LLUUID& owner, F32 gain, S32 type) : LLAudioSource(id, owner, gain, type) {}
    F32 getOcclusion() const override
    {
        if (!objectsOn() || !gAgent.getRegion()) return 0.f;
        return muffled(getID(), gAgent.getPosAgentFromGlobal(getPositionGlobal()));
    }
};
}

F32 AeloOcclusion::amount(const LLUUID& id, const LLVector3& source, const LLVector3& ear)
{
    static std::map<LLUUID, Entry> cache;
    const F64 now = LLFrameTimer::getElapsedSeconds().value();
    if (now >= budgetAt)
    {
        budget = llmin(budget, 0) + kPerTick; // what was borrowed is paid back first
        budgetAt = now + kTick;
    }
    auto found = cache.find(id);
    if (found == cache.end())
    {
        if (cache.size() >= 256)
        {
            // Room for a new one: the sound nobody has asked about for longest goes.
            auto oldest = cache.begin();
            for (auto it = cache.begin(); it != cache.end(); ++it) if (it->second.updated < oldest->second.updated) oldest = it;
            cache.erase(oldest);
        }
        found = cache.emplace(id, Entry()).first;
    }
    Entry& entry = found->second;
    const bool due = entry.first || now - entry.tested >= AeloWallAudio::again(entry.distance);
    if (due && (budget > 0 || (entry.first && budget > -kBorrow)))
    {
        // A sound that has just begun gets the straight line at once, which
        // is cheap, and the careful count (past the edges, round the corner)
        // a moment later.
        F32 distance = entry.distance;
        const F32 result = measure(id, source, ear, distance, entry.first);
        if (result >= 0.f)
        {
            // A count that could not be made is never taken for "nothing in
            // the way": the last answer stands until the next.
            entry.target = result;
            entry.distance = distance;
            entry.tested = entry.first && result > 0.f ? now - AeloWallAudio::again(distance) + .1 : now;
            entry.value = AeloWallAudio::eased(entry.value, entry.target, 0.f, entry.first);
            entry.first = false;
        }
    }
    const F32 seconds = F32(now - entry.updated);
    entry.updated = now;
    entry.value = AeloWallAudio::eased(entry.value, entry.target, seconds, false);
    return entry.value;
}

F32 AeloOcclusion::forObject(LLViewerObject* object)
{
    if (!objectsOn() || !object || object->isDead() || !gAgent.getRegion()) return 0.f;
    if (object->isHUDAttachment()) return 0.f; // your own HUD plays in your head
    // Something worn sounds from whoever wears it.
    LLViewerObject* from = object;
    if (object->isAttachment())
    {
        while (from && !from->isAvatar()) from = static_cast<LLViewerObject*>(from->getParent());
        if (!from) return 0.f;
    }
    const LLVector3 source = from->getPositionAgent() + LLVector3(0.f, 0.f, from->isAvatar() ? .6f : 0.f);
    return muffled(object->getID(), source);
}

// Voices are mixed by the voice server: the viewer can set each person's
// volume, not filter their tone, so walls make voices quieter. The place the
// voice server listens from can be the camera's; walls count from yours.
F32 AeloOcclusion::voiceFactor(const LLUUID& id, const LLVector3&)
{
    static LLCachedControl<bool> on(gSavedSettings, "AeloWallVoice", false);
    if (!on() || !gAgent.getRegion()) return 1.f;
    auto* avatar = gObjectList.findObject(id);
    if (!avatar || !avatar->isAvatar()) return 1.f;
    const F32 blocked = amount(id, avatar->getPositionAgent() + LLVector3(0.f, 0.f, .6f), you());
    return AeloWallAudio::voice(blocked * strength());
}

void AeloWallAudio::trigger(const LLUUID& sound, const LLUUID& owner, F32 gain, S32 type, const LLVector3d& where)
{
    if (!gAudiop) return;
    // With no place it is a sound of the interface; with the effect off,
    // everything is exactly as the viewer always did it.
    if (where.isExactlyZero() || !objectsOn())
    {
        gAudiop->triggerSound(sound, owner, gain, type, where);
        return;
    }
    if (gAudiop->getMuted()) return;
    LLUUID id;
    id.generate();
    LLAudioSource* source = new PointSource(id, owner, gain, type);
    gAudiop->addAudioSource(source);
    source->setPositionGlobal(where);
    source->updatePriority();
    source->play(sound);
}
