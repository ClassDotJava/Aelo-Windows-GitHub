/** Aelo Dollhouse: finds a way round walls and furniture. SPDX-License-Identifier: LGPL-2.1-only
 * No viewer types here, so it can be tested on its own. The viewer answers two
 * questions about the world; only the cells the search reaches are asked about. */
#pragma once
#include <algorithm>
#include <cmath>
#include <cstddef>
#include <queue>
#include <unordered_map>
#include <vector>

namespace AeloDollhouseRoute
{
struct Point { double x = 0., y = 0., z = 0.; };

struct World
{
    virtual ~World() = default;
    // The highest surface between head height and just below the feet of someone
    // standing at height `feet`. False when there is nothing to stand on.
    virtual bool surface(double x, double y, double feet, double& z) = 0;
    // Nothing solid between two spots, at body height above each.
    virtual bool clear(const Point& from, const Point& to) = 0;
};

inline constexpr double cell = .25;
inline constexpr double stepUp = .45, stepDown = .80; // what an avatar manages without jumping
inline constexpr double body = .24;                   // half the width of a person
inline constexpr int mostCells = 9000;
inline constexpr double margin = 6.; // how far a detour may swing out

struct Box { double x0 = 0., y0 = 0., x1 = 0., y1 = 0.; };
inline double gapTo(const Box& box, double x, double y)
{
    const double dx = std::max({box.x0 - x, 0., x - box.x1}), dy = std::max({box.y0 - y, 0., y - box.y1});
    return std::hypot(dx, dy);
}

class Search
{
public:
    enum class State { Idle, Searching, Found, Blocked };

    // Ends within `reach` of the goal, or as close as it can get within `forgive`.
    void begin(const Point& start, const Box& goal, double reach, double forgive, std::vector<Point> avoid = {})
    {
        *this = Search();
        mStart = start;
        mGoal = goal;
        mReach = std::max(reach, cell * .75);
        mForgive = std::max(forgive, mReach);
        mAvoid = std::move(avoid);
        mArea = {std::min(goal.x0, start.x) - margin, std::min(goal.y0, start.y) - margin,
            std::max(goal.x1, start.x) + margin, std::max(goal.y1, start.y) + margin};
        auto& first = node(0, 0);
        first.z = start.z;
        first.known = first.floor = first.roomChecked = first.room = true;
        first.cost = 0.;
        mOpen.push({gapTo(goal, start.x, start.y), key(0, 0)});
        mBest = key(0, 0);
        mBestGap = gapTo(goal, start.x, start.y);
        mState = State::Searching;
    }

    // Works until `enough` says so. Call again next frame while Searching.
    template <class Enough> State step(World& world, Enough enough)
    {
        while (mState == State::Searching)
        {
            if (mOpen.empty() || mClosed >= mostCells) { finish(world); break; }
            const auto top = mOpen.top();
            mOpen.pop();
            const int ix = keyX(top.cell), iy = keyY(top.cell);
            {
                auto& here = node(ix, iy);
                if (here.closed) continue;
                here.closed = true;
                ++mClosed;
            }
            const Point at = spot(ix, iy);
            const double left = gapTo(mGoal, at.x, at.y);
            if (left < mBestGap - 1e-6) { mBestGap = left; mBest = top.cell; }
            if (left <= mReach) { mBest = top.cell; mBestGap = left; finish(world); break; }
            expand(world, ix, iy);
            if (enough()) break;
        }
        return mState;
    }

    State state() const { return mState; }
    const std::vector<Point>& path() const { return mPath; }
    int explored() const { return mClosed; }

private:
    struct Node
    {
        double z = 0., cost = 1e18;
        long long from = 0;
        bool known = false, floor = false, roomChecked = false, room = false, closed = false, hasFrom = false;
    };
    struct Candidate
    {
        double guess;
        long long cell;
        bool operator<(const Candidate& other) const { return guess > other.guess; }
    };

    static long long key(int x, int y) { return (static_cast<long long>(x) + 1048576) * 2097152 + (y + 1048576); }
    static int keyX(long long k) { return static_cast<int>(k / 2097152) - 1048576; }
    static int keyY(long long k) { return static_cast<int>(k % 2097152) - 1048576; }
    Node& node(int x, int y) { return mNodes[key(x, y)]; }
    Point spot(int x, int y) { return {mStart.x + x * cell, mStart.y + y * cell, node(x, y).z}; }

    // Can someone standing at height `feet` step onto this cell and fit there?
    bool enter(World& world, int x, int y, double feet)
    {
        auto& there = node(x, y);
        const double px = mStart.x + x * cell, py = mStart.y + y * cell;
        if (!there.known)
        {
            there.known = true;
            there.floor = px >= mArea.x0 && px <= mArea.x1 && py >= mArea.y0 && py <= mArea.y1 &&
                world.surface(px, py, feet, there.z);
            for (const auto& bump : mAvoid)
                if (std::hypot(bump.x - px, bump.y - py) < .4) there.floor = false;
        }
        if (!there.floor || there.z - feet > stepUp || feet - there.z > stepDown) return false;
        if (!there.roomChecked)
        {
            there.roomChecked = true;
            const Point at{px, py, there.z};
            there.room = true;
            for (int side = 0; side < 4 && there.room; ++side)
            {
                const double dx = side == 0 ? body : side == 1 ? -body : 0.;
                const double dy = side == 2 ? body : side == 3 ? -body : 0.;
                there.room = world.clear(at, {px + dx, py + dy, there.z});
            }
        }
        return there.room;
    }

    void expand(World& world, int x, int y)
    {
        const Point here = spot(x, y);
        const double cost = node(x, y).cost;
        bool open[4] = {};
        static constexpr int stepX[8] = {1, 0, -1, 0, 1, -1, -1, 1}, stepY[8] = {0, 1, 0, -1, 1, 1, -1, -1};
        for (int i = 0; i < 8; ++i)
        {
            const bool slant = i >= 4;
            // Corners: only between two sides that are both free.
            if (slant && (!open[i - 4] || !open[(i - 3) % 4])) continue;
            const int nx = x + stepX[i], ny = y + stepY[i];
            if (!enter(world, nx, ny, here.z)) continue;
            const Point there = spot(nx, ny);
            if (!slant)
            {
                if (!world.clear(here, there)) continue;
                open[i] = true;
            }
            auto& next = node(nx, ny);
            if (next.closed) continue;
            const double total = cost + cell * (slant ? 1.4142136 : 1.) + std::fabs(there.z - here.z) * .5;
            if (total >= next.cost - 1e-9) continue;
            next.cost = total;
            next.from = key(x, y);
            next.hasFrom = true;
            mOpen.push({total + gapTo(mGoal, there.x, there.y) * 1.15, key(nx, ny)});
        }
    }

    // Walks the straight line between two spots over cells known to be free.
    bool straight(World& world, const Point& a, const Point& b)
    {
        const double length = std::hypot(b.x - a.x, b.y - a.y);
        const int steps = std::max(1, static_cast<int>(std::ceil(length / (cell * .5))));
        double feet = a.z;
        int lastX = 0, lastY = 0;
        bool first = true;
        for (int i = 0; i <= steps; ++i)
        {
            const double t = static_cast<double>(i) / steps;
            const int x = static_cast<int>(std::lround((a.x + (b.x - a.x) * t - mStart.x) / cell));
            const int y = static_cast<int>(std::lround((a.y + (b.y - a.y) * t - mStart.y) / cell));
            if (!first && x == lastX && y == lastY) continue;
            if (!enter(world, x, y, feet)) return false;
            const Point at = spot(x, y);
            if (!first && !world.clear(spot(lastX, lastY), at)) return false;
            feet = at.z;
            lastX = x;
            lastY = y;
            first = false;
        }
        return true;
    }

    void finish(World& world)
    {
        if (mBestGap > mForgive) { mState = State::Blocked; return; }
        std::vector<Point> cells;
        for (long long k = mBest;;)
        {
            cells.push_back(spot(keyX(k), keyY(k)));
            const auto& here = mNodes[k];
            if (!here.hasFrom || cells.size() > static_cast<std::size_t>(mostCells)) break;
            k = here.from;
        }
        std::reverse(cells.begin(), cells.end());
        // Pull the string tight: as few corners as the furniture allows.
        mPath.clear();
        std::size_t at = 0;
        while (at + 1 < cells.size())
        {
            std::size_t next = at + 1;
            for (std::size_t jump = std::min(cells.size() - 1, at + 120); jump > at + 1; jump = at + (jump - at) * 3 / 4)
                if (straight(world, cells[at], cells[jump])) { next = jump; break; }
            while (next + 1 < cells.size() && straight(world, cells[at], cells[next + 1])) ++next;
            mPath.push_back(cells[next]);
            at = next;
        }
        if (mPath.empty()) mPath.push_back(cells.back());
        mState = State::Found;
    }

    Point mStart;
    Box mGoal, mArea;
    double mReach = 0., mForgive = 0., mBestGap = 1e18;
    long long mBest = 0;
    int mClosed = 0;
    std::vector<Point> mAvoid, mPath;
    std::unordered_map<long long, Node> mNodes;
    std::priority_queue<Candidate> mOpen;
    State mState = State::Idle;
};
}
