/** L$ in and out, the part with no viewer in it. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include <cstdlib>
#include <string>

namespace AeloWalletPolicy
{
constexpr double hold = 4.5;    // seconds the balance shows what just changed
constexpr double doubt = 10.;   // then ask Second Life for the balance once more
constexpr double settle = 20.;  // and after this, a change nobody explained is listed as it is

// 1000 -> "+L$1,000", -1000 -> "-L$1,000"
inline std::string amount(long long value)
{
    std::string digits = std::to_string(std::llabs(value));
    for (int at = int(digits.size()) - 3; at > 0; at -= 3) digits.insert(size_t(at), 1, ',');
    return (value < 0 ? "-L$" : "+L$") + digits;
}
// For a box too narrow for all of it: "+1,000".
inline std::string bare(std::string words)
{
    const auto at = words.find("L$");
    return at == std::string::npos ? words : words.erase(at, 2);
}

// The grid reports a new balance and the reason for it in either order, and
// sometimes no reason at all. Balances add to `loose`, reasons take from it.
struct Ledger
{
    bool known = false, asked = false;
    long long current = 0, change = 0, loose = 0, moved = 0;
    double changedAt = -1000., movedAt = 0.;

    void balance(long long value, double now)
    {
        const long long delta = known ? value - current : 0;
        known = true;
        current = value;
        if (!delta) return;
        if (now - changedAt >= hold) change = 0; // payments close together count as one
        change += delta;
        changedAt = now;
        moved += delta;
        move(delta, now);
    }
    void explained(long long value, double now) { move(-value, now); }
    long long showing(double now) const { return now - changedAt < hold ? change : 0; }
    bool ask(double now)
    {
        if (!loose || asked || now - movedAt < doubt) return false;
        return asked = true;
    }
    long long unexplained(double now)
    {
        if (!loose || now - movedAt < settle) return 0;
        // A payment the balance never followed is already in the list.
        const long long left = moved ? loose : 0;
        loose = moved = 0;
        return left;
    }

private:
    void move(long long by, double now)
    {
        loose += by;
        if (!loose) moved = 0;
        movedAt = now;
        asked = false;
    }
};
}
