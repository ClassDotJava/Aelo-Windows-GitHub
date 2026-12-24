
/**
 * @file llbutton.cpp
 * @brief LLButton base class
 *
 * $LicenseInfo:firstyear=2001&license=viewerlgpl$
 * Second Life Viewer Source Code
 * Copyright (C) 2010, Linden Research, Inc.
 *
 * This library is free software; you can redistribute it and/or
 * modify it under the terms of the GNU Lesser General Public
 * License as published by the Free Software Foundation;
 * version 2.1 of the License only.
 *
 * This library is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the GNU
 * Lesser General Public License for more details.
 *
 * You should have received a copy of the GNU Lesser General Public
 * License along with this library; if not, write to the Free Software
 * Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301  USA
 *
 * Linden Research, Inc., 945 Battery Street, San Francisco, CA  94111  USA
 * $/LicenseInfo$
 */

#include "linden_common.h"
#include "llaurexaglass.h"
#include "llaeloappearance.h"
#include "llaurexapremium.h"

#define LLBUTTON_CPP
#include "llbutton.h"
#include "llaelooriginmotion.h"
#include "llaelokeymotion.h"
#include "llaelokeycanvas.h"
#include "llaurexasound.h"

// Linden library includes
#include "v4color.h"
#include "llstring.h"

// Project includes
#include "llkeyboard.h"
#include "llui.h"
#include "lluiconstants.h"
#include "llresmgr.h"
#include "llcriticaldamp.h"
#include "llfloater.h"
#include "llfloaterreg.h"
#include "llfocusmgr.h"
#include "llfontgl.h"
#include "llfontvertexbuffer.h"
#include "llwindow.h"
#include "llnotificationsutil.h"
#include "llrender.h"
#include "lluictrlfactory.h"
#include "lluiusage.h"
#include "llhelp.h"
#include "lldockablefloater.h"
#include "llviewereventrecorder.h"

namespace
{
AeloKeyMotion::Tracks sPremiumButtons;

void recordPremiumClick(const LLButton* owner, F32 u=.5f, F32 v=.5f)
{
    if (!AeloNativePremium::artwork.motion || !gFocusMgr.getAppHasFocus()) return;
    const auto id = AurexaGlass::premiumStyle();
    const auto* theme = AeloNativePremium::find(id);
    if (!theme || AeloNativePremium::isSignature(id)) return;
    sPremiumButtons.release(owner, theme, LLFrameTimer::getElapsedSeconds(), u, v);
}
}

// Native buttons use local coordinates. HUD keys are painted by their panel,
// sometimes in a smaller well above a live caption, with separate hit bounds.
AeloKeyMotion::Pose LLButton::premiumGesturePose(const LLRect& face, std::string_view id, bool over,
                                               bool held, F32 alpha, bool hud) const
{
    if (!over && !held && !sPremiumButtons.pending(this)) return {};
    static LLUICachedControl<bool> feedback("RPOrbitButtonFeedback", true);
    static LLUICachedControl<U32> intensity("RPOrbitClickIntensity", 1U);
    if (face.getWidth() < 10 || face.getHeight() < 10 || alpha <= .01f ||
        !AeloNativePremium::artwork.motion || !gFocusMgr.getAppHasFocus() ||
        !isInEnabledChain() || (hud && !feedback))
    {
        sPremiumButtons.forget(this);
        return {};
    }

    const auto* theme = AeloNativePremium::find(id);
    if (!theme || AeloNativePremium::isSignature(id)) return {};
    const F32 w = F32(face.getWidth()), h = F32(face.getHeight());
    F32 x = w*.5f, y = h*.5f;
    if (over || gFocusMgr.getMouseCapture() == this)
    {
        S32 localX, localY;
        LLUI::getInstance()->getMousePositionLocal(this, &localX, &localY);
        x = F32(localX + (hud ? getRect().mLeft : 0) - face.mLeft);
        y = F32(face.mTop - (hud ? getRect().mBottom : 0) - localY);
    }
    constexpr F32 strengths[] = {.5f,.88f,1.f};
    AeloKeyMotion::Pose pose{};
    if (!sPremiumButtons.sample(this, theme, id, LLFrameTimer::getElapsedSeconds(),
            over, held, hud, w, h, x, y, hud ? strengths[llmin(2U,intensity())] : 1.f, pose)) return {};

    // Keep Classic's cached UI awake only while a key is responding.
    AeloAppearance::premiumArtPainted = true;
    return pose;
}

void LLButton::drawPremiumGesture(const LLRect& face, const AeloKeyMotion::Pose& pose,
                                  F32 alpha, S32 atlasSlot, S32 dock) const
{
    if (pose.s <= 0.f || pose.hover + pose.press + pose.burst <= .001f) return;
    const auto id = pose.id;
    const bool hud = pose.hud;
    if (hud && id=="afterimage" && atlasSlot>=0)
        AeloNativePremium::Atelier::iconEcho(face,atlasSlot,pose.t,pose.hover,pose.press,pose.burst,alpha);
    const auto* skin = AeloAtelier::find(id);
    const F32 radius = skin ? llmin(F32(skin->radius), pose.s*(skin->radius > 15 ? .5f : .29f)) :
        id == "pixel_blush" ? 2.f : pose.s * (hud ? .26f : .20f);
    const auto scale = LLUI::getScaleFactor();
    const F32 pixel = 1.f / llmax(.5f, llmin(scale.mV[VX],scale.mV[VY]));
    const auto vertex = [&](float px, float py, unsigned color, float coverage)
    {
        const float opacity = alpha*AeloKeyMotion::opacity(pose,px,py,coverage);
        gGL.color4f(F32((color>>16)&255)/255.f, F32((color>>8)&255)/255.f, F32(color&255)/255.f, opacity);
        gGL.vertex2f(F32(face.mLeft)+px,F32(face.mTop)-py);
    };
    AeloKeyMotion::Canvas canvas(pose.w,pose.h,radius,pixel,vertex);
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    gGL.setSceneBlendType(LLRender::BT_ALPHA);
    gGL.begin(LLRender::TRIANGLES);
    AeloKeyMotion::paint(canvas,pose);
    if (dock >= 0 && hud && !skin) AeloKeyMotion::flourish(pose,vertex,dock);
    gGL.end();
    gGL.color4f(1.f,1.f,1.f,1.f);
}

static LLDefaultChildRegistry::Register<LLButton> r("button");

// Compiler optimization, generate extern template
template class LLButton* LLView::getChild<class LLButton>(
    std::string_view name, bool recurse) const;

// globals
S32 LLBUTTON_H_PAD  = 4;
S32 BTN_HEIGHT_SMALL= 23;
S32 BTN_HEIGHT      = 23;
S32 BTN_DROP_SHADOW = 2;

LLButton::Params::Params()
:   label_selected("label_selected"),               // requires is_toggle true
    label_shadow("label_shadow", true),
    auto_resize("auto_resize", false),
    use_ellipses("use_ellipses", false),
    use_font_color("use_font_color", true),
    appearance_role("appearance_role"),
    image_unselected("image_unselected"),
    image_selected("image_selected"),
    image_hover_selected("image_hover_selected"),
    image_hover_unselected("image_hover_unselected"),
    image_disabled_selected("image_disabled_selected"),
    image_disabled("image_disabled"),
    image_pressed("image_pressed"),
    image_pressed_selected("image_pressed_selected"),
    image_overlay("image_overlay"),
    image_overlay_alignment("image_overlay_alignment", std::string("center")),
    image_top_pad("image_top_pad"),
    image_bottom_pad("image_bottom_pad"),
    imgoverlay_label_space("imgoverlay_label_space", 1),
    image_overlay_right_delta("image_overlay_right_delta", 0),
    label_color("label_color"),
    label_color_selected("label_color_selected"),   // requires is_toggle true
    label_color_disabled("label_color_disabled"),
    label_color_disabled_selected("label_color_disabled_selected"),
    image_color("image_color"),
    image_color_disabled("image_color_disabled"),
    image_overlay_color("image_overlay_color", LLColor4::white % 0.75f),
    image_overlay_disabled_color("image_overlay_disabled_color", LLColor4::white % 0.3f),
    image_overlay_selected_color("image_overlay_selected_color", LLColor4::white),
    flash_color("flash_color"),
    pad_right("pad_right", LLBUTTON_H_PAD),
    pad_left("pad_left", LLBUTTON_H_PAD),
    pad_bottom("pad_bottom"),
    click_callback("click_callback"),
    mouse_down_callback("mouse_down_callback"),
    mouse_up_callback("mouse_up_callback"),
    mouse_held_callback("mouse_held_callback"),
    is_toggle("is_toggle", false),
    scale_image("scale_image", true),
    hover_glow_amount("hover_glow_amount"),
    floating_style("floating_style", false),
    selected_image_color("selected_image_color", LLColor4::white),
    commit_on_return("commit_on_return", true),
    commit_on_capture_lost("commit_on_capture_lost", false),
    display_pressed_state("display_pressed_state", true),
    use_draw_context_alpha("use_draw_context_alpha", true),
    draw_focus_border("draw_focus_border", true),
    draw_hover_border("draw_hover_border", true),
    hover_hand_cursor("hover_hand_cursor", false),
    badge("badge"),
    handle_right_mouse("handle_right_mouse"),
    held_down_delay("held_down_delay"),
    button_flash_enable("button_flash_enable", false),
    button_flash_count("button_flash_count"),
    button_flash_rate("button_flash_rate")
{
    addSynonym(is_toggle, "toggle");
    changeDefault(initial_value, LLSD(false));
}


LLButton::LLButton(const LLButton::Params& p)
    : LLUICtrl(p),
    LLBadgeOwner(getHandle()),
    mMouseDownFrame(0),
    mMouseHeldDownCount(0),
    mFlashing( false ),
    mCurGlowStrength(0.f),
    mFloatingStyle(p.floating_style),
    mNeedsHighlight(false),
    mUnselectedLabel(p.label()),
    mSelectedLabel(p.label_selected()),
    mGLFont(p.font),
    mHeldDownDelay(p.held_down_delay.seconds),          // seconds until held-down callback is called
    mHeldDownFrameDelay(p.held_down_delay.frames),
    mImageUnselected(p.image_unselected),
    mImageSelected(p.image_selected),
    mImageDisabled(p.image_disabled),
    mImageDisabledSelected(p.image_disabled_selected),
    mImageFlash(p.image_flash),
    mImagePressed(p.image_pressed),
    mImagePressedSelected(p.image_pressed_selected),
    mImageHoverSelected(p.image_hover_selected),
    mImageHoverUnselected(p.image_hover_unselected),
    mUnselectedLabelColor(p.label_color()),
    mSelectedLabelColor(p.label_color_selected()),
    mDisabledLabelColor(p.label_color_disabled()),
    mDisabledSelectedLabelColor(p.label_color_disabled_selected()),
    mImageColor(p.image_color()),
    mSelectedImageColor(p.selected_image_color.isProvided() ? p.selected_image_color() : p.image_color()),
    mFlashBgColor(p.flash_color()),
    mDisabledImageColor(p.image_color_disabled()),
    mImageOverlay(p.image_overlay()),
    mImageOverlayColor(p.image_overlay_color()),
    mImageOverlayDisabledColor(p.image_overlay_disabled_color()),
    mImageOverlaySelectedColor(p.image_overlay_selected_color()),
    mImageOverlayAlignment(LLFontGL::hAlignFromName(p.image_overlay_alignment)),
    mImageOverlayTopPad(p.image_top_pad),
    mImageOverlayBottomPad(p.image_bottom_pad),
    mImgOverlayLabelSpace(p.imgoverlay_label_space),
    mImageOverlayRightDelta(p.image_overlay_right_delta),
    mIsToggle(p.is_toggle),
    mScaleImage(p.scale_image),
    mAeloRole(S32(AeloAppearance::role(p.appearance_role()))),
    mDropShadowedText(p.label_shadow),
    mAutoResize(p.auto_resize),
    mUseEllipses( p.use_ellipses ),
    mUseFontColor( p.use_font_color),
    mHAlign(p.font_halign),
    mLeftHPad(p.pad_left),
    mRightHPad(p.pad_right),
    mBottomVPad(p.pad_bottom),
    mHoverGlowStrength(p.hover_glow_amount),
    mCommitOnReturn(p.commit_on_return),
    mCommitOnCaptureLost(p.commit_on_capture_lost),
    mFadeWhenDisabled(false),
    mForcePressedState(false),
    mDisplayPressedState(p.display_pressed_state),
    mLastDrawCharsCount(0),
    mMouseDownSignal(NULL),
    mMouseUpSignal(NULL),
    mHeldDownSignal(NULL),
    mUseDrawContextAlpha(p.use_draw_context_alpha),
    mDrawFocusBorder(p.draw_focus_border),
    mDrawHoverBorder(p.draw_hover_border),
    mHoverHandCursor(p.hover_hand_cursor),
    mHandleRightMouse(p.handle_right_mouse),
    mFlashingTimer(NULL)
{
    if (p.button_flash_enable)
    {
        // If optional parameter "p.button_flash_count" is not provided, LLFlashTimer will be
        // used instead it a "default" value from gSavedSettings.getS32("FlashCount")).
        // Likewise, missing "p.button_flash_rate" is replaced by gSavedSettings.getF32("FlashPeriod").
        // Note: flashing should be allowed in settings.xml (boolean key "EnableButtonFlashing").
        S32 flash_count = p.button_flash_count.isProvided()? p.button_flash_count : 0;
        F32 flash_rate = p.button_flash_rate.isProvided()? p.button_flash_rate : 0.0f;
        mFlashingTimer  = new LLFlashTimer((LLFlashTimer::callback_t) nullptr, flash_count, flash_rate);
    }
    else
    {
        mButtonFlashCount = p.button_flash_count;
        mButtonFlashRate = p.button_flash_rate;
    }

    static LLUICachedControl<S32> llbutton_orig_h_pad ("UIButtonOrigHPad", 0);
    static Params default_params(LLUICtrlFactory::getDefaultParams<LLButton>());

    if (!p.label_selected.isProvided())
    {
        mSelectedLabel = mUnselectedLabel;
    }

    // Hack to make sure there is space for at least one character
    if (getRect().mRight >= 0 && getRect().getWidth() > 0 &&
        getRect().getWidth() - (mRightHPad + mLeftHPad) < mGLFont->getWidth(std::string(" ")))
    {
        // Use old defaults
        mLeftHPad = llbutton_orig_h_pad;
        mRightHPad = llbutton_orig_h_pad;
    }

    mMouseDownTimer.stop();

    // if custom unselected button image provided...
    if (p.image_unselected != default_params.image_unselected)
    {
        //...fade it out for disabled image by default...
        if (p.image_disabled() == default_params.image_disabled() )
        {
            mImageDisabled = p.image_unselected;
            mFadeWhenDisabled = true;
        }

        if (p.image_pressed_selected == default_params.image_pressed_selected)
        {
            mImagePressedSelected = mImageUnselected;
        }
    }

    // if custom selected button image provided...
    if (p.image_selected != default_params.image_selected)
    {
        //...fade it out for disabled image by default...
        if (p.image_disabled_selected() == default_params.image_disabled_selected())
        {
            mImageDisabledSelected = p.image_selected;
            mFadeWhenDisabled = true;
        }

        if (p.image_pressed == default_params.image_pressed)
        {
            mImagePressed = mImageSelected;
        }
    }

    if (!p.image_pressed.isProvided())
    {
        mImagePressed = mImageSelected;
    }

    if (!p.image_pressed_selected.isProvided())
    {
        mImagePressedSelected = mImageUnselected;
    }

    if (mImageUnselected.isNull())
    {
        LL_WARNS() << "Button: " << getName() << " with no image!" << LL_ENDL;
    }

    if (p.click_callback.isProvided())
    {
        setCommitCallback(initCommitCallback(p.click_callback)); // alias -> commit_callback
    }
    if (p.mouse_down_callback.isProvided())
    {
        setMouseDownCallback(initCommitCallback(p.mouse_down_callback));
    }
    if (p.mouse_up_callback.isProvided())
    {
        setMouseUpCallback(initCommitCallback(p.mouse_up_callback));
    }
    if (p.mouse_held_callback.isProvided())
    {
        setHeldDownCallback(initCommitCallback(p.mouse_held_callback));
    }

    if (p.badge.isProvided())
    {
        LLBadgeOwner::initBadgeParams(p.badge());
    }
}

LLButton::~LLButton()
{
    sPremiumButtons.forget(this);
    delete mMouseDownSignal;
    delete mMouseUpSignal;
    delete mHeldDownSignal;

    if (mFlashingTimer)
    {
        mFlashingTimer->unset();
    }
}

void LLButton::playAurexaClick(bool release)
{
    auto* config = LLUI::getInstance()->mSettingGroups["config"];
    const char* setting = AurexaSound::setting(getName());
    std::string custom = config->getString(setting);
    if (custom.empty() && std::string(setting) != "AurexaSoundButtons")
    {
        setting = "AurexaSoundButtons";
        custom = config->getString(setting);
    }
    if (!custom.empty())
    {
        // Null UUID is an explicit silent choice; custom clips play once per press.
        if (!release) make_ui_sound(setting);
        return;
    }
    if (const char* sound = AurexaSound::defaultClick(mIsToggle))
    {
        if (!release) make_ui_sound(sound);
        return;
    }
    make_ui_sound(release ? "UISndClickRelease" : "UISndClick");
}

// HACK: Committing a button is the same as instantly clicking it.
// virtual
void LLButton::onCommit()
{
    const AeloOriginMotion::ScopedWidget origin(*this);
    if (AurexaGlass::hudButtonFeedback())
        mAurexaReleasedAt = LLFrameTimer::getElapsedSeconds();
    // WARNING: Sometimes clicking a button destroys the floater or
    // panel containing it.  Therefore we need to call  LLUICtrl::onCommit()
    // LAST, otherwise this becomes deleted memory.

    if (mMouseDownSignal) (*mMouseDownSignal)(this, LLSD());

    if (mMouseUpSignal) (*mMouseUpSignal)(this, LLSD());

    if (getSoundFlags() & MOUSE_DOWN)
    {
        playAurexaClick(false);
    }

    if (getSoundFlags() & MOUSE_UP)
    {
        playAurexaClick(true);
    }

    if (mIsToggle)
    {
        toggleState();
    }

    // do this last, as it can result in destroying this button
    recordPremiumClick(this);
    AeloNativePremium::Meridian::strike(this);
    LLUICtrl::onCommit();
}

void LLButton::setUnselectedLabelColor(const LLUIColor& c)
{
    mUnselectedLabelColor = c;
    mFontBuffer.reset();
}

void LLButton::setSelectedLabelColor(const LLUIColor& c)
{
    mSelectedLabelColor = c;
    mFontBuffer.reset();
}

void LLButton::setUseEllipses(bool use_ellipses)
{
    mUseEllipses = use_ellipses;
    mFontBuffer.reset();
}

void LLButton::setUseFontColor(bool use_font_color)
{
    mUseFontColor = use_font_color;
    mFontBuffer.reset();
}

boost::signals2::connection LLButton::setClickedCallback(const CommitCallbackParam& cb)
{
    return setClickedCallback(initCommitCallback(cb));
}
boost::signals2::connection LLButton::setMouseDownCallback(const CommitCallbackParam& cb)
{
    return setMouseDownCallback(initCommitCallback(cb));
}
boost::signals2::connection LLButton::setMouseUpCallback(const CommitCallbackParam& cb)
{
    return setMouseUpCallback(initCommitCallback(cb));
}
boost::signals2::connection LLButton::setHeldDownCallback(const CommitCallbackParam& cb)
{
    return setHeldDownCallback(initCommitCallback(cb));
}


boost::signals2::connection LLButton::setClickedCallback( const commit_signal_t::slot_type& cb )
{
    if (!mCommitSignal) mCommitSignal = new commit_signal_t();
    return mCommitSignal->connect(cb);
}
boost::signals2::connection LLButton::setMouseDownCallback( const commit_signal_t::slot_type& cb )
{
    if (!mMouseDownSignal) mMouseDownSignal = new commit_signal_t();
    return mMouseDownSignal->connect(cb);
}
boost::signals2::connection LLButton::setMouseUpCallback( const commit_signal_t::slot_type& cb )
{
    if (!mMouseUpSignal) mMouseUpSignal = new commit_signal_t();
    return mMouseUpSignal->connect(cb);
}
boost::signals2::connection LLButton::setHeldDownCallback( const commit_signal_t::slot_type& cb )
{
    if (!mHeldDownSignal) mHeldDownSignal = new commit_signal_t();
    return mHeldDownSignal->connect(cb);
}


// *TODO: Deprecate (for backwards compatibility only)
boost::signals2::connection LLButton::setClickedCallback( button_callback_t cb, void* data )
{
    return setClickedCallback(boost::bind(cb, data));
}
boost::signals2::connection LLButton::setMouseDownCallback( button_callback_t cb, void* data )
{
    return setMouseDownCallback(boost::bind(cb, data));
}
boost::signals2::connection LLButton::setMouseUpCallback( button_callback_t cb, void* data )
{
    return setMouseUpCallback(boost::bind(cb, data));
}
boost::signals2::connection LLButton::setHeldDownCallback( button_callback_t cb, void* data )
{
    return setHeldDownCallback(boost::bind(cb, data));
}

bool LLButton::postBuild()
{
    autoResize();

    addBadgeToParentHolder();

    return LLUICtrl::postBuild();
}

void LLButton::onVisibilityChange(bool new_visibility)
{
    mFontBuffer.reset();
    return LLUICtrl::onVisibilityChange(new_visibility);
}

void LLButton::dirtyRect()
{
    LLUICtrl::dirtyRect();
    mFontBuffer.reset();
}

bool LLButton::handleUnicodeCharHere(llwchar uni_char)
{
    bool handled = false;
    if(' ' == uni_char
        && !gKeyboard->getKeyRepeated(' '))
    {
        const AeloOriginMotion::ScopedWidget origin(*this);
        if (mIsToggle)
        {
            toggleState();
        }

        recordPremiumClick(this);
        AeloNativePremium::Meridian::strike(this);
        LLUICtrl::onCommit();

        handled = true;
    }
    return handled;
}

bool LLButton::handleKeyHere(KEY key, MASK mask )
{
    bool handled = false;
    if( mCommitOnReturn && KEY_RETURN == key && mask == MASK_NONE && !gKeyboard->getKeyRepeated(key))
    {
        const AeloOriginMotion::ScopedWidget origin(*this);
        if (mIsToggle)
        {
            toggleState();
        }

        handled = true;

        recordPremiumClick(this);
        AeloNativePremium::Meridian::strike(this);
        LLUICtrl::onCommit();
    }
    return handled;
}


void LLButton::setAeloAppearanceRole(std::string_view role)
{
    mAeloRole = S32(AeloAppearance::role(role));
}

void LLButton::setAeloLayoutIcon(std::string_view command)
{
    mAeloLayoutIcon = static_cast<S32>(AeloIcons::forTool(command));
}

void LLButton::setAeloAppearanceGlyph(S32 glyph)
{
    mAeloGlyph = glyph;
}

bool LLButton::modernSurface() const
{
    using namespace AeloAppearance;
    if (!AeloAppearance::enabled() || !AurexaGlass::enabled(this) || Role(mAeloRole) == Role::Native) return false;
    if (Role(mAeloRole) != Role::Auto) return true;
    if (!mScaleImage || !mImageUnselected) return false;
    const auto& name = mImageUnselected->getName();
    return name.find("PushButton") == 0 || name.find("Combo") == 0 || name.find("Tab") == 0 ||
        name.find("LoginAction") == 0 || name == "AurexaChromeNeutral" || name == "AurexaGlassSurface" ||
        name == "AurexaConversationControl";
}

bool LLButton::modernHit(S32 x, S32 y) const
{
    const auto role = AeloAppearance::Role(mAeloRole);
    const auto box = getLocalRect();
    if (role == AeloAppearance::Role::Compass && AeloAppearance::compassHit)
        return AeloAppearance::compassHit(box, x, y);
    const auto shape = AeloAppearance::tokens.shape;
    if (shape != AeloAppearance::Shape::Theme && AurexaGlass::enabled(this) &&
        (role == AeloAppearance::Role::HitOnly || role == AeloAppearance::Role::Toolbar ||
         (mScaleImage && mImageUnselected && AurexaGlass::buttonSurface(mImageUnselected->getName()))))
        return AeloAppearance::contains(box, x, y, AeloAppearance::controlRadius(box), shape);
    return true;
}

bool LLButton::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if (!modernHit(x, y)) return false;
    if(AeloEditorial::active&&getEnabled()&&mAeloLayoutIcon==S32(AeloIcons::Icon::Photo))
        AeloEditorial::shutterAt=LLFrameTimer::getElapsedSeconds();
    if (!childrenHandleMouseDown(x, y, mask))
    {
        if (mAeloLayoutIcon && getEnabled() && AeloNativePremium::artwork.motion)
        {
            const auto premium = AurexaGlass::premiumStyle();
            if (!premium.empty() && !AeloNativePremium::isSignature(premium))
                AeloDockMotion::activate(LLFrameTimer::getElapsedSeconds());
        }
        // Route future Mouse messages here preemptively.  (Release on mouse up.)
        gFocusMgr.setMouseCapture( this );
        AeloFluid::touch(this, F32(x) / F32(llmax(1, getRect().getWidth())), F32(y) / F32(llmax(1, getRect().getHeight())));

        if (hasTabStop() && !getIsChrome())
        {
            setFocus(true);
        }

        if (!mFunctionName.empty())
        {
            LL_DEBUGS("UIUsage") << "calling mouse down function " << mFunctionName << LL_ENDL;
            LLUIUsage::instance().logCommand(mFunctionName);
            LLUIUsage::instance().logControl(getPathname());
        }

        /*
         * ATTENTION! This call fires another mouse down callback.
         * If you wish to remove this call emit that signal directly
         * by calling LLUICtrl::mMouseDownSignal(x, y, mask);
         */
        LLUICtrl::handleMouseDown(x, y, mask);

        LLViewerEventRecorder::instance().updateMouseEventInfo(x,y,-55,-55,getPathname());

        if(mMouseDownSignal) (*mMouseDownSignal)(this, LLSD());

        mMouseDownTimer.start();
        mMouseDownFrame = (S32) LLFrameTimer::getFrameCount();
        mMouseHeldDownCount = 0;


        if (getSoundFlags() & MOUSE_DOWN)
        {
            playAurexaClick(false);
        }
    }
    return true;
}


bool LLButton::handleMouseUp(S32 x, S32 y, MASK mask)
{
    // We only handle the click if the click both started and ended within us
    if( hasMouseCapture() )
    {
        // reset timers before focus change, to not cause
        // additional commits if mCommitOnCaptureLost.
        resetMouseDownTimer();

        // Always release the mouse
        gFocusMgr.setMouseCapture( NULL );

        /*
         * ATTENTION! This call fires another mouse up callback.
         * If you wish to remove this call emit that signal directly
         * by calling LLUICtrl::mMouseUpSignal(x, y, mask);
         */
        LLUICtrl::handleMouseUp(x, y, mask);
        LLViewerEventRecorder::instance().updateMouseEventInfo(x,y,-55,-55,getPathname());

        // Regardless of where mouseup occurs, handle callback
        if(mMouseUpSignal) (*mMouseUpSignal)(this, LLSD());

        // DO THIS AT THE VERY END to allow the button to be destroyed as a result of being clicked.
        // If mouseup in the widget, it's been clicked
        if (pointInView(x, y) && modernHit(x, y))
        {
            const AeloOriginMotion::ScopedWidget origin(*this, true);
            if (AurexaGlass::hudButtonFeedback())
                mAurexaReleasedAt = LLFrameTimer::getElapsedSeconds();
            if (getSoundFlags() & MOUSE_UP)
            {
                playAurexaClick(true);
            }

            if (mIsToggle)
            {
                toggleState();
            }

            recordPremiumClick(this, F32(x) / F32(llmax(1, getRect().getWidth())),
                1.f - F32(y) / F32(llmax(1, getRect().getHeight())));
            AeloNativePremium::Meridian::strike(this, F32(x) / F32(llmax(1, getRect().getWidth())),
                F32(y) / F32(llmax(1, getRect().getHeight())));
            LLUICtrl::onCommit();
        }
    }
    else
    {
        childrenHandleMouseUp(x, y, mask);
    }

    return true;
}

bool    LLButton::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    if (mHandleRightMouse && !childrenHandleRightMouseDown(x, y, mask))
    {
        // Route future Mouse messages here preemptively.  (Release on mouse up.)
        gFocusMgr.setMouseCapture( this );

        if (hasTabStop() && !getIsChrome())
        {
            setFocus(true);
        }

//      if (pointInView(x, y))
//      {
//      }
        // send the mouse down signal
        LLUICtrl::handleRightMouseDown(x,y,mask);
        // *TODO: Return result of LLUICtrl call above?  Should defer to base class
        // but this might change the mouse handling of existing buttons in a bad way
        // if they are not mouse opaque.
    }

    return true;
}

bool    LLButton::handleRightMouseUp(S32 x, S32 y, MASK mask)
{
    if (mHandleRightMouse)
    {
        // We only handle the click if the click both started and ended within us
        if( hasMouseCapture() )
        {
            // Always release the mouse
            gFocusMgr.setMouseCapture( NULL );

    //      if (pointInView(x, y))
    //      {
    //          mRightMouseUpSignal(this, x,y,mask);
    //      }
        }
        else
        {
            childrenHandleRightMouseUp(x, y, mask);
        }

        // send the mouse up signal
        LLUICtrl::handleRightMouseUp(x,y,mask);
        // *TODO: Return result of LLUICtrl call above?  Should defer to base class
        // but this might change the mouse handling of existing buttons in a bad way.
        // if they are not mouse opaque.
    }
    return true;
}

void LLButton::onMouseLeave(S32 x, S32 y, MASK mask)
{
    LLUICtrl::onMouseLeave(x, y, mask);

    setHighlight(false);
}

void LLButton::setHighlight(bool b)
{
    if (mNeedsHighlight != b)
    {
        mNeedsHighlight = b;
        mFontBuffer.reset();
    }
}

bool LLButton::handleHover(S32 x, S32 y, MASK mask)
{
    if (!modernHit(x, y) && !hasMouseCapture())
    {
        setHighlight(false);
        return false;
    }
    if (isInEnabledChain()
        && (!gFocusMgr.getMouseCapture() || gFocusMgr.getMouseCapture() == this))
    {
        setHighlight(true);
    }

    if (!childrenHandleHover(x, y, mask))
    {
        if (mMouseDownTimer.getStarted())
        {
            F32 elapsed = getHeldDownTime();
            if( mHeldDownDelay <= elapsed && mHeldDownFrameDelay <= (S32)LLFrameTimer::getFrameCount() - mMouseDownFrame)
            {
                LLSD param;
                param["count"] = mMouseHeldDownCount++;
                if (mHeldDownSignal) (*mHeldDownSignal)(this, param);
            }
        }

        // We only handle the click if the click both started and ended within us
        const bool hand = isInEnabledChain() && (mHoverHandCursor || AurexaGlass::hudButtonFeedback() || modernSurface());
        getWindow()->setCursor(hand ? UI_CURSOR_HAND : UI_CURSOR_ARROW);
        LL_DEBUGS("UserInput") << "hover handled by " << getName() << LL_ENDL;
    }
    return true;
}

void LLButton::getOverlayImageSize(S32& overlay_width, S32& overlay_height)
{
    if (mAeloLayoutIcon)
    {
        overlay_width = overlay_height = llmin(getRect().getWidth(), getRect().getHeight(),
            ll_round(AeloIcons::size(static_cast<float>(getRect().getHeight()), !getCurrentLabel().empty())));
        return;
    }
    overlay_width = mImageOverlay->getWidth();
    overlay_height = mImageOverlay->getHeight();

    F32 scale_factor = llmin((F32)getRect().getWidth() / (F32)overlay_width, (F32)getRect().getHeight() / (F32)overlay_height, 1.f);
    overlay_width = ll_round((F32)overlay_width * scale_factor);
    overlay_height = ll_round((F32)overlay_height * scale_factor);
}


F32 LLButton::aurexaReleaseGlow() const
{
    if (mAurexaReleasedAt < 0. || !AurexaGlass::hudButtonFeedback() ||
        !gFocusMgr.getAppHasFocus() || !isInEnabledChain()) return 0.f;
    const F32 age = F32(F64(LLFrameTimer::getElapsedSeconds()) - mAurexaReleasedAt);
    static LLUICachedControl<bool> reduced("AurexaReducedMotion", false);
    static LLUICachedControl<U32> intensity("RPOrbitClickIntensity", 1U);
    constexpr F32 strengths[]{.28f, .64f, 1.f};
    const F32 strength = strengths[llmin(intensity(), 2U)];
    if (reduced) return age < .08f ? strength * .45f : 0.f;
    const F32 remain = llclamp(1.f - age / .16f, 0.f, 1.f);
    return remain * remain * strength;
}

// virtual
void LLButton::draw()
{
    drawWithDockEdge(-1, 1.f);
}

void LLButton::drawWithDockEdge(S32 dock, F32 magnification, bool editing)
{
    // A window that paints its own header keeps its title buttons as click targets only.
    if (mAeloRole == S32(AeloAppearance::Role::HitOnly) && mAeloGlyph > S32(AeloAppearance::Glyph::None) &&
        mAeloGlyph <= S32(AeloAppearance::Glyph::Help)) return;
    const AeloReference::KeyScope referenceKey(static_cast<AeloIcons::Icon>(mAeloLayoutIcon));
    static LLCachedControl<bool> sEnableButtonFlashing(*LLUI::getInstance()->mSettingGroups["config"], "EnableButtonFlashing", true);
    F32 alpha = mUseDrawContextAlpha ? getDrawContext().mAlpha : getCurrentTransparency();

    bool pressed_by_keyboard = false;
    if (hasFocus())
    {
        pressed_by_keyboard = gKeyboard->getKeyDown(' ') || (mCommitOnReturn && gKeyboard->getKeyDown(KEY_RETURN));
    }

    bool mouse_pressed_and_over = false;
    if (hasMouseCapture())
    {
        S32 local_mouse_x ;
        S32 local_mouse_y;
        LLUI::getInstance()->getMousePositionLocal(this, &local_mouse_x, &local_mouse_y);
        mouse_pressed_and_over = pointInView(local_mouse_x, local_mouse_y);
    }

    bool enabled = isInEnabledChain();

    bool pressed = pressed_by_keyboard
                    || mouse_pressed_and_over
                    || mForcePressedState;
    bool selected = getToggleState();

    // Drawing only: retain the original focus, hit rectangle and input handlers.
    static LLCachedControl<bool> reduced_motion(*LLUI::getInstance()->mSettingGroups["config"], "AurexaReducedMotion", false);
    static LLCachedControl<F32> hover_duration(*LLUI::getInstance()->mSettingGroups["config"], "AurexaHoverDuration", 0.15f);
    static LLCachedControl<F32> hover_lift(*LLUI::getInstance()->mSettingGroups["config"], "AurexaHoverLift", 2.f);
    const F32 transition = reduced_motion ? 1.f : LLSmoothInterpolation::getInterpolant(llclamp(F32(hover_duration), 0.12f, 0.18f) / 3.f);
    bool use_glow_effect = false;
    LLColor4 highlighting_color = LLColor4::white;
    LLColor4 glow_color = LLColor4::white;
    LLRender::eBlendType glow_type = LLRender::BT_ADD_WITH_ALPHA;
    LLUIImage* imagep = NULL;
    LLUIImage* image_glow = NULL;

    //  Cancel sticking of color, if the button is pressed,
    //  or when a flashing of the previously selected button is ended
    if (mFlashingTimer
        && ((selected && !mFlashingTimer->isFlashingInProgress() && !mForceFlashing) || pressed))
    {
        mFlashing = false;
    }

    bool flash = mFlashing && sEnableButtonFlashing && !reduced_motion;

    if (pressed && mDisplayPressedState)
    {
        imagep = selected ? mImagePressedSelected : mImagePressed;
    }
    else if ( mNeedsHighlight )
    {
        if (selected)
        {
            if (mImageHoverSelected)
            {
                imagep = mImageHoverSelected;
            }
            else
            {
                imagep = mImageSelected;
                use_glow_effect = true;
            }
        }
        else
        {
            if (mImageHoverUnselected)
            {
                imagep = mImageHoverUnselected;
            }
            else
            {
                imagep = mImageUnselected;
                use_glow_effect = true;
            }
        }
    }
    else
    {
        imagep = selected ? mImageSelected : mImageUnselected;
    }

    // Override if more data is available
    // HACK: Use gray checked state to mean either:
    //   enabled and tentative
    // or
    //   disabled but checked
    if (!mImageDisabledSelected.isNull()
        &&
            ( (enabled && getTentative())
            || (!enabled && selected ) ) )
    {
        imagep = mImageDisabledSelected;
    }
    else if (!mImageDisabled.isNull()
        && !enabled
        && !selected)
    {
        imagep = mImageDisabled;
    }

    image_glow = imagep;

    if (mFlashing && !reduced_motion)
    {
        if (flash && mImageFlash)
        {
            // if button should flash and we have icon for flashing, use it as image for button
            image_glow = mImageFlash;
        }

        // provide fade-in and fade-out via flash_color
        if (mFlashingTimer)
        {
            LLColor4 flash_color = mFlashBgColor.get();
            use_glow_effect = true;
            glow_type = LLRender::BT_ALPHA; // blend the glow

            if (mFlashingTimer->isCurrentlyHighlighted() || !mFlashingTimer->isFlashingInProgress())
            {
                glow_color = flash_color;
            }
            else if (mNeedsHighlight)
            {
                glow_color = highlighting_color;
            }
            else
            {
                // will fade from highlight color
                glow_color = flash_color;
            }
        }
    }

    if (mNeedsHighlight && !imagep)
    {
        use_glow_effect = true;
    }

    // Figure out appropriate color for the text
    LLColor4 label_color;

    // label changes when button state changes, not when pressed
    if ( enabled )
    {
        if ( getToggleState() )
        {
            label_color = mSelectedLabelColor.get();
        }
        else
        {
            label_color = mUnselectedLabelColor.get();
        }
    }
    else
    {
        if ( getToggleState() )
        {
            label_color = mDisabledSelectedLabelColor.get();
        }
        else
        {
            label_color = mDisabledLabelColor.get();
        }
    }

    // Only Aelo's neutral surface assets use the theme palette. Legacy icon
    // textures keep their authored colors (media, mute, checkboxes, window controls).
    LLColor4 surface_color = selected ? mSelectedImageColor.get() : mImageColor.get();
    static LLUIColor aurexa_control = LLUIColorTable::instance().getColor("AurexaControl");
    static LLUIColor aurexa_selected = LLUIColorTable::instance().getColor("AurexaSelected");
    static LLUIColor aurexa_ink = LLUIColorTable::instance().getColor("AurexaSelectedInk");
    static LLUIColor aurexa_focus = LLUIColorTable::instance().getColor("AurexaFocus");
    if (imagep)
    {
        const std::string& image_name = imagep->getName();
        if (image_name == "AurexaChromeNeutral") surface_color = aurexa_control;
        else if (image_name == "AurexaGlassSelected")
        {
            surface_color = aurexa_selected;
            if (enabled) label_color = aurexa_ink;
            // Additive white hover glow can reduce contrast for mid-tone custom
            // colors. Selected tools retain lift/press/focus feedback instead.
            if (!mFlashing) { use_glow_effect = false; mCurGlowStrength = 0.f; }
        }
        else if (image_name == "AurexaSlotSelected" || image_name == "AurexaSlotHover" || image_name.find("DockOutline") != std::string::npos) surface_color = aurexa_focus;
    }

    // Keep the native artwork footprint for unscaled controls. Checkbox and
    // radio hit targets include their labels, so stretching to the full button
    // rect would cover the text; drawing a 32/128px themed texture at its raw
    // size also spills into adjacent controls.
    LLUIImage* const native_image = imagep;
    const bool modern = modernSurface();
    const bool modern_ui = AeloAppearance::enabled() && AurexaGlass::enabled(this);
    const auto nativeStyle = AurexaGlass::premiumStyle();
    const bool native_theme = AeloNativePremium::find(nativeStyle) && AurexaGlass::enabled(this);
    const auto* atelier = native_theme ? AeloAtelier::find(nativeStyle) : nullptr;
    std::optional<AeloNativePremium::Isoline::Paper> isoline;
    if (native_theme && AeloNativePremium::isSignature(nativeStyle)) isoline = AeloNativePremium::Isoline::paper(nativeStyle);
    const auto appearance_role = AeloAppearance::Role(mAeloRole);
    const auto& unselected_name = mImageUnselected ? mImageUnselected->getName() : LLStringUtil::null;
    const bool shared_pack = !atelier && AurexaGlass::drawPackSurface && AurexaGlass::enabled(this);
    if(native_theme)label_color=AurexaGlass::ink(label_color,this);
    const bool flat = AurexaGlass::standard() && AurexaGlass::enabled(this);
    const bool check = (modern_ui || shared_pack || native_theme || flat) && !mScaleImage && unselected_name.find("Checkbox") != std::string::npos;
    const bool radio = (modern_ui || shared_pack || native_theme || flat) && !mScaleImage && unselected_name.find("Radio") != std::string::npos;
    if (!modern_ui && !native_theme && AurexaGlass::enabled(this))
    {
        label_color = AurexaGlass::ink(label_color, this);
        if (imagep && (imagep->getName().find("Checkbox_") == 0 || imagep->getName().find("RadioButton_") == 0))
        {
            const bool radio = imagep->getName().find("RadioButton_") == 0;
            static LLUIImagePtr check_on = LLUI::getUIImage("AurexaGlassCheckOn"), check_off = LLUI::getUIImage("AurexaGlassCheckOff");
            static LLUIImagePtr radio_on = LLUI::getUIImage("AurexaGlassRadioOn"), radio_off = LLUI::getUIImage("AurexaGlassRadioOff");
            LLUIImagePtr replacement = radio ? (selected ? radio_on : radio_off) : (selected ? check_on : check_off);
            if (AurexaGlass::decorative()) replacement = AurexaGlass::themedImage(
                radio ? (selected ? "RadioOn" : "RadioOff") : (selected ? "CheckOn" : "CheckOff"));
            if (replacement) { imagep = replacement; image_glow = replacement; }
            surface_color = AurexaGlass::whiteMatte() ? LLColor4(.18f,.23f,.29f,1.f) : LLColor4::white;
        }
        else if (imagep && AurexaGlass::buttonSurface(imagep->getName()))
        {
            static LLUIImagePtr glass = LLUI::getUIImage("AurexaGlassSurface");
            if (AurexaGlass::solidStyle() || AurexaGlass::loginView(this))
            {
                imagep = AurexaGlass::loginView(this) ? AurexaGlass::loginImage(selected || pressed ? "Selected" : mNeedsHighlight ? "Hover" : "Control") :
                    AurexaGlass::themedImage(selected || pressed ? "Selected" : mNeedsHighlight ? "Hover" : "Control");
                image_glow = imagep;
                surface_color = !AurexaGlass::decorative() && (selected || pressed) ? aurexa_selected.get() : LLColor4::white;
                surface_color.mV[3] = enabled ? 1.f : .4f;
                if ((AurexaGlass::desktopStyle() || ((AurexaGlass::dashboard() || AurexaGlass::modern()) && !AurexaGlass::decorative())) && (selected || pressed))
                {
                    surface_color = aurexa_selected.get();
                    surface_color.mV[3] = enabled ? 1.f : .4f;
                    label_color = aurexa_ink.get();
                    label_color.mV[3] = enabled ? 1.f : .5f;
                    use_glow_effect = false; mCurGlowStrength = 0.f;
                }
                else if (AurexaGlass::decorative())
                {
                    label_color = AurexaGlass::lofi() ? LLColor4(.27f,.17f,.12f,enabled ? 1.f : .5f) : AurexaGlass::lightSurface() ? LLColor4(.12f,.15f,.19f,enabled ? 1.f : .5f) : LLColor4(1.f,1.f,1.f,enabled ? 1.f : .5f);
                    use_glow_effect = false; mCurGlowStrength = 0.f;
                }
                else if (enabled && (selected || pressed)) label_color = aurexa_ink.get();
            }
            else
            {
            // This branch belongs exclusively to Glass; other theme art is unchanged.
            LLUIImagePtr control = LLUI::getUIImage(selected || pressed ? "AurexaConversationSelected" :
                mNeedsHighlight ? "AurexaConversationHover" : "AurexaConversationControl");
            if (control) { imagep = control; image_glow = control; }
            else if (glass) { imagep = glass; image_glow = glass; }
            surface_color = LLColor4::white;
            if (selected) surface_color = LLUIColorTable::instance().getColor("AurexaGlassTint");
            surface_color.mV[3] = enabled ? 1.f : .4f;
            }
        }
        else if (AurexaGlass::lightSurface() && imagep && imagep->getName().find("Icon_") == 0)
            surface_color = AurexaGlass::ink(surface_color, this);
    }

    const bool fit_themed_art = !mScaleImage && native_image && imagep &&
        native_image != imagep;
    const bool styled_surface = (mScaleImage || fit_themed_art) && native_image &&
        AurexaGlass::buttonSurface(native_image->getName()) && AurexaGlass::enabled(this);
    const bool pack_chrome = styled_surface && shared_pack;
    // Every theme but premium ones and HUD packs uses the redesign's buttons.
    const bool redesign_chrome = !modern_ui && styled_surface && !native_theme && !pack_chrome &&
        AurexaGlass::redesignControls() && !AurexaGlass::loginView(this);
    const bool theme_chrome = !redesign_chrome && ((native_theme && styled_surface) || pack_chrome || (!modern_ui && styled_surface && AurexaGlass::buttonStylesEnabled() &&
        !AurexaGlass::loginView(this)));
    const bool premium_chrome = !redesign_chrome && !modern_ui && styled_surface && !theme_chrome && !AurexaGlass::artStyle().empty();
    const bool orbit_chrome = !redesign_chrome && !modern_ui && styled_surface && !theme_chrome && !premium_chrome &&
        AurexaGlass::orbitChrome() && !AurexaGlass::loginView(this);
    const bool title_glyph = appearance_role == AeloAppearance::Role::Icon &&
        mAeloGlyph > S32(AeloAppearance::Glyph::None) && mAeloGlyph <= S32(AeloAppearance::Glyph::Help);
    const bool atelier_key = atelier && !check && !radio && (title_glyph || modern || theme_chrome) &&
        appearance_role != AeloAppearance::Role::HitOnly && appearance_role != AeloAppearance::Role::Compass;
    const bool isoline_key = isoline && !title_glyph && !check && !radio && (modern || theme_chrome) &&
        appearance_role != AeloAppearance::Role::HitOnly && appearance_role != AeloAppearance::Role::Compass;
    const bool isoline_solid = isoline_key && enabled && ((selected && mAeloMarked) || appearance_role == AeloAppearance::Role::Primary) &&
        !ll::ui::SearchableControl::getHighlighted();
    const bool pack_dock_key = shared_pack && appearance_role == AeloAppearance::Role::Toolbar &&
        AurexaGlass::drawPackDockKey;
    const bool custom_chrome = title_glyph || modern || check || radio || theme_chrome || premium_chrome ||
        orbit_chrome || pack_dock_key || redesign_chrome;
    const bool focused = hasFocus() && mDrawFocusBorder;
    LLRect themed_art_rect;
    if (fit_themed_art)
    {
        const S32 width = llmin(native_image->getWidth(), getRect().getWidth());
        const S32 height = llmin(native_image->getHeight(), getRect().getHeight());
        themed_art_rect = LLRect(0, getRect().getHeight(), width, getRect().getHeight() - height);
    }

    // Sample once, before any chrome. Keep the original focus, label and
    // overlay registered with the paint throughout the press and rebound.
    const bool premiumControl = native_theme && !isoline && !check && !radio &&
        (modern || theme_chrome || title_glyph) && appearance_role != AeloAppearance::Role::HitOnly &&
        appearance_role != AeloAppearance::Role::Compass;
    const auto gestureFace = fit_themed_art && !modern && !title_glyph ? themed_art_rect : getLocalRect();
    AeloKeyMotion::Pose gesture{};
    if (premiumControl && editing)
        sPremiumButtons.forget(this);
    else if (premiumControl)
    {
        const bool over = mNeedsHighlight && (!gFocusMgr.getMouseCapture() || hasMouseCapture());
        gesture = premiumGesturePose(gestureFace, nativeStyle, over, mouse_pressed_and_over || pressed_by_keyboard, alpha, false);
    }
    const bool paintedControl = premiumControl && !atelier && !title_glyph;
    const bool floating = mFloatingStyle && !paintedControl;
    if (floating)
    {
        const F32 lift = reduced_motion ? 0.f : (enabled && pressed ? -1.f :
            (enabled && mNeedsHighlight ? llclamp(F32(hover_lift), 0.f, 3.f) : 0.f));
        mFloatingLift = reduced_motion ? 0.f :
            (pressed && AurexaGlass::hudButtonFeedback()) ? lift : lerp(mFloatingLift, lift, transition);
        LLUI::pushMatrix();
        LLUI::translate(0.f, mFloatingLift);
    }
    std::optional<AurexaProfileDraw::Placed> paintedLift;
    if (paintedControl && gesture.s > 0.f)
    {
        // Classic uses local coordinates, even though its toolbar keys
        // travel like the HUD keys. Its optional magnifier has already run.
        gesture.hud = dock >= 0;
        auto shift = AeloKeyMotion::travel(gesture, gesture.w, gesture.h);
        if (magnification > 1.f && shift.scale > 1.f)
            shift.scale = llmax(1.f, shift.scale / magnification);
        if (shift.moving())
        {
            const F32 cx = F32(gestureFace.getCenterX()), cy = F32(gestureFace.getCenterY());
            const F32 dx = dock==0 ? shift.offset : dock==1 ? -shift.offset : 0.f;
            const F32 dy = dock==0 || dock==1 ? 0.f : shift.offset;
            paintedLift.emplace(cx + dx, cy + dy, 0.f, shift.scale, shift.scale, cx, cy);
        }
    }

    // Highlight if needed
    if( ll::ui::SearchableControl::getHighlighted() )
        label_color = ll::ui::SearchableControl::getHighlightFontColor();

    const bool transparent_focus = !imagep || imagep->getName() == "AurexaTransparent";
    // Use the rendered artwork for focus, including its transparent edges.
    if (focused && !custom_chrome && !transparent_focus)
    {
        if (fit_themed_art)
            imagep->drawBorder(themed_art_rect, gFocusMgr.getFocusColor() % alpha, gFocusMgr.getFocusFlashWidth());
        else
            drawBorder(imagep, gFocusMgr.getFocusColor() % alpha, gFocusMgr.getFocusFlashWidth());
    }

    if (use_glow_effect)
    {
        mCurGlowStrength = lerp(mCurGlowStrength,
                    mFlashing ? (mFlashingTimer->isCurrentlyHighlighted() || !mFlashingTimer->isFlashingInProgress() || mNeedsHighlight? 1.f : 0.f) : mHoverGlowStrength,
                    transition);
    }
    else
    {
        mCurGlowStrength = lerp(mCurGlowStrength, 0.f, transition);
    }

    const auto* captionOwner = title_glyph ? dynamic_cast<const LLFloater*>(getParent()) : nullptr;
    const bool desktopCaption = captionOwner && captionOwner->hasDesktopCaption() && AurexaGlass::standard() &&
        (AeloStandard::mac() || AeloStandard::win());
    const bool hoverGroup = desktopCaption && AeloStandard::mac() && captionOwner->captionButtonsHighlighted();
    const F32 hover_target = enabled && (mNeedsHighlight || hoverGroup) && !pressed ? 1.f : 0.f;
    const bool seamControl = isoline && isoline->world == AeloNativePremium::Isoline::Paper::World::Seam;
    const bool stillSeam = seamControl && (!AeloNativePremium::SignatureFinish::worldMotion || !AeloNativePremium::Isoline::lively());
    mAurexaHover = reduced_motion || stillSeam ? hover_target : lerp(mAurexaHover, hover_target, transition);
    const F32 emphasis = stillSeam ? hover_target : llmax(mAurexaHover, aurexaReleaseGlow());
    // Overview uses reversed ink for the current choice and primary action.
    // Keep focus independent of selection and use the same ink for icon and label.
    const auto drawIsolineControl = [&](const LLRect& rect)
    {
        using World = AeloNativePremium::Isoline::Paper::World;
        const bool capsule = isoline->world == World::Drift || isoline->world == World::Chroma;
        const F32 radius = isoline->world == AeloNativePremium::Isoline::Paper::World::Typeset ? 0.f :
            capsule ? .5f*rect.getHeight() :
            appearance_role == AeloAppearance::Role::Primary ? 18.f : 8.f;
        // A tab is marked by the ground that rises under it, so it has no plate of its own.
        AeloNativePremium::Isoline::button(this, rect, radius, *isoline, isoline_solid, pressed, focused, emphasis,
            seamControl && !enabled ? .5f * alpha : alpha, mAeloMarked);
        if (seamControl) return; // the metal catches the press along its teeth
        const auto pulse = capsule ?
            AeloNativePremium::SignatureFinish::accent(*isoline) :
            isoline->meridian ? AeloNativePremium::Meridian::palette().accent : AeloNativePremium::Isoline::signal();
        AeloStandard::ripple(this, rect, radius, pulse % (.30f * alpha));
    };
    const auto isolineInk = [&]
    {
        return isoline_solid ? isoline->face : !enabled ? isoline->muted : mAeloMarked || selected ? isoline->ink :
            AurexaProfileDraw::mix(isoline->muted, isoline->ink, llclamp(emphasis, 0.f, 1.f));
    };

    // Draw button image, if available.
    // Otherwise draw basic rectangular button.
    if (pack_dock_key && AurexaGlass::drawPackDockKey(getLocalRect(), alpha * (enabled ? 1.f : .48f),
        emphasis, selected || focused, pressed, 0.f))
    {
        label_color = AurexaGlass::packInk % (enabled ? 1.f : .65f);
    }
    else if (atelier_key)
    {
        // Both native and modern keys use the same surface and foreground.
        // PackSurface::Selected would collapse a held press into a selection.
        using Surface = AeloNativePremium::Surface;
        const bool down = enabled && pressed;
        const bool solid = enabled && !down && !title_glyph &&
            (selected || appearance_role == AeloAppearance::Role::Primary);
        const auto role = down ? Surface::UtilityPressed : solid ? Surface::UtilitySelected :
            enabled && emphasis > .15f ? Surface::UtilityHover : Surface::Utility;
        LLRect face = fit_themed_art && !modern && !title_glyph ? themed_art_rect : getLocalRect();
        if (title_glyph) face.stretch(-2);
        if (focused && enabled && llmin(face.getWidth(), face.getHeight()) >= 10)
        {
            const auto edge = AeloAppearance::rgb(atelier->ink);
            const F32 radius = llmin(F32(atelier->radius), F32(face.getHeight()) * (atelier->radius > 15 ? .5f : .29f));
            AurexaProfileDraw::rounded(face, radius, edge % alpha, edge % alpha);
            face.stretch(-2);
        }
        AeloNativePremium::Atelier::draw(*atelier, role, face, alpha, enabled ? emphasis : 0.f);
        label_color = AeloAppearance::rgb(solid ? atelier->onPrimary : atelier->ink) % (enabled ? 1.f : .60f);
        if (enabled && !solid && appearance_role == AeloAppearance::Role::Destructive)
        {
            const auto base = AurexaProfileDraw::mix(AeloAppearance::rgb(atelier->body), label_color, down ? .20f : .11f);
            label_color = AeloAppearance::readable(AeloAppearance::tokens.danger, base, 4.5f);
        }
        if (title_glyph || (modern && mAeloGlyph))
        {
            LLRect mark = getLocalRect();
            if (title_glyph && llmin(mark.getWidth(), mark.getHeight()) >= 14) mark.stretch(-3);
            AeloAppearance::glyph(AeloAppearance::Glyph(mAeloGlyph), mark, label_color % alpha);
        }
        if (ll::ui::SearchableControl::getHighlighted())
            label_color = ll::ui::SearchableControl::getHighlightFontColor();
    }
    else if (title_glyph && isoline)
    {
        // Use the full caption target for optical alignment. The icon paths
        // already have breathing room around their strokes.
        const auto& page = *isoline;
        const auto mark = AeloAppearance::Glyph(mAeloGlyph);
        const F32 opacity = alpha * (enabled ? 1.f : .55f);
        LLRect face = getLocalRect();
        face.stretch(-1);
        using AeloAppearance::Glyph;
        using AeloNativePremium::Isoline::glide;
        const bool closes = mark == Glyph::Close;
        const F32 over = llclamp(emphasis, 0.f, 1.f);
        const F32 down = llclamp(glide(this, AeloFluid::Part::Press, pressed ? 1.f : 0.f, AeloFluid::quick), 0.f, 1.f);
        face.stretch(-ll_round(1.2f * down));
        const F32 radius = .5f * F32(llmin(face.getWidth(), face.getHeight()));
        // Closing is the one that glows; the rest darken like any other key.
        const auto wash = closes ? AurexaProfileDraw::mix(AurexaProfileDraw::mix(page.raised, AeloNativePremium::Isoline::signal(), llmax(over, down)),
            LLColor4::black, .16f * down) : AurexaProfileDraw::mix(page.raised, page.ink, .14f * over + .86f * down * (1.f - .14f * over));
        if (seamControl)
        {
            const F32 heat = llmax(over, down);
            const auto metal = AurexaProfileDraw::mix(page.rule, page.muted, heat);
            const auto rim = focused ? AeloNativePremium::SignatureFinish::accent(page) : metal;
            const auto lit = closes ? AeloAppearance::rgb(0x761C32) : page.rule;
            AeloNativePremium::SignatureFinish::SeamHardware::bezel(face, 4.f, rim, focused ? rim : page.rule,
                AurexaProfileDraw::mix(page.raised, lit, heat), AurexaProfileDraw::mix(page.face, lit, .75f * heat), opacity, focused);
        }
        else if (page.world == AeloNativePremium::Isoline::Paper::World::Typeset)
            AeloNativePremium::SignatureFinish::plate(page, face, focused ? page.ink : page.rule, wash, opacity);
        else if (page.world == AeloNativePremium::Isoline::Paper::World::Chroma)
        {
            // A single drop of glass. Close fills with its own warning color.
            namespace Glass = AeloNativePremium::SignatureFinish::Liquid;
            Glass::Body drop(face, llmax(over, down) * 1.05f);
            drop.time = AeloNativePremium::Isoline::phase(AeloNativePremium::SignatureFinish::worldMotion);
            drop.ripple = drop.time != 0.f ? .03f * over : 0.f;
            Glass::vessel(drop, AurexaProfileDraw::mix(page.raised, page.ink, .07f), page.face,
                closes ? AeloNativePremium::Isoline::signal() : Glass::stock(), opacity, focused ? 1.f : over);
        }
        else
            AeloNativePremium::Isoline::plate(face, radius, (focused ? page.ink : wash) % opacity, wash % opacity);
        const auto ink = seamControl ? page.ink : closes ? AurexaProfileDraw::mix(page.ink, LLColor4::white, llmax(over, down)) :
            AurexaProfileDraw::mix(page.ink, page.face, page.world == AeloNativePremium::Isoline::Paper::World::Chroma ? 0.f : down);
        // The cross turns a quarter, the others lift a little.
        const F32 moved = seamControl ? 0.f :
            glide(this, AeloFluid::Part::Tilt, enabled && (mNeedsHighlight || pressed) ? 1.f : 0.f, AeloFluid::springy);
        const F32 x = F32(face.mLeft + face.mRight) * .5f, y = F32(face.mTop + face.mBottom) * .5f;
        std::optional<AurexaProfileDraw::Placed> sway;
        if (std::abs(moved) > .004f)
            sway.emplace(x, y, closes ? 90.f * moved : 0.f, 1.f + .08f * moved, 1.f + .08f * moved, x, y);
        AeloAppearance::glyph(mark, face, ink % opacity);
    }
    else if (desktopCaption)
    {
        using namespace AeloAppearance;
        using AurexaProfileDraw::mix;
        const auto mark = Glyph(mAeloGlyph);
        const auto box = getLocalRect();
        const auto& theme = AeloStandard::look;
        const bool close = mark == Glyph::Close;
        const bool mac = AeloStandard::mac();
        const F32 over = pressed || focused ? 1.f : llclamp(emphasis, 0.f, 1.f);
        const F32 opacity = alpha * (enabled ? 1.f : .48f);
        const S32 x = box.getCenterX(), y = box.getCenterY();
        const S32 half = llmin(box.getWidth(), box.getHeight()) / 2;
        // Missing actions keep a neutral, disabled slot. Hovering anywhere
        // in the group reveals all the available symbols together.
        if (mac && (close || mark == Glyph::Minimize || mark == Glyph::Restore))
        {
            const bool zoom = getName() == "llfloater_zoom_btn";
            const auto hue = enabled ? rgb(close ? 0xFF5F57 : mark == Glyph::Minimize ? 0xFFBD2E : 0x28C840) : theme.muted;
            const auto fill = pressed ? mix(hue, LLColor4::black, .18f) : hue;
            const S32 r = llmin(7, half);
            const LLRect lamp(x - r, y + r, x + r, y - r);
            AeloStandard::even(lamp, F32(r), mix(fill, LLColor4::black, .16f) % opacity);
            LLRect inside(lamp);
            inside.stretch(-1);
            AeloStandard::even(inside, F32(r - 1), fill % opacity);
            if (enabled && (over > .01f || tokens.increaseContrast))
            {
                const auto symbol = rgb(zoom ? 0x053B18 : 0x302421) % (opacity * (tokens.increaseContrast ? 1.f : over));
                if (zoom)
                {
                    // Two opposing diagonal corners. Point inward to restore.
                    const F32 span = F32(r - 1) * .57f;
                    const bool restore = captionOwner->desktopZoomed();
                    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
                    gGL.begin(LLRender::TRIANGLES);
                    gGL.color4fv(symbol.mV);
                    for (const F32 side : {-1.f, 1.f})
                    {
                        const F32 outer = side * span;
                        const F32 corner = restore ? side * .45f : outer;
                        const F32 reach = restore ? outer : -outer * .56f;
                        gGL.vertex2f(F32(x) + corner, F32(y) + corner);
                        gGL.vertex2f(F32(x) + reach, F32(y) + corner);
                        gGL.vertex2f(F32(x) + corner, F32(y) + reach);
                    }
                    gGL.end();
                }
                else glyph(mark, inside, symbol);
            }
        }
        else
        {
            // Keep the Windows caption marks compact inside generous targets.
            const F32 active = tokens.increaseContrast ? (mNeedsHighlight || focused || pressed ? 1.f : 0.f) :
                mac && !mNeedsHighlight && !focused && !pressed ? 0.f : over;
            LLColor4 ink = theme.ink;
            if (active > .01f)
            {
                LLRect wash(box);
                wash.stretch(-1);
                const auto tint = close ? rgb(pressed ? 0xB51D2C : 0xC42B1C) : theme.ink;
                AeloStandard::even(wash, mac ? 6.f : 3.f, tint % (opacity * active * (close ? 1.f : pressed ? .17f : .09f)));
                if (close)
                {
                    const auto under = mix(theme.head, tint, active);
                    if (contrast(LLColor4::white, under) > contrast(theme.ink, under)) ink = LLColor4::white;
                }
            }
            const S32 r = llmin(9, half);
            glyph(mark, LLRect(x - r, y + r, x + r, y - r), ink % opacity);
        }
    }
    else if (title_glyph)
    {
        using namespace AeloAppearance;
        const auto mark = Glyph(mAeloGlyph);
        const auto box = getLocalRect();
        LLRect face(box);
        face.stretch(-2);
        const bool packed = AurexaGlass::enabled(this) && AurexaGlass::drawPackSurface;
        const bool traffic = !packed && AurexaGlass::macOS() &&
            (mark == Glyph::Close || mark == Glyph::Minimize || mark == Glyph::Restore);
        const F32 radius = llmin(face.getWidth(), face.getHeight()) * .5f;
        const bool nativeTitle=AurexaGlass::nativeSurface(mark==Glyph::Close?AeloNativePremium::Surface::Close:
            mark==Glyph::Minimize?AeloNativePremium::Surface::Minimize:AeloNativePremium::Surface::Utility, // clean key, no bezel
            face,alpha*(enabled?1.f:.55f),emphasis,!reduced_motion);
        if(nativeTitle)
        {
            LLRect markBox(face);markBox.stretch(-3);
            const auto markInk = AeloReference::enabled() ? AeloNativePremium::referenceKeyInk() : tokens.ink;
            glyph(mark,markBox,markInk%(alpha * (enabled ? 1.f : .55f)));
        }
        else if (!packed && !traffic && !AurexaGlass::windows11() && AurexaGlass::redesignControls() && AurexaGlass::enabled(this))
        {
            // The redesign's title buttons (macOS keeps its traffic lights, Windows 11 its own caption buttons): no plate, a soft rounded wash on
            // hover and a thin, light mark.
            const auto ink = AurexaGlass::orbitInk();
            static const LLUIColor surface = LLUIColorTable::instance().getColor("AurexaOrbitSurface");
            const F32 active = pressed || focused ? 1.f : emphasis;
            const F32 opacity = alpha * (enabled ? 1.f : .5f);
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            if (active > .01f)
            {
                const auto wash = ink % ((pressed ? .16f : .10f) * active * opacity);
                AurexaProfileDraw::rounded(face, llmin(8.f, radius), wash, wash);
            }
            const auto tone = AurexaProfileDraw::mix(AurexaProfileDraw::mix(surface.get(), ink, .78f), ink, active) % opacity;
            if (mark == Glyph::Close)
            {
                const F32 cx = F32(box.getCenterX()), cy = F32(box.getCenterY());
                // A cross turned by a quarter is the same cross, so it can spin as the pointer arrives.
                std::optional<AurexaProfileDraw::Placed> spin;
                if (AurexaGlass::standard() && !tokens.reduceMotion && mAurexaHover > .01f)
                    spin.emplace(cx, cy, 90.f * mAurexaHover, 1.f, 1.f, cx, cy);
                const F32 half = llclamp(F32(llmin(box.getWidth(), box.getHeight())) * .18f, 3.5f, 5.5f);
                const F32 width = llmax(1.25f, half * .32f);
                const auto stroke = [&](F32 x1, F32 y1, F32 x2, F32 y2)
                {
                    const F32 dx = x2 - x1, dy = y2 - y1, length = std::sqrt(dx * dx + dy * dy);
                    const F32 nx = -dy / length * width * .5f, ny = dx / length * width * .5f;
                    const F32 ex = dx / length * width * .5f, ey = dy / length * width * .5f;
                    gGL.begin(LLRender::TRIANGLE_STRIP);
                    gGL.color4fv(tone.mV);
                    gGL.vertex2f(x1 - ex + nx, y1 - ey + ny);
                    gGL.vertex2f(x1 - ex - nx, y1 - ey - ny);
                    gGL.vertex2f(x2 + ex + nx, y2 + ey + ny);
                    gGL.vertex2f(x2 + ex - nx, y2 + ey - ny);
                    gGL.end();
                };
                stroke(cx - half, cy + half, cx + half, cy - half);
                stroke(cx - half, cy - half, cx + half, cy + half);
            }
            else
            {
                LLRect markBox(box);
                markBox.stretch(-3);
                glyph(mark, markBox, tone);
            }
        }
        else if (traffic)
        {
            const LLColor4 paint = mark == Glyph::Close ? rgb(0xFA695F) :
                mark == Glyph::Minimize ? rgb(0xEDB844) : rgb(0x5CC766);
            plate(face, radius, AurexaProfileDraw::mix(paint, LLColor4::white, .24f) % alpha,
                paint % alpha, Shape::Rounded);
            glyph(mark, face, rgb(0x24212B) % (alpha * (.20f + .80f * emphasis)));
        }
        else if (!packed && AurexaGlass::windows11())
        {
            const bool close = mark == Glyph::Close;
            if (emphasis > .01f || focused || pressed)
                shape(box, 3.f, rgb(close ? 0xC42B36 : 0xDCE5F4) % (alpha * (pressed || focused ? 1.f : emphasis)));
            glyph(mark, box, AurexaProfileDraw::mix(rgb(0x172338), LLColor4::white,
                close ? (pressed || focused ? 1.f : emphasis) : 0.f) % alpha);
        }
        else
        {
            const auto id = packed ? AurexaGlass::packTheme : AurexaGlass::presentation();
            const auto* collection = findTheme(collectionThemes, id);
            const auto& theme = collection ? *collection : standardTheme(id);
            const auto scene = packed ? AeloPremiumScenes::Style::None : AurexaGlass::premiumScene();
            auto ink = packed ? AurexaGlass::packInk : scene != AeloPremiumScenes::Style::None
                ? AeloPremiumScenes::materials(scene).ink : tokens.ink;
            const auto accent = packed ? AurexaGlass::packAccent : tokens.accent;
            const auto edge = packed ? AurexaGlass::packEdge : tokens.edge;
            const auto base = packed ? AurexaGlass::packRaisedColor : tokens.surface;
            const F32 active = pressed || focused ? 1.f : emphasis;
            const F32 opacity = alpha * (enabled ? 1.f : .55f);
            const auto mix = AurexaProfileDraw::mix;
            auto form = packed ? AurexaGlass::packControlShape : theme.shape;
            auto motif = theme.motif;
            F32 corner = radius * (packed ? AurexaGlass::packControlRoundness : .67f);
            if (id == "dashboard") { form = Shape::Rounded; corner = 2.f; }
            else if (id == "white_matte") { form = Shape::Bevel; corner = 3.f; }
            else if (id == "modern") { form = Shape::Squircle; corner = radius * .78f; }
            else if (id == "night_drive") { motif = Motif::Horizon; corner = radius; }
            else if (id == "porcelain") { motif = Motif::Prism; corner = radius * .50f; }
            else if (id == "glass") { motif = Motif::Ice; corner = radius; }
            else if (id == "glasshouse") { motif = Motif::Sprout; corner = radius; }
            else if (id == "deep_current") { motif = Motif::Tide; corner = radius; }
            else if (id == "seaside_reverie") { motif = Motif::Tide; corner = radius * .58f; }
            else if (id == "velvet_senpai") { motif = Motif::Ribbon; corner = radius * .76f; }
            else if (id == "arcade_cabinet") { form = Shape::Bevel; motif = Motif::Circuit; corner = radius * .43f; }
            else if (id == "paper_district") { form = Shape::Bevel; motif = Motif::Paper; corner = 3.f; }
            else if (id == "sample_room") { form = Shape::Compact; motif = Motif::Film; corner = 2.f; }
            else if (id == "night_service") { form = Shape::Capsule; motif = Motif::Signal; corner = radius; }
            else if (id == "kitty_hotline") { form = Shape::Squircle; motif = Motif::Paw; corner = radius * .82f; }
            const bool matte = id == "dashboard" || id == "white_matte";
            const auto fill = mix(base, accent, (matte ? .025f : .12f) + .16f * active);
            if (contrast(ink, fill) < 4.5f)
                ink = contrast(LLColor4::white, fill) >= contrast(LLColor4::black, fill) ?
                    LLColor4::white : LLColor4::black;
            if (face.getWidth() > 4 && face.getHeight() > 4)
            {
                const auto border = mix(edge, accent, .30f + .55f * active);
                plate(face, corner, border % opacity, mix(border, base, .25f) % opacity, form);
                LLRect inner(face);
                inner.stretch(-1);
                const auto gloss = mix(fill, ink, matte ? .0f : .055f + .05f * active);
                plate(inner, llmax(0.f,corner-1.f), gloss % opacity, fill % opacity, form);
                if (!matte && face.getWidth() >= 11 && face.getHeight() >= 11)
                {
                    const LLRect detail(face.mLeft+1, face.mTop-1, face.mLeft+5, face.mTop-5);
                    emblem(detail, motif, mix(accent, ink, .28f) % (opacity * (.62f + .38f * active)));
                }
            }
            LLRect markBox(box);
            markBox.stretch(-2);
            glyph(mark, markBox, ink % opacity);
        }
    }
    else if (modern)
    {
        bool pack_drawn = false;
        if (appearance_role != AeloAppearance::Role::HitOnly && appearance_role != AeloAppearance::Role::Compass)
        {
            if (isoline_key)
            {
                drawIsolineControl(getLocalRect());
                pack_drawn = true;
            }
            else pack_drawn = !check && !radio && AurexaGlass::packSurface(
                selected || pressed || focused ? AurexaGlass::PackSurface::Selected :
                emphasis > .15f ? AurexaGlass::PackSurface::Hover : AurexaGlass::PackSurface::Button,
                getLocalRect(), alpha * (enabled ? 1.f : .55f));
            if (!pack_drawn)
                AeloAppearance::button(getLocalRect(), appearance_role, alpha, selected, pressed, focused, emphasis, enabled);
        }
        const auto ink = isoline_key ? isolineInk() :
            pack_drawn ? (AeloReference::enabled() ? AeloNativePremium::referenceKeyInk() :
            native_theme ? AeloAppearance::tokens.ink : AurexaGlass::packInk) % (enabled ? 1.f : .65f) :
            AeloAppearance::buttonInk(appearance_role, selected, enabled);
        if (!ll::ui::SearchableControl::getHighlighted())
            label_color = ink;
        if (mAeloGlyph)
        {
            const bool title = AeloAppearance::Glyph(mAeloGlyph) <= AeloAppearance::Glyph::Help;
            if (title && emphasis < .1f && !pressed && !hasFocus())
            {
                LLRect dash = getLocalRect();
                dash.stretch(-llmax(1, llmin(dash.getWidth(), dash.getHeight()) / 3));
                AeloAppearance::shape(dash, 2.f, AeloAppearance::tokens.muted % (.52f * alpha));
            }
            else AeloAppearance::glyph(AeloAppearance::Glyph(mAeloGlyph), getLocalRect(), ink % alpha);
        }
    }
    else if (check || radio)
    {
        const S32 size = llmin(18, getRect().getHeight());
        const S32 middle = getRect().getHeight() / 2;
        const LLRect indicator(0, middle + (size + 1) / 2, size, middle - size / 2);
        const F32 radius = radio ? size * .5f : 5.f;
        const auto& token = AeloAppearance::tokens;
        // At checkbox size the sculpted artwork obscures the check itself.
        // Native themes keep their palette with a crisp, conventional indicator.
        const bool pack_indicator = shared_pack && !native_theme && AurexaGlass::packSurface(
            selected || pressed || focused ? AurexaGlass::PackSurface::Selected :
            emphasis > .15f ? AurexaGlass::PackSurface::Hover : AurexaGlass::PackSurface::Button,
            indicator, alpha * (enabled ? 1.f : .55f));
        const bool carved = flat && !pack_indicator;
        F32 drawn = 1.f; // how much of the mark is there yet
        if (carved) drawn = AeloStandard::check(indicator, radius, alpha * (enabled ? 1.f : .55f), selected, focused || emphasis > .15f,
            AeloStandard::look, this);
        if (isoline)
        {
            const auto& page = *isoline;
            const F32 opacity = alpha * (enabled ? 1.f : .55f);
            // The ink fills out from the middle, then the mark is written on it.
            const F32 full = AeloNativePremium::Isoline::glide(this, AeloFluid::Part::On, selected ? 1.f : 0.f,
                selected ? AeloFluid::springy : AeloFluid::quick);
            if (selected) drawn = llclamp((full - .35f) / .65f, 0.f, 1.f);
            const auto edge = selected || focused ? page.ink :
                AurexaProfileDraw::mix(page.raised, page.ink, .51f + .34f * emphasis);
            const auto rest = AurexaProfileDraw::mix(page.raised, page.ink, .08f * emphasis);
            const auto fill = full > .98f ? page.ink : rest;
            AeloNativePremium::Isoline::plate(indicator, radius, edge % opacity, fill % opacity);
            if (full > .02f && full <= .98f)
            {
                LLRect part(indicator);
                part.stretch(-ll_round(F32(size) * .5f * (1.f - full)));
                if (part.getWidth() > 1) AeloNativePremium::Isoline::plate(part, radius * full, page.ink % opacity, page.ink % opacity);
            }
            if (focused)
            {
                LLRect inset = indicator;
                inset.stretch(-1);
                AeloNativePremium::Isoline::plate(inset, radius - 1.f, (selected ? page.face : edge) % opacity, fill % opacity);
            }
        }
        else if (!pack_indicator && !carved)
            AeloAppearance::shape(indicator, radius, (focused || (flat && selected) ? token.accent :
                flat ? AurexaProfileDraw::mix(token.surface, token.ink, .52f) : token.edge) % alpha);
        LLRect inner(indicator);
        inner.stretch(-1);
        if (!isoline && !pack_indicator && !carved)
            AeloAppearance::shape(inner, radius - 1.f, (selected ? token.accent : token.surface) % alpha);
        if (selected || getTentative())
        {
            const auto mark = isoline ? (selected ? isoline->face : isoline->ink) :
                native_theme?AeloAppearance::readable(token.ink,selected?token.accent:token.surface,4.5f):
                pack_indicator ? LLColor4::white : selected ? token.onAccent : token.ink;
            if (radio)
            {
                inner.stretch(-4);
                const F32 x = F32(inner.mLeft + inner.mRight) * .5f, y = F32(inner.mBottom + inner.mTop) * .5f;
                std::optional<AurexaProfileDraw::Placed> grown;
                if (drawn < .999f) grown.emplace(x, y, 0.f, drawn, drawn, x, y);
                AeloAppearance::shape(inner, size * .5f - 5.f, mark % alpha);
            }
            else
            {
                gGL.color4fv((mark % alpha).mV);
                LLUI::setLineWidth(1.7f);
                if (getTentative()) AeloAppearance::stroke(indicator, {{.25f,.5f},{.75f,.5f}});
                else if (drawn >= .999f) AeloAppearance::stroke(indicator, {{.21f,.52f},{.42f,.31f},{.78f,.70f}});
                else
                {
                    // Written in one go: down the short arm, then up the long one.
                    const F32 down = llmin(drawn / .36f, 1.f), up = llmax(0.f, (drawn - .36f) / .64f);
                    AeloAppearance::stroke(indicator, {{.21f,.52f},{.21f+.21f*down,.52f-.21f*down}});
                    if (up > 0.f) AeloAppearance::stroke(indicator, {{.42f,.31f},{.42f+.36f*up,.31f+.39f*up}});
                }
                LLUI::setLineWidth(1.f);
            }
        }
        label_color = isoline ? (enabled ? isoline->ink : isoline->muted) :
            pack_indicator ? (native_theme?token.ink:LLColor4::white) % (enabled ? 1.f : .65f) :
            enabled ? token.ink : token.muted;
    }
    else if (imagep != NULL)
    {
        // apply automatic 50% alpha fade to disabled image
        LLColor4 disabled_color = mFadeWhenDisabled ? mDisabledImageColor.get() % 0.5f : mDisabledImageColor.get();
        if (mScaleImage || fit_themed_art)
        {
            const LLRect art_rect = fit_themed_art && !redesign_chrome ? themed_art_rect : getLocalRect();
            if (redesign_chrome)
            {
                const bool primary = appearance_role == AeloAppearance::Role::Primary;
                AurexaGlass::redesignButton(art_rect, alpha * (enabled ? 1.f : .5f), selected, pressed, focused,
                    emphasis, primary, this, mAeloMarked);
                if (!ll::ui::SearchableControl::getHighlighted())
                    label_color = AeloStandard::buttonInk(primary) % (enabled ? 1.f : primary ? .7f : .55f);
            }
            else if (isoline_key) drawIsolineControl(art_rect);
            else if (theme_chrome)
            {
                AurexaGlass::buttonChrome(art_rect, alpha * (enabled ? 1.f : .48f), selected || (native_theme && appearance_role==AeloAppearance::Role::Primary), pressed,
                    focused, emphasis, false, true, 0.f,
                    appearance_role==AeloAppearance::Role::Toolbar||appearance_role==AeloAppearance::Role::Primary||
                    art_rect.getHeight()>96||unselected_name.find("LoginAction")!=std::string::npos);
                if (!ll::ui::SearchableControl::getHighlighted())
                    label_color = (native_theme ? AeloAppearance::tokens.ink : pack_chrome ? LLColor4::white :
                        AurexaGlass::orbitInk()) % (enabled ? 1.f : .7f);
            }
            else if (premium_chrome)
                AurexaPremium::buttonSurface(AurexaGlass::artStyle(), art_rect, alpha * (enabled ? 1.f : .45f),
                    selected || focused, pressed, emphasis);
            else if (orbit_chrome)
            {
                AurexaGlass::orbitPanel(art_rect, alpha * (enabled ? 1.f : .48f), 7.f,
                    selected || pressed || focused, emphasis);
                label_color = AurexaGlass::orbitInk() % (enabled ? 1.f : .7f);
            }
            else
                imagep->draw(art_rect, (enabled ? surface_color : disabled_color) % alpha);
            if (!theme_chrome && !redesign_chrome && mCurGlowStrength > 0.01f)
            {
                gGL.setSceneBlendType(glow_type);
                image_glow->drawSolid(art_rect, glow_color % (mCurGlowStrength * alpha));
                gGL.setSceneBlendType(LLRender::BT_ALPHA);
            }
        }
        else
        {
            S32 y = getLocalRect().getHeight() - imagep->getHeight();
            imagep->draw(0, y, (enabled ? surface_color : disabled_color) % alpha);
            if (mCurGlowStrength > 0.01f)
            {
                gGL.setSceneBlendType(glow_type);
                image_glow->drawSolid(0, y, glow_color % (mCurGlowStrength * alpha));
                gGL.setSceneBlendType(LLRender::BT_ALPHA);
            }
        }
    }
    else
    {
        // no image
        LL_DEBUGS() << "No image for button " << getName() << LL_ENDL;
        // draw it in pink so we can find it
        gl_rect_2d(0, getRect().getHeight(), getRect().getWidth(), 0, LLColor4::pink1 % alpha, false);
    }

    // HUD hit regions receive a gesture in their panel's artwork pass.
    // Paint window feedback below the live label, overlay and focus ring.
    if (premiumControl) drawPremiumGesture(gestureFace, gesture, alpha, -1, dock);

    // Invisible hit regions can request a fallback outline. Artwork-backed
    // buttons already have a native hover image, glow, or themed surface.
    if (!modern_ui && !native_theme && mDrawHoverBorder && transparent_focus && emphasis > .01f)
    {
        static LLUIImagePtr ring = LLUI::getUIImage("AurexaSlotHover");
        static LLCachedControl<F32> strength(*LLUI::getInstance()->mSettingGroups["config"], "AurexaHoverGlow", .16f);
        if (ring) ring->draw(getLocalRect(), LLColor4::white %
            (alpha * emphasis * llclamp(F32(strength) * 3.f, 0.f, 1.f)));
    }

    if (!modern_ui && !native_theme && getCurrentLabel().empty() && !AurexaGlass::artStyle().empty() && enabled && imagep &&
        AurexaGlass::buttonSurface(imagep->getName()) && getRect().getWidth()>24)
    {
        static LLCachedControl<bool> motion(*LLUI::getInstance()->mSettingGroups["config"], "AurexaPremiumMotion", true);
        const F32 phase=F32(LLFrameTimer::getElapsedSeconds());
        AurexaPremium::buttonAccent(AurexaGlass::artStyle(),getLocalRect(),phase,!reduced_motion && motion,alpha);
    }

    if (shared_pack && !ll::ui::SearchableControl::getHighlighted())
        label_color = AurexaGlass::ink(label_color, this);
    else if (!modern_ui && !native_theme && !AurexaGlass::artStyle().empty() && native_image && AurexaGlass::buttonSurface(native_image->getName()) && AurexaGlass::enabled(this))
        label_color = AurexaAtelier::controlInk(AurexaGlass::artStyle()) % (enabled?1.f:.5f);

    // let overlay image and text play well together
    S32 text_left = mLeftHPad;
    S32 text_right = getRect().getWidth() - mRightHPad;
    S32 text_width = getRect().getWidth() - mLeftHPad - mRightHPad;

    // draw overlay image
    if (mImageOverlay.notNull() && !(modern && mAeloGlyph) && !(atelier_key && title_glyph))
    {
        // get max width and height (discard level 0)
        S32 overlay_width;
        S32 overlay_height;

        getOverlayImageSize(overlay_width, overlay_height);
        if (!getCurrentLabel().empty())
        {
            const S32 slot = llmin(18, llmax(0, text_width / 3));
            if (overlay_width > slot)
            {
                overlay_height = ll_round(F32(overlay_height) * F32(slot) / F32(overlay_width));
                overlay_width = slot;
            }
        }

        S32 center_x = getLocalRect().getCenterX();
        S32 center_y = getLocalRect().getCenterY();

        //FUGLY HACK FOR "DEPRESSED" BUTTONS
        if (pressed && mDisplayPressedState && !paintedControl)
        {
            center_y--;
            center_x++;
        }

        center_y += (mImageOverlayBottomPad - mImageOverlayTopPad);
        // fade out overlay images on disabled buttons
        LLColor4 overlay_color = mImageOverlayColor.get();
        if (!enabled)
        {
            overlay_color = mImageOverlayDisabledColor.get();
        }
        else if (getToggleState())
        {
            overlay_color = mImageOverlaySelectedColor.get();
        }
        if (mAeloLayoutIcon)
        {
            overlay_color = modern ? AeloAppearance::buttonInk(appearance_role, getToggleState(), enabled) :
                LLUIColorTable::instance().getColor("AurexaText").get() % (enabled ? 1.f : .45f);
        }
        if (AurexaGlass::lightSurface() && (!getToggleState() || AurexaGlass::loginView(this)) && AurexaGlass::enabled(this))
            overlay_color = AurexaGlass::ink(overlay_color, this);
        if (enabled && getToggleState() && AurexaGlass::enabled(this) && mImageSelected &&
            AurexaGlass::buttonSurface(mImageSelected->getName()))
        {
            if (AurexaGlass::desktopStyle() || AurexaGlass::dashboard() || AurexaGlass::modern()) overlay_color=aurexa_ink.get();
            else if (AurexaGlass::lofi()) overlay_color=LLColor4(.27f,.17f,.12f,1.f);
        }
        if (shared_pack) overlay_color = AurexaGlass::ink(overlay_color, this);
        if(AeloCrafted::enabled()&&!title_glyph&&(theme_chrome||modern)&&!check&&!radio)
            overlay_color=AeloNativePremium::craftedKeyInk(enabled?1.f:.5f);
        if(AeloReference::enabled()&&!title_glyph&&(theme_chrome||modern)&&!check&&!radio)
            overlay_color=AeloNativePremium::referenceKeyInk(enabled?1.f:.5f);
        if (isoline_key) overlay_color = isolineInk();
        if (atelier_key) overlay_color = label_color;
        if (mAeloTinted) overlay_color = mImageOverlayColor.get() % (enabled ? 1.f : .45f);
        overlay_color.mV[VALPHA] *= alpha;

        const auto drawOverlay = [&](S32 x, S32 y, S32 width, S32 height, const LLColor4& tint)
        {
            if (mAeloLayoutIcon)
                AeloIconDraw::draw(static_cast<AeloIcons::Icon>(mAeloLayoutIcon),
                    LLRect(x, y + height, x + width, y), tint, AeloAppearance::tokens.increaseContrast,enabled&&!pressed);
            else mImageOverlay->draw(x, y, width, height, tint);
        };
        const bool labeled = !getCurrentLabel().empty();
        if (mImageOverlayRightDelta > 0)
        {
            const S32 overlay_x = getRect().getWidth() - overlay_width - mImageOverlayRightDelta;
            if (labeled)
                text_right = llmin(text_right, overlay_x - mImgOverlayLabelSpace);
            drawOverlay(overlay_x,
                            center_y - (overlay_height / 2),
                            overlay_width,
                            overlay_height,
                            overlay_color);
        }
        else
        {

        switch(mImageOverlayAlignment)
        {
        case LLFontGL::LEFT:
            text_left += overlay_width + mImgOverlayLabelSpace;
            text_width -= overlay_width + mImgOverlayLabelSpace;
            drawOverlay(
                mLeftHPad,
                center_y - (overlay_height / 2),
                overlay_width,
                overlay_height,
                overlay_color);
            break;
        case LLFontGL::HCENTER:
            if (labeled)
                text_left += overlay_width + mImgOverlayLabelSpace;
            drawOverlay(
                labeled ? mLeftHPad : center_x - (overlay_width / 2),
                center_y - (overlay_height / 2),
                overlay_width,
                overlay_height,
                overlay_color);
            break;
        case LLFontGL::RIGHT:
            text_right -= overlay_width + mImgOverlayLabelSpace;
            text_width -= overlay_width + mImgOverlayLabelSpace;
            drawOverlay(
                getRect().getWidth() - mRightHPad - overlay_width,
                center_y - (overlay_height / 2),
                overlay_width,
                overlay_height,
                overlay_color);
            break;
        default:
            // draw nothing
            break;
        }
        }
    }

    text_width = llmax(0, text_right - text_left);
    // Paper controls retain dark ink in both crafted themes, including Night
    // Service whose surrounding windows have dark wells and light body text.
    if(AeloCrafted::enabled()&&!title_glyph&&!check&&!radio&&
        (theme_chrome||modern)&&appearance_role!=AeloAppearance::Role::HitOnly&&appearance_role!=AeloAppearance::Role::Compass&&
        !ll::ui::SearchableControl::getHighlighted())label_color=AeloNativePremium::craftedKeyInk(enabled?1.f:.6f);
    if(AeloReference::enabled()&&!title_glyph&&!check&&!radio&&(theme_chrome||modern)&&
        appearance_role!=AeloAppearance::Role::HitOnly&&appearance_role!=AeloAppearance::Role::Compass&&
        !ll::ui::SearchableControl::getHighlighted())label_color=AeloNativePremium::referenceKeyInk(enabled?1.f:.6f);
    if (isoline_key && !ll::ui::SearchableControl::getHighlighted())
        label_color = isolineInk();
    // Draw label
    if (text_width > 0 && !getCurrentLabel().empty())
    {
        LLWString label = getCurrentLabel();
        LLWStringUtil::trim(label);

        S32 x;
        switch( mHAlign )
        {
        case LLFontGL::RIGHT:
            x = text_right;
            break;
        case LLFontGL::HCENTER:
            x = text_left + (text_width / 2);
            break;
        case LLFontGL::LEFT:
        default:
            x = text_left;
            break;
        }

        if (pressed && mDisplayPressedState && !paintedControl)
        {
            x++;
        }

        // *NOTE: mantipov: before mUseEllipses is implemented in EXT-279 U32_MAX has been passed as
        // max_chars.
        // LLFontGL::render expects S32 max_chars variable but process in a separate way -1 value.
        // Due to U32_MAX is equal to S32 -1 value I have rest this value for non-ellipses mode.
        // Not sure if it is really needed. Probably S32_MAX should be always passed as max_chars.
        S32 labelHop=0;
        if(AeloPixelBlush::active&&AeloPixelBlush::animateContent&&enabled&&!pressed&&!reduced_motion)
        {
            const S32 hopRoom=llmax(0,(getRect().getHeight()-S32(mGLFont->getLineHeight()))/2-1-std::abs(mBottomVPad));
            const auto hopSeed=mAeloLayoutIcon?static_cast<std::uint32_t>(mAeloLayoutIcon):AeloPixelBlush::contentSeed(getName());
            labelHop=AeloPixelBlush::contentHop(LLFrameTimer::getElapsedSeconds(),hopSeed,true,llmin(3,hopRoom));
        }
        if(labelHop){gGL.pushMatrix();gGL.translatef(0.f,F32(labelHop),0.f);}
        mLastDrawCharsCount = mFontBuffer.render(mGLFont, label, 0,
            (F32)x,
            (F32)(getRect().getHeight() / 2 + mBottomVPad),
            label_color % alpha,
            mHAlign, LLFontGL::VCENTER,
            LLFontGL::NORMAL,
            mDropShadowedText && !isoline_key && !atelier_key ? LLFontGL::DROP_SHADOW_SOFT : LLFontGL::NO_SHADOW,
            S32_MAX, text_width,
            NULL, mUseEllipses, mUseFontColor);
        if(labelHop)gGL.popMatrix();
    }

    if (!custom_chrome && AurexaGlass::enabled(this) && selected && imagep && imagep->getName() == "AurexaGlassSurface")
    {
        static LLUIImagePtr selected_outline = LLUI::getUIImage("AurexaSlotSelected");
        if (selected_outline) selected_outline->draw(getLocalRect(), LLUIColorTable::instance().getColor("AurexaFocus").get() % alpha);
    }
    // Transparent hit regions have no artwork to draw a focus border from.
    if (focused && transparent_focus && !atelier_key)
    {
        static LLUIImagePtr focus_outline = LLUI::getUIImage("AurexaSlotSelected");
        if (focus_outline) focus_outline->draw(getLocalRect(), LLUIColorTable::instance().getColor("AurexaFocus").get() % alpha);
    }
    paintedLift.reset();
    LLUICtrl::draw();
    if (floating) LLUI::popMatrix();
}

void LLButton::drawBorder(LLUIImage* imagep, const LLColor4& color, S32 size)
{
    if (imagep == NULL) return;
    if (mScaleImage)
    {
        imagep->drawBorder(getLocalRect(), color, size);
    }
    else
    {
        S32 y = getLocalRect().getHeight() - imagep->getHeight();
        imagep->drawBorder(0, y, color, size);
    }
}

bool LLButton::getToggleState() const
{
    return getValue().asBoolean();
}

void LLButton::setToggleState(bool b)
{
    if( b != getToggleState() )
    {
        setControlValue(b); // will fire LLControlVariable callbacks (if any)
        setValue(b);        // may or may not be redundant
        setFlashing(false); // stop flash state whenever the selected/unselected state if reset
        // Unselected label assignments
        autoResize();
        mFontBuffer.reset();
    }
}

void LLButton::setFlashing(bool b, bool force_flashing/* = false */)
{
    mForceFlashing = force_flashing;
    if (mFlashingTimer)
    {
        mFlashing = b;
        (b ? mFlashingTimer->startFlashing() : mFlashingTimer->stopFlashing());
    }
    else if (b != mFlashing)
    {
        mFlashing = b;
        mFrameTimer.reset();
    }
}

bool LLButton::toggleState()
{
    bool flipped = ! getToggleState();
    setToggleState(flipped);

    return flipped;
}

void LLButton::setLabel( const std::string& label )
{
    mUnselectedLabel = mSelectedLabel = label;
    mFontBuffer.reset();
}

void LLButton::setLabel( const LLUIString& label )
{
    mUnselectedLabel = mSelectedLabel = label;
    mFontBuffer.reset();
}

void LLButton::setLabel( const LLStringExplicit& label )
{
    setLabelUnselected(label);
    setLabelSelected(label);
}

//virtual
bool LLButton::setLabelArg( const std::string& key, const LLStringExplicit& text )
{
    mUnselectedLabel.setArg(key, text);
    mSelectedLabel.setArg(key, text);
    mFontBuffer.reset();
    return true;
}

void LLButton::setLabelUnselected( const LLStringExplicit& label )
{
    mUnselectedLabel = label;
    mFontBuffer.reset();
}

void LLButton::setLabelSelected( const LLStringExplicit& label )
{
    mSelectedLabel = label;
    mFontBuffer.reset();
}

void LLButton::setDisabledLabelColor(const LLUIColor& c)
{
    mDisabledLabelColor = c;
    mFontBuffer.reset();
}

void LLButton::setFont(const LLFontGL* font)
{
    mGLFont = (font ? font : LLFontGL::getFontSansSerif());
    mFontBuffer.reset();
}

bool LLButton::labelIsTruncated() const
{
    return getCurrentLabel().getString().size() > mLastDrawCharsCount;
}

const LLUIString& LLButton::getCurrentLabel() const
{
    return getToggleState() ? mSelectedLabel : mUnselectedLabel;
}

void LLButton::setDropShadowedText(bool b)
{
    mDropShadowedText = b;
    mFontBuffer.reset();
}

void LLButton::setImageUnselected(LLPointer<LLUIImage> image)
{
    mImageUnselected = image;
    if (mImageUnselected.isNull())
    {
        LL_WARNS() << "Setting default button image for: " << getName() << " to NULL" << LL_ENDL;
    }
}

void LLButton::autoResize()
{
    resize(getCurrentLabel());
}

void LLButton::resize(const LLUIString& label)
{
    // get label length
    S32 label_width = mGLFont->getWidth(label.getWString().c_str());
    // get current btn length
    S32 btn_width =getRect().getWidth();
    // check if it need resize
    if (mAutoResize)
    {
        S32 min_width = label_width + mLeftHPad + mRightHPad;
        if (mImageOverlay)
        {
            S32 overlay_width = mImageOverlay->getWidth();
            F32 scale_factor = (getRect().getHeight() - (mImageOverlayBottomPad + mImageOverlayTopPad)) / (F32)mImageOverlay->getHeight();
            overlay_width = ll_round((F32)overlay_width * scale_factor);

            switch(mImageOverlayAlignment)
            {
            case LLFontGL::LEFT:
            case LLFontGL::RIGHT:
                min_width += overlay_width + mImgOverlayLabelSpace;
                break;
            case LLFontGL::HCENTER:
                min_width = llmax(min_width, overlay_width + mLeftHPad + mRightHPad);
                break;
            default:
                // draw nothing
                break;
            }
        }
        if (btn_width < min_width)
        {
            reshape(min_width, getRect().getHeight());
        }
    }
}
void LLButton::setImages( const std::string &image_name, const std::string &selected_name )
{
    setImageUnselected(LLUI::getUIImage(image_name));
    setImageSelected(LLUI::getUIImage(selected_name));
}

void LLButton::setImageSelected(LLPointer<LLUIImage> image)
{
    mImageSelected = image;
}

void LLButton::setImageColor(const LLUIColor& c)
{
    mImageColor = c;
}

void LLButton::setColor(const LLUIColor& color)
{
    setImageColor(color);
}

void LLButton::setImageDisabled(LLPointer<LLUIImage> image)
{
    mImageDisabled = image;
    mDisabledImageColor = mImageColor;
    mFadeWhenDisabled = true;
}

void LLButton::setImageDisabledSelected(LLPointer<LLUIImage> image)
{
    mImageDisabledSelected = image;
    mDisabledImageColor = mImageColor;
    mFadeWhenDisabled = true;
    mFontBuffer.reset();
}

void LLButton::setImagePressed(LLPointer<LLUIImage> image)
{
    mImagePressed = image;
}

void LLButton::setImageHoverSelected(LLPointer<LLUIImage> image)
{
    mImageHoverSelected = image;
}

void LLButton::setImageHoverUnselected(LLPointer<LLUIImage> image)
{
    mImageHoverUnselected = image;
}

void LLButton::setImageFlash(LLPointer<LLUIImage> image)
{
    mImageFlash = image;
}

void LLButton::setImageOverlay(const std::string& image_name, LLFontGL::HAlign alignment, const LLColor4& color)
{
    if (image_name.empty())
    {
        mImageOverlay = NULL;
    }
    else
    {
        mImageOverlay = LLUI::getUIImage(image_name);
        mImageOverlayAlignment = alignment;
        mImageOverlayColor = color;
    }
}

void LLButton::setImageOverlay(const LLUUID& image_id, LLFontGL::HAlign alignment, const LLColor4& color)
{
    if (image_id.isNull())
    {
        mImageOverlay = NULL;
    }
    else
    {
        mImageOverlay = LLUI::getUIImageByID(image_id);
        mImageOverlayAlignment = alignment;
        mImageOverlayColor = color;
    }
}

void LLButton::onMouseCaptureLost()
{
    if (mCommitOnCaptureLost
        && mMouseDownTimer.getStarted())
    {
        if (mMouseUpSignal) (*mMouseUpSignal)(this, LLSD());

        if (mIsToggle)
        {
            toggleState();
        }

        recordPremiumClick(this);
        AeloNativePremium::Meridian::strike(this);
        LLUICtrl::onCommit();
    }
    resetMouseDownTimer();
}

//-------------------------------------------------------------------------
// Utilities
//-------------------------------------------------------------------------
S32 round_up(S32 grid, S32 value)
{
    S32 mod = value % grid;

    if (mod > 0)
    {
        // not even multiple
        return value + (grid - mod);
    }
    else
    {
        return value;
    }
}

void LLButton::addImageAttributeToXML(LLXMLNodePtr node,
                                      const std::string& image_name,
                                      const LLUUID& image_id,
                                      const std::string& xml_tag_name) const
{
    if( !image_name.empty() )
    {
        node->createChild(xml_tag_name.c_str(), true)->setStringValue(image_name);
    }
    else if( image_id != LLUUID::null )
    {
        node->createChild((xml_tag_name + "_id").c_str(), true)->setUUIDValue(image_id);
    }
}


// static
void LLButton::toggleFloaterAndSetToggleState(LLUICtrl* ctrl, const LLSD& sdname)
{
    bool floater_vis = LLFloaterReg::toggleInstance(sdname.asString());
    LLButton* button = dynamic_cast<LLButton*>(ctrl);
    if (button)
        button->setToggleState(floater_vis);
}

// static
// Gets called once
void LLButton::setFloaterToggle(LLUICtrl* ctrl, const LLSD& sdname)
{
    LLButton* button = dynamic_cast<LLButton*>(ctrl);
    if (!button)
        return;
    // Get the visibility control name for the floater
    std::string vis_control_name = LLFloaterReg::declareVisibilityControl(sdname.asString());
    // Set the button control value (toggle state) to the floater visibility control (Sets the value as well)
    button->setControlVariable(LLFloater::getControlGroup()->getControl(vis_control_name));
    // Set the clicked callback to toggle the floater
    button->setClickedCallback([=](LLUICtrl* ctrl, const LLSD& param) -> void { LLFloaterReg::toggleInstance(sdname.asString(), LLSD()); });
}

// static
void LLButton::setDockableFloaterToggle(LLUICtrl* ctrl, const LLSD& sdname)
{
    LLButton* button = dynamic_cast<LLButton*>(ctrl);
    if (!button)
        return;
    // Get the visibility control name for the floater
    std::string vis_control_name = LLFloaterReg::declareVisibilityControl(sdname.asString());
    // Set the button control value (toggle state) to the floater visibility control (Sets the value as well)
    button->setControlVariable(LLFloater::getControlGroup()->getControl(vis_control_name));
    // Set the clicked callback to toggle the floater
    button->setClickedCallback(boost::bind(&LLDockableFloater::toggleInstance, sdname));
}

// static
void LLButton::showHelp(LLUICtrl* ctrl, const LLSD& sdname)
{
    // search back through the button's parents for a panel
    // with a help_topic string defined
    std::string help_topic;
    if (LLUI::getInstance()->mHelpImpl &&
        ctrl->findHelpTopic(help_topic))
    {
        LLUI::getInstance()->mHelpImpl->showTopic(help_topic);
        return; // success
    }

    // display an error if we can't find a help_topic string.
    // fix this by adding a help_topic attribute to the xui file
    LLNotificationsUtil::add("UnableToFindHelpTopic");
}

void LLButton::resetMouseDownTimer()
{
    mMouseDownTimer.stop();
    mMouseDownTimer.reset();
}

bool LLButton::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    // just treat a double click as a second click
    return handleMouseDown(x, y, mask);
}
