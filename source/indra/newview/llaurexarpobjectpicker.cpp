/** Local Roleplay object picker. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llaurexarpobjectpicker.h"

#include "llaeloflycam.h"
#include "llaurexarp.h"
#include "llaurexarpobjects.h"
#include "llaurexathemepalette.h"
#include "llagent.h"
#include "llagentcamera.h"
#include "llavatarname.h"
#include "llavatarnamecache.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llrender2dutils.h"
#include "llviewercontrol.h"
#include "llviewerobject.h"
#include "llviewerobjectlist.h"
#include "llviewerwindow.h"

namespace AurexaRPObjectPicker
{
namespace
{
Options options;
std::function<void(const Hit*)> completion;
Hit target;
LLUUID lastAccount;
LLViewerRegion* lastRegion = nullptr;
std::string problem;
S32 cursorX = 0;
S32 cursorY = 0;
F64 nextPick = 0.;
F64 changedAt = 0.;

bool available()
{
    return AurexaRP::active() && gAgent.getRegion() && !gAgentCamera.cameraMouselook()
        && !AeloFlycam::active();
}

Hit raycast(S32 x, S32 y, MASK mask)
{
    const auto pick = raycastWorld(x, y, mask, options.allowSurface);
    auto object = pick.getObject();
    if (!object) return {};
    const bool child = options.allowChild && (mask & MASK_SHIFT);
    auto* chosen = child ? object.get() : object->getRootEdit();
    if (!chosen) return {};
    return {chosen->getID(), options.allowSurface ? object->getID() : LLUUID::null,
        options.allowSurface ? pick.mObjectFace : -1,
        pick.mPosGlobal, pick.mNormal, child};
}

std::string reason(const Hit& hit)
{
    auto* object = gObjectList.findObject(hit.object);
    if (!object || object->isDead() || object->getRegion() != gAgent.getRegion())
        return "Choose a loaded object.";
    if (object->isAvatar()) return "This is an avatar.";
    if (object->isAttachment()) return "This is an attachment.";
    if (options.allowSurface && hit.face < 0) return "Choose a world surface.";
    if ((hit.point - gAgent.getPositionGlobal()).length() > 32.)
        return "Too far away.";
    return options.validate ? options.validate(*object, hit) : std::string{};
}

void setTarget(const Hit& hit)
{
    if (target.object != hit.object || target.child != hit.child)
        changedAt = LLFrameTimer::getElapsedSeconds();
    target = hit;
    problem = hit.object.notNull() ? reason(hit) : std::string{};
}

void complete(const Hit* hit)
{
    auto callback = std::move(completion);
    completion = {};
    options = {};
    leave();
    if (callback) callback(hit);
}
}

bool begin(Options value, std::function<void(const Hit*)> callback)
{
    if (!available())
    {
        AurexaRP::setStatus("Exit flycam or mouselook before picking a Roleplay object.");
        return false;
    }
    cancel();
    options = std::move(value);
    completion = std::move(callback);
    lastRegion = gAgent.getRegion();
    lastAccount = gAgent.getID();
    return true;
}

LLPickInfo raycastWorld(S32 x, S32 y, MASK mask, bool surface)
{
    // Keep both the input queue and LLViewerWindow's last click pick intact.
    LLPickInfo pick(LLCoordGL(x,y), mask, false, true, false, false, surface, false, nullptr);
    pick.fetchResults();
    return pick;
}

bool active()
{
    if (completion && (!available() || lastRegion != gAgent.getRegion()
        || lastAccount != gAgent.getID()))
        cancel();
    return bool(completion);
}

void cancel()
{
    if (completion) complete(nullptr);
}

void hover(S32 x, S32 y, MASK mask)
{
    if (!active() || (mask & MASK_ALT))
    {
        leave();
        return;
    }
    cursorX = x;
    cursorY = y;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < nextPick) return;
    nextPick = now + 1. / 30.;
    setTarget(raycast(x, y, mask));
}

void leave()
{
    target = {};
    problem.clear();
    nextPick = 0.;
}

bool click(S32 x, S32 y, MASK mask)
{
    if (!active() || (mask & MASK_ALT)) return false;
    const auto hit = raycast(x, y, mask);
    const auto message = reason(hit);
    if (message.empty()) complete(&hit);
    else AurexaRP::setStatus(message);
    return true;
}

const Hit& highlighted() { return target; }
bool validHighlight() { return problem.empty(); }

F32 highlightAlpha()
{
    if (gSavedSettings.getBOOL("AurexaReducedMotion")) return 1.f;
    const F64 age = LLFrameTimer::getElapsedSeconds() - changedAt;
    return F32(std::clamp(age * 12., 0., 1.) * (.88 + .12 * std::cos(age * 5.)));
}

void draw(S32 width, S32 height)
{
    if (!active() || width < 100 || height < 120) return;
    const auto& theme = AurexaThemePalette::current();
    const auto* font = LLFontGL::getFontSansSerif();
    const auto line = [font](const std::string& value, S32 x, S32 y, const LLColor4& color, S32 maxWidth)
    {
        font->renderUTF8(value, 0, F32(x), F32(y), color, LLFontGL::LEFT, LLFontGL::BASELINE,
            LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
    };
    if (!options.quiet)
    {
        const S32 bannerWidth = llmin(width - 24, 475);
        const S32 left = (width - bannerWidth) / 2;
        const S32 top = height - 82;
        gl_rect_2d(left, top, left + bannerWidth, top - 48, theme.surface);
        gl_rect_2d(left, top, left + bannerWidth, top - 48, theme.frame, false);
        line(options.prompt + (target.child ? "  ·  Single prim" : options.allowChild ? "  ·  Linkset" : ""),
            left + 10, top - 17, theme.accent, bannerWidth - 20);
        line("Hover and click to select · Esc or right-click to cancel", left + 10, top - 35,
            theme.text, bannerWidth - 20);
    }

    auto* object = gObjectList.findObject(target.object);
    if (!object || object->isDead()) return;
    const S32 tipWidth = llmin(width - 16, 240);
    const S32 tipX = llclamp(cursorX + 15, 8, width - tipWidth - 8);
    const S32 tipY = llclamp(cursorY - 12, 74, height - 12);
    const auto color = problem.empty() ? theme.accent : LLColor4(1.f, .35f, .40f, 1.f);
    const auto owner = AurexaRPObjects::owner(object);
    LLAvatarName avatar;
    const auto name = owner.notNull() && LLAvatarNameCache::get(owner, &avatar)
        ? avatar.getDisplayName() : std::string("Owner unavailable");
    gl_rect_2d(tipX, tipY, tipX + tipWidth, tipY - 63, theme.surface);
    gl_rect_2d(tipX, tipY, tipX + tipWidth, tipY - 63, color, false);
    const auto objectName = AurexaRPObjects::name(object);
    line(objectName.empty() ? "World object" : objectName, tipX + 9, tipY - 16, theme.text, tipWidth - 18);
    line(name + llformat("  ·  %.1f m", (target.point - gAgent.getPositionGlobal()).length()),
        tipX + 9, tipY - 34, theme.muted, tipWidth - 18);
    line(problem.empty() ? "Click to select" : problem, tipX + 9, tipY - 52, theme.text, tipWidth - 18);
}
}
