// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioEngine.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <utility>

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
        const std::array<AudioVec3, 12>& GetIcosahedronDirs()
        {
            static const std::array<AudioVec3, 12> dirs = []() {
                const double phi = (1.0 + std::sqrt(5.0)) * 0.5;
                const double invLen = 1.0 / std::sqrt(1.0 + phi * phi);
                const double a = 1.0 * invLen;
                const double b = phi * invLen;
                return std::array<AudioVec3, 12>{{
                    {-a,  b, 0.0}, { a,  b, 0.0}, {-a, -b, 0.0}, { a, -b, 0.0},
                    {0.0, -a,  b}, {0.0,  a,  b}, {0.0, -a, -b}, {0.0,  a, -b},
                    { b, 0.0, -a}, { b, 0.0,  a}, {-b, 0.0, -a}, {-b, 0.0,  a}
                }};
            }();
            return dirs;
        }

        // Перевод мирового вектора (target - listener) в локальные координаты головы слушателя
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

        // Поворот локального вектора в мировые координаты кватернионом слушателя
        inline AudioVec3 ListenerLocalToWorld(const AudioVec3& localVec, const AudioQuat& q) noexcept
        {
            const double qx = static_cast<double>(q.x);
            const double qy = static_cast<double>(q.y);
            const double qz = static_cast<double>(q.z);
            const double qw = static_cast<double>(q.w);

            const double tx = 2.0 * (qy * localVec.z - qz * localVec.y);
            const double ty = 2.0 * (qz * localVec.x - qx * localVec.z);
            const double tz = 2.0 * (qx * localVec.y - qy * localVec.x);

            return AudioVec3{
                localVec.x + qw * tx + (qy * tz - qz * ty),
                localVec.y + qw * ty + (qz * tx - qx * tz),
                localVec.z + qw * tz + (qx * ty - qy * tx)
            };
        }

        inline float ReadRingInterpolated(const float* ring, size_t writePos, double delaySamples) noexcept
        {
            const double clampedDelay = std::clamp(delaySamples, 0.0, static_cast<double>(cRingBufferSize - 3));
            const size_t idx0 = static_cast<size_t>(clampedDelay);
            const float frac = static_cast<float>(clampedDelay - static_cast<double>(idx0));

            const size_t pos0 = (writePos - idx0) & cRingBufferMask;
            const size_t pos1 = (pos0 - 1) & cRingBufferMask;
            return ring[pos0] + (ring[pos1] - ring[pos0]) * frac;
        }

        void Render3DPath(
            const float* ringBuffer,
            size_t writeBasePos,
            double totalPathMeters,
            const AudioVec3& localDir,
            double distToListener,
            float minDistance,
            float pathEnergy,
            bool isReflection,
            BinauralPathState& state,
            float* outL,
            float* outR) noexcept
        {
            const double safeMin = static_cast<double>(minDistance);
            const double safeTotalDist = std::max(safeMin, totalPathMeters);
            const float distAtten = isReflection
                ? static_cast<float>(std::sqrt(safeMin / safeTotalDist))
                : static_cast<float>(safeMin / safeTotalDist);
            const float baseGain = distAtten * pathEnergy;

            if (baseGain < 0.0005f && state.prevGainL < 0.0005f && state.prevGainR < 0.0005f)
                return;

            double nx = 0.0, nz = -1.0;
            if (distToListener > 1e-6)
            {
                const double invD = 1.0 / distToListener;
                nx = localDir.x * invD;
                nz = localDir.z * invD;
            }

            const double baseDelaySamples = (totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate);

            // Быстрая формула ITD (sin(theta) + theta ≈ 2 * sin(theta) + 0.25 * sin^3(theta)) без вызова std::asin
            const double sinAzimuth = std::clamp(nx, -1.0, 1.0);
            const double approxAnglePlusSin = sinAzimuth * (2.0 + 0.25 * sinAzimuth * sinAzimuth);
            const double itdSamples = (AcousticConfig::cHeadRadiusMeters / AcousticConfig::cSpeedOfSound) *
                approxAnglePlusSin * static_cast<double>(cAudioSampleRate);

            const double targetDelayL = baseDelaySamples + std::max(0.0,  itdSamples);
            const double targetDelayR = baseDelaySamples + std::max(0.0, -itdSamples);

            const float pan = static_cast<float>(sinAzimuth);
            const float gainL = baseGain * std::sqrt(0.5f * (1.0f - pan * 0.85f));
            const float gainR = baseGain * std::sqrt(0.5f * (1.0f + pan * 0.85f));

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
    AudioEngine::AudioEngine(RayCastFunc rayCastFunc)
        : mRayCastFunc(std::move(rayCastFunc))
    {
        mMonoMem.resize(cAudioFrameSize, 0.0f);
        mMasterL.resize(cAudioFrameSize, 0.0f);
        mMasterR.resize(cAudioFrameSize, 0.0f);

        mVoices.reserve(32);
        CreateVoice(Sounds::cEngine);
        for (int i = 0; i < 14; ++i) CreateVoice(Sounds::cExplosion);
        for (int i = 0; i < 8;  ++i) CreateVoice(Sounds::cLaunch);
        for (int i = 0; i < 6;  ++i) CreateVoice(Sounds::cBarrel);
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

    void AudioEngine::TraceAcousticPaths(
        const AudioVec3& sourcePos,
        const AudioVec3& listenerPos,
        bool& outDirectVisible,
        std::array<AcousticBounce, cMaxAcousticBounces>& outBounces,
        size_t& outNumBounces) const
    {
        outNumBounces = 0;
        outDirectVisible = true;

        if (!mRayCastFunc)
            return;

        // 1. Проверка прямой видимости между источником и слушателем
        const AudioVec3 toListener{
            listenerPos.x - sourcePos.x,
            listenerPos.y - sourcePos.y,
            listenerPos.z - sourcePos.z
        };
        const double directDist = std::sqrt(toListener.x * toListener.x + toListener.y * toListener.y + toListener.z * toListener.z);
        if (directDist > 0.25)
        {
            const double invD = 1.0 / directDist;
            const RayHitResult directHit = mRayCastFunc(
                sourcePos,
                {toListener.x * invD, toListener.y * invD, toListener.z * invD},
                directDist
            );
            if (directHit.hit && (directHit.fraction * directDist < directDist - AcousticConfig::cOcclusionMargin))
                outDirectVisible = false;
        }

        // 2. Выпускаем 12 лучей из источника с зеркальными отскоками и отбираем топ-24 по полной длине пути
        std::array<std::pair<double, AcousticBounce>, 128> candidates{};
        size_t candidateCount = 0;

        for (const AudioVec3& initDir : GetIcosahedronDirs())
        {
            AudioVec3 rayOrigin = sourcePos;
            AudioVec3 rayDir = initDir;
            double accumulatedPath = 0.0;

            for (int order = 0; order < AcousticConfig::cMaxBounceOrder; ++order)
            {
                const RayHitResult hit = mRayCastFunc(rayOrigin, rayDir, AcousticConfig::cMaxRayDist);
                if (!hit.hit)
                    break;

                const double segmentLen = hit.fraction * AcousticConfig::cMaxRayDist;
                accumulatedPath += segmentLen;

                const AudioVec3 safeHitPos{
                    hit.hitPos.x + hit.hitNormal.x * AcousticConfig::cWallOffset,
                    hit.hitPos.y + hit.hitNormal.y * AcousticConfig::cWallOffset,
                    hit.hitPos.z + hit.hitNormal.z * AcousticConfig::cWallOffset
                };

                const AudioVec3 hitToListener{
                    listenerPos.x - safeHitPos.x,
                    listenerPos.y - safeHitPos.y,
                    listenerPos.z - safeHitPos.z
                };
                const double distToListener = std::sqrt(
                    hitToListener.x * hitToListener.x + hitToListener.y * hitToListener.y + hitToListener.z * hitToListener.z
                );

                bool bounceVisible = true;
                if (distToListener > 0.25)
                {
                    const double invL = 1.0 / distToListener;
                    const RayHitResult visHit = mRayCastFunc(
                        safeHitPos,
                        {hitToListener.x * invL, hitToListener.y * invL, hitToListener.z * invL},
                        distToListener
                    );
                    if (visHit.hit && (visHit.fraction * distToListener < distToListener - AcousticConfig::cOcclusionMargin))
                        bounceVisible = false;
                }

                const double totalPath = accumulatedPath + distToListener;
                if (bounceVisible && totalPath < AcousticConfig::cMaxTotalPath && candidateCount < candidates.size())
                {
                    candidates[candidateCount++] = {
                        totalPath,
                        AcousticBounce{safeHitPos, accumulatedPath}
                    };
                }

                // Зеркальное отражение луча: R = D - 2*(D·N)*N
                const double dotDN = rayDir.x * hit.hitNormal.x + rayDir.y * hit.hitNormal.y + rayDir.z * hit.hitNormal.z;
                rayDir = AudioVec3{
                    rayDir.x - 2.0 * dotDN * hit.hitNormal.x,
                    rayDir.y - 2.0 * dotDN * hit.hitNormal.y,
                    rayDir.z - 2.0 * dotDN * hit.hitNormal.z
                };
                const double rLen = std::sqrt(rayDir.x * rayDir.x + rayDir.y * rayDir.y + rayDir.z * rayDir.z);
                if (rLen > 1e-6)
                {
                    rayDir.x /= rLen;
                    rayDir.y /= rLen;
                    rayDir.z /= rLen;
                }
                rayOrigin = safeHitPos;
            }
        }

        if (candidateCount > cMaxAcousticBounces)
        {
            std::sort(
                candidates.begin(),
                candidates.begin() + candidateCount,
                [](const auto& a, const auto& b) { return a.first < b.first; }
            );

            constexpr size_t cNearCount = 12;
            constexpr size_t cFarCount  = cMaxAcousticBounces - cNearCount;

            outNumBounces = cMaxAcousticBounces;
            for (size_t i = 0; i < cNearCount; ++i)
                outBounces[i] = candidates[i].second;

            const size_t remaining = candidateCount - cNearCount;
            for (size_t i = 0; i < cFarCount; ++i)
            {
                const size_t srcIdx = cNearCount + (i * remaining) / cFarCount;
                outBounces[cNearCount + i] = candidates[srcIdx].second;
            }
        }
        else
        {
            outNumBounces = candidateCount;
            for (size_t i = 0; i < candidateCount; ++i)
                outBounces[i] = candidates[i].second;
        }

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
            mVoices[0].numPrevBounces = 0;
            mVoices[0].bounceCrossfade = 1.0f;
            mEngineActive = false;
        }

        mNumCachedEngineBounces = 0;
        mEngineTraceTimer = 0.0f;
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

    void AudioEngine::SetPlayerEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active)
    {
        AudioVec3 listenerPos{};
        AudioQuat listenerRot{};
        bool shouldTrace = false;

        {
            std::lock_guard<std::mutex> lock(mStateMutex);
            mEngineOffset = active ? localThrustDir : AudioVec3{0.0, 0.0, 0.0};
            mEngineThrust = thrustPower;
            mEngineActive = active;
            listenerPos = mListenerWorldPos;
            listenerRot = mListenerRot;

            if (active && mEngineTraceTimer >= AcousticConfig::cEngineTracePeriod)
            {
                mEngineTraceTimer = 0.0f;
                shouldTrace = true;
            }
            else if (!active)
            {
                mNumCachedEngineBounces = 0;
            }
        }

        std::array<AcousticBounce, cMaxAcousticBounces> tracedBounces{};
        size_t tracedCount = 0;
        if (shouldTrace)
        {
            const AudioVec3 worldOffset = ListenerLocalToWorld(localThrustDir, listenerRot);
            const AudioVec3 worldEnginePos{
                listenerPos.x + worldOffset.x,
                listenerPos.y + worldOffset.y,
                listenerPos.z + worldOffset.z
            };
            bool dummyVisible = true;
            TraceAcousticPaths(worldEnginePos, listenerPos, dummyVisible, tracedBounces, tracedCount);
        }

        std::lock_guard<std::mutex> lock(mStateMutex);
        if (shouldTrace)
        {
            mCachedEngineBounces = tracedBounces;
            mNumCachedEngineBounces = tracedCount;

            if (!mVoices.empty())
            {
                mVoices[0].prevBounces = mVoices[0].bounces;
                mVoices[0].numPrevBounces = mVoices[0].numBounces;

                mVoices[0].numBounces = tracedCount;
                for (size_t b = 0; b < tracedCount; ++b)
                    mVoices[0].bounces[b] = tracedBounces[b];

                ++mVoices[0].bounceGen;
            }
        }
        // else if (!active && !mVoices.empty())
        // {
        //     mVoices[0].numBounces = 0;
        //     mVoices[0].numPrevBounces = 0;
        //     mVoices[0].bounceCrossfade = 1.0f;
        // }

        if (!mVoices.empty())
        {
            mVoices[0].faust.SetParam("thrust", thrustPower);
            mVoices[0].faust.SetParam("engage", active ? 1.0f : 0.0f);
        }
    }

    void AudioEngine::UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, const AudioQuat& listenerRot)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mListenerWorldPos = listenerWorldPos;
        mListenerRot = listenerRot;
        mEngineTraceTimer += dt;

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
    void AudioEngine::PlayWorldEvent(Sounds sound, const AudioVec3& worldPos)
    {
        AudioVec3 listenerPos{};
        {
            std::lock_guard<std::mutex> lock(mStateMutex);
            listenerPos = mListenerWorldPos;
        }

        const bool isLaunch = (sound == Sounds::cLaunch);
        const double dx = worldPos.x - listenerPos.x;
        const double dy = worldPos.y - listenerPos.y;
        const double dz = worldPos.z - listenerPos.z;
        const double dist = std::sqrt(dx * dx + dy * dy + dz * dz);

        if (!isLaunch && dist > 1000.0)
            return;

        bool directVisible = true;
        std::array<AcousticBounce, cMaxAcousticBounces> tracedBounces{};
        size_t tracedCount = 0;
        TraceAcousticPaths(worldPos, listenerPos, directVisible, tracedBounces, tracedCount);

        std::lock_guard<std::mutex> lock(mStateMutex);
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
        chosen->numBounces = tracedCount;
        for (size_t b = 0; b < tracedCount; ++b)
            chosen->bounces[b] = tracedBounces[b];

        double maxPath = dist;
        for (size_t b = 0; b < tracedCount; ++b)
        {
            const double bx = tracedBounces[b].hitWorldPos.x - listenerPos.x;
            const double by = tracedBounces[b].hitWorldPos.y - listenerPos.y;
            const double bz = tracedBounces[b].hitWorldPos.z - listenerPos.z;
            const double totalB = tracedBounces[b].pathBeforeHit + std::sqrt(bx * bx + by * by + bz * bz);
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
            std::array<AcousticBounce, cMaxAcousticBounces> prevBounces{};
            size_t numPrevBounces = 0;
            uint32_t bounceGen = 0;

        };

        std::array<VoiceSnapshot, 32> snapshots{};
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
                snapshots[i].bounceGen = v.bounceGen;
                snapshots[i].numPrevBounces = v.numPrevBounces;
                for (size_t b = 0; b < v.numPrevBounces; ++b)
                    snapshots[i].prevBounces[b] = v.prevBounces[b];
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
                for (auto& pbf : v.prevBounceFilters)
                    pbf.Reset();
                v.bounceCrossfade = 1.0f;
                v.lastAudioBounceGen = snapshots[i].bounceGen;
                v.lastAudioGen = snapshots[i].generation;
            }

            // Если для двигателя пришёл новый набор отскоков — переносим фильтры в prevBounceFilters и запускаем кроссфейд
            if (snapshots[i].bounceGen != v.lastAudioBounceGen)
            {
                v.prevBounceFilters = v.bounceFilters;
                for (auto& bf : v.bounceFilters)
                    bf.Reset();
                v.bounceCrossfade = 0.0f;
                v.lastAudioBounceGen = snapshots[i].bounceGen;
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
                    false,
                    v.directFilter,
                    mMasterL.data(),
                    mMasterR.data()
                );
            }
            const bool isCrossfading = (v.bounceCrossfade < 1.0f) && (snapshots[i].numPrevBounces > 0);
            const float newFade = isCrossfading ? std::sqrt(v.bounceCrossfade) : 1.0f;
            const float oldFade = isCrossfading ? std::sqrt(1.0f - v.bounceCrossfade) : 0.0f;

            // 4а. Доигрываем затухающий старый набор отскоков (если идёт кроссфейд двигателя)
            if (isCrossfading && oldFade > 0.001f)
            {
                const float oldRayWeight = (AcousticConfig::cReflectionBoost * oldFade) /
                    std::pow(static_cast<float>(snapshots[i].numPrevBounces), AcousticConfig::cBounceNormPower);

                for (size_t b = 0; b < snapshots[i].numPrevBounces; ++b)
                {
                    const auto& bounce = snapshots[i].prevBounces[b];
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
                        oldRayWeight,
                        true,
                        v.prevBounceFilters[b],
                        mMasterL.data(),
                        mMasterR.data()
                    );
                }
            }

            // 4б. Рендерим актуальный набор отскоков от стен
            if (snapshots[i].numBounces > 0 && newFade > 0.001f)
            {
                const float rayWeight = (AcousticConfig::cReflectionBoost * newFade) /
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
                        true,
                        v.bounceFilters[b],
                        mMasterL.data(),
                        mMasterR.data()
                    );
                }
            }

            if (v.bounceCrossfade < 1.0f)
            {
                v.bounceCrossfade = std::min(1.0f, v.bounceCrossfade + 0.5f); // Быстрый переход за 2 блока (~21 мс)
            }

        }

        constexpr float cAttackCoeff  = 0.02f;
        constexpr float cReleaseCoeff = 0.0005f;
        constexpr float cThreshold    = 0.95f;

        for (int s = 0; s < cAudioFrameSize; ++s)
        {
            const float peak = std::max(std::abs(mMasterL[s]), std::abs(mMasterR[s]));
            if (peak > mLimiterEnvelope)
                mLimiterEnvelope += cAttackCoeff * (peak - mLimiterEnvelope);
            else
                mLimiterEnvelope += cReleaseCoeff * (peak - mLimiterEnvelope);

            const float compGain = (mLimiterEnvelope > cThreshold)
                ? (cThreshold / mLimiterEnvelope)
                : 1.0f;

            interleavedOut[s * 2 + 0] = std::tanh(mMasterL[s] * compGain);
            interleavedOut[s * 2 + 1] = std::tanh(mMasterR[s] * compGain);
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
