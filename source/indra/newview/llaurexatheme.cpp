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
#include "llaurexashopapi.h"
#include "llaurexashopperf.h"
#include "llaurexaprofiledraw.h"
#include "llagent.h"
#include "llapp.h"
#include "llmodaldialog.h"
#include "llrootview.h"
#include "llstartup.h"
#include <chrono>
#include <functional>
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
#include "llaelotoolstrip.h"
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
constexpr std::array galleryFilters{"All", "Owned", "Free", "Premium", "Signature", "Downloaded", "Light", "Dark", "Favorites"};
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
    if (!AeloOriginMotion::enabled()) return "Off";
    if (AeloOriginMotion::level() == 0) return "Off";
    if (AeloOriginMotion::userReducedMotion()) return "Reduced motion · Fade";
    const bool systemReduced = AeloAppearance::tokens.reduceMotion;
    if (AeloOriginMotion::systemMotionLimited(systemReduced)) return "System motion off · Fade";
    switch (AeloOriginMotion::configuredSettings(systemReduced).style)
    {
        case AeloOriginMotion::Style::Scale: return "Smooth";
        case AeloOriginMotion::Style::Genie: return "Genie";
        case AeloOriginMotion::Style::Fade: return "Fade";
    }
    return "";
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
    bool signature = false;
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
        // Every Signature cover moves the whole time it is in view. It fades in over the still picture.
        LLRectf pose;
        const auto film = motionTheme.empty() ? LLUIImagePtr() : AurexaShop::signatureCover(motionTheme, pose);
        const F64 now = LLFrameTimer::getElapsedSeconds();
        if (!film) filmSince = -1.;
        else if (filmSince < 0.) filmSince = now;
        const F32 filmAlpha = film ? llclamp(F32((now - filmSince) / .25), 0.f, 1.f) : 0.f;
        const auto play = [&]
        {
            if (filmAlpha <= 0.f) return;
            const auto uv = AurexaProfileDraw::clippedCover(pose, 256, 128, artBox.getWidth(), artBox.getHeight());
            const LLColor4 tint = LLColor4::white % filmAlpha;
            AurexaProfileDraw::rounded(artBox, 5.f, tint, tint, film->getImage(), uv);
        };
        if (filmAlpha >= 1.f)
        {
            play();
            if (hasFocus()) gl_rect_2d(box, selected, false);
            return;
        }
        if(active && material && AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
           AeloNativePremium::Atelier::ready(*material) && artBox.getWidth()>48)
        {
            // Replay the actual loaded art without decoding seven inactive themes.
            namespace Art=AeloNativePremium::Atelier;
            const S32 tall=llmin(artBox.getHeight()*2/3,ll_round(artBox.getWidth()*92.f/360.f));
            const S32 deck=llmin(artBox.getHeight()-tall-4,ll_round(artBox.getWidth()*70.f/400.f));
            if(tall>8 && deck>4)
            {
                const auto base=AeloAppearance::rgb(material->body);
                AurexaProfileDraw::rounded(artBox,6.f,base,base);
                Art::banner(LLRect(artBox.mLeft,artBox.mTop,artBox.mRight,artBox.mTop-tall),4,1.f);
                const auto tray=Art::rect(artBox.getCenterX(),artBox.mBottom+deck/2+2,artBox.getWidth()-8,deck);
                Art::tray(*material,tray,1.f,false,deck);
                const S32 key=llmin(deck,(tray.getWidth()-2*deck)/5);
                for(S32 i=0;i<5;++i)
                    Art::sprite(AeloAtelier::Keys,Art::rect(tray.getCenterX()+(i-2)*key,tray.getCenterY(),key,key),1.f,i);
                if(hasFocus())gl_rect_2d(box,selected,false);
                return;
            }
        }
        if (!style.empty() && !premium && AeloAppearance::findTheme(AeloAppearance::originalThemes, style))
        {
            // Free themes show what they really look like, in their own colours.
            AeloStandard::miniature(artBox, AeloStandard::forTheme(style, AeloStandard::themeAccent(style)));
            if (hasFocus()) gl_rect_2d(box, selected, false);
            return;
        }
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
        if (wideCard && usable(image))
        {
            // Fit the whole card. The Signature picture also serves the 16:9
            // login selector, so crop its safe margins here without mutating it.
            const auto uv = AurexaProfileDraw::clippedCover(image->getClipRegion(), image->getWidth(),
                image->getHeight(), artBox.getWidth(), artBox.getHeight());
            AurexaProfileDraw::rounded(artBox, 5.f, LLColor4::white, LLColor4::white, image->getImage(), uv);
            play();
            if (hasFocus()) gl_rect_2d(box, selected, false);
            return;
        }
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
    const AeloAtelier::Profile* material=nullptr;
    LLUIImagePtr art;
    LLUIImagePtr fallback;
    std::string shopPreview;
    std::string style;
    bool premium = false;
    bool wideCard = false;
    std::string motionTheme;
    F64 filmSince = -1.;
    bool light = false;
};

// The garden sheet shares the Studio window. Keep the gallery's scroll and
// search state intact, and never keep a pointer to a disposable gallery card.
class KoiGardenSettings final : public LLPanel
{
public:
    explicit KoiGardenSettings(LLScrollContainer& gallery)
        : LLPanel(LLPanel::Params()), mGallery(gallery)
    {
        setName("koi_garden_settings");
        setShape(gallery.getRect());
        setFollowsAll();
        setFocusRoot(true);
        setMouseOpaque(true);
        for (size_t i = 0; i < mKeys.size(); ++i)
        {
            LLButton::Params p;
            p.name(labels[i]);
            p.label(labels[i]);
            p.tool_tip(labels[i]);
            p.is_toggle(i < settings.size());
            p.hover_hand_cursor(true);
            p.tab_stop(true);
            mKeys[i] = LLUICtrlFactory::create<LLButton>(p);
            addChild(mKeys[i]);
        }
        mKeys[3]->setClickedCallback([this](LLUICtrl*, const LLSD&) { apply(); });
        mKeys[4]->setClickedCallback([this](LLUICtrl*, const LLSD&) { dismiss(); });
    }

    void open()
    {
        for (size_t i = 0; i < settings.size(); ++i)
            mKeys[i]->setToggleState(gSavedSettings.getBOOL(settings[i]));
        mLast = LLFrameTimer::getElapsedSeconds();
        mGallery.setVisible(false);
        setVisible(true);
        mKeys[0]->setFocus(true);
    }

    void dismiss()
    {
        setFocus(false);
        setVisible(false);
        mGallery.setVisible(true);
    }

    bool handleKeyHere(KEY key, MASK mask) override
    {
        if (key == KEY_ESCAPE) { dismiss(); return true; }
        return LLPanel::handleKeyHere(key, mask);
    }

    void draw() override
    {
        // Project both the interactive controls and their painting through the
        // same transform, including when Studio shrinks to its minimum height.
        const auto area = getLocalRect();
        const F32 scale = llclamp(llmin((area.getWidth()-16)/514.f, (area.getHeight()-16)/537.f), .1f, 1.f);
        const S32 x = area.getCenterX() - ll_round(257.f*scale);
        const S32 y = area.getCenterY() + ll_round(268.5f*scale);
        const auto box = [&](S32 left, S32 top, S32 w, S32 h)
        {
            return LLRect(x + ll_round(left*scale), y - ll_round(top*scale),
                          x + ll_round((left+w)*scale), y - ll_round((top+h)*scale));
        };
        const auto* serif = LLFontGL::getFont(LLFontDescriptor("AurexaCafe", "Medium", LLFontGL::BOLD));
        if (!serif) serif = LLFontGL::getFontSansSerifBold();
        const auto print = [&](const char* label, const LLRect& rect, F32 size, const LLColor4& color, bool left = false)
        {
            const auto* face = LLFontGL::scaledWindowFont(serif, size * scale / llmax(1, serif->getLineHeight()));
            face->renderUTF8(label, 0, F32(left ? rect.mLeft : rect.getCenterX()), F32(rect.getCenterY()), color,
                left ? LLFontGL::LEFT : LLFontGL::HCENTER, LLFontGL::VCENTER,
                LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, rect.getWidth(), nullptr, true);
        };
        const LLColor4 jade(.025f,.18f,.14f,1.f), silk(1.f,.94f,.81f,1.f), ink(.16f,.1f,.07f,1.f);
        const auto paint = [&](const char* name, const LLRect& rect, const LLColor4& fallback)
        {
            if (const auto image = LLUI::getUIImage(name); ready(image)) { image->draw(rect); return true; }
            AurexaProfileDraw::rounded(rect, 14.f*scale, fallback, fallback);
            return false;
        };
        gl_rect_2d(area, LLColor4(.015f,.065f,.055f,.62f));
        if (!paint("AeloKoiWindow", box(0,0,514,537), silk))
            AurexaProfileDraw::rounded(box(4,7,490,59), 14.f*scale, jade, jade);
        print("Koi Garden", box(90,9,330,59), 35.f, silk);
        const LLRect pond = box(30,85,440,140);
        paint("AeloKoiPond", pond, jade);
        drawPond(pond, scale);

        S32 mx = 0, my = 0;
        LLUI::getInstance()->getMousePositionLocal(this, &mx, &my);
        const auto seat = [&](size_t i, const LLRect& rect)
        {
            auto* button = mKeys[i];
            if (button->getRect() != rect) button->setShape(rect);
            const bool over = rect.pointInRect(mx,my);
            if (button->hasFocus() || over || button->hasMouseCapture())
            {
                const LLColor4 color = i < settings.size() ? jade : silk;
                const auto tint = color % (button->hasMouseCapture() ? .19f : .08f);
                AurexaProfileDraw::rounded(rect, 10.f*scale, tint, tint);
                if (button->hasFocus())
                    gl_line_2d(rect.mLeft+6,rect.mBottom+2,rect.mRight-6,rect.mBottom+2,color%.8f);
            }
        };
        for (S32 i = 0; i < 3; ++i)
        {
            const S32 top = 234 + 57*i;
            const auto row = box(38,top,422,55);
            seat(i,row);
            print(labels[i], box(44,top,304,55), 25.f, ink, true);
            const bool on = mKeys[i]->getToggleState();
            const auto well = box(368,top+10,92,36);
            if (!paint(on ? "AeloKoiSwitchOn" : "AeloKoiSwitchOff", well, on ? jade : silk))
                print(on ? "ON" : "OFF", well, 18.f, on ? silk : ink);
            gl_line_2d(row.mLeft,row.mBottom-1,row.mRight,row.mBottom-1,ink%.26f);
        }
        const auto applyBox = box(109,427,256,52);
        paint("AeloKoiApply", applyBox, jade);
        seat(3, applyBox);
        print(labels[3],applyBox,25.f,silk);
        const auto closeBox = box(432,16,44,44);
        seat(4,closeBox);
        print("×",closeBox,30.f,silk);
        // The children own tab order, shortcuts, press capture, toggles and
        // tooltips. Their themed faces were painted above, once, with the sheet.
    }

private:
    inline static constexpr std::array settings{"AeloKoiWaterRipples", "AeloKoiPetalDrift", "AeloKoiGardenSounds"};
    inline static constexpr std::array labels{"Water ripples", "Petal drift", "Garden sounds", "Apply theme", "Close"};
    LLScrollContainer& mGallery;
    std::array<LLButton*,5> mKeys{};
    F64 mLast = 0.;
    F32 mTime = 0.f;

    static bool ready(const LLUIImagePtr& image)
    {
        if (!image || !image->getImage()) return false;
        const auto* fetched = dynamic_cast<const LLViewerFetchedTexture*>(image->getImage().get());
        return !fetched || (!fetched->isMissingAsset() && fetched->getDiscardLevel() >= 0 &&
                            fetched != LLViewerFetchedTexture::sDefaultImagep.get());
    }

    void apply()
    {
        // Ownership can change while this page is open. Preview switches are
        // local to the sheet until the regular shop path accepts the selection.
        if (!AurexaShop::ownsTheme("koi_garden"))
        {
            dismiss();
            LLFloaterReg::showInstance("aurexa_shop");
            return;
        }
        AurexaShop::applyTheme("koi_garden");
        if (gSavedSettings.getString("AurexaActivePremiumTheme") != "koi_garden")
        {
            LLSD args;
            args["MESSAGE"] = "Theme purchases are still syncing. Please try again in a moment.";
            LLNotificationsUtil::add("GenericAlertOK",args);
            return;
        }
        for (size_t i = 0; i < settings.size(); ++i)
            gSavedSettings.setBOOL(settings[i], mKeys[i]->getToggleState());
        dismiss();
    }

    void drawPond(const LLRect& pond, F32 scale)
    {
        const F64 now = LLFrameTimer::getElapsedSeconds();
        const bool animate = AeloAppearance::tokens.premiumMotion && !AeloAppearance::tokens.reduceMotion &&
                             gFocusMgr.getAppHasFocus();
        if (animate)
        {
            AeloAppearance::premiumArtPainted = true;
            mTime += F32(llclamp(now - mLast, 0., .08));
        }
        mLast = now;
        const auto fish = LLUI::getUIImage("AeloKoiFish");
        const F32 cx = F32(pond.getCenterX()), cy = F32(pond.getCenterY());
        if (ready(fish))
        {
            for (S32 i = 0; i < 2; ++i)
            {
                // Opposite points on a tilted oval keep both koi clear of the
                // bank. Rotate around the painted body, following the tangent.
                const F32 t = mTime*.52f - .78f + i*3.14159265f;
                const F32 s = std::sin(t), c = std::cos(t);
                const F32 heading = std::atan2(35.f*s + 6.f*c,100.f*c) + .16f;
                AurexaProfileDraw::Placed position(cx + scale*100.f*s, cy + scale*(6.f*s-35.f*c),
                    heading*57.29578f, .70f*scale, .70f*scale);
                fish->draw(-62,-70,128,128);
            }
        }
        if (!animate) return;
        if (mKeys[0]->getToggleState())
        {
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            for (S32 i = 0; i < 4; ++i)
            {
                const F32 phase = std::fmod(mTime*.49f+i*.25f,1.f);
                const F32 dx = (i & 1) ? 79.f : -56.f;
                AurexaProfileDraw::Placed center(cx+scale*dx,cy+scale*dx*.16f,0.f,scale,scale*.52f);
                gGL.color4f(1.f,.96f,.77f,.67f*std::sin(phase*3.14159265f));
                gl_circle_2d(0.f,0.f,6.f+phase*33.f,40,false);
            }
            gGL.color4f(1.f,1.f,1.f,1.f);
        }
        if (mKeys[1]->getToggleState())
        {
            for (S32 i = 0; i < 5; ++i)
            {
                const F32 phase = std::fmod(.16f*mTime + i*.21f,1.f);
                const auto color = LLColor4(1.f,.66f,.68f,.95f*std::sin(phase*3.14159265f));
                AurexaProfileDraw::Placed petal(cx+scale*(-166.f+i*70.f+phase*38.f),
                    cy+scale*(52.f-phase*104.f+5.f*std::sin(mTime+i)),phase*320.f+i*29.f,scale,scale);
                AurexaProfileDraw::ellipse(LLRect(-6,3,6,-3),color);
            }
        }
    }
};

LLColor4 accent()
{
    const std::string premium=AurexaGlass::premiumStyle();
    if(!premium.empty())return AurexaPremium::accent(premium);
    return AurexaTheme::accentFor(AurexaThemePalette::key());
}

// A chosen palette colour, or nothing while the theme keeps its own.
bool presetAccent(const std::string& preset, LLColor4& out)
{
    const auto color = [&preset]() -> LLColor4
    {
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
    if (preset == "monochrome") return LLColor4(.5f,.5f,.5f,1.f);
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
    return LLColor4(0.f,0.f,0.f,0.f);
    };
    out = color();
    return out.mV[3] > 0.f;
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
LLColor4 AurexaTheme::accentFor(const std::string& theme)
{
    if (theme == "murmur") return AeloAppearance::rgb(0xE85A40);
    if (theme == "thorn") return AeloAppearance::rgb(0xEC4A4D);
    if (theme == "vesper") return AeloAppearance::rgb(0xBDAFD8);
    if (theme == "seam") return AeloAppearance::rgb(0xDE6060);
    if (theme == "void") return AeloAppearance::rgb(0xB49AFF);
    if (theme == "paradox") return AeloAppearance::rgb(0x6A4FD0);
    if (theme == "mono") return AeloAppearance::rgb(0xECEDFF);
    if (theme == "frequency") return AeloAppearance::rgb(0x61E6FF);
    if (theme == "chroma") return AeloAppearance::chromaAccent();
    // Trying a theme on shows it in its own colours.
    LLColor4 chosen;
    if (AurexaGlass::previewTheme.empty() && presetAccent(gSavedSettings.getString("AurexaThemePreset"), chosen))
        return chosen;
    return AeloStandard::themeAccent(theme);
}

void AurexaTheme::initializeChatPreferences()
{
    // The free themes have colours of their own now. A palette that only came
    // with a theme gives way to them once; one you picked yourself stays.
    if (!gSavedSettings.getBOOL("AeloThemeOwnColors"))
    {
        gSavedSettings.setBOOL("AeloThemeOwnColors", true);
        static const std::set<std::string> came_along{"monochrome", "mint", "aelo_blue", "aelo_daylight_blue", "cyber",
            "life_green", "desktop_blue", "fluent_blue", "puppy_rose", "sugar_lilac", "coffee", "night_drive", "porcelain"};
        if (came_along.count(gSavedSettings.getString("AurexaThemePreset")))
            gSavedSettings.setString("AurexaThemePreset", "theme");
    }
    if (!gSavedSettings.getBOOL("AurexaDashboardDefaultsApplied"))
    {
        gSavedSettings.setBOOL("AurexaDashboardTheme", true);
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

#include "llaelothemetrial.inc"

void AurexaTheme::apply()
{
    AeloAppearance::wildCardDark = gSavedSettings.getBOOL("AeloWildCardDark");
    AeloAppearance::typesetPaper = gSavedSettings.getBOOL("AeloTypesetPaper");
    const bool premium = !AurexaGlass::premiumStyle().empty();
    if (!premium) AurexaThemePalette::useStandardLook(AurexaThemePalette::key());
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
    if (!premium)
    {
        const auto& look = AeloStandard::look;
        colors.setColor("AurexaText", look.ink);
        colors.setColor("AurexaMuted", look.muted);
        colors.setColor("AurexaControl", look.raised);
        colors.setColor("AurexaSelected", look.accent);
        colors.setColor("AurexaSelectedInk", look.onAccent);
        colors.setColor("AurexaSurfaceTint", LLColor4::white);
        colors.setColor("AurexaFocus", look.accent);
        colors.setColor("InventoryMouseOverColor", look.hover);
        colors.setColor("InventoryFocusOutlineColor", look.accent);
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
    if (const auto style = AurexaGlass::premiumStyle();
        AeloNativePremium::isSignature(style) && !AeloNativePremium::isMeridian(style))
    {
        const auto page = AeloNativePremium::Isoline::paper(style);
        const auto accentInk = (AeloNativePremium::isTrace(style) || page.signatureFinish()) ? AurexaPremium::accent(style) :
            page.sidekick ? AeloNativePremium::Sidekick::cobalt() : page.ink;
        colors.setColor("AurexaControl", page.face);
        colors.setColor("AurexaText", page.ink);
        colors.setColor("AurexaMuted", page.muted);
        colors.setColor("AurexaSelected", accentInk);
        colors.setColor("AurexaSelectedInk", page.face);
        colors.setColor("AurexaFocus", accentInk);
        colors.setColor("InventoryMouseOverColor", accentInk % .10f);
        colors.setColor("InventoryFocusOutlineColor", accentInk);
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
    if(AurexaGlass::premiumStyle()=="koi_garden") {
        const auto jade=AurexaPremium::accent("koi_garden");
        colors.setColor("AurexaMuted",AeloAppearance::rgb(0x536355));
        colors.setColor("AurexaSelected",jade);
        colors.setColor("AurexaSelectedInk",AeloAppearance::rgb(0xFAF0DA));
        colors.setColor("AurexaFocus",jade);
        colors.setColor("InventoryMouseOverColor",jade%.14f);
        colors.setColor("InventoryFocusOutlineColor",jade);
    }
    if(AurexaGlass::premiumStyle()=="ink_mischief") {
        const auto cobalt=AurexaPremium::accent("ink_mischief");
        colors.setColor("AurexaMuted",AeloAppearance::rgb(0x62584D));
        colors.setColor("AurexaSelected",cobalt);
        colors.setColor("AurexaSelectedInk",AeloAppearance::rgb(0xF2E2C8));
        colors.setColor("AurexaFocus",cobalt);
        colors.setColor("InventoryMouseOverColor",cobalt%.14f);
        colors.setColor("InventoryFocusOutlineColor",cobalt);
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
        colors.setColor(name, !premium ? AeloStandard::look.ink % .04f : white ? LLColor4(.79f,.83f,.87f,.20f) : glass ? LLColor4(.12f,.15f,.21f,.12f) : originals[name]);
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
        // A theme arrives in its own colours; a palette is picked afterwards.
        gSavedSettings.setString("AurexaThemePreset", "theme");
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
    choices("cursor_style", "AeloCursorStyle", {"Follow theme", "Off (normal)", "Aelo", "Frosted", "Rose"});
    choices("appearance_shape", "AeloAppearanceShape", {"Theme default", "Rounded", "Capsule", "Compact"});
    choices("window_corners", "AeloWindowCorners", {"Theme default", "Square", "Round"});
    choices("window_motion_level", "AeloWindowMotionLevel", {"Off", "Subtle", "Standard", "Rich"});
    choices("window_motion_style", "AeloWindowMotionStyle", {"Theme default", "Smooth", "Genie", "Fade"});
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
    preset->add("Theme's own colors", LLSD("theme"));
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
        gSavedSettings.setString("AurexaThemePreset", "theme");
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
    const auto mockup = AurexaGlass::mockupStyle();
    const std::string selected = AurexaGlass::decorative() ? AurexaGlass::decorativeStyle() :
        !mockup.empty() ? mockup :
        AurexaGlass::whiteMatte() ? "white_matte" : gSavedSettings.getBOOL("AurexaDashboardTheme") ? "dashboard" : gSavedSettings.getBOOL("AurexaGlassTheme") ? "glass" : "modern";
    static const std::map<std::string, std::string> notes{
        {"rift", "RIFT · Hold the crystal for Starfall. Drag to a tool, click to fold or scroll for pins."},
        {"graffiti", "Graffiti · Click the chameleon to drop the beat. Click the yellow cap for All tools. Drag a creature up to save it as a spray shortcut."},
        {"switchboard", "Switchboard · Drag a cord from one lamp to another, or to a friend. Click a flashing lamp to answer. Hold the handset to talk."},
        {"papercraft", "Papercraft · Pull the corner of your screen up like paper: your favorite places stand behind it. Choose one, and the screen folds into a plane and flies there. Only you see it."},
        {"ghostlight", "Ghostlight · Ten little ghosts keep your tools. Lift the lantern to find six spirits in the dark, and pull the gold rope to turn your world into a stage set. Only you see it."},
        {"typeset", "TYPESET · Press Edition. Click the sculpture for All tools. Pin up to four shortcuts to the margin."},
        {"drift", "Drift · Motion Studio. Browse the stack or open the grid to see every card."},
        {"murmur", "Murmur · A raven keeps your tools on a dead tree. Turn its charms for lens, light, film and weather, then tap Original to compare."},
        {"thorn", "Thorn · An iron eye watches over three takes. Frame Wide, Portrait and Detail, set the timing and play them as one smooth shot."},
        {"vesper", "Vesper · A death’s-head moth keeps your mail. Star the people in your Quiet Circle and put out the candle to hold everything else."},
        {"seam", "Seam · Something lives behind this zipper. Pull it down for your tools, pin the ones you keep and turn Split light to darken the world."},
        {"void", "VOID · Your view is glass, and space is behind it. Pull the star to break more of it open, or let the black hole swallow the world. Only you see it."},
        {"paradox", "Paradox · Time has torn across your screen. Take the hand off its clock, cut the view open and step back into places you have been. Only you see it."},
        {"mono", "MONO · A silver dial for camera and light. Save shots and play a smooth Glide between them."},
        {"frequency", "Frequency · Eight blades around a record, and each one is a tool and a part of the song. Hold the record and let go to drop the sky. Only you see it."},
        {"chroma", "CHROMA · Take the drop, drink a color out of the world and pour another one in. Style Match finds that color in your inventory. Only you see it."},
        {"wildcard", "Wild Card · Click the deck for the Dealer’s Table. Combine two animals into one card, or flick a card up to open it."},
        {"trace", "TRACE · Aelo Signature. Open Tools for the city or hold and slide to a shortcut."},
        {"sidekick", "SIDEKICK · Aelo Signature. Double-click your companion for saved places. Drag to move it or scroll to resize."},
        {"meridian", "MERIDIAN · Turn the golden watch and the sky turns with it, with a great astrolabe around the sun. The people near you are stars. Only you see it."},
        {"isoline", "ISOLINE White · Aelo Signature. One purchase includes White and Dark."},
        {"isoline_dark", "ISOLINE Dark · Aelo Signature. One purchase includes White and Dark."},
        {"aelo_midnight", "Aelo Midnight · Charcoal panels, fine line icons and periwinkle highlights."},
        {"aelo_daylight", "Aelo Daylight · The Midnight layout in soft white with deep indigo highlights."},
        {"dashboard", "Dark Matte: flat near-black, small corners and a cool grey accent."},
        {"white_matte", "White Matte: flat warm white with charcoal text."},
        {"modern", "Modern · Deep teal panels, tighter corners and mint highlights."},
        {"glass", "Glass · Frosted windows and toolbars. Adjust Glass opacity to see more of the world."},
        {"y2k", "Y2K: plum windows with bright cyan and a pink second colour."},
        {"sims", "Life: soft green and white. Avatar controls lower left, actions along the bottom."},
        {"macos", "macOS inspired · Liquid glass windows, menu bar and Dock that bend and catch the light. Lower Glass opacity for a clearer view."},
        {"windows11", "Windows 11 inspired · A centered taskbar, blue selection marks and File Explorer-style Inventory."},
        {"lofi", "Lo-fi Cafe: warm paper and cocoa text. It remembers its own dock buttons and sizes."},
        {"pupcore", "Pink Pupcore: pale pink, round corners and berry accents."},
        {"cutecore", "Cutecore: pale lilac with violet accents."},
        {"night_drive", "Night Drive: graphite with amber, like road lights."},
        {"porcelain", "Porcelain: ivory windows with cobalt blue."}};
    const auto note = notes.find(selected);
    getChild<LLTextBox>("help")->setText(note != notes.end() ? note->second :
        std::string("Choose a theme card, then adjust its colors. Changes apply immediately."));
    auto* emblem = getChild<LLIconCtrl>("theme_emblem");
    emblem->setVisible(AurexaGlass::decorative() && !AeloNativePremium::isSignature(selected));
    if (emblem->getVisible()) emblem->setImage(AurexaGlass::themedImage("Emblem"));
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
    else if (key.asString() == "signature") setGalleryFilter("Signature");
    else if (key.asString() == "owned")
    {
        getChild<LLLineEditor>("theme_search")->setText(LLStringExplicit(""));
        setGalleryFilter("Owned");
    }
    AeloHudPack::refreshShop();
    mGalleryDirty = true;
    AeloHudPack::scan();
    if (gFloaterView) gFloaterView->adjustToFitScreen(this, false);
    refresh();
}

void LLFloaterAurexaTheme::openShopTheme(const std::string& id)
{
    if(const auto* native=AeloNativePremium::purchasedAs(id)){
        stopThemeTrial();
        const bool signatureTheme = AeloNativePremium::isSignature(native->id);
        getChild<LLLineEditor>("theme_search")->setText(signatureTheme ? std::string() : std::string(native->name));
        setGalleryFilter(signatureTheme ? "Signature" : "All");
        return;
    }
    stopThemeTrial();
    getChild<LLLineEditor>("theme_search")->setText(LLStringExplicit(""));
    setGalleryFilter("All");
    mPendingGalleryPack = id;
    AeloHudPack::refreshShop();
    AeloHudPack::download(id);
}

void LLFloaterAurexaTheme::openGardenSettings()
{
    stopThemeTrial();
    auto* garden = dynamic_cast<KoiGardenSettings*>(findChild<LLPanel>("koi_garden_settings", false));
    if (!garden)
    {
        garden = new KoiGardenSettings(*getChild<LLScrollContainer>("appearance_scroll"));
        addChild(garden);
    }
    sendChildToFront(garden);
    garden->open();
}

void LLFloaterAurexaTheme::onClose(bool appQuitting)
{
    if (auto* garden = dynamic_cast<KoiGardenSettings*>(findChild<LLPanel>("koi_garden_settings", false));
        garden && garden->getVisible()) garden->dismiss();
    // Paid previews keep a separate countdown when Studio closes.
    if (appQuitting) AurexaTheme::endPaidTrial(true);
    if (!mTrialTheme.empty()) stopThemeTrial();
    LLFloater::onClose(appQuitting);
}

void LLFloaterAurexaTheme::startThemeTrial(const std::string& id, const std::string& name, bool pack)
{
    const auto* native = !pack ? AeloNativePremium::find(id) : nullptr;
    if (native && Trial::lease.style==id && Trial::lease.current()) return;
    stopThemeTrial();
    // Recheck ownership here, even for a card drawn before a disconnect.
    if (native && !AurexaShop::ownsTheme(id))
    {
        Trial::start(*native);
        return;
    }
    if (!pack && !native && !AeloAppearance::findTheme(AeloAppearance::originalThemes, id)) return;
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
        getChild<LLUICtrl>("glass_opacity")->setEnabled(id == "glass" || id == "macos");
    }
    updateThemeTrial();
}

void LLFloaterAurexaTheme::stopThemeTrial()
{
    AurexaTheme::endPaidTrial();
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
    if (!mTrialPack && mTrialVisible && (AurexaGlass::previewTheme!=mTrialTheme ||
        (AeloNativePremium::find(mTrialTheme) && !AurexaShop::ownsTheme(mTrialTheme))))
    {
        stopThemeTrial();
        return;
    }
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
    // Fit the 512px strip even when the archived Downloaded tab is present.
    constexpr std::array widths{31, 51, 38, 66, 71, 82, 42, 41, 64};
    static_assert(widths.size() == galleryFilters.size());
    const bool compact = AeloHudPack::onlinePacksEnabled();
    for (size_t index = 0; index < galleryFilters.size(); ++index)
    {
        if (!compact && std::string_view(galleryFilters[index]) == "Downloaded") continue;
        const S32 span = widths[index] + (compact ? 0 : 6);
        LLButton::Params params;
        params.name(galleryFilters[index]);
        params.label(galleryFilters[index]);
        params.tool_tip(galleryFilters[index]);
        params.hover_hand_cursor(true);
        params.rect(LLRect(left, 30, left + span, 0));
        auto* filter = LLUICtrlFactory::create<LLButton>(params);
        filter->setToggleState(index == 0);
        filter->setClickedCallback([this, filter](LLUICtrl*, const LLSD&) { setGalleryFilter(filter->getName()); });
        filterPanel->addChild(filter);
        left += span + (compact ? 3 : 5);
    }
    auto* scroll = getChild<LLScrollContainer>("theme_grid_scroll");
    LLPanel::Params panel;
    panel.name("unified_theme_cards");
    panel.rect(LLRect(0, 438, 494, 0));
    auto* cards = LLUICtrlFactory::create<LLPanel>(panel);
    scroll->addChild(cards);
    getChild<LLButton>("theme_get_more")->setClickedCallback([filterPanel](LLUICtrl*, const LLSD&) {
        if (filterPanel->getChild<LLButton>("Signature")->getToggleState())
            LLFloaterReg::showInstance("aurexa_shop", LLSD("signature"));
        else LLFloaterReg::showInstance("aurexa_shop");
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
        if (minimizing.asBoolean() && !mTrialTheme.empty()) stopThemeTrial();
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
        const bool light = AeloStandard::light(id);
        themes.push_back({id, std::string(theme.name), "AurexaThemeCard_" + id, false, false, true, false, light});
    }
    for (const auto& theme : AeloAppearance::collectionThemes)
    {
        const std::string id(theme.id);
        themes.push_back({id, std::string(theme.name), "AurexaStudio70_" + id, false, true,
            AurexaShop::ownsTheme(id), false, AurexaPremium::light(id)});
        themes.back().signature = theme.signature;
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
            (filter == "Free" && item.premium) || (filter == "Premium" && (!item.premium || item.signature)) ||
            (filter == "Signature" && !item.signature) ||
            (filter == "Downloaded" && !item.downloaded) ||
            (item.id != "typeset" && ((filter == "Light" && !item.light) || (filter == "Dark" && item.light))) ||
            (filter == "Favorites" && !favorite)) continue;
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
            else if (locked && item.signature) LLFloaterReg::showInstance("aurexa_shop", LLSD("signature"));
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
        thumb->material=AeloAtelier::find(item.id);
        thumb->setClickedCallback(apply);
        thumb->setEnabled(!item.needsUpdate);
        thumb->style = item.shop || local ? "" : item.id;
        thumb->premium = item.premium && !item.shop && !local;
        thumb->wideCard = thumb->premium;
        if (thumb->wideCard && item.signature) thumb->motionTheme = item.id;
        thumb->light = item.light;
        const char* poster = AeloHudPack::posterImage(item.id);
        if (item.shop && !item.image.empty()) thumb->shopPreview = item.image;
        else if (thumb->premium)
        {
            thumb->art = LLUI::getUIImage(item.image);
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
        label(item.signature ? item.name + " · Signature" : item.name,
              LLRect(left + 4, top - 120, left + width - 4, top - 136), false);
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
                if (item.id == "koi_garden" && item.owned)
                {
                    add("Garden settings…", [handle = getHandle()](LLUICtrl*, const LLSD&) {
                        if (auto* owner = handle.get()) static_cast<LLFloaterAurexaTheme*>(owner)->openGardenSettings();
                    });
                }
                add("Details", [item, badge](LLUICtrl*, const LLSD&) {
                    LLSD args;
                    args["MESSAGE"] = item.name + "\n" + badge +
                        (item.signature ? " · Signature theme" : item.premium ? " · Premium theme" : " · Free theme");
                    if (AeloNativePremium::isIsoline(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nOne purchase includes White and Dark.";
                    if (AeloNativePremium::isMeridian(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, turn the rim of the watch and the sky turns with your hand. The seven small buttons on the wings are hours: Live gives you the sky of the land again, and 24h plays a whole day. You can also take hold of the sun itself, or slide it along the arc at the top. The chart at the lower right shows the people near you as stars. Press Q to put it all away. Right-click Settings for its own choices. Only you see the sky you make.";
                    if (AeloNativePremium::isSidekick(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click Sidekick to fold or unfold the tools. Double-click for Places. Right-click a shortcut to open the full tool.";
                    if (AeloNativePremium::isRift(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, drag from the crystal to a tool and release. Click the crystal to fold or expand. Scroll over a tool or choose Pins to switch sets. Right-click the crystal to edit eight pins. Choose Reality Shift to browse five views.\nHold the crystal for Starfall. Catch a shooting star after a teleport to save the place you left, or find it in Trail. Choose Draw route and drag or tap stars in order. Choose Done to name the route.";
                    if (item.id == "graffiti")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a creature to open its tool, or drag it up to save a spray shortcut. Scroll over the crew to change it. Click the chameleon to drop the beat, then click a name to sit someone out. The yellow cap opens All tools. Click the spray can to paint on your screen.";
                    if (item.id == "switchboard")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a lamp to open its tool. Drag from one lamp to another to open both with one button. Drag to a friend to teleport them, give them something or start a group chat. Click a flashing lamp to read who is calling. Dial a number for a favorite tool. Hold the handset to talk. Click the row of small lamps to fold the board away.";
                    if (item.id == "papercraft")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a leaf of the fan to open its tool and Themes + to turn the fan over. Pull the top right corner of your screen: it lifts like paper, and your landmarks stand behind it. Choose one and your screen folds into a plane and flies there. Quick Fold holds five bookmarks. Paper Trails keeps up to three stops, gives a stamp for each one and mails your trail to a friend. Click the fox to pet it. Right-click Settings for its own choices.";
                    if (item.id == "ghostlight")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a ghost to open its tool, or pick one up and throw it. Lift the lantern and the lights go out: some shadows belong to nobody. Click one with two small eyes to take its picture. Find all six for Opening Night. Pull the gold rope to turn the world into a stage set, then pull the moon, the star and the clouds to change your sky. The four round buttons on the right are Spirit Sight, Time Echo, Frame Shot and My Roll, where your photos and echoes are. Press Esc to go back.";
                    if (item.id == "drift")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, drag or scroll through the stack. Click the front card to preview it, then choose Launch to open the tool. Everything shows all 20 cards. Press Esc to go back.";
                    if (item.id == "murmur")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, open Flocks and select Night shoot, Weather or Framing. Drag around the moon to adjust a tool. Click the raven to send your tools away and again to call them back.";
                    if (item.id == "thorn")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, choose Wide, Portrait or Detail. Use Lens and Light to set up each shot. Choose the duration and press the eye to play the sequence.";
                    if (item.id == "vesper")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, star the conversations you want to keep visible. Put out the candle to hush every other IM preview. Open Quiet Circle to manage your list.";
                    if (item.id == "seam")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click the zipper or drag it down to reveal your tools. Right-click it for motion and sound settings. Pin favorites to keep them handy when zipped. Click or scroll over Split light to change the look of the world.";
                    if (item.id == "void")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a floating object to open its tool. Pull the star on the right up to break more of your view and down to heal it. Drop a window into the black hole to keep it there. Click the hole and it swallows the whole world around you, on your screen only. Click it again to get the world back.";
                    if (item.id == "paradox")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, your tools hang on the clock at the lower right. Scroll over it to wind up more of them. Click its middle to take the hand off: time stands still, and you can drag to cut the screen open onto places you teleported away from. Click a cut to go back there. A third cut breaks the whole screen. Drag through a window to close it. Click the middle again or press Esc to put the hand back.";
                    if (item.id == "mono")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, choose Camera or Lighting and drag the silver dial to adjust a setting. Use Save shot to set two camera positions, then play Glide. Choose Settings to switch between Charcoal, Graphite and Night.";
                    if (item.id == "frequency")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a blade to open its tool. Point at one to hear its part of the song alone, or right-click it to mute that part. Hold the record to wind the world up, and let go to drop the sky between Midnight and Golden hour. Drag the sun to set it yourself. The mixer has your volume faders and eight pads. The song plays for about two minutes when you arrive. In Frequency settings you can turn it off, and keep your own skies for the sun and the moon.";
                    if (item.id == "chroma")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click a bubble to open its tool. Click the droplet in the middle to take the drop, then click a color to drink it out of everything in the world. Click something you emptied to pour in the color you hold. Right-click the droplet to give every color back. Your colors float in the pool at the bottom. Style Match looks for them in your inventory. Press Esc to put the drop back.";
                    if (item.id == "typeset")
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click the sculpture for All tools. Pin up to four shortcuts to the margin. Open Settings to change the sculpture. Paper and Carbon are both included.";
                    if (AeloNativePremium::isWildCard(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, click the deck for the Dealer’s Table and hold it for all tools. Choose Pin tools to star up to 20 tools. Scroll over the cards to change hands. Right-click a pinned card to remove it. Drag a card onto another to combine, flick up to open, or drag sideways to reorder. Drag a window to the deck to pocket it. Double-click the hare to play your ace.";
                    if (AeloNativePremium::isTrace(item.id))
                        args["MESSAGE"] = args["MESSAGE"].asString() + "\nIn Halo or Orbit, open Tools and choose a rooftop. Hold and slide to a shortcut, then release to open it. Release in the center to cancel.";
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
                // A context menu only becomes visible through its own show(); showPopup then puts it in place.
                menu->show(button->getLocalRect().mRight, 0, button);
                LLMenuGL::showPopup(button, menu, button->getLocalRect().mRight, 0);
            });
        if (applied && item.id == "koi_garden" && item.owned)
        {
            action("Garden settings", "Adjust ripples, petals and garden sounds", left + 118, 120,
                [this](LLUICtrl*, const LLSD&) { openGardenSettings(); });
        }
        if (!applied && !item.needsUpdate)
        {
            const std::string title = locked ? (item.shop ? "Buy" : "Find in shop") :
                item.shop && !item.downloaded ? "Download" : "Apply";
            const bool paidTrial = locked && !item.shop && AeloNativePremium::find(item.id);
            if (!locked || paidTrial)
            {
                const auto hint = paidTrial ? "Try " + item.name + " for 5 minutes every 24 hours. Requires a linked account." :
                    "Temporarily preview " + item.name;
                action(paidTrial ? "Try 5m" : "Try", hint, left + 118, paidTrial ? 58 : 45,
                    [this, item, local](LLUICtrl*, const LLSD&) { startThemeTrial(item.id, item.name, item.shop || local); });
                if (paidTrial) action("Shop", title, left + 180, 58, apply);
                else action(title, title, left + 168, 70, apply);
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
    else if (filter == "Signature" && query.empty())
    {
        LLTextBox::Params editionInfo;
        const S32 top = -14 - ((index + 1) / 2) * height;
        editionInfo.rect(LLRect(8, top, 486, top - 24));
        editionInfo.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT);
        editionInfo.text_color(LLUIColorTable::instance().getColor("AurexaMuted"));
        auto* label = LLUICtrlFactory::create<LLTextBox>(editionInfo);
        label->setText(LLStringExplicit("Each Signature theme includes its own HUD and window design."));
        cards->addChild(label);
    }
    const S32 contentHeight = llmax(438, ((index + 1) / 2) * height + (filter == "Signature" ? 40 : 8));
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
            if (getChildView("signature_scale")->getVisible())
                gSavedSettings.getControl("AeloSignatureScale")->resetToDefault(true);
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
    // Each of these is one drawing. They have one size, not one for each bar.
    const std::string style = AurexaGlass::premiumStyle();
    const bool signature = mOrbit && !AeloHudPack::active() &&
        (style == "murmur" || style == "thorn" || style == "vesper" || style == "seam" || style == "void" || style == "paradox" ||
         style == "frequency" || style == "chroma" || style == "ghostlight" || style == "meridian" || style == "papercraft");
    getChildView("signature_scale")->setVisible(signature);
    getChildView("action_bar_scale")->setEnabled(!signature);
    getChildView("left_rail_scale")->setEnabled(!signature);
    auto* headerScale = getChildView("halo_header_scale");
    headerScale->setVisible(mHalo && !signature && !AeloHudPack::active() &&
        (AeloReferenceHeader::active || AeloNativePremium::isMeridian(AurexaGlass::premiumStyle())));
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

// A Signature HUD has a strip of its own instead of docks; the editor then lists that.
bool sStripMode = false;
unsigned sStripRevision = 0;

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
        if (!name.empty() && (AeloToolStrip::active() || !RPTopBar::reservedToolDock(name)) && hasMouseCapture())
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
        AeloToolStrip::carry(mName);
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
        AeloToolStrip::carry(std::string());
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
        const bool strip = AeloToolStrip::active();
        if (strip != sStripMode || (strip && AeloToolStrip::revision() != sStripRevision) ||
            RPTopBar::toolRevision() != mOrbitRevision ||
            (!strip && RPTopBar::visibleTools(OrbitDock(targetLocation())) != mOrbitVisible)) refreshOrbit();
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
    // On a Signature HUD the tools stand on its own strip.
    const bool strip = AeloToolStrip::active();
    const LLSD stripTools = AeloToolStrip::tools();
    if (strip)
    {
        placements.clear();
        for (auto it = stripTools.beginArray(); it != stripTools.endArray(); ++it) placements[it->asString()] = "This HUD";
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
        if (const auto* fixed = strip ? nullptr : RPTopBar::reservedToolDock(name)) title += "  ✓ " + std::string(fixed);
        else if (const auto it = placements.find(name); it != placements.end()) title += "  ✓ " + it->second;
        addToolRow(available, name, title);
    }
    const LLSD tools = strip ? stripTools : LLSD(layout[RPTopBar::dockKey(target)]);
    mOrbitVisible = strip ? int(tools.size()) : RPTopBar::visibleTools(target);
    for (S32 i = 0; i < tools.size(); ++i)
    {
        const auto name = tools[i].asString();
        addToolRow(chosen, name, std::to_string(i + 1) + ". " + orbitToolLabel(name) +
            (target != OrbitDock::Overflow && i >= mOrbitVisible ? "  · Overflow" : ""));
    }
    getChild<LLComboBox>("orbit_profile")->setValue(RPTopBar::toolProfile());
    getChild<LLSpinCtrl>("dock_size")->setEnabled(!strip && target != OrbitDock::Overflow);
    getChild<LLComboBox>("target")->setEnabled(!strip);
    getChild<LLSpinCtrl>("dock_size")->setValue(RPTopBar::dockSize(target));
    getChild<LLTextBox>("tools_status")->setText(strip ?
        std::string("Drag a tool onto the HUD to put it there. Drag it off again to take it away.") :
        target == OrbitDock::Overflow ?
        "Open All tools from the action bar to see these tools." :
        llformat("%d on screen · %d in All tools · Changes save automatically.",
            mOrbitVisible, llmax(0, tools.size() - mOrbitVisible)));
    available->selectByValue(selectedAvailable);
    chosen->selectByValue(selectedChosen);
    mOrbitRevision = RPTopBar::toolRevision();
    sStripMode = strip;
    sStripRevision = AeloToolStrip::revision();
    updateOrbitActions();
}

void LLFloaterAurexaToolbarTools::updateOrbitActions()
{
    const auto target = OrbitDock(targetLocation());
    const LLSD layout = RPTopBar::toolLayout();
    const auto name = getChild<LLScrollListCtrl>("available")->getSelectedValue().asString();
    const int rank = getChild<LLScrollListCtrl>("chosen")->getFirstSelectedIndex();
    const bool strip = AeloToolStrip::active();
    const LLSD list = strip ? AeloToolStrip::tools() : LLSD(layout[RPTopBar::dockKey(target)]);
    bool here = false, elsewhere = false;
    if (strip)
    {
        for (auto it = list.beginArray(); it != list.endArray(); ++it) here = here || it->asString() == name;
    }
    else for (const auto dock : orbitDocks)
    {
        const auto& placed = layout[RPTopBar::dockKey(dock)];
        for (auto it = placed.beginArray(); it != placed.endArray(); ++it)
            if (it->asString() == name) (dock == target ? here : elsewhere) = true;
    }
    auto* add = getChild<LLButton>("add_tool");
    add->setLabel(std::string(strip ? "Add to this HUD →" : elsewhere ? "Move here →" : "Add here →"));
    const auto* fixed = strip ? nullptr : RPTopBar::reservedToolDock(name);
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
            // The strip counts places before the tool is taken out, so one down is two on.
            if (AeloToolStrip::active()) AeloToolStrip::place(name, action == 0 ? -1 : llmax(0, rank + (action == -1 ? -1 : 2)));
            else RPTopBar::placeTool(name, target, action == 0 ? -1 : llmax(0, rank + (action == -1 ? -1 : 1)));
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
