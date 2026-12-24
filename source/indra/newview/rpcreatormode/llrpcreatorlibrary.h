/** Creator Mode library: your textures, materials and folders, and their names. LGPL-2.1-only. */
#pragma once
#include "lluuid.h"
#include <functional>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

class LLInventoryObserver;
class LLTexture;
class LLViewerInventoryItem;

// A quiet copy of what your inventory holds, read again only when it changes.
class LLRPCreatorLibrary
{
public:
    struct Picture
    {
        LLUUID item, asset;
        std::string name, lower;
        bool material = false, copy = false, change = false;
        time_t made = 0;
    };
    struct Folder { LLUUID id; std::string name; };

    static LLRPCreatorLibrary& instance();
    void open();
    void close();
    void refresh(); // cheap; call every frame
    void dirty() { mDirty = true; }
    U32 edition() const { return mEdition; } // goes up whenever the list is read again

    const std::vector<Picture>& pictures() const { return mPictures; } // newest first
    const Picture* byItem(const LLUUID& item) const;
    const Picture* byAsset(const LLUUID& asset) const;
    std::vector<Folder> folders(const std::string& word) const; // your own folders with this word in their name

    // The picture to show for a texture or material, or null while it arrives.
    static LLTexture* face(const Picture& picture, S32 size);
    static LLTexture* face(const LLUUID& asset, bool material, S32 size);

    bool rename(const LLUUID& item, const std::string& name);
    bool renameFolder(const LLUUID& folder, const std::string& name);

    // Called for each object that lands in your inventory while Creator Mode waits for one.
    std::function<void(LLViewerInventoryItem*)> onArrival;

private:
    ~LLRPCreatorLibrary();
    void read();
    std::unique_ptr<LLInventoryObserver> mWatch;
    std::vector<Picture> mPictures;
    std::unordered_map<LLUUID, size_t> mItems, mAssets;
    bool mDirty = true;
    F64 mNext = 0.;
    U32 mEdition = 0;
};
