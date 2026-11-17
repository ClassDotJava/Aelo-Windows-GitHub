/** Aelo experimental RLV controls. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexarlv.h"
#include "llaurexarlvpolicy.h"
#include "llagent.h"
#include "llviewercontrol.h"
#include "llframetimer.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "lllineeditor.h"
#include "llnotificationsutil.h"
#include "llscrolllistctrl.h"
#include "llsdutil.h"
#include "lltextbox.h"
#include "lltexteditor.h"
#include "llchat.h"
#include <sstream>
extern void send_chat_from_viewer(const std::string&, EChatType, S32);
namespace {
struct Review {
    U32 ticket;
    std::string message;
    std::string name;
};
struct Context {
    AurexaRLVPolicy::State rules;
    std::map<std::string, std::string> names;
    LLUUID session;
    std::map<LLUUID, Review> reviews;
    std::set<LLUUID> allowed;
    U32 nextTicket = 0;
    F64 lastPrompt = -10.;
    bool enablePrompt = false;
    std::string result = "No commands received.";
    boost::signals2::connection settingConnection;
};
Context& context() {
    // Agent and object cleanup can run during static destruction. Keep this
    // small, bounded context alive for the process lifetime to avoid order bugs.
    static Context* value = new Context;
    return *value;
}
F64 sReplyWindow = 0.;
U32 sReplyCount = 0;
bool reviewMessage(const LLUUID& source, const std::string& message, const std::string& name);
void reply(S32 channel,const std::string& text) {
    const F64 now=LLFrameTimer::getElapsedSeconds();
    if(now-sReplyWindow>=1.) { sReplyWindow=now;sReplyCount=0; }
    if(sReplyCount++ < 16 && gAgent.getRegion()) send_chat_from_viewer(text.substr(0,1000),CHAT_TYPE_NORMAL,channel);
}
}
void AurexaRLV::forget(const LLUUID& source)
{
    const auto id = source.asString();
    context().rules.clear(id);
    context().names.erase(id);
    context().reviews.erase(source);
    context().allowed.erase(source);
}

void AurexaRLV::reset()
{
    context().rules.rules.clear();
    context().names.clear();
    context().reviews.clear();
    context().allowed.clear();
    context().enablePrompt = false;
    context().lastPrompt = -10.;
    context().result = "Restrictions cleared.";
}
bool AurexaRLV::enabled() {
    // Observe even Debug Settings changes; toggling off always clears old state.
    auto setting = gSavedSettings.getControl("AurexaRLVEnabled");
    if (!setting) return false;
    if (!context().settingConnection.connected())
        context().settingConnection = setting->getSignal()->connect(
            [](LLControlVariable*, const LLSD&, const LLSD&) { AurexaRLV::reset(); });
    if(context().session!=gAgent.getSessionID()) { reset();context().session=gAgent.getSessionID(); }
    return gSavedSettings.getBOOL("AurexaRLVEnabled");
}
bool AurexaRLV::blocked(const char* command) { return enabled() && context().rules.blocked(command); }
bool AurexaRLV::active()
{
    return gSavedSettings.getBOOL("AeloRLVSafety") && enabled() && !context().rules.rules.empty();
}

bool AurexaRLV::release()
{
    if (!gSavedSettings.getBOOL("AeloRLVSafety") || !enabled())
    {
        return false;
    }
    const auto count = context().rules.rules.size();
    gSavedSettings.setBOOL("AurexaRLVEnabled", false);
    reset();
    context().result = "RLV released. Restrictions cleared for " + std::to_string(count) + " objects.";
    return true;
}

bool AurexaRLV::consumeSafeword(const std::string& text)
{
    if (!gSavedSettings.getBOOL("AeloRLVSafety"))
    {
        return false;
    }
    const auto word = gSavedSettings.getString("AurexaRLVSafeword");
    if (word.empty() || text != word)
    {
        return false;
    }
    release();
    return true;
}

bool AurexaRLV::receive(const LLUUID& source,const LLUUID& owner,const std::string& message,
                        const std::string& object_name) {
    if(!enabled() || source.isNull() || owner!=gAgent.getID() || message.empty() || message[0]!='@') return false;
    if(message.size()>4096) { context().result="Command message too long; ignored.";return true; }
    if (reviewMessage(source, message, object_name)) return true;
    std::istringstream input(message.substr(1));std::string part;U32 count=0;
    bool failed=false;
    while(std::getline(input,part,',')) {
        if(++count>64) { failed=true;break; }
        const auto c=AurexaRLVPolicy::parse(part); bool accepted=false;int channel=0;
        if(c.valid && c.name=="clear" && c.option.empty()) {
            context().rules.clear(source.asString(),c.param);accepted=true;
        } else if(c.valid && AurexaRLVPolicy::channel(c.param,channel)) {
            if((c.name=="version" || c.name=="versionnew") && c.option.empty()) {
                // Never impersonate a complete RLV API implementation.
                reply(channel,"Aelo Viewer experimental RLV subset 0.1 (not full RLV/RLVa)");accepted=true;
            } else if(c.name=="versionnum" && c.option.empty()) {
                reply(channel,"0");accepted=true;
            } else if (c.name == "getcommand") {
                if (const auto commands = AurexaRLVPolicy::commandList(c.option))
                {
                    reply(channel, *commands);
                    accepted = true;
                }
            } else if(c.name=="getstatus" || c.name=="getstatusall") {
                const auto split=c.option.find(';');
                const auto filter=c.option.substr(0,split);
                const auto sep=split==std::string::npos?"/":c.option.substr(split+1);
                reply(channel,context().rules.status(c.name=="getstatus"?source.asString():"",filter,sep));accepted=true;
            }
        } else if(context().rules.change(source.asString(),c)) {
            accepted=true;
            if(c.name=="fly" && context().rules.blocked("fly")) gAgent.setFlying(false);
        }
        failed |= !accepted;
    }
    const auto id = source.asString();
    if (context().rules.rules.count(id))
    {
        std::string name = object_name;
        LLStringUtil::stripNonprintable(name);
        if (name.empty() || LLUUID::validate(name)) name = "Owned object";
        context().names[id] = std::move(name);
    }
    else
    {
        context().names.erase(id);
    }
    context().result=failed?"Unsupported or invalid commands ignored. This is a limited RLV subset.":"Last commands accepted.";
    return true;
}
namespace {
std::string sourceLabel(std::string name)
{
    LLStringUtil::stripNonprintable(name);
    LLStringUtil::trim(name);
    if (name.empty() || LLUUID::validate(name)) return "Owned object";
    return utf8str_truncate(name, 80);
}

bool reviewMessage(const LLUUID& source, const std::string& message, const std::string& name)
{
    if (!gSavedSettings.getBOOL("AeloRLVTrustControls")) return false;
    auto& state = context();
    const auto trusted = gSavedPerAccountSettings.getLLSD("AeloRLVTrustedObjects");
    const auto id = source.asString();
    if (trusted.has(id)) return !trusted[id]["allow"].asBoolean();
    if (state.allowed.count(source)) return false;

    using AurexaRLVPolicy::Effect;
    std::istringstream commands(message.substr(1));
    std::string part;
    bool restrict = false, release = false;
    for (S32 count = 0; count < 64 && std::getline(commands, part, ','); ++count)
    {
        const auto effect = AurexaRLVPolicy::effect(AurexaRLVPolicy::parse(part));
        restrict |= effect == Effect::Restrict;
        release |= effect == Effect::Release;
    }
    if (!restrict)
    {
        if (release) state.reviews.erase(source);
        return false;
    }
    if (auto review = state.reviews.find(source); review != state.reviews.end())
    {
        review->second.message = message;
        return true;
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (state.reviews.size() >= 12 || now - state.lastPrompt < 2.) return true;
    state.lastPrompt = now;
    const U32 ticket = ++state.nextTicket;
    state.reviews.emplace(source, Review{ticket, message, sourceLabel(name)});
    const LLUUID session = gAgent.getSessionID();
    LLSD args;
    args["OBJECT"] = sourceLabel(name);
    LLNotificationsUtil::add("AeloRLVObjectApproval", args, LLSD(),
        [source, session, ticket](const LLSD& notification, const LLSD& response)
        {
            auto& state = context();
            const auto pending = state.reviews.find(source);
            if (session != gAgent.getSessionID() || pending == state.reviews.end() ||
                pending->second.ticket != ticket || !AurexaRLV::enabled())
                return false;
            auto review = std::move(pending->second);
            state.reviews.erase(pending);
            const S32 option = LLNotificationsUtil::getSelectedOption(notification, response);
            if (option == 1 || option == 2)
            {
                auto rules = gSavedPerAccountSettings.getLLSD("AeloRLVTrustedObjects");
                if (rules.size() < 128)
                {
                    auto& decision = rules[source.asString()];
                    decision["name"] = review.name;
                    decision["allow"] = option == 1;
                    gSavedPerAccountSettings.setLLSD("AeloRLVTrustedObjects", rules);
                }
                else if (option == 1 && state.allowed.size() < 128)
                    state.allowed.insert(source);
            }
            if (option == 0 && state.allowed.size() < 128) state.allowed.insert(source);
            if (option == 0 || option == 1)
            {
                const auto choices = gSavedPerAccountSettings.getLLSD("AeloRLVTrustedObjects");
                if (state.allowed.count(source) || choices[source.asString()]["allow"].asBoolean())
                    AurexaRLV::receive(source, gAgent.getID(), review.message, review.name);
            }
            return false;
        });
    return true;
}
}

void AurexaRLV::requestEnabled(bool enable)
{
    if (!enable || !gSavedSettings.getBOOL("AeloRLVTrustControls") ||
        gSavedPerAccountSettings.getBOOL("AeloRLVConsent"))
    {
        gSavedSettings.setBOOL("AurexaRLVEnabled", enable);
        if (!enable) reset();
        return;
    }
    if (!gAgent.getRegion() || context().enablePrompt) return;
    const LLUUID session = gAgent.getSessionID();
    context().enablePrompt = true;
    LLNotificationsUtil::add("AeloRLVEnable", LLSD(), LLSD(),
        [session](const LLSD& notification, const LLSD& response)
        {
            if (session != gAgent.getSessionID() || !context().enablePrompt) return false;
            context().enablePrompt = false;
            if (LLNotificationsUtil::getSelectedOption(notification, response) == 0)
            {
                gSavedPerAccountSettings.setBOOL("AeloRLVConsent", true);
                gSavedSettings.setBOOL("AurexaRLVEnabled", true);
            }
            return false;
        });
}

bool LLFloaterAurexaRLV::postBuild() {
    getChild<LLButton>("release")->setClickedCallback([](LLUICtrl*,const LLSD&) {
        if (!AurexaRLV::release())
        {
            gSavedSettings.setBOOL("AurexaRLVEnabled", false);
            AurexaRLV::reset();
        }
    });
    getChild<LLCheckBoxCtrl>("enabled")->setCommitCallback([](LLUICtrl* control,const LLSD&) {
        AurexaRLV::requestEnabled(control->getValue().asBoolean());
    });
    auto* safeword = getChild<LLLineEditor>("safeword");
    safeword->setText(gSavedSettings.getString("AurexaRLVSafeword"));
    safeword->setVisible(gSavedSettings.getBOOL("AeloRLVSafety"));
    getChildView("safeword_label")->setVisible(gSavedSettings.getBOOL("AeloRLVSafety"));
    safeword->setCommitCallback([safeword](LLUICtrl*, const LLSD&)
    {
        std::string word = safeword->getText();
        LLStringUtil::trim(word);
        if (word.empty() || word.size() > 48 || LLStringUtil::containsNonprintable(word) ||
            (word.size() > 1 && word[0] == '/' && word[1] >= '0' && word[1] <= '9'))
        {
            safeword->setText(gSavedSettings.getString("AurexaRLVSafeword"));
            return;
        }
        gSavedSettings.setString("AurexaRLVSafeword", word);
        safeword->setText(word);
    });
    getChild<LLButton>("forget_trust")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        const LLUUID source = getChild<LLScrollListCtrl>("trust_list")->getSelectedValue().asUUID();
        if (source.isNull()) return;
        auto choices = gSavedPerAccountSettings.getLLSD("AeloRLVTrustedObjects");
        choices.erase(source.asString());
        gSavedPerAccountSettings.setLLSD("AeloRLVTrustedObjects", choices);
        AurexaRLV::forget(source);
        refreshTrustList();
    });
    getChild<LLScrollListCtrl>("trust_list")->setCommitOnSelectionChange(true);
    return true;
}
void LLFloaterAurexaRLV::refreshTrustList()
{
    const auto choices = gSavedPerAccountSettings.getLLSD("AeloRLVTrustedObjects");
    if (mTrustSnapshot == choices) return;
    mTrustSnapshot = choices;
    auto* list = getChild<LLScrollListCtrl>("trust_list");
    list->clearRows();
    for (auto it = choices.beginMap(); it != choices.endMap(); ++it)
    {
        if (!LLUUID::validate(it->first)) continue;
        LLSD row;
        row["value"] = LLUUID(it->first);
        row["columns"][0]["column"] = "object";
        row["columns"][0]["value"] = sourceLabel(it->second["name"].asString());
        row["columns"][1]["column"] = "choice";
        row["columns"][1]["value"] = it->second["allow"].asBoolean() ? "Allowed" : "Blocked";
        list->addElement(row);
    }
}

void LLFloaterAurexaRLV::draw() {
    const bool on=AurexaRLV::enabled();
    getChild<LLCheckBoxCtrl>("enabled")->setValue(on);
    std::string info=on?"ON — owned-object commands can apply the restrictions below.":"OFF — RLV commands have no effect.";
    info+="\n"+context().result;
    auto* status=getChild<LLTextBox>("status");if(status->getText()!=info) status->setText(info);
    std::string rows;
    for(const auto& [source,list]:context().rules.rules) {
        const auto name = context().names.find(source);
        rows += name == context().names.end() ? "Owned object" : name->second;
        rows += "\n";
        for(const auto& rule:list) rows += "  " + rule + "\n";
        rows += "\n";
    }
    if(rows.empty()) rows="No active restrictions.";
    auto* text=getChild<LLTextEditor>("restrictions");if(text->getText()!=rows) text->setText(rows);
    refreshTrustList();
    getChild<LLButton>("forget_trust")->setEnabled(getChild<LLScrollListCtrl>("trust_list")->getFirstSelected() != nullptr);
    LLFloater::draw();
}
