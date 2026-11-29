/** Account-local, opt-in roleplay. LGPL-2.1-only. */
#pragma once
#include "llsd.h"
#include "lluuid.h"
#include "llaurexarpstats.h"
#include <string>
#include <string_view>
namespace AurexaRP {
enum class InteractionKind { Object, Zone, Meal };
double interactionSpeed(InteractionKind kind,std::string_view type);
void setInteractionSpeed(InteractionKind kind,std::string_view type,double speed);
bool enabled();bool active();void setEnabled(bool);void update();void shutdown();
void drawOverlay(S32 width,S32 height);void notice(const std::string&);
LLSD& data();const LLSD& savedData();const LLSD& config();const AurexaRPStats::Values& stats();
void setStats(const AurexaRPStats::Values&);void restore(const LLSD& effects,double multiplier=1.,bool drink=false);
bool paused();bool collapsed();bool energyEnabled();bool splitDrink();F32 sanityDesaturation();
void setCreatorPaused(bool);bool creatorPaused();
void cloudConsent(bool);void restoreCloud();void deleteCloud();
void simulate(double seconds);std::string healthBreakdown();
void save();LLSD readJSON(const std::string& path,size_t limit=1024*1024);bool writeJSON(const std::string&,const LLSD&);
bool writeJSONText(const std::string& path,std::string_view text);
std::string status();void setStatus(const std::string&);
}
