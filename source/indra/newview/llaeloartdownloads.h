/** Shop art downloaded when first shown. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AELO_ART_DOWNLOADS_H
#define LL_AELO_ART_DOWNLOADS_H
#include <filesystem>
#include <string>
#include <string_view>
#include <vector>

// Full-size shop art, stickers and theme art aren't in the installer (see
// tools/publish_shop_art.py). The first time a picture is needed it downloads
// in the background, is checked against
// app_settings/aurexa_shop_art_downloads.json and kept in the cache folder.
// Callers show a bundled preview, or the theme's plain look, meanwhile.
namespace AeloArtDownloads
{
// A readable file for a skin texture path such as
// "aurexa/decoration-art-v2/moonveil_frame.png": the installed copy if there is
// one, else the downloaded copy. Empty while it's still on the way (the
// download is started, or retried after a pause if the last attempt failed).
std::string find(const std::string& relative);

// The picture at this path turned out to be unreadable: drop the downloaded
// copy so the next find() fetches it again.
void discard(const std::string& relative);

// True when all of these pictures are on disk. The ones that aren't start
// downloading, a few at a time, so ask again shortly. `waiting` gets how many
// are still on the way and `stuck` whether one keeps failing (no connection,
// say). A picture that is neither installed nor on the list isn't waited for.
bool have(const std::vector<std::string>& relatives, int* waiting = nullptr, bool* stuck = nullptr);

// Where the picture is right now: the installed copy, else the downloaded
// copy, else empty. It starts nothing and reads only the list and the disk, so
// a worker thread may call it once the main thread has called find() or have().
std::string local(const std::string& relative);

// Is this one of the pictures that downloads? Same thread rule as local().
bool listed(const std::string& relative);

// Interface pictures (texture names, HUD sheets, stickers) go through the
// viewer's own texture list, which wants a file at once. This is the file the
// downloaded copy has, or will have once it's here. Empty for a picture that
// isn't on the list. Main thread only. Starts nothing.
std::string destination(const std::string& relative);

// Is the picture behind this texture address still on its way? Asking starts
// the download, or tries again. Costs nothing while no picture is awaited.
// Main thread only.
bool awaiting(const std::string& url);

// True once every picture of this Signature theme is on disk; until then its
// HUD leaves the ordinary dock up. Asking downloads them. `stuck` gets whether
// one keeps failing. Main thread only.
bool signatureHere(const std::string& theme, bool* stuck = nullptr);

// Downloaded copies end like this, whatever kind of picture is inside.
inline bool downloaded(std::string_view file) { return file.ends_with(".aeloart"); }

// Reads a downloaded copy and puts the picture back. Safe on any thread.
bool readDownloaded(const std::filesystem::path& file, std::string& picture);

// Downloaded pictures are scrambled, online and in the cache folder, so they
// don't open as ordinary PNGs. tools/publish_shop_art.py writes them: 8 bytes
// of mark, 8 of seed, then the picture mixed with a stream made from the seed.
// This puts the picture back after its file is read. Installed pictures carry
// no mark and are left as they are. Safe on any thread.
inline void unseal(std::string& bytes)
{
    constexpr size_t HEADER = 16;
    if (bytes.size() <= HEADER || bytes.compare(0, 8, "AELOART1") != 0) return;
    unsigned long long state = 0x5A17C3E94B8D26F1ULL;
    for (size_t i = 0; i < 8; ++i) state ^= (unsigned long long)(unsigned char)bytes[8 + i] << (8 * i);
    const size_t size = bytes.size() - HEADER;
    for (size_t at = 0; at < size; at += 8)
    {
        state += 0x9E3779B97F4A7C15ULL;
        unsigned long long mix = state;
        mix = (mix ^ (mix >> 30)) * 0xBF58476D1CE4E5B9ULL;
        mix = (mix ^ (mix >> 27)) * 0x94D049BB133111EBULL;
        mix ^= mix >> 31;
        for (size_t i = 0; i < 8 && at + i < size; ++i)
            bytes[at + i] = char((unsigned char)bytes[HEADER + at + i] ^ (unsigned char)(mix >> (8 * i)));
    }
    bytes.resize(size);
}
}
#endif
