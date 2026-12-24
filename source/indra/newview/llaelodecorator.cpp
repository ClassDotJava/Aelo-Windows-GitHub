/** Decorator Mode: furniture projects, top view and the decoration grid in one panel. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaelodecorator.h"
#include "llaelodecoratorpanel.h"
#include "llaelodecoratorworld.h"
#include "llaurexatools.h"
#include "llagent.h"
#include "lldraghandle.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llselectmgr.h"
#include "llviewercamera.h"
#include "llviewercontrol.h"

namespace
{
// The panel's window: no frame of its own, docked at the right like Creator Mode's.
class Window final : public LLFloater
{
public:
    explicit Window(const LLSD& key) : LLFloater(key) {}
    bool postBuild() override
    {
        setCanDrag(false);
        setCanResize(false);
        setCanMinimize(false);
        if (auto* drag = getDragHandle()) drag->setVisible(false);
        mPanel = new LLAeloDecoratorPanel();
        mPanel->build();
        addChild(mPanel);
        dock();
        return true;
    }
    void onOpen(const LLSD& key) override
    {
        LLFloater::onOpen(key);
        dock();
    }
    void onClose(bool quitting) override
    {
        // Quitting never waits for this: only the small list is written, nothing in the world is touched.
        if (quitting) LLAeloDecoratorWorld::instance().flush();
        else if (mPanel) mPanel->leaving();
        LLFloater::onClose(quitting);
    }
    void draw() override
    {
        dock();
        LLFloater::draw();
    }

private:
    // Against the right edge, clear of the bars above and below.
    void dock()
    {
        if (!gFloaterView || !mPanel) return;
        const LLRect all = gFloaterView->getRect();
        const S32 wide = all.getWidth() < 1100 ? 340 : 376, top = all.getHeight() - 64, high = llclamp(top - 72, 300, 860);
        const LLRect want(all.getWidth() - 16 - wide, top, all.getWidth() - 16, top - high);
        if (getRect() != want) setShape(want);
        if (mPanel->getRect() != getLocalRect()) mPanel->setShape(getLocalRect());
    }
    LLAeloDecoratorPanel* mPanel = nullptr;
};
}

void AeloDecorator::registerUI()
{
    LLFloaterReg::add("aelo_decorator", "floater_aelo_decorator.xml", &LLFloaterReg::build<Window>);
}

LLVector3d AeloDecorator::dropStart(const LLVector3d& camera, const LLVector3d& hit)
{
    if (!LLViewerCamera::instanceExists()) return camera;
    // Nothing is cut away: the camera is where you look from.
    const F32 cut = AurexaTools::cutawayNear(MIN_NEAR_PLANE);
    if (cut <= MIN_NEAR_PLANE + .01f) return camera;
    LLVector3d way = hit - camera;
    const F64 reach = way.normalize();
    const F64 along = way * LLVector3d(LLViewerCamera::getInstance()->getAtAxis());
    if (reach < .01 || along < .2) return camera;
    // The same line, picked up a finger's width past the plane that does the cutting.
    const F64 start = F64(cut) / along + .02;
    return start < reach - .05 ? camera + way * start : camera;
}

LLVector3d AeloDecorator::keepInside(const LLVector3d& desired, const LLVector3d& start, const LLVector3d& pivot)
{
    static LLCachedControl<bool> keep(gSavedSettings, "AeloDecorKeepInside", false);
    LLVector3d lo, hi;
    if (!keep || !AurexaTools::gridActive() || !AurexaTools::gridBox(lo, hi)) return desired;
    // Only what started inside is held in: furniture outside the grid is not pulled into it.
    for (S32 axis = 0; axis < 2; ++axis)
        if (start.mdV[axis] < lo.mdV[axis] || start.mdV[axis] > hi.mdV[axis]) return desired;
    // The whole piece stays in, not just its middle.
    const LLBBox box = LLSelectMgr::instance().getBBoxOfSelection();
    const LLVector3 a = box.getMinLocal(), b = box.getMaxLocal();
    LLVector3d low(F64_MAX, F64_MAX, 0.), high(-F64_MAX, -F64_MAX, 0.);
    for (S32 corner = 0; corner < 8; ++corner)
    {
        const LLVector3d at = gAgent.getPosGlobalFromAgent(box.localToAgent(LLVector3(corner & 1 ? b.mV[VX] : a.mV[VX], corner & 2 ? b.mV[VY] : a.mV[VY], corner & 4 ? b.mV[VZ] : a.mV[VZ])));
        for (S32 axis = 0; axis < 2; ++axis)
        {
            low.mdV[axis] = llmin(low.mdV[axis], at.mdV[axis]);
            high.mdV[axis] = llmax(high.mdV[axis], at.mdV[axis]);
        }
    }
    LLVector3d out = desired;
    for (S32 axis = 0; axis < 2; ++axis)
    {
        // How far the piece reaches to each side of the handle it is moved by.
        const F64 least = lo.mdV[axis] + (pivot.mdV[axis] - low.mdV[axis]), most = hi.mdV[axis] - (high.mdV[axis] - pivot.mdV[axis]);
        out.mdV[axis] = least > most ? (least + most) * .5 : llclamp(desired.mdV[axis], least, most); // too big for the grid: it sits in the middle
    }
    return out;
}
