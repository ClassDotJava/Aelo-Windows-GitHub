/** Photo Studio tool pages, drawn natively. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "rpphotosheet.h"
#include "llaurexaprofiledraw.h"
#include "llfloateraurexarp.h"
#include "llbutton.h"
#include "llcombobox.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llrender.h"
#include "llrender2dutils.h"
#include "llscrolllistcell.h"
#include "llsliderctrl.h"
#include "llscrolllistitem.h"
#include "lltextbox.h"
#include "lluictrl.h"
#include "llui.h"
#include "llwindow.h"
#include <algorithm>
#include <cmath>

namespace RPPhotoStudio
{
namespace
{
namespace Draw = AurexaProfileDraw;
constexpr S32 pad = 14, gap = 12;

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

// "Portrait · 4:5" reads as "4:5"; "Full screen · matches your window" as "Full screen".
std::string shortLabel(const std::string& label)
{
    const std::string dot = " \xC2\xB7 ";
    const auto at = label.find(dot);
    if (at == std::string::npos) return label;
    const std::string left = label.substr(0, at), right = label.substr(at + dot.size());
    return right.find(':') != std::string::npos && right.size() <= 6 ? right : left;
}

std::vector<std::string> wrap(const std::string& text, S32 width)
{
    std::vector<std::string> lines;
    const auto* font = LLFontGL::getFontSansSerifSmall();
    LLWString rest = utf8str_to_wstring(text);
    while (!rest.empty())
    {
        S32 n = llmax(1, font->maxDrawableChars(rest.c_str(), F32(width), S32(rest.size()), LLFontGL::WORD_BOUNDARY_IF_POSSIBLE));
        std::string line = wstring_to_utf8str(rest.substr(0, size_t(n)));
        LLStringUtil::trim(line);
        lines.push_back(line);
        rest.erase(0, size_t(n));
        while (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
    }
    return lines;
}

struct Item { std::string value, label; };
std::vector<Item> items(LLUICtrl* ctrl, const std::vector<std::string>& names)
{
    std::vector<Item> out;
    if (auto* combo = dynamic_cast<LLComboBox*>(ctrl))
        for (auto* item : combo->getAllData())
            if (item)
            {
                const std::string value = item->getValue().asString();
                const std::string label = item->getColumn(0) ? item->getColumn(0)->getValue().asString() : value;
                out.push_back({value, shortLabel(label)});
            }
    if (out.empty())
        for (const auto& name : names)
        {
            const auto bar = name.find('|');
            if (bar != std::string::npos) out.push_back({name.substr(0, bar), name.substr(bar + 1)});
        }
    else for (size_t i = 0; i < out.size() && i < names.size(); ++i) if (!names[i].empty()) out[i].label = names[i];
    return out;
}

std::string number(F32 value, int digits, const std::string& unit)
{
    switch (llclamp(digits, 0, 3))
    {
    case 0: return llformat("%.0f", value) + unit;
    case 1: return llformat("%.1f", value) + unit;
    case 2: return llformat("%.2f", value) + unit;
    default: return llformat("%.3f", value) + unit;
    }
}

void hand() { LLUI::getInstance()->getWindow()->setCursor(UI_CURSOR_HAND); }
}

Sheet::Sheet(std::vector<SheetRow> rows, Find find) : LLPanel(LLPanel::Params()), mRows(std::move(rows)), mFind(std::move(find))
{
    setMouseOpaque(true);
}

void Sheet::set(const std::string& id, const LLSD& value)
{
    if (auto* ctrl = find(id); ctrl && ctrl->getEnabled()) { ctrl->setValue(value); ctrl->onCommit(); }
}

void Sheet::press(const std::string& id)
{
    if (auto* ctrl = find(id); ctrl && ctrl->getEnabled()) ctrl->onCommit();
}

int Sheet::arrange(int width)
{
    mWidth = width;
    const S32 inner = width - 2 * pad - 8;
    // Heights first, top to bottom.
    std::vector<S32> heights;
    for (const auto& row : mRows)
    {
        S32 h = 0;
        switch (row.kind)
        {
        case SheetRow::Section: h = 30; break;
        case SheetRow::Note:
        {
            std::string text = row.label;
            if (!row.ids.empty()) if (auto* box = dynamic_cast<LLTextBox*>(find(row.ids[0]))) text = box->getText();
            h = S32(wrap(text, inner).size()) * 16 + 6;
            break;
        }
        case SheetRow::Buttons:
        {
            const S32 per = width >= 400 ? 3 : 2;
            h = S32((row.ids.size() + per - 1) / per) * 42;
            break;
        }
        case SheetRow::Toggle: h = 34; break;
        case SheetRow::Slider: h = 50; break;
        case SheetRow::Stepper: h = 40; break;
        case SheetRow::Chips:
        {
            S32 x = 0, lines = 1;
            for (const auto& item : items(find(row.ids.empty() ? "" : row.ids[0]), row.names))
            {
                const S32 w = AeloRPDraw::textWidth(item.label, false) + 26;
                if (x + w > inner && x > 0) { ++lines; x = 0; }
                x += w + 6;
            }
            h = (row.label.empty() ? 0 : 22) + lines * 36;
            break;
        }
        case SheetRow::Tiles:
        {
            const size_t count = row.ids.size() == 1 ? items(find(row.ids[0]), row.names).size() : row.ids.size();
            const size_t per = width >= 400 ? 4 : 3;
            h = (row.label.empty() ? 0 : 22) + S32((count + per - 1) / per) * 70;
            break;
        }
        case SheetRow::Widget: h = row.height + 8; break;
        }
        heights.push_back(h);
    }
    // Cards: each Section opens one; the rows after it go inside.
    S32 total = 8;
    for (size_t i = 0; i < mRows.size(); ++i)
    {
        if (mRows[i].kind == SheetRow::Section && i > 0) total += pad + gap;
        total += heights[i] + (mRows[i].kind == SheetRow::Section ? 0 : 6);
    }
    total += pad + 8;
    mRowRects.assign(mRows.size(), LLRect());
    mCards.clear();
    S32 y = total - 8;
    LLRect card;
    for (size_t i = 0; i < mRows.size(); ++i)
    {
        if (mRows[i].kind == SheetRow::Section)
        {
            if (i > 0) { card.mBottom = y - pad; mCards.push_back(card); y -= pad + gap; }
            card = LLRect(4, y, width - 4, y);
        }
        mRowRects[i] = LLRect(pad + 4, y, width - pad - 4, y - heights[i]);
        y -= heights[i] + (mRows[i].kind == SheetRow::Section ? 0 : 6);
    }
    card.mBottom = y - pad;
    mCards.push_back(card);

    // Kept widgets go into their rows; every other classic widget is hidden.
    std::vector<LLView*> kept;
    for (size_t i = 0; i < mRows.size(); ++i)
        if (mRows[i].kind == SheetRow::Widget && !mRows[i].ids.empty())
            if (auto* view = find(mRows[i].ids[0]))
            {
                const auto& r = mRowRects[i];
                view->setShape(LLRect(r.mLeft, r.mTop - 4, r.mRight, r.mTop - 4 - mRows[i].height));
                view->setVisible(true);
                kept.push_back(view);
            }
    if (auto* page = getParent())
        for (auto* child : *page->getChildList())
        {
            if (child == this || std::find(kept.begin(), kept.end(), child) != kept.end()) continue;
            const bool known = std::any_of(mHidden.begin(), mHidden.end(), [child](const auto& entry) { return entry.first.get() == child; });
            if (!known) mHidden.push_back({child->getHandle(), child->getVisible()});
            child->setVisible(false);
        }
    setShape(LLRect(0, total, width, 0));
    setVisible(true);
    return total;
}

void Sheet::restore()
{
    for (const auto& [handle, visible] : mHidden) if (auto* view = handle.get()) view->setVisible(visible);
    mHidden.clear();
    setVisible(false);
    if (mGrabbing && gFocusMgr.getMouseCapture() == this) gFocusMgr.setMouseCapture(nullptr);
    mGrabbing = false;
}

void Sheet::draw()
{
    mHits.clear();
    if (mRowRects.size() != mRows.size()) return;
    const auto c = AeloRPDraw::colors();
    S32 mx = -1, my = -1;
    LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
    const auto hot = [&](const LLRect& r) { return r.pointInRect(mx, my); };
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    for (const auto& card : mCards) AeloRPDraw::card(card, false, 14.f, .96f);

    // Held buttons (orbit and zoom) repeat while the mouse stays down.
    if (mGrabbing && mGrab.hold && gFocusMgr.getMouseCapture() == this && secondsNow() >= mNextRepeat)
    {
        mNextRepeat = secondsNow() + .05;
        mGrab.press(0, true);
    }

    for (size_t i = 0; i < mRows.size(); ++i)
    {
        const auto& row = mRows[i];
        const LLRect r = mRowRects[i];
        auto* first = row.ids.empty() ? nullptr : find(row.ids[0]);
        const bool enabled = !first || first->getEnabled();
        switch (row.kind)
        {
        case SheetRow::Section:
            AeloRPDraw::text(row.label, r.mLeft, r.mTop - 14, c.text, true, r.getWidth(), 0, false);
            break;
        case SheetRow::Note:
        {
            std::string text = row.label;
            if (auto* box = dynamic_cast<LLTextBox*>(first)) text = box->getText();
            S32 y = r.mTop - 8;
            for (const auto& line : wrap(text, r.getWidth())) { AeloRPDraw::text(line, r.mLeft, y, c.muted, false, r.getWidth()); y -= 16; }
            break;
        }
        case SheetRow::Buttons:
        {
            const S32 per = mWidth >= 400 ? 3 : 2;
            const S32 count = S32(row.ids.size());
            for (S32 b = 0; b < count; ++b)
            {
                const S32 line = b / per, inLine = llmin(per, count - line * per), col = b % per;
                const S32 w = (r.getWidth() - (inLine - 1) * 8) / inLine;
                const LLRect box(r.mLeft + col * (w + 8), r.mTop - line * 42, r.mLeft + col * (w + 8) + w, r.mTop - line * 42 - 34);
                auto* ctrl = find(row.ids[size_t(b)]);
                const bool on = ctrl && ctrl->getEnabled();
                const auto* button = dynamic_cast<const LLButton*>(ctrl);
                const std::string label = b < S32(row.names.size()) ? row.names[size_t(b)] : button ? button->getCurrentLabel().getString() : row.ids[size_t(b)];
                const bool main = row.primary && b == 0;
                LLColor4 face = main ? c.accent : c.text % (hot(box) && on ? .12f : .06f);
                if (main && hot(box)) face = Draw::mix(c.accent, LLColor4::white, .12f);
                if (!on) face.mV[VALPHA] *= .45f;
                Draw::rounded(box, 12.f, face, face);
                AeloRPDraw::text(label, box.getCenterX(), box.getCenterY(), main ? LLColor4::white : c.text % (on ? 1.f : .45f), main, w - 12, 1);
                const std::string id = row.ids[size_t(b)];
                const bool hold = id.rfind("orbit_", 0) == 0 || id.rfind("zoom_", 0) == 0;
                if (on) mHits.push_back({box, [this, id](S32, bool) { press(id); }, false, hold});
            }
            break;
        }
        case SheetRow::Toggle:
        {
            const bool on = first && first->getValue().asBoolean();
            AeloRPDraw::text(row.label, r.mLeft, r.getCenterY(), c.text % (enabled ? 1.f : .45f), false, r.getWidth() - 60);
            const LLRect pill(r.mRight - 42, r.getCenterY() + 11, r.mRight, r.getCenterY() - 11);
            const LLColor4 track = on ? c.accent : c.text % .2f;
            Draw::rounded(pill, 11.f, track % (enabled ? 1.f : .45f), track % (enabled ? 1.f : .45f));
            const S32 knob = on ? pill.mRight - 11 : pill.mLeft + 11;
            Draw::ellipse(LLRect(knob - 8, pill.getCenterY() + 8, knob + 8, pill.getCenterY() - 8), LLColor4::white);
            const std::string id = row.ids.empty() ? std::string() : row.ids[0];
            if (enabled && first) mHits.push_back({r, [this, id, on](S32, bool) { set(id, !on); }});
            break;
        }
        case SheetRow::Slider:
        {
            // A classic slider's own range wins (the pose sliders switch between degrees and metres).
            F32 rangeLow = row.low, rangeHigh = row.high, rangeStep = row.step;
            if (auto* classic = dynamic_cast<LLSliderCtrl*>(first)) { rangeLow = classic->getMinValue(); rangeHigh = classic->getMaxValue(); rangeStep = classic->getIncrement(); }
            const F32 value = first ? F32(first->getValue().asReal()) : rangeLow;
            AeloRPDraw::text(row.label, r.mLeft, r.mTop - 10, c.text % (enabled ? 1.f : .45f), false, r.getWidth() - 80);
            AeloRPDraw::text(number(value, row.digits, row.unit), r.mRight, r.mTop - 10, c.muted, true, 80, 2);
            const LLRect track(r.mLeft + 2, r.mBottom + 18, r.mRight - 2, r.mBottom + 12);
            const F32 t = llclamp((value - rangeLow) / llmax(.0001f, rangeHigh - rangeLow), 0.f, 1.f);
            const S32 at = track.mLeft + S32(t * F32(track.getWidth()));
            Draw::rounded(track, 3.f, c.text % .14f, c.text % .14f);
            Draw::rounded(LLRect(track.mLeft, track.mTop, at, track.mBottom), 3.f, c.accent % (enabled ? 1.f : .45f), c.accent % (enabled ? 1.f : .45f));
            const bool over = hot(LLRect(track.mLeft, track.mTop + 12, track.mRight, track.mBottom - 12));
            const S32 knob = over || (mGrabbing && mActive == S32(i)) ? 10 : 8;
            Draw::ellipse(LLRect(at - knob, track.getCenterY() + knob, at + knob, track.getCenterY() - knob), LLColor4::white);
            const std::string id = row.ids.empty() ? std::string() : row.ids[0];
            const F32 low = rangeLow, high = rangeHigh, step = rangeStep;
            const LLRect area(track.mLeft - 8, track.mTop + 14, track.mRight + 8, track.mBottom - 14);
            if (enabled && first)
                mHits.push_back({area, [this, id, low, high, step, track, i](S32 x, bool)
                {
                    mActive = S32(i);
                    F32 v = low + llclamp(F32(x - track.mLeft) / F32(llmax(1, track.getWidth())), 0.f, 1.f) * (high - low);
                    if (step > 0.f) v = low + std::round((v - low) / step) * step;
                    set(id, llclamp(v, low, high));
                }, true});
            break;
        }
        case SheetRow::Stepper:
        {
            const F32 value = first ? F32(first->getValue().asReal()) : row.low;
            AeloRPDraw::text(row.label, r.mLeft, r.getCenterY(), c.text % (enabled ? 1.f : .45f), false, r.getWidth() - 150);
            const LLRect plus(r.mRight - 32, r.getCenterY() + 15, r.mRight, r.getCenterY() - 15);
            const LLRect minus(r.mRight - 140, r.getCenterY() + 15, r.mRight - 108, r.getCenterY() - 15);
            for (const auto& b : {minus, plus})
            {
                const LLColor4 face = c.text % (hot(b) && enabled ? .14f : .07f);
                Draw::rounded(b, 15.f, face, face);
            }
            AeloRPDraw::text("\xE2\x88\x92", minus.getCenterX(), minus.getCenterY(), c.text, true, 30, 1);
            AeloRPDraw::text("+", plus.getCenterX(), plus.getCenterY(), c.text, true, 30, 1);
            AeloRPDraw::text(number(value, row.digits, row.unit), (minus.mRight + plus.mLeft) / 2, r.getCenterY(), c.text, true, 72, 1);
            const std::string id = row.ids.empty() ? std::string() : row.ids[0];
            const F32 low = row.low, high = row.high, step = row.step;
            if (enabled && first)
            {
                mHits.push_back({minus, [this, id, low, high, step](S32, bool)
                    { if (auto* ctrl = find(id)) set(id, llclamp(F32(ctrl->getValue().asReal()) - step, low, high)); }, false, true});
                mHits.push_back({plus, [this, id, low, high, step](S32, bool)
                    { if (auto* ctrl = find(id)) set(id, llclamp(F32(ctrl->getValue().asReal()) + step, low, high)); }, false, true});
            }
            break;
        }
        case SheetRow::Chips:
        {
            S32 top = r.mTop;
            if (!row.label.empty()) { AeloRPDraw::text(row.label, r.mLeft, top - 9, c.muted, true, r.getWidth()); top -= 22; }
            const std::string current = first ? first->getValue().asString() : std::string();
            S32 x = r.mLeft;
            const std::string id = row.ids.empty() ? std::string() : row.ids[0], apply = row.apply;
            for (const auto& item : items(first, row.names))
            {
                const S32 w = AeloRPDraw::textWidth(item.label, false) + 26;
                if (x + w > r.mRight && x > r.mLeft) { x = r.mLeft; top -= 36; }
                const LLRect chip(x, top, x + w, top - 30);
                bool on = item.value == current;
                if (!on && first && first->getValue().isReal()) on = std::abs(first->getValue().asReal() - std::atof(item.value.c_str())) < .5;
                if (on) Draw::rounded(chip, 15.f, c.text, c.text);
                else
                {
                    const LLColor4 line = c.text % (hot(chip) ? .32f : .16f);
                    Draw::rounded(chip, 15.f, line, line);
                    LLRect hole(chip);
                    hole.stretch(-1);
                    Draw::rounded(hole, 14.f, c.surface, c.surface);
                }
                AeloRPDraw::text(item.label, chip.getCenterX(), chip.getCenterY(), on ? c.surface : c.muted, on, w - 8, 1);
                const std::string value = item.value;
                if (enabled) mHits.push_back({chip, [this, id, value, apply](S32, bool) { set(id, value); if (!apply.empty()) press(apply); }});
                x += w + 6;
            }
            break;
        }
        case SheetRow::Tiles:
        {
            S32 top = r.mTop;
            if (!row.label.empty()) { AeloRPDraw::text(row.label, r.mLeft, top - 9, c.muted, true, r.getWidth()); top -= 22; }
            const bool fromList = row.ids.size() == 1 && dynamic_cast<LLComboBox*>(first);
            std::vector<Item> tiles;
            if (fromList) tiles = items(first, row.names);
            else for (size_t t = 0; t < row.ids.size(); ++t) tiles.push_back({row.ids[t], t < row.names.size() ? row.names[t] : row.ids[t]});
            const std::string current = fromList ? first->getValue().asString() : std::string();
            const S32 per = mWidth >= 400 ? 4 : 3, w = (r.getWidth() - (per - 1) * 8) / per;
            for (size_t t = 0; t < tiles.size(); ++t)
            {
                const S32 line = S32(t) / per, col = S32(t) % per;
                const LLRect tile(r.mLeft + col * (w + 8), top - line * 70, r.mLeft + col * (w + 8) + w, top - line * 70 - 62);
                const LLColor4 swatch = t < row.colors.size() ? row.colors[t] : c.accent;
                Draw::rounded(tile, 12.f, Draw::mix(swatch, LLColor4::white, .18f), swatch);
                if (hot(tile)) Draw::rounded(tile, 12.f, LLColor4(1.f, 1.f, 1.f, .12f), LLColor4(1.f, 1.f, 1.f, .12f));
                const bool on = fromList && tiles[t].value == current;
                const LLRect band(tile.mLeft, tile.mBottom + 22, tile.mRight, tile.mBottom);
                Draw::rounded(band, 12.f, LLColor4(0.f, 0.f, 0.f, .0f), LLColor4(0.f, 0.f, 0.f, .45f));
                AeloRPDraw::text(tiles[t].label, tile.getCenterX(), tile.mBottom + 12, LLColor4::white, true, w - 8, 1);
                if (on) Draw::ellipse(LLRect(tile.mRight - 18, tile.mTop - 8, tile.mRight - 8, tile.mTop - 18), LLColor4::white); // the chosen look
                const std::string value = tiles[t].value, id = row.ids.empty() ? std::string() : row.ids[0], apply = row.apply;
                if (fromList) mHits.push_back({tile, [this, id, value, apply](S32, bool) { set(id, value); if (!apply.empty()) press(apply); }});
                else mHits.push_back({tile, [this, value](S32, bool) { press(value); }});
            }
            break;
        }
        case SheetRow::Widget:
            break;
        }
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
    LLPanel::draw();
}

bool Sheet::handleMouseDown(S32 x, S32 y, MASK mask)
{
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
        if (it->rect.pointInRect(x, y))
        {
            mGrab = *it;
            mGrab.press(x, true);
            if (it->drag || it->hold)
            {
                mGrabbing = true;
                mNextRepeat = secondsNow() + .4; // a short pause before a held key repeats
                gFocusMgr.setMouseCapture(this);
            }
            return true;
        }
    return LLPanel::handleMouseDown(x, y, mask);
}

bool Sheet::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (mGrabbing)
    {
        mGrabbing = false;
        mActive = -1;
        if (gFocusMgr.getMouseCapture() == this) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    return LLPanel::handleMouseUp(x, y, mask);
}

bool Sheet::handleHover(S32 x, S32 y, MASK mask)
{
    if (mGrabbing && mGrab.drag && gFocusMgr.getMouseCapture() == this) { mGrab.press(x, false); hand(); return true; }
    for (const auto& hit : mHits) if (hit.rect.pointInRect(x, y)) { hand(); return true; }
    return LLPanel::handleHover(x, y, mask);
}

std::vector<SheetRow> Sheet::page(const std::string& name)
{
    using R = SheetRow;
    const auto section = [](std::string label) { R r; r.kind = R::Section; r.label = std::move(label); return r; };
    const auto note = [](std::string label, std::string id = {}) { R r; r.kind = R::Note; r.label = std::move(label); if (!id.empty()) r.ids = {std::move(id)}; return r; };
    const auto buttons = [](std::vector<std::string> ids, std::vector<std::string> names, bool primary = false)
        { R r; r.kind = R::Buttons; r.ids = std::move(ids); r.names = std::move(names); r.primary = primary; return r; };
    const auto toggle = [](std::string label, std::string id) { R r; r.kind = R::Toggle; r.label = std::move(label); r.ids = {std::move(id)}; return r; };
    const auto slider = [](std::string label, std::string id, float low, float high, float step, int digits, std::string unit = {})
        { R r; r.kind = R::Slider; r.label = std::move(label); r.ids = {std::move(id)}; r.low = low; r.high = high; r.step = step; r.digits = digits; r.unit = std::move(unit); return r; };
    const auto stepper = [](std::string label, std::string id, float low, float high, float step, int digits, std::string unit = {})
        { R r; r.kind = R::Stepper; r.label = std::move(label); r.ids = {std::move(id)}; r.low = low; r.high = high; r.step = step; r.digits = digits; r.unit = std::move(unit); return r; };
    const auto chips = [](std::string label, std::string id, std::string apply = {}, std::vector<std::string> names = {})
        { R r; r.kind = R::Chips; r.label = std::move(label); r.ids = {std::move(id)}; r.apply = std::move(apply); r.names = std::move(names); return r; };
    const auto widget = [](std::string id, int height) { R r; r.kind = R::Widget; r.ids = {std::move(id)}; r.height = height; return r; };

    if (name == "camera_content")
    {
        return {
            section("Free camera"),
            note("Fly the camera with W A S D, look with the mouse, roll with Q and E. Tab frees the cursor."),
            buttons({"flycam", "focus_self", "focus_selected"}, {"Free camera", "Focus on me", "Focus on subject"}, true),
            buttons({"focus_everyone"}, {"Focus on everyone in view"}),
            note("Click a head in the picture to keep it in focus. Click more to add people, and click one again to remove it."),
            section("Lens"),
            chips("LENS", "lens_mm", "apply_lens", {"18|18 mm", "24|24", "35|35", "50|50", "85|85", "135|135"}),
            stepper("Focal length", "lens_mm", 12.f, 200.f, 5.f, 0, " mm"),
            stepper("Roll", "roll", -180.f, 180.f, 1.f, 0, "\xC2\xB0"),
            stepper("Focus distance", "focus_distance", .1f, 256.f, .25f, 2, " m"),
            buttons({"apply_lens", "level_roll"}, {"Apply lens", "Level horizon"}),
            toggle("Lock focus to my subject", "focus_lock"),
            toggle("Keep the camera aimed at my subject", "follow_target"),
            section("Orbit"),
            buttons({"orbit_left", "orbit_right", "orbit_up", "orbit_down", "zoom_in", "zoom_out"}, {"\xE2\x97\x80 Left", "Right \xE2\x96\xB6", "\xE2\x96\xB2 Up", "\xE2\x96\xBC Down", "Zoom in", "Zoom out"}),
            note("Hold a button to keep moving."),
            section("Movement"),
            slider("Move speed", "AeloFlycamSpeed", .1f, 30.f, .1f, 1, " m/s"),
            slider("Movement glide", "AeloFlycamSmooth", 0.f, 1.f, .01f, 2),
            slider("Look glide", "AeloFlycamLookSmooth", 0.f, 1.f, .01f, 2),
            chips("INPUT", "input_device"),
            buttons({"controller_setup", "classic_camera"}, {"Controller settings", "Compact camera"}),
        };
    }
    if (name == "posing_content")
        return {
            section("Pose"),
            note("Pose your own avatar. It shows on your screen, and to the people in your shared photo session."),
            buttons({"pose_start", "pose_stop"}, {"Pose me", "Stop posing"}, true),
            widget("pose_bone", 28),
            buttons({"pose_rotate", "pose_move"}, {"Rotate", "Move"}),
            slider("X", "pose_x", -180.f, 180.f, .5f, 1),
            slider("Y", "pose_y", -180.f, 180.f, .5f, 1),
            slider("Z", "pose_z", -180.f, 180.f, .5f, 1),
            buttons({"pose_undo", "pose_reset"}, {"Undo", "Reset joint"}),
            section("Pose tools"),
            buttons({"pose_mirror_all", "pose_look", "pose_ground"}, {"Mirror", "Look at camera", "Rest on ground"}),
            chips("HANDS", "pose_hands", {}, {"Relaxed", "Open", "Soft grip", "Fists", "Point", "Peace"}),
            toggle("Symmetric editing", "pose_symmetric"),
            toggle("Keep my pose on the ground", "pose_keep_ground"),
            section("More"),
            toggle("Freeze other avatars' animations here", "freeze_avatars"),
            buttons({"advanced_pose"}, {"Pose library & advanced posing"}),
        };
    if (name == "composition_content")
        return {
            section("Guides"),
            toggle("Show composition guides", "guides"),
            chips("GRID", "grid_kind"),
            slider("Guide opacity", "guide_opacity", .1f, 1.f, .05f, 2),
            note("Guides are never in the photo."),
            section("Frame"),
            chips("SHAPE", "aspect", {}, {"Full", "1:1", "4:5", "3:4", "3:2", "16:9", "Custom"}),
            note("Export size is set in Subjects; the same frame is used for the preview and the saved file."),
            section("While framing"),
            toggle("Hide names and speech", "hide_tags"),
            toggle("Show my attached HUDs", "workspace_huds"),
        };
    if (name == "lighting_content")
    {
        R tiles; tiles.kind = R::Tiles; tiles.ids = {"light_day", "light_sunset", "light_night", "light_shared"};
        tiles.names = {"Daylight", "Golden hour", "Night", "Region"};
        tiles.colors = {LLColor4(.36f, .62f, .92f, 1.f), LLColor4(.95f, .55f, .25f, 1.f), LLColor4(.12f, .15f, .38f, 1.f), LLColor4(.45f, .5f, .55f, 1.f)};
        return {
            section("Light"),
            tiles,
            slider("Exposure", "RenderExposure", .5f, 4.f, .05f, 2),
            note("Lighting is personal to your view and goes back when you leave the studio."),
            toggle("Keep my lighting and effects when I leave", "keep_look"),
            section("More"),
            buttons({"lighting", "weather_studio"}, {"Sky & water presets", "Weather Studio"}),
        };
    }
    if (name == "effects_content")
    {
        R looks; looks.kind = R::Tiles; looks.ids = {"look"}; looks.apply = "apply_look";
        looks.colors = {LLColor4(.55f, .56f, .6f, 1.f), LLColor4(.12f, .12f, .13f, 1.f), LLColor4(.92f, .48f, .26f, 1.f), LLColor4(.1f, .5f, .5f, 1.f),
                        LLColor4(.78f, .52f, .86f, 1.f), LLColor4(.72f, .62f, .46f, 1.f), LLColor4(.62f, .8f, .95f, 1.f)};
        return {
            section("Looks"),
            looks,
            slider("Look strength", "AurexaEffectsLUTStrength", 0.f, 1.f, .01f, 2),
            section("Colour"),
            slider("Contrast", "AurexaGraphicsContrast", .5f, 2.f, .01f, 2),
            slider("Saturation", "AurexaGraphicsSaturation", 0.f, 2.5f, .01f, 2),
            slider("Warmth", "AurexaGraphicsWarmth", -1.f, 1.f, .01f, 2),
            slider("Vibrance", "AurexaEffectsVibrance", -1.f, 1.f, .01f, 2),
            section("Film"),
            slider("Grain", "AurexaEffectsGrain", 0.f, 1.f, .01f, 2),
            slider("Vignette", "AurexaEffectsVignette", 0.f, 1.f, .01f, 2),
            slider("Chromatic shift", "AurexaEffectsChromatic", 0.f, 1.f, .01f, 2),
            section("Lens effects"),
            toggle("Depth of field", "RenderDepthOfField"),
            stepper("Aperture", "CameraFNumber", .5f, 32.f, .1f, 1, " f"),
            toggle("Bloom", "RenderGlow"),
            toggle("Compare: show without colour effects", "compare"),
            buttons({"graphics"}, {"Full colour lab & saved looks"}),
        };
    }
    if (name == "scenes_content")
        return {
            section("Scenes"),
            note("A scene is a set of viewpoints the camera can glide between."),
            widget("scene_name", 28),
            widget("scenes", 28),
            section("Viewpoints"),
            buttons({"scene_setup"}, {"Frame a viewpoint with the free camera"}, true),
            widget("frame_name", 28),
            widget("frames", 28),
            buttons({"save", "recall", "remove"}, {"Save viewpoint", "Go to", "Remove"}),
            stepper("Travel time", "seconds", .1f, 120.f, .5f, 1, " s"),
            stepper("Hold time", "hold", 0.f, 120.f, .5f, 1, " s"),
            toggle("Ease into each viewpoint", "easing"),
            section("Play"),
            buttons({"play", "pause", "stop"}, {"Play", "Pause", "Stop"}, true),
            toggle("Loop", "loop"),
            toggle("Bring back saved lighting and effects", "restore_look"),
            toggle("Bring back my saved pose", "restore_pose"),
            toggle("Aim at the selected object", "track_selected"),
            section("Share"),
            buttons({"import", "export", "legacy_bookmarks", "shared_photo"}, {"Import", "Export", "Old bookmarks", "Shoot together"}),
        };
    if (name == "output_content")
        return {
            section("Photo size"),
            stepper("Width", "resolution", 256.f, 4096.f, 64.f, 0, " px"),
            stepper("Height", "image_height", 256.f, 4096.f, 64.f, 0, " px"),
            stepper("Delay before capture", "countdown", 0.f, 30.f, 1.f, 0, " s"),
            section("Transparent photo"),
            toggle("Transparent background: keep only my subjects", "cutout"),
            toggle("Keep my avatar", "keep_self"),
            toggle("Keep attachments on kept people", "keep_attachments"),
            section("Subjects"),
            widget("isolation_subject", 28),
            buttons({"add_subject", "use_selection", "pick_subject", "exclude_subject"}, {"Add person", "Add selection", "Pick in world", "Hide something"}, true),
            widget("subject_list", 120),
            buttons({"remove_subject", "reset_subjects"}, {"Remove selected", "Just me"}),
            note("", "subject_status"),
            section("Preview"),
            widget("photo_preview", 170),
            buttons({"standard_snapshot", "show_only"}, {"Sharing tools", "Show only\xE2\x80\xA6"}),
            note("", "alpha_note"),
        };
    if (name == "rp_graphics_content")
        return {
            section("Exposure & detail"),
            toggle("HDR tone mapping", "rp_RenderHDREnabled"),
            slider("Exposure", "rp_RenderExposure", .5f, 4.f, .01f, 2),
            slider("Sharpness", "rp_RenderCASSharpness", 0.f, 1.f, .01f, 2),
            section("Depth of field"),
            toggle("Depth of field", "rp_RenderDepthOfField"),
            stepper("Aperture", "rp_CameraFNumber", .5f, 32.f, .1f, 1, " f"),
            section("Shadows"),
            chips("SHADOWS", "rp_RenderShadowDetail", {}, {"Off", "Sun & moon", "Sun, moon & lights"}),
            slider("Shadow resolution", "rp_RenderShadowResolutionScale", .5f, 2.f, .25f, 2, "\xC3\x97"),
            toggle("Stable Aelo shadows", "rp_AeloStableShadowFilter"),
            slider("Shadow sharpness", "rp_AeloShadowSharpness", 0.f, 1.f, .05f, 2),
            slider("Shadow softness", "rp_RenderShadowBlurSize", 0.f, 3.f, .05f, 2),
            section("Light & surfaces"),
            toggle("Ambient occlusion", "rp_RenderDeferredSSAO"),
            toggle("Precision ambient occlusion", "rp_AeloPrecisionAO"),
            slider("Contact depth", "rp_AeloContactDepth", 0.f, 2.f, .05f, 2),
            chips("REFLECTIONS", "rp_RenderReflectionProbeDetail", {}, {"Static", "Static & dynamic", "Realtime"}),
            slider("Material glints", "rp_AeloMaterialGlints", 0.f, 1.f, .05f, 2),
            toggle("Bloom", "rp_RenderGlow"),
            slider("Highlight bloom", "rp_RenderGlowStrength", 0.f, 1.f, .01f, 2),
            buttons({"rp_reset_graphics"}, {"Back to my settings"}),
            note("These settings last for this photo session; leaving the studio puts yours back."),
        };
    return {};
}
}
