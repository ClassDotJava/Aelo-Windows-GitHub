// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelovesper.h"

#include "llagent.h"
#include "llinstantmessage.h"
#include "llviewercontrol.h"
#include <cmath>
#include <set>

namespace AeloVesper
{
namespace
{
LLUUID account, login;
std::set<LLUUID> circle;
bool hushed=false;
Grade look;
Split sweep;

bool current()
{
    return account.notNull() && account==gAgentID && login.notNull() && login==gAgent.getSessionID();
}
}

void stop()
{
    hushed=false;
    preview({});
    account.setNull();
    login.setNull();
    circle.clear();
}

void start()
{
    stop();
    account=gAgentID;
    login=gAgent.getSessionID();
    if(!current() || !gSavedPerAccountSettings.controlExists("AeloVesperCircle"))return;
    const LLSD ids=gSavedPerAccountSettings.getLLSD("AeloVesperCircle");
    if(ids.isArray())for(auto i=ids.beginArray();i!=ids.endArray();++i)
        if(i->asUUID().notNull())circle.insert(i->asUUID());
}

bool quiet() {return hushed && current();}
void hush(bool enabled) {hushed=enabled && current();}
bool starred(const LLUUID& session) {return circle.count(session)!=0;}

void toggle(const LLUUID& session)
{
    if(session.isNull() || !current())return;
    if(!circle.erase(session))circle.insert(session);
    // Session IDs only. Never store names, message previews or the Hush state.
    if(!gSavedPerAccountSettings.controlExists("AeloVesperCircle"))return;
    LLSD ids=LLSD::emptyArray();
    for(const auto& id:circle)ids.append(id.asString());
    gSavedPerAccountSettings.setLLSD("AeloVesperCircle",ids);
}

bool holding(const LLUUID& session)
{
    return quiet() && session.notNull() && !starred(session);
}

bool hold(const LLSD& event)
{
    if(!quiet() || !event.has("message") || event["is_region_msg"].asBoolean() ||
       event["offer_count_changed"].asBoolean() || gAgent.isDoNotDisturb())return false;
    const LLUUID sender=event["from_id"].asUUID();
    const auto from=event["from"].asString();
    return sender.notNull() && sender!=gAgentID && from!=SYSTEM_FROM &&
           from!=INTERACTIVE_SYSTEM_FROM && holding(event["session_id"].asUUID());
}

void preview(const Grade& value)
{
    look=value;
    sweep={};
}

void previewSplit(const Grade& previous, const Grade& next, F32 threshold, F32 progress)
{
    preview(next);
    if(threshold>0.f && progress>=0.f && progress<1.f)
        sweep={previous, threshold, std::sin(F_PI*progress)};
}

Grade grade() {return look.strength>0.f && current()?look:Grade{};}
Split split() {return sweep.active() && current()?sweep:Split{};}
}
