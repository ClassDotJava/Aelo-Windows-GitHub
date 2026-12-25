/**
 * @file audioengine_openal.cpp
 * @brief implementation of audio engine using OpenAL
 * support as a OpenAL 3D implementation
 *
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


#ifndef LL_AUDIOENGINE_OPENAL_H
#define LL_AUDIOENGINE_OPENAL_H

#include "llaudioengine.h"
#include "lllistener_openal.h"
#include "llwindgen.h"
#include "llatomic.h"

class LLAudioEngine_OpenAL : public LLAudioEngine
{
    public:
        LLAudioEngine_OpenAL();
        virtual ~LLAudioEngine_OpenAL();

        virtual bool init(void *user_data, const std::string &app_title);
        virtual std::string getDriverName(bool verbose);
        virtual LLStreamingAudioInterface* createDefaultStreamingAudioImpl() const { return nullptr; }
        virtual void allocateListener();

        virtual void shutdown();
        virtual void idle();

        void setInternalGain(F32 gain);
        bool startLocalMusic(const S16* pcm, S32 frames, S32 rate, F32 gain) override;
        S32 localMusicFrame(F32 gain) override;
        void stopLocalMusic() override;
        void playLocalUICue(const S16* samples, S32 count, S32 rate, F32 gain) override;
        // Short mono loops of one length, one after another in the samples.
        // They start in the same instant and stay in step. All begin silent.
        bool startLoops(const S16* samples, S32 frames, S32 count, S32 rate);
        // They follow the volume of the interface, or are music and have it in their gain.
        void setLoopGain(S32 index, F32 gain, bool music = false);
        void setLoopPitch(F32 pitch);
        void restartLoops(S32 index = -1); // one of them, or all in the same instant
        S32 loopFrame() const; // where they are, or -1
        void stopLoops();

        LLAudioBuffer* createBuffer();
        LLAudioChannel* createChannel();

        /*virtual*/ bool initWind();
        /*virtual*/ void cleanupWind();
        /*virtual*/ void updateWind(LLVector3 direction, F32 camera_altitude);

    private:
        ALuint mLocalMusicSource = AL_NONE;
        ALuint mLocalMusicBuffer = AL_NONE;
        static constexpr S32 MaxLoops = 12;
        ALuint mLoopSources[MaxLoops] = {};
        ALuint mLoopBuffers[MaxLoops] = {};
        S32 mLoops = 0;
        struct UIVoice
        {
            ALuint source = AL_NONE;
            ALuint buffer = AL_NONE;
        };
        // Keep the tail of the previous tick intact while turning a control.
        UIVoice mLocalCues[4];
        typedef F32 WIND_SAMPLE_T;
        LLWindGen<WIND_SAMPLE_T> *mWindGen;
        F32 *mWindBuf;
        U32 mWindBufFreq;
        U32 mWindBufSamples;
        U32 mWindBufBytes;
        ALuint mWindSource;
        int mNumEmptyWindALBuffers;

        static const int MAX_NUM_WIND_BUFFERS = 80;
        static const float WIND_BUFFER_SIZE_SEC; // 1/20th sec

        ALCdevice* mALDevice;

        bool mHasReopenExt;
        LPALCREOPENDEVICESOFT mReopenDeviceSOFT;

        bool mHasSystemEventsExt;
        LPALCEVENTCONTROLSOFT mEventControlSOFT;
        LPALCEVENTCALLBACKSOFT mEventCallbackSOFT;

        // Set by onDeviceEventSOFT(), consumed by idle()
        LLAtomicBool mDefaultDeviceChanged;

        static void ALC_APIENTRY onDeviceEventSOFT(ALCenum eventType, ALCenum deviceType,
                                                     ALCdevice* device, ALCsizei length,
                                                     const ALCchar* message, void* userParam) noexcept;
        void reopenOnDefaultDevice();
};

class LLAudioChannelOpenAL : public LLAudioChannel
{
    public:
        LLAudioChannelOpenAL();
        virtual ~LLAudioChannelOpenAL();
    protected:
        /*virtual*/ void play();
        /*virtual*/ void playSynced(LLAudioChannel *channelp);
        /*virtual*/ void cleanup();
        /*virtual*/ bool isPlaying();

        /*virtual*/ bool updateBuffer();
        /*virtual*/ void update3DPosition();
        /*virtual*/ void updateLoop();

        void updateOcclusion();
        ALuint mOcclusionFilter = AL_NONE;
        F32 mOcclusionGain = 1.f;
        ALuint mALSource;
            ALint mLastSamplePos;
};

class LLAudioBufferOpenAL : public LLAudioBuffer{
    public:
        LLAudioBufferOpenAL();
        virtual ~LLAudioBufferOpenAL();

        bool loadWAV(const std::string& filename);
        U32 getLength();

        friend class LLAudioChannelOpenAL;
    protected:
        void cleanup();
        ALuint getBuffer() {return mALBuffer;}

        ALuint mALBuffer;
};

#endif
