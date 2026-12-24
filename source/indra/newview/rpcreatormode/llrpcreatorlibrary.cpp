/** Creator Mode library: your textures, materials and folders, and their names. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorlibrary.h"
#include "llrpcreatordraw.h"
#include "llrpcreatorrackpolicy.h"
#include "llagent.h"
#include "llfetchedgltfmaterial.h"
#include "llfoldertype.h"
#include "llgltfmateriallist.h"
#include "llinventoryfunctions.h"
#include "llinventorymodel.h"
#include "llinventoryobserver.h"
#include "llviewerinventory.h"
#include "llviewertexture.h"
#include <algorithm>

namespace
{
class Watch final : public LLInventoryObserver
{
public:
    void changed(U32 mask) override
    {
        auto& library = LLRPCreatorLibrary::instance();
        if (mask & ~LLInventoryObserver::GESTURE) library.dirty();
        if (!(mask & LLInventoryObserver::ADD) || !library.onArrival) return;
        const auto added = gInventory.getAddedIDs();
        for (const auto& id : added)
            if (auto* item = gInventory.getItem(id); item && !item->getIsLinkType() && item->getType() == LLAssetType::AT_OBJECT && library.onArrival)
                library.onArrival(item);
    }
};
}

LLRPCreatorLibrary& LLRPCreatorLibrary::instance()
{
    static LLRPCreatorLibrary library;
    return library;
}

LLRPCreatorLibrary::~LLRPCreatorLibrary() = default;

void LLRPCreatorLibrary::open()
{
    if (mWatch) return;
    mWatch = std::make_unique<Watch>();
    gInventory.addObserver(mWatch.get());
    mDirty = true;
}

void LLRPCreatorLibrary::close()
{
    onArrival = nullptr;
    if (mWatch && gInventory.containsObserver(mWatch.get())) gInventory.removeObserver(mWatch.get());
    mWatch.reset();
    mPictures.clear();
    mItems.clear();
    mAssets.clear();
    mDirty = true;
    mNext = 0.;
}

void LLRPCreatorLibrary::refresh()
{
    const F64 now = LLTimer::getElapsedSeconds();
    if (!mDirty || now < mNext || !gInventory.isInventoryUsable()) return;
    read();
    mNext = now + 1.5;
}

void LLRPCreatorLibrary::read()
{
    mDirty = false;
    ++mEdition;
    mPictures.clear();
    mItems.clear();
    mAssets.clear();
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH);
    const LLUUID me = gAgent.getID();
    for (const auto& item : items)
    {
        if (!item || item->getIsLinkType()) continue;
        const bool material = item->getType() == LLAssetType::AT_MATERIAL;
        if (!material && item->getType() != LLAssetType::AT_TEXTURE) continue;
        Picture picture;
        picture.item = item->getUUID();
        picture.asset = item->getAssetUUID();
        picture.name = item->getName();
        picture.lower = RPCreatorShelfPolicy::lower(picture.name);
        picture.material = material;
        picture.copy = item->getPermissions().allowOperationBy(PERM_COPY, me);
        picture.change = item->getPermissions().allowModifyBy(me);
        picture.made = item->getCreationDate();
        mPictures.push_back(std::move(picture));
    }
    std::stable_sort(mPictures.begin(), mPictures.end(), [](const Picture& a, const Picture& b) { return a.made > b.made; });
    for (size_t i = 0; i < mPictures.size(); ++i)
    {
        mItems.emplace(mPictures[i].item, i);
        // The same picture may be there twice; keep the copy you can use again and again.
        if (mPictures[i].asset.isNull()) continue;
        const auto [at, fresh] = mAssets.emplace(mPictures[i].asset, i);
        if (!fresh && mPictures[i].copy && !mPictures[at->second].copy) at->second = i;
    }
}

const LLRPCreatorLibrary::Picture* LLRPCreatorLibrary::byItem(const LLUUID& item) const
{
    const auto found = mItems.find(item);
    return found == mItems.end() ? nullptr : &mPictures[found->second];
}

const LLRPCreatorLibrary::Picture* LLRPCreatorLibrary::byAsset(const LLUUID& asset) const
{
    const auto found = mAssets.find(asset);
    return found == mAssets.end() ? nullptr : &mPictures[found->second];
}

std::vector<LLRPCreatorLibrary::Folder> LLRPCreatorLibrary::folders(const std::string& word) const
{
    std::vector<Folder> out;
    if (word.empty() || !gInventory.isInventoryUsable()) return out;
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH);
    for (const auto& folder : folders)
    {
        // Only folders you made yourself; the viewer's own keep their names.
        if (!folder || folder->getPreferredType() != LLFolderType::FT_NONE) continue;
        const auto words = RPCreatorRackPolicy::split(folder->getName());
        if (std::find(words.begin(), words.end(), word) != words.end()) out.push_back({folder->getUUID(), folder->getName()});
        if (out.size() >= 100) break;
    }
    std::stable_sort(out.begin(), out.end(), [](const Folder& a, const Folder& b) { return a.name < b.name; });
    return out;
}

LLTexture* LLRPCreatorLibrary::face(const LLUUID& asset, bool material, S32 size)
{
    if (!material) return RPCreatorDraw::picture(asset, size);
    if (asset.isNull()) return nullptr;
    auto* look = gGLTFMaterialList.getMaterial(asset);
    return look ? RPCreatorDraw::picture(look->mTextureId[LLGLTFMaterial::GLTF_TEXTURE_INFO_BASE_COLOR], size) : nullptr;
}

LLTexture* LLRPCreatorLibrary::face(const Picture& picture, S32 size) { return face(picture.asset, picture.material, size); }

bool LLRPCreatorLibrary::rename(const LLUUID& id, const std::string& wanted)
{
    auto* item = gInventory.getItem(id);
    std::string name(wanted);
    LLStringUtil::trim(name);
    LLInventoryObject::correctInventoryName(name);
    if (!item || name.empty() || name == item->getName() || !item->getPermissions().allowModifyBy(gAgent.getID())) return false;
    LLSD updates;
    updates["name"] = name;
    update_inventory_item(item->getUUID(), updates, nullptr);
    mDirty = true;
    return true;
}

bool LLRPCreatorLibrary::renameFolder(const LLUUID& id, const std::string& wanted)
{
    auto* folder = gInventory.getCategory(id);
    std::string name(wanted);
    LLStringUtil::trim(name);
    LLInventoryObject::correctInventoryName(name);
    if (!folder || folder->getPreferredType() != LLFolderType::FT_NONE || name.empty() || name == folder->getName()) return false;
    rename_category(&gInventory, id, name);
    return true;
}
