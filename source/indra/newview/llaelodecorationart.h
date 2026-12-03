/** Original decoration artwork lifecycle. SPDX-License-Identifier: LGPL-2.1-only. */
#pragma once
#include "llrect.h"
#include "lluiimage.h"
#include "v4color.h"
#include <array>
#include <string_view>
class LLVector3;
class LLTexture;
namespace AeloDecorationArt {
bool known(std::string_view id);
bool portrait(std::string_view id,const LLRect& box,LLTexture* image,F32 alpha);
LLRect portraitRect(std::string_view id,const LLRect& outer);
bool interior(std::string_view id,const LLRect& box,F32 alpha,const LLColor4& wash,bool topCap=true,bool bottomCap=true);
bool worldInterior(std::string_view id,const LLRect& box,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha);
bool draw(std::string_view id,const LLRect& box,F32 alpha,bool topCap=true,bool bottomCap=true);
// Catalog and product previews use the same live scene as the equipped banner.
bool bannerPreview(std::string_view id,const LLRect& box,F32 alpha,bool allowMotion=true);
bool profilePreview(std::string_view id,const LLRect& box,F32 alpha,bool allowMotion=true);
bool world(std::string_view id,const LLRect& box,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 alpha);
std::array<S32,4> insets(std::string_view id);
// Name tags: room the name keeps from the ornaments and the smallest plate
// (width, height) that shows the whole artwork. False for other kinds.
bool nameTagLayout(std::string_view id,std::array<S32,4>& padding,std::array<S32,2>& plate);
// Name tags: where the inside scene is painted (inside the rim).
LLRect nameTagInterior(std::string_view id,const LLRect& outer);
std::array<S32,2> dimensions(std::string_view id);
LLRect readingRect(std::string_view id,const LLRect& box,bool topCap=true,bool bottomCap=true);
LLUIImagePtr preview(std::string_view id);
}
