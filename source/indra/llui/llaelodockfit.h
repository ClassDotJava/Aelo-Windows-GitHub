/** Fit the illustrated ends of a continuous dock. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>

namespace AeloDockFit
{
// Keep both original silhouettes at their natural scale whenever they fit.
// Only the uninterrupted horizontal material between them takes up the slack.
inline std::array<float,2> ends(float width,float left,float right)
{
    const float scale=std::min(1.f,std::max(0.f,width-1.f)/std::max(1.f,left+right));
    return {left*scale,right*scale};
}
}
