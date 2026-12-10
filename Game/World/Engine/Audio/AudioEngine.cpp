// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include <faust/dsp/dsp.h>
#include <faust/gui/UI.h>
#include <faust/gui/meta.h>

#include "Barrel.h"
#include "Explosion.h"
#include "Launch.h"
#include "ShipEngine.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    namespace
    {
        // Перевод мирового вектора (target - listener) в локальные координаты головы слушателя (X: right, Y: up, -Z: forward)
        inline AudioVec3 WorldToListenerLocal(const AudioVec3& worldDelta, const AudioQuat& q) noexcept
        {
            const double qx = -static_cast<double>(q.x);
            const double qy = -static_cast<double>(q.y);
            const double qz = -static_cast<double>(q.z);
            const double qw =  static_cast<double>(q.w);

            const double tx = 2.0 * (qy * worldDelta.z - qz * worldDelta.y);
            const double ty = 2.0 * (qz * worldDelta.x - qx * worldDelta.z);
            const double tz = 2.0 * (qx * worldDelta.y - qy * worldDelta.x);

            return AudioVec3{
                worldDelta.x + qw * tx + (qy * tz - qz * ty),
                worldDelta.y + qw * ty + (qz * tx - qx * tz),
                worldDelta.z + qw * tz + (qx * ty - qy * tx)
            };
        }

        // Чтение с линейной интерполяцией из кольцевого буфера голоса
        inline float ReadRingInterpolated(const float* ring, size_t writePos, double delaySamples) noexcept
        {
            const double clampedDelay = std::clamp(delaySamples, 0.0, static_cast<double>(cRingBufferSize - 3));
            const size_t idx0 = static_cast<size_t>(clampedDelay);
            const float frac = static_cast<float>(clampedDelay - static_cast<double>(idx0));

            const size_t pos0 = (writePos - idx0) & cRingBufferMask;
            const size_t pos1 = (pos0 - 1) & cRingBufferMask;
            return ring[pos0] + (ring[pos1] - ring[pos0]) * frac;
        }

        // Рендер одного физического 3D-пути (прямого или конкретного отскока от стены) в стереобуфер
        void Render3DPath(
            const float* ringBuffer,
            size_t writeBasePos,
            double totalPathMeters,
            const AudioVec3& localDir,
            double distToListener,
            float minDistance,
            float pathEnergy,
            BinauralPathState& state,
            float* outL,
            float* outR) noexcept
        {
            const double safeTotalDist = std::max(static_cast<double>(minDistance), totalPathMeters);
            const float distAtten = static_cast<float>(static_cast<double>(minDistance) / safeTotalDist);
            const float baseGain = distAtten * pathEnergy;

            if (baseGain < 1e-5f && state.prevGainL < 1e-5f && state.prevGainR < 1e-5f)
                return;

            double nx = 0.0, nz = -1.0;
            if (distToListener > 1e-6)
            {
                const double invD = 1.0 / distToListener;
                nx = localDir.x * invD;
                nz = localDir.z * invD;
            }
            // 1. Физическая задержка распространения звука со скоростью 343 м/с
            const double baseDelaySamples = (totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate);

            // 2. Межушная задержка времени (ITD) по сферической модели головы Вударта-Куна
            const double sinAzimuth = std::clamp(nx, -1.0, 1.0);
            const double azimuth = std::asin(sinAzimuth);
            const double itdSamples = (AcousticConfig::cHeadRadiusMeters / AcousticConfig::cSpeedOfSound) * (sinAzimuth + azimuth) * static_cast<double>(cAudioSampleRate);

            const double targetDelayL = baseDelaySamples + std::max(0.0,  itdSamples);
            const double targetDelayR = baseDelaySamples + std::max(0.0, -itdSamples);

            // 3. Межушная разница уровней (ILD — акустическая тень головы)
            const float pan = static_cast<float>(sinAzimuth);
            const float gainL = baseGain * std::sqrt(0.5f * (1.0f - pan * 0.85f));
            const float gainR = baseGain * std::sqrt(0.5f * (1.0f + pan * 0.85f));

            // 4. Фильтрация перед/зад (nz > 0 — сзади) и поглощение ВЧ воздухом на дистанции
            const float rearFactor = std::clamp(static_cast<float>(nz), 0.0f, 1.0f);
            const float distHfDrop = std::clamp(static_cast<float>(totalPathMeters / 400.0), 0.0f, 0.7f);
            const float alphaRear = std::clamp(0.85f - rearFactor * 0.45f - distHfDrop * 0.35f, 0.15f, 0.95f);

            const float shadowL = std::clamp(0.95f - std::max(0.0f,  pan) * 0.55f, 0.30f, 0.98f);
            const float shadowR = std::clamp(0.95f - std::max(0.0f, -pan) * 0.55f, 0.30f, 0.98f);

            const double startDelay = (state.prevDelaySamples < 0.0) ? baseDelaySamples : state.prevDelaySamples;
            const double delayStep = (baseDelaySamples - startDelay) / static_cast<double>(cAudioFrameSize);

            const float invBlock = 1.0f / static_cast<float>(cAudioFrameSize);
            const float stepGainL = (gainL - state.prevGainL) * invBlock;
            const float stepGainR = (gainR - state.prevGainR) * invBlock;

            float curGainL = state.prevGainL;
            float curGainR = state.prevGainR;
            double curBaseDelay = startDelay;

            const double deltaL = targetDelayL - baseDelaySamples;
            const double deltaR = targetDelayR - baseDelaySamples;

            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;

                const float rawL = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaL);
                const float rawR = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaR);

                state.rearStateL += alphaRear * (rawL - state.rearStateL);
                state.rearStateR += alphaRear * (rawR - state.rearStateR);

                state.lpStateL += shadowL * (state.rearStateL - state.lpStateL);
                state.lpStateR += shadowR * (state.rearStateR - state.lpStateR);

                outL[s] += state.lpStateL * curGainL;
                outR[s] += state.lpStateR * curGainR;

                curGainL += stepGainL;
                curGainR += stepGainR;
                curBaseDelay += delayStep;
            }

            state.prevDelaySamples = baseDelaySamples;
            state.prevGainL = gainL;
            state.prevGainR = gainR;
        }
    }

    AudioEngine::AudioEngine()
    {
        mMonoMem.resize(cAudioFrameSize, 0.0f);
        mMasterL.resize(cAudioFrameSize, 0.0f);
        mMasterR.resize(cAudioFrameSize, 0.0f);

        mVoices.reserve(64);
        CreateVoice(Sounds::cEngine);
        for (int i = 0; i < 24; ++i) CreateVoice(Sounds::cExplosion);
        for (int i = 0; i < 16; ++i) CreateVoice(Sounds::cLaunch);
        for (int i = 0; i < 8;  ++i) CreateVoice(Sounds::cBarrel);
    }

    AudioEngine::~AudioEngine()
    {
        Stop();
        mVoices.clear();
    }
    void AudioEngine::CreateVoice(Sounds type)
    {
        std::unique_ptr<dsp> dspInstance;
        switch (type)
        {
            case Sounds::cEngine:    dspInstance = std::make_unique<ShipEngine>(); break;
            case Sounds::cExplosion: dspInstance = std::make_unique<Explosion>(); break;
            case Sounds::cLaunch:    dspInstance = std::make_unique<Launch>(); break;
            case Sounds::cBarrel:    dspInstance = std::make_unique<Barrel>(); break;
            default: return;
        }

        Voice v;
        v.type = type;
        v.faust.Init(std::move(dspInstance), cAudioSampleRate);
        v.ringBuffer.resize(cRingBufferSize, 0.0f);
        mVoices.push_back(std::move(v));
    }

    void AudioEngine::ResetWorldState()
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            mVoices[i].timeLeft = 0.0f;
            mVoices[i].numBounces = 0;
        }

        if (!mVoices.empty())
        {
            mVoices[0].faust.SetParam("engage", 0.0f);
            mVoices[0].numBounces = 0;
            mEngineActive = false;
        }
    }

    void AudioEngine::InitPlayerEngine()
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        if (mVoices.empty())
            return;
        mVoices[0].faust.SetParam("gain", AcousticConfig::cEngineGain);
        mVoices[0].faust.SetParam("thrust", 1.0f);
        mVoices[0].faust.SetParam("engage", 0.0f);
        mVoices[0].timeLeft = 1.0f;
        mVoices[0].shipAttached = true;
        mVoices[0].directVisible = true;
        mVoices[0].minDistance = AcousticConfig::cEngineMinDist;
    }

    void AudioEngine::SetPlayerEngineState(
        const AudioVec3& localThrustDir,
        float thrustPower,
        bool active,
        const std::vector<AcousticBounce>& bounces)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mEngineOffset = active ? localThrustDir : AudioVec3{0.0, 0.0, 0.0};
        mEngineThrust = thrustPower;
        mEngineActive = active;

        if (!mVoices.empty())
        {
            mVoices[0].faust.SetParam("thrust", thrustPower);
            mVoices[0].faust.SetParam("engage", active ? 1.0f : 0.0f);

            const size_t count = std::min(bounces.size(), cMaxAcousticBounces);
            mVoices[0].numBounces = count;
            for (size_t b = 0; b < count; ++b)
                mVoices[0].bounces[b] = bounces[b];
        }
    }

    void AudioEngine::UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, const AudioQuat& listenerRot)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mListenerWorldPos = listenerWorldPos;
        mListenerRot = listenerRot;

        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (mVoices[i].timeLeft > 0.0f)
            {
                mVoices[i].timeLeft -= dt;
                if (mVoices[i].timeLeft < 0.0f)
                    mVoices[i].timeLeft = 0.0f;
            }
        }
    }
    void AudioEngine::PlayWorldEvent(
        Sounds sound,
        const AudioVec3& worldPos,
        bool directVisible,
        const std::vector<AcousticBounce>& bounces)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);

        const bool isLaunch = (sound == Sounds::cLaunch);
        const double dx = worldPos.x - mListenerWorldPos.x;
        const double dy = worldPos.y - mListenerWorldPos.y;
        const double dz = worldPos.z - mListenerWorldPos.z;
        const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);

        if (!isLaunch && dist > 1000.0)
            return;

        Voice* chosen = nullptr;
        float minTime = 1e9f;
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (mVoices[i].type != sound)
                continue;
            if (mVoices[i].timeLeft <= 0.0f)
            {
                chosen = &mVoices[i];
                break;
            }
            if (mVoices[i].timeLeft < minTime)
            {
                minTime = mVoices[i].timeLeft;
                chosen = &mVoices[i];
            }
        }
        if (!chosen)
            return;

        ++chosen->generation;
        chosen->worldPos = worldPos;
        chosen->shipAttached = isLaunch;
        chosen->directVisible = isLaunch ? true : directVisible;

        const size_t count = std::min(bounces.size(), cMaxAcousticBounces);
        chosen->numBounces = count;
        for (size_t b = 0; b < count; ++b)
            chosen->bounces[b] = bounces[b];

        double maxPath = dist;
        for (size_t b = 0; b < count; ++b)
        {
            const double bx = bounces[b].hitWorldPos.x - mListenerWorldPos.x;
            const double by = bounces[b].hitWorldPos.y - mListenerWorldPos.y;
            const double bz = bounces[b].hitWorldPos.z - mListenerWorldPos.z;
            const double totalB = bounces[b].pathBeforeHit + std::sqrt(bx * bx + by * by + bz * bz);
            maxPath = std::max(maxPath, totalB);
        }

        const float travelExtraTime = static_cast<float>(std::min(cMaxDelaySeconds, maxPath / AcousticConfig::cSpeedOfSound));

        if (sound == Sounds::cExplosion)
        {
            chosen->timeLeft = 2.5f + travelExtraTime;
            chosen->minDistance = AcousticConfig::cExplosionMinDist;
            chosen->faust.SetParam("gain", AcousticConfig::cExplosionGain);
            chosen->faust.SetParam("gate", 1.0f);
        }
        else if (sound == Sounds::cBarrel)
        {
            chosen->timeLeft = 1.2f + travelExtraTime;
            chosen->minDistance = AcousticConfig::cBarrelMinDist;
            chosen->faust.SetParam("gain", AcousticConfig::cBarrelGain);
            chosen->faust.SetParam("gate", 1.0f);
        }
        else if (sound == Sounds::cLaunch)
        {
            chosen->timeLeft = 0.25f + travelExtraTime;
            chosen->minDistance = AcousticConfig::cLaunchMinDist;
            chosen->faust.SetParam("pitch", 3860.0f);
            chosen->faust.SetParam("gain", AcousticConfig::cLaunchGain);
            chosen->faust.SetParam("gate", 1.0f);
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

        mDeviceId = SDL_OpenAudioDevice(nullptr, 0, &want, &have, 0);
        if (mDeviceId == 0)
            return false;

        mRunning = true;
        SDL_PauseAudioDevice(mDeviceId, 0);
        return true;
    }

    void AudioEngine::Stop()
    {
        mRunning = false;
        if (mDeviceId != 0)
        {
            SDL_CloseAudioDevice(mDeviceId);
            mDeviceId = 0;
        }
    }
    void AudioEngine::RenderAudio(float* interleavedOut)
    {
        std::fill(mMasterL.begin(), mMasterL.end(), 0.0f);
        std::fill(mMasterR.begin(), mMasterR.end(), 0.0f);

        struct VoiceSnapshot
        {
            bool active = false;
            uint32_t generation = 0;
            std::array<DspParamEntry, cMaxSourceParams> params{};
            int numParams = 0;
            AudioVec3 worldPos{};
            bool shipAttached = false;
            bool directVisible = true;
            float minDistance = 1.0f;
            std::array<AcousticBounce, cMaxAcousticBounces> bounces{};
            size_t numBounces = 0;
        };

        std::array<VoiceSnapshot, 64> snapshots{};
        const size_t voiceCount = std::min(mVoices.size(), snapshots.size());

        AudioVec3 listenerPos{};
        AudioQuat listenerRot{};
        AudioVec3 engineOffset{};

        {
            std::lock_guard<std::mutex> lock(mStateMutex);
            listenerPos = mListenerWorldPos;
            listenerRot = mListenerRot;
            engineOffset = mEngineOffset;

            for (size_t i = 0; i < voiceCount; ++i)
            {
                const Voice& v = mVoices[i];
                if (v.timeLeft <= 0.0f)
                    continue;

                snapshots[i].active = true;
                snapshots[i].generation = v.generation;
                v.faust.FillRenderParams(snapshots[i].params, snapshots[i].numParams);
                snapshots[i].worldPos = v.worldPos;
                snapshots[i].shipAttached = v.shipAttached;
                snapshots[i].directVisible = v.directVisible;
                snapshots[i].minDistance = v.minDistance;
                snapshots[i].numBounces = v.numBounces;
                for (size_t b = 0; b < v.numBounces; ++b)
                    snapshots[i].bounces[b] = v.bounces[b];
            }
        }

        for (size_t i = 0; i < voiceCount; ++i)
        {
            if (!snapshots[i].active)
                continue;

            Voice& v = mVoices[i];

            if (snapshots[i].generation != v.lastAudioGen)
            {
                std::fill(v.ringBuffer.begin(), v.ringBuffer.end(), 0.0f);
                v.writePos = 0;
                v.directFilter.Reset();
                for (auto& bf : v.bounceFilters)
                    bf.Reset();
                v.lastAudioGen = snapshots[i].generation;
            }

            v.faust.RenderBlock(
                snapshots[i].params,
                snapshots[i].numParams,
                snapshots[i].generation,
                cAudioFrameSize,
                mMonoMem.data()
            );

            const size_t writeBasePos = v.writePos;
            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                v.ringBuffer[(writeBasePos + static_cast<size_t>(s)) & cRingBufferMask] = mMonoMem[s];
            }
            v.writePos = (writeBasePos + static_cast<size_t>(cAudioFrameSize)) & cRingBufferMask;

            if (snapshots[i].directVisible)
            {
                AudioVec3 localDir{};
                double directDist = 0.0;

                if (i == 0)
                {
                    localDir = engineOffset;
                    directDist = std::sqrt(localDir.x * localDir.x + localDir.y * localDir.y + localDir.z * localDir.z);
                    if (directDist < 0.25)
                    {
                        localDir = {0.0, 0.0, 0.45};
                        directDist = 0.45;
                    }
                }
                else if (snapshots[i].shipAttached)
                {
                    localDir = {0.0, -0.05, -0.7};
                    directDist = std::sqrt(localDir.x * localDir.x + localDir.y * localDir.y + localDir.z * localDir.z);
                }
                else
                {
                    const AudioVec3 worldDelta{
                        snapshots[i].worldPos.x - listenerPos.x,
                        snapshots[i].worldPos.y - listenerPos.y,
                        snapshots[i].worldPos.z - listenerPos.z
                    };
                    localDir = WorldToListenerLocal(worldDelta, listenerRot);
                    directDist = std::sqrt(worldDelta.x * worldDelta.x + worldDelta.y * worldDelta.y + worldDelta.z * worldDelta.z);
                }

                Render3DPath(
                    v.ringBuffer.data(),
                    writeBasePos,
                    directDist,
                    localDir,
                    directDist,
                    snapshots[i].minDistance,
                    1.0f,
                    v.directFilter,
                    mMasterL.data(),
                    mMasterR.data()
                );
            }

            if (snapshots[i].numBounces > 0)
            {
                const float rayWeight = AcousticConfig::cReflectionBoost /
                    std::pow(static_cast<float>(snapshots[i].numBounces), AcousticConfig::cBounceNormPower);

                for (size_t b = 0; b < snapshots[i].numBounces; ++b)
                {
                    const auto& bounce = snapshots[i].bounces[b];
                    const AudioVec3 hitDelta{
                        bounce.hitWorldPos.x - listenerPos.x,
                        bounce.hitWorldPos.y - listenerPos.y,
                        bounce.hitWorldPos.z - listenerPos.z
                    };
                    const double distHitToListener = std::sqrt(
                        hitDelta.x * hitDelta.x + hitDelta.y * hitDelta.y + hitDelta.z * hitDelta.z
                    );
                    const double totalPathMeters = bounce.pathBeforeHit + distHitToListener;
                    const AudioVec3 localHitDir = WorldToListenerLocal(hitDelta, listenerRot);

                    Render3DPath(
                        v.ringBuffer.data(),
                        writeBasePos,
                        totalPathMeters,
                        localHitDir,
                        distHitToListener,
                        snapshots[i].minDistance,
                        rayWeight,
                        v.bounceFilters[b],
                        mMasterL.data(),
                        mMasterR.data()
                    );
                }
            }
        }

        for (int s = 0; s < cAudioFrameSize; ++s)
        {
            interleavedOut[s * 2 + 0] = std::tanh(mMasterL[s]);
            interleavedOut[s * 2 + 1] = std::tanh(mMasterR[s]);
        }
    }

    void SDLCALL AudioEngine::SdlCallback(void* userdata, Uint8* stream, int len)
    {
        auto* engine = static_cast<AudioEngine*>(userdata);
        const int totalFrames = len / (sizeof(float) * 2);
        float* out = reinterpret_cast<float*>(stream);

        int offsetFrames = 0;
        while (offsetFrames + cAudioFrameSize <= totalFrames)
        {
            engine->RenderAudio(out + offsetFrames * 2);
            offsetFrames += cAudioFrameSize;
        }

        if (offsetFrames < totalFrames)
        {
            std::memset(out + offsetFrames * 2, 0, static_cast<size_t>(totalFrames - offsetFrames) * sizeof(float) * 2);
        }
    }
}
