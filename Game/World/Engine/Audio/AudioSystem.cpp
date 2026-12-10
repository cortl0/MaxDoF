// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioSystem.h"

#include "AudioEngine.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    AudioSystem::AudioSystem() = default;

    AudioSystem::~AudioSystem()
    {
        Shutdown();
    }

    void AudioSystem::Initialize()
    {
        mEngine = std::make_unique<AudioEngine>();
        mEngine->UpdateWorldFrame(0.0f, {0.0, 0.0, 0.0}, {0.0f, 0.0f, 0.0f, 1.0f});
        mEngine->Start();
        mEngine->InitPlayerEngine();
    }

    void AudioSystem::Shutdown()
    {
        if (mEngine)
        {
            mEngine->Stop();
            mEngine.reset();
        }
    }

    void AudioSystem::ClearWorld()
    {
        if (!mEngine)
            return;

        mEngine->ResetWorldState();
    }

    void AudioSystem::Update(float dt, const AudioVec3& listenerPos, const AudioQuat& listenerRot)
    {
        if (!mEngine)
            return;

        mEngine->UpdateWorldFrame(dt, listenerPos, listenerRot);
    }

    void AudioSystem::PlayEvent(
        Sounds sound,
        const AudioVec3& worldPos,
        bool directVisible,
        const std::vector<AcousticBounce>& bounces)
    {
        if (!mEngine)
            return;

        mEngine->PlayWorldEvent(sound, worldPos, directVisible, bounces);
    }

    void AudioSystem::SetEngineState(
        const AudioVec3& localThrustDir,
        float thrustPower,
        bool active,
        const std::vector<AcousticBounce>& bounces)
    {
        if (!mEngine)
            return;

        mEngine->SetPlayerEngineState(localThrustDir, thrustPower, active, bounces);
    }
}
