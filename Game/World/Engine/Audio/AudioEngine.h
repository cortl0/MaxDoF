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
#include "Hrtf/Binaural.h"
#include "FaustVoice.h"
#include "Sounds.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    class MAXDOF_AUDIO_API AudioEngine
    {
    public:
        explicit AudioEngine(RayCastFunc rayCastFunc = nullptr);
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        bool Start();
        void Stop();

        void ResetWorldState();

        void InitPlayerEngine();
        void SetFullReflectionHrtf(bool enabled);
        void SetHrtfProfile(const Hrtf::Profile& profile);
        void SetPlayerEngineState(const AudioVec3& localThrustDir, float thrustPower, bool active);
        void SetReflectionBoost(float boost);
        void UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, const AudioQuat& listenerRot);
        void PlayWorldEvent(Sounds sound, const AudioVec3& worldPos);

    private:
        struct Voice
        {
            Sounds type = Sounds::cUndefined;
            VoiceBufferMode bufferMode = VoiceBufferMode::OneShotLinear;
            FaustVoice faust;

            std::vector<float> buffer;
            size_t samplesGenerated = 0;
            size_t writePos = 0;
            uint32_t lastAudioGen = 0;

            Hrtf::BinauralPathState directFilter{};
            std::array<Hrtf::BinauralPathState, cMaxAcousticBounces> bounceFilters{};

            float timeLeft = 0.0f;
            uint32_t generation = 0;
            AudioVec3 worldPos{};
            bool shipAttached = false;
            bool directVisible = true;
            float minDistance = 1.0f;

            std::array<AcousticBounce, cMaxAcousticBounces> bounces{};
            size_t numBounces = 0;

            // Для плавного кроссфейда при обновлении трассировки непрерывного звука (двигателя)
            std::array<AcousticBounce, cMaxAcousticBounces> prevBounces{};
            std::array<Hrtf::BinauralPathState, cMaxAcousticBounces> prevBounceFilters{};
            size_t numPrevBounces = 0;
            uint32_t bounceGen = 0;
            uint32_t lastAudioBounceGen = 0;
            float bounceCrossfade = 1.0f;
        };

        void CreateVoice(Sounds type);
        void TraceAcousticPaths(
            const AudioVec3& sourcePos,
            const AudioVec3& listenerPos,
            bool& outDirectVisible,
            std::array<AcousticBounce, cMaxAcousticBounces>& outBounces,
            size_t& outNumBounces
        ) const;

        void RenderAudio(float* interleavedOut);
        static void SDLCALL SdlCallback(void* userdata, Uint8* stream, int len);

        RayCastFunc mRayCastFunc;
        Hrtf::Binaural mHrtf;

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

        float mEngineTraceTimer = 0.0f;
        std::array<AcousticBounce, cMaxAcousticBounces> mCachedEngineBounces{};
        size_t mNumCachedEngineBounces = 0;

        SDL_AudioDeviceID mDeviceId = 0;
        std::atomic<bool> mRunning{false};
        float mLimiterEnvelope = 0.0f;
        float mReflectionBoost = AcousticConfig::cReflectionBoost;
    };
}
