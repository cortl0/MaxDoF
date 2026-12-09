// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <phonon.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>

namespace MaxDoF::Game::World::Engine::Audio
{
    constexpr int cAudioSampleRate = 48000;
    constexpr int cAudioFrameSize = 512;

    using SourceId = uint32_t;
    constexpr SourceId cInvalidSourceId = 0;

    namespace AcousticMaterials
    {   //                                      Поглощение                    Рассеивание в разные        Пропускание
        //                                      {   low,    mid,   high},     стороны при отражении       {   low,    mid,   high}
        constexpr IPLMaterial cIdealDiffuse     { {0.000f, 0.000f, 0.000f},     1.000f,                     {0.000f, 0.000f, 0.000f} };
        constexpr IPLMaterial cIdealMiror       { {0.000f, 0.000f, 0.000f},     0.000f,                     {0.000f, 0.000f, 0.000f} };
        constexpr IPLMaterial cIdealMiddle      { {0.500f, 0.500f, 0.500f},     0.500f,                     {0.500f, 0.500f, 0.500f} };
        constexpr IPLMaterial cIdealTransparent { {0.000f, 0.000f, 0.000f},     0.000f,                     {1.000f, 1.000f, 1.000f} };
        constexpr IPLMaterial cIdealSoundproof  { {1.000f, 1.000f, 1.000f},     1.000f,                     {0.000f, 0.000f, 0.000f} };
        constexpr IPLMaterial cBrick            { {0.030f, 0.040f, 0.070f},     0.050f,                     {0.025f, 0.005f, 0.002f} };
        constexpr IPLMaterial cConcrete         { {0.050f, 0.070f, 0.080f},     0.015f,                     {0.015f, 0.002f, 0.001f} };
        constexpr IPLMaterial cGlass            { {0.180f, 0.060f, 0.040f},     0.010f,                     {0.400f, 0.250f, 0.150f} };
        constexpr IPLMaterial cSoundproof       { {0.500f, 0.500f, 0.500f},     0.010f,                     {0.000f, 0.000f, 0.000f} };
        constexpr IPLMaterial cWood             { {0.110f, 0.080f, 0.060f},     0.050f,                     {0.200f, 0.080f, 0.030f} };
        constexpr IPLMaterial cWorldWall        { {0.150f, 0.220f, 0.300f},     0.120f,                     {0.180f, 0.040f, 0.005f} };
        constexpr IPLMaterial cWorldWallMiror   { {0.050f, 0.070f, 0.100f},     0.050f,                     {0.000f, 0.000f, 0.000f} };
    }

    constexpr int cAmbisonicsOrder = 1;
    constexpr int cAmbisonicsChannels = (cAmbisonicsOrder + 1) * (cAmbisonicsOrder + 1);
    constexpr float cMaxReflectionDuration = 0.85f;
    constexpr int cReflectionIRSize = static_cast<int>(cAudioSampleRate * cMaxReflectionDuration);

    struct DspParamEntry
    {
        int paramIndex = -1;
        float value = 0.0f;
    };

    constexpr int cMaxSourceParams = 16;

    struct SourceRenderState
    {
        uint32_t generation = 0;
        IPLDirectEffectParams directParams{};
        IPLReflectionEffectParams reflectionParams{};
        IPLVector3 direction{0.0f, 0.0f, -1.0f};
        float spatialBlend = 1.0f;
        std::array<DspParamEntry, cMaxSourceParams> params{};
        int numParams = 0;
        bool active = false;
        bool emitting = false;
        bool tailActive = false;
    };

    template <typename T>
    class TripleBuffer
    {
    public:
        T ReadCopy() const
        {
            std::lock_guard<std::mutex> lock(mMutex);
            return mLatest;
        }

        void Write(const T& data)
        {
            std::lock_guard<std::mutex> lock(mMutex);
            mLatest = data;
        }

    private:
        T mLatest{};
        mutable std::mutex mMutex;
    };
}
