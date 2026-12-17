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
        BinauralPathState& state,
        float* outL,
        float* outR) const noexcept
    {
        const double rawTargetDelay = (totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate);

        const bool isFirstInit = (state.smoothedDelay < 0.0);
        const bool wasSilentRing = (bufferMode == VoiceBufferMode::ContinuousRing &&
                                    state.prevGainL <= 1e-6f && state.prevGainR <= 1e-6f);
        // Если для непрерывного звука (музыка/двигатель) путь скачком изменился более чем на 15 метров (~2100 сэмплов),
        // например при перескоке луча эха на другой треугольник, сразу ставим актуальную задержку без "перемотки"
        const bool bigJumpRing = (bufferMode == VoiceBufferMode::ContinuousRing &&
                                  std::abs(rawTargetDelay - state.smoothedDelay) > 2100.0);

        if (isFirstInit || wasSilentRing || bigJumpRing)
        {
            state.smoothedDelay = rawTargetDelay;
            state.delayVelocity = 0.0;
            if (isFirstInit && bufferMode == VoiceBufferMode::OneShotLinear)
                state.readCursor = -rawTargetDelay;
        }

        // Критически задемпфированный 2-полюсный трекер задержки (постоянная времени ~15 мс при 48 кГц)
        constexpr double cOmega = 0.00046;
        constexpr double cOmegaSq = cOmega * cOmega;
        constexpr double cTwoOmega = 2.0 * cOmega;

        auto advanceDelay = [&](double& delay, double& vel) noexcept -> double
        {
            const double accel = cOmegaSq * (rawTargetDelay - delay) - cTwoOmega * vel;
            vel = std::clamp(vel + accel, -1.0, 0.5);
            delay = std::max(0.0, delay + vel);
            return vel;
        };

        if (bufferMode == VoiceBufferMode::OneShotLinear)
        {
            if (state.readCursor >= static_cast<double>(bufferSize))
                return;

            if (state.readCursor + static_cast<double>(cAudioFrameSize) < -32.0 && rawTargetDelay > 64.0)
            {
                for (int s = 0; s < cAudioFrameSize; ++s)
                {
                    const double step = advanceDelay(state.smoothedDelay, state.delayVelocity);
                    state.readCursor += (1.0 - step);
                }
                return;
            }
        }
        else
        {
            if (state.smoothedDelay >= static_cast<double>(cRingBufferSize - cAudioFrameSize - 4) &&
                rawTargetDelay >= static_cast<double>(cRingBufferSize - cAudioFrameSize - 4))
                return;
        }

        const double safeMin = static_cast<double>(minDistance);
        const double safeTotalDist = std::max(safeMin, totalPathMeters);
        const float distAtten = static_cast<float>(safeMin / safeTotalDist);
        const float baseGain = distAtten * pathEnergy;

        if (baseGain < 0.0005f && state.prevGainL < 0.0005f && state.prevGainR < 0.0005f)
        {
            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const double step = advanceDelay(state.smoothedDelay, state.delayVelocity);
                if (bufferMode == VoiceBufferMode::OneShotLinear)
                    state.readCursor += (1.0 - step);
            }
            return;
        }

        double nx = 0.0, ny = 0.0, nz = -1.0;
        if (distToListener > 1e-6)
        {
            const double invD = 1.0 / distToListener;
            nx = localDir.x * invD;
            ny = localDir.y * invD;
            nz = localDir.z * invD;
        }

        const float sr = static_cast<float>(cAudioSampleRate);
        const double invBlockD = 1.0 / static_cast<double>(cAudioFrameSize);

        const double sinAzimuth = std::clamp(nx, -1.0, 1.0);
        const double approxAnglePlusSin = sinAzimuth * (2.0 + 0.25 * sinAzimuth * sinAzimuth);
        const double itdSamples = (static_cast<double>(mProfile.headRadiusMeters) / AcousticConfig::cSpeedOfSound) *
            approxAnglePlusSin * static_cast<double>(cAudioSampleRate);

        const double earLagL = std::max(0.0,  itdSamples);
        const double earLagR = std::max(0.0, -itdSamples);

        if (state.prevEarLagL < 0.0)
        {
            state.prevEarLagL = earLagL;
            state.prevEarLagR = earLagR;
        }

        const double stepEarLagL = (earLagL - state.prevEarLagL) * invBlockD;
        const double stepEarLagR = (earLagR - state.prevEarLagR) * invBlockD;
        double curEarLagL = state.prevEarLagL;
        double curEarLagR = state.prevEarLagR;

        const float pan = static_cast<float>(sinAzimuth);
        const float gainL = baseGain * std::sqrt(0.5f * (1.0f - pan * mProfile.ildStrength));
        const float gainR = baseGain * std::sqrt(0.5f * (1.0f + pan * mProfile.ildStrength));

        const float shadowFreq = mProfile.headShadowCutoffHz;
        const float baseAlpha = std::clamp((2.0f * static_cast<float>(cPi) * shadowFreq) / (sr + 2.0f * static_cast<float>(cPi) * shadowFreq), 0.1f, 0.98f);
        const float alphaShadowL = (pan > 0.0f) ? (1.0f - pan * (1.0f - baseAlpha)) : 0.98f;
        const float alphaShadowR = (pan < 0.0f) ? (1.0f + pan * (1.0f - baseAlpha)) : 0.98f;

        const float invBlock = 1.0f / static_cast<float>(cAudioFrameSize);
        const float stepGainL = (gainL - state.prevGainL) * invBlock;
        const float stepGainR = (gainR - state.prevGainR) * invBlock;
        float curGainL = state.prevGainL;
        float curGainR = state.prevGainR;

        double curCursor = state.readCursor;
        double curBaseDelay = state.smoothedDelay;
        double curDelayVel = state.delayVelocity;

        if (isReflection && !mFullReflectionHrtf)
        {
            const float distHfDrop = std::clamp(static_cast<float>(totalPathMeters / 400.0), 0.0f, 0.7f);
            const float reflAlphaL = std::clamp(alphaShadowL * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);
            const float reflAlphaR = std::clamp(alphaShadowR * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);

            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const double step = advanceDelay(curBaseDelay, curDelayVel);
                float rawL = 0.0f;
                float rawR = 0.0f;

                if (bufferMode == VoiceBufferMode::OneShotLinear)
                {
                    rawL = ReadLinearInterpolated(sampleBuffer, validSamples, curCursor - curEarLagL);
                    rawR = ReadLinearInterpolated(sampleBuffer, validSamples, curCursor - curEarLagR);
                    curCursor += (1.0 - step);
                }
                else
                {
                    const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;
                    rawL = ReadRingInterpolated(sampleBuffer, wPos, curBaseDelay + curEarLagL);
                    rawR = ReadRingInterpolated(sampleBuffer, wPos, curBaseDelay + curEarLagR);
                }

                state.shadowL += reflAlphaL * (rawL - state.shadowL);
                state.shadowR += reflAlphaR * (rawR - state.shadowR);

                outL[s] += state.shadowL * curGainL;
                outR[s] += state.shadowR * curGainR;

                curGainL += stepGainL;
                curGainR += stepGainR;
                curEarLagL += stepEarLagL;
                curEarLagR += stepEarLagR;
            }

            state.readCursor = curCursor;
            state.smoothedDelay = curBaseDelay;
            state.delayVelocity = curDelayVel;
            state.prevEarLagL = earLagL;
            state.prevEarLagR = earLagR;
            state.prevGainL = gainL;
            state.prevGainR = gainR;
            return;
        }

        const float elev = std::clamp(static_cast<float>(ny), -1.0f, 1.0f);
        const float notchFreq = (elev >= 0.0f)
            ? (mProfile.pinnaNotchHorizonHz + elev * (mProfile.pinnaNotchUpHz - mProfile.pinnaNotchHorizonHz))
            : (mProfile.pinnaNotchHorizonHz + elev * (mProfile.pinnaNotchHorizonHz - mProfile.pinnaNotchDownHz));

        const float notchGainDb = mProfile.pinnaNotchDepthDb * (1.0f - 0.55f * std::max(0.0f, elev));
        const BiquadCoeffs notchCoeffs = MakePeakingEQ(notchFreq, mProfile.pinnaNotchQ, notchGainDb, sr);

        const float frontBack = std::clamp(static_cast<float>(-nz), -1.0f, 1.0f);
        const float elevShelfDb = (elev >= 0.0f)
            ? (elev * mProfile.topShelfGainDb)
            : (-elev * mProfile.bottomShelfGainDb);

        const float fbShelfDb = (frontBack >= 0.0f)
            ? (frontBack * mProfile.frontPresenceGainDb)
            : (frontBack * 6.5f);

        const float distDropDb = -std::clamp(static_cast<float>(totalPathMeters / 80.0), 0.0f, 6.0f);
        const float totalShelfDb = std::clamp(elevShelfDb + fbShelfDb + distDropDb, -18.0f, 9.0f);

        const float shelfFreq = std::clamp(
            mProfile.rearLowpassHz + frontBack * 800.0f + elev * 1200.0f,
            1800.0f,
            7500.0f
        );
        const BiquadCoeffs shelfCoeffs = MakeHighShelf(shelfFreq, totalShelfDb, sr);

        for (int s = 0; s < cAudioFrameSize; ++s)
        {
            const double step = advanceDelay(curBaseDelay, curDelayVel);
            float rawL = 0.0f;
            float rawR = 0.0f;

            if (bufferMode == VoiceBufferMode::OneShotLinear)
            {
                rawL = ReadLinearInterpolated(sampleBuffer, validSamples, curCursor - curEarLagL);
                rawR = ReadLinearInterpolated(sampleBuffer, validSamples, curCursor - curEarLagR);
                curCursor += (1.0 - step);
            }
            else
            {
                const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;
                rawL = ReadRingInterpolated(sampleBuffer, wPos, curBaseDelay + curEarLagL);
                rawR = ReadRingInterpolated(sampleBuffer, wPos, curBaseDelay + curEarLagR);
            }

            float procL = ProcessBiquad(rawL, notchCoeffs, state.notchL);
            float procR = ProcessBiquad(rawR, notchCoeffs, state.notchR);

            procL = ProcessBiquad(procL, shelfCoeffs, state.shelfL);
            procR = ProcessBiquad(procR, shelfCoeffs, state.shelfR);
            state.shadowL += alphaShadowL * (procL - state.shadowL);
            state.shadowR += alphaShadowR * (procR - state.shadowR);
            outL[s] += state.shadowL * curGainL;
            outR[s] += state.shadowR * curGainR;
            curGainL += stepGainL;
            curGainR += stepGainR;
            curEarLagL += stepEarLagL;
            curEarLagR += stepEarLagR;
        }
        state.readCursor = curCursor;
        state.smoothedDelay = curBaseDelay;
        state.delayVelocity = curDelayVel;
        state.prevEarLagL = earLagL;
        state.prevEarLagR = earLagR;
        state.prevGainL = gainL;
        state.prevGainR = gainR;
    }
}
