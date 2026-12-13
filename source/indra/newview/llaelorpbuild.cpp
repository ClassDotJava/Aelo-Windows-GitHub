/** Roleplay build mode: draw zones from above with the roof off. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelorpbuild.h"
#include "llaurexarp.h"
#include "llaurexarpobjects.h"
#include "llfloateraurexarp.h" // AeloRPDraw
#include "llaurexaprofiledraw.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llbbox.h"
#include "llbutton.h"
#include "llfloaterreg.h"
#include "llframetimer.h"
#include "llrender2dutils.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerregion.h"
#include "pipeline.h"
#include "llviewercamera.h"
#include "llviewerwindow.h"
#include <cmath>
#include <vector>

namespace
{
bool sActive = false;
S32 sFloor = 1;
F32 sBaseZ = 0.f, sYaw = 0.f, sZoom = 18.f;
AeloRPBuild::Tool sTool = AeloRPBuild::Tool::Rectangle;
S32 sRoom = 1;
bool sSnap = true, sCameraDirty = true;
LLAgentCamera::PhotoView sView;
LLUUID sRegion;
LLVector3d sFocus;
S32 sHidden = 0;
F64 sNextCount = 0.;
// Windows put away while drawing from above, shown again on Done.
std::vector<LLHandle<LLFloater>> sTucked;
constexpr F32 floorHeight = 3.f, ceilingClearance = 2.2f, cutawayReach = 48.f;

// The lowest point of an object, from its bounding box corners.
F32 lowestZ(LLViewerObject* object)
{
    const LLBBox box = object->getBoundingBoxAgent();
    const auto lo = box.getMinLocal(), hi = box.getMaxLocal();
    F32 low = F32_MAX;
    for (int corner = 0; corner < 8; ++corner)
    {
        const LLVector3 local(corner & 1 ? hi.mV[VX] : lo.mV[VX], corner & 2 ? hi.mV[VY] : lo.mV[VY],
            corner & 4 ? hi.mV[VZ] : lo.mV[VZ]);
        low = llmin(low, box.localToAgent(local).mV[VZ]);
    }
    return low;
}

// The real floor under you: the first surface below your knees. Your feet
// alone can be off (sitting, standing on a rug, a pose), and a wrong guess puts
// the drawing plane up near the ceiling.
F32 floorUnder(const LLVector3d& at, F32 guess)
{
    auto* region = gAgent.getRegion();
    if (!region) return guess;
    LLVector3 top = gAgent.getPosAgentFromGlobal(at);
    top.mV[VZ] = gAgent.getPosAgentFromGlobal(region->getPosGlobalFromRegion(LLVector3(0.f, 0.f, guess + .6f))).mV[VZ];
    for (int tries = 0; tries < 4; ++tries)
    {
        LLVector4a start, end, hit;
        start.load3(top.mV);
        end.load3((top - LLVector3(0.f, 0.f, 4.f)).mV);
        auto* object = gPipeline.lineSegmentIntersectInWorld(start, end, false, false, true, false, nullptr, nullptr, nullptr, &hit);
        if (!object) break;
        LLVector3 point(hit.getF32ptr());
        if (object->isAvatar() || object->isAttachment())
        {
            top = point - LLVector3(0.f, 0.f, .05f); // look past people and what they wear
            continue;
        }
        return region->getPosRegionFromAgent(point).mV[VZ];
    }
    // Nothing built below: the ground.
    const F32 land = region->getLandHeightRegion(region->getPosRegionFromGlobal(at));
    return std::abs(land - guess) < 2.f ? land : guess;
}

// Panning: right or middle drag slides the view across the plan.
bool sPanning = false;
S32 sPanX = 0, sPanY = 0;

void restartDrawing()
{
    // A new shape for the chosen room; the previous one, if any, was saved.
    AurexaRPZones::cancelDraft();
    if (sTool == AeloRPBuild::Tool::Rectangle || sTool == AeloRPBuild::Tool::FreeShape)
    {
        const auto& room = AeloRPBuild::rooms[size_t(llclamp(sRoom, 0, AeloRPBuild::roomCount - 1))];
        AurexaRPZones::begin(room.type, room.title, sTool == AeloRPBuild::Tool::FreeShape);
    }
}
}

namespace AeloRPBuild
{
bool active() { return sActive; }
F32 floorBelow(const LLVector3d& at, F32 guess) { return floorUnder(at, guess); }

void begin()
{
    if (sActive || !AurexaRP::active() || !gAgent.getRegion() || gAgentCamera.cameraMouselook()) return;
    sActive = true;
    sRegion = gAgent.getRegion()->getRegionID();
    sView = gAgentCamera.capturePhotoView();
    sFloor = 1;
    // The first floor is the surface under your feet.
    sBaseZ = floorUnder(gAgent.getPositionGlobal(),
        gAgent.getRegion()->getPosRegionFromGlobal(gAgent.getPositionGlobal()).mV[VZ] - .9f);
    sPanning = false;
    sFocus = gAgent.getPositionGlobal();
    sYaw = 0.f;
    sZoom = 18.f;
    sCameraDirty = true;
    sNextCount = 0.;
    AurexaRPZones::setDrawPlane(true, floorZ(), sSnap ? .5f : .1f);
    restartDrawing();
    // The Roleplay windows would sit over the plan: tuck them away until Done.
    sTucked.clear();
    for (const auto* name : {"aelo_rp_dashboard", "aurexa_roleplay", "aelo_rp_label", "aelo_rp_label_home"})
        if (auto* window = LLFloaterReg::findInstance(name); window && window->getVisible() && !window->isMinimized())
        {
            sTucked.push_back(window->getHandle());
            window->setVisible(false);
        }
    LLFloaterReg::showInstance("aelo_rp_build");
}

void end()
{
    if (!sActive) return;
    sActive = false;
    AurexaRPZones::cancelDraft();
    AurexaRPZones::setDrawPlane(false, 0.f, .5f);
    if (gAgent.getRegion() && gAgent.getRegion()->getRegionID() == sRegion && !gAgentCamera.cameraMouselook())
        gAgentCamera.restorePhotoView(sView);
    if (auto* window = LLFloaterReg::findInstance("aelo_rp_build"); window && window->getVisible()) window->closeFloater();
    sHidden = 0;
    for (const auto& handle : sTucked)
        if (auto* window = handle.get()) window->setVisibleAndFrontmost(false);
    sTucked.clear();
}

F32 floorZ() { return sBaseZ + F32(sFloor - 1) * floorHeight; }
S32 floor() { return sFloor; }

void setFloor(S32 value)
{
    sFloor = llclamp(value, -2, 8);
    sCameraDirty = true;
    AurexaRPZones::setDrawPlane(true, floorZ(), sSnap ? .5f : .1f);
    sNextCount = 0.;
    restartDrawing();
}

Tool tool() { return sTool; }
void setTool(Tool value)
{
    sTool = value;
    restartDrawing();
}
S32 room() { return sRoom; }
void setRoom(S32 value)
{
    sRoom = llclamp(value, 0, roomCount - 1);
    if (sTool == Tool::Move || sTool == Tool::Resize) sTool = Tool::Rectangle;
    restartDrawing();
}
void turn(F32 degrees)
{
    sYaw = std::fmod(sYaw + degrees * DEG_TO_RAD + F_TWO_PI, F_TWO_PI);
    sCameraDirty = true;
}
void zoom(F32 factor)
{
    sZoom = llclamp(sZoom * factor, 6.f, 60.f);
    sCameraDirty = true;
}
bool snapping() { return sSnap; }
void setSnapping(bool on)
{
    sSnap = on;
    AurexaRPZones::setDrawPlane(true, floorZ(), sSnap ? .5f : .1f);
}
S32 hiddenCount() { return sHidden; }

bool beginPan(S32 x, S32 y)
{
    if (!sActive) return false;
    sPanning = true;
    sPanX = x;
    sPanY = y;
    return true;
}

bool endPan()
{
    if (!sPanning) return false;
    sPanning = false;
    return true;
}

F64 cutGlobalZ()
{
    if (!gAgent.getRegion()) return 0.;
    return gAgent.getRegion()->getPosGlobalFromRegion(LLVector3(0.f, 0.f, floorZ() + ceilingClearance)).mdV[VZ];
}

bool roofHidden(LLViewerObject* object)
{
    if (!sActive || !object || object->isAvatar() || object->isAttachment() || !gAgent.getRegion() ||
        object->getRegion() != gAgent.getRegion()) return false;
    const auto focus = gAgent.getPosAgentFromGlobal(sFocus);
    const auto at = object->getPositionAgent();
    const F32 dx = at.mV[VX] - focus.mV[VX], dy = at.mV[VY] - focus.mV[VY];
    if (dx * dx + dy * dy > cutawayReach * cutawayReach) return false;
    // Anything wholly above head height on this floor is roof or upstairs.
    const F32 cut = gAgent.getRegion()->getPosAgentFromRegion(LLVector3(0.f, 0.f, floorZ() + ceilingClearance)).mV[VZ];
    return lowestZ(object) > cut;
}

void update()
{
    if (!sActive) return;
    if (!AurexaRP::active() || !gAgent.getRegion() || gAgent.getRegion()->getRegionID() != sRegion ||
        gAgentCamera.cameraMouselook())
    {
        end();
        return;
    }
    if (sPanning)
    {
        if (!gViewerWindow || (!gViewerWindow->getRightMouseDown() && !gViewerWindow->getMiddleMouseDown())) sPanning = false;
        else
        {
            const auto mouse = gViewerWindow->getCurrentMouse();
            const S32 dx = mouse.mX - sPanX, dy = mouse.mY - sPanY;
            if (dx || dy)
            {
                sPanX = mouse.mX;
                sPanY = mouse.mY;
                // Metres per pixel at the drawing plane, so the plan follows the pointer.
                const F32 fov = LLViewerCamera::getInstance()->getView();
                const F32 metres = 2.f * sZoom * std::tan(fov * .5f) / F32(llmax(1, gViewerWindow->getWorldViewHeightScaled()));
                const F64 rx = std::cos(sYaw), ry = -std::sin(sYaw), fx = std::sin(sYaw), fy = std::cos(sYaw);
                sFocus.mdV[VX] -= (rx * dx + fx * dy) * metres;
                sFocus.mdV[VY] -= (ry * dx + fy * dy) * metres;
                sCameraDirty = true;
            }
        }
    }
    if (sCameraDirty)
    {
        sCameraDirty = false;
        LLVector3d focus = sFocus;
        focus.mdV[VZ] = gAgent.getRegion()->getPosGlobalFromRegion(LLVector3(0.f, 0.f, floorZ())).mdV[VZ];
        // A small offset sets which way is up on screen; it turns with the view.
        const LLVector3d camera = focus + LLVector3d(-std::sin(sYaw) * .6, -std::cos(sYaw) * .6, sZoom);
        gAgentCamera.setFocusOnAvatar(false, false, false);
        gAgentCamera.setCameraPosAndFocusGlobal(camera, focus, LLUUID::null);
    }
    // Keep drawing: after a room is saved the next one is ready.
    if ((sTool == Tool::Rectangle || sTool == Tool::FreeShape) && !AurexaRPZones::drawing()) restartDrawing();
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now >= sNextCount)
    {
        // How many things the roof cut hides, for the chip in the toolbar.
        sNextCount = now + 1.;
        S32 hidden = 0;
        const S32 count = gObjectList.getNumObjects();
        for (S32 i = 0; i < count; ++i)
            if (auto* object = gObjectList.getObject(i); object && !object->isDead() && object->isRoot() && roofHidden(object))
                ++hidden;
        sHidden = hidden;
    }
}
}

// ---------------------------------------------------------------- the screen
namespace
{
const char* const toolNames[] = {"t_rect", "t_free", "t_move", "t_resize"};
const char* const toolIcons[] = {"4,6 20,6 20,18 4,18 4,6", "5,18 8,7 14,11 19,6 18,18 5,18",
    "12,3 12,21|3,12 21,12|12,3 9,6|12,3 15,6|12,21 9,18|12,21 15,18|3,12 6,9|3,12 6,15|21,12 18,9|21,12 18,15",
    "4,20 4,14|4,20 10,20|20,4 14,4|20,4 20,10|4,20 20,4"};
const char* const toolTips[] = {"Rectangle: drag to draw a room", "Free shape: click each corner, then Finish shape",
    "Move: drag a room to move it", "Resize: drag a room's corner"};
}

bool LLFloaterAeloRPBuild::postBuild()
{
    setBackgroundVisible(false);
    // A full-screen overlay: without this, its drag handle takes every drag in
    // empty space and moves the overlay instead of drawing a room.
    setCanDrag(false);
    for (auto* child : *getChildList())
        if (auto* button = dynamic_cast<LLButton*>(child)) button->setLabel(LLStringUtil::null);
    for (S32 i = 0; i < 4; ++i)
    {
        getChild<LLButton>(toolNames[i])->setClickedCallback([i](LLUICtrl*, const LLSD&) { AeloRPBuild::setTool(AeloRPBuild::Tool(i)); });
    }
    getChild<LLButton>("t_snap")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::setSnapping(!AeloRPBuild::snapping()); });
    for (S32 i = 0; i < AeloRPBuild::roomCount; ++i)
        getChild<LLButton>("r_" + std::to_string(i))->setClickedCallback([i](LLUICtrl*, const LLSD&) { AeloRPBuild::setRoom(i); });
    getChild<LLButton>("b_floor_down")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::setFloor(AeloRPBuild::floor() - 1); });
    getChild<LLButton>("b_floor_up")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::setFloor(AeloRPBuild::floor() + 1); });
    getChild<LLButton>("b_undo")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRPZones::undo(false); });
    getChild<LLButton>("b_finish")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaRPZones::finish(); });
    getChild<LLButton>("b_done")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::end(); });
    getChild<LLButton>("cam_left")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::turn(-45.f); });
    getChild<LLButton>("cam_right")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::turn(45.f); });
    getChild<LLButton>("cam_out")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::zoom(1.25f); });
    getChild<LLButton>("cam_in")->setClickedCallback([](LLUICtrl*, const LLSD&) { AeloRPBuild::zoom(.8f); });
    return true;
}

void LLFloaterAeloRPBuild::onClose(bool app_quitting)
{
    if (!app_quitting) AeloRPBuild::end();
    LLFloater::onClose(app_quitting);
}

void LLFloaterAeloRPBuild::draw()
{
    if (!AeloRPBuild::active()) return;
    if (gFloaterView)
    {
        const auto view = gFloaterView->getLocalRect();
        if (getRect() != view) setShape(view);
    }
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    const auto place = [this](const std::string& name, const LLRect& rect)
    {
        auto* view = getChildView(name);
        if (view->getRect() != rect) view->setShape(rect);
    };

    // Top bar
    const LLRect bar(12, H - 12, W - 12, H - 68);
    S32 right = bar.mRight - 12;
    const auto barButton = [&](const char* name, S32 width)
    {
        place(name, LLRect(right - width, bar.getCenterY() + 16, right, bar.getCenterY() - 16));
        right -= width + 8;
    };
    barButton("b_done", 80);
    barButton("b_undo", 70);
    const bool shape = AeloRPBuild::tool() == AeloRPBuild::Tool::FreeShape && AurexaRPZones::draftPoints() >= 3;
    getChildView("b_finish")->setVisible(shape);
    if (shape) barButton("b_finish", 110);
    barButton("b_floor_up", 34);
    const S32 floorLabelRight = right;
    right -= 86;
    barButton("b_floor_down", 34);
    const S32 chipRight = right - 8;
    // Tools on the left
    const LLRect tools(12, H - 84, 64, H - 84 - 5 * 44 - 18);
    for (S32 i = 0; i < 4; ++i) place(toolNames[i], LLRect(18, tools.mTop - 6 - i * 44, 58, tools.mTop - 46 - i * 44));
    place("t_snap", LLRect(18, tools.mTop - 6 - 4 * 44 - 12, 58, tools.mTop - 46 - 4 * 44 - 12));
    // Room palette on the right
    const LLRect palette(W - 252, H - 84, W - 12, H - 84 - 36 - AeloRPBuild::roomCount * 44 - 70);
    for (S32 i = 0; i < AeloRPBuild::roomCount; ++i)
        place("r_" + std::to_string(i), LLRect(palette.mLeft + 8, palette.mTop - 34 - i * 44, palette.mRight - 8, palette.mTop - 74 - i * 44));
    // Camera, bottom right
    const LLRect camera(W - 12 - 4 * 44 - 8, 16 + 52, W - 12, 16);
    const char* const cams[] = {"cam_left", "cam_right", "cam_out", "cam_in"};
    for (S32 i = 0; i < 4; ++i)
        place(cams[i], LLRect(camera.mLeft + 6 + i * 44, camera.mTop - 6, camera.mLeft + 46 + i * 44, camera.mTop - 46));

    AeloRPDraw::card(bar, true, 14.f);
    AeloRPDraw::card(tools, false, 14.f);
    AeloRPDraw::card(palette, false, 14.f);
    AeloRPDraw::card(camera, false, 14.f);
    LLFloater::draw();

    // Bar text
    AeloRPDraw::text("Draw zones from above", bar.mLeft + 20, bar.getCenterY() + 9, c.text, true, 360, 0, false);
    const char* hint = AeloRPBuild::tool() == AeloRPBuild::Tool::FreeShape ? "Click each corner, then Finish shape. Right-drag turns the camera." :
        AeloRPBuild::tool() == AeloRPBuild::Tool::Move ? "Drag a room to move it." :
        AeloRPBuild::tool() == AeloRPBuild::Tool::Resize ? "Drag a room's corner to resize it." :
        "Drag across the floor to draw a room. It saves when you let go.";
    AeloRPDraw::text(hint, bar.mLeft + 20, bar.getCenterY() - 10, c.muted, false, chipRight - bar.mLeft - 380);
    {
        const std::string chip = "Roof off \xC2\xB7 hiding " + std::to_string(AeloRPBuild::hiddenCount()) + " things above your floor";
        const S32 w = AeloRPDraw::textWidth(chip, false) + 24;
        const LLRect box(chipRight - w, bar.getCenterY() + 13, chipRight, bar.getCenterY() - 13);
        AurexaProfileDraw::rounded(box, 9.f, c.text % .08f, c.text % .08f);
        AeloRPDraw::text(chip, box.getCenterX(), box.getCenterY(), c.text, false, w, 1);
    }
    AeloRPDraw::text("Floor " + std::to_string(AeloRPBuild::floor()), floorLabelRight - 43, bar.getCenterY(), c.text, true, 80, 1);
    AeloRPDraw::outlined(this, getChild<LLButton>("b_floor_down"), "\xE2\x88\x92");
    AeloRPDraw::outlined(this, getChild<LLButton>("b_floor_up"), "+");
    AeloRPDraw::outlined(this, getChild<LLButton>("b_undo"), "Undo");
    if (shape) AeloRPDraw::outlined(this, getChild<LLButton>("b_finish"), "Finish shape");
    AeloRPDraw::primary(this, getChild<LLButton>("b_done"), "Done");

    // Tools
    for (S32 i = 0; i < 4; ++i)
    {
        auto* button = getChild<LLButton>(toolNames[i]);
        const bool on = S32(AeloRPBuild::tool()) == i;
        AeloRPDraw::wash(this, button, on, 9.f);
        const auto& box = button->getRect();
        AeloRPDraw::icon(std::string("path:") + toolIcons[i], LLRect(box.getCenterX() - 10, box.getCenterY() + 10, box.getCenterX() + 10, box.getCenterY() - 10), c.text);
    }
    {
        auto* snap = getChild<LLButton>("t_snap");
        AeloRPDraw::wash(this, snap, AeloRPBuild::snapping(), 9.f);
        const auto& box = snap->getRect();
        AeloRPDraw::icon("path:4,4 20,4 20,20 4,20 4,4|4,10 20,10|4,16 20,16|10,4 10,20|16,4 16,20",
            LLRect(box.getCenterX() - 10, box.getCenterY() + 10, box.getCenterX() + 10, box.getCenterY() - 10), c.text);
    }

    // Rooms
    AeloRPDraw::text("NEXT ROOM IS A", palette.mLeft + 16, palette.mTop - 18, c.muted, true, 200);
    for (S32 i = 0; i < AeloRPBuild::roomCount; ++i)
    {
        auto* button = getChild<LLButton>("r_" + std::to_string(i));
        const bool on = i == AeloRPBuild::room() && (AeloRPBuild::tool() == AeloRPBuild::Tool::Rectangle || AeloRPBuild::tool() == AeloRPBuild::Tool::FreeShape);
        AeloRPDraw::wash(this, button, on, 9.f);
        const auto& box = button->getRect();
        const auto rgb = std::stoul(AeloRPBuild::rooms[i].color, nullptr, 16);
        const LLColor4 swatch(F32(rgb >> 16) / 255.f, F32((rgb >> 8) & 255) / 255.f, F32(rgb & 255) / 255.f, 1.f);
        AurexaProfileDraw::rounded(LLRect(box.mLeft + 10, box.getCenterY() + 7, box.mLeft + 24, box.getCenterY() - 7), 4.f, swatch, swatch);
        AeloRPDraw::text(AeloRPBuild::rooms[i].title, box.mLeft + 34, box.getCenterY(), c.text, on, box.getWidth() - 40, 0, false);
    }
    const auto& room = AeloRPBuild::rooms[size_t(AeloRPBuild::room())];
    gl_rect_2d(palette.mLeft + 12, palette.mBottom + 62, palette.mRight - 12, palette.mBottom + 61, c.text % .08f);
    AeloRPDraw::text(std::string(room.title) + ": " + room.hint, palette.mLeft + 16, palette.mBottom + 40, c.muted, false, palette.getWidth() - 32);
    AeloRPDraw::text("Change what it gives in the Roleplay window.", palette.mLeft + 16, palette.mBottom + 20, c.muted, false, palette.getWidth() - 32);

    // Camera
    const char* const camIcons[] = {"9,7 4,7 4,2|4,7 6,5 9,4 13,4 17,6 19,10 19,14 17,18 13,20 9,20 6,18",
        "15,7 20,7 20,2|20,7 18,5 15,4 11,4 7,6 5,10 5,14 7,18 11,20 15,20 18,18",
        "c11,11,6.5|8,11 14,11|20,20 15.8,15.8", "c11,11,6.5|8,11 14,11|11,8 11,14|20,20 15.8,15.8"};
    const char* const camTips[] = {"Turn left", "Turn right", "Zoom out", "Zoom in"};
    for (S32 i = 0; i < 4; ++i)
    {
        auto* button = getChild<LLButton>(cams[i]);
        AeloRPDraw::wash(this, button, false, 9.f);
        const auto& box = button->getRect();
        AeloRPDraw::icon(std::string("path:") + camIcons[i], LLRect(box.getCenterX() - 10, box.getCenterY() + 10, box.getCenterX() + 10, box.getCenterY() - 10), c.text);
    }
    // Names stay beside a tool for as long as the pointer is on it.
    const auto label = [&](const LLButton* button, const std::string& text, bool above)
    {
        if (!button->getVisible() || !AeloRPDraw::hovered(this, button)) return;
        const auto& box = button->getRect();
        const S32 w = AeloRPDraw::textWidth(text, false) + 24, h = 28;
        LLRect tip = above ? LLRect(box.getCenterX() - w / 2, box.mTop + 8 + h, box.getCenterX() + w / 2, box.mTop + 8)
                           : LLRect(box.mRight + 8, box.getCenterY() + h / 2, box.mRight + 8 + w, box.getCenterY() - h / 2);
        if (tip.mRight > W - 8) tip.translate(W - 8 - tip.mRight, 0);
        AeloRPDraw::card(tip, false, 8.f);
        AeloRPDraw::text(text, tip.getCenterX(), tip.getCenterY(), c.text, false, w, 1);
    };
    for (S32 i = 0; i < 4; ++i) label(getChild<LLButton>(toolNames[i]), toolTips[i], false);
    label(getChild<LLButton>("t_snap"), AeloRPBuild::snapping() ? "Snapping to 0.5 m Â· click for free placement"
                                                                : "Free placement Â· click to snap to 0.5 m", false);
    for (S32 i = 0; i < 4; ++i) label(getChild<LLButton>(cams[i]), camTips[i], true);
    {
        const std::string note = std::string("1 square = ") + (AeloRPBuild::snapping() ? "0.5 m" : "free") + " · right-drag to move around · your avatar stays where it is";
        const S32 w = AeloRPDraw::textWidth(note, false) + 28;
        const LLRect box(12, 16 + 40, 12 + w, 16);
        AeloRPDraw::card(box, false, 12.f);
        AeloRPDraw::text(note, box.mLeft + 14, box.getCenterY(), c.muted, false, w);
    }
}
