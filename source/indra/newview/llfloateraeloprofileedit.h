/** Aelo Edit profile window from the redesign. LGPL-2.1-only. */
#pragma once

#include "llfloater.h"
#include "llaeloprofilesave.h"
#include "llavatarpropertiesprocessor.h"
#include "llpointer.h"
#include "llviewertexture.h"
#include <map>
#include <set>
#include <string>
#include <vector>

// One window for changing your own profile, with a live preview on the left:
//  Profile  - picture, About, availability and activity
//  Look     - border, banner, card, frame, name tag, name and text effects,
//             chat pack: try anything you own on, then keep it
//  Stickers - place stickers straight onto the preview
class LLFloaterAeloProfileEdit final : public LLFloater, public LLAvatarPropertiesObserver
{
public:
    explicit LLFloaterAeloProfileEdit(const LLSD& key) : LLFloater(key) {}
    ~LLFloaterAeloProfileEdit() override;
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void onClickCloseBtn(bool app_quitting = false) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType type, void* cargo,
        EAcceptance* accept, std::string& tooltip) override;
    void processProperties(void* data, EAvatarProcessorType type) override;
    // profile, look, stickers or privacy
    void showTab(const std::string& tab);

private:
    void take(const LLSD& answer, F64 when); // your profile as the grid told it then
    void show(bool keep = false);            // that, with what you changed since; keep leaves the words in the box
    void hear();                             // how your changes are getting on
    void say(const std::string& note, F64 seconds = 4.);
    void showControls();
    void drawPreview();
    void setPicture(const LLUUID& image);
    void saveAbout();
    bool unsavedAbout() const;
    void chooseSlot(S32 slot);
    void tryOn(S32 tile);
    void keepLook();
    static void keepPart(const LLHandle<LLFloaterAeloProfileEdit>& window, LLSD waiting, const std::string& failed);
    void putBackLook();
    std::vector<LLSD> slotItems() const;
    std::vector<LLSD> stickerTray() const;
    bool inPreview(S32 x, S32 y, S32& lx, S32& ly) const;
    void placePreview();          // the preview grows on the Stickers tab
    LLRect mInside;               // what an equipped frame leaves of it
    S32 mCover = 130;
    void drawCompact(LLView* card);
    bool mCompact = false;        // preview the small card instead of the full one
    bool mStatusLoaded = false;
    S32 mGroupPage = 0;

    std::string mTab = "profile";
    LLUUID mImage;
    LLPointer<LLViewerFetchedTexture> mTexture;
    std::string mAbout;             // as saved
    bool mLoaded = false;
    LLSD mAnswer;
    F64 mAnsweredAt = 0., mNextAsk = 0.; // asks again until the grid answers
    unsigned mHeard = 0;
    std::map<std::string, AeloProfileSave::State> mSaves;
    std::set<std::string> mStarted; // what was saved from here, so this window says how that went
    std::string mNote;              // "Saved", "Could not save" and other short news
    F64 mNoteUntil = 0.;
    LLHandle<LLFloater> mPicker;

    LLSD mWardrobe = LLSD::emptyArray();
    std::string mWardrobeStatus = "Loading what you own\xE2\x80\xA6";
    bool mWardrobeBusy = false;
    S32 mSlot = 0, mLookPage = 0;
    LLSD mTrying = LLSD::emptyMap(); // kind -> item being tried on
    bool mKeeping = false;           // it is on its way to the shop
    bool mLeaving = false;           // the window closes once your stickers are saved

    S32 mStickerCategory = 0, mStickerPage = 0;
};
