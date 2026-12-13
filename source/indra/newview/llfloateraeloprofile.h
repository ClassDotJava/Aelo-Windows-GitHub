/** Aelo Profile window from the redesign. LGPL-2.1-only. */
#pragma once

#include "llavatarpropertiesprocessor.h"
#include "llfloater.h"
#include "llpointer.h"
#include "llrect.h"
#include "lluuid.h"
#include <string>
#include <utility>
#include <vector>

class LLViewerFetchedTexture;

// Cover and identity, the main actions, then About, Picks, Groups,
// Classifieds and Notes as tabs. Editing your own profile and everything the
// older window offers stays in "Full profile".
class LLFloaterAeloProfile final : public LLFloater, public LLAvatarPropertiesObserver
{
public:
    explicit LLFloaterAeloProfile(const LLSD& key);
    ~LLFloaterAeloProfile() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    void processProperties(void* data, EAvatarProcessorType type) override;

private:
    void showTab(const std::string& tab);
    void layout();
    // Your own avatar ID, names, links and location, each with one-click copy.
    struct Detail { std::string label, value; };
    std::vector<Detail> details() const;
    void copyDetail(const std::string& what, const std::string& value);
    void drawDetails(const LLRect& area);
    S32 appearance() const;     // 0 full decorations, 1 calm, 2 plain (AeloProfileAppearance)
    bool stickersShown() const;
    LLUUID mAvatar;
    std::string mTab = "about";
    std::string mAbout, mNotes;
    LLDate mBorn;
    bool mLoaded = false;
    LLUUID mImage;
    LLPointer<LLViewerFetchedTexture> mTexture;
    std::vector<std::pair<LLUUID, std::string>> mGroups, mPicks;
    std::vector<std::pair<LLRect, LLUUID>> mGroupHits;
    LLRect mSeeAllGroups;
    std::vector<std::pair<LLRect, Detail>> mDetailHits;
    std::string mCopied;        // which detail was just copied
    F64 mCopiedUntil = 0.;
    S32 mAppearanceOverride = -1; // Readable / Show art for this window only
    // The equipped frame's inner edge: everything sits inside it.
    S32 mInL = 0, mInT = 0, mInR = 0, mInB = 0;
    bool mHasActivity = false;
    bool mEditing = false;      // editing your own About text in place
    std::string mSaveNote;      // "Saved", "Could not save" under the editor
    F64 mSaveNoteUntil = 0.;
};
