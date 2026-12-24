// SPDX-License-Identifier: LGPL-2.1-only
#pragma once
#include "llfloater.h"
#include "llframetimer.h"
#include "lluiimage.h"
#include "llrpoutfitcatalogpolicy.h"
#include <deque>
#include <map>
#include <set>

class LLIconCtrl;
class LLPanel;
class LLButton;
class LLTextBox;

namespace RPOutfitCatalog
{
void open(const std::string& reference = {});
void openSignIn();
void openMyUploads(const std::string& reference = {});
// Startup hook: call only after LLFontGL::loadCommonFonts(), before building the main view.
void registerLinks();

// The Outfit Catalog: collections as tabs over a window full of looks. A look
// opens as its own page: it turns on a stage, and beside it is the shop of
// that look, every piece with a button to wear it, to its store or to a
// Marketplace search. The search also finds products across all looks.
class Catalog final : public LLFloater
{
public:
    explicit Catalog(const LLSD& key) : LLFloater(key) {}
    bool matchesKey(const LLSD&) override { return true; }
    bool postBuild() override;
    void onOpen(const LLSD&) override;
    void onClose(bool quitting) override;
    void draw() override;
    void reshape(S32 width, S32 height, bool fromParent = true) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    void angle(int frame);
    void rotate(int steps) { angle(mFrame + steps); }
    // Called while the turn view is dragged: pauses the automatic turn.
    void grabbed() { mTurnPausedUntil = LLFrameTimer::getElapsedSeconds() + 5.; }

    // What the grid tiles and the piece list need to draw themselves.
    bool tileSelected(const LLSD& card) const { return mDetail.has("id") && card["id"].asString() == mDetail["id"].asString(); }
    bool saved(const LLSD& card) const;
    void openCard(const LLSD& card) { select(card); }
    void heart(const LLSD& card);
    void pieceAction(int index);

    const std::map<int, LLUUID>& ownedPieces() const { return mOwned; }
    const LLSD& detail() const { return mDetail; }

    // The shop of the open look, and the products found across looks.
    int shopFilter() const { return mShop; }
    std::string pieceFilter() const;
    void findLooksWith(const std::string& piece);
    const LLSD& products() const { return mProducts; }
    bool productOwned(int index) const { return mProductOwned.count(index) > 0; }
    void productAction(int index, int what);
    void moreProducts();

private:
    struct Tile { LLPanel* panel{}; LLIconCtrl* photo{}; LLSD card; };
    struct Image { LLUIImagePtr texture; F64 touched = 0.; std::size_t bytes = 0; S32 width = 0, height = 0; };
    void browse(bool reset = true, bool append = false);
    void populate(const LLSD&, bool append = false);
    void select(const LLSD&);
    void signIn();
    void poll();
    void action(const std::string&);
    void images();
    void image(const std::string&, LLIconCtrl*);
    void layout();
    void place();
    void status(const std::string&);
    bool current() const;
    void clear();
    void controls(bool loaded);
    void loadCache();
    void saveCache();
    void home();
    void createCard();
    void setReviewer(bool enabled);
    void resetSearch(const std::string& category);
    void setCategory(const std::string& category);
    void uploads();
    void authentication(Policy::SignIn, const std::string& message = {});
    void stopSignIn(Policy::SignIn, const std::string& message = {});
    void findOwned();
    void wearOwned(bool trying);
    void undoTry();
    int filterCount() const;
    void drawChrome();
    void drawDetail();
    void closeLook();
    void refresh();
    void setScope(bool on);
    void browseProducts(bool append);
    void findOwnedProducts();
    void shop(const LLSD& piece, const LLUUID& owned);

    std::vector<Tile> mTiles;
    std::map<std::string, Image> mImages;
    std::map<std::string, bool> mPendingImages;
    std::map<std::string, F64> mFailedImages;
    std::map<std::string, bool> mSaved;
    std::map<int, LLUUID> mOwned;
    std::vector<LLUUID> mBeforeTry, mTried;
    LLSD mPage, mDetail;
    LLSD mDisk;
    LLUUID mSession;
    LLUUID mProofNotification;
    Policy::SignIn mSignIn = Policy::SignIn::SignedOut;
    std::string mBase, mToken, mNextCursor, mCursor, mVerifier, mDevice;
    std::string mCreatorFilter, mCreatorName;
    std::string mPendingReference;
    std::string mCategory = "new", mStyle;
    std::string mStatus;
    std::vector<std::string> mBack;
    LLView* mPieces = nullptr;
    LLView* mProductList = nullptr;
    LLSD mProducts;
    std::map<int, LLUUID> mProductOwned;
    std::string mProductCursor;
    S32 mGridRight = 0;
    int mShop = 0; // 0 all, 1 to buy, 2 owned, 3 free
    bool mLookOpen = false, mProductScope = false;
    U64 mRevision = 0, mSelection = 0, mAuth = 0;
    U64 mLifetime = 0;
    F64 mNextPoll = 0., mExpires = 0., mNextImages = 0.;
    F64 mAccessUntil = 0.;
    F64 mNextTurn = 0., mTurnPausedUntil = 0.;
    int mFrame = 0;
    bool mBuilt = false, mBusy = false, mPolling = false, mAppending = false, mFailed = false;
    bool mAnonymous = false;
    bool mReviewer = false;
    bool mOffline = false, mCacheDirty = false, mCacheBusy = false;
    F64 mCacheAt = 0.;
};
}
