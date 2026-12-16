// SPDX-License-Identifier: LGPL-2.1-only
#include "llviewerprecompiledheaders.h"
#include "llaelolobby.h"
#include "llaeloappearance.h"
#include "llaelowhatsnew.h"
#include "lldir.h"
#include "llfocusmgr.h"
#include "llimagejpeg.h"
#include "llimagepng.h"
#include "lllocalcliprect.h"
#include "llrender.h"
#include "llstartup.h"
#include "llviewercontrol.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "workqueue.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace AeloLobby
{
namespace
{
namespace Draw = AurexaProfileDraw;
using AeloLoginDraw::fade;
using AeloLoginDraw::smooth;
using AeloLoginDraw::secondsNow;

// The pictures, and the part of the scene each one covers (left, top, right,
// bottom). design/lobby-2026/make_viewer_art.py cuts them to the same boxes.
enum Layer { Room, Front, Dusk, Record, Open, Doors, Plant, LayerCount };
struct Source { const char* file; F32 box[4]; };
constexpr std::array<Source, LayerCount> sources{{
    {"room.jpg", {0, 0, 1920, 1080}},
    {"front.png", {380, 220, 1280, 780}}, // the wall and furniture in front of the glass
    {"dusk.jpg", {380, 220, 1280, 780}},
    {"record.jpg", {0, 0, 1920, 1080}},
    {"open.jpg", {0, 0, 1920, 1080}},
    {"doors.jpg", {716, 0, 1264, 1080}},
    {"plant.png", {700, 400, 828, 912}}}};

struct State
{
    std::array<LLPointer<LLViewerTexture>, LayerCount> pictures;
    bool asked = false;
    U32 generation = 0;
    // The moving parts. Their clock stops while the viewer is in the background.
    F64 last = 0., clock = 0.;
    F32 dusk = -1.f, turn = 0.f;
    // The ride.
    bool riding = false;
    S32 quiet = 0;
    F64 doorsAt = -1.;
};
// Never destroyed: its textures must not be released after the window closes.
State& state()
{
    static State* value = new State;
    return *value;
}

void picture(Layer layer, const Stage& s, F32 alpha)
{
    const auto& texture = state().pictures[layer];
    if (texture.isNull() || alpha <= .003f || !gGL.getTexUnit(0)->bind(texture.get())) return;
    const auto& box = sources[layer].box;
    const F32 l = s.x(box[0]), t = s.y(box[1]), r = s.x(box[2]), b = s.y(box[3]);
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.texCoord2f(0.f, 1.f); gGL.vertex2f(l, t);
    gGL.texCoord2f(0.f, 0.f); gGL.vertex2f(l, b);
    gGL.texCoord2f(1.f, 1.f); gGL.vertex2f(r, t);
    gGL.texCoord2f(1.f, 0.f); gGL.vertex2f(r, b);
    gGL.end();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// A soft round light, brightest in the middle, that only ever lightens.
void glow(F32 x, F32 y, F32 radius, const LLColor4& color, F32 strength)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.blendFunc(LLRender::BF_ONE, LLRender::BF_ONE_MINUS_SOURCE_COLOR);
    gGL.begin(LLRender::TRIANGLE_FAN);
    gGL.color4f(color.mV[0] * strength, color.mV[1] * strength, color.mV[2] * strength, 1.f);
    gGL.vertex2f(x, y);
    gGL.color4f(0.f, 0.f, 0.f, 1.f);
    const auto& circle = Draw::unitCircle();
    for (S32 i = 0; i <= Draw::circleSegments; i += 4)
        gGL.vertex2f(x + radius * circle[i].mV[VX], y + radius * circle[i].mV[VY]);
    gGL.end();
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// A box whose colour changes from one side (or corner) to the other.
void shade(const LLRect& box, const LLColor4& topLeft, const LLColor4& topRight, const LLColor4& bottomLeft, const LLColor4& bottomRight)
{
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.color4fv(topLeft.mV);
    gGL.vertex2f(F32(box.mLeft), F32(box.mTop));
    gGL.color4fv(bottomLeft.mV);
    gGL.vertex2f(F32(box.mLeft), F32(box.mBottom));
    gGL.color4fv(topRight.mV);
    gGL.vertex2f(F32(box.mRight), F32(box.mTop));
    gGL.color4fv(bottomRight.mV);
    gGL.vertex2f(F32(box.mRight), F32(box.mBottom));
    gGL.end();
}

// Rain behind the glass: the window's frames and the curtains go back on top.
void rain(const Stage& s, F32 alpha)
{
    constexpr F32 tall = 560.f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    const LLLocalClipRect clip(s.rect(380, 220, 900, tall));
    gGL.begin(LLRender::TRIANGLES);
    for (S32 i = 0; i < 330; ++i)
    {
        const F32 z = .35f + F32(i * 7 % 10) / 15.f;
        const F32 y = F32(std::fmod(F64(i * 211 % 560) + state().clock * 820. * z, F64(tall)));
        const F32 x = 380.f + F32(std::fmod(i * 137.5, 900.)) - y * .05f;
        const F32 half = (1.7f * z + .4f) * .5f;
        const F32 x0 = s.x(x - half), x1 = s.x(x + half), lean = 2.4f * z * s.k;
        const F32 y0 = s.y(220.f + y), y1 = s.y(220.f + y + 46.f * z);
        gGL.color4f(.808f, .871f, 1.f, .44f * z * alpha);
        gGL.vertex2f(x0, y0); gGL.vertex2f(x0 - lean, y1); gGL.vertex2f(x1 - lean, y1);
        gGL.vertex2f(x0, y0); gGL.vertex2f(x1 - lean, y1); gGL.vertex2f(x1, y0);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

// Lays a flat box onto four corners (top left, top right, bottom right, bottom
// left), in perspective, for everything drawn while it exists.
class Laid
{
public:
    Laid(const LLRect& flat, const std::array<LLVector2, 4>& to)
    {
        // Widgets add their place on screen before the matrix sees a corner, so
        // both shapes are measured in whole-window pixels.
        const auto origin = gGL.getUITranslation();
        const auto scale = gGL.getUIScale();
        const auto px = [&](const LLVector2& p) { return (origin.mV[VX] + p.mV[VX]) * scale.mV[VX]; };
        const auto py = [&](const LLVector2& p) { return (origin.mV[VY] + p.mV[VY]) * scale.mV[VY]; };
        const F32 x0 = px(to[0]), x1 = px(to[1]), x2 = px(to[2]), x3 = px(to[3]);
        const F32 y0 = py(to[0]), y1 = py(to[1]), y2 = py(to[2]), y3 = py(to[3]);
        const F32 dx1 = x1 - x2, dx2 = x3 - x2, dx3 = x0 - x1 + x2 - x3;
        const F32 dy1 = y1 - y2, dy2 = y3 - y2, dy3 = y0 - y1 + y2 - y3;
        const F32 d = dx1 * dy2 - dx2 * dy1;
        const F32 g = d != 0.f ? (dx3 * dy2 - dx2 * dy3) / d : 0.f, i = d != 0.f ? (dx1 * dy3 - dx3 * dy1) / d : 0.f;
        const F32 a = x1 - x0 + g * x1, b = x3 - x0 + i * x3, c = y1 - y0 + g * y1, e = y3 - y0 + i * y3;
        // From the flat box's pixels: u runs along it and v runs down it, 0 to 1.
        const F32 L = (origin.mV[VX] + flat.mLeft) * scale.mV[VX], T = (origin.mV[VY] + flat.mTop) * scale.mV[VY];
        const F32 W = llmax(1.f, flat.getWidth() * scale.mV[VX]), H = llmax(1.f, flat.getHeight() * scale.mV[VY]);
        const F32 u = -L / W, v = T / H;
        const GLfloat m[16] = {
            a / W, c / W, 0.f, g / W,
            -b / H, -e / H, 0.f, -i / H,
            0.f, 0.f, 1.f, 0.f,
            a * u + b * v + x0, c * u + e * v + y0, 0.f, g * u + i * v + 1.f};
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.pushMatrix();
        gGL.multMatrix(m);
    }
    ~Laid()
    {
        gGL.matrixMode(LLRender::MM_MODELVIEW);
        gGL.popMatrix();
    }
    Laid(const Laid&) = delete;
    Laid& operator=(const Laid&) = delete;
};

// The newest line from What's new, up to its first full stop.
std::string headline()
{
    const auto& releases = AeloWhatsNew::releases();
    if (releases.empty() || releases.front().items.empty()) return {};
    const auto& item = releases.front().items.back();
    const auto end = item.find(". ");
    auto line = end == std::string::npos ? item : item.substr(0, end);
    if (!line.empty() && line.back() == '.') line.pop_back();
    return line;
}

void television(const Stage& s, F32 alpha)
{
    const std::array<LLVector2, 4> corners{{{s.x(1714), s.y(409)}, {s.x(1909), s.y(391)}, {s.x(1909), s.y(567)}, {s.x(1714), s.y(555)}}};
    const LLRect flat = s.rect(1714, 400, 195, 170);
    const Laid laid(flat, corners);
    const LLColor4 face = fade(LLColor4(.090f, .125f, .184f, 1.f), alpha);
    Draw::rounded(flat, 0.f, face, face);
    const S32 pad = ll_round(14.f * s.k), room = flat.getWidth() - 2 * pad;
    if (room < 70) return;
    const auto* small = AeloLoginDraw::font("Small", false);
    const auto* big = s.k > .85f ? AeloLoginDraw::titleFont() : s.k > .6f ? AeloLoginDraw::bodyFont(true) : AeloLoginDraw::smallFont(true);
    const S32 step = big->getLineHeight() + 1;
    S32 y = flat.mTop - pad - ll_round(small->getLineHeight() * .5f);
    AeloLoginDraw::text(small, "What\xE2\x80\x99s new", flat.mLeft + pad, y, fade(amber, alpha), LLFontGL::LEFT, room);
    y -= ll_round(small->getLineHeight() * .5f) + step / 2 + ll_round(4.f * s.k);
    const size_t lines = size_t(llclamp((y + step / 2 - flat.mBottom - pad) / llmax(1, step), 1, 5));
    for (const auto& line : wrap(big, headline(), room, lines))
    {
        AeloLoginDraw::text(big, line, flat.mLeft + pad, y, fade(LLColor4(.933f, .953f, 1.f, 1.f), alpha), LLFontGL::LEFT, room);
        y -= step;
    }
}

// The word and the dot on the record's label, turning while the music plays.
void recordLabel(const Stage& s, F32 alpha)
{
    const F32 x = s.x(504), y = s.y(636);
    const Draw::Placed squash(x, y, 0.f, s.k, s.k * .40f, x, y);
    const Draw::Placed turn(x, y, -state().turn * 360.f, 1.f, 1.f, x, y);
    const LLColor4 print = fade(LLColor4(.353f, .078f, .035f, 1.f), alpha);
    AeloLoginDraw::text(AeloLoginDraw::font("LoginField", true), "AELO", ll_round(x), ll_round(y) + 48, print, LLFontGL::HCENTER);
    Draw::ellipse(LLRect(ll_round(x) - 10, ll_round(y) - 38, ll_round(x) + 14, ll_round(y) - 62), print);
}

// One half of the doors, slid aside and cut off by the frame it slides into.
void door(const Stage& s, F32 from, F32 to, F32 slide, F32 alpha)
{
    const auto& texture = state().pictures[Doors];
    constexpr F32 left = 716.f, right = 1264.f, span = right - left;
    const F32 x0 = llmax(left, from + slide), x1 = llmin(right, to + slide);
    if (texture.isNull() || x1 <= x0 || !gGL.getTexUnit(0)->bind(texture.get())) return;
    const auto lintel = [](F32 x) { return 16.f + (x - left) * 38.f / span; };
    const F32 u0 = (x0 - slide - left) / span, u1 = (x1 - slide - left) / span;
    gGL.color4f(1.f, 1.f, 1.f, alpha);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    gGL.texCoord2f(u0, 1.f - lintel(x0) / pictureHeight); gGL.vertex2f(s.x(x0), s.y(lintel(x0)));
    gGL.texCoord2f(u0, 0.f); gGL.vertex2f(s.x(x0), s.y(pictureHeight));
    gGL.texCoord2f(u1, 1.f - lintel(x1) / pictureHeight); gGL.vertex2f(s.x(x1), s.y(lintel(x1)));
    gGL.texCoord2f(u1, 0.f); gGL.vertex2f(s.x(x1), s.y(pictureHeight));
    gGL.end();
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

bool musicPlaying()
{
    return gSavedSettings.getBOOL("AurexaLoginMusic") && gSavedSettings.getF32("AurexaLoginMusicVolume") > 0.f &&
        !gSavedSettings.getBOOL("MuteAudio") && !gSavedSettings.getBOOL("MuteMusic");
}

// Moves the clock on once a frame, and not at all while you are elsewhere.
void advance()
{
    auto& s = state();
    const F64 now = secondsNow();
    const F64 step = llclamp(now - s.last, 0., .05);
    if (step <= 0.) return;
    s.last = now;
    const F32 wanted = gSavedSettings.getBOOL("AeloLobbyDusk") ? 1.f : 0.f;
    if (s.dusk < 0.f || still()) s.dusk = wanted;
    else s.dusk += llclamp(wanted - s.dusk, -F32(step) / .8f, F32(step) / .8f);
    if (still() || !gFocusMgr.getAppHasFocus()) return;
    s.clock += step;
    if (musicPlaying()) s.turn = std::fmod(s.turn + F32(step / 1.8), 1.f);
}

LLPointer<LLImageRaw> readPicture(const std::string& path)
{
    LLPointer<LLImageFormatted> file;
    if (path.size() > 4 && path.compare(path.size() - 4, 4, ".png") == 0) file = new LLImagePNG;
    else file = new LLImageJPEG;
    LLPointer<LLImageRaw> raw = new LLImageRaw;
    if (!file->load(path) || !file->decode(raw, 0.f) || raw->isBufferInvalid()) return {};
    const auto whole = [](S32 side) { return side >= 64 && side <= 4096 && (side & (side - 1)) == 0; };
    if (!whole(raw->getWidth()) || !whole(raw->getHeight())) return {};
    return raw;
}

std::string pictureFile(S32 layer)
{
    return gDirUtilp->add(gDirUtilp->getExpandedFilename(LL_PATH_DEFAULT_SKIN, "textures", "aurexa"), "lobby", sources[layer].file);
}

void keep(S32 layer, const LLPointer<LLImageRaw>& raw)
{
    if (raw.isNull()) return;
    auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), true);
    if (texture.isNull() || !texture->hasGLTexture()) return;
    texture->setAddressMode(LLTexUnit::TAM_CLAMP);
    texture->setFilteringOption(LLTexUnit::TFO_TRILINEAR);
    state().pictures[layer] = texture;
}
}

Stage stage(const LLRect& area)
{
    const F32 w = F32(llmax(1, area.getWidth())), h = F32(llmax(1, area.getHeight()));
    // Everything you can click lies between 130 and 950 down the picture.
    const F32 k = llmin(llmax(w / pictureWidth, h / pictureHeight), llmin(w / pictureWidth, h / 820.f));
    Stage s;
    s.k = k;
    s.left = area.mLeft + (w - pictureWidth * k) * .5f;
    s.top = area.mTop - (h - pictureHeight * k) * .5f;
    return s;
}

bool on()
{
    static LLCachedControl<bool> room(gSavedSettings, "AeloLobbyRoom", false);
    static LLCachedControl<bool> flux(gSavedSettings, "AeloLoginFlux", false);
    return room() && !flux();
}

bool quick()
{
    static LLCachedControl<bool> quickly(gSavedSettings, "AeloLobbyQuick", false);
    return quickly();
}

bool still()
{
    return AeloAppearance::tokens.reduceMotion || gSavedSettings.getBOOL("AurexaReducedMotion");
}

void prepare()
{
    auto& s = state();
    if (s.asked) return;
    const auto main = LL::WorkQueue::getInstance("mainloop"), worker = LL::WorkQueue::getInstance("General");
    if (!main || !worker) return;
    s.asked = true;
    for (S32 i = 0; i < LayerCount; ++i)
    {
        if (s.pictures[i].notNull()) continue;
        const auto path = pictureFile(i);
        // A picture that will not load only means that scene is not shown.
        main->postTo(worker, [path] { return readPicture(path); }, [i, generation = s.generation](LLPointer<LLImageRaw> raw)
        {
            if (generation == state().generation) keep(i, raw);
        });
    }
}

void prepareRoom()
{
    const bool dusk = gSavedSettings.getBOOL("AeloLobbyDusk");
    for (const Layer layer : {Room, Front, Dusk})
        if (state().pictures[layer].isNull() && (layer != Dusk || dusk)) keep(layer, readPicture(pictureFile(layer)));
}

bool ready(View view)
{
    const auto& p = state().pictures;
    switch (view)
    {
    case View::Room: return p[Room].notNull() && p[Front].notNull();
    case View::Record: return p[Record].notNull();
    case View::Elevator: return p[Open].notNull() && p[Doors].notNull() && p[Plant].notNull();
    }
    return false;
}

void draw(const LLRect& area, View view, F32 alpha, F32 zoom, F32 open)
{
    if (!ready(view) || alpha <= .003f || area.getWidth() < 32 || area.getHeight() < 32) return;
    advance();
    const LLLocalClipRect clip(area);
    const LLColor4 behind = fade(LLColor4(.047f, .035f, .035f, 1.f), alpha);
    Draw::rounded(area, 0.f, behind, behind);
    Stage s = stage(area);
    s.left -= pictureWidth * s.k * (zoom - 1.f) * .5f;
    s.top += pictureHeight * s.k * (zoom - 1.f) * .5f;
    s.k *= zoom;
    switch (view)
    {
    case View::Room:
    {
        picture(Room, s, alpha);
        const bool raining = gSavedSettings.getBOOL("AeloLobbyRain");
        picture(Dusk, s, alpha * smooth(llmax(0.f, state().dusk)));
        if (raining)
        {
            rain(s, alpha);
            picture(Front, s, alpha);
        }
        const F32 breath = still() ? 1.f : .86f + .14f * F32(std::cos(state().clock * F_TWO_PI / 6.));
        glow(s.x(345), s.y(585), 235.f * s.k, LLColor4(1.f, .690f, .361f, 1.f), .34f * breath * alpha);
        television(s, alpha);
        break;
    }
    case View::Record:
        picture(Record, s, alpha);
        recordLabel(s, alpha);
        break;
    case View::Elevator:
        picture(Open, s, alpha);
        if (open < 1.f)
        {
            door(s, 716.f, 1000.f, -280.f * open, alpha);
            door(s, 1000.f, 1264.f, 264.f * open, alpha);
            picture(Plant, s, alpha);
        }
        break;
    }
    // A window wider or taller than the picture: its edges fade away.
    const S32 left = ll_round(s.left), right = ll_round(s.x(pictureWidth)), top = ll_round(s.top), bottom = ll_round(s.y(pictureHeight));
    const S32 soft = ll_round(150.f * s.k);
    const LLColor4 none = fade(behind, 0.f);
    if (left > area.mLeft) shade(LLRect(left - 1, area.mTop, left + soft, area.mBottom), behind, none, behind, none);
    if (right < area.mRight) shade(LLRect(right - soft, area.mTop, right + 1, area.mBottom), none, behind, none, behind);
    if (top < area.mTop) shade(LLRect(area.mLeft, top + 1, area.mRight, top - soft), behind, behind, none, none);
    if (bottom > area.mBottom) shade(LLRect(area.mLeft, bottom + soft, area.mRight, bottom - 1), none, none, behind, behind);
    // The lamp is bright right behind the name in the corner.
    if (view == View::Record)
    {
        const LLColor4 dark = fade(behind, .8f);
        shade(LLRect(area.mLeft, area.mTop, area.mRight, area.mTop - ll_round(190.f * s.k)), dark, dark, none, none);
    }
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

Type type(const LLRect& area)
{
    using AeloLoginDraw::font;
    Type t;
    if (area.getWidth() >= 1500 && area.getHeight() >= 840)
    {
        t.title = font("AeloLobbyTitle", true);
        t.body = font("AeloLoginTitle", false);
        t.strong = font("AeloLoginTitle", true);
        t.small = font("AeloLobbySmall", false);
        t.go = font("LoginField", true);
        return t;
    }
    t.u = area.getHeight() < 640 ? .66f : .78f;
    t.title = font("Huge", true);
    t.body = font("Large", false);
    t.strong = font("Large", true);
    t.small = font("Small", false);
    t.go = font("AeloLoginTitle", true);
    return t;
}

std::vector<std::string> wrap(const LLFontGL* font, const std::string& value, S32 maxWidth, size_t maxLines)
{
    std::vector<std::string> lines;
    std::string line;
    size_t start = 0;
    while (start < value.size())
    {
        // The last line allowed keeps the rest; drawing it shortens it with dots.
        if (lines.size() + 1 >= maxLines) { line += (line.empty() ? "" : " ") + value.substr(start); break; }
        size_t end = value.find(' ', start);
        if (end == std::string::npos) end = value.size();
        const std::string word = value.substr(start, end - start);
        const std::string longer = line.empty() ? word : line + " " + word;
        if (!line.empty() && font->getWidth(longer) > maxWidth) { lines.push_back(line); line = word; }
        else line = longer;
        start = end + 1;
    }
    if (!line.empty()) lines.push_back(line);
    return lines;
}

void sheet(const LLRect& box, F32 radius, F32 alpha)
{
    for (S32 i = 3; i > 0; --i)
    {
        LLRect shade = box;
        shade.stretch(i * 5);
        shade.translate(0, -i * 4);
        const LLColor4 soft(0.f, 0.f, 0.f, .09f * alpha);
        Draw::rounded(shade, radius + i * 5.f, soft, soft);
    }
    const LLColor4 face = fade(pane, alpha);
    Draw::rounded(box, radius, face, face);
}

bool drawRide(const LLRect& area, F32 alpha, const std::string& doing, const std::string& heading, const std::string& message)
{
    auto& s = state();
    const auto at = LLStartUp::getStartupState();
    if (at < STATE_STARTED) s.riding = on() && !quick() && ready(View::Elevator);
    if (!s.riding || !ready(View::Elevator)) return false;
    s.quiet = 0;

    // The doors open when Second Life has accepted the sign-in, and not before.
    const F64 now = secondsNow();
    if (at < STATE_WORLD_INIT) s.doorsAt = -1.;
    else if (s.doorsAt < 0.) s.doorsAt = now;
    const F32 open = s.doorsAt < 0. ? 0.f : still() ? 1.f : smooth(F32(now - s.doorsAt) / 1.5f);
    draw(area, View::Elevator, alpha, 1.f, open);

    // What the viewer is doing, from its own start-up steps.
    struct Step { const char *now, *done; EStartupState until; };
    constexpr std::array<Step, 4> steps{{
        {"Signing in", "Signed in", STATE_WORLD_INIT},
        {"Preparing the world", "Preparing the world", STATE_WORLD_WAIT},
        {"Connecting to the region", "Connecting to the region", STATE_INVENTORY_SEND},
        {"Loading your clothing", "Loading your clothing", STATE_CLEANUP}}};
    const Type t = type(area);
    const Stage place = stage(area);
    const S32 pad = t.px(30), stepH = t.px(46), w = llmin(t.px(520), area.getWidth() - 32);
    const S32 h = pad * 2 + t.px(82) + stepH * S32(steps.size()) + t.px(34);
    const S32 right = llmin(area.mRight - 16, ll_round(place.x(1850)));
    const S32 top = llclamp(ll_round(place.y(230)), area.mBottom + h + 16, llmax(area.mBottom + h + 16, area.mTop - 16));
    const LLRect box(right - w, top, right, top - h);
    sheet(box, 26.f * t.u, alpha);
    const S32 x = box.mLeft + pad, room = w - 2 * pad;
    S32 y = box.mTop - pad - t.px(18);
    AeloLoginDraw::text(t.title, "Going up", x, y, fade(cream, alpha), LLFontGL::LEFT, room);
    y -= t.px(38);
    AeloLoginDraw::text(t.small, heading, x, y, fade(dim, alpha), LLFontGL::LEFT, room);
    y -= t.px(50);
    bool current = false;
    for (const auto& step : steps)
    {
        const bool done = at >= step.until, active = !done && !current;
        if (active) current = true;
        const S32 dot = llmax(4, t.px(7));
        const LLRect mark(x, y + dot, x + 2 * dot, y - dot);
        if (done) Draw::ellipse(mark, fade(amber, alpha));
        else AeloLoginDraw::ring(mark, F32(dot), active ? 4.f * t.u : 2.f, fade(active ? amber : dim, alpha));
        AeloLoginDraw::text(active ? t.strong : t.body, done ? step.done : step.now, mark.mRight + t.px(14), y,
            fade(done || active ? cream : dim, alpha), LLFontGL::LEFT, room - 2 * dot - t.px(14));
        y -= stepH;
    }
    // The viewer's own words for this moment, small.
    AeloLoginDraw::text(t.small, doing, x, y - t.px(2), fade(dim, alpha), LLFontGL::LEFT, room);

    // The grid's message of the day, quietly.
    if (!message.empty())
    {
        std::string line = message;
        std::replace(line.begin(), line.end(), '\n', ' ');
        const S32 mw = llmin(area.getWidth() - 260, 900, t.small->getWidth(line) + 36);
        if (mw > 80)
        {
            const LLRect strip(area.getCenterX() - mw / 2, area.mBottom + 46, area.getCenterX() + mw / 2, area.mBottom + 14);
            const LLColor4 face = fade(pane, alpha * .8f);
            Draw::rounded(strip, 16.f, face, face);
            AeloLoginDraw::text(t.small, line, strip.getCenterX(), strip.getCenterY(), fade(dim, alpha), LLFontGL::HCENTER, mw - 28);
        }
    }
    return true;
}

void idle()
{
    auto& s = state();
    if (!s.asked || ++s.quiet < 30) return;
    // In-world, and the last picture has faded: give the memory back.
    s.riding = false;
    s.asked = false;
    ++s.generation;
    s.pictures.fill(nullptr);
}
}
