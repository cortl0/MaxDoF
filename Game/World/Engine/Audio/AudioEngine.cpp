// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioEngine.h"

#include <algorithm>
#include <chrono>
#include <cmath>

#include <faust/dsp/dsp.h>
#include <faust/gui/MapUI.h>
#include <faust/gui/meta.h>
#include <faust/gui/UI.h>

#include "Barrel.h"
#include "ShipEngine.h"
#include "Explosion.h"
#include "Launch.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    AudioEngine::AudioEngine()
        : AudioEngine("Data/SofaFiles/HRIR_L2702.sofa")
    {
    }

    AudioEngine::AudioEngine(const std::filesystem::path& sofaPath)
        : mAcousticWorld(sofaPath)
    {
        masterMixMem.resize(cAudioFrameSize * 2, 0.0f);
        masterMixPtrs[0] = masterMixMem.data();
        masterMixPtrs[1] = masterMixMem.data() + cAudioFrameSize;
        masterMixBuf = { 2, cAudioFrameSize, masterMixPtrs };

        ambisonicsMixMem.resize(cAudioFrameSize * cAmbisonicsChannels, 0.0f);
        for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
            ambisonicsMixPtrs[ch] = ambisonicsMixMem.data() + ch * cAudioFrameSize;
        ambisonicsMixBuf = { cAmbisonicsChannels, cAudioFrameSize, ambisonicsMixPtrs };

        ambisonicsStereoMem.resize(cAudioFrameSize * 2, 0.0f);
        ambisonicsStereoPtrs[0] = ambisonicsStereoMem.data();
        ambisonicsStereoPtrs[1] = ambisonicsStereoMem.data() + cAudioFrameSize;
        ambisonicsStereoBuf = { 2, cAudioFrameSize, ambisonicsStereoPtrs };

        IPLAudioSettings audioSettings{ cAudioSampleRate, cAudioFrameSize };
        IPLAmbisonicsBinauralEffectSettings ambiSettings{};
        ambiSettings.hrtf = mAcousticWorld.GetHRTF();
        ambiSettings.maxOrder = cAmbisonicsOrder;
        iplAmbisonicsBinauralEffectCreate(mAcousticWorld.GetContext(), &audioSettings, &ambiSettings, &mAmbisonicsBinaural);

        ambisonicsRotatedMem.resize(cAudioFrameSize * cAmbisonicsChannels, 0.0f);
        for (int ch = 0; ch < cAmbisonicsChannels; ++ch)
            ambisonicsRotatedPtrs[ch] = ambisonicsRotatedMem.data() + ch * cAudioFrameSize;

        ambisonicsRotatedBuf = { cAmbisonicsChannels, cAudioFrameSize, ambisonicsRotatedPtrs };
        IPLAmbisonicsRotationEffectSettings rotSettings{};
        rotSettings.maxOrder = cAmbisonicsOrder;
        iplAmbisonicsRotationEffectCreate(mAcousticWorld.GetContext(), &audioSettings, &rotSettings, &mAmbisonicsRotation);
    }

    AudioEngine::~AudioEngine()
    {
        Stop();
        if (mAmbisonicsRotation)
            iplAmbisonicsRotationEffectRelease(&mAmbisonicsRotation);
        if (mAmbisonicsBinaural)
            iplAmbisonicsBinauralEffectRelease(&mAmbisonicsBinaural);
    }

    void AudioEngine::AddWorldMesh(const AcousticWorld::Vertices& verts, const AcousticWorld::Triangles& tris)
    {
        IPLMatrix4x4 t = mAcousticWorld.MakeIPLTransform(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 1.0f);
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);
        int meshId = mAcousticWorld.AddDynamicMesh(verts, tris, AcousticMaterials::cIdealDiffuse, t);
        mWorldMeshIds.push_back(meshId);
        mSimulatorDirty = true;
    }

    void AudioEngine::InitPlayerEngine()
    {
        mPlayerEngineId = SpawnSound(Sounds::cEngine, {0.0f, 0.0f, 2.0f});
        auto it = mSources.find(mPlayerEngineId);
        if (it != mSources.end())
            it->second->SetEmitting(true);

        SetSourceParam(mPlayerEngineId, "gain", 0.1f);
        SetSourceParam(mPlayerEngineId, "thrust", 1.0f);
        SetSourceParam(mPlayerEngineId, "engage", 0.0f);
        mPlayerEngineActive = false;
    }

    void AudioEngine::PlayWorldEvent(Sounds sound, const AudioVec3& worldPos)
    {
        if (sound != Sounds::cLaunch)
        {
            const float dx = static_cast<float>(worldPos.x - mListenerWorldPos.x);
            const float dy = static_cast<float>(worldPos.y - mListenerWorldPos.y);
            const float dz = static_cast<float>(worldPos.z - mListenerWorldPos.z);
            if ((dx * dx + dy * dy + dz * dz) > VoicePool::cMaxAudibleDistSq)
                return;
        }

        mEventQueue.Push({sound, worldPos});
    }

    void AudioEngine::PrewarmPools()
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);
        mVoicePool.Prewarm([this](Sounds type, bool withReflections) -> SourceId
        {
            std::unique_ptr<dsp> dspInstance;
            switch (type)
            {
                case Sounds::cLaunch:    dspInstance = std::make_unique<Launch>(); break;
                case Sounds::cExplosion: dspInstance = std::make_unique<Explosion>(); break;
                case Sounds::cBarrel:    dspInstance = std::make_unique<Barrel>(); break;
                default: return cInvalidSourceId;
            }

            auto src = std::make_unique<SoundSource>();
            src->Init(mAcousticWorld.GetContext(), mAcousticWorld.GetHRTF(), mAcousticWorld.GetSimulator(), std::move(dspInstance), withReflections);
            src->SetActive(false);

            SourceId id = mSourceId++;
            mSources.emplace(id, std::move(src));
            return id;
        });
        mSimulatorDirty = true;
    }

    void AudioEngine::ProcessWorldFrame(float dt, const WorldFrameState& frame)
    {
        IPLCoordinateSpace3 listener{};
        listener.origin = {0.0f, 0.0f, 0.0f};
        listener.ahead = frame.listenerAhead;
        listener.up = frame.listenerUp;
        listener.right = {
            frame.listenerAhead.y * frame.listenerUp.z - frame.listenerAhead.z * frame.listenerUp.y,
            frame.listenerAhead.z * frame.listenerUp.x - frame.listenerAhead.x * frame.listenerUp.z,
            frame.listenerAhead.x * frame.listenerUp.y - frame.listenerAhead.y * frame.listenerUp.x
        };

        std::lock_guard<std::mutex> lock(mSimulatorMutex);

        mVoicePool.AdvanceTimers(dt, mSources, mSimulatorDirty);

        if (!mWorldMeshIds.empty())
        {
            IPLMatrix4x4 t = mAcousticWorld.MakeIPLTransform(
                static_cast<float>(-frame.listenerWorldPos.x),
                static_cast<float>(-frame.listenerWorldPos.y),
                static_cast<float>(-frame.listenerWorldPos.z),
                0.0f, 0.0f, 0.0f, 1.0f
            );
            for (int id : mWorldMeshIds)
                mAcousticWorld.UpdateDynamicMeshTransform(id, t);
        }

        mVoicePool.UpdateRelativePositions(frame.listenerWorldPos, listener, mSources);

        if (mPlayerEngineId != cInvalidSourceId)
        {
            auto it = mSources.find(mPlayerEngineId);
            if (it != mSources.end())
            {
                it->second->SetPosition(frame.engineOffsetPos);
                it->second->SetParam("thrust", frame.engineThrust);
                it->second->SetParam("engage", frame.engineActive ? 1.0f : 0.0f);
                mPlayerEngineActive = frame.engineActive;
            }
        }

        WorldEvent ev{};
        while (mEventQueue.Pop(ev))
        {
            mVoicePool.TriggerEvent(ev.sound, ev.worldPos, frame.listenerWorldPos, listener, mSources, mSimulatorDirty);
        }

        for (auto& src : mSources)
            src.second->SetSimulationInputs();

        mAcousticWorld.RunDirectSimulation(listener, mSimulatorDirty);
        mSimulatorDirty = false;

        if (!mAcousticWorld.mIPLStaticMeshes.empty() || !mAcousticWorld.mDynamicMeshes.empty())
            iplSimulatorRunReflections(mAcousticWorld.GetSimulator());

        for (auto& src : mSources)
            src.second->ReadSimulationOutputs(listener);
    }
    void AudioEngine::RenderAudio(float* interleavedOut)
    {
        std::fill(masterMixMem.begin(), masterMixMem.end(), 0.0f);
        std::fill(ambisonicsMixMem.begin(), ambisonicsMixMem.end(), 0.0f);

        for (auto& src : mSources)
            src.second->RenderAndMix(masterMixBuf, ambisonicsMixBuf);

        IPLAmbisonicsRotationEffectParams rotParams{};
        rotParams.orientation = mListenerBuffer.ReadCopy();
        rotParams.order = cAmbisonicsOrder;
        iplAmbisonicsRotationEffectApply(mAmbisonicsRotation, &rotParams, &ambisonicsMixBuf, &ambisonicsRotatedBuf);

        IPLAmbisonicsBinauralEffectParams ambiParams{};
        ambiParams.hrtf = mAcousticWorld.GetHRTF();
        ambiParams.order = cAmbisonicsOrder;
        iplAmbisonicsBinauralEffectApply(mAmbisonicsBinaural, &ambiParams, &ambisonicsRotatedBuf, &ambisonicsStereoBuf);

        constexpr float reflectionGain = 0.65f;
        for (int i = 0; i < cAudioFrameSize; ++i)
        {
            masterMixBuf.data[0][i] += ambisonicsStereoPtrs[0][i] * reflectionGain;
            masterMixBuf.data[1][i] += ambisonicsStereoPtrs[1][i] * reflectionGain;
        }

        for (float& sample : masterMixMem)
            sample = std::tanh(sample);

        iplAudioBufferInterleave(mAcousticWorld.GetContext(), &masterMixBuf, interleavedOut);
    }

    void AudioEngine::ResetWorldState()
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);
        mEventQueue.Clear();
        mLatestFrameForMain = WorldFrameState{};
        mWorldFrameBuffer.Write(mLatestFrameForMain);

        mVoicePool.ResetAll(mSources, mSimulatorDirty);

        if (mPlayerEngineId != cInvalidSourceId)
        {
            SetSourceParam(mPlayerEngineId, "engage", 0.0f);
            mPlayerEngineActive = false;
        }
        mAcousticWorld.ReleaseAllMeshes();
        mWorldMeshIds.clear();
        mSimulatorDirty = true;
    }

    void AudioEngine::SetPlayerEngineState(IPLVector3 offsetPos, float thrustPower, bool active)
    {
        if (mPlayerEngineId == cInvalidSourceId)
            return;

        mLatestFrameForMain.engineOffsetPos = active ? offsetPos : IPLVector3{0.0f, 0.0f, 0.0f};
        mLatestFrameForMain.engineThrust = thrustPower;
        mLatestFrameForMain.engineActive = active;
        mWorldFrameBuffer.Write(mLatestFrameForMain);
    }

    void AudioEngine::SdlCallback(void* userdata, Uint8* stream, int len)
    {
        auto* engine = static_cast<AudioEngine*>(userdata);
        size_t floatsNeeded = static_cast<size_t>(len) / sizeof(float);
        float* out = reinterpret_cast<float*>(stream);

        constexpr size_t blockFloats = cAudioFrameSize * 2;

        if (floatsNeeded == blockFloats && engine->mFifoBuffer.count == 0)
        {
            engine->RenderAudio(out);
            return;
        }

        while (engine->mFifoBuffer.count < floatsNeeded)
        {
            if (engine->mFifoBuffer.count + blockFloats > cFifoCapacity)
                break;

            float tempBlock[blockFloats];
            engine->RenderAudio(tempBlock);

            for (size_t i = 0; i < blockFloats; ++i)
            {
                engine->mFifoBuffer.buffer[engine->mFifoBuffer.write] = tempBlock[i];
                engine->mFifoBuffer.write = (engine->mFifoBuffer.write + 1) % cFifoCapacity;
            }
            engine->mFifoBuffer.count += blockFloats;
        }

        size_t toCopy = std::min(floatsNeeded, engine->mFifoBuffer.count);
        for (size_t i = 0; i < toCopy; ++i)
        {
            out[i] = engine->mFifoBuffer.buffer[engine->mFifoBuffer.read];
            engine->mFifoBuffer.read = (engine->mFifoBuffer.read + 1) % cFifoCapacity;
        }
        engine->mFifoBuffer.count -= toCopy;

        if (toCopy < floatsNeeded)
            std::fill(out + toCopy, out + floatsNeeded, 0.0f);
    }

    void AudioEngine::SetSourceActiveUnlocked(SourceId id, bool active)
    {
        auto it = mSources.find(id);
        if (it != mSources.end() && it->second->IsActive() != active)
        {
            it->second->SetActive(active);
            mSimulatorDirty = true;
        }
    }

    void AudioEngine::SetSourceActive(SourceId id, bool active)
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);
        SetSourceActiveUnlocked(id, active);
    }

    void AudioEngine::SetSourceParam(SourceId id, const std::string& name, float value)
    {
        auto it = mSources.find(id);
        if (it != mSources.end())
            it->second->SetParam(name, value);
    }

    SourceId AudioEngine::SpawnSource(std::unique_ptr<dsp> faustDsp, IPLVector3 pos, bool autoStart)
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);

        auto src = std::make_unique<SoundSource>();
        src->Init(mAcousticWorld.GetContext(), mAcousticWorld.GetHRTF(), mAcousticWorld.GetSimulator(), std::move(faustDsp));
        src->SetPosition(pos);
        src->SetActive(autoStart);
        SourceId id = mSourceId++;

        if (mSDL_AudioDeviceID != 0)
            SDL_LockAudioDevice(mSDL_AudioDeviceID);

        mSources.emplace(id, std::move(src));

        if (mSDL_AudioDeviceID != 0)
            SDL_UnlockAudioDevice(mSDL_AudioDeviceID);

        mSimulatorDirty = true;

        return id;
    }

    SourceId AudioEngine::SpawnSound(Sounds sound, IPLVector3 pos, bool autoStart)
    {
        switch (sound)
        {
            case Sounds::cBarrel:
                return SpawnSource(std::make_unique<Barrel>(), pos, autoStart);
            case Sounds::cEngine:
                return SpawnSource(std::make_unique<ShipEngine>(), pos, autoStart);
            case Sounds::cExplosion:
                return SpawnSource(std::make_unique<Explosion>(), pos, autoStart);
            case Sounds::cLaunch:
                return SpawnSource(std::make_unique<Launch>(), pos, autoStart);
            default:
                return cInvalidSourceId;
        }
    }

    bool AudioEngine::Start()
    {
        SDL_SetHint(SDL_HINT_NO_SIGNAL_HANDLERS, "1");

        if ((SDL_WasInit(SDL_INIT_AUDIO) == 0) && (SDL_InitSubSystem(SDL_INIT_AUDIO) < 0))
            return false;

        SDL_AudioSpec want{}, have{};
        want.freq = cAudioSampleRate;
        want.format = AUDIO_F32SYS;
        want.channels = 2;
        want.samples = cAudioFrameSize;
        want.callback = &AudioEngine::SdlCallback;
        want.userdata = this;

        mSDL_AudioDeviceID = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (mSDL_AudioDeviceID == 0)
            return false;

        SDL_PauseAudioDevice(mSDL_AudioDeviceID, 0);

#ifdef MAXDOF_AUDIO_ASYNC_SIMULATION
        mSimThreadRunning = true;
        mSimThread = std::thread(&AudioEngine::SimulationWorker, this);
#endif

        return true;
    }

    void AudioEngine::Stop()
    {
#ifdef MAXDOF_AUDIO_ASYNC_SIMULATION
        if (mSimThread.joinable())
        {
            mSimThreadRunning = false;
            mSimCv.notify_all();
            mSimThread.join();
        }
#endif

        if (mSDL_AudioDeviceID != 0)
        {
            SDL_CloseAudioDevice(mSDL_AudioDeviceID);
            mSDL_AudioDeviceID = 0;
        }
    }

#ifdef MAXDOF_AUDIO_ASYNC_SIMULATION
    void AudioEngine::SimulationWorker()
    {
        auto lastTime = std::chrono::steady_clock::now();
        while (mSimThreadRunning.load(std::memory_order_acquire))
        {
            {
                std::unique_lock<std::mutex> lock(mSimulatorMutex);
                mSimCv.wait_for(lock, std::chrono::milliseconds(16), [this]() {
                    return !mSimThreadRunning.load(std::memory_order_acquire);
                });
                if (!mSimThreadRunning.load(std::memory_order_acquire))
                    break;
            }

            const auto now = std::chrono::steady_clock::now();
            const float dt = std::chrono::duration<float>(now - lastTime).count();
            lastTime = now;

            const WorldFrameState frame = mWorldFrameBuffer.ReadCopy();
            ProcessWorldFrame(dt, frame);
        }
    }
#endif

    void AudioEngine::UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, IPLVector3 ahead, IPLVector3 up)
    {
        mListenerWorldPos = listenerWorldPos;

        mLatestFrameForMain.listenerWorldPos = listenerWorldPos;
        mLatestFrameForMain.listenerAhead = ahead;
        mLatestFrameForMain.listenerUp = up;
        mWorldFrameBuffer.Write(mLatestFrameForMain);

        IPLCoordinateSpace3 listener{};
        listener.origin = {0.0f, 0.0f, 0.0f};
        listener.ahead = ahead;
        listener.up = up;
        listener.right = {
            ahead.y * up.z - ahead.z * up.y,
            ahead.z * up.x - ahead.x * up.z,
            ahead.x * up.y - ahead.y * up.x
        };
        mListenerBuffer.Write(listener);

#ifndef MAXDOF_AUDIO_ASYNC_SIMULATION
        ProcessWorldFrame(dt, mLatestFrameForMain);
#else
        (void)dt;
#endif
    }
}
