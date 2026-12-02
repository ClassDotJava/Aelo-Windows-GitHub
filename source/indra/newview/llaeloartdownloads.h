/** Shop art downloaded when first shown. SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AELO_ART_DOWNLOADS_H
#define LL_AELO_ART_DOWNLOADS_H
#include <string>

// The full-size shop frames, cards and nametag scenes aren't in the installer
// (see tools/publish_shop_art.py). The first time one is needed it downloads in
// the background, is checked against app_settings/aurexa_shop_art_downloads.json and
// kept in the cache folder. Callers show the bundled preview meanwhile.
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
}
#endif
