/** Load bounded, local Orbit layouts and PNG artwork off the UI thread. */
#include "llviewerprecompiledheaders.h"
#include "llaelohudpack.h"
#include "llaurexaprofiledraw.h"
#include "llaurexashopaccount.h"
#include "llaurexashopapi.h"
#include "llaurexashopperf.h"
#include "llaurexathemepalette.h"
#include "llaurexarp.h"
#include "llagent.h"
#include "llbase64.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llimagepng.h"
#include "llsdjson.h"
#include "llsdutil.h"
#include "lluiimage.h"
#include "llaeloappearance.h"
#include "llaurexaglass.h"
#include "llviewercontrol.h"
#include "llnotificationsutil.h"
#include "llviewertexture.h"
#include "lllocalcliprect.h"
#include "llrender2dutils.h"
#include "workqueue.h"

#include <filesystem>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <system_error>
#include <utility>

namespace AeloHudPack
{
namespace
{
namespace fs = std::filesystem;
constexpr const char* setting = "AeloActiveHudPack";
constexpr const char* librarySetting = "AeloDownloadedHudPacks";
constexpr std::string_view shopPrefix = "shop:";
constexpr std::string_view listingPrefix = "hudpack_";
constexpr std::array roles{"dock", "button", "hover", "selected", "compass", "drawer", "status",
    "window", "wallpaper", "motion_art", "scene_train", "chat"};
constexpr size_t artCount = size_t(Art::Count);
constexpr size_t catalogLimit = 64;
constexpr int maxPngBytes = 4 * 1024 * 1024;
constexpr U32 maxPixels = 4 * 1024 * 1024;
constexpr S32 dockAtlasSize = 1024;
constexpr S32 chromeAtlasSize = 2048;
constexpr std::string_view kittyTheme = "kitty_hotline";
constexpr std::array<std::string_view, 5> refreshedThemes{
    "deep_current", "velvet_hour", "crimson_court", "gothic_eclipse", "velvet_senpai"};
bool refreshedTheme(std::string_view id)
{
    return std::find(refreshedThemes.begin(), refreshedThemes.end(), id) != refreshedThemes.end();
}
constexpr U32 textureSide(U32 pixels)
{
    U32 side = 1;
    while (side < pixels) side *= 2;
    return side;
}
struct Entry
{
    Listing label;
    Design design;
    fs::path path;
    std::array<std::string, artCount> artwork;
};
std::map<std::string, Entry> entries;
std::vector<Listing> listings;
struct Artwork
{
    Entry entry;
    std::array<LLUIImagePtr, artCount> images;
    LLPointer<LLViewerTexture> dockKeys;
    LLPointer<LLViewerTexture> chrome;
    F32 wallpaperAspect = 0.f;
    bool ready = false;
    bool compatibility = false;
};
Artwork installed, trial, bundled;
std::string bundledSelection;
unsigned bundledRequest = 0;
bool previewing = false;
bool previewReady = false;
unsigned previewRequest = 0;
std::string trialSelection, trialToken, trialStatus;
std::string requested;
std::string applied;
bool busy = false, scanning = false, scanned = false;
bool failed = false;
unsigned serial = 0, listSerial = 0, request = 0;
std::vector<ShopListing> shopListings;
std::string shopMessage, shopOrigin, shopToken;
std::string restoreToken, catalogToken;
LLUUID shopAgent, shopSession;
unsigned shopSerial = 0, shopRequest = 0, shopFetch = 0;
bool shopBusy = false, catalogBusy = false, restoreShop = false;
bool catalogRequested = false;
bool restoreAttempted = false;
bool catalogCacheRequested = false;
bool catalogOnline = false;
F64 nextShopCheck = 0.;
struct Thumbnail
{
    LLUIImagePtr image;
    F64 retry = 0.;
    F64 touched = 0.;
    bool pending = false;
};
std::map<std::string, Thumbnail> thumbnails;
size_t pendingThumbnails = 0;

Artwork& visibleArtwork()
{
    if (previewing && trial.ready) return trial;
    if (!previewing && installed.ready) return installed;
    return bundled;
}
bool safeFrames() { static LLCachedControl<bool> enabled(gSavedSettings, "AeloSafeThemeFrames", true); return enabled; }
constexpr bool needsSlice(Art role)
{
    return role <= Art::Selected || role == Art::Drawer || role == Art::Status || role == Art::Window || role == Art::Chat;
}
bool lowDensity(const Artwork& value)
{
    const auto scale = LLUI::getScaleFactor();
    for (size_t i = 0; i < artCount; ++i)
        if (value.images[i] && needsSlice(Art(i)) &&
            llmax(scale.mV[VX], scale.mV[VY]) > F32(value.entry.design.frames[i].tier) + .01f)
            return true;
    return false;
}

bool shopID(std::string_view id)
{
    return id.starts_with(listingPrefix) && id.size() > listingPrefix.size() &&
        id.size() <= listingPrefix.size() + 48 &&
        id.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_") == std::string_view::npos;
}

std::string listingID(std::string id)
{
    std::replace(id.begin(), id.end(), '-', '_');
    return std::string(listingPrefix) + id;
}

std::string utf8(const fs::path& path)
{
    const auto value = path.u8string();
    return {value.begin(), value.end()};
}

fs::path path(const std::string& value)
{
    return fs::path(std::u8string(value.begin(), value.end()));
}

bool token(std::string_view value)
{
    return !value.empty() && value.size() <= 48 &&
        std::all_of(value.begin(), value.end(), [](char c) {
            return (c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-';
        });
}

bool plain(const fs::path& file, bool directory)
{
    std::error_code error;
    const auto status = fs::symlink_status(file, error);
    if (error || !(directory ? fs::is_directory(status) : fs::is_regular_file(status))) return false;
    // Windows junctions may be reported as directories by symlink_status.
    const auto actual = fs::canonical(file, error);
    if (error) return false;
    const auto expected = fs::canonical(file.parent_path(), error) / file.filename();
    return !error && actual == expected;
}

bool integer(const LLSD& map, const char* key, int& output, int lo, int hi)
{
    if (!map.has(key)) return true;
    const auto item = map[key];
    if (!item.isInteger() || item.asInteger() < lo || item.asInteger() > hi) return false;
    output = item.asInteger();
    return true;
}

bool color(const LLSD& value, LLColor4& result)
{
    if (!value.isArray() || value.size() != 3) return false;
    for (int i = 0; i < 3; ++i)
    {
        if (!value[i].isInteger() || value[i].asInteger() < 0 || value[i].asInteger() > 255) return false;
        result.mV[i] = F32(value[i].asInteger()) / 255.f;
    }
    result.mV[3] = 1.f;
    return true;
}

bool windowMotion(const LLSD& value, AeloOriginMotion::Settings& result)
{
    if (!value.isMap()) return false;
    constexpr std::array<std::string_view, 8> keys{
        "style", "open_ms", "close_ms", "stiffness", "damping", "overshoot_pct", "stagger_ms", "shadow"};
    for (auto it = value.beginMap(); it != value.endMap(); ++it)
        if (std::find(keys.begin(), keys.end(), it->first) == keys.end()) return false;
    if (value.has("style"))
    {
        const auto style = value["style"].asString();
        if (!value["style"].isString() || (style != "scale" && style != "genie" && style != "fade")) return false;
        using AeloOriginMotion::Style;
        result.style = style == "genie" ? Style::Genie : style == "fade" ? Style::Fade : Style::Scale;
    }
    int open = 300, close = 200, stiffness = 320, damping = 30, overshoot = 2, stagger = 24;
    if (!integer(value, "open_ms", open, 120, 540) || !integer(value, "close_ms", close, 100, 440) ||
        !integer(value, "stiffness", stiffness, 180, 620) || !integer(value, "damping", damping, 18, 52) ||
        !integer(value, "overshoot_pct", overshoot, 0, 5) || !integer(value, "stagger_ms", stagger, 0, 30) ||
        (value.has("shadow") && !value["shadow"].isBoolean())) return false;
    result.open = F32(open) * .001f;
    result.close = F32(close) * .001f;
    result.stiffness = F32(stiffness);
    result.damping = F32(damping);
    if (value.has("overshoot_pct")) result.overshoot = F32(overshoot) * .01f;
    result.stagger = F32(stagger) * .001f;
    result.shadow = !value.has("shadow") || value["shadow"].asBoolean();
    return true;
}

bool parseManifest(const LLSD& data, Entry& out)
{
    if (!data.isMap() || !data["schema"].isInteger() || data["schema"].asInteger() != 1) return false;
    const auto id = data["id"].asString(), name = data["name"].asString();
    if (!data["id"].isString() || !token(id) ||
        !data["name"].isString() || name.empty() || name.size() > 48 ||
        std::any_of(name.begin(), name.end(), [](unsigned char c) { return c < 32 || c == 127; })) return false;
    auto& d = out.design;
    if (data.has("window_motion") && !windowMotion(data["window_motion"], d.windowMotion)) return false;
    const auto palette = data["palette"];
    if (!color(palette["surface"], d.surface) || !color(palette["raised"], d.raised) ||
        !color(palette["edge"], d.edge) || !color(palette["text"], d.text) ||
        !color(palette["accent"], d.accent)) return false;
    if (AeloAppearance::contrast(d.text, d.surface) < 4.5f ||
        AeloAppearance::contrast(d.text, d.raised) < 4.5f) return false;
    const auto shape = [](const LLSD& item, AurexaProfileDraw::Shape& result)
    {
        if (item.isUndefined()) return true;
        constexpr std::array<std::string_view, 10> names{
            "round", "capsule", "bevel", "blade", "shield", "ticket", "step", "stamp", "square", "oval"};
        const auto it = std::find(names.begin(), names.end(), item.asString());
        if (!item.isString() || it == names.end()) return false;
        result = static_cast<AurexaProfileDraw::Shape>(it - names.begin());
        return true;
    };
    const auto layout = data["layout"];
    const auto align = [](const LLSD& item, int& result)
    {
        if (item.isUndefined()) return true;
        const auto word = item.asString();
        if (!item.isString() || (word != "left" && word != "center" && word != "right")) return false;
        result = word == "left" ? -1 : word == "right" ? 1 : 0;
        return true;
    };
    if (!layout.isMap() || !align(layout["align"], d.align) ||
        !align(layout["compass_align"], d.compassAlign) || !integer(layout, "gap", d.gap, 4, 22) ||
        !integer(layout, "arc", d.arc, 0, 24) || !integer(layout, "split", d.split, 0, 46) ||
        !integer(layout, "inset", d.inset, 8, 36) || !integer(layout, "radius", d.radius, 4, 24) ||
        !shape(layout["button_shape"], d.button) || !shape(layout["dock_shape"], d.dock)) return false;
    const auto compass = data["compass"];
    if (!compass.isUndefined())
    {
        if (!compass.isMap() || !integer(compass, "width", d.compass.widthPercent, 84, 125)) return false;
        if (compass.has("track"))
        {
            constexpr std::array<std::string_view, 6> names{"straight", "arc", "steps", "dots", "split", "film"};
            const auto it = std::find(names.begin(), names.end(), compass["track"].asString());
            if (!compass["track"].isString() || it == names.end()) return false;
            d.compass.track = static_cast<RPCompassStyle::Track>(it - names.begin());
        }
        if (compass.has("roof") || compass.has("floor"))
        {
            const auto roof = compass["roof"], floor = compass["floor"];
            if (!roof.isArray() || !floor.isArray() || roof.size() != 11 || floor.size() != 11) return false;
            for (int i = 0; i < 11; ++i)
            {
                if (!roof[i].isInteger() || !floor[i].isInteger()) return false;
                const int a = roof[i].asInteger(), b = floor[i].asInteger();
                if (a < 0 || a > 23 || b < 80 || b > 100) return false;
                d.compass.roof[i] = a;
                d.compass.floor[i] = b;
            }
            if (compass.has("curved") && !compass["curved"].isBoolean()) return false;
            d.compass.curved = compass["curved"].asBoolean();
        }
    }
    const auto motion = data["motion"];
    if (!motion.isUndefined())
    {
        constexpr std::array<std::string_view, 4> names{"none", "glint", "embers", "ripple"};
        const auto it = std::find(names.begin(), names.end(), motion["style"].asString());
        if (!motion.isMap() || !motion["style"].isString() || it == names.end() ||
            !integer(motion, "period", d.period, 3, 15)) return false;
        d.motion = static_cast<Motion>(it - names.begin());
    }
    const auto artwork = data["artwork"];
    if (!artwork.isUndefined())
    {
        if (!artwork.isMap()) return false;
        for (auto it = artwork.beginMap(); it != artwork.endMap(); ++it)
        {
            const auto role = std::find(roles.begin(), roles.end(), it->first);
            const auto file = it->second.asString();
            if (role == roles.end() || !it->second.isString() || !file.ends_with(".png") ||
                !token(std::string_view(file).substr(0, file.size() - 4))) return false;
            out.artwork[size_t(role - roles.begin())] = file;
        }
    }
    // Legacy manifests carry no source-pixel geometry. Keep their colors and
    // layouts but fall back to a shape for surfaces that need slicing.
    const auto quality = data["quality"];
    if (quality.isMap())
    {
        if (!integer(quality, "chat_inset", d.chatInset, 8, 24)) d.chatInset = 10;
        const auto frames = quality["frames"];
        for (size_t i = 0; i < artCount; ++i)
        {
            const auto value = frames[roles[i]], insets = value["margins"];
            AeloFramePolicy::Frame spec;
            if (!value.isMap() || !insets.isArray() || insets.size() != 4 ||
                !value["tier"].isInteger() || !value["min_aspect"].isInteger() ||
                !value["max_aspect"].isInteger() ||
                !integer(value, "tier", spec.tier, 1, 4) || spec.tier == 3 ||
                !integer(value, "min_aspect", spec.minAspect, 20, 2400) ||
                !integer(value, "max_aspect", spec.maxAspect, spec.minAspect, 2400)) continue;
            bool valid = true;
            for (int j = 0; j < 4; ++j)
            {
                spec.margins[j] = insets[j].asInteger();
                valid = valid && insets[j].isInteger() && spec.margins[j] >= 1 && spec.margins[j] <= 256;
            }
            if (valid) d.frames[i] = spec;
        }
    }
    out.label = {id, name};
    return true;
}

bool parse(const fs::path& dir, Entry& out)
{
    const auto manifest = dir / "theme.json";
    if (!plain(manifest, false) || !parseManifest(AurexaRP::readJSON(utf8(manifest), 24 * 1024), out) ||
        out.label.id != utf8(dir.filename())) return false;
    out.path = dir;
    return true;
}

struct Loaded
{
    bool valid = true;
    std::array<LLPointer<LLImageRaw>, artCount> artwork;
    F32 wallpaperAspect = 0.f;
    std::array<std::array<S32, 2>, artCount> size{};
    LLPointer<LLImageRaw> dockKeys = nullptr;
    LLPointer<LLImageRaw> chrome = nullptr;
};

LLPointer<LLImageRaw> decodePng(std::string_view bytes, U32& used, F32* aspect = nullptr,
                                Art role = Art::Count, std::array<S32, 2>* source = nullptr, bool sheet = false)
{
    constexpr std::array<unsigned char, 16> signature{137,80,78,71,13,10,26,10,0,0,0,13,73,72,68,82};
    if (bytes.size() < 24 || bytes.size() > maxPngBytes ||
        std::memcmp(bytes.data(), signature.data(), signature.size()) != 0) return {};
    const auto dimension = [&](size_t offset)
    {
        U32 result = 0;
        for (size_t i = offset; i < offset + 4; ++i) result = (result << 8) | U8(bytes[i]);
        return result;
    };
    const U32 width = dimension(16), height = dimension(20);
    if (!width || width > 2048 || !height || height > 2048) return {};
    if (sheet && (width != 4*AurexaShopPerf::tileWidth || height != 4*AurexaShopPerf::tileHeight)) return {};
    if (role == Art::MotionArt && (width != height || (width != 256 && width != 512))) return {};
    if (role == Art::SceneTrain && (width != 1024 || height != 128)) return {};
    if (aspect) *aspect = F32(width) / F32(height);
    if (source) *source = {S32(width), S32(height)};
    const U32 texWidth = textureSide(width), texHeight = textureSide(height);
    used += texWidth * texHeight;
    if (used > maxPixels) return {};
    LLPointer<LLImagePNG> png = new LLImagePNG;
    auto* destination = png->allocateData(S32(bytes.size()));
    if (!destination) return {};
    std::memcpy(destination, bytes.data(), bytes.size());
    if (!png->updateData() || U32(png->getWidth()) != width || U32(png->getHeight()) != height) return {};
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (!png->decode(raw.get(), 0.f) || (raw->getComponents() != 3 && raw->getComponents() != 4)) return {};
    // Keep the original texels and pad the backing GL texture if necessary.
    // Preview and standalone textures remain backward compatible.
    if ((texWidth != width || texHeight != height) &&
        !raw->scale(S32(texWidth), S32(texHeight), role == Art::Count && !sheet)) return {};
    return raw;
}

LLPointer<LLImageRaw> decodeThumbnail(std::string_view bytes, bool sheet)
{
    if (bytes.size() > AurexaShopPerf::previewLimit(sheet)) return {};
    U32 used = 0;
    return decodePng(bytes, used, nullptr, Art::Count, nullptr, sheet);
}

std::string readPngFile(const fs::path& file)
{
    std::error_code error;
    if (!plain(file, false)) return {};
    const auto size = fs::file_size(file, error);
    if (error || size < 24 || size > maxPngBytes) return {};
    llifstream input(file, std::ios::binary);
    std::string bytes(size_t(size), '\0');
    if (!input.read(bytes.data(), std::streamsize(size))) return {};
    return bytes;
}

LLPointer<LLImageRaw> readAtlas(const fs::path& file, S32 side)
{
    U32 used = 0;
    std::array<S32, 2> size{};
    auto raw = decodePng(readPngFile(file), used, nullptr, Art::Count, &size);
    return size[0] == side && size[1] == side ? raw : LLPointer<LLImageRaw>{};
}

LLPointer<LLImageRaw> readDockKeys(const Entry& entry)
{
    fs::path file;
    if (entry.label.id == kittyTheme)
        file = path(gDirUtilp->getExpandedFilename(LL_PATH_SKINS, "default", "textures",
            "aurexa/kitty_hotline/dock-keys.png"));
    else if (refreshedTheme(entry.label.id) && !entry.path.empty())
        file = entry.path / "dock-keys.png";
    else return {};
    return readAtlas(file, dockAtlasSize);
}

void saveThumbnail(const fs::path& file, const std::string& key, const std::string& bytes)
{
    static std::mutex diskMutex;
    std::lock_guard lock(diskMutex);
    auto temporary = file;
    temporary += "." + LLUUID::generateNewID().asString() + ".tmp";
    llofstream output(temporary, std::ios::binary | std::ios::trunc);
    output.write(key.data(), std::streamsize(key.size()));
    output.write(bytes.data(), std::streamsize(bytes.size()));
    output.close();
    if (!output.fail()) LLFile::rename(temporary, file);
    std::error_code error;
    fs::remove(temporary, error);
}

void finishThumbnail(const std::string& url, const LLPointer<LLImageRaw>& raw)
{
    auto& thumbnail = thumbnails.at(url);
    thumbnail.pending = false;
    --pendingThumbnails;
    if (raw)
    {
        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
        if (texture && texture->hasGLTexture())
        {
            texture->setAddressMode(LLTexUnit::TAM_CLAMP);
            thumbnail.image = new LLUIImage(url, LLPointer<LLTexture>(texture.get()));
            return;
        }
    }
    thumbnail.retry = LLFrameTimer::getElapsedSeconds() + 60.;
    LL_WARNS("AeloStudio") << "theme preview could not be loaded." << LL_ENDL;
}

Loaded readArtwork(const Entry& entry)
{
    Loaded result;
    U32 used = 0;
    for (size_t i = 0; i < artCount; ++i)
    {
        if (entry.artwork[i].empty()) continue;
        if (!plain(entry.path.parent_path(), true) || !plain(entry.path, true))
            return Loaded{false, {}};
        const auto bytes = readPngFile(entry.path / entry.artwork[i]);
        result.artwork[i] = decodePng(bytes, used, i == size_t(Art::Wallpaper) ? &result.wallpaperAspect : nullptr,
            Art(i), &result.size[i]);
        if (!result.artwork[i]) return Loaded{false, {}};
    }
    result.dockKeys = readDockKeys(entry);
    if (refreshedTheme(entry.label.id))
        result.chrome = readAtlas(entry.path / "chrome-motion.png", chromeAtlasSize);
    return result;
}

Loaded shopArtwork(const Entry& entry, const LLSD& files)
{
    Loaded result;
    U32 used = 0;
    size_t total = 0;
    std::map<std::string, LLPointer<LLImageRaw>> byFile;
    std::map<std::string, F32> aspects;
    std::map<std::string, std::array<S32, 2>> sizes;
    for (size_t i = 0; i < artCount; ++i)
    {
        const auto& name = entry.artwork[i];
        if (name.empty()) continue;
        if (const auto existing = byFile.find(name); existing != byFile.end())
        {
            result.artwork[i] = existing->second;
            result.size[i] = sizes.at(name);
            if (i == size_t(Art::Wallpaper)) result.wallpaperAspect = aspects.at(name);
            continue;
        }
        const auto file = files[name];
        const auto encoded = file.asString();
        total += encoded.size();
        if (!file.isString() || encoded.empty() || encoded.size() > (maxPngBytes * 4u + 2u) / 3u + 2u ||
            total > 12u * 1024u * 1024u) return Loaded{false, {}};
        F32 aspect = 0.f;
        result.artwork[i] = decodePng(LLBase64::decodeAsString(encoded), used, &aspect, Art(i), &result.size[i]);
        if (!result.artwork[i]) return Loaded{false, {}};
        byFile.emplace(name, result.artwork[i]);
        aspects.emplace(name, aspect);
        sizes.emplace(name, result.size[i]);
        if (i == size_t(Art::Wallpaper)) result.wallpaperAspect = aspect;
    }
    if (files.size() != S32(byFile.size())) return Loaded{false, {}};
    result.dockKeys = readDockKeys(entry);
    return result;
}

bool drawAnimatedDockKey(const LLRect& box, F32 alpha, F32 hover, bool selected, bool pressed, F32 offset);

bool drawShared(AurexaGlass::PackSurface kind, const LLRect& box, F32 alpha)
{
    using Surface = AurexaGlass::PackSurface;
    const auto& selected = visibleArtwork().entry;
    const auto& d = selected.design;
    const bool window = kind == Surface::Window || kind == Surface::Panel;
    const auto art = window ? Art::Window :
        kind == Surface::Selected ? Art::Selected : kind == Surface::Hover ? Art::Hover :
        kind == Surface::Dock || kind == Surface::VerticalDock ? Art::Dock : Art::Button;
    if (box.getWidth() < 6 || box.getHeight() < 6 || selected.artwork[size_t(art)].empty()) return false;
    const F32 opacity = kind == Surface::Panel ? alpha * .86f : alpha;
    if (drawChrome(art, box, opacity, kind == Surface::VerticalDock)) return true;
    const auto shape = window || art == Art::Dock ? d.dock : d.button;
    const F32 radius = F32(d.radius);
    AurexaProfileDraw::silhouette(box, shape, d.edge % opacity, d.edge % opacity, radius);
    LLRect inner(box);
    inner.stretch(-1);
    AurexaProfileDraw::silhouette(inner, shape, d.raised % opacity, d.surface % opacity, radius);
    if (window || art == Art::Dock || inner.getWidth() < inner.getHeight() * 2 ||
        selected.artwork[size_t(Art::Drawer)].empty())
    {
        draw(art, inner, opacity, kind == Surface::VerticalDock);
        drawMotion(art, inner, motionPhase(), opacity, kind == Surface::VerticalDock);
    }
    else
    {
        draw(Art::Drawer, inner, opacity);
        drawMotion(art, inner, motionPhase(), opacity);
        const auto light = art == Art::Selected ? d.text : d.accent;
        if (inner.getWidth() > 8)
            gl_rect_2d(inner.mLeft + 4, inner.mBottom + 2, inner.mRight - 4, inner.mBottom + 1,
                light % (opacity * (art == Art::Selected ? .9f : art == Art::Hover ? .65f : .3f)));
    }
    return true;
}

void artworkChanged()
{
    const auto& view = visibleArtwork();
    AurexaGlass::drawPackSurface = view.ready && view.images[size_t(Art::Window)] ? drawShared : nullptr;
    AurexaGlass::drawPackDockKey = view.ready && view.dockKeys ? drawAnimatedDockKey : nullptr;
    if (AurexaGlass::drawPackSurface)
    {
        const auto& d = view.entry.design;
        AurexaGlass::packTheme = view.entry.label.id;
        using Shape = AurexaProfileDraw::Shape;
        using Control = AeloAppearance::Shape;
        AurexaGlass::packControlShape = d.button == Shape::Oval || d.button == Shape::Capsule ? Control::Capsule :
            d.button == Shape::Round ? Control::Squircle : Control::Bevel;
        AurexaGlass::packControlRoundness = llclamp(d.radius / 17.f, .32f, 1.f);
        AurexaGlass::packInk = d.text;
        AurexaGlass::packAccent = d.accent;
        AurexaGlass::packEdge = d.edge;
        AurexaGlass::packSurfaceColor = d.surface;
        AurexaGlass::packRaisedColor = d.raised;
        const auto muted = AurexaProfileDraw::mix(d.text, d.surface, .24f);
        AurexaGlass::packMuted = AeloAppearance::contrast(muted, d.raised) >= 4.5f &&
            AeloAppearance::contrast(muted, d.surface) >= 4.5f ? muted : d.text;
    }
    ++serial;
}

void clearArtwork()
{
    applied.clear();
    installed = {};
    artworkChanged();
}

bool prepare(const Entry& candidate, const Loaded& result, Artwork& target)
{
    if (!result.valid) return false;
    Artwork next;
    next.entry = candidate;
    next.wallpaperAspect = result.wallpaperAspect;
    for (size_t index = 0; index < artCount; ++index)
    {
        const auto& raw = result.artwork[index];
        if (!raw) continue;
        const bool slice = needsSlice(Art(index));
        // Mipmap independent images. Atlas cells must use bilinear filtering
        // with a sample inset until art is supplied with mip-safe gutters.
        const bool atlas = index == size_t(Art::MotionArt);
        const bool mipmap = !atlas && (!slice || result.chrome);
        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), mipmap);
        if (!texture || !texture->hasGLTexture()) return false;
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(mipmap ? LLTexUnit::TFO_TRILINEAR : LLTexUnit::TFO_BILINEAR);
        auto image = new LLUIImage(candidate.artwork[index], LLPointer<LLTexture>(texture.get()));
        next.images[index] = image;
        const auto& size = result.size[index];
        if (size[0] != raw->getWidth() || size[1] != raw->getHeight())
            image->setClipRegion(LLRectf(0.f, F32(size[1]) / raw->getHeight(), F32(size[0]) / raw->getWidth(), 0.f));
        if (index == size_t(Art::Window))
            image->setScaleRegion(LLRectf(.06f, .88f, .94f, .08f));
        if (slice && !candidate.design.frames[index].fitsSource(size[0], size[1]))
            next.compatibility = true;
    }
    const auto uploadAtlas = [](const LLPointer<LLImageRaw>& raw) -> LLPointer<LLViewerTexture>
    {
        if (!raw) return {};
        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
        if (!texture || !texture->hasGLTexture()) return {};
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        return texture;
    };
    next.dockKeys = uploadAtlas(result.dockKeys);
    next.chrome = uploadAtlas(result.chrome);
    if ((candidate.label.id == kittyTheme || refreshedTheme(candidate.label.id)) && !next.dockKeys)
        LL_WARNS("AeloStudio") << "Could not load dock-key artwork for " << candidate.label.id << LL_ENDL;
    next.ready = true;
    target = std::move(next);
    return true;
}

// Bundled art follows the already-selected premium theme. It does not enter the
// download library or change shop ownership, theme IDs, or the user's selection.
void updateBundledArtwork()
{
    if (!onlinePacksEnabled()) return;
    auto id = AurexaThemePalette::key();
    if (!refreshedTheme(id) || (previewing ? trial.ready : installed.ready)) id.clear();
    if (id == bundledSelection) return;

    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!id.empty() && (!main || !worker)) return;
    const unsigned current = ++bundledRequest;
    bundledSelection = id;
    if (bundled.ready)
    {
        bundled = {};
        artworkChanged();
    }
    if (id.empty()) return;

    const auto directory = path(gDirUtilp->getExpandedFilename(LL_PATH_SKINS, "default", "textures",
        "aurexa/premium-refresh/" + id));
    if (!main->postTo(worker, [directory]() -> std::pair<Entry, Loaded>
        {
            Entry entry;
            if (!parse(directory, entry)) return {Entry{}, Loaded{false, {}}};
            auto artwork = readArtwork(entry);
            return {std::move(entry), std::move(artwork)};
        }, [current, id](std::pair<Entry, Loaded> result)
        {
            if (current != bundledRequest || id != AurexaThemePalette::key()) return;
            if (prepare(result.first, result.second, bundled)) artworkChanged();
            else LL_WARNS("AeloStudio") << "Could not load bundled premium artwork for " << id << LL_ENDL;
        })) bundledSelection.clear();
}

void load(const std::string& id)
{
    const auto found = entries.find(id);
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    const unsigned current = ++request;
    busy = false;
    failed = false;
    if (found == entries.end())
    {
        failed = !id.empty();
        clearArtwork();
        return;
    }
    if (!main || !worker)
    {
        failed = true;
        return;
    }
    const Entry candidate = found->second;
    busy = main->postTo(worker, [candidate] { return readArtwork(candidate); },
        [current, candidate](Loaded result)
        {
            if (current != request) return;
            busy = false;
            if (!prepare(candidate, result, installed))
            {
                failed = true;
                return; // Keep the last good theme if a replacement is corrupt.
            }
            applied = requested;
            artworkChanged();
        });
    if (!busy) failed = true;
}
}

std::string folder()
{
    return gDirUtilp->getExpandedFilename(LL_PATH_USER_SETTINGS, "aelo_hud_packs");
}

void scan()
{
    if (!onlinePacksEnabled()) return;
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (scanning || !main || !worker) return;
    if (!scanned && !gSavedSettings.getString(setting).empty())
        requested = gSavedSettings.getString(setting);
    scanning = main->postTo(worker, [dir = path(folder())]
    {
        std::map<std::string, Entry> result;
        std::error_code ec;
        fs::create_directory(dir, ec);
        if (!plain(dir, true)) return result;
        size_t visited = 0;
        for (fs::directory_iterator it(dir, ec), end;
            !ec && it != end && visited++ < 512 && result.size() < catalogLimit; it.increment(ec))
        {
            if (!plain(it->path(), true)) continue;
            Entry entry;
            if (parse(it->path(), entry))
            {
                const auto id = entry.label.id;
                result.emplace(id, std::move(entry));
            }
        }
        return result;
    }, [](std::map<std::string, Entry> result)
    {
        scanned = true;
        scanning = false;
        entries = std::move(result);
        listings.clear();
        for (const auto& item : entries) listings.push_back(item.second.label);
        ++listSerial;
        if (!requested.starts_with(shopPrefix)) load(requested);
    });
}

bool loading() { return scanning || busy; }
unsigned catalogRevision() { return listSerial; }
const std::vector<Listing>& catalog() { return listings; }
const std::vector<ShopListing>& shopCatalog() { return shopListings; }
unsigned shopRevision() { return shopSerial; }
bool downloading() { return shopBusy || catalogBusy; }
bool canRemove() { return installed.ready || busy || shopBusy || !gSavedSettings.getString(setting).empty(); }
bool downloaded(const std::string& id)
{
    if (shopAgent.isNull() || shopOrigin.empty() || !shopID(id)) return false;
    const LLSD library = gSavedPerAccountSettings.getLLSD(librarySetting);
    return library[shopOrigin][id].asBoolean();
}
std::string previewURL(const std::string& id)
{
    if (shopOrigin.empty() || !shopID(id)) return {};
    std::string url = shopOrigin + "/previews/" + id + ".png";
    const auto item = std::find_if(shopListings.begin(), shopListings.end(), [&](const ShopListing& row) { return row.id == id; });
    // Keep the final extension recognizable by the viewer's texture fetcher.
    if (item != shopListings.end() && !item->version.empty()) url += "?v=" + item->version + ".png";
    return url;
}
LLUIImagePtr thumbnail(const std::string& url)
{
    // Native themes work independently of downloadable HUD packs. Their
    // sheets must be padded before GL upload, not stretched across cells.
    const bool sheet = url.ends_with(".viewer.png");
    const auto base = sheet ? AurexaShopAPI::endpoint() : shopOrigin;
    if (base.empty() || !url.starts_with(base)) return {};
    const auto route = url.substr(base.size());
    if (sheet ? !AurexaShopPerf::themeSheet(route) : !route.starts_with("/previews/hudpack_")) return {};
    const F64 now = LLFrameTimer::getElapsedSeconds();
    auto found = thumbnails.find(url);
    // A padded sheet takes up to 4 MiB. Retain the eight visible tiles plus
    // four spares for the detail panel and the previous page.
    const bool recycleSheet = sheet && found == thumbnails.end() &&
        std::count_if(thumbnails.begin(), thumbnails.end(), [](const auto& item) {
            return item.first.ends_with(".viewer.png");
        }) >= 12;
    if (found == thumbnails.end() && (thumbnails.size() >= catalogLimit || recycleSheet))
    {
        auto oldest = thumbnails.end();
        for (auto item = thumbnails.begin(); item != thumbnails.end(); ++item)
            if (!item->second.pending && (!recycleSheet || item->first.ends_with(".viewer.png")) &&
                (oldest == thumbnails.end() || item->second.touched < oldest->second.touched))
                oldest = item;
        if (oldest == thumbnails.end()) return {};
        thumbnails.erase(oldest);
    }
    auto& preview = thumbnails[url];
    preview.touched = now;
    if (preview.image || preview.pending || now < preview.retry || pendingThumbnails >= 4) return preview.image;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return {};
    const auto version = AurexaShopAPI::sha256(route);
    const auto file = path(gDirUtilp->getExpandedFilename(LL_PATH_CACHE,
        "aelo-hud-preview-" + AurexaShopAPI::sha256(base + route.substr(0, route.find('?'))) + ".cache"));
    preview.pending = true;
    ++pendingThumbnails;
    if (!main->postTo(worker, [file, version, sheet] {
        std::error_code error;
        const auto size = fs::file_size(file, error);
        if (error || size <= version.size() || size > AurexaShopPerf::previewLimit(sheet) + version.size()) return LLPointer<LLImageRaw>();
        llifstream input(file, std::ios::binary);
        std::string data(size_t(size), '\0');
        if (!input.read(data.data(), std::streamsize(data.size())) || !data.starts_with(version)) return LLPointer<LLImageRaw>();
        return decodeThumbnail(std::string_view(data).substr(version.size()), sheet);
    }, [main, worker, url, file, version, base, route, sheet](const LLPointer<LLImageRaw>& cached) {
        if (cached) { finishThumbnail(url, cached); return; }
        AurexaShopAPI::previewImage(base, route, [main, worker, url, file, version, sheet](const LLSD& response) {
            const auto& bytes = response.asBinary();
            if (!bytes.empty() && main->postTo(worker, [file, version, sheet, data = std::string(bytes.begin(), bytes.end())] {
                auto decoded = decodeThumbnail(data, sheet);
                if (decoded) saveThumbnail(file, version, data);
                return decoded;
            }, [url](const LLPointer<LLImageRaw>& raw) { finishThumbnail(url, raw); })) return;
            finishThumbnail(url, {});
        });
    })) finishThumbnail(url, {});
    return {};
}
const std::string& selection() { return requested; }
const std::string& appliedSelection() { return applied; }
std::string activeName() { return installed.ready ? installed.entry.label.name : std::string{}; }
std::string status()
{
    if (!shopMessage.empty()) return shopMessage;
    if (failed) return installed.ready ? "Pack unavailable. Still using " + installed.entry.label.name + "." :
        "Pack unavailable. Using your current theme.";
    if (installed.ready)
    {
        const auto title = "Theme: " + installed.entry.label.name;
        if (safeFrames() && lowDensity(installed)) return title + " · Low-resolution art; using simplified frames.";
        if (safeFrames() && installed.compatibility) return title + " · Some frames use simplified artwork.";
        return title;
    }
    return "Place a pack in user_settings/aelo_hud_packs, then refresh.";
}
void select(const std::string& id)
{
    if (!id.empty() && !entries.count(id)) return;
    ++shopRequest;
    shopBusy = false;
    restoreShop = false;
    restoreAttempted = false;
    shopMessage.clear();
    requested = id;
    gSavedSettings.setString(setting, id);
    if (id.empty())
    {
        ++request;
        busy = failed = false;
        clearArtwork();
        shopToken.clear();
        shopMessage = "Following your current theme.";
        ++listSerial;
    }
    else load(id);
}

void updateShop()
{
    if (!onlinePacksEnabled()) return;
    const auto origin = AurexaShopAPI::endpoint();
    const auto agent = gAgent.getID(), session = gAgent.getSessionID();
    if (shopAgent == agent && shopSession == session && shopOrigin == origin) return;
    shopAgent = agent;
    shopSession = session;
    shopOrigin = origin;
    shopToken.clear();
    catalogToken.clear();
    catalogRequested = false;
    catalogCacheRequested = catalogOnline = false;
    restoreToken.clear();
    restoreAttempted = false;
    nextShopCheck = 0.;
    shopBusy = catalogBusy = false;
    ++shopRequest;
    ++shopFetch;
    ++shopSerial;
    shopListings.clear();
    shopMessage.clear();
    const auto saved = gSavedSettings.getString(setting);
    restoreShop = saved.starts_with(shopPrefix);
    endPreview();
    if (installed.ready && installed.entry.path.empty())
    {
        clearArtwork();
    }
    if (restoreShop) requested = saved;
}

namespace
{
std::vector<ShopListing> parseShopListings(const LLSD& items, bool verified)
{
    std::vector<ShopListing> result;
    if (!items.isArray() || items.size() > S32(catalogLimit)) return result;
    for (const auto& row : llsd::inArray(items))
    {
        const auto id = row["id"].asString(), name = row["name"].asString();
        if (!shopID(id) || name.empty() || name.size() > 48 || !row["price"].isInteger() ||
            row["price"].asInteger() < 0 || row["price"].asInteger() > 100000) continue;
        auto version = row["version"].asString();
        if (version.size() != 64 || version.find_first_not_of("0123456789abcdef") != std::string::npos)
            version.clear();
        const auto quality = row["quality_status"].asString();
        result.push_back({id, name, std::move(version), row["price"].asInteger(), verified && row["owned"].asBoolean(),
                          quality == "fail", quality == "warning"});
    }
    return result;
}

std::string shopCatalogCache(const std::string& origin)
{
    return gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo-hud-catalog-" + AurexaShopAPI::sha256(origin) + ".json");
}

void finishShopInstall(const std::string& id, const std::string& token)
{
    ++request;
    busy = false;
    failed = false;
    requested = std::string(shopPrefix) + id;
    applied = requested;
    gSavedSettings.setString(setting, requested);
    gSavedSettings.setBOOL("RPTopBarEnabled", true);
    shopToken = token;
    LLSD library = gSavedPerAccountSettings.getLLSD(librarySetting);
    if (library[shopOrigin].has(id) || library[shopOrigin].size() < S32(catalogLimit))
    {
        library[shopOrigin][id] = true;
        gSavedPerAccountSettings.setLLSD(librarySetting, library);
    }
    if (!token.empty())
        for (auto& listing : shopListings)
            if (listing.id == id) listing.owned = true;
    ++shopSerial;
    ++listSerial;
    shopMessage.clear();
    artworkChanged();
}
}

void refreshShop()
{
    if (!onlinePacksEnabled()) return;
    updateShop();
    if (catalogBusy || shopOrigin.empty() || shopAgent.isNull()) return;
    const auto origin = shopOrigin;
    const auto cache = shopCatalogCache(origin);
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!catalogCacheRequested && main && worker)
    {
        const auto agent = shopAgent, session = shopSession;
        catalogCacheRequested = main->postTo(worker, [cache] {
            return parseShopListings(AurexaRP::readJSON(cache, 32 * 1024), false);
        }, [origin, agent, session](std::vector<ShopListing> rows) {
            if (shopAgent != agent || shopSession != session || shopOrigin != origin || catalogOnline || rows.empty()) return;
            shopListings = std::move(rows);
            ++shopSerial;
        });
    }
    const auto token = AurexaShopAccount::token();
    catalogToken = token;
    catalogRequested = true;
    const auto current = ++shopFetch;
    catalogBusy = true;
    if (!shopBusy) shopMessage.clear();
    AurexaShopAPI::request(origin, "/v1/hud-packs", token, LLSD(), [current, token, cache, worker](LLSD response)
    {
        updateShop();
        if (current != shopFetch) return;
        catalogBusy = false;
        if (token != AurexaShopAccount::token())
        {
            refreshShop();
            return;
        }
        if (!response["items"].isArray() || response["items"].size() > S32(catalogLimit))
        {
            if (!shopBusy) shopMessage = "Could not load the shop themes.";
            return;
        }
        shopListings = parseShopListings(response["items"], true);
        catalogOnline = true;
        if (applied.starts_with(shopPrefix) && installed.ready && installed.entry.path.empty() &&
            (shopToken.empty() || response["linked"].asBoolean()) &&
            std::none_of(shopListings.begin(), shopListings.end(), [](const auto& listing) {
                return std::string_view(applied).substr(shopPrefix.size()) == listing.id;
            }))
        {
            select("");
            shopMessage = "This theme is no longer available. Your viewer theme was restored.";
        }
        if (worker)
        {
            LLSD publicRows = LLSD::emptyArray();
            for (const auto& item : shopListings)
            {
                LLSD row;
                row["id"] = item.id;
                row["name"] = item.name;
                row["version"] = item.version;
                row["price"] = item.price;
                row["quality_status"] = item.needsUpdate ? "fail" : item.artWarning ? "warning" : "unchecked";
                publicRows.append(row);
            }
            worker->post([cache, body = boost::json::serialize(LlsdToJson(publicRows))] {
                AurexaRP::writeJSONText(cache, body);
            });
        }
        ++shopSerial;
    });
}

namespace
{
void requestShopArtwork(const std::string& id, bool forPreview)
{
    if (!onlinePacksEnabled()) return;
    updateShop();
    if (!shopID(id) || (!forPreview && shopBusy) || shopOrigin.empty() || shopAgent.isNull()) return;
    if (!forPreview) restoreShop = false;
    auto& revision = forPreview ? previewRequest : shopRequest;
    const auto current = ++revision;
    const auto token = AurexaShopAccount::token();
    if (!forPreview) shopBusy = true;
    if (forPreview) trialStatus = "Loading theme preview…";
    else shopMessage = "Downloading theme…";
    const auto reportFailure = [forPreview](const std::string& message) {
        if (forPreview) trialStatus = message;
        else { shopBusy = false; shopMessage = message; }
    };
    const auto validRequest = [current, forPreview] {
        return current == (forPreview ? previewRequest : shopRequest);
    };
    const auto receive = [validRequest, reportFailure, forPreview, id, token](LLSD response)
    {
        updateShop();
        if (!validRequest()) return;
        const LLSD& value = response;
        if (value["http_status"].asInteger() == 409)
        {
            reportFailure("This theme needs an artwork update before it can be installed.");
            return;
        }
        Entry candidate;
        if (value["item"].asString() != id || !value["premium"].isBoolean() ||
            !parseManifest(value["manifest"], candidate) || listingID(candidate.label.id) != id ||
            !value["files"].isMap() || value["files"].size() > S32(artCount) ||
            (value["premium"].asBoolean() && token != AurexaShopAccount::token()))
        {
            const auto error = value["error"].asString();
            reportFailure(error.empty() ? "Could not download this theme." : error);
            return;
        }
        auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
        const bool premium = value["premium"].asBoolean();
        const auto files = value["files"];
        if (main && worker && main->postTo(worker, [candidate, files] { return shopArtwork(candidate, files); },
            [candidate, validRequest, reportFailure, forPreview, id, token, premium](Loaded result)
            {
                updateShop();
                if (!validRequest()) return;
                if (!forPreview) shopBusy = false;
                if ((premium && token != AurexaShopAccount::token()) || !prepare(candidate, result, forPreview ? trial : installed))
                {
                    reportFailure("Could not load this theme. Refresh and try again.");
                    return;
                }
                if (forPreview)
                {
                    previewReady = true;
                    trialSelection = std::string(shopPrefix) + id;
                    trialToken = premium ? token : std::string{};
                    return;
                }
                finishShopInstall(id, premium ? token : std::string{});
            })) return;
        reportFailure("Could not prepare this theme. Try again.");
    };
    const std::string route = "/v1/hud-packs/" + id;
    AurexaShopAPI::request(shopOrigin, route + "?artwork=5", token, LLSD(),
        [receive, validRequest, route, token, id](LLSD response)
    {
        updateShop();
        if (!validRequest()) return;
        const LLSD& value = response;
        if (value["item"].asString() != id || value["artwork_version"].asInteger() >= 5)
        {
            receive(std::move(response));
            return;
        }
        AurexaShopAPI::request(shopOrigin, route + "?artwork=4", token, LLSD(),
            [receive, validRequest, route, token, id](LLSD previous)
        {
            updateShop();
            if (!validRequest()) return;
            const LLSD& pack = previous;
            if (pack["item"].asString() != id || pack["artwork_version"].asInteger() >= 4)
            {
                receive(std::move(previous));
                return;
            }
            AurexaShopAPI::request(shopOrigin, route + "?artwork=3", token, LLSD(),
                [receive, validRequest, route, token, id](LLSD legacy)
            {
                updateShop();
                if (!validRequest()) return;
                const LLSD& value = legacy;
                if (!value.has("artwork_version") && value["item"].asString() == id)
                    AurexaShopAPI::request(shopOrigin, route + "?artwork=2", token, LLSD(), receive);
                else receive(std::move(legacy));
            });
        });
    });
}
}

void download(const std::string& id)
{
    if (!onlinePacksEnabled()) return;
    requestShopArtwork(id, false);
}

bool preview(const std::string& id)
{
    if (!onlinePacksEnabled()) return id.empty();
    endPreview();
    if (id.empty())
    {
        previewing = true;
        artworkChanged();
        return true;
    }
    if (id.starts_with(shopPrefix))
    {
        updateShop();
        if (shopOrigin.empty() || shopAgent.isNull() || !shopID(id.substr(shopPrefix.size()))) return false;
        requestShopArtwork(id.substr(shopPrefix.size()), true);
        return true;
    }
    const auto found = entries.find(id);
    auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (found == entries.end() || !main || !worker) return false;
    const Entry candidate = found->second;
    const unsigned current = ++previewRequest;
    trialStatus = "Loading theme preview…";
    return main->postTo(worker, [candidate] { return readArtwork(candidate); }, [candidate, current, id](Loaded result) {
        if (current != previewRequest) return;
        if (!prepare(candidate, result, trial))
        {
            trialStatus = "Could not load this theme preview.";
            return;
        }
        previewReady = true;
        trialSelection = id;
    });
}

void showPreview()
{
    if (!previewReady) return;
    previewing = true;
    artworkChanged();
}

void endPreview()
{
    ++previewRequest;
    trialStatus.clear();
    if (!previewing && !previewReady) return;
    previewing = previewReady = false;
    trial = {};
    trialSelection.clear();
    trialToken.clear();
    artworkChanged();
}

bool previewActive() { return previewReady; }
const std::string& previewStatus() { return trialStatus; }

bool applyPreview()
{
    if (!onlinePacksEnabled()) return false;
    updateShop();
    if (!previewReady || !trial.ready) return false;
    const bool shop = trialSelection.starts_with(shopPrefix);
    const std::string id = shop ? trialSelection.substr(shopPrefix.size()) : trialSelection;
    const auto token = trialToken;
    if (!token.empty() && (token != AurexaShopAccount::token() ||
        (AurexaShopAccount::linked() && !AurexaShopAccount::owns(id)))) return false;
    ++shopRequest;
    shopBusy = restoreShop = restoreAttempted = false;
    installed = std::move(trial);
    endPreview();
    if (shop) finishShopInstall(id, token);
    else
    {
        ++request;
        busy = failed = false;
        shopMessage.clear();
        shopToken.clear();
        applied = requested = id;
        gSavedSettings.setString(setting, id);
        gSavedSettings.setBOOL("RPTopBarEnabled", true);
    }
    return true;
}

unsigned revision()
{
    if (!onlinePacksEnabled())
    {
        // Keep old ZIPs and product IDs in place. Archive only the selection;
        // the shop maps its original purchase ID to the native theme.
        const auto previous = gSavedSettings.getString(setting);
        if (!previous.empty())
        {
            gSavedSettings.setString("AeloArchivedHudPack", previous);
            gSavedSettings.setString(setting, "");
        }
        if (installed.ready || trial.ready || bundled.ready || !requested.empty())
        {
            ++request; ++shopRequest; ++previewRequest; ++bundledRequest;
            installed = {}; trial = {}; bundled = {};
            requested.clear(); applied.clear();
            busy = shopBusy = previewing = previewReady = false;
            artworkChanged();
        }
        return serial;
    }
    updateBundledArtwork();
    if (const F64 now = LLFrameTimer::getElapsedSeconds(); now >= nextShopCheck)
    {
        updateShop();
        nextShopCheck = now + 1.;
        if (catalogRequested && !catalogBusy && catalogToken != AurexaShopAccount::token())
            refreshShop();
        if (previewReady && !trialToken.empty() && (trialToken != AurexaShopAccount::token() ||
            (AurexaShopAccount::linked() && !AurexaShopAccount::owns(trialSelection.substr(shopPrefix.size())))))
            endPreview();
        const auto saved = gSavedSettings.getString(setting);
        if (saved.starts_with(shopPrefix) && !shopAgent.isNull())
        {
            const auto token = AurexaShopAccount::token();
            if (installed.ready && installed.entry.path.empty() && !shopToken.empty() && token != shopToken)
            {
                clearArtwork();
                shopToken.clear();
                restoreShop = true;
            }
            if (installed.ready && applied == saved && !shopToken.empty() && AurexaShopAccount::linked() &&
                !AurexaShopAccount::owns(saved.substr(shopPrefix.size())))
            {
                // Only verified ownership can remove a licensed pack. A stalled
                // refresh leaves the last verified account and design in place.
                select("");
                shopMessage = "This theme is no longer owned. Your viewer theme was restored.";
                LLSD args;
                args["MESSAGE"] = shopMessage;
                LLNotificationsUtil::add("GenericAlertOK", args);
                return serial;
            }
            if (restoreShop && !shopBusy && !shopOrigin.empty() && (!restoreAttempted || restoreToken != token))
            {
                restoreAttempted = true;
                restoreToken = token;
                download(saved.substr(shopPrefix.size()));
                restoreShop = true; // Retry only if the shop connection changes.
            }
        }
    }
    if (!scanned && !scanning && !gSavedSettings.getString(setting).empty()) scan();
    return serial;
}
const Design* active()
{
    if (!onlinePacksEnabled()) return nullptr;
    const auto& view = visibleArtwork();
    return view.ready ? &view.entry.design : nullptr;
}
unsigned artworkRevision()
{
    if (!onlinePacksEnabled()) return revision();
    updateBundledArtwork();
    return serial;
}
std::string_view activeId()
{
    return active() ? std::string_view(visibleArtwork().entry.label.id) : std::string_view{};
}

const char* posterImage(std::string_view id)
{
    for (const auto prefix : {std::string_view("shop:"), std::string_view("local:"), std::string_view("hudpack_")})
        if (id.starts_with(prefix)) id.remove_prefix(prefix.size());
    if (id == "arcade_cabinet") return "AeloArcadeLoginBackdrop";
    if (id == "paper_district") return "AeloPaperDistrictLoginBackdrop";
    if (id == "sample_room") return "AeloSampleRoomLoginBackdrop";
    if (id == "night_service") return "AeloNightServiceLoginBackdrop";
    if (id == "kitty_hotline") return "AeloKittyHotlineLoginBackdrop";
    if (id == "chromaforge") return "AeloNative_chromaforge_Backdrop";
    if (id == "lumen_grove") return "AeloNative_lumen_grove_Backdrop";
    if (id == "sunstone_relay") return "AeloNative_sunstone_relay_Backdrop";
    if (id == "ink_mischief") return "AeloNative_ink_mischief_Backdrop";
    if (id == "noir_studio") return "AeloNative_noir_studio_Backdrop";
    if (id == "aura") return "AeloNative_aura_Backdrop";
    if (id == "oxblood") return "AeloNative_oxblood_Backdrop";
    if (id == "archive") return "AeloNative_archive_Backdrop";
    if (id == "afterimage") return "AeloNative_afterimage_Backdrop";
    if (id == "milk_and_honey") return "AeloNative_milk_and_honey_Backdrop";
    if (id == "titanium") return "AeloNative_titanium_Backdrop";
    if (id == "blush_index") return "AeloNative_blush_index_Backdrop";
    if (id == "koi_garden") return "AeloNative_koi_garden_Backdrop";
    if (id == "deep_current") return "AeloDeepCurrentRefreshThumbnail";
    if (id == "velvet_hour") return "AeloVelvetHourRefreshThumbnail";
    if (id == "crimson_court") return "AeloCrimsonCourtRefreshThumbnail";
    if (id == "gothic_eclipse") return "AeloGothicEclipseRefreshThumbnail";
    if (id == "velvet_senpai") return "AeloVelvetSenpaiRefreshThumbnail";
    return nullptr;
}

bool remoteCollection(std::string_view id)
{
    return id == "arcade_cabinet" || id == "paper_district" || id == "sample_room" || id == "night_service" || id == "kitty_hotline";
}

namespace
{
// Cell geometry matches the bundled premium artwork generator.
struct LightBand
{
    S32 width, height, top;
    S32 count = 16, first = 0;
};
constexpr LightBand dockLights{512, 96, 0}, compassLights{512, 80, 384},
    buttonLights{512, 96, 704}, windowLights{512, 128, 1088}, wallpaperLights{256, 144, 1600};

void drawReflections(LLTexture* texture, S32 side, const LightBand& band, F32 strength,
                     F32 seconds, F32 offset, const auto& draw)
{
    const F64 phase = std::fmod(LLFrameTimer::getElapsedSeconds() / F64(seconds) + F64(offset), 1.);
    const F32 sample = F32(phase) * F32(band.count);
    const S32 frame = llclamp(S32(sample), 0, band.count - 1);
    const F32 blend = sample - F32(frame);
    const S32 columns = side / band.width;
    const auto uv = [&](S32 index)
    {
        const S32 tile = band.first + index;
        const F32 x = F32((tile % columns) * band.width), y = F32(band.top + (tile / columns) * band.height);
        const F32 size = F32(side);
        return LLRectf((x + .5f) / size, 1.f - (y + .5f) / size,
                       (x + F32(band.width) - .5f) / size, 1.f - (y + F32(band.height) - .5f) / size);
    };
    // Only light changes during interpolation. Keep the surface's alpha,
    // including when a floater is being captured for an opening animation.
    gGL.blendFunc(LLRender::BF_SOURCE_ALPHA, LLRender::BF_ONE, LLRender::BF_ZERO, LLRender::BF_ONE);
    draw(texture, uv(frame), strength * (1.f - blend));
    if (blend > 0.f) draw(texture, uv((frame + 1) % band.count), strength * blend);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
}

bool drawChromeArtwork(Art role, LLRect box, F32 alpha, bool vertical, bool topCap, bool bottomCap,
                       F32 offset = 0.f)
{
    const auto& art = visibleArtwork();
    if (!art.ready || !art.chrome || !art.chrome->hasGLTexture() ||
        box.getWidth() < 8 || box.getHeight() < 8 || alpha <= 0.f)
        return false;
    const bool control = (role >= Art::Button && role <= Art::Selected) || role == Art::Status;
    const bool compass = role == Art::Compass;
    if (!control && !compass && role != Art::Dock && role != Art::Window && role != Art::Drawer && role != Art::Chat)
        return false;

    const bool compact = control && box.getWidth() * 2 < box.getHeight() * 3;
    const auto surface = compact ? Art::Status : role == Art::Status ? Art::Button : role;
    const auto& image = art.images[size_t(surface)];
    if (!image || !image->getImage()) return false;
    const S32 sourceWidth = image->getWidth(), sourceHeight = image->getHeight();
    if (sourceWidth < 1 || sourceHeight < 1) return false;
    auto spec = art.entry.design.frames[size_t(surface)];
    spec.maxAspect = 10000;
    if (role == Art::Window) spec.margins = {72, 56, 72, 56};
    else if (role == Art::Drawer) spec.margins = {36, 27, 36, 27};
    else if (control && !compact) spec.margins = {66, 20, 66, 20};
    const auto layout = vertical ? AurexaProfileDraw::FrameLayout::Vertical : AurexaProfileDraw::FrameLayout::Compact;
    if (compact || compass)
    {
        const F32 scale = llmin(F32(box.getWidth()) / F32(sourceWidth), F32(box.getHeight()) / F32(sourceHeight));
        const S32 w = llmax(1, ll_round(F32(sourceWidth) * scale));
        const S32 h = llmax(1, ll_round(F32(sourceHeight) * scale));
        const S32 left = box.getCenterX() - w / 2, bottom = box.getCenterY() - h / 2;
        box = LLRect(left, bottom + h, left + w, bottom);
    }
    const auto render = [&](LLTexture* tex, const LLRectf& uv, F32 opacity)
    {
        if (compact || compass)
        {
            gl_draw_scaled_image(box.mLeft, box.mBottom, box.getWidth(), box.getHeight(),
                                 tex, LLColor4::white % opacity, uv);
            return true;
        }
        return AurexaProfileDraw::frame(box, tex, uv, sourceWidth, sourceHeight, spec, opacity,
                                       topCap, bottomCap, false, layout);
    };
    if (!render(image->getImage(), image->getClipRegion(), alpha)) return false;
    if ((!control && role != Art::Dock && !compass && role != Art::Window) || motionPhase() < 0.f) return true;

    const auto& texture = compact ? art.dockKeys : art.chrome;
    if (!texture || !texture->hasGLTexture()) return true;
    const bool highlighted = role == Art::Selected || role == Art::Hover;
    const LightBand band = compact ? LightBand{128, 128, 0, 32, highlighted ? 32 : 0} :
        role == Art::Dock ? dockLights : compass ? compassLights : role == Art::Window ? windowLights : buttonLights;
    const F32 strength = alpha * (role == Art::Window ? .76f : highlighted ? 1.f : .94f);
    drawReflections(texture.get(), compact ? dockAtlasSize : chromeAtlasSize, band, strength,
                    F32(art.entry.design.period) * .64f, offset, render);
    return true;
}
}

bool drawChrome(Art role, const LLRect& box, F32 alpha, bool vertical)
{
    return drawChromeArtwork(role, box, alpha, vertical, true, true);
}

bool hasChromeArtwork()
{
    const auto& atlas = visibleArtwork().chrome;
    return atlas && atlas->hasGLTexture();
}

bool draw(Art role, const LLRect& box, F32 alpha, bool vertical)
{
    if (!active() || box.getWidth() < 1 || box.getHeight() < 1 || role == Art::Count) return false;
    if (drawChrome(role, box, alpha, vertical)) return true;
    const size_t index = size_t(role);
    const auto& image = visibleArtwork().images[index];
    if (!image) return false;
    const auto tint = LLColor4::white % alpha;
    if (safeFrames() && needsSlice(role))
    {
        const auto& value = visibleArtwork();
        const auto& spec = value.entry.design.frames[index];
        if (!vertical && AurexaProfileDraw::frame(box, image->getImage(), image->getClipRegion(),
                image->getWidth(), image->getHeight(), spec, alpha)) return true;
        // Keep the vertical rail's backing shape and tokens. Its old rotation
        // was applied to the entire stretched bitmap.
        const auto& d = value.entry.design;
        AurexaProfileDraw::silhouette(box, role == Art::Window || role == Art::Dock ? d.dock : d.button,
            d.raised % alpha, d.surface % alpha, F32(d.radius));
        if (!vertical && role != Art::Chat && image->getWidth() > 0 && image->getHeight() > 0)
        {
            const F32 sourceAspect = F32(image->getWidth()) / F32(image->getHeight());
            const F32 destAspect = F32(box.getWidth()) / F32(box.getHeight());
            // Preserve legacy artwork on matching shapes, such as square
            // button faces. Don't stretch it over unlike aspect ratios.
            if (destAspect >= sourceAspect * .9f && destAspect <= sourceAspect * 1.1f &&
                AurexaProfileDraw::densityFits(box, image->getWidth(), image->getHeight()))
            {
                const S32 width = llmin(box.getWidth(), ll_round(box.getHeight() * sourceAspect));
                const S32 height = llmin(box.getHeight(), ll_round(width / sourceAspect));
                image->draw(box.getCenterX()-width/2, box.getCenterY()-height/2, width, height, tint);
            }
        }
        return true;
    }
    if (!vertical)
    {
        if (safeFrames() && role == Art::Compass && image->getWidth() > 0 && image->getHeight() > 0)
        {
            const F32 ratio = llmin(F32(box.getWidth()) / image->getWidth(),
                                  F32(box.getHeight()) / image->getHeight());
            const S32 width = ll_round(ratio * image->getWidth()), height = ll_round(ratio * image->getHeight());
            const LLRect contained(box.getCenterX() - width / 2, box.getCenterY() - height / 2 + height,
                                   box.getCenterX() - width / 2 + width, box.getCenterY() - height / 2);
            if (!AurexaProfileDraw::densityFits(contained, image->getWidth(), image->getHeight())) return false;
            image->draw(contained, tint);
        }
        else image->draw(box, tint);
    }
    else
    {
        const AurexaProfileDraw::Placed upright(F32(box.mRight), F32(box.mBottom), 90.f);
        image->draw(0, 0, box.getHeight(), box.getWidth(), tint);
    }
    return true;
}

bool drawChat(const LLRect& box, F32 alpha, bool topCap, bool bottomCap)
{
    if (!safeFrames() || !active()) return false;
    if (drawChromeArtwork(Art::Chat, box, alpha, false, topCap, bottomCap)) return true;
    const auto& value = visibleArtwork();
    const size_t index = size_t(Art::Chat);
    const auto& image = value.images[index];
    return image && AurexaProfileDraw::frame(box, image->getImage(), image->getClipRegion(),
        image->getWidth(), image->getHeight(), value.entry.design.frames[index], alpha, topCap, bottomCap);
}

int chatInset()
{
    const auto* d = active();
    if (!safeFrames() || !d) return 10;
    const auto& frame = d->frames[size_t(Art::Chat)];
    const auto scale = LLUI::getScaleFactor();
    const F32 density = llmin(scale.mV[VX], scale.mV[VY]);
    const int padding = density > 0.f && llmax(scale.mV[VX], scale.mV[VY]) <= frame.tier + .01f ?
        S32(std::ceil(*std::max_element(frame.margins.begin(), frame.margins.end()) / density)) : 0;
    return llclamp(d->chatInset + padding, 8, maxChatInset);
}

bool reduceDockMotion()
{
    static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion", false);
    static LLCachedControl<bool> overrideSystem(gSavedSettings, "AeloDockMotionOverride", false);
    return reduced || (AeloAppearance::tokens.reduceMotion && !overrideSystem) || !gFocusMgr.getAppHasFocus();
}

F32 motionPhase()
{
    static LLCachedControl<bool> motion(gSavedSettings, "AurexaPremiumMotion", true);
    const auto* design = active();
    if (!design || design->motion == Motion::None || !motion || reduceDockMotion()) return -1.f;
    const F64 time = std::floor(LLFrameTimer::getElapsedSeconds() * 12.) / 12.;
    return F32(std::fmod(time, F64(design->period))) / F32(design->period);
}

namespace
{
bool drawAnimatedDockKey(const LLRect& box, F32 alpha, F32 hover, bool selected, bool pressed, F32 offset)
{
    constexpr S32 columns = 8, frames = 32;
    if (alpha <= 0.f || box.getWidth() < 12 || box.getHeight() < 12) return false;
    const auto* design = active();
    const auto& art = visibleArtwork();
    const auto& atlas = art.dockKeys;
    if (!design || !atlas || !atlas->hasGLTexture()) return false;
    if (art.chrome)
    {
        LLRect face = box;
        if (pressed && box.getHeight() > 12) face.stretch(-1);
        return drawChromeArtwork(selected || pressed ? Art::Selected : hover > .20f ? Art::Hover : Art::Button,
                                 face, alpha, false, true, true, offset);
    }

    static LLCachedControl<bool> premiumMotion(gSavedSettings, "AurexaPremiumMotion", true);
    const bool animate = premiumMotion && !reduceDockMotion();
    // The top 32 cells are idle keys. The bottom 32 are the backlit keys
    // used for active tools and presses. Each row has eight 128px cells.
    const bool kitty = activeId() == kittyTheme;
    const F64 loopSeconds = kitty ? 1.85 : F64(design->period) * .5;
    const F64 phase = animate ? std::fmod(LLFrameTimer::getElapsedSeconds() / loopSeconds + offset, 1.) : 0.;
    const S32 frame = llclamp(S32(phase * frames), 0, frames - 1) + (selected || pressed ? frames : 0);
    constexpr F32 cell = 1.f / columns, inset = .5f / dockAtlasSize;
    const F32 u = F32(frame % columns) * cell;
    const F32 v = 1.f - F32(frame / columns) * cell;

    const bool labeled = box.getWidth() > box.getHeight();
    if (labeled)
    {
        const auto edge = AurexaProfileDraw::mix(design->edge, design->accent, hover);
        const auto fill = AurexaProfileDraw::mix(design->raised, design->accent, selected ? .20f : .10f * hover);
        AurexaProfileDraw::rounded(box, box.getHeight() * .35f, edge % alpha, fill % alpha);
    }
    const S32 diameter = llmin(box.getWidth(), box.getHeight());
    const S32 size = diameter - (pressed ? llmax(2, diameter / 12) : 0);
    const S32 left = box.mLeft + (diameter - size) / 2;
    const S32 bottom = box.mBottom + (diameter - size) / 2 - (pressed ? 1 : 0);
    const auto base = kitty ? LLColor4(.96f,.86f,.93f,1.f) : LLColor4(.90f,.92f,.95f,1.f);
    const auto color = AurexaProfileDraw::mix(base, LLColor4::white, hover);
    gl_draw_scaled_image(left, bottom, size, size, atlas.get(), color % alpha,
        LLRectf(u+inset, v-inset, u+cell-inset, v-cell+inset));
    return true;
}

void drawMotif(const LLUIImagePtr& atlas, const LLRect& box, F32 phase, F32 alpha)
{
    if (!atlas || box.isEmpty() || alpha <= 0.f) return;
    auto texture = atlas->getImage();
    if (!texture || atlas->getTextureWidth() <= 0 || atlas->getTextureHeight() <= 0) return;
    const S32 frame = llclamp(S32(phase * 16.f), 0, 15);
    const F32 x = F32(frame % 4) * .25f, y = 1.f - F32(frame / 4) * .25f;
    const F32 dx = .5f / llmax(4, atlas->getTextureWidth()), dy = .5f / llmax(4, atlas->getTextureHeight());
    if (safeFrames() && !AurexaProfileDraw::densityFits(box, atlas->getTextureWidth()/4, atlas->getTextureHeight()/4))
        return;
    gl_draw_scaled_image(box.mLeft, box.mBottom, box.getWidth(), box.getHeight(), texture.get(),
        LLColor4::white % alpha, LLRectf(x+dx, y-dy, x+.25f-dx, y-.25f+dy));
}

void wallpaperMotif(const LLUIImagePtr& atlas, const LLRect& box, F32 phase, F32 alpha, bool paper)
{
    const F32 angle = llmax(0.f, phase) * F_TWO_PI;
    const S32 size = llmax(14, ll_round(llmin(box.getWidth(), box.getHeight()) * (paper ? .20f : .17f)));
    const S32 x = box.mLeft + ll_round(F32(box.getWidth()) * (.84f + (paper ? .06f : .018f) * std::sin(angle)));
    const S32 y = box.mBottom + ll_round(F32(box.getHeight()) * (.77f + .03f * std::sin(angle * 2.f)));
    drawMotif(atlas, LLRect(x-size/2, y+size/2, x+size/2, y-size/2), phase, alpha);
}

void trainScene(const LLUIImagePtr& art, const LLRect& box, F32 phase, F32 opacity, F32 scrim = 0.f)
{
    if (!art || box.isEmpty() || opacity <= 0.f) return;
    const auto texture = art->getImage();
    if (!texture || art->getTextureWidth() <= 0) return;

    // The lower edge follows the station rails in the 16:9 wallpaper.
    const F32 travel = phase < 0.f ? .67f : phase;
    const F32 left = -.27f + 1.29f * travel;
    const F32 length = .43f, height = .094f;
    const F32 alpha = opacity * llclamp((left + length - .29f) / .17f, 0.f, 1.f);
    if (alpha <= 0.f || left >= 1.f) return;
    const auto rail = [](F32 x) { return .38f - .215f * x; };
    const auto quad = [&](F32 start, F32 end, F32 leftBottom, F32 rightBottom, F32 tall,
                          const LLColor4& bottom, const LLColor4& top, bool flipped)
    {
        gGL.getTexUnit(0)->bind(texture.get());
        gGL.begin(LLRender::TRIANGLES);
        const auto vertex = [&](F32 x, F32 y, F32 s, F32 t, const LLColor4& color)
        {
            gGL.color4fv(color.mV);
            gGL.texCoord2f(s, flipped ? 1.f - t : t);
            gGL.vertex2f(F32(box.mLeft) + x * F32(box.getWidth()), F32(box.mTop) - y * F32(box.getHeight()));
        };
        vertex(start, leftBottom, 0.f, 0.f, bottom);
        vertex(end, rightBottom, 1.f, 0.f, bottom);
        vertex(end, rightBottom - tall, 1.f, 1.f, top);
        vertex(start, leftBottom, 0.f, 0.f, bottom);
        vertex(end, rightBottom - tall, 1.f, 1.f, top);
        vertex(start, leftBottom - tall, 0.f, 1.f, top);
        gGL.end();
    };
    const F32 visibility = 1.f - .65f * scrim;
    const F32 start = left + .18f;
    const LLColor4 reflection(1.f, .72f, .36f, alpha * visibility * .22f);
    quad(start, start + length * .83f, .96f, .98f, .16f, reflection % 0.f, reflection, true);
    const auto tint = LLColor4::white % (alpha * visibility);
    quad(left, left + length, rail(left), rail(left + length), height, tint, tint, false);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}
}

void loginArtwork(std::string_view id, const LLRect& box, F32 alpha)
{
    const bool paper = id == "shop:hudpack_paper_district";
    const bool night = id == "shop:hudpack_night_service";
    const bool kitty = id == "shop:hudpack_kitty_hotline";
    if (!paper && !night && !kitty && id != "shop:hudpack_sample_room") return;
    static LLCachedControl<bool> lowPower(gSavedSettings, "AurexaLoginLowPower", false);
    static LLCachedControl<bool> motion(gSavedSettings, "AurexaPremiumMotion", true);
    const F64 period = night ? 12. : paper ? 4. : 3.;
    const F32 phase = motion && !lowPower && !reduceDockMotion() ?
        F32(std::fmod(LLFrameTimer::getElapsedSeconds(), period) / period) : -1.f;
    if (night) trainScene(LLUI::getUIImage("AeloNightServiceTrain"), box, phase, alpha);
    else wallpaperMotif(LLUI::getUIImage(paper ? "AeloPaperDistrictMotion" :
        kitty ? "AeloKittyHotlineMotion" : "AeloSampleRoomMotion"), box,
        llmax(0.f, phase), alpha, paper);
}

void drawMotion(Art role, const LLRect& box, F32 phase, F32 alpha, bool vertical, bool lightweight)
{
    const auto* design = active();
    if (!design || alpha <= 0.f || box.getWidth() < 12 || box.getHeight() < 12) return;
    if (visibleArtwork().chrome) return;
    const auto& d = *design;
    const auto id = activeId();
    const bool paper = id == "paper_district", cloth = id == "sample_room";
    const auto& atlas = visibleArtwork().images[size_t(Art::MotionArt)];
    if (atlas && role != Art::MotionArt)
    {
        const F32 cycle = phase < 0.f ? 0.f : std::fmod(phase * 2.f, 1.f);
        if (role == Art::Wallpaper) wallpaperMotif(atlas, box, cycle, alpha, paper);
        else
        {
            const S32 width = box.getWidth(), height = box.getHeight();
            const bool wide = width >= height * 2;
            const bool trim = role == Art::Window || role == Art::Dock || role == Art::Compass || role == Art::Drawer;
            const S32 size = llclamp(role == Art::Window ? llmin(width, height) / 9 :
                ll_round(F32(vertical ? width : height) * (wide || trim ? .61f : .45f)), 7, 48);
            const S32 drift = ll_round(std::sin(cycle * F_TWO_PI) * (paper ? 3.f : 1.5f));
            const S32 x = vertical ? box.getCenterX() : box.mRight - size / 2 - (wide || trim ? 6 : 1);
            const S32 y = vertical || role == Art::Window ? box.mBottom + size / 2 + 4 :
                wide || trim ? box.getCenterY() : box.mBottom + size / 2 + 1;
            const S32 cx = llclamp(x + drift, box.mLeft + size / 2, box.mRight - (size+1) / 2);
            const S32 cy = llclamp(y, box.mBottom + size / 2, box.mTop - (size+1) / 2);
            if (size <= llmin(width, height))
                drawMotif(atlas, LLRect(cx-size/2, cy+(size+1)/2, cx+(size+1)/2, cy-size/2), cycle,
                    alpha * (trim || wide ? .90f : .67f));
        }
        return;
    }
    if (phase < 0.f) return;
    if (role == Art::Wallpaper)
    {
        if (paper || cloth)
        {
            const F32 angle = phase * F_TWO_PI;
            const F32 width = F32(box.getWidth()), height = F32(box.getHeight());
            // Keep ambient detail over the artwork, away from the login form.
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            gGL.begin(LLRender::TRIANGLES);
            for (S32 i = 0; i < 5; ++i)
            {
                const F32 travel = angle + F32(i) * 1.7f;
                const F32 x = F32(box.mLeft) + width * (.61f + .066f * F32(i) + .017f * std::cos(travel));
                const F32 y = F32(box.mBottom) + height * (.44f + .11f * std::sin(travel));
                const F32 size = paper ? 4.f : 2.f;
                gGL.color4fv((d.accent % (alpha * (.14f + .20f * std::cos(travel) * std::cos(travel)))).mV);
                gGL.vertex2f(x-size,y-size*.5f);
                gGL.vertex2f(x+size,y);
                gGL.vertex2f(x-size*.4f,y+size*.6f);
            }
            gGL.end();
            gGL.color4f(1.f, 1.f, 1.f, 1.f);
            return;
        }
        const S32 y = box.mTop - ll_round(F32(box.getHeight() - 1) * phase);
        gl_rect_2d(box.mLeft, y + 3, box.mRight, y - 3, d.accent % (alpha * .08f));
        gl_rect_2d(box.mLeft, y + 1, box.mRight, y - 1, d.accent % (alpha * .24f));
        return;
    }

    const bool longTrim = role == Art::Dock || role == Art::Compass ||
        role == Art::Drawer || role == Art::Window;
    const F32 length = F32(vertical ? box.getHeight() : box.getWidth());
    const F32 depth = F32(vertical ? box.getWidth() : box.getHeight());
    const F32 margin = llclamp(length * .13f, 3.f, 28.f);
    const F32 span = length - 2.f * margin;
    const F32 edge = llclamp(depth * .18f, 3.f, 10.f);
    const F32 trail = llclamp(span * .22f, 3.f, longTrim ? 48.f : 10.f);
    const LLColor4 alternate = id == "arcade_cabinet" ? LLColor4(.98f, .28f, .70f, 1.f) : d.text;
    const auto wave = [](F32 t) { return .5f - .5f * std::cos(t * 6.2831853f); };

    // Feathered quads keep the light sweep smooth between whole UI pixels.
    // Both dock orientations share the same math and use no extra textures.
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLES);
    const auto vertex = [&](F32 along, F32 across, const LLColor4& color)
    {
        gGL.color4fv(color.mV);
        if (vertical) gGL.vertex2f(F32(box.mLeft) + across, F32(box.mBottom) + along);
        else gGL.vertex2f(F32(box.mLeft) + along, F32(box.mBottom) + across);
    };
    const auto band = [&](F32 start, F32 end, F32 across, F32 halfWidth, const LLColor4& from, const LLColor4& to)
    {
        vertex(start, across - halfWidth, from);
        vertex(end, across - halfWidth, to);
        vertex(end, across + halfWidth, to);
        vertex(start, across - halfWidth, from);
        vertex(end, across + halfWidth, to);
        vertex(start, across + halfWidth, from);
    };
    const auto sweep = [&](F32 p, F32 across, const LLColor4& color)
    {
        const F32 center = margin + p * span;
        const F32 strength = alpha * (.30f + .64f * wave(p));
        const F32 start = llmax(margin, center - trail), end = llmin(length - margin, center + trail);
        const F32 halfWidth = longTrim ? 1.6f : .9f;
        band(start, center, across, halfWidth, color % 0.f, color % strength);
        band(center, end, across, halfWidth, color % strength, color % 0.f);
    };
    if (paper)
    {
        const F32 x = margin + span * wave(phase);
        const F32 y = role == Art::Compass ? depth - edge * .55f : edge * .7f;
        const F32 size = longTrim ? 3.5f : 1.8f;
        const auto ink = d.accent % (alpha * .9f);
        vertex(x - size, y, ink);
        vertex(x, y + size, ink);
        vertex(x + size, y, ink);
        vertex(x - size, y, ink);
        vertex(x + size, y, ink);
        vertex(x, y - size, ink);
    }
    else if (cloth)
    {
        const int stitches = longTrim && !lightweight ? 9 : 3;
        for (int i = 0; i < stitches; ++i)
        {
            const F32 x = margin + span * (F32(i) + .5f) / F32(stitches);
            const F32 glow = .22f + .68f * wave(phase - .075f * F32(i));
            const auto thread = d.accent % (alpha * glow);
            band(x - 1.6f, x + 1.6f, edge * .7f, .6f, thread, thread);
        }
    }
    else if (d.motion == Motion::Embers)
    {
        for (int i = 0; i < (longTrim && !lightweight ? 4 : 2); ++i)
        {
            const F32 p = std::fmod(phase + .29f * F32(i), 1.f);
            const F32 x = margin + span * F32(i + 1) / 5.f;
            const auto color = d.accent % (alpha * wave(p));
            band(x - 1.5f, x + 1.5f, edge + p * 2.f, .9f, color, color);
        }
    }
    else
    {
        const F32 drift = d.motion == Motion::Ripple ? std::sin(phase * 6.2831853f) * 1.5f : 0.f;
        sweep(wave(phase), edge + drift, d.accent);
        if (!lightweight) sweep(1.f - wave(phase + .12f), depth - edge, alternate);
        if (longTrim && !lightweight && length >= 70.f)
            for (int i = 0; i < 5; ++i)
            {
                const F32 x = margin + span * F32(i + 1) / 6.f;
                const auto color = d.accent % (alpha * .72f * wave(phase - .11f * F32(i)));
                band(x - 2.f, x + 2.f, edge + 2.f, .85f, color, color);
            }
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

bool wallpaper(const LLRect& box, F32 alpha, F32 scrim, bool animate)
{
    const auto& image = visibleArtwork().images[size_t(Art::Wallpaper)];
    const auto* design = active();
    if (!design || !image || box.isEmpty()) return false;
    const F32 width = F32(box.getWidth());
    const F32 height = F32(box.getHeight());
    const F32 aspect = visibleArtwork().wallpaperAspect;
    if (aspect <= 0.f) return false;
    const S32 w = ll_round(llmax(width, height * aspect));
    const S32 h = ll_round(llmax(height, width / aspect));
    const LLLocalClipRect clip(box);
    const S32 x = box.getCenterX() - w / 2, y = box.getCenterY() - h / 2;
    const LLRect scene(x, y + h, x + w, y);
    if (!draw(Art::Wallpaper, scene, alpha)) return false;
    static LLCachedControl<bool> lowPower(gSavedSettings, "AurexaLoginLowPower", false);
    const F32 phase = lowPower || !animate ? -1.f : motionPhase();
    const auto& atlas = visibleArtwork().chrome;
    if (phase >= 0.f && atlas && atlas->hasGLTexture())
    {
        drawReflections(atlas.get(), chromeAtlasSize, wallpaperLights, alpha * .92f,
                        F32(design->period) * 1.18f, 0.f,
            [&](LLTexture* texture, const LLRectf& uv, F32 strength)
            {
                gl_draw_scaled_image(x, y, w, h, texture, LLColor4::white % strength, uv);
            });
    }
    if (scrim > 0.f) gl_rect_2d(box, design->surface % (alpha * scrim));
    if (const auto& train = visibleArtwork().images[size_t(Art::SceneTrain)])
        trainScene(train, scene, phase, alpha, scrim);
    else drawMotion(Art::Wallpaper, box, phase, alpha);
    return true;
}
}
