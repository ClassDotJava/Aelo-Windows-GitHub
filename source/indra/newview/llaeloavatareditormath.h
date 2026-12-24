/** Avatar editor: the numbers behind its sliders, its turning camera and its skin files.
 * SPDX-License-Identifier: LGPL-2.1-only
 *
 * Pure maths, no viewer dependencies, so the rules that keep a skin safe and a
 * slider honest can be tested on their own. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <string>
#include <vector>

namespace AeloAvatarEdit
{
// ---------------------------------------------------------------- the window
// Interface units. The window is 520 x 620, and the sliders take what is left.
constexpr int windowWidth = 520, windowHeight = 620;
constexpr int padTop = 14, gap = 12, block = 8;
constexpr int tabsHeight = 36, footHeight = 28, buttonHeight = 46;
constexpr int leftColumn = 150, heightCard = 96;
constexpr int chipHeight = 30, chipGap = 6, searchHeight = 34;
constexpr int plateHeight = 88, plateGap = 9, plateWords = 36;
constexpr int pickHeight = 34, barHeight = 40, toneHeight = 28;
constexpr int rowHeight = 60, rowGap = 8;

// The space between the tabs and the footer, for a window body this tall.
inline int middleHeight(int body, bool framed)
{
    return body - padTop - tabsHeight - gap - gap - footHeight - gap - buttonHeight - (framed ? 8 : 16);
}
inline int shapeList(int middle) { return middle - (3 * chipHeight + 2 * chipGap) - block - searchHeight - block; }
inline int skinList(int middle, bool bar)
{
    return middle - (plateHeight + plateWords) - block - pickHeight - block - (bar ? barHeight + block : 0) - toneHeight - block;
}
inline int clampScroll(int offset, int all, int view) { return std::min(std::max(offset, 0), std::max(0, all - view)); }

// ---------------------------------------------------------------- sliders
// A weight between its two ends is shown as a whole number, 0 to 100.
inline int clampValue(int value) { return std::min(std::max(value, 0), 100); }
inline int shown(float weight, float low, float high)
{
    if (!(high > low)) return 0;
    return clampValue(int(std::lround((weight - low) / (high - low) * 100.f)));
}
inline float weightFor(int value, float low, float high) { return low + (high - low) * float(clampValue(value)) / 100.f; }

// The weight a slider gets for a number. The saved number puts the saved
// weight back exactly, so a slider moved away and back is not a change.
inline float settle(int value, float saved, float low, float high)
{
    return clampValue(value) == shown(saved, low, high) ? saved : weightFor(value, low, high);
}
inline bool changed(float weight, float saved, float low, float high) { return shown(weight, low, high) != shown(saved, low, high); }

// The knob stays 8 from each end of its rail.
constexpr int knobInset = 8;
inline float knobAt(float value, int width)
{
    return float(knobInset) + float(std::max(0, width - 2 * knobInset)) * std::min(std::max(value, 0.f), 100.f) / 100.f;
}
inline int valueAt(int x, int width)
{
    const int travel = width - 2 * knobInset;
    if (travel <= 0) return 0;
    return clampValue(int(std::lround(float(x - knobInset) * 100.f / float(travel))));
}
// A typed number, or -1 when it is not one.
inline int typed(const std::string& text)
{
    int value = 0;
    bool any = false;
    for (const char c : text)
    {
        if (c == ' ') continue;
        if (c < '0' || c > '9') return -1;
        value = std::min(value * 10 + (c - '0'), 1000);
        any = true;
    }
    return any ? clampValue(value) : -1;
}

inline std::string lower(std::string text)
{
    for (char& c : text) if (c >= 'A' && c <= 'Z') c = char(c - 'A' + 'a');
    return text;
}
// Every word typed has to be somewhere in the slider's own (lower case) words.
inline bool matches(const std::string& words, const std::string& query)
{
    const std::string wanted = lower(query);
    size_t at = 0;
    while (at < wanted.size())
    {
        while (at < wanted.size() && wanted[at] == ' ') ++at;
        const size_t end = std::min(wanted.find(' ', at), wanted.size());
        if (end > at && words.find(wanted.substr(at, end - at)) == std::string::npos) return false;
        at = end;
    }
    return true;
}

// Undo keeps the last forty steps.
constexpr size_t historyMost = 40;
template<class Steps, class Step> void remember(Steps& steps, const Step& step)
{
    steps.push_back(step);
    if (steps.size() > historyMost) steps.erase(steps.begin());
}

inline std::string changesLabel(int count)
{
    return count <= 0 ? "No changes" : count == 1 ? "1 change" : std::to_string(count) + " changes";
}

// ---------------------------------------------------------------- the camera
struct Offset { double x, y, z; };
// The camera's place, turned about the avatar's upright axis. Its height stays.
inline Offset turned(const Offset& from, float degrees)
{
    const double angle = double(degrees) * 3.14159265358979323846 / 180.;
    const double c = std::cos(angle), s = std::sin(angle);
    return {from.x * c - from.y * s, from.x * s + from.y * c, from.z};
}
constexpr float dragTurn = 1.6f; // degrees for each unit the pointer moves
constexpr int dragStarts = 3;    // units before a press becomes a turn
// The arrows go to the next eighth of a turn.
inline float stepTurn(float degrees, int direction) { return std::round(degrees / 45.f) * 45.f + 45.f * float(direction); }
// 0 front, 1 left side, 2 back, 3 right side.
inline int side(float degrees) { return ((int(std::floor(degrees / 90.f + .5f)) % 4) + 4) % 4; }
inline const char* sideName(float degrees)
{
    static constexpr std::array<const char*, 4> names{{"Front", "Left side", "Back", "Right side"}};
    return names[size_t(side(degrees))];
}
// The front that is closest, so a figure turned many times does not unwind.
inline float frontOf(float degrees) { return std::round(degrees / 360.f) * 360.f; }
// Where the camera is, as a dot on a ring under the figure's feet (the
// figure's own 100 x 190 space, y down).
struct Dot { float x, y; };
inline Dot orbit(float degrees)
{
    const float angle = degrees * 3.14159265f / 180.f;
    return {50.f + 32.f * std::sin(angle), 191.f + 6.f * std::cos(angle)};
}
// A click on the figure picks by height: 0 head, 1 upper body, 2 lower body.
inline int zoneAt(float fraction) { return fraction < .17f ? 0 : fraction < .46f ? 1 : 2; }

// ---------------------------------------------------------------- height
inline std::string metres(float height)
{
    const int cm = int(std::lround(std::max(0.f, height) * 100.f));
    return std::to_string(cm / 100) + "." + (cm % 100 < 10 ? "0" : "") + std::to_string(cm % 100) + " m";
}
inline std::string feet(float height)
{
    const int inches = int(std::lround(std::max(0.f, height) / .0254f));
    return std::to_string(inches / 12) + " ft " + std::to_string(inches % 12) + " in";
}

// ---------------------------------------------------------------- skin files
constexpr int plates = 3; // head, upper body, lower body
inline std::string fileName(const std::string& path)
{
    const size_t slash = path.find_last_of("/\\");
    return slash == std::string::npos ? path : path.substr(slash + 1);
}
// Which plate a file is for, from its name. A name that fits two plates fits none.
inline int plateFor(const std::string& path)
{
    std::string name = lower(fileName(path));
    const size_t dot = name.find_last_of('.');
    if (dot != std::string::npos && dot > 0) name.erase(dot);
    static constexpr std::array<std::array<const char*, 2>, plates> words{{{{"head", "face"}}, {{"upper", "torso"}}, {{"lower", "legs"}}}};
    int found = -1;
    for (int plate = 0; plate < plates; ++plate)
    {
        bool here = false;
        for (const char* word : words[size_t(plate)]) here = here || name.find(word) != std::string::npos;
        if (!here) continue;
        if (found >= 0) return -1;
        found = plate;
    }
    return found;
}

struct Placed
{
    std::array<int, plates> file{{-1, -1, -1}}; // the file for each plate, or -1
    int unmatched = 0, doubled = 0;
    int count() const { return int(std::count_if(file.begin(), file.end(), [](int index) { return index >= 0; })); }
};
// Puts each file on its plate. The first file for a plate wins. One file on
// its own goes to the chosen plate when its name says nothing, and always
// when the plate itself was pressed.
inline Placed place(const std::vector<std::string>& files, int chosen, bool pressed)
{
    Placed result;
    const bool one = files.size() == 1 && chosen >= 0 && chosen < plates;
    if (one && pressed)
    {
        result.file[size_t(chosen)] = 0;
        return result;
    }
    for (size_t i = 0; i < files.size(); ++i)
    {
        const int plate = plateFor(files[i]);
        if (plate < 0) ++result.unmatched;
        else if (result.file[size_t(plate)] >= 0) ++result.doubled;
        else result.file[size_t(plate)] = int(i);
    }
    if (one && result.unmatched == 1)
    {
        result.file[size_t(chosen)] = 0;
        result.unmatched = 0;
    }
    return result;
}

// ---------------------------------------------------------------- saving
// A picture only this computer can see must never be saved into a skin:
// everyone else would see nothing there. So nothing is saved while one is
// worn, or while one is on its way to Second Life.
inline bool canSave(bool dirty, bool modifiable, bool anyPreview, bool anySending)
{
    return dirty && modifiable && !anyPreview && !anySending;
}
// A copy carries the same pictures, so the same rule holds. Making one also
// needs the right to copy the item and to change it.
inline bool canSaveCopy(bool modifiable, bool copyable, bool anyPreview, bool anySending)
{
    return modifiable && copyable && !anyPreview && !anySending;
}

inline std::string grouped(int amount)
{
    std::string digits = std::to_string(std::max(amount, 0));
    for (int at = int(digits.size()) - 3; at > 0; at -= 3) digits.insert(size_t(at), ",");
    return digits;
}
inline std::string uploadLabel(int count, int cost) { return "Upload " + std::to_string(count) + " \xC2\xB7 L$" + grouped(cost); }
inline std::string onlyYou(int count) { return count == 1 ? "Only you can see this yet" : "Only you can see these yet"; }
inline std::string uploadedLine(int count)
{
    return count == 1 ? "Uploaded. Save to keep it in this skin" : "Uploaded. Save to keep them in this skin";
}
// A name for inventory: 63 bytes at most, never cut inside a character.
inline std::string itemName(std::string name)
{
    const size_t first = name.find_first_not_of(' ');
    if (first == std::string::npos) return std::string();
    name = name.substr(first, name.find_last_not_of(' ') - first + 1);
    size_t length = std::min<size_t>(name.size(), 63);
    while (length > 0 && length < name.size() && (static_cast<unsigned char>(name[length]) & 0xC0u) == 0x80u) --length;
    name.resize(length);
    return name;
}
}
