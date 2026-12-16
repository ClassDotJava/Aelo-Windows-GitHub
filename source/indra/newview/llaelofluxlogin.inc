// SPDX-License-Identifier: LGPL-2.1-only
// Flux shares the native login panel's account chooser and sign-in actions.
// All coordinates, including the stock editors, use the viewer's UI scale.
namespace AeloFlux
{
const auto coal=tint(0x111319), white=tint(0xf5f7ff), gray=tint(0xa9afbf),
    stroke=tint(0x454958), well=tint(0x1d2029), lightWell=tint(0x272b37),
    focus=tint(0x9daaff), blue=tint(0x5361e7), printInk=tint(0x141c30);

inline LLRect boxAt(S32 x,S32 y,S32 w,S32 h)
{
    return LLRect(x-w/2,y+h/2,x-w/2+w,y+h/2-h);
}
inline void line(S32 startX,S32 startY,S32 endX,S32 endY,F32 weight,const LLColor4& color)
{
    const F32 x=F32(startX),y=F32(startY),x2=F32(endX),y2=F32(endY);
    const F32 dx=x2-x,dy=y2-y,inverse=weight*.5f/llmax(.001f,std::sqrt(dx*dx+dy*dy));
    const F32 a=-dy*inverse,b=dx*inverse;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(color.mV);
    gGL.vertex2f(x+a,y+b);gGL.vertex2f(x-a,y-b);
    gGL.vertex2f(x2+a,y2+b);gGL.vertex2f(x2-a,y2-b);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}
inline void arrow(S32 x,S32 y,int dir,const LLColor4& color)
{
    line(x-8*dir,y,x+8*dir,y,1.8f,color);
    for(int side:{-1,1})line(x+2*dir,y+6*side,x+8*dir,y,1.8f,color);
}
inline void chevron(S32 x,S32 y,bool up,const LLColor4& color)
{
    for(int side:{-1,1})line(x+side*5,y+(up?-2:2),x,y+(up?3:-3),1.6f,color);
}

inline bool canAnimate()
{
    return !AeloLobby::still() && gSavedSettings.getBOOL("AurexaLoginAnimate") &&
        !gSavedSettings.getBOOL("AurexaLoginLowPower");
}
}

bool AeloLoginHome::fluxActive() const
{
    return (mScreen==Screen::Accounts || mScreen==Screen::SignIn || mScreen==Screen::Room)
        && gSavedSettings.getBOOL("AeloLoginFlux") && !LLPanelLogin::aeloNewsOpen();
}

bool AeloLoginHome::fluxForm() const
{
    return mScreen==Screen::SignIn && fluxActive();
}

void AeloLoginHome::drawFluxBase()
{
    const S32 w=getRect().getWidth(),h=getRect().getHeight();
    const auto plan=AeloFlux::layout(w,h);
    gl_rect_2d(getLocalRect(),AeloFlux::coal);
    const bool over=plan.split>0 && mMouseX>=0 && mMouseY>=0 && mMouseX<plan.split;
    const bool moving = AeloFlux::canAnimate() && !gSavedSettings.getBOOL("AeloFluxPaused") &&
                        gFocusMgr.getAppHasFocus();
    mFluxPicture = mFluxAnimated = false;
    mFlux.tick(secondsNow(),llclamp(gSavedSettings.getS32("AeloFluxScene"),0,2),moving,
        over?F32(mMouseX)/plan.split-.5f:0.f,over?.5f-F32(mMouseY)/llmax(1,h):0.f,mOverEnter);
    if(plan.split)
    {
        LLLocalClipRect clip(LLRect(0,h,plan.split,0));
        if (gSavedSettings.getBOOL("AeloFluxCustom"))
        {
            using Kind = AurexaLoginBackground::Artwork;
            const auto kind = AurexaLoginBackground::drawFlux(plan.split, h, moving);
            mFluxAnimated = kind == Kind::Animated;
            mFluxPicture = mFluxAnimated || kind == Kind::Photo;
            if (kind == Kind::Unavailable)
            {
                gSavedSettings.setBOOL("AeloFluxCustom", false);
                mNotice = "Couldn’t load the picture. Choose another in Background.";
                mNoticeUntil = secondsNow() + 5.;
            }
        }
        if (mFluxPicture)
        {
            // Protect the controls on white or very bright frames without
            // tinting the entire photo. Dim is a separate user choice.
            const S32 depth = llmin(h / 2, 204);
            const auto shade = fade(AeloFlux::coal, .86f), clear = fade(AeloFlux::coal, 0.f);
            Draw::rounded(LLRect(0, h, plan.split, h - depth), 0.f, shade, clear);
            Draw::rounded(LLRect(0, depth, plan.split, 0), 0.f, clear, shade);
        }
        else AeloFlux::sculpture(plan.split,h,mFlux);
    }
}

void AeloLoginHome::popup(Menu menu,const LLRect& anchor)
{
    mPopup=menu;
    // A row can open a submenu after the previous click map is cleared.
    if (menu != Menu::None) mAnchor = anchor;
    mPopupAt=secondsNow();
    mPendingRemove.clear();
    mCursor=-1;
    if(menu!=Menu::None)
    {
        if (mScreen == Screen::Room && mNook != Nook::Home) go(Nook::Home);
        mRegionOpen=false;
        if(mRegion)mRegion->setVisible(false);
        gFocusMgr.setKeyboardFocus(this);
        if(menu==Menu::Accounts)
        {
            auto it=std::find_if(mAccounts.begin(),mAccounts.end(),[this](const Account& a){return a.key==mFeatured;});
            mFirstAccount=S32(it-mAccounts.begin());
        }
    }
    else if (mScreen == Screen::SignIn) LLPanelLogin::giveFocus();
    mHits.clear();
}

void AeloLoginHome::pickLayout(S32 which)
{
    const bool editing=mScreen==Screen::SignIn;
    gSavedSettings.setBOOL("AeloLoginFlux",which==0);
    gSavedSettings.setBOOL("AeloLobbyRoom",which==1);
    mNook=Nook::Home;
    mFocusAt=-1;
    mNotice.clear();
    mRegionOpen=false;
    if (mScreen == Screen::Themes) show(mReturnScreen);
    else if(!editing)show(Screen::Accounts);
    else
    {
        // Selecting another look must not reselect a saved credential.
        mScreenAt=secondsNow();
    }
}

void AeloLoginHome::drawStyle(const LLRect& box)
{
    using namespace AeloFlux;
    const S32 x=box.mLeft+19,y=box.getCenterY();
    const bool active=mPopup==Menu::Layout || hovered(box);
    const auto foreground=active?white:hex(0xdde0e9);
    panel(box,12.f,fluxActive()?(active?lightWell:coal):fade(hex(0x10131b),.95f),
          fade(white,active?.34f:fluxActive()?0.f:.15f));
    ring(boxAt(x,y,17,14),3.f,1.5f,foreground);
    line(x+2,y-6,x+2,y+6,1.5f,foreground);
    text(smallFont(true),"Login style",x+15,y,foreground,LLFontGL::LEFT,box.getWidth()-63);
    if (box.getWidth() >= 252)
    {
        const auto label = gSavedSettings.getBOOL("AeloLoginFlux") ? "Flux" : AeloLobby::on() ? "The Lobby" : "Account cards";
        text(smallFont(), label, box.mRight - 32, y, gray, LLFontGL::RIGHT, box.getWidth() - 162);
    }
    chevron(box.mRight-15,y,mPopup==Menu::Layout,foreground);
    hit(box,[this,box]{popup(Menu::Layout,box);});
}

void AeloLoginHome::fluxEnter()
{
    if(mRegionOpen && mRegion)
    {
        auto region=mRegion->getText();
        LLStringUtil::trim(region);
        if(region.empty())
        {
            mRegion->setFocus(true);
            mNotice="Type a region name or choose a location.";
            mNoticeUntil=secondsNow()+3.;
            return;
        }
        LLPanelLogin::aeloSetStart(region);
        mRegionOpen=false;
        mRegion->setVisible(false);
    }
    logIn(mFeatured);
}

// Both layouts use the same credential selection, live location editor,
// keyboard navigation and confirmation before removing a saved account.
void AeloLoginHome::drawAccountPanel(const LLRect& area, F32 alpha, bool flux)
{
    using namespace AeloFlux;
    const auto it = std::find_if(mAccounts.begin(), mAccounts.end(),
        [this](const Account& account) { return account.key == mFeatured; });
    if (it == mAccounts.end()) return;

    const S32 cx = area.getCenterX(), w = area.getWidth(), left = area.mLeft, right = area.mRight;
    const F32 u = llclamp(F32(area.getHeight()) / 418.f, .48f, 1.f);
    const auto y = [&](S32 offset) { return area.getCenterY() + ll_round(u * (209 - offset)); };
    const bool compact = u < .77f;
    const bool shortPanel = u < .64f;
    const S32 mark = ll_round(u * 64.f);
    const auto copy = fade(white, alpha);
    const auto secondary = fade(hex(0xc5c8d1), alpha);
    const auto spot = fade(flux ? focus : hex(0xff8654), alpha);
    const auto hint = it->seen > 0. && w > 310 ? "Welcome back, " + firstName(it->name) : std::string("Welcome back");
    text(shortPanel ? headFont() : compact ? titleFont() : displayFont(), "aelo", left, y(shortPanel ? 28 : 18), copy);
    if (!shortPanel)
        text(compact ? smallFont() : bodyFont(), hint, left, y(55), secondary, LLFontGL::LEFT, w - mark - 16);
    folio(boxAt(right - mark / 2, y(34), mark, mark), copy, spot);

    const auto who = boxAt(cx, y(140), w, ll_round(74 * u));
    const bool selecting = mPopup == Menu::Accounts;
    const auto count = llformat("%d / %d", S32(it - mAccounts.begin()) + 1, S32(mAccounts.size()));
    text(smallFont(true), "Saved account", left, y(84), copy, LLFontGL::LEFT, w - 70);
    text(smallFont(), count, right, y(84), secondary, LLFontGL::RIGHT);
    panel(who, 10.f, fade(hovered(who) ? lightWell : well, alpha), selecting ? spot : fade(stroke, alpha));
    const S32 mid = who.getCenterY(), tx = left + 16, span = w - 60;
    text(bodyFont(true), it->name, tx, mid + (shortPanel ? 0 : compact ? 8 : 11), copy, LLFontGL::LEFT, span);
    const auto details = it->user == it->name ?
        (it->password ? "Password saved" : "Password required") : it->user;
    if (!shortPanel) text(smallFont(), details, tx, mid - (compact ? 8 : 11), secondary, LLFontGL::LEFT, span);
    chevron(right - 22, mid, selecting, secondary);
    hit(who, [this, who] { popup(Menu::Accounts, who); });

    text(smallFont(true), "Start at", left, y(shortPanel ? 200 : 209), copy);
    if (!compact && w > 284)
        text(smallFont(), lastOn(it->seen), right, y(209), secondary, LLFontGL::RIGHT, w - 84);
    const auto start = boxAt(cx, y(255), w, llmax(32, ll_round(54 * u)));
    const bool choosing = mPopup == Menu::Start;
    panel(start, 10.f, fade(hovered(start) ? lightWell : well, alpha), choosing || mRegionOpen ? spot : fade(stroke, alpha));
    AeloIconDraw::draw(AeloIcons::Icon::Pin, boxAt(left + 23, y(255), 19, 19), secondary, false, false);
    chevron(right - 22, y(255), choosing, secondary);
    if (mRegion) mRegion->setVisible(mRegionOpen);
    if (mRegionOpen && mRegion)
    {
        const LLRect editor(left + 36, start.mTop - 2, right - 42, start.mBottom + 2);
        if (mRegion->getRect() != editor) mRegion->setShape(editor);
    }
    else
    {
        const auto where = LLPanelLogin::aeloStart();
        const auto last = it->region.empty() ? std::string("Last location") : "Last location  /  " + it->region;
        text(bodyFont(), where == "last" ? last : where == "home" ? "Home" : where,
             left + 44, y(255), copy, LLFontGL::LEFT, w - 88);
    }
    hit(start, [this, start] { popup(Menu::Start, start); });

    const auto enter = boxAt(cx, y(335), w, llmax(32, ll_round(56 * u)));
    mOverEnter = mPopup == Menu::None && hovered(enter);
    const F32 hot = flux ? mFlux.hover : (mOverEnter ? 1.f : 0.f);
    const auto fill = fade(flux ? lerp(blue, hex(0x6977f3), hot) : lerp(hex(0xf5f1e9), hex(0xffb189), hot), alpha);
    const auto prompt = fade(flux ? white : coal, alpha);
    const std::string action = it->password ? "Enter world" : "Enter password";
    Draw::rounded(enter, 10.f, fill, fill);
    text(bodyFont(true), action, cx - 14, y(335), prompt, LLFontGL::HCENTER, w - 50);
    arrow(cx + width(bodyFont(true), action) / 2 + 9 + ll_round(4.f * hot), y(335), 1, prompt);
    hit(enter, [this] { fluxEnter(); });

    const S32 row = y(396), rise = ll_round(21 * u);
    const LLRect add(left, row + rise, cx, row - rise), remove(cx + 1, row + rise, right, row - rise);
    const auto addInk = hovered(add) ? copy : secondary;
    line(left, row, left + 12, row, 1.5f, addInk);
    line(left + 6, row - 6, left + 6, row + 6, 1.5f, addInk);
    text(smallFont(true), "Add account", left + 21, row, addInk, LLFontGL::LEFT, add.getWidth() - 21);
    hit(add, [this] { addAccount(); });
    const bool asking = mPendingRemove == it->key && secondsNow() < mRemoveUntil;
    text(smallFont(), asking ? "Confirm removal" : "Remove", right, row,
         asking ? fade(hex(0xff9787), alpha) : hovered(remove) ? copy : secondary, LLFontGL::RIGHT, remove.getWidth());
    hit(remove, [this, key = it->key, asking]
    {
        if (asking && key == mFeatured && secondsNow() < mRemoveUntil) { forget(key); return; }
        mPendingRemove = key;
        mRemoveUntil = secondsNow() + 4.;
    });
}

void AeloLoginHome::drawFlux(F32 alpha)
{
    using namespace AeloFlux;
    using Icon = AeloIcons::Icon;
    const S32 w = getRect().getWidth(), h = getRect().getHeight();
    const auto plan = AeloFlux::layout(w, h);
    const S32 y = h - plan.bar / 2;
    const bool saved = fluxForm() && !mAccounts.empty();
    if (saved)
    {
        const S32 room = w - plan.split;
        const S32 backWidth = llclamp(room - 246, 40, 162);
        const auto back = boxAt(plan.split + 10 + backWidth / 2, y, backWidth, 40);
        const auto color = hovered(back) ? white : gray;
        arrow(back.mLeft + 20, y, -1, color);
        if (backWidth >= 84)
            text(smallFont(true), backWidth < 162 ? "Back" : "Saved accounts", back.mLeft + 38, y, color, LLFontGL::LEFT, backWidth - 38);
        hit(back, [this] { show(Screen::Accounts); });
    }
    else if (!plan.split)
        text(headFont(), "aelo", 24, y, white);

    drawStyle(boxAt(w - 156, y, 144, 40));
    const auto gear = boxAt(w - 48, y, 42, 42);
    if (hovered(gear) || mPopup == Menu::Settings) Draw::rounded(gear, 21.f, well, well);
    AeloIconDraw::draw(Icon::Settings, boxAt(gear.getCenterX(), y, 20, 20), white, false, false);
    hit(gear, [this, gear] { popup(Menu::Settings, gear); });

    if (fluxForm()) mOverEnter = false;
    else drawAccountPanel(LLRect(plan.cx - plan.form / 2, h - plan.bar, plan.cx - plan.form / 2 + plan.form, plan.bottom),
                          alpha, true);

    const S32 step = llmin(96, (w - plan.split) / 3);
    const char* links[] = {"Themes", "What's new", "Grid status"};
    for (S32 i = 0; i < 3; ++i)
    {
        const auto link = boxAt(plan.cx + (i - 1) * step, plan.bottom / 2, step - 2, 40);
        text(smallFont(), links[i], link.getCenterX(), link.getCenterY(), hovered(link) ? white : gray, LLFontGL::HCENTER, step - 4);
        hit(link, [this, i] {
            if (i == 2) LLWeb::loadURLExternal("https://status.secondlifegrid.net/");
            else show(i == 0 ? Screen::Themes : Screen::News);
        });
    }
    if (!plan.split) return;

    const S32 edge = llclamp(plan.split / 18, 24, 48);
    const S32 divider = edge + width(displayFont(), "aelo") + 16;
    const auto copy = mFluxPicture ? white : printInk;
    text(displayFont(), "aelo", edge, h - edge, copy);
    line(divider, h - edge - 11, divider, h - edge + 6, 1.f, fade(copy, .34f));
    text(smallFont(true), "V I E W E R", divider + 16, h - edge - 3, copy);
    const auto background = boxAt(plan.split - edge - 79, h - edge, 158, 40);
    const bool hot = hovered(background) || mPopup == Menu::Background;
    const auto surface = mFluxPicture ? fade(coal, hot ? .86f : .5f) : fade(white, hot ? .86f : .44f);
    panel(background, 20.f, surface, fade(copy, hot ? .45f : .22f));
    AeloIconDraw::draw(Icon::Image, boxAt(background.mLeft + 22, h - edge, 18, 18), copy, false, false);
    text(smallFont(true), "Background", background.mLeft + 39, h - edge, copy, LLFontGL::LEFT, 92);
    chevron(background.mRight - 18, h - edge, mPopup == Menu::Background, copy);
    hit(background, [this, background] { popup(Menu::Background, background); });
    const bool paused = !canAnimate() || gSavedSettings.getBOOL("AeloFluxPaused");
    if (mFluxPicture)
    {
        text(smallFont(true), "ON THIS DEVICE", edge, edge + 47, white);
        text(font("AeloLobbyTitle", true), mFluxAnimated ? "Animated GIF" : "My photo", edge, edge + 16, white);
        if (mFluxAnimated)
        {
            const auto pause = boxAt(plan.split - edge - 22, edge + 22, 44, 44);
            panel(pause, 22.f, fade(coal, hovered(pause) ? .86f : .56f), fade(white, .46f));
            AeloIconDraw::draw(paused ? Icon::Play : Icon::Pause,
                boxAt(pause.getCenterX(), pause.getCenterY(), 18, 18), white, false, false);
            hit(pause, [this] { toggleFluxMotion(); });
        }
        return;
    }
    const char* names[] = {"Tidal", "Bloom", "Aurora"};
    const S32 index = llclamp(mFlux.scene, 0, 2);
    const S32 baseline = edge + 48;
    text(smallFont(true), llformat("%02d", index + 1), edge, baseline, printInk);
    line(edge + 25, baseline, edge + 58, baseline, 1.f, fade(printInk, .48f));
    text(smallFont(true), "03", edge + 68, baseline, printInk);
    text(font("AeloLobbyTitle", true), names[index], edge, edge + 16, printInk);

    for (S32 i = 0; i < 3; ++i)
    {
        const S32 x = plan.split - edge - 22 - (2 - i) * 55;
        const auto button = boxAt(x, edge + 22, 44, 44);
        panel(button, 22.f, fade(white, hovered(button) ? .58f : .08f), fade(printInk, hovered(button) ? .68f : .32f));
        if (i < 2)
        {
            arrow(x, edge + 22, i == 0 ? -1 : 1, printInk);
            hit(button, [index, i] { gSavedSettings.setS32("AeloFluxScene", (index + (i == 0 ? 2 : 1)) % 3); });
        }
        else
        {
            AeloIconDraw::draw(paused ? Icon::Play : Icon::Pause, boxAt(x, edge + 22, 18, 18), printInk, false, false);
            hit(button, [this] { toggleFluxMotion(); });
        }
    }
}

void AeloLoginHome::toggleFluxMotion()
{
    if (!AeloFlux::canAnimate())
    {
        mNotice = AeloLobby::still() ? "Reduce motion is on." :
            gSavedSettings.getBOOL("AurexaLoginLowPower") ? "Low power mode is on." : "Enable Animate in Themes to play the artwork.";
        mNoticeUntil = secondsNow() + 4.;
        return;
    }
    gSavedSettings.setBOOL("AeloFluxPaused", !gSavedSettings.getBOOL("AeloFluxPaused"));
}


void AeloLoginHome::drawPopup()
{
    using namespace AeloFlux;
    struct Choice
    {
        std::string label;
        bool selected;
        std::function<void()> action;
    };
    const S32 w = getRect().getWidth(), h = getRect().getHeight();
    std::vector<Choice> rows;
    S32 width = 240;
    S32 dimRow = -1;
    switch (mPopup)
    {
    case Menu::Layout:
    {
        const S32 current = gSavedSettings.getBOOL("AeloLoginFlux") ? 0 : AeloLobby::on() ? 1 : 2;
        const char* labels[] = {"Flux", "The Lobby", "Account cards"};
        for (S32 i = 0; i < 3; ++i)
            rows.push_back({labels[i], i == current, [this, i] { pickLayout(i); }});
        break;
    }
    case Menu::Accounts:
    {
        width = mAnchor.getWidth();
        const S32 count = S32(mAccounts.size());
        mAccountCapacity = llclamp((h - 140) / 46, 1, 5);
        const S32 last = llmax(0, count - mAccountCapacity);
        mFirstAccount = llclamp(mFirstAccount, 0, last);
        if (mFirstAccount > 0)
            rows.push_back({"Previous accounts", false, [this] {
                mFirstAccount = llmax(0, mFirstAccount - mAccountCapacity);
                mPopup = Menu::Accounts;
            }});
        for (S32 i = mFirstAccount; i < llmin(count, mFirstAccount + mAccountCapacity); ++i)
        {
            const auto& account = mAccounts[i];
            const auto label = account.name == account.user ? account.name : account.name + "   /   " + account.user;
            rows.push_back({label, account.key == mFeatured, [this, key = account.key] { choose(key); }});
        }
        if (mFirstAccount < last)
            rows.push_back({"More accounts", false, [this] {
                mFirstAccount += mAccountCapacity;
                mPopup = Menu::Accounts;
            }});
        rows.push_back({"Add account", false, [this] { addAccount(); }});
        break;
    }
    case Menu::Start:
    {
        width = mAnchor.getWidth();
        const auto where = LLPanelLogin::aeloStart();
        rows.push_back({"Last location", where == "last", [] { LLPanelLogin::aeloSetStart("last"); }});
        rows.push_back({"Home", where == "home", [] { LLPanelLogin::aeloSetStart("home"); }});
        rows.push_back({"Choose a region", where != "home" && where != "last", [this, where] {
            ensureEditors();
            mRegionOpen = true;
            mRegion->setText(where != "last" && where != "home" ? where : std::string());
            mRegion->setVisible(true);
            mRegion->setFocus(true);
            mRegion->selectAll();
        }});
        break;
    }
    case Menu::Background:
    {
        width = 280;
        const bool custom = gSavedSettings.getBOOL("AeloFluxCustom");
        const bool stored = !gSavedSettings.getString("AeloFluxBackgroundFile").empty();
        rows.push_back({"Choose photo or GIF…", false, [this] { chooseFluxBackground(); }});
        if (stored)
        {
            rows.push_back({custom ? "Restore glass" : "Use my background", false, [this, custom] {
                ++mFluxPickerGeneration;
                gSavedSettings.setBOOL("AeloFluxCustom", !custom);
            }});
        }
        if (custom)
        {
            const bool fit = gSavedSettings.getBOOL("AeloFluxFit");
            const auto resize = [this](bool whole) {
                gSavedSettings.setBOOL("AeloFluxFit", whole);
                popup(Menu::Background, mAnchor);
            };
            rows.push_back({"Fill", !fit, [resize] { resize(false); }});
            rows.push_back({"Fit whole image", fit, [resize] { resize(true); }});
            dimRow = S32(rows.size());
            rows.push_back({"Dim", false, {}});
            const auto file = gSavedSettings.getString("AeloFluxBackgroundFile");
            if (mFluxAnimated || (w < 920 && file.size() >= 4 && file.compare(file.size() - 4, 4, ".gif") == 0))
                rows.push_back({"Animate GIF", canAnimate() && !gSavedSettings.getBOOL("AeloFluxPaused"),
                                [this] { toggleFluxMotion(); }});
        }
        if (stored) rows.push_back({"Remove local copy", false, [this] { removeFluxBackground(); }});
        break;
    }
    case Menu::Settings:
        width = 268;
        rows.push_back({"Background", false, [this] { popup(Menu::Background, mAnchor); }});
        rows.push_back({"Animate artwork", canAnimate() && !gSavedSettings.getBOOL("AeloFluxPaused"),
                        [this] { toggleFluxMotion(); }});
        rows.push_back({"Login music", gSavedSettings.getBOOL("AurexaLoginMusic"), [] {
            gSavedSettings.setBOOL("AurexaLoginMusic", !gSavedSettings.getBOOL("AurexaLoginMusic"));
        }});
        rows.push_back({"Location & grid options", false, [this] {
            if (!fluxForm()) show(Screen::SignIn);
            LLPanelLogin::aeloOpenOptions();
        }});
        if (!fluxForm())
            rows.push_back({"Sign in manually", false, [this] {
                show(Screen::SignIn);
                LLPanelLogin::aeloFocusPassword();
            }});
        break;
    case Menu::None:
        return;
    }

    // Replace the click map for the duration of the menu. Its footprint is
    // clamped against the current window even if resized while it is open.
    mHits.clear();
    const S32 n = S32(rows.size());
    const S32 step = llclamp((h - 40) / n, 28, 46);
    const S32 height = n * step + 12;
    width = llmin(width, w - 24);
    const S32 origin = mPopup == Menu::Background ? mAnchor.mRight - width : mAnchor.mLeft;
    const S32 left = llclamp(origin, 12, w - width - 12);
    const bool above = mAnchor.mBottom < height + 18 && h - mAnchor.mTop >= height + 18;
    const F32 progress = AeloLobby::still() || gSavedSettings.getBOOL("AeloFluxPaused") ?
        1.f : smooth(F32(secondsNow() - mPopupAt) / .14f);
    const S32 gap = 2 + ll_round(6.f * progress);
    const S32 top = llclamp(above ? mAnchor.mTop + gap + height : mAnchor.mBottom - gap,
                            llmin(h - 10, height + 10), h - 10);
    const LLRect box(left, top, left + width, top - height);
    LLRect shadow = box;
    shadow.translate(0, -5);
    const auto shade = fade(hex(0x040509), .34f * progress);
    Draw::rounded(shadow, 14.f, shade, shade);
    panel(box, 14.f, well, stroke);
    for (S32 i = 0; i < n; ++i)
    {
        const LLRect row(left + 6, top - 6 - i * step, left + width - 6, top - 6 - (i + 1) * step);
        const auto& item = rows[i];
        const auto color = item.selected ? hex(0xb7c2ff) : white;
        if (hovered(row) || mCursor == i || item.selected)
        {
            const auto fill = hovered(row) || mCursor == i ? hex(0x323746) : lightWell;
            Draw::rounded(row, 9.f, fill, fill);
        }
        if (i == dimRow)
        {
            drawSlider(item.label, "AeloFluxDim", 0.f, .8f,
                       LLRect(row.mLeft + 13, row.mTop - 2, row.mRight - 13, row.mBottom + 2), 1.f);
            continue;
        }
        text(bodyFont(item.selected), item.label, row.mLeft + 12, row.getCenterY(), color, LLFontGL::LEFT, row.getWidth() - 48);
        if (item.selected)
        {
            const S32 x = row.mRight - 20, y = row.getCenterY();
            line(x - 6, y, x - 2, y - 4, 2.f, color);
            line(x - 2, y - 4, x + 6, y + 5, 2.f, color);
        }
        hit(row, [this, action = item.action] {
            popup(Menu::None, LLRect());
            action();
        });
    }
}

bool AeloLoginHome::fluxKey(KEY key, MASK mask)
{
    const bool menu = mPopup != Menu::None;
    if (key == KEY_ESCAPE)
    {
        if (menu) popup(Menu::None, LLRect());
        else if (mRegionOpen)
        {
            mRegionOpen = false;
            mRegion->setVisible(false);
            gFocusMgr.setKeyboardFocus(this);
        }
        else if (mCursor >= 0) mCursor = -1;
        else if (fluxForm() && !mAccounts.empty()) show(Screen::Accounts);
        else return false;
        return true;
    }
    if (!menu && mRegionOpen && mRegion && mRegion->hasFocus())
    {
        // Any caret keys the editor bubbles at a text boundary must not change the account.
        if (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_RETURN) return true;
        if (key != KEY_TAB) return false;
        gFocusMgr.setKeyboardFocus(this);
    }
    const S32 count = S32(mHits.size());
    if (mPopup == Menu::Background && mCursor >= 0 && mCursor < count && mHits[mCursor].drag &&
        (key == KEY_LEFT || key == KEY_RIGHT))
    {
        const F32 value = gSavedSettings.getF32("AeloFluxDim") + (key == KEY_LEFT ? -.05f : .05f);
        gSavedSettings.setF32("AeloFluxDim", llclamp(value, 0.f, .8f));
        return true;
    }
    if ((key == KEY_TAB && (mask == MASK_SHIFT || mask == MASK_NONE)) ||
        (menu && (key == KEY_UP || key == KEY_DOWN)))
    {
        const bool back = key == KEY_UP || mask == MASK_SHIFT;
        if (count > 0)
            mCursor = mCursor < 0 ? (back ? count - 1 : 0) : (mCursor + (back ? count - 1 : 1)) % count;
        return true;
    }
    if (mask == MASK_NONE && (key == KEY_RETURN || key == ' '))
    {
        if (mCursor >= 0 && mCursor < count)
        {
            const auto action = mHits[mCursor].click;
            mCursor = -1;
            if (action) action();
        }
        else if (!menu && !fluxForm() && key == KEY_RETURN) fluxEnter();
        else return menu;
        return true;
    }
    return menu;
}

