// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Binaural.h"

#include <algorithm>
#include <cmath>

namespace MaxDoF::Game::World::Engine::Audio::Hrtf
{
    namespace
    {
        constexpr double cPi = 3.14159265358979323846;

        struct BiquadCoeffs
        {
            float b0 = 1.0f, b1 = 0.0f, b2 = 0.0f;
            float a1 = 0.0f, a2 = 0.0f;
        };

        struct SpatialBinauralParams
        {
            double earLagL = 0.0;
            double earLagR = 0.0;
            double stepEarLagL = 0.0;
            double stepEarLagR = 0.0;

            float gainL = 0.0f;
            float gainR = 0.0f;
            float stepGainL = 0.0f;
            float stepGainR = 0.0f;

            float alphaShadowL = 0.98f;
            float alphaShadowR = 0.98f;
            float elevation = 0.0f;
            float frontBack = 1.0f;
        };

        inline BiquadCoeffs MakePeakingEQ(float freqHz, float q, float gainDb, float sampleRate) noexcept
        {
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * static_cast<float>(cPi) * std::clamp(freqHz, 100.0f, sampleRate * 0.45f) / sampleRate;
            const float cosW0 = std::cos(w0);
            const float sinW0 = std::sin(w0);
            const float alpha = sinW0 / (2.0f * std::max(0.1f, q));

            const float a0 = 1.0f + alpha / A;
            const float invA0 = 1.0f / a0;

            return BiquadCoeffs{
                .b0 = (1.0f + alpha * A) * invA0,
                .b1 = (-2.0f * cosW0) * invA0,
                .b2 = (1.0f - alpha * A) * invA0,
                .a1 = (-2.0f * cosW0) * invA0,
                .a2 = (1.0f - alpha / A) * invA0
            };
        }

        inline BiquadCoeffs MakeHighShelf(float freqHz, float gainDb, float sampleRate) noexcept
        {
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * static_cast<float>(cPi) * std::clamp(freqHz, 200.0f, sampleRate * 0.45f) / sampleRate;
            const float cosW0 = std::cos(w0);
            const float sinW0 = std::sin(w0);
            const float alpha = sinW0 * 0.70710678f;
            const float twoSqrtAAlpha = 2.0f * std::sqrt(A) * alpha;

            const float a0 = (A + 1.0f) - (A - 1.0f) * cosW0 + twoSqrtAAlpha;
            const float invA0 = 1.0f / a0;

            return BiquadCoeffs{
                .b0 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 + twoSqrtAAlpha)) * invA0,
                .b1 = (-2.0f * A * ((A - 1.0f) + (A + 1.0f) * cosW0)) * invA0,
                .b2 = (A * ((A + 1.0f) + (A - 1.0f) * cosW0 - twoSqrtAAlpha)) * invA0,
                .a1 = (2.0f * ((A - 1.0f) - (A + 1.0f) * cosW0)) * invA0,
                .a2 = ((A + 1.0f) - (A - 1.0f) * cosW0 - twoSqrtAAlpha) * invA0
            };
        }

        inline float ProcessBiquad(float in, const BiquadCoeffs& c, BiquadState& s) noexcept
        {
            const float out = c.b0 * in + s.z1;
            s.z1 = c.b1 * in - c.a1 * out + s.z2;
            s.z2 = c.b2 * in - c.a2 * out;
            return out;
        }

        inline float ReadRingInterpolated(const float* ring, size_t writePos, double delaySamples) noexcept
        {
            constexpr double cMaxSafeDelay = static_cast<double>(cRingBufferSize - cAudioFrameSize - 4);
            const double clampedDelay = std::clamp(delaySamples, 1.0, cMaxSafeDelay);
            const size_t idx0 = static_cast<size_t>(clampedDelay);
            const float frac = static_cast<float>(clampedDelay - static_cast<double>(idx0));

            const size_t posM1 = (writePos - (idx0 - 1)) & cRingBufferMask;
            const size_t pos0  = (writePos - idx0)       & cRingBufferMask;
            const size_t pos1  = (writePos - (idx0 + 1)) & cRingBufferMask;
            const float y0 = ring[posM1];
            const float y1 = ring[pos0];
            const float y2 = ring[pos1];
            const float y3 = ring[(writePos - (idx0 + 2)) & cRingBufferMask];

            const float c0 = y1;
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

            return ((c3 * frac + c2) * frac + c1) * frac + c0;
        }

        inline float ReadLinearInterpolated(const float* buf, size_t validSamples, double pos) noexcept
        {
            if (pos < 0.0 || validSamples == 0)
                return 0.0f;

            const size_t idx0 = static_cast<size_t>(pos);
            if (idx0 >= validSamples)
                return 0.0f;

            const float frac = static_cast<float>(pos - static_cast<double>(idx0));
            const float s0 = buf[idx0];
            const float s1 = (idx0 + 1 < validSamples) ? buf[idx0 + 1] : 0.0f;
            return s0 + (s1 - s0) * frac;
        }

        inline double StepDelayTracker(double rawTargetDelay, double& delay, double& velocity) noexcept
        {
            constexpr double cOmega = 0.00046;
            constexpr double cOmegaSq = cOmega * cOmega;
            constexpr double cTwoOmega = 2.0 * cOmega;

            const double accel = cOmegaSq * (rawTargetDelay - delay) - cTwoOmega * velocity;
            velocity = std::clamp(velocity + accel, -1.0, 0.5);
            delay = std::max(0.0, delay + velocity);
            return velocity;
        }

        void InitializeDelayIfNeeded(VoiceBufferMode bufferMode, double rawTargetDelay, BinauralPathState& state) noexcept
        {
            const bool isFirstInit = (state.smoothedDelay < 0.0);
            const bool wasSilentRing = (bufferMode == VoiceBufferMode::ContinuousRing &&
                                        state.prevGainL <= 1e-6f && state.prevGainR <= 1e-6f);
            const bool bigJumpRing = (bufferMode == VoiceBufferMode::ContinuousRing &&
                                      std::abs(rawTargetDelay - state.smoothedDelay) > 2100.0);

            if (isFirstInit || wasSilentRing || bigJumpRing)
            {
                state.smoothedDelay = rawTargetDelay;
                state.delayVelocity = 0.0;
                if (isFirstInit && bufferMode == VoiceBufferMode::OneShotLinear)
                    state.readCursor = -rawTargetDelay;
            }
        }

        bool ShouldSkipSilentOrPendingBlock(
            VoiceBufferMode bufferMode,
            size_t bufferSize,
            double rawTargetDelay,
            float baseGain,
            BinauralPathState& state) noexcept
        {
            if (bufferMode == VoiceBufferMode::OneShotLinear)
            {
                if (state.readCursor >= static_cast<double>(bufferSize))
                    return true;

                if (state.readCursor + static_cast<double>(cAudioFrameSize) < -32.0 && rawTargetDelay > 64.0)
                {
                    for (int s = 0; s < cAudioFrameSize; ++s)
                    {
                        const double step = StepDelayTracker(rawTargetDelay, state.smoothedDelay, state.delayVelocity);
                        state.readCursor += (1.0 - step);
                    }
                    return true;
                }
            }
            else
            {
                constexpr double cMaxRingDelay = static_cast<double>(cRingBufferSize - cAudioFrameSize - 4);
                if (state.smoothedDelay >= cMaxRingDelay && rawTargetDelay >= cMaxRingDelay)
                    return true;
            }

            if (baseGain < 0.0005f && state.prevGainL < 0.0005f && state.prevGainR < 0.0005f)
            {
                for (int s = 0; s < cAudioFrameSize; ++s)
                {
                    const double step = StepDelayTracker(rawTargetDelay, state.smoothedDelay, state.delayVelocity);
                    if (bufferMode == VoiceBufferMode::OneShotLinear)
                        state.readCursor += (1.0 - step);
                }
                return true;
            }

            return false;
        }
         SpatialBinauralParams ComputeSpatialBinauralParams(
            const Profile& profile,
            const AudioVec3& localDir,
            double distToListener,
            float baseGain,
            BinauralPathState& state) noexcept
        {
            double nx = 0.0, ny = 0.0, nz = -1.0;
            if (distToListener > 1e-6)
            {
                const double invD = 1.0 / distToListener;
                nx = localDir.x * invD;
                ny = localDir.y * invD;
                nz = localDir.z * invD;
            }

            const double sinAzimuth = std::clamp(nx, -1.0, 1.0);
            const double approxAnglePlusSin = sinAzimuth * (2.0 + 0.25 * sinAzimuth * sinAzimuth);
            const double itdSamples = (static_cast<double>(profile.headRadiusMeters) / AcousticConfig::cSpeedOfSound) *
                approxAnglePlusSin * static_cast<double>(cAudioSampleRate);

            SpatialBinauralParams p;
            p.earLagL = std::max(0.0,  itdSamples);
            p.earLagR = std::max(0.0, -itdSamples);

            if (state.prevEarLagL < 0.0)
            {
                state.prevEarLagL = p.earLagL;
                state.prevEarLagR = p.earLagR;
            }

            const double invBlockD = 1.0 / static_cast<double>(cAudioFrameSize);
            p.stepEarLagL = (p.earLagL - state.prevEarLagL) * invBlockD;
            p.stepEarLagR = (p.earLagR - state.prevEarLagR) * invBlockD;

            const float pan = static_cast<float>(sinAzimuth);
            p.gainL = baseGain * std::sqrt(0.5f * (1.0f - pan * profile.ildStrength));
            p.gainR = baseGain * std::sqrt(0.5f * (1.0f + pan * profile.ildStrength));

            const float invBlock = 1.0f / static_cast<float>(cAudioFrameSize);
            p.stepGainL = (p.gainL - state.prevGainL) * invBlock;
            p.stepGainR = (p.gainR - state.prevGainR) * invBlock;

            const float sr = static_cast<float>(cAudioSampleRate);
            const float shadowFreq = profile.headShadowCutoffHz;
            const float baseAlpha = std::clamp(
                (2.0f * static_cast<float>(cPi) * shadowFreq) / (sr + 2.0f * static_cast<float>(cPi) * shadowFreq),
                0.1f,
                0.98f
            );
            p.alphaShadowL = (pan > 0.0f) ? (1.0f - pan * (1.0f - baseAlpha)) : 0.98f;
            p.alphaShadowR = (pan < 0.0f) ? (1.0f + pan * (1.0f - baseAlpha)) : 0.98f;
            p.elevation = std::clamp(static_cast<float>(ny), -1.0f, 1.0f);
            p.frontBack = std::clamp(static_cast<float>(-nz), -1.0f, 1.0f);

            return p;
        }

        void RenderFastReflectionBlock(
            VoiceBufferMode bufferMode,
            const float* sampleBuffer,
            size_t validSamples,
            size_t writeBasePos,
            double rawTargetDelay,
            double totalPathMeters,
            const SpatialBinauralParams& sp,
            BinauralPathState& state,
            float* outL,
            float* outR) noexcept
        {
            const float distHfDrop = std::clamp(static_cast<float>(totalPathMeters / 400.0), 0.0f, 0.7f);
            const float reflAlphaL = std::clamp(sp.alphaShadowL * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);
            const float reflAlphaR = std::clamp(sp.alphaShadowR * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);

            double curEarLagL = state.prevEarLagL;
            double curEarLagR = state.prevEarLagR;
            float curGainL = state.prevGainL;
            float curGainR = state.prevGainR;

            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const double step = StepDelayTracker(rawTargetDelay, state.smoothedDelay, state.delayVelocity);
                float rawL = 0.0f;
                float rawR = 0.0f;

                if (bufferMode == VoiceBufferMode::OneShotLinear)
                {
                    rawL = ReadLinearInterpolated(sampleBuffer, validSamples, state.readCursor - curEarLagL);
                    rawR = ReadLinearInterpolated(sampleBuffer, validSamples, state.readCursor - curEarLagR);
                    state.readCursor += (1.0 - step);
                }
                else
                {
                    const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;
                    rawL = ReadRingInterpolated(sampleBuffer, wPos, state.smoothedDelay + curEarLagL);
                    rawR = ReadRingInterpolated(sampleBuffer, wPos, state.smoothedDelay + curEarLagR);
                }

                state.shadowL += reflAlphaL * (rawL - state.shadowL);
                state.shadowR += reflAlphaR * (rawR - state.shadowR);

                outL[s] += state.shadowL * curGainL;
                outR[s] += state.shadowR * curGainR;

                curGainL += sp.stepGainL;
                curGainR += sp.stepGainR;
                curEarLagL += sp.stepEarLagL;
                curEarLagR += sp.stepEarLagR;
            }

            state.prevEarLagL = sp.earLagL;
            state.prevEarLagR = sp.earLagR;
            state.prevGainL = sp.gainL;
            state.prevGainR = sp.gainR;
        }

        void RenderFullPinnaBlock(
            const Profile& profile,
            VoiceBufferMode bufferMode,
            const float* sampleBuffer,
            size_t validSamples,
            size_t writeBasePos,
            double rawTargetDelay,
            double totalPathMeters,
            bool ignoreDistanceAttenuation,
            const SpatialBinauralParams& sp,
            BinauralPathState& state,
            float* outL,
            float* outR) noexcept
        {
            const float sr = static_cast<float>(cAudioSampleRate);
            const float notchFreq = (sp.elevation >= 0.0f)
                ? (profile.pinnaNotchHorizonHz + sp.elevation * (profile.pinnaNotchUpHz - profile.pinnaNotchHorizonHz))
                : (profile.pinnaNotchHorizonHz + sp.elevation * (profile.pinnaNotchHorizonHz - profile.pinnaNotchDownHz));

            const float notchGainDb = profile.pinnaNotchDepthDb * (1.0f - 0.55f * std::max(0.0f, sp.elevation));
            const BiquadCoeffs notchCoeffs = MakePeakingEQ(notchFreq, profile.pinnaNotchQ, notchGainDb, sr);

            const float elevShelfDb = (sp.elevation >= 0.0f)
                ? (sp.elevation * profile.topShelfGainDb)
                : (-sp.elevation * profile.bottomShelfGainDb);
            const float fbShelfDb = (sp.frontBack >= 0.0f)
                ? (sp.frontBack * profile.frontPresenceGainDb)
                : (sp.frontBack * 6.5f);
            const float distDropDb = ignoreDistanceAttenuation
                ? 0.0f
                : (-std::clamp(static_cast<float>(totalPathMeters / 80.0), 0.0f, 6.0f));

            const float totalShelfDb = std::clamp(elevShelfDb + fbShelfDb + distDropDb, -18.0f, 9.0f);
            const float shelfFreq = std::clamp(
                profile.rearLowpassHz + sp.frontBack * 800.0f + sp.elevation * 1200.0f,
                1800.0f,
                7500.0f
            );
            const BiquadCoeffs shelfCoeffs = MakeHighShelf(shelfFreq, totalShelfDb, sr);

            double curEarLagL = state.prevEarLagL;
            double curEarLagR = state.prevEarLagR;
            float curGainL = state.prevGainL;
            float curGainR = state.prevGainR;

            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const double step = StepDelayTracker(rawTargetDelay, state.smoothedDelay, state.delayVelocity);
                float rawL = 0.0f;
                float rawR = 0.0f;

                if (bufferMode == VoiceBufferMode::OneShotLinear)
                {
                    rawL = ReadLinearInterpolated(sampleBuffer, validSamples, state.readCursor - curEarLagL);
                    rawR = ReadLinearInterpolated(sampleBuffer, validSamples, state.readCursor - curEarLagR);
                    state.readCursor += (1.0 - step);
                }
                else
                {
                    const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;
                    rawL = ReadRingInterpolated(sampleBuffer, wPos, state.smoothedDelay + curEarLagL);
                    rawR = ReadRingInterpolated(sampleBuffer, wPos, state.smoothedDelay + curEarLagR);
                }

                float procL = ProcessBiquad(rawL, notchCoeffs, state.notchL);
                float procR = ProcessBiquad(rawR, notchCoeffs, state.notchR);

                procL = ProcessBiquad(procL, shelfCoeffs, state.shelfL);
                procR = ProcessBiquad(procR, shelfCoeffs, state.shelfR);
                state.shadowL += sp.alphaShadowL * (procL - state.shadowL);
                state.shadowR += sp.alphaShadowR * (procR - state.shadowR);

                outL[s] += state.shadowL * curGainL;
                outR[s] += state.shadowR * curGainR;

                curGainL += sp.stepGainL;
                curGainR += sp.stepGainR;
                curEarLagL += sp.stepEarLagL;
                curEarLagR += sp.stepEarLagR;
            }

            state.prevEarLagL = sp.earLagL;
            state.prevEarLagR = sp.earLagR;
            state.prevGainL = sp.gainL;
            state.prevGainR = sp.gainR;
        }
    }

    void Binaural::ProcessPath(
        VoiceBufferMode bufferMode,
        const float* sampleBuffer,
        size_t bufferSize,
        size_t validSamples,
        size_t writeBasePos,
        double totalPathMeters,
        const AudioVec3& localDir,
        double distToListener,
        float minDistance,
        float pathEnergy,
        bool isReflection,
        bool ignoreDistanceAttenuation,
        BinauralPathState& state,
        float* outL,
        float* outR) const noexcept
    {
        const double rawTargetDelay = ignoreDistanceAttenuation
            ? 0.0
            : ((totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate));
        InitializeDelayIfNeeded(bufferMode, rawTargetDelay, state);
        const double safeMin = static_cast<double>(minDistance);
        const double safeTotalDist = std::max(safeMin, totalPathMeters);
        const float distAtten = ignoreDistanceAttenuation ? 1.0f : static_cast<float>(safeMin / safeTotalDist);
        const float baseGain = distAtten * pathEnergy;
        if (ShouldSkipSilentOrPendingBlock(bufferMode, bufferSize, rawTargetDelay, baseGain, state))
            return;
        const SpatialBinauralParams spatialParams = ComputeSpatialBinauralParams
        (
            mProfile, localDir, distToListener, baseGain, state
        );
        if (isReflection && !mFullReflectionHrtf)
        {
            RenderFastReflectionBlock
            (
                bufferMode, sampleBuffer, validSamples, writeBasePos,
                rawTargetDelay, totalPathMeters, spatialParams, state, outL, outR
            );
            return;
        }
        RenderFullPinnaBlock
        (
            mProfile, bufferMode, sampleBuffer, validSamples, writeBasePos,
            rawTargetDelay, totalPathMeters, ignoreDistanceAttenuation, spatialParams, state, outL, outR
        );
    }
}
