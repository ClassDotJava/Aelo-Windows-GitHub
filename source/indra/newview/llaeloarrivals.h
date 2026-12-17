/** What has just arrived in the inventory. SPDX-License-Identifier: LGPL-2.1-only
 *
 * A thing's own date cannot say this: what comes out of a box often keeps the
 * day its maker packed it. So Aelo remembers what you already had, and
 * anything that was not there before is new for a while from when it came: a
 * day, or as long as the person chose. After that it leaves by itself.
 * The book itself is plain C++, so it can be tested without the viewer. */
#pragma once
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <map>
#include <string>
#include <unordered_set>
#include <utility>
#include <vector>

class LLUUID;
class LLMessageSystem;

namespace AeloArrivals
{
using Id = std::array<std::uint8_t, 16>;
constexpr std::int64_t hour = 3600;

class Book
{
public:
    // Until everything you own has been read once there is nothing to compare with.
    bool ready() const { return mReady; }
    std::int64_t saved() const { return mSaved; }
    void keepFor(std::int64_t seconds) { mKeep = std::max(hour, seconds); }
    std::size_t known() const { return mKnown.size(); }
    bool knows(const Id& id) const { return mKnown.count(shorter(id)) != 0; }
    std::int64_t when(const Id& id, std::int64_t now) const
    {
        const auto at = mCame.find(id);
        return at != mCame.end() && at->second > now - mKeep ? at->second : 0;
    }
    // Writes one thing down. True when it has just arrived.
    bool add(const Id& id, bool arrived, std::int64_t now, std::int64_t date)
    {
        if (!mKnown.insert(shorter(id)).second || !arrived) return false;
        // Something delivered while you were away came when it says it did,
        // as long as that is after the last time anyone looked.
        mCame[id] = mSaved > 0 && date >= mSaved && date <= now ? date : now;
        return true;
    }
    // Everything has been read. A book that knew next to nothing of it belongs
    // to another time, and starts again instead of calling it all new.
    void finish(std::size_t total, std::size_t found, std::int64_t now)
    {
        if (mReady && found > 1000 && found * 3 > total) mCame.clear();
        mReady = true;
        tidy(now);
    }
    void clear() { mCame.clear(); }
    // Lets go of what is not new any more. True when something left.
    bool tidy(std::int64_t now)
    {
        const std::size_t before = mCame.size();
        for (auto it = mCame.begin(); it != mCame.end();) it = it->second > now - mKeep ? std::next(it) : mCame.erase(it);
        return mCame.size() != before;
    }
    std::string write(std::int64_t now)
    {
        mSaved = now;
        std::string out(mark);
        const auto put = [&out](const auto& value) { out.append(reinterpret_cast<const char*>(&value), sizeof(value)); };
        out.reserve(64 + mKnown.size() * 8 + mCame.size() * 24);
        put(now);
        put(std::uint64_t(mKnown.size()));
        put(std::uint64_t(mCame.size()));
        for (const auto one : mKnown) put(one);
        for (const auto& [id, at] : mCame) { put(id); put(at); }
        return out;
    }
    bool read(const std::string& in)
    {
        const std::size_t head = std::strlen(mark);
        std::size_t at = head;
        std::int64_t saved = 0;
        std::uint64_t known = 0, came = 0;
        const auto take = [&](auto& value) { std::memcpy(&value, in.data() + at, sizeof(value)); at += sizeof(value); };
        if (in.size() < head + 24 || in.compare(0, head, mark) != 0) return false;
        take(saved);
        take(known);
        take(came);
        if (known > 20000000 || came > 20000000 || in.size() != at + known * 8 + came * 24) return false;
        mKnown.clear();
        mCame.clear();
        mKnown.reserve(std::size_t(known));
        for (std::uint64_t i = 0; i < known; ++i) { std::uint64_t one = 0; take(one); mKnown.insert(one); }
        for (std::uint64_t i = 0; i < came; ++i) { Id id{}; std::int64_t when = 0; take(id); take(when); mCame[id] = when; }
        mSaved = saved;
        mReady = true;
        return true;
    }

private:
    static constexpr const char* mark = "AeloNew1";
    static std::uint64_t shorter(const Id& id)
    {
        std::uint64_t a = 0, b = 0;
        std::memcpy(&a, id.data(), 8);
        std::memcpy(&b, id.data() + 8, 8);
        return a ^ (b * 0x9E3779B97F4A7C15ull);
    }
    std::unordered_set<std::uint64_t> mKnown;
    std::map<Id, std::int64_t> mCame;
    std::int64_t mSaved = 0, mKeep = 24 * hour;
    bool mReady = false;
};

void start();                         // once, at login
void processBulkUpdate(LLMessageSystem* message, void** data);
std::int64_t when(const LLUUID& id);  // when it came, or 0 when it is not new
std::uint32_t serial();               // goes up whenever that changes
void clear();                         // nothing is new any more
}
