/** Material motion for original premium artwork. SPDX-License-Identifier: LGPL-2.1-only. */
#pragma once
#include <array>
#include <cmath>
#include <string_view>

namespace AeloNativeMotion
{
enum class Kind { Paper, Cloth, Water, Leaves, Mist, Neon, Metal, Marquee, Embers, Clouds, Ribbon, Transit, Solar, Ink };
struct Profile { const char* id;Kind kind;float period,amplitude; };
inline constexpr std::array profiles{
    Profile{"mecha_pulse",Kind::Metal,8.f,.45f},
    Profile{"crimson_court",Kind::Embers,8.f,1.5f},
    Profile{"deep_current",Kind::Water,8.f,2.3f},
    Profile{"velvet_hour",Kind::Marquee,8.f,2.f},
    Profile{"glasshouse",Kind::Leaves,8.f,2.6f},
    Profile{"gothic_eclipse",Kind::Mist,10.f,2.1f},
    Profile{"lofi_afterhours",Kind::Mist,10.f,2.1f},
    Profile{"sakura_daydream",Kind::Leaves,8.f,2.6f},
    Profile{"velvet_senpai",Kind::Ribbon,8.f,2.5f},
    Profile{"static_hearts",Kind::Neon,6.f,.4f},
    Profile{"seaside_reverie",Kind::Water,8.f,2.3f},
    Profile{"cozy_breeze",Kind::Leaves,10.f,2.6f},
    Profile{"dreem",Kind::Clouds,10.f,2.6f},
    Profile{"moonveil",Kind::Mist,10.f,2.1f},
    Profile{"contact_sheet",Kind::Paper,8.f,3.f},
    Profile{"arcade_cabinet",Kind::Neon,6.f,.4f},
    Profile{"paper_district",Kind::Paper,8.f,3.f},
    Profile{"sample_room",Kind::Cloth,8.f,2.6f},
    Profile{"night_service",Kind::Transit,8.f,.5f},
    Profile{"kitty_hotline",Kind::Ribbon,8.f,2.5f},
    Profile{"chromaforge",Kind::Metal,10.f,.5f},
    Profile{"lumen_grove",Kind::Leaves,10.f,2.8f},
    Profile{"sunstone_relay",Kind::Solar,8.f,.5f},
    Profile{"ink_mischief",Kind::Ink,6.f,.23f},
    Profile{"koi_garden",Kind::Water,12.f,2.2f}};
inline const Profile* find(std::string_view id)
{
    for(const auto& profile:profiles)if(id==profile.id)return &profile;
    return nullptr;
}
struct Point { float dx=0.f,dy=0.f,du=0.f,dv=0.f,light=1.f; };
// Continuous periodic motion in logical UI units. Live text and widget bounds
// stay fixed; paper, fabric, foliage and painted materials move underneath.
inline Point sample(const Profile& p,float phase,float x,float y,float gain=1.f)
{
    constexpr float tau=6.283185307179586f;
    const float xx=2.f*x-1.f,yy=2.f*y-1.f;
    const float ex=xx*xx*xx*xx,ey=yy*yy*yy*yy;
    const float edge=(ex+ey)*.5f;
    const float body=.35f+.65f*edge;
    const float wave=std::sin(phase+x*tau),cross=std::sin(phase-y*tau);
    const float a=p.amplitude*gain;
    Point result;
    switch(p.kind)
    {
    case Kind::Ink:
        // Light catches the registration pins while the drawn page stays still.
        result.light=1.f+a*ex*(.5f+.5f*std::sin(phase-x*tau*.5f));
        break;
    case Kind::Paper:
        result.dy=a*wave*(.7f*ex+.3f*ey);
        result.dx=a*.28f*cross*ex;
        result.du=.003f*cross;result.dv=.002f*wave;
        result.light=1.f+.07f*wave*edge;
        break;
    case Kind::Cloth:
    case Kind::Marquee:
        result.dy=a*.85f*wave*(.25f+.75f*ey);
        result.du=.008f*cross;result.dv=.006f*wave;
        result.light=1.f+.12f*std::sin(phase+x*tau*2.f)*body;
        break;
    case Kind::Water:
        result.dx=a*.45f*cross*(.20f+.80f*ex);result.dy=a*.60f*wave*(.15f+.85f*ey);
        result.du=.012f*cross;result.dv=.009f*std::sin(phase+x*tau*2.f);
        result.light=1.f+.16f*std::sin(phase+x*tau-y*tau)*body;
        break;
    case Kind::Leaves:
    case Kind::Ribbon:
        result.dx=a*.60f*wave*(.15f+.85f*ex);result.dy=a*cross*(.25f+.75f*ex);
        result.light=1.f+.10f*wave*body;
        break;
    case Kind::Mist:
    case Kind::Clouds:
        result.dy=a*wave*(.20f+.80f*edge);result.dx=a*.40f*cross*(.15f+.85f*ex);
        result.du=.009f*std::sin(phase);result.dv=.006f*wave;
        result.light=1.f+.09f*cross*body;
        break;
    case Kind::Neon:
    case Kind::Transit:
        // Painted key edges, carriage windows and marquee lamps receive a
        // traveling light pass. The station/cabinet structure does not slide.
        result.light=1.f+.22f*std::sin(phase-x*tau*2.f)*body;
        break;
    case Kind::Metal:
    case Kind::Solar:
        result.light=1.f+.20f*std::sin(phase-x*tau)*body;
        break;
    case Kind::Embers:
        result.dy=a*.35f*wave*ey;
        result.light=1.f+.16f*std::sin(phase+x*tau*2.f+y*tau)*body;
        break;
    }
    return result;
}
}
