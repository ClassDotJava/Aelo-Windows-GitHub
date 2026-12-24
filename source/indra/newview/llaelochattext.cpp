/** The words of one chat message. They can be selected, also across several messages, and copied. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelochattext.h"
#include "llaurexaprofiledraw.h"
#include "llaurexathemepalette.h"
#include "llchatentry.h"
#include "llclipboard.h"
#include "llfloaterimsessiontab.h"
#include "llfocusmgr.h"
#include "llmenugl.h"
#include "llscrollcontainer.h"
#include "lluictrlfactory.h"
#include "llviewermenu.h"
#include "llwindow.h"
#include <algorithm>

namespace Policy = AeloChatTextPolicy;

namespace
{
// There is one selection at a time, in one conversation. This is where it started.
struct Start { LLHandle<LLView> message; S32 letter = 0; };
Start& start() { static Start one; return one; }

constexpr S32 kSlip = 3; // a click may move this far and still be a click
constexpr F64 kThirdClick = .4;
}

AeloChatText::AeloChatText(const LLTextBox::Params& p) : LLTextBox(p) {}

AeloChatText::~AeloChatText()
{
    if (auto* menu = mMenu.get()) menu->die();
}

void AeloChatText::copiesAs(const std::string& head, const std::string& instead)
{
    mHead = utf8str_to_wstring(head);
    mInstead = utf8str_to_wstring(instead);
}

AeloChatText::Span AeloChatText::picked() const
{
    const S32 letters = getLength();
    return {llclamp(llmin(mSelectionStart, mSelectionEnd), 0, letters), llclamp(llmax(mSelectionStart, mSelectionEnd), 0, letters)};
}

void AeloChatText::pick(Span span)
{
    mIsSelecting = false;
    mSelectionStart = span.from;
    mSelectionEnd = span.to;
    mTaken = !span.empty();
}

std::vector<AeloChatText*> AeloChatText::messages() const
{
    std::vector<AeloChatText*> out;
    const LLView* row = getParent();
    const LLView* list = row ? row->getParent() : nullptr;
    if (!list) return out;
    // The newest one is the first child.
    const auto& rows = *list->getChildList();
    for (auto it = rows.rbegin(); it != rows.rend(); ++it)
        for (auto* child : *(*it)->getChildList())
            if (auto* text = dynamic_cast<AeloChatText*>(child)) { out.push_back(text); break; }
    std::stable_sort(out.begin(), out.end(), [](const AeloChatText* a, const AeloChatText* b) { return a->getParent()->getRect().mTop > b->getParent()->getRect().mTop; });
    return out;
}

void AeloChatText::unpick()
{
    if (auto* first = dynamic_cast<AeloChatText*>(start().message.get())) for (auto* text : first->messages()) text->pick({});
    start().message.markDead();
}

void AeloChatText::begin(S32 letter)
{
    unpick();
    start().message = getHandle();
    start().letter = letter;
}

void AeloChatText::take(Spot from, Spot to)
{
    const auto list = messages();
    const bool several = from.message != to.message;
    for (S32 i = 0; i < S32(list.size()); ++i)
    {
        list[i]->pick(Policy::span(i, list[i]->getLength(), from, to));
        // A picture without words comes along when the messages around it do.
        if (several && !list[i]->getLength() && i >= llmin(from.message, to.message) && i <= llmax(from.message, to.message)) list[i]->mTaken = true;
    }
}

// Selects from where you started to the pointer, whichever message that is over.
void AeloChatText::reach(S32 x, S32 y)
{
    if (auto* scroll = getParentByType<LLScrollContainer>())
    {
        S32 sx = 0, sy = 0;
        localPointToOtherView(x, y, &sx, &sy, scroll);
        scroll->autoScroll(sx, sy);
    }
    const auto list = messages();
    const auto first = std::find(list.begin(), list.end(), start().message.get());
    if (first == list.end()) { unpick(); return; }
    const LLView* rows = getParent()->getParent();
    S32 rx = 0, ry = 0;
    localPointToOtherView(x, y, &rx, &ry, rows);
    S32 over = S32(list.size()) - 1;
    for (S32 i = 0; i < S32(list.size()); ++i) if (ry >= list[i]->getParent()->getRect().mBottom) { over = i; break; }
    S32 tx = 0, ty = 0;
    localPointToOtherView(x, y, &tx, &ty, list[over]);
    // Beside the words the nearest letter counts; above or below them, all of them do.
    const S32 high = list[over]->getRect().getHeight();
    const S32 letter = ty >= high ? 0 : ty < 0 ? list[over]->getLength() : list[over]->letterAt(tx, ty);
    take({S32(first - list.begin()), start().letter}, {over, letter});
}

bool AeloChatText::onLink(S32 x, S32 y)
{
    const auto segment = getSegmentAtLocalPos(x, y);
    return segment && segment->getStyle() && segment->getStyle()->isLink() && getSegmentAtLocalPos(x, y, false) == segment;
}

bool AeloChatText::press(S32 x, S32 y, MASK mask)
{
    mDownX = x;
    mDownY = y;
    mLink = onLink(x, y);
    mMoved = false;
    if (LLFrameTimer::getElapsedSeconds() < mThird && getLength())
    {
        mThird = 0.;
        begin(0);
        pick({0, getLength()});
        setFocus(true);
        return true;
    }
    const auto* first = start().message.get();
    if ((mask & MASK_SHIFT) && first && first->getParent() && getParent() && first->getParent()->getParent() == getParent()->getParent())
    {
        mMoved = true;
        reach(x, y);
    }
    else begin(letterAt(x, y));
    gFocusMgr.setMouseCapture(this);
    return true;
}

bool AeloChatText::handleHover(S32 x, S32 y, MASK mask)
{
    if (hasMouseCapture())
    {
        if (std::abs(x - mDownX) > kSlip || std::abs(y - mDownY) > kSlip) mMoved = true;
        if (mMoved) reach(x, y);
        getWindow()->setCursor(mLink && !mMoved ? UI_CURSOR_HAND : UI_CURSOR_IBEAM);
        return true;
    }
    if (LLTextBox::handleHover(x, y, mask)) return true; // a link
    getWindow()->setCursor(UI_CURSOR_IBEAM);
    return true;
}

bool AeloChatText::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (!hasMouseCapture()) return LLTextBox::handleMouseUp(x, y, mask);
    if (!mMoved)
    {
        // Only a link does something when you click it, and it may close this window.
        if (mLink) return LLTextBox::handleMouseUp(x, y, mask);
        gFocusMgr.setMouseCapture(nullptr);
        return true;
    }
    reach(x, y);
    gFocusMgr.setMouseCapture(nullptr);
    if (canCopy()) setFocus(true); // so that Ctrl+C copies it
    return true;
}

bool AeloChatText::handleDoubleClick(S32 x, S32 y, MASK)
{
    mThird = LLFrameTimer::getElapsedSeconds() + kThirdClick;
    const Span span = Policy::word(getWText(), getDocIndexFromLocalCoord(x, y, false), [](llwchar letter) { return LLWStringUtil::isPartOfWord(letter); });
    begin(span.from);
    pick(span);
    if (!span.empty()) setFocus(true);
    return true;
}

bool AeloChatText::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    // A link has a menu of its own, unless it is part of what you selected.
    if (!picked().holds(letterAt(x, y)) && LLTextBox::handleRightMouseDown(x, y, mask)) return true;
    return menu(x, y);
}

bool AeloChatText::menu(S32 x, S32 y)
{
    if (!gMenuHolder) return false;
    if (auto* old = mMenu.get()) old->die();
    LLMenuGL::Params params;
    params.name = "Chat text";
    params.visible = false;
    auto* menu = LLUICtrlFactory::create<LLMenuGL>(params);
    gMenuHolder->addChild(menu);
    mMenu = menu->getHandle();
    const auto add = [&](const char* label, void (*work)(AeloChatText&))
    {
        LLMenuItemCallGL::Params item;
        item.name = label;
        item.label = label;
        auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(item);
        entry->setClickCallback([me = getHandle(), work](LLUICtrl*, const LLSD&) { if (auto* text = dynamic_cast<AeloChatText*>(me.get())) work(*text); });
        menu->addChild(entry);
    };
    if (canCopy()) add("Copy", [](AeloChatText& text) { text.copy(); });
    if (getLength()) add("Copy message", [](AeloChatText& text) { LLClipboard::instance().copyToClipboard(text.getWText(), 0, text.getLength()); });
    add("Select all", [](AeloChatText& text) { text.selectAll(); });
    LLMenuGL::showPopup(this, menu, x, y);
    return true;
}

bool AeloChatText::canCopy() const
{
    const auto list = messages();
    return std::any_of(list.begin(), list.end(), [](const AeloChatText* text) { return text->mTaken; });
}

void AeloChatText::copy()
{
    std::vector<Policy::Piece<LLWString>> list;
    for (const auto* text : messages()) if (text->mTaken) list.push_back({text->mHead, text->getWText(), text->mInstead, text->picked()});
    const LLWString all = Policy::copied(list);
    if (!all.empty()) LLClipboard::instance().copyToClipboard(all, 0, S32(all.size()));
}

void AeloChatText::selectAll()
{
    const auto list = messages();
    if (list.empty()) return;
    list.front()->begin(0);
    take({0, 0}, {S32(list.size()) - 1, list.back()->getLength()});
    setFocus(true);
}

LLChatEntry* AeloChatText::box() const
{
    auto* window = getParentByType<LLFloaterIMSessionTab>();
    return window ? window->findChild<LLChatEntry>("chat_editor") : nullptr;
}

void AeloChatText::answer()
{
    if (auto* entry = box()) entry->setFocus(true);
}

bool AeloChatText::canPaste() const
{
    const auto* entry = box();
    return entry && entry->canPaste();
}

void AeloChatText::paste()
{
    if (auto* entry = box()) { entry->setFocus(true); entry->paste(); }
}

bool AeloChatText::handleKeyHere(KEY key, MASK mask)
{
    if (mask == MASK_CONTROL && (key == 'C' || key == KEY_INSERT)) { copy(); return true; }
    if (mask == MASK_CONTROL && key == 'A') { selectAll(); return true; }
    if (mask == MASK_NONE && key == KEY_ESCAPE && canCopy()) { unpick(); answer(); return true; }
    if (mask == MASK_NONE && key == KEY_RETURN) { answer(); return true; }
    return LLTextBox::handleKeyHere(key, mask);
}

// Just go on typing: the words land where they always do.
bool AeloChatText::handleUnicodeCharHere(llwchar letter)
{
    auto* entry = letter >= 0x20 && letter != 0x7F ? box() : nullptr;
    if (!entry) return false;
    entry->setFocus(true);
    return entry->handleUnicodeChar(letter, false);
}

void AeloChatText::onFocusReceived()
{
    LLTextBox::onFocusReceived();
    gEditMenuHandler = this;
}

void AeloChatText::onFocusLost()
{
    LLTextBox::onFocusLost();
    if (gEditMenuHandler == this) gEditMenuHandler = nullptr;
}

void AeloChatText::draw()
{
    const Span span = picked();
    if (span.empty()) { LLTextBox::draw(); return; }
    reflow();
    // Strong enough to see on any bubble, light enough to read through.
    const bool here = dynamic_cast<const AeloChatText*>(gFocusMgr.getKeyboardFocus()) || dynamic_cast<const AeloChatText*>(gFocusMgr.getMouseCapture());
    const LLColor4 tint = AurexaProfileDraw::mix(AurexaThemePalette::current().accent, mReadOnlyFgColor.get(), .45f) % ((here ? .42f : .28f) * getDrawContext().mAlpha);
    for (LLRect line : getSelectionRects())
    {
        line.translate(mDocumentView->getRect().mLeft, mDocumentView->getRect().mBottom);
        line.mLeft -= 1;
        line.mRight = llmax(line.mRight + 1, line.mLeft + 5);
        AurexaProfileDraw::rounded(line, 3.f, tint, tint);
    }
    // The words keep their own colour on it.
    const S32 from = mSelectionStart, to = mSelectionEnd;
    mSelectionStart = mSelectionEnd = 0;
    LLTextBox::draw();
    mSelectionStart = from;
    mSelectionEnd = to;
}
