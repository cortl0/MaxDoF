// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioEngine.h"

#include <algorithm>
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

    void AudioEngine::ClearAllSources()
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);

        if (mSDL_AudioDeviceID != 0)
            SDL_LockAudioDevice(mSDL_AudioDeviceID);

        mSources.clear();

        if (mSDL_AudioDeviceID != 0)
            SDL_UnlockAudioDevice(mSDL_AudioDeviceID);
        
        mSimulatorDirty = true;
    }

    void AudioEngine::DestroySource(SourceId id)
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);

        if (id == cInvalidSourceId)
            return;

        auto it = mSources.find(id);
        if (it == mSources.end())
            return;

        if (mSDL_AudioDeviceID != 0)
            SDL_LockAudioDevice(mSDL_AudioDeviceID);

        mSources.erase(it);

        if (mSDL_AudioDeviceID != 0)
            SDL_UnlockAudioDevice(mSDL_AudioDeviceID);

        mSimulatorDirty = true;
    }

    SourceId AudioEngine::PlayOneShot(Sounds sound, IPLVector3 pos, float duration)
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);

        // 1. Отсечение по дистанции (слушатель в локальных координатах всегда в {0,0,0})
        float distSq = pos.x * pos.x + pos.y * pos.y + pos.z * pos.z;
        if (distSq > cMaxAudibleDistSq)
            return cInvalidSourceId;

        PoolSlot* chosen = nullptr;
        float minTimeLeft = std::numeric_limits<float>::max();

        // 2. Ищем свободный слот этого типа, либо слот с минимальным остатком времени (самый старый)
        for (auto& slot : mOneShotPool)
        {
            if (slot.type != sound)
                continue;

            if (slot.timeLeft <= 0.0f)
            {
                chosen = &slot;
                break;
            }
            if (slot.timeLeft < minTimeLeft)
            {
                minTimeLeft = slot.timeLeft;
                chosen = &slot;
            }
        }

        if (!chosen)
            return cInvalidSourceId;

        auto it = mSources.find(chosen->id);
        if (it == mSources.end())
            return cInvalidSourceId;

        // Блокируем аудиопоток только на микросекунды сброса DSP (без аллокаций и без iplSimulatorCommit!)
        if (mSDL_AudioDeviceID != 0)
            SDL_LockAudioDevice(mSDL_AudioDeviceID);

        it->second->SetActive(false);
        it->second->ResetForReuse();
        it->second->SetPosition(pos);
        it->second->SetActive(true);
        chosen->timeLeft = duration;

        if (mSDL_AudioDeviceID != 0)
        {
            mSimulatorDirty = true;
            SDL_UnlockAudioDevice(mSDL_AudioDeviceID);
        }

        return chosen->id;
    }

    void AudioEngine::PrewarmPools()
    {
        auto allocBatch = [this](Sounds type, int count, bool withReflections)
        {
            for (int i = 0; i < count; ++i)
            {
                std::unique_ptr<dsp> dspInstance;
                switch (type)
                {
                    case Sounds::cLaunch:    dspInstance = std::make_unique<Launch>(); break;
                    case Sounds::cExplosion: dspInstance = std::make_unique<Explosion>(); break;
                    case Sounds::cBarrel:    dspInstance = std::make_unique<Barrel>(); break;
                    default: return;
                }
                auto src = std::make_unique<SoundSource>();
                src->Init(mAcousticWorld.GetContext(), mAcousticWorld.GetHRTF(), mAcousticWorld.GetSimulator(), std::move(dspInstance), withReflections);
                src->SetActive(false);

                SourceId id = mSourceId++;
                mSources.emplace(id, std::move(src));
                mOneShotPool.push_back({ id, type, 0.0f });
            }
        };

        allocBatch(Sounds::cLaunch,    32, false); // 32 выстрела БЕЗ трассировки отражений
        allocBatch(Sounds::cExplosion, 16, true);  // 16 взрывов С отражениями
        allocBatch(Sounds::cBarrel,    12, true);  // 12 столкновений С отражениями
        mSimulatorDirty = true; // Один коммит при старте игры!
    }

    void AudioEngine::RenderAudio(float* interleavedOut)
    {
#if(false)
        auto t0 = std::chrono::steady_clock::now();
#endif

        std::fill(masterMixMem.begin(), masterMixMem.end(), 0.0f);
        std::fill(ambisonicsMixMem.begin(), ambisonicsMixMem.end(), 0.0f);

        for (auto& src : mSources)
            src.second->RenderAndMix(masterMixBuf, ambisonicsMixBuf);

        // 1. Поворачиваем мировое Ambisonics-поле в локальную систему координат корабля/слушателя
        IPLAmbisonicsRotationEffectParams rotParams{};
        rotParams.orientation = mListenerBuffer.Read();
        rotParams.order = cAmbisonicsOrder;
        iplAmbisonicsRotationEffectApply(mAmbisonicsRotation, &rotParams, &ambisonicsMixBuf, &ambisonicsRotatedBuf);

        // 2. Декодируем уже повёрнутый Ambisonics-микс (ambisonicsRotatedBuf!) в бинауральное стерео
        IPLAmbisonicsBinauralEffectParams ambiParams{};
        ambiParams.hrtf = mAcousticWorld.GetHRTF();
        ambiParams.order = cAmbisonicsOrder;
        iplAmbisonicsBinauralEffectApply(mAmbisonicsBinaural, &ambiParams, &ambisonicsRotatedBuf, &ambisonicsStereoBuf);

        constexpr float reflectionGain = 1.0f;
        for (int i = 0; i < cAudioFrameSize; ++i)
        {
            masterMixBuf.data[0][i] += ambisonicsStereoPtrs[0][i] * reflectionGain;
            masterMixBuf.data[1][i] += ambisonicsStereoPtrs[1][i] * reflectionGain;
        }

        for (float& sample : masterMixMem)
            sample = std::tanh(sample);

        iplAudioBufferInterleave(mAcousticWorld.GetContext(), &masterMixBuf, interleavedOut);

#if(false)
        auto ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
        if (ms > 5.0)
            std::cout << "[SLOW RenderAudio] " << ms << " ms, sources=" << mSources.size() << "\n";
#endif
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

    void AudioEngine::SetSourcePosition(SourceId id, IPLVector3 pos)
    {
        std::lock_guard<std::mutex> simLock(mSimulatorMutex);
        auto it = mSources.find(id);
        if (it != mSources.end())
            it->second->SetPosition(pos);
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
        {
            return false;
        }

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
        mSimThreadRunning = false;
        if (mSimThread.joinable())
            mSimThread.join();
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
        while (mSimThreadRunning.load(std::memory_order_acquire))
        {
            IPLCoordinateSpace3 listenerCopy{};
            {
                std::lock_guard<std::mutex> lock(mSimulatorMutex);
                listenerCopy = mLatestListener;
            }

            StepSimulation(listenerCopy);

            // Обновляем акустику ~33 раза в секунду (30 мс) — плавно для слуха и не грузит CPU
            std::this_thread::sleep_for(std::chrono::milliseconds(30));
        }
    }
#endif

    void AudioEngine::StepSimulation(const IPLCoordinateSpace3& listener)
    {
        std::lock_guard<std::mutex> lock(mSimulatorMutex);

        for (auto& src : mSources)
            src.second->SetSimulationInputs();

        mAcousticWorld.RunDirectSimulation(listener, mSimulatorDirty);
        mSimulatorDirty = false;

        if (!mAcousticWorld.mIPLStaticMeshes.empty() || !mAcousticWorld.mDynamicMeshes.empty())
            iplSimulatorRunReflections(mAcousticWorld.GetSimulator());

        for (auto& src : mSources)
            src.second->ReadSimulationOutputs(listener);
    }

    void AudioEngine::Update(float timeSinceLast, IPLVector3 listenerPos, IPLVector3 listenerAhead, IPLVector3 listenerUp)
    {
        IPLCoordinateSpace3 listener{};
        listener.origin = listenerPos;
        listener.ahead = listenerAhead;
        listener.up = listenerUp;
        listener.right = {
            listenerAhead.y * listenerUp.z - listenerAhead.z * listenerUp.y,
            listenerAhead.z * listenerUp.x - listenerAhead.x * listenerUp.z,
            listenerAhead.x * listenerUp.y - listenerAhead.y * listenerUp.x
        };

        mListenerBuffer.Write(listener);

        {
            std::lock_guard<std::mutex> lock(mSimulatorMutex);
            mLatestListener = listener;

            for (auto& slot : mOneShotPool)
            {
                if (slot.timeLeft > 0.0f)
                {
                    slot.timeLeft -= timeSinceLast;
                    if (slot.timeLeft <= 0.0f)
                    {
                        slot.timeLeft = 0.0f;
                        SetSourceActiveUnlocked(slot.id, false);
                    }
                }
            }
        }

#ifndef MAXDOF_AUDIO_ASYNC_SIMULATION
        StepSimulation(listener);
#endif
    }
}
