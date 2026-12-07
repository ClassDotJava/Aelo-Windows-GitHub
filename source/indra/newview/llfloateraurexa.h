/** Aelo Inventory workspace. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_LLFLOATERAUREXA_H
#define LL_LLFLOATERAUREXA_H
#include "llfloatersidepanelcontainer.h"
#include <string>
#include <vector>
class LLSidepanelInventory;
class LLFloaterAurexa final : public LLFloaterSidePanelContainer
{
    friend class LLFloaterReg;
public:
    explicit LLFloaterAurexa(const LLSD& key);
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    void reshape(S32 width, S32 height, bool called_from_parent = true) override;
    std::vector<LLUUID> creatorSelection() const;
private:
    LLSidepanelInventory* mInventory = nullptr;
    void drawFloaterContent() override { layoutRedesign(); }
    void layoutRedesign();
    void paintRedesign();
    void showFolder(const LLUUID& id);
    std::string mView = "view_all", mSelectedName;
    S32 mChip = 0, mSelectedCount = 0, mFoldersHeadingY = 0, mListHeadingY = 0;
    LLUUID mSelectedItem;
    bool mSelectedWearable = false;
    LLSD mPendingOpen;
    void applyOpenRequest();
    bool mAwaitingInventory=true,mPendingInbox=false;F64 mNextReady=0.;
};
#endif
