// SPDX-License-Identifier: LGPL-2.1-only
// Included by llrptopbar.cpp. The sign for a place you have just come to, in
// the Signature themes whose HUD has no wall, page or stage of its own to
// write it on. Each is made of what its theme is made of. They only draw:
// when one stands, and the sound it makes, belongs to the HUD that shows it.
namespace PlaceSigns
{
using AurexaProfileDraw::mix;
using SignatureRest::Arrival;
using SignatureRest::ease;
using SignatureRest::unit;

inline F32 bump(F32 v) { return std::exp(-v * v); }

// A name with the place of every letter, as large as there is room for.
struct Name
{
    const LLFontGL* font = nullptr;
    LLWString text;
    std::vector<F32> stops; // where each letter begins, and the end of the last one
    F32 size = 1.f;
    F32 wide() const { return stops.back() * size; }
    F32 middle(size_t i) const { return (stops[i] + stops[i + 1]) * .5f * size; }
};
inline Name fit(const LLFontGL* font, const std::string& words, F32 room, F32 full = 1.f, F32 least = .6f)
{
    Name n{font, utf8str_to_wstring(words), {}, full};
    const auto measure = [&]
    {
        n.stops.assign(1, 0.f);
        for (size_t i = 1; i <= n.text.size(); ++i) n.stops.push_back(font->getWidthF32(wstring_to_utf8str(n.text.substr(0, i))));
    };
    measure();
    n.size = llclamp(room / llmax(1.f, n.stops.back()), least, full);
    if (n.wide() > room + .5f)
    {
        const LLWString more(1, llwchar(0x2026));
        const F32 dots = font->getWidthF32(wstring_to_utf8str(more));
        size_t keep = n.text.size();
        while (keep > 1 && (n.stops[keep] + dots) * n.size > room) --keep;
        n.text = n.text.substr(0, keep) + more;
        measure();
    }
    return n;
}
// One letter by its middle. Letters that turn or grow need a filtered font.
inline void letter(const Name& n, size_t i, F32 x, F32 y, const LLColor4& ink, F32 turn = 0.f, F32 scaleX = 1.f, F32 scaleY = 1.f)
{
    if (ink.mV[VALPHA] < .004f || n.text[i] == ' ') return;
    const LLWString one = n.text.substr(i, 1);
    const AurexaProfileDraw::Placed placed(x, y, turn, n.size * scaleX, n.size * scaleY, n.font->getWidthF32(wstring_to_utf8str(one)) * .5f);
    n.font->render(one, 0, 0.f, 0.f, ink, LLFontGL::LEFT, LLFontGL::VCENTER);
}
// For letters that keep still: whole sizes on whole pixels, the largest that
// fits, and only then a shorter name.
struct Line { const LLFontGL* font; LLWString text; S32 wide; };
inline Line line(const char* face, const std::string& words, F32 room, U8 style, std::initializer_list<const char*> sizes)
{
    Line one{};
    for (const char* size : sizes)
    {
        one.font = LLFontGL::getFont(LLFontDescriptor(face, size, style));
        one.text = utf8str_to_wstring(words);
        one.wide = ll_round(one.font->getWidthF32(words));
        if (F32(one.wide) <= room) return one;
    }
    one.text = fit(one.font, words, room, 1.f, 1.f).text;
    one.wide = ll_round(one.font->getWidthF32(wstring_to_utf8str(one.text)));
    return one;
}
// Over the middle of the screen when the sign has room there, else over the
// middle of what is free.
struct Spot { S32 x, wide; };
inline Spot spot(S32 middle, S32 left, S32 right, S32 most)
{
    if (2 * llmin(middle - left, right - middle) >= most) return {middle, most};
    return {(left + right) / 2, llmin(most, right - left)};
}
inline const LLFontGL* filtered(const char* face, const char* size, bool bold)
{
    return LLFontGL::getFont(LLFontDescriptor(face, size, U8(LLFontGL::FILTER_GLYPHS | (bold ? LLFontGL::BOLD : LLFontGL::NORMAL))));
}

// ---------------------------------------------------------------- MERIDIAN
// An enamel plate is let down on two chains from behind the hanging sky and
// sways until it hangs still. A star runs along its edge and lights the name.
// Draw it before the canopy. ledge is where its upper edge comes to rest.
inline void meridian(const Arrival& place, const MeridianScene::Arch& arch, F32 ledge, F32 widest, bool motion, F32 t)
{
    namespace Scene = MeridianScene;
    namespace M = AeloNativePremium::Meridian;
    if (!place.standing()) return;
    const auto& p = M::palette();
    const bool two = !place.detail.empty();
    const F32 tall = two ? 62.f : 44.f, tip = 22.f, side = tip + 18.f;
    widest = llmin(widest, 1.8f * arch.span, 640.f);
    const Name name = fit(filtered("AurexaCafe", "AeloDrift24", true), place.name, widest - 2.f * side, .96f, .58f);
    const auto* sans = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), 1.04f);
    const F32 below = two ? llmin(sans->getWidthF32(place.detail), widest - 2.f * side) : 0.f;
    const F32 half = std::ceil(llmax(118.f, llmax(name.wide(), below) * .5f + side)), hang = llmax(88.f, half * .62f);

    // Let down past its place, caught by the chains, and drawn up again.
    const F32 age = place.age - .10f, leaving = unit((age - (Arrival::stay - .85f)) / .55f);
    const F32 lipAt = F32(arch.top) - arch.drop(llmin(.96f, half / F32(arch.span)));
    const F32 travel = llmax(tall * .5f, lipAt - (ledge - tall) + 10.f);
    F32 down = 1.f, sway = 0.f, alpha = 1.f;
    if (motion)
    {
        const F32 a = llmax(0.f, age);
        down = 1.f - std::exp(-6.2f * a) * (std::cos(8.2f * a) + .756f * std::sin(8.2f * a));
        down -= leaving * leaving * (2.3f * leaving - 1.3f);
        sway = 7.f * std::exp(-2.5f * a) * std::sin(5.4f * a + .5f);
    }
    else alpha = unit(place.age / .2f) * place.fade();
    if (down < .02f || alpha < .01f) return;
    const F32 x = F32(ll_round(F32(arch.cx) + sway)), top = F32(ll_round(ledge + travel * (1.f - down))), y = top - tall * .5f;

    const F32 h = tall * .5f;
    const std::array<Scene::Point, 7> rim{{{-half, 0.f}, {-half + tip, h}, {half - tip, h}, {half, 0.f}, {half - tip, -h}, {-half + tip, -h}, {-half, 0.f}}};
    const auto face = mix(p.raised, p.face, .35f), foot = mix(p.face, p.shade, .45f);
    const auto tone = [&](F32 v) { return mix(foot, face, .5f + .5f * v / h) % alpha; };
    const auto lit = [&](F32 v) { return mix(p.rim, p.light ? mix(p.gold, p.spark, .3f) : p.spark, .18f + .62f * unit(.5f + .5f * v / h)); };
    {
        const M::Pen pen;
        // Links, face on and edge on by turns. They are fixed to the plate, so
        // the chain runs out from behind the sky as the plate comes down.
        for (const F32 s : {-1.f, 1.f})
        {
            const F32 from = x + s * hang, to = F32(arch.cx) + s * hang;
            const F32 hook = top - (hang > half - tip ? (hang - half + tip) / tip * h : 0.f), up = F32(arch.top) - arch.drop(llmin(.96f, hang / F32(arch.span))) + 8.f;
            const S32 links = llclamp(ll_round((up - hook) / 4.6f), 0, 60);
            for (S32 i = 0; i < links; ++i)
            {
                const F32 f = (F32(i) + .5f) / F32(links), lx = from + (to - from) * f, ly = hook + 3.f + (up - hook - 3.f) * f;
                const auto gold = mix(p.rim, p.light ? p.gold : p.spark, .35f + .45f * bump((f - .3f - .5f * down) / .22f)) % alpha;
                pen.line(lx + .8f, ly - 4.4f, lx + .8f, ly + .6f, Scene::dark(.16f * alpha), .8f);
                if (i % 2) pen.line(lx, ly - 2.8f, lx, ly + 2.8f, gold, .55f);
                else pen.ring(lx, ly, 1.9f, 3.1f, gold, .32f);
            }
            pen.ring(from, hook + 2.4f, 2.8f, 2.8f, mix(p.rim, p.gold, .7f) % alpha, .6f);
        }
        // Its shadow, the enamel and the setting around it.
        for (S32 k = 3; k > 0; --k)
            for (size_t i = 1; i < rim.size(); ++i)
                pen.line(x + rim[i - 1][0], y + rim[i - 1][1] - 2.2f * k, x + rim[i][0], y + rim[i][1] - 2.2f * k, Scene::dark(.11f * alpha), 1.6f + 1.1f * k);
        for (size_t i = 1; i < rim.size(); ++i)
        {
            const auto &a = rim[i - 1], &b = rim[i];
            pen.tri(x, y, tone(0.f), x + a[0], y + a[1], tone(a[1]), x + b[0], y + b[1], tone(b[1]));
        }
        const auto edge = [&](F32 in, const auto& ink, F32 wide)
        {
            const F32 w = half - in * 1.5f, v = h - in, c = tip - in * .5f;
            const std::array<Scene::Point, 7> q{{{-w, 0.f}, {-w + c, v}, {w - c, v}, {w, 0.f}, {w - c, -v}, {-w + c, -v}, {-w, 0.f}}};
            for (size_t i = 1; i < q.size(); ++i) pen.line(x + q[i - 1][0], y + q[i - 1][1], x + q[i][0], y + q[i][1], ink(q[i - 1][1]), ink(q[i][1]), wide);
        };
        edge(0.f, [&](F32 v) { return lit(v) % alpha; }, .75f);
        edge(4.5f, [&](F32 v) { return mix(face, p.rim, .55f + .2f * v / h) % (.8f * alpha); }, .22f);
        if (two) // a stroke between the name and the land it stands on
        {
            const F32 reach = half * .46f, v = y - 5.f, seen = alpha * ease((place.age - .75f) / .6f);
            pen.line(x - reach * seen, v, x - 5.f, v, p.rim % 0.f, mix(p.rim, p.gold, .4f) % (.9f * seen), .22f);
            pen.line(x + 5.f, v, x + reach * seen, v, mix(p.rim, p.gold, .4f) % (.9f * seen), p.rim % 0.f, .22f);
            pen.stone(x, v, 2.6f, (p.light ? p.gold : p.spark) % seen, p.rim % seen, p.face % 0.f);
        }
    }
    for (const F32 s : {-1.f, 1.f}) Scene::jewel(x + s * half, y, 7.5f, t, alpha);

    // The star takes its way along the upper edge. Letters it has passed keep
    // the light; the others are only cut into the enamel.
    const F32 run = motion ? (place.age - .58f) / .78f : 2.f, left = x - name.wide() * .5f, head = x - half + 2.f * half * M::soft(run);
    const F32 words = two ? y + 11.f : y;
    for (size_t i = 0; i < name.text.size(); ++i)
    {
        const F32 at = left + name.middle(i), past = run >= 1.f ? 1.f : unit((head - at) / 26.f + .5f), glow = run < 1.f && run > 0.f ? bump((head - at) / 22.f) : 0.f;
        letter(name, i, at, words, mix(mix(p.face, p.ink, .34f), mix(p.ink, p.light ? p.accent : p.spark, .9f * glow), past) % alpha);
    }
    if (two)
        print(utf8str_to_wstring(place.detail), ll_round(x), ll_round(y - 17.f), mix(p.ink, p.muted, .6f) % (alpha * ease((place.age - .95f) / .5f)), ll_round(2.f * (half - side)), 1.04f);
    if (run > 0.f && run < 1.f)
        Scene::comet([&](F32 u)
        {
            const F32 at = -half + 2.f * half * u, c = half - tip;
            return Scene::Point{x + at, y + (std::abs(at) < c ? h : h * (half - std::abs(at)) / tip)};
        }, M::soft(run), .24f, 6.5f, alpha * unit(llmin(run, 1.f - run) * 9.f));
}
// With the HUD put away only the sliver of sky is left: a star crosses it.
inline void meridianCalm(const Arrival& place, S32 cx, S32 top, S32 half, bool motion)
{
    const F32 run = (place.age - .15f) / 1.25f;
    if (!motion || !place.standing() || run <= 0.f || run >= 1.f) return;
    namespace M = AeloNativePremium::Meridian;
    MeridianScene::comet([&](F32 u)
    {
        const F32 v = 2.f * u - 1.f;
        return MeridianScene::Point{F32(cx) + v * half, F32(top) - 39.f + 37.f * v * v};
    }, M::soft(run), .30f, 7.f, unit(llmin(run, 1.f - run) * 8.f));
}

// ---------------------------------------------------------------- TRACE
// The editor gets one more line, with the land as its comment. A scan line
// draws the strip open, the caret types, and in the end it selects what it
// wrote and deletes it. Row counts the places of this visit.
inline void trace(const Arrival& place, S32 cx, S32 top, S32 widest, S32 row, const LLColor4& signal, bool motion)
{
    namespace Style = AeloNativePremium::TraceStyle;
    using AeloAppearance::rgb;
    if (!place.standing() || widest < 120) return;
    const auto ink = rgb(0xEAFFF5), comment = rgb(0x9BA8B7), violet = rgb(0xC5A4FF), orange = rgb(0xFFB889), blue = rgb(0x83CCFF), rose = rgb(0xFF89BD);
    const LLWString before = utf8str_to_wstring("world.arrive(\""), after = utf8str_to_wstring("\")"), slashes = utf8str_to_wstring("// ");
    const bool two = !place.detail.empty();
    // Letters keep to whole pixels: a long name takes the next smaller size.
    const S32 gutter = 42, room = widest - gutter - 34;
    const auto wide = [](const LLFontGL* font, const LLWString& text) { return F32(ll_round(font->getWidthF32(wstring_to_utf8str(text)))); };
    const auto* big = line("Monospace", wstring_to_utf8str(before + after) + place.name, F32(room), LLFontGL::NORMAL, {"AeloDrift24", "AeloDrift20", "AeloDrift16"}).font;
    const auto* fine = LLFontGL::getFont(LLFontDescriptor("Monospace", "AeloDrift16", LLFontGL::NORMAL));
    const LLWString name = fit(big, place.name, F32(room) - wide(big, before + after), 1.f, 1.f).text;
    const LLWString land = two ? fit(fine, place.detail, F32(room) - wide(fine, slashes), 1.f, 1.f).text : LLWString();
    const LLWString code = before + name + after, note = slashes + land;
    const S32 width = llmax(230, gutter + 34 + ll_round(llmax(wide(big, code), two ? wide(fine, note) : 0.f))), tall = two ? 64 : 42;

    const F32 age = place.age, leave = Arrival::stay - age;
    const S32 letters = S32(code.size()), all = letters + (two ? S32(note.size()) : 0);
    const F32 begin = .34f, took = llmin(1.15f, .034f * F32(all)), typed = motion ? unit((age - begin) / took) : 1.f;
    const S32 shown = ll_round(typed * F32(all));
    const F32 marked = motion ? ease((.98f - leave) / .24f) : 0.f; // from the end back to the start
    const bool deleted = motion && leave < .66f;
    const F32 across = motion ? ease(age / .20f) * ease(leave / .26f) : 1.f;
    const F32 open = motion ? ease((age - .13f) / .24f) * ease((leave - .20f) / .30f) : 1.f;
    const F32 alpha = motion ? 1.f : unit(age / .2f) * place.fade();
    if (across < .01f || alpha < .01f) return;
    const S32 half = llmax(2, ll_round(F32(width) * .5f * across)), middle = top - tall / 2, up = llmax(1, ll_round(F32(tall) * .5f * open));
    const LLRect strip(cx - half, middle + up, cx + half, middle - up);
    const bool flat = open < .12f;

    // Torn scan lines trail the edges while they move.
    const F32 tear = motion ? std::sin(F_PI * open) : 0.f;
    const auto slice = [&](S32 i, S32 edge)
    {
        const F32 a = SignatureRest::chance(i, S32(age * 30.f)), b = SignatureRest::chance(i + 40, S32(age * 30.f));
        const S32 x = strip.mLeft - 12 + ll_round(a * F32(strip.getWidth() - 20)), y = edge + (i % 5) - 2;
        gl_rect_2d(x, y + 1, x + 10 + ll_round(44.f * b), y, (i % 3 ? i % 3 == 1 ? signal : blue : rose) % (tear * (.35f + .5f * b)));
    };
    if (flat) gl_rect_2d(strip, signal % alpha);
    else
    {
        for (S32 k = 3; k > 0; --k) Style::plate(LLRect(strip.mLeft - k, strip.mTop, strip.mRight + k, strip.mBottom - 2 * k), LLColor4(0.f, 0.f, 0.f, .13f * alpha), LLColor4(0.f, 0.f, 0.f, .13f * alpha), 1.f);
        Style::plate(strip, mix(rgb(0x30363E), signal, .25f + .75f * (1.f - open)), AeloAppearance::traceSurface(false), alpha);
        if (motion && open < .99f)
            for (const S32 y : {strip.mTop, strip.mBottom + 1}) gl_rect_2d(strip.mLeft + 5, y, strip.mRight - 5, y - 1, signal % (1.f - open));
    }
    if (tear > .05f) for (S32 i = 0; i < 12; ++i) slice(i, i % 2 ? strip.mTop : strip.mBottom);
    if (flat) return;

    const LLLocalClipRect inside(strip);
    const S32 left = cx - width / 2, first = two ? middle + 13 : middle, second = middle - 15, x = left + gutter + 14;
    // The margin: a line that has been added, and where it stands in the file.
    gl_rect_2d(left + 1, middle + tall / 2 - 8, left + 4, middle - tall / 2 + 8, signal % (alpha * open));
    gl_rect_2d(left + gutter, middle + tall / 2 - 1, left + gutter + 1, middle - tall / 2 + 1, rgb(0x30363E) % alpha);
    const auto number = [&](S32 n, S32 y) { fine->render(utf8str_to_wstring(std::to_string(n)), 0, F32(left + gutter - 9), F32(y), comment % (.8f * alpha), LLFontGL::RIGHT, LLFontGL::VCENTER); };
    number(row, first);
    if (two) number(row + 1, second);

    S32 caretX = x, caretY = first, caretTall = 10;
    struct Run { S32 to; LLColor4 ink; };
    const auto write = [&](const LLFontGL* font, const LLWString& text, S32 y, S32 count, std::initializer_list<Run> runs)
    {
        S32 from = 0, at = x;
        for (const auto& run : runs)
        {
            const S32 to = llmin(run.to, count);
            if (to <= from) continue;
            font->render(text.substr(from, to - from), 0, F32(at), F32(y), run.ink % alpha, LLFontGL::LEFT, LLFontGL::VCENTER);
            at = x + S32(wide(font, text.substr(0, to)));
            from = to;
        }
        // What was typed last is still hot.
        if (motion && count > 0 && typed < 1.f)
            for (S32 i = llmax(0, count - 3); i < llmin(count, S32(text.size())); ++i)
                font->render(text.substr(i, 1), 0, F32(x) + wide(font, text.substr(0, i)), F32(y), ink % (.85f - .28f * F32(count - 1 - i)), LLFontGL::LEFT, LLFontGL::VCENTER);
        return at;
    };
    const auto select = [&](const LLFontGL* font, const LLWString& text, S32 y, S32 reach, F32 amount)
    {
        if (amount <= 0.f) return;
        const S32 end = x + S32(wide(font, text)), from = end - ll_round(amount * F32(end - x));
        gl_rect_2d(LLRect(from - 2, y + reach, end + 2, y - reach), signal % (.30f * alpha));
        caretX = from - 2; caretY = y;
    };
    if (!deleted)
    {
        if (two) select(fine, note, second, 10, unit(2.f * marked));
        select(big, code, first, 13, two ? unit(2.f * marked - 1.f) : marked);
        // world . arrive ( "name" )
        const S32 words = S32(before.size());
        const S32 at = write(big, code, first, shown, {{5, violet}, {words - 2, signal}, {words - 1, comment}, {letters - 1, orange}, {letters, comment}});
        const S32 low = two ? write(fine, note, second, shown - letters, {{S32(note.size()), comment}}) : x;
        const bool under = two && shown > letters;
        if (marked <= 0.f) { caretX = (under ? low : at) + 2; caretY = under ? second : first; }
        caretTall = caretY == first ? 10 : 7;
    }
    const bool beat = !motion || typed < 1.f || marked > 0.f || std::fmod(age - begin - took, 1.f) < .55f;
    if (motion && beat && open > .9f)
    {
        SignatureRest::glow(F32(caretX + 3), F32(caretY), 22.f, 18.f, signal % .22f);
        gl_rect_2d(LLRect(caretX, caretY + caretTall, caretX + (typed < 1.f ? 8 : 3), caretY - caretTall), signal % (typed < 1.f ? .9f : 1.f));
    }
    // Written and saved.
    if (motion && typed > 0.f && !deleted)
        gl_rect_2d(left + gutter + 2, strip.mBottom + 3, left + gutter + 2 + ll_round(typed * F32(width - gutter - 10)), strip.mBottom + 1, signal % (.75f * unit((age > begin + took ? begin + took + .7f - age : .7f) / .7f)));
}

// ---------------------------------------------------------------- RIFT
// Space cracks, and crystal teeth hold it open on the dark behind. The letters
// come up out of the depth and sink back before it closes to a thread.
inline void rift(const Arrival& place, S32 cx, S32 cy, S32 widest, bool motion, F32 t)
{
    using AeloAppearance::rgb;
    using AeloNativePremium::Meridian::Pen;
    constexpr F32 lean = 1.48f; // the opening is this much wider than its words
    const bool two = !place.detail.empty();
    const F32 deep = two ? 45.f : 34.f, room = (F32(widest) - 72.f) / lean;
    if (!place.standing() || room < 90.f) return;
    const Name name = fit(filtered("SansSerif", "AeloDrift24", true), place.name, room, 1.f, .6f);
    const auto* sans = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), 1.08f);
    const F32 below = two ? llmin(sans->getWidthF32(place.detail), room) : 0.f;
    const F32 half = std::ceil(llmax(172.f, llmax(name.wide(), below) * .5f * lean + 36.f));

    const F32 age = place.age, leave = Arrival::stay - age;
    F32 crack = 1.f, open = 1.f, alpha = 1.f, sink = 0.f;
    if (motion)
    {
        crack = ease((age - .03f) / .30f) * ease((leave - .02f) / .26f);
        const F32 a = llmax(0.f, age - .24f), shut = unit((.68f - leave) / .40f);
        open = (1.f - std::exp(-7.4f * a) * (std::cos(8.4f * a) + .88f * std::sin(8.4f * a))) * (1.f - shut * shut * (3.f - 2.f * shut));
        sink = unit((.92f - leave) / .30f);
        sink *= sink;
    }
    else alpha = unit(age / .2f) * place.fade();
    if (crack < .01f || alpha < .01f) return;

    const auto abyss = rgb(0x0B0820), indigo = rgb(0x2C1C68), ink = rgb(0xF7F5FF), soft = rgb(0xC1BBD9), ice = rgb(0x94E9FF), iris = rgb(0xAA8DFF), violet = rgb(0x7451CE), blue = rgb(0x44449F), dawn = rgb(0xFFBEA4);
    const F32 x = F32(cx), y = F32(cy), shut = 1.f - unit(open);
    constexpr S32 steps = 64;
    std::array<F32, steps + 1> at{}, mid{}, up{}, low{};
    std::array<LLColor4, steps + 1> edge{};
    const F32 glint = motion ? std::fmod(age * .62f + .35f, 1.5f) * 2.6f - 1.6f : 9.f;
    for (S32 i = 0; i <= steps; ++i)
    {
        const F32 u = -1.f + 2.f * F32(i) / steps, body = std::pow(llmax(0.f, 1.f - std::pow(std::abs(u), 1.8f)), .80f);
        // Closed it is a jagged line. Pulled apart, only the tear is left of that.
        const F32 jag = (SignatureRest::chance(i / 2, 3) - .5f) * 13.f * body * (.25f + .75f * shut);
        const auto torn = [&](F32 k) { return 1.f + .035f * std::sin(u * 8.f + k) + .018f * std::sin(u * 19.f + 2.f * k + .7f * std::sin(t * 1.1f + k)); };
        at[i] = x + half * crack * u;
        mid[i] = y + jag * (1.f - .95f * unit(open));
        up[i] = mid[i] + llmax(.5f * body, deep * open * body * torn(.4f));
        low[i] = mid[i] - llmax(.5f * body, deep * open * body * torn(2.3f));
        edge[i] = mix(mix(iris, ice, .5f + .5f * std::sin(u * 4.f + t * .8f)), ink, .30f * shut + .7f * bump((u - glint) / .16f));
    }
    {
        const Pen pen;
        // Its shadow keeps it readable over snow, its own light over the night.
        const auto skirt = [&](F32 wide, const LLColor4& c, F32 lower)
        {
            const auto none = c % 0.f;
            for (S32 i = 0; i < steps; ++i) for (const S32 s : {1, -1})
            {
                const auto& r = s > 0 ? up : low;
                const F32 reach = wide * (s > 0 ? 1.f : lower);
                const F32 a = r[i] + s * reach * std::pow(llmax(0.f, 1.f - std::pow(std::abs(-1.f + 2.f * F32(i) / steps), 3.f)), .5f), b = r[i + 1] + s * reach * std::pow(llmax(0.f, 1.f - std::pow(std::abs(-1.f + 2.f * F32(i + 1) / steps), 3.f)), .5f);
                pen.tri(at[i], r[i], c, at[i + 1], r[i + 1], c, at[i], a, none);
                pen.tri(at[i + 1], r[i + 1], c, at[i + 1], b, none, at[i], a, none);
            }
        };
        skirt(26.f, abyss % (.46f * alpha * unit(open)), 1.35f);
        skirt(10.f, iris % (.50f * alpha), 1.f);

        // Crystals stand where it tore and lean away from the middle. The edge
        // of the dark is painted over their feet.
        for (S32 k = 0; k < 14; ++k)
        {
            const F32 along = .17f + .66f * (F32(k / 4) + .8f * SignatureRest::chance(k, 11)) / 3.5f, u = k % 4 < 2 ? along : -along;
            const F32 grow = unit(open * 1.6f - .40f - .45f * along);
            if (grow <= 0.f) continue;
            const S32 s = k % 2 ? 1 : -1, i = llclamp(S32((u + 1.f) * .5f * steps), 0, steps - 1);
            const F32 tall = (15.f + 13.f * SignatureRest::chance(k, 5)) * grow * (1.f - .3f * along) + 5.f, wide = 4.2f + 3.4f * SignatureRest::chance(k, 9);
            const F32 turn = u * 1.05f + (SignatureRest::chance(k, 2) - .5f) * .5f, dx = std::sin(turn), dy = s * std::cos(turn), side = dy, rise = -dx;
            const F32 bx = at[i], by = (s > 0 ? up : low)[i] - s * 5.f, tipX = bx + dx * tall, tipY = by + dy * tall;
            const auto point = [&](F32 q, F32 v) { return std::array<F32, 2>{bx + side * q * wide + dx * v * tall, by + rise * q * wide + dy * v * tall}; };
            const auto l = point(-1.f, .0f), r = point(1.f, .0f), ls = point(-.92f, .52f), rs = point(.92f, .46f), ridge = point(-.18f, .60f), foot = point(-.18f, 0.f);
            const F32 shine = .5f + .5f * std::sin(F32(k) * 1.9f + t * 1.5f);
            const auto lit = mix(iris, ice, shine), deepTone = mix(blue, violet, .35f);
            pen.tri(l[0], l[1], violet % alpha, ls[0], ls[1], lit % alpha, ridge[0], ridge[1], mix(lit, ink, .4f) % alpha);
            pen.tri(l[0], l[1], violet % alpha, foot[0], foot[1], indigo % alpha, ridge[0], ridge[1], mix(lit, ink, .4f) % alpha);
            pen.tri(foot[0], foot[1], indigo % alpha, r[0], r[1], abyss % alpha, ridge[0], ridge[1], deepTone % alpha);
            pen.tri(r[0], r[1], abyss % alpha, rs[0], rs[1], blue % alpha, ridge[0], ridge[1], deepTone % alpha);
            pen.tri(ls[0], ls[1], lit % alpha, tipX, tipY, ink % alpha, ridge[0], ridge[1], mix(lit, ink, .65f) % alpha);
            pen.tri(rs[0], rs[1], blue % alpha, tipX, tipY, ink % alpha, ridge[0], ridge[1], violet % alpha);
            pen.line(ls[0], ls[1], tipX, tipY, ice % (.7f * alpha), ink % alpha, .22f);
            pen.line(rs[0], rs[1], tipX, tipY, iris % (.5f * alpha), ink % alpha, .18f);
        }

        // The dark inside, lighter where it meets the edge.
        for (S32 i = 0; i < steps; ++i)
        {
            const auto rim = mix(indigo, violet, .22f) % alpha, heart = abyss % alpha;
            for (const auto* r : {&up, &low})
            {
                const F32 a = mid[i] + ((*r)[i] - mid[i]) * .62f, b = mid[i + 1] + ((*r)[i + 1] - mid[i + 1]) * .62f;
                pen.tri(at[i], mid[i], heart, at[i + 1], mid[i + 1], heart, at[i], a, heart);
                pen.tri(at[i + 1], mid[i + 1], heart, at[i + 1], b, heart, at[i], a, heart);
                pen.tri(at[i], a, heart, at[i + 1], b, heart, at[i], (*r)[i], rim);
                pen.tri(at[i + 1], b, heart, at[i + 1], (*r)[i + 1], rim, at[i], (*r)[i], rim);
            }
        }
        // Stars drift up out of it and pass behind the words.
        if (open > .15f)
            for (S32 i = 0; i < 72; ++i)
            {
                const F32 a = SignatureRest::chance(i, 1) * 2.f - 1.f, b = SignatureRest::chance(i, 2) * 2.f - 1.f, way = SignatureRest::chance(i, 3) + t * (.035f + .05f * SignatureRest::chance(i, 4));
                const F32 z = way - std::floor(way), grow = .22f + .86f * z, u = a * grow;
                if (std::abs(u) > .93f) continue;
                const F32 sx = x + half * crack * u, sy = y + deep * open * b * grow * .95f;
                const S32 k = llclamp(S32((u + 1.f) * .5f * steps), 0, steps);
                if (sy > up[k] - 4.f || sy < low[k] + 4.f) continue;
                const bool words = std::abs(sx - x) < llmax(name.wide(), below) * .5f + 10.f && std::abs(sy - y) < (two ? 26.f : 15.f);
                const F32 light = std::sin(F_PI * z) * unit(open) * alpha * (words ? .20f : .55f + .45f * std::sin(t * 2.1f + F32(i) * 1.7f)), d = .55f + .75f * z;
                if (light < .02f) continue;
                const auto tone = i % 7 ? i % 3 ? ink : ice : dawn;
                pen.disc(sx, sy, d, tone % light);
                if (i % 11 == 0 && !words) for (const F32 r : {4.f + 3.f * z})
                {
                    pen.line(sx - r, sy, sx, sy, tone % 0.f, tone % light, .22f); pen.line(sx, sy, sx + r, sy, tone % light, tone % 0.f, .22f);
                    pen.line(sx, sy - r, sx, sy, tone % 0.f, tone % light, .22f); pen.line(sx, sy, sx, sy + r, tone % light, tone % 0.f, .22f);
                }
            }
        // The two edges, and the thread they end in.
        for (S32 i = 0; i < steps; ++i) for (const auto* r : {&up, &low})
            pen.line(at[i], (*r)[i], at[i + 1], (*r)[i + 1], edge[i] % alpha, edge[i + 1] % alpha, .55f + .5f * shut);
        for (const S32 s : {-1, 1})
        {
            const F32 end = x + s * half * crack, v = mid[s < 0 ? 0 : steps];
            pen.line(end - s * 3.f, v, end + s * 24.f * crack, v, ink % alpha, iris % 0.f, .5f);
            pen.disc(end, v, 1.5f, ink % alpha);
        }
    }
    if (motion)
    {
        // A star where it starts, and where the thread runs out.
        const F32 spark = bump((age - .10f) / .10f) + .85f * bump((leave - .13f) / .08f);
        if (spark > .02f)
        {
            SignatureRest::glow(x, y, 46.f * spark, 34.f * spark, iris % (.75f * unit(spark)));
            const Pen pen;
            for (const S32 s : {-1, 1})
            {
                pen.tri(x, y - 2.6f * spark, ink % spark, x, y + 2.6f * spark, ink % spark, x + s * 74.f * spark, y, ice % 0.f);
                pen.tri(x - 2.2f * spark, y, ink % spark, x + 2.2f * spark, y, ink % spark, x, y + s * 38.f * spark, iris % 0.f);
            }
            pen.disc(x, y, 3.6f * spark, ink % unit(1.4f * spark));
        }
        for (const S32 s : {-1, 1}) SignatureRest::glow(x + s * half * .74f * crack, y, half * .26f, deep * .55f * unit(open), (s < 0 ? blue : violet) % (.55f * unit(open)));
    }

    // From the middle outwards, each letter comes nearer until it is in place.
    const F32 row = y + (two ? 9.f : 0.f), span = llmax(1.f, name.wide() * .5f);
    for (size_t i = 0; i < name.text.size(); ++i)
    {
        const F32 from = name.middle(i) - span, k = motion ? (age - .40f - .34f * std::abs(from) / span) / .46f : 1.f;
        if (k <= 0.f) continue;
        const F32 p = unit(k) - 1.f, near_ = motion ? 1.f + p * p * (2.5f * p + 1.5f) : 1.f, shown = unit(k * 1.6f) * (1.f - sink);
        const F32 sheen = motion ? bump((from / span - (age - 1.7f) * 2.2f + 1.f) / .30f) : 0.f;
        letter(name, i, x + from * (.62f + .38f * near_) * (1.f - .22f * sink), row + (y - row) * sink, mix(ink, ice, .75f * sheen) % (alpha * shown), 0.f, (.34f + .66f * near_) * (1.f - .1f * sink), (.34f + .66f * near_) * (1.f - .9f * sink));
    }
    if (two)
        print(utf8str_to_wstring(place.detail), cx, cy - 15, soft % (alpha * (motion ? ease((age - .95f) / .4f) * (1.f - sink) : 1.f)), ll_round(room), 1.08f);
}

// ---------------------------------------------------------------- Wild Card
// The ace of places comes across the table, is turned over and draws a strip
// with the name out from under itself. It takes the strip back before it goes.
// deal(face up, x, y, width, height, angle, bend, glint, alpha) lays the card.
template <class Deal> void wildCard(const Arrival& place, S32 cx, S32 cy, S32 widest, bool dark, bool motion, const Deal& deal)
{
    using AeloAppearance::rgb;
    constexpr F32 tall = 92.f, wide = 69.f;
    const S32 lap = S32(wide * .5f) + 16, end = 30, room = widest - S32(wide) - 16 - end;
    if (!place.standing() || room < 80) return;
    const auto paper = rgb(dark ? 0x12162E : 0xFFF6E1), ink = rgb(dark ? 0xFFF2CF : 0x281E17), edge = rgb(dark ? 0xF4D28F : 0xAD803D), fine = rgb(dark ? 0xD8C9A6 : 0x6A5238), suit = rgb(dark ? 0xFF9298 : 0x8B1826);
    const bool two = !place.detail.empty();
    const Line name = line("AurexaCafe", place.name, F32(room), LLFontGL::BOLD, {"AeloDrift24", "AeloDrift20", "AeloDrift16"});
    const auto* sans = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), 1.06f);
    const Line land{sans, two ? fit(sans, place.detail, F32(room), 1.f, 1.f).text : LLWString(), 0};
    const S32 words = llmax(96, llmax(name.wide, two ? ll_round(sans->getWidthF32(wstring_to_utf8str(land.text))) : 0)), strip = lap + words + end, high = two ? 60 : 44;

    const F32 age = place.age, leave = Arrival::stay - age;
    F32 come = 1.f, turned = 1.f, out = 1.f, lean = 0.f, alpha = 1.f;
    if (motion)
    {
        const F32 gone = unit((.40f - leave) / .36f);
        come = ease(age / .44f) * (1.f - gone * gone);
        const F32 over = unit((age - .50f) / .30f) * unit((leave - .42f) / .24f), slide = unit((age - .80f) / .40f) - 1.f, in = unit((.96f - leave) / .26f);
        turned = over * over * (3.f - 2.f * over);
        out = (1.f + slide * slide * (2.4f * slide + 1.4f)) * (1.f - in * in);
        lean = (1.f - come) * (gone > 0.f ? 1.5f : -2.6f);
        if (age > .44f) lean += .07f * std::exp(-7.f * (age - .44f)) * std::sin(22.f * (age - .44f));
    }
    else alpha = unit(age / .2f) * place.fade();
    if (come < .01f || alpha < .01f) return;
    // The two of them stay in the middle together.
    const F32 full = wide * .5f + F32(strip), x = F32(cx) - .5f * (full - wide) * unit(out) + (1.f - come) * 330.f, y = F32(cy) + (1.f - come) * 250.f;
    const S32 left = ll_round(x), right = left + ll_round(F32(strip) * out);
    if (out > .02f && right > left + 12)
    {
        const LLRect box(left, cy + high / 2, right, cy - high / 2);
        LLRect one(box);
        one.translate(0, -4);
        AurexaProfileDraw::rounded(one, 11.f, rgb(0x08080A) % (.46f * alpha), rgb(0x08080A) % (.46f * alpha));
        AurexaProfileDraw::rounded(box, 10.f, edge % alpha, edge % alpha);
        one = box; one.stretch(-1);
        AurexaProfileDraw::rounded(one, 9.f, paper % alpha, paper % alpha);
        one.stretch(-4);
        if (!one.isEmpty() && one.getWidth() > 14)
        {
            AurexaProfileDraw::rounded(one, 6.f, edge % (.62f * alpha), edge % (.62f * alpha));
            one.stretch(-1);
            AurexaProfileDraw::rounded(one, 5.f, paper % alpha, paper % alpha);
        }
        // The printing rides on the strip, so it comes out with it.
        const LLLocalClipRect inside(LLRect(left, box.mTop, llmax(left, right - 6), box.mBottom));
        const S32 at = right - end - words, row = two ? cy + 9 : cy;
        name.font->render(name.text, 0, F32(at), F32(row), ink % alpha, LLFontGL::LEFT, LLFontGL::VCENTER);
        if (two)
        {
            gl_rect_2d(at, cy - 6, at + words, cy - 7, edge % (.50f * alpha));
            land.font->render(land.text, 0, F32(at), F32(cy - 17), fine % alpha, LLFontGL::LEFT, LLFontGL::VCENTER);
        }
        const AeloNativePremium::Meridian::Pen pen;
        const F32 px = F32(right) - 16.f, py = F32(cy);
        pen.tri(px, py + 6.5f, suit % alpha, px - 4.6f, py, suit % alpha, px + 4.6f, py, suit % alpha);
        pen.tri(px, py - 6.5f, suit % alpha, px - 4.6f, py, suit % alpha, px + 4.6f, py, suit % alpha);
    }
    const F32 spin = std::cos(F_PI * turned), lift = motion ? std::sin(F_PI * turned) : 0.f;
    deal(turned > .5f, x, y + 5.f * lift, llmax(1.2f, wide * std::abs(spin)) * (1.f + .08f * lift), tall * (1.f + .08f * lift), lean, 7.f * lift, motion ? (age - 1.35f) / .75f : -1.f, alpha);
}

// ---------------------------------------------------------------- FREQUENCY
// A new station. Three strands of sound run out from the middle and part, two
// of them to become the edges of the glass; the name comes in from two sides
// until it is sharp. level is how loud the music is, from 0 to 1.
inline void frequency(const Arrival& place, S32 cx, S32 cy, S32 widest, bool motion, F32 t, F32 level)
{
    using AeloAppearance::rgb;
    using AeloNativePremium::Meridian::Pen;
    const bool two = !place.detail.empty();
    const F32 room = (F32(widest) - 132.f) * .84f;
    if (!place.standing() || room < 80.f) return;
    const Name name = fit(filtered("SansSerif", "AeloDrift24", true), place.name, room, 1.f, .6f);
    const auto* sans = LLFontGL::scaledWindowFont(LLFontGL::getFontSansSerifSmall(), 1.08f);
    const F32 below = two ? llmin(sans->getWidthF32(place.detail), room) : 0.f, deep = two ? 43.f : 29.f;
    const F32 half = std::ceil(llmax(156.f, llmax(name.wide(), below) * .5f / .84f + 30.f));

    const F32 age = place.age, leave = Arrival::stay - age;
    F32 reach = 1.f, open = 1.f, tuned = 1.f, alpha = 1.f;
    if (motion)
    {
        reach = ease(age / .42f) * ease((leave - .02f) / .30f);
        const F32 a = llmax(0.f, age - .30f), shut = unit((.64f - leave) / .34f);
        open = (1.f - std::exp(-6.6f * a) * (std::cos(6.f * a) + 1.1f * std::sin(6.f * a))) * (1.f - shut * shut * (3.f - 2.f * shut));
        tuned = 1.f - unit((.92f - leave) / .28f);
    }
    else alpha = unit(age / .2f) * place.fade();
    if (reach < .01f || alpha < .01f) return;

    const auto ice = rgb(0x61E6FF), sky = rgb(0x6F95FF), violet = rgb(0xAD91FF), ink = rgb(0xF4F8FF), silver = rgb(0xCDD7E9);
    const F32 x = F32(cx), y = F32(cy), calm = unit(open);
    constexpr S32 steps = 72;
    std::array<F32, steps + 1> at{}, up{}, low{}, thread{};
    std::array<LLColor4, steps + 1> tone{};
    for (S32 i = 0; i <= steps; ++i)
    {
        const F32 u = -1.f + 2.f * F32(i) / steps, body = std::pow(llmax(0.f, 1.f - std::pow(std::abs(u), 3.6f)), .72f), tip = 1.f - u * u;
        const auto wave = [&](F32 turn) { return std::sin(u * (9.f + 5.f * (1.f - calm)) + turn - t * 6.f) * (1.f - calm) * 17.f * tip; };
        const F32 breath = (.8f + 2.2f * level) * std::sin(u * 12.f - t * 2.2f) * calm * tip;
        at[i] = x + half * reach * u;
        up[i] = y + deep * open * body + wave(0.f) + breath;
        low[i] = y - deep * open * body + wave(F_TWO_PI / 3.f) - breath;
        thread[i] = y + wave(2.f * F_TWO_PI / 3.f) + (two ? -9.f * calm : -18.f * calm) * std::pow(tip, .22f) + calm * (1.3f + 3.f * level) * std::sin(u * 26.f - t * 4.2f) * std::pow(tip, 1.5f);
        const F32 k = .5f + .5f * u;
        tone[i] = mix(mix(ice, sky, unit(2.f * k)), violet, unit(2.f * k - 1.f));
    }
    {
        const Pen pen;
        // Glass, as dark as the rest of the console, over its own shadow.
        if (calm > .02f)
            for (S32 i = 0; i < steps; ++i)
            {
                const auto shade = LLColor4(0.f, 0.f, 0.f, .34f * alpha * calm), none = shade % 0.f;
                const F32 f = std::sin(F_PI * (F32(i) + .5f) / steps), drop = 13.f * std::sqrt(llmax(0.f, f)), rise = 6.f * std::sqrt(llmax(0.f, f));
                pen.tri(at[i], low[i], shade, at[i + 1], low[i + 1], shade, at[i], low[i] - drop, none);
                pen.tri(at[i + 1], low[i + 1], shade, at[i + 1], low[i + 1] - drop, none, at[i], low[i] - drop, none);
                pen.tri(at[i], up[i], shade % .6f, at[i + 1], up[i + 1], shade % .6f, at[i], up[i] + rise, none);
                pen.tri(at[i + 1], up[i + 1], shade % .6f, at[i + 1], up[i + 1] + rise, none, at[i], up[i] + rise, none);
                const auto foot = rgb(0x110F26) % (.95f * alpha * calm), heart = rgb(0x141A30) % (.95f * alpha * calm), head = rgb(0x2C3763) % (.95f * alpha * calm);
                const F32 ma = low[i] + (up[i] - low[i]) * .55f, mb = low[i + 1] + (up[i + 1] - low[i + 1]) * .55f;
                pen.tri(at[i], low[i], foot, at[i + 1], low[i + 1], foot, at[i], ma, heart);
                pen.tri(at[i + 1], low[i + 1], foot, at[i + 1], mb, heart, at[i], ma, heart);
                pen.tri(at[i], ma, heart, at[i + 1], mb, heart, at[i], up[i], head);
                pen.tri(at[i + 1], mb, heart, at[i + 1], up[i + 1], head, at[i], up[i], head);
            }
        const auto strand = [&](const auto& path, F32 strong, F32 thin, F32 white)
        {
            for (S32 i = 0; i < steps; ++i)
            {
                const F32 f = std::sqrt(std::sin(F_PI * (F32(i) + .5f) / steps));
                const auto a = mix(tone[i], LLColor4::white, white) % (alpha * strong), b = mix(tone[i + 1], LLColor4::white, white) % (alpha * strong);
                pen.line(at[i], path[i], at[i + 1], path[i + 1], a % .22f, b % .22f, 2.6f * f);
                pen.line(at[i], path[i], at[i + 1], path[i + 1], a, b, thin);
            }
        };
        strand(low, .95f, .6f, .05f);
        strand(up, 1.f, .65f, .30f);
        strand(thread, SignatureRest::blend(1.f, two ? .62f : .34f, calm), .45f, .12f);
        // They come in from the left and leave on the right.
        for (const S32 s : {-1, 1})
        {
            const auto way = [&](S32 i) { const F32 k = F32(i) / 16.f; return y + 4.2f * (.5f + level) * std::sin(F_PI * k) * std::sin(k * 13.f - s * t * 5.f); };
            for (S32 i = 0; i < 16; ++i)
            {
                const F32 a = x + s * (half + F32(i) * 2.4f) * reach, b = x + s * (half + F32(i + 1) * 2.4f) * reach;
                const auto c = (s < 0 ? ice : violet) % (alpha * calm);
                pen.line(a, way(i), b, way(i + 1), c % (.9f - F32(i) / 18.f), c % (.9f - F32(i + 1) / 18.f), .5f);
            }
        }
    }
    // The music shows beside the words, never behind them.
    const F32 side = llmax(name.wide(), below) * .5f / half;
    for (const S32 s : {-1, 1}) SignatureRest::glow(x + s * half * (.53f + .47f * side) * reach, y, half * .56f * (1.f - side), deep * .62f * calm, (s < 0 ? ice : violet) % ((.18f + .34f * level) * calm * alpha));

    // Out of tune there are two of every letter, and noise.
    const F32 left = x - name.wide() * .5f, row = y + (two ? 13.f : 1.f);
    for (size_t i = 0; i < name.text.size(); ++i)
    {
        const F32 c = left + name.middle(i), delay = .48f + .30f * F32(i) / F32(name.text.size());
        const F32 k = motion ? unit((age - delay) / .46f) * tuned : 1.f, sharp = k * k * (3.f - 2.f * k), off = 1.f - sharp;
        if (k <= 0.f) continue;
        const F32 noise = motion ? SignatureRest::chance(S32(i), S32(age * 24.f)) : 0.f, shown = alpha * unit(1.6f * k) * (1.f - .45f * off * noise), jump = 5.f * off * (noise - .5f);
        if (off > .01f)
        {
            letter(name, i, c - 17.f * off, row + jump, ice % (.75f * shown * unit(3.f * off)));
            letter(name, i, c + 17.f * off, row - jump, violet % (.75f * shown * unit(3.f * off)));
        }
        letter(name, i, c, row, ink % (shown * sharp));
    }
    if (two)
        print(utf8str_to_wstring(place.detail), cx, cy - 22, silver % (alpha * (motion ? ease((age - 1.02f) / .4f) * tuned : 1.f)), ll_round(room), 1.08f);
}
}
