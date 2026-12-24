/** Native Overview cards share Origin motion, inverse hit testing and capture. LGPL-2.1-only */
#include "llrpspacesoverview.h"
#include "llaeloappearance.h"
#include "llaelobackgroundbudget.h"
#include "llaelomotionrender.h"
#include "llaurexaglass.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "lliconctrl.h"
#include "llkeyboard.h"
#include "lllineeditor.h"
#include "llrpspaces.h"
#include "llrpspacesproviders.h"
#include "lltextbox.h"
#include "llviewercontrol.h"
#include "llviewerprecompiledheaders.h"
#include "llviewerwindow.h"
#include <array>
#include <cctype>
#include <string_view>

namespace RPSpaces
{
namespace
{
// The overview opens with only what switching spaces needs. Editing,
// membership, import/export and shortcuts appear after More options.
bool advancedOptions = false;
Overview *parentOverview()
{
    return LLFloaterReg::findTypedInstance<Overview>("aelo_spaces");
}
LLRect rectangle(RPSpacesPolicy::Bounds b)
{
    return LLRect(b.left, b.top, b.right, b.bottom);
}
std::string lower(std::string s)
{
    LLStringUtil::toLower(s);
    return s;
}
void text(LLFloater &parent, const char *name, const std::string &value)
{
    auto *label = parent.getChild<LLTextBox>(name);
    if (label->getText() != value)
        label->setText(value);
}
} // namespace
struct Overview::Impl
{
    std::unique_ptr<AeloMotionRender::CardCache> cache;
    std::array<LLHandle<LLFloater>, 12> cards;
    std::vector<std::string> visible;
    std::vector<LLHandle<LLView>> chips;
    std::string filter, hovered, member;
    S32 page = 0, selected = 0, perPage = 12, pages = 1;
    bool opening = true, newSpace = false, rebuilding = false;
    LLRect area;
    F64 refreshAt = 0., captureBlockedUntil = 0.;
    std::array<F64, 12> captureRetry{};
};
Overview::Overview(const LLSD &key) : LLFloater(key), m(std::make_unique<Impl>())
{
    setFocusStealsFrontmost(false);
}
Overview::~Overview()
{
    release();
}
bool Overview::postBuild()
{
    const auto click = [&](const char *name, auto callback) {
        getChild<LLButton>(name)->setClickedCallback([callback](LLUICtrl *, const LLSD &) { callback(); });
    };
    click("return", [this] { closeFloater(); });
    click("more", [this] {
        advancedOptions = !advancedOptions;
        getChild<LLButton>("more")->setLabel(std::string(advancedOptions ? "Fewer options" : "More options"));
        rebuild();
    });
    click("flow", [] { LLFloaterReg::showInstance("aelo_flow"); });
    click("shortcuts", [this] {
        getChild<LLPanel>("shortcut_editor")->setVisible(true);
        rebuild();
    });
    click("shortcut_done", [this] {
        getChild<LLPanel>("shortcut_editor")->setVisible(false);
        rebuild();
    });
    click("save", [] { saveCurrent(); });
    click("duplicate", [] { duplicate(); });
    click("delete", [] { erase(); });
    click("export", [] { exportCurrent(); });
    click("import", [] { importFile(); });
    click("previous", [this] {
        m->page = llmax(0, m->page - 1);
        rebuild();
    });
    click("next", [this] {
        ++m->page;
        rebuild();
    });
    const auto editFields = [this](bool makeNew) {
        m->newSpace = makeNew;
        auto *s = current();
        getChild<LLLineEditor>("space_name")->setText(makeNew ? std::string("New space") : s ? s->name : std::string());
        getChild<LLComboBox>("space_icon")->setValue(makeNew ? LLSD("windows") : s ? LLSD(s->icon) : LLSD("windows"));
        getChild<LLComboBox>("space_color")->setValue(makeNew ? LLSD("accent") : s ? LLSD(s->color) : LLSD("accent"));
        getChild<LLComboBox>("space_mode")->setValue(makeNew ? LLSD("none") : s ? LLSD(s->mode) : LLSD("none"));
        getChild<LLCheckBoxCtrl>("bind_theme")->setValue(!makeNew && s && s->theme != "inherit");
        getChild<LLPanel>("editor")->setVisible(true);
        sendChildToFront(getChild<LLPanel>("editor"));
        for (auto &h : m->cards)
            if (auto *w = h.get())
                w->setVisible(false);
        getChild<LLLineEditor>("space_name")->setFocus(true);
    };
    click("new", [editFields] { editFields(true); });
    click("edit", [editFields] { editFields(false); });
    click("edit_cancel", [this] {
        getChild<LLPanel>("editor")->setVisible(false);
        rebuild();
    });
    click("edit_apply", [this] {
        const auto name = getChild<LLLineEditor>("space_name")->getText();
        if (m->newSpace)
            create(name);
        edit(name, getChild<LLComboBox>("space_icon")->getValue().asString(),
             getChild<LLComboBox>("space_color")->getValue().asString(),
             getChild<LLComboBox>("space_mode")->getValue().asString(),
             getChild<LLCheckBoxCtrl>("bind_theme")->getValue().asBoolean());
        getChild<LLPanel>("editor")->setVisible(false);
        rebuild();
    });
    click("space_left", [] { reorderSpace(-1); });
    click("space_right", [] { reorderSpace(1); });
    click("member_cancel", [this] {
        getChild<LLPanel>("member_editor")->setVisible(false);
        rebuild();
    });
    click("member_apply", [this] {
        membership(m->member, getChild<LLComboBox>("member_space")->getValue().asString(),
                   getChild<LLComboBox>("member_action")->getValue().asString() == "move",
                   getChild<LLComboBox>("member_state")->getValue().asString() == "shared");
        getChild<LLPanel>("member_editor")->setVisible(false);
        rebuild();
    });
    getChild<LLLineEditor>("find")->setKeystrokeCallback(
        [this](LLLineEditor *, void *) {
            m->page = 0;
            rebuild();
        },
        nullptr);
    getChild<LLCheckBoxCtrl>("enabled")->setCommitCallback([this](LLUICtrl *, const LLSD &) { rebuild(); });
    getChild<LLComboBox>("all_spaces")->setCommitCallback([this](LLUICtrl *ctrl, const LLSD &) {
        if (!m->rebuilding && select(ctrl->getValue().asString()))
            closeFloater();
    });
    return true;
}
void Overview::onOpen(const LLSD &)
{
    if (!available())
    {
        setVisible(false);
        return;
    }
    setVisible(true);
    if (gFloaterView)
        setShape(gFloaterView->getSnapRect());
    m->opening = true;
    m->page = m->selected = 0;
    m->filter.clear();
    getChild<LLLineEditor>("find")->setText(std::string());
    if (enabled())
    {
        document();
        refreshWindows();
    }
    rebuild();
    getChild<LLLineEditor>("find")->setFocus(true);
}
void Overview::onClose(bool)
{
    cancelDemo();
    if (enabled() && available())
        if (auto *d = document())
            for (const auto &h : m->cards)
                if (auto *card = dynamic_cast<Card *>(h.get()); card && card->getVisible())
                {
                    if (auto *item = findInstance(*d, card->instance()))
                        if (auto *source = item->handle.get();
                            source && source->getVisible() && !source->aeloWorkspaceHidden() && !source->isMinimized())
                            source->aeloAnimateFrom(card->aeloSampledScreenRect());
                }
    release();
    setVisible(false);
}
void Overview::release(bool dispose)
{
    if (!m)
        return;
    if (m->cache)
    {
        m->cache->clear();
        m->cache.reset();
    }
    for (S32 n = 0; n < 12; ++n)
        if (auto *w = m->cards[std::size_t(n)].get())
        {
            w->setVisible(false);
            if (dispose)
            {
                const LLSD key("slot-" + std::to_string(n));
                LLFloaterReg::destroyInstance("aelo_spaces_card", key);
                m->cards[std::size_t(n)].markDead();
            }
        }
    m->hovered.clear();
}
void Overview::raiseLayer()
{
    if (!gFloaterView || !getVisible())
        return;
    const auto backdropOrder = gFloaterView->getZOrder(this);
    bool covered = false;
    for (const auto &handle : m->cards)
        if (auto *card = handle.get(); card && card->getVisible() && gFloaterView->getZOrder(card) > backdropOrder)
            covered = true;
    if (!covered)
        return;
    // Native refresh raises the focused search field's full-screen owner.
    // Put its backdrop first, then all cards, without changing keyboard focus.
    gFloaterView->sendChildToFront(this);
    for (const auto &handle : m->cards)
        if (auto *card = handle.get(); card && card->getVisible())
            gFloaterView->sendChildToFront(card);
}
void Overview::reshape(S32 width, S32 height, bool fromParent)
{
    LLFloater::reshape(width, height, fromParent);
    if (m && findChild<LLPanel>("chips", false))
        rebuild();
}
void Overview::rebuild()
{
    if (!m || m->rebuilding || !getVisible() || !findChild<LLPanel>("chips", false))
        return;
    m->rebuilding = true;
    for (auto &h : m->cards)
        if (auto *w = h.get())
            w->setVisible(false);
    auto *chipPanel = getChild<LLPanel>("chips");
    chipPanel->deleteAllChildren();
    m->chips.clear();
    m->visible.clear();
    const auto box = getLocalRect();
    const bool narrow = box.getWidth() < 1040;
    getChild<LLTextBox>("heading")->setShape(
        LLRect(24, box.getHeight() - 36, narrow ? box.getWidth() - 180 : 624, box.getHeight() - 66));
    getChild<LLButton>("return")->setShape(
        LLRect(box.getWidth() - 148, box.getHeight() - 38, box.getWidth() - 24, box.getHeight() - 68));
    getChild<LLLineEditor>("find")->setShape(
        narrow ? LLRect(24, box.getHeight() - 112, box.getWidth() - 24, box.getHeight() - 142)
               : LLRect(650, box.getHeight() - 38, box.getWidth() - 160, box.getHeight() - 68));
    getChild<LLTextBox>("mode_hint")
        ->setShape(LLRect(24, box.getHeight() - 78, box.getWidth() - 24, box.getHeight() - 104));
    const S32 chipsTop = box.getHeight() - (narrow ? 154 : 110);
    chipPanel->setShape(LLRect(24, chipsTop, box.getWidth() - 248, chipsTop - 34));
    getChild<LLComboBox>("all_spaces")
        ->setShape(LLRect(box.getWidth() - 232, chipsTop, box.getWidth() - 24, chipsTop - 30));
    for (const auto *panelName : {"editor", "member_editor", "shortcut_editor"})
    {
        auto *panel = getChild<LLPanel>(panelName);
        const auto b = panel->getRect();
        const S32 l = (box.getWidth() - b.getWidth()) / 2, t = (box.getHeight() + b.getHeight()) / 2;
        panel->setShape(LLRect(l, t, l + b.getWidth(), t - b.getHeight()));
    }
    for (const auto *name : {"mode_hint", "all_spaces", "hot_corner", "flow"})
        getChild<LLView>(name)->setVisible(advancedOptions);
    m->area = LLRect(24, box.getHeight() - (narrow ? 204 : 160), box.getWidth() - 24, 148);
    for (const auto *name : {"save", "new", "edit", "duplicate", "delete", "export", "import"})
        getChild<LLButton>(name)->setEnabled(enabled());
    if (!enabled())
    {
        release();
        text(*this, "status",
             "Enable Spaces to arrange windows. Existing window behavior remains available when Spaces is "
             "off.");
        m->rebuilding = false;
        return;
    }
    auto *d = document();
    if (!d)
    {
        m->rebuilding = false;
        return;
    }
    refreshWindows();
    m->filter = lower(getChild<LLLineEditor>("find")->getText());
    for (const auto &i : d->instances)
        if (RPSpacesPolicy::userWindow(i.registry) && (!i.handle.get() || Providers::eligible(*i.handle.get())) &&
            (m->filter.empty() || lower(i.title + " " + i.registry).find(m->filter) != std::string::npos))
            m->visible.push_back(i.id);

    auto grid = RPSpacesPolicy::overview(m->area.getWidth(), m->area.getHeight(), S32(m->visible.size()));
    m->perPage = grid.perPage;
    const auto pageCount = llmax(1, (S32(m->visible.size()) + grid.perPage - 1) / grid.perPage);
    m->page = llclamp(m->page, 0, pageCount - 1);
    m->pages = pageCount;
    const auto start = m->page * grid.perPage, end = llmin(S32(m->visible.size()), start + grid.perPage);
    if (!m->cache)
        m->cache = std::make_unique<AeloMotionRender::CardCache>();
    const bool editing = getChild<LLPanel>("editor")->getVisible() ||
                         getChild<LLPanel>("member_editor")->getVisible() ||
                         getChild<LLPanel>("shortcut_editor")->getVisible();
    for (S32 n = start; n < end; ++n)
    {
        const auto slot = std::size_t(n - start);
        const LLSD key("slot-" + std::to_string(slot));
        auto *ui = LLFloaterReg::getTypedInstance<Card>("aelo_spaces_card", key);
        if (!ui)
            continue;
        m->cards[slot] = ui->getHandle();
        auto rect = rectangle(
            RPSpacesPolicy::card({m->area.mLeft, m->area.mBottom, m->area.mRight, m->area.mTop}, grid, S32(slot)));
        LLRect screen;
        localRectToScreen(rect, &screen);
        if (gFloaterView)
            gFloaterView->screenRectToLocal(screen, &rect);
        ui->bind(m->visible[std::size_t(n)]);
        ui->setShape(rect);
        ui->setVisible(!editing);
        ui->setFrontmost(false, false);
        if (m->opening)
            if (auto *i = findInstance(*d, ui->instance()))
                if (auto *source = i->handle.get(); source && source->getVisible() && !source->isMinimized())
                    ui->aeloAnimateFrom(source->aeloSampledScreenRect());
    }
    m->opening = false;
    m->selected = llclamp(m->selected, 0, llmax(0, end - start - 1));
    getChild<LLButton>("previous")->setEnabled(m->page > 0);
    getChild<LLButton>("next")->setEnabled(m->page + 1 < pageCount);
    S32 currentIndex = 0;
    for (S32 n = 0; n < S32(d->spaces.size()); ++n)
        if (d->spaces[std::size_t(n)].id == d->selected)
            currentIndex = n;
    auto *all = getChild<LLComboBox>("all_spaces");
    all->clearRows();
    for (const auto &s : d->spaces)
        all->add(s.name, LLSD(s.id));
    all->setValue(d->selected);
    const S32 chipCount = llmax(1, chipPanel->getRect().getWidth() / 136),
              first = llmax(0, currentIndex - chipCount + 1);
    for (S32 n = first; n < llmin(S32(d->spaces.size()), first + chipCount); ++n)
    {
        const auto &s = d->spaces[std::size_t(n)];
        LLButton::Params p;
        p.name = "space_" + s.id;
        p.label = s.name;
        p.rect = LLRect((n - first) * 136, 32, (n - first) * 136 + 128, 2);
        p.is_toggle = true;
        p.tool_tip = "Switch to " + s.name;
        auto *button = LLUICtrlFactory::create<LLButton>(p);
        chipPanel->addChild(button);
        button->setToggleState(s.id == d->selected);
        button->setClickedCallback([id = s.id, this](LLUICtrl *, const LLSD &) {
            if (select(id))
                closeFloater();
        });
        m->chips.push_back(button->getHandle());
    }
    if (auto *s = current())
        text(*this, "mode_hint",
             s->name + " · Mode: " + (s->mode == "none" ? "unchanged" : s->mode) + " · Theme: " + s->theme);
    text(*this, "status", message());
    m->rebuilding = false;
}
void Overview::draw()
{
    if (enabled() && !m->cache)
        rebuild();
    const auto &token = AeloAppearance::tokens;
    const auto box = getLocalRect();
    if (!token.reduceTransparency && !AeloOriginMotion::adaptive && AeloAppearance::sampleScene)
        AeloAppearance::sampleScene(calcScreenRect(), 0.f, 22.f, .7f, 0.f, 1.f);
    AeloAppearance::shape(box, 0.f, token.surface % (token.reduceTransparency ? .98f : .84f));
    AeloAppearance::shape(
        LLRect(12, box.getHeight() - 28, box.getWidth() - 12, box.getHeight() - (box.getWidth() < 1040 ? 188 : 144)),
        10.f, token.surface % .96f);
    const S32 bottom = 124;
    AeloAppearance::shape(LLRect(12, bottom, box.getWidth() - 12, 12), 10.f, token.surface % .97f);
    // Reflow the action row at narrow logical sizes without shrinking labels.
    S32 x = 24, y = box.getHeight() - bottom + 8;
    for (const auto *name :
         {"previous", "next", "new", "save", "more", "edit", "duplicate", "delete", "export", "import", "shortcuts"})
    {
        auto *button = getChild<LLButton>(name);
        const std::string_view id(name);
        const bool paging = id == "previous" || id == "next";
        const bool shown = paging ? m->pages > 1 : advancedOptions || id == "new" || id == "save" || id == "more";
        button->setVisible(shown);
        if (!shown)
            continue;
        const S32 width = button->getRect().getWidth();
        if (x + width > box.getWidth() - 24)
        {
            x = 24;
            y += 32;
        }
        button->setShape(LLRect(x, box.getHeight() - y, x + width, box.getHeight() - y - 28));
        x += width + 8;
    }
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (enabled())
        text(*this, "status", message());
    LLView::draw();
    if (!m->cache || now < m->captureBlockedUntil || getChild<LLPanel>("editor")->getVisible() ||
        getChild<LLPanel>("member_editor")->getVisible() || getChild<LLPanel>("shortcut_editor")->getVisible())
        return;
    auto *d = document();
    if (!d)
        return;
    // Focus/hover may refresh at 10 Hz; other cards keep their cached pixels.
    for (S32 pass = 0; pass < 2; ++pass)
        for (std::size_t slot = 0; slot < m->cards.size(); ++slot)
        {
            const auto &h = m->cards[slot];
            auto *card = dynamic_cast<Card *>(h.get());
            if (!card || !card->getVisible() || now < m->captureRetry[slot])
                continue;
            auto *item = findInstance(*d, card->instance());
            auto *source = item ? item->handle.get() : nullptr;
            if (!source || !source->getVisible() || source->aeloWorkspaceHidden() || source->isMinimized())
                continue;
            const bool focus = card->instance() == m->hovered || card->hasFocus();
            if ((pass == 0 && !focus) || (pass == 1 && m->cache->find(*source)))
                continue;
            const F64 fresh = focus ? now - .1 : 0.;
            if (const auto *frame = m->cache->find(*source); frame && frame->captured >= fresh)
                continue;
            if (Providers::media(*source))
            {
                card->bind(card->instance());
                continue;
            }
            if (gFocusMgr.getMouseCapture() ||
                (AeloBackgroundBudget::admitThumbnail && !AeloBackgroundBudget::admitThumbnail()))
                return;
            const auto rect = source->calcScreenRect();
            const auto &scale = LLUI::getScaleFactor();
            const F64 begin = LLTimer::getElapsedSeconds();
            const auto *captured =
                m->cache->refresh(*source, rect, ll_round(card->getRect().getWidth() * scale.mV[VX]),
                                  ll_round((card->getRect().getHeight() - 104) * scale.mV[VY]), fresh, [source] {
                                      if (gFloaterView)
                                          gFloaterView->aeloDrawPreview(source);
                                  });
            // An oversized/unavailable first window cannot starve every other
            // card. Back off this slot while continuing bounded cold-cache fill.
            m->captureRetry[slot] = captured ? 0. : now + 2.;
            const auto cost = LLTimer::getElapsedSeconds() - begin;
            if (AeloBackgroundBudget::recordThumbnail)
                AeloBackgroundBudget::recordThumbnail(cost);
            if (cost > .004)
                m->captureBlockedUntil = now + 1.;
            else if (AeloOriginMotion::adaptive)
                m->captureBlockedUntil = now + .25;
            return; // The shared service and this owner each admit at most one capture.
        }
}
const AeloMotionRender::Frame *Overview::cached(const std::string &id) const
{
    auto *d = document();
    auto *i = d ? findInstance(*d, id) : nullptr;
    return i && i->handle.get() && m->cache ? m->cache->find(*i->handle.get()) : nullptr;
}
void Overview::hoverCard(const std::string &id)
{
    if (m->hovered != id)
        m->hovered = id;
}
void Overview::selectCard(const std::string &id, const LLRect &bounds)
{
    activate(id, bounds);
}
void Overview::manageMember(const std::string &id, const std::string &target)
{
    auto *d = document();
    if (!d)
        return;
    m->member = id;
    auto *choices = getChild<LLComboBox>("member_space");
    choices->clearRows();
    for (const auto &s : d->spaces)
        choices->add(s.name, LLSD(s.id));
    choices->setValue(target.empty() ? LLSD(d->selected) : LLSD(target));
    getChild<LLPanel>("member_editor")->setVisible(true);
    rebuild();
}
void Overview::dropCard(const std::string &id, S32 screenX, S32 screenY)
{
    auto *d = document();
    if (!d)
        return;
    for (const auto &h : m->chips)
        if (auto *chip = h.get(); chip && chip->calcScreenRect().pointInRect(screenX, screenY))
        {
            const auto target = chip->getName().substr(6);
            manageMember(id, target);
            return;
        }
    for (std::size_t n = 0; n < m->cards.size(); ++n)
        if (auto *card = m->cards[n].get();
            card && card->getVisible() && card->calcScreenRect().pointInRect(screenX, screenY))
        {
            reorderWindow(id, std::size_t(m->page * m->perPage) + n);
            return;
        }
    rebuild();
}
bool Overview::handleKeyHere(KEY key, MASK mask)
{
    if (key == KEY_ESCAPE)
    {
        if (getChild<LLPanel>("editor")->getVisible() || getChild<LLPanel>("member_editor")->getVisible() ||
            getChild<LLPanel>("shortcut_editor")->getVisible())
        {
            getChild<LLPanel>("editor")->setVisible(false);
            getChild<LLPanel>("member_editor")->setVisible(false);
            getChild<LLPanel>("shortcut_editor")->setVisible(false);
            rebuild();
            return true;
        }
        cancelSwitch();
        closeFloater();
        return true;
    }
    if (mask == MASK_NONE && (key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN))
    {
        const auto grid = RPSpacesPolicy::overview(m->area.getWidth(), m->area.getHeight(), S32(m->visible.size()));
        const int delta = key == KEY_LEFT ? -1 : key == KEY_RIGHT ? 1 : key == KEY_UP ? -grid.columns : grid.columns;
        m->selected = llclamp(m->selected + delta, 0, grid.perPage - 1);
        if (auto *card = m->cards[std::size_t(m->selected)].get())
            card->setFocus(true);
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}
bool Overview::handleUnicodeCharHere(llwchar character)
{
    if (character >= 32)
    {
        auto *search = getChild<LLLineEditor>("find");
        if (!search->hasFocus())
        {
            search->setFocus(true);
            return search->handleUnicodeCharHere(character);
        }
    }
    return LLFloater::handleUnicodeCharHere(character);
}
bool Card::postBuild()
{
    getChild<LLButton>("pin")->setClickedCallback([this](LLUICtrl *, const LLSD &) { pin(mInstance); });
    getChild<LLButton>("minimize")->setClickedCallback([this](LLUICtrl *, const LLSD &) { minimize(mInstance); });
    getChild<LLButton>("close_window")->setClickedCallback([this](LLUICtrl *, const LLSD &) { close(mInstance); });
    getChild<LLButton>("membership")->setClickedCallback([this](LLUICtrl *, const LLSD &) {
        if (auto *ui = parentOverview())
            ui->manageMember(mInstance);
    });
    return true;
}
void Card::bind(const std::string &id)
{
    if (!hasMouseCapture())
        mDragging = mMoved = false;
    mInstance = id;
    auto *d = document();
    auto *item = d ? findInstance(*d, id) : nullptr;
    if (!item)
        return;
    auto *w = item->handle.get();
    mMedia = w && Providers::media(*w);
    if (w)
    {
        item->title = w->getCurrentTitle();
        item->layoutOnly = !Providers::supports(*w);
    }
    auto title = item->title;
    if (title.empty() || title == item->registry)
    {
        title = item->registry;
        if (title.starts_with("aelo_"))
            title.erase(0, 5);
        else if (title.starts_with("aurexa_"))
            title.erase(0, 7);
        std::replace(title.begin(), title.end(), '_', ' ');
        if (!title.empty())
            title.front() = char(std::toupper(static_cast<unsigned char>(title.front())));
    }
    text(*this, "window_title", title);
    getChild<LLIconCtrl>("window_icon")
        ->setValue(item->registry.find("inventory") != std::string::npos ? LLSD("Command_Inventory_Icon")
                   : item->registry.find("im_") == 0                     ? LLSD("Command_Chat_Icon")
                                                                         : LLSD("Command_Preferences_Icon"));
    text(*this, "window_hint", w ? Providers::hint(*w) : "Closed · Layout only");
    getChild<LLButton>("pin")->setLabel(item->pinned ? std::string("Unpin") : std::string("Pin"));
    getChild<LLButton>("minimize")->setLabel(w && w->isMinimized() ? std::string("Restore") : std::string("Minimize"));
    getChild<LLButton>("minimize")->setEnabled(w != nullptr);
    getChild<LLButton>("close_window")->setEnabled(w != nullptr);
    getChild<LLButton>("minimize")->setVisible(advancedOptions);
    getChild<LLButton>("membership")->setVisible(advancedOptions);
}
void Card::draw()
{
    const auto &token = AeloAppearance::tokens;
    const auto box = getLocalRect();
    if (AeloNativePremium::isSignature(AurexaGlass::premiumStyle()))
        AeloRPDraw::card(box, hasFocus(), 8.f); // the theme's own sheet
    else
        AeloAppearance::surface(box, AeloAppearance::Material::Popover, 1.f, hasFocus(), 8.f);
    const LLRect well(12, box.getHeight() - 78, box.getWidth() - 12, 42);
    bool painted = false;
    if (!mMedia)
        if (auto *ui = parentOverview())
            if (const auto *frame = ui->cached(mInstance))
            {
                LLRect screen;
                localRectToScreen(well, &screen);
                const F32 scale = llmin(F32(screen.getWidth()) / frame->rect.getWidth(),
                                        F32(screen.getHeight()) / frame->rect.getHeight());
                const S32 width = ll_round(frame->rect.getWidth() * scale),
                          height = ll_round(frame->rect.getHeight() * scale);
                const LLRect target(screen.getCenterX() - width / 2, screen.getCenterY() + (height + 1) / 2,
                                    screen.getCenterX() + (width + 1) / 2, screen.getCenterY() - height / 2);
                auto pose = AeloOriginMotion::fit(frame->rect, target);
                pose.alpha = 1.f;
                AeloMotionRender::composite(*frame, pose);
                painted = true;
            }
    auto *d = document();
    auto *item = d ? findInstance(*d, mInstance) : nullptr;
    auto *source = item ? item->handle.get() : nullptr;
    getChild<LLTextBox>("placeholder")->setVisible(!painted);
    if (!painted)
    {
        AeloAppearance::shape(well, 5.f, AurexaProfileDraw::mix(token.surface, token.ink, .04f));
        text(*this, "placeholder",
             !source                 ? std::string("Closed window · select to restore where supported")
             : source->isMinimized() ? std::string("Minimized · select to restore")
             : mMedia                ? std::string("Media · preview unavailable")
                                     : std::string("Cached preview pending"));
    }
    LLView::draw();
}
bool Card::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (y < 36)
        return LLFloater::handleMouseDown(x, y, mask);
    localPointToScreen(x, y, &mLastX, &mLastY);
    mDragging = true;
    mMoved = false;
    gFocusMgr.setMouseCapture(this);
    setFocus(true);
    return true;
}
bool Card::handleHover(S32 x, S32 y, MASK mask)
{
    if (auto *ui = parentOverview())
        ui->hoverCard(mInstance);
    if (mDragging)
    {
        S32 sx = 0, sy = 0;
        localPointToScreen(x, y, &sx, &sy);
        const S32 dx = sx - mLastX, dy = sy - mLastY;
        if (mMoved || std::abs(dx) + std::abs(dy) > 5)
        {
            mMoved = true;
            translate(dx, dy);
            mLastX = sx;
            mLastY = sy;
        }
        return true;
    }
    return LLFloater::handleHover(x, y, mask);
}
bool Card::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (!mDragging)
        return LLFloater::handleMouseUp(x, y, mask);
    mDragging = false;
    gFocusMgr.setMouseCapture(nullptr);
    S32 sx = 0, sy = 0;
    localPointToScreen(x, y, &sx, &sy);
    if (auto *ui = parentOverview())
    {
        if (mMoved)
            ui->dropCard(mInstance, sx, sy);
        else
            ui->selectCard(mInstance, calcScreenRect());
    }
    return true;
}
bool Card::handleKeyHere(KEY key, MASK mask)
{
    if (key == KEY_RETURN && mask == MASK_NONE)
    {
        if (auto *ui = parentOverview())
            ui->selectCard(mInstance, calcScreenRect());
        return true;
    }
    if (auto *ui = parentOverview();
        ui && (key == KEY_ESCAPE || key == KEY_LEFT || key == KEY_RIGHT || key == KEY_UP || key == KEY_DOWN))
        return ui->handleKeyHere(key, mask);
    return LLFloater::handleKeyHere(key, mask);
}
bool Card::handleUnicodeCharHere(llwchar character)
{
    if (auto *ui = parentOverview())
        return ui->handleUnicodeCharHere(character);
    return false;
}
} // namespace RPSpaces
