/**
 * @file audioengine_openal.cpp
 * @brief implementation of audio engine using OpenAL
 * support as a OpenAL 3D implementation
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

#include "linden_common.h"
#include "lldir.h"

#include "llaudioengine_openal.h"
#include <cmath>
#include "lllistener_openal.h"
#include <AL/efx.h>
#include <cstring>
namespace {
struct AeloEFX {
 LPALGENFILTERS gen=nullptr; LPALDELETEFILTERS del=nullptr; LPALFILTERI integer=nullptr; LPALFILTERF scalar=nullptr;
 template<class T> static void load(T& fn,const char* name){auto address=alGetProcAddress(name);static_assert(sizeof(fn)==sizeof(address),"EFX pointer size");std::memcpy(&fn,&address,sizeof(fn));}
 AeloEFX(){auto* context=alcGetCurrentContext();if(!context || !alcIsExtensionPresent(alcGetContextsDevice(context),"ALC_EXT_EFX"))return;
  load(gen,"alGenFilters");load(del,"alDeleteFilters");load(integer,"alFilteri");load(scalar,"alFilterf");}
 bool ready() const {return gen && del && integer && scalar;}
};
AeloEFX& aeloEFX(){static AeloEFX api;return api;}
}



const float LLAudioEngine_OpenAL::WIND_BUFFER_SIZE_SEC = 0.05f;

LLAudioEngine_OpenAL::LLAudioEngine_OpenAL()
    :
    mWindGen(NULL),
    mWindBuf(NULL),
    mWindBufFreq(0),
    mWindBufSamples(0),
    mWindBufBytes(0),
    mWindSource(AL_NONE),
    mNumEmptyWindALBuffers(MAX_NUM_WIND_BUFFERS),
    mALDevice(NULL),
    mHasReopenExt(false),
    mReopenDeviceSOFT(NULL),
    mHasSystemEventsExt(false),
    mEventControlSOFT(NULL),
    mEventCallbackSOFT(NULL),
    mDefaultDeviceChanged(false)
{
}

// virtual
LLAudioEngine_OpenAL::~LLAudioEngine_OpenAL()
{
}

// virtual
bool LLAudioEngine_OpenAL::init(void* userdata, const std::string &app_title)
{
    mWindGen = NULL;
    LLAudioEngine::init(userdata, app_title);

    if(!alutInit(NULL, NULL))
    {
        LL_WARNS() << "LLAudioEngine_OpenAL::init() ALUT initialization failed: " << alutGetErrorString (alutGetError ()) << LL_ENDL;
        return false;
    }

    LL_INFOS() << "LLAudioEngine_OpenAL::init() OpenAL successfully initialized" << LL_ENDL;

    LL_INFOS() << "OpenAL version: "
        << ll_safe_string(alGetString(AL_VERSION)) << LL_ENDL;
    LL_INFOS() << "OpenAL vendor: "
        << ll_safe_string(alGetString(AL_VENDOR)) << LL_ENDL;
    LL_INFOS() << "OpenAL renderer: "
        << ll_safe_string(alGetString(AL_RENDERER)) << LL_ENDL;

    ALint major = alutGetMajorVersion ();
    ALint minor = alutGetMinorVersion ();
    LL_INFOS() << "ALUT version: " << major << "." << minor << LL_ENDL;

    ALCdevice *device = alcGetContextsDevice(alcGetCurrentContext());

    alcGetIntegerv(device, ALC_MAJOR_VERSION, 1, &major);
    alcGetIntegerv(device, ALC_MINOR_VERSION, 1, &minor);
    LL_INFOS() << "ALC version: " << major << "." << minor << LL_ENDL;

    LL_INFOS() << "ALC default device: "
        << ll_safe_string(alcGetString(device,
                           ALC_DEFAULT_DEVICE_SPECIFIER))
        << LL_ENDL;

    mALDevice = device;

    mHasReopenExt = alcIsExtensionPresent(mALDevice, "ALC_SOFT_reopen_device");
    if (mHasReopenExt)
    {
        mReopenDeviceSOFT = (LPALCREOPENDEVICESOFT)alcGetProcAddress(mALDevice, "alcReopenDeviceSOFT");
        mHasReopenExt = (mReopenDeviceSOFT != NULL);
    }
    LL_INFOS() << "ALC_SOFT_reopen_device " << (mHasReopenExt ? "supported" : "NOT supported") << LL_ENDL;

    mHasSystemEventsExt = alcIsExtensionPresent(mALDevice, "ALC_SOFT_system_events");
    if (mHasSystemEventsExt)
    {
        mEventControlSOFT = (LPALCEVENTCONTROLSOFT)alcGetProcAddress(mALDevice, "alcEventControlSOFT");
        mEventCallbackSOFT = (LPALCEVENTCALLBACKSOFT)alcGetProcAddress(mALDevice, "alcEventCallbackSOFT");
        mHasSystemEventsExt = (mEventControlSOFT != NULL && mEventCallbackSOFT != NULL);
    }
    LL_INFOS() << "ALC_SOFT_system_events " << (mHasSystemEventsExt ? "supported" : "NOT supported") << LL_ENDL;

    if (mHasReopenExt && mHasSystemEventsExt)
    {
        mEventCallbackSOFT(&LLAudioEngine_OpenAL::onDeviceEventSOFT, this);
        ALCenum events[] = { ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT };
        mEventControlSOFT(1, events, ALC_TRUE);
        LL_INFOS() << "Registered for ALC default-device-change notifications" << LL_ENDL;
    }
    else
    {
        LL_INFOS() << "Dynamic OS default output device following is not available; "
            << "a viewer restart will be needed to pick up default device changes" << LL_ENDL;
    }

    return true;
}

// virtual
std::string LLAudioEngine_OpenAL::getDriverName(bool verbose)
{
    ALCdevice *device = alcGetContextsDevice(alcGetCurrentContext());
    std::ostringstream version;

    version <<
        "OpenAL";

    if (verbose)
    {
        version <<
            ", version " <<
            ll_safe_string(alGetString(AL_VERSION)) <<
            " / " <<
            ll_safe_string(alGetString(AL_VENDOR)) <<
            " / " <<
            ll_safe_string(alGetString(AL_RENDERER));

        if (device)
            version <<
                ": " <<
                ll_safe_string(alcGetString(device,
                    ALC_DEFAULT_DEVICE_SPECIFIER));
    }

    return version.str();
}

// virtual
void LLAudioEngine_OpenAL::allocateListener()
{
    mListenerp = (LLListener *) new LLListener_OpenAL();
    if(!mListenerp)
    {
        LL_WARNS() << "LLAudioEngine_OpenAL::allocateListener() Listener creation failed" << LL_ENDL;
    }
}

// virtual
void LLAudioEngine_OpenAL::idle()
{
    LLAudioEngine::idle();

    if (mDefaultDeviceChanged)
    {
        mDefaultDeviceChanged = false;
        reopenOnDefaultDevice();
    }
}

// static
void ALC_APIENTRY LLAudioEngine_OpenAL::onDeviceEventSOFT(ALCenum eventType, ALCenum /*deviceType*/,
                                                            ALCdevice* /*device*/, ALCsizei /*length*/,
                                                            const ALCchar* /*message*/, void* userParam) noexcept
{
    // This may run on OpenAL's internal thread, so just flip the mDefaultDeviceChanged flag
    // and handle device change in idle().
    if (eventType == ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT)
    {
        LLAudioEngine_OpenAL* self = static_cast<LLAudioEngine_OpenAL*>(userParam);
        if (self)
        {
            self->mDefaultDeviceChanged = true;
        }
    }
}

void LLAudioEngine_OpenAL::reopenOnDefaultDevice()
{
    if (!mHasReopenExt || !mReopenDeviceSOFT || !mALDevice)
    {
        return;
    }

    std::string old_name = ll_safe_string(alcGetString(mALDevice, ALC_DEVICE_SPECIFIER));
    LL_INFOS() << "OS default audio device changed; reopening OpenAL device (was: "
        << old_name << ")" << LL_ENDL;

    // Clear any prior device error state so failures below report accurately.
    (void)alcGetError(mALDevice);

    if (mReopenDeviceSOFT(mALDevice, NULL, NULL))
    {
        LL_INFOS() << "OpenAL device reopened successfully, now on: "
            << ll_safe_string(alcGetString(mALDevice, ALC_DEVICE_SPECIFIER)) << LL_ENDL;
    }
    else
    {
        ALCenum error = alcGetError(mALDevice);
        LL_WARNS() << "alcReopenDeviceSOFT() failed: alc error " << error << LL_ENDL;
    }
}

// virtual
void LLAudioEngine_OpenAL::shutdown()
{
    LL_INFOS() << "About to LLAudioEngine::shutdown()" << LL_ENDL;

    if (mHasReopenExt && mHasSystemEventsExt && mEventControlSOFT && mEventCallbackSOFT)
    {
        ALCenum events[] = { ALC_EVENT_TYPE_DEFAULT_DEVICE_CHANGED_SOFT };
        mEventControlSOFT(1, events, ALC_FALSE);
        mEventCallbackSOFT(NULL, NULL);
    }

    stopLocalMusic();
    stopLoops();
    for (auto& voice : mLocalCues)
    {
        if (alcGetCurrentContext())
        {
            if (voice.source) alDeleteSources(1, &voice.source);
            if (voice.buffer) alDeleteBuffers(1, &voice.buffer);
        }
        voice = {};
    }
    LLAudioEngine::shutdown();

    // If a subsequent error occurs while there is still an error recorded
    // internally, the second error will simply be ignored.
    // Clear previous error to make sure we will captuare a valid failure reason
    ALenum error = alutGetError();
    if (error != ALUT_ERROR_NO_ERROR)
    {
        LL_WARNS() << "Uncleared error state prior to shutdown: "
            << alutGetErrorString(error) << LL_ENDL;
    }

    // Mac OS' alutExit can trip over stale error state. Drain it.
    if (alcGetCurrentContext() != NULL)
    {
        // Avoid potential infinite loops.
        for (int i = 0; i < 16; ++i)
        {
            if (alGetError() == AL_NO_ERROR)
            {
                break;
            }
        }
        ALenum error = alGetError();
        if (error != AL_NO_ERROR)
        {
             LL_WARNS() << "Uncleared error state prior to shutdown: " << error << LL_ENDL;
        }
    }

    LL_INFOS() << "About to alutExit()" << LL_ENDL;
    if(!alutExit())
    {
        LL_WARNS() << "LLAudioEngine_OpenAL::shutdown() ALUT shutdown failed: " << alutGetErrorString (alutGetError ()) << LL_ENDL;
    }

    LL_INFOS() << "LLAudioEngine_OpenAL::shutdown() OpenAL successfully shut down" << LL_ENDL;

    delete mListenerp;
    mListenerp = NULL;
}

LLAudioBuffer *LLAudioEngine_OpenAL::createBuffer()
{
    return new LLAudioBufferOpenAL();
}

LLAudioChannel *LLAudioEngine_OpenAL::createChannel()
{
    return new LLAudioChannelOpenAL();
}

void LLAudioEngine_OpenAL::setInternalGain(F32 gain)
{
    //LL_INFOS() << "LLAudioEngine_OpenAL::setInternalGain() Gain: " << gain << LL_ENDL;
    alListenerf(AL_GAIN, gain);
}

void LLAudioEngine_OpenAL::playLocalUICue(const S16* samples, S32 count, S32 rate, F32 gain)
{
    if (!samples || count < 1 || rate < 8000 || rate > 96000 || count > rate / 2 ||
        getMuted() || gain <= 0.f || !alcGetCurrentContext()) return;

    const F32 volume = llclamp(gain * getSecondaryGain(AUDIO_TYPE_UI), 0.f, 1.f);
    if (volume <= 0.f) return;
    alGetError();
    for (auto& voice : mLocalCues)
    {
        if (voice.source)
        {
            ALint state = AL_STOPPED;
            alGetSourcei(voice.source, AL_SOURCE_STATE, &state);
            if (state == AL_PLAYING) continue;
            alSourcei(voice.source, AL_BUFFER, AL_NONE);
        }
        else
        {
            alGenSources(1, &voice.source);
            if (alGetError() != AL_NO_ERROR) return;
            alSourcei(voice.source, AL_SOURCE_RELATIVE, AL_TRUE);
            alSourcef(voice.source, AL_ROLLOFF_FACTOR, 0.f);
        }
        if (!voice.buffer) alGenBuffers(1, &voice.buffer);
        if (alGetError() != AL_NO_ERROR) return;
        alBufferData(voice.buffer, AL_FORMAT_MONO16, samples, count * 2, rate);
        if (alGetError() != AL_NO_ERROR) return;
        alSourcei(voice.source, AL_BUFFER, static_cast<ALint>(voice.buffer));
        alSourcef(voice.source, AL_GAIN, volume);
        alSourcePlay(voice.source);
        alGetError();
        return;
    }
}

bool LLAudioEngine_OpenAL::startLoops(const S16* samples, S32 frames, S32 count, S32 rate)
{
    stopLoops();
    if (!samples || frames <= 0 || frames > 4 * 1024 * 1024 || count <= 0 || count > MaxLoops || rate <= 0 ||
        !alcGetCurrentContext())
        return false;
    alGetError();
    alGenBuffers(count, mLoopBuffers);
    if (alGetError() != AL_NO_ERROR)
    {
        std::fill(std::begin(mLoopBuffers), std::end(mLoopBuffers), ALuint(AL_NONE));
        return false;
    }
    mLoops = count;
    alGenSources(count, mLoopSources);
    if (alGetError() != AL_NO_ERROR)
    {
        std::fill(std::begin(mLoopSources), std::end(mLoopSources), ALuint(AL_NONE));
        stopLoops();
        return false;
    }
    for (S32 i = 0; i < count; ++i)
    {
        alBufferData(mLoopBuffers[i], AL_FORMAT_MONO16, samples + S64(i) * frames, frames * 2, rate);
        alSourcei(mLoopSources[i], AL_BUFFER, static_cast<ALint>(mLoopBuffers[i]));
        alSourcei(mLoopSources[i], AL_LOOPING, AL_TRUE);
        alSourcei(mLoopSources[i], AL_SOURCE_RELATIVE, AL_TRUE);
        alSourcef(mLoopSources[i], AL_ROLLOFF_FACTOR, 0.f);
        alSourcef(mLoopSources[i], AL_GAIN, 0.f);
    }
    if (alGetError() == AL_NO_ERROR)
    {
        alSourcePlayv(count, mLoopSources);
        if (alGetError() == AL_NO_ERROR) return true;
    }
    stopLoops();
    return false;
}

void LLAudioEngine_OpenAL::setLoopGain(S32 index, F32 gain, bool music)
{
    if (index >= 0 && index < mLoops && mLoopSources[index] && alcGetCurrentContext())
        alSourcef(mLoopSources[index], AL_GAIN, llclamp(music ? gain : gain * getSecondaryGain(AUDIO_TYPE_UI), 0.f, 1.f));
}

void LLAudioEngine_OpenAL::setLoopPitch(F32 pitch)
{
    ALCcontext* context = alcGetCurrentContext();
    if (!mLoops || !mLoopSources[0] || !context) return;
    // All of them between two steps of the mixer, or they would drift apart.
    alcSuspendContext(context);
    for (S32 i = 0; i < mLoops; ++i) alSourcef(mLoopSources[i], AL_PITCH, llclamp(pitch, .25f, 2.f));
    alcProcessContext(context);
}

void LLAudioEngine_OpenAL::restartLoops(S32 index)
{
    if (!mLoops || !mLoopSources[0] || index >= mLoops || !alcGetCurrentContext()) return;
    const S32 count = index < 0 ? mLoops : 1;
    const ALuint* first = mLoopSources + llmax(0, index);
    alSourceRewindv(count, first);
    alSourcePlayv(count, first);
}

S32 LLAudioEngine_OpenAL::loopFrame() const
{
    if (!mLoops || !mLoopSources[0] || !alcGetCurrentContext()) return -1;
    ALint state = AL_STOPPED, frame = -1;
    alGetSourcei(mLoopSources[0], AL_SOURCE_STATE, &state);
    if (state == AL_PLAYING) alGetSourcei(mLoopSources[0], AL_SAMPLE_OFFSET, &frame);
    return frame;
}

void LLAudioEngine_OpenAL::stopLoops()
{
    if (mLoops && alcGetCurrentContext())
    {
        if (mLoopSources[0])
        {
            alSourceStopv(mLoops, mLoopSources);
            alDeleteSources(mLoops, mLoopSources);
        }
        if (mLoopBuffers[0]) alDeleteBuffers(mLoops, mLoopBuffers);
        alGetError();
    }
    std::fill(std::begin(mLoopSources), std::end(mLoopSources), ALuint(AL_NONE));
    std::fill(std::begin(mLoopBuffers), std::end(mLoopBuffers), ALuint(AL_NONE));
    mLoops = 0;
}

bool LLAudioEngine_OpenAL::startLocalMusic(const S16* pcm, S32 frames, S32 rate, F32 gain)
{
    stopLocalMusic();
    if (!pcm || frames <= 0 || frames > 16 * 1024 * 1024 || rate <= 0 || !alcGetCurrentContext())
        return false;
    alGetError();
    alGenBuffers(1, &mLocalMusicBuffer);
    if (alGetError() != AL_NO_ERROR) return false;
    alBufferData(mLocalMusicBuffer, AL_FORMAT_STEREO16, pcm, frames * 4, rate);
    if (alGetError() == AL_NO_ERROR)
    {
        alGenSources(1, &mLocalMusicSource);
        if (alGetError() == AL_NO_ERROR)
        {
            alSourcei(mLocalMusicSource, AL_BUFFER, static_cast<ALint>(mLocalMusicBuffer));
            alSourcei(mLocalMusicSource, AL_LOOPING, AL_TRUE);
            alSourcei(mLocalMusicSource, AL_SOURCE_RELATIVE, AL_TRUE);
            alSourcef(mLocalMusicSource, AL_ROLLOFF_FACTOR, 0.f);
            alSourcef(mLocalMusicSource, AL_GAIN, gain);
            alSourcePlay(mLocalMusicSource);
            if (alGetError() == AL_NO_ERROR) return true;
        }
    }
    stopLocalMusic();
    return false;
}

S32 LLAudioEngine_OpenAL::localMusicFrame(F32 gain)
{
    if (!mLocalMusicSource || !alcGetCurrentContext()) return -1;
    ALint state = AL_STOPPED, frame = -1;
    alSourcef(mLocalMusicSource, AL_GAIN, gain);
    alGetSourcei(mLocalMusicSource, AL_SOURCE_STATE, &state);
    if (state == AL_PLAYING) alGetSourcei(mLocalMusicSource, AL_SAMPLE_OFFSET, &frame);
    return frame;
}

void LLAudioEngine_OpenAL::stopLocalMusic()
{
    if (alcGetCurrentContext())
    {
        if (mLocalMusicSource)
        {
            alSourceStop(mLocalMusicSource);
            alDeleteSources(1, &mLocalMusicSource);
        }
        if (mLocalMusicBuffer) alDeleteBuffers(1, &mLocalMusicBuffer);
    }
    mLocalMusicSource = AL_NONE;
    mLocalMusicBuffer = AL_NONE;
}

LLAudioChannelOpenAL::LLAudioChannelOpenAL()
    :
    mALSource(AL_NONE),
    mLastSamplePos(0)
{
    alGenSources(1, &mALSource);
}

LLAudioChannelOpenAL::~LLAudioChannelOpenAL()
{
    cleanup();
    alDeleteSources(1, &mALSource);
}

void LLAudioChannelOpenAL::cleanup()
{
    alSourceStop(mALSource);
    if(mOcclusionFilter!=AL_NONE){alSourcei(mALSource,AL_DIRECT_FILTER,AL_FILTER_NULL);aeloEFX().del(1,&mOcclusionFilter);mOcclusionFilter=AL_NONE;}
    mOcclusionGain=1.f;
    alSourcei(mALSource, AL_BUFFER, AL_NONE);

    mCurrentBufferp = NULL;
}

void LLAudioChannelOpenAL::play()
{
    if (mALSource == AL_NONE)
    {
        LL_WARNS() << "Playing without a mALSource, aborting" << LL_ENDL;
        return;
    }

    if(!isPlaying())
    {
        alSourcePlay(mALSource);
        getSource()->setPlayedOnce(true);
    }
}

void LLAudioChannelOpenAL::playSynced(LLAudioChannel *channelp)
{
    if (channelp)
    {
        LLAudioChannelOpenAL *masterchannelp =
            (LLAudioChannelOpenAL*)channelp;
        if (mALSource != AL_NONE &&
            masterchannelp->mALSource != AL_NONE)
        {
            // we have channels allocated to master and slave
            ALfloat master_offset;
            alGetSourcef(masterchannelp->mALSource, AL_SEC_OFFSET,
                     &master_offset);

            LL_INFOS() << "Syncing with master at " << master_offset
                << "sec" << LL_ENDL;
            // *TODO: detect when this fails, maybe use AL_SAMPLE_
            alSourcef(mALSource, AL_SEC_OFFSET, master_offset);
        }
    }
    play();
}

bool LLAudioChannelOpenAL::isPlaying()
{
    if (mALSource != AL_NONE)
    {
        ALint state;
        alGetSourcei(mALSource, AL_SOURCE_STATE, &state);
        if(state == AL_PLAYING)
        {
            return true;
        }
    }

    return false;
}

void LLAudioChannelOpenAL::updateOcclusion()
{
 const F32 amount=mCurrentSourcep?llclamp(mCurrentSourcep->getOcclusion(),0.f,1.f):0.f;
 // Nothing in the way, and never was: nothing to do.
 if(amount<=.001f && mOcclusionFilter==AL_NONE){mOcclusionGain=1.f;return;}
 // What stands in the way takes most of the level and nearly all of the
 // treble: through one wall a sound is quiet and dull, through a building
 // it is all but gone. The numbers are those of llaelowallaudiopolicy.h:
 // 28 dB of level and a further 40 dB of treble when fully shut in.
 const F32 level=std::pow(10.f,-28.f*amount/20.f),treble=llmax(.01f,std::pow(10.f,-40.f*amount/20.f));
 auto& api=aeloEFX();
 // Without the filter, half of the treble that cannot be taken off comes off the level.
 mOcclusionGain=api.ready()?level:level*std::sqrt(treble);
 if(!api.ready())return;
 if(mOcclusionFilter==AL_NONE)
 {
  alGetError();
  api.gen(1,&mOcclusionFilter);
  if(alGetError()!=AL_NO_ERROR || mOcclusionFilter==AL_NONE){mOcclusionFilter=AL_NONE;return;}
  api.integer(mOcclusionFilter,AL_FILTER_TYPE,AL_FILTER_LOWPASS);
  if(alGetError()!=AL_NO_ERROR){api.del(1,&mOcclusionFilter);mOcclusionFilter=AL_NONE;return;}
 }
 api.scalar(mOcclusionFilter,AL_LOWPASS_GAIN,1.f);
 api.scalar(mOcclusionFilter,AL_LOWPASS_GAINHF,treble);
 alSourcei(mALSource,AL_DIRECT_FILTER,amount>.001f?ALint(mOcclusionFilter):AL_FILTER_NULL);
}

bool LLAudioChannelOpenAL::updateBuffer()
{
    if (!mCurrentSourcep)
    {
        // This channel isn't associated with any source, nothing
        // to be updated
        return false;
    }

    updateOcclusion();
    if (LLAudioChannel::updateBuffer())
    {
        // Base class update returned true, which means that we need to actually
        // set up the source for a different buffer.
        LLAudioBufferOpenAL *bufferp = (LLAudioBufferOpenAL *)mCurrentSourcep->getCurrentBuffer();
        ALuint buffer = bufferp->getBuffer();
        alSourcei(mALSource, AL_BUFFER, buffer);
        mLastSamplePos = 0;
    }

    if (mCurrentSourcep)
    {
        alSourcef(mALSource, AL_GAIN,
              mCurrentSourcep->getGain() * getSecondaryGain() * mOcclusionGain);
        alSourcei(mALSource, AL_LOOPING,
              mCurrentSourcep->isLoop() ? AL_TRUE : AL_FALSE);
        alSourcef(mALSource, AL_ROLLOFF_FACTOR,
              gAudiop->mListenerp->getRolloffFactor());
    }

    return true;
}


void LLAudioChannelOpenAL::updateLoop()
{
    if (mALSource == AL_NONE)
    {
        return;
    }

    // Hack:  We keep track of whether we looped or not by seeing when the
    // sample position looks like it's going backwards.  Not reliable; may
    // yield false negatives.
    //
    ALint cur_pos;
    alGetSourcei(mALSource, AL_SAMPLE_OFFSET, &cur_pos);
    if (cur_pos < mLastSamplePos)
    {
        mLoopedThisFrame = true;
    }
    mLastSamplePos = cur_pos;
}


void LLAudioChannelOpenAL::update3DPosition()
{
    if(!mCurrentSourcep)
    {
        return;
    }
    if (mCurrentSourcep->isForcedPriority())
    {
        alSource3f(mALSource, AL_POSITION, 0.0, 0.0, 0.0);
        alSource3f(mALSource, AL_VELOCITY, 0.0, 0.0, 0.0);
        alSourcei (mALSource, AL_SOURCE_RELATIVE, AL_TRUE);
    } else {
        LLVector3 float_pos;
        float_pos.setVec(mCurrentSourcep->getPositionGlobal());
        alSourcefv(mALSource, AL_POSITION, float_pos.mV);
        alSourcefv(mALSource, AL_VELOCITY, mCurrentSourcep->getVelocity().mV);
        alSourcei (mALSource, AL_SOURCE_RELATIVE, AL_FALSE);
    }

    alSourcef(mALSource, AL_GAIN, mCurrentSourcep->getGain() * getSecondaryGain() * mOcclusionGain);
}

LLAudioBufferOpenAL::LLAudioBufferOpenAL()
{
    mALBuffer = AL_NONE;
}

LLAudioBufferOpenAL::~LLAudioBufferOpenAL()
{
    cleanup();
}

void LLAudioBufferOpenAL::cleanup()
{
    if(mALBuffer != AL_NONE)
    {
        alDeleteBuffers(1, &mALBuffer);
        mALBuffer = AL_NONE;
    }
}

bool LLAudioBufferOpenAL::loadWAV(const std::string& filename)
{
    cleanup();
    mALBuffer = alutCreateBufferFromFile(filename.c_str());
    if(mALBuffer == AL_NONE)
    {
        ALenum error = alutGetError();
        if (gDirUtilp->fileExists(filename))
        {
            LL_WARNS() <<
                "LLAudioBufferOpenAL::loadWAV() Error loading "
                << filename
                << " " << alutGetErrorString(error) << LL_ENDL;
        }
        else
        {
            // It's common for the file to not actually exist.
            LL_DEBUGS() <<
                "LLAudioBufferOpenAL::loadWAV() Error loading "
                 << filename
                 << " " << alutGetErrorString(error) << LL_ENDL;
        }
        return false;
    }

    return true;
}

U32 LLAudioBufferOpenAL::getLength()
{
    if(mALBuffer == AL_NONE)
    {
        return 0;
    }
    ALint length;
    alGetBufferi(mALBuffer, AL_SIZE, &length);
    return length / 2; // convert size in bytes to size in (16-bit) samples
}

// ------------

bool LLAudioEngine_OpenAL::initWind()
{
    ALenum error;
    LL_INFOS() << "LLAudioEngine_OpenAL::initWind() start" << LL_ENDL;

    mNumEmptyWindALBuffers = MAX_NUM_WIND_BUFFERS;

    alGetError(); /* clear error */

    alGenSources(1,&mWindSource);

    if((error=alGetError()) != AL_NO_ERROR)
    {
        LL_WARNS() << "LLAudioEngine_OpenAL::initWind() Error creating wind sources: "<<error<<LL_ENDL;
    }

    mWindGen = new LLWindGen<WIND_SAMPLE_T>;

    mWindBufFreq = mWindGen->getInputSamplingRate();
    mWindBufSamples = llceil(mWindBufFreq * WIND_BUFFER_SIZE_SEC);
    mWindBufBytes = mWindBufSamples * 2 /*stereo*/ * sizeof(WIND_SAMPLE_T);

    mWindBuf = new WIND_SAMPLE_T [mWindBufSamples * 2 /*stereo*/];

    if(mWindBuf==NULL)
    {
        LL_ERRS() << "LLAudioEngine_OpenAL::initWind() Error creating wind memory buffer" << LL_ENDL;
        return false;
    }

    LL_INFOS() << "LLAudioEngine_OpenAL::initWind() done" << LL_ENDL;

    return true;
}

void LLAudioEngine_OpenAL::cleanupWind()
{
    LL_INFOS() << "LLAudioEngine_OpenAL::cleanupWind()" << LL_ENDL;

    if (mWindSource != AL_NONE)
    {
        // detach and delete all outstanding buffers on the wind source
        alSourceStop(mWindSource);
        ALint processed;
        alGetSourcei(mWindSource, AL_BUFFERS_PROCESSED, &processed);
        while (processed--)
        {
            ALuint buffer = AL_NONE;
            alSourceUnqueueBuffers(mWindSource, 1, &buffer);
            alDeleteBuffers(1, &buffer);
        }

        // delete the wind source itself
        alDeleteSources(1, &mWindSource);

        mWindSource = AL_NONE;
    }

    delete[] mWindBuf;
    mWindBuf = NULL;

    delete mWindGen;
    mWindGen = NULL;
}

void LLAudioEngine_OpenAL::updateWind(LLVector3 wind_vec, F32 camera_altitude)
{
    LLVector3 wind_pos;
    F64 pitch;
    F64 center_freq;
    ALenum error;

    if (!mEnableWind)
        return;

    if(!mWindBuf)
        return;

    if (mWindUpdateTimer.checkExpirationAndReset(LL_WIND_UPDATE_INTERVAL))
    {

        // wind comes in as Linden coordinate (+X = forward, +Y = left, +Z = up)
        // need to convert this to the conventional orientation DS3D and OpenAL use
        // where +X = right, +Y = up, +Z = backwards

        wind_vec.setVec(-wind_vec.mV[1], wind_vec.mV[2], -wind_vec.mV[0]);

        pitch = 1.0 + mapWindVecToPitch(wind_vec);
        center_freq = 80.0 * pow(pitch,2.5*(mapWindVecToGain(wind_vec)+1.0));

        mWindGen->mTargetFreq = (F32)center_freq;
        mWindGen->mTargetGain = (F32)mapWindVecToGain(wind_vec) * mMaxWindGain;
        mWindGen->mTargetPanGainR = (F32)mapWindVecToPan(wind_vec);

        alSourcei(mWindSource, AL_LOOPING, AL_FALSE);
        alSource3f(mWindSource, AL_POSITION, 0.0, 0.0, 0.0);
        alSource3f(mWindSource, AL_VELOCITY, 0.0, 0.0, 0.0);
        alSourcef(mWindSource, AL_ROLLOFF_FACTOR, 0.0);
        alSourcei(mWindSource, AL_SOURCE_RELATIVE, AL_TRUE);
    }

    // ok lets make a wind buffer now

    ALint processed, queued, unprocessed;
    alGetSourcei(mWindSource, AL_BUFFERS_PROCESSED, &processed);
    alGetSourcei(mWindSource, AL_BUFFERS_QUEUED, &queued);
    unprocessed = queued - processed;

    // ensure that there are always at least 3x as many filled buffers
    // queued as we managed to empty since last time.
    mNumEmptyWindALBuffers = llmin(mNumEmptyWindALBuffers + processed * 3 - unprocessed, MAX_NUM_WIND_BUFFERS-unprocessed);
    mNumEmptyWindALBuffers = llmax(mNumEmptyWindALBuffers, 0);

    //LL_INFOS() << "mNumEmptyWindALBuffers: " << mNumEmptyWindALBuffers    <<" (" << unprocessed << ":" << processed << ")" << LL_ENDL;

    while(processed--) // unqueue old buffers
    {
        ALuint buffer;
        ALenum error;
        alGetError(); /* clear error */
        alSourceUnqueueBuffers(mWindSource, 1, &buffer);
        error = alGetError();
        if(error != AL_NO_ERROR)
        {
            LL_WARNS() << "LLAudioEngine_OpenAL::updateWind() error swapping (unqueuing) buffers" << LL_ENDL;
        }
        else
        {
            alDeleteBuffers(1, &buffer);
        }
    }

    unprocessed += mNumEmptyWindALBuffers;
    while (mNumEmptyWindALBuffers > 0) // fill+queue new buffers
    {
        ALuint buffer;
        alGetError(); /* clear error */
        alGenBuffers(1,&buffer);
        if((error=alGetError()) != AL_NO_ERROR)
        {
            LL_WARNS() << "LLAudioEngine_OpenAL::updateWind() Error creating wind buffer: " << error << LL_ENDL;
            break;
        }

        alBufferData(buffer,
                 AL_FORMAT_STEREO_FLOAT32,
                 mWindGen->windGenerate(mWindBuf,
                            mWindBufSamples),
                 mWindBufBytes,
                 mWindBufFreq);
        error = alGetError();
        if(error != AL_NO_ERROR)
        {
            LL_WARNS() << "LLAudioEngine_OpenAL::updateWind() error swapping (bufferdata) buffers" << LL_ENDL;
        }

        alSourceQueueBuffers(mWindSource, 1, &buffer);
        error = alGetError();
        if(error != AL_NO_ERROR)
        {
            LL_WARNS() << "LLAudioEngine_OpenAL::updateWind() error swapping (queuing) buffers" << LL_ENDL;
        }

        --mNumEmptyWindALBuffers;
    }

    ALint playing;
    alGetSourcei(mWindSource, AL_SOURCE_STATE, &playing);
    if(playing != AL_PLAYING)
    {
        alSourcePlay(mWindSource);

        LL_DEBUGS() << "Wind had stopped - probably ran out of buffers - restarting: " << (unprocessed+mNumEmptyWindALBuffers) << " now queued." << LL_ENDL;
    }
}

