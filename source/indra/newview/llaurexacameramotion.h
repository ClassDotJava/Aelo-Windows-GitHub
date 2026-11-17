/** Aelo camera motion policies. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <cmath>
namespace AurexaCameraMotion
{
inline double bounded(double value, double lo, double hi, double fallback)
{ return std::isfinite(value) ? std::clamp(value, lo, hi) : fallback; }
inline double blend(double dt, double half_life)
{ return half_life <= 0.0001 ? 1.0 : -std::expm1(-0.69314718056 * dt / half_life); }
// Exact spring integration for a constant target over a frame. Bounce=0 is
// critically damped; higher bounce permits controlled, decaying overshoot.
struct Spring
{
    double value = 0, velocity = 0;
    void reset(double target) { value = target; velocity = 0; }
    double step(double target, double dt, double response, double bounce)
    {
        response = bounded(response, 0, 2, .2);
        bounce = bounded(bounce, 0, 1, 0);
        if (!std::isfinite(target)) return value;
        if (!std::isfinite(value) || !std::isfinite(velocity) || !std::isfinite(dt) || dt > .5 ||
            std::abs(target-value) > 32 || response < .001) { reset(target); return value; }
        if (dt <= 0) return value;
        const double w = 4.6 / response, z = 1.0 - .8 * bounce, x = value - target;
        const double e = std::exp(-z*w*dt);
        if (bounce < .0001)
        {
            const double t = (velocity + w*x)*dt;
            value = target + (x+t)*e;
            velocity = (velocity-w*t)*e;
        }
        else
        {
            const double d = w*std::sqrt(1-z*z), c = std::cos(d*dt), s = std::sin(d*dt);
            value = target + e*(x*c+(velocity+z*w*x)/d*s);
            velocity = e*(velocity*c-(z*w*velocity+w*w*x)/d*s);
        }
        return value;
    }
};
}
