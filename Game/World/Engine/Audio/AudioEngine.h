// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <mutex>
#include <vector>

#include <SDL.h>

#include "AudioExport.h"
#include "AudioTypes.h"
#include "FaustVoice.h"
#include "Sounds.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    class MAXDOF_AUDIO_API AudioEngine
    {
    public:
        AudioEngine();
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        bool Start();
        void Stop();

        void ResetWorldState();

        void InitPlayerEngine();
        void SetPlayerEngineState(
            const AudioVec3& localThrustDir,
            float thrustPower,
            bool active,
            const std::vector<AcousticBounce>& bounces
        );

        void UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, const AudioQuat& listenerRot);

        void PlayWorldEvent(
            Sounds sound,
            const AudioVec3& worldPos,
            bool directVisible,
            const std::vector<AcousticBounce>& bounces
        );

    private:
        struct Voice
        {
            Sounds type = Sounds::cUndefined;
            FaustVoice faust;

            // Кольцевой буфер истории моно-сигнала этого голоса (принадлежит аудиопотоку)
            std::vector<float> ringBuffer;
            size_t writePos = 0;
            uint32_t lastAudioGen = 0;

            // Состояния фильтров прямого луча и каждого из 32 возможных отскоков
            BinauralPathState directFilter{};
            std::array<BinauralPathState, cMaxAcousticBounces> bounceFilters{};

            // Параметры симуляции (обновляются из главного потока под mStateMutex)
            float timeLeft = 0.0f;
            uint32_t generation = 0;
            AudioVec3 worldPos{};
            bool shipAttached = false;
            bool directVisible = true;
            float minDistance = 1.0f;

            std::array<AcousticBounce, cMaxAcousticBounces> bounces{};
            size_t numBounces = 0;
        };

        void CreateVoice(Sounds type);
        void RenderAudio(float* interleavedOut);
        static void SDLCALL SdlCallback(void* userdata, Uint8* stream, int len);

        std::vector<Voice> mVoices;
        std::vector<float> mMonoMem;
        std::vector<float> mMasterL;
        std::vector<float> mMasterR;

        std::mutex mStateMutex;
        AudioVec3 mListenerWorldPos{};
        AudioQuat mListenerRot{0.0f, 0.0f, 0.0f, 1.0f};
        AudioVec3 mEngineOffset{0.0, 0.0, 0.45};
        float mEngineThrust = 1.0f;
        bool mEngineActive = false;

        SDL_AudioDeviceID mDeviceId = 0;
        std::atomic<bool> mRunning{false};
    };
}
