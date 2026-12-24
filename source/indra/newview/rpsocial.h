/** Aelo profile badges and activity. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llfloater.h"
#include "lluiimage.h"
#include <array>

// True while this resident's own Aelo viewer has been heard from (llaurexashop.cpp).
namespace AurexaShop { bool present(const LLUUID& avatar); }

namespace RPSocial
{
void update();
void watchActivity(bool active, bool host = false);
void requestWatch(const LLUUID& host);
LLUIImagePtr spotifyArtwork(const std::string& url);
struct ActivityCard
{
    std::string position, category, title, subtitle, icon, elapsed, background, source;
    bool setup = false;
    bool watchRequest = false;
    bool watchJoin = false;
    std::string spotifyTrack, spotifyCover;
    F32 spotifyProgress = -1.f; // 0 to 1 through the song; below 0 when its length is not known
    std::string musicFind;      // the song in words, to look it up where its track is not known
    explicit operator bool() const { return !title.empty(); }
};
ActivityCard profileActivity(const LLUUID& subject);
// Opens a card's song: the track itself where it is known, else a search for it.
void openMusic(const ActivityCard& card);
// What you share, as the Activity window shows it. One switch turns it on.
// Friends are your Second Life friends who use Aelo: they pair up by
// themselves. Nothing is sent while the switch is off.
struct Sharing
{
    bool loaded = false, linked = false;
    bool on = false, everyone = false;
    bool closeOnly = false;     // an older choice, "close friends": kept until another is picked
    bool status = true, viewer = true, music = false, watch = true, hideRoom = false;
    bool others = true;         // show what friends share on their profiles
    std::string presence = "available", line, detail, game;
    S32 clears = 0;
    std::string cardPosition = "above", cardLook = "plain";
};
Sharing sharing();
bool setSharing(const Sharing& wanted);
std::string sharingNote();      // how saving goes, in one line
bool musicWaitsForService();    // friends see your song once the Aelo service has its new music entry
void forgetSharing();           // stop, and delete what the service keeps about your activity
// Your status line ("What you are doing"). Setting it keeps every other
// choice. False while your activity is still loading.
std::string manualStatus();
bool setManualStatus(const std::string& text);
bool watchInPeople(const LLUUID& subject);
enum class BadgeMark
{
    None, Check, Star, Diamond, Heart,
    GlossBlue, PianoBlack, BrushedSilver, LiquidGold, GraphiteChrome,
    PearlOpal, IceBlueCheck, SapphireCut, DiamondCut, MatteBlack,
    CobaltGlass, PinkCrown, MercuryBlue, PrismGlass, MidnightOrbit,
    GlacierCrystal, PinkPlush, LimeSpark, QuiltedNoir, PinkPave, VioletJelly, StellarChrome
};
inline constexpr S32 BADGE_GAP = 4;
enum class BadgePlacement { Profile, Nametag, Chat, Friends };
struct BadgeAppearance
{
    BadgeMark mark = BadgeMark::None;
    S32 pixels = 0;
    S32 entry = 0;              // where it stands in the list the service sent
    explicit operator bool() const { return mark!=BadgeMark::None; }
};
// All the badges of one resident, as they follow the name: verified ones first,
// then the others, and the newest of each in front.
struct BadgeRow
{
    std::array<BadgeAppearance, 12> badges; // as many as the service sends
    S32 count = 0;              // the ones that have a place here
    S32 more = 0;               // the ones that do not: they show as "+3"
    S32 gap = BADGE_GAP;        // from one to the next; BADGE_GAP always follows the name
    explicit operator bool() const { return count > 0; }
    S32 space() const;          // how far they reach after the name
    S32 width() const { return *this ? space() - BADGE_GAP : 0; } // on a row of their own
    S32 tallest() const;
    LLRect box(S32 i, S32 x, S32 y) const; // the i-th, after a name that ends at x; y is the middle
    void limit(S32 pixels);
    // Makes them small enough for this much room, but no smaller than least. If
    // that is still too much, the last ones are only counted. One badge on its
    // own keeps its size. Says whether every badge still has its place.
    bool fit(S32 room, S32 least = 12);
    // The same after a name, which keeps at least three fifths of the row.
    bool beside(S32 width, S32 name, S32 least = 12) { return fit(width - llmin(name, width * 3 / 5), least); }
};
BadgeRow nameBadges(const LLSD& badges, BadgePlacement placement);
BadgeRow nameBadges(const LLUUID& avatar, BadgePlacement placement);
// The first of them, where there is only place for one.
BadgeAppearance primaryBadge(const LLUUID& avatar, BadgePlacement placement);
LLUIImagePtr badgeImage(BadgeMark mark);
void drawBadges(const BadgeRow& row, S32 x, S32 y, F32 alpha); // x and y as in BadgeRow::box
LLColor4 badgeInk(const LLSD& badge, const LLColor4& text);
}

// Activity: one page. What friends see you doing, and who sees it.
class LLFloaterRPSocial final : public LLFloater
{
public:
    explicit LLFloaterRPSocial(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;

private:
    void change(const std::function<void(RPSocial::Sharing&)>& edit);
    void saveWords();
    void drawCard(const LLRect& box);

    bool mWords = false;        // the two fields have been filled in once
    std::string mLine, mDetail; // what they were last filled in with
    S32 mClear = -1;            // the "clear after" choice picked while the window is open
    F64 mAskUntil = 0.;         // Delete asks once; a second click within this time does it
};
