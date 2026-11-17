/** Aelo native startup configuration. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <string>
#include <algorithm>
#include <cmath>
namespace AurexaSplash {
struct Config {
 std::string logo;
 float red=.72f, green=.65f, blue=1.f;
 bool motion=true;
};
// Configured on the main thread before show; native implementations take a copy.
inline Config& config() { static Config value; return value; }
inline float closeScale(float elapsed) {
 const float t=std::max(0.f,std::min(1.f,elapsed/.32f));
 return 1.f-t*t*(3.f-2.f*t);
}
}
#if defined(__APPLE__)
void aurexaSplashShow();
void aurexaSplashUpdate(const std::string& text);
void aurexaSplashHide();
#endif
