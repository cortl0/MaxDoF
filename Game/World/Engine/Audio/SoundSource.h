// Copyright (C) 2026 Ilya Shishkin cortl@yandex.ru
// https://github/cortl0/MaxDoF
// Licensed under the GNU Affero General Public License v3.0 or later
// See LICENSE file in the project root for full license information

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "AudioExport.h"
#include "AudioTypes.h"

class dsp;
class MapUI;

namespace MaxDoF::Game::World::Engine::Audio
{
    class MAXDOF_AUDIO_API SoundSource
    {
    public:
        SoundSource() = default;
        ~SoundSource();

        SoundSource(const SoundSource&) = delete;
        SoundSource& operator=(const SoundSource&) = delete;

        bool GetTailActive() { return mTailActive; }
        IPLVector3 GetPosition() const { return position; }
        void Init
        (
            IPLContext ctx,
            IPLHRTF hrtf,
            IPLSimulator simulator,
            std::unique_ptr<dsp> faustDsp,
            bool enableReflections = true
        );
        bool IsActive() const { return isActive; }
        void ReadSimulationOutputs(const IPLCoordinateSpace3& listener);
        void RenderAndMix(IPLAudioBuffer& stereoMixOut, IPLAudioBuffer& ambisonicsMixOut);
        void ResetForReuse();
        void SetActive(bool active);
        void SetTailActive(bool tailActive) { mTailActive = tailActive; }
        void SetParam(const std::string& path, float value);
        void SetPosition(IPLVector3 pos) { position = pos; }
        void SetSimulationInputs();
    private:
        bool mTailActive = false;
        bool mAddedToSimulator = false;
        float smoothedBlend = 1.0f;
        std::array<DspParamEntry, cMaxSourceParams> m_cachedParams{};
        int numCachedParams = 0;
        bool mReflectionsEnabled = true;
        IPLVector3 smoothedDir{0.0f, 0.0f, -1.0f};
        float smoothedAtten = 1.0f;
        float smoothedOcc = 1.0f;
        float smoothedTrans[3]{0.0f, 0.0f, 0.0f};
        bool hasSmoothedInit = false;
        std::unique_ptr<dsp> mDsp;
        std::unique_ptr<MapUI> mMapUI;
        uint32_t mGeneration = 0;
        uint32_t mLastRenderedGen = 0;

        IPLContext mIPLContext = nullptr;
        IPLHRTF mIPLHRTF = nullptr;
        IPLSimulator mIPLSimulator = nullptr;
        IPLSource mIPLSource = nullptr;
        IPLDirectEffect mIPLDirectEffect = nullptr;
        IPLBinauralEffect mIPLBinauralEffect = nullptr;

        IPLVector3 position{0.0f, 0.0f, 0.0f};
        bool isActive = false;

        TripleBuffer<SourceRenderState> stateBuffer;

        std::vector<float> faustMem;
        std::vector<float> directMem;
        std::vector<float> stereoMem;

        float* inPtr = nullptr;
        float* directPtr = nullptr;
        float* stereoPtrs[2]{nullptr, nullptr};

        IPLAudioBuffer inBuf{};
        IPLAudioBuffer directBuf{};
        IPLAudioBuffer stereoBuf{};

        IPLReflectionEffect mIPLReflectionEffect = nullptr;
        std::vector<float> reflMem;                       // Плоский массив на 9 * 512 float
        float* reflPtrs[cAmbisonicsChannels]{};           // Массив из 9 указателей на начало каждого канала
        IPLAudioBuffer reflBuf{};                         // Обёртка Steam Audio над reflPtrs
        float smoothedAir[3]{1.0f, 1.0f, 1.0f};
    };
}