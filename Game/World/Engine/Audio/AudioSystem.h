// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>
#include <string>

#include "AudioExport.h"
#include "AudioTypes.h"
#include "Hrtf/Profile.h"
#include "Sounds.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    class AudioEngine;

    class MAXDOF_AUDIO_API AudioSystem final
    {
    public:
        AudioSystem();
        ~AudioSystem();

        AudioSystem(const AudioSystem&) = delete;
        AudioSystem& operator=(const AudioSystem&) = delete;

        void Initialize(RayCastFunc rayCastFunc = nullptr);
        void Shutdown();
        void ClearWorld();

        void Update(float dt, const AudioVec3& listenerPos, const AudioQuat& listenerRot);
        void PlayEvent(Sounds sound, const AudioVec3& worldPos);
        void SetFullReflectionHrtf(bool enabled);
        void SetEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active);
        void SetHrtfProfile(const Hrtf::Profile& profile);
        void SetReflectionBoost(float boost);
        void StopEvent(Sounds sound, const AudioVec3& worldPos);

        void StartCalibrationSound(Sounds sound, const AudioVec3& worldPos, bool ignoreDistanceAndEcho);
        void StopCalibrationSound();
        void SetCalibrationSoundPosition(const AudioVec3& worldPos);
        void SetCalibrationSoundParam(const std::string& paramName, float value);
        void SetCalibrationIgnoreDistanceAndEcho(bool ignoreDistanceAndEcho);

    private:
        std::unique_ptr<AudioEngine> mEngine;
    };
}
