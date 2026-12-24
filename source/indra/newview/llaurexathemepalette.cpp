/** Resolve native theme tokens. All manifest I/O runs on General. */
#include "llviewerprecompiledheaders.h"
#include "llaurexathemepalette.h"
#include "llaelomeridianclock.h"
#include "llagent.h"
#include "llenvironment.h"
#include <ctime>
#include "llaurexatheme.h"
#include "llaelohudpack.h"
#include "llaelonativepremiumloader.h"
#include "llaurexarp.h"
#include "llaurexaprofiledraw.h"
#include "llaurexaglass.h"
#include "llaeloappearance.h"
#include "llaelocursors.h"
#include "llviewercontrol.h"
#include "lluicolortable.h"
#include "lldir.h"
#include "workqueue.h"
#include <cmath>
#if LL_WINDOWS
#include "llwin32headers.h"
#elif LL_DARWIN
unsigned aeloSystemAppearance();
#endif
namespace {
AurexaThemePalette::Palette palette;LLSD manifests;bool loaded=false,pending=false;
enum SystemAppearance : unsigned { Dark = 1, LessMotion = 2, LessTransparency = 4, MoreContrast = 8 };
unsigned systemAppearance = Dark;
F64 nextEnvironmentCheck = 0.;

bool containsCompass(const LLRect& bounds, S32 mouseX, S32 mouseY)
{
    if (!bounds.pointInRect(mouseX, mouseY) || bounds.isEmpty()) return false;
    if(AeloNativePremium::find(AurexaGlass::premiumStyle()))return true;
    const auto* pack = AeloHudPack::active();
    const auto& design = pack ? pack->compass : *palette.compass;
    const F32 x = 100.f * (mouseX - bounds.mLeft) / bounds.getWidth();
    const F32 depth = 100.f * (bounds.mTop - mouseY) / bounds.getHeight();
    return depth >= RPCompassStyle::depthAt(design, design.roof, x) &&
        depth <= RPCompassStyle::depthAt(design, design.floor, x);
}

void readEnvironment()
{
#if LL_WINDOWS
    DWORD light = 0, size = sizeof(light);
    const LSTATUS result = RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"AppsUseLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &size);
    systemAppearance = result == ERROR_SUCCESS && light ? 0u : Dark;
    BOOL animations = TRUE;
    if (SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION, 0, &animations, 0) && !animations)
        systemAppearance |= LessMotion;
    HIGHCONTRASTW contrast{};
    contrast.cbSize = sizeof(contrast);
    if (SystemParametersInfoW(SPI_GETHIGHCONTRAST, sizeof(contrast), &contrast, 0) && (contrast.dwFlags & HCF_HIGHCONTRASTON))
        systemAppearance |= LessTransparency | MoreContrast;
    DWORD transparency = 1;
    size = sizeof(transparency);
    if (RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"EnableTransparency", RRF_RT_REG_DWORD, nullptr, &transparency, &size) == ERROR_SUCCESS && !transparency)
        systemAppearance |= LessTransparency;
#elif LL_DARWIN
    systemAppearance = aeloSystemAppearance();
#endif
}

void color(const LLSD& value,LLColor4& out){
 if(!value.isArray()||value.size()!=4)return;
 for(int i=0;i<4;++i)if(!value[i].isReal()&&!value[i].isInteger())return;
 for(int i=0;i<4;++i)if(!std::isfinite(value[i].asReal())||value[i].asReal()<0||value[i].asReal()>1)return;
 for(int i=0;i<4;++i)out.mV[i]=F32(value[i].asReal());
}
constexpr std::array<std::string_view, 5> buttonFamilies{"arcane", "holo", "soft_orb", "carbon", "paper_ink"};
constexpr std::array<std::string_view, 10> buttonShapes{
        "round", "capsule", "bevel", "blade", "shield", "ticket", "step", "stamp", "square", "oval"};

void validateThemeTokens(const LLSD& themes)
{
    for (const auto& design : AeloAppearance::collectionThemes)
    {
        const auto id = std::string(design.id);
        const auto theme = themes[id];
        const auto need = [&id](bool valid, const char* token) {
            if (!valid) LL_WARNS("AeloTheme") << id << ": missing or invalid " << token << LL_ENDL;
        };
        need(theme["id"].asString() == id && theme["premium"].asBoolean(), "premium theme identity");
        const auto palette = theme["palette"];
        for (const char* token : {"surface", "frame", "text", "accent"})
        {
            const auto value = palette[token];
            bool valid = value.isArray() && value.size() == 4;
            for (S32 i = 0; valid && i < 4; ++i)
                valid = (value[i].isReal() || value[i].isInteger()) && std::isfinite(value[i].asReal()) &&
                    value[i].asReal() >= 0. && value[i].asReal() <= 1.;
            need(valid, token);
        }
        const auto buttons = theme["button_style"];
        need(std::find(buttonFamilies.begin(), buttonFamilies.end(), buttons["family"].asString()) != buttonFamilies.end(),
            "button_style.family");
        need(std::find(buttonShapes.begin(), buttonShapes.end(), buttons["shape"].asString()) != buttonShapes.end(),
            "button_style.shape");
        need(buttons["detail"].isInteger() && buttons["detail"].asInteger() >= 0 &&
            buttons["detail"].asInteger() <= 8, "button_style.detail");
        need(!theme["login"]["poster"].asString().empty(), "login.poster");
        need(!theme["hud"]["frame_style"].asString().empty(), "hud.frame_style");
    }
}

U32 resolvedButtonStyle(const LLSD& theme)
{
    const auto& style = theme["button_style"];
    const auto familyName = style["family"].asString(), shapeName = style["shape"].asString();
    const auto family = std::find(buttonFamilies.begin(), buttonFamilies.end(), familyName);
    const auto shape = std::find(buttonShapes.begin(), buttonShapes.end(), shapeName);
    const U32 familyCode = family == buttonFamilies.end() ? U32(AurexaGlass::ButtonFamily::Carbon) :
        U32(family - buttonFamilies.begin() + 1);
    const U32 shapeCode = shape == buttonShapes.end() ? U32(AurexaProfileDraw::Shape::Bevel) :
        U32(shape - buttonShapes.begin());
    const U32 detail = U32(llclamp(style["detail"].asInteger(), 0, 8));
    const U32 motion = theme["premium"].asBoolean() ? 1u << 12 : 0u;
    return familyCode | (shapeCode << 4) | (detail << 8) | motion;
}
void ensure(){
 if(loaded||pending)return;
 auto main=LL::WorkQueue::getInstance("mainloop"),worker=LL::WorkQueue::getInstance("General");if(!main||!worker)return;
 const auto path=gDirUtilp->getExpandedFilename(LL_PATH_APP_SETTINGS,"aurexa_theme_manifests.json");pending=true;
 if(!main->postTo(worker,[path](){return AurexaRP::readJSON(path,512*1024);},[](const LLSD& data){
    pending=false;
    loaded=true;
    if(data["schema_version"].asInteger()==1&&data["themes"].isMap())manifests=data["themes"];
    validateThemeTokens(manifests);
    AurexaThemePalette::refresh();
 }))pending=false;
}
// Update only the live paints. Retain layout, font and manifest settings as
// the dial moves, and leave each LLUIColor bound to its original table entry.
template<class Paint>
void publishMovingPalette(const Paint& p, bool light, const LLColor4& accent)
{
    auto& shared = AeloAppearance::tokens;
    shared.dark = !light;
    shared.surface = palette.surface = p.face;
    shared.ink = palette.text = p.ink;
    shared.muted = palette.muted = p.muted;
    shared.accent = palette.accent = accent;
    shared.edge = palette.frame = p.rule;
    shared.onAccent = p.face;
    auto& colors = LLUIColorTable::instance();
    colors.setColor("AurexaControl",p.raised);
    colors.setColor("AurexaText",p.ink);
    colors.setColor("AurexaMuted",p.muted);
    colors.setColor("AurexaSelected",accent);
    colors.setColor("AurexaSelectedInk",p.face);
    colors.setColor("AurexaFocus",accent);
    colors.setColor("InventoryMouseOverColor",accent % .12f);
    colors.setColor("InventoryFocusOutlineColor",accent);
    colors.setColor("AurexaOrbitSurface",p.face);
    colors.setColor("AurexaOrbitFrame",p.rule);
    colors.setColor("AurexaOrbitText",p.ink);
    colors.setColor("AurexaOrbitAccent",accent);
}
void publishMeridian()
{
    const auto& p = AeloNativePremium::Meridian::palette();
    publishMovingPalette(p, p.light, p.accent);
}

LLColor4 cleanPigment(LLColor4 value)
{
    for (S32 i = 0; i < 3; ++i)
    {
        if (!std::isfinite(value.mV[i])) return AeloAppearance::rgb(0x981D34);
        value.mV[i] = llclamp(value.mV[i], 0.f, 1.f);
    }
    value.mV[3] = 1.f;
    return value;
}
struct ChromaTransition
{
    LLColor4 from, to;
    F64 start = 0.;
    bool active = false;
};
ChromaTransition chromaTransition;

void updateChroma()
{
    using namespace AeloAppearance;
    auto& change = chromaTransition;
    if (!change.active) return;
    const bool motion = AeloNativePremium::SignatureFinish::worldMotion && tokens.premiumMotion &&
        !tokens.reduceMotion && gFocusMgr.getAppHasFocus();
    const F32 u = motion ? llclamp(F32((LLFrameTimer::getTotalSeconds() - change.start) / .48), 0.f, 1.f) : 1.f;
    change.active = u < 1.f;
    chromaPigment = change.active ? AurexaProfileDraw::mix(change.from,change.to,u*u*(3.f-2.f*u)) : change.to;
    const auto page = AeloNativePremium::SignatureFinish::paper("chroma");
    publishMovingPalette(page, false, chromaAccent());
    premiumArtPainted = true;
}
}
#include "llaelomeridianclock.inc"

std::string AurexaThemePalette::key(){
 if(!AurexaGlass::previewTheme.empty())return AurexaGlass::previewTheme;
 const auto decorative=AurexaGlass::decorativeStyle();if(!decorative.empty())return decorative;
 if(const auto mockup=AurexaGlass::mockupStyle();!mockup.empty())return mockup;
 if(gSavedSettings.getBOOL("AurexaWhiteMatte"))return "white_matte";
 if(!gSavedSettings.getBOOL("AurexaDashboardTheme")&&!gSavedSettings.getBOOL("AurexaGlassTheme"))return "modern";
 if(gSavedSettings.getBOOL("AurexaGlassTheme"))return "glass";
 return "dashboard";
}
void AurexaThemePalette::updateEnvironment()
{
    // Shop activation and Try mode can change the live presentation between
    // palette refreshes. Follow theme tracks that presentation immediately.
    const auto liveTheme=key();
    AeloMeridianClock::update(AeloNativePremium::isMeridian(liveTheme) && !AurexaGlass::drawPackSurface);
    static LLCachedControl<bool> riftMotion(gSavedSettings,"AeloRiftMotion",true);
    static LLCachedControl<bool> cardMotion(gSavedSettings,"AeloWildCardMotion",true);
    AeloNativePremium::SignatureFinish::riftMotion=riftMotion;
    AeloNativePremium::SignatureFinish::cardMotion=cardMotion;
    static LLCachedControl<bool> graffitiMotion(gSavedSettings,"AeloGraffitiMotion",true);
    static LLCachedControl<bool> switchboardMotion(gSavedSettings,"AeloSwitchboardMotion",true);
    static LLCachedControl<bool> papercraftMotion(gSavedSettings,"AeloPapercraftMotion",true);
    static LLCachedControl<bool> ghostlightMotion(gSavedSettings,"AeloGhostlightMotion",true);
    static LLCachedControl<bool> typesetMotion(gSavedSettings,"AeloTypesetMotion",true);
    static LLCachedControl<bool> driftMotion(gSavedSettings,"AeloDriftMotion",true);
    static LLCachedControl<bool> frequencyMotion(gSavedSettings,"AeloFrequencyMotion",true);
    static LLCachedControl<bool> murmurMotion(gSavedSettings,"AeloMurmurMotion",true);
    static LLCachedControl<bool> thornMotion(gSavedSettings,"AeloThornMotion",true);
    static LLCachedControl<bool> vesperMotion(gSavedSettings,"AeloVesperMotion",true);
    static LLCachedControl<bool> seamMotion(gSavedSettings,"AeloSeamMotion",true);
    static LLCachedControl<bool> voidMotion(gSavedSettings,"AeloVoidMotion",true);
    static LLCachedControl<bool> paradoxMotion(gSavedSettings,"AeloParadoxMotion",true);
    static LLCachedControl<bool> monoMotion(gSavedSettings,"AeloMonoMotion",true);
    static LLCachedControl<bool> chromaMotion(gSavedSettings,"AeloChromaMotion",true);
    AeloNativePremium::SignatureFinish::worldMotion =
        liveTheme=="graffiti" ? bool(graffitiMotion) :
        liveTheme=="switchboard" ? bool(switchboardMotion) :
        liveTheme=="papercraft" ? bool(papercraftMotion) :
        liveTheme=="ghostlight" ? bool(ghostlightMotion) :
        liveTheme=="typeset" ? bool(typesetMotion) :
        liveTheme=="drift" ? bool(driftMotion) :
        liveTheme=="frequency" ? bool(frequencyMotion) :
        liveTheme=="murmur" ? bool(murmurMotion) :
        liveTheme=="thorn" ? bool(thornMotion) :
        liveTheme=="vesper" ? bool(vesperMotion) :
        liveTheme=="seam" ? bool(seamMotion) :
        liveTheme=="void" ? bool(voidMotion) :
        liveTheme=="paradox" ? bool(paradoxMotion) :
        liveTheme=="mono" ? bool(monoMotion) :
        liveTheme=="chroma" ? bool(chromaMotion) :
        true;
    static std::string previousTheme;
    if(previousTheme!=liveTheme){previousTheme=liveTheme;refresh();}
    if(liveTheme=="chroma" && !AurexaGlass::drawPackSurface)updateChroma();
    else chromaTransition.active=false;
    const auto livePack=AeloHudPack::activeId();
    AeloCursors::style=AeloCursors::select(gSavedSettings.getS32("AeloCursorStyle"),
        AeloHudPack::remoteCollection(livePack)?livePack:std::string_view(liveTheme));
    static LLCachedControl<F32> cursorScale(gSavedSettings,"AeloCursorScale",1.f);
    AeloCursors::scale=cursorScale;
    AeloNativePremium::update();
    const auto pack = AeloHudPack::artworkRevision();
    static unsigned previousPack = 0;
    if (previousPack != pack)
    {
        previousPack = pack;
        refresh();
    }
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (nextEnvironmentCheck > now) return;
    nextEnvironmentCheck = now + 2.;
    const unsigned previous = systemAppearance;
    readEnvironment();
    if (previous != systemAppearance) refresh();
}

void AurexaThemePalette::useStandardLook(const std::string& theme)
{
    const auto corners = AeloStandard::Corners(llclamp(gSavedSettings.getS32("AeloWindowCorners"), 0, 2));
    AeloStandard::look = AeloStandard::forTheme(theme, AurexaTheme::accentFor(theme), corners);
}

void AurexaThemePalette::setWildCardDark(bool dark)
{
    gSavedSettings.setBOOL("AeloWildCardDark",dark);
    refresh();
}

void AurexaThemePalette::setTypesetPaper(bool paper)
{
    gSavedSettings.setBOOL("AeloTypesetPaper",paper);
    refresh();
}

void AurexaThemePalette::setMonoFinish(S32 finish)
{
    if (key() != "mono" || AurexaGlass::drawPackSurface) return;
    gSavedSettings.setS32("AeloMonoFinish",llclamp(finish,0,2));
    refresh();
}

LLColor4 AurexaThemePalette::chromaColor()
{
    return cleanPigment(gSavedSettings.getColor4("AeloChromaColor"));
}

void AurexaThemePalette::setChromaColor(const LLColor4& color)
{
    // Style Match only recolors the current presentation. It never equips
    // a theme or changes the shop's preview clock or ownership state.
    if (key() != "chroma" || AurexaGlass::drawPackSurface) return;
    const LLColor4 target = cleanPigment(color);
    if (target == chromaColor()) return;
    chromaTransition = {AeloAppearance::chromaPigment, target, LLFrameTimer::getTotalSeconds(), true};
    gSavedSettings.setColor4("AeloChromaColor", target);
    updateChroma();
}

void AurexaThemePalette::refresh(){
 using namespace AeloAppearance;
 ensure();
 if (nextEnvironmentCheck == 0.)
 {
     readEnvironment();
     nextEnvironmentCheck = LLFrameTimer::getTotalSeconds() + 2.;
 }
 wildCardDark=gSavedSettings.getBOOL("AeloWildCardDark");
 typesetPaper=gSavedSettings.getBOOL("AeloTypesetPaper");
 monoFinish=llclamp(gSavedSettings.getS32("AeloMonoFinish"),0,2);
 Palette next;const auto theme=key();const auto entry=manifests[theme];const auto tokens=entry["palette"];
 if(theme=="chroma" && !chromaTransition.active)chromaPigment=chromaColor();
 next.compass=&RPCompassStyle::forTheme(theme);
 next.compassAnimated=entry["premium"].asBoolean();
  next.surface=LLUIColorTable::instance().getColor("AurexaControl").get();next.accent=LLUIColorTable::instance().getColor("AurexaSelected").get();next.text=LLUIColorTable::instance().getColor("AurexaText").get();next.muted=LLUIColorTable::instance().getColor("AurexaMuted").get();
 const auto control=next.surface;
 color(tokens["surface"],next.surface);color(tokens["frame"],next.frame);
 color(tokens["text"],next.text);color(tokens["muted"],next.muted);color(tokens["accent"],next.accent);
 const bool premium=!AurexaGlass::premiumStyle().empty();
 AeloAtelier::active=premium?AeloAtelier::find(theme):nullptr;
 if(premium)
 {
     if(!AeloAtelier::active)next.surface=AurexaProfileDraw::mix(next.surface,control,.35f);
 }
 else
 {
     // Use the same colours on Orbit and Halo as on the native windows.
     AurexaThemePalette::useStandardLook(theme);
     const auto& look=AeloStandard::look;
     next.surface=look.surface;next.frame=AurexaProfileDraw::mix(look.line,look.rim,.5f);
     next.text=look.ink;next.muted=look.muted;next.accent=look.accent;
 }
 const char* names[]={"health","food","hygiene","sanity"};for(int i=0;i<4;++i)color(tokens[names[i]],next.fills[i]);
 if((tokens["gloss"].isReal()||tokens["gloss"].isInteger())&&std::isfinite(tokens["gloss"].asReal()))next.gloss=F32(std::clamp(tokens["gloss"].asReal(),0.,1.));
 const auto font=tokens["font"].asString();if(font=="SansSerif"||font=="Monospace"||font=="AurexaGothic"||font=="AurexaCafe")next.font=font;
 const auto style=entry["hud"]["frame_style"].asString();if(style=="organic"||style=="glossy"||style=="block")next.frameStyle=style;
 const auto fill=entry["hud"]["fill_style"].asString();if(fill=="smooth"||fill=="segmented"||fill=="angled")next.fillStyle=fill;
 const bool signatureFace=premium && AeloNativePremium::customFinish(theme);
 if(signatureFace)
 {
     const auto page=AeloNativePremium::SignatureFinish::paper(theme);
     next.surface=page.face; next.text=page.ink; next.muted=page.muted;
     next.frame=page.rule; next.accent=AeloNativePremium::SignatureFinish::accent(page);
 }
 palette=next;
 AeloAppearance::compassHit = containsCompass;
 auto& shared = AeloAppearance::tokens;
 shared.glassBackdrop = !premium && (AeloStandard::look.glass || AeloStandard::win());
 shared.dark = premium ? !AurexaGlass::lightSurface() : AeloStandard::look.dark;
 if(signatureFace)shared.dark=!AurexaPremium::light(theme);
 if(AeloAtelier::active)shared.dark=!AeloAtelier::active->light;
 shared.reduceMotion = gSavedSettings.getBOOL("AurexaReducedMotion") || (systemAppearance & LessMotion) != 0;
 shared.reduceTransparency = gSavedSettings.getBOOL("AeloAppearanceLessTransparency") || (systemAppearance & LessTransparency);
 shared.increaseContrast = gSavedSettings.getBOOL("AeloAppearanceMoreContrast") || (systemAppearance & MoreContrast);
 shared.adaptive = gSavedSettings.getBOOL("AeloAppearanceAdaptive");
 shared.premium = !AurexaGlass::premiumStyle().empty();
 shared.premiumMotion = gSavedSettings.getBOOL("AurexaPremiumMotion");
 shared.surface = palette.surface;
 shared.ink = palette.text;
 shared.muted = palette.muted;
 shared.accent = palette.accent;
 shared.edge = palette.frame;
 if (const auto* art = AeloHudPack::active(); art && AurexaGlass::drawPackSurface)
 {
     shared.glassBackdrop = false;
     shared.dark = luminance(art->surface) < luminance(art->text);
     shared.surface = art->surface;
     shared.ink = art->text;
     shared.muted = AurexaProfileDraw::mix(art->text, art->surface, .30f);
     shared.accent = art->accent;
     shared.edge = art->edge;
 }
 shared.onAccent = contrast(LLColor4::white, shared.accent) > contrast(LLColor4::black, shared.accent)
     ? LLColor4::white : LLColor4::black;
 const auto* premiumDesign = findTheme(collectionThemes, theme);
 AeloPixelBlush::active = theme == "pixel_blush";
 AeloEditorial::active = theme == "contact_sheet";
 AeloCrafted::active = AeloCrafted::theme(theme);
 AeloReference::active = AeloReference::find(theme);
 AeloReferenceHeader::active = AeloReferenceHeader::find(theme);
 AeloReferenceHeader::animateContent = AeloReferenceHeader::active && shared.premiumMotion && !shared.reduceMotion && gFocusMgr.getAppHasFocus();
 AeloReference::animateContent = AeloReference::enabled() && shared.premiumMotion && !shared.reduceMotion && gFocusMgr.getAppHasFocus();
 AeloCrafted::animateContent = AeloCrafted::enabled() && shared.premiumMotion && !shared.reduceMotion && gFocusMgr.getAppHasFocus();
 AeloEditorial::animateContent = AeloEditorial::active && shared.premiumMotion && !shared.reduceMotion && gFocusMgr.getAppHasFocus();
 AeloPixelBlush::animateContent = AeloPixelBlush::active && shared.premiumMotion && !shared.reduceMotion && gFocusMgr.getAppHasFocus();
 const auto& base = premiumDesign ? *premiumDesign : standardTheme(theme);
 shared.radius = premium ? base.radius : AeloStandard::look.radius;
 shared.finish = base.finish;
 shared.themeShape = base.shape;
 shared.motif = base.motif;
 shared.shape = Shape(llclamp(gSavedSettings.getS32("AeloAppearanceShape"), 0, 3));
 const auto pack = AeloHudPack::activeId();
 AeloCursors::style = AeloCursors::select(gSavedSettings.getS32("AeloCursorStyle"),
     AeloHudPack::remoteCollection(pack) ? pack : std::string_view(theme));
 auto& colors = LLUIColorTable::instance();
 if((signatureFace || AeloAtelier::active) && !AurexaGlass::drawPackSurface)
 {
     colors.setColor("AurexaControl",palette.surface);
     colors.setColor("AurexaText",palette.text);
     colors.setColor("AurexaMuted",palette.muted);
     colors.setColor("AurexaSelected",AeloAtelier::active?AeloAppearance::rgb(AeloAtelier::active->primary):palette.accent);
     colors.setColor("AurexaSelectedInk",AeloAtelier::active?AeloAppearance::rgb(AeloAtelier::active->onPrimary):palette.surface);
     colors.setColor("AurexaFocus",palette.accent);
     colors.setColor("InventoryMouseOverColor",palette.accent % .12f);
     colors.setColor("InventoryFocusOutlineColor",palette.accent);
 }
 colors.setColor("AurexaOrbitSurface", palette.surface);
 colors.setColor("AurexaOrbitFrame", palette.frame);
 colors.setColor("AurexaOrbitText", palette.text);
 colors.setColor("AurexaOrbitAccent", palette.accent);
 if (AeloNativePremium::isMeridian(theme) && !AurexaGlass::drawPackSurface) publishMeridian();
 const U32 styleCode = resolvedButtonStyle(entry);
 if (gSavedSettings.getU32("AurexaResolvedButtonStyle") != styleCode)
     gSavedSettings.setU32("AurexaResolvedButtonStyle", styleCode);
}
const AurexaThemePalette::Palette& AurexaThemePalette::current(){ensure();return palette;}
LLSD AurexaThemePalette::login(){ensure();return manifests[key()]["login"];}
