/** Photo mode's looks and effects: names, starting amounts, and the short
 * text a look can be shared as. No viewer dependency, so the rules can be
 * tested on their own. SPDX-License-Identifier: LGPL-2.1-only */
#pragma once
#include <algorithm>
#include <array>
#include <cctype>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace AeloPhotoLooks
{
constexpr int kEffects = 82;
// The order is the shader's own (aeloPhotoFXF.glsl). Add to the end only.
enum Fx { Blur, Miniature, Fringe, Streaks, Prism, Stars, Glow, Mist, Grain, Leak, Dust, Corners,
    OnlyYou, Neon, Echo, Sky, Glass, Petals, Fog, Video, Glitch, Comic, Pocket, Print,
    Fisheye, Kaleido, Zoom, Aura, Hologram, Sticker, Spotlight, Snow, Fireflies, Underwater, Sketch, Panes,
    Flames, Crackle, Ghost, Gold, Glitter, Double, Dissolve, Rain, Bolt, Rays, Fireworks, Confetti, Hearts, Leaves, Bubbles, Aurora,
    Galaxy, Mirror, Dream, Heat, HeartLights, Triptych, Oil, Watercolour, Anime, Thermal, NightVision, Synth, Blueprint, News, Bricks, Typed,
    Sharpen, Clarity, Vibrance, Highlights, Shadows, Tint, Dehaze, Deband, Shading, HexLights, StarLights, Lut, Behind, OnTop };

struct Effect { const char* id; const char* name; const char* group; const char* hint; float start; };
inline const std::array<Effect, kEffects>& effects()
{
    static const std::array<Effect, kEffects> all{{
        {"bokeh", "Background blur", "Lens", "Lights behind you melt into soft circles", .85f},
        {"tilt", "Miniature", "Lens", "Only a band stays sharp, like a tiny model", .8f},
        {"fringe", "Colour fringe", "Lens", "Old glass splits colours at the edges", .5f},
        {"streak", "Movie streaks", "Lens", "Long blue lines across bright lights", .8f},
        {"prism", "Prism", "Lens", "Three soft copies through cut glass", .7f},
        {"stars", "Star points", "Lens", "Bright spots sparkle into stars", .8f},
        {"halation", "Film glow", "Film", "Warm red glow around bright edges", .8f},
        {"mist", "Mist", "Film", "A soft haze, like breath on the lens", .6f},
        {"grain", "Film grain", "Film", "Fine texture that moves like real film", .5f},
        {"leak", "Light leak", "Film", "Warm light creeping in from one side", .8f},
        {"dust", "Dust and scratches", "Film", "Specks and hairs on an old print", .7f},
        {"vignette", "Dark corners", "Film", "Pulls the eye to the middle", .5f},
        {"solo", "Only you in colour", "Subject", "The world goes black and white", 1.f},
        {"neon", "Neon outline", "Subject", "A glowing line around you", .9f},
        {"echo", "Echo", "Subject", "Coloured copies trail behind you", .8f},
        {"dusk", "New sky behind", "Subject", "Swaps what is behind you for a sunset", .9f},
        {"rain", "Wet glass", "Scene", "Drops run down between you and the lens", .8f},
        {"petals", "Falling petals", "Scene", "Petals drift past, close and far away", .8f},
        {"fog", "Low fog", "Scene", "Fog rolls along the real floor", .8f},
        {"vhs", "Home video", "Style", "Tape lines, wobble and washed colour", .8f},
        {"glitch", "Glitch", "Style", "Torn slices and split colour", .7f},
        {"comic", "Comic ink", "Style", "Dots and dark outlines, like a page", .9f},
        {"dither", "Pocket camera", "Style", "Four shades and chunky pixels", 1.f},
        {"poster", "Two-colour print", "Style", "Everything in two inks", .9f},
        {"fisheye", "Fisheye", "Lens", "A bulging wide lens, big in the middle", .7f},
        {"kaleido", "Kaleidoscope", "Lens", "The picture folds into mirrored slices", .6f},
        {"zoom", "Zoom rush", "Lens", "Everything rushes toward you", .7f},
        {"aura", "Aura", "Subject", "Energy rises off you like cold fire", .85f},
        {"holo", "Hologram", "Subject", "You flicker like a blue projection", .9f},
        {"sticker", "Sticker", "Subject", "A thick white edge, like a cut-out sticker", 1.f},
        {"spot", "Spotlight", "Subject", "The room goes dark and a beam finds you", .85f},
        {"snow", "Snowfall", "Scene", "Flakes drift down, close and far away", .8f},
        {"flies", "Fireflies", "Scene", "Small lights float around you", .8f},
        {"sea", "Underwater", "Scene", "Blue light, ripples and rising bubbles", .8f},
        {"sketch", "Pencil sketch", "Style", "Drawn by hand on paper", .95f},
        {"panes", "Stained glass", "Style", "Coloured panes held by dark lead", .7f},
        {"flames", "Flames", "Subject", "Fire climbs up around you", .85f},
        {"crackle", "Crackle", "Subject", "Small bolts run along your outline", .85f},
        {"ghost", "Ghost", "Subject", "You fade until the room shows through", .8f},
        {"gold", "Gold statue", "Subject", "You, cast in polished gold", .95f},
        {"glitter", "Glitter", "Subject", "You sparkle wherever the light lands", .8f},
        {"double", "Double exposure", "Subject", "The place shows through your outline", .9f},
        {"dissolve", "Blown away", "Subject", "Squares of you come loose and drift off", .7f},
        {"rainfall", "Rain", "Scene", "Streaks of rain, in front and behind", .8f},
        {"bolt", "Lightning", "Scene", "A bolt splits the sky behind you", .9f},
        {"rays", "Sun rays", "Scene", "Shafts of light pour past you", .8f},
        {"fireworks", "Fireworks", "Scene", "Bursts of colour in the sky behind you", .9f},
        {"confetti", "Confetti", "Scene", "Paper squares tumble down", .85f},
        {"hearts", "Hearts", "Scene", "Hearts float up around you", .8f},
        {"leaves", "Autumn leaves", "Scene", "Leaves spin down in orange and gold", .8f},
        {"bubbles", "Bubbles", "Scene", "Soap bubbles with rainbow edges", .8f},
        {"aurora", "Northern lights", "Scene", "Green and violet curtains in the sky", .85f},
        {"galaxy", "Galaxy behind", "Subject", "Swaps what is behind you for stars and a moon", .95f},
        {"mirror", "Mirror", "Lens", "One half, reflected", 1.f},
        {"dream", "Dream glow", "Lens", "Soft, rich and glowing, like a memory", .7f},
        {"heat", "Heat haze", "Lens", "Hot air bends the picture", .7f},
        {"heartlights", "Heart lights", "Lens", "Bright lights turn into hearts", .8f},
        {"triptych", "Three panels", "Lens", "You three times: close, whole and close", .9f},
        {"oil", "Oil paint", "Style", "Thick brush strokes on canvas", .8f},
        {"watercolour", "Watercolour", "Style", "Soft washes on white paper", .9f},
        {"anime", "Anime", "Style", "Flat colour and clean ink lines", .95f},
        {"thermal", "Heat camera", "Style", "Warm things glow, cold things go blue", 1.f},
        {"nightvision", "Night vision", "Style", "Green, grainy and glowing", 1.f},
        {"synth", "Retro wave", "Style", "Purple shadows and orange light", .9f},
        {"blueprint", "Blueprint", "Style", "White lines on blue paper", .95f},
        {"news", "Newspaper", "Style", "Black dots on yellowed paper", .95f},
        {"bricks", "Toy bricks", "Style", "Built from little studded blocks", .8f},
        {"typed", "Typed", "Style", "Made of letters and symbols", 1.f},
        {"sharpen", "Sharpen", "Fix", "Crisper hair, skin and fabric", .5f},
        {"clarity", "Clarity", "Fix", "Details pop without harsh contrast", .5f},
        {"vibrance", "Vibrance", "Fix", "Dull colours wake up and skin stays natural", .5f},
        {"highlights", "Save highlights", "Fix", "Brings back a bright sky or shiny skin", .6f},
        {"shadows", "Lift shadows", "Fix", "Opens up dark faces and corners", .5f},
        {"tint", "Less green", "Fix", "Takes the green out of some places' light", .5f},
        {"dehaze", "Dehaze", "Fix", "Cuts through fog and a murky sky", .5f},
        {"deband", "Smooth skies", "Fix", "Removes the stripes in smooth skies", .7f},
        {"shading", "Deep shading", "Fix", "Soft shadows where things touch", .6f},
        {"hexlights", "Hexagon lights", "Lens", "Lights behind you turn into hexagons, like a real lens", .8f},
        {"starlights", "Star lights", "Lens", "Lights behind you turn into little stars", .8f},
        {"lut", "Colour file", "Files", "Your own LUT colour file, .cube or .png", 1.f},
        {"behind", "Picture behind you", "Files", "Your own picture in place of what is behind you", 1.f},
        {"ontop", "Picture on top", "Files", "Your own PNG over the photo, like a frame or a light leak", 1.f}}};
    return all;
}
inline int effect(const std::string& id)
{
    for (int i = 0; i < kEffects; ++i) if (id == effects()[size_t(i)].id) return i;
    return -1;
}

// The five sliders of a look, with the range each may have.
struct Dial { const char* name; float low, high, rest; };
inline const std::array<Dial, 5>& dials()
{
    static const std::array<Dial, 5> all{{{"Brightness", -.6f, .9f, 0.f}, {"Contrast", .7f, 1.5f, 1.f},
        {"Colour", 0.f, 1.8f, 1.f}, {"Warmth", -.6f, .6f, 0.f}, {"Faded blacks", 0.f, .14f, 0.f}}};
    return all;
}

struct Look
{
    std::string name = "Clean";
    std::array<float, 5> grade{{0.f, 1.f, 1.f, 0.f, 0.f}};
    std::array<float, 3> lo{}, hi{};
    std::array<float, kEffects> fx{};
    bool operator==(const Look& other) const
    {
        const auto same = [](const auto& a, const auto& b)
        { for (size_t i = 0; i < a.size(); ++i) if (std::fabs(a[i] - b[i]) > .004f) return false; return true; };
        return same(grade, other.grade) && same(lo, other.lo) && same(hi, other.hi) && same(fx, other.fx);
    }
    bool graded() const { Look plain; return !(grade == plain.grade && lo == plain.lo && hi == plain.hi); }
    bool plain() const { return !graded() && std::all_of(fx.begin(), fx.end(), [](float v) { return v <= 0.f; }); }
};

inline Look make(const char* name, std::array<float, 5> grade, std::array<float, 3> lo, std::array<float, 3> hi,
    std::initializer_list<std::pair<int, float>> fx)
{
    Look look;
    look.name = name; look.grade = grade; look.lo = lo; look.hi = hi;
    for (const auto& [i, v] : fx) look.fx[size_t(i)] = v;
    return look;
}
inline const std::vector<Look>& builtIn()
{
    static const std::vector<Look> all{
        Look(),
        make("After dark", {.10f, 1.12f, 1.10f, -.10f, .01f}, {-.01f, .01f, .06f}, {.05f, .01f, -.03f}, {{Blur, .9f}, {Streaks, .75f}, {Glow, .4f}, {Corners, .45f}}),
        make("Gold hour", {.22f, 1.06f, 1.15f, .32f, .03f}, {.03f, .0f, -.03f}, {.07f, .03f, -.05f}, {{Blur, .7f}, {Leak, .7f}, {Mist, .35f}, {Grain, .25f}}),
        make("Night film", {.16f, 1.02f, .88f, -.06f, .06f}, {-.02f, .03f, .03f}, {.05f, .02f, -.02f}, {{Blur, .6f}, {Glow, .95f}, {Grain, .6f}}),
        make("Tokyo", {.12f, 1.15f, 1.35f, -.04f, .0f}, {.05f, -.03f, .10f}, {-.03f, .02f, .06f}, {{Blur, .8f}, {Neon, .85f}, {Glass, .7f}, {Glow, .5f}}),
        make("Dream", {.26f, .90f, .85f, .06f, .09f}, {.03f, .01f, .05f}, {.03f, .0f, .03f}, {{Blur, .85f}, {Mist, .8f}, {Stars, .6f}, {Petals, .6f}}),
        make("Noir", {.14f, 1.34f, 0.f, 0.f, 0.f}, {}, {}, {{Blur, .7f}, {Corners, .75f}, {Grain, .6f}}),
        make("Home video", {.12f, .96f, .85f, .08f, .08f}, {.02f, .0f, .04f}, {.02f, .02f, -.02f}, {{Video, .85f}, {Grain, .3f}}),
        make("Comic", {.30f, 1.15f, 1.35f, 0.f, 0.f}, {}, {}, {{Comic, 1.f}}),
        make("Magazine", {.28f, 1.10f, .92f, .04f, .02f}, {0.f, .01f, .02f}, {.03f, .02f, .0f}, {{Blur, 1.f}, {Stars, .25f}}),
        make("Pocket", {.24f, 1.2f, 0.f, 0.f, 0.f}, {}, {}, {{Pocket, 1.f}}),
        make("Riso", {.22f, 1.2f, 1.f, 0.f, 0.f}, {}, {}, {{Print, .95f}, {Grain, .45f}})};
    return all;
}
constexpr size_t kMine = 12; // how many looks of your own are kept

// Every number a look may hold, whatever a file or a pasted code says.
inline float bounded(float v, float low, float high, float rest) { return std::isfinite(v) ? std::clamp(v, low, high) : rest; }
inline std::string cleanName(const std::string& name)
{
    std::string out;
    for (const char c : name)
    {
        const auto b = static_cast<unsigned char>(c);
        if (out.size() >= 24) break;
        if (b >= 32 && b < 127 && c != ';' && c != '<' && c != '>') out += c;
    }
    while (!out.empty() && out.back() == ' ') out.pop_back();
    while (!out.empty() && out.front() == ' ') out.erase(out.begin());
    return out.empty() ? std::string("My look") : out;
}
inline Look bounded(Look look)
{
    for (size_t i = 0; i < look.grade.size(); ++i) look.grade[i] = bounded(look.grade[i], dials()[i].low, dials()[i].high, dials()[i].rest);
    for (auto* tint : {&look.lo, &look.hi}) for (auto& v : *tint) v = bounded(v, -.2f, .2f, 0.f);
    for (auto& v : look.fx) v = bounded(v, 0.f, 1.f, 0.f);
    look.name = cleanName(look.name);
    return look;
}

// AELO1;Gold hour;g22,106,115,32,3;l3,0,-3;h7,3,-5;bokeh70;leak70
// Whole hundredths, so it survives chat, notecards and being read aloud.
inline std::string encode(const Look& source)
{
    const Look look = bounded(source);
    const auto whole = [](float v) { return std::to_string(int(std::lround(v * 100.f))); };
    std::string out = "AELO1;" + look.name + ";g";
    for (size_t i = 0; i < look.grade.size(); ++i) out += (i ? "," : "") + whole(look.grade[i]);
    out += ";l";
    for (size_t i = 0; i < 3; ++i) out += (i ? "," : "") + whole(look.lo[i]);
    out += ";h";
    for (size_t i = 0; i < 3; ++i) out += (i ? "," : "") + whole(look.hi[i]);
    for (int i = 0; i < kEffects; ++i) if (look.fx[size_t(i)] >= .005f) out += std::string(";") + effects()[size_t(i)].id + whole(look.fx[size_t(i)]);
    return out;
}
inline bool numbers(const std::string& text, float* out, size_t count)
{
    const char* at = text.c_str();
    for (size_t i = 0; i < count; ++i)
    {
        char* end = nullptr;
        const long v = std::strtol(at, &end, 10);
        if (end == at || v < -100000 || v > 100000) return false;
        out[i] = float(v) / 100.f;
        at = end;
        if (i + 1 < count) { if (*at != ',') return false; ++at; }
    }
    return *at == 0;
}
inline bool decode(const std::string& text, Look& out)
{
    if (text.size() > 4096) return false;
    const auto from = text.find("AELO1;");
    if (from == std::string::npos) return false;
    std::vector<std::string> parts(1);
    for (size_t i = from + 6; i < text.size(); ++i)
    {
        if (text[i] == '\n' || text[i] == '\r') break;
        if (text[i] == ';') parts.emplace_back(); else parts.back() += text[i];
    }
    while (!parts.back().empty() && parts.back().back() == ' ') parts.back().pop_back();
    if (parts.size() < 4 || parts[1].empty() || parts[1][0] != 'g' || parts[2].empty() || parts[2][0] != 'l' || parts[3].empty() || parts[3][0] != 'h') return false;
    Look look;
    look.name = parts[0];
    if (!numbers(parts[1].substr(1), look.grade.data(), 5) || !numbers(parts[2].substr(1), look.lo.data(), 3) || !numbers(parts[3].substr(1), look.hi.data(), 3)) return false;
    for (size_t i = 4; i < parts.size(); ++i)
    {
        size_t cut = 0;
        while (cut < parts[i].size() && std::isalpha(static_cast<unsigned char>(parts[i][cut]))) ++cut;
        float v = 0.f;
        // An effect this version does not know yet is left out; the rest still works.
        if (!numbers(parts[i].substr(cut), &v, 1)) return false;
        if (const int k = effect(parts[i].substr(0, cut)); k >= 0) look.fx[size_t(k)] = v;
    }
    out = bounded(look);
    return true;
}

// Lamps. Their place is measured from the person: right, up and toward the camera, in metres.
struct Lamp { bool on = false; std::array<float, 3> at{}; std::array<float, 3> tone{{1.f, .9f, .78f}}; float power = 1.f; };
inline const std::array<Lamp, 3>& restingLamps()
{
    static const std::array<Lamp, 3> all{{
        {false, {{-1.15f, .45f, .85f}}, {{1.f, .52f, .2f}}, 1.2f},
        {false, {{1.2f, .35f, .55f}}, {{.25f, .5f, 1.f}}, 1.1f},
        {false, {{.1f, 1.35f, -.55f}}, {{1.f, .25f, .6f}}, 1.f}}};
    return all;
}
inline const std::array<const char*, 3>& lampNames() { static const std::array<const char*, 3> all{{"Left lamp", "Right lamp", "Top lamp"}}; return all; }
inline const std::array<std::array<float, 3>, 7>& lampTones()
{
    static const std::array<std::array<float, 3>, 7> all{{{{1.f, .9f, .78f}}, {{1.f, .52f, .2f}}, {{1.f, .18f, .2f}}, {{1.f, .25f, .6f}},
        {{.55f, .3f, 1.f}}, {{.25f, .5f, 1.f}}, {{.2f, 1.f, .7f}}}};
    return all;
}
inline const std::array<const char*, 5>& patterns() { static const std::array<const char*, 5> all{{"None", "Blinds", "Leaves", "Window", "Disco"}}; return all; }
struct Setup { const char* name; std::array<Lamp, 3> lamps; int pattern; };
inline const std::vector<Setup>& setups()
{
    static const std::vector<Setup> all{
        {"Studio", {{{true, {{-1.15f, .55f, .95f}}, {{1.f, .86f, .72f}}, 1.2f}, {true, {{1.25f, .2f, .7f}}, {{.62f, .74f, 1.f}}, .6f}, {true, {{.35f, 1.35f, -.6f}}, {{1.f, .95f, .9f}}, .9f}}}, 0},
        {"Neon alley", {{{true, {{-1.1f, .25f, .45f}}, {{1.f, .15f, .55f}}, 1.5f}, {true, {{1.1f, .3f, .45f}}, {{.1f, .6f, 1.f}}, 1.5f}, {false, {{.1f, 1.35f, -.55f}}, {{1.f, .25f, .6f}}, 1.f}}}, 0},
        {"Morning window", {{{true, {{-1.3f, 1.05f, .7f}}, {{1.f, .72f, .38f}}, 1.8f}, {false, {{1.2f, .35f, .55f}}, {{.25f, .5f, 1.f}}, 1.f}, {false, {{.1f, 1.35f, -.55f}}, {{1.f, .25f, .6f}}, 1.f}}}, 3},
        {"Forest", {{{true, {{-.7f, 1.4f, .6f}}, {{.86f, 1.f, .55f}}, 1.5f}, {false, {{1.2f, .35f, .55f}}, {{.25f, .5f, 1.f}}, 1.f}, {false, {{.1f, 1.35f, -.55f}}, {{1.f, .25f, .6f}}, 1.f}}}, 2},
        {"Party", {{{true, {{-1.15f, .5f, .5f}}, {{1.f, .3f, .8f}}, 1.3f}, {true, {{1.15f, .5f, .5f}}, {{.3f, .4f, 1.f}}, 1.3f}, {false, {{.1f, 1.35f, -.55f}}, {{1.f, .25f, .6f}}, 1.f}}}, 4}};
    return all;
}
inline Lamp bounded(Lamp lamp)
{
    for (auto& v : lamp.at) v = bounded(v, -6.f, 6.f, 0.f);
    for (auto& v : lamp.tone) v = bounded(v, 0.f, 1.f, 1.f);
    lamp.power = bounded(lamp.power, 0.f, 2.f, 1.f);
    return lamp;
}

// More to change on an effect: up to four sliders and a colour of its own.
// A slider runs 0 to 1 and rests in the middle, where the effect is as it comes.
// The shader (aeloPhotoFXF.glsl) reads them as SZ, SP, MANY and TURN.
enum Knob { KnobSize, KnobSpeed, KnobMany, KnobTurn, kKnobs };
struct More { int fx; std::array<const char*, kKnobs> names; bool colour; };
inline const std::vector<More>& more()
{
    static const std::vector<More> all{
        {Miniature, {{"Band width", nullptr, nullptr, "Where"}}, false},
        {Streaks, {{"Length", nullptr, nullptr, "Tilt"}}, true},
        {Stars, {{"Length", "Twinkle", nullptr, nullptr}}, true},
        {Glow, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {Grain, {{"Size", nullptr, nullptr, nullptr}}, false},
        {Leak, {{"Width", "Speed", nullptr, "Where"}}, true},
        {Dust, {{"Size", "Speed", nullptr, nullptr}}, false},
        {Corners, {{"Reach", nullptr, nullptr, nullptr}}, true},
        {Neon, {{"Thickness", "Pulse", nullptr, nullptr}}, true},
        {Echo, {{"Distance", nullptr, "Copies", "Direction"}}, true},
        {Glass, {{"Drop size", "Speed", "How many", nullptr}}, false},
        {Petals, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Fog, {{"Height", "Speed", nullptr, nullptr}}, true},
        {Glitch, {{"Slice size", "Speed", nullptr, nullptr}}, false},
        {Comic, {{"Dot size", nullptr, nullptr, nullptr}}, false},
        {Pocket, {{"Pixel size", nullptr, nullptr, nullptr}}, true},
        {Print, {{"Dot size", nullptr, nullptr, nullptr}}, true},
        {Kaleido, {{nullptr, nullptr, nullptr, "Turn"}}, false},
        {Aura, {{"Height", "Speed", nullptr, nullptr}}, true},
        {Hologram, {{"Line size", "Speed", nullptr, nullptr}}, true},
        {Sticker, {{"Edge", nullptr, nullptr, "Shadow"}}, true},
        {Spotlight, {{"Width", nullptr, nullptr, "Lean"}}, true},
        {Snow, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Fireflies, {{"Size", "Speed", "How many", nullptr}}, true},
        {Underwater, {{"Bubble size", "Speed", "Bubbles", nullptr}}, true},
        {Sketch, {{"Line gap", nullptr, nullptr, nullptr}}, true},
        {Flames, {{"Height", "Speed", nullptr, nullptr}}, true},
        {Crackle, {{"Size", "Speed", nullptr, nullptr}}, true},
        {Ghost, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {Gold, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {Glitter, {{"Size", "Speed", "How many", nullptr}}, true},
        {Dissolve, {{"Square size", nullptr, nullptr, nullptr}}, false},
        {Rain, {{"Length", "Speed", "How many", "Slant"}}, true},
        {Bolt, {{"Thickness", "How often", nullptr, nullptr}}, true},
        {Rays, {{"Reach", "Drift", "Shafts", "From where"}}, true},
        {Fireworks, {{"Size", "Speed", "Bursts", nullptr}}, true},
        {Confetti, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Hearts, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Leaves, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Bubbles, {{"Size", "Speed", "How many", "Wind"}}, true},
        {Aurora, {{"Height", "Speed", nullptr, nullptr}}, true},
        {Heat, {{"Wave size", "Speed", nullptr, nullptr}}, false},
        {HeartLights, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {NightVision, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {Blueprint, {{"Grid size", nullptr, nullptr, nullptr}}, true},
        {News, {{"Dot size", nullptr, nullptr, nullptr}}, true},
        {HexLights, {{nullptr, nullptr, nullptr, nullptr}}, true},
        {StarLights, {{nullptr, nullptr, nullptr, nullptr}}, true}};
    return all;
}
inline const More* moreFor(int fx)
{
    for (const auto& one : more()) if (one.fx == fx) return &one;
    return nullptr;
}
struct Tune
{
    std::array<float, kKnobs> knob{{.5f, .5f, .5f, .5f}};
    int tone = -1;                               // 0xRRGGBB picked on the wheel; -1 keeps the effect's own colours
    bool plain() const
    {
        return tone < 0 && std::all_of(knob.begin(), knob.end(), [](float v) { return std::fabs(v - .5f) < .004f; });
    }
};
inline Tune bounded(Tune tune)
{
    for (auto& v : tune.knob) v = bounded(v, 0.f, 1.f, .5f);
    if (tune.tone < 0 || tune.tone > 0xFFFFFF) tune.tone = -1;
    return tune;
}

// Lenses, with the one line that says what each is for.
struct Lens { int mm; const char* hint; float blur; };
inline const std::array<Lens, 5>& lenses()
{
    static const std::array<Lens, 5> all{{{24, "Wide. Shows the whole place.", .25f}, {35, "Street. You and your surroundings.", .5f},
        {50, "Natural. Close to what eyes see.", .75f}, {85, "Portrait. The usual choice for faces.", .95f}, {135, "Close. Strong blur, tight crop.", 1.f}}};
    return all;
}
// The four shots of a strip, each in its own style.
constexpr std::array<int, 4> stripFx{{Neon, Sky, Comic, Petals}};
constexpr double stripGap = .52;
}
