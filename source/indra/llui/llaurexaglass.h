/** Shared Aelo glass rendering, without changing widget parameter layouts.
 * SPDX-License-Identifier: LGPL-2.1-only */
#ifndef LL_AUREXA_GLASS_H
#define LL_AUREXA_GLASS_H
#include "llui.h"
#include "llaurexapremium.h"
#include "llaurexacomponents.h"
#include "llaeloappearance.h"
#include "llaelonativepremium.h"
#include "llaeloincludedthemes.h"
#include "llaelostandardtheme.h"
#include "llview.h"
#include "llframetimer.h"
#include "llfocusmgr.h"
#include <cmath>
#include <optional>
namespace AurexaGlass
{
// Aelo Studio's Try mode affects rendering without changing saved settings.
inline std::string previewTheme;
// A pack renderer is supplied by the viewer. llui owns the controls and hit areas.
enum class PackSurface { Window, Panel, Button, Hover, Selected, Dock, VerticalDock };
inline bool (*drawPackSurface)(PackSurface, const LLRect&, F32) = nullptr;
inline bool (*drawPackDockKey)(const LLRect&, F32, F32, bool, bool, F32) = nullptr;
inline LLColor4 packInk, packMuted, packSurfaceColor, packRaisedColor, packAccent, packEdge;
inline std::string packTheme;
inline AeloAppearance::Shape packControlShape = AeloAppearance::Shape::Rounded;
inline F32 packControlRoundness = .7f;
inline std::string premiumStyle(){
 static LLUICachedControl<std::string> value("AurexaActivePremiumTheme", "");
 const std::string key=previewTheme.empty() ? std::string(value) : previewTheme;
 if(AeloNativePremium::find(key))return key;
 if(AeloPremiumScenes::style(key)!=AeloPremiumScenes::Style::None)return key;
 for(const auto* name:{"crimson_court","gothic_eclipse","lofi_afterhours","sakura_daydream","velvet_senpai","static_hearts","seaside_reverie","mecha_pulse","cozy_breeze","dreem","moonveil","contact_sheet","glasshouse"}) { if(key==name)return key; }
 return "";
}
inline bool nativeSurface(AeloNativePremium::Surface role,const LLRect& rect,F32 alpha,F32 hover=0.f,bool motion=true)
{
    const auto& tokens=AeloAppearance::tokens;
    return AeloNativePremium::draw(premiumStyle(),role,rect,alpha,tokens.surface,tokens.accent,hover,motion);
}
inline bool packSurface(PackSurface kind,const LLRect& rect,F32 alpha,bool motion=true)
{
    using Role=AeloNativePremium::Surface;
    const auto role=kind==PackSurface::Window?Role::Window:kind==PackSurface::Panel?Role::Panel:
        kind==PackSurface::Dock?Role::Dock:kind==PackSurface::VerticalDock?Role::VerticalDock:
        kind==PackSurface::Selected?Role::UtilitySelected:kind==PackSurface::Hover?Role::UtilityHover:Role::Utility;
    if(nativeSurface(role,rect,alpha,kind==PackSurface::Hover?1.f:0.f,motion))return true;
    return drawPackSurface&&drawPackSurface(kind,rect,alpha);
}
// Every theme but a premium one or a HUD pack: drawn from AeloStandard.
inline bool standard()
{
    return premiumStyle().empty() && !drawPackSurface;
}
inline AeloPremiumScenes::Style premiumScene() { return AeloPremiumScenes::style(premiumStyle()); }
inline bool dashboard()
{
    if (!previewTheme.empty()) return previewTheme == "dashboard" || previewTheme == "white_matte" ||
        previewTheme == "aelo_midnight" || previewTheme == "aelo_daylight";
    static LLUICachedControl<bool> value("AurexaDashboardTheme", true);
    return premiumStyle().empty() && value;
}
inline std::string decorativeStyle()
{
    const auto premium=premiumStyle();if(!premium.empty())return premium;
    static LLUICachedControl<std::string> value("AurexaDecorativeTheme", "");
    const std::string style = previewTheme.empty() ? std::string(value) : previewTheme;
    if (AeloAppearance::enabled()) return "";
    // Older settings may still name a removed theme; anything not listed falls back to the default.
    return style == "y2k" || style == "sims" || style == "macos" || style == "lofi" || style == "windows11" || style == "pupcore" || style == "cutecore" ||
        AeloIncludedThemes::style(style) != AeloIncludedThemes::Style::None ? style : "";
}
inline AeloIncludedThemes::Style includedStyle() { return AeloIncludedThemes::style(decorativeStyle()); }
inline std::string artStyle() {if(AeloAppearance::enabled())return "";const auto s=decorativeStyle();return AurexaAtelier::supported(s)?s:"";}
inline bool whiteMatte()
{
    if (!previewTheme.empty()) return previewTheme == "white_matte" || previewTheme == "aelo_daylight";
    static LLUICachedControl<bool> value("AurexaWhiteMatte", false);
    return dashboard() && decorativeStyle().empty() && value;
}
inline bool modern()
{
    if (!previewTheme.empty()) return previewTheme == "modern";
    static LLUICachedControl<bool> glass("AurexaGlassTheme", false);
    return !dashboard() && decorativeStyle().empty() && !glass;
}
inline bool outlineDock()
{
    return decorativeStyle().empty() && (dashboard() || modern());
}
inline bool solidStyle() { return dashboard() || !decorativeStyle().empty() || modern(); }
inline bool sims() { return decorativeStyle() == "sims"; }
inline bool macOS() { return decorativeStyle() == "macos"; }
inline bool lofi() { return decorativeStyle() == "lofi"; }
inline bool windows11() { return decorativeStyle() == "windows11"; }
inline bool pupcore() { return decorativeStyle() == "pupcore"; }
inline bool cutecore() { return decorativeStyle() == "cutecore"; }
inline bool cuteCollection() { const auto style = decorativeStyle(); return style == "pupcore" || style == "cutecore"; }
inline bool desktopStyle() { return sims() || macOS() || windows11(); }
inline bool lightSurface() { if(AeloAppearance::enabled())return !AeloAppearance::tokens.dark;if(!premiumStyle().empty())return AurexaPremium::light(premiumStyle());return whiteMatte() || desktopStyle() || lofi() || pupcore() || cutecore() || includedStyle() == AeloIncludedThemes::Style::Porcelain; }
inline bool loginStyle() { return true; }
inline bool decorative() { return !decorativeStyle().empty(); }
inline LLUIImagePtr themedImage(const std::string& part)
{
    const std::string style = decorativeStyle();
    if (AeloIncludedThemes::style(style) != AeloIncludedThemes::Style::None)
        return LLUI::getUIImage("AurexaIncluded_" + style + "_" + part);
    if(AeloNativePremium::localSelection(style))return LLUIImagePtr{};
    if(!premiumStyle().empty()){
        std::string suffix=part;
        if(part=="Backdrop" || part=="Emblem"){
            static LLUICachedControl<bool> reduced("AurexaReducedMotion",false);
            static LLUICachedControl<bool> motion("AurexaPremiumMotion",true);
            const bool staticArt=style=="glasshouse" || AeloPremiumScenes::style(style)!=AeloPremiumScenes::Style::None;
            suffix+="_"+std::to_string(staticArt||reduced||!motion?0:int(std::fmod(LLFrameTimer::getElapsedSeconds()*3.,12.)));
        }
        return LLUI::getUIImage("AurexaPremium_"+style+"_"+suffix);
    }
    // Resource IDs are stable across the Aelo rebrand; only display labels change.
    return LLUI::getUIImage(std::string("Aurexa") +
        (style == "y2k" ? "Y2K" : style == "sims" ? "Sims" : style == "macos" ? "MacOS" : style == "lofi" ? "Lofi" : style == "windows11" ? "Windows11" : style == "pupcore" ? "Pupcore" : style == "cutecore" ? "Cutecore" : whiteMatte() ? "WhiteMatte" : modern() ? "Modern" : "Dashboard") + part);
}
// Only these two free skins are stored in the legacy mockup preference.
// Paid styles must come through premiumStyle() so they cannot outlast a trial.
inline std::string mockupStyle()
{
    static LLUICachedControl<std::string> mockup("AeloMockupTheme", "");
    const std::string style = mockup;
    return style == "aelo_midnight" || style == "aelo_daylight" ? style : std::string{};
}
// One complete presentation key: also distinguishes the non-decorative themes.
inline std::string presentation()
{
    if (!previewTheme.empty()) return previewTheme;
    if (decorative()) return decorativeStyle();
    if (auto mockup = mockupStyle(); !mockup.empty()) return mockup;
    if (whiteMatte()) return "white_matte";
    if (dashboard()) return "dashboard";
    static LLUICachedControl<bool> glass("AurexaGlassTheme", false);
    return glass ? "glass" : "modern";
}
inline bool loginView(const LLView* view)
{
    for (auto* p=view; p; p=p->getParent()) if (p->getName()=="panel_login") return true;
    return false;
}
inline LLUIImagePtr loginImage(const std::string& part)
{
    const std::string style=presentation();
    if(part=="Backdrop"){
        if(style=="arcade_cabinet")return LLUI::getUIImage("AeloArcadeLoginBackdrop");
        if(style=="paper_district")return LLUI::getUIImage("AeloPaperDistrictLoginBackdrop");
        if(style=="sample_room")return LLUI::getUIImage("AeloSampleRoomLoginBackdrop");
        if(style=="night_service")return LLUI::getUIImage("AeloNightServiceLoginBackdrop");
        if(style=="kitty_hotline")return LLUI::getUIImage("AeloKittyHotlineLoginBackdrop");
        if(AeloNativePremium::localSelection(style))return LLUI::getUIImage("AeloNative_"+style+"_Backdrop");
    }
    // Atelier supplies a login backdrop and paints all form chrome natively.
    if(AeloNativePremium::isSignature(style) || AeloAtelier::find(style))return LLUIImagePtr{};
    if(part=="Surface" || part=="Card")return LLUI::getUIImage("AurexaLogin70_"+style+"_"+part);
    if(!premiumStyle().empty() && part=="Backdrop")return LLUI::getUIImage("AurexaLogin70_"+style+"_Backdrop");
    if(!premiumStyle().empty())return themedImage(part);
    if (part=="Backdrop") return LLUI::getUIImage("AurexaLogin_"+style+"_Backdrop");
    if (style=="modern" || style=="glass") return LLUI::getUIImage("AurexaLogin_"+style+"_"+part);
    return themedImage(part);
}
inline bool enabled(const LLView* view = nullptr)
{
    // Keep product specimens independent of the surrounding viewer theme.
    for (auto* parent = view; parent; parent = parent->getParent())
        if (parent->getName().find("aurexa_art_preview_") == 0) return false;
    // These styles also skin the native login controls.
    for (auto* parent = view; parent; parent = parent->getParent())
    {
        if (parent->getName() == "login_card")
        {
            static LLUICachedControl<bool> flux("AeloLoginFlux", false), home("AeloLoginAccountHome", true);
            if (flux() && home()) return false;
        }
        if (parent->getName() == "panel_login") return loginStyle();
    }
    return true; // Every Aelo presentation now covers native widgets too.
}
// Both signature finishes share widget geometry and interaction states.
inline std::optional<AeloNativePremium::Isoline::Paper> isoline(const LLView* view)
{
    const auto style = premiumStyle();
    if (!AeloNativePremium::isSignature(style) || !enabled(view)) return std::nullopt;
    return AeloNativePremium::Isoline::paper(style);
}
inline LLUIImagePtr outlineDockImage(bool active)
{
    if (whiteMatte()) return LLUI::getUIImage(active ? "AeloModernLightOutline" : "AeloModernLightHover");
    return LLUI::getUIImage(active ? "AeloModernOutline" : "AeloModernHover");
}
inline void outlineDockButton(const LLRect& box, F32 alpha, bool active, F32 hover, const void* who = nullptr)
{
    if (standard()) { AeloStandard::key(box, alpha, active, hover, AeloStandard::look, who); return; }
    if (!active && hover <= .02f) return;
    if (auto art = outlineDockImage(active))
        art->draw(box, LLColor4::white % (alpha * (active ? 1.f : hover)));
}
inline void draw(const LLRect& rect, F32 alpha, F32 layer = 1.f)
{
    if (packSurface(layer < 1.f ? PackSurface::Panel : PackSurface::Window, rect, alpha)) return;
    if (AeloAppearance::enabled())
    {
        AeloAppearance::surface(rect, layer < 1.f ? AeloAppearance::Material::Sidebar : AeloAppearance::Material::Window, alpha);
        return;
    }
    if (standard())
    {
        if (layer >= 1.f) AeloStandard::window(rect, alpha, llmin(AeloStandard::look.radius, 10.f));
        else if (layer > .5f) AeloStandard::field(rect, alpha);
        else AeloStandard::card(rect, alpha);
        return;
    }
    if (!artStyle().empty()) { AurexaPremium::panel(artStyle(),rect,alpha,layer<1.f); return; }
    if (solidStyle())
    {
        LLUIImagePtr image = themedImage(layer < 1.f ? "Card" : "Surface");
        if (image) image->draw(rect, LLColor4::white % alpha);
        if(!premiumStyle().empty() && layer>=1.f && rect.getWidth()>300 && rect.getHeight()>160)AurexaPremium::illustration(premiumStyle(),rect,alpha*.35f);
        return;
    }
    static LLUICachedControl<F32> opacity("AurexaGlassOpacity", 0.86f);
    static LLUIImagePtr surface = LLUI::getUIImage("AurexaGlassSurface");
    static LLUIColor tint = LLUIColorTable::instance().getColor("AurexaGlassTint");
    if (surface) surface->draw(rect, tint.get() % (alpha * llclamp(F32(opacity), .70f, .96f) * layer));
}
// Adapt only dark neutral UI ink on the new dark glass. Preserve authored
// semantic colors (warnings, links, chat colors) and alpha/disabled states.
inline LLColor4 ink(LLColor4 color, const LLView* view = nullptr)
{
    if(AeloNativePremium::find(premiumStyle())&&enabled(view)){
        const auto& token=AeloAppearance::tokens;
        auto result=AeloAppearance::readable(color,token.surface,4.5f);
        result.mV[3]=color.mV[3];return result;
    }
    if (drawPackSurface && enabled(view))
    {
        const F32 chroma = llmax(color.mV[0], llmax(color.mV[1], color.mV[2]))
            - llmin(color.mV[0], llmin(color.mV[1], color.mV[2]));
        if (chroma < .16f || AeloAppearance::contrast(color, packSurfaceColor) < 4.5f ||
            AeloAppearance::contrast(color, packRaisedColor) < 4.5f)
            return packInk % color.mV[3];
        return color;
    }
    if (standard() && enabled(view)) return AeloStandard::ink(color);
    if (AeloAppearance::enabled() && enabled(view))
    {
        const F32 chroma = llmax(color.mV[0], llmax(color.mV[1], color.mV[2]))
            - llmin(color.mV[0], llmin(color.mV[1], color.mV[2]));
        auto text = chroma < .16f ? AeloAppearance::tokens.ink
            : AeloAppearance::readable(color, AeloAppearance::tokens.surface, 4.5f);
        text.mV[3] = color.mV[3];
        return text;
    }
    if (enabled(view) && lightSurface())
    {
        const F32 high = llmax(color.mV[0], llmax(color.mV[1], color.mV[2]));
        const F32 low = llmin(color.mV[0], llmin(color.mV[1], color.mV[2]));
        if (high - low < .20f && high > .45f)
        {
            color.mV[0] = lofi() ? .27f : .12f; color.mV[1] = lofi() ? .17f : .15f; color.mV[2] = lofi() ? .12f : .19f;
        }
        else if (high > .39f)
            for (S32 i = 0; i < 3; ++i) color.mV[i] *= .39f / high;
        return color;
    }
    if (enabled(view) && llmax(color.mV[0], llmax(color.mV[1], color.mV[2])) < .55f &&
        llmax(color.mV[0], llmax(color.mV[1], color.mV[2])) - llmin(color.mV[0], llmin(color.mV[1], color.mV[2])) < .15f)
    {
        const F32 light = 1.f - .55f * llmax(color.mV[0], llmax(color.mV[1], color.mV[2]));
        color.mV[0] = light * .96f; color.mV[1] = light * .98f; color.mV[2] = light;
    }
    return color;
}
inline bool buttonSurface(const std::string& name)
{
    return ((loginStyle() && (name.find("LoginAction") == 0 || name.find("LoginField") == 0)) || name.find("Aurexa") == 0 || name.find("PushButton") == 0 ||
            name.find("TabTop") == 0 || name.find("TabBottom") == 0 || name.find("TabLeft") == 0 || name.find("Toolbar_") == 0 || name.find("Combo") == 0) && name != "AurexaTransparent" && name.find("AurexaThemeCard_") != 0 &&
           name.find("Outline") == std::string::npos && name.find("SlotSelected") == std::string::npos && name.find("SlotHover") == std::string::npos;
}

inline bool orbitChrome()
{
    static LLUICachedControl<bool> enabled("RPTopBarEnabled", false);
    return enabled;
}

inline LLColor4 orbitInk()
{
    static const LLUIColor ink = LLUIColorTable::instance().getColor("AurexaOrbitText", LLColor4::white);
    return ink.get();
}

enum class ButtonFamily : U32 { Arcane = 1, Holo, SoftOrb, Carbon, PaperInk };

struct ButtonStyle
{
    ButtonFamily family;
    AurexaProfileDraw::Shape shape;
    U32 detail;
    bool animated;
};

// The Aelo redesign's controls: every theme except premium themes and HUD
// packs, which keep the buttons drawn for their artwork.
inline bool redesignControls()
{
    return standard();
}

// A quiet raised button, a soft accent when on and an accent fill for the
// one main action.
inline void redesignButton(const LLRect& box, F32 alpha, bool selected, bool pressed, bool focused, F32 hover,
    bool primary, const void* who = nullptr, bool marked = true)
{
    AeloStandard::button(box, alpha, selected, pressed, focused, hover, primary, AeloStandard::look, who, marked);
}

inline bool buttonStylesEnabled()
{
    if (AeloAppearance::enabled()) return true;
    if (macOS() || windows11() || premiumStyle() == "glasshouse" ||
        premiumScene() != AeloPremiumScenes::Style::None ||
        includedStyle() != AeloIncludedThemes::Style::None ||
        AeloAppearance::tokens.shape != AeloAppearance::Shape::Theme) return true;
    static LLUICachedControl<bool> enabled("AurexaButtonStylesEnabled", true);
    return enabled;
}

inline ButtonStyle buttonStyle()
{
    using Shape = AurexaProfileDraw::Shape;
    static LLUICachedControl<U32> theme("AurexaResolvedButtonStyle", U32(ButtonFamily::Carbon));
    static LLUICachedControl<U32> mix("AurexaButtonFamily", 0);
    const U32 value = theme;
    const U32 family = mix;
    ButtonStyle style{ButtonFamily(value & 15), Shape((value >> 4) & 15), (value >> 8) & 15,
        (value & (1u << 12)) != 0};
    if (family >= U32(ButtonFamily::Arcane) && family <= U32(ButtonFamily::PaperInk))
    {
        constexpr std::array<Shape, 5> shapes{Shape::Shield, Shape::Blade, Shape::Capsule, Shape::Bevel, Shape::Stamp};
        style.family = ButtonFamily(family);
        style.shape = shapes[family - 1];
        if (!style.animated) style.detail = family;
    }
    return style;
}

inline bool hudButtonFeedback()
{
    static LLUICachedControl<bool> orbit("RPTopBarEnabled", false);
    static LLUICachedControl<bool> feedback("RPOrbitButtonFeedback", true);
    return orbit && feedback;
}

inline void buttonPerforations(S32 left, S32 right, S32 bottom, S32 gap, S32 width,
    S32 pixels, const LLColor4& color)
{
    const auto scale = LLUI::getScaleFactor();
    const F32 sx = scale.mV[VX], sy = scale.mV[VY];
    const F32 y = std::round(bottom * sy) / sy;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (S32 x = left; x + width <= right; x += gap)
    {
        const F32 l = std::round(x * sx) / sx;
        const F32 r = std::round((x + width) * sx) / sx;
        const F32 top = y + pixels / sy;
        gGL.vertex2f(l, y);
        gGL.vertex2f(r, y);
        gGL.vertex2f(r, top);
        gGL.vertex2f(l, y);
        gGL.vertex2f(r, top);
        gGL.vertex2f(l, top);
    }
    gGL.end();
    gGL.color4f(1.f, 1.f, 1.f, 1.f);
}

inline bool leftWindowControls()
{
    static LLUICachedControl<bool> left("AeloAppearanceControlsLeft", false);
    return bool(left) || (standard() && AeloStandard::mac()) || macOS();
}

inline void micaPanel(const LLRect& bounds, F32 alpha, bool taskbar = false)
{
    using namespace AeloAppearance;
    const F32 radius = taskbar ? 11.f : 8.f;
    LLRect inner(bounds);
    inner.stretch(-1);
    shape(bounds, radius, rgb(0xFCFDFF) % alpha, rgb(0xBAC6D8) % alpha);
    shape(inner, radius - 1.f, rgb(taskbar ? 0xEEF3FC : 0xF2F5FB) % alpha,
        rgb(taskbar ? 0xDEE7F7 : 0xE6ECF7) % alpha);
}

inline void outlineDockBackdrop(const LLRect& controls, const LLRect& clip, F32 alpha, bool horizontal)
{
    using namespace AeloAppearance;
    const auto& look = AeloStandard::look;
    const auto& edge = look.rim;
    if (horizontal)
    {
        // The legacy bottom bar spans the viewport. Its height follows the actual buttons.
        const S32 topY = llmin(controls.mTop + 8, clip.mTop);
        const S32 bottomY = clip.mBottom;
        if (topY <= bottomY) return;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        gGL.color4fv((look.surface % alpha).mV);
        gGL.vertex2i(clip.mLeft, bottomY);
        gGL.vertex2i(clip.mRight, bottomY);
        gGL.vertex2i(clip.mLeft, topY);
        gGL.vertex2i(clip.mRight, topY);
        gGL.end();
        gl_rect_2d(clip.mLeft, bottomY + 1, clip.mRight, bottomY, edge % alpha);
        // The bar meets the world along its top edge.
        if (standard()) gl_rect_2d(clip.mLeft, topY, clip.mRight, topY - 1, edge % alpha);
        return;
    }
    if (standard())
    {
        LLRect tray(controls);
        tray.stretch(5);
        tray.intersectWith(clip);
        AeloStandard::dock(tray, alpha);
        return;
    }

    LLRect bounds(controls);
    bounds.stretch(5);
    bounds.intersectWith(clip);
    if (bounds.getWidth() < 4 || bounds.getHeight() < 4) return;
    LLRect inner(bounds);
    inner.stretch(-1);
    plate(bounds, 7.f, edge % (.52f * alpha), edge % (.82f * alpha), Shape::Rounded);
    plate(inner, 6.f, look.surface % alpha, look.surface % alpha, Shape::Rounded);
}

inline void dockBackdrop(const LLRect& controls, const LLRect& clip, F32 alpha, bool horizontal, S32 inward = 1,
    const LLCoordGL* pointer = nullptr, bool allow_motion = true, S32 scalePercent = 100,
    const LLRect* fittedActionTray = nullptr)
{
    if (controls.isEmpty() || clip.isEmpty() || alpha <= 0.f) return;
    const auto pixels = [scalePercent](S32 size) { return (size * scalePercent + 50) / 100; };
    LLRect packBounds(controls);
    if(fittedActionTray)packBounds=*fittedActionTray;
    else if(AeloNativePremium::find(premiumStyle()))
    {
        packBounds.stretch(pixels(8));
        const S32 end=!horizontal&&(premiumStyle()=="pixel_blush"||premiumStyle()=="contact_sheet"||AeloCrafted::enabled()||AeloReference::enabled())?pixels(26):
            AeloNativePremium::dockEndGutter(horizontal?packBounds.getHeight():packBounds.getWidth(),premiumStyle());
        if(horizontal&&premiumStyle()=="pixel_blush")
        {
            const auto caps=AeloPixelBlush::consoleInsets(packBounds.getHeight());
            packBounds.mLeft-=caps[0];packBounds.mRight+=caps[1];
        }
          else if(horizontal&&premiumStyle()=="contact_sheet")
          {
              packBounds.mTop+=pixels(20);packBounds.mBottom-=pixels(20);
              const auto caps=AeloEditorial::dockInsets(packBounds.getHeight());
              packBounds.mLeft-=caps[0];packBounds.mRight+=caps[1];
          }
        else if(horizontal&&AeloReference::active)
        {
            const S32 pad=pixels(AeloReference::dockVerticalPad);packBounds.mTop+=pad;packBounds.mBottom-=pad;
            const auto caps=AeloReference::dockInsets(*AeloReference::active,packBounds.getHeight());packBounds.mLeft-=caps[0];packBounds.mRight+=caps[1];
        }
        else if(horizontal&&AeloCrafted::enabled())
        {
            const S32 pad=pixels(AeloCrafted::dockVerticalPad(AeloCrafted::active));packBounds.mTop+=pad;packBounds.mBottom-=pad;
            const auto caps=AeloCrafted::dockInsets(AeloCrafted::active,packBounds.getHeight());
            packBounds.mLeft-=caps[0];packBounds.mRight+=caps[1];
        }
        else if(horizontal){packBounds.mLeft-=end;packBounds.mRight+=end;}
        else{packBounds.mTop+=end;packBounds.mBottom-=end;}
    }
    else packBounds.stretch(pixels(5));
    packBounds.intersectWith(clip);
    if (nativeSurface(horizontal?AeloNativePremium::Surface::Dock:AeloNativePremium::Surface::VerticalDock,
        packBounds,alpha,0.f,allow_motion))return;
    if (drawPackSurface&&drawPackSurface(horizontal?PackSurface::Dock:PackSurface::VerticalDock,packBounds,alpha))return;
    if (outlineDock() && !(standard() && AeloStandard::studio()))
    {
        outlineDockBackdrop(controls, clip, alpha, horizontal);
        return;
    }
    if (standard())
    {
        AeloStandard::dock(packBounds, alpha);
        return;
    }
    if (premiumStyle() == "glasshouse")
    {
        AeloGlasshouse::dock(controls, clip, alpha, horizontal, inward);
        return;
    }
    if (const auto style = premiumScene(); style != AeloPremiumScenes::Style::None)
    {
        AeloPremiumScenes::dock(controls, clip, style, alpha, horizontal, inward, pointer, allow_motion);
        return;
    }
    LLRect bounds(controls);
    bounds.stretch(pixels(macOS() ? 7 : 5));
    bounds.intersectWith(clip);
    if (bounds.isEmpty()) return;
    if (const auto style = includedStyle(); style != AeloIncludedThemes::Style::None)
    {
        AeloIncludedThemes::dock(bounds, style, alpha, horizontal);
        return;
    }
    if (macOS())
    {
        AurexaMacOS::pane(bounds, alpha, false, true);
        return;
    }
    if (windows11())
    {
        micaPanel(bounds, alpha, true);
        return;
    }
    if (cuteCollection())
    {
        if (auto rail = themedImage(horizontal ? "DockRail" : "DockRailVertical"))
            rail->draw(bounds, LLColor4::white % alpha);
        return;
    }
    AeloAppearance::dock(controls, clip, alpha, horizontal, false);
    const auto art = artStyle();
    if (!art.empty())
        AurexaAtelier::draw(art, horizontal || art == "contact_sheet" ? "Cradle" : "Frame", bounds, alpha);
}

inline void buttonChrome(const LLRect& box, F32 alpha, bool active, bool pressed, bool focused,
    F32 hover, bool pane = false, bool allow_motion = true, F32 lighting = 0.f, bool illustrated = false)
{
    if (box.getWidth() < 6 || box.getHeight() < 6) return;
    using NativeRole=AeloNativePremium::Surface;
    const auto nativeRole=pane?NativeRole::Window:illustrated?
        (pressed?NativeRole::Pressed:active||focused?NativeRole::Selected:hover>.15f?NativeRole::Hover:NativeRole::Button):
        (pressed?NativeRole::UtilityPressed:active||focused?NativeRole::UtilitySelected:
            hover>.15f?NativeRole::UtilityHover:NativeRole::Utility);
    if(nativeSurface(nativeRole,box,alpha,hover,allow_motion))return;
    if (packSurface(pane ? PackSurface::Window : active || pressed || focused ? PackSurface::Selected :
        hover > .15f ? PackSurface::Hover : PackSurface::Button, box, alpha)) return;
    if (AeloAppearance::enabled())
    {
        if (pane) AeloAppearance::surface(box, AeloAppearance::Material::Window, alpha, focused);
        else AeloAppearance::button(box, AeloAppearance::Role::Toolbar, alpha, active, pressed, focused, hover);
        return;
    }
    // A button style someone picked themselves still applies to the HUD's buttons.
    static LLUICachedControl<U32> chosenFamily("AurexaButtonFamily", 0);
    if (standard() && (pane || U32(chosenFamily) == 0))
    {
        if (pane) AeloStandard::window(box, alpha, AeloStandard::look.radius, focused);
        else AeloStandard::button(box, alpha, active, pressed, focused, hover);
        return;
    }
    if (macOS())
    {
        if (pane) AurexaMacOS::pane(box, alpha);
        else AurexaMacOS::button(box, alpha, active, pressed, focused ? 1.f : hover, box.getWidth() <= box.getHeight() + 4);
        return;
    }
    if (windows11())
    {
        using namespace AeloAppearance;
        if (pane) { micaPanel(box, alpha); return; }
        const auto profile = tokens.shape == Shape::Theme ? Shape::Rounded : tokens.shape;
        const F32 radius = tokens.shape == Shape::Theme ? 5.f : controlRadius(box);
        LLRect inside(box);
        inside.stretch(-1);
        const auto fill = AurexaProfileDraw::mix(rgb(0xF8FAFE), rgb(active ? 0xD8E6FF : 0xDCE8FA),
            active ? 1.f : pressed ? .88f : .70f * hover);
        plate(box, radius, rgb(0xFFFFFF) % alpha, rgb(focused ? 0x5293E6 : 0xCBD5E7) % alpha, profile);
        plate(inside, radius - 1.f, fill % alpha, fill % alpha, profile);
        if (active && box.getWidth() > 20)
        {
            const S32 x = box.getCenterX();
            shape(LLRect(x-6, box.mBottom+4, x+6, box.mBottom+2), 1.f, rgb(0x176AD1) % alpha);
        }
        return;
    }
    if (premiumStyle() == "glasshouse")
    {
        if (pane) AeloGlasshouse::pane(box, alpha);
        else AeloGlasshouse::button(box, alpha, active, pressed, focused ? 1.f : hover);
        return;
    }
    if (const auto style = premiumScene(); style != AeloPremiumScenes::Style::None)
    {
        if (pane) AeloPremiumScenes::pane(box, style, alpha);
        else AeloPremiumScenes::button(box, style, alpha, active, pressed, focused ? 1.f : hover,
            box.getWidth() <= box.getHeight() + 4, allow_motion);
        return;
    }
    if (const auto style = includedStyle(); style != AeloIncludedThemes::Style::None)
    {
        if (pane) AeloIncludedThemes::pane(box, style, alpha);
        else AeloIncludedThemes::button(box, style, alpha, active, pressed, focused ? 1.f : hover);
        return;
    }
    if (cuteCollection() && (pane || AeloAppearance::tokens.shape == AeloAppearance::Shape::Theme))
    {
        const bool selected = active || pressed;
        if (auto face = themedImage(pane ? "Card" : selected ? "Selected" : "Control"))
            face->draw(box, LLColor4::white % alpha);
        if (!pane && !selected && hover > .02f)
            if (auto highlight = themedImage("Hover"))
                highlight->draw(box, LLColor4::white % (alpha * hover));
        if (focused)
            if (auto outline = themedImage("FocusOutline"))
                outline->draw(box, LLColor4::white % alpha);
        return;
    }
    static const LLUIColor surface = LLUIColorTable::instance().getColor("AurexaOrbitSurface");
    static const LLUIColor frame = LLUIColorTable::instance().getColor("AurexaOrbitFrame");
    static const LLUIColor accent = LLUIColorTable::instance().getColor("AurexaOrbitAccent");
    static LLUICachedControl<bool> reduced("AurexaReducedMotion", false);
    static LLUICachedControl<bool> motion("AurexaPremiumMotion", true);
    using AurexaProfileDraw::mix;
    using AurexaProfileDraw::silhouette;
    using Shape = AurexaProfileDraw::Shape;
    const auto style = buttonStyle();
    const auto tint = accent.get();
    const auto base = mix(surface.get(), frame.get(), lighting);
    const auto line = frame.get();
    const auto ink = orbitInk();
    const bool animated = style.animated && motion && !reduced && allow_motion &&
        (!hudButtonFeedback() || gFocusMgr.getAppHasFocus());
    const F32 phase = animated ? F32(LLFrameTimer::getElapsedSeconds()) : 0.f;
    const bool holo = style.family == ButtonFamily::Holo;
    const bool orb = style.family == ButtonFamily::SoftOrb;
    const bool paper = style.family == ButtonFamily::PaperInk;
    const bool arcane = style.family == ButtonFamily::Arcane;
    const F32 feedback = pressed ? .24f : active ? .16f : hover * (orb ? .16f : .09f);
    const F32 radius = pane ? (orb ? 17.f : 10.f) : orb ? 12.f : arcane ? 9.f : 6.f;
    const Shape shape = pane && (style.shape == Shape::Capsule || style.shape == Shape::Shield || style.shape == Shape::Oval) ?
        (arcane ? Shape::Bevel : Shape::Round) : style.shape;
    auto edge = mix(line, tint, focused ? 1.f : active ? .86f : holo ? .64f + hover * .3f : .25f + hover * .35f);
    auto fill = mix(base, tint, feedback);
    const auto highlight = mix(fill, ink, paper ? .02f : orb ? .18f : arcane ? .13f : .06f);
    const auto profile = AeloAppearance::tokens.shape;
    if (!pane && profile != AeloAppearance::Shape::Theme)
    {
        const F32 curve = AeloAppearance::controlRadius(box);
        AeloAppearance::plate(box, curve, edge % alpha, edge % alpha, profile);
        LLRect inner(box);
        inner.stretch(focused ? -2 : -1);
        AeloAppearance::plate(inner, llmax(0.f, curve - 1.f), highlight % alpha, fill % alpha, profile);
        return;
    }
    LLRect outer = box;
    if (paper)
    {
        outer.mRight -= 2;
        outer.mBottom += 2;
        LLRect shadow = outer;
        shadow.translate(2, -2);
        silhouette(shadow, shape, mix(base, ink, .20f) % (alpha * .70f), line % (alpha * .64f), radius);
        if (pressed) outer.translate(1, -1);
    }
    const F32 fillAlpha = alpha * (holo && !pane ? .82f : 1.f);
    silhouette(outer, shape, edge % alpha, mix(line, edge, .45f) % alpha, radius);
    LLRect inner = outer;
    inner.stretch((arcane || focused || holo) ? -2 : -1);
    silhouette(inner, shape, highlight % fillAlpha, fill % fillAlpha, llmax(1.f, radius - 1.f));
    if (outer.getWidth() < 22 || outer.getHeight() < 18) return;

    const S32 y = pane ? outer.mTop - 5 : outer.mBottom + 4;
    const S32 l = outer.mLeft + (orb ? 9 : 6), r = outer.mRight - (orb ? 9 : 6);
    const F32 glow = (active || focused ? .92f : .52f + hover * .26f) * alpha;
    const auto mark = tint % glow;
    switch (style.detail)
    {
        case 1: // Metal inlay
            gl_triangle_2d(l - 2, y, l, y + 3, l + 2, y, mark, true);
            gl_triangle_2d(r - 2, y, r, y + 3, r + 2, y, mark, true);
            break;
        case 2: // Instrument edge
            gl_rect_2d(l, y + 1, r, y, mark % .55f);
            gl_rect_2d(l, y + 2, llmin(r, l + 6), y, mark);
            break;
        case 3: // Soft highlights
            AurexaProfileDraw::ellipse(LLRect(l, y + 3, l + 4, y - 1), mark);
            AurexaProfileDraw::ellipse(LLRect(r - 4, y + 3, r, y - 1), mark % .6f);
            break;
        case 4: // Recessed tabs
            gl_rect_2d(l, y + 2, l + 4, y, mark);
            gl_rect_2d(r - 4, y + 2, r, y, mark);
            break;
        case 5: // Printed perforations
            buttonPerforations(l, r, y, 6, 2, 1, mark % .62f);
            break;
        case 6: // Film sprockets
            buttonPerforations(l, r, y, 7, 3, 2, mark);
            break;
        case 7: // Crescent light
            AurexaProfileDraw::ellipse(LLRect(r - 5, y + 4, r, y - 1), mark);
            AurexaProfileDraw::ellipse(LLRect(r - 3, y + 5, r + 1, y), fill % fillAlpha);
            break;
        case 8: // Twin traces
            gl_rect_2d(l, y + 1, l + 8, y, mark);
            gl_rect_2d(r - 8, y + 2, r, y + 1, mark % .72f);
            break;
        default:
            break;
    }
    if (animated && r > l)
    {
        const F32 speed = holo ? .30f : paper ? .22f : arcane ? .11f : .16f;
        const F32 travel = phase * speed + F32(style.detail) * .137f;
        const F32 u = travel - std::floor(travel);
        const F32 strength = std::sin(u * 3.14159265f);
        const S32 x = l + ll_round(F32(r - l) * u);
        if (orb)
            AurexaProfileDraw::ellipse(LLRect(x - 2, y + 3, x + 2, y - 1), tint % (glow * strength));
        else
            gl_rect_2d(llmax(l, x - 4), y + 2, llmin(r, x + 4), y + 1, tint % (glow * strength));
    }
}

inline void orbitPanel(const LLRect& box, F32 alpha, F32 radius, bool selected = false, F32 hover = 0.f)
{
    if (packSurface(selected ? PackSurface::Selected : hover > .15f ? PackSurface::Hover :
        PackSurface::Panel, box, alpha)) return;
    if (standard())
    {
        AeloStandard::panel(box, alpha, radius, selected, hover);
        return;
    }
    if (cuteCollection())
    {
        buttonChrome(box, alpha, selected, false, false, hover);
        return;
    }
    if (const auto style = premiumScene(); style != AeloPremiumScenes::Style::None)
    {
        AeloPremiumScenes::pane(box, style, alpha);
        return;
    }
    if (const auto style = includedStyle(); style != AeloIncludedThemes::Style::None)
    {
        AeloIncludedThemes::pane(box, style, alpha);
        return;
    }
    if (windows11())
    {
        micaPanel(box, alpha, false);
        return;
    }
    if (macOS())
    {
        AurexaMacOS::pane(box, alpha, true);
        if (selected) AeloAppearance::shape(box, radius, AeloAppearance::tokens.accent % (.16f * alpha));
        return;
    }
    if (AeloAppearance::enabled())
    {
        AeloAppearance::surface(box, AeloAppearance::Material::HUD, alpha, selected || hover > .35f, radius);
        return;
    }
    static const LLUIColor surface = LLUIColorTable::instance().getColor("AurexaOrbitSurface", LLColor4(.09f,.10f,.13f,1.f));
    static const LLUIColor frame = LLUIColorTable::instance().getColor("AurexaOrbitFrame", LLColor4(.25f,.28f,.34f,1.f));
    static const LLUIColor accent = LLUIColorTable::instance().getColor("AurexaOrbitAccent", LLColor4(.55f,.66f,.86f,1.f));
    const LLColor4 border = selected ? accent.get() : frame.get();
    const LLColor4 fill = AurexaProfileDraw::mix(surface.get(), selected ? accent.get() : orbitInk(),
        selected ? .16f : .025f + .08f * llclamp(hover, 0.f, 1.f));
    AurexaProfileDraw::rounded(box, radius, border % alpha, surface.get() % alpha);
    LLRect inner = box;
    inner.stretch(-1);
    AurexaProfileDraw::rounded(inner, llmax(0.f, radius - 1.f), fill % alpha, surface.get() % alpha);
}
}
#endif
