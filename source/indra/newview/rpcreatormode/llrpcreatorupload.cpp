/** Creator Mode uploads: files from your computer, priced, sent once, then ready for the rack. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llrpcreatorupload.h"
#include "llrpcreatorborrow.h"
#include "llrpcreatorlibrary.h"
#include "llrpcreatormeshpicture.h"
#include "llrpcreatormode.h"
#include "llrpcreatorrack.h"
#include "llaelobulkmesh.h"
#include "llaelolodpolicy.h"
#include "llaeloquietlanding.h"
#include "llagent.h"
#include "llagentbenefits.h"
#include "llfile.h"
#include "llfilepicker.h"
#include "llfloaterreg.h"
#include "llfloatermodelpreview.h"
#include "llfloaterperms.h"
#include "llimage.h"
#include "llimagej2c.h"
#include "llinventorymodel.h"
#include "llmeshrepository.h"
#include "llnotificationsutil.h"
#include "llstatusbar.h"
#include "lltransactiontypes.h"
#include "lluploadfloaterobservers.h"
#include "llviewerassetupload.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermenufile.h"
#include "llviewerregion.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "workqueue.h"
#include <algorithm>
#include <filesystem>
#include <fstream>

namespace Policy = RPCreatorUploadPolicy;
namespace fs = std::filesystem;
using namespace RPCreator;

namespace
{
constexpr S32 kFace = 128;                        // the side of a row's small picture
constexpr S64 kMostMesh = 64LL * 1024 * 1024, kMostPicture = 160LL * 1024 * 1024;
constexpr F64 kPatience = 90., kAnswer = 300.;    // reading one mesh, and waiting for the grid

F64 moment() { return LLFrameTimer::getElapsedSeconds(); }

// The detail levels chosen on the upload page.
AeloLodPolicy::Shares lodShares()
{
    return {AeloLodPolicy::clean(gSavedSettings.getF32("AeloCreatorLodMedium")), AeloLodPolicy::clean(gSavedSettings.getF32("AeloCreatorLodLow")),
        AeloLodPolicy::clean(gSavedSettings.getF32("AeloCreatorLodLowest"))};
}
bool sameLods(const AeloLodPolicy::Shares& a, const AeloLodPolicy::Shares& b)
{
    return a.medium == b.medium && a.low == b.low && a.lowest == b.lowest;
}

fs::path native(const std::string& text)
{
#if defined(__cpp_char8_t)
    return fs::path(std::u8string(text.begin(), text.end()));
#else
    return fs::u8path(text);
#endif
}
std::string plain(const fs::path& path)
{
    const auto text = path.u8string();
    return std::string(text.begin(), text.end());
}

// Runs the work away from the main thread, then brings what it found back.
template <class Work, class Done> bool away(Work&& work, Done&& done)
{
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    return main && worker && main->postTo(worker, std::forward<Work>(work), std::forward<Done>(done));
}

struct Looked { LLUUID id; S64 bytes = -1, saved = 0; };
std::vector<Looked> look(const std::vector<std::pair<LLUUID, std::string>>& list)
{
    std::vector<Looked> out;
    for (const auto& [id, path] : list)
    {
        Looked one;
        one.id = id;
        llstat info;
        if (LLFile::stat(path, &info) == 0) { one.bytes = S64(info.st_size); one.saved = S64(info.st_mtime); }
        out.push_back(one);
    }
    return out;
}

// Only a plain file on your computer, of a size that makes sense.
std::string readable(const std::string& path, S64 most, S64& bytes, S64& saved)
{
    std::error_code error;
    const auto kind = fs::symlink_status(native(path), error);
    if (error || !fs::is_regular_file(kind)) return "This file isn't there any more.";
    llstat info;
    if (LLFile::stat(path, &info) != 0) return "This file can't be opened.";
    bytes = S64(info.st_size);
    saved = S64(info.st_mtime);
    if (bytes <= 0) return "This file is empty.";
    return bytes > most ? "This file is larger than " + std::to_string(most / 1024 / 1024) + " MB." : std::string();
}

bool model(const std::string& end) { return end == "fbx" || end == "obj" || end == "blend" || end == "ma" || end == "max" || end == "stl"; }
struct Gathered { std::vector<std::string> files; S32 other = 0; std::string sample; };
Gathered gather(const std::vector<std::string>& paths)
{
    Gathered out;
    S32 visited = 0;
    const auto take = [&](const std::string& path, bool asked)
    {
        if (Policy::kind(path) != Policy::Kind::Other) { if (out.files.size() < 200) out.files.push_back(path); }
        else if (asked)
        {
            ++out.other;
            // Another 3D format is the one worth talking about.
            if (const std::string end = Policy::ending(path); out.sample.empty() || model(end)) out.sample = end;
        }
    };
    try
    {
        for (const auto& path : paths)
        {
            std::error_code error;
            const fs::path at = native(path);
            if (!fs::is_directory(fs::symlink_status(at, error))) { take(path, true); continue; }
            for (fs::recursive_directory_iterator it(at, fs::directory_options::skip_permission_denied, error), end; it != end && !error && visited < 4000; it.increment(error))
            {
                ++visited;
                std::error_code own;
                if (it->is_symlink(own) || it.depth() > 2) { it.disable_recursion_pending(); if (it.depth() > 2 || it->is_symlink(own)) continue; }
                if (it->is_regular_file(own)) take(plain(it->path()), false);
            }
        }
    }
    catch (const std::exception&) {}
    // Meshes first, then pictures, each by name.
    std::stable_sort(out.files.begin(), out.files.end(), [&](const std::string& a, const std::string& b)
    {
        const bool meshA = Policy::kind(a) == Policy::Kind::Mesh, meshB = Policy::kind(b) == Policy::Kind::Mesh;
        return meshA != meshB ? meshA : RPCreatorShelfPolicy::before(a, b);
    });
    return out;
}

struct Baked
{
    std::string why, data;
    LLPointer<LLImageRaw> face;
    S32 width = 0, height = 0, wasWide = 0, wasHigh = 0;
    S64 bytes = 0, saved = 0;
};

LLPointer<LLImageRaw> smaller(LLImageRaw* raw)
{
    const S32 wide = raw->getWidth(), high = raw->getHeight(), depth = raw->getComponents(), side = llmin(wide, high);
    LLPointer<LLImageRaw> out = new LLImageRaw(U16(side), U16(side), S8(depth));
    if (!out->getData() || side < 1) return nullptr;
    for (S32 row = 0; row < side; ++row)
        memcpy(out->getData() + size_t(row) * side * depth,
            raw->getData() + (size_t(row + (high - side) / 2) * wide + (wide - side) / 2) * depth, size_t(side) * depth);
    return side == kFace || out->scale(kFace, kFace) ? out : nullptr;
}

// The same steps as the viewer's own picture upload, in the same order.
Baked bake(const std::string& path, S32 mostWide, S32 mostHigh, bool lossless)
{
    Baked out;
    out.why = readable(path, kMostPicture, out.bytes, out.saved);
    if (!out.why.empty()) return out;
    const std::string unreadable = "This picture can't be read. Save it again as a PNG.";
    LLPointer<LLImageFormatted> image = LLImageFormatted::createFromType(LLImageBase::getCodecFromExtension(Policy::ending(path)));
    if (image.isNull() || !image->allocateData(S32(out.bytes))) { out.why = unreadable; return out; }
    std::ifstream file(native(path), std::ios::binary);
    file.read(reinterpret_cast<char*>(image->getData()), std::streamsize(out.bytes));
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (file.gcount() != std::streamsize(out.bytes) || !image->updateData() || !image->decode(raw, 0.f) || !raw->getData()) { out.why = unreadable; return out; }
    if (raw->getComponents() == 1)
    {
        // Grey bump and shine maps go up as well.
        LLPointer<LLImageRaw> grey = raw;
        raw = new LLImageRaw(grey->getWidth(), grey->getHeight(), 3);
        if (!raw->getData()) { out.why = unreadable; return out; }
        const size_t count = size_t(grey->getWidth()) * grey->getHeight();
        for (size_t i = 0; i < count; ++i) memset(raw->getData() + i * 3, grey->getData()[i], 3);
    }
    if (raw->getComponents() != 3 && raw->getComponents() != 4) { out.why = "Second Life takes colour pictures, with or without see-through parts. Save it as a PNG."; return out; }
    const S32 wide = raw->getWidth(), high = raw->getHeight();
    if (wide < 4 || high < 4) { out.why = "This picture is too small."; return out; }
    if (wide > mostWide || high > mostHigh)
    {
        const F32 scale = llmin(F32(mostWide) / F32(wide), F32(mostHigh) / F32(high));
        if (!raw->scale(LLImageRaw::contractDimToPowerOfTwo(llclamp(ll_round(F32(wide) * scale), 4, mostWide)),
            LLImageRaw::contractDimToPowerOfTwo(llclamp(ll_round(F32(high) * scale), 4, mostHigh))))
        { out.why = unreadable; return out; }
    }
    raw->biasedScaleToPowerOfTwo(LLViewerFetchedTexture::MAX_IMAGE_SIZE_DEFAULT);
    out.width = raw->getWidth();
    out.height = raw->getHeight();
    if (out.width != wide || out.height != high) { out.wasWide = wide; out.wasHigh = high; }
    out.face = smaller(raw);
    LLPointer<LLImageJ2C> packed = new LLImageJ2C;
    if (lossless && out.width * out.height <= LL_IMAGE_REZ_LOSSLESS_CUTOFF * LL_IMAGE_REZ_LOSSLESS_CUTOFF) packed->setReversible(true);
    if (!packed->encode(raw, 0.f) || packed->getDataSize() <= 0) { out.why = unreadable; return out; }
    out.data.assign(reinterpret_cast<const char*>(packed->getData()), size_t(packed->getDataSize()));
    return out;
}

// What the picture of a mesh is drawn from. Copied here, because the mesh itself stays on the main thread.
std::vector<RPCreatorMeshPicture::Shape> shapes(const AeloBulkMesh::Prepared& mesh, S32& triangles, S32& pieces, bool& weights, LLVector3& size)
{
    std::vector<RPCreatorMeshPicture::Shape> out;
    LLVector3 low(1e6f, 1e6f, 1e6f), high(-1e6f, -1e6f, -1e6f);
    const auto count = [](const LLModel* model)
    {
        S32 total = 0;
        for (S32 face = 0; model && face < model->getNumVolumeFaces(); ++face) total += model->getVolumeFace(face).mNumIndices / 3;
        return total;
    };
    for (const auto& one : mesh.models) triangles += count(one.mModel.get());
    for (const auto& one : mesh.models)
    {
        const LLModel* model = one.mModel.get();
        if (!model) continue;
        ++pieces;
        weights |= !model->mSkinWeights.empty();
        // A very heavy mesh is drawn from a lighter level; nobody can tell at this size.
        for (S32 level = LLModel::LOD_MEDIUM; triangles > 250000 && level >= LLModel::LOD_LOW; --level)
            if (one.mLOD[level].notNull() && count(one.mLOD[level].get()) > 200) { model = one.mLOD[level].get(); break; }
        for (S32 index = 0; index < model->getNumVolumeFaces(); ++index)
        {
            const auto& face = model->getVolumeFace(index);
            if (!face.mPositions || !face.mIndices || face.mNumVertices < 3) continue;
            RPCreatorMeshPicture::Shape shape;
            shape.points.reserve(size_t(face.mNumVertices) * 3);
            // Its own normals keep hard edges hard and seams out of sight, also when it was squashed or mirrored.
            const auto& m = one.mTransform.mMatrix;
            const LLVector3 x(m[0]), y(m[1]), z(m[2]), across[] = {y % z, z % x, x % y};
            const F32 side = x * across[0] < 0.f ? -1.f : 1.f;
            if (face.mNormals) shape.normals.reserve(shape.points.capacity());
            for (S32 i = 0; i < face.mNumVertices; ++i)
            {
                const LLVector3 at = LLVector3(face.mPositions[i].getF32ptr()) * one.mTransform;
                for (S32 axis = 0; axis < 3; ++axis)
                {
                    shape.points.push_back(at.mV[axis]);
                    low.mV[axis] = llmin(low.mV[axis], at.mV[axis]);
                    high.mV[axis] = llmax(high.mV[axis], at.mV[axis]);
                }
                if (!face.mNormals) continue;
                const F32* own = face.mNormals[i].getF32ptr();
                const LLVector3 up = (across[0] * own[0] + across[1] * own[1] + across[2] * own[2]) * side;
                shape.normals.insert(shape.normals.end(), up.mV, up.mV + 3);
            }
            shape.corners.assign(face.mIndices, face.mIndices + face.mNumIndices);
            out.push_back(std::move(shape));
        }
    }
    if (high.mV[VX] >= low.mV[VX]) size = high - low; // the file's own size is already in it
    return out;
}

LLPointer<LLImageRaw> portrait(const std::vector<RPCreatorMeshPicture::Shape>& list)
{
    const auto art = RPCreatorMeshPicture::draw(list, kFace);
    return art.empty() ? nullptr : new LLImageRaw(art.pixels.data(), U16(art.size), U16(art.size), 4);
}

// One picture on its way. It brings no window and no "uploading" sign: its own row says it all.
class Parcel final : public LLNewBufferedResourceUploadInfo
{
public:
    using LLNewBufferedResourceUploadInfo::LLNewBufferedResourceUploadInfo;
    bool showUploadDialog() const override { return false; }
    bool showInventoryPanel() const override { return false; }
};

class Answer final : public LLWholeModelUploadObserver
{
public:
    std::function<void(bool)> done;
    void onModelUploadSuccess() override { if (done) done(true); }
    void onModelUploadFailure() override { if (done) done(false); }
};

LLFloaterModelPreview* checker(bool make)
{
    return make ? LLFloaterReg::getTypedInstance<LLFloaterModelPreview>("upload_model") : LLFloaterReg::findTypedInstance<LLFloaterModelPreview>("upload_model");
}

std::string dearer(const LLRPCreatorUpload::File& file) { return "It costs L$" + Policy::grouped(file.price) + " now, so it waited for you."; }

// With Creator Mode closed there is no page to say it on.
void tell(const std::string& text)
{
    if (RPCreatorMode::active()) RPCreatorMode::notify(text);
    else LLNotificationsUtil::add("SystemMessageTip", LLSD().with("MESSAGE", text));
}
}

LLRPCreatorUpload& LLRPCreatorUpload::instance()
{
    static LLRPCreatorUpload upload;
    return upload;
}

LLRPCreatorUpload::~LLRPCreatorUpload() = default;

LLRPCreatorUpload::File* LLRPCreatorUpload::find(const LLUUID& id)
{
    const auto at = std::find_if(mFiles.begin(), mFiles.end(), [&](const File& file) { return file.id == id; });
    return id.isNull() || at == mFiles.end() ? nullptr : &*at;
}

const LLRPCreatorUpload::File* LLRPCreatorUpload::file(const LLUUID& id) const { return const_cast<LLRPCreatorUpload*>(this)->find(id); }

bool LLRPCreatorUpload::working() const
{
    return mAdding || std::any_of(mFiles.begin(), mFiles.end(), [](const File& file)
        { return file.state == State::Waiting || file.state == State::Checking || file.state == State::Agreed || file.state == State::Sending; });
}

S32 LLRPCreatorUpload::purse() const
{
    S64 way = 0;
    for (const auto& file : mFiles) if (file.state == State::Sending && file.agreed > 0) way += file.agreed;
    return llmax(0, S32(S64(gStatusBar ? gStatusBar->getBalance() : 0) - way));
}

// ---------------------------------------------------------------- every frame

void LLRPCreatorUpload::refresh()
{
    if (mFiles.empty() && !mPreview && !mRun && !mSwapped) return;
    if (gAgent.getID() != mAgent || gAgent.getSessionID() != mSession) { clear(); return; }
    const LLUUID region = gAgent.getRegion() ? gAgent.getRegion()->getRegionID() : LLUUID::null;
    if (region.notNull() && region != mRegion)
    {
        // A mesh price belongs to the region that gave it.
        if (mRegion.notNull())
            for (auto& file : mFiles)
                if (file.kind == Kind::Mesh && (file.state == State::Ready || file.state == State::Agreed)) again(file, true);
        mRegion = region;
    }
    // Detail levels changed: once the sliders have rested a moment, the meshes are
    // looked at again and get their new price. What you already agreed to stays as it was.
    {
        static AeloLodPolicy::Shares priced = lodShares(), wanted = priced;
        static F64 since = 0.;
        if (const auto now = lodShares(); !sameLods(now, wanted))
        {
            wanted = now;
            since = moment();
        }
        if (!sameLods(wanted, priced) && moment() - since > .6)
        {
            priced = wanted;
            for (auto& file : mFiles) if (file.kind == Kind::Mesh && (file.state == State::Ready || file.state == State::Checking)) again(file, false);
        }
    }
    read();
    review();
    watch();
    send();
    swapIn();
    handOver();
    finish();
}

void LLRPCreatorUpload::swapIn()
{
    auto& rack = LLRPCreatorRack::instance();
    if (!RPCreatorMode::active() || !rack.any() || rack.busy()) return;
    for (auto& file : mFiles)
    {
        if (file.kind != Kind::Picture || file.state != State::Done || file.before.isNull() || file.item.isNull()) continue;
        if (!gInventory.getItem(file.item)) continue; // a moment later
        // It waits for its own outfit, as long as that is still on your list.
        if (!file.outfit.empty() && file.outfit != rack.now().id
            && std::any_of(rack.outfits().begin(), rack.outfits().end(), [&](const auto& outfit) { return outfit.id == file.outfit; })) continue;
        const S32 faces = rack.swap(file.before, file.item);
        file.before.setNull();
        if (!faces) continue;
        file.placed = true;
        ++mSwapped;
        mSwappedFaces += faces;
        mSwappedName = file.name;
    }
}

void LLRPCreatorUpload::handOver()
{
    auto& rack = LLRPCreatorRack::instance();
    for (auto& file : mFiles)
        if (file.ours && !file.kept && file.state == State::Done && file.item.notNull()) { file.kept = true; rack.advertise(file.item); }
    if (!RPCreatorMode::active()) return;
    std::map<std::string, std::vector<LLUUID>> list;
    for (auto& file : mFiles)
    {
        if (file.kept || file.kind != Kind::Picture || file.state != State::Done || file.before.notNull() || file.item.isNull()) continue;
        if (!LLRPCreatorLibrary::instance().byItem(file.item)) continue; // a moment later
        file.kept = true;
        if (const std::string home = rack.home(file.item, file.outfit); !home.empty()) list[home].push_back(file.item);
    }
    for (const auto& [outfit, items] : list) rack.keep(items, outfit);
}

std::vector<LLUUID> LLRPCreatorUpload::with(const std::vector<LLUUID>& meshes) const
{
    const auto& rack = LLRPCreatorRack::instance();
    std::set<U32> runs;
    for (const auto& file : mFiles) if (file.kind == Kind::Mesh && std::find(meshes.begin(), meshes.end(), file.item) != meshes.end()) runs.insert(file.run);
    std::vector<LLUUID> out;
    for (const auto& file : mFiles)
        if (file.kind == Kind::Picture && !file.ours && file.state == State::Done && file.item.notNull()
            && (runs.count(file.run) ? rack.home(file.item, "").empty() : !rack.belongs(file.item))) out.push_back(file.item);
    return out;
}

void LLRPCreatorUpload::clear()
{
    if (auto* preview = mPreview ? checker(false) : nullptr)
    {
        if (mReviewing.notNull() && preview->batchReviewActive() && preview->batchReviewTicket() == mReviewing) preview->cancelBatchReview();
        if (!preview->getVisible() && !preview->batchReviewActive() && !preview->isModelLoading()) preview->closeFloater();
    }
    for (const auto& file : mFiles) if (file.asset.notNull()) AeloQuietLanding::pictures.erase(file.asset);
    mFiles.clear();
    mSeen.clear();
    mReviewing.setNull();
    mSending.setNull();
    mRegion.setNull();
    mPreview = mRun = mWatching = mLooking = false;
    mAdding = 0;
    mHover = mRunDone = mRunPaid = mRunFiles = mSwapped = mSwappedFaces = 0;
}

// ---------------------------------------------------------------- choosing files

void LLRPCreatorUpload::choose(Kind kind)
{
    LLFilePickerReplyThread::startPicker([](const std::vector<std::string>& files, LLFilePicker::ELoadFilter, LLFilePicker::ESaveFilter)
        { LLRPCreatorUpload::instance().add(files); }, kind == Kind::Mesh ? LLFilePicker::FFLOAD_MODEL : LLFilePicker::FFLOAD_IMAGE, true);
}

void LLRPCreatorUpload::add(const std::vector<std::string>& paths, bool ours)
{
    if (paths.empty() || gAgent.getID().isNull()) return;
    if (mFiles.empty()) { mAgent = gAgent.getID(); mSession = gAgent.getSessionID(); }
    const LLUUID session = gAgent.getSessionID();
    ++mAdding;
    const bool asked = away([paths]() { return gather(paths); }, [session, ours](const Gathered& found)
    {
        auto& self = LLRPCreatorUpload::instance();
        if (gAgent.getSessionID() != session) return;
        if (self.mAdding) --self.mAdding;
        if (self.mFiles.empty()) { self.mAgent = gAgent.getID(); self.mSession = session; self.mRegion.setNull(); }
        S32 added = 0, full = 0, same = 0;
        for (const auto& path : found.files)
        {
            if (std::any_of(self.mFiles.begin(), self.mFiles.end(), [&](const File& file) { return file.path == path; })) { ++same; continue; }
            if (self.mFiles.size() >= size_t(Policy::kMostFiles)) { ++full; continue; }
            File file;
            file.id.generate();
            file.path = path;
            file.kind = Policy::kind(path);
            file.name = Policy::name(path);
            file.ours = ours;
            self.mFiles.push_back(std::move(file));
            ++added;
        }
        if (added) self.sink();
        if (full) tell("The list holds " + std::to_string(Policy::kMostFiles) + " files, so " + std::to_string(full) + " stayed out. Upload these first.");
        else if (found.other)
            tell(model(found.sample)
                ? "Second Life can't take ." + found.sample + " files. Export it as .dae or .glb first."
                : count(found.other, "file isn't", "files aren't") + " a mesh or a picture. Use .dae, .glb, .gltf, .png, .jpg, .tga or .bmp.");
        else if (!added) tell(same ? "Already on the list." : "No meshes or pictures in there.");
    });
    if (!asked) { --mAdding; tell("The viewer is busy. Try again in a moment."); }
}

void LLRPCreatorUpload::remove(const LLUUID& id)
{
    auto* file = find(id);
    if (!file || file->state == State::Sending) return;
    if (mReviewing == id)
    {
        mReviewing.setNull();
        if (auto* preview = checker(false); preview && preview->batchReviewActive() && preview->batchReviewTicket() == id) preview->cancelBatchReview();
    }
    if (file->asset.notNull()) AeloQuietLanding::pictures.erase(file->asset);
    mFiles.erase(std::remove_if(mFiles.begin(), mFiles.end(), [&](const File& one) { return one.id == id; }), mFiles.end());
}

void LLRPCreatorUpload::removeDone()
{
    for (const auto& file : mFiles) if (file.state == State::Done) AeloQuietLanding::pictures.erase(file.asset);
    mFiles.erase(std::remove_if(mFiles.begin(), mFiles.end(), [](const File& file) { return file.state == State::Done; }), mFiles.end());
}

void LLRPCreatorUpload::rename(const LLUUID& id, const std::string& text)
{
    auto* file = find(id);
    const std::string name = Policy::name(text, false);
    if (!file || name == file->name || file->state == State::Agreed || file->state == State::Sending || file->state == State::Done) return;
    file->name = name;
    // The grid prices a mesh under its name, so a new name needs a new price.
    if (file->kind == Kind::Mesh && file->state != State::Failed && file->state != State::Unsure) again(*file, false);
}

void LLRPCreatorUpload::retry(const LLUUID& id)
{
    if (auto* file = find(id); file && (file->state == State::Failed || file->state == State::Unsure)) again(*file, false);
}

void LLRPCreatorUpload::setJoints(bool on)
{
    if (mJoints == on) return;
    mJoints = on;
    for (auto& file : mFiles) if (file.kind == Kind::Mesh && (file.state == State::Ready || file.state == State::Checking)) again(file, false);
}

void LLRPCreatorUpload::setTextures(bool on)
{
    if (mTextures == on) return;
    mTextures = on;
    for (auto& file : mFiles) if (file.kind == Kind::Mesh && (file.state == State::Ready || file.state == State::Checking)) again(file, false);
}

std::vector<const LLRPCreatorUpload::File*> LLRPCreatorUpload::standing() const
{
    std::vector<const File*> out;
    for (const auto& file : mFiles)
        if (file.kind == Kind::Mesh && file.state == State::Done && file.item.notNull() && !file.placed) out.push_back(&file);
    std::stable_sort(out.begin(), out.end(), [](const File* a, const File* b) { return RPCreatorShelfPolicy::before(a->name, b->name); });
    return out;
}

void LLRPCreatorUpload::sink()
{
    std::stable_partition(mFiles.begin(), mFiles.end(), [](const File& file) { return file.state != State::Done; });
    ++mNews;
}

void LLRPCreatorUpload::placed(const std::vector<LLUUID>& items, bool on)
{
    for (auto& file : mFiles) if (std::find(items.begin(), items.end(), file.item) != items.end()) file.placed = on;
}

void LLRPCreatorUpload::hover(S32 count) { mHover = llmax(1, count); mHoverUntil = moment() + .25; }
S32 LLRPCreatorUpload::hovering() const { return moment() < mHoverUntil ? mHover : 0; }

// ---------------------------------------------------------------- reading and pricing

void LLRPCreatorUpload::again(File& file, bool keep)
{
    const S32 agreed = file.agreed;
    ++file.edition;
    if (mReviewing == file.id)
    {
        mReviewing.setNull();
        if (auto* preview = checker(false); preview && preview->batchReviewActive() && preview->batchReviewTicket() == file.id) preview->cancelBatchReview();
    }
    file.state = State::Waiting;
    file.agreed = keep ? agreed : -1;
    file.price = -1;
    file.told.clear();
    file.data.clear();
    file.mesh.reset();
}

void LLRPCreatorUpload::read()
{
    if (mReading) return;
    const auto at = std::find_if(mFiles.begin(), mFiles.end(), [](const File& file) { return file.kind == Kind::Picture && file.state == State::Waiting; });
    if (at == mFiles.end()) return;
    const LLUUID id = at->id;
    const U32 edition = at->edition;
    // Our own pictures are large on your disk. In Second Life they go up at the size with the normal price.
    const S32 most = at->ours ? 1024 : 4096;
    const S32 wide = llclamp(gSavedSettings.getS32("max_texture_dimension_X"), 64, most), high = llclamp(gSavedSettings.getS32("max_texture_dimension_Y"), 64, most);
    const bool lossless = gSavedSettings.getBOOL("LosslessJ2CUpload");
    at->state = State::Checking;
    mReading = true;
    const bool asked = away([path = at->path, wide, high, lossless]()
    {
        // One at a time: reading a JPEG is not something two threads may do at once.
        try { return bake(path, wide, high, lossless); }
        catch (...) { Baked out; out.why = "This picture can't be read. Save it again as a PNG."; return out; }
    }, [id, edition](const Baked& made)
    {
        auto& self = LLRPCreatorUpload::instance();
        self.mReading = false;
        auto* file = self.find(id);
        if (!file || file->edition != edition || file->state != State::Checking) return;
        file->bytes = made.bytes;
        file->saved = made.saved;
        if (made.face.notNull()) file->face = LLViewerTextureManager::getLocalTexture(made.face.get(), false);
        if (!made.why.empty()) { self.lost(*file, true, made.why); return; }
        file->data = made.data;
        file->width = made.width;
        file->height = made.height;
        file->wasWide = made.wasWide;
        file->wasHigh = made.wasHigh;
        file->told.clear();
        const bool had = file->agreed >= 0;
        if (!Policy::price(*file, LLAgentBenefitsMgr::current().getTextureUploadCost(made.width, made.height), moment()) && had) file->told = dearer(*file);
        if (file->state == State::Failed) file->told = "This account has no price for pictures right now.";
    });
    if (!asked) { at->state = State::Waiting; mReading = false; }
}

void LLRPCreatorUpload::review()
{
    const F64 now = moment();
    auto* preview = checker(false);
    if (mReviewing.notNull())
    {
        if (preview && preview->batchReviewActive() && preview->batchReviewTicket() == mReviewing)
        {
            mIdleSince = now;
            preview->tickBatchReview(); // may call reviewed()
            if (mReviewing.notNull() && now - mReviewSince > kPatience) preview->cancelBatchReview("This one took too long to check. Try it in the full uploader.");
        }
        else if (now - mReviewSince > 2.)
        {
            // Its window was closed or taken by somebody else: it waits for its next turn.
            auto* file = find(mReviewing);
            mReviewing.setNull();
            if (file && file->state == State::Checking) again(*file, true);
        }
        return;
    }
    const auto at = std::find_if(mFiles.begin(), mFiles.end(), [](const File& file) { return file.kind == Kind::Mesh && file.state == State::Waiting; });
    if (at == mFiles.end())
    {
        // Give the hidden checker back once there is nothing left to check.
        if (mPreview && now - mIdleSince > 12.)
        {
            mPreview = false;
            if (preview && !preview->getVisible() && !preview->batchReviewActive() && !preview->isModelLoading()) preview->closeFloater();
        }
        return;
    }
    // You, or the bulk uploader, may be using the same checker. Yours goes first.
    if (LLFloaterModelPreview::wanted() || (preview && (preview->getVisible() || preview->batchReviewActive() || preview->isModelLoading())))
    {
        at->told = LLFloaterModelPreview::wanted() || preview->getVisible() ? "Waits until you close the mesh window." : "Waits for its turn.";
        return;
    }
    if (!gAgent.getRegion() || !gAgent.getRegion()->capabilitiesReceived() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    const LLUUID id = at->id;
    const U32 edition = ++at->edition;
    at->state = State::Checking;
    at->told.clear();
    mReviewing = id;
    mReviewEdition = edition;
    mReviewSince = now + 20.; // the disk may be slow; after that it starts over
    const bool asked = away([path = at->path]()
    {
        Looked out;
        const std::string why = readable(path, kMostMesh, out.bytes, out.saved);
        return std::make_pair(why, out);
    }, [id, edition](const std::pair<std::string, Looked>& found)
    {
        auto& self = LLRPCreatorUpload::instance();
        auto* file = self.find(id);
        if (self.mReviewing != id || self.mReviewEdition != edition) return; // a newer check is on its way
        if (!file || file->edition != edition || file->state != State::Checking) { self.mReviewing.setNull(); return; }
        if (!found.first.empty()) { self.mReviewing.setNull(); self.lost(*file, true, found.first); return; }
        file->bytes = found.second.bytes;
        file->saved = found.second.saved;
        auto* window = checker(true);
        if (!window || window->getVisible() || window->batchReviewActive() || window->isModelLoading())
        {
            self.mReviewing.setNull();
            file->state = State::Waiting;
            return;
        }
        LLSD options;
        options["quiet"] = true;
        options["name"] = file->name;
        options["scale"] = 1.0;
        options["textures"] = self.mTextures;
        options["joints"] = self.mJoints;
        options["lock_scale"] = false;
        // Detail levels the way you set them. Left out when all three are Second Life's own.
        if (const auto lods = lodShares(); lods.medium > 0.f || lods.low > 0.f || lods.lowest > 0.f)
        {
            options["lods"]["medium"] = lods.medium;
            options["lods"]["low"] = lods.low;
            options["lods"]["lowest"] = lods.lowest;
        }
        self.mPreview = true;
        self.mReviewSince = self.mIdleSince = moment();
        window->beginBatchReview(file->path, options, id, true, [id, edition](std::shared_ptr<AeloBulkMesh::Prepared> mesh, const std::string& why)
            { LLRPCreatorUpload::instance().reviewed(id, edition, mesh, why); });
    });
    if (!asked) { at->state = State::Waiting; mReviewing.setNull(); }
}

void LLRPCreatorUpload::reviewed(const LLUUID& id, U32 edition, const std::shared_ptr<AeloBulkMesh::Prepared>& mesh, const std::string& why)
{
    if (mReviewing != id || mReviewEdition != edition) return; // we called it off ourselves
    mReviewing.setNull();
    mIdleSince = moment();
    auto* file = find(id);
    if (!file || file->edition != edition || file->state != State::Checking) return;
    if (!mesh)
    {
        // Opening the full uploader takes the checker away. That is not this file's fault.
        if (why.find("interrupted") != std::string::npos || why.find("closed before") != std::string::npos || why.find("region changed") != std::string::npos
            || why.find("Close the existing") != std::string::npos) again(*file, true);
        else lost(*file, true, why);
        return;
    }
    S32 triangles = 0, pieces = 0;
    bool weights = false;
    LLVector3 size;
    auto list = std::make_shared<std::vector<RPCreatorMeshPicture::Shape>>(shapes(*mesh, triangles, pieces, weights, size));
    file->triangles = triangles;
    file->pieces = pieces;
    file->rigged = mesh->skin;
    file->bones = mesh->skin || !weights;
    file->size = size;
    file->mesh = mesh;
    file->told.clear();
    const bool had = file->agreed >= 0;
    if (!Policy::price(*file, mesh->price, mesh->quoted) && had) file->told = dearer(*file);
    if (file->state == State::Failed) file->told = "Second Life gave a price that makes no sense, so it won't be sent.";
    away([list]() { try { return portrait(*list); } catch (...) { return LLPointer<LLImageRaw>(); } }, [id, edition](const LLPointer<LLImageRaw>& art)
    {
        auto* own = LLRPCreatorUpload::instance().find(id);
        if (own && own->edition == edition && art.notNull()) own->face = LLViewerTextureManager::getLocalTexture(art.get(), false);
    });
}

// Saving a file again in your own program is enough: it is read again here by itself.
void LLRPCreatorUpload::watch()
{
    const F64 now = moment();
    if (mWatching || mLooking || now < mNextWatch || mFiles.empty()) return;
    std::vector<std::pair<LLUUID, std::string>> list;
    for (const auto& file : mFiles)
        if (file.state == State::Ready || file.state == State::Done || file.state == State::Failed) list.emplace_back(file.id, file.path);
    mNextWatch = now + 2.;
    if (list.empty()) return;
    mWatching = true;
    const bool asked = away([list]() { return look(list); }, [](const std::vector<Looked>& found)
    {
        auto& self = LLRPCreatorUpload::instance();
        self.mWatching = false;
        decltype(self.mSeen) seen;
        bool back = false;
        for (const auto& one : found)
        {
            auto* file = self.find(one.id);
            if (!file || one.bytes <= 0 || (one.bytes == file->bytes && one.saved == file->saved)) continue;
            const std::pair<S64, S64> state(one.bytes, one.saved);
            const auto was = std::find_if(self.mSeen.begin(), self.mSeen.end(), [&](const auto& entry) { return entry.first == one.id; });
            // Programs write a file in several goes. Wait until two looks in a row agree.
            if (was == self.mSeen.end() || was->second != state) { seen.emplace_back(one.id, state); continue; }
            if (file->state != State::Ready && file->state != State::Done && file->state != State::Failed) continue;
            if (file->state == State::Done)
            {
                AeloQuietLanding::pictures.erase(file->asset);
                file->before = file->asset;
                file->item.setNull();
                file->asset.setNull();
                file->placed = file->kept = false;
                back = true;
            }
            self.again(*file, false);
        }
        self.mSeen = std::move(seen);
        if (back) self.sink();
    });
    if (!asked) mWatching = false;
}

// ---------------------------------------------------------------- sending

void LLRPCreatorUpload::upload(S32 files, S64 price)
{
    const auto now = tally();
    if (now.reading || !now.ready || now.going || mLooking || now.ready != files || now.price != price) return;
    if (now.price > S64(purse())) { tell("You need L$" + Policy::grouped(now.price - purse()) + " more for these."); return; }
    std::vector<std::pair<LLUUID, std::string>> list;
    const auto& rack = LLRPCreatorRack::instance();
    ++mRunNumber;
    for (auto& file : mFiles)
    {
        if (!Policy::agree(file)) continue;
        file.told.clear();
        file.run = mRunNumber;
        // A new version of a file stays with the outfit it was for.
        if (file.before.isNull() || file.outfit.empty()) file.outfit = rack.any() ? rack.now().id : std::string();
        list.emplace_back(file.id, file.path);
    }
    if (list.empty()) return;
    mPurse = purse();
    mRun = true;
    mRunDone = mRunPaid = 0;
    mRunFiles = S32(list.size());
    // One last look, so what goes up is what is saved now.
    mLooking = true;
    const bool asked = away([list]() { return look(list); }, [](const std::vector<Looked>& found)
    {
        auto& self = LLRPCreatorUpload::instance();
        self.mLooking = false;
        for (const auto& one : found)
            if (auto* file = self.find(one.id); file && file->state == State::Agreed && (one.bytes != file->bytes || one.saved != file->saved))
                self.again(*file, true);
    });
    if (!asked) { mLooking = false; stop(); tell("The viewer is busy. Nothing was sent."); }
}

void LLRPCreatorUpload::stop()
{
    for (auto& file : mFiles) Policy::hold(file);
}

void LLRPCreatorUpload::send()
{
    if (mLooking || !gAgent.getRegion() || gAgent.getTeleportState() != LLAgent::TELEPORT_NONE) return;
    const F64 now = moment();
    S32 meshes = 0, pictures = 0;
    for (auto& file : mFiles)
    {
        if (file.state != State::Sending) continue;
        if (now - file.since > kAnswer) { lost(file, false, ""); continue; }
        ++(file.kind == Kind::Mesh ? meshes : pictures);
    }
    for (auto& file : mFiles)
    {
        if (file.state != State::Agreed) continue;
        if (file.kind == Kind::Mesh && (!file.mesh || file.mesh->region != mRegion)) { again(file, true); continue; }
        switch (Policy::step(file, now, mPurse, meshes, pictures))
        {
        case Policy::Step::Wait: break;
        case Policy::Step::Price: again(file, true); break;
        case Policy::Step::Ask: Policy::hold(file); file.told = dearer(file); break;
        case Policy::Step::Poor:
            stop();
            tell("You don't have enough L$ for the next one. Nothing more was sent.");
            return;
        case Policy::Step::Send:
            if (gAgent.getRegionCapability("NewFileAgentInventory").empty()) break; // the region is still introducing itself
            mPurse -= file.price;
            file.since = now;
            file.told.clear();
            ++(file.kind == Kind::Mesh ? meshes : pictures);
            if (file.kind == Kind::Mesh) sendMesh(file); else sendPicture(file);
            break;
        }
    }
}

void LLRPCreatorUpload::sendPicture(File& file)
{
    LLTransactionID ticket;
    ticket.generate();
    const LLUUID asset = ticket.makeAssetID(gAgent.getSecureSessionID()), id = file.id;
    AeloQuietLanding::pictures.insert(asset);
    file.state = State::Sending;
    file.asset = asset;
    auto parcel = std::make_shared<Parcel>(file.data, asset, file.name, file.name, 0, LLFolderType::FT_NONE, LLInventoryType::IT_NONE, LLAssetType::AT_TEXTURE,
        LLFloaterPerms::getNextOwnerPerms("Uploads"), LLFloaterPerms::getGroupPerms("Uploads"), LLFloaterPerms::getEveryonePerms("Uploads"),
        file.price, LLUUID::null, false,
        [id, asset](LLUUID made, LLSD answer)
        {
            auto& self = LLRPCreatorUpload::instance();
            AeloQuietLanding::pictures.erase(asset);
            auto* own = self.find(id);
            if (own && (own->state == State::Sending || own->state == State::Unsure))
                self.arrived(*own, answer["new_inventory_item"].asUUID(), made.notNull() ? made : asset, answer["upload_price"].asInteger());
        },
        [id, asset](LLUUID, LLSD answer, std::string why)
        {
            auto& self = LLRPCreatorUpload::instance();
            AeloQuietLanding::pictures.erase(asset);
            if (auto* own = self.find(id); own && own->state == State::Sending) self.lost(*own, !answer["aelo_unsure"].asBoolean(), why);
            return true;
        });
    file.data.clear();
    LLViewerAssetUpload::EnqueueInventoryUpload(gAgent.getRegionCapability("NewFileAgentInventory"), parcel);
}

void LLRPCreatorUpload::sendMesh(File& file)
{
    const LLUUID id = file.id;
    mSending = id;
    file.state = State::Sending;
    AeloQuietLanding::landed = [](const AeloQuietLanding::Mesh& made)
    {
        auto& self = LLRPCreatorUpload::instance();
        for (auto& own : self.mFiles)
        {
            // The answer and the item come separately, in either order.
            if (own.kind != Kind::Mesh || own.name != made.name || own.item.notNull()) continue;
            if (own.state != State::Sending && own.state != State::Unsure && own.state != State::Done) continue;
            own.item = made.item;
            own.asset = made.asset;
            if (own.state != State::Done) self.arrived(own, made.item, made.asset, made.price);
            return true;
        }
        return false;
    };
    AeloQuietLanding::trouble = [](const AeloQuietLanding::Trouble& what)
    {
        auto& self = LLRPCreatorUpload::instance();
        if (auto* own = self.find(self.mReviewing); own && own->name == what.name) return true; // its row gets the reason anyway
        for (auto& own : self.mFiles)
        {
            if (own.kind != Kind::Mesh || own.name != what.name || (own.state != State::Sending && own.state != State::Unsure)) continue;
            self.lost(own, what.answered, what.message);
            return true;
        }
        return false;
    };
    const auto mesh = file.mesh;
    auto answer = std::make_shared<Answer>();
    answer->done = [id](bool good)
    {
        auto& self = LLRPCreatorUpload::instance();
        auto* own = self.find(id);
        if (!own || own->state != State::Sending) return;
        if (good) self.arrived(*own, own->item, own->asset, own->price); else self.lost(*own, false, "");
    };
    mAnswers.push_back(answer);
    LLFloaterModelPreview::setUploadAmount(mesh->price);
    gMeshRepo.uploadModel(mesh->models, mesh->sources, mesh->scale, mesh->textures, mesh->skin, mesh->joints, mesh->lockScale, mesh->url, mesh->destination,
        true, LLHandle<LLWholeModelFeeObserver>(), answer->getWholeModelUploadObserverHandle());
}

void LLRPCreatorUpload::arrived(File& file, const LLUUID& item, const LLUUID& asset, S32 price)
{
    file.state = State::Done;
    file.since = moment();
    file.item = item;
    file.asset = asset;
    file.price = llmax(0, price > 0 ? price : file.price); // what it really cost, which may be less than you agreed to
    file.agreed = -1;
    file.told.clear();
    file.mesh.reset();
    file.data.clear();
    if (mSending == file.id) mSending.setNull();
    ++mRunDone;
    mRunPaid += file.price;
    LLRPCreatorLibrary::instance().dirty();
}

void LLRPCreatorUpload::lost(File& file, bool sure, const std::string& why)
{
    // Only a clear no gives the L$ back to the purse. Without an answer it may have been paid.
    if (file.state == State::Sending && sure && file.agreed > 0) mPurse += file.agreed;
    file.state = sure ? State::Failed : State::Unsure;
    file.agreed = -1;
    file.since = moment();
    file.mesh.reset();
    file.data.clear();
    if (file.item.isNull()) file.asset.setNull();
    std::string text(why);
    for (char& letter : text) if (letter == '\n' || letter == '\r') letter = ' ';
    LLStringUtil::trim(text);
    file.told = !sure ? "No answer came back. Look in your inventory before you try again."
        : text.empty() ? "Second Life didn't take this file." : text;
    if (mSending == file.id) mSending.setNull();
}

void LLRPCreatorUpload::finish()
{
    if (mLooking || (!mRun && !mSwapped)) return;
    const auto now = tally();
    if (now.going) return;
    // A new version is on its way to its place, so both are told at once.
    if (LLRPCreatorRack::instance().any())
        for (const auto& file : mFiles)
            if (file.state == State::Done && file.before.notNull() && file.item.notNull() && moment() - file.since < 3.) return;
    const bool run = mRun;
    mRun = false;
    const S32 waits = S32(std::count_if(mFiles.begin(), mFiles.end(), [](const File& file) { return file.state == State::Ready && !file.told.empty(); }));
    std::string text;
    const auto add = [&](const std::string& more) { text += (text.empty() ? "" : " ") + more; };
    if (run && mRunDone) add("Uploaded " + count(mRunDone, "file", "files") + (mRunPaid ? " for L$" + Policy::grouped(mRunPaid) : std::string()) + ".");
    // What you saved again took the place of its older version.
    if (mSwapped == 1) add("The new " + inQuotes(mSwappedName) + " is on " + count(mSwappedFaces, "face", "faces") + ". Undo brings the old one back.");
    else if (mSwapped) add(std::to_string(mSwapped) + " new pictures took the place of the old ones. Undo takes them back one by one.");
    mSwapped = mSwappedFaces = 0;
    if (run && waits) add(count(waits, "costs", "cost") + " more now and waited for you.");
    else if (run && now.trouble) add(count(now.trouble, "needs", "need") + " a look.");
    if (!text.empty()) tell(text);
}
