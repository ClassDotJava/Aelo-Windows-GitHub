/** Aelo Inventory workspace. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_LLFLOATERAUREXA_H
#define LL_LLFLOATERAUREXA_H
#include "llfloatersidepanelcontainer.h"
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
    bool mCompactLayouts = false;
    bool mIsCompact = false;
    bool mShowGuide = true;
    bool mShowCompactGuide = false;
    void layoutInventory();
    void showFolder(const LLUUID& id);
    LLSD mPendingOpen;
    void applyOpenRequest();
    bool mAwaitingInventory=true,mPendingInbox=false;F64 mNextReady=0.;
};
#endif
