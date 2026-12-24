/** Activity status: its rules, with no viewer in them, so they are tested as
 * they run. What counts as music, when a song is sent, who may see a status
 * and how two friends who both use Aelo find each other.
 * SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <array>
#include <string>
#include <string_view>

namespace AeloActivity
{
// What is playing in a music app on this computer.
struct Song
{
    std::string title, artist, album;
    std::string app;    // the name people know it by: "Spotify"
    std::string link;   // which track it is, where the app says (Spotify on a Mac)
    std::string cover;  // and where its cover is
    bool playing = false;
    long long position = 0, length = 0; // milliseconds; 0 when the app does not say
    explicit operator bool() const { return playing && !title.empty(); }
};
inline bool sameSong(const Song& a, const Song& b)
{
    return a.title == b.title && a.artist == b.artist && a.app == b.app;
}

inline std::string lowered(std::string_view text)
{
    std::string result(text);
    for (auto& c : result)
        if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return result;
}

// Only music apps are read, and they are named here. A browser, a video
// player or a game is never one of them, so nothing watched on the web and no
// window title is ever read. First in the list wins when two are playing.
struct MusicApp { std::string_view key, name; };
inline constexpr std::array<MusicApp, 19> kMusicApps{{
    {"spotify", "Spotify"},
    {"applemusic", "Apple Music"}, {"apple music", "Apple Music"}, {"itunes", "iTunes"},
    {"tidal", "TIDAL"}, {"deezer", "Deezer"}, {"qobuz", "Qobuz"},
    {"amazonmusic", "Amazon Music"}, {"amazon music", "Amazon Music"},
    {"youtubemusic", "YouTube Music"}, {"youtube-music", "YouTube Music"}, {"youtube music", "YouTube Music"},
    {"ytmdesktop", "YouTube Music"},
    {"foobar2000", "foobar2000"}, {"musicbee", "MusicBee"}, {"aimp", "AIMP"}, {"winamp", "Winamp"},
    {"mediamonkey", "MediaMonkey"}, {"zunemusic", "Media Player"},
}};
// Its place in the list, or -1 for anything that is not a music app. A session
// that says it is showing video is never music, whatever app it is.
inline int musicRank(std::string_view appId, bool video = false)
{
    if (video) return -1;
    const std::string id = lowered(appId);
    for (size_t i = 0; i < kMusicApps.size(); ++i)
        if (id.find(kMusicApps[i].key) != std::string::npos) return int(i);
    return -1;
}
inline std::string_view musicName(int rank)
{
    return rank >= 0 && size_t(rank) < kMusicApps.size() ? kMusicApps[size_t(rank)].name : std::string_view();
}
// Of two sessions the one that is playing is shown, then the one named first.
inline bool betterSession(bool playing, int rank, bool bestPlaying, int bestRank)
{
    if (rank < 0) return false;
    if (bestRank < 0) return true;
    return playing != bestPlaying ? playing : rank < bestRank;
}

// Text from another program: no control characters, and never longer than a
// card can show. Cuts between characters, not inside one.
// Characters that draw nothing. The service takes plain text only, and a song's
// title comes from another program.
inline bool unseen(unsigned long letter)
{
    return (letter >= 0x7f && letter <= 0x9f) || letter == 0xad || letter == 0x61c || letter == 0x180e ||
        (letter >= 0x200b && letter <= 0x200f) || (letter >= 0x2028 && letter <= 0x202e) ||
        (letter >= 0x2060 && letter <= 0x206f) || letter == 0xfeff || (letter >= 0xfff9 && letter <= 0xfffb) ||
        (letter >= 0xd800 && letter <= 0xdfff) || (letter >= 0xe0000 && letter <= 0xe007f);
}
inline std::string tidy(std::string_view text, size_t most = 160)
{
    std::string result;
    result.reserve(text.size());
    size_t letters = 0;
    for (size_t i = 0; i < text.size();)
    {
        const auto lead = static_cast<unsigned char>(text[i]);
        const size_t wide = lead < 0x80 ? 1 : lead >> 5 == 0x6 ? 2 : lead >> 4 == 0xe ? 3 : lead >> 3 == 0x1e ? 4 : 0;
        if (!wide || i + wide > text.size()) { ++i; continue; } // not a character at all
        bool whole = true;
        unsigned long letter = wide == 1 ? lead : lead & (0xffu >> (wide + 1));
        for (size_t k = 1; k < wide; ++k)
        {
            const auto next = static_cast<unsigned char>(text[i + k]);
            whole = whole && (next & 0xc0) == 0x80;
            letter = (letter << 6) | (next & 0x3f);
        }
        if (!whole) { ++i; continue; }
        if (letter < 32)
        {
            if (!result.empty() && result.back() != ' ' && letters < most)
            {
                result += ' ';
                ++letters;
            }
        }
        else if (!unseen(letter))
        {
            if (letters == most) break;
            result.append(text.substr(i, wide));
            ++letters;
        }
        i += wide;
    }
    while (!result.empty() && result.back() == ' ') result.pop_back();
    size_t first = 0;
    while (first < result.size() && result[first] == ' ') ++first;
    return result.substr(first);
}

// How far a song is, between two readings of the app.
inline long long positionNow(const Song& song, double secondsSinceRead)
{
    if (song.length <= 0) return 0;
    const long long now = song.position + (song.playing && secondsSinceRead > 0. ? static_cast<long long>(secondsSinceRead * 1000.) : 0);
    return now < 0 ? 0 : now > song.length ? song.length : now;
}

// When the service is told. A new song once it has played two seconds, so
// skipping through an album is not sent track by track; the same song every
// half minute, so it stays up; and once when the music stops.
inline constexpr double kSettle = 2., kRefresh = 30., kSongLife = 75.;
enum class Send { Nothing, Song, Clear };
struct Sent
{
    Song song;
    double at = -1e9;
    bool live = false;
};
inline Send send(const Sent& last, const Song& now, double playedFor, double time)
{
    if (!now) return last.live ? Send::Clear : Send::Nothing;
    if (!last.live || !sameSong(last.song, now)) return playedFor >= kSettle ? Send::Song : Send::Nothing;
    return time - last.at >= kRefresh ? Send::Song : Send::Nothing;
}

// Who sees a status.
enum class Audience { Nobody, Friends, Everyone };
inline Audience audience(std::string_view word)
{
    return word == "everyone" ? Audience::Everyone : word == "friends" || word == "close" ? Audience::Friends : Audience::Nobody;
}
inline const char* audienceWord(Audience who)
{
    return who == Audience::Everyone ? "everyone" : who == Audience::Friends ? "friends" : "nobody";
}

// Friends. The service cannot know who is whose friend in Second Life, and it
// is never sent a friends list. Each viewer answers for its own resident only:
// it asks for, and agrees to, a friend who uses Aelo and whom its resident
// lets see when they are online. Both must agree, so nobody is paired by
// someone else's say-so, and a friend who may not see you online in Second
// Life does not learn it here.
enum class Relation { None, Outgoing, Incoming, Friend, Blocked };
inline Relation relation(std::string_view word)
{
    return word == "friend" || word == "close" ? Relation::Friend : word == "outgoing" ? Relation::Outgoing :
           word == "incoming" ? Relation::Incoming : word == "blocked" ? Relation::Blocked : Relation::None;
}
enum class Pair { Nothing, Request, Accept, Remove };
struct Bond
{
    bool isFriend = false;     // a friend in Second Life
    bool onlineShown = false;  // whom I let see when I am online
    bool muted = false;        // blocked in Second Life
    bool usesAelo = false;     // their own Aelo viewer has been seen
};
inline Pair pair(Relation now, const Bond& bond)
{
    const bool trusted = bond.isFriend && bond.onlineShown && !bond.muted;
    switch (now)
    {
    case Relation::None: return trusted && bond.usesAelo ? Pair::Request : Pair::Nothing;
    case Relation::Incoming: return trusted ? Pair::Accept : Pair::Remove;
    case Relation::Outgoing:
    case Relation::Friend: return trusted ? Pair::Nothing : Pair::Remove;
    default: return Pair::Nothing; // a block made on Aelo stays until its maker lifts it
    }
}
inline const char* pairWord(Pair step)
{
    return step == Pair::Request ? "request" : step == Pair::Accept ? "accept" : step == Pair::Remove ? "remove" : "";
}

// What a card says first. Something happening now comes before a line that
// was typed: a room being watched, then a song, then a game or the typed
// line, then what the viewer is being used for.
enum class Show { Nothing, Watch, Music, Status, Viewer };
struct Have { bool watch = false, music = false, status = false, viewer = false; };
inline Show show(const Have& have)
{
    return have.watch ? Show::Watch : have.music ? Show::Music : have.status ? Show::Status : have.viewer ? Show::Viewer : Show::Nothing;
}
}
