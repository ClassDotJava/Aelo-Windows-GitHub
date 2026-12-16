// SPDX-License-Identifier: LGPL-2.1-only
// A non-interactive surface behind the existing login controls. The scroll
// container clips the art, labels and inputs together. No credential values
// are read or copied when changing the layout.
class AeloFluxForm final : public LLView
{
public:
    AeloFluxForm(const LLView::Params& p, LLPanel& card)
        : LLView(p), mCard(card),
          mUsername(card.getChild<LLComboBox>("username_combo")),
          mPassword(card.getChild<LLLineEditor>("password_edit")),
          mSubmit(card.getChild<LLButton>("connect_btn")),
          mLocation(card.getChild<LLComboBox>("start_location_combo")),
          mForgot(card.getChild<LLTextBox>("forgot_password_text"))
    {
        setVisible(false);
    }

    void arrange(const LLRect& window, LLScrollContainer& scroll, LLPanel& canvas,
                 bool expanded, bool grid, bool splitLayout)
    {
        const bool entering = !getVisible();
        if (entering)
        {
            mViewport = &scroll;
            mLastFocus = LLHandle<LLView>();
            // Save top-relative geometry in parent-first order. A resize or
            // expansion while Flux is selected can change every parent height.
            for (const char* name : {"username_combo", "password_edit", "remember_name",
                     "remember_password", "connect_btn", "forgot_password_text", "sign_btn",
                     "login_options_btn", "login_news_btn", "login_options", "location_text",
                     "start_location_combo", "login_stack", "grid_text", "server_combo"})
            {
                auto* view = mCard.getChildView(name);
                mBefore.push_back({view, view->getRect(), view->getParent()->getRect().getHeight()});
            }
            style(true);
            setVisible(true);
        }
        mSplitLayout = splitLayout;
        auto layout = AeloFlux::layout(window.getWidth(), window.getHeight());
        if (!mSplitLayout)
        {
            layout.split = 0;
            layout.cx = AeloFlux::cardCenter(window.getWidth());
            layout.form = llmin(394, window.getWidth() - 88);
        }
        const S32 areaWidth = llmax(1, window.getWidth() - layout.split);
        const S32 areaHeight = llmax(1, window.getHeight() - layout.bar - layout.bottom);
        const S32 w = llmax(268, layout.form);
        const S32 extra = w < 328 ? 32 : 0;
        const S32 options = grid ? 154 : 78;
        const S32 h = 478 + extra + (expanded ? options : 0);
        // Retain a gutter for the vertical scrollbar so expanding options
        // never introduces horizontal scrolling at normal window widths.
        scroll.reshape(areaWidth, areaHeight);
        scroll.setOrigin(layout.split, layout.bottom);
        const S32 cw = llmax(w + 8, areaWidth - 16);
        const S32 ch = llmax(h + (mSplitLayout ? 20 : 68), areaHeight - 4);
        canvas.reshape(cw, ch);
        mCard.reshape(w, h);
        mCard.setOrigin(llmax(4, layout.cx - layout.split - w / 2), (ch - h) / 2);
        reshape(w, h);
        setOrigin(0, 0);
        auto place = [&](const char* name, S32 x, S32 top, S32 width, S32 height)
        {
            auto* view = mCard.getChildView(name);
            view->reshape(width, height);
            view->setOrigin(x, view->getParent()->getRect().getHeight() - top - height);
        };
        place("username_combo", 0, 121, w, 46);
        place("password_edit", 0, 211, w, 46);
        const S32 link = llmin(w - 92, 196);
        place("forgot_password_text", w - link, 178, link, 30);
        place("remember_name", 0, 268, extra ? w : w / 2, 28);
        place("remember_password", extra ? 0 : w / 2, 268 + extra, extra ? w : w / 2, 28);
        place("connect_btn", 0, 316 + extra, w, 52);
        const S32 newsWidth = llmin(120, w / 3);
        place("login_options_btn", 0, 380 + extra, w - newsWidth - 8, 38);
        place("login_news_btn", w - newsWidth, 380 + extra, newsWidth, 38);
        place("login_options", 0, 428 + extra, w, options);
        place("location_text", 0, 0, w, 18);
        place("start_location_combo", 0, 24, w, 44);
        place("login_stack", 0, 76, w, 74);
        mCard.getChildView("login_stack")->setVisible(grid);
        mCard.getChildView("login_options")->setVisible(expanded);
        place("grid_text", 0, 0, w, 18);
        place("server_combo", 0, 24, w, 44);
        place("sign_btn", 0, h - 42, w, 40);
        if (entering) scroll.goToTop();
        else if (expanded && !mExpanded && ch > areaHeight) scroll.goToBottom();
        mExpanded = expanded;
    }

    // Scroll on Tab, not continuously. A mouse-wheel scroll should be able
    // to move away from the active editor without immediately snapping back.
    void revealFocus()
    {
        auto* focus = dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus());
        if (!focus || focus == mLastFocus.get() || !focus->hasAncestor(&mCard)
            || !focus->isInVisibleChain()) return;
        mLastFocus = focus->getHandle();
        LLRect target;
        focus->localRectToOtherView(focus->getLocalRect(), &target, mCard.getParent());
        target.stretch(4);
        mViewport->scrollToShowRect(target);
    }

    bool splitLayout() const { return mSplitLayout; }

    void restore()
    {
        setVisible(false);
        style(false);
        for (const auto& item : mBefore)
        {
            const auto& r = item.box;
            item.view->reshape(r.getWidth(), r.getHeight());
            item.view->setOrigin(r.mLeft, r.mBottom + item.view->getParent()->getRect().getHeight() - item.parentHeight);
        }
        mBefore.clear();
    }

    void draw() override
    {
        using namespace AeloLoginDraw;
        const S32 h = getRect().getHeight(), w = getRect().getWidth();
        const LLColor4 white(.97f, .98f, 1.f, 1.f), muted(.69f, .72f, .79f, 1.f);
        const LLColor4 blue(.59f, .66f, 1.f, 1.f), line(.27f, .286f, .345f, 1.f);
        const LLColor4 field(.114f, .125f, .161f, 1.f);
        const F64 now = secondsNow();
        const F32 follow = AeloLobby::still() || mAt == 0. ? 1.f :
            1.f - std::exp(-15.f * llclamp(F32(now - mAt), 0.f, .1f));
        mAt = now;
        S32 x = 0, y = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &x, &y);
        auto input = [&](LLUICtrl* control, F32& focus)
        {
            LLRect r;
            control->localRectToOtherView(control->getLocalRect(), &r, this);
            focus += ((control->hasFocus() ? 1.f : 0.f) - focus) * follow;
            const auto rim = Draw::mix(line, blue, llmax(focus, r.pointInRect(x, y) ? .32f : 0.f));
            panel(r, 11.f, field, rim, 1.f + focus);
        };
        const LLColor4 spot(1.f, .52f, .33f, 1.f);
        folio(LLRect(w - 62, h - 2, w, h - 64), white, mSplitLayout ? blue : spot);
        text(displayFont(), "Sign in", 0, h - 22, white, LLFontGL::LEFT, w - 75);
        text(bodyFont(), "Second Life account", 0, h - 57, muted, LLFontGL::LEFT, w - 75);
        text(smallFont(true), "Username", 0, h - 102, white);
        text(smallFont(true), "Password", 0, h - 193, white);
        input(mUsername, mUsernameFocus);
        input(mPassword, mPasswordFocus);
        if (mExpanded) input(mLocation, mPlaceFocus);
        const auto& box = mSubmit->getRect();
        const bool enabled = mSubmit->isInEnabledChain();
        const bool pressed = gFocusMgr.getMouseCapture() == mSubmit;
        mHot += ((enabled && box.pointInRect(x, y) ? 1.f : 0.f) - mHot) * follow;
        const auto fill = !enabled ? LLColor4(.23f, .25f, .36f, 1.f) :
            !mSplitLayout ? Draw::mix(LLColor4(.66f, .24f, .10f, 1.f), LLColor4(.75f, .29f, .14f, 1.f), pressed ? 0.f : mHot) :
            pressed ? LLColor4(.26f, .30f, .77f, 1.f) :
            Draw::mix(LLColor4(.325f, .38f, .906f, 1.f), LLColor4(.38f, .42f, .94f, 1.f), mHot);
        Draw::rounded(box, 12.f, fill, fill);
        if (mSubmit->hasFocus()) ring(box, 12.f, 2.f, white);
        const auto& disclosure = mCard.getChildView("login_options_btn")->getRect();
        const S32 ax = disclosure.mRight - 18, ay = disclosure.getCenterY();
        const S32 dy = mExpanded ? 2 : -2;
        if (disclosure.getWidth() >= 222)
            for (S32 side : {-1, 1})
                gl_line_2d(ax + 4 * side, ay - dy, ax, ay + dy, muted);
        if (mCard.getChildView("sign_btn")->getVisible())
            gl_rect_2d(LLRect(0, 50, w, 49), line);
    }

private:
    void style(bool active)
    {
        for (const char* name : {"login_card_surface", "login_person", "login_heading", "login_subtitle",
                                 "login_preferences", "username_combo_surface", "start_location_combo_surface"})
            mCard.getChildView(name)->setVisible(!active);
        const auto clear = LLUI::getUIImage("LoginFieldClear");
        const auto focus = active ? clear : LLUI::getUIImage("LoginFieldFocus");
        mPassword->setBgImage(active ? clear : LLUI::getUIImage("LoginField"));
        mPassword->setBgImageFocused(focus);
        for (LLComboBox* combo : {mUsername, mLocation})
            for (auto* child : *combo->getChildList())
                if (auto* editor = dynamic_cast<LLLineEditor*>(child))
                    editor->setBgImageFocused(focus);
        const auto normal = LLUI::getUIImage(active ? "LoginClear" : "LoginAction");
        mSubmit->setImageUnselected(normal);
        mSubmit->setImageSelected(normal);
        mSubmit->setImageDisabled(normal);
        mSubmit->setImagePressed(LLUI::getUIImage(active ? "LoginClear" : "LoginActionPressed"));
        mSubmit->setImageHoverUnselected(LLUI::getUIImage(active ? "LoginClear" : "LoginActionHover"));
        mForgot->setHAlign(active ? LLFontGL::RIGHT : LLFontGL::HCENTER);
        const LLColor4 link(.71f, .76f, 1.f, 1.f);
        mForgot->setColor(active ? link : LLColor4::white);
        mCard.getChild<LLButton>("sign_btn")->setUnselectedLabelColor(active ? link : LLColor4::white);
        mAt = 0.;
    }

    struct Original { LLView* view; LLRect box; S32 parentHeight; };
    std::vector<Original> mBefore;
    LLPanel& mCard;
    LLComboBox* mUsername;
    LLLineEditor* mPassword;
    LLButton* mSubmit;
    LLComboBox* mLocation;
    LLTextBox* mForgot;
    LLScrollContainer* mViewport = nullptr;
    LLHandle<LLView> mLastFocus;
    F32 mUsernameFocus = 0.f, mPasswordFocus = 0.f, mPlaceFocus = 0.f, mHot = 0.f;
    F64 mAt = 0.;
    bool mExpanded = false, mSplitLayout = false;
};
