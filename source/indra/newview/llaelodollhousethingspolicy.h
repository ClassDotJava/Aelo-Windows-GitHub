/** Aelo Dollhouse: what things are, what they offer, and the action queue.
 * SPDX-License-Identifier: LGPL-2.1-only
 * No viewer types here, so the rules can be tested on their own. */
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cstddef>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace AeloDollhouseThingsPolicy
{
// ----------------------------------------------------------------- the icons
// Drawn on a 24 by 24 grid, y down.
struct Look { const char* key; const char* icon; bool seat; };
inline constexpr std::array<Look, 19> looks{{
    {"bed", "path:3,6 3,19|3,15 21,15 21,19|21,15 21,12 19,10 11,10 11,15|c7,11.5,1.8", true},
    {"sofa", "path:5,11 5,7 7,5 17,5 19,7 19,11|3,11 6,11 6,14 18,14 18,11 21,11 21,18 3,18 3,11|5,18 5,20|19,18 19,20", true},
    {"seat", "path:7,4 7,13 17,13 17,4 7,4|5,13 19,13|7,13 6,20|17,13 18,20", true},
    {"fridge", "path:6,3 18,3 18,21 6,21 6,3|6,10 18,10|9,6 9,8|9,13 9,16", false},
    {"stove", "path:4,4 20,4 20,20 4,20 4,4|4,10 20,10|7,13 17,13 17,17 7,17 7,13|c8,7,0.9|c12,7,0.9|c16,7,0.9", false},
    {"coffee", "path:4,9 16,9 16,15 14,18 6,18 4,15 4,9|16,10 19,10 20,12 19,14 16,14|8,3 8,6|12,3 12,6|4,21 16,21", false},
    {"shower", "path:5,21 5,6 7,4 10,4 12,6 12,8|8,10 9,8 15,8 16,10 8,10|9,13 8,15|12,13 12,15|15,13 16,15|9,18 8,20|12,18 12,20|15,18 16,20", false},
    {"bath", "path:3,12 21,12 20,17 18,19 6,19 4,17 3,12|6,12 6,6 8,4 10,5 10,7|7,19 6,21|17,19 18,21", true},
    {"sink", "path:4,13 20,13 18,18 15,20 9,20 6,18 4,13|12,13 12,6 14,4 17,5 17,8|8,10 8,13", false},
    {"wardrobe", "path:5,3 19,3 19,19 5,19 5,3|12,3 12,19|9,10 9,12|15,10 15,12|7,19 7,21|17,19 17,21", false},
    {"tv", "path:3,5 21,5 21,16 3,16 3,5|8,20 16,20|12,16 12,20", false},
    {"table", "path:3,8 21,8|5,8 5,19|19,8 19,19|5,12 19,12", false},
    {"bookshelf", "path:12,6 9,4 3,4 3,18 9,18 12,20 15,18 21,18 21,4 15,4 12,6 12,20", false},
    {"music", "path:9,17 9,5 19,3 19,15|c6.6,17,2.4|c16.6,15,2.4", false},
    {"light", "path:9,17 8,14 6,12 6,8 8,5 11,3 13,3 16,5 18,8 18,12 16,14 15,17 9,17|10,20 14,20", false},
    {"door", "path:6,21 6,3 17,3 17,21|3,21 21,21|c14,12,0.9", false},
    {"pet", "path:8,18 9,15 12,13 15,15 16,18 14,20 12,19 10,20 8,18|c6,11,1.5|c9.8,6.8,1.6|c14.2,6.8,1.6|c18,11,1.5", false},
    {"walk", "path:6,3 6,17 10,13 13,20 15,19 12,12 18,12 6,3", false},
    {"use", "path:9,12 9,5 10,4 11,4 12,5 12,11|12,10 14,9 15,10 15,11|15,11 17,10 18,11 18,16 16,20 10,20 6,14 7,13 9,15", false},
}};
inline const Look& look(std::string_view key)
{
    for (const auto& one : looks) if (key == one.key) return one;
    return looks.back();
}

// A guess from the object's own name, for things nobody labelled. Whole words
// only. Empty when the name says nothing. Call after AeloRPLabels::guess.
inline const char* extraKind(std::string_view objectName)
{
    std::string name(objectName);
    std::transform(name.begin(), name.end(), name.begin(),
        [](unsigned char c) { return char(std::isalnum(c) ? std::tolower(c) : ' '); });
    name = " " + name + " ";
    const auto has = [&](std::initializer_list<const char*> words)
    {
        for (const auto* word : words)
            if (name.find(" " + std::string(word) + " ") != std::string::npos ||
                name.find(" " + std::string(word) + "s ") != std::string::npos) return true;
        return false;
    };
    if (has({"coffee machine", "coffee maker", "espresso", "espresso machine", "kettle", "teapot"})) return "coffee";
    if (has({"coffee table"})) return "table";
    if (has({"chair", "stool", "bench", "pouf", "ottoman", "beanbag", "bean bag", "lounger", "swing", "cushion"})) return "seat";
    if (has({"record player", "stereo", "radio", "jukebox", "turntable", "speaker", "gramophone"})) return "music";
    if (has({"lamp", "light", "lantern", "chandelier", "candle", "fireplace"})) return "light";
    if (has({"door", "gate", "curtain", "blind"})) return "door";
    if (has({"cat", "dog", "kitten", "puppy", "bunny", "parrot", "hamster"})) return "pet";
    return "";
}

// ------------------------------------------------------------ creator actions
// A creator's script lists what it does in the object's description:
//   [aelo-do:Make coffee;Clean the machine]
inline constexpr std::string_view doTag = "[aelo-do:";
inline constexpr std::size_t mostCreatorActions = 3, longestVerb = 32;
inline constexpr int doChannel = 7353;

inline std::vector<std::string> creatorActions(std::string_view description)
{
    std::vector<std::string> out;
    const auto start = description.find(doTag);
    if (start == std::string_view::npos) return out;
    const auto end = description.find(']', start);
    if (end == std::string_view::npos) return out;
    std::string_view list = description.substr(start + doTag.size(), end - start - doTag.size());
    while (!list.empty() && out.size() < mostCreatorActions)
    {
        const auto cut = list.find(';');
        std::string verb;
        for (const char c : list.substr(0, cut)) if (static_cast<unsigned char>(c) >= 32) verb += c;
        while (!verb.empty() && verb.front() == ' ') verb.erase(verb.begin());
        while (!verb.empty() && verb.back() == ' ') verb.pop_back();
        if (!verb.empty() && verb.size() <= longestVerb) out.push_back(verb);
        if (cut == std::string_view::npos) break;
        list.remove_prefix(cut + 1);
    }
    return out;
}

// What the script says back: "[aelo-do]started;12", "[aelo-do]done", "[aelo-do]no;It is empty".
struct Answer
{
    enum class Kind { None, Started, Done, No } kind = Kind::None;
    double seconds = 0.;
    std::string reason;
};
inline Answer answer(std::string_view text)
{
    constexpr std::string_view mark = "[aelo-do]";
    Answer out;
    if (text.substr(0, mark.size()) != mark) return out;
    text.remove_prefix(mark.size());
    const auto cut = text.find(';');
    const std::string_view word = text.substr(0, cut);
    const std::string rest(cut == std::string_view::npos ? std::string_view() : text.substr(cut + 1));
    if (word == "started")
    {
        out.kind = Answer::Kind::Started;
        const double seconds = std::atof(rest.c_str());
        out.seconds = seconds > 0. && seconds < 600. ? seconds : seconds >= 600. ? 600. : 0.;
    }
    else if (word == "done") out.kind = Answer::Kind::Done;
    else if (word == "no")
    {
        out.kind = Answer::Kind::No;
        for (const char c : rest) if (static_cast<unsigned char>(c) >= 32 && out.reason.size() < 60) out.reason += c;
    }
    return out;
}

// ------------------------------------------------------------------ markers
// Everything that could be shown, best first, and no two on top of each other.
struct Mark { int x = 0, y = 0, rank = 0; bool shown = false; };
inline constexpr int markApart = 36, mostMarks = 18;
inline void choose(std::vector<Mark>& marks)
{
    std::vector<std::size_t> order(marks.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return marks[a].rank > marks[b].rank; });
    int count = 0;
    for (const auto i : order)
    {
        marks[i].shown = count < mostMarks;
        for (const auto j : order)
        {
            if (j == i || !marks[i].shown) break;
            const int dx = marks[i].x - marks[j].x, dy = marks[i].y - marks[j].y;
            if (marks[j].shown && dx * dx + dy * dy < markApart * markApart) marks[i].shown = false;
        }
        if (marks[i].shown) ++count;
    }
}

// -------------------------------------------------------------------- queue
// Up to six jobs. The first one is the one being done.
template <class Job> class Queue
{
public:
    static constexpr std::size_t most = 6;
    enum class Stage { Start, Walk, Act, Rest }; // Rest: done, staying a moment before the next

    bool add(const Job& job)
    {
        if (mJobs.size() >= most) return false;
        if (mJobs.empty()) begin();
        mJobs.push_back(job);
        return true;
    }
    void replace(const Job& job) { clear(); add(job); }
    void clear() { mJobs.clear(); begin(); mPlaying = true; }
    // True when the job being done was the one taken out.
    bool remove(std::size_t index)
    {
        if (index >= mJobs.size()) return false;
        mJobs.erase(mJobs.begin() + static_cast<std::ptrdiff_t>(index));
        if (index) return false;
        begin();
        return true;
    }
    void next() { remove(0); }
    void pause() { mPlaying = false; }
    // Playing again starts the current job over: you may have walked away.
    void play() { if (!mPlaying) begin(); mPlaying = true; }

    bool empty() const { return mJobs.empty(); }
    bool playing() const { return mPlaying; }
    std::size_t size() const { return mJobs.size(); }
    const std::vector<Job>& jobs() const { return mJobs; }
    Job* current() { return mJobs.empty() ? nullptr : &mJobs.front(); }
    Stage stage() const { return mStage; }
    double waited() const { return mWaited; }
    void enter(Stage stage) { mStage = stage; mWaited = 0.; }
    void tick(double dt) { mWaited += std::clamp(dt, 0., .5); }

private:
    void begin() { mStage = Stage::Start; mWaited = 0.; }
    std::vector<Job> mJobs;
    bool mPlaying = true;
    Stage mStage = Stage::Start;
    double mWaited = 0.;
};

// Does the line from a to b cross the box centred on nothing, half sizes h?
inline bool crosses(const std::array<double, 3>& a, const std::array<double, 3>& b, const std::array<double, 3>& h)
{
    double first = 0., last = 1.;
    for (std::size_t i = 0; i < 3; ++i)
    {
        const double d = b[i] - a[i];
        if (d < 1e-9 && d > -1e-9) { if (a[i] < -h[i] || a[i] > h[i]) return false; continue; }
        double t0 = (-h[i] - a[i]) / d, t1 = (h[i] - a[i]) / d;
        if (t0 > t1) std::swap(t0, t1);
        first = std::max(first, t0);
        last = std::min(last, t1);
        if (first > last) return false;
    }
    return true;
}
}
