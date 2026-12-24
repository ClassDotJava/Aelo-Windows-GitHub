/** The fly cam's own bar, key guide and setup card. LGPL-2.1-only.
 *  They are painted straight onto the window and belong to no HUD, so the
 *  fly cam can be started, steered and set up with the whole interface hidden. */
#include "llviewerprecompiledheaders.h"
#include "llaeloflycambar.h"
#include "llaeloflycam.h"
#include "llaeloflycampolicy.h"
#include "llaeloflycampad.h"
#include "llaelophotostudio.h"
#include "llfloateraurexarp.h"
#include "rpcreatormode/llrpcreatordraw.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llrootview.h"
#include "lluictrl.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"

namespace
{
using AeloFlycamPolicy::kFeels;

F64 sTouched = -100., sStarted = -100., sSaidUntil = -100.;
bool sAsked = false, sGreeting = false; // the guide was called by key, or is greeting a new flight
std::string sSaid;
LLHandle<LLView> sLayer;
S32 sSetupHeight = 0;

F64 clockNow() { return LLFrameTimer::getElapsedSeconds(); }
bool flying() { return AeloFlycam::navigating() && !AeloPhoto::cameraMode(); }
std::string device() { return gSavedSettings.getString("AeloFlycamInputDevice"); }

S32 feel()
{
    return AeloFlycamPolicy::feelOf(gSavedSettings.getF32("AeloFlycamSmooth"), gSavedSettings.getF32("AeloFlycamLookSmooth"),
        gSavedSettings.getF32("AeloFlycamBrake"));
}
void setFeel(S32 index)
{
    const auto& chosen = kFeels[llclamp(index, 0, 2)];
    gSavedSettings.setF32("AeloFlycamSmooth", chosen.glide);
    gSavedSettings.setF32("AeloFlycamLookSmooth", chosen.look);
    gSavedSettings.setF32("AeloFlycamBrake", chosen.brake);
}
std::string pace() { return llformat("%.1f m/s", gSavedSettings.getF32("AeloFlycamSpeed")); }

void dot(S32 x, S32 y, const LLColor4& colour)
{
    AeloRPDraw::rounded(LLRect(x - 4, y + 4, x + 4, y - 4), 4.f, colour, colour);
}
// A key as it sits on the keyboard. Says where the next one goes.
S32 capWidth(const std::string& label) { return llmax(24, AeloRPDraw::textWidth(label, true) + 14); }
S32 cap(const std::string& label, S32 x, S32 y, F32 shown)
{
    const auto c = AeloRPDraw::colors();
    const S32 wide = capWidth(label);
    const LLRect box(x, y + 11, x + wide, y - 11);
    LLRect face(box);
    face.stretch(-1);
    AeloRPDraw::rounded(box, 7.f, c.rim % shown, c.rim % shown);
    AeloRPDraw::rounded(face, 6.f, c.raised % shown, c.raised % shown);
    AeloRPDraw::text(label, box.getCenterX(), y, c.text % shown, true, wide, 1);
    return x + wide + 4;
}

struct Row { const char* keys[4]; const char* does; };
// Read across: what you do most comes first.
const Row kRows[] = {
    {{"W", "A", "S", "D"}, "Move"},
    {{"Mouse"}, "Look around"},
    {{"E", "Space"}, "Up"},
    {{"C", "Q"}, "Down"},
    {{"Shift"}, "Fly faster"},
    {{"Wheel"}, "Change speed"},
    {{"Z", "X"}, "Tilt. Both together: level"},
    {{"Tab"}, "Free the mouse, or look again"},
    {{"H"}, "Show or hide these keys"},
    {{"Esc"}, "Leave the fly cam"},
};

// ---- on screen while you fly
class Layer final : public LLRPCreatorPane
{
public:
    void draw() override
    {
        if (const auto* parent = getParent(); parent && getRect() != parent->getLocalRect()) setShape(parent->getLocalRect());
        LLRPCreatorPane::draw();
    }

protected:
    // Only its own keys take a click; everything else is still the world's.
    bool solid() const override { return false; }
    void paint() override
    {
        const F64 t = clockNow();
        const bool on = flying();
        if (on && AeloFlycamControl::atEdge() && t > sSaidUntil) AeloFlycamBar::say("That is as far as the camera can go from you.");
        const bool saying = t < sSaidUntil && !sSaid.empty();
        if (!on && !saying) return;
        const S32 mid = getLocalRect().getCenterX();
        // Clear of the dock while the HUD is there, down at the edge once it is gone.
        const bool bare = gViewerWindow && !gViewerWindow->getUIVisibility();
        S32 y = 26 + ll_round(ease("lift", bare ? 0.f : 1.f) * 104.f);
        if (on && gSavedSettings.getBOOL("AeloFlycamBar")) y = bar(mid, y, t);
        if (on) y = guide(mid, y, t);
        if (saying) notice(mid, y, t);
    }
    void press(const std::string& id) override
    {
        if (id == "slower") AeloFlycamControl::faster(-1);
        else if (id == "faster") AeloFlycamControl::faster(1);
        else if (id == "feel") { setFeel((llmax(0, feel()) + 1) % 3); AeloFlycamBar::touch(); }
        else if (id == "level") AeloFlycamControl::level();
        else if (id == "keys" || id == "hidekeys") AeloFlycamBar::keys();
        else if (id == "setup") LLFloaterReg::showInstance("aelo_flycam");
        else if (id == "leave") AeloFlycam::stop();
    }

private:
    // The bar. Says where the next thing above it starts.
    S32 bar(S32 mid, S32 bottom, F64 t)
    {
        const auto c = AeloRPDraw::colors();
        const S32 high = 40, top = bottom + high, cy = bottom + high / 2;
        const std::string speed = pace();
        const S32 name = AeloRPDraw::textWidth("Fly cam", true);
        if (AeloFlycam::mouseLooking())
        {
            // The mouse is busy looking, so this only tells, then gets out of the picture.
            const F32 shown = AeloFlycamPolicy::barShown(true, t - sTouched);
            if (shown <= .01f) return bottom;
            const std::string tip = "Tab frees the mouse    H shows the keys    Esc leaves";
            const S32 fast = AeloRPDraw::textWidth(speed, true), rest = AeloRPDraw::textWidth(tip, false);
            const S32 wide = 30 + name + 16 + fast + 20 + rest + 18;
            const LLRect pill = glide("pill", LLRect(mid - wide / 2, top, mid + wide / 2, bottom));
            AeloRPDraw::card(pill, false, 20.f, shown);
            S32 x = pill.mLeft + 18;
            dot(x, cy, c.good % shown);
            x += 12;
            AeloRPDraw::text("Fly cam", x, cy, c.text % shown, true, name + 4);
            x += name + 16;
            AeloRPDraw::text(speed, x, cy, c.text % shown, true, fast + 4);
            x += fast + 20;
            AeloRPDraw::text(tip, x, cy, c.muted % shown, false, rest + 4);
            return top + 10;
        }
        const S32 chosen = feel();
        const std::string feelName = chosen < 0 ? "Custom" : kFeels[chosen].name;
        const bool tilted = AeloFlycamControl::tilted();
        const S32 fast = 74, feelWide = llmax(84, AeloRPDraw::textWidth(feelName, false) + 26);
        const S32 wide = 30 + name + 14 + 28 + fast + 28 + 10 + feelWide + 8 + (tilted ? 66 : 0) + 54 + 4 + 60 + 4 + 62 + 8;
        const LLRect pill = glide("pill", LLRect(mid - wide / 2, top, mid + wide / 2, bottom));
        AeloRPDraw::card(pill, false, 20.f);
        cover(pill);
        S32 x = pill.mLeft + 18;
        dot(x, cy, c.good);
        x += 12;
        AeloRPDraw::text("Fly cam", x, cy, c.text, true, name + 4);
        x += name + 14;
        const auto chip = [&](const std::string& id, const std::string& label, S32 across, const std::string& hint, bool quiet)
        {
            const LLRect box(x, cy + 14, x + across, cy - 14);
            RPCreatorDraw::chip(give(box, id), label, false, hover(id), quiet);
            spot(box, id, hint);
            x += across;
        };
        chip("slower", "-", 28, "Slower. The mouse wheel does this while you look around.", false);
        AeloRPDraw::text(speed, x + fast / 2, cy, c.text, true, fast, 1);
        x += fast;
        chip("faster", "+", 28, "Faster. Hold Shift to fly three times as fast.", false);
        x += 10;
        chip("feel", feelName, feelWide, "How the camera glides: Smooth, Balanced or Snappy. Click for the next one.", false);
        x += 8;
        if (tilted)
        {
            chip("level", "Level", 58, "Bring the horizon back. Z and X together do the same.", false);
            x += 8;
        }
        chip("keys", "Keys", 54, "Show or hide the keys (H)", true);
        x += 4;
        chip("setup", "Setup", 60, "Speed, feel and controller", true);
        x += 4;
        chip("leave", "Leave", 62, "Stop flying and go back to your avatar (Esc)", true);
        return top + 10;
    }
    S32 guide(S32 mid, S32 bottom, F64 t)
    {
        const bool wanted = AeloFlycamPolicy::guideShown(sAsked, sGreeting, t - sStarted) > .5f;
        if (!wanted && !sAsked) sGreeting = false;
        const F32 shown = ease("guide", wanted ? 1.f : 0.f);
        if (shown < .01f) return bottom;
        const auto c = AeloRPDraw::colors();
        const bool pad = AeloFlycamControl::controller() == 1;
        const S32 cell = 264, wide = cell * 2 + 36, high = 16 + 24 + 8 + 5 * 28 + (pad ? 26 : 0) + 10;
        const S32 sunk = ll_round((1.f - shown) * 8.f);
        const LLRect card(mid - wide / 2, bottom + high - sunk, mid + wide / 2, bottom - sunk);
        AeloRPDraw::card(card, false, 18.f, shown);
        if (!AeloFlycam::mouseLooking()) spot(card, "hidekeys", "Click to put the keys away");
        const S32 head = card.mTop - 28;
        AeloRPDraw::text("Fly cam keys", card.mLeft + 18, head, c.text % shown, true, 200);
        AeloRPDraw::text("Alt+Shift+F starts and stops it anywhere", card.mRight - 18, head, c.muted % shown, false, 330, 2);
        const S32 first = head - 36;
        for (S32 i = 0; i < S32(LL_ARRAY_SIZE(kRows)); ++i)
        {
            const Row& row = kRows[i];
            const S32 left = card.mLeft + 18 + (i % 2) * cell, cy = first - (i / 2) * 28;
            S32 x = left;
            for (const char* key : row.keys) if (key) x = cap(key, x, cy, shown);
            AeloRPDraw::text(row.does, x + 6, cy, c.text % shown, false, left + cell - x - 12);
        }
        if (pad) AeloRPDraw::text("Controller: left stick moves, right stick looks, triggers go up and down. Set its buttons and triggers in the setup.",
            card.mLeft + 18, card.mBottom + 20, c.muted % shown, false, wide - 36);
        return card.mTop + 10;
    }
    void notice(S32 mid, S32 bottom, F64 t)
    {
        const auto c = AeloRPDraw::colors();
        const F32 shown = llclamp(F32(sSaidUntil - t) / .4f, 0.f, 1.f);
        const S32 wide = AeloRPDraw::textWidth(sSaid, true) + 44;
        const LLRect box(mid - wide / 2, bottom + 36, mid + wide / 2, bottom);
        AeloRPDraw::card(box, true, 18.f, shown);
        AeloRPDraw::text(sSaid, mid, box.getCenterY(), c.text % shown, true, wide - 24, 1);
    }
};

Layer* ensure()
{
    if (!gViewerWindow) return nullptr;
    auto* root = gViewerWindow->getRootView();
    if (!root) return nullptr;
    auto* layer = static_cast<Layer*>(sLayer.get());
    if (!layer)
    {
        layer = new Layer;
        layer->setName("aelo_flycam_bar");
        layer->setRect(root->getLocalRect());
        layer->setFollowsAll();
        // Behind every window and the HUD, in front of the world: it never covers what you opened.
        root->addChildInBack(layer);
        sLayer = layer->getHandle();
    }
    return layer;
}

// ---- the setup card
class Setup final : public LLRPCreatorPane
{
protected:
    // It is painted on the window it sits in, which keeps its own title and close key.
    bool solid() const override { return false; }
    void paint() override
    {
        const auto c = AeloRPDraw::colors();
        mLeft = 18;
        mRight = getRect().getWidth() - 18;
        const S32 top = getRect().getHeight();
        S32 y = top - 22;
        const bool on = flying(), studio = AeloPhoto::cameraMode();
        // What it is doing, and the one key to remember.
        dot(mLeft + 4, y, on ? c.good : c.muted);
        AeloRPDraw::text(on ? "You are flying" : studio ? "Photo Studio has the camera" : "Ready to fly", mLeft + 16, y, c.text, true, 200);
        {
            S32 across = -4;
            for (const char* key : {"Alt", "Shift", "F"}) across += capWidth(key) + 4;
            S32 x = mRight - across;
            for (const char* key : {"Alt", "Shift", "F"}) x = cap(key, x, y, 1.f);
        }
        y -= 40;
        const LLRect main(mLeft, y + 19, mRight, y - 19);
        RPCreatorDraw::button(give(main, "fly"), on ? "Stop flying" : "Start flying", !on, hover("fly"), studio ? 0.f : 1.f);
        spot(main, "fly", studio ? "Photo Studio has its own Free camera switch." : "Alt+Shift+F does the same from anywhere, with the HUD hidden too.", !studio);
        y -= 34;
        AeloRPDraw::text("The keys show on screen when you start.", mLeft, y, c.muted, false, mRight - mLeft);
        y -= 32;
        // Feel: one choice instead of three sliders.
        AeloRPDraw::text("Feel", mLeft, y, c.muted, false, 90);
        {
            const S32 chosen = feel(), from = mLeft + 96, each = (mRight - from - 8) / 3;
            for (S32 i = 0; i < 3; ++i)
            {
                const std::string id = llformat("feel%d", i);
                const LLRect box(from + i * (each + 4), y + 14, from + i * (each + 4) + each, y - 14);
                RPCreatorDraw::chip(give(box, id), kFeels[i].name, chosen == i, hover(id));
                spot(box, id, i == 0 ? "Long, soft glides for filming" : i == 1 ? "A little glide, easy to place" : "Stops and turns at once");
            }
        }
        y -= 36;
        const F32 speed = gSavedSettings.getF32("AeloFlycamSpeed");
        slider("speed", "Speed", AeloFlycamPolicy::speedShare(speed), pace(), "How fast it flies. The mouse wheel changes this while you fly.", y);
        y -= 32;
        const F32 turn = llclamp(gSavedSettings.getF32("AeloFlycamTurnSpeed"), .3f, 3.f);
        slider("look", "Look speed", (turn - .3f) / 2.7f, llformat("%.1fx", turn / 1.2f), "How fast the mouse or the stick turns the camera.", y);
        y -= 34;
        toggle("invert", "Flip looking up and down", gSavedSettings.getBOOL("AeloFlycamInvertY"), "Pull the mouse or stick back to look up.", y);
        y -= 30;
        toggle("guide", "Show the keys when I start", gSavedSettings.getBOOL("AeloFlycamGuide"), "H shows them at any time while you fly.", y);
        y -= 30;
        toggle("bar", "Show the fly cam bar", gSavedSettings.getBOOL("AeloFlycamBar"), "The small bar with speed and Leave. It hides by itself while you look around.", y);
        y -= 30;
        const bool people = gSavedSettings.getBOOL("AeloFlycamFocusPeople");
        toggle("people", "Blur behind people", people, "Whoever is in the middle of the view is kept sharp, and what is behind them blurs.", y);
        if (people)
        {
            y -= 32;
            const F32 blur = llclamp(gSavedSettings.getF32("AeloFlycamFocusBlur"), 0.f, 1.f);
            slider("blur", "Blur", blur, llformat("%d%%", ll_round(blur * 100.f)), "How much what is behind them blurs.", y);
        }
        y -= 38;
        // Controller: found by itself, nothing to map for a game pad.
        const std::string use = device();
        const bool off = use == "keyboard", stick = AeloFlycamPolicy::legacyJoystick(use);
        AeloRPDraw::text("Controller", mLeft, y, c.muted, false, 90);
        {
            const char* names[3] = {"Auto", "Off", "Joystick"};
            const char* hints[3] = {"A game pad works as soon as it is plugged in.", "Only the keyboard and mouse fly the camera.",
                "For other joysticks. You choose which stick does what."};
            const bool chosen[3] = {!off && !stick, off, stick};
            const S32 from = mLeft + 96, each = (mRight - from - 8) / 3;
            for (S32 i = 0; i < 3; ++i)
            {
                const std::string id = llformat("dev%d", i);
                const LLRect box(from + i * (each + 4), y + 14, from + i * (each + 4) + each, y - 14);
                RPCreatorDraw::chip(give(box, id), names[i], chosen[i], hover(id));
                spot(box, id, hints[i]);
            }
        }
        y -= 28;
        {
            const S32 kind = off ? 0 : AeloFlycamControl::controller();
            const std::string line = off ? "Controllers are ignored." :
                kind == 1 ? "Game pad found and ready." :
                kind == 2 ? (stick ? "Joystick found. Choose which stick does what:" : "Joystick found. Choose Joystick to use it.") :
                "None found. Plug one in and it just works.";
            dot(mLeft + 4, y, kind && !(kind == 2 && !stick) ? c.good : c.muted);
            AeloRPDraw::text(line, mLeft + 16, y, c.muted, false, mRight - mLeft - 16);
        }
        if (stick)
        {
            static const char* const kAxes[6][2] = {{"Forward", "AeloFlycamAxisForward"}, {"Sideways", "AeloFlycamAxisStrafe"}, {"Up", "AeloFlycamAxisLift"},
                {"Turn", "AeloFlycamAxisYaw"}, {"Nod", "AeloFlycamAxisPitch"}, {"Tilt", "AeloFlycamAxisRoll"}};
            const S32 each = (mRight - mLeft - 8) / 3;
            for (S32 i = 0; i < 6; ++i)
            {
                if (i % 3 == 0) y -= 32;
                const S32 value = gSavedSettings.getS32(kAxes[i][1]);
                const std::string id = llformat("axis%d", i);
                const LLRect box(mLeft + (i % 3) * (each + 4), y + 13, mLeft + (i % 3) * (each + 4) + each, y - 13);
                RPCreatorDraw::chip(give(box, id), std::string(kAxes[i][0]) + (value < 0 ? "  off" : llformat("  %d", value + 1)), false, hover(id));
                spot(box, id, "Click for the next stick direction, 1 to 6. Off leaves it alone.");
            }
            y -= 32;
            const LLRect more(mLeft, y + 13, mLeft + 132, y - 13);
            RPCreatorDraw::chip(give(more, "joystick"), "Joystick setup...", false, hover("joystick"), true);
            spot(more, "joystick", "Open the viewer's own joystick window");
        }
        if (!off)
        {
            y -= 32;
            const LLRect padKey(mLeft, y + 13, mLeft + 156, y - 13);
            RPCreatorDraw::chip(give(padKey, "pad"), "Controller settings...", false, hover("pad"), true);
            spot(padKey, "pad", "What each button does, how strong each stick is and where it rests");
        }
        if (stick)
        {
            y -= 32;
            const F32 dead = llclamp(gSavedSettings.getF32("AeloFlycamDeadZone"), 0.f, .5f);
            slider("dead", "Stick rest", dead / .5f, llformat("%d%%", ll_round(dead * 100.f)), "Raise this if the camera drifts when you let go of the stick.", y);
        }
        y -= 38;
        {
            const LLRect studioKey(mLeft, y + 13, mLeft + 112, y - 13), reset(mRight - 128, y + 13, mRight, y - 13);
            RPCreatorDraw::chip(give(studioKey, "studio"), "Photo Studio", false, hover("studio"), true);
            spot(studioKey, "studio", "Framing, lenses and saved camera spots");
            RPCreatorDraw::chip(give(reset, "reset"), "Back to normal", false, hover("reset"), true);
            spot(reset, "reset", "Put every fly cam setting back the way it came");
        }
        sSetupHeight = top - y + 26;
    }
    void press(const std::string& id) override
    {
        static const char* const kAxisSettings[6] = {"AeloFlycamAxisForward", "AeloFlycamAxisStrafe", "AeloFlycamAxisLift",
            "AeloFlycamAxisYaw", "AeloFlycamAxisPitch", "AeloFlycamAxisRoll"};
        if (id == "fly") AeloFlycamBar::toggle();
        else if (id.rfind("feel", 0) == 0) setFeel(id.back() - '0');
        else if (id == "invert" || id == "guide" || id == "bar" || id == "people")
        {
            const char* name = id == "invert" ? "AeloFlycamInvertY" : id == "guide" ? "AeloFlycamGuide" :
                id == "people" ? "AeloFlycamFocusPeople" : "AeloFlycamBar";
            gSavedSettings.setBOOL(name, !gSavedSettings.getBOOL(name));
        }
        else if (id.rfind("dev", 0) == 0)
            gSavedSettings.setString("AeloFlycamInputDevice", id == "dev0" ? "auto" : id == "dev1" ? "keyboard" : "controller");
        else if (id.rfind("axis", 0) == 0)
        {
            const char* name = kAxisSettings[llclamp(S32(id.back() - '0'), 0, 5)];
            const S32 value = gSavedSettings.getS32(name);
            gSavedSettings.setS32(name, value >= 5 ? -1 : value + 1);
        }
        else if (id == "joystick") LLFloaterReg::showInstance("pref_joystick");
        else if (id == "pad") LLFloaterReg::showInstance("aelo_flycam_pad");
        else if (id == "studio") LLFloaterReg::showInstance("aelo_photo_studio");
        else if (id == "reset")
        {
            for (const char* name : {"AeloFlycamSpeed", "AeloFlycamSmooth", "AeloFlycamLookSmooth", "AeloFlycamBrake", "AeloFlycamTurnSpeed",
                     "AeloFlycamDeadZone", "AeloFlycamInputDevice", "AeloFlycamInvertY", "AeloFlycamGuide", "AeloFlycamBar",
                     "AeloFlycamAxisForward", "AeloFlycamAxisStrafe", "AeloFlycamAxisLift", "AeloFlycamAxisYaw", "AeloFlycamAxisPitch", "AeloFlycamAxisRoll",
                     "AeloFlycamPad", "AeloPadAvatar", "AeloPadAutoLevel", "AeloFlycamFocusPeople", "AeloFlycamFocusBlur",
                     "AeloPadGameCamera", "AeloPadVibration", "AeloPadVibrationStrength", "AeloPadPrompts", "AeloPadMenus", "AeloPadShoulder"})
                if (auto control = gSavedSettings.getControl(name)) control->resetToDefault(true);
        }
    }
    void slide(const std::string& id, F32 value, bool, bool) override
    {
        if (id == "speed") gSavedSettings.setF32("AeloFlycamSpeed", AeloFlycamPolicy::speedAt(value));
        else if (id == "look") gSavedSettings.setF32("AeloFlycamTurnSpeed", ll_round((.3f + llclamp(value, 0.f, 1.f) * 2.7f) * 10.f) / 10.f);
        else if (id == "dead") gSavedSettings.setF32("AeloFlycamDeadZone", ll_round(llclamp(value, 0.f, 1.f) * 50.f) / 100.f);
        else if (id == "blur") gSavedSettings.setF32("AeloFlycamFocusBlur", ll_round(llclamp(value, 0.f, 1.f) * 20.f) / 20.f);
    }

private:
    void slider(const std::string& id, const std::string& label, F32 share, const std::string& value, const std::string& hint, S32 y)
    {
        const auto c = AeloRPDraw::colors();
        const LLRect box(mLeft + 96, y + 12, mRight - 66, y - 12);
        AeloRPDraw::text(label, mLeft, y, c.muted, false, 92);
        RPCreatorDraw::slider(box, llclamp(share, 0.f, 1.f), hover(id));
        AeloRPDraw::text(value, mRight, y, c.text, true, 62, 2);
        track(box, id, hint);
    }
    void toggle(const std::string& id, const std::string& label, bool on, const std::string& hint, S32 y)
    {
        const auto c = AeloRPDraw::colors();
        AeloRPDraw::text(label, mLeft, y, c.text, false, mRight - mLeft - 48);
        RPCreatorDraw::toggle(LLRect(mRight - 38, y + 11, mRight, y - 11), ease("on" + id, on ? 1.f : 0.f));
        spot(LLRect(mLeft, y + 14, mRight, y - 14), id, hint);
    }
    S32 mLeft = 18, mRight = 322;
};
}

void AeloFlycamBar::registerUI()
{
    LLUICtrl::CommitCallbackRegistry::currentRegistrar().add("Aelo.Flycam.Toggle", [](LLUICtrl*, const LLSD&) { toggle(); });
    // The game pad's own settings open from the setup card.
    LLFloaterReg::add("aelo_flycam_pad", "floater_aelo_flycam_pad.xml", (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterAeloFlycamPad>);
    LLUICtrl::EnableCallbackRegistry::currentRegistrar().add("Aelo.Flycam.On", [](LLUICtrl*, const LLSD&) { return flying(); });
}

void AeloFlycamBar::toggle()
{
    if (AeloPhoto::cameraMode()) { say("Photo Studio has the camera. Use Free camera there."); return; }
    if (AeloFlycam::navigating()) { AeloFlycam::stop(); return; }
    if (AeloFlycam::start()) wake();
    else say(AeloFlycamControl::refusal());
}

void AeloFlycamBar::wake()
{
    sStarted = sTouched = clockNow();
    sAsked = false;
    sGreeting = gSavedSettings.getBOOL("AeloFlycamGuide");
    ensure();
}

void AeloFlycamBar::touch() { sTouched = clockNow(); }

void AeloFlycamBar::keys()
{
    const bool showing = AeloFlycamPolicy::guideShown(sAsked, sGreeting, clockNow() - sStarted) > .5f;
    sAsked = !showing;
    sGreeting = false;
    touch();
}

void AeloFlycamBar::say(const std::string& line)
{
    sSaid = line;
    sSaidUntil = clockNow() + 4.;
    ensure();
}

LLPanel* AeloFlycamBar::setup() { return new Setup; }
S32 AeloFlycamBar::setupHeight() { return sSetupHeight; }
