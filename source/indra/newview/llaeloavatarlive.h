/** You and the person you call, drawn live for the Aelo Phone's Face Call. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "stdtypes.h"

class LLUUID;
class LLVOAvatar;

// Kept apart from llaeloavatarphoto.h, so only the phone builds again with it.
namespace AeloAvatarPhoto
{
// Draws you as you stand right now into the current UI frame, from (0, 0) to
// (width, height) in UI units, on a clear background: zoom 1 shows all of
// you, 2.6 your head and shoulders. Call it inside a draw(); your pose is
// read again up to 30 times a second. False while you or your outfit load.
bool drawLive(S32 width, S32 height, F32 zoom);
// The same, seen from `yaw` degrees around you: 0 is in front of your face,
// 180 behind you. Nothing is read back or copied, so it turns smoothly.
bool drawLive(S32 width, S32 height, F32 zoom, F32 yaw);
// True while the live view of you is still filling in: part of your outfit
// or one of its pictures has not arrived. It is drawn meanwhile and sharpens
// by itself.
bool liveLoading();
// For the viewer's choice of mesh detail: true while pictures or a live view
// of this avatar are drawn from what it wears, so that is read at its finest
// detail wherever your camera is.
bool fullDetail(const LLVOAvatar* wearer);
// Draws someone near you the same way: their body, everything they wear and
// the pose they are in now. False while they are too far for the viewer to
// have their avatar, still loading, or hidden at your choice (blocked, or
// set to Do not render). Everything for them is let go a few seconds after
// they were last drawn.
bool drawLive(const LLUUID& avatar, S32 width, S32 height, F32 zoom);
// Whether their avatar is near enough for the viewer to have it.
bool nearby(const LLUUID& avatar);
}
