/** Wardrobe & Vault inventory floater. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llfloater.h"
#include "llaurexarpinventorybatch.h"
#include <memory>
#include <unordered_set>

class LLFloaterAurexaRPInventory final : public LLFloater
{
public:
    explicit LLFloaterAurexaRPInventory(const LLSD& key);
    ~LLFloaterAurexaRPInventory() override;
    static bool available();
    static bool showFromClassic(LLFloater& classic);
    static void startAutopilot();
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool appQuitting) override;
    bool handleKeyHere(KEY key,MASK mask) override;
    void reshape(S32 width,S32 height,bool calledFromParent=true) override;
    void draw() override;
private:
    class Session;
    std::unique_ptr<Session> mSession;
    LLHandle<LLFloater> mClassic;
    LLUUID mSelected;
    LLUUID mAnchor;
    std::unordered_set<LLUUID> mSelection;
    RPInventory::MovePlan mReview,mBatch,mLastBatch;
    std::string mOperationStatus;
    std::string mBatchLabel,mBatchRule,mBatchReview,mBatchDestination;
    std::string mExpandedProduct;
    size_t mNextMove=0,mMoved=0,mSkipped=0,mAlreadyThere=0,mMatches=0,mIndexed=0;
    F64 mNextBatchAt=0.;
    U64 mFolderRequest=0;
    bool mUndoing=false,mIndexLoading=true,mReady=false,mPickingMove=false,mDrawerVisible=true,mCreatingFolder=false;
    bool mCompactLayouts=false;
    std::vector<LLUUID> selection() const;
    void clearSelection();
    void setIndexStatus(size_t matches,size_t indexed,bool loading);
    void setDrawer(bool visible);
    void layoutCompactControls();
    void fitToolbar();
    void wearSelection(bool add);
    void requestMove(const LLUUID& folder,bool trash);
    void reviewMove(RPInventory::MovePlan plan);
    void startBatch(RPInventory::MovePlan plan,bool undo);
    void tickBatch();
    void renameSelection();
    void editTags();
    void resizeRail(S32 width);
    void showVariants(const LLUUID& representative,const LLUUID& selected);
    void refreshDetails(const LLUUID& id);
};
