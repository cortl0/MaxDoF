// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#include "AudioSystem.h"

#include <utility>

#include "AudioEngine.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    AudioSystem::AudioSystem() = default;

    AudioSystem::~AudioSystem()
    {
        Shutdown();
    }

    void AudioSystem::Initialize(RayCastFunc rayCastFunc)
    {
        mEngine = std::make_unique<AudioEngine>(std::move(rayCastFunc));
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

    void AudioSystem::PlayEvent(Sounds sound, const AudioVec3& worldPos)
    {
        if (!mEngine)
            return;

        mEngine->PlayWorldEvent(sound, worldPos);
    }

    void AudioSystem::SetFullReflectionHrtf(bool enabled)
    {
        if (mEngine)
            mEngine->SetFullReflectionHrtf(enabled);
    }

    void AudioSystem::SetEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active)
    {
        if (!mEngine)
            return;

        mEngine->SetPlayerEngineState(localThrustDir, thrustPower, active);
    }

    void AudioSystem::SetHrtfProfile(const Hrtf::Profile& profile)
    {
        if (!mEngine)
            return;

        mEngine->SetHrtfProfile(profile);
    }

    void AudioSystem::SetReflectionBoost(float boost)
    {
        if (mEngine)
            mEngine->SetReflectionBoost(boost);
    }

    void AudioSystem::StopEvent(Sounds sound, const AudioVec3& worldPos)
    {
        if (!mEngine)
            return;

        mEngine->StopWorldEvent(sound, worldPos);
    }

        void AudioSystem::StartCalibrationSound(Sounds sound, const AudioVec3& worldPos, bool ignoreDistanceAndEcho)
    {
        if (!mEngine)
            return;

        mEngine->StartCalibrationSound(sound, worldPos, ignoreDistanceAndEcho);
    }

    void AudioSystem::StopCalibrationSound()
    {
        if (!mEngine)
            return;

        mEngine->StopCalibrationSound();
    }

    void AudioSystem::SetCalibrationSoundPosition(const AudioVec3& worldPos)
    {
        if (!mEngine)
            return;

        mEngine->SetCalibrationSoundPosition(worldPos);
    }

    void AudioSystem::SetCalibrationSoundParam(const std::string& paramName, float value)
    {
        if (!mEngine)
            return;

        mEngine->SetCalibrationSoundParam(paramName, value);
    }

    void AudioSystem::SetCalibrationIgnoreDistanceAndEcho(bool ignoreDistanceAndEcho)
    {
        if (!mEngine)
            return;

        mEngine->SetCalibrationIgnoreDistanceAndEcho(ignoreDistanceAndEcho);
    }
}
