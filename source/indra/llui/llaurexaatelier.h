/** Aelo illustrated theme assets. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llui.h"
#include "lluiimage.h"
#include "llrender2dutils.h"
#include "llaurexamacos.h"
#include "llaelocoastal.h"
#include "llaelomoonveil.h"
#include "llaelocontactsheet.h"
#include "llaeloglasshouse.h"
#include "llaelopremiumscenes.h"
#include "llaurexarpstyle.h"
#include <string>
namespace AurexaAtelier {
inline bool supported(const std::string& s) {
 if(s=="glasshouse" || AeloPremiumScenes::style(s) != AeloPremiumScenes::Style::None)return true;
 if(s=="roleplay_survival"||s=="moonveil"||s=="contact_sheet"||AeloCoastal::supported(s))return true;
 for(const auto* key:{"crimson_court","gothic_eclipse","lofi_afterhours","sakura_daydream","velvet_senpai","static_hearts","seaside_reverie","mecha_pulse","macos"})if(s==key)return true;
 return false;
}
inline LLRectf clip(const std::string& s,const std::string& part,S32 index) {
 if(s=="crimson_court" && part=="Frame") { static const F32 uv[][4]={{0.02711324f,0.95933014f,0.16299841f,0.82631579f},{0.16299841f,0.95933014f,0.22641148f,0.82631579f},{0.22641148f,0.95933014f,0.28076555f,0.82631579f},{0.28076555f,0.95933014f,0.34417863f,0.82631579f},{0.34417863f,0.95933014f,0.48006380f,0.82631579f},{0.02711324f,0.82631579f,0.16299841f,0.76424242f},{0.16299841f,0.82631579f,0.22641148f,0.76424242f},{0.22641148f,0.82631579f,0.28076555f,0.76424242f},{0.28076555f,0.82631579f,0.34417863f,0.76424242f},{0.34417863f,0.82631579f,0.48006380f,0.76424242f},{0.02711324f,0.76424242f,0.16299841f,0.71103668f},{0.16299841f,0.76424242f,0.22641148f,0.71103668f},{0.22641148f,0.76424242f,0.28076555f,0.71103668f},{0.28076555f,0.76424242f,0.34417863f,0.71103668f},{0.34417863f,0.76424242f,0.48006380f,0.71103668f},{0.02711324f,0.71103668f,0.16299841f,0.64896332f},{0.16299841f,0.71103668f,0.22641148f,0.64896332f},{0.22641148f,0.71103668f,0.28076555f,0.64896332f},{0.28076555f,0.71103668f,0.34417863f,0.64896332f},{0.34417863f,0.71103668f,0.48006380f,0.64896332f},{0.02711324f,0.64896332f,0.16299841f,0.51594896f},{0.16299841f,0.64896332f,0.22641148f,0.51594896f},{0.22641148f,0.64896332f,0.28076555f,0.51594896f},{0.28076555f,0.64896332f,0.34417863f,0.51594896f},{0.34417863f,0.64896332f,0.48006380f,0.51594896f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="crimson_court" && part=="Tile") { static const F32 uv[][4]={{0.53189793f,0.96411483f,0.96889952f,0.50956938f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="crimson_court" && part=="Button") { static const F32 uv[][4]={{0.01036683f,0.34609250f,0.11703349f,0.17224880f},{0.11703349f,0.34609250f,0.38854864f,0.17224880f},{0.38854864f,0.34609250f,0.49521531f,0.17224880f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="crimson_court" && part=="Cradle") { static const F32 uv[][4]={{0.51196172f,0.36044657f,0.65502392f,0.14752791f},{0.65502392f,0.36044657f,0.72178628f,0.14752791f},{0.72178628f,0.36044657f,0.77901116f,0.14752791f},{0.77901116f,0.36044657f,0.84577352f,0.14752791f},{0.84577352f,0.36044657f,0.98883573f,0.14752791f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="gothic_eclipse" && part=="Frame") { static const F32 uv[][4]={{0.03030303f,0.97527911f,0.16331738f,0.84298246f},{0.16331738f,0.97527911f,0.22539075f,0.84298246f},{0.22539075f,0.97527911f,0.27859649f,0.84298246f},{0.27859649f,0.97527911f,0.34066986f,0.84298246f},{0.34066986f,0.97527911f,0.47368421f,0.84298246f},{0.03030303f,0.84298246f,0.16331738f,0.78124402f},{0.16331738f,0.84298246f,0.22539075f,0.78124402f},{0.22539075f,0.84298246f,0.27859649f,0.78124402f},{0.27859649f,0.84298246f,0.34066986f,0.78124402f},{0.34066986f,0.84298246f,0.47368421f,0.78124402f},{0.03030303f,0.78124402f,0.16331738f,0.72832536f},{0.16331738f,0.78124402f,0.22539075f,0.72832536f},{0.22539075f,0.78124402f,0.27859649f,0.72832536f},{0.27859649f,0.78124402f,0.34066986f,0.72832536f},{0.34066986f,0.78124402f,0.47368421f,0.72832536f},{0.03030303f,0.72832536f,0.16331738f,0.66658692f},{0.16331738f,0.72832536f,0.22539075f,0.66658692f},{0.22539075f,0.72832536f,0.27859649f,0.66658692f},{0.27859649f,0.72832536f,0.34066986f,0.66658692f},{0.34066986f,0.72832536f,0.47368421f,0.66658692f},{0.03030303f,0.66658692f,0.16331738f,0.53429027f},{0.16331738f,0.66658692f,0.22539075f,0.53429027f},{0.22539075f,0.66658692f,0.27859649f,0.53429027f},{0.27859649f,0.66658692f,0.34066986f,0.53429027f},{0.34066986f,0.66658692f,0.47368421f,0.53429027f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="gothic_eclipse" && part=="Tile") { static const F32 uv[][4]={{0.55263158f,0.94338118f,0.95534290f,0.52631579f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="gothic_eclipse" && part=="Button") { static const F32 uv[][4]={{0.00956938f,0.35486443f,0.11570973f,0.17543860f},{0.11570973f,0.35486443f,0.38588517f,0.17543860f},{0.38588517f,0.35486443f,0.49202552f,0.17543860f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="gothic_eclipse" && part=="Cradle") { static const F32 uv[][4]={{0.52232855f,0.41387560f,0.65917065f,0.08771930f},{0.65917065f,0.41387560f,0.72303030f,0.08771930f},{0.72303030f,0.41387560f,0.77776715f,0.08771930f},{0.77776715f,0.41387560f,0.84162679f,0.08771930f},{0.84162679f,0.41387560f,0.97846890f,0.08771930f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="sakura_daydream" && part=="Frame") { static const F32 uv[][4]={{0.03987241f,0.93381180f,0.17408293f,0.80031898f},{0.17408293f,0.93381180f,0.23671451f,0.80031898f},{0.23671451f,0.93381180f,0.29039872f,0.80031898f},{0.29039872f,0.93381180f,0.35303030f,0.80031898f},{0.35303030f,0.93381180f,0.48724083f,0.80031898f},{0.03987241f,0.80031898f,0.17408293f,0.73802233f},{0.17408293f,0.80031898f,0.23671451f,0.73802233f},{0.23671451f,0.80031898f,0.29039872f,0.73802233f},{0.29039872f,0.80031898f,0.35303030f,0.73802233f},{0.35303030f,0.80031898f,0.48724083f,0.73802233f},{0.03987241f,0.73802233f,0.17408293f,0.68462520f},{0.17408293f,0.73802233f,0.23671451f,0.68462520f},{0.23671451f,0.73802233f,0.29039872f,0.68462520f},{0.29039872f,0.73802233f,0.35303030f,0.68462520f},{0.35303030f,0.73802233f,0.48724083f,0.68462520f},{0.03987241f,0.68462520f,0.17408293f,0.62232855f},{0.17408293f,0.68462520f,0.23671451f,0.62232855f},{0.23671451f,0.68462520f,0.29039872f,0.62232855f},{0.29039872f,0.68462520f,0.35303030f,0.62232855f},{0.35303030f,0.68462520f,0.48724083f,0.62232855f},{0.03987241f,0.62232855f,0.17408293f,0.48883573f},{0.17408293f,0.62232855f,0.23671451f,0.48883573f},{0.23671451f,0.62232855f,0.29039872f,0.48883573f},{0.29039872f,0.62232855f,0.35303030f,0.48883573f},{0.35303030f,0.62232855f,0.48724083f,0.48883573f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="sakura_daydream" && part=="Tile") { static const F32 uv[][4]={{0.53907496f,0.91626794f,0.97049442f,0.49601276f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="sakura_daydream" && part=="Button") { static const F32 uv[][4]={{0.01355662f,0.31578947f,0.11776715f,0.16347687f},{0.11776715f,0.31578947f,0.38303030f,0.16347687f},{0.38303030f,0.31578947f,0.48724083f,0.16347687f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="sakura_daydream" && part=="Cradle") { static const F32 uv[][4]={{0.51116427f,0.36523126f,0.65374801f,0.10446571f},{0.65374801f,0.36523126f,0.72028708f,0.10446571f},{0.72028708f,0.36523126f,0.77732057f,0.10446571f},{0.77732057f,0.36523126f,0.84385965f,0.10446571f},{0.84385965f,0.36523126f,0.98644338f,0.10446571f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="lofi_afterhours" && part=="Frame") { static const F32 uv[][4]={{0.01435407f,0.94019139f,0.15813397f,0.79784689f},{0.15813397f,0.94019139f,0.22523126f,0.79784689f},{0.22523126f,0.94019139f,0.28274322f,0.79784689f},{0.28274322f,0.94019139f,0.34984051f,0.79784689f},{0.34984051f,0.94019139f,0.49362041f,0.79784689f},{0.01435407f,0.79784689f,0.15813397f,0.73141946f},{0.15813397f,0.79784689f,0.22523126f,0.73141946f},{0.22523126f,0.79784689f,0.28274322f,0.73141946f},{0.28274322f,0.79784689f,0.34984051f,0.73141946f},{0.34984051f,0.79784689f,0.49362041f,0.73141946f},{0.01435407f,0.73141946f,0.15813397f,0.67448166f},{0.15813397f,0.73141946f,0.22523126f,0.67448166f},{0.22523126f,0.73141946f,0.28274322f,0.67448166f},{0.28274322f,0.73141946f,0.34984051f,0.67448166f},{0.34984051f,0.73141946f,0.49362041f,0.67448166f},{0.01435407f,0.67448166f,0.15813397f,0.60805423f},{0.15813397f,0.67448166f,0.22523126f,0.60805423f},{0.22523126f,0.67448166f,0.28274322f,0.60805423f},{0.28274322f,0.67448166f,0.34984051f,0.60805423f},{0.34984051f,0.67448166f,0.49362041f,0.60805423f},{0.01435407f,0.60805423f,0.15813397f,0.46570973f},{0.15813397f,0.60805423f,0.22523126f,0.46570973f},{0.22523126f,0.60805423f,0.28274322f,0.46570973f},{0.28274322f,0.60805423f,0.34984051f,0.46570973f},{0.34984051f,0.60805423f,0.49362041f,0.46570973f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="lofi_afterhours" && part=="Tile") { static const F32 uv[][4]={{0.51993620f,0.91148325f,0.98325359f,0.47448166f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="lofi_afterhours" && part=="Button") { static const F32 uv[][4]={{0.01515152f,0.32775120f,0.11988836f,0.17862839f},{0.11988836f,0.32775120f,0.38649123f,0.17862839f},{0.38649123f,0.32775120f,0.49122807f,0.17862839f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="lofi_afterhours" && part=="Cradle") { static const F32 uv[][4]={{0.50000000f,0.33253589f,0.64856459f,0.15151515f},{0.64856459f,0.33253589f,0.71789474f,0.15151515f},{0.71789474f,0.33253589f,0.77732057f,0.15151515f},{0.77732057f,0.33253589f,0.84665072f,0.15151515f},{0.84665072f,0.33253589f,0.99521531f,0.15151515f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="static_hearts" && part=="Frame") { static const F32 uv[][4]={{0.02392344f,0.94976077f,0.16650718f,0.80406699f},{0.16650718f,0.94976077f,0.23304625f,0.80406699f},{0.23304625f,0.94976077f,0.29007974f,0.80406699f},{0.29007974f,0.94976077f,0.35661882f,0.80406699f},{0.35661882f,0.94976077f,0.49920255f,0.80406699f},{0.02392344f,0.80406699f,0.16650718f,0.73607656f},{0.16650718f,0.80406699f,0.23304625f,0.73607656f},{0.23304625f,0.80406699f,0.29007974f,0.73607656f},{0.29007974f,0.80406699f,0.35661882f,0.73607656f},{0.35661882f,0.80406699f,0.49920255f,0.73607656f},{0.02392344f,0.73607656f,0.16650718f,0.67779904f},{0.16650718f,0.73607656f,0.23304625f,0.67779904f},{0.23304625f,0.73607656f,0.29007974f,0.67779904f},{0.29007974f,0.73607656f,0.35661882f,0.67779904f},{0.35661882f,0.73607656f,0.49920255f,0.67779904f},{0.02392344f,0.67779904f,0.16650718f,0.60980861f},{0.16650718f,0.67779904f,0.23304625f,0.60980861f},{0.23304625f,0.67779904f,0.29007974f,0.60980861f},{0.29007974f,0.67779904f,0.35661882f,0.60980861f},{0.35661882f,0.67779904f,0.49920255f,0.60980861f},{0.02392344f,0.60980861f,0.16650718f,0.46411483f},{0.16650718f,0.60980861f,0.23304625f,0.46411483f},{0.23304625f,0.60980861f,0.29007974f,0.46411483f},{0.29007974f,0.60980861f,0.35661882f,0.46411483f},{0.35661882f,0.60980861f,0.49920255f,0.46411483f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="static_hearts" && part=="Tile") { static const F32 uv[][4]={{0.56937799f,0.88277512f,0.94657097f,0.52392344f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="static_hearts" && part=="Button") { static const F32 uv[][4]={{0.02073365f,0.31658692f,0.12617225f,0.16586922f},{0.12617225f,0.31658692f,0.39456140f,0.16586922f},{0.39456140f,0.31658692f,0.50000000f,0.16586922f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="static_hearts" && part=="Cradle") { static const F32 uv[][4]={{0.50159490f,0.31658692f,0.64848485f,0.14354067f},{0.64848485f,0.31658692f,0.71703349f,0.14354067f},{0.71703349f,0.31658692f,0.77578947f,0.14354067f},{0.77578947f,0.31658692f,0.84433812f,0.14354067f},{0.84433812f,0.31658692f,0.99122807f,0.14354067f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="mecha_pulse" && part=="Frame") { static const F32 uv[][4]={{0.03588517f,0.91786284f,0.17200957f,0.78843700f},{0.17200957f,0.91786284f,0.23553429f,0.78843700f},{0.23553429f,0.91786284f,0.28998405f,0.78843700f},{0.28998405f,0.91786284f,0.35350877f,0.78843700f},{0.35350877f,0.91786284f,0.48963317f,0.78843700f},{0.03588517f,0.78843700f,0.17200957f,0.72803828f},{0.17200957f,0.78843700f,0.23553429f,0.72803828f},{0.23553429f,0.78843700f,0.28998405f,0.72803828f},{0.28998405f,0.78843700f,0.35350877f,0.72803828f},{0.35350877f,0.78843700f,0.48963317f,0.72803828f},{0.03588517f,0.72803828f,0.17200957f,0.67626794f},{0.17200957f,0.72803828f,0.23553429f,0.67626794f},{0.23553429f,0.72803828f,0.28998405f,0.67626794f},{0.28998405f,0.72803828f,0.35350877f,0.67626794f},{0.35350877f,0.72803828f,0.48963317f,0.67626794f},{0.03588517f,0.67626794f,0.17200957f,0.61586922f},{0.17200957f,0.67626794f,0.23553429f,0.61586922f},{0.23553429f,0.67626794f,0.28998405f,0.61586922f},{0.28998405f,0.67626794f,0.35350877f,0.61586922f},{0.35350877f,0.67626794f,0.48963317f,0.61586922f},{0.03588517f,0.61586922f,0.17200957f,0.48644338f},{0.17200957f,0.61586922f,0.23553429f,0.48644338f},{0.23553429f,0.61586922f,0.28998405f,0.48644338f},{0.28998405f,0.61586922f,0.35350877f,0.48644338f},{0.35350877f,0.61586922f,0.48963317f,0.48644338f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="mecha_pulse" && part=="Tile") { static const F32 uv[][4]={{0.57256778f,0.87161085f,0.93620415f,0.52073365f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="mecha_pulse" && part=="Button") { static const F32 uv[][4]={{0.00956938f,0.30861244f,0.11658692f,0.15071770f},{0.11658692f,0.30861244f,0.38899522f,0.15071770f},{0.38899522f,0.30861244f,0.49601276f,0.15071770f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="mecha_pulse" && part=="Cradle") { static const F32 uv[][4]={{0.51036683f,0.33572568f,0.65534290f,0.14354067f},{0.65534290f,0.33572568f,0.72299841f,0.14354067f},{0.72299841f,0.33572568f,0.78098884f,0.14354067f},{0.78098884f,0.33572568f,0.84864434f,0.14354067f},{0.84864434f,0.33572568f,0.99362041f,0.14354067f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="velvet_senpai" && part=="Frame") { static const F32 uv[][4]={{0.00877193f,0.94896332f,0.15901116f,0.79633174f},{0.15901116f,0.94896332f,0.22912281f,0.79633174f},{0.22912281f,0.94896332f,0.28921850f,0.79633174f},{0.28921850f,0.94896332f,0.35933014f,0.79633174f},{0.35933014f,0.94896332f,0.50956938f,0.79633174f},{0.00877193f,0.79633174f,0.15901116f,0.72510367f},{0.15901116f,0.79633174f,0.22912281f,0.72510367f},{0.22912281f,0.79633174f,0.28921850f,0.72510367f},{0.28921850f,0.79633174f,0.35933014f,0.72510367f},{0.35933014f,0.79633174f,0.50956938f,0.72510367f},{0.00877193f,0.72510367f,0.15901116f,0.66405104f},{0.15901116f,0.72510367f,0.22912281f,0.66405104f},{0.22912281f,0.72510367f,0.28921850f,0.66405104f},{0.28921850f,0.72510367f,0.35933014f,0.66405104f},{0.35933014f,0.72510367f,0.50956938f,0.66405104f},{0.00877193f,0.66405104f,0.15901116f,0.59282297f},{0.15901116f,0.66405104f,0.22912281f,0.59282297f},{0.22912281f,0.66405104f,0.28921850f,0.59282297f},{0.28921850f,0.66405104f,0.35933014f,0.59282297f},{0.35933014f,0.66405104f,0.50956938f,0.59282297f},{0.00877193f,0.59282297f,0.15901116f,0.44019139f},{0.15901116f,0.59282297f,0.22912281f,0.44019139f},{0.22912281f,0.59282297f,0.28921850f,0.44019139f},{0.28921850f,0.59282297f,0.35933014f,0.44019139f},{0.35933014f,0.59282297f,0.50956938f,0.44019139f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="velvet_senpai" && part=="Tile") { static const F32 uv[][4]={{0.55183413f,0.89872408f,0.94338118f,0.53189793f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="velvet_senpai" && part=="Button") { static const F32 uv[][4]={{0.01116427f,0.30701754f,0.11730463f,0.15151515f},{0.11730463f,0.30701754f,0.38748006f,0.15151515f},{0.38748006f,0.30701754f,0.49362041f,0.15151515f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="velvet_senpai" && part=="Cradle") { static const F32 uv[][4]={{0.50398724f,0.34370016f,0.65111643f,0.08612440f},{0.65111643f,0.34370016f,0.71977671f,0.08612440f},{0.71977671f,0.34370016f,0.77862839f,0.08612440f},{0.77862839f,0.34370016f,0.84728868f,0.08612440f},{0.84728868f,0.34370016f,0.99441786f,0.08612440f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="seaside_reverie" && part=="Frame") { static const F32 uv[][4]={{0.01913876f,0.93381180f,0.17631579f,0.78237640f},{0.17631579f,0.93381180f,0.24966507f,0.78237640f},{0.24966507f,0.93381180f,0.31253589f,0.78237640f},{0.31253589f,0.93381180f,0.38588517f,0.78237640f},{0.38588517f,0.93381180f,0.54306220f,0.78237640f},{0.01913876f,0.78237640f,0.17631579f,0.71170654f},{0.17631579f,0.78237640f,0.24966507f,0.71170654f},{0.24966507f,0.78237640f,0.31253589f,0.71170654f},{0.31253589f,0.78237640f,0.38588517f,0.71170654f},{0.38588517f,0.78237640f,0.54306220f,0.71170654f},{0.01913876f,0.71170654f,0.17631579f,0.65113238f},{0.17631579f,0.71170654f,0.24966507f,0.65113238f},{0.24966507f,0.71170654f,0.31253589f,0.65113238f},{0.31253589f,0.71170654f,0.38588517f,0.65113238f},{0.38588517f,0.71170654f,0.54306220f,0.65113238f},{0.01913876f,0.65113238f,0.17631579f,0.58046252f},{0.17631579f,0.65113238f,0.24966507f,0.58046252f},{0.24966507f,0.65113238f,0.31253589f,0.58046252f},{0.31253589f,0.65113238f,0.38588517f,0.58046252f},{0.38588517f,0.65113238f,0.54306220f,0.58046252f},{0.01913876f,0.58046252f,0.17631579f,0.42902711f},{0.17631579f,0.58046252f,0.24966507f,0.42902711f},{0.24966507f,0.58046252f,0.31253589f,0.42902711f},{0.31253589f,0.58046252f,0.38588517f,0.42902711f},{0.38588517f,0.58046252f,0.54306220f,0.42902711f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="seaside_reverie" && part=="Tile") { static const F32 uv[][4]={{0.57496013f,0.88038278f,0.96331738f,0.49840510f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="seaside_reverie" && part=="Button") { static const F32 uv[][4]={{0.01275917f,0.27272727f,0.12556619f,0.13397129f},{0.12556619f,0.27272727f,0.41271132f,0.13397129f},{0.41271132f,0.27272727f,0.52551834f,0.13397129f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="seaside_reverie" && part=="Cradle") { static const F32 uv[][4]={{0.53827751f,0.28389155f,0.67272727f,0.11562998f},{0.67272727f,0.28389155f,0.73547049f,0.11562998f},{0.73547049f,0.28389155f,0.78925040f,0.11562998f},{0.78925040f,0.28389155f,0.85199362f,0.11562998f},{0.85199362f,0.28389155f,0.98644338f,0.11562998f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="macos" && part=="Frame") { static const F32 uv[][4]={{0.05741627f,0.90829346f,0.18421053f,0.78819777f},{0.18421053f,0.90829346f,0.24338118f,0.78819777f},{0.24338118f,0.90829346f,0.29409888f,0.78819777f},{0.29409888f,0.90829346f,0.35326954f,0.78819777f},{0.35326954f,0.90829346f,0.48006380f,0.78819777f},{0.05741627f,0.78819777f,0.18421053f,0.73215311f},{0.18421053f,0.78819777f,0.24338118f,0.73215311f},{0.24338118f,0.78819777f,0.29409888f,0.73215311f},{0.29409888f,0.78819777f,0.35326954f,0.73215311f},{0.35326954f,0.78819777f,0.48006380f,0.73215311f},{0.05741627f,0.73215311f,0.18421053f,0.68411483f},{0.18421053f,0.73215311f,0.24338118f,0.68411483f},{0.24338118f,0.73215311f,0.29409888f,0.68411483f},{0.29409888f,0.73215311f,0.35326954f,0.68411483f},{0.35326954f,0.73215311f,0.48006380f,0.68411483f},{0.05741627f,0.68411483f,0.18421053f,0.62807018f},{0.18421053f,0.68411483f,0.24338118f,0.62807018f},{0.24338118f,0.68411483f,0.29409888f,0.62807018f},{0.29409888f,0.68411483f,0.35326954f,0.62807018f},{0.35326954f,0.68411483f,0.48006380f,0.62807018f},{0.05741627f,0.62807018f,0.18421053f,0.50797448f},{0.18421053f,0.62807018f,0.24338118f,0.50797448f},{0.24338118f,0.62807018f,0.29409888f,0.50797448f},{0.29409888f,0.62807018f,0.35326954f,0.50797448f},{0.35326954f,0.62807018f,0.48006380f,0.50797448f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="macos" && part=="Tile") { static const F32 uv[][4]={{0.55980861f,0.88676236f,0.93700159f,0.52392344f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="macos" && part=="Button") { static const F32 uv[][4]={{0.02870813f,0.31419458f,0.12870813f,0.15869219f},{0.12870813f,0.31419458f,0.38325359f,0.15869219f},{0.38325359f,0.31419458f,0.48325359f,0.15869219f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 if(s=="macos" && part=="Cradle") { static const F32 uv[][4]={{0.50717703f,0.31020734f,0.65071770f,0.16028708f},{0.65071770f,0.31020734f,0.71770335f,0.16028708f},{0.71770335f,0.31020734f,0.77511962f,0.16028708f},{0.77511962f,0.31020734f,0.84210526f,0.16028708f},{0.84210526f,0.31020734f,0.98564593f,0.16028708f}}; return LLRectf(uv[index][0],uv[index][1],uv[index][2],uv[index][3]); }
 return LLRectf(0.f,1.f,1.f,0.f);
}
// Atlas coordinates are relative to the original PNG. The image provider pads
// local non-power-of-two images and supplies the content rectangle asynchronously.
// Never overwrite that rectangle: doing so samples padding/neighboring artwork.
inline LLRectf textureClip(const LLRectf& content,const LLRectf& tile) {
 const F32 w=content.mRight-content.mLeft,h=content.mTop-content.mBottom;
 return LLRectf(content.mLeft+tile.mLeft*w,content.mBottom+tile.mTop*h,
                content.mLeft+tile.mRight*w,content.mBottom+tile.mBottom*h);
}
inline void piece(const std::string& s,const std::string& part,S32 index,const LLRect& rect,F32 alpha) {
 if(rect.getWidth()<=0 || rect.getHeight()<=0)return;
 const char* styles[]={"crimson_court","gothic_eclipse","lofi_afterhours","sakura_daydream","velvet_senpai","static_hearts","seaside_reverie","mecha_pulse"};
 S32 style=0;while(style<8 && s!=styles[style])++style;
 if(style>=8 || index<0 || index>=(part=="Frame"?25:part=="Tile"?1:part=="Button"?3:part=="Cradle"?5:0))return;
 static LLUIImagePtr images[8];
 auto& image=images[style];
 if(!image)image=LLUI::getUIImage("AurexaAtelier74_"+s+"_Frame_0");
 if(!image)return;
 const LLRectf uv=textureClip(image->getClipRegion(),clip(s,part,index));
 gl_draw_scaled_image(rect.mLeft,rect.mBottom,rect.getWidth(),rect.getHeight(),
                      image->getImage(),LLColor4::white%alpha,uv);
}
inline bool draw(const std::string& s,const std::string& part,const LLRect& rect,F32 alpha) {
 if(!supported(s)||rect.getWidth()<4||rect.getHeight()<4)return false;
 if(s=="roleplay_survival"){AurexaRPStyle::component(part,rect,alpha);return true;}
 if(s=="glasshouse"){
  if(part=="Cradle" || part=="Frame") AeloGlasshouse::pane(rect,alpha,part=="Cradle");
  else AeloGlasshouse::button(rect,alpha,false,false,0.f);
  return true;
 }
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None){
  if(part=="Cradle" || part=="Frame") AeloPremiumScenes::pane(rect,style,alpha);
  else AeloPremiumScenes::button(rect,style,alpha,false,false,0.f,part=="Tile");
  return true;
 }
 if(s=="contact_sheet"){AeloContactSheet::component(part,rect,alpha);return true;}
 if(s=="moonveil"){AeloMoonveil::component(part,rect,alpha);return true;}
 if(AeloCoastal::supported(s)){AeloCoastal::component(s,part,rect,alpha);return true;}
 if(s=="macos"){AurexaMacOS::component(part,rect,alpha);return true;}
 if(part=="Tile"){piece(s,part,0,rect,alpha);return true;}
 if(part=="Frame") {
  // Keep detailed corner artwork fixed in UI pixels instead of stretching it.
  const S32 k=llmin(s=="macos"?16:28,llmin(rect.getWidth(),rect.getHeight())/3);
  const S32 cx=(rect.mLeft+rect.mRight)/2,cy=(rect.mTop+rect.mBottom)/2;
  const S32 mx=llmin(12,llmax(0,(rect.getWidth()-2*k)/4)),my=llmin(12,llmax(0,(rect.getHeight()-2*k)/4));
  const S32 x[]={rect.mLeft,rect.mLeft+k,cx-mx,cx+mx,rect.mRight-k,rect.mRight};
  const S32 y[]={rect.mTop,rect.mTop-k,cy+my,cy-my,rect.mBottom+k,rect.mBottom};
  for(S32 row=0;row<5;++row)for(S32 col=0;col<5;++col) {
   if(row>0&&row<4&&col>0&&col<4)continue; // Empty artwork center must never cover content.
   piece(s,part,row*5+col,LLRect(x[col],y[row],x[col+1],y[row+1]),alpha);
  }
 } else if(part=="Cradle") {
  const S32 k=llmin(rect.getWidth()/4,llmin(72,rect.getHeight())),cx=(rect.mLeft+rect.mRight)/2;
  const S32 m=llmin(18,llmax(0,(rect.getWidth()-2*k)/4));
  const S32 x[]={rect.mLeft,rect.mLeft+k,cx-m,cx+m,rect.mRight-k,rect.mRight};
  for(S32 col=0;col<5;++col)piece(s,part,col,LLRect(x[col],rect.mTop,x[col+1],rect.mBottom),alpha);
 } else {
  const S32 k=llmin(rect.getWidth()/3,part=="Cradle"?llmin(72,rect.getHeight()):llmin(24,rect.getHeight()));
  const S32 x[]={rect.mLeft,rect.mLeft+k,rect.mRight-k,rect.mRight};
  for(S32 col=0;col<3;++col)piece(s,part,col,LLRect(x[col],rect.mTop,x[col+1],rect.mBottom),alpha);
 }
 return true;
}
inline S32 dockRise(const std::string& s,S32 index,S32 count,S32 size) {
 if(count<3)return 0;
 const S32 peak=s=="moonveil"?llmin(6,size/8):s=="gothic_eclipse"?llmin(18,size/3):s=="crimson_court"?llmin(12,size/4):s=="sakura_daydream"?llmin(8,size/6):0;
 const S32 offset=2*index-(count-1);
 const F32 x=F32(offset<0?-offset:offset)/F32(count-1);
 return ll_round(F32(peak)*x*x);
}
inline LLColor4 controlInk(const std::string& s) {
 if(s=="roleplay_survival")return AurexaRPStyle::inkColor;
 if(s=="glasshouse")return AeloGlasshouse::ink();
 if(const auto style=AeloPremiumScenes::style(s); style!=AeloPremiumScenes::Style::None)return AeloPremiumScenes::materials(style).ink;
 if(s=="contact_sheet")return AeloContactSheet::ink();
 if(s=="moonveil")return AeloMoonveil::ink();
 return AeloCoastal::supported(s)||s=="lofi_afterhours"||s=="sakura_daydream"||s=="seaside_reverie"||s=="macos" ? LLColor4(.08f,.10f,.14f,1.f):LLColor4(.98f,.97f,1.f,1.f);
}
}
