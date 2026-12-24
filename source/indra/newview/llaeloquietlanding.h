/** Uploads that a page already shows by itself: no notice for each file, no inventory window.
 * LGPL-2.1-only. */
#pragma once
#include "lluuid.h"
#include <functional>
#include <set>
#include <string>

// Everything here is used on the main thread only.
namespace AeloQuietLanding
{
struct Mesh
{
    LLUUID item, asset, folder;
    std::string name;
    S32 price = 0;
};
struct Trouble
{
    std::string name, message;
    bool answered = false; // the region itself said no, so nothing was paid
};

// Both return true when the page that sent this mesh shows it itself.
inline std::function<bool(const Mesh&)> landed;
inline std::function<bool(const Trouble&)> trouble;

// Pictures whose own row says how it went, by asset id.
inline std::set<LLUUID> pictures;
inline bool quiet(const LLUUID& asset) { return pictures.count(asset) > 0; }
}
