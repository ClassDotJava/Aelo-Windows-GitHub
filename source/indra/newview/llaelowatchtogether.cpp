/** In-window Watch Together. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaelowatchtogether.h"
#include "llaeloclosekey.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llagent.h"
#include "llbutton.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llfloaterreg.h"
#include "llmediactrl.h"
#include "lltextbox.h"
#include "llui.h"
#include "rpwatchtogether.h"
#include <array>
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
// The window's own buttons, in the order they stand, with what each one says.
const std::array<std::pair<const char*, const char*>, 5> windowKeys{{
    {"watch_mini", "Mini"}, {"watch_expand", "Expand"}, {"watch_dock", "Dock"},
    {"watch_fullscreen", "Fullscreen"}, {"watch_exit_mode", "Exit \xC2\xB7 Esc"}}};

// Every button's place: right-aligned in the bar, the close button last.
void place(LLFloater& window, bool quiet)
{
    const S32 W = window.getRect().getWidth(), H = window.getRect().getHeight();
    const auto put = [](LLView* view, const LLRect& box) { if (view->getRect() != box) view->setShape(box); };
    S32 right = W - 14;
    if (AeloCloseKey::place(&window, LLRect(right - 28, H - 10, right, H - 38))) right -= 36;
    for (auto it = windowKeys.rbegin(); it != windowKeys.rend(); ++it)
    {
        auto* button = window.getChild<LLButton>(it->first);
        if (!button->getVisible()) continue;
        const S32 w = AeloRPDraw::textWidth(it->second, false) + 26;
        put(button, LLRect(right - w, H - 8, right, H - 40));
        right -= w + 6;
    }
    const S32 w = AeloRPDraw::textWidth("Connecting\xE2\x80\xA6", true) + 28;
    put(window.getChild<LLButton>("watch_connect"), LLRect(right - w, H - 8, right, H - 40));
    // The status line takes its row only while it has something to say; otherwise the room has it.
    window.getChild<LLView>("watch_status")->setVisible(!quiet);
    put(window.getChild<LLView>("watch_browser"), LLRect(8, H - (quiet ? 52 : 76), W - 8, 8));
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
            self->status(""); // the room page says the rest; the line returns when there is something to say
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
    // Dock and Fullscreen need the page bridge; Exit shows only while a mode is on.
    const bool modern = gSavedSettings.getBOOL("RPWatchTogetherV2Enabled");
    const bool floating = !mWatch || mWatch->floating();
    getChild<LLButton>("watch_dock")->setVisible(modern && floating);
    getChild<LLButton>("watch_fullscreen")->setVisible(modern && floating);
    getChild<LLButton>("watch_mini")->setVisible(floating);
    getChild<LLButton>("watch_exit_mode")->setVisible(modern && !floating);
    if (mWatch) mWatch->tick();
    if (isMinimized()) { LLFloater::draw(); return; }
    place(*this, getChild<LLTextBox>("watch_status")->getText().empty());
    AeloRPDraw::window(this, 14.f);
    LLFloater::draw();

    // The bar: a play mark and the name on the left, the window's buttons on the right.
    const auto c = AeloRPDraw::colors();
    const S32 H = getRect().getHeight();
    const LLRect mark(14, H - 11, 40, H - 37);
    AeloRPDraw::rounded(mark, 9.f, c.accent, c.accent);
    AeloRPDraw::icon("path:9.5,7 17,12 9.5,17 9.5,7", LLRect(mark.mLeft + 4, mark.mTop - 4, mark.mRight - 4, mark.mBottom + 4), c.on, 2.2f);
    if (const S32 room = getChild<LLButton>("watch_connect")->getRect().mLeft - 60; room > 80)
        AeloRPDraw::text("Watch Together", 50, H - 24, c.text, true, room, 0, false);
    auto* connectKey = getChild<LLButton>("watch_connect");
    // Loud only while there is something to do: once the room page is up it steps back to Reconnect.
    if (!connectKey->getEnabled()) AeloRPDraw::outlined(this, connectKey, "Connecting\xE2\x80\xA6");
    else if (mWatch && mWatch->ready()) AeloRPDraw::outlined(this, connectKey, "Reconnect");
    else AeloRPDraw::primary(this, connectKey, "Connect");
    for (const auto& [name, label] : windowKeys)
        if (auto* button = getChild<LLButton>(name); button->getVisible()) AeloRPDraw::outlined(this, button, label);
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AeloRPDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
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
