/** Photo mode's tool pages: Looks, Effects, Light, Sky, Lens, Frame, Pose and More,
 * and the finished frames drawn over the picture. LGPL-2.1-only.
 *
 * The pages are drawn each frame from what is true right now, so nothing can
 * fall out of step. Everything that has a classic control commits that
 * control; looks, effects, lamps and frames live in AeloPhotoFX. */
#include "llviewerprecompiledheaders.h"
#include "rpphotostudio.h"
#include "llaeloface.h"
#include "llaelotrack.h"
#include "llaelocamerafollow.h"
#include "llaelocamerafollowpolicy.h"
#include "rpphotodraw.h"
#include "rpphotosky.h"
#include "llaelophotofx.h"
#include "llaelophotostudio.h"
#include "llaeloposestand.h"
#include "llaurexarlv.h"
#include "llagent.h"
#include "llclipboard.h"
#include "llcheckboxctrl.h"
#include "llcombobox.h"
#include "llimage.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llscrolllistcell.h"
#include "llscrolllistitem.h"
#include "llviewercontrol.h"
#include "llviewerparcelmgr.h"
#include "llviewertexture.h"
#include <algorithm>
#include <ctime>
#include <map>

using namespace RPPhotoDraw;
namespace Looks = AeloPhotoLooks;
namespace Sky = RPPhotoSky;
namespace SkyPolicy = RPPhotoSkyPolicy;

namespace
{
std::string percent(F32 v) { return std::to_string(S32(std::lround(v * 100.f))); }
// Colour wheel arithmetic: the colour round the wheel, how strong and how bright, each 0 to 1.
LLColor4 hsv(F32 h, F32 s, F32 v)
{
    const auto part = [h, s, v](F32 n) { const F32 k = std::fmod(n + h * 6.f, 6.f); return v - v * s * llclamp(llmin(k, 4.f - k), 0.f, 1.f); };
    return LLColor4(part(5.f), part(3.f), part(1.f), 1.f);
}
void toHSV(const LLColor4& c, F32& h, F32& s, F32& v)
{
    const F32 r = c.mV[0], g = c.mV[1], b = c.mV[2], most = llmax(r, llmax(g, b)), least = llmin(r, llmin(g, b)), d = most - least;
    v = most;
    s = most > 0.f ? d / most : 0.f;
    if (d < .0001f) return;                      // grey keeps the place it had
    F32 six = most == r ? (g - b) / d : most == g ? (b - r) / d + 2.f : (r - g) / d + 4.f;
    if (six < 0.f) six += 6.f;
    h = six / 6.f;
}
S32 pack(const LLColor4& c)
{
    const auto part = [&c](size_t i) { return llclamp(S32(std::lround(c.mV[i] * 255.f)), 0, 255); };
    return (part(0) << 16) | (part(1) << 8) | part(2);
}
LLColor4 unpack(S32 rgb) { return LLColor4(F32((rgb >> 16) & 255) / 255.f, F32((rgb >> 8) & 255) / 255.f, F32(rgb & 255) / 255.f, 1.f); }
std::string hex(const LLColor4& c) { return llformat("#%06X", static_cast<unsigned int>(pack(c))); }
bool alike(const LLColor4& a, const LLColor4& b) { return std::fabs(a.mV[0] - b.mV[0]) + std::fabs(a.mV[1] - b.mV[1]) + std::fabs(a.mV[2] - b.mV[2]) < .009f; }
// Where each wheel's handle was put. White, grey and black have no place of their own on a wheel.
struct Spot { F32 h = 0.f, s = 0.f, v = 1.f; LLColor4 made{-1.f, -1.f, -1.f, 1.f}; };
std::map<std::string, Spot>& spots() { static std::map<std::string, Spot> all; return all; }
S32 sFrameColour = 0;      // the Frame page's wheel: 0 the words, 1 the paper or the bars
S32 sOpenEffect = -1;      // the effect whose own controls are open
bool sTrackView = false;   // the Pose page shows Tracking
bool sTrackAvatar = false; // and there, what your avatar follows rather than what the camera follows

// Tracking, the camera's side: it stays with one part of a person, or with an object.
template <class Sheet> void followPage(Sheet& page, const std::function<void(const std::string&)>& say)
{
    namespace Follow = AeloCameraFollowPolicy;
    const int kind = AeloCameraFollow::kind(), picking = AeloCameraFollow::picking();
    page.heading("The camera follows", 2);
    page.chips({"Nothing", "Me", "Someone", "An object"}, picking == 1 ? int(Follow::Someone) : picking == 2 ? int(Follow::Object) : kind, [say](S32 i)
    {
        if (i == Follow::Nothing) { AeloCameraFollow::stop(); say("The camera is free again"); }
        else if (i == Follow::Me) say(AeloCameraFollow::followMe() ? "The camera follows " + AeloCameraFollow::what() : std::string("Your avatar is still loading \xC2\xB7 try again in a moment"));
        else { AeloCameraFollow::pickNext(i - 1); say(i == Follow::Someone ? "Click a person in the world" : "Click an object in the world"); }
    });
    page.note(picking == 1 ? "Click the person the camera should stay with."
        : picking == 2 ? "Click the object the camera should stay with: a car, a pet, a ball, anything that moves."
        : kind ? "Following " + AeloCameraFollow::what() + "."
        : "Choose who or what the camera stays with. It keeps following while they pose, dance or drive.");
    if (kind != Follow::Object && picking != 2)
    {
        page.heading("Which part", 6);
        std::vector<std::string> parts;
        for (const auto& bone : Follow::kBones) parts.emplace_back(bone.name);
        page.chips(parts, AeloCameraFollow::bone(), [say](S32 i)
        {
            AeloCameraFollow::setBone(i);
            if (AeloCameraFollow::on()) say("The camera follows " + AeloCameraFollow::what());
        });
    }
    page.heading("How it follows", 6);
    const int how = AeloCameraFollow::how();
    page.chips({"Moves with it", "Stays and turns"}, how, [](S32 i) { AeloCameraFollow::setHow(i); });
    page.note(how == Follow::Ride ? "The camera is carried along and keeps its distance and angle."
        : "The camera stays where you put it and turns to keep it in the picture.");
    if (how == Follow::Ride)
    {
        const bool turns = AeloCameraFollow::turns();
        page.toggle("Swing round as it turns", turns, [turns] { AeloCameraFollow::setTurns(!turns); });
    }
    const F32 response = llclamp(gSavedSettings.getF32("AurexaTrackingResponse"), 0.f, 1.f);
    const F32 bounce = llclamp(gSavedSettings.getF32("AurexaTrackingBounce"), 0.f, 1.f);
    const F32 height = llclamp(gSavedSettings.getF32("AurexaTrackingHeight"), -1.5f, 1.5f);
    const F32 tight = F32(Follow::tightOf(response));
    page.slider("How tightly", tight < .34f ? "Loose" : tight < .7f ? "Easy" : tight < .95f ? "Tight" : "Rigid", tight,
        [](F32 v) { gSavedSettings.setF32("AurexaTrackingResponse", F32(Follow::responseOf(v))); });
    page.slider("Bounce", bounce < .02f ? "None" : llformat("%d%%", ll_round(bounce * 100.f)), bounce,
        [](F32 v) { gSavedSettings.setF32("AurexaTrackingBounce", v < .02f ? 0.f : v); });
    page.slider("Raise or lower", height == 0.f ? "Level" : llformat("%+.2f m", height), F32(Follow::heightSlider(height)),
        [](F32 v) { gSavedSettings.setF32("AurexaTrackingHeight", F32(Follow::heightOf(v))); });
    if (kind || picking) page.button("Stop following", [say] { AeloCameraFollow::stop(); say("The camera is free again"); });
    page.note("Hold Alt and drag to circle round it, and scroll to move in or out. It keeps following with the interface hidden.");
}

// Tracking: the head, the eyes, the upper body and the arms follow the camera, the pointer or a spot.
template <class Sheet> void trackPage(Sheet& page, const std::function<void(const std::string&)>& say)
{
    namespace Track = AeloTrackPolicy;
    page.heading("What follows", 2);
    static const std::array<const char*, Track::kParts> names{"Head", "Eyes", "Upper body", "Left arm reaches", "Right arm reaches"};
    for (int part = 0; part < Track::kParts; ++part)
    {
        const bool on = AeloTrack::on(part);
        page.toggle(names[size_t(part)], on, [part, on] { AeloTrack::set(part, !on); });
    }
    page.heading("It follows", 6);
    const int target = AeloTrack::target();
    page.chips({"The camera", "The pointer", "A held spot"}, target, [say](S32 i)
    {
        AeloTrack::setTarget(i);
        say(i == Track::Camera ? "Following the camera wherever you move it" : i == Track::Pointer ? "Following the pointer \xC2\xB7 point at anything in the world"
            : "Holding that spot \xC2\xB7 move the camera anywhere");
    });
    page.note(target == Track::Pointer ? "Point at anything in the world. Choose A held spot to keep looking there."
        : target == Track::Held ? "It keeps looking at the spot it had when you chose this, so you can shoot from another side."
        : "Looking into the lens, wherever the camera goes.");
    const F32 reach = AeloTrack::reach(), quick = AeloTrack::quick();
    page.slider("How far it turns", llformat("%d%%", ll_round(Track::reachOf(reach) * 100.f)), reach, [](F32 v) { AeloTrack::setReach(v); });
    page.slider("How quickly", quick < .34f ? "Slow" : quick < .67f ? "Easy" : "Quick", quick, [](F32 v) { AeloTrack::setQuick(v); });
    if (AeloTrack::following()) page.button("Stop tracking", [say] { AeloTrack::stop(); say("Tracking off"); });
    page.note("It lies over any pose or animation, only you see it, and it is in your photos.");
}
constexpr const char* kTune = "path:4,7 20,7|4,12 20,12|4,17 20,17|c9,7,1.8|c15,12,1.8|c7,17,1.8";
LLColor4 lampColour(const std::array<float, 3>& t) { return LLColor4(std::sqrt(t[0]), std::sqrt(t[1]), std::sqrt(t[2]), 1.f); }
std::string today(const char* format)
{
    const std::time_t now = std::time(nullptr);
    std::tm local{};
#if LL_WINDOWS
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    char text[64] = {};
    std::strftime(text, sizeof text, format, &local);
    return text;
}
std::string place()
{
    std::string name = LLViewerParcelMgr::getInstance()->getAgentParcelName();
    LLStringUtil::trim(name);
    return name.empty() ? std::string("Second Life") : name;
}
struct Pose { const char* key; const char* name; const char* path; };
constexpr std::array<Pose, 11> poses{{
    {"down_together", "Relaxed", "path:c12,4,2.2|12,7 12,14|9,14 10,9 12,8 14,9 15,14|12,14 10.8,21|12,14 13.2,21"},
    {"straight_apart", "Standing tall", "path:c12,4,2.2|12,7 12,14|8.5,15 10,8.5 14,8.5 15.5,15|12,14 8,21|12,14 16,21"},
    {"downward_together", "Arms low", "path:c12,4,2.2|12,7 12,14|6.5,13.5 10,8.5 14,8.5 17.5,13.5|12,14 10.8,21|12,14 13.2,21"},
    {"downward_apart", "Wide stance", "path:c12,4,2.2|12,7 12,14|6.5,13.5 10,8.5 14,8.5 17.5,13.5|12,14 7.5,21|12,14 16.5,21"},
    {"forward_together", "Reaching out", "path:c10,4,2.2|10,7 10,14|10,8.5 18,9.5|10,10 17,12|10,14 9,21|10,14 11.5,21"},
    {"forward_apart", "Reach, wide", "path:c10,4,2.2|10,7 10,14|10,8.5 18,9.5|10,10 17,12|10,14 6,21|10,14 14,21"},
    {"upward_together", "Arms up", "path:c12,6,2.2|12,9 12,15|7.5,2.5 10,9.5 14,9.5 16.5,2.5|12,15 10.8,21.5|12,15 13.2,21.5"},
    {"upward_apart", "Arms up, wide", "path:c12,6,2.2|12,9 12,15|6,3 10,9.5 14,9.5 18,3|12,15 8,21.5|12,15 16,21.5"},
    {"t_pose", "Open arms", "path:c12,4,2.2|12,7 12,14|4,9 20,9|12,14 10.8,21|12,14 13.2,21"},
    {"down_sitting", "Sitting", "path:c9,5,2.2|9,8 9.5,15 16,15 16.5,21|9,10 13,13.5|5,15 5,21"},
    {"straight_sitting", "Sitting tall", "path:c9,4.5,2.2|9,7.5 9,15 16,15 16,21|9,9 10,14|5,15 5,21"},
}};
struct Door { const char* action; const char* name; const char* hint; const char* path; };
constexpr std::array<Door, 11> doors{{
    {"windlight", "Sky presets and water", "Your own skies, water and day cycles", "path:c12,12,4|12,2.5 12,5|12,19 12,21.5|2.5,12 5,12|19,12 21.5,12|5.3,5.3 7,7|17,17 18.7,18.7|5.3,18.7 7,17|17,7 18.7,5.3"},
    {"lighting", "Light and weather", "Region light, personal light, weather", "path:6,15 4,13 4.5,10 7,9 9,5.5 13,5 16,7.5 19,9.5 19.5,13 17.5,15 6,15|8,18 7,21|12,18 11,21|16,18 15,21"},
    {"graphics", "Graphics", "Shadows, reflections, glow, exposure", "path:3,5 21,5 21,17 3,17 3,5|8,21 16,21|12,17 12,21"},
    {"camera", "Camera controls", "Roll, orbit, follow, focus distance", "path:c12,12,9|12,3 12,7|12,17 12,21|3,12 7,12|17,12 21,12"},
    {"effects", "Colour tuning", "Film colours, exposure, sharpness, grain", "path:4,7 20,7|4,12 20,12|4,17 20,17|c9,7,1.8|c15,12,1.8|c7,17,1.8"},
    {"composition", "Guides and names", "Guide style, hide names and HUDs", "path:4,4 20,4 20,20 4,20 4,4|12,4 12,20|4,12 20,12"},
    {"scenes", "Saved views", "Viewpoints and moving camera paths", "path:6,21 6,4 18,4 18,21 12,16 6,21"},
    {"output", "Who is in the picture", "Keep or hide people, cut-outs, exact size", "path:c9,8,3.2|3,20 4,15 9,13.5 14,15 15,20|16,5 18,8 16,11|18,14 20.5,16 21,20"},
    {"shared", "Shoot with friends", "Everyone at the same shoot, in step", "path:c8,8,2.8|c16,8,2.8|2.5,19 4,14.5 8,13 12,14.5 16,13 20,14.5 21.5,19"},
    {"review", "This session's photos", "Look through, save a copy, share", "path:4,6 20,6 20,20 4,20 4,6|7,3 17,3|4,16 9,11.5 13,15 16,12.5 20,16"},
    {"photo-vault", "Photo Vault", "Local photos in Inventory", "path:3,5 21,5 21,19 3,19 3,5|3,9 21,9|9,12 15,12"},
}};
}

// A page under construction: a cursor that moves down, and what is under the pointer.
struct RPPhotoStudio::Controller::Page
{
    Controller& c;
    LLRect view;
    S32 x, w, y, mx, my;
    bool inside;

    bool seen(const LLRect& b) const { return b.mBottom < view.mTop && b.mTop > view.mBottom; }
    bool hot(const LLRect& b) const { return inside && b.pointInRect(mx, my); }
    LLRect take(S32 height, S32 gap = 0) { const LLRect b(x, y, x + w, y - height); y -= height + gap; return b; }
    void press(LLRect b, std::function<void()> click)
    {
        b.intersectWith(view);
        if (b.getWidth() > 2 && b.getHeight() > 2) c.addHit(b, std::move(click));
    }
    void heading(const std::string& text, S32 above = 14)
    {
        y -= above;
        const LLRect b = take(22, 4);
        if (seen(b)) label(fontSmall(true), text, b.mLeft, b.getCenterY(), soft, LLFontGL::LEFT, w);
    }
    void note(const std::string& text)
    {
        for (const auto& row : lines(fontSmall(), text, w)) { const LLRect b = take(17); if (seen(b)) label(fontSmall(), row, b.mLeft, b.getCenterY(), soft, LLFontGL::LEFT); }
        y -= 6;
    }
    // The track of a slider; value and result run from 0 to 1.
    void track(const LLRect& b, F32 value, const LLColor4& tone, std::function<void(F32)> set)
    {
        value = llclamp(value, 0.f, 1.f);
        const S32 cy = b.getCenterY(), l = b.mLeft + 7, r = b.mRight - 7, at = l + S32(F32(r - l) * value);
        fill(LLRect(l - 3, cy + 2, r + 3, cy - 2), 2.f, white(.2f));
        fill(LLRect(l - 3, cy + 2, llmax(at, l), cy - 2), 2.f, tone);
        LLRect grab(b); grab.stretch(0, 5);
        dot(F32(at), F32(cy), hot(grab) ? 8.f : 7.f, paper);
        grab.intersectWith(view);
        if (grab.getHeight() < 6) return;
        ChromeHit hit;
        hit.rect = grab;
        hit.drag = [l, r, set](S32 px, S32) { set(llclamp(F32(px - l) / F32(llmax(1, r - l)), 0.f, 1.f)); };
        c.mChromeHits.push_back(std::move(hit));
    }
    void slider(const std::string& name, const std::string& number, F32 value, std::function<void(F32)> set)
    {
        const LLRect top = take(20), bar = take(20, 8);
        if (!seen(top) && !seen(bar)) return;
        label(fontBody(), name, top.mLeft, top.getCenterY(), ink, LLFontGL::LEFT, w - 50);
        label(fontSmall(), number, top.mRight, top.getCenterY(), soft, LLFontGL::RIGHT);
        track(bar, value, accentColor(), std::move(set));
    }
    void chips(const std::vector<std::string>& names, S32 on, std::function<void(S32)> pick)
    {
        S32 left = x;
        for (size_t i = 0; i < names.size(); ++i)
        {
            const S32 cw = llmin(w, fontSmall(true)->getWidth(names[i]) + 26);
            if (left + cw > x + w) { left = x; y -= 38; }
            const LLRect b(left, y, left + cw, y - 32);
            left += cw + 7;
            if (!seen(b)) continue;
            const bool chosen = S32(i) == on;
            fill(b, 16.f, chosen ? paper : white(hot(b) ? .2f : .11f));
            label(fontSmall(true), names[i], b.getCenterX(), b.getCenterY(), chosen ? onPaper : ink, LLFontGL::HCENTER, cw - 12);
            press(b, [pick, i] { pick(S32(i)); });
        }
        y -= 40;
    }
    // Three to a row. Draw fills the picture; hover may try something out.
    void tiles(S32 count, const std::function<std::string(S32)>& name, const std::function<bool(S32)>& on,
        const std::function<void(S32, const LLRect&)>& draw, const std::function<void(S32)>& pick, const std::function<void(S32)>& hover = {})
    {
        constexpr S32 gap = 9, across = 3;
        const S32 tw = (w - gap * (across - 1)) / across, th = tw * 3 / 4;
        for (S32 i = 0; i < count; i += across)
        {
            S32 tall = 18;
            for (S32 k = i; k < llmin(count, i + across); ++k) tall = llmax(tall, S32(lines(fontSmall(), name(k), tw).size()) * 15 + 3);
            for (S32 k = i; k < llmin(count, i + across); ++k)
            {
                const S32 left = x + (k - i) * (tw + gap);
                const LLRect b(left, y, left + tw, y - th), full(left, y, left + tw, y - th - tall);
                if (!seen(full)) continue;
                draw(k, b);
                const bool chosen = on(k), over = hot(full);
                if (chosen) { LLRect o(b); o.stretch(2); ring(o, 12.f, 2.f, paper); }
                else if (over) ring(b, 10.f, 2.f, white(.55f));
                S32 ty = b.mBottom - 10;
                for (const auto& row : lines(fontSmall(chosen), name(k), tw)) { label(fontSmall(chosen), row, b.mLeft + 1, ty, chosen || over ? ink : soft, LLFontGL::LEFT, tw); ty -= 15; }
                press(full, [pick, k] { pick(k); });
                if (over && hover) hover(k);
            }
            y -= th + tall + 8;
        }
    }
    void toggle(const std::string& name, bool on, std::function<void()> click)
    {
        const LLRect b = take(42, 7);
        if (!seen(b)) return;
        fill(b, 13.f, white(hot(b) ? .14f : .08f));
        label(fontBody(), name, b.mLeft + 13, b.getCenterY(), ink, LLFontGL::LEFT, w - 74);
        const LLRect s(b.mRight - 49, b.getCenterY() + 11, b.mRight - 11, b.getCenterY() - 11);
        fill(s, 11.f, on ? accentColor() : white(.2f));
        dot(F32(on ? s.mRight - 11 : s.mLeft + 11), F32(s.getCenterY()), 8.f, paper);
        press(b, std::move(click));
    }
    void button(const std::string& name, std::function<void()> click, bool main = false)
    {
        const LLRect b = take(38, 8);
        if (!seen(b)) return;
        fill(b, 19.f, main ? paper : white(hot(b) ? .2f : .11f));
        label(fontBody(true), name, b.getCenterX(), b.getCenterY(), main ? onPaper : ink, LLFontGL::HCENTER, w - 20);
        press(b, std::move(click));
    }
    // Two buttons side by side. One with nothing to do yet is dim.
    void pair(const std::string& a, bool aReady, std::function<void()> aClick, const std::string& b, bool bReady, std::function<void()> bClick)
    {
        const LLRect whole = take(38, 8);
        if (!seen(whole)) return;
        const S32 middle = whole.getCenterX();
        const auto one = [this](const LLRect& r, const std::string& name, bool ready, std::function<void()> click)
        {
            fill(r, 19.f, white(!ready ? .05f : hot(r) ? .2f : .11f));
            label(fontBody(true), name, r.getCenterX(), r.getCenterY(), ready ? ink : soft % .55f, LLFontGL::HCENTER, r.getWidth() - 16);
            if (ready) press(r, std::move(click));
        };
        one(LLRect(whole.mLeft, whole.mTop, middle - 4, whole.mBottom), a, aReady, std::move(aClick));
        one(LLRect(middle + 4, whole.mTop, whole.mRight, whole.mBottom), b, bReady, std::move(bClick));
    }
    // One row of equal parts; the open one is white.
    void segments(const std::vector<std::string>& names, S32 on, const std::function<void(S32)>& pick)
    {
        const LLRect bar = take(34, 8);
        if (!seen(bar) || names.empty()) return;
        fill(bar, 17.f, white(.08f));
        const S32 room = bar.getWidth() - 4, n = S32(names.size());
        for (S32 i = 0; i < n; ++i)
        {
            const LLRect b(bar.mLeft + 2 + room * i / n, bar.mTop - 2, bar.mLeft + 2 + room * (i + 1) / n, bar.mBottom + 2);
            const bool chosen = i == on;
            if (chosen) fill(b, 15.f, paper);
            else if (hot(b)) fill(b, 15.f, white(.12f));
            label(fontSmall(true), names[size_t(i)], b.getCenterX(), b.getCenterY(), chosen ? onPaper : ink, LLFontGL::HCENTER, b.getWidth() - 2);
            press(b, [pick, i] { pick(i); });
        }
    }
    // One part of the sky. The keys at its ends move it by exact small steps, and the mark shows where it stood before.
    void dial(int which)
    {
        const LLRect top = take(20), bar = take(22, 8);
        if (!seen(top) && !seen(bar)) return;
        const F32 now = Sky::now(which), was = Sky::first(which), mark = SkyPolicy::slide(which, was);
        label(fontBody(), SkyPolicy::spec(which).name, top.mLeft, top.getCenterY(), ink, LLFontGL::LEFT, w - 84);
        label(fontSmall(), SkyPolicy::said(which, now), top.mRight, top.getCenterY(), soft, LLFontGL::RIGHT);
        const auto change = [&owner = c, which](F32 to) { if (owner.skyAllowed()) Sky::set(which, to); };
        const auto step = [change, which](int by) { change(SkyPolicy::nudged(which, Sky::now(which), by)); };
        small("path:6,12 18,12", LLRect(bar.mLeft - 4, bar.mTop + 1, bar.mLeft + 20, bar.mBottom - 1), false, [step] { step(-1); });
        small("path:6,12 18,12|12,6 12,18", LLRect(bar.mRight - 20, bar.mTop + 1, bar.mRight + 4, bar.mBottom - 1), false, [step] { step(1); });
        const LLRect line(bar.mLeft + 22, bar.mTop, bar.mRight - 22, bar.mBottom);
        const S32 at = line.mLeft + 7 + S32(F32(line.getWidth() - 14) * mark);
        fill(LLRect(at - 1, line.getCenterY() + 8, at + 1, line.getCenterY() - 8), 1.f, white(.5f));
        track(line, SkyPolicy::slide(which, now), accentColor(), [change, which, mark, was](F32 to)
            { change(std::fabs(to - mark) < .008f ? was : SkyPolicy::value(which, to)); });
    }
    // One of the sky's colours, on the wheel.
    void tint(int which, const std::string& title)
    {
        const auto now = Sky::tone(which), was = Sky::firstTone(which);
        const auto shown = SkyPolicy::shown(now, SkyPolicy::strongest(which));
        wheel("sky" + std::to_string(which), title, "As it was", LLColor4(shown[0], shown[1], shown[2], 1.f), SkyPolicy::same(now, was), [&owner = c, which](const LLColor4& to)
            { if (owner.skyAllowed()) Sky::setTone(which, SkyPolicy::raw({to.mV[0], to.mV[1], to.mV[2]}, SkyPolicy::strongest(which))); },
            [&owner = c, which, was] { if (owner.skyAllowed()) Sky::setTone(which, was); });
    }
    // A colour wheel. Round the rim is the colour, toward the middle it pales, and the bar beside it is how bright.
    // own: nothing was picked yet, and the colour shown is the one it comes with.
    void wheel(const std::string& key, const std::string& title, const std::string& ownName, const LLColor4& now, bool own,
        std::function<void(const LLColor4&)> set, std::function<void()> reset)
    {
        y -= 6;
        const LLRect head = take(22, 4);
        constexpr S32 size = 124;
        const LLRect body = take(size, 12);
        if (seen(head))
        {
            label(fontSmall(true), title, head.mLeft, head.getCenterY(), soft, LLFontGL::LEFT, w - 110);
            label(fontSmall(), own ? ownName : hex(now), head.mRight, head.getCenterY(), ink, LLFontGL::RIGHT, 104);
        }
        if (!seen(body)) return;
        Spot& spot = spots()[key];
        if (!alike(spot.made, now)) { toHSV(now, spot.h, spot.s, spot.v); spot.made = now; }
        const LLColor4 solid(now.mV[0], now.mV[1], now.mV[2], 1.f);
        const F32 cx = F32(body.mLeft + size / 2), cy = F32(body.getCenterY()), reach = F32(size) * .5f - 3.f, lit = llmax(spot.v, .32f);
        untextured();
        gGL.begin(LLRender::TRIANGLES);
        constexpr S32 steps = 60;
        for (S32 i = 0; i < steps; ++i)
        {
            const F32 from = F32(i) / F32(steps), to = F32(i + 1) / F32(steps);
            gGL.color4fv(hsv(0.f, 0.f, lit).mV); gGL.vertex2f(cx, cy);
            gGL.color4fv(hsv(from, 1.f, lit).mV); gGL.vertex2f(cx + std::cos(from * F_TWO_PI) * reach, cy + std::sin(from * F_TWO_PI) * reach);
            gGL.color4fv(hsv(to, 1.f, lit).mV); gGL.vertex2f(cx + std::cos(to * F_TWO_PI) * reach, cy + std::sin(to * F_TWO_PI) * reach);
        }
        gGL.end();
        ring(LLRect(S32(cx - reach) - 2, S32(cy + reach) + 2, S32(cx + reach) + 2, S32(cy - reach) - 2), reach + 2.f, 2.f, white(.22f));
        const F32 hx = cx + std::cos(spot.h * F_TWO_PI) * spot.s * reach, hy = cy + std::sin(spot.h * F_TWO_PI) * spot.s * reach;
        dot(hx, hy, 9.f, LLColor4(.05f, .055f, .075f, 1.f));
        dot(hx, hy, 7.5f, paper);
        dot(hx, hy, 5.5f, solid);
        // Beside it: what is picked, how bright, and the way back.
        const S32 left = body.mLeft + size + 16, right = x + w;
        const LLRect chip(left, body.mTop - 2, right, body.mTop - 30);
        fill(chip, 10.f, solid);
        ring(chip, 10.f, 1.f, white(.25f));
        label(fontSmall(), "Brightness", left, body.mTop - 46, soft, LLFontGL::LEFT, right - left);
        track(LLRect(left - 4, body.mTop - 54, right + 4, body.mTop - 74), spot.v, accentColor(), [key, set](F32 v)
        {
            Spot& to = spots()[key];
            to.v = v;
            to.made = hsv(to.h, to.s, to.v);
            set(to.made);
        });
        const LLRect back(left, body.mBottom + 32, right, body.mBottom + 2);
        fill(back, 15.f, own ? paper : white(hot(back) ? .2f : .11f));
        label(fontSmall(true), ownName, back.getCenterX(), back.getCenterY(), own ? onPaper : ink, LLFontGL::HCENTER, right - left - 12);
        if (!own) press(back, std::move(reset));
        LLRect grab(S32(cx - reach) - 5, S32(cy + reach) + 5, S32(cx + reach) + 5, S32(cy - reach) - 5);
        grab.intersectWith(view);
        if (grab.getHeight() < 6) return;
        ChromeHit hit;
        hit.rect = grab;
        hit.drag = [key, cx, cy, reach, set](S32 px, S32 py)
        {
            Spot& to = spots()[key];
            const F32 dx = F32(px) - cx, dy = F32(py) - cy, out = std::sqrt(dx * dx + dy * dy) / reach;
            to.s = out < .07f ? 0.f : llmin(out, 1.f);
            if (to.s > 0.f) { to.h = std::atan2(dy, dx) / F_TWO_PI; if (to.h < 0.f) to.h += 1.f; }
            if (to.v < .1f) to.v = 1.f;              // a colour picked in the dark would not show
            to.made = hsv(to.h, to.s, to.v);
            set(to.made);
        };
        c.mChromeHits.push_back(std::move(hit));
    }
    void small(const char* path, const LLRect& b, bool dim, std::function<void()> click)
    {
        if (hot(b)) disc(b, white(.14f));
        icon(path, b.getCenterX(), b.getCenterY(), 8, dim ? soft % .55f : soft, 1.8f);
        press(b, std::move(click));
    }
    // A real text box, placed only while all of it can be seen.
    void field(const char* id)
    {
        const LLRect b = take(30, 10);
        auto* box = c.mUI.get()->findChild<LLLineEditor>(id);
        if (!box || b.mTop > view.mTop || b.mBottom < view.mBottom) return;
        box->setShape(b);
        c.mShownFields.push_back(id);
        c.mLive.push_back(b);
    }
};

void RPPhotoStudio::Controller::drawTool()
{
    const auto& p = mLayout;
    auto* ui = mUI.get();
    auto* view = mChrome.get();
    const F64 since = LLFrameTimer::getElapsedSeconds() - mToolAt;
    const F32 t = AeloAppearance::tokens.reduceMotion ? 1.f : llclamp(F32(since / .24), 0.f, 1.f), settle = 1.f - (1.f - t) * (1.f - t) * (1.f - t);
    LLRect sheet = box(p.drawer);
    sheet.translate(S32((1.f - settle) * 26.f), 0);
    glass(sheet, 24.f, LLColor4(.05f, .055f, .075f, .80f));

    Page page{*this, LLRect(), 0, 0, 0, -1, -1, false};
    LLUI::getInstance()->getMousePositionLocal(view, &page.mx, &page.my);
    page.view = LLRect(sheet.mLeft + 6, sheet.mTop - 62, sheet.mRight - 6, sheet.mBottom + 10);
    page.inside = page.view.pointInRect(page.mx, page.my) && mMenu.empty() && !mDrag;
    page.x = sheet.mLeft + 18;
    page.w = sheet.getWidth() - 36;
    page.y = page.view.mTop + S32(std::lround(mScroll));
    {
        ChromeHit hit;
        hit.rect = sheet; hit.solid = true;
        hit.wheel = [this](S32 clicks) { mScroll += F32(clicks) * 46.f; };
        mChromeHits.push_back(std::move(hit));
    }

    static const std::array<std::array<const char*, 3>, kTools> heads{{
        {{"looks", "Looks", "Pick one below, then make it yours"}},
        {{"effects", "Effects", "Stack as many as you like"}},
        {{"light", "Light", "Drag the lamps on the picture"}},
        {{"sky", "Sky", "Drag the sun and moon on the picture"}},
        {{"lens", "Lens", "Long lenses blur more"}},
        {{"frame", "Frame", "Finish it, ready to post"}},
        {{"pose", "Pose", "Strike a pose, then hold it"}},
        {{"more", "More", "Everything else photo mode can do"}}}};
    for (const auto& head : heads) if (mTool == head[0])
    {
        LLFontGL::getFontSansSerifBig()->renderUTF8(std::string(head[1]), 0, F32(sheet.mLeft + 18), F32(sheet.mTop - 22), ink, LLFontGL::LEFT, LLFontGL::VCENTER, LLFontGL::NORMAL, LLFontGL::NO_SHADOW);
        label(fontSmall(), head[2], sheet.mLeft + 18, sheet.mTop - 45, soft, LLFontGL::LEFT, sheet.getWidth() - 74);
    }
    const LLRect close(sheet.mRight - 46, sheet.mTop - 13, sheet.mRight - 12, sheet.mTop - 47);
    if (close.pointInRect(page.mx, page.my)) disc(close, white(.14f));
    icon(Icon::close, close.getCenterX(), close.getCenterY(), 8, ink, 2.f);
    addHit(close, [this] { mTool.clear(); });

    const S32 start = page.y;
    {
        LLLocalClipRect clip(page.view);
        if (mTool == "looks") pageLooks(page);
        else if (mTool == "effects") pageEffects(page);
        else if (mTool == "light") pageLight(page);
        else if (mTool == "sky") pageSky(page);
        else if (mTool == "lens") pageLens(page);
        else if (mTool == "frame") pageFrame(page);
        else if (mTool == "pose") pagePose(page);
        else pageMore(page);
    }
    const F32 tall = F32(start - page.y + 8), room = F32(page.view.getHeight()), over = llmax(0.f, tall - room);
    mScroll = llclamp(mScroll, 0.f, over);
    if (over > 4.f)
    {
        const F32 bar = llmax(36.f, room * room / tall), run = room - bar, top = F32(page.view.mTop) - run * mScroll / over;
        // A real handle: drag it, or click the track to jump there. The wheel works anywhere on the page.
        const LLRect track(sheet.mRight - 16, page.view.mTop, sheet.mRight, page.view.mBottom);
        const bool on = mMenu.empty() && track.pointInRect(page.mx, page.my);
        const S32 wide = on ? 8 : 5;
        if (on) fill(LLRect(sheet.mRight - 13, track.mTop, sheet.mRight - 3, track.mBottom), 5.f, white(.07f));
        fill(LLRect(sheet.mRight - 4 - wide, S32(top), sheet.mRight - 4, S32(top - bar)), F32(wide) * .5f, white(on ? .55f : .30f));
        ChromeHit hit;
        hit.rect = track;
        const F32 from = F32(page.view.mTop) - bar * .5f;
        hit.drag = [this, from, run, over](S32, S32 y) { if (run > 1.f) mScroll = llclamp((from - F32(y)) / run, 0.f, 1.f) * over; };
        mChromeHits.push_back(std::move(hit));
    }
    (void)ui;
}

void RPPhotoStudio::Controller::pageLooks(Page& page)
{
    auto& fx = AeloPhotoFX::state();
    const auto& dials = Looks::dials();
    for (size_t i = 0; i < dials.size(); ++i)
    {
        const F32 v = (fx.now.grade[i] - dials[i].low) / (dials[i].high - dials[i].low), rest = (dials[i].rest - dials[i].low) / (dials[i].high - dials[i].low);
        page.slider(dials[i].name, percent(v), v, [i, rest](F32 to)
        {
            const auto& d = Looks::dials()[i];
            if (std::fabs(to - rest) < .02f) to = rest; // easy to put back
            AeloPhotoFX::state().now.grade[i] = d.low + to * (d.high - d.low);
        });
    }
    page.heading("Keep this look", 6);
    page.field("rp_look_name");
    page.button("Save as my look", [this]
    {
        auto* name = mUI.get()->getChild<LLLineEditor>("rp_look_name");
        const std::string text = Looks::cleanName(name->getText());
        if (!AeloPhotoFX::keep(text)) { notify("Your film strip is full. Remove one of your looks first."); return; }
        name->setText(std::string());
        mFilmTo = 100000.f;
        notify(text + " is on your film strip.");
    }, true);
    if (fx.chosen >= S32(AeloPhotoFX::builtIns()))
        page.button("Remove this look", [this, at = fx.chosen] { AeloPhotoFX::forget(at); notify("Removed. The picture keeps it until you pick another."); });
    page.heading("Share it", 6);
    page.button("Copy look code for a friend", [this]
    {
        const LLWString text = utf8str_to_wstring(Looks::encode(AeloPhotoFX::state().now));
        LLClipboard::instance().copyToClipboard(text, 0, S32(text.size()));
        notify("Look code copied. Paste it in any chat.");
    });
    page.button("Use a look code I copied", [this]
    {
        LLWString text;
        Looks::Look found;
        if (!LLClipboard::instance().pasteFromClipboard(text) || !Looks::decode(wstring_to_utf8str(text), found)) { notify("Copy a look code first. It starts with AELO1."); return; }
        auto& s = AeloPhotoFX::state();
        s.now = found; s.chosen = -1; s.hidden.fill(false);
        notify(found.name + " is on. Save it to keep it.");
    });
}

void RPPhotoStudio::Controller::pageEffects(Page& page)
{
    auto& fx = AeloPhotoFX::state();
    const auto& all = Looks::effects();
    if (!AeloPhotoFX::ready()) { page.note("Effects could not start on this graphics card. Everything else works."); return; }
    page.heading("On this photo", 2);
    bool any = false;
    for (size_t i = 0; i < all.size(); ++i)
    {
        if (fx.now.fx[i] <= 0.f) continue;
        any = true;
        const LLRect b = page.take(58, 7);
        const auto* more = Looks::moreFor(S32(i));
        const bool open = more && sOpenEffect == S32(i);
        // Its own controls, under its row: sliders that rest in the middle, and a colour wheel.
        const auto extra = [&]
        {
            if (!open) return;
            for (size_t k = 0; k < size_t(Looks::kKnobs); ++k) if (more->names[k])
            {
                const F32 v = fx.tune[i].knob[k];
                page.slider(more->names[k], percent(v), v, [i, k](F32 to)
                {
                    if (std::fabs(to - .5f) < .03f) to = .5f;      // easy to put back
                    AeloPhotoFX::state().tune[i].knob[k] = to;
                });
            }
            if (more->colour)
            {
                const S32 tone = fx.tune[i].tone;
                page.wheel("fx" + std::to_string(i), "Colour", "Its own colours", tone < 0 ? LLColor4::white : unpack(tone), tone < 0,
                    [i](const LLColor4& c) { AeloPhotoFX::state().tune[i].tone = pack(c); }, [i] { AeloPhotoFX::state().tune[i].tone = -1; });
            }
            if (!fx.tune[i].plain()) page.button("Put it back as it comes", [i] { AeloPhotoFX::state().tune[i] = Looks::Tune(); });
            page.y -= 8;
        };
        if (!page.seen(b)) { extra(); continue; }
        const bool off = fx.hidden[i];
        fill(b, 15.f, white(open ? .14f : .08f));
        AeloPhotoFX::drawThumb(AeloPhotoFX::EffectCell + S32(i), LLRect(b.mLeft + 9, b.mTop - 9, b.mLeft + 49, b.mBottom + 9), 9.f, off ? .35f : 1.f);
        const S32 left = b.mLeft + 58, right = b.mRight - (more ? 100 : 70);
        const std::string file = AeloPhotoFX::fileName(S32(i));
        label(fontBody(true), file.empty() ? std::string(all[i].name) : std::string(all[i].name) + " · " + file, left, b.mTop - 18, off ? soft : ink, LLFontGL::LEFT, right - left - (file.empty() ? 28 : 58));
        if (AeloPhotoFX::fileFor(S32(i)) >= 0)
            page.small(Icon::chevron, LLRect(b.mRight - 94, b.getCenterY() + 15, b.mRight - 64, b.getCenterY() - 15), false, [this, i]
            {
                notify(AeloPhotoFX::chooseFile(S32(i)) ? Looks::effects()[i].name + std::string(" now uses ") + AeloPhotoFX::fileName(S32(i)) : std::string("That file could not be used. Pick a .cube, a LUT strip or a picture."));
            });
        if (more)
        {
            const LLRect tune(b.mRight - 94, b.getCenterY() + 15, b.mRight - 64, b.getCenterY() - 15);
            if (open) disc(tune, white(.18f));
            page.small(kTune, tune, false, [i] { sOpenEffect = sOpenEffect == S32(i) ? -1 : S32(i); });
        }
        label(fontSmall(), percent(fx.now.fx[i]), right, b.mTop - 18, soft, LLFontGL::RIGHT);
        page.track(LLRect(left - 4, b.mBottom + 27, right + 4, b.mBottom + 9), fx.now.fx[i], off ? soft % .5f : accentColor(), [i](F32 v) { AeloPhotoFX::state().now.fx[i] = llmax(.01f, v); });
        page.small(off ? Icon::hide : Icon::eye, LLRect(b.mRight - 64, b.getCenterY() + 15, b.mRight - 34, b.getCenterY() - 15), off, [i] { auto& h = AeloPhotoFX::state().hidden[i]; h = !h; });
        page.small(Icon::close, LLRect(b.mRight - 34, b.getCenterY() + 15, b.mRight - 4, b.getCenterY() - 15), false, [i] { auto& s = AeloPhotoFX::state(); s.now.fx[i] = 0.f; s.hidden[i] = false; });
        extra();
    }
    if (!any) page.note("Nothing yet. Point at one below to try it, click to keep it.");
    for (const auto& [group, title] : {std::pair{"Fix", "Fix the picture"}, std::pair{"Subject", "Around you"}, std::pair{"Lens", "Lens"}, std::pair{"Film", "Film"},
        std::pair{"Scene", "In the scene"}, std::pair{"Style", "Styles"}, std::pair{"Files", "Your own files"}})
    {
        std::vector<S32> ids;
        for (size_t i = 0; i < all.size(); ++i) if (std::string(all[i].group) == group) ids.push_back(S32(i));
        page.heading(title, 8);
        page.tiles(S32(ids.size()), [&](S32 k) { return std::string(all[size_t(ids[size_t(k)])].name); },
            [&](S32 k) { return fx.now.fx[size_t(ids[size_t(k)])] > 0.f; },
            [&](S32 k, const LLRect& b) { AeloPhotoFX::drawThumb(AeloPhotoFX::EffectCell + ids[size_t(k)], b, 10.f); },
            [this, ids](S32 k)
            {
                auto& s = AeloPhotoFX::state();
                const size_t i = size_t(ids[size_t(k)]);
                const bool on = s.now.fx[i] <= 0.f;
                // Effects that use your own file ask for it the first time.
                if (on && !AeloPhotoFX::hasFile(S32(i)) && !AeloPhotoFX::chooseFile(S32(i)))
                {
                    notify(AeloPhotoFX::fileFor(S32(i)) == 0 ? "Pick a .cube file or a LUT strip picture to use a colour file." : "Pick a picture to use this.");
                    return;
                }
                s.now.fx[i] = on ? Looks::effects()[i].start : 0.f;
                s.hidden[i] = false;
                if (on && Looks::moreFor(S32(i))) sOpenEffect = S32(i);     // its own controls are ready at the top
                s.peek.reset();
                notify(on ? std::string(Looks::effects()[i].hint) : std::string(Looks::effects()[i].name) + " off");
            },
            [&](S32 k)
            {
                // Pointing at one shows it on the picture.
                const size_t i = size_t(ids[size_t(k)]);
                if (mState.state() == State::Capturing || fx.now.fx[i] > 0.f) return;
                Looks::Look look = fx.now;
                for (size_t e = 0; e < look.fx.size(); ++e) if (fx.hidden[e]) look.fx[e] = 0.f;
                look.fx[i] = all[i].start;
                fx.peek = look;
            });
    }
}

void RPPhotoStudio::Controller::pageLight(Page& page)
{
    auto& fx = AeloPhotoFX::state();
    page.heading("Quick setups", 2);
    std::vector<std::string> names;
    for (const auto& setup : Looks::setups()) names.push_back(setup.name);
    names.push_back("All off");
    page.chips(names, -1, [this](S32 i)
    {
        auto& s = AeloPhotoFX::state();
        if (i >= S32(Looks::setups().size())) { for (auto& lamp : s.lamps) lamp.on = false; s.pattern = 0; return; }
        const auto& setup = Looks::setups()[size_t(i)];
        s.lamps = setup.lamps; s.pattern = setup.pattern;
        AeloPhotoFX::lampsHere();
        notify(std::string(setup.name) + " is lit for where you stand now.");
    });
    page.heading("Lamps", 4);
    for (S32 i = 0; i < 3; ++i)
    {
        const auto& lamp = fx.lamps[size_t(i)];
        const LLRect b = page.take(58, 7);
        if (!page.seen(b)) continue;
        fill(b, 15.f, white(.08f));
        if (fx.lamp == i) ring(b, 15.f, 2.f, white(.42f));
        const LLColor4 tone = lampColour(lamp.tone);
        const S32 cx = b.mLeft + 29, cy = b.getCenterY();
        fill(LLRect(cx - 20, cy + 20, cx + 20, cy - 20), 9.f, LLColor4(0.f, 0.f, 0.f, .35f));
        glowDot(F32(cx), F32(cy), 19.f, tone % (lamp.on ? 1.f : .25f));
        if (lamp.on) dot(F32(cx), F32(cy), 6.f, Draw::mix(tone, LLColor4::white, .4f));
        const S32 left = b.mLeft + 58, right = b.mRight - 40;
        label(fontBody(true), Looks::lampNames()[size_t(i)], left, b.mTop - 18, lamp.on ? ink : soft, LLFontGL::LEFT, right - left - 28);
        label(fontSmall(), percent(lamp.power * .5f), right, b.mTop - 18, soft, LLFontGL::RIGHT);
        page.press(b, [i] { AeloPhotoFX::state().lamp = i; });
        page.track(LLRect(left - 4, b.mBottom + 27, right + 4, b.mBottom + 9), lamp.power * .5f, lamp.on ? tone : soft % .5f, [i](F32 v)
            { auto& s = AeloPhotoFX::state(); s.lamp = i; s.lamps[size_t(i)].power = v * 2.f; if (v > .01f) s.lamps[size_t(i)].on = true; });
        page.small(lamp.on ? Icon::eye : Icon::hide, LLRect(b.mRight - 36, cy + 15, b.mRight - 6, cy - 15), !lamp.on, [i] { auto& s = AeloPhotoFX::state(); s.lamp = i; s.lamps[size_t(i)].on = !s.lamps[size_t(i)].on; });
    }
    page.heading(std::string(Looks::lampNames()[size_t(fx.lamp)]) + " colour", 4);
    {
        const auto& tones = Looks::lampTones();
        const LLRect row = page.take(36, 4);
        const S32 pitch = llmin(42, page.w / S32(tones.size()));
        if (page.seen(row)) for (size_t i = 0; i < tones.size(); ++i)
        {
            const LLRect b(row.mLeft + S32(i) * pitch, row.mTop, row.mLeft + S32(i) * pitch + 34, row.mTop - 34);
            const bool on = fx.lamps[size_t(fx.lamp)].tone == tones[i];
            dot(F32(b.getCenterX()), F32(b.getCenterY()), page.hot(b) ? 14.f : 13.f, lampColour(tones[i]));
            if (on) ring(b, 17.f, 2.f, paper);
            page.press(b, [i] { auto& s = AeloPhotoFX::state(); s.lamps[size_t(s.lamp)].tone = Looks::lampTones()[i]; });
        }
    }
    page.note("Scroll on a lamp in the picture to bring it closer or send it away.");
    page.button("Put the lamps around me again", [this] { AeloPhotoFX::lampsHere(); notify("The lamps follow your new spot and camera side."); });
    page.heading("Shadow patterns", 6);
    page.tiles(S32(Looks::patterns().size()), [](S32 k) { return std::string(Looks::patterns()[size_t(k)]); }, [&](S32 k) { return fx.pattern == k; },
        [](S32 k, const LLRect& b) { AeloPhotoFX::drawThumb(AeloPhotoFX::PatternCell + k, b, 10.f); }, [](S32 k) { AeloPhotoFX::state().pattern = k; });
    if (fx.pattern > 0) page.slider("Pattern strength", percent(fx.patternPower), fx.patternPower, [](F32 v) { AeloPhotoFX::state().patternPower = v; });
}

// The sky: a map of it with the sun and moon to drag, whole skies to start from, and every part of it to set by hand.
void RPPhotoStudio::Controller::pageSky(Page& page)
{
    const S32 size = llclamp(S32(F32(page.view.getHeight()) * .3f), 104, llclamp(page.w * 9 / 16, 104, 176));
    const LLRect top = page.take(size, 12);
    if (page.seen(top)) drawSkyMap(top, size, page.view, page.mx, page.my, page.inside);
    if (AurexaRLV::blocked("setenv")) { page.note("An RLV rule is holding the sky, so it cannot be changed right now."); return; }
    page.segments({"Skies", "Sun", "Moon", "Light", "Air", "Clouds"}, mSkyPart, [this](S32 i) { mSkyPart = i; mScroll = 0.f; });
    const auto dials = [&page](std::initializer_list<int> all) { for (const int which : all) page.dial(which); };
    const std::string on = Sky::chosen();
    const bool changed = Sky::changed();
    if (mSkyPart == SkyWhole)
    {
        const auto all = Sky::choices();
        page.heading("Start from", 2);
        page.tiles(S32(all.size()), [&](S32 k) { return all[size_t(k)].name; }, [&](S32 k) { return all[size_t(k)].id == on; },
            [&](S32 k, const LLRect& b) { drawSkySmall(b, Sky::picture(all[size_t(k)].id)); },
            [this, all](S32 k)
            {
                // A ready-made sky may take a moment to arrive, so it finds its way back here by itself.
                if (skyAllowed()) Sky::pick(all[size_t(k)].id, [handle = mHost.getHandle()](const std::string& words)
                {
                    auto* host = dynamic_cast<LLFloaterAeloPhotoStudio*>(handle.get());
                    if (host && host->mStudio && host->mStudio->active()) host->mStudio->notify(words);
                });
            });
        page.note("Pick one, then change any part of it above. Your sky from before comes back when you leave photo mode.");
    }
    else if (mSkyPart == SkySun)
    {
        dials({SkyPolicy::SunHeight, SkyPolicy::SunCompass});
        if (Sky::stands(false).height < 0.f) page.note("The sun is under the horizon, so the moon lights the picture.");
        page.tint(SkyPolicy::Sunlight, "Colour of the light");
        dials({SkyPolicy::SunSize, SkyPolicy::Glow, SkyPolicy::GlowFocus});
    }
    else if (mSkyPart == SkyMoon)
    {
        dials({SkyPolicy::MoonHeight, SkyPolicy::MoonCompass, SkyPolicy::MoonSize, SkyPolicy::MoonLight});
        page.note(Sky::stands(false).height < 0.f ? "Its light has the colour set under Sun." : "The moon lights the picture once the sun is under the horizon.");
        page.heading("Stars", 2);
        dials({SkyPolicy::Stars});
    }
    else if (mSkyPart == SkyLight)
    {
        const bool classic = Sky::classic();
        page.heading("Kind of light", 2);
        page.chips({"Classic", "Newer"}, classic ? 0 : 1, [this](S32 i) { if (skyAllowed()) Sky::setClassic(i == 0); });
        page.note(classic ? "The light Second Life always had. Newer light has stronger highlights and picks up colour from what is around you."
            : "Stronger highlights, and light that picks up colour from what is around you.");
        dials({SkyPolicy::Brightness});
        if (!classic && Sky::surroundings()) dials({SkyPolicy::SkyLight});
        else if (!classic) page.note("Turn reflections on under More, Graphics to set the light from around you as well.");
        page.tint(SkyPolicy::Shade, "Colour in the shade");
    }
    else if (mSkyPart == SkyAir)
    {
        dials({SkyPolicy::Haze, SkyPolicy::HazeHorizon, SkyPolicy::Fade, SkyPolicy::Thickness, SkyPolicy::Depth});
        page.tint(SkyPolicy::SkyTint, "Colour overhead");
        page.tint(SkyPolicy::HorizonTint, "Colour toward the horizon");
        page.heading("Rain and ice in the air", 6);
        dials({SkyPolicy::Rainbow, SkyPolicy::RainbowWidth, SkyPolicy::Halo});
        page.note("A rainbow stands opposite a low sun. Turn the camera away from the sun to see it.");
    }
    else
    {
        dials({SkyPolicy::CloudCover, SkyPolicy::CloudSize, SkyPolicy::CloudBody, SkyPolicy::CloudDetail, SkyPolicy::CloudRuffle});
        page.tint(SkyPolicy::CloudTint, "Cloud colour");
        page.heading("Where they are", 6);
        dials({SkyPolicy::CloudEast, SkyPolicy::CloudNorth});
        const bool held = Sky::cloudsHeld();
        page.toggle("Hold the clouds still", held, [held] { Sky::holdClouds(!held); });
        if (!held) dials({SkyPolicy::DriftSpeed, SkyPolicy::DriftCompass});
    }
    // On every part of the page: the way back, and a place to keep what you made.
    page.y -= 4;
    const auto undo = [this] { if (skyAllowed()) { Sky::undo(); notify("The sky is back to how it was"); } };
    if (Sky::isKept(on) && !changed)
        page.pair("Undo changes", false, {}, "Forget this sky", true, [this, on] { Sky::forget(on); notify("Forgotten \xC2\xB7 it stays on this picture until you pick another"); });
    else
        page.pair("Undo changes", changed, undo, "Keep this sky", true, [this]
        {
            const std::string name = Sky::keep();
            notify(name.empty() ? "The shelf is full \xC2\xB7 forget a sky you kept first" : "Kept as " + name + " \xC2\xB7 find it under Skies");
        });
    if (mSkyPart == SkyWhole) page.button("Sky presets, water and day cycles", [this] { command("windlight"); });
}

void RPPhotoStudio::Controller::pageLens(Page& page)
{
    auto& fx = AeloPhotoFX::state();
    const auto& lenses = Looks::lenses();
    const F32 mm = lensMM();
    S32 chosen = -1, nearest = 0;
    std::vector<std::string> names;
    for (size_t i = 0; i < lenses.size(); ++i)
    {
        names.push_back(std::to_string(lenses[i].mm) + " mm");
        if (std::fabs(F32(lenses[i].mm) - mm) < .6f) chosen = S32(i);
        if (std::fabs(F32(lenses[i].mm) - mm) < std::fabs(F32(lenses[size_t(nearest)].mm) - mm)) nearest = S32(i);
    }
    page.y -= 4;
    page.chips(names, chosen, [this](S32 i) { setLens(F32(Looks::lenses()[size_t(i)].mm)); });
    page.note(lenses[size_t(nearest)].hint);
    page.heading("Turn and tilt", 4);
    page.note("Drag the ring round the lens dial to go round what you are shooting.");
    const F32 tilt = cameraTilt();
    page.slider("Tilt", std::to_string(S32(std::lround(tilt))) + "\xC2\xB0", llclamp(tilt / 180.f + .5f, 0.f, 1.f), [this](F32 v)
    {
        const F32 to = (v - .5f) * 180.f;
        tiltCamera(std::fabs(to) < 3.f ? 0.f : to);
    });
    page.heading("Background blur", 4);
    page.slider("Amount", percent(fx.now.fx[Looks::Blur]), fx.now.fx[Looks::Blur], [](F32 v) { auto& s = AeloPhotoFX::state(); s.now.fx[Looks::Blur] = v < .02f ? 0.f : v; s.hidden[Looks::Blur] = false; });
    page.heading("Keep sharp", 4);
    const bool locked = AeloPhoto::faceLocked();
    const S32 heads = AeloPhoto::headsInFocus();
    const bool real = gSavedSettings.getBOOL("RenderDepthOfField");
    const S32 keep = fx.now.fx[Looks::Blur] <= 0.f && !real ? 3 : locked ? (heads > 1 ? 1 : 0) : 2;
    page.chips({"One face", "Whole group", "Where I point", "Everything"}, keep, [this, locked](S32 i)
    {
        if (i == 3) { auto& s = AeloPhotoFX::state(); s.now.fx[Looks::Blur] = 0.f; gSavedSettings.setBOOL("RenderDepthOfField", false); notify("Everything is sharp."); return; }
        if (locked || i == 2) AeloPhoto::releaseFocus();
        if (i == 0) notify(AeloPhoto::focusFace());
        else if (i == 1) notify(AeloPhoto::focusEveryone());
        else notify("Focus follows your pointer. Click a head to lock it.");
        auto& s = AeloPhotoFX::state();
        if (s.now.fx[Looks::Blur] <= 0.f && !gSavedSettings.getBOOL("RenderDepthOfField")) s.now.fx[Looks::Blur] = .6f;
    });
    page.slider("Room around a body", percent(fx.room), fx.room, [](F32 v) { AeloPhotoFX::state().room = v; });
    page.note("Turn it up if big hair, wings or wide clothes get blurred too.");
    page.toggle("Real lens blur by distance", real, [real] { gSavedSettings.setBOOL("RenderDepthOfField", !real); });
    page.heading("Quick shots", 4);
    page.chips({"Portrait", "Selfie", "Full controls"}, -1, [this](S32 i) { quickShot(i == 0 ? "Portrait" : i == 1 ? "Selfie" : "Pro"); });
}

void RPPhotoStudio::Controller::pageFrame(Page& page)
{
    auto& fx = AeloPhotoFX::state();
    auto* ui = mUI.get();
    fx.words = ui->getChild<LLLineEditor>("rp_words")->getText();
    fx.caption = ui->getChild<LLLineEditor>("rp_caption")->getText();
    const bool single = mMode == "Photo" || mMode == "Trails", strip = mMode == "Strip";
    const auto frame = RPPhotoCard::Frame(single ? llclamp(fx.frame, 0, S32(RPPhotoCard::kFrames) - 1) : 0);
    if (single)
    {
        page.heading("Frame", 2);
        page.tiles(RPPhotoCard::kFrames, [](S32 k) { return std::string(RPPhotoCard::names()[size_t(k)]); }, [&](S32 k) { return fx.frame == k; },
            [this](S32 k, const LLRect& b) { fill(b, 10.f, LLColor4(.17f, .18f, .25f, 1.f)); LLRect in(b); in.stretch(-5); drawCard(in, k); },
            [this](S32 k) { AeloPhotoFX::state().frame = k; notify(k ? std::string(RPPhotoCard::names()[size_t(k)]) + " goes on every photo until you turn it off." : std::string("No frame.")); });
    }
    else page.note(strip ? "The strip has its own card. Your caption goes at the foot." : "Frames go on single photos.");
    if (strip || RPPhotoCard::hasCaption(frame))
    {
        page.heading(frame == RPPhotoCard::Cinema ? "Subtitle" : "Caption", 6);
        page.field("rp_caption");
    }
    // Colours, picked on a wheel: the words, and the paper or the bars.
    const auto tone = [](const RPPhotoCard::Colour& c) { return LLColor4(F32(c[0]) / 255.f, F32(c[1]) / 255.f, F32(c[2]) / 255.f, 1.f); };
    const auto shown = strip ? RPPhotoCard::Instant : frame;
    const RPPhotoCard::Style style{fx.frameInk, fx.framePaper, fx.frameInkRGB, fx.framePaperRGB};
    const bool lettered = strip || RPPhotoCard::hasWords(frame), papered = strip || RPPhotoCard::hasPaper(frame);
    if (lettered || papered)
    {
        const char* sheet = frame == RPPhotoCard::Cinema ? "Bars" : "Paper";
        page.heading("Colours", 6);
        if (lettered && papered) page.chips({"Words", sheet}, sFrameColour, [](S32 i) { sFrameColour = i; });
        if (lettered && !(papered && sFrameColour == 1))
            page.wheel("frame-ink", "Words colour", "Frame's own", tone(RPPhotoCard::inkOf(shown, style)), RPPhotoCard::ownInk(style),
                [](const LLColor4& c) { AeloPhotoFX::state().frameInkRGB = pack(c); },
                [] { auto& s = AeloPhotoFX::state(); s.frameInk = 0; s.frameInkRGB = -1; });
        else
            page.wheel("frame-paper", frame == RPPhotoCard::Cinema ? "Bar colour" : "Paper colour", "Frame's own", tone(RPPhotoCard::paperOf(shown, style)), RPPhotoCard::ownPaper(style),
                [](const LLColor4& c) { AeloPhotoFX::state().framePaperRGB = pack(c); },
                [] { auto& s = AeloPhotoFX::state(); s.framePaper = 0; s.framePaperRGB = -1; });
    }
    if (frame > 0 && mMode == "Photo")
    {
        page.heading("How it will look", 6);
        drawCard(page.take(page.w * 3 / 4, 10), frame);
        page.note("The frame sits on the photo itself, so the photo keeps the size and shape you chose.");
    }
    page.heading("Words behind you", 6);
    page.field("rp_words");
    page.chips({"Off", "Bold", "Outline"}, fx.ink, [](S32 i) { AeloPhotoFX::state().ink = i; });
    if (fx.ink > 0)
    {
        if (fx.words.empty()) page.note("Type a word or two above. You stand in front of it.");
        page.slider("Size", percent(fx.wordsSize), fx.wordsSize, [](F32 v) { AeloPhotoFX::state().wordsSize = v; });
        page.slider("Height", percent(fx.wordsHeight), fx.wordsHeight, [](F32 v) { AeloPhotoFX::state().wordsHeight = v; });
        const S32 comes = fx.ink == 2 ? 0xFFFFFF : 0xFFE9D8;
        page.wheel("words", "Colour", "As it comes", unpack(fx.wordsRGB < 0 ? comes : fx.wordsRGB), fx.wordsRGB < 0,
            [](const LLColor4& c) { AeloPhotoFX::state().wordsRGB = pack(c); }, [] { AeloPhotoFX::state().wordsRGB = -1; });
    }
}

void RPPhotoStudio::Controller::pagePose(Page& page)
{
    auto* ui = mUI.get();
    auto* preset = ui->getChild<LLComboBox>("rp_builtin_pose");
    const bool playing = mPosePlayback && mPosePlayback == AeloPoseStand::playbackGeneration();
    const std::string current = playing ? preset->getValue().asString() : std::string();
    page.chips({"Body", "Face", "Tracking"}, sTrackView ? 2 : mFaceView ? 1 : 0, [this](S32 i) { mFaceView = i == 1; sTrackView = i == 2; mScroll = 0.f; });
    if (sTrackView)
    {
        // Tracking has two sides: what the camera stays with, and what your avatar looks at.
        page.chips({"The camera follows", "My avatar follows"}, sTrackAvatar ? 1 : 0, [this](S32 i) { sTrackAvatar = i == 1; mScroll = 0.f; });
        const auto say = [this](const std::string& words) { notify(words); };
        if (sTrackAvatar) trackPage(page, say);
        else followPage(page, say);
        return;
    }
    if (mFaceView) { pageFace(page); return; }
    page.heading("Poses", 2);
    page.tiles(S32(poses.size()), [](S32 k) { return std::string(poses[size_t(k)].name); }, [&](S32 k) { return current == poses[size_t(k)].key; },
        [](S32 k, const LLRect& b) { fill(b, 10.f, LLColor4(.15f, .165f, .23f, 1.f)); icon(poses[size_t(k)].path, b.getCenterX(), b.getCenterY(), llmin(b.getWidth(), b.getHeight()) / 2 - 6, ink, 2.f); },
        [this, preset](S32 k) { preset->setValue(std::string(poses[size_t(k)].key)); playAnimation(true); });
    if (playing) page.button("Stop posing", [this] { command("stop-animation"); });
    page.button("My own poses and animations", [this] { command("library"); });
    page.button("Move my joints", [this] { command("posing"); });
    page.heading("Body", 6);
    const auto check = [&](const char* id, const char* name)
    {
        auto* ctrl = mHost.findChild<LLCheckBoxCtrl>(id);
        if (!ctrl) return;
        const bool on = ctrl->getValue().asBoolean();
        page.toggle(name, on, [ctrl, on] { ctrl->setValue(!on); ctrl->onCommit(); });
    };
    check("freeze_avatars", "Hold everyone still");
    check("pose_keep_ground", "Feet on the floor");
    page.button("Shoot with friends", [this] { command("shared"); });
}

// The face: a drawn face whose dots you drag, ready-made expressions, the eyes, and faces you kept.
void RPPhotoStudio::Controller::pageFace(Page& page)
{
    namespace Policy = AeloFacePolicy;
    const LLRect area = page.take(llclamp(page.w * 6 / 5, 150, 420), 8);
    if (page.seen(area)) drawFace(area, page.view, page.mx, page.my, page.inside);
    page.note("Drag a dot to move that part of the face. Press a dot twice to put it back.");

    page.heading("Expressions", 4);
    const S32 chosen = AeloFace::chosen();
    page.tiles(S32(Policy::presets.size()), [](S32 k) { return std::string(Policy::presets[size_t(k)].name); }, [chosen](S32 k) { return k == chosen; },
        [this](S32 k, const LLRect& b) { drawFaceSmall(b, k); }, [](S32 k) { AeloFace::choose(k); });
    const F32 strength = AeloFace::strength();
    page.slider("How strong", llformat("%d%%", ll_round(strength * 100.f)), strength / 1.5f, [](F32 v) { AeloFace::setStrength(ll_round(v * 30.f) * .05f); });
    const bool together = AeloFace::together();
    page.toggle("Move both sides together", together, [together] { AeloFace::setTogether(!together); });

    page.heading("Eyes", 6);
    page.chips({"Free", "Hold still", "On the camera"}, AeloFace::eyes(), [this](S32 i)
    {
        AeloFace::setEyes(i);
        notify(i == Policy::EyesOnCamera ? "Eyes follow the camera wherever you move it" : i == Policy::EyesHeld ? "Eyes hold still \xC2\xB7 drag a pupil to aim them" : "Eyes look around by themselves again");
    });

    page.heading("Faces you kept", 6);
    const std::vector<std::string> kept = AeloFace::kept();
    const std::string wearing = AeloFace::wearing();
    if (!kept.empty())
    {
        S32 on = -1;
        for (size_t i = 0; i < kept.size(); ++i) if (kept[i] == wearing) on = S32(i);
        page.chips(kept, on, [kept](S32 i) { if (i >= 0 && size_t(i) < kept.size()) AeloFace::wear(kept[size_t(i)]); });
    }
    if (wearing.empty())
        page.button("Keep this face", [this]
        {
            const std::string name = AeloFace::keep();
            notify(name.empty() ? "The shelf is full \xC2\xB7 forget a face you kept first" : "Kept as " + name);
        });
    else
        page.button("Forget " + wearing, [this, wearing] { AeloFace::forget(wearing); notify(wearing + " forgotten"); });
    page.button("Reset the face", [this] { AeloFace::reset(); notify("Face back to rest"); });
    page.note("For mesh heads with face bones (Bento). It lies over any pose or animation, only you see it, and it is in your photos.");
}

void RPPhotoStudio::Controller::pageMore(Page& page)
{
    auto* ui = mUI.get();
    page.y -= 2;
    for (const auto& door : doors)
    {
        const LLRect b = page.take(50, 6);
        if (!page.seen(b)) continue;
        fill(b, 14.f, white(page.hot(b) ? .15f : .07f));
        icon(door.path, b.mLeft + 25, b.getCenterY(), 10, ink);
        label(fontBody(true), door.name, b.mLeft + 48, b.getCenterY() + 8, ink, LLFontGL::LEFT, page.w - 74);
        label(fontSmall(), door.hint, b.mLeft + 48, b.getCenterY() - 10, soft, LLFontGL::LEFT, page.w - 74);
        icon(Icon::chevron, b.mRight - 15, b.getCenterY(), 6, soft, 2.f);
        page.press(b, [this, action = std::string(door.action)] { command(action); });
    }
    for (const auto& [id, title] : {std::pair{"rp_quality", "Photo size"}, std::pair{"rp_format", "Save as"}})
    {
        auto* combo = ui->getChild<LLComboBox>(id);
        std::vector<std::string> names, values;
        S32 on = -1;
        for (auto* item : combo->getAllData()) if (item)
        {
            if (item->getValue().asString() == combo->getValue().asString()) on = S32(names.size());
            values.push_back(item->getValue().asString());
            names.push_back(item->getColumn(0) ? item->getColumn(0)->getValue().asString() : values.back());
        }
        page.heading(title, 8);
        page.chips(names, on, [combo, values](S32 i) { combo->setValue(values[size_t(i)]); combo->onCommit(); });
    }
    for (const auto& [id, title] : {std::pair{"rp_autosave", "Save copies to the photo folder"}, std::pair{"rp_review_after", "Show each photo after taking it"}})
    {
        auto* ctrl = ui->getChild<LLCheckBoxCtrl>(id);
        const bool on = ctrl->getValue().asBoolean();
        page.toggle(title, on, [ctrl, on] { ctrl->setValue(!on); ctrl->onCommit(); });
    }
    {
        const bool on = gSavedSettings.getBOOL("AeloPhotoBestQuality");
        page.toggle("Best quality shot (takes a moment)", on, [on] { gSavedSettings.setBOOL("AeloPhotoBestQuality", !on); });
    }
    page.y -= 4;
    page.button("Leave, but keep this view", [this] { command("keep-view"); });
    page.button("Open the classic photo window", [this] { command("classic"); });
}

// Words for the frame, drawn once and kept until they change.
void RPPhotoStudio::Controller::prepareLabels()
{
    const auto& fx = AeloPhotoFX::state();
    const S32 kind = mMode == "Strip" ? 100 : mMode == "Photo" || mMode == "Trails" ? fx.frame : 0;
    std::string caption = fx.caption;
    LLStringUtil::trim(caption);
    const std::string where = kind ? place() : std::string(), date = kind == RPPhotoCard::Stamp ? today("%d %m %y") : today("%d %B %Y");
    const std::string key = std::to_string(kind) + "|" + caption + "|" + where + "|" + date;
    if (key == mLabelKey) return;
    mLabelKey = key;
    mLabels = RPPhotoCard::Labels();
    mLabelTextures.fill(nullptr);
    if (!kind) return;
    using AeloPhotoFX::Face;
    // Whole lines of the font, so letters keep one size and one baseline whatever is typed.
    const auto line = [](const std::string& text, Face face, int pixels) { return AeloPhotoFX::art(text, face, pixels, true); };
    if (kind == 100 || kind == RPPhotoCard::Instant)
    {
        mLabels.title = line(caption.empty() ? where : caption, Face::Hand, 150);
        mLabels.small = line(date, Face::Plain, 80);
    }
    else if (kind == RPPhotoCard::Cinema) mLabels.line = line(caption, Face::Plain, 110);
    else if (kind == RPPhotoCard::Cover)
    {
        mLabels.title = line("AELO", Face::Serif, 300);
        mLabels.line = line(caption.empty() ? where : caption, Face::Serif, 140);
        mLabels.small = line(today("%B %Y"), Face::Plain, 90);
    }
    else if (kind == RPPhotoCard::Ticket)
    {
        mLabels.title = line("ADMIT ONE", Face::Serif, 150);
        mLabels.line = line(where, Face::Plain, 90);
        mLabels.small = line(date, Face::Plain, 80);
    }
    else if (kind == RPPhotoCard::Stamp) mLabels.small = line(date, Face::Mono, 120);
    const std::array<const RPPhotoCard::Art*, 3> arts{{&mLabels.title, &mLabels.line, &mLabels.small}};
    for (size_t i = 0; i < arts.size(); ++i)
    {
        const auto& art = *arts[i];
        if (art.empty()) continue;
        LLPointer<LLImageRaw> raw = new LLImageRaw(U16(art.w), U16(art.h), 4);
        if (raw->isBufferInvalid()) continue;
        U8* out = raw->getData();
        for (size_t k = 0; k < size_t(art.w) * size_t(art.h); ++k, out += 4) { out[0] = out[1] = out[2] = 255; out[3] = art.ink[k]; }
        if (!raw->scale(art.w > 512 ? 1024 : 512, art.h > 64 ? 128 : 64) || raw->isBufferInvalid()) continue;
        auto texture = LLViewerTextureManager::getLocalTexture(raw.get(), false);
        if (texture.isNull()) continue;
        texture->setAddressMode(LLTexUnit::TAM_CLAMP);
        texture->setFilteringOption(LLTexUnit::TFO_BILINEAR);
        mLabelTextures[i] = texture;
    }
}

// The frame's marks, painted from the very list the saved photo is painted from (rpphotocard.h).
void RPPhotoStudio::Controller::drawCardInk(const LLRect& card, S32 frame)
{
    const auto& fx = AeloPhotoFX::state();
    const bool own = frame == fx.frame && mMode != "Strip";
    const S32 l = card.mLeft, b = card.mBottom;
    const std::array<const RPPhotoCard::Art*, 3> arts{{&mLabels.title, &mLabels.line, &mLabels.small}};
    const auto tone = [](const RPPhotoCard::Mark& m, F32 strength) { return LLColor4(F32(m.colour[0]) / 255.f, F32(m.colour[1]) / 255.f, F32(m.colour[2]) / 255.f, strength / 255.f); };
    LLLocalClipRect clip(card);
    untextured();
    for (const auto& m : RPPhotoCard::marks(RPPhotoCard::Frame(frame), card.getWidth(), card.getHeight(), {fx.frameInk, fx.framePaper, fx.frameInkRGB, fx.framePaperRGB}))
    {
        if (m.kind == RPPhotoCard::Mark::Fill)
            gl_rect_2d(l + m.box.x, b + m.box.y + m.box.h, l + m.box.x + m.box.w, b + m.box.y, tone(m, F32(m.ink)), true);
        else if (m.kind == RPPhotoCard::Mark::Fade)
        {
            gGL.begin(LLRender::TRIANGLE_STRIP);
            for (const auto& [y, strength] : {std::pair{m.box.y, m.ink}, std::pair{m.box.y + m.box.h, m.to}})
            {
                gGL.color4fv(tone(m, F32(strength)).mV);
                gGL.vertex2f(F32(l + m.box.x), F32(b + y));
                gGL.vertex2f(F32(l + m.box.x + m.box.w), F32(b + y));
            }
            gGL.end();
        }
        else if (m.kind == RPPhotoCard::Mark::Hole) dot(F32(l) + F32(m.cx), F32(b) + F32(m.cy), F32(m.r), tone(m, 255.f));
        else
        {
            const size_t which = size_t(llclamp(m.which, 0, 2));
            const auto& art = *arts[which];
            auto* texture = own ? mLabelTextures[which].get() : nullptr;
            if (texture && !art.empty())
            {
                const auto at = RPPhotoCard::place(m, art.w, art.h);
                gl_draw_scaled_image(l + at.x, b + at.y, at.w, at.h, texture, tone(m, F32(m.ink)), LLRectf(0.f, 1.f, 1.f, 0.f));
                untextured();
            }
            else if (!own && m.ink > 200 && m.box.h >= 2 && m.box.w >= 4)
            {
                // A frame that is only being offered: a plain stroke where its words go.
                const S32 w = llmin(m.box.w, m.box.h * 5), left = l + m.box.x - (m.align == 1 ? w / 2 : m.align == 2 ? w : 0);
                fill(LLRect(left, b + m.box.y + m.box.h * 3 / 4, left + w, b + m.box.y + m.box.h / 4), F32(m.box.h) * .2f, tone(m, 204.f));
                untextured();
            }
        }
    }
    untextured();
}

// A small finished card: the live picture with the frame on it, in the photo's own shape.
void RPPhotoStudio::Controller::drawCard(const LLRect& area, S32 frame)
{
    const F64 aspect = llclamp(frameAspect(), .3, 3.);
    const F32 scale = llmin(F32(area.getWidth()) / F32(aspect), F32(area.getHeight()));
    const S32 w = llmax(8, S32(scale * F32(aspect))), h = llmax(8, S32(scale)), l = area.getCenterX() - w / 2, b = area.getCenterY() - h / 2;
    const LLRect card(l, b + h, l + w, b);
    AeloPhotoFX::drawThumb(AeloPhotoFX::LookCell + llmax(0, AeloPhotoFX::state().chosen), card, 0.f);
    drawCardInk(card, frame);
}

// What the photo leaves out is dimmed; the frame sits on the picture itself.
void RPPhotoStudio::Controller::drawFrames(const LLRect& rect, const LLRect& kept)
{
    const LLColor4 dim(0.f, 0.f, 0.f, .5f);
    untextured();
    if (kept.mLeft > rect.mLeft + 1)
    {
        gl_rect_2d(rect.mLeft, rect.mTop, kept.mLeft, rect.mBottom, dim, true);
        gl_rect_2d(kept.mRight, rect.mTop, rect.mRight, rect.mBottom, dim, true);
    }
    if (kept.mBottom > rect.mBottom + 1)
    {
        gl_rect_2d(rect.mLeft, rect.mTop, rect.mRight, kept.mTop, dim, true);
        gl_rect_2d(rect.mLeft, kept.mBottom, rect.mRight, rect.mBottom, dim, true);
    }
    // Every frame sits on the kept picture exactly as it will on the photo.
    const S32 frame = AeloPhotoFX::state().frame;
    if ((mMode == "Photo" || mMode == "Trails") && frame > RPPhotoCard::None && frame < RPPhotoCard::kFrames) drawCardInk(kept, frame);
}
