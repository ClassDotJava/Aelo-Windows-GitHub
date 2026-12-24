/** Creator Mode uploads: what each file is, where it stands, and when L$ may be spent.
 * No viewer types here, so the rules about money can be tested on their own. LGPL-2.1-only. */
#pragma once
#include "llrpcreatorshelfpolicy.h"
#include <cmath>
#include <cstdint>
#include <string>

namespace RPCreatorUploadPolicy
{
enum class Kind { Other, Mesh, Picture };

// Waiting: in line to be read. Checking: being read and priced. Ready: shown with its price.
// Agreed: you pressed Upload while that price was on the button. Sending: handed to the grid, once.
// Unsure: no clear answer came back, so it may have been paid for. It is never sent again by itself.
enum class State { Waiting, Checking, Ready, Agreed, Sending, Done, Failed, Unsure };

constexpr int kMostFiles = 80;      // in the list at once
constexpr int kMostPrice = 1000000; // anything above this is a mistake, not a price
constexpr int kPicturesAtOnce = 2;  // meshes always go one at a time
constexpr double kPriceHolds = 290.; // seconds; the grid keeps a mesh price for five minutes

struct Item
{
    Kind kind = Kind::Picture;
    State state = State::Waiting;
    int price = -1;      // what the grid asks now, or -1 while nobody knows
    int agreed = -1;     // what was on the button when you pressed it
    double quoted = 0.;  // when the price was given
};

inline std::string ending(const std::string& path)
{
    const auto dot = path.rfind('.'), slash = path.find_last_of("/\\");
    if (dot == std::string::npos || (slash != std::string::npos && dot < slash)) return {};
    std::string out = path.substr(dot + 1);
    for (char& letter : out) if (letter >= 'A' && letter <= 'Z') letter = char(letter - 'A' + 'a');
    return out;
}

inline Kind kind(const std::string& path)
{
    const std::string end = ending(path);
    if (end == "dae" || end == "glb" || end == "gltf") return Kind::Mesh;
    if (end == "png" || end == "jpg" || end == "jpeg" || end == "tga" || end == "bmp") return Kind::Picture;
    return Kind::Other;
}

// The file's own name, kept exactly where it can be, so colours and parts are still found in it.
inline std::string name(const std::string& text, bool file = true)
{
    std::string own = text;
    if (file)
    {
        if (const auto slash = own.find_last_of("/\\"); slash != std::string::npos) own.erase(0, slash + 1);
        if (const auto dot = own.rfind('.'); dot != std::string::npos && dot > 0) own.erase(dot);
    }
    own = RPCreatorShelfPolicy::plain(own);
    std::string out;
    for (const char letter : own)
    {
        const unsigned char code = static_cast<unsigned char>(letter);
        if (code < 0x20 || code == 0x7f || (code & 0xc0) == 0x80) continue; // control marks and the rest of a longer letter
        out += code >= 0x80 || letter == '|' ? '_' : letter;
    }
    const auto first = out.find_first_not_of(' ');
    if (first == std::string::npos) return "Untitled";
    out = out.substr(first, 63);
    out.erase(out.find_last_not_of(' ') + 1);
    return out;
}

inline bool priced(int price) { return price >= 0 && price <= kMostPrice; }
inline bool holds(const Item& item, double now)
{
    if (item.kind != Kind::Mesh) return true; // a picture costs what its size costs
    return std::isfinite(now) && std::isfinite(item.quoted) && now >= item.quoted && now - item.quoted < kPriceHolds;
}

// You pressed Upload: this file may go for what it cost on the button, and not more.
inline bool agree(Item& item)
{
    if (item.state != State::Ready || !priced(item.price)) return false;
    item.agreed = item.price;
    item.state = State::Agreed;
    return true;
}

// A price came in. True when a file you already agreed to can go on without asking again.
inline bool price(Item& item, int value, double now)
{
    item.price = value;
    item.quoted = now;
    const bool on = item.agreed >= 0 && priced(value) && value <= item.agreed;
    if (!on) item.agreed = -1;
    item.state = !priced(value) ? State::Failed : on ? State::Agreed : State::Ready;
    return on;
}

// Takes back a yes that has not been used.
inline void hold(Item& item)
{
    item.agreed = -1;
    if (item.state == State::Agreed) item.state = State::Ready;
}

// Wait: not its turn. Price: the price ran out, ask for a new one. Ask: it costs more now, so ask you.
// Poor: you don't have the L$. Send: hand it over.
enum class Step { Wait, Price, Ask, Poor, Send };
inline Step step(const Item& item, double now, std::int64_t money, int meshes, int pictures)
{
    if (item.state != State::Agreed) return Step::Wait;
    if (!priced(item.price) || item.price > item.agreed) return Step::Ask;
    if (item.kind == Kind::Mesh ? meshes > 0 : pictures >= kPicturesAtOnce) return Step::Wait;
    if (!holds(item, now)) return Step::Price;
    return money < item.price ? Step::Poor : Step::Send;
}

struct Tally
{
    int files = 0, reading = 0, ready = 0, going = 0, done = 0, trouble = 0;
    std::int64_t price = 0; // of everything that is ready
    std::int64_t onItsWay = 0; // handed over, not answered yet
};
template <class List> Tally tally(const List& list)
{
    Tally out;
    for (const auto& item : list)
    {
        ++out.files;
        switch (item.state)
        {
        // A mesh that is priced again after your yes is still going, not new.
        case State::Waiting:
        case State::Checking: if (item.agreed >= 0) ++out.going; else ++out.reading; break;
        case State::Ready: ++out.ready; if (priced(item.price)) out.price += item.price; break;
        case State::Agreed: ++out.going; break;
        case State::Sending: ++out.going; if (priced(item.agreed)) out.onItsWay += item.agreed; break;
        case State::Done: ++out.done; break;
        case State::Failed:
        case State::Unsure: ++out.trouble; break;
        }
    }
    return out;
}

// 12400 is easier to read as 12,400.
inline std::string grouped(std::int64_t value)
{
    std::string out = std::to_string(value < 0 ? -value : value);
    for (int at = int(out.size()) - 3; at > 0; at -= 3) out.insert(size_t(at), ",");
    return value < 0 ? "-" + out : out;
}

// The one button. It names the exact total, and waits until every file has its price.
inline std::string button(const Tally& tally)
{
    if (tally.reading) return "Checking " + std::to_string(tally.reading) + (tally.reading == 1 ? " file" : " files") + "\xE2\x80\xA6";
    if (!tally.ready) return {};
    return "Upload " + std::to_string(tally.ready) + (tally.price ? " for L$" + grouped(tally.price) : ", no charge");
}
}
