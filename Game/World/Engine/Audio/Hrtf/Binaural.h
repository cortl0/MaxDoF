// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <cstddef>

#include "AudioTypes.h"
#include "Profile.h"

namespace MaxDoF::Game::World::Engine::Audio::Hrtf
{
    struct BiquadState
    {
        float z1 = 0.0f;
        float z2 = 0.0f;

        void Reset() noexcept
        {
            z1 = 0.0f;
            z2 = 0.0f;
        }
    };

    struct BinauralPathState
    {
        double smoothedDelay = -1.0;
        double delayVelocity = 0.0;
        double prevEarLagL = -1.0;
        double prevEarLagR = -1.0;
        double readCursor = 0.0;
        float prevGainL = 0.0f;
        float prevGainR = 0.0f;

        BiquadState notchL{};
        BiquadState notchR{};
        BiquadState presenceL{};
        BiquadState presenceR{};
        BiquadState shelfL{};
        BiquadState shelfR{};

        float shadowL = 0.0f;
        float shadowR = 0.0f;

        void Reset() noexcept
        {
            smoothedDelay = -1.0;
            delayVelocity = 0.0;
            prevEarLagL = -1.0;
            prevEarLagR = -1.0;
            readCursor = 0.0;
            prevGainL = 0.0f;
            prevGainR = 0.0f;
            notchL.Reset();
            notchR.Reset();
            presenceL.Reset();
            presenceR.Reset();
            shelfL.Reset();
            shelfR.Reset();
            shadowL = 0.0f;
            shadowR = 0.0f;
        }
    };

    class Binaural
    {
    public:
        void SetFullReflectionHrtf(bool enabled) noexcept
        {
            mFullReflectionHrtf = enabled;
        }

        void SetProfile(const Profile& profile) noexcept
        {
            mProfile = profile;
        }

        const Profile& GetProfile() const noexcept
        {
            return mProfile;
        }

        void ProcessPath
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
        ) const noexcept;

    private:
        Profile mProfile{};
        bool mFullReflectionHrtf = false;
    };
}
