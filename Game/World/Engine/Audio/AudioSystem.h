// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>
#include <vector>

#include "AudioExport.h"
#include "AudioTypes.h"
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

        void Initialize();
        void Shutdown();
        void ClearWorld();

        void Update(float dt, const AudioVec3& listenerPos, const AudioQuat& listenerRot);

        void PlayEvent(
            Sounds sound,
            const AudioVec3& worldPos,
            bool directVisible,
            const std::vector<AcousticBounce>& bounces
        );

        void SetEngineState(
            const AudioVec3& localThrustDir,
            float thrustPower,
            bool active,
            const std::vector<AcousticBounce>& bounces
        );

    private:
        std::unique_ptr<AudioEngine> mEngine;
    };
}
