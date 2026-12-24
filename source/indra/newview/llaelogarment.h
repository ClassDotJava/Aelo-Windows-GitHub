/** How the rest of a garment moves: chest, back, sleeves, hood, strings, legs. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once

#include "llaeloclothfit.h"

// Below the waist a garment hangs, and llaelocloth.h swings it. Everywhere else
// it lies on the body and only has the slack it was made with. A few hundred
// places spread over it follow the body, lag behind it and come home; every
// point of the mesh goes along with the four nearest. Points in the same place
// always do the same, so layers, pockets and seams stay together.
// No viewer or graphics dependencies.
namespace AeloCloth
{
// Which part of the body a piece of it goes round. Parts next to each other
// never pull on each other: a sleeve is close to the side of a coat.
enum Round : std::uint8_t { Trunk, LeftArm, RightArm, LeftLeg, RightLeg, String };
constexpr int rounds = 5;

// How much of a point each limb carries.
struct Limbs { float left = 0.f, right = 0.f, head = 0.f, leftLeg = 0.f, rightLeg = 0.f; };
struct Flesh
{
    std::vector<Part> parts;
    std::vector<std::uint8_t> round;     // which limb each of them belongs to
};
struct Cut
{
    Mesh mesh;
    std::vector<Limbs> limbs;            // empty if it is not fitted
    Flesh flesh;                         // standing straight
    float neck = .5f;                    // how high its base is
    int from = 0;                        // what it hangs from: 0 finds out, 1 the waist, 2 the shoulders
    bool cape = false;                   // found to be one, and now seen with the arms down
};

// The four places a point goes along with.
struct Grip
{
    std::array<int, 4> node{{-1, -1, -1, -1}};
    std::array<float, 4> share{};
};
struct Place
{
    Vec rest, out;                       // standing straight, and away from the body there
    std::uint8_t round = Trunk;
    float loose = 0.f;                   // 0 lies close, 1 hangs free
    float held = 1.f;                    // 0 on the shoulders and along the seams of the sleeves
    float hood = 0.f;                    // how much of it belongs to the hood or the collar
    float slack = 0.f;                   // metres to the body
    float along = 0.f;                   // strings: metres from where it is tied
    Grip tied;                           // strings: to what
    std::array<int, 8> beside{{-1, -1, -1, -1, -1, -1, -1, -1}};
};
struct Garment
{
    Rig rig;                             // what hangs below the waist
    std::vector<Place> places;
    std::vector<Grip> grips;             // one for each point the net does not carry
    std::array<Grip, around> carry;      // what each column of the net hangs from
    std::array<bool, areas> has{};
    bool cape = false;                   // hangs from the shoulders and has no sleeves
};

namespace garment
{
// Places by where they are, for finding the nearest ones.
class Cells
{
public:
    explicit Cells(float size) : mPer(1.f / size) {}
    void add(Vec p, int i) { mAll[key(whole0(p.x), whole0(p.y), whole0(p.z))].push_back(i); }
    template<class Fn> void near0(Vec p, Fn&& visit) const
    {
        const int x = whole0(p.x), y = whole0(p.y), z = whole0(p.z);
        for (int i = x-1; i <= x+1; ++i) for (int j = y-1; j <= y+1; ++j) for (int k = z-1; k <= z+1; ++k)
            if (const auto found = mAll.find(key(i, j, k)); found != mAll.end()) for (int one : found->second) visit(one);
    }
private:
    float mPer;
    std::unordered_map<std::uint64_t, std::vector<int>> mAll;
    int whole0(float v) const { return int(std::floor(v * mPer)); }
    static std::uint64_t key(int x, int y, int z)
    {
        return (std::uint64_t(x) & 0x1FFFFF) << 42 | (std::uint64_t(y) & 0x1FFFFF) << 21 | (std::uint64_t(z) & 0x1FFFFF);
    }
};
// How far outside a limb a point is, and which way is out.
inline float outside(const Flesh& flesh, int round, Vec p, Vec& out)
{
    float least = 1.e9f;
    Vec sum, way;
    for (std::size_t i = 0; i < flesh.parts.size(); ++i)
    {
        if (flesh.round[i] != round) continue;
        const float far0 = flesh.parts[i].distance(p, way);
        // Between two parts it points away from both.
        sum = sum + way * std::exp(-(std::max)(far0, -.05f) * 30.f);
        least = (std::min)(least, far0);
    }
    out = unit(sum, {0.f, 0.f, 1.f});
    return least < 1.e8f ? least : .03f;
}
// The nearest places of one kind. What the fifth one would get is taken off,
// so nothing jumps where the fourth one changes.
inline Grip gripAt(const std::vector<Place>& places, const std::vector<int>& of, Vec p)
{
    std::array<std::pair<float, int>, 5> best;
    best.fill({1.e9f, -1});
    for (int i : of)
    {
        const Vec d = places[i].rest - p;
        const float far0 = dot(d, d);
        if (far0 >= best[4].first) continue;
        int k = 4;
        while (k > 0 && best[k-1].first > far0) { best[k] = best[k-1]; --k; }
        best[k] = {far0, i};
    }
    Grip grip;
    if (best[0].second < 0) return grip;
    const float last = best[4].second >= 0 ? std::sqrt(best[4].first) : std::sqrt(best[0].first) * 4.f + .05f;
    float all = 0.f;
    for (int k = 0; k < 4 && best[k].second >= 0; ++k)
    {
        const float part = (std::max)(0.f, 1.f - std::sqrt(best[k].first) / (std::max)(last, 1.e-5f));
        grip.node[k] = best[k].second;
        grip.share[k] = part * part;
        all += part * part;
    }
    if (all < 1.e-9f) { grip.share = {1.f, 0.f, 0.f, 0.f}; return grip; }
    for (float& s : grip.share) s /= all;
    return grip;
}
// Whether it goes all the way round an arm, and not only over it: a sleeve has
// cloth under the upper arm. What a cape drapes over the arms is open there.
inline bool sleeved(const Cut& cut)
{
    for (const int arm : {LeftArm, RightArm})
    {
        // The straight line from the shoulder on, as arms are modelled.
        const Part* upper = nullptr;
        for (std::size_t i = 0; i < cut.flesh.parts.size() && !upper; ++i) if (cut.flesh.round[i] == arm) upper = &cut.flesh.parts[i];
        if (!upper || upper->ra <= 0.f) continue;
        const Vec along = upper->b - upper->a;
        const float size = dot(along, along);
        if (size < 1.e-6f) continue;
        const Vec side = unit(cross(along, {0.f, 1.f, 0.f}), {0.f, 0.f, 1.f}), up = unit(cross(side, along));
        std::array<std::array<int, 8>, 4> seen{};
        std::array<int, 4> under{};
        for (std::size_t i = 0; i < cut.mesh.points.size(); ++i)
        {
            if (i < cut.limbs.size() && (arm == LeftArm ? cut.limbs[i].left : cut.limbs[i].right) < .3f) continue;
            const Vec from = cut.mesh.points[i] - upper->a;
            const float t = dot(from, along) / size;
            if (t < .5f || t >= 1.3f) continue;
            const Vec off = from - along * t;
            if (dot(off, off) > .13f * .13f) continue;
            if (std::abs(dot(off, side)) < .035f && dot(off, up) < -.005f) ++under[std::size_t((t - .5f) * 5.f)];
            ++seen[std::size_t((t - .5f) * 5.f)][std::size_t(std::clamp(int((std::atan2(dot(off, side), dot(off, up)) / 6.2831853f + .5f) * 8.f), 0, 7))];
        }
        int rings = 0;
        for (const auto& ring : seen) rings += std::count_if(ring.begin(), ring.end(), [](int n) { return n > 0; }) >= 7;
        if (rings >= 2 && under[0] > 1 && under[1] > 1) return true;
    }
    return false;
}
}

inline Garment findGarment(const Cut& cut, const std::atomic<bool>* stop = nullptr)
{
    using namespace garment;
    Garment made;
    const auto& mesh = cut.mesh;
    Drop drop;
    drop.from = cut.from;
    drop.neck = cut.neck;
    {
        drop.cape = cut.cape;
        drop.sleeves = !cut.cape && (drop.from == 0 || !cut.limbs.empty()) && sleeved(cut);
        const auto arms = std::count_if(cut.limbs.begin(), cut.limbs.end(), [](const Limbs& on) { return on.left + on.right > .5f; });
        drop.over = !drop.sleeves && std::size_t(arms) * 12 > cut.limbs.size() && !cut.limbs.empty();
        for (std::size_t i = 0; i < cut.flesh.parts.size(); ++i)
        {
            const Part& one = cut.flesh.parts[i];
            if (cut.flesh.round[i] == Trunk && one.ra <= 0.f && one.ball.centre.y > mesh.waist && one.ball.centre.y < cut.neck - .04f) drop.chest.push_back(one.ball);
        }
    }
    made.rig = findCloth(mesh, stop, drop);
    // A cape is nowhere a sleeve, also where it follows the arms.
    const bool cape = made.cape = !drop.sleeves && !made.rig.problem && (cut.cape || made.rig.net.high || drop.over);
    made.rig.net.cape = cape;
    const int count = int(mesh.points.size());
    const auto stopped = [stop] { return stop && *stop; };
    if (!count || mesh.body.empty() || stopped()) return made;
    const bool hangs = !made.rig.problem;
    if (!hangs) for (auto& hook : made.rig.hooks) hook.column = -1;
    if (!hangs) made.rig.net.there.fill(false);
    made.grips.assign(count, {});

    // The net hangs from the places above it, so nothing shows where they meet.
    std::vector<std::uint8_t> round(count, Trunk);
    std::vector<int> rest;               // the points it is about
    for (int i = 0; i < count; ++i)
    {
        const Vec p = mesh.points[i];
        if (!cut.limbs.empty())
        {
            const Limbs& on = cut.limbs[i];
            if (!cape && (on.left > .5f || on.right > .5f)) round[i] = on.left > on.right ? LeftArm : RightArm;
            else if (made.rig.hooks[i].column < 0 && on.leftLeg + on.rightLeg > .5f && p.y < mesh.waist) round[i] = on.leftLeg > on.rightLeg ? LeftLeg : RightLeg;
        }
        if (round[i] != Trunk) made.rig.hooks[i].column = -1; // A cuff beside the hips is no skirt.
        if (made.rig.hooks[i].column < 0) rest.push_back(i);
    }

    // Strings hang by themselves: short, thin and away from the cloth. A zip
    // lies flat on it and is part of it.
    std::vector<int> piece(count);
    std::iota(piece.begin(), piece.end(), 0);
    {
        const auto root = [&piece](int i) { while (piece[i] != i) i = piece[i] = piece[piece[i]]; return i; };
        std::unordered_map<std::uint64_t, int> seen;
        seen.reserve(std::size_t(count));
        for (int i = 0; i < count; ++i)
        {
            const auto cell = [](float v) { return std::uint64_t(std::int64_t(std::lround(v * 5000.f)) & 0x1FFFFF); };
            const Vec p = mesh.points[i];
            const auto [it, fresh] = seen.try_emplace(cell(p.x) << 42 | cell(p.y) << 21 | cell(p.z), i);
            if (!fresh) piece[root(i)] = root(it->second);
        }
        for (std::size_t t = 0; t + 2 < mesh.triangles.size(); t += 3)
        {
            const int a = root(int(mesh.triangles[t]));
            piece[root(int(mesh.triangles[t+1]))] = a;
            piece[root(int(mesh.triangles[t+2]))] = a;
        }
        for (int i = 0; i < count; ++i) piece[i] = root(i);
    }
    if (stopped()) return made;
    struct Thing { Vec low{1.e9f, 1.e9f, 1.e9f}, high{-1.e9f, -1.e9f, -1.e9f}; std::vector<int> points; bool arm = false; };
    std::unordered_map<int, Thing> things;
    for (int i = 0; i < count; ++i)
    {
        Thing& one = things[piece[i]];
        const Vec p = mesh.points[i];
        one.low = {(std::min)(one.low.x, p.x), (std::min)(one.low.y, p.y), (std::min)(one.low.z, p.z)};
        one.high = {(std::max)(one.high.x, p.x), (std::max)(one.high.y, p.y), (std::max)(one.high.z, p.z)};
        one.arm = one.arm || round[i] == LeftArm || round[i] == RightArm;
        one.points.push_back(i);
    }
    std::vector<const Thing*> strings;
    {
        Cells cells(.03f);
        std::vector<const Thing*> maybe;
        for (const auto& [id, one] : things)
        {
            const Vec size = one.high - one.low;
            const float wide = (std::max)(size.x, size.z);
            if (one.points.size() >= 8 && !one.arm && size.y > .06f && size.y < .34f && wide < size.y * .45f && wide < .06f && one.high.y > mesh.waist - .05f) maybe.push_back(&one);
            else for (int i : one.points) cells.add(mesh.points[i], i);
        }
        for (const auto* one : maybe)
        {
            float sum = 0.f;
            int seen = 0;
            const std::size_t skip = (std::max)(std::size_t(1), one->points.size() / 60);
            for (std::size_t k = 0; k < one->points.size(); k += skip)
            {
                const Vec p = mesh.points[one->points[k]];
                if (p.y > (one->low.y + one->high.y) * .5f) continue;
                float least = .03f;
                cells.near0(p, [&](int i) { least = (std::min)(least, length(mesh.points[i] - p)); });
                sum += least;
                ++seen;
            }
            if (seen && sum / float(seen) > .0065f && strings.size() < 6) strings.push_back(one);
        }
        // The same order every time, however they were stored.
        std::sort(strings.begin(), strings.end(), [](const Thing* a, const Thing* b) { return a->points.front() < b->points.front(); });
        for (const auto* one : strings) for (int i : one->points) round[i] = String;
    }

    // Pants: where the seat meets a leg it holds both, as a shoulder does.
    std::array<int, 2> legPoints{};
    for (int i : rest) if (round[i] == LeftLeg || round[i] == RightLeg) ++legPoints[std::size_t(round[i] - LeftLeg)];
    const bool trousers = legPoints[0] >= 12 || legPoints[1] >= 12;

    // Spread over each limb, nearer together where there is less of it.
    std::array<std::vector<int>, rounds> of;
    for (int r = 0; r < rounds; ++r)
    {
        std::vector<int> mine;
        for (int i : rest) if (round[i] == r) mine.push_back(i);
        if (mine.size() < 12) continue;
        const std::size_t most = r == Trunk ? 170 : 72;
        std::vector<int> picked;
        for (float apart = r == Trunk ? .05f : .04f; ; apart *= 1.12f)
        {
            picked.clear();
            Cells cells(apart);
            for (int i : mine)
            {
                const Vec p = mesh.points[i];
                bool room = true;
                cells.near0(p, [&](int other) { const Vec d = mesh.points[other] - p; room = room && dot(d, d) >= apart * apart; });
                if (!room) continue;
                cells.add(p, i);
                picked.push_back(i);
                if (picked.size() > most) break;
            }
            if (picked.size() <= most) break;
            if (stopped()) return made;
        }
        for (int i : picked)
        {
            of[r].push_back(int(made.places.size()));
            Place& one = made.places.emplace_back();
            one.rest = mesh.points[i];
            one.round = std::uint8_t(r);
        }
        // To the middle of what is nearest, so an outer and an inner layer share it.
        std::vector<Vec> sum(of[r].size());
        std::vector<float> weight(of[r].size(), 0.f);
        const std::size_t skip = (std::max)(std::size_t(1), mine.size() / 20000);
        for (std::size_t m = 0; m < mine.size(); m += skip)
        {
            const Vec p = mesh.points[mine[m]];
            float least = 1.e9f;
            std::size_t best = 0;
            for (std::size_t k = 0; k < of[r].size(); ++k)
            {
                const Vec d = made.places[of[r][k]].rest - p;
                if (dot(d, d) < least) { least = dot(d, d); best = k; }
            }
            sum[best] = sum[best] + p;
            weight[best] += 1.f;
        }
        for (std::size_t k = 0; k < of[r].size(); ++k) if (weight[k] > 0.f) made.places[of[r][k]].rest = sum[k] * (1.f / weight[k]);

        // How much room it has, against where it lies closest.
        std::vector<float> gaps;
        for (int k : of[r])
        {
            Place& one = made.places[k];
            one.slack = outside(cut.flesh, r, one.rest, one.out);
            gaps.push_back(one.slack);
        }
        const auto close = gaps.begin() + std::ptrdiff_t(gaps.size() / 8);
        std::nth_element(gaps.begin(), close, gaps.end());
        // Bodies are rounder than what is measured. A sleeve that is wide all along
        // is still a wide sleeve.
        const float skin = std::clamp(*close, -.04f, r == Trunk ? .02f : .012f);
        // What each place is sewn to: the limbs' share of a trunk, its own of a limb.
        std::vector<float> arm(of[r].size(), r == Trunk ? 0.f : 1.f), seen(of[r].size(), 0.f), head(of[r].size(), 0.f);
        if (!cut.limbs.empty())
            for (std::size_t m = 0; m < mine.size(); m += skip)
            {
                const Vec p = mesh.points[mine[m]];
                float least = 1.e9f;
                std::size_t best = 0;
                for (std::size_t k = 0; k < of[r].size(); ++k)
                {
                    const Vec d = made.places[of[r][k]].rest - p;
                    if (dot(d, d) < least) { least = dot(d, d); best = k; }
                }
                const Limbs& on = cut.limbs[mine[m]];
                const float own = r == LeftArm ? on.left : r == RightArm ? on.right : r == LeftLeg ? on.leftLeg : on.rightLeg;
                arm[best] = r == Trunk ? (std::max)(arm[best], on.left + on.right + (trousers ? on.leftLeg + on.rightLeg : 0.f)) : (std::min)(arm[best], own);
                head[best] += on.head;
                seen[best] += 1.f;
            }
        for (std::size_t n = 0; n < of[r].size(); ++n)
        {
            Place& one = made.places[of[r][n]];
            one.slack = (std::max)(0.f, one.slack - skin);
            // A close top over a full chest is not loose.
            const float full = r == Trunk ? .018f * smooth(.2f, .6f, one.out.z) * smooth(cut.neck - .38f, cut.neck - .3f, one.rest.y) * (1.f - smooth(cut.neck - .16f, cut.neck - .08f, one.rest.y)) : 0.f;
            one.loose = smooth(.002f + full, .028f + full, one.slack);
            if (r == Trunk)
            {
                const float share = seen[n] > 0.f ? head[n] / seen[n] : 0.f;
                // A collar, a hood that is up, or one that lies on the back.
                one.hood = std::clamp((std::max)({smooth(cut.neck - .05f, cut.neck + .03f, one.rest.y), share * 1.6f,
                    smooth(.035f, .075f, one.slack) * smooth(cut.neck - .3f, cut.neck - .14f, one.rest.y) * smooth(.2f, .6f, -one.out.z)}), 0.f, 1.f);
                // It hangs from the shoulders.
                const float on = smooth(.3f, .75f, one.out.y) * smooth(cut.neck - .26f, cut.neck - .12f, one.rest.y) * (1.f - smooth(.03f, .07f, one.slack));
                one.held = (1.f - on) * (1.f - smooth(.12f, .5f, arm[n]));
            }
            else if (!cut.limbs.empty()) one.held = smooth(.5f, .96f, arm[n]);
            if (one.hood > .5f) made.has[Hood] = true;
        }
        if (r == Trunk) made.has[Body] = true;
        else made.has[r <= RightArm ? Sleeves : Legs] = true;
        // Who pulls on whom.
        for (int k : of[r])
        {
            std::vector<std::pair<float, int>> by;
            for (int other : of[r]) if (other != k) { const float d = length(made.places[other].rest - made.places[k].rest); if (d < .14f) by.push_back({d, other}); }
            const std::size_t some = (std::min)(by.size(), std::size_t(8));
            std::partial_sort(by.begin(), by.begin() + std::ptrdiff_t(some), by.end());
            for (std::size_t b = 0; b < some; ++b) made.places[k].beside[b] = by[b].second;
        }
        for (std::size_t m = 0; m < mine.size(); ++m)
        {
            if ((m & 0xFFF) == 0 && stopped()) return made;
            made.grips[mine[m]] = gripAt(made.places, of[r], mesh.points[mine[m]]);
        }
    }
    if (made.places.empty()) return made;
    if (hangs && !of[Trunk].empty())
        for (int c = 0; c < around; ++c) if (made.rig.net.there[c]) made.carry[c] = gripAt(made.places, of[Trunk], made.rig.net.rest[at(c, 0)]);
    for (const auto* one : strings)
    {
        if (of[Trunk].empty()) continue;
        const float tall = one->high.y - one->low.y;
        const int steps = std::clamp(int(tall / .035f) + 1, 3, 8), first = int(made.places.size());
        std::vector<Vec> sum(steps);
        std::vector<float> weight(steps, 0.f);
        const auto level = [&](Vec p) { return (one->high.y - p.y) / tall * float(steps - 1); };
        for (int i : one->points)
        {
            const int l = std::clamp(int(level(mesh.points[i]) + .5f), 0, steps - 1);
            sum[l] = sum[l] + mesh.points[i];
            weight[l] += 1.f;
        }
        for (int l = 0; l < steps; ++l)
        {
            Place& here = made.places.emplace_back();
            here.round = String;
            here.rest = weight[l] > 0.f ? sum[l] * (1.f / weight[l]) : l ? made.places[first + l - 1].rest : mix(one->low, one->high, .5f);
            here.rest.y = one->high.y - tall * float(l) / float(steps - 1);
            here.along = tall * float(l) / float(steps - 1);
            here.loose = 1.f;
            here.held = l ? 1.f : 0.f;
            outside(cut.flesh, Trunk, here.rest, here.out);
            here.tied = gripAt(made.places, of[Trunk], Vec{here.rest.x, one->high.y, here.rest.z});
            if (l) here.beside[0] = first + l - 1;
            if (l + 1 < steps) here.beside[1] = first + l + 1;
        }
        for (int i : one->points)
        {
            const float l = std::clamp(level(mesh.points[i]), 0.f, float(steps - 1));
            const int a = (std::min)(int(l), steps - 2);
            Grip& grip = made.grips[i];
            grip = {};
            grip.node[0] = first + a;
            grip.node[1] = first + a + 1;
            grip.share[0] = 1.f - (l - float(a));
            grip.share[1] = l - float(a);
            made.rig.hooks[i].column = -1;
        }
        made.has[Strings] = true;
    }
    made.has[Tails] = hangs;
    if (!hangs && !made.places.empty()) made.rig.problem = nullptr;
    return made;
}

// How free one place is, with what was chosen and painted.
inline float freedom(const Place& one, const Settings& set)
{
    const auto chosen = [&set](int area) { const float v = set.areas[area]; return (std::isfinite(v) ? std::clamp(v, 0.f, 100.f) : usualArea) * .02f; };
    const float by = one.round == String ? chosen(Strings) : one.round >= LeftLeg ? chosen(Legs) : one.round >= LeftArm ? chosen(Sleeves)
        : chosen(Body) + (chosen(Hood) - chosen(Body)) * one.hood;
    // Up to the middle as it was made. Past it even close parts come loose.
    const float made = by <= 1.f ? one.loose * by : one.loose + (1.f - one.loose) * (by - 1.f) * .85f;
    return painted(set, one.rest, made * one.held);
}

class Loose
{
public:
    void reset(const std::vector<Place>& places)
    {
        mPlaces = places;
        mRest.clear();
        for (const auto& one : mPlaces) mRest.push_back(one.rest);
        mFrom = mAt = mRest;
        mSpeed.assign(mRest.size(), {});
        mDown.assign(mRest.size(), {0.f, -1.f, 0.f});
        mOut.clear();
        for (const auto& one : mPlaces) mOut.push_back(one.out);
        mFree.clear();
        mClock = 0.f;
        mRested = true;
        mGrabNode = -1;
    }
    bool ready() const { return !mPlaces.empty(); }
    bool rested() const { return mRested; }
    const std::vector<Vec>& points() const { return mAt; }
    const std::vector<Vec>& rest() const { return mRest; }
    const std::vector<Place>& places() const { return mPlaces; }
    // For what is drawn over it while it is edited.
    const std::vector<float>& free(const Settings& set) { loosen(set); return mFree; }
    void still()
    {
        mAt = mFrom = mRest;
        std::fill(mSpeed.begin(), mSpeed.end(), Vec{});
        mRested = true;
    }
    // Another level of detail: each place goes on as the nearest old one.
    void follow(const Loose& old)
    {
        if (old.mPlaces.empty()) return;
        for (std::size_t i = 0; i < mPlaces.size(); ++i)
        {
            float least = 1.e9f;
            std::size_t best = 0;
            for (std::size_t k = 0; k < old.mPlaces.size(); ++k)
            {
                const Vec d = old.mPlaces[k].rest - mPlaces[i].rest;
                const float far0 = dot(d, d) + (old.mPlaces[k].round == mPlaces[i].round ? 0.f : 1.f);
                if (far0 < least) { least = far0; best = k; }
            }
            mAt[i] = mRest[i] + old.mAt[best] - old.mRest[best];
            mSpeed[i] = old.mSpeed[best];
        }
        mClock = old.mClock;
        mRested = old.mRested;
    }
    // Where the body takes every place this frame, with which way was down for
    // it and which way is out.
    void fit(const std::vector<Vec>& rest, const std::vector<Vec>& down, const std::vector<Vec>& out)
    {
        if (rest.size() != mRest.size() || down.size() != mRest.size() || out.size() != mRest.size()) return;
        for (std::size_t i = 0; i < rest.size(); ++i) if (!whole(rest[i]) || !whole(down[i]) || !whole(out[i])) return;
        if (mRested) mAt = mFrom = rest;
        mRest = rest;
        mDown = down;
        mOut = out;
    }

    void step(float seconds, const Moved& moved, const Air& air, const Settings& set, Fabric fabric, const Grab& grab = {}, float speed = 1.f)
    {
        const std::size_t count = mPlaces.size();
        if (!count || !(seconds > 0.f) || seconds > .25f || !whole(moved.kick) || !whole(air.wind) || !whole(moved.down)) { mFrom = mRest; return; }
        loosen(set);
        if (grab.node != mGrabNode)
        {
            mGrabNode = grab.node;
            mGrabbed.clear();
            if (grab.node >= 0 && grab.node < int(count))
                for (std::size_t i = 0; i < count; ++i)
                {
                    const float far0 = length(mAt[i] - mAt[grab.node]);
                    if (far0 < .12f && mPlaces[i].round == mPlaces[grab.node].round) mGrabbed.push_back({int(i), 1.f - .85f * far0 / .12f, mAt[i] - mAt[grab.node]});
                }
        }
        // Turned under it, it stays behind. Most of the air turns along.
        for (std::size_t i = 0; i < count; ++i)
        {
            mAt[i] = mix(mAt[i], moved.turn.turn(mAt[i]), .6f);
            mSpeed[i] = moved.turn.turn(mSpeed[i]) - moved.kick;
        }
        const auto& kind = nature(fabric);
        const auto part = [](float v, float usual) { return (std::isfinite(v) ? std::clamp(v, 0.f, 100.f) : usual) * .01f; };
        const float wet = std::clamp(air.wet, 0.f, 1.f), grams = part(set.weight, 40.f) * (1.f + wet * .9f), stiff = part(set.stiff, 40.f);
        const float settle = part(set.settle, 40.f), amount = part(set.amount, 70.f), light = 1.f / (.5f + grams * 1.1f);
        const float catching = part(set.wind, 45.f) * light * (1.f - .55f * wet) * (.35f + .9f * amount);
        const float turns = 6.2831853f * (.62f + 1.5f * stiff + .55f * (1.f - grams)), pull = turns * turns, drag = 2.f * turns * (.11f + .42f * settle + .08f * wet);
        const float bend = std::clamp(.12f + kind.bend * (.35f + 1.2f * stiff), .05f, .9f), blow = length(air.wind);
        const float time = (std::min)(seconds, .09f) * (std::isfinite(speed) ? std::clamp(speed, .4f, 2.5f) : 1.f);
        const int steps = std::clamp(int(std::ceil(time * 70.f)), 1, 10);
        const float h = time / float(steps);
        mBefore = mAt;
        mSpare.resize(count);
        for (int s = 0; s < steps; ++s)
        {
            mClock += h;
            const float to = float(s + 1) / float(steps);
            for (std::size_t i = 0; i < count; ++i)
            {
                const Place& one = mPlaces[i];
                Vec home = mix(mFrom[i], mRest[i], to);
                if (one.round == String) home = home + along(one.tied, to);
                mBefore[i] = mAt[i];
                const float free = mFree[i];
                if (free <= 0.f) { mAt[i] = home; mSpeed[i] = {}; continue; }
                const Vec off = mAt[i] - home, goes = (mRest[i] - mFrom[i]) * (1.f / time);
                const bool string = one.round == String;
                const float holds = string ? 9.81f / (std::max)(.05f, one.along + .03f) + 6.f * stiff : pull * (1.3f - .3f * free);
                const float slows = string ? 2.2f + 5.f * settle : drag;
                Vec push = off * -holds - (mSpeed[i] - goes) * slows;
                // Held out sideways a sleeve sags. It does not slide along the arm.
                const Vec sinks = moved.down - mDown[i];
                push = push + (string ? sinks * 9.81f : mOut[i] * (dot(sinks, mOut[i]) * 5.f * free));
                if (blow > .02f)
                {
                    const Vec past = air.wind - mSpeed[i];
                    const float wave = mClock * (5.f + blow * .8f) - one.rest.y * 13.f + one.rest.x * 9.f;
                    const float rip = std::sin(wave) * .55f + std::sin(wave * 1.43f + one.rest.z * 17.f) * .45f;
                    const float force = (std::min)(catching * (1.4f + .22f * length(past) + 1.2f * std::exp(-length(past) * .4f)) * free, .4f / h);
                    push = push + mOut[i] * ((dot(past, mOut[i]) * .6f + rip * blow * (.35f + kind.flutter)) * force) + past * (force * (string ? .8f : .25f));
                }
                mSpeed[i] = mSpeed[i] + push * h;
                mAt[i] = mAt[i] + mSpeed[i] * h;
            }
            for (const auto& held : mGrabbed)
                mAt[held.node] = mAt[held.node] + (grab.to + held.off - mAt[held.node]) * ((1.f - std::pow(.8f, h * 120.f)) * held.share * (std::min)(1.f, mFree[held.node] * 3.f));
            // Cloth takes its neighbours along.
            const float much = 1.f - std::pow(1.f - bend, h * 60.f);
            for (std::size_t i = 0; i < count; ++i) mSpare[i] = mAt[i] - mix(mFrom[i], mRest[i], to);
            for (std::size_t i = 0; i < count; ++i)
            {
                const Place& one = mPlaces[i];
                if (mFree[i] <= 0.f) { mSpare[i] = one.round == String ? along(one.tied, to) : Vec{}; continue; }
                Vec sum;
                int found = 0;
                for (int other : one.beside) if (other >= 0) { sum = sum + mSpare[other]; ++found; }
                const bool string = one.round == String;
                Vec off = mSpare[i];
                if (found) off = off + (sum * (1.f / float(found)) - off) * (string ? much * .35f : much);
                const Vec carried = string ? along(one.tied, to) : Vec{};
                off = off - carried;
                // It goes as far as its slack. Towards the body there is little of it.
                const float most = string ? one.along * (.16f + .50f * amount) * mFree[i] : (.006f + (.018f + .06f * amount) * mFree[i]) * (std::min)(1.f, mFree[i] * 6.f);
                const float far0 = length(off);
                if (far0 > most) off = off * (most / far0);
                const float in = dot(off, mOut[i]), room = -(string ? .002f : (std::min)(one.slack * .3f, .014f));
                if (in < room) off = off + mOut[i] * (room - in);
                mSpare[i] = carried + off;
            }
            // It hardly stretches: two places next to each other stay together.
            for (int again = 0; again < 2; ++again)
                for (std::size_t i = 0; i < count; ++i)
                {
                    const Place& one = mPlaces[i];
                    if (one.round == String) continue;
                    for (int other : one.beside)
                    {
                        if (other <= int(i)) continue;
                        const float p = mFree[i], q = mFree[other], all = p + q;
                        if (all <= 0.f) continue;
                        const Vec d = mSpare[other] - mSpare[i], arm = mPlaces[other].rest - one.rest;
                        const float most = dot(arm, arm) * (.3f * .3f), far0 = dot(d, d);
                        if (far0 <= most) continue;
                        const Vec e = d * ((1.f - std::sqrt(most / far0)) / all);
                        mSpare[i] = mSpare[i] + e * p;
                        mSpare[other] = mSpare[other] - e * q;
                    }
                }
            for (std::size_t i = 0; i < count; ++i)
            {
                const Vec home = mix(mFrom[i], mRest[i], to);
                mAt[i] = home + mSpare[i];
                const int last = mPlaces[i].beside[0];
                if (mPlaces[i].round != String || mPlaces[i].along <= 0.f || mFree[i] <= 0.f) continue;
                // A string swings round, it does not get longer.
                const Vec way = mAt[i] - mAt[last];
                mAt[i] = mAt[last] + unit(way, {0.f, -1.f, 0.f}) * length(home - mix(mFrom[last], mRest[last], to));
            }
            for (std::size_t i = 0; i < count; ++i)
            {
                if (mFree[i] <= 0.f) continue;
                const Vec went = (mAt[i] - mBefore[i]) * (1.f / h);
                const float size = length(went);
                mSpeed[i] = size > 6.f ? went * (6.f / size) : went;
            }
        }
        mFrom = mRest;
        mRested = true;
        for (std::size_t i = 0; i < count; ++i)
        {
            const Vec off = mAt[i] - mRest[i];
            if (!whole(mAt[i]) || dot(off, off) > 1.f) { still(); return; }
            if (dot(off, off) > 2.5e-9f) mRested = false;
        }
    }
    // How far a grip is from where it was fitted.
    Vec moved(const Grip& grip) const { return along(grip, 1.f); }
    // How one place has moved, with the little it is tilted by its neighbours.
    Frame bend(std::size_t i) const
    {
        const Vec off = mAt[i] - mRest[i];
        Vec turn;
        float sum = 1.e-5f;
        for (int other : mPlaces[i].beside)
        {
            if (other < 0) continue;
            const Vec arm = mRest[other] - mRest[i];
            turn = turn + cross(arm, mAt[other] - mRest[other] - off);
            sum += dot(arm, arm);
        }
        turn = turn * ((mPlaces[i].round == String ? 1.f : 1.5f) / sum);
        const float size = length(turn);
        if (size > .5f) turn = turn * (.5f / size);
        Frame out{{1.f, turn.z, -turn.y}, {-turn.z, 1.f, turn.x}, {turn.y, -turn.x, 1.f}, {}};
        out.o = mAt[i] - out.turn(mRest[i]);
        return out;
    }

private:
    struct Held { int node; float share; Vec off; };
    std::vector<Place> mPlaces;
    std::vector<Vec> mRest, mFrom, mAt, mBefore, mSpeed, mDown, mOut, mSpare;
    std::vector<float> mFree;
    std::vector<Held> mGrabbed;
    std::array<float, areas> mAreas{};
    std::vector<Spot> mPaint;
    int mGrabNode = -1;
    float mClock = 0.f;
    bool mRested = true;

    Vec along(const Grip& grip, float to) const
    {
        Vec sum;
        for (int k = 0; k < 4; ++k) if (grip.node[k] >= 0) sum = sum + (mAt[grip.node[k]] - mix(mFrom[grip.node[k]], mRest[grip.node[k]], to)) * grip.share[k];
        return sum;
    }
    void loosen(const Settings& set)
    {
        if (mFree.size() == mPlaces.size() && mAreas == set.areas && mPaint == set.paint) return;
        mAreas = set.areas;
        mPaint = set.paint;
        mFree.clear();
        for (const auto& one : mPlaces) mFree.push_back(freedom(one, set));
    }
};
}
