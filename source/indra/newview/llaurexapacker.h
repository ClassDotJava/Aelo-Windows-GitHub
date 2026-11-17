/** Aelo packing workbench. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_PACKER_H
#define LL_AUREXA_PACKER_H
#include "llfloater.h"
#include "llvoinventorylistener.h"
#include "llframetimer.h"
#include <vector>
#include <set>
class LLViewerInventoryItem;
class LLFloaterAurexaPacker final : public LLFloater, public LLVOInventoryListener
{
public:
    explicit LLFloaterAurexaPacker(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    void inventoryChanged(LLViewerObject*, LLInventoryObject::object_list_t*, S32, void*) override;
private:
    struct Entry { LLUUID id, asset; std::string name; LLAssetType::EType type; U32 checksum; };
    void capture(); void target(); void preview(); void pack(); void cancel(); void reload(); void copyScript();
    void report(const std::string& text); void controls();
    LLViewerObject* destination() const;
    bool eligible(LLViewerInventoryItem*, LLViewerObject*) const;
    std::vector<LLUUID> mSources;
    std::vector<Entry> mPlan, mSent;
    std::set<std::string> mExisting;
    LLUUID mTarget, mRegion, mAccount;
    bool mReady=false, mSending=false, mVerify=false;
    size_t mNext=0;
    LLFrameTimer mTimer, mWait;
};
#endif
