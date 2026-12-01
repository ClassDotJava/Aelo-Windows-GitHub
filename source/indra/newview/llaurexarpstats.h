/** Local RP math, no simulator effects. LGPL-2.1-only. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
namespace AurexaRPStats {
enum Need { Health, Food, Hygiene, Sanity, Drink, Energy, Count };
using Values = std::array<double, Count>;
inline constexpr Values fullNeeds{{100, 100, 100, 100, 100, 100}};
inline constexpr std::array<const char*, Count> keys{{"health", "food", "hygiene", "sanity", "drink", "energy"}};
inline constexpr std::array<const char*, Count> labels{{"Health", "Food", "Hygiene", "Sanity", "Drink", "Energy"}};

struct Rates {
    double food=0, hygiene=0, sanity=0, stress=0, healthLoss=0, healthRegen=0, sanityRegen=0;
    double drink=0, energy=0, sanityPenalty=0, warningLoss=0, maxHealthLoss=1;
    double warning=30, critical=10, comfort=65;
    bool energyEnabled=false;
};

inline double clampNeed(double value,double fallback=100)
{
    return std::isfinite(value) ? std::clamp(value, 0., 100.) : fallback;
}

inline double interactionSpeed(double value)
{
    return std::isfinite(value) ? std::clamp(value,.25,4.) : 1.;
}

inline double deficit(double value,double threshold)
{
    return std::clamp((threshold-value)/std::max(1.,threshold),0.,1.);
}

inline Values drains(const Values& v,const Rates& r)
{
    Values result{};
    for (const auto need : {Food, Drink, Hygiene, Sanity})
    {
        const double threshold = need == Hygiene ? r.critical : r.warning;
        result[need] = r.warningLoss*deficit(v[need],threshold)
                     + r.healthLoss*deficit(v[need],r.critical);
    }
    return result;
}

inline void step(Values& v,const Rates& r,double elapsed,bool paused)
{
    for (auto& value : v) value=clampNeed(value);
    if (paused || !std::isfinite(elapsed) || elapsed <= 0) return;
    const double dt=std::min(elapsed,2.);
    const double decay=1.+r.sanityPenalty*deficit(v[Sanity],r.warning);
    v[Food]=clampNeed(v[Food]-r.food*dt*decay);
    v[Drink]=clampNeed(v[Drink]-r.drink*dt*decay);
    v[Hygiene]=clampNeed(v[Hygiene]-r.hygiene*dt*decay);
    if (r.energyEnabled) v[Energy]=clampNeed(v[Energy]-r.energy*dt*decay);
    const double stress=deficit(std::min(v[Food],v[Drink]),r.warning)+deficit(v[Hygiene],r.warning);
    v[Sanity]=clampNeed(v[Sanity]+(r.sanityRegen*v[Hygiene]/100.-r.sanity-r.stress*stress)*dt);
    const auto loss=drains(v,r);
    const double drain=std::min(r.maxHealthLoss,loss[Food]+loss[Drink]+loss[Hygiene]+loss[Sanity]);
    if (drain>0) v[Health]=clampNeed(v[Health]-drain*dt);
    else if (std::min({v[Food],v[Drink],v[Hygiene],v[Sanity]})>=r.comfort)
        v[Health]=clampNeed(v[Health]+r.healthRegen*(v[Food]/100.)*dt);
}

inline void advance(Values& v,const Rates& r,double elapsed)
{
    double remaining=std::isfinite(elapsed)?std::clamp(elapsed,0.,86400.):0.;
    while (remaining>0.)
    {
        const double interval=std::min(remaining,2.);
        step(v,r,interval,false);
        remaining-=interval;
    }
}
inline bool withinZoneHeight(double z,double floor,double height,bool bedSeat=false)
{
    // Furniture can place the sit target below the surface used to draw the zone.
    return z>=floor-(bedSeat?1.:.25)&&z<=floor+height;
}

inline bool withinRange(double distance,double radius,bool sameRegion){return sameRegion&&std::isfinite(distance)&&std::isfinite(radius)&&radius>0&&distance>=0&&distance<=radius;}
inline bool wardrobe(bool rp,bool lock,bool nearby,bool temporary,bool detach,bool detachException,bool hud,bool hudException,bool accessory,bool accessoryException){
 return !rp||!lock||nearby||temporary||(detach&&detachException)||(hud&&hudException)||(accessory&&accessoryException);
}
}
