/** Local show-only rules, independent of rendering/network code. LGPL-2.1-only. */
#pragma once
#include <array>
namespace AurexaVisibilityPolicy {
enum Category {MyAvatar,OtherAvatars,Decorations,SelectedObjects,Terrain,Water,Sky,Particles,Count};
using Mask=std::array<bool,Count>;
inline bool objectVisible(const Mask& flags,bool avatar,bool self,bool attachment,bool keepAttachments,bool kept,bool excluded,bool decoration,bool selected){if(excluded)return false;if(kept)return true;if(attachment&&!keepAttachments)return false;if(avatar||attachment)return self?flags[MyAvatar]:flags[OtherAvatars];return (decoration&&flags[Decorations])||(selected&&flags[SelectedObjects]);}
inline bool altOrbit(bool alt,bool flycam,bool allowedContext,bool uiCapture){return alt&&!flycam&&allowedContext&&!uiCapture;}
}
