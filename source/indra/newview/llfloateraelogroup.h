/** Aelo group window from the redesign. LGPL-2.1-only. */
#pragma once

#include "llaeloscrollfloater.h"
#include "llrect.h"
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

class LLLineEditor;

// One group at a glance: its insignia, name, founder and size, your title
// and tag, the things you do most (chat, call, notices, invite), its charter
// and a searchable member list. Everything the stock group window offers is
// still one click away under All settings.
class LLFloaterAeloGroup final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloGroup(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleDoubleClick(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

    // Opens the stock group window (all settings, roles, land, notices).
    static void showClassic(const LLUUID& group, bool notices);

private:
    struct Hit
    {
        LLRect rect;
        std::function<void()> click, twice;
    };
    void request(bool members);
    void hit(const LLRect& box, std::function<void()> click, std::function<void()> twice = {});
    bool over(const LLRect& box) const;
    void pill(const std::string& label, const std::string& icon, const LLRect& box, bool primary, std::function<void()> click);
    void drawAbout(const LLRect& area);
    void drawMembers(const LLRect& area);

    LLUUID mGroup;
    std::string mTab = "about";
    std::vector<Hit> mHits;
    LLLineEditor* mFilter = nullptr;
    S32 mScroll = 0, mMaxScroll = 0, mMouseX = -1, mMouseY = -1;
    F64 mNextRequest = 0.;
    bool mMembersAsked = false, mTitlesOpen = false, mConfirmLeave = false;
    F64 mLeaveUntil = 0.;
    std::string mToast;
    F64 mToastUntil = 0.;
};
