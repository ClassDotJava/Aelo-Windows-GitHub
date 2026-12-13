/** Aelo decorations. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include "llfloater.h"
#include "llaurexatextfx.h"
#include "lluuid.h"
#include "lluiimage.h"
#include "v4color.h"
#include <set>
#include <vector>
#include <array>
#include <map>
#include <functional>
class LLIconCtrl;class LLTextBox;class LLButton;
class LLVector3;
class LLTexture;
namespace AurexaShop {
void registerStoreItems(const LLSD&);
LLUIImagePtr storeItemPreview(const std::string&,bool animate=false);
void registerDetailUI();void openAccount(bool create=false);
LLSD profileStickers(const LLUUID&);std::string stickerAssetURL(const std::string&);
void loadStickers(std::function<void(LLSD)>);void saveStickers(const LLSD&,S32,bool,std::function<void(LLSD)>);
std::string roleLabel(const LLUUID& avatar);
LLSD roleStyle(const LLUUID& avatar);
bool socialAvailable();
// Hair and jewelry motion, see llaelomotionshare.h.
std::string motionToken();
void motion(const std::string& path,const LLSD& body,std::function<void(LLSD)> done);
LLSD accountBadges(const LLUUID& avatar, bool profileOpen = true);
void requestActivity(const std::string& action,const LLSD& body,std::function<void(LLSD)> done);
std::string musicLabel(const LLUUID& avatar);
void drawMusicIcon(const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,F32 x,F32 y,F32 alpha);
void updateExperience();
void syncThemes();
bool ownsTheme(const std::string& style);
std::string themeStatus();
void applyTheme(const std::string& style);
void acceptThemeAccount(const LLSD& account);
LLUIImagePtr chatImage();
LLColor4 chatInk();
void drawChatBubble(const LLRect& rect,F32 age,bool own,F32 alpha=1.f);
void drawChatBubble(const LLRect& rect,F32 age,bool own,F32 alpha,bool topCap,bool bottomCap);
bool chatStyled();
bool chatUsesArtwork();
LLColor4 chatSurface(bool mine=false);
LLColor4 chatText(bool mine,F32 age);
S32 chatPadding(S32 width,bool compact=false);
std::array<S32,4> chatInsets(S32 width,bool compact=false,bool topCap=true,bool bottomCap=true);
AurexaTextFX::Settings chatGlyphEffect(const LLUUID& sender,bool dark);
AurexaTextFX::Settings chatGlyphEffect(const LLUUID& sender,const LLColor4& surface);
AurexaTextFX::Settings previewGlyphEffect(const std::string& style,bool dark,bool animate=true);
F32 chatTextShift(bool mine,F32 age);
F32 chatArrival(F32 elapsed);
F32 chatFade(F32 elapsed);
// True when the opted-in chat cue handles the notification, including during its cooldown.
bool notifyChat();
// Plays the equipped chat pack's or theme's premium message cue (shared cooldown).
bool playMessageCue();
void nameEffect(const LLUUID& avatar,LLColor4& color,bool light=false);
bool nameTagsEnabled();
bool nameTagPortraitEnabled();
std::array<S32,4> nameTagInsets(const LLUUID& avatar);
// Width / height of an uploaded name tag artwork (0 when none or still loading).
F32 nameTagArtAspect(const LLUUID& avatar);
// Smallest name tag that shows a built-in artwork whole (false when none).
bool nameTagPlate(const LLUUID& avatar,F32& width,F32& height);
bool nameTagEquipped(const LLUUID& avatar);
bool nameTagLightSurface(const LLUUID& avatar);
bool drawNameTag(const LLUUID& avatar,const LLVector3& origin,const LLVector3& xAxis,const LLVector3& yAxis,const LLRect& rect,F32 alpha);
bool drawEquippedCardBackground(const LLUUID& avatar, LLView* panel, F32 opacity = 1.f);
std::array<S32,4> profileFrameInsets(const LLUUID& avatar,const LLRect* bounds=nullptr);
void drawActivityBackground(const LLUUID& avatar, const LLRect& rect, const std::string& style);
void drawCardFrame(const LLUUID& avatar, LLView* panel);
void drawProfile(const LLUUID& avatar, LLView* panel, LLView* banner, LLView* picture);
bool profileBorderEquipped(const LLUUID& avatar);
LLRect profilePortraitRect(const LLUUID& avatar,const LLRect& outer);
bool drawProfilePortrait(const LLUUID& avatar,const LLRect& box,LLTexture* image,F32 alpha);
// The equipped avatar border's ring art over a picture drawn at rect.
void drawPortraitBorder(const LLUUID& avatar,const LLRect& rect,F32 alpha=1.f);
// Edit profile: what you own ({"items":[{id,kind,name}],"equipped":{}} or
// {"error"}), wearing one item, and trying items on before keeping them.
void loadWardrobe(std::function<void(LLSD)> done);
void equipItem(const std::string& kind,const std::string& item,std::function<void(LLSD)> done);
void setTryOn(const std::string& kind,const std::string& item);
void clearTryOn();
LLSD equipped(const LLUUID& avatar);
}
class LLFloaterAurexaShop final : public LLFloater {
public:
 explicit LLFloaterAurexaShop(const LLSD& key):LLFloater(key){}
 bool postBuild() override;
 void onOpen(const LLSD& key) override;
 void onClose(bool quitting) override;
 void draw() override;
 void connectCode(const std::string& code);
 void marketplaceAction(const std::string& action,const std::string& item="");
private:
 void showMarketplace(const std::string& page="discover");
 void showNativeShop();
 void request(const std::string& path, const LLSD& data=LLSD(),bool quiet=false);
 void result(const std::string& path,const LLSD& data,bool quiet=false);
 void rebuildCatalog();void refreshList(bool filterChanged=true);void refreshSelection();void refreshActions();void refreshPreviews(F64 now);
 void status(const std::string& text);
 LLSD selected() const;
 bool owns(const std::string& id) const;
 LLSD mCatalog,mAccount;
 LLSD mSelection;
 struct CatalogEntry {LLSD item;std::string id,name,search,kind,theme;S32 price=0;};
 std::vector<CatalogEntry> mCatalogCache;std::vector<S32> mFiltered;
 std::map<std::string,LLSD> mItemsByID;std::set<std::string> mOwnedIDs;
 struct PreviewSlot {LLPanel* card=nullptr;LLPanel* area=nullptr;LLPanel* sample=nullptr;LLPanel* surface=nullptr;LLIconCtrl* icon=nullptr;LLIconCtrl* portrait=nullptr;LLTextBox* name=nullptr;LLTextBox* price=nullptr;LLTextBox* status=nullptr;LLButton* choose=nullptr;std::string id;LLUIImagePtr source,image;S32 discard=-99;};
 std::array<PreviewSlot,8> mSlots;
 std::vector<LLSD> mVisible;
 std::set<std::string> mFavorites;
 std::string mGiftStatus;
 std::string mSelected,mPendingCode,mTab="featured";
 int mPage=0;
 F64 mPreviewBirth=-100.;
 std::string mPreviewStyle;
 F64 mNextRefresh=0;
 F64 mSearchAt=0,mNextActions=0,mNextPreview=0,mCatalogAt=-100.,mBrowserAt=-100.;
 bool mActionsDirty=true;std::string mBrowserIdentity;
 LLUUID mOwner,mAgent;
 std::string mToken,mEndpoint,mAccountRevision;
 bool mBusy=false, mPayDialog=false,mOffline=true;
 std::set<std::string> mPaymentSent;
 bool mMarketplaceAvailable=false,mShowMarketplace=false,mNativeRequested=false,mNeedMarketplaceLogin=false;
 std::string mMarketplacePage="discover",mPendingPurchase,mPendingEquip,mFundingMarker;
 bool mPendingFunding=false,mRefreshAction=false;
 U64 mSessionGeneration=0;
};
