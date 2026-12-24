/** Aelo Settings: the redesigned preferences window. LGPL-2.1-only. */
#include "llviewerprecompiledheaders.h"
#include "llfloateraelosettings.h"
#include "llkeyboard.h"
#include "llaeloclosekey.h"
#include "llaelomeridianclock.h"
#include "llfloateraelorenderpreview.h"
#include "llaeloupdater.h"
#include "llfloateraurexarp.h" // AeloRPDraw: shared redesign drawing
#include "llaelolook.h"
#include "llaurexacomponents.h"
#include "llaurexaglass.h"
#include "llaurexarlv.h"
#include "llaurexashopaccount.h"
#include "llaurexashopservice.h"
#include "llagent.h"
#include "llbutton.h"
#include "llchatservicehistory.h"
#include "llcolorswatch.h"
#include "llconversationlog.h"
#include "lldirpicker.h"
#include "llfeaturemanager.h"
#include "llfloaterpreference.h"
#include "llfloaterperformance.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llframetimer.h"
#include "llinventorymodel.h"
#include "lllineeditor.h"
#include "lllocalcliprect.h"
#include "llnotifications.h"
#include "llnotificationsutil.h"
#include "llnotificationtemplate.h"
#include "llpanel.h"
#include "llpanelvoicedevicesettings.h"
#include "llpresetsmanager.h"
#include "llrender.h"
#include "lltabcontainer.h"
#include "lluicolortable.h"
#include "lluictrlfactory.h"
#include "llviewercontrol.h"
#include "llviewerinventory.h"
#include "llviewermedia.h"
#include "llviewerwindow.h"
#include "llvoavatar.h"
#include "llwindow.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <set>
#include <tuple>

// The classic window's confirmation callbacks (llfloaterpreference.cpp).
bool callback_clear_cache(const LLSD& notification, const LLSD& response);
bool callback_clear_browser_cache(const LLSD& notification, const LLSD& response);

namespace
{
namespace Draw = AurexaProfileDraw;
namespace MeridianPaint = AeloNativePremium::Meridian;
bool meridianSettings()
{
    return !AurexaGlass::drawPackSurface && AeloNativePremium::isMeridian(AurexaGlass::premiumStyle());
}

F64 secondsNow() { return F64(LLFrameTimer::getElapsedSeconds().value()); }

const LLFontGL* font(const char* size, bool bold)
{
    const LLFontGL* found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, bold ? LLFontGL::BOLD : LLFontGL::NORMAL));
    if (!found) found = LLFontGL::getFont(LLFontDescriptor("SansSerif", size, LLFontGL::NORMAL));
    return found ? found : LLFontGL::getFontSansSerif();
}

void write(const LLFontGL* f, const std::string& value, S32 x, S32 y, const LLColor4& color,
    LLFontGL::HAlign align = LLFontGL::LEFT, S32 maxWidth = S32_MAX)
{
    if (value.empty() || maxWidth <= 0) return;
    f->renderUTF8(value, 0, F32(x), F32(y), color, align, LLFontGL::VCENTER, LLFontGL::NORMAL,
        LLFontGL::NO_SHADOW, S32_MAX, maxWidth, nullptr, true);
}

void ring(const LLRect& box, F32 radius, F32 thickness, const LLColor4& color)
{
    const F32 l = F32(box.mLeft), r = F32(box.mRight), b = F32(box.mBottom), t = F32(box.mTop);
    radius = llclamp(radius, thickness, llmax(thickness, llmin(r - l, t - b) * .5f));
    constexpr S32 steps = 12;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLE_STRIP);
    for (S32 corner = 0; corner <= 4; ++corner)
        for (S32 i = 0; i <= (corner == 4 ? 0 : steps); ++i)
        {
            const S32 c = corner % 4;
            const F32 angle = (F32(c) * 90.f + F32(i) * 90.f / F32(steps)) * DEG_TO_RAD;
            const F32 nx = std::cos(angle), ny = std::sin(angle);
            const F32 cx = c == 0 || c == 3 ? r - radius : l + radius;
            const F32 cy = c < 2 ? t - radius : b + radius;
            gGL.vertex2f(cx + nx * radius, cy + ny * radius);
            gGL.vertex2f(cx + nx * (radius - thickness), cy + ny * (radius - thickness));
        }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

void card(const LLRect& box, const AeloRPDraw::Colors& c, bool hot = false)
{
    AeloRPDraw::rounded(box, 18.f, c.text % (hot ? .07f : .045f), c.text % (hot ? .07f : .045f));
    ring(box, 18.f, 1.f, c.text % .08f);
}

enum class Kind { Toggle, Slider, Choice, Color, Text, Action };

struct Entry
{
    const char* section;
    const char* group;
    const char* label;
    const char* detail;
    const char* setting; // or the action id
    bool account;
    Kind kind;
    F32 low, high;
    std::vector<std::pair<const char*, const char*>> choices;
};

struct Section
{
    const char* id;
    const char* title;
    const char* subtitle;
    const char* icon;
};

const std::vector<Section>& sections()
{
    static const std::vector<Section> all{
        {"general", "General", "Language, names over avatars and how Aelo behaves.", "path:4,6 20,6|4,12 20,12|4,18 14,18"},
        {"graphics", "Graphics", "Pick a look, then fine-tune. Everything previews live in the world.", "path:3,17 8,11 12,15 15,12 21,17|3,5 21,5 21,19 3,19 3,5"},
        {"renderer", "Renderer", "Live world rendering and the experimental Rust preview.", ""},
        {"sound", "Sound & voice", "Volumes, media and how voice works for you.", "path:4,10 4,14 8,14 13,18 13,6 8,10 4,10|16,9 17.5,12 16,15"},
        {"chat", "Chat", "Bubbles, sounds, logs and chat media.", "path:4,5 20,5 20,16 9,16 4,20 4,5"},
        {"move", "Movement & camera", "Walking, flying, clicking and the camera.", "path:12,3 12,21|3,12 21,12|9,6 12,3 15,6|9,18 12,21 15,18"},
        {"notifications", "Notifications", "Alerts, and which pop-ups you see.", "path:6,16 6,11 8,7 12,5 16,7 18,11 18,16 20,18 4,18 6,16|10,20 14,20"},
        {"colors", "Colours", "Chat colours, bubbles and window opacity.", "path:c12,12,8|12,4 12,20|4,12 20,12"},
        {"privacy", "Privacy", "Who can reach you, look-at and browser history.", "path:12,3 20,6 20,12 17,18 12,21 7,18 4,12 4,6 12,3"},
        {"avatar", "Avatar & poses", "Loading, poses and how avatars around you are drawn.", "path:c12,7,3|5,21 7,16 12,14 17,16 19,21"},
        {"inventory", "Inventory", "Double-click actions and upload folders.", "path:4,7 20,7 20,20 4,20 4,7|4,7 6,4 18,4 20,7|9,11 15,11"},
        {"roleplay", "Roleplay", "Your roleplay mode, needs and wardrobe.", "path:12,3 14.5,8.5 20,9 16,13 17,19 12,16 7,19 8,13 4,9 9.5,8.5 12,3"},
        {"region", "People & region", "What you see of the region around you.", "path:c12,10,3|12,21 6,14 6,10 9,5 15,5 18,10 18,14 12,21"},
        {"controls", "Controls", "Key bindings and game controllers.", "path:3,7 21,7 21,17 3,17 3,7|7,11 8,11|11,11 12,11|15,11 16,11|7,14 17,14"},
        {"network", "Network & web", "Bandwidth, ports, the web browser and updates.", "path:c12,12,8|4,12 20,12|12,4 9,8 9,16 12,20|12,4 15,8 15,16 12,20"},
        {"advanced", "Advanced", "Cache, interface size and developer options.", "path:5,12 5.5,12|12,12 12.5,12|19,12 19.5,12"},
        {"shop", "Shop account", "Your Aelo shop connection and uploads.", "path:5,8 19,8 18,20 6,20 5,8|9,8 9,6 12,4 15,6 15,8"},
        {"rlv", "RLV", "Restrained Love support.", "path:7,11 7,7 12,4 17,7 17,11|5,11 19,11 19,20 5,20 5,11"},
    };
    return all;
}

const std::vector<Entry>& entries()
{
    static const std::vector<Entry> all = []
    {
        std::vector<Entry> list{
#if LL_WINDOWS
            // Its help line follows the choice: see screenHelp.
            {"graphics", "Screen", "Viewer window", "F11 or Alt+Enter switches between a window and fullscreen", "AeloWindowMode", false, Kind::Choice, 0, 0, {{"Window", "0"}, {"Windowed fullscreen", "1"}, {"Fullscreen", "2"}}},
#endif
#include "llaelosettingscatalog.inc"
        };
        // Settings and actions the classic window handled in code, and Aelo's own.
        const std::vector<Entry> extra{
            {"graphics", "Avatars", "Friends only", "Only you and your friends are drawn in the world. Everyone else is hidden completely", "RenderAvatarFriendsOnly", false, Kind::Toggle, 0, 1, {}},
            {"renderer", "Experimental preview", "Rust preview", "Render avatars and captured scenes in a separate preview", "AeloRustRendererEnabled", false, Kind::Toggle, 0, 1, {}},
            {"renderer", "Experimental preview", "Rust main view", "Rust draws the world itself; menus and HUDs stay the same", "AeloRustMainView", false, Kind::Toggle, 0, 1, {}},
            {"renderer", "Experimental preview", "Automatic picture size", "Draws a little smaller while the Rust view falls behind", "AeloRustMainViewAutoScale", false, Kind::Toggle, 0, 1, {}},
            {"renderer", "Experimental preview", "Target frame rate", "What automatic picture size aims for", "AeloRustMainViewTargetFps", false, Kind::Slider, 30, 144, {}},
            {"renderer", "Experimental preview", "Show Rust speed", "Rust's own frame rate in the corner of the world", "AeloRustMainViewStats", false, Kind::Toggle, 0, 1, {}},
            {"renderer", "Experimental preview", "Open Rust preview", "", "renderer.preview", false, Kind::Action, 0, 0, {}},
            // Shown only while Rust draws the world (see shownNow).
            {"graphics", "Rust picture", "Depth of field strength", "How soft things nearer and further than the middle of the screen get. Switch it on or off with Depth of Field under Lighting & effects", "AeloRustPreviewFocus", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Bloom", "Bright areas glow softly", "AeloRustPreviewBloom", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Sun rays", "Light through gaps when the sun is in view", "AeloRustPreviewSunRays", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Vignette", "Darker corners", "AeloRustPreviewVignette", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Sharpen", "", "AeloRustPreviewSharpen", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Contact shadows", "Small shadows where feet and objects touch", "AeloRustPreviewContactShadows", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Soft shadows", "", "AeloRustPreviewShadowSoftness", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Rust picture", "Corner shading", "Soft darkening in corners and gaps", "AeloRustPreviewCornerShading", false, Kind::Slider, 0, 1.5f, {}},
            {"graphics", "Rust picture", "Glow", "Glowing surfaces", "AeloRustPreviewGlow", false, Kind::Slider, 0, 2, {}},
            {"graphics", "Rust picture", "Reflections", "Shiny floors, glass and water reflect the room", "AeloRustPreviewReflections", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Rust picture", "Smooth edges", "Blends shifted frames so edges are not jagged", "AeloRustPreviewSmoothEdges", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Rust picture", "Resolution", "Below 1 is faster, above 1 is crisper", "AeloRustPreviewScale", false, Kind::Slider, .5f, 2, {}},
            {"general", "When you log in", "Lobby", "Sign in from a room with a record player, a window and an elevator", "AeloLobbyRoom", false, Kind::Toggle, 0, 1, {}},
            {"general", "When you log in", "Flux login", "Pair animated glass artwork with a compact sign-in panel", "AeloLoginFlux", false, Kind::Toggle, 0, 1, {}},
            {"general", "When you log in", "Quick login", "Keeps the Lobby's sign-in bar and leaves the room off", "AeloLobbyQuick", false, Kind::Toggle, 0, 1, {}},
            {"general", "When you log in", "Account picker", "Use account cards when the Lobby and Flux are off. Turn off for the basic form.", "AeloLoginAccountHome", false, Kind::Toggle, 0, 1, {}},
            {"general", "When you log in", "Loading screen", "Show your destination and connection progress", "AeloLoadingScreen", false, Kind::Toggle, 0, 1, {}},
            {"general", "Teleports", "Portals", "The world draws into a glowing portal, then opens onto where you arrive", "AeloPortals", false, Kind::Toggle, 0, 1, {}},
            {"general", "Teleports", "Quick portals", "A shorter transition, for when you hop around a lot", "AeloPortalQuick", false, Kind::Toggle, 0, 1, {}},
            {"general", "Teleports", "Arrival sound", "A soft sound as the portal opens", "AeloPortalSound", false, Kind::Toggle, 0, 1, {}},
            {"general", "Interface", "Reduce motion", "Calmer windows, menus and weather", "AurexaReducedMotion", false, Kind::Toggle, 0, 1, {}},
            {"general", "Interface", "Left rail", "Back, home, search, people, inventory and map", "RPOrbitShowRail", false, Kind::Toggle, 0, 1, {}},
            {"general", "Interface", "Aelo mouse cursor", "Turn off to use your computer's normal pointer, whatever the theme", "AeloCursorStyle", false, Kind::Toggle, 0, 1, {}},
            {"general", "Interface", "Mouse pointer size", "Makes the pointer bigger or smaller in the viewer", "AeloCursorScale", false, Kind::Slider, .75f, 3, {}},
            {"general", "Names over avatars", "Name tag size", "Makes names over avatars bigger or smaller", "AeloNameTagScale", false, Kind::Slider, .5f, 2, {}},
            {"network", "Updates", "Check for updates now", "Asks the Aelo website which version is newest; nothing about you is sent", "updates.check", false, Kind::Action, 0, 0, {}},
            {"network", "Updates", "Channel", "Stable: tested releases. Preview: new features first.", "AeloUpdateChannel", false, Kind::Choice, 0, 0, {{"Stable", "stable"}, {"Preview", "preview"}}},
            {"network", "Updates", "Check when I log in", "", "AeloUpdateCheck", false, Kind::Toggle, 0, 1, {}},
            {"network", "Updates", "Download updates by themselves", "They install only when you say so", "AeloUpdateAutoDownload", false, Kind::Toggle, 0, 1, {}},
            {"network", "Updates", "Install when I quit", "A checked update installs as you leave", "AeloUpdateInstallOnQuit", false, Kind::Toggle, 0, 1, {}},
            {"general", "HUD", "Layout", "Halo: floating capsules and a grouped dock. Orbit: the long bar and compass.", "AeloHudLayout", false, Kind::Choice, 0, 0, {{"Halo", "Halo"}, {"Orbit", "Orbit"}}},
            {"general", "HUD", "Minimap", "A round radar of people near you in the bottom-right corner", "AeloHaloMinimap", false, Kind::Toggle, 0, 1, {}},
            {"chat", "Chat", "Nearby chat on screen", "New nearby lines float in the bottom-left corner, with a box to type in. Turn off to remove both completely", "AeloHaloNearbyRibbon", false, Kind::Toggle, 0, 1, {}},
            {"chat", "Chat", "Nearby chat lines stay for", "How long a line floats on screen before it fades away. They come back while you type a reply", "AeloNearbyRibbonStay", false, Kind::Choice, 0, 0, {{"10 seconds", "10"}, {"20 seconds", "20"}, {"1 minute", "60"}, {"Always", "0"}}},
            {"move", "Camera", "Hold right click to look around", "Hold the right mouse button and drag to turn the camera. A quick right click still opens the menu", "AeloRightClickLook", false, Kind::Toggle, 0, 1, {}},
            {"general", "HUD", "Calm mode", "Ctrl+Alt+C tucks the HUD away; touch the top or bottom edge to peek", "hud.calm_help", false, Kind::Action, 0, 0, {}},
            {"general", "Signature theme", "Meridian clock", "Match your device or the sun in your region, or hold the dial at a favorite time", "AeloMeridianTime", false, Kind::Choice, 0, 0, {{"Local clock", "0"}, {"Region sun", "1"}, {"Hold time", "2"}}},
            {"general", "Signature theme", "Meridian fixed hour", "Drag to hold this hour, or turn the clock on the dock", "AeloMeridianHour", false, Kind::Slider, 0, 23.99f, {}},
            {"general", "Signature theme", "People in the sky", "Show nearby people as stars on the Meridian map", "AeloMeridianPeople", false, Kind::Toggle, 0, 1, {}},
            {"general", "Signature theme", "Ridge follows the land", "The HUD's hills take the shape of the real land around you", "AeloIsolineLand", false, Kind::Toggle, 0, 1, {}},
            {"general", "Signature theme", "People on the ridge", "Friends and people nearby stand on the line where they really are; click one for a menu", "AeloIsolinePeople", false, Kind::Toggle, 0, 1, {}},
            {"general", "Signature theme", "Light from the sky", "The region's sun and moon rise over the ridge and colour its line", "AeloIsolineSkyLight", false, Kind::Toggle, 0, 1, {}},
            {"general", "Signature theme", "White by day, Dark by night", "Switches the finish at the region's sunrise and sunset", "AeloIsolineDayNight", false, Kind::Toggle, 0, 1, {}},
            {"inventory", "Window", "Newest first", "Inside each folder, what you got last comes first", "AeloInventoryNewest", false, Kind::Toggle, 0, 1, {}},
            {"inventory", "Tidying", "Sorting rules", "Open the sorter to review and change how loose items are filed", "inventory.sort", false, Kind::Action, 0, 0, {}},
            {"general", "Holographic interface", "Holographic interface", "The interface floats as a pane that leans toward your pointer (Ctrl+Alt+H)", "AeloHoloInterface", false, Kind::Toggle, 0, 1, {}},
            {"general", "Holographic interface", "Tilt", "How far the pane leans, up to 3 degrees", "AeloHoloStrength", false, Kind::Slider, 0, 1, {}},
            {"general", "Holographic interface", "Light effects", "Rim light, scanlines and a touch of colour fringing", "AeloHoloEffects", false, Kind::Toggle, 0, 1, {}},
            {"general", "Interface", "24-hour clock", "", "Use24HourClock", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Quality & speed", "Quality", "", "RenderQualityPerformance", false, Kind::Slider, 0, 6, {}},
            {"graphics", "Quality & speed", "Adaptive FPS", "Eases quality off when the frame rate dips", "AeloRealismGovernor", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Quality & speed", "Target frame rate", "", "AeloRealismTargetFPS", false, Kind::Slider, 30, 144, {}},
            {"graphics", "Quality & speed", "Recommended settings for this computer", "", "graphics.recommended", false, Kind::Action, 0, 0, {}},
            {"graphics", "Quality & speed", "Automatic adjustments", "", "graphics.auto", false, Kind::Action, 0, 0, {}},
            {"graphics", "Presets", "Save these settings as a preset", "", "graphics.save_preset", false, Kind::Action, 0, 0, {}},
            {"graphics", "Presets", "Load a preset", "", "graphics.load_preset", false, Kind::Action, 0, 0, {}},
            {"graphics", "Presets", "Delete a preset", "", "graphics.delete_preset", false, Kind::Action, 0, 0, {}},
            {"graphics", "Avatars", "Maximum complexity", "Avatars above this are drawn simplified", "IndirectMaxComplexity", false, Kind::Slider, 1, 101, {}},
            {"graphics", "Avatars", "Fully drawn avatars", "The rest are drawn as simple impostors", "IndirectMaxNonImpostors", false, Kind::Slider, 1, 66, {}},
            {"graphics", "Avatars", "Avatar render exceptions", "", "graphics.exceptions", false, Kind::Action, 0, 0, {}},
            {"graphics", "Sun rays & atmosphere", "Sun rays", "Light shafts and glow toward the sun", "AeloRealismSunRays", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Sun rays & atmosphere", "Atmosphere", "Far scenery fades into the sky colour. Past 100% is thick haze", "AeloRealismAtmosphere", false, Kind::Slider, 0, 2, {}},
            {"graphics", "Ray-traced lighting", "Ray tracing", "Traced bounce light, occlusion and contact shadows (uses more GPU)", "AeloRayTracing", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Ray-traced lighting", "Ray quality", "", "AeloRayQuality", false, Kind::Choice, 0, 0, {{"Fast", "0"}, {"High", "1"}, {"Ultra", "2"}}},
            {"graphics", "Ray-traced lighting", "Contact shadows", "Soft shadows where things touch, under feet and hands", "AeloRayContactShadows", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Light bounce", "Bounce strength", "Coloured surfaces tint what is beside them", "AeloRealismBounce", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Light bounce", "Reach", "", "AeloRealismBounceReach", false, Kind::Choice, 0, 0, {{"Near", "0"}, {"Room", "1"}, {"Wide", "2"}}},
            {"graphics", "Camera & lens", "Tone", "", "AeloToneCurve", false, Kind::Choice, 0, 0, {{"Neutral", "0"}, {"ACES", "1"}, {"AgX", "2"}}},
            {"graphics", "Camera & lens", "Eye adaptation", "", "AeloEyeAdaptation", false, Kind::Choice, 0, 0, {{"Off", "0"}, {"Slow", "1"}, {"Natural", "2"}, {"Fast", "3"}}},
            {"graphics", "Camera & lens", "Lens flare & dirt", "Ghosts and smudges toward the sun", "AeloRealismLens", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Camera & lens", "Clarity", "Local contrast: crisper detail without halos", "AeloRealismClarity", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Camera & lens", "Soft fill light", "Lifts dark areas gently, like a studio fill light", "AeloRealismFill", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Camera & lens", "Sharpening", "Crisper textures and edges", "RenderCASSharpness", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Camera & lens", "Studio auto focus", "Depth of field follows chosen subjects, then faces or surfaces near your pointer", "RPPhotoStudioAutoFocus", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Camera & lens", "Keep exposure steady", "No automatic brightening when you move", "AurexaGraphicsLockExposure", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Camera & lens", "Lens aperture (f-number)", "Lower is more depth-of-field blur", "CameraFNumber", false, Kind::Slider, 1.4f, 22, {}},
            {"graphics", "Colour", "Aelo colour look", "Contrast, saturation and warmth below", "AurexaGraphicsEnabled", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Colour", "Contrast", "", "AurexaGraphicsContrast", false, Kind::Slider, .5f, 2, {}},
            {"graphics", "Colour", "Saturation", "", "AurexaGraphicsSaturation", false, Kind::Slider, 0, 2.5f, {}},
            {"graphics", "Colour", "Warmth", "", "AurexaGraphicsWarmth", false, Kind::Slider, -1, 1, {}},
            {"graphics", "Colour", "Look strength", "", "AurexaGraphicsStrength", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Aelo shadows & contact lighting", "Softer, steadier sun shadows and contact shading", "AeloStableShadowFilter", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Shadows & detail", "Shadow map resolution", "", "RenderShadowResolutionScale", false, Kind::Slider, 1, 4, {}},
            {"graphics", "Shadows & detail", "Shadow softness", "", "RenderShadowBlurSize", false, Kind::Slider, 0, 3, {}},
            {"graphics", "Shadows & detail", "Shadow sharpness", "Crisper edges on Aelo shadows", "AeloShadowSharpness", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Contact shadows", "Short shadows where things meet", "AeloContactDepth", false, Kind::Slider, 0, 2, {}},
            {"graphics", "Shadows & detail", "Precision ambient occlusion", "An extra occlusion slice for tight corners", "AeloPrecisionAO", false, Kind::Toggle, 0, 1, {}},
            {"graphics", "Shadows & detail", "Ambient occlusion strength", "How dark creases and corners become", "AeloAOStrength", false, Kind::Slider, 0, 2, {}},
            {"graphics", "Shadows & detail", "Material glints", "Glitter on glossy materials: tiny flakes that flash in the light", "AeloMaterialGlints", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Glint style", "Natural: real light flashes off tiny stones in the piece. Sparkle: star sparks drawn on.", "AeloMaterialGlintStyle", false, Kind::Choice, 0, 0, {{"Natural", "0"}, {"Sparkle", "1"}}},
            {"graphics", "Shadows & detail", "Glint flakes", "How many stones; finer at higher values", "AeloMaterialGlintFlakes", false, Kind::Slider, 40, 600, {}},
            {"graphics", "Shadows & detail", "How many glints", "Share of flakes that can flash", "AeloMaterialGlintAmount", false, Kind::Slider, 0.05f, 1, {}},
            {"graphics", "Shadows & detail", "Glint size", "How big each stone and its sparkle are", "AeloMaterialGlintSize", false, Kind::Slider, 0.1f, 0.5f, {}},
            {"graphics", "Shadows & detail", "Glint dance", "How much flakes rock on their own", "AeloMaterialGlintDance", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Glint dance speed", "How fast flakes dance", "AeloMaterialGlintSpeed", false, Kind::Slider, 0, 3, {}},
            {"graphics", "Shadows & detail", "Glint colour", "From the material's colour to rainbow fire", "AeloMaterialGlintColour", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Bloom", "Bright lights, sun highlights and signs glow softly", "AeloBloom", false, Kind::Slider, 0, 1, {}},
            {"graphics", "Shadows & detail", "Object glow", "Glow on objects that have glow set", "RenderGlowStrength", false, Kind::Slider, 0, 1, {}},
            {"chat", "Conversation logs", "Choose the log folder", "", "chat.log_folder", false, Kind::Action, 0, 0, {}},
            {"chat", "Conversation logs", "Clear the conversation list", "", "chat.clear_log", false, Kind::Action, 0, 0, {}},
            {"chat", "Conversation logs", "Delete all transcripts", "", "chat.delete_transcripts", false, Kind::Action, 0, 0, {}},
            {"chat", "Chat", "Only friends and groups can call or message me", "", "VoiceCallsFriendsOnly", true, Kind::Toggle, 0, 1, {}},
            {"chat", "Writing", "Translation", "", "chat.translation", false, Kind::Action, 0, 0, {}},
            {"chat", "Writing", "Auto-replace", "", "chat.autoreplace", false, Kind::Action, 0, 0, {}},
            {"chat", "Writing", "Spell checking", "", "chat.spellcheck", false, Kind::Action, 0, 0, {}},
            {"move", "Devices", "Joystick and 3D mouse", "", "move.joystick", false, Kind::Action, 0, 0, {}},
            {"privacy", "History", "Clear web browser history and cookies", "", "privacy.clear_browser", false, Kind::Action, 0, 0, {}},
            {"privacy", "People", "Block list", "", "privacy.block_list", false, Kind::Action, 0, 0, {}},
            {"privacy", "People", "Only friends and groups know I'm online", "", "privacy.hide_online", false, Kind::Action, 0, 0, {}},
            {"roleplay", "Roleplay", "Roleplay settings, objects and food", "", "roleplay.dashboard", false, Kind::Action, 0, 0, {}},
            {"network", "Connection", "Proxy settings", "", "network.proxy", false, Kind::Action, 0, 0, {}},
            {"advanced", "Cache", "Clear the cache", "Cleared the next time Aelo starts", "advanced.clear_cache", false, Kind::Action, 0, 0, {}},
            {"advanced", "Cache", "Choose the cache folder", "", "advanced.cache_folder", false, Kind::Action, 0, 0, {}},
            {"advanced", "Cache", "Use the default cache folder", "", "advanced.cache_default", false, Kind::Action, 0, 0, {}},
            {"advanced", "Accounts & permissions", "Remembered usernames", "", "advanced.usernames", false, Kind::Action, 0, 0, {}},
            {"advanced", "Accounts & permissions", "Default creation permissions", "", "advanced.permissions", false, Kind::Action, 0, 0, {}},
            {"advanced", "Accounts & permissions", "Script development", "", "advanced.scripting", false, Kind::Action, 0, 0, {}},
            {"shop", "Shop account", "Connect your shop account", "", "shop.connect", false, Kind::Action, 0, 0, {}},
            {"shop", "Shop account", "Create a passwordless account", "", "shop.create", false, Kind::Action, 0, 0, {}},
            {"shop", "Shop account", "Switch shop account", "", "shop.switch", false, Kind::Action, 0, 0, {}},
            {"shop", "Shop account", "Disconnect", "", "shop.disconnect", false, Kind::Action, 0, 0, {}},
            {"shop", "Shop account", "Check service status", "", "shop.status", false, Kind::Action, 0, 0, {}},
            {"rlv", "RLV", "Experimental RLV", "Lets scripts restrict what you can do, when you allow it", "rlv.enable", false, Kind::Action, 0, 0, {}},
            {"rlv", "RLV", "RLV controls", "", "rlv.controls", false, Kind::Action, 0, 0, {}},
        };
        std::set<std::string> present;
        for (const auto& e : list) present.insert(e.setting);
        for (const auto& e : extra) if (!present.count(e.setting)) list.push_back(e);
        // First on the Graphics page: which renderer draws the world.
        const std::vector<Entry> first{
            {"graphics", "Renderer", "Draw the world with", "OpenGL: the standard renderer. Rust: Aelo's new renderer. Menus and HUDs look the same either way", "AeloRustMainView", false, Kind::Choice, 0, 0, {{"OpenGL", "0"}, {"Rust", "1"}}},
            {"graphics", "Renderer", "Renderer settings", "OpenGL and experimental Rust preview", "renderer.settings", false, Kind::Action, 0, 0, {}},
        };
        list.insert(list.begin(), first.begin(), first.end());
        return list;
    }();
    return all;
}

LLControlGroup& group(bool account) { return account ? gSavedPerAccountSettings : gSavedSettings; }

LLControlVariablePtr control(const std::string& name, bool account)
{
    auto& settings = group(account);
    return settings.controlExists(name) ? settings.getControl(name) : LLControlVariablePtr();
}

// A choice or text value in the setting's own type.
LLSD typed(LLControlVariablePtr variable, const std::string& value)
{
    if (variable->isType(TYPE_BOOLEAN)) return LLSD(value == "1" || value == "true" || value == "TRUE");
    if (variable->isType(TYPE_S32) || variable->isType(TYPE_U32)) return LLSD(S32(std::atoi(value.c_str())));
    if (variable->isType(TYPE_F32)) return LLSD(F64(std::atof(value.c_str())));
    return LLSD(value);
}

bool sameValue(const LLSD& current, const std::string& choice)
{
    if (current.isBoolean()) return current.asBoolean() == (choice == "1" || choice == "true" || choice == "TRUE");
    if (current.isInteger()) return current.asInteger() == std::atoi(choice.c_str());
    if (current.isReal()) return std::abs(current.asReal() - std::atof(choice.c_str())) < .0001;
    return current.asString() == choice;
}

bool isAction(const Entry& e) { return e.kind == Kind::Action; }

// Sliders that only show in the world while a switch is on. Dragging one turns
// its switch on, so every slider changes the picture the moment it moves.
struct Needs { const char* slider; const char* gate; F32 on; const char* label; };
constexpr Needs sliderNeeds[] = {
    {"AurexaGraphicsContrast", "AurexaGraphicsEnabled", 1.f, "Aelo colour look"},
    {"AurexaGraphicsSaturation", "AurexaGraphicsEnabled", 1.f, "Aelo colour look"},
    {"AurexaGraphicsWarmth", "AurexaGraphicsEnabled", 1.f, "Aelo colour look"},
    {"AurexaGraphicsStrength", "AurexaGraphicsEnabled", 1.f, "Aelo colour look"},
    {"AeloRealismSunRays", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRealismAtmosphere", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRealismBounce", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRealismLens", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRealismClarity", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRealismFill", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRayContactShadows", "AeloRealismEnabled", 1.f, "Realism effects"},
    {"AeloRayContactShadows", "AeloRayTracing", 1.f, "Ray tracing"},
    {"AeloShadowSharpness", "RenderShadowDetail", 2.f, "Shadows"},
    {"AeloShadowSharpness", "AeloStableShadowFilter", 1.f, "Aelo shadows"},
    {"AeloContactDepth", "AeloStableShadowFilter", 1.f, "Aelo shadows"},
    {"RenderShadowResolutionScale", "RenderShadowDetail", 2.f, "Shadows"},
    {"RenderShadowBlurSize", "RenderShadowDetail", 2.f, "Shadows"},
    {"AeloAOStrength", "RenderDeferredSSAO", 1.f, "Ambient Occlusion"},
    {"CameraFNumber", "RenderDepthOfField", 1.f, "Depth of Field"},
    {"RenderGlowStrength", "RenderGlow", 1.f, "Glow"},
    {"AeloRealismTargetFPS", "AeloRealismGovernor", 1.f, "Adaptive FPS"},
    {"AeloMaterialGlintFlakes", "AeloMaterialGlints", .6f, "Material glints"},
    {"AeloMaterialGlintAmount", "AeloMaterialGlints", .6f, "Material glints"},
    {"AeloMaterialGlintSize", "AeloMaterialGlints", .6f, "Material glints"},
    {"AeloMaterialGlintDance", "AeloMaterialGlints", .6f, "Material glints"},
    {"AeloMaterialGlintSpeed", "AeloMaterialGlints", .6f, "Material glints"},
    {"AeloMaterialGlintColour", "AeloMaterialGlints", .6f, "Material glints"},
};
// The Rust picture card shows only while Rust draws the world, and no Rust
// switch shows while Rust is switched off for now.
bool shownNow(const Entry& e)
{
    const std::string setting = e.setting;
    if (AeloRenderer::paused() && (setting.rfind("AeloRust", 0) == 0 || setting == "renderer.preview")) return false;
    return std::string(e.group) != "Rust picture" || (AeloRenderer::enabled() && gSavedSettings.getBOOL("AeloRustMainView"));
}

std::string lower(std::string value)
{
    LLStringUtil::toLower(value);
    return value;
}

// Settings whose change only takes effect after Aelo restarts.
const std::set<std::string> restartSettings{"Language", "RenderHiDPI", "RenderCompressTextures", "RenderFSAAType",
    "RenderFSAASamples", "ConnectionPortEnabled", "ConnectionPort", "AllowMultipleViewers", "CacheSize", "RenderGLContextCoreProfile"};

// Chat colours, from the classic Colours tab.
const std::array<std::pair<const char*, const char*>, 13> chatColors{{
    {"UserChatColor", "Your chat"}, {"AgentChatColor", "Other people"}, {"ObjectChatColor", "Objects"},
    {"SystemChatColor", "System messages"}, {"ScriptErrorColor", "Script errors"}, {"DirectChatColor", "Direct messages"},
    {"llOwnerSayChatColor", "Your objects (owner say)"}, {"HTMLLinkColor", "Links"}, {"ChatMentionFont", "Mentions"},
    {"ChatSelfMentionHighlight", "When you are mentioned"}, {"ChatMentionHighlight", "Other mentions"},
    {"NameTagBackground", "Name tag background"}, {"EffectColor", "Pointing and selection effect"}}};
const std::array<LLColor4, 12> palette{{
    LLColor4(1.f, 1.f, 1.f, 1.f), LLColor4(.8f, .8f, .82f, 1.f), LLColor4(.55f, .57f, .6f, 1.f), LLColor4(.1f, .1f, .12f, 1.f),
    LLColor4(1.f, .45f, .45f, 1.f), LLColor4(1.f, .66f, .3f, 1.f), LLColor4(1.f, .9f, .4f, 1.f), LLColor4(.5f, .9f, .5f, 1.f),
    LLColor4(.4f, .85f, .95f, 1.f), LLColor4(.45f, .6f, 1.f, 1.f), LLColor4(.75f, .55f, 1.f, 1.f), LLColor4(1.f, .55f, .85f, 1.f)}};

// Constants from the classic complexity slider.
constexpr U32 indirectArcOff = 101;
const F32 minArcLog = std::log(20000.f), maxArcLog = std::log(350000.f);
const F32 arcScale = (maxArcLog - minArcLog) / F32(100 - 1);

constexpr S32 sidebarWidth = 236;
}

// ---- Setup ------------------------------------------------------------------------

bool LLFloaterAeloSettings::postBuild()
{
    setBackgroundVisible(false);
    mSearch = getChild<LLLineEditor>("settings_search");
    mSearch->setKeystrokeCallback([](LLLineEditor*, void* data) { static_cast<LLFloaterAeloSettings*>(data)->mScroll = 0; }, this);
    mEdit = getChild<LLLineEditor>("settings_text_edit");
    mColorPicker = getChild<LLColorSwatchCtrl>("settings_color_picker");
    mEdit->setVisible(false);
    mEdit->setCommitOnFocusLost(true);
    mEdit->setCommitCallback([this](LLUICtrl*, const LLSD&)
    {
        if (mEditing.empty()) return;
        if (auto variable = control(mEditing, mEditingAccount))
        {
            remember(mEditing, mEditingAccount);
            variable->setValue(typed(variable, mEdit->getText()));
            changed(mEditing);
        }
        mEditing.clear();
        mEdit->setVisible(false);
    });
    return true;
}

void LLFloaterAeloSettings::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    const std::string wanted = key.asString();
    for (const auto& section : sections())
        if (wanted == section.id) { mSection = wanted; mScroll = 0; mSearch->clear(); mSidebarScroll = 0; }
    mBefore.clear();
    mColorsBefore.clear();
}

void LLFloaterAeloSettings::onClose(bool quitting)
{
    mColorPicker->closeFloaterColorPicker();
    applyHosted();
    LLUIColorTable::instance().saveUserSettings();
    LLAeloScrollFloater::onClose(quitting);
}

LLPanel* LLFloaterAeloSettings::hosted(const char* panelClass, const char* file, LLPanel*& slot)
{
    if (slot) return slot;
    LLPanel* panel = LLRegisterPanelClass::instance().createPanelClass(panelClass);
    if (!panel) return nullptr;
    if (!panel->buildFromFile(file)) { delete panel; return nullptr; }
    panel->setVisible(false);
    addChild(panel);
    if (auto* preference = dynamic_cast<LLPanelPreference*>(panel)) preference->saveSettings();
    slot = panel;
    return panel;
}

void LLFloaterAeloSettings::applyHosted()
{
    for (auto* panel : {mKeys, mGamepad})
        if (auto* preference = dynamic_cast<LLPanelPreference*>(panel)) preference->apply();
    if (auto* voice = dynamic_cast<LLPanelVoiceDeviceSettings*>(mVoice); voice && mVoiceReady) voice->apply();
}

void LLFloaterAeloSettings::hit(const LLRect& box, std::function<void()> click) { mHits.push_back({box, std::move(click), {}}); }
void LLFloaterAeloSettings::drag(const LLRect& box, std::function<void(S32)> move) { mHits.push_back({box, {}, std::move(move)}); }
bool LLFloaterAeloSettings::over(const LLRect& box) const { return box.pointInRect(mMouseX, mMouseY); }

void LLFloaterAeloSettings::toast(const std::string& text)
{
    mToast = text;
    mToastUntil = secondsNow() + 3.;
}

void LLFloaterAeloSettings::remember(const std::string& setting, bool account)
{
    const std::string key = (account ? "a:" : "c:") + setting;
    if (mBefore.count(key)) return;
    if (auto variable = control(setting, account)) mBefore[key] = variable->getValue();
}

// What the classic window did in code when these changed (or on OK).
void LLFloaterAeloSettings::changed(const std::string& setting)
{
    if (setting == "AeloLoginFlux" || setting == "AeloLobbyRoom" || setting == "AeloLoginAccountHome")
    {
        // Include companion changes in the same Cancel operation.
        const auto setLogin = [this](const char* key, bool value) {
            if (gSavedSettings.getBOOL(key) == value) return;
            remember(key, false);
            gSavedSettings.setBOOL(key, value);
        };
        if (setting == "AeloLoginAccountHome" && !gSavedSettings.getBOOL(setting))
        {
            setLogin("AeloLoginFlux", false);
            setLogin("AeloLobbyRoom", false);
        }
        else if (setting != "AeloLoginAccountHome" && gSavedSettings.getBOOL(setting))
        {
            setLogin("AeloLoginAccountHome", true);
            setLogin(setting == "AeloLoginFlux" ? "AeloLobbyRoom" : "AeloLoginFlux", false);
        }
    }
    if (setting == "UIScaleFactor") gViewerWindow->requestResolutionUpdate();
    static const std::map<std::string, std::string> unmute{{"AudioLevelMaster", "MuteAudio"}, {"AudioLevelUI", "MuteUI"},
        {"AudioLevelAmbient", "MuteAmbient"}, {"AudioLevelSFX", "MuteSounds"}, {"AudioLevelMusic", "MuteMusic"},
        {"AudioLevelMedia", "MuteMedia"}, {"AudioLevelVoice", "MuteVoice"}};
    if (const auto it = unmute.find(setting); it != unmute.end() && gSavedSettings.getBOOL(it->second))
    {
        remember(it->second, false);
        gSavedSettings.setBOOL(it->second, false);
    }
    if (setting == "RenderQualityPerformance")
    {
        LLFeatureManager::getInstance()->setGraphicsLevel(gSavedSettings.getU32("RenderQualityPerformance"), true);
        LLAvatarComplexityControls::setIndirectControls();
    }
    if (setting == "IndirectMaxComplexity")
    {
        const U32 indirect = gSavedSettings.getU32("IndirectMaxComplexity");
        const U32 arc = indirect >= indirectArcOff ? 0 : U32(ll_round(std::exp(minArcLog + arcScale * F32(indirect - 1))));
        remember("RenderAvatarMaxComplexity", false);
        gSavedSettings.setU32("RenderAvatarMaxComplexity", arc);
    }
    if (setting == "IndirectMaxNonImpostors")
    {
        U32 value = gSavedSettings.getU32("IndirectMaxNonImpostors");
        if (value == 0 || value >= LLVOAvatar::NON_IMPOSTORS_MAX_SLIDER) value = 0;
        remember("RenderAvatarMaxNonImpostors", false);
        gSavedSettings.setU32("RenderAvatarMaxNonImpostors", value);
        LLVOAvatar::updateImpostorRendering(value);
    }
    if (setting == "PreferredMaturity")
    {
        if (!gAgent.canAccessMature())
            for (const auto* key : {"ShowMatureSims", "ShowMatureLand", "ShowMatureClassifieds"}) gSavedSettings.setBOOL(key, false);
        if (!gAgent.canAccessAdult())
            for (const auto* key : {"ShowAdultSims", "ShowAdultLand", "ShowAdultClassifieds"}) gSavedSettings.setBOOL(key, false);
    }
    if (setting == "CookiesEnabled") LLViewerMedia::getInstance()->setCookiesEnabled(gSavedSettings.getBOOL("CookiesEnabled"));
    if (restartSettings.count(setting)) toast("This takes effect the next time Aelo starts.");
    if (setting.rfind("Render", 0) == 0 && gSavedSettings.controlExists("PresetGraphicActive"))
        gSavedSettings.setString("PresetGraphicActive", "");
}

void LLFloaterAeloSettings::undo()
{
    mColorPicker->closeFloaterColorPicker();
    // The quality level first: it resets every standard graphics value, so the
    // exact values you had are put back after it, not overwritten by it.
    if (mBefore.count("c:RenderQualityPerformance"))
    {
        gSavedSettings.setU32("RenderQualityPerformance", U32(mBefore["c:RenderQualityPerformance"].asInteger()));
        LLFeatureManager::getInstance()->setGraphicsLevel(U32(mBefore["c:RenderQualityPerformance"].asInteger()), true);
    }
    for (const auto& [key, value] : mBefore)
        if (auto variable = control(key.substr(2), key[0] == 'a')) variable->setValue(value);
    for (const auto& [name, value] : mColorsBefore) LLUIColorTable::instance().setColor(name, LLColor4(value));
    const bool any = !mBefore.empty() || !mColorsBefore.empty();
    mBefore.clear();
    mColorsBefore.clear();
    toast(any ? "Your earlier settings are back." : "Nothing to undo yet.");
}

void LLFloaterAeloSettings::editText(const std::string& setting, bool account, const LLRect& box)
{
    auto variable = control(setting, account);
    if (!variable) return;
    mEditing = setting;
    mEditingAccount = account;
    mEdit->setShape(box);
    mEdit->setText(variable->getValue().asString());
    mEdit->setVisible(true);
    mEdit->setFocus(true);
    mEdit->selectAll();
}

void LLFloaterAeloSettings::runAction(const std::string& id)
{
    const auto show = [](const char* name, const LLSD& key = LLSD()) { LLFloaterReg::showInstance(name, key, true); };
    if (id == "renderer.settings") { mSection = "renderer"; mScroll = 0; mSearch->clear(); return; }
    if (id == "renderer.preview") { if (AeloRenderer::enabled()) show("aelo_render_preview"); return; }
    if (id == "inventory.sort") { show("aelo_inventory_sort"); return; }
    if (id == "updates.check") { AeloUpdater::checkNow(true); return; }
    if (id == "hud.calm_help") { toast("Press Ctrl+Alt+C in-world to tuck the HUD away; touch the top or bottom edge to peek."); return; }
    if (id == "graphics.recommended")
    {
        for (const auto* key : {"RenderQualityPerformance", "RenderVSyncEnable", "RenderFarClip"}) remember(key, false);
        gSavedSettings.getControl("RenderVSyncEnable")->resetToDefault(true);
        LLFeatureManager::getInstance()->applyRecommendedSettings();
        LLAvatarComplexityControls::setIndirectControls();
        gSavedSettings.setString("PresetGraphicActive", "");
        LLPresetsManager::getInstance()->triggerChangeSignal();
        toast("Recommended graphics for this computer are set.");
    }
    else if (id == "graphics.auto")
    {
        if (auto* performance = LLFloaterReg::showTypedInstance<LLFloaterPerformance>("performance")) performance->showAutoadjustmentsPanel();
    }
    else if (id == "graphics.save_preset") show("save_pref_preset", LLSD(PRESETS_GRAPHIC));
    else if (id == "graphics.load_preset") show("load_pref_preset", LLSD(PRESETS_GRAPHIC));
    else if (id == "graphics.delete_preset") show("delete_pref_preset", LLSD(PRESETS_GRAPHIC));
    else if (id == "graphics.exceptions") show("avatar_render_settings");
    else if (id == "chat.log_folder")
    {
        const std::string proposed = gSavedPerAccountSettings.getString("InstantMessageLogPath");
        const auto handle = getDerivedHandle<LLFloaterAeloSettings>();
        (new LLDirPickerThread([handle](const std::vector<std::string>& files, std::string proposed)
        {
            if (files.empty() || files.front().empty() || files.front() == proposed) return;
            if (auto* self = handle.get()) self->remember("InstantMessageLogPath", true);
            gSavedPerAccountSettings.setString("InstantMessageLogPath", files.front());
        }, proposed))->getFile();
    }
    else if (id == "chat.clear_log") LLConversationLog::instance().onClearLog();
    else if (id == "chat.delete_transcripts")
    {
        LLSD args;
        args["FOLDER"] = gDirUtilp->getUserName();
        LLNotificationsUtil::add("PreferenceChatDeleteTranscripts", args, LLSD(), [](const LLSD& notification, const LLSD& response)
        {
            if (LLNotificationsUtil::getSelectedOption(notification, response) == 0)
                LLChatServiceHistory::deleteTranscriptsAsync([](bool) {});
        });
    }
    else if (id == "chat.translation") show("prefs_translation");
    else if (id == "chat.autoreplace") show("prefs_autoreplace");
    else if (id == "chat.spellcheck") show("prefs_spellchecker");
    else if (id == "move.joystick") show("pref_joystick");
    else if (id == "privacy.clear_browser") LLNotificationsUtil::add("ConfirmClearBrowserCache", LLSD(), LLSD(), callback_clear_browser_cache);
    else if (id == "privacy.block_list")
    {
        show("im_container", LLSD().with("aelo_tab", "blocked"));
    }
    else if (id == "privacy.hide_online")
    {
        const bool hide = !gSavedPerAccountSettings.getBOOL("AeloHideOnlineStatus");
        gSavedPerAccountSettings.setBOOL("AeloHideOnlineStatus", hide);
        gAgent.sendAgentUpdateUserInfo(hide ? "hidden" : "default");
        toast(hide ? "Only friends and groups can see when you are online." : "Everyone can see when you are online.");
    }
    else if (id == "roleplay.dashboard") show("aelo_rp_dashboard");
    else if (id == "network.proxy") show("prefs_proxy");
    else if (id == "advanced.clear_cache") LLNotificationsUtil::add("ConfirmClearCache", LLSD(), LLSD(), callback_clear_cache);
    else if (id == "advanced.cache_folder")
    {
        const std::string proposed = gSavedSettings.getString("CacheLocation");
        (new LLDirPickerThread([](const std::vector<std::string>& files, std::string proposed)
        {
            if (files.empty()) return;
            const std::string dir = files.front();
            if (!dir.empty() && dir != proposed)
            {
                LLNotificationsUtil::add("CacheWillBeMoved");
                gSavedSettings.setString("NewCacheLocation", dir);
                gSavedSettings.setString("NewCacheLocationTopFolder", gDirUtilp->getBaseFileName(dir));
            }
        }, proposed))->getFile();
    }
    else if (id == "advanced.cache_default")
    {
        if (gDirUtilp->getCacheDir(false) == gDirUtilp->getCacheDir(true)) { toast("The cache is already in its default folder."); return; }
        gSavedSettings.setString("NewCacheLocation", "");
        gSavedSettings.setString("NewCacheLocationTopFolder", "");
        LLNotificationsUtil::add("CacheWillBeMoved");
        const std::string location = gDirUtilp->getCacheDir(false);
        gSavedSettings.setString("CacheLocation", location);
        gSavedSettings.setString("CacheLocationTopFolder", gDirUtilp->getBaseFileName(location));
    }
    else if (id == "advanced.usernames") show("forget_username");
    else if (id == "advanced.permissions") show("perms_default");
    else if (id == "advanced.scripting") show("scripting_settings");
    else if (id == "shop.connect") AurexaShopAccount::connect(false);
    else if (id == "shop.create") AurexaShopAccount::connect(true);
    else if (id == "shop.switch") { AurexaShopAccount::disconnect(); AurexaShopAccount::connect(false); }
    else if (id == "shop.disconnect") AurexaShopAccount::disconnect();
    else if (id == "shop.status")
    {
        LLSD args;
        args["MESSAGE"] = AurexaShopService::status();
        LLNotificationsUtil::add("GenericAlert", args);
    }
    else if (id == "rlv.enable") AurexaRLV::requestEnabled(!AurexaRLV::enabled());
    else if (id == "rlv.controls") show("aurexa_rlv");
}

// ---- Input ------------------------------------------------------------------------------

bool LLFloaterAeloSettings::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (isMinimized()) return LLFloater::handleMouseDown(x, y, mask);
    if (grabScrollBar(x, y)) return true;
    // Children that take typing or are hosted panels come first when under the mouse.
    for (auto* child : {static_cast<LLView*>(mSearch), static_cast<LLView*>(mEdit), static_cast<LLView*>(mKeys),
             static_cast<LLView*>(mGamepad), static_cast<LLView*>(mVoice)})
        if (child && child->getVisible() && child->getRect().pointInRect(x, y)) return LLAeloScrollFloater::handleMouseDown(x, y, mask);
    // Our own controls next: the drag handle lies under the whole window.
    for (auto it = mHits.rbegin(); it != mHits.rend(); ++it)
    {
        if (!it->rect.pointInRect(x, y)) continue;
        bringToFront(x, y);
        if (mEdit->getVisible()) mEdit->onCommit();
        if (it->drag)
        {
            mDrag = it->drag;
            mDrag(x);
            gFocusMgr.setMouseCapture(this);
            return true;
        }
        if (it->click) { const auto click = it->click; click(); }
        return true;
    }
    return LLAeloScrollFloater::handleMouseDown(x, y, mask);
}

bool LLFloaterAeloSettings::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if (hasMouseCapture() && mDrag) { gFocusMgr.setMouseCapture(nullptr); return true; }
    return LLAeloScrollFloater::handleMouseUp(x, y, mask);
}

void LLFloaterAeloSettings::onMouseCaptureLost()
{
    mDrag = {};
    LLAeloScrollFloater::onMouseCaptureLost();
}

bool LLFloaterAeloSettings::handleHover(S32 x, S32 y, MASK mask)
{
    if (isScrolling()) return LLAeloScrollFloater::handleHover(x, y, mask);
    mMouseX = x;
    mMouseY = y;
    if (hasMouseCapture() && mDrag) { mDrag(x); return true; }
    for (const auto& h : mHits)
        if (h.rect.pointInRect(x, y)) { getWindow()->setCursor(UI_CURSOR_HAND); return true; }
    return LLAeloScrollFloater::handleHover(x, y, mask);
}

bool LLFloaterAeloSettings::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (isScrolling()) return true;
    for (auto* panel : {mKeys, mGamepad, mVoice})
        if (panel && panel->getVisible() && panel->getRect().pointInRect(x, y)) return LLFloater::handleScrollWheel(x, y, clicks);
    if (x < sidebarWidth + 12)
    {
        mSidebarScroll = llclamp(mSidebarScroll + clicks * 40, 0, mSidebarMaxScroll);
        return true;
    }
    mScroll = llclamp(mScroll + clicks * 48, 0, mMaxScroll);
    return true;
}

// ---- Rows ------------------------------------------------------------------------------------

S32 LLFloaterAeloSettings::drawEntry(size_t index, S32 left, S32 right, S32 y, bool measureOnly)
{
    const auto& e = entries()[index];
    const bool hasDetail = e.detail[0] != 0;
    const bool screenRow = std::string_view(e.setting) == "AeloWindowMode";
    const S32 height = screenRow ? 92 : e.kind == Kind::Color ? 64 : e.kind == Kind::Slider ? 58 : e.kind == Kind::Action ? 44 : hasDetail ? 52 : 44;
    if (measureOnly) return height;
    const auto colors = AeloRPDraw::colors();
    const S32 cy = y - height / 2;
    const std::string name = e.setting;
    const bool account = e.account;
    // The renderer switch only needs Rust to be there; picking Rust turns it on.
    const bool enabled = name == "AeloRustRendererEnabled" || name == "AeloRustMainView" ? AeloRenderer::available() :
        name == "renderer.preview" || name.rfind("AeloRustMainView", 0) == 0 ? AeloRenderer::enabled() : true;
    const LLColor4 ink = enabled ? colors.text : colors.muted % .65f;
    const S32 textWidth = right - left - 70;
    if (e.kind == Kind::Action)
    {
        const LLRect row(left - 8, y - 2, right + 8, y - height + 2);
        if (enabled && over(row)) AeloRPDraw::rounded(row, 10.f, colors.text % .06f, colors.text % .06f);
        std::string label = e.label;
        if (name == "rlv.enable") label += AurexaRLV::enabled() ? " \xC2\xB7 On" : " \xC2\xB7 Off";
        if (name == "privacy.hide_online") label += gSavedPerAccountSettings.controlExists("AeloHideOnlineStatus") &&
            gSavedPerAccountSettings.getBOOL("AeloHideOnlineStatus") ? " \xC2\xB7 On" : " \xC2\xB7 Off";
        write(font("Large", false), label, left, cy, ink, LLFontGL::LEFT, textWidth);
        AeloRPDraw::icon("path:9,6 15,12 9,18", LLRect(right - 18, cy + 9, right, cy - 9), colors.muted, 2.f);
        if (enabled) hit(row, [this, name] { runAction(name); });
        return height;
    }
    auto variable = control(name, account);
    if (!variable) return height;
    const auto set = [this, name, account](const LLSD& value)
    {
        remember(name, account);
        if (name == "AeloMeridianTime") AeloMeridianClock::setMode(value.asInteger());
        else if (name == "AeloMeridianHour")
        {
            remember("AeloMeridianTime",false);
            AeloMeridianClock::setHour(F32(value.asReal()),false);
        }
        else if (auto v = control(name, account)) v->setValue(value);
        // Rust drawing the world needs the Rust renderer: one switch does both.
        if (name == "AeloRustMainView" && value.asBoolean() && gSavedSettings.controlExists("AeloRustRendererEnabled"))
            gSavedSettings.setBOOL("AeloRustRendererEnabled", true);
        changed(name);
    };
    switch (e.kind)
    {
    case Kind::Toggle:
    {
        const LLSD value = variable->getValue();
        // The cursor shares Aelo Studio's list: 0 follows the theme, 1 is the computer's own.
        const S32 off = name == "AeloCursorStyle" ? 1 : 0;
        const bool on = enabled && (value.isBoolean() ? value.asBoolean() : value.asInteger() != off);
        const LLRect row(left - 8, y - 2, right + 8, y - height + 2);
        if (enabled && over(row)) AeloRPDraw::rounded(row, 10.f, colors.text % .05f, colors.text % .05f);
        write(font("Large", false), e.label, left, hasDetail ? cy + 9 : cy, ink, LLFontGL::LEFT, textWidth);
        if (hasDetail) write(font("Medium", false), e.detail, left, cy - 10, colors.muted, LLFontGL::LEFT, textWidth);
        AeloRPDraw::toggle(variable.get(), LLRect(right - 44, cy + 13, right, cy - 13), on, enabled ? 1.f : .45f);
        const bool boolean = variable->isType(TYPE_BOOLEAN);
        if (enabled) hit(row, [set, on, boolean, off] { set(boolean ? LLSD(!on) : LLSD(on ? off : 1 - off)); });
        break;
    }
    case Kind::Slider:
    {
        F32 value = F32(variable->getValue().asReal());
        // Performance uses 32 m, below the classic panel's generated minimum.
        // Glow quality gets four real steps (64 to 512), and nearby lights a range
        // where every notch counts: no scene has thousands of lights in reach.
        const F32 low = name == "RenderFarClip" ? 32.f : name == "RenderGlowResolutionPow" ? 6.f : e.low;
        const F32 high = name == "RenderLocalLightCount" ? 256.f : e.high;
        const bool whole = variable->isType(TYPE_U32) || variable->isType(TYPE_S32);
        std::string shown;
        if (name == "RenderQualityPerformance")
        {
            static const char* levels[] = {"Lowest", "Low", "Medium", "High", "Ultra", "Cinematic", "Photo"};
            shown = levels[llclamp(S32(std::lround(value)), 0, 6)];
        }
        // The indirect controls are transient. Read the actual limits even if a
        // preset, another window or Undo changed them while this panel was open.
        else if (name == "IndirectMaxComplexity")
        {
            const U32 arc = gSavedSettings.getU32("RenderAvatarMaxComplexity");
            value = arc ? llclamp(1.f + std::round((std::log(F32(arc)) - minArcLog) / arcScale), low, high - 1.f) : high;
            shown = arc ? llformat("%u", arc) : "No limit";
        }
        else if (name == "IndirectMaxNonImpostors")
        {
            const U32 count = gSavedSettings.getU32("RenderAvatarMaxNonImpostors");
            const bool limited = count > 0 && count < LLVOAvatar::NON_IMPOSTORS_MAX_SLIDER;
            value = limited ? F32(count) : high;
            shown = limited ? llformat("%u", count) : "No limit";
        }
        else if (name == "RenderFarClip") shown = llformat("%d m", S32(std::lround(value)));
        else if (name == "RenderGlowResolutionPow") shown = llformat("%d px", 1 << llclamp(S32(std::lround(value)), 0, 10));
        else if (name == "AeloRealismAtmosphere") shown = llformat("%d%%", S32(std::lround(value * 100.f)));
        else if (name == "AeloCursorScale" || name == "AeloNameTagScale") shown = llformat("%d%%", S32(std::lround(value * 100.f)));
        else if (name == "AeloSignatureScale") shown = llformat("%d%%", S32(std::lround(value)));
        else if (name == "AeloMeridianHour")
        {
            const S32 minute = llclamp(S32(std::floor(value*60.f+.0005f)),0,1439);
            shown = llformat("%02d:%02d",minute/60,minute%60);
        }
        else if (whole) shown = llformat("%d", S32(std::lround(value)));
        else if (low >= 0.f && high <= 1.f) shown = llformat("%d%%", S32(std::lround(value * 100.f)));
        else shown = llformat("%.2f", value);
        // Back to the value Aelo ships with: the arrow beside the number, or Ctrl+click the slider.
        // The two avatar limits are stand-ins; what they stand for is what goes back.
        const std::string real = name == "IndirectMaxComplexity" ? "RenderAvatarMaxComplexity" :
            name == "IndirectMaxNonImpostors" ? "RenderAvatarMaxNonImpostors" : name;
        const auto shipped = control(real, account);
        const bool custom = shipped && std::fabs(shipped->getValue().asReal() - shipped->getDefault().asReal()) >
            1e-4 * llmax(1., std::fabs(shipped->getDefault().asReal()));
        const auto reset = [this, set, name, real, account]
        {
            auto shipped = control(real, account);
            if (!shipped || shipped->getValue().asReal() == shipped->getDefault().asReal()) return;
            if (real == name) set(shipped->getDefault());
            else
            {
                remember(real, account);
                shipped->resetToDefault(true);
            }
            toast("Back to the default. Ctrl+click a slider does the same.");
        };
        const S32 shownWidth = font("Medium", true)->getWidth(shown);
        const LLRect back(right - shownWidth - 32, y - 3, right - shownWidth - 8, y - 25);
        write(font("Large", false), e.label, left, y - 14, colors.text, LLFontGL::LEFT, right - left - llmax(110, shownWidth + 44));
        write(font("Medium", true), shown, right, y - 14, colors.muted, LLFontGL::RIGHT);
        if (custom)
        {
            const bool hot = over(back);
            if (hot) AeloRPDraw::rounded(back, 8.f, colors.text % .1f, colors.text % .1f);
            LLRect glyph(back);
            glyph.stretch(-5);
            AeloRPDraw::icon("path:3.5,15 5.6,18.4 8.6,20.3 12,21 15.4,20.3 18.4,18.4 20.3,15.4 21,12 20.3,8.6 18.4,5.6 15.4,3.7 12,3 8.6,3.7 5.6,5.6 1,10|1,4 1,10 7,10",
                glyph, hot ? colors.text : colors.muted, 2.f);
        }
        const S32 ty = y - 40;
        AeloRPDraw::rounded(LLRect(left, ty + 3, right, ty - 3), 3.f, colors.text % .14f, colors.text % .14f);
        const F32 t = llclamp((value - low) / llmax(.0001f, high - low), 0.f, 1.f);
        const S32 x = left + S32(std::lround(t * (right - left)));
        if (x > left + 1) AeloRPDraw::rounded(LLRect(left, ty + 3, x, ty - 3), 3.f, colors.accent, colors.accent);
        Draw::ellipse(LLRect(x - 10, ty + 10, x + 10, ty - 10), colors.text % .2f);
        Draw::ellipse(LLRect(x - 9, ty + 9, x + 9, ty - 9), LLColor4::white);
        const auto wake = [this, name]
        {
            std::string turned;
            for (const auto& need : sliderNeeds)
            {
                if (name != need.slider) continue;
                auto gate = control(need.gate, false);
                if (!gate || gate->getValue().asReal() > 0.) continue;
                remember(need.gate, false);
                gate->setValue(gate->isType(TYPE_BOOLEAN) ? LLSD(true) :
                    gate->isType(TYPE_F32) ? LLSD(F64(need.on)) : LLSD(S32(need.on)));
                changed(need.gate);
                turned += (turned.empty() ? "" : " and ") + std::string(need.label);
            }
            if (!turned.empty()) toast("Turned on " + turned + " so this slider shows.");
        };
        drag(LLRect(left - 10, ty + 14, right + 10, ty - 14), [set, reset, wake, left, right, low, high, whole](S32 mx)
        {
            if (gKeyboard && (gKeyboard->currentMask(true) & MASK_CONTROL))
            {
                reset();
                return;
            }
            wake();
            const F32 v = low + llclamp(F32(mx - left) / F32(llmax(1, right - left)), 0.f, 1.f) * (high - low);
            set(whole ? LLSD(S32(std::lround(v))) : LLSD(F64(v)));
        });
        if (custom) hit(back, reset);
        break;
    }
    case Kind::Choice:
    {
        const LLSD value = variable->getValue();
        const auto* f = font("Medium", true);
        if (screenRow)
        {
            // Three long names: they get the whole width, under the label.
            static const std::array<const char*, 3> screenHelp{"Move and resize it like any other app",
                "Fills the screen, other apps open over it", "Can run smoother, may blink on Alt+Tab"};
            write(font("Large", false), e.label, left, y - 14, colors.text, LLFontGL::LEFT, right - left - 130);
            write(font("Medium", false), "F11 or Alt+Enter", right, y - 14, colors.muted, LLFontGL::RIGHT, 120);
            write(font("Medium", false), screenHelp[size_t(llclamp(value.asInteger(), 0, 2))], left, y - 33, colors.muted, LLFontGL::LEFT, right - left);
            const LLRect track(left, y - 47, right, y - 81);
            AeloRPDraw::rounded(track, 11.f, colors.text % .07f, colors.text % .07f);
            S32 names = 0;
            for (const auto& choice : e.choices) names += f->getWidth(choice.first);
            const S32 count = S32(e.choices.size()), spare = llmax(0, track.getWidth() - 6 - names);
            S32 x = track.mLeft + 3, given = 0, index = 0;
            for (const auto& choice : e.choices)
            {
                const S32 share = spare * ++index / count - given;
                given += share;
                const S32 w = f->getWidth(choice.first) + share;
                const LLRect box(x, track.mTop - 3, x + w, track.mBottom + 3);
                const bool on = sameValue(value, choice.second);
                if (on) AeloRPDraw::rounded(box, 9.f, colors.text, colors.text);
                else if (over(box)) AeloRPDraw::rounded(box, 9.f, colors.text % .08f, colors.text % .08f);
                write(f, choice.first, box.getCenterX(), box.getCenterY(), on ? colors.surface : colors.text, LLFontGL::HCENTER, w - 4);
                const std::string pick = choice.second;
                const auto variablePick = variable;
                hit(box, [set, variablePick, pick] { set(typed(variablePick, pick)); });
                x += w;
            }
            break;
        }
        S32 total = 6;
        for (const auto& choice : e.choices) total += f->getWidth(choice.first) + 22;
        const bool segmented = e.choices.size() <= 4 && total <= (right - left) * 2 / 3;
        write(font("Large", false), e.label, left, hasDetail ? cy + 9 : cy, colors.text, LLFontGL::LEFT,
            segmented ? right - left - total - 16 : (right - left) / 2 - 10);
        if (hasDetail) write(font("Medium", false), e.detail, left, cy - 10, colors.muted, LLFontGL::LEFT,
            segmented ? right - left - total - 16 : (right - left) / 2 - 10);
        if (segmented)
        {
            S32 x = right - total;
            AeloRPDraw::rounded(LLRect(x, cy + 15, right, cy - 15), 11.f, colors.text % .07f, colors.text % .07f);
            x += 3;
            for (const auto& choice : e.choices)
            {
                const S32 w = f->getWidth(choice.first) + 22;
                const LLRect box(x, cy + 12, x + w, cy - 12);
                const bool on = sameValue(value, choice.second);
                if (on) AeloRPDraw::rounded(box, 9.f, colors.text, colors.text);
                else if (over(box)) AeloRPDraw::rounded(box, 9.f, colors.text % .08f, colors.text % .08f);
                write(f, choice.first, box.getCenterX(), cy, on ? colors.surface : colors.text, LLFontGL::HCENTER);
                const std::string pick = choice.second;
                const auto variablePick = variable;
                hit(box, [set, variablePick, pick] { set(typed(variablePick, pick)); });
                x += w;
            }
        }
        else
        {
            // Many options: the current one in a pill; click for the next, with arrows either side.
            size_t current = 0;
            for (size_t i = 0; i < e.choices.size(); ++i) if (sameValue(value, e.choices[i].second)) current = i;
            const LLRect pill((left + right) / 2, cy + 16, right, cy - 16);
            AeloRPDraw::rounded(pill, 12.f, colors.text % (over(pill) ? .12f : .07f), colors.text % (over(pill) ? .12f : .07f));
            write(f, e.choices.empty() ? "" : e.choices[current].first, pill.getCenterX(), cy, colors.text, LLFontGL::HCENTER, pill.getWidth() - 56);
            const LLRect prev(pill.mLeft + 4, cy + 12, pill.mLeft + 28, cy - 12), next(pill.mRight - 28, cy + 12, pill.mRight - 4, cy - 12);
            AeloRPDraw::icon("path:15,6 9,12 15,18", prev, colors.muted, 2.f);
            AeloRPDraw::icon("path:9,6 15,12 9,18", next, colors.muted, 2.f);
            const size_t count = e.choices.size();
            const auto choices = e.choices;
            const auto variablePick = variable;
            if (count)
            {
                hit(pill, [set, variablePick, choices, current, count] { set(typed(variablePick, choices[(current + 1) % count].second)); });
                hit(prev, [set, variablePick, choices, current, count] { set(typed(variablePick, choices[(current + count - 1) % count].second)); });
            }
        }
        break;
    }
    case Kind::Color:
    {
        const LLColor4 current(variable->getValue());
        const bool custom = current != LLColor4(variable->getDefault());
        const S32 line = hasDetail ? cy + 10 : cy;
        const LLRect reset(right - 62, line + 15, right, line - 15);
        const LLRect pick(reset.mLeft - 80, line + 15, reset.mLeft - 6, line - 15);
        write(font("Large", false), e.label, left, line, ink, LLFontGL::LEFT, pick.mLeft - left - 8);
        if (hasDetail) write(font("Medium", false), e.detail, left, cy - 15, colors.muted, LLFontGL::LEFT, right - left);
        const auto button = [&](const LLRect& box, bool active)
        {
            const LLColor4 fill = colors.text % (active && over(box) ? .14f : .07f);
            AeloRPDraw::rounded(box, 10.f, fill, fill);
        };
        button(pick, true);
        button(reset, custom);
        Draw::ellipse(LLRect(pick.mLeft + 8, line + 10, pick.mLeft + 28, line - 10), colors.text % .55f);
        Draw::ellipse(LLRect(pick.mLeft + 9, line + 9, pick.mLeft + 27, line - 9), current);
        write(font("Medium", true), "Edit", pick.mLeft + 35, line, colors.text);
        write(font("Medium", true), "Reset", reset.getCenterX(), line, custom ? colors.text : colors.muted, LLFontGL::HCENTER);
        // Keep the picker unbound so only Select writes through the normal Undo path.
        hit(pick, [this, variable, set]
        {
            mColorPicker->setValue(variable->getValue());
            mColorPicker->setOnSelectCallback([variable, set](LLUICtrl* swatch, const LLSD&)
            {
                const LLSD value = swatch->getValue();
                if (LLColor4(value) != LLColor4(variable->getValue())) set(value);
            });
            mColorPicker->showPicker(false);
        });
        if (custom) hit(reset, [this, variable, set]
        {
            mColorPicker->closeFloaterColorPicker();
            set(variable->getDefault());
        });
        break;
    }
    case Kind::Text:
    {
        const std::string value = variable->getValue().asString();
        write(font("Large", false), e.label, left, cy, colors.text, LLFontGL::LEFT, (right - left) / 3);
        const LLRect field(left + (right - left) / 3 + 10, cy + 16, right, cy - 16);
        if (!(mEdit->getVisible() && mEditing == name))
        {
            AeloRPDraw::rounded(field, 10.f, colors.text % (over(field) ? .1f : .06f), colors.text % (over(field) ? .1f : .06f));
            write(font("Medium", false), value.empty() ? "Click to type" : value, field.mLeft + 12, cy, value.empty() ? colors.muted : colors.text,
                LLFontGL::LEFT, field.getWidth() - 24);
            hit(field, [this, name, account, field] { editText(name, account, field); });
        }
        else if (mEdit->getRect() != field) mEdit->setShape(field);
        break;
    }
    default:
        break;
    }
    return height;
}

S32 LLFloaterAeloSettings::drawCard(const std::string& title, const std::vector<size_t>& list, const LLRect& box, bool measureOnly)
{
    S32 height = 48;
    for (const auto index : list) height += drawEntry(index, 0, 0, 0, true);
    height += 10;
    if (measureOnly) return height;
    const auto colors = AeloRPDraw::colors();
    const LLRect area(box.mLeft, box.mTop, box.mRight, box.mTop - height);
    card(area, colors);
    write(font("Large", true), title, area.mLeft + 20, area.mTop - 26, colors.text, LLFontGL::LEFT, area.getWidth() - 40);
    S32 y = area.mTop - 46;
    for (const auto index : list) y -= drawEntry(index, area.mLeft + 20, area.mRight - 20, y, false);
    return height;
}

// ---- Native editors for what the classic window did in code --------------------------------

S32 LLFloaterAeloSettings::drawColors(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    const S32 rowH = 48;
    const LLRect box(area.mLeft, y, area.mRight, y - 48 - S32(chatColors.size()) * rowH - 10);
    card(box, c);
    write(font("Large", true), "Chat colours", box.mLeft + 20, box.mTop - 26, c.text);
    S32 ry = box.mTop - 46;
    auto& table = LLUIColorTable::instance();
    for (const auto& [name, label] : chatColors)
    {
        const S32 cy = ry - rowH / 2;
        const LLColor4 current = table.getColor(name).get();
        write(font("Large", false), label, box.mLeft + 20, cy, c.text, LLFontGL::LEFT, 200);
        const LLRect swatch(box.mLeft + 230, cy + 13, box.mLeft + 266, cy - 13);
        AeloRPDraw::rounded(swatch, 8.f, current, current);
        ring(swatch, 8.f, 1.f, c.text % .3f);
        S32 x = swatch.mRight + 16;
        for (const auto& choice : palette)
        {
            if (x + 22 > box.mRight - 16) break;
            const LLRect chip(x, cy + 10, x + 20, cy - 10);
            Draw::ellipse(chip, choice);
            if (over(chip)) Draw::ellipse(LLRect(chip.mLeft - 2, chip.mTop + 2, chip.mRight + 2, chip.mBottom - 2), c.text % .2f);
            const std::string key = name;
            const LLColor4 pick(choice.mV[0], choice.mV[1], choice.mV[2], current.mV[3]);
            hit(chip, [this, key, pick]
            {
                auto& colors = LLUIColorTable::instance();
                if (!mColorsBefore.count(key)) mColorsBefore[key] = colors.getColor(key).get().getValue();
                colors.setColor(key, pick);
                colors.saveUserSettings();
            });
            x += 26;
        }
        ry -= rowH;
    }
    return box.getHeight() + 14;
}

S32 LLFloaterAeloSettings::drawPopups(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    struct Popup { std::string label; LLNotificationFormPtr form; };
    std::vector<Popup> popups;
    for (auto it = LLNotifications::instance().templatesBegin(); it != LLNotifications::instance().templatesEnd(); ++it)
    {
        const auto& form = it->second->mForm;
        if (!form || form->getIgnoreType() <= LLNotificationForm::IGNORE_NO) continue;
        std::string label = form->getIgnoreMessage();
        if (label.empty()) label = it->first;
        popups.push_back({label, form});
    }
    std::sort(popups.begin(), popups.end(), [](const Popup& a, const Popup& b) { return LLStringUtil::compareDict(a.label, b.label) < 0; });
    const S32 rowH = 40;
    const LLRect box(area.mLeft, y, area.mRight, y - 74 - S32(popups.size()) * rowH - 10);
    card(box, c);
    write(font("Large", true), "Pop-ups you see", box.mLeft + 20, box.mTop - 26, c.text);
    write(font("Medium", false), "Switch one off and Aelo answers it for you the way you last did.", box.mLeft + 20, box.mTop - 48, c.muted,
        LLFontGL::LEFT, box.getWidth() - 40);
    S32 ry = box.mTop - 70;
    for (const auto& popup : popups)
    {
        const S32 cy = ry - rowH / 2;
        if (cy < area.mBottom - 40 || cy > area.mTop + 40) { ry -= rowH; continue; }
        const bool showing = !popup.form->getIgnored();
        const LLRect row(box.mLeft + 12, ry - 2, box.mRight - 12, ry - rowH + 2);
        if (over(row)) AeloRPDraw::rounded(row, 10.f, c.text % .05f, c.text % .05f);
        write(font("Medium", false), popup.label, box.mLeft + 20, cy, c.text, LLFontGL::LEFT, box.getWidth() - 100);
        AeloRPDraw::toggle(popup.form.get(), LLRect(box.mRight - 64, cy + 13, box.mRight - 20, cy - 13), showing);
        const auto form = popup.form;
        hit(row, [form, showing] { form->setIgnored(showing); });
        ry -= rowH;
    }
    return box.getHeight() + 14;
}

S32 LLFloaterAeloSettings::drawUploads(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    const std::array<std::pair<const char*, const char*>, 5> folders{{{"TextureUploadFolder", "Images"}, {"SoundUploadFolder", "Sounds"},
        {"AnimationUploadFolder", "Animations"}, {"ModelUploadFolder", "Models"}, {"PBRUploadFolder", "Materials"}}};
    const S32 rowH = 40;
    const LLRect box(area.mLeft, y, area.mRight, y - 74 - S32(folders.size()) * rowH - 10);
    card(box, c);
    write(font("Large", true), "Where uploads go", box.mLeft + 20, box.mTop - 26, c.text);
    write(font("Medium", false), "Right-click a folder in your inventory and choose Use as default to change one.", box.mLeft + 20, box.mTop - 48,
        c.muted, LLFontGL::LEFT, box.getWidth() - 40);
    S32 ry = box.mTop - 70;
    for (const auto& [setting, label] : folders)
    {
        const S32 cy = ry - rowH / 2;
        std::string where = "Default folder";
        if (gSavedPerAccountSettings.controlExists(setting))
        {
            const LLUUID id(gSavedPerAccountSettings.getString(setting));
            if (const auto* category = id.notNull() ? gInventory.getCategory(id) : nullptr) where = category->getName();
        }
        write(font("Large", false), label, box.mLeft + 20, cy, c.text, LLFontGL::LEFT, 160);
        write(font("Medium", true), where, box.mRight - 20, cy, c.muted, LLFontGL::RIGHT, box.getWidth() - 200);
        ry -= rowH;
    }
    return box.getHeight() + 14;
}

S32 LLFloaterAeloSettings::drawClickActions(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    auto* keys = dynamic_cast<LLPanelPreferenceControls*>(hosted("panel_preference_controls", "panel_preferences_controls.xml", mKeys));
    const LLRect box(area.mLeft, y, area.mRight, y - 48 - 2 * 52 - 10);
    card(box, c);
    write(font("Large", true), "Clicking in the world", box.mLeft + 20, box.mTop - 26, c.text);
    if (!keys)
    {
        write(font("Medium", false), "Click actions are unavailable right now.", box.mLeft + 20, box.mTop - 70, c.muted);
        return box.getHeight() + 14;
    }
    const bool walkSingle = keys->canKeyBindHandle("walk_to", EMouseClickType::CLICK_LEFT, KEY_NONE, MASK_NONE);
    const bool walkDouble = keys->canKeyBindHandle("walk_to", EMouseClickType::CLICK_DOUBLELEFT, KEY_NONE, MASK_NONE);
    const bool teleportDouble = keys->canKeyBindHandle("teleport_to", EMouseClickType::CLICK_DOUBLELEFT, KEY_NONE, MASK_NONE);
    const S32 single = walkSingle ? 1 : 0, dbl = walkDouble ? 1 : teleportDouble ? 2 : 0;
    const auto apply = [keys](S32 one, S32 two)
    {
        keys->setKeyBind("walk_to", EMouseClickType::CLICK_LEFT, KEY_NONE, MASK_NONE, one == 1);
        keys->setKeyBind("walk_to", EMouseClickType::CLICK_DOUBLELEFT, KEY_NONE, MASK_NONE, two == 1);
        keys->setKeyBind("teleport_to", EMouseClickType::CLICK_DOUBLELEFT, KEY_NONE, MASK_NONE, two == 2);
        keys->updateAndApply();
    };
    const auto row = [&](const char* label, S32 ry, const std::vector<std::pair<const char*, S32>>& options, S32 value, bool first)
    {
        const S32 cy = ry - 26;
        write(font("Large", false), label, box.mLeft + 20, cy, c.text, LLFontGL::LEFT, 200);
        const auto* f = font("Medium", true);
        S32 total = 6;
        for (const auto& o : options) total += f->getWidth(o.first) + 22;
        S32 x = box.mRight - 20 - total;
        AeloRPDraw::rounded(LLRect(x, cy + 15, box.mRight - 20, cy - 15), 11.f, c.text % .07f, c.text % .07f);
        x += 3;
        for (const auto& [text, v] : options)
        {
            const S32 w = f->getWidth(text) + 22;
            const LLRect b(x, cy + 12, x + w, cy - 12);
            if (v == value) AeloRPDraw::rounded(b, 9.f, c.text, c.text);
            write(f, text, b.getCenterX(), cy, v == value ? c.surface : c.text, LLFontGL::HCENTER);
            const S32 pick = v;
            hit(b, [apply, pick, first, single, dbl] { first ? apply(pick, dbl) : apply(single, pick); });
            x += w;
        }
    };
    row("Single click on land", box.mTop - 46, {{"Nothing", 0}, {"Walk there", 1}}, single, true);
    row("Double click on land", box.mTop - 98, {{"Nothing", 0}, {"Walk there", 1}, {"Teleport there", 2}}, dbl, false);
    return box.getHeight() + 14;
}

S32 LLFloaterAeloSettings::drawControls(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    // Tabs: the classic editors, hosted here.
    const std::array<std::pair<const char*, const char*>, 2> tabs{{{"keys", "Keyboard & mouse"}, {"gamepad", "Game controller"}}};
    S32 x = area.mLeft;
    const auto* f = font("Large", true);
    for (const auto& [id, label] : tabs)
    {
        const S32 w = f->getWidth(label) + 28;
        const LLRect b(x, y, x + w, y - 34);
        const bool on = mControlsTab == id;
        AeloRPDraw::rounded(b, 12.f, on ? c.text : c.text % (over(b) ? .1f : .05f), on ? c.text : c.text % (over(b) ? .1f : .05f));
        write(f, label, b.getCenterX(), b.getCenterY(), on ? c.surface : c.text, LLFontGL::HCENTER);
        const std::string tab = id;
        hit(b, [this, tab] { applyHosted(); mControlsTab = tab; });
        x += w + 8;
    }
    y -= 46;
    LLPanel* keys = hosted("panel_preference_controls", "panel_preferences_controls.xml", mKeys);
    LLPanel* pad = hosted("panel_preference_game_control", "panel_preferences_game_control.xml", mGamepad);
    LLPanel* shown = mControlsTab == "keys" ? keys : pad;
    const LLRect frame(area.mLeft, y, area.mRight, area.mBottom);
    card(frame, c);
    for (LLPanel* panel : {keys, pad})
    {
        if (!panel) continue;
        const bool visible = panel == shown;
        if (visible)
        {
            LLRect inner(frame.mLeft + 10, frame.mTop - 10, frame.mRight - 10, frame.mBottom + 10);
            if (panel->getRect() != inner) panel->setShape(inner);
        }
        if (panel->getVisible() != visible) panel->setVisible(visible);
    }
    write(font("Medium", false), "Changes here are saved when you switch tabs or close Settings.", area.mLeft + 300, y + 63, c.muted,
        LLFontGL::LEFT, area.getWidth() - 300);
    return 0;
}

S32 LLFloaterAeloSettings::drawVoiceDevices(const LLRect& area, S32 y)
{
    const auto c = AeloRPDraw::colors();
    LLPanel* panel = hosted("panel_voice_device_settings", "panel_sound_devices.xml", mVoice);
    const S32 height = 250;
    const LLRect box(area.mLeft, y, area.mRight, y - height);
    card(box, c);
    write(font("Large", true), "Microphone and speakers", box.mLeft + 20, box.mTop - 26, c.text);
    if (!panel) return height + 14;
    auto* voice = dynamic_cast<LLPanelVoiceDeviceSettings*>(panel);
    if (voice && !mVoiceReady) { voice->initialize(); mVoiceReady = true; }
    const LLRect inner(box.mLeft + 14, box.mTop - 42, box.mRight - 14, box.mBottom + 8);
    if (panel->getRect() != inner) panel->setShape(inner);
    // Only while its card is fully in view: it draws outside the page clip.
    const bool inView = inner.mTop <= area.mTop + 4 && inner.mBottom >= area.mBottom - 4;
    if (panel->getVisible() != inView) panel->setVisible(inView);
    return height + 14;
}

// ---- Pages ----------------------------------------------------------------------------------------

void LLFloaterAeloSettings::drawSidebar(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    AeloRPDraw::rounded(area, 16.f, c.text % .03f, c.text % .03f);
    S32 y = area.mTop - 30;
    const LLRect logo(area.mLeft + 18, y + 13, area.mLeft + 44, y - 13);
    const bool meridian = meridianSettings();
    if (meridian)
    {
        const auto& p = MeridianPaint::palette();
        LLRect watch(logo);
        watch.stretch(6);
        MeridianPaint::dial(watch,MeridianPaint::seconds());
        write(MeridianPaint::titleFace(28), "Settings", logo.mRight + 13, y, p.ink);
        const S32 minute=llclamp(S32(std::floor(p.hour*60.f+.0005f)),0,1439);
        if (area.getWidth()>=205)
            write(font("Medium",true),llformat("%02d:%02d",minute/60,minute%60),area.mRight-16,y,p.accent,LLFontGL::RIGHT);
    }
    else
    {
        AeloRPDraw::rounded(logo, 8.f, c.accent, c.accent);
        AeloRPDraw::icon("path:c12,12,3|12,3 12,6|12,18 12,21|3,12 6,12|18,12 21,12", LLRect(logo.mLeft + 3, logo.mTop - 3, logo.mRight - 3, logo.mBottom + 3), c.surface, 2.2f);
        write(font("Huge", true), "Settings", logo.mRight + 10, y, c.text);
    }
    y -= 38;
    const LLRect field(area.mLeft + 12, y + 18, area.mRight - 12, y - 18);
    if (mSearch->getRect() != field) mSearch->setShape(field);
    AeloRPDraw::icon("path:c10.5,10.5,6|15,15 20,20", LLRect(field.mLeft + 10, y + 8, field.mLeft + 26, y - 8), c.muted, 1.8f);
    y -= 32;
    const bool searching = !mSearch->getText().empty();
    const S32 rowH = llclamp((area.getHeight() - 200) / S32(sections().size()), 26, 34);
    const LLRect navigation(area.mLeft + 8, y + rowH / 2, area.mRight - 8, area.mBottom + 76);
    mSidebarMaxScroll = llmax(0, S32(sections().size()) * rowH - navigation.getHeight());
    mSidebarScroll = llclamp(mSidebarScroll, 0, mSidebarMaxScroll);
    y += mSidebarScroll;
    {
        LLLocalClipRect clip(navigation);
        for (const auto& section : sections())
        {
            const LLRect row(area.mLeft + 8, y + rowH / 2, area.mRight - 8, y - rowH / 2);
            if (!row.overlaps(navigation)) { y -= rowH; continue; }
            const bool on = !searching && mSection == section.id;
            if (on && meridian)
            {
                AeloRPDraw::rounded(row,rowH*.5f,c.accent,c.accent);
                MeridianPaint::star(row.mRight-10.f,F32(y),4.f,c.surface);
            }
            else if (on) AeloRPDraw::rounded(row, 10.f, c.accent % .18f, c.accent % .18f);
            else if (over(row)) AeloRPDraw::rounded(row, 10.f, c.text % .06f, c.text % .06f);
            const LLColor4 ink = on ? (meridian?c.surface:c.accent) : c.text;
            const LLRect icon(row.mLeft + 10, y + 8, row.mLeft + 26, y - 8);
            if (std::string(section.id) == "renderer") AeloRPDraw::icon(AeloIcons::Icon::Renderer, icon, ink);
            else AeloRPDraw::icon(section.icon, icon, ink, 1.8f);
            write(font("Large", on), section.title, row.mLeft + 36, y, ink, LLFontGL::LEFT, row.getWidth() - 44);
            const std::string id = section.id;
            const LLRect visible(row.mLeft, llmin(row.mTop, navigation.mTop), row.mRight, llmax(row.mBottom, navigation.mBottom));
            hit(visible, [this, id]
            {
                if (mSection == "controls" && id != "controls") applyHosted();
                mSection = id;
                mScroll = 0;
                mSearch->clear();
            });
            y -= rowH;
        }
    }
    scrollBar(navigation, area.mRight - 4, mSidebarMaxScroll, mSidebarScroll, c.text);
    // Footer: changes are live, and undo is one click.
    const LLRect note(area.mLeft + 10, area.mBottom + 62, area.mRight - 10, area.mBottom + 10);
    if (note.mTop < navigation.mBottom)
    {
        AeloRPDraw::rounded(note, 14.f, c.accent % .09f, c.accent % .09f);
        write(font("Medium", false), "Changes save as you make them.", note.mLeft + 14, note.mTop - 16, c.text, LLFontGL::LEFT, note.getWidth() - 28);
        const size_t count = mBefore.size() + mColorsBefore.size();
        const LLRect undoRow(note.mLeft + 8, note.mTop - 28, note.mRight - 8, note.mTop - 50);
        write(font("Medium", true), count ? llformat("Undo %d change%s", S32(count), count == 1 ? "" : "s") : std::string("Nothing to undo yet"),
            undoRow.mLeft + 6, undoRow.getCenterY(), count ? c.accent : c.muted);
        if (count) hit(undoRow, [this] { undo(); });
    }
}

void LLFloaterAeloSettings::drawGraphicsLooks(const LLRect& area, S32& y)
{
    const auto c = AeloRPDraw::colors();
    const auto& looks = AeloLook::presets();
    const std::string current = AeloLook::currentPreset();
    const S32 columns = area.getWidth() > 640 ? 3 : 2, gap = 10;
    const S32 cw = (area.getWidth() - gap * (columns - 1)) / columns, ch = 58;
    static const std::array<std::pair<LLColor4, LLColor4>, 8> swatches{{
        {LLColor4(.56f, .71f, .85f, 1.f), LLColor4(.85f, .76f, .61f, 1.f)},
        {LLColor4(.12f, .23f, .3f, 1.f), LLColor4(.82f, .55f, .3f, 1.f)},
        {LLColor4(.96f, .7f, .35f, 1.f), LLColor4(.54f, .25f, .16f, 1.f)},
        {LLColor4(.17f, .2f, .25f, 1.f), LLColor4(.42f, .48f, .56f, 1.f)},
        {LLColor4(.23f, .29f, .24f, 1.f), LLColor4(.5f, .85f, .64f, 1.f)},
        {LLColor4(.08f, .1f, .2f, 1.f), LLColor4(.62f, .7f, 1.f, 1.f)}, // Ultra (ray traced)
        {LLColor4(.95f, .86f, .8f, 1.f), LLColor4(.36f, .55f, .9f, 1.f)},  // Portrait
        {LLColor4(.27f, .27f, .27f, 1.f), LLColor4(.53f, .53f, .53f, 1.f)}}};
    for (size_t i = 0; i <= looks.size() && i < swatches.size(); ++i)
    {
        const bool custom = i == looks.size();
        const std::string id = custom ? "custom" : looks[i].id;
        const S32 col = S32(i) % columns, row = S32(i) / columns;
        const LLRect box(area.mLeft + col * (cw + gap), y - row * (ch + gap), area.mLeft + col * (cw + gap) + cw, y - row * (ch + gap) - ch);
        const bool on = id == current;
        const LLColor4 face = on ? c.accent % .14f : c.text % (over(box) ? .08f : .045f);
        AeloRPDraw::rounded(box, 14.f, face, face);
        ring(box, 14.f, on ? 2.f : 1.f, on ? c.accent : c.text % .08f);
        const LLRect swatch(box.mLeft + 10, box.mTop - 10, box.mLeft + 48, box.mBottom + 10);
        AeloRPDraw::rounded(swatch, 10.f, swatches[i].first, swatches[i].second);
        write(font("Large", true), custom ? "Custom" : looks[i].name, swatch.mRight + 12, box.getCenterY() + 9, c.text, LLFontGL::LEFT, box.mRight - swatch.mRight - 20);
        write(font("Medium", false), custom ? "Your own mix" : looks[i].detail, swatch.mRight + 12, box.getCenterY() - 10, c.muted, LLFontGL::LEFT, box.mRight - swatch.mRight - 20);
        if (!custom)
            hit(box, [this, id]
            {
                // Everything a look can change, so Undo puts all of it back.
                for (const auto* key : {"AeloRealismSunRays", "AeloRealismAtmosphere", "AeloRealismBounce", "AeloRealismLens", "AeloRealismClarity",
                         "AeloRealismBounceReach", "AeloToneCurve", "AeloEyeAdaptation", "AeloRealismEnabled", "AeloAOStrength",
                         "AeloRayTracing", "AeloRealismFill", "RenderCASSharpness", "RenderQualityPerformance", "RenderGlow",
                         "RenderDepthOfField", "RenderShadowResolutionScale", "AeloStableShadowFilter", "AeloWeatherReflections", "AeloWeatherCloudDetail",
                         "RenderDeferredSSAO", "RenderScreenSpaceReflections", "RenderReflectionProbeDetail", "RenderReflectionProbeLevel",
                         "RenderShadowDetail", "RenderFSAAType", "RenderMirrors", "RenderFarClip", "RenderAvatarMaxNonImpostors",
                         "RenderAvatarMaxComplexity", "RenderAvatarLODFactor", "RenderAvatarPhysicsLODFactor", "RenderVolumeLODFactor",
                         "RenderTreeLODFactor", "RenderFlexTimeFactor", "RenderMaxPartCount", "RenderLocalLightCount", "RenderTerrainDetail",
                         "RenderTransparentWater", "RenderReflectionsEnabled", "RenderAnisotropicLevel", "RenderTonemapType",
                         "RenderDynamicExposureEnabled", "RenderDynamicExposureSpeedTarget"}) remember(key, false);
                AeloLook::applyPreset(id);
            });
    }
    y -= S32((looks.size() + 1 + columns - 1) / columns) * (ch + gap) + 6;
    const auto toggleRow = [&](const char* label, const char* detail, const char* setting, S32 x0, S32 x1)
    {
        const bool on = gSavedSettings.getBOOL(setting);
        write(font("Large", true), label, x0, y + 8, c.text, LLFontGL::LEFT, x1 - x0 - 60);
        write(font("Medium", false), detail, x0, y - 10, c.muted, LLFontGL::LEFT, x1 - x0 - 60);
        AeloRPDraw::toggle(setting, LLRect(x1 - 44, y + 13, x1, y - 13), on);
        const std::string name = setting;
        hit(LLRect(x0 - 6, y + 22, x1 + 6, y - 22), [this, name] { remember(name, false); gSavedSettings.setBOOL(name, !gSavedSettings.getBOOL(name)); });
    };
    const S32 half = area.mLeft + area.getWidth() / 2;
    toggleRow("Realism effects", "Sun rays, atmosphere, bounce, lens and clarity", "AeloRealismEnabled", area.mLeft + 4, half - 16);
    toggleRow("Compare", "Left half of the screen without them", "AeloRealismCompare", half + 16, area.mRight - 4);
    y -= 46;
}

void LLFloaterAeloSettings::drawSection(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    const Section* section = &sections().front();
    for (const auto& s : sections()) if (mSection == s.id) section = &s;
    const std::string id = section->id;
    S32 y = area.mTop + (id == "controls" ? 0 : mScroll);
    if (meridianSettings())
    {
        const auto* serif = MeridianPaint::titleFace(30);
        write(serif,section->title,area.mLeft,y-16,c.text);
        const LLRect stripe(area.mLeft,y,area.mRight-34,y-34);
        if (stripe.getWidth()>220 && stripe.mTop<=area.mTop+32)
        {
            const F32 titleEnd = F32(area.mLeft + serif->getWidth(section->title));
            MeridianPaint::horizon(stripe, 31, titleEnd, F32(stripe.mRight), 1.f, 1.f, MeridianPaint::seconds(), 1.f);
        }
    }
    else write(font("AeloLoginTitle", true), section->title, area.mLeft, y - 16, c.text);
    write(font("Medium", false), section->subtitle, area.mLeft, y - 42, c.muted, LLFontGL::LEFT, area.getWidth());
    y -= 70;
    if (id != "controls")
        for (auto* panel : {mKeys, mGamepad}) if (panel && panel->getVisible()) panel->setVisible(false);
    if (id != "sound" && mVoice && mVoice->getVisible())
    {
        if (auto* voice = dynamic_cast<LLPanelVoiceDeviceSettings*>(mVoice); voice && mVoiceReady) voice->apply();
        mVoice->setVisible(false);
    }
    if (id == "controls") { drawControls(area, y); mMaxScroll = 0; return; }
    if (id == "graphics") drawGraphicsLooks(area, y);
    if (id == "renderer")
    {
        const LLRect status(area.mLeft, y, area.mRight, y - 140);
        card(status, c);
        AeloRPDraw::icon(AeloIcons::Icon::Renderer, LLRect(status.mLeft + 20, y - 20, status.mLeft + 46, y - 46), c.accent);
        write(font("Large", true), "OpenGL \xC2\xB7 Live world", status.mLeft + 58, y - 32, c.text);
        write(font("Medium", false), "Rust renders avatars and captured scenes in a separate preview.", status.mLeft + 20, y - 65, c.text, LLFontGL::LEFT, status.getWidth() - 40);
        write(font("Medium", false), AeloRenderer::paused() ? "Rust is switched off for now while it is rebuilt." :
            AeloRenderer::available() ? "Turn it on below, then capture an avatar, objects or the nearby world." : "Rust preview is not included in this build.",
            status.mLeft + 20, y - 88, c.muted, LLFontGL::LEFT, status.getWidth() - 40);
        write(font("Medium", false), AeloRenderer::paused() ? "The world, avatars and photos all use OpenGL." :
            AeloRenderer::available() ? "Switching it off releases the preview; no restart is needed." : "An experimental build with Rust support is required.",
            status.mLeft + 20, y - 111, c.muted, LLFontGL::LEFT, status.getWidth() - 40);
        y -= 154;
    }
    if (id == "move") y -= drawClickActions(area, y);
    // Cards, two columns when there is room, each card into the shorter column.
    std::vector<std::pair<std::string, std::vector<size_t>>> groups;
    for (size_t i = 0; i < entries().size(); ++i)
    {
        const auto& e = entries()[i];
        if (id != e.section) continue;
        if (!isAction(e) && !control(e.setting, e.account)) continue;
        if (!shownNow(e)) continue;
        auto it = std::find_if(groups.begin(), groups.end(), [&e](const auto& g) { return g.first == e.group; });
        if (it == groups.end()) groups.push_back({e.group, {i}});
        else it->second.push_back(i);
    }
    const S32 columns = id != "renderer" && area.getWidth() >= 700 ? 2 : 1, gap = 14;
    const S32 width = (area.getWidth() - gap * (columns - 1)) / columns;
    std::array<S32, 2> tops{y, y};
    for (const auto& [title, list] : groups)
    {
        const S32 col = columns == 2 && tops[1] > tops[0] ? 1 : 0;
        const LLRect box(area.mLeft + col * (width + gap), tops[col], area.mLeft + col * (width + gap) + width, 0);
        tops[col] -= drawCard(title, list, box, false) + gap;
    }
    y = llmin(tops[0], tops[1]);
    if (id == "colors") y -= drawColors(area, y);
    if (id == "notifications") y -= drawPopups(area, y);
    if (id == "inventory") y -= drawUploads(area, y);
    if (id == "sound") y -= drawVoiceDevices(area, y);
    mMaxScroll = llmax(0, (area.mTop + mScroll) - y - area.getHeight() + 20);
}

void LLFloaterAeloSettings::drawSearch(const LLRect& area)
{
    const auto c = AeloRPDraw::colors();
    for (auto* panel : {mKeys, mGamepad, mVoice}) if (panel && panel->getVisible()) panel->setVisible(false);
    const std::string query = lower(mSearch->getText());
    S32 y = area.mTop + mScroll;
    std::vector<std::pair<std::string, std::vector<size_t>>> groups;
    std::set<std::string> shown;
    for (size_t i = 0; i < entries().size(); ++i)
    {
        const auto& e = entries()[i];
        if (!isAction(e) && !control(e.setting, e.account)) continue;
        if (!shownNow(e)) continue;
        std::string section;
        for (const auto& s : sections()) if (std::string(s.id) == e.section) section = s.title;
        const std::string hay = lower(std::string(e.label) + " " + e.detail + " " + e.group + " " + section + " " + e.setting);
        if (hay.find(query) == std::string::npos) continue;
        shown.insert(e.setting);
        const std::string title = section + " \xC2\xB7 " + e.group;
        auto it = std::find_if(groups.begin(), groups.end(), [&title](const auto& g) { return g.first == title; });
        if (it == groups.end()) groups.push_back({title, {i}});
        else it->second.push_back(i);
    }
    for (const auto& [title, list] : groups)
        y -= drawCard(title, list, LLRect(area.mLeft, y, area.mRight, 0), false) + 14;

    // Then every other setting the viewer has, by name or description.
    struct Finder final : public LLControlGroup::ApplyFunctor
    {
        std::string query;
        bool account = false;
        const std::set<std::string>* skip = nullptr;
        std::vector<std::tuple<std::string, LLControlVariable*, bool>> found;
        void apply(const std::string& name, LLControlVariable* variable) override
        {
            if (found.size() >= 40 || !variable || variable->isHiddenFromSettingsEditor() || skip->count(name)) return;
            if (lower(name).find(query) != std::string::npos || lower(variable->getComment()).find(query) != std::string::npos)
                found.emplace_back(name, variable, account);
        }
    } finder;
    finder.query = query;
    finder.skip = &shown;
    gSavedSettings.applyToAll(&finder);
    finder.account = true;
    gSavedPerAccountSettings.applyToAll(&finder);
    if (!finder.found.empty())
    {
        write(font("Medium", true), "ALL OTHER SETTINGS", area.mLeft, y - 12, c.muted);
        y -= 30;
        for (const auto& [name, variable, account] : finder.found)
        {
            const LLRect row(area.mLeft, y, area.mRight, y - 50);
            AeloRPDraw::rounded(row, 12.f, c.text % (over(row) ? .06f : .03f), c.text % (over(row) ? .06f : .03f));
            write(font("Large", false), name, row.mLeft + 16, row.getCenterY() + 9, c.text, LLFontGL::LEFT, row.getWidth() - 240);
            write(font("Medium", false), variable->getComment(), row.mLeft + 16, row.getCenterY() - 10, c.muted, LLFontGL::LEFT, row.getWidth() - 240);
            const std::string key = name;
            const bool inAccount = account;
            const S32 cy = row.getCenterY();
            if (variable->isType(TYPE_BOOLEAN))
            {
                const bool on = variable->getValue().asBoolean();
                AeloRPDraw::toggle(variable, LLRect(row.mRight - 60, cy + 13, row.mRight - 16, cy - 13), on);
                hit(row, [this, key, inAccount, on]
                {
                    remember(key, inAccount);
                    if (auto v = control(key, inAccount)) v->setValue(LLSD(!on));
                    changed(key);
                });
            }
            else if (variable->isType(TYPE_F32) || variable->isType(TYPE_S32) || variable->isType(TYPE_U32))
            {
                const bool real = variable->isType(TYPE_F32);
                const F64 value = variable->getValue().asReal();
                const LLRect minus(row.mRight - 156, cy + 14, row.mRight - 128, cy - 14), plus(row.mRight - 44, cy + 14, row.mRight - 16, cy - 14);
                write(font("Medium", true), real ? llformat("%.3g", value) : llformat("%lld", (long long)std::llround(value)),
                    (minus.mRight + plus.mLeft) / 2, cy, c.text, LLFontGL::HCENTER, 80);
                for (const auto& [box, sign] : {std::make_pair(minus, -1), std::make_pair(plus, 1)})
                {
                    Draw::ellipse(box, c.text % (over(box) ? .16f : .08f));
                    AeloRPDraw::icon(sign < 0 ? "path:7,12 17,12" : "path:7,12 17,12|12,7 12,17", LLRect(box.mLeft + 6, box.mTop - 6, box.mRight - 6, box.mBottom + 6), c.text, 2.f);
                    const S32 direction = sign;
                    hit(box, [this, key, inAccount, real, value, direction]
                    {
                        remember(key, inAccount);
                        const F64 step = real ? llmax(.01, std::abs(value) * .1) : 1.;
                        F64 next = value + direction * step;
                        if (auto v = control(key, inAccount))
                        {
                            if (v->isType(TYPE_U32)) next = llmax(0., next);
                            v->setValue(real ? LLSD(next) : LLSD(S32(std::llround(next))));
                        }
                        changed(key);
                    });
                }
            }
            else if (variable->isType(TYPE_STRING))
            {
                const LLRect field(row.mRight - 220, cy + 15, row.mRight - 16, cy - 15);
                if (!(mEdit->getVisible() && mEditing == key))
                {
                    AeloRPDraw::rounded(field, 10.f, c.text % (over(field) ? .1f : .06f), c.text % (over(field) ? .1f : .06f));
                    write(font("Medium", false), variable->getValue().asString(), field.mLeft + 10, cy, c.text, LLFontGL::LEFT, field.getWidth() - 20);
                    hit(field, [this, key, inAccount, field] { editText(key, inAccount, field); });
                }
            }
            else
                write(font("Medium", false), variable->getValue().asString(), row.mRight - 16, cy, c.muted, LLFontGL::RIGHT, 200);
            y -= 56;
        }
    }
    if (groups.empty() && finder.found.empty())
        write(font("Large", false), "No setting matches that. Try another word.", area.getCenterX(), area.mTop - 60, c.muted, LLFontGL::HCENTER);
    mMaxScroll = llmax(0, (area.mTop + mScroll) - y - area.getHeight() + 20);
}

void LLFloaterAeloSettings::draw()
{
    clearScrollBars();
    // Minimized, only the title bar shows; the custom painting would spill out of it.
    if (isMinimized()) { mHits.clear(); LLFloater::draw(); return; }
    mHits.clear();
    const auto c = AeloRPDraw::colors();
    const S32 W = getRect().getWidth(), H = getRect().getHeight();
    AeloRPDraw::window(this, 18.f);
    AeloCloseKey::hide(this);
    {
        const LLRect exit(W - 46, H - 16, W - 18, H - 44);
        if (over(exit)) Draw::ellipse(exit, c.text % .12f);
        AeloRPDraw::icon("path:7,7 17,17|17,7 7,17", LLRect(exit.mLeft + 6, exit.mTop - 6, exit.mRight - 6, exit.mBottom + 6), over(exit) ? c.text : c.muted, 2.f);
        hit(exit, [this] { closeFloater(); });
    }
    drawSidebar(LLRect(10, H - 10, 10 + sidebarWidth, 10));
    const LLRect content(sidebarWidth + 36, H - 26, W - 30, 16);
    {
        LLLocalClipRect clip(LLRect(content.mLeft - 10, content.mTop + 10, content.mRight + 14, content.mBottom - 6));
        if (!mSearch->getText().empty()) drawSearch(content);
        else drawSection(content);
    }
    mScroll = llclamp(mScroll, 0, mMaxScroll);
    LLRect track = content;
    track.mTop = llmin(track.mTop, H - 56);
    scrollBar(track, content.mRight + 16, mMaxScroll, mScroll, c.text);
    // The text box follows its row; hide it when the row scrolled away.
    if (mEdit->getVisible() && !content.overlaps(mEdit->getRect())) mEdit->onCommit();
    if (!mToast.empty() && secondsNow() < mToastUntil)
    {
        const auto* f = font("Medium", true);
        const S32 w = f->getWidth(mToast) + 32;
        const LLRect box(content.getCenterX() - w / 2, 54, content.getCenterX() + w / 2, 24);
        AeloRPDraw::rounded(box, 15.f, c.text % .92f, c.text % .92f);
        write(f, mToast, box.getCenterX(), box.getCenterY(), c.surface, LLFontGL::HCENTER);
    }
    LLFloater::draw();
}

std::vector<AeloSettingsMatch> aeloSearchSettings(const std::string& query, size_t limit)
{
    std::vector<AeloSettingsMatch> found;
    std::string wanted = query;
    LLStringUtil::toLower(wanted);
    if (wanted.size() < 2) return found;
    const auto has = [&wanted](const char* text)
    {
        if (!text) return false;
        std::string value = text;
        LLStringUtil::toLower(value);
        return value.find(wanted) != std::string::npos;
    };
    for (const auto& entry : entries())
    {
        if (found.size() >= limit) break;
        if (has(entry.label) || has(entry.detail) || has(entry.group))
            found.push_back({entry.label ? entry.label : "", entry.group ? entry.group : "", entry.section ? entry.section : ""});
    }
    return found;
}

