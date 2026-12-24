/** Aelo Moments: what the phone knows of stories, quotes and places. SPDX-License-Identifier: LGPL-2.1-only
 *
 * The Aelo server keeps them (Decoration-Shop/moments.py) and decides who sees
 * what. This side asks, remembers the answers while the viewer runs, takes the
 * pictures and does the teleports. The pages are in llaelophonemoments.inc.
 */
#pragma once
#include "lluuid.h"
#include <functional>
#include <string>
#include <vector>

class LLTexture;

namespace AeloMoments
{
enum class Kind { Story, Quote, Place, Landmark };
enum class Audience { Friends, Close, Everyone };
enum class Share { Ask, Friends, Never };       // when your place goes along
enum class Stay { Hour, Leave, Day };           // how long "Where I am" shows
enum class Tab { Friends, Popular, Saved };
enum class Shape { Tall, Wide, Square };        // of a picture you take
constexpr S32 Photo = 5;                        // the background that is a picture; 0 to 4 are painted

struct Place
{
    std::string region, parcel;
    S32 x = 0, y = 0, z = 0, gx = 0, gy = 0, people = 0;
    bool teleport = false, save = false, saved = false;   // you may go there, may save it, have saved it
    bool empty() const { return region.empty(); }
    const std::string& name() const { return parcel.empty() ? region : parcel; }
};
struct Moment
{
    std::string id, words;
    LLUUID owner;
    Kind kind = Kind::Quote;
    Audience audience = Audience::Friends;
    Place place;
    S32 back = 0, face = 0, created = 0, expires = 0, likes = 0, replies = 0;
    bool picture = false, liked = false, seen = false, mine = false, held = false;
    bool messages = true;                       // a reply to this story goes to its owner as a message
};
struct Ring
{
    LLUUID owner;
    std::vector<Moment> moments;                // oldest first
    bool fresh() const
    {
        for (const auto& one : moments)
            if (!one.seen) return true;
        return false;
    }
};
struct Reply
{
    std::string id, words;
    LLUUID avatar;
    S32 at = 0;
    bool mine = false;
};
struct Event
{
    enum class What { Like, Reply, Seen } what = What::Like;
    std::string moment, words;
    LLUUID avatar;
    S32 at = 0;
};
struct Person
{
    LLUUID avatar;
    std::string about;
    std::vector<Moment> moments;
    S32 places = 0, friends = 0;
    bool known = false;
};
struct Me
{
    bool joined = false, save = true, messages = true, seen = false;
    Audience audience = Audience::Friends;
    Share place = Share::Ask;
    std::string about;
};
struct Friend
{
    LLUUID avatar;
    bool close = false;
};
struct Draft
{
    Kind kind = Kind::Quote;
    Audience audience = Audience::Friends;
    Stay stay = Stay::Leave;
    std::string words;
    Place place;
    S32 back = 1, face = 0;
    bool teleport = true, savable = true;
};
struct Landmark
{
    LLUUID item;
    std::string name, find;                     // find is the name in small letters
};
// Everything the pages show. Lists keep their last answer while a new one is on its way.
struct Store
{
    Me me;
    bool known = false;                         // the server has answered
    std::string trouble;                        // why it has not, for people
    std::vector<Ring> rings;
    std::vector<Moment> posts, everyone;
    S32 unread = 0;
    std::vector<Moment> places[3];
    bool placesKnown[3] = {};
    std::vector<Event> events;
    bool eventsKnown = false;
    Person you, other;
    std::string repliesFor;
    std::vector<Reply> replies;
    bool repliesKnown = false;
    std::vector<Friend> friends;
    bool friendsKnown = false;
};
using Done = std::function<void(const std::string& trouble)>;   // empty when it worked

const Store& store();
const Moment* find(const std::string& id);
bool signedIn();
// Each frame of an open phone: keeps the feed fresh, more often while Moments shows.
void watch(F64 now, bool showing);
void refresh();
void join(Done done);

void places(Tab tab);
void activity();
void person(const LLUUID& avatar);
void replies(const std::string& id);
void friends();

void like(const Moment& moment);
void seen(const Moment& moment);
void save(const Moment& moment);
void remove(const std::string& id, Done done);
void report(const std::string& id, const char* reason, Done done);
void reply(const Moment& moment, const std::string& words, Done done);
void unreply(const std::string& id);
void closeFriend(const LLUUID& avatar, bool on);

void choose(Audience audience);
void choose(Share share);
void choose(const char* key, bool on);          // "save", "messages" or "seen"
void about(const std::string& words);
void erase(Done done);

bool posting();
void post(const Draft& draft, Done done);       // with the picture just taken, if there is one

// A moment's picture, or a map of a place: null until it is here.
LLTexture* picture(const std::string& id, F32& shape);
LLTexture* map(const Place& place);
// A picture of what you see, without windows or HUDs. It leaves the viewer only when you post it.
void shoot(Shape shape, Done done);
LLTexture* shot(F32& shape);
void dropShot();

// Where you are, or nothing while that is hidden or you are between places.
Place here();
void go(const Place& place, Done done);
std::vector<Landmark> landmarks();
void open(const LLUUID& item, std::function<void(const Place& place, const std::string& trouble)> done);

// With the shop's presence heartbeat: ends "until I leave" once you have left.
void beat();
}
