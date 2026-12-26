// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "Binaural.h"

#include <algorithm>
#include <cmath>
#include <utility>

namespace MaxDoF::Game::World::Engine::Audio::Hrtf
{
    namespace
    {
        constexpr double cPi = 3.14159265358979323846;

        struct BiquadCoefficients
        {
            float b0 = 1.0f;
            float b1 = 0.0f;
            float b2 = 0.0f;
            float a1 = 0.0f;
            float a2 = 0.0f;
        };

        struct SpatialBinauralParameters
        {
            double earLagLeft = 0.0;
            double earLagRight = 0.0;
            double stepEarLagLeft = 0.0;
            double stepEarLagRight = 0.0;

            float gainLeft = 0.0f;
            float gainRight = 0.0f;
            float stepGainLeft = 0.0f;
            float stepGainRight = 0.0f;

            float alphaShadowLeft = 0.98f;
            float alphaShadowRight = 0.98f;
            float elevation = 0.0f;
            float frontBack = 1.0f;
        };

        inline float DecibelsToLinearAmplitude(float decibels) noexcept
        {
            return std::pow(10.0f, decibels / 20.0f);
        }

        inline std::pair<float, float> ComputeEarBalanceMultipliers(float earBalanceDb) noexcept
        {
            if (earBalanceDb < 0.0f)
                return { 1.0f, DecibelsToLinearAmplitude(earBalanceDb) };

            if (earBalanceDb > 0.0f)
                return { DecibelsToLinearAmplitude(-earBalanceDb), 1.0f };

            return { 1.0f, 1.0f };
        }

        inline BiquadCoefficients CreatePeakingEqualizer(float frequencyHz, float qFactor, float gainDb, float sampleRate) noexcept
        {
            if (std::abs(gainDb) < 1e-4f)
                return BiquadCoefficients{};

            const float amplitude = std::pow(10.0f, gainDb / 40.0f);
            const float clampedFreq = std::clamp(frequencyHz, 100.0f, sampleRate * 0.45f);
            const float omega = 2.0f * static_cast<float>(cPi) * clampedFreq / sampleRate;
            const float cosOmega = std::cos(omega);
            const float sinOmega = std::sin(omega);
            const float alpha = sinOmega / (2.0f * std::max(0.1f, qFactor));

            const float a0 = 1.0f + alpha / amplitude;
            const float invA0 = 1.0f / a0;

            return BiquadCoefficients{
                .b0 = (1.0f + alpha * amplitude) * invA0,
                .b1 = (-2.0f * cosOmega) * invA0,
                .b2 = (1.0f - alpha * amplitude) * invA0,
                .a1 = (-2.0f * cosOmega) * invA0,
                .a2 = (1.0f - alpha / amplitude) * invA0
            };
        }

        inline BiquadCoefficients CreateHighShelfFilter(float frequencyHz, float gainDb, float sampleRate) noexcept
        {
            if (std::abs(gainDb) < 1e-4f)
                return BiquadCoefficients{};

            const float amplitude = std::pow(10.0f, gainDb / 40.0f);
            const float clampedFreq = std::clamp(frequencyHz, 200.0f, sampleRate * 0.45f);
            const float omega = 2.0f * static_cast<float>(cPi) * clampedFreq / sampleRate;
            const float cosOmega = std::cos(omega);
            const float sinOmega = std::sin(omega);
            const float alpha = sinOmega * 0.70710678f;
            const float twoSqrtAAlpha = 2.0f * std::sqrt(amplitude) * alpha;

            const float a0 = (amplitude + 1.0f) - (amplitude - 1.0f) * cosOmega + twoSqrtAAlpha;
            const float invA0 = 1.0f / a0;

            return BiquadCoefficients{
                .b0 = (amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosOmega + twoSqrtAAlpha)) * invA0,
                .b1 = (-2.0f * amplitude * ((amplitude - 1.0f) + (amplitude + 1.0f) * cosOmega)) * invA0,
                .b2 = (amplitude * ((amplitude + 1.0f) + (amplitude - 1.0f) * cosOmega - twoSqrtAAlpha)) * invA0,
                .a1 = (2.0f * ((amplitude - 1.0f) - (amplitude + 1.0f) * cosOmega)) * invA0,
                .a2 = ((amplitude + 1.0f) - (amplitude - 1.0f) * cosOmega - twoSqrtAAlpha) * invA0
            };
        }

        inline float ProcessBiquadSample(float inputSample, const BiquadCoefficients& coeffs, BiquadState& state) noexcept
        {
            const float outputSample = coeffs.b0 * inputSample + state.z1;
            state.z1 = coeffs.b1 * inputSample - coeffs.a1 * outputSample + state.z2;
            state.z2 = coeffs.b2 * inputSample - coeffs.a2 * outputSample;
            return outputSample;
        }

        inline float ReadRingBufferCubic(const float* ringBuffer, size_t writePosition, double delaySamples) noexcept
        {
            constexpr double cMaxSafeDelay = static_cast<double>(cRingBufferSize - cAudioFrameSize - 4);
            const double clampedDelay = std::clamp(delaySamples, 1.0, cMaxSafeDelay);
            const size_t baseIndex = static_cast<size_t>(clampedDelay);
            const float fraction = static_cast<float>(clampedDelay - static_cast<double>(baseIndex));

            const float y0 = ringBuffer[(writePosition - (baseIndex - 1)) & cRingBufferMask];
            const float y1 = ringBuffer[(writePosition - baseIndex) & cRingBufferMask];
            const float y2 = ringBuffer[(writePosition - (baseIndex + 1)) & cRingBufferMask];
            const float y3 = ringBuffer[(writePosition - (baseIndex + 2)) & cRingBufferMask];

            const float c0 = y1;
            const float c1 = 0.5f * (y2 - y0);
            const float c2 = y0 - 2.5f * y1 + 2.0f * y2 - 0.5f * y3;
            const float c3 = 0.5f * (y3 - y0) + 1.5f * (y1 - y2);

            return ((c3 * fraction + c2) * fraction + c1) * fraction + c0;
        }

        inline float ReadLinearBufferInterpolated(const float* buffer, size_t validSamples, double position) noexcept
        {
            if (position < 0.0 || validSamples == 0)
                return 0.0f;

            const size_t baseIndex = static_cast<size_t>(position);
            if (baseIndex >= validSamples)
                return 0.0f;

            const float fraction = static_cast<float>(position - static_cast<double>(baseIndex));
            const float firstSample = buffer[baseIndex];
            const float secondSample = (baseIndex + 1 < validSamples) ? buffer[baseIndex + 1] : 0.0f;
            return firstSample + (secondSample - firstSample) * fraction;
        }
        inline double StepSmoothedDelayTracker(double targetDelay, double& currentDelay, double& delayVelocity) noexcept
        {
            constexpr double cOmega = 0.00046;
            constexpr double cOmegaSquared = cOmega * cOmega;
            constexpr double cTwoOmega = 2.0 * cOmega;

            const double acceleration = cOmegaSquared * (targetDelay - currentDelay) - cTwoOmega * delayVelocity;
            delayVelocity = std::clamp(delayVelocity + acceleration, -1.0, 0.5);
            currentDelay = std::max(0.0, currentDelay + delayVelocity);
            return delayVelocity;
        }

        void InitializePathDelayIfNeeded(VoiceBufferMode bufferMode, double targetDelay, BinauralPathState& state) noexcept
        {
            const bool isFirstInitialization = (state.smoothedDelay < 0.0);
            const bool wasSilentRing =
                (bufferMode == VoiceBufferMode::ContinuousRing && state.prevGainL <= 1e-6f && state.prevGainR <= 1e-6f);
            const bool hasLargeRingJump =
                (bufferMode == VoiceBufferMode::ContinuousRing && std::abs(targetDelay - state.smoothedDelay) > 2100.0);

            if (!isFirstInitialization && !wasSilentRing && !hasLargeRingJump)
                return;

            state.smoothedDelay = targetDelay;
            state.delayVelocity = 0.0;
            if (isFirstInitialization && bufferMode == VoiceBufferMode::OneShotLinear)
                state.readCursor = -targetDelay;
        }

        bool ShouldSkipSilentOrPendingBlock
        (
            VoiceBufferMode bufferMode,
            size_t bufferSize,
            double targetDelay,
            float baseGain,
            BinauralPathState& state
        ) noexcept
        {
            if (bufferMode == VoiceBufferMode::OneShotLinear)
            {
                if (state.readCursor >= static_cast<double>(bufferSize))
                    return true;

                if (state.readCursor + static_cast<double>(cAudioFrameSize) < -32.0 && targetDelay > 64.0)
                {
                    for (int sampleIdx = 0; sampleIdx < cAudioFrameSize; ++sampleIdx)
                    {
                        const double step = StepSmoothedDelayTracker(targetDelay, state.smoothedDelay, state.delayVelocity);
                        state.readCursor += (1.0 - step);
                    }
                    return true;
                }
            }
            else
            {
                constexpr double cMaxRingDelay = static_cast<double>(cRingBufferSize - cAudioFrameSize - 4);
                if (state.smoothedDelay >= cMaxRingDelay && targetDelay >= cMaxRingDelay)
                    return true;
            }

            if (baseGain < 0.0005f && state.prevGainL < 0.0005f && state.prevGainR < 0.0005f)
            {
                for (int sampleIdx = 0; sampleIdx < cAudioFrameSize; ++sampleIdx)
                {
                    const double step = StepSmoothedDelayTracker(targetDelay, state.smoothedDelay, state.delayVelocity);
                    if (bufferMode == VoiceBufferMode::OneShotLinear)
                        state.readCursor += (1.0 - step);
                }
                return true;
            }

            return false;
        }

        double ComputeWoodworthItdSamples(double headRadiusMeters, double sinAzimuth) noexcept
        {
            // Точная формула Вудворта для сферической головы: theta + sin(theta)
            const double azimuthRadians = std::asin(sinAzimuth);
            const double pathDifferenceFactor = azimuthRadians + sinAzimuth;
            return (headRadiusMeters / AcousticConfig::cSpeedOfSound) *
                pathDifferenceFactor *
                static_cast<double>(cAudioSampleRate);
        }

        SpatialBinauralParameters ComputeSpatialBinauralParameters
        (
            const Profile& profile,
            const AudioVec3& localDir,
            double distToListener,
            float baseGain,
            BinauralPathState& state
        ) noexcept
        {
            double dirX = 0.0;
            double dirY = 0.0;
            double dirZ = -1.0;
            if (distToListener > 1e-6)
            {
                const double invDistance = 1.0 / distToListener;
                dirX = localDir.x * invDistance;
                dirY = localDir.y * invDistance;
                dirZ = localDir.z * invDistance;
            }

            const double sinAzimuth = profile.bypassSpatialHrtf ? 0.0 : std::clamp(dirX, -1.0, 1.0);
            const double itdSamples = profile.bypassSpatialHrtf
                ? 0.0
                : ComputeWoodworthItdSamples(static_cast<double>(profile.headRadiusMeters), sinAzimuth);

            SpatialBinauralParameters params;
            params.earLagLeft = std::max(0.0, itdSamples);
            params.earLagRight = std::max(0.0, -itdSamples);

            if (state.prevEarLagL < 0.0)
            {
                state.prevEarLagL = params.earLagLeft;
                state.prevEarLagR = params.earLagRight;
            }

            const double invBlockDouble = 1.0 / static_cast<double>(cAudioFrameSize);
            params.stepEarLagLeft = (params.earLagLeft - state.prevEarLagL) * invBlockDouble;
            params.stepEarLagRight = (params.earLagRight - state.prevEarLagR) * invBlockDouble;

            const auto [balanceLeft, balanceRight] = ComputeEarBalanceMultipliers(profile.earBalanceDb);
            const float pan = static_cast<float>(sinAzimuth);
            const float spatialGainLeft = profile.bypassSpatialHrtf
                ? 1.0f
                : std::sqrt(0.5f * (1.0f - pan * profile.ildStrength));
            const float spatialGainRight = profile.bypassSpatialHrtf
                ? 1.0f
                : std::sqrt(0.5f * (1.0f + pan * profile.ildStrength));

            params.gainLeft = baseGain * balanceLeft * spatialGainLeft;
            params.gainRight = baseGain * balanceRight * spatialGainRight;

            const float invBlockFloat = 1.0f / static_cast<float>(cAudioFrameSize);
            params.stepGainLeft = (params.gainLeft - state.prevGainL) * invBlockFloat;
            params.stepGainRight = (params.gainRight - state.prevGainR) * invBlockFloat;

            const float sampleRate = static_cast<float>(cAudioSampleRate);
            const float twoPiShadowFreq = 2.0f * static_cast<float>(cPi) * profile.headShadowCutoffHz;
            const float baseShadowAlpha = std::clamp(
                twoPiShadowFreq / (sampleRate + twoPiShadowFreq),
                0.05f,
                0.98f
            );

            params.alphaShadowLeft = (!profile.bypassSpatialHrtf && pan > 0.0f)
                ? (1.0f - pan * (1.0f - baseShadowAlpha))
                : 0.98f;
            params.alphaShadowRight = (!profile.bypassSpatialHrtf && pan < 0.0f)
                ? (1.0f + pan * (1.0f - baseShadowAlpha))
                : 0.98f;

            params.elevation = profile.bypassSpatialHrtf ? 0.0f : std::clamp(static_cast<float>(dirY), -1.0f, 1.0f);
            params.frontBack = profile.bypassSpatialHrtf ? 1.0f : std::clamp(static_cast<float>(-dirZ), -1.0f, 1.0f);

            return params;
        }
        inline float InterpolatePinnaNotchFrequency(float downHz, float horizonHz, float upHz, float elevation) noexcept
        {
            if (elevation >= 0.0f)
                return horizonHz + elevation * (upHz - horizonHz);

            return horizonHz + elevation * (horizonHz - downHz);
        }

        void RenderFastReflectionBlock
        (
            VoiceBufferMode bufferMode,
            const float* sampleBuffer,
            size_t validSamples,
            size_t writeBasePos,
            double targetDelay,
            double totalPathMeters,
            const SpatialBinauralParameters& spatialParams,
            BinauralPathState& state,
            float* outL,
            float* outR
        ) noexcept
        {
            const float distanceHfDrop = std::clamp(static_cast<float>(totalPathMeters / 400.0), 0.0f, 0.7f);
            const float reflectionAlphaLeft = std::clamp(spatialParams.alphaShadowLeft * (1.0f - distanceHfDrop * 0.4f), 0.15f, 0.98f);
            const float reflectionAlphaRight = std::clamp(spatialParams.alphaShadowRight * (1.0f - distanceHfDrop * 0.4f), 0.15f, 0.98f);

            double currentEarLagLeft = state.prevEarLagL;
            double currentEarLagRight = state.prevEarLagR;
            float currentGainLeft = state.prevGainL;
            float currentGainRight = state.prevGainR;

            for (int sampleIdx = 0; sampleIdx < cAudioFrameSize; ++sampleIdx)
            {
                const double step = StepSmoothedDelayTracker(targetDelay, state.smoothedDelay, state.delayVelocity);
                float rawLeft = 0.0f;
                float rawRight = 0.0f;

                if (bufferMode == VoiceBufferMode::OneShotLinear)
                {
                    rawLeft = ReadLinearBufferInterpolated(sampleBuffer, validSamples, state.readCursor - currentEarLagLeft);
                    rawRight = ReadLinearBufferInterpolated(sampleBuffer, validSamples, state.readCursor - currentEarLagRight);
                    state.readCursor += (1.0 - step);
                }
                else
                {
                    const size_t writePos = (writeBasePos + static_cast<size_t>(sampleIdx)) & cRingBufferMask;
                    rawLeft = ReadRingBufferCubic(sampleBuffer, writePos, state.smoothedDelay + currentEarLagLeft);
                    rawRight = ReadRingBufferCubic(sampleBuffer, writePos, state.smoothedDelay + currentEarLagRight);
                }

                state.shadowL += reflectionAlphaLeft * (rawLeft - state.shadowL);
                state.shadowR += reflectionAlphaRight * (rawRight - state.shadowR);

                outL[sampleIdx] += state.shadowL * currentGainLeft;
                outR[sampleIdx] += state.shadowR * currentGainRight;

                currentGainLeft += spatialParams.stepGainLeft;
                currentGainRight += spatialParams.stepGainRight;
                currentEarLagLeft += spatialParams.stepEarLagLeft;
                currentEarLagRight += spatialParams.stepEarLagRight;
            }

            state.prevEarLagL = spatialParams.earLagLeft;
            state.prevEarLagR = spatialParams.earLagRight;
            state.prevGainL = spatialParams.gainLeft;
            state.prevGainR = spatialParams.gainRight;
        }

        void RenderFullPinnaBlock
        (
            const Profile& profile,
            VoiceBufferMode bufferMode,
            const float* sampleBuffer,
            size_t validSamples,
            size_t writeBasePos,
            double targetDelay,
            double totalPathMeters,
            bool ignoreDistanceAttenuation,
            const SpatialBinauralParameters& spatialParams,
            BinauralPathState& state,
            float* outL,
            float* outR
        ) noexcept
        {
            const float sampleRate = static_cast<float>(cAudioSampleRate);

            const float notchFreqLeft = InterpolatePinnaNotchFrequency(
                profile.pinnaNotchDownLeftHz,
                profile.pinnaNotchHorizonLeftHz,
                profile.pinnaNotchUpLeftHz,
                spatialParams.elevation
            );
            const float notchFreqRight = InterpolatePinnaNotchFrequency(
                profile.pinnaNotchDownRightHz,
                profile.pinnaNotchHorizonRightHz,
                profile.pinnaNotchUpRightHz,
                spatialParams.elevation
            );

            const float elevationDepthScale = 1.0f - 0.55f * std::max(0.0f, spatialParams.elevation);
            const float notchGainLeftDb = profile.pinnaNotchDepthLeftDb * elevationDepthScale;
            const float notchGainRightDb = profile.pinnaNotchDepthRightDb * elevationDepthScale;

            const BiquadCoefficients notchCoeffsLeft = CreatePeakingEqualizer(
                notchFreqLeft, profile.pinnaNotchQLeft, notchGainLeftDb, sampleRate
            );
            const BiquadCoefficients notchCoeffsRight = CreatePeakingEqualizer(
                notchFreqRight, profile.pinnaNotchQRight, notchGainRightDb, sampleRate
            );

            const float frontPresenceAmount = profile.bypassSpatialHrtf
                ? 0.0f
                : std::max(0.0f, spatialParams.frontBack) * profile.frontPresenceGainDb;
            const BiquadCoefficients presenceCoeffs = CreatePeakingEqualizer(
                profile.frontPresenceFreqHz, 1.4f, frontPresenceAmount, sampleRate
            );

            const float elevationShelfDb = profile.bypassSpatialHrtf
                ? 0.0f
                : ((spatialParams.elevation >= 0.0f)
                    ? (spatialParams.elevation * profile.topShelfGainDb)
                    : (-spatialParams.elevation * profile.bottomShelfGainDb));
            const float rearShelfDb = profile.bypassSpatialHrtf
                ? 0.0f
                : ((spatialParams.frontBack < 0.0f) ? (spatialParams.frontBack * 6.5f) : 0.0f);
            const float distanceDropDb = ignoreDistanceAttenuation
                ? 0.0f
                : (-std::clamp(static_cast<float>(totalPathMeters / 80.0), 0.0f, 6.0f));

            const float totalShelfDb = std::clamp(elevationShelfDb + rearShelfDb + distanceDropDb, -24.0f, 15.0f);
            const float shelfFrequencyHz = std::clamp(
                profile.rearLowpassHz + spatialParams.frontBack * 800.0f + spatialParams.elevation * 1200.0f,
                800.0f,
                16000.0f
            );
            const BiquadCoefficients shelfCoeffs = CreateHighShelfFilter(shelfFrequencyHz, totalShelfDb, sampleRate);

            double currentEarLagLeft = state.prevEarLagL;
            double currentEarLagRight = state.prevEarLagR;
            float currentGainLeft = state.prevGainL;
            float currentGainRight = state.prevGainR;

            for (int sampleIdx = 0; sampleIdx < cAudioFrameSize; ++sampleIdx)
            {
                const double step = StepSmoothedDelayTracker(targetDelay, state.smoothedDelay, state.delayVelocity);
                float rawLeft = 0.0f;
                float rawRight = 0.0f;

                if (bufferMode == VoiceBufferMode::OneShotLinear)
                {
                    rawLeft = ReadLinearBufferInterpolated(sampleBuffer, validSamples, state.readCursor - currentEarLagLeft);
                    rawRight = ReadLinearBufferInterpolated(sampleBuffer, validSamples, state.readCursor - currentEarLagRight);
                    state.readCursor += (1.0 - step);
                }
                else
                {
                    const size_t writePos = (writeBasePos + static_cast<size_t>(sampleIdx)) & cRingBufferMask;
                    rawLeft = ReadRingBufferCubic(sampleBuffer, writePos, state.smoothedDelay + currentEarLagLeft);
                    rawRight = ReadRingBufferCubic(sampleBuffer, writePos, state.smoothedDelay + currentEarLagRight);
                }

                float processedLeft = ProcessBiquadSample(rawLeft, notchCoeffsLeft, state.notchL);
                float processedRight = ProcessBiquadSample(rawRight, notchCoeffsRight, state.notchR);

                processedLeft = ProcessBiquadSample(processedLeft, presenceCoeffs, state.presenceL);
                processedRight = ProcessBiquadSample(processedRight, presenceCoeffs, state.presenceR);

                processedLeft = ProcessBiquadSample(processedLeft, shelfCoeffs, state.shelfL);
                processedRight = ProcessBiquadSample(processedRight, shelfCoeffs, state.shelfR);

                if (profile.bypassSpatialHrtf)
                {
                    state.shadowL = processedLeft;
                    state.shadowR = processedRight;
                }
                else
                {
                    state.shadowL += spatialParams.alphaShadowLeft * (processedLeft - state.shadowL);
                    state.shadowR += spatialParams.alphaShadowRight * (processedRight - state.shadowR);
                }

                outL[sampleIdx] += state.shadowL * currentGainLeft;
                outR[sampleIdx] += state.shadowR * currentGainRight;

                currentGainLeft += spatialParams.stepGainLeft;
                currentGainRight += spatialParams.stepGainRight;
                currentEarLagLeft += spatialParams.stepEarLagLeft;
                currentEarLagRight += spatialParams.stepEarLagRight;
            }

            state.prevEarLagL = spatialParams.earLagLeft;
            state.prevEarLagR = spatialParams.earLagRight;
            state.prevGainL = spatialParams.gainLeft;
            state.prevGainR = spatialParams.gainRight;
        }
    }

    void Binaural::ProcessPath
    (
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
        float* outR
    ) const noexcept
    {
        const double targetDelay = ignoreDistanceAttenuation
            ? 0.0
            : ((totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate));
        InitializePathDelayIfNeeded(bufferMode, targetDelay, state);
        const double safeMinDistance = static_cast<double>(minDistance);
        const double safeTotalDistance = std::max(safeMinDistance, totalPathMeters);
        const float distanceAttenuation = ignoreDistanceAttenuation
            ? 1.0f
            : static_cast<float>(safeMinDistance / safeTotalDistance);
        const float baseGain = distanceAttenuation * pathEnergy;
        if (ShouldSkipSilentOrPendingBlock(bufferMode, bufferSize, targetDelay, baseGain, state))
            return;

        const SpatialBinauralParameters spatialParams = ComputeSpatialBinauralParameters
            (mProfile, localDir, distToListener, baseGain, state);

        if (isReflection && !mFullReflectionHrtf)
        {
            RenderFastReflectionBlock
            (
                bufferMode,
                sampleBuffer,
                validSamples,
                writeBasePos,
                targetDelay,
                totalPathMeters,
                spatialParams,
                state,
                outL,
                outR
            );
            return;
        }
        RenderFullPinnaBlock
        (
            mProfile,
            bufferMode,
            sampleBuffer,
            validSamples,
            writeBasePos,
            targetDelay,
            totalPathMeters,
            ignoreDistanceAttenuation,
            spatialParams,
            state,
            outL,
            outR
        );
    }
}