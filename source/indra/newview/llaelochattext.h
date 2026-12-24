/** The words of one chat message. They can be selected, also across several messages, and copied. LGPL-2.1-only. */
#pragma once
#include "lltextbox.h"
#include "llaelochattextpolicy.h"
#include <string>
#include <vector>

class LLChatEntry;
class LLMenuGL;

class AeloChatText final : public LLTextBox
{
public:
    ~AeloChatText();
    // What goes in front of it when you copy several messages, and what stands for a message without words.
    void copiesAs(const std::string& head, const std::string& instead);
    bool press(S32 x, S32 y, MASK mask); // also from an empty part of its message
    bool menu(S32 x, S32 y);

    bool handleMouseDown(S32 x, S32 y, MASK mask) override { return press(x, y, mask); }
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleRightMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    bool handleUnicodeCharHere(llwchar letter) override;
    void onFocusReceived() override;
    void onFocusLost() override;
    void draw() override;

    void copy() override;
    bool canCopy() const override;
    void paste() override; // goes where you type
    bool canPaste() const override;
    void selectAll() override;
    bool canSelectAll() const override { return true; }

protected:
    AeloChatText(const LLTextBox::Params& p);
    friend class LLUICtrlFactory;

private:
    using Span = AeloChatTextPolicy::Span;
    using Spot = AeloChatTextPolicy::Spot;
    Span picked() const;
    void pick(Span span);
    bool onLink(S32 x, S32 y);
    S32 letterAt(S32 x, S32 y) const { return getDocIndexFromLocalCoord(x, y, true); }
    std::vector<AeloChatText*> messages() const; // the whole conversation, oldest first
    void begin(S32 letter);
    void reach(S32 x, S32 y);
    void take(Spot from, Spot to);
    void answer(); // back to the box you type in
    LLChatEntry* box() const;
    static void unpick();

    LLWString mHead, mInstead;
    LLHandle<LLView> mMenu;
    S32 mDownX = 0, mDownY = 0;
    F64 mThird = 0.; // until then, one more click takes the whole message
    bool mLink = false, mMoved = false, mTaken = false;
};
