/** Aelo profile badges and activity UI. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llfloater.h"
#include "lluiimage.h"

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
    F32 spotifyProgress = -1.f;
    explicit operator bool() const { return !title.empty(); }
};
ActivityCard profileActivity(const LLUUID& subject);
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
    explicit operator bool() const { return mark!=BadgeMark::None; }
    S32 space() const { return *this ? pixels+BADGE_GAP : 0; }
};
BadgeAppearance primaryBadge(const LLSD& badges, BadgePlacement placement);
BadgeAppearance primaryBadge(const LLUUID& avatar, BadgePlacement placement);
LLUIImagePtr badgeImage(BadgeMark mark);
void drawNameBadge(BadgeAppearance badge, const LLRect& nameRect, S32 textWidth, F32 alpha);
LLColor4 badgeInk(const LLSD& badge, const LLColor4& text);
}

class LLFloaterRPSocial final : public LLFloater
{
public:
    explicit LLFloaterRPSocial(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override;
    void onOpen(const LLSD& key) override;
    void draw() override;
    bool previewActivity(const LLUUID& subject, RPSocial::ActivityCard& card);

private:
    void request(const std::string& action, LLSD body = LLSD::emptyMap(), bool quiet = false);
    void publish(bool shared = true);
    LLSD statusFields();
    LLSD layoutFields();
    void render(bool editFields);
    void setContactActions();
    void status(const std::string& message);
    void spotifySettings(const std::string& action, LLSD body = LLSD::emptyMap());
    void spotifyAccess(const LLUUID& peer, bool allowed);

    LLUUID mSubject, mAccount;
    LLSD mData;
    U64 mRequest = 0;
    F64 mNextRead = 0., mActivityUntil = 0.;
    bool mBusy = false, mLinked = false;
    bool mLocalLoaded = false;
    U64 mStatusNotice = 0;
    U64 mSpotifyRequest = 0;
    bool mSpotifyBusy = false, mSpotifySharing = false;
};
