/** Outfits & Appearance, redesigned. SPDX-License-Identifier: LGPL-2.1-only
 *
 * You on the left (your look, its name, Save changes / Save as new, and quick
 * edits), and three tabs on the right: Outfits (picture cards, each showing
 * you in that outfit in the pose you chose; Wear, Add on, favourite, retake
 * the picture), Wearing (clothing layers in order, attachments with where
 * they sit, body parts) and Body (shape, skin, eyes, hair base, alpha,
 * physics). Outfit pictures are taken with the outfit picture tool and kept on
 * this computer. The classic window stays one click away. */
#pragma once
#include "llfloater.h"
#include "llviewertexture.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

class LLLineEditor;

#include "llaeloavatarphoto.h"
#include <memory>

class LLFloaterAeloOutfits final : public LLFloater
{
public:
    explicit LLFloaterAeloOutfits(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool handleMouseDown(S32 x, S32 y, MASK mask) override;
    bool handleHover(S32 x, S32 y, MASK mask) override;
    bool handleMouseUp(S32 x, S32 y, MASK mask) override;
    bool handleScrollWheel(S32 x, S32 y, S32 clicks) override;

private:
    enum class Tab { Outfits, Wearing, Body };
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
        S32 layer = 0; // 0 is closest to the body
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
    void drawWearing(const LLRect& area);
    void drawBody(const LLRect& area);
    void button(const LLRect& box, const std::string& label, bool primary, std::function<void()> click, bool enabled = true);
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
    struct Layer { LLRect box; LLUUID item; S32 type = -1, layer = 0; };
    std::vector<Layer> mLayers;
    LLUUID mDragItem;
    S32 mDragType = -1, mDragLayer = 0, mDragStartY = 0, mDragY = 0;
    bool mDragging = false;
    // The layer a drop at y lands on (its index), or -1.
    S32 dropLayer(S32 y) const;
    LLLineEditor* mSearch = nullptr;
    LLUUID mPendingPicture;
    F64 mNextRebuild = 0., mNextStamps = 0., mPendingSince = 0.;
    S32 mScroll = 0, mMouseX = -1, mMouseY = -1;
    std::string mStatus;
    F64 mStatusAt = 0.;
};
