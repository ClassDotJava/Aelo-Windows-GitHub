/**
 * @file llvoicevisualizer.cpp
 * @brief Draws in-world speaking indicators.
 *
 * $LicenseInfo:firstyear=2000&license=viewerlgpl$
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

//----------------------------------------------------------------------
// Voice Visualizer
// author: JJ Ventrella
// (information about this stuff can be found in "llvoicevisualizer.h")
//----------------------------------------------------------------------
#include "llviewerprecompiledheaders.h"
#include "llaurexavoiceindicator.h"
#include "llavataractions.h"
#include "llvoiceclient.h"
#include "llviewercontrol.h"
#include "llglheaders.h"
#include "llvoicevisualizer.h"
#include "llaelophotostudio.h"
#include "llviewercamera.h"
#include "llviewerobject.h"
#include "llviewertexture.h"
#include "llviewertexturelist.h"
#include "llvoiceclient.h"
#include "llrender.h"
#include "llagent.h"
#include "llaurexaglass.h"
#include <cmath>

//brent's wave image
//29de489d-0491-fb00-7dab-f9e686d31e83


//--------------------------------------------------------------------------------------
// sound symbol constants
//--------------------------------------------------------------------------------------
const F32   HEIGHT_ABOVE_HEAD   = 0.3f;     // how many meters vertically above the av's head the voice symbol will appear
const F32   RED_THRESHOLD       = LLVoiceClient::OVERDRIVEN_POWER_LEVEL;        // value above which speaking amplitude causes the voice symbol to turn red
const F32   FADE_OUT_DURATION   = 0.4f;     // how many seconds it takes for a pair of waves to fade away
const F32   EXPANSION_RATE      = 1.0f;     // how many seconds it takes for the waves to expand to twice their original size
const F32   EXPANSION_MAX       = 1.5f;     // maximum size scale to which the waves can expand before popping back to 1.0
const F32   WAVE_WIDTH_SCALE    = 0.03f;    // base width of the waves
const F32   WAVE_HEIGHT_SCALE   = 0.02f;    // base height of the waves
const F32   DOT_SIZE            = 0.05f;    // size of the dot billboard texture
const F32   DOT_OPACITY         = 0.7f;     // how opaque the dot is
const F32   WAVE_MOTION_RATE    = 1.5f;     // scalar applied to consecutive waves as a function of speaking amplitude

//--------------------------------------------------------------------------------------
// gesticulation constants
//--------------------------------------------------------------------------------------
const F32 DEFAULT_MINIMUM_GESTICULATION_AMPLITUDE   = 0.2f;
const F32 DEFAULT_MAXIMUM_GESTICULATION_AMPLITUDE   = 1.0f;

//--------------------------------------------------------------------------------------
// other constants
//--------------------------------------------------------------------------------------
const LLVector3 WORLD_UPWARD_DIRECTION = LLVector3( 0.0f, 0.0f, 1.0f ); // Z is up in SL

//------------------------------------------------------------------
// Initialize the statics
//------------------------------------------------------------------
bool LLVoiceVisualizer::sPrefsInitialized   = false;
bool LLVoiceVisualizer::sLipSyncEnabled     = false;
F32* LLVoiceVisualizer::sOoh                = NULL;
F32* LLVoiceVisualizer::sAah                = NULL;
U32  LLVoiceVisualizer::sOohs               = 0;
U32  LLVoiceVisualizer::sAahs               = 0;
F32  LLVoiceVisualizer::sOohAahRate         = 0.0f;
F32* LLVoiceVisualizer::sOohPowerTransfer   = NULL;
U32  LLVoiceVisualizer::sOohPowerTransfers  = 0;
F32  LLVoiceVisualizer::sOohPowerTransfersf = 0.0f;
F32* LLVoiceVisualizer::sAahPowerTransfer   = NULL;
U32  LLVoiceVisualizer::sAahPowerTransfers  = 0;
F32  LLVoiceVisualizer::sAahPowerTransfersf = 0.0f;


//-----------------------------------------------
// constructor
//-----------------------------------------------
LLVoiceVisualizer::LLVoiceVisualizer( const U8 type )
    : LLHUDEffect(type)
{
    mCurrentTime                    = mTimer.getTotalSeconds();
    mPreviousTime                   = mCurrentTime;
    mStartTime                      = mCurrentTime;
    mVoiceSourceWorldPosition       = LLVector3( 0.0f, 0.0f, 0.0f );
    mSpeakingAmplitude              = 0.0f;
    mCurrentlySpeaking              = false;
    mVoiceEnabled                   = false;
    mMinGesticulationAmplitude      = DEFAULT_MINIMUM_GESTICULATION_AMPLITUDE;
    mMaxGesticulationAmplitude      = DEFAULT_MAXIMUM_GESTICULATION_AMPLITUDE;
    mSoundSymbol.mActive            = true;
    mSoundSymbol.mPosition          = LLVector3( 0.0f, 0.0f, 0.0f );

    mTimer.reset();

    for (int i=0; i<NUM_VOICE_SYMBOL_WAVES; i++)
    {
        mSoundSymbol.mWaveFadeOutStartTime[i] = mCurrentTime;
        mSoundSymbol.mWaveActive[i] = false;
        mSoundSymbol.mWaveOpacity[i] = 1.0f;
        mSoundSymbol.mWaveExpansion[i] = 1.0f;
    }

    // The first instance loads the initial state from prefs.
    if (!sPrefsInitialized)
    {
        setPreferences();

        // Set up our listener to get updates on all prefs values we care about.
        gSavedSettings.getControl("LipSyncEnabled")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));
        gSavedSettings.getControl("LipSyncOohAahRate")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));
        gSavedSettings.getControl("LipSyncOoh")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));
        gSavedSettings.getControl("LipSyncAah")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));
        gSavedSettings.getControl("LipSyncOohPowerTransfer")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));
        gSavedSettings.getControl("LipSyncAahPowerTransfer")->getSignal()->connect(boost::bind(&LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged, _2));

        sPrefsInitialized = true;
    }

}//---------------------------------------------------

//---------------------------------------------------
void LLVoiceVisualizer::setMinGesticulationAmplitude( F32 m )
{
    mMinGesticulationAmplitude = m;

}//---------------------------------------------------

//---------------------------------------------------
void LLVoiceVisualizer::setMaxGesticulationAmplitude( F32 m )
{
    mMaxGesticulationAmplitude = m;

}//---------------------------------------------------

//---------------------------------------------------
void LLVoiceVisualizer::setVoiceEnabled( bool v )
{
    mVoiceEnabled = v;

}//---------------------------------------------------

//---------------------------------------------------
void LLVoiceVisualizer::setStartSpeaking()
{
    mStartTime              = mTimer.getTotalSeconds();
    mCurrentlySpeaking      = true;
    mSoundSymbol.mActive    = true;

}//---------------------------------------------------


//---------------------------------------------------
bool LLVoiceVisualizer::getCurrentlySpeaking()
{
    return mCurrentlySpeaking;

}//---------------------------------------------------


//---------------------------------------------------
void LLVoiceVisualizer::setStopSpeaking()
{
    mCurrentlySpeaking = false;
    mSpeakingAmplitude = 0.0f;

}//---------------------------------------------------


//---------------------------------------------------
void LLVoiceVisualizer::setSpeakingAmplitude( F32 a )
{
    mSpeakingAmplitude = a;

}//---------------------------------------------------

//------------------------------------------------------------------
// handles parameter updates
//------------------------------------------------------------------
bool LLVoiceVisualizer::handleVoiceVisualizerPrefsChanged(const LLSD& newvalue)
{
    // Note: Ignore the specific event value, we look up the ones we want
    LLVoiceVisualizer::setPreferences();
    return true;
}

//---------------------------------------------------
void LLVoiceVisualizer::setPreferences( )
{
    sLipSyncEnabled = gSavedSettings.getBOOL("LipSyncEnabled");
    sOohAahRate     = gSavedSettings.getF32("LipSyncOohAahRate");

    std::string oohString = gSavedSettings.getString("LipSyncOoh");
    lipStringToF32s (oohString, sOoh, sOohs);

    std::string aahString = gSavedSettings.getString("LipSyncAah");
    lipStringToF32s (aahString, sAah, sAahs);

    std::string oohPowerString = gSavedSettings.getString("LipSyncOohPowerTransfer");
    lipStringToF32s (oohPowerString, sOohPowerTransfer, sOohPowerTransfers);
    sOohPowerTransfersf = (F32) sOohPowerTransfers;

    std::string aahPowerString = gSavedSettings.getString("LipSyncAahPowerTransfer");
    lipStringToF32s (aahPowerString, sAahPowerTransfer, sAahPowerTransfers);
    sAahPowerTransfersf = (F32) sAahPowerTransfers;

}//---------------------------------------------------


//---------------------------------------------------
// convert a string of digits to an array of floats.
// the result for each digit is the value of the
// digit multiplied by 0.11
//---------------------------------------------------
void LLVoiceVisualizer::lipStringToF32s ( std::string& in_string, F32*& out_F32s, U32& count_F32s )
{
    delete[] out_F32s;  // get rid of the current array

    count_F32s = static_cast<U32>(in_string.length());
    if (count_F32s == 0)
    {
        // we don't like zero length arrays

        count_F32s  = 1;
        out_F32s       = new F32[1];
        out_F32s[0] = 0.0f;
    }
    else
    {
        out_F32s = new F32[count_F32s];

        for (U32 i=0; i<count_F32s; i++)
        {
            // we convert the characters 0 to 9 to their numeric value
            // anything else we take the low order four bits with a ceiling of 9

            U8 digit = in_string[i];
            U8 four_bits = digit % 16;
            if (four_bits > 9)
            {
                four_bits = 9;
            }
            out_F32s[i] = 0.11f * (F32) four_bits;
        }
    }

}//---------------------------------------------------


//--------------------------------------------------------------------------
// find the amount to blend the ooh and aah mouth morphs
//--------------------------------------------------------------------------
void LLVoiceVisualizer::lipSyncOohAah( F32& ooh, F32& aah )
{
    if (sLipSyncEnabled && mCurrentlySpeaking)
    {
        U32 transfer_index = (U32) (sOohPowerTransfersf * mSpeakingAmplitude);
        if (transfer_index >= sOohPowerTransfers)
        {
           transfer_index = sOohPowerTransfers - 1;
        }
        F32 transfer_ooh = sOohPowerTransfer[transfer_index];

        transfer_index = (U32) (sAahPowerTransfersf * mSpeakingAmplitude);
        if (transfer_index >= sAahPowerTransfers)
        {
           transfer_index = sAahPowerTransfers - 1;
        }
        F32 transfer_aah = sAahPowerTransfer[transfer_index];

        F64 current_time   = mTimer.getTotalSeconds();
        F64 elapsed_time   = current_time - mStartTime;
        U32 elapsed_frames = (U32) (elapsed_time * sOohAahRate);
        U32 elapsed_oohs   = elapsed_frames % sOohs;
        U32 elapsed_aahs   = elapsed_frames % sAahs;

        ooh = transfer_ooh * sOoh[elapsed_oohs];
        aah = transfer_aah * sAah[elapsed_aahs];

        /*
        LL_INFOS() << " elapsed frames " << elapsed_frames
                << " ooh "            << ooh
                << " aah "            << aah
                << " transfer ooh"    << transfer_ooh
                << " transfer aah"    << transfer_aah
                << " start time "     << mStartTime
                << " current time "   << current_time
                << " elapsed time "   << elapsed_time
                << " elapsed oohs "   << elapsed_oohs
                << " elapsed aahs "   << elapsed_aahs
                << LL_ENDL;
        */
    }
    else
    {
        ooh = 0.0f;
        aah = 0.0f;
    }

}//---------------------------------------------------


//---------------------------------------------------
// this method is inherited from HUD Effect
//---------------------------------------------------
namespace
{
// Camera-facing geometry avoids missing-image squares and font fallback glyphs.
void voiceDisc(const LLVector3& center, const LLVector3& left,
               const LLVector3& up, const LLColor4& color, F32 hole = 0.f,
               bool diamond = false, bool heart = false)
{
    const int segments = diamond ? 4 : 32;
    auto point = [&](F32 a) -> LLVector3
    {
        const F32 s = std::sin(a);
        const F32 x = heart ? s*s*s : std::cos(a);
        const F32 y = heart ? (13.f*std::cos(a)-5.f*std::cos(2.f*a)-
            2.f*std::cos(3.f*a)-std::cos(4.f*a))/17.f : std::sin(a);
        return left*x + up*y;
    };
    gGL.color4fv(color.mV);
    gGL.begin(LLRender::TRIANGLES);
    for (int i=0; i<segments; ++i)
    {
        const LLVector3 a = point(F_TWO_PI*F32(i)/F32(segments));
        const LLVector3 b = point(F_TWO_PI*F32(i+1)/F32(segments));
        const LLVector3 p = center+a, q = center+b;
        const LLVector3 r = center+a*hole, s = center+b*hole;
        gGL.vertex3fv(r.mV); gGL.vertex3fv(p.mV); gGL.vertex3fv(q.mV);
        if (hole > 0.f)
        {
            gGL.vertex3fv(r.mV); gGL.vertex3fv(q.mV); gGL.vertex3fv(s.mV);
        }
    }
    gGL.end();
}
// Small native geometry marks stay sharp and never require an icon texture.
void voiceTriangle(const LLVector3& center, const LLVector3& left, const LLVector3& up,
                   F32 ax,F32 ay,F32 bx,F32 by,F32 cx,F32 cy,const LLColor4& color)
{
    const LLVector3 a=center+left*ax+up*ay,b=center+left*bx+up*by,c=center+left*cx+up*cy;
    gGL.color4fv(color.mV);gGL.begin(LLRender::TRIANGLES);
    gGL.vertex3fv(a.mV);gGL.vertex3fv(b.mV);gGL.vertex3fv(c.mV);gGL.end();
}
void voiceCross(const LLVector3& center,const LLVector3& left,const LLVector3& up,const LLColor4& tint,bool metal)
{
    const F32 points[][2]={{-.20f,.20f},{-.20f,.65f},{-.42f,1.f},{.42f,1.f},{.20f,.65f},{.20f,.20f},
        {.65f,.20f},{1.f,.42f},{1.f,-.42f},{.65f,-.20f},{.20f,-.20f},{.20f,-.65f},
        {.42f,-1.f},{-.42f,-1.f},{-.20f,-.65f},{-.20f,-.20f},{-.65f,-.20f},{-1.f,-.42f},{-1.f,.42f},{-.65f,.20f}};
    auto vertex=[&](F32 x,F32 y)
    {
        LLColor4 color=tint;
        if(metal)
        {
            const F32 value=y>.05f ? .72f+.28f*y : (y>-.18f ? .35f : .80f+.15f*y);
            for(S32 k=0;k<3;++k)color.mV[k]*=value;
        }
        gGL.color4fv(color.mV);const LLVector3 v=center+left*x+up*y;gGL.vertex3fv(v.mV);
    };
    gGL.begin(LLRender::TRIANGLES);
    for(S32 i=0;i<20;++i){vertex(0.f,0.f);vertex(points[i][0],points[i][1]);vertex(points[(i+1)%20][0],points[(i+1)%20][1]);}
    gGL.end();
}

}

void LLVoiceVisualizer::render()
{
    static LLCachedControl<bool> show_visualizer(gSavedSettings, "VoiceVisualizerEnabled", true);
    if (!mVoiceEnabled || !show_visualizer || AeloPhoto::hidingTags())
    {
        return;
    }

    LL_PROFILE_ZONE_SCOPED_CATEGORY_UI;

    if ( mSoundSymbol.mActive )
    {
        mPreviousTime = mCurrentTime;
        mCurrentTime = mTimer.getTotalSeconds();

        //---------------------------------------------------------------
        // set the sound symbol position over the source (avatar's head)
        //---------------------------------------------------------------
        mSoundSymbol.mPosition = gAgent.getPosAgentFromGlobal(mPositionGlobal) + WORLD_UPWARD_DIRECTION * HEIGHT_ABOVE_HEAD;

        //---------------------------------------------------------------
        // some gl state
        //---------------------------------------------------------------
        LLGLSPipelineAlpha alpha_blend;
        LLGLDepthTest depth(GL_TRUE, GL_FALSE);
        LLGLDisable no_cull(GL_CULL_FACE);
        //LLGLDisable gls_stencil(GL_STENCIL_TEST);

        //-------------------------------------------------------------
        // create coordinates of the geometry for the dot
        //-------------------------------------------------------------
        LLViewerCamera* camera = LLViewerCamera::getInstance();
        const bool own=mAvatarID==gAgent.getID();
        const F32 indicatorScale=AurexaVoiceIndicator::scale(own);
        LLVector3 l = camera->getLeftAxis() * DOT_SIZE * indicatorScale;
        LLVector3 u = camera->getUpAxis()   * DOT_SIZE * indicatorScale;

        gGL.getTexUnit(0)->bind(LLViewerFetchedTexture::sWhiteImagep);
        static LLUIColor accent = LLUIColorTable::instance().getColor("AurexaSelected");
        static LLCachedControl<bool> reduced(gSavedSettings, "AurexaReducedMotion", false);
        LLColor4 voiceColor = accent.get();
        // Preserve the native overdriven-volume warning regardless of theme.
        if (mCurrentlySpeaking && mSpeakingAmplitude >= RED_THRESHOLD)
            voiceColor = LLColor4(1.f,.2f,.2f,1.f);
        voiceColor.mV[3] = mCurrentlySpeaking ? 1.f : DOT_OPACITY;
        const bool diamond = AurexaGlass::sims();
        const bool heart = AurexaGlass::cutecore() || AurexaGlass::kitty();
        const LLVector3 center = mSoundSymbol.mPosition;
        const bool muted=mAvatarID.notNull()&&(own?!LLVoiceClient::getInstance()->getUserPTTState():LLAvatarActions::isVoiceMuted(mAvatarID));
        if(muted&&gSavedPerAccountSettings.getBOOL("AurexaVoiceShowMutedIndicator"))
        {
            // Local mute/PTT state only. No other resident's private mic state is inferred.
            voiceDisc(center,l*1.2f,u*1.2f,LLColor4(.03f,.03f,.04f,.9f));
            voiceDisc(center,l*.5f,u*.8f,voiceColor);
            voiceTriangle(center,l,u,-1.f,-.8f,-.8f,-1.f,1.f,.8f,LLColor4(1,.3f,.3f,1));
            voiceTriangle(center,l,u,-.8f,-1.f,1.f,.8f,.8f,1.f,LLColor4(1,.3f,.3f,1));
            return;
        }
        if(AurexaGlass::chromeHearts())
        {
            voiceCross(center,l*1.18f,u*1.18f,LLColor4(.025f,.025f,.035f,.92f),false);
            voiceCross(center,l*1.08f,u*1.08f,LLColor4(.98f,.99f,1.f,.98f),true);
            voiceCross(center,l,u,voiceColor,true);
            voiceDisc(center,l*.18f,u*.18f,LLColor4(.04f,.04f,.06f,.95f));
        }
        else if(AurexaGlass::kuromi())
        {
            // Pointed jester ears, dark hood and a tiny pale skull face.
            const LLColor4 edge(.035f,.02f,.055f,.95f);
            voiceTriangle(center,l,u,-.95f,.25f,-1.05f,1.45f,-.10f,.65f,edge);
            voiceTriangle(center,l,u,.95f,.25f,1.05f,1.45f,.10f,.65f,edge);
            voiceTriangle(center,l,u,-.79f,.45f,-.94f,1.20f,-.27f,.68f,voiceColor);
            voiceTriangle(center,l,u,.79f,.45f,.94f,1.20f,.27f,.68f,voiceColor);
            voiceDisc(center,l*1.12f,u*.96f,LLColor4(.95f,.86f,1.f,.95f));
            voiceDisc(center,l,u*.84f,edge);
            voiceDisc(center,l*.78f,u*.66f,voiceColor);
            const LLColor4 face(.99f,.89f,.98f,voiceColor.mV[3]);
            voiceDisc(center+u*.08f,l*.40f,u*.35f,face);
            voiceDisc(center-l*.15f+u*.08f,l*.09f,u*.12f,edge);
            voiceDisc(center+l*.15f+u*.08f,l*.09f,u*.12f,edge);
            for(S32 tooth=-1;tooth<=1;++tooth)
                voiceDisc(center+l*(F32(tooth)*.12f)-u*.28f,l*.05f,u*.10f,face);
        }
        else
        {
        // Dark outer edge plus pale inner edge separates the mark on any scene.
        voiceDisc(center,l*1.18f,u*1.18f,LLColor4(.025f,.025f,.04f,.85f),0.f,diamond,heart);
        voiceDisc(center,l*1.06f,u*1.06f,LLColor4(.97f,.97f,1.f,.95f),0.f,diamond,heart);
        voiceDisc(center,l,u,voiceColor,0.f,diamond,heart);
        }
        if (AurexaGlass::pupcore())
        {
            const LLColor4 ink(.99f,.97f,.98f,.98f);
            voiceDisc(center-u*.25f,l*.35f,u*.28f,ink);
            for (int toe=0; toe<4; ++toe)
            {
                const F32 x = -.55f + F32(toe)*.36f;
                const F32 y = (toe==0 || toe==3) ? .15f : .45f;
                voiceDisc(center+l*x+u*y,l*.15f,u*.20f,ink);
            }
        }

        //--------------------------------------------------------------------------------------
        // if currently speaking, trigger waves (1 through 6) based on speaking amplitude
        //--------------------------------------------------------------------------------------
        if ( mCurrentlySpeaking )
        {
            F32 min = 0.2f;
            F32 max = 0.7f;
            F32 fraction = ( mSpeakingAmplitude - min ) / ( max - min );

            // in case mSpeakingAmplitude > max....
            if ( fraction > 1.0f )
            {
                fraction = 1.0f;
            }

            S32 level = 1 + (int)( fraction * ( NUM_VOICE_SYMBOL_WAVES - 2 ) );

            for (int i=0; i<level+1; i++)
            {
                mSoundSymbol.mWaveActive            [i] = true;
                mSoundSymbol.mWaveOpacity           [i] = 1.0f;
                mSoundSymbol.mWaveFadeOutStartTime  [i] = mCurrentTime;
            }

        } // if currently speaking

        for (int i=0; i<NUM_VOICE_SYMBOL_WAVES; i++)
        {
            if ( mSoundSymbol.mWaveActive[i] )
            {
                F32 fadeOutFraction = (F32)( mCurrentTime - mSoundSymbol.mWaveFadeOutStartTime[i] ) / FADE_OUT_DURATION;

                mSoundSymbol.mWaveOpacity[i] = 1.0f - fadeOutFraction;

                if ( mSoundSymbol.mWaveOpacity[i] < 0.0f )
                {
                    mSoundSymbol.mWaveFadeOutStartTime  [i] = mCurrentTime;
                    mSoundSymbol.mWaveOpacity           [i] = 0.0f;
                    mSoundSymbol.mWaveActive            [i] = false;
                }

                //----------------------------------------------------------------------------------
                // This is where we calculate the expansion of the waves - that is, the
                // rate at which they are scaled greater than 1.0 so that they grow over time.
                //----------------------------------------------------------------------------------
                F32 timeSlice = (F32)( mCurrentTime - mPreviousTime );
                F32 waveSpeed = mSpeakingAmplitude * WAVE_MOTION_RATE;
                mSoundSymbol.mWaveExpansion[i] *= ( 1.0f + EXPANSION_RATE * timeSlice * waveSpeed );

                if ( mSoundSymbol.mWaveExpansion[i] > EXPANSION_MAX )
                {
                    mSoundSymbol.mWaveExpansion[i] = 1.0f;
                }

                //----------------------------------------------------------------------------------
                // create geometry for the wave billboard textures
                //----------------------------------------------------------------------------------
                F32 width   = i * WAVE_WIDTH_SCALE  * mSoundSymbol.mWaveExpansion[i] * indicatorScale;
                F32 height  = i * WAVE_HEIGHT_SCALE * mSoundSymbol.mWaveExpansion[i] * indicatorScale;

                // Keep voice-driven timing, expansion and fade; no texture loading.
                // Reduced motion retains the speaking color without expanding waves.
                if (i > 0 && !reduced)
                {
                    LLColor4 waveColor = voiceColor;
                    waveColor.mV[3] = .65f*mSoundSymbol.mWaveOpacity[i];
                    voiceDisc(mSoundSymbol.mPosition,
                        camera->getLeftAxis()*width,
                        camera->getUpAxis()*height, waveColor, .82f);
                }

            } //if ( mSoundSymbol.mWaveActive[i] )

        }// for loop

    }//if ( mSoundSymbol.mActive )

}//---------------------------------------------------

//---------------------------------------------------
void LLVoiceVisualizer::setVoiceSourceWorldPosition( const LLVector3 &p )
{
    mVoiceSourceWorldPosition   = p;

}//---------------------------------------------------

//---------------------------------------------------
VoiceGesticulationLevel LLVoiceVisualizer::getCurrentGesticulationLevel()
{
    VoiceGesticulationLevel gesticulationLevel = VOICE_GESTICULATION_LEVEL_OFF; //default

    //-----------------------------------------------------------------------------------------
    // Within the range of gesticulation amplitudes, the sound signal is split into
    // three equal amplitude regimes, each specifying one of three gesticulation levels.
    //-----------------------------------------------------------------------------------------
    F32 range = mMaxGesticulationAmplitude - mMinGesticulationAmplitude;

            if ( mSpeakingAmplitude > mMinGesticulationAmplitude + range * 0.5f )   { gesticulationLevel = VOICE_GESTICULATION_LEVEL_HIGH;      }
    else    if ( mSpeakingAmplitude > mMinGesticulationAmplitude + range * 0.25f    )   { gesticulationLevel = VOICE_GESTICULATION_LEVEL_MEDIUM;    }
    else    if ( mSpeakingAmplitude > mMinGesticulationAmplitude + range * 0.00000f )   { gesticulationLevel = VOICE_GESTICULATION_LEVEL_LOW;       }

    return gesticulationLevel;

}//---------------------------------------------------



//------------------------------------
// Destructor
//------------------------------------
LLVoiceVisualizer::~LLVoiceVisualizer()
{
}//----------------------------------------------


//---------------------------------------------------
// "packData" is inherited from HUDEffect
//---------------------------------------------------
void LLVoiceVisualizer::packData(LLMessageSystem *mesgsys)
{
    // Pack the default data
    LLHUDEffect::packData(mesgsys);

    // TODO -- pack the relevant data for voice effects
    // we'll come up with some cool configurations....TBD
    //U8 packed_data[41];
    //mesgsys->addBinaryDataFast(_PREHASH_TypeData, packed_data, 41);
    U8 packed_data = 0;
    mesgsys->addBinaryDataFast(_PREHASH_TypeData, &packed_data, 1);
}


//---------------------------------------------------
// "unpackData" is inherited from HUDEffect
//---------------------------------------------------
void LLVoiceVisualizer::unpackData(LLMessageSystem *mesgsys, S32 blocknum)
{
    // TODO -- find the speaker, unpack binary data, set the properties of this effect
    /*
    LLHUDEffect::unpackData(mesgsys, blocknum);
    LLUUID source_id;
    LLUUID target_id;
    S32 size = mesgsys->getSizeFast(_PREHASH_Effect, blocknum, _PREHASH_TypeData);
    if (size != 1)
    {
        LL_WARNS() << "Voice effect with bad size " << size << LL_ENDL;
        return;
    }
    mesgsys->getBinaryDataFast(_PREHASH_Effect, _PREHASH_TypeData, packed_data, 1, blocknum);
    */
}


//------------------------------------------------------------------
// this method is inherited from HUD Effect
//------------------------------------------------------------------
void LLVoiceVisualizer::markDead()
{
    mCurrentlySpeaking      = false;
    mVoiceEnabled           = false;
    mSoundSymbol.mActive    = false;

    LLHUDEffect::markDead();
}//------------------------------------------------------------------
