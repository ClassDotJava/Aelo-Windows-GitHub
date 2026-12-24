/** Decorator Mode's one panel: your projects, their furniture, placing it and saved layouts. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelodecoratorpanel.h"
#include "llaelodecoratorworld.h"
#include "llaurexacomponents.h"
#include "llaurexarlv.h"
#include "llaurexatools.h"
#include "lldbstrings.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llparcel.h"
#include "llselectmgr.h"
#include "lltooldraganddrop.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewerobject.h"
#include "llviewerparcelmgr.h"
#include "llviewertexture.h"
#include "llviewerwindow.h"
#include "llwindow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>

namespace Store = AeloDecoratorStore;
using World = LLAeloDecoratorWorld;

namespace
{
constexpr S32 kPad = 18, kHead = 108, kFoot = 92;
const char* const kUndo = "path:9,5 4,10 9,15|4,10 14,10 17.5,11 19.5,13.6 19.5,16 18,18.6 15,20";
const char* const kDown = "path:6,9 12,15 18,9";
const char* const kTick = "path:5,12.5 9.5,17 19,7";
const char* const kDot = "\xC2\xB7";
const std::array<F32, 4> kSnaps{.1f, .25f, .5f, 1.f};
const std::array<F32, 3> kSteps{15.f, 45.f, 90.f};
// Left, middle and right, then the same from the far side to the near one.
const std::array<const char*, 6> kLines{
    "path:4,4 4,20|8,7 16,7 16,11 8,11 8,7|8,13 20,13 20,17 8,17 8,13",
    "path:12,4 12,20|7,7 17,7 17,11 7,11 7,7|4,13 20,13 20,17 4,17 4,13",
    "path:20,4 20,20|8,7 16,7 16,11 8,11 8,7|4,13 16,13 16,17 4,17 4,13",
    "path:4,4 20,4|7,8 7,16 11,16 11,8 7,8|13,8 13,20 17,20 17,8 13,8",
    "path:4,12 20,12|7,7 7,17 11,17 11,7 7,7|13,4 13,20 17,20 17,4 13,4",
    "path:4,20 20,20|7,8 7,16 11,16 11,8 7,8|13,4 13,16 17,16 17,4 13,4"};

const std::array<LLColor4, 6>& tints()
{
    static const std::array<LLColor4, 6> list{LLColor4(.56f, .59f, 1.f, 1.f), LLColor4(.96f, .65f, .42f, 1.f), LLColor4(.45f, .80f, .62f, 1.f),
        LLColor4(.93f, .55f, .72f, 1.f), LLColor4(.50f, .76f, .93f, 1.f), LLColor4(.86f, .78f, .45f, 1.f)};
    return list;
}

bool begins(const std::string& text, const char* start) { return text.rfind(start, 0) == 0; }
S32 number(const std::string& text, size_t from) { return from < text.size() ? S32(std::strtol(text.c_str() + from, nullptr, 10)) : -1; }
LLColor4 faded(const LLColor4& colour, F32 alpha) { return LLColor4(colour.mV[VRED], colour.mV[VGREEN], colour.mV[VBLUE], alpha); }
void fill(const LLRect& box, F32 radius, const LLColor4& colour) { AeloRPDraw::rounded(box, radius, colour, colour); }
std::string plural(S32 count, const char* one, const char* many) { return std::to_string(count) + " " + (count == 1 ? one : many); }

// 2.2 and 0.95, never 2.20 or 0.950.
std::string metres(F32 value)
{
    std::string out = llformat("%.2f", value);
    while (out.size() > 1 && out.back() == '0') out.pop_back();
    if (!out.empty() && out.back() == '.') out.pop_back();
    return out;
}

// The first letter, whole even when it takes more than one byte.
std::string initial(const std::string& name)
{
    size_t end = name.empty() ? 0 : 1;
    while (end < name.size() && (static_cast<unsigned char>(name[end]) & 0xC0) == 0x80) ++end;
    return name.substr(0, end);
}

std::vector<std::string> wrapped(const std::string& text, S32 room)
{
    std::vector<std::string> out;
    std::string row, word;
    for (size_t i = 0; i <= text.size(); ++i)
    {
        if (i < text.size() && text[i] != ' ') { word += text[i]; continue; }
        if (!row.empty() && AeloRPDraw::textWidth(row + " " + word, false) > room) { out.push_back(row); row.clear(); }
        row += (row.empty() ? "" : " ") + word;
        word.clear();
    }
    if (!row.empty()) out.push_back(row);
    return out;
}

struct Matching final : public LLInventoryCollectFunctor
{
    explicit Matching(const std::string& query) : mQuery(Store::lower(query)) {}
    bool operator()(LLInventoryCategory*, LLInventoryItem* item) override
    {
        if (!item || item->getType() != LLAssetType::AT_OBJECT || item->getIsLinkType()) return false;
        if (Store::lower(item->getName()).find(mQuery) == std::string::npos) return false;
        ++mCount;
        return true;
    }
    bool exceedsLimit() override { return mCount >= 200; }
    std::string mQuery;
    S32 mCount = 0;
};
}

// ---------------------------------------------------------------- set up

void LLAeloDecoratorPanel::build()
{
    // One text field, put wherever you are typing.
    LLLineEditor::Params params;
    params.name("decorator_type");
    params.commit_on_focus_lost(false);
    params.revert_on_esc(true);
    params.max_length.bytes(DB_INV_ITEM_NAME_STR_LEN);
    mType = LLUICtrlFactory::create<LLLineEditor>(params);
    mType->setVisible(false);
    mType->setCommitCallback([this](LLUICtrl*, const LLSD&) { finishTyping(true, true); });
    mType->setKeystrokeCallback([this](LLLineEditor* editor, void*) { if (!mTyping.empty()) live(mTyping, editor->getText()); }, nullptr);
    mType->setFocusLostCallback([this](LLFocusableElement*) { finishTyping(true); });
    addChild(mType);
}

void LLAeloDecoratorPanel::leaving()
{
    finishTyping(true);
    AurexaTools::setGridTopView(false);
    World::instance().close();
}

S32 LLAeloDecoratorPanel::left() const { return kPad; }
S32 LLAeloDecoratorPanel::right() const { return width() - kPad; }

void LLAeloDecoratorPanel::show(Tab tab)
{
    if (tab == mTab && mOpen == Open::None) return;
    finishTyping(true);
    // The next page comes from the side it is on.
    const S32 step = mOpen == Open::None ? S32(tab) - S32(mTab) : 0;
    turn(step > 0 ? 44 : step < 0 ? -44 : 0, step ? 0 : 18);
    mTab = tab;
    mOpen = Open::None;
    resetScroll();
}

void LLAeloDecoratorPanel::show(Open open)
{
    if (open == mOpen) return;
    finishTyping(true);
    turn(0, open == Open::None ? 18 : -18);
    mOpen = open;
    mAsk.clear();
    resetScroll();
}

void LLAeloDecoratorPanel::say(const std::string& text)
{
    mSay = text;
    mSayUntil = LLTimer::getElapsedSeconds() + 4.5;
}

// ---------------------------------------------------------------- pieces every page is made of

S32 LLAeloDecoratorPanel::heading(S32 y, const std::string& label, const std::string& link, const std::string& id, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const S32 wide = link.empty() ? 0 : llmin(210, AeloRPDraw::textWidth(link, !id.empty()));
    AeloRPDraw::text(label, left(), y - 14, c.text, true, right() - left() - (link.empty() ? 0 : wide + 12));
    if (!link.empty() && id.empty()) AeloRPDraw::text(link, right(), y - 14, c.muted, false, wide + 4, 2);
    else if (!link.empty())
    {
        const LLRect box(right() - wide - 8, y - 3, right() + 8, y - 26);
        const F32 light = hover(id);
        if (light > .01f) fill(box, 8.f, c.text % (.10f * light));
        AeloRPDraw::text(link, right(), y - 14, AurexaProfileDraw::mix(c.accent, c.text, .45f), true, wide + 4, 2);
        spot(box, id, hint);
    }
    return y - 30;
}

S32 LLAeloDecoratorPanel::words(S32 y, const std::string& text)
{
    const auto c = AeloRPDraw::colors();
    for (const auto& row : wrapped(text, right() - left()))
    {
        AeloRPDraw::text(row, left(), y - 9, c.muted, false, right() - left() + 4);
        y -= 17;
    }
    return y - 6;
}

void LLAeloDecoratorPanel::between(const LLRect& box, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints)
{
    const auto c = AeloRPDraw::colors();
    fill(box, 11.f, RPCreatorDraw::lift());
    const S32 count = S32(labels.size());
    const F32 each = F32(box.getWidth() - 6) / F32(count);
    auto& last = mSegment[id];
    if (chosen >= 0) last = chosen;
    const F32 shown = ease("seen" + id, chosen >= 0 ? 1.f : 0.f), stop = count > 1 ? ease("seg" + id, F32(last) / F32(count - 1)) * F32(count - 1) : 0.f;
    if (shown > .01f)
    {
        const S32 from = box.mLeft + 3 + ll_round(stop * each);
        fill(LLRect(from, box.mTop - 3, from + ll_round(each), box.mBottom + 3), 9.f, RPCreatorDraw::chosen() % shown);
    }
    for (S32 i = 0; i < count; ++i)
    {
        const LLRect slot(box.mLeft + 3 + ll_round(each * F32(i)), box.mTop - 3, box.mLeft + 3 + ll_round(each * F32(i + 1)), box.mBottom + 3);
        const std::string own = id + ":" + std::to_string(i);
        // The letters change colour as the light passes under them.
        const F32 under = shown * AeloMotion::clamp01(1.f - std::abs(stop - F32(i)) * 1.6f);
        AeloRPDraw::text(labels[size_t(i)], slot.getCenterX(), slot.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, hover(own)), RPCreatorDraw::chosenInk(), under), i == chosen, slot.getWidth() - 4, 1);
        spot(slot, own, i < S32(hints.size()) ? hints[size_t(i)] : std::string());
    }
}

S32 LLAeloDecoratorPanel::chips(S32 y, const std::vector<Choice>& list, S32 high, std::vector<std::pair<LLRect, std::string>>* boxes)
{
    const auto c = AeloRPDraw::colors();
    S32 x = left();
    for (const auto& choice : list)
    {
        const S32 wide = llmin(right() - left(), AeloRPDraw::textWidth(choice.label, choice.on) + (high < 30 ? 20 : 24));
        if (x > left() && x + wide > right()) { x = left(); y -= high + 6; }
        const LLRect box(x, y, x + wide, y - high);
        const F32 light = hover(choice.id), on = ease("on" + choice.id, choice.on ? 1.f : 0.f);
        const LLColor4 rest = choice.warm ? AurexaProfileDraw::mix(c.warn % .22f, c.warn % .34f, light) : RPCreatorDraw::lift(light);
        fill(give(box, choice.id), high < 30 ? 8.f : 9.f, AurexaProfileDraw::mix(rest, RPCreatorDraw::chosen(), on));
        AeloRPDraw::text(choice.label, box.getCenterX(), box.getCenterY(),
            AurexaProfileDraw::mix(AurexaProfileDraw::mix(c.muted, c.text, .4f + .6f * light), RPCreatorDraw::chosenInk(), on), choice.on, wide - 12, 1);
        spot(box, choice.id, choice.hint);
        if (boxes) boxes->emplace_back(box, choice.id);
        x += wide + 6;
    }
    return list.empty() ? y : y - high;
}

S32 LLAeloDecoratorPanel::big(S32 y, const std::string& id, const std::string& label, bool main, bool enabled, const std::string& hint)
{
    const LLRect box(left(), y, right(), y - 40);
    RPCreatorDraw::button(give(box, id), label, main, hover(id), able(id, enabled));
    spot(box, id, hint, enabled);
    return y - 40;
}

// Two keys side by side.
S32 LLAeloDecoratorPanel::pair(S32 y, const std::string& id, const std::string& label, bool enabled, const std::string& other, const std::string& otherLabel,
                               bool otherEnabled, const std::string& hint, const std::string& otherHint)
{
    const S32 middle = (left() + right()) / 2;
    const LLRect first(left(), y, middle - 4, y - 38), second(middle + 4, y, right(), y - 38);
    RPCreatorDraw::button(give(first, id), label, false, hover(id), able(id, enabled));
    spot(first, id, hint, enabled);
    RPCreatorDraw::button(give(second, other), otherLabel, false, hover(other), able(other, otherEnabled));
    spot(second, other, otherHint, otherEnabled);
    return y - 38;
}

// One thing you turn on or off.
S32 LLAeloDecoratorPanel::option(S32 y, const std::string& id, const std::string& label, bool on, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const LLRect box(left() - 10, y, right() + 10, y - 38);
    if (const F32 light = hover(id); light > .01f) fill(box, 11.f, c.text % (.08f * light));
    AeloRPDraw::text(label, left(), box.getCenterY(), c.text, false, right() - left() - 48);
    RPCreatorDraw::toggle(LLRect(right() - 38, box.getCenterY() + 11, right(), box.getCenterY() - 11), ease("on" + id, on ? 1.f : 0.f));
    spot(box, id, hint);
    return y - 40;
}

// Something worth doing next, with the key that does it.
S32 LLAeloDecoratorPanel::note(S32 y, const std::string& text, const std::string& id, const std::string& label, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    const LLRect box(left(), y, right(), y - 46);
    fill(box, 12.f, c.warn % .14f);
    const S32 wide = AeloRPDraw::textWidth(label, true) + 26;
    const LLRect key(box.mRight - 8 - wide, box.mTop - 8, box.mRight - 8, box.mBottom + 8);
    AeloRPDraw::text(text, box.mLeft + 12, box.getCenterY(), c.text, false, key.mLeft - box.mLeft - 22);
    fill(key, 9.f, AurexaProfileDraw::mix(c.warn, c.text, .18f * hover(id)));
    const bool pale = c.warn.mV[VRED] * .3f + c.warn.mV[VGREEN] * .59f + c.warn.mV[VBLUE] * .11f > .5f;
    AeloRPDraw::text(label, key.getCenterX(), key.getCenterY(), pale ? LLColor4(.1f, .06f, .03f, 1.f) : LLColor4::white, true, wide - 10, 1);
    spot(key, id, hint);
    return y - 46;
}

S32 LLAeloDecoratorPanel::measure(S32 y, const std::string& label, const std::string& id, F32 share, const std::string& value, const std::string& hint, bool enabled)
{
    const auto c = AeloRPDraw::colors();
    const S32 name = 104, told = 52;
    const LLRect box(left() + name, y - 5, right() - told, y - 29);
    AeloRPDraw::text(label, left(), box.getCenterY(), c.muted, false, name - 8);
    RPCreatorDraw::slider(box, share, hover(id), enabled);
    AeloRPDraw::text(value, right(), box.getCenterY(), enabled ? c.text : c.muted, true, told - 4, 2);
    track(box, id, hint, enabled);
    return y - 34;
}

S32 LLAeloDecoratorPanel::check(S32 y, const std::string& label, bool good, const std::string& side)
{
    const auto c = AeloRPDraw::colors();
    const S32 middle = y - 16;
    const F32 done = ease("check" + label, good ? 1.f : 0.f);
    LLRect round(left(), middle + 10, left() + 20, middle - 10);
    AurexaProfileDraw::ellipse(round, AurexaProfileDraw::mix(c.text % .35f, c.good, done));
    round.stretch(-2);
    if (done < .99f) AurexaProfileDraw::ellipse(round, faded(c.surface, 1.f - done));
    if (done > .01f) AeloRPDraw::icon(std::string(kTick), round, faded(c.surface, done), 2.6f);
    const S32 wide = side.empty() ? 0 : AeloRPDraw::textWidth(side, true) + 4;
    AeloRPDraw::text(label, left() + 30, middle, c.text, false, right() - left() - 34 - wide);
    if (!side.empty()) AeloRPDraw::text(side, right(), middle, good ? c.muted : c.warn, true, wide, 2);
    return y - 32;
}

// A name being typed, right where it will appear.
S32 LLAeloDecoratorPanel::naming(S32 y, const std::string& key, const std::string& empty)
{
    if (mNaming != key) return y;
    field(LLRect(left(), y, right(), y - 36), key, std::string(), empty);
    return y - 44;
}

void LLAeloDecoratorPanel::field(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty, const std::string& hint)
{
    const auto c = AeloRPDraw::colors();
    if (mTyping == key)
    {
        mTypeBox = box;
        const bool whole = box.mTop <= mBody.mTop + 2 && box.mBottom >= mBody.mBottom - 2;
        if (whole) mTypeNew = false;
        else
        {
            // Half of it was out of view when you clicked it, so the page brings it in.
            if (mTypeNew) showAt(mBody.mTop + scroll() - box.mTop - 12, mBody.mTop + scroll() - box.mBottom + 12);
            mTypeBox.intersectWith(mBody);
        }
        mTypeSeen = whole || (mTypeNew && LLTimer::getElapsedSeconds() - mTypeSince < 1.);
        return;
    }
    const std::string id = "type:" + key;
    fill(box, 10.f, RPCreatorDraw::lift(hover(id)));
    const S32 room = box.getWidth() - 44;
    AeloRPDraw::text(value.empty() ? empty : RPCreatorDraw::fitted(value, room, false), box.mLeft + 12, box.getCenterY(), value.empty() ? c.muted : c.text, false, room);
    spot(box, id, hint);
}

// A field you search with. Its cross empties it again.
void LLAeloDecoratorPanel::search(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty)
{
    const F32 here = ease("cross" + key, value.empty() ? 0.f : 1.f);
    field(box, key, value, empty);
    if (mTyping != key && !value.empty()) cross(box, key, here);
}

void LLAeloDecoratorPanel::cross(const LLRect& box, const std::string& key, F32 here)
{
    const auto c = AeloRPDraw::colors();
    const std::string id = "clear:" + key;
    const LLRect area(box.mRight - 30, box.mTop, box.mRight, box.mBottom);
    const LLRect mark = give(LLRect(area.getCenterX() - 7, area.getCenterY() + 7, area.getCenterX() + 7, area.getCenterY() - 7), id);
    AeloRPDraw::icon(AeloIcons::Icon::Close, mark, AurexaProfileDraw::mix(c.muted, c.text, hover(id)) % here);
    spot(area, id, "Show everything again");
}

// ---------------------------------------------------------------- typing

void LLAeloDecoratorPanel::type(const std::string& key, const std::string& text)
{
    finishTyping(true);
    mTyping = key;
    mTypingWas = text;
    mTypeNew = true;
    mTypeSince = LLTimer::getElapsedSeconds();
    mType->setText(text);
    mType->setVisible(true);
    mType->setFocus(true);
    mType->selectAll();
}

// Enter keeps a name as it stands. Clicking away without typing anything leaves things alone.
void LLAeloDecoratorPanel::finishTyping(bool keep, bool entered)
{
    if (mTyping.empty()) return;
    const std::string key = mTyping;
    mTyping.clear();
    std::string text = mType->getText();
    LLStringUtil::trim(text);
    mType->setVisible(false);
    if (mType->hasFocus()) mType->setFocus(false);
    if (key == mNaming) mNaming.clear();
    if (keep && (text != mTypingWas || entered)) typed(key, text);
    else live(key, mTypingWas); // Esc puts a search back too
}

// These answer while you type.
void LLAeloDecoratorPanel::live(const std::string& key, const std::string& text)
{
    if (key == "find") mFind = text;
    else if (key == "inv")
    {
        mInventory = text;
        mLookAt = LLTimer::getElapsedSeconds() + .25;
    }
}

void LLAeloDecoratorPanel::typed(const std::string& key, const std::string& text)
{
    auto& world = World::instance();
    auto* project = world.now();
    live(key, text);
    if (text.empty() || !project) return;
    if (key == "newcat")
    {
        const S32 made = Store::category(*project, text);
        if (made < 0) { say("That is as many categories as a project can hold."); return; }
        mCat = made;
        mBoxedOnly = false;
    }
    else if (key == "project:new")
    {
        if (Store::addProject(world.book(), text) < 0) { say("That is as many projects as there can be."); return; }
        mCat = -1;
        mPiece.clear();
        show(Open::None);
        say("Now add furniture to " + world.now()->name + ".");
    }
    else if (key == "project:rename") project->name = Store::tidy(text);
    else if (key == "layout:new")
    {
        if (Store::keep(*project, text) < 0) { say("That is as many layouts as a project can hold."); return; }
        say("Saved. Move things around freely, you can always switch back.");
    }
    else return;
    world.touch();
}

// ---------------------------------------------------------------- drawing it all

void LLAeloDecoratorPanel::paint()
{
    auto& world = World::instance();
    world.tick();
    if (const std::string told = world.takeSay(); !told.empty()) say(told);
    const F64 now = LLTimer::getElapsedSeconds();
    if (mLookAt > 0. && now >= mLookAt) look();
    if (mOpen == Open::Piece && (!world.now() || !Store::find(*world.now(), mPiece))) mOpen = Open::None;
    mTypeSeen = false;
    mCatBoxes.clear();

    const S32 H = getRect().getHeight();
    mBody = LLRect(3, H - kHead, width() - 3, kFoot);
    beginView(mBody);
    {
        LLLocalClipRect clip(mBody);
        beginPage();
        const S32 start = mBody.mTop - 4 + scroll();
        S32 y = start;
        if (mOpen == Open::Projects) y = projects(y);
        else if (mOpen == Open::Add) y = adding(y);
        else if (mOpen == Open::Piece) y = details(y, *Store::find(*world.now(), mPiece));
        else if (mTab == Tab::Furniture) y = furniture(y);
        else if (mTab == Tab::Place) y = place(y);
        else y = layouts(y);
        contentHeight(start - y + 18);
        endPage();
    }
    endView();
    header();
    footer();

    // What just happened, said once above the foot.
    if (now < mSayUntil && !mSay.empty())
    {
        const auto c = AeloRPDraw::colors();
        const F32 here = F32(llmin(1., (mSayUntil - now) / .4));
        const auto rows = wrapped(mSay, right() - left() - 16);
        const S32 tall = 16 + 17 * S32(rows.size());
        const LLRect box(left() - 6, kFoot + 10 + tall, right() + 6, kFoot + 10);
        fill(box, 12.f, faded(c.surface, here));
        fill(box, 12.f, c.text % (.13f * here));
        S32 y = box.mTop - 8 - 8;
        for (const auto& row : rows)
        {
            AeloRPDraw::text(row, box.mLeft + 14, y, c.text % here, false, box.getWidth() - 24);
            y -= 17;
        }
    }

    if (!mTyping.empty())
    {
        // Scrolled away or on another page: keep what was typed.
        if (!mTypeSeen || !mType->hasFocus()) finishTyping(true);
        else
        {
            // It lies on top of its neighbours, so nothing of them shines through what you type.
            fill(mTypeBox, 8.f, faded(AeloRPDraw::colors().surface, 1.f));
            fill(mTypeBox, 8.f, RPCreatorDraw::lift(1.f));
            LLRect inner(mTypeBox);
            if ((mTyping == "find" || mTyping == "inv") && !mType->getText().empty())
            {
                cross(mTypeBox, mTyping, 1.f);
                inner.mRight -= 30;
            }
            mType->setShape(inner);
        }
    }
}

void LLAeloDecoratorPanel::header()
{
    const auto c = AeloRPDraw::colors();
    auto& world = World::instance();
    auto* project = world.now();
    const S32 H = getRect().getHeight(), y = H - 32;
    const bool aside = mOpen == Open::Add || mOpen == Open::Piece;
    const auto* piece = mOpen == Open::Piece && project ? Store::find(*project, mPiece) : nullptr;
    const std::string name = mOpen == Open::Add ? "Add furniture" : piece ? piece->name : mOpen == Open::Projects ? "Projects" : project ? project->name : "Decorator Mode";
    const S32 edge = width() - 12 - 3 * 36, in = ll_round(18.f * ease("aside", aside ? 1.f : 0.f));
    const S32 wide = llmin(edge - left() - 34 - in, LLFontGL::getFontSansSerifBig()->getWidth(name) + 4);
    const LLRect which(left() - 8, y + 18, left() + in + wide + 28, y - 18);
    if (const F32 light = hover("which"); light > .01f) fill(which, 10.f, c.text % (.09f * light));
    // The open project's own colour, so you always know which one you are in.
    if (!aside && project && mOpen == Open::None)
    {
        const LLColor4 tint = tints()[size_t(world.book().open) % tints().size()];
        AurexaProfileDraw::ellipse(LLRect(left() - 3, y + 4, left() + 5, y - 4), tint);
    }
    const S32 from = left() + in + (!aside && project && mOpen == Open::None ? 12 : 0);
    const F32 here = arrive("title" + name);
    RPCreatorDraw::title(name, from, y - ll_round((1.f - here) * 5.f), wide, here);
    if (aside) AeloRPDraw::icon(std::string("path:15,6 9,12 15,18"), LLRect(left() - 5, y + 9, left() + 13, y - 9), AurexaProfileDraw::mix(c.muted, c.text, hover("which")), 2.f);
    else AeloRPDraw::icon(std::string(mOpen == Open::Projects ? "path:6,15 12,9 18,15" : kDown), LLRect(from + wide + 6, y + 8, from + wide + 22, y - 8), c.muted, 2.f);
    spot(which, "which", aside ? "Go back" : mOpen == Open::Projects ? "Back to your furniture" : "Your projects");

    const auto key = [&](S32 index, const std::string& id, const std::string& hint, bool enabled, const auto& icon)
    {
        const LLRect box(edge + index * 36, y + 17, edge + index * 36 + 34, y - 17);
        const F32 light = hover(id);
        if (light > .01f) fill(box, 11.f, c.text % (.11f * light));
        const LLRect mark = give(LLRect(box.getCenterX() - 9, box.getCenterY() + 9, box.getCenterX() + 9, box.getCenterY() - 9), id);
        AeloRPDraw::icon(icon, mark, AurexaProfileDraw::mix(c.muted, c.text, light) % (enabled ? 1.f : .4f));
        spot(box, id, hint, enabled);
    };
    key(0, "undo", "Undo the last move of what you have selected", LLSelectMgr::instance().canUndo(), std::string(kUndo));
    key(1, "tools", "The viewer's own build window", true, AeloIcons::Icon::Apps);
    key(2, "leave", "Close Decorator Mode", true, AeloIcons::Icon::Close);

    static const std::vector<std::string> labels{"Furniture", "Place", "Layouts"};
    between(LLRect(left(), H - 60, right(), H - 94), "tab", labels, mOpen == Open::None ? S32(mTab) : -1, {});
}

void LLAeloDecoratorPanel::footer()
{
    const auto c = AeloRPDraw::colors();
    fill(LLRect(3, kFoot, width() - 3, kFoot - 1), 0.f, c.text % .10f);
    static const std::vector<std::string> views{"Normal view", "Top view"};
    static const std::vector<std::string> hints{"Back to how you were looking", "Look straight down into the room with the roof off"};
    between(LLRect(left(), kFoot - 10, left() + 196, kFoot - 44), "view", views, AurexaTools::gridTopView() ? 1 : 0, hints);

    const S32 high = kFoot - 27;
    const bool grid = AurexaTools::gridActive();
    const LLRect area(right() - 92, high + 17, right() + 6, high - 17);
    if (const F32 light = hover("grid"); light > .01f) fill(area, 11.f, c.text % (.08f * light));
    AeloRPDraw::text("Grid", right() - 46, high, c.text, false, 40, 2);
    RPCreatorDraw::toggle(LLRect(right() - 38, high + 11, right(), high - 11), ease("ongrid", grid ? 1.f : 0.f));
    spot(area, "grid", grid ? "Hide the grid and stop snapping to it" : "Show the grid. Furniture snaps to it as you move it.");

    const S32 y = 22;
    AeloRPDraw::text("Land", left(), y, c.muted, false, 40);
    S32 used = 0, most = 0;
    if (auto* parcel = LLViewerParcelMgr::getInstance()->getAgentParcel())
    {
        used = parcel->getSimWidePrimCount();
        most = parcel->getSimWideMaxPrimCapacity();
    }
    const bool over = most > 0 && used > most;
    const std::string limit = std::to_string(most), front = std::to_string(used) + " of";
    const S32 last = llmax(34, AeloRPDraw::textWidth(limit, true) + 10), first = AeloRPDraw::textWidth(front, true);
    AeloRPDraw::text(front, right() - last - 2, y, over ? c.warn : c.text, true, first + 4, 2);
    AeloRPDraw::text(limit, right() - last + 4, y, c.text, true, last);
    const LLRect bar(left() + 44, y + 3, right() - last - first - 16, y - 2);
    if (bar.getWidth() < 20) return;
    fill(bar, 3.f, c.text % .14f);
    const F32 share = ease("land", most > 0 ? llclamp(F32(used) / F32(most), 0.f, 1.f) : 0.f);
    if (share > .01f) fill(LLRect(bar.mLeft, bar.mTop, bar.mLeft + llmax(5, ll_round(share * bar.getWidth())), bar.mBottom), 3.f, over ? c.warn : c.accent);
}

// ---------------------------------------------------------------- furniture

bool LLAeloDecoratorPanel::wanted(const Store::Piece& piece) const
{
    if (mBoxedOnly ? !piece.out.empty() : mCat >= 0 && piece.category != mCat) return false;
    return mFind.empty() || Store::lower(piece.name).find(Store::lower(mFind)) != std::string::npos;
}

S32 LLAeloDecoratorPanel::furniture(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& world = World::instance();
    auto* project = world.now();
    if (!project) return y;
    y -= 6;
    search(LLRect(left(), y, right() - 70, y - 36), "find", mFind, "Find furniture");
    {
        const LLRect box(right() - 62, y - 3, right(), y - 33);
        RPCreatorDraw::chip(give(box, "add"), "Add", false, hover("add"));
        spot(box, "add", "Choose furniture from your inventory");
    }
    y -= 46;

    if (mCat >= S32(project->categories.size())) mCat = -1;
    std::vector<Choice> cats;
    cats.push_back({"cat:-1", "All " + std::to_string(Store::count(*project, -1)), mCat < 0 && !mBoxedOnly, std::string()});
    for (S32 i = 0; i < S32(project->categories.size()); ++i)
        cats.push_back({"cat:" + std::to_string(i), project->categories[size_t(i)] + " " + std::to_string(Store::count(*project, i)), mCat == i && !mBoxedOnly,
            "Drop furniture here to put it in " + project->categories[size_t(i)]});
    if (const S32 boxed = Store::boxed(*project); boxed > 0 || mBoxedOnly)
        cats.push_back({"boxed", "In the box " + std::to_string(boxed), mBoxedOnly, "Pieces that are not out yet", true});
    cats.push_back({"newcat", "+ New", false, "A category of your own"});
    y = chips(y, cats, 26, &mCatBoxes) - 10;
    y = naming(y, "newcat", "Name the category");
    if (mCat >= 0 && !mBoxedOnly) y = heading(y, project->categories[size_t(mCat)], "Remove category", "dropcat", "Its furniture moves to Other");

    const S32 gap = 8, wide = (right() - left() - 2 * gap) / 3, tall = wide + 35;
    S32 shown = 0;
    for (auto& piece : project->pieces)
    {
        if (!wanted(piece)) continue;
        const S32 x = left() + (shown % 3) * (wide + gap), top = y - (shown / 3) * (tall + gap);
        const LLRect box(x, top, x + wide, top - tall);
        ++shown;
        if (box.mBottom > mBody.mTop || box.mTop < mBody.mBottom) continue; // out of sight
        const std::string id = "piece:" + piece.item;
        const F32 light = hover(id), here = arrive(id, shown);
        const LLRect card = give(box, id);
        fill(card, 12.f, RPCreatorDraw::lift(light) % here);
        const LLRect face(card.mLeft + 5, card.mTop - 5, card.mRight - 5, card.mTop - 5 - (wide - 10));
        auto* item = gInventory.getItem(LLUUID(piece.item));
        const bool lost = !item && piece.out.empty();
        LLTexture* picture = item && item->getThumbnailUUID().notNull() ? RPCreatorDraw::picture(item->getThumbnailUUID(), 128) : nullptr;
        LLColor4 tint = LLColor4::white;
        if (!picture)
        {
            picture = world.clay(piece, 96, .42f);
            tint = AurexaProfileDraw::mix(c.text, tints()[size_t(llmax(0, piece.category)) % tints().size()], .35f);
        }
        fill(face, 9.f, c.text % (.07f * here));
        if (picture) AeloRPDraw::rounded(face, 9.f, tint % here, tint % here, picture);
        else AeloRPDraw::text(initial(piece.name), face.getCenterX(), face.getCenterY(), c.muted % (.55f * here), true, 60, 1, false);
        if (!piece.out.empty())
        {
            const std::string out = std::to_string(piece.out.size()) + " out";
            const S32 pill = AeloRPDraw::textWidth(out, true) + 14;
            const LLRect badge(face.mLeft + 5, face.mTop - 5, face.mLeft + 5 + pill, face.mTop - 25);
            fill(badge, 10.f, RPCreatorDraw::chosen() % here);
            AeloRPDraw::text(out, badge.getCenterX(), badge.getCenterY(), RPCreatorDraw::chosenInk() % here, true, pill, 1);
        }
        AeloRPDraw::text(RPCreatorDraw::fitted(piece.name, wide - 12, true), card.mLeft + 7, card.mBottom + 27, (lost ? c.muted : c.text) % here, true, wide - 12);
        const std::string under = lost ? "Not in inventory" : piece.single ? "1 only" : piece.land > 0 ? std::to_string(piece.land) + " land" : std::string("Copy");
        AeloRPDraw::text(under, card.mLeft + 7, card.mBottom + 11, (lost ? c.warn : c.muted) % here, false, wide - 12);
        spot(box, id, piece.name + ". Drag it into your room, or click for more.");
    }
    if (shown) y -= ((shown + 2) / 3) * (tall + gap);
    else if (project->pieces.empty()) y = words(y, "Nothing here yet. Press Add, or drag furniture and whole folders from your inventory onto this panel.");
    else y = words(y, "Nothing matches. Try another category or clear the search.");
    if (shown) y = words(y - 2, "Drag a piece into your room. Drop it on a category to move it there.");
    return y;
}

// One piece, on a page of its own.
S32 LLAeloDecoratorPanel::details(S32 y, Store::Piece& piece)
{
    const auto c = AeloRPDraw::colors();
    auto& world = World::instance();
    auto* project = world.now();
    y -= 6;
    const LLRect box(left(), y, right(), y - 190);
    fill(box, 14.f, RPCreatorDraw::lift());
    auto* item = gInventory.getItem(LLUUID(piece.item));
    const LLRect face(box.getCenterX() - 90, box.mTop - 5, box.getCenterX() + 90, box.mBottom + 5);
    const LLColor4 tint = AurexaProfileDraw::mix(c.text, tints()[size_t(llmax(0, piece.category)) % tints().size()], .35f);
    if (auto* clay = world.clay(piece, 256, mTurned))
    {
        AeloRPDraw::rounded(face, 10.f, tint, tint, clay);
        AeloRPDraw::text("Drag to turn", box.mRight - 12, box.mBottom + 14, c.muted, false, 110, 2);
        track(box, "turnpic", "Drag sideways to turn it");
    }
    else if (auto* picture = item && item->getThumbnailUUID().notNull() ? RPCreatorDraw::picture(item->getThumbnailUUID(), 256) : nullptr)
        AeloRPDraw::rounded(face, 10.f, LLColor4::white, LLColor4::white, picture);
    else
    {
        AeloRPDraw::text(initial(piece.name), box.getCenterX(), box.getCenterY() + 8, c.muted % .5f, true, 80, 1, false);
        AeloRPDraw::text("Put one out to see it in 3D", box.getCenterX(), box.mBottom + 18, c.muted, false, box.getWidth() - 20, 1);
    }
    y -= 200;

    const std::string where = piece.category >= 0 && piece.category < S32(project->categories.size()) ? project->categories[size_t(piece.category)] : std::string("Other");
    std::string first = where;
    if (piece.wide > 0.f)
        first += std::string(" ") + kDot + " " + metres(piece.wide) + " \xC3\x97 " + metres(piece.deep) + " \xC3\x97 " + metres(piece.high) + " m";
    AeloRPDraw::text(first, left(), y - 9, c.text, false, right() - left());
    y -= 20;
    std::string second = piece.land > 0 ? std::to_string(piece.land) + " land each" : std::string("Land shows once one is out");
    second += std::string(" ") + kDot + " " + (piece.single ? "No copy: 1 only" : "Copy");
    AeloRPDraw::text(second, left(), y - 9, c.muted, false, right() - left());
    y -= 20;
    const S32 out = S32(piece.out.size());
    AeloRPDraw::text(out ? std::to_string(out) + " in the room" : std::string("Still in the box"), left(), y - 9, out ? c.good : c.muted, true, right() - left());
    y -= 30;

    const bool have = item != nullptr;
    y = big(y, "place", "Place in room", true, have, have ? "Stands it a step in front of you" : "There is only this one, and it is already out") - 8;
    y = pair(y, "showme", "Show me", out > 0, "pickpiece", "Pick it up", out > 0, "Looks at it and selects it", "Takes it back into your inventory") - 18;

    y = heading(y, "Category");
    std::vector<Choice> cats;
    for (S32 i = 0; i < S32(project->categories.size()); ++i)
        cats.push_back({"moveto:" + std::to_string(i), project->categories[size_t(i)], piece.category == i, std::string()});
    y = chips(y, cats, 28) - 18;

    const bool sure = mAsk == "remove" && LLTimer::getElapsedSeconds() < mAskUntil;
    y = chips(y, {{"remove", sure ? "Yes, remove it" : "Remove from project", false, "It stays in your inventory and in your room", sure}}, 28);
    return y;
}

// ---------------------------------------------------------------- adding from your inventory

void LLAeloDecoratorPanel::look()
{
    mLookAt = 0.;
    mFound.clear();
    mLooked = false;
    auto* project = World::instance().now();
    std::string query = mInventory;
    LLStringUtil::trim(query);
    if (query.size() < 2 || !project || !gInventory.isInventoryUsable()) return;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    Matching matching(query);
    gInventory.collectDescendentsIf(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH, matching);
    for (const auto& item : items)
    {
        if (item.isNull()) continue;
        Found found;
        found.id = item->getUUID();
        found.name = item->getName();
        if (auto* folder = gInventory.getCategory(item->getParentUUID())) found.folder = folder->getName();
        found.have = Store::find(*project, found.id.asString()) != nullptr;
        mFound.push_back(found);
    }
    std::sort(mFound.begin(), mFound.end(), [](const Found& a, const Found& b) { return Store::lower(a.name) < Store::lower(b.name); });
    // Only what is still on the list stays ticked.
    std::set<LLUUID> kept;
    for (const auto& found : mFound) if (mPicked.count(found.id) && !found.have) kept.insert(found.id);
    mPicked.swap(kept);
    mLooked = true;
}

void LLAeloDecoratorPanel::addPicked()
{
    auto& world = World::instance();
    S32 added = 0;
    for (const auto& id : mPicked) if (world.add(id, mInto)) ++added;
    mPicked.clear();
    for (auto& found : mFound) found.have = world.now() && Store::find(*world.now(), found.id.asString());
    say(added ? "Added " + plural(added, "piece", "pieces") + "." : std::string("Those are already in this project."));
}

S32 LLAeloDecoratorPanel::adding(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto* project = World::instance().now();
    if (!project) return y;
    y -= 6;
    search(LLRect(left(), y, right(), y - 36), "inv", mInventory, "Search your inventory");
    y -= 46;
    if (mFound.empty())
    {
        y = words(y, mLooked ? "No objects with that in their name." : "Type part of a name, like sofa or lamp. You can also drag furniture and whole folders from your inventory onto this panel.");
        return y;
    }
    y = heading(y, mFound.size() >= 200 ? std::string("The first 200") : plural(S32(mFound.size()), "object", "objects"), "Tick all", "pickall", "Tick everything on this list");
    for (const auto& found : mFound)
    {
        const LLRect box(left() - 6, y, right() + 6, y - 34);
        y -= 34;
        if (box.mBottom > mBody.mTop || box.mTop < mBody.mBottom) continue;
        const std::string id = "pick:" + found.id.asString();
        const bool on = mPicked.count(found.id) > 0;
        const F32 light = hover(id), done = ease("tick" + id, on || found.have ? 1.f : 0.f);
        if (light > .01f && !found.have) fill(box, 9.f, c.text % (.08f * light));
        LLRect round(left(), box.getCenterY() + 10, left() + 20, box.getCenterY() - 10);
        AurexaProfileDraw::ellipse(round, AurexaProfileDraw::mix(c.text % .35f, found.have ? c.muted : c.good, done));
        round.stretch(-2);
        if (done < .99f) AurexaProfileDraw::ellipse(round, faded(c.surface, 1.f - done));
        if (done > .01f) AeloRPDraw::icon(std::string(kTick), round, faded(c.surface, done), 2.6f);
        const std::string side = found.have ? std::string("In project") : found.folder;
        const S32 beside = side.empty() ? 0 : llmin(120, AeloRPDraw::textWidth(side, false) + 4);
        AeloRPDraw::text(RPCreatorDraw::fitted(found.name, right() - left() - 38 - beside, false), left() + 30, box.getCenterY(), found.have ? c.muted : c.text, false,
            right() - left() - 34 - beside);
        if (beside) AeloRPDraw::text(RPCreatorDraw::fitted(side, beside, false), right(), box.getCenterY(), c.muted, false, beside, 2);
        spot(box, id, std::string(), !found.have);
    }
    y -= 12;
    y = heading(y, "Put them in");
    if (mInto >= S32(project->categories.size())) mInto = -1;
    std::vector<Choice> into;
    into.push_back({"into:-1", "Sort for me", mInto < 0, "Sofas to Seating, lamps to Lighting, and so on"});
    for (S32 i = 0; i < S32(project->categories.size()); ++i) into.push_back({"into:" + std::to_string(i), project->categories[size_t(i)], mInto == i, std::string()});
    y = chips(y, into, 28) - 16;
    const S32 count = S32(mPicked.size());
    y = big(y, "addpicked", count ? "Add " + std::to_string(count) + " to " + project->name : std::string("Tick what you want to add"), true, count > 0);
    return y;
}

// ---------------------------------------------------------------- projects

S32 LLAeloDecoratorPanel::projects(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& book = World::instance().book();
    y -= 4;
    y = heading(y, "Your projects", "New project", "newproject", "Each project keeps its own furniture");
    y = naming(y, "project:new", "Name your project");
    for (S32 i = 0; i < S32(book.projects.size()); ++i)
    {
        const auto& project = book.projects[size_t(i)];
        const LLRect box(left() - 6, y, right() + 6, y - 54);
        y -= 58;
        const std::string id = "project:" + std::to_string(i);
        const bool on = i == book.open;
        const F32 light = hover(id);
        fill(box, 12.f, on ? c.text % .10f : RPCreatorDraw::lift(light));
        const LLRect square(box.mLeft + 10, box.getCenterY() + 17, box.mLeft + 44, box.getCenterY() - 17);
        fill(square, 9.f, tints()[size_t(i) % tints().size()]);
        AeloRPDraw::text(initial(project.name), square.getCenterX(), square.getCenterY(), LLColor4(.08f, .08f, .12f, 1.f), true, 30, 1);
        const S32 pieces = S32(project.pieces.size()), out = Store::copies(project);
        const std::string under = !pieces ? std::string("Empty")
            : plural(pieces, "piece", "pieces") + " " + kDot + " " + (out ? std::to_string(out) + " out " + kDot + " " + std::to_string(Store::land(project)) + " land" : std::string("packed away"));
        const std::string side = on ? "Open" : "Switch";
        const S32 beside = AeloRPDraw::textWidth(side, true) + 22;
        AeloRPDraw::text(RPCreatorDraw::fitted(project.name, box.getWidth() - 70 - beside, true), box.mLeft + 56, box.getCenterY() + 9, c.text, true, box.getWidth() - 66 - beside);
        AeloRPDraw::text(under, box.mLeft + 56, box.getCenterY() - 9, c.muted, false, box.getWidth() - 66 - beside);
        const LLRect chip(box.mRight - 10 - beside, box.getCenterY() + 14, box.mRight - 10, box.getCenterY() - 14);
        RPCreatorDraw::chip(chip, side, on, light);
        spot(box, id, on ? "Back to its furniture" : "Work on this project");
    }
    y -= 4;
    y = words(y, "Each project keeps its own furniture, categories and layouts.");
    if (auto* project = World::instance().now())
    {
        y = heading(y - 6, project->name);
        y = naming(y, "project:rename", "A new name");
        const bool sure = mAsk == "dropproject" && LLTimer::getElapsedSeconds() < mAskUntil;
        y = chips(y, {{"rename", "Rename", false, std::string()},
                      {"copyproject", "Duplicate", false, "The same furniture list again, to try another room with it"},
                      {"dropproject", sure ? "Yes, delete it" : "Delete", false, "Only the list goes. Your furniture stays where it is.", sure}}, 28);
    }
    return y;
}

// ---------------------------------------------------------------- placing

S32 LLAeloDecoratorPanel::place(S32 y)
{
    auto& world = World::instance();
    y -= 4;
    y = heading(y, "Hand");
    static const std::vector<std::string> hands{"Look", "Move", "Turn"};
    static const std::vector<std::string> handHints{"Clicks work as they always do", "Click a piece in your room and drag its arrows", "Click a piece in your room and drag its rings"};
    const std::string hand = world.hand();
    between(LLRect(left(), y, right(), y - 34), "hand", hands, hand == "move" ? 1 : hand == "turn" ? 2 : 0, handHints);
    y -= 46;

    LLVector3d lo, hi;
    const bool box = AurexaTools::gridBox(lo, hi), drawing = AurexaTools::gridDrawing();
    y = heading(y, "Grid", "Snap every");
    const F32 spacing = gSavedSettings.getF32("AurexaDecoratorSpacing");
    static const std::array<const char*, 4> names{"10 cm", "25 cm", "50 cm", "1 m"};
    std::vector<Choice> snaps;
    for (size_t i = 0; i < kSnaps.size(); ++i) snaps.push_back({"snap:" + std::to_string(i), names[i], std::abs(spacing - kSnaps[i]) < .005f, std::string()});
    y = chips(y, snaps) - 10;
    y = pair(y, "drawgrid", box ? "Draw it again" : "Draw the grid", !drawing, "cleargrid", "Remove", box, "Drag corner to corner on the floor", "Takes the grid away") - 8;
    if (drawing) y = words(y, "Drag corner to corner across your floor.");
    else if (!box) y = words(y, "Top view works without a grid. Draw one when you want furniture to snap into place.");
    if (box) y = measure(y, "Grid height", "gridhigh", F32((hi.mdV[VZ] - lo.mdV[VZ] - 1.) / 9.), metres(F32(hi.mdV[VZ] - lo.mdV[VZ])) + " m", "How tall the room is. The roof above it is hidden.");
    const bool keep = gSavedSettings.getBOOL("AeloDecorKeepInside");
    y = option(y, "keep", "Keep furniture inside the grid", keep, "Hold Shift to step over the edge once");
    y = words(y - 2, keep ? "Pieces stop at the edge." : "Pieces can move out of the grid.");
    y = option(y, "roof", "Hide the roof in top view", gSavedSettings.getBOOL("AeloDecorRoofOff"));
    const F32 cut = gSavedSettings.getF32("AeloDecorCut");
    y = measure(y, "Cut the room at", "cut", (cut - 1.5f) / 6.5f, metres(cut) + " m", "Without a grid, top view shows what is below this height above your feet") - 10;

    const auto list = world.chosen();
    const S32 count = S32(list.size());
    std::string name = "Selected";
    if (count == 1)
    {
        const auto* piece = world.pieceOf(list.front());
        name = piece ? piece->name : std::string("1 thing selected");
    }
    else if (count > 1) name = std::to_string(count) + " things selected";
    y = heading(y, name);
    const F32 step = gSavedSettings.getF32("AeloDecorTurnStep");
    if (!count) y = words(y, "Pick Move above, then click a piece in your room.");
    else
    {
        const bool locked = world.locked();
        y = chips(y, {{"turn", "Turn", false, "Turns what you have selected by the step below"},
                      {"copy", "Copy", false, "Another one beside it"},
                      {"lock", locked ? "Unlock" : "Lock", locked, "A locked piece can't be moved by accident"},
                      {"pickup", "Pick up", false, "Back into your inventory"}}) - 12;
    }
    y = heading(y, "Turn by");
    {
        std::vector<Choice> steps;
        for (size_t i = 0; i < kSteps.size(); ++i)
            steps.push_back({"step:" + std::to_string(i), std::to_string(S32(kSteps[i])) + "\xC2\xB0", std::abs(step - kSteps[i]) < .5f, std::string()});
        y = chips(y, steps) - 14;
    }

    y = heading(y, "Line up", count > 1 ? std::string() : "Select two or more");
    {
        const auto c = AeloRPDraw::colors();
        static const std::array<const char*, 6> lineHints{"Their left sides in top view (west)", "Their middles, left to right", "Their right sides in top view (east)",
            "Their far sides in top view (north)", "Their middles, top to bottom", "Their near sides in top view (south)"};
        const S32 each = (right() - left() - 5 * 6) / 6;
        for (S32 i = 0; i < 6; ++i)
        {
            const std::string id = "line:" + std::to_string(i);
            const LLRect key(left() + i * (each + 6), y, left() + i * (each + 6) + each, y - 38);
            const F32 light = hover(id);
            fill(give(key, id), 10.f, RPCreatorDraw::lift(light));
            AeloRPDraw::icon(std::string(kLines[size_t(i)]), LLRect(key.getCenterX() - 10, key.getCenterY() + 10, key.getCenterX() + 10, key.getCenterY() - 10),
                AurexaProfileDraw::mix(c.muted, c.text, light) % (count > 1 ? 1.f : .4f), 1.8f);
            spot(key, id, lineHints[size_t(i)], count > 1);
        }
        y -= 46;
    }
    y = pair(y, "floor", "Drop to floor", count > 0, "spread", "Space evenly", count > 2, "Sets it on the grid's floor, or the floor you stand on", "The same gap between each") - 8;
    y = big(y, "centre", "Centre in the grid", false, count > 0 && box, "The middle of your grid is the middle of your room");
    return y;
}

// ---------------------------------------------------------------- layouts

S32 LLAeloDecoratorPanel::layouts(S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto& world = World::instance();
    auto* project = world.now();
    if (!project) return y;
    y -= 4;
    y = heading(y, "Saved layouts", "Save this one", "savelayout", "Remembers where every piece stands now");
    y = naming(y, "layout:new", "Name this layout");
    if (project->layouts.empty()) y = words(y, "Save how the room looks now. Later you can preview it in your room and place it all with one key, even after everything was packed away.");
    for (S32 i = 0; i < S32(project->layouts.size()); ++i)
    {
        const auto& layout = project->layouts[size_t(i)];
        const LLRect box(left() - 6, y, right() + 6, y - 46);
        y -= 50;
        const std::string id = "layout:" + std::to_string(i), drop = "droplayout:" + std::to_string(i);
        const bool open = world.previewing() == i;
        const F32 light = hover(id), shown = ease("shown" + id, open ? 1.f : 0.f);
        fill(box, 12.f, AurexaProfileDraw::mix(RPCreatorDraw::lift(light), c.accent % .16f, shown));
        AeloRPDraw::text(RPCreatorDraw::fitted(layout.name, box.getWidth() - 150, true), box.mLeft + 14, box.getCenterY() + 8, c.text, true, box.getWidth() - 140);
        AeloRPDraw::text(open ? std::string("Showing in your room") : plural(S32(layout.spots.size()), "piece", "pieces"), box.mLeft + 14, box.getCenterY() - 9,
            AurexaProfileDraw::mix(c.muted, c.accent, shown), false, box.getWidth() - 140);
        const LLRect chip(box.mRight - 112, box.getCenterY() + 14, box.mRight - 40, box.getCenterY() - 14);
        RPCreatorDraw::chip(chip, open ? "Hide" : "Preview", open, light);
        spot(LLRect(box.mLeft, box.mTop, box.mRight - 36, box.mBottom), id,
            open ? "Takes the preview out of your room" : "Shows this layout in your room, see-through, before anything moves");
        const LLRect away(box.mRight - 34, box.getCenterY() + 14, box.mRight - 6, box.getCenterY() - 14);
        const LLRect mark = give(LLRect(away.getCenterX() - 6, away.getCenterY() + 6, away.getCenterX() + 6, away.getCenterY() - 6), drop);
        AeloRPDraw::icon(AeloIcons::Icon::Close, mark, AurexaProfileDraw::mix(c.muted, c.text, hover(drop)));
        spot(away, drop, "Forget this layout");
        if (!open) continue;

        // The preview is in the room. What one key will do, and the key.
        const auto& plan = world.plan();
        const S32 todo = plan.bring + plan.move;
        std::string does;
        const auto also = [&does](const std::string& part) { does += (does.empty() ? "" : ", ") + part; };
        if (plan.bring) also(plural(plan.bring, "comes", "come") + " out of your inventory");
        if (plan.move) also(plural(plan.move, "moves", "move") + " over");
        if (plan.stay) also(plural(plan.stay, "is", "are") + " already in place");
        if (!does.empty()) y = words(y - 2, does + ".");
        if (plan.lost) y = words(y, plural(plan.lost, "piece isn't", "pieces aren't") + " in your inventory any more and will be left out.");
        if (plan.away) y = words(y, plural(plan.away, "piece is", "pieces are") + " out of view or locked and will stay put.");
        if (const auto land = world.checks(); plan.bring && land.most > 0 && land.used + plan.land > land.most)
            y = words(y, "It needs about " + std::to_string(plan.land) + " land and this parcel has " + std::to_string(llmax(0, land.most - land.used)) + " free.");
        y -= 6;
        if (world.placing())
            y = big(y, "stopplacing", "Placing " + std::to_string(world.placed()) + " of " + std::to_string(world.toPlace()) + " \xC2\xB7 Stop", false, true,
                "Stops here. What is already out stays out");
        else
            y = big(y, "placeall", todo ? "Place it all" : "Everything is in place", true, todo > 0, "Puts every piece where the preview shows it");
        y = chips(y - 8, {Choice{"previewhere", "Show it around me", world.previewIsHere(),
            "Moves the preview to where you stand, or to the middle of your grid. Press again to put it back where it was saved"}}, 28) - 12;
    }

    y = heading(y - 8, "Whole project");
    const S32 out = Store::copies(*project), boxed = Store::boxed(*project);
    const bool sure = mAsk == "pickupall" && LLTimer::getElapsedSeconds() < mAskUntil;
    y = big(y, "pickupall", sure ? "Yes, pick up what is in view" : "Pick everything up", false, out > 0, "Takes this project's furniture back into your inventory") - 10;
    if (boxed > 0 && !project->pieces.empty())
        y = note(y, plural(boxed, "piece is", "pieces are") + " still in the box.", "showboxed", "Show them", "The pieces you haven't put out yet") - 10;

    y = heading(y, "Before you finish");
    const auto checks = world.checks();
    y = check(y, "Everything is placed", !project->pieces.empty() && checks.boxed == 0, checks.boxed ? std::to_string(checks.boxed) + " left" : std::string());
    y = check(y, "Inside your land budget", checks.most > 0 && checks.used <= checks.most, checks.most > 0 ? std::to_string(checks.used) + " of " + std::to_string(checks.most) : std::string());
    y = check(y, "Nothing sits outside your land", out > 0 && checks.astray == 0, checks.astray ? std::to_string(checks.astray) + " outside" : std::string());
    y -= 10;
    y = big(y, "sheet", "Copy the room sheet", false, !project->pieces.empty(), "A list of every piece and its land, ready to paste");
    return y;
}

// ---------------------------------------------------------------- what you do

void LLAeloDecoratorPanel::press(const std::string& id)
{
    auto& world = World::instance();
    auto* project = world.now();
    const F64 now = LLTimer::getElapsedSeconds();
    // Things you can't take back ask once more, on the same key.
    const auto sure = [&](const char* what)
    {
        if (mAsk == what && now < mAskUntil) { mAsk.clear(); return true; }
        mAsk = what;
        mAskUntil = now + 4.;
        return false;
    };
    if (id == "type:find") type("find", mFind);
    else if (id == "type:inv") type("inv", mInventory);
    else if (id == "clear:find") { finishTyping(false); mFind.clear(); }
    else if (id == "clear:inv") { finishTyping(false); mInventory.clear(); mFound.clear(); mPicked.clear(); mLooked = false; mLookAt = 0.; }
    else if (id == "which") show(mOpen == Open::None ? Open::Projects : Open::None);
    else if (id == "undo") LLSelectMgr::instance().undo();
    else if (id == "tools") LLFloaterReg::toggleInstanceOrBringToFront("build");
    else if (id == "leave") { if (auto* window = getParentByType<LLFloater>()) window->closeFloater(); }
    else if (begins(id, "tab:")) show(Tab(llclamp(number(id, 4), 0, 2)));
    else if (begins(id, "view:"))
    {
        const bool above = number(id, 5) == 1;
        if (above && (AurexaRLV::blocked("camunlock") || AurexaRLV::blocked("setcam"))) { say("The camera is restricted by RLV."); return; }
        AurexaTools::setGridTopView(above);
        if (above && !AurexaTools::gridTopView()) say("Top view can't start in mouselook.");
    }
    else if (id == "grid")
    {
        LLVector3d lo, hi;
        if (AurexaTools::gridActive()) gSavedSettings.setBOOL("AurexaDecoratorSnap", false);
        else if (AurexaTools::gridBox(lo, hi)) gSavedSettings.setBOOL("AurexaDecoratorSnap", true);
        else
        {
            AurexaTools::beginGridDraw();
            say("Drag corner to corner across your floor to draw the grid.");
        }
    }
    else if (!project) return;
    // ---- furniture
    else if (id == "add") show(Open::Add);
    else if (begins(id, "cat:")) { mCat = number(id, 4); mBoxedOnly = false; }
    else if (id == "boxed") mBoxedOnly = !mBoxedOnly;
    else if (id == "newcat") { mNaming = id; type(id, std::string()); }
    else if (id == "dropcat")
    {
        if (Store::removeCategory(*project, mCat)) { mCat = -1; world.touch(); }
        else say("Other is where furniture without a category lives. It can go once it is empty.");
    }
    else if (begins(id, "piece:")) { mPiece = id.substr(6); mTurned = .42f; show(Open::Piece); }
    else if (id == "place") world.place(LLUUID(mPiece));
    else if (id == "showme") { if (auto* piece = Store::find(*project, mPiece)) world.show(*piece); }
    else if (id == "pickpiece")
    {
        if (auto* piece = Store::find(*project, mPiece)) { world.show(*piece); world.pickUp(); }
    }
    else if (begins(id, "moveto:")) { if (Store::move(*project, mPiece, number(id, 7))) world.touch(); }
    else if (id == "remove")
    {
        if (!sure("remove")) return;
        Store::remove(*project, mPiece);
        world.touch();
        mPiece.clear();
        show(Open::None);
    }
    // ---- adding
    else if (begins(id, "pick:"))
    {
        const LLUUID item(id.substr(5));
        if (!mPicked.erase(item)) mPicked.insert(item);
    }
    else if (id == "pickall") { for (const auto& found : mFound) if (!found.have) mPicked.insert(found.id); }
    else if (begins(id, "into:")) mInto = number(id, 5);
    else if (id == "addpicked") addPicked();
    // ---- projects
    else if (begins(id, "project:"))
    {
        const S32 index = number(id, 8);
        if (index < 0 || index >= S32(world.book().projects.size())) return;
        if (index != world.book().open)
        {
            // A preview belongs to the project it was opened in.
            world.stopPlacing();
            world.preview(-1);
            world.book().open = index;
            world.touch();
            mCat = -1;
            mBoxedOnly = false;
            mPiece.clear();
        }
        show(Open::None);
    }
    else if (id == "newproject") { mNaming = "project:new"; type(mNaming, std::string()); }
    else if (id == "rename") { mNaming = "project:rename"; type(mNaming, project->name); }
    else if (id == "copyproject")
    {
        // The list, its categories and its layouts. What stands in the room stays with the project it was put out for,
        // so the copy's layouts are places waiting to be filled.
        Store::Project copy = *project;
        for (auto& layout : copy.layouts)
            for (auto& place : layout.spots) place.object.clear();
        for (auto& piece : copy.pieces) piece.out.clear();
        world.stopPlacing();
        world.preview(-1);
        const S32 made = Store::addProject(world.book(), Store::tidy(copy.name + " copy"));
        if (made < 0) { say("That is as many projects as there can be."); return; }
        copy.name = world.book().projects[size_t(made)].name;
        world.book().projects[size_t(made)] = copy;
        world.touch();
        mCat = -1;
        mBoxedOnly = false;
        mPiece.clear();
        say("Made " + copy.name + ".");
    }
    else if (id == "dropproject")
    {
        if (!sure("dropproject")) return;
        world.stopPlacing();
        world.preview(-1);
        Store::removeProject(world.book(), world.book().open);
        if (world.book().projects.empty()) Store::addProject(world.book(), "My room");
        world.touch();
        mCat = -1;
        mPiece.clear();
    }
    // ---- placing
    else if (begins(id, "hand:")) { const S32 which = number(id, 5); world.setHand(which == 1 ? "move" : which == 2 ? "turn" : ""); }
    else if (begins(id, "snap:")) gSavedSettings.setF32("AurexaDecoratorSpacing", kSnaps[size_t(llclamp(number(id, 5), 0, 3))]);
    else if (id == "drawgrid") { AurexaTools::beginGridDraw(); say("Drag corner to corner across your floor."); }
    else if (id == "cleargrid") AurexaTools::clearGrid();
    else if (id == "keep") gSavedSettings.setBOOL("AeloDecorKeepInside", !gSavedSettings.getBOOL("AeloDecorKeepInside"));
    else if (id == "roof") gSavedSettings.setBOOL("AeloDecorRoofOff", !gSavedSettings.getBOOL("AeloDecorRoofOff"));
    else if (begins(id, "step:")) gSavedSettings.setF32("AeloDecorTurnStep", kSteps[size_t(llclamp(number(id, 5), 0, 2))]);
    else if (id == "turn") world.turn(llclamp(gSavedSettings.getF32("AeloDecorTurnStep"), 1.f, 180.f));
    else if (id == "copy") world.duplicate();
    else if (id == "lock") world.lock(!world.locked());
    else if (id == "pickup") world.pickUp();
    else if (begins(id, "line:")) { const S32 which = llclamp(number(id, 5), 0, 5); world.lineUp(which < 3 ? 0 : 1, which < 3 ? which - 1 : 4 - which); }
    else if (id == "floor") world.toFloor();
    else if (id == "spread") world.spread();
    else if (id == "centre") world.centre();
    // ---- layouts
    else if (id == "savelayout") { mNaming = "layout:new"; type(mNaming, "Layout " + std::to_string(project->layouts.size() + 1)); }
    else if (begins(id, "layout:"))
    {
        const S32 which = number(id, 7);
        world.preview(world.previewing() == which ? -1 : which);
    }
    else if (id == "placeall") world.placeAll();
    else if (id == "stopplacing") world.stopPlacing();
    else if (id == "previewhere") world.previewHere(!world.previewIsHere());
    else if (begins(id, "droplayout:"))
    {
        // The preview goes with it, and with any layout whose number moves up.
        world.stopPlacing();
        world.preview(-1);
        if (Store::dropLayout(*project, number(id, 11))) world.touch();
    }
    else if (id == "pickupall") { if (sure("pickupall")) world.pickUpAll(); }
    else if (id == "showboxed") { mBoxedOnly = true; show(Tab::Furniture); }
    else if (id == "sheet")
    {
        if (gViewerWindow && gViewerWindow->getWindow()) gViewerWindow->getWindow()->copyTextToClipboard(utf8str_to_wstring(Store::sheet(*project)));
        say("Copied. Paste it into a notecard or a message.");
    }
}

void LLAeloDecoratorPanel::slide(const std::string& id, F32 value, bool first, bool done)
{
    if (id == "turnpic")
    {
        // It turns with your hand from where you took hold, and never jumps.
        if (first) { mTurnFrom = mTurned; mTurnAt = value; }
        mTurned = mTurnFrom + (value - mTurnAt) * F_TWO_PI;
    }
    else if (id == "gridhigh") AurexaTools::setGridHeight(1. + F64(value) * 9.);
    else if (id == "cut") gSavedSettings.setF32("AeloDecorCut", 1.5f + value * 6.5f);
}

bool LLAeloDecoratorPanel::carry(const std::string& id)
{
    if (!begins(id, "piece:")) return false;
    auto* item = gInventory.getItem(LLUUID(id.substr(6)));
    if (!item) return false;
    // Into the room, where the viewer stands it as it always does, or onto a category here.
    World::instance().carried(item->getUUID());
    gFocusMgr.setMouseCapture(nullptr);
    LLToolDragAndDrop::getInstance()->beginDrag(DAD_OBJECT, item->getUUID(), LLToolDragAndDrop::SOURCE_AGENT);
    return true;
}

bool LLAeloDecoratorPanel::handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data, EAcceptance* accept, std::string& tooltip)
{
    *accept = ACCEPT_NO;
    auto& world = World::instance();
    auto* project = world.now();
    if (!project || !data) return true;
    // On a category it goes there. Anywhere else it goes where you are looking, or is sorted by its name.
    S32 into = mOpen == Open::None && mTab == Tab::Furniture && !mBoxedOnly ? mCat : -1;
    bool aimed = false;
    if (mBody.pointInRect(x, y))
        for (const auto& [box, id] : mCatBoxes)
            if (box.pointInRect(x, y) && begins(id, "cat:") && number(id, 4) >= 0) { into = number(id, 4); aimed = true; }
    const std::string where = into >= 0 && into < S32(project->categories.size()) ? project->categories[size_t(into)] : project->name;
    if (type == DAD_CATEGORY)
    {
        const auto* folder = static_cast<LLInventoryCategory*>(data);
        *accept = ACCEPT_YES_COPY_MULTI;
        tooltip = "Add every object in this folder to " + where;
        if (drop)
        {
            const S32 added = world.addFolder(folder->getUUID(), into);
            say(added ? "Added " + plural(added, "piece", "pieces") + " to " + where + "." : std::string("Nothing new in that folder."));
        }
        return true;
    }
    if (type != DAD_OBJECT) return true;
    const auto* item = static_cast<LLInventoryItem*>(data);
    if (!gInventory.getItem(item->getUUID())) return true;
    const std::string key = item->getUUID().asString();
    const bool have = Store::find(*project, key) != nullptr;
    if (have && !aimed)
    {
        // One of your own cards let go over the panel: nothing to do, and nothing to watch for.
        if (drop) world.forget();
        return true;
    }
    *accept = ACCEPT_YES_COPY_SINGLE;
    tooltip = have ? "Move to " + where : "Add to " + where;
    if (!drop) return true;
    if (have)
    {
        world.forget();
        if (Store::move(*project, key, into)) { world.touch(); say("Moved to " + where + "."); }
    }
    else if (world.add(item->getUUID(), into)) say("Added " + item->getName() + ".");
    return true;
}
