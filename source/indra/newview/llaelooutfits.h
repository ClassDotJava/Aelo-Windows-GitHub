/** Outfits & Appearance, redesigned. SPDX-License-Identifier: LGPL-2.1-only
 *
 * You on the left, as a tall portrait with your outfit under it, and four tabs:
 * Outfits (picture cards; Wear, Add on, favourite, retake the picture), Layers
 * (everything painted on your body, outermost first down to your skin; drag a
 * layer or use its arrows), Attached (mesh, hair, accessories and HUDs, by
 * where they sit) and Body (shape, skin, eyes, hair base, alpha, physics).
 * The piece you choose is explained beside the list, with the part of you it
 * covers lit on a figure. Outfit pictures are kept on this computer. The
 * classic window stays one click away. */
#pragma once
#include "llaeloscrollfloater.h"
#include "llaelomotion.h"
#include "llviewertexture.h"
#include <array>
#include <functional>
#include <map>
#include <string>
#include <vector>

class LLLineEditor;

#include "llaeloavatarphoto.h"
#include <memory>

class LLFloaterAeloOutfits final : public LLAeloScrollFloater
{
public:
    explicit LLFloaterAeloOutfits(const LLSD& key) : LLAeloScrollFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void onClose(bool app_quitting) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;
    bool handleKeyHere(KEY key, MASK mask) override;
    void onMouseCaptureLost() override;
    bool handleDragAndDrop(S32 x, S32 y, MASK mask, bool drop, EDragAndDropType cargo_type, void* cargo_data, EAcceptance* accept,
        std::string& tooltip_msg) override;

private:
    enum class Tab { Outfits, Layers, Attached, Body };
    struct Outfit
    {
        LLUUID id, thumbnail;
        std::string name;
        S32 items = 0;
        bool favorite = false, worn = false;
    };
    struct Row
    {
        LLUUID item;
        std::string name, where;
        S32 type = -1; // wearable type for clothing and body parts, -1 for attachments
        bool layered = false;
        S32 layer = 0, count = 1; // 0 is closest to the body
        U32 zones = 0;            // the parts of you it covers (AeloBody)
        LLUUID texture, picture;  // its own texture, and its inventory thumbnail
        S32 region = 0;           // attachments: which group
        bool hud = false, bakes = false;
    };
    struct Picture
    {
        LLPointer<LLViewerTexture> texture;
        S32 width = 0, height = 0;
        F64 stamp = -1.;
        bool loading = false;
    };
    struct Hit
    {
        LLRect box;
        std::function<void()> click;
    };

    void rebuild();
    void drawYou(const LLRect& area);
    void drawOutfits(const LLRect& area);
    void drawWorn(const LLRect& full);
    void drawDetails(const LLRect& area);
    void drawBody(const LLRect& area);
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled = true,
        const char* icon = nullptr, const std::string& key = std::string());
    void iconButton(const LLRect& box, const char* icon, const std::string& hint, std::function<void()> click, bool enabled);
    void swatch(const Row& row, const LLRect& box, F32 radius);
    F32 heat(const std::string& key, bool on);
    bool over(const LLRect& box) const;
    S32 scrolled(S32 content, const LLRect& view);
    void show(Tab tab);
    void say(const std::string& text, bool undo = false);
    const Row* selected() const;
    void takeOff(const LLUUID& item);
    void moveLayer(const LLUUID& item, S32 type, S32 from, S32 target, bool keep);
    void undoMove();
    bool picture(const std::string& path, const std::string& key, Picture*& out);
    void takePicture(const LLUUID& outfit);
    void saveAs();
    static std::string pictureFile(const LLUUID& outfit);

    Tab mTab = Tab::Outfits;
    std::string mFilter = "all";
    std::vector<Outfit> mOutfits;
    std::vector<Row> mClothing, mAttachments, mBody;
    std::map<std::string, Picture> mPictures;
    // You, now: pictured by the viewer's own renderer whenever your outfit changes.
    Picture mNow;
    S32 mNowVersion = -1;
    F32 mYaw = 0.f, mNowYaw = 0.f; // which way you face in it
    std::size_t mNowKey = 0; // what you wore when the picture was taken
    bool mNowQueued = false;
    // The picture of you waits, with its Studio open, until your attachments load.
    std::unique_ptr<AeloAvatarPhoto::Preload> mNowLoading;
    F64 mNowSince = 0.;
    S32 mCofSeen = -1;      // outfit version last seen changing
    F64 mCofChangedAt = 0.;  // when it last changed
    void pictureNow();
    std::vector<Hit> mHits;
    // Clothing layers are dragged to a new place among layers of their type.
    LLRect mLayerArea, mDragGroup;
    LLUUID mDragItem;
    S32 mDragType = -1, mDragLayer = 0, mDragStartY = 0, mDragX = 0, mDragY = 0, mDragGrab = 0;
    bool mDragging = false;
    F32 mEdge = 0.f; // part of a pixel left over while the page follows a drag
    struct Move { LLUUID item; S32 type = -1, from = 0, target = 0; std::vector<LLUUID> order; };
    Move mUndo;
    bool mCanUndo = false;
    LLUUID mSelected;
    std::vector<LLUUID> mVisibleItems;
    bool mRevealSelection = false;
    bool mBakes = false; // something you wear shows painted layers
    // Everything eases: hover, rows making room, the page and the figure.
    std::map<std::string, AeloMotion::Spring> mHeat;
    std::map<LLUUID, AeloMotion::Spring> mPlace;
    std::array<AeloMotion::Spring, 11> mZoneGlow;
    AeloMotion::Spring mScrollShown, mTabShown, mArrive;
    LLRect mClip, mTipBox;
    std::string mTip;
    // A drop outside the list or among a different kind cancels the move.
    S32 dropLayer(S32 x, S32 y) const;
    LLLineEditor* mSearch = nullptr;
    LLUUID mPendingPicture;
    F64 mNextRebuild = 0., mNextStamps = 0., mPendingSince = 0.;
    S32 mScroll = 0, mMouseX = -1, mMouseY = -1;
    std::string mStatus;
    F64 mStatusAt = 0.;
};
