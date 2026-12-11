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

        // Расчёт коэффициентов Peaking EQ (для провала ушной раковины Pinna Notch и резонанса спереди)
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

        // Расчёт коэффициентов High-Shelf фильтра (для баланса высоких частот верх/низ и перед/зад)
        inline BiquadCoeffs MakeHighShelf(float freqHz, float gainDb, float sampleRate) noexcept
        {
            const float A = std::pow(10.0f, gainDb / 40.0f);
            const float w0 = 2.0f * static_cast<float>(cPi) * std::clamp(freqHz, 200.0f, sampleRate * 0.45f) / sampleRate;
            const float cosW0 = std::cos(w0);
            const float sinW0 = std::sin(w0);
            const float alpha = sinW0 * 0.70710678f; // Q = 0.707 (Баттерворт)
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
            const double clampedDelay = std::clamp(delaySamples, 0.0, static_cast<double>(cRingBufferSize - 3));
            const size_t idx0 = static_cast<size_t>(clampedDelay);
            const float frac = static_cast<float>(clampedDelay - static_cast<double>(idx0));

            const size_t pos0 = (writePos - idx0) & cRingBufferMask;
            const size_t pos1 = (pos0 - 1) & cRingBufferMask;
            return ring[pos0] + (ring[pos1] - ring[pos0]) * frac;
        }
    }

    void Binaural::ProcessPath(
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
        float* outR) const noexcept
    {
        const double safeMin = static_cast<double>(minDistance);
        const double safeTotalDist = std::max(safeMin, totalPathMeters);
        const float distAtten = isReflection
            ? static_cast<float>(std::sqrt(safeMin / safeTotalDist))
            : static_cast<float>(safeMin / safeTotalDist);
        const float baseGain = distAtten * pathEnergy;

        if (baseGain < 0.0005f && state.prevGainL < 0.0005f && state.prevGainR < 0.0005f)
            return;

        // Нормализованный 3D-вектор на источник в системе координат головы (+X право, +Y верх, -Z вперёд)
        double nx = 0.0, ny = 0.0, nz = -1.0;
        if (distToListener > 1e-6)
        {
            const double invD = 1.0 / distToListener;
            nx = localDir.x * invD;
            ny = localDir.y * invD;
            nz = localDir.z * invD;
        }

        const float sr = static_cast<float>(cAudioSampleRate);

        // 1. Задержка распространения звука со скоростью 343 м/с
        const double baseDelaySamples = (totalPathMeters / AcousticConfig::cSpeedOfSound) * static_cast<double>(cAudioSampleRate);

        // 2. Межушная задержка (ITD) по радиусу головы из HrtfProfile
        const double sinAzimuth = std::clamp(nx, -1.0, 1.0);
        const double approxAnglePlusSin = sinAzimuth * (2.0 + 0.25 * sinAzimuth * sinAzimuth);
        const double itdSamples = (static_cast<double>(mProfile.headRadiusMeters) / AcousticConfig::cSpeedOfSound) *
            approxAnglePlusSin * static_cast<double>(cAudioSampleRate);

        const double targetDelayL = baseDelaySamples + std::max(0.0,  itdSamples);
        const double targetDelayR = baseDelaySamples + std::max(0.0, -itdSamples);

        // 3. Межушная разница уровней (ILD)
        const float pan = static_cast<float>(sinAzimuth);
        const float gainL = baseGain * std::sqrt(0.5f * (1.0f - pan * mProfile.ildStrength));
        const float gainR = baseGain * std::sqrt(0.5f * (1.0f + pan * mProfile.ildStrength));

        // 4. Высота (Elevation ny: -1 снизу -> 0 горизонт -> +1 сверху)
        // Частота провала ушной раковины (Pinna Notch) плавно смещается по вертикали
        const float elev = std::clamp(static_cast<float>(ny), -1.0f, 1.0f);
        const float notchFreq = (elev >= 0.0f)
            ? (mProfile.pinnaNotchHorizonHz + elev * (mProfile.pinnaNotchUpHz - mProfile.pinnaNotchHorizonHz))
            : (mProfile.pinnaNotchHorizonHz + elev * (mProfile.pinnaNotchHorizonHz - mProfile.pinnaNotchDownHz));

        // Глубина провала максимальна снизу и на горизонте, и ослабевает строго в зените
        const float notchGainDb = mProfile.pinnaNotchDepthDb * (1.0f - 0.55f * std::max(0.0f, elev));
        const BiquadCoeffs notchCoeffs = MakePeakingEQ(notchFreq, mProfile.pinnaNotchQ, notchGainDb, sr);

        // 5. Тембральный баланс: верх/низ (ny) + перед/зад (nz) + поглощение воздуха на дистанции
        const float frontBack = std::clamp(static_cast<float>(-nz), -1.0f, 1.0f); // +1 спереди, -1 сзади
        const float elevShelfDb = (elev >= 0.0f)
            ? (elev * mProfile.topShelfGainDb)
            : (-elev * mProfile.bottomShelfGainDb);

        const float fbShelfDb = (frontBack >= 0.0f)
            ? (frontBack * mProfile.frontPresenceGainDb)
            : (frontBack * 6.5f); // Затенение завитка уха сзади

        const float distDropDb = -std::clamp(static_cast<float>(totalPathMeters / 80.0), 0.0f, 6.0f);
        const float totalShelfDb = std::clamp(elevShelfDb + fbShelfDb + distDropDb, -18.0f, 9.0f);

        // Частота перегиба полки ниже при звуке сзади/снизу и выше при звуке сверху
        const float shelfFreq = std::clamp(
            mProfile.rearLowpassHz + frontBack * 800.0f + elev * 1200.0f,
            1800.0f,
            7500.0f
        );
        const BiquadCoeffs shelfCoeffs = MakeHighShelf(shelfFreq, totalShelfDb, sr);

        // 6. Акустическая тень головы для дальнего уха (1-pole lowpass)
        const float shadowFreq = mProfile.headShadowCutoffHz;
        const float baseAlpha = std::clamp((2.0f * static_cast<float>(cPi) * shadowFreq) / (sr + 2.0f * static_cast<float>(cPi) * shadowFreq), 0.1f, 0.98f);
        const float alphaShadowL = (pan > 0.0f) ? (1.0f - pan * (1.0f - baseAlpha)) : 0.98f;
        const float alphaShadowR = (pan < 0.0f) ? (1.0f + pan * (1.0f - baseAlpha)) : 0.98f;

        // Плавная интерполяция задержки и громкости внутри блока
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

        if (isReflection && !mFullReflectionHrtf)
        {
            const float distHfDrop = std::clamp(static_cast<float>(totalPathMeters / 400.0), 0.0f, 0.7f);
            const float reflAlphaL = std::clamp(alphaShadowL * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);
            const float reflAlphaR = std::clamp(alphaShadowR * (1.0f - distHfDrop * 0.4f), 0.15f, 0.98f);

            for (int s = 0; s < cAudioFrameSize; ++s)
            {
                const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;
                const float rawL = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaL);
                const float rawR = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaR);

                state.shadowL += reflAlphaL * (rawL - state.shadowL);
                state.shadowR += reflAlphaR * (rawR - state.shadowR);

                outL[s] += state.shadowL * curGainL;
                outR[s] += state.shadowR * curGainR;

                curGainL += stepGainL;
                curGainR += stepGainR;
                curBaseDelay += delayStep;
            }

            state.prevDelaySamples = baseDelaySamples;
            state.prevGainL = gainL;
            state.prevGainR = gainR;
            return;
        }

        for (int s = 0; s < cAudioFrameSize; ++s)
        {
            const size_t wPos = (writeBasePos + static_cast<size_t>(s)) & cRingBufferMask;

            const float rawL = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaL);
            const float rawR = ReadRingInterpolated(ringBuffer, wPos, curBaseDelay + deltaR);

            // Каскад ушной раковины (Notch по высоте + HighShelf по высоте/перед-зад)
            float procL = ProcessBiquad(rawL, notchCoeffs, state.notchL);
            float procR = ProcessBiquad(rawR, notchCoeffs, state.notchR);

            procL = ProcessBiquad(procL, shelfCoeffs, state.shelfL);
            procR = ProcessBiquad(procR, shelfCoeffs, state.shelfR);

            // Акустическая тень головы
            state.shadowL += alphaShadowL * (procL - state.shadowL);
            state.shadowR += alphaShadowR * (procR - state.shadowR);

            outL[s] += state.shadowL * curGainL;
            outR[s] += state.shadowR * curGainR;
            curGainL += stepGainL;
            curGainR += stepGainR;
            curBaseDelay += delayStep;
        }

        state.prevDelaySamples = baseDelaySamples;
        state.prevGainL = gainL;
        state.prevGainR = gainR;
    }
}