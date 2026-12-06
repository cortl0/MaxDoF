// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <filesystem>
#include <memory>

#include "Common/Types/MeshData.h"
#include "AudioExport.h"
#include "Sounds.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    struct AudioVec3
    {
        double x = 0.0;
        double y = 0.0;
        double z = 0.0;
    };

    struct AudioQuat
    {
        float x = 0.0f;
        float y = 0.0f;
        float z = 0.0f;
        float w = 1.0f;
    };

    class AudioEngine;

    class MAXDOF_AUDIO_API AudioSystem final
    {
    public:
        AudioSystem();
        ~AudioSystem();

        AudioSystem(const AudioSystem&) = delete;
        AudioSystem& operator=(const AudioSystem&) = delete;

        void Initialize(const std::filesystem::path& sofaPath);
        void Shutdown();
        void ClearWorld();

        void AddWorldMesh(const Common::Types::MeshData& meshData);
        void Update(float dt, const AudioVec3& listenerPos, const AudioQuat& listenerRot);
        void PlayEvent(Sounds sound, const AudioVec3& worldPos);
        void SetEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active);

    private:
        std::unique_ptr<AudioEngine> mEngine;
    };
}
