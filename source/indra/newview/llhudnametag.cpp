/**
 * @file llhudnametag.cpp
 * @brief Name tags for avatars
 * @author James Cook
 *
 * $LicenseInfo:firstyear=2010&license=viewerlgpl$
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

#include "llviewerprecompiledheaders.h"
#include "llaelophotostudio.h"
#include "llaelomaterialize.h"
#include <cstdlib>
#include "llaurexaglass.h"
#include "llaurexashop.h"
#include "rpsocial.h"
#include "llaurexachatstyle.h"
#include "llaurexaconversation.h"

#include "llhudnametag.h"
#include "llaelonametagscale.h"

#include "llrender.h"
#include "lltracerecording.h"

#include "llagent.h"
#include "llviewercontrol.h"
#include "llcriticaldamp.h"
#include "lldrawable.h"
#include "llfontgl.h"
#include "llglheaders.h"
#include "llhudrender.h"
#include "llui.h"
#include "llviewercamera.h"
#include "llviewerregion.h"
#include "llviewertexturelist.h"
#include "llviewerobject.h"
#include "llviewerwindow.h"
#include "llstatusbar.h"
#include "llmenugl.h"
#include "pipeline.h"
#include <boost/tokenizer.hpp>

extern bool gSnapshot;

const F32 SPRING_STRENGTH = 0.7f;
const F32 HORIZONTAL_PADDING = 16.f;
const F32 VERTICAL_PADDING = 12.f;
const F32 LINE_PADDING = 3.f;           // aka "leading"
const F32 BUFFER_SIZE = 2.f;
const S32 NUM_OVERLAP_ITERATIONS = 10;
const F32 POSITION_DAMPING_TC = 0.2f;
const F32 MAX_STABLE_CAMERA_VELOCITY = 0.1f;
const F32 LOD_0_SCREEN_COVERAGE = 0.15f;
const F32 LOD_1_SCREEN_COVERAGE = 0.30f;
const F32 LOD_2_SCREEN_COVERAGE = 0.40f;
const F32 LOD_2_RETURN_COVERAGE = 0.36f; // a little more room to come back, so tags don't flicker

std::set<LLPointer<LLHUDNameTag> > LLHUDNameTag::sTextObjects;
std::vector<LLPointer<LLHUDNameTag> > LLHUDNameTag::sVisibleTextObjects;
bool LLHUDNameTag::sDisplayText = true ;
const F32 LLHUDNameTag::NAMETAG_MAX_WIDTH = 298.f;
const F32 LLHUDNameTag::HUD_TEXT_MAX_WIDTH = 190.f;

// Badges that have a row of their own under the plate: the room around them,
// and the clear air above it. The artwork of a tag hangs over the plate's edge.
const S32 BADGE_ROW_SIDE = 7, BADGE_ROW_EDGE = 3;
static F32 badge_row_gap(const LLUUID& avatar)
{
    return AurexaShop::nameTagEquipped(avatar) ? F32(AurexaChat::nameArtGutter) : AurexaChat::nameOutsideGap;
}

bool llhudnametag_further_away::operator()(const LLPointer<LLHUDNameTag>& lhs, const LLPointer<LLHUDNameTag>& rhs) const
{
    return lhs->getDistance() > rhs->getDistance();
}


LLHUDNameTag::LLHUDNameTag(const U8 type)
:   LLHUDObject(type),
    mDoFade(true),
    mFadeDistance(8.f),
    mFadeRange(4.f),
    mLastDistance(0.f),
    mZCompare(true),
    mVisibleOffScreen(false),
    mOffscreen(false),
    mColor(1.f, 1.f, 1.f, 1.f),
//  mScale(),
    mWidth(0.f),
    mHeight(0.f),
    mFontp(LLFontGL::getFontSansSerifSmall()),
    mBoldFontp(LLFontGL::getFontSansSerifBold()),
    mSoftScreenRect(),
    mPositionAgent(),
    mPositionOffset(),
    mMass(10.f),
    mMaxLines(10),
    mOffsetY(0),
    mRadius(0.1f),
    mTextSegments(),
    mLabelSegments(),
    mTextAlignment(ALIGN_TEXT_CENTER),
    mVertAlignment(ALIGN_VERT_CENTER),
    mLOD(0),
    mHidden(false)
{
    mAccountBadges = std::make_unique<RPSocial::BadgeRow>();
    LLPointer<LLHUDNameTag> ptr(this);
    sTextObjects.insert(ptr);

    mRoundedRectImgp = LLUI::getUIImage("Rounded_Rect");
    mRoundedRectTopImgp = LLUI::getUIImage("Rounded_Rect_Top");
}

LLHUDNameTag::~LLHUDNameTag()
{
}


bool LLHUDNameTag::lineSegmentIntersect(const LLVector4a& start, const LLVector4a& end, LLVector4a& intersection, bool debug_render)
{
    if (!mVisible || mHidden)
    {
        return false;
    }

    // don't pick text that isn't bound to a viewerobject
    if (!mSourceObject || mSourceObject->mDrawable.isNull())
    {
        return false;
    }

    F32 alpha_factor = 1.f;
    LLColor4 text_color = mColor;
    static LLCachedControl<bool> stable_labels(gSavedSettings,"AurexaStableOverhead",true);
    if (mDoFade && !stable_labels)
    {
        if (mLastDistance > mFadeDistance)
        {
            alpha_factor = llmax(0.f, 1.f - (mLastDistance - mFadeDistance)/mFadeRange);
            text_color.mV[3] = text_color.mV[3]*alpha_factor;
        }
    }
    if (text_color.mV[3] < 0.01f)
    {
        return false;
    }

    mOffsetY = lltrunc(mHeight * ((mVertAlignment == ALIGN_VERT_CENTER) ? 0.5f : 1.f));

    LLVector3 position = mPositionAgent;

    if (mSourceObject)
    { //get intersection of eye through mPositionAgent to plane of source object
        //using this position keeps the camera from focusing on some seemingly random
        //point several meters in front of the nametag
        const LLVector3& p = mSourceObject->getPositionAgent();
        const LLVector3& n = LLViewerCamera::getInstance()->getAtAxis();
        const LLVector3& eye = LLViewerCamera::getInstance()->getOrigin();

        LLVector3 ray = position-eye;
        ray.normalize();

        LLVector3 delta = p-position;
        F32 dist = delta*n;
        F32 dt =  dist/(ray*n);
        position += ray*dt;
    }

    // scale screen size of borders down

    LLVector3 x_pixel_vec;
    LLVector3 y_pixel_vec;

    LLViewerCamera::getInstance()->getPixelVectors(position, y_pixel_vec, x_pixel_vec);

    LLCoordGL screen_pos;
    LLViewerCamera::getInstance()->projectPosAgentToScreen(position, screen_pos, false);

    LLVector2 screen_offset;
    screen_offset = updateScreenPos(mPositionOffset);

    LLVector3 render_position = position
            + (x_pixel_vec * screen_offset.mV[VX])
            + (y_pixel_vec * screen_offset.mV[VY]);
    x_pixel_vec *= mTagScale;
    y_pixel_vec *= mTagScale;


    auto hit = [&](F32 width, F32 height, F32 bottom) {
        if (width <= 0.f || height <= 0.f) return false;
        const LLVector3 origin = render_position - width * .5f * x_pixel_vec +
            (mOffsetY - mHeight + bottom) * y_pixel_vec;
        const LLVector3 v[] = {origin, origin + width*x_pixel_vec,
            origin + width*x_pixel_vec + height*y_pixel_vec, origin + height*y_pixel_vec};
        LLVector4a dir, v0, v1, v2, v3;
        dir.setSub(end, start);
        v0.load3(v[0].mV); v1.load3(v[1].mV); v2.load3(v[2].mV); v3.load3(v[3].mV);
        F32 a, b, t;
        if ((LLTriangleRayIntersect(v0,v1,v2,start,dir,a,b,t) ||
             LLTriangleRayIntersect(v2,v3,v0,start,dir,a,b,t)) && t >= 0.f && t <= 1.f)
        {
            dir.mul(t); intersection.setAdd(start,dir); return true;
        }
        return false;
    };
    if (hit(mOverheadLayout.name_width,mOverheadLayout.name_height,0.f) ||
        hit(mOverheadLayout.speech_width,mOverheadLayout.speech_height,mOverheadLayout.speech_bottom))
        return true;

    return false;
}

void LLHUDNameTag::render()
{
    if(AeloPhoto::hidingTags())return;
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    if (sDisplayText)
    {
        LLGLDepthTest gls_depth(GL_TRUE, GL_FALSE);
        renderText();
    }
}

void LLHUDNameTag::renderText()
{
    if (!mVisible || mHidden)
    {
        return;
    }

    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;

    gGL.getTexUnit(0)->enable(LLTexUnit::TT_TEXTURE);

    LLColor4 shadow_color(0.f, 0.f, 0.f, 1.f);
    F32 alpha_factor = 1.f;
    LLColor4 text_color = mColor;
    static LLCachedControl<bool> stable_labels(gSavedSettings,"AurexaStableOverhead",true);
    if (mDoFade && !stable_labels)
    {
        if (mLastDistance > mFadeDistance)
        {
            alpha_factor = llmax(0.f, 1.f - (mLastDistance - mFadeDistance)/mFadeRange);
            text_color.mV[3] = text_color.mV[3]*alpha_factor;
        }
    }
    if (text_color.mV[3] < 0.01f)
    {
        return;
    }
    shadow_color.mV[3] = text_color.mV[3];

    mOffsetY = lltrunc(mHeight * ((mVertAlignment == ALIGN_VERT_CENTER) ? 0.5f : 1.f));

    // scale screen size of borders down
    //RN: for now, text on hud objects is never occluded

    LLVector3 x_pixel_vec;
    LLVector3 y_pixel_vec;

    LLViewerCamera::getInstance()->getPixelVectors(mPositionAgent, y_pixel_vec, x_pixel_vec);

    LLVector3 width_vec = mWidth * x_pixel_vec;
    LLVector3 height_vec = mHeight * y_pixel_vec;

    mRadius = (width_vec + height_vec).magVec() * (0.5f * mTagScale);

    LLCoordGL screen_pos;
    LLViewerCamera::getInstance()->projectPosAgentToScreen(mPositionAgent, screen_pos, false);

    LLVector2 screen_offset = updateScreenPos(mPositionOffset);

    LLVector3 render_position = mPositionAgent
            + (x_pixel_vec * screen_offset.mV[VX])
            + (y_pixel_vec * screen_offset.mV[VY]);

    // The chosen tag size grows the plate, badges and text together.
    const AeloNameTagScale::Scope tag_size(mTagScale);
    x_pixel_vec *= AeloNameTagScale::current;
    y_pixel_vec *= AeloNameTagScale::current;

    // Check if an underwater name tag should be rendered over the water (while camera is above the water)
    bool render_over_water = false;
    static LLCachedControl<bool> nametag_over_water(gSavedSettings, "NametagOverWater", true);
    if (nametag_over_water &&
        mSourceObject &&
        mSourceObject->getRegion() &&
        LLPipeline::sRenderTransparentWater &&
        !LLViewerCamera::getInstance()->cameraUnderWater())
    {
        if (mSourceObject->getPositionAgent().mV[VZ] < mSourceObject->getRegion()->getWaterHeight())
        {
            render_over_water = true;
        }
    }
    LLGLDepthTest gls_depth(GL_TRUE, GL_FALSE, render_over_water ? GL_ALWAYS : GL_LEQUAL);

    const auto& layout=mOverheadLayout;
    const F32 speech_lift=mSourceObject && mSourceObject->isAvatar() &&
        (!AeloAppearance::enabled() || !AeloAppearance::tokens.reduceMotion)
        ? -.35f*AurexaConversation::arrivalOffset(mSourceObject->getID()) : 0.f;
    const F32 speech_alpha=mSourceObject&&mSourceObject->isAvatar()?AurexaConversation::arrivalAlpha(mSourceObject->getID()):1.f;
    const F32 base=F32(mOffsetY)-mHeight;
    static LLUIImagePtr normal_surface=LLUI::getUIImage("AurexaSpeechSurface");
    static LLUIImagePtr normal_badge=LLUI::getUIImage("AurexaNameSurface");
    LLUIImagePtr surface = AurexaGlass::solidStyle() ? AurexaGlass::themedImage("Card") : normal_surface;
    LLUIImagePtr badge = AurexaGlass::solidStyle() ? AurexaGlass::themedImage("Control") : normal_badge;
    static LLUIImagePtr normal_pointer=LLUI::getUIImage("AurexaSpeechPointer");
    LLUIImagePtr pointer=AurexaGlass::solidStyle() ? AurexaGlass::themedImage("SpeechPointer") : normal_pointer;
    static LLUIImagePtr accent_line=LLUI::getUIImage("AurexaHUDChip");
    static LLUIColor accent=LLUIColorTable::instance().getColor("AurexaSelected");
    static LLCachedControl<F32> bubble_opacity(gSavedSettings,"ChatBubbleOpacity",.8f);
    static LLCachedControl<F32> badge_opacity(gSavedSettings,"AurexaNameOpacity",.86f);
    LLColor4 tint(.78f+.22f*accent.get().mV[0],.78f+.22f*accent.get().mV[1],.78f+.22f*accent.get().mV[2],1.f);
    if (AurexaGlass::solidStyle()) tint=LLColor4::white;
    const F32 fade=mColor.mV[VALPHA]*alpha_factor;
    auto rect=[base](F32 width,F32 bottom,F32 height) {
        return LLRect(ll_round(-width*.5f),ll_round(base+bottom+height),
                      ll_round(width*.5f),ll_round(base+bottom));
    };
    // Geometry-only themes have no badge or bubble texture to draw in 3D.
    const bool modern = AeloAppearance::enabled() || AurexaGlass::standard() || !badge || !surface;
    const auto plate = [&](const LLRect& box, F32 radius, const LLColor4& color)
    {
        if (box.isEmpty()) return;
        radius = llmin(radius, llmin(box.getWidth(), box.getHeight()) * .5f);
        const auto vertex = [&](F32 x, F32 y)
        {
            const LLVector3 position = render_position + x * x_pixel_vec + y * y_pixel_vec;
            gGL.vertex3fv(position.mV);
        };
        const auto& circle = AurexaProfileDraw::unitCircle();
        constexpr S32 quarter = AurexaProfileDraw::circleSegments / 4;
        gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
        gGL.color4fv(color.mV);
        gGL.begin(LLRender::TRIANGLE_FAN);
        vertex(F32(box.getCenterX()), F32(box.getCenterY()));
        for (S32 corner = 0; corner <= 4; ++corner)
        {
            const S32 q = corner % 4;
            const F32 x = q == 0 || q == 3 ? box.mRight - radius : box.mLeft + radius;
            const F32 y = q < 2 ? box.mTop - radius : box.mBottom + radius;
            for (S32 i = 0; i <= (corner == 4 ? 0 : quarter); i += 8)
            {
                const auto& point = circle[q * quarter + i];
                const F32 u = std::copysign(std::sqrt(std::abs(point.mV[VX])), point.mV[VX]);
                const F32 v = std::copysign(std::sqrt(std::abs(point.mV[VY])), point.mV[VY]);
                vertex(x + u * radius, y + v * radius);
            }
        }
        gGL.end();
        gGL.color4f(1.f, 1.f, 1.f, 1.f);
    };
    const bool name_avatar=layout.name_height>0 && mSourceObject && mSourceObject->isAvatar();
    const bool decorated_name=name_avatar && AurexaShop::nameTagEquipped(mSourceObject->getID());
    const auto name_rect=mNameRows.active()
        ?rect(AurexaChat::namePlateWidth,mNameRows.below,AurexaChat::namePlateHeight)
        :rect(layout.name_width,0,layout.name_height);
    // Shop artwork replaces the native plate, including while its texture loads.
    // Its transparent areas must not reveal a second dark badge underneath.
    if (!decorated_name && layout.name_height > 0 && modern)
        plate(name_rect, 12.f,
            AeloAppearance::tokens.surface % (fade * llclamp(F32(badge_opacity), .90f, 1.f)));
    else if (!decorated_name && layout.name_height>0 && badge)
    {
        badge->draw3D(render_position,x_pixel_vec,y_pixel_vec,
            name_rect, tint % (fade*llclamp(F32(badge_opacity),.78f,1.f)));
        LLColor4 highlight=AurexaChat::floatingInk(accent.get());
        if (accent_line) accent_line->draw3D(render_position,x_pixel_vec,y_pixel_vec,
            rect(llmin(32.f,layout.name_width-24.f),mNameRows.below+name_rect.getHeight()-3.f,2.f),highlight % (fade*.7f));
    }
    if (name_avatar)
    {
        AurexaShop::drawNameTag(mSourceObject->getID(),render_position,x_pixel_vec,y_pixel_vec,
            name_rect,fade);
        const auto loading = AeloMaterialize::tagProgress(*static_cast<const LLVOAvatar*>(mSourceObject.get()));
        if (loading.fill >= 0.f)
        {
            constexpr S32 steps = 24;
            const auto center = render_position + (name_rect.getWidth() * .5f + 9.f) * x_pixel_vec +
                F32(name_rect.getCenterY()) * y_pixel_vec;
            const auto& circle = AurexaProfileDraw::unitCircle();
            constexpr S32 samples = AurexaProfileDraw::circleSegments;
            const auto ring = [&](S32 segments, const LLColor4& color)
            {
                gGL.color4fv(color.mV);
                gGL.begin(LLRender::TRIANGLE_STRIP);
                for (S32 i = 0; i <= segments; ++i)
                {
                    const auto& direction = circle[(i * samples / steps + samples / 4) % samples];
                    const auto radius = direction.mV[VX] * x_pixel_vec + direction.mV[VY] * y_pixel_vec;
                    gGL.vertex3fv((center + 4.f * radius).mV);
                    gGL.vertex3fv((center + 6.f * radius).mV);
                }
                gGL.end();
            };
            gGL.getTexUnit(0)->unbind(LLTexUnit::TT_TEXTURE);
            const auto ink = AurexaChat::floatingInk(accent.get());
            ring(steps, ink % (fade * .26f));
            ring(loading.fill > 0.f ? llclamp(ll_round(steps * loading.fill), 1, steps) : 5,
                 ink % (fade * (loading.fill > 0.f ? .92f : .45f + .4f * loading.pulse)));
            gGL.color4f(1.f, 1.f, 1.f, 1.f);
        }
    }
    const bool portrait_name=mSourceObject && mSourceObject->isAvatar() && AurexaShop::nameTagPortraitEnabled();
    const auto name_padding=name_avatar?AurexaShop::nameTagInsets(mSourceObject->getID()):std::array<S32,4>{12,8,12,8};
    const auto name_content=AurexaChat::nameTagContent(F32(name_rect.mLeft),F32(name_rect.mBottom),F32(name_rect.getWidth()),F32(name_rect.getHeight()),name_padding,portrait_name);
    if (layout.speech_height > 0 && modern)
    {
        const F32 lift = AeloAppearance::tokens.reduceMotion ? 0.f : speech_lift;
        plate(rect(layout.speech_width, layout.speech_bottom + lift, layout.speech_height), 14.f,
            AeloAppearance::materialTint(AeloAppearance::Material::Toast)
                % (fade * speech_alpha * llclamp(F32(bubble_opacity), .90f, 1.f)));
    }
    else if (layout.speech_height>0 && surface)
    {
        // Keep the native opacity preference, with a readable lower bound.
        const LLColor4 bubble=tint % (fade*speech_alpha*llclamp(F32(bubble_opacity),.78f,1.f));
        if (pointer) pointer->draw3D(render_position,x_pixel_vec,y_pixel_vec,
            rect(18.f,layout.speech_bottom-7.f+speech_lift,16.f),bubble);
        surface->draw3D(render_position,x_pixel_vec,y_pixel_vec,
            rect(layout.speech_width,layout.speech_bottom+speech_lift,layout.speech_height),bubble);
    }
    const auto& badges=*mAccountBadges;
    const auto draw_badges=[&](S32 x,S32 y) {
        for(S32 i=0;i<badges.count;++i)if(auto image=RPSocial::badgeImage(badges.badges[i].mark))
            image->draw3D(render_position,x_pixel_vec,y_pixel_vec,badges.box(i,x,y),LLColor4::white % fade);
    };
    // Under the plate, then the other lines that have no room inside it.
    F32 below_plate=F32(name_rect.mBottom)-AurexaChat::nameOutsideGap;
    if(mBadgesBelow && name_avatar)
    {
        const S32 wide=badges.width()+2*BADGE_ROW_SIDE,high=badges.tallest()+2*BADGE_ROW_EDGE;
        const S32 left=-wide/2,top=name_rect.mBottom-ll_round(badge_row_gap(mSourceObject->getID()));
        const LLRect row(left,top,left+wide,top-high);
        if(modern)plate(row,12.f,AeloAppearance::tokens.surface % (fade * llclamp(F32(badge_opacity), .90f, 1.f)));
        else if(badge)badge->draw3D(render_position,x_pixel_vec,y_pixel_vec,row,tint % (fade*llclamp(F32(badge_opacity),.78f,1.f)));
        draw_badges(left+BADGE_ROW_SIDE-RPSocial::BADGE_GAP,row.getCenterY());
        below_plate=F32(row.mBottom)-AurexaChat::nameOutsideGap;
    }
    auto name_line_height=[&](const LLHUDTextSegment& segment) {
        const F32 height=F32(segment.mFont->getLineHeight());
        return segment.mAccountName && !mBadgesBelow ? llmax(height,F32(badges.tallest())) : height;
    };
    const S32 max_lines=getMaxLines(),start=firstVisibleLine(max_lines);
    const S32 end=max_lines<0?S32(mTextSegments.size()):llmin(S32(mTextSegments.size()),start+max_lines);
    S32 name_index=0;
    F32 name_y=F32(name_rect.mTop)+(mNameRows.active()?mNameRows.above:-F32(name_padding[1]));
    F32 speech_y=base+layout.speech_bottom+layout.speech_height-12.f+speech_lift;
    const bool light_name=decorated_name && mSourceObject && AurexaShop::nameTagLightSurface(mSourceObject->getID());
    auto draw_line=[&](LLHUDTextSegment& segment,bool speech,bool label=false) {
        const LLFontGL* font=segment.mFont;
        F32& y=speech ? speech_y : name_y;
        const F32 font_height=F32(font->getLineHeight());
        const F32 row_height=speech?font_height:name_line_height(segment);
        const bool in_frame=!speech && mNameRows.active() &&
            name_index>=mNameRows.first && name_index<=mNameRows.last;
        if(in_frame && name_index==mNameRows.first)
            y=(name_content.bottom+name_content.top+mNameRows.inside)*.5f;
        y-=row_height;
        const F32 text_y=y+(row_height-font_height)*.5f;
        const bool marked=!speech && segment.mAccountName && !mBadgesBelow;
        const F32 badge_width=marked?F32(badges.space()):0.f;
        const F32 available=in_frame?name_content.text_width:layout.name_width;
        F32 text_width=segment.getWidth(font);
        const auto& shown=(!speech && mNameRows.active())
            ?segment.fit(available-badge_width-2.f,text_width):segment.getText();
        const F32 line_width=text_width+badge_width;
        const F32 center=mNameRows.active() && !in_frame?0.f:name_content.text_center;
        const F32 x=speech?-layout.speech_width*.5f+14.f:center-line_width*.5f;
        LLColor4 ink=AurexaGlass::lightSurface() ? AurexaGlass::ink(segment.mColor) : AurexaChat::floatingInk(segment.mColor);
        if(!speech && decorated_name && in_frame)ink=light_name?LLColor4(.09f,.10f,.12f,ink.mV[VALPHA]):LLColor4(1.f,.97f,1.f,ink.mV[VALPHA]);
        AurexaTextFX::Settings nameRecipe;
        if(!speech && segment.mAccountName && mSourceObject && mSourceObject->isAvatar())
            nameRecipe=AurexaShop::nameEffect(mSourceObject->getID(),ink,(light_name && in_frame) || (!decorated_name && AurexaGlass::lightSurface()));
        ink.mV[VALPHA]=label ? fade : ink.mV[VALPHA]*alpha_factor;
        if(speech)ink.mV[VALPHA]*=speech_alpha;
        const bool decorated_speech=speech && mSourceObject && mSourceObject->isAvatar();
        // The bubble is the theme's speech artwork multiplied by a pale tint,
        // so the tint alone is always light. Choose the effect's light or dark
        // variant from the bubble that is actually drawn.
        AurexaTextFX::Scope speech_ink(!speech ? nameRecipe : modern ?
            AurexaShop::chatGlyphEffect(decorated_speech?mSourceObject->getID():LLUUID::null,
                AeloAppearance::materialTint(AeloAppearance::Material::Toast)) :
            AurexaShop::chatGlyphEffect(decorated_speech?mSourceObject->getID():LLUUID::null,!AurexaGlass::lightSurface()));
        AurexaTextFX::GlyphScope speech_glyphs(decorated_speech || nameRecipe.kind!=AurexaTextFX::Kind::None);
        LLFontGL::ShadowType textShadow=(!decorated_name && AurexaGlass::lightSurface())?LLFontGL::NO_SHADOW:LLFontGL::DROP_SHADOW_SOFT;
        if(!speech && mSourceObject && mSourceObject->isAvatar()){
            const auto avatar=mSourceObject->getID();const auto text=wstring_to_utf8str(segment.getText());
            if(text==AurexaShop::roleLabel(avatar) && !text.empty()){
                const auto style=AurexaShop::roleStyle(avatar);textShadow=style["outline"].asBoolean()?LLFontGL::DROP_SHADOW_SOFT:LLFontGL::NO_SHADOW;const auto hex=style["color"].asString();
                if(hex.size()==7 && hex[0]=='#'){
                    char* end=nullptr;const unsigned long rgb=std::strtoul(hex.c_str()+1,&end,16);
                    if(end==hex.c_str()+7)ink=LLColor4(F32((rgb>>16)&255)/255.f,F32((rgb>>8)&255)/255.f,F32(rgb&255)/255.f,ink.mV[VALPHA]);
                }
                const F32 glow=llclamp(F32(style["glow"].asReal()),0.f,.5f);
                if(glow>0.f)for(S32 dx:{-1,1})hud_render_text(shown,render_position,*font,segment.mStyle,LLFontGL::DROP_SHADOW_SOFT,x+F32(dx),text_y,ink%(glow*.5f),false);
            }
            if(text==AurexaShop::musicLabel(avatar) && !text.empty())AurexaShop::drawMusicIcon(render_position,x_pixel_vec,y_pixel_vec,x+8.f,text_y+font_height*.5f,ink.mV[VALPHA]);
        }
        hud_render_text(shown,render_position,*font,segment.mStyle,
                        textShadow,x,text_y,ink,false);
        if (marked) draw_badges(ll_round(x+text_width),ll_round(y+row_height*.5f));
        if(speech || !mNameRows.active())y-=LINE_PADDING;
        else
        {
            if(name_index==mNameRows.last)y=below_plate;
            else y-=in_frame?AurexaChat::nameRowGap:AurexaChat::nameOutsideGap;
            ++name_index;
        }
    };
    for (auto& segment:mLabelSegments) draw_line(segment,false,true);
    for (S32 i=start;i<end;++i)
        draw_line(mTextSegments[i],mTextAlignment==ALIGN_TEXT_LEFT);
    /// Reset the default color to white.  The renderer expects this to be the default.
    gGL.color4f(1.0f, 1.0f, 1.0f, 1.0f);
}

void LLHUDNameTag::setString(const std::string &text_utf8)
{
    mTextSegments.clear();
    addLine(text_utf8, mColor);
}

void LLHUDNameTag::clearString()
{
    mTextSegments.clear();
}


void LLHUDNameTag::addLine(const std::string &text_utf8,
                        const LLColor4& color,
                        const LLFontGL::StyleFlags style,
                        const LLFontGL* font,
                        const bool use_ellipses,
                        F32 max_pixels)
{
    LLWString wline = utf8str_to_wstring(text_utf8);
    if (!wline.empty())
    {
        // use default font for segment if custom font not specified
        if (!font)
        {
            font = mFontp;
        }
        typedef boost::tokenizer<boost::char_separator<llwchar>, LLWString::const_iterator, LLWString > tokenizer;
        LLWString seps(utf8str_to_wstring("\r\n"));
        boost::char_separator<llwchar> sep(seps.c_str());

        tokenizer tokens(wline, sep);
        tokenizer::iterator iter = tokens.begin();

        max_pixels = llmin(max_pixels, NAMETAG_MAX_WIDTH);
        while (iter != tokens.end())
        {
            // LLVOAvatar reserves the larger width for identity rows. Preserve
            // their original text for role, badge and music matching. The
            // measured plate fits them at draw time. Speech still wraps.
            if(max_pixels==NAMETAG_MAX_WIDTH && mSourceObject && mSourceObject->isAvatar())
            {
                mTextSegments.emplace_back(*iter,style,color,font);
                ++iter;
                continue;
            }
            U32 line_length = 0;
            if (use_ellipses)
            {
                // "QualityAssuranceAssuresQuality1" will end up like "QualityAssuranceAssuresQual..."
                // "QualityAssuranceAssuresQuality QualityAssuranceAssuresQuality" will end up like "QualityAssuranceAssuresQual..."
                // "QualityAssurance AssuresQuality1" will end up as "QualityAssurance AssuresQua..." because we are enforcing single line
                do
                {
                    auto segment_length = font->maxDrawableChars(iter->substr(line_length).c_str(), max_pixels, static_cast<S32>(wline.length()), LLFontGL::ANYWHERE);
                    if (segment_length + line_length < wline.length()) // since we only draw one string, line_length should be 0
                    {
                        // token does does not fit into signle line, need to draw "...".
                        // Use four dots for ellipsis width to generate padding
                        const LLWString dots_pad(utf8str_to_wstring(std::string("....")));
                        S32 elipses_width = (S32)font->getWidthF32(dots_pad.c_str());
                        // truncated string length
                        segment_length = font->maxDrawableChars(iter->substr(line_length).c_str(), max_pixels - elipses_width, static_cast<S32>(wline.length()), LLFontGL::ANYWHERE);
                        const LLWString dots(utf8str_to_wstring(std::string("...")));
                        LLHUDTextSegment segment(iter->substr(line_length, segment_length) + dots, style, color, font);
                        mTextSegments.push_back(segment);
                        break; // consider it to be complete
                    }
                    else
                    {
                        // token fits fully into string
                        LLHUDTextSegment segment(iter->substr(line_length, segment_length), style, color, font);
                        mTextSegments.push_back(segment);
                        line_length += segment_length;
                    }
                } while (line_length != iter->size());
            }
            else
            {
                // "QualityAssuranceAssuresQuality 1" will be split into two lines "QualityAssuranceAssuresQualit" and "y 1"
                // "QualityAssurance AssuresQuality 1" will be split into two lines "QualityAssurance" and "AssuresQuality"
                do
                {
                    S32 segment_length = font->maxDrawableChars(iter->substr(line_length).c_str(), max_pixels, static_cast<S32>(wline.length()), LLFontGL::WORD_BOUNDARY_IF_POSSIBLE);
                    LLHUDTextSegment segment(iter->substr(line_length, segment_length), style, color, font);
                    mTextSegments.push_back(segment);
                    line_length += segment_length;
                } while (line_length != iter->size());
            }
            ++iter;
        }
    }
}

void LLHUDNameTag::setLabel(const std::string &label_utf8)
{
    mLabelSegments.clear();
    addLabel(label_utf8);
}

void LLHUDNameTag::addLabel(const std::string& label_utf8, F32 max_pixels)
{
    addLabel(label_utf8,max_pixels,mColor,LLFontGL::NORMAL,mFontp);
}

void LLHUDNameTag::addLabel(const std::string& label_utf8, F32 max_pixels,
                          const LLColor4& color, LLFontGL::StyleFlags style, const LLFontGL* font)
{
    if (!font) font=mFontp;
    LLWString wstr = utf8string_to_wstring(label_utf8);
    if (!wstr.empty())
    {
        LLWString seps(utf8str_to_wstring("\r\n"));
        LLWString empty;

        typedef boost::tokenizer<boost::char_separator<llwchar>, LLWString::const_iterator, LLWString > tokenizer;
        boost::char_separator<llwchar> sep(seps.c_str(), empty.c_str(), boost::keep_empty_tokens);

        tokenizer tokens(wstr, sep);
        tokenizer::iterator iter = tokens.begin();

        max_pixels = llmin(max_pixels, NAMETAG_MAX_WIDTH);

        while (iter != tokens.end())
        {
            // A name remains one row while the avatar is speaking, too.
            if(max_pixels==NAMETAG_MAX_WIDTH && mSourceObject && mSourceObject->isAvatar())
            {
                mLabelSegments.emplace_back(*iter,style,color,font);
                ++iter;
                continue;
            }
            U32 line_length = 0;
            do
            {
                S32 segment_length = font->maxDrawableChars(iter->substr(line_length).c_str(),
                    max_pixels, static_cast<S32>(wstr.length()), LLFontGL::WORD_BOUNDARY_IF_POSSIBLE);
                LLHUDTextSegment segment(iter->substr(line_length, segment_length), style, color, font);
                mLabelSegments.push_back(segment);
                line_length += segment_length;
            }
            while (line_length != iter->size());
            ++iter;
        }
    }
}

void LLHUDNameTag::markLastAccountName(bool label)
{
    auto& lines = label ? mLabelSegments : mTextSegments;
    if (!lines.empty()) lines.back().mAccountName = true;
}

void LLHUDNameTag::setZCompare(const bool zcompare)
{
    mZCompare = zcompare;
}

void LLHUDNameTag::setFont(const LLFontGL* font)
{
    mFontp = font;
}


void LLHUDNameTag::setColor(const LLColor4 &color)
{
    mColor = color;
    for (std::vector<LLHUDTextSegment>::iterator segment_iter = mTextSegments.begin();
         segment_iter != mTextSegments.end(); ++segment_iter )
    {
        segment_iter->mColor = color;
    }
}

void LLHUDNameTag::setAlpha(F32 alpha)
{
    mColor.mV[VALPHA] = alpha;
    for (std::vector<LLHUDTextSegment>::iterator segment_iter = mTextSegments.begin();
         segment_iter != mTextSegments.end(); ++segment_iter )
    {
        segment_iter->mColor.mV[VALPHA] = alpha;
    }
}


void LLHUDNameTag::setDoFade(const bool do_fade)
{
    mDoFade = do_fade;
}

void LLHUDNameTag::updateVisibility()
{
    if (mSourceObject)
    {
        mSourceObject->updateText();
    }

    mPositionAgent = gAgent.getPosAgentFromGlobal(mPositionGlobal);

    if (!mSourceObject)
    {
        //LL_WARNS() << "LLHUDNameTag::updateScreenPos -- mSourceObject is NULL!" << LL_ENDL;
        mVisible = true;
        sVisibleTextObjects.push_back(LLPointer<LLHUDNameTag> (this));
        return;
    }

    // Not visible if parent object is dead
    if (mSourceObject->isDead())
    {
        mVisible = false;
        return;
    }

    // push text towards camera by radius of object, but not past camera
    LLVector3 vec_from_camera = mPositionAgent - LLViewerCamera::getInstance()->getOrigin();
    LLVector3 dir_from_camera = vec_from_camera;
    dir_from_camera.normVec();

    if (dir_from_camera * LLViewerCamera::getInstance()->getAtAxis() <= 0.f)
    { //text is behind camera, don't render
        mVisible = false;
        return;
    }

    if (vec_from_camera * LLViewerCamera::getInstance()->getAtAxis() <= LLViewerCamera::getInstance()->getNear() + 0.1f + mSourceObject->getVObjRadius())
    {
        mPositionAgent = LLViewerCamera::getInstance()->getOrigin() + vec_from_camera * ((LLViewerCamera::getInstance()->getNear() + 0.1f) / (vec_from_camera * LLViewerCamera::getInstance()->getAtAxis()));
    }
    else
    {
        mPositionAgent -= dir_from_camera * mSourceObject->getVObjRadius();
    }

    mLastDistance = (mPositionAgent - LLViewerCamera::getInstance()->getOrigin()).magVec();

    // A name can stand alone while the last words of its bubble fade.
    if ((mTextSegments.empty() && mLabelSegments.empty()) || (mDoFade && (mLastDistance > mFadeDistance + mFadeRange)))
    {
        mVisible = false;
        return;
    }

    LLVector3 x_pixel_vec;
    LLVector3 y_pixel_vec;

    LLViewerCamera::getInstance()->getPixelVectors(mPositionAgent, y_pixel_vec, x_pixel_vec);

    const auto in_view = [&]()
    {
        const LLVector3 render_position = mPositionAgent +
                (x_pixel_vec * mPositionOffset.mV[VX]) +
                (y_pixel_vec * mPositionOffset.mV[VY]);
        return mPositionOffset.isFinite() && LLViewerCamera::getInstance()->sphereInFrustum(render_position, mRadius);
    };

    mOffscreen = false;
    if (!in_view())
    {
        if (mVisibleOffScreen)
        {
            mOffscreen = true;
        }
        else
        {
            // Perhaps only an offset left over from another view is outside:
            // whether the tag shows is up to the head it belongs to.
            if (!gSnapshot) mPositionOffset.clearVec();
            if (gSnapshot || !in_view())
            {
                mVisible = false;
                return;
            }
        }
    }

    mVisible = true;
    sVisibleTextObjects.push_back(LLPointer<LLHUDNameTag> (this));
}

LLVector2 LLHUDNameTag::updateScreenPos(LLVector2 &offset)
{
    LLCoordGL screen_pos;
    LLVector2 screen_pos_vec;
    LLVector3 x_pixel_vec;
    LLVector3 y_pixel_vec;
    LLViewerCamera::getInstance()->getPixelVectors(mPositionAgent, y_pixel_vec, x_pixel_vec);
    LLVector3 world_pos = mPositionAgent + (offset.mV[VX] * x_pixel_vec) + (offset.mV[VY] * y_pixel_vec);
    if (!LLViewerCamera::getInstance()->projectPosAgentToScreen(world_pos, screen_pos, false) && mVisibleOffScreen)
    {
        // bubble off-screen, so find a spot for it along screen edge
        LLViewerCamera::getInstance()->projectPosAgentToScreenEdge(world_pos, screen_pos);
    }

    screen_pos_vec.setVec((F32)screen_pos.mX, (F32)screen_pos.mY);

    LLRect world_rect = gViewerWindow->getWorldViewRectScaled();
    S32 bottom = world_rect.mBottom + STATUS_BAR_HEIGHT;

    const F32 width=mWidth*mTagScale, height=mHeight*mTagScale;
    LLVector2 screen_center;
    screen_center.mV[VX] = llclamp((F32)screen_pos_vec.mV[VX], (F32)world_rect.mLeft + width * 0.5f, (F32)world_rect.mRight - width * 0.5f);

    if(mVertAlignment == ALIGN_VERT_TOP)
    {
        screen_center.mV[VY] = llclamp((F32)screen_pos_vec.mV[VY],
            (F32)bottom,
            (F32)world_rect.mTop - height - (F32)MENU_BAR_HEIGHT);
        mSoftScreenRect.setLeftTopAndSize(screen_center.mV[VX] - (width + BUFFER_SIZE) * 0.5f,
            screen_center.mV[VY] + (height + BUFFER_SIZE), width + BUFFER_SIZE, height + BUFFER_SIZE);
    }
    else
    {
        screen_center.mV[VY] = llclamp((F32)screen_pos_vec.mV[VY],
            (F32)bottom + height * 0.5f,
            (F32)world_rect.mTop - height * 0.5f - (F32)MENU_BAR_HEIGHT);
        mSoftScreenRect.setCenterAndSize(screen_center.mV[VX], screen_center.mV[VY], width + BUFFER_SIZE, height + BUFFER_SIZE);
    }

    return offset + (screen_center - LLVector2((F32)screen_pos.mX, (F32)screen_pos.mY));
}

// At a lower detail level a username or a song can otherwise displace the
// account name. Keep the account in the visible range without changing chat.
S32 LLHUDNameTag::firstVisibleLine(S32 limit) const
{
    const S32 count=S32(mTextSegments.size());
    if(limit<0 || count<=limit)return 0;
    const S32 start=count-limit;
    if(limit>0 && mTextAlignment!=ALIGN_TEXT_LEFT)
        for(S32 i=0;i<start;++i)
            if(mTextSegments[i].mAccountName)return i;
    return start;
}

void LLHUDNameTag::updateSize()
{
    static LLCachedControl<F32> tag_scale(gSavedSettings,"AeloNameTagScale",1.f);
    static LLCachedControl<F32> gap(gSavedSettings,"AurexaSpeechGap",18.f);
    mTagScale=AeloNameTagScale::clamp(tag_scale);
    const bool speech=mTextAlignment==ALIGN_TEXT_LEFT;
    const S32 limit=getMaxLines(), start=firstVisibleLine(limit);
    const S32 end=limit<0?S32(mTextSegments.size()):llmin(S32(mTextSegments.size()),start+limit);
    const S32 labels=S32(mLabelSegments.size());
    const S32 count=labels+(speech?0:end-start);
    const auto line=[&](S32 i)->LLHUDTextSegment& {
        return i<labels?mLabelSegments[i]:mTextSegments[start+i-labels];
    };
    F32 speech_width=0.f,speech_height=0.f;
    if(speech)for(S32 i=start;i<end;++i)
    {
        auto& segment=mTextSegments[i];
        speech_width=llmax(speech_width,llmin(segment.getWidth(segment.mFont),NAMETAG_MAX_WIDTH));
        speech_height+=segment.mFont->getLineHeight()+(i==start?0.f:LINE_PADDING);
    }

    mNameRows={};
    auto& badges=*mAccountBadges;
    badges={};
    mBadgesBelow=false;
    if(count && mSourceObject && mSourceObject->isAvatar())
    {
        const auto avatar=mSourceObject->getID();
        const auto padding=AurexaShop::nameTagInsets(avatar);
        const S32 available=AurexaChat::namePlateHeight-padding[1]-padding[3];
        S32 account=0;
        for(S32 i=0;i<count;++i)if(line(i).mAccountName)
        {
            account=i;
            badges=RPSocial::nameBadges(avatar,RPSocial::BadgePlacement::Nametag);
            badges.limit(llmin(18,available));
            // Several badges stand beside the name only where that leaves the
            // whole name room. Else they get a row of their own under the plate.
            if(badges.count>1)
            {
                const auto plate=AurexaChat::nameTagContent(0.f,0.f,F32(AurexaChat::namePlateWidth),
                    F32(AurexaChat::namePlateHeight),padding,AurexaShop::nameTagPortraitEnabled());
                auto& name=line(i);
                mBadgesBelow=name.getWidth(name.mFont)+F32(badges.space())+2.f>plate.text_width;
                if(mBadgesBelow)badges.fit(AurexaChat::namePlateWidth-2*BADGE_ROW_SIDE+RPSocial::BADGE_GAP);
            }
            break;
        }
        mNameRows=AurexaChat::nameTagRows(count,account,F32(available),[&](S32 i){
            const auto& row=line(i);
            return llmax(F32(row.mFont->getLineHeight()),row.mAccountName && !mBadgesBelow?F32(badges.tallest()):0.f);
        });
        if(mBadgesBelow)mNameRows.below+=badge_row_gap(avatar)+F32(badges.tallest()+2*BADGE_ROW_EDGE);
        mOverheadLayout=AurexaChat::overheadLayout(F32(AurexaChat::namePlateWidth),mNameRows.height(),
            speech_width,speech_height,F32(gap),{0,0,0,0});
    }
    else
    {
        F32 width=0.f,height=0.f;
        for(S32 i=0;i<count;++i)
        {
            auto& row=line(i);
            width=llmax(width,llmin(row.getWidth(row.mFont),NAMETAG_MAX_WIDTH));
            height+=row.mFont->getLineHeight()+(i?LINE_PADDING:0.f);
        }
        mOverheadLayout=AurexaChat::overheadLayout(width,height,speech_width,speech_height,F32(gap));
    }
    mWidth=mOverheadLayout.width;
    mHeight=mOverheadLayout.height;
}

void LLHUDNameTag::updateAll()
{
    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;
    // iterate over all text objects, calculate their restoration forces,
    // and add them to the visible set if they are on screen and close enough
    sVisibleTextObjects.clear();

    TextObjectIterator text_it;
    for (text_it = sTextObjects.begin(); text_it != sTextObjects.end(); ++text_it)
    {
        LLHUDNameTag* textp = (*text_it);
        textp->mTargetPositionOffset.clearVec();
        textp->updateSize();
        textp->updateVisibility();
    }

    // sort back to front for rendering purposes
    std::sort(sVisibleTextObjects.begin(), sVisibleTextObjects.end(), llhudnametag_further_away());

    // iterate from front to back, and set LOD based on current screen coverage
    F32 screen_area = (F32)(gViewerWindow->getWindowWidthScaled() * gViewerWindow->getWindowHeightScaled());
    F32 current_screen_area = 0.f;
    std::vector<LLPointer<LLHUDNameTag> >::reverse_iterator r_it;
    for (r_it = sVisibleTextObjects.rbegin(); r_it != sVisibleTextObjects.rend(); ++r_it)
    {
        LLHUDNameTag* textp = (*r_it);
        const F32 coverage = current_screen_area / screen_area;
        const bool own = textp->mSourceObject && textp->mSourceObject->getID() == gAgent.getID();
        // No room left behind the closer tags: hidden for this frame only, and
        // asked again in the next. Your own always keeps its name.
        if (!own && coverage > (textp->mLOD < 3 ? LOD_2_SCREEN_COVERAGE : LOD_2_RETURN_COVERAGE))
        {
            textp->setLOD(3);
            textp->mVisible = false;
            continue;
        }
        if (coverage > LOD_1_SCREEN_COVERAGE)
        {
            textp->setLOD(2);
        }
        else if (coverage > LOD_0_SCREEN_COVERAGE)
        {
            textp->setLOD(1);
        }
        else
        {
            textp->setLOD(0);
        }
        textp->updateSize();
        // find on-screen position and initialize collision rectangle
        textp->mTargetPositionOffset = textp->updateScreenPos(LLVector2::zero);
        current_screen_area += (F32)(textp->mSoftScreenRect.getWidth() * textp->mSoftScreenRect.getHeight());
    }
    std::erase_if(sVisibleTextObjects, [](const LLPointer<LLHUDNameTag>& tag) { return !tag->mVisible; });

    // Offsets are only corrected below, for tags on show. A hidden one starts
    // over at its owner's head, or it could stay lost for good. Not during a
    // photo: a large one is drawn in tiles, and each must find a tag in the same place.
    if (!gSnapshot)
    {
        for (LLHUDNameTag* textp : sTextObjects)
        {
            if (!textp->mVisible) textp->mPositionOffset.clearVec();
        }
    }

    LLTrace::CountStatHandle<>* camera_vel_stat = LLViewerCamera::getVelocityStat();
    F32 camera_vel = (F32)LLTrace::get_frame_recording().getLastRecording().getPerSec(*camera_vel_stat);
    if (camera_vel > MAX_STABLE_CAMERA_VELOCITY)
    {
        return;
    }

    VisibleTextObjectIterator src_it;

    for (S32 i = 0; i < NUM_OVERLAP_ITERATIONS; i++)
    {
        for (src_it = sVisibleTextObjects.begin(); src_it != sVisibleTextObjects.end(); ++src_it)
        {
            LLHUDNameTag* src_textp = (*src_it);

            VisibleTextObjectIterator dst_it = src_it;
            ++dst_it;
            for (; dst_it != sVisibleTextObjects.end(); ++dst_it)
            {
                LLHUDNameTag* dst_textp = (*dst_it);

                if (src_textp->mSoftScreenRect.overlaps(dst_textp->mSoftScreenRect))
                {
                    LLRectf intersect_rect = src_textp->mSoftScreenRect;
                    intersect_rect.intersectWith(dst_textp->mSoftScreenRect);
                    intersect_rect.stretch(-BUFFER_SIZE * 0.5f);

                    F32 src_center_x = src_textp->mSoftScreenRect.getCenterX();
                    F32 src_center_y = src_textp->mSoftScreenRect.getCenterY();
                    F32 dst_center_x = dst_textp->mSoftScreenRect.getCenterX();
                    F32 dst_center_y = dst_textp->mSoftScreenRect.getCenterY();
                    F32 intersect_center_x = intersect_rect.getCenterX();
                    F32 intersect_center_y = intersect_rect.getCenterY();
                    LLVector2 force = lerp(LLVector2(dst_center_x - intersect_center_x, dst_center_y - intersect_center_y),
                                        LLVector2(intersect_center_x - src_center_x, intersect_center_y - src_center_y),
                                        0.5f);
                    force.setVec(dst_center_x - src_center_x, dst_center_y - src_center_y);
                    force.normVec();

                    LLVector2 src_force = -1.f * force;
                    LLVector2 dst_force = force;

                    LLVector2 force_strength;
                    F32 src_mult = dst_textp->mMass / (dst_textp->mMass + src_textp->mMass);
                    F32 dst_mult = 1.f - src_mult;
                    F32 src_aspect_ratio = src_textp->mSoftScreenRect.getWidth() / src_textp->mSoftScreenRect.getHeight();
                    F32 dst_aspect_ratio = dst_textp->mSoftScreenRect.getWidth() / dst_textp->mSoftScreenRect.getHeight();
                    src_force.mV[VY] *= src_aspect_ratio;
                    src_force.normVec();
                    dst_force.mV[VY] *= dst_aspect_ratio;
                    dst_force.normVec();

                    src_force.mV[VX] *= llmin(intersect_rect.getWidth() * src_mult, intersect_rect.getHeight() * SPRING_STRENGTH);
                    src_force.mV[VY] *= llmin(intersect_rect.getHeight() * src_mult, intersect_rect.getWidth() * SPRING_STRENGTH);
                    dst_force.mV[VX] *=  llmin(intersect_rect.getWidth() * dst_mult, intersect_rect.getHeight() * SPRING_STRENGTH);
                    dst_force.mV[VY] *=  llmin(intersect_rect.getHeight() * dst_mult, intersect_rect.getWidth() * SPRING_STRENGTH);

                    src_textp->mTargetPositionOffset += src_force;
                    dst_textp->mTargetPositionOffset += dst_force;
                    src_textp->mTargetPositionOffset = src_textp->updateScreenPos(src_textp->mTargetPositionOffset);
                    dst_textp->mTargetPositionOffset = dst_textp->updateScreenPos(dst_textp->mTargetPositionOffset);
                }
            }
        }
    }

    VisibleTextObjectIterator this_object_it;
    for (this_object_it = sVisibleTextObjects.begin(); this_object_it != sVisibleTextObjects.end(); ++this_object_it)
    {
        (*this_object_it)->mPositionOffset = lerp((*this_object_it)->mPositionOffset, (*this_object_it)->mTargetPositionOffset, LLSmoothInterpolation::getInterpolant(POSITION_DAMPING_TC));
    }
}

void LLHUDNameTag::setLOD(S32 lod)
{
    mLOD = lod;
    //RN: uncomment this to visualize LOD levels
    //std::string label = llformat("%d", lod);
    //setLabel(label);
}

S32 LLHUDNameTag::getMaxLines()
{
    switch(mLOD)
    {
    case 0:
        return mMaxLines;
    case 1:
        return mMaxLines > 0 ? mMaxLines / 2 : 5;
    case 2:
        return mMaxLines > 0 ? mMaxLines / 3 : 2;
    default:
        // label only
        return 0;
    }
}

void LLHUDNameTag::markDead()
{
    sTextObjects.erase(LLPointer<LLHUDNameTag>(this));
    LLHUDObject::markDead();
}

void LLHUDNameTag::shiftAll(const LLVector3& offset)
{
    TextObjectIterator text_it;
    for (text_it = sTextObjects.begin(); text_it != sTextObjects.end(); ++text_it)
    {
        LLHUDNameTag *textp = text_it->get();
        textp->shift(offset);
    }
}

void LLHUDNameTag::shift(const LLVector3& offset)
{
    mPositionAgent += offset;
}

F32 LLHUDNameTag::getWorldHeight() const
{
    const LLViewerCamera* camera = LLViewerCamera::getInstance();
    F32 height_meters = mLastDistance * (F32)tan(camera->getView() / 2.f);
    F32 height_pixels = camera->getViewHeightInPixels() / 2.f;
    F32 meters_per_pixel = height_meters / height_pixels;
    return mHeight * mTagScale * meters_per_pixel * gViewerWindow->getDisplayScale().mV[VY];
}

//static
void LLHUDNameTag::addPickable(std::set<LLViewerObject*> &pick_list)
{
    //this might put an object on the pick list a second time, overriding it's mGLName, which is ok
    // *FIX: we should probably cull against pick frustum
    VisibleTextObjectIterator text_it;
    for (text_it = sVisibleTextObjects.begin(); text_it != sVisibleTextObjects.end(); ++text_it)
    {
        pick_list.insert((*text_it)->mSourceObject);
    }
}

//static
// called when UI scale changes, to flush font width caches
void LLHUDNameTag::reshape()
{
    TextObjectIterator text_it;
    for (text_it = sTextObjects.begin(); text_it != sTextObjects.end(); ++text_it)
    {
        LLHUDNameTag* textp = (*text_it);
        std::vector<LLHUDTextSegment>::iterator segment_iter;
        for (segment_iter = textp->mTextSegments.begin();
             segment_iter != textp->mTextSegments.end(); ++segment_iter )
        {
            segment_iter->clearFontWidthMap();
        }
        for(segment_iter = textp->mLabelSegments.begin();
            segment_iter != textp->mLabelSegments.end(); ++segment_iter )
        {
            segment_iter->clearFontWidthMap();
        }
    }
}

//============================================================================

// Keep the original for role and music matching. Cache the measured prefix
// so a long name costs one fit per available width, not one per frame.
const LLWString& LLHUDNameTag::LLHUDTextSegment::fit(F32 limit,F32& width)
{
    if(width<=limit)return mText;
    if(mFitLimit!=limit)
    {
        mFitLimit=limit;
        static const LLWString dots=utf8str_to_wstring("…");
        const F32 budget=llmax(0.f,limit-mFont->getWidthF32(dots.c_str()));
        const auto count=mFont->maxDrawableChars(mText.c_str(),budget,S32(mText.size()),LLFontGL::ANYWHERE);
        mFitted=mText.substr(0,count)+dots;
        mFitWidth=mFont->getWidthF32(mFitted.c_str());
        while(mFitWidth>limit && mFitted.size()>dots.size())
        {
            mFitted.erase(mFitted.size()-dots.size()-1,1);
            mFitWidth=mFont->getWidthF32(mFitted.c_str());
        }
    }
    width=mFitWidth;
    return mFitted;
}

F32 LLHUDNameTag::LLHUDTextSegment::getWidth(const LLFontGL* font)
{
    std::map<const LLFontGL*, F32>::iterator iter = mFontWidthMap.find(font);
    if (iter != mFontWidthMap.end())
    {
        return iter->second;
    }
    else
    {
        F32 width = font->getWidthF32(mText.c_str());
        mFontWidthMap[font] = width;
        return width;
    }
}
