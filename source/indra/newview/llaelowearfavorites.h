// Wearable favorites: a small window you can leave open. Everything starred in
// your inventory is in it, one double click from being worn.
#pragma once

#include "llfloater.h"
#include "llinventoryobserver.h"

class LLButton;
class LLFilterEditor;
class LLScrollListCtrl;

class LLFloaterAeloWearFavorites : public LLFloater, public LLInventoryObserver
{
public:
    explicit LLFloaterAeloWearFavorites(const LLSD& key);
    ~LLFloaterAeloWearFavorites() override;

    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    void changed(U32 mask) override;

private:
    void fill();                            // the list as it should be now
    void buttons();                         // what the buttons say for what is picked
    uuid_vec_t picked() const;
    void act(const uuid_vec_t& ids);

    LLScrollListCtrl* mList = nullptr;
    LLFilterEditor* mFilter = nullptr;
    LLButton* mWear = nullptr;
    LLButton* mFind = nullptr;
    LLButton* mUnstar = nullptr;
    uuid_vec_t mStarred;    // every favorite, as the inventory last had them
    std::string mShown;     // what the list holds: it is rebuilt only when this changes
    bool mDirty = true;     // the inventory changed since mStarred was read
    F64 mReadAt = 0.;       // not read again before this: a busy inventory changes many times a second
    F64 mLookAt = 0.;       // when to check again what is worn
};
