/** Photo mode's face tool: the rules, with no viewer dependency.
 *
 * A face is a handful of dots you drag on a drawn face: brows, lids, eyes,
 * nose, cheeks, the corners of the mouth, the lips and the jaw. Each dot holds
 * a value from -1 to 1 across and up. This file says where each dot rests on
 * the drawing, how far it may travel, and what its value does to the face
 * bones of a mesh head.
 *
 * Sides are the avatar's own: Left is the avatar's left, which is on the right
 * of the drawing because the drawing faces you, as the avatar does in a photo.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstring>

namespace AeloFacePolicy
{
enum Control
{
    BrowInnerL, BrowMidL, BrowOuterL, BrowInnerR, BrowMidR, BrowOuterR,
    LidUpperL, LidLowerL, LidUpperR, LidLowerR,
    Gaze, Nose, CheekL, CheekR, MouthL, MouthR, LipUpper, LipLower, Jaw, kControls
};
struct Point { float x = 0.f, y = 0.f; };
using Face = std::array<Point, kControls>;

// Where a dot rests on the drawing and how far it travels. The drawing runs
// from -1 to 1 across and about -1.2 to 1.2 up. A reach of 0 locks that way.
struct Spec
{
    const char* name;
    float restX, restY;
    float reachX, reachUp, reachDown;
    int twin; // the same dot on the other side, or -1
};
inline constexpr std::array<Spec, kControls> specs{{
    {"Inner brow", .17f, .50f, .07f, .11f, .09f, BrowInnerR},
    {"Brow", .38f, .575f, .05f, .11f, .09f, BrowMidR},
    {"Outer brow", .60f, .49f, .05f, .10f, .09f, BrowOuterR},
    {"Inner brow", -.17f, .50f, .07f, .11f, .09f, BrowInnerL},
    {"Brow", -.38f, .575f, .05f, .11f, .09f, BrowMidL},
    {"Outer brow", -.60f, .49f, .05f, .10f, .09f, BrowOuterL},
    {"Upper lid", .37f, .355f, 0.f, .035f, .21f, LidUpperR},
    {"Lower lid", .37f, .145f, 0.f, .075f, .03f, LidLowerR},
    {"Upper lid", -.37f, .355f, 0.f, .035f, .21f, LidUpperL},
    {"Lower lid", -.37f, .145f, 0.f, .075f, .03f, LidLowerL},
    {"Eyes", .37f, .25f, .085f, .05f, .05f, -1},
    {"Nose", 0.f, -.13f, .05f, .06f, .03f, -1},
    {"Cheek", .52f, -.17f, .04f, .09f, .05f, CheekR},
    {"Cheek", -.52f, -.17f, .04f, .09f, .05f, CheekL},
    {"Mouth corner", .30f, -.52f, .12f, .12f, .11f, MouthR},
    {"Mouth corner", -.30f, -.52f, .12f, .12f, .11f, MouthL},
    {"Top lip", 0.f, -.455f, 0.f, .06f, .04f, -1},
    {"Bottom lip", 0.f, -.60f, 0.f, .05f, .07f, -1},
    {"Jaw", 0.f, -.98f, .07f, .02f, .16f, -1},
}};

inline float bounded(float v) { return std::isfinite(v) ? std::clamp(v, -1.f, 1.f) : 0.f; }
inline bool known(int control) { return control >= 0 && control < kControls; }
// A value a dot may hold: in range, and nothing along a locked way.
inline Point clean(int control, Point p)
{
    if (!known(control)) return {};
    const Spec& s = specs[std::size_t(control)];
    return {s.reachX > 0.f ? bounded(p.x) : 0.f, s.reachUp > 0.f || s.reachDown > 0.f ? bounded(p.y) : 0.f};
}
// One dot moved. With both sides together, its twin mirrors it.
inline Face moved(Face face, int control, Point p, bool together)
{
    if (!known(control)) return face;
    p = clean(control, p);
    face[std::size_t(control)] = p;
    if (const int twin = specs[std::size_t(control)].twin; together && twin >= 0) face[std::size_t(twin)] = {-p.x, p.y};
    return face;
}
// Where a dot sits on the drawing for its value, and the value for a place on the drawing.
inline Point spot(int control, Point value)
{
    if (!known(control)) return {};
    const Spec& s = specs[std::size_t(control)];
    return {s.restX + value.x * s.reachX, s.restY + value.y * (value.y >= 0.f ? s.reachUp : s.reachDown)};
}
inline Point valueAt(int control, Point place)
{
    if (!known(control)) return {};
    const Spec& s = specs[std::size_t(control)];
    const float dx = place.x - s.restX, dy = place.y - s.restY, reachY = dy >= 0.f ? s.reachUp : s.reachDown;
    return clean(control, {s.reachX > 0.f ? dx / s.reachX : 0.f, reachY > 0.f ? dy / reachY : 0.f});
}
inline bool resting(const Face& face)
{
    for (const auto& p : face) if (std::fabs(p.x) > .004f || std::fabs(p.y) > .004f) return false;
    return true;
}
inline bool same(const Face& a, const Face& b)
{
    for (std::size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i].x - b[i].x) > .02f || std::fabs(a[i].y - b[i].y) > .02f) return false;
    return true;
}
// A step of the way from one face to another, for a smooth change.
inline Face toward(Face from, const Face& to, float share)
{
    share = std::clamp(std::isfinite(share) ? share : 1.f, 0.f, 1.f);
    for (std::size_t i = 0; i < from.size(); ++i)
    {
        from[i].x += (to[i].x - from[i].x) * share;
        from[i].y += (to[i].y - from[i].y) * share;
        if (std::fabs(to[i].x - from[i].x) < .002f) from[i].x = to[i].x;
        if (std::fabs(to[i].y - from[i].y) < .002f) from[i].y = to[i].y;
    }
    return from;
}

// Ready-made expressions.
struct Set { Control control; float x, y; };
struct Preset { const char* id; const char* name; std::array<Set, 14> sets; int count; };
inline constexpr std::array<Preset, 12> presets{{
    {"neutral", "Neutral", {}, 0},
    {"smile", "Smile", {{{MouthL, .35f, .6f}, {MouthR, -.35f, .6f}, {CheekL, 0.f, .5f}, {CheekR, 0.f, .5f}, {LidLowerL, 0.f, .35f}, {LidLowerR, 0.f, .35f},
        {BrowOuterL, 0.f, .1f}, {BrowOuterR, 0.f, .1f}}}, 8},
    {"grin", "Big smile", {{{MouthL, .6f, .85f}, {MouthR, -.6f, .85f}, {Jaw, 0.f, -.35f}, {CheekL, 0.f, .8f}, {CheekR, 0.f, .8f}, {LidLowerL, 0.f, .5f},
        {LidLowerR, 0.f, .5f}, {LipUpper, 0.f, .3f}, {BrowMidL, 0.f, .2f}, {BrowMidR, 0.f, .2f}}}, 10},
    {"laugh", "Laugh", {{{MouthL, .6f, .9f}, {MouthR, -.6f, .9f}, {Jaw, 0.f, -.7f}, {CheekL, 0.f, 1.f}, {CheekR, 0.f, 1.f}, {LidUpperL, 0.f, -.75f},
        {LidUpperR, 0.f, -.75f}, {LidLowerL, 0.f, .7f}, {LidLowerR, 0.f, .7f}, {BrowMidL, 0.f, .3f}, {BrowMidR, 0.f, .3f}, {LipUpper, 0.f, .35f}}}, 12},
    {"smirk", "Smirk", {{{MouthL, .5f, .7f}, {MouthR, .1f, -.05f}, {CheekL, 0.f, .5f}, {LidLowerL, 0.f, .3f}, {BrowOuterL, 0.f, .35f}, {BrowInnerR, 0.f, -.15f}}}, 6},
    {"kiss", "Kiss", {{{MouthL, -.8f, 0.f}, {MouthR, .8f, 0.f}, {LipUpper, 0.f, .2f}, {LipLower, 0.f, -.15f}, {LidUpperL, 0.f, -.3f}, {LidUpperR, 0.f, -.3f},
        {BrowInnerL, 0.f, .2f}, {BrowInnerR, 0.f, .2f}}}, 8},
    {"flirty", "Flirty", {{{LidUpperL, 0.f, -.35f}, {LidUpperR, 0.f, -.35f}, {BrowOuterL, 0.f, .55f}, {BrowMidL, 0.f, .35f}, {MouthL, .35f, .45f}, {MouthR, -.15f, .2f},
        {CheekL, 0.f, .3f}}}, 7},
    {"wink", "Wink", {{{LidUpperL, 0.f, -1.f}, {LidLowerL, 0.f, .6f}, {CheekL, 0.f, .65f}, {BrowMidL, 0.f, -.25f}, {MouthL, .35f, .5f}, {MouthR, -.2f, .3f}}}, 6},
    {"surprised", "Surprised", {{{BrowInnerL, 0.f, .9f}, {BrowMidL, 0.f, .9f}, {BrowOuterL, 0.f, .8f}, {BrowInnerR, 0.f, .9f}, {BrowMidR, 0.f, .9f}, {BrowOuterR, 0.f, .8f},
        {LidUpperL, 0.f, .9f}, {LidUpperR, 0.f, .9f}, {Jaw, 0.f, -.6f}, {MouthL, -.25f, -.1f}, {MouthR, .25f, -.1f}}}, 11},
    {"sad", "Sad", {{{BrowInnerL, 0.f, .7f}, {BrowInnerR, 0.f, .7f}, {BrowOuterL, 0.f, -.4f}, {BrowOuterR, 0.f, -.4f}, {MouthL, 0.f, -.6f}, {MouthR, 0.f, -.6f},
        {LidUpperL, 0.f, -.25f}, {LidUpperR, 0.f, -.25f}, {LipLower, 0.f, .25f}}}, 9},
    {"angry", "Angry", {{{BrowInnerL, -.6f, -.85f}, {BrowInnerR, .6f, -.85f}, {BrowMidL, 0.f, -.4f}, {BrowMidR, 0.f, -.4f}, {LidUpperL, 0.f, -.2f}, {LidUpperR, 0.f, -.2f},
        {LidLowerL, 0.f, .4f}, {LidLowerR, 0.f, .4f}, {Nose, 0.f, .6f}, {MouthL, -.1f, -.4f}, {MouthR, .1f, -.4f}, {Jaw, 0.f, .6f}}}, 12},
    {"sleepy", "Sleepy", {{{LidUpperL, 0.f, -.7f}, {LidUpperR, 0.f, -.7f}, {BrowMidL, 0.f, -.15f}, {BrowMidR, 0.f, -.15f}, {MouthL, 0.f, -.1f}, {MouthR, 0.f, -.1f}}}, 6},
}};
// A ready-made face. Where the eyes look is kept as it was: that is its own choice.
inline Face preset(int index, const Face& before = {})
{
    Face face{};
    face[Gaze] = before[Gaze];
    if (index < 0 || index >= int(presets.size())) return face;
    const Preset& p = presets[std::size_t(index)];
    for (int i = 0; i < p.count; ++i) face[std::size_t(p.sets[std::size_t(i)].control)] = clean(p.sets[std::size_t(i)].control, {p.sets[std::size_t(i)].x, p.sets[std::size_t(i)].y});
    return face;
}
inline int chosen(const Face& face)
{
    for (int i = 0; i < int(presets.size()); ++i)
    {
        Face one = preset(i, face);
        if (same(one, face)) return i;
    }
    return -1;
}

// The face bones of a mesh head. X is forward, Y the avatar's left, Z up.
enum Bone
{
    EyeL, EyeR, EyeAltL, EyeAltR, ForeheadL, ForeheadR,
    BoneBrowOuterL, BoneBrowMidL, BoneBrowInnerL, BoneBrowOuterR, BoneBrowMidR, BoneBrowInnerR,
    BoneLidUpperL, BoneLidLowerL, BoneLidUpperR, BoneLidLowerR,
    NoseL, NoseCentre, NoseR, CheekLowerL, CheekUpperL, CheekLowerR, CheekUpperR, BoneJaw,
    LipLowerL, LipLowerR, LipLowerC, LipUpperL, LipUpperR, LipCornerL, LipCornerR, LipUpperC, kBones
};
inline constexpr std::array<const char*, kBones> boneNames{{
    "mEyeLeft", "mEyeRight", "mFaceEyeAltLeft", "mFaceEyeAltRight", "mFaceForeheadLeft", "mFaceForeheadRight",
    "mFaceEyebrowOuterLeft", "mFaceEyebrowCenterLeft", "mFaceEyebrowInnerLeft", "mFaceEyebrowOuterRight", "mFaceEyebrowCenterRight", "mFaceEyebrowInnerRight",
    "mFaceEyeLidUpperLeft", "mFaceEyeLidLowerLeft", "mFaceEyeLidUpperRight", "mFaceEyeLidLowerRight",
    "mFaceNoseLeft", "mFaceNoseCenter", "mFaceNoseRight", "mFaceCheekLowerLeft", "mFaceCheekUpperLeft", "mFaceCheekLowerRight", "mFaceCheekUpperRight", "mFaceJaw",
    "mFaceLipLowerLeft", "mFaceLipLowerRight", "mFaceLipLowerCenter", "mFaceLipUpperLeft", "mFaceLipUpperRight", "mFaceLipCornerLeft", "mFaceLipCornerRight", "mFaceLipUpperCenter",
}};
// What one bone is asked to do: a small shift in metres, and a turn in degrees
// (pitch tips it down, yaw turns it to the avatar's left). sets: the turn takes
// the place of the bone's own, which is how held eyes stay where you put them.
struct Move
{
    float x = 0.f, y = 0.f, z = 0.f, pitch = 0.f, yaw = 0.f;
    bool sets = false;
    bool still() const { return !sets && x == 0.f && y == 0.f && z == 0.f && pitch == 0.f && yaw == 0.f; }
};
using Pose = std::array<Move, kBones>;

// How the eyes are steered.
enum Eyes { EyesFree = 0, EyesHeld = 1, EyesOnCamera = 2 };
constexpr float gazeYaw = 28.f, gazePitch = 20.f; // degrees at the dot's full travel

inline Pose pose(const Face& face, float strength, int eyes)
{
    Pose out{};
    strength = std::clamp(std::isfinite(strength) ? strength : 1.f, 0.f, 1.5f);
    const auto at = [&](Control c) { return Point{bounded(face[c].x) * strength, bounded(face[c].y) * strength}; };
    const Point gaze{bounded(face[Gaze].x), bounded(face[Gaze].y)};
    const bool steered = eyes != EyesFree;
    struct Side { Control browInner, browMid, browOuter, lidUpper, lidLower, cheek, mouth; Bone bInner, bMid, bOuter, forehead, upper, lower, cheekUpper, cheekLower, corner, lipUpper, lipLower; };
    const Side sides[2] = {
        {BrowInnerL, BrowMidL, BrowOuterL, LidUpperL, LidLowerL, CheekL, MouthL, BoneBrowInnerL, BoneBrowMidL, BoneBrowOuterL, ForeheadL, BoneLidUpperL, BoneLidLowerL, CheekUpperL, CheekLowerL, LipCornerL, LipUpperL, LipLowerL},
        {BrowInnerR, BrowMidR, BrowOuterR, LidUpperR, LidLowerR, CheekR, MouthR, BoneBrowInnerR, BoneBrowMidR, BoneBrowOuterR, ForeheadR, BoneLidUpperR, BoneLidLowerR, CheekUpperR, CheekLowerR, LipCornerR, LipUpperR, LipLowerR}};
    const Point top = at(LipUpper), bottom = at(LipLower);
    for (const Side& s : sides)
    {
        const Point inner = at(s.browInner), mid = at(s.browMid), outer = at(s.browOuter);
        out[s.bInner].y = inner.x * .004f; out[s.bInner].z = inner.y * .006f;
        out[s.bMid].y = mid.x * .003f; out[s.bMid].z = mid.y * .006f;
        out[s.bOuter].y = outer.x * .003f; out[s.bOuter].z = outer.y * .005f;
        out[s.forehead].z = (inner.y + mid.y + outer.y) / 3.f * .002f;
        // Lids turn about the middle of the eye. Looking down brings the upper lid with it.
        const Point upper = at(s.lidUpper), lower = at(s.lidLower);
        out[s.upper].pitch = (upper.y >= 0.f ? -upper.y * 8.f : -upper.y * 32.f) + (steered ? (gaze.y < 0.f ? -gaze.y * 6.f : -gaze.y * 3.f) : 0.f);
        out[s.lower].pitch = lower.y >= 0.f ? -lower.y * 12.f : -lower.y * 6.f;
        const Point cheek = at(s.cheek);
        out[s.cheekUpper].z = cheek.y * .005f; out[s.cheekUpper].x = std::max(cheek.y, 0.f) * .002f; out[s.cheekUpper].y = cheek.x * .003f;
        out[s.cheekLower].z = cheek.y * .003f; out[s.cheekLower].y = cheek.x * .002f;
        const Point mouth = at(s.mouth);
        out[s.corner].y = mouth.x * .005f; out[s.corner].z = mouth.y * .006f; out[s.corner].x = -std::fabs(mouth.x) * .0015f;
        out[s.lipUpper].z = mouth.y * .002f + top.y * .003f;
        out[s.lipLower].z = mouth.y * .002f + bottom.y * .003f;
    }
    out[LipUpperC].z = top.y * .004f;
    out[LipLowerC].z = bottom.y * .004f;
    // Both corners drawn in: the lips come forward, as for a kiss.
    const float pucker = std::clamp((at(MouthR).x - at(MouthL).x) * .5f, 0.f, 1.5f);
    for (const Bone b : {LipUpperC, LipLowerC}) out[b].x += pucker * .004f;
    for (const Bone b : {LipUpperL, LipUpperR, LipLowerL, LipLowerR}) out[b].x += pucker * .003f;
    const Point nose = at(Nose);
    out[NoseL].z = out[NoseR].z = nose.y * .003f;
    out[NoseL].y = std::max(nose.y, 0.f) * .001f; out[NoseR].y = -std::max(nose.y, 0.f) * .001f;
    out[NoseCentre].y = nose.x * .003f; out[NoseCentre].z = nose.y * .0015f;
    const Point jaw = at(Jaw);
    out[BoneJaw].pitch = jaw.y < 0.f ? -jaw.y * 16.f : -jaw.y * 2.f;
    out[BoneJaw].yaw = jaw.x * 5.f;
    if (steered)
        for (const Bone b : {EyeL, EyeR, EyeAltL, EyeAltR})
        {
            out[b].pitch = -gaze.y * gazePitch;
            out[b].yaw = gaze.x * gazeYaw;
            out[b].sets = true;
        }
    return out;
}
// Where the eyes' dot goes for a direction, given in the head's own frame.
inline Point gazeToward(float forward, float left, float up)
{
    const float flat = std::hypot(forward, left);
    if (!std::isfinite(flat) || !std::isfinite(up) || (flat < 1e-5f && std::fabs(up) < 1e-5f)) return {};
    const float yaw = std::atan2(left, forward) * 57.29578f, rise = std::atan2(up, flat) * 57.29578f;
    return {std::clamp(yaw / gazeYaw, -1.f, 1.f), std::clamp(rise / gazePitch, -1.f, 1.f)};
}
}
