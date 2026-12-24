/** Decorator Mode's one panel: your projects, their furniture, placing it and saved layouts. LGPL-2.1-only. */
#pragma once
#include "rpcreatormode/llrpcreatordraw.h"
#include "llaelodecoratorstore.h"
#include <set>
#include <utility>

class LLLineEditor;

class LLAeloDecoratorPanel final : public LLRPCreatorPane
{
public:
    void build();
    void leaving(); // the window is closing
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* data, EAcceptance* accept, std::string& tooltip) override;

protected:
    void paint() override;
    void press(const std::string& id) override;
    void slide(const std::string& id, F32 value, bool first, bool done) override;
    bool carry(const std::string& id) override;

private:
    enum class Tab { Furniture, Place, Layouts };
    enum class Open { None, Projects, Add, Piece };
    struct Choice { std::string id, label; bool on = false; std::string hint; bool warm = false; };
    struct Found { LLUUID id; std::string name, folder; bool have = false; };

    S32 left() const;
    S32 right() const;
    S32 width() const { return getRect().getWidth(); }
    void show(Tab tab);
    void show(Open open);
    void say(const std::string& text);

    // ---- pieces every page is made of
    S32 heading(S32 y, const std::string& label, const std::string& link = std::string(), const std::string& id = std::string(), const std::string& hint = std::string());
    S32 words(S32 y, const std::string& text);
    void between(const LLRect& box, const std::string& id, const std::vector<std::string>& labels, S32 chosen, const std::vector<std::string>& hints);
    S32 chips(S32 y, const std::vector<Choice>& list, S32 high = 30, std::vector<std::pair<LLRect, std::string>>* boxes = nullptr);
    S32 big(S32 y, const std::string& id, const std::string& label, bool main, bool enabled = true, const std::string& hint = std::string());
    S32 pair(S32 y, const std::string& id, const std::string& label, bool enabled, const std::string& other, const std::string& otherLabel, bool otherEnabled,
             const std::string& hint = std::string(), const std::string& otherHint = std::string());
    S32 option(S32 y, const std::string& id, const std::string& label, bool on, const std::string& hint = std::string());
    S32 note(S32 y, const std::string& text, const std::string& id, const std::string& label, const std::string& hint);
    S32 measure(S32 y, const std::string& label, const std::string& id, F32 share, const std::string& value, const std::string& hint, bool enabled = true);
    S32 check(S32 y, const std::string& label, bool good, const std::string& side);
    S32 naming(S32 y, const std::string& key, const std::string& empty);
    void field(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty, const std::string& hint = std::string());
    void search(const LLRect& box, const std::string& key, const std::string& value, const std::string& empty);
    void cross(const LLRect& box, const std::string& key, F32 here);
    F32 able(const std::string& id, bool on) { return ease("able" + id, on ? 1.f : 0.f); }

    // ---- typing
    void type(const std::string& key, const std::string& text);
    void finishTyping(bool keep, bool entered = false);
    void live(const std::string& key, const std::string& text);
    void typed(const std::string& key, const std::string& text);

    // ---- the pages
    void header();
    void footer();
    S32 furniture(S32 y);
    S32 details(S32 y, AeloDecoratorStore::Piece& piece);
    S32 adding(S32 y);
    S32 projects(S32 y);
    S32 place(S32 y);
    S32 layouts(S32 y);
    void look();              // searches your inventory for the Add page
    void addPicked();
    bool wanted(const AeloDecoratorStore::Piece& piece) const;

    Tab mTab = Tab::Furniture;
    Open mOpen = Open::None;
    LLRect mBody, mTypeBox;
    LLLineEditor* mType = nullptr;
    std::string mTyping, mTypingWas, mNaming, mFind, mInventory, mPiece, mAsk, mSay;
    bool mTypeSeen = false, mTypeNew = false, mBoxedOnly = false, mLooked = false;
    F64 mTypeSince = 0., mLookAt = 0., mAskUntil = 0., mSayUntil = 0.;
    S32 mCat = -1, mInto = -1;
    F32 mTurned = .42f, mTurnFrom = 0.f, mTurnAt = 0.f;
    std::map<std::string, S32> mSegment;
    std::vector<Found> mFound;
    std::set<LLUUID> mPicked;
    std::vector<std::pair<LLRect, std::string>> mCatBoxes;
};
