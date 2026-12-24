/**
 * @file lldraghandle.cpp
 * @brief LLDragHandle base class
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

// A widget for dragging a view around the screen using the mouse.

#include "linden_common.h"

#include "lldraghandle.h"
#include "llfloater.h"
#include "llaelopocketdrag.h"
#include "llaeloappearance.h"
#include "llaurexaglass.h"

#include "llmath.h"

//#include "llviewerwindow.h"
#include "llui.h"
#include "llmenugl.h"
#include "lltextbox.h"
#include "llcontrol.h"
#include "llfontgl.h"
#include "llwindow.h"
#include "llfocusmgr.h"
#include "lluictrlfactory.h"

const S32 LEADING_PAD = 5;
const S32 TITLE_HPAD = 8;
const S32 BORDER_PAD = 1;
const S32 LEFT_PAD = BORDER_PAD + TITLE_HPAD + LEADING_PAD;

S32 LLDragHandle::sSnapMargin = 5;

LLDragHandle::LLDragHandle(const LLDragHandle::Params& p)
:   LLView(p),
    mDragLastScreenX( 0 ),
    mDragLastScreenY( 0 ),
    mLastMouseScreenX( 0 ),
    mLastMouseScreenY( 0 ),
    mTitleBox( NULL ),
    mMaxTitleWidth( 0 ),
    mForeground( true ),
    mDragHighlightColor(p.drag_highlight_color()),
    mDragShadowColor(p.drag_shadow_color()),
    mFont(p.font),
    mLabelVPad(p.label_vpad())

{
    static LLUICachedControl<S32> snap_margin ("SnapMargin", 0);
    sSnapMargin = snap_margin;
}

LLDragHandle::~LLDragHandle()
{
    gFocusMgr.removeKeyboardFocusWithoutCallback(this);
    removeChild(mTitleBox);
    delete mTitleBox;
}

void LLDragHandle::initFromParams(const LLDragHandle::Params& p)
{
    LLView::initFromParams(p);
    setTitle( p.label );
}

void LLDragHandle::setTitleVisible(bool visible)
{
    if(mTitleBox)
    {
        mTitleBox->setVisible(visible);
    }
}

void LLDragHandleTop::setTitle(const std::string& title)
{
    std::string trimmed_title = title;
    LLStringUtil::trim(trimmed_title);

    if( mTitleBox )
    {
        mTitleBox->setText(trimmed_title);
    }
    else
    {
        LLTextBox::Params params;
        params.name("Drag Handle Title");
        params.rect(getRect());
        params.initial_value(trimmed_title);
        params.font(mFont);
        params.follows.flags(FOLLOWS_TOP | FOLLOWS_LEFT | FOLLOWS_RIGHT);
        params.font_shadow(LLFontGL::NO_SHADOW);
        params.use_ellipses = true;
        params.parse_urls = false; //cancel URL replacement in floater title
        mTitleBox = LLUICtrlFactory::create<LLTextBox> (params);
        addChild( mTitleBox );
    }

    reshapeTitleBox();
}


std::string LLDragHandleTop::getTitle() const
{
    return mTitleBox == NULL ? LLStringUtil::null : mTitleBox->getText();
}


void LLDragHandleLeft::setTitle(const std::string& )
{
    if( mTitleBox )
    {
        removeChild(mTitleBox);
        delete mTitleBox;
        mTitleBox = NULL;
    }
    /* no title on left edge */
}


std::string LLDragHandleLeft::getTitle() const
{
    return LLStringUtil::null;
}


void LLDragHandleTop::draw()
{
    /* Disable lines.  Can drag anywhere in most windows.  JC
    if( getVisible() && getEnabled() && mForeground)
    {
        const S32 BORDER_PAD = 2;
        const S32 HPAD = 2;
        const S32 VPAD = 2;
        S32 left = BORDER_PAD + HPAD;
        S32 top = getRect().getHeight() - 2 * VPAD;
        S32 right = getRect().getWidth() - HPAD;
//      S32 bottom = VPAD;

        // draw lines for drag areas

        const S32 LINE_SPACING = (DRAG_HANDLE_HEIGHT - 2 * VPAD) / 4;
        S32 line = top - LINE_SPACING;

        LLRect title_rect = mTitleBox->getRect();
        S32 title_right = title_rect.mLeft + mTitleWidth;
        bool show_right_side = title_right < getRect().getWidth();

        for( S32 i=0; i<4; i++ )
        {
            gl_line_2d(left, line+1, title_rect.mLeft - LEADING_PAD, line+1, mDragHighlightColor);
            if( show_right_side )
            {
                gl_line_2d(title_right, line+1, right, line+1, mDragHighlightColor);
            }

            gl_line_2d(left, line, title_rect.mLeft - LEADING_PAD, line, mDragShadowColor);
            if( show_right_side )
            {
                gl_line_2d(title_right, line, right, line, mDragShadowColor);
            }
            line -= LINE_SPACING;
        }
    }
    */

    // Colorize the text to match the frontmost state
    if (mTitleBox)
    {
        const bool themed = AurexaGlass::drawPackSurface && AurexaGlass::enabled(this);
        const auto* owner=dynamic_cast<LLFloater*>(getParent());
        const bool framed=owner&&owner->hasIllustratedFrame();
        const auto style = AurexaGlass::premiumStyle();
        const bool isoline = owner && AeloNativePremium::isSignature(style) && AurexaGlass::enabled(owner);
        const bool desktop = owner && owner->hasDesktopCaption();
        mTitleBox->setEnabled(getForeground() || themed || framed || isoline || desktop);
        if (desktop)
        {
            const auto& theme = AeloStandard::look;
            mTitleBox->setColor(getForeground() ? theme.ink : theme.muted);
        }
        else if (isoline)
        {
            const auto page = AeloNativePremium::Isoline::paper(style);
            mTitleBox->setColor(getForeground() ? page.ink : page.muted);
        }
        else if(framed&&!owner->hasArtworkHeader()&&mTitleBox->getVisible())
        {
            // The mounted title tab can be shorter than the native text at compact
            // scale. Back only the visible caption, keeping adjacent hardware and buttons free.
            const LLRect title=mTitleBox->getRect();
            const auto* font=mFont?mFont:LLFontGL::getFontSansSerif();
            const S32 labelWidth=llmin(title.getWidth(),font->getWidth(mTitleBox->getText()));
            const F32 opacity=getDrawContext().mAlpha;
            const auto paper=AeloReference::active?AeloNativePremium::referenceInk(AeloReference::active->body):AeloAppearance::tokens.surface;
            if(labelWidth>0){const LLRect matte(title.mLeft-2,llmin(getRect().getHeight(),title.mTop+1),
                title.mLeft+labelWidth+2,llmax(0,title.mBottom-1));
                AurexaProfileDraw::rounded(matte,2.f,paper%(opacity*.94f),paper%(opacity*.94f));}
            const auto ink=AeloReference::active?AeloNativePremium::referenceInk(AeloReference::active->ink):AeloAppearance::tokens.ink;
            mTitleBox->setColor(ink%(getForeground()?1.f:.82f));
        }
        else if(AeloAtelier::active&&framed)
            mTitleBox->setColor(AeloAppearance::rgb(AeloAtelier::active->ink)%(getForeground()?1.f:.82f));
        else if(AeloReference::active&&framed)
        {
            mTitleBox->setColor(AeloNativePremium::referenceInk(AeloReference::active->titleInk,getForeground()?1.f:.82f));
            if (std::string_view(AeloReference::active->id)=="ink_mischief" && mTitleBox->getVisible())
            {
                const LLRect title=mTitleBox->getRect();
                const auto* face=LLFontGL::getFont(LLFontDescriptor("AeloInk","Large",LLFontGL::NORMAL));
                const S32 length=face ? llmin(title.getWidth(),face->getWidth(mTitleBox->getText())) : 0;
                const S32 x=title.mLeft, y=title.mBottom-2;
                if (length>10 && y>=3)
                {
                    const auto red=AeloAppearance::rgb(0xCE4625) % getDrawContext().mAlpha;
                    gl_line_2d(x,y-1,x+length-2,y+1,red);
                    gl_line_2d(x+length/4,y-2,x+3*length/4,y,red);
                }
            }
        }
        else if (themed) mTitleBox->setColor(getForeground() ? AurexaGlass::packInk : AurexaGlass::packMuted);
        else if (AurexaGlass::enabled(this))
            mTitleBox->setColor(getForeground() ? AeloAppearance::tokens.ink : AeloAppearance::tokens.muted);
    }

    LLView::draw();
}


// assumes GL state is set for 2D
void LLDragHandleLeft::draw()
{
    /* Disable lines.  Can drag anywhere in most windows. JC
    if( getVisible() && getEnabled() && mForeground )
    {
        const S32 BORDER_PAD = 2;
//      const S32 HPAD = 2;
        const S32 VPAD = 2;
        const S32 LINE_SPACING = 3;

        S32 left = BORDER_PAD + LINE_SPACING;
        S32 top = getRect().getHeight() - 2 * VPAD;
//      S32 right = getRect().getWidth() - HPAD;
        S32 bottom = VPAD;

        // draw lines for drag areas

        // no titles yet
        //LLRect title_rect = mTitleBox->getRect();
        //S32 title_right = title_rect.mLeft + mTitleWidth;
        //bool show_right_side = title_right < getRect().getWidth();

        S32 line = left;
        for( S32 i=0; i<4; i++ )
        {
            gl_line_2d(line, top, line, bottom, mDragHighlightColor);

            gl_line_2d(line+1, top, line+1, bottom, mDragShadowColor);

            line += LINE_SPACING;
        }
    }
    */

    // Colorize the text to match the frontmost state
    if (mTitleBox)
    {
        mTitleBox->setEnabled(getForeground());
    }

    LLView::draw();
}

void LLDragHandleTop::reshapeTitleBox()
{
    if( ! mTitleBox)
    {
        return;
    }
    const auto* floater=dynamic_cast<LLFloater*>(getParent());
    const bool isoline = floater && AeloNativePremium::isSignature(AurexaGlass::premiumStyle()) && AurexaGlass::enabled(floater);
    const bool editorial=AeloEditorial::active&&floater&&floater->hasArtworkHeader();
    const bool crafted=AeloCrafted::enabled()&&floater&&floater->hasArtworkHeader();
    const bool sample=crafted&&AeloCrafted::active==AeloCrafted::Theme::SampleRoom;
    const auto* atelier=floater&&floater->hasArtworkHeader()?AeloAtelier::active:nullptr;
    const bool serif=atelier && (atelier->id=="blush_index" || atelier->id=="archive" ||
        atelier->id=="milk_and_honey" || atelier->id=="oxblood");
    const bool reference=AeloReference::active&&floater&&floater->hasArtworkHeader();
    const LLFontGL* font=reference&&std::string_view(AeloReference::active->id)=="ink_mischief"?LLFontGL::getFont(LLFontDescriptor("AeloInk","Large",LLFontGL::NORMAL)):
        editorial||sample||serif||(reference&&AeloReference::active->serif)?LLFontGL::getFont(LLFontDescriptor("AurexaCafe","Large",LLFontGL::BOLD)):
        atelier?LLFontGL::getFont(LLFontDescriptor("SansSerif","Large",LLFontGL::BOLD)):
        crafted||reference?LLFontGL::getFont(LLFontDescriptor("SansSerif","Medium",LLFontGL::BOLD)):mFont;
    const F32 craftedScale=crafted?AeloCrafted::windowScale(AeloCrafted::active,F32(floater->getRect().getWidth()),F32(floater->getRect().getHeight())):1.f;
    if(sample)
        // On a small window the label is small too; keep the words between its stitches.
        for(const char* size:{"Medium","Small"})
            if(!font||F32(font->getLineHeight())>AeloCrafted::TitleLabel::stitched*craftedScale)
                font=LLFontGL::getFont(LLFontDescriptor("AurexaCafe",size,LLFontGL::BOLD));
    if (isoline) font = AeloNativePremium::isMeridian(AurexaGlass::premiumStyle()) ?
        AeloNativePremium::Meridian::titleFace(llmin(floater->getHeaderHeight(),getRect().getHeight())) :
        LLFontGL::getFontSansSerifBold();
    if(!font)font=LLFontGL::getFontSansSerif();
    mTitleBox->setFont(font);
    S32 title_width = getRect().getWidth();
    title_width -= LEFT_PAD + 2 * BORDER_PAD + getButtonsRect().getWidth();
    S32 title_height = font->getLineHeight();
    LLRect title_rect;
    title_rect.setLeftTopAndSize(
        LEFT_PAD,
        getRect().getHeight() - mLabelVPad,
        title_width,
        title_height);

    if (floater && floater->hasDesktopCaption())
    {
        const bool mac = AeloStandard::mac();
        const auto buttons = getButtonsRect();
        const S32 width = getRect().getWidth();
        S32 start = 12, end = width - 12;
        if (buttons.getWidth() > 0)
        {
            if (mac || AurexaGlass::leftWindowControls()) start = llmax(start, buttons.mRight + 6);
            else end = llmin(end, buttons.mLeft - 6);
        }
        if (mac && end > start)
        {
            // Center relative to the window, moving the title only as far
            // as its real text width requires to clear the traffic lights.
            const S32 span = llmin(end - start, S32(font->getWidth(mTitleBox->getText())) + 4);
            start = llclamp((width - span) / 2, start, end - span);
            end = start + span;
        }
        const S32 caption = llmin(floater->getHeaderHeight(), getRect().getHeight());
        title_rect.setLeftTopAndSize(start, getRect().getHeight() - llmax(0, (caption - title_height) / 2),
                                    llmax(0, end - start), title_height);
        mTitleBox->setHAlign(mac ? LLFontGL::HCENTER : LLFontGL::LEFT);
    }
    else if (isoline)
    {
        const auto buttons = getButtonsRect();
        S32 start = 14, end = getRect().getWidth() - 14;
        if (buttons.getWidth() > 0)
        {
            if (AurexaGlass::leftWindowControls()) start = llmax(start, buttons.mRight + 8);
            else end = llmin(end, buttons.mLeft - 8);
        }
        const S32 caption = llmin(floater->getHeaderHeight(), getRect().getHeight());
        title_rect.setLeftTopAndSize(start, getRect().getHeight() - llmax(0, (caption - title_height) / 2),
                                    llmax(0, end - start), title_height);
        mTitleBox->setHAlign(LLFontGL::LEFT);
    }
    else if (AurexaGlass::leftWindowControls() || AeloPixelBlush::active)
    {
        const bool centered = AurexaGlass::macOS();
        const auto buttons = getButtonsRect();
        const S32 padding = 12;
        S32 start = AeloPixelBlush::active ? 64 : padding, end = getRect().getWidth() - padding;
        if (AurexaGlass::leftWindowControls() && buttons.getWidth() > 0)
        {
            start = llmax(start, buttons.mRight + padding);
        }
        else if (AeloPixelBlush::active && buttons.getWidth() > 0)
            end = llmin(end,buttons.mLeft-padding);
        if (centered)
        {
            const S32 symmetrical = llmax(start, getRect().getWidth() - end);
            if (getRect().getWidth() > symmetrical * 2 + 24)
            {
                start = symmetrical;
                end = getRect().getWidth() - symmetrical;
            }
        }
        title_rect.mLeft = start;
        title_rect.mRight = llmax(start, end);
        mTitleBox->setHAlign(centered ? LLFontGL::HCENTER : LLFontGL::LEFT);
    }
    else mTitleBox->setHAlign(LLFontGL::LEFT);

    if (AeloPixelBlush::active) title_rect.translate(0,-4);
    if(editorial)
    {
        const auto buttons=getButtonsRect();
        const F32 scale=AeloEditorial::windowScale(F32(floater->getRect().getWidth()),F32(floater->getRect().getHeight()));
        const S32 left=ll_round(152.f*scale);
        title_rect.mLeft=AurexaGlass::leftWindowControls()?llmax(left,buttons.mRight+12):left;
        title_rect.mRight=ll_round(552.f*scale);
        if(!AurexaGlass::leftWindowControls()&&buttons.getWidth()>0)title_rect.mRight=llmin(title_rect.mRight,buttons.mLeft-8);
        title_rect.mRight=llmax(title_rect.mLeft,title_rect.mRight);
        title_rect.mTop=getRect().getHeight()-llmax(3,ll_round(98.f*scale-F32(title_height)*.5f));title_rect.mBottom=title_rect.mTop-title_height;
        mTitleBox->setHAlign(LLFontGL::LEFT);
    }
    if(crafted)
    {
        const auto buttons=getButtonsRect();
        namespace Label=AeloCrafted::TitleLabel;
        const F32 scale=craftedScale;
        const S32 left=ll_round((sample?Label::left:113.f)*scale);
        title_rect.mLeft=AurexaGlass::leftWindowControls()?llmax(left,buttons.mRight+12):left;
        // Sample Room's label grows to the right for a long title; see LLFloater::draw().
        title_rect.mRight=sample?llmin(getRect().getWidth()-ll_round(90.f*scale),
            llmax(ll_round(Label::right*scale),title_rect.mLeft+S32(font->getWidth(mTitleBox->getText()))+2)):getRect().getWidth()-left;
        if(!AurexaGlass::leftWindowControls()&&buttons.getWidth()>0)title_rect.mRight=llmin(title_rect.mRight,buttons.mLeft-8-(sample?ll_round(24.f*scale):0));
        title_rect.mRight=llmax(title_rect.mLeft,title_rect.mRight);
        title_rect.mTop=getRect().getHeight()-llmax(3,sample?ll_round(Label::middle*scale-F32(title_height)*.5f):ll_round(24.f*scale));title_rect.mBottom=title_rect.mTop-title_height;
        mTitleBox->setHAlign(sample?LLFontGL::LEFT:LLFontGL::HCENTER);
    }

    if(atelier)
    {
        const auto buttons=getButtonsRect();
        const S32 margin=atelier->id=="blush_index"?27:19;
        title_rect.mLeft=margin;
        title_rect.mRight=getRect().getWidth()-llmin(205,getRect().getWidth()/2);
        if(buttons.getWidth()>0)
        {
            if(AurexaGlass::leftWindowControls())title_rect.mLeft=llmax(margin,buttons.mRight+5);
            else title_rect.mRight=llmin(title_rect.mRight,buttons.mLeft-5);
        }
        title_rect.mRight=llmax(title_rect.mLeft,title_rect.mRight);
        title_rect.mTop=getRect().getHeight()-AeloNativePremium::Atelier::titleHeight/2+title_height/2;
        title_rect.mBottom=title_rect.mTop-title_height;
        mTitleBox->setHAlign(LLFontGL::LEFT);
    }
    if(reference)
    {
        const auto buttons=getButtonsRect();
        const F32 fit=AeloReference::windowFitRatio(*AeloReference::active,F32(floater->getRect().getWidth()),F32(floater->getRect().getHeight()));
        const S32 ornament=ll_round(AeloReference::windowTitleLeft(*AeloReference::active,fit));
        title_rect.mLeft=AurexaGlass::leftWindowControls()?llmax(ornament,buttons.mRight+12):ornament;
        title_rect.mRight = getRect().getWidth() - 34;
        if (!AurexaGlass::leftWindowControls() && buttons.getWidth() > 0)
            title_rect.mRight = llmin(title_rect.mRight, buttons.mLeft - 10);
        title_rect.mRight=llmax(title_rect.mLeft,title_rect.mRight);
        title_rect.mTop=getRect().getHeight()-AeloReference::windowTitleTop(*AeloReference::active,title_height,fit);
        title_rect.mBottom=title_rect.mTop-title_height;
        mTitleBox->setHAlign(LLFontGL::LEFT);
    }
    if(floater&&floater->hasIllustratedFrame()&&!floater->hasArtworkHeader())
    {
        const auto buttons=getButtonsRect();
        const float scale=floater->artworkFrameScale();
        const S32 margin=AeloReference::active?ll_round(AeloReference::windowTitleLeft(*AeloReference::active)*scale):
            ll_round((AeloEditorial::active?54.f:42.f)*scale);
        title_rect.mLeft=llmax(8,margin);
        title_rect.mRight=getRect().getWidth()-8;
        if(buttons.getWidth()>0){if(AurexaGlass::leftWindowControls())title_rect.mLeft=llmax(title_rect.mLeft,buttons.mRight+5);
            else title_rect.mRight=llmin(title_rect.mRight,buttons.mLeft-5);}
        title_rect.mRight=llmax(title_rect.mLeft,title_rect.mRight);
        // The handle covers the whole window; the title belongs in its title bar.
        title_rect.mTop=getRect().getHeight()-llmax(0,(floater->getHeaderHeight()-title_height)/2);
        title_rect.mBottom=title_rect.mTop-title_height;
        mTitleBox->setHAlign(LLFontGL::LEFT);
    }
    // calls reshape on mTitleBox
    mTitleBox->setShape( title_rect );
}

void LLDragHandleTop::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLView::reshape(width, height, called_from_parent);
    reshapeTitleBox();
}

void LLDragHandleLeft::reshape(S32 width, S32 height, bool called_from_parent)
{
    LLView::reshape(width, height, called_from_parent);
}

//-------------------------------------------------------------
// UI event handling
//-------------------------------------------------------------

bool LLDragHandle::handleMouseDown(S32 x, S32 y, MASK mask)
{
    // Route future Mouse messages here preemptively.  (Release on mouse up.)
    // No handler needed for focus lost since this clas has no state that depends on it.
    gFocusMgr.setMouseCapture(this);

    localPointToScreen(x, y, &mDragLastScreenX, &mDragLastScreenY);
    if (auto* window = dynamic_cast<LLFloater*>(getParent()); window && window->finishOriginOpening())
        LLUI::getInstance()->getMousePositionScreen(&mDragLastScreenX, &mDragLastScreenY);
    mLastMouseScreenX = mDragLastScreenX;
    mLastMouseScreenY = mDragLastScreenY;
    if (AeloPocketDrag::active)
        if (auto* window = dynamic_cast<LLFloater*>(getParent()))
            AeloPocketDrag::active->startPocketDrag(*window, mDragLastScreenX, mDragLastScreenY);

    // Note: don't pass on to children
    return true;
}


bool LLDragHandle::handleMouseUp(S32 x, S32 y, MASK mask)
{
    if( hasMouseCapture() )
    {
        if (AeloPocketDrag::active)
            if (auto* window = dynamic_cast<LLFloater*>(getParent()))
            {
                S32 screenX, screenY;
                localPointToScreen(x, y, &screenX, &screenY);
                AeloPocketDrag::active->endPocketDrag(*window, screenX, screenY);
            }
        // Release the mouse
        gFocusMgr.setMouseCapture( NULL );
    }

    // Note: don't pass on to children
    return true;
}


bool LLDragHandle::handleHover(S32 x, S32 y, MASK mask)
{
    bool    handled = false;

    // We only handle the click if the click both started and ended within us
    if( hasMouseCapture() )
    {
        S32 screen_x;
        S32 screen_y;
        localPointToScreen(x, y, &screen_x, &screen_y);

        // Resize the parent
        S32 delta_x = screen_x - mDragLastScreenX;
        S32 delta_y = screen_y - mDragLastScreenY;

        // if dragging a docked floater we want to undock
        LLFloater * parent = dynamic_cast<LLFloater *>(getParent());
        if (parent && parent->isDocked())
        {
            const S32 SLOP = 12;

            if (delta_y <= -SLOP ||
                delta_y >= SLOP)
            {
                parent->setDocked(false, false);
                return true;
            }
            else
            {
                return false;
            }
        }

        LLRect original_rect = getParent()->getRect();
        LLRect translated_rect = getParent()->getRect();
        translated_rect.translate(delta_x, delta_y);
        // temporarily slam dragged window to new position
        getParent()->setRect(translated_rect);
        S32 pre_snap_x = getParent()->getRect().mLeft;
        S32 pre_snap_y = getParent()->getRect().mBottom;
        mDragLastScreenX = screen_x;
        mDragLastScreenY = screen_y;

        LLRect new_rect;
        LLCoordGL mouse_dir;
        // use hysteresis on mouse motion to preserve user intent when mouse stops moving
        mouse_dir.mX = (screen_x == mLastMouseScreenX) ? mLastMouseDir.mX : screen_x - mLastMouseScreenX;
        mouse_dir.mY = (screen_y == mLastMouseScreenY) ? mLastMouseDir.mY : screen_y - mLastMouseScreenY;
        mLastMouseDir = mouse_dir;
        mLastMouseScreenX = screen_x;
        mLastMouseScreenY = screen_y;

        LLView* snap_view = getParent()->findSnapRect(new_rect, mouse_dir, SNAP_PARENT_AND_SIBLINGS, sSnapMargin);

        getParent()->setSnappedTo(snap_view);
        delta_x = new_rect.mLeft - pre_snap_x;
        delta_y = new_rect.mBottom - pre_snap_y;
        translated_rect.translate(delta_x, delta_y);

        // restore original rect so delta are detected, then call user reshape method to handle snapped floaters, etc
        getParent()->setRect(original_rect);
        getParent()->setShape(translated_rect, true);

        mDragLastScreenX += delta_x;
        mDragLastScreenY += delta_y;

        getWindow()->setCursor(UI_CURSOR_ARROW);
        LL_DEBUGS("UserInput") << "hover handled by " << getName() << " (active)" <<LL_ENDL;
        handled = true;
    }
    else
    {
        getWindow()->setCursor(UI_CURSOR_ARROW);
        LL_DEBUGS("UserInput") << "hover handled by " << getName() << " (inactive)" << LL_ENDL;
        handled = true;
    }

    // Note: don't pass on to children

    return handled;
}

void LLDragHandle::setValue(const LLSD& value)
{
    setTitle(value.asString());
}
