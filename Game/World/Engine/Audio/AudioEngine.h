// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <condition_variable>
#include <memory>
#include <mutex>
#include <unordered_map>

#ifdef MAXDOF_AUDIO_ASYNC_SIMULATION
#include <atomic>
#include <thread>
#endif

#include <SDL.h>

#include "AudioSystem.h"
#include "AcousticWorld.h"
#include "AudioExport.h"
#include "Sounds.h"
#include "SoundSource.h"

namespace MaxDoF::Game::World::Engine::Audio
{
    class MAXDOF_AUDIO_API AudioEngine
    {
        IPLAmbisonicsRotationEffect mAmbisonicsRotation = nullptr;
        std::vector<float> ambisonicsRotatedMem;
        float* ambisonicsRotatedPtrs[cAmbisonicsChannels]{};
        IPLAudioBuffer ambisonicsRotatedBuf{};
        TripleBuffer<IPLCoordinateSpace3> mListenerBuffer;
        struct PoolSlot
        {
            SourceId id = cInvalidSourceId;
            Sounds type{};
            float timeLeft = 0.0f;
            float tailTimeLeft = 0.0f;
            AudioVec3 worldPos{};
        };
        std::vector<PoolSlot> mOneShotPool;
        static constexpr float cMaxAudibleDist = 1000.0f;
        static constexpr float cMaxAudibleDistSq = cMaxAudibleDist * cMaxAudibleDist;

    public:
        AudioEngine();
        explicit AudioEngine(const std::filesystem::path& sofaPath = "Data/SofaFiles/HRIR_L2702.sofa");
        ~AudioEngine();

        AudioEngine(const AudioEngine&) = delete;
        AudioEngine& operator=(const AudioEngine&) = delete;

        void InitPlayerEngine();
        void SetPlayerEngineState(IPLVector3 offsetPos, float thrustPower, bool active);
        void AddWorldMesh(const AcousticWorld::Vertices& verts, const AcousticWorld::Triangles& tris);
        void ResetWorldState();
        void UpdateWorldFrame(float dt, const AudioVec3& listenerWorldPos, IPLVector3 ahead, IPLVector3 up);
        void PlayWorldEvent(Sounds sound, const AudioVec3& worldPos);

        AcousticWorld& GetAcousticWorld(){ return mAcousticWorld; }
        std::mutex& GetSimulatorMutex() noexcept { return mSimulatorMutex; }
        void PrewarmPools();
        SourceId PlayOneShot
        (
            Engine::Audio::Sounds sound,
            IPLVector3 pos,
            float duration,
            std::initializer_list<std::pair<const char*, float>> params = {}
        );
        void SetSourcePosition(SourceId id, IPLVector3 pos);
        void SetSourceParam(SourceId id, const std::string& name, float value);
        void SetSourceActive(SourceId id, bool active);
        SourceId SpawnSound(Engine::Audio::Sounds sound, IPLVector3 pos, bool autoStart = true);
        bool Start();
        void Stop();
        void Update(float timeSinceLast, IPLVector3 listenerPos, IPLVector3 listenerAhead, IPLVector3 listenerUp);
    private:
        float CalculateDurationByDistance(float baseDuration, float distSq);
        SourceId SpawnSource(std::unique_ptr<dsp> faustDsp, IPLVector3 pos, bool autoStart = true);
        static constexpr size_t cFifoCapacity = 8192;
        using Sources = std::unordered_map<SourceId, std::unique_ptr<SoundSource>>;

        void RenderAudio(float* interleavedOut);
        static void SdlCallback(void* userdata, Uint8* stream, int len);
        void SetSourceActiveUnlocked(SourceId id, bool active);

        struct FifoBuffer
        {
            using Buffer = std::array<float, cFifoCapacity>;
            Buffer buffer{};
            size_t read = 0;
            size_t write = 0;
            size_t count = 0;
        } mFifoBuffer;

        AudioVec3 mListenerWorldPos{};
std::vector<int> mWorldMeshIds;
SourceId mPlayerEngineId = cInvalidSourceId;
bool mPlayerEngineActive = false;

        AcousticWorld mAcousticWorld;
        Sources mSources;

        SDL_AudioDeviceID mSDL_AudioDeviceID = 0;
        SourceId mSourceId = 1;

        std::vector<float> masterMixMem;
        float* masterMixPtrs[2]{nullptr, nullptr};
        IPLAudioBuffer masterMixBuf{};

        IPLAmbisonicsBinauralEffect mAmbisonicsBinaural = nullptr;

        std::vector<float> ambisonicsMixMem;
        float* ambisonicsMixPtrs[cAmbisonicsChannels]{};
        IPLAudioBuffer ambisonicsMixBuf{};

        std::vector<float> ambisonicsStereoMem;
        float* ambisonicsStereoPtrs[2]{nullptr, nullptr};
        IPLAudioBuffer ambisonicsStereoBuf{};
        bool mSimulatorDirty{false};

        std::mutex mSimulatorMutex;
        IPLCoordinateSpace3 mLatestListener{};
#ifdef MAXDOF_AUDIO_ASYNC_SIMULATION
        void SimulationWorker();
        std::thread mSimThread;
        std::atomic<bool> mSimThreadRunning{false};
        std::condition_variable mSimCv;
        bool mWakeSimulation{false};
#endif
        void StepSimulation(const IPLCoordinateSpace3& listener);
    };
}
