/** The Animation Override window: one page for everything, and a small strip for
 * when it should stay out of the way. Included by llaurexaao.cpp.
 * SPDX-License-Identifier: LGPL-2.1-only */

namespace AeloAOWindow
{
namespace
{
using AeloAOView::Box;

LLRect rect(const Box& box) { return LLRect(box.l, box.t, box.r, box.b); }
LLColor4 ink(LLColor4 color, F32 alpha) { color.mV[VALPHA] *= alpha; return color; }

// Line shapes on a 24-point grid.
const char* const kBefore = "path:14.5,6 8.5,12 14.5,18";
const char* const kAfter = "path:9.5,6 15.5,12 9.5,18";
const char* const kPlus = "path:12,5 12,19|5,12 19,12";
const char* const kMinus = "path:5,12 19,12";
const char* const kCross = "path:6,6 18,18|18,6 6,18";
const char* const kShuffle = "path:3,7 7,7 17,17 21,17|18,14 21,17 18,20|3,17 7,17 9.5,14.5|14.5,9.5 17,7 21,7|18,4 21,7 18,10";
const char* const kSmaller = "path:4,10 10,10 10,4|20,14 14,14 14,20|10,10 4,4|14,14 20,20";
const char* const kBigger = "path:10,4 4,4 4,10|14,20 20,20 20,14|4,4 10,10|20,20 14,14";

std::vector<std::string> setNames()
{
    std::vector<std::string> names;
    const LLSD& sets = LLAurexaAO::instance().sets();
    if (sets.isMap()) for (const auto& entry : llsd::inMap(sets)) names.push_back(entry.first);
    return names;
}

class Board final : public LLPanel
{
public:
    Board() : LLPanel(LLPanel::Params()) { setMouseOpaque(false); }

    std::string movement = "Standing";
    std::vector<std::string> labels;       // the chosen movement's animations, as the engine names them
    LLLineEditor* namer = nullptr;         // where a new set gets its name
    AeloMotion::Spring morph;              // 0 the full window, 1 the compact one
    bool compact = false, stale = true;
    F64 dropSeen = -1.;                    // when an animation was last held over the list

    // Where animations from the inventory can be let go. Nowhere on the strip.
    Box dropBox() const { return compact || morph.value != 0.f ? Box{} : AeloAOView::full({}, 0, movement).card; }
    void endNaming();

    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override { return handleMouseDown(x, y, mask); }
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleScrollHWheel(S32 x, S32 y, S32 clicks) override;
    bool handleToolTip(S32 x, S32 y, MASK mask) override;

private:
    // A place that answers the pointer. One without a click only has something to say.
    struct Hit { Box box; int id = 0; std::string tip; std::function<void()> click; };

    void drawFull(LLAurexaAO& ao, F32 alpha, bool live);
    void drawCompact(LLAurexaAO& ao, F32 alpha, bool live);
    void hit(const Box& box, int id, const std::string& tip, std::function<void()> click, bool first = false);
    F32 glow(int id) const;
    void key(const Box& box, int id, const char* shape, const std::string& tip, bool enabled, F32 alpha,
        std::function<void()> click, bool first = false);
    void textKey(const Box& box, int id, const std::string& label, const std::string& tip, bool enabled, F32 alpha,
        std::function<void()> click);
    void option(const Box& row, int id, const void* who, const std::string& label, const std::string& hint, bool on,
        bool enabled, F32 alpha, int textRight, std::function<void()> click);
    void bars(int x, int y, F32 alpha) const;
    void choose(const std::string& state);
    void setCompact(bool value);
    void beginNaming();
    static void flip(int what, int step = 0);
    static void turnSet(int step);

    AeloRPDraw::Colors mC;
    std::vector<Hit> mHits;
    std::map<int, AeloMotion::Spring> mGlow;
    AeloMotion::Spring mChipAt, mPillAt, mPillWide, mMoveAt, mScrollAt, mListIn;
    F32 mChipTo = 0.f, mScrollTo = 0.f;
    std::string mShownSet;
    Box mChips, mNamerBox;
    int mMostScroll = 0, mMostChips = 0, mHot = 0;
    LLCoordGL mMouse;
    F64 mHoverSeen = -1., mSeconds = 0.;
    bool mNaming = false, mLive = false, mFullLive = false, mPlaced = false;
    char mWho[5] = {};                     // one address per switch, so each glides on its own
};

void Board::hit(const Box& box, int id, const std::string& tip, std::function<void()> click, bool first)
{
    if (!mLive || box.empty()) return;
    Hit made{box, id, tip, std::move(click)};
    if (first) mHits.insert(mHits.begin(), std::move(made));
    else mHits.push_back(std::move(made));
}

F32 Board::glow(int id) const
{
    const auto found = mGlow.find(id);
    return found == mGlow.end() ? 0.f : AeloAOView::unit(found->second.value);
}

void Board::key(const Box& box, int id, const char* shape, const std::string& tip, bool enabled, F32 alpha,
    std::function<void()> click, bool first)
{
    const LLRect area = rect(box);
    const F32 lit = enabled ? glow(id) : 0.f;
    if (lit > .01f) AeloRPDraw::rounded(area, 9.f, ink(mC.text, .1f * lit * alpha), ink(mC.text, .1f * lit * alpha));
    AeloRPDraw::icon(std::string(shape), LLRect(area.getCenterX() - 9, area.getCenterY() + 9, area.getCenterX() + 9, area.getCenterY() - 9),
        ink(enabled ? mC.text : mC.muted, (enabled ? 1.f : .45f) * alpha));
    hit(box, id, tip, enabled ? std::move(click) : std::function<void()>(), first);
}

void Board::textKey(const Box& box, int id, const std::string& label, const std::string& tip, bool enabled, F32 alpha,
    std::function<void()> click)
{
    const LLColor4 fill = ink(mC.text, (.07f + .07f * (enabled ? glow(id) : 0.f)) * alpha);
    AeloRPDraw::rounded(rect(box), 9.f, fill, fill);
    AeloRPDraw::text(label, box.cx(), box.cy(), ink(enabled ? mC.text : mC.muted, alpha), false, box.w() - 12, 1);
    hit(box, id, tip, enabled ? std::move(click) : std::function<void()>());
}

void Board::option(const Box& row, int id, const void* who, const std::string& label, const std::string& hint, bool on,
    bool enabled, F32 alpha, int textRight, std::function<void()> click)
{
    const F32 lit = enabled ? glow(id) : 0.f;
    if (lit > .01f) AeloRPDraw::rounded(rect(row), 9.f, ink(mC.text, .05f * lit * alpha), ink(mC.text, .05f * lit * alpha));
    const int room = textRight - row.l - 16;
    AeloRPDraw::text(label, row.l + 8, row.cy() + 8, ink(enabled ? mC.text : mC.muted, alpha), false, room);
    AeloRPDraw::text(hint, row.l + 8, row.cy() - 9, ink(mC.muted, alpha), false, room);
    AeloRPDraw::toggle(who, LLRect(row.r - 48, row.cy() + 11, row.r - 8, row.cy() - 11), on, alpha * (enabled ? 1.f : .45f));
    hit(row, id, std::string(), enabled ? std::move(click) : std::function<void()>());
}

// Three small bars that move while an animation plays.
void Board::bars(int x, int y, F32 alpha) const
{
    for (int i = 0; i < 3; ++i)
    {
        const F32 wave = AeloMotion::reduced() ? .35f + .25f * i : .5f + .5f * std::sin(F32(mSeconds) * (5.f + 1.3f * i) + 1.7f * i);
        const int tall = 4 + int(std::lround(8.f * wave));
        gl_rect_2d(x - 6 + i * 5, y - 6 + tall, x - 3 + i * 5, y - 6, ink(mC.accent, alpha));
    }
}

void Board::choose(const std::string& state)
{
    if (state == movement) return;
    movement = state;
    stale = true;
    mScrollTo = 0.f;
    mScrollAt.snap(0.f);
    mListIn.snap(0.f);       // its animations fade in
}

void Board::setCompact(bool value)
{
    endNaming();
    compact = value;
    gSavedSettings.setBOOL("AeloAOCompact", value);
}

void Board::beginNaming()
{
    if (!namer || mNamerBox.empty()) return;
    mNaming = true;
    namer->setShape(rect(mNamerBox));
    namer->setText(LLStringUtil::null);
    namer->setVisible(true);
    namer->setFocus(true);
}

void Board::endNaming()
{
    if (!mNaming) return;
    mNaming = false;
    if (namer) namer->setVisible(false);
}

// The switches of the set in use. The engine takes all four together.
void Board::flip(int what, int step)
{
    auto& ao = LLAurexaAO::instance();
    const LLSD& set = ao.currentSet();
    bool cycle = set["cycle"].asBoolean(), random = set["random"].asBoolean(), sits = set["sits"].asBoolean();
    F32 seconds = llclamp(F32(set["seconds"].asReal()), 5.f, 300.f);
    if (what == 0) cycle = !cycle;
    else if (what == 1) random = !random;
    else if (what == 2) sits = !sits;
    else seconds = F32(AeloAOView::stepSeconds(seconds, step));
    ao.setOptions(cycle, seconds, sits, random);
}

void Board::turnSet(int step)
{
    auto& ao = LLAurexaAO::instance();
    const auto names = setNames();
    const auto found = std::find(names.begin(), names.end(), ao.setName());
    const int next = AeloAOView::turn(found == names.end() ? 0 : int(found - names.begin()), int(names.size()), step);
    if (next >= 0) ao.selectSet(names[next]);
}

void Board::draw()
{
    auto& ao = LLAurexaAO::instance();
    mC = AeloRPDraw::colors();
    mHits.clear();
    mSeconds = LLFrameTimer::getElapsedSeconds();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F32 at = AeloAOView::unit(morph.value);
    mFullLive = false;
    {
        // Both layouts hang from the window's top left corner while it changes size.
        LLLocalClipRect clip(getLocalRect());
        if (const F32 alpha = AeloAOView::fullAlpha(at); alpha > 0.f)
        {
            LLUI::pushMatrix();
            LLUI::translate(0.f, F32(H - AeloAOView::kFullH));
            drawFull(ao, alpha, W == AeloAOView::kFullW && H == AeloAOView::kFullH);
            LLUI::popMatrix();
        }
        if (const F32 alpha = AeloAOView::compactAlpha(at); alpha > 0.f)
        {
            LLUI::pushMatrix();
            LLUI::translate(0.f, F32(H - AeloAOView::kCompactH));
            drawCompact(ao, alpha, W == AeloAOView::kCompactW && H == AeloAOView::kCompactH);
            LLUI::popMatrix();
        }
    }
    // What the pointer is on lights up, and what it left goes out.
    mHot = 0;
    if (mSeconds - mHoverSeen < .15)
        for (const auto& place : mHits) if (place.box.has(mMouse.mX, mMouse.mY)) { mHot = place.id; break; }
    if (mHot) mGlow.try_emplace(mHot);
    for (auto it = mGlow.begin(); it != mGlow.end();)
    {
        AeloMotion::step(it->second, it->first == mHot ? 1.f : 0.f, AeloMotion::snappy);
        if (it->first != mHot && it->second.value < .01f) it = mGlow.erase(it);
        else ++it;
    }
    LLPanel::draw();
}

void Board::drawFull(LLAurexaAO& ao, F32 a, bool live)
{
    using namespace AeloAOView;
    const auto& c = mC;
    mLive = mFullLive = live;
    const bool can = ao.writable(), on = ao.enabled();
    const auto names = setNames();
    const std::string active = ao.setName();
    std::vector<int> wide;
    for (const auto& name : names) wide.push_back(llmin(170, AeloRPDraw::textWidth(name, true) + 26));

    // The row of sets scrolls, and brings the set in use into view when it changes.
    const Full still = full(wide, 0, movement);
    mMostChips = llmax(0, still.chipsWide - still.view.w());
    int chosenSet = -1;
    for (size_t i = 0; i < names.size(); ++i) if (names[i] == active) chosenSet = int(i);
    if (active != mShownSet)
    {
        mShownSet = active;
        if (chosenSet >= 0)
            mChipTo = F32(reveal(int(mChipTo), still.chips[chosenSet].l - still.view.l, still.chips[chosenSet].r - still.view.l,
                still.view.w(), mMostChips));
    }
    mChipTo = llclamp(mChipTo, 0.f, F32(mMostChips));
    AeloMotion::step(mChipAt, mChipTo, AeloMotion::snappy);
    const Full f = full(wide, int(std::lround(mChipAt.value)), movement);
    mChips = f.sets;     // the whole row: its label and new-set key too
    mNamerBox = {llmax(f.view.l, f.add.l - 228), f.sets.b, f.add.l - 8, f.sets.t};

    // Header
    AeloRPDraw::icon(AeloIcons::Icon::Animation, LLRect(16, kFullH - 16, 36, kFullH - 36), ink(c.text, a));
    AeloRPDraw::text("Animation Override", 44, kFullH - 26, ink(c.text, a), true, 300, 0, false);
    key(f.compact, 4, kSmaller, "Compact view", true, a, [this] { setCompact(true); });

    // On or off, and what plays now
    AeloRPDraw::card(rect(f.hero), false, 14.f, a);
    AeloRPDraw::toggle(&mWho[0], rect(f.power), on, a * (can ? 1.f : .45f));
    hit(f.power, 1, on ? "Turn your animations off" : "Turn your animations on",
        can ? [] { auto& engine = LLAurexaAO::instance(); engine.setEnabled(!engine.enabled()); } : std::function<void()>());
    const auto* current = sNow.item.notNull() ? ao.resolve(sNow.item) : nullptr;
    const std::string title = !ao.ready() ? "Animation Override" : on ? "Your animations are on" : "Your animations are off";
    const std::string line = on && current && !sNow.state.empty() ? sNow.state + " \xC2\xB7 " + current->getName() : tidy(ao.status());
    AeloRPDraw::text(title, f.words.l, f.words.cy() + 9, ink(c.text, a), true, f.words.w(), 0, false);
    AeloRPDraw::text(line, f.words.l, f.words.cy() - 10, ink(c.muted, a), false, f.words.w());
    hit(f.words, 30, ao.status(), {});
    const bool several = can && ao.choiceCount("Standing") > 1;
    key(f.previous, 2, kBefore, "The stand before", several, a, [] { LLAurexaAO::instance().nextStand(true); });
    key(f.next, 3, kAfter, "The next stand", several, a, [] { LLAurexaAO::instance().nextStand(); });

    // Sets
    AeloRPDraw::text("SET", f.sets.l, f.sets.cy(), ink(c.muted, a), true, 34);
    {
        LLLocalClipRect clip(rect(f.view));
        if (chosenSet >= 0)
        {
            // The colour of the set in use slides over to it.
            const F32 middle = F32(still.chips[chosenSet].cx()), across = F32(wide[chosenSet]);
            if (!mPlaced) { mPillAt.snap(middle); mPillWide.snap(across); }
            AeloMotion::step(mPillAt, middle, AeloMotion::snappy);
            AeloMotion::step(mPillWide, across, AeloMotion::snappy);
            const int pw = int(std::lround(mPillWide.value)), pl = int(std::lround(mPillAt.value - mChipAt.value)) - pw / 2;
            AeloRPDraw::rounded(LLRect(pl, f.sets.t - 2, pl + pw, f.sets.b + 2), 13.f, ink(c.accent, a), ink(c.accent, a));
        }
        for (size_t i = 0; i < names.size(); ++i)
        {
            const Box& chip = f.chips[i];
            if (chip.r <= f.view.l || chip.l >= f.view.r) continue;
            const bool chosen = int(i) == chosenSet;
            const int id = 100 + int(i);
            if (!chosen)
            {
                const LLColor4 fill = ink(c.text, (.06f + .07f * glow(id)) * a);
                AeloRPDraw::rounded(rect(chip), 13.f, fill, fill);
            }
            AeloRPDraw::text(names[i], chip.cx(), chip.cy(), ink(chosen ? c.on : c.text, a), chosen, chip.w() - 16, 1);
            const Box seen{llmax(chip.l, f.view.l), chip.b, llmin(chip.r, f.view.r), chip.t};
            if (!mNaming)
                hit(seen, id, chosen ? "The set in use" : "Use this set",
                    can && !chosen ? [name = names[i]] { LLAurexaAO::instance().selectSet(name); } : std::function<void()>());
        }
    }
    if (mNaming) key(f.add, 5, kCross, "Never mind", true, a, [this] { endNaming(); });
    else key(f.add, 5, kPlus, "Make a new set", can && names.size() < 32, a, [this] { beginNaming(); });

    // Movements. The colour of the open one slides over to it.
    const int opened = llmax(0, indexOf(movement));
    const F32 goal = F32(f.moves[opened].cy());
    if (!mPlaced) mMoveAt.snap(goal);
    AeloMotion::step(mMoveAt, goal, AeloMotion::snappy);
    const int lane = int(std::lround(mMoveAt.value));
    AeloRPDraw::rounded(LLRect(f.moves[0].l, lane + kMove / 2 + 1, f.moves[0].r, lane - kMove / 2), 8.f, ink(c.soft, a), ink(c.soft, a));
    const F32 beat = AeloMotion::reduced() ? 1.f : .7f + .3f * std::sin(F32(mSeconds) * 3.2f);
    for (int i = 0; i < int(movements.size()); ++i)
    {
        const Box& row = f.moves[i];
        const std::string state = movements[i].state;
        const int id = 200 + i, filled = int(ao.rows(state).size());
        const bool chosen = i == opened, happening = on && sNow.state == state;
        if (!chosen && glow(id) > .01f)
        {
            const LLColor4 fill = ink(c.text, .06f * glow(id) * a);
            AeloRPDraw::rounded(rect(row), 8.f, fill, fill);
        }
        // A dot marks the movement your avatar is in right now.
        if (happening) AurexaProfileDraw::ellipse(LLRect(row.l + 8, row.cy() + 3, row.l + 14, row.cy() - 3), ink(c.accent, a * beat));
        AeloRPDraw::text(state, row.l + 22, row.cy(), ink(chosen || filled ? c.text : c.muted, a), chosen, row.w() - 60);
        if (filled) AeloRPDraw::text(llformat("%d", filled), row.r - 10, row.cy(), ink(c.muted, a), false, 30, 2);
        hit(row, id, std::string(), [this, state] { choose(state); });
    }

    // The open movement's animations
    const bool dropping = mSeconds - dropSeen < .25;
    AeloRPDraw::card(rect(f.card), dropping, 14.f, a);
    std::vector<LLUUID> ids;
    if (const LLSD& rows = ao.rows(movement); rows.isArray())
        for (const auto& row : llsd::inArray(rows)) ids.push_back(row.asUUID());
    const int count = int(ids.size());
    std::vector<const LLViewerInventoryItem*> items(ids.size(), nullptr);
    bool broken = false;
    for (int i = 0; i < count; ++i) { items[i] = ao.resolve(ids[i]); broken = broken || !items[i]; }
    AeloRPDraw::text(movement, f.card.l + 14, f.card.t - 20, ink(c.text, a), true, 170, 0, false);
    const std::string amount = !count ? "No animations yet" : count == 1 ? "1 animation" : llformat("%d animations", count);
    AeloRPDraw::text(amount, f.card.l + 24 + llmin(170, AeloRPDraw::textWidth(movement, true, false)), f.card.t - 21, ink(c.muted, a), false, 120);
    key(f.shuffle, 6, kShuffle, "Pick a different one now", can && ao.choiceCount(movement) > 1, a,
        [this] { LLAurexaAO::instance().randomize(movement); });
    if (broken)
        textKey(f.retry, 7, "Look again", "Ask your inventory for these animations again", ao.ready(), a,
            [this] { LLAurexaAO::instance().retryLinks(movement); stale = true; });

    mMostScroll = mostScroll(count, f.list);
    mScrollTo = llclamp(mScrollTo, 0.f, F32(mMostScroll));
    AeloMotion::step(mScrollAt, mScrollTo, AeloMotion::snappy);
    const int scroll = int(std::lround(llclamp(mScrollAt.value, 0.f, F32(mMostScroll))));
    AeloMotion::step(mListIn, 1.f, AeloMotion::gentle);
    const F32 arrived = unit(mListIn.value), la = a * arrived;
    const int lift = int(std::lround((1.f - arrived) * 8.f));
    if (!count)
    {
        const int cx = f.list.cx(), cy = f.list.cy() + 14 - lift;
        AeloRPDraw::icon(AeloIcons::Icon::Animation, LLRect(cx - 16, cy + 50, cx + 16, cy + 18), ink(c.muted, la));
        AeloRPDraw::text(dropping ? "Let go to add it" : "Drop animations here", cx, cy, ink(c.text, la), true, f.list.w() - 40, 1, false);
        AeloRPDraw::text("Drag them in from your inventory.", cx, cy - 20, ink(c.muted, la), false, f.list.w() - 40, 1);
        textKey(around(cx, cy - 52, 130, 28), 19, "Open inventory", std::string(), true, la, [] { LLFloaterReg::showInstance("inventory"); });
    }
    else if (int(labels.size()) == count)
    {
        LLLocalClipRect clip(rect(f.list));
        for (int i = 0; i < count; ++i)
        {
            Box row = rowBox(f.list, i, scroll);
            if (row.t <= f.list.b || row.b >= f.list.t) continue;
            const Box seen{row.l, llmax(row.b, f.list.b), row.r, llmin(row.t, f.list.t)};
            row.b -= lift;
            row.t -= lift;
            std::string label = labels[i];
            const bool plays = playing(label);
            const auto* item = items[i];
            const bool mine = item && sNow.item.notNull() && item->getUUID() == sNow.item;
            const int id = 1000 + i;
            const F32 lit = llmax(glow(id), glow(5000 + i));
            if (lit > .01f)
            {
                const LLColor4 fill = ink(c.text, .06f * lit * la);
                AeloRPDraw::rounded(LLRect(row.l + 2, row.t - 1, row.r - 2, row.b + 1), 8.f, fill, fill);
            }
            // Bars for the one playing, a dot for the one waiting its turn, a warning for one that is lost.
            const int mx = row.l + 15, my = row.cy();
            if (plays) bars(mx, my, la);
            else AurexaProfileDraw::ellipse(LLRect(mx - 3, my + 3, mx + 3, my - 3),
                ink(mine ? c.accent : item ? c.muted : c.warn, la * (mine || !item ? 1.f : .45f)));
            AeloRPDraw::text(label, row.l + 30, my, ink(item ? c.text : c.muted, la), plays, row.w() - 66);
            const Box away = removeKey(row);
            if (can && lit > .01f)
                AeloRPDraw::icon(std::string(kCross), LLRect(away.cx() - 7, away.cy() + 7, away.cx() + 7, away.cy() - 7),
                    ink(glow(5000 + i) > .5f ? c.text : c.muted, lit * la));
            const LLUUID entry = ids[i];
            if (can && away.t > f.list.b && away.b < f.list.t)
                hit({away.l, llmax(away.b, f.list.b), away.r, llmin(away.t, f.list.t)}, 5000 + i, "Take it out of this set",
                    [this, entry] { LLAurexaAO::instance().removeAnimation(movement, entry); stale = true; });
            hit(seen, id, !item ? label : plays ? "Playing now" : "Use this one",
                item && can && !plays ? [this, entry] { LLAurexaAO::instance().selectAnimation(movement, entry); stale = true; }
                                      : std::function<void()>());
        }
    }
    if (mMostScroll > 0)
    {
        const int tall = llmax(24, f.list.h() * f.list.h() / llmax(1, count * kRow));
        const int top = f.list.t - (f.list.h() - tall) * scroll / mMostScroll;
        AeloRPDraw::rounded(LLRect(f.card.r - 5, top, f.card.r - 2, top - tall), 1.5f, ink(c.text, .18f * a), ink(c.text, .18f * a));
    }
    if (dropping && count)
    {
        const std::string words = "Let go to add to " + movement;
        const Box note = around(f.list.cx(), f.list.b + 22, AeloRPDraw::textWidth(words, true) + 28, 28);
        AeloRPDraw::rounded(rect(note), 14.f, ink(c.accent, a), ink(c.accent, a));
        AeloRPDraw::text(words, note.cx(), note.cy(), ink(c.on, a), true, note.w() - 16, 1);
    }

    // The switches that belong to this movement
    const LLSD& set = ao.currentSet();
    if (!f.cycle.empty())
    {
        const bool cycle = set["cycle"].asBoolean();
        const int seconds = int(llclamp(F32(set["seconds"].asReal()), 5.f, 300.f));
        gl_rect_2d(f.card.l + 14, f.cycle.t + 4, f.card.r - 14, f.cycle.t + 3, ink(c.text, .08f * a));
        option(f.cycle, 8, &mWho[1], "Change stands on its own", "A new stand after this long", cycle, can, a, f.fewer.l, [] { flip(0); });
        key(f.fewer, 9, kMinus, "5 seconds less", can && cycle && seconds > 5, a, [] { flip(3, -1); }, true);
        AeloRPDraw::text(llformat("%d s", seconds), f.seconds.cx(), f.seconds.cy(), ink(cycle ? c.text : c.muted, a), true, f.seconds.w(), 1);
        key(f.more, 10, kPlus, "5 seconds more", can && cycle && seconds < 300, a, [] { flip(3, 1); }, true);
        option(f.random, 11, &mWho[2], "Random order", "The next stand is picked by chance", set["random"].asBoolean(), can && cycle, a,
            f.random.r - 52, [] { flip(1); });
    }
    if (!f.sits.empty())
    {
        const bool sits = set["sits"].asBoolean();
        gl_rect_2d(f.card.l + 14, f.sits.t + 4, f.card.r - 14, f.sits.t + 3, ink(c.text, .08f * a));
        option(f.sits, 12, &mWho[3], "Use my sits on furniture too", sits ? "Your sit plays instead of the furniture's" : "Off: furniture chooses your pose",
            sits, can, a, f.sits.r - 52, [] { flip(2); });
    }

    // Footer
    AeloRPDraw::text(ao.saveStatus(), f.status.l, f.status.cy(), ink(c.muted, a), false, f.status.w());
    hit(f.status, 31, ao.saveStatus(), {});
    textKey(f.bring, 14, ao.importing() ? "Bringing sets in\xE2\x80\xA6" : "Bring in from Firestorm",
        "Copies the sets saved under #Firestorm / #AO in your inventory", can && !ao.importing(), a,
        [] { LLAurexaAO::instance().importFirestorm(); });
    textKey(f.inventory, 13, "Inventory", "Open your inventory to drag animations in", true, a,
        [] { LLFloaterReg::showInstance("inventory"); });
    mPlaced = true;
}

void Board::drawCompact(LLAurexaAO& ao, F32 a, bool live)
{
    using namespace AeloAOView;
    const auto& c = mC;
    mLive = live;
    const Compact k = AeloAOView::compact();
    const bool can = ao.writable(), on = ao.enabled();
    AeloRPDraw::toggle(&mWho[4], rect(k.power), on, a * (can ? 1.f : .45f));
    hit(k.power, 1, on ? "Turn your animations off" : "Turn your animations on",
        can ? [] { auto& engine = LLAurexaAO::instance(); engine.setEnabled(!engine.enabled()); } : std::function<void()>());
    const auto* current = sNow.item.notNull() ? ao.resolve(sNow.item) : nullptr;
    const std::string title = !on ? "AO off" : sNow.state.empty() ? "AO on" : sNow.state;
    const std::string line = on && current ? current->getName() : tidy(ao.status());
    AeloRPDraw::text(title, k.words.l, k.words.cy() + 8, ink(c.text, a), true, k.words.w(), 0, false);
    AeloRPDraw::text(line, k.words.l, k.words.cy() - 9, ink(c.muted, a), false, k.words.w());
    hit(k.words, 30, ao.status(), {});
    key(k.expand, 15, kBigger, "Show everything", true, a, [this] { setCompact(false); });

    // The set in use, with a step to the one before and after
    const bool sets = can && ao.sets().size() > 1;
    const LLColor4 fill = ink(c.text, .07f * a);
    AeloRPDraw::rounded(LLRect(k.setBefore.l, k.set.t, k.setAfter.r, k.set.b), 9.f, fill, fill);
    key(k.setBefore, 16, kBefore, "The set before", sets, a, [] { turnSet(-1); });
    key(k.setAfter, 17, kAfter, "The next set", sets, a, [] { turnSet(1); });
    AeloRPDraw::text(ao.setName(), k.set.cx(), k.set.cy(), ink(c.text, a), true, k.set.w() - 8, 1);
    hit(k.set, 18, "The set in use", {});

    const bool several = can && ao.choiceCount("Standing") > 1;
    key(k.previous, 2, kBefore, "The stand before", several, a, [] { LLAurexaAO::instance().nextStand(true); });
    key(k.next, 3, kAfter, "The next stand", several, a, [] { LLAurexaAO::instance().nextStand(); });
    const std::string state = sNow.state.empty() ? "Standing" : sNow.state;
    key(k.shuffle, 6, kShuffle, "Pick a different one now", can && ao.choiceCount(state) > 1, a,
        [state] { LLAurexaAO::instance().randomize(state); });
}

bool Board::handleMouseDown(S32 x, S32 y, MASK mask)
{
    for (const auto& place : mHits) if (place.box.has(x, y))
    {
        // Words and keys that are off leave the click to the window, so it can still be dragged by them.
        if (!place.click) return false;
        const auto click = place.click;    // a click may change the very list it came from
        click();
        return true;
    }
    return false;
}

bool Board::handleHover(S32 x, S32 y, MASK mask)
{
    mMouse.set(x, y);
    mHoverSeen = LLFrameTimer::getElapsedSeconds();
    for (const auto& place : mHits) if (place.box.has(x, y))
    {
        if (!place.click) return false;
        getWindow()->setCursor(UI_CURSOR_HAND);
        return true;
    }
    return false;
}

bool Board::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (!mFullLive || !clicks) return false;
    // Over the row of sets, a row longer than its space slides along.
    if (mChips.has(x, y) && mMostChips > 0)
    {
        mChipTo = llclamp(mChipTo + 60.f * clicks, 0.f, F32(mMostChips));
        return true;
    }
    // Anywhere else the wheel moves the list of animations. It is the one
    // thing here that scrolls, so the pointer need not be on its rows: the
    // thin bar beside them, the title above and the switches below count too.
    if (mMostScroll > 0)
    {
        mScrollTo = llclamp(mScrollTo + 45.f * clicks, 0.f, F32(mMostScroll));
        return true;
    }
    return false;
}

bool Board::handleScrollHWheel(S32 x, S32 y, S32 clicks)
{
    // A sideways swipe on a trackpad slides the row of sets.
    if (!mFullLive || !clicks || !mChips.has(x, y) || mMostChips <= 0) return false;
    mChipTo = llclamp(mChipTo + 60.f * clicks, 0.f, F32(mMostChips));
    return true;
}

bool Board::handleToolTip(S32 x, S32 y, MASK mask)
{
    for (const auto& place : mHits) if (place.box.has(x, y))
    {
        if (place.tip.empty()) return false;
        LLRect sticky;
        localRectToScreen(rect(place.box), &sticky);
        LLToolTipMgr::instance().show(LLToolTip::Params().message(place.tip).sticky_rect(sticky));
        return true;
    }
    return false;
}

Board* boardOf(const LLFloater* window) { return window->findChild<Board>("board", false); }

// The window takes the size its layout is at. Changing over, it grows and
// shrinks from its top left corner, where its switch stays under the pointer.
void fit(LLFloater* window, const Board& board, bool fromTop)
{
    const auto size = AeloAOView::size(board.morph.value);
    LLRect shape = window->getRect();
    if (shape.getWidth() == size.w && shape.getHeight() == size.h) return;
    if (fromTop) shape.setLeftTopAndSize(shape.mLeft, shape.mTop, size.w, size.h);
    else shape.setOriginAndSize(shape.mLeft, shape.mBottom, size.w, size.h);
    // Told as the person's own move, so the window remembers where it now stands.
    window->setShape(shape, fromTop);
}
}
}

bool LLFloaterAurexaAO::postBuild()
{
    setBackgroundVisible(false);
    auto* board = new AeloAOWindow::Board;
    board->setName(std::string("board"));
    board->setShape(getLocalRect());
    board->setFollowsAll();
    addChild(board);
    auto* namer = getChild<LLLineEditor>("set_name");
    board->namer = namer;
    namer->setVisible(false);
    sendChildToFront(namer);
    const LLHandle<LLPanel> handle = board->getHandle();
    namer->setCommitCallback([this, handle, namer](LLUICtrl*, const LLSD&)
    {
        LLAurexaAO::instance().createSet(namer->getText());
        if (auto* shown = static_cast<AeloAOWindow::Board*>(handle.get())) shown->endNaming();
        refresh();
    });
    namer->setFocusLostCallback([handle](LLFocusableElement*)
    {
        if (auto* shown = static_cast<AeloAOWindow::Board*>(handle.get())) shown->endNaming();
    });
    mBuilt = true;
    refresh();
    return true;
}

std::string LLFloaterAurexaAO::selectedState() const
{
    const auto* board = AeloAOWindow::boardOf(this);
    return board ? board->movement : std::string("Standing");
}

void LLFloaterAurexaAO::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    LLAurexaAO::instance().tick();
    if (auto* board = AeloAOWindow::boardOf(this))
    {
        // It opens the way it was left: everything, or the small strip. It was
        // put away at that size, so its bottom left corner is where it stood.
        board->compact = gSavedSettings.getBOOL("AeloAOCompact");
        board->morph.snap(board->compact ? 1.f : 0.f);
        AeloAOWindow::fit(this, *board, false);
    }
    refresh();
    // Keep saved positions visible after a screen/resolution change.
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
}

void LLFloaterAurexaAO::draw()
{
    auto* board = mBuilt ? AeloAOWindow::boardOf(this) : nullptr;
    if (!board || isMinimized()) { LLFloater::draw(); return; }
    auto& ao = LLAurexaAO::instance();
    if (ao.revision() != mRevision) refresh();
    else if (board->stale || LLFrameTimer::getTotalSeconds() >= mNextLinks) refreshLinks(board->stale);

    // Between everything and the strip the window glides.
    const F32 goal = board->compact ? 1.f : 0.f;
    if (board->morph.value != goal)
    {
        AeloMotion::step(board->morph, goal, AeloMotion::gentle);
        if (board->morph.settled(goal)) board->morph.snap(goal);
        AeloAOWindow::fit(this, *board, true);
        if (board->morph.value == goal && gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    }

    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const F32 full = AeloAOView::fullAlpha(board->morph.value);
    AeloCloseKey::place(this, LLRect(W - 40, H - 12, W - 12, H - 40));
    AeloRPDraw::Header header;
    if (full > 0.f) header = {AeloAOView::kHeader + 1, 44 + AeloRPDraw::textWidth("Animation Override", true, false), W - 72};
    if (!AeloRPDraw::window(this, 14.f, header) && full > 0.f)
        gl_rect_2d(1, H - AeloAOView::kHeader, W - 1, H - AeloAOView::kHeader - 1, AeloAOWindow::ink(c.text, .08f * full));
    LLFloater::draw();
    if (auto* close = findChild<LLButton>("llfloater_close_btn"); close && close->getVisible())
    {
        const auto& b = close->getRect();
        if (AeloRPDraw::hovered(this, close)) AeloRPDraw::rounded(b, 8.f, c.text % .1f, c.text % .1f);
        AeloRPDraw::icon("close", LLRect(b.getCenterX() - 8, b.getCenterY() + 8, b.getCenterX() + 8, b.getCenterY() - 8), c.text, 2.f);
    }
}

void LLFloaterAurexaAO::refresh()
{
    if (!mBuilt) return;
    mRevision = LLAurexaAO::instance().revision();
    updateActions();
    refreshLinks(true);
}

void LLFloaterAurexaAO::refreshLinks(bool force)
{
    auto* board = AeloAOWindow::boardOf(this);
    if (!board) return;
    auto& ao = LLAurexaAO::instance();
    const auto state = selectedState();
    ao.refreshLinks(state);
    mNextLinks = LLFrameTimer::getTotalSeconds() + .25;
    std::vector<std::string> names;
    const auto& rows = ao.rows(state);
    if (rows.isArray()) for (const auto& row : llsd::inArray(rows)) names.push_back(ao.linkLabel(row.asUUID()));
    board->stale = false;
    if (!force && names == mLinkLabels) return;
    mLinkLabels = std::move(names);
    board->labels = mLinkLabels;
}

void LLFloaterAurexaAO::updateActions()
{
    // The window always has one movement open.
    if (auto* board = AeloAOWindow::boardOf(this); board && !AurexaAO::validState(board->movement))
        board->movement = "Standing";
}

bool LLFloaterAurexaAO::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type,
                                        void* cargo_data, EAcceptance* accept, std::string& tooltip)
{
    auto* board = AeloAOWindow::boardOf(this);
    if (!board || !board->dropBox().has(x, y))
        return LLFloater::handleDragAndDrop(x, y, mask, drop, cargo_type, cargo_data, accept, tooltip);
    *accept = ACCEPT_NO;
    auto& ao = LLAurexaAO::instance();
    if (cargo_type != DAD_ANIMATION || !cargo_data || !ao.writable())
    { tooltip = "Drop animation items from your own inventory here."; return true; }
    const auto* item = static_cast<LLInventoryItem*>(cargo_data);
    if (const auto* own = gInventory.getItem(item->getUUID()); own && !own->isFinished())
    { tooltip = "Loading this animation, hold on a moment."; return true; }
    if (!ao.resolve(item->getUUID())) { tooltip = "Use an animation from your inventory, outside Trash."; return true; }
    *accept = ACCEPT_YES_COPY_MULTI;
    tooltip = "Add to " + selectedState() + "; original inventory item stays in place.";
    // The list shows it is ready to take what is held over it.
    board->dropSeen = drop ? -1. : F64(LLFrameTimer::getElapsedSeconds());
    if (drop) { ao.addAnimation(selectedState(), item->getUUID()); refresh(); }
    return true;
}
