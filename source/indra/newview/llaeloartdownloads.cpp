/** Shop art downloaded when first shown. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaeloartdownloads.h"
#include "llcorehttputil.h"
#include "llcoros.h"
#include "lldir.h"
#include "llfile.h"
#include "llframetimer.h"
#include "llsecapi.h"
#include "llsdjson.h"
#include "llsdutil.h"
#include <openssl/evp.h>
#include <boost/json.hpp>
#include <fstream>
#include <map>
#include <set>
#include <sstream>

namespace AeloArtDownloads
{
namespace
{
struct Entry { std::string asset, sha256, base; S64 size = 0; };
struct Attempt { S32 failures = 0; F64 retryAt = 0.; };
struct Awaited { std::string relative; F64 nextLook = 0.; };

std::map<std::string, Entry> entries;
bool loaded = false;
std::set<std::string> downloading;  // relative paths on the way
std::map<std::string, Attempt> attempts;
std::map<std::string, std::string> ready;  // relative path -> file known to be good
std::map<std::string, Awaited> awaited;  // file a texture points at -> the picture it waits for
constexpr size_t MAX_AT_ONCE = 3;

void load()
{
    if (loaded) return;
    loaded = true;
    const std::string path = gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS, "aurexa_shop_art_downloads.json");
    llifstream input(path, std::ios::binary);
    if (!input) return;
    std::stringstream text;
    text << input.rdbuf();
    boost::system::error_code error;
    const auto json = boost::json::parse(text.str(), error);
    if (error) { LL_WARNS("AeloArt") << "Shop art list is unreadable: " << path << LL_ENDL; return; }
    const LLSD manifest = LlsdFromJson(json);
    const std::string base = manifest["base"].asString();
    for (const auto& [relative, value] : llsd::inMap(manifest["files"]))
    {
        // One release holds a thousand files, so newer pictures name their own.
        Entry entry{value["asset"].asString(), value["sha256"].asString(),
                    value.has("base") ? value["base"].asString() : base, S64(value["size"].asInteger())};
        // Only ever download from the releases this build was made with.
        const bool safe = entry.base.rfind("https://github.com/", 0) == 0 && entry.asset.find_first_of("/\\") == std::string::npos && entry.asset.find("..") == std::string::npos;
        if (safe && entry.sha256.size() == 64 && entry.size > 0 && entry.size <= 16 * 1024 * 1024)
            entries.emplace(relative, std::move(entry));
    }
}

std::string sha256(const std::vector<U8>& data)
{
    unsigned char digest[EVP_MAX_MD_SIZE];
    unsigned int length = 0;
    if (!EVP_Digest(data.data(), data.size(), digest, &length, EVP_sha256(), nullptr)) return {};
    static const char* hex = "0123456789abcdef";
    std::string out;
    for (unsigned int i = 0; i < length; ++i) { out += hex[digest[i] >> 4]; out += hex[digest[i] & 15]; }
    return out;
}

std::string folder() { return gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo_shop_art"); }
// The asset name carries the fingerprint, so a changed picture never reuses an old copy.
std::string cached(const Entry& entry) { return gDirUtilp->getExpandedFilename(LL_PATH_CACHE, "aelo_shop_art", entry.asset); }

void failed(const std::string& relative)
{
    auto& attempt = attempts[relative];
    attempt.failures = llmin(attempt.failures + 1, 8);
    // 4 s, 8 s, 16 s ... up to about 8 minutes; the preview stays meanwhile.
    attempt.retryAt = LLFrameTimer::getTotalSeconds() + F64(2 << attempt.failures);
}

void fetch(const std::string& relative, const Entry& entry)
{
    downloading.insert(relative);
    const std::string url = entry.base + entry.asset, target = cached(entry);
    LLCoros::instance().launch("AeloShopArt", [relative, entry, url, target]
    {
        LLCoreHttpUtil::HttpCoroutineAdapter::ptr_t adapter(
            new LLCoreHttpUtil::HttpCoroutineAdapter("AeloShopArt", LLCore::HttpRequest::DEFAULT_POLICY_ID));
        LLCore::HttpRequest::ptr_t request(new LLCore::HttpRequest);
        LLCore::HttpOptions::ptr_t options(new LLCore::HttpOptions);
        options->setFollowRedirects(true);  // GitHub hands release files to its download host
        options->setTransferTimeout(300);
        const LLSD result = adapter->getRawAndSuspend(request, url, options);
        downloading.erase(relative);
        const auto status = LLCoreHttpUtil::HttpCoroutineAdapter::getStatusFromLLSD(
            result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS]);
        const auto& raw = result[LLCoreHttpUtil::HttpCoroutineAdapter::HTTP_RESULTS_RAW].asBinary();
        if (!status || S64(raw.size()) != entry.size || sha256(raw) != entry.sha256)
        {
            LL_WARNS("AeloArt") << "Shop art download failed or didn't match: " << relative << LL_ENDL;
            failed(relative);
            return;
        }
        LLFile::mkdir(folder());
        // Write beside it and rename, so a half-written file is never used.
        const std::string temporary = target + ".part";
        {
            llofstream out(temporary, std::ios::binary | std::ios::trunc);
            out.write(reinterpret_cast<const char*>(raw.data()), std::streamsize(raw.size()));
            if (!out) { LLFile::remove(temporary); failed(relative); return; }
        }
        LLFile::remove(target);
        if (LLFile::rename(temporary, target) != 0) { LLFile::remove(temporary); failed(relative); return; }
        attempts.erase(relative);
        ready[relative] = target;
    });
}
}

std::string find(const std::string& relative)
{
    if (const auto known = ready.find(relative); known != ready.end()) return known->second;
    // An install that still has the picture (older installers, developer builds) uses it.
    const std::string installed = gDirUtilp->getExpandedFilename(LL_PATH_SKINS, "default", "textures", relative);
    if (LLFile::isfile(installed)) return ready[relative] = installed;
    load();
    const auto entry = entries.find(relative);
    if (entry == entries.end()) return {};
    const std::string copy = cached(entry->second);
    llstat stat;
    if (LLFile::stat(copy, &stat) == 0 && S64(stat.st_size) == entry->second.size) return ready[relative] = copy;
    // The window loads its pictures before startup makes the certificate store, and
    // a secure download without one closed the viewer at its logo. Ask again later.
    if (gSecAPIHandler.isNull()) return {};
    if (downloading.count(relative) || downloading.size() >= MAX_AT_ONCE) return {};
    if (const auto attempt = attempts.find(relative);
        attempt != attempts.end() && LLFrameTimer::getTotalSeconds() < attempt->second.retryAt) return {};
    fetch(relative, entry->second);
    return {};
}

void discard(const std::string& relative)
{
    const auto known = ready.find(relative);
    if (known == ready.end()) return;
    // Never touch the installed copy; only the one this viewer downloaded.
    if (known->second.rfind(folder(), 0) == 0) LLFile::remove(known->second);
    ready.erase(known);
}

bool have(const std::vector<std::string>& relatives, int* waiting, bool* stuck)
{
    load();
    int missing = 0;
    bool failing = false;
    for (const auto& relative : relatives)
    {
        if (!find(relative).empty() || !entries.count(relative)) continue;
        ++missing;
        const auto attempt = attempts.find(relative);
        if (attempt != attempts.end() && attempt->second.failures >= 2) failing = true;
    }
    if (waiting) *waiting = missing;
    if (stuck) *stuck = failing;
    return missing == 0;
}

// The list never changes once read, and nothing here touches the download
// state, so this is safe on a worker thread after the main thread read the list.
std::string local(const std::string& relative)
{
    const std::string installed = gDirUtilp->getExpandedFilename(LL_PATH_SKINS, "default", "textures", relative);
    if (LLFile::isfile(installed)) return installed;
    const auto entry = entries.find(relative);
    if (entry == entries.end()) return {};
    const std::string copy = cached(entry->second);
    llstat stat;
    return LLFile::stat(copy, &stat) == 0 && S64(stat.st_size) == entry->second.size ? copy : std::string();
}

bool listed(const std::string& relative) { return entries.count(relative) != 0; }

std::string destination(const std::string& relative)
{
    load();
    const auto entry = entries.find(relative);
    if (entry == entries.end()) return {};
    const std::string copy = cached(entry->second);
    llstat stat;
    if (LLFile::stat(copy, &stat) != 0 || S64(stat.st_size) != entry->second.size)
    {
        ready.erase(relative);  // the cache may have been cleared since
        awaited.try_emplace(copy, Awaited{relative});
    }
    return copy;
}

bool awaiting(const std::string& url)
{
    if (awaited.empty() || !downloaded(url) || url.compare(0, 7, "file://") != 0) return false;
    const auto found = awaited.find(url.substr(7));
    if (found == awaited.end()) return false;
    // Looking checks the disk, so not on every frame.
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (now < found->second.nextLook) return true;
    found->second.nextLook = now + .25;
    if (find(found->second.relative).empty()) return true;
    awaited.erase(found);
    return false;
}

bool signatureHere(const std::string& theme, bool* stuck)
{
    static std::string asked;
    static bool here = false, failing = false;
    static F64 nextLook = 0.;
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (asked != theme) { asked = theme; here = failing = false; nextLook = 0.; }
    if (!here && now >= nextLook)
    {
        nextLook = now + .25;
        load();
        std::vector<std::string> pictures;
        const std::string stem = "aurexa/signature/" + theme;
        for (auto entry = entries.lower_bound(stem); entry != entries.end() && entry->first.rfind(stem, 0) == 0; ++entry)
        {
            // "void.png" and "void-space.png", but not the shop's moving cover.
            const char next = entry->first.size() > stem.size() ? entry->first[stem.size()] : ' ';
            if ((next == '.' || next == '-') && entry->first.find("-gallery-motion.") == std::string::npos)
                pictures.push_back(entry->first);
        }
        here = have(pictures, nullptr, &failing);
    }
    if (stuck) *stuck = failing;
    return here;
}

bool readDownloaded(const std::filesystem::path& file, std::string& picture)
{
    if (file.extension() != ".aeloart") return false;
    std::ifstream input(file, std::ios::binary | std::ios::ate);
    const std::streamoff count = input ? std::streamoff(input.tellg()) : 0;
    if (count <= 16 || count > 16 * 1024 * 1024) return false;
    picture.resize(size_t(count));
    input.seekg(0);
    if (!input.read(picture.data(), std::streamsize(count)) || picture.compare(0, 8, "AELOART1") != 0) return false;
    unseal(picture);
    return true;
}
}
