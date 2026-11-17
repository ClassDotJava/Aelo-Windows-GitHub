/** In-window Watch Together. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelowatchtogether.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llagent.h"
#include "llbutton.h"
#include "llfloaterreg.h"
#include "llmediactrl.h"
#include "lltextbox.h"
#include "llui.h"
#include "rpwatchtogether.h"
#include "llviewercontrol.h"

namespace
{
bool validOrigin(const std::string& origin)
{
    if (origin.size() < 9 || origin.size() > 253 || origin.substr(0, 8) != "https://") return false;
    const auto host = origin.substr(8);
    return host.find('.') != std::string::npos && host.front() != '.' && host.back() != '.' &&
        host.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789.-") == std::string::npos;
}
bool validHandoff(const std::string& code)
{
    return code.size() >= 40 && code.size() <= 100 &&
        code.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789-_") == std::string::npos;
}
}

LLFloaterAeloWatchTogether::LLFloaterAeloWatchTogether(const LLSD& key) : LLFloater(key) {}
LLFloaterAeloWatchTogether::~LLFloaterAeloWatchTogether() = default;

bool LLFloaterAeloWatchTogether::postBuild()
{
    auto* browser = getChild<LLMediaCtrl>("watch_browser");
    browser->setTrustedContent(false);
    browser->setFrequentUpdates(true);
    mWatch = std::make_unique<RPWatchTogether>(this, browser);
    getChild<LLButton>("watch_connect")->setCommitCallback([this](LLUICtrl*, const LLSD&) { connect(); });
    getChild<LLButton>("watch_mini")->setCommitCallback([this](LLUICtrl*, const LLSD&) { if (mWatch && gSavedSettings.getBOOL("RPWatchTogetherV2Enabled")) mWatch->mode("Mini"); else reshape(560, 660); });
    getChild<LLButton>("watch_expand")->setCommitCallback([this](LLUICtrl*, const LLSD&) {
        if (mWatch) mWatch->mode("Floating");
        auto* root = getRootView();
        reshape(llmax(520, llmin(1280, root->getRect().getWidth() - 24)),
                llmax(540, llmin(920, root->getRect().getHeight() - 48)));
        center();
    });
    getChild<LLButton>("watch_dock")->setCommitCallback([this](LLUICtrl*, const LLSD&) { if (mWatch) mWatch->mode("Docked"); });
    getChild<LLButton>("watch_fullscreen")->setCommitCallback([this](LLUICtrl*, const LLSD&) { if (mWatch) mWatch->mode("Fullscreen"); });
    getChild<LLButton>("watch_exit_mode")->setCommitCallback([this](LLUICtrl*, const LLSD&) { if (mWatch) mWatch->mode("Floating"); });
    return true;
}

void LLFloaterAeloWatchTogether::showParty()
{
    if(mWatch) mWatch->focusParty();
}

void LLFloaterAeloWatchTogether::joinActivity(const LLUUID& host)
{
    mJoinHost = host;
    if (!getVisible()) LLFloaterReg::showInstance("aelo_watch_together");
    else
    {
        setFocus(true);
        connect();
    }
}

void LLFloaterAeloWatchTogether::status(const std::string& message)
{
    getChild<LLTextBox>("watch_status")->setText(message);
}

void LLFloaterAeloWatchTogether::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    if (mAgent != gAgentID)
    {
        ++mGeneration; mBusy = false; mAwaitingAccount = false; mAgent = gAgentID;
        getChild<LLMediaCtrl>("watch_browser")->unloadMediaSource();
    }
    connect();
}

void LLFloaterAeloWatchTogether::connect()
{
    if (mBusy) return;
    if (gAgentID.isNull()) { status("Log into Second Life to watch together."); return; }
    if (!AurexaShopAccount::linked())
    {
        mAwaitingAccount = true;
        AurexaShopAccount::connect();
        status("Link your avatar using the account prompt. Watch Together will connect when linking finishes.");
        return;
    }
    mAwaitingAccount = false; mBusy = true;
    const auto generation = ++mGeneration;
    const auto agent = gAgentID;
    const auto base = AurexaShopAPI::endpoint();
    const auto token = AurexaShopAccount::token();
    getChild<LLButton>("watch_connect")->setEnabled(false);
    status("Connecting your verified avatar…");
    const auto handle = getHandle();
    AurexaShopAPI::request(base, "/v1/watch/handoff", token, LLSD::emptyMap(),
        [handle, generation, agent, base](LLSD response) {
            auto* self = dynamic_cast<LLFloaterAeloWatchTogether*>(handle.get());
            if (!self || self->mGeneration != generation || agent != gAgentID || base != AurexaShopAPI::endpoint()) return;
            self->mBusy = false;
            self->getChild<LLButton>("watch_connect")->setEnabled(true);
            if (response.has("error")) { self->status(response["error"].asString()); return; }
            const auto origin = response["origin"].asString();
            const auto code = response["handoff"].asString();
            if (!validOrigin(origin) || !validHandoff(code) || response["avatar"].asString() != agent.asString())
            {
                self->status("The Watch Together connection could not be verified. Please reconnect."); return;
            }
            // A one-use fragment handoff never exposes the shop bearer to page scripts,
            // URL queries, referrers, video providers, or other room participants.
            if (self->mWatch) self->mWatch->open(origin);
            auto destination = origin + "/#handoff=" + code;
            if (self->mJoinHost.notNull())
            {
                destination = origin + "/?entry=" + LLUUID::generateNewID().asString() + "#handoff=" + code +
                    "&join=" + self->mJoinHost.asString();
            }
            self->mJoinHost.setNull();
            self->getChild<LLMediaCtrl>("watch_browser")->navigateTo(destination);
            self->status("Connected · create a private room or paste an invitation below.");
        });
}

void LLFloaterAeloWatchTogether::draw()
{
    if (mAgent != gAgentID)
    {
        ++mGeneration; mBusy = false; mAwaitingAccount = false; mAgent = gAgentID;
        if (mWatch) mWatch->close();
        getChild<LLMediaCtrl>("watch_browser")->unloadMediaSource();
        getChild<LLButton>("watch_connect")->setEnabled(true);
        status("Avatar changed. Choose Connect to continue.");
    }
    if (mAwaitingAccount && AurexaShopAccount::linked()) connect();
    const bool modern = gSavedSettings.getBOOL("RPWatchTogetherV2Enabled");
    for (const auto* name : {"watch_dock", "watch_fullscreen", "watch_exit_mode"}) getChild<LLButton>(name)->setVisible(modern);
    if (mWatch) mWatch->tick();
    LLFloater::draw();
}

void LLFloaterAeloWatchTogether::onClose(bool app_quitting)
{
    ++mGeneration; mBusy = false; mAwaitingAccount = false;
    mJoinHost.setNull();
    if (mWatch) mWatch->close();
    getChild<LLButton>("watch_connect")->setEnabled(true);
    getChild<LLMediaCtrl>("watch_browser")->unloadMediaSource();
    LLFloater::onClose(app_quitting);
}

bool LLFloaterAeloWatchTogether::handleKeyHere(KEY key, MASK mask)
{
    if (key == KEY_ESCAPE && mask == MASK_NONE && mWatch && mWatch->escape()) return true;
    return LLFloater::handleKeyHere(key, mask);
}
