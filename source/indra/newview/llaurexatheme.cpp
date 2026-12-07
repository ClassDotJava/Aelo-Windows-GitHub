/** Aelo appearance preferences. SPDX-License-Identifier: LGPL-2.1-only */
#include "llviewerprecompiledheaders.h"
#include "llaurexathemepalette.h"
#include "llaelohudpack.h"
#include "llaelonativepremiumloader.h"
#include "llaeloreferenceheader.h"
#include "llfloaterimsessiontab.h"
#include "llaurexatheme.h"
#include "llaurexaonboarding.h"
#include "llaurexashop.h"
#include "llaurexashopaccount.h"
#include "llpanel.h"
#include "llaurexathemeclicks.h"
#include "llbutton.h"
#include "llclipboard.h"
#include "llinventorymodel.h"
#include "llviewerinventory.h"
#include "lltextbox.h"
#include "lltoolbarview.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llframetimer.h"
#include "llcolorswatch.h"
#include "llcombobox.h"
#include "llscrolllistctrl.h"
#include "llscrollcontainer.h"
#include "llspinctrl.h"
#include "llrptopbar.h"
#include "llrptoolcatalog.h"
#include "lllineeditor.h"
#include "llmenugl.h"
#include "lltrans.h"
#include "lluicolortable.h"
#include "llviewercontrol.h"
#include "llviewerwindow.h"
#include "llviewertexture.h"
#include "llwindow.h"
#include "llaurexaglass.h"
#include "llaeloappearance.h"
#include "llaelooriginmotion.h"
#include "lleventtimer.h"
#include "llaurexalayout.h"
#include "lliconctrl.h"
#include "llnotificationsutil.h"
#include <cmath>
#include <cctype>
#include <map>
#include <set>
namespace
{
constexpr std::array galleryFilters{"All", "Owned", "Free", "Premium", "Downloaded", "Light", "Dark", "Favorites"};
constexpr auto motionPreviewName = "aelo_window_motion_preview";

class LLFloaterWindowMotionPreview final : public LLFloater
{
public:
    explicit LLFloaterWindowMotionPreview(const LLSD& key) : LLFloater(key) {}

    void onOpen(const LLSD&) override
    {
        const auto handle = getHandle();
        const U32 playback = ++mPlayback;
        LLEventTimer::run_after(1.5f, [handle, playback]
        {
            auto* preview = static_cast<LLFloaterWindowMotionPreview*>(handle.get());
            if (preview && preview->mPlayback == playback && preview->isShown()) LLFloater::onClickClose(preview);
        });
    }

private:
    U32 mPlayback = 0;
};

const char* windowMotionStatus()
{
    if (!AeloOriginMotion::enabled()) return "Legacy transitions";
    if (AeloOriginMotion::level() == 0) return "Off";
    if (AeloOriginMotion::userReducedMotion()) return "Reduced motion · Fade";
    const bool systemReduced = AeloAppearance::tokens.reduceMotion;
    if (AeloOriginMotion::systemMotionLimited(systemReduced)) return "System motion off · Fade";
    switch (AeloOriginMotion::configuredSettings(systemReduced).style)
    {
        case AeloOriginMotion::Style::Scale: return AeloOriginMotion::adaptive ? "Adaptive motion · Scale" : "Scale";
        case AeloOriginMotion::Style::Genie: return "Genie";
        case AeloOriginMotion::Style::Fade: return "Fade";
    }
    return "";
}

std::string themePreset(const std::string& style)
{
    if (style == "aelo_midnight") return "aelo_blue";
    if (style == "aelo_daylight") return "aelo_daylight_blue";
    if (AeloIncludedThemes::style(style) != AeloIncludedThemes::Style::None) return style;
    if (style == "y2k") return "cyber";
    if (style == "sims") return "life_green";
    if (style == "macos") return "desktop_blue";
    if (style == "windows11") return "fluent_blue";
    if (style == "pupcore") return "puppy_rose";
    if (style == "cutecore") return "sugar_lilac";
    if (style == "lofi") return "coffee";
    return {};
}

bool previewingTheme()
{
    return !AurexaGlass::previewTheme.empty() || AeloHudPack::previewActive();
}

struct ThemeCard
{
    std::string id, name, image;
    bool shop = false, premium = false, owned = false, downloaded = false, light = false;
    S32 price = 0;
    bool needsUpdate = false, artWarning = false;
};

class GalleryThumbnail final : public LLButton
{
public:
    explicit GalleryThumbnail(const LLButton::Params& params) : LLButton(params) {}

    void draw() override
    {
        const LLRect box = getLocalRect();
        const auto& colors = LLUIColorTable::instance();
        const LLColor4 surface = colors.getColor("AurexaControl");
        const LLColor4 selected = colors.getColor("AurexaSelected");
        const LLColor4 edge = colors.getColor("AurexaMuted");
        AurexaProfileDraw::rounded(box, 8.f, selected % (active ? 1.f : .42f), edge % .65f);
        LLRect artBox(box);
        artBox.stretch(-3);
        gl_rect_2d(artBox, surface);
        if (!art && !shopPreview.empty()) art = AeloHudPack::thumbnail(shopPreview);
        const auto usable = [](const LLUIImagePtr& image) {
            const auto* fetched = image ? dynamic_cast<const LLViewerFetchedTexture*>(image->getImage().get()) : nullptr;
            return image && (!fetched || (!fetched->isMissingAsset() && fetched->getDiscardLevel() >= 0 &&
                fetched != LLViewerFetchedTexture::sDefaultImagep.get()));
        };
        const auto* fetched = art ? dynamic_cast<const LLViewerFetchedTexture*>(art->getImage().get()) : nullptr;
        if (fetched && (fetched->isMissingAsset() || fetched == LLViewerFetchedTexture::sDefaultImagep.get()) && !reported)
        {
            reported = true;
            LL_WARNS("AeloStudio") << "Missing thumbnail for " << getName() << LL_ENDL;
        }
        const auto& image = usable(art) ? art : fallback;
        if (usable(image))
        {
            const S32 previewWidth = style.empty() ? artBox.getWidth() : artBox.getWidth() * 53 / 100;
            const F32 scale = llmin(F32(previewWidth) / F32(llmax(1, image->getWidth())),
                F32(artBox.getHeight()) / F32(llmax(1, image->getHeight())));
            const S32 width = ll_round(image->getWidth() * scale);
            const S32 height = ll_round(image->getHeight() * scale);
            image->draw(artBox.mLeft + (previewWidth - width) / 2, artBox.getCenterY() - height / 2, width, height);
        }
        if (!style.empty() && style != "pixel_blush")
        {
            const auto* design = premium ? AeloAppearance::findTheme(AeloAppearance::collectionThemes, style) :
                AeloAppearance::findTheme(AeloAppearance::originalThemes, style);
            if (design)
            {
                const auto themeSurface = premium ? AurexaPremium::surface(style, false) :
                    AeloAppearance::rgb(light ? design->light : design->dark);
                const auto trim = premium ? AurexaPremium::accent(style) :
                    AeloAppearance::rgb(light ? design->lightAccent : design->darkAccent);
                const LLColor4 ink = AeloAppearance::readable(trim, themeSurface, 3.f);
                const S32 x = artBox.mLeft + artBox.getWidth() * 55 / 100;
                const LLRect window(x, artBox.mTop - 15, artBox.mRight - 9, artBox.mBottom + 34);
                const LLRect dock(window.mLeft, window.mBottom - 4, window.mRight, artBox.mBottom + 7);
                AurexaProfileDraw::rounded(window, design->radius * .33f, themeSurface, themeSurface);
                AurexaProfileDraw::rounded(dock, design->radius * .33f, themeSurface, themeSurface);
                if (premium)
                {
                    AurexaAtelier::draw(style, "Frame", window, 1.f);
                    AurexaAtelier::draw(style, "Cradle", dock, .85f);
                }
                const S32 inset = llclamp(window.getWidth() / 9, 7, 12);
                gl_rect_2d(window.mLeft + inset, window.getCenterY() + 8, window.mRight - inset, window.getCenterY() + 5, ink % .72f);
                gl_rect_2d(window.mLeft + inset, window.getCenterY() + 1, window.getCenterX() + 6, window.getCenterY() - 1, ink % .48f);
                for (S32 index = 0; index < 3; ++index)
                {
                    const S32 center = dock.mLeft + (1 + 2 * index) * dock.getWidth() / 6;
                    const LLRect button(center - 8, dock.mTop - 2, center + 8, dock.mBottom + 2);
                    if (premium) AurexaPremium::buttonSurface(style, button, 1.f, index == 1, false, 0.f, true);
                    else AurexaProfileDraw::rounded(button, design->radius * .22f, ink % (index == 1 ? .78f : .35f), trim % .55f);
                }
            }
        }
        else if (!usable(image))
        {
            // A small window and dock provide a usable preview while the art loads.
            const S32 x = artBox.getCenterX(), y = artBox.getCenterY();
            const S32 width = artBox.getWidth() / 4;
            gl_rect_2d(x - width, y + 19, x + width, y - 12, edge % .35f);
            gl_rect_2d(x - width + 3, y + 16, x + width - 3, y - 9, surface);
            for (S32 button = -1; button <= 1; ++button)
            {
                const S32 left = x + button * 17 - 6;
                gl_rect_2d(left, y - 17, left + 12, y - 27, selected % .72f);
            }
        }
        if (hasFocus()) gl_rect_2d(box, selected, false);
    }

    bool active = false;
    bool reported = false;
    LLUIImagePtr art;
    LLUIImagePtr fallback;
    std::string shopPreview;
    std::string style;
    bool premium = false;
    bool light = false;
};

LLColor4 accent()
{
    const std::string premium=AurexaGlass::premiumStyle();
    if(!premium.empty())return AurexaPremium::accent(premium);
    const auto trialPreset = themePreset(AurexaGlass::previewTheme);
    const auto preset = trialPreset.empty() ? gSavedSettings.getString("AurexaThemePreset") : trialPreset;
    if (const auto style = AeloIncludedThemes::style(preset); style != AeloIncludedThemes::Style::None)
        return AeloIncludedThemes::colors(style).accent;
    if (preset == "aelo_blue") return LLColor4(.298f,.553f,1.f,1.f);          // #4C8DFF
    if (preset == "aelo_daylight_blue") return LLColor4(.184f,.420f,.769f,1.f); // #2F6BC4
    if (preset == "fluent_blue") return LLColor4(.0f,.36f,.72f,1.f);
    if (preset == "puppy_rose") return LLColor4(.64f,.26f,.39f,1.f);
    if (preset == "sugar_lilac") return LLColor4(.47f,.32f,.51f,1.f);
    if (preset == "coffee") return LLColor4(.79f,.65f,.47f,1.f);
    if (preset == "life_green") return LLColor4(.36f,.72f,.15f,1.f);
    if (preset == "desktop_blue") return LLColor4(.06f,.43f,.88f,1.f);
    if (preset == "chrome") return LLColor4(.86f,.89f,.94f,1.f);
    if (preset == "candy") return LLColor4(1.f,.45f,.70f,1.f);
    if (preset == "lavender") return LLColor4(.74f,.55f,.97f,1.f);
    if (preset == "cyber") return LLColor4(.32f,.89f,1.f,1.f);
    if (preset == "mint") return LLColor4(.27f,.83f,.69f,1.f);
    if (preset == "violet") return LLColor4(0.46f,0.30f,0.70f,1.f);
    if (preset == "ocean") return LLColor4(0.08f,0.44f,0.62f,1.f);
    if (preset == "rose") return LLColor4(0.68f,0.25f,0.41f,1.f);
    if (preset == "forest") return LLColor4(0.16f,0.46f,0.33f,1.f);
    if (preset == "custom")
    {
        LLColor4 c = gSavedSettings.getColor4("AurexaCustomAccent");
        for (S32 n=0;n<3;++n) c.mV[n] = std::isfinite(c.mV[n]) ? llclamp(c.mV[n],0.f,1.f) : 0.f;
        c.mV[3] = 1.f;
        return c;
    }
    return LLColor4(0.08f,0.08f,0.09f,1.f);
}
// Save the current dock tuning on departure; restore it on return. The normal
// themes continue sharing their existing arrangement and preferences.
void switchWorkspacePreferences(const std::string& previous, const std::string& next)
{
    const std::string old_key = AurexaLayout::toolbarFile(previous);
    const std::string new_key = AurexaLayout::toolbarFile(next);
    if (old_key == new_key) return;
    LLSD profiles = gSavedSettings.getLLSD("AurexaWorkspaceDockPreferences");
    LLSD current = LLSD::emptyMap();
    for (const char* name : {"AurexaDockSize", "AurexaDockIconScale", "AurexaDockAutoHide",
                            "AurexaDockMagnify", "AurexaDockZoom", "AurexaDockHideDelay"})
        if (auto control = gSavedSettings.getControl(name)) current[name] = control->getValue();
    profiles[old_key] = current;
    if (!profiles.has(new_key))
    {
        profiles[new_key] = current;
        if (AurexaLayout::independent(next))
        {
            profiles[new_key]["AurexaDockSize"] = next == "sims" ? 44 : (next == "lofi" || next == "windows11") ? 48 : 52;
            profiles[new_key]["AurexaDockAutoHide"] = next == "macos";
            profiles[new_key]["AurexaDockMagnify"] = next == "macos";
        }
    }
    for (LLSD::map_const_iterator it = current.beginMap(); it != current.endMap(); ++it)
        if (profiles[new_key].has(it->first))
            if (auto control = gSavedSettings.getControl(it->first)) control->setValue(profiles[new_key][it->first]);
    gSavedSettings.setLLSD("AurexaWorkspaceDockPreferences", profiles);
}
F32 luminance(const LLColor4& c)
{
    auto linear=[](F32 v){return v<=0.04045f ? v/12.92f : std::pow((v+0.055f)/1.055f,2.4f);};
    return .2126f*linear(c.mV[0])+.7152f*linear(c.mV[1])+.0722f*linear(c.mV[2]);
}
}
void AurexaTheme::initializeChatPreferences()
{
    if (!gSavedSettings.getBOOL("AurexaDashboardDefaultsApplied"))
    {
        gSavedSettings.setBOOL("AurexaDashboardTheme", true);
        // Keep deliberate custom colors; migrate only the old neutral default.
        if (gSavedSettings.getString("AurexaThemePreset") == "monochrome")
            gSavedSettings.setString("AurexaThemePreset", "mint");
        gSavedSettings.setBOOL("AurexaDashboardDefaultsApplied", true);
    }
    // Enable the requested presentation once for existing Aelo installs too.
    // Later choices in either this panel or native Preferences survive restart.
    if (!gSavedSettings.getBOOL("AurexaChatDefaultsApplied"))
    {
        gSavedSettings.setString("NotificationNearbyChatOptions", "toast");
        gSavedSettings.setBOOL("UseChatBubbles", true);
        gSavedSettings.setBOOL("AurexaChatDefaultsApplied", true);
    }
}

void AurexaTheme::apply()
{
    const bool white = AurexaGlass::lightSurface();
    const bool glass = true; // Modern now uses the complete dark native presentation too.
    LLColor4 chosen=accent();
    if (!previewingTheme()) gSavedSettings.setColor4("AurexaStartupAccent", chosen);
    LLColor4 dark(.04f+.12f*chosen.mV[0],.04f+.12f*chosen.mV[1],.04f+.12f*chosen.mV[2],1.f);
    LLColor4 surface(.97f+.03f*chosen.mV[0],.97f+.03f*chosen.mV[1],.97f+.03f*chosen.mV[2],1.f);
    LLColor4 ink = luminance(chosen) > .179f ? LLColor4::black : LLColor4::white;
    LLColor4 focus=chosen;
    while (luminance(focus) > .18f) { for(S32 n=0;n<3;++n) focus.mV[n]*=.9f; }
    auto& colors=LLUIColorTable::instance();
    colors.setColor("InventoryMouseOverColor", glass ? LLColor4(.20f,.30f,.28f,.85f) : LLColor4(.72f,.82f,1.f,.85f));
    colors.setColor("InventoryFocusOutlineColor", LLColor4(.72f,.82f,1.f,1.f));
    colors.setColor("AurexaControl",dark);
    colors.setColor("AurexaSelected",chosen);
    colors.setColor("AurexaSelectedInk",ink);
    colors.setColor("AurexaSurfaceTint",surface);
    colors.setColor("AurexaFocus",focus);
    colors.setColor("AurexaGlassTint", LLColor4(.72f+.28f*chosen.mV[0], .72f+.28f*chosen.mV[1], .72f+.28f*chosen.mV[2], 1.f));
    colors.setColor("AurexaText", glass ? LLColor4(.94f,.96f,1.f,1.f) : LLColor4(.08f,.10f,.14f,1.f));
    colors.setColor("AurexaMuted", glass ? LLColor4(.74f,.79f,.86f,1.f) : LLColor4(.32f,.35f,.40f,1.f));
    if (glass) colors.setColor("AurexaFocus", LLColor4(.55f+.45f*chosen.mV[0], .55f+.45f*chosen.mV[1], .55f+.45f*chosen.mV[2], 1.f));
    if (white)
    {
        colors.setColor("AurexaText", LLColor4(.12f,.15f,.19f,1.f));
        colors.setColor("AurexaMuted", LLColor4(.34f,.38f,.43f,1.f));
        colors.setColor("AurexaControl", LLColor4(.91f,.93f,.95f,1.f));
        colors.setColor("AurexaFocus", focus);
        colors.setColor("InventoryMouseOverColor", LLColor4(.76f,.83f,.87f,.55f));
        colors.setColor("InventoryFocusOutlineColor", focus);
    }
    if (AurexaGlass::lofi())
    {
        colors.setColor("AurexaText", LLColor4(.27f,.17f,.12f,1.f));
        colors.setColor("AurexaMuted", LLColor4(.36f,.26f,.19f,1.f));
        colors.setColor("AurexaControl", LLColor4(.91f,.85f,.74f,1.f));
        colors.setColor("AurexaSurfaceTint", LLColor4::white);
        colors.setColor("AurexaFocus", LLColor4(.43f,.28f,.18f,1.f));
        colors.setColor("InventoryMouseOverColor", LLColor4(.76f,.62f,.44f,.32f));
        colors.setColor("InventoryFocusOutlineColor", LLColor4(.43f,.28f,.18f,1.f));
    }
    if (AurexaGlass::cuteCollection())
    {
        const bool puppy = AurexaGlass::pupcore();
        const auto text = AeloAppearance::rgb(puppy ? 0x683049 : 0x503267);
        const auto paper = AeloAppearance::rgb(puppy ? 0xFFF0E5 : 0xFAF3FF);
        const auto trim = AeloAppearance::readable(chosen, paper, 3.f);
        colors.setColor("AurexaText", text);
        colors.setColor("AurexaMuted", AeloAppearance::rgb(puppy ? 0x825067 : 0x765889));
        colors.setColor("AurexaSurfaceTint", LLColor4::white);
        colors.setColor("AurexaControl", paper);
        colors.setColor("AurexaFocus", trim);
        colors.setColor("InventoryMouseOverColor", chosen % .22f);
        colors.setColor("InventoryFocusOutlineColor", trim);
    }
    if (const auto style = AurexaGlass::includedStyle(); style != AeloIncludedThemes::Style::None)
    {
        const auto colorset = AeloIncludedThemes::colors(style);
        colors.setColor("AurexaControl", colorset.surface);
        colors.setColor("AurexaSurfaceTint", LLColor4::white);
        colors.setColor("AurexaText", colorset.ink);
        colors.setColor("AurexaMuted", colorset.muted);
        colors.setColor("AurexaFocus", AeloAppearance::readable(chosen, colorset.surface, 3.f));
        colors.setColor("InventoryMouseOverColor", chosen % .28f);
        colors.setColor("InventoryFocusOutlineColor", AeloAppearance::readable(chosen, colorset.surface, 3.f));
    }
    if(!AurexaGlass::premiumStyle().empty()) {
        colors.setColor("AurexaSurfaceTint",LLColor4::white);
        colors.setColor("AurexaText",AurexaPremium::ink(AurexaGlass::premiumStyle()));
        colors.setColor("AurexaControl",AurexaPremium::surface(AurexaGlass::premiumStyle(),true));
        colors.setColor("AurexaMuted",white?LLColor4(.25f,.28f,.34f,1.f):LLColor4(.78f,.81f,.86f,1.f));
    }
    if (const auto style = AurexaGlass::premiumScene(); style != AeloPremiumScenes::Style::None)
    {
        const auto m = AeloPremiumScenes::materials(style);
        colors.setColor("AurexaMuted", m.muted);
        colors.setColor("AurexaFocus", m.accent);
        colors.setColor("AurexaSelected", m.accent);
        colors.setColor("AurexaSelectedInk", m.surface);
        colors.setColor("InventoryMouseOverColor", m.accent % .23f);
        colors.setColor("InventoryFocusOutlineColor", m.accent);
    }
    if(AurexaGlass::premiumStyle()=="contact_sheet") {
        colors.setColor("AurexaMuted",LLColor4(.34f,.30f,.27f,1.f));
        colors.setColor("AurexaSelected",AeloContactSheet::accent());
        colors.setColor("AurexaSelectedInk",LLColor4::white);
        colors.setColor("AurexaFocus",AeloContactSheet::accent());
        colors.setColor("InventoryMouseOverColor",AeloContactSheet::accent()%.20f);
        colors.setColor("InventoryFocusOutlineColor",AeloContactSheet::accent());
    }
    if(AurexaGlass::premiumStyle()=="pixel_blush") {
        const auto berry=AeloAppearance::rgb(0xA92D63);
        colors.setColor("AurexaMuted",AeloAppearance::rgb(0x87516C));
        colors.setColor("AurexaSelected",berry);
        colors.setColor("AurexaSelectedInk",AeloAppearance::rgb(0xFFF6EF));
        colors.setColor("AurexaFocus",berry);
        colors.setColor("InventoryMouseOverColor",berry%.14f);
        colors.setColor("InventoryFocusOutlineColor",berry);
    }
    if(AurexaGlass::premiumStyle()=="kitty_hotline") {
        // Pearl ceramic and blush enamel, with berry ink and rose selection.
        // Keep stock fields and inventory in the same palette as native chrome.
        const auto rose = AurexaPremium::accent("kitty_hotline");
        colors.setColor("AurexaMuted",AeloAppearance::rgb(0x8A5868));
        colors.setColor("AurexaSelected",rose);
        colors.setColor("AurexaSelectedInk",AeloAppearance::rgb(0xFFF1F3));
        colors.setColor("AurexaFocus",rose);
        colors.setColor("InventoryMouseOverColor",rose%.14f);
        colors.setColor("InventoryFocusOutlineColor",rose);
    }
    if(AurexaGlass::premiumStyle()=="moonveil") {
        colors.setColor("AurexaMuted",LLColor4(.68f,.68f,.68f,1.f));
        colors.setColor("AurexaSelected",LLColor4(.26f,.26f,.26f,1.f));
        colors.setColor("AurexaSelectedInk",LLColor4(.98f,.98f,.98f,1.f));
        colors.setColor("AurexaFocus",LLColor4(.80f,.80f,.80f,1.f));
        colors.setColor("InventoryMouseOverColor",LLColor4(.30f,.30f,.30f,.85f));
        colors.setColor("InventoryFocusOutlineColor",LLColor4(.80f,.80f,.80f,1.f));
    }
    if(AurexaGlass::premiumStyle()=="roleplay_survival") {
        colors.setColor("AurexaMuted",AurexaRPStyle::mutedColor);
        colors.setColor("AurexaSelected",AurexaRPStyle::raisedColor);
        colors.setColor("AurexaSelectedInk",AurexaRPStyle::inkColor);
    }
    // Remember authored values so switching back restores the existing theme.
    static std::map<std::string, LLColor4> originals;
    for (const char* name : {"ScrollBGStripeColor", "ScrollBgWriteableColor", "ScrollBgReadOnlyColor"})
    {
        if (!originals.count(name)) originals[name] = colors.getColor(name).get();
        colors.setColor(name, AurexaGlass::lofi() ? LLColor4(.58f,.41f,.26f,.12f) : white ? LLColor4(.79f,.83f,.87f,.20f) : glass ? LLColor4(.12f,.15f,.21f,.12f) : originals[name]);
    }
    // Premium activation/revocation also switches the separately saved dock file.
    if (gToolBarView && !previewingTheme()) gToolBarView->switchThemeLayout();
    AurexaThemePalette::refresh();
}

void LLFloaterAurexaTheme::selectTheme(const std::string& mode)
{
        static const std::set<std::string> allowed={"modern","dashboard","white_matte","glass","y2k","sims","macos","lofi","windows11","pupcore","cutecore","night_drive","porcelain","aelo_midnight","aelo_daylight"};
        if(!allowed.count(mode))return;
        gSavedPerAccountSettings.setString("AeloNativeThemeSelection","");
        gSavedPerAccountSettings.setBOOL("AeloNativeThemeMigrated",true);
        stopThemeTrial();
        if (AeloHudPack::canRemove()) AeloHudPack::select("");
        const bool new_included = AeloIncludedThemes::style(mode) != AeloIncludedThemes::Style::None;
        const std::string previous_style = AurexaGlass::decorativeStyle();
        gSavedPerAccountSettings.setBOOL("AurexaUsePremiumTheme",false);gSavedSettings.setString("AurexaActivePremiumTheme","");
        gSavedSettings.setString("AurexaDecorativeTheme", mode == "y2k" || mode == "sims" || mode == "macos" || mode == "lofi" || mode == "windows11" || mode == "pupcore" || mode == "cutecore" || new_included ? mode : "");
        const bool mockup = mode == "aelo_midnight" || mode == "aelo_daylight";
        gSavedSettings.setString("AeloMockupTheme", mockup ? mode : std::string());
        gSavedSettings.setBOOL("AurexaDashboardTheme", mode == "dashboard" || mode == "white_matte" || mockup);
        gSavedSettings.setBOOL("AurexaWhiteMatte", mode == "white_matte" || mode == "aelo_daylight");
        gSavedSettings.setBOOL("AurexaGlassTheme", mode == "glass");
        if (const auto preset = themePreset(mode); !preset.empty()) gSavedSettings.setString("AurexaThemePreset", preset);
        switchWorkspacePreferences(previous_style, mode);
        AurexaTheme::apply(); refresh();
        if (gToolBarView && !gToolBarView->switchThemeLayout())
            getChild<LLTextBox>("help")->setText(std::string("Theme applied. Toolbar layout could not be saved; your current buttons were kept."));
}

bool LLFloaterAurexaTheme::postBuild()
{
    const auto choices = [this](const char* name, const char* setting, std::initializer_list<const char*> labels)
    {
        auto* combo = getChild<LLComboBox>(name);
        S32 value = 0;
        for (const auto* label : labels) combo->add(label, LLSD(value++));
        combo->setValue(gSavedSettings.getS32(setting));
        combo->setCommitCallback([setting](LLUICtrl* control, const LLSD&)
        {
            gSavedSettings.setS32(setting, control->getValue().asInteger());
            AurexaThemePalette::refresh();
        });
    };
    choices("cursor_style", "AeloCursorStyle", {"Follow theme", "Viewer default", "Aelo", "Frosted", "Rose"});
    choices("appearance_shape", "AeloAppearanceShape", {"Theme default", "Rounded", "Capsule", "Compact"});
    choices("window_motion_level", "AeloWindowMotionLevel", {"Off", "Subtle", "Standard", "Rich"});
    choices("window_motion_style", "AeloWindowMotionStyle", {"Theme default", "Scale", "Genie", "Fade"});
    auto* profileAppearance = getChild<LLComboBox>("profile_appearance");
    profileAppearance->add("Full artwork", LLSD(0));
    profileAppearance->add("Subtle", LLSD(1));
    profileAppearance->add("Plain", LLSD(2));
    profileAppearance->setCommitCallback([](LLUICtrl* control, const LLSD&) {
        gSavedSettings.setS32("AeloProfileAppearance", control->getValue().asInteger());
    });
    profileAppearance->setValue(llclamp(gSavedSettings.getS32("AeloProfileAppearance"), 0, 2));
    getChild<LLButton>("window_motion_replay")->setClickedCallback([](LLUICtrl* button, const LLSD&)
    {
        if (!LLFloaterReg::isRegistered(motionPreviewName))
            LLFloaterReg::add(motionPreviewName, "floater_aelo_window_motion_preview.xml",
                (LLFloaterBuildFunc)&LLFloaterReg::build<LLFloaterWindowMotionPreview>);
        const AeloAppearance::ScopedWindowOrigin origin(button->calcScreenRect());
        LLFloaterReg::showInstance(motionPreviewName, LLSD(), false);
    });
    getChild<LLUICtrl>("reduce_motion")->setCommitCallback([](LLUICtrl*, const LLSD&) { AurexaThemePalette::refresh(); });
    getChild<LLUICtrl>("chat_frame_style")->setCommitCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterIMSessionTab::processChatHistoryStyleUpdate();
    });

    auto* chat_mode = getChild<LLComboBox>("nearby_chat_mode");
    chat_mode->add("Side popups when chat is hidden", LLSD("toast"));
    chat_mode->add("Flash toolbar", LLSD("flash"));
    chat_mode->add("Open conversations", LLSD("openconversations"));
    chat_mode->add("No notification", LLSD("noaction"));
    chat_mode->setCommitCallback([](LLUICtrl* control, const LLSD&) {
        gSavedSettings.setString("NotificationNearbyChatOptions", control->getValue().asString());
    });
    auto* preset=getChild<LLComboBox>("palette");
    preset->add("Fluent blue / Windows 11 inspired", LLSD("fluent_blue"));
    preset->add("Puppy rose", LLSD("puppy_rose"));
    preset->add("Sugar lilac", LLSD("sugar_lilac"));
    preset->add("Coffee / warm caramel", LLSD("coffee"));
    preset->add("Life green / Sims-inspired", LLSD("life_green"));
    preset->add("Desktop blue / macOS-inspired", LLSD("desktop_blue"));
    preset->add("Candy pink", LLSD("candy"));
    preset->add("Lavender", LLSD("lavender"));
    preset->add("Cyber cyan / Y2K", LLSD("cyber"));
    preset->add("Polished silver", LLSD("chrome"));
    preset->add("Mint / Dashboard", LLSD("mint"));
    preset->add("Monochrome",LLSD("monochrome"));
    preset->add("Violet",LLSD("violet"));
    preset->add("Ocean",LLSD("ocean"));
    preset->add("Rose",LLSD("rose"));
    preset->add("Forest",LLSD("forest"));
    preset->add("Instrument amber", LLSD("night_drive"));
    preset->add("Ceramic cobalt", LLSD("porcelain"));
    preset->add("Custom color",LLSD("custom"));
    preset->setCommitCallback([this](LLUICtrl* control,const LLSD&){
        gSavedSettings.setString("AurexaThemePreset",control->getValue().asString());
        AurexaTheme::apply(); refresh();
    });
    auto* swatch=getChild<LLColorSwatchCtrl>("accent");
    swatch->setCanApplyImmediately(false);
    swatch->setOnSelectCallback([this](LLUICtrl* control,const LLSD&){
        LLColor4 color(control->getValue()); color.mV[3]=1.f;
        gSavedSettings.setColor4("AurexaCustomAccent",color);
        gSavedSettings.setString("AurexaThemePreset","custom");
        AurexaTheme::apply(); refresh();
    });
    getChild<LLButton>("overhead_settings")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_overhead");
    });
    getChild<LLButton>("sound_settings")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_sounds");
    });
    getChild<LLButton>("beginner_guide")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        AurexaOnboarding::open(true);
    });
    getChild<LLButton>("dock_settings")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_dock");
    });
    getChild<LLButton>("reset")->setClickedCallback([this](LLUICtrl*,const LLSD&){
        const auto theme = AurexaGlass::decorativeStyle();
        gSavedSettings.setString("AurexaThemePreset",
            AeloIncludedThemes::style(theme) == AeloIncludedThemes::Style::None ? "monochrome" : theme);
        gSavedSettings.setColor4("AurexaCustomAccent",LLColor4(.46f,.30f,.70f,1.f));
        AurexaTheme::apply(); refresh();
    });
    getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*,const LLSD&){closeFloater();});
    getChild<LLButton>("preview_selected")->setToggleState(true);
    auto* family = getChild<LLComboBox>("button_family");
    family->setValue(std::to_string(gSavedSettings.getU32("AurexaButtonFamily")));
    family->setCommitCallback([](LLUICtrl* sender, const LLSD&)
    {
        gSavedSettings.setU32("AurexaButtonFamily", U32(llclamp(sender->getValue().asInteger(), 0, 5)));
    });
    setupUnifiedGallery();
    return true;
}
void LLFloaterAurexaTheme::refresh()
{
    const std::string selected = AurexaGlass::decorative() ? AurexaGlass::decorativeStyle() :
        !gSavedSettings.getString("AeloMockupTheme").empty() ? gSavedSettings.getString("AeloMockupTheme") :
        AurexaGlass::whiteMatte() ? "white_matte" : gSavedSettings.getBOOL("AurexaDashboardTheme") ? "dashboard" : gSavedSettings.getBOOL("AurexaGlassTheme") ? "glass" : "modern";
    getChild<LLTextBox>("help")->setText(std::string(selected == "aelo_midnight" ?
        "Aelo Midnight is the redesign: calm midnight glass, clear type and blue accents." : selected == "aelo_daylight" ?
        "Aelo Daylight is the redesign in white: bright panels, dark ink and blue accents." : selected == "night_drive" ?
        "Night Drive pairs satin graphite panels with amber-lit instrument switches." : selected == "porcelain" ?
        "Porcelain uses ivory enamel, cobalt rims, and softly recessed controls." : AurexaGlass::pupcore() ?
        "Pink Pupcore pairs strawberry satin, stitched docks, and a plush puppy clubhouse." : AurexaGlass::cutecore() ?
        "Cutecore pairs lilac stationery, ribbon seals, and a letter desk." : AurexaGlass::windows11() ?
        "Windows 11 inspired: pale mica surfaces, blue accents and a centered dock. Customize colors and sounds below." : AurexaGlass::lofi() ?
        "Lo-fi Cafe: paper panels, cocoa ink and a journal workspace. This theme remembers its own dock buttons and sizes." : AurexaGlass::sims() ?
        "Life workspace: avatar controls at lower left, actions along the bottom. Customize colors and dock size below." : AurexaGlass::macOS() ?
        "macOS Glass uses a frosted dock, translucent windows and traffic-light controls." :
        "Choose a palette, or click the color swatch for any custom color. Changes apply immediately."));
    auto* emblem = getChild<LLIconCtrl>("theme_emblem");
    emblem->setVisible(AurexaGlass::decorative());
    if (AurexaGlass::decorative()) emblem->setImage(AurexaGlass::themedImage("Emblem"));
    getChild<LLUICtrl>("glass_opacity")->setEnabled(AurexaGlass::macOS() || AurexaGlass::presentation() == "glass");
    auto* controlsLeft = getChild<LLUICtrl>("appearance_left_controls");
    controlsLeft->setValue(AurexaGlass::leftWindowControls());
    controlsLeft->setEnabled(!AurexaGlass::macOS());
    getChild<LLComboBox>("nearby_chat_mode")->setValue(gSavedSettings.getString("NotificationNearbyChatOptions"));
    getChild<LLComboBox>("palette")->setValue(gSavedSettings.getString("AurexaThemePreset"));
    getChild<LLColorSwatchCtrl>("accent")->setOriginal(accent());
}
void LLFloaterAurexaTheme::onOpen(const LLSD& key)
{
    getChild<LLComboBox>("profile_appearance")->setValue(llclamp(gSavedSettings.getS32("AeloProfileAppearance"), 0, 2));
    LLFloater::onOpen(key);
    if (gFloaterView)
        reshape(llclamp(gFloaterView->getRect().getWidth() - 24, 500, 1000),
                llclamp(gFloaterView->getRect().getHeight() - 24, 360, 734));
    if (key.asString() == "premium") setGalleryFilter("Premium");
    AeloHudPack::refreshShop();
    mGalleryDirty = true;
    AeloHudPack::scan();
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    refresh();
}

void LLFloaterAurexaTheme::openShopTheme(const std::string& id)
{
    if(const auto* native=AeloNativePremium::purchasedAs(id)){
        stopThemeTrial();getChild<LLLineEditor>("theme_search")->setText(std::string(native->name));
        setGalleryFilter("All");mGalleryDirty=true;return;
    }
    stopThemeTrial();
    getChild<LLLineEditor>("theme_search")->setText(LLStringExplicit(""));
    setGalleryFilter("All");
    mPendingGalleryPack = id;
    AeloHudPack::refreshShop();
    AeloHudPack::download(id);
}

void LLFloaterAurexaTheme::onClose(bool appQuitting)
{
    stopThemeTrial();
    LLFloater::onClose(appQuitting);
}

void LLFloaterAurexaTheme::startThemeTrial(const std::string& id, const std::string& name, bool pack)
{
    stopThemeTrial();
    mTrialTheme = id;
    mTrialName = name;
    mTrialPack = pack;
    mNextTrialUpdate = 0.;
    if (pack)
    {
        const auto selection = id.starts_with("local:") ? id.substr(6) : "shop:" + id;
        if (!AeloHudPack::preview(selection))
        {
            stopThemeTrial();
            LLSD args;
            args["MESSAGE"] = "This theme preview is currently unavailable.";
            LLNotificationsUtil::add("GenericAlertOK", args);
        }
    }
    else
    {
        AurexaGlass::previewTheme = id;
        AeloHudPack::preview("");
        mTrialVisible = true;
        AurexaTheme::apply();
    }
    updateThemeTrial();
}

void LLFloaterAurexaTheme::stopThemeTrial()
{
    if (mTrialTheme.empty()) return;
    const bool wasVisible = mTrialVisible;
    mTrialVisible = false;
    mTrialTheme.clear();
    mTrialName.clear();
    AurexaGlass::previewTheme.clear();
    AeloHudPack::endPreview();
    if (wasVisible)
    {
        AurexaTheme::apply();
        refresh();
    }
    getChild<LLPanel>("theme_trial")->setVisible(false);
    mGalleryDirty = true;
}

void LLFloaterAurexaTheme::updateThemeTrial()
{
    if (mTrialTheme.empty()) return;
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (now < mNextTrialUpdate) return;
    mNextTrialUpdate = now + .12;
    if (mTrialPack && mTrialVisible && !AeloHudPack::previewActive())
    {
        stopThemeTrial();
        return;
    }
    if (mTrialPack && !mTrialVisible && AeloHudPack::previewActive())
    {
        AeloHudPack::showPreview();
        mTrialVisible = true;
        AurexaTheme::apply();
    }
    auto* controls = getChild<LLPanel>("theme_trial");
    getChild<LLTextBox>("selected_theme")->setVisible(false);
    controls->setVisible(true);
    auto* label = controls->getChild<LLTextBox>("theme_trial_status");
    const auto& error = AeloHudPack::previewStatus();
    const auto message = mTrialVisible ? "Trying " + mTrialName : error.empty() ? "Preview unavailable." : error;
    if (label->getText() != message) label->setText(message);
    controls->getChild<LLButton>("theme_trial_apply")->setEnabled(mTrialVisible);
}

void LLFloaterAurexaTheme::setupUnifiedGallery()
{
    auto* filterPanel = getChild<LLPanel>("theme_filters");
    auto* sort = getChild<LLComboBox>("theme_sort");
    sort->add("Active first", LLSD("active"));
    sort->add("Name", LLSD("name"));
    sort->setCurrentByIndex(0);
    sort->setCommitCallback([this](LLUICtrl*, const LLSD&) { mGalleryDirty = true; });
    getChild<LLLineEditor>("theme_search")->setKeystrokeCallback([this](LLLineEditor*, void*) { mGalleryDirty = true; }, nullptr);
    getChild<LLLineEditor>("theme_search")->setCommitCallback([this](LLUICtrl*, const LLSD&) { mGalleryDirty = true; });
    S32 left = 0;
    constexpr std::array widths{35, 58, 44, 70, 93, 48, 46, 74};
    for (size_t index = 0; index < galleryFilters.size(); ++index)
    {
        if(!AeloHudPack::onlinePacksEnabled()&&std::string_view(galleryFilters[index])=="Downloaded")continue;
        LLButton::Params params;
        params.name(galleryFilters[index]);
        params.label(galleryFilters[index]);
        params.tool_tip(galleryFilters[index]);
        params.hover_hand_cursor(true);
        params.rect(LLRect(left, 30, left + widths[index], 0));
        auto* filter = LLUICtrlFactory::create<LLButton>(params);
        filter->setToggleState(index == 0);
        filter->setClickedCallback([this, filter](LLUICtrl*, const LLSD&) { setGalleryFilter(filter->getName()); });
        filterPanel->addChild(filter);
        left += widths[index] + 5;
    }
    auto* scroll = getChild<LLScrollContainer>("theme_grid_scroll");
    LLPanel::Params panel;
    panel.name("unified_theme_cards");
    panel.rect(LLRect(0, 438, 494, 0));
    auto* cards = LLUICtrlFactory::create<LLPanel>(panel);
    scroll->addChild(cards);
    getChild<LLButton>("theme_get_more")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_shop");
    });
    getChild<LLButton>("theme_wallpaper")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        LLFloaterReg::showInstance("aurexa_login_background");
    });
    getChild<LLButton>("theme_connect")->setClickedCallback([](LLUICtrl*, const LLSD&) { AurexaShopAccount::connect(); });
    getChild<LLButton>("theme_refresh")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        AeloNativePremium::reload();
        AeloHudPack::scan();
        AurexaShopAccount::refresh();
        AeloHudPack::refreshShop();
    });
    getChild<LLButton>("theme_import_folder")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        const auto folder = utf8str_to_wstring(AeloHudPack::folder());
        LLClipboard::instance().copyToClipboard(folder, 0, S32(folder.size()));
    });
    getChild<LLButton>("theme_import_folder")->setVisible(AeloHudPack::onlinePacksEnabled());
    if(!AeloHudPack::onlinePacksEnabled()){
        auto* refresh=getChild<LLButton>("theme_refresh");
        LLRect bounds=refresh->getRect();bounds.mRight=494;refresh->setRect(bounds);
        refresh->setLabel(LLStringExplicit("Refresh purchases"));
    }
    getChild<LLButton>("theme_trial_cancel")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        stopThemeTrial();
    });
    getChild<LLButton>("theme_trial_apply")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const auto id = mTrialTheme;
        const bool pack = mTrialPack;
        if (pack)
        {
            const bool applied = AeloHudPack::applyPreview();
            stopThemeTrial();
            if (!applied)
            {
                LLSD args;
                args["MESSAGE"] = "This theme could not be applied. Refresh the gallery and try again.";
                LLNotificationsUtil::add("GenericAlertOK", args);
            }
            return;
        }
        stopThemeTrial();
        if (AeloAppearance::findTheme(AeloAppearance::collectionThemes, id)) AurexaShop::applyTheme(id);
        else selectTheme(id);
    });
    setMinimizeCallback([this](LLUICtrl*, const LLSD& minimizing) {
        if (minimizing.asBoolean()) stopThemeTrial();
    });
}

void LLFloaterAurexaTheme::setGalleryFilter(std::string name)
{
    for (auto* filter : *getChild<LLPanel>("theme_filters")->getChildList())
        static_cast<LLButton*>(filter)->setToggleState(filter->getName() == name);
    mGalleryDirty = true;
}

void LLFloaterAurexaTheme::refreshUnifiedGallery()
{
    const F64 now = LLFrameTimer::getElapsedSeconds();
    if (!mGalleryDirty && now < mNextGallerySync) return;
    mNextGallerySync = now + .25;
    AeloHudPack::revision();
    const auto& shop = AeloHudPack::shopCatalog();
    const bool connected = AurexaShopAccount::linked();
    const auto packSelection = AeloHudPack::appliedSelection();
    const std::string active = !packSelection.empty() ? (packSelection.starts_with("shop:") ? packSelection.substr(5) : "local:" + packSelection) :
        !AurexaGlass::previewTheme.empty() ? mGalleryActive : AurexaGlass::presentation();
    U64 state = AeloHudPack::shopRevision();
    state = state * 31u + AeloHudPack::catalogRevision();
    state = state * 31u + connected;
    for (const auto& item : AeloAppearance::collectionThemes)
        state = state * 31u + AurexaShop::ownsTheme(std::string(item.id));
    for (const auto& item : shop)
        state = state * 31u + AurexaShopAccount::owns(item.id);
    auto* status = getChild<LLTextBox>("theme_grid_status");
    const std::string note = AeloHudPack::downloading() || AeloHudPack::active() || !mPendingGalleryPack.empty()
        ? AeloHudPack::status() : AurexaShop::themeStatus();
    if (status->getText() != note) status->setText(note);
    getChild<LLButton>("theme_connect")->setEnabled(!connected);
    const bool reveal = active != mGalleryActive;
    if (!mGalleryDirty && !reveal && state == mGalleryState &&
        (mPendingGalleryPack.empty() || AeloHudPack::downloading())) return;
    mGalleryDirty = false;
    mGalleryState = state;
    mGalleryActive = active;
    const auto* builtIn = AeloAppearance::findTheme(AeloAppearance::originalThemes, active);
    const auto* premium = AeloAppearance::findTheme(AeloAppearance::collectionThemes, active);
    const std::string activeName = !packSelection.empty() ? AeloHudPack::activeName() :
        builtIn ? std::string(builtIn->name) : premium ? std::string(premium->name) : std::string{};
    getChild<LLTextBox>("selected_theme")->setText(activeName.empty() ? "Selected theme" : "Selected: " + activeName);

    std::vector<ThemeCard> themes;
    for (const auto& theme : AeloAppearance::originalThemes)
    {
        const std::string id(theme.id);
        const bool light = id == "white_matte" || id == "aelo_daylight" || id == "porcelain" || id == "lofi" || id == "cutecore" ||
            id == "pupcore" || id == "sims" || id == "macos" || id == "windows11";
        themes.push_back({id, std::string(theme.name), "AurexaThemeCard_" + id, false, false, true, false, light});
    }
    for (const auto& theme : AeloAppearance::collectionThemes)
    {
        const std::string id(theme.id);
        themes.push_back({id, std::string(theme.name), "AurexaStudio70_" + id, false, true,
            AurexaShop::ownsTheme(id), false, AurexaPremium::light(id)});
    }
    for (const auto& item : shop)
        if(AeloHudPack::onlinePacksEnabled())
        themes.push_back({item.id, item.name, AeloHudPack::previewURL(item.id), true, item.price > 0,
            connected ? AurexaShopAccount::owns(item.id) : item.owned, AeloHudPack::downloaded(item.id), false,
            item.price, item.needsUpdate, item.artWarning});
    for (const auto& item : AeloHudPack::catalog())
        if(AeloHudPack::onlinePacksEnabled())
        themes.push_back({"local:" + item.id, item.name, "", false, false, true, true});
    const bool byName = getChild<LLComboBox>("theme_sort")->getValue().asString() == "name";
    std::stable_sort(themes.begin(), themes.end(), [&](const auto& first, const auto& second) {
        if ((first.id == active) != (second.id == active)) return first.id == active;
        return byName && first.name < second.name;
    });
    auto* filterPanel = getChild<LLPanel>("theme_filters");
    std::string filter = "All";
    for (auto* child : *filterPanel->getChildList())
        if (static_cast<LLButton*>(child)->getToggleState()) filter = child->getName();
    std::string query = getChild<LLLineEditor>("theme_search")->getText();
    LLStringUtil::toLower(query);
    auto* scroll = getChild<LLScrollContainer>("theme_grid_scroll");
    auto* cards = scroll->getChild<LLPanel>("unified_theme_cards");
    cards->deleteAllChildren();
    cards->reshape(494, 0, true);
    const LLSD favorites = gSavedSettings.getLLSD("AeloThemeFavorites");
    S32 index = 0;
    constexpr S32 width = 239, height = 163;
    for (const auto& item : themes)
    {
        auto lowerName = item.name;
        LLStringUtil::toLower(lowerName);
        const bool favorite = favorites[item.id].asBoolean();
        if ((!query.empty() && lowerName.find(query) == std::string::npos) ||
            (filter == "Owned" && !((item.premium && item.owned) || (!item.premium && item.downloaded))) ||
            (filter == "Free" && item.premium) || (filter == "Premium" && !item.premium) ||
            (filter == "Downloaded" && !item.downloaded) || (filter == "Light" && !item.light) ||
            (filter == "Dark" && item.light) || (filter == "Favorites" && !favorite)) continue;
        const S32 left = 4 + (index % 2) * (width + 8);
        const S32 top = -4 - (index / 2) * height;
        ++index;
        const bool applied = item.id == active;
        const bool locked = item.premium && !item.owned && !applied;
        const bool local = item.id.starts_with("local:");
        const auto apply = [this, item, locked, applied, local](LLUICtrl*, const LLSD&) {
            if (applied || item.needsUpdate) return;
            stopThemeTrial();
            if (item.shop)
            {
                if (!locked) mPendingGalleryPack = item.id;
                activateShopCard(item.id);
            }
            else if (local)
            {
                gSavedSettings.setBOOL("RPTopBarEnabled", true);
                AeloHudPack::select(item.id.substr(6));
            }
            else if (locked) LLFloaterReg::showInstance("aurexa_shop");
            else if (item.premium) AurexaShop::applyTheme(item.id);
            else selectTheme(item.id);
        };

        LLButton::Params preview;
        preview.name(item.id + "_thumb");
        preview.rect(LLRect(left, top, left + width, top - width / 2));
        preview.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT);
        preview.hover_hand_cursor(true);
        preview.tab_stop(false);
        auto* thumb = LLUICtrlFactory::create<GalleryThumbnail>(preview);
        thumb->active = applied;
        thumb->setClickedCallback(apply);
        thumb->setEnabled(!item.needsUpdate);
        thumb->style = item.shop || local ? "" : item.id;
        thumb->premium = item.premium && !item.shop && !local;
        thumb->light = item.light;
        const char* poster = AeloHudPack::posterImage(item.id);
        if (item.shop && !item.image.empty()) thumb->shopPreview = item.image;
        else if (poster && thumb->premium)
        {
            thumb->art = LLUI::getUIImage(poster);
            thumb->style.clear();
        }
        else if (!item.image.empty()) thumb->art = LLUI::getUIImage(item.image);
        if (poster && (item.shop || local)) thumb->fallback = LLUI::getUIImage(poster);
        cards->addChild(thumb);

        const auto label = [&](const std::string& text, LLRect rect, bool muted) {
            LLTextBox::Params params;
            params.rect(rect);
            params.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT);
            params.mouse_opaque(false);
            params.tool_tip(text);
            params.text_color(LLUIColorTable::instance().getColor(muted ? "AurexaMuted" : "AurexaText"));
            auto* view = LLUICtrlFactory::create<LLTextBox>(params);
            view->setText(text);
            cards->addChild(view);
        };
        label(item.name, LLRect(left + 4, top - 120, left + width - 4, top - 136), false);
        const std::string badge = item.needsUpdate ? "Needs update" : item.artWarning ? "Art warning" :
            applied ? "Active" : locked ? (item.price ? "L$" + std::to_string(item.price) : "Locked") :
            item.premium ? "Owned" : item.downloaded ? "Downloaded" : "Free";
        label(badge, LLRect(left + 4, top - 140, left + 86, top - 157), true);

        const auto action = [&](const std::string& title, const std::string& hint, S32 x, S32 span, auto handler) {
            LLButton::Params params;
            params.name("theme_card_action");
            params.label(title);
            params.tool_tip(hint);
            params.hover_hand_cursor(true);
            params.rect(LLRect(x, top - 136, x + span, top - 161));
            params.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT);
            auto* control = LLUICtrlFactory::create<LLButton>(params);
            control->setClickedCallback(handler);
            cards->addChild(control);
            return control;
        };
        const bool removable = applied && (item.shop || local);
        action("…", "Options for " + item.name, left + 85, 28,
            [this, item, favorite, removable, packSelection, badge](LLUICtrl* button, const LLSD&) {
                if (!LLMenuGL::sMenuContainer) return;
                auto* menu = mThemeCardMenu.get();
                if (!menu)
                {
                    LLContextMenu::Params params;
                    params.name("theme_card_actions");
                    menu = LLUICtrlFactory::create<LLContextMenu>(params);
                    LLMenuGL::sMenuContainer->addChild(menu);
                    mThemeCardMenu = menu->getHandle();
                }
                menu->deleteAllChildren();
                const auto add = [menu](const std::string& label, const LLUICtrl::commit_signal_t::slot_type& callback) {
                    LLMenuItemCallGL::Params params;
                    params.name(label);
                    params.label(label);
                    auto* entry = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
                    entry->setClickCallback(callback);
                    menu->addChild(entry);
                };
                add("Details", [item, badge](LLUICtrl*, const LLSD&) {
                    LLSD args;
                    args["MESSAGE"] = item.name + "\n" + badge + (item.premium ? " · Premium theme" : " · Free theme");
                    LLNotificationsUtil::add("GenericAlertOK", args);
                });
                add(favorite ? "Remove from favorites" : "Add to favorites",
                    [handle = getHandle(), id = item.id](LLUICtrl*, const LLSD&) {
                        LLSD updated = gSavedSettings.getLLSD("AeloThemeFavorites");
                        if (updated[id].asBoolean()) updated.erase(id);
                        else updated[id] = true;
                        gSavedSettings.setLLSD("AeloThemeFavorites", updated);
                        if (auto* floater = handle.get()) static_cast<LLFloaterAurexaTheme*>(floater)->mGalleryDirty = true;
                    });
                if (removable) add("Use previous theme…", [selection = packSelection](LLUICtrl*, const LLSD&) {
                    LLSD args;
                    args["MESSAGE"] = "Switch back to your previous theme?";
                    LLNotificationsUtil::add("GenericAlertYesCancel", args, LLSD(), [selection](const LLSD& notice, const LLSD& response) {
                        if (LLNotificationsUtil::getSelectedOption(notice, response) == 0 && AeloHudPack::appliedSelection() == selection)
                        {
                            AeloHudPack::select("");
                            AurexaThemePalette::refresh();
                        }
                        return false;
                    });
                });
                LLMenuGL::showPopup(button, menu, button->getLocalRect().mRight, 0);
            });
        if (!applied && !item.needsUpdate)
        {
            const std::string title = locked ? (item.shop ? "Buy" : "Find in shop") :
                item.shop && !item.downloaded ? "Download" : "Apply";
            if (!locked)
            {
                action("Try", "Temporarily preview " + item.name, left + 118, 45,
                    [this, item, local](LLUICtrl*, const LLSD&) { startThemeTrial(item.id, item.name, item.shop || local); });
                action(title, title, left + 168, 70, apply);
            }
            else action(title, title, left + 118, 120, apply);
        }
    }
    if (!index)
    {
        LLTextBox::Params empty;
        empty.rect(LLRect(4, -8, 490, -32));
        empty.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT);
        empty.text_color(LLUIColorTable::instance().getColor("AurexaMuted"));
        auto* label = LLUICtrlFactory::create<LLTextBox>(empty);
        label->setText(LLStringExplicit("No themes match your search."));
        cards->addChild(label);
    }
    const S32 contentHeight = llmax(438, ((index + 1) / 2) * height + 8);
    cards->reshape(494, contentHeight, true);
    if (reveal || (!mPendingGalleryPack.empty() && !AeloHudPack::downloading()))
    {
        scroll->getVisibleContentRect();
        scroll->scrollToShowRect(LLRect(0, contentHeight, 494, contentHeight - height));
        mPendingGalleryPack.clear();
    }
}

void LLFloaterAurexaTheme::activateShopCard(const std::string& id)
{
    for (const auto& item : AeloHudPack::shopCatalog())
    {
        if (item.id != id) continue;
        if (item.needsUpdate)
        {
            LLSD args;
            args["MESSAGE"] = "This theme needs an artwork update before it can be installed.";
            LLNotificationsUtil::add("GenericAlertOK", args);
            break;
        }
        const bool owns = AurexaShopAccount::linked() ? AurexaShopAccount::owns(id) : item.owned;
        if (item.price && !owns)
        {
            LLFloaterReg::showInstance("aurexa_shop");
            AurexaShopAccount::buy(id);
        }
        else
        {
            AeloHudPack::download(id);
        }
        break;
    }
}

void LLFloaterAurexaTheme::draw()
{
    auto* motionStatus = getChild<LLTextBox>("window_motion_status");
    const char* note = windowMotionStatus();
    if (motionStatus->getText() != note) motionStatus->setText(LLStringExplicit(note));
    getChild<LLTextBox>("selected_theme")->setVisible(mTrialTheme.empty());
    AurexaShop::syncThemes();
    updateThemeTrial();
    refreshUnifiedGallery();
    LLFloater::draw();
}

bool LLFloaterAurexaDock::postBuild()
{
    getChild<LLButton>("choose_tools")->setClickedCallback([](LLUICtrl*, const LLSD&) { LLFloaterReg::showInstance("aurexa_toolbar_tools"); });
    // Halo, Orbit or the classic toolbars. Halo and Orbit share the Orbit HUD.
    getChild<LLComboBox>("hud_layout")->setCommitCallback([](LLUICtrl* sender, const LLSD&)
    {
        const std::string choice = sender->getValue().asString();
        if (choice == "Classic") { gSavedSettings.setBOOL("RPTopBarEnabled", false); return; }
        gSavedSettings.setString("AeloHudLayout", choice == "Orbit" ? "Orbit" : "Halo");
        gSavedSettings.setBOOL("RPTopBarEnabled", true);
    });
    for (size_t i = 0; i < RPHudLayout::sizeSettings.size(); ++i)
    {
        const auto& spec = RPHudLayout::sizeSettings[i];
        getChild<LLSpinCtrl>("orbit_" + std::string(spec.key) + "_size")->setCommitCallback(
            [i](LLUICtrl* sender, const LLSD&)
            {
                RPTopBar::resizePart(RPHudLayout::Part(i), ll_round(F32(sender->getValue().asReal())));
            });
    }
    getChild<LLComboBox>("orbit_button")->setCommitCallback([this](LLUICtrl*, const LLSD&) { refreshButtonSize(); });
    getChild<LLSpinCtrl>("orbit_button_size")->setCommitCallback([this](LLUICtrl* sender, const LLSD&)
    {
        RPTopBar::resizeButton(getChild<LLComboBox>("orbit_button")->getValue().asString(),
            ll_round(F32(sender->getValue().asReal())));
    });
    getChild<LLButton>("orbit_button_reset")->setClickedCallback([this](LLUICtrl*, const LLSD&)
    {
        RPTopBar::resizeButton(getChild<LLComboBox>("orbit_button")->getValue().asString(), 0);
        refreshOrbitSizes();
    });
    getChild<LLUICtrl>("interface_scale")->setCommitCallback([](LLUICtrl*, const LLSD&) {
        if (gViewerWindow) gViewerWindow->requestResolutionUpdate();
    });
    getChild<LLButton>("reset_sizes")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        if (RPTopBar::enabled())
        {
            if (getChildView("halo_header_scale")->getVisible())
                gSavedSettings.getControl("AeloHaloHeaderScale")->resetToDefault(true);
            gSavedSettings.getControl("AeloActionBarScale")->resetToDefault(true);
            gSavedSettings.getControl("AeloLeftRailScale")->resetToDefault(true);
            RPTopBar::resetDockSizes();
            return;
        }
        gSavedSettings.setF32("UIScaleFactor", 1.f);
        gSavedSettings.setS32("AurexaDockSize", 48);
        gSavedSettings.setF32("AurexaDockIconScale", 1.f);
        if (gViewerWindow) gViewerWindow->requestResolutionUpdate();
    });
    getChild<LLButton>("workspace_layout")->setClickedCallback([](LLUICtrl*, const LLSD&) {
        if (RPTopBar::enabled()) RPTopBar::resetTools(RPTopBar::ToolDock::Action, true);
        else LLToolBarView::loadDefaultToolbars();
    });
    getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    refreshMode();
    return true;
}

void LLFloaterAurexaDock::refreshMode()
{
    mOrbit = RPTopBar::enabled();
    mHalo = mOrbit && gSavedSettings.getString("AeloHudLayout") == "Halo";
    getChild<LLComboBox>("hud_layout")->setValue(mHalo ? "Halo" : mOrbit ? "Orbit" : "Classic");
    for (const char* name : {"toolbar_layout", "interface_scale", "dock_size", "icon_style", "match_hud", "icon_scale",
        "dock_auto_hide", "dock_delay", "dock_magnify", "dock_zoom"})
        getChildView(name)->setVisible(!mOrbit);
    for (const char* name : {"action_bar_scale", "left_rail_scale", "orbit_sizes", "orbit_idle", "orbit_sounds", "orbit_labels", "orbit_topbar"})
        getChildView(name)->setVisible(mOrbit);
    getChild<LLTextBox>("intro")->setText(std::string(mOrbit ?
        "Scale whole bars or adjust individual button sizes below." :
        "Use a radial wheel or floating edge docks with any theme. Choose tools to add and arrange buttons."));
    getChild<LLButton>("choose_tools")->setLabel(std::string(mOrbit ? "Customize HUD…" : "Choose and arrange tools…"));
    getChild<LLButton>("workspace_layout")->setLabel(std::string(mHalo ? "Reset current Halo layout" : mOrbit ? "Reset current Orbit layout" : "Reset current wheel / dock layout"));
    getChild<LLButton>("reset_sizes")->setLabel(std::string(mOrbit ? "Reset HUD sizes" : "Reset sizes"));
    if (mOrbit) refreshOrbitSizes();
}

void LLFloaterAurexaDock::refreshOrbitSizes()
{
    for (size_t i = 0; i < RPHudLayout::sizeSettings.size(); ++i)
    {
        const auto& spec = RPHudLayout::sizeSettings[i];
        getChild<LLSpinCtrl>("orbit_" + std::string(spec.key) + "_size")->setValue(RPTopBar::partSize(RPHudLayout::Part(i)));
    }
    const LLSD buttons = RPTopBar::sizableButtons();
    auto* chooser = getChild<LLComboBox>("orbit_button");
    bool rebuild = buttons.size() != mSizableButtons.size();
    for (S32 i = 0; !rebuild && i < buttons.size(); ++i)
        rebuild = buttons[i]["id"].asString() != mSizableButtons[i]["id"].asString() ||
            buttons[i]["label"].asString() != mSizableButtons[i]["label"].asString();
    if (rebuild)
    {
        const auto current = chooser->getValue();
        chooser->removeall();
        for (auto it = buttons.beginArray(); it != buttons.endArray(); ++it)
            chooser->add((*it)["label"].asString(), (*it)["id"]);
        if (!chooser->setSelectedByValue(current, true)) chooser->setCurrentByIndex(0);
    }
    mSizableButtons = buttons;
    refreshButtonSize();
    mSizeRevision = RPTopBar::toolRevision();
}

void LLFloaterAurexaDock::refreshButtonSize()
{
    const auto selected = getChild<LLComboBox>("orbit_button")->getValue().asString();
    auto* size = getChild<LLSpinCtrl>("orbit_button_size");
    auto* reset = getChild<LLButton>("orbit_button_reset");
    const LLSD& options = mSizableButtons;
    for (auto it = options.beginArray(); it != options.endArray(); ++it)
        if ((*it)["id"].asString() == selected)
        {
            size->setEnabled(true);
            size->setValue((*it)["size"]);
            reset->setEnabled((*it)["custom"].asBoolean());
            return;
        }
    size->setEnabled(false);
    reset->setEnabled(false);
}

void LLFloaterAurexaDock::draw()
{
    static LLCachedControl<std::string> layout(gSavedSettings, "AeloHudLayout", "Halo");
    static LLCachedControl<bool> topBar(gSavedSettings, "AeloTopBar", true);
    if (mOrbit != RPTopBar::enabled() || mHalo != (mOrbit && layout() == "Halo")) refreshMode();
    auto* headerScale = getChildView("halo_header_scale");
    headerScale->setVisible(mHalo && !AeloHudPack::active() && AeloReferenceHeader::active);
    headerScale->setEnabled(topBar());
    if (mOrbit && mSizeRevision != RPTopBar::toolRevision()) refreshOrbitSizes();
    LLFloater::draw();
}


bool LLFloaterAurexaSounds::postBuild()
{
    auto* event = getChild<LLComboBox>("event");
    for (const auto& row : std::map<std::string, std::string>{
        {"All GUI clicks", "AurexaSoundButtons"}, {"Inventory dock button", "AurexaSoundInventory"},
        {"Animation override dock button", "AurexaSoundAO"}, {"Chat and people", "AurexaSoundChat"},
        {"Travel and places", "AurexaSoundTravel"}, {"Avatar and appearance", "AurexaSoundAppearance"}})
        event->add(row.first, LLSD(row.second));
    event->setValue("AurexaSoundButtons");
    event->setCommitCallback([this](LLUICtrl*, const LLSD&) { refreshSound(); });
    getChild<LLButton>("refresh_sounds")->setClickedCallback([this](LLUICtrl*, const LLSD&) { loadSounds(); });
    getChild<LLButton>("apply_sound")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const std::string event = getChild<LLComboBox>("event")->getValue().asString();
        gSavedSettings.setString(event, getChild<LLComboBox>("sound")->getValue().asString());
        if (event == "AurexaSoundButtons")
        {
            for (const char* group : {"AurexaSoundInventory", "AurexaSoundAO", "AurexaSoundChat",
                                     "AurexaSoundTravel", "AurexaSoundAppearance"})
                gSavedSettings.setString(group, "");
        }
        getChild<LLTextBox>("sound_status")->setText(std::string(event == "AurexaSoundButtons" ?
            "Applied to all GUI clicks. Group overrides cleared. Interface volume and mute still apply." :
            "Saved for this group. Interface volume and mute still apply."));
    });
    getChild<LLButton>("preview_sound")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        const std::string value = getChild<LLComboBox>("sound")->getValue().asString();
        if (value.empty()) make_ui_sound("UISndClick");
        else
        {
            // Use the same native UI audio path, including mute and volume.
            const std::string previous = gSavedSettings.getString("AurexaSoundPreview");
            gSavedSettings.setString("AurexaSoundPreview", value);
            make_ui_sound("AurexaSoundPreview");
            gSavedSettings.setString("AurexaSoundPreview", previous);
        }
    });
    getChild<LLButton>("use_theme_sounds")->setClickedCallback([this](LLUICtrl*, const LLSD&) {
        for (const char* name : {"AurexaSoundButtons", "AurexaSoundInventory", "AurexaSoundAO",
                                "AurexaSoundChat", "AurexaSoundTravel", "AurexaSoundAppearance"})
            gSavedSettings.setString(name, "");
        gSavedSettings.setBOOL("AurexaThemeClicks", true);
        refreshSound();
        getChild<LLTextBox>("sound_status")->setText(std::string("Theme sounds enabled everywhere. Switching themes changes the default click; interface mute and volume still apply."));
    });
    getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    return true;
}
void LLFloaterAurexaSounds::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key); loadSounds();
}
void LLFloaterAurexaSounds::loadSounds()
{
    auto* sounds = getChild<LLComboBox>("sound");
    sounds->removeall();
    sounds->add("Default / inherit all GUI clicks", LLSD(""));
    sounds->add("Aelo / soft pop (bundled)", LLSD("e7219c1a-2abb-4c4b-b9ed-11e1f125d19c"));
    for (const auto& sound : AurexaThemeClicks::sounds)
        if (!sound.isMessage())
            sounds->add(std::string(sound.label)+" / bundled", LLSD(sound.uuid));
    sounds->add("Silent", LLSD(LLUUID::null.asString()));
    LLInventoryModel::cat_array_t folders;
    LLInventoryModel::item_array_t items;
    gInventory.collectDescendents(gInventory.getRootFolderID(), folders, items, LLInventoryModel::EXCLUDE_TRASH);
    std::map<std::string, std::string> choices;
    for (const auto& item : items)
        if (item && item->getType() == LLAssetType::AT_SOUND && item->getAssetUUID().notNull())
            choices[item->getName() + "  [" + item->getAssetUUID().asString().substr(0,8) + "]"] = item->getAssetUUID().asString();
    for (const auto& choice : choices) sounds->add(choice.first, LLSD(choice.second));
    refreshSound();
    getChild<LLTextBox>("sound_status")->setText(std::to_string(choices.size()) + " inventory sounds available. Refresh after inventory finishes loading.");
}
void LLFloaterAurexaSounds::refreshSound()
{
    getChild<LLButton>("apply_sound")->setLabel(getChild<LLComboBox>("event")->getValue().asString() ==
        "AurexaSoundButtons" ? "Apply everywhere" : "Apply to group");
    auto* sounds = getChild<LLComboBox>("sound");
    std::string value = gSavedSettings.getString(getChild<LLComboBox>("event")->getValue().asString());
    if (const auto* click = AurexaThemeClicks::clickForChoice(value)) value = click->uuid;
    if (!sounds->setSelectedByValue(LLSD(value), true))
    {
        sounds->add("Saved sound (not in this inventory list)", LLSD(value));
        sounds->setValue(value);
    }
}


int LLFloaterAurexaToolbarTools::targetLocation() const
{
    return llclamp(getChild<LLComboBox>("target")->getValue().asInteger(),
        int(LLToolBarEnums::TOOLBAR_FIRST), int(LLToolBarEnums::TOOLBAR_LAST));
}

namespace
{
using OrbitDock = RPTopBar::ToolDock;
constexpr std::array<OrbitDock, 4> orbitDocks{
    OrbitDock::Left, OrbitDock::Right, OrbitDock::Action, OrbitDock::Overflow};

std::string orbitToolLabel(const std::string& name)
{
    if (const auto* shortcut = RPToolCatalog::find(name)) return shortcut->title;
    if (const auto* command = LLCommandManager::instance().getCommand(name))
        return LLTrans::getString(command->labelRef());
    return name;
}

void addToolRow(LLScrollListCtrl* list, const std::string& name, const std::string& label)
{
    LLSD row;
    row["value"] = name;
    row["columns"][0]["column"] = "name";
    row["columns"][0]["value"] = label;
    list->addElement(row);
}

class OrbitToolList final : public LLScrollListCtrl
{
public:
    // The XUI registry requires a distinct parameter type for each widget tag.
    struct Params : public LLInitParam::Block<Params, LLScrollListCtrl::Params> {};

    explicit OrbitToolList(const Params& params) : LLScrollListCtrl(params) {}

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        const auto* item = hitItem(x, y);
        const auto name = RPTopBar::presented() && item ? item->getValue().asString() : std::string();
        const bool handled = LLScrollListCtrl::handleMouseDown(x, y, mask);
        if (!name.empty() && !RPTopBar::reservedToolDock(name) && hasMouseCapture())
        {
            mName = name;
            mStartX = x;
            mStartY = y;
        }
        return handled;
    }

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        if (mName.empty() || !hasMouseCapture() ||
            (!mDragging && llmax(std::abs(x - mStartX), std::abs(y - mStartY)) < 5))
            return LLScrollListCtrl::handleHover(x, y, mask);
        mDragging = true;
        S32 screenX, screenY;
        localPointToScreen(x, y, &screenX, &screenY);
        const bool overEditor = inEditor(screenX, screenY);
        if (overEditor) RPTopBar::clearToolDrop();
        const bool valid = !overEditor && RPTopBar::previewToolDrop(screenX, screenY);
        getWindow()->setCursor(valid ? UI_CURSOR_ARROW : UI_CURSOR_NO);
        return true;
    }

    bool handleMouseUp(S32 x, S32 y, MASK mask) override
    {
        if (!mDragging) return LLScrollListCtrl::handleMouseUp(x, y, mask);
        S32 screenX, screenY;
        localPointToScreen(x, y, &screenX, &screenY);
        const auto name = mName;
        if (RPTopBar::presented() && !inEditor(screenX, screenY))
            if (!RPTopBar::dropTool(name, screenX, screenY) && getName() == "chosen")
                RPTopBar::removeTool(name);
        if (hasMouseCapture()) gFocusMgr.setMouseCapture(nullptr);
        return true;
    }

    void onMouseCaptureLost() override
    {
        mName.clear();
        mDragging = false;
        RPTopBar::clearToolDrop();
        LLScrollListCtrl::onMouseCaptureLost();
    }

private:
    bool inEditor(S32 x, S32 y) const
    {
        const auto* editor = LLFloaterReg::findInstance("aurexa_toolbar_tools");
        if (!editor) return false;
        LLRect screen;
        editor->localRectToScreen(editor->getLocalRect(), &screen);
        return screen.pointInRect(x, y);
    }

    std::string mName;
    S32 mStartX = 0, mStartY = 0;
    bool mDragging = false;
};
LLDefaultChildRegistry::Register<OrbitToolList> orbitToolListFactory("aurexa_orbit_tool_list");
}

void LLFloaterAurexaToolbarTools::configureMode()
{
    mOrbit = RPTopBar::enabled();
    mSignature.clear();
    auto* target = getChild<LLComboBox>("target");
    target->removeall();
    for (const auto dock : orbitDocks)
    {
        const int index = int(dock);
        const auto* caption = mOrbit ? RPTopBar::dockLabel(dock) :
            dock == OrbitDock::Left ? "Left dock" : dock == OrbitDock::Right ? "Right dock" :
            dock == OrbitDock::Action ? "Bottom dock" : "Tools wheel";
        target->add(caption, LLSD(std::to_string(index)));
    }
    target->setValue(!mOrbit && gToolBarView && gToolBarView->useRadial() ? "4" : "3");
    getChild<LLComboBox>("toolbar_layout")->setVisible(!mOrbit);
    getChild<LLComboBox>("hud_layout")->setValue(!gSavedSettings.getBOOL("RPTopBarEnabled") ? std::string("Classic") :
        gSavedSettings.getString("AeloHudLayout") == "Orbit" ? std::string("Orbit") : std::string("Halo"));
    getChild<LLTextBox>("layout_label")->setText(std::string(mOrbit ? "ORBIT LAYOUT PROFILE" : "ON SCREEN • ALL THEMES"));
    for (const char* name : {"orbit_profile", "dock_size", "undo_tools", "redo_tools", "reset_dock", "reset_tools"})
        getChildView(name)->setVisible(mOrbit);
    setTitle(mOrbit ? "Customize HUD" : "Aelo / Your tools");
}
std::string LLFloaterAurexaToolbarTools::signature() const
{
    if (!gToolBarView) return "";
    auto* toolbar = gToolBarView->getToolbar(LLToolBarEnums::EToolBarLocation(targetLocation()));
    if (!toolbar) return "";
    std::string result = std::to_string(targetLocation()) + ":" + std::to_string(LLCommandManager::instance().commandCount());
    for (const auto& id : toolbar->getCommandsList())
        result += id.uuid().asString();
    return result;
}
bool LLFloaterAurexaToolbarTools::postBuild()
{
    getChild<LLComboBox>("target")->setCommitCallback([this](LLUICtrl*, const LLSD&) { refresh(); });
    getChild<LLLineEditor>("search_tools")->setKeystrokeCallback([this](LLLineEditor*, void*) { refresh(); }, nullptr);
    for (const char* name : {"available", "chosen"})
    {
        auto* list = getChild<LLScrollListCtrl>(name);
        list->setCommitOnSelectionChange(true);
        list->setCommitCallback([this](LLUICtrl*, const LLSD&) { updateActions(); });
    }
    getChild<LLButton>("add_tool")->setClickedCallback([this](LLUICtrl*, const LLSD&) { change(0); });
    getChild<LLButton>("remove_tool")->setClickedCallback([this](LLUICtrl*, const LLSD&) { change(1); });
    getChild<LLButton>("move_up")->setClickedCallback([this](LLUICtrl*, const LLSD&) { change(-1); });
    getChild<LLButton>("move_down")->setClickedCallback([this](LLUICtrl*, const LLSD&) { change(2); });
    getChild<LLButton>("done")->setClickedCallback([this](LLUICtrl*, const LLSD&) { closeFloater(); });
    getChild<LLComboBox>("orbit_profile")->setCommitCallback([this](LLUICtrl* sender, const LLSD&)
    {
        RPTopBar::selectToolProfile(sender->getValue().asString());
        refresh();
    });
    getChild<LLSpinCtrl>("dock_size")->setCommitCallback([this](LLUICtrl* sender, const LLSD&)
    {
        RPTopBar::resizeDock(OrbitDock(targetLocation()), ll_round(F32(sender->getValue().asReal())));
        refresh();
    });
    for (const auto redo : {false, true})
        getChild<LLButton>(redo ? "redo_tools" : "undo_tools")->setClickedCallback([this, redo](LLUICtrl*, const LLSD&)
        {
            if (RPTopBar::undoTools(redo)) refresh();
        });
    for (const auto all : {false, true})
        getChild<LLButton>(all ? "reset_tools" : "reset_dock")->setClickedCallback([this, all](LLUICtrl*, const LLSD&)
        {
            RPTopBar::resetTools(OrbitDock(targetLocation()), all);
            refresh();
        });
    return true;
}
void LLFloaterAurexaToolbarTools::onOpen(const LLSD& key)
{
    LLFloater::onOpen(key);
    getChild<LLLineEditor>("search_tools")->setText(std::string());
    configureMode();
    refresh();
}
void LLFloaterAurexaToolbarTools::draw()
{
    if (RPTopBar::enabled() != mOrbit)
    {
        configureMode();
        refresh();
    }
    if (mOrbit)
    {
        if (RPTopBar::toolRevision() != mOrbitRevision ||
            RPTopBar::visibleTools(OrbitDock(targetLocation())) != mOrbitVisible) refreshOrbit();
    }
    else if (signature() != mSignature) refresh();
    LLFloater::draw();
}

bool LLFloaterAurexaToolbarTools::handleKeyHere(KEY key, MASK mask)
{
    if (mOrbit && mask == MASK_CONTROL && (key == 'Z' || key == 'Y') &&
        !getChild<LLLineEditor>("search_tools")->hasFocus() && !getChild<LLSpinCtrl>("dock_size")->hasFocus())
    {
        if (RPTopBar::undoTools(key == 'Y')) refreshOrbit();
        return true;
    }
    return LLFloater::handleKeyHere(key, mask);
}

void LLFloaterAurexaToolbarTools::refreshOrbit()
{
    const auto target = OrbitDock(targetLocation());
    const LLSD layout = RPTopBar::toolLayout();
    std::map<std::string, std::string> placements;
    for (const auto dock : orbitDocks)
    {
        const auto& list = layout[RPTopBar::dockKey(dock)];
        for (auto it = list.beginArray(); it != list.endArray(); ++it)
            placements[it->asString()] = RPTopBar::dockLabel(dock);
    }
    auto* available = getChild<LLScrollListCtrl>("available");
    auto* chosen = getChild<LLScrollListCtrl>("chosen");
    const LLSD selectedAvailable = available->getSelectedValue(), selectedChosen = chosen->getSelectedValue();
    available->deleteAllItems();
    chosen->deleteAllItems();
    std::string query = getChild<LLLineEditor>("search_tools")->getText();
    LLStringUtil::toLower(query);
    std::map<std::string, std::string> sorted;
    const auto add = [&](const std::string& name, const std::string& label)
    {
        std::string searchable = label + " " + name;
        if (const auto* shortcut = RPToolCatalog::find(name)) searchable += std::string(" ") + shortcut->keywords;
        LLStringUtil::toLower(searchable);
        if (searchable.find(query) != std::string::npos) sorted[label + '\n' + name] = name;
    };
    auto& manager = LLCommandManager::instance();
    for (U32 index = 0; index < manager.commandCount(); ++index)
        if (const auto* command = manager.getCommand(index); command && !command->executeFunctionName().empty())
        {
            if (command->executeFunctionName() == "Floater.ToggleOrBringToFront" &&
                !LLFloaterReg::isRegistered(command->executeParameters().asString())) continue;
            add(command->name(), orbitToolLabel(command->name()));
        }
    for (const auto& shortcut : RPToolCatalog::tools)
        if (shortcut.floater && LLFloaterReg::isRegistered(shortcut.floater)) add(shortcut.id, shortcut.title);
    for (const auto& [key, name] : sorted)
    {
        std::string title = key.substr(0, key.find('\n'));
        if (const auto* fixed = RPTopBar::reservedToolDock(name)) title += "  ✓ " + std::string(fixed);
        else if (const auto it = placements.find(name); it != placements.end()) title += "  ✓ " + it->second;
        addToolRow(available, name, title);
    }
    mOrbitVisible = RPTopBar::visibleTools(target);
    const auto& tools = layout[RPTopBar::dockKey(target)];
    for (S32 i = 0; i < tools.size(); ++i)
    {
        const auto name = tools[i].asString();
        addToolRow(chosen, name, std::to_string(i + 1) + ". " + orbitToolLabel(name) +
            (target != OrbitDock::Overflow && i >= mOrbitVisible ? "  · Overflow" : ""));
    }
    getChild<LLComboBox>("orbit_profile")->setValue(RPTopBar::toolProfile());
    getChild<LLSpinCtrl>("dock_size")->setEnabled(target != OrbitDock::Overflow);
    getChild<LLSpinCtrl>("dock_size")->setValue(RPTopBar::dockSize(target));
    getChild<LLTextBox>("tools_status")->setText(target == OrbitDock::Overflow ?
        "Open All tools from the action bar to see these tools." :
        llformat("%d on screen · %d in All tools · Changes save automatically.",
            mOrbitVisible, llmax(0, tools.size() - mOrbitVisible)));
    available->selectByValue(selectedAvailable);
    chosen->selectByValue(selectedChosen);
    mOrbitRevision = RPTopBar::toolRevision();
    updateOrbitActions();
}

void LLFloaterAurexaToolbarTools::updateOrbitActions()
{
    const auto target = OrbitDock(targetLocation());
    const LLSD layout = RPTopBar::toolLayout();
    const auto name = getChild<LLScrollListCtrl>("available")->getSelectedValue().asString();
    const int rank = getChild<LLScrollListCtrl>("chosen")->getFirstSelectedIndex();
    const auto& list = layout[RPTopBar::dockKey(target)];
    bool here = false, elsewhere = false;
    for (const auto dock : orbitDocks)
    {
        const auto& placed = layout[RPTopBar::dockKey(dock)];
        for (auto it = placed.beginArray(); it != placed.endArray(); ++it)
            if (it->asString() == name) (dock == target ? here : elsewhere) = true;
    }
    auto* add = getChild<LLButton>("add_tool");
    add->setLabel(std::string(elsewhere ? "Move here →" : "Add here →"));
    const auto* fixed = RPTopBar::reservedToolDock(name);
    add->setEnabled(!name.empty() && !here && !fixed);
    getChild<LLButton>("remove_tool")->setEnabled(rank >= 0);
    getChild<LLButton>("move_up")->setEnabled(rank > 0);
    getChild<LLButton>("move_down")->setEnabled(rank >= 0 && rank + 1 < list.size());
    const auto* command = LLCommandManager::instance().getCommand(name);
    getChild<LLTextBox>("tool_details")->setText(fixed ? "This navigation shortcut stays on the left rail." :
        command ? LLTrans::getString(command->tooltipRef()) : "Select a tool and choose where to put it.");
}
void LLFloaterAurexaToolbarTools::refresh()
{
    if (mOrbit) { refreshOrbit(); return; }
    if (!gToolBarView) return;
    auto* toolbar = gToolBarView->getToolbar(LLToolBarEnums::EToolBarLocation(targetLocation()));
    if (!toolbar) return;
    auto* available = getChild<LLScrollListCtrl>("available");
    auto* chosen = getChild<LLScrollListCtrl>("chosen");
    const LLSD selected_available = available->getSelectedValue(), selected_chosen = chosen->getSelectedValue();
    available->deleteAllItems(); chosen->deleteAllItems();
    std::string filter = getChild<LLLineEditor>("search_tools")->getText(); LLStringUtil::toLower(filter);
    std::map<std::string, LLCommand*> sorted;
    auto& manager = LLCommandManager::instance();
    for (U32 index = 0; index < manager.commandCount(); ++index)
    {
        auto* command = manager.getCommand(index);
        if (!command || command->executeFunctionName().empty()) continue;
        if (command->executeFunctionName() == "Floater.ToggleOrBringToFront" &&
            !LLFloaterReg::isRegistered(command->executeParameters().asString())) continue;
        const std::string label = LLTrans::getString(command->labelRef());
        std::string searchable = label + " " + command->name(); LLStringUtil::toLower(searchable);
        if (filter.empty() || searchable.find(filter) != std::string::npos) sorted[label + command->name()] = command;
    }
    for (const auto& entry : sorted)
    {
        auto* command = entry.second;
        LLSD row; row["value"] = command->name();
        row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = LLTrans::getString(command->labelRef()) + (toolbar->hasCommand(command->id()) ? "  (added)" : "");
        available->addElement(row);
    }
    S32 index = 0;
    for (const auto& id : toolbar->getCommandsList())
        if (auto* command = manager.getCommand(id))
        {
            LLSD row; row["value"] = command->name();
            row["columns"][0]["column"] = "name";
        row["columns"][0]["value"] = std::to_string(++index) + ". " + LLTrans::getString(command->labelRef());
            chosen->addElement(row);
        }
    available->selectByValue(selected_available); chosen->selectByValue(selected_chosen);
    getChild<LLTextBox>("tools_status")->setText(toolbar->isRadial() ?
        llformat("%d tools • %d wheel pages. Changes save automatically.", index, toolbar->getRadialPages()) :
        "Changes save automatically. Adding a tool moves it to this dock.");
    mSignature = signature();
    updateActions();
}
void LLFloaterAurexaToolbarTools::updateActions()
{
    if (mOrbit) { updateOrbitActions(); return; }
    if (!gToolBarView) return;
    auto* toolbar = gToolBarView->getToolbar(LLToolBarEnums::EToolBarLocation(targetLocation()));
    if (!toolbar) return;
    const std::string name = getChild<LLScrollListCtrl>("available")->getSelectedValue().asString();
    const std::string selected = getChild<LLScrollListCtrl>("chosen")->getSelectedValue().asString();
    const int rank = toolbar->getRankFromPosition(LLCommandId(selected));
    auto* command = LLCommandManager::instance().getCommand(LLCommandId(name));
    getChild<LLButton>("add_tool")->setEnabled(command && !toolbar->hasCommand(command->id()));
    getChild<LLButton>("add_tool")->setLabel(std::string("Add selected tool →"));
    getChild<LLButton>("remove_tool")->setEnabled(rank >= 0);
    getChild<LLButton>("move_up")->setEnabled(rank > 0);
    getChild<LLButton>("move_down")->setEnabled(rank >= 0 && rank + 1 < int(toolbar->getCommandsList().size()));
    getChild<LLTextBox>("tool_details")->setText(command ? LLTrans::getString(command->tooltipRef()) : "Select a tool, then choose Add. Your wheel and docks keep separate tool lists.");
}
void LLFloaterAurexaToolbarTools::change(int action)
{
    if (mOrbit)
    {
        const auto target = OrbitDock(targetLocation());
        auto* chosen = getChild<LLScrollListCtrl>("chosen");
        const auto name = (action == 0 ? getChild<LLScrollListCtrl>("available") : chosen)->getSelectedValue().asString();
        if (name.empty()) return;
        if (action == 1) RPTopBar::removeTool(name);
        else
        {
            const S32 rank = chosen->getFirstSelectedIndex();
            RPTopBar::placeTool(name, target, action == 0 ? -1 : llmax(0, rank + (action == -1 ? -1 : 1)));
        }
        refreshOrbit();
        if (action != 1) chosen->selectByValue(LLSD(name));
        updateOrbitActions();
        return;
    }
    if (!gToolBarView) return;
    const auto location = LLToolBarEnums::EToolBarLocation(targetLocation());
    auto* toolbar = gToolBarView->getToolbar(location);
    if (!toolbar) return;
    const std::string name = getChild<LLScrollListCtrl>(action == 0 ? "available" : "chosen")->getSelectedValue().asString();
    const LLCommandId id(name);
    if (!LLCommandManager::instance().getCommand(id)) return;
    if (action == 0)
    {
        if (!toolbar->hasCommand(id)) gToolBarView->addCommand(id, location);
        if (toolbar->isRadial()) toolbar->setRadialPage(toolbar->getRadialPages() - 1);
    }
    else
    {
        const int rank = toolbar->getRankFromPosition(id);
        if (rank < 0) return;
        if (action == 1) toolbar->removeCommand(id);
        else
        {
            const int next = llclamp(rank + (action == -1 ? -1 : 1), 0, int(toolbar->getCommandsList().size()) - 1);
            toolbar->removeCommand(id); toolbar->addCommand(id, next);
            if (toolbar->isRadial()) toolbar->setRadialPage(next / 8);
        }
    }
    gToolBarView->saveToolbars();
    refresh();
    if (action != 1) getChild<LLScrollListCtrl>("chosen")->selectByValue(LLSD(name));
    updateActions();
}
