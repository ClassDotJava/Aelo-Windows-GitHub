/** Focus-aware bounded cosmetic clock. No UI/network/file dependencies. */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaLoginAnimationPolicy {
class Clock {
 double last=-1,age=0;
public:
 double update(double now,bool focused,bool motion,int fps=15){if(!std::isfinite(now))return time(fps);if(last>=0&&focused&&motion)age+=std::clamp(now-last,0.,.1);last=now;return time(fps);}
 double time(int fps=15) const{const int rate=std::clamp(fps,1,15);return std::floor(age*rate)/rate;}
};
}
