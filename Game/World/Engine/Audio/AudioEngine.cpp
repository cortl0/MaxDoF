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
#include "BuoyPing.h"
#include "CalibrationImpulse.h"
#include "CalibrationNoise.h"
#include "Explosion.h"
#include "Launch.h"
#include "Music.h"
#include "ShipEngine.h"
#include "Victory.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    namespace
    {
        bool IsCalibrationSoundType(Sounds sound) noexcept
        {
            return sound == Sounds::cCalibrationNoise || sound == Sounds::cCalibrationImpulse;
        }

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
    }

    AudioEngine::AudioEngine(RayCastFunc rayCastFunc)
        : mRayCastFunc(std::move(rayCastFunc))
    {
        mMonoMem.resize(cAudioFrameSize, 0.0f);
        mMasterL.resize(cAudioFrameSize, 0.0f);
        mMasterR.resize(cAudioFrameSize, 0.0f);

        mVoices.reserve(76);
        CreateVoice(Sounds::cShipEngine);
        for (int i = 0; i < 6;  ++i) CreateVoice(Sounds::cBarrel);
        for (int i = 0; i < 14; ++i) CreateVoice(Sounds::cExplosion);
        for (int i = 0; i < 8;  ++i) CreateVoice(Sounds::cLaunch);
        for (int i = 0; i < 16; ++i) CreateVoice(Sounds::cMusic);
        for (int i = 0; i < 12; ++i) CreateVoice(Sounds::cBuoyPing);
        for (int i = 0; i < 12; ++i) CreateVoice(Sounds::cBuoyRadio);
        for (int i = 0; i < 2;  ++i) CreateVoice(Sounds::cVictory);
        CreateVoice(Sounds::cCalibrationNoise);
        CreateVoice(Sounds::cCalibrationImpulse);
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
            case Sounds::cBarrel:             dspInstance = std::make_unique<Barrel>(); break;
            case Sounds::cExplosion:          dspInstance = std::make_unique<Explosion>(); break;
            case Sounds::cLaunch:             dspInstance = std::make_unique<Launch>(); break;
            case Sounds::cMusic:              dspInstance = std::make_unique<Music>(); break;
            case Sounds::cShipEngine:         dspInstance = std::make_unique<ShipEngine>(); break;
            case Sounds::cBuoyPing:
            case Sounds::cBuoyRadio:          dspInstance = std::make_unique<BuoyPing>(); break;
            case Sounds::cVictory:            dspInstance = std::make_unique<Victory>(); break;
            case Sounds::cCalibrationNoise:   dspInstance = std::make_unique<CalibrationNoise>(); break;
            case Sounds::cCalibrationImpulse: dspInstance = std::make_unique<CalibrationImpulse>(); break;
            default: return;
        }

        Voice v;
        v.type = type;
        v.faust.Init(std::move(dspInstance), cAudioSampleRate);

        const float duration = v.faust.GetDurationSeconds();
        if (duration > 0.0f)
        {
            v.bufferMode = VoiceBufferMode::OneShotLinear;
            const size_t rawSamples = static_cast<size_t>(std::ceil(duration * static_cast<float>(cAudioSampleRate)));
            const size_t alignedSamples = ((rawSamples + cAudioFrameSize - 1) / cAudioFrameSize) * cAudioFrameSize;
            v.buffer.resize(std::max<size_t>(cAudioFrameSize, alignedSamples), 0.0f);
        }
        else
        {
            v.bufferMode = VoiceBufferMode::ContinuousRing;
            v.buffer.resize(cRingBufferSize, 0.0f);
        }

        mVoices.push_back(std::move(v));
    }

    AudioEngine::Voice* AudioEngine::AcquireVoiceSlot(Sounds sound)
    {
        Voice* chosen = nullptr;
        float minTime = 1e9f;
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (mVoices[i].type != sound)
                continue;
            if (mVoices[i].timeLeft <= 0.0f)
                return &mVoices[i];
            if (mVoices[i].timeLeft < minTime)
            {
                minTime = mVoices[i].timeLeft;
                chosen = &mVoices[i];
            }
        }
        return chosen;
    }
    void AudioEngine::TraceAcousticPaths
    (
        const AudioVec3& sourcePos,
        const AudioVec3& listenerPos,
        bool& outDirectVisible,
        std::array<AcousticBounce, cMaxAcousticBounces>& outBounces,
        size_t& outNumBounces
    ) const
    {
        outNumBounces = 0;
        outDirectVisible = true;

        if (!mRayCastFunc)
            return;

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
            mVoices[i].isHeadphoneCue = false;
            if (IsCalibrationSoundType(mVoices[i].type))
                mVoices[i].faust.SetParam("engage", 0.0f);
        }

        if (!mVoices.empty())
        {
            mVoices[0].faust.SetParam("engage", 0.0f);
            mVoices[0].numBounces = 0;
            mEngineActive = false;
        }

        mListenerVelocity = AudioVec3{0.0, 0.0, 0.0};
        mTimeSinceWorldFrame = 0.0f;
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
        mVoices[0].isHeadphoneCue = false;
        mVoices[0].minDistance = AcousticConfig::cEngineMinDist;
    }

    void AudioEngine::SetFullReflectionHrtf(bool enabled)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mHrtf.SetFullReflectionHrtf(enabled);
    }

    void AudioEngine::SetHrtfProfile(const Hrtf::Profile& profile)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mHrtf.SetProfile(profile);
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
                mVoices[0].numBounces = tracedCount;
                for (size_t b = 0; b < tracedCount; ++b)
                    mVoices[0].bounces[b] = tracedBounces[b];
            }
        }

        if (!mVoices.empty())
        {
            if (!active)
                mVoices[0].numBounces = 0;

            mVoices[0].faust.SetParam("thrust", thrustPower);
            mVoices[0].faust.SetParam("engage", active ? 1.0f : 0.0f);
        }
    }

    void AudioEngine::SetReflectionBoost(float boost)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mReflectionBoost = std::clamp(boost, 0.0f, 10.0f);
    }

    void AudioEngine::UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, const AudioQuat& listenerRot)
    {
        struct VoiceToTrace
        {
            size_t voiceIndex = 0;
            uint32_t generation = 0;
            AudioVec3 worldPos{};
        };

        std::array<VoiceToTrace, 20> voicesToTrace{};
        size_t numVoicesToTrace = 0;

        {
            std::lock_guard<std::mutex> lock(mStateMutex);
            if (dt > 1e-5f)
            {
                const double invDt = 1.0 / static_cast<double>(dt);
                mListenerVelocity = AudioVec3{
                    (listenerWorldPos.x - mListenerWorldPos.x) * invDt,
                    (listenerWorldPos.y - mListenerWorldPos.y) * invDt,
                    (listenerWorldPos.z - mListenerWorldPos.z) * invDt
                };
            }
            else
            {
                mListenerVelocity = AudioVec3{0.0, 0.0, 0.0};
            }

            mListenerWorldPos = listenerWorldPos;
            mListenerRot = listenerRot;
            mTimeSinceWorldFrame = 0.0f;
            mEngineTraceTimer += dt;
            mMusicTraceTimer += dt;
            mCalibrationTraceTimer += dt;

            const bool shouldTraceMusic = (mMusicTraceTimer >= AcousticConfig::cEngineTracePeriod);
            if (shouldTraceMusic)
                mMusicTraceTimer = 0.0f;

            const bool shouldTraceCalib = (mCalibrationTraceTimer >= AcousticConfig::cEngineTracePeriod);
            if (shouldTraceCalib)
                mCalibrationTraceTimer = 0.0f;

            for (size_t i = 1; i < mVoices.size(); ++i)
            {
                if (mVoices[i].timeLeft <= 0.0f)
                    continue;

                if (!IsCalibrationSoundType(mVoices[i].type))
                {
                    mVoices[i].timeLeft -= dt;
                    if (mVoices[i].timeLeft < 0.0f)
                        mVoices[i].timeLeft = 0.0f;
                }

                const bool isActiveMusic = (shouldTraceMusic && mVoices[i].type == Sounds::cMusic);
                const bool isActiveCalib = (shouldTraceCalib &&
                                            IsCalibrationSoundType(mVoices[i].type) &&
                                            !mCalibrationIgnoreDistanceAndEcho);

                if (mVoices[i].timeLeft > 0.0f &&
                    (isActiveMusic || isActiveCalib) &&
                    numVoicesToTrace < voicesToTrace.size())
                {
                    voicesToTrace[numVoicesToTrace++] = VoiceToTrace{
                        i,
                        mVoices[i].generation,
                        mVoices[i].worldPos
                    };
                }
            }
        }

        for (size_t m = 0; m < numVoicesToTrace; ++m)
        {
            bool directVis = true;
            std::array<AcousticBounce, cMaxAcousticBounces> tracedBounces{};
            size_t tracedCount = 0;

            TraceAcousticPaths(
                voicesToTrace[m].worldPos,
                listenerWorldPos,
                directVis,
                tracedBounces,
                tracedCount
            );

            std::lock_guard<std::mutex> lock(mStateMutex);
            Voice& v = mVoices[voicesToTrace[m].voiceIndex];
            if (v.timeLeft > 0.0f && v.generation == voicesToTrace[m].generation)
            {
                v.directVisible = directVis;
                v.numBounces = tracedCount;
                for (size_t b = 0; b < tracedCount; ++b)
                    v.bounces[b] = tracedBounces[b];
            }
        }
    }

    void AudioEngine::PlayHeadphoneCue(Sounds sound, const AudioVec3& worldPos, float gain)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        Voice* chosen = AcquireVoiceSlot(sound);
        if (!chosen)
            return;

        ++chosen->generation;
        chosen->worldPos = worldPos;
        chosen->shipAttached = false;
        chosen->directVisible = true;
        chosen->isHeadphoneCue = true;
        chosen->numBounces = 0;
        chosen->minDistance = 1.0f;
        chosen->timeLeft = chosen->faust.GetDurationSeconds();

        chosen->faust.SetParam("pitch", 1850.0f);
        chosen->faust.SetParam("gain", gain);
        chosen->faust.SetParam("gate", 1.0f);
    }

    void AudioEngine::StopWorldEvent(Sounds sound, const AudioVec3& worldPos)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        constexpr double cMatchEpsSq = 0.05 * 0.05;

        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            Voice& v = mVoices[i];
            if (v.type != sound || v.timeLeft <= 0.0f)
                continue;

            const double dx = v.worldPos.x - worldPos.x;
            const double dy = v.worldPos.y - worldPos.y;
            const double dz = v.worldPos.z - worldPos.z;
            if ((dx * dx + dy * dy + dz * dz) <= cMatchEpsSq)
            {
                v.timeLeft = 0.0f;
                v.numBounces = 0;
                v.faust.SetParam("engage", 0.0f);
                break;
            }
        }
    }

    void AudioEngine::StartCalibrationSound(Sounds sound, const AudioVec3& worldPos, bool ignoreDistanceAndEcho)
    {
        if (!IsCalibrationSoundType(sound))
            return;

        StopCalibrationSound();

        std::lock_guard<std::mutex> lock(mStateMutex);
        mCalibrationIgnoreDistanceAndEcho = ignoreDistanceAndEcho;
        mCalibrationTraceTimer = AcousticConfig::cEngineTracePeriod;

        Voice* chosen = AcquireVoiceSlot(sound);
        if (!chosen)
            return;

        ++chosen->generation;
        chosen->worldPos = worldPos;
        chosen->shipAttached = false;
        chosen->directVisible = true;
        chosen->isHeadphoneCue = ignoreDistanceAndEcho;
        chosen->numBounces = 0;
        chosen->minDistance = 1.0f;
        chosen->timeLeft = 1e8f;
        chosen->faust.SetParam("engage", 1.0f);
    }

    void AudioEngine::StopCalibrationSound()
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (!IsCalibrationSoundType(mVoices[i].type))
                continue;

            mVoices[i].timeLeft = 0.0f;
            mVoices[i].numBounces = 0;
            mVoices[i].isHeadphoneCue = false;
            mVoices[i].faust.SetParam("engage", 0.0f);
        }
    }

    void AudioEngine::SetCalibrationSoundPosition(const AudioVec3& worldPos)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (IsCalibrationSoundType(mVoices[i].type) && mVoices[i].timeLeft > 0.0f)
                mVoices[i].worldPos = worldPos;
        }
    }

    void AudioEngine::SetCalibrationSoundParam(const std::string& paramName, float value)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (IsCalibrationSoundType(mVoices[i].type))
                mVoices[i].faust.SetParam(paramName, value);
        }
    }

    void AudioEngine::SetCalibrationIgnoreDistanceAndEcho(bool ignoreDistanceAndEcho)
    {
        std::lock_guard<std::mutex> lock(mStateMutex);
        mCalibrationIgnoreDistanceAndEcho = ignoreDistanceAndEcho;
        mCalibrationTraceTimer = AcousticConfig::cEngineTracePeriod;

        for (size_t i = 1; i < mVoices.size(); ++i)
        {
            if (!IsCalibrationSoundType(mVoices[i].type) || mVoices[i].timeLeft <= 0.0f)
                continue;

            mVoices[i].isHeadphoneCue = ignoreDistanceAndEcho;
            if (ignoreDistanceAndEcho)
            {
                mVoices[i].directVisible = true;
                mVoices[i].numBounces = 0;
            }
        }
    }

    void AudioEngine::PlayWorldEvent(Sounds sound, const AudioVec3& worldPos)
    {
        if (sound == Sounds::cBuoyRadio)
        {
            PlayHeadphoneCue(sound, worldPos, AcousticConfig::cBuoyRadioGain);
            return;
        }

        if (sound == Sounds::cVictory)
        {
            PlayHeadphoneCue(sound, worldPos, AcousticConfig::cVictoryGain);
            return;
        }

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

        bool directVisible = true;
        std::array<AcousticBounce, cMaxAcousticBounces> tracedBounces{};
        size_t tracedCount = 0;
        TraceAcousticPaths(worldPos, listenerPos, directVisible, tracedBounces, tracedCount);

        std::lock_guard<std::mutex> lock(mStateMutex);
        Voice* chosen = AcquireVoiceSlot(sound);
        if (!chosen)
            return;

        ++chosen->generation;
        chosen->worldPos = worldPos;
        chosen->shipAttached = isLaunch;
        chosen->directVisible = isLaunch ? true : directVisible;
        chosen->isHeadphoneCue = false;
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

        const float travelTime = static_cast<float>(maxPath / AcousticConfig::cSpeedOfSound);
        const float dspDuration = chosen->faust.GetDurationSeconds();

        if (sound == Sounds::cExplosion)
        {
            chosen->timeLeft = dspDuration + travelTime;
            chosen->minDistance = AcousticConfig::cExplosionMinDist;
            chosen->faust.SetParam("gain", AcousticConfig::cExplosionGain);
            chosen->faust.SetParam("gate", 1.0f);
        }
        else if (sound == Sounds::cBarrel)
        {
            chosen->timeLeft = dspDuration + travelTime;
            chosen->minDistance = AcousticConfig::cBarrelMinDist;
            chosen->faust.SetParam("gain", AcousticConfig::cBarrelGain);
            chosen->faust.SetParam("gate", 1.0f);
        }
        else if (sound == Sounds::cMusic)
        {
            chosen->timeLeft = 1e8f;
            chosen->minDistance = AcousticConfig::cEngineMinDist;
            chosen->faust.SetParam("gain", 1.0f);
            chosen->faust.SetParam("thrust", 1.0f);
            chosen->faust.SetParam("engage", 1.0f);
        }
        else if (sound == Sounds::cLaunch)
        {
            chosen->timeLeft = dspDuration + travelTime;
            chosen->minDistance = AcousticConfig::cLaunchMinDist;
            chosen->faust.SetParam("pitch", 3860.0f);
            chosen->faust.SetParam("gain", AcousticConfig::cLaunchGain);
            chosen->faust.SetParam("gate", 1.0f);
        }
        else if (sound == Sounds::cBuoyPing)
        {
            chosen->timeLeft = dspDuration + travelTime;
            chosen->minDistance = AcousticConfig::cBuoyPingMinDist;
            chosen->faust.SetParam("pitch", 1850.0f);
            chosen->faust.SetParam("gain", AcousticConfig::cBuoyPingGain);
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
        float reflectionBoost = AcousticConfig::cReflectionBoost;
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
            bool isHeadphoneCue = false;
            float minDistance = 1.0f;
            std::array<AcousticBounce, cMaxAcousticBounces> bounces{};
            size_t numBounces = 0;
        };

        std::array<VoiceSnapshot, 84> snapshots{};
        const size_t voiceCount = std::min(mVoices.size(), snapshots.size());
        AudioVec3 listenerPos{};
        AudioQuat listenerRot{};
        AudioVec3 engineOffset{};
        Hrtf::Binaural hrtf{};

        {
            std::lock_guard<std::mutex> lock(mStateMutex);
            constexpr double cBlockDurationSec = static_cast<double>(cAudioFrameSize) / static_cast<double>(cAudioSampleRate);
            const double extrapTime = std::min(static_cast<double>(mTimeSinceWorldFrame), 0.1);

            listenerPos = AudioVec3{
                mListenerWorldPos.x + mListenerVelocity.x * extrapTime,
                mListenerWorldPos.y + mListenerVelocity.y * extrapTime,
                mListenerWorldPos.z + mListenerVelocity.z * extrapTime
            };
            mTimeSinceWorldFrame += static_cast<float>(cBlockDurationSec);

            reflectionBoost = mReflectionBoost;
            listenerRot = mListenerRot;
            engineOffset = mEngineOffset;
            hrtf = mHrtf;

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
                snapshots[i].isHeadphoneCue = v.isHeadphoneCue;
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
                std::fill(v.buffer.begin(), v.buffer.end(), 0.0f);
                v.samplesGenerated = 0;
                v.writePos = 0;
                v.directFilter.Reset();
                for (auto& bf : v.bounceFilters)
                    bf.Reset();
                v.lastAudioGen = snapshots[i].generation;
            }

            size_t writeBasePos = v.writePos;
            size_t validSamples = v.buffer.size();

            if (v.bufferMode == VoiceBufferMode::OneShotLinear)
            {
                if (v.samplesGenerated < v.buffer.size())
                {
                    v.faust.RenderBlock(
                        snapshots[i].params,
                        snapshots[i].numParams,
                        snapshots[i].generation,
                        cAudioFrameSize,
                        v.buffer.data() + v.samplesGenerated
                    );
                    v.samplesGenerated += static_cast<size_t>(cAudioFrameSize);
                }
                validSamples = v.samplesGenerated;
            }
            else
            {
                v.faust.RenderBlock(
                    snapshots[i].params,
                    snapshots[i].numParams,
                    snapshots[i].generation,
                    cAudioFrameSize,
                    mMonoMem.data()
                );

                for (int s = 0; s < cAudioFrameSize; ++s)
                {
                    v.buffer[(writeBasePos + static_cast<size_t>(s)) & cRingBufferMask] = mMonoMem[s];
                }
                v.writePos = (writeBasePos + static_cast<size_t>(cAudioFrameSize)) & cRingBufferMask;
            }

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

                hrtf.ProcessPath(
                    v.bufferMode,
                    v.buffer.data(),
                    v.buffer.size(),
                    validSamples,
                    writeBasePos,
                    directDist,
                    localDir,
                    directDist,
                    snapshots[i].minDistance,
                    1.0f,
                    false,
                    snapshots[i].isHeadphoneCue,
                    v.directFilter,
                    mMasterL.data(),
                    mMasterR.data()
                );
            }
            else
            {
                v.directFilter.prevGainL = 0.0f;
                v.directFilter.prevGainR = 0.0f;
            }

            if (snapshots[i].numBounces > 0)
            {
                const float rayWeight = reflectionBoost /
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

                    hrtf.ProcessPath(
                        v.bufferMode,
                        v.buffer.data(),
                        v.buffer.size(),
                        validSamples,
                        writeBasePos,
                        totalPathMeters,
                        localHitDir,
                        distHitToListener,
                        snapshots[i].minDistance,
                        rayWeight,
                        true,
                        false,
                        v.bounceFilters[b],
                        mMasterL.data(),
                        mMasterR.data()
                    );
                }
            }
            for (size_t b = snapshots[i].numBounces; b < cMaxAcousticBounces; ++b)
            {
                v.bounceFilters[b].prevGainL = 0.0f;
                v.bounceFilters[b].prevGainR = 0.0f;
            }
        }

        constexpr float cAttackCoeff  = 0.02f;
        constexpr float cReleaseCoeff = 0.00015f;
        constexpr float cThreshold    = 1.6f;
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