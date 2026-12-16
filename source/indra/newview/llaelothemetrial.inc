// SPDX-License-Identifier: LGPL-2.1-only
// Included in llaurexatheme.cpp. A lease only selects the temporary renderer.
// The shop entitlement and the resident's saved selection are separate.
namespace
{
namespace Trial
{
using Clock = std::chrono::steady_clock;
using Wall = std::chrono::system_clock;
constexpr S32 durationLimit = 300;
constexpr S32 requestTimeout = 35;

struct Lease
{
    std::string style, name, item, base, credential;
    LLUUID avatar, session;
    Clock::time_point started;
    Wall::time_point wallStarted;
    S32 seconds = 0;

    bool current() const
    {
        return !style.empty() && !LLApp::isExiting() && LLStartUp::getStartupState() == STATE_STARTED &&
               avatar.notNull() && avatar == gAgent.getID() && session.notNull() && session == gAgent.getSessionID() &&
               base == AurexaShopAPI::endpoint() && gSavedSettings.getBOOL("AurexaShopWebEnabled") &&
               AurexaShopAccount::linked() && credential == AurexaShopAccount::token();
    }

    // The deadline starts before the request. A slow response, backgrounded
    // viewer, system sleep or setting the clock back cannot add preview time.
    F64 age() const
    {
        using Seconds = std::chrono::duration<F64>;
        return llmax(Seconds(Clock::now() - started).count(), Seconds(Wall::now() - wallStarted).count());
    }
};

Lease lease;
U64 revision = 0;
LLHandle<LLPanel> strip;

void alert(const std::string& text)
{
    LLSD args;
    args["MESSAGE"] = text;
    LLNotificationsUtil::add("GenericAlertOK", args);
}

// Kept outside the gallery so the resident can close Studio and try the HUD.
class Countdown final : public LLPanel
{
public:
    explicit Countdown(const LLPanel::Params& params) : LLPanel(params)
    {
        mPurchase = button("Buy", "Review the shop price before purchasing", [] {
            if (!lease.current() || lease.age() >= lease.seconds) return;
            const auto style = lease.style;
            const auto item = lease.item;
            if (AurexaShopAccount::owns(item))
            {
                if (AurexaShop::ownsTheme(style)) AurexaShop::applyTheme(style);
                else AurexaShopAccount::refresh();
            }
            else AurexaShopAccount::buy(item);
        });
        mEnd = button("End", "End this preview and restore your theme", [] { AurexaTheme::endPaidTrial(); });
        setToolTip(std::string("Drag to move. Your previous theme returns when the preview ends."));
    }

    void place(bool initial)
    {
        if (!getParent()) return;
        const auto bounds = getParent()->getLocalRect();
        const S32 w = llmin(348, llmax(1, bounds.getWidth() - 8)), h = 42;
        const auto& rect = getRect();
        const S32 x = initial ? (bounds.getWidth()-w)/2 : rect.mLeft;
        const S32 y = initial ? bounds.mTop - llmin(114, bounds.getHeight()/5) - h : rect.mBottom;
        const bool resize = initial || rect.getWidth() != w;
        moveInside(x, y, w, h);
        if (!resize) return;
        mPurchase->setShape(LLRect(w-143, 36, w-72, 6));
        mEnd->setShape(LLRect(w-66, 36, w-6, 6));
    }

    void sync()
    {
        const bool owned = AurexaShopAccount::owns(lease.item);
        if (owned != mOwned)
        {
            mOwned = owned;
            mPurchase->setLabel(LLStringExplicit(owned ? "Apply" : "Buy"));
            mPurchase->setToolTip(std::string(owned ? "Use your purchased theme" : "Review the shop price before purchasing"));
        }
        mPurchase->setEnabled(lease.seconds > 0);
    }

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        if (x >= getRect().getWidth()-145) return LLPanel::handleMouseDown(x, y, mask);
        mOriginX = x;
        mOriginY = y;
        gFocusMgr.setMouseCapture(this);
        return true;
    }
    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (gFocusMgr.getMouseCapture() != this) return LLPanel::handleHover(x, y, mask);
        const auto& r = getRect();
        moveInside(r.mLeft + x - mOriginX, r.mBottom + y - mOriginY, r.getWidth(), r.getHeight());
        return true;
    }
    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (gFocusMgr.getMouseCapture() != this) return LLPanel::handleMouseUp(x, y, mask);
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    void draw() override
    {
        if (lease.style.empty()) return;
        const auto box = getLocalRect();
        const S32 w = box.getWidth(), span = llmax(1, w-171);
        const S32 left = S32(std::ceil(llmax(0., F64(lease.seconds) - lease.age())));
        const LLColor4 ink(.96f,.97f,1.f,1.f), fill(.075f,.082f,.114f,.98f);
        const LLColor4 accent = left <= 30 && lease.seconds ? LLColor4(1.f,.73f,.42f,1.f) : LLColor4(.53f,.89f,.82f,1.f);
        AurexaProfileDraw::rounded(box, 13.f, fill, fill);
        const auto time = lease.seconds ? llformat("%d:%02d", left/60, left%60) : std::string("…");
        const auto* font = LLFontGL::getFontSansSerifBold();
        font->renderUTF8(lease.seconds ? "Trial · " + lease.name : "Checking trial", 0, 12.f, 23.f, ink,
            LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX,
            llmax(1, span-44), nullptr, true);
        font->renderUTF8(time, 0, F32(12+span), 23.f, accent, LLFontGL::RIGHT, LLFontGL::VCENTER,
            LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, 42, nullptr, false);
        gl_rect_2d(12, 8, 12+span, 6, ink%.18f);
        if (left) gl_rect_2d(12, 8, 12+llmax(1, span*left/durationLimit), 6, accent);
        LLPanel::draw();
    }

private:
    LLButton* mPurchase = nullptr;
    LLButton* mEnd = nullptr;
    S32 mOriginX = 0, mOriginY = 0;
    bool mOwned = false;

    void moveInside(S32 x, S32 y, S32 w, S32 h)
    {
        const auto area = getParent()->getLocalRect();
        x = llclamp(x, 0, llmax(0, area.getWidth()-w));
        y = llclamp(y, 0, llmax(0, area.getHeight()-h));
        const LLRect rect(x, y+h, x+w, y);
        if (getRect()!=rect) setShape(rect);
    }
    LLButton* button(const char* title, const char* hint, std::function<void()> callback)
    {
        LLButton::Params p;
        p.name(title);
        p.label(title);
        p.tool_tip(hint);
        p.hover_hand_cursor(true);
        auto* control = LLUICtrlFactory::create<LLButton>(p);
        control->setClickedCallback([callback](LLUICtrl*, const LLSD&) { callback(); });
        addChild(control);
        return control;
    }
};

void showStrip(bool initial)
{
    auto* root = gViewerWindow ? gViewerWindow->getRootView() : nullptr;
    if (!root) return;
    auto* panel = static_cast<Countdown*>(strip.get());
    if (!panel)
    {
        LLPanel::Params p;
        p.name("Aelo theme trial");
        p.mouse_opaque(true);
        panel = new Countdown(p);
        root->addChild(panel);
        strip = panel->getHandle();
        initial = true;
    }
    panel->place(initial);
    panel->sync();
    panel->setVisible(!LLModalDialog::activeCount() && gAgent.getTeleportState() == LLAgent::TELEPORT_NONE);
}

void start(const AeloNativePremium::Theme& theme)
{
    const auto base = AurexaShopAPI::endpoint();
    if (!AurexaTheme::trustedShop(base) || !gSavedSettings.getBOOL("AurexaShopWebEnabled"))
        return alert("Trials are available through the official Aelo shop.");
    if (!AurexaShopAccount::linked())
    {
        LLFloaterReg::showInstance("aurexa_shop_connect");
        return;
    }
    if (LLStartUp::getStartupState() != STATE_STARTED || !gAgent.getRegion() || gAgent.getSessionID().isNull())
        return alert("Finish signing in before trying a theme.");

    lease.style = theme.id;
    lease.name = theme.name;
    lease.item = theme.purchase;
    lease.base = base;
    lease.avatar = gAgent.getID();
    lease.session = gAgent.getSessionID();
    lease.credential = AurexaShopAccount::token();
    lease.started = Clock::now();
    lease.wallStarted = Wall::now();
    const U64 request = ++revision;
    showStrip(true);
    LLSD body;
    body["item"] = lease.item;
    AurexaShopAPI::request(base, "/v1/me/theme-trial", lease.credential, body, [request](const LLSD& result) {
        if (request != revision) return;
        if (!lease.current() || lease.age() >= requestTimeout || !AurexaGlass::previewTheme.empty())
        {
            AurexaTheme::endPaidTrial();
            return;
        }
        const S32 time = result["remaining_seconds"].asInteger();
        if (result["http_status"].asInteger() != 200 || result.has("error") ||
            !result["avatar"].isString() || result["avatar"].asString()!=lease.avatar.asString() ||
            !result["item"].isString() || result["item"].asString()!=lease.item ||
            !result["remaining_seconds"].isInteger() || time<=0 || time>durationLimit ||
            !result["expires_at"].isInteger() || !result["server_time"].isInteger() ||
            result["server_time"].asInteger()<=0 ||
            S64(result["expires_at"].asInteger())-result["server_time"].asInteger()!=time || lease.age()>=time)
        {
            const auto code = result["error_code"].asString();
            auto why = result["error"].asString();
            if (code=="already_owned")
            {
                AurexaShopAccount::refresh();
                why = "You already own this theme. Refreshing your purchases so you can apply it.";
            }
            else if (code=="item_unavailable") why = "This theme is unavailable for preview.";
            else if (code!="trial_cooldown" || why.empty() || why.size()>180)
                why = result["http_status"].asInteger()==401 ? "Reconnect your shop account to try a theme." :
                    "Could not verify this theme trial. Check your connection and try again.";
            AurexaTheme::endPaidTrial();
            return alert(why);
        }
        lease.seconds = time;
        AurexaGlass::previewTheme = lease.style;
        AeloHudPack::preview("");
        AurexaTheme::apply();
        showStrip(false);
    });
}
}
}

bool AurexaTheme::trustedShop(const std::string& base)
{
    return base=="https://shop.aeloviewer.com" || base=="https://decoration-shop-production-94e1.up.railway.app";
}

void AurexaTheme::endPaidTrial(bool quitting)
{
    using namespace Trial;
    if (lease.style.empty()) return;
    ++revision;
    const bool restore = lease.seconds>0 && AurexaGlass::previewTheme==lease.style;
    lease = {};
    if (auto* panel = strip.get())
    {
        gFocusMgr.releaseFocusIfNeeded(panel);
        panel->setVisible(false);
    }
    if (!restore) return;
    AurexaGlass::previewTheme.clear();
    if (quitting || LLApp::isExiting()) return;
    AeloHudPack::endPreview();
    apply();
}

void AurexaTheme::tickPaidTrial()
{
    using namespace Trial;
    if (lease.style.empty())
    {
        // Ordinary previews of owned styles also lose access on unlink or
        // revocation, even if Studio is hidden. Leave the login carousel alone.
        auto& preview = AurexaGlass::previewTheme;
        if (!preview.empty() && !LLApp::isExiting() && LLStartUp::getStartupState()==STATE_STARTED &&
            AeloNativePremium::find(preview) && !AurexaShop::ownsTheme(preview))
        {
            preview.clear();
            AeloHudPack::endPreview();
            apply();
        }
        return;
    }
    if (!lease.current() || (lease.seconds && AurexaGlass::previewTheme!=lease.style))
    {
        endPaidTrial();
        return;
    }
    if (lease.age() >= (lease.seconds ? lease.seconds : requestTimeout))
    {
        const bool timedOut = !lease.seconds;
        endPaidTrial();
        if (timedOut) alert("The shop took too long to verify your preview. Please try again.");
        return;
    }
    showStrip(false);
}
