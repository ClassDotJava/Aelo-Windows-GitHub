/** Local, data-only Orbit HUD packs. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaurexacomponents.h"
#include "llrpcompassstyle.h"
#include "lluiimage.h"
#include "llaeloframepolicy.h"
#include "llaelooriginmotion.h"

#include <string>
#include <string_view>
#include <vector>

namespace AeloHudPack
{
// Archived pack support is retained for recovery, not offered as a release
// workflow. Theme artwork now ships with the viewer, including paid themes.
inline constexpr bool onlinePacksEnabled() { return false; }
enum class Art { Dock, Button, Hover, Selected, Compass, Drawer, Status, Window, Wallpaper, MotionArt, SceneTrain, Chat, Count };
enum class Motion { None, Glint, Embers, Ripple };
struct Listing { std::string id, name; };
struct ShopListing
{
    std::string id, name;
    std::string version;
    int price = 0;
    bool owned = false;
    bool needsUpdate = false;
    bool artWarning = false;
};
struct Design
{
    RPCompassStyle::Design compass = RPCompassStyle::designs.front();
    LLColor4 surface, raised, edge, text, accent;
    AurexaProfileDraw::Shape button = AurexaProfileDraw::Shape::Round;
    AurexaProfileDraw::Shape dock = AurexaProfileDraw::Shape::Round;
    // -1, 0, 1 align to the safe area's left, center, or right.
    int align = 0, compassAlign = 0, gap = 4, arc = 0, split = 0, inset = 8, radius = 9;
    Motion motion = Motion::None;
    AeloOriginMotion::Settings windowMotion;
    int period = 5;
    int chatInset = 10;
    std::array<AeloFramePolicy::Frame, size_t(Art::Count)> frames;
};

std::string folder();
void scan();
bool loading();
unsigned catalogRevision();
const std::vector<Listing>& catalog();
const std::vector<ShopListing>& shopCatalog();
unsigned shopRevision();
void refreshShop();
void download(const std::string& id);
bool preview(const std::string& selection);
void showPreview();
void endPreview();
bool previewActive();
bool applyPreview();
const std::string& previewStatus();
void updateShop();
bool downloading();
bool canRemove();
bool downloaded(const std::string& id);
std::string previewURL(const std::string& id);
LLUIImagePtr thumbnail(const std::string& url);
const std::string& selection();
const std::string& appliedSelection();
std::string activeName();
std::string status();
void select(const std::string& id);
unsigned revision();
unsigned artworkRevision();
const Design* active();
std::string_view activeId();
const char* posterImage(std::string_view selection);
bool remoteCollection(std::string_view id);
bool wallpaper(const LLRect& box, F32 alpha = 1.f, F32 scrim = 0.f, bool animate = true);
void loginArtwork(std::string_view selection, const LLRect& box, F32 alpha = 1.f);
bool draw(Art role, const LLRect& box, F32 alpha = 1.f, bool vertical = false);
bool hasChromeArtwork();
bool drawChrome(Art role, const LLRect& box, F32 alpha = 1.f, bool vertical = false);
bool drawChat(const LLRect& box, F32 alpha, bool topCap, bool bottomCap);
constexpr int maxChatInset = 36;
int chatInset();
bool reduceDockMotion();
F32 motionPhase();
void drawMotion(Art role, const LLRect& box, F32 phase, F32 alpha = 1.f,
    bool vertical = false, bool lightweight = false);
}
