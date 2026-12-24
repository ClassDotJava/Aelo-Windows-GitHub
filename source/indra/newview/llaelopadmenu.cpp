/** The pad's game menu, its two wheels and the pad in windows. SPDX-License-Identifier: LGPL-2.1-only
 *
 * Menu opens the game menu: the places you go most, as big tiles. Holding LB
 * brings up the emote wheel and RB the quick wheel; point with either stick
 * and let go. D-pad down brings out your phone. Whatever opens from here the
 * pad works: the left stick is a pointer and A clicks, the D-pad steps from
 * control to control and through lists, B goes back, the bumpers change tabs,
 * the triggers page and the right stick scrolls. Menu takes you back to the
 * world. llaelopadgame.cpp hands the pad over once a frame; the rules are in
 * llaelopadmenupolicy.h. Nothing here holds up quitting. */
#include "llviewerprecompiledheaders.h"
#include "llaelopadmenu.h"
#include "llaelopadmenupolicy.h"
#include "llaeloflycambar.h"
#include "llaelomotion.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llanimationstates.h"
#include "llavatarnamecache.h"
#include "llcombobox.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llgesturemgr.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "llmenugl.h"
#include "llradiogroup.h"
#include "llrender2dutils.h"
#include "llrootview.h"
#include "llscrollcontainer.h"
#include "llsearcheditor.h"
#include "llslider.h"
#include "llsliderctrl.h"
#include "llspinctrl.h"
#include "lltabcontainer.h"
#include "llviewerinventory.h"
#include "llviewerregion.h"
#include "llviewerwindow.h"
#include "rpcreatormode/llrpcreatordraw.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <string>
#include <vector>

namespace
{
namespace M = AeloPadMenu;
using AeloPadGame::bit;

enum class Show { Nothing, Menu, Wheel, Window };
enum { EmoteWheel, QuickWheel };

struct Gesture
{
    std::string name;
    LLUUID id;
};

// The pad this frame, the way the menus read it. y is up.
struct In
{
    U32 down = 0u, fresh = 0u;
    F32 lx = 0.f, ly = 0.f, rx = 0.f, ry = 0.f, lt = 0.f, rt = 0.f;
    F32 dt = 0.f;
    F64 now = 0.;
};

struct State
{
    Show showing = Show::Nothing;
    U32 swallowed = 0u; // held as something opened or closed: they count again once let go

    // ---- the game menu
    int chosen = 0;
    F64 opened = 0.;
    M::Repeat repeat;

    // ---- the wheels
    int kind = EmoteWheel;
    U32 wheelButton = 0u;
    M::Wheel wheel;
    int page = 0;
    std::vector<Gesture> gestures;
    F32 aimX = 0.f, aimY = 0.f;
    int lastEmote = -1, lastQuick = -1;
    LLUUID lastGesture;
    bool dancing = false;

    // ---- the pad in a window
    LLHandle<LLFloater> window;
    bool fromMenu = false;
    bool pointing = false;          // A clicks where the pointer is, not what has focus
    bool aDown = false, yDown = false;
    bool lt = false, rt = false;
    F64 lastA = -10.;
    LLCoordGL lastAAt;
    F32 carryX = 0.f, carryY = 0.f; // the pointer's part pixels
    F64 pointerMoved = -10.;
    M::Scroll scroll;
    M::Repeat keys, pages;
    std::string title;
    bool search = false;
    F64 lookedAt = -10.;
};
State s;
LLHandle<LLView> sLayer;

LLView* ensureLayer();

// ---- small things
void buzzTick() { AeloPadKit::buzz(AeloPadGame::Buzz{0.f, .14f, 16}); }

LLCoordGL rawOf(const LLCoordGL& at)
{
    // The clicks take window pixels, as the window delivers them, not the UI's scaled ones.
    const LLVector2& scale = gViewerWindow->getDisplayScale();
    return LLCoordGL(ll_round(F32(at.mX) * scale.mV[VX]), ll_round(F32(at.mY) * scale.mV[VY]));
}

void pointTo(S32 x, S32 y)
{
    gViewerWindow->moveCursorTo(x, y);
    s.pointerMoved = LLFrameTimer::getElapsedSeconds();
    AeloPadKit::touchedNow();
}

LLView* focusView() { return dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus()); }

bool layerHasKeys()
{
    const LLView* layer = sLayer.get();
    return layer && focusView() == layer;
}

void dropLayerKeys()
{
    if (layerHasKeys()) gFocusMgr.setKeyboardFocus(nullptr);
}

// The window a view sits in: the outermost one, as a conversation sits in Conversations.
LLFloater* windowOf(LLView* view)
{
    LLFloater* found = nullptr;
    for (; view; view = view->getParent())
    {
        if (auto* floater = dynamic_cast<LLFloater*>(view)) found = floater;
    }
    return found;
}

bool usable(const LLFloater* floater) { return floater && floater->isShown() && !floater->getIsChrome(); }

bool inside(const LLView* view, const LLFloater* floater) { return view && floater && (view == floater || view->hasAncestor(floater)); }

// The window the pad works: the one with the keys, else the one it opened.
LLFloater* target()
{
    LLFloater* focused = windowOf(focusView());
    if (usable(focused))
    {
        if (s.window.get() != focused) s.lookedAt = -10.;
        s.window = focused->getHandle();
        return focused;
    }
    LLFloater* kept = s.window.get();
    return usable(kept) ? kept : nullptr;
}

bool typing(LLView* view)
{
    const auto* ctrl = dynamic_cast<const LLUICtrl*>(view);
    return ctrl && ctrl->acceptsTextInput();
}

// Controls whose value up and down would change: there the D-pad steps on instead.
bool setsValue(LLView* view)
{
    for (int i = 0; view && i < 3; ++i, view = view->getParent())
    {
        if (dynamic_cast<LLComboBox*>(view) || dynamic_cast<LLSpinCtrl*>(view) || dynamic_cast<LLSliderCtrl*>(view)
            || dynamic_cast<LLSlider*>(view) || dynamic_cast<LLRadioGroup*>(view))
            return true;
    }
    return false;
}

// A key as the keyboard sends it: to what has focus, then up through what holds
// it to its window. Only scrolling is left to the stick, so the D-pad steps.
bool keyed(LLView* focus, const LLFloater* floater, KEY key, MASK mask, bool scrolls)
{
    for (LLView* view = focus; view; view = view->getParent())
    {
        if ((scrolls || !dynamic_cast<LLScrollContainer*>(view)) && view->getVisible() && view->getEnabled() && view->handleKeyHere(key, mask))
            return true;
        if (view == floater) break;
    }
    return false;
}

struct Control
{
    LLUICtrl* ctrl;
    LLRect box; // as much of it as can be seen
};

// The controls of a window you could tab to, where they show on screen.
void gatherControls(LLView* view, S32 x, S32 y, const LLRect& clip, std::vector<Control>& out)
{
    for (LLView* child : *view->getChildList())
    {
        if (out.size() >= 800) return;
        if (!child->getVisible()) continue;
        LLRect box = child->getRect();
        box.translate(x, y);
        LLRect seen = box;
        seen.intersectWith(clip);
        if (seen.getWidth() < 4 || seen.getHeight() < 4) continue;
        auto* ctrl = dynamic_cast<LLUICtrl*>(child);
        if (ctrl && ctrl->hasTabStop() && ctrl->getEnabled() && !dynamic_cast<LLPanel*>(child) && !dynamic_cast<LLScrollContainer*>(child))
            out.push_back({ctrl, seen});
        gatherControls(child, box.mLeft, box.mBottom, seen, out);
    }
}

bool searchField(LLUICtrl* ctrl)
{
    if (dynamic_cast<LLSearchEditor*>(ctrl)) return true;
    if (!dynamic_cast<LLLineEditor*>(ctrl)) return false;
    std::string name = ctrl->getName();
    LLStringUtil::toLower(name);
    return name.find("search") != std::string::npos || name.find("filter") != std::string::npos;
}

LLUICtrl* findSearch(LLView* view)
{
    for (LLView* child : *view->getChildList())
    {
        if (!child->getVisible()) continue;
        auto* ctrl = dynamic_cast<LLUICtrl*>(child);
        if (ctrl && ctrl->getEnabled() && searchField(ctrl)) return ctrl;
        if (LLUICtrl* found = findSearch(child)) return found;
    }
    return nullptr;
}

LLTabContainer* findTabs(LLView* view)
{
    for (LLView* child : *view->getChildList())
    {
        if (!child->getVisible()) continue;
        auto* tabs = dynamic_cast<LLTabContainer*>(child);
        if (tabs && tabs->getTabCount() > 1) return tabs;
        if (LLTabContainer* found = findTabs(child)) return found;
    }
    return nullptr;
}

// Your open windows, frontmost first.
std::vector<LLFloater*> openWindows()
{
    std::vector<LLFloater*> out;
    if (!gFloaterView) return out;
    for (LLView* view : *gFloaterView->getChildList())
    {
        auto* floater = dynamic_cast<LLFloater*>(view);
        if (usable(floater)) out.push_back(floater);
    }
    return out;
}

LLMenuHolderGL* openMenus()
{
    LLMenuHolderGL* menus = LLMenuGL::sMenuContainer;
    return menus && menus->hasVisibleMenu() ? menus : nullptr;
}

// ---- the mouse buttons the pad holds
void releaseA()
{
    if (!s.aDown) return;
    s.aDown = false;
    if (gViewerWindow) gViewerWindow->handleMouseUp(gViewerWindow->getWindow(), rawOf(gViewerWindow->getCurrentMouse()), MASK_NONE);
}

void releaseY()
{
    if (!s.yDown) return;
    s.yDown = false;
    if (gViewerWindow) gViewerWindow->handleRightMouseUp(gViewerWindow->getWindow(), rawOf(gViewerWindow->getCurrentMouse()), MASK_NONE);
}

void releaseMouse()
{
    releaseA();
    releaseY();
}

// ---- emotes
void stopDance()
{
    if (!s.dancing) return;
    s.dancing = false;
    gAgent.sendAnimationRequest(ANIM_AGENT_DANCE1, ANIM_REQUEST_STOP);
}

void playEmote(int emote)
{
    if (emote == M::Dance)
    {
        // A dance goes on until you dance again or walk off.
        if (s.dancing)
        {
            stopDance();
            return;
        }
        gAgent.sendAnimationRequest(ANIM_AGENT_DANCE1, ANIM_REQUEST_START);
        s.dancing = true;
        return;
    }
    stopDance();
    const LLUUID* body = nullptr;
    const LLUUID* face = nullptr;
    switch (emote)
    {
    case M::Wave: body = &ANIM_AGENT_HELLO; face = &ANIM_AGENT_EXPRESS_TOOTHSMILE; break;
    case M::Laugh: body = &ANIM_AGENT_LAUGH_SHORT; face = &ANIM_AGENT_EXPRESS_LAUGH; break;
    case M::Clap: body = &ANIM_AGENT_CLAP; face = &ANIM_AGENT_EXPRESS_SMILE; break;
    case M::Bow: body = &ANIM_AGENT_BOW; break;
    case M::Shrug: body = &ANIM_AGENT_SHRUG; face = &ANIM_AGENT_EXPRESS_SHRUG; break;
    case M::Kiss: body = &ANIM_AGENT_BLOW_KISS; face = &ANIM_AGENT_EXPRESS_KISS; break;
    case M::Peace: body = &ANIM_AGENT_PEACE; face = &ANIM_AGENT_EXPRESS_TOOTHSMILE; break;
    default: return;
    }
    gAgent.sendAnimationRequest(*body, ANIM_REQUEST_START);
    if (face) gAgent.sendAnimationRequest(*face, ANIM_REQUEST_START);
}

void playGesture(const LLUUID& id)
{
    if (id.notNull() && LLGestureMgr::instanceExists()) LLGestureMgr::instance().playGesture(id);
}

// Your active gestures, by name.
void readGestures()
{
    s.gestures.clear();
    if (!LLGestureMgr::instanceExists()) return;
    for (const auto& active : LLGestureMgr::instance().getActiveGestures())
    {
        const LLViewerInventoryItem* item = gInventory.getItem(active.first);
        if (!item || item->getName().empty()) continue;
        s.gestures.push_back({item->getName(), active.first});
    }
    std::sort(s.gestures.begin(), s.gestures.end(),
        [](const Gesture& a, const Gesture& b) { return LLStringUtil::compareDictInsensitive(a.name, b.name) < 0; });
}

// ---- what is showing
void closeMenu()
{
    s.showing = Show::Nothing;
    dropLayerKeys();
}

// Back to the world: the pad and the keys walk you again. The window stays open.
void toWorld()
{
    releaseMouse();
    s.showing = Show::Nothing;
    s.window = LLHandle<LLFloater>();
    s.fromMenu = false;
    if (gFocusMgr.getKeyboardFocus()) gFocusMgr.setKeyboardFocus(nullptr);
}

void openMenu(F64 now, bool fresh)
{
    LLView* layer = ensureLayer();
    if (!layer) return;
    releaseMouse();
    // Out of first person and the base viewer's pointer: the menu is yours now.
    if (gAgentCamera.cameraMouselook()) gAgentCamera.changeCameraToDefault();
    if (gAgent.isUsingMouseCursor()) gAgent.toggleMouseCursorMode();
    s.showing = Show::Menu;
    s.opened = fresh ? now : now - 1.;
    s.repeat = M::Repeat();
    s.window = LLHandle<LLFloater>();
    if (auto* keys = dynamic_cast<LLUICtrl*>(layer)) gFocusMgr.setKeyboardFocus(keys);
    if (fresh) buzzTick();
}

void enterWindow(LLFloater* floater, bool fromMenu)
{
    if (!ensureLayer()) return;
    dropLayerKeys();
    s.showing = Show::Window;
    s.fromMenu = fromMenu;
    s.lookedAt = -10.;
    s.pointing = false;
    s.scroll = M::Scroll();
    if (!usable(floater))
    {
        s.window = LLHandle<LLFloater>();
        return;
    }
    s.window = floater->getHandle();
    // The pointer comes to the window, so A works it at once.
    const LLRect box = floater->calcScreenRect();
    pointTo(box.getCenterX(), box.getCenterY());
    s.pointing = true;
}

// The window closed under the pad: back to the menu it came from, or to the world.
void closed()
{
    releaseMouse();
    if (s.fromMenu) openMenu(LLFrameTimer::getElapsedSeconds(), false);
    else toWorld();
}

void openItem(int item, bool fromMenu)
{
    const char* name = nullptr;
    LLSD key;
    switch (item)
    {
    case M::Inventory: name = "aelo_inventory_flow"; break;
    case M::Outfits: name = "aelo_outfits"; break;
    case M::People: name = "im_container"; key = LLSD().with("aelo_tab", "all"); break;
    case M::Chats: name = "im_container"; key = LLSD().with("aelo_tab", "nearby_chat"); break;
    case M::Map: name = "world_map"; break;
    case M::GoTo: name = "aelo_go_to"; break;
    case M::Search: name = "search"; break;
    case M::Photo: name = "aelo_photo_studio"; break;
    case M::Phone: name = "aelo_phone"; break;
    case M::Emotes: name = "gestures"; break;
    case M::Controller: name = "aelo_flycam_pad"; break;
    case M::Settings: name = "aelo_settings"; break;
    case M::FlyCam:
        toWorld();
        AeloFlycamBar::toggle();
        return;
    default: return;
    }
    enterWindow(LLFloaterReg::showInstance(name, key, true), fromMenu);
}

// X in the menu: the windows you already have open, the frontmost first.
void yourWindows()
{
    const std::vector<LLFloater*> open = openWindows();
    if (open.empty()) return;
    LLFloater* front = open.front();
    gFloaterView->bringToFront(front, true, true);
    enterWindow(front, true);
}

void beginWheel(int kind, U32 button, F64 now)
{
    if (!ensureLayer()) return;
    releaseMouse();
    s.showing = Show::Wheel;
    s.kind = kind;
    s.wheelButton = button;
    M::begin(s.wheel, now);
    s.page = 0;
    s.aimX = s.aimY = 0.f;
    if (kind == EmoteWheel) readGestures();
}

std::string sliceLabel(int slice)
{
    if (slice < 0 || slice >= M::kSlices) return std::string();
    if (s.kind == QuickWheel) return M::kItemInfo[M::kQuick[slice]].title;
    if (s.page == 0) return M::kEmoteNames[slice];
    const int i = M::gestureAt(s.page, slice, int(s.gestures.size()));
    return i >= 0 ? s.gestures[i].name : std::string();
}

void pick(int slice)
{
    if (slice < 0 || slice >= M::kSlices) return;
    if (s.kind == QuickWheel)
    {
        s.lastQuick = slice;
        openItem(M::kQuick[slice], false);
        return;
    }
    if (s.page == 0)
    {
        s.lastEmote = slice;
        s.lastGesture.setNull();
        playEmote(slice);
        return;
    }
    const int i = M::gestureAt(s.page, slice, int(s.gestures.size()));
    if (i < 0) return;
    s.lastGesture = s.gestures[i].id;
    s.lastEmote = -1;
    playGesture(s.lastGesture);
}

// A quick tap of the bumper: the last one again.
void again()
{
    if (s.kind == QuickWheel)
    {
        if (s.lastQuick >= 0) openItem(M::kQuick[s.lastQuick], false);
        return;
    }
    if (s.lastGesture.notNull()) playGesture(s.lastGesture);
    else if (s.lastEmote >= 0) playEmote(s.lastEmote);
}

// ---- the pad in a window
void movePointer(const In& in)
{
    const M::Nudge nudge = M::pointer(in.lx, in.ly, in.dt);
    if (nudge.x == 0.f && nudge.y == 0.f)
    {
        s.carryX = s.carryY = 0.f;
        return;
    }
    s.carryX += nudge.x;
    s.carryY += nudge.y;
    const S32 dx = S32(s.carryX), dy = S32(s.carryY);
    s.carryX -= F32(dx);
    s.carryY -= F32(dy);
    if (!dx && !dy) return;
    const LLCoordGL at = gViewerWindow->getCurrentMouse();
    pointTo(at.mX + dx, at.mY + dy);
    s.pointing = true;
}

// Scrolling works under the pointer; off the window, the pointer comes back to it first.
void scrollWindow(LLFloater* floater, S32 clicks)
{
    const LLRect box = floater->calcScreenRect();
    const LLCoordGL at = gViewerWindow->getCurrentMouse();
    if (!box.pointInRect(at.mX, at.mY)) pointTo(box.getCenterX(), box.getCenterY());
    gViewerWindow->handleScrollWheel(clicks);
}

void step(LLFloater* floater, M::Step go)
{
    const KEY key = go.x > 0 ? KEY_RIGHT : go.x < 0 ? KEY_LEFT : go.y > 0 ? KEY_UP : KEY_DOWN;
    if (LLMenuHolderGL* menus = openMenus())
    {
        menus->handleKey(key, MASK_NONE, true);
        s.pointing = false;
        return;
    }
    LLView* focus = focusView();
    const bool in = inside(focus, floater);
    // Lists, trees and windows of their own move with the keys, as they would with arrows.
    if (in && !typing(focus) && !(go.y && setsValue(focus)) && keyed(focus, floater, key, MASK_NONE, false))
    {
        s.pointing = false;
        return;
    }
    // Otherwise on to the nearest control that way.
    std::vector<Control> spots;
    const LLRect area = floater->calcScreenRect();
    gatherControls(floater, area.mLeft, area.mBottom, area, spots);
    LLRect from;
    if (in && focus != floater) from = focus->calcScreenRect();
    else
    {
        const LLCoordGL at = gViewerWindow->getCurrentMouse();
        from = LLRect(at.mX - 1, at.mY + 1, at.mX + 1, at.mY - 1);
    }
    std::vector<M::Box> boxes;
    boxes.reserve(spots.size());
    for (const Control& spot : spots) boxes.push_back({spot.box.mLeft, spot.box.mTop, spot.box.mRight, spot.box.mBottom});
    const int to = M::nearest({from.mLeft, from.mTop, from.mRight, from.mBottom}, boxes.data(), int(boxes.size()), go);
    if (to >= 0 && spots[to].ctrl != focus)
    {
        spots[to].ctrl->setFocus(true);
        pointTo(spots[to].box.getCenterX(), spots[to].box.getCenterY());
        s.pointing = true;
        buzzTick();
        return;
    }
    // Nothing that way: the pointer takes a step.
    const LLCoordGL at = gViewerWindow->getCurrentMouse();
    pointTo(at.mX + ll_round(F32(go.x) * M::kNudge), at.mY + ll_round(F32(go.y) * M::kNudge));
    s.pointing = true;
}

void pageKeys(LLFloater* floater, const In& in)
{
    s.lt = s.lt ? in.lt > .35f : in.lt > .6f;
    s.rt = s.rt ? in.rt > .35f : in.rt > .6f;
    const M::Step go = M::repeat(s.pages, M::Step{0, s.lt ? 1 : (s.rt ? -1 : 0)}, in.now);
    if (!go.y) return;
    LLView* focus = focusView();
    if (inside(focus, floater) && !typing(focus) && keyed(focus, floater, go.y > 0 ? KEY_PAGE_UP : KEY_PAGE_DOWN, MASK_NONE, true))
    {
        s.pointing = false;
        return;
    }
    scrollWindow(floater, go.y > 0 ? -5 : 5);
}

void pressA(LLFloater* floater, F64 now)
{
    if (!s.pointing)
    {
        // The D-pad chose something: A takes it, as Return would.
        if (LLMenuHolderGL* menus = openMenus())
        {
            menus->handleKey(KEY_RETURN, MASK_NONE, true);
            return;
        }
        LLView* focus = focusView();
        if (inside(focus, floater) && !typing(focus))
        {
            if (setsValue(focus))
            {
                buzzTick(); // it was set as you went
                return;
            }
            if (keyed(focus, floater, KEY_RETURN, MASK_NONE, false)) return;
        }
    }
    // A click where the pointer is; held while A is, so things can be dragged.
    const LLCoordGL at = gViewerWindow->getCurrentMouse();
    LLWindow* window = gViewerWindow->getWindow();
    if (M::twice(s.lastA, s.lastAAt.mX, s.lastAAt.mY, now, at.mX, at.mY))
    {
        gViewerWindow->handleLeftMouseDoubleClick(window, rawOf(at), MASK_NONE);
        s.lastA = -10.;
    }
    else
    {
        gViewerWindow->handleMouseDown(window, rawOf(at), MASK_NONE);
        s.lastA = now;
        s.lastAAt = at;
    }
    s.aDown = true;
}

void pressY()
{
    gViewerWindow->handleRightMouseDown(gViewerWindow->getWindow(), rawOf(gViewerWindow->getCurrentMouse()), MASK_NONE);
    s.yDown = true;
    s.pointing = true;
}

// B: back a step in the window, as Escape does; at its first step it closes.
void back(LLFloater* floater)
{
    if (LLMenuHolderGL* menus = openMenus())
    {
        menus->hideMenus();
        return;
    }
    LLView* focus = focusView();
    if (inside(focus, floater) && focus != floater && typing(focus))
    {
        // Out of the text first; the window stays.
        gFocusMgr.setKeyboardFocus(floater);
        return;
    }
    if (!inside(focus, floater))
    {
        gFocusMgr.setKeyboardFocus(floater);
        focus = floater;
    }
    const LLHandle<LLFloater> handle = floater->getHandle();
    const bool used = keyed(focus, floater, KEY_ESCAPE, MASK_NONE, true);
    LLFloater* still = handle.get();
    if (!usable(still))
    {
        closed();
        return;
    }
    // It went back a step of its own and kept the keys: stay.
    if (used && inside(focusView(), still)) return;
    still->closeFloater();
    if (!usable(handle.get())) closed();
}

// X: the window's search, by Ctrl+F if it answers that, else its search field.
void search(LLFloater* floater)
{
    LLView* focus = focusView();
    if (!inside(focus, floater)) focus = floater;
    if (keyed(focus, floater, 'F', MASK_CONTROL, false))
    {
        s.pointing = false;
        return;
    }
    if (LLUICtrl* field = findSearch(floater))
    {
        field->setFocus(true);
        const LLRect box = field->calcScreenRect();
        pointTo(box.getCenterX(), box.getCenterY());
        s.pointing = true;
        buzzTick();
    }
}

// View: the window furthest back comes to the front, so every window takes a turn.
void nextWindow(LLFloater* floater)
{
    const std::vector<LLFloater*> open = openWindows();
    LLFloater* last = nullptr;
    for (LLFloater* other : open)
    {
        if (other != floater) last = other;
    }
    if (!last) return;
    gFloaterView->bringToFront(last, true, true);
    s.window = last->getHandle();
    s.lookedAt = -10.;
    const LLRect box = last->calcScreenRect();
    pointTo(box.getCenterX(), box.getCenterY());
    s.pointing = true;
    buzzTick();
}

// LB and RB: the tabs under the pointer, else the window's first tabs.
void tabs(LLFloater* floater, int way)
{
    LLTabContainer* found = nullptr;
    const LLCoordGL at = gViewerWindow->getCurrentMouse();
    S32 x = 0, y = 0;
    floater->screenPointToLocal(at.mX, at.mY, &x, &y);
    for (LLView* view = floater->childFromPoint(x, y, true); view && view != floater && !found; view = view->getParent())
    {
        found = dynamic_cast<LLTabContainer*>(view);
    }
    if (!found || found->getTabCount() < 2) found = findTabs(floater);
    if (!found) return;
    if (way > 0) found->selectNextTab();
    else found->selectPrevTab();
    buzzTick();
}

// ---- once a frame, for each thing that can show
void idle(const In& in, const AeloPadMenu::Pad& pad)
{
    if (!gFocusMgr.getAppHasFocus()) return;
    const M::Free room = M::allowed(pad.mode, pad.grabbed, pad.taken);
    if (room.menu && (in.fresh & bit(AeloPadGame::Start))) openMenu(in.now, true);
    else if (room.emotes && (in.fresh & bit(AeloPadGame::LeftShoulder))) beginWheel(EmoteWheel, bit(AeloPadGame::LeftShoulder), in.now);
    else if (room.quick && (in.fresh & bit(AeloPadGame::RightShoulder))) beginWheel(QuickWheel, bit(AeloPadGame::RightShoulder), in.now);
    else if (room.phone && (in.fresh & bit(AeloPadGame::DpadDown))) openItem(M::Phone, false);
}

void moveChoice(M::Step go)
{
    const int to = M::moved(s.chosen, go, M::kColumns, M::kMenuItems);
    if (to >= 0 && to != s.chosen)
    {
        s.chosen = to;
        buzzTick();
    }
}

void menuPlay(const In& in)
{
    if (in.fresh & (bit(AeloPadGame::East) | bit(AeloPadGame::Start)))
    {
        closeMenu();
        return;
    }
    if (in.fresh & bit(AeloPadGame::South))
    {
        openItem(M::kMenu[s.chosen], true);
        return;
    }
    if (in.fresh & bit(AeloPadGame::West))
    {
        yourWindows();
        return;
    }
    M::Step want = M::dpad(in.down);
    if (!want.any()) want = M::leaned(in.lx, in.ly);
    const M::Step go = M::repeat(s.repeat, want, in.now);
    if (go.any()) moveChoice(go);
}

void wheelPlay(const In& in, U32 held)
{
    // Either stick points: whichever is pushed further.
    F32 x = in.lx, y = in.ly;
    if (in.rx * in.rx + in.ry * in.ry > x * x + y * y)
    {
        x = in.rx;
        y = in.ry;
    }
    s.aimX = x;
    s.aimY = y;
    if (M::aim(s.wheel, x, y) && !sliceLabel(s.wheel.chosen).empty()) buzzTick();
    if (s.kind == EmoteWheel && (in.fresh & bit(AeloPadGame::RightShoulder)))
    {
        const int pages = M::pages(int(s.gestures.size()));
        if (pages > 1)
        {
            s.page = (s.page + 1) % pages;
            buzzTick();
        }
    }
    if (held & s.wheelButton) return;
    // Let go: what it points at happens.
    const M::Let let = M::let(s.wheel, in.now);
    const int slice = s.wheel.chosen;
    s.showing = Show::Nothing;
    if (let == M::Choose) pick(slice);
    else if (let == M::Again) again();
}

void windowPlay(const In& in)
{
    LLFloater* floater = target();
    if (!floater)
    {
        closed();
        return;
    }
    if (in.fresh & bit(AeloPadGame::Start))
    {
        toWorld();
        return;
    }
    if (s.aDown && !(in.down & bit(AeloPadGame::South))) releaseA();
    if (s.yDown && !(in.down & bit(AeloPadGame::North))) releaseY();
    movePointer(in);
    if (const int clicks = M::scrolled(s.scroll, in.ry, in.dt)) scrollWindow(floater, clicks);
    const M::Step go = M::repeat(s.keys, M::dpad(in.down), in.now);
    if (go.any()) step(floater, go);
    pageKeys(floater, in);
    // One button a frame: any of them can close the window.
    if (in.fresh & bit(AeloPadGame::South)) pressA(floater, in.now);
    else if (in.fresh & bit(AeloPadGame::North)) pressY();
    else if (in.fresh & bit(AeloPadGame::East)) back(floater);
    else if (in.fresh & bit(AeloPadGame::West)) search(floater);
    else if (in.fresh & bit(AeloPadGame::Select)) nextWindow(floater);
    else if (in.fresh & bit(AeloPadGame::LeftShoulder)) tabs(floater, -1);
    else if (in.fresh & bit(AeloPadGame::RightShoulder)) tabs(floater, 1);
}

// ---- on screen
void itemIcon(int item, const LLRect& box, const LLColor4& ink, F32 stroke)
{
    using I = AeloIcons::Icon;
    switch (item)
    {
    case M::Phone:
        AeloRPDraw::icon("path:8,3 16,3 17,4 17,20 16,21 8,21 7,20 7,4 8,3|11,18 13,18", box, ink, stroke);
        return;
    case M::Controller:
        AeloRPDraw::icon("path:8,7 16,7 20,10 21,16 18,18 15,15 9,15 6,18 3,16 4,10 8,7|8,9 8,13|6,11 10,11|15,10 16,11|17,12 18,13", box, ink, stroke);
        return;
    default:
        break;
    }
    static constexpr I kIcons[M::kItems] = {I::Folder, I::Outfit, I::People, I::Chat, I::Map, I::Discover, I::Search,
        I::Photo, I::None, I::Gesture, I::None, I::Settings, I::Flycam};
    if (item >= 0 && item < M::kItems && kIcons[item] != I::None) AeloRPDraw::icon(kIcons[item], box, ink, stroke);
}

int tileOf(const std::string& id)
{
    if (id.rfind("tile:", 0) != 0) return -1;
    const int i = std::atoi(id.c_str() + 5);
    return i >= 0 && i < M::kMenuItems ? i : -1;
}

// A button and what it does, from x along. Gives back where the next one goes.
constexpr S32 kHintKey = 24;
S32 hintWidth(int glyph, const std::string& says)
{
    return AeloPadKit::keyWidth(glyph, kHintKey) + 7 + AeloRPDraw::textWidth(says, false, true) + 18;
}

S32 padHint(S32 x, S32 y, int glyph, const std::string& says, F32 alpha)
{
    const AeloRPDraw::Colors c = AeloRPDraw::colors();
    const S32 key = AeloPadKit::keyWidth(glyph, kHintKey);
    AeloPadKit::drawKey(glyph, x + key / 2, y, kHintKey, alpha);
    const S32 words = AeloRPDraw::textWidth(says, false, true);
    AeloRPDraw::text(says, x + key + 7, y, c.text % alpha, false, words + 4, 0, true);
    return x + key + 7 + words + 18;
}

void focusOutline(const LLRect& box, const LLColor4& ink)
{
    const F32 l = F32(box.mLeft) - 3.f, r = F32(box.mRight) + 3.f, t = F32(box.mTop) + 3.f, b = F32(box.mBottom) - 3.f;
    RPCreatorDraw::line(l, t, r, t, 2.f, ink);
    RPCreatorDraw::line(r, t, r, b, 2.f, ink);
    RPCreatorDraw::line(r, b, l, b, 2.f, ink);
    RPCreatorDraw::line(l, b, l, t, 2.f, ink);
}

// One layer in front of everything. It only takes clicks while the menu is up;
// otherwise every click goes through to what is under it.
class MenuLayer final : public LLRPCreatorPane
{
public:
    void draw() override
    {
        if (const auto* parent = getParent(); parent && getRect() != parent->getLocalRect()) setShape(parent->getLocalRect());
        LLRPCreatorPane::draw();
    }

    // The keyboard works the menu too.
    bool handleKeyHere(KEY key, MASK mask) override
    {
        if (s.showing != Show::Menu || mask != MASK_NONE) return false;
        switch (key)
        {
        case KEY_ESCAPE: closeMenu(); return true;
        case KEY_RETURN: openItem(M::kMenu[s.chosen], true); return true;
        case KEY_LEFT: moveChoice(M::Step{-1, 0}); return true;
        case KEY_RIGHT: moveChoice(M::Step{1, 0}); return true;
        case KEY_UP: moveChoice(M::Step{0, 1}); return true;
        case KEY_DOWN: moveChoice(M::Step{0, -1}); return true;
        default: return false;
        }
    }

protected:
    bool solid() const override { return false; }

    void press(const std::string& id) override
    {
        if (s.showing != Show::Menu) return;
        if (id == "veil")
        {
            closeMenu();
            return;
        }
        if (id == "windows")
        {
            yourWindows();
            return;
        }
        const int tile = tileOf(id);
        if (tile < 0) return;
        s.chosen = tile;
        openItem(M::kMenu[tile], true);
    }

    void paint() override
    {
        if (!gViewerWindow) return;
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const LLRect view = gViewerWindow->getWorldViewRectScaled();
        const LLCoordGL mouse = gViewerWindow->getCurrentMouse();
        const bool mouseMoved = mouse.mX != mMouse.mX || mouse.mY != mMouse.mY;
        mMouse = mouse;
        const F32 menu = ease("menu", s.showing == Show::Menu ? 1.f : 0.f);
        if (menu > .01f) drawMenu(menu, now, view, mouseMoved);
        const bool wheelUp = s.showing == Show::Wheel && M::shows(s.wheel, now);
        const F32 wheel = ease("wheel", wheelUp ? 1.f : 0.f);
        if (wheel > .01f) drawWheel(wheel, view);
        const F32 window = ease("window", s.showing == Show::Window ? 1.f : 0.f);
        if (window > .01f) drawWindow(window, now, view);
    }

private:
    LLCoordGL mMouse;

    // A dim veil, and over it the places you go most, four to a row.
    void drawMenu(F32 open, F64 now, const LLRect& view, bool mouseMoved)
    {
        const AeloRPDraw::Colors c = AeloRPDraw::colors();
        const bool live = s.showing == Show::Menu;
        gl_rect_2d(getLocalRect(), LLColor4(0.f, 0.f, 0.f, .46f * open), true);
        if (live) spot(getLocalRect(), "veil");

        constexpr S32 kEdge = 24, kGap = 12, kHead = 76, kFoot = 56;
        const S32 rows = (M::kMenuItems + M::kColumns - 1) / M::kColumns;
        const S32 tileW = llclamp((view.getWidth() - 64 - 2 * kEdge - (M::kColumns - 1) * kGap) / M::kColumns, 112, 172);
        const S32 tileH = llclamp((view.getHeight() - 64 - kHead - kFoot - (rows - 1) * kGap) / rows, 74, 118);
        const S32 wide = 2 * kEdge + M::kColumns * tileW + (M::kColumns - 1) * kGap;
        const S32 tall = kHead + rows * tileH + (rows - 1) * kGap + kFoot;
        const S32 left = view.getCenterX() - wide / 2;
        const S32 top = view.getCenterY() + tall / 2 - ll_round((1.f - open) * 16.f);
        const LLRect panel(left, top, left + wide, top - tall);
        AeloRPDraw::card(panel, false, 24.f, open);
        if (live) cover(panel);

        // Who and where you are.
        std::string who;
        LLAvatarName name;
        if (LLAvatarNameCache::get(gAgent.getID(), &name)) who = name.getDisplayName();
        const LLViewerRegion* region = gAgent.getRegion();
        AeloRPDraw::text(who.empty() ? std::string("Menu") : who, left + kEdge, top - 30, c.text % open, true, wide - 2 * kEdge, 0, false);
        if (region) AeloRPDraw::text(region->getName(), left + kEdge, top - 51, c.muted % open, false, wide - 2 * kEdge, 0, true);

        // The tiles. The mouse chooses too, once it moves.
        const int hovered = tileOf(over());
        if (live && mouseMoved && hovered >= 0) s.chosen = hovered;
        for (int i = 0; i < M::kMenuItems; ++i)
        {
            const int col = i % M::kColumns, row = i / M::kColumns, item = M::kMenu[i];
            const F32 come = AeloMotion::reduced() ? 1.f : M::arriving(now - s.opened, i);
            const S32 x = left + kEdge + col * (tileW + kGap);
            const S32 y = top - kHead - row * (tileH + kGap) - ll_round((1.f - come) * 12.f);
            const LLRect box(x, y, x + tileW, y - tileH);
            const bool chosen = i == s.chosen;
            const F32 alpha = open * come;
            const F32 hot = ease("tile" + std::to_string(i), chosen ? 1.f : 0.f);
            if (chosen)
            {
                // A glow behind the chosen tile that travels from the last one.
                LLRect glow = glide("chosen", box);
                glow.stretch(3);
                AeloRPDraw::rounded(glow, 19.f, c.accent % (.95f * open), c.accent % (.7f * open));
            }
            LLRect lifted = box;
            lifted.stretch(ll_round(hot * 2.f));
            AeloRPDraw::card(lifted, chosen, 16.f, alpha);
            itemIcon(item, LLRect(x + 14, y - 14, x + 42, y - 42), (chosen ? c.accent : c.text) % alpha, 1.9f);
            AeloRPDraw::text(M::kItemInfo[item].title, x + 14, box.mBottom + 36, c.text % alpha, true, tileW - 28, 0, false);
            AeloRPDraw::text(M::kItemInfo[item].says, x + 14, box.mBottom + 17, c.muted % alpha, false, tileW - 28, 0, true);
            if (live) spot(box, "tile:" + std::to_string(i), M::kItemInfo[item].says);
        }

        // What the buttons do here.
        const S32 y = panel.mBottom + kFoot / 2;
        S32 x = left + kEdge;
        x = padHint(x, y, AeloPadGame::GlyphSouth, "Open", open);
        x = padHint(x, y, AeloPadGame::GlyphEast, "Close", open);
        if (!openWindows().empty())
        {
            const S32 from = x;
            x = padHint(x, y, AeloPadGame::GlyphWest, "Your windows", open);
            if (live) spot(LLRect(from, y + 14, x - 12, y - 14), "windows");
        }
    }

    // Eight around the middle; the one the stick points at is lit.
    void drawWheel(F32 open, const LLRect& view)
    {
        const AeloRPDraw::Colors c = AeloRPDraw::colors();
        const S32 cx = view.getCenterX(), cy = view.getCenterY();
        const F32 ring = 150.f * (.82f + .18f * open);
        const S32 shade = ll_round(ring + 70.f);
        const LLColor4 dark(0.f, 0.f, 0.f, .32f * open);
        AeloRPDraw::rounded(LLRect(cx - shade, cy + shade, cx + shade, cy - shade), F32(shade), dark, dark);

        // The middle: which wheel, and what you point at.
        constexpr S32 kCore = 64;
        AeloRPDraw::card(LLRect(cx - kCore, cy + kCore, cx + kCore, cy - kCore), false, F32(kCore), open);
        const int chosen = s.wheel.chosen;
        const std::string label = sliceLabel(chosen);
        const char* title = s.kind == QuickWheel ? "Quick" : (s.page == 0 ? "Emotes" : "Gestures");
        AeloRPDraw::text(title, cx, cy + 24, c.muted % open, true, 2 * kCore - 20, 1, true);
        AeloRPDraw::text(label.empty() ? std::string("Point, let go") : RPCreatorDraw::fitted(label, 2 * kCore - 22, true), cx, cy + 2,
            c.text % open, true, 2 * kCore - 18, 1, label.empty());
        const int pages = s.kind == EmoteWheel ? M::pages(int(s.gestures.size())) : 1;
        if (pages > 1)
        {
            const std::string more = std::to_string(s.page + 1) + " of " + std::to_string(pages);
            const S32 key = AeloPadKit::keyWidth(AeloPadGame::GlyphRightBumper, 18);
            const S32 words = AeloRPDraw::textWidth(more, false, true);
            const S32 from = cx - (key + 6 + words) / 2;
            AeloPadKit::drawKey(AeloPadGame::GlyphRightBumper, from + key / 2, cy - 26, 18, open);
            AeloRPDraw::text(more, from + key + 6, cy - 26, c.muted % open, false, words + 4, 0, true);
        }
        // Where the stick leans, as a dot in the middle.
        const F32 lean = std::sqrt(s.aimX * s.aimX + s.aimY * s.aimY);
        if (lean > .2f)
        {
            const F32 k = F32(kCore - 12) / std::max(1.f, lean);
            const S32 dx = cx + ll_round(s.aimX * k), dy = cy + ll_round(s.aimY * k);
            AeloRPDraw::rounded(LLRect(dx - 5, dy + 5, dx + 5, dy - 5), 5.f, c.accent % open, c.accent % open);
        }
        // A spoke out to the chosen one.
        if (!label.empty())
        {
            const F32 sx = M::sliceX(chosen), sy = M::sliceY(chosen);
            RPCreatorDraw::line(F32(cx) + sx * F32(kCore + 6), F32(cy) + sy * F32(kCore + 6), F32(cx) + sx * (ring - 34.f),
                F32(cy) + sy * (ring - 34.f), 3.f, c.accent % (.8f * open));
        }
        for (int i = 0; i < M::kSlices; ++i)
        {
            const S32 px = cx + ll_round(M::sliceX(i) * ring), py = cy + ll_round(M::sliceY(i) * ring);
            const std::string name = sliceLabel(i);
            if (name.empty())
            {
                // Nothing here on this page: a quiet dot keeps the ring whole.
                AeloRPDraw::rounded(LLRect(px - 4, py + 4, px + 4, py - 4), 4.f, c.muted % (.5f * open), c.muted % (.5f * open));
                continue;
            }
            const bool on = i == chosen;
            const F32 hot = ease("slice" + std::to_string(i), on ? 1.f : 0.f);
            const bool quick = s.kind == QuickWheel;
            const std::string shown = RPCreatorDraw::fitted(name, 118, true);
            const S32 words = AeloRPDraw::textWidth(shown, true, true);
            const S32 w = llclamp(words + (quick ? 26 : 0) + 28, 72, 164) + ll_round(hot * 8.f);
            const S32 h = 38 + ll_round(hot * 4.f);
            const LLRect pill(px - w / 2, py + h / 2, px - w / 2 + w, py + h / 2 - h);
            if (on)
            {
                LLRect glow = pill;
                glow.stretch(3);
                AeloRPDraw::rounded(glow, F32(h) / 2.f + 3.f, c.accent % (.95f * open), c.accent % (.7f * open));
            }
            AeloRPDraw::card(pill, on, F32(h) / 2.f, open);
            if (quick)
            {
                const S32 ix = pill.mLeft + 13, iy = pill.getCenterY();
                itemIcon(M::kQuick[i], LLRect(ix, iy + 10, ix + 20, iy - 10), (on ? c.accent : c.text) % open, 1.8f);
                AeloRPDraw::text(shown, ix + 26, iy, c.text % open, true, pill.mRight - 10 - (ix + 26), 0, true);
            }
            else
            {
                AeloRPDraw::text(shown, pill.getCenterX(), pill.getCenterY(), c.text % open, true, w - 18, 1, true);
            }
        }
    }

    // In a window: what has focus is framed, the pointer ringed, and a bar
    // along the bottom says what the buttons do.
    void drawWindow(F32 open, F64 now, const LLRect& view)
    {
        const AeloRPDraw::Colors c = AeloRPDraw::colors();
        LLFloater* floater = s.window.get();
        if (floater && now - s.lookedAt > 1.)
        {
            s.lookedAt = now;
            s.title = floater->getTitle();
            if (s.title.empty()) s.title = floater->getShortTitle();
            s.search = findSearch(floater) != nullptr;
        }
        const bool live = s.showing == Show::Window && floater;
        LLView* focus = focusView();
        if (live && focus != floater && inside(focus, floater))
        {
            focusOutline(glide("focus", focus->calcScreenRect()), c.accent % (.9f * open));
        }
        if (live && s.pointing)
        {
            const F32 lit = ease("ring", now - s.pointerMoved < 1.2 ? 1.f : .35f) * open;
            const LLCoordGL at = gViewerWindow->getCurrentMouse();
            RPCreatorDraw::arc(F32(at.mX), F32(at.mY), 13.f, 1.f, 2.f, c.accent % (.9f * lit));
        }

        M::Hint hints[M::kMostHints];
        const int count = M::bar(s.pointing, s.search, hints);
        const std::string title = RPCreatorDraw::fitted(s.title.empty() ? std::string("Window") : s.title, 220, true);
        const S32 titleW = AeloRPDraw::textWidth(title, true, true);
        S32 wide = 16 + titleW + 20;
        for (int i = 0; i < count; ++i) wide += hintWidth(hints[i].glyph, hints[i].says);
        wide = std::min(wide, view.getWidth() - 24);
        const S32 bottom = view.mBottom + 14 + ll_round((open - 1.f) * 10.f);
        const LLRect chip(view.getCenterX() - wide / 2, bottom + 42, view.getCenterX() - wide / 2 + wide, bottom);
        AeloRPDraw::card(chip, false, 21.f, open);
        const S32 y = chip.getCenterY();
        AeloRPDraw::text(title, chip.mLeft + 16, y, c.text % open, true, titleW + 4, 0, true);
        S32 x = chip.mLeft + 16 + titleW + 20;
        for (int i = 0; i < count && x < chip.mRight - 24; ++i) x = padHint(x, y, hints[i].glyph, hints[i].says, open);
    }
};

LLView* ensureLayer()
{
    if (LLView* layer = sLayer.get()) return layer;
    if (!gViewerWindow) return nullptr;
    LLView* root = gViewerWindow->getRootView();
    if (!root) return nullptr;
    auto* layer = new MenuLayer;
    layer->setName("aelo_pad_menu");
    layer->setRect(root->getLocalRect());
    layer->setFollowsAll();
    // In front of every window, so the menu and the wheels are never hidden.
    root->addChild(layer);
    sLayer = layer->getHandle();
    return layer;
}
}

bool AeloPadMenu::play(const Pad& pad)
{
    s.swallowed = M::stillHeld(s.swallowed, pad.down);
    In in;
    in.down = pad.down & ~s.swallowed;
    in.fresh = pad.fresh & ~s.swallowed;
    in.lx = AeloPadGame::stick(pad.half, pad.count, AeloPadGame::LeftX);
    in.ly = -AeloPadGame::stick(pad.half, pad.count, AeloPadGame::LeftY);
    in.rx = AeloPadGame::stick(pad.half, pad.count, AeloPadGame::RightX);
    in.ry = -AeloPadGame::stick(pad.half, pad.count, AeloPadGame::RightY);
    in.lt = AeloPadGame::trigger(pad.half, pad.count, AeloPadGame::LeftTrigger);
    in.rt = AeloPadGame::trigger(pad.half, pad.count, AeloPadGame::RightTrigger);
    in.dt = pad.dt;
    in.now = pad.now;

    const Show was = s.showing;
    switch (s.showing)
    {
    case Show::Nothing: idle(in, pad); break;
    case Show::Menu: menuPlay(in); break;
    case Show::Wheel: wheelPlay(in, pad.down); break;
    case Show::Window: windowPlay(in); break;
    }
    if (s.showing != was)
    {
        // What is held as something opens or closes waits until it is let go,
        // all but the bumper that holds a wheel up.
        U32 keep = pad.down;
        if (s.showing == Show::Wheel) keep &= ~s.wheelButton;
        s.swallowed |= keep;
        s.keys = s.pages = M::Repeat();
        s.repeat = M::Repeat();
        s.carryX = s.carryY = 0.f;
    }
    return s.showing != Show::Nothing || s.swallowed != 0u;
}

bool AeloPadMenu::open()
{
    return s.showing != Show::Nothing;
}

void AeloPadMenu::close()
{
    if (s.showing == Show::Nothing && !s.swallowed && !s.aDown && !s.yDown) return;
    releaseMouse();
    s.showing = Show::Nothing;
    s.swallowed = 0u;
    s.wheel = M::Wheel();
    dropLayerKeys();
}

void AeloPadMenu::walked()
{
    stopDance();
}
