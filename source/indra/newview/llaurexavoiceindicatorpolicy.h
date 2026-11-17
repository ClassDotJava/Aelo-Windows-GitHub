/** Voice glyph scaling preserves perspective and never changes voice state. */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaVoiceIndicatorPolicy {
inline double scale(bool self,double own,double others){const double value=self?own:others;return std::isfinite(value)?std::clamp(value,.5,3.):1.;}
}
