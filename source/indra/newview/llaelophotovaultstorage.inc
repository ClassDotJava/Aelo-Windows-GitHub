/** Private Photo Vault storage. Included by llaelophotovault.cpp.
 * SPDX-License-Identifier: LGPL-2.1-only */

namespace
{
namespace fs = std::filesystem;
namespace Fit = RPPhotoCapturePolicy;
constexpr int thumbEdge = 256;
constexpr int reviewEdge = 1536;
// Allow wide high-resolution snapshots while keeping a decoded RGBA image
// within LLImageBase's 256 MiB allocation limit.
constexpr U32 maxEdge = 16384;
constexpr U64 maxPixels = 8192ull * 8192;
constexpr size_t pngBudget = 260u * 1024u * 1024u;
constexpr const char* autoSetting = "AeloPhotoVaultAutoSave";

bool supported(U32 width, U32 height)
{
    return width && height && width <= maxEdge && height <= maxEdge && U64(width) * height <= maxPixels;
}

struct Photo
{
    std::string id, region, session, album;
    int width = 0, height = 0;
    bool favorite = false;
    std::string day() const { return id.substr(0, 10); }
    std::string time() const { return id.substr(11, 2) + ":" + id.substr(14, 2); }
};

struct Library
{
    LLUUID owner;
    fs::path folder;
    std::vector<Photo> photos;
    std::set<std::string> editing;
    std::string error;
    size_t pendingBytes = 0;
    int saving = 0;
    U64 revision = 0;
    bool loading = false, loaded = false;
};

using Book = std::shared_ptr<Library>;
Book book()
{
    static Book current;
    if (!current || current->owner != gAgent.getID())
    {
        current = std::make_shared<Library>();
        current->owner = gAgent.getID();
        current->folder = fs::path(fsyspath(RPPhotoCapture::defaultFolder())) / "Photo Vault" / current->owner.asString();
    }
    return current;
}

template<class Work, class Done>
bool background(Work work, Done done)
{
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    return main && worker && main->postTo(worker, std::move(work), std::move(done));
}

void problem(const Book& library, const std::string& message)
{
    if (library->owner != gAgent.getID() || library->error == message) return;
    library->error = message;
    LLSD args;
    args["MESSAGE"] = "Photo Vault — " + message;
    LLNotificationsUtil::add("GenericAlert", args);
}

std::string makeID()
{
    using Clock = std::chrono::system_clock;
    const auto point = Clock::now();
    const std::time_t now = Clock::to_time_t(point);
    std::tm local{};
#if LL_WINDOWS
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char stamp[32]{};
    std::strftime(stamp, sizeof(stamp), "%Y-%m-%d %H.%M.%S", &local);
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(point.time_since_epoch()).count() % 1000;
    return std::string(stamp) + "." + std::to_string(1000 + ms).substr(1) + "_" + LLUUID::generateNewID().asString();
}

// Only our own file names can become keys. User-supplied album and region
// labels are stored separately and are never interpreted as paths.
bool validID(const std::string& id)
{
    if (id.size() != 60 || id[23] != '_') return false;
    constexpr char pattern[] = "0000-00-00 00.00.00.000";
    for (size_t i = 0; i < 23; ++i)
    {
        if (pattern[i] == '0' ? (id[i] < '0' || id[i] > '9') : id[i] != pattern[i]) return false;
    }
    return id.find_first_not_of("0123456789abcdef-", 24) == std::string::npos;
}

bool regular(const fs::path& path)
{
    std::error_code ec;
    return fs::is_regular_file(fs::symlink_status(path, ec)) && !ec;
}

fs::path original(const fs::path& root, const std::string& id) { return root / (id + ".png"); }
fs::path infoFile(const fs::path& root, const std::string& id) { return root / ".vault" / (id + ".txt"); }
fs::path thumbFile(const fs::path& root, const std::string& id) { return root / ".vault" / (id + ".png"); }

bool writeBytes(const fs::path& target, const void* data, std::streamsize size)
{
    if (!data || size <= 0) return false;
    auto tmp = target;
    tmp += "." + LLUUID::generateNewID().asString() + ".tmp";
    std::error_code ec;
    std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
    out.write(static_cast<const char*>(data), size);
    out.close();
    if (out)
    {
        fs::rename(tmp, target, ec);
        if (!ec) return true;
    }
    fs::remove(tmp, ec);
    return false;
}

bool storeInfo(const fs::path& root, const Photo& shot)
{
    std::error_code ec;
    fs::create_directories(root / ".vault", ec);
    if (ec) return false;
    const auto line = [](std::string value) {
        for (char& c : value) if (c == 10 || c == 13) c = ' ';
        return value + "\n";
    };
    const std::string text = std::to_string(shot.width) + " " + std::to_string(shot.height) +
        (shot.favorite ? " 1\n" : " 0\n") + line(shot.region) + line(shot.session) + line(shot.album);
    return writeBytes(infoFile(root, shot.id), text.data(), std::streamsize(text.size()));
}

void readInfo(const fs::path& root, Photo& shot)
{
    const auto path = infoFile(root, shot.id);
    std::error_code ec;
    if (!regular(path) || fs::file_size(path, ec) > 2048 || ec) return;
    std::ifstream in(path, std::ios::binary);
    if (!(in >> shot.width >> shot.height >> shot.favorite)) return;
    in.ignore(2048, '\n');
    std::getline(in, shot.region);
    std::getline(in, shot.session);
    std::getline(in, shot.album);
}

struct Catalog
{
    std::vector<Photo> photos;
    bool ok = false;
};

Catalog scan(const fs::path& folder)
{
    Catalog result;
    try
    {
        std::error_code ec;
        if (!fs::exists(folder, ec)) { result.ok = !ec; return result; }
        fs::directory_iterator it(folder, ec), end;
        for (; !ec && it != end; it.increment(ec))
        {
            const auto& path = it->path();
            if (path.extension() != ".png") continue;
            Photo photo;
            photo.id = fsyspath(path.stem()).string();
            if (!validID(photo.id) || !regular(path)) continue;
            readInfo(folder, photo);
            result.photos.emplace_back(std::move(photo));
        }
        std::sort(result.photos.begin(), result.photos.end(), [](const Photo& a, const Photo& b){ return a.id > b.id; });
        result.ok = !ec;
    }
    catch (const std::exception&) {}
    return result;
}

void refresh(const Book& library)
{
    if (library->loading) return;
    library->loading = true;
    const auto revision = library->revision;
    if (!background([folder = library->folder] { return scan(folder); }, [library, revision](Catalog result)
    {
        library->loading = false;
        if (revision != library->revision) { refresh(library); return; }
        library->loaded = true;
        if (!result.ok) { problem(library, "Could not read the photo folder. Check its permissions, then refresh."); return; }
        library->photos = std::move(result.photos);
        ++library->revision;
        library->error.clear();
    }))
    {
        library->loading = false;
        library->loaded = true;
        problem(library, "Could not start the gallery. Try Refresh.");
    }
}

bool encodePNG(const fs::path& path, const LLPointer<LLImageRaw>& raw)
{
    if (raw.isNull() || raw->isBufferInvalid() || !supported(raw->getWidth(), raw->getHeight())) return false;
    // Write from the encoder's buffer directly. A second full-size allocation
    // would double peak memory and can exceed LLImageFormatted's byte limit.
    const size_t bytes = size_t(raw->getDataSize());
    const size_t capacity = bytes + bytes / 100 + raw->getHeight() + 8192;
    if (!bytes || capacity > pngBudget) return false;
    std::unique_ptr<U8[]> data(new U8[capacity]);
    LLPngWrapper png;
    {
        LLImageDataSharedLock lock(raw.get());
        if (!png.writePng(raw.get(), data.get(), capacity)) return false;
    }
    return writeBytes(path, data.get(), png.getFinalSize());
}

LLPointer<LLImageRaw> smallCopy(const LLPointer<LLImageRaw>& source, int edge)
{
    const auto fit = Fit::fit(source->getWidth(), source->getHeight(), edge);
    return fit.valid() ? source.get()->scaled(fit.width, fit.height) : LLPointer<LLImageRaw>();
}

enum class Written { Failed, Original, Complete };
Written writePhoto(const fs::path& folder, const Photo& photo, const LLPointer<LLImageRaw>& image,
                   const std::string& savedPNG)
{
    Written outcome = Written::Failed;
    try
    {
        std::error_code ec;
        fs::create_directories(folder, ec);
        if (ec) return outcome;
        const auto file = original(folder, photo.id);
        if (fs::exists(file, ec) || ec) return outcome;
        // A completed Studio PNG can be copied without another full encoding.
        // Keep both destinations independent even when an export is edited.
        bool copied = false;
        if (!savedPNG.empty() && regular(fsyspath(savedPNG)))
        {
            auto tmp = file;
            tmp += ".copy";
            if (fs::copy_file(fsyspath(savedPNG), tmp, fs::copy_options::none, ec))
            {
                fs::rename(tmp, file, ec);
                copied = !ec;
            }
            if (!copied) fs::remove(tmp, ec);
        }
        if (!copied && !encodePNG(file, image)) return outcome;
        outcome = Written::Original;
        if (storeInfo(folder, photo)) outcome = Written::Complete;
        // The PNG is the source of truth. A missing thumbnail is regenerated on demand.
        if (outcome == Written::Complete) encodePNG(thumbFile(folder, photo.id), smallCopy(image, thumbEdge));
    }
    catch (const std::exception&) {}
    return outcome;
}

struct Preview
{
    LLPointer<LLImageRaw> pixels;
    Fit::Fit fit;
};

LLPointer<LLImageRaw> decodePNG(const fs::path& path, bool thumbnail)
{
    std::error_code ec;
    if (!regular(path)) return {};
    const auto bytes = fs::file_size(path, ec);
    if (ec || bytes < 33 || bytes > (thumbnail ? 1024u * 1024u : pngBudget)) return {};
    std::ifstream in(path, std::ios::binary);
    U8 header[33];
    LLPngWrapper png;
    if (!in.read(reinterpret_cast<char*>(header), sizeof(header)) || !png.isValidPng(header)) return {};
    // Dimensions in the PNG header are 32-bit. The viewer's texture fields
    // are narrower. Check the original values before allocating a preview.
    const auto dimension = [&header](int i) {
        return (U32(header[i]) << 24) | (U32(header[i + 1]) << 16) | (U32(header[i + 2]) << 8) | U32(header[i + 3]);
    };
    const U32 w = dimension(16), h = dimension(20);
    if (!supported(w, h) || (thumbnail && (w > thumbEdge || h > thumbEdge))) return {};
    std::unique_ptr<U8[]> data(new U8[size_t(bytes)]);
    std::copy_n(header, sizeof(header), data.get());
    if (!in.read(reinterpret_cast<char*>(data.get() + sizeof(header)), std::streamsize(bytes - sizeof(header)))) return {};
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (!png.readPng(data.get(), S32(bytes), raw.get()) || raw->isBufferInvalid()) return {};
    return raw;
}

Preview preview(const fs::path& root, const std::string& id, bool large)
{
    try
    {
        const auto file = original(root, id);
        if (!regular(file)) return {};
        LLPointer<LLImageRaw> pixels;
        if (!large) pixels = decodePNG(thumbFile(root, id), true);
        if (pixels.isNull())
        {
            const auto full = decodePNG(file, false);
            if (full.isNull()) return {};
            pixels = smallCopy(full, large ? reviewEdge : thumbEdge);
            if (pixels.isNull() || pixels->isBufferInvalid()) return {};
            if (!large) encodePNG(thumbFile(root, id), pixels);
        }
        const auto fit = Fit::fit(pixels->getWidth(), pixels->getHeight(), large ? reviewEdge : thumbEdge);
        if (!fit.valid() || !pixels->scale(fit.texture_width, fit.texture_height, false) || pixels->isBufferInvalid()) return {};
        return {pixels, fit};
    }
    catch (const std::exception&) { return {}; }
}

void changePhoto(const Book& library, Photo photo, bool remove)
{
    if (!library->editing.insert(photo.id).second) return;
    if (!background([folder = library->folder, photo, remove]
    {
        try
        {
            const auto file = original(folder, photo.id);
            if (!regular(file)) return false;
            if (!remove) return storeInfo(folder, photo);
            // A removal is reversible in the file manager. It never affects
            // normal Studio exports or any Second Life inventory item.
            const auto retired = folder / "Removed";
            std::error_code ec;
            fs::create_directories(retired, ec);
            if (ec || fs::exists(retired / file.filename(), ec) || ec) return false;
            fs::rename(file, retired / file.filename(), ec);
            if (ec) return false;
            fs::remove(thumbFile(folder, photo.id), ec);
            fs::remove(infoFile(folder, photo.id), ec);
            return true;
        }
        catch (const std::exception&) { return false; }
    }, [library, photo, remove](bool ok)
    {
        library->editing.erase(photo.id);
        if (!ok) { problem(library, "Could not update this photo. Check the folder and refresh."); return; }
        auto& items = library->photos;
        auto it = std::find_if(items.begin(), items.end(), [&](const Photo& p){ return p.id == photo.id; });
        if (it != items.end())
        {
            if (remove) items.erase(it);
            else *it = photo;
        }
        library->error.clear();
        ++library->revision;
    }))
    {
        library->editing.erase(photo.id);
        problem(library, "Cannot start this change right now. Please try again.");
    }
}
} // anonymous namespace

bool enabled()
{
    return gAgent.getID().notNull() && gSavedPerAccountSettings.getBOOL(autoSetting);
}

void capture(LLPointer<LLImageRaw> image, const std::string& savedPNG)
{
    if (!enabled() || image.isNull() || image->isBufferInvalid()) return;
    auto library = book();
    if (!supported(image->getWidth(), image->getHeight()))
    {
        problem(library, "This photo exceeds the vault's size limit. Use Save to folder for this one.");
        return;
    }
    const size_t bytes = size_t(image->getDataSize());
    if (library->saving >= 24 || library->pendingBytes + bytes > 512ull * 1024 * 1024)
    {
        problem(library, "This shot could not be added. Let pending photos finish saving before taking more.");
        return;
    }
    static const std::string session = LLUUID::generateNewID().asString();
    Photo shot;
    shot.id = makeID();
    shot.session = session;
    shot.width = image->getWidth();
    shot.height = image->getHeight();
    if (gAgent.getRegion() && !AurexaRLV::blocked("showloc")) shot.region = gAgent.getRegion()->getName();
    ++library->saving;
    library->pendingBytes += bytes;
    if (!background([folder = library->folder, shot, image, savedPNG] { return writePhoto(folder, shot, image, savedPNG); },
        [library, shot, bytes](Written result)
    {
        --library->saving;
        library->pendingBytes -= bytes;
        if (result == Written::Failed)
        {
            problem(library, "Could not save a local photo. Check free space and folder permissions.");
            return;
        }
        if (library->loaded)
        {
            auto& photos = library->photos;
            auto it = std::lower_bound(photos.begin(), photos.end(), shot.id,
                [](const Photo& p, const std::string& id){ return p.id > id; });
            if (it == photos.end() || it->id != shot.id) photos.insert(it, shot);
            else *it = shot;
        }
        ++library->revision;
        if (result == Written::Original) problem(library, "The photo was saved, but its album information could not be written.");
        else library->error.clear();
    }))
    {
        --library->saving;
        library->pendingBytes -= bytes;
        problem(library, "Could not start saving this photo. Use Save to folder.");
    }
}
