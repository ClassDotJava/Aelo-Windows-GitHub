/**
 * @file llfloater.cpp
 * @brief LLFloater base class
 *
 * $LicenseInfo:firstyear=2002&license=viewerlgpl$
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

// Floating "windows" within the GL display, like the inventory floater,
// mini-map floater, etc.

#include "linden_common.h"
#include "llaurexaglass.h"
#include "llviewereventrecorder.h"
#include "llfloater.h"
#include <cstring>
#include <cctype>
#include <algorithm>
#include <map>
#include "llaelomotionrender.h"
#include "llaelofrequencyreveal.h"
#include "llaelomonoreveal.h"
#include "llaelopocketdrag.h"

#include "llfocusmgr.h"
#include "llframetimer.h"
#include "lleventtimer.h"

#include "lluictrlfactory.h"
#include "llbutton.h"
#include "llcheckboxctrl.h"
#include "llcriticaldamp.h" // LLSmoothInterpolation
#include "lldir.h"
#include "lldraghandle.h"
#include "llfloaterreg.h"
#include "llaelofloaterredirect.h"
#include "llfocusmgr.h"
#include "llresizebar.h"
#include "llresizehandle.h"
#include "llkeyboard.h"
#include "lllineeditor.h"
#include "llmenugl.h"   // MENU_BAR_HEIGHT
#include "llmodaldialog.h"
#include "lltextbox.h"
#include "llresmgr.h"
#include "llui.h"
#include "llwindow.h"
#include "llstl.h"
#include "llcontrol.h"
#include "lltabcontainer.h"
#include "v2math.h"
#include "lltrans.h"
#include "llhelp.h"
#include "llmultifloater.h"
#include "llsdutil.h"
#include "lluiusage.h"
#include "llaeloframepolicy.h"
#include "llaelospacing.h"
#if LL_WINDOWS
#include "llwin32headers.h"
#endif


// use this to control "jumping" behavior when Ctrl-Tabbing
const S32 TABBED_FLOATER_OFFSET = 0;
constexpr S32 ISOLINE_TITLE_LAYOUT = 1 << 10;
constexpr S32 MERIDIAN_TITLE_LAYOUT = 1 << 11;
constexpr S32 DESKTOP_TITLE_LAYOUT = 1 << 12;
constexpr S32 DESKTOP_LIGHTS = 1 << 13;
constexpr S32 DESKTOP_ZOOM_AVAILABLE = 1 << 14;
constexpr S32 DESKTOP_ZOOMED = 1 << 15;

const F32 LLFloater::CONTEXT_CONE_IN_ALPHA = 0.0f;
const F32 LLFloater::CONTEXT_CONE_OUT_ALPHA = 1.f;
const F32 LLFloater::CONTEXT_CONE_FADE_TIME = 0.08f;

namespace LLInitParam
{
    void TypeValues<LLFloaterEnums::EOpenPositioning>::declareValues()
    {
        declare("relative",   LLFloaterEnums::POSITIONING_RELATIVE);
        declare("cascading",  LLFloaterEnums::POSITIONING_CASCADING);
        declare("centered",   LLFloaterEnums::POSITIONING_CENTERED);
        declare("specified",  LLFloaterEnums::POSITIONING_SPECIFIED);
    }
}

std::string LLFloater::sButtonNames[BUTTON_COUNT] =
{
    "llfloater_close_btn",      //BUTTON_CLOSE
    "llfloater_restore_btn",    //BUTTON_RESTORE
    "llfloater_minimize_btn",   //BUTTON_MINIMIZE
    "llfloater_zoom_btn",       //BUTTON_ZOOM
    "llfloater_tear_off_btn",   //BUTTON_TEAR_OFF
    "llfloater_dock_btn",       //BUTTON_DOCK
    "llfloater_help_btn"        //BUTTON_HELP
};

std::string LLFloater::sButtonToolTips[BUTTON_COUNT];

std::string LLFloater::sButtonToolTipsIndex[BUTTON_COUNT]=
{
#ifdef LL_DARWIN
    "BUTTON_CLOSE_DARWIN",  //"Close (Cmd-W)",  //BUTTON_CLOSE
#else
    "BUTTON_CLOSE_WIN",     //"Close (Ctrl-W)", //BUTTON_CLOSE
#endif
    "BUTTON_RESTORE",       //"Restore",    //BUTTON_RESTORE
    "BUTTON_MINIMIZE",      //"Minimize",   //BUTTON_MINIMIZE
    "",                     //BUTTON_ZOOM has a state-dependent tooltip
    "BUTTON_TEAR_OFF",      //"Tear Off",   //BUTTON_TEAR_OFF
    "BUTTON_DOCK",
    "BUTTON_HELP"
};

LLFloater::click_callback LLFloater::sButtonCallbacks[BUTTON_COUNT] =
{
    LLFloater::onClickClose,    //BUTTON_CLOSE
    LLFloater::onClickMinimize, //BUTTON_RESTORE
    LLFloater::onClickMinimize, //BUTTON_MINIMIZE
    LLFloater::onClickZoom,     //BUTTON_ZOOM
    LLFloater::onClickTearOff,  //BUTTON_TEAR_OFF
    LLFloater::onClickDock,     //BUTTON_DOCK
    LLFloater::onClickHelp      //BUTTON_HELP
};

LLMultiFloater* LLFloater::sHostp = NULL;
bool            LLFloater::sQuitting = false; // Flag to prevent storing visibility controls while quitting

LLFloaterView* gFloaterView = NULL;

/*==========================================================================*|
// DEV-38598: The fundamental problem with this operation is that it can only
// support a subset of LLSD values. While it's plausible to compare two arrays
// lexicographically, what strict ordering can you impose on maps?
// (LLFloaterTOS's current key is an LLSD map.)

// Of course something like this is necessary if you want to build a std::set
// or std::map with LLSD keys. Fortunately we're getting by with other
// container types for now.

//static
bool LLFloater::KeyCompare::compare(const LLSD& a, const LLSD& b)
{
    if (a.type() != b.type())
    {
        //LL_ERRS() << "Mismatched LLSD types: (" << a << ") mismatches (" << b << ")" << LL_ENDL;
        return false;
    }
    else if (a.isUndefined())
        return false;
    else if (a.isInteger())
        return a.asInteger() < b.asInteger();
    else if (a.isReal())
        return a.asReal() < b.asReal();
    else if (a.isString())
        return a.asString() < b.asString();
    else if (a.isUUID())
        return a.asUUID() < b.asUUID();
    else if (a.isDate())
        return a.asDate() < b.asDate();
    else if (a.isURI())
        return a.asString() < b.asString(); // compare URIs as strings
    else if (a.isBoolean())
        return a.asBoolean() < b.asBoolean();
    else
        return false; // no valid operation for Binary
}
|*==========================================================================*/

bool LLFloater::KeyCompare::equate(const LLSD& a, const LLSD& b)
{
    return llsd_equals(a, b);
}

//************************************

LLFloater::Params::Params()
:   title("title"),
    short_title("short_title"),
    single_instance("single_instance", false),
    reuse_instance("reuse_instance", false),
    can_resize("can_resize", false),
    can_minimize("can_minimize", true),
    can_close("can_close", true),
    can_drag_on_left("can_drag_on_left", false),
    can_tear_off("can_tear_off", true),
    save_dock_state("save_dock_state", false),
    save_rect("save_rect", false),
    save_visibility("save_visibility", false),
    can_dock("can_dock", false),
    show_title("show_title", true),
    auto_close("auto_close", false),
    positioning("positioning", LLFloaterEnums::POSITIONING_RELATIVE),
    header_font("header_font", LLFontGL::getFontSansSerif()),
    header_height("header_height", 0),
    legacy_header_height("legacy_header_height", 0),
    header_vpad("header_vpad", 7),
    close_image("close_image"),
    restore_image("restore_image"),
    minimize_image("minimize_image"),
    tear_off_image("tear_off_image"),
    dock_image("dock_image"),
    help_image("help_image"),
    close_pressed_image("close_pressed_image"),
    restore_pressed_image("restore_pressed_image"),
    minimize_pressed_image("minimize_pressed_image"),
    tear_off_pressed_image("tear_off_pressed_image"),
    dock_pressed_image("dock_pressed_image"),
    help_pressed_image("help_pressed_image"),
    open_callback("open_callback"),
    close_callback("close_callback"),
    follows("follows"),
    rel_x("rel_x", 0),
    rel_y("rel_y", 0)
{
    changeDefault(visible, false);
}


//static
const LLFloater::Params& LLFloater::getDefaultParams()
{
    return LLUICtrlFactory::getDefaultParams<LLFloater>();
}

//static
void LLFloater::initClass()
{
    // translate tooltips for floater buttons
    for (S32 i = 0; i < BUTTON_COUNT; i++)
    {
        if (i != BUTTON_ZOOM) sButtonToolTips[i] = LLTrans::getString( sButtonToolTipsIndex[i] );
    }

    LLControlVariable* ctrl = LLUI::getInstance()->mSettingGroups["config"]->getControl("ActiveFloaterTransparency").get();
    if (ctrl)
    {
        ctrl->getSignal()->connect(boost::bind(&LLFloater::updateActiveFloaterTransparency));
        updateActiveFloaterTransparency();
    }

    ctrl = LLUI::getInstance()->mSettingGroups["config"]->getControl("InactiveFloaterTransparency").get();
    if (ctrl)
    {
        ctrl->getSignal()->connect(boost::bind(&LLFloater::updateInactiveFloaterTransparency));
        updateInactiveFloaterTransparency();
    }

}

// defaults for floater param block pulled from widgets/floater.xml
static LLWidgetNameRegistry::StaticRegistrar sRegisterFloaterParams(typeid(LLFloater::Params), "floater");

LLFloater::LLFloater(const LLSD& key, const LLFloater::Params& p)
:   LLPanel(),  // intentionally do not pass params here, see initFromParams
    mDragHandle(NULL),
    mTitle(p.title),
    mShortTitle(p.short_title),
    mSingleInstance(p.single_instance),
    mReuseInstance(p.reuse_instance.isProvided() ? p.reuse_instance : p.single_instance), // reuse single-instance floaters by default
    mIsReuseInitialized(p.reuse_instance.isProvided()),
    mKey(key),
    mCanTearOff(p.can_tear_off),
    mCanMinimize(p.can_minimize),
    mCanClose(p.can_close),
    mDragOnLeft(p.can_drag_on_left),
    mResizable(p.can_resize),
    mAutoClose(p.auto_close),
    mPositioning(p.positioning),
    mMinWidth(p.min_width),
    mMinHeight(p.min_height),
    mHeaderHeight(p.header_height),
    mLegacyHeaderHeight(p.legacy_header_height),
    mDefaultRectForGroup(true),
    mMinimized(false),
    mForeground(false),
    mFirstLook(true),
    mButtonScale(1.0f),
    mAutoFocus(true), // automatically take focus when opened
    mCanDock(false),
    mDocked(false),
    mTornOff(false),
    mHasBeenDraggedWhileMinimized(false),
    mPreviousMinimizedBottom(0),
    mPreviousMinimizedLeft(0),
    mDefaultRelativeX(p.rel_x),
    mDefaultRelativeY(p.rel_y),
    mMinimizeSignal(NULL)
//  mNotificationContext(NULL)
{
    mPosition.setFloater(*this);
//  mNotificationContext = new LLFloaterNotificationContext(getHandle());

    // Clicks stop here.
    setMouseOpaque(true);

    // Floaters always draw their background, unlike every other panel.
    setBackgroundVisible(true);

    // Floaters start not minimized.  When minimized, they save their
    // prior rectangle to be used on restore.
    mExpandedRect.set(0,0,0,0);

    memset(mButtonsEnabled, 0, BUTTON_COUNT * sizeof(bool));
    memset(mButtons, 0, BUTTON_COUNT * sizeof(LLButton*));

    addDragHandle(p);
    addResizeCtrls();

    initFromParams(p);

    initFloater(p);
}

// Note: Floaters constructed from XML call init() twice!
void LLFloater::initFloater(const Params& p)
{
    // Close button.
    if (mCanClose)
    {
        mButtonsEnabled[BUTTON_CLOSE] = true;
    }

    // Help button: '?'
    //SL-14050 Disable all Help question marks
    mButtonsEnabled[BUTTON_HELP] = false;

    // Minimize button only for top draggers
    if ( !mDragOnLeft && mCanMinimize )
    {
        mButtonsEnabled[BUTTON_MINIMIZE] = true;
    }

    if(mCanDock)
    {
        mButtonsEnabled[BUTTON_DOCK] = true;
    }

    buildButtons(p);

    // Floaters are created in the invisible state
    setVisible(false);

    if (!getParent())
    {
        gFloaterView->addChild(this);
    }
}

void LLFloater::addDragHandle(const LLFloater::Params& floater_params)
{
    if (!mDragHandle)
    {
        if (mDragOnLeft)
        {
            LLDragHandleLeft::Params p;
            p.name("drag");
            p.follows.flags(FOLLOWS_ALL);
            p.label(mTitle);
            p.font(floater_params.header_font);
            p.label_vpad(floater_params.header_vpad);
            mDragHandle = LLUICtrlFactory::create<LLDragHandleLeft>(p);
        }
        else // drag on top
        {
            LLDragHandleTop::Params p;
            p.name("Drag Handle");
            p.follows.flags(FOLLOWS_ALL);
            p.label(mTitle);
            p.font(floater_params.header_font);
            p.label_vpad(floater_params.header_vpad);
            mDragHandle = LLUICtrlFactory::create<LLDragHandleTop>(p);
        }
        addChild(mDragHandle);
    }
    layoutDragHandle();
    applyTitle();
}

void LLFloater::layoutDragHandle()
{
    static LLUICachedControl<S32> floater_close_box_size ("UIFloaterCloseBoxSize", 0);
    S32 close_box_size = mCanClose ? floater_close_box_size : 0;

    LLRect rect;
    if (mDragOnLeft)
    {
        rect.setLeftTopAndSize(0, 0, DRAG_HANDLE_WIDTH, getRect().getHeight() - LLPANEL_BORDER_WIDTH - close_box_size);
    }
    else // drag on top
    {
        rect = getLocalRect();
    }
    mDragHandle->setShape(rect);
    updateTitleButtons();
}

// static
void LLFloater::updateActiveFloaterTransparency()
{
    static LLCachedControl<F32> active_transparency(*LLUI::getInstance()->mSettingGroups["config"], "ActiveFloaterTransparency", 1.f);
    sActiveControlTransparency = active_transparency;
}

// static
void LLFloater::updateInactiveFloaterTransparency()
{
    static LLCachedControl<F32> inactive_transparency(*LLUI::getInstance()->mSettingGroups["config"], "InactiveFloaterTransparency", 0.95f);
    sInactiveControlTransparency = inactive_transparency;
}

// Reuse the native corner and its mouse capture. Only fixed layouts take the
// scale path. The other corners and edges keep their layout resize at 100%.
class AeloScaleHandle final : public LLResizeHandle
{
public:
    explicit AeloScaleHandle(const Params& p) : LLResizeHandle(p) {}

    bool handleMouseDown(S32 x, S32 y, MASK mask) override
    {
        auto* window = static_cast<LLFloater*>(getParent());
        if (!window->mAeloScaleGrip) return LLResizeHandle::handleMouseDown(x, y, mask);
        window->finishOriginOpening();
        LLUI::getInstance()->getMousePositionScreen(&mStartX, &mStartY);
        mStartPercent = window->mAeloScalePercent;
        gFocusMgr.setMouseCapture(this);
        return true;
    }

    bool handleHover(S32 x, S32 y, MASK mask) override
    {
        auto* window = static_cast<LLFloater*>(getParent());
        if (!window->mAeloScaleGrip) return LLResizeHandle::handleHover(x, y, mask);
        if (hasMouseCapture())
        {
            // Project the screen displacement onto the original diagonal.
            // The handle's local coordinates change on every frame of a drag.
            S32 sx, sy;
            LLUI::getInstance()->getMousePositionScreen(&sx, &sy);
            const F32 w = F32(window->getRect().getWidth()), h = F32(window->getRect().getHeight());
            const F32 delta = (F32(sx - mStartX) * w + F32(mStartY - sy) * h) / llmax(1.f, w*w + h*h);
            window->scaleFixedWindow(mStartPercent + ll_round(delta * 100.f), false);
        }
        getWindow()->setCursor(UI_CURSOR_SIZENWSE);
        return true;
    }

    void onMouseCaptureLost() override
    {
        auto* window = static_cast<LLFloater*>(getParent());
        if (window && mStartPercent && window->mAeloScaleGrip)
            window->scaleFixedWindow(window->mAeloScalePercent, true);
        mStartPercent = 0;
    }

    bool handleDoubleClick(S32 x, S32 y, MASK mask) override
    {
        auto* window = static_cast<LLFloater*>(getParent());
        if (!window->mAeloScaleGrip) return LLResizeHandle::handleDoubleClick(x, y, mask);
        window->scaleFixedWindow(100, true);
        return true;
    }

private:
    S32 mStartX = 0, mStartY = 0, mStartPercent = 0;
};

void LLFloater::addResizeCtrls()
{
    // Resize bars (sides)
    LLResizeBar::Params p;
    p.name("resizebar_left");
    p.resizing_view(this);
    p.min_size(mMinWidth);
    p.side(LLResizeBar::LEFT);
    mResizeBar[LLResizeBar::LEFT] = LLUICtrlFactory::create<LLResizeBar>(p);
    addChild( mResizeBar[LLResizeBar::LEFT] );

    p.name("resizebar_top");
    p.min_size(mMinHeight);
    p.side(LLResizeBar::TOP);

    mResizeBar[LLResizeBar::TOP] = LLUICtrlFactory::create<LLResizeBar>(p);
    addChild( mResizeBar[LLResizeBar::TOP] );

    p.name("resizebar_right");
    p.min_size(mMinWidth);
    p.side(LLResizeBar::RIGHT);
    mResizeBar[LLResizeBar::RIGHT] = LLUICtrlFactory::create<LLResizeBar>(p);
    addChild( mResizeBar[LLResizeBar::RIGHT] );

    p.name("resizebar_bottom");
    p.min_size(mMinHeight);
    p.side(LLResizeBar::BOTTOM);
    mResizeBar[LLResizeBar::BOTTOM] = LLUICtrlFactory::create<LLResizeBar>(p);
    addChild( mResizeBar[LLResizeBar::BOTTOM] );

    // Resize handles (corners)
    LLResizeHandle::Params handle_p;
    // handles must not be mouse-opaque, otherwise they block hover events
    // to other buttons like the close box. JC
    handle_p.mouse_opaque(false);
    handle_p.min_width(mMinWidth);
    handle_p.min_height(mMinHeight);
    handle_p.corner(LLResizeHandle::RIGHT_BOTTOM);
    mResizeHandle[0] = LLUICtrlFactory::create<AeloScaleHandle>(handle_p);
    addChild(mResizeHandle[0]);

    handle_p.corner(LLResizeHandle::RIGHT_TOP);
    mResizeHandle[1] = LLUICtrlFactory::create<LLResizeHandle>(handle_p);
    addChild(mResizeHandle[1]);

    handle_p.corner(LLResizeHandle::LEFT_BOTTOM);
    mResizeHandle[2] = LLUICtrlFactory::create<LLResizeHandle>(handle_p);
    addChild(mResizeHandle[2]);

    handle_p.corner(LLResizeHandle::LEFT_TOP);
    mResizeHandle[3] = LLUICtrlFactory::create<LLResizeHandle>(handle_p);
    addChild(mResizeHandle[3]);

    layoutResizeCtrls();
}

void LLFloater::layoutResizeCtrls()
{
    LLRect rect;

    // Resize bars (sides)
    const S32 RESIZE_BAR_THICKNESS = 3;
    rect = LLRect( 0, getRect().getHeight(), RESIZE_BAR_THICKNESS, 0);
    mResizeBar[LLResizeBar::LEFT]->setRect(rect);

    rect = LLRect( 0, getRect().getHeight(), getRect().getWidth(), getRect().getHeight() - RESIZE_BAR_THICKNESS);
    mResizeBar[LLResizeBar::TOP]->setRect(rect);

    rect = LLRect(getRect().getWidth() - RESIZE_BAR_THICKNESS, getRect().getHeight(), getRect().getWidth(), 0);
    mResizeBar[LLResizeBar::RIGHT]->setRect(rect);

    rect = LLRect(0, RESIZE_BAR_THICKNESS, getRect().getWidth(), 0);
    mResizeBar[LLResizeBar::BOTTOM]->setRect(rect);

    // Resize handles (corners)
    rect = LLRect( getRect().getWidth() - RESIZE_HANDLE_WIDTH, RESIZE_HANDLE_HEIGHT, getRect().getWidth(), 0);
    mResizeHandle[0]->setRect(rect);

    rect = LLRect( getRect().getWidth() - RESIZE_HANDLE_WIDTH, getRect().getHeight(), getRect().getWidth(), getRect().getHeight() - RESIZE_HANDLE_HEIGHT);
    mResizeHandle[1]->setRect(rect);

    rect = LLRect( 0, RESIZE_HANDLE_HEIGHT, RESIZE_HANDLE_WIDTH, 0 );
    mResizeHandle[2]->setRect(rect);

    rect = LLRect( 0, getRect().getHeight(), RESIZE_HANDLE_WIDTH, getRect().getHeight() - RESIZE_HANDLE_HEIGHT );
    mResizeHandle[3]->setRect(rect);
}

void LLFloater::enableResizeCtrls(bool enable, bool width, bool height)
{
    if (mAeloScaleGrip && mAeloScalePercent != 100) enable = false;
    mResizeBar[LLResizeBar::LEFT]->setVisible(enable && width);
    mResizeBar[LLResizeBar::LEFT]->setEnabled(enable && width);

    mResizeBar[LLResizeBar::TOP]->setVisible(enable && height);
    mResizeBar[LLResizeBar::TOP]->setEnabled(enable && height);

    mResizeBar[LLResizeBar::RIGHT]->setVisible(enable && width);
    mResizeBar[LLResizeBar::RIGHT]->setEnabled(enable && width);

    mResizeBar[LLResizeBar::BOTTOM]->setVisible(enable && height);
    mResizeBar[LLResizeBar::BOTTOM]->setEnabled(enable && height);

    for (S32 i = 0; i < 4; ++i)
    {
        const bool active = (enable && width && height) || (i == 0 && mAeloScaleGrip);
        mResizeHandle[i]->setVisible(active);
        mResizeHandle[i]->setEnabled(active);
    }
}

void LLFloater::destroy()
{
    // LLFloaterReg should be synchronized with "dead" floater to avoid returning dead instance before
    // it was deleted via LLMortician::updateClass(). See EXT-8458.
    LLFloaterReg::removeInstance(mInstanceName, mKey);
    die();
}

// virtual
LLFloater::~LLFloater()
{
    delete mAurexaViewMenu.get();
    if (!isDead())
    {
        // If it's dead, instance is supposed to be already removed, and
        // in case of single instance we can remove new one by accident
        LLFloaterReg::removeInstance(mInstanceName, mKey);
    }

    if( gFocusMgr.childHasKeyboardFocus(this))
    {
        // Just in case we might still have focus here, release it.
        releaseFocus();
    }

    // This is important so that floaters with persistent rects (i.e., those
    // created with rect control rather than an LLRect) are restored in their
    // correct, non-minimized positions.
    setMinimized( false );

    delete mDragHandle;
    for (S32 i = 0; i < 4; i++)
    {
        delete mResizeBar[i];
        delete mResizeHandle[i];
    }

    setVisible(false); // We're not visible if we're destroyed
    storeVisibilityControl();
    storeDockStateControl();
    delete mMinimizeSignal;
}

void LLFloater::storeRectControl()
{
    // Zoom is temporary. Save only the normal window bounds.
    if (mRestoringAurexaView || desktopZoomed()) return;
    if (!mAurexaViewKey.empty() && supportsAurexaView())
    {
        if (isMinimized()) return;
        auto* group = getControlGroup();
        LLSD views = group->getLLSD("AurexaWindowViews");
        auto& view = views[mAurexaViewKey];
        view["rect"] = getRect().getValue();
        view["scale"] = mAurexaViewPercent;
        view["effective"] = mAurexaEffectiveScale;
        group->setLLSD("AurexaWindowViews", views);
        return;
    }
    if (!mRectControl.empty())
    {
        getControlGroup()->setRect( mRectControl, getRect() );
    }
    if (!mPosXControl.empty() && mPositioning == LLFloaterEnums::POSITIONING_RELATIVE)
    {
        getControlGroup()->setF32( mPosXControl, mPosition.mX );
    }
    if (!mPosYControl.empty() && mPositioning == LLFloaterEnums::POSITIONING_RELATIVE)
    {
        getControlGroup()->setF32( mPosYControl, mPosition.mY );
    }
}

void LLFloater::storeVisibilityControl()
{
    // Todo: this is a bit pricey, gets called each frame
    // on LLAppViewer::idle(), optimize!
    if( !sQuitting && mVisibilityControl.size() > 1 )
    {
        getControlGroup()->setBOOL( mVisibilityControl, getVisible() );
    }
}

void LLFloater::storeDockStateControl()
{
    if( !sQuitting && mDocStateControl.size() > 1 )
    {
        getControlGroup()->setBOOL( mDocStateControl, isDocked() );
    }
}

// static
std::string LLFloater::getControlName(const std::string& name, const LLSD& key)
{
    std::string ctrl_name = name;

    // Add the key to the control name if appropriate.
    if (key.isString() && !key.asString().empty())
    {
        ctrl_name += "_" + key.asString();
    }

    return ctrl_name;
}

// static
LLControlGroup* LLFloater::getControlGroup()
{
    // Floater size, position, visibility, etc are saved in per-account settings.
    return LLUI::getInstance()->mSettingGroups["account"];
}

void LLFloater::setVisible( bool visible )
{
    if (visible) mAeloWorkspaceHidden = false;
    if (visible && !getVisible() && !mAeloArrival.active && gFloaterView && !getHost() &&
        !AeloOriginMotion::currentWidget.rect.isEmpty())
    {
        mAeloOrigin = AeloOriginMotion::resolve(AeloAppearance::windowOrigin, mInstanceName,
            gFloaterView->calcScreenRect());
        aeloArrive(AeloWindowMotion::Kind::Arrive);
    }
    if (!visible)
    {
        mAeloArrival = {};
        mAeloOrigin = {};
        mAeloMinimizeTarget = {};
        if (isMinimized()) AeloOriginMotion::setMinimized(*this, mInstanceName, false);
    }
    LLPanel::setVisible(visible); // calls onVisibilityChange()
    if( visible && mFirstLook )
    {
        mFirstLook = false;
    }

    if( !visible )
    {
        LLUI::getInstance()->removePopup(this);

        if( gFocusMgr.childHasMouseCapture( this ) )
        {
            gFocusMgr.setMouseCapture(NULL);
        }
    }

    for(handle_set_iter_t dependent_it = mDependents.begin();
        dependent_it != mDependents.end(); )
    {
        LLFloater* floaterp = dependent_it->get();

        if (floaterp)
        {
            floaterp->setVisible(visible);
        }
        ++dependent_it;
    }

    storeVisibilityControl();
}


void LLFloater::setIsSingleInstance(bool is_single_instance)
{
    mSingleInstance = is_single_instance;
    if (!mIsReuseInitialized)
    {
        mReuseInstance = is_single_instance; // reuse single-instance floaters by default
    }
}


// virtual
void LLFloater::onVisibilityChange ( bool new_visibility )
{
    if (new_visibility)
    {
        if (getHost())
            getHost()->setFloaterFlashing(this, false);
    }
    LLPanel::onVisibilityChange ( new_visibility );
}

void LLFloater::openFloater(const LLSD& key)
{
    // A replaced window never comes up, however it is asked for: its
    // replacement does. It may still exist hidden for code that reads from it.
    if (!mInstanceName.empty() && AeloFloaterRedirect::find(mInstanceName))
    {
        LLFloaterReg::showInstance(mInstanceName, key);
        return;
    }
    LLHandle<LLFloater> owner;
    if (AeloAppearance::enabled() && gFloaterView && dynamic_cast<LLModalDialog*>(this))
    {
        if (auto* focus = dynamic_cast<LLView*>(gFocusMgr.getKeyboardFocus()))
            if (auto* window = gFloaterView->getParentFloater(focus);
                window && window != this && !window->isMinimized() && !dynamic_cast<LLModalDialog*>(window))
                owner = window->getHandle();
    }
    LL_INFOS() << "Opening floater " << getName() << " full path: " << getPathname() << LL_ENDL;

    LLViewerEventRecorder::instance().logVisibilityChange( getPathname(), getName(), true,"floater"); // Last param is event subtype or empty string

    mKey = key; // in case we need to open ourselves again

    if (getSoundFlags() != SILENT
    // don't play open sound for hosted (tabbed) windows
        && !getHost()
        && !getFloaterHost()
        && (!getVisible() || isMinimized()))
    {
        make_ui_sound("UISndWindowOpen");
    }

    //RN: for now, we don't allow rehosting from one multifloater to another
    // just need to fix the bugs
    if (getFloaterHost() != NULL && getHost() == NULL)
    {
        // needs a host
        // only select tabs if window they are hosted in is visible
        getFloaterHost()->addFloater(this, getFloaterHost()->getVisible());
    }

    if (getHost() != NULL)
    {
        getHost()->setMinimized(false);
        getHost()->setVisibleAndFrontmost(mAutoFocus && !getIsChrome());
        getHost()->showFloater(this);
    }
    else
    {
        LLFloater* floater_to_stack = LLFloaterReg::getLastFloaterInGroup(mInstanceName);
        if (!floater_to_stack)
        {
            floater_to_stack = LLFloaterReg::getLastFloaterCascading();
        }
        applyControlsAndPosition(floater_to_stack);
        setMinimized(false);
        setVisibleAndFrontmost(mAutoFocus && !getIsChrome());
    }

    mOpenSignal(this, key);
    onOpen(key);
    if (const auto* window = owner.get(); window && getParent() == window->getParent())
    {
        const auto& parent = window->getRect();
        setOrigin(parent.getCenterX() - getRect().getWidth() / 2, parent.mTop - 26 - getRect().getHeight());
        gFloaterView->adjustToFitScreen(this, false);
        // A sheet slides down out of the window it belongs to.
        LLRect edge;
        getParent()->localRectToScreen(LLRect(parent.mLeft, parent.mTop, parent.mRight, parent.mTop - 2), &edge);
        mAeloOrigin = {edge, {}};
        aeloArrive(AeloWindowMotion::Kind::Arrive);
    }
    enableAurexaResize();
    refreshScaleGrip(false);

    dirtyRect();
}

void LLFloater::closeFloater(bool app_quitting)
{
    LL_INFOS() << "Closing floater " << getName() << LL_ENDL;
    LLViewerEventRecorder::instance().logVisibilityChange( getPathname(), getName(), false,"floater"); // Last param is event subtype or empty string
    if (app_quitting)
    {
        LLFloater::sQuitting = true;
    }

    // Always unminimize before trying to close.
    // Most of the time the user will never see this state.
    const bool wasMinimized = isMinimized();
    setMinimized(false);

    if (canClose())
    {
        // Pictured before anything below empties the window.
        const bool leaving = !wasMinimized && !app_quitting && !sQuitting && !getHost() &&
            aeloLeave(AeloWindowMotion::Kind::Arrive, AeloOriginMotion::launcher(mInstanceName));
        restoreDesktopZoom();
        if (getHost())
        {
            ((LLMultiFloater*)getHost())->removeFloater(this);
            gFloaterView->addChild(this);
        }

        if (getSoundFlags() != SILENT
            && getVisible()
            && !getHost()
            && !app_quitting)
        {
            make_ui_sound("UISndWindowClose");
        }

        gFocusMgr.clearLastFocusForGroup(this);

            if (hasFocus())
            {
                // Do this early, so UI controls will commit before the
                // window is taken down.
                releaseFocus();

                // give focus to dependee floater if it exists, and we had focus first
                if (isDependent())
                {
                    LLFloater* dependee = mDependeeHandle.get();
                    if (dependee && !dependee->isDead())
                    {
                        dependee->setFocus(true);
                    }
                }
            }


        //If floater is a dependent, remove it from parent (dependee)
        LLFloater* dependee = mDependeeHandle.get();
        if (dependee)
        {
            dependee->removeDependentFloater(this);
        }

        // now close dependent floater
        while(mDependents.size() > 0)
        {
            handle_set_iter_t dependent_it = mDependents.begin();
            LLFloater* floaterp = dependent_it->get();
            // normally removeDependentFloater will do this, but in
            // case floaterp is somehow invalid or orphaned, erase now
            mDependents.erase(dependent_it);
            if (floaterp)
            {
                floaterp->mDependeeHandle = LLHandle<LLFloater>();
                floaterp->closeFloater(app_quitting);
            }
        }

        cleanupHandles();

        dirtyRect();

        // Close callbacks
        onClose(app_quitting);
        mCloseSignal(this, LLSD(app_quitting));

        // Hide or Destroy
        if (mSingleInstance)
        {
            // Hide the instance
            if (getHost())
            {
                getHost()->setVisible(false);
            }
            else
            {
                setVisible(false);
                if (!mReuseInstance)
                {
                    destroy();
                }
            }
        }
        else
        {
            setVisible(false); // hide before destroying (so onVisibilityChange() gets called)
            if (!mReuseInstance)
            {
                destroy();
            }
        }
        if (leaving && getVisible()) AeloMotionRender::forget(*this);
    }
}

/*virtual*/
void LLFloater::closeHostedFloater()
{
    // When toggling *visibility*, close the host instead of the floater when hosted
    if (getHost())
    {
        getHost()->closeFloater();
    }
    else
    {
        closeFloater();
    }
}

/*virtual*/
void LLFloater::enableAurexaResize()
{
    // Existing adaptive layouts keep native limits. Hosted tabs use their host.
    if (mResizable || getHost() || mAutoClose || isMinimized() || isDocked() || mTitle.empty()) return;
    const S32 width = getRect().getWidth(), height = getRect().getHeight() - mAeloArtworkGrowth;
    if (width <= 0 || height <= 0) return;
    static LLUICachedControl<bool> compact("AurexaCompactWindows", true);
    // A window with declared minimums can shrink to its authored layout limits.
    // Other fixed layouts still need space for their existing controls.
    const S32 min_width = compact && mHasAuthoredMinWidth && mMinWidth > 0
        ? mMinWidth : llmax(mMinWidth, width);
    const S32 min_height = compact && mHasAuthoredMinHeight && mMinHeight > 0
        ? mMinHeight : llmax(mMinHeight, height);
    setResizeLimits(min_width, min_height);
    for(LLView* child:*getChildList())
    {
        if(child==mDragHandle || dynamic_cast<LLResizeBar*>(child) || dynamic_cast<LLResizeHandle*>(child)) continue;
        bool chrome=false;for(LLButton* button:mButtons)if(child==button)chrome=true;
        if(chrome)continue;
        const LLRect rect=child->getRect();
        if(rect.mLeft>=0 && rect.mRight<=width && rect.mRight>=width-24 && rect.getWidth()>width*2/3)
            child->setFollows(child->getFollows()|FOLLOWS_LEFT|FOLLOWS_RIGHT);
        if((child->getName()=="background" || child->getName()=="bg") && rect.getHeight()>height*2/3)
            child->setFollows(FOLLOWS_ALL);
    }
    setCanResize(true);moveResizeHandlesToFront();
}

void LLFloater::reshape(S32 width, S32 height, bool called_from_parent)
{
    const bool resized = width != getRect().getWidth() || height != getRect().getHeight();
    LLPanel::reshape(width, height, called_from_parent);
    // The drag handle caches button bounds in its own coordinates. Recompute
    // both bounds and title padding after resizing, including left controls.
    if (resized && mAeloTitleLayout >= 0 && (mAeloTitleLayout & (ISOLINE_TITLE_LAYOUT | DESKTOP_TITLE_LAYOUT)))
        updateTitleButtons();
}

// virtual
void LLFloater::translate(S32 x, S32 y)
{
    LLView::translate(x, y);

    if (!mTranslateWithDependents || mDependents.empty())
        return;

    for (const LLHandle<LLFloater>& handle : mDependents)
    {
        LLFloater* floater = handle.get();
        if (floater && floater->getSnapTarget() == getHandle())
        {
            floater->LLView::translate(x, y);
        }
    }
}

void LLFloater::releaseFocus()
{
    LLUI::getInstance()->removePopup(this);

    setFocus(false);

    if( gFocusMgr.childHasMouseCapture( this ) )
    {
        gFocusMgr.setMouseCapture(NULL);
    }
}


void LLFloater::setResizeLimits( S32 min_width, S32 min_height )
{
    mMinWidth = min_width;
    mMinHeight = min_height;
    // Dragging an edge also has to leave room for an illustrated title bar.
    min_height += mAeloArtworkHeaderExtra;

    for( S32 i = 0; i < 4; i++ )
    {
        if( mResizeBar[i] )
        {
            if (i == LLResizeBar::LEFT || i == LLResizeBar::RIGHT)
            {
                mResizeBar[i]->setResizeLimits( min_width, S32_MAX );
            }
            else
            {
                mResizeBar[i]->setResizeLimits( min_height, S32_MAX );
            }
        }
        if( mResizeHandle[i] )
        {
            mResizeHandle[i]->setResizeLimits( min_width, min_height );
        }
    }
}


void LLFloater::center()
{
    if(getHost())
    {
        // hosted floaters can't move
        return;
    }
    centerWithin(gFloaterView->getRect());
}

LLMultiFloater* LLFloater::getHost()
{
    return (LLMultiFloater*)mHostHandle.get();
}

void LLFloater::applyControlsAndPosition(LLFloater* other)
{
    if (!applyDockState())
    {
        if (!applyRectControl())
        {
            applyPositioning(other, true);
        }
    }
}

bool LLFloater::applyRectControl()
{
    refreshScaleGrip(true);
    if (restoreAurexaView()) return true;
    bool saved_rect = false;

    LLRect screen_rect = calcScreenRect();
    mPosition = LLCoordGL(screen_rect.getCenterX(), screen_rect.getCenterY()).convert();

    LLFloater* last_in_group = LLFloaterReg::getLastFloaterInGroup(mInstanceName);
    if (last_in_group && last_in_group != this)
    {
        // other floaters in our group, position ourselves relative to them and don't save the rect
        if (mDefaultRectForGroup)
        {
            mRectControl.clear();
        }
        mPositioning = LLFloaterEnums::POSITIONING_CASCADE_GROUP;
    }
    else
    {
        bool rect_specified = false;
        if (!mRectControl.empty())
        {
            // If we have a saved rect, use it
            const LLRect& rect = getControlGroup()->getRect(mRectControl);
            if (rect.notEmpty()) saved_rect = true;
            if (saved_rect)
            {
                setOrigin(rect.mLeft, rect.mBottom);

                if (mResizable)
                {
                    reshape(llmax(mMinWidth, rect.getWidth()), llmax(mMinHeight, rect.getHeight()));
                }
                mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
                LLRect screen_rect = calcScreenRect();
                mPosition = LLCoordGL(screen_rect.getCenterX(), screen_rect.getCenterY()).convert();
                rect_specified = true;
            }
        }

        LLControlVariablePtr x_control = getControlGroup()->getControl(mPosXControl);
        LLControlVariablePtr y_control = getControlGroup()->getControl(mPosYControl);
        if (x_control.notNull()
            && y_control.notNull()
            && !x_control->isDefault()
            && !y_control->isDefault())
        {
            mPosition.mX = (LL_COORD_FLOATER::value_t)x_control->getValue().asReal();
            mPosition.mY = (LL_COORD_FLOATER::value_t)y_control->getValue().asReal();
            mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
            applyRelativePosition();

            saved_rect = true;
        }
        else if ((mDefaultRelativeX != 0) && (mDefaultRelativeY != 0))
        {
            mPosition.mX = mDefaultRelativeX;
            mPosition.mY = mDefaultRelativeY;
            mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
            applyRelativePosition();

            saved_rect = true;
        }

        // remember updated position
        if (rect_specified)
        {
            storeRectControl();
        }
    }

    if (saved_rect)
    {
        // propagate any derived positioning data back to settings file
        storeRectControl();
    }


    return saved_rect;
}

bool LLFloater::applyDockState()
{
    bool docked = false;

    if (mDocStateControl.size() > 1)
    {
        docked = getControlGroup()->getBOOL(mDocStateControl);
        setDocked(docked);
    }

    return docked;
}

void LLFloater::applyPositioning(LLFloater* other, bool on_open)
{
    // Otherwise position according to the positioning code
    switch (mPositioning)
    {
    case LLFloaterEnums::POSITIONING_CENTERED:
        center();
        break;

    case LLFloaterEnums::POSITIONING_SPECIFIED:
        break;

    case LLFloaterEnums::POSITIONING_CASCADING:
        if (!on_open)
        {
            applyRelativePosition();
        }
        // fall through
    case LLFloaterEnums::POSITIONING_CASCADE_GROUP:
        if (on_open)
        {
            if (other != NULL && other != this)
            {
                stackWith(*other);
            }
            else
            {
                static const U32 CASCADING_FLOATER_HOFFSET = 0;
                static const U32 CASCADING_FLOATER_VOFFSET = 0;

                const LLRect& snap_rect = gFloaterView->getSnapRect();

                const S32 horizontal_offset = CASCADING_FLOATER_HOFFSET;
                const S32 vertical_offset = snap_rect.getHeight() - CASCADING_FLOATER_VOFFSET;

                S32 rect_height = getRect().getHeight();
                setOrigin(horizontal_offset, vertical_offset - rect_height);

                translate(snap_rect.mLeft, snap_rect.mBottom);
            }
            setFollows(FOLLOWS_TOP | FOLLOWS_LEFT);
        }
        break;

    case LLFloaterEnums::POSITIONING_RELATIVE:
        {
            applyRelativePosition();

            break;
        }
    default:
        // Do nothing
        break;
    }
}

void LLFloater::applyTitle()
{
    if (!mDragHandle)
    {
        return;
    }

    if (isMinimized() && !mShortTitle.empty())
    {
        mDragHandle->setTitle( mShortTitle );
    }
    else
    {
        mDragHandle->setTitle ( mTitle );
    }

    if (getHost())
    {
        getHost()->updateFloaterTitle(this);
    }
}

std::string LLFloater::getCurrentTitle() const
{
    return mDragHandle ? mDragHandle->getTitle() : LLStringUtil::null;
}

void LLFloater::setTitle( const std::string& title )
{
    mTitle = title;
    applyTitle();
}

std::string LLFloater::getTitle() const
{
    if (mTitle.empty())
    {
        return mDragHandle ? mDragHandle->getTitle() : LLStringUtil::null;
    }
    else
    {
        return mTitle;
    }
}

void LLFloater::setShortTitle( const std::string& short_title )
{
    mShortTitle = short_title;
    applyTitle();
}

std::string LLFloater::getShortTitle() const
{
    if (mShortTitle.empty())
    {
        return mDragHandle ? mDragHandle->getTitle() : LLStringUtil::null;
    }
    else
    {
        return mShortTitle;
    }
}

bool LLFloater::canSnapTo(const LLView* other_view)
{
    if (NULL == other_view)
    {
        LL_WARNS() << "other_view is NULL" << LL_ENDL;
        return false;
    }

    if (other_view != getParent())
    {
        const LLFloater* other_floaterp = dynamic_cast<const LLFloater*>(other_view);
        if (other_floaterp
            && other_floaterp->getSnapTarget() == getHandle()
            && mDependents.find(other_floaterp->getHandle()) != mDependents.end())
        {
            // this is a dependent that is already snapped to us, so don't snap back to it
            return false;
        }
    }

    return LLPanel::canSnapTo(other_view);
}

void LLFloater::setSnappedTo(const LLView* snap_view)
{
    if (!snap_view || snap_view == getParent())
    {
        clearSnapTarget();
    }
    else
    {
        //RN: assume it's a floater as it must be a sibling to our parent floater
        const LLFloater* floaterp = dynamic_cast<const LLFloater*>(snap_view);
        if (floaterp)
        {
            setSnapTarget(floaterp->getHandle());
        }
    }
}

void LLFloater::handleReshape(const LLRect& new_rect, bool by_user)
{
    const LLRect old_rect = getRect();
    if (by_user && !isMinimized() && new_rect != old_rect) mDesktopRestore = LLRect();
    LLView::handleReshape(new_rect, by_user);

    if (by_user && !getHost())
    {
        LLFloaterView * floaterVp = dynamic_cast<LLFloaterView*>(getParent());
        if (floaterVp)
        {
            floaterVp->adjustToFitScreen(this, !isMinimized());
        }
    }

    // if not minimized, adjust all snapped dependents to new shape
    if (!isMinimized())
    {
        if (by_user)
        {
            if (isDocked())
            {
                setDocked( false, false);
            }
        mAeloUserPlaced = true;
        mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
        LLRect screen_rect = calcScreenRect();
        mPosition = LLCoordGL(screen_rect.getCenterX(), screen_rect.getCenterY()).convert();
        }
        storeRectControl();

        // gather all snapped dependents
        for(handle_set_iter_t dependent_it = mDependents.begin();
            dependent_it != mDependents.end(); ++dependent_it)
        {
            LLFloater* floaterp = dependent_it->get();
            // is a dependent snapped to us?
            if (floaterp && floaterp->getSnapTarget() == getHandle())
            {
                S32 delta_x = 0;
                S32 delta_y = 0;

                // take translation of dependee floater into account
                delta_x += new_rect.mLeft - old_rect.mLeft;
                delta_y += new_rect.mBottom - old_rect.mBottom;

                // check to see if it snapped to right or top, and move if dependee floater is resizing
                LLRect dependent_rect = floaterp->getRect();
                if ((dependent_rect.mLeft - getRect().mLeft >= old_rect.getWidth() || // dependent on my right?
                     dependent_rect.mRight == getRect().mLeft + old_rect.getWidth()) // dependent aligned with my right
                    && dependent_rect.mBottom <= old_rect.mTop + 1)
                {
                    // was snapped directly onto right side or aligned with it
                    delta_x += new_rect.getWidth() - old_rect.getWidth();

                    // make sure dependent still touches floater and din't go too high,
                    // it can go over edge, but should't detach completely
                    if (delta_y > 0
                        && dependent_rect.mBottom + delta_y > new_rect.mTop)
                    {
                        delta_y = llmax(new_rect.mTop - dependent_rect.mBottom, 0);
                    }
                }
                else if (dependent_rect.mRight == old_rect.mLeft)
                {
                    // make sure dependent still touches floater and don't go too high
                    if (delta_y > 0
                        && dependent_rect.mBottom <= old_rect.mTop
                        && dependent_rect.mBottom + delta_y > new_rect.mTop)
                    {
                        delta_y = llmax(new_rect.mTop - dependent_rect.mBottom, 0);
                    }
                }

                if ((dependent_rect.mBottom - getRect().mBottom >= old_rect.getHeight() ||
                     dependent_rect.mTop == getRect().mBottom + old_rect.getHeight())
                    && dependent_rect.mLeft <= old_rect.mRight + 1)
                {
                    // was snapped directly onto top side or aligned with it
                    delta_y += new_rect.getHeight() - old_rect.getHeight();

                    // make sure dependent still touches floater
                    // and din't go too far to the right
                    if (delta_x > 0
                        && dependent_rect.mLeft + delta_x > new_rect.mRight)
                    {
                        delta_x = llmax(new_rect.mRight - dependent_rect.mLeft, 0);
                    }
                }
                else if (dependent_rect.mTop == old_rect.mBottom)
                {
                    // make sure dependent still touches floater and don't go too far to the right
                    if (delta_x > 0
                        && dependent_rect.mLeft <= old_rect.mRight
                        && dependent_rect.mLeft + delta_x > new_rect.mRight)
                    {
                        delta_x = llmax(new_rect.mRight - dependent_rect.mLeft, 0);
                    }
                }

                dependent_rect.translate(delta_x, delta_y);
                floaterp->setShape(dependent_rect, by_user);
            }
        }
    }
    else
    {
        // If minimized, and origin has changed, set
        // mHasBeenDraggedWhileMinimized to true
        if ((new_rect.mLeft != old_rect.mLeft) ||
            (new_rect.mBottom != old_rect.mBottom))
        {
            mHasBeenDraggedWhileMinimized = true;
        }
    }
}

namespace
{
bool spiritWindow(const LLFloater& window)
{
    return AeloOriginMotion::haunt.live() && window.getParent() == gFloaterView &&
        !window.getIsChrome() && !dynamic_cast<const LLModalDialog*>(&window) &&
        AurexaGlass::premiumStyle() == "ghostlight" && AurexaGlass::enabled(&window);
}

// Keep the full native title-bar height clickable and both arrangements of
// the user's close/restore controls clear. Dragging the title still works.
LLRect spiritStrip(LLFloater& window)
{
    auto strip = window.getLocalRect();
    const S32 mid = strip.getCenterX();
    for (auto* child : *window.getChildList())
    {
        if (!child->getVisible() || !dynamic_cast<LLButton*>(child)) continue;
        if (child->getName() != "llfloater_close_btn" && child->getName() != "llfloater_restore_btn") continue;
        const auto& r = child->getRect();
        if (r.getCenterX() < mid) strip.mLeft = llmax(strip.mLeft, r.mRight + 2);
        else strip.mRight = llmin(strip.mRight, r.mLeft - 2);
    }
    return strip;
}
}

void LLFloater::setMinimized(bool minimize)
{
    if(minimize)updateArtworkHeader(false);
    const LLFloater::Params& default_params = LLFloater::getDefaultParams();
    S32 floater_header_size = default_params.header_height;
    static LLUICachedControl<S32> minimized_width ("UIMinimizedWidth", 0);

    if (minimize == mMinimized) return;

    // Keep the normal minimize target available if the deck goes away.
    // Only a pocketed instance owns a fold animation and a card to restore from.
    const LLRect pocket = AeloPocketDrag::origin(*this);
    if (minimize && AeloOriginMotion::enabled() && gFloaterView)
    {
        if (mAeloMinimizeTarget.isEmpty()) mAeloMinimizeTarget = gFloaterView->getOriginMinimizeRect(this);
        auto anchor = spiritWindow(*this) ? AeloOriginMotion::Anchor{} : AeloOriginMotion::launcher(mInstanceName);
        if (anchor.rect.isEmpty()) gFloaterView->localRectToScreen(mAeloMinimizeTarget, &anchor.rect);
        if (pocket.isEmpty()) aeloLeave(AeloWindowMotion::Kind::Launch, anchor);
    }

    if (mMinimizeSignal)
    {
        (*mMinimizeSignal)(this, LLSD(minimize));
    }

    if (minimize)
    {
        // minimized flag should be turned on before release focus
        mMinimized = true;
        mExpandedRect = getRect();

        // If the floater has been dragged while minimized in the
        // past, then locate it at its previous minimized location.
        // Otherwise, ask the view for a minimize position.
        if (AeloOriginMotion::enabled() && gFloaterView)
        {
            setOrigin(mAeloMinimizeTarget.mLeft, mAeloMinimizeTarget.mBottom);
            AeloOriginMotion::setMinimized(*this, mInstanceName, getVisible());
        }
        else if (mHasBeenDraggedWhileMinimized)
        {
            setOrigin(mPreviousMinimizedLeft, mPreviousMinimizedBottom);
        }
        else
        {
            S32 left, bottom;
            gFloaterView->getMinimizePosition(&left, &bottom);
            setOrigin( left, bottom );
        }

        if (mButtonsEnabled[BUTTON_MINIMIZE])
        {
            mButtonsEnabled[BUTTON_MINIMIZE] = false;
            mButtonsEnabled[BUTTON_RESTORE] = true;
        }

        setBorderVisible(true);

        for(handle_set_iter_t dependent_it = mDependents.begin();
            dependent_it != mDependents.end();
            ++dependent_it)
        {
            LLFloater* floaterp = dependent_it->get();
            if (floaterp)
            {
                if (floaterp->isMinimizeable())
                {
                    floaterp->setMinimized(true);
                }
                else if (!floaterp->isMinimized())
                {
                    floaterp->setVisible(false);
                }
            }
        }

        // Lose keyboard focus when minimized
        releaseFocus();

        for (S32 i = 0; i < 4; i++)
        {
            if (mResizeBar[i] != NULL)
            {
                mResizeBar[i]->setEnabled(false);
            }
            if (mResizeHandle[i] != NULL)
            {
                mResizeHandle[i]->setEnabled(false);
            }
        }

        // Reshape *after* setting mMinimized
        reshape( minimized_width, floater_header_size, true);
    }
    else
    {
        const LLRect minimizedRect = calcScreenRect();
        mAeloMinimizeTarget = {};
        AeloOriginMotion::setMinimized(*this, mInstanceName, false);
        // If this window has been dragged while minimized (at any time),
        // remember its position for the next time it's minimized.
        if (mHasBeenDraggedWhileMinimized)
        {
            const LLRect& currentRect = getRect();
            mPreviousMinimizedLeft = currentRect.mLeft;
            mPreviousMinimizedBottom = currentRect.mBottom;
        }

        setOrigin( mExpandedRect.mLeft, mExpandedRect.mBottom );
        if (mButtonsEnabled[BUTTON_RESTORE])
        {
            mButtonsEnabled[BUTTON_MINIMIZE] = true;
            mButtonsEnabled[BUTTON_RESTORE] = false;
        }

        // show dependent floater
        for(handle_set_iter_t dependent_it = mDependents.begin();
            dependent_it != mDependents.end();
            ++dependent_it)
        {
            LLFloater* floaterp = dependent_it->get();
            if (floaterp)
            {
                floaterp->setMinimized(false);
                floaterp->setVisible(true);
            }
        }

        for (S32 i = 0; i < 4; i++)
        {
            if (mResizeBar[i] != NULL)
            {
                mResizeBar[i]->setEnabled(isResizable());
            }
            if (mResizeHandle[i] != NULL)
            {
                mResizeHandle[i]->setEnabled(isResizable());
            }
        }

        mMinimized = false;
        if (mAeloScaleGrip) enableResizeCtrls(mResizable);
        if (getVisible())
        {
            const auto launcher = spiritWindow(*this) ? AeloOriginMotion::Anchor{} : AeloOriginMotion::launcher(mInstanceName);
            mAeloOrigin = launcher.rect.isEmpty() ? AeloOriginMotion::Anchor{minimizedRect, {}} : launcher;
            if (!pocket.isEmpty()) mAeloOrigin = {pocket, {}};
            aeloArrive(AeloWindowMotion::Kind::Launch);
        }
        setFrontmost();
        // Reshape *after* setting mMinimized
        reshape( mExpandedRect.getWidth(), mExpandedRect.getHeight(), true );
    }

    if (pocket.isEmpty()) make_ui_sound("UISndWindowClose");
    updateTitleButtons();
    applyTitle ();
}

void LLFloater::setFocus( bool b )
{
    if (b && getIsChrome())
    {
        return;
    }
    LLView* last_focus = gFocusMgr.getLastFocusForGroup(this);
    // a descendent already has focus
    bool child_had_focus = hasFocus();

    // give focus to first valid descendent
    LLPanel::setFocus(b);

    if (b)
    {
        // only push focused floaters to front of stack if not in midst of ctrl-tab cycle
        LLFloaterView * parent = dynamic_cast<LLFloaterView *>(getParent());
        if (!getHost() && parent && !parent->getCycleMode())
        {
            if (!isFrontmost())
            {
                setFrontmost();
            }
        }

        // when getting focus, delegate to last descendent which had focus
        if (last_focus && !child_had_focus &&
            last_focus->isInEnabledChain() &&
            last_focus->isInVisibleChain())
        {
            // *FIX: should handle case where focus doesn't stick
            last_focus->setFocus(true);
        }
    }
    updateTransparency(b ? TT_ACTIVE : TT_INACTIVE);
}

// virtual
void LLFloater::setRect(const LLRect &rect)
{
    LLPanel::setRect(rect);
    layoutDragHandle();
    layoutResizeCtrls();
}

// virtual
void LLFloater::setIsChrome(bool is_chrome)
{
    // chrome floaters don't take focus at all
    if (is_chrome)
    {
        // remove focus if we're changing to chrome
        setFocus(false);
        // can't Ctrl-Tab to "chrome" floaters
        setFocusRoot(false);
        mButtons[BUTTON_CLOSE]->setToolTip(LLStringExplicit(getButtonTooltip(Params(), BUTTON_CLOSE, is_chrome)));
    }

    LLPanel::setIsChrome(is_chrome);
}

// Change the draw style to account for the foreground state.
void LLFloater::setForeground(bool front)
{
    if (front != mForeground)
    {
        mForeground = front;
        if (mDragHandle)
            mDragHandle->setForeground( front );

        if (!front)
        {
            releaseFocus();
        }

        setBackgroundOpaque( front );
    }
}

void LLFloater::cleanupHandles()
{
    // remove handles to non-existent dependents
    for(handle_set_iter_t dependent_it = mDependents.begin();
        dependent_it != mDependents.end(); )
    {
        LLFloater* floaterp = dependent_it->get();
        if (!floaterp)
        {
            dependent_it = mDependents.erase(dependent_it);
        }
        else
        {
            ++dependent_it;
        }
    }
}

void LLFloater::setHost(LLMultiFloater* host)
{
    if (host) restoreDesktopZoom();
    if(host)updateArtworkHeader(false);
    if (mHostHandle.isDead() && host)
    {
        // make buttons smaller for hosted windows to differentiate from parent
        mButtonScale = 0.9f;

        // add tear off button
        if (mCanTearOff)
        {
            mButtonsEnabled[BUTTON_TEAR_OFF] = true;
        }
    }
    else if (!mHostHandle.isDead() && !host)
    {
        mButtonScale = 1.f;
        //mButtonsEnabled[BUTTON_TEAR_OFF] = false;
    }
    if (host)
    {
        mHostHandle = host->getHandle();
        mLastHostHandle = host->getHandle();
    }
    else
    {
        mHostHandle.markDead();
    }

    refreshScaleGrip(false);
    updateTitleButtons();
}

void LLFloater::moveResizeHandlesToFront()
{
    for( S32 i = 0; i < 4; i++ )
    {
        if( mResizeBar[i] )
        {
            sendChildToFront(mResizeBar[i]);
        }
    }

    for( S32 i = 0; i < 4; i++ )
    {
        if( mResizeHandle[i] )
        {
            sendChildToFront(mResizeHandle[i]);
        }
    }
}

/*virtual*/
bool LLFloater::isFrontmost()
{
    LLFloaterView* floater_view = getParentByType<LLFloaterView>();
    return getVisible()
            && (floater_view
                && floater_view->getFrontmost() == this);
}

void LLFloater::addDependentFloater(LLFloater* floaterp, bool reposition, bool resize)
{
    mDependents.insert(floaterp->getHandle());
    floaterp->mDependeeHandle = getHandle();

    if (reposition)
    {
        LLRect rect = gFloaterView->findNeighboringPosition(this, floaterp);
        if (resize)
        {
            const LLRect& base = getRect();
            if (rect.mTop == base.mTop)
                rect.mBottom = base.mBottom;
            else if (rect.mLeft == base.mLeft)
                rect.mRight = base.mRight;
            floaterp->reshape(rect.getWidth(), rect.getHeight(), false);
        }
        floaterp->setRect(rect);
        floaterp->setSnapTarget(getHandle());
    }
    gFloaterView->adjustToFitScreen(floaterp, false, true);
    if (floaterp->isFrontmost())
    {
        // make sure to bring self and sibling floaters to front
        gFloaterView->bringToFront(floaterp, floaterp->getAutoFocus() && !getIsChrome());
    }
}

void LLFloater::addDependentFloater(LLHandle<LLFloater> dependent, bool reposition, bool resize)
{
    LLFloater* dependent_floaterp = dependent.get();
    if(dependent_floaterp)
    {
        addDependentFloater(dependent_floaterp, reposition, resize);
    }
}

void LLFloater::removeDependentFloater(LLFloater* floaterp)
{
    mDependents.erase(floaterp->getHandle());
    floaterp->mDependeeHandle = LLHandle<LLFloater>();
}

void LLFloater::fitWithDependentsOnScreen(const LLRect& left, const LLRect& bottom, const LLRect& right, const LLRect& constraint, S32 min_overlap_pixels)
{
    LLRect total_rect = getSnapRect();

    for (const LLHandle<LLFloater>& handle : mDependents)
    {
        LLFloater* floater = handle.get();
        if (floater && floater->getSnapTarget() == getHandle())
        {
            total_rect.unionWith(floater->getSnapRect());
        }
    }

    S32 delta_left = left.notEmpty() ? left.mRight - total_rect.mRight : 0;
    S32 delta_bottom = bottom.notEmpty() ? bottom.mTop - total_rect.mTop : 0;
    S32 delta_right = right.notEmpty() ? right.mLeft - total_rect.mLeft : 0;

    // move floater with dependings fully onscreen
    mTranslateWithDependents = true;
    if (translateRectIntoRect(total_rect, constraint, min_overlap_pixels))
    {
        clearSnapTarget();
    }
    else if (delta_left > 0 && total_rect.mTop < left.mTop && total_rect.mBottom > left.mBottom)
    {
        translate(delta_left, 0);
    }
    else if (delta_bottom > 0 && total_rect.mLeft > bottom.mLeft && total_rect.mRight < bottom.mRight)
    {
        translate(0, delta_bottom);
    }
    else if (delta_right < 0 && total_rect.mTop < right.mTop    && total_rect.mBottom > right.mBottom)
    {
        translate(delta_right, 0);
    }
    mTranslateWithDependents = false;
}

bool LLFloater::offerClickToButton(S32 x, S32 y, MASK mask, EFloaterButton index)
{
    if( mButtonsEnabled[index] )
    {
        LLButton* my_butt = mButtons[index];
        S32 local_x = x - my_butt->getRect().mLeft;
        S32 local_y = y - my_butt->getRect().mBottom;

        if (
            my_butt->pointInView(local_x, local_y) &&
            my_butt->handleMouseDown(local_x, local_y, mask))
        {
            // the button handled it
            return true;
        }
    }
    return false;
}

F32 LLFloater::aeloWindowScale() const
{
    if (!mAeloScaleGrip || mAeloScalePercent == 100 || isMinimized() || isDocked() ||
        getParent() != gFloaterView || mHostHandle.get()) return 1.f;
    return F32(mAeloScalePercent) / 100.f;
}

LLRect LLFloater::getSnapRect() const
{
    LLRect rect = getRect();
    const F32 scale = aeloWindowScale();
    if (scale != 1.f)
    {
        rect.mRight = rect.mLeft + ll_round(rect.getWidth() * scale);
        rect.mBottom = rect.mTop - ll_round(rect.getHeight() * scale);
    }
    return rect;
}

void LLFloater::refreshScaleGrip(bool restore)
{
    if (!mAeloFixedLayout || isMinimized()) return;
    // Custom title bars often have no title string. Exclude transient surfaces,
    // embedded tabs, non-window HUDs and dialogs with modal input handling.
    const bool available = gFloaterView && getParent() == gFloaterView && !mHostHandle.get() &&
        !isDocked() && !mAutoClose && (mCanClose || mCanMinimize) && getCanDrag() &&
        !dynamic_cast<LLModalDialog*>(this) && !supportsAurexaView();
    const bool changed = mAeloScaleGrip != available;
    if (!changed && !restore) return;
    mAeloScaleGrip = available;
    if (available && restore && !mInstanceName.empty())
    {
        const LLSD views = getControlGroup()->getLLSD("AurexaWindowViews");
        const LLSD percent = views["fixed/" + mInstanceName];
        mAeloScalePercent = percent.isInteger() ? llclamp(percent.asInteger(), 60, 150) : 100;
    }
    if (available || changed)
    {
        mResizeHandle[0]->setToolTip(LLStringExplicit(available ? "Drag to scale this window. Double-click to reset." : ""));
        enableResizeCtrls(mResizable);
    }
}

// Always leave reset available. Oversized authored layouts can still be
// reduced below 100% with a key or the wheel even if the corner is offscreen.
static S32 fixedWindowLimit(const LLRect& layout, const LLRect& area)
{
    const S32 across = 100 * area.getWidth() / llmax(1, layout.getWidth());
    const S32 down = 100 * area.getHeight() / llmax(1, layout.getHeight());
    return llclamp(llmin(across, down), 100, 150);
}

void LLFloater::scaleFixedWindow(S32 percent, bool commit)
{
    if (!mAeloScaleGrip || !gFloaterView || isMinimized() || isDocked() || getParent() != gFloaterView) return;
    finishOriginOpening();
    percent = llclamp(percent, 60, fixedWindowLimit(getRect(), gFloaterView->getSnapRect()));
    if (mAeloScalePercent != percent)
    {
        dirtyRect();
        const bool toggle = mAeloScalePercent == 100 || percent == 100;
        mAeloScalePercent = percent;
        if (toggle) enableResizeCtrls(mResizable);
        dirtyRect();
    }
    if (!commit) return;
    gFloaterView->adjustToFitScreen(this, false, true);
    mAeloUserPlaced = true;
    mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
    const LLRect frame = calcScreenRect();
    mPosition = LLCoordGL(frame.getCenterX(), frame.getCenterY()).convert();
    storeRectControl();
    // Keep normal save_rect semantics, including windows which opt out. Only
    // save the factor by registered window name, never a document or avatar ID.
    if (!mInstanceName.empty())
    {
        auto* group = getControlGroup();
        LLSD views = group->getLLSD("AurexaWindowViews");
        views["fixed/" + mInstanceName] = mAeloScalePercent;
        group->setLLSD("AurexaWindowViews", views);
    }
}

bool LLFloater::aeloSetViewPercent(S32 percent)
{
    if (mAeloScaleGrip) scaleFixedWindow(percent, true);
    else if (supportsAurexaView()) setAurexaViewPercent(percent);
    else return false;
    return true;
}

bool LLFloater::handleScrollWheel(S32 x, S32 y, S32 clicks)
{
    if (clicks && !isMinimized() && gKeyboard && gKeyboard->currentMask(true) == MASK_CONTROL &&
        (mAeloScaleGrip || (!mAurexaViewKey.empty() && supportsAurexaView())))
    {
        aeloSetViewPercent(aeloViewPercent() - 5 * llclamp(clicks, -4, 4));
        return true;
    }
    LLPanel::handleScrollWheel(x,y,clicks);
    return true;//always
}

bool LLFloater::supportsAurexaView() const
{
    static LLUICachedControl<bool> orbit("RPTopBarEnabled", false);
    static LLUICachedControl<bool> buildStudio("AeloScrollableBuildTools", false);
    if (mHostHandle.get() || mRectControl.empty()) return false;
    if (mInstanceName == "build") return buildStudio;
    return orbit &&
        (mInstanceName == "im_container" || mInstanceName == "nearby_chat" ||
         mInstanceName == "aurexa_nearby" || mInstanceName == "aurexa_rp_inventory" ||
         mInstanceName == "aurexa_inventory" || mInstanceName == "inventory" || mInstanceName == "impanel");
}

namespace
{
struct AurexaDisplay
{
    std::string key;
    U32 revision = 0;
    F64 nextPoll = 0.;
};

const AurexaDisplay& aurexaDisplay()
{
    static AurexaDisplay cached;
    const F64 now = LLFrameTimer::getTotalSeconds();
    if (cached.revision && now < cached.nextPoll) return cached;
    cached.nextPoll = now + .5;
    auto* window = LLUI::getInstance()->mWindow;
    std::string display = "default";
#if LL_WINDOWS
    if (window)
    {
        MONITORINFOEXA info{};
        info.cbSize = sizeof(info);
        const auto monitor = MonitorFromWindow(static_cast<HWND>(window->getPlatformWindow()), MONITOR_DEFAULTTONEAREST);
        if (monitor && GetMonitorInfoA(monitor, reinterpret_cast<MONITORINFO*>(&info))) display = info.szDevice;
    }
#endif
    const S32 dpi = window ? ll_round(window->getSystemUISize() * 100.f) : 100;
    const std::string key = display + "/" + std::to_string(dpi);
    if (key != cached.key)
    {
        cached.key = key;
        ++cached.revision;
    }
    return cached;
}
}

bool LLFloater::restoreAurexaView()
{
    if (!supportsAurexaView())
    {
        if (!mAurexaViewKey.empty())
        {
            mAurexaViewKey.clear();
            mAurexaViewPercent = 100;
            updateAurexaViewScale(false);
        }
        return false;
    }

    const auto& display = aurexaDisplay();
    mAurexaDisplayRevision = display.revision;
    mAurexaViewKey = mRectControl + "/" + display.key;
    const LLSD views = getControlGroup()->getLLSD("AurexaWindowViews");
    const LLSD view = views[mAurexaViewKey];
    mAurexaViewPercent = view.has("scale") ? llclamp(view["scale"].asInteger(), 60, 150) : 100;
    mRestoringAurexaView = true;
    updateAurexaViewScale(false);
    const LLRect saved(view["rect"]);
    if (saved.notEmpty() && saved.getWidth() <= 16000 && saved.getHeight() <= 16000)
    {
        const F32 previous = llclamp(F32(view["effective"].asReal()), .60f, 1.50f);
        const F32 ratio = mAurexaEffectiveScale / previous;
        LLRect target;
        target.setLeftTopAndSize(saved.mLeft, saved.mTop,
            llmax(mMinWidth, ll_round(saved.getWidth() * ratio)),
            llmax(mMinHeight, ll_round(saved.getHeight() * ratio)));
        setShape(target);
    }
    mRestoringAurexaView = false;
    return saved.notEmpty() && saved.getWidth() <= 16000 && saved.getHeight() <= 16000;
}

void LLFloater::updateAurexaViewScale(bool resize)
{
    static LLUICachedControl<S32> sharedScale("AurexaPanelScaleAll", 100);
    const F32 scale = supportsAurexaView()
        ? llclamp(mAurexaViewPercent * S32(sharedScale) / 10000.f, .60f, 1.50f) : 1.f;
    const F32 previous = mAurexaEffectiveScale;
    if (scale == previous) return;
    mAurexaEffectiveScale = scale;

    if (mAurexaViewFonts.empty())
    {
        const auto rememberFonts = [this](auto&& visit, LLView* parent) -> void
        {
            for (LLView* child : *parent->getChildList())
            {
                if (dynamic_cast<LLButton*>(child) || dynamic_cast<LLTextBase*>(child) ||
                    dynamic_cast<LLLineEditor*>(child))
                    if (const auto* font = child->getFont()) mAurexaViewFonts.emplace_back(child->getHandle(), font);
                visit(visit, child);
            }
        };
        rememberFonts(rememberFonts, this);
    }
    for (const auto& [handle, original] : mAurexaViewFonts)
    {
        auto* child = handle.get();
        if (!child) continue;
        const auto* font = LLFontGL::scaledWindowFont(original, scale);
        if (auto* button = dynamic_cast<LLButton*>(child)) button->setFont(font);
        else if (auto* text = dynamic_cast<LLTextBase*>(child)) text->setFont(font);
        else if (auto* editor = dynamic_cast<LLLineEditor*>(child)) editor->setFont(font);
    }

    if (resize && isResizable() && !isMinimized())
    {
        const F32 ratio = scale / previous;
        const LLRect frame = getRect();
        LLRect target;
        target.setLeftTopAndSize(frame.mLeft, frame.mTop,
            llmax(mMinWidth, ll_round(frame.getWidth() * ratio)),
            llmax(mMinHeight, ll_round(frame.getHeight() * ratio)));
        setShape(target);
        if (gFloaterView) gFloaterView->adjustToFitScreen(this, false, true);
    }
}

void LLFloater::setAurexaViewPercent(S32 value)
{
    mAurexaViewPercent = llclamp(value, 60, 150);
    updateAurexaViewScale(true);
    storeRectControl();
}

bool LLFloater::handleAurexaViewKey(KEY key, MASK mask)
{
    if (mask != MASK_CONTROL || isMinimized() || (!mAeloScaleGrip && !supportsAurexaView())) return false;
    if (!mAeloScaleGrip && mAurexaViewKey.empty()) restoreAurexaView();
    if (key == '0') aeloSetViewPercent(100);
    else if (key == KEY_ADD || key == KEY_EQUALS || key == '+' || key == '=') aeloSetViewPercent(aeloViewPercent() + 5);
    else if (key == KEY_SUBTRACT || key == KEY_HYPHEN || key == '-') aeloSetViewPercent(aeloViewPercent() - 5);
    else return false;
    return true;
}

void LLFloater::showAurexaViewMenu(S32 x, S32 y)
{
    if (!LLMenuGL::sMenuContainer) return;
    auto* menu = mAurexaViewMenu.get();
    if (!menu)
    {
        LLContextMenu::Params params;
        params.name("Window View");
        menu = LLUICtrlFactory::create<LLContextMenu>(params);
        LLMenuGL::sMenuContainer->addChild(menu);
        mAurexaViewMenu = menu->getHandle();
    }
    menu->deleteAllChildren();
    const auto add = [menu](const std::string& label, const LLUICtrl::commit_signal_t::slot_type& callback)
    {
        LLMenuItemCallGL::Params params;
        params.name(label);
        params.label(label);
        auto* item = LLUICtrlFactory::create<LLMenuItemCallGL>(params);
        item->setClickCallback(callback);
        menu->addChild(item);
    };
    const auto handle = getHandle();
    for (S32 percent : {60, 75, 100, 125, 150})
        add("Window " + std::to_string(percent) + "%" + (percent == aeloViewPercent() ? " (current)" : ""),
            [handle, percent](LLUICtrl*, const LLSD&) { if (auto* window = handle.get()) window->aeloSetViewPercent(percent); });
    if (mAeloScaleGrip)
    {
        LLMenuGL::showPopup(this, menu, x, y);
        return;
    }
    for (S32 percent : {85, 100, 115})
        add("All panels " + std::to_string(percent) + "%", [percent](LLUICtrl*, const LLSD&)
        {
            LLUI::getInstance()->mSettingGroups["config"]->setS32("AurexaPanelScaleAll", percent);
        });
    if (mInstanceName == "im_container" || mInstanceName == "nearby_chat" ||
        mInstanceName == "aurexa_nearby" || mInstanceName == "impanel")
    {
        auto* settings = LLUI::getInstance()->mSettingGroups["config"];
        add(settings->getBOOL("AurexaChatDock") ? "Float chat window" : "Dock chat at bottom left",
            [settings](LLUICtrl*, const LLSD&) { settings->setBOOL("AurexaChatDock", !settings->getBOOL("AurexaChatDock")); });
        add(settings->getBOOL("AurexaCompactChatRows") ? "Comfortable chat rows" : "Compact chat rows",
            [settings](LLUICtrl*, const LLSD&) { settings->setBOOL("AurexaCompactChatRows", !settings->getBOOL("AurexaCompactChatRows")); });
        for (S32 percent : {0, 25, 50, 75, 100})
            add("Chat background " + std::to_string(percent) + "%", [percent](LLUICtrl*, const LLSD&)
            {
                LLUI::getInstance()->mSettingGroups["config"]->setF32("AurexaChatWindowOpacity", percent / 100.f);
            });
    }
    LLMenuGL::showPopup(this, menu, x, y);
}

// virtual
bool LLFloater::handleMouseUp(S32 x, S32 y, MASK mask)
{
    LL_DEBUGS() << "LLFloater::handleMouseUp calling LLPanel (really LLView)'s handleMouseUp (first initialized xui to: " << getPathname() << " )" << LL_ENDL;
    bool handled = LLPanel::handleMouseUp(x,y,mask); // Not implemented in LLPanel so this actually calls LLView
    if (handled) {
        LLViewerEventRecorder::instance().updateMouseEventInfo(x,y,-55,-55,getPathname());
    }
    return handled;
}

// virtual
bool LLFloater::handleMouseDown(S32 x, S32 y, MASK mask)
{
    if( mMinimized )
    {
        // Offer the click to titlebar buttons.
        // Note: this block and the offerClickToButton helper method can be removed
        // because the parent container will handle it for us but we'll keep it here
        // for safety until after reworking the panel code to manage hidden children.
        if(offerClickToButton(x, y, mask, BUTTON_CLOSE)) return true;
        if(offerClickToButton(x, y, mask, BUTTON_RESTORE)) return true;
        if(offerClickToButton(x, y, mask, BUTTON_TEAR_OFF)) return true;
        if(offerClickToButton(x, y, mask, BUTTON_DOCK)) return true;

        if (spiritWindow(*this))
        {
            const auto strip = spiritStrip(*this);
            if (strip.getWidth() >= 36 && strip.pointInRect(x,y) && x < strip.mLeft + 36)
            {
                setMinimized(false);
                return true;
            }
        }
        setFrontmost(true, false);
        // Otherwise pass to drag handle for movement
        return mDragHandle->handleMouseDown(x, y, mask);
    }
    else
    {
        bringToFront( x, y );
        bool handled = LLPanel::handleMouseDown( x, y, mask );
        if (handled) {
            LLViewerEventRecorder::instance().updateMouseEventInfo(x,y,-55,-55,getPathname());
        }
        return handled;
    }
}

bool LLFloater::mapOriginPointer(S32& x, S32& y) const
{
    if (isMinimized() && !AeloPocketDrag::origin(*this).isEmpty()) return false;
    if (!AeloOriginMotion::enabled()) return true;
    if (isMinimized() && !spiritWindow(*this) && !AeloOriginMotion::launcher(mInstanceName).rect.isEmpty()) return false;
    if (!mAeloArrival.active) return true;
    const auto& pose = mAeloArrival.pose;
    const F32 logicalY = (F32(y) - pose.y) / pose.scaleY;
    const auto bounds = calcScreenRect();
    const F32 v = llclamp((logicalY - F32(bounds.mBottom)) / F32(llmax(1, bounds.getHeight())), 0.f, 1.f);
    x = llfloor(pose.xFrom(F32(x), F32(bounds.mLeft) + F32(bounds.getWidth()) * .5f, v));
    y = llfloor(logicalY);
    return true;
}

bool LLFloater::finishOriginOpening()
{
    if (!mAeloArrival.active) return false;
    mAeloArrival = {};
    dirtyRect();
    return true;
}

namespace
{
// Void: a window is a hole in the glass. It opens and heals splinter by splinter.
bool voidSplinters(const LLFloater& window)
{
    return AurexaGlass::premiumStyle() == "void" && !AurexaGlass::drawPackSurface && !window.getIsChrome() &&
        AurexaGlass::enabled(&window) && AeloNativePremium::SignatureFinish::worldMotion &&
        AeloNativePremium::Isoline::lively();
}
// Paradox: a window is a slit torn into the picture. It tears open and closes to a line.
bool paradoxTears(const LLFloater& window)
{
    return AurexaGlass::premiumStyle() == "paradox" && !AurexaGlass::drawPackSurface && !window.getIsChrome() &&
        AurexaGlass::enabled(&window) && AeloNativePremium::SignatureFinish::worldMotion &&
        AeloNativePremium::Isoline::lively() && AeloParadoxShare::on();
}
// Where a window with its own size really stands: it grows from its upper left corner.
LLRect standing(const LLRect& bounds, F32 zoom)
{
    LLRect result = bounds;
    if (zoom != 1.f)
    {
        result.mRight = bounds.mLeft + ll_round(bounds.getWidth() * zoom);
        result.mBottom = bounds.mTop - ll_round(bounds.getHeight() * zoom);
    }
    return result;
}
}

AeloWindowMotion::Pose LLFloater::aeloPose() const
{
    if (!mAeloArrival.active) return {};
    return AeloWindowMotion::pose(AeloOriginMotion::box(calcScreenRect()), AeloOriginMotion::box(mAeloOrigin.bounds()),
        mAeloArrival.drive.value, mAeloArrival.kind, mAeloArrival.feel);
}

// Starts (or turns round) this window's opening.
void LLFloater::aeloArrive(AeloWindowMotion::Kind kind)
{
    const auto* view = dynamic_cast<LLFloaterView*>(getParent());
    if (!view || getHost() || !AeloOriginMotion::available() || LLFloater::sQuitting)
    {
        mAeloArrival = {};
        return;
    }
    auto feel = AeloOriginMotion::configuredFeel(AeloAppearance::tokens.reduceMotion);
    if (kind != AeloWindowMotion::Kind::Morph && !feel.still &&
        AeloOriginMotion::haunt.animated() && spiritWindow(*this))
    {
        // Wisp pulls the title rail up. The native pose drives all hit testing.
        feel.open = llclamp(feel.open * .66f, 10.f, 28.f);
        feel.depth = llmax(feel.depth, .13f);
        feel.travel = llmax(feel.travel, 48.f);
        AeloOriginMotion::haunt.pulling = LLView::getHandle();
        AeloOriginMotion::haunt.flight = AeloWindowMotion::clock.frame;
    }
    const bool splinters = kind == AeloWindowMotion::Kind::Arrive && !feel.still && voidSplinters(*this);
    if (splinters)
    {
        // It stands where it belongs from the first frame; only its pieces move.
        feel.open = LLFrameTimer::getElapsedSeconds() - AeloVoidShare::gave < 2.5 ? 5.f : 9.f;
        feel.depth = feel.travel = feel.bend = 0.f;
    }
    if (kind == AeloWindowMotion::Kind::Arrive && !feel.still && paradoxTears(*this))
    {
        feel.open = 8.5f;
        feel.depth = feel.travel = feel.bend = 0.f;
    }
    // The Genie style pours every window out of its button, not only restored ones.
    if (kind == AeloWindowMotion::Kind::Arrive && feel.bend > 0.f) kind = AeloWindowMotion::Kind::Launch;
    AeloWindowMotion::Drive drive;
    if (kind == AeloWindowMotion::Kind::Morph || !AeloMotionRender::recall(*this, mInstanceName, drive))
        drive.begin(0.f, 1.f, feel.open);
    mAeloArrival = {drive, feel, kind, {}, 0, true};
    dirtyRect();
}

// Leaves a picture behind that fades away. The window itself can go at once.
bool LLFloater::aeloLeave(AeloWindowMotion::Kind kind, const AeloOriginMotion::Anchor& anchor)
{
    if (!getVisible() || isMinimized() || !dynamic_cast<LLFloaterView*>(getParent())) return false;
    const auto& arrival = mAeloArrival;
    const bool dissolve = kind == AeloWindowMotion::Kind::Arrive &&
        AeloOriginMotion::haunt.animated() && spiritWindow(*this);
    const bool splinters = (kind == AeloWindowMotion::Kind::Arrive || AeloVoidShare::pulling) && voidSplinters(*this);
    const bool tears = (kind == AeloWindowMotion::Kind::Arrive || AeloParadoxShare::chord.on) && paradoxTears(*this);
    auto origin = anchor;
    if (kind == AeloWindowMotion::Kind::Arrive && !splinters && !tears)
    {
        // Back the way it came, when that is still on screen.
        if (const auto* source = mAeloOrigin.view.get(); source && source->isInVisibleChain()) origin = mAeloOrigin;
        if (AeloOriginMotion::configuredFeel(AeloAppearance::tokens.reduceMotion).bend > 0.f && !origin.bounds().isEmpty())
            kind = AeloWindowMotion::Kind::Launch;
    }
    LLRect picture = standing(calcScreenRect(), aeloWindowScale());
    picture.stretch(llmax(16, S32(AeloNativePremium::windowOutset(AurexaGlass::premiumStyle()))));
    return AeloMotionRender::leave(*this, mInstanceName, picture, origin, kind,
        arrival.active ? &arrival.drive : nullptr, dissolve, aeloWindowScale(), splinters, tears);
}

// virtual
bool LLFloater::handleRightMouseDown(S32 x, S32 y, MASK mask)
{
    bool was_minimized = mMinimized;
    bringToFront( x, y );
    if (!was_minimized && (mAeloScaleGrip || (!mAurexaViewKey.empty() && supportsAurexaView())) &&
        y >= getRect().getHeight() - llmax(24, mHeaderHeight))
    {
        showAurexaViewMenu(x, y);
        return true;
    }
    return was_minimized || LLPanel::handleRightMouseDown( x, y, mask );
}

bool LLFloater::handleMiddleMouseDown(S32 x, S32 y, MASK mask)
{
    bringToFront( x, y );
    return LLPanel::handleMiddleMouseDown( x, y, mask );
}


// virtual
bool LLFloater::handleDoubleClick(S32 x, S32 y, MASK mask)
{
    bool was_minimized = mMinimized;
    setMinimized(false);
    return was_minimized || LLPanel::handleDoubleClick(x, y, mask);
}

// virtual
void LLFloater::bringToFront( S32 x, S32 y )
{
    if (getVisible() && pointInView(x, y))
    {
        LLMultiFloater* hostp = getHost();
        if (hostp)
        {
            hostp->showFloater(this);
        }
        else
        {
            LLFloaterView* parent = dynamic_cast<LLFloaterView*>( getParent() );
            if (parent)
            {
                parent->bringToFront(this, !getIsChrome());
            }
        }
    }
}

// virtual
void LLFloater::goneFromFront()
{
    if (mAutoClose)
    {
        closeFloater();
    }
}

// virtual
void LLFloater::setVisibleAndFrontmost(bool take_focus,const LLSD& key)
{
    LLUIUsage::instance().logFloater(getInstanceName());
    const auto arrive = [](LLFloater& window) {
        window.mAeloMinimizeTarget = {};
        if (!gFloaterView) return;
        window.mAeloOrigin = AeloOriginMotion::resolve(AeloAppearance::windowOrigin, window.mInstanceName,
            gFloaterView->calcScreenRect());
        window.aeloArrive(AeloWindowMotion::Kind::Arrive);
    };
    LLMultiFloater* hostp = getHost();
    if (hostp)
    {
        if (!hostp->getVisible()) arrive(*hostp);
        hostp->setVisible(true);
        hostp->setFrontmost(take_focus);
    }
    else
    {
        if (!getVisible()) arrive(*this);
        setVisible(true);
        setFrontmost(take_focus);
    }
}

void LLFloater::setFrontmost(bool take_focus, bool restore)
{
    LLMultiFloater* hostp = getHost();
    if (hostp)
    {
        // this will bring the host floater to the front and select
        // the appropriate panel
        hostp->showFloater(this);
    }
    else
    {
        // there are more than one floater view
        // so we need to query our parent directly
        LLFloaterView * parent = dynamic_cast<LLFloaterView*>( getParent() );
        if (parent)
        {
            parent->bringToFront(this, take_focus, restore);
        }

        // Make sure to set the appropriate transparency type (STORM-732).
        updateTransparency(hasFocus() || getIsChrome() ? TT_ACTIVE : TT_INACTIVE);
    }
}

void LLFloater::setCanDock(bool b)
{
    if(b != mCanDock)
    {
        mCanDock = b;
        if(mCanDock)
        {
            mButtonsEnabled[BUTTON_DOCK] = !mDocked;
        }
        else
        {
            mButtonsEnabled[BUTTON_DOCK] = false;
        }
    }
    updateTitleButtons();
}

void LLFloater::setDocked(bool docked, bool pop_on_undock)
{
    if(docked != mDocked && mCanDock)
    {
        if (docked) restoreDesktopZoom();
        mDocked = docked;
        mButtonsEnabled[BUTTON_DOCK] = !mDocked;

        if (mDocked)
        {
            setMinimized(false);
            mPositioning = LLFloaterEnums::POSITIONING_RELATIVE;
        }

        refreshScaleGrip(false);
        updateTitleButtons();

        storeDockStateControl();
    }

}

// static
void LLFloater::onClickMinimize(LLFloater* self)
{
    if (!self)
        return;
    self->setMinimized( !self->isMinimized() );
}

LLRect LLFloater::desktopZoomBounds() const
{
    // Some fixed layouts expose a scale handle, and some floaters permit
    // resizing on just one axis. Neither can fill an arbitrary workspace.
    if (!gFloaterView || getParent() != gFloaterView || isMinimized() || isDocked() ||
        mHostHandle.get() || !mResizable || mAeloFixedLayout || mAeloScaleGrip ||
        !mResizeBar[LLResizeBar::RIGHT] || !mResizeBar[LLResizeBar::RIGHT]->getEnabled() ||
        !mResizeBar[LLResizeBar::BOTTOM] || !mResizeBar[LLResizeBar::BOTTOM]->getEnabled())
        return LLRect();

    LLRect area = gFloaterView->getSnapRect();
    area.stretch(-8);
    if (desktopWorkspace) area.intersectWith(desktopWorkspace(area));
    if (area.getWidth() < mMinWidth || area.getHeight() < mMinHeight) return LLRect();
    return area;
}

void LLFloater::restoreDesktopZoom()
{
    if (!desktopZoomed()) return;
    LLRect target = mDesktopRestore;
    if (gFloaterView && getParent() == gFloaterView)
    {
        // A monitor or UI scale change may have moved the old title offscreen.
        const LLRect area = gFloaterView->getSnapRect();
        if (area.notEmpty())
        {
            const S32 w = llmax(mMinWidth, llmin(target.getWidth(), area.getWidth()));
            const S32 h = llmax(mMinHeight, llmin(target.getHeight(), area.getHeight()));
            target.setLeftTopAndSize(llclamp(target.mLeft, area.mLeft, llmax(area.mLeft, area.mRight - w)),
                llclamp(target.mTop, llmin(area.mTop, area.mBottom + h), area.mTop), w, h);
        }
    }
    if (isMinimized()) mExpandedRect = target;
    else setShape(target);
    mDesktopRestore = LLRect();
}

void LLFloater::onClickZoom(LLFloater* self)
{
    if (!self || !self->hasDesktopCaption() || !AurexaGlass::standard() || !AeloStandard::mac() ||
        !self->mButtonsEnabled[BUTTON_ZOOM]) return;
    self->finishOriginOpening();
    if (self->desktopZoomed())
    {
        self->restoreDesktopZoom();
        return;
    }
    const LLRect target = self->desktopZoomBounds();
    if (target.isEmpty() || target == self->getRect()) return;
    self->mDesktopRestore = self->getRect();
    self->setShape(target);
}

void LLFloater::onClickTearOff(LLFloater* self)
{
    if (!self)
        return;
    S32 floater_header_size = self->mHeaderHeight;
    LLMultiFloater* host_floater = self->getHost();
    if (host_floater) //Tear off
    {
        LLRect new_rect;
        host_floater->removeFloater(self);
        // reparent to floater view
        gFloaterView->addChild(self);

        self->openFloater(self->getKey());
        if (self->mSaveRect && !self->mRectControl.empty())
        {
            self->applyRectControl();
        }
        else
        {   // only force position for floaters that don't have that data saved
            new_rect.setLeftTopAndSize(host_floater->getRect().mLeft + 5, host_floater->getRect().mTop - floater_header_size - 5, self->getRect().getWidth(), self->getRect().getHeight());
            self->setRect(new_rect);
        }
        gFloaterView->adjustToFitScreen(self, false);
        // give focus to new window to keep continuity for the user
        self->setFocus(true);
        self->setTornOff(true);
    }
    else  //Attach to parent.
    {
        LLMultiFloater* new_host = (LLMultiFloater*)self->mLastHostHandle.get();
        if (new_host)
        {
            if (self->mSaveRect)
            {
                LLRect screen_rect = self->calcScreenRect();
                self->mPosition = LLCoordGL(screen_rect.getCenterX(), screen_rect.getCenterY()).convert();
                self->storeRectControl();
            }
            self->setMinimized(false); // to reenable minimize button if it was minimized
            new_host->showFloater(self);
            // make sure host is visible
            new_host->openFloater(new_host->getKey());
        }
        self->setTornOff(false);
    }
    self->updateTitleButtons();
    self->setOpenPositioning(LLFloaterEnums::POSITIONING_RELATIVE);
}

// static
void LLFloater::onClickDock(LLFloater* self)
{
    if(self && self->mCanDock)
    {
        self->setDocked(!self->mDocked, true);
    }
}

// static
void LLFloater::onClickHelp( LLFloater* self )
{
    if (self && LLUI::getInstance()->mHelpImpl)
    {
        // find the current help context for this floater
        std::string help_topic;
        if (self->findHelpTopic(help_topic))
        {
            LLUI::getInstance()->mHelpImpl->showTopic(help_topic);
        }
    }
}

void LLFloater::initRectControl()
{
    // save_rect and save_visibility only apply to registered floaters
    if (mSaveRect)
    {
        std::string ctrl_name = getControlName(mInstanceName, mKey);
        mRectControl = LLFloaterReg::declareRectControl(ctrl_name);
        mPosXControl = LLFloaterReg::declarePosXControl(ctrl_name);
        mPosYControl = LLFloaterReg::declarePosYControl(ctrl_name);
    }
}

// static
void LLFloater::closeFrontmostFloater()
{
    LLFloater* floater_to_close = gFloaterView->getFrontmostClosableFloater();
    if(floater_to_close)
    {
        floater_to_close->closeFloater();
    }

    // if nothing took focus after closing focused floater
    // give it to next floater (to allow closing multiple windows via keyboard in rapid succession)
    if (gFocusMgr.getKeyboardFocus() == NULL)
    {
        // HACK: use gFloaterView directly in case we are using Ctrl-W to close snapshot window
        // which sits in gSnapshotFloaterView, and needs to pass focus on to normal floater view
        gFloaterView->focusFrontFloater();
    }
}


// static
void LLFloater::onClickClose(LLFloater* self)
{
    if (!self) return;
    const auto source = self->mAeloOrigin.view;
    const bool returnFocus = AeloOriginMotion::enabled() && self->hasFocus();
    self->onClickCloseBtn();
    // Keyboard focus goes back to the button that opened the window.
    if (returnFocus && !gFocusMgr.getKeyboardFocus())
        if (auto* control = dynamic_cast<LLUICtrl*>(source.get());
            control && control->isInVisibleChain() && control->getEnabled()) control->setFocus(true);
}

// static
void LLFloater::onClickClose(LLFloater* self, bool app_quitting)
{
    if (!self)
        return;
    self->onClickCloseBtn(app_quitting);
}

void LLFloater::onClickCloseBtn(bool app_quitting)
{
    closeFloater(false);
}


bool LLFloater::hasDesktopCaption() const
{
    return mAeloTitleLayout >= 0 && (mAeloTitleLayout & DESKTOP_TITLE_LAYOUT);
}

bool LLFloater::captionButtonsHighlighted() const
{
    for (const auto* button : mButtons)
        if (button && button->getVisible() && (button->isHighlighted() || button->hasFocus())) return true;
    return false;
}

bool LLFloater::hasIllustratedFrame() const
{
    return (AeloAtelier::active || AeloEditorial::active || AeloCrafted::enabled() || AeloReference::enabled()) &&
        !isMinimized() && !getIsChrome() && !mDragOnLeft && !mHostHandle.get() && !getCurrentTitle().empty();
}

F32 LLFloater::artworkFrameScale() const
{
    const S32 illustratedHeight=AeloAtelier::active?AeloNativePremium::Atelier::titleHeight:AeloReference::enabled()?AeloReference::windowHeader:
        AeloCrafted::enabled()?AeloCrafted::windowHeader(AeloCrafted::active):80;
    return llclamp(F32(mHeaderHeight)/F32(illustratedHeight),.18f,1.f);
}

bool LLFloater::hasArtworkHeader() const
{
    // A workspace can already reserve a full-height title bar in XUI.
    // Keep its native title in the painted well when no extra height was added.
    return mAeloArtworkHeaderExtra > 0 ||
        (getRect().getWidth() >= 300 && getRect().getHeight() >= 240 && hasIllustratedFrame() && artworkFrameScale() >= 1.f);
}

void LLFloater::updateArtworkHeader(bool eligible)
{
    const S32 base=mHeaderHeight-mAeloArtworkHeaderExtra;
    const S32 desired=AeloAtelier::active?(eligible?llmax(0,AeloNativePremium::Atelier::titleHeight-base):0):
        AeloReference::enabled()?AeloReference::headerExtra(base,eligible):AeloCrafted::enabled()?AeloCrafted::headerExtra(AeloCrafted::active,base,eligible):AeloEditorial::headerExtra(base,eligible);
    const S32 delta=desired-mAeloArtworkHeaderExtra;
    if(!delta)return;
    const LLRect outer=getRect();
    const LLView* screen=getParent();
    const auto fit=AeloFramePolicy::fitHeader(outer.getHeight(),mAeloArtworkGrowth,mAeloArtworkHeaderExtra,desired,
        mMinHeight,mResizable,screen?llmax(outer.getHeight(),screen->getRect().getHeight()):S32_MAX);
    mHeaderHeight+=delta;mAeloArtworkHeaderExtra=desired;mAeloArtworkGrowth=fit.growth;
    // Grow the coordinate space without moving widgets, then reshape to the
    // fitted bounds. The bottom edge stays put, which is what gets saved, so a
    // window neither loses its last rows nor creeps each time it opens.
    LLRect expanded(outer);expanded.mTop+=delta;setRect(expanded);
    reshape(outer.getWidth(),fit.height);
    setResizeLimits(mMinWidth,mMinHeight);
    if(screen&&fit.height>outer.getHeight()&&getRect().mTop>screen->getRect().getHeight())
        translate(0,llmax(screen->getRect().getHeight()-getRect().mTop,outer.getHeight()-fit.height));
    updateTitleButtons();
}

void LLFloater::draw()
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    LL_PROFILE_ZONE_TEXT(getTitle().c_str(), getTitle().length());

    // Restore before another theme measures and grows its own title artwork.
    if (desktopZoomed() && !(AeloStandard::mac() && AurexaGlass::standard())) restoreDesktopZoom();

    static LLUICachedControl<S32> sharedScale("AurexaPanelScaleAll", 100);
    if (!isMinimized() && supportsAurexaView() &&
        (mAurexaViewKey.empty() || (mAurexaDisplayRevision != aurexaDisplay().revision && !gFocusMgr.childHasMouseCapture(this))))
    {
        if (restoreAurexaView() && gFloaterView)
            gFloaterView->adjustToFitScreen(this, false, true);
    }
    if (!mAurexaViewKey.empty() && !supportsAurexaView() && !isMinimized()) applyRectControl();
    if (!mAurexaViewKey.empty() && supportsAurexaView() &&
        mAurexaEffectiveScale != llclamp(mAurexaViewPercent * S32(sharedScale) / 10000.f, .60f, 1.50f))
        updateAurexaViewScale(true);

    const bool illustratedFrame=hasIllustratedFrame();
    if(!isMinimized()&&!gFocusMgr.childHasMouseCapture(this))
        updateArtworkHeader(illustratedFrame&&getRect().getWidth()>=300&&getRect().getHeight()>=240);

    static LLUICachedControl<bool> orbit("RPTopBarEnabled", false);
    static LLUICachedControl<F32> chatOpacity("AurexaChatWindowOpacity", 1.f);
    const bool chat = mInstanceName == "im_container" || mInstanceName == "aurexa_nearby" ||
        mInstanceName == "nearby_chat" || mInstanceName == "impanel";
    const F32 alpha = getCurrentTransparency() * (orbit && chat ? llclamp(F32(chatOpacity), 0.f, 1.f) : 1.f)
        * (AeloOriginMotion::drawing ? getDrawContext().mAlpha : 1.f);
    const auto nativeStyle = AurexaGlass::premiumStyle();
    const bool isoline = AeloNativePremium::isSignature(nativeStyle) && AurexaGlass::enabled(this);
    // Host tabs and custom headers own their button geometry. Only adapt
    // windows that actually display the standard draggable caption.
    const bool desktop = (AeloStandard::mac() || AeloStandard::win()) && AurexaGlass::standard() &&
        !getIsChrome() && !mDragOnLeft && mButtonScale == 1.f && mHeaderHeight >= 18 &&
        isBackgroundVisible() && mDragHandle && mDragHandle->getVisible() &&
        AurexaGlass::enabled(this) && !AurexaGlass::loginView(this);
    const auto* label = desktop ? mDragHandle->findChildView("Drag Handle Title", false) : nullptr;
    const bool desktopCaption = desktop && (isMinimized() || (!mTitle.empty() && label && label->getVisible()));
    const bool lights = desktopCaption && AeloStandard::mac() && !isMinimized() && !isDocked() &&
        !mAutoClose && !isDependent() && !mHostHandle.get() && getParent() == gFloaterView &&
        (mCanClose || mCanMinimize) && !dynamic_cast<LLModalDialog*>(this);
    const LLRect workspace = lights ? desktopZoomBounds() : LLRect();
    if (desktopZoomed() && !isMinimized())
    {
        if (workspace.isEmpty()) restoreDesktopZoom();
        else if (workspace != getRect() && !gFocusMgr.childHasMouseCapture(this)) setShape(workspace);
    }
    const bool canZoom = lights && (desktopZoomed() || (workspace.notEmpty() && workspace != getRect()));
    const S32 titleLayout = (AurexaGlass::leftWindowControls() ? 1 : 0) + ((desktopCaption ? AeloStandard::mac() : AurexaGlass::macOS()) ? 2 : 0) +
        (desktopCaption ? DESKTOP_TITLE_LAYOUT : 0) +
        (lights ? DESKTOP_LIGHTS : 0) + (canZoom ? DESKTOP_ZOOM_AVAILABLE : 0) + (desktopZoomed() ? DESKTOP_ZOOMED : 0) +
        (AeloPixelBlush::active ? 4 : 0) + (hasArtworkHeader() ? 8 : 0) + (AeloReference::active?(AeloReference::active->kind+1)*16:0) +
        (AeloAtelier::active ? 65536*(1+S32(AeloAtelier::active-AeloAtelier::profiles.data())) : 0) +
        (illustratedFrame ? 512 : 0) + (isoline ? ISOLINE_TITLE_LAYOUT : 0) +
        (isoline && AeloNativePremium::isMeridian(nativeStyle) ? MERIDIAN_TITLE_LAYOUT : 0);
    if (titleLayout != mAeloTitleLayout)
    {
        mAeloTitleLayout = titleLayout;
        updateTitleButtons();
    }

    // draw background
    if( isBackgroundVisible() && alpha > 0.f )
    {
        if (isoline)
        {
            if (!isMinimized())
                AeloStandard::shadow(getLocalRect(), 10.f, alpha * (isFrontmost() || hasFocus() ? 1.f : .75f));
        }
        else if (AurexaGlass::standard() && AurexaGlass::enabled(this) && !AurexaGlass::loginView(this))
        {
            // Mac samples the world inside the frame, so its outer shadow
            // stays separate from the translucent title area.
            if (!AeloStandard::clearGlass() && !isMinimized())
                AeloStandard::shadow(getLocalRect(), AeloStandard::look.radius, alpha * (isFrontmost() || hasFocus() ? 1.f : .75f));
        }
        else drawShadow(this);

        S32 left = LLPANEL_BORDER_WIDTH;
        S32 top = getRect().getHeight() - LLPANEL_BORDER_WIDTH;
        S32 right = getRect().getWidth() - LLPANEL_BORDER_WIDTH;
        S32 bottom = LLPANEL_BORDER_WIDTH;

        LLUIImage* image = NULL;
        LLColor4 color;
        LLColor4 overlay_color;
        if (isBackgroundOpaque())
        {
            // NOTE: image may not be set
            image = getBackgroundImage();
            color = getBackgroundColor();
            overlay_color = getBackgroundImageOverlay();
        }
        else
        {
            image = getTransparentImage();
            color = getTransparentColor();
            overlay_color = getTransparentImageOverlay();
        }

        AeloCrafted::titleGrowth=0.f;
        if (AeloCrafted::active==AeloCrafted::Theme::SampleRoom && mDragHandle && hasArtworkHeader())
            if (const auto* title=mDragHandle->findChildView("Drag Handle Title",false))
            {
                const F32 scale=AeloCrafted::windowScale(AeloCrafted::active,F32(getRect().getWidth()),F32(getRect().getHeight()));
                AeloCrafted::titleGrowth=llmax(0.f,F32(title->getRect().mRight)-AeloCrafted::TitleLabel::right*scale);
            }
        if (AurexaGlass::enabled(this) &&
            (AeloNativePremium::Atelier::window(getLocalRect(),alpha,hasArtworkHeader()?mHeaderHeight:0,AurexaGlass::leftWindowControls())||
            AeloNativePremium::editorialWindow(getLocalRect(),alpha,chat,illustratedFrame,illustratedFrame?artworkFrameScale():1.f)||
            AurexaGlass::packSurface(AurexaGlass::PackSurface::Window, getLocalRect(), alpha,
                                      nativeStyle != "seam" || isFrontmost() || hasFocus())))
        {
            if (isoline)
            {
                // The caption is a small horizon: the title in its sky, the
                // window's buttons on its hill. Floating HUD controls and
                // windows with no title have no strip to divide.
                if (!getIsChrome() && !mDragOnLeft && !getCurrentTitle().empty() && mHeaderHeight > 0)
                {
                    const S32 wide = getRect().getWidth();
                    S32 first = wide, last = 0;
                    for (const auto* each : mButtons)
                        if (each && each->getVisible() && each->getRect().getWidth() > 0)
                        {
                            first = llmin(first, each->getRect().mLeft);
                            last = llmax(last, each->getRect().mRight);
                        }
                    const bool leftward = AurexaGlass::leftWindowControls();
                    const S32 words = leftward && last > 0 ? llmax(14, last + 8) : 14;
                    const S32 keys = leftward || last <= 0 ? wide - 34 : first;
                    const auto* titleFace = AeloNativePremium::isMeridian(nativeStyle) ?
                        AeloNativePremium::Meridian::titleFace(llmin(mHeaderHeight, getRect().getHeight())) :
                        LLFontGL::getFontSansSerifBold();
                    const S32 title = titleFace->getWidth(getCurrentTitle());
                    AeloNativePremium::Isoline::horizon(this, getLocalRect(), llmin(mHeaderHeight, getRect().getHeight()), F32(words),
                        F32(llmin(words + title, keys - 8)), F32(keys), isFrontmost() || hasFocus(),
                        AeloNativePremium::Isoline::paper(nativeStyle), alpha);
                }
            }
            // Keep the title clear of bright highlights in a theme's window frame.
            else if (!AeloAtelier::active && !getIsChrome() && !getCurrentTitle().empty() && !AeloPixelBlush::active && !AeloEditorial::active && !AeloCrafted::enabled() && !AeloReference::enabled())
            {
                // Native artwork is not a remote HUD pack: its packSurfaceColor
                // may still be black from startup or the previous theme.
                const bool nativeTheme=AeloNativePremium::find(AurexaGlass::premiumStyle())!=nullptr;
                LLColor4 rail=nativeTheme?AeloAppearance::tokens.surface:AurexaGlass::packSurfaceColor;
                rail.mV[3]=1.f;
                // A plate sized to the title only. A full-width rail painted
                // over the frame's top edge and corners, so the border looked
                // like it started below the title, inside the window.
                const S32 height=getRect().getHeight();
                const S32 titleLeft=14, pad=AeloSpacing::sm;
                const S32 titleWidth=LLFontGL::getFontSansSerifBold()->getWidth(getCurrentTitle());
                const S32 plateRight=llmin(right-AeloSpacing::xl-40, titleLeft+titleWidth+pad);
                if (plateRight>titleLeft)
                    AurexaProfileDraw::rounded(LLRect(titleLeft-pad, height-AeloSpacing::xs,
                        plateRight, llmax(bottom, height-mHeaderHeight+2)), F32(AeloSpacing::radiusSmall+2),
                        rail % alpha, rail % alpha);
            }
        }
        else if (AeloAppearance::enabled() && AurexaGlass::enabled(this))
        {
            AeloAppearance::surface(getLocalRect(), dynamic_cast<LLModalDialog*>(this)
                ? AeloAppearance::Material::Sheet : AeloAppearance::Material::Window, alpha, hasFocus());
            if (!getIsChrome() && !getCurrentTitle().empty() && getRect().getWidth() > 44)
            {
                const S32 y = getRect().getHeight() - AeloSpacing::headerHeight;
                const auto ink = AeloAppearance::tokens.edge % (alpha * (hasFocus() ? .45f : .22f));
                gl_rect_2d(AeloSpacing::md, y, getRect().getWidth() - AeloSpacing::md, y-1, ink);
            }
        }
        else if (AurexaGlass::standard() && AurexaGlass::enabled(this) && !AurexaGlass::loginView(this))
        {
            const bool titled = !getIsChrome() && !getCurrentTitle().empty();
            // The theme's picture sits just before the window's buttons, and only
            // where the title leaves it room.
            S32 charm = getRect().getWidth() - 10;
            if (titled && !isMinimized() && !desktopCaption)
            {
                if (!AurexaGlass::leftWindowControls())
                    for (const auto* each : mButtons)
                        if (each && each->getVisible()) charm = llmin(charm, each->getRect().mLeft - 6);
                const S32 start = AurexaGlass::leftWindowControls() ? 84 : 18;
                if (charm - 42 < start + LLFontGL::getFontSansSerifBold()->getWidth(getCurrentTitle())) charm = 0;
            }
            else charm = 0;
            AeloStandard::window(getLocalRect(), alpha, AeloStandard::look.radius, hasFocus(), titled ? mHeaderHeight : 0, charm,
                AeloStandard::look, this);
        }
        else if (AurexaGlass::enabled(this))
        {
            const bool shaped = AurexaGlass::buttonStylesEnabled() && !AurexaGlass::loginView(this);
            if (shaped)
                AurexaGlass::buttonChrome(getLocalRect(), alpha, false, false, hasFocus(), 0.f, true);
            else if (orbit) AurexaGlass::orbitPanel(getLocalRect(), alpha, 10.f, hasFocus());
            else AurexaGlass::draw(getLocalRect(), alpha);
            const auto style = AurexaGlass::drawPackSurface ? std::string{} : AurexaGlass::artStyle();
            if (!style.empty()) {
                static LLUICachedControl<bool> motion("AurexaPremiumMotion",true);
                static LLUICachedControl<bool> reduced("AurexaReducedMotion",false);
                const bool retainArtwork = shaped && style != "contact_sheet" &&
                    getRect().getWidth() >= 240 && getRect().getHeight() >= 130;
                AurexaPremium::frame(style,getLocalRect(),F32(LLFrameTimer::getElapsedSeconds()),motion&&!reduced,
                    alpha*(retainArtwork ? .66f : 1.f),false,retainArtwork);
            }
            // A quiet header rail separates native window controls from content.
            if (!getIsChrome() && !getCurrentTitle().empty())
            {
                LLColor4 rail=LLUIColorTable::instance().getColor("AurexaMuted").get();
                rail.mV[3]=alpha*.18f;
                const S32 y=getRect().getHeight()-AeloSpacing::headerHeight;
                gl_rect_2d(AeloSpacing::md,y,getRect().getWidth()-AeloSpacing::md,y-1,rail);
            }
        }
        else if (image)
        {
            // We're using images for this floater's backgrounds
            image->draw(getLocalRect(), overlay_color % alpha);
        }
        else
        {
            // We're not using images, use old-school flat colors
            gl_rect_2d( left, top, right, bottom, color % alpha );

            // draw highlight on title bar to indicate focus.  RDW
            if(hasFocus()
                && !getIsChrome()
                && !getCurrentTitle().empty())
            {
                static LLUIColor titlebar_focus_color = LLUIColorTable::instance().getColor("TitleBarFocusColor");

                const LLFontGL* font = LLFontGL::getFontSansSerif();
                LLRect r = getRect();
                gl_rect_2d_offset_local(0, r.getHeight(), r.getWidth(), r.getHeight() - font->getLineHeight() - 1,
                    titlebar_focus_color % alpha, 0, true);
            }
        }
    }

    LLPanel::updateDefaultBtn();

    if (isMinimized())
    {
        for (S32 i = 0; i < BUTTON_COUNT; i++)
        {
            drawChild(mButtons[i]);
        }
        drawChild(mDragHandle, 0, 0, true);
    }
    else
    {
        // don't call LLPanel::draw() since we've implemented custom background rendering
        drawFloaterContent();
        LLView::draw();
    }

    // update tearoff button for torn off floaters
    // when last host goes away
    if (mCanTearOff && !getHost())
    {
        LLFloater* old_host = mLastHostHandle.get();
        if (!old_host)
        {
            setCanTearOff(false);
        }
    }
}

void    LLFloater::drawShadow(LLPanel* panel)
{
    S32 left = LLPANEL_BORDER_WIDTH;
    S32 top = panel->getRect().getHeight() - LLPANEL_BORDER_WIDTH;
    S32 right = panel->getRect().getWidth() - LLPANEL_BORDER_WIDTH;
    S32 bottom = LLPANEL_BORDER_WIDTH;

    static LLUIColor shadow_color_cached = LLUIColorTable::instance().getColor("ColorDropShadow");
    LLColor4 shadow_color = shadow_color_cached;
    F32 shadow_offset = (F32)DROP_SHADOW_FLOATER;

    if (!panel->isBackgroundOpaque())
    {
        shadow_offset *= 0.2f;
        shadow_color.mV[VALPHA] *= 0.5f;
    }
    gl_drop_shadow(left, top, right, bottom,
        shadow_color % (getCurrentTransparency() * (AeloOriginMotion::drawing ? getDrawContext().mAlpha : 1.f)),
        ll_round(shadow_offset));
}

void LLFloater::updateTransparency(LLView* view, ETypeTransparency transparency_type)
{
    if (!view) return;
    child_list_t children = *view->getChildList();
    child_list_t::iterator it = children.begin();

    LLUICtrl* ctrl = dynamic_cast<LLUICtrl*>(view);
    if (ctrl)
    {
        ctrl->setTransparencyType(transparency_type);
    }

    for(; it != children.end(); ++it)
    {
        updateTransparency(*it, transparency_type);
    }
}

void LLFloater::updateTransparency(ETypeTransparency transparency_type)
{
    updateTransparency(this, transparency_type);
}

void    LLFloater::setCanMinimize(bool can_minimize)
{
    // if removing minimize/restore button programmatically,
    // go ahead and unminimize floater
    mCanMinimize = can_minimize;
    if (!can_minimize)
    {
        setMinimized(false);
    }

    mButtonsEnabled[BUTTON_MINIMIZE] = can_minimize && !isMinimized();
    mButtonsEnabled[BUTTON_RESTORE]  = can_minimize &&  isMinimized();

    updateTitleButtons();
}

void    LLFloater::setCanClose(bool can_close)
{
    mCanClose = can_close;
    mButtonsEnabled[BUTTON_CLOSE] = can_close;

    updateTitleButtons();
}

void    LLFloater::setCanTearOff(bool can_tear_off)
{
    mCanTearOff = can_tear_off;
    mButtonsEnabled[BUTTON_TEAR_OFF] = mCanTearOff && !mHostHandle.isDead();

    updateTitleButtons();
}


void LLFloater::setCanResize(bool can_resize)
{
    mResizable = can_resize;
    enableResizeCtrls(can_resize);
}

void LLFloater::setCanDrag(bool can_drag)
{
    // if we delete drag handle, we no longer have access to the floater's title
    // so just enable/disable it
    if (!can_drag && mDragHandle->getEnabled())
    {
        mDragHandle->setEnabled(false);
    }
    else if (can_drag && !mDragHandle->getEnabled())
    {
        mDragHandle->setEnabled(true);
    }
}

bool LLFloater::getCanDrag() const
{
    return mDragHandle->getEnabled();
}


void LLFloater::updateTitleButtons()
{
    static LLUICachedControl<S32> floater_close_box_size ("UIFloaterCloseBoxSize", 0);
    static LLUICachedControl<S32> close_box_from_top ("UICloseBoxFromTop", 0);
    const S32 caption = llmin(mHeaderHeight, getRect().getHeight());
    const bool isoline = caption >= 18 && !getIsChrome() &&
        AeloNativePremium::isSignature(AurexaGlass::premiumStyle()) && AurexaGlass::enabled(this);
    const bool desktop = hasDesktopCaption() && caption >= 18;
    const bool mac = desktop && AeloStandard::mac();
    const bool lights = mac && (mAeloTitleLayout & DESKTOP_LIGHTS) && !isMinimized() &&
        !isDocked() && !mHostHandle.get();
    mButtonsEnabled[BUTTON_ZOOM] = lights && (mAeloTitleLayout & DESKTOP_ZOOM_AVAILABLE);
    const auto lamp = [lights](S32 i)
    {
        return lights && (i == BUTTON_CLOSE || i == BUTTON_MINIMIZE || i == BUTTON_ZOOM);
    };
    const S32 inset = mac ? 6 : 2;
    S32 cell = mac ? 20 : llmin(40, caption * 3 / 2);
    S32 circleSide = llmin(24, caption - 2);
    if (isoline || desktop)
    {
        // Leave room for every action on compact and minimized windows.
        S32 count = 0;
        for (S32 i = 0; i < BUTTON_COUNT; ++i)
            if (mButtons[i] && (mButtonsEnabled[i] || lamp(i) || (i == BUTTON_CLOSE && mButtonScale != 1.f))) ++count;
        if (count && desktop)
        {
            // Keep all real actions reachable and leave room for an ellipsis.
            const S32 available = getRect().getWidth() - 2 * inset;
            const S32 reserved = llclamp(available - count * 18, 0, 60);
            cell = llclamp((available - reserved) / count, 1, cell);
        }
        else if (count) circleSide = llmin(circleSide, llmax(1, (getRect().getWidth() - 10) / count - 2));
    }
    LLRect buttons_rect;
    S32 button_count = 0;
    for (S32 i = 0; i < BUTTON_COUNT; i++)
    {
        if (!mButtons[i])
        {
            continue;
        }

        bool enabled = mButtonsEnabled[i];
        if (i == BUTTON_HELP)
        {
            // don't show the help button if the floater is minimized
            // or if it is a docked tear-off floater
            if (isMinimized() || (mButtonsEnabled[BUTTON_TEAR_OFF] && ! mTornOff))
            {
                enabled = false;
            }
        }
        if (i == BUTTON_CLOSE && mButtonScale != 1.f)
        {
            //*HACK: always render close button for hosted floaters so
            //that users don't accidentally hit the button when
            //closing multiple windows in the chatterbox
            enabled = true;
        }

        mButtons[i]->setEnabled(enabled);
        if (i == BUTTON_ZOOM && lights)
            mButtons[i]->setToolTip(LLStringExplicit(!enabled ? "Zoom unavailable" :
                desktopZoomed() ? "Restore previous size" : "Zoom to fit"));

        if (enabled || lamp(i))
        {
            button_count++;

            LLRect btn_rect;
            if (mDragOnLeft)
            {
                btn_rect.setLeftTopAndSize(
                    LLPANEL_BORDER_WIDTH,
                    getRect().getHeight() - close_box_from_top - (floater_close_box_size + 1) * button_count,
                    ll_round((F32)floater_close_box_size * mButtonScale),
                    ll_round((F32)floater_close_box_size * mButtonScale));
            }
            else if (desktop)
            {
                const S32 offset = inset + cell * (button_count - 1);
                const S32 x = mac || AurexaGlass::leftWindowControls() ? offset : getRect().getWidth() - offset - cell;
                const S32 h = mac ? llmin(20, caption - 2) : caption - 2;
                btn_rect.setLeftTopAndSize(x, getRect().getHeight() - (caption - h) / 2, cell, h);
            }
            else if (isoline)
            {
                // The hit area follows the circle on both sides of the window.
                const S32 side = circleSide;
                const S32 offset = 6 + (side + 2) * (button_count - 1);
                const S32 x = AurexaGlass::leftWindowControls() ? offset : getRect().getWidth() - offset - side;
                btn_rect.setLeftTopAndSize(x, getRect().getHeight() - (caption - side) / 2, side, side);
            }
            else
            {
                const bool left = AurexaGlass::leftWindowControls();
                btn_rect.setLeftTopAndSize(
                    left ? LLPANEL_BORDER_WIDTH + (floater_close_box_size + 1) * (button_count - 1)
                         : getRect().getWidth() - LLPANEL_BORDER_WIDTH - (floater_close_box_size + 1) * button_count,
                    getRect().getHeight() - close_box_from_top - (hasArtworkHeader()?(AeloCrafted::enabled()||AeloReference::enabled()?8:16):0),
                    ll_round((F32)floater_close_box_size * mButtonScale),
                    ll_round((F32)floater_close_box_size * mButtonScale));
            }

            // first time here, init 'buttons_rect'
            if(1 == button_count)
            {
                buttons_rect = btn_rect;
            }
            else
            {
                // if mDragOnLeft=true then buttons are on top-left side vertically aligned
                // title is not displayed in this case, calculating 'buttons_rect' for future use
                buttons_rect.unionWith(btn_rect);
            }
            mButtons[i]->setRect(btn_rect);
            mButtons[i]->setVisible(true);
            // the restore button should have a tab stop so that it takes action when you Ctrl-Tab to a minimized floater
            mButtons[i]->setTabStop(i == BUTTON_RESTORE);
        }
        else
        {
            mButtons[i]->setVisible(false);
        }
    }
    if (mDragHandle)
    {
        localRectToOtherView(buttons_rect, &buttons_rect, mDragHandle);
        mDragHandle->setButtonsRect(buttons_rect);
        mDragHandle->reshape(mDragHandle->getRect().getWidth(), mDragHandle->getRect().getHeight());
    }
}

void LLFloater::drawConeToOwner(F32 &context_cone_opacity,
                                F32 max_cone_opacity,
                                LLView *owner_view,
                                F32 fade_time,
                                F32 contex_cone_in_alpha,
                                F32 contex_cone_out_alpha)
{
    if (owner_view
        && owner_view->isInVisibleChain()
        && hasFocus()
        && context_cone_opacity > 0.001f
        && gFocusMgr.childHasKeyboardFocus(this))
    {
        // draw cone of context pointing back to owner (e.x. texture swatch)
        LLRect owner_rect;
        owner_view->localRectToOtherView(owner_view->getLocalRect(), &owner_rect, this);
        LLRect local_rect = getLocalRect();

        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        LLGLEnable cull_face(GL_CULL_FACE);
        gGL.begin(LLRender::TRIANGLE_STRIP);
        {
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_in_alpha * context_cone_opacity);
            gGL.vertex2i(owner_rect.mLeft, owner_rect.mTop);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_out_alpha * context_cone_opacity);
            gGL.vertex2i(local_rect.mLeft, local_rect.mTop);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_in_alpha * context_cone_opacity);
            gGL.vertex2i(owner_rect.mRight, owner_rect.mTop);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_out_alpha * context_cone_opacity);
            gGL.vertex2i(local_rect.mRight, local_rect.mTop);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_in_alpha * context_cone_opacity);
            gGL.vertex2i(owner_rect.mRight, owner_rect.mBottom);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_out_alpha * context_cone_opacity);
            gGL.vertex2i(local_rect.mRight, local_rect.mBottom);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_in_alpha * context_cone_opacity);
            gGL.vertex2i(owner_rect.mLeft, owner_rect.mBottom);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_out_alpha * context_cone_opacity);
            gGL.vertex2i(local_rect.mLeft, local_rect.mBottom);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_in_alpha * context_cone_opacity);
            gGL.vertex2i(owner_rect.mLeft, owner_rect.mTop);
            gGL.color4f(0.f, 0.f, 0.f, contex_cone_out_alpha * context_cone_opacity);
            gGL.vertex2i(local_rect.mLeft, local_rect.mTop);
        }
        gGL.end();
    }

    if (gFocusMgr.childHasMouseCapture(getDragHandle()))
    {
        context_cone_opacity = lerp(context_cone_opacity, max_cone_opacity, LLSmoothInterpolation::getInterpolant(fade_time));
    }
    else
    {
        context_cone_opacity = lerp(context_cone_opacity, 0.f, LLSmoothInterpolation::getInterpolant(fade_time));
    }
}

void LLFloater::buildButtons(const Params& floater_params)
{
    static LLUICachedControl<S32> floater_close_box_size ("UIFloaterCloseBoxSize", 0);
    static LLUICachedControl<S32> close_box_from_top ("UICloseBoxFromTop", 0);
    for (S32 i = 0; i < BUTTON_COUNT; i++)
    {
        if (mButtons[i])
        {
            removeChild(mButtons[i]);
            delete mButtons[i];
            mButtons[i] = NULL;
        }

        LLRect btn_rect;
        if (mDragOnLeft)
        {
            btn_rect.setLeftTopAndSize(
                LLPANEL_BORDER_WIDTH,
                getRect().getHeight() - close_box_from_top - (floater_close_box_size + 1) * (i + 1),
                ll_round(floater_close_box_size * mButtonScale),
                ll_round(floater_close_box_size * mButtonScale));
        }
        else
        {
            btn_rect.setLeftTopAndSize(
                getRect().getWidth() - LLPANEL_BORDER_WIDTH - (floater_close_box_size + 1) * (i + 1),
                getRect().getHeight() - close_box_from_top,
                ll_round(floater_close_box_size * mButtonScale),
                ll_round(floater_close_box_size * mButtonScale));
        }

        LLButton::Params p;
        p.name(sButtonNames[i]);
        p.appearance_role("icon");
        p.rect(btn_rect);
        p.image_unselected = getButtonImage(floater_params, (EFloaterButton)i);
        // Selected, no matter if hovered or not, is "pressed"
        LLUIImage* pressed_image = getButtonPressedImage(floater_params, (EFloaterButton)i);
        p.image_selected = pressed_image;
        p.image_hover_selected = pressed_image;
        // Use a glow effect when the user hovers over the button
        // These icons are really small, need glow amount increased
        p.hover_glow_amount( 0.33f );
        p.click_callback.function(boost::bind(sButtonCallbacks[i], this));
        p.tab_stop(false);
        p.follows.flags(FOLLOWS_TOP|FOLLOWS_RIGHT);
        p.tool_tip = getButtonTooltip(floater_params, (EFloaterButton)i, getIsChrome());
        p.scale_image(true);
        p.chrome(true);

        LLButton* buttonp = LLUICtrlFactory::create<LLButton>(p);
        addChild(buttonp);
        constexpr std::array titleGlyphs{AeloAppearance::Glyph::Close, AeloAppearance::Glyph::Restore,
            AeloAppearance::Glyph::Minimize, AeloAppearance::Glyph::Restore, AeloAppearance::Glyph::Undock, AeloAppearance::Glyph::Dock,
            AeloAppearance::Glyph::Help};
        static_assert(titleGlyphs.size() == BUTTON_COUNT);
        buttonp->setAeloAppearanceGlyph(S32(titleGlyphs[i]));
        mButtons[i] = buttonp;
    }

    updateTitleButtons();
}

// static
LLUIImage* LLFloater::getButtonImage(const Params& p, EFloaterButton e)
{
    switch(e)
    {
        default:
        case BUTTON_CLOSE:
            return p.close_image;
        case BUTTON_ZOOM:
        case BUTTON_RESTORE:
            return p.restore_image;
        case BUTTON_MINIMIZE:
            return p.minimize_image;
        case BUTTON_TEAR_OFF:
            return p.tear_off_image;
        case BUTTON_DOCK:
            return p.dock_image;
        case BUTTON_HELP:
            return p.help_image;
    }
}

// static
LLUIImage* LLFloater::getButtonPressedImage(const Params& p, EFloaterButton e)
{
    switch(e)
    {
        default:
        case BUTTON_CLOSE:
            return p.close_pressed_image;
        case BUTTON_ZOOM:
        case BUTTON_RESTORE:
            return p.restore_pressed_image;
        case BUTTON_MINIMIZE:
            return p.minimize_pressed_image;
        case BUTTON_TEAR_OFF:
            return p.tear_off_pressed_image;
        case BUTTON_DOCK:
            return p.dock_pressed_image;
        case BUTTON_HELP:
            return p.help_pressed_image;
    }
}

// static
std::string LLFloater::getButtonTooltip(const Params& p, EFloaterButton e, bool is_chrome)
{
    // EXT-4081 (Lag Meter: Ctrl+W does not close floater)
    // If floater is chrome set 'Close' text for close button's tooltip
    if(is_chrome && BUTTON_CLOSE == e)
    {
        static std::string close_tooltip_chrome = LLTrans::getString("BUTTON_CLOSE_CHROME");
        return close_tooltip_chrome;
    }
    // TODO: per-floater localizable tooltips set in XML
    return sButtonToolTips[e];
}

/////////////////////////////////////////////////////
// LLFloaterView

static LLDefaultChildRegistry::Register<LLFloaterView> r("floater_view");

LLFloaterView::LLFloaterView (const Params& p)
:   LLUICtrl (p),
    mFocusCycleMode(false),
    mMinimizePositionVOffset(0),
    mSnapOffsetBottom(0),
    mSnapOffsetRight(0)
{
    mSnapView = getHandle();
}

// By default, adjust vertical.
void LLFloaterView::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLView::reshape(width, height, called_from_parent);

    mLastSnapRect = getSnapRect();

    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLView* viewp = *child_it;
        LLFloater* floaterp = dynamic_cast<LLFloater*>(viewp);
        if (floaterp->isDependent())
        {
            // dependents are moved with their "dependee"
            continue;
        }

        // A window the person placed stays where they put it; refresh() still
        // keeps it on screen.
        if (!floaterp->isMinimized() && floaterp->getCanDrag() && !floaterp->aeloUserPlaced())
        {
            LLRect old_rect = floaterp->getRect();
            floaterp->applyPositioning(NULL, false);
            LLRect new_rect = floaterp->getRect();

            //LLRect r = floaterp->getRect();

            //// Compute absolute distance from each edge of screen
            //S32 left_offset = llabs(r.mLeft - 0);
            //S32 right_offset = llabs(old_right - r.mRight);

            //S32 top_offset = llabs(old_top - r.mTop);
            //S32 bottom_offset = llabs(r.mBottom - 0);

            S32 translate_x = new_rect.mLeft - old_rect.mLeft;
            S32 translate_y = new_rect.mBottom - old_rect.mBottom;

            //if (left_offset > right_offset)
            //{
            //  translate_x = new_right - old_right;
            //}

            //if (top_offset < bottom_offset)
            //{
            //  translate_y = new_top - old_top;
            //}

            // don't reposition immovable floaters
            //if (floaterp->getCanDrag())
            //{
            //  floaterp->translate(translate_x, translate_y);
            //}
            for (LLHandle<LLFloater> dependent_floater : floaterp->mDependents)
            {
                if (dependent_floater.get())
                {
                    dependent_floater.get()->translate(translate_x, translate_y);
                }
            }
        }
    }
}


void LLFloaterView::restoreAll()
{
    // make sure all subwindows aren't minimized
    child_list_t child_list = *(getChildList());
    for (LLView* child : child_list)
    {
        LLFloater* floaterp = dynamic_cast<LLFloater*>(child);
        if (floaterp)
        {
            floaterp->setMinimized(false);
        }
    }

    // *FIX: make sure dependents are restored

    // children then deleted by default view constructor
}


LLRect LLFloaterView::findNeighboringPosition( LLFloater* reference_floater, LLFloater* neighbor )
{
    LLRect base_rect = reference_floater->getRect();
    LLRect::tCoordType width = neighbor->getRect().getWidth();
    LLRect::tCoordType height = neighbor->getRect().getHeight();
    LLRect new_rect = neighbor->getRect();

    LLRect expanded_base_rect = base_rect;
    expanded_base_rect.stretch(10);
    for(LLFloater::handle_set_iter_t dependent_it = reference_floater->mDependents.begin();
        dependent_it != reference_floater->mDependents.end(); ++dependent_it)
    {
        LLFloater* sibling = dependent_it->get();
        // check for dependents within 10 pixels of base floater
        if (sibling &&
            sibling != neighbor &&
            sibling->getVisible() &&
            expanded_base_rect.overlaps(sibling->getRect()))
        {
            base_rect.unionWith(sibling->getRect());
        }
    }

    LLRect::tCoordType left_margin = llmax(0, base_rect.mLeft);
    LLRect::tCoordType right_margin = llmax(0, getRect().getWidth() - base_rect.mRight);
    LLRect::tCoordType top_margin = llmax(0, getRect().getHeight() - base_rect.mTop);
    LLRect::tCoordType bottom_margin = llmax(0, base_rect.mBottom);

    // find position for floater in following order
    // right->left->bottom->top
    for (S32 i = 0; i < 5; i++)
    {
        if (right_margin > width)
        {
            new_rect.translate(base_rect.mRight - neighbor->getRect().mLeft, base_rect.mTop - neighbor->getRect().mTop);
            return new_rect;
        }
        else if (left_margin > width)
        {
            new_rect.translate(base_rect.mLeft - neighbor->getRect().mRight, base_rect.mTop - neighbor->getRect().mTop);
            return new_rect;
        }
        else if (bottom_margin > height)
        {
            new_rect.translate(base_rect.mLeft - neighbor->getRect().mLeft, base_rect.mBottom - neighbor->getRect().mTop);
            return new_rect;
        }
        else if (top_margin > height)
        {
            new_rect.translate(base_rect.mLeft - neighbor->getRect().mLeft, base_rect.mTop - neighbor->getRect().mBottom);
            return new_rect;
        }

        // keep growing margins to find "best" fit
        left_margin += 20;
        right_margin += 20;
        top_margin += 20;
        bottom_margin += 20;
    }

    // didn't find anything, return initial rect
    return new_rect;
}


void LLFloaterView::bringToFront(LLFloater* child, bool give_focus, bool restore)
{
    if (!child)
        return;

    LLFloater* front_child = mFrontChildHandle.get();
    if (front_child == child)
    {
        if (give_focus && child->canFocusStealFrontmost() && !gFocusMgr.childHasKeyboardFocus(child))
        {
            child->setFocus(true);
        }
        return;
    }

    if (front_child && front_child->getVisible())
    {
        front_child->goneFromFront();
    }

    mFrontChildHandle = child->getHandle();

    // *TODO: make this respect floater's mAutoFocus value, instead of
    // using parameter
    if (child->getHost())
    {
        // this floater is hosted elsewhere and hence not one of our children, abort
        return;
    }
    std::vector<LLFloater*> floaters_to_move;
    // Look at all floaters...tab
    for (child_list_const_iter_t child_it = beginChild(); child_it != endChild(); ++child_it)
    {
        LLFloater* floater = dynamic_cast<LLFloater*>(*child_it);

        // ...but if I'm a dependent floater...
        if (floater && child->isDependent())
        {
            // ...look for floaters that have me as a dependent...
            LLFloater::handle_set_iter_t found_dependent = floater->mDependents.find(child->getHandle());

            if (found_dependent != floater->mDependents.end())
            {
                // ...and make sure all children of that floater (including me) are brought to front...
                for (LLFloater::handle_set_iter_t dependent_it = floater->mDependents.begin();
                    dependent_it != floater->mDependents.end(); ++dependent_it)
                {
                    LLFloater* sibling = dependent_it->get();
                    if (sibling)
                    {
                        floaters_to_move.push_back(sibling);
                    }
                }
                //...before bringing my parent to the front...
                floaters_to_move.push_back(floater);
            }
        }
    }

    std::vector<LLFloater*>::iterator floater_it;
    for(floater_it = floaters_to_move.begin(); floater_it != floaters_to_move.end(); ++floater_it)
    {
        LLFloater* floaterp = *floater_it;
        sendChildToFront(floaterp);

        // always unminimize dependee, but allow dependents to stay minimized
        if (!floaterp->isDependent())
        {
            floaterp->setMinimized(false);
        }
    }
    floaters_to_move.clear();

    // ...then bringing my own dependents to the front...
    for (LLFloater::handle_set_iter_t dependent_it = child->mDependents.begin();
        dependent_it != child->mDependents.end(); ++dependent_it)
    {
        LLFloater* dependent = dependent_it->get();
        if (dependent)
        {
            sendChildToFront(dependent);
        }
    }

    // ...and finally bringing myself to front
    // (do this last, so that I'm left in front at end of this call)
    if (*beginChild() != child)
    {
        sendChildToFront(child);
    }

    if(restore)
    {
        child->setMinimized(false);
    }

    if (give_focus && !gFocusMgr.childHasKeyboardFocus(child))
    {
        child->setFocus(true);
        // floater did not take focus, so relinquish focus to world
        if (!child->hasFocus())
        {
            gFocusMgr.setKeyboardFocus(NULL);
        }
    }
}

void LLFloaterView::highlightFocusedFloater()
{
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLFloater *floater = (LLFloater *)(*child_it);

        // skip dependent floaters, as we'll handle them in a batch along with their dependee(?)
        if (floater->isDependent())
        {
            continue;
        }

        bool floater_or_dependent_has_focus = gFocusMgr.childHasKeyboardFocus(floater);
        for(LLFloater::handle_set_iter_t dependent_it = floater->mDependents.begin();
            dependent_it != floater->mDependents.end();
            ++dependent_it)
        {
            LLFloater* dependent_floaterp = dependent_it->get();
            if (dependent_floaterp && gFocusMgr.childHasKeyboardFocus(dependent_floaterp))
            {
                floater_or_dependent_has_focus = true;
            }
        }

        // now set this floater and all its dependents
        floater->setForeground(floater_or_dependent_has_focus);

        for(LLFloater::handle_set_iter_t dependent_it = floater->mDependents.begin();
            dependent_it != floater->mDependents.end(); )
        {
            LLFloater* dependent_floaterp = dependent_it->get();
            if (dependent_floaterp)
            {
                dependent_floaterp->setForeground(floater_or_dependent_has_focus);
            }
            ++dependent_it;
        }

        floater->cleanupHandles();
    }
}

LLFloater* LLFloaterView::getFrontmostClosableFloater()
{
    child_list_const_iter_t child_it;
    LLFloater* frontmost_floater = NULL;

    for ( child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        frontmost_floater = (LLFloater *)(*child_it);

        if (frontmost_floater->isInVisibleChain() && frontmost_floater->isCloseable())
        {
            return frontmost_floater;
        }
    }

    return NULL;
}

void LLFloaterView::unhighlightFocusedFloater()
{
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLFloater *floater = (LLFloater *)(*child_it);

        floater->setForeground(false);
    }
}

void LLFloaterView::focusFrontFloater()
{
    LLFloater* floaterp = getFrontmost();
    if (floaterp)
    {
        floaterp->setFocus(true);
    }
}

void LLFloaterView::getMinimizePosition(S32 *left, S32 *bottom)
{
    const LLFloater::Params& default_params = LLFloater::getDefaultParams();
    S32 floater_header_size = default_params.header_height;
    static LLUICachedControl<S32> minimized_width ("UIMinimizedWidth", 0);
    LLRect snap_rect_local = getLocalSnapRect();
    snap_rect_local.mTop += mMinimizePositionVOffset;
    for(S32 col = snap_rect_local.mLeft;
        col < snap_rect_local.getWidth() - minimized_width;
        col += minimized_width)
    {
        for(S32 row = snap_rect_local.mTop - floater_header_size;
        row > floater_header_size;
        row -= floater_header_size ) //loop rows
        {

            bool foundGap = true;
            for(child_list_const_iter_t child_it = getChildList()->begin();
                child_it != getChildList()->end();
                ++child_it) //loop floaters
            {
                // Examine minimized children.
                LLFloater* floater = dynamic_cast<LLFloater*>(*child_it);
                if(floater->isMinimized())
                {
                    LLRect r = floater->getRect();
                    if((r.mBottom < (row + floater_header_size))
                       && (r.mBottom > (row - floater_header_size))
                       && (r.mLeft < (col + minimized_width))
                       && (r.mLeft > (col - minimized_width)))
                    {
                        // needs the check for off grid. can't drag,
                        // but window resize makes them off
                        foundGap = false;
                        break;
                    }
                }
            } //done floaters
            if(foundGap)
            {
                *left = col;
                *bottom = row;
                return; //done
            }
        } //done this col
    }

    // crude - stack'em all at 0,0 when screen is full of minimized
    // floaters.
    *left = snap_rect_local.mLeft;
    *bottom = snap_rect_local.mBottom;
}

LLRect LLFloaterView::getOriginMinimizeRect(LLFloater* window)
{
    static LLUICachedControl<S32> minimizedWidth("UIMinimizedWidth", 0);
    const S32 width = llmax(1, S32(minimizedWidth));
    const S32 height = llmax(1, S32(LLFloater::getDefaultParams().header_height));
    const auto usable = getLocalSnapRect();
    const auto* owner = AeloOriginMotion::bottomDock.view.get();
    LLRect dock = mToolbarBottomRect;
    if (owner && owner->isInVisibleChain()) screenRectToLocal(AeloOriginMotion::bottomDock.rect, &dock);
    LLRect pinned;
    if (window && spiritWindow(*window))
    {
        // Reserve the spirit camera and the pinned print. The remainder of
        // the bottom edge stays available for native minimized windows.
        const S32 cx = usable.getCenterX();
        dock = LLRect(cx - 223, usable.mBottom + 155, cx + 223, usable.mBottom);
        if (usable.getWidth() > 690 && usable.getHeight() > 530)
            pinned = LLRect(usable.mRight - 128, usable.mBottom + 140, usable.mRight, usable.mBottom);
    }
    const S32 baseline = dock.isEmpty() ? usable.mBottom + 8 : llmax(usable.mBottom + 4, dock.getCenterY() - height / 2);

    const auto vacant = [&](const LLRect& candidate)
    {
        for (auto* child : *getChildList())
            if (const auto* other = dynamic_cast<LLFloater*>(child); other && other != window && other->getVisible() &&
                ((other->isMinimized() && candidate.overlaps(other->getRect())) ||
                 (!other->mAeloMinimizeTarget.isEmpty() && candidate.overlaps(other->mAeloMinimizeTarget)))) return false;
        return true;
    };
    const auto slot = [&](S32 left, S32 bottom) { return LLRect(left, bottom + height, left + width, bottom); };
    for (S32 y = baseline; y + height <= usable.mTop; y = llmax(y + height + 5, dock.mTop + 5))
        for (S32 x = usable.mRight - width - 6; x >= usable.mLeft; x -= width + 6)
        {
            const auto candidate = slot(x, y);
            if ((dock.isEmpty() || !dock.overlaps(candidate)) &&
                (pinned.isEmpty() || !pinned.overlaps(candidate)) && vacant(candidate)) return candidate;
        }
    S32 left, bottom;
    getMinimizePosition(&left, &bottom);
    return slot(left, bottom);
}


void LLFloaterView::destroyAllChildren()
{
    LLView::deleteAllChildren();
}

void LLFloaterView::closeAllChildren(bool app_quitting)
{
    // iterate over a copy of the list, because closing windows will destroy
    // some windows on the list.
    child_list_t child_list = *(getChildList());

    for (child_list_const_iter_t it = child_list.begin(); it != child_list.end(); ++it)
    {
        LLView* viewp = *it;
        child_list_const_iter_t exists = std::find(getChildList()->begin(), getChildList()->end(), viewp);
        if (exists == getChildList()->end())
        {
            // this floater has already been removed
            continue;
        }

        LLFloater* floaterp = dynamic_cast<LLFloater*>(viewp);

        // Attempt to close floater.  This will cause the "do you want to save"
        // dialogs to appear.
        // Skip invisible floaters if we're not quitting (STORM-192).
        if (floaterp->canClose() && !floaterp->isDead() &&
            (app_quitting || floaterp->getVisible()))
        {
            floaterp->closeFloater(app_quitting);
        }
    }
}

void LLFloaterView::hiddenFloaterClosed(LLFloater* floater)
{
    for (hidden_floaters_t::iterator it = mHiddenFloaters.begin(), end_it = mHiddenFloaters.end();
        it != end_it;
        ++it)
    {
        if (it->first.get() == floater)
        {
            it->second.disconnect();
            mHiddenFloaters.erase(it);
            break;
        }
    }
}

void LLFloaterView::hideAllFloaters()
{
    child_list_t child_list = *(getChildList());

    for (child_list_iter_t it = child_list.begin(); it != child_list.end(); ++it)
    {
        LLFloater* floaterp = dynamic_cast<LLFloater*>(*it);
        if (floaterp && floaterp->getVisible())
        {
            floaterp->setVisible(false);
            boost::signals2::connection connection = floaterp->mCloseSignal.connect(boost::bind(&LLFloaterView::hiddenFloaterClosed, this, floaterp));
            mHiddenFloaters.push_back(std::make_pair(floaterp->getHandle(), connection));
        }
    }
}

void LLFloaterView::showHiddenFloaters()
{
    for (hidden_floaters_t::iterator it = mHiddenFloaters.begin(), end_it = mHiddenFloaters.end();
        it != end_it;
        ++it)
    {
        LLFloater* floaterp = it->first.get();
        if (floaterp)
        {
            floaterp->setVisible(true);
        }
        it->second.disconnect();
    }
    mHiddenFloaters.clear();
}

bool LLFloaterView::allChildrenClosed()
{
    // see if there are any visible floaters (some floaters "close"
    // by setting themselves invisible)
    for (child_list_const_iter_t it = getChildList()->begin(); it != getChildList()->end(); ++it)
    {
        LLFloater* floaterp = dynamic_cast<LLFloater*>(*it);

        if (floaterp->getVisible() && !floaterp->isDead() && floaterp->isCloseable())
        {
            return false;
        }
    }
    return true;
}

void LLFloaterView::shiftFloaters(S32 x_offset, S32 y_offset)
{
    for (child_list_const_iter_t it = getChildList()->begin(); it != getChildList()->end(); ++it)
    {
        LLFloater* floaterp = dynamic_cast<LLFloater*>(*it);

        if (floaterp && floaterp->isMinimized())
        {
            floaterp->translate(x_offset, y_offset);
        }
    }
}

void LLFloaterView::refresh()
{
    LLRect snap_rect = getSnapRect();
    if (snap_rect != mLastSnapRect)
    {
        reshape(getRect().getWidth(), getRect().getHeight(), true);
    }

    // Constrain children to be entirely on the screen
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLFloater* floaterp = dynamic_cast<LLFloater*>(*child_it);
        if (floaterp && floaterp->getVisible() )
        {
            // minimized floaters are kept fully onscreen
            adjustToFitScreen(floaterp, !floaterp->isMinimized());
        }
    }
}

void LLFloaterView::adjustToFitScreen(LLFloater* floater, bool allow_partial_outside, bool snap_in_toolbars/* = false*/)
{
    if (floater->getParent() != this)
    {
        // floater is hosted elsewhere, so ignore
        return;
    }

    if (floater->getDependee() &&
        floater->getDependee() == floater->getSnapTarget().get())
    {
        // floater depends on other and snaps to it, so ignore
        return;
    }

    const LLRect area = getSnapRect();
    LLRect::tCoordType screen_width = area.getWidth();
    LLRect::tCoordType screen_height = area.getHeight();

    // A saved enlargement can exceed the new work area after a monitor or
    // UI-scale change. Fit this opening without overwriting the preference.
    if (floater->aeloWindowScale() > 1.f && area.notEmpty())
    {
        const S32 limit = fixedWindowLimit(floater->getRect(), area);
        if (floater->mAeloScalePercent > limit)
        {
            floater->dirtyRect();
            floater->mAeloScalePercent = limit;
            floater->enableResizeCtrls(floater->isResizable());
            allow_partial_outside = false;
        }
    }

    // only automatically resize non-minimized, resizable floaters
    if( floater->isResizable() && !floater->isMinimized() && floater->aeloWindowScale() == 1.f )
    {
        LLRect view_rect = floater->getRect();
        S32 old_width = view_rect.getWidth();
        S32 old_height = view_rect.getHeight();
        S32 min_width;
        S32 min_height;
        floater->getResizeLimits( &min_width, &min_height );

        // Make sure floater isn't already smaller than its min height/width?
        S32 new_width = llmax( min_width, old_width );
        S32 new_height = llmax( min_height, old_height);

        if((new_width > screen_width) || (new_height > screen_height))
        {
            // We have to make this window able to fit on screen
            new_width = llmin(new_width, screen_width);
            new_height = llmin(new_height, screen_height);

            // ...while respecting minimum width/height
            new_width = llmax(new_width, min_width);
            new_height = llmax(new_height, min_height);

            LLRect new_rect;
            new_rect.setLeftTopAndSize(view_rect.mLeft,view_rect.mTop,new_width, new_height);

            floater->setShape(new_rect);

            if (floater->followsRight())
            {
                floater->translate(old_width - new_width, 0);
            }

            if (floater->followsTop())
            {
                floater->translate(0, old_height - new_height);
            }
        }
    }

    const LLRect& constraint = snap_in_toolbars ? getSnapRect() : gFloaterView->getRect();
    S32 min_overlap_pixels = allow_partial_outside ? FLOATER_MIN_VISIBLE_PIXELS : S32_MAX;

    floater->fitWithDependentsOnScreen(mToolbarLeftRect, mToolbarBottomRect, mToolbarRightRect, constraint, min_overlap_pixels);
}

void LLFloater::aeloHideToLauncher()
{
    aeloLeave(AeloWindowMotion::Kind::Launch, AeloOriginMotion::launcher(mInstanceName));
    setVisible(false);
    mAeloWorkspaceHidden=true;
}

// Where the window is drawn right now, for handing its motion on to another layout.
LLRect LLFloater::aeloSampledScreenRect()
{
    const auto box=calcScreenRect();
    if(!mAeloArrival.active)return box;
    const auto p=aeloPose();
    return LLRect(llfloor(p.scaleX*box.mLeft+p.x),llceil(p.scaleY*box.mTop+p.y),
        llceil(p.scaleX*box.mRight+p.x),llfloor(p.scaleY*box.mBottom+p.y));
}

void LLFloater::aeloAnimateFrom(const LLRect& screenRect)
{
    if(screenRect.isEmpty()||getHost()||isMinimized())return;
    mAeloOrigin={screenRect,{}};
    aeloArrive(AeloWindowMotion::Kind::Morph);
}

namespace
{
// Minimized windows that paint their own body (the redesign's windows have no
// standard background) would squeeze their whole page into the title strip.
std::string minimizedTitle(LLFloater& window)
{
    if (!window.getShortTitle().empty()) return window.getShortTitle();
    if (!window.getTitle().empty()) return window.getTitle();
    static const std::map<std::string, std::string> names{
        {"aelo_profile", "Profile"}, {"profile", "Profile"}, {"aelo_profile_edit", "Edit profile"}, {"rp_activity", "Activity"},
        {"aelo_rp_dashboard", "Roleplay"}, {"aelo_people", "People"}, {"aelo_decor_grid", "Decoration grid"},
        {"aelo_graphics", "Graphics"}, {"aelo_rp_label", "Label"}, {"inventory", "Inventory"}, {"im_container", "Chats"}};
    if (const auto found = names.find(window.getInstanceName()); found != names.end()) return found->second;
    std::string name = window.getInstanceName();
    for (const auto* prefix : {"aelo_", "aurexa_", "rp_"})
        if (name.rfind(prefix, 0) == 0) name = name.substr(strlen(prefix));
    std::replace(name.begin(), name.end(), '_', ' ');
    if (!name.empty()) name[0] = char(toupper((unsigned char)name[0]));
    return name;
}

void drawMinimizedPill(LLFloater& window, bool spirit)
{
    const auto c = AeloAppearance::tokens;
    LLRect box = window.getLocalRect();
    LLColor4 face = c.surface, edge = c.edge;
    face.mV[VALPHA] = 1.f;
    edge.mV[VALPHA] = .5f;
    gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
    if (const auto style = AurexaGlass::premiumStyle(); !spirit && !AurexaGlass::drawPackSurface && AeloNativePremium::isSignature(style))
        AeloNativePremium::draw(style, AeloNativePremium::Surface::Window, box, 1.f, c.surface, c.accent);
    else AurexaProfileDraw::rounded(box, F32(box.getHeight()) * .5f, edge, face);
    const LLFontGL* font = LLFontGL::getFontSansSerifSmallBold();
    const bool desktop = AurexaGlass::standard() && (AeloStandard::mac() || AeloStandard::win());
    const auto strip = spirit || desktop ? spiritStrip(window) : box;
    const bool showSpirit = spirit && strip.getWidth() >= 36;
    if (showSpirit && !AeloUIBlend::capturing)
    {
        auto badge = strip;
        badge.mRight = badge.mLeft + 36;
        AeloOriginMotion::haunt.draw(AeloOriginMotion::HauntedWindows::Phase::Spirit, badge, 1.f);
    }
    const S32 left = spirit ? strip.mLeft + (showSpirit ? 36 : 4) : desktop ? strip.mLeft + 9 : 14;
    const S32 width = spirit || desktop ? strip.mRight - left - 3 : box.getWidth() - 64;
    if (width > 0)
        font->renderUTF8(minimizedTitle(window), 0, F32(left), F32(box.getCenterY()), c.ink, LLFontGL::LEFT, LLFontGL::VCENTER,
            LLFontGL::NORMAL, LLFontGL::NO_SHADOW, S32_MAX, width, nullptr, true);
    // Restore and close keep their own buttons; draw them on the pill.
    for (auto* child : *window.getChildList())
        if (auto* button = dynamic_cast<LLButton*>(child); button && button->getVisible() &&
            (child->getName() == "llfloater_close_btn" || child->getName() == "llfloater_restore_btn"))
        {
            LLUI::pushMatrix();
            LLUI::translate(F32(child->getRect().mLeft), F32(child->getRect().mBottom));
            child->draw();
            LLUI::popMatrix();
        }
}
}

// Dropdowns and top controls are redrawn in a separate screen-space pass.
// Their origin has already been mapped, so scale around that point.
void LLFloater::drawPopup(LLView& popup)
{
    S32 x, y;
    popup.localPointToScreen(0, 0, &x, &y);
    F32 zoom = 1.f;
    for (auto* view = &popup; view; view = view->getParent())
    {
        if (view->getParent() != gFloaterView) continue;
        if (const auto* window = dynamic_cast<LLFloater*>(view)) zoom = window->aeloWindowScale();
        break;
    }
    LLUI::pushMatrix();
    LLUI::translate(F32(x), F32(y));
    AeloMotionRender::scaled(zoom, F32(x), F32(y), [&popup] { popup.draw(); });
    LLUI::popMatrix();
}

void LLFloaterView::drawWindow(LLView* child)
{
    if(!AeloUIBlend::capturing&&AeloOriginMotion::overviewOwns&&AeloOriginMotion::overviewOwns(child))return;
    auto* window = dynamic_cast<LLFloater*>(child);
    if (window && window->isMinimized() && !AeloPocketDrag::origin(*window).isEmpty()) return;
    const bool spirit = window && window->isMinimized() && spiritWindow(*window);
    if (window && !spirit && AeloOriginMotion::enabled() && window->isMinimized() &&
        !AeloOriginMotion::launcher(window->mInstanceName).rect.isEmpty()) return;
    if (window && window->isMinimized() && (spirit || !window->isBackgroundVisible()))
    {
        drawMinimizedPill(*window, spirit);
        return;
    }
    if (window) window->refreshScaleGrip(false);
    const auto paint = [child, window](F32 reveal = 1.f, std::string_view style = {})
    {
        const F32 zoom = window ? window->aeloWindowScale() : 1.f;
        const LLRect rect = zoom == 1.f ? LLRect::null : child->calcScreenRect();
        AeloMotionRender::scaled(zoom, F32(rect.mLeft), F32(rect.mTop), [child, reveal, style]
        {
            child->draw();
            if (style == "frequency") AeloFrequencyReveal::draw(child->getLocalRect(), reveal);
            else if (style == "mono") AeloMonoReveal::draw(child->getLocalRect(), reveal);
            else if (reveal < 1.f) AeloNativePremium::TraceStyle::assembly(child->getLocalRect(), reveal, .93f);
        });
    };
    if (!window || !window->mAeloArrival.active)
    {
        paint();
        return;
    }
    auto& arrival = window->mAeloArrival;
    if (!AeloOriginMotion::available() || mFocusCycleMode || window->getHost() || window->isMinimized())
    {
        arrival = {};
        paint();
        return;
    }
    // Drawn inside another picture, such as an Overview card: show it finished.
    if (AeloUIBlend::capturing)
    {
        paint();
        return;
    }
    const auto& clock = AeloWindowMotion::clock;
    // The first frame only shows where it starts. Building a window can take a
    // while, and that time must not eat into the motion.
    if (arrival.frame != 0 && arrival.frame != clock.frame) arrival.drive.step(clock.seconds, arrival.feel.open);
    arrival.frame = clock.frame;
    arrival.pose = window->aeloPose();
    const LLRect bounds = window->calcScreenRect();
    if (AeloWindowMotion::arrived(arrival.pose, AeloOriginMotion::box(bounds), arrival.drive))
    {
        if (AeloOriginMotion::haunt.pulling.get() == window) AeloOriginMotion::haunt.flight = 0;
        arrival = {};
        paint();
        return;
    }
    // Shadows and premium rims sit outside the window and belong to the picture.
    const LLRect shown = standing(bounds, window->aeloWindowScale());
    LLRect picture = shown;
    const auto nativeStyle = AurexaGlass::premiumStyle();
    picture.stretch(llmax(16, S32(AeloNativePremium::windowOutset(nativeStyle))));
    if (arrival.kind == AeloWindowMotion::Kind::Arrive && !arrival.feel.still && paradoxTears(*window) &&
        AeloMotionRender::tear(*window, picture, shown, llclamp(arrival.drive.value, 0.f, 1.f), [&paint] { paint(); }))
    {
        window->dirtyRect();
        return;
    }
    // These reveals travel with the live window, including during a resize.
    const bool trace = AeloNativePremium::isTrace(AurexaGlass::premiumStyle()) &&
        AeloNativePremium::TraceStyle::moving && !AeloAppearance::tokens.reduceMotion;
    const bool own = (nativeStyle == "frequency" || nativeStyle == "mono") && !arrival.feel.still;
    const bool assembly = (trace || own) && arrival.kind != AeloWindowMotion::Kind::Morph &&
        !window->getIsChrome() && AurexaGlass::enabled(window);
    const F32 reveal = assembly ? llclamp(arrival.drive.value * 1.12f, 0.f, 1.f) : 1.f;
    AeloMotionRender::layer(*window, picture, arrival.pose, [&paint, reveal, style = own ? nativeStyle : std::string_view()] { paint(reveal, style); },
        arrival.kind == AeloWindowMotion::Kind::Arrive && !arrival.feel.still && voidSplinters(*window) ?
            llmax(.001f, 1.f - llclamp(arrival.drive.value, 0.f, 1.f) * 1.07f) : 0.f);
    auto& companion = AeloOriginMotion::haunt;
    if (companion.pulling.get() == window && companion.animated() && spiritWindow(*window) &&
        arrival.active && !arrival.feel.still && arrival.kind != AeloWindowMotion::Kind::Morph)
    {
        companion.flight = clock.frame;
        const auto& pose = arrival.pose;
        const S32 x = ll_round(pose.xAt(F32(bounds.getCenterX()), F32(bounds.getCenterX()), 1.f));
        const S32 y = ll_round(F32(bounds.mTop) * pose.scaleY + pose.y);
        companion.draw(AeloOriginMotion::HauntedWindows::Phase::Pull,
                       LLRect(x - 1, y + 1, x + 1, y - 1), arrival.drive.value);
    }
    window->dirtyRect();
}

void LLFloaterView::draw()
{
    refresh();
    if (!AeloUIBlend::capturing && AeloOriginMotion::overviewLayer)
        AeloOriginMotion::overviewLayer();

    // hide focused floater if in cycle mode, so that it can be drawn on top
    LLFloater* focused_floater = getFocusedFloater();

    if (mFocusCycleMode && focused_floater)
    {
        child_list_const_iter_t child_it = getChildList()->begin();
        for (;child_it != getChildList()->end(); ++child_it)
        {
            if ((*child_it) != focused_floater)
            {
                drawChild(*child_it);
            }
        }

        drawChild(focused_floater, -TABBED_FLOATER_OFFSET, TABBED_FLOATER_OFFSET);
    }
    else
    {
        LLView::draw();
    }
    AeloMotionRender::drawGhosts(*this);
}

LLRect LLFloaterView::getSnapRect() const
{
    LLRect snap_rect = getLocalRect();

    LLView* snap_view = mSnapView.get();
    if (snap_view)
    {
        snap_view->localRectToOtherView(snap_view->getLocalRect(), &snap_rect, this);
    }

    return snap_rect;
}

LLFloater *LLFloaterView::getFocusedFloater() const
{
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        if ((*child_it)->isCtrl())
        {
            LLFloater* ctrlp = dynamic_cast<LLFloater*>(*child_it);
            if ( ctrlp && ctrlp->hasFocus() )
            {
                return ctrlp;
            }
        }
    }
    return NULL;
}

LLFloater *LLFloaterView::getFrontmost() const
{
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLView* viewp = *child_it;
        if ( viewp->getVisible() && !viewp->isDead())
        {
            return (LLFloater *)viewp;
        }
    }
    return NULL;
}

LLFloater *LLFloaterView::getBackmost() const
{
    LLFloater* back_most = NULL;
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLView* viewp = *child_it;
        if ( viewp->getVisible() )
        {
            back_most = (LLFloater *)viewp;
        }
    }
    return back_most;
}

void LLFloaterView::syncFloaterTabOrder()
{
    LLFloater* front_child = mFrontChildHandle.get();
    if (front_child && front_child->getIsChrome())
        return;

    // look for a visible modal dialog, starting from first
    LLModalDialog* modal_dialog = NULL;
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLModalDialog* dialog = dynamic_cast<LLModalDialog*>(*child_it);
        if (dialog && dialog->isModal() && dialog->getVisible())
        {
            modal_dialog = dialog;
            break;
        }
    }

    if (modal_dialog)
    {
        // If we have a visible modal dialog, make sure that it has focus
        LLUI::getInstance()->addPopup(modal_dialog);

        if( !gFocusMgr.childHasKeyboardFocus( modal_dialog ) )
        {
            modal_dialog->setFocus(true);
        }

        if( !gFocusMgr.childHasMouseCapture( modal_dialog ) )
        {
            gFocusMgr.setMouseCapture( modal_dialog );
        }
    }
    else
    {
        // otherwise, make sure the focused floater is in the front of the child list
        for ( child_list_const_reverse_iter_t child_it = getChildList()->rbegin(); child_it != getChildList()->rend(); ++child_it)
        {
            LLFloater* floaterp = dynamic_cast<LLFloater*>(*child_it);
            if (gFocusMgr.childHasKeyboardFocus(floaterp))
            {
                LLFloater* front_child = mFrontChildHandle.get();
                if (front_child != floaterp)
                {
                    // Grab a list of the top floaters that want to stay on top of the focused floater
                    std::list<LLFloater*> listTop;
                    if (front_child && !front_child->canFocusStealFrontmost())
                    {
                        for (LLView* childp : *getChildList())
                        {
                            LLFloater* child_floaterp = static_cast<LLFloater*>(childp);
                            if (child_floaterp->canFocusStealFrontmost())
                                break;
                            listTop.push_back(child_floaterp);
                        }
                    }

                    bringToFront(floaterp, false);

                    // Restore top floaters
                    if (!listTop.empty())
                    {
                        for (LLView* childp : listTop)
                        {
                            sendChildToFront(childp);
                        }
                        mFrontChildHandle = listTop.back()->getHandle();
                    }
                }

                break;
            }
        }
    }
}

LLFloater*  LLFloaterView::getParentFloater(LLView* viewp) const
{
    LLView* parentp = viewp->getParent();

    while(parentp && parentp != this)
    {
        viewp = parentp;
        parentp = parentp->getParent();
    }

    if (parentp == this)
    {
        return dynamic_cast<LLFloater*>(viewp);
    }

    return NULL;
}

S32 LLFloaterView::getZOrder(LLFloater* child)
{
    S32 rv = 0;
    for ( child_list_const_iter_t child_it = getChildList()->begin(); child_it != getChildList()->end(); ++child_it)
    {
        LLView* viewp = *child_it;
        if(viewp == child)
        {
            break;
        }
        ++rv;
    }
    return rv;
}

void LLFloaterView::pushVisibleAll(bool visible, const skip_list_t& skip_list)
{
    for (child_list_const_iter_t child_iter = getChildList()->begin();
         child_iter != getChildList()->end(); ++child_iter)
    {
        LLView *view = *child_iter;
        if (skip_list.find(view) == skip_list.end())
        {
            view->pushVisible(visible);
        }
    }

    LLFloaterReg::blockShowFloaters(true);
}

void LLFloaterView::popVisibleAll(const skip_list_t& skip_list)
{
    // make a copy of the list since some floaters change their
    // order in the childList when changing visibility.
    child_list_t child_list_copy = *getChildList();

    for (child_list_const_iter_t child_iter = child_list_copy.begin();
         child_iter != child_list_copy.end(); ++child_iter)
    {
        LLView *view = *child_iter;
        if (skip_list.find(view) == skip_list.end())
        {
            view->popVisible();
        }
    }

    LLFloaterReg::blockShowFloaters(false);
}

void LLFloaterView::setToolbarRect(LLToolBarEnums::EToolBarLocation tb, const LLRect& toolbar_rect)
{
    switch (tb)
    {
    case LLToolBarEnums::TOOLBAR_LEFT:
        mToolbarLeftRect = toolbar_rect;
        break;
    case LLToolBarEnums::TOOLBAR_BOTTOM:
        mToolbarBottomRect = toolbar_rect;
        break;
    case LLToolBarEnums::TOOLBAR_RIGHT:
        mToolbarRightRect = toolbar_rect;
        break;
    default:
        LL_WARNS() << "setToolbarRect() passed odd toolbar number " << (S32) tb << LL_ENDL;
        break;
    }
}

void LLFloater::setInstanceName(const std::string& name)
{
    if (name != mInstanceName)
    {
    llassert_always(mInstanceName.empty());
    mInstanceName = name;
    if (!mInstanceName.empty())
    {
        std::string ctrl_name = getControlName(mInstanceName, mKey);
            initRectControl();
        if (!mVisibilityControl.empty())
        {
            mVisibilityControl = LLFloaterReg::declareVisibilityControl(ctrl_name);
        }
        if(!mDocStateControl.empty())
        {
            mDocStateControl = LLFloaterReg::declareDockStateControl(ctrl_name);
        }
    }
}
}

void LLFloater::setKey(const LLSD& newkey)
{
    // Note: We don't have to do anything special with registration when we change keys
    mKey = newkey;
}

//static
void LLFloater::setupParamsForExport(Params& p, LLView* parent)
{
    // Do rectangle munging to topleft layout first
    LLPanel::setupParamsForExport(p, parent);

    // Copy the rectangle out to apply layout constraints
    LLRect rect = p.rect;

    // Null out other settings
    p.rect.left.setProvided(false);
    p.rect.top.setProvided(false);
    p.rect.right.setProvided(false);
    p.rect.bottom.setProvided(false);

    // Explicitly set width/height
    p.rect.width.set( rect.getWidth(), true );
    p.rect.height.set( rect.getHeight(), true );

    // If you can't resize this floater, don't export min_height
    // and min_width
    bool can_resize = p.can_resize;
    if (!can_resize)
    {
        p.min_height.setProvided(false);
        p.min_width.setProvided(false);
    }
}

void LLFloater::initFromParams(const LLFloater::Params& p)
{
    // *NOTE: We have too many classes derived from LLFloater to retrofit them
    // all to pass in params via constructors.  So we use this method.

     // control_name, tab_stop, focus_lost_callback, initial_value, rect, enabled, visible
    LLPanel::initFromParams(p);

    // override any follows flags
    if (mPositioning != LLFloaterEnums::POSITIONING_SPECIFIED)
    {
        setFollows(FOLLOWS_NONE);
    }

    mTitle = p.title;
    mShortTitle = p.short_title;
    applyTitle();

    setCanTearOff(p.can_tear_off);
    setCanMinimize(p.can_minimize);
    setCanClose(p.can_close);
    setCanDock(p.can_dock);
    setCanResize(p.can_resize);
    setResizeLimits(p.min_width, p.min_height);
    mHasAuthoredMinWidth = p.min_width.isProvided();
    mHasAuthoredMinHeight = p.min_height.isProvided();

    mDragOnLeft = p.can_drag_on_left;
    mHeaderHeight = p.header_height;
    mLegacyHeaderHeight = p.legacy_header_height;
    mSingleInstance = p.single_instance;
    mReuseInstance = p.reuse_instance.isProvided() ? p.reuse_instance : p.single_instance;
    mIsReuseInitialized = p.reuse_instance.isProvided();

    mDefaultRelativeX = p.rel_x;
    mDefaultRelativeY = p.rel_y;

    mPositioning = p.positioning;
    mAutoClose = p.auto_close;

    mSaveRect = p.save_rect;
    if (p.save_visibility)
    {
        mVisibilityControl = "t"; // flag to build mVisibilityControl name once mInstanceName is set
    }
    if(p.save_dock_state)
    {
        mDocStateControl = "t"; // flag to build mDocStateControl name once mInstanceName is set
    }

    // open callback
    if (p.open_callback.isProvided())
    {
        setOpenCallback(initCommitCallback(p.open_callback));
    }
    // close callback
    if (p.close_callback.isProvided())
    {
        setCloseCallback(initCommitCallback(p.close_callback));
    }

    if (mDragHandle)
    {
        mDragHandle->setTitleVisible(p.show_title);
    }
}

boost::signals2::connection LLFloater::setMinimizeCallback( const commit_signal_t::slot_type& cb )
{
    if (!mMinimizeSignal) mMinimizeSignal = new commit_signal_t();
    return mMinimizeSignal->connect(cb);
}

boost::signals2::connection LLFloater::setOpenCallback( const commit_signal_t::slot_type& cb )
{
    return mOpenSignal.connect(cb);
}

boost::signals2::connection LLFloater::setCloseCallback( const commit_signal_t::slot_type& cb )
{
    return mCloseSignal.connect(cb);
}

bool LLFloater::initFloaterXML(LLXMLNodePtr node, LLView *parent, const std::string& filename, LLXMLNodePtr output_node)
{
    LL_PROFILE_ZONE_SCOPED;
    Params default_params(LLUICtrlFactory::getDefaultParams<LLFloater>());
    Params params(default_params);

    LLXUIParser parser;
    parser.readXUI(node, params, filename); // *TODO: Error checking

    std::string xml_filename = params.filename;

    if (!xml_filename.empty())
    {
        LLXMLNodePtr referenced_xml;

        if (output_node)
        {
            //if we are exporting, we want to export the current xml
            //not the referenced xml
            Params output_params;
            parser.readXUI(node, output_params, LLUICtrlFactory::getInstance()->getCurFileName());
            setupParamsForExport(output_params, parent);
            output_node->setName(node->getName()->mString);
            parser.writeXUI(output_node, output_params, LLInitParam::default_parse_rules(), &default_params);
            return true;
        }

        LLUICtrlFactory::instance().pushFileName(xml_filename);

        if (!LLUICtrlFactory::getLayeredXMLNode(xml_filename, referenced_xml))
        {
            LL_WARNS() << "Couldn't parse panel from: " << xml_filename << LL_ENDL;

            return false;
        }

        Params referenced_params;
        parser.readXUI(referenced_xml, referenced_params, LLUICtrlFactory::getInstance()->getCurFileName());
        params.fillFrom(referenced_params);

        // add children using dimensions from referenced xml for consistent layout
        setShape(params.rect);
        LLUICtrlFactory::createChildren(this, referenced_xml, child_registry_t::instance());

        LLUICtrlFactory::instance().popFileName();
    }


    if (output_node)
    {
        Params output_params(params);
        setupParamsForExport(output_params, parent);
        output_node->setName(node->getName()->mString);
        parser.writeXUI(output_node, output_params, LLInitParam::default_parse_rules(), &default_params);
    }

    // Default floater position to top-left corner of screen
    // However, some legacy floaters have explicit top or bottom
    // coordinates set, so respect their wishes.
    if (!params.rect.top.isProvided() && !params.rect.bottom.isProvided())
    {
        params.rect.top.set(0);
    }
    if (!params.rect.left.isProvided() && !params.rect.right.isProvided())
    {
        params.rect.left.set(0);
    }
    params.from_xui = true;
    applyXUILayout(params, parent, parent == gFloaterView ? gFloaterView->getSnapRect() : parent->getLocalRect());
    initFromParams(params);

    initFloater(params);

    LLMultiFloater* last_host = LLFloater::getFloaterHost();
    if (node->hasName("multi_floater"))
    {
        LLFloater::setFloaterHost((LLMultiFloater*) this);
    }

    LLUICtrlFactory::createChildren(this, node, child_registry_t::instance(), output_node);

    if (node->hasName("multi_floater"))
    {
        LLFloater::setFloaterHost(last_host);
    }

    // HACK: When we changed the header height to 25 pixels in Viewer 2, rather
    // than re-layout all the floaters we use this value in pixels to make the
    // whole floater bigger and change the top-left coordinate for widgets.
    // The goal is to eventually set mLegacyHeaderHeight to zero, which would
    // make the top-left corner for widget layout the same as the top-left
    // corner of the window's content area.  James
    S32 header_stretch = (mHeaderHeight - mLegacyHeaderHeight);
    if (header_stretch > 0)
    {
        // Stretch the floater vertically, don't move widgets
        LLRect rect = getRect();
        rect.mTop += header_stretch;

        // This will also update drag handle, title bar, close box, etc.
        setRect(rect);
    }

    bool result;
    result = postBuild();

    if (!result)
    {
        LL_ERRS() << "Failed to construct floater " << getName() << LL_ENDL;
    }

    mAeloFixedLayout = !mResizable;
    enableAurexaResize();
    applyRectControl(); // If we have a saved rect control, apply it
    gFloaterView->adjustToFitScreen(this, false); // Floaters loaded from XML should all fit on screen

    moveResizeHandlesToFront();

    applyDockState();

    return true; // *TODO: Error checking
}

bool LLFloater::isShown() const
{
    return ! isMinimized() && isInVisibleChain();
}

bool LLFloater::isDetachedAndNotMinimized()
{
    return !getHost() && !isMinimized();
}

/* static */
bool LLFloater::isShown(const LLFloater* floater)
{
    return floater && floater->isShown();
}

/* static */
bool LLFloater::isMinimized(const LLFloater* floater)
{
    return floater && floater->isMinimized();
}

/* static */
bool LLFloater::isVisible(const LLFloater* floater)
{
    return floater && floater->getVisible();
}

bool LLFloater::buildFromFile(const std::string& filename)
{
    LL_PROFILE_ZONE_SCOPED;
    LLXMLNodePtr root;

    if (!LLUICtrlFactory::getLayeredXMLNode(filename, root))
    {
        LL_WARNS() << "Couldn't find (or parse) floater from: " << filename << LL_ENDL;
        return false;
    }

    // root must be called floater
    if( !(root->hasName("floater") || root->hasName("multi_floater")) )
    {
        LL_WARNS() << "Root node should be named floater in: " << filename << LL_ENDL;
        return false;
    }

    bool res = true;

    LL_DEBUGS() << "Building floater " << filename << LL_ENDL;
    LLUICtrlFactory::instance().pushFileName(filename);
    {
        if (!getFactoryMap().empty())
        {
            LLPanel::sFactoryStack.push_front(&getFactoryMap());
        }

         // for local registry callbacks; define in constructor, referenced in XUI or postBuild
        getCommitCallbackRegistrar().pushScope();
        getEnableCallbackRegistrar().pushScope();

        res = initFloaterXML(root, getParent(), filename, NULL);

        setXMLFilename(filename);

        getCommitCallbackRegistrar().popScope();
        getEnableCallbackRegistrar().popScope();

        if (!getFactoryMap().empty())
        {
            LLPanel::sFactoryStack.pop_front();
        }
    }
    LLUICtrlFactory::instance().popFileName();

    return res;
}

void LLFloater::stackWith(LLFloater& other)
{
    static LLUICachedControl<S32> floater_offset ("UIFloaterOffset", 16);

    LLRect next_rect;
    if (other.getHost())
    {
        next_rect = other.getHost()->getRect();
    }
    else
    {
        next_rect = other.getRect();
    }
    next_rect.translate(floater_offset, -floater_offset);

    const LLRect& rect = getControlGroup()->getRect(mRectControl);
    if (rect.notEmpty() && !mDefaultRectForGroup && mResizable)
    {
        next_rect.setLeftTopAndSize(next_rect.mLeft, next_rect.mTop, llmax(mMinWidth, rect.getWidth()), llmax(mMinHeight, rect.getHeight()));
    }
    else
    {
        next_rect.setLeftTopAndSize(next_rect.mLeft, next_rect.mTop, getRect().getWidth(), getRect().getHeight());
    }
    setShape(next_rect);

    if (!other.getHost())
    {
        other.mPositioning = LLFloaterEnums::POSITIONING_CASCADE_GROUP;
        other.setFollows(FOLLOWS_LEFT | FOLLOWS_TOP);
    }
}

void LLFloater::applyRelativePosition()
{
    LLRect snap_rect = gFloaterView->getSnapRect();
    LLRect floater_view_screen_rect = gFloaterView->calcScreenRect();
    snap_rect.translate(floater_view_screen_rect.mLeft, floater_view_screen_rect.mBottom);
    LLRect floater_screen_rect = calcScreenRect();

    LLCoordGL new_center = mPosition.convert();
    LLCoordGL cur_center(floater_screen_rect.getCenterX(), floater_screen_rect.getCenterY());
    translate(new_center.mX - cur_center.mX, new_center.mY - cur_center.mY);
}


LLCoordFloater::LLCoordFloater(F32 x, F32 y, LLFloater& floater)
:   coord_t(x, y)
{
    mFloater = floater.getHandle();
}


LLCoordFloater::LLCoordFloater(const LLCoordCommon& other, LLFloater& floater)
{
    mFloater = floater.getHandle();
    convertFromCommon(other);
}

LLCoordFloater& LLCoordFloater::operator=(const LLCoordFloater& other)
{
    mFloater = other.mFloater;
    coord_t::operator =(other);
    return *this;
}

void LLCoordFloater::setFloater(LLFloater& floater)
{
    mFloater = floater.getHandle();
}

bool LLCoordFloater::operator==(const LLCoordFloater& other) const
{
    return mX == other.mX && mY == other.mY && mFloater == other.mFloater;
}

LLCoordCommon LL_COORD_FLOATER::convertToCommon() const
{
    const LLCoordFloater& self = static_cast<const LLCoordFloater&>(LLCoordFloater::getTypedCoords(*this));

    LLRect snap_rect = gFloaterView->getSnapRect();
    LLRect floater_view_screen_rect = gFloaterView->calcScreenRect();
    snap_rect.translate(floater_view_screen_rect.mLeft, floater_view_screen_rect.mBottom);

    LLFloater* floaterp = mFloater.get();
    const LLRect frame = floaterp ? floaterp->getSnapRect() : LLRect::null;
    S32 floater_width = frame.getWidth();
    S32 floater_height = frame.getHeight();
    LLCoordCommon out;
    if (self.mX < -0.5f)
    {
        out.mX = ll_round(rescale(self.mX, -1.f, -0.5f, (F32)(snap_rect.mLeft - (floater_width - FLOATER_MIN_VISIBLE_PIXELS)), (F32)snap_rect.mLeft));
    }
    else if (self.mX > 0.5f)
    {
        out.mX = ll_round(rescale(self.mX, 0.5f, 1.f, (F32)(snap_rect.mRight - floater_width), (F32)(snap_rect.mRight - FLOATER_MIN_VISIBLE_PIXELS)));
    }
    else
    {
        out.mX = ll_round(rescale(self.mX, -0.5f, 0.5f, (F32)snap_rect.mLeft, (F32)(snap_rect.mRight - floater_width)));
    }

    if (self.mY < -0.5f)
    {
        out.mY = ll_round(rescale(self.mY, -1.f, -0.5f, (F32)(snap_rect.mBottom - (floater_height - FLOATER_MIN_VISIBLE_PIXELS)), (F32)snap_rect.mBottom));
    }
    else if (self.mY > 0.5f)
    {
        out.mY = ll_round(rescale(self.mY, 0.5f, 1.f, (F32)(snap_rect.mTop - floater_height), (F32)(snap_rect.mTop - FLOATER_MIN_VISIBLE_PIXELS)));
    }
    else
    {
        out.mY = ll_round(rescale(self.mY, -0.5f, 0.5f, (F32)snap_rect.mBottom, (F32)(snap_rect.mTop - floater_height)));
    }

    // return center point instead of lower left
    out.mX += floater_width / 2;
    out.mY += floater_height / 2;

    return out;
}

void LL_COORD_FLOATER::convertFromCommon(const LLCoordCommon& from)
{
    LLCoordFloater& self = static_cast<LLCoordFloater&>(LLCoordFloater::getTypedCoords(*this));
    LLRect snap_rect = gFloaterView->getSnapRect();
    LLRect floater_view_screen_rect = gFloaterView->calcScreenRect();
    snap_rect.translate(floater_view_screen_rect.mLeft, floater_view_screen_rect.mBottom);


    LLFloater* floaterp = mFloater.get();
    const LLRect frame = floaterp ? floaterp->getSnapRect() : LLRect::null;
    S32 floater_width = frame.getWidth();
    S32 floater_height = frame.getHeight();

    S32 from_x = from.mX - floater_width / 2;
    S32 from_y = from.mY - floater_height / 2;

    if (from_x < snap_rect.mLeft)
    {
        self.mX = rescale((F32)from_x, (F32)(snap_rect.mLeft - (floater_width - FLOATER_MIN_VISIBLE_PIXELS)), (F32)snap_rect.mLeft, -1.f, -0.5f);
    }
    else if (from_x + floater_width > snap_rect.mRight)
    {
        self.mX = rescale((F32)from_x, (F32)(snap_rect.mRight - floater_width), (F32)(snap_rect.mRight - FLOATER_MIN_VISIBLE_PIXELS), 0.5f, 1.f);
    }
    else
    {
        self.mX = rescale((F32)from_x, (F32)snap_rect.mLeft, (F32)(snap_rect.mRight - floater_width), -0.5f, 0.5f);
    }

    if (from_y < snap_rect.mBottom)
    {
        self.mY = rescale((F32)from_y, (F32)(snap_rect.mBottom - (floater_height - FLOATER_MIN_VISIBLE_PIXELS)), (F32)snap_rect.mBottom, -1.f, -0.5f);
    }
    else if (from_y + floater_height > snap_rect.mTop)
    {
        self.mY = rescale((F32)from_y, (F32)(snap_rect.mTop - floater_height), (F32)(snap_rect.mTop - FLOATER_MIN_VISIBLE_PIXELS), 0.5f, 1.f);
    }
    else
    {
        self.mY = rescale((F32)from_y, (F32)snap_rect.mBottom, (F32)(snap_rect.mTop - floater_height), -0.5f, 0.5f);
    }
}
